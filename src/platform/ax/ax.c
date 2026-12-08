/*
 * The SDK's AX library for the port: 64 voices mixed in C where the console's DSP mixed them.
 *
 * A voice is the game's AXVPB (retail layout, ax_sdk.h). The setters write its parameter block
 * (AXPB) as the SDK does, and the renderer reads that block every 5 ms frame and writes back what
 * the DSP wrote back: the current address, the decoder history, the resampler phase and history,
 * the ramped volumes, and the stop state at the end of a sample that does not loop.
 *
 * Per voice and output sample: the source is resampled by its 16.16 ratio with linear
 * interpolation between the two last decoded samples (the polyphase filters of the 4-tap types
 * are not reproduced; type NONE holds the older sample), scaled by the envelope volume, then
 * added to the main, aux A and aux B buses (left, right, surround), each with its own volume.
 * Volumes are 1.15 fixed point (0x8000 = unity) with a signed per-sample delta. Formats: DSP-ADPCM
 * (8-byte frames, a predictor/scale header and 14 nibbles, addresses in nibbles), PCM16
 * (addresses in samples, host byte order: its producer is the ADX decoder, which writes native
 * samples) and PCM8 (addresses in bytes). Sample data is read from ARAM. ITD and the low-pass
 * filter are not rendered.
 *
 * After the voices, each aux bus goes through its callback (an AXFX effect) and is added back to
 * the main bus; a bus without callback is dropped, as on the console. Then the game's frame
 * callback runs. The surround channel is folded into left and right at -3 dB: the output is
 * stereo.
 */
#include <pthread.h>
#include <stdbool.h>
#include <string.h>

#include "ar_port.h"
#include "ax_internal.h"
#include "ax_port.h"
#include "ax_sdk.h"

enum { BUS_MAIN, BUS_AUXA, BUS_AUXB, NBUS };
enum { CH_L, CH_R, CH_S, NCH };

static AXVPB g_vpb[AX_MAX_VOICES];
static struct { AXVoiceCallback drop; u32 stamp; } g_voice[AX_MAX_VOICES];
static u32 g_free[AX_MAX_VOICES], g_nfree;   /* free voices, last freed first */
static u32 g_stamp;                          /* acquisition order, for stealing the oldest */
static AXCallback g_frame_cb;
static AXAuxCallback g_aux_cb[2];
static void *g_aux_ctx[2];
static u32 g_mode;
static void (*g_irq_enter)(void), (*g_irq_leave)(void);

static s32 g_bus[NBUS][NCH][AX_FRAME_SAMPLES];   /* the renderer's only buffers */

/* fzgx_ax_take_stats' accumulators; written by the renderer, read and cleared under the AX lock. */
static struct {
    uint32_t frames, clipped, voices_stream, voices_normal, peak_stream, peak_normal, peak_out;
    uint64_t sum_stream, sum_normal;
} g_stats;
/* The same window, voice by voice (a slot is reused when a voice is freed and acquired again: its figures then add up). */
static struct {
    uint32_t frames, peak, ratio;
    uint64_t sum;
    uint16_t ve, mix_l, mix_r;
    uint8_t format, type;
} g_vstat[AX_MAX_VOICES];

/* --- lock --------------------------------------------------------------------------------- */

static pthread_mutex_t g_lock_m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_lock_c = PTHREAD_COND_INITIALIZER;
static pthread_t g_lock_owner;
static int g_lock_depth;

void fzgx_ax_lock(void)
{
    pthread_mutex_lock(&g_lock_m);
    pthread_t me = pthread_self();
    if (g_lock_depth && pthread_equal(g_lock_owner, me)) {
        g_lock_depth++;
    } else {
        while (g_lock_depth) pthread_cond_wait(&g_lock_c, &g_lock_m);
        g_lock_owner = me;
        g_lock_depth = 1;
    }
    pthread_mutex_unlock(&g_lock_m);
}

void fzgx_ax_unlock(void)
{
    pthread_mutex_lock(&g_lock_m);
    if (--g_lock_depth == 0) pthread_cond_signal(&g_lock_c);
    pthread_mutex_unlock(&g_lock_m);
}

