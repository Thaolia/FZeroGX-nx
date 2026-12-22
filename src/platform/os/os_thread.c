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
 *
 * That thread is created and ends again for every image of the gantry's screens (about 60 a
 * second): the host threads are kept in a pool and handed from one OSThread to the next. Creating
 * a detached pthread each time ran the console out of threads after a few dozen (pthread_create
 * failed with ENOMEM), the game's job queue stopped for good and the countdown never drew.
 *
 * The pool is joined when the game ends (fzgx_os_thread_shutdown): libnx takes a thread's stack
 * from the process heap and lends it to the kernel until the thread is joined, and hbloader hands
 * the same process heap to the next NRO, which faulted on the stacks left behind.
 */
#include <pthread.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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
#define MAX_WORKERS 32
#define DEFAULT_PRIORITY 16
#define MIN_HOST_STACK (256 * 1024)

enum { OS_THREAD_STATE_READY = 1, OS_THREAD_STATE_RUNNING = 2, OS_THREAD_STATE_WAITING = 4,
       OS_THREAD_STATE_MORIBUND = 8 };
enum { OS_THREAD_ATTR_DETACH = 1 };

typedef enum { R_READY, R_RUNNING, R_BLOCKED, R_DEAD, R_RETRACE } run_state; /* R_RETRACE: deterministic mode, waiting for the retrace */

struct worker;

typedef struct rec {
    bool used;
    struct worker *worker; /* the pooled host thread running it, NULL for the main thread */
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

/* A pooled host thread: runs the OSThread assigned to `job`, then waits for the next one. */
typedef struct worker {
    pthread_t host;
    pthread_cond_t wake;
    size_t stack;
    rec *job;      /* NULL: idle */
    bool left;     /* the host thread is on its way out: it can be joined */
    bool joined;
    jmp_buf home;  /* where a finished or cancelled thread returns to */
} worker;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static worker g_workers[MAX_WORKERS];
static int g_nworkers;
static pthread_cond_t g_turn = PTHREAD_COND_INITIALIZER;
static rec g_recs[MAX_THREADS];
static rec *g_running;
static unsigned g_seq;
static s32 g_sched_off;   /* OSDisableScheduler depth: no thread switch while positive */
static OSThread g_default_thread;
static _Thread_local rec *t_self;
static _Thread_local worker *t_worker;
/* The deterministic mode: thread switches no longer depend on how long a host wait lasts. A thread keeps the CPU
 * through a disc or renderer wait, and the retrace is one event for all the threads (fzgx_os_retrace_wait). */
static bool g_det;
static bool g_firing; /* a thread is pacing the retrace it is about to deliver */
static pthread_cond_t g_left = PTHREAD_COND_INITIALIZER; /* a pooled host thread is leaving */
static bool g_quit;   /* the game is over: no more game code, the pooled host threads end */

/* Leaves the game thread's code for good (cancel, or end through a platform wait); the host thread
 * goes back to the pool. Called with g_lock released. */
static void end_thread(void)
{
    if (!t_worker) pthread_exit(NULL); /* the main thread: no pool to go back to */
    longjmp(t_worker->home, 1);
}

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
    if (r->worker) r->worker->job = NULL; /* free for the next OSCreateThread at once */
    if (g_running == r) schedule_locked();
    else pthread_cond_broadcast(&g_turn);
}

