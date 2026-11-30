/* The port's AR and ARQ libraries: the ARAM stack allocator, DMA in both directions, and ARQ's
 * synchronous service with its priority order, chunk size and callbacks; under ThreadSanitizer,
 * posts from two threads that spin on their callback's flag as the game does. */
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ar_port.h"
#include <dolphin/ar.h>
#include <dolphin/arq.h>
#include "os_port.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); g_fail = 1; } } while (0)

static jmp_buf g_panic;
static void on_panic(void) { longjmp(g_panic, 1); }
static void on_reset(int reset, unsigned int code) { (void)reset; (void)code; }
static int g_reports;
static void count_report(const char *text) { (void)text; g_reports++; }

static void test_alloc(void)
{
    static u32 lengths[3];
    CHECK(ARInit(lengths, 3) == 0x4000);
    CHECK(ARAlloc(0x100) == 0x4000);
    CHECK(ARAlloc(0x2000) == 0x4100);
    CHECK(lengths[0] == 0x100 && lengths[1] == 0x2000);
    CHECK(ARInit(NULL, 0) == 0x4000);   /* already initialised: nothing reset */
    CHECK(ARAlloc(0x20) == 0x6100);
    u32 len = 0;
    CHECK(ARFree(&len) == 0x6100 && len == 0x20);
    CHECK(ARFree(&len) == 0x4100 && len == 0x2000);
    CHECK(ARAlloc(0x40) == 0x4100);     /* the freed room is reused */
    CHECK(ARAlloc(0x40) == 0x4140);
    volatile int panicked = 0;          /* the length stack holds three entries */
    if (setjmp(g_panic)) panicked = 1;
    else ARAlloc(0x20);
    CHECK(panicked);
    CHECK(ARFree(NULL) == 0x4140);
    CHECK(ARFree(&len) == 0x4100 && len == 0x40);
    CHECK(ARFree(&len) == 0x4000 && len == 0x100);
    int before = g_reports;
    CHECK(ARFree(&len) == 0x4000 && len == 0); /* nothing left: reported, nothing changes */
    CHECK(g_reports == before + 1);
    CHECK(ARAlloc(FZGX_AR_SIZE - 0x4000) == 0x4000);   /* all of ARAM above the reserved part */
    panicked = 0;
    if (setjmp(g_panic)) panicked = 1;
    else ARAlloc(0x20);
    CHECK(panicked);
    ARFree(NULL);
    CHECK(ARGetDMAStatus() == 0);
}

static void test_dma(void)
{
    u8 src[64], dst[64];
    for (int i = 0; i < 64; i++) src[i] = (u8)(i * 7 + 1);
    ARStartDMA(ARAM_DIR_MRAM_TO_ARAM, (uptr)src, 0x10000, sizeof src);
    CHECK(memcmp(fzgx_ar_memory() + 0x10000, src, sizeof src) == 0);
    memset(dst, 0, sizeof dst);
    ARStartDMA(ARAM_DIR_ARAM_TO_MRAM, (uptr)dst, 0x10008, 16);
    CHECK(memcmp(dst, src + 8, 16) == 0 && dst[16] == 0);
    /* the last bytes of ARAM, then a range past its end: reported and ignored */
    ARStartDMA(ARAM_DIR_MRAM_TO_ARAM, (uptr)src, FZGX_AR_SIZE - 4, 4);
    CHECK(memcmp(fzgx_ar_memory() + FZGX_AR_SIZE - 4, src, 4) == 0);
    int before = g_reports;
    memset(dst, 0xAA, sizeof dst);
    ARStartDMA(ARAM_DIR_ARAM_TO_MRAM, (uptr)dst, FZGX_AR_SIZE - 4, 8);
    ARStartDMA(ARAM_DIR_MRAM_TO_ARAM, (uptr)src, 0xFFFFFFF0u, 0x20);
    CHECK(g_reports == before + 2 && dst[0] == 0xAA);
}

/* --- ARQ --------------------------------------------------------------------------------- */

static char g_order[32];
static int g_norder;
static ARQRequest g_req[8];
static u8 g_buf[8][32];

static void record(uptr r)
{
    const ARQRequest *q = (const ARQRequest *)r;
    g_order[g_norder++] = (char)('0' + (q - g_req));
}

static void post_last(uptr r);

/* Posted from inside a callback: everything waits for the running drain, high priority first. */
static void post_more(uptr r)
{
    record(r);
    ARQPostRequest(&g_req[1], 0, ARQ_TYPE_MRAM_TO_ARAM, ARQ_PRIORITY_LOW, (uptr)g_buf[1], 0x20000, 32, record);
    ARQPostRequest(&g_req[2], 0, ARQ_TYPE_MRAM_TO_ARAM, ARQ_PRIORITY_HIGH, (uptr)g_buf[2], 0x20020, 32, record);
    ARQPostRequest(&g_req[3], 0, ARQ_TYPE_MRAM_TO_ARAM, ARQ_PRIORITY_LOW, (uptr)g_buf[3], 0x20040, 32, record);
    ARQPostRequest(&g_req[4], 0, ARQ_TYPE_MRAM_TO_ARAM, ARQ_PRIORITY_HIGH, (uptr)g_buf[4], 0x20060, 32, post_last);
    CHECK(g_norder == 1);   /* none of them served inside this callback */
}

