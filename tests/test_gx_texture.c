/* Host tests for the GameCube texture decoder (src/platform/gx/gx_texture.c). Each format is
 * checked against an independent encoder: a random image representable in the format is tiled
 * as the console stores it, then decoded back. */
#include "gx_texture.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static uint32_t rng = 0xC0FFEEu;
static unsigned rnd(unsigned n) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng % n; }

typedef struct { unsigned tw, th, bpp; } tiling;

static tiling tiles_of(unsigned f)
{
    switch (f) {
    case FZGX_TF_I4: case FZGX_TF_C4: case FZGX_TF_CMPR: return (tiling){ 8, 8, 4 };
    case FZGX_TF_I8: case FZGX_TF_IA4: case FZGX_TF_C8: return (tiling){ 8, 4, 8 };
    case FZGX_TF_RGBA8: return (tiling){ 4, 4, 32 };
    default: return (tiling){ 4, 4, 16 };
    }
}

/* Writes texel value v (bpp bits) for image texel (x, y) into the tiled buffer. Texels outside
 * the image are left as they are (zero). */
static void store(uint8_t *dst, unsigned f, unsigned width, unsigned x, unsigned y, uint32_t v)
{
    tiling t = tiles_of(f);
    unsigned cols = (width + t.tw - 1) / t.tw;
    size_t tile_bytes = (size_t)t.tw * t.th * t.bpp / 8;
    uint8_t *tile = dst + ((size_t)(y / t.th) * cols + x / t.tw) * tile_bytes;
    unsigned i = (y % t.th) * t.tw + x % t.tw;
    switch (t.bpp) {
    case 4: tile[i / 2] |= (uint8_t)((v & 0xF) << ((i & 1) ? 0 : 4)); break;
    case 8: tile[i] = (uint8_t)v; break;
    case 16: tile[2 * i] = (uint8_t)(v >> 8); tile[2 * i + 1] = (uint8_t)v; break;
    default: /* RGBA8: v = 0xAARRGGBB */
        tile[2 * i] = (uint8_t)(v >> 24); tile[2 * i + 1] = (uint8_t)(v >> 16);
        tile[32 + 2 * i] = (uint8_t)(v >> 8); tile[32 + 2 * i + 1] = (uint8_t)v;
        break;
    }
}

/* The hardware widens a component by repeating its high bits below it (not by rounded scaling,
 * which differs by one for some 5- and 6-bit values). Written bit by bit here, independently of
 * the decoder's shifts. */
static uint8_t widen(unsigned v, unsigned bits)
{
    unsigned out = 0, filled = 0;
    while (filled < 8) {
        unsigned take = bits < 8 - filled ? bits : 8 - filled;
        out = (out << take) | (v >> (bits - take));
        filled += take;
    }
    return (uint8_t)out;
}
static uint8_t e4(unsigned v) { return widen(v, 4); }
static uint8_t e5(unsigned v) { return widen(v, 5); }
static uint8_t e6(unsigned v) { return widen(v, 6); }
static uint8_t e3(unsigned v) { return widen(v, 3); }

/* Expected RGBA for a raw texel of a non-indexed format, from the format's definition. */
static void expect(unsigned f, uint32_t v, uint8_t px[4])
{
    switch (f) {
    case FZGX_TF_I4: px[0] = px[1] = px[2] = px[3] = e4(v); break;
    case FZGX_TF_I8: px[0] = px[1] = px[2] = px[3] = (uint8_t)v; break;
    case FZGX_TF_IA4: px[0] = px[1] = px[2] = e4(v & 0xF); px[3] = e4(v >> 4); break;
    case FZGX_TF_IA8: px[0] = px[1] = px[2] = (uint8_t)v; px[3] = (uint8_t)(v >> 8); break;
    case FZGX_TF_RGB565: px[0] = e5(v >> 11); px[1] = e6((v >> 5) & 63); px[2] = e5(v & 31); px[3] = 255; break;
    case FZGX_TF_RGB5A3:
        if (v & 0x8000) { px[0] = e5((v >> 10) & 31); px[1] = e5((v >> 5) & 31); px[2] = e5(v & 31); px[3] = 255; }
        else { px[0] = e4((v >> 8) & 15); px[1] = e4((v >> 4) & 15); px[2] = e4(v & 15); px[3] = e3((v >> 12) & 7); }
        break;
    default: px[0] = (uint8_t)(v >> 16); px[1] = (uint8_t)(v >> 8); px[2] = (uint8_t)v; px[3] = (uint8_t)(v >> 24); break;
    }
}

