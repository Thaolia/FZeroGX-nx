#include "gx_texture.h"

#include <string.h>

/* Tile sizes per format: texels per tile row and column, and bits per texel. */
static int tile_dims(unsigned format, unsigned *tw, unsigned *th, unsigned *bpp)
{
    switch (format) {
    case FZGX_TF_I4: case FZGX_TF_C4: case FZGX_TF_CMPR: *tw = 8; *th = 8; *bpp = 4; return 0;
    case FZGX_TF_I8: case FZGX_TF_IA4: case FZGX_TF_C8: *tw = 8; *th = 4; *bpp = 8; return 0;
    case FZGX_TF_IA8: case FZGX_TF_RGB565: case FZGX_TF_RGB5A3: case FZGX_TF_C14X2: *tw = 4; *th = 4; *bpp = 16; return 0;
    case FZGX_TF_RGBA8: *tw = 4; *th = 4; *bpp = 32; return 0;
    default: return -1;
    }
}

size_t fzgx_tex_size(unsigned format, unsigned width, unsigned height)
{
    unsigned tw, th, bpp;
    if (tile_dims(format, &tw, &th, &bpp) != 0) return 0;
    size_t cols = (width + tw - 1) / tw, rows = (height + th - 1) / th;
    return cols * rows * (size_t)tw * th * bpp / 8;
}

static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }

static uint8_t x4(unsigned v) { return (uint8_t)(v * 0x11); }
static uint8_t x5(unsigned v) { return (uint8_t)((v << 3) | (v >> 2)); }
static uint8_t x6(unsigned v) { return (uint8_t)((v << 2) | (v >> 4)); }
static uint8_t x3(unsigned v) { return (uint8_t)((v << 5) | (v << 2) | (v >> 1)); }

static void put(uint8_t *px, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    px[0] = r; px[1] = g; px[2] = b; px[3] = a;
}

static void rgb565(uint8_t *px, uint16_t v) { put(px, x5(v >> 11), x6((v >> 5) & 0x3F), x5(v & 0x1F), 0xFF); }

/* Bit 15 set: RGB555, opaque. Clear: alpha in 3 bits, then RGB444. */
static void rgb5a3(uint8_t *px, uint16_t v)
{
    if (v & 0x8000) put(px, x5((v >> 10) & 0x1F), x5((v >> 5) & 0x1F), x5(v & 0x1F), 0xFF);
    else put(px, x4((v >> 8) & 0xF), x4((v >> 4) & 0xF), x4(v & 0xF), x3((v >> 12) & 0x7));
}

/* IA8 palette entries and texels: alpha in the high byte, intensity in the low byte. */
static void ia8(uint8_t *px, uint16_t v) { put(px, (uint8_t)v, (uint8_t)v, (uint8_t)v, (uint8_t)(v >> 8)); }

static void palette(uint8_t *px, const uint8_t *tlut, unsigned fmt, unsigned index)
{
    uint16_t v = be16(tlut + 2 * index);
    switch (fmt) {
    case FZGX_TL_IA8: ia8(px, v); break;
    case FZGX_TL_RGB565: rgb565(px, v); break;
    default: rgb5a3(px, v); break;
    }
}

/* One 4x4 CMPR sub-block (DXT1 with big-endian colours) into the image at (x0, y0). Unlike
 * DXT1, GX interpolates at 5/8 and 3/8 instead of 2/3 and 1/3, and its transparent entry keeps
 * the midpoint colour (it shows through bilinear filtering at alpha edges), as Aurora's and
 * Dolphin's decoders do. */
static void cmpr_block(uint8_t *out, unsigned width, unsigned height, unsigned x0, unsigned y0, const uint8_t *b)
{
    uint16_t c0 = be16(b), c1 = be16(b + 2);
    uint8_t pal[4][4];
    rgb565(pal[0], c0);
    rgb565(pal[1], c1);
    if (c0 > c1) {
        for (int i = 0; i < 3; i++) {
            pal[2][i] = (uint8_t)((5 * pal[0][i] + 3 * pal[1][i]) >> 3);
            pal[3][i] = (uint8_t)((3 * pal[0][i] + 5 * pal[1][i]) >> 3);
        }
        pal[2][3] = pal[3][3] = 0xFF;
    } else {
        for (int i = 0; i < 3; i++) pal[2][i] = pal[3][i] = (uint8_t)((pal[0][i] + pal[1][i]) / 2);
        pal[2][3] = 0xFF;
        pal[3][3] = 0;
    }
    for (unsigned y = 0; y < 4; y++) {
        uint8_t row = b[4 + y];
        for (unsigned x = 0; x < 4; x++) {
            unsigned idx = (row >> (6 - 2 * x)) & 3;
            if (x0 + x < width && y0 + y < height) memcpy(out + 4 * ((y0 + y) * width + x0 + x), pal[idx], 4);
        }
    }
}

