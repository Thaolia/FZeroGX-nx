/* Host tests for the GX command stream: streams built through the FIFO sink
 * (src/platform/gx/gx_fifo.c) and decoded by src/platform/gx/gx_gp.c. */
#include "gx_fifo.h"
#include "gx_gp.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define NEAR(a, b) CHECK(fabsf((float)(a) - (float)(b)) < 1e-5f)

static fzgx_gp_vertex g_v[16];
static unsigned g_count, g_prim, g_vat, g_draws;
static void on_draw(void *user, const fzgx_gp *gp, unsigned prim, unsigned vat, const fzgx_gp_vertex *v, unsigned count)
{
    (void)user; (void)gp;
    g_prim = prim; g_vat = vat; g_count = count; g_draws++;
    memcpy(g_v, v, sizeof *v * (count < 16 ? count : 16));
}

static unsigned g_bp_reg; static uint32_t g_bp_val;
static void on_bp(void *user, fzgx_gp *gp, unsigned reg, uint32_t value) { (void)user; (void)gp; g_bp_reg = reg; g_bp_val = value; }

static void cp(uint8_t reg, uint32_t v) { fzgx_platform_gx_write_u8(0x08); fzgx_platform_gx_write_u8(reg); fzgx_platform_gx_write_u32(v); }
static void bp(uint32_t word) { fzgx_platform_gx_write_u8(0x61); fzgx_platform_gx_write_u32(word); }

/* The packed path (draw_packed), which the recorder uses: the vertices it hands over must be the packed form of
 * those the reference path decoded from the same stream. */
static int g_cross = 1;     /* the profile test counts the decoder's calls: it runs each stream once */
static fzgx_gp_pvertex g_pv[16];
static unsigned g_pcount, g_pdraws;
static void on_draw_packed(void *user, const fzgx_gp *gp, unsigned prim, unsigned vat, const fzgx_gp_pvertex *v,
                           unsigned count)
{
    (void)user; (void)gp; (void)prim; (void)vat;
    g_pcount = count; g_pdraws++;
    memcpy(g_pv, v, sizeof *v * (count < 16 ? count : 16));
}

/* Runs everything in the FIFO, through the packed path first and then through the reference path (the
 * registers the stream writes are the same the second time), checks that the two agree, and drops what was
 * decoded. */
static size_t run_fifo(fzgx_gp *gp)
{
    size_t len;
    const uint8_t *d = fzgx_gx_fifo_data(&len);
    unsigned before = g_draws;
    g_pdraws = 0;
    if (g_cross) {
        gp->draw_packed = on_draw_packed;
        fzgx_gp_run(gp, d, len);
        gp->draw_packed = NULL;
    }
    size_t used = fzgx_gp_run(gp, d, len);
    if (g_draws != before || g_pdraws) {
        CHECK(!g_cross || g_pdraws == g_draws - before);
        if (g_cross && g_pdraws && g_draws != before) {
            CHECK(g_pcount == g_count);
            for (unsigned i = 0; i < g_count && i < 16; i++) {
                fzgx_gp_pvertex ref;
                fzgx_gp_vertex_pack(&ref, &g_v[i]);
                CHECK(memcmp(&ref, &g_pv[i], sizeof ref) == 0);
            }
        }
    }
    fzgx_gx_fifo_consume(used);
    return used;
}

static void xf_write(uint32_t addr, uint32_t value)
{
    fzgx_platform_gx_write_u8(0x10);
    fzgx_platform_gx_write_u32(addr);
    fzgx_platform_gx_write_u32(value);
}

/* A write that leaves a register as it was changes neither serial: the draws around it keep their state. */
static void test_unchanged_writes(fzgx_gp *gp)
{
    g_cross = 0;
    bp(0x46000123);
    cp(0x50, 0x2222);
    xf_write(0x1000, 5);
    run_fifo(gp);
    uint32_t s = gp->state_serial, x = gp->xf_serial;
    gp->xf_dirty_lo = gp->xf_dirty_hi = 0;
    bp(0x46000123);
    cp(0x50, 0x2222);
    xf_write(0x1000, 5);
    run_fifo(gp);
    CHECK(gp->state_serial == s && gp->xf_serial == x && gp->xf_dirty_hi <= gp->xf_dirty_lo);
    bp(0x46000124);
    run_fifo(gp);
    CHECK(gp->state_serial == s + 1 && gp->xf_serial == x);
    bp(0xFE0000FF);                               /* a masked write of the byte it already holds */
    bp(0x46000024);
    run_fifo(gp);
    CHECK(gp->state_serial == s + 1 && (gp->bp[0x46] & 0xFFFFFF) == 0x124);
    cp(0x50, 0x2223);
    run_fifo(gp);
    CHECK(gp->state_serial == s + 2 && gp->xf_serial == x + 1 && gp->cp[0x50] == 0x2223);
    cp(0x60, 0x2223);                             /* another CP register: the state changes, the XF block does not */
    run_fifo(gp);
    CHECK(gp->state_serial == s + 3 && gp->xf_serial == x + 1);
    xf_write(0x1000, 6);
    run_fifo(gp);
    CHECK(gp->state_serial == s + 4 && gp->xf_serial == x + 2 && gp->xf_dirty_lo == 0x1000 && gp->xf_dirty_hi == 0x1001);
    xf_write(0x0003, 1);
    xf_write(0x1002, 7);
    run_fifo(gp);
    CHECK(gp->xf_dirty_lo == 3 && gp->xf_dirty_hi == 0x1003);
    g_cross = 1;
}

