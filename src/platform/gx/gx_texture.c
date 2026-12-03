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
