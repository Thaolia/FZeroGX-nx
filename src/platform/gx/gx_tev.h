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

/* The ubershader's uniform block (std140: uvec4 cfg[23]; ivec4 reg[4]; ivec4 konst[4]).
 * cfg words: 0 GENMODE, 1-16 colour combiners, 17-32 alpha combiners, 33-40 TEV orders,
 * 41-48 KSEL (swap tables and konstant selections), 49 alpha compare, 50-55 fog (A as float
 * bits, B mantissa, B shift, C as float bits, projection | function << 1, colour), 56-64 the
 * indirect matrices (BP 0x06-0x0E), 65-80 the indirect commands of TEV stages 0-15 (0x10-0x1F),
 * 81-82 the indirect coordinate scales (0x25-0x26), 83 the indirect orders (0x27), 84-91 the
 * TX_SETIMAGE0 word (size and format) of texture maps 0-7. */
enum { FZGX_TEV_CFG_WORDS = 92 };
typedef struct fzgx_tev_uniforms {
    uint32_t cfg[FZGX_TEV_CFG_WORDS];
    int32_t reg[4][4];
    int32_t konst[4][4];
} fzgx_tev_uniforms;

void fzgx_tev_pack(fzgx_tev_uniforms *u, const uint32_t bp[256], const fzgx_tev_regs *r);

/* Features the ubershader does not implement yet, for the renderer to log once per state. */
enum {
    FZGX_TEV_UNSUP_ZTEX = 8 /* z texturing */
};
unsigned fzgx_tev_unsupported(const uint32_t bp[256]);

/* Reference evaluation of one pixel: ras[0] and ras[1] the rasterised colour channels (RGBA),
 * depth the pixel's, coord[n] texture coordinate n as S/Q, T/Q. A texture read of map `map` at
 * (s, t) (normalised) calls sample when it is set, else returns tex[map] whatever the
 * coordinate. Writes the TEV output and returns 1 if it passes the alpha test. Not thread-safe
 * (the shared code uses globals). */
typedef struct fzgx_tev_inputs {
    uint8_t tex[8][4];
    uint8_t ras[2][4];
    uint32_t depth;   /* the pixel's depth, 24 bits (fog) */
    float coord[8][2];
    void (*sample)(void *user, int map, float s, float t, uint8_t out[4]);
    void *user;
} fzgx_tev_inputs;

int fzgx_tev_eval(const fzgx_tev_uniforms *u, const fzgx_tev_inputs *in, uint8_t out[4]);

#endif
