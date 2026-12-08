/*
 * The SDK's MIX library for the port: per-voice levels in tenths of a dB turned into the AX
 * voice's envelope and bus volumes.
 *
 * input sets the envelope volume (0 when muted). The main bus gets fader + pan + span: pan uses a
 * constant-power law (each side -3 dB at the centre), span moves the signal between front (left,
 * right) and rear (surround, 3 dB lower). Aux A and B get their own level, plus the fader unless
 * the send is pre-fader. Mono mode drops the pan. Surround and Dolby Pro Logic II mix like stereo:
 * the port's output is stereo and folds the surround channel in (ax.c).
 *
 * MIXInitChannel applies the levels at once. Every other change takes effect at the next
 * MIXUpdateSettings (the game calls it from its AX frame callback), which ramps each volume to its
 * new value over one frame, as the console did to avoid clicks.
 */
#include <math.h>
#include <string.h>

#include "ax_internal.h"
#include "ax_port.h"
#include "ax_sdk.h"

#define DB_MIN (-904)   /* silence */
#define DB_MAX 60       /* +6 dB */

typedef struct channel {
    AXVPB *voice;
    u32 mode;
    s32 input, aux_a, aux_b, pan, span, fader;
} channel;

static channel g_ch[AX_MAX_VOICES];
static u16 g_vol[DB_MAX - DB_MIN + 1];   /* 1.15 gain per tenth of a dB */
static s32 g_pan[128];                    /* attenuation of a side, pan 0 = that side only */
static u32 g_sound_mode = MIX_SOUND_MODE_STEREO;
static fzgx_mix_hot g_hot[FZGX_MIX_HOT_MAX];
static unsigned g_hot_n;
static uint64_t g_hot_seen;   /* voices already recorded in this window */

static u16 vol(s32 db)
{
    if (db <= DB_MIN) return 0;
    if (db >= DB_MAX) db = DB_MAX;
    return g_vol[db - DB_MIN];
}

static s32 clamp127(s32 v) { return v < 0 ? 0 : v > 127 ? 127 : v; }

/* The envelope volume, then the nine bus volumes in AXPBMIX order. */
static void targets(const channel *c, u16 t[10])
{
    s32 front = g_pan[127 - c->span], rear = g_pan[c->span];
    s32 l = 0, r = 0;
    if (g_sound_mode != MIX_SOUND_MODE_MONO) {
        l = g_pan[c->pan];
        r = g_pan[127 - c->pan];
    }
    s32 f = c->fader;
    s32 a = (c->mode & MIX_MODE_AUXA_PREFADER) ? c->aux_a : f + c->aux_a;
    s32 b = (c->mode & MIX_MODE_AUXB_PREFADER) ? c->aux_b : f + c->aux_b;
    t[0] = (c->mode & MIX_MODE_MUTE) ? 0 : vol(c->input);
    t[1] = vol(f + l + front);   /* vL */
    t[2] = vol(f + r + front);   /* vR */
    t[3] = vol(a + l + front);   /* vAuxAL */
    t[4] = vol(a + r + front);   /* vAuxAR */
    t[5] = vol(b + l + front);   /* vAuxBL */
    t[6] = vol(b + r + front);   /* vAuxBR */
    t[7] = vol(b + rear - 30);   /* vAuxBS */
    t[8] = vol(f + rear - 30);   /* vS */
    t[9] = vol(a + rear - 30);   /* vAuxAS */
}

static void note_hot(const channel *c, char at)
{
    s32 l = g_pan[c->pan], r = g_pan[127 - c->pan];
    s32 level = c->fader + (l > r ? l : r) + g_pan[127 - c->span];
    u32 id = c->voice->index;
    if (level < DB_MAX || g_hot_n >= FZGX_MIX_HOT_MAX || (g_hot_seen >> id & 1)) return;
    g_hot_seen |= (uint64_t)1 << id;
    g_hot[g_hot_n++] = (fzgx_mix_hot){(uint8_t)id, at, c->mode, c->input, c->aux_a, c->aux_b, c->pan, c->span, c->fader, level};
}

unsigned fzgx_mix_take_hot(fzgx_mix_hot out[FZGX_MIX_HOT_MAX])
{
    fzgx_ax_lock();
    unsigned n = g_hot_n;
    memcpy(out, g_hot, n * sizeof *out);
    g_hot_n = 0;
    g_hot_seen = 0;
    fzgx_ax_unlock();
    return n;
}

/* The volume words of the voice in targets() order, each followed by its per-sample delta. */
static u16 *volume_word(AXVPB *v, int i)
{
    return i == 0 ? &v->pb.ve.currentVolume : (u16 *)(void *)&v->pb.mix + 2 * (i - 1);
}

static u16 *delta_word(AXVPB *v, int i)
{
    return i == 0 ? (u16 *)(void *)&v->pb.ve.currentDelta : (u16 *)(void *)&v->pb.mix + 2 * (i - 1) + 1;
}

