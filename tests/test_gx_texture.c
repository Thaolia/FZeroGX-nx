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

static uint16_t be16_at(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }

static void rgb565_to_rgb(unsigned v, uint8_t *rgb)
{
    rgb[0] = widen(v >> 11, 5);
    rgb[1] = widen((v >> 5) & 0x3F, 6);
    rgb[2] = widen(v & 0x1F, 5);
}

/* Reference BC1 decoder (width and height multiples of 4): what the GPU computes from the packed blocks. */
static void bc1_decode(uint8_t *out, const uint8_t *blocks, unsigned width, unsigned height)
{
    unsigned bw = width / 4;
    for (unsigned by = 0; by < height / 4; by++)
        for (unsigned bx = 0; bx < bw; bx++) {
            const uint8_t *o = blocks + ((size_t)by * bw + bx) * 8;
            unsigned c0 = o[0] | o[1] << 8, c1 = o[2] | o[3] << 8;
            uint8_t pal[4][4];
            rgb565_to_rgb(c0, pal[0]);
            rgb565_to_rgb(c1, pal[1]);
            pal[0][3] = pal[1][3] = 255;
            for (int i = 0; i < 3; i++) {
                if (c0 > c1) {
                    pal[2][i] = (uint8_t)((2 * pal[0][i] + pal[1][i]) / 3);
                    pal[3][i] = (uint8_t)((pal[0][i] + 2 * pal[1][i]) / 3);
                } else {
                    pal[2][i] = (uint8_t)((pal[0][i] + pal[1][i]) / 2);
                    pal[3][i] = 0;
                }
            }
            pal[2][3] = 255;
            pal[3][3] = c0 > c1 ? 255 : 0;
            for (unsigned y = 0; y < 4; y++)
                for (unsigned x = 0; x < 4; x++)
                    memcpy(out + 4 * ((size_t)(by * 4 + y) * width + bx * 4 + x), pal[(o[4 + y] >> (2 * x)) & 3], 4);
        }
}

/* Makes every sub-block of a random CMPR image use four colours (opaque) or three, without the transparent index. */
static void shape_cmpr(uint8_t *src, size_t bytes, int opaque)
{
    for (size_t b = 0; b + 8 <= bytes; b += 8) {
        uint8_t *p = src + b;
        uint16_t c0 = be16_at(p), c1 = be16_at(p + 2);
        if (opaque ? c0 <= c1 : c0 > c1) { uint16_t t = c0; c0 = c1; c1 = t; }
        if (opaque && c0 == c1) { if (c0) c1 = (uint16_t)(c0 - 1); else c0 = 1; }
        p[0] = (uint8_t)(c0 >> 8); p[1] = (uint8_t)c0; p[2] = (uint8_t)(c1 >> 8); p[3] = (uint8_t)c1;
        if (!opaque)
            for (int y = 0; y < 4; y++)
                for (int x = 0; x < 4; x++)
                    if (((p[4 + y] >> (2 * x)) & 3) == 3) p[4 + y] &= (uint8_t)~(1u << (2 * x));
    }
}

static void test_native_cmpr(unsigned w, unsigned h)
{
    size_t bytes = fzgx_tex_size(FZGX_TF_CMPR, w, h);
    uint8_t *src = malloc(bytes), *ref = malloc((size_t)w * h * 4), *bc = malloc((size_t)w * h * 4);
    uint8_t *blocks = malloc(fzgx_tex_native_size(FZGX_NT_BC1, w, h));
    for (int opaque = 0; opaque < 2; opaque++) {
        for (size_t i = 0; i < bytes; i++) src[i] = (uint8_t)rnd(256);
        shape_cmpr(src, bytes, opaque);
        CHECK(fzgx_tex_decode(ref, src, FZGX_TF_CMPR, w, h, NULL, 0) == 0);
        CHECK(fzgx_tex_pack(blocks, src, FZGX_TF_CMPR, FZGX_NT_BC1, w, h) == 0);
        bc1_decode(bc, blocks, w, h);
        for (size_t i = 0; i < (size_t)w * h * 4; i++) {
            int d = (int)ref[i] - (int)bc[i];
            if (d < 0) d = -d;
            /* four colours: the 3/8 - 5/8 against 1/3 - 2/3 weights; three colours: the same midpoint */
            CHECK(d <= (opaque ? 12 : 0));
        }
    }
    free(src); free(ref); free(bc); free(blocks);
}

