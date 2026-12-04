/*
 * OS threads with the GameCube's scheduling: one CPU, the highest-priority ready thread runs.
 *
 * Every OSThread is a host thread, but only one of them runs game code at a time: the one that
 * holds the "CPU". The CPU changes hands at scheduling points: OSResumeThread of a thread with a
 * higher priority, OSYieldThread, the end or cancellation of the running thread, and the
 * platform layer's blocking waits (fzgx_os_block_begin/end, around a vsync or DVD wait), which
 * are where the console's main thread slept and lower-priority threads got the CPU.
 *
 * Unlike the console, a thread that becomes ready while a lower-priority one runs gets the CPU
 * at the next scheduling point, not at once: there is no interrupt to preempt host code. The
 * game's only thread (bg_common.c, priority 30 against 16 for the main thread) runs a single
 * job per resume, so the main thread waits at most for that job.
 */
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "os_port.h"

#include <dolphin/os.h>

/* Prototypes the decomp's headers do not carry (OSCreateThread, OSResumeThread, OSCancelThread
 * and OSIsThreadTerminated come from dolphin/os/OSThread.h). */
OSThread *OSGetCurrentThread(void);
OSThread *fn_800102AC(void);
void OSYieldThread(void);
s32 OSSuspendThread(OSThread *thread);
BOOL OSSetThreadPriority(OSThread *thread, OSPriority priority);
OSPriority fn_80011358(OSThread *thread);
s32 OSDisableScheduler(void);
s32 OSEnableScheduler(void);
void __OSReschedule(void);
void OSReport(const char *msg, ...);

#define MAX_THREADS 16
#define DEFAULT_PRIORITY 16
#define MIN_HOST_STACK (256 * 1024)

enum { OS_THREAD_STATE_READY = 1, OS_THREAD_STATE_RUNNING = 2, OS_THREAD_STATE_WAITING = 4,
       OS_THREAD_STATE_MORIBUND = 8 };
enum { OS_THREAD_ATTR_DETACH = 1 };

typedef enum { R_READY, R_RUNNING, R_BLOCKED, R_DEAD } run_state;

typedef struct rec {
    bool used;
    OSThread *thread;
    pthread_t host;
    OSPriority priority;
    s32 suspend;
    run_state state;
    unsigned ready_seq;    /* FIFO among equal priorities */
    bool cancel;
    void *(*func)(void *);
    void *param;
    OSThread zombie;       /* takes the place of the game's OSThread once cancelled */
} rec;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_turn = PTHREAD_COND_INITIALIZER;
static rec g_recs[MAX_THREADS];
static rec *g_running;
static unsigned g_seq;
static s32 g_sched_off;   /* OSDisableScheduler depth: no thread switch while positive */
static OSThread g_default_thread;
static _Thread_local rec *t_self;

static void set_os_state(rec *r, u16 state)
{
    r->thread->state = state;
}

/* Gives the CPU to the best ready thread (lowest priority number, then first ready). */
static void schedule_locked(void)
{
    rec *best = NULL;
    for (int i = 0; i < MAX_THREADS; i++) {
        rec *r = &g_recs[i];
        if (!r->used || r->state != R_READY || r->suspend > 0 || r->cancel) continue;
        if (!best || r->priority < best->priority ||
            (r->priority == best->priority && (int)(r->ready_seq - best->ready_seq) < 0))
            best = r;
    }
    g_running = best;
    if (best) {
        best->state = R_RUNNING;
        set_os_state(best, OS_THREAD_STATE_RUNNING);
    }
    pthread_cond_broadcast(&g_turn);
}

static void make_ready_locked(rec *r)
{
    r->state = R_READY;
    r->ready_seq = ++g_seq;
    set_os_state(r, OS_THREAD_STATE_READY);
}

static void finish_locked(rec *r, void *result)
{
    r->state = R_DEAD;
    r->thread->val = result;
    set_os_state(r, (r->thread->attr & OS_THREAD_ATTR_DETACH) ? 0 : OS_THREAD_STATE_MORIBUND);
    r->used = false;
    if (g_running == r) schedule_locked();
    else pthread_cond_broadcast(&g_turn);
}

/* Waits for the CPU; a thread cancelled meanwhile ends here. */
static void wait_turn_locked(rec *self)
{
    while (g_running != self) {
        if (self->cancel) {
            finish_locked(self, NULL);
            pthread_mutex_unlock(&g_lock);
            pthread_exit(NULL);
        }
        pthread_cond_wait(&g_turn, &g_lock);
    }
}

/* A scheduling point of the running thread: it keeps the CPU unless a ready thread of higher
 * priority exists (or it can no longer run: suspended). */