static void test_registers(fzgx_gp *gp)
{
    cp(0x50, 0x1234);
    bp(0x45000002);                               /* register 0x45 */
    CHECK(run_fifo(gp) == 11);
    CHECK(gp->cp[0x50] == 0x1234);
    CHECK((gp->bp[0x45] & 0xFFFFFF) == 2 && g_bp_reg == 0x45 && g_bp_val == 2);
    bp(0x45FF00F0);
    bp(0xFE00000F);                               /* mask: low 4 bits only */
    bp(0x45000ABC);
    run_fifo(gp);
    CHECK((gp->bp[0x45] & 0xFFFFFF) == 0xFF00FC);
    bp(0x45000001);                               /* the mask applied once */
    run_fifo(gp);
    CHECK((gp->bp[0x45] & 0xFFFFFF) == 1);

    fzgx_platform_gx_write_u8(0x10);              /* XF: 3 words at 0x1000 */
    fzgx_platform_gx_write_u32((2u << 16) | 0x1000);
    fzgx_platform_gx_write_u32(7);
    fzgx_platform_gx_write_u32(8);
    fzgx_platform_gx_write_f32(1.5f);
    run_fifo(gp);
    CHECK(gp->xf[0x1000] == 7 && gp->xf[0x1001] == 8);
    float f;
    memcpy(&f, &gp->xf[0x1002], 4);
    CHECK(f == 1.5f);
}

static void test_direct_draw(fzgx_gp *gp)
{
    /* VCD: position direct, colour 0 direct. VAT 0: xyz f32, RGBA8888. */
    cp(0x50, (1u << 9) | (1u << 13));
    cp(0x60, 0);
    cp(0x70, 1u | (4u << 1) | (1u << 13) | (5u << 14));
    CHECK(run_fifo(gp) == 18);
    CHECK(fzgx_gp_vertex_size(gp, 0) == 16);
    fzgx_platform_gx_write_u8(0x90);              /* triangles, VAT 0 */
    fzgx_platform_gx_write_u16(3);
    for (int i = 0; i < 3; i++) {
        fzgx_platform_gx_write_f32((float)i);
        fzgx_platform_gx_write_f32(-2.0f * i);
        fzgx_platform_gx_write_f32(0.5f);
        fzgx_platform_gx_write_u32(0x11223300u | (uint32_t)i);
    }
    g_draws = 0;
    run_fifo(gp);
    CHECK(g_draws == 1 && g_prim == FZGX_GP_TRIANGLES && g_vat == 0 && g_count == 3);
    NEAR(g_v[2].pos[0], 2); NEAR(g_v[2].pos[1], -4); NEAR(g_v[2].pos[2], 0.5f);
    CHECK(g_v[1].clr[0][0] == 0x11 && g_v[1].clr[0][2] == 0x33 && g_v[1].clr[0][3] == 1);
}

static void test_skip_draws(fzgx_gp *gp)
{
    /* The format of test_direct_draw (VAT 0, 16 bytes a vertex). A skipped primitive is read past whole:
     * no draw, no vertex decoded, the stream goes on with the register writes after it. */
    gp->skip_draws = 1;
    fzgx_platform_gx_write_u8(0x90);
    fzgx_platform_gx_write_u16(3);
    for (int i = 0; i < 3; i++) {
        fzgx_platform_gx_write_f32((float)i);
        fzgx_platform_gx_write_f32(0);
        fzgx_platform_gx_write_f32(0);
        fzgx_platform_gx_write_u32(0);
    }
    fzgx_platform_gx_write_u8(0x10);               /* LOAD_XF: one word into 0x1000 */
    fzgx_platform_gx_write_u32(0x00001000);
    fzgx_platform_gx_write_u32(0x5A5A);
    g_draws = 0;
    CHECK(run_fifo(gp) == 3 + 16 * 3 + 9);
    CHECK(g_draws == 0 && !gp->error && gp->xf[0x1000] == 0x5A5A);
    /* A primitive cut short still waits for the rest of its bytes. */
    uint8_t cut[3 + 16 * 3] = { 0x90, 0, 3 };
    CHECK(fzgx_gp_run(gp, cut, sizeof cut - 1) == 0);
    gp->skip_draws = 0;
    g_draws = 0;
    fzgx_platform_gx_write_u8(0x90);
    fzgx_platform_gx_write_u16(3);
    for (int i = 0; i < 3; i++) {
        fzgx_platform_gx_write_f32(0); fzgx_platform_gx_write_f32(0); fzgx_platform_gx_write_f32(0);
        fzgx_platform_gx_write_u32(0);
    }
    run_fifo(gp);
    CHECK(g_draws == 1);
}

