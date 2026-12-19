/* The port's GX functions (gx_api.c) and its address map (gx_addr.c): API calls written through
 * the FIFO sink, decoded by gx_gp.c and recorded by gx_frame.c, then checked against what the
 * console's registers would hold; every recorded address must resolve to the caller's memory. */
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <dolphin/gx_platform.h>

#include "gx_addr.h"
#include "gx_api.h"
#include "gx_fifo.h"
#include "gx_frame.h"
#include "gx_texture.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); g_fail = 1; } } while (0)

/* The decomp's GX shadow state and the two GX library functions gx_api.c calls. */
static GXData g_gxdata;
GXData *const gx = &g_gxdata;
static int g_flushes, g_dirty_flushes;
void __GXFlushTextureState(void)
{
    g_flushes++;
    fzgx_platform_gx_write_u8(0x61);
    fzgx_platform_gx_write_u32(0x0F0000FFu);
}
void fn_8003458C(void)
{
    g_dirty_flushes++;
    if (gx->dirtyState & GX_DIRTY_SU_TEX) __GXSetSUTexRegs();
    gx->dirtyState = 0;
}

static GXTexRegion g_tex_regions[8];
static GXTlutRegion g_tlut_regions[20];
static GXTexRegion *tex_region(const GXTexObj *obj, GXTexMapID map)
{
    (void)obj;
    return &g_tex_regions[map];
}
static GXTlutRegion *tlut_region(u32 name) { return name < 20 ? &g_tlut_regions[name] : NULL; }

#define ARENA_SIZE (4u << 20)
static uint8_t *g_arena;
static fzgx_gp g_gp;
static fzgx_recorder g_rec;
static fzgx_frame g_frame;

static void cp(unsigned reg, uint32_t v)
{
    fzgx_platform_gx_write_u8(0x08);
    fzgx_platform_gx_write_u8((uint8_t)reg);
    fzgx_platform_gx_write_u32(v);
}

static void bp(unsigned reg, uint32_t v)
{
    fzgx_platform_gx_write_u8(0x61);
    fzgx_platform_gx_write_u32((uint32_t)reg << 24 | (v & 0xFFFFFF));
}

static void run(void)
{
    size_t len;
    const uint8_t *d = fzgx_gx_fifo_data(&len);
    size_t used = fzgx_gp_run(&g_gp, d, len);
    CHECK(used == len && !g_gp.error);
    fzgx_gx_fifo_consume(used);
}

/* One triangle drawn with TEV stage 0 reading `map`: the recorder then records that map. */
static const fzgx_fr_texture *draw_with_map(unsigned map)
{
    fzgx_frame_reset(&g_frame);
    bp(0x00, 0);                               /* one TEV stage, no indirect stage */
    bp(0x28, map | 1u << 6);                   /* stage 0: map, coordinate 0, enabled */
    cp(0x50, 1u << 9);                         /* position direct */
    cp(0x60, 0);
    cp(0x70, 1u | 4u << 1);                    /* xyz f32 */
    fzgx_platform_gx_write_u8(0x90);
    fzgx_platform_gx_write_u16(3);
    for (int i = 0; i < 9; i++) fzgx_platform_gx_write_f32((float)i);
    run();
    CHECK(g_frame.ns == 1 && g_frame.nc == 1);
    CHECK(g_frame.s[0].tex_used == 1u << map);
    return &g_frame.s[0].tex[map];
}

static uint32_t bp_of(unsigned base, unsigned map) { return g_gp.bp[base + (map < 4 ? map : 0x20 + map - 4)] & 0xFFFFFF; }

/* --- address map ----------------------------------------------------------------------------- */

/* The program's static memory (the NRO image) lies at a random host address: the GX address of what the GPU reads
 * from it (texture images, display lists) must not depend on where, or two machines store different words in the
 * game's texture objects. This models game_run.c's start of the map. */
static void startup(uint8_t *arena, uint8_t *image, size_t image_size)
{
    fzgx_gx_addr_clear();
    CHECK(fzgx_gx_addr_set_arena(arena, ARENA_SIZE) == 0);
    CHECK(fzgx_gx_addr_add(image, image_size) == 0);
}

static void test_static_layout(void)
{
    enum { IMAGE = 0x180000 };
    uint8_t *host = aligned_alloc(1u << 20, 4u << 20);
    uint8_t *heap = malloc(256);
    CHECK(host && heap);
    const size_t at[2] = {0x10000, 0xF0000}; /* two load addresses, not the same distance from a 1 MiB boundary */
    uint32_t got[2][3];
    for (int k = 0; k < 2; k++) {
        uint8_t *image = host + at[k];
        startup(g_arena, image, IMAGE);
        CHECK(fzgx_gx_addr(heap, 64) != 0); /* a block outside every region, mapped first */
        got[k][0] = fzgx_gx_addr(image + 0x100, 32);
        got[k][1] = fzgx_gx_addr(image + 0x120000, 32);
        got[k][2] = fzgx_gx_addr(image + IMAGE - 32, 32);
    }
    CHECK(memcmp(got[0], got[1], sizeof got[0]) == 0);
    CHECK(got[0][0] != 0 && got[0][1] == got[0][0] + (0x120000 - 0x100) && got[0][2] == got[0][0] + (IMAGE - 32 - 0x100));
    fzgx_gx_addr_clear();
    free(heap);
    free(host);
}

