/* Host tests for the VI layer (src/platform/vi/vi.c): retrace pacing, frame buffer switch,
 * callbacks, TV formats, and the CPU handed to other game threads during the wait. */
#include "fzgx_platform.h"
#include "os_port.h"
#include "vi_port.h"

#include <dolphin/gx/GXPriv.h>
#include <dolphin/hw_regs.h>
#include <dolphin/os.h>

#include <stdio.h>
#include <string.h>
#include <time.h>

typedef void (*VIRetraceCallback)(u32 retraceCount);
void VIInit(void);
void VIConfigure(const GXRenderModeObj *rm);
void VIFlush(void);
void VIWaitForRetrace(void);
void VISetNextFrameBuffer(void *fb);
void VISetBlack(BOOL black);
u32 VIGetTvFormat(void);
u32 VIGetNextField(void);
u32 VIGetDTVStatus(void);
u32 VIGetCurrentLine(void);
u32 VIGetRetraceCount(void);
VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback callback);
VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback callback);
BOOL OSCreateThread(OSThread *thread, void *(*func)(void *), void *param, void *stack, u32 stackSize,
                    OSPriority priority, u16 attr);
s32 OSResumeThread(OSThread *thread);

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define EQ(a, b) do { long _a = (long)(a), _b = (long)(b); if (_a != _b) { fprintf(stderr, "%s:%d: %s == %ld, expected %ld\n", __FILE__, __LINE__, #a, _a, _b); failures++; } } while (0)

static double secs(void) { return (double)fzgx_platform_get_time_base() / FZGX_TIME_BASE_HZ; }
static void sleep_ms(int ms) { struct timespec d = { 0, ms * 1000000L }; nanosleep(&d, NULL); }

static char g_order[64];
static int g_len;
static u32 g_pre_count;
static void pre(u32 n) { g_pre_count = n; if (g_len < 63) g_order[g_len++] = 'p'; }
static void post(u32 n) { (void)n; if (g_len < 63) g_order[g_len++] = 'P'; }
static void hook(void) { if (g_len < 63) g_order[g_len++] = 'h'; }

static int g_waits;
static void fake_vsync(void) { g_waits++; sleep_ms(2); }

static volatile int g_worker_ran;
static void *worker(void *arg) { (void)arg; g_worker_ran = 1; return NULL; }

static void test_pacing(bool pal, int hz, double period)
{
    fzgx_vi_init(pal, hz);
    VIInit();
    VIWaitForRetrace();                   /* align on a boundary */
    u32 n0 = VIGetRetraceCount();
    double t0 = secs();
    for (int i = 0; i < 6; i++) VIWaitForRetrace();
    double dt = secs() - t0;
    EQ(VIGetRetraceCount(), n0 + 6);
    CHECK(dt > 5.5 * period && dt < 6.5 * period + 0.03);
    sleep_ms((int)(period * 3.5 * 1000)); /* a long frame: the missed retraces count */
    u32 n1 = VIGetRetraceCount();
    VIWaitForRetrace();
    CHECK(VIGetRetraceCount() >= n1 + 4);
    u32 line = VIGetCurrentLine();
    CHECK(line >= 1 && line <= (pal && hz == 50 ? 625u : 525u));
}

static int g_seen[16], g_nseen;
static void skip_cb(int skip) { if (g_nseen < 16) g_seen[g_nseen++] = skip; }
static int g_backlog;
static int backlog_cb(void) { return g_backlog; }

/* Frame skipping: the main thread (the first to wait) keeps a schedule, so a late frame is not followed by a
 * sleep to the boundary after it, and the port is told which frames are not drawn. */
static void test_frame_skip(void)
{
    fzgx_vi_set_skip_callback(skip_cb);

    /* Half and third skip on a fixed pattern, whatever the timing. */
    fzgx_vi_init(false, 60);
    VIInit();
    fzgx_vi_set_frame_skip(FZGX_VI_SKIP_HALF);
    g_nseen = 0;
    for (int i = 0; i < 6; i++) VIWaitForRetrace();
    static const int half[] = { 1, 0, 1, 0, 1, 0 };
    EQ(g_nseen, 6);
    for (int i = 0; i < 6 && i < g_nseen; i++) EQ(g_seen[i], half[i]);
    unsigned ticks, skipped = fzgx_vi_take_skipped(&ticks);
    EQ(ticks, 6);
    EQ(skipped, 3);

    fzgx_vi_set_frame_skip(FZGX_VI_SKIP_THIRD);
    g_nseen = 0;
    for (int i = 0; i < 6; i++) VIWaitForRetrace();
    static const int third[] = { 1, 1, 0, 1, 1, 0 };
    for (int i = 0; i < 6 && i < g_nseen; i++) EQ(g_seen[i], third[i]);

    /* Auto: a frame that ran 25 ms instead of 16.7 is followed by a skipped one, and its wait does not sleep. */
    fzgx_vi_set_frame_skip(FZGX_VI_SKIP_AUTO);
    VIWaitForRetrace();                   /* starts the schedule, on a boundary */
    g_nseen = 0;
    double t0 = secs();
    sleep_ms(25);
    double t1 = secs();
    VIWaitForRetrace();
    CHECK(secs() - t1 < 0.004);
    EQ(g_seen[0], 1);
    u32 n = VIGetRetraceCount();
    sleep_ms(2);                          /* the skipped frame is cheap: the next wait catches up with the schedule */
    VIWaitForRetrace();
    double pair = secs() - t0;
    CHECK(pair > 0.030 && pair < 0.045);  /* two ticks of 16.7 ms for the late frame and the cheap one */
    EQ(g_seen[1], 0);
    CHECK(VIGetRetraceCount() > n);
    for (int i = 0; i < 4; i++) VIWaitForRetrace();    /* on time: nothing skipped */
    for (int i = 2; i < g_nseen; i++) EQ(g_seen[i], 0);

    /* Far behind: the schedule is given up, not caught up at full speed. */
    sleep_ms(120);
    VIWaitForRetrace();
    double t2 = secs();
    VIWaitForRetrace();
    CHECK(secs() - t2 > 0.008);

    /* A backed-up pipeline skips on time too, up to 6 in a row, then one frame is drawn; a short backlog hurts nothing. */
    fzgx_vi_set_backlog_callback(backlog_cb);
    fzgx_vi_set_frame_skip(FZGX_VI_SKIP_AUTO);
    g_backlog = 1;
    g_nseen = 0;
    for (int i = 0; i < 8; i++) VIWaitForRetrace();
    static const int backed[] = { 1, 1, 1, 1, 1, 1, 0, 1 };
    EQ(g_nseen, 8);
    for (int i = 0; i < 8 && i < g_nseen; i++) EQ(g_seen[i], backed[i]);
    g_backlog = 0;
    g_nseen = 0;
    for (int i = 0; i < 4; i++) VIWaitForRetrace();
    for (int i = 0; i < g_nseen; i++) EQ(g_seen[i], 0);
    fzgx_vi_set_backlog_callback(NULL);
    g_nseen = 0;
    for (int i = 0; i < 3; i++) VIWaitForRetrace();    /* no callback: on time, nothing skipped */
    for (int i = 0; i < g_nseen; i++) EQ(g_seen[i], 0);

    fzgx_vi_set_frame_skip(FZGX_VI_SKIP_OFF);
    fzgx_vi_set_skip_callback(NULL);
}

/* The deterministic mode: the count moves by one per wait whatever the host's clock did, each wait moves the
 * game's clock by one period, the callbacks run on the main thread, a second game thread that waits too does
 * not add retraces, and a loop that only reads the count gets a retrace after DET limit reads. */
static volatile int g_det_worker_waits;
static void *det_worker(void *arg)
{
    (void)arg;
    for (int i = 0; i < 3; i++) {
        VIWaitForRetrace();
        g_det_worker_waits++;
    }
    return NULL;
}

static void test_deterministic(void)
{
    fzgx_vi_init(false, 60);
    VIInit();
    fzgx_vi_set_frame_skip(FZGX_VI_SKIP_OFF);
    fzgx_platform_virtual_time(1);
    fzgx_os_set_deterministic(1);
    fzgx_vi_set_deterministic(1);
    g_len = 0;
    VISetPreRetraceCallback(pre);
    VISetPostRetraceCallback(post);
    fzgx_vi_set_retrace_hook(hook);
    const u32 n = VIGetRetraceCount();
    const long long t0 = fzgx_platform_get_time_base();
    sleep_ms(60); /* three periods of the host's clock pass: no retrace is counted for them */
    EQ(VIGetRetraceCount(), n);
    VIWaitForRetrace();
    EQ(VIGetRetraceCount(), n + 1);
    EQ(g_pre_count, n + 1);
    EQ(VIGetCurrentLine(), 1);
    const long long t1 = fzgx_platform_get_time_base();
    EQ(t1 - t0, FZGX_TIME_BASE_HZ / 60 + FZGX_VIRTUAL_READ_STEP);

    static OSThread t;
    CHECK(OSCreateThread(&t, det_worker, NULL, NULL, 0, 30, 1));
    OSResumeThread(&t);
    for (int i = 0; i < 4; i++) VIWaitForRetrace();
    EQ(g_det_worker_waits, 3);
    EQ(VIGetRetraceCount(), n + 5);
    g_order[g_len] = 0;
    CHECK(!strcmp(g_order, "pPhpPhpPhpPhpPh")); /* five retraces, the worker's waits ran none of them */

    for (int i = 0; i < 1000 - 1; i++) EQ(VIGetRetraceCount(), n + 5); /* the read above was the first */
    EQ(VIGetRetraceCount(), n + 6);
    EQ(g_len, 18);

    VISetPreRetraceCallback(NULL);
    VISetPostRetraceCallback(NULL);
    fzgx_vi_set_retrace_hook(NULL);
    fzgx_vi_set_deterministic(0);
    fzgx_os_set_deterministic(0);
    fzgx_platform_virtual_time(0);
}

int main(void)
{
    fzgx_os_thread_init();

    fzgx_vi_init(false, 60);
    EQ(VIGetTvFormat(), FZGX_VI_NTSC);
    EQ(__OSTVMode, FZGX_VI_NTSC);
    fzgx_vi_init(true, 60);
    EQ(VIGetTvFormat(), FZGX_VI_EURGB60);
    EQ(__OSTVMode, FZGX_VI_PAL);              /* the console's mode, not the current format */
    fzgx_vi_init(true, 50);
    EQ(VIGetTvFormat(), FZGX_VI_PAL);
    EQ(__OSTVMode, FZGX_VI_PAL);
    fzgx_vi_init(false, 50);                  /* 50 Hz only for a PAL disc */
    EQ(VIGetTvFormat(), FZGX_VI_NTSC);
    EQ(__OSTVMode, FZGX_VI_NTSC);
    EQ(VIGetDTVStatus(), 1);

    test_pacing(false, 60, 1.0 / 60);
    test_pacing(true, 50, 1.0 / 50);

    /* Frame buffer, black, configuration. */
    fzgx_vi_init(false, 60);
    VIInit();
    fzgx_vi_state st;
    fzgx_vi_get_state(&st);
    CHECK(st.black && st.frame_buffer == NULL);
    static unsigned char fb1[16], fb2[16];
    VISetNextFrameBuffer(fb1);
    VIWaitForRetrace();
    fzgx_vi_get_state(&st);
    CHECK(st.frame_buffer == NULL);            /* not flushed yet */
    VIFlush();
    VISetNextFrameBuffer(fb2);                 /* after the flush: next time */
    VIWaitForRetrace();
    fzgx_vi_get_state(&st);
    CHECK(st.frame_buffer == fb1);
    VIFlush();
    VIWaitForRetrace();
    fzgx_vi_get_state(&st);
    CHECK(st.frame_buffer == fb2);
    VISetBlack(FALSE);
    GXRenderModeObj rm;
    memset(&rm, 0, sizeof rm);
    rm.fbWidth = 640;
    rm.efbHeight = 480;
    rm.xfbHeight = 480;
    VIConfigure(&rm);
    fzgx_vi_get_state(&st);
    CHECK(!st.black);
    EQ(st.fb_width, 640);
    EQ(st.xfb_height, 480);

    /* Callbacks: game pre, frame buffer switch, game post, port hook. */
    CHECK(VISetPreRetraceCallback(pre) == NULL);
    CHECK(VISetPostRetraceCallback(post) == NULL);
    fzgx_vi_set_retrace_hook(hook);
    VIWaitForRetrace();
    VIWaitForRetrace();
    g_order[g_len] = 0;
    CHECK(!strcmp(g_order, "pPhpPh"));
    EQ(g_pre_count, VIGetRetraceCount());
    CHECK(VISetPreRetraceCallback(NULL) == pre);
    VISetPostRetraceCallback(NULL);
    fzgx_vi_set_retrace_hook(NULL);

    /* A renderer pacing on its own vsync. */
    fzgx_vi_set_waiter(fake_vsync);
    u32 n = VIGetRetraceCount();
    VIWaitForRetrace();
    VIWaitForRetrace();
    EQ(g_waits, 2);
    EQ(VIGetRetraceCount(), n + 2);
    fzgx_vi_set_waiter(NULL);

    /* Fields: one in progressive mode, alternating otherwise. */
    OSSetProgressiveMode(1);
    EQ(VIGetNextField(), 1);
    OSSetProgressiveMode(0);
    u32 f0 = VIGetNextField();
    VIWaitForRetrace();
    u32 f1 = VIGetNextField();
    CHECK(f0 <= 1 && f1 <= 1);

    /* The lower-priority game thread runs while the main thread waits for the retrace. */
    static OSThread t;
    CHECK(OSCreateThread(&t, worker, NULL, NULL, 0, 30, 1));
    OSResumeThread(&t);
    CHECK(!g_worker_ran);
    VIWaitForRetrace();
    CHECK(g_worker_ran);

    test_frame_skip();
    test_deterministic();

    if (failures) {
        fprintf(stderr, "test_vi: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_vi: OK\n");
    return 0;
}