static void test_split_stream(fzgx_gp *gp)
{
    /* Same format; the primitive arrives in two pieces. */
    uint8_t stream[3 + 16 * 2];
    stream[0] = 0xB8 | 3;                          /* points, VAT 3 (same format set below) */
    stream[1] = 0; stream[2] = 2;
    memset(stream + 3, 0, sizeof stream - 3);
    gp->cp[0x73] = gp->cp[0x70];
    g_draws = 0;
    CHECK(fzgx_gp_run(gp, stream, 20) == 0);        /* incomplete: nothing consumed */
    CHECK(g_draws == 0 && !gp->error);
    CHECK(fzgx_gp_run(gp, stream, sizeof stream) == sizeof stream);
    CHECK(g_draws == 1 && g_prim == FZGX_GP_POINTS && g_vat == 3 && g_count == 2);
}

static void test_indexed_and_formats(fzgx_gp *gp)
{
    /* Position index8 s16 frac 4 from an array; normal direct s8; colour 0 RGB565 direct;
     * colour 1 RGBA4444 direct; tex0 direct u8 frac 2, s only; tex1 index16 f32 st. */
    static const uint8_t positions[] = { 0, 0, 0, 0, 0, 0, /* index 1: */ 0x00, 0x10, 0xFF, 0xF0, 0x01, 0x00 };
    static const uint8_t tex1[] = { 0x3F, 0x80, 0, 0, 0x40, 0, 0, 0 };  /* (1, 2) at index 0 */
    fzgx_gp_set_array(gp, 0, positions, 6);
    fzgx_gp_set_array(gp, 5, tex1, 8);
    cp(0x50, (2u << 9) | (1u << 11) | (1u << 13) | (1u << 15));
    cp(0x60, 1u | (3u << 2));
    uint32_t vat_a = 1u | (3u << 1) | (4u << 4)          /* pos xyz s16 frac 4 */
                     | (0u << 9) | (1u << 10)              /* normal N, s8 */
                     | (0u << 13) | (0u << 14)             /* clr0 565 */
                     | (1u << 17) | (3u << 18)             /* clr1 4444 */
                     | (0u << 21) | (0u << 22) | (2u << 25); /* tex0 s, u8, frac 2 */
    cp(0x71, vat_a);
    cp(0x81, 1u | (4u << 1));                              /* tex1 st f32 */
    run_fifo(gp);
    CHECK(fzgx_gp_vertex_size(gp, 1) == 1 + 3 + 2 + 2 + 1 + 2);
    fzgx_platform_gx_write_u8(0x98 | 1);                    /* triangle strip, VAT 1 */
    fzgx_platform_gx_write_u16(1);
    fzgx_platform_gx_write_u8(1);                           /* position index 1 */
    fzgx_platform_gx_write_u8(0x40); fzgx_platform_gx_write_u8(0xC0); fzgx_platform_gx_write_u8(0x20); /* normal 1, -1, 0.5 */
    fzgx_platform_gx_write_u16(0xF81F);                     /* magenta 565 */
    fzgx_platform_gx_write_u16(0x48CF);                     /* 4444 */
    fzgx_platform_gx_write_u8(10);                          /* tex0 s = 10 / 4 */
    fzgx_platform_gx_write_u16(0);                          /* tex1 index 0 */
    g_draws = 0;
    run_fifo(gp);
    CHECK(g_draws == 1 && g_prim == FZGX_GP_TRISTRIP && !gp->error);
    NEAR(g_v[0].pos[0], 1.0f); NEAR(g_v[0].pos[1], -1.0f); NEAR(g_v[0].pos[2], 16.0f);
    NEAR(g_v[0].nrm[0], 1.0f); NEAR(g_v[0].nrm[1], -1.0f); NEAR(g_v[0].nrm[2], 0.5f);
    CHECK(g_v[0].clr[0][0] == 255 && g_v[0].clr[0][1] == 0 && g_v[0].clr[0][2] == 255 && g_v[0].clr[0][3] == 255);
    CHECK(g_v[0].clr[1][0] == 0x44 && g_v[0].clr[1][1] == 0x88 && g_v[0].clr[1][2] == 0xCC && g_v[0].clr[1][3] == 0xFF);
    NEAR(g_v[0].tex[0][0], 2.5f); NEAR(g_v[0].tex[0][1], 0);
    NEAR(g_v[0].tex[1][0], 1.0f); NEAR(g_v[0].tex[1][1], 2.0f);

    /* A missing array is an error, and decoding stops. */
    fzgx_gp_set_array(gp, 0, NULL, 0);
    fzgx_platform_gx_write_u8(0x90 | 1);
    fzgx_platform_gx_write_u16(1);
    for (int i = 0; i < 11; i++) fzgx_platform_gx_write_u8(0);
    run_fifo(gp);
    CHECK(gp->error);
    size_t left;
    fzgx_gx_fifo_data(&left);
    fzgx_gx_fifo_consume(left);
    gp->error = 0;
}