/* A high-priority request posted by a callback still goes before the queued low ones. */
static void post_last(uptr r)
{
    record(r);
    ARQPostRequest(&g_req[5], 0, ARQ_TYPE_MRAM_TO_ARAM, ARQ_PRIORITY_HIGH, (uptr)g_buf[5], 0x20080, 32, record);
}

static volatile int g_flag;
static void clear_flag(uptr r) { (void)r; g_flag = 0; }

static void test_arq(void)
{
    ARQInit();
    CHECK(ARQGetChunkSize() == 4096);
    CHECK(ARQSetChunkSize(100) == 100);
    CHECK(ARQGetChunkSize() == 128);
    ARQSetChunkSize(64);
    CHECK(ARQGetChunkSize() == 64);
    ARQInit();
    CHECK(ARQGetChunkSize() == 4096);

    /* main to ARAM: done, request filled in and callback run before the post returns */
    u8 data[40];
    for (int i = 0; i < 40; i++) data[i] = (u8)(0xC0 + i);
    g_flag = 1;
    ARQRequest r;
    ARQPostRequest(&r, 7, ARQ_TYPE_MRAM_TO_ARAM, ARQ_PRIORITY_HIGH, (uptr)data, 0x30000, 40, clear_flag);
    CHECK(g_flag == 0);
    CHECK(memcmp(fzgx_ar_memory() + 0x30000, data, 40) == 0);
    CHECK(r.owner == 7 && r.type == ARQ_TYPE_MRAM_TO_ARAM && r.priority == ARQ_PRIORITY_HIGH);
    CHECK(r.source == (uptr)data && r.dest == 0x30000 && r.length == 40 && r.callback == clear_flag);
    CHECK(r.next == NULL);

    /* ARAM to main; an ARAM address keeps only its low 32 bits, a main address all of its own */
    u8 back[40] = {0};
    uptr aram = (uptr)0x30004 | (sizeof(uptr) > 4 ? (uptr)0xDEAD << (4 * sizeof(uptr)) : 0);
    ARQPostRequest(&r, 0, ARQ_TYPE_ARAM_TO_MRAM, ARQ_PRIORITY_LOW, aram, (uptr)back, 8, NULL);
    CHECK(memcmp(back, data + 4, 8) == 0 && back[8] == 0);

    /* order of requests posted while a drain runs */
    for (int i = 0; i < 8; i++) memset(g_buf[i], 0x10 + i, sizeof g_buf[i]);
    g_norder = 0;
    ARQPostRequest(&g_req[0], 0, ARQ_TYPE_MRAM_TO_ARAM, ARQ_PRIORITY_LOW, (uptr)g_buf[0], 0x1FFE0, 32, post_more);
    g_order[g_norder] = 0;
    CHECK(strcmp(g_order, "024513") == 0);
    for (int i = 0; i < 6; i++) CHECK(fzgx_ar_memory()[0x1FFE0 + 32 * i] == 0x10 + i);
}

/* --- two posting threads (ThreadSanitizer) ------------------------------------------------ */

#define ROUNDS 300

typedef struct poster {
    int id;
    volatile int busy;
    u8 data[64], back[64];
    ARQRequest req;
} poster;

static void done(uptr r)
{
    poster *p = (poster *)((u8 *)r - offsetof(poster, req));
    __atomic_store_n(&p->busy, 0, __ATOMIC_RELEASE);
}

static void *poster_thread(void *arg)
{
    poster *p = arg;
    u32 aram = 0x40000 + 0x1000 * (u32)p->id;
    for (int n = 0; n < ROUNDS; n++) {
        for (int i = 0; i < 64; i++) p->data[i] = (u8)(n + i + p->id * 100);
        __atomic_store_n(&p->busy, 1, __ATOMIC_RELEASE);
        ARQPostRequest(&p->req, 0, ARQ_TYPE_MRAM_TO_ARAM, (u32)(n & 1), (uptr)p->data, aram, 64, done);
        while (__atomic_load_n(&p->busy, __ATOMIC_ACQUIRE)) {}
        __atomic_store_n(&p->busy, 1, __ATOMIC_RELEASE);
        ARQPostRequest(&p->req, 0, ARQ_TYPE_ARAM_TO_MRAM, ARQ_PRIORITY_HIGH, aram, (uptr)p->back, 64, done);
        while (__atomic_load_n(&p->busy, __ATOMIC_ACQUIRE)) {}
        if (memcmp(p->back, p->data, 64) != 0) return p;
    }
    return NULL;
}

static void test_threads(void)
{
    static poster ps[2] = {{.id = 0}, {.id = 1}};
    pthread_t t[2];
    for (int i = 0; i < 2; i++) CHECK(pthread_create(&t[i], NULL, poster_thread, &ps[i]) == 0);
    for (int i = 0; i < 2; i++) {
        void *bad = &ps[i];
        pthread_join(t[i], &bad);
        CHECK(bad == NULL);
    }
}

int main(void)
{
    static u8 arena[1 << 16];
    fzgx_os_init(arena, sizeof arena, 0);
    fzgx_os_set_report(count_report);
    fzgx_os_set_exit(on_panic, on_reset);

    test_alloc();
    test_dma();
    test_arq();
    test_threads();
    if (!g_fail) printf("test_ar: OK\n");
    return g_fail;
}