int fzgx_tex_decode(uint8_t *out, const uint8_t *src, unsigned format, unsigned width, unsigned height,
                    const uint8_t *tlut, unsigned tlut_format)
{
    unsigned tw, th, bpp;
    if (tile_dims(format, &tw, &th, &bpp) != 0) return -1;
    if ((format == FZGX_TF_C4 || format == FZGX_TF_C8 || format == FZGX_TF_C14X2) && !tlut) return -1;
    size_t tile_bytes = (size_t)tw * th * bpp / 8;
    unsigned cols = (width + tw - 1) / tw, rows = (height + th - 1) / th;

    for (unsigned ty = 0; ty < rows; ty++) {
        for (unsigned tx = 0; tx < cols; tx++) {
            const uint8_t *t = src + ((size_t)ty * cols + tx) * tile_bytes;
            unsigned x0 = tx * tw, y0 = ty * th;
            if (format == FZGX_TF_CMPR) {
                /* Four DXT1 sub-blocks: top-left, top-right, bottom-left, bottom-right. */
                for (unsigned s = 0; s < 4; s++)
                    cmpr_block(out, width, height, x0 + (s & 1) * 4, y0 + (s >> 1) * 4, t + 8 * s);
                continue;
            }
            for (unsigned y = 0; y < th; y++) {
                for (unsigned x = 0; x < tw; x++) {
                    unsigned px_x = x0 + x, px_y = y0 + y;
                    unsigned i = y * tw + x;
                    uint8_t texel[4];
                    switch (format) {
                    case FZGX_TF_I4: {
                        unsigned v = (t[i / 2] >> ((i & 1) ? 0 : 4)) & 0xF;
                        put(texel, x4(v), x4(v), x4(v), x4(v));
                        break;
                    }
                    case FZGX_TF_I8: put(texel, t[i], t[i], t[i], t[i]); break;
                    case FZGX_TF_IA4: {
                        uint8_t a = x4(t[i] >> 4), v = x4(t[i] & 0xF);
                        put(texel, v, v, v, a);
                        break;
                    }
                    case FZGX_TF_IA8: ia8(texel, be16(t + 2 * i)); break;
                    case FZGX_TF_RGB565: rgb565(texel, be16(t + 2 * i)); break;
                    case FZGX_TF_RGB5A3: rgb5a3(texel, be16(t + 2 * i)); break;
                    case FZGX_TF_RGBA8:
                        /* 32 bytes of alpha/red pairs, then 32 bytes of green/blue pairs. */
                        put(texel, t[2 * i + 1], t[32 + 2 * i], t[32 + 2 * i + 1], t[2 * i]);
                        break;
                    case FZGX_TF_C4: palette(texel, tlut, tlut_format, (t[i / 2] >> ((i & 1) ? 0 : 4)) & 0xF); break;
                    case FZGX_TF_C8: palette(texel, tlut, tlut_format, t[i]); break;
                    default: palette(texel, tlut, tlut_format, be16(t + 2 * i) & 0x3FFF); break; /* C14X2 */
                    }
                    if (px_x < width && px_y < height) memcpy(out + 4 * ((size_t)px_y * width + px_x), texel, 4);
                }
            }
        }
    }
    return 0;
}

unsigned fzgx_tex_dim(unsigned v, unsigned level)
{
    v = level < 16 ? v >> level : 0;
    return v ? v : 1;
}

unsigned fzgx_tex_max_levels(unsigned width, unsigned height)
{
    unsigned big = width > height ? width : height, n = 1;
    while (big >>= 1) n++;
    return n;
}

size_t fzgx_tex_chain_size(unsigned format, unsigned width, unsigned height, unsigned levels)
{
    size_t total = 0;
    for (unsigned l = 0; l < levels; l++) {
        size_t n = fzgx_tex_size(format, fzgx_tex_dim(width, l), fzgx_tex_dim(height, l));
        if (!n) return 0;
        total += n;
    }
    return total;
}

