/* The game's render path: the FIFO the game writes is decoded on the game thread (gx_gp.c),
 * recorded into frames (gx_frame.c) and drawn by the deko3d thread (gx_dk.c). Switch only. */
#ifndef FZGX_GX_GAME_H
#define FZGX_GX_GAME_H

#include <stddef.h>
#include <stdint.h>

/* Starts the renderer and the decoder. log takes printf-style text (one line). 0 on success. */
int fzgx_gx_game_start(int wide, int efb_scale, void (*log)(const char *fmt, ...) __attribute__((format(printf, 1, 2))));

/* Hands everything written to the FIFO so far to the decoder (GXFlush, GXSetDrawSync, GXSetDrawDone and each
 * retrace call it). With the decode thread (the default) it returns once the bytes are copied; with the SD file
 * sync_decode it returns once they are decoded. Game threads only. */
void fzgx_gx_game_flush(void);

/* From the next flush on, the frame being built is not drawn: its primitives are skipped by the decoder, and its
 * EFB copies and display copy are not recorded, so the screen keeps the last frame shown. Set from the retrace
 * hook, once the frame that ended there is flushed; game threads only. */
void fzgx_gx_game_set_skip(int skip);

/* 1 when the decode thread's queue is backing up (its frames wait for the render thread, which waits for the GPU): the
 * game thread's next flushes would block. Always 0 without the decode thread. The VI layer's auto frame skip reads it. */
int fzgx_gx_game_backlog(void);
/* The decode thread's kernel handle (0xFFFFFFFF, libnx's INVALID_HANDLE, when the decoder runs on the game thread), for the CPU
 * profiler. */
uint32_t fzgx_gx_game_decode_handle(void);

/* 1 when the decoder runs on its own thread. */
int fzgx_gx_game_async(void);
/* The deterministic mode: the token and draw-done handlers run on the game thread at the call that sends
 * them (gx_misc.c), not on the decode thread when it reaches them, so the game sees them at the same point
 * of its code in every run. The decoder still works on its own thread. */
void fzgx_gx_game_set_deterministic(int on);
int fzgx_gx_game_deterministic(void);
/* Events the decode thread runs after the bytes that precede them (gx_misc.c's PE token and draw-done). */
enum { FZGX_GX_EV_TOKEN = 1, FZGX_GX_EV_DONE = 2 };
/* Like fzgx_gx_game_flush, with an event to run after the bytes; only with the decode thread (does nothing
 * without). */
void fzgx_gx_game_flush_event(unsigned events, unsigned short token);
/* Waits until every byte handed over so far is decoded and its events have run (GXDrawDone); no-op without the
 * decode thread. Game threads only. */
void fzgx_gx_game_drain(void);
/* Implemented by gx_misc.c, called on the decode thread. */
void fzgx_gx_misc_event(unsigned events, unsigned short token);

/* Drops what the FIFO holds and has not been decoded yet (GXAbortFrame). */
void fzgx_gx_game_abort(void);

/* Time the game thread spent decoding the FIFO since the previous call (ms), the number of
 * decodes and the commands' size (KiB); the counters restart. */
void fzgx_gx_game_take_stats(double *decode_ms, unsigned *calls, double *kbytes, double *wait_ms);
/* Since the last call: the time the game thread spent blocked in a flush because the decoder's job queue was full, and how often. */
void fzgx_gx_game_take_flush_block(double *ms, unsigned *times);
/* The decoded draw cache on or off from the next draw (callable from any thread): the A/B of debug option draw_cache_ab. */
void fzgx_gx_game_set_draw_cache(int on);
/* The decode profile (SD file gpu_profile) since the last call as one log line; 0 when off or empty. */
int fzgx_gx_game_take_profile(char *buf, size_t size);
/* The vertex formats the draws of the profiled window used, one log line each (most drawn first, at most max); 0 when the
 * profile is off. */
unsigned fzgx_gx_game_take_formats(char (*lines)[300], unsigned max);

/* Stops the renderer; the decoder's last unfinished frame is dropped. */
void fzgx_gx_game_stop(void);

#endif
