/* What the launcher hands to the game. */
#ifndef FZGX_LAUNCH_H
#define FZGX_LAUNCH_H

#include <stdbool.h>

#include "config.h"
#include "discscan.h"

typedef struct fzgx_launch {
    fzgx_disc disc;
    fzgx_aspect aspect;
    int refresh_hz;                       /* 60, or 50 for a PAL disc when chosen */
    char memcard_a[FZGX_PATH_MAX];        /* Dolphin .raw image, created by the launcher if missing */
    int efb_scale;                        /* 2 or 1 (config efb_scale) */
    int show_fps;                         /* config show_fps */
    int audio;                            /* config audio: 0 starts no audio thread */
    int overclock;                        /* config overclock: 1 raises the CPU and GPU clocks while the game runs */
    int frame_skip;                       /* config frame_skip: FZGX_SKIP_* */
    int wide;                             /* the save's Wide Screen option read as on (the 4:3 stretch mode, or the online host's) */
    int online;                           /* a session is open (net_play.h): the deterministic mode, and the pads of both consoles */
    int one_view;                         /* online: this console shows its own player only, on the whole screen (the host's choice) */
    unsigned debug;                       /* debug options on for this run (bit n = option n of fzgx_debug.h) */
} fzgx_launch;

/* Runs the game until it exits. The launcher has released the window and the GPU before the
 * call. Returns 0 on a normal exit; a negative value means the game could not start. */
int fzgx_game_run(const fzgx_launch *launch);

/* appletMainLoop(), called at most until it first returns false: after that the app is in the
 * background and another call would wait forever. Every loop of the process uses this. */
bool fzgx_applet_running(void);

/* Minus held 3 seconds quits the app (main.c): the menus feed it, and so does the game's pad poll (pad_nx.c). */
void fzgx_minus_poll(bool down);

/* GX self-test (gx_selftest.c): draws a synthetic scene through the whole render path for a
 * second and a half, capturing one frame to capture_path. The launcher has released the window
 * and the GPU before the call. 0 on success. */
int fzgx_gx_selftest(const char *capture_path);

#endif
