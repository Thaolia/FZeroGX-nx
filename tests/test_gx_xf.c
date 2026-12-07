/* XF reference model: uniform packing, vertex packing, position transform and projection, colour
 * channels and lights, texture coordinate generation. XF words are written here from the register
 * layout, independently of gx_xf.c; expected values are worked out by hand. */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "gx_xf.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); g_fail = 1; } } while (0)
#define NEAR(a, b) near_at(__LINE__, #a, (a), (b))

static int near_at(int line, const char *what, float got, float want)
{
    if (fabsf(got - want) <= 1e-5f * (1.0f + fabsf(want))) return 1;
    fprintf(stderr, "%s:%d: %s = %.7g, want %.7g\n", __FILE__, line, what, got, want);
    g_fail = 1;
    return 0;
}

static uint32_t xf[0x1058];
static uint32_t vcd;
static fzgx_gp_vertex vtx;
static fzgx_xf_out out;

static void setf(unsigned a, float f) { memcpy(&xf[a], &f, 4); }

/* Row r of the matrix memory at base (0x000 or 0x500): 4 floats. */
static void row4(unsigned base, unsigned r, float a, float b, float c, float d)
{
    setf(base + r * 4, a);
    setf(base + r * 4 + 1, b);
    setf(base + r * 4 + 2, c);
    setf(base + r * 4 + 3, d);
}

static void identity_pos(unsigned r)
{
    row4(0, r, 1, 0, 0, 0);
    row4(0, r + 1, 0, 1, 0, 0);
    row4(0, r + 2, 0, 0, 1, 0);
}

static void identity_nrm(unsigned r)
{
    for (unsigned i = 0; i < 9; i++) setf(0x400 + r * 3 + i, i % 4 == 0 ? 1.0f : 0.0f);
}

/* Light l: colour 0xRRGGBBAA, cosine and distance attenuation, position, direction. */
static void light(unsigned l, uint32_t color, const float a[3], const float k[3], const float pos[3],
                  const float dir[3])
{
    unsigned b = 0x600 + l * 16;
    xf[b + 3] = color;
    for (int i = 0; i < 3; i++) {
        setf(b + 4 + i, a[i]);
        setf(b + 7 + i, k[i]);
        setf(b + 10 + i, pos[i]);
        setf(b + 13 + i, dir[i]);
    }
}

static uint32_t chan(unsigned matsrc, unsigned enable, unsigned lights, unsigned ambsrc, unsigned diff,
                     unsigned attn_on, unsigned spot)
{
    return matsrc | enable << 1 | (lights & 15) << 2 | ambsrc << 6 | diff << 7 | attn_on << 9 | spot << 10 |
           (lights >> 4) << 11;
}

static uint32_t texgen(unsigned stq, unsigned abc1, unsigned type, unsigned row, unsigned emboss_src)
{
    return stq << 1 | abc1 << 2 | type << 4 | row << 7 | emboss_src << 12;
}

static void reset(void)
{
    memset(xf, 0, sizeof xf);
    memset(&vtx, 0, sizeof vtx);
    vcd = 1u << 9; /* direct position only */
    identity_pos(0);
    identity_nrm(0);
    xf[0x1026] = 1; /* orthographic, all parameters 0 */
}

static void run(void)
{
    fzgx_xf_uniforms u;
    fzgx_xf_pack(&u, xf, vcd);
    fzgx_xf_eval(&u, &vtx, &out);
}

