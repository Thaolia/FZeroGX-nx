/* Scripted controller input for port 1, played back frame by frame: test runs reach a menu
 * without anyone holding a pad (the launcher loads sdmc:/switch/fzerogx/auto_input).
 *
 * Text format, one step per line, '#' starts a comment:
 *     @<text>                              wait until the game opens a disc file whose path
 *                                          contains <text> (case-insensitive)
 *     <frames to wait> <buttons> [frames held]
 * Buttons are A B X Y START Z L R UP DOWN LEFT RIGHT, joined with '+'. A button step starts once
 * the previous step is over and `frames to wait` more reads have passed; it is held for
 * `frames held` frames (6 when absent). A frame is one frame the renderer presented: the caller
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

typedef struct fzgx_pad_step {
    char file[FZGX_PAD_SCRIPT_FILE]; /* non-empty: a file step, the fields below are unused */
    uint32_t wait;                   /* frames before the step */
    uint32_t buttons;                /* FZGX_PAD_IN_* */
    uint32_t hold;                   /* frames the buttons stay down */
} fzgx_pad_step;

/* Parses text into steps (at most max). Returns the number of steps, or -1 with *bad_line set to
 * the first line that is not a step (1-based). */
int fzgx_pad_script_parse(const char *text, fzgx_pad_step *steps, int max, int *bad_line);

/* Starts playing steps (copied) from the next frame; n = 0 stops. Not while frames run. */
void fzgx_pad_script_start(const fzgx_pad_step *steps, int n);

/* One frame: advances the script and returns the buttons it holds until the next frame. *step is
 * set to the index of the last step that started on this frame, else -1. */
uint32_t fzgx_pad_script_frame(int *step);

/* The buttons held now; any thread (PADRead). */
uint32_t fzgx_pad_script_buttons(void);

/* A disc file was opened (full path); any thread. */
void fzgx_pad_script_file_opened(const char *path);

/* 1 while steps remain: the script keeps port 1 connected until its last step is over. */
int fzgx_pad_script_active(void);

#endif
