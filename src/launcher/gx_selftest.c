/*
 * GX self-test: a synthetic scene sent through the whole render path (FIFO sink, command stream
 * decoder, frame recorder, frame queue, deko3d render thread), with one frame captured to the SD
 * card as a PPM. Started by the launcher when sdmc:/switch/fzerogx/gx_selftest exists; proves the
 * renderer on Ryujinx and on the console without game code.
 *
 * Scene on a dark blue clear (EFB 640x480):
 *   - top left: a triangle with red, green and blue corners (vertex colours);
 *   - top right: a 32x32 RGB565 red/yellow checkerboard on a quad, repeated twice (texture times
 *     vertex colour);
 *   - bottom left: a clockwise triangle (front on GX: drawn) and a counter-clockwise one at its
 *     right (back: culled, must not appear);
 *   - bottom right: an orange quad from a konstant colour, half covered by a white quad blended
 *     at 50 %;
 *   - top strip: the top-left triangle copied to a texture at half size (EFB texture copy, RGBA8)
 *     and drawn back small at x 310-350, y 4-34, and copied again as I8 (intensity: Y of BT.601,
 *     a grey picture, the background 46) drawn at x 260-300 through a repeating, nearest sampler
 *     with S from 0 to 2: two grey triangles side by side (a copy is read with its map's sampler);
 *   - across the middle (y 240-260): a yellow line strip 3 pixels wide; at the centre a small
 *     green square drawn with a perspective projection;
 *   - bottom middle (x 190-330, y 330-440, under the culled triangle): a white quad with linear
 *     orthographic fog at half density towards red, i.e. pink;
 *   - bottom row (y 465): five cyan points of 6 pixels;
 *   - left of the fog quad (x 200-330, y 275-325): the checkerboard through an indirect stage
 *     whose 8x8 I8 texture is 0 and 8 on alternate rows, with a matrix of 1.0 from S: every other
 *     band of 12.5 pixels is shifted by one square (8 texels), a brick pattern;
 *   - top strip right (x 370-600, y 6-34): a red quad written to the depth buffer, then a green
 *     one at the same depth with z texturing (8 bits, add, bias -128) from an 8x8 I8 texture of
 *     vertical stripes 0 and 255, depth test less or equal: green where the texel is 0 (depth
 *     - 128), red where it is 255 (depth + 127): green, red, green, red from the left;
 *   - left edge (x 10-50, y 60-200): the checkerboard at texture coordinate 1, a bump texgen of
 *     coordinate 0 with NBT normals (tangent X, binormal Y) and light 0 far along
 *     (0.25, 0, 0.968): S moves by 0.25 (8 texels, one square), so the top-left square is
 *     yellow where the plain checkerboard has red;
 *   - bottom right (x 400-600, y 446-478): a Z8 depth copy (half size, PE pixel format Z24) of the
 *     strip around the z-texturing quads (x 360-610, y 0-40), drawn back as I8: the red quad's
 *     depth (half the range, high byte 127 or 128) grey, the cleared depth around it white.
 *   - left column (x 6-38, y 290-385): a 32x32 I8 mip chain of five levels, level l all grey 20 + 50 l, drawn
 *     16, 8, 4, 2 and 1 pixels wide (the EFB is at scale 2, so those read levels 0 to 4: greys 20, 70, 120,
 *     170 and 220), below it a 16x16 CMPR texture (nearest, uploaded as BC1): tile 0 four solid blocks (red,
 *     green, blue, white), tile 1 red to blue and tile 2 red to green gradient blocks, tile 3 solid yellow; and an 8x8 CMPR
 *     texture whose blocks use the transparent entry (kept RGBA8: the last column of each block is the purple
 *     midpoint, not BC1's black).
 * In 16:9 (one capture) everything orthographic is stretched to the whole width while the
 * perspective square keeps its width.
 */
#include <stdio.h>
#include <string.h>

#include <switch.h>

#include "gx_dk.h"
#include "gx_fifo.h"
#include "gx_frame.h"
#include "launch.h"
#include "log.h"

#define TEX_ADDR 0x00100000u
#define COPY_ADDR 0x00200000u
#define IND_ADDR 0x00300000u
#define ZTEX_ADDR 0x00380000u
#define COPY_I8_ADDR 0x00400000u
#define COPY_Z8_ADDR 0x00480000u
#define MIP_ADDR 0x00500000u
#define CMPR_ADDR 0x00580000u
#define CMPR_T_ADDR 0x00600000u
#define FRAMES 90

static uint8_t g_checker[32 * 32 * 2] __attribute__((aligned(32)));
static uint8_t g_ind[8 * 8] __attribute__((aligned(32)));
static uint8_t g_ztex[8 * 8] __attribute__((aligned(32)));
static uint8_t g_mip[1408] __attribute__((aligned(32)));   /* I8 32x32, 16x16, 8x8, 4x4, 2x2: 1024 + 256 + 64 + 32 + 32 */
static uint8_t g_cmpr[128] __attribute__((aligned(32)));   /* CMPR 16x16: four tiles of four 8-byte blocks */
static uint8_t g_cmpr_t[32] __attribute__((aligned(32)));  /* CMPR 8x8: one tile */
static fzgx_fq g_q;
static fzgx_frame g_frames[2];