static void test_addr_map(void)
{
    static uint8_t stat_a[256] __attribute__((aligned(32))), stat_b[3 << 20];
    CHECK(fzgx_gx_addr_set_arena(g_arena + 8, ARENA_SIZE) == -1); /* not 32-byte aligned */
    CHECK(fzgx_gx_addr_set_arena(g_arena, ARENA_SIZE) == 0);
    CHECK(fzgx_gx_addr_set_arena(g_arena, ARENA_SIZE) == -1);     /* map not empty */

    /* the arena is physical 0: address = offset, both ways, any alignment kept */
    CHECK(fzgx_gx_addr(NULL, 4) == 0);
    CHECK(fzgx_gx_addr(g_arena + 0x1234, 16) == 0x1234);
    CHECK(fzgx_gx_addr(g_arena + ARENA_SIZE - 4, 4) == ARENA_SIZE - 4);
    CHECK(fzgx_gx_addr_host(0x1234, 16) == g_arena + 0x1234);
    CHECK(fzgx_gx_addr_host(ARENA_SIZE - 4, 4) == g_arena + ARENA_SIZE - 4);
    CHECK(fzgx_gx_addr_host(ARENA_SIZE - 4, 5) == NULL);         /* runs past the arena */
    CHECK(fzgx_gx_addr_host(ARENA_SIZE + 0x100, 0) == NULL);     /* the gap after it */
    uint32_t off;
    CHECK(fzgx_gx_addr_arena_offset(g_arena + 77, &off) && off == 77);
    CHECK(!fzgx_gx_addr_arena_offset(g_arena + ARENA_SIZE, &off));
    CHECK(fzgx_gx_addr_failures() == 0);
    CHECK(fzgx_gx_addr(g_arena + ARENA_SIZE - 4, 8) == 0);       /* crosses the arena's end */
    CHECK(fzgx_gx_addr_failures() == 1);

    /* CPU views: physical, cached, uncached; a null word stays null */
    CHECK(fzgx_gx_addr_cpu(0x1234) == g_arena + 0x1234);
    CHECK(fzgx_gx_addr_cpu(0x80001234u) == g_arena + 0x1234);
    CHECK(fzgx_gx_addr_cpu(0xC0001234u) == g_arena + 0x1234);
    CHECK(fzgx_gx_addr_cpu(0) == NULL);
    CHECK(fzgx_gx_addr_cpu(0x80000000u + ARENA_SIZE) == NULL);
    CHECK(fzgx_gx_addr_cpu(0xA0000000u) == NULL);               /* above 512 MiB of the cached view */

    /* static data: a region of its own above the arena, 64 KiB aligned, low 5 bits kept */
    uint32_t a = fzgx_gx_addr(stat_a + 3, 8);
    CHECK(a > ARENA_SIZE && a < 0x20000000u);
    CHECK((a & 31) == (((uintptr_t)stat_a + 3) & 31));
    CHECK(fzgx_gx_addr(stat_a + 3, 8) == a);                     /* same pointer, same address */
    CHECK(fzgx_gx_addr(stat_a, 1) == a - 3);                     /* same region */
    CHECK(fzgx_gx_addr_host(a, 8) == stat_a + 3);
    CHECK(fzgx_gx_addr_cpu(0x80000000u + a) == stat_a + 3);
    uint32_t b = fzgx_gx_addr(stat_b + (2 << 20), 4);            /* 2 MiB further: another span */
    CHECK(b != 0 && fzgx_gx_addr_host(b, 4) == stat_b + (2 << 20));
    CHECK(fzgx_gx_addr(stat_b + (2 << 20) + 100, 4) == b + 100); /* the span covers its neighbours */
    /* registered blocks may not overlap a region; the same block twice is fine */
    uint8_t *blk = malloc(8192);                                 /* heap memory outside the arena */
    CHECK(blk != NULL);
    uint8_t *blk_a = (uint8_t *)(((uintptr_t)blk + 31) & ~(uintptr_t)31);
    CHECK(fzgx_gx_addr_add(blk_a, 4096) == 0);
    CHECK(fzgx_gx_addr_add(blk_a, 4096) == 0);
    CHECK(fzgx_gx_addr_add(blk_a + 32, 64) == -1);
    uint32_t k = fzgx_gx_addr(blk_a, 4096);
    CHECK(k != 0 && (k & 0xFFFF) == 0);                          /* a registered block starts its region */
    CHECK(fzgx_gx_addr_host(k + 4095, 1) == blk_a + 4095);
    CHECK(fzgx_gx_addr(blk_a + 4095, 2) == 0);                   /* crosses the block's end */
    CHECK(k > b && b > a);                                       /* GX bases in creation order */
    /* a span made for a pointer just below the block stops at the block */
    uint32_t below = fzgx_gx_addr(blk_a - 64, 8);
    CHECK(below != 0 && fzgx_gx_addr_host(below, 8) == blk_a - 64);
    CHECK(fzgx_gx_addr_host(below + 64, 0) == NULL);
    CHECK(fzgx_gx_addr(blk_a - 8, 16) == 0);                      /* crosses into the block */
    CHECK(fzgx_gx_addr(blk_a, 4) == k);
    CHECK(fzgx_gx_addr_add(g_arena + 64, 64) == -1);             /* inside the arena */

    /* bounds: the region table fills up, and so does the GX space */
    fzgx_gx_addr_clear();
    CHECK(fzgx_gx_addr_failures() == 0 && fzgx_gx_addr_host(0x1234, 0) == NULL);
    uint8_t *fake = (uint8_t *)(uintptr_t)0x100000000000ull; /* never dereferenced */
    int added = 0;
    while (added < 300 && fzgx_gx_addr_add(fake + (size_t)added * 64, 32) == 0) added++;
    CHECK(added == 256);
    fzgx_gx_addr_clear();
    CHECK(fzgx_gx_addr_add(fake, 0x1FEF0000u) == 0);               /* from 1 MiB to 64 KiB short of 512 MiB */
    CHECK(fzgx_gx_addr_add(fake + (1ull << 32), 0x10000) == -1);  /* no GX space left */
    CHECK(fzgx_gx_addr(fake + (1ull << 33), 1) == 0 && fzgx_gx_addr_failures() == 1);
    fzgx_gx_addr_clear();
    CHECK(fzgx_gx_addr_set_arena(g_arena, ARENA_SIZE) == 0);
    free(blk);
}

