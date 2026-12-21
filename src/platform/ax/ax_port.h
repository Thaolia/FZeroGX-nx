/* Port side of the audio layer: rendering 5 ms AX frames, the output thread that paces them, and
 * the hooks the platform glue sets up. The SDK functions (AX, MIX, AXFX, AI) are in ax.c, mix.c
 * and axfx.c, declared in ax_sdk.h. Plain C types only: ax_out.c includes libnx, whose integer
 * typedefs clash with the decomp's. */
#ifndef FZGX_AX_PORT_H
#define FZGX_AX_PORT_H

#include <stdint.h>

#define FZGX_AX_FRAME 160          /* samples per AX frame at 32 kHz (5 ms) */
#define FZGX_AX_FRAME_48K 240      /* the same frame at the 48 kHz output rate */
#define FZGX_AX_OUT_FRAMES 4       /* AX frames per output block (20 ms) */

/* Renders one AX frame into out (interleaved stereo, 32 kHz): every running voice mixed into the
 * main and aux buses, the aux callbacks, then the game's AX frame callback, as the console's DSP
 * frame interrupt did. Called by the output thread; tests call it directly. */
void fzgx_ax_render_frame(int16_t out[2 * FZGX_AX_FRAME]);

/* The console ran the AX callbacks in its audio interrupt, which game code holds off with
 * OSDisableInterrupts. The renderer calls enter/leave around every game callback it runs (frame
 * and aux callbacks), so that the OS layer's interrupt lock can exclude the game thread the same
 * way. NULL hooks (the default) run the callbacks without a lock. */
void fzgx_ax_set_irq_lock(void (*enter)(void), void (*leave)(void));

/* 32 kHz to 48 kHz, linear interpolation, stereo; carries the last input frame from one call to
 * the next. in_frames must be even, so that every call starts on an input sample; returns
 * in_frames * 3 / 2. */
typedef struct fzgx_ax_resampler {
    int16_t last[2];
} fzgx_ax_resampler;
unsigned fzgx_ax_resample(fzgx_ax_resampler *rs, const int16_t *in, unsigned in_frames, int16_t *out);

/* Output thread: renders FZGX_AX_OUT_FRAMES frames at a time, resamples them to 48 kHz and hands
 * them to the output, which paces it. On the Switch the output is audout and the thread runs on
 * core 2; on the host it is the sink below, which must block for as long as the block lasts (or
 * not, in tests). The AX frame callback therefore runs in step with the output, whatever the
 * game's frame rate. 0 on success, a negative FZGX_AX_E_* code otherwise. */
enum { FZGX_AX_E_OUTPUT = -1, FZGX_AX_E_THREAD = -2, FZGX_AX_E_NOMEM = -3, FZGX_AX_E_NOSINK = -4 };
int fzgx_ax_start(void);

/* Pushed mode: the output thread stops rendering and plays the frames fzgx_ax_push_tick renders on the
 * calling (game) thread, once per video period: as many AX frames as keeps 200 a second at video_hz periods a
 * second (3, 3, 4 at 60 Hz), whether an output runs or not. The game's AX callbacks then run at the same point
 * of every period. Returns the frames rendered. Set before the output starts. */
void fzgx_ax_set_pushed(int on);
unsigned fzgx_ax_push_tick(unsigned video_hz);
/* Stops and joins the thread, then closes the output. */
void fzgx_ax_stop(void);
/* The output thread's kernel handle on the Switch, 0 when it is not running or on the host: lets the log name it
 * among the process's threads, whose ids a crash report gives. */
uint32_t fzgx_ax_out_thread(void);

/* What the renderer mixed since the last call (then reset): per voice class, "stream" voices (the game's
 * music, ADX through AXRNA) and "normal" ones (sound effects), the mean and the peak of |sample| each
 * contributes to the main bus (left and right, before the aux sends and the clip), the most voices of
 * the class running in one frame, and how many output samples the final clip cut. For the log line
 * that tells a music level from an effects level. */
/* One voice of the window, with the levels it was mixed at: the ADX music is not of the "stream" type here, so the voices are
 * listed one by one (the loudest eight by their summed contribution) to tell the music's from the effects'. format is the AX
 * sample format (0 ADPCM, 0x0A PCM16, 0x19 PCM8), ve the envelope volume and mix_l / mix_r the main bus volumes at the window's last
 * frame (0x8000 is unity), ratio the 16.16 source ratio. */
typedef struct fzgx_ax_voice {
    uint8_t id, format, type;
    uint32_t ratio, frames, peak;
    uint16_t ve, mix_l, mix_r;
    double mean;
} fzgx_ax_voice;
enum { FZGX_AX_STAT_VOICES = 8 };

typedef struct fzgx_ax_stats {
    uint32_t frames, clipped;
    uint32_t voices_stream, voices_normal;
    uint32_t peak_stream, peak_normal, peak_out;
    double mean_stream, mean_normal;
    unsigned nvoices;
    fzgx_ax_voice voice[FZGX_AX_STAT_VOICES];
} fzgx_ax_stats;
void fzgx_ax_take_stats(fzgx_ax_stats *out);

/* Diagnostic: the raw MIX arguments of the first voices of the window (one record per voice) whose main bus level
 * (fader + pan + span, tenths of a dB) reached the +6 dB clamp, to tell a game that asks for it from a wrong argument.
 * `at` is 'I' for MIXInitChannel, 'U' for the per-frame MIXUpdateSettings. Returns the count and resets the window. */
typedef struct fzgx_mix_hot {
    uint8_t id;
    char at;
    uint32_t mode;
    int32_t input, aux_a, aux_b, pan, span, fader, level;
} fzgx_mix_hot;
enum { FZGX_MIX_HOT_MAX = 6 };
unsigned fzgx_mix_take_hot(fzgx_mix_hot out[FZGX_MIX_HOT_MAX]);

#ifndef __SWITCH__
void fzgx_ax_set_sink(void (*sink)(const int16_t *stereo48k, unsigned frames, void *ctx), void *ctx);
#endif

#endif