static const uint8_t *resolve(void *user, uint32_t address, uint32_t size)
{
    (void)user;
    if (address == TEX_ADDR && size <= sizeof g_checker) return g_checker;
    if (address == IND_ADDR && size <= sizeof g_ind) return g_ind;
    if (address == ZTEX_ADDR && size <= sizeof g_ztex) return g_ztex;
    if (address == MIP_ADDR && size <= sizeof g_mip) return g_mip;
    if (address == CMPR_ADDR && size <= sizeof g_cmpr) return g_cmpr;
    if (address == CMPR_T_ADDR && size <= sizeof g_cmpr_t) return g_cmpr_t;
    return NULL;
}

/* The C reference of the XF stage on the first recorded vertex: what the vertex shader must
 * output for it. */
static void log_reference(const fzgx_frame *f)
{
    if (f->nv == 0 || f->ns == 0) return;
    const fzgx_xf_vertex *xv = &f->v[0];
    fzgx_gp_vertex v;
    memset(&v, 0, sizeof v);
    memcpy(v.pos, xv->pos, sizeof v.pos);
    memcpy(v.nrm, xv->nrm, sizeof v.nrm);
    memcpy(v.bnm, xv->bnm, sizeof v.bnm);
    memcpy(v.tan, xv->tan, sizeof v.tan);
    memcpy(v.clr, xv->clr, sizeof v.clr);
    memcpy(v.tex, xv->tex, sizeof v.tex);
    v.pnmtx = (uint8_t)xv->idx[0];
    for (int t = 0; t < 8; t++) v.texmtx[t] = (uint8_t)(xv->idx[t < 3 ? 0 : (t < 7 ? 1 : 2)] >> (8 * ((t + 1) & 3)));
    fzgx_xf_out o;
    fzgx_xf_eval(&f->xf[f->s[f->c[0].state].xf], &v, &o);
    fzgx_log("gx_selftest: vertex 0 (%.1f, %.1f, %.1f) -> GX clip (%.3f, %.3f, %.3f, %.3f), colour %.2f %.2f %.2f %.2f",
             (double)v.pos[0], (double)v.pos[1], (double)v.pos[2], (double)o.pos[0], (double)o.pos[1],
             (double)o.pos[2], (double)o.pos[3], (double)o.clr[0][0], (double)o.clr[0][1], (double)o.clr[0][2],
             (double)o.clr[0][3]);
    const fzgx_fr_raster *r = &f->s[f->c[0].state].raster;
    fzgx_log("gx_selftest: viewport %.1f %.1f %.1f %.1f depth %.3f-%.3f, scissor %d %d %d %d, cull %u",
             (double)r->vp_x, (double)r->vp_y, (double)r->vp_w, (double)r->vp_h, (double)r->vp_near, (double)r->vp_far,
             (int)r->sc_x, (int)r->sc_y, (int)r->sc_w, (int)r->sc_h, (unsigned)r->cull);
}

static unsigned g_recorded;

/* The uniform words the dump frame must show: the dump quad's state (the frame's last draw). */
static void log_expected(const fzgx_frame *f)
{
    if (f->nc < 2) return;
    const fzgx_fr_state *s = &f->s[f->c[f->nc - 2].state];
    char line[200];
    const int tw = FZGX_TEV_CFG_WORDS;
    for (int base = 0; base < tw + FZGX_XF_WORDS; base += 8) {
        int n = 0, any = 0;
        n += snprintf(line + n, sizeof line - (size_t)n, "gx_selftest: expect %4d:", base);
        for (int i = base; i < base + 8 && i < tw + FZGX_XF_WORDS; i++) {
            uint32_t w = i < tw ? s->tev.cfg[i] : f->xf[s->xf].w[i - tw];
            if (i == tw + 827) {
                const float p = fzgx_dk_point_pixels(&s->raster);
                memcpy(&w, &p, sizeof w);
            }
            any |= w != 0;
            n += snprintf(line + n, sizeof line - (size_t)n, " %08x", (unsigned)w);
        }
        if (any) fzgx_log("%s", line);
    }
}

static fzgx_frame *frame_done(void *user, fzgx_frame *f)
{
    (void)user;
    if (g_recorded == 0) log_reference(f);
    if (g_recorded == 65) log_expected(f);
    g_recorded++;
    fzgx_fq_submit(&g_q, f);
    return fzgx_fq_acquire(&g_q);
}

static void bp(unsigned reg, uint32_t v)
{
    fzgx_platform_gx_write_u8(0x61);
    fzgx_platform_gx_write_u32((uint32_t)reg << 24 | (v & 0xFFFFFF));
}

static void cp(unsigned reg, uint32_t v)
{
    fzgx_platform_gx_write_u8(0x08);
    fzgx_platform_gx_write_u8((uint8_t)reg);
    fzgx_platform_gx_write_u32(v);
}