/* Resolvers on two threads while this one maps new pointers: every resolve sees a complete map. */
static uint8_t g_conc[64][64] __attribute__((aligned(32)));
static uint32_t g_conc_addr[64];
static volatile int g_conc_mapped;
static void *resolver(void *arg)
{
    (void)arg;
    int bad = 0;
    for (int round = 0; round < 2000; round++) {
        int n = __atomic_load_n(&g_conc_mapped, __ATOMIC_ACQUIRE);
        for (int i = 0; i < n; i++) {
            if (fzgx_gx_addr_host(__atomic_load_n(&g_conc_addr[i], __ATOMIC_RELAXED), 64) != g_conc[i]) bad = 1;
            if (fzgx_gx_addr_host(0x100, 4) != g_arena + 0x100) bad = 1;
        }
    }
    return bad ? (void *)1 : NULL;
}

static void test_addr_threads(void)
{
    static uint8_t far_data[64 << 20]; /* static data far apart: several spans */
    pthread_t t[2];
    for (int i = 0; i < 2; i++) pthread_create(&t[i], NULL, resolver, NULL);
    for (int i = 0; i < 64; i++) {
        uint32_t a = fzgx_gx_addr(g_conc[i], 64);
        uint32_t f = fzgx_gx_addr(far_data + (size_t)i * (1 << 20), 4);
        CHECK(f != 0);
        __atomic_store_n(&g_conc_addr[i], a, __ATOMIC_RELAXED);
        __atomic_store_n(&g_conc_mapped, i + 1, __ATOMIC_RELEASE);
    }
    for (int i = 0; i < 2; i++) {
        void *r;
        pthread_join(t[i], &r);
        CHECK(r == NULL);
    }
}

/* --- texture objects -------------------------------------------------------------------------- */

