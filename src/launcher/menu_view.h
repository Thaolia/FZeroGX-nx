/* What the launcher shows: the picture of its menus, drawn with paint.h from a plain description of
 * the screen. main.c fills a fzgx_view from its state and hands it here, so the layout is
 * independent of the menu's logic and can be drawn and checked on the host. */
#ifndef FZGX_MENU_VIEW_H
#define FZGX_MENU_VIEW_H

#include <stdbool.h>

#include "paint.h"

#define FZGX_VIEW_W 1280
#define FZGX_VIEW_H 720
#define FZGX_VIEW_MAX_ROWS 32

typedef enum { FZGX_TONE_NORMAL, FZGX_TONE_DIM, FZGX_TONE_GOOD, FZGX_TONE_WARN, FZGX_TONE_BAD } fzgx_tone;

/* How a row answers the pad: CYCLE changes with left and right, OPEN does something with A, START is the
 * button that launches the game. */
typedef enum { FZGX_ROW_CYCLE, FZGX_ROW_OPEN, FZGX_ROW_START } fzgx_row_kind;

typedef enum { FZGX_SCREEN_MAIN, FZGX_SCREEN_DEBUG, FZGX_SCREEN_NOTICE } fzgx_screen;

typedef struct fzgx_view_row {
    char label[96];
    char value[96];
    int kind;       /* fzgx_row_kind */
    int tone;       /* fzgx_tone of the value */
    bool enabled;   /* false: drawn greyed (a START with no disc) */
} fzgx_view_row;

typedef struct fzgx_view {
    int screen;                     /* fzgx_screen */
    char build[64];                 /* the build line of the log, shown small in the corner */
    int nrows, selected;
    fzgx_view_row rows[FZGX_VIEW_MAX_ROWS];

    /* The debug screen's notes under the list, and the notice screen's lines. */
    int nnotes;
    char notes[4][200];

    /* The main screen's side panels. */
    bool has_disc;
    bool disc_ok;                   /* the selected disc is the version this NRO runs */
    char game_id[16], region[16], kind[16], file[96];
    int revision, disc_index, disc_count;
    bool has_le;
    int card_state;                 /* 1 present, 0 missing, below 0 an error */
    char card_file[96];
    int card_blocks, card_free;
    bool player_on[4];
    char players[4][32];

    bool cancel;                    /* the notice screen's button is B, Cancel */
    int progress_done, progress_total;   /* the notice screen draws a progress bar while total is above 0 */

    char message[200];              /* shown in the toast under the list while not empty */
    int quit_left_ms, quit_total_ms;   /* Minus held: what is left of the hold; below 0 while it is up */
} fzgx_view;

/* Moves the selection's highlight and the debug list's scroll smoothly. */
typedef struct fzgx_view_anim {
    float pos, scroll;
    bool started;
} fzgx_view_anim;

/* Paints the backdrop (gradient, lights, speed streaks) once. */
void fzgx_view_paint_background(fzgx_canvas *bg);
/* The backdrop plus the panels of one screen (fzgx_screen): what does not change while the screen is up. The panels'
 * shadows are the costly part of a frame, so they are painted here, once per screen, and every frame starts from a copy. */
void fzgx_view_paint_static(fzgx_canvas *layer, const fzgx_canvas *bg, int screen);

/* Puts the highlight on the selection with no movement (a new screen). */
void fzgx_view_anim_reset(fzgx_view_anim *a, const fzgx_view *v);
/* Advances the animation by dt_ms; true while it still moves, so the caller keeps drawing. */
bool fzgx_view_anim_step(fzgx_view_anim *a, const fzgx_view *v, int dt_ms);

/* Draws the whole screen into dst: the static layer of v->screen, then the text, the highlight and the overlays.
 * a is the animation state, or NULL for a still picture with the highlight on the selection. */
void fzgx_view_draw(fzgx_canvas *dst, const fzgx_canvas *layer, const fzgx_view *v, const fzgx_view_anim *a);

#endif