static void xf_words(unsigned addr, unsigned n, const uint32_t *v)
{
    fzgx_platform_gx_write_u8(0x10);
    fzgx_platform_gx_write_u32((uint32_t)(n - 1) << 16 | addr);
    for (unsigned i = 0; i < n; i++) fzgx_platform_gx_write_u32(v[i]);
}

static void xf_floats(unsigned addr, unsigned n, const float *v)
{
    fzgx_platform_gx_write_u8(0x10);
    fzgx_platform_gx_write_u32((uint32_t)(n - 1) << 16 | addr);
    for (unsigned i = 0; i < n; i++) fzgx_platform_gx_write_f32(v[i]);
}

static void vtx(float x, float y, uint32_t rgba, float s, float t)
{
    fzgx_platform_gx_write_f32(x);
    fzgx_platform_gx_write_f32(y);
    fzgx_platform_gx_write_f32(0.0f);
    fzgx_platform_gx_write_u32(rgba);
    fzgx_platform_gx_write_f32(s);
    fzgx_platform_gx_write_f32(t);
}

/* A vertex of the NBT format (VAT 1): position, normal (0, 0, 1), binormal Y, tangent X. */
static void vtx_nbt(float x, float y, float s, float t)
{
    static const float nbt[9] = {0, 0, 1, 0, 1, 0, 1, 0, 0};
    fzgx_platform_gx_write_f32(x);
    fzgx_platform_gx_write_f32(y);
    fzgx_platform_gx_write_f32(0.0f);
    for (int i = 0; i < 9; i++) fzgx_platform_gx_write_f32(nbt[i]);
    fzgx_platform_gx_write_u32(0xFFFFFFFFu);
    fzgx_platform_gx_write_f32(s);
    fzgx_platform_gx_write_f32(t);
}

static void begin(unsigned prim, unsigned n)
{
    fzgx_platform_gx_write_u8((uint8_t)prim);
    fzgx_platform_gx_write_u16((uint16_t)n);
}

/* TEV stage 0: colour = a..d selections, alpha likewise; clamp on, result to PREV; texture map
 * `map` at texture coordinate 0 when tex_enable. */
static void tev_map(unsigned ca, unsigned cb, unsigned cc, unsigned cd, unsigned aa, unsigned ab, unsigned ac,
                    unsigned ad, unsigned tex_enable, unsigned map)
{
    bp(0xC0, cd | cc << 4 | cb << 8 | ca << 12 | 1u << 19);
    bp(0xC1, ad << 4 | ac << 7 | ab << 10 | aa << 13 | 1u << 19);
    bp(0x28, map | 0u << 3 | tex_enable << 6 | 0u << 7);
}

static void tev(unsigned ca, unsigned cb, unsigned cc, unsigned cd, unsigned aa, unsigned ab, unsigned ac, unsigned ad,
                unsigned tex_enable)
{
    tev_map(ca, cb, cc, cd, aa, ab, ac, ad, tex_enable, 0);
}

static void projection(int perspective)
{
    /* orthographic 640x480 (y down, z at -0.5), or a perspective one with p0 = p2 = 1 */
    const float ortho[6] = {2.0f / 640.0f, -1.0f, -2.0f / 480.0f, 1.0f, 0.0f, -0.5f};
    const float persp[6] = {1.0f, 0.0f, 1.0f, 0.0f, 0.0f, -1.0f};
    xf_floats(0x1020, 6, perspective ? persp : ortho);
    const uint32_t type = perspective ? 0 : 1;
    xf_words(0x1026, 1, &type);
}

