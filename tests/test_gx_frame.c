/* Frame recorder and frame queue: command streams written through the FIFO sink, decoded by
 * gx_gp.c, recorded by gx_frame.c. Built twice: with ASan/UBSan and with ThreadSanitizer. */
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "gx_fifo.h"
#include "gx_frame.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); g_fail = 1; } } while (0)
#define NEAR(a, b) CHECK(fabsf((a) - (b)) < 1e-3f)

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

static void xf(unsigned addr, unsigned n, const float *v)
{
    fzgx_platform_gx_write_u8(0x10);
    fzgx_platform_gx_write_u32((uint32_t)(n - 1) << 16 | addr);
    for (unsigned i = 0; i < n; i++) fzgx_platform_gx_write_f32(v[i]);
}

static void run(fzgx_gp *gp)
{
    size_t len;
    const uint8_t *d = fzgx_gx_fifo_data(&len);
    size_t used = fzgx_gp_run(gp, d, len);
    CHECK(used == len && !gp->error);
    fzgx_gx_fifo_consume(used);
}

/* Position (3 x f32) and colour 0 (RGBA8), both direct, in VAT 0. */
static void vertex_format(void)
{
    cp(0x50, 1u << 9 | 1u << 13);
    cp(0x60, 0);
    cp(0x70, 1u | 4u << 1 | 1u << 13 | 5u << 14);
}

static void vertex(float x, float y, uint8_t r)
{
    fzgx_platform_gx_write_f32(x);
    fzgx_platform_gx_write_f32(y);
    fzgx_platform_gx_write_f32(0);
    fzgx_platform_gx_write_u32((uint32_t)r << 24 | 0xFF);
}

static void prim(unsigned op, unsigned count, uint8_t first_r)
{
    fzgx_platform_gx_write_u8((uint8_t)op);
    fzgx_platform_gx_write_u16((uint16_t)count);
    for (unsigned i = 0; i < count; i++) vertex((float)i, 0, (uint8_t)(first_r + i));
}

/* Vertex i of the frame's index list: what the triangle, line and point lists held when each entry was a vertex. */
#define DV(f, i) ((f)->v[(f)->idx[(i)]])

static int g_done_calls;
static fzgx_frame g_frames[2];

static fzgx_frame *frame_done(void *user, fzgx_frame *f)
{
    (void)user;
    g_done_calls++;
    return f == &g_frames[0] ? &g_frames[1] : &g_frames[0];
}

static void test_raster(fzgx_gp *gp)
{
    bp(0x00, 1u << 14);                                   /* cull back */
    bp(0x40, 1u | 3u << 1 | 1u << 4);                     /* z: test, LEQUAL, write */
    bp(0x41, 1u | 1u << 3 | 1u << 4 | 5u << 5 | 4u << 8); /* blend src alpha / inv src alpha */
    float vp[6] = {300, -200, 0.75f * 16777215.0f, 342 + 310, 342 + 220, 16777215.0f};
    xf(0x101A, 6, vp);
    bp(0x20, (6 + 342) | (5 + 342) << 12);
    bp(0x21, (6 + 342 + 49) | (5 + 342 + 99) << 12);
    bp(0x59, 171 | 171u << 10);
    run(gp);
    fzgx_fr_raster r;
    fzgx_fr_raster_from(gp, &r);
    CHECK(r.cull == 1 && r.z_test == 1 && r.z_func == 3 && r.z_write == 1);
    CHECK(r.blend == 1 && r.color_write == 1 && r.alpha_write == 1 && r.src_factor == 4 && r.dst_factor == 5);
    CHECK(r.subtract == 0 && r.logic == 0);
    NEAR(r.vp_x, 10);
    NEAR(r.vp_y, 20);
    NEAR(r.vp_w, 600);
    NEAR(r.vp_h, 400);
    NEAR(r.vp_near, 0.25f);
    NEAR(r.vp_far, 1.0f);
    CHECK(r.sc_x == 5 && r.sc_y == 6 && r.sc_w == 100 && r.sc_h == 50);

    bp(0x59, (4 + 342) / 2 | (uint32_t)((2 + 342) / 2) << 10); /* scissor box offset (4, 2) */
    run(gp);
    fzgx_fr_raster_from(gp, &r);
    CHECK(r.sc_x == 1 && r.sc_y == 4 && r.sc_w == 100 && r.sc_h == 50);
    NEAR(r.vp_x, 6); /* the offset moves the drawing too */
    NEAR(r.vp_y, 18);
    NEAR(r.vp_w, 600);
    NEAR(r.vp_h, 400);

    bp(0x20, 0);
    bp(0x21, 0x7FF | 0x7FFu << 12);
    bp(0x59, 171 | 171u << 10);
    run(gp);
    fzgx_fr_raster_from(gp, &r);
    CHECK(r.sc_x == 0 && r.sc_y == 0 && r.sc_w == FZGX_EFB_W && r.sc_h == FZGX_EFB_H);
}