unsigned fzgx_tex_native_kind(unsigned format)
{
    switch (format) {
    case FZGX_TF_CMPR: return FZGX_NT_BC1;
    case FZGX_TF_I4: case FZGX_TF_I8: return FZGX_NT_R8;
    case FZGX_TF_IA4: case FZGX_TF_IA8: return FZGX_NT_RG8;
    default: return FZGX_NT_RGBA8;
    }
}

size_t fzgx_tex_native_size(unsigned kind, unsigned width, unsigned height)
{
    switch (kind) {
    case FZGX_NT_BC1: return (size_t)((width + 3) / 4) * ((height + 3) / 4) * 8;
    case FZGX_NT_R8: return (size_t)width * height;
    case FZGX_NT_RG8: return (size_t)width * height * 2;
    default: return (size_t)width * height * 4;
    }
}

unsigned fzgx_tex_native_levels(unsigned kind, unsigned width, unsigned height, unsigned levels)
{
    if (kind != FZGX_NT_BC1) return levels;
    unsigned n = 0;
    for (; n < levels; n++) {
        unsigned w = fzgx_tex_dim(width, n), h = fzgx_tex_dim(height, n);
        if (w % 4 || h % 4) break;
    }
    return n;
}

/* The console's index byte holds its first texel in the top two bits, BC1's in the bottom two. */
static uint8_t reverse_pairs(uint8_t v)
{
    return (uint8_t)((v << 6) | ((v & 0x0C) << 2) | ((v & 0x30) >> 2) | (v >> 6));
}

static int pack_bc1(uint8_t *out, const uint8_t *src, unsigned width, unsigned height)
{
    unsigned cols = (width + 7) / 8, rows = (height + 7) / 8, bw = (width + 3) / 4, bh = (height + 3) / 4;
    for (unsigned ty = 0; ty < rows; ty++) {
        for (unsigned tx = 0; tx < cols; tx++) {
            const uint8_t *t = src + ((size_t)ty * cols + tx) * 32;
            for (unsigned s = 0; s < 4; s++) { /* sub-blocks: top-left, top-right, bottom-left, bottom-right */
                unsigned bx = tx * 2 + (s & 1), by = ty * 2 + (s >> 1);
                if (bx >= bw || by >= bh) continue;
                const uint8_t *b = t + 8 * s;
                uint16_t c0 = be16(b), c1 = be16(b + 2);
                uint8_t *o = out + ((size_t)by * bw + bx) * 8;
                o[0] = (uint8_t)c0; o[1] = (uint8_t)(c0 >> 8);
                o[2] = (uint8_t)c1; o[3] = (uint8_t)(c1 >> 8);
                for (unsigned y = 0; y < 4; y++) {
                    uint8_t row = b[4 + y];
                    if (c0 <= c1) { /* three colours and a transparent entry (index 3) */
                        for (unsigned x = 0; x < 4; x++)
                            if (((row >> (6 - 2 * x)) & 3) == 3) return -1;
                    }
                    o[4 + y] = reverse_pairs(row);
                }
            }
        }
    }
    return 0;
}

static int pack_intensity(uint8_t *out, const uint8_t *src, unsigned format, unsigned width, unsigned height)
{
    unsigned tw, th, bpp;
    if (tile_dims(format, &tw, &th, &bpp) != 0) return -1;
    size_t tile_bytes = (size_t)tw * th * bpp / 8;
    unsigned cols = (width + tw - 1) / tw, rows = (height + th - 1) / th;
    unsigned stride = (format == FZGX_TF_I4 || format == FZGX_TF_I8) ? 1 : 2;
    for (unsigned ty = 0; ty < rows; ty++) {
        for (unsigned tx = 0; tx < cols; tx++) {
            const uint8_t *t = src + ((size_t)ty * cols + tx) * tile_bytes;
            for (unsigned y = 0; y < th; y++) {
                for (unsigned x = 0; x < tw; x++) {
                    unsigned px = tx * tw + x, py = ty * th + y, i = y * tw + x;
                    if (px >= width || py >= height) continue;
                    uint8_t *o = out + ((size_t)py * width + px) * stride;
                    switch (format) {
                    case FZGX_TF_I4: o[0] = x4((t[i / 2] >> ((i & 1) ? 0 : 4)) & 0xF); break;
                    case FZGX_TF_I8: o[0] = t[i]; break;
                    case FZGX_TF_IA4: o[0] = x4(t[i] & 0xF); o[1] = x4(t[i] >> 4); break;
                    default: { /* IA8: alpha in the high byte */
                        uint16_t v = be16(t + 2 * i);
                        o[0] = (uint8_t)v; o[1] = (uint8_t)(v >> 8);
                        break;
                    }
                    }
                }
            }
        }
    }
    return 0;
}

