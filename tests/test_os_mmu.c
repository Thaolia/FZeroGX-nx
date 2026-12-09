/* The port's MMU layer: windows mapped by fn_800074C4 and translated by fzgx_platform_mmu_address,
 * as the decomp's FZGX_MMU_ADDR uses it; the OS arena as MEM1 (physical 0, cached 0x80000000,
 * uncached 0xC0000000, shared with the GX address map); handles for other host pointers; other
 * addresses come back unchanged. */
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>

#include "gx_addr.h"
#include "os_port.h"

#include <dolphin/os.h>
#include <mmu.h>
#include <mmu_addr.h>

#define MAX_TEST_HANDLES 64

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

/* gx_addr.c tells the GX FIFO which pointer an address stands for (gx_fifo.c is not part of this test). */
void fzgx_gx_fifo_note_address(const void *p, uint32_t gx_address)
{
    (void)p;
    (void)gx_address;
}

int main(void)
{
    static u8 cars[0x6000], other[0x6000], small[100];
    static u8 arena[1 << 16] __attribute__((aligned(32)));
    fzgx_os_init(arena, sizeof arena, 0);
    CHECK(fzgx_gx_addr_set_arena(arena, sizeof arena) == 0);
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

    /* handles: a host pointer stored in a 32-bit word (the custom machine's name), mapped back */
    static const char name1[] = "CUSTOM", name2[] = "OTHER";
    u32 h1 = FZGX_MMU_HANDLE(name1), h2 = FZGX_MMU_HANDLE(name2);
    CHECK(h1 != h2);
    CHECK(FZGX_MMU_HANDLE(name1) == h1); /* same pointer, same handle */
    CHECK(fzgx_platform_mmu_address(h1) == name1);
    CHECK(fzgx_platform_mmu_address(h2) == name2);
    CHECK(((u8 *)FZGX_MMU_ADDR(h1))[3] == 'T'); /* sel_static_disp_c.c reads byte 3 of the name */
    CHECK(FZGX_MMU_HANDLE(NULL) == 0);
    CHECK(unchanged(0));
    CHECK(unchanged(h2 + 1)); /* not issued yet */
    CHECK(fzgx_platform_mmu_address(0x23800010) == other + 0x10); /* windows unchanged */
    /* a window over the handle range is refused */
    volatile int overlap = 0;
    if (setjmp(g_panic)) overlap = 1;
    else fn_800074C4(0xFFFFF000u, small, 0x2000, 0, 0, 0);
    CHECK(overlap);
    /* table full: name1 and name2 hold two of the 64 handles, the 63rd new pointer panics */
    static u8 many[MAX_TEST_HANDLES];
    volatile int issued = 0, full_h = 0;
    if (setjmp(g_panic)) full_h = 1;
    else
        while (issued < MAX_TEST_HANDLES) {
            (void)FZGX_MMU_HANDLE(&many[issued]);
            issued = issued + 1;
        }
    CHECK(full_h && issued == MAX_TEST_HANDLES - 2);

    /* the arena as MEM1: a pointer's handle is 0x80000000 + its offset, and offsets add */
    u8 *blk = OSAllocFromArenaLo(0x400, 32);
    CHECK(blk >= arena && blk < arena + sizeof arena);
    u32 hb = FZGX_MMU_HANDLE(blk);
    CHECK(hb == 0x80000000u + (u32)(blk - arena));
    CHECK(FZGX_MMU_HANDLE(blk + 0x123) == hb + 0x123);
    CHECK(fzgx_platform_mmu_address(hb) == blk);
    CHECK(fzgx_platform_mmu_address(hb + 0x123) == blk + 0x123); /* a loader's base + offset */
    CHECK(fzgx_platform_mmu_address(hb - 0x80000000u + 0x20) == blk + 0x20); /* physical, as GX registers hold it */
    CHECK(fzgx_platform_mmu_address(hb + 0x40000000u) == blk);   /* uncached */
    CHECK(fzgx_platform_mmu_address(0x80000000u) == arena);
    CHECK(fzgx_platform_mmu_address(0x80000000u + sizeof arena - 1) == arena + sizeof arena - 1);
    CHECK(unchanged(0x80000000u + sizeof arena)); /* past the arena */
    CHECK(unchanged(0xC0000000u + sizeof arena));
    CHECK(unchanged(0)); /* a null word stays null, though physical 0 is the arena's first byte */
    u32 off;
    CHECK(!fzgx_gx_addr_arena_offset(arena + sizeof arena, &off)); /* one past the arena: a table handle */
    /* GX texture address of arena memory: its offset, read back by the game through the cached view */
    CHECK(fzgx_gx_addr(blk, 0x400) == (u32)(blk - arena));
    CHECK(fzgx_platform_mmu_address(fzgx_gx_addr(blk, 0x400) + 0x80000000u) == blk);
    /* static data outside the arena still goes through the table, windows first */
    CHECK(fzgx_platform_mmu_address(h1) == name1);
    CHECK(fzgx_platform_mmu_address(0x23800010) == other + 0x10);
    if (g_fail) return 1;
    puts("test_os_mmu: OK");
    return 0;
}
