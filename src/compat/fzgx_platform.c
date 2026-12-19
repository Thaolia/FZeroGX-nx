#include "fzgx_platform.h"

#include <stdint.h>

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

static int g_virtual;
static long long g_virtual_now;

void fzgx_platform_virtual_time(int on)
{
    __atomic_store_n(&g_virtual_now, 0, __ATOMIC_RELAXED);
    __atomic_store_n(&g_virtual, on != 0, __ATOMIC_RELEASE);
}

void fzgx_platform_virtual_advance(long long ticks) { __atomic_add_fetch(&g_virtual_now, ticks, __ATOMIC_RELAXED); }

long long fzgx_platform_get_time_base(void)
{
    if (__atomic_load_n(&g_virtual, __ATOMIC_ACQUIRE)) return __atomic_add_fetch(&g_virtual_now, FZGX_VIRTUAL_READ_STEP, __ATOMIC_RELAXED);
    return fzgx_platform_real_time_base();
}

long long fzgx_platform_real_time_base(void)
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

int fzgx_platform_writable(const void *addr, unsigned long len)
{
#ifdef __SWITCH__
    uintptr_t a = (uintptr_t)addr, end = a + len;
    if (end < a) return 0;
    while (a < end) {
        MemoryInfo mi;
        u32 page_info;
        if (R_FAILED(svcQueryMemory(&mi, &page_info, a))) return 0;
        if (mi.type == MemType_Unmapped || !(mi.perm & Perm_W)) return 0;
        a = mi.addr + mi.size;
    }
    return 1;
#else
    (void)addr;
    (void)len;
    return 1;
#endif
}
