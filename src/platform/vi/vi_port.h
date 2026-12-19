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

/* Frame skipping modes (the launcher's Frame skip): auto skips the drawing of a frame when the game's main
 * thread is behind its 60 Hz schedule, half skips every other frame, third two of every three. Off (the default)
 * paces as the console's retrace interrupt did. Call before the game's VIInit. */
enum { FZGX_VI_SKIP_OFF = 0, FZGX_VI_SKIP_AUTO = 1, FZGX_VI_SKIP_HALF = 2, FZGX_VI_SKIP_THIRD = 3 };
void fzgx_vi_set_frame_skip(int mode);
/* Called on the main game thread after each of its retrace waits, once the port's retrace hook has run, with
 * whether the frame that starts is skipped. */
void fzgx_vi_set_skip_callback(void (*cb)(int skip));
/* Auto frame skip also skips while the renderer's pipeline is backed up: cb returns non-zero then (it is polled once
 * a tick on the main game thread), and up to 6 frames in a row are skipped for it, where lateness alone allows 2. */
void fzgx_vi_set_backlog_callback(int (*cb)(void));
/* Frames skipped out of the main thread's ticks since the last call (both restart from zero). */
unsigned fzgx_vi_take_skipped(unsigned *ticks);

/* What the renderer needs at present time. */
typedef struct fzgx_vi_state {
    void *frame_buffer;         /* the game's current external frame buffer */
    bool black;                 /* VISetBlack(TRUE) in effect */
    unsigned tv_format;
    unsigned fb_width, xfb_height, efb_height;  /* from the last VIConfigure, 0 before it */
    unsigned retrace_count;
} fzgx_vi_state;

void fzgx_vi_get_state(fzgx_vi_state *out);

/* The deterministic mode: a retrace is one event for all the game threads (os_port.h's fzgx_os_retrace_wait),
 * VIGetRetraceCount counts those events and no longer the wall clock, each moves the game's virtual clock by
 * one period, and the retrace callbacks and the hook run on the main thread only. Set before the game starts. */
void fzgx_vi_set_deterministic(int on);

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
