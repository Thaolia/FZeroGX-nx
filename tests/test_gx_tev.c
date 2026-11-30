/* TEV reference model: register tracking, packing, and the combiner semantics, with BP words
 * built by encoders written here from the register layout, independently of gx_tev.c. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gx_tev.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); g_fail = 1; } } while (0)

enum { CPREV, APREV, C0, A0, C1, A1, C2, A2, TEXC, TEXA, RASC, RASA, ONE, HALF, KONST, ZERO };
enum { AA_PREV, AA0, AA1, AA2, ATEX, ARAS, AKONST, AZERO };
enum { PREV, REG0, REG1, REG2 };

static uint32_t bp[256];
static fzgx_tev_regs regs;
static fzgx_tev_inputs in;

static uint32_t cenv(unsigned a, unsigned b, unsigned c, unsigned d, unsigned bias, unsigned sub, unsigned clamp,
                     unsigned scale, unsigned dest)
{
    return d | c << 4 | b << 8 | a << 12 | bias << 16 | sub << 18 | clamp << 19 | scale << 20 | dest << 22;
}

static uint32_t aenv(unsigned a, unsigned b, unsigned c, unsigned d, unsigned bias, unsigned sub, unsigned clamp,
                     unsigned scale, unsigned dest, unsigned rswap, unsigned tswap)
{
    return rswap | tswap << 2 | d << 4 | c << 7 | b << 10 | a << 13 | bias << 16 | sub << 18 | clamp << 19 |
           scale << 20 | dest << 22;
}

static void set_stage(unsigned s, uint32_t ce, uint32_t ae)
{
    bp[0xC0 + 2 * s] = ce;
    bp[0xC1 + 2 * s] = ae;
}

static void set_order(unsigned s, unsigned map, unsigned coord, unsigned enable, unsigned chan)
{
    unsigned shift = (s & 1) * 12;
    bp[0x28 + s / 2] &= ~(0xFFFu << shift);
    bp[0x28 + s / 2] |= (map | coord << 3 | enable << 6 | chan << 7) << shift;
}

static void set_ksel(unsigned s, unsigned kc, unsigned ka)
{
    unsigned shift = 4 + (s & 1) * 10;
    bp[0xF6 + s / 2] &= ~(0x3FFu << shift);
    bp[0xF6 + s / 2] |= (kc | ka << 5) << shift;
}

static void set_swap(unsigned table, unsigned r, unsigned g, unsigned b, unsigned a)
{
    bp[0xF6 + 2 * table] = (bp[0xF6 + 2 * table] & ~15u) | r | g << 2;
    bp[0xF7 + 2 * table] = (bp[0xF7 + 2 * table] & ~15u) | b | a << 2;
}

static void set_stages(unsigned n)
{
    bp[0x00] = (bp[0x00] & ~(15u << 10)) | (n - 1) << 10;
}

static void write_reg(unsigned n, int konst, int r, int g, int b, int a)
{
    uint32_t k = (uint32_t)konst << 23;
    CHECK(fzgx_tev_regs_bp(&regs, 0xE0 + 2 * n, ((uint32_t)r & 0x7FF) | ((uint32_t)a & 0x7FF) << 12 | k));
    CHECK(fzgx_tev_regs_bp(&regs, 0xE1 + 2 * n, ((uint32_t)b & 0x7FF) | ((uint32_t)g & 0x7FF) << 12 | k));
}

static void reset(void)
{
    memset(bp, 0, sizeof bp);
    memset(&regs, 0, sizeof regs);
    memset(&in, 0, sizeof in);
    for (unsigned t = 0; t < 4; t++) set_swap(t, 0, 1, 2, 3);
    bp[0xF3] = 7u << 16 | 7u << 19; /* alpha test: always, always, AND */
    set_stages(1);
}

static int run(uint8_t out[4])
{
    fzgx_tev_uniforms u;
    fzgx_tev_pack(&u, bp, &regs);
    return fzgx_tev_eval(&u, &in, out);
}

