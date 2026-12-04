/*
 * The SDK's VI library for the port: video timing and frame buffer state.
 *
 * Retraces come from a fixed-rate clock (60 Hz, or 50 Hz for a PAL disc in PAL mode) on the
 * 40.5 MHz time base: VIWaitForRetrace sleeps to the next boundary with the CPU handed to the
 * other game threads, as the console's main thread slept until the retrace interrupt. Late
 * frames count every boundary they missed, as the interrupt would have, and the clock never
 * drifts. A renderer can replace the clock with the real vsync (fzgx_vi_set_waiter).
 *
 * At each retrace the game's pre- and post-retrace callbacks run on the game thread, then the
 * port's retrace hook (DVD and CARD completions).
 */
#include <stdbool.h>
#include <string.h>

#include "fzgx_platform.h"
#include "os_port.h"
#include "vi_port.h"

#include <dolphin/gx/GXPriv.h>
#include <dolphin/hw_regs.h>

#include <dolphin/vi.h>

/* Not in dolphin/vi.h. */
u32 VIGetRetraceCount(void);
VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback callback);
VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback callback);
u32 OSGetProgressiveMode(void);

static unsigned g_tv_format = FZGX_VI_NTSC;
/* The console's TV mode (low-memory 0x800000CC, declared by dolphin/hw_regs.h): PAL for a PAL disc,
 * whatever the refresh rate chosen; the current format is VIGetTvFormat's. */
u32 __OSTVMode = FZGX_VI_NTSC;
static long long g_period = FZGX_TIME_BASE_HZ / 60;   /* time base ticks per retrace */
static unsigned g_lines = 525;
static long long g_epoch;          /* time base of retrace 0 */
static u32 g_retraces;
static void *g_next_fb, *g_pending_fb, *g_current_fb;
static bool g_pending, g_black;
/* What each game thread that waits for retraces spent between them: its own work (everything between
 * the end of one wait and the start of the next, hooks included) and the wait itself. A thread gets
 * its slot at its first wait. */
#define STAT_SLOTS 4
static struct { long long work, work_max, wait; unsigned n; } g_stat[STAT_SLOTS];
static unsigned g_nslots;
static _Thread_local int t_slot = -1;
static _Thread_local long long t_work_end;
static unsigned g_fb_width, g_xfb_height, g_efb_height;
static VIRetraceCallback g_pre, g_post;
static void (*g_waiter)(void);
static void (*g_hook)(void);

void fzgx_vi_init(bool pal_disc, int refresh_hz)
{
    bool pal50 = pal_disc && refresh_hz == 50;
    g_tv_format = pal_disc ? (pal50 ? FZGX_VI_PAL : FZGX_VI_EURGB60) : FZGX_VI_NTSC;
    __OSTVMode = pal_disc ? FZGX_VI_PAL : FZGX_VI_NTSC;
    g_period = FZGX_TIME_BASE_HZ / (pal50 ? 50 : 60);
    g_lines = pal50 ? 625 : 525;
}

void fzgx_vi_get_state(fzgx_vi_state *out)
{
    out->frame_buffer = g_current_fb;
    out->black = g_black;
    out->tv_format = g_tv_format;
    out->fb_width = g_fb_width;
    out->xfb_height = g_xfb_height;
    out->efb_height = g_efb_height;
    out->retrace_count = g_retraces;
}

void fzgx_vi_set_waiter(void (*wait_vsync)(void)) { g_waiter = wait_vsync; }
void fzgx_vi_set_retrace_hook(void (*hook)(void)) { g_hook = hook; }

void VIInit(void)
{
    FZGX_TRACE_ONCE("VIInit");
    g_epoch = fzgx_platform_get_time_base();
    g_retraces = 0;
    g_next_fb = g_pending_fb = g_current_fb = NULL;
    g_pending = false;
    g_black = true; /* the SDK starts black until the game turns the picture on */
}

void VIConfigure(const GXRenderModeObj *rm)
{
    FZGX_TRACE_ONCE("VIConfigure");
    if (!rm) return;
    g_fb_width = rm->fbWidth;
    g_xfb_height = rm->xfbHeight;
    g_efb_height = rm->efbHeight;
}

