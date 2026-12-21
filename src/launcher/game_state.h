#ifndef FZGX_GAME_STATE_H
#define FZGX_GAME_STATE_H

#include <stdint.h>

/* The game's 32 MiB arena (NULL before the game starts) and the retraces the main game thread has waited for: for the
 * detectors outside game_run.c. */
const unsigned char *fzgx_game_arena_base(void);
uint32_t fzgx_game_ticks(void);
/* Nonzero when the deterministic mode's net sum runs, the only time the determinism detectors log. */
int fzgx_game_net_sum_on(void);

#endif