static void set_rgba(uint8_t *dst, int r, int g, int b, int a)
{
    dst[0] = (uint8_t)r;
    dst[1] = (uint8_t)g;
    dst[2] = (uint8_t)b;
    dst[3] = (uint8_t)a;
}

static int eq(const uint8_t *o, int r, int g, int b, int a)
{
    if (o[0] == r && o[1] == g && o[2] == b && o[3] == a) return 1;
    fprintf(stderr, "  got %d %d %d %d, want %d %d %d %d\n", o[0], o[1], o[2], o[3], r, g, b, a);
    return 0;
}

static void test_layout(void)
{
    CHECK(sizeof(fzgx_tev_uniforms) == 352);
    CHECK(offsetof(fzgx_tev_uniforms, reg) == 224);
    CHECK(offsetof(fzgx_tev_uniforms, konst) == 288);

    reset();
    for (unsigned i = 0; i < 256; i++) bp[i] = 0x10000u | i; /* register number marks each word */
    fzgx_tev_uniforms u;
    fzgx_tev_pack(&u, bp, &regs);
    CHECK(u.cfg[0] == (0x10000u | 0x00));
    CHECK(u.cfg[1] == (0x10000u | 0xC0) && u.cfg[16] == (0x10000u | 0xDE));
    CHECK(u.cfg[17] == (0x10000u | 0xC1) && u.cfg[32] == (0x10000u | 0xDF));
    CHECK(u.cfg[33] == (0x10000u | 0x28) && u.cfg[40] == (0x10000u | 0x2F));
    CHECK(u.cfg[41] == (0x10000u | 0xF6) && u.cfg[48] == (0x10000u | 0xFD));
    CHECK(u.cfg[49] == (0x10000u | 0xF3));
    CHECK(u.cfg[50] == ((0x10000u | 0xEE) << 12) && u.cfg[51] == (0x10000u | 0xEF));
    CHECK(u.cfg[52] == ((0x10000u | 0xF0) & 0x1F) && u.cfg[53] == ((0x10000u | 0xF1) << 12));
    CHECK(u.cfg[54] == 0 && u.cfg[55] == (0x10000u | 0xF2));
    bp[0xF1] = 1u << 20 | 5u << 21;
    fzgx_tev_pack(&u, bp, &regs);
    CHECK(u.cfg[54] == (1u | 5u << 1));

    /* the decoder's register file keeps the register number in the top byte: not packed */
    for (unsigned i = 0; i < 256; i++) bp[i] = i << 24 | 0xABCDEFu;
    fzgx_tev_pack(&u, bp, &regs);
    for (unsigned i = 0; i < 50; i++) CHECK(u.cfg[i] == 0xABCDEFu);
}

static void test_regs(void)
{
    reset();
    write_reg(2, 0, -100, 1023, -1024, 5);
    CHECK(regs.reg[2][0] == -100 && regs.reg[2][1] == 1023 && regs.reg[2][2] == -1024 && regs.reg[2][3] == 5);
    write_reg(2, 1, 10, 20, 30, 40);
    CHECK(regs.konst[2][0] == 10 && regs.konst[2][1] == 20 && regs.konst[2][2] == 30 && regs.konst[2][3] == 40);
    CHECK(regs.reg[2][0] == -100); /* the konst write left the colour register alone */
    CHECK(!fzgx_tev_regs_bp(&regs, 0xDF, 0) && !fzgx_tev_regs_bp(&regs, 0xE8, 0));
}