/* One player per screen: of the four quarters, this console's fills the screen and the others draw nothing. */
static void test_one_view(void)
{
    const fzgx_fr_raster quarter = { .vp_x = 320, .vp_y = 0, .vp_w = 320, .vp_h = 240, .sc_x = 320, .sc_y = 0, .sc_w = 320, .sc_h = 240 };
    fzgx_fr_raster r = quarter;
    fzgx_fr_one_view(&r, 1, 480);
    CHECK(r.vp_x == 0 && r.vp_y == 0 && r.vp_w == 640 && r.vp_h == 480);
    CHECK(r.sc_x == 0 && r.sc_y == 0 && r.sc_w == 640 && r.sc_h == 480);
    /* another player's: it writes nothing, with a viewport and a scissor the GPU had anyway */
    r = quarter;
    r.color_write = r.alpha_write = r.z_write = 1;
    fzgx_fr_one_view(&r, 0, 480);
    CHECK(!r.color_write && !r.alpha_write && !r.z_write && r.cull == 3);
    CHECK(r.sc_x == 320 && r.sc_w == 320 && r.sc_h == 240 && r.vp_x == 320 && r.vp_w == 320);
    r = quarter;
    r.sc_x = 0, r.sc_y = 240, r.vp_x = 0, r.vp_y = 240;
    fzgx_fr_one_view(&r, 2, 480);
    CHECK(r.vp_x == 0 && r.vp_y == 0 && r.vp_w == 640 && r.vp_h == 480);
    /* a viewport that moves inside its quarter keeps its place in the whole screen */
    r = quarter;
    r.vp_x = 330, r.vp_y = 5;
    fzgx_fr_one_view(&r, 1, 480);
    CHECK(r.vp_x == 20 && r.vp_y == 10 && r.vp_w == 640);
    /* a stretched viewport never starts outside the screen: one that would (the whole screen's, or one that begins
     * left of its quarter) becomes the whole screen */
    r = quarter;
    r.vp_x = 0, r.vp_y = 0, r.vp_w = 640, r.vp_h = 480;
    fzgx_fr_one_view(&r, 1, 480);
    CHECK(r.vp_x == 0 && r.vp_y == 0 && r.vp_w == 640 && r.vp_h == 480 && r.sc_w == 640);
    r = quarter;
    r.vp_x = 318;
    fzgx_fr_one_view(&r, 1, 480);
    CHECK(r.vp_x == 0 && r.vp_y == 0 && r.vp_w == 640 && r.vp_h == 480);
    /* anything that is not a quarter is left alone: the whole screen, a texture's corner, the faces' pictures */
    const int32_t other[][4] = { { 0, 0, 640, 480 }, { 0, 0, 128, 128 }, { 512, 352, 128, 128 }, { 0, 0, 640, 240 }, { 0, 0, 320, 480 } };
    for (unsigned i = 0; i < sizeof other / sizeof other[0]; i++) {
        r = quarter;
        r.sc_x = other[i][0], r.sc_y = other[i][1], r.sc_w = other[i][2], r.sc_h = other[i][3];
        const fzgx_fr_raster was = r;
        fzgx_fr_one_view(&r, 1, 480);
        CHECK(memcmp(&r, &was, sizeof r) == 0);
    }
    r = quarter;
    fzgx_fr_one_view(&r, -1, 480);
    CHECK(memcmp(&r, &quarter, sizeof r) == 0);
}

