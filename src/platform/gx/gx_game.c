/*
 * The game's render path. At its flush points (gx_misc.c's GXFlush, GXSetDrawSync, GXSetDrawDone
 * and each retrace) the game thread copies the FIFO into a job; the decoder's recorder fills a
 * frame until a display copy, then hands it to the deko3d thread through the frame queue and takes
 * the next free one. The decoder runs on a thread of its own (core 2): the game builds frame N+1
 * while frame N decodes, as it does on the console, whose GP runs behind the CPU (the game waits
 * for the GP only through its draw-done marker, set at the start of its loop and waited for at the
 * end). The debug option sync_decode returns to the first design, the game thread decoding at each flush
 * (waiting for a free frame then goes through the OS layer's blocking hooks, so the game's other
 * threads run meanwhile).
 */
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <switch.h>

#include "fzgx_debug.h"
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
static bool g_async;     /* the decoder runs on its own thread (below) */
static Thread g_dthread;
static void decode_main(void *arg);
static bool g_skip;      /* the game's current frame is not drawn (fzgx_gx_game_set_skip); game threads only */
static uint8_t *g_copy;
static size_t g_copy_cap;
static void (*g_log)(const char *fmt, ...);

/* Decoder cost on the game thread, since the last fzgx_gx_game_take_stats. */
static long long g_dec_ticks;
static unsigned g_dec_calls;
static size_t g_dec_bytes;
static long long g_dec_wait_ticks; /* of the decode time, spent waiting for the renderer to free a frame */
static long long g_dec_wait_total; /* the same, never reset: a draw-done event reads the part that fell between its queueing and its run */

/* Waits and gaps at or above this are logged (see frame_done and process_job): the game gives the GP one second per frame. */
#define STALL_LOG_MS 300.0

static double ticks_ms(long long ticks) { return (double)ticks * 1000.0 / (double)FZGX_TIME_BASE_HZ; }
static long long g_block_ticks;    /* the game thread's time blocked in flush_async for a free job, and how many times */
static unsigned g_block_count;

void fzgx_gx_game_take_flush_block(double *ms, unsigned *times)
{
    *ms = (double)__atomic_exchange_n(&g_block_ticks, 0, __ATOMIC_RELAXED) * 1000.0 / (double)FZGX_TIME_BASE_HZ;
    *times = __atomic_exchange_n(&g_block_count, 0, __ATOMIC_RELAXED);
}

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

void fzgx_gx_game_set_draw_cache(int on) { g_gp.no_draw_cache = !on; }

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
             "other %.1f; FIFO copy %.1f ms outside the run; %.0f draws (%.0f cache hits, %.0f on the s16 path, %.0f on the f32 path), %.0f vertices decoded, "
             "%.0f packed, %.0f state builds (%.0f new states); %.0f vertex formats kept; BP writes that changed nothing %.0f, XF words written %.0f (%.0f unchanged); "
             "timers cost %.1f ms of these figures (%.0f ns a begin+end)",
             fr, ms[FZGX_DP_RUN], ms[FZGX_DP_WAIT], ms[FZGX_DP_SWEEP], ms[FZGX_DP_FORMAT], ms[FZGX_DP_GATHER],
             ms[FZGX_DP_LOOKUP], ms[FZGX_DP_HIT], ms[FZGX_DP_VERTEX], ms[FZGX_DP_TRI], ms[FZGX_DP_STATE_BUILD],
             ms[FZGX_DP_STATE_CMP], ms[FZGX_DP_PACK], ms[FZGX_DP_INSERT], ms[FZGX_DP_BP], (double)dp.calls[FZGX_DP_BP] / fr,
             ms[FZGX_DP_XF], (double)dp.calls[FZGX_DP_XF] / fr, ms[FZGX_DP_CP], (double)dp.calls[FZGX_DP_CP] / fr,
             ms[FZGX_DP_RUN] - leaves, ms[FZGX_DP_FIFO_COPY], (double)dp.draws / fr, (double)dp.hits / fr, (double)dp.s16_draws / fr, (double)dp.f32_draws / fr,
             (double)dp.vin / fr, (double)dp.vout / fr, (double)dp.calls[FZGX_DP_STATE_BUILD] / fr, (double)dp.states_new / fr, (double)dp.fmt_reused / fr,
             (double)dp.bp_same / fr, (double)dp.xf_words / fr, (double)dp.xf_same / fr, overhead,
             dp.pair_ticks * 1e9 / hz);
    return 1;
}