void fzgx_ax_set_irq_lock(void (*enter)(void), void (*leave)(void))
{
    fzgx_ax_lock();
    g_irq_enter = enter;
    g_irq_leave = leave;
    fzgx_ax_unlock();
}

/* --- voices -------------------------------------------------------------------------------- */

static void reset_all(void)
{
    memset(g_vpb, 0, sizeof g_vpb);
    memset(g_voice, 0, sizeof g_voice);
    for (u32 i = 0; i < AX_MAX_VOICES; i++) {
        g_vpb[i].index = i;
        g_free[i] = AX_MAX_VOICES - 1 - i;   /* voice 0 is handed out first */
    }
    g_nfree = AX_MAX_VOICES;
    g_frame_cb = NULL;
    g_aux_cb[0] = g_aux_cb[1] = NULL;
    g_aux_ctx[0] = g_aux_ctx[1] = NULL;
}

void AXInit(void)
{
    fzgx_ax_lock();
    reset_all();
    g_mode = 0;
    fzgx_ax_unlock();
}

void AXQuit(void)
{
    fzgx_ax_lock();
    reset_all();
    fzgx_ax_unlock();
}

void fn_80020724(void) {}

static u32 clamp_priority(u32 p) { return p == 0 ? 1 : p >= AX_PRIORITY_STACKS ? AX_PRIORITY_STACKS - 1 : p; }

/* A free voice if there is one, else the oldest voice of the lowest priority below the caller's,
 * whose owner is told through its drop callback, as the SDK does. */
AXVPB *AXAcquireVoice(u32 priority, AXVoiceCallback callback, u32 userContext)
{
    priority = clamp_priority(priority);
    fzgx_ax_lock();
    AXVPB *v = NULL;
    if (g_nfree) {
        v = &g_vpb[g_free[--g_nfree]];
    } else {
        for (u32 i = 0; i < AX_MAX_VOICES; i++) {
            AXVPB *c = &g_vpb[i];
            if (c->priority >= priority) continue;
            if (!v || c->priority < v->priority ||
                (c->priority == v->priority && g_voice[i].stamp < g_voice[v->index].stamp))
                v = c;
        }
        if (v && g_voice[v->index].drop) g_voice[v->index].drop(v);
    }
    if (v) {
        memset(&v->pb, 0, sizeof v->pb);
        v->priority = priority;
        v->userContext = userContext;
        g_voice[v->index].drop = callback;
        g_voice[v->index].stamp = ++g_stamp;
    }
    fzgx_ax_unlock();
    return v;
}

void AXFreeVoice(AXVPB *voice)
{
    fzgx_ax_lock();
    if (voice->priority != 0) {
        voice->priority = 0;
        memset(&voice->pb, 0, sizeof voice->pb);
        g_voice[voice->index].drop = NULL;
        g_free[g_nfree++] = voice->index;
    }
    fzgx_ax_unlock();
}

void AXSetVoicePriority(AXVPB *voice, u32 priority)
{
    fzgx_ax_lock();
    if (voice->priority != 0) {
        voice->priority = clamp_priority(priority);
        g_voice[voice->index].stamp = ++g_stamp;
    }
    fzgx_ax_unlock();
}

void AXRegisterCallback(AXCallback callback)
{
    fzgx_ax_lock();
    g_frame_cb = callback;
    fzgx_ax_unlock();
}

void AXRegisterAuxACallback(AXAuxCallback callback, void *context)
{
    fzgx_ax_lock();
    g_aux_cb[0] = callback;
    g_aux_ctx[0] = context;
    fzgx_ax_unlock();
}

void AXRegisterAuxBCallback(AXAuxCallback callback, void *context)
{
    fzgx_ax_lock();
    g_aux_cb[1] = callback;
    g_aux_ctx[1] = context;
    fzgx_ax_unlock();
}

/* The output is stereo whatever the mode; the mode is kept for AXGetMode. */
void AXSetMode(u32 mode)
{
    fzgx_ax_lock();
    g_mode = mode;
    fzgx_ax_unlock();
}