static void test_draws(fzgx_gp *gp, fzgx_recorder *rec)
{
    fzgx_frame *f = rec->frame;
    vertex_format();
    prim(FZGX_GP_QUADS, 4, 10);
    prim(FZGX_GP_TRISTRIP, 5, 20);
    prim(FZGX_GP_TRIFAN, 4, 30);
    prim(FZGX_GP_TRIANGLES, 6, 40);
    prim(FZGX_GP_LINES, 2, 50);
    prim(FZGX_GP_POINTS, 1, 60);
    run(gp);
    CHECK(f->nc == 3 && f->ns == 1 && f->ni == 30);
    CHECK(f->nv == 22);                 /* each decoded vertex packed once: 4 + 5 + 4 + 6 + 2 + 1 */
    CHECK(f->c[0].type == FZGX_FR_DRAW && f->c[0].first == 0 && f->c[0].count == 27);
    CHECK(f->c[1].type == FZGX_FR_LINES && f->c[1].first == 27 && f->c[1].count == 2);
    CHECK(f->c[2].type == FZGX_FR_POINTS && f->c[2].first == 29 && f->c[2].count == 1);
    CHECK(f->ni >= 30 && DV(f, 27).clr[0][0] == 50 && DV(f, 28).clr[0][0] == 51 && DV(f, 29).clr[0][0] == 60);
    static const uint8_t want[27] = {10, 11, 12, 10, 12, 13,         /* quad */
                                     20, 21, 22, 22, 21, 23, 22, 23, 24, /* strip, odd swapped */
                                     30, 31, 32, 30, 32, 33,         /* fan */
                                     40, 41, 42, 43, 44, 45};        /* triangles */
    for (int i = 0; i < 27 && i < (int)f->ni; i++) CHECK(DV(f, i).clr[0][0] == want[i]);

    /* a line strip of 4 gives 3 lines; consecutive line draws merge; widths come from BP 0x22 */
    bp(0x22, 12 | 18u << 8);
    prim(FZGX_GP_LINESTRIP, 4, 110);
    prim(FZGX_GP_LINES, 2, 120);
    run(gp);
    CHECK(f->ns == 2 && f->nc == 4 && f->ni == 38);
    CHECK(f->c[3].type == FZGX_FR_LINES && f->c[3].state == 1 && f->c[3].first == 30 && f->c[3].count == 8);
    static const uint8_t strip[8] = {110, 111, 111, 112, 112, 113, 120, 121};
    for (int i = 0; i < 8 && 30 + i < (int)f->ni; i++) CHECK(DV(f, 30 + i).clr[0][0] == strip[i]);
    CHECK(f->s[1].raster.line_width == 12 && f->s[1].raster.point_size == 18);
    bp(0x22, 0);
    fzgx_frame_reset(f);

    /* a TEV change starts a new state and a new draw; going back adds a state again */
    prim(FZGX_GP_TRIANGLES, 27, 0);
    bp(0xC0, 0x8F);
    prim(FZGX_GP_TRIANGLES, 3, 70);
    bp(0xC0, 0);
    prim(FZGX_GP_TRIANGLES, 3, 80);
    prim(FZGX_GP_TRIANGLES, 3, 90);
    run(gp);
    CHECK(f->ns == 3 && f->nc == 3 && f->ni == 36 && f->nv == 36);
    CHECK(f->c[1].state == 1 && f->c[1].first == 27 && f->c[1].count == 3);
    CHECK(f->c[2].state == 2 && f->c[2].first == 30 && f->c[2].count == 6);
    CHECK(f->s[1].tev.cfg[1] == 0x8F && f->s[2].tev.cfg[1] == 0);

    /* a konstant colour write goes through the register tracking into the state */
    bp(0xE2, 1u << 23 | 0x40u | 0x50u << 12);
    prim(FZGX_GP_TRIANGLES, 3, 100);
    run(gp);
    CHECK(f->ns == 4 && f->s[3].tev.konst[1][0] == 0x40 && f->s[3].tev.konst[1][3] == 0x50);
}

/* The XF words of the states: one block for each run of alike states, a new one after an XF write that changes a word or
 * a point size that differs, none after a write of the same value. */
/* TEV word 94 names the texgens whose q the fragment shader divides by: a 3x4 (STQ) texgen or one that is not a plain geometry
 * texgen; a 2x4 geometry texgen writes q = 1. */
static void xf_word(unsigned addr, uint32_t w)
{
    float v;
    memcpy(&v, &w, sizeof v);
    xf(addr, 1, &v);
}

static void test_projective_flags(fzgx_gp *gp, fzgx_recorder *rec)
{
    fzgx_frame *f = rec->frame;
    fzgx_frame_reset(f);
    /* texgens 0 to 5: 2x4 geometry, STQ, bump (type 1), 2x4 from texture coordinate 0 (row 5), 2x4 colour (type 2), 2x4 from
     * the normal (row 1): only the second and the third can have a q other than 1 */
    const uint32_t regs[6] = { 0, 1u << 1, 1u << 4, 5u << 7, 2u << 4, 1u << 7 };
    for (unsigned i = 0; i < 6; i++) {
        float v;
        memcpy(&v, &regs[i], sizeof v);
        xf(0x1040 + i, 1, &v);
    }
    prim(FZGX_GP_TRIANGLES, 3, 1);
    run(gp);
    CHECK(f->ns >= 1 && f->s[f->ns - 1].tev.cfg[94] == 0x6u);
    fzgx_frame_reset(f);

    /* the dual-texture transform (XF register 0x12 bit 0) is on: a matrix texgen with no STQ takes q from its post matrix row 2
     * (XF 0x508 for matrix 0), which must give 1 from (s, t, 1, 1). Nothing loaded: every texgen but the colour one (4) can differ */
    xf_word(0x1012, 1);
    prim(FZGX_GP_TRIANGLES, 3, 1);
    run(gp);
    CHECK(f->ns >= 1 && f->s[f->ns - 1].tev.cfg[94] == 0xEFu);
    fzgx_frame_reset(f);

    const float row2[4] = { 0.0f, 0.0f, 1.0f, 0.0f };   /* the identity: q stays 1 */
    xf(0x508, 4, row2);
    prim(FZGX_GP_TRIANGLES, 3, 1);
    run(gp);
    CHECK(f->ns >= 1 && f->s[f->ns - 1].tev.cfg[94] == 0x6u);
    fzgx_frame_reset(f);

    xf_word(0x1050, 1u << 8);                           /* normalisation on texgen 0: q is 1 / length */
    prim(FZGX_GP_TRIANGLES, 3, 1);
    run(gp);
    CHECK(f->ns >= 1 && f->s[f->ns - 1].tev.cfg[94] == 0x7u);
    fzgx_frame_reset(f);

    xf_word(0x1050, 0);
    xf_word(0x1012, 0);
    const float zero[4] = { 0 };
    xf(0x508, 4, zero);
}