static void test_passthrough_and_modulate(void)
{
    uint8_t o[4];
    reset();
    set_order(0, 3, 0, 1, 0);
    set_stage(0, cenv(ZERO, ZERO, ZERO, TEXC, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, ATEX, 0, 0, 1, 0, PREV, 0, 0));
    set_rgba(in.tex[3], 12, 34, 56, 78);
    CHECK(run(o) && eq(o, 12, 34, 56, 78));

    /* tex * ras: c = 255 passes b exactly, c = 0 gives 0 */
    set_stage(0, cenv(ZERO, TEXC, RASC, ZERO, 0, 0, 1, 0, PREV), aenv(AZERO, ATEX, ARAS, AZERO, 0, 0, 1, 0, PREV, 0, 0));
    for (int v = 0; v < 256; v++) {
        set_rgba(in.tex[3], v, v, 255, v);
        set_rgba(in.ras[0], 255, 0, v, 255);
        CHECK(run(o) && o[0] == v && o[1] == 0 && o[2] == v && o[3] == v);
    }
    set_rgba(in.tex[3], 128, 255, 200, 64);
    set_rgba(in.ras[0], 128, 128, 100, 255);
    CHECK(run(o));
    CHECK(o[0] >= 64 && o[0] <= 65 && o[1] == 128 && o[2] >= 78 && o[2] <= 79 && o[3] == 64);

    /* lerp between texture and rasterised colour by the konstant 1/2 */
    set_stage(0, cenv(TEXC, RASC, KONST, ZERO, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, AZERO, 0, 0, 1, 0, PREV, 0, 0));
    set_ksel(0, 4, 0);
    set_rgba(in.tex[3], 0, 255, 100, 0);
    set_rgba(in.ras[0], 255, 0, 100, 0);
    CHECK(run(o));
    CHECK(o[0] >= 127 && o[0] <= 128 && o[1] >= 127 && o[1] <= 128 && o[2] == 100);
}

static void test_bias_scale_sub_clamp(void)
{
    uint8_t o[4];
    reset();
    set_order(0, 0, 0, 1, 0);
    set_rgba(in.tex[0], 200, 100, 0, 255);
    /* ONE - tex */
    set_stage(0, cenv(ZERO, TEXC, ONE, ONE, 0, 1, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, ATEX, 0, 0, 1, 0, PREV, 0, 0));
    CHECK(run(o) && eq(o, 55, 155, 255, 255));
    /* tex + 0.5 and tex - 0.5, clamped */
    set_stage(0, cenv(ZERO, ZERO, ZERO, TEXC, 1, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, ATEX, 2, 0, 1, 0, PREV, 0, 0));
    CHECK(run(o) && eq(o, 255, 228, 128, 127));
    /* x2, x4, x0.5 with clamp */
    set_stage(0, cenv(ZERO, ZERO, ZERO, TEXC, 0, 0, 1, 1, PREV), aenv(AZERO, AZERO, AZERO, ATEX, 0, 0, 1, 3, PREV, 0, 0));
    CHECK(run(o) && eq(o, 255, 200, 0, 128));
    set_stage(0, cenv(ZERO, ZERO, ZERO, TEXC, 0, 0, 1, 2, PREV), aenv(AZERO, AZERO, AZERO, ATEX, 0, 0, 1, 0, PREV, 0, 0));
    CHECK(run(o) && eq(o, 255, 255, 0, 255));

    /* Unclamped x2: 400 stays in PREV as an 11-bit value; the output keeps the low 8 bits. A second
     * stage sees 400 as d and 400 & 255 = 144 as b. */
    set_stages(2);
    set_stage(0, cenv(ZERO, ZERO, ZERO, TEXC, 0, 0, 0, 1, PREV), aenv(AZERO, AZERO, AZERO, ATEX, 0, 0, 1, 0, PREV, 0, 0));
    set_stage(1, cenv(ZERO, ZERO, ZERO, CPREV, 0, 0, 0, 0, PREV), aenv(AZERO, AZERO, AZERO, AA_PREV, 0, 0, 1, 0, PREV, 0, 0));
    CHECK(run(o) && eq(o, 400 & 255, 200, 0, 255));
    set_stage(1, cenv(ZERO, CPREV, ONE, ZERO, 0, 0, 0, 0, PREV), aenv(AZERO, AZERO, AZERO, AA_PREV, 0, 0, 1, 0, PREV, 0, 0));
    CHECK(run(o) && eq(o, 144, 200, 0, 255));
    /* clamped second stage: 400 -> 255 */
    set_stage(1, cenv(ZERO, ZERO, ZERO, CPREV, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, AA_PREV, 0, 0, 1, 0, PREV, 0, 0));
    CHECK(run(o) && eq(o, 255, 200, 0, 255));
    /* unclamped range ends at 1023 */
    set_stage(1, cenv(ZERO, ZERO, ZERO, CPREV, 0, 0, 0, 2, PREV), aenv(AZERO, AZERO, AZERO, AA_PREV, 0, 0, 1, 0, PREV, 0, 0));
    CHECK(run(o) && eq(o, 1023 & 255, 800 & 255, 0, 255));
}