static void test_matrix_indices_and_xf_index(fzgx_gp *gp)
{
    /* Position/normal matrix index and tex0 matrix index sent with each vertex. */
    cp(0x50, 1u | 2u | (1u << 9));
    cp(0x60, 0);
    cp(0x72, 1u | (4u << 1));
    run_fifo(gp);
    fzgx_platform_gx_write_u8(0x80 | 2);
    fzgx_platform_gx_write_u16(1);
    fzgx_platform_gx_write_u8(9);
    fzgx_platform_gx_write_u8(30);
    for (int i = 0; i < 3; i++) fzgx_platform_gx_write_f32(1.0f);
    run_fifo(gp);
    CHECK(g_prim == FZGX_GP_QUADS && g_v[0].pnmtx == 9 && g_v[0].texmtx[0] == 30);

    /* Indices the vertex does not carry come from CP MATINDEX_A/B. */
    cp(0x30, 21u | 33u << 6 | 36u << 12 | 39u << 18 | 42u << 24);
    cp(0x40, 45u | 48u << 6 | 51u << 12 | 54u << 18);
    cp(0x50, 1u << 9);
    run_fifo(gp);
    fzgx_platform_gx_write_u8(0x80 | 2);
    fzgx_platform_gx_write_u16(1);
    for (int i = 0; i < 3; i++) fzgx_platform_gx_write_f32(1.0f);
    run_fifo(gp);
    CHECK(g_prim == FZGX_GP_QUADS && g_v[0].pnmtx == 21);
    for (int i = 0; i < 8; i++) CHECK(g_v[0].texmtx[i] == 33 + 3 * i);
    /* a vertex that sends its tex0 index still takes the others from MATINDEX */
    cp(0x50, 2u | (1u << 9));
    run_fifo(gp);
    fzgx_platform_gx_write_u8(0x80 | 2);
    fzgx_platform_gx_write_u16(1);
    fzgx_platform_gx_write_u8(12);
    for (int i = 0; i < 3; i++) fzgx_platform_gx_write_f32(1.0f);
    run_fifo(gp);
    CHECK(g_v[0].pnmtx == 21 && g_v[0].texmtx[0] == 12 && g_v[0].texmtx[1] == 36);
    cp(0x30, 0);
    cp(0x40, 0);
    cp(0x50, 1u | 2u | (1u << 9));
    run_fifo(gp);

    /* XF indexed load A: 4 words of entry 2 of array 12 into XF 0x30. */
    static const uint8_t mtx[3][16] = { { 0 }, { 0 }, { 0, 0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 3, 0, 0, 0, 4 } };
    fzgx_gp_set_array(gp, 12, mtx, 16);
    fzgx_platform_gx_write_u8(0x20);
    fzgx_platform_gx_write_u32((2u << 16) | (3u << 12) | 0x30);
    run_fifo(gp);
    CHECK(gp->xf[0x30] == 1 && gp->xf[0x33] == 4 && !gp->error);
}

static uint8_t g_list[64];
static size_t g_list_len;
static const uint8_t *resolve(void *user, uint32_t address, uint32_t size)
{
    (void)user;
    return address == 0x1000 && size == g_list_len ? g_list : NULL;
}

static void test_display_list(fzgx_gp *gp)
{
    /* A display list holding one BP write, called from the stream. */
    g_list[0] = 0x61; g_list[1] = 0x47; g_list[2] = 0; g_list[3] = 0; g_list[4] = 5;
    g_list_len = 5;
    gp->resolve = resolve;
    fzgx_platform_gx_write_u8(0x40);
    fzgx_platform_gx_write_u32(0x1000);
    fzgx_platform_gx_write_u32(5);
    run_fifo(gp);
    CHECK((gp->bp[0x47] & 0xFFFFFF) == 5 && !gp->error);
    fzgx_platform_gx_write_u8(0x40);
    fzgx_platform_gx_write_u32(0x2000);
    fzgx_platform_gx_write_u32(5);
    run_fifo(gp);
    CHECK(gp->error);                                       /* unknown list */
    gp->error = 0;

    fzgx_platform_gx_write_u8(0x77);                        /* not a command */
    run_fifo(gp);
    CHECK(gp->error);
}

/* NBT normals: N, B, T read from one direct entry, or from three indexed entries (NBT3), vector
 * i at component i * 3 of its own entry. */
