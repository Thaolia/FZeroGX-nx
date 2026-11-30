#include "gx_tev.h"

#include <math.h>
#include <string.h>

static int32_t s11(uint32_t v)
{
    return (int32_t)((v & 0x7FFu) ^ 0x400u) - 0x400;
}

int fzgx_tev_regs_bp(fzgx_tev_regs *r, unsigned reg, uint32_t value)
{
    if (reg < 0xE0 || reg > 0xE7) return 0;
    unsigned index = (reg - 0xE0) >> 1;
    int32_t *dst = (value >> 23) & 1 ? r->konst[index] : r->reg[index];
    if ((reg & 1) == 0) {
        dst[0] = s11(value);       /* R */
        dst[3] = s11(value >> 12); /* A */
    } else {
        dst[2] = s11(value);       /* B */
        dst[1] = s11(value >> 12); /* G */
    }
    return 1;
}

void fzgx_tev_pack(fzgx_tev_uniforms *u, const uint32_t bp[256], const fzgx_tev_regs *r)
{
    /* Only the 24 data bits: the decoder keeps the register number in the top byte. */
    memset(u, 0, sizeof *u);
    u->cfg[0] = bp[0x00] & 0xFFFFFFu;
    for (int s = 0; s < 16; s++) {
        u->cfg[1 + s] = bp[0xC0 + 2 * s] & 0xFFFFFFu;
        u->cfg[17 + s] = bp[0xC1 + 2 * s] & 0xFFFFFFu;
    }
    for (int i = 0; i < 8; i++) {
        u->cfg[33 + i] = bp[0x28 + i] & 0xFFFFFFu;
        u->cfg[41 + i] = bp[0xF6 + i] & 0xFFFFFFu;
    }
    u->cfg[49] = bp[0xF3] & 0xFFFFFFu;
    /* fog: A and C are the top 20 bits of a float (mantissa 0-10, exponent 11-18, sign 19) */
    u->cfg[50] = (bp[0xEE] & 0xFFFFFu) << 12;
    u->cfg[51] = bp[0xEF] & 0xFFFFFFu;
    u->cfg[52] = bp[0xF0] & 0x1Fu;
    u->cfg[53] = (bp[0xF1] & 0xFFFFFu) << 12;
    u->cfg[54] = ((bp[0xF1] >> 20) & 1u) | ((bp[0xF1] >> 21) & 7u) << 1;
    u->cfg[55] = bp[0xF2] & 0xFFFFFFu;
    memcpy(u->reg, r->reg, sizeof u->reg);
    memcpy(u->konst, r->konst, sizeof u->konst);
}

unsigned fzgx_tev_unsupported(const uint32_t bp[256])
{
    unsigned flags = 0;
    if ((bp[0x00] >> 16) & 7) flags |= FZGX_TEV_UNSUP_INDIRECT;
    unsigned stages = ((bp[0x00] >> 10) & 15) + 1;
    for (unsigned s = 0; s < stages; s++) {
        unsigned chan = (bp[0x28 + s / 2] >> ((s & 1) * 12 + 7)) & 7;
        if (chan == 5 || chan == 6) flags |= FZGX_TEV_UNSUP_ALPHA_BUMP;
    }
    if ((bp[0xF5] >> 2) & 3) flags |= FZGX_TEV_UNSUP_ZTEX;
    return flags;
}

/* --- reference evaluation: the shared core, with C definitions of its hooks --- */

static const fzgx_tev_uniforms *g_u;
static const fzgx_tev_inputs *g_in;

#define TEV_GLOBAL static
#define TEV_FN static
#define TEV_CFG(i) ((int)g_u->cfg[(i)])
#define TEV_CFGF(i) cfg_float(g_u->cfg[(i)])
#define TEV_DEPTH ((int)(g_in->depth & 0xFFFFFFu))
#define TEV_TOF(i) ((float)(i))
#define TEV_TOI(x) ((int)(x))
#define TEV_EXP2(x) exp2f(x)

static float cfg_float(uint32_t w)
{
    float f;
    memcpy(&f, &w, sizeof f);
    return f;
}

static void tev_fetch_tex(int map, int coord);
static void tev_fetch_ras(int chan);

#include "gx_tev_core.inc"

static void tev_fetch_tex(int map, int coord)
{
    (void)coord;
    tev_t0 = g_in->tex[map][0];
    tev_t1 = g_in->tex[map][1];
    tev_t2 = g_in->tex[map][2];
    tev_t3 = g_in->tex[map][3];
}

/* Channel 0 is COLOR0A0, 1 COLOR1A1; 5 and 6 (bump alpha) and 7 give zero. */
static void tev_fetch_ras(int chan)
{
    const uint8_t zero[4] = {0, 0, 0, 0};
    const uint8_t *c = chan < 2 ? g_in->ras[chan] : zero;
    tev_c0 = c[0];
    tev_c1 = c[1];
    tev_c2 = c[2];
    tev_c3 = c[3];
}

int fzgx_tev_eval(const fzgx_tev_uniforms *u, const fzgx_tev_inputs *in, uint8_t out[4])
{
    g_u = u;
    g_in = in;
    for (int i = 0; i < 4; i++) {
        for (int c = 0; c < 4; c++) {
            tev_set_reg(i, c, u->reg[i][c]);
            tev_set_konst(i, c, u->konst[i][c] & 255);
        }
    }
    int pass = tev_run();
    out[0] = (uint8_t)tev_o0;
    out[1] = (uint8_t)tev_o1;
    out[2] = (uint8_t)tev_o2;
    out[3] = (uint8_t)tev_o3;
    return pass;
}