static void setup(void)
{
    /* vertex format: position f32 XYZ, colour 0 RGBA8, texture coordinate 0 f32 ST, all direct */
    cp(0x50, 1u << 9 | 1u << 13);
    cp(0x60, 1u);
    cp(0x70, 1u | 4u << 1 | 1u << 13 | 5u << 14 | 1u << 21 | 4u << 22);
    cp(0x30, 30u << 6); /* position matrix row 0, texgen 0 matrix rows 30-31 */
    /* VAT 1: the same with an NBT normal, f32 */
    cp(0x71, 1u | 4u << 1 | 1u << 9 | 4u << 10 | 1u << 13 | 5u << 14 | 1u << 21 | 4u << 22);

    /* XF: identity position matrix, texture matrix, orthographic 640x480 (y down), viewport */
    static const float pos[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    xf_floats(0x000, 12, pos);
    static const float texm[8] = {1, 0, 0, 0, 0, 1, 0, 0};
    xf_floats(30 * 4, 8, texm);
    static const float nrm[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    xf_floats(0x400, 9, nrm); /* identity normal matrix 0 */
    static const float lpos[3] = {250000.0f, 130.0f, 968000.0f};
    xf_floats(0x600 + 10, 3, lpos); /* light 0, far along (0.25, 0, 0.968) from the quad */
    projection(0);
    const float vp[6] = {320.0f, -240.0f, 16777215.0f, 342.0f + 320.0f, 342.0f + 240.0f, 16777215.0f};
    xf_floats(0x101A, 6, vp);
    const uint32_t one = 1, chan_vertex = 1, texgen0 = 5u << 7;
    xf_words(0x1009, 1, &one);         /* one colour channel */
    xf_words(0x100E, 1, &chan_vertex); /* colour 0: material from the vertex, no lighting */
    xf_words(0x1010, 1, &chan_vertex); /* alpha 0 likewise */
    xf_words(0x103F, 1, &one);         /* one texgen */
    xf_words(0x1040, 1, &texgen0);     /* texgen 0: ST from texture coordinate 0 */

    /* BP: one TEV stage, one colour channel, one texgen, cull back faces; scissor = EFB;
     * alpha test always passes; z off; blending set per draw */
    bp(0x00, 1u | 1u << 4 | 1u << 14);
    bp(0x20, 342u | 342u << 12);
    bp(0x21, (342u + 479u) | (342u + 639u) << 12);
    bp(0x59, 171u | 171u << 10);
    bp(0xF3, 7u << 16 | 7u << 19);
    bp(0x40, 0);
    bp(0xF6, 0 | 1u << 2);
    bp(0xF7, 2 | 3u << 2);

    /* texture map 0: the checkerboard, RGB565 32x32, repeat, nearest */
    bp(0x80, 1u | 1u << 2);
    bp(0x88, 31u | 31u << 10 | 4u << 20);
    bp(0x94, TEX_ADDR >> 5);

    /* texture map 1: the EFB copy of the top-left triangle, 120x90 RGBA8, clamp, linear */
    bp(0x81, 1u << 4 | 4u << 5);
    bp(0x89, 119u | 89u << 10 | 6u << 20);
    bp(0x95, COPY_ADDR >> 5);

    /* texture map 4: the I8 copy of the top-left triangle, 120x90, S repeat, T clamp, nearest */
    bp(0xA0, 1u);
    bp(0xA8, 119u | 89u << 10 | 1u << 20);
    bp(0xB4, COPY_I8_ADDR >> 5);

    /* texture map 5: the Z8 depth copy, 125x20 read as I8, clamp, nearest */
    bp(0xA1, 0);
    bp(0xA9, 124u | 19u << 10 | 1u << 20);
    bp(0xB5, COPY_Z8_ADDR >> 5);

    /* texture map 2: the indirect stripes, I8 8x8, repeat, nearest */
    bp(0x82, 1u | 1u << 2);
    bp(0x8A, 7u | 7u << 10 | 1u << 20);
    bp(0x96, IND_ADDR >> 5);

    /* texture map 3: the z texture's stripes, I8 8x8, repeat, nearest */
    bp(0x83, 1u | 1u << 2);
    bp(0x8B, 7u | 7u << 10 | 1u << 20);
    bp(0x97, ZTEX_ADDR >> 5);

    /* texture map 6: the mip chain, I8 32x32, clamp, trilinear (linear, linear between levels), max LOD 4 */
    bp(0xA2, 6u << 5);
    bp(0xA6, 4u * 16u << 8);
    bp(0xAA, 31u | 31u << 10 | 1u << 20);
    bp(0xB6, MIP_ADDR >> 5);

    /* texture map 7: CMPR, clamp, nearest; scene() binds the 16x16 and the 8x8 one in turn */
    bp(0xA3, 0);

    /* indirect matrix 0: S offset = 0.5 x 2^1 x S (exponent 1, stored 18: 2, 0, 1 in the three
     * registers); indirect stage 0 reads map 2 at texture coordinate 0, unscaled */
    bp(0x06, 512u | 2u << 22);
    bp(0x07, 0);
    bp(0x08, 1u << 22);
    bp(0x27, 2u);
    bp(0x25, 0);

    /* konstant colour 1: orange */
    bp(0xE2, 1u << 23 | 255u | 255u << 12);
    bp(0xE3, 1u << 23 | 0u | 128u << 12);
    bp(0xF6, 0 | 1u << 2 | 0x0Du << 4); /* stage 0: KCOLOR1 RGB; swap table 0 kept */
}

enum { CPREV, APREV, C0, A0, C1, A1, C2, A2, TEXC, TEXA, RASC, RASA, ONE, HALF, KONST, ZERO };
enum { AA_PREV, AA0, AA1, AA2, ATEX, ARAS, AKONST, AZERO };

/* dump: a full-EFB white quad drawn last, the canvas of FZGX_DK_DEBUG_UBO's uniform dump */
static void scene(int dump)
{
    const uint32_t opaque = 1u << 3 | 1u << 4; /* colour and alpha update, no blending */
    bp(0x41, opaque);

    tev(ZERO, ZERO, ZERO, RASC, AZERO, AZERO, AZERO, ARAS, 0);
    begin(0x90, 3);
    vtx(60, 40, 0xFF0000FFu, 0, 0);
    vtx(300, 40, 0x00FF00FFu, 0, 0);
    vtx(180, 220, 0x0000FFFFu, 0, 0);

    /* texture copies of the triangle's box (240x180 at 60,40), halved, no clear: RGBA8 (format 6),
     * then I8 (format 1 with the intensity conversion), as GXSetTexCopyDst encodes them */
    bp(0x49, 60u | 40u << 10);
    bp(0x4A, 239u | 179u << 10);
    bp(0x4B, COPY_ADDR >> 5);
    bp(0x52, 1u << 9 | 6u << 4 | 2u << 15);
    bp(0x4B, COPY_I8_ADDR >> 5);
    bp(0x52, 1u << 9 | 1u << 4 | 3u << 15);

    tev(ZERO, TEXC, RASC, ZERO, AZERO, AZERO, AZERO, ATEX, 1);
    begin(0x80, 4);
    vtx(360, 40, 0xFFFFFFFFu, 0, 0);
    vtx(600, 40, 0xFFFFFFFFu, 2, 0);
    vtx(600, 220, 0xFFFFFFFFu, 2, 2);
    vtx(360, 220, 0xFFFFFFFFu, 0, 2);

    /* the checkerboard through indirect stage 0 (matrix 0, 8-bit format, no bias): rows of the
     * I8 texture at 8 shift it by 8 texels */
    bp(0x00, 1u | 1u << 4 | 1u << 14 | 1u << 16);
    bp(0x10, 1u << 9);
    begin(0x80, 4);
    vtx(200, 275, 0xFFFFFFFFu, 0, 0);
    vtx(330, 275, 0xFFFFFFFFu, 2, 0);
    vtx(330, 325, 0xFFFFFFFFu, 2, 0.5f);
    vtx(200, 325, 0xFFFFFFFFu, 0, 0.5f);
    bp(0x10, 0);
    bp(0x00, 1u | 1u << 4 | 1u << 14);

    /* z texturing: red written to the depth buffer (always, update), then green at the same
     * depth (less or equal, no update) whose depth gets the texel - 128 added */
    bp(0x40, 1u | 7u << 1 | 1u << 4);
    tev(ZERO, ZERO, ZERO, RASC, AZERO, AZERO, AZERO, ARAS, 0);
    begin(0x80, 4);
    vtx(370, 6, 0xFF0000FFu, 0, 0);
    vtx(600, 6, 0xFF0000FFu, 0, 0);
    vtx(600, 34, 0xFF0000FFu, 0, 0);
    vtx(370, 34, 0xFF0000FFu, 0, 0);
    bp(0x40, 1u | 3u << 1);
    bp(0xF4, 0xFFFF80u);
    bp(0xF5, 0u | 1u << 2);
    tev_map(ZERO, ZERO, ZERO, RASC, AZERO, AZERO, AZERO, ARAS, 1, 3);
    begin(0x80, 4);
    vtx(370, 6, 0x00FF00FFu, 0, 0);
    vtx(600, 6, 0x00FF00FFu, 1, 0);
    vtx(600, 34, 0x00FF00FFu, 1, 1);
    vtx(370, 34, 0x00FF00FFu, 0, 1);
    bp(0xF5, 0);
    bp(0xF4, 0);
    bp(0x40, 0);

    /* bump: texgen 1 = texgen 0 plus the light direction on the tangent (S) and binormal (T);
     * stage 0 samples the checkerboard at coordinate 1 */
    {
        const uint32_t two = 2, bump = 1u << 4 | 5u << 7 | 0u << 12 | 0u << 15, one = 1;
        cp(0x50, 1u << 9 | 1u << 11 | 1u << 13);
        xf_words(0x103F, 1, &two);
        xf_words(0x1041, 1, &bump);
        bp(0x00, 2u | 1u << 4 | 1u << 14);
        tev_map(ZERO, TEXC, RASC, ZERO, AZERO, AZERO, AZERO, ATEX, 1, 0);
        bp(0x28, 0u | 1u << 3 | 1u << 6);
        begin(0x80 | 1, 4);
        vtx_nbt(10, 60, 0, 0);
        vtx_nbt(50, 60, 0.5f, 0);
        vtx_nbt(50, 200, 0.5f, 1.75f);
        vtx_nbt(10, 200, 0, 1.75f);
        bp(0x00, 1u | 1u << 4 | 1u << 14);
        xf_words(0x103F, 1, &one);
        cp(0x50, 1u << 9 | 1u << 13);
    }

    /* the I8 copy, drawn back small */
    tev_map(ZERO, TEXC, RASC, ZERO, AZERO, AZERO, AZERO, ARAS, 1, 4);
    begin(0x80, 4);
    vtx(260, 4, 0xFFFFFFFFu, 0, 0);
    vtx(300, 4, 0xFFFFFFFFu, 2, 0);
    vtx(300, 34, 0xFFFFFFFFu, 2, 1);
    vtx(260, 34, 0xFFFFFFFFu, 0, 1);

    /* the copied triangle, drawn back small */
    tev_map(ZERO, TEXC, RASC, ZERO, AZERO, AZERO, AZERO, ARAS, 1, 1);
    begin(0x80, 4);
    vtx(310, 4, 0xFFFFFFFFu, 0, 0);
    vtx(350, 4, 0xFFFFFFFFu, 1, 0);
    vtx(350, 34, 0xFFFFFFFFu, 1, 1);
    vtx(310, 34, 0xFFFFFFFFu, 0, 1);

    /* fog: orthographic, linear, a = 1, c = 0, red; the quad's depth is half the range */
    bp(0xEE, 0x3F800000u >> 12);
    bp(0xF1, 1u << 20 | 2u << 21);
    bp(0xF2, 0xFF0000u);
    tev(ZERO, ZERO, ZERO, RASC, AZERO, AZERO, AZERO, ARAS, 0);
    begin(0x80, 4);
    vtx(190, 330, 0xFFFFFFFFu, 0, 0);
    vtx(330, 330, 0xFFFFFFFFu, 0, 0);
    vtx(330, 440, 0xFFFFFFFFu, 0, 0);
    vtx(190, 440, 0xFFFFFFFFu, 0, 0);
    bp(0xF1, 0);

    tev(ZERO, ZERO, ZERO, RASC, AZERO, AZERO, AZERO, ARAS, 0);
    begin(0x90, 6);
    vtx(40, 280, 0xFFFFFFFFu, 0, 0); /* clockwise on screen: front */
    vtx(160, 280, 0xFFFFFFFFu, 0, 0);
    vtx(100, 440, 0xFFFFFFFFu, 0, 0);
    vtx(180, 280, 0xFF00FFFFu, 0, 0); /* counter-clockwise: back, culled */
    vtx(240, 440, 0xFF00FFFFu, 0, 0);
    vtx(300, 280, 0xFF00FFFFu, 0, 0);

    tev(ZERO, ZERO, ZERO, KONST, AZERO, AZERO, AZERO, ARAS, 0);
    begin(0x80, 4);
    vtx(360, 280, 0xFFFFFFFFu, 0, 0);
    vtx(600, 280, 0xFFFFFFFFu, 0, 0);
    vtx(600, 440, 0xFFFFFFFFu, 0, 0);
    vtx(360, 440, 0xFFFFFFFFu, 0, 0);

    bp(0x41, 1u | opaque | 5u << 5 | 4u << 8); /* src alpha, inverse src alpha */
    tev(ZERO, ZERO, ZERO, RASC, AZERO, AZERO, AZERO, ARAS, 0);
    begin(0x80, 4);
    vtx(480, 300, 0xFFFFFF80u, 0, 0);
    vtx(620, 300, 0xFFFFFF80u, 0, 0);
    vtx(620, 420, 0xFFFFFF80u, 0, 0);
    vtx(480, 420, 0xFFFFFF80u, 0, 0);
    bp(0x41, opaque);

    /* a line strip 3 pixels wide (18 sixths), then points of 6 pixels */
    bp(0x22, 18u | 36u << 8);
    begin(0xB0, 5);
    vtx(20, 260, 0xFFFF00FFu, 0, 0);
    vtx(170, 240, 0xFFFF00FFu, 0, 0);
    vtx(320, 260, 0xFFFF00FFu, 0, 0);
    vtx(470, 240, 0xFFFF00FFu, 0, 0);
    vtx(620, 260, 0xFFFF00FFu, 0, 0);
    begin(0xB8, 5);
    for (int i = 0; i < 5; i++) vtx(40.0f + 80.0f * (float)i, 465, 0x00FFFFFFu, 0, 0);

    /* a square of side 0.2 at z = -2 under the perspective projection: +-0.05 in NDC, i.e.
     * 32x24 EFB pixels at the centre */
    projection(1);
    begin(0x80, 4);
    fzgx_platform_gx_write_f32(-0.1f); fzgx_platform_gx_write_f32(0.1f); fzgx_platform_gx_write_f32(-2.0f);
    fzgx_platform_gx_write_u32(0x00C000FFu); fzgx_platform_gx_write_f32(0); fzgx_platform_gx_write_f32(0);
    fzgx_platform_gx_write_f32(0.1f); fzgx_platform_gx_write_f32(0.1f); fzgx_platform_gx_write_f32(-2.0f);
    fzgx_platform_gx_write_u32(0x00C000FFu); fzgx_platform_gx_write_f32(0); fzgx_platform_gx_write_f32(0);
    fzgx_platform_gx_write_f32(0.1f); fzgx_platform_gx_write_f32(-0.1f); fzgx_platform_gx_write_f32(-2.0f);
    fzgx_platform_gx_write_u32(0x00C000FFu); fzgx_platform_gx_write_f32(0); fzgx_platform_gx_write_f32(0);
    fzgx_platform_gx_write_f32(-0.1f); fzgx_platform_gx_write_f32(-0.1f); fzgx_platform_gx_write_f32(-2.0f);
    fzgx_platform_gx_write_u32(0x00C000FFu); fzgx_platform_gx_write_f32(0); fzgx_platform_gx_write_f32(0);
    projection(0);

    /* Z8 depth copy (format 0x11: code 1, no intensity conversion) of 250x40 at 360,0, halved:
     * the SDK switches the PE pixel format to Z24 for it, then back */
    bp(0x43, 3);
    bp(0x49, 360u | 0u << 10);
    bp(0x4A, 249u | 39u << 10);
    bp(0x4B, COPY_Z8_ADDR >> 5);
    bp(0x52, 1u << 9 | 1u << 4 | 2u << 15);
    bp(0x43, 0);
    tev_map(ZERO, TEXC, RASC, ZERO, AZERO, AZERO, AZERO, ARAS, 1, 5);
    begin(0x80, 4);
    vtx(400, 446, 0xFFFFFFFFu, 0, 0);
    vtx(600, 446, 0xFFFFFFFFu, 1, 0);
    vtx(600, 478, 0xFFFFFFFFu, 1, 1);
    vtx(400, 478, 0xFFFFFFFFu, 0, 1);

    /* the mip chain at 16, 8, 4, 2 and 1 pixels wide, then the CMPR texture at 32 */
    static const struct { float y, size; } MIPS[] = {{290, 16}, {312, 8}, {326, 4}, {336, 2}, {344, 1}};
    tev_map(ZERO, TEXC, RASC, ZERO, AZERO, AZERO, AZERO, ARAS, 1, 6);
    for (size_t i = 0; i < sizeof MIPS / sizeof MIPS[0]; i++) {
        begin(0x80, 4);
        vtx(8, MIPS[i].y, 0xFFFFFFFFu, 0, 0);
        vtx(8 + MIPS[i].size, MIPS[i].y, 0xFFFFFFFFu, 1, 0);
        vtx(8 + MIPS[i].size, MIPS[i].y + MIPS[i].size, 0xFFFFFFFFu, 1, 1);
        vtx(8, MIPS[i].y + MIPS[i].size, 0xFFFFFFFFu, 0, 1);
    }
    tev_map(ZERO, TEXC, RASC, ZERO, AZERO, AZERO, AZERO, ARAS, 1, 7);
    bp(0xAB, 15u | 15u << 10 | 0xEu << 20);
    bp(0xB7, CMPR_ADDR >> 5);
    begin(0x80, 4);
    vtx(6, 352, 0xFFFFFFFFu, 0, 0);
    vtx(38, 352, 0xFFFFFFFFu, 1, 0);
    vtx(38, 384, 0xFFFFFFFFu, 1, 1);
    vtx(6, 384, 0xFFFFFFFFu, 0, 1);
    bp(0xAB, 7u | 7u << 10 | 0xEu << 20);
    bp(0xB7, CMPR_T_ADDR >> 5);
    begin(0x80, 4);
    vtx(6, 392, 0xFFFFFFFFu, 0, 0);
    vtx(38, 392, 0xFFFFFFFFu, 1, 0);
    vtx(38, 424, 0xFFFFFFFFu, 1, 1);
    vtx(6, 424, 0xFFFFFFFFu, 0, 1);

    if (dump) {
        bp(0x41, opaque);
        tev(ZERO, ZERO, ZERO, RASC, AZERO, AZERO, AZERO, ARAS, 0);
        begin(0x80, 4);
        vtx(0, 0, 0xFFFFFFFFu, 0, 0);
        vtx(640, 0, 0xFFFFFFFFu, 0, 0);
        vtx(640, 480, 0xFFFFFFFFu, 0, 0);
        vtx(0, 480, 0xFFFFFFFFu, 0, 0);
    }

    /* display copy of 640x480, clearing to dark blue for the next frame */
    bp(0x49, 0);
    bp(0x4A, 639u | 479u << 10);
    bp(0x4B, 0);
    bp(0x4F, 0x10u | 0xFFu << 8);
    bp(0x50, 0x60u | 0x20u << 8);
    bp(0x51, 0xFFFFFF);
    bp(0x52, 1u << 14 | 1u << 11);
}

static void make_checker(void)
{
    /* I8 tiles of 8x4 texels, 32 bytes each: rows alternately 0 and 8 */
    for (unsigned y = 0; y < 8; y++)
        for (unsigned x = 0; x < 8; x++) {
            g_ind[(y / 4) * 32 + (y % 4) * 8 + x] = (y & 1) ? 8 : 0;
            g_ztex[(y / 4) * 32 + (y % 4) * 8 + x] = (x / 2) & 1 ? 255 : 0;
        }

    for (unsigned y = 0; y < 32; y++) {
        for (unsigned x = 0; x < 32; x++) {
            uint16_t c = ((x / 8) ^ (y / 8)) & 1 ? 0xFFE0 : 0xF800; /* yellow : red */
            /* RGB565 tiles of 4x4 texels, 32 bytes each, big-endian */
            unsigned tile = (y / 4) * 8 + x / 4;
            unsigned off = tile * 32 + ((y % 4) * 4 + x % 4) * 2;
            g_checker[off] = (uint8_t)(c >> 8);
            g_checker[off + 1] = (uint8_t)c;
        }
    }
}

/* One 4x4 CMPR block: colours c0 and c1 (big-endian), then four index rows (texel 0 in the top two bits). */
static void cmpr_block(uint8_t *b, uint16_t c0, uint16_t c1, uint8_t row)
{
    b[0] = (uint8_t)(c0 >> 8); b[1] = (uint8_t)c0; b[2] = (uint8_t)(c1 >> 8); b[3] = (uint8_t)c1;
    memset(b + 4, row, 4);
}

static void make_textures(void)
{
    static const uint8_t level_grey[5] = {20, 70, 120, 170, 220};
    static const size_t level_bytes[5] = {1024, 256, 64, 32, 32};
    size_t o = 0;
    for (unsigned l = 0; l < 5; l++) {
        memset(g_mip + o, level_grey[l], level_bytes[l]);
        o += level_bytes[l];
    }
    /* tile 0 (top left): solid red, green, blue, white; tile 1: red to blue, tile 2: red to green gradients (index 0, 1, 2, 3);
     * tile 3: solid yellow. The 8x8 texture: the same gradient with c0 <= c1, so index 3 is transparent */
    static const uint16_t solid[4] = {0xF800, 0x07E0, 0x001F, 0xFFFF};
    for (unsigned b = 0; b < 4; b++) {
        cmpr_block(g_cmpr + 8 * b, solid[b], 0x0001, 0x00);
        cmpr_block(g_cmpr + 32 + 8 * b, 0xF800, 0x001F, 0x1B);
        cmpr_block(g_cmpr + 64 + 8 * b, 0xF800, 0x07E0, 0x1B);
        cmpr_block(g_cmpr_t + 8 * b, 0x001F, 0xF800, 0x1B);
        cmpr_block(g_cmpr + 96 + 8 * b, 0xFFE0, 0x0001, 0x00);
    }
}

/* Frames captured, and the diagnostic shaders used for each (see fzgx_dk_debug). */
static const struct {
    unsigned frame, debug, wide;
    const char *suffix;
} CAPTURES[] = {
    {5, 0, 0, ""},
    {20, FZGX_DK_DEBUG_TEX, 0, "_dbgtex"},
    {27, FZGX_DK_DEBUG_FRAGMENT, 0, "_dbgfs"},
    {35, FZGX_DK_DEBUG_VERTEX, 0, "_dbgvs"},
    {50, FZGX_DK_DEBUG_VERTEX | FZGX_DK_DEBUG_FRAGMENT, 0, "_dbgboth"},
    {65, FZGX_DK_DEBUG_UBO, 0, "_ubo"},
    {80, 0, FZGX_DK_ASPECT_16_9, "_wide"},
    {85, 0, FZGX_DK_ASPECT_4_3_STRETCH, "_stretch"},
};
#define DUMP_FROM 63 /* frames recorded with the dump quad (two in flight before the capture) */
#define DUMP_UNTIL 75

int fzgx_gx_selftest(const char *capture_path)
{
    make_checker();
    make_textures();
    fzgx_fq_init(&g_q, g_frames, 2);
    fzgx_dk_config cfg = {&g_q, resolve, NULL, fzgx_log, 0, 2};
    if (fzgx_dk_start(&cfg) != 0) {
        fzgx_log("gx_selftest: renderer did not start");
        fzgx_fq_destroy(&g_q);
        return -1;
    }
    fzgx_gp gp;
    fzgx_gp_init(&gp);
    fzgx_recorder rec;
    fzgx_recorder_init(&rec, &gp, fzgx_fq_acquire(&g_q), frame_done, NULL);
    setup();
    int rc = 0;
    for (unsigned n = 0; n < FRAMES && fzgx_applet_running(); n++) {
        for (size_t c = 0; c < sizeof CAPTURES / sizeof CAPTURES[0]; c++) {
            if (n == CAPTURES[c].frame) {
                char path[256];
                size_t base = strlen(capture_path) > 4 ? strlen(capture_path) - 4 : strlen(capture_path);
                snprintf(path, sizeof path, "%.*s%s.ppm", (int)base, capture_path, CAPTURES[c].suffix);
                fzgx_dk_debug(CAPTURES[c].debug);
                fzgx_dk_set_wide((int)CAPTURES[c].wide);
                fzgx_dk_capture_next(path);
            }
        }
        scene(n >= DUMP_FROM && n < DUMP_UNTIL);
        size_t len;
        const uint8_t *d = fzgx_gx_fifo_data(&len);
        size_t used = fzgx_gp_run(&gp, d, len);
        fzgx_gx_fifo_consume(used);
        if (gp.error || used != len) {
            fzgx_log("gx_selftest: decoder error %d (%zu of %zu bytes)", gp.error, used, len);
            rc = -1;
            break;
        }
        if (!rec.frame) break;
    }
    fzgx_dk_stop();
    fzgx_log("gx_selftest: %u frames presented", fzgx_dk_frames());
    fzgx_gp_free(&gp);
    fzgx_fq_destroy(&g_q);
    fzgx_frame_free(&g_frames[0]);
    fzgx_frame_free(&g_frames[1]);
    return rc;
}