static void test_direct(unsigned f, unsigned w, unsigned h)
{
    size_t n = fzgx_tex_size(f, w, h);
    uint8_t *src = calloc(1, n), *out = malloc((size_t)w * h * 4);
    uint32_t *raw = malloc(sizeof *raw * w * h);
    tiling t = tiles_of(f);
    uint32_t mask = t.bpp == 32 ? 0xFFFFFFFFu : (1u << t.bpp) - 1;
    for (unsigned y = 0; y < h; y++)
        for (unsigned x = 0; x < w; x++) {
            uint32_t v = (rnd(0x10000) << 16 | rnd(0x10000)) & mask;
            raw[y * w + x] = v;
            store(src, f, w, x, y, v);
        }
    CHECK(fzgx_tex_decode(out, src, f, w, h, NULL, 0) == 0);
    int bad = 0;
    for (unsigned i = 0; i < w * h && !bad; i++) {
        uint8_t px[4];
        expect(f, raw[i], px);
        if (memcmp(out + 4 * i, px, 4)) {
            fprintf(stderr, "format %u %ux%u texel %u: got %02x%02x%02x%02x want %02x%02x%02x%02x\n", f, w, h, i,
                    out[4 * i], out[4 * i + 1], out[4 * i + 2], out[4 * i + 3], px[0], px[1], px[2], px[3]);
            bad = 1;
            failures++;
        }
    }
    free(src); free(out); free(raw);
}

static void test_indexed(unsigned f, unsigned tlfmt, unsigned w, unsigned h)
{
    uint8_t tlut[2 * 16384];
    for (size_t i = 0; i < sizeof tlut; i++) tlut[i] = (uint8_t)rnd(256);
    size_t n = fzgx_tex_size(f, w, h);
    uint8_t *src = calloc(1, n), *out = malloc((size_t)w * h * 4);
    unsigned *idx = malloc(sizeof *idx * w * h);
    unsigned range = f == FZGX_TF_C4 ? 16 : f == FZGX_TF_C8 ? 256 : 16384;
    for (unsigned y = 0; y < h; y++)
        for (unsigned x = 0; x < w; x++) {
            unsigned v = rnd(range);
            idx[y * w + x] = v;
            /* C14X2 keeps the index in the low 14 bits; the top two are ignored. */
            store(src, f, w, x, y, f == FZGX_TF_C14X2 ? (v | (rnd(4) << 14)) : v);
        }
    CHECK(fzgx_tex_decode(out, src, f, w, h, tlut, tlfmt) == 0);
    unsigned df = tlfmt == FZGX_TL_IA8 ? FZGX_TF_IA8 : tlfmt == FZGX_TL_RGB565 ? FZGX_TF_RGB565 : FZGX_TF_RGB5A3;
    for (unsigned i = 0; i < w * h; i++) {
        uint8_t px[4];
        expect(df, (uint32_t)(tlut[2 * idx[i]] << 8 | tlut[2 * idx[i] + 1]), px);
        if (memcmp(out + 4 * i, px, 4)) {
            fprintf(stderr, "indexed format %u tlut %u texel %u wrong\n", f, tlfmt, i);
            failures++;
            break;
        }
    }
    CHECK(fzgx_tex_decode(out, src, f, w, h, NULL, tlfmt) == -1);
    free(src); free(out); free(idx);
}

