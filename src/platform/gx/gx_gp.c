#include "gx_gp.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Command opcodes */
#define OP_NOP 0x00
#define OP_LOAD_CP 0x08
#define OP_LOAD_XF 0x10
#define OP_LOAD_INDX_A 0x20
#define OP_LOAD_INDX_D 0x38
#define OP_CALL_DL 0x40
#define OP_METRIC 0x44
#define OP_INVALIDATE_VC 0x48
#define OP_LOAD_BP 0x61

#define BP_MASK_REG 0xFE
#define MAX_DL_DEPTH 8

/* CP registers */
#define CP_VCD_LO 0x50
#define CP_VCD_HI 0x60
#define CP_VAT_A 0x70
#define CP_VAT_B 0x80
#define CP_VAT_C 0x90
#define CP_ARRAY_BASE 0xA0
#define CP_ARRAY_STRIDE 0xB0

enum { ATTR_NONE = 0, ATTR_DIRECT = 1, ATTR_INDEX8 = 2, ATTR_INDEX16 = 3 };
enum { CF_U8 = 0, CF_S8 = 1, CF_U16 = 2, CF_S16 = 3, CF_F32 = 4 };
enum { CLR_565 = 0, CLR_888 = 1, CLR_888X = 2, CLR_4444 = 3, CLR_6666 = 4, CLR_8888 = 5 };

static uint32_t rd32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static uint32_t bits(uint32_t v, unsigned lo, unsigned n) { return (v >> lo) & ((1u << n) - 1); }

void fzgx_gp_init(fzgx_gp *gp)
{
    memset(gp, 0, sizeof *gp);
    gp->bp_mask = 0xFFFFFF;
}

void fzgx_gp_free(fzgx_gp *gp)
{
    free(gp->vbuf);
    gp->vbuf = NULL;
    free(gp->gbuf);
    gp->gbuf = NULL;
    gp->gcap = 0;
    gp->vcap = 0;
}

void fzgx_gp_set_array(fzgx_gp *gp, unsigned slot, const void *base, uint32_t stride)
{
    if (slot >= FZGX_GP_ARRAYS) return;
    gp->array_base[slot] = base;
    gp->array_stride[slot] = stride;
}

/* --- vertex format ------------------------------------------------------------------------ */

typedef struct attr_fmt {
    unsigned type;    /* ATTR_* */
    unsigned count;   /* components */
    unsigned fmt;     /* CF_* or CLR_* */
    unsigned frac;
    float scale;      /* 1 / 2^frac, set once per draw by read_format (fixed-point components) */
} attr_fmt;

typedef struct vtx_fmt {
    unsigned pnmtx, texmtx[8];   /* 1 if a direct index byte is sent */
    attr_fmt pos, nrm, clr[2], tex[8];
    unsigned nrm_index3;         /* NBT sent as three indices */
} vtx_fmt;

static unsigned comp_size(unsigned fmt)
{
    switch (fmt) {
    case CF_U8: case CF_S8: return 1;
    case CF_U16: case CF_S16: return 2;
    default: return 4;
    }
}

static unsigned color_size(unsigned fmt)
{
    switch (fmt) {
    case CLR_565: case CLR_4444: return 2;
    case CLR_888: case CLR_6666: return 3;
    default: return 4;
    }
}