unsigned fzgx_gx_game_take_formats(char (*lines)[300], unsigned max)
{
    if (!fzgx_dp_stats.on) return 0;
    fzgx_dp_format fmts[8];
    unsigned n = fzgx_dp_formats_take(fmts, max < 8 ? max : 8);
    const double ns = 1e9 / fzgx_dp_hz();
    for (unsigned i = 0; i < n; i++) {
        const fzgx_dp_format *f = &fmts[i];
        char full[3000]; /* GCC bounds each %f at its widest value; the line is cut to 300 below */
        snprintf(full, sizeof full,
                 "gx vertex format %u: %llu draws, %llu vertices (%.1f a draw), vertex decode %.0f ns a draw and %.0f ns a vertex%s: %s",
                 i + 1, (unsigned long long)f->draws, (unsigned long long)f->vertices,
                 f->draws ? (double)f->vertices / (double)f->draws : 0.0, f->draws ? (double)f->ticks * ns / (double)f->draws : 0.0,
                 f->vertices ? (double)f->ticks * ns / (double)f->vertices : 0.0, f->complex ? " [complex path]" : "", f->text);
        size_t len = strlen(full);
        if (len > 299) len = 299;
        memcpy(lines[i], full, len);
        lines[i][len] = 0;
    }
    return n;
}

/* Where the display list calls the game leaves as calls are read, for the detector of lists rewritten before the decoder reads them. */
static const uint8_t *dl_resolver(uint32_t address, uint32_t size)
{
    return fzgx_gx_addr_resolve(NULL, address, size);
}

/* How long the decoder waits for the renderer to free a frame before it takes its last one back. A frame frees in about one
 * frame time (the longest slot wait in the recent console logs is 11 ms); the game gives the GP one second, and Ryujinx held
 * its first race frame for 4.6 s. */
#define RENDERER_STALL_MS 250

/* A renderer stall in progress: when it began, and the frames the decoder did not hand over during it. */
static long long g_stall_t0;
static unsigned g_stall_dropped;

