/*
 * The game's virtual-memory layer, replaced. Retail (the decomp's src/dol/av/mmu.c) builds a
 * PowerPC page table and maps buffers at virtual addresses through it, in assembly the port cannot
 * run. The game uses one window: _prolog.c maps the decompressed car data table (24 KiB) at
 * 0x23800000, and car.c / sel_static_disp_c.c read it there through the decomp's FZGX_MMU_ADDR
 * (include/mmu_addr.h), which calls fzgx_platform_mmu_address outside MWCC.
 *
 * Here a mapping only records (virtual base, host buffer, size); translating is base + offset.
 * Retail maps whole 4 KiB pages, so a window covers its size rounded up to a page. Page tables
 * and protection do not exist: the VM set-up and the protection change are no-ops.
 */
#include <stdint.h>

#include <dolphin/os.h>

void OSReport(const char *msg, ...);
void *fzgx_platform_mmu_address(uptr va);
void fn_800071B8(void);
void fn_800074C4(u32 va, u8 *data, u32 size, u32 a3, u32 a4, u32 a5);
u32 fn_800075AC(uptr addr, u32 size, u32 protect);

#define MAX_WINDOWS 4

static struct {
    uptr va;
    u8 *host;
    uptr size; /* rounded up to whole pages */
} g_win[MAX_WINDOWS];
static int g_nwin;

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
    if (i == g_nwin) g_nwin++;
    g_win[i].va = va;
    g_win[i].host = data;
    g_win[i].size = ((uptr)size + 0xFFF) & ~(uptr)0xFFF;
    OSReport("mmu: 0x%08x-0x%08x mapped to %p\n", (unsigned)va, (unsigned)(va + g_win[i].size), (void *)data);
}

/* Retail: sets the pages' protection; the result the game reads back (game.c) is what r3 held. */
u32 fn_800075AC(uptr addr, u32 size, u32 protect)
{
    (void)addr;
    (void)size;
    (void)protect;
    return 0;
}

void *fzgx_platform_mmu_address(uptr va)
{
    for (int i = 0; i < g_nwin; i++)
        if (va >= g_win[i].va && va - g_win[i].va < g_win[i].size) return g_win[i].host + (va - g_win[i].va);
    OSPanic(__FILE__, __LINE__, "fzgx_platform_mmu_address: 0x%08lx is in no mapped window", (unsigned long)va);
    return 0;
}