static void reschedule_locked(void)
{
    rec *self = t_self;
    if (!self || g_running != self || g_sched_off > 0) return;
    bool give = self->suspend > 0;
    for (int i = 0; i < MAX_THREADS && !give; i++) {
        rec *r = &g_recs[i];
        give = r->used && r->state == R_READY && r->suspend == 0 && !r->cancel && r->priority < self->priority;
    }
    if (!give) return;
    make_ready_locked(self);
    schedule_locked();
    wait_turn_locked(self);
}

static rec *find_locked(const OSThread *t)
{
    for (int i = 0; i < MAX_THREADS; i++)
        if (g_recs[i].used && g_recs[i].thread == t) return &g_recs[i];
    return NULL;
}

static rec *alloc_locked(OSThread *t)
{
    for (int i = 0; i < MAX_THREADS; i++) {
        if (!g_recs[i].used) {
            memset(&g_recs[i], 0, sizeof g_recs[i]);
            g_recs[i].used = true;
            g_recs[i].thread = t;
            return &g_recs[i];
        }
    }
    return NULL;
}

void fzgx_os_thread_init(void)
{
    pthread_mutex_lock(&g_lock);
    memset(&g_default_thread, 0, sizeof g_default_thread);
    rec *r = alloc_locked(&g_default_thread);
    r->host = pthread_self();
    r->priority = DEFAULT_PRIORITY;
    g_default_thread.priority = g_default_thread.base = DEFAULT_PRIORITY;
    t_self = r;
    g_running = r;
    r->state = R_RUNNING;
    set_os_state(r, OS_THREAD_STATE_RUNNING);
    pthread_mutex_unlock(&g_lock);
}

void fzgx_os_block_begin(void)
{
    if (!t_self) return; /* not a game thread (or threads not set up): nothing to hand over */
    pthread_mutex_lock(&g_lock);
    rec *self = t_self;
    self->state = R_BLOCKED;
    set_os_state(self, OS_THREAD_STATE_WAITING);
    if (g_running == self) schedule_locked();
    pthread_mutex_unlock(&g_lock);
}

void fzgx_os_block_end(void)
{
    if (!t_self) return;
    pthread_mutex_lock(&g_lock);
    rec *self = t_self;
    if (self->cancel) {
        finish_locked(self, NULL);
        pthread_mutex_unlock(&g_lock);
        pthread_exit(NULL);
    }
    make_ready_locked(self);
    if (!g_running) schedule_locked();
    wait_turn_locked(self);
    pthread_mutex_unlock(&g_lock);
}

static void *trampoline(void *arg)
{
    rec *self = arg;
    t_self = self;
    pthread_mutex_lock(&g_lock);
    wait_turn_locked(self);
    pthread_mutex_unlock(&g_lock);

    void *result = self->func(self->param);

    pthread_mutex_lock(&g_lock);
    finish_locked(self, result);
    pthread_mutex_unlock(&g_lock);
    return NULL;
}

BOOL OSCreateThread(OSThread *thread, void *(*func)(void *), void *param, void *stack, u32 stackSize,
                    OSPriority priority, u16 attr)
{
    (void)stack; /* the host thread has its own stack: 64-bit code needs more than the game gave */
    FZGX_TRACE("OSCreateThread(priority %d, stack 0x%x)", (int)priority, stackSize);
    if (!thread || !func || priority < 0 || priority > 31) return FALSE;
    pthread_mutex_lock(&g_lock);
    if (find_locked(thread)) {
        pthread_mutex_unlock(&g_lock);
        return FALSE;
    }
    rec *r = alloc_locked(thread);
    if (!r) {
        pthread_mutex_unlock(&g_lock);
        OSReport("OSCreateThread: more than %d threads\n", MAX_THREADS);
        return FALSE;
    }
    memset(thread, 0, sizeof *thread);
    thread->priority = thread->base = priority;
    thread->attr = attr;
    thread->suspend = 1;
    r->priority = priority;
    r->suspend = 1;
    r->func = func;
    r->param = param;
    make_ready_locked(r);

    pthread_attr_t pa;
    pthread_attr_init(&pa);
    size_t host_stack = stackSize * 8u > MIN_HOST_STACK ? stackSize * 8u : MIN_HOST_STACK;
    pthread_attr_setstacksize(&pa, host_stack);
    pthread_attr_setdetachstate(&pa, PTHREAD_CREATE_DETACHED);
    int rc = pthread_create(&r->host, &pa, trampoline, r);
    pthread_attr_destroy(&pa);
    if (rc != 0) {
        r->used = false;
        set_os_state(r, 0);
        pthread_mutex_unlock(&g_lock);
        OSReport("OSCreateThread: host thread failed (%d): entry %p, game stack 0x%x, host stack 0x%zx, priority %d\n", rc,
                 (void *)func, stackSize, host_stack, (int)priority);
        return FALSE;
    }
    pthread_mutex_unlock(&g_lock);
    return TRUE;
}