u32 AXGetMode(void)
{
    fzgx_ax_lock();
    u32 mode = g_mode;
    fzgx_ax_unlock();
    return mode;
}

/* The port has no DSP timings to profile: no frame is ever recorded. */
void AXInitProfile(AXPROFILE *profile, u32 maxProfiles)
{
    (void)profile;
    (void)maxProfiles;
}

u32 AXGetProfile(void) { return 0; }

/* The output thread (ax_out.c) takes the audio interface's place. */
void AIInit(u8 *stack) { (void)stack; }

/* --- parameter setters --------------------------------------------------------------------- */

void AXSetVoiceSrcType(AXVPB *voice, u32 type)
{
    fzgx_ax_lock();
    AXPB *pb = &voice->pb;
    switch (type) {
    case AX_SRC_TYPE_NONE: pb->srcSelect = AX_PB_SRCSEL_NONE; break;
    case AX_SRC_TYPE_LINEAR: pb->srcSelect = AX_PB_SRCSEL_LINEAR; break;
    case AX_SRC_TYPE_4TAP_8K:
    case AX_SRC_TYPE_4TAP_12K:
    case AX_SRC_TYPE_4TAP_16K:
        pb->srcSelect = AX_PB_SRCSEL_POLYPHASE;
        pb->coefSelect = (u16)(type - AX_SRC_TYPE_4TAP_8K);
        break;
    }
    fzgx_ax_unlock();
}

void AXSetVoiceState(AXVPB *voice, u16 state)
{
    fzgx_ax_lock();
    voice->pb.state = state;
    fzgx_ax_unlock();
}

void AXSetVoiceItdOn(AXVPB *voice)
{
    fzgx_ax_lock();
    AXPBITD *itd = &voice->pb.itd;
    itd->flag = 1;
    itd->shiftL = itd->shiftR = itd->targetShiftL = itd->targetShiftR = 0;
    fzgx_ax_unlock();
}

void AXSetVoiceItdTarget(AXVPB *voice, u16 lShift, u16 rShift)
{
    fzgx_ax_lock();
    voice->pb.itd.targetShiftL = lShift;
    voice->pb.itd.targetShiftR = rShift;
    fzgx_ax_unlock();
}

/* For a PCM format the SDK also clears the ADPCM coefficients and sets the unity gain. */
void AXSetVoiceAddr(AXVPB *voice, const AXPBADDR *addr)
{
    fzgx_ax_lock();
    AXPB *pb = &voice->pb;
    pb->addr = *addr;
    if (addr->format == AX_PB_FORMAT_PCM16 || addr->format == AX_PB_FORMAT_PCM8) {
        memset(&pb->adpcm, 0, sizeof pb->adpcm);
        pb->adpcm.gain = addr->format == AX_PB_FORMAT_PCM16 ? 0x0800 : 0x0100;
    }
    fzgx_ax_unlock();
}

void AXSetVoiceAdpcm(AXVPB *voice, const AXPBADPCM *adpcm)
{
    fzgx_ax_lock();
    voice->pb.adpcm = *adpcm;
    fzgx_ax_unlock();
}

void AXSetVoiceSrc(AXVPB *voice, const AXPBSRC *src)
{
    fzgx_ax_lock();
    voice->pb.src = *src;
    fzgx_ax_unlock();
}

/* 16.16 fixed point, at most 4.0. */
void AXSetVoiceSrcRatio(AXVPB *voice, f32 ratio)
{
    f32 r = ratio * 65536.0f;
    u32 fixed = r <= 0.0f ? 0 : r >= (f32)0x40000 ? 0x40000 : (u32)r;
    fzgx_ax_lock();
    voice->pb.src.ratioHi = (u16)(fixed >> 16);
    voice->pb.src.ratioLo = (u16)fixed;
    fzgx_ax_unlock();
}

void AXSetVoiceAdpcmLoop(AXVPB *voice, const AXPBADPCMLOOP *loop)
{
    fzgx_ax_lock();
    voice->pb.adpcmLoop = *loop;
    fzgx_ax_unlock();
}

