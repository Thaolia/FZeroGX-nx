/* Stall watchdog: when the log stays silent, log where the game and render threads are (see
 * nx_watchdog.c). A thread given as INVALID_HANDLE is skipped. */
#ifndef FZGX_NX_WATCHDOG_H
#define FZGX_NX_WATCHDOG_H

#include <switch.h>

void fzgx_watchdog_start(Handle game, Handle render);
void fzgx_watchdog_stop(void);
/* The watchdog thread's handle, INVALID_HANDLE when it is not running. */
Handle fzgx_watchdog_thread(void);

#endif