static fzgx_frame *frame_done(void *user, fzgx_frame *finished)
{
    (void)user;
    long long t0 = fzgx_platform_real_time_base();
    uint64_t tw = fzgx_dp_begin();
    fzgx_fq_submit(&g_q, finished);
    int stalled;
    fzgx_frame *next = fzgx_fq_acquire_timed(&g_q, RENDERER_STALL_MS, &stalled);
    if (!next && stalled) {
        /* No buffer was freed in RENDERER_STALL_MS: the renderer is stuck on the GPU. Waiting for it would hold the draw-done
         * event past the second the game gives the GP, and the game would reset itself. Take back the frame just submitted and
         * record the next one into it: the screen keeps the last frame drawn until the renderer frees a buffer. */
        next = fzgx_fq_take_back(&g_q);
        if (next) {
            if (!g_stall_dropped++) {
                g_stall_t0 = t0;
                g_log("gx: the renderer is stalled on the GPU: frames are not handed over until it frees a buffer");
            }
            if (next->tex_invalidated) g_rec.carry_tex_invalidated = 1;
        } else {
            next = fzgx_fq_acquire(&g_q);   /* the renderer took it, so it has freed the one before */
        }
    }
    if (next && g_stall_dropped && !stalled) {
        g_log("gx: the renderer is drawing again after %.0f ms; %u frames were not handed over",
              ticks_ms(fzgx_platform_real_time_base() - g_stall_t0), g_stall_dropped);
        g_stall_dropped = 0;
    }
    fzgx_dp_end_nested(FZGX_DP_WAIT, tw);
    long long waited = fzgx_platform_real_time_base() - t0;
    __atomic_add_fetch(&g_dec_wait_ticks, waited, __ATOMIC_RELAXED);
    __atomic_add_fetch(&g_dec_wait_total, waited, __ATOMIC_RELAXED);
    /* The counters above only grow when a wait ends, so a wait still running when a stats line is written is missing from it. */
    if (ticks_ms(waited) >= STALL_LOG_MS)
        g_log("gx: the decoder waited %.0f ms for the renderer to free a frame (display copy)", ticks_ms(waited));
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
    /* The detector of lists rewritten between their call and their decoding hashes every such list twice, once on each
     * thread: 7 % of the game thread and of the decode thread in a two-player race (console profile, 2026-12-12), and it
     * never saw a list change. It runs only when asked for. */
    if (fzgx_dbg_on(FZGX_DBG_DL_CHECK)) {
        g_gp.dl_check = fzgx_gx_dl_check;
        fzgx_gx_fifo_set_resolver(dl_resolver);
        log("gx: display lists left as calls compared at their decoding (debug option dl_check)");
    }
    if (fzgx_dbg_on(FZGX_DBG_DL_COPY_ALL)) {
        fzgx_gx_fifo_copy_all(1);
        log("gx: every display list up to 1 MiB copied at its call (debug option dl_copy_all)");
    }
    fzgx_recorder_init(&g_rec, &g_gp, fzgx_fq_acquire(&g_q), frame_done, NULL);
    if (fzgx_dbg_on(FZGX_DBG_NO_DRAW_CACHE)) {
        g_gp.draw_cached = NULL;   /* no lookup, so no draw is ever offered to the cache either */
        log("gx: draw cache off (debug option no_draw_cache)");
    }
    fzgx_gp_no_fmt_reuse = fzgx_dbg_on(FZGX_DBG_NO_FMT_REUSE);
    if (fzgx_gp_no_fmt_reuse) log("gx: vertex format key compared at every draw (debug option no_fmt_reuse)");
    if (fzgx_dbg_on(FZGX_DBG_SYNC_DECODE)) {
        log("gx: decoding on the game thread (debug option sync_decode)");
    } else if (R_FAILED(threadCreate(&g_dthread, decode_main, NULL, NULL, 0x100000, 0x2C, 2)) ||
               R_FAILED(threadStart(&g_dthread))) {
        log("gx: cannot start the decode thread, decoding on the game thread");
    } else {
        g_async = true;
        log("gx: decoding on a thread of its own, core 2 (debug option sync_decode: back on the game thread)");
    }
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

/* Runs the decoder on len bytes. Returns the bytes to drop from the stream: what it used, or all of
 * them after an error (One bad command or display list costs the draws after it in this flush, not
 * the game: the next flush starts at a command boundary. Stopping for good left the game waiting for
 * a frame that never came (the story movie's display list, 2026-12-04)). */
static size_t run_decoder(const uint8_t *data, size_t len)
{
    long long t0 = fzgx_platform_real_time_base();
    uint64_t tr = fzgx_dp_begin();
    size_t used = fzgx_gp_run(&g_gp, data, len);
    fzgx_dp_end(FZGX_DP_RUN, tr);
    __atomic_add_fetch(&g_dec_ticks, fzgx_platform_real_time_base() - t0, __ATOMIC_RELAXED);
    __atomic_add_fetch(&g_dec_calls, 1, __ATOMIC_RELAXED);
    __atomic_add_fetch(&g_dec_bytes, len, __ATOMIC_RELAXED);
    if (g_gp.error) {
        static unsigned errors;
        if (++errors <= 8)
            log_decoder_error(data, used, len);
        else if (errors == 9)
            g_log("gx: more decoder errors, not logged");
        g_gp.error = 0;
        g_gp.depth = 0;
        return len;
    }
    return used;
}

/* --- the decode thread --- */

enum { JOBS = 16 };   /* about 5 flushes a frame in the heavy scenes: with 4 the game thread blocked in flush_async for a quarter of its time (cpu_profile, console) */
typedef struct job {
    uint8_t *buf;
    size_t len, cap;
    unsigned events;   /* FZGX_GX_EV_*: what gx_misc.c does once the bytes are decoded */
    uint16_t token;
    bool discard;      /* GXAbortFrame came after it was queued */
    bool skip;         /* g_skip when the bytes were queued: their draws are not decoded */
    /* Diagnostics of a draw-done event (posted != 0): when the game thread queued it, the decoder's waits for the renderer until
     * then, the core of the game thread, and when the decoder picked the job up. */
    long long posted, waited_at_post, picked;
    int core;
} job;

static job g_jobs[JOBS];
static unsigned g_head, g_tail, g_count; /* the game thread fills g_head, the decoder empties g_tail */
static bool g_busy, g_quit;
static pthread_mutex_t g_jl = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_work = PTHREAD_COND_INITIALIZER, g_space = PTHREAD_COND_INITIALIZER,
                      g_idle = PTHREAD_COND_INITIALIZER;
/* The tail of a flush that ended inside a command, kept by the decoder for the next job. */
static uint8_t *g_left;
static size_t g_left_len, g_left_cap;

static void process_job(job *j)
{
    if (j->discard) {
        g_left_len = 0;
    } else if (j->len) {
        const uint8_t *data = j->buf;
        size_t len = j->len;
        if (g_left_len) {
            if (g_left_len + len > g_left_cap) {
                uint8_t *grown = realloc(g_left, g_left_len + len);
                if (!grown) {
                    g_log("gx: no memory to join %zu bytes to a partial command; dropped", len);
                    g_left_len = 0;
                    goto events;
                }
                g_left = grown;
                g_left_cap = g_left_len + len;
            }
            memcpy(g_left + g_left_len, data, len);
            data = g_left;
            len += g_left_len;
        }
        g_gp.skip_draws = j->skip;
        size_t used = run_decoder(data, len);
        size_t rest = len - used;
        if (rest) {
            if (data == g_left) {
                memmove(g_left, g_left + used, rest);
            } else {
                if (rest > g_left_cap) {
                    uint8_t *grown = realloc(g_left, rest);
                    if (!grown) {
                        g_log("gx: no memory to keep a partial command of %zu bytes; dropped", rest);
                        rest = 0;
                    } else {
                        g_left = grown;
                        g_left_cap = rest;
                    }
                }
                if (rest) memcpy(g_left, data + used, rest);
            }
        }
        g_left_len = rest;
    }
events:
    if (j->events) {
        /* The game gives the GP one second between its draw-done request and the flag this event sets (avsystem.c's wait), so
         * a gap near that is what the game reports as "GP WAIT Timeout". Say where it went. */
        if (j->posted) {
            long long now = fzgx_platform_real_time_base();
            double gap = ticks_ms(now - j->posted);
            if (gap >= STALL_LOG_MS) {
                pthread_mutex_lock(&g_jl);
                unsigned behind = g_count - 1;
                pthread_mutex_unlock(&g_jl);
                g_log("gx: the draw-done event ran %.0f ms after the game queued it: %.0f ms in the queue, %.0f ms decoding up to it, "
                      "%.0f ms of the gap the decoder waited for the renderer; %u jobs behind it; game thread core %d, decoder core %d",
                      gap, ticks_ms(j->picked - j->posted), ticks_ms(now - j->picked),
                      ticks_ms(__atomic_load_n(&g_dec_wait_total, __ATOMIC_RELAXED) - j->waited_at_post), behind, j->core,
                      (int)svcGetCurrentProcessorNumber());
            }
        }
        fzgx_gx_misc_event(j->events, j->token);
    }
}

static void decode_main(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&g_jl);
    for (;;) {
        while (!g_count && !g_quit) pthread_cond_wait(&g_work, &g_jl);
        if (!g_count) break;
        job *j = &g_jobs[g_tail];
        g_busy = true;
        pthread_mutex_unlock(&g_jl);
        j->picked = fzgx_platform_real_time_base();
        process_job(j);
        pthread_mutex_lock(&g_jl);
        g_tail = (g_tail + 1) % JOBS;
        g_count--;
        g_busy = false;
        pthread_cond_broadcast(&g_space);
        pthread_cond_broadcast(&g_idle);
    }
    pthread_mutex_unlock(&g_jl);
}

