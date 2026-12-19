/* Host tests for src/compat: MWCC intrinsics against a bit-by-bit model of the PowerPC
 * instructions, and the platform hooks the decomp expects. */
#include "mwcc_intrinsics.h"
#include "fzgx_platform.h"

/* The decomp re-declares intrinsics locally; these must stay compatible with the definitions. */
extern double __fabs(double);
extern float __fabsf(float);
extern int __abs(int);
extern float __fmadds(float, float, float);
extern double __frsqrte(double);
extern int __cntlzw(unsigned int value);
extern int __rlwnm(int, int, int, int);

#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define EQX(a, b) do { unsigned long long _a = (unsigned long long)(a), _b = (unsigned long long)(b); if (_a != _b) { fprintf(stderr, "%s:%d: %s == 0x%llx, expected 0x%llx\n", __FILE__, __LINE__, #a, _a, _b); failures++; } } while (0)

/* Reference: PowerPC bit i (0 = most significant) set in the mask from mb to me, wrapping. */
static uint32_t model_mask(int mb, int me)
{
    uint32_t m = 0;
    for (int i = mb;; i = (i + 1) & 31) {
        m |= 0x80000000u >> i;
        if (i == me) break;
    }
    return m;
}

static uint32_t model_rotl(uint32_t x, int n)
{
    for (int i = 0; i < (n & 31); i++) x = (x << 1) | (x >> 31);
    return x;
}

