/* Port side of the VI layer: the launcher's display choices, the renderer's view of the video
 * state, and the hook that lets the renderer pace retraces on the real vsync. The SDK's VI
 * functions are in vi.c, with the SDK's types. */
#ifndef FZGX_VI_PORT_H
#define FZGX_VI_PORT_H

#include <stdbool.h>

/* TV formats as the SDK reports them (VIGetTvFormat). */
enum { FZGX_VI_NTSC = 0, FZGX_VI_PAL = 1, FZGX_VI_MPAL = 2, FZGX_VI_EURGB60 = 5 };

/* A PAL disc runs as EURGB60 at 60 Hz, or PAL at 50 Hz; every other disc is NTSC at 60 Hz.
 * Call before the game's VIInit. */
void fzgx_vi_init(bool pal_disc, int refresh_hz);

/* What the renderer needs at present time. */
typedef struct fzgx_vi_state {
    void *frame_buffer;         /* the game's current external frame buffer */
    bool black;                 /* VISetBlack(TRUE) in effect */
    unsigned tv_format;
    unsigned fb_width, xfb_height, efb_height;  /* from the last VIConfigure, 0 before it */
    unsigned retrace_count;
} fzgx_vi_state;

void fzgx_vi_get_state(fzgx_vi_state *out);

/* By default VIWaitForRetrace sleeps to the next boundary of a fixed-rate clock. A renderer
 * that presents on the real vsync installs a waiter that returns after the next vsync;
 * NULL restores the clock. The waiter runs with the game's CPU handed over. */
void fzgx_vi_set_waiter(void (*wait_vsync)(void));

/* Work to run at each retrace on the game thread, after the game's own callbacks (the DVD and
 * CARD pumps): the console ran their completions from interrupts. */
void fzgx_vi_set_retrace_hook(void (*hook)(void));

/* Per thread that waits for retraces (in the order of their first wait), since the last call: the waits,
 * the average and worst time between two waits (its own work) and the average wait, in ms. The
 * counters restart. */
#define FZGX_VI_STAT_SLOTS 4
typedef struct fzgx_vi_thread_stats {
    unsigned calls;
    double work_avg_ms, work_max_ms, wait_avg_ms;
} fzgx_vi_thread_stats;
void fzgx_vi_take_stats(fzgx_vi_thread_stats out[FZGX_VI_STAT_SLOTS]);

#endif
