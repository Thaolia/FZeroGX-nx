#include "fzgx_platform.h"

#ifdef __SWITCH__
#include <switch.h>
#else
#include <time.h>
#endif

static _Thread_local unsigned int t_gqr[8];

unsigned int fzgx_platform_get_gqr(int n)
{
    return (n >= 0 && n < 8) ? t_gqr[n] : 0;
}

void fzgx_platform_set_gqr(int n, unsigned int v)
{
    if (n >= 0 && n < 8) t_gqr[n] = v;
}

void fzgx_platform_sleep_ns(long long ns)
{
    if (ns <= 0) return;
#ifdef __SWITCH__
    svcSleepThread(ns);
#else
    struct timespec d = { (time_t)(ns / 1000000000), (long)(ns % 1000000000) };
    nanosleep(&d, NULL);
#endif
}

long long fzgx_platform_get_time_base(void)
{
#ifdef __SWITCH__
    /* The system counter runs at 19.2 MHz: 40.5 / 19.2 = 135 / 64 exactly, no drift. */
    return (long long)(((unsigned __int128)armGetSystemTick() * 135u) >> 6);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    unsigned __int128 ns = (unsigned __int128)ts.tv_sec * 1000000000u + (unsigned long)ts.tv_nsec;
    return (long long)(ns * 81u / 2000u); /* 40.5 MHz = 81 ticks per 2000 ns */
#endif
}
