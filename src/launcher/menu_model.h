/* The launcher's menu without its input and output: the rows, what each one changes, and the
 * description of the screen (menu_view.h) built from the state. Nothing here touches the console,
 * the SD card or the pad, so the host tests and the preview tool use the very code the launcher runs. */
#ifndef FZGX_MENU_MODEL_H
#define FZGX_MENU_MODEL_H

#include <stdbool.h>

#include "config.h"
#include "discscan.h"
#include "menu_view.h"

#define FZGX_ROOT "sdmc:/switch/fzerogx"

enum { ROW_DISC, ROW_ASPECT, ROW_REFRESH, ROW_CARD_SIZE, ROW_CLOCKS, ROW_FRAME_SKIP, ROW_ONLINE, ROW_CONTROLLERS, ROW_SHADERS, ROW_DEBUG, ROW_START, ROW_COUNT };
/* The debug view: one row per option with a state of its own (fzgx_debug.h), then the settings that only
 * matter when looking for a fault, then the way back. */
enum { DROW_FPS = FZGX_DBG_COUNT, DROW_AUDIO, DROW_EFB, DROW_BACK, DROW_COUNT };
enum { VIEW_MAIN, VIEW_DEBUG };

typedef struct menu {
    fzgx_config cfg;
    fzgx_disc discs[FZGX_MAX_DISCS];
    int ndiscs;
    int disc;
    int row;
    int view;           /* VIEW_* */
    int drow;           /* the selected row of the debug view */
    char card_path[FZGX_PATH_MAX];
    int card_state;     /* 1 present and valid, 0 missing, <0 GCMC_E_* */
    int card_blocks, card_free;
    char message[160];
    char build[64];     /* the build line of the log */
    char built_id[7];   /* the game ID this NRO's game code was built from ("GFZE01" for the USA NRO, "GFZP01" for the EUR one); empty: no check */
    int shaders_pending;   /* shader keys the game found in no pack, waiting to be compiled (shader_build.h) */
    bool player_on[4];  /* the controllers of players 1 to 4 as the console reports them */
    char players[4][32];
} menu;

int menu_is_pal(const fzgx_disc *d);

/* Whether the selected disc is the version this NRO runs (always true while built_id is empty). */
bool menu_disc_ok(const menu *m);
/* The first disc this NRO can run, or -1: the launcher starts on it rather than on a disc it would refuse. */
int menu_first_compatible(const menu *m);
/* True if Start may run the selected disc. When it may not, says why in m->message (a disc of another version
 * would run the game code on data it was not built for and crash). */
bool menu_can_start(menu *m);

/* Left (-1) or right (+1) on the selected row of the main view. Returns true when the disc changed: the
 * caller refreshes the memory card of the new one. */
bool menu_change(menu *m, int dir);
/* The same in the debug view; "Back" returns to the main view. */
void menu_change_debug(menu *m, int dir);

/* Fills v with the screen of m. quit_left_ms is what is left of the Minus hold (below 0 while it is up). */
void menu_build_view(const menu *m, int quit_left_ms, int quit_total_ms, fzgx_view *v);
/* The screen shown while the two consoles meet: role is FZGX_ONLINE_HOST or _JOIN, address the one to give (host) or the
 * one called (join), state a fzgx_net_state (net_session.h), done of total the card's pieces. */
void menu_build_online(const char *build, int role, const char *address, int state, unsigned done, unsigned total, int quit_left_ms,
                       int quit_total_ms, fzgx_view *v);
/* A screen of lines under the title, for the refusal to run outside application mode. */
void menu_build_notice(const char *build, const char *const *lines, int nlines, int quit_left_ms, int quit_total_ms, fzgx_view *v);
/* The screen shown while the launcher compiles shaders: done of total, how long the last one took and the whole run so far. */
void menu_build_progress(const char *build, int done, int total, int failed, const char *kind, unsigned last_ms, unsigned elapsed_ms,
                         fzgx_view *v);

#endif