static void test_texture_objects(void)
{
    uint8_t *img = g_arena + 0x10000;
    for (int i = 0; i < 64 * 32 * 2; i++) img[i] = (uint8_t)(i * 7);
    GXTexObj obj;
    memset(&obj, 0xA5, sizeof obj);
    CHECK(sizeof obj == 32);
    GXInitTexObj(&obj, img, 64, 32, (GXTexFmt)4 /* RGB565 */, 1 /* repeat */, 2 /* mirror */, 0);
    GXInitTexObjLOD(&obj, GX_LIN_MIP_NEAR, GX_NEAR, 1.5f, 7.25f, -1.25f, 1, 0, GX_ANISO_4);
    CHECK(GXGetTexObjWidth(&obj) == 64 && GXGetTexObjHeight(&obj) == 32 && fn_80036104(&obj) == 4);
    CHECK(fn_800360D8(&obj) == img);

    /* the getter the game reads the image back with, then adds 0x80000000 (screen_effect_b.c) */
    u32 image, fmt, ws, wt;
    u16 w, h;
    u8 mip;
    fn_80036070(&obj, &image, &w, &h, &fmt, &ws, &wt, &mip);
    CHECK(image == 0x10000 && w == 64 && h == 32 && fmt == 4 && ws == 1 && wt == 2 && mip == 0);
    CHECK(fzgx_gx_addr_cpu(image + 0x80000000u) == img);

    GXLoadTexObj(&obj, GX_TEXMAP5);
    CHECK(gx->tImage0[5] == obj.texture_size && gx->tMode0[5] == obj.texture_filter);
    CHECK(gx->dirtyState & GX_DIRTY_SU_TEX);
    gx->dirtyState = 0;
    const fzgx_fr_texture *t = draw_with_map(5);
    CHECK(t->format == 4 && t->width == 64 && t->height == 32);
    CHECK(t->wrap_s == 1 && t->wrap_t == 2);
    CHECK(t->mag_linear == 0 && t->min_filter == 5); /* GX_LIN_MIP_NEAR: linear, nearest level */
    CHECK(t->address == 0x10000);
    CHECK(fzgx_gx_addr_resolve(NULL, t->address, (uint32_t)fzgx_tex_size(t->format, t->width, t->height)) == img);
    /* LOD state, as the console's registers hold it */
    uint32_t mode0 = bp_of(0x80, 5), mode1 = bp_of(0x84, 5);
    CHECK((mode1 & 0xFF) == 24 && (mode1 >> 8 & 0xFF) == 116);  /* 1.5 and 7.25 in 1/16 */
    CHECK((mode0 >> 9 & 0xFF) == 0xD8);                        /* -1.25 in s2.5 */
    CHECK((mode0 >> 8 & 1) == 1);                              /* no edge LOD: diagonal LOD */
    CHECK((mode0 >> 19 & 3) == 2 && (mode0 >> 21 & 1) == 1);   /* anisotropy 4, bias clamp */
    CHECK(bp_of(0x8C, 5) == g_tex_regions[5].tmem_even && bp_of(0x90, 5) == g_tex_regions[5].tmem_odd);

    /* bias clamping, every filter's encoding, edge LOD */
    static const u8 hw[6] = {0, 4, 1, 5, 2, 6};
    for (int f = 0; f < 6; f++) {
        GXInitTexObjLOD(&obj, (GXTexFilter)f, GX_LINEAR, 0, 0, 9.0f, 0, 1, GX_ANISO_1);
        CHECK((obj.texture_filter >> 5 & 7) == hw[f] && (obj.texture_filter >> 4 & 1) == 1);
        CHECK((obj.texture_filter >> 9 & 0xFF) == 127 && (obj.texture_filter >> 8 & 1) == 0); /* 3.99 */
    }
    GXInitTexObjLOD(&obj, GX_NEAR, GX_NEAR, -3, 12, -9, 0, 0, GX_ANISO_1);
    CHECK((obj.texture_lod & 0xFFFF) == (160u << 8) && (obj.texture_filter >> 9 & 0xFF) == 0x80);

    /* mipmapped: trilinear and the maximum LOD of the largest side; palette formats stay
     * on the nearest level */
    GXInitTexObj(&obj, img, 128, 32, (GXTexFmt)14, 0, 0, 1);
    CHECK((obj.texture_filter >> 5 & 7) == 6 && (obj.texture_lod >> 8 & 0xFF) == 7 * 16);
    CHECK(obj.texture_filter >> 4 & 1);
    GXInitTexObj(&obj, img, 16, 16, (GXTexFmt)9, 0, 0, 1);
    CHECK((obj.texture_filter >> 5 & 7) == 5 && (obj.texture_lod >> 8 & 0xFF) == 4 * 16);
    GXInitTexObj(&obj, img, 16, 16, (GXTexFmt)1, 0, 0, 0);
    CHECK((obj.texture_filter >> 5 & 7) == 4 && obj.texture_lod == 0);

    /* GXInitTexObjData moves the image; a NULL image has no address */
    fn_80036058(&obj, g_arena + 0x20020);
    CHECK(obj.texture_address == 0x20020 >> 5 && fn_800360D8(&obj) == g_arena + 0x20020);
    GXInitTexObj(&obj, NULL, 8, 8, (GXTexFmt)1, 0, 0, 0);
    CHECK(obj.texture_address == 0);

    /* an image in static data, read back through the cached view as well */
    static uint8_t stat_img[32 * 32 * 2] __attribute__((aligned(32)));
    GXInitTexObj(&obj, stat_img, 32, 32, (GXTexFmt)5, 0, 0, 0);
    fn_80036070(&obj, &image, &w, &h, &fmt, &ws, &wt, &mip);
    CHECK(image > ARENA_SIZE && fn_800360D8(&obj) == stat_img);
    CHECK(fzgx_gx_addr_cpu(image + 0x80000000u) == stat_img);
    GXLoadTexObj(&obj, GX_TEXMAP0);
    t = draw_with_map(0);
    CHECK(t->address == image && t->format == 5 && t->wrap_s == 0 && t->min_filter == 4 && t->mag_linear == 1);
    CHECK(fzgx_gx_addr_resolve(NULL, t->address, sizeof stat_img) == stat_img);
}

