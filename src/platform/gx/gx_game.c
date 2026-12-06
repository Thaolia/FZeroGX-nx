/*
 * The game's render path. The game thread decodes the FIFO at its flush points (gx_misc.c's
 * GXFlush and GXDrawDone, and each retrace): the decoder's recorder fills a frame until a display
 * copy, then hands it to the deko3d thread through the frame queue and takes the next free one.
 * Waiting for a free frame goes through the OS layer's blocking hooks, so the game's other threads
 * run meanwhile, as they did while the console's main thread waited for the GPU.
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gx_addr.h"
#include "gx_dk.h"
#include "gx_fifo.h"
#include "gx_frame.h"
#include "gx_game.h"
#include "gx_gp.h"
#include "fzgx_platform.h"
#include "os_port.h"

static fzgx_frame g_frames[2];
static fzgx_fq g_q;
static fzgx_gp g_gp;
static fzgx_recorder g_rec;
static bool g_running;
static bool g_flushing;
static uint8_t *g_copy;
static size_t g_copy_cap;
static void (*g_log)(const char *fmt, ...);

/* Decoder cost on the game thread, since the last fzgx_gx_game_take_stats. */
static long long g_dec_ticks;
static unsigned g_dec_calls;
static size_t g_dec_bytes;
static long long g_dec_wait_ticks; /* of the decode time, spent waiting for the renderer to free a frame */

void fzgx_gx_game_take_stats(double *decode_ms, unsigned *calls, double *kbytes, double *wait_ms)
{
    long long waited = __atomic_exchange_n(&g_dec_wait_ticks, 0, __ATOMIC_RELAXED);
    *wait_ms = (double)waited * 1000.0 / (double)FZGX_TIME_BASE_HZ;
    long long ticks = __atomic_exchange_n(&g_dec_ticks, 0, __ATOMIC_RELAXED);
    unsigned n = __atomic_exchange_n(&g_dec_calls, 0, __ATOMIC_RELAXED);
    size_t bytes = __atomic_exchange_n(&g_dec_bytes, 0, __ATOMIC_RELAXED);
    *decode_ms = (double)ticks * 1000.0 / (double)FZGX_TIME_BASE_HZ;
    *calls = n;
    *kbytes = (double)bytes / 1024.0;
}

/* The decode profile since the last call, as one log line (frames = display copies); 0 when it is off or
 * no frame ended. Milliseconds are per frame; "other" is the run's time no bucket covers. */
int fzgx_gx_game_take_profile(char *buf, size_t size)
{
    if (!fzgx_dp_stats.on) return 0;
    fzgx_dp dp;
    fzgx_dp_take(&dp);
    if (!dp.frames) return 0;
    double hz = fzgx_dp_hz(), fr = (double)dp.frames;
    double ms[FZGX_DP_COUNT];
    for (int i = 0; i < FZGX_DP_COUNT; i++) ms[i] = (double)dp.ticks[i] * 1000.0 / hz / fr;
    double leaves = 0;
    for (int i = FZGX_DP_FORMAT; i < FZGX_DP_COUNT; i++) leaves += ms[i];
    leaves += ms[FZGX_DP_WAIT] + ms[FZGX_DP_SWEEP];
    double overhead = 0, calls = 0;
    for (int i = 0; i < FZGX_DP_COUNT; i++)
        if (i != FZGX_DP_FIFO_COPY && i != FZGX_DP_RUN) calls += (double)dp.calls[i];
    overhead = calls * dp.pair_ticks * 1000.0 / hz / fr;
    snprintf(buf, size,
             "gx decode profile per frame (%.0f frames): run %.1f ms = wait for the renderer %.1f, cache sweep %.1f, format %.1f, "
             "gather %.1f, cache lookup %.1f, cache hit copy %.1f, vertex decode %.1f, triangulate %.1f, state build %.1f, "
             "state compare+copy %.1f, pack %.1f, cache insert %.1f, BP %.1f (%.0f writes), XF %.1f (%.0f), CP %.1f (%.0f), "
             "other %.1f; FIFO copy %.1f ms outside the run; %.0f draws (%.0f cache hits), %.0f vertices decoded, "
             "%.0f packed, %.0f state builds; timers cost %.1f ms of these figures (%.0f ns a begin+end)",
             fr, ms[FZGX_DP_RUN], ms[FZGX_DP_WAIT], ms[FZGX_DP_SWEEP], ms[FZGX_DP_FORMAT], ms[FZGX_DP_GATHER],
             ms[FZGX_DP_LOOKUP], ms[FZGX_DP_HIT], ms[FZGX_DP_VERTEX], ms[FZGX_DP_TRI], ms[FZGX_DP_STATE_BUILD],
             ms[FZGX_DP_STATE_CMP], ms[FZGX_DP_PACK], ms[FZGX_DP_INSERT], ms[FZGX_DP_BP], (double)dp.calls[FZGX_DP_BP] / fr,
             ms[FZGX_DP_XF], (double)dp.calls[FZGX_DP_XF] / fr, ms[FZGX_DP_CP], (double)dp.calls[FZGX_DP_CP] / fr,
             ms[FZGX_DP_RUN] - leaves, ms[FZGX_DP_FIFO_COPY], (double)dp.draws / fr, (double)dp.hits / fr,
             (double)dp.vin / fr, (double)dp.vout / fr, (double)dp.calls[FZGX_DP_STATE_BUILD] / fr, overhead,
             dp.pair_ticks * 1e9 / hz);
    return 1;
}