static void test_registers_and_dest(void)
{
    uint8_t o[4];
    reset();
    /* negative register value as d: clamped to 0, or wrapped to 156 in the output */
    write_reg(1, 0, -100, 50, 0, 7);
    set_stage(0, cenv(ZERO, ZERO, ZERO, C0, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, AA0, 0, 0, 1, 0, PREV, 0, 0));
    CHECK(run(o) && eq(o, 0, 50, 0, 7));
    set_stage(0, cenv(ZERO, ZERO, ZERO, C0, 0, 0, 0, 0, PREV), aenv(AZERO, AZERO, AZERO, AA0, 0, 0, 1, 0, PREV, 0, 0));
    CHECK(run(o) && eq(o, 156, 50, 0, 7));

    /* stage 0 writes REG1 (colour) and REG2 (alpha); stage 1 reads them back */
    set_stages(2);
    set_order(0, 1, 0, 1, 7);
    set_rgba(in.tex[1], 9, 8, 7, 6);
    set_stage(0, cenv(ZERO, ZERO, ZERO, TEXC, 0, 0, 1, 0, REG1), aenv(AZERO, AZERO, AZERO, ATEX, 0, 0, 1, 0, REG2, 0, 0));
    set_stage(1, cenv(ZERO, ZERO, ZERO, C1, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, AA2, 0, 0, 1, 0, PREV, 0, 0));
    CHECK(run(o) && eq(o, 9, 8, 7, 6));
    /* A1 broadcast as colour input, and REG1's alpha untouched by the colour write */
    write_reg(2, 0, 0, 0, 0, 77);
    set_stage(1, cenv(ZERO, ZERO, ZERO, A1, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, AA1, 0, 0, 1, 0, PREV, 0, 0));
    CHECK(run(o) && eq(o, 77, 77, 77, 77));

    /* the output is the last stage's result even when it goes to another register */
    set_stage(1, cenv(ZERO, ZERO, ZERO, ONE, 0, 0, 1, 0, REG0), aenv(AZERO, AZERO, AZERO, AZERO, 0, 0, 1, 0, REG0, 0, 0));
    CHECK(run(o) && eq(o, 255, 255, 255, 0));
}

static void test_konst(void)
{
    static const int fractions[8] = {255, 223, 191, 159, 128, 96, 64, 32};
    uint8_t o[4];
    reset();
    write_reg(0, 1, 1, 2, 3, 4);
    write_reg(1, 1, 11, 12, 13, 14);
    write_reg(2, 1, 21, 22, 23, 24);
    write_reg(3, 1, 31, 32, 33, 34);
    set_stage(0, cenv(ZERO, ZERO, ZERO, KONST, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, AKONST, 0, 0, 1, 0, PREV, 0, 0));
    for (unsigned k = 0; k < 8; k++) {
        set_ksel(0, k, k);
        CHECK(run(o) && eq(o, fractions[k], fractions[k], fractions[k], fractions[k]));
    }
    set_ksel(0, 0x0D, 0x1E); /* K1 RGB, K2 alpha */
    CHECK(run(o) && eq(o, 11, 12, 13, 24));
    set_ksel(0, 0x17, 0x10); /* K3 green broadcast, K0 red */
    CHECK(run(o) && eq(o, 32, 32, 32, 1));
    set_ksel(0, 0x1B, 0x19); /* K3 blue, K1 blue */
    CHECK(run(o) && eq(o, 33, 33, 33, 13));

    /* odd stage: its selections sit in the upper half of the KSEL word */
    set_stages(2);
    set_ksel(0, 0, 0);
    set_ksel(1, 0x0E, 0x1C);
    set_stage(1, cenv(ZERO, ZERO, ZERO, KONST, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, AKONST, 0, 0, 1, 0, PREV, 0, 0));
    CHECK(run(o) && eq(o, 21, 22, 23, 4));
}