static void test_buffer_sizes(void)
{
    /* texture formats against the decoder's own sizes, sizes that are not whole tiles included */
    static const unsigned fmts[] = {0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 14};
    for (size_t i = 0; i < sizeof fmts / sizeof fmts[0]; i++)
        for (unsigned w = 1; w < 40; w += 7)
            for (unsigned h = 1; h < 40; h += 5)
                CHECK(GXGetTexBufferSize((u16)w, (u16)h, fmts[i], 0, 0) == fzgx_tex_size(fmts[i], w, h));
    CHECK(GXGetTexBufferSize(64, 64, 0x16, 0, 0) == 64 * 64 * 4);   /* Z24X8 */
    CHECK(GXGetTexBufferSize(64, 64, 0x2A, 0, 0) == 64 * 64);       /* copy B8 */
    CHECK(GXGetTexBufferSize(64, 64, 0x2B, 0, 0) == 64 * 64 * 2);   /* copy RG8 */
    CHECK(GXGetTexBufferSize(64, 64, 0x30, 0, 0) == 64 * 64 / 2);   /* copy Z4 */
    CHECK(GXGetTexBufferSize(64, 64, 0x26, 0, 0) == 0);             /* no texture format */
    /* mip chains: 64x64 RGBA8 down to 1x1 is 7 levels; asking for more stops at 1x1; tiles round up */
    CHECK(GXGetTexBufferSize(64, 64, 6, 1, 7) == 16384 + 4096 + 1024 + 256 + 64 + 64 + 64);
    CHECK(GXGetTexBufferSize(64, 64, 6, 1, 11) == GXGetTexBufferSize(64, 64, 6, 1, 7));
    CHECK(GXGetTexBufferSize(64, 64, 6, 1, 2) == 16384 + 4096);
    CHECK(GXGetTexBufferSize(64, 64, 6, 2, 7) == 16384);             /* mipmap only when 1 */
    u32 cols, rows, cmp;
    __GetImageTileCount(6, 9, 4, &cols, &rows, &cmp);
    CHECK(cols == 3 && rows == 1 && cmp == 2);
    __GetImageTileCount(0, 0, 9, &cols, &rows, &cmp);
    CHECK(cols == 1 && rows == 2 && cmp == 1);
}

/* --- palettes, TMEM, invalidation ------------------------------------------------------------- */

static void test_palettes(void)
{
    uint8_t *pal = g_arena + 0x30000, *img = g_arena + 0x31000;
    GXTlutObj tlut;
    GXInitTlutObj(&tlut, pal, 2 /* RGB5A3 */, 256);
    CHECK(tlut.numEntries == 256 && (tlut.address & 0xFFFFFF) == 0x30000 >> 5 && tlut.address >> 24 == 0x64);
    GXLoadTlut(&tlut, 3);
    GXTexObj obj;
    GXInitTexObjCI(&obj, img, 16, 8, (GXTexFmt)9 /* C8 */, 0, 0, 0, 3);
    GXLoadTexObj(&obj, GX_TEXMAP1);
    const fzgx_fr_texture *t = draw_with_map(1);
    CHECK(t->format == 9 && t->address == 0x31000);
    CHECK(t->tlut_address == 0x30000 && t->tlut_format == 2 && t->tlut_entries == 256);
    CHECK(fzgx_gx_addr_resolve(NULL, t->tlut_address, t->tlut_entries * 2u) == pal);
    CHECK((bp_of(0x98, 1) & 0x3FF) == (0xC0000u + 3 * 0x2000u - 0x80000u) >> 9);
    /* a big palette region (1024 entries); a texture without palette loads none */
    GXInitTlutObj(&tlut, pal + 0x800, 1, 1024);
    GXLoadTlut(&tlut, 17);
    GXInitTexObjCI(&obj, img, 16, 8, (GXTexFmt)10, 0, 0, 0, 17);
    GXLoadTexObj(&obj, GX_TEXMAP6);
    t = draw_with_map(6);
    CHECK(t->tlut_address == 0x30800 && t->tlut_entries == 1024 && t->tlut_format == 1);
    g_gp.bp[0x9A] = 0x9A123456;
    GXInitTexObj(&obj, img, 16, 8, (GXTexFmt)9, 0, 0, 0);
    GXLoadTexObj(&obj, GX_TEXMAP2);
    run();
    CHECK(g_gp.bp[0x9A] == 0x9A123456);
}

