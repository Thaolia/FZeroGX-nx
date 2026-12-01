/* Stall watchdog: when the log stays silent, log where a chosen thread is (see nx_watchdog.c). */
#ifndef FZGX_NX_WATCHDOG_H
#define FZGX_NX_WATCHDOG_H

#include <switch.h>

void fzgx_watchdog_start(Handle thread);
void fzgx_watchdog_stop(void);

#endif
