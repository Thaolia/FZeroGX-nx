/* Host tests for src/platform/os/os_sdk.c (interrupts against the audio "interrupt", locked
 * cache, handlers) and src/compat/mwcc_runtime.c (CodeWarrior runtime helpers). */
#include "os_port.h"

#include <dolphin/os.h>
#include <dolphin/os/OSCache.h>
#include <dolphin/os/OSInterrupt.h>

#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

u32 LCStoreBlocks(void *dest, void *src, u32 nBlocks);
u32 PPCMfwpar(void);
__OSInterruptHandler __OSSetInterruptHandler(__OSInterrupt interrupt, __OSInterruptHandler handler);
uint32_t __cvt_fp2unsigned(double x);
int64_t __div2i(int64_t a, int64_t b);
uint64_t __shl2i(uint32_t hi, uint32_t lo, int32_t n);
double fn_80079D74(int64_t x);
int fn_8008077C(char *s, const char *format, va_list arg);
double fn_80083E84(const unsigned char *text);

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define EQ(a, b) do { long long _a = (long long)(a), _b = (long long)(b); if (_a != _b) { fprintf(stderr, "%s:%d: %s == %lld, expected %lld\n", __FILE__, __LINE__, #a, _a, _b); failures++; } } while (0)

static void pause_ms(int ms)
{
    struct timespec d = {0, ms * 1000L * 1000L};
    nanosleep(&d, NULL);
}

static int g_entered, g_nested_disable = -1;

/* The audio thread: one "interrupt", in which game code disables interrupts again. */
static void *audio(void *arg)
{
    (void)arg;
    fzgx_os_irq_enter();
    __atomic_store_n(&g_entered, 1, __ATOMIC_SEQ_CST);
    g_nested_disable = OSDisableInterrupts();  /* already disabled inside a handler */
    OSRestoreInterrupts(g_nested_disable);
    fzgx_os_irq_leave();
    return NULL;
}

static void test_interrupts(void)
{
    EQ(OSDisableInterrupts(), 1);
    EQ(OSDisableInterrupts(), 0);  /* nested: already off */
    OSRestoreInterrupts(0);        /* the inner restore keeps them off */

    pthread_t t;
    pthread_create(&t, NULL, audio, NULL);
    pause_ms(30);
    EQ(__atomic_load_n(&g_entered, __ATOMIC_SEQ_CST), 0); /* kept out while disabled */
    OSRestoreInterrupts(1);
    pthread_join(t, NULL);
    EQ(g_entered, 1);
    EQ(g_nested_disable, 0);

    EQ(OSEnableInterrupts(), 1);   /* were on already */
    EQ(OSDisableInterrupts(), 1);
    EQ(OSEnableInterrupts(), 0);
}

static void handler_a(__OSInterrupt i, OSContext *c) { (void)i; (void)c; }

static void test_handlers_and_cache(void)
{
    CHECK(__OSSetInterruptHandler(0x12, handler_a) == NULL);
    CHECK(__OSSetInterruptHandler(0x12, NULL) == handler_a);
    CHECK(__OSSetInterruptHandler(40, handler_a) == NULL);   /* out of range: ignored */

    static uint8_t src[128 * 32], lc[128 * 32];
    for (size_t i = 0; i < sizeof src; i++) src[i] = (uint8_t)(i * 7);
    memset(lc, 0, sizeof lc);
    LCLoadBlocks(lc, src, 2);                /* 64 bytes */
    CHECK(!memcmp(lc, src, 64) && lc[64] == 0);
    LCLoadBlocks(lc, src, 0);                /* 0 is 128 blocks */
    CHECK(!memcmp(lc, src, sizeof src));
    memset(src, 0, sizeof src);
    EQ(LCStoreBlocks(src, lc, 1), 0);
    CHECK(!memcmp(src, lc, 32) && src[32] == 0);
}

static int fmt(char *out, const char *f, ...)
{
    va_list ap;
    va_start(ap, f);
    int n = fn_8008077C(out, f, ap);
    va_end(ap);
    return n;
}

/* The PAL GX code spins `while (PPCMfwpar() & 1)` before it writes the FIFO: the pipe must read as empty, or the game hangs there. */
static void test_write_gather(void)
{
    EQ(PPCMfwpar() & 1u, 0);
}

static void test_runtime(void)
{
    EQ(__cvt_fp2unsigned(-1.0), 0);
    EQ(__cvt_fp2unsigned(3.9), 3);
    EQ(__cvt_fp2unsigned(3e9), 3000000000u);
    EQ(__cvt_fp2unsigned(4294967295.5), 0xFFFFFFFFu);
    EQ(__cvt_fp2unsigned(5e9), 0xFFFFFFFFu);
    EQ(__div2i(-7, 2), -3);
    EQ(__div2i(INT64_C(1) << 40, 1000), (INT64_C(1) << 40) / 1000);
    EQ(__div2i(5, 0), 0);
    EQ(__shl2i(0, 1, 40), UINT64_C(1) << 40);
    EQ(__shl2i(1, 0, 1), UINT64_C(1) << 33);
    EQ(__shl2i(0, 1, 64), 0);
    CHECK(fn_80079D74(-5) == -5.0);
    char buf[32];
    EQ(fmt(buf, "%d-%s", 42, "x"), 4);
    CHECK(!strcmp(buf, "42-x"));
    char big[96];
    EQ(fmt(big, "%s.skl", (const char *)NULL), 4);       /* MSL prints a NULL %s as nothing */
    CHECK(!strcmp(big, ".skl"));
    EQ(fmt(big, "%s%s", "a", (const char *)NULL), 1);
    CHECK(!strcmp(big, "a"));
    EQ(fmt(big, "%-4s|%4s|%.2s", "ab", (const char *)NULL, "xyz"), 12);
    CHECK(!strcmp(big, "ab  |    |xy"));
    EQ(fmt(big, "%*d|%.*f|%05d|%x|%lld|%c|%%", 4, 7, 2, 3.14159, 42, 255u, 5000000000ll, 'z'), 33);
    CHECK(!strcmp(big, "   7|3.14|00042|ff|5000000000|z|%"));
    EQ(fmt(big, "%s", "plain"), 5);
    CHECK(fn_80083E84((const unsigned char *)"2.5") == 2.5);
}

int main(void)
{
    test_interrupts();
    test_handlers_and_cache();
    test_write_gather();
    test_runtime();
    if (failures) {
        fprintf(stderr, "test_os_sdk: %d failure(s)\n", failures);
        return 1;
    }
    puts("test_os_sdk: OK");
    return 0;
}
