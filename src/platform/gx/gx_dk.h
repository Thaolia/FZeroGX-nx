/*
 * deko3d renderer: a thread that takes recorded frames (gx_frame.h) from a frame queue and draws
 * them with the XF and TEV ubershaders into an EFB render target at twice the console's
 * resolution (at its resolution with efb_scale 1); a display copy blits the EFB rectangle to the
 * swapchain (4:3, centred) and presents.
 * Switch only.
 */
#ifndef FZGX_GX_DK_H
#define FZGX_GX_DK_H

#include <stdint.h>

#include <switch.h>

#include "gx_frame.h"

/* How the 640x480 picture reaches the 16:9 screen: centred with bars, widened (perspective projections narrowed, the EFB on the
 * whole screen), or the 4:3 picture stretched over the whole screen. */
enum { FZGX_DK_ASPECT_4_3 = 0, FZGX_DK_ASPECT_16_9 = 1, FZGX_DK_ASPECT_4_3_STRETCH = 2 };

typedef struct fzgx_dk_config {
    fzgx_fq *queue;
    /* Host bytes behind a texture or palette address, or NULL; NULL selects the port's address
     * map (fzgx_gx_addr_resolve). */
    const uint8_t *(*resolve)(void *user, uint32_t address, uint32_t size);
    void *user;
    void (*log)(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
    int wide;   /* FZGX_DK_ASPECT_* */
    int efb_scale; /* render-target pixels per EFB pixel: 1 or 2 (0 means 2) */
} fzgx_dk_config;

/* Starts the render thread (it creates the deko3d device itself). 0 on success. */
int fzgx_dk_start(const fzgx_dk_config *cfg);

/* Closes the queue, waits for the thread to finish its frame and releases the GPU. */
void fzgx_dk_stop(void);

/* The next presented frame is also written to path as a binary PPM (1280x720). */
void fzgx_dk_capture_next(const char *path);

/* From now on, every `every`-th rendered frame that is presented is also written to
 * dir/frame_NNNNN.ppm at a quarter of the size (320x180), up to 200 images; 0 turns it off. */
void fzgx_dk_capture_every(unsigned every, const char *dir);

/* With periodic captures on, draws each captured frame twice, with the ubershader then with the
 * specialised TEV shaders, as dir/frame_NNNNN_uber.ppm and dir/frame_NNNNN.ppm: the two must match.
 * 2: both passes with the ubershader, to measure what drawing a frame twice changes by itself. */
void fzgx_dk_capture_ab(int on);

/* Logs every command of rendered frame `frame` (draw state, TEV key, first texture, where the first
 * vertex lands): one "trace N:" line each. 0 turns it off. */
/* Log every command of `count` rendered frames: `frame`, `frame + step`, ... (count 1 for one frame). */
void fzgx_dk_trace_frames(unsigned frame, unsigned count, unsigned step);
/* Diagnostic: hides the triangle draws whose TEV specialisation hash (the `tev` field of a `trace N:` line) is `hash`
 * (only = 0), or every triangle draw whose hash is not `hash` (only = 1). mode 0 clears it. */
void fzgx_dk_draw_filter(int only, int on, unsigned long long hash);
/* Diagnostic: every draw's face culling is replaced (1 none, 2 the two single-face modes swapped); 0 as the game set it. */
void fzgx_dk_cull_override(int mode);
/* Diagnostic, to tell a fill-rate limit from a front-end one: with divisor above 1, every other perf window clips
 * the draws to 1/divisor of the EFB's width (same vertices, draws and shader switches, a fraction of the pixels), and
 * each perf line says which it was. 0 or 1: off. */
void fzgx_dk_scissor_experiment(unsigned divisor);
/* Every other perf window runs with part of the raster state removed from every draw (the image is wrong on purpose):
 * 1 blending off, 2 depth writes off, 3 colour writes off. The GPU time that falls says what that part of the ROP work costs. */
void fzgx_dk_ab_experiment(int mode);
/* Diagnostic, to find where the GPU time that does not follow the pixel count goes: the perf windows cycle through five
 * kinds of frame, each named in its perf line: as the game drew it; every triangle draw cut to one triangle (the draws,
 * state changes and shader switches stay, the vertices and pixels go); every draw with a constant-colour fragment shader
 * (no TEV, no texture fetch, the vertex shaders stay); one triangle a draw with one fixed shader pair for every draw (the
 * draws and state changes stay, the shader switches go too); the same with two copies of a tiny vertex shader swapped
 * each time the game's pair changes (the switches stay, the code they fetch is tiny). */
void fzgx_dk_cost_experiment(void);

/* Frames per second, in the top right corner of the screen (1) or not (0), from the next frame on. */
void fzgx_dk_set_show_fps(int on);
/* "CPU PILOT" in the top left corner while the computer drives a player's machine (bit n of ports = port n). */
void fzgx_dk_set_pilot(unsigned ports);
/* The launcher's quit hold (Minus): the milliseconds left of total_ms while it runs, a negative left when it does not;
 * a box with the count and a bar is drawn on the screen image. Safe to call before the renderer starts. */
void fzgx_dk_set_quit_countdown(int left_ms, int total_ms);

/* Switches 16:9 (1) or 4:3 (0) from the next frame on. */
void fzgx_dk_set_wide(int wide);

/* Point size in render-target pixels for a raster state (BP 0x22 is in sixths of an EFB pixel),
 * at least 1: the value the renderer writes into XF uniform word 827. */
float fzgx_dk_point_pixels(const fzgx_fr_raster *r);

/* Frames presented so far (read from any thread). */
unsigned fzgx_dk_frames(void);

/* GPU memory in use, for the log's "mem:" line; read from any thread without a lock (a value may be a
 * frame old). Pools are the texture and EFB-copy parts of the images block. */
typedef struct fzgx_dk_mem {
    uint32_t tex_pool_used, tex_pool_size, copy_pool_used, copy_pool_size;
    unsigned tex_kind[4];          /* textures uploaded since start as RGBA8, BC1, R8, RG8 (FZGX_NT_*) */
    unsigned tex_mipped, tex_bc1_kept; /* ... with more than one level; CMPR kept RGBA8 for its transparent entry */
    unsigned textures, copies, tex_resets, copy_resets;
    unsigned blocks;                 /* live DkMemBlocks */
    uint64_t image_bytes, data_bytes, code_bytes, cmd_bytes;
} fzgx_dk_mem;
void fzgx_dk_mem_stats(fzgx_dk_mem *m);

/* The render thread's kernel handle (for the stall watchdog), INVALID_HANDLE when stopped. */
Handle fzgx_dk_thread_handle(void);
/* The vertex copy and shader key writer helpers' handles (named in the log's thread list), INVALID_HANDLE when not running. */
Handle fzgx_dk_copier_handle(void);
Handle fzgx_dk_keys_handle(void);

/* Diagnostics: replace the XF and/or TEV ubershader with a fixed shader (dbg.vert: position
 * from the attribute for a 640x480 EFB, colour 0 passed through; dbg.frag: constant red) from the
 * next frame on, to tell a pipeline fault from an ubershader one. 0 restores both. */
/* FZGX_DK_DEBUG_UBO: dbg.vert with dbg_ubo.frag, which writes the TEV and XF uniform blocks of
 * each draw's state into 8x8 cells (see the shader). */
/* FZGX_DK_DEBUG_TEX: dbg_tex.frag, texture map 0 at texture coordinate 0 without the TEV. */
enum { FZGX_DK_DEBUG_VERTEX = 1, FZGX_DK_DEBUG_FRAGMENT = 2, FZGX_DK_DEBUG_UBO = 4, FZGX_DK_DEBUG_TEX = 8 };
void fzgx_dk_debug(unsigned mode);

#endif