static void test_nbt(fzgx_gp *gp)
{
    /* VCD: position direct, normal direct. VAT 2: xyz f32, NBT f32. */
    cp(0x50, (1u << 9) | (1u << 11));
    cp(0x60, 0);
    cp(0x72, 1u | (4u << 1) | (1u << 9) | (4u << 10));
    run_fifo(gp);
    CHECK(fzgx_gp_vertex_size(gp, 2) == 12 + 36);
    fzgx_platform_gx_write_u8(0xB8 | 2);          /* points, VAT 2 */
    fzgx_platform_gx_write_u16(1);
    for (int i = 0; i < 3; i++) fzgx_platform_gx_write_f32(0.0f);
    for (int i = 0; i < 9; i++) fzgx_platform_gx_write_f32((float)(i + 1));
    g_draws = 0;
    run_fifo(gp);
    CHECK(g_draws == 1 && !gp->error);
    NEAR(g_v[0].nrm[0], 1); NEAR(g_v[0].nrm[2], 3);
    NEAR(g_v[0].bnm[0], 4); NEAR(g_v[0].bnm[1], 5); NEAR(g_v[0].bnm[2], 6);
    NEAR(g_v[0].tan[0], 7); NEAR(g_v[0].tan[1], 8); NEAR(g_v[0].tan[2], 9);

    /* NBT3, index8, s8 (6 fraction bits): entries of 9 components, component j of entry k = 9k + j */
    static uint8_t nbt[3 * 9];
    for (int k = 0; k < 27; k++) nbt[k] = (uint8_t)k;
    fzgx_gp_set_array(gp, 1, nbt, 9);
    cp(0x50, (1u << 9) | (2u << 11));
    cp(0x72, 1u | (4u << 1) | (1u << 9) | (1u << 10) | (1u << 31));
    run_fifo(gp);
    CHECK(fzgx_gp_vertex_size(gp, 2) == 12 + 3);
    fzgx_platform_gx_write_u8(0xB8 | 2);
    fzgx_platform_gx_write_u16(1);
    for (int i = 0; i < 3; i++) fzgx_platform_gx_write_f32(0.0f);
    fzgx_platform_gx_write_u8(0);                 /* normal from entry 0 */
    fzgx_platform_gx_write_u8(2);                 /* binormal from entry 2 */
    fzgx_platform_gx_write_u8(1);                 /* tangent from entry 1 */
    g_draws = 0;
    run_fifo(gp);
    CHECK(g_draws == 1 && !gp->error);
    NEAR(g_v[0].nrm[0], 0 / 64.0f); NEAR(g_v[0].nrm[2], 2 / 64.0f);
    NEAR(g_v[0].bnm[0], 21 / 64.0f); NEAR(g_v[0].bnm[2], 23 / 64.0f);
    NEAR(g_v[0].tan[0], 15 / 64.0f); NEAR(g_v[0].tan[2], 17 / 64.0f);
    fzgx_gp_set_array(gp, 1, NULL, 0);
}

/* The selection screens' format: direct s16 position and normal and one to three direct s16x2 texture coordinates, all with
 * their own fraction bits. run_fifo checks the packed vertices against the reference decode, bit for bit. A speed change
 * with the same output: this test passes on the generic path too, and says so by the counter of the fast path. */
static void test_s16_path(fzgx_gp *gp)
{
    g_cross = 1;
    size_t left;
    fzgx_gx_fifo_data(&left);                               /* the bad command the last test left behind */
    fzgx_gx_fifo_consume(left);
    gp->error = 0;
    gp->depth = 0;
    fzgx_dp_enable();
    for (unsigned nt = 1; nt <= 3; nt++) {
        cp(0x50, (1u << 9) | (1u << 11));
        cp(0x60, (nt >= 1 ? 1u : 0) | (nt >= 2 ? 1u << 2 : 0) | (nt >= 3 ? 1u << 4 : 0));
        cp(0x72, 1u | (3u << 1) | (6u << 4) | (3u << 10) | (1u << 21) | (3u << 22) | (9u << 25)); /* pos xyz s16 frac 6, nrm xyz s16, tex0 st s16 frac 9 */
        cp(0x82, 1u | (3u << 1) | (7u << 4) | (1u << 9) | (3u << 10) | (5u << 13) | (1u << 18) | (3u << 19) | (8u << 22)); /* tex1 frac 7, tex2 frac 5, tex3 (no data) */
        run_fifo(gp);
        CHECK(fzgx_gp_vertex_size(gp, 2) == 12 + 4 * nt);
        fzgx_platform_gx_write_u8(0x90 | 2);
        fzgx_platform_gx_write_u16(3);
        for (unsigned i = 0; i < 3; i++) {
            const int16_t v[3 + 3 + 6] = { (int16_t)(100 * (int)i - 7), 32767, -32768, 1000, (int16_t)(-16384 + (int)i), 0x4000,
                                          (int16_t)(300 + (int)i), -300, (int16_t)(7 * (int)i), 255, -1, (int16_t)(0x0102 + (int)i) };
            for (unsigned k = 0; k < 6 + 2 * nt; k++) fzgx_platform_gx_write_u16((uint16_t)v[k]);
        }
        g_draws = 0;
        const uint64_t before = fzgx_dp_stats.s16_draws;
        run_fifo(gp);
        CHECK(g_draws == 1 && !gp->error && g_count == 3);
        CHECK(fzgx_dp_stats.s16_draws == before + 1);
        CHECK(fzgx_dp_stats.fmt_reused > 0);                    /* the second pass of run_fifo found the CP registers as they were */
        NEAR(g_v[1].pos[0], 93.0f / 64.0f); NEAR(g_v[1].pos[1], 32767.0f / 64.0f); NEAR(g_v[1].pos[2], -32768.0f / 64.0f);
        NEAR(g_v[1].nrm[0], 1000.0f / 16384.0f); NEAR(g_v[1].nrm[2], 1.0f); /* the normal's s16 has 14 fraction bits */
        NEAR(g_v[2].tex[0][0], 302.0f / 512.0f); NEAR(g_v[2].tex[0][1], -300.0f / 512.0f);
        if (nt >= 2) { NEAR(g_v[2].tex[1][0], 14.0f / 128.0f); NEAR(g_v[2].tex[1][1], 255.0f / 128.0f); }
        if (nt >= 3) { NEAR(g_v[2].tex[2][0], -1.0f / 32.0f); NEAR(g_v[2].tex[2][1], 0x0104 / 32.0f); }
    }
    /* the debug option no_fmt_reuse: the key is compared at every draw, so nothing counts as reused and the draw decodes as before */
    {
        fzgx_gp_no_fmt_reuse = 1;
        const uint64_t reused = fzgx_dp_stats.fmt_reused;
        fzgx_platform_gx_write_u8(0x90 | 2);
        fzgx_platform_gx_write_u16(3);
        for (unsigned i = 0; i < 3 * 12; i++) fzgx_platform_gx_write_u16((uint16_t)i);
        g_draws = 0;
        run_fifo(gp);
        CHECK(g_draws == 1 && !gp->error && g_count == 3);
        CHECK(fzgx_dp_stats.fmt_reused == reused);
        fzgx_gp_no_fmt_reuse = 0;
    }
    /* a colour, a matrix index or a fourth coordinate set takes the generic path */
    cp(0x50, (1u << 9) | (1u << 11) | (1u << 13));
    cp(0x60, 1u);
    cp(0x72, 1u | (3u << 1) | (6u << 4) | (3u << 10) | (1u << 13) | (5u << 14) | (1u << 21) | (3u << 22) | (9u << 25));
    run_fifo(gp);
    fzgx_platform_gx_write_u8(0x90 | 2);
    fzgx_platform_gx_write_u16(1);
    for (unsigned k = 0; k < 6; k++) fzgx_platform_gx_write_u16(0x0100);
    fzgx_platform_gx_write_u32(0x11223344u);
    fzgx_platform_gx_write_u16(0x0200); fzgx_platform_gx_write_u16(0x0300);
    const uint64_t before = fzgx_dp_stats.s16_draws;
    g_draws = 0;
    run_fifo(gp);
    CHECK(g_draws == 1 && !gp->error && fzgx_dp_stats.s16_draws == before);
    fzgx_dp_format fmts[8];
    CHECK(fzgx_dp_formats_take(fmts, 8) == 4);              /* the three s16 formats and the one with a colour */
    fzgx_dp dp;
    fzgx_dp_take(&dp);
    fzgx_dp_stats.on = 0;
}