static void read_format(const fzgx_gp *gp, unsigned vat, vtx_fmt *f)
{
    uint32_t lo = gp->cp[CP_VCD_LO], hi = gp->cp[CP_VCD_HI];
    uint32_t a = gp->cp[CP_VAT_A + vat], b = gp->cp[CP_VAT_B + vat], c = gp->cp[CP_VAT_C + vat];
    memset(f, 0, sizeof *f);
    f->pnmtx = bits(lo, 0, 1);
    for (int i = 0; i < 8; i++) f->texmtx[i] = bits(lo, 1 + i, 1);
    f->pos = (attr_fmt){ bits(lo, 9, 2), bits(a, 0, 1) ? 3 : 2, bits(a, 1, 3), bits(a, 4, 5), 0 };
    f->nrm = (attr_fmt){ bits(lo, 11, 2), bits(a, 9, 1) ? 9 : 3, bits(a, 10, 3), 0, 0 };
    f->nrm.frac = f->nrm.fmt == CF_S8 ? 6 : f->nrm.fmt == CF_S16 ? 14 : 0;
    f->clr[0] = (attr_fmt){ bits(lo, 13, 2), bits(a, 13, 1) ? 4 : 3, bits(a, 14, 3), 0, 0 };
    f->clr[1] = (attr_fmt){ bits(lo, 15, 2), bits(a, 17, 1) ? 4 : 3, bits(a, 18, 3), 0, 0 };
    f->nrm_index3 = bits(a, 31, 1);
    /* Texture coordinate formats are spread over the three VAT words. */
    const unsigned cnt_bit[8] = { 21, 0, 9, 18, 27, 5, 14, 23 };
    const uint32_t *word[8] = { &a, &b, &b, &b, &b, &c, &c, &c };
    for (int t = 0; t < 8; t++) {
        uint32_t w = *word[t];
        unsigned at = cnt_bit[t];
        f->tex[t].type = bits(hi, 2 * t, 2);
        f->tex[t].count = bits(w, at, 1) ? 2 : 1;
        f->tex[t].fmt = bits(w, at + 1, 3);
        f->tex[t].frac = t == 4 ? bits(c, 0, 5) : bits(w, at + 4, 5);
    }
    f->pos.scale = 1.0f / (float)(1u << f->pos.frac);
    f->nrm.scale = 1.0f / (float)(1u << f->nrm.frac);
    for (int t = 0; t < 8; t++) f->tex[t].scale = 1.0f / (float)(1u << f->tex[t].frac);
}

static unsigned attr_stream_size(const attr_fmt *a, unsigned direct_size, unsigned indices)
{
    switch (a->type) {
    case ATTR_DIRECT: return direct_size;
    case ATTR_INDEX8: return indices;
    case ATTR_INDEX16: return 2 * indices;
    default: return 0;
    }
}

static unsigned stream_size(const vtx_fmt *f)
{
    unsigned n = f->pnmtx;
    for (int i = 0; i < 8; i++) n += f->texmtx[i];
    n += attr_stream_size(&f->pos, f->pos.count * comp_size(f->pos.fmt), 1);
    n += attr_stream_size(&f->nrm, f->nrm.count * comp_size(f->nrm.fmt), (f->nrm.count == 9 && f->nrm_index3) ? 3 : 1);
    for (int i = 0; i < 2; i++) n += attr_stream_size(&f->clr[i], color_size(f->clr[i].fmt), 1);
    for (int i = 0; i < 8; i++) n += attr_stream_size(&f->tex[i], f->tex[i].count * comp_size(f->tex[i].fmt), 1);
    return n;
}

unsigned fzgx_gp_vertex_size(const fzgx_gp *gp, unsigned vat)
{
    vtx_fmt f;
    read_format(gp, vat & 7, &f);
    return stream_size(&f);
}

static float component(const uint8_t *p, unsigned fmt, float scale)
{
    switch (fmt) {
    case CF_U8: return p[0] * scale;
    case CF_S8: return (int8_t)p[0] * scale;
    case CF_U16: return rd16(p) * scale;
    case CF_S16: return (int16_t)rd16(p) * scale;
    default: {
        uint32_t u = rd32(p);
        float v;
        memcpy(&v, &u, sizeof v);
        return v;
    }
    }
}