static uint32_t rng_state = 0x12345678u;
static uint32_t rng(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

static void test_rotate_mask(void)
{
    for (int mb = 0; mb < 32; mb++)
        for (int me = 0; me < 32; me++)
            EQX(fzgx_ppc_mask(mb, me), model_mask(mb, me));
    for (int i = 0; i < 20000; i++) {
        uint32_t x = rng(), t = rng();
        int sh = (int)(rng() & 31), mb = (int)(rng() & 31), me = (int)(rng() & 31);
        uint32_t m = model_mask(mb, me), r = model_rotl(x, sh);
        EQX((uint32_t)__rlwinm((int)x, sh, mb, me), r & m);
        EQX((uint32_t)__rlwnm((int)x, sh | (int)(rng() & ~31u), mb, me), r & m); /* only 5 bits count */
        EQX((uint32_t)__rlwimi((int)t, (int)x, sh, mb, me), (r & m) | (t & ~m));
    }
    /* Uses seen in the game: extract bit 0 after rotation, a wrapping mask. */
    EQX(__rlwinm(0x100, 24, 31, 31), 1);
    EQX(__rlwinm(0x80, 24, 31, 31), 0);
    EQX((uint32_t)__rlwinm(-1, 0, 3, 1), 0xDFFFFFFFu);
    EQX(__rlwnm(0x80000000, 1, 31, 31), 1);
}

static void test_arith(void)
{
    EQX(__cntlzw(0), 32);
    EQX(__cntlzw(1), 31);
    EQX(__cntlzw(0x80000000u), 0);
    EQX(__cntlzw(0x00F00000u), 8);
    CHECK(__fabs(-2.5) == 2.5);
    CHECK(__fabsf(-0.0f) == 0.0f && !signbit(__fabsf(-0.0f)));
    EQX(__abs(-7), 7);
    EQX(__abs(7), 7);
    /* Fused: a*b+c with one rounding differs from the two-step result here. */
    float a = 1.0f + 0x1p-12f, c = -(1.0f + 0x1p-11f);
    CHECK(__fmadds(a, a, c) == 0x1p-24f);
    /* Gekko's estimate (the decomp's fzgx_frsqrte): a table of 32 entries, not the exact 1/sqrt. */
    for (double x = 1e-6; x < 1e9; x *= 1.37) CHECK(fabs(__frsqrte(x) * sqrt(x) - 1.0) < 0.04);
    CHECK(__frsqrte(4.0) != 0.5 && fabs(__frsqrte(4.0) - 0.5) < 0.02);
    CHECK(isinf(__frsqrte(0.0)) && __frsqrte(0.0) > 0);
    CHECK(isinf(__frsqrte(-0.0)) && __frsqrte(-0.0) < 0);
    CHECK(isnan(__frsqrte(-1.0)));
    CHECK(__frsqrte(INFINITY) == 0.0);
    CHECK(isnan(__frsqrte(-INFINITY)));
}

static void test_memory(void)
{
    _Alignas(64) unsigned char buf[128];
    memset(buf, 0xAB, sizeof buf);
    __dcbz(buf, 0x25);                 /* block 0x20..0x3F */
    for (int i = 0; i < 128; i++) EQX(buf[i], (i >= 0x20 && i < 0x40) ? 0 : 0xAB);
    __dcbz(buf + 0x40, 0x20);          /* block 0x60..0x7F */
    EQX(buf[0x5F], 0xAB);
    EQX(buf[0x60], 0);
    EQX(buf[0x7F], 0);

    unsigned char le[8] = { 0x78, 0x56, 0x34, 0x12, 0xCD, 0xAB, 0, 0 };
    EQX(__lwbrx(le, 0), 0x12345678u);
    EQX(__lhbrx(le, 4), 0xABCDu);
    unsigned char out[8] = { 0 };
    __stwbrx(0xA1B2C3D4u, out, 4);
    EQX(out[4], 0xD4);
    EQX(out[7], 0xA1);
    EQX(__lwbrx(out, 4), 0xA1B2C3D4u);
    __dcbt(buf, 0);
    __sync();
}

static void *gqr_thread(void *arg)
{
    (void)arg;
    unsigned int seen = fzgx_platform_get_gqr(2);
    fzgx_platform_set_gqr(2, 0x1234);
    return (void *)(uintptr_t)seen;
}

static void test_platform(void)
{
    EQX(fzgx_platform_get_gqr(2), 0);
    fzgx_platform_set_gqr(2, 0x00040004);
    fzgx_platform_set_gqr(9, 1);       /* ignored */
    EQX(fzgx_platform_get_gqr(2), 0x00040004);
    EQX(fzgx_platform_get_gqr(9), 0);
    pthread_t t;
    void *seen;
    pthread_create(&t, NULL, gqr_thread, NULL);
    pthread_join(t, &seen);
    EQX((uintptr_t)seen, 0);           /* a new thread starts with its own GQRs */
    EQX(fzgx_platform_get_gqr(2), 0x00040004);

    long long t0 = fzgx_platform_get_time_base();
    struct timespec d = { 0, 50 * 1000 * 1000 };
    nanosleep(&d, NULL);
    long long t1 = fzgx_platform_get_time_base();
    double secs = (double)(t1 - t0) / FZGX_TIME_BASE_HZ;
    CHECK(t1 > t0);
    CHECK(secs > 0.045 && secs < 0.5);

    /* Virtual time: from 0, one step a read, the advances added; the host's clock stays readable. */
    long long real0 = fzgx_platform_real_time_base();
    fzgx_platform_virtual_time(1);
    CHECK(fzgx_platform_get_time_base() == FZGX_VIRTUAL_READ_STEP);
    CHECK(fzgx_platform_get_time_base() == 2 * FZGX_VIRTUAL_READ_STEP);
    nanosleep(&d, NULL);
    CHECK(fzgx_platform_get_time_base() == 3 * FZGX_VIRTUAL_READ_STEP);
    fzgx_platform_virtual_advance(FZGX_TIME_BASE_HZ / 60);
    CHECK(fzgx_platform_get_time_base() == FZGX_TIME_BASE_HZ / 60 + 4 * FZGX_VIRTUAL_READ_STEP);
    CHECK(fzgx_platform_real_time_base() - real0 > FZGX_TIME_BASE_HZ / 25);
    fzgx_platform_virtual_time(0);
    CHECK(fzgx_platform_get_time_base() >= real0);
}

int main(void)
{
    test_rotate_mask();
    test_arith();
    test_memory();
    test_platform();
    if (failures) {
        fprintf(stderr, "test_compat: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_compat: OK\n");
    return 0;
}