/* The race models' format: direct f32 position and normal (x3 each), an optional direct RGBA8 colour 0 and one to three direct
 * f32x2 texture coordinates. Four formats of this family are a third of a two-player race's 15,700 draws a frame (console
 * profile, 2026-12-12). As for the s16 path: run_fifo checks the packed vertices against the reference decode bit for bit, and
 * the counter says the fast path took the draw. */
static void putf32(float f)
{
    uint32_t u;
    memcpy(&u, &f, sizeof u);
    fzgx_platform_gx_write_u32(u);
}

static void test_f32_path(fzgx_gp *gp)
{
    g_cross = 1;
    gp->error = 0;
    gp->depth = 0;
    fzgx_dp_enable();
    for (unsigned clr = 0; clr <= 1; clr++) {
        for (unsigned nt = 1; nt <= 3; nt++) {
            cp(0x50, (1u << 9) | (1u << 11) | (clr ? 1u << 13 : 0));
            cp(0x60, 1u | (nt >= 2 ? 1u << 2 : 0) | (nt >= 3 ? 1u << 4 : 0));
            cp(0x73, 1u | (4u << 1) | (4u << 10) | (1u << 13) | (5u << 14) | (1u << 21) | (4u << 22)); /* pos xyz f32, nrm xyz f32, clr0 rgba8, tex0 st f32 */
            cp(0x83, 1u | (4u << 1) | (1u << 9) | (4u << 10) | (1u << 18) | (4u << 19));                 /* tex1, tex2, tex3 st f32 */
            run_fifo(gp);
            CHECK(fzgx_gp_vertex_size(gp, 3) == 24 + 4 * clr + 8 * nt);
            fzgx_platform_gx_write_u8(0x98 | 3);
            fzgx_platform_gx_write_u16(4);
            for (unsigned i = 0; i < 4; i++) {
                putf32(1.5f * (float)i); putf32(-2.25f); putf32(1e6f + (float)i);
                putf32(0.0f); putf32(-1.0f); putf32(0.5f * (float)i);
                if (clr) fzgx_platform_gx_write_u32(0x11223300u + i);
                for (unsigned t = 0; t < nt; t++) { putf32(0.125f * (float)(t + 1)); putf32((float)i - 7.0f * (float)t); }
            }
            g_draws = 0;
            const uint64_t before = fzgx_dp_stats.f32_draws;
            run_fifo(gp);
            CHECK(g_draws == 1 && !gp->error && g_count == 4);
            CHECK(fzgx_dp_stats.f32_draws == before + 1);
            CHECK(g_v[3].pos[0] == 4.5f && g_v[3].pos[1] == -2.25f && g_v[3].pos[2] == 1e6f + 3.0f);
            CHECK(g_v[2].nrm[0] == 0.0f && g_v[2].nrm[1] == -1.0f && g_v[2].nrm[2] == 1.0f);
            if (clr) CHECK(g_v[1].clr[0][0] == 0x11 && g_v[1].clr[0][1] == 0x22 && g_v[1].clr[0][2] == 0x33 && g_v[1].clr[0][3] == 0x01);
            for (unsigned t = 0; t < nt; t++)
                CHECK(g_v[3].tex[t][0] == 0.125f * (float)(t + 1) && g_v[3].tex[t][1] == 3.0f - 7.0f * (float)t);
        }
    }
    /* Not this family, so the generic path: an RGB565 colour; a position of two components; a fourth coordinate set. */
    static const uint32_t other[3][4] = {
        { (1u << 9) | (1u << 11) | (1u << 13), 1u, 1u | (4u << 1) | (4u << 10) | (0u << 13) | (0u << 14) | (1u << 21) | (4u << 22), 0 },
        { (1u << 9) | (1u << 11), 1u, 0u | (4u << 1) | (4u << 10) | (1u << 21) | (4u << 22), 0 },
        { (1u << 9) | (1u << 11), 1u | (1u << 2) | (1u << 4) | (1u << 6), 1u | (4u << 1) | (4u << 10) | (1u << 21) | (4u << 22),
          1u | (4u << 1) | (1u << 9) | (4u << 10) | (1u << 18) | (4u << 19) },
    };
    for (unsigned k = 0; k < 3; k++) {
        cp(0x50, other[k][0]);
        cp(0x60, other[k][1]);
        cp(0x73, other[k][2]);
        cp(0x83, other[k][3]);
        run_fifo(gp);
        const unsigned size = fzgx_gp_vertex_size(gp, 3);
        fzgx_platform_gx_write_u8(0x90 | 3);
        fzgx_platform_gx_write_u16(3);
        for (unsigned i = 0; i < 3 * size; i++) fzgx_platform_gx_write_u8((uint8_t)(i * 7));
        g_draws = 0;
        const uint64_t before = fzgx_dp_stats.f32_draws;
        run_fifo(gp);
        CHECK(g_draws == 1 && !gp->error && g_count == 3 && fzgx_dp_stats.f32_draws == before);
    }
    fzgx_dp_format fmts[16];
    fzgx_dp_formats_take(fmts, 16);
    fzgx_dp dp;
    fzgx_dp_take(&dp);
    fzgx_dp_stats.on = 0;
}