/* Waits until the decoder has run every job queued so far. Blocks through the OS layer, so the game's
 * other threads run meanwhile. */
static void drain(void)
{
    pthread_mutex_lock(&g_jl);
    if (!g_count && !g_busy) {
        pthread_mutex_unlock(&g_jl);
        return;
    }
    pthread_mutex_unlock(&g_jl);
    fzgx_os_block_begin();
    pthread_mutex_lock(&g_jl);
    while (g_count || g_busy) pthread_cond_wait(&g_idle, &g_jl);
    pthread_mutex_unlock(&g_jl);
    fzgx_os_block_end();
}

/* Hands the FIFO's bytes, and an event to run after them, to the decoder. Game threads only (they
 * take turns, so the job at g_head is the caller's alone). */
static void flush_async(unsigned events, uint16_t token)
{
    for (;;) {
        pthread_mutex_lock(&g_jl);
        if (g_count < JOBS) break;
        pthread_mutex_unlock(&g_jl);
        long long tb = fzgx_platform_real_time_base();
        fzgx_os_block_begin();
        pthread_mutex_lock(&g_jl);
        while (g_count == JOBS) pthread_cond_wait(&g_space, &g_jl);
        pthread_mutex_unlock(&g_jl);
        fzgx_os_block_end();
        __atomic_add_fetch(&g_block_ticks, fzgx_platform_real_time_base() - tb, __ATOMIC_RELAXED);
        __atomic_add_fetch(&g_block_count, 1, __ATOMIC_RELAXED);
    }
    pthread_mutex_unlock(&g_jl);
    size_t len;
    const uint8_t *fifo = fzgx_gx_fifo_data(&len);
    if (!len && !events) return;
    job *j = &g_jobs[g_head];
    if (len > j->cap) {
        uint8_t *grown = realloc(j->buf, len);
        if (!grown) {
            g_log("gx: no memory to decode %zu bytes; dropped", len);
            fzgx_gx_fifo_consume(len);
            len = 0;
            if (!events) return;
        } else {
            j->buf = grown;
            j->cap = len;
        }
    }
    if (len) {
        uint64_t tf = fzgx_dp_begin();
        memcpy(j->buf, fifo, len);
        fzgx_dp_end(FZGX_DP_FIFO_COPY, tf);
        fzgx_gx_fifo_consume(len);
    }
    j->len = len;
    j->events = events;
    j->token = token;
    j->discard = false;
    j->skip = g_skip;
    j->posted = (events & FZGX_GX_EV_DONE) ? fzgx_platform_real_time_base() : 0;
    j->waited_at_post = __atomic_load_n(&g_dec_wait_total, __ATOMIC_RELAXED);
    j->core = (int)svcGetCurrentProcessorNumber();
    pthread_mutex_lock(&g_jl);
    g_head = (g_head + 1) % JOBS;
    g_count++;
    pthread_cond_signal(&g_work);
    pthread_mutex_unlock(&g_jl);
}

