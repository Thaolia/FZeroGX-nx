/* GameCube texture formats decoded to RGBA8 (bytes R, G, B, A, rows top to bottom).
 *
 * Texture data is read exactly as it is in memory on the console: big-endian, in tiles. The
 * decoder reads the bytes itself, so textures need no little-endian conversion on the disc. */
#ifndef FZGX_GX_TEXTURE_H
#define FZGX_GX_TEXTURE_H

#include <stddef.h>
#include <stdint.h>

enum {
    FZGX_TF_I4 = 0x0, FZGX_TF_I8 = 0x1, FZGX_TF_IA4 = 0x2, FZGX_TF_IA8 = 0x3,
    FZGX_TF_RGB565 = 0x4, FZGX_TF_RGB5A3 = 0x5, FZGX_TF_RGBA8 = 0x6,
    FZGX_TF_C4 = 0x8, FZGX_TF_C8 = 0x9, FZGX_TF_C14X2 = 0xA, FZGX_TF_CMPR = 0xE
};

/* Palette (TLUT) entry formats. */
enum { FZGX_TL_IA8 = 0, FZGX_TL_RGB565 = 1, FZGX_TL_RGB5A3 = 2 };

/* Bytes the texture occupies: whole tiles in both directions. 0 for an unknown format. */
size_t fzgx_tex_size(unsigned format, unsigned width, unsigned height);

/* Decodes width x height texels into out (width * height * 4 bytes). Colour-indexed formats
 * need tlut (big-endian entries in tlut_format); the others ignore it. Returns 0, or -1 for an
 * unknown format or a missing palette. */
int fzgx_tex_decode(uint8_t *out, const uint8_t *src, unsigned format, unsigned width, unsigned height,
                    const uint8_t *tlut, unsigned tlut_format);

#endif
