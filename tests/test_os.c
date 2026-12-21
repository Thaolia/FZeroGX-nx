/* Host tests for the OS core (src/platform/os/os_core.c) against the decomp's dolphin/os.h. */
#include "os_port.h"
#include "fzgx_platform.h"

#include <dolphin/hw_regs.h>
#include <dolphin/os.h>

#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

void *OSGetArenaLo(void);
void *OSAllocFromArenaLo(u32 size, u32 align);
void *OSAllocFromArenaHi(u32 size, u32 align);
void OSSetArenaLo(void *addr);
void OSReport(const char *msg, ...);
u32 OSGetProgressiveMode(void);
u32 OSGetEuRgb60Mode(void);
void OSSetEuRgb60Mode(u32 mode);

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define EQ(a, b) do { long long _a = (long long)(a), _b = (long long)(b); if (_a != _b) { fprintf(stderr, "%s:%d: %s == %lld, expected %lld\n", __FILE__, __LINE__, #a, _a, _b); failures++; } } while (0)

static char g_last[1200];
static void capture(const char *t) { snprintf(g_last, sizeof g_last, "%s", t); }
static jmp_buf g_jump;
static void panic_jump(void) { longjmp(g_jump, 1); }

static _Alignas(64) unsigned char g_arena[4096];

static void test_arena(void)
{
    fzgx_os_init(g_arena, sizeof g_arena, 0);
    CHECK(OSGetArenaLo() == g_arena);
    CHECK(OSGetArenaHi() == g_arena + sizeof g_arena);
    unsigned char *a = OSAllocFromArenaLo(10, 32);
    CHECK(a == g_arena);
    CHECK(OSGetArenaLo() == g_arena + 32);          /* size rounded to the alignment */
    unsigned char *b = OSAllocFromArenaLo(1, 1);
    CHECK(b == g_arena + 32);
    unsigned char *c = OSAllocFromArenaLo(8, 32);
    CHECK(c == g_arena + 64);                       /* start rounded up */
    unsigned char *h = OSAllocFromArenaHi(100, 32);
    CHECK(h == g_arena + sizeof g_arena - 128);
    CHECK(OSGetArenaHi() == h);

    fzgx_os_set_exit(panic_jump, NULL);
    fzgx_os_set_report(capture);
    if (!setjmp(g_jump)) {
        OSAllocFromArenaLo(8192, 32);
        CHECK(!"panic expected");
    }
    CHECK(strstr(g_last, "OSAllocFromArenaLo") != NULL);
    fzgx_os_set_exit(NULL, NULL);
    fzgx_os_set_report(NULL);
}

static void cal(OSTime t, OSCalendarTime *c) { OSTicksToCalendarTime(t, c); }

static void test_calendar(void)
{
    const long long HZ = FZGX_TIME_BASE_HZ;
    OSCalendarTime c;
    cal(0, &c);
    EQ(c.year, 2000); EQ(c.mon, 0); EQ(c.mday, 1); EQ(c.wday, 6); EQ(c.yday, 0);
    EQ(c.hour, 0); EQ(c.min, 0); EQ(c.sec, 0); EQ(c.msec, 0); EQ(c.usec, 0);

    /* Against the C library's UTC conversion for many instants, 1990 to 2090. */
    for (long long s = -315532800LL; s < 2840140800LL; s += 7777777) {
        time_t t = (time_t)(s + 946684800LL);
        struct tm tm;
        gmtime_r(&t, &tm);
        cal(s * HZ + HZ / 2, &c);
        EQ(c.year, tm.tm_year + 1900); EQ(c.mon, tm.tm_mon); EQ(c.mday, tm.tm_mday);
        EQ(c.wday, tm.tm_wday); EQ(c.yday, tm.tm_yday);
        EQ(c.hour, tm.tm_hour); EQ(c.min, tm.tm_min); EQ(c.sec, tm.tm_sec);
        EQ(c.msec, 500); EQ(c.usec, 0);
    }
    /* 2024-02-29 12:34:56.789012 */
    long long days = 0;
    for (int y = 2000; y < 2024; y++) days += (y % 4 == 0) ? 366 : 365;
    days += 31 + 28;
    long long t = (days * 86400 + 12 * 3600 + 34 * 60 + 56) * HZ + 789012LL * HZ / 1000000 + 1;
    cal(t, &c);
    EQ(c.year, 2024); EQ(c.mon, 1); EQ(c.mday, 29); EQ(c.yday, 59);
    EQ(c.hour, 12); EQ(c.min, 34); EQ(c.sec, 56); EQ(c.msec, 789); EQ(c.usec, 12);
}

static void test_time_and_misc(void)
{
    /* 2026-11-30 00:00:00 local is 9830 days after 2000-01-01. */
    fzgx_os_init(g_arena, sizeof g_arena, 9830LL * 86400);
    OSCalendarTime c;
    OSTicksToCalendarTime(OSGetTime(), &c);
    EQ(c.year, 2026); EQ(c.mon, 10); EQ(c.mday, 30); EQ(c.wday, 1);
    OSTime a = OSGetTime(), b = OSGetTime();
    CHECK(b >= a);
    OSTime before = OSGetTime();
    OSTick tick = OSGetTick();
    CHECK((u32)(tick - (OSTick)before) < (u32)FZGX_TIME_BASE_HZ); /* low 32 bits of the time */

    fzgx_os_set_report(capture);
    OSReport("value %d %s", 42, "ok");
    CHECK(!strcmp(g_last, "value 42 ok"));
    fzgx_os_set_report(NULL);

    fzgx_os_set_progressive(1);
    EQ(OSGetProgressiveMode(), 1);
    OSSetProgressiveMode(0);
    EQ(OSGetProgressiveMode(), 0);
    EQ(OSGetResetCode(), 0);
}

/* The PAL title code reads the console's EuRGB60 flag at boot, forces it to 0 for the 50 Hz screen, and sets it again
 * from the player's choice: a stored flag, the way the SDK keeps it in the SRAM, not a function of the video mode. */
static void test_eurgb60(void)
{
    EQ(OSGetEuRgb60Mode(), 0);          /* a fresh SRAM */
    fzgx_os_set_eurgb60(1);             /* the launcher's 60 Hz choice on a PAL disc */
    EQ(OSGetEuRgb60Mode(), 1);
    u32 boot = OSGetEuRgb60Mode();      /* game_main.c: saved, then forced to 0 */
    OSSetEuRgb60Mode(0);
    EQ(boot, 1);
    EQ(OSGetEuRgb60Mode(), 0);
    OSSetEuRgb60Mode(1);                /* prog.c: OSSetEuRgb60Mode(screen->unk_2 != 0) */
    EQ(OSGetEuRgb60Mode(), 1);
    OSSetEuRgb60Mode(0);
    EQ(OSGetEuRgb60Mode(), 0);
    OSSetEuRgb60Mode(3);                /* the SDK stores one bit: (mode << 6) & 0x40 */
    EQ(OSGetEuRgb60Mode(), 1);
    OSSetEuRgb60Mode(2);
    EQ(OSGetEuRgb60Mode(), 0);
}

/* The globals dolphin/hw_regs.h asks the port for: the timer clock is the time base, and the
 * engine's matrices sit at the start of the 32-byte aligned locked cache. */
static void test_hw_globals(void)
{
    EQ(OS_TIMER_CLOCK, FZGX_TIME_BASE_HZ);
    EQ(sizeof fzgx_platform_locked_cache, 0x4000);
    EQ(LC_BASE & 31, 0);
    EQ(LC_BASE, (uptr)fzgx_platform_locked_cache);
}

int main(void)
{
    test_hw_globals();
    test_arena();
    test_calendar();
    test_time_and_misc();
    test_eurgb60();
    if (failures) {
        fprintf(stderr, "test_os: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_os: OK\n");
    return 0;
}