static void test_native(void)
{
    CHECK(fzgx_tex_dim(64, 0) == 64 && fzgx_tex_dim(64, 3) == 8 && fzgx_tex_dim(64, 9) == 1 && fzgx_tex_dim(5, 1) == 2);
    CHECK(fzgx_tex_max_levels(1, 1) == 1 && fzgx_tex_max_levels(64, 8) == 7 && fzgx_tex_max_levels(24, 24) == 5);
    /* I4: 16x16 is 4 tiles, 8x8 one, 4x4 one (a part tile) */
    CHECK(fzgx_tex_chain_size(FZGX_TF_I4, 16, 16, 3) == 128 + 32 + 32);
    CHECK(fzgx_tex_chain_size(FZGX_TF_I4, 16, 16, 1) == fzgx_tex_size(FZGX_TF_I4, 16, 16));
    CHECK(fzgx_tex_chain_size(7, 16, 16, 2) == 0);

    CHECK(fzgx_tex_native_kind(FZGX_TF_CMPR) == FZGX_NT_BC1 && fzgx_tex_native_kind(FZGX_TF_I8) == FZGX_NT_R8);
    CHECK(fzgx_tex_native_kind(FZGX_TF_I4) == FZGX_NT_R8 && fzgx_tex_native_kind(FZGX_TF_IA4) == FZGX_NT_RG8);
    CHECK(fzgx_tex_native_kind(FZGX_TF_IA8) == FZGX_NT_RG8 && fzgx_tex_native_kind(FZGX_TF_RGB565) == FZGX_NT_RGBA8);
    CHECK(fzgx_tex_native_kind(FZGX_TF_C8) == FZGX_NT_RGBA8);
    CHECK(fzgx_tex_native_size(FZGX_NT_BC1, 16, 8) == 64 && fzgx_tex_native_size(FZGX_NT_BC1, 4, 4) == 8);
    CHECK(fzgx_tex_native_size(FZGX_NT_R8, 5, 3) == 15 && fzgx_tex_native_size(FZGX_NT_RG8, 5, 3) == 30);
    CHECK(fzgx_tex_native_size(FZGX_NT_RGBA8, 5, 3) == 60);
    /* BC1 holds the levels whose sides are multiples of 4; the others hold every level */
    CHECK(fzgx_tex_native_levels(FZGX_NT_BC1, 16, 16, 5) == 3);
    CHECK(fzgx_tex_native_levels(FZGX_NT_BC1, 64, 8, 7) == 2);
    CHECK(fzgx_tex_native_levels(FZGX_NT_BC1, 24, 24, 5) == 2);
    CHECK(fzgx_tex_native_levels(FZGX_NT_BC1, 6, 8, 2) == 0);
    CHECK(fzgx_tex_native_levels(FZGX_NT_BC1, 16, 16, 2) == 2);
    CHECK(fzgx_tex_native_levels(FZGX_NT_R8, 16, 16, 5) == 5);

    /* R8 and RG8 hold exactly what the RGBA8 decode gives */
    const unsigned formats[] = { FZGX_TF_I4, FZGX_TF_I8, FZGX_TF_IA4, FZGX_TF_IA8 };
    const unsigned sizes[][2] = { { 8, 8 }, { 16, 4 }, { 10, 6 }, { 1, 1 }, { 64, 32 }, { 3, 9 } };
    for (size_t f = 0; f < 4; f++)
        for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
            unsigned fmt = formats[f], w = sizes[s][0], h = sizes[s][1], kind = fzgx_tex_native_kind(fmt);
            size_t bytes = fzgx_tex_size(fmt, w, h);
            uint8_t *src = malloc(bytes), *ref = malloc((size_t)w * h * 4);
            uint8_t *nat = malloc(fzgx_tex_native_size(kind, w, h));
            for (size_t i = 0; i < bytes; i++) src[i] = (uint8_t)rnd(256);
            CHECK(fzgx_tex_decode(ref, src, fmt, w, h, NULL, 0) == 0);
            CHECK(fzgx_tex_pack(nat, src, fmt, kind, w, h) == 0);
            for (size_t i = 0; i < (size_t)w * h; i++) {
                const uint8_t *px = ref + 4 * i;
                if (kind == FZGX_NT_R8) { /* swizzle R, R, R, R */
                    CHECK(nat[i] == px[0] && px[0] == px[1] && px[1] == px[2] && px[2] == px[3]);
                } else { /* swizzle R, R, R, G */
                    CHECK(nat[2 * i] == px[0] && px[0] == px[1] && px[1] == px[2] && nat[2 * i + 1] == px[3]);
                }
            }
            free(src); free(ref); free(nat);
        }

    /* a kind that does not suit the format */
    uint8_t buf[64] = { 0 };
    CHECK(fzgx_tex_pack(buf, buf, FZGX_TF_I8, FZGX_NT_BC1, 8, 4) == -1);
    CHECK(fzgx_tex_pack(buf, buf, FZGX_TF_RGB565, FZGX_NT_RGBA8, 4, 4) == -1);

    test_native_cmpr(4, 4);
    test_native_cmpr(8, 8);
    test_native_cmpr(16, 8);
    test_native_cmpr(32, 32);

    /* a block that uses the transparent entry stays RGBA8: the caller falls back */
    uint8_t cmpr[32] = { 0 };
    cmpr[0] = 0x00; cmpr[1] = 0x10; cmpr[2] = 0x00; cmpr[3] = 0x20; /* c0 <= c1 */
    cmpr[4] = 0xC0;                                                  /* texel (0, 0) uses index 3 */
    uint8_t blocks[8];
    CHECK(fzgx_tex_pack(blocks, cmpr, FZGX_TF_CMPR, FZGX_NT_BC1, 8, 8) == -1);
    cmpr[4] = 0x80;                                                  /* index 2: the midpoint, fine */
    CHECK(fzgx_tex_pack(blocks, cmpr, FZGX_TF_CMPR, FZGX_NT_BC1, 4, 4) == 0);
    CHECK(blocks[4] == 0x02); /* the pair reversed: texel 0's index in the low bits */
}

