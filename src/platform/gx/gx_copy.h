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

/* What identifies a copy image: where the game copied the EFB (the register's address), the copy's size in texels
 * and the frame of its last copy. */
typedef struct fzgx_copy_key {
    uint32_t address;
    uint16_t width, height;
    unsigned copy_frame;
} fzgx_copy_key;

/* The copy image a texture map of this address and size reads, as an index into keys[0..n), or -1: the image of the
 * map's own address and size, else the most recently copied one at that address (two copies of different sizes can
 * share an address, and the older one is stale). */
int fzgx_copy_pick(const fzgx_copy_key *keys, unsigned n, uint32_t address, unsigned width, unsigned height);

#endif