/* --- renderer ------------------------------------------------------------------------------ */

static s32 clamp16(s64 v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (s32)v; }
static u32 hilo(u16 hi, u16 lo) { return (u32)hi << 16 | lo; }

static u8 aram_byte(const u8 *aram, u32 offset) { return offset < FZGX_AR_SIZE ? aram[offset] : 0; }

typedef struct decoder {
    const u8 *aram;
    AXPB *pb;
    u32 cur, end, loop;
    bool stopped;
} decoder;

/* The sample at the current address, then the address advanced: past the end it goes back to
 * the loop start (an ADPCM loop also restores the predictor/scale, and for a non-streamed sound
 * the decoder history) or the voice stops. */
static s32 next_sample(decoder *d)
{
    if (d->stopped) return 0;
    AXPB *pb = d->pb;
    u32 a = d->cur;
    s32 s = 0;
    switch (pb->addr.format) {
    case AX_PB_FORMAT_ADPCM: {
        if ((a & 15) == 0) {
            pb->adpcm.pred_scale = aram_byte(d->aram, a >> 1);
            a += 2;
        }
        u8 byte = aram_byte(d->aram, a >> 1);
        s32 nibble = (a & 1) ? (byte & 15) : (byte >> 4);
        if (nibble >= 8) nibble -= 16;
        u32 ps = pb->adpcm.pred_scale;
        s64 c1 = (s16)pb->adpcm.a[(ps >> 4) & 7][0], c2 = (s16)pb->adpcm.a[(ps >> 4) & 7][1];
        s64 v = (s64)nibble * (1 << (ps & 15)) * 2048 + 1024 + c1 * (s16)pb->adpcm.yn1 + c2 * (s16)pb->adpcm.yn2;
        s = clamp16(v >> 11);
        pb->adpcm.yn2 = pb->adpcm.yn1;
        pb->adpcm.yn1 = (u16)s;
        break;
    }
    case AX_PB_FORMAT_PCM16: {
        u32 o = a * 2;
        int16_t v = 0;
        if (o <= FZGX_AR_SIZE - 2) memcpy(&v, d->aram + o, 2);
        s = v;
        break;
    }
    case AX_PB_FORMAT_PCM8:
        s = (s8)aram_byte(d->aram, a) * 256;
        break;
    }
    if (a == d->end) {
        if (pb->addr.loopFlag) {
            a = d->loop;
            if (pb->addr.format == AX_PB_FORMAT_ADPCM) {
                pb->adpcm.pred_scale = pb->adpcmLoop.loop_pred_scale;
                if (pb->type == AX_PB_TYPE_NORMAL) {
                    pb->adpcm.yn1 = pb->adpcmLoop.loop_yn1;
                    pb->adpcm.yn2 = pb->adpcmLoop.loop_yn2;
                }
            }
        } else {
            d->stopped = true;
        }
    } else {
        a++;
    }
    d->cur = a;
    return s;
}

/* AXPBMIX's volume/delta pairs, in order, and the bus channel each feeds. */
static const u8 k_mix_route[9][2] = {
    {BUS_MAIN, CH_L}, {BUS_MAIN, CH_R}, {BUS_AUXA, CH_L}, {BUS_AUXA, CH_R}, {BUS_AUXB, CH_L},
    {BUS_AUXB, CH_R}, {BUS_AUXB, CH_S}, {BUS_MAIN, CH_S}, {BUS_AUXA, CH_S},
};

static u16 ramp(u16 v, s16 delta)
{
    s32 n = (s32)v + delta;
    return (u16)(n < 0 ? 0 : n > 0xFFFF ? 0xFFFF : n);
}