static void test_xf_blocks(fzgx_gp *gp, fzgx_recorder *rec)
{
    fzgx_frame *f = rec->frame;
    fzgx_frame_reset(f);
    prim(FZGX_GP_TRIANGLES, 3, 1);
    bp(0xC0, 0x8F);                    /* a TEV change: a new state with the same XF words */
    prim(FZGX_GP_TRIANGLES, 3, 2);
    run(gp);
    CHECK(f->ns == 2 && f->nxf == 1 && f->s[0].xf == 0 && f->s[1].xf == 0);

    const float one = 1.0f;
    xf(0x0000, 1, &one);               /* a position matrix word: a new block */
    prim(FZGX_GP_TRIANGLES, 3, 3);
    run(gp);
    CHECK(f->ns == 3 && f->nxf == 2 && f->s[2].xf == 1);
    CHECK(f->xf[0].w[0] != f->xf[1].w[0] && f->xf[1].w[0] == 0x3F800000u);

    xf(0x0000, 1, &one);               /* the same value again: the serial moves, the words do not */
    bp(0xC0, 0);
    prim(FZGX_GP_TRIANGLES, 3, 4);
    run(gp);
    CHECK(f->ns == 4 && f->nxf == 2 && f->s[3].xf == 1);

    bp(0x22, 18u << 8);                /* point size 18: the block carries it in word 827 */
    prim(FZGX_GP_TRIANGLES, 3, 5);
    run(gp);
    CHECK(f->ns == 5 && f->nxf == 3 && f->s[4].xf == 2 && f->xf[2].w[827] == 18 && f->xf[1].w[827] == 0);
    bp(0x22, 0);
    fzgx_frame_reset(f);
    CHECK(f->nxf == 0);
}

static void test_textures(fzgx_gp *gp, fzgx_recorder *rec)
{
    fzgx_frame *f = rec->frame;
    fzgx_frame_reset(f);
    bp(0x00, 1u << 10);                                    /* two TEV stages */
    bp(0x28, (2u | 1u << 6) | (5u | 1u << 6) << 12);       /* stage 0 map 2, stage 1 map 5 */
    bp(0x82, 1u | 2u << 2 | 1u << 4 | 5u << 5);
    bp(0x8A, 63u | 31u << 10 | 4u << 20);
    bp(0x96, 0x123456);
    bp(0xA9, 15u | 7u << 10 | 9u << 20);                   /* map 5: 16 x 8 C8 */
    bp(0xB5, 0x000100);
    bp(0x64, 0x00ABCD);
    bp(0x65, 0x200 | 3u << 10);
    bp(0xB9, 0x200 | 2u << 10);                            /* map 5 palette at 0x200, RGB5A3 */
    prim(FZGX_GP_TRIANGLES, 3, 1);
    run(gp);
    CHECK(f->ns == 1);
    const fzgx_fr_state *s = &f->s[0];
    CHECK(s->tex_used == ((1u << 2) | (1u << 5)));
    CHECK(s->tex[2].width == 64 && s->tex[2].height == 32 && s->tex[2].format == 4);
    CHECK(s->tex[2].address == 0x123456u << 5);
    CHECK(s->tex[2].wrap_s == 1 && s->tex[2].wrap_t == 2 && s->tex[2].mag_linear == 1 && s->tex[2].min_filter == 5);
    CHECK(s->tex[5].width == 16 && s->tex[5].height == 8 && s->tex[5].format == 9);
    CHECK(s->tex[5].address == 0x100u << 5);
    CHECK(s->tex[5].tlut_address == 0xABCDu << 5 && s->tex[5].tlut_entries == 48 && s->tex[5].tlut_format == 2);

    /* two indirect stages read maps 6 and 3; a third order (map 7) is beyond the count */
    fzgx_frame_reset(f);
    bp(0x00, 1u << 10 | 2u << 16);
    bp(0x27, 6u | 3u << 6 | 7u << 12);
    prim(FZGX_GP_TRIANGLES, 3, 1);
    run(gp);
    CHECK(f->ns == 1 && f->s[0].tex_used == ((1u << 2) | (1u << 3) | (1u << 5) | (1u << 6)));
    bp(0x00, 0);
    bp(0x27, 0);
    bp(0x28, 0);
    run(gp);
}