static fzgx_frame *frame_done(void *user, fzgx_frame *finished)
{
    (void)user;
    long long t0 = fzgx_platform_get_time_base();
    uint64_t tw = fzgx_dp_begin();
    fzgx_fq_submit(&g_q, finished);
    fzgx_frame *next = fzgx_fq_acquire(&g_q);
    fzgx_dp_end_nested(FZGX_DP_WAIT, tw);
    __atomic_add_fetch(&g_dec_wait_ticks, fzgx_platform_get_time_base() - t0, __ATOMIC_RELAXED);
    return next;
}

int fzgx_gx_game_start(int wide, int efb_scale, void (*log)(const char *fmt, ...))
{
    if (g_running) return 0;
    g_log = log;
    fzgx_fq_init(&g_q, g_frames, 2);
    g_q.wait_begin = fzgx_os_block_begin;
    g_q.wait_end = fzgx_os_block_end;
    fzgx_dk_config cfg = {&g_q, NULL, NULL, log, wide, efb_scale};
    if (fzgx_dk_start(&cfg) != 0) {
        log("gx: renderer did not start");
        fzgx_fq_destroy(&g_q);
        return -1;
    }
    fzgx_gp_init(&g_gp);
    /* CALL_DL targets and indexed vertex arrays carry GX addresses: without the map the decoder
     * stops at the first display list (the menu's models were the first to call one). */
    g_gp.resolve = fzgx_gx_addr_resolve;
    fzgx_recorder_init(&g_rec, &g_gp, fzgx_fq_acquire(&g_q), frame_done, NULL);
    g_running = true;
    return 0;
}

static void log_decoder_error(const uint8_t *data, size_t used, size_t len)
{
    static const char *const what[] = {"", "unknown command", "array not set", "display list not mapped",
                                       "out of memory"};
    int e = g_gp.error;
    g_log("gx: decoder error %d (%s, %#x, size %#x) after %zu of %zu bytes; the rest of this flush is dropped", e,
          e > 0 && e < (int)(sizeof what / sizeof what[0]) ? what[e] : "?", (unsigned)g_gp.error_detail,
          (unsigned)g_gp.error_size, used, len);
    if (e == FZGX_GP_ERR_OPCODE) {
        const uint8_t *b = g_gp.error_bytes;
        g_log("gx:   at %#x of %s %u: %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x",
              (unsigned)g_gp.error_pos, g_gp.error_depth ? "display list, depth" : "the FIFO, depth", g_gp.error_depth,
              b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]);
        /* In the FIFO, what led there: the commands before it (before the CALL_DL of the list it is
         * in), 16 bytes a line, up to 128. */
        if (g_gp.error_depth) {
            g_log("gx:   in the display list at GX address %#x, %u bytes, called from FIFO offset %u", (unsigned)g_gp.dl_address,
                  (unsigned)g_gp.dl_size, (unsigned)g_gp.dl_pos);
        }
        {
            size_t end = g_gp.error_depth ? g_gp.dl_pos : g_gp.error_pos;
            size_t from = end > 128 ? end - 128 : 0;
            for (size_t o = from; o < end && o < len; o += 16) {
                char line[16 * 3 + 1];
                size_t n = 0;
                for (size_t k = o; k < o + 16 && k < end && k < len; k++)
                    n += (size_t)snprintf(line + n, sizeof line - n, "%02x ", data[k]);
                line[n] = 0;
                g_log("gx:   FIFO %#06zx: %s", o, line);
            }
        }
    }
}

void fzgx_gx_game_flush(void)
{
    if (!g_running) return;
    /* Decoding can wait for a free frame, and the game's other threads run meanwhile: one may write
     * more commands (the FIFO may then move in memory) or flush again. So the decoder reads a copy
     * of what is there now, and a flush that starts during another one returns at once; commands
     * written meanwhile stay queued after the ones decoded, for the next flush. */
    if (g_flushing) return;
    size_t len;
    const uint8_t *fifo = fzgx_gx_fifo_data(&len);
    if (!len) return;
    if (len > g_copy_cap) {
        uint8_t *grown = realloc(g_copy, len);
        if (!grown) {
            g_log("gx: no memory to decode %zu bytes; dropped", len);
            fzgx_gx_fifo_consume(len);
            return;
        }
        g_copy = grown;
        g_copy_cap = len;
    }
    uint64_t tf = fzgx_dp_begin();
    memcpy(g_copy, fifo, len);
    fzgx_dp_end(FZGX_DP_FIFO_COPY, tf);
    const uint8_t *data = g_copy;
    g_flushing = true;
    long long t0 = fzgx_platform_get_time_base();
    uint64_t tr = fzgx_dp_begin();
    size_t used = fzgx_gp_run(&g_gp, data, len);
    fzgx_dp_end(FZGX_DP_RUN, tr);
    __atomic_add_fetch(&g_dec_ticks, fzgx_platform_get_time_base() - t0, __ATOMIC_RELAXED);
    __atomic_add_fetch(&g_dec_calls, 1, __ATOMIC_RELAXED);
    __atomic_add_fetch(&g_dec_bytes, len, __ATOMIC_RELAXED);
    g_flushing = false;
    fzgx_gx_fifo_consume(used);
    if (g_gp.error) {
        static unsigned errors;
        if (++errors <= 8)
            log_decoder_error(data, used, len);
        else if (errors == 9)
            g_log("gx: more decoder errors, not logged");
        /* One bad command or display list costs the draws after it in this flush, not the game: the
         * next flush starts at a command boundary. Stopping for good left the game waiting for a
         * frame that never came (the story movie's display list, 2026-12-04). */
        fzgx_gx_fifo_consume(len - used);
        g_gp.error = 0;
        g_gp.depth = 0;
    }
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
    free(g_copy);
    g_copy = NULL;
    g_copy_cap = 0;
}
