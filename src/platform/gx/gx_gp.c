#include "gx_gp.h"

#include <stdlib.h>
#include <stdio.h>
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
    free(gp->vfmt);
    gp->vfmt = NULL;
    free(gp->vbuf);
    gp->vbuf = NULL;
    free(gp->pbuf);
    gp->pbuf = NULL;
    gp->pcap = 0;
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

void fzgx_gp_vertex_pack(fzgx_gp_pvertex *out, const fzgx_gp_vertex *v)
{
    memcpy(out->pos, v->pos, sizeof out->pos);
    memcpy(out->nrm, v->nrm, sizeof out->nrm);
    memcpy(out->bnm, v->bnm, sizeof out->bnm);
    memcpy(out->tan, v->tan, sizeof out->tan);
    memcpy(out->clr, v->clr, sizeof out->clr);
    memcpy(out->tex, v->tex, sizeof out->tex);
    out->idx[0] = (uint32_t)v->pnmtx | (uint32_t)v->texmtx[0] << 8 | (uint32_t)v->texmtx[1] << 16 |
                  (uint32_t)v->texmtx[2] << 24;
    out->idx[1] = (uint32_t)v->texmtx[3] | (uint32_t)v->texmtx[4] << 8 |
                  (uint32_t)v->texmtx[5] << 16 | (uint32_t)v->texmtx[6] << 24;
    out->idx[2] = v->texmtx[7];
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

/* --- per-format cache and the fast vertex decode ------------------------------------------------
 * A race frame holds 13,000 draws of about four vertices each, and parsing the vertex format of each
 * (ten divisions for the fixed-point scales alone) and walking its attributes with a decision per
 * component took more of the game thread than anything else (console, 2026-12-06: 2.7 ms of 21.9 for
 * the format, 9.1 for the vertices). The format of a VAT, the size of its vertex in the stream, the gather
 * operations of the draw cache and the template vertex are kept per VAT while the CP registers that
 * determine them stay the same, and the attributes of a vertex are a short list of operations built
 * with them. decode_vertex stays as the reference: a build with FZGX_GP_VERIFY (the host tests)
 * decodes every vertex both ways and stops on the first difference. */

enum { VOP_PNMTX, VOP_TEXMTX, VOP_POS, VOP_NRM, VOP_CLR, VOP_TEX };

typedef struct vop {
    uint8_t kind;
    uint8_t src;     /* ATTR_* */
    uint8_t slot;    /* array slot of an indexed attribute */
    uint8_t fmt;     /* CF_* or CLR_* */
    uint8_t count;   /* components */
    uint8_t dst;     /* colour or texture coordinate set, texture matrix */
    uint8_t dsize;   /* bytes of a direct attribute */
    float scale;
} vop;

enum { VOP_MAX = 1 + 8 + 1 + 1 + 2 + 8 };

/* The packed vertex's matrix indices are bytes of idx: byte 0 the position/normal matrix, byte 1 + i texgen i. */
_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "the matrix index bytes are written through idx");
_Static_assert(offsetof(fzgx_gp_pvertex, bnm) == offsetof(fzgx_gp_pvertex, nrm) + 3 * sizeof(float) &&
                   offsetof(fzgx_gp_pvertex, tan) == offsetof(fzgx_gp_pvertex, nrm) + 6 * sizeof(float),
               "nrm, bnm and tan of the packed vertex are contiguous");

/* One attribute's conversion into the packed vertex: dst is where its first component goes. */
typedef void (*cvt_fn)(uint8_t *dst, const uint8_t *p, float scale);

typedef struct pop {
    cvt_fn fn;        /* NULL: the generic convert() with fmt and n */
    uint8_t src;      /* ATTR_* */
    uint8_t slot;     /* array slot of an indexed attribute */
    uint8_t dsize;    /* bytes of a direct attribute in the stream */
    uint8_t fmt;
    uint8_t n;        /* components */
    uint16_t off;     /* byte offset in the packed vertex */
    float scale;
} pop;

static void cvt_byte(uint8_t *d, const uint8_t *p, float s) { (void)s; d[0] = p[0]; }

/* Each converter does the same arithmetic as component() (an integer converted to float, then scaled), n components. */
#define CVT_FN(NAME, N, EXPR)                                                       \
    static void NAME(uint8_t *d, const uint8_t *p, float s)                        \
    {                                                                              \
        float t[N];                                                                \
        (void)s;                                                                   \
        for (unsigned i = 0; i < N; i++) t[i] = (EXPR);                            \
        memcpy(d, t, sizeof t);                                                    \
    }