static void test_copies(fzgx_gp *gp, fzgx_recorder *rec)
{
    fzgx_frame *f = rec->frame;
    fzgx_frame_reset(f);
    bp(0x49, 8 | 4u << 10);
    bp(0x4A, 639 | 479u << 10);
    bp(0x4B, 0x10000 >> 5);
    bp(0x4F, 0x11 | 0x44u << 8);
    bp(0x50, 0x33 | 0x22u << 8);
    bp(0x51, 0x123456);
    bp(0x43, 3);                        /* Z24: a depth copy */
    bp(0x52, 1u << 11);                 /* texture copy with clear: the frame goes on */
    run(gp);
    CHECK(g_done_calls == 0 && rec->frame == f && f->nc == 1);
    const fzgx_fr_copy *k = &f->c[0].copy;
    CHECK(f->c[0].type == FZGX_FR_COPY && k->display == 0 && k->clear == 1);
    CHECK(k->x == 8 && k->y == 4 && k->w == 640 && k->h == 480 && k->dest == 0x10000);
    CHECK(k->clear_rgba[0] == 0x11 && k->clear_rgba[1] == 0x22 && k->clear_rgba[2] == 0x33 && k->clear_rgba[3] == 0x44);
    CHECK(k->clear_z == 0x123456 && k->pe_format == 3);

    bp(0x52, 1u << 14);                 /* display copy: frame done, recording moves on */
    prim(FZGX_GP_TRIANGLES, 3, 1);
    run(gp);
    CHECK(g_done_calls == 1 && f->nc == 2 && f->c[1].copy.display == 1);
    CHECK(rec->frame != f && rec->frame->nc == 1 && rec->frame->nv == 3);
}

/* Skipped frame: no draw, no EFB copy and no display copy recorded, the frame stays open; the next one is
 * recorded as usual. */
static void test_skip(fzgx_gp *gp, fzgx_recorder *rec)
{
    fzgx_frame *f = rec->frame;
    fzgx_frame_reset(f);
    int done = g_done_calls;
    gp->skip_draws = 1;
    vertex_format();
    prim(FZGX_GP_TRIANGLES, 3, 1);
    bp(0x52, 1u << 11);                 /* texture copy with clear */
    bp(0x66, 0);                        /* texture memory invalidated: the flag waits in the open frame */
    bp(0x52, 1u << 14);                 /* display copy */
    run(gp);
    CHECK(g_done_calls == done && rec->frame == f && f->nc == 0 && f->nv == 0 && f->ns == 0);
    CHECK(f->tex_invalidated);
    gp->skip_draws = 0;
    prim(FZGX_GP_TRIANGLES, 3, 1);
    bp(0x52, 1u << 14);
    run(gp);
    CHECK(g_done_calls == done + 1 && f->nv == 3 && f->nc == 2 && f->c[0].type == FZGX_FR_DRAW && f->c[1].copy.display == 1);
}

/* --- frame queue under two threads --- */

enum { QUEUE_FRAMES = 300 };
static fzgx_fq g_q;
static fzgx_frame g_qframes[2];
static int g_waits;

static void wait_begin(void) { __atomic_add_fetch(&g_waits, 1, __ATOMIC_RELAXED); }
static void wait_end(void) {}

static void *consumer(void *arg)
{
    (void)arg;
    size_t expect = 0;
    fzgx_frame *f;
    while ((f = fzgx_fq_next(&g_q)) != NULL) {
        if (f->nv != expect) g_fail = 1;
        expect++;
        fzgx_fq_release(&g_q, f);
    }
    if (expect != QUEUE_FRAMES) g_fail = 1;
    return NULL;
}

static void test_queue(void)
{
    fzgx_fq_init(&g_q, g_qframes, 2);
    g_q.wait_begin = wait_begin;
    g_q.wait_end = wait_end;
    pthread_t t;
    CHECK(pthread_create(&t, NULL, consumer, NULL) == 0);
    for (size_t i = 0; i < QUEUE_FRAMES; i++) {
        fzgx_frame *f = fzgx_fq_acquire(&g_q);
        CHECK(f != NULL);
        if (!f) break;
        f->nv = i; /* the frame's sequence number, checked in order by the consumer */
        fzgx_fq_submit(&g_q, f);
    }
    /* let the consumer drain before closing: acquire both frames back */
    fzgx_frame *a = fzgx_fq_acquire(&g_q), *b = fzgx_fq_acquire(&g_q);
    CHECK(a && b && a != b);
    fzgx_fq_close(&g_q);
    CHECK(fzgx_fq_acquire(&g_q) == NULL);
    pthread_join(t, NULL);
    fzgx_fq_destroy(&g_q);
}

/* A renderer stalled on the GPU: after a limit the decoder stops waiting for a free frame and takes back the one it submitted. */
static fzgx_fq g_sq;
static fzgx_frame *g_sheld;
static int g_shelper_close;   /* the helper thread closes the queue (1) or releases the frame the renderer holds (0) after a pause */

static void *stall_helper(void *arg)
{
    (void)arg;
    struct timespec ts = {0, 40 * 1000 * 1000};
    nanosleep(&ts, NULL);
    if (g_shelper_close)
        fzgx_fq_close(&g_sq);
    else
        fzgx_fq_release(&g_sq, g_sheld);
    return NULL;
}

static double ms_since(const struct timespec *t0)
{
    struct timespec t1;
    clock_gettime(CLOCK_MONOTONIC, &t1);
    return (double)(t1.tv_sec - t0->tv_sec) * 1e3 + (double)(t1.tv_nsec - t0->tv_nsec) / 1e6;
}

