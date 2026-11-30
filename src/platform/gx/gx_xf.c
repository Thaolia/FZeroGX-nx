#include "gx_xf.h"

#include <math.h>
#include <string.h>

void fzgx_xf_pack(fzgx_xf_uniforms *u, const uint32_t xf[0x1058], uint32_t cp_vcd_lo)
{
    memset(u, 0, sizeof *u);
    memcpy(&u->w[0], &xf[0x000], 256 * sizeof(uint32_t));
    memcpy(&u->w[256], &xf[0x400], 96 * sizeof(uint32_t));
    memcpy(&u->w[352], &xf[0x500], 256 * sizeof(uint32_t));
    memcpy(&u->w[608], &xf[0x600], 128 * sizeof(uint32_t));
    memcpy(&u->w[736], &xf[0x1000], 0x58 * sizeof(uint32_t));
    u->w[824] = cp_vcd_lo;
    u->w[825] = 8; /* light loop bound, see xf_loop_lights */
    u->w[826] = 0x3F800000u; /* 1.0f: horizontal scale of perspective projections (16:9) */
    u->w[827] = 0x3F800000u; /* 1.0f: point size in pixels */
}

void fzgx_xf_vertex_pack(fzgx_xf_vertex *out, const fzgx_gp_vertex *v)
{
    memcpy(out->pos, v->pos, sizeof out->pos);
    memcpy(out->nrm, v->nrm, sizeof out->nrm);
    memcpy(out->clr, v->clr, sizeof out->clr);
    memcpy(out->tex, v->tex, sizeof out->tex);
    out->idx[0] = (uint32_t)v->pnmtx | (uint32_t)v->texmtx[0] << 8 | (uint32_t)v->texmtx[1] << 16 |
                  (uint32_t)v->texmtx[2] << 24;
    out->idx[1] = (uint32_t)v->texmtx[3] | (uint32_t)v->texmtx[4] << 8 |
                  (uint32_t)v->texmtx[5] << 16 | (uint32_t)v->texmtx[6] << 24;
    out->idx[2] = v->texmtx[7];
}

unsigned fzgx_xf_unsupported(const uint32_t xf[0x1058])
{
    unsigned flags = 0;
    unsigned n = xf[0x103F] & 15;
    for (unsigned i = 0; i < n && i < 8; i++) {
        uint32_t g = xf[0x1040 + i];
        unsigned type = (g >> 4) & 7;
        unsigned row = (g >> 7) & 31;
        if (type == 1) flags |= FZGX_XF_UNSUP_BUMP;
        if (type == 0 && (row == 3 || row == 4)) flags |= FZGX_XF_UNSUP_BINORMAL;
    }
    return flags;
}

/* --- reference evaluation: the shared core, with C definitions of its hooks --- */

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
#define XF_SQRT(x) sqrtf(x)
#define XF_TOF(i) ((float)(i))

static float xv_pos(int i) { return g_v->pos[i]; }
static float xv_nrm(int i) { return g_v->nrm[i]; }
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
