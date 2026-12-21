/* CPU sampling profiler. About 450 times a second this thread pauses one of the game's threads in turn (the game's main thread,
 * the decode thread, the render thread), reads its context and resumes it, as the watchdog does when a game hangs, and counts the
 * (pc, lr, ra, ra2) in a table of that thread (ra and ra2: the return addresses of the first two frame records, read only
 * where the kernel says the memory is readable). Every WINDOW_S seconds it logs, for each thread, the number of samples and the
 * TOP_N most counted tuples as offsets from the image start ("elf+0x..."): src/tools/cpuprof_report.py resolves them against the
 * fzerogx_game.elf of the same build and gives a share of the time per function and per caller. A thread that waits (a mutex,
 * a condition, a sleep, the retrace) shows at its wait function, so waiting and working tell apart.
 * The paused thread may hold the log's mutex or a newlib lock: nothing but the table is touched until it runs again. */
#include "nx_cpuprof.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "cpuprof_table.h"
#include "log.h"

#define WINDOW_S 10
#define TOP_N 40
#define SAMPLE_PERIOD_NS 2000000ULL   /* between two rounds of the three threads */
#define MAX_FAILS 50   /* consecutive failures after which a thread is given up */

extern char _start[]; /* the image start, relocated */

enum { NTARGETS = 3 };
static struct {
    Handle h;
    const char *name;
    fzgx_cp_table tab;
    unsigned fails, run;   /* failures in the window, in a row */
    Result rc;
} g_t[NTARGETS];
static Thread g_thread;
static UEvent g_stop;
static bool g_running;

static unsigned long long off(uint64_t a) { return (unsigned long long)(a - (uintptr_t)_start); }

/* The frame record at fp, if fp looks like one: 16-byte aligned, at or above `low`, within 64 KiB of the stack pointer and in
 * memory the kernel says is readable (a function built without frame pointers leaves anything in x29). Fills the return address
 * and the next frame pointer. */
static bool frame_at(uint64_t fp, uint64_t low, uint64_t sp, uint64_t *ra, uint64_t *next)
{
    if ((fp & 15) || fp < low || fp - sp > 0x10000) return false;
    MemoryInfo mi;
    u32 page;
    if (R_FAILED(svcQueryMemory(&mi, &page, fp)) || !(mi.perm & Perm_R) || fp + 16 > mi.addr + mi.size) return false;
    *next = ((const uint64_t *)fp)[0];
    *ra = ((const uint64_t *)fp)[1];
    return true;
}

static void sample(int i)
{
    if (g_t[i].h == INVALID_HANDLE || g_t[i].run >= MAX_FAILS) return;
    ThreadContext ctx;
    uint64_t ra = 0, ra2 = 0;
    Result rc = svcSetThreadActivity(g_t[i].h, ThreadActivity_Paused);
    if (R_SUCCEEDED(rc)) {
        rc = svcGetThreadContext3(&ctx, g_t[i].h);
        if (R_SUCCEEDED(rc)) {
            uint64_t next = 0, junk = 0;
            if (frame_at(ctx.fp, ctx.sp, ctx.sp, &ra, &next)) {
                if (!frame_at(next, ctx.fp + 16, ctx.sp, &ra2, &junk)) ra2 = 0;
            } else {
                ra = 0;
            }
        }
        svcSetThreadActivity(g_t[i].h, ThreadActivity_Runnable);
    }
    if (R_FAILED(rc)) {
        g_t[i].fails++;
        g_t[i].run++;
        g_t[i].rc = rc;
        return;
    }
    g_t[i].run = 0;
    fzgx_cp_add(&g_t[i].tab, ctx.pc.x, ctx.lr, ra, ra2);
}

static void report(unsigned secs)
{
    for (int i = 0; i < NTARGETS; i++) {
        if (g_t[i].h == INVALID_HANDLE) continue;
        fzgx_log("cpuprof %s: %u samples in %u s (%u not stored, %u failed%s)", g_t[i].name, g_t[i].tab.total, secs,
                 g_t[i].tab.lost, g_t[i].fails, g_t[i].run >= MAX_FAILS ? ", given up" : "");
        if (g_t[i].fails) fzgx_log("cpuprof %s: last failure 0x%x", g_t[i].name, g_t[i].rc);
        static fzgx_cp_entry top[TOP_N];
        size_t n = fzgx_cp_top(&g_t[i].tab, top, TOP_N);
        for (size_t k = 0; k < n; k++) {
            char ra[24] = "-", ra2[24] = "-";
            if (top[k].ra) snprintf(ra, sizeof ra, "elf+0x%llx", off(top[k].ra));
            if (top[k].ra2) snprintf(ra2, sizeof ra2, "elf+0x%llx", off(top[k].ra2));
            fzgx_log("cpuprof %s: %u pc elf+0x%llx lr elf+0x%llx ra %s ra2 %s", g_t[i].name, top[k].n, off(top[k].pc),
                     off(top[k].lr), ra, ra2);
        }
        fzgx_cp_clear(&g_t[i].tab);
        g_t[i].fails = 0;
    }
}

static void run(void *arg)
{
    (void)arg;
    uint64_t start = armGetSystemTick();
    while (R_FAILED(waitSingle(waiterForUEvent(&g_stop), SAMPLE_PERIOD_NS))) {
        for (int i = 0; i < NTARGETS; i++) sample(i);
        if (armTicksToNs(armGetSystemTick() - start) >= WINDOW_S * 1000000000ULL) {
            report(WINDOW_S);
            start = armGetSystemTick();
        }
    }
    report((unsigned)(armTicksToNs(armGetSystemTick() - start) / 1000000000ULL));
}

void fzgx_cpuprof_start(Handle game, Handle decode, Handle render)
{
    if (g_running) return;
    const Handle h[NTARGETS] = {game, decode, render};
    static const char *const names[NTARGETS] = {"game", "decode", "render"};
    for (int i = 0; i < NTARGETS; i++) {
        fzgx_cp_clear(&g_t[i].tab);
        g_t[i].h = h[i];
        g_t[i].name = names[i];
        g_t[i].fails = g_t[i].run = 0;
    }
    ueventCreate(&g_stop, false);
    if (R_FAILED(threadCreate(&g_thread, run, NULL, NULL, 0x8000, 0x24, 2)) || R_FAILED(threadStart(&g_thread))) {
        fzgx_log("cpuprof: not started");
        return;
    }
    g_running = true;
    fzgx_log("cpuprof: sampling the game, decode and render threads every %u us each, a report every %d s (image at 0x%llx)",
             (unsigned)(SAMPLE_PERIOD_NS / 1000), WINDOW_S, (unsigned long long)(uintptr_t)_start);
}

void fzgx_cpuprof_stop(void)
{
    if (!g_running) return;
    ueventSignal(&g_stop);
    threadWaitForExit(&g_thread);
    threadClose(&g_thread);
    g_running = false;
}

Handle fzgx_cpuprof_thread(void)
{
    return g_running ? g_thread.handle : INVALID_HANDLE;
}