s32 OSResumeThread(OSThread *thread)
{
    pthread_mutex_lock(&g_lock);
    rec *r = find_locked(thread);
    if (!r) {
        pthread_mutex_unlock(&g_lock);
        return 0;
    }
    s32 previous = r->suspend;
    if (r->suspend > 0) r->suspend--;
    thread->suspend = r->suspend;
    rec *self = t_self;
    /* A ready thread of higher priority than the caller takes the CPU now. */
    if (r->suspend == 0 && r->state == R_READY && self && g_running == self && r->priority < self->priority &&
        g_sched_off <= 0) {
        make_ready_locked(self);
        schedule_locked();
        wait_turn_locked(self);
    } else if (!g_running) {
        schedule_locked();
    }
    pthread_mutex_unlock(&g_lock);
    return previous;
}

void OSCancelThread(OSThread *thread)
{
    pthread_mutex_lock(&g_lock);
    rec *r = find_locked(thread);
    if (!r) {
        pthread_mutex_unlock(&g_lock);
        return;
    }
    if (r == t_self) {
        finish_locked(r, NULL);
        pthread_mutex_unlock(&g_lock);
        pthread_exit(NULL);
    }
    /* The thread is parked (waiting for the CPU, or blocked in a platform wait): it ends when it
     * next wakes. The game sees it terminated at once, as on the console, and may reuse its
     * OSThread right away: the parked host thread finishes on a private copy. */
    r->cancel = true;
    set_os_state(r, (thread->attr & OS_THREAD_ATTR_DETACH) ? 0 : OS_THREAD_STATE_MORIBUND);
    r->zombie = *thread;
    r->thread = &r->zombie;
    pthread_cond_broadcast(&g_turn);
    pthread_mutex_unlock(&g_lock);
}

BOOL OSIsThreadTerminated(OSThread *thread)
{
    pthread_mutex_lock(&g_lock);
    BOOL done = thread->state == OS_THREAD_STATE_MORIBUND || thread->state == 0;
    pthread_mutex_unlock(&g_lock);
    return done;
}

OSThread *OSGetCurrentThread(void)
{
    return t_self ? t_self->thread : NULL;
}

/* Gives the CPU to another ready thread of the same priority, if any. */
void OSYieldThread(void)
{
    pthread_mutex_lock(&g_lock);
    rec *self = t_self;
    if (self && g_running == self) {
        make_ready_locked(self);
        schedule_locked();
        wait_turn_locked(self);
    }
    pthread_mutex_unlock(&g_lock);
}

OSThread *fn_800102AC(void) /* OSGetCurrentThread, by its address */
{
    return OSGetCurrentThread();
}

/* Raises the thread's suspend count; a thread suspending itself gives the CPU away until
 * resumed. Returns the previous count. */
s32 OSSuspendThread(OSThread *thread)
{
    pthread_mutex_lock(&g_lock);
    rec *r = find_locked(thread);
    if (!r) {
        pthread_mutex_unlock(&g_lock);
        return 0;
    }
    s32 previous = r->suspend++;
    thread->suspend = r->suspend;
    if (r == t_self && g_running == r) {
        r->state = R_READY;
        schedule_locked();
        wait_turn_locked(r);
    }
    pthread_mutex_unlock(&g_lock);
    return previous;
}

/* A new priority is a scheduling point: the caller gives way if a ready thread now outranks it. */
BOOL OSSetThreadPriority(OSThread *thread, OSPriority priority)
{
    if (priority < 0 || priority > 31) return FALSE;
    pthread_mutex_lock(&g_lock);
    rec *r = find_locked(thread);
    if (!r) {
        pthread_mutex_unlock(&g_lock);
        return FALSE;
    }
    r->priority = priority;
    thread->priority = thread->base = priority;
    reschedule_locked();
    pthread_mutex_unlock(&g_lock);
    return TRUE;
}

OSPriority fn_80011358(OSThread *thread) /* OSGetThreadPriority */
{
    return thread->base;
}

s32 OSDisableScheduler(void)
{
    pthread_mutex_lock(&g_lock);
    s32 previous = g_sched_off++;
    pthread_mutex_unlock(&g_lock);
    return previous;
}

s32 OSEnableScheduler(void)
{
    pthread_mutex_lock(&g_lock);
    s32 previous = g_sched_off--;
    pthread_mutex_unlock(&g_lock);
    return previous;
}

void __OSReschedule(void)
{
    pthread_mutex_lock(&g_lock);
    reschedule_locked();
    pthread_mutex_unlock(&g_lock);
}
