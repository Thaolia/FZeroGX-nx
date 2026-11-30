/* Port side of the OS layer: what the launcher/game glue sets up before the game's first OS
 * call. The SDK functions themselves are in os_core.c, with the decomp's prototypes. */
#ifndef FZGX_OS_PORT_H
#define FZGX_OS_PORT_H

#include <stddef.h>

/* The memory the game's arena functions hand out (the GameCube's MEM1 arena: OSInit set it to
 * the free part of 24 MiB), and the local wall-clock time at start, in seconds since
 * 2000-01-01 00:00 (the GameCube's epoch; its IPL set the time base from the RTC). */
void fzgx_os_init(void *arena, size_t size, long long local_seconds_since_2000);

/* Where OSReport text goes (default: stderr). One call per OSReport, text without a final
 * newline guarantee. */
void fzgx_os_set_report(void (*report)(const char *text));

/* Called by OSPanic after reporting, and by OSResetSystem; must not return (default: abort,
 * and exit for a reset). */
void fzgx_os_set_exit(void (*panic)(void), void (*reset)(int reset, unsigned int code));

/* Video mode the launcher chose, read back through OSGetProgressiveMode (1 = progressive). */
void fzgx_os_set_progressive(unsigned int mode);

#endif
