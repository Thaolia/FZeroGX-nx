/* Compiles, on the console, the specialised shaders of the keys the game found in no pack: the keys of
 * sdmc:/switch/fzerogx/shaders/<kind>_keys_new.txt that neither the NRO's pack nor the SD pack has are turned into GLSL
 * (gx_spec_build.c, from the sources in romfs:/shaders/src/), compiled by uam (src/platform/uamc), fixed, and written to the
 * SD pack the renderer loads at the next start. A key that does not compile goes to <kind>_keys_failed.txt and is not tried
 * again. Launcher only: a compile takes seconds and up to 800 MB. */
#ifndef FZGX_SHADER_BUILD_H
#define FZGX_SHADER_BUILD_H

#include <stdbool.h>

/* The keys waiting to be compiled, per kind (FZGX_SPEC_TEV, FZGX_SPEC_XF); their sum is returned. */
int fzgx_shaders_pending(int counts[2]);

typedef struct fzgx_shader_progress {
    int done, total;        /* shaders finished, shaders to do */
    int failed;
    const char *kind;       /* of the shader about to be compiled: "tev", "xf" */
    unsigned last_ms;       /* how long the previous one took (0 before the first) */
    unsigned elapsed_ms;
} fzgx_shader_progress;

/* Called before each shader (and once at the end with done == total); false stops after the shaders already done. */
typedef bool (*fzgx_shader_progress_fn)(void *ctx, const fzgx_shader_progress *p);

typedef struct fzgx_shader_result {
    int compiled, failed, left;   /* left: still pending (the run was stopped, or the pack could not be written) */
    unsigned elapsed_ms;
    bool write_error;
} fzgx_shader_result;

void fzgx_shaders_compile(fzgx_shader_progress_fn progress, void *ctx, fzgx_shader_result *result);

#endif