static void test_orders_and_swaps(void)
{
    uint8_t o[4];
    reset();
    set_rgba(in.tex[5], 10, 20, 30, 40);
    set_rgba(in.ras[1], 50, 60, 70, 80);
    set_stage(0, cenv(ZERO, ZERO, ZERO, TEXC, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, ARAS, 0, 0, 1, 0, PREV, 0, 0));
    set_order(0, 5, 2, 1, 1);
    CHECK(run(o) && eq(o, 10, 20, 30, 80));
    /* texture disabled reads 0; channel 7 reads 0 */
    set_order(0, 5, 2, 0, 7);
    CHECK(run(o) && eq(o, 0, 0, 0, 0));

    /* swap table 2 for the texture (B G R A), table 3 for the rasterised colour (A A A R) */
    set_order(0, 5, 2, 1, 1);
    set_swap(2, 2, 1, 0, 3);
    set_swap(3, 3, 3, 3, 0);
    set_stage(0, cenv(ZERO, ZERO, ZERO, TEXC, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, ARAS, 0, 0, 1, 0, PREV, 3, 2));
    CHECK(run(o) && eq(o, 30, 20, 10, 50));
    set_stage(0, cenv(ZERO, ZERO, ZERO, RASC, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, ATEX, 0, 0, 1, 0, PREV, 3, 2));
    CHECK(run(o) && eq(o, 80, 80, 80, 40));

    /* odd stage order sits in the upper half of the TREF word */
    set_stages(2);
    set_order(1, 6, 0, 1, 0);
    set_rgba(in.tex[6], 1, 2, 3, 4);
    set_stage(1, cenv(ZERO, ZERO, ZERO, TEXC, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, ATEX, 0, 0, 1, 0, PREV, 0, 0));
    CHECK(run(o) && eq(o, 1, 2, 3, 4));
}

static void test_compare(void)
{
    uint8_t o[4];
    reset();
    set_order(0, 0, 0, 1, 0);
    /* d = 0, c = 255: the output is 255 where the comparison of tex (a) and ras (b) holds */
    for (unsigned op = 0; op < 8; op++) {
        unsigned sub = op & 1;
        unsigned scale = op >> 1;
        set_stage(0, cenv(TEXC, RASC, ONE, ZERO, 3, sub, 1, scale, PREV),
                  aenv(ATEX, ARAS, AKONST, AZERO, 3, sub, 1, scale, PREV, 0, 0));
        set_ksel(0, 0, 0);
        set_rgba(in.tex[0], 5, 9, 1, 20);
        set_rgba(in.ras[0], 5, 8, 2, 20);
        CHECK(run(o));
        int gt = sub == 0;
        int want_r, want_g, want_b, want_a;
        switch (scale) {
        case 0: /* R8 */
            want_r = want_g = want_b = want_a = gt ? 0 : 255;
            break;
        case 1: /* GR16: 9:5 against 8:5 */
            want_r = want_g = want_b = want_a = gt ? 255 : 0;
            break;
        case 2: /* BGR24: 1:9:5 against 2:8:5 */
            want_r = want_g = want_b = want_a = 0;
            break;
        default: /* RGB8 / A8, per component */
            want_r = gt ? 0 : 255;
            want_g = gt ? 255 : 0;
            want_b = 0;
            want_a = gt ? 0 : 255;
            break;
        }
        fprintf(stderr, "%s", eq(o, want_r, want_g, want_b, want_a) ? "" : "  (compare op above)\n");
        CHECK(o[0] == want_r && o[1] == want_g && o[2] == want_b && o[3] == want_a);
    }
    /* d is added: d = 10, c = 20 where the comparison holds */
    write_reg(1, 0, 10, 10, 10, 10);
    write_reg(2, 0, 20, 20, 20, 20);
    set_stage(0, cenv(TEXC, RASC, C1, C0, 3, 0, 1, 3, PREV), aenv(ATEX, ARAS, AA1, AA0, 3, 0, 1, 3, PREV, 0, 0));
    set_rgba(in.tex[0], 6, 1, 3, 30);
    set_rgba(in.ras[0], 5, 1, 4, 20);
    CHECK(run(o) && eq(o, 30, 10, 10, 30));
}

