/*
 * The audio output thread: renders AX frames in blocks of FZGX_AX_OUT_FRAMES (20 ms), resamples
 * them from 32 to 48 kHz and queues them on the output, whose consumption paces the thread. The
 * game's AX callback thus runs every 5 ms of audio played, whatever the game's frame rate.
 *
 * Switch: audout with three blocks queued (60 ms), the thread pinned to core 2 (the game runs on
 * core 0, the renderer on core 1), above the game's priority. Host: the injected sink.
 * Everything is allocated before the thread starts.
 */
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "ax_port.h"

#ifdef __SWITCH__
#include <switch.h>
#else
#include <pthread.h>
#endif

#define BLOCK_FRAMES (FZGX_AX_OUT_FRAMES * FZGX_AX_FRAME_48K)

static fzgx_ax_resampler g_rs;
static int16_t g_frame[2 * FZGX_AX_FRAME];
static bool g_stop, g_running;

unsigned fzgx_ax_resample(fzgx_ax_resampler *rs, const int16_t *in, unsigned in_frames, int16_t *out)
{
    unsigned k = 0;
    for (unsigned t = 0; t < 3 * in_frames; t += 2, k++) {   /* t in thirds of an input sample */
        unsigned i = t / 3, f = t % 3;   /* between the stream's samples i - 1 and i of this call */
        for (int c = 0; c < 2; c++) {
            int a = i == 0 ? rs->last[c] : in[2 * (i - 1) + c], b = in[2 * i + c];
            out[2 * k + c] = (int16_t)(a + (b - a) * (int)f / 3);
        }
    }
    rs->last[0] = in[2 * (in_frames - 1)];
    rs->last[1] = in[2 * (in_frames - 1) + 1];
    return k;
}

/* Pushed mode (the deterministic mode): the game thread renders the AX frames, a fixed number per video
 * period, and the output thread only plays what is in the ring (silence when it is empty; a frame that finds
 * the ring full is rendered and not played). One writer, one reader. */
#define RING_FRAMES 64
#define AX_FRAMES_PER_SECOND 200 /* a frame is 5 ms */
static int16_t g_ring[RING_FRAMES][2 * FZGX_AX_FRAME];
static unsigned g_ring_head, g_ring_tail; /* frames written / read since the start */
static bool g_pushed;
static unsigned g_push_acc;
static int16_t g_push_frame[2 * FZGX_AX_FRAME];

void fzgx_ax_set_pushed(int on)
{
    g_push_acc = 0;
    __atomic_store_n(&g_pushed, on != 0, __ATOMIC_RELEASE);
}

unsigned fzgx_ax_push_tick(unsigned video_hz)
{
    if (!video_hz) return 0;
    unsigned n = 0;
    for (g_push_acc += AX_FRAMES_PER_SECOND; g_push_acc >= video_hz; g_push_acc -= video_hz, n++) {
        fzgx_ax_render_frame(g_push_frame);
        const unsigned head = g_ring_head, tail = __atomic_load_n(&g_ring_tail, __ATOMIC_ACQUIRE);
        if (head - tail >= RING_FRAMES) continue;
        memcpy(g_ring[head % RING_FRAMES], g_push_frame, sizeof g_push_frame);
        __atomic_store_n(&g_ring_head, head + 1, __ATOMIC_RELEASE);
    }
    return n;
}

static void next_frame(int16_t *frame)
{
    if (!__atomic_load_n(&g_pushed, __ATOMIC_ACQUIRE)) {
        fzgx_ax_render_frame(frame);
        return;
    }
    const unsigned tail = g_ring_tail;
    if (tail == __atomic_load_n(&g_ring_head, __ATOMIC_ACQUIRE)) {
        memset(frame, 0, 2 * FZGX_AX_FRAME * sizeof *frame);
        return;
    }
    memcpy(frame, g_ring[tail % RING_FRAMES], 2 * FZGX_AX_FRAME * sizeof *frame);
    __atomic_store_n(&g_ring_tail, tail + 1, __ATOMIC_RELEASE);
}

static void render_block(int16_t *out)
{
    for (int f = 0; f < FZGX_AX_OUT_FRAMES; f++) {
        next_frame(g_frame);
        fzgx_ax_resample(&g_rs, g_frame, FZGX_AX_FRAME, out + 2 * f * FZGX_AX_FRAME_48K);
    }
}

static bool stop_requested(void) { return __atomic_load_n(&g_stop, __ATOMIC_ACQUIRE); }

#ifdef __SWITCH__