static void render_voice(AXVPB *voice, const u8 *aram, uint32_t *sum, uint32_t *peak)
{
    AXPB *pb = &voice->pb;
    decoder d = {aram, pb, hilo(pb->addr.currentAddressHi, pb->addr.currentAddressLo),
                 hilo(pb->addr.endAddressHi, pb->addr.endAddressLo),
                 hilo(pb->addr.loopAddressHi, pb->addr.loopAddressLo), false};
    u32 ratio = hilo(pb->src.ratioHi, pb->src.ratioLo);
    u32 frac = pb->src.currentAddressFrac;
    s32 h0 = (s16)pb->src.last_samples[2], h1 = (s16)pb->src.last_samples[3];
    u16 *mix = (u16 *)(void *)&pb->mix;   /* nine volume/delta pairs, through the whole struct */
    bool hold = pb->srcSelect == AX_PB_SRCSEL_NONE;

    for (int n = 0; n < AX_FRAME_SAMPLES; n++) {
        s32 s = hold ? h0 : h0 + (s32)(((s64)(h1 - h0) * frac) >> 16);
        frac += ratio;
        while (frac >= 0x10000) {
            frac -= 0x10000;
            h0 = h1;
            h1 = next_sample(&d);
        }
        s32 vs = (s32)(((s64)s * pb->ve.currentVolume) >> 15);
        pb->ve.currentVolume = ramp(pb->ve.currentVolume, pb->ve.currentDelta);
        for (int k = 0; k < 9; k++) {
            u16 v = mix[2 * k];
            s16 dv = (s16)mix[2 * k + 1];
            if (v == 0 && dv == 0) continue;
            s32 contribution = (s32)(((s64)vs * v) >> 15);
            g_bus[k_mix_route[k][0]][k_mix_route[k][1]][n] += contribution;
            if (k < 2) {
                uint32_t a = (uint32_t)(contribution < 0 ? -contribution : contribution);
                *sum += a;
                if (a > *peak) *peak = a;
            }
            mix[2 * k] = ramp(v, dv);
        }
    }
    pb->src.currentAddressFrac = (u16)frac;
    pb->src.last_samples[2] = (u16)h0;
    pb->src.last_samples[3] = (u16)h1;
    pb->addr.currentAddressHi = (u16)(d.cur >> 16);
    pb->addr.currentAddressLo = (u16)d.cur;
    if (d.stopped) pb->state = AX_PB_STATE_STOP;
}

