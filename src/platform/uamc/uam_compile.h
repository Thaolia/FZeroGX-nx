/* The deko3d shader compiler on the console: third_party/uam (devkitPro, zlib licence; its GLSL compiler and Maxwell code
 * generator come from Mesa, MIT) linked into the NRO, so that the launcher can compile the shaders of keys found on a
 * console. Measured on the console (2026-12-12): 2 to 34 s a shader, up to 800 MB taken from the system for the largest
 * TEV key, given back to the heap afterwards: call it from the launcher only, never while the game runs. */
#ifndef FZGX_UAM_COMPILE_H
#define FZGX_UAM_COMPILE_H

#ifdef __cplusplus
extern "C" {
#endif

/* Compiles GLSL source (stage: "frag" or "vert") and writes the DKSH module to out_path. 0, or -1 when the source does not
 * compile. The module still needs fzgx_dksh_fix (gx_spec_build.h) before it is used. */
int fzgx_uam_compile(const char *glsl, const char *stage, const char *out_path);

#ifdef __cplusplus
}
#endif

#endif
