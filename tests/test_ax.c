/* The port's AX mixer, MIX and AXFX: DSP-ADPCM decoding against hand-computed samples, loops,
 * the resampling step, volume and bus mixing, the aux and frame callbacks and their cadence,
 * voice allocation with priorities, MIX levels and ramps, and the 32 to 48 kHz resampler.
 * Under ThreadSanitizer, the output thread's cadence against a host sink. */
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "ar_port.h"
#include "ax_port.h"
#include "ax_sdk.h"
#include "os_port.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); g_fail = 1; } } while (0)

static int16_t g_out[2 * FZGX_AX_FRAME];

static AXVPB *g_voices[AX_MAX_VOICES];
static int g_nvoices;

/* Frees what earlier tests left and gives a voice set up to play from ARAM at unity volume on
 * the left channel only. */
static AXVPB *voice(u16 format, u32 start, u32 end, u32 loop, u16 loop_flag, f32 ratio, u16 src_type)
{
    AXInit();
    AXVPB *v = AXAcquireVoice(16, NULL, 0);
    AXPBADDR a = {loop_flag, format, (u16)(loop >> 16), (u16)loop, (u16)(end >> 16), (u16)end,
                  (u16)(start >> 16), (u16)start};
    AXSetVoiceAddr(v, &a);
    AXSetVoiceSrcType(v, src_type);
    AXSetVoiceSrcRatio(v, ratio);
    v->pb.ve.currentVolume = 0x8000;
    v->pb.mix.vL = 0x8000;
    AXSetVoiceState(v, AX_PB_STATE_RUN);
    return v;
}

static void put16(u32 sample_addr, s16 v) { memcpy(fzgx_ar_memory() + 2 * sample_addr, &v, 2); }

/* With no interpolation and a ratio of 1, output n is source sample n - 2 (two history slots). */
static void render_left(s32 *left, int n)
{
    for (int done = 0; done < n; done += FZGX_AX_FRAME) {
        fzgx_ax_render_frame(g_out);
        for (int i = 0; i < FZGX_AX_FRAME && done + i < n; i++) left[done + i] = g_out[2 * i];
    }
}