void fzgx_ax_render_frame(int16_t out[2 * FZGX_AX_FRAME])
{
    const u8 *aram = fzgx_ar_memory();
    memset(g_bus, 0, sizeof g_bus);

    fzgx_ax_lock();
    uint32_t running[2] = {0, 0};
    for (int i = 0; i < AX_MAX_VOICES; i++)
        if (g_vpb[i].priority != 0 && g_vpb[i].pb.state == AX_PB_STATE_RUN) {
            int stream = g_vpb[i].pb.type == AX_PB_TYPE_STREAM;
            uint32_t sum = 0, peak = 0;
            render_voice(&g_vpb[i], aram, &sum, &peak);
            running[stream]++;
            g_vstat[i].frames++;
            g_vstat[i].sum += sum;
            if (peak > g_vstat[i].peak) g_vstat[i].peak = peak;
            g_vstat[i].ratio = hilo(g_vpb[i].pb.src.ratioHi, g_vpb[i].pb.src.ratioLo);
            g_vstat[i].ve = g_vpb[i].pb.ve.currentVolume;
            g_vstat[i].mix_l = g_vpb[i].pb.mix.vL;
            g_vstat[i].mix_r = g_vpb[i].pb.mix.vR;
            g_vstat[i].format = (uint8_t)g_vpb[i].pb.addr.format;
            g_vstat[i].type = (uint8_t)g_vpb[i].pb.type;
            if (stream) {
                g_stats.sum_stream += sum;
                if (peak > g_stats.peak_stream) g_stats.peak_stream = peak;
            } else {
                g_stats.sum_normal += sum;
                if (peak > g_stats.peak_normal) g_stats.peak_normal = peak;
            }
        }
    g_stats.frames++;
    if (running[1] > g_stats.voices_stream) g_stats.voices_stream = running[1];
    if (running[0] > g_stats.voices_normal) g_stats.voices_normal = running[0];
    AXAuxCallback aux_cb[2] = {g_aux_cb[0], g_aux_cb[1]};
    void *aux_ctx[2] = {g_aux_ctx[0], g_aux_ctx[1]};
    AXCallback frame_cb = g_frame_cb;
    void (*enter)(void) = g_irq_enter, (*leave)(void) = g_irq_leave;
    fzgx_ax_unlock();

    if (enter) enter();
    for (int a = 0; a < 2; a++) {
        if (!aux_cb[a]) continue;
        s32 (*bus)[AX_FRAME_SAMPLES] = g_bus[BUS_AUXA + a];
        AXFX_BUFFERUPDATE update = {bus[CH_L], bus[CH_R], bus[CH_S]};
        aux_cb[a](&update, aux_ctx[a]);
        for (int c = 0; c < NCH; c++)
            for (int n = 0; n < AX_FRAME_SAMPLES; n++) g_bus[BUS_MAIN][c][n] += bus[c][n];
    }
    if (frame_cb) frame_cb();
    if (leave) leave();

    uint32_t clipped = 0;
    s64 peak_out = 0;
    for (int n = 0; n < AX_FRAME_SAMPLES; n++) {
        s64 s = ((s64)g_bus[BUS_MAIN][CH_S][n] * 23170) >> 15;   /* 1/sqrt(2) */
        s64 l = g_bus[BUS_MAIN][CH_L][n] + s, r = g_bus[BUS_MAIN][CH_R][n] + s;
        out[2 * n] = (int16_t)clamp16(l);
        out[2 * n + 1] = (int16_t)clamp16(r);
        s64 al = l < 0 ? -l : l, ar = r < 0 ? -r : r;
        s64 a = al > ar ? al : ar;
        if (a > 32767) clipped++;
        if (a > peak_out) peak_out = a;
    }
    fzgx_ax_lock();
    g_stats.clipped += clipped;
    if (peak_out > g_stats.peak_out) g_stats.peak_out = peak_out > 0xFFFFFFFFll ? 0xFFFFFFFFu : (uint32_t)peak_out;
    fzgx_ax_unlock();
}

void fzgx_ax_take_stats(fzgx_ax_stats *out)
{
    fzgx_ax_lock();
    double n = (double)g_stats.frames * AX_FRAME_SAMPLES;
    out->frames = g_stats.frames;
    out->clipped = g_stats.clipped;
    out->voices_stream = g_stats.voices_stream;
    out->voices_normal = g_stats.voices_normal;
    out->peak_stream = g_stats.peak_stream;
    out->peak_normal = g_stats.peak_normal;
    out->peak_out = g_stats.peak_out;
    out->mean_stream = n > 0 ? (double)g_stats.sum_stream / n : 0.0;
    out->mean_normal = n > 0 ? (double)g_stats.sum_normal / n : 0.0;
    out->nvoices = 0;
    for (int k = 0; k < FZGX_AX_STAT_VOICES; k++) {
        int best = -1;
        for (int i = 0; i < AX_MAX_VOICES; i++)
            if (g_vstat[i].frames && (best < 0 || g_vstat[i].sum > g_vstat[best].sum)) best = i;
        if (best < 0) break;
        fzgx_ax_voice *o = &out->voice[out->nvoices++];
        o->id = (uint8_t)best;
        o->format = g_vstat[best].format;
        o->type = g_vstat[best].type;
        o->ratio = g_vstat[best].ratio;
        o->frames = g_vstat[best].frames;
        o->peak = g_vstat[best].peak;
        o->ve = g_vstat[best].ve;
        o->mix_l = g_vstat[best].mix_l;
        o->mix_r = g_vstat[best].mix_r;
        o->mean = (double)g_vstat[best].sum / ((double)g_vstat[best].frames * AX_FRAME_SAMPLES);
        g_vstat[best].frames = 0;   /* taken: the next pick is the next loudest */
    }
    memset(g_vstat, 0, sizeof g_vstat);
    memset(&g_stats, 0, sizeof g_stats);
    fzgx_ax_unlock();
}
