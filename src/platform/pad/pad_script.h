/* Scripted controller input, played back frame by frame: test runs reach a menu
 * without anyone holding a pad (the launcher loads sdmc:/switch/fzerogx/auto_input).
 *
 * Text format, one step per line, '#' starts a comment:
 *     @<text>                              wait until the game opens a disc file whose path
 *                                          contains <text> (case-insensitive)
 *     [P<port>] <frames to wait> <buttons> [frames held [every]]
 * Buttons are A B X Y START Z L R UP DOWN LEFT RIGHT, joined with '+'. A button step starts once
 * the previous step is over and `frames to wait` more frames have passed; it is held for
 * `frames held` frames (6 when absent). With `every` the buttons are not held down all that time:
 * they are pressed for the first min(6, every / 2) frames of each `every` frames, so
 * `240 A 1800 50` presses A every 50 frames for 30 seconds, after waiting 240 frames. A step presses the
 * buttons of port 1 unless it starts with P2, P3 or P4 (`P2 60 START`); the steps of all the ports follow one
 * another in the file's order, and every port a step names counts as connected while the script plays.
 * The word CPU in the place of a button (`600 CPU 60`) presses nothing: fzgx_pad_script_frame returns FZGX_PAD_SCRIPT_CPU
 * while it is held, and the launcher then hands the players' machines to the game's computer driver (cpu_drive.h).
 * Hold it during a race, after the countdown.
 * The word NXL is the Switch's own L (no GameCube button either): it presses the CPU pilot's key for the step's port
 * (debug option cpu_pilot).
 * A frame is one frame the renderer presented: the caller
 * calls fzgx_pad_script_frame once per frame (the launcher: from the retrace hook, per frame
 * fzgx_dk_frames counted). Neither PADRead calls nor retraces would do: the game reads its
 * controllers and waits for retraces many times a frame while it boots. A file step counts the opens made since the step
 * before it started, so a load triggered by the previous press is not missed; give it a path
 * that only the awaited screen opens (a menu's .rel, for instance).
 * Standard types only, like pad_port.h. */
#ifndef FZGX_PAD_SCRIPT_H
#define FZGX_PAD_SCRIPT_H

#include <stdint.h>

#define FZGX_PAD_SCRIPT_MAX 256
#define FZGX_PAD_SCRIPT_FILE 48
#define FZGX_PAD_SCRIPT_CPU (1u << 31) /* the word CPU, no button (see above) */
#define FZGX_PAD_SCRIPT_NXL (1u << 30) /* the word NXL: the Switch's own L, for the CPU pilot */

typedef struct fzgx_pad_step {
    char file[FZGX_PAD_SCRIPT_FILE]; /* non-empty: a file step, the fields below are unused */
    uint32_t wait;                   /* frames before the step */
    uint32_t buttons;                /* FZGX_PAD_IN_* */
    uint32_t hold;                   /* frames the step lasts */
    uint32_t every;                  /* 0: held all along, else a press every `every` frames */
    uint32_t port;                   /* 0 to 3: whose buttons */
} fzgx_pad_step;

/* Parses text into steps (at most max). Returns the number of steps, or -1 with *bad_line set to
 * the first line that is not a step (1-based). */
int fzgx_pad_script_parse(const char *text, fzgx_pad_step *steps, int max, int *bad_line);

/* Starts playing steps (copied) from the next frame; n = 0 stops. Not while frames run. */
void fzgx_pad_script_start(const fzgx_pad_step *steps, int n);

/* One frame: advances the script and returns the buttons it holds until the next frame (and FZGX_PAD_SCRIPT_CPU). *step is
 * set to the index of the last step that started on this frame, else -1. */
uint32_t fzgx_pad_script_frame(int *step);

/* The buttons held now; any thread (PADRead). */
uint32_t fzgx_pad_script_buttons(void);
/* The port (0 to 3) those buttons belong to, and the ports the script uses (bit n = port n; port 1 always). */
int fzgx_pad_script_port(void);
unsigned fzgx_pad_script_ports(void);

/* A disc file was opened (full path); any thread. */
void fzgx_pad_script_file_opened(const char *path);

/* 1 while steps remain: the script keeps port 1 connected until its last step is over. */
int fzgx_pad_script_active(void);

#endif