#define CVT_FAMILY(N)                                                                          \
    CVT_FN(cvt_u8_##N, N, p[i] * s)                                                            \
    CVT_FN(cvt_s8_##N, N, (int8_t)p[i] * s)                                                    \
    CVT_FN(cvt_u16_##N, N, rd16(p + 2 * i) * s)                                                \
    CVT_FN(cvt_s16_##N, N, (int16_t)rd16(p + 2 * i) * s)                                       \
    CVT_FN(cvt_f32_##N, N, ({ uint32_t u = rd32(p + 4 * i); float f; memcpy(&f, &u, sizeof f); f; }))
CVT_FAMILY(1)
CVT_FAMILY(2)
CVT_FAMILY(3)

static cvt_fn cvt_pick(unsigned fmt, unsigned n)
{
    if (n < 1 || n > 3) return NULL;
    static const cvt_fn table[5][3] = {
        { cvt_u8_1, cvt_u8_2, cvt_u8_3 },   { cvt_s8_1, cvt_s8_2, cvt_s8_3 },   { cvt_u16_1, cvt_u16_2, cvt_u16_3 },
        { cvt_s16_1, cvt_s16_2, cvt_s16_3 }, { cvt_f32_1, cvt_f32_2, cvt_f32_3 },
    };
    return fmt <= CF_F32 ? table[fmt][n - 1] : table[CF_F32][n - 1];
}

static void cvt_clr565(uint8_t *d, const uint8_t *p, float s) { (void)s; color(p, CLR_565, d); }
static void cvt_clr888(uint8_t *d, const uint8_t *p, float s) { (void)s; color(p, CLR_888, d); }
static void cvt_clr4444(uint8_t *d, const uint8_t *p, float s) { (void)s; color(p, CLR_4444, d); }
static void cvt_clr6666(uint8_t *d, const uint8_t *p, float s) { (void)s; color(p, CLR_6666, d); }
static void cvt_clr8888(uint8_t *d, const uint8_t *p, float s) { (void)s; color(p, CLR_8888, d); }

static cvt_fn cvt_pick_color(unsigned fmt)
{
    switch (fmt) {
    case CLR_565: return cvt_clr565;
    case CLR_888: case CLR_888X: return cvt_clr888;
    case CLR_4444: return cvt_clr4444;
    case CLR_6666: return cvt_clr6666;
    default: return cvt_clr8888;
    }
}

int fzgx_gp_no_fmt_reuse;

typedef struct vfmt_entry {
    uint32_t key[7];             /* CP 0x30 0x40 0x50 0x60 and the VAT's three words when this was built */
    int valid;
    int complex;                 /* NBT with three indices: decoded by decode_vertex */
    vtx_fmt f;
    unsigned stream;             /* bytes of one vertex in the stream */
    unsigned gsize;              /* bytes of one vertex read from the arrays (indexed attributes) */
    unsigned nops;
    gather_op ops[GATHER_OPS];
    fzgx_gp_vertex proto;
    unsigned nvop;
    vop prog[VOP_MAX];
    fzgx_gp_pvertex pproto;      /* proto, packed */
    unsigned npop;
    pop pprog[VOP_MAX];          /* the same operations, each with its converter and where it writes in the packed vertex */
    uint32_t serial;             /* gp->cp_serial when key was last checked against the registers */
    unsigned s16_ntex;           /* the format of the selection screens: direct s16 position (x3) and normal (x3), then this many (1 to 3)
                                  * direct s16x2 texture coordinates, nothing else: decoded by decode_draw_s16; 0 for any other format */
    unsigned f32_ntex;           /* the format of the race models: direct f32 position (x3) and normal (x3), a direct RGBA8 colour 0 when
                                  * f32_clr is set, then this many (1 to 3) direct f32x2 texture coordinates, nothing else: decoded by
                                  * decode_draw_f32; 0 for any other format */
    unsigned f32_clr;
} vfmt_entry;

/* The program writes the normal's nine components as one run of floats. */
_Static_assert(offsetof(fzgx_gp_vertex, bnm) == offsetof(fzgx_gp_vertex, nrm) + 3 * sizeof(float) &&
                   offsetof(fzgx_gp_vertex, tan) == offsetof(fzgx_gp_vertex, nrm) + 6 * sizeof(float),
               "nrm, bnm and tan are contiguous");

static void vfmt_build(fzgx_gp *gp, unsigned vat, vfmt_entry *e)
{
    read_format(gp, vat, &e->f);
    const vtx_fmt *f = &e->f;
    e->stream = stream_size(f);
    e->gsize = gather_size(f);
    e->nops = gather_ops(f, e->ops);
    vertex_template(gp, &e->proto);
    e->complex = f->nrm.type >= ATTR_INDEX8 && f->nrm.count == 9 && f->nrm_index3;
    unsigned n = 0;
    if (f->pnmtx) e->prog[n++] = (vop){ VOP_PNMTX, ATTR_DIRECT, 0, 0, 0, 0, 1, 0 };
    for (unsigned i = 0; i < 8; i++)
        if (f->texmtx[i]) e->prog[n++] = (vop){ VOP_TEXMTX, ATTR_DIRECT, 0, 0, 0, (uint8_t)i, 1, 0 };
    if (f->pos.type)
        e->prog[n++] = (vop){ VOP_POS, (uint8_t)f->pos.type, 0, (uint8_t)f->pos.fmt, (uint8_t)f->pos.count, 0,
                              (uint8_t)(f->pos.count * comp_size(f->pos.fmt)), f->pos.scale };
    if (f->nrm.type && !e->complex)
        e->prog[n++] = (vop){ VOP_NRM, (uint8_t)f->nrm.type, 1, (uint8_t)f->nrm.fmt, (uint8_t)f->nrm.count, 0,
                              (uint8_t)(f->nrm.count * comp_size(f->nrm.fmt)), f->nrm.scale };
    for (unsigned c = 0; c < 2; c++)
        if (f->clr[c].type)
            e->prog[n++] = (vop){ VOP_CLR, (uint8_t)f->clr[c].type, (uint8_t)(2 + c), (uint8_t)f->clr[c].fmt, 0,
                                  (uint8_t)c, (uint8_t)color_size(f->clr[c].fmt), 0 };
    for (unsigned t = 0; t < 8; t++)
        if (f->tex[t].type)
            e->prog[n++] = (vop){ VOP_TEX, (uint8_t)f->tex[t].type, (uint8_t)(4 + t), (uint8_t)f->tex[t].fmt,
                                  (uint8_t)f->tex[t].count, (uint8_t)t,
                                  (uint8_t)(f->tex[t].count * comp_size(f->tex[t].fmt)), f->tex[t].scale };
    e->nvop = n;

    fzgx_gp_vertex_pack(&e->pproto, &e->proto);
    unsigned m = 0;
    const unsigned idx = offsetof(fzgx_gp_pvertex, idx);
    if (f->pnmtx) e->pprog[m++] = (pop){ cvt_byte, ATTR_DIRECT, 0, 1, 0, 1, (uint16_t)idx, 0 };
    for (unsigned i = 0; i < 8; i++)
        if (f->texmtx[i]) e->pprog[m++] = (pop){ cvt_byte, ATTR_DIRECT, 0, 1, 0, 1, (uint16_t)(idx + 1 + i), 0 };
    if (f->pos.type) {
        unsigned cs = comp_size(f->pos.fmt);
        e->pprog[m++] = (pop){ cvt_pick(f->pos.fmt, f->pos.count), (uint8_t)f->pos.type, 0, (uint8_t)(f->pos.count * cs),
                               (uint8_t)f->pos.fmt, (uint8_t)f->pos.count, (uint16_t)offsetof(fzgx_gp_pvertex, pos), f->pos.scale };
    }
    if (f->nrm.type && !e->complex) {
        unsigned cs = comp_size(f->nrm.fmt);
        e->pprog[m++] = (pop){ cvt_pick(f->nrm.fmt, f->nrm.count), (uint8_t)f->nrm.type, 1, (uint8_t)(f->nrm.count * cs),
                               (uint8_t)f->nrm.fmt, (uint8_t)f->nrm.count, (uint16_t)offsetof(fzgx_gp_pvertex, nrm), f->nrm.scale };
    }
    for (unsigned c = 0; c < 2; c++)
        if (f->clr[c].type)
            e->pprog[m++] = (pop){ cvt_pick_color(f->clr[c].fmt), (uint8_t)f->clr[c].type, (uint8_t)(2 + c),
                                   (uint8_t)color_size(f->clr[c].fmt), (uint8_t)f->clr[c].fmt, 4,
                                   (uint16_t)(offsetof(fzgx_gp_pvertex, clr) + 4 * c), 0 };
    for (unsigned t = 0; t < 8; t++)
        if (f->tex[t].type) {
            unsigned cs = comp_size(f->tex[t].fmt);
            e->pprog[m++] = (pop){ cvt_pick(f->tex[t].fmt, f->tex[t].count), (uint8_t)f->tex[t].type, (uint8_t)(4 + t),
                                   (uint8_t)(f->tex[t].count * cs), (uint8_t)f->tex[t].fmt, (uint8_t)f->tex[t].count,
                                   (uint16_t)(offsetof(fzgx_gp_pvertex, tex) + 8 * t), f->tex[t].scale };
        }
    e->npop = m;

    e->s16_ntex = 0;
    if (!e->complex && !f->pnmtx && f->pos.type == ATTR_DIRECT && f->pos.fmt == CF_S16 && f->pos.count == 3 &&
        f->nrm.type == ATTR_DIRECT && f->nrm.fmt == CF_S16 && f->nrm.count == 3 && !f->clr[0].type && !f->clr[1].type) {
        unsigned nt = 0, other = 0;
        for (unsigned i = 0; i < 8; i++) other |= f->texmtx[i];
        while (nt < 3 && f->tex[nt].type == ATTR_DIRECT && f->tex[nt].fmt == CF_S16 && f->tex[nt].count == 2) nt++;
        for (unsigned t = nt; t < 8; t++) other |= f->tex[t].type;
        if (nt && !other) e->s16_ntex = nt;
    }
    e->f32_ntex = e->f32_clr = 0;
    if (!e->complex && !f->pnmtx && f->pos.type == ATTR_DIRECT && f->pos.fmt == CF_F32 && f->pos.count == 3 &&
        f->nrm.type == ATTR_DIRECT && f->nrm.fmt == CF_F32 && f->nrm.count == 3 && !f->clr[1].type &&
        (!f->clr[0].type || (f->clr[0].type == ATTR_DIRECT && f->clr[0].fmt == CLR_8888))) {
        unsigned nt = 0, other = 0;
        for (unsigned i = 0; i < 8; i++) other |= f->texmtx[i];
        while (nt < 3 && f->tex[nt].type == ATTR_DIRECT && f->tex[nt].fmt == CF_F32 && f->tex[nt].count == 2) nt++;
        for (unsigned t = nt; t < 8; t++) other |= f->tex[t].type;
        if (nt && !other) {
            e->f32_ntex = nt;
            e->f32_clr = f->clr[0].type != 0;
        }
    }
}

/* The decode state of VAT vat for the current registers, rebuilt when one of them changed. */
static vfmt_entry *vfmt_get(fzgx_gp *gp, unsigned vat)
{
    if (!gp->vfmt) {
        gp->vfmt = calloc(8, sizeof(vfmt_entry));
        if (!gp->vfmt) return NULL;
    }
    vfmt_entry *e = &((vfmt_entry *)gp->vfmt)[vat];
    if (e->valid && e->serial == gp->cp_serial && !fzgx_gp_no_fmt_reuse) {   /* no CP register changed since the key was checked */
        fzgx_dp_stats.fmt_reused += fzgx_dp_stats.on;
        return e;
    }
    const uint32_t key[7] = { gp->cp[0x30], gp->cp[0x40], gp->cp[CP_VCD_LO], gp->cp[CP_VCD_HI], gp->cp[CP_VAT_A + vat],
                              gp->cp[CP_VAT_B + vat], gp->cp[CP_VAT_C + vat] };
    if (e->valid && memcmp(e->key, key, sizeof key) == 0) {
        e->serial = gp->cp_serial;
        return e;
    }
    vfmt_build(gp, vat, e);
    memcpy(e->key, key, sizeof key);
    e->valid = 1;
    e->serial = gp->cp_serial;
    return e;
}

/* --- vertex format mix (profile only) ---------------------------------------------------------- */

enum { FS_MAX = 24 };
typedef struct fs_entry {
    uint32_t key[7];
    vtx_fmt f;
    int complex;
    uint64_t draws, vertices, ticks;
} fs_entry;
static fs_entry g_fs[FS_MAX];
static unsigned g_nfs;

static void fs_note(const vfmt_entry *e, unsigned count, uint64_t ticks)
{
    unsigned i = 0;
    while (i < g_nfs && memcmp(g_fs[i].key, e->key, sizeof e->key) != 0) i++;
    if (i == g_nfs) {
        if (g_nfs == FS_MAX) return;
        memset(&g_fs[i], 0, sizeof g_fs[i]);
        memcpy(g_fs[i].key, e->key, sizeof e->key);
        g_fs[i].f = e->f;
        g_fs[i].complex = e->complex;
        g_nfs++;
    }
    g_fs[i].draws++;
    g_fs[i].vertices += count;
    g_fs[i].ticks += ticks;
}

static int fs_attr(char *b, size_t n, const char *name, const attr_fmt *a, int color)
{
    static const char *const T[4] = {"-", "D", "i8", "i16"};
    static const char *const C[5] = {"u8", "s8", "u16", "s16", "f32"};
    static const char *const K[6] = {"565", "888", "888x", "4444", "6666", "8888"};
    if (a->type == ATTR_NONE) return 0;
    if (color) return snprintf(b, n, " %s %s %s", name, T[a->type & 3], K[a->fmt < 6 ? a->fmt : 5]);
    return snprintf(b, n, " %s %s %sx%u", name, T[a->type & 3], C[a->fmt < 5 ? a->fmt : 4], a->count);
}

unsigned fzgx_dp_formats_take(fzgx_dp_format *out, unsigned max)
{
    unsigned order[FS_MAX], n = g_nfs;
    for (unsigned i = 0; i < n; i++) order[i] = i;
    for (unsigned i = 1; i < n; i++) { /* insertion sort, most draws first */
        unsigned v = order[i], j = i;
        while (j && g_fs[order[j - 1]].draws < g_fs[v].draws) { order[j] = order[j - 1]; j--; }
        order[j] = v;
    }
    unsigned m = n < max ? n : max;
    for (unsigned k = 0; k < m; k++) {
        const fs_entry *e = &g_fs[order[k]];
        const vtx_fmt *f = &e->f;
        char *b = out[k].text;
        size_t sz = sizeof out[k].text;
        int w = 0;
        unsigned tm = 0;
        for (unsigned i = 0; i < 8; i++) tm |= f->texmtx[i] << i;
        w += snprintf(b + w, sz - (size_t)w, "pnmtx %u texmtx 0x%02x;", f->pnmtx, tm);
        w += fs_attr(b + w, sz - (size_t)w, "pos", &f->pos, 0);
        w += fs_attr(b + w, sz - (size_t)w, "nrm", &f->nrm, 0);
        w += fs_attr(b + w, sz - (size_t)w, "clr0", &f->clr[0], 1);
        w += fs_attr(b + w, sz - (size_t)w, "clr1", &f->clr[1], 1);
        for (unsigned t = 0; t < 8 && (size_t)w < sz; t++) {
            char name[8];
            snprintf(name, sizeof name, "tex%u", t);
            w += fs_attr(b + w, sz - (size_t)w, name, &f->tex[t], 0);
        }
        out[k].complex = e->complex;
        out[k].draws = e->draws;
        out[k].vertices = e->vertices;
        out[k].ticks = e->ticks;
    }
    g_nfs = 0;
    return m;
}

static void convert(float *dst, const uint8_t *p, unsigned n, unsigned fmt, float scale)
{
    switch (fmt) {
    case CF_U8: for (unsigned i = 0; i < n; i++) dst[i] = p[i] * scale; break;
    case CF_S8: for (unsigned i = 0; i < n; i++) dst[i] = (int8_t)p[i] * scale; break;
    case CF_U16: for (unsigned i = 0; i < n; i++) dst[i] = rd16(p + 2 * i) * scale; break;
    case CF_S16: for (unsigned i = 0; i < n; i++) dst[i] = (int16_t)rd16(p + 2 * i) * scale; break;
    default:
        for (unsigned i = 0; i < n; i++) {
            uint32_t u = rd32(p + 4 * i);
            memcpy(&dst[i], &u, sizeof u);
        }
        break;
    }
}

static int decode_vertex_fast(fzgx_gp *gp, const vfmt_entry *e, const uint8_t **cur, fzgx_gp_vertex *v)
{
    *v = e->proto;
    const uint8_t *c = *cur;
    for (unsigned k = 0; k < e->nvop; k++) {
        const vop *op = &e->prog[k];
        if (op->kind == VOP_PNMTX) {
            v->pnmtx = *c++;
            continue;
        }
        if (op->kind == VOP_TEXMTX) {
            v->texmtx[op->dst] = *c++;
            continue;
        }
        const uint8_t *p;
        if (op->src == ATTR_DIRECT) {
            p = c;
            c += op->dsize;
        } else {
            unsigned index;
            if (op->src == ATTR_INDEX8) {
                index = c[0];
                c += 1;
            } else {
                index = rd16(c);
                c += 2;
            }
            const uint8_t *base = gp->array_base[op->slot];
            if (!base) {
                fail(gp, FZGX_GP_ERR_ARRAY, op->slot);
                return -1;
            }
            p = base + (size_t)index * gp->array_stride[op->slot];
        }
        switch (op->kind) {
        case VOP_POS: convert(v->pos, p, op->count, op->fmt, op->scale); break;
        case VOP_NRM: convert(v->nrm, p, op->count, op->fmt, op->scale); break;
        case VOP_CLR: color(p, op->fmt, v->clr[op->dst]); break;
        default: convert(v->tex[op->dst], p, op->count, op->fmt, op->scale); break;
        }
    }
    *cur = c;
    return 0;
}

/* The format of the selection screens (vfmt_entry.s16_ntex): every component is a direct big-endian s16 converted as convert() does
 * (the integer to float, then the scale), written straight into the vertex, without a converter call for each attribute. */
static void decode_draw_s16(const vfmt_entry *e, const uint8_t *cur, unsigned count, fzgx_gp_pvertex *out)
{
    const float ps = e->f.pos.scale, ns = e->f.nrm.scale;
    const unsigned nt = e->s16_ntex, stride = e->stream;
    float ts[3];
    for (unsigned t = 0; t < nt; t++) ts[t] = e->f.tex[t].scale;
    for (unsigned i = 0; i < count; i++, cur += stride) {
        fzgx_gp_pvertex *v = &out[i];
        *v = e->pproto;
        v->pos[0] = (int16_t)rd16(cur) * ps;
        v->pos[1] = (int16_t)rd16(cur + 2) * ps;
        v->pos[2] = (int16_t)rd16(cur + 4) * ps;
        v->nrm[0] = (int16_t)rd16(cur + 6) * ns;
        v->nrm[1] = (int16_t)rd16(cur + 8) * ns;
        v->nrm[2] = (int16_t)rd16(cur + 10) * ns;
        const uint8_t *tp = cur + 12;
        for (unsigned t = 0; t < nt; t++, tp += 4) {
            v->tex[t][0] = (int16_t)rd16(tp) * ts[t];
            v->tex[t][1] = (int16_t)rd16(tp + 2) * ts[t];
        }
    }
}

/* The format of the race models (vfmt_entry.f32_ntex): every component is a direct big-endian f32, copied with its bytes
 * swapped as the f32 converters do (no scale), and the colour is four bytes in the stream's order; written straight into the
 * vertex, without a converter call for each attribute. A two-player race draws 15,700 draws of 4.5 vertices a frame, a third
 * of them in the four formats of this family. */
static inline float rdf32(const uint8_t *p)
{
    uint32_t u = rd32(p);
    float f;
    memcpy(&f, &u, sizeof f);
    return f;
}

static void decode_draw_f32(const vfmt_entry *e, const uint8_t *cur, unsigned count, fzgx_gp_pvertex *out)
{
    const unsigned nt = e->f32_ntex, clr = e->f32_clr, stride = e->stream;
    for (unsigned i = 0; i < count; i++, cur += stride) {
        fzgx_gp_pvertex *v = &out[i];
        *v = e->pproto;
        for (unsigned k = 0; k < 3; k++) v->pos[k] = rdf32(cur + 4 * k);
        for (unsigned k = 0; k < 3; k++) v->nrm[k] = rdf32(cur + 12 + 4 * k);
        const uint8_t *tp = cur + 24;
        if (clr) {
            memcpy(v->clr[0], tp, 4);
            tp += 4;
        }
        for (unsigned t = 0; t < nt; t++, tp += 8) {
            v->tex[t][0] = rdf32(tp);
            v->tex[t][1] = rdf32(tp + 4);
        }
    }
}

/* Decodes count vertices of a draw straight into packed vertices; -1 with the error set when an array is missing.
 * The arrays an indexed attribute reads are looked up once for the draw. */
static int decode_draw_packed(fzgx_gp *gp, const vfmt_entry *e, const uint8_t *cur, unsigned count, fzgx_gp_pvertex *out)
{
    if (!count) return 0;
    if (e->s16_ntex) {
        fzgx_dp_stats.s16_draws += fzgx_dp_stats.on;
        decode_draw_s16(e, cur, count, out);
        return 0;
    }
    if (e->f32_ntex) {
        fzgx_dp_stats.f32_draws += fzgx_dp_stats.on;
        decode_draw_f32(e, cur, count, out);
        return 0;
    }
    const uint8_t *base[VOP_MAX];
    uint32_t stride[VOP_MAX];
    for (unsigned k = 0; k < e->npop; k++) {
        const pop *op = &e->pprog[k];
        if (op->src == ATTR_DIRECT) continue;
        base[k] = gp->array_base[op->slot];
        stride[k] = gp->array_stride[op->slot];
        if (!base[k]) {
            fail(gp, FZGX_GP_ERR_ARRAY, op->slot);
            return -1;
        }
    }
    for (unsigned i = 0; i < count; i++) {
        uint8_t *v = (uint8_t *)&out[i];
        out[i] = e->pproto;
        for (unsigned k = 0; k < e->npop; k++) {
            const pop *op = &e->pprog[k];
            const uint8_t *p;
            if (op->src == ATTR_DIRECT) {
                p = cur;
                cur += op->dsize;
            } else {
                unsigned index;
                if (op->src == ATTR_INDEX8) {
                    index = cur[0];
                    cur += 1;
                } else {
                    index = rd16(cur);
                    cur += 2;
                }
                p = base[k] + (size_t)index * stride[k];
            }
            if (op->fn) op->fn(v + op->off, p, op->scale);
            else convert((float *)(v + op->off), p, op->n, op->fmt, op->scale);
        }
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
    /* A write that leaves the register as it was changes nothing the state is built from (what the callback does
     * with it, a copy or a texture load, does not depend on that), so the draws around it keep their state. */
    uint32_t next = (gp->bp[reg] & ~gp->bp_mask & 0xFFFFFF) | (value & gp->bp_mask) | ((uint32_t)reg << 24);
    if (next != gp->bp[reg]) {
        gp->state_serial++;
        gp->bp[reg] = next;
    } else {
        fzgx_dp_stats.bp_same += fzgx_dp_stats.on;
    }
    gp->bp_mask = 0xFFFFFF;
    if (gp->bp_written) gp->bp_written(gp->user, gp, reg, gp->bp[reg] & 0xFFFFFF);
}

static void write_xf(fzgx_gp *gp, unsigned addr, uint32_t value)
{
    fzgx_dp_stats.xf_words += fzgx_dp_stats.on;
    if (addr < sizeof gp->xf / sizeof gp->xf[0]) {
        if (gp->xf[addr] == value) {
            fzgx_dp_stats.xf_same += fzgx_dp_stats.on;
            return;
        }
        gp->xf[addr] = value;
        if (gp->xf_dirty_hi <= gp->xf_dirty_lo) {
            gp->xf_dirty_lo = addr;
            gp->xf_dirty_hi = addr + 1;
        } else {
            if (addr < gp->xf_dirty_lo) gp->xf_dirty_lo = addr;
            if (addr + 1 > gp->xf_dirty_hi) gp->xf_dirty_hi = addr + 1;
        }
    }
    gp->state_serial++;
    gp->xf_serial++;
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
            uint32_t cpv = rd32(p + 2);
            if (gp->cp[reg] != cpv) {
                gp->cp[reg] = cpv;
                gp->state_serial++;
                gp->cp_serial++;
                if (reg == CP_VCD_LO) gp->xf_serial++;
            }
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
            if (gp->depth == 0 && gp->dl_check) gp->dl_check(gp->user, address, size, list);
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
            uint64_t t0 = fzgx_dp_begin();
            vfmt_entry *fe = vfmt_get(gp, vat);
            if (!fe) {
                fail(gp, FZGX_GP_ERR_MEMORY, 0);
                break;
            }
            const vtx_fmt *f = &fe->f;
            size_t need = 3 + (size_t)fe->stream * count;
            fzgx_dp_end(FZGX_DP_FORMAT, t0);
            if (left < need) break;
            if (gp->skip_draws) {
                pos += need;
                continue;
            }
            fzgx_dp_stats.draws += fzgx_dp_stats.on;
            gp->cache_offered = 0;
            if (gp->draw_cached && !gp->no_draw_cache && !gp->cache_hold_off && !(f->nrm.type >= ATTR_INDEX8 && f->nrm_index3)) {
                uint64_t tg = fzgx_dp_begin();
                size_t glen = (size_t)fe->gsize * count;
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
                if (ok && glen) ok = gather_draw(gp, fe->ops, fe->nops, p + 3, count, gp->gbuf) == 0;
                fzgx_dp_end(FZGX_DP_GATHER, tg);
                if (ok) {
                    if (gp->draw_cached(gp->user, gp, prim, vat, p + 3, need - 3, count, gp->gbuf, glen)) {
                        pos += need;
                        continue;
                    }
                    gp->cache_offered = 1;   /* a miss: the draw below is the one to cache */
                }
            }
            const uint8_t *cur = p + 3;
            if (gp->draw_packed) {
                /* Where the vertices go: the receiver's own storage when it gives some (the recorder's frame, so that the draw
                 * is not copied there afterwards), else the decoder's buffer. */
                fzgx_gp_pvertex *dst = gp->draw_dst ? gp->draw_dst(gp->user, count) : NULL;
                if (!dst && count > gp->pcap) {
                    fzgx_gp_pvertex *grown = realloc(gp->pbuf, sizeof *grown * count);
                    if (!grown) {
                        fail(gp, FZGX_GP_ERR_MEMORY, count);
                        break;
                    }
                    gp->pbuf = grown;
                    gp->pcap = count;
                }
                if (!dst) dst = gp->pbuf;
                uint64_t tv = fzgx_dp_begin();
                int rc = 0;
                if (fe->complex) {
                    for (unsigned i = 0; i < count && rc == 0; i++) {
                        fzgx_gp_vertex tmp;
                        rc = decode_vertex(gp, f, &fe->proto, &cur, &tmp);
                        if (rc == 0) fzgx_gp_vertex_pack(&dst[i], &tmp);
                    }
                } else {
                    rc = decode_draw_packed(gp, fe, cur, count, dst);
                }
                if (rc != 0) fail(gp, FZGX_GP_ERR_ARRAY, 0xFF);
#ifdef FZGX_GP_VERIFY
                if (rc == 0 && !fe->complex) {
                    const uint8_t *c2 = cur;
                    for (unsigned i = 0; i < count; i++) {
                        fzgx_gp_vertex ref;
                        fzgx_gp_pvertex rp;
                        if (decode_vertex(gp, f, &fe->proto, &c2, &ref) != 0) {
                            fail(gp, FZGX_GP_ERR_ARRAY, 0xFD);
                            break;
                        }
                        fzgx_gp_vertex_pack(&rp, &ref);
                        if (memcmp(&rp, &dst[i], sizeof rp) != 0) {
                            fail(gp, FZGX_GP_ERR_ARRAY, 0xFD);
                            break;
                        }
                    }
                    if (!gp->error && c2 != cur + (size_t)fe->stream * count) fail(gp, FZGX_GP_ERR_ARRAY, 0xFC);
                }
#endif
                if (tv) fs_note(fe, count, fzgx_dp_now() - tv);
                fzgx_dp_end(FZGX_DP_VERTEX, tv);
                fzgx_dp_stats.vin += fzgx_dp_stats.on ? count : 0;
                if (gp->error) break;
                if (count) gp->draw_packed(gp->user, gp, prim, vat, dst, count);
                pos += need;
                continue;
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
            uint64_t tv = fzgx_dp_begin();
            for (unsigned i = 0; i < count && !gp->error; i++) {
#ifdef FZGX_GP_VERIFY
                const uint8_t *start = cur;
#endif
                int rc = fe->complex ? decode_vertex(gp, f, &fe->proto, &cur, &gp->vbuf[i])
                                     : decode_vertex_fast(gp, fe, &cur, &gp->vbuf[i]);
                if (rc != 0) fail(gp, FZGX_GP_ERR_ARRAY, 0xFF);
#ifdef FZGX_GP_VERIFY
                if (rc == 0 && !fe->complex) {
                    fzgx_gp_vertex ref;
                    const uint8_t *c2 = start;
                    if (decode_vertex(gp, f, &fe->proto, &c2, &ref) != 0 || c2 != cur ||
                        memcmp(&ref, &gp->vbuf[i], sizeof ref) != 0)
                        fail(gp, FZGX_GP_ERR_ARRAY, 0xFD);
                }
#endif
            }
            if (tv) fs_note(fe, count, fzgx_dp_now() - tv);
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
