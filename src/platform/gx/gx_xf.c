#include "gx_xf.h"

#include <math.h>
#include <string.h>

/* where the XF memory ranges that fzgx_xf_pack copies go in the block: xf index, words, word index in the block */
static const struct { uint32_t xf, n, w; } XF_RANGES[] = {
    { 0x000, 256, 0 }, { 0x400, 96, 256 }, { 0x500, 256, 352 }, { 0x600, 128, 608 }, { 0x1000, 0x58, 736 },
};

void fzgx_xf_pack_range(fzgx_xf_uniforms *u, const uint32_t xf[0x1058], uint32_t lo, uint32_t hi, uint32_t cp_vcd_lo)
{
    for (unsigned k = 0; k < sizeof XF_RANGES / sizeof XF_RANGES[0]; k++) {
        uint32_t a = XF_RANGES[k].xf, b = a + XF_RANGES[k].n;
        uint32_t from = lo > a ? lo : a, to = hi < b ? hi : b;
        if (from < to) memcpy(&u->w[XF_RANGES[k].w + (from - a)], &xf[from], (to - from) * sizeof(uint32_t));
    }
    u->w[824] = cp_vcd_lo;
}

void fzgx_xf_pack(fzgx_xf_uniforms *u, const uint32_t xf[0x1058], uint32_t cp_vcd_lo)
{
    memset(u, 0, sizeof *u);
    fzgx_xf_pack_range(u, xf, 0, 0x1058, cp_vcd_lo);
    u->w[825] = 8; /* light loop bound, see xf_loop_lights */
    u->w[826] = 0x3F800000u; /* 1.0f: horizontal scale of perspective projections (16:9) */
    u->w[827] = 0x3F800000u; /* 1.0f: point size in pixels */
}

/* --- reference evaluation: the shared core, with C definitions of its hooks --- */

static const struct {
    uint32_t word, mask;
} SPEC[] = {
#include "gx_xf_spec_mask.inc"
};
_Static_assert(sizeof SPEC / sizeof SPEC[0] == FZGX_XF_KEY_WORDS, "gx_xf_spec_mask.inc and FZGX_XF_KEY_WORDS");

void fzgx_xf_spec_key(const fzgx_xf_uniforms *u, uint32_t key[FZGX_XF_KEY_WORDS])
{
    unsigned ncol = u->w[736 + 0x09] & 3u;
    unsigned ntex = u->w[736 + 0x3F] & 15u;
    unsigned dual = u->w[736 + 0x12] & 1u;
    if (ncol > 2) ncol = 2;
    if (ntex > 8) ntex = 8;
    for (int k = 0; k < FZGX_XF_KEY_WORDS; k++) {
        unsigned n = SPEC[k].word - 736; /* XF register, for the register words */
        uint32_t v = u->w[SPEC[k].word] & SPEC[k].mask;
        if ((n == 0x0E || n == 0x0F || n == 0x10 || n == 0x11) && (n & 1u) >= ncol) v = 0;
        if (n >= 0x40 && n < 0x48 && n - 0x40 >= ntex) v = 0;
        if (n >= 0x50 && n < 0x58 && (!dual || n - 0x50 >= ntex)) v = 0;
        key[k] = v;
    }
}

uint64_t fzgx_xf_spec_hash(const uint32_t key[FZGX_XF_KEY_WORDS])
{
    uint64_t h = 0xCBF29CE484222325ull;
    for (int i = 0; i < FZGX_XF_KEY_WORDS; i++)
        for (int b = 0; b < 4; b++) {
            h ^= (key[i] >> (8 * b)) & 0xFFu;
            h *= 0x100000001B3ull;
        }
    return h;
}

static const fzgx_xf_uniforms *g_u;
static const fzgx_gp_vertex *g_v;

static float word_float(uint32_t w)
{
    float f;
    memcpy(&f, &w, sizeof f);
    return f;
}

#define XF_GLOBAL static
#define XF_FN static
#define XF_W(i) ((int)g_u->w[(i)])
#define XF_F(i) word_float(g_u->w[(i)])
static float xf_rowdot(int row, float x, float y, float z, float w)
{
    const uint32_t *p = &g_u->w[row * 4];
    return word_float(p[0]) * x + word_float(p[1]) * y + word_float(p[2]) * z + word_float(p[3]) * w;
}
#define XF_ROWDOT(row, x, y, z, w) xf_rowdot(row, x, y, z, w)
#define XF_SQRT(x) sqrtf(x)
#define XF_TOF(i) ((float)(i))

static float xv_pos(int i) { return g_v->pos[i]; }
static float xv_nrm(int i) { return g_v->nrm[i]; }
static float xv_bnm(int i) { return g_v->bnm[i]; }
static float xv_tan(int i) { return g_v->tan[i]; }
static float xv_clr(int c, int i) { return (float)g_v->clr[c][i] / 255.0f; }
static float xv_tex(int t, int i) { return g_v->tex[t][i]; }
static int xv_idx(int n) { return n == 0 ? g_v->pnmtx : g_v->texmtx[n - 1]; }

#include "gx_xf_core.inc"

void fzgx_xf_eval(const fzgx_xf_uniforms *u, const fzgx_gp_vertex *v, fzgx_xf_out *out)
{
    g_u = u;
    g_v = v;
    xf_run();
    out->pos[0] = xo_px;
    out->pos[1] = xo_py;
    out->pos[2] = xo_pz;
    out->pos[3] = xo_pw;
    for (int c = 0; c < 2; c++)
        for (int k = 0; k < 4; k++) out->clr[c][k] = xf_color(c, k);
    for (int t = 0; t < 8; t++)
        for (int k = 0; k < 3; k++) out->tex[t][k] = xf_tex_out(t, k);
}
