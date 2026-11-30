/*
 * EFB-to-texture copy conversion: what a texture map reading the copy returns, from the copied
 * EFB pixel (its colour, or its 24-bit depth z when the PE pixel format is Z24, 3), the copy
 * control (BP 0x52) and the PE pixel format. The renderer's copy pass runs
 * the same code (gx_copy_core.inc) on the GPU; this is the reference the host tests check.
 */
#ifndef FZGX_GX_COPY_H
#define FZGX_GX_COPY_H

#include <stdint.h>

void fzgx_copy_convert(uint32_t control, unsigned pe_format, const uint8_t in[4], uint32_t z, uint8_t out[4]);

#endif