/* The cache's content hash: every byte of the image and of the palette counts, wherever it is (the 64-byte blocks of the
 * vector lanes, the 8-byte words after them, the loose bytes at the end), and so do the sizes. */
static void test_hash(void)
{
    enum { N = 1003 }; /* 15 blocks of 64 bytes, 5 words, 3 loose bytes */
    uint8_t img[N], pal[40];
    for (size_t i = 0; i < N; i++) img[i] = (uint8_t)rnd(256);
    for (size_t i = 0; i < sizeof pal; i++) pal[i] = (uint8_t)rnd(256);
    uint64_t h = fzgx_tex_hash(img, N, pal, sizeof pal);
    CHECK(h == fzgx_tex_hash(img, N, pal, sizeof pal));
    for (size_t i = 0; i < N; i++)
        for (unsigned b = 0; b < 8; b++) {
            img[i] ^= (uint8_t)(1u << b);
            CHECK(fzgx_tex_hash(img, N, pal, sizeof pal) != h);
            img[i] ^= (uint8_t)(1u << b);
        }
    for (size_t i = 0; i < sizeof pal; i++) {
        pal[i] ^= 0x10;
        CHECK(fzgx_tex_hash(img, N, pal, sizeof pal) != h);
        pal[i] ^= 0x10;
    }
    /* swapping two equal-sized blocks of the image changes it too (the chains are not a plain sum) */
    uint8_t tmp[32];
    memcpy(tmp, img, 32); memcpy(img, img + 32, 32); memcpy(img + 32, tmp, 32);
    CHECK(fzgx_tex_hash(img, N, pal, sizeof pal) != h);
    memcpy(tmp, img, 32); memcpy(img, img + 32, 32); memcpy(img + 32, tmp, 32);
    CHECK(fzgx_tex_hash(img, N, pal, sizeof pal) == h);
    /* sizes, and a missing palette against a zero-length or ignored one */
    CHECK(fzgx_tex_hash(img, N - 1, pal, sizeof pal) != h);
    CHECK(fzgx_tex_hash(img, N, pal, sizeof pal - 1) != h);
    CHECK(fzgx_tex_hash(img, N, NULL, 0) != h);
    CHECK(fzgx_tex_hash(img, N, NULL, 99) == fzgx_tex_hash(img, N, NULL, 0));
    /* every size around the block edges: a byte flipped anywhere changes the hash, and a longer run of zeros is not the same */
    uint8_t run[260];
    for (size_t i = 0; i < sizeof run; i++) run[i] = (uint8_t)rnd(256);
    for (size_t n = 1; n <= sizeof run; n++) {
        uint64_t hn = fzgx_tex_hash(run, n, NULL, 0);
        for (size_t i = 0; i < n; i++) {
            run[i] ^= 0x80;
            CHECK(fzgx_tex_hash(run, n, NULL, 0) != hn);
            run[i] ^= 0x80;
        }
    }
    uint8_t zeros[64] = { 0 };
    CHECK(fzgx_tex_hash(zeros, 32, NULL, 0) != fzgx_tex_hash(zeros, 64, NULL, 0));
    CHECK(fzgx_tex_hash(zeros, 0, NULL, 0) != fzgx_tex_hash(zeros, 1, NULL, 0));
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
    test_native();
    test_hash();
    if (failures) {
        fprintf(stderr, "test_gx_texture: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_gx_texture: OK\n");
    return 0;
}