static void test_queue_stall(void)
{
    static fzgx_frame fr[2];
    fzgx_fq_init(&g_sq, fr, 2);
    int stalled = 7;
    struct timespec t0;
    fzgx_frame *a = fzgx_fq_acquire_timed(&g_sq, 2000, &stalled);
    CHECK(a != NULL && stalled == 0);                  /* a free buffer: no wait */
    fzgx_fq_submit(&g_sq, a);
    fzgx_frame *held = fzgx_fq_next(&g_sq);            /* the renderer takes it, then waits for the GPU */
    CHECK(held == a);
    fzgx_frame *b = fzgx_fq_acquire_timed(&g_sq, 2000, &stalled);
    CHECK(b != NULL && b != a && stalled == 0);
    fzgx_fq_submit(&g_sq, b);

    /* No buffer free: it blocks as acquire does, and a frame released within the limit ends the wait. */
    g_sheld = held;
    g_shelper_close = 0;
    pthread_t t;
    CHECK(pthread_create(&t, NULL, stall_helper, NULL) == 0);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    fzgx_frame *c = fzgx_fq_acquire_timed(&g_sq, 5000, &stalled);
    double waited = ms_since(&t0);
    pthread_join(t, NULL);
    CHECK(c == held && stalled == 0 && g_sq.stalled == 0);
    CHECK(waited >= 30 && waited < 1000);              /* it did wait for the release */
    fzgx_fq_submit(&g_sq, c);                          /* ready: b, then c */
    CHECK(fzgx_fq_next(&g_sq) == b);
    CHECK(fzgx_fq_next(&g_sq) == c);                   /* the renderer holds b and c: no buffer free, nothing ready */

    /* Nothing released within the limit: NULL with stalled set, after about the limit. */
    clock_gettime(CLOCK_MONOTONIC, &t0);
    fzgx_frame *none = fzgx_fq_acquire_timed(&g_sq, 60, &stalled);
    waited = ms_since(&t0);
    CHECK(none == NULL && stalled == 1 && g_sq.stalled == 1);
    CHECK(waited >= 50 && waited < 1000);
    /* While stalled it does not wait at all. */
    clock_gettime(CLOCK_MONOTONIC, &t0);
    none = fzgx_fq_acquire_timed(&g_sq, 60, &stalled);
    CHECK(none == NULL && stalled == 1 && ms_since(&t0) < 30);

    /* A frame freed: the stall is over. The decoder submits its frame, finds no buffer, takes the frame back and records on. */
    fzgx_frame *held2 = b;
    fzgx_fq_release(&g_sq, c);
    CHECK(g_sq.stalled == 0);
    fzgx_frame *d = fzgx_fq_acquire_timed(&g_sq, 60, &stalled);
    CHECK(d == c && stalled == 0);
    fzgx_fq_submit(&g_sq, d);
    none = fzgx_fq_acquire_timed(&g_sq, 40, &stalled);
    CHECK(none == NULL && stalled == 1);
    CHECK(fzgx_fq_take_back(&g_sq) == d);
    CHECK(fzgx_fq_take_back(&g_sq) == NULL);           /* nothing the renderer has not taken */
    fzgx_fq_submit(&g_sq, d);                          /* the next frame ends: the same again, without waiting */
    clock_gettime(CLOCK_MONOTONIC, &t0);
    none = fzgx_fq_acquire_timed(&g_sq, 60, &stalled);
    CHECK(none == NULL && stalled == 1 && fzgx_fq_take_back(&g_sq) == d && ms_since(&t0) < 30);

    /* The renderer frees its frame: the flag drops and the next acquire returns the buffer. */
    fzgx_fq_release(&g_sq, held2);
    CHECK(g_sq.stalled == 0);
    fzgx_frame *e = fzgx_fq_acquire_timed(&g_sq, 60, &stalled);
    CHECK(e == held2 && stalled == 0);

    /* Closing the queue during the wait ends it: NULL, and not a stall. */
    g_shelper_close = 1;
    CHECK(pthread_create(&t, NULL, stall_helper, NULL) == 0);
    none = fzgx_fq_acquire_timed(&g_sq, 5000, &stalled);
    pthread_join(t, NULL);
    CHECK(none == NULL && stalled == 0);
    fzgx_fq_destroy(&g_sq);
}

/* A texture invalidation in a frame the decoder dropped goes on to the next frame. */
static void test_carry_invalidate(fzgx_gp *gp, fzgx_recorder *rec)
{
    fzgx_frame *f = rec->frame;
    fzgx_frame_reset(f);
    rec->carry_tex_invalidated = 1;
    bp(0x52, 1u << 14);                                /* display copy: frame_done, the next frame starts */
    run(gp);
    CHECK(rec->frame != f && rec->frame->tex_invalidated == 1 && rec->carry_tex_invalidated == 0);
    bp(0x52, 1u << 14);                                /* nothing carried now: the frame after starts clean */
    run(gp);
    CHECK(rec->frame->tex_invalidated == 0);
}

