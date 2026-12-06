/* The game's render path: the FIFO the game writes is decoded on the game thread (gx_gp.c),
 * recorded into frames (gx_frame.c) and drawn by the deko3d thread (gx_dk.c). Switch only. */
#ifndef FZGX_GX_GAME_H
#define FZGX_GX_GAME_H

#include <stddef.h>

/* Starts the renderer and the decoder. log takes printf-style text (one line). 0 on success. */
int fzgx_gx_game_start(int wide, int efb_scale, void (*log)(const char *fmt, ...) __attribute__((format(printf, 1, 2))));

/* Decodes everything written to the FIFO so far: once it returns, every command before the call
 * is in a recorded frame (GXFlush, GXDrawDone, and each retrace call it). Game thread only. */
void fzgx_gx_game_flush(void);

/* Drops what the FIFO holds and has not been decoded yet (GXAbortFrame). */
void fzgx_gx_game_abort(void);

/* Time the game thread spent decoding the FIFO since the previous call (ms), the number of
 * decodes and the commands' size (KiB); the counters restart. */
void fzgx_gx_game_take_stats(double *decode_ms, unsigned *calls, double *kbytes, double *wait_ms);
/* The decode profile (SD file gpu_profile) since the last call as one log line; 0 when off or empty. */
int fzgx_gx_game_take_profile(char *buf, size_t size);

/* Stops the renderer; the decoder's last unfinished frame is dropped. */
void fzgx_gx_game_stop(void);

#endif