static void test_cmpr(void)
{
    /* 8x8: four sub-blocks. Block 0 four-colour (c0 > c1), block 1 three colours + transparent. */
    uint8_t src[32] = { 0 };
    uint16_t red = 0xF800, blue = 0x001F;
    src[0] = red >> 8; src[1] = red & 0xFF; src[2] = blue >> 8; src[3] = blue & 0xFF;
    src[4] = 0x1B; src[5] = 0x1B; src[6] = 0x1B; src[7] = 0x1B;          /* indices 0,1,2,3 per row */
    src[8] = blue >> 8; src[9] = blue & 0xFF; src[10] = red >> 8; src[11] = red & 0xFF; /* c0 < c1 */
    src[12] = 0x1B; src[13] = 0; src[14] = 0; src[15] = 0;
    uint8_t out[8 * 8 * 4];
    CHECK(fzgx_tex_decode(out, src, FZGX_TF_CMPR, 8, 8, NULL, 0) == 0);
    const uint8_t *row0 = out;                                          /* sub-block 0, row 0 */
    CHECK(row0[0] == 255 && row0[2] == 0 && row0[3] == 255);            /* c0 red */
    CHECK(row0[4] == 0 && row0[6] == 255);                              /* c1 blue */
    CHECK(row0[8] == 159 && row0[10] == 95 && row0[11] == 255);         /* 5/8 red + 3/8 blue */
    CHECK(row0[12] == 95 && row0[14] == 159 && row0[15] == 255);
    const uint8_t *b1 = out + 4 * 4;                                    /* sub-block 1 starts at x = 4 */
    CHECK(b1[0] == 0 && b1[2] == 255 && b1[3] == 255);                  /* c0 blue */
    CHECK(b1[8] == 127 && b1[10] == 127 && b1[11] == 255);              /* half */
    CHECK(b1[12] == 127 && b1[13] == 0 && b1[14] == 127 && b1[15] == 0); /* transparent half */
    CHECK(out[4 * (4 * 8 + 0) + 3] == 255 && out[4 * (4 * 8)] == 0);    /* sub-block 2: c0 = c1 = 0, opaque black */

    /* A texture smaller than a tile: only the visible texels are written. */
    uint8_t small[3 * 2 * 4];
    memset(small, 0xEE, sizeof small);
    CHECK(fzgx_tex_decode(small, src, FZGX_TF_CMPR, 3, 2, NULL, 0) == 0);
    CHECK(small[0] == 255 && small[4 * 3] == 255);
}

int main(void)
{
    CHECK(fzgx_tex_size(FZGX_TF_I4, 8, 8) == 32);
    CHECK(fzgx_tex_size(FZGX_TF_I4, 9, 8) == 64);
    CHECK(fzgx_tex_size(FZGX_TF_RGBA8, 4, 4) == 64);
    CHECK(fzgx_tex_size(FZGX_TF_CMPR, 16, 16) == 128);
    CHECK(fzgx_tex_size(7, 4, 4) == 0);
    uint8_t dummy[4];
    CHECK(fzgx_tex_decode(dummy, dummy, 7, 1, 1, NULL, 0) == -1);

    const unsigned formats[] = { FZGX_TF_I4, FZGX_TF_I8, FZGX_TF_IA4, FZGX_TF_IA8, FZGX_TF_RGB565, FZGX_TF_RGB5A3, FZGX_TF_RGBA8 };
    const unsigned sizes[][2] = { { 8, 8 }, { 16, 4 }, { 10, 6 }, { 1, 1 }, { 64, 32 } };
    for (size_t f = 0; f < sizeof formats / sizeof formats[0]; f++)
        for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) test_direct(formats[f], sizes[s][0], sizes[s][1]);
    const unsigned indexed[] = { FZGX_TF_C4, FZGX_TF_C8, FZGX_TF_C14X2 };
    for (size_t f = 0; f < 3; f++)
        for (unsigned tl = 0; tl < 3; tl++) {
            test_indexed(indexed[f], tl, 16, 8);
            test_indexed(indexed[f], tl, 5, 3);
        }
    test_cmpr();
    if (failures) {
        fprintf(stderr, "test_gx_texture: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_gx_texture: OK\n");
    return 0;
}
