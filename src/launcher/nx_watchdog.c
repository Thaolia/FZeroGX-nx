/* A game that hangs logs nothing, and Ryujinx shows no PC for a thread that spins. While the
 * game runs, this thread watches the log: after SILENCE_S seconds without a line it pauses the
 * game thread, then the render thread, logs each one's PC, LR and frame-record chain as ELF
 * offsets (resolve them with addr2line on fzerogx_game.elf), and resumes it. A stall is reported
 * MAX_DUMPS times, then again only once the log has moved. */
#include "nx_watchdog.h"

#include <stdbool.h>
#include <stdint.h>

#include "log.h"

#define SILENCE_S 5
#define MAX_DUMPS 3

extern char _start[]; /* the image start, relocated (__start__ is an absolute 0 under PIE) */

static Thread g_thread;
static Handle g_targets[2];
static const char *const NAMES[2] = {"game", "render"};
static UEvent g_stop;
static bool g_running;

static unsigned long elf_offset(uint64_t a)
{
    return (unsigned long)(a - (uintptr_t)_start);
}

/* A frame record read from a paused thread's stack: the link may point anywhere (a stack mid-prologue, a
 * debugger stopping the thread, a leaf with a free fp), and a fault here ends the process: the first
 * watchdog dump under a debugger read 0xf9412c00f00018a0 and the exception handler's svcBreak killed the game.
 * The record must be 16-aligned, above the previous one, close to the stack pointer and mapped readable. */
static bool frame_at(uint64_t fp, uint64_t prev, uint64_t sp, uint64_t *ra, uint64_t *next)
{
    if ((fp & 15) || fp <= prev || fp < sp || fp - sp > 0x100000) return false;
    MemoryInfo mi;
    u32 page;
    if (R_FAILED(svcQueryMemory(&mi, &page, fp)) || !(mi.perm & Perm_R) || fp + 16 > mi.addr + mi.size) return false;
    *next = ((const uint64_t *)fp)[0];
    *ra = ((const uint64_t *)fp)[1];
    return true;
}

/* Everything is copied while the thread is paused and logged once it runs again: the paused
 * thread may hold the log's mutex or a newlib lock. */
static void dump(int n, Handle target, const char *name)
{
    /* Logged before the pause: if the dump never follows, the pause itself did not return. */
    fzgx_log("watchdog: log silent for %d s, pausing the %s thread (%d/%d)", SILENCE_S, name, n, MAX_DUMPS);
    if (R_FAILED(svcSetThreadActivity(target, ThreadActivity_Paused))) {
        fzgx_log("watchdog: cannot pause the %s thread", name);
        return;
    }
    ThreadContext ctx;
    uintptr_t frames[24];
    int nframes = 0;
    Result rc = svcGetThreadContext3(&ctx, target);
    if (R_SUCCEEDED(rc)) {
        uint64_t fp = ctx.fp, prev = 0, ra, next;
        while (nframes < 24 && frame_at(fp, prev, ctx.sp, &ra, &next) && ra) {
            frames[nframes++] = ra;
            prev = fp;
            fp = next;
        }
    }
    svcSetThreadActivity(target, ThreadActivity_Runnable);

    if (R_FAILED(rc)) {
        fzgx_log("watchdog: cannot read the %s thread's context (0x%x)", name, rc);
        return;
    }
    fzgx_log("watchdog: log silent, %s thread (%d/%d): pc elf+0x%lx, lr elf+0x%lx, sp 0x%lx", name, n, MAX_DUMPS,
             elf_offset(ctx.pc.x), elf_offset(ctx.lr), (unsigned long)ctx.sp);
    for (int i = 0; i < 29; i += 4)
        fzgx_log("  x%-2d %016lx %016lx %016lx %016lx", i, (unsigned long)ctx.cpu_gprs[i].x,
                 (unsigned long)ctx.cpu_gprs[i + 1 < 29 ? i + 1 : i].x,
                 (unsigned long)ctx.cpu_gprs[i + 2 < 29 ? i + 2 : i].x,
                 (unsigned long)ctx.cpu_gprs[i + 3 < 29 ? i + 3 : i].x);
    for (int i = 0; i < nframes; i++) fzgx_log("  frame %2d: elf+0x%lx", i, elf_offset(frames[i]));
}

static void watch(void *arg)
{
    (void)arg;
    unsigned seen = fzgx_log_count();
    int dumps = 0;
    while (R_FAILED(waitSingle(waiterForUEvent(&g_stop), SILENCE_S * 1000000000ULL))) {
        unsigned now = fzgx_log_count();
        if (now != seen) {
            seen = now;
            dumps = 0;
            continue;
        }
        if (dumps < MAX_DUMPS) {
            ++dumps;
            for (int t = 0; t < 2; t++)
                if (g_targets[t] != INVALID_HANDLE) dump(dumps, g_targets[t], NAMES[t]);
        }
        seen = fzgx_log_count();
    }
}

void fzgx_watchdog_start(Handle game, Handle render)
{
    if (g_running) return;
    g_targets[0] = game;
    g_targets[1] = render;
    ueventCreate(&g_stop, false);
    if (R_FAILED(threadCreate(&g_thread, watch, NULL, NULL, 0x8000, 0x2A, 2)) ||
        R_FAILED(threadStart(&g_thread))) {
        fzgx_log("watchdog: not started");
        return;
    }
    g_running = true;
}

void fzgx_watchdog_stop(void)
{
    if (!g_running) return;
    ueventSignal(&g_stop);
    threadWaitForExit(&g_thread);
    threadClose(&g_thread);
    g_running = false;
}