static void test_layout(void)
{
    CHECK(sizeof(fzgx_xf_uniforms) == 207 * 16);
    CHECK(sizeof(fzgx_xf_vertex) == 132);
    CHECK(offsetof(fzgx_xf_vertex, bnm) == 24 && offsetof(fzgx_xf_vertex, tan) == 36);
    CHECK(offsetof(fzgx_xf_vertex, clr) == 48 && offsetof(fzgx_xf_vertex, tex) == 56 &&
          offsetof(fzgx_xf_vertex, idx) == 120);

    for (unsigned i = 0; i < 0x1058; i++) xf[i] = 0x10000000u | i;
    fzgx_xf_uniforms u;
    fzgx_xf_pack(&u, xf, 0xABCD);
    CHECK(u.w[0] == (0x10000000u | 0x000) && u.w[255] == (0x10000000u | 0x0FF));
    CHECK(u.w[256] == (0x10000000u | 0x400) && u.w[351] == (0x10000000u | 0x45F));
    CHECK(u.w[352] == (0x10000000u | 0x500) && u.w[607] == (0x10000000u | 0x5FF));
    CHECK(u.w[608] == (0x10000000u | 0x600) && u.w[735] == (0x10000000u | 0x67F));
    CHECK(u.w[736] == (0x10000000u | 0x1000) && u.w[823] == (0x10000000u | 0x1057));
    CHECK(u.w[824] == 0xABCD && u.w[825] == 8 && u.w[826] == 0x3F800000u && u.w[827] == 0x3F800000u);

    fzgx_gp_vertex v;
    memset(&v, 0, sizeof v);
    v.pnmtx = 3;
    for (int i = 0; i < 8; i++) v.texmtx[i] = (uint8_t)(30 + 3 * i);
    fzgx_xf_vertex p;
    fzgx_gp_vertex_pack(&p, &v);
    CHECK(p.idx[0] == (3u | 30u << 8 | 33u << 16 | 36u << 24));
    CHECK(p.idx[1] == (39u | 42u << 8 | 45u << 16 | 48u << 24));
    CHECK(p.idx[2] == 51u);
}

static void test_position(void)
{
    reset();
    /* rows 3-5: identity plus a translation (1, 2, 3) */
    row4(0, 3, 1, 0, 0, 1);
    row4(0, 4, 0, 1, 0, 2);
    row4(0, 5, 0, 0, 1, 3);
    vtx.pnmtx = 3;
    vtx.pos[0] = 1;
    vtx.pos[1] = 1;
    vtx.pos[2] = -10;
    const float p[6] = {2, 0.5f, 3, 0.25f, -1, -2};
    for (int i = 0; i < 6; i++) setf(0x1020 + i, p[i]);

    xf[0x1026] = 0; /* perspective: view (2, 3, -7) */
    run();
    NEAR(out.pos[0], 2 * 2 + 0.5f * -7);
    NEAR(out.pos[1], 3 * 3 + 0.25f * -7);
    NEAR(out.pos[2], -1 * -7 - 2);
    NEAR(out.pos[3], 7);

    xf[0x1026] = 1;
    run();
    NEAR(out.pos[0], 2 * 2 + 0.5f);
    NEAR(out.pos[1], 3 * 3 + 0.25f);
    NEAR(out.pos[2], 5);
    NEAR(out.pos[3], 1);

    /* row 63 wraps: rows 64 and 65 are words 0-7 */
    reset();
    row4(0, 63, 1, 0, 0, 0);
    row4(0, 0, 0, 0, 2, 0);
    row4(0, 1, 0, 3, 0, 0);
    setf(0x1020, 1);
    setf(0x1022, 1);
    setf(0x1024, 1);
    vtx.pnmtx = 63;
    vtx.pos[0] = 5;
    vtx.pos[1] = 6;
    vtx.pos[2] = 7;
    run();
    NEAR(out.pos[0], 5);
    NEAR(out.pos[1], 14);
    NEAR(out.pos[2], 18);
}

