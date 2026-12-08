/*
 * TEV state for the renderer. deko3d has no run-time shader compiler (uam runs at build time), so
 * the fragment shader is one ubershader that interprets the TEV registers from a uniform block:
 * fzgx_tev_pack fills that block from the BP registers. The same evaluation code also runs in C
 * (fzgx_tev_eval), the reference the host tests check; see gx_tev_core.inc.
 */
#ifndef FZGX_GX_TEV_H
#define FZGX_GX_TEV_H

#include <stdint.h>

/* The colour registers (PREV, REG0-2, signed 11 bits) and the konstant colours share BP registers
 * 0xE0-0xE7; bit 23 picks which one a write goes to, so they are tracked here, not read back from
 * the BP register file. */
typedef struct fzgx_tev_regs {
    int32_t reg[4][4];
    int32_t konst[4][4];
} fzgx_tev_regs;

/* Applies a BP write to the register state; returns 1 if reg was one of 0xE0-0xE7. */
int fzgx_tev_regs_bp(fzgx_tev_regs *r, unsigned reg, uint32_t value);

/* The ubershader's uniform block (std140: uvec4 cfg[24]; ivec4 reg[4]; ivec4 konst[4]): 512 bytes.
 * cfg words: 0 GENMODE, 1-16 colour combiners, 17-32 alpha combiners, 33-40 TEV orders,
 * 41-48 KSEL (swap tables and konstant selections), 49 alpha compare, 50-55 fog (A as float
 * bits, B mantissa, B shift, C as float bits, projection | function << 1, colour), 56-64 the
 * indirect matrices (BP 0x06-0x0E), 65-80 the indirect commands of TEV stages 0-15 (0x10-0x1F),
 * 81-82 the indirect coordinate scales (0x25-0x26), 83 the indirect orders (0x27), 84-91 the
 * TX_SETIMAGE0 word (size and format) of texture maps 0-7, 92-93 z texturing (BP 0xF4 bias,
 * 0xF5 format and operation), 94 the texgens whose q may differ from 1 (bit i: XF texgen i is a 3x4 projection, a bump
 * texgen, or a matrix texgen whose dual-texture post transform can give another q; the fragment shader divides S and T by q only for those, set by the frame
 * recorder from the XF registers, not by fzgx_tev_pack), 95 padding. */
enum { FZGX_TEV_CFG_WORDS = 96 };
typedef struct fzgx_tev_uniforms {
    uint32_t cfg[FZGX_TEV_CFG_WORDS];
    int32_t reg[4][4];
    int32_t konst[4][4];
} fzgx_tev_uniforms;

void fzgx_tev_pack(fzgx_tev_uniforms *u, const uint32_t bp[256], const fzgx_tev_regs *r);

/* 1 when the state replaces or offsets the pixel's depth from a texture: the renderer then uses
 * the fragment shader that writes the depth (tev_z_fsh), which turns early depth tests off. */
int fzgx_tev_ztex(const fzgx_tev_uniforms *u);

/* Specialisation key of a state: its uniform words reduced to what decides a fragment shader's
 * code (gx_tev_spec_mask.inc), with the fields of inactive TEV and indirect stages cleared, and
 * the bits no active stage can read (the constant selects of a stage with no KONST input, the
 * swap tables no stage names), so that states drawing the same way share one key. Words the mask
 * clears stay uniform data. src/tools/tev_spec.py normalises keys the same way. */
void fzgx_tev_spec_key(const fzgx_tev_uniforms *u, uint32_t key[FZGX_TEV_CFG_WORDS]);

/* FNV-1a 64 over the key's words, each as 4 little-endian bytes (src/tools/tev_spec.py computes
 * the same to index the pack of specialised shaders). */
uint64_t fzgx_tev_spec_hash(const uint32_t key[FZGX_TEV_CFG_WORDS]);

/* Reference evaluation of one pixel: ras[0] and ras[1] the rasterised colour channels (RGBA),
 * depth the pixel's, coord[n] texture coordinate n as S/Q, T/Q. A texture read of map `map` at
 * (s, t) (normalised) calls sample when it is set, else returns tex[map] whatever the
 * coordinate. Writes the TEV output and, when depth is not NULL, the pixel's depth after z
 * texturing; returns 1 if it passes the alpha test. Not thread-safe (the shared code uses
 * globals). */
typedef struct fzgx_tev_inputs {
    uint8_t tex[8][4];
    uint8_t ras[2][4];
    uint32_t depth;   /* the pixel's depth, 24 bits (fog) */
    float coord[8][2];
    void (*sample)(void *user, int map, float s, float t, uint8_t out[4]);
    void *user;
} fzgx_tev_inputs;

int fzgx_tev_eval(const fzgx_tev_uniforms *u, const fzgx_tev_inputs *in, uint8_t out[4], uint32_t *depth);

#endif
