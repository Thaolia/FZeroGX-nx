/* What the launcher hands to the game. */
#ifndef FZGX_LAUNCH_H
#define FZGX_LAUNCH_H

#include "config.h"
#include "discscan.h"

typedef struct fzgx_launch {
    fzgx_disc disc;
    fzgx_aspect aspect;
    int refresh_hz;                       /* 60, or 50 for a PAL disc when chosen */
    char memcard_a[FZGX_PATH_MAX];        /* Dolphin .raw image, created by the launcher if missing */
} fzgx_launch;

/* Runs the game until it exits. The launcher has released the window and the GPU before the
 * call. Returns 0 on a normal exit; a negative value means the game could not start. */
int fzgx_game_run(const fzgx_launch *launch);

#endif