static void test_tmem(void)
{
    __GXSetTmemConfig(0);
    run();
    CHECK(bp_of(0x8C, 0) == 0x0D8000 && bp_of(0x90, 0) == 0x0DC000);
    CHECK(bp_of(0x8C, 1) == 0x0D8400 && bp_of(0x90, 7) == 0x0DDC00);
    __GXSetTmemConfig(1);
    run();
    CHECK(bp_of(0x8C, 1) == 0x0D8800 && bp_of(0x90, 7) == 0x0DF800);
    GXTexRegion r;
    GXInitTexCacheRegion(&r, 0, 0x8000, 1, 0x88000, 3);
    CHECK(r.tmem_even == (0x400u | 4u << 15 | 4u << 18) && r.tmem_odd == 0x4400u && r.is_32bit == 1);
    GXInitTexCacheRegion(&r, 1, 0, 2, 0x80000, 0);
    CHECK(r.tmem_even == (5u << 15 | 5u << 18) && r.tmem_odd == (0x4000u | 3u << 15 | 3u << 18) && r.enable == 1);
    GXTlutRegion tr;
    GXInitTlutRegion(&tr, 0xE0000 + 0x8000, 64);
    CHECK(tr.unk0 == (0x65000000u | 0x340u | 64u << 10));
    CHECK(GXSetTexRegionCallback(tex_region) == tex_region && GXSetTlutRegionCallback(tlut_region) == tlut_region);
}

static void test_invalidate(void)
{
    fzgx_frame_reset(&g_frame);
    g_flushes = 0;
    GXInvalidateTexAll();
    run();
    CHECK(g_frame.tex_invalidated && g_flushes == 2);
    CHECK((g_gp.bp[0x66] & 0xFFFFFF) == 0x001100);
    fzgx_frame_reset(&g_frame);
    CHECK(!g_frame.tex_invalidated);
}

/* Texture coordinate scales: the map's size minus one and the repeat bias, per coordinate. */
static void test_su_scales(void)
{
    gx->tcsManEnab = 0;
    gx->genMode = 1u << 10 | 1u << 16;   /* two TEV stages, one indirect stage */
    gx->tref[0] = 3u | 1u << 3 | 1u << 6 | 6u << 12 | 2u << 15;   /* stage 0: map 3 coord 1, stage 1: map 6 coord 2 */
    gx->texmapId[0] = 3;
    gx->texmapId[1] = 6 | 0x100;
    gx->tevTcEnab = 3;
    gx->iref = 6u | 4u << 3;              /* indirect stage 0: map 6, coordinate 4 */
    gx->tImage0[3] = 63u | 31u << 10;
    gx->tMode0[3] = 1u | 0u << 2;         /* s repeats */
    gx->tImage0[6] = 15u | 7u << 10;
    gx->tMode0[6] = 2u | 1u << 2;         /* t repeats */
    __GXSetSUTexRegs();
    run();
    CHECK((g_gp.bp[0x32] & 0xFFFFFF) == (63u | 1u << 16) && (g_gp.bp[0x33] & 0xFFFFFF) == 31u);
    CHECK((g_gp.bp[0x34] & 0xFFFFFF) == 15u && (g_gp.bp[0x35] & 0xFFFFFF) == (7u | 1u << 16));
    CHECK((g_gp.bp[0x38] & 0xFFFFFF) == 15u && (g_gp.bp[0x39] & 0xFFFFFF) == (7u | 1u << 16));
    /* a manual scale, a stage without coordinate, or tcsManEnab 0xFF leave the registers alone */
    g_gp.bp[0x34] = g_gp.bp[0x38] = g_gp.bp[0x32] = 0;
    gx->tcsManEnab = 1u << 2;
    gx->tevTcEnab = 1;
    gx->iref = 6u | 2u << 3;
    __GXSetSUTexRegs();
    run();
    CHECK(g_gp.bp[0x32] != 0 && g_gp.bp[0x34] == 0 && g_gp.bp[0x38] == 0);
    g_gp.bp[0x32] = 0;
    gx->tcsManEnab = 0xFF;
    __GXSetSUTexRegs();
    run();
    CHECK(g_gp.bp[0x32] == 0);
    gx->tcsManEnab = 0;
    gx->genMode = 0;
    gx->tevTcEnab = 0;
    gx->iref = 0;
}

/* --- display lists and arrays ----------------------------------------------------------------- */

