/* Host tests for the OS thread scheduler (src/platform/os/os_thread.c). */
#include "os_port.h"

#include <dolphin/os.h>

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

BOOL OSCreateThread(OSThread *thread, void *(*func)(void *), void *param, void *stack, u32 stackSize,
                    OSPriority priority, u16 attr);
s32 OSResumeThread(OSThread *thread);
void OSCancelThread(OSThread *thread);
OSThread *OSGetCurrentThread(void);
void OSYieldThread(void);
s32 OSSuspendThread(OSThread *thread);
BOOL OSSetThreadPriority(OSThread *thread, OSPriority priority);
OSPriority fn_80011358(OSThread *thread);
OSThread *fn_800102AC(void);
s32 OSDisableScheduler(void);
s32 OSEnableScheduler(void);
void __OSReschedule(void);

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define EQ(a, b) do { long _a = (long)(a), _b = (long)(b); if (_a != _b) { fprintf(stderr, "%s:%d: %s == %ld, expected %ld\n", __FILE__, __LINE__, #a, _a, _b); failures++; } } while (0)

static char g_log[64];
static int g_len;
static void mark(char c) { if (g_len < 63) g_log[g_len++] = c; g_log[g_len] = 0; }
static void reset_log(void) { g_len = 0; g_log[0] = 0; }

static void host_wait(void)
{
    /* A platform wait: the CPU is given away for its duration. */
    fzgx_os_block_begin();
    struct timespec d = { 0, 20 * 1000 * 1000 };
    nanosleep(&d, NULL);
    fzgx_os_block_end();
}

static void *worker(void *arg) { mark(*(char *)arg); return arg; }
static void *worker_twice(void *arg)
{
    mark(*(char *)arg);
    OSYieldThread();
    mark(*(char *)arg);
    return NULL;
}

static OSThread t1, t2, t3;
static unsigned char stack[4096];

static int g_runs;
static void *count_run(void *arg)
{
    (void)arg;
    g_runs++;
    return NULL;
}

/* The game creates a thread for every image of its gantry screens: host threads must be reused. */
static void test_pool_reuses_host_threads(void)
{
    static OSThread th;
    int before = fzgx_os_thread_workers();
    g_runs = 0;
    for (int i = 0; i < 400; i++) {
        CHECK(OSCreateThread(&th, count_run, NULL, stack + sizeof stack, sizeof stack, 30, 1));
        OSResumeThread(&th);
        while (!OSIsThreadTerminated(&th)) host_wait();
    }
    EQ(g_runs, 400);
    CHECK(fzgx_os_thread_workers() - before <= 2);

    /* a cancelled thread hands its host thread back too */
    int mid = fzgx_os_thread_workers();
    for (int i = 0; i < 100; i++) {
        static char c = 'z';
        CHECK(OSCreateThread(&th, worker, &c, stack + sizeof stack, sizeof stack, 30, 1));
        OSCancelThread(&th);
        host_wait();
    }
    CHECK(fzgx_os_thread_workers() - mid <= 2);
}

static void test_low_priority_runs_when_main_waits(void)
{
    reset_log();
    static char a = 'a';
    CHECK(OSCreateThread(&t1, worker, &a, stack + sizeof stack, sizeof stack, 30, 1));
    CHECK(!OSIsThreadTerminated(&t1));
    EQ(OSResumeThread(&t1), 1);
    mark('M');                 /* main keeps the CPU: the worker has lower priority */
    host_wait();               /* the worker runs while main waits */
    mark('m');
    EQ(strcmp(g_log, "Mam"), 0);
    CHECK(OSIsThreadTerminated(&t1));
    EQ(t1.state, 0);           /* detached: gone */

    /* The game recreates its thread in the same OSThread. */
    reset_log();
    CHECK(OSCreateThread(&t1, worker, &a, stack + sizeof stack, sizeof stack, 30, 1));
    OSResumeThread(&t1);
    host_wait();
    EQ(strcmp(g_log, "a"), 0);
}

static void test_high_priority_runs_at_once(void)
{
    reset_log();
    static char b = 'b';
    CHECK(OSCreateThread(&t2, worker, &b, NULL, 0, 10, 0));
    mark('1');
    OSResumeThread(&t2);       /* priority 10 beats main's 16: runs before this returns */
    mark('2');
    EQ(strcmp(g_log, "1b2"), 0);
    EQ(t2.state, 8);           /* not detached: moribund */
    CHECK(t2.val == &b);
    CHECK(OSIsThreadTerminated(&t2));
}

static void test_cancel(void)
{
    static char c = 'c';
    reset_log();
    CHECK(OSCreateThread(&t3, worker, &c, NULL, 0, 30, 1));
    OSCancelThread(&t3);       /* still suspended: never runs */
    CHECK(OSIsThreadTerminated(&t3));
    host_wait();
    EQ(strcmp(g_log, ""), 0);

    /* Cancelled while ready but not yet run, then the OSThread is reused at once. */
    CHECK(OSCreateThread(&t3, worker, &c, NULL, 0, 30, 1));
    OSResumeThread(&t3);
    OSCancelThread(&t3);
    CHECK(OSIsThreadTerminated(&t3));
    CHECK(OSCreateThread(&t3, worker, &c, NULL, 0, 30, 1));
    OSResumeThread(&t3);
    host_wait();
    EQ(strcmp(g_log, "c"), 0);
}

static void test_yield_same_priority(void)
{
    static char x = 'x', y = 'y';
    reset_log();
    CHECK(OSCreateThread(&t1, worker_twice, &x, NULL, 0, 20, 1));
    CHECK(OSCreateThread(&t2, worker_twice, &y, NULL, 0, 20, 1));
    OSResumeThread(&t1);
    OSResumeThread(&t2);
    host_wait();               /* x, yield to y, y, yield to x, x, y */
    EQ(strcmp(g_log, "xyxy"), 0);
    CHECK(OSIsThreadTerminated(&t1) && OSIsThreadTerminated(&t2));
}

static s32 g_suspend_prev = -1;

static void *suspends_itself(void *arg)
{
    (void)arg;
    mark('s');
    g_suspend_prev = OSSuspendThread(OSGetCurrentThread());
    mark('r');
    return NULL;
}

static void test_suspend_priority_scheduler(void)
{
    /* A thread that suspends itself gives the CPU back and goes on once resumed. */
    reset_log();
    CHECK(OSCreateThread(&t1, suspends_itself, NULL, NULL, 0, 20, 1));
    OSResumeThread(&t1);
    host_wait();
    EQ(strcmp(g_log, "s"), 0);
    EQ(t1.suspend, 1);
    EQ(OSResumeThread(&t1), 1);
    host_wait();
    EQ(strcmp(g_log, "sr"), 0);
    EQ(g_suspend_prev, 0);

    /* Raising a ready thread above the caller is a scheduling point. */
    static char p = 'p';
    reset_log();
    CHECK(OSCreateThread(&t2, worker, &p, NULL, 0, 20, 1));
    EQ(fn_80011358(&t2), 20);
    OSResumeThread(&t2);       /* 20 is below main's 16: waits */
    mark('1');
    CHECK(OSSetThreadPriority(&t2, 10));
    mark('2');
    EQ(strcmp(g_log, "1p2"), 0);
    CHECK(!OSSetThreadPriority(&t2, 40));

    /* With the scheduler off, a higher-priority thread waits for __OSReschedule. */
    static char q = 'q';
    reset_log();
    EQ(OSDisableScheduler(), 0);
    CHECK(OSCreateThread(&t3, worker, &q, NULL, 0, 10, 1));
    OSResumeThread(&t3);
    mark('a');
    EQ(OSEnableScheduler(), 1);
    __OSReschedule();
    mark('b');
    EQ(strcmp(g_log, "aqb"), 0);
    CHECK(fn_800102AC() == OSGetCurrentThread());
}

static void test_misc(void)
{
    CHECK(OSGetCurrentThread() != NULL);
    EQ(OSGetCurrentThread()->priority, 16);
    CHECK(!OSCreateThread(&t1, worker, NULL, NULL, 0, 32, 0)); /* priorities are 0-31 */
    EQ(OSResumeThread(&t1), 0);                                /* unknown thread */
}

/* The deterministic mode: three threads that each wait for the retrace. Whatever each one's host wait
 * lasts, a retrace is paced once, when all three wait, and they then run by priority (the main thread 16, the
 * two others 20 in the order of their slots). A host wait no longer gives the CPU away. */
static int g_paces;
static void pace(void)
{
    g_paces++;
    struct timespec d = { 0, (g_paces % 3) * 3 * 1000 * 1000 };
    nanosleep(&d, NULL);
}

static void *retrace_looper(void *arg)
{
    for (int i = 0; i < 4; i++) {
        mark(*(char *)arg);
        if (*(char *)arg == 'p') host_wait(); /* keeps the CPU: 'q' must not run inside it */
        fzgx_os_retrace_wait(pace);
    }
    return NULL;
}

static void test_deterministic_retrace(void)
{
    static char p = 'p', q = 'q';
    /* Without the mode the call is the pace alone. */
    g_paces = 0;
    fzgx_os_retrace_wait(pace);
    EQ(g_paces, 1);

    CHECK(fzgx_os_is_main_thread());
    fzgx_os_set_deterministic(1);
    for (int round = 0; round < 3; round++) {
        reset_log();
        g_paces = 0;
        CHECK(OSCreateThread(&t1, retrace_looper, &p, stack + sizeof stack, sizeof stack, 20, 1));
        CHECK(OSCreateThread(&t2, retrace_looper, &q, stack + sizeof stack, sizeof stack, 20, 1));
        OSResumeThread(&t1);
        OSResumeThread(&t2);
        for (int i = 0; i < 5; i++) {
            mark('M');
            fzgx_os_retrace_wait(pace);
        }
        mark('.');
        CHECK(!strcmp(g_log, "MpqMpqMpqMpqM."));
        EQ(g_paces, 5);
    }
    fzgx_os_set_deterministic(0);
}

/* Threads of this process, the sanitizer's own included. */
static int host_threads(void)
{
    DIR *d = opendir("/proc/self/task");
    if (!d) return -1;
    int n = 0;
    for (const struct dirent *e; (e = readdir(d)) != NULL;)
        if (e->d_name[0] != '.') n++;
    closedir(d);
    return n;
}

static void host_sleep(long ms)
{
    struct timespec d = { ms / 1000, ms % 1000 * 1000 * 1000 };
    nanosleep(&d, NULL);
}

static void *long_wait(void *arg)
{
    mark('w');
    fzgx_os_block_begin();
    host_sleep(300);
    fzgx_os_block_end();
    mark(*(char *)arg); /* never: the thread ends with its wait once the game is over */
    return NULL;
}

/* The game leaves main with threads in every state: none of their host threads may survive the NRO. */
static void test_shutdown_ends_every_host_thread(void)
{
    static OSThread never_resumed, suspended, waiting;
    static char z = 'Z';
    reset_log();
    CHECK(OSCreateThread(&suspended, suspends_itself, NULL, NULL, 0, 20, 1));
    CHECK(OSCreateThread(&never_resumed, worker, &z, NULL, 0, 30, 1));
    CHECK(OSCreateThread(&waiting, long_wait, &z, NULL, 0, 20, 1));
    OSResumeThread(&suspended);
    OSResumeThread(&waiting);
    host_wait(); /* 'suspended' parks itself, 'waiting' enters its platform wait */
    EQ(strcmp(g_log, "sw"), 0);

    int pooled = fzgx_os_thread_workers();
    int before = host_threads();
    CHECK(pooled >= 3 && before > pooled);
    EQ(fzgx_os_thread_shutdown(20), 1);   /* 'waiting' is still asleep: bounded, and counted */
    alarm(5);    /* the main thread goes on to tear the game down: its own waits must still return */
    host_wait();
    alarm(0);
    EQ(fzgx_os_thread_shutdown(2000), 0); /* its wait ends, so does it */
    EQ(fzgx_os_thread_workers(), 0);
    for (int i = 0; i < 100 && host_threads() != before - pooled; i++) host_sleep(10);
    EQ(host_threads(), before - pooled);
    EQ(strcmp(g_log, "sw"), 0); /* no game code ran after the shutdown */
    CHECK(OSIsThreadTerminated(&suspended) && OSIsThreadTerminated(&never_resumed) && OSIsThreadTerminated(&waiting));

    /* The pool starts again if threads are created afterwards. */
    static char a = 'a';
    reset_log();
    CHECK(OSCreateThread(&t1, worker, &a, NULL, 0, 10, 1));
    OSResumeThread(&t1);
    EQ(strcmp(g_log, "a"), 0);
    EQ(fzgx_os_thread_shutdown(2000), 0);
}

int main(void)
{
    fzgx_os_thread_init();
    test_misc();
    test_low_priority_runs_when_main_waits();
    test_high_priority_runs_at_once();
    test_cancel();
    test_yield_same_priority();
    test_suspend_priority_scheduler();
    test_pool_reuses_host_threads();
    test_deterministic_retrace();
    test_shutdown_ends_every_host_thread();
    if (failures) {
        fprintf(stderr, "test_os_thread: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_os_thread: OK\n");
    return 0;
}