/* The decode profile: off it counts nothing; on it counts the commands and the draws, a nested bucket is left
 * out of the BP time, and fzgx_dp_take restarts the counters. */
static void test_decode_profile(fzgx_gp *gp)
{
    g_cross = 0;
    size_t left;
    fzgx_gx_fifo_data(&left);                               /* the bad command the last test left behind */
    fzgx_gx_fifo_consume(left);
    gp->error = 0;
    gp->depth = 0;
    cp(0x50, (1u << 9));
    cp(0x60, 0);
    cp(0x70, 1u | (4u << 1));
    bp(0x45000002u);
    CHECK(run_fifo(gp) > 0);
    CHECK(fzgx_dp_stats.calls[FZGX_DP_BP] == 0 && fzgx_dp_stats.calls[FZGX_DP_CP] == 0 && fzgx_dp_stats.draws == 0);

    fzgx_dp_enable();
    CHECK(fzgx_dp_stats.on && fzgx_dp_stats.pair_ticks > 0 && fzgx_dp_stats.calls[FZGX_DP_CP] == 0);
    cp(0x50, (1u << 9));
    bp(0x45000003u);
    bp(0x45000004u);
    fzgx_platform_gx_write_u8(0x90);
    fzgx_platform_gx_write_u16(3);
    for (int i = 0; i < 9; i++) fzgx_platform_gx_write_f32((float)i);
    CHECK(run_fifo(gp) > 0);
    CHECK(fzgx_dp_stats.calls[FZGX_DP_CP] == 1 && fzgx_dp_stats.calls[FZGX_DP_BP] == 2);
    CHECK(fzgx_dp_stats.calls[FZGX_DP_FORMAT] == 1 && fzgx_dp_stats.calls[FZGX_DP_VERTEX] == 1);
    CHECK(fzgx_dp_stats.draws == 1 && fzgx_dp_stats.vin == 3);

    /* the format mix: the draw above is one record, "pos direct f32 x3", and taking it restarts the table */
    fzgx_dp_format fm[4];
    CHECK(fzgx_dp_formats_take(fm, 4) == 1);
    CHECK(fm[0].draws == 1 && fm[0].vertices == 3 && !fm[0].complex);
    CHECK(strcmp(fm[0].text, "pnmtx 0 texmtx 0x00; pos D f32x3") == 0);
    CHECK(fzgx_dp_formats_take(fm, 4) == 0);

    /* what a display copy runs inside a BP write is not counted twice */
    uint64_t t0 = fzgx_dp_begin(), n0 = fzgx_dp_stats.nested;
    uint64_t inner = fzgx_dp_begin();
    while (fzgx_dp_now() - inner < 20000) { /* a short busy wait: at least 20 us on the host clock */ }
    fzgx_dp_end_nested(FZGX_DP_WAIT, inner);
    uint64_t bp_before = fzgx_dp_stats.ticks[FZGX_DP_BP];
    fzgx_dp_end_bp(t0, n0);
    CHECK(fzgx_dp_stats.ticks[FZGX_DP_WAIT] >= 20000);
    CHECK(fzgx_dp_stats.ticks[FZGX_DP_BP] - bp_before < 10000);

    fzgx_dp taken;
    fzgx_dp_take(&taken);
    CHECK(taken.draws == 1 && taken.calls[FZGX_DP_BP] == 3);
    CHECK(fzgx_dp_stats.on && fzgx_dp_stats.draws == 0 && fzgx_dp_stats.calls[FZGX_DP_BP] == 0 &&
          fzgx_dp_stats.pair_ticks == taken.pair_ticks);
    fzgx_dp_stats.on = 0;
    g_cross = 1;
}