static void test_display_lists(void)
{
    uint8_t *list = g_arena + 0x40000;
    GXTexObj obj;
    GXInitTexObj(&obj, g_arena + 0x41000, 8, 8, (GXTexFmt)1, 0, 0, 0);
    gx->dlSaveContext = 1;
    gx->dirtyState = GX_DIRTY_SU_TEX;
    gx->tImage0[4] = 0x1234;
    gx->cpEnable = 7;
    g_dirty_flushes = 0;
    size_t before;
    fzgx_gx_fifo_data(&before);
    fn_8003887C(list, 64);
    CHECK(g_dirty_flushes == 1 && gx->inDispList == 1);
    GXLoadTexObj(&obj, GX_TEXMAP4);                      /* 6 BP writes, 30 bytes, into the list */
    gx->cpEnable = 9;                                    /* changed meanwhile: kept */
    u32 n = fn_80038944();
    CHECK(n == 32 && list[30] == 0 && list[31] == 0);    /* padded to the 32-byte burst */
    CHECK(gx->tImage0[4] == 0x1234 && gx->cpEnable == 9 && gx->inDispList == 0);
    size_t after;
    fzgx_gx_fifo_data(&after);
    CHECK(after == before);                              /* nothing went to the stream */
    CHECK(list[0] == 0x61 && list[1] == 0xA0);           /* TX_SETMODE0 of map 4 */

    GXCallDisplayList(list, n);
    run();
    CHECK(bp_of(0x94, 4) == 0x41000 >> 5 && bp_of(0x88, 4) == (7u | 7u << 10 | 1u << 20));

    /* The game reuses a list's memory while the decoder is still behind (the decode thread runs up to a
     * frame late): the call took the list's bytes, so the decoder sees what the list held at the call. */
    GXTexObj obj2;
    GXInitTexObj(&obj2, g_arena + 0x42000, 8, 8, (GXTexFmt)1, 0, 0, 0);
    fn_8003887C(list, 64);
    GXLoadTexObj(&obj2, GX_TEXMAP4);
    u32 n2 = fn_80038944();
    CHECK(n2 == 32);
    GXCallDisplayList(list, n2);
    memset(list, 0xA5, 64);                              /* noise, as the game's next frame writes */
    run();
    CHECK(bp_of(0x94, 4) == 0x42000 >> 5);

    /* The game's own display code (fn_80078344 of avdisp_mat.c) writes the command itself, a 0x40 byte, the list's GX address
     * from FZGX_GX_POINTER and the size: the stream is recognised there too. */
    GXTexObj obj3;
    GXInitTexObj(&obj3, g_arena + 0x43000, 8, 8, (GXTexFmt)1, 0, 0, 0);
    fn_8003887C(list, 64);
    GXLoadTexObj(&obj3, GX_TEXMAP4);
    u32 n3 = fn_80038944();
    CHECK(n3 == 32);
    fzgx_platform_gx_write_u8(0x40);
    fzgx_platform_gx_write_u32(fzgx_platform_gx_address(list));
    fzgx_platform_gx_write_u32(n3);
    memset(list, 0x5A, 64);
    run();
    CHECK(bp_of(0x94, 4) == 0x43000 >> 5);
    /* a 0x40 data byte followed by an address that is not a list call is left alone */
    size_t len_before;
    fzgx_gx_fifo_data(&len_before);
    fzgx_platform_gx_write_u8(0x40);
    fzgx_platform_gx_write_u8(0x00);
    (void)fzgx_platform_gx_address(list);
    fzgx_platform_gx_write_u8(0x00);
    size_t len_after;
    fzgx_gx_fifo_data(&len_after);
    CHECK(len_after == len_before + 3);
    fzgx_gx_fifo_consume(len_after);

    /* overflow: 0, as the SDK's GXEndDisplayList */
    fn_8003887C(list, 16);
    GXLoadTexObj(&obj, GX_TEXMAP4);
    CHECK(fn_80038944() == 0);
    /* without a saved context the shadow state keeps the list's changes */
    gx->dlSaveContext = 0;
    fn_8003887C(list, 64);
    GXLoadTexObj(&obj, GX_TEXMAP4);
    CHECK(fn_80038944() == 32 && gx->tImage0[4] == obj.texture_size);
    gx->dirtyState = 0;
}

static void test_arrays(void)
{
    /* GXSetArray's stream: CP 0xA0 + slot the GX address, 0xB0 + slot the stride */
    float *pos = (float *)(g_arena + 0x50000);
    for (int i = 0; i < 12; i++) pos[i] = 0;
    uint8_t *p = (uint8_t *)pos + 16 * 2;              /* entry 2, big-endian floats */
    const float v[3] = {1.5f, -2.0f, 8.0f};
    for (int k = 0; k < 3; k++) {
        uint32_t u;
        memcpy(&u, &v[k], 4);
        p[4 * k] = (uint8_t)(u >> 24); p[4 * k + 1] = (uint8_t)(u >> 16);
        p[4 * k + 2] = (uint8_t)(u >> 8); p[4 * k + 3] = (uint8_t)u;
    }
    cp(0xA0, fzgx_gx_addr(pos, 48));
    cp(0xB0, 16);
    cp(0x50, 2u << 9);                                 /* position index8 */
    cp(0x70, 1u | 4u << 1);
    fzgx_frame_reset(&g_frame);
    fzgx_platform_gx_write_u8(0xB8);                   /* one point */
    fzgx_platform_gx_write_u16(1);
    fzgx_platform_gx_write_u8(2);
    run();
    CHECK(g_gp.array_base[0] == (const uint8_t *)pos && g_gp.array_stride[0] == 16);
    CHECK(g_frame.nc == 1 && g_frame.nv == 1);
    CHECK(g_frame.nv == 1 && fabsf(g_frame.v[0].pos[0] - 1.5f) < 1e-6f && fabsf(g_frame.v[0].pos[2] - 8.0f) < 1e-6f);
    cp(0xA0, 0x1FFF0000u);                             /* nothing there: the array is missing */
    fzgx_platform_gx_write_u8(0xB8);
    fzgx_platform_gx_write_u16(1);
    fzgx_platform_gx_write_u8(0);
    size_t len;
    const uint8_t *d = fzgx_gx_fifo_data(&len);
    fzgx_gx_fifo_consume(fzgx_gp_run(&g_gp, d, len));
    CHECK(g_gp.error == FZGX_GP_ERR_ARRAY && g_gp.error_detail == 0 && g_gp.array_base[0] == NULL);
    g_gp.error = 0;
    fzgx_gx_fifo_consume(len);
    /* An unknown command byte stops decoding with the byte as detail; the first error is kept. */
    static const uint8_t bad[] = {0x00, 0x07, 0xFF};
    CHECK(fzgx_gp_run(&g_gp, bad, sizeof bad) == 1);
    CHECK(g_gp.error == FZGX_GP_ERR_OPCODE && g_gp.error_detail == 0x07);
    CHECK(g_gp.error_depth == 0 && g_gp.error_pos == 1 && g_gp.error_bytes[0] == 0x07 && g_gp.error_bytes[1] == 0xFF);
    CHECK(fzgx_gp_run(&g_gp, bad + 2, 1) == 0 && g_gp.error_detail == 0x07);
    /* A display list the address map does not know. */
    g_gp.error = 0;
    static const uint8_t call[] = {0x40, 0x1F, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20};
    CHECK(fzgx_gp_run(&g_gp, call, sizeof call) == 0);
    CHECK(g_gp.error == FZGX_GP_ERR_DISPLAY_LIST && g_gp.error_detail == 0x1FFF0000u && g_gp.error_size == 0x20);
    g_gp.error = 0;
}

