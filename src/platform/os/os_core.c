/*
 * Core of the SDK's OS library for the port: arena, time base and calendar, reports and panics,
 * video/sound modes and reset. Threads, alarms and modules live in their own files.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fzgx_platform.h"
#include "os_port.h"

#include <dolphin/hw_regs.h>
#include <dolphin/os.h>

/* Prototypes the decomp's os.h does not carry (the arena ones come from dolphin/os/OSArena.h). */
void OSReport(const char *msg, ...);
u32 OSGetProgressiveMode(void);
u32 OSGetEuRgb60Mode(void);
void OSSetEuRgb60Mode(u32 mode);
u32 OSGetSoundMode(void);
void OSSetSaveRegion(void *start, void *end);
void OSResetSystem(int reset, u32 resetCode, BOOL forceMenu);

/* Low-memory globals and the locked cache, which the decomp's dolphin/hw_regs.h declares outside
 * MWCC for the port to define. The bus clock is the GameCube's 162 MHz (the time base is a quarter
 * of it, FZGX_TIME_BASE_HZ). The locked cache is the Gekko's 16 KiB scratch area the engine keeps
 * its working matrices in; 32-byte lines, as dcbz_l clears them. */
u32 __OSBusClock = 162000000;
u8 fzgx_platform_locked_cache[0x4000] __attribute__((aligned(32)));

static unsigned char *g_arena_lo, *g_arena_hi;
static long long g_time_offset;  /* OSGetTime() = time base + offset */
static u32 g_progressive;
static u32 g_eurgb60;

static void report_stderr(const char *text) { fputs(text, stderr); }
static void panic_abort(void) { abort(); }
static void reset_exit(int reset, unsigned int code)
{
    (void)reset;
    (void)code;
    exit(0);
}

static void (*g_report)(const char *) = report_stderr;
static void (*g_panic)(void) = panic_abort;
static void (*g_reset)(int, unsigned int) = reset_exit;

void fzgx_os_init(void *arena, size_t size, long long local_seconds_since_2000)
{
    g_arena_lo = arena;
    g_arena_hi = (unsigned char *)arena + size;
    g_time_offset = local_seconds_since_2000 * FZGX_TIME_BASE_HZ - fzgx_platform_get_time_base();
}

void fzgx_os_set_report(void (*report)(const char *)) { g_report = report ? report : report_stderr; }

void fzgx_os_set_exit(void (*panic)(void), void (*reset)(int, unsigned int))
{
    g_panic = panic ? panic : panic_abort;
    g_reset = reset ? reset : reset_exit;
}

void fzgx_os_set_progressive(unsigned int mode) { g_progressive = mode; }
void fzgx_os_set_eurgb60(unsigned int mode) { g_eurgb60 = mode & 1; }

/* --- arena --------------------------------------------------------------------------------- */

static uintptr_t round_up(uintptr_t v, u32 align) { return align > 1 ? (v + align - 1) & ~(uintptr_t)(align - 1) : v; }
static uintptr_t round_down(uintptr_t v, u32 align) { return align > 1 ? v & ~(uintptr_t)(align - 1) : v; }

void *OSGetArenaLo(void) { return g_arena_lo; }
void *OSGetArenaHi(void) { return g_arena_hi; }
void OSSetArenaLo(void *addr)
{
    FZGX_TRACE("OSSetArenaLo(%p)", addr);
    g_arena_lo = addr;
}

void OSSetArenaHi(void *addr)
{
    FZGX_TRACE("OSSetArenaHi(%p)", addr);
    g_arena_hi = addr;
}

/* Both ends move by whole multiples of the alignment, as in the SDK. Running past the other end
 * is the game's bug, as on the console: it is reported, and the panic hook stops the game. */
void *OSAllocFromArenaLo(u32 size, u32 align)
{
    uintptr_t p = round_up((uintptr_t)g_arena_lo, align);
    uintptr_t end = round_up(p + size, align);
    if (end > (uintptr_t)g_arena_hi) OSPanic(__FILE__, __LINE__, "OSAllocFromArenaLo: %u bytes do not fit", size);
    g_arena_lo = (unsigned char *)end;
    FZGX_TRACE("OSAllocFromArenaLo(0x%x, %u) = %p", size, align, (void *)p);
    return (void *)p;
}

void *OSAllocFromArenaHi(u32 size, u32 align)
{
    uintptr_t top = round_down((uintptr_t)g_arena_hi, align);
    uintptr_t p = top - round_up(size, align);
    if (p < (uintptr_t)g_arena_lo || p > top) OSPanic(__FILE__, __LINE__, "OSAllocFromArenaHi: %u bytes do not fit", size);
    g_arena_hi = (unsigned char *)p;
    FZGX_TRACE("OSAllocFromArenaHi(0x%x, %u) = %p", size, align, (void *)p);
    return (void *)p;
}

