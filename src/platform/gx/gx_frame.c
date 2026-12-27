#include "gx_frame.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>


static uint32_t bits(uint32_t v, unsigned lo, unsigned n) { return (v >> lo) & ((1u << n) - 1); }

static float xf_float(const fzgx_gp *gp, unsigned reg)
{
    float f;
    memcpy(&f, &gp->xf[reg], sizeof f);
    return f;
}

static int grow(void **p, size_t *cap, size_t need, size_t elem)
{
    if (need <= *cap) return 0;
    size_t n = *cap ? *cap : 256;
    while (n < need) n *= 2;
    void *q = realloc(*p, n * elem);
    if (!q) return -1;
    *p = q;
    *cap = n;
    return 0;
}

void fzgx_frame_reset(fzgx_frame *f)
{
    f->nv = f->ni = f->ns = f->nc = f->nxf = 0;
    f->oom = 0;
    f->tex_invalidated = 0;
}

void fzgx_frame_free(fzgx_frame *f)
{
    free(f->v);
    free(f->idx);
    free(f->s);
    free(f->xf);
    free(f->c);
    memset(f, 0, sizeof *f);
}

static int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : (v > hi ? hi : v); }

static float clampf(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

void fzgx_fr_raster_from(const fzgx_gp *gp, fzgx_fr_raster *o)
{
    memset(o, 0, sizeof *o);
    const uint32_t *bp = gp->bp;
    o->cull = (uint8_t)bits(bp[0x00], 14, 2);
    o->z_test = (uint8_t)bits(bp[0x40], 0, 1);
    o->z_func = (uint8_t)bits(bp[0x40], 1, 3);
    o->z_write = (uint8_t)bits(bp[0x40], 4, 1);
    o->blend = (uint8_t)bits(bp[0x41], 0, 1);
    o->logic = (uint8_t)bits(bp[0x41], 1, 1);
    o->color_write = (uint8_t)bits(bp[0x41], 3, 1);
    o->alpha_write = (uint8_t)bits(bp[0x41], 4, 1);
    o->dst_factor = (uint8_t)bits(bp[0x41], 5, 3);
    o->src_factor = (uint8_t)bits(bp[0x41], 8, 3);
    o->subtract = (uint8_t)bits(bp[0x41], 11, 1);
    o->logic_op = (uint8_t)bits(bp[0x41], 12, 4);
    o->line_width = (uint8_t)bits(bp[0x22], 0, 8);
    o->point_size = (uint8_t)bits(bp[0x22], 8, 8);

    /* GX maps x_ndc to ox - 342 + x_ndc * sx (sx = w / 2) and y_ndc to oy - 342 + y_ndc * sy
     * (sy = -h / 2), then subtracts the scissor box offset (BP 0x59) from the window position: the
     * offset moves the drawing, not only the scissor box (menus draw each item at the origin of
     * its own offset). deko3d puts NDC +1 at the viewport's top row, as GX does, so the viewport
     * starts at (c - sx) with width 2 sx, and at (c + sy) with height -2 sy. Depth: z_window =
     * oz + z_ndc * sz over z_ndc in -1..0, which the vertex shader maps to 0..1. */
    /* the offset register holds (offset + 342) / 2 */
    int32_t offx = (int32_t)bits(bp[0x59], 0, 10) * 2, offy = (int32_t)bits(bp[0x59], 10, 10) * 2;
    float sx = xf_float(gp, 0x101A), sy = xf_float(gp, 0x101B), sz = xf_float(gp, 0x101C);
    float ox = xf_float(gp, 0x101D) - (float)offx, oy = xf_float(gp, 0x101E) - (float)offy;
    float oz = xf_float(gp, 0x101F);
    o->vp_x = ox - sx;
    o->vp_w = 2.0f * sx;
    o->vp_y = oy + sy;
    o->vp_h = -2.0f * sy;
    o->vp_near = clampf((oz - sz) / 16777215.0f);
    o->vp_far = clampf(oz / 16777215.0f);

    /* Scissor corners carry +342, as offx/offy do. */
    int32_t x0 = (int32_t)bits(bp[0x20], 12, 11), y0 = (int32_t)bits(bp[0x20], 0, 11);
    int32_t x1 = (int32_t)bits(bp[0x21], 12, 11), y1 = (int32_t)bits(bp[0x21], 0, 11);
    int32_t l = clampi(x0 - offx, 0, FZGX_EFB_W), t = clampi(y0 - offy, 0, FZGX_EFB_H);
    int32_t r = clampi(x1 - offx + 1, 0, FZGX_EFB_W), b = clampi(y1 - offy + 1, 0, FZGX_EFB_H);
    o->sc_x = l;
    o->sc_y = t;
    o->sc_w = r > l ? r - l : 0;
    o->sc_h = b > t ? b - t : 0;
}

/* BP registers of texture map n: maps 0-3 at 0x80 + n ..., maps 4-7 at 0xA0 + (n - 4) ... */
static unsigned tex_reg(unsigned base, unsigned n) { return base + (n < 4 ? n : 0x20 + (n - 4)); }

static void texture_from(const fzgx_recorder *r, unsigned n, fzgx_fr_texture *t)
{
    const uint32_t *bp = r->gp->bp;
    uint32_t mode0 = bp[tex_reg(0x80, n)];
    uint32_t mode1 = bp[tex_reg(0x84, n)];
    uint32_t image0 = bp[tex_reg(0x88, n)];
    uint32_t image3 = bp[tex_reg(0x94, n)];
    uint32_t tlut = bp[tex_reg(0x98, n)];
    memset(t, 0, sizeof *t);
    t->address = bits(image3, 0, 24) << 5;
    t->width = (uint16_t)(bits(image0, 0, 10) + 1);
    t->height = (uint16_t)(bits(image0, 10, 10) + 1);
    t->format = (uint8_t)bits(image0, 20, 4);
    t->wrap_s = (uint8_t)bits(mode0, 0, 2);
    t->wrap_t = (uint8_t)bits(mode0, 2, 2);
    t->mag_linear = (uint8_t)bits(mode0, 4, 1);
    t->min_filter = (uint8_t)bits(mode0, 5, 3);
    /* the chain in memory is as long as the max LOD says; a min filter without a mip mode (0 and 4, 3 and 7 are
     * reserved) reads the base level only */
    unsigned mip_mode = t->min_filter & 3u;
    t->levels = 1;
    if (mip_mode == 1 || mip_mode == 2) {
        unsigned chain = 1, big = t->width > t->height ? t->width : t->height;
        while (big >>= 1) chain++;
        unsigned want = bits(mode1, 8, 8) / 16 + 1;
        t->levels = (uint8_t)(want < chain ? want : chain);
        if (t->levels > 1) {
            t->min_lod = (uint8_t)bits(mode1, 0, 8);
            t->max_lod = (uint8_t)bits(mode1, 8, 8);
            t->lod_bias = (int8_t)bits(mode0, 9, 8);
        }
    }
    unsigned tmem = bits(tlut, 0, 10);
    t->tlut_format = (uint8_t)bits(tlut, 10, 2);
    t->tlut_address = r->tlut_src[tmem];
    t->tlut_entries = r->tlut_entries[tmem];
}

static int g_view = -1, g_view_h = 480; /* atomic: fzgx_fr_set_view */
/* States shown enlarged, hidden, and enlarged ones whose viewport would have started off screen (with the first
 * such viewport): atomic, taken by fzgx_fr_take_view_stats. */
static unsigned g_view_shown, g_view_hidden, g_view_outside;
static int g_view_first[4];

void fzgx_fr_take_view_stats(unsigned counts[3], int first[4])
{
    counts[0] = __atomic_exchange_n(&g_view_shown, 0, __ATOMIC_RELAXED);
    counts[1] = __atomic_exchange_n(&g_view_hidden, 0, __ATOMIC_RELAXED);
    counts[2] = __atomic_exchange_n(&g_view_outside, 0, __ATOMIC_ACQUIRE);
    for (int i = 0; i < 4; i++) first[i] = __atomic_load_n(&g_view_first[i], __ATOMIC_RELAXED);
}

void fzgx_fr_set_view(int own, int screen_h)
{
    __atomic_store_n(&g_view_h, screen_h, __ATOMIC_RELAXED);
    __atomic_store_n(&g_view, own, __ATOMIC_RELEASE);
}

void fzgx_fr_one_view(fzgx_fr_raster *r, int own, int screen_h)
{
    const int w = FZGX_EFB_W / 2, h = screen_h / 2;
    if (own < 0 || r->sc_w != w || r->sc_h != h || (r->sc_x != 0 && r->sc_x != w) || (r->sc_y != 0 && r->sc_y != h)) return;
    if ((r->sc_x == w) + 2 * (r->sc_y == h) != own) {
        /* drawn without writing anything: no scissor or viewport the game itself would not set */
        r->color_write = r->alpha_write = r->z_write = 0;
        r->cull = 3;
        __atomic_fetch_add(&g_view_hidden, 1, __ATOMIC_RELAXED);
        return;
    }
    __atomic_fetch_add(&g_view_shown, 1, __ATOMIC_RELAXED);
    const float x = (r->vp_x - (float)r->sc_x) * 2.0f, y = (r->vp_y - (float)r->sc_y) * 2.0f;
    r->vp_w *= 2.0f;
    r->vp_h *= 2.0f;
    r->vp_x = x;
    r->vp_y = y;
    if (x < 0.0f || y < 0.0f || r->vp_w > (float)FZGX_EFB_W || r->vp_h > (float)screen_h) {
        /* a viewport larger than the quarter, or one that starts before it: the whole screen instead, so that no
         * stretched viewport ever starts off screen */
        if (__atomic_load_n(&g_view_outside, __ATOMIC_RELAXED) == 0) {
            const int seen[4] = { (int)x, (int)y, (int)r->vp_w, (int)r->vp_h };
            for (int i = 0; i < 4; i++) __atomic_store_n(&g_view_first[i], seen[i], __ATOMIC_RELAXED);
        }
        __atomic_fetch_add(&g_view_outside, 1, __ATOMIC_RELEASE);
        r->vp_x = r->vp_y = 0.0f;
        r->vp_w = (float)FZGX_EFB_W;
        r->vp_h = (float)screen_h;
    }
    r->sc_x = r->sc_y = 0;
    r->sc_w = FZGX_EFB_W;
    r->sc_h = screen_h;
}

static void state_from(fzgx_recorder *r, fzgx_fr_state *s)
{
    const fzgx_gp *gp = r->gp;
    memset(s, 0, sizeof *s);
    fzgx_tev_pack(&s->tev, gp->bp, &r->regs);
    /* The texgens whose q the fragment shader must divide by (tev_main.glsl: tev_st), exactly where xf_texgen can write a q other
     * than 1: an STQ texgen (bit 1), a bump texgen (type, bits 4-6, equal to 1: q of its source texgen), or a matrix texgen
     * (type 0) with the dual-texture transform on (XF register 0x12, bit 0) whose normalisation (bit 8 of register 0x50 + i) is on
     * or whose post matrix row 2 does not give 1 from (s, t, 1, 1). The source row (bits 7-11) does not matter. The divide is 12
     * instructions of each texture read, and the game switches the transform on with identity post matrices. */
    uint32_t dual = bits(gp->xf[0x1012], 0, 1);
    for (unsigned i = 0; i < 8; i++) {
        uint32_t tg = gp->xf[0x1040 + i];
        uint32_t type = bits(tg, 4, 3);
        int q = type == 1 || (type == 0 && bits(tg, 1, 1) != 0);
        if (type == 0 && !q && dual != 0) {
            uint32_t p = gp->xf[0x1050 + i];
            unsigned pm = 0x500 + bits(p, 0, 6) * 4;
            float r[4];
            for (unsigned k = 0; k < 4; k++) memcpy(&r[k], &gp->xf[pm + 8 + k], sizeof r[k]);
            q = bits(p, 8, 1) != 0 || r[0] != 0.0f || r[1] != 0.0f || r[2] + r[3] != 1.0f;
        }
        if (q) s->tev.cfg[94] |= 1u << i;
    }
    fzgx_fr_raster_from(gp, &s->raster);
    fzgx_fr_one_view(&s->raster, __atomic_load_n(&g_view, __ATOMIC_ACQUIRE), __atomic_load_n(&g_view_h, __ATOMIC_RELAXED));
    unsigned stages = bits(gp->bp[0x00], 10, 4) + 1;
    for (unsigned st = 0; st < stages; st++) {
        uint32_t order = bits(gp->bp[0x28 + st / 2], (st & 1) * 12, 12);
        if (bits(order, 6, 1)) s->tex_used |= 1u << bits(order, 0, 3);
    }
    unsigned ind = bits(gp->bp[0x00], 16, 3); /* indirect stages read their maps too */
    for (unsigned n = 0; n < ind && n < 4; n++) s->tex_used |= 1u << bits(gp->bp[0x27], n * 6, 3);
    for (unsigned n = 0; n < 8; n++)
        if (s->tex_used & (1u << n)) texture_from(r, n, &s->tex[n]);
}

/* Vertex indices of the triangle, line or point list for a primitive of count vertices; returns
 * the count and sets *type to the command type. */
static size_t triangulate(unsigned prim, unsigned count, unsigned *idx, uint32_t *type)
{
    size_t n = 0;
    *type = FZGX_FR_DRAW;
    switch (prim) {
    case FZGX_GP_LINES:
        *type = FZGX_FR_LINES;
        for (unsigned i = 0; i + 1 < count; i += 2) {
            idx[n++] = i; idx[n++] = i + 1;
        }
        break;
    case FZGX_GP_LINESTRIP:
        *type = FZGX_FR_LINES;
        for (unsigned i = 0; i + 1 < count; i++) {
            idx[n++] = i; idx[n++] = i + 1;
        }
        break;
    case FZGX_GP_POINTS:
        *type = FZGX_FR_POINTS;
        for (unsigned i = 0; i < count; i++) idx[n++] = i;
        break;
    case FZGX_GP_QUADS:
        for (unsigned q = 0; q + 3 < count; q += 4) {
            idx[n++] = q; idx[n++] = q + 1; idx[n++] = q + 2;
            idx[n++] = q; idx[n++] = q + 2; idx[n++] = q + 3;
        }
        break;
    case FZGX_GP_TRIANGLES:
        for (unsigned i = 0; i + 2 < count; i += 3) {
            idx[n++] = i; idx[n++] = i + 1; idx[n++] = i + 2;
        }
        break;
    case FZGX_GP_TRISTRIP:
        /* every other triangle swaps its first two vertices to keep the winding */
        for (unsigned i = 0; i + 2 < count; i++) {
            idx[n++] = (i & 1) ? i + 1 : i;
            idx[n++] = (i & 1) ? i : i + 1;
            idx[n++] = i + 2;
        }
        break;
    case FZGX_GP_TRIFAN:
        for (unsigned i = 1; i + 1 < count; i++) {
            idx[n++] = 0; idx[n++] = i; idx[n++] = i + 1;
        }
        break;
    default:
        break;
    }
    return n;
}

/* --- decoded draw cache ----------------------------------------------------------------------
 * Most of a race frame is static models, the same display list drawn every frame. Decoding a draw
 * (byte-swapping and converting each vertex, triangulating, packing) is the game thread's main cost,
 * so a draw whose attributes are all direct is looked up by its command bytes and the registers that
 * shape its vertices; a hit copies the packed vertices and skips the decoding. The entry holds the
 * command bytes too, so a hit is exact. Entries not used for two frames are dropped. */

typedef struct dc_entry {
    struct dc_entry *next;
    uint64_t hash;
    uint32_t ctx[8];            /* prim and vat, then the CP registers that shape a vertex */
    size_t nbytes;              /* the draw command's vertex data */
    size_t glen;                /* the array bytes it read, for its indexed attributes */
    uint8_t *src;               /* the command bytes, then the gathered bytes */
    fzgx_xf_vertex *v;          /* the decoded vertices, packed */
    size_t nverts;
    uint32_t *idx;              /* the triangulation, as indices relative to v */
    size_t n;                   /* indices */
    uint32_t type;
    unsigned gen;               /* frame of the last use */
} dc_entry;

enum { DC_BUCKETS = 1 << 13, DC_MIN_VERTICES = 12 };
static dc_entry *dc_table[DC_BUCKETS];
static unsigned dc_gen;
static size_t dc_bytes;
static unsigned dc_entries;

static uint64_t dc_hash(const uint8_t *p, size_t n, const uint32_t ctx[8])
{
    /* four independent lanes over 8-byte words, then the tail and the context */
    const uint64_t K1 = 0x9E3779B97F4A7C15ull, K2 = 0xC2B2AE3D27D4EB4Full;
    uint64_t h0 = K1, h1 = K2, h2 = K1 ^ n, h3 = K2 ^ (n << 7);
    size_t i = 0;
    for (; i + 32 <= n; i += 32) {
        uint64_t w0, w1, w2, w3;
        memcpy(&w0, p + i, 8); memcpy(&w1, p + i + 8, 8); memcpy(&w2, p + i + 16, 8); memcpy(&w3, p + i + 24, 8);
        h0 = (h0 ^ w0) * K1; h0 ^= h0 >> 29;
        h1 = (h1 ^ w1) * K2; h1 ^= h1 >> 31;
        h2 = (h2 ^ w2) * K1; h2 ^= h2 >> 27;
        h3 = (h3 ^ w3) * K2; h3 ^= h3 >> 33;
    }
    for (; i < n; i++) h0 = (h0 ^ p[i]) * K1;
    uint64_t h = h0 ^ (h1 << 1) ^ (h2 << 2) ^ (h3 << 3);
    for (int k = 0; k < 8; k++) {
        h = (h ^ ctx[k]) * K2;
        h ^= h >> 32;
    }
    return h;
}

static void dc_free(dc_entry *e)
{
    dc_bytes -= e->nbytes + e->glen + e->nverts * sizeof *e->v + e->n * sizeof *e->idx;
    dc_entries--;
    free(e->src);
    free(e->v);
    free(e->idx);
    free(e);
}

void fzgx_fr_cache_stats(size_t *bytes, unsigned *entries)
{
    *bytes = dc_bytes;
    *entries = dc_entries;
}

/* Called when a frame ends: drops what neither this frame nor the one before it used. */
/* The cache's lookups cost the decode thread about 1.3 ms a frame on a race frame (gather, hash, lookup, the copy of a
 * hit, the insert of a miss) and spared 0.5 when 5 % of the draws hit it (console, 2026-12-07: 12.9 ms of decode a frame
 * with the cache, 12.0 without). So the lookups are held off when, after a frame with a filled cache, fewer than a
 * quarter of the vertices offered to it hit, and tried again after DC_HOLD_FRAMES: a frame with the same big models
 * each time (a menu) keeps them on. A cache that is off holds no entry for long (the sweep drops them), so the probe
 * lasts two frames. */
enum { DC_ADAPT_MIN_VERTICES = 2000, DC_HOLD_FRAMES = 30 };

static void dc_adapt(fzgx_recorder *r)
{
    if (r->gp->cache_hold_off) {
        if (++r->dc_hold_frames >= DC_HOLD_FRAMES) {
            r->gp->cache_hold_off = 0;
            r->dc_on_frames = 0;
        }
    } else {
        if (r->dc_on_frames < 2) r->dc_on_frames++;
        if (r->dc_on_frames >= 2 && r->dc_offered_v >= DC_ADAPT_MIN_VERTICES && r->dc_hit_v * 4 < r->dc_offered_v) {
            r->gp->cache_hold_off = 1;
            r->dc_hold_frames = 0;
        }
    }
    r->dc_offered_v = r->dc_hit_v = 0;
}

static void dc_advance(void)
{
    uint64_t t0 = fzgx_dp_begin();
    dc_gen++;
    for (size_t b = 0; b < DC_BUCKETS; b++) {
        dc_entry **pp = &dc_table[b];
        while (*pp) {
            dc_entry *e = *pp;
            if (dc_gen - e->gen > 2) {
                *pp = e->next;
                dc_free(e);
            } else {
                pp = &e->next;
            }
        }
    }
    fzgx_dp_end_nested(FZGX_DP_SWEEP, t0);
}

static dc_entry *dc_find(uint64_t hash, const uint32_t ctx[8], const uint8_t *src, size_t nbytes,
                         const uint8_t *gathered, size_t glen)
{
    for (dc_entry *e = dc_table[hash & (DC_BUCKETS - 1)]; e; e = e->next)
        if (e->hash == hash && e->nbytes == nbytes && e->glen == glen && memcmp(e->ctx, ctx, sizeof e->ctx) == 0 &&
            memcmp(e->src, src, nbytes) == 0 && (!glen || memcmp(e->src + nbytes, gathered, glen) == 0))
            return e;
    return NULL;
}

/* The state record and the room for a draw of nverts packed vertices and n indices: 0 on success. */
static int begin_draw(fzgx_recorder *r, fzgx_frame *f, size_t nverts, size_t n)
{
    const fzgx_gp *gp = r->gp;
    /* The same register state as the last draw of this frame: its state record is the one to use. */
    if (f->ns == 0 || r->state_serial != gp->state_serial) {
        uint64_t tb = fzgx_dp_begin();
        state_from(r, &r->scratch);
        /* The XF words: packed again only when an XF write or a CP VCD write came since, and a new block only when they
         * (or the point size) differ from the frame's last. */
        const uint8_t psize = r->scratch.raster.point_size;
        const int packed = !r->xf_ok || r->xf_serial != gp->xf_serial;
        if (packed) {
            /* Only the XF words written since the last pack are copied into the block, which the recorder keeps. */
            fzgx_gp *wgp = r->gp;
            if (!r->xf_ok) fzgx_xf_pack(&r->xf_scratch, gp->xf, gp->cp[0x50]);
            else fzgx_xf_pack_range(&r->xf_scratch, gp->xf, gp->xf_dirty_lo, gp->xf_dirty_hi, gp->cp[0x50]);
            wgp->xf_dirty_lo = wgp->xf_dirty_hi = 0;
            r->xf_serial = gp->xf_serial;
            r->xf_ok = 1;
#ifdef FZGX_GP_VERIFY
            fzgx_xf_uniforms full;
            fzgx_xf_pack(&full, gp->xf, gp->cp[0x50]);
            full.w[826] = r->xf_scratch.w[826];
            full.w[827] = r->xf_scratch.w[827];
            if (memcmp(&full, &r->xf_scratch, sizeof full) != 0) wgp->error = 0xFB;
#endif
        }
        if (f->nxf && !packed && r->xf_last_serial == gp->xf_serial && r->xf_last_psize == psize) {
            r->scratch.xf = (uint32_t)(f->nxf - 1);
        } else {
            r->xf_scratch.w[827] = psize;
            if (!(f->nxf && memcmp(&f->xf[f->nxf - 1], &r->xf_scratch, sizeof r->xf_scratch) == 0)) {
                if (grow((void **)&f->xf, &f->cap_xf, f->nxf + 1, sizeof *f->xf)) {
                    f->oom = 1;
                    return -1;
                }
                memcpy(&f->xf[f->nxf++], &r->xf_scratch, sizeof r->xf_scratch);
            }
            r->scratch.xf = (uint32_t)(f->nxf - 1);
            r->xf_last_serial = gp->xf_serial;
            r->xf_last_psize = psize;
        }
        fzgx_dp_end(FZGX_DP_STATE_BUILD, tb);
        r->state_serial = gp->state_serial;
        uint64_t tc = fzgx_dp_begin();
        if (f->ns == 0 || memcmp(&f->s[f->ns - 1], &r->scratch, sizeof r->scratch) != 0) {
            if (grow((void **)&f->s, &f->cap_s, f->ns + 1, sizeof *f->s)) {
                f->oom = 1;
                return -1;
            }
            memcpy(&f->s[f->ns++], &r->scratch, sizeof r->scratch); /* byte copy: compared with memcmp */
            fzgx_dp_stats.states_new += fzgx_dp_stats.on;
        }
        fzgx_dp_end(FZGX_DP_STATE_CMP, tc);
    }
    uint64_t tg = fzgx_dp_begin();
    if (grow((void **)&f->v, &f->cap_v, f->nv + nverts, sizeof *f->v) ||
        grow((void **)&f->idx, &f->cap_i, f->ni + n, sizeof *f->idx) ||
        grow((void **)&f->c, &f->cap_c, f->nc + 1, sizeof *f->c)) {
        f->oom = 1;
        return -1;
    }
    fzgx_dp_end(FZGX_DP_STATE_CMP, tg);
    return 0;
}

/* The draw command for the n indices just written at first. */
static void end_draw(fzgx_frame *f, uint32_t type, size_t first, size_t n)
{
    uint32_t state = (uint32_t)(f->ns - 1);
    fzgx_fr_cmd *last = f->nc ? &f->c[f->nc - 1] : NULL;
    if (last && last->type == type && last->state == state && last->first + last->count == first) {
        last->count += (uint32_t)n;
        return;
    }
    fzgx_fr_cmd *c = &f->c[f->nc++];
    memset(c, 0, sizeof *c);
    c->type = type;
    c->state = state;
    c->first = (uint32_t)first;
    c->count = (uint32_t)n;
}

static void dc_context(const fzgx_gp *gp, unsigned prim, unsigned vat, uint32_t ctx[8])
{
    ctx[0] = prim | vat << 8;
    ctx[1] = gp->cp[0x50];
    ctx[2] = gp->cp[0x60];
    ctx[3] = gp->cp[0x70 + vat];
    ctx[4] = gp->cp[0x80 + vat];
    ctx[5] = gp->cp[0x90 + vat];
    ctx[6] = gp->cp[0x30];
    ctx[7] = gp->cp[0x40];
}

static int on_draw_cached(void *user, fzgx_gp *gp, unsigned prim, unsigned vat, const uint8_t *data, size_t nbytes,
                          unsigned count, const uint8_t *gathered, size_t glen)
{
    fzgx_recorder *r = user;
    fzgx_frame *f = r->frame;
    r->dc_pending = 0;
    if (!f || count < DC_MIN_VERTICES) return 0;
    r->dc_offered_v += count;
    uint32_t ctx[8];
    uint64_t tl = fzgx_dp_begin();
    dc_context(gp, prim, vat, ctx);
    uint64_t hash = dc_hash(data, nbytes, ctx);
    dc_entry *e = dc_find(hash, ctx, data, nbytes, gathered, glen);
    fzgx_dp_end(FZGX_DP_LOOKUP, tl);
    if (!e) {
        r->dc_pending = 1;
        r->dc_hash = hash;
        memcpy(r->dc_ctx, ctx, sizeof ctx);
        r->dc_src = data;
        r->dc_nbytes = nbytes;
        r->dc_gathered = gathered;
        r->dc_glen = glen;
        return 0;
    }
    e->gen = dc_gen;
    r->dc_hit_v += count;
    if (begin_draw(r, f, e->nverts, e->n) != 0) return 1;
    uint64_t th = fzgx_dp_begin();
    const uint32_t base = (uint32_t)f->nv;
    memcpy(&f->v[f->nv], e->v, e->nverts * sizeof *e->v);
    f->nv += e->nverts;
    const size_t firsti = f->ni;
    for (size_t i = 0; i < e->n; i++) f->idx[f->ni++] = base + e->idx[i];
    end_draw(f, e->type, firsti, e->n);
    fzgx_dp_end(FZGX_DP_HIT, th);
    if (fzgx_dp_stats.on) {
        fzgx_dp_stats.hits++;
        fzgx_dp_stats.vout += e->nverts;
    }
    return 1;
}

/* The draw just recorded: nverts vertices from firstv and n indices from firsti. */
static void dc_insert(fzgx_recorder *r, uint32_t type, size_t firstv, size_t nverts, size_t firsti, size_t n)
{
    fzgx_frame *f = r->frame;
    if (dc_bytes > ((size_t)192 << 20)) return;   /* the two-frame sweep keeps this far below in practice */
    dc_entry *e = calloc(1, sizeof *e);
    if (!e) return;
    e->src = malloc(r->dc_nbytes + r->dc_glen);
    e->v = malloc(nverts * sizeof *e->v);
    e->idx = malloc(n * sizeof *e->idx);
    if (!e->src || !e->v || !e->idx) {
        free(e->src);
        free(e->v);
        free(e->idx);
        free(e);
        return;
    }
    memcpy(e->src, r->dc_src, r->dc_nbytes);
    if (r->dc_glen) memcpy(e->src + r->dc_nbytes, r->dc_gathered, r->dc_glen);
    e->glen = r->dc_glen;
    memcpy(e->v, &f->v[firstv], nverts * sizeof *e->v);
    for (size_t i = 0; i < n; i++) e->idx[i] = f->idx[firsti + i] - (uint32_t)firstv;
    e->nverts = nverts;
    memcpy(e->ctx, r->dc_ctx, sizeof e->ctx);
    e->hash = r->dc_hash;
    e->nbytes = r->dc_nbytes;
    e->n = n;
    e->type = type;
    e->gen = dc_gen;
    dc_bytes += e->nbytes + e->glen + nverts * sizeof *e->v + n * sizeof *e->idx;
    dc_entries++;
    dc_entry **head = &dc_table[e->hash & (DC_BUCKETS - 1)];
    e->next = *head;
    *head = e;
}

_Static_assert(sizeof(fzgx_gp_pvertex) == sizeof(fzgx_xf_vertex), "the decoder's packed vertex is the frame's vertex");

/* The decoder asks where to write a draw's vertices: at the end of the frame's own, where on_draw would copy them. */
static fzgx_gp_pvertex *on_draw_dst(void *user, unsigned count)
{
    fzgx_recorder *r = user;
    fzgx_frame *f = r->frame;
    if (!f || grow((void **)&f->v, &f->cap_v, f->nv + count, sizeof *f->v)) return NULL;
    return (fzgx_gp_pvertex *)&f->v[f->nv];
}

static void on_draw(void *user, const fzgx_gp *gp, unsigned prim, unsigned vat, const fzgx_gp_pvertex *v,
                    unsigned count)
{
    (void)vat;
    fzgx_recorder *r = user;
    fzgx_frame *f = r->frame;
    int pending = r->dc_pending && gp->cache_offered;
    r->dc_pending = 0;
    if (!f) return;
    /* Index scratch, kept between draws: the recorder runs on the game thread only. */
    static unsigned *idx;
    static size_t idx_cap;
    size_t max = (size_t)count * 3;
    if (max > idx_cap) {
        unsigned *grown = realloc(idx, max * sizeof *idx);
        if (!grown) {
            f->oom = 1;
            return;
        }
        idx = grown;
        idx_cap = max;
    }
    uint32_t type;
    uint64_t tt = fzgx_dp_begin();
    size_t n = triangulate(prim, count, idx, &type);
    fzgx_dp_end(FZGX_DP_TRI, tt);
    if (n == 0) return;
    if (begin_draw(r, f, count, n) != 0) return;
    uint64_t tp = fzgx_dp_begin();
    /* The decoder wrote the vertices as the shader reads them, once each; the triangulation names them (a strip's
     * vertices are shared by up to three triangles, which the triangle list had packed again each time). */
    const size_t firstv = f->nv, firsti = f->ni;
    if ((const void *)v != (const void *)&f->v[f->nv]) memcpy(&f->v[f->nv], v, count * sizeof *v);   /* not written in place (on_draw_dst) */
    f->nv += count;
    for (size_t i = 0; i < n; i++) f->idx[f->ni++] = (uint32_t)firstv + idx[i];
    end_draw(f, type, firsti, n);
    fzgx_dp_end(FZGX_DP_PACK, tp);
    fzgx_dp_stats.vout += fzgx_dp_stats.on ? count : 0;
    uint64_t ti = fzgx_dp_begin();
    if (pending) dc_insert(r, type, firstv, count, firsti, n);
    fzgx_dp_end(FZGX_DP_INSERT, ti);
}

static void on_copy(fzgx_recorder *r, uint32_t control)
{
    const uint32_t *bp = r->gp->bp;
    fzgx_frame *f = r->frame;
    if (!f) return;
    /* A frame whose draws are skipped has nothing in the EFB: its copies would overwrite textures with
     * emptiness and its display copy would show it. Neither is recorded, so the screen keeps the last
     * frame drawn (the frame being recorded stays open, with whatever it already holds). */
    if (r->gp->skip_draws) return;
    if (grow((void **)&f->c, &f->cap_c, f->nc + 1, sizeof *f->c)) {
        f->oom = 1;
    } else {
        fzgx_fr_cmd *c = &f->c[f->nc++];
        memset(c, 0, sizeof *c);
        c->type = FZGX_FR_COPY;
        fzgx_fr_copy *k = &c->copy;
        k->x = (uint16_t)bits(bp[0x49], 0, 10);
        k->y = (uint16_t)bits(bp[0x49], 10, 10);
        k->w = (uint16_t)(bits(bp[0x4A], 0, 10) + 1);
        k->h = (uint16_t)(bits(bp[0x4A], 10, 10) + 1);
        k->dest = bits(bp[0x4B], 0, 24) << 5;
        k->control = control;
        k->display = (uint8_t)bits(control, 14, 1);
        k->clear = (uint8_t)bits(control, 11, 1);
        k->pe_format = (uint8_t)bits(bp[0x43], 0, 3);
        k->clear_rgba[0] = (uint8_t)bits(bp[0x4F], 0, 8);
        k->clear_rgba[1] = (uint8_t)bits(bp[0x50], 8, 8);
        k->clear_rgba[2] = (uint8_t)bits(bp[0x50], 0, 8);
        k->clear_rgba[3] = (uint8_t)bits(bp[0x4F], 8, 8);
        k->clear_z = bits(bp[0x51], 0, 24);
    }
    if (bits(control, 14, 1) && r->frame_done) {
        fzgx_dp_stats.frames += fzgx_dp_stats.on;
        dc_advance();
        dc_adapt(r);
        r->frame = r->frame_done(r->user, f);
        if (r->frame) {
            fzgx_frame_reset(r->frame);
            r->frame->tex_invalidated = r->carry_tex_invalidated;
            r->carry_tex_invalidated = 0;
        }
    }
}

static void on_bp(void *user, fzgx_gp *gp, unsigned reg, uint32_t value)
{
    fzgx_recorder *r = user;
    (void)gp;
    if (fzgx_tev_regs_bp(&r->regs, reg, value)) return;
    if (reg == 0x65) {
        unsigned tmem = bits(value, 0, 10);
        r->tlut_src[tmem] = bits(r->gp->bp[0x64], 0, 24) << 5;
        r->tlut_entries[tmem] = (uint16_t)(bits(value, 10, 11) * 16);
    } else if (reg == 0x52) {
        on_copy(r, value);
    } else if (reg == 0x66 && r->frame) {
        r->frame->tex_invalidated = 1;
    }
}

void fzgx_recorder_init(fzgx_recorder *r, fzgx_gp *gp, fzgx_frame *frame,
                        fzgx_frame *(*frame_done)(void *, fzgx_frame *), void *user)
{
    memset(r, 0, sizeof *r);
    r->gp = gp;
    r->frame = frame;
    r->frame_done = frame_done;
    r->user = user;
    if (frame) fzgx_frame_reset(frame);
    gp->draw_packed = on_draw;
    gp->draw_dst = on_draw_dst;
    gp->draw_cached = on_draw_cached;
    gp->bp_written = on_bp;
    gp->user = r;
}

/* --- frame queue --- */

void fzgx_fq_init(fzgx_fq *q, fzgx_frame *frames, int n)
{
    memset(q, 0, sizeof *q);
    pthread_mutex_init(&q->lock, NULL);
    pthread_cond_init(&q->cond, NULL);
    if (n > FZGX_FQ_MAX) n = FZGX_FQ_MAX;
    for (int i = 0; i < n; i++) q->free_list[q->nfree++] = &frames[i];
}

void fzgx_fq_destroy(fzgx_fq *q)
{
    pthread_cond_destroy(&q->cond);
    pthread_mutex_destroy(&q->lock);
}

fzgx_frame *fzgx_fq_acquire(fzgx_fq *q)
{
    pthread_mutex_lock(&q->lock);
    if (q->nfree == 0 && !q->closed && q->wait_begin) {
        pthread_mutex_unlock(&q->lock);
        q->wait_begin();
        pthread_mutex_lock(&q->lock);
        while (q->nfree == 0 && !q->closed) pthread_cond_wait(&q->cond, &q->lock);
        pthread_mutex_unlock(&q->lock);
        q->wait_end();
        pthread_mutex_lock(&q->lock);
    }
    while (q->nfree == 0 && !q->closed) pthread_cond_wait(&q->cond, &q->lock);
    fzgx_frame *f = q->closed ? NULL : q->free_list[--q->nfree];
    pthread_mutex_unlock(&q->lock);
    return f;
}

void fzgx_fq_submit(fzgx_fq *q, fzgx_frame *f)
{
    pthread_mutex_lock(&q->lock);
    if (q->nready < FZGX_FQ_MAX) q->ready[q->nready++] = f;
    pthread_cond_broadcast(&q->cond);
    pthread_mutex_unlock(&q->lock);
}

fzgx_frame *fzgx_fq_next(fzgx_fq *q)
{
    pthread_mutex_lock(&q->lock);
    while (q->nready == 0 && !q->closed) pthread_cond_wait(&q->cond, &q->lock);
    fzgx_frame *f = NULL;
    if (q->nready) {
        f = q->ready[0];
        memmove(q->ready, q->ready + 1, (size_t)(q->nready - 1) * sizeof q->ready[0]);
        q->nready--;
    }
    pthread_mutex_unlock(&q->lock);
    return f;
}

void fzgx_fq_release(fzgx_fq *q, fzgx_frame *f)
{
    pthread_mutex_lock(&q->lock);
    if (q->nfree < FZGX_FQ_MAX) q->free_list[q->nfree++] = f;
    q->stalled = 0;
    pthread_cond_broadcast(&q->cond);
    pthread_mutex_unlock(&q->lock);
}

void fzgx_fq_close(fzgx_fq *q)
{
    pthread_mutex_lock(&q->lock);
    q->closed = 1;
    pthread_cond_broadcast(&q->cond);
    pthread_mutex_unlock(&q->lock);
}

static long long mono_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

fzgx_frame *fzgx_fq_acquire_timed(fzgx_fq *q, unsigned timeout_ms, int *stalled)
{
    *stalled = 0;
    pthread_mutex_lock(&q->lock);
    if (q->nfree == 0 && !q->closed && !q->stalled) {
        /* The limit is measured on the monotonic clock, not trusted to the condition variable's own clock: a deadline in
         * the wrong clock makes the timed wait return at once, and the loop then spins until the limit is really up. */
        const long long t_end = mono_ms() + (long long)timeout_ms;
        if (q->wait_begin) {
            pthread_mutex_unlock(&q->lock);
            q->wait_begin();
            pthread_mutex_lock(&q->lock);
        }
        while (q->nfree == 0 && !q->closed && !q->stalled) {
            long long left = t_end - mono_ms();
            if (left <= 0) {
                q->stalled = 1;
                break;
            }
            struct timespec ts;
            clock_gettime(CLOCK_REALTIME, &ts);
            ts.tv_sec += (time_t)(left / 1000);
            ts.tv_nsec += (long)(left % 1000) * 1000000L;
            if (ts.tv_nsec >= 1000000000L) {
                ts.tv_sec++;
                ts.tv_nsec -= 1000000000L;
            }
            pthread_cond_timedwait(&q->cond, &q->lock, &ts);
        }
        if (q->wait_end) {
            pthread_mutex_unlock(&q->lock);
            q->wait_end();
            pthread_mutex_lock(&q->lock);
        }
    }
    fzgx_frame *f = NULL;
    if (q->closed)
        f = NULL;
    else if (q->nfree)
        f = q->free_list[--q->nfree];
    else
        *stalled = 1;
    pthread_mutex_unlock(&q->lock);
    return f;
}

fzgx_frame *fzgx_fq_take_back(fzgx_fq *q)
{
    pthread_mutex_lock(&q->lock);
    fzgx_frame *f = q->nready ? q->ready[--q->nready] : NULL;
    pthread_mutex_unlock(&q->lock);
    return f;
}