/* Waits for the CPU; a thread cancelled meanwhile ends here. */
static void wait_turn_locked(rec *self)
{
    while (g_running != self || (g_quit && self->cancel)) { /* at the game's end, even if it had the CPU */
        if (self->cancel) {
            finish_locked(self, NULL);
            pthread_mutex_unlock(&g_lock);
            end_thread();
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
    g_quit = false;
    r->host = pthread_self();
    r->priority = DEFAULT_PRIORITY;
    g_default_thread.priority = g_default_thread.base = DEFAULT_PRIORITY;
    t_self = r;
    g_running = r;
    r->state = R_RUNNING;
    set_os_state(r, OS_THREAD_STATE_RUNNING);
    pthread_mutex_unlock(&g_lock);
}

void fzgx_os_set_deterministic(int on)
{
    pthread_mutex_lock(&g_lock);
    g_det = on != 0;
    pthread_mutex_unlock(&g_lock);
}

int fzgx_os_is_main_thread(void) { return t_self && t_self->thread == &g_default_thread; }

/* The deterministic mode's wait for a retrace. The caller gives up the CPU; once no game thread can run (each
 * waits here, is suspended or has ended), one of the waiters calls pace (the host's wait to the next video
 * period, and whatever advances with it), then every waiter is ready again at once and they run by priority,
 * in the order of their slots among equals. So what each thread does between two retraces never depends on
 * which one the host woke first. Without the mode, or off a game thread: pace alone. */
void fzgx_os_retrace_wait(void (*pace)(void))
{
    rec *self = t_self;
    if (!self || !g_det) {
        pace();
        return;
    }
    pthread_mutex_lock(&g_lock);
    self->state = R_RETRACE;
    set_os_state(self, OS_THREAD_STATE_WAITING);
    if (g_running == self) schedule_locked();
    while (self->state == R_RETRACE) {
        if (self->cancel) {
            finish_locked(self, NULL);
            pthread_mutex_unlock(&g_lock);
            end_thread();
        }
        bool idle = !g_running && !g_firing;
        for (int i = 0; i < MAX_THREADS && idle; i++) {
            const rec *r = &g_recs[i];
            idle = !(r->used && r->state == R_READY && r->suspend == 0 && !r->cancel);
        }
        if (!idle) {
            pthread_cond_wait(&g_turn, &g_lock);
            continue;
        }
        g_firing = true;
        pthread_mutex_unlock(&g_lock);
        pace();
        pthread_mutex_lock(&g_lock);
        g_firing = false;
        for (int i = 0; i < MAX_THREADS; i++)
            if (g_recs[i].used && g_recs[i].state == R_RETRACE) make_ready_locked(&g_recs[i]);
        if (!g_running) schedule_locked();
    }
    wait_turn_locked(self);
    pthread_mutex_unlock(&g_lock);
}

void fzgx_os_block_begin(void)
{
    if (!t_self || g_det) return; /* not a game thread (or threads not set up): nothing to hand over */
    pthread_mutex_lock(&g_lock);
    rec *self = t_self;
    self->state = R_BLOCKED;
    set_os_state(self, OS_THREAD_STATE_WAITING);
    if (g_running == self) schedule_locked();
    pthread_mutex_unlock(&g_lock);
}

void fzgx_os_block_end(void)
{
    if (!t_self || g_det) return;
    pthread_mutex_lock(&g_lock);
    rec *self = t_self;
    if (self->cancel) {
        finish_locked(self, NULL);
        pthread_mutex_unlock(&g_lock);
        end_thread();
    }
    make_ready_locked(self);
    if (!g_running) schedule_locked();
    wait_turn_locked(self);
    pthread_mutex_unlock(&g_lock);
}

/* Runs one OSThread to its end; returns with g_lock released. */
static void run_job(rec *self)
{
    t_self = self;
    pthread_mutex_lock(&g_lock);
    wait_turn_locked(self);
    pthread_mutex_unlock(&g_lock);

    void *result = self->func(self->param);

    pthread_mutex_lock(&g_lock);
    finish_locked(self, result);
    pthread_mutex_unlock(&g_lock);
}

static void *worker_main(void *arg)
{
    worker *w = arg;
    t_worker = w;
    pthread_mutex_lock(&g_lock);
    for (;;) {
        while (!w->job && !g_quit) pthread_cond_wait(&w->wake, &g_lock);
        if (!w->job) break;
        rec *volatile job = w->job;
        pthread_mutex_unlock(&g_lock);
        if (setjmp(w->home) == 0) run_job(job);
        t_self = NULL; /* the job ended (here or through end_thread), its lock released */
        pthread_mutex_lock(&g_lock);
    }
    w->left = true;
    pthread_cond_broadcast(&g_left);
    pthread_mutex_unlock(&g_lock);
    return NULL;
}

/* Hands `r` to an idle pooled host thread with a big enough stack, or starts a new one. */
static int assign_worker_locked(rec *r, size_t stack)
{
    for (int i = 0; i < g_nworkers; i++) {
        worker *w = &g_workers[i];
        if (!w->job && w->stack >= stack) {
            w->job = r;
            r->worker = w;
            pthread_cond_signal(&w->wake);
            return 0;
        }
    }
    if (g_nworkers == MAX_WORKERS) return 12; /* ENOMEM: more host threads than the game can need */
    worker *w = &g_workers[g_nworkers];
    memset(w, 0, sizeof *w);
    pthread_cond_init(&w->wake, NULL);
    w->stack = stack;
    w->job = r;
    pthread_attr_t pa;
    pthread_attr_init(&pa);
    pthread_attr_setstacksize(&pa, stack);
    int rc = pthread_create(&w->host, &pa, worker_main, w);
    pthread_attr_destroy(&pa);
    if (rc != 0) return rc;
    r->worker = w;
    g_nworkers++;
    return 0;
}

int fzgx_os_thread_workers(void)
{
    pthread_mutex_lock(&g_lock);
    int n = g_nworkers;
    pthread_mutex_unlock(&g_lock);
    return n;
}

static int workers_left_locked(void)
{
    int n = 0;
    for (int i = 0; i < g_nworkers; i++) n += !g_workers[i].left;
    return n;
}

int fzgx_os_thread_shutdown(unsigned timeout_ms)
{
    struct timespec until;
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_sec += timeout_ms / 1000;
    until.tv_nsec += (long)(timeout_ms % 1000) * 1000000L;
    if (until.tv_nsec >= 1000000000L) {
        until.tv_sec++;
        until.tv_nsec -= 1000000000L;
    }

    pthread_mutex_lock(&g_lock);
    g_quit = true;
    for (int i = 0; i < MAX_THREADS; i++) {
        rec *r = &g_recs[i];
        if (!r->used || !r->worker || r->cancel) continue;
        /* As OSCancelThread: the game's OSThread reads terminated, the host thread ends on a copy. */
        r->cancel = true;
        set_os_state(r, (r->thread->attr & OS_THREAD_ATTR_DETACH) ? 0 : OS_THREAD_STATE_MORIBUND);
        r->zombie = *r->thread;
        r->thread = &r->zombie;
    }
    pthread_cond_broadcast(&g_turn);
    for (int i = 0; i < g_nworkers; i++) pthread_cond_signal(&g_workers[i].wake);
    while (workers_left_locked() > 0)
        if (pthread_cond_timedwait(&g_left, &g_lock, &until) != 0) break;
    int n = g_nworkers;
    pthread_mutex_unlock(&g_lock);

    for (int i = 0; i < n; i++) {
        worker *w = &g_workers[i];
        pthread_mutex_lock(&g_lock);
        bool join = w->left && !w->joined;
        if (join) w->joined = true;
        pthread_mutex_unlock(&g_lock);
        if (join) pthread_join(w->host, NULL);
    }

    pthread_mutex_lock(&g_lock);
    int left = workers_left_locked();
    if (left == 0) { /* every one is joined: the pool can start again */
        g_nworkers = 0;
        g_quit = false;
    }
    pthread_mutex_unlock(&g_lock);
    return left;
}

BOOL OSCreateThread(OSThread *thread, void *(*func)(void *), void *param, void *stack, u32 stackSize,
                    OSPriority priority, u16 attr)
{
    (void)stack; /* the host thread has its own stack: 64-bit code needs more than the game gave */
    FZGX_TRACE("OSCreateThread(priority %d, stack 0x%x)", (int)priority, stackSize);
    if (!thread || !func || priority < 0 || priority > 31) return FALSE;
    pthread_mutex_lock(&g_lock);
    if (g_quit || find_locked(thread)) {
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

    size_t host_stack = stackSize * 8u > MIN_HOST_STACK ? stackSize * 8u : MIN_HOST_STACK;
    int rc = assign_worker_locked(r, host_stack);
    if (rc != 0) {
        r->used = false;
        set_os_state(r, 0);
        pthread_mutex_unlock(&g_lock);
        OSReport("OSCreateThread: host thread failed (%d): entry %p, game stack 0x%x, host stack 0x%zx, priority %d, "
                 "%d pooled host threads\n", rc, (void *)func, stackSize, host_stack, (int)priority, g_nworkers);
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
        end_thread();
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