/* --- platform hooks of dolphin/gx_platform.h (gx_platform.c) ----------------------------------- */

/* Defined pointer-wide by the decomp's data units, which this test does not link. */
uptr __cpReg, __peReg, __piReg, __memReg;

static void test_platform_hooks(void)
{
    CHECK(fzgx_platform_gx_address(g_arena + 0x1240) == 0x1240); /* the arena is physical 0 */
    CHECK(fzgx_platform_gx_address(g_arena + 0x1240) == fzgx_gx_addr(g_arena + 0x1240, 1));
    CHECK(fzgx_platform_gx_address(NULL) == 0);
    CHECK(fzgx_platform_gx_pointer(0x1240) == g_arena + 0x1240); /* and back */
    CHECK(fzgx_platform_gx_pointer(fzgx_platform_gx_address(g_arena + 0x77)) == g_arena + 0x77);

    fzgx_platform_gx_map_registers();
    uptr bases[4] = { __cpReg, __peReg, __piReg, __memReg };
    for (int i = 0; i < 4; i++) {
        CHECK(bases[i] != 0 && (bases[i] & 1) == 0);
        for (int j = 0; j < i; j++) CHECK(bases[i] != bases[j]);
    }
    /* what GXInit writes through a base reads back, and a second init clears it */
    *(volatile u16 *)(__cpReg + 2) = 3;
    *(volatile u16 *)(__memReg + 0x50) = 0x1234;
    CHECK(*(volatile u16 *)(__cpReg + 2) == 3 && *(volatile u16 *)(__memReg + 0x50) == 0x1234);
    fzgx_platform_gx_map_registers();
    CHECK(*(volatile u16 *)(__cpReg + 2) == 0 && *(volatile u16 *)(__memReg + 0x50) == 0);
    /* the FIFO is always drained: GXGetGPStatus reports underflow, read idle and command idle */
    CHECK(*(volatile u16 *)__cpReg == 0x000E);
    fzgx_platform_gx_init_write_gather();
}

int main(void)
{
    g_arena = aligned_alloc(32, ARENA_SIZE);
    if (!g_arena) return 1;
    memset(g_arena, 0, ARENA_SIZE);
    test_addr_map();
    test_addr_threads();

    fzgx_gp_init(&g_gp);
    fzgx_recorder_init(&g_rec, &g_gp, &g_frame, NULL, NULL);
    g_gp.resolve = fzgx_gx_addr_resolve;
    GXSetTexRegionCallback(tex_region);
    GXSetTlutRegionCallback(tlut_region);
    for (unsigned n = 0; n < 8; n++)
        GXInitTexCacheRegion(&g_tex_regions[n], 0, n << 15, 0, (n << 15) + 0x80000, 0);
    for (unsigned n = 0; n < 16; n++) GXInitTlutRegion(&g_tlut_regions[n], 0xC0000 + (n << 13), 16);
    for (unsigned n = 0; n < 4; n++) GXInitTlutRegion(&g_tlut_regions[16 + n], 0xE0000 + (n << 15), 64);

    test_texture_objects();
    test_buffer_sizes();
    test_palettes();
    test_tmem();
    test_invalidate();
    test_su_scales();
    test_display_lists();
    test_arrays();
    test_platform_hooks();
    CHECK(!fzgx_gx_fifo_overflowed());
    test_static_layout();

    fzgx_gp_free(&g_gp);
    fzgx_frame_free(&g_frame);
    free(g_arena);
    if (g_fail) return 1;
    puts("test_gx_api: OK");
    return 0;
}