/* Display lists left as calls: the detector of lists rewritten between the call and the decoding, and the dl_copy_all switch. */
static uint8_t g_dl_mem[20480];
static const uint8_t *dl_test_resolve(uint32_t address, uint32_t size)
{
    return address == 0x80100000u && size <= sizeof g_dl_mem ? g_dl_mem : NULL;
}
static const uint8_t *dl_test_gp_resolve(void *user, uint32_t address, uint32_t size)
{
    (void)user;
    return dl_test_resolve(address, size);
}
static void call_list(void)
{
    fzgx_platform_gx_write_u8(0x40);
    fzgx_gx_fifo_note_address(g_dl_mem, 0x80100000u);
    fzgx_platform_gx_write_u32(0x80100000u);
    fzgx_platform_gx_write_u32(sizeof g_dl_mem);
}
static void drop_stream(fzgx_gp *gp)
{
    size_t left;
    fzgx_gx_fifo_data(&left);
    fzgx_gx_fifo_consume(left);
    gp->error = 0;
    gp->depth = 0;
}

static void test_dl_check(fzgx_gp *gp)
{
    unsigned chk, chg, unm, drp;
    char lines[2][240];
    memset(g_dl_mem, 0, sizeof g_dl_mem);               /* NOPs */
    gp->resolve = dl_test_gp_resolve;
    gp->dl_check = fzgx_gx_dl_check;
    fzgx_gx_fifo_set_resolver(dl_test_resolve);
    g_cross = 0;                                        /* run_fifo would decode the call twice: the second has no record */
    fzgx_gx_dl_take_check_stats(&chk, &chg, &unm, &drp);
    fzgx_gx_dl_take_reports(lines, 2);

    call_list();                                        /* 20 KB: left as a call (the stream holds the 9 bytes) */
    size_t len;
    fzgx_gx_fifo_data(&len);
    CHECK(len == 9);
    run_fifo(gp);
    fzgx_gx_dl_take_check_stats(&chk, &chg, &unm, &drp);
    CHECK(chk == 1 && chg == 0 && unm == 0 && drp == 0 && !gp->error);

    call_list();                                        /* the game rewrites a byte of the list after the call, before the decoder */
    g_dl_mem[9000] = 0x02;                              /* (an opcode the decoder rejects: the check comes before the decoding) */
    run_fifo(gp);
    fzgx_gx_dl_take_check_stats(&chk, &chg, &unm, &drp);
    CHECK(chk == 1 && chg == 1 && unm == 0);
    CHECK(fzgx_gx_dl_take_reports(lines, 2) == 1);
    CHECK(strstr(lines[0], "0x80100000") && strstr(lines[0], "1 of 20 blocks of 1024 bytes") && strstr(lines[0], "the first 8, the last 8"));
    drop_stream(gp);
    g_dl_mem[9000] = 0;

    fzgx_gx_fifo_set_resolver(NULL);                    /* no resolver: a call the decoder reaches has no record */
    call_list();
    run_fifo(gp);
    fzgx_gx_dl_take_check_stats(&chk, &chg, &unm, &drp);
    CHECK(chk == 0 && chg == 0 && unm == 1 && !gp->error);
    fzgx_gx_fifo_set_resolver(dl_test_resolve);

    fzgx_gx_fifo_copy_all(1);                           /* dl_copy_all: the 20 KB list is in the stream, no call */
    call_list();
    fzgx_gx_fifo_data(&len);
    CHECK(len == sizeof g_dl_mem);
    fzgx_gx_fifo_copy_all(0);
    drop_stream(gp);

    gp->resolve = NULL;
    gp->dl_check = NULL;
    fzgx_gx_fifo_set_resolver(NULL);
    g_cross = 1;
}

int main(void)
{
    fzgx_gp gp;
    fzgx_gp_init(&gp);
    gp.draw = on_draw;
    gp.bp_written = on_bp;
    test_registers(&gp);
    test_unchanged_writes(&gp);
    test_direct_draw(&gp);
    test_skip_draws(&gp);
    test_split_stream(&gp);
    test_indexed_and_formats(&gp);
    test_nbt(&gp);
    test_matrix_indices_and_xf_index(&gp);
    test_display_list(&gp);
    test_s16_path(&gp);
    test_f32_path(&gp);
    test_dl_check(&gp);
    test_decode_profile(&gp);
    CHECK(!fzgx_gx_fifo_overflowed());
    fzgx_gp_free(&gp);
    if (failures) {
        fprintf(stderr, "test_gx_gp: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_gx_gp: OK\n");
    return 0;
}