/* A draw of at least 12 direct vertices seen before is replayed from the decoded-draw cache: the same
 * packed vertices, and a changed byte of vertex data is not a hit. */
static void test_draw_cache(fzgx_gp *gp, fzgx_recorder *rec)
{
    fzgx_frame *f = rec->frame;
    fzgx_frame_reset(f);
    vertex_format();
    run(gp);
    prim(0x90, 15, 10);
    run(gp);
    size_t n = f->nv;
    CHECK(n == 15);
    prim(0x90, 15, 10);                   /* the same command: a cache hit */
    run(gp);
    CHECK(f->nv == 2 * n);
    CHECK(memcmp(&f->v[0], &f->v[n], n * sizeof f->v[0]) == 0);
    CHECK(f->nc == 1 && f->c[0].count == 2 * n);   /* the two draws merge as before */
    CHECK(f->ni == 2 * n && f->idx[n] == n && f->idx[2 * n - 1] == 2 * n - 1);   /* the hit indices follow its vertices */
    prim(0x90, 15, 11);                   /* another colour in the data: decoded again */
    run(gp);
    CHECK(f->nv == 3 * n);
    CHECK(memcmp(&f->v[0], &f->v[2 * n], n * sizeof f->v[0]) != 0);
    NEAR(f->v[2 * n].pos[1], 0);
    CHECK(f->v[2 * n].clr[0][0] == 11);
    CHECK(f->v[n].clr[0][0] == 10);
}

/* The cache's lookups are held off when fewer than a quarter of the vertices offered to it hit, after a frame with a
 * filled cache, and tried again 30 frames later. */
static void test_cache_adapt(fzgx_gp *gp, fzgx_recorder *rec)
{
    vertex_format();
    run(gp);
    CHECK(!gp->cache_hold_off);
    for (unsigned frame = 0; frame < 2; frame++) {
        fzgx_frame_reset(rec->frame);
        for (unsigned i = 0; i < 160; i++) prim(FZGX_GP_TRIANGLES, 15, (uint8_t)(i * 2 + frame));   /* 2,400 vertices, every draw new */
        bp(0x52, 1u << 14);
        run(gp);
        CHECK(gp->cache_hold_off == (frame == 1));   /* a first frame cannot say: the cache was empty */
    }
    for (unsigned i = 0; i < 29; i++) {
        prim(FZGX_GP_TRIANGLES, 3, 1);
        bp(0x52, 1u << 14);
        run(gp);
        CHECK(gp->cache_hold_off);
    }
    prim(FZGX_GP_TRIANGLES, 3, 1);
    bp(0x52, 1u << 14);
    run(gp);
    CHECK(!gp->cache_hold_off);                     /* the probe: lookups on again */
    /* the same draws every frame hit the cache: they stay on */
    for (unsigned frame = 0; frame < 4; frame++) {
        for (unsigned i = 0; i < 160; i++) prim(FZGX_GP_TRIANGLES, 15, (uint8_t)(i * 2));
        bp(0x52, 1u << 14);
        run(gp);
    }
    CHECK(!gp->cache_hold_off);
    gp->cache_hold_off = 0;
    g_done_calls = 0;                               /* the later tests count the frames they end */
}

/* Every primitive type and count: the indexed output, read back vertex by vertex, is the triangle, line or point
 * list the primitive stands for, for a decoded draw and for a draw served by the cache. The reference lists are
 * written out here from the primitives' definitions (GX: a strip's odd triangles swap their first two vertices to
 * keep the winding; a quad is two triangles sharing its first and third vertex). */
static size_t ref_list(unsigned op, unsigned n, unsigned *o)
{
    size_t k = 0;
    switch (op) {
    case 0x80: for (unsigned q = 0; q + 3 < n; q += 4) { o[k++] = q; o[k++] = q + 1; o[k++] = q + 2; o[k++] = q; o[k++] = q + 2; o[k++] = q + 3; } break;
    case 0x90: for (unsigned i = 0; i + 2 < n; i += 3) { o[k++] = i; o[k++] = i + 1; o[k++] = i + 2; } break;
    case 0x98: for (unsigned i = 0; i + 2 < n; i++) { o[k++] = i & 1 ? i + 1 : i; o[k++] = i & 1 ? i : i + 1; o[k++] = i + 2; } break;
    case 0xA0: for (unsigned i = 1; i + 1 < n; i++) { o[k++] = 0; o[k++] = i; o[k++] = i + 1; } break;
    case 0xA8: for (unsigned i = 0; i + 1 < n; i += 2) { o[k++] = i; o[k++] = i + 1; } break;
    case 0xB0: for (unsigned i = 0; i + 1 < n; i++) { o[k++] = i; o[k++] = i + 1; } break;
    case 0xB8: for (unsigned i = 0; i < n; i++) o[k++] = i; break;
    default: break;
    }
    return k;
}

