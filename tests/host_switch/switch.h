/* The few libnx calls src/launcher/log.c makes, on pthreads, for its host test. */
#ifndef HOST_SWITCH_H
#define HOST_SWITCH_H

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

typedef uint32_t u32;
typedef uint64_t u64;
typedef u32 Result;
#define R_FAILED(rc) ((rc) != 0)

typedef pthread_mutex_t Mutex; /* zero-initialised is unlocked, as libnx's */
typedef pthread_cond_t CondVar;
static inline void mutexLock(Mutex *m) { pthread_mutex_lock(m); }
static inline void mutexUnlock(Mutex *m) { pthread_mutex_unlock(m); }
static inline void condvarWait(CondVar *c, Mutex *m) { pthread_cond_wait(c, m); }
static inline void condvarWakeAll(CondVar *c) { pthread_cond_broadcast(c); }

typedef void (*ThreadFunc)(void *);
typedef struct Thread {
    pthread_t id;
    ThreadFunc entry;
    void *arg;
} Thread;
static inline void *host_thread_entry(void *p) { Thread *t = p; t->entry(t->arg); return NULL; }
static inline Result threadCreate(Thread *t, ThreadFunc entry, void *arg, void *stack, size_t size, int prio, int cpu)
{
    (void)stack, (void)size, (void)prio, (void)cpu;
    t->entry = entry;
    t->arg = arg;
    return 0;
}
static inline Result threadStart(Thread *t) { return (Result)pthread_create(&t->id, NULL, host_thread_entry, t); }
static inline Result threadWaitForExit(Thread *t) { return (Result)pthread_join(t->id, NULL); }
static inline Result threadClose(Thread *t) { (void)t; return 0; }

static inline u64 armGetSystemTick(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (u64)ts.tv_sec * 1000000000u + (u64)ts.tv_nsec;
}
static inline u64 armTicksToNs(u64 ticks) { return ticks; }
static inline Result svcOutputDebugString(const char *s, u64 n) { (void)s, (void)n; return 0; }

#endif