static void color(const uint8_t *p, unsigned fmt, uint8_t out[4])
{
    switch (fmt) {
    case CLR_565: {
        uint16_t v = rd16(p);
        unsigned r = v >> 11, g = (v >> 5) & 63, b = v & 31;
        out[0] = (uint8_t)(r << 3 | r >> 2); out[1] = (uint8_t)(g << 2 | g >> 4); out[2] = (uint8_t)(b << 3 | b >> 2); out[3] = 255;
        break;
    }
    case CLR_888: case CLR_888X: out[0] = p[0]; out[1] = p[1]; out[2] = p[2]; out[3] = 255; break;
    case CLR_4444: {
        uint16_t v = rd16(p);
        out[0] = (uint8_t)((v >> 12) * 17); out[1] = (uint8_t)(((v >> 8) & 15) * 17);
        out[2] = (uint8_t)(((v >> 4) & 15) * 17); out[3] = (uint8_t)((v & 15) * 17);
        break;
    }
    case CLR_6666: {
        uint32_t v = (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
        for (int i = 0; i < 4; i++) {
            unsigned c6 = (v >> (18 - 6 * i)) & 63;
            out[i] = (uint8_t)(c6 << 2 | c6 >> 4);
        }
        break;
    }
    default: memcpy(out, p, 4); break;
    }
}

/* Where an attribute's data is: in the stream (direct) or in its array (indexed). Advances the
 * stream cursor; NULL if the array is missing. */
static void fail(fzgx_gp *gp, int error, uint32_t detail)
{
    if (gp->error) return;
    gp->error = error;
    gp->error_detail = detail;
}

static const uint8_t *attr_data(fzgx_gp *gp, const attr_fmt *a, unsigned slot, const uint8_t **cur, unsigned direct_size)
{
    const uint8_t *p = *cur;
    if (a->type == ATTR_DIRECT) {
        *cur += direct_size;
        return p;
    }
    unsigned index = a->type == ATTR_INDEX8 ? p[0] : rd16(p);
    *cur += a->type == ATTR_INDEX8 ? 1 : 2;
    if (!gp->array_base[slot]) {
        fail(gp, FZGX_GP_ERR_ARRAY, slot);
        return NULL;
    }
    return gp->array_base[slot] + (size_t)index * gp->array_stride[slot];
}

/* --- the array data a draw reads ------------------------------------------------------------------
 * A draw cache hit must know the arrays still hold what the cached vertices were built from, so the
 * bytes an indexed draw reads from them (what decode_vertex converts) are gathered and compared. */

/* Bytes one vertex reads from the arrays: the indexed attributes' elements. */
static unsigned gather_size(const vtx_fmt *f)
{
    unsigned n = 0;
    if (f->pos.type >= ATTR_INDEX8) n += f->pos.count * comp_size(f->pos.fmt);
    if (f->nrm.type >= ATTR_INDEX8) n += f->nrm.count * comp_size(f->nrm.fmt);
    for (int i = 0; i < 2; i++)
        if (f->clr[i].type >= ATTR_INDEX8) n += color_size(f->clr[i].fmt);
    for (int i = 0; i < 8; i++)
        if (f->tex[i].type >= ATTR_INDEX8) n += f->tex[i].count * comp_size(f->tex[i].fmt);
    return n;
}

/* What one vertex of a draw does to the stream: skips direct bytes, or reads an index and copies the
 * array element it names. Built once per draw, so the per-vertex loop has no format decisions. */
typedef struct gather_op {
    uint8_t kind;    /* 0 skip, 1 8-bit index, 2 16-bit index */
    uint8_t slot;
    uint16_t size;   /* bytes skipped, or bytes copied from the array */
} gather_op;

enum { GATHER_OPS = 24 };

static unsigned gather_ops(const vtx_fmt *f, gather_op *ops)
{
    unsigned n = 0;
    unsigned skip = f->pnmtx;
    for (int i = 0; i < 8; i++) skip += f->texmtx[i];
#define ATTR(a, slot_, size_)                                                                    \
    do {                                                                                         \
        const attr_fmt *a_ = (a);                                                                \
        if (a_->type == ATTR_DIRECT) {                                                           \
            skip += (size_);                                                                     \
        } else if (a_->type >= ATTR_INDEX8) {                                                    \
            if (skip) ops[n++] = (gather_op){ 0, 0, (uint16_t)skip };                            \
            skip = 0;                                                                            \
            ops[n++] = (gather_op){ a_->type == ATTR_INDEX8 ? 1 : 2, (uint8_t)(slot_), (uint16_t)(size_) }; \
        }                                                                                        \
    } while (0)
    ATTR(&f->pos, 0, f->pos.count * comp_size(f->pos.fmt));
    ATTR(&f->nrm, 1, f->nrm.count * comp_size(f->nrm.fmt));
    ATTR(&f->clr[0], 2, color_size(f->clr[0].fmt));
    ATTR(&f->clr[1], 3, color_size(f->clr[1].fmt));
    for (int t = 0; t < 8; t++) ATTR(&f->tex[t], 4 + t, f->tex[t].count * comp_size(f->tex[t].fmt));
#undef ATTR
    if (skip) ops[n++] = (gather_op){ 0, 0, (uint16_t)skip };
    return n;
}

/* The gathered bytes of the whole draw (count vertices; cur: the vertex stream after the count). */
static int gather_draw(const fzgx_gp *gp, const gather_op *ops, unsigned nops, const uint8_t *cur, unsigned count,
                       uint8_t *out)
{
    for (unsigned v = 0; v < count; v++) {
        for (unsigned k = 0; k < nops; k++) {
            const gather_op *op = &ops[k];
            if (op->kind == 0) {
                cur += op->size;
                continue;
            }
            unsigned index;
            if (op->kind == 1) {
                index = cur[0];
                cur += 1;
            } else {
                index = rd16(cur);
                cur += 2;
            }
            const uint8_t *base = gp->array_base[op->slot];
            if (!base) return -1;
            const uint8_t *src = base + (size_t)index * gp->array_stride[op->slot];
            switch (op->size) {
            case 4: memcpy(out, src, 4); break;
            case 8: memcpy(out, src, 8); break;
            case 12: memcpy(out, src, 12); break;
            default: memcpy(out, src, op->size); break;
            }
            out += op->size;
        }
    }
    return 0;
}

/* What a vertex holds before its own data: zeros, and the matrix indices the vertex does not carry,
 * which come from CP MATINDEX_A (0x30: position, texture 0-3) and MATINDEX_B (0x40: texture 4-7),
 * 6 bits each. The same for every vertex of a draw. */
static void vertex_template(const fzgx_gp *gp, fzgx_gp_vertex *v)
{
    memset(v, 0, sizeof *v);
    v->pnmtx = (uint8_t)bits(gp->cp[0x30], 0, 6);
    for (int i = 0; i < 4; i++) v->texmtx[i] = (uint8_t)bits(gp->cp[0x30], 6 + 6 * i, 6);
    for (int i = 0; i < 4; i++) v->texmtx[4 + i] = (uint8_t)bits(gp->cp[0x40], 6 * i, 6);
}

static int decode_vertex(fzgx_gp *gp, const vtx_fmt *f, const fzgx_gp_vertex *proto, const uint8_t **cur,
                         fzgx_gp_vertex *v)
{
    *v = *proto;
    if (f->pnmtx) v->pnmtx = *(*cur)++;
    for (int i = 0; i < 8; i++)
        if (f->texmtx[i]) v->texmtx[i] = *(*cur)++;
    if (f->pos.type) {
        unsigned cs = comp_size(f->pos.fmt);
        const uint8_t *p = attr_data(gp, &f->pos, 0, cur, f->pos.count * cs);
        if (!p) return -1;
        for (unsigned i = 0; i < f->pos.count; i++) v->pos[i] = component(p + i * cs, f->pos.fmt, f->pos.scale);
    }
    if (f->nrm.type) {
        /* N, or N, B, T (NBT); with three indices (NBT3) vector i is read from its own entry,
         * i * 3 components in, as if each index addressed a whole NBT entry */
        unsigned cs = comp_size(f->nrm.fmt);
        float *dst[3] = {v->nrm, v->bnm, v->tan};
        unsigned vecs = f->nrm.count / 3;
        if (vecs == 3 && f->nrm_index3 && f->nrm.type != ATTR_DIRECT) {
            for (unsigned i = 0; i < 3; i++) {
                const uint8_t *p = attr_data(gp, &f->nrm, 1, cur, 0);
                if (!p) return -1;
                for (unsigned k = 0; k < 3; k++) dst[i][k] = component(p + (i * 3 + k) * cs, f->nrm.fmt, f->nrm.scale);
            }
        } else {
            const uint8_t *p = attr_data(gp, &f->nrm, 1, cur, f->nrm.count * cs);
            if (!p) return -1;
            for (unsigned i = 0; i < vecs; i++)
                for (unsigned k = 0; k < 3; k++) dst[i][k] = component(p + (i * 3 + k) * cs, f->nrm.fmt, f->nrm.scale);
        }
    }
    for (int c = 0; c < 2; c++) {
        if (!f->clr[c].type) continue;
        const uint8_t *p = attr_data(gp, &f->clr[c], 2 + c, cur, color_size(f->clr[c].fmt));
        if (!p) return -1;
        color(p, f->clr[c].fmt, v->clr[c]);
    }
    for (int t = 0; t < 8; t++) {
        if (!f->tex[t].type) continue;
        unsigned cs = comp_size(f->tex[t].fmt);
        const uint8_t *p = attr_data(gp, &f->tex[t], 4 + t, cur, f->tex[t].count * cs);
        if (!p) return -1;
        for (unsigned i = 0; i < f->tex[t].count; i++) v->tex[t][i] = component(p + i * cs, f->tex[t].fmt, f->tex[t].scale);
    }
    return 0;
}

/* --- decode profile ---------------------------------------------------------------------------- */

fzgx_dp fzgx_dp_stats;

uint64_t fzgx_dp_now(void)
{
#ifdef __SWITCH__
    uint64_t t;
    __asm__ volatile("mrs %0, cntpct_el0" : "=r"(t)); /* the physical counter: the virtual one traps on the console */
    return t;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
#endif
}

double fzgx_dp_hz(void)
{
#ifdef __SWITCH__
    return 19200000.0;
#else
    return 1e9;
#endif
}

void fzgx_dp_enable(void)
{
    fzgx_dp_stats.on = 1;
    enum { PAIRS = 20000 };
    uint64_t t = fzgx_dp_now();
    for (int i = 0; i < PAIRS; i++) fzgx_dp_end(FZGX_DP_CP, fzgx_dp_begin());
    double pair = (double)(fzgx_dp_now() - t) / PAIRS;
    memset(&fzgx_dp_stats, 0, sizeof fzgx_dp_stats);
    fzgx_dp_stats.on = 1;
    fzgx_dp_stats.pair_ticks = pair;
}

void fzgx_dp_take(fzgx_dp *out)
{
    *out = fzgx_dp_stats;
    int on = fzgx_dp_stats.on;
    double pair = fzgx_dp_stats.pair_ticks;
    memset(&fzgx_dp_stats, 0, sizeof fzgx_dp_stats);
    fzgx_dp_stats.on = on;
    fzgx_dp_stats.pair_ticks = pair;
}

/* --- registers ------------------------------------------------------------------------------ */

static void write_bp(fzgx_gp *gp, uint32_t word)
{
    unsigned reg = word >> 24;
    uint32_t value = word & 0xFFFFFF;
    if (reg == BP_MASK_REG) {
        gp->bp_mask = value;
        return;
    }
    gp->state_serial++;
    gp->bp[reg] = (gp->bp[reg] & ~gp->bp_mask & 0xFFFFFF) | (value & gp->bp_mask) | ((uint32_t)reg << 24);
    gp->bp_mask = 0xFFFFFF;
    if (gp->bp_written) gp->bp_written(gp->user, gp, reg, gp->bp[reg] & 0xFFFFFF);
}

static void write_xf(fzgx_gp *gp, unsigned addr, uint32_t value)
{
    gp->state_serial++;
    if (addr < sizeof gp->xf / sizeof gp->xf[0]) gp->xf[addr] = value;
}

/* --- stream ---------------------------------------------------------------------------------- */

size_t fzgx_gp_run(fzgx_gp *gp, const uint8_t *data, size_t len)
{
    size_t pos = 0;
    while (pos < len && !gp->error) {
        const uint8_t *p = data + pos;
        size_t left = len - pos;
        uint8_t op = p[0];
        if (op == OP_NOP || op == OP_INVALIDATE_VC || op == OP_METRIC) {
            pos += 1;
        } else if (op == OP_LOAD_CP) {
            if (left < 6) break;
            uint64_t t0 = fzgx_dp_begin();
            unsigned reg = p[1];
            gp->cp[reg] = rd32(p + 2);
            gp->state_serial++;
            /* array registers carry GX addresses (GXSetArray): with a resolver they set the arrays */
            if (gp->resolve && reg >= CP_ARRAY_BASE && reg < CP_ARRAY_BASE + FZGX_GP_ARRAYS)
                gp->array_base[reg - CP_ARRAY_BASE] = gp->resolve(gp->user, gp->cp[reg], 0);
            else if (gp->resolve && reg >= CP_ARRAY_STRIDE && reg < CP_ARRAY_STRIDE + FZGX_GP_ARRAYS)
                gp->array_stride[reg - CP_ARRAY_STRIDE] = gp->cp[reg] & 0xFF;
            fzgx_dp_end(FZGX_DP_CP, t0);
            pos += 6;
        } else if (op == OP_LOAD_XF) {
            if (left < 5) break;
            uint32_t hdr = rd32(p + 1);
            unsigned count = (hdr >> 16) + 1, addr = hdr & 0xFFFF;
            if (left < 5 + 4 * (size_t)count) break;
            uint64_t t0 = fzgx_dp_begin();
            for (unsigned i = 0; i < count; i++) write_xf(gp, addr + i, rd32(p + 5 + 4 * i));
            fzgx_dp_end(FZGX_DP_XF, t0);
            pos += 5 + 4 * (size_t)count;
        } else if (op >= OP_LOAD_INDX_A && op <= OP_LOAD_INDX_D && (op & 7) == 0) {
            if (left < 5) break;
            uint32_t w = rd32(p + 1);
            unsigned slot = 12 + (op - OP_LOAD_INDX_A) / 8, index = w >> 16;
            unsigned size = ((w >> 12) & 0xF) + 1, addr = w & 0xFFF;
            const uint8_t *src = gp->array_base[slot];
            if (!src) {
                fail(gp, FZGX_GP_ERR_ARRAY, slot);
                break;
            }
            src += (size_t)index * gp->array_stride[slot];
            uint64_t t0 = fzgx_dp_begin();
            for (unsigned i = 0; i < size; i++) write_xf(gp, addr + i, rd32(src + 4 * i));
            fzgx_dp_end(FZGX_DP_XF, t0);
            pos += 5;
        } else if (op == OP_CALL_DL) {
            if (left < 9) break;
            uint32_t address = rd32(p + 1), size = rd32(p + 5);
            const uint8_t *list = gp->resolve ? gp->resolve(gp->user, address, size) : NULL;
            if (!list || gp->depth >= MAX_DL_DEPTH) {
                if (!gp->error) gp->error_size = size;
                fail(gp, FZGX_GP_ERR_DISPLAY_LIST, address);
                break;
            }
            if (gp->depth == 0) {
                gp->dl_address = address;
                gp->dl_size = size;
                gp->dl_pos = (uint32_t)pos;
            }
            gp->depth++;
            fzgx_gp_run(gp, list, size); /* a display list holds whole commands */
            gp->depth--;
            pos += 9;
        } else if (op == OP_LOAD_BP) {
            if (left < 5) break;
            uint64_t t0 = fzgx_dp_begin(), n0 = fzgx_dp_stats.nested;
            write_bp(gp, rd32(p + 1));
            fzgx_dp_end_bp(t0, n0);
            pos += 5;
        } else if (op >= 0x80 && op <= 0xBF) {
            if (left < 3) break;
            unsigned prim = op & 0xF8, vat = op & 7, count = rd16(p + 1);
            vtx_fmt f;
            uint64_t t0 = fzgx_dp_begin();
            read_format(gp, vat, &f);
            size_t need = 3 + (size_t)stream_size(&f) * count;
            fzgx_dp_end(FZGX_DP_FORMAT, t0);
            if (left < need) break;
            fzgx_dp_stats.draws += fzgx_dp_stats.on;
            gp->cache_offered = 0;
            if (gp->draw_cached && !(f.nrm.type >= ATTR_INDEX8 && f.nrm_index3)) {
                uint64_t tg = fzgx_dp_begin();
                unsigned gsize = gather_size(&f);
                size_t glen = (size_t)gsize * count;
                int ok = 1;
                if (glen > gp->gcap) {
                    uint8_t *grown = realloc(gp->gbuf, glen);
                    if (grown) {
                        gp->gbuf = grown;
                        gp->gcap = glen;
                    } else {
                        ok = 0;
                    }
                }
                if (ok && glen) {
                    gather_op ops[GATHER_OPS];
                    unsigned nops = gather_ops(&f, ops);
                    ok = gather_draw(gp, ops, nops, p + 3, count, gp->gbuf) == 0;
                }
                fzgx_dp_end(FZGX_DP_GATHER, tg);
                if (ok) {
                    if (gp->draw_cached(gp->user, gp, prim, vat, p + 3, need - 3, count, gp->gbuf, glen)) {
                        pos += need;
                        continue;
                    }
                    gp->cache_offered = 1;   /* a miss: the draw below is the one to cache */
                }
            }
            if (count > gp->vcap) {
                fzgx_gp_vertex *grown = realloc(gp->vbuf, sizeof *grown * count);
                if (!grown) {
                    fail(gp, FZGX_GP_ERR_MEMORY, count);
                    break;
                }
                gp->vbuf = grown;
                gp->vcap = count;
            }
            const uint8_t *cur = p + 3;
            fzgx_gp_vertex proto;
            uint64_t tv = fzgx_dp_begin();
            vertex_template(gp, &proto);
            for (unsigned i = 0; i < count && !gp->error; i++)
                if (decode_vertex(gp, &f, &proto, &cur, &gp->vbuf[i]) != 0) fail(gp, FZGX_GP_ERR_ARRAY, 0xFF);
            fzgx_dp_end(FZGX_DP_VERTEX, tv);
            fzgx_dp_stats.vin += fzgx_dp_stats.on ? count : 0;
            if (gp->error) break;
            if (gp->draw && count) gp->draw(gp->user, gp, prim, vat, gp->vbuf, count);
            pos += need;
        } else {
            if (!gp->error) {
                gp->error_depth = gp->depth;
                gp->error_pos = (uint32_t)pos;
                memset(gp->error_bytes, 0, sizeof gp->error_bytes);
                memcpy(gp->error_bytes, p, left < sizeof gp->error_bytes ? left : sizeof gp->error_bytes);
            }
            fail(gp, FZGX_GP_ERR_OPCODE, op);
        }
    }
    return pos;
}