/* --- time ----------------------------------------------------------------------------------- */

OSTime OSGetTime(void) { return (OSTime)(fzgx_platform_get_time_base() + g_time_offset); }
OSTick OSGetTick(void) { return (OSTick)OSGetTime(); }

static int is_leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static long long floor_div(long long a, long long b)
{
    long long q = a / b;
    return (a % b != 0 && (a < 0) != (b < 0)) ? q - 1 : q;
}

/* Ticks since 2000-01-01 00:00 (a Saturday) to a calendar date: months 0-11, days of the year
 * from 0, weekdays from 0 = Sunday, as the SDK's OSCalendarTime. */
void OSTicksToCalendarTime(OSTime ticks, OSCalendarTime *td)
{
    long long secs = floor_div(ticks, FZGX_TIME_BASE_HZ);
    long long rest = ticks - secs * FZGX_TIME_BASE_HZ; /* 0 .. 40.5M-1 */
    long long us = rest * 1000000 / FZGX_TIME_BASE_HZ;
    td->msec = (int)(us / 1000);
    td->usec = (int)(us % 1000);

    long long days = floor_div(secs, 86400);
    long long sod = secs - days * 86400;
    td->hour = (int)(sod / 3600);
    td->min = (int)(sod / 60 % 60);
    td->sec = (int)(sod % 60);
    td->wday = (int)(((days + 6) % 7 + 7) % 7);

    int year = 2000;
    while (days < 0) {
        year--;
        days += is_leap(year) ? 366 : 365;
    }
    for (;;) {
        int len = is_leap(year) ? 366 : 365;
        if (days < len) break;
        days -= len;
        year++;
    }
    td->year = year;
    td->yday = (int)days;
    static const int month_days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int mon = 0;
    for (;;) {
        int len = month_days[mon] + (mon == 1 && is_leap(year));
        if (days < len) break;
        days -= len;
        mon++;
    }
    td->mon = mon;
    td->mday = (int)days + 1;
}

/* --- reports, panics, modes, reset ----------------------------------------------------------- */

static int g_trace;

void fzgx_os_set_trace(int on)
{
    __atomic_store_n(&g_trace, on != 0, __ATOMIC_RELAXED);
}

void fzgx_os_trace(int *seen, const char *fmt, ...)
{
    if (!__atomic_load_n(&g_trace, __ATOMIC_RELAXED)) return;
    if (seen && __atomic_exchange_n(seen, 1, __ATOMIC_RELAXED)) return;
    char buf[512];
    int n = snprintf(buf, sizeof buf, "trace: ");
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf + n, sizeof buf - (size_t)n, fmt, ap);
    va_end(ap);
    g_report(buf);
}

void OSReport(const char *msg, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, msg);
    vsnprintf(buf, sizeof buf, msg, ap);
    va_end(ap);
    g_report(buf);
}

void OSPanic(const char *file, int line, const char *msg, ...)
{
    char buf[1024];
    int n = snprintf(buf, sizeof buf, "OSPanic in %s:%d: ", file ? file : "?", line);
    va_list ap;
    va_start(ap, msg);
    vsnprintf(buf + n, sizeof buf - (size_t)n, msg, ap);
    va_end(ap);
    size_t len = strlen(buf);
    if (len + 1 < sizeof buf && (len == 0 || buf[len - 1] != '\n')) {
        buf[len] = '\n';
        buf[len + 1] = 0;
    }
    g_report(buf);
    g_panic();
    abort(); /* the hook must not return */
}

void OSSetProgressiveMode(u32 mode) { g_progressive = mode; }
u32 OSGetProgressiveMode(void) { return g_progressive; }

/* The PAL game reads this flag at boot, forces it to 0 for its 50 Hz screen and sets it from the player's choice; the SDK keeps one
 * SRAM bit ((mode << 6) & 0x40), and nothing here writes it back to a file. */
u32 OSGetEuRgb60Mode(void) { return g_eurgb60; }
void OSSetEuRgb60Mode(u32 mode) { g_eurgb60 = mode & 1; }

/* Stereo: the Switch mixes to stereo (OS_SOUND_MODE_STEREO = 1). */
u32 OSGetSoundMode(void) { return 1; }

/* A cold start: no reset code from a previous run. */
u32 OSGetResetCode(void) { return 0; }

/* Memory kept across a reset on the console. The port restarts the game from the launcher,
 * which keeps nothing, so there is nothing to record. */
void OSSetSaveRegion(void *start, void *end)
{
    (void)start;
    (void)end;
}

void OSResetSystem(int reset, u32 resetCode, BOOL forceMenu)
{
    (void)forceMenu;
    OSReport("OSResetSystem(%d, 0x%x)\n", reset, resetCode);
    g_reset(reset, resetCode);
    exit(0); /* the hook must not return */
}
