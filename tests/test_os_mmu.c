/* The port's MMU layer: windows mapped by fn_800074C4 and translated by fzgx_platform_mmu_address,
 * as the decomp's FZGX_MMU_ADDR uses it; other addresses come back unchanged. */
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>

#include "os_port.h"

#include <dolphin/os.h>
#include <mmu.h>
#include <mmu_addr.h>

static int g_fail;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); g_fail = 1; } } while (0)

static jmp_buf g_panic;
static void on_panic(void) { longjmp(g_panic, 1); }
static void on_reset(int reset, unsigned int code) { (void)reset; (void)code; }
static void quiet(const char *text) { (void)text; }

/* outside every window: the address comes back unchanged */
static int unchanged(uptr va)
{
    return fzgx_platform_mmu_address(va) == (void *)va;
}

int main(void)
{
    static u8 cars[0x6000], other[0x6000], small[100];
    static u8 arena[1 << 16];
    fzgx_os_init(arena, sizeof arena, 0);
    fzgx_os_set_report(quiet);
    fzgx_os_set_exit(on_panic, on_reset);

    fn_800071B8();
    CHECK(unchanged(0x23800000)); /* nothing mapped yet */
    fn_800074C4(0x23800000, cars, 0x6000, 0, 0, 3);
    CHECK(fzgx_platform_mmu_address(0x23800000) == cars);
    CHECK(fzgx_platform_mmu_address(0x23801CE0) == cars + 0x1CE0);
    CHECK(fzgx_platform_mmu_address(0x23805FFF) == cars + 0x5FFF);
    CHECK(unchanged(0x23806000));
    CHECK(unchanged(0x237FFFFF));
    CHECK(unchanged((uptr)small)); /* an ordinary host pointer, as a custom machine's name */

    /* the same address again replaces the window; another address adds one, a page at least */
    fn_800074C4(0x23800000, other, 0x6000, 0, 0, 3);
    CHECK(fzgx_platform_mmu_address(0x23800010) == other + 0x10);
    fn_800074C4(0x30000000, small, sizeof small, 0, 0, 3);
    CHECK(fzgx_platform_mmu_address(0x30000063) == small + 0x63);
    CHECK(fzgx_platform_mmu_address(0x30000FFF) == small + 0xFFF);
    CHECK(unchanged(0x30001000));
    CHECK(fzgx_platform_mmu_address(0x23800010) == other + 0x10);

    /* window table full: two more fit, the fifth panics */
    fn_800074C4(0x31000000, small, 1, 0, 0, 0);
    fn_800074C4(0x32000000, small, 1, 0, 0, 0);
    int full = 0;
    if (setjmp(g_panic)) full = 1;
    else fn_800074C4(0x33000000, small, 1, 0, 0, 0);
    CHECK(full);

    CHECK(fn_800075AC(0x80000000u, 8192, 1) == 0);
    if (g_fail) return 1;
    puts("test_os_mmu: OK");
    return 0;
}
