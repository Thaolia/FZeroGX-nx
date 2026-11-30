/*
 * The game's virtual-memory layer, replaced. Retail (the decomp's src/dol/av/mmu.c) builds a
 * PowerPC page table and maps buffers at virtual addresses through it, in assembly the port cannot
 * run. The game uses one window: _prolog.c maps the decompressed car data table (24 KiB) at
 * 0x23800000, and car.c / sel_static_disp_c.c read it there through the decomp's FZGX_MMU_ADDR
 * (include/mmu_addr.h), which calls fzgx_platform_mmu_address outside MWCC.
 *
 * Here a mapping only records (virtual base, host buffer, size); translating is base + offset.
 * Retail maps whole 4 KiB pages, so a window covers its size rounded up to a page. Any other
 * address comes back unchanged. Page tables and protection do not exist: the VM set-up and the
 * protection change are no-ops. The prototypes are the decomp's (mmu.h, mmu_addr.h).
 *
 * Handles: a car descriptor's word 0 is a 32-bit name address, a window address for a built-in
 * machine and a host pointer for the custom one, which does not fit in 32 bits on the console. The
 * game stores it as FZGX_MMU_HANDLE(p), which calls fzgx_platform_mmu_handle outside MWCC: the
 * pointer is recorded in a table and the handle is HANDLE_BASE + its index, a range no window may
 * use; fzgx_platform_mmu_address maps it back to the pointer. The same pointer always gets the
 * same handle, and NULL is 0.
 *
 * MEM1: the game's memory is laid out as the console's (gx_addr.h): the OS arena is physical 0,
 * seen by the CPU at 0x80000000 (cached) and 0xC0000000 (uncached). Loaders relocate 32-bit
 * words in place (word = base + offset) and the game reads GX addresses back (texture images), so
 * a pointer into the arena takes the handle 0x80000000 + its offset, arithmetic on it stays
 * valid, and any of the three views of a GX address translates back to host memory. The handle
 * table is only for pointers outside the arena (static data). Windows are looked up first.
 */
#include <stdint.h>

#include <dolphin/os.h>
#include <mmu.h>
#include <mmu_addr.h>

#include "gx_addr.h"

void OSReport(const char *msg, ...);

#define MAX_WINDOWS 4
#define MAX_HANDLES 64
#define HANDLE_BASE 0xFFFF0000u

static struct {
    uptr va;
    u8 *host;
    uptr size; /* rounded up to whole pages */
} g_win[MAX_WINDOWS];
static int g_nwin;
static const void *g_handle[MAX_HANDLES];
static int g_nhandle;

/* Retail: reserves the page table from the top of the arena and turns translation on. */
void fn_800071B8(void)
{
}

/* Maps size bytes at data to the virtual address va (retail: one page table entry per page; the
 * last three arguments are page attributes). Mapping the same va again replaces the window. */
void fn_800074C4(u32 va, u8 *data, u32 size, u32 a3, u32 a4, u32 a5)
{
    (void)a3;
    (void)a4;
    (void)a5;
    int i = 0;
    while (i < g_nwin && g_win[i].va != va) i++;
    if (i == MAX_WINDOWS) OSPanic(__FILE__, __LINE__, "fn_800074C4: more than %d windows", MAX_WINDOWS);
    if ((uptr)va + size > HANDLE_BASE) OSPanic(__FILE__, __LINE__, "fn_800074C4: 0x%08x overlaps the handles", (unsigned)va);
    if (i == g_nwin) g_nwin++;
    g_win[i].va = va;
    g_win[i].host = data;
    g_win[i].size = ((uptr)size + 0xFFF) & ~(uptr)0xFFF;
    OSReport("mmu: 0x%08x-0x%08x mapped to %p\n", (unsigned)va, (unsigned)(va + g_win[i].size), (void *)data);
}

/* Retail: sets the pages' caching; the result the game reads back (game.c) is what r3 held. */
u32 fn_800075AC(uptr addr, u32 size, u32 cached)
{
    (void)addr;
    (void)size;
    (void)cached;
    return 0;
}

void *fzgx_platform_mmu_address(uptr va)
{
    for (int i = 0; i < g_nwin; i++)
        if (va >= g_win[i].va && va - g_win[i].va < g_win[i].size) return g_win[i].host + (va - g_win[i].va);
    if (va >= HANDLE_BASE && va - HANDLE_BASE < (uptr)g_nhandle) return (void *)g_handle[va - HANDLE_BASE];
    void *gx = fzgx_gx_addr_cpu(va);
    return gx ? gx : (void *)va;
}

u32 fzgx_platform_mmu_handle(const void *p)
{
    if (p == NULL) return 0;
    u32 offset;
    if (fzgx_gx_addr_arena_offset(p, &offset)) return 0x80000000u + offset;
    int i = 0;
    while (i < g_nhandle && g_handle[i] != p) i++;
    if (i == MAX_HANDLES) OSPanic(__FILE__, __LINE__, "fzgx_platform_mmu_handle: more than %d handles", MAX_HANDLES);
    if (i == g_nhandle) g_handle[g_nhandle++] = p;
    return HANDLE_BASE + (u32)i;
}
