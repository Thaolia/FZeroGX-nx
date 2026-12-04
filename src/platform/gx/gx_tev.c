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
    for (int i = 0; i < 9; i++) u->cfg[56 + i] = bp[0x06 + i] & 0xFFFFFFu;
    for (int s = 0; s < 16; s++) u->cfg[65 + s] = bp[0x10 + s] & 0xFFFFFFu;
    u->cfg[81] = bp[0x25] & 0xFFFFFFu;
    u->cfg[82] = bp[0x26] & 0xFFFFFFu;
    u->cfg[83] = bp[0x27] & 0xFFFFFFu;
    for (int n = 0; n < 8; n++) u->cfg[84 + n] = bp[(n < 4 ? 0x88 + n : 0xA8 + n - 4)] & 0xFFFFFFu;
    u->cfg[92] = bp[0xF4] & 0xFFFFFFu;
    u->cfg[93] = bp[0xF5] & 0xFFFFFFu;
    memcpy(u->reg, r->reg, sizeof u->reg);
    memcpy(u->konst, r->konst, sizeof u->konst);
}

static const uint32_t SPEC_MASK[FZGX_TEV_CFG_WORDS] = {
#include "gx_tev_spec_mask.inc"
};

void fzgx_tev_spec_key(const fzgx_tev_uniforms *u, uint32_t key[FZGX_TEV_CFG_WORDS])
{
    for (int i = 0; i < FZGX_TEV_CFG_WORDS; i++) key[i] = u->cfg[i] & SPEC_MASK[i];
    unsigned stages = ((u->cfg[0] >> 10) & 15u) + 1;
    unsigned indirect = (u->cfg[0] >> 16) & 7u;
    for (unsigned s = stages; s < 16; s++) {
        key[1 + s] = 0;
        key[17 + s] = 0;
        key[65 + s] = 0;
        key[33 + (s >> 1)] &= ~(0xFFFu << ((s & 1) * 12));
        key[41 + (s >> 1)] &= ~(0x3FFu << (4 + (s & 1) * 10));
    }
    for (unsigned b = indirect; b < 4; b++) key[83] &= ~(0x3Fu << (b * 6));
    /* Normalisation: bits no active stage can read. A stage's constant selects matter only when one of
     * its inputs is KONST (colour input 14, alpha input 6), and a swap table only when a stage's
     * texture or raster swap names it (tev_stage: ts = alpha env bits 2-3, rs = bits 0-1). Two
     * register states that differ only there give the same shader. */
    unsigned tables = 0;
    for (unsigned s = 0; s < stages; s++) {
        uint32_t ce = key[1 + s], ae = key[17 + s];
        unsigned shift = (s & 1) * 10;
        tables |= 1u << ((ae >> 2) & 3u) | 1u << (ae & 3u);
        if (((ce >> 12) & 15u) != 14 && ((ce >> 8) & 15u) != 14 && ((ce >> 4) & 15u) != 14 && (ce & 15u) != 14)
            key[41 + (s >> 1)] &= ~(31u << (4 + shift));
        if (((ae >> 13) & 7u) != 6 && ((ae >> 10) & 7u) != 6 && ((ae >> 7) & 7u) != 6 && ((ae >> 4) & 7u) != 6)
            key[41 + (s >> 1)] &= ~(31u << (9 + shift));
    }
    for (unsigned t = 0; t < 4; t++)
        if (!(tables >> t & 1u)) {
            key[41 + 2 * t] &= ~0xFu;
            key[42 + 2 * t] &= ~0xFu;
        }
}

uint64_t fzgx_tev_spec_hash(const uint32_t key[FZGX_TEV_CFG_WORDS])
{
    uint64_t h = 0xCBF29CE484222325ull;
    for (int i = 0; i < FZGX_TEV_CFG_WORDS; i++)
        for (int b = 0; b < 4; b++) {
            h ^= (key[i] >> (8 * b)) & 0xFFu;
            h *= 0x100000001B3ull;
        }
    return h;
}

int fzgx_tev_ztex(const fzgx_tev_uniforms *u)
{
    unsigned op = (u->cfg[93] >> 2) & 3;
    return op == 1 || op == 2;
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
#define TEV_FLOORI(x) ((int)floorf(x))
#define TEV_EXP2(x) exp2f(x)

static float cfg_float(uint32_t w)
{
    float f;
    memcpy(&f, &w, sizeof f);
    return f;
}

static float tev_coord_s(int coord);
static float tev_coord_t(int coord);
static void tev_fetch_tex(int map, float s, float t, float us, float ut, int lod_unmodified);
static void tev_fetch_ras(int chan);

#include "gx_tev_core.inc"

static float tev_coord_s(int coord) { return g_in->coord[coord][0]; }
static float tev_coord_t(int coord) { return g_in->coord[coord][1]; }

/* The level of detail (us, ut, lod_unmodified) only matters to a GPU sampler. */
static void tev_fetch_tex(int map, float s, float t, float us, float ut, int lod_unmodified)
{
    (void)us;
    (void)ut;
    (void)lod_unmodified;
    uint8_t c[4];
    if (g_in->sample) g_in->sample(g_in->user, map, s, t, c);
    else memcpy(c, g_in->tex[map], 4);
    tev_t0 = c[0];
    tev_t1 = c[1];
    tev_t2 = c[2];
    tev_t3 = c[3];
}

/* Channel 0 is COLOR0A0, 1 COLOR1A1, others zero (the core handles bump alpha, 5 and 6). */
static void tev_fetch_ras(int chan)
{
    const uint8_t zero[4] = {0, 0, 0, 0};
    const uint8_t *c = chan < 2 ? g_in->ras[chan] : zero;
    tev_c0 = c[0];
    tev_c1 = c[1];
    tev_c2 = c[2];
    tev_c3 = c[3];
}

int fzgx_tev_eval(const fzgx_tev_uniforms *u, const fzgx_tev_inputs *in, uint8_t out[4], uint32_t *depth)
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
    if (depth) *depth = (uint32_t)tev_z;
    return pass;
}