static void test_adpcm(void)
{
    u8 *aram = fzgx_ar_memory();
    /* frame 0: predictor 1 (c1 = 1.0, c2 = -0.5), scale 4; frame 1: predictor 0 (zero), scale 1 */
    static const u8 frames[16] = {0x12, 0x1F, 0x78, 0x00, 0x00, 0x00, 0x00, 0x00,
                                  0x00, 0x3D, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    memcpy(aram + 0x1000, frames, sizeof frames);
    u32 base = 0x1000 * 2;   /* nibble address of frame 0 */
    AXVPB *v = voice(AX_PB_FORMAT_ADPCM, base + 2, base + 16 + 15, 0, 0, 1.0f, AX_SRC_TYPE_NONE);
    AXPBADPCM ad;
    memset(&ad, 0, sizeof ad);
    ad.a[1][0] = 0x0800;
    ad.a[1][1] = (u16)-0x400;
    ad.pred_scale = 0x12;   /* the game copies the first header: the start address skips it */
    AXSetVoiceAdpcm(v, &ad);
    s32 left[40];
    render_left(left, 40);
    /* (n * scale * 2048 + 1024 + c1 * yn1 + c2 * yn2) >> 11, worked by hand:
     * 1 -> 4, -1 -> 0, 7 -> 26, -8 -> -6, then zeros: 0 + 1024 + 2048 * -6 - 1024 * 26 -> -19 ... */
    CHECK(left[0] == 0 && left[1] == 0);
    CHECK(left[2] == 4 && left[3] == 0 && left[4] == 26 && left[5] == -6);
    CHECK(left[6] == -19);   /* (1024 - 12288 - 26624) >> 11 = -37888 / 2048 = -18.5 -> -19 */
    CHECK(left[7] == -16 && left[8] == -6 && left[9] == 2);   /* -6: -12288 >> 11, rounding up */
    /* frame 1 (header read at the frame boundary): predictor 0, scale 1: 3, -3, 0 */
    CHECK(left[16] == 3 && left[17] == -3 && left[18] == 0);
    CHECK(left[29] == 0 && v->pb.state == AX_PB_STATE_STOP);   /* past the end: stopped */
    CHECK(v->pb.adpcm.pred_scale == 0x00);
    u32 cur = (u32)v->pb.addr.currentAddressHi << 16 | v->pb.addr.currentAddressLo;
    CHECK(cur == base + 31);

    /* a full-scale nibble clamps */
    static const u8 loud[8] = {0x0B, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77};
    memcpy(aram + 0x1100, loud, sizeof loud);
    memset(&ad, 0, sizeof ad);
    ad.pred_scale = 0x0B;
    v = voice(AX_PB_FORMAT_ADPCM, 0x2200 + 2, 0x2200 + 15, 0, 0, 1.0f, AX_SRC_TYPE_NONE);
    AXSetVoiceAdpcm(v, &ad);
    render_left(left, 4);
    CHECK(left[2] == 14336 && left[3] == 14336);   /* 7 * 2048 * 2048 >> 11, no predictor */
    ad.a[0][0] = 0x0800;                           /* each sample adds the previous one */
    v = voice(AX_PB_FORMAT_ADPCM, 0x2200 + 2, 0x2200 + 15, 0, 0, 1.0f, AX_SRC_TYPE_NONE);
    AXSetVoiceAdpcm(v, &ad);
    render_left(left, 6);
    CHECK(left[2] == 14336 && left[3] == 28672 && left[4] == 32767 && left[5] == 32767);
}

/* Predictor 1 = previous sample, nibbles all 1 at scale 1: 1, 2, ... 14, then the loop, whose
 * predictor/scale has scale 2: 2 from a cleared history, 16 from a kept one. */
static void test_adpcm_loop(u16 type, s32 expect_after_loop)
{
    static const u8 frame[8] = {0x10, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11};
    memcpy(fzgx_ar_memory() + 0x1200, frame, sizeof frame);
    u32 base = 0x2400;
    AXVPB *v = voice(AX_PB_FORMAT_ADPCM, base + 2, base + 15, base + 2, 1, 1.0f, AX_SRC_TYPE_NONE);
    AXPBADPCM ad;
    memset(&ad, 0, sizeof ad);
    ad.a[1][0] = 0x0800;
    ad.pred_scale = 0x10;
    AXSetVoiceAdpcm(v, &ad);
    AXPBADPCMLOOP lp = {0x11, 0, 0};
    AXSetVoiceAdpcmLoop(v, &lp);
    v->pb.type = type;
    s32 left[20];
    render_left(left, 20);
    CHECK(left[2] == 1 && left[15] == 14);
    CHECK(left[16] == expect_after_loop);
    CHECK(v->pb.state == AX_PB_STATE_RUN);
}

static void test_pcm(void)
{
    /* PCM16 100, 200, 300 looping on the last two */
    put16(0x8000, 100);
    put16(0x8001, 200);
    put16(0x8002, 300);
    AXVPB *v = voice(AX_PB_FORMAT_PCM16, 0x8000, 0x8002, 0x8001, 1, 1.0f, AX_SRC_TYPE_NONE);
    CHECK(v->pb.adpcm.gain == 0x0800);
    s32 left[10];
    render_left(left, 10);
    CHECK(left[2] == 100 && left[3] == 200 && left[4] == 300 && left[5] == 200 && left[6] == 300 && left[7] == 200);
    CHECK(v->pb.state == AX_PB_STATE_RUN);

    /* PCM8 1, -2, no loop */
    fzgx_ar_memory()[0x9000] = 1;
    fzgx_ar_memory()[0x9001] = 0xFE;
    v = voice(AX_PB_FORMAT_PCM8, 0x9000, 0x9001, 0, 0, 1.0f, AX_SRC_TYPE_NONE);
    CHECK(v->pb.adpcm.gain == 0x0100);
    render_left(left, 6);
    CHECK(left[2] == 256 && left[3] == -512 && left[4] == 0 && v->pb.state == AX_PB_STATE_STOP);
}

static void test_src(void)
{
    for (int i = 0; i < 64; i++) put16(0x10000 + (u32)i, (s16)(500 * i));
    AXVPB *v = voice(AX_PB_FORMAT_PCM16, 0x10000, 0x10000 + 63, 0, 0, 0.5f, AX_SRC_TYPE_LINEAR);
    CHECK(v->pb.src.ratioHi == 0 && v->pb.src.ratioLo == 0x8000);
    s32 left[20];
    render_left(left, 20);
    /* half speed, linear: two history slots fill first, then a value every half sample */
    for (int n = 0; n <= 4; n++) CHECK(left[n] == 0);
    for (int n = 5; n < 20; n++) CHECK(left[n] == (n - 4) * 250);

    v = voice(AX_PB_FORMAT_PCM16, 0x10000, 0x10000 + 63, 0, 0, 2.0f, AX_SRC_TYPE_LINEAR);
    render_left(left, 20);
    CHECK(left[0] == 0);
    for (int n = 1; n < 20; n++) CHECK(left[n] == (n - 1) * 1000);
    /* 32 source samples per frame at ratio 2.0 are 64: the frame stops at the end of the data */
    CHECK(v->pb.state == AX_PB_STATE_STOP);

    /* the ratio is 16.16 and at most 4.0 */
    AXSetVoiceSrcRatio(v, 4.5f);
    CHECK(v->pb.src.ratioHi == 4 && v->pb.src.ratioLo == 0);
    AXSetVoiceSrcRatio(v, 1.25f);
    CHECK(v->pb.src.ratioHi == 1 && v->pb.src.ratioLo == 0x4000);
    AXSetVoiceSrcType(v, AX_SRC_TYPE_4TAP_12K);
    CHECK(v->pb.srcSelect == AX_PB_SRCSEL_POLYPHASE && v->pb.coefSelect == 1);
    AXSetVoiceSrcType(v, AX_SRC_TYPE_NONE);
    CHECK(v->pb.srcSelect == AX_PB_SRCSEL_NONE);
}

static void constant_source(s16 value, u32 at)
{
    for (u32 i = 0; i < 512; i++) put16(at + i, value);
}

static void test_volume(void)
{
    constant_source(8000, 0x20000);
    AXVPB *v = voice(AX_PB_FORMAT_PCM16, 0x20000, 0x20000 + 511, 0x20000, 1, 1.0f, AX_SRC_TYPE_NONE);
    v->pb.ve.currentVolume = 0x4000;
    v->pb.mix.vR = 0x2000;
    fzgx_ax_render_frame(g_out);
    CHECK(g_out[2 * 10] == 4000 && g_out[2 * 10 + 1] == 1000);

    /* surround folds into both sides at -3 dB */
    v->pb.mix.vL = v->pb.mix.vR = 0;
    v->pb.mix.vS = 0x8000;
    fzgx_ax_render_frame(g_out);
    CHECK(g_out[20] == 2828 && g_out[21] == 2828);   /* 4000 * 23170 >> 15 */

    /* envelope ramp: written back after the frame, 160 steps of the delta */
    v->pb.ve.currentVolume = 0x8000;
    v->pb.ve.currentDelta = -0x80;
    fzgx_ax_render_frame(g_out);
    CHECK(v->pb.ve.currentVolume == 0x8000 - 160 * 0x80);
    CHECK(g_out[1] == 5656 && g_out[3] == 5634);   /* 8000 * 0x8000, then * 0x7F80, * 23170 */

    /* bus volume ramp, clamped at zero */
    v->pb.ve.currentDelta = 0;
    v->pb.mix.vS = 0x0100;
    v->pb.mix.vDeltaS = (u16)-4;
    fzgx_ax_render_frame(g_out);
    CHECK(v->pb.mix.vS == 0);

    /* two loud voices clamp */
    constant_source(30000, 0x21000);
    AXVPB *w = AXAcquireVoice(16, NULL, 0);
    AXPBADDR a = {0, AX_PB_FORMAT_PCM16, 0, 0, 0x0002, 0x1000 + 511, 0x0002, 0x1000};
    AXSetVoiceAddr(w, &a);
    AXSetVoiceSrcRatio(w, 1.0f);
    w->pb.ve.currentVolume = 0x8000;
    w->pb.mix.vL = 0x8000;
    AXSetVoiceState(w, AX_PB_STATE_RUN);
    v->pb.ve.currentVolume = 0x8000;
    v->pb.mix.vS = 0;
    v->pb.mix.vDeltaS = 0;
    v->pb.mix.vL = 0x8000;
    constant_source(30000, 0x20000);
    fzgx_ax_render_frame(g_out);
    CHECK(g_out[40] == 32767);
    AXSetVoiceState(w, AX_PB_STATE_STOP);
    fzgx_ax_render_frame(g_out);
    CHECK(g_out[40] == 30000);
}

/* --- callbacks ------------------------------------------------------------------------------ */

static int g_frames, g_irq_depth, g_frame_in_irq, g_aux_calls;
static s32 g_aux_seen;
static void irq_enter(void) { g_irq_depth++; }
static void irq_leave(void) { g_irq_depth--; }
static void on_frame(void) { g_frames++; g_frame_in_irq += g_irq_depth == 1; }
static void negate(void *data, void *context)
{
    AXFX_BUFFERUPDATE *u = data;
    g_aux_calls++;
    g_aux_seen = u->left[10];
    CHECK(context == &g_aux_calls);
    for (int i = 0; i < AX_FRAME_SAMPLES; i++) u->left[i] = -u->left[i];
}

/* The statistics for the log line: effects (normal voices) and music (stream voices) are counted apart. */
static void test_stats(void)
{
    fzgx_ax_stats st;
    constant_source(8000, 0x20000);
    AXVPB *v = voice(AX_PB_FORMAT_PCM16, 0x20000, 0x20000 + 511, 0x20000, 1, 1.0f, AX_SRC_TYPE_NONE);
    fzgx_ax_render_frame(g_out);   /* the first samples are the empty history */
    fzgx_ax_take_stats(&st);
    fzgx_ax_render_frame(g_out);
    fzgx_ax_take_stats(&st);
    CHECK(st.frames == 1 && st.voices_normal == 1 && st.voices_stream == 0);
    CHECK(st.mean_normal == 8000.0 && st.peak_normal == 8000 && st.mean_stream == 0.0 && st.peak_stream == 0);
    CHECK(st.peak_out == 8000 && st.clipped == 0);
    CHECK(st.nvoices == 1 && st.voice[0].type == AX_PB_TYPE_NORMAL && st.voice[0].mean == 8000.0 && st.voice[0].mix_l == 0x8000);
    fzgx_ax_take_stats(&st);   /* read and cleared */
    CHECK(st.frames == 0 && st.peak_normal == 0);

    v->pb.type = AX_PB_TYPE_STREAM;
    v->pb.mix.vR = 0x8000;
    fzgx_ax_render_frame(g_out);
    fzgx_ax_take_stats(&st);
    CHECK(st.voices_stream == 1 && st.voices_normal == 0);
    CHECK(st.mean_stream == 16000.0 && st.peak_stream == 8000);   /* left and right each carry the 8000 */
    CHECK(st.nvoices == 1 && st.voice[0].format == AX_PB_FORMAT_PCM16 && st.voice[0].type == AX_PB_TYPE_STREAM);
    CHECK(st.voice[0].frames == 1 && st.voice[0].mix_r == 0x8000 && st.voice[0].ve == 0x8000 && st.voice[0].ratio == 0x10000);
    CHECK(st.voice[0].peak == 8000 && st.voice[0].mean == 16000.0);

    /* three more voices of 12000 on the left take the sum past 0x7FFF: the clip is counted */
    v->pb.type = AX_PB_TYPE_NORMAL;
    constant_source(12000, 0x30000);
    for (int i = 0; i < 3; i++) {
        AXPBADDR a = {1, AX_PB_FORMAT_PCM16, 0x3, 0x0000, 0x3, 0x01FF, 0x3, 0x0000};
        AXVPB *w = AXAcquireVoice(16, NULL, 0);
        AXSetVoiceAddr(w, &a);
        AXSetVoiceSrcType(w, AX_SRC_TYPE_NONE);
        AXSetVoiceSrcRatio(w, 1.0f);
        w->pb.ve.currentVolume = 0x8000;
        w->pb.mix.vL = 0x8000;
        AXSetVoiceState(w, AX_PB_STATE_RUN);
    }
    fzgx_ax_render_frame(g_out);
    fzgx_ax_render_frame(g_out);
    fzgx_ax_take_stats(&st);
    CHECK(st.clipped > 0 && st.peak_out > 32767);
}

static void test_callbacks(void)
{
    constant_source(8000, 0x20000);
    AXVPB *v = voice(AX_PB_FORMAT_PCM16, 0x20000, 0x20000 + 511, 0x20000, 1, 1.0f, AX_SRC_TYPE_NONE);
    v->pb.mix.vL = 0;
    v->pb.mix.vAuxAL = 0x8000;
    fzgx_ax_render_frame(g_out);
    CHECK(g_out[20] == 0);                       /* no aux callback: the send is dropped */
    AXRegisterAuxACallback(negate, &g_aux_calls);
    fzgx_ax_render_frame(g_out);
    CHECK(g_aux_calls == 1 && g_aux_seen == 8000 && g_out[20] == -8000);
    AXRegisterAuxACallback(AXFXReverbHiCallback, NULL);   /* effects are silent for now */
    CHECK(AXFXReverbHiInit(NULL) == 1 && AXFXReverbHiShutdown(NULL) == 1);
    fzgx_ax_render_frame(g_out);
    CHECK(g_out[20] == 0);
    v->pb.mix.vAuxAL = 0;
    v->pb.mix.vAuxBR = 0x8000;
    AXRegisterAuxBCallback(negate, &g_aux_calls);
    fzgx_ax_render_frame(g_out);
    CHECK(g_aux_calls == 2 && g_aux_seen == 0 && g_out[21] == 8000);   /* B's right untouched */

    AXRegisterCallback(on_frame);
    fzgx_ax_set_irq_lock(irq_enter, irq_leave);
    for (int i = 0; i < 10; i++) fzgx_ax_render_frame(g_out);
    CHECK(g_frames == 10 && g_frame_in_irq == 10 && g_irq_depth == 0);
    AXQuit();
    fzgx_ax_render_frame(g_out);
    CHECK(g_frames == 10 && g_aux_calls == 12);   /* AXQuit dropped every callback */
    fzgx_ax_set_irq_lock(NULL, NULL);
    CHECK(AXGetProfile() == 0);
}

/* --- voice allocation --------------------------------------------------------------------- */

static AXVPB *g_dropped[8];
static int g_ndropped;
static void dropped(void *v) { g_dropped[g_ndropped++] = v; }

static void test_voices(void)
{
    AXInit();
    for (g_nvoices = 0; g_nvoices < AX_MAX_VOICES; g_nvoices++) {
        g_voices[g_nvoices] = AXAcquireVoice(10, dropped, 0x100 + (u32)g_nvoices);
        CHECK(g_voices[g_nvoices] && g_voices[g_nvoices]->index == (u32)g_nvoices);
    }
    /* the game reads the user context and the state by offset */
    CHECK(((u32 *)g_voices[3])[5] == 0x103);
    AXSetVoiceState(g_voices[3], AX_PB_STATE_RUN);
    CHECK(*(u16 *)((u8 *)g_voices[3] + 0x146) == AX_PB_STATE_RUN);

    CHECK(AXAcquireVoice(10, NULL, 0) == NULL);   /* nothing below priority 10 */
    AXSetVoicePriority(g_voices[5], 3);
    AXSetVoicePriority(g_voices[9], 3);
    AXSetVoicePriority(g_voices[7], 5);
    AXVPB *v = AXAcquireVoice(20, NULL, 0xAA);
    CHECK(v == g_voices[5] && g_ndropped == 1 && g_dropped[0] == g_voices[5]);
    CHECK(v->userContext == 0xAA && v->priority == 20 && v->pb.state == AX_PB_STATE_STOP);
    CHECK(AXAcquireVoice(20, NULL, 0) == g_voices[9]);   /* same priority, later */
    CHECK(AXAcquireVoice(20, NULL, 0) == g_voices[7]);
    CHECK(AXAcquireVoice(4, NULL, 0) == NULL);           /* only priority 10 and 20 left */
    CHECK(AXAcquireVoice(20, NULL, 0) == g_voices[0]);   /* the oldest of priority 10 */
    CHECK(g_ndropped == 4 && g_dropped[3] == g_voices[0]);
    AXSetVoicePriority(g_voices[1], 10);                 /* renewed: no longer the oldest */
    CHECK(AXAcquireVoice(20, NULL, 0) == g_voices[2]);

    /* a freed voice comes back first, whatever the priority, with its block cleared */
    AXSetVoiceState(g_voices[12], AX_PB_STATE_RUN);
    AXFreeVoice(g_voices[12]);
    CHECK(g_voices[12]->priority == 0 && g_voices[12]->pb.state == AX_PB_STATE_STOP);
    AXFreeVoice(g_voices[12]);                           /* a second free changes nothing */
    CHECK(AXAcquireVoice(1, NULL, 0) == g_voices[12]);
    CHECK(AXAcquireVoice(1, NULL, 0) == NULL);
    CHECK(g_ndropped == 5);
}

/* --- MIX -------------------------------------------------------------------------------- */

static void test_mix(void)
{
    AXInit();
    MIXInit();
    CHECK(MIXGetSoundMode() == MIX_SOUND_MODE_STEREO);
    AXVPB *v = AXAcquireVoice(16, NULL, 0);
    MIXInitChannel(v, 0, 0, -904, -904, 0, 127, 0);   /* hard left, front, unity */
    CHECK(v->pb.ve.currentVolume == 0x8000 && v->pb.mix.vL == 0x8000 && v->pb.mix.vR == 0);
    fzgx_mix_hot hot[FZGX_MIX_HOT_MAX];
    CHECK(fzgx_mix_take_hot(hot) == 0);               /* unity is not at the clamp */
    AXVPB *hv = AXAcquireVoice(16, NULL, 0);
    MIXInitChannel(hv, 0, 0, -904, -904, 64, 127, 100);   /* +10 dB fader: the clamp, whatever the pan */
    CHECK(hv->pb.mix.vL == 0xFF65 && hv->pb.mix.vR == 0xFF65);
    MIXUpdateSettings();                               /* a second report of the same voice is dropped */
    CHECK(fzgx_mix_take_hot(hot) == 1 && hot[0].id == hv->index && hot[0].at == 'I' && hot[0].fader == 100 &&
          hot[0].pan == 64 && hot[0].span == 127 && hot[0].level >= 60);
    CHECK(fzgx_mix_take_hot(hot) == 0);
    /* the game declares fader, pan and span s16 and AArch64 leaves the upper half of such an argument unextended: -90 arrived as 65446 */
    MIXInitChannel(hv, 0, 0, -904, -904, 64, 127, 0);
    MIXSetFader(hv, 0xFFA6);
    MIXSetPan(hv, 0xFFFF0040);
    MIXSetSPan(hv, 0xFFFF007F);
    MIXUpdateSettings();
    CHECK(fzgx_mix_take_hot(hot) == 0);
    CHECK((s16)hv->pb.mix.vDeltaL < -50 && (s16)hv->pb.mix.vDeltaR < -50);   /* heading down to about -12 dB, not up to the clamp */
    AXFreeVoice(hv);
    CHECK(v->pb.mix.vS == 0 && v->pb.mix.vAuxAL == 0);
    MIXInitChannel(v, 0, -60, 0, -904, 0, 0, -60);    /* rear, -6 dB input and fader */
    CHECK(v->pb.ve.currentVolume == 16423);           /* 32768 * 10^(-6/20) */
    CHECK(v->pb.mix.vL == 0 && v->pb.mix.vS == 11627);   /* -6 dB fader, -3 dB rear */
    CHECK(v->pb.mix.vAuxAS == 11627);
    MIXInitChannel(v, 0, 0, 0, -904, 0, 127, -60);    /* aux A post-fader follows the fader */
    CHECK(v->pb.mix.vAuxAL == 16423 && v->pb.mix.vL == 16423);
    MIXInitChannel(v, MIX_MODE_AUXA_PREFADER, 0, 0, -904, 0, 127, -60);
    CHECK(v->pb.mix.vAuxAL == 0x8000);
    MIXInitChannel(v, MIX_MODE_MUTE, 0, -904, -904, 64, 127, 0);
    CHECK(v->pb.ve.currentVolume == 0);
    CHECK(v->pb.mix.vL > 22000 && v->pb.mix.vL < 24000 && v->pb.mix.vR > 22000 && v->pb.mix.vR < 24000);

    /* changes wait for MIXUpdateSettings, then ramp over one frame and land on the target */
    MIXInitChannel(v, 0, 0, -904, -904, 0, 127, 0);
    MIXSetInput(v, -60);
    CHECK(MIXGetInput(v) == -60 && v->pb.ve.currentVolume == 0x8000);
    MIXUpdateSettings();
    CHECK((s16)v->pb.ve.currentDelta == -102);   /* (16423 - 32768) / 160 */
    fzgx_ax_render_frame(g_out);                  /* the voice is stopped: no ramp applied */
    CHECK(v->pb.ve.currentVolume == 0x8000);
    constant_source(0, 0x30000);
    AXPBADDR a = {1, AX_PB_FORMAT_PCM16, 0x0003, 0x0000, 0x0003, 0x0100, 0x0003, 0x0000};
    AXSetVoiceAddr(v, &a);
    AXSetVoiceSrcRatio(v, 1.0f);
    AXSetVoiceState(v, AX_PB_STATE_RUN);
    fzgx_ax_render_frame(g_out);
    CHECK(v->pb.ve.currentVolume == 32768 - 102 * 160);
    MIXUpdateSettings();
    CHECK(v->pb.ve.currentVolume == 16423 && v->pb.ve.currentDelta == 0);

    /* pan, aux B pre/post, fader and span go through the update too */
    MIXSetPan(v, 200);                            /* clamped to 127: hard right */
    MIXSetFader(v, 0);
    MIXUpdateSettings();                          /* L from 0x8000 to 0 needs the ramp */
    CHECK((s16)v->pb.mix.vDeltaL == -204 && v->pb.mix.vDeltaR == 204);
    fzgx_ax_render_frame(g_out);
    MIXUpdateSettings();
    CHECK(v->pb.mix.vL == 0 && v->pb.mix.vR == 0x8000);
    MIXSetAuxB(v, 0);
    MIXSetFader(v, -60);
    MIXAuxBPreFader(v);
    MIXUpdateSettings();
    fzgx_ax_render_frame(g_out);
    MIXUpdateSettings();
    CHECK(v->pb.mix.vAuxBR == 0x8000 && v->pb.mix.vR == 16423);
    MIXAuxBPostFader(v);
    MIXUpdateSettings();
    fzgx_ax_render_frame(g_out);
    MIXUpdateSettings();
    CHECK(v->pb.mix.vAuxBR == 16423);
    MIXSetSPan(v, 0);
    MIXAuxAPreFader(v);
    MIXSetAuxA(v, -904);
    MIXUpdateSettings();
    fzgx_ax_render_frame(g_out);
    MIXUpdateSettings();
    CHECK(v->pb.mix.vR == 0 && v->pb.mix.vS == 11627);

    /* mono: no pan */
    MIXSetSoundMode(MIX_SOUND_MODE_MONO);
    MIXInitChannel(v, 0, 0, -904, -904, 0, 127, 0);
    CHECK(v->pb.mix.vL == 0x8000 && v->pb.mix.vR == 0x8000);
    MIXSetSoundMode(MIX_SOUND_MODE_STEREO);

    /* a released channel is no longer updated */
    MIXReleaseChannel(v);
    MIXSetInput(v, -904);
    MIXUpdateSettings();
    CHECK(v->pb.ve.currentVolume == 0x8000 && v->pb.ve.currentDelta == 0);
    MIXQuit();
}

/* --- 32 to 48 kHz ------------------------------------------------------------------------- */

static void test_resample(void)
{
    fzgx_ax_resampler rs = {{0, 0}};
    int16_t in[8] = {0, 0, 300, -300, 600, -600, 900, -900}, out[12];
    CHECK(fzgx_ax_resample(&rs, in, 4, out) == 6);
    static const int16_t want[12] = {0, 0, 0, 0, 100, -100, 300, -300, 500, -500, 700, -700};
    CHECK(memcmp(out, want, sizeof want) == 0);
    int16_t in2[4] = {1200, -1200, 1500, -1500};   /* continues where the last call stopped */
    CHECK(fzgx_ax_resample(&rs, in2, 2, out) == 3);
    CHECK(out[0] == 900 && out[2] == 1100 && out[4] == 1300 && out[5] == -1300);
}

/* --- output thread (ThreadSanitizer) ------------------------------------------------------ */

static int g_blocks, g_sink_frames, g_bad_block;
static int g_cb_frames;
static void count_frame(void) { __atomic_add_fetch(&g_cb_frames, 1, __ATOMIC_RELAXED); }

static void sink(const int16_t *pcm, unsigned frames, void *ctx)
{
    if (ctx != &g_blocks) g_bad_block = 1;
    if (pcm[0] != 0) g_bad_block = 1;
    __atomic_add_fetch(&g_sink_frames, (int)frames, __ATOMIC_RELAXED);
    __atomic_add_fetch(&g_blocks, 1, __ATOMIC_RELEASE);
    struct timespec ts = {0, 1000000};
    nanosleep(&ts, NULL);
}

static void test_thread(void)
{
    AXInit();
    CHECK(fzgx_ax_start() == FZGX_AX_E_NOSINK);
    fzgx_ax_set_sink(sink, &g_blocks);
    AXRegisterCallback(count_frame);
    CHECK(fzgx_ax_start() == 0);
    CHECK(fzgx_ax_start() == 0);                  /* already running */
    while (__atomic_load_n(&g_blocks, __ATOMIC_ACQUIRE) < 5) {
        struct timespec ts = {0, 1000000};
        nanosleep(&ts, NULL);
    }
    fzgx_ax_stop();
    fzgx_ax_stop();
    int blocks = g_blocks;
    CHECK(!g_bad_block);
    CHECK(g_sink_frames == blocks * FZGX_AX_OUT_FRAMES * FZGX_AX_FRAME_48K);
    CHECK(g_cb_frames == blocks * FZGX_AX_OUT_FRAMES);   /* one callback per 5 ms played */
    AXQuit();
}

/* Pushed mode: the frames are rendered by the caller, 200 a second whatever the video rate, and the output
 * thread only plays them (silence when there is none): the game's callback count is the caller's. */
static void test_pushed(void)
{
    AXInit();
    g_cb_frames = 0;
    AXRegisterCallback(count_frame);
    fzgx_ax_set_pushed(1);
    CHECK(fzgx_ax_push_tick(60) == 3);
    CHECK(fzgx_ax_push_tick(60) == 3);
    CHECK(fzgx_ax_push_tick(60) == 4);
    unsigned n = 10;
    for (int i = 3; i < 60; i++) n += fzgx_ax_push_tick(60);
    CHECK(n == 200);
    CHECK(g_cb_frames == 200); /* more than the ring holds: every frame is rendered all the same */
    fzgx_ax_set_pushed(1);
    n = 0;
    for (int i = 0; i < 50; i++) n += fzgx_ax_push_tick(50);
    CHECK(n == 200);
    CHECK(fzgx_ax_push_tick(0) == 0);

    g_blocks = 0;
    g_sink_frames = 0;
    g_cb_frames = 0;
    fzgx_ax_set_sink(sink, &g_blocks);
    CHECK(fzgx_ax_start() == 0);
    while (__atomic_load_n(&g_blocks, __ATOMIC_ACQUIRE) < 20) { /* drains the ring, then plays silence */
        struct timespec ts = {0, 1000000};
        nanosleep(&ts, NULL);
    }
    CHECK(fzgx_ax_push_tick(60) == 3);
    fzgx_ax_stop();
    CHECK(!g_bad_block);
    CHECK(g_cb_frames == 3); /* the output rendered none itself */
    fzgx_ax_set_pushed(0);
    AXQuit();
}

int main(void)
{
    static u8 arena[1 << 16];
    fzgx_os_init(arena, sizeof arena, 0);
    for (int i = 0; i < 8; i++) fzgx_ax_render_frame(g_out);   /* before AXInit: silence */
    CHECK(g_out[0] == 0 && g_out[319] == 0);
    test_adpcm();
    test_adpcm_loop(AX_PB_TYPE_NORMAL, 2);
    test_adpcm_loop(AX_PB_TYPE_STREAM, 16);
    test_pcm();
    test_src();
    test_volume();
    test_stats();
    test_callbacks();
    test_voices();
    test_mix();
    test_resample();
    test_thread();
    test_pushed();
    if (!g_fail) printf("test_ax: OK\n");
    return g_fail;
}
