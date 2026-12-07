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

/* --- mip chains --- */

/* A texture side is 1 to 1024 texels: at most 11 levels; room for one more. */
#define FZGX_TEX_MAX_LEVELS 12

/* Width or height of a mip level: halved per level, never below 1. */
unsigned fzgx_tex_dim(unsigned v, unsigned level);

/* Levels of a full chain down to 1x1 (1 + floor(log2(max(width, height)))). */
unsigned fzgx_tex_max_levels(unsigned width, unsigned height);

/* Bytes of the first `levels` levels as the console stores them: each level whole tiles, one after the other. */
size_t fzgx_tex_chain_size(unsigned format, unsigned width, unsigned height, unsigned levels);

/* Hash of a texture's source bytes and its palette's, to tell after the game invalidates the texture cache (which it
 * does every frame) whether the memory still holds the same image. Every byte counts; four independent chains keep
 * the multiplier busy (about 5 times the speed of one chain). Not a cryptographic hash: it only compares two reads
 * of the same address. tlut may be NULL (tlut_size is then ignored). */
uint64_t fzgx_tex_hash(const uint8_t *src, size_t size, const uint8_t *tlut, size_t tlut_size);

/* --- native upload formats ---
 * Intensity and intensity-alpha textures are uploaded as R8 and RG8 (read through a swizzle, bit-exact with the
 * RGBA8 decode), CMPR as BC1 (4 bits a texel instead of 32). BC1 is not exact: the console interpolates at 3/8 and
 * 5/8 where BC1 uses 1/3 and 2/3 (up to 1/24 of the block's contrast apart), and its transparent entry keeps the
 * midpoint colour where BC1's is black; a texture that uses that entry stays RGBA8. */
enum { FZGX_NT_RGBA8 = 0, FZGX_NT_BC1 = 1, FZGX_NT_R8 = 2, FZGX_NT_RG8 = 3 };

/* The kind a texture format prefers: BC1 for CMPR, R8 for I4 and I8, RG8 for IA4 and IA8, else RGBA8. */
unsigned fzgx_tex_native_kind(unsigned format);

/* Bytes of one level of that kind (BC1: whole 4x4 blocks). */
size_t fzgx_tex_native_size(unsigned kind, unsigned width, unsigned height);

/* How many of `levels` levels of a width x height image the kind can hold: all of them, but for BC1 only the levels
 * whose sides are multiples of 4 (a smaller level would be a part block). 0 for a BC1 base that is not. */
unsigned fzgx_tex_native_levels(unsigned kind, unsigned width, unsigned height, unsigned levels);

/* One level repacked into out (fzgx_tex_native_size bytes) as BC1, R8 or RG8 (kind must suit format). Returns 0, or
 * -1 for a BC1 level that uses the transparent entry (the caller keeps the texture RGBA8) or a kind that does not
 * suit the format. */
int fzgx_tex_pack(uint8_t *out, const uint8_t *src, unsigned format, unsigned kind, unsigned width, unsigned height);

#endif