void MIXInit(void)
{
    for (int i = 0; i <= DB_MAX - DB_MIN; i++) {
        double g = 32768.0 * pow(10.0, (i + DB_MIN) / 200.0);
        g_vol[i] = (u16)(g > 65535.0 ? 65535.0 : g + 0.5);
    }
    for (int i = 0; i < 128; i++) {
        double c = cos(i * M_PI / 254.0);
        double db = c > 0.0 ? 200.0 * log10(c) : DB_MIN;
        g_pan[i] = db < DB_MIN ? DB_MIN : (s32)lround(db);
    }
    fzgx_ax_lock();
    memset(g_ch, 0, sizeof g_ch);
    for (int i = 0; i < AX_MAX_VOICES; i++) {
        g_ch[i].aux_a = g_ch[i].aux_b = DB_MIN;
        g_ch[i].pan = 64;
        g_ch[i].span = 127;
    }
    g_sound_mode = MIX_SOUND_MODE_STEREO;
    fzgx_ax_unlock();
}

void MIXQuit(void)
{
    fzgx_ax_lock();
    for (int i = 0; i < AX_MAX_VOICES; i++) g_ch[i].voice = NULL;
    fzgx_ax_unlock();
}

void MIXSetSoundMode(u32 mode)
{
    fzgx_ax_lock();
    g_sound_mode = mode;
    fzgx_ax_unlock();
}

u32 MIXGetSoundMode(void)
{
    fzgx_ax_lock();
    u32 mode = g_sound_mode;
    fzgx_ax_unlock();
    return mode;
}

void MIXInitChannel(AXVPB *voice, u32 mode, s32 input, s32 auxA, s32 auxB, s32 pan, s32 span, s32 fader)
{
    fzgx_ax_lock();
    channel *c = &g_ch[voice->index];
    *c = (channel){voice, mode & 7, input, auxA, auxB, clamp127((s16)pan), clamp127((s16)span), fader};
    u16 t[10];
    targets(c, t);
    note_hot(c, 'I');
    for (int i = 0; i < 10; i++) {
        *volume_word(voice, i) = t[i];
        *delta_word(voice, i) = 0;
    }
    fzgx_ax_unlock();
}

void MIXReleaseChannel(AXVPB *voice)
{
    fzgx_ax_lock();
    g_ch[voice->index].voice = NULL;
    fzgx_ax_unlock();
}

/* pan, span and fader are cut to 16 bits: the game declares them s16 (sasnd), and AArch64 leaves the upper half of such an
 * argument unextended, so 0xFFA6 (-90) arrived as 65446 and every effect sat at the +6 dB clamp. Their ranges fit. */
#define MIX_SETTER(name, field, expr)          \
    void name(AXVPB *voice, s32 value)         \
    {                                          \
        fzgx_ax_lock();                        \
        g_ch[voice->index].field = (expr);     \
        fzgx_ax_unlock();                      \
    }

MIX_SETTER(MIXSetInput, input, value)
MIX_SETTER(MIXSetAuxA, aux_a, value)
MIX_SETTER(MIXSetAuxB, aux_b, value)
MIX_SETTER(MIXSetPan, pan, clamp127((s16)value))
MIX_SETTER(MIXSetSPan, span, clamp127((s16)value))
MIX_SETTER(MIXSetFader, fader, (s16)value)

s32 MIXGetInput(AXVPB *voice)
{
    fzgx_ax_lock();
    s32 input = g_ch[voice->index].input;
    fzgx_ax_unlock();
    return input;
}

static void set_mode_bit(AXVPB *voice, u32 bit, int on)
{
    fzgx_ax_lock();
    if (on) g_ch[voice->index].mode |= bit;
    else g_ch[voice->index].mode &= ~bit;
    fzgx_ax_unlock();
}

void MIXAuxAPostFader(AXVPB *voice) { set_mode_bit(voice, MIX_MODE_AUXA_PREFADER, 0); }
void MIXAuxAPreFader(AXVPB *voice) { set_mode_bit(voice, MIX_MODE_AUXA_PREFADER, 1); }
void MIXAuxBPostFader(AXVPB *voice) { set_mode_bit(voice, MIX_MODE_AUXB_PREFADER, 0); }
void MIXAuxBPreFader(AXVPB *voice) { set_mode_bit(voice, MIX_MODE_AUXB_PREFADER, 1); }

/* Each volume moves to its target over the next frame; a step under one unit per sample is taken
 * at once, so a ramp always ends on the target. */
void MIXUpdateSettings(void)
{
    fzgx_ax_lock();
    for (int i = 0; i < AX_MAX_VOICES; i++) {
        channel *c = &g_ch[i];
        if (!c->voice) continue;
        u16 t[10];
        targets(c, t);
        note_hot(c, 'U');
        for (int k = 0; k < 10; k++) {
            u16 *cur = volume_word(c->voice, k);
            s32 diff = (s32)t[k] - *cur;
            if (diff > -AX_FRAME_SAMPLES && diff < AX_FRAME_SAMPLES) {
                *cur = t[k];
                *delta_word(c->voice, k) = 0;
            } else {
                *delta_word(c->voice, k) = (u16)(s16)(diff / AX_FRAME_SAMPLES);
            }
        }
    }
    fzgx_ax_unlock();
}