#define NBUF 3
#define BUF_BYTES ((BLOCK_FRAMES * 2 * sizeof(int16_t) + 0xFFF) & ~(size_t)0xFFF)
#define WAIT_NS 100000000ull   /* the stop flag is checked at least this often */

static AudioOutBuffer g_buf[NBUF];
static Thread g_thread;

static void queue(AudioOutBuffer *b)
{
    render_block(b->buffer);
    audoutAppendAudioOutBuffer(b);
}

static void out_thread(void *arg)
{
    (void)arg;
    for (int i = 0; i < NBUF; i++) queue(&g_buf[i]);
    while (!stop_requested()) {
        AudioOutBuffer *released = NULL;
        u32 count = 0;
        Result rc = audoutWaitPlayFinish(&released, &count, WAIT_NS);
        while (R_SUCCEEDED(rc) && count > 0 && released && !stop_requested()) {
            queue(released);
            rc = audoutGetReleasedAudioOutBuffer(&released, &count);
        }
    }
}

static void free_buffers(void)
{
    for (int i = 0; i < NBUF; i++) {
        free(g_buf[i].buffer);
        g_buf[i].buffer = NULL;
    }
}

int fzgx_ax_start(void)
{
    if (g_running) return 0;
    if (R_FAILED(audoutInitialize())) return FZGX_AX_E_OUTPUT;
    if (audoutGetSampleRate() != 48000 || audoutGetChannelCount() != 2 || R_FAILED(audoutStartAudioOut())) {
        audoutExit();
        return FZGX_AX_E_OUTPUT;
    }
    for (int i = 0; i < NBUF; i++) {
        void *mem = aligned_alloc(0x1000, BUF_BYTES);
        if (!mem) {
            free_buffers();
            audoutStopAudioOut();
            audoutExit();
            return FZGX_AX_E_NOMEM;
        }
        memset(mem, 0, BUF_BYTES);
        g_buf[i] = (AudioOutBuffer){.buffer = mem, .buffer_size = BUF_BYTES,
                                    .data_size = BLOCK_FRAMES * 2 * sizeof(int16_t)};
    }
    memset(&g_rs, 0, sizeof g_rs);
    __atomic_store_n(&g_stop, false, __ATOMIC_RELEASE);
    bool created = R_SUCCEEDED(threadCreate(&g_thread, out_thread, NULL, NULL, 0x40000, 0x2B, 2));
    if (!created || R_FAILED(threadStart(&g_thread))) {
        if (created) threadClose(&g_thread);
        free_buffers();
        audoutStopAudioOut();
        audoutExit();
        return FZGX_AX_E_THREAD;
    }
    g_running = true;
    return 0;
}

void fzgx_ax_stop(void)
{
    if (!g_running) return;
    __atomic_store_n(&g_stop, true, __ATOMIC_RELEASE);
    threadWaitForExit(&g_thread);
    threadClose(&g_thread);
    audoutStopAudioOut();
    audoutExit();
    free_buffers();
    g_running = false;
}

uint32_t fzgx_ax_out_thread(void)
{
    return g_running ? g_thread.handle : 0;
}

#else

static int16_t g_block[2 * BLOCK_FRAMES];
static void (*g_sink)(const int16_t *stereo48k, unsigned frames, void *ctx);
static void *g_sink_ctx;
static pthread_t g_thread;

void fzgx_ax_set_sink(void (*sink)(const int16_t *stereo48k, unsigned frames, void *ctx), void *ctx)
{
    g_sink = sink;
    g_sink_ctx = ctx;
}

static void *out_thread(void *arg)
{
    (void)arg;
    while (!stop_requested()) {
        render_block(g_block);
        g_sink(g_block, BLOCK_FRAMES, g_sink_ctx);
    }
    return NULL;
}

int fzgx_ax_start(void)
{
    if (g_running) return 0;
    if (!g_sink) return FZGX_AX_E_NOSINK;
    memset(&g_rs, 0, sizeof g_rs);
    __atomic_store_n(&g_stop, false, __ATOMIC_RELEASE);
    if (pthread_create(&g_thread, NULL, out_thread, NULL) != 0) return FZGX_AX_E_THREAD;
    g_running = true;
    return 0;
}

void fzgx_ax_stop(void)
{
    if (!g_running) return;
    __atomic_store_n(&g_stop, true, __ATOMIC_RELEASE);
    pthread_join(g_thread, NULL);
    g_running = false;
}

uint32_t fzgx_ax_out_thread(void)
{
    return 0;
}

#endif