static void test_alpha_test(void)
{
    uint8_t o[4];
    reset();
    set_stage(0, cenv(ZERO, ZERO, ZERO, ZERO, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, AKONST, 0, 0, 1, 0, PREV, 0, 0));
    set_ksel(0, 0, 4); /* alpha 128 */
    struct { unsigned func; int pass_at_128_ref_100; } funcs[8] = {
        {0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 1}, {5, 1}, {6, 1}, {7, 1},
    };
    for (unsigned i = 0; i < 8; i++) {
        bp[0xF3] = 100 | funcs[i].func << 16 | 7u << 19;
        CHECK(run(o) == funcs[i].pass_at_128_ref_100);
    }
    bp[0xF3] = 128 | 2u << 16 | 7u << 19; /* equal */
    CHECK(run(o) == 1);
    /* comp0 = greater than 200 (false), comp1 = less than 200 (true) under each logic op */
    static const int want[4] = {0, 1, 1, 0};
    for (unsigned logic = 0; logic < 4; logic++) {
        bp[0xF3] = 200 | 200u << 8 | 4u << 16 | 1u << 19 | logic << 22;
        CHECK(run(o) == want[logic]);
    }
    bp[0xF3] = 0; /* never, never, AND */
    CHECK(run(o) == 0);
}

static void test_sixteen_stages(void)
{
    uint8_t o[4];
    reset();
    set_stages(16);
    write_reg(1, 0, 1, 1, 1, 1);
    set_stage(0, cenv(ZERO, ZERO, ZERO, ZERO, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, AZERO, 0, 0, 1, 0, PREV, 0, 0));
    for (unsigned s = 1; s < 16; s++)
        set_stage(s, cenv(ZERO, ZERO, ZERO, CPREV, 0, 0, 1, 1, PREV), aenv(AZERO, AZERO, AZERO, AA_PREV, 1, 0, 1, 0, PREV, 0, 0));
    /* stage 1 doubles 0 -> 0; make stage 0 start from 1 instead and check stage 15 ran */
    set_stage(0, cenv(ZERO, ZERO, ZERO, C0, 0, 0, 0, 0, PREV), aenv(AZERO, AZERO, AZERO, AZERO, 0, 0, 1, 0, PREV, 0, 0));
    CHECK(run(o) && eq(o, 255, 255, 255, 255)); /* 1 << 15 clamped; alpha 15 * 128 clamped */
    set_stages(9);
    CHECK(run(o) && eq(o, 255, 255, 255, 255));
    set_stages(8); /* stages 1-7 double: 128; alpha 7 * 128 clamped */
    CHECK(run(o) && eq(o, 128, 128, 128, 255));
}

static void test_unsupported(void)
{
    reset();
    CHECK(fzgx_tev_unsupported(bp) == 0);
    bp[0x00] |= 1u << 16;
    CHECK(fzgx_tev_unsupported(bp) == FZGX_TEV_UNSUP_INDIRECT);
    reset();
    set_stages(2);
    set_order(1, 0, 0, 0, 5);
    CHECK(fzgx_tev_unsupported(bp) == FZGX_TEV_UNSUP_ALPHA_BUMP);
    set_stages(1); /* stage 1 inactive */
    CHECK(fzgx_tev_unsupported(bp) == 0);
    bp[0xF1] = 2u << 21; /* fog is implemented */
    CHECK(fzgx_tev_unsupported(bp) == 0);
    bp[0xF5] = 1u << 2;
    CHECK(fzgx_tev_unsupported(bp) == FZGX_TEV_UNSUP_ZTEX);
}

/* Fog registers as the SDK writes them: A and C as the top 20 bits of a float. */
static uint32_t fog20(float f)
{
    uint32_t w;
    memcpy(&w, &f, 4);
    return w >> 12;
}