static void test_channels(void)
{
    const float zero3[3] = {0, 0, 0};
    reset();
    vcd |= 1u << 13; /* colour 0 sent */
    vtx.clr[0][0] = 255;
    vtx.clr[0][1] = 128;
    vtx.clr[0][2] = 0;
    vtx.clr[0][3] = 51;

    /* one channel, material from the register, alpha from the vertex, no lighting */
    xf[0x1009] = 1;
    xf[0x100C] = 0x80FF4020;
    xf[0x100D] = 0xFFFFFFFF;
    xf[0x100E] = chan(0, 0, 0, 0, 0, 0, 0);
    xf[0x1010] = chan(1, 0, 0, 0, 0, 0, 0);
    xf[0x100F] = xf[0x1011] = chan(0, 0, 0, 0, 0, 0, 0);
    run();
    NEAR(out.clr[0][0], 128 / 255.0f);
    NEAR(out.clr[0][1], 1.0f);
    NEAR(out.clr[0][2], 64 / 255.0f);
    NEAR(out.clr[0][3], 51 / 255.0f);
    for (int k = 0; k < 4; k++) NEAR(out.clr[1][k], 0.0f); /* channel 1 not generated */

    /* lighting with ambient only: vertex material times register ambient */
    xf[0x100A] = 0x404040FF;
    xf[0x100E] = chan(1, 1, 0, 0, 2, 0, 0);
    run();
    NEAR(out.clr[0][0], 64 / 255.0f);
    NEAR(out.clr[0][1], (128 / 255.0f) * (64 / 255.0f));
    NEAR(out.clr[0][2], 0.0f);

    /* missing vertex colour reads white */
    vcd &= ~(3u << 13);
    run();
    NEAR(out.clr[0][1], 64 / 255.0f);
    NEAR(out.clr[0][3], 1.0f);
    vcd |= 1u << 13;

    /* light 2 straight above a vertex at the origin, normal +Z */
    const float up[3] = {0, 0, 10};
    const float one_a[3] = {1, 0, 0};
    light(2, 0x80000000, one_a, one_a, up, zero3);
    xf[0x100A] = 0x20202000;
    xf[0x100C] = 0xFFFFFFFF;
    vtx.nrm[2] = 1;
    xf[0x100E] = chan(0, 1, 1u << 2, 0, 2, 0, 0); /* clamp */
    run();
    NEAR(out.clr[0][0], 160 / 255.0f);
    NEAR(out.clr[0][1], 32 / 255.0f);
    xf[0x100E] = chan(0, 1, 1u << 3, 0, 2, 0, 0); /* light 3 only: off */
    run();
    NEAR(out.clr[0][0], 32 / 255.0f);
    /* normal away from the light: sign subtracts (clamped at 0), clamp adds nothing, none adds all */
    vtx.nrm[2] = -1;
    xf[0x100E] = chan(0, 1, 1u << 2, 0, 1, 0, 0);
    run();
    NEAR(out.clr[0][0], 0.0f);
    xf[0x100E] = chan(0, 1, 1u << 2, 0, 2, 0, 0);
    run();
    NEAR(out.clr[0][0], 32 / 255.0f);
    xf[0x100E] = chan(0, 1, 1u << 2, 0, 0, 0, 0);
    run();
    NEAR(out.clr[0][0], 160 / 255.0f);
    /* the normal goes through the normal matrix of the vertex's row (rows 3: flips Z) */
    identity_pos(3);
    for (unsigned i = 0; i < 9; i++) setf(0x400 + 3 * 3 + i, i == 0 || i == 4 ? 1.0f : (i == 8 ? -1.0f : 0.0f));
    vtx.pnmtx = 3;
    xf[0x100E] = chan(0, 1, 1u << 2, 0, 1, 0, 0);
    run();
    NEAR(out.clr[0][0], 160 / 255.0f);
    vtx.pnmtx = 0;
    vtx.nrm[2] = 1;
    /* a normal along +Y lit from +Y: each row of the normal matrix counts */
    const float side[3] = {0, 10, 0};
    light(2, 0x80000000, one_a, one_a, side, zero3);
    vtx.nrm[1] = 1;
    vtx.nrm[2] = 0;
    xf[0x100E] = chan(0, 1, 1u << 2, 0, 2, 0, 0);
    run();
    NEAR(out.clr[0][0], 160 / 255.0f);
    vtx.nrm[1] = 0;
    vtx.nrm[2] = 1;

    /* spot: light 5 at distance 2, aimed at the vertex: (0.5 + 0.5 * 1) / (1 + 0.5 * 2 + 0.25 * 4) */
    const float spot_a[3] = {0.5f, 0.5f, 0};
    const float spot_k[3] = {1, 0.5f, 0.25f};
    const float at2[3] = {0, 0, 2};
    const float down[3] = {0, 0, 1};
    light(5, 0xFF000000, spot_a, spot_k, at2, down);
    xf[0x100A] = 0;
    xf[0x100E] = chan(0, 1, 1u << 5, 0, 2, 1, 1);
    run();
    NEAR(out.clr[0][0], 1.0f / 3.0f);

    /* specular: direction (0, 0, 5), half-angle (0, 0.6, 0.8): c = 0.8, a = c^2, k = 1 */
    const float spec_a[3] = {0, 0, 1};
    const float spec_k[3] = {1, 0, 0};
    const float dir5[3] = {0, 0, 5};
    const float half[3] = {0, 0.6f, 0.8f};
    light(0, 0xFF000000, spec_a, spec_k, dir5, half);
    xf[0x100E] = chan(0, 1, 1, 0, 0, 1, 0);
    run();
    NEAR(out.clr[0][0], 0.64f);
    /* facing away from the light: no specular */
    vtx.nrm[2] = -1;
    run();
    NEAR(out.clr[0][0], 0.0f);
    vtx.nrm[2] = 1;

    /* alpha lit under its own control word: ambient alpha 0x40 plus light 0's alpha 0x20 */
    const float ka[3] = {1, 0, 0};
    light(0, 0x00000020, ka, ka, up, zero3);
    xf[0x100A] = 0x00000040;
    xf[0x100C] = 0xFFFFFFFF;
    xf[0x1010] = chan(0, 1, 1, 0, 2, 0, 0);
    run();
    NEAR(out.clr[0][3], 0x60 / 255.0f);

    /* channel 1 with two channels on, ambient from the vertex's colour 1 (white: not sent) */
    xf[0x1009] = 2;
    xf[0x100D] = 0x80808080;
    xf[0x100F] = chan(0, 1, 0, 1, 2, 0, 0);
    xf[0x1011] = chan(0, 0, 0, 0, 0, 0, 0);
    run();
    NEAR(out.clr[1][0], 128 / 255.0f);
    NEAR(out.clr[1][3], 128 / 255.0f);
}