int fzgx_tex_pack(uint8_t *out, const uint8_t *src, unsigned format, unsigned kind, unsigned width, unsigned height)
{
    if (kind != fzgx_tex_native_kind(format)) return -1;
    if (kind == FZGX_NT_BC1) return pack_bc1(out, src, width, height);
    if (kind == FZGX_NT_R8 || kind == FZGX_NT_RG8) return pack_intensity(out, src, format, width, height);
    return -1;
}

#define HASH_K1 0xFF51AFD7ED558CCDull
#define HASH_K2 0xC4CEB9FE1A85EC53ull

typedef uint32_t hash_v4 __attribute__((vector_size(16)));

static uint64_t hash_step(uint64_t h, uint64_t w)
{
    h = (h ^ w) * HASH_K1;
    return h ^ (h >> 29);
}

/* The bulk of a texture goes through sixteen 32-bit lanes (four 128-bit vectors: NEON on the console, SSE on the host) that
 * each take every sixteenth word as "xor it in, multiply, xor-shift", a bijection of the lane for a given word, so two
 * contents that differ in one word differ in that lane; the render thread hashes a few MB a frame and the scalar chain of
 * 64-bit multiplies was the limit. The lanes, then the tail (under 64 bytes), then the size meet in 64 bits. */
static uint64_t hash_part(uint64_t seed, const uint8_t *p, size_t n)
{
    const hash_v4 k = {0x9E3779B1u, 0x9E3779B1u, 0x9E3779B1u, 0x9E3779B1u};
    uint32_t s32 = (uint32_t)(seed ^ seed >> 32);
    hash_v4 h0 = {s32, s32 ^ 0x243F6A88u, s32 ^ 0x85A308D3u, s32 ^ 0x13198A2Eu};
    hash_v4 h1 = h0 ^ (hash_v4){0x03707344u, 0xA4093822u, 0x299F31D0u, 0x082EFA98u};
    hash_v4 h2 = h0 ^ (hash_v4){0xEC4E6C89u, 0x452821E6u, 0x38D01377u, 0xBE5466CFu};
    hash_v4 h3 = h0 ^ (hash_v4){0x34E90C6Cu, 0xC0AC29B7u, 0xC97C50DDu, 0x3F84D5B5u};
    size_t i = 0;
    for (; i + 64 <= n; i += 64) {
        hash_v4 d0, d1, d2, d3;
        memcpy(&d0, p + i, 16);
        memcpy(&d1, p + i + 16, 16);
        memcpy(&d2, p + i + 32, 16);
        memcpy(&d3, p + i + 48, 16);
        h0 = (h0 ^ d0) * k;
        h1 = (h1 ^ d1) * k;
        h2 = (h2 ^ d2) * k;
        h3 = (h3 ^ d3) * k;
        h0 ^= h0 >> 15;
        h1 ^= h1 >> 15;
        h2 ^= h2 >> 15;
        h3 ^= h3 >> 15;
    }
    uint64_t h = seed;
    for (; i + 8 <= n; i += 8) {
        uint64_t w;
        memcpy(&w, p + i, 8);
        h = hash_step(h, w);
    }
    for (; i < n; i++) h = (h ^ p[i]) * 0x100000001B3ull;
    /* the lanes meet here: each goes through the multiplier before the next joins */
    uint32_t lane[16];
    memcpy(lane, &h0, 16);
    memcpy(lane + 4, &h1, 16);
    memcpy(lane + 8, &h2, 16);
    memcpy(lane + 12, &h3, 16);
    for (unsigned j = 0; j < 16; j += 2) h = hash_step(h * HASH_K2, (uint64_t)lane[j] << 32 | lane[j + 1]);
    return h;
}

uint64_t fzgx_tex_hash(const uint8_t *src, size_t size, const uint8_t *tlut, size_t tlut_size)
{
    uint64_t h = hash_part(0x9E3779B97F4A7C15ull ^ size, src, size);
    if (tlut && tlut_size) h = hash_part(h ^ tlut_size, tlut, tlut_size);
    return h;
}