void VISetNextFrameBuffer(void *fb) { g_next_fb = fb; }

/* The frame buffer set since the last flush is shown from the next retrace. */
void VIFlush(void)
{
    FZGX_TRACE_ONCE("VIFlush");
    g_pending_fb = g_next_fb;
    g_pending = true;
}

void VISetBlack(BOOL black) { g_black = black != 0; }

static void sleep_ticks(long long ticks)
{
    if (ticks > 0) fzgx_platform_sleep_ns(ticks * 2000 / 81); /* 40.5 MHz: 81 ticks per 2000 ns */
}

void VIWaitForRetrace(void)
{
    FZGX_TRACE_ONCE("VIWaitForRetrace (first)");
    long long t0 = fzgx_platform_get_time_base();
    if (t_slot < 0) {
        unsigned s = __atomic_fetch_add(&g_nslots, 1, __ATOMIC_RELAXED);
        t_slot = s < STAT_SLOTS ? (int)s : STAT_SLOTS - 1;
    }
    if (t_work_end) {
        long long work = t0 - t_work_end;
        g_stat[t_slot].work += work;
        if (work > g_stat[t_slot].work_max) g_stat[t_slot].work_max = work;
    }
    fzgx_os_block_begin();
    u32 before = g_retraces;
    if (g_waiter) {
        g_waiter();
        g_retraces++;
    } else {
        /* Next boundary after now; boundaries already passed count as retraces too. */
        long long now = fzgx_platform_get_time_base();
        long long elapsed = now - g_epoch;
        long long next = (elapsed / g_period + 1) * g_period;
        sleep_ticks(next - elapsed);
        g_retraces = (u32)(next / g_period);
    }
    fzgx_os_block_end();
    t_work_end = fzgx_platform_get_time_base();
    g_stat[t_slot].wait += t_work_end - t0;
    g_stat[t_slot].n++;

    if (g_retraces == before) g_retraces++;
    if (g_pre) g_pre(g_retraces);
    if (g_pending) {
        g_current_fb = g_pending_fb;
        g_pending = false;
    }
    if (g_post) g_post(g_retraces);
    if (g_hook) g_hook();
}

void fzgx_vi_take_stats(fzgx_vi_thread_stats out[FZGX_VI_STAT_SLOTS])
{
    const double ms = 1000.0 / FZGX_TIME_BASE_HZ;
    for (int i = 0; i < STAT_SLOTS; i++) {
        unsigned n = g_stat[i].n;
        out[i].calls = n;
        out[i].work_avg_ms = n ? (double)g_stat[i].work * ms / n : 0.0;
        out[i].work_max_ms = (double)g_stat[i].work_max * ms;
        out[i].wait_avg_ms = n ? (double)g_stat[i].wait * ms / n : 0.0;
    }
    memset(&g_stat, 0, sizeof g_stat);
}

u32 VIGetRetraceCount(void) { return g_retraces; }

u32 VIGetTvFormat(void) { return g_tv_format; }

/* Progressive output has one field; an interlaced one alternates with every retrace. */
u32 VIGetNextField(void)
{
    return OSGetProgressiveMode() ? 1 : (u32)((g_retraces + 1) & 1);
}

/* A component cable: the game may offer progressive scan, which the port always shows. */
u32 VIGetDTVStatus(void) { return 1; }

/* The scan line the clock is on, from the time since the last boundary. */
u32 VIGetCurrentLine(void)
{
    long long into = (fzgx_platform_get_time_base() - g_epoch) % g_period;
    return (u32)(into * g_lines / g_period) + 1;
}

VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback callback)
{
    VIRetraceCallback old = g_pre;
    g_pre = callback;
    return old;
}

VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback callback)
{
    VIRetraceCallback old = g_post;
    g_post = callback;
    return old;
}

/* The same functions under the names the game links them by. */
VIRetraceCallback fn_8001A78C(VIRetraceCallback callback) { return VISetPreRetraceCallback(callback); }
VIRetraceCallback fn_8001A7D0(VIRetraceCallback callback) { return VISetPostRetraceCallback(callback); }
u32 fn_8001BE6C(void) { return VIGetRetraceCount(); }