static void test_texgen(void)
{
    reset();
    vtx.pos[0] = 1;
    vtx.pos[1] = 2;
    vtx.pos[2] = -10;
    vtx.tex[0][0] = 0.5f;
    vtx.tex[0][1] = 1.0f;
    vtx.texmtx[0] = 30;
    vtx.texmtx[1] = 33;
    vtx.texmtx[2] = 36;
    row4(0, 30, 2, 0, 0, 0.5f);
    row4(0, 31, 0, 3, 0, 0.25f);
    identity_pos(33);
    row4(0, 36, 1, 0, 0, 0);
    row4(0, 37, 0, 1, 0, 0);
    row4(0, 38, 0, 0, 1, 0);

    xf[0x103F] = 3;
    xf[0x1040] = texgen(0, 0, 0, 5, 0); /* ST from texture coordinate 0 */
    xf[0x1041] = texgen(1, 1, 0, 0, 0); /* STQ from the position, ABC1 */
    xf[0x1042] = texgen(1, 0, 0, 0, 0); /* STQ from the position, AB11: Q = 1 */
    run();
    NEAR(out.tex[0][0], 1.5f);
    NEAR(out.tex[0][1], 3.25f);
    NEAR(out.tex[0][2], 1.0f);
    NEAR(out.tex[1][0], 1.0f);
    NEAR(out.tex[1][1], 2.0f);
    NEAR(out.tex[1][2], -10.0f);
    NEAR(out.tex[2][2], 1.0f);
    for (int t = 3; t < 8; t++) {
        NEAR(out.tex[t][0], 0.0f);
        NEAR(out.tex[t][2], 1.0f);
    }

    /* dual texture transform: normalise, then post matrix rows 2-4 */
    xf[0x1012] = 1;
    xf[0x1050] = 2u | 1u << 8;
    xf[0x1051] = 5u;
    row4(0x500, 2, 1, 0, 0, 10);
    row4(0x500, 3, 0, 1, 0, 20);
    row4(0x500, 4, 0, 0, 1, 0);
    row4(0x500, 5, 2, 0, 0, 0);
    row4(0x500, 6, 0, 2, 0, 0);
    row4(0x500, 7, 0, 0, 2, 0);
    run();
    float len = sqrtf(1.5f * 1.5f + 3.25f * 3.25f + 1.0f);
    NEAR(out.tex[0][0], 1.5f / len + 10);
    NEAR(out.tex[0][1], 3.25f / len + 20);
    NEAR(out.tex[0][2], 1.0f / len);
    NEAR(out.tex[1][0], 2.0f);
    NEAR(out.tex[1][2], -20.0f);
    xf[0x1012] = 0;

    /* colour texgen: S and T are channel 0's red and green; bump copies its source texgen */
    vcd |= 1u << 13;
    vtx.clr[0][0] = 51;
    vtx.clr[0][1] = 102;
    xf[0x1009] = 1;
    xf[0x100E] = chan(1, 0, 0, 0, 0, 0, 0);
    xf[0x1041] = texgen(0, 0, 2, 2, 0);
    xf[0x1042] = texgen(0, 0, 1, 5, 0);
    run();
    NEAR(out.tex[1][0], 0.2f);
    NEAR(out.tex[1][1], 0.4f);
    NEAR(out.tex[1][2], 1.0f);
    NEAR(out.tex[2][0], 1.5f);
    NEAR(out.tex[2][1], 3.25f);
}