/* The first design: the game thread decodes at the flush. */
static void flush_sync(void)
{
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
    g_flushing = true;
    g_gp.skip_draws = g_skip;
    size_t used = run_decoder(g_copy, len);
    g_flushing = false;
    /* After an error run_decoder gives all of it up: the next flush starts at a command boundary. */
    fzgx_gx_fifo_consume(used);
}

int fzgx_gx_game_async(void) { return g_async; }

static bool g_det;
void fzgx_gx_game_set_deterministic(int on) { g_det = on != 0; }
int fzgx_gx_game_deterministic(void) { return g_det; }

void fzgx_gx_game_set_skip(int skip) { g_skip = skip != 0; }

/* Jobs waiting for the decoder at which the pipeline counts as backed up: the decoder is behind by more than a frame
 * (a frame is a few flushes), waiting for a free frame while the render thread waits for the GPU, or just slow, and the
 * game thread is about to block at its next flush (the queue holds JOBS). One fewer than that is a lag of a moment. */
#define BACKLOG_JOBS (JOBS - 1)

uint32_t fzgx_gx_game_decode_handle(void) { return g_async ? g_dthread.handle : INVALID_HANDLE; }

int fzgx_gx_game_backlog(void) { return __atomic_load_n(&g_count, __ATOMIC_RELAXED) >= BACKLOG_JOBS; }

void fzgx_gx_game_flush(void)
{
    if (!g_running) return;
    if (g_async)
        flush_async(0, 0);
    else
        flush_sync();
}

void fzgx_gx_game_flush_event(unsigned events, unsigned short token)
{
    if (!g_running || !g_async) return;
    flush_async(events, token);
}

void fzgx_gx_game_drain(void)
{
    if (g_running && g_async) drain();
}

void fzgx_gx_game_abort(void)
{
    if (g_async) {
        /* What the decoder has not started is dropped with the FIFO's own bytes. */
        pthread_mutex_lock(&g_jl);
        for (unsigned i = g_busy ? 1 : 0; i < g_count; i++) g_jobs[(g_tail + i) % JOBS].discard = true;
        pthread_mutex_unlock(&g_jl);
    }
    size_t len;
    fzgx_gx_fifo_data(&len);
    fzgx_gx_fifo_consume(len);
}

void fzgx_gx_game_stop(void)
{
    if (!g_running) return;
    if (g_async) {
        drain();
        pthread_mutex_lock(&g_jl);
        g_quit = true;
        pthread_cond_signal(&g_work);
        pthread_mutex_unlock(&g_jl);
        threadWaitForExit(&g_dthread);
        threadClose(&g_dthread);
        g_async = false;
        for (int i = 0; i < JOBS; i++) {
            free(g_jobs[i].buf);
            memset(&g_jobs[i], 0, sizeof g_jobs[i]);
        }
        free(g_left);
        g_left = NULL;
        g_left_len = g_left_cap = 0;
        g_head = g_tail = g_count = 0;
        g_quit = false;
    }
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