static void test_indexed_equivalence(fzgx_gp *gp, fzgx_recorder *rec)
{
    static const unsigned ops[] = {0x80, 0x90, 0x98, 0xA0, 0xA8, 0xB0, 0xB8};
    fzgx_frame *f = rec->frame;
    vertex_format();
    run(gp);
    for (unsigned oi = 0; oi < sizeof ops / sizeof ops[0]; oi++)
        for (unsigned n = 0; n <= 29; n++)
            for (int pass = 0; pass < 2; pass++) {   /* the second pass of a draw of 12 or more is a cache hit */
                fzgx_frame_reset(f);
                unsigned want[96];
                size_t k = ref_list(ops[oi], n, want);
                prim(ops[oi], n, 7);
                run(gp);
                CHECK(f->ni == k);
                CHECK(f->nv == (k ? n : 0));
                for (size_t i = 0; i < f->ni; i++) {
                    CHECK(f->idx[i] < f->nv);
                    if (f->idx[i] < f->nv) CHECK(DV(f, i).clr[0][0] == 7 + want[i]);
                }
                if (f->nv) NEAR(f->v[f->nv - 1].pos[0], (float)(f->nv - 1));
            }
    /* a cache hit after other vertices: its indices are rebased to where its vertices landed */
    fzgx_frame_reset(f);
    prim(0x90, 15, 7);
    prim(0x98, 14, 40);
    prim(0x90, 15, 7);
    run(gp);
    CHECK(f->nv == 15 + 14 + 15 && f->ni == 15 + 36 + 15);
    for (size_t i = 0; i < 15; i++) CHECK(f->idx[51 + i] == 29 + i && DV(f, 51 + i).clr[0][0] == 7 + i);
}

/* An indexed draw is cached too, but only while the arrays still hold the bytes it was built from. */
static void put_be_f32(uint8_t *p, float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    p[0] = (uint8_t)(u >> 24); p[1] = (uint8_t)(u >> 16); p[2] = (uint8_t)(u >> 8); p[3] = (uint8_t)u;
}

static void test_draw_cache_indexed(fzgx_gp *gp, fzgx_recorder *rec)
{
    fzgx_frame *f = rec->frame;
    fzgx_frame_reset(f);
    static uint8_t pos[32][12];
    for (unsigned i = 0; i < 32; i++) {
        put_be_f32(pos[i], (float)i);
        put_be_f32(pos[i] + 4, 2.0f);
        put_be_f32(pos[i] + 8, 3.0f);
    }
    fzgx_gp_set_array(gp, 0, pos, sizeof pos[0]);
    cp(0x50, 3u << 9 | 1u << 13);                     /* position: 16-bit index; colour 0 direct */
    cp(0x60, 0);
    cp(0x70, 1u | 4u << 1 | 1u << 13 | 5u << 14);
    run(gp);
    for (int pass = 0; pass < 2; pass++) {            /* a miss, then a hit */
        fzgx_platform_gx_write_u8(0x90);
        fzgx_platform_gx_write_u16(15);
        for (unsigned i = 0; i < 15; i++) {
            fzgx_platform_gx_write_u16((uint16_t)(i + 3));
            fzgx_platform_gx_write_u32(0x11223344u);
        }
        run(gp);
    }
    CHECK(f->nv == 30);
    CHECK(memcmp(&f->v[0], &f->v[15], 15 * sizeof f->v[0]) == 0);
    NEAR(f->v[0].pos[0], 3);
    put_be_f32(pos[3], 99.0f);                        /* the array changes under the same command */
    fzgx_platform_gx_write_u8(0x90);
    fzgx_platform_gx_write_u16(15);
    for (unsigned i = 0; i < 15; i++) {
        fzgx_platform_gx_write_u16((uint16_t)(i + 3));
        fzgx_platform_gx_write_u32(0x11223344u);
    }
    run(gp);
    CHECK(f->nv == 45);
    NEAR(f->v[30].pos[0], 99);
    NEAR(f->v[30 + 1].pos[0], 4);
    fzgx_gp_set_array(gp, 0, NULL, 0);
    vertex_format();
    run(gp);
}

int main(void)
{
    fzgx_gp gp;
    fzgx_gp_init(&gp);
    fzgx_recorder rec;
    fzgx_recorder_init(&rec, &gp, &g_frames[0], frame_done, NULL);
    CHECK(gp.user == &rec);
    test_raster(&gp);
    test_one_view();
    test_draws(&gp, &rec);
    test_indexed_equivalence(&gp, &rec);
    test_projective_flags(&gp, &rec);
    test_xf_blocks(&gp, &rec);
    test_cache_adapt(&gp, &rec);
    test_textures(&gp, &rec);
    test_copies(&gp, &rec);
    test_draw_cache(&gp, &rec);
    test_draw_cache_indexed(&gp, &rec);
    test_skip(&gp, &rec);
    test_queue();
    test_queue_stall();
    test_carry_invalidate(&gp, &rec);
    fzgx_gp_free(&gp);
    fzgx_frame_free(&g_frames[0]);
    fzgx_frame_free(&g_frames[1]);
    if (g_fail) return 1;
    puts("test_gx_frame: OK");
    return 0;
}