/* Binormal (row 3) and tangent (row 4) sources, and a bump texgen: the source texgen plus the
 * vertex-to-light direction projected on the tangent (S) and binormal (T), both through the
 * normal matrix. Here the normal matrix maps a model vector (x, y, z) to (z, x, y). */
static void test_bump(void)
{
    reset();
    for (unsigned i = 0; i < 9; i++) setf(0x400 + i, 0.0f);
    setf(0x400 + 2, 1.0f);           /* row 0: (0, 0, 1) */
    setf(0x400 + 3, 1.0f);           /* row 1: (1, 0, 0) */
    setf(0x400 + 7, 1.0f);           /* row 2: (0, 1, 0) */
    vtx.pos[0] = 1;
    vtx.pos[1] = 2;
    vtx.bnm[0] = 3;                  /* (3, 0, 0) -> view (0, 3, 0) -> (0, 1, 0) */
    vtx.tan[2] = 2;                  /* (0, 0, 2) -> view (2, 0, 0) -> (1, 0, 0) */
    vtx.tex[0][0] = 0.5f;
    vtx.tex[0][1] = 0.25f;
    vtx.texmtx[0] = 30;
    vtx.texmtx[2] = 33;
    vtx.texmtx[3] = 33;
    row4(0, 30, 1, 0, 0, 0);
    row4(0, 31, 0, 1, 0, 0);
    identity_pos(33);
    const float zero[3] = {0, 0, 0};
    const float lpos[3] = {4, 6, 12}; /* from (1, 2, 0): (3, 4, 12) / 13 */
    light(1, 0xFFFFFFFFu, zero, zero, lpos, zero);

    xf[0x103F] = 4;
    xf[0x1040] = texgen(0, 0, 0, 5, 0);                /* ST from texture coordinate 0 */
    xf[0x1041] = texgen(0, 0, 1, 5, 0) | 1u << 15;     /* bump of texgen 0, light 1 */
    xf[0x1042] = texgen(1, 1, 0, 3, 0);                /* STQ from the binormal, as sent */
    xf[0x1043] = texgen(1, 1, 0, 4, 0);                /* STQ from the tangent, as sent */
    run();
    NEAR(out.tex[1][0], 0.5f + 3.0f / 13.0f);
    NEAR(out.tex[1][1], 0.25f + 4.0f / 13.0f);
    NEAR(out.tex[1][2], 1.0f);
    NEAR(out.tex[2][0], 3); NEAR(out.tex[2][1], 0); NEAR(out.tex[2][2], 0);
    NEAR(out.tex[3][0], 0); NEAR(out.tex[3][1], 0); NEAR(out.tex[3][2], 2);

    /* the vertex packing carries both vectors */
    fzgx_xf_vertex xv;
    fzgx_gp_vertex_pack(&xv, &vtx);
    CHECK(xv.bnm[0] == 3 && xv.tan[2] == 2 && xv.bnm[1] == 0 && xv.tan[1] == 0);
}

