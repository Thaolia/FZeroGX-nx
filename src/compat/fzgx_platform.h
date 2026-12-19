/* Functions the decomp's portable headers expect from the port (see the decomp's
 * include/gqr.h and include/ppc_ops.h). The types match the decomp's u32/s64 exactly. */
#ifndef FZGX_PLATFORM_H
#define FZGX_PLATFORM_H

/* GQR0..GQR7, the paired-single quantization registers: per thread, as the Gekko saved them
 * in each thread's context. All read 0 until set. */
unsigned int fzgx_platform_get_gqr(int n);
void fzgx_platform_set_gqr(int n, unsigned int v);

/* The Gekko time base as the game reads it: a monotonic count at OS_TIMER_CLOCK, 40.5 MHz (bus clock / 4).
 * The host's clock, unless virtual time is on. */
long long fzgx_platform_get_time_base(void);

/* The host's clock on the same scale, whatever the mode: the port's own pacing and statistics. */
long long fzgx_platform_real_time_base(void);

/* Virtual time (the deterministic mode): the time base the game reads no longer follows the host's clock.
 * It starts at 0, moves by fzgx_platform_virtual_advance (one video period at each retrace) and by
 * FZGX_VIRTUAL_READ_STEP at each read, so that code which spins on the clock still sees it move and two
 * runs that read it the same number of times see the same values. */
#define FZGX_VIRTUAL_READ_STEP 405ll /* 10 microseconds */
void fzgx_platform_virtual_time(int on);
void fzgx_platform_virtual_advance(long long ticks);

#define FZGX_TIME_BASE_HZ 40500000ll

/* Sleeps the calling host thread. Here rather than in the platform layer: code that includes
 * the decomp's headers cannot include libnx's, whose u64/s64 are other types. */
void fzgx_platform_sleep_ns(long long ns);

/* Nonzero when [addr, addr + len) is mapped, writable memory of this process (svcQueryMemory on the
 * console; always on the host). The DVD layer checks a read's destination with it: a service call
 * given an unmapped buffer stops Ryujinx inside the service, with nothing in the game's log. */
int fzgx_platform_writable(const void *addr, unsigned long len);

#endif
