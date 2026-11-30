/*
 * The game's render path. The game thread decodes the FIFO at its flush points (gx_misc.c's
 * GXFlush and GXDrawDone, and each retrace): the decoder's recorder fills a frame until a display
 * copy, then hands it to the deko3d thread through the frame queue and takes the next free one.
 * Waiting for a free frame goes through the OS layer's blocking hooks, so the game's other threads
 * run meanwhile, as they did while the console's main thread waited for the GPU.
 */
#include <stdbool.h>

#include "gx_dk.h"
#include "gx_fifo.h"
#include "gx_frame.h"
#include "gx_game.h"
#include "gx_gp.h"
#include "os_port.h"

static fzgx_frame g_frames[2];
static fzgx_fq g_q;
static fzgx_gp g_gp;
static fzgx_recorder g_rec;
static bool g_running;
static void (*g_log)(const char *fmt, ...);

static fzgx_frame *frame_done(void *user, fzgx_frame *finished)
{
    (void)user;
    fzgx_fq_submit(&g_q, finished);
    return fzgx_fq_acquire(&g_q);
}

int fzgx_gx_game_start(int wide, void (*log)(const char *fmt, ...))
{
    if (g_running) return 0;
    g_log = log;
    fzgx_fq_init(&g_q, g_frames, 2);
    g_q.wait_begin = fzgx_os_block_begin;
    g_q.wait_end = fzgx_os_block_end;
    fzgx_dk_config cfg = {&g_q, NULL, NULL, log, wide};
    if (fzgx_dk_start(&cfg) != 0) {
        log("gx: renderer did not start");
        fzgx_fq_destroy(&g_q);
        return -1;
    }
    fzgx_gp_init(&g_gp);
    fzgx_recorder_init(&g_rec, &g_gp, fzgx_fq_acquire(&g_q), frame_done, NULL);
    g_running = true;
    return 0;
}

void fzgx_gx_game_flush(void)
{
    if (!g_running) return;
    size_t len;
    const uint8_t *data = fzgx_gx_fifo_data(&len);
    if (!len) return;
    if (g_gp.error) { /* decoding stopped at an unknown command: drop the stream from there */
        fzgx_gx_fifo_consume(len);
        return;
    }
    size_t used = fzgx_gp_run(&g_gp, data, len);
    fzgx_gx_fifo_consume(used);
    if (g_gp.error) g_log("gx: decoder error %d after %zu of %zu bytes; drawing stops", g_gp.error, used, len);
}

void fzgx_gx_game_abort(void)
{
    size_t len;
    fzgx_gx_fifo_data(&len);
    fzgx_gx_fifo_consume(len);
}

void fzgx_gx_game_stop(void)
{
    if (!g_running) return;
    g_running = false;
    fzgx_dk_stop();
    fzgx_gp_free(&g_gp);
    fzgx_fq_destroy(&g_q);
    fzgx_frame_free(&g_frames[0]);
    fzgx_frame_free(&g_frames[1]);
}