/* Specialisation key: control words of active channels and texgens kept, the rest cleared. */
static void test_spec_key(void)
{
    static fzgx_xf_uniforms u, v;
    uint32_t ku[FZGX_XF_KEY_WORDS], kv[FZGX_XF_KEY_WORDS];
    memset(&u, 0, sizeof u);
    for (int i = 0; i < 0x58; i++) u.w[736 + i] = 0x5A5A5A5Au;
    u.w[736 + 0x09] = 1;        /* one colour channel */
    u.w[736 + 0x3F] = 2;        /* two texgens */
    u.w[736 + 0x12] = 1;        /* dual transform on */
    u.w[824] = 0xFFFFFFFFu;
    u.w[825] = 8;
    fzgx_xf_spec_key(&u, ku);
    CHECK(ku[0] == 1);
    CHECK(ku[1] == 0x5A5A5A5Au && ku[2] == 0 && ku[3] == 0x5A5A5A5Au && ku[4] == 0); /* 0x0E-0x11 */
    CHECK(ku[5] == 1);
    CHECK(ku[6] == 0x5A5A5A5Au);                                                    /* 0x26 */
    CHECK(ku[7] == 2);
    CHECK(ku[8] == 0x5A5A5A5Au && ku[9] == 0x5A5A5A5Au && ku[10] == 0);             /* 0x40-0x42 */
    CHECK(ku[16] == (0x5A5A5A5Au & 0x13Fu) && ku[17] == ku[16] && ku[18] == 0);      /* 0x50-0x52 */
    CHECK(ku[24] == 0x1E000u && ku[25] == 8);

    /* matrices, colours, lights and the 16:9 scale are data; the dual transform switch is not */
    v = u;
    v.w[3] = 7;
    v.w[736 + 0x0A] = 1;
    v.w[700] = 9;
    v.w[826] = 0x3F400000u;
    fzgx_xf_spec_key(&v, kv);
    CHECK(!memcmp(ku, kv, sizeof ku) && fzgx_xf_spec_hash(ku) == fzgx_xf_spec_hash(kv));
    v.w[736 + 0x12] = 0;
    fzgx_xf_spec_key(&v, kv);
    CHECK(kv[16] == 0 && kv[17] == 0 && fzgx_xf_spec_hash(ku) != fzgx_xf_spec_hash(kv));

    /* the hash src/tools/tev_spec.py's tests check: word i = i * 0x01010101 */
    for (int i = 0; i < FZGX_XF_KEY_WORDS; i++) ku[i] = (uint32_t)i * 0x01010101u;
    CHECK(fzgx_xf_spec_hash(ku) == 0x2707B507142354D9ULL);
}

static uint32_t rnd(uint32_t *seed)
{
    *seed = *seed * 1664525u + 1013904223u;
    return *seed >> 8;
}

/* The block updated in place from the written range equals the block packed afresh. */
static void test_pack_range(void)
{
    static uint32_t xf[0x1058];
    static fzgx_xf_uniforms inc, full;
    uint32_t seed = 12345;
#define RND() rnd(&seed)
    for (unsigned i = 0; i < 0x1058; i++) xf[i] = RND();
    fzgx_xf_pack(&inc, xf, 7);
    for (int round = 0; round < 400; round++) {
        uint32_t lo = 0x1058, hi = 0;
        unsigned writes = 1 + RND() % 6;
        for (unsigned k = 0; k < writes; k++) {
            static const uint32_t base[] = { 0x000, 0x400, 0x500, 0x600, 0x1000, 0x100, 0x460, 0x800, 0x1058 - 1 };
            uint32_t b = base[RND() % 9];
            uint32_t a = b + RND() % 40;
            if (a >= 0x1058) a = 0x1057;
            xf[a] = RND();
            if (a < lo) lo = a;
            if (a + 1 > hi) hi = a + 1;
        }
        uint32_t vcd = RND();
        fzgx_xf_pack_range(&inc, xf, lo, hi, vcd);
        fzgx_xf_pack(&full, xf, vcd);
        CHECK(memcmp(&inc, &full, sizeof inc) == 0);
    }
#undef RND
}

int main(void)
{
    test_pack_range();
    test_layout();
    test_position();
    test_channels();
    test_texgen();
    test_bump();
    test_spec_key();
    if (g_fail) return 1;
    puts("test_gx_xf: OK");
    return 0;
}