static void set_fog(float a, uint32_t b_m, uint32_t b_s, float c, unsigned ortho, unsigned fsel, uint32_t rgb)
{
    bp[0xEE] = fog20(a);
    bp[0xEF] = b_m;
    bp[0xF0] = b_s;
    bp[0xF1] = fog20(c) | ortho << 20 | fsel << 21;
    bp[0xF2] = rgb;
}

static void test_fog(void)
{
    uint8_t o[4];
    reset();
    set_stage(0, cenv(ZERO, ZERO, ZERO, KONST, 0, 0, 1, 0, PREV), aenv(AZERO, AZERO, AZERO, AKONST, 0, 0, 1, 0, PREV, 0, 0));
    write_reg(0, 1, 200, 40, 0, 99);
    set_ksel(0, 0x0C, 0x1C); /* K0 RGB, K0 alpha */

    /* off: no change */
    set_fog(1.0f, 0, 0, 0.0f, 1, 0, 0x649600);
    in.depth = 0x800000;
    CHECK(run(o) && eq(o, 200, 40, 0, 99));

    /* orthographic linear, a = 1, c = 0: fog = z / 2^24 = 0.5; colour halfway to (100, 150, 0) */
    set_fog(1.0f, 0, 0, 0.0f, 1, 2, 0x649600);
    CHECK(run(o) && eq(o, 150, 95, 0, 99));
    /* c = 0.25 -> 0.25: f = 64 */
    set_fog(1.0f, 0, 0, 0.25f, 1, 2, 0x649600);
    CHECK(run(o) && eq(o, (200 * 192 + 100 * 64) >> 8, (40 * 192 + 150 * 64) >> 8, 0, 99));
    /* z = 0: no fog; z = max: full fog */
    set_fog(1.0f, 0, 0, 0.0f, 1, 2, 0x649600);
    in.depth = 0;
    CHECK(run(o) && eq(o, 200, 40, 0, 99));
    in.depth = 0xFFFFFF;
    CHECK(run(o) && eq(o, 100, 150, 0, 99));

    /* perspective: a = 0.25, b_m = 2^23, b_s = 1, z = 2^23: a * 2^24 / (2^23 - 2^22) = 1 */
    in.depth = 1u << 23;
    set_fog(0.25f, 1u << 23, 1, 0.0f, 0, 2, 0x649600);
    CHECK(run(o) && eq(o, 100, 150, 0, 99));
    /* the same depth with a = 0.125: 0.5 -> exp 1 - 2^-4 = 0.9375 (f 240), exp2 1 - 2^-2 (f 192),
     * backexp 2^-4 (f 16), backexp2 2^-2 (f 64) */
    static const struct { unsigned fsel, f; } fns[4] = {{4, 240}, {5, 192}, {6, 16}, {7, 64}};
    for (int i = 0; i < 4; i++) {
        set_fog(0.125f, 1u << 23, 1, 0.0f, 0, fns[i].fsel, 0x649600);
        unsigned f = fns[i].f;
        CHECK(run(o) && eq(o, (int)((200 * (256 - f) + 100 * f) >> 8), (int)((40 * (256 - f) + 150 * f) >> 8), 0, 99));
    }
    /* depth past the B term: as far as fog goes */
    in.depth = 0xFFFFFF;
    set_fog(0.125f, 1u << 22, 1, 0.0f, 0, 2, 0x649600);
    CHECK(run(o) && eq(o, 100, 150, 0, 99));
    /* fog does not change the alpha test: alpha 99 against a reference of 100 */
    bp[0xF3] = 100 | 4u << 16 | 7u << 19; /* greater than 100: fails */
    CHECK(run(o) == 0);
    in.depth = 0;
}

int main(void)
{
    test_layout();
    test_regs();
    test_passthrough_and_modulate();
    test_bias_scale_sub_clamp();
    test_registers_and_dest();
    test_konst();
    test_orders_and_swaps();
    test_compare();
    test_alpha_test();
    test_sixteen_stages();
    test_unsupported();
    test_fog();
    if (g_fail) return 1;
    puts("test_gx_tev: OK");
    return 0;
}
