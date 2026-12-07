/*
 * XF (transform unit) state for the renderer: the vertex ubershader reads the XF memory and
 * registers from a uniform block (fzgx_xf_pack fills it from the decoder's XF register file) and
 * transforms, lights and generates texture coordinates per vertex. The same evaluation code runs
 * in C (fzgx_xf_eval), the reference the host tests check; see gx_xf_core.inc.
 */
#ifndef FZGX_GX_XF_H
#define FZGX_GX_XF_H

#include <stdint.h>

#include "gx_gp.h"

/* The ubershader's uniform block (std140: uvec4 w[207]). Words 0-255 XF 0x000-0x0FF (position and
 * texture matrices), 256-351 XF 0x400-0x45F (normal matrices), 352-607 XF 0x500-0x5FF (post
 * matrices), 608-735 XF 0x600-0x67F (lights), 736-823 registers 0x1000-0x1057, 824 CP VCD low
 * (which colours the vertices carry), 825 the number of lights (8, a loop bound the shader
 * compiler cannot unroll), 826 the clip-space X scale of perspective projections as a float (1.0;
 * the renderer sets 0.75 for 16:9), 827 the point size in render-target pixels as a float (1.0;
 * the renderer sets it from BP 0x22). */
enum { FZGX_XF_WORDS = 828 };
typedef struct fzgx_xf_uniforms {
    uint32_t w[FZGX_XF_WORDS];
} fzgx_xf_uniforms;

void fzgx_xf_pack(fzgx_xf_uniforms *u, const uint32_t xf[0x1058], uint32_t cp_vcd_lo);

/* The same block as fzgx_xf_pack, updated in place: u holds the pack of xf as it was, and the words of xf with index in
 * [lo, hi) changed since. The words fzgx_xf_pack sets to constants are left as u has them (the owner may have changed
 * the last two). */
void fzgx_xf_pack_range(fzgx_xf_uniforms *u, const uint32_t xf[0x1058], uint32_t lo, uint32_t hi, uint32_t cp_vcd_lo);

/* Specialisation key of a state (gx_xf_spec_mask.inc: the colour channel and texgen controls,
 * projection type, vertex colours present, light loop bound), with the controls of inactive
 * channels and texgens cleared and the dual-transform words cleared when it is off. */
enum { FZGX_XF_KEY_WORDS = 26 };
void fzgx_xf_spec_key(const fzgx_xf_uniforms *u, uint32_t key[FZGX_XF_KEY_WORDS]);

/* FNV-1a 64 over the key's words, each as 4 little-endian bytes (as fzgx_tev_spec_hash). */
uint64_t fzgx_xf_spec_hash(const uint32_t key[FZGX_XF_KEY_WORDS]);

/* Vertex layout the shader reads: see fzgx_gp_pvertex (gx_gp.h). */
typedef fzgx_gp_pvertex fzgx_xf_vertex;

/* Reference evaluation of one vertex: clip position (GX clip space, perspective w = -z),
 * colour channels 0 and 1 (RGBA 0-1), texture coordinates (S, T, Q). Not thread-safe (the
 * shared code uses globals). */
typedef struct fzgx_xf_out {
    float pos[4];
    float clr[2][4];
    float tex[8][3];
} fzgx_xf_out;

void fzgx_xf_eval(const fzgx_xf_uniforms *u, const fzgx_gp_vertex *v, fzgx_xf_out *out);

#endif
