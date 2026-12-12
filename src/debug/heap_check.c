/*
 * Heap checking for the debug NRO (make heapcheck-nro): every heap operation another object calls
 * goes through a wrapper (-Wl,--wrap) that runs the game's own OSCheckHeap (fn_800090A4) on the
 * heap it touches, before and after the real function. A heap corrupted by other code is reported
 * at the next operation, before that operation uses it; one an operation corrupts, right after it.
 * Each report gives the operation, its arguments and the frame chain, instead of a crash further
 * on. An operation that faults on its own heap (M-051's resize) faults before its after-check: the
 * absence of a before-check report then says the heap was sound when it started.
 *
 * Only calls between objects are redirected: heap.c's calls to itself are not checked, its callers
 * are. OSCheckHeap only reads the heap (it switches to the heap's context and back), and logs which
 * of its conditions failed through OSReport. On the first failure the heap's cell lists are walked:
 * the cell whose links disagree is logged with the block it holds and the recorded block just below
 * its header, with who allocated each (an overrun of that lower block is the usual cause).
 *
 * Game code turns 32-bit handles back into pointers through fzgx_platform_mmu_address; a value that
 * is no handle comes back unchanged. The wrapper logs the first translations that land on unmapped
 * memory, with the value and the caller, so a fault on such a pointer names the word it came from.
 */
#include <stddef.h>
#include <stdint.h>

#include <switch.h>

#include "../launcher/log.h"
#include "../launcher/nx_abort.h"

typedef uint32_t u32;

/* heap.c's entry points, as dol/os/heap.c defines them. */
long fn_800090A4(int heap); /* OSCheckHeap: free bytes, or -1 */
extern int lbl_801A6410;    /* the current heap */

void *__real_fn_80008E34(int heap, u32 size);
void __real_fn_80008E5C(int heap, void *ptr);
int __real_fn_80008F60(void *start, void *end);
int __real_fn_80008F88(void *start, void *end);
int __real_fn_80008FB0(void *start, void *end);
void *__real_fn_80009830(int heap, u32 size, const char *file, int line);
void __real_fn_80009AA8(int heap, void *ptr, const char *file, int line);
long __real_fn_80009CAC(void *ptr, u32 size);
long __real_fn_80009CD4(void *ptr, u32 size, const char *file, int line);

#define REPORTED_FAILURES 8

static unsigned g_checks, g_failures;

/* The heap's state and cell layout as heap.c has them on AArch64 (Cell 0x20 bytes since the decomp's 0d2b25352: two
 * pointers, the size and padding, a 32-byte header as on the GameCube; it was 0x30, 64 once aligned, before; HeapDesc 0x18
 * bytes), to name the broken cell on the first failure. */
typedef struct HCell {
    struct HCell *prev, *next;
    long size;
} HCell;
typedef struct {
    long size;
    HCell *free, *allocated;
} HDesc;
#define CELL_HEADER 0x20
extern HDesc *lbl_801A6744; /* HeapArray */
extern int lbl_801A6740;    /* NumHeaps */
extern int lbl_801A6730;    /* the switched-to heap context, -1 for none */
extern char *lbl_801A673C;  /* ArenaStart */
extern char *lbl_801A6738;  /* ArenaEnd */
extern char _start[];

/* The live blocks the wrappers handed out: who asked, for how much, and the source file and line
 * the game's allocator was given (NULL and 0 for the calls that take none). */
#define RECORDS 1024
static struct {
    uintptr_t ptr, size;
    unsigned long caller;
    const char *file;
    int line;
} g_rec[RECORDS];

static unsigned long elf_offset(void *ret)
{
    return (unsigned long)((uintptr_t)ret - (uintptr_t)_start);
}

static void record(void *ptr, uintptr_t size, void *ret, const char *file, int line)
{
    if (!ptr) return;
    for (int i = 0; i < RECORDS; i++) {
        if (!g_rec[i].ptr || g_rec[i].ptr == (uintptr_t)ptr) {
            g_rec[i].ptr = (uintptr_t)ptr;
            g_rec[i].size = size;
            g_rec[i].caller = elf_offset(ret);
            g_rec[i].file = file;
            g_rec[i].line = line;
            return;
        }
    }
}

static void forget(void *ptr)
{
    for (int i = 0; i < RECORDS; i++)
        if (ptr && g_rec[i].ptr == (uintptr_t)ptr) g_rec[i].ptr = 0;
}

static int in_arena(const void *p)
{
    return (const char *)p >= lbl_801A673C && (const char *)p < lbl_801A6738 && ((uintptr_t)p & 31) == 0;
}

/* The cell's own block and the nearest recorded block below the header (an overrun suspect). */
static void describe(const char *what, const HCell *c)
{
    uintptr_t at = (uintptr_t)c;
    int own = -1, below = -1;
    for (int i = 0; i < RECORDS; i++) {
        if (!g_rec[i].ptr) continue;
        if (g_rec[i].ptr == at + CELL_HEADER) own = i;
        if (g_rec[i].ptr < at && (below < 0 || g_rec[i].ptr > g_rec[below].ptr)) below = i;
    }
    if (own >= 0)
        fzgx_log("heapcheck:   %s %p: block of alloc(%#lx) from elf+0x%lx%s%s:%d", what, (void *)c,
                 (unsigned long)g_rec[own].size, g_rec[own].caller, g_rec[own].file ? ", " : "",
                 g_rec[own].file ? g_rec[own].file : "", g_rec[own].line);
    else
        fzgx_log("heapcheck:   %s %p: block not handed out through a checked call", what, (void *)c);
    if (below >= 0)
        fzgx_log("heapcheck:   below it: block %#lx of alloc(%#lx) from elf+0x%lx%s%s:%d, ending %ld bytes before "
                 "this header",
                 (unsigned long)g_rec[below].ptr, (unsigned long)g_rec[below].size, g_rec[below].caller,
                 g_rec[below].file ? ", " : "", g_rec[below].file ? g_rec[below].file : "", g_rec[below].line,
                 (long)(at - (g_rec[below].ptr + g_rec[below].size)));
}

static void walk(const char *name, const HCell *c)
{
    for (int n = 0; c && n < 4096; n++) {
        if (!in_arena(c)) {
            fzgx_log("heapcheck: %s list: cell %p lies outside the arena", name, (const void *)c);
            return;
        }
        /* OSCheckHeap's "0 < ftotal && ftotal <= hd->size" fails on a cell whose size was overwritten
           while its links stay intact: name that cell too. */
        if (c->size < CELL_HEADER || (c->size & 31) || (const char *)c + c->size > lbl_801A6738) {
            fzgx_log("heapcheck: %s list: cell %p has size %#lx (prev %p, next %p)", name, (const void *)c,
                     (unsigned long)c->size, (const void *)c->prev, (const void *)c->next);
            describe("cell", c);
            return;
        }
        const HCell *next = c->next;
        if (next && (!in_arena(next) || next->prev != c)) {
            fzgx_log("heapcheck: %s list: cell %p (size %#lx) -> next %p, whose prev is %p", name, (const void *)c,
                     (unsigned long)c->size, (const void *)next, in_arena(next) ? (const void *)next->prev : NULL);
            describe("cell", c);
            if (in_arena(next)) describe("next", next);
            return;
        }
        c = next;
    }
}

static void dump(int heap)
{
    if (lbl_801A6730 != -1 || !lbl_801A6744 || heap < 0 || heap >= lbl_801A6740) {
        fzgx_log("heapcheck: cells not walked (heap context %d switched in, or heap %d out of range)",
                 lbl_801A6730, heap);
        return;
    }
    walk("allocated", lbl_801A6744[heap].allocated);
    walk("free", lbl_801A6744[heap].free);
}

static void report(const char *when, const char *op, int heap, uintptr_t a, uintptr_t b, uintptr_t result)
{
    if (++g_failures > REPORTED_FAILURES) return;
    fzgx_log("heapcheck: heap %d corrupt %s %s(%#lx, %#lx) = %#lx, check %u%s; called from:", heap, when, op,
             (unsigned long)a, (unsigned long)b, (unsigned long)result, g_checks,
             g_failures == REPORTED_FAILURES ? " (later failures not reported)" : "");
    fzgx_log_frame_chain();
    if (g_failures == 1) dump(heap);
}

static int heap_ok(int heap)
{
    if (g_checks++ == 0) fzgx_log("heapcheck: on (OSCheckHeap before and after every heap operation)");
    return heap < 0 || fn_800090A4(heap) >= 0;
}

static void before(const char *op, int heap, uintptr_t a, uintptr_t b)
{
    if (!heap_ok(heap)) report("before", op, heap, a, b, 0);
}

static void check(const char *op, int heap, uintptr_t a, uintptr_t b, uintptr_t result)
{
    if (!heap_ok(heap)) report("after", op, heap, a, b, result);
}

void *__wrap_fn_80008E34(int heap, u32 size)
{
    before("alloc", heap, size, 0);
    void *p = __real_fn_80008E34(heap, size);
    record(p, size, __builtin_return_address(0), NULL, 0);
    check("alloc", heap, size, 0, (uintptr_t)p);
    return p;
}

void __wrap_fn_80008E5C(int heap, void *ptr)
{
    before("free", heap, (uintptr_t)ptr, 0);
    __real_fn_80008E5C(heap, ptr);
    forget(ptr);
    check("free", heap, (uintptr_t)ptr, 0, 0);
}

int __wrap_fn_80008F60(void *start, void *end)
{
    int heap = __real_fn_80008F60(start, end);
    check("create", heap, (uintptr_t)start, (uintptr_t)end, (uintptr_t)heap);
    return heap;
}

int __wrap_fn_80008F88(void *start, void *end)
{
    int heap = __real_fn_80008F88(start, end);
    check("create", heap, (uintptr_t)start, (uintptr_t)end, (uintptr_t)heap);
    return heap;
}

int __wrap_fn_80008FB0(void *start, void *end)
{
    int heap = __real_fn_80008FB0(start, end);
    check("create", heap, (uintptr_t)start, (uintptr_t)end, (uintptr_t)heap);
    return heap;
}

void *__wrap_fn_80009830(int heap, u32 size, const char *file, int line)
{
    before("alloc", heap, size, (uintptr_t)line);
    void *p = __real_fn_80009830(heap, size, file, line);
    /* The game's wrapper (fn_1_4630) clears the block even when the heap had no room: say so. */
    if (!p)
        fzgx_log("heapcheck: alloc(%#lx) on heap %d failed (%s:%d), called from elf+0x%lx", (unsigned long)size,
                 heap, file ? file : "?", line, elf_offset(__builtin_return_address(0)));
    record(p, size, __builtin_return_address(0), file, line);
    check("alloc", heap, size, (uintptr_t)line, (uintptr_t)p);
    return p;
}

void __wrap_fn_80009AA8(int heap, void *ptr, const char *file, int line)
{
    before("free", heap, (uintptr_t)ptr, (uintptr_t)line);
    __real_fn_80009AA8(heap, ptr, file, line);
    forget(ptr);
    check("free", heap, (uintptr_t)ptr, (uintptr_t)line, 0);
}

/* The resizes work on the current heap. */
long __wrap_fn_80009CAC(void *ptr, u32 size)
{
    before("resize", lbl_801A6410, (uintptr_t)ptr, size);
    long r = __real_fn_80009CAC(ptr, size);
    if (r) record(ptr, size, __builtin_return_address(0), NULL, 0);
    check("resize", lbl_801A6410, (uintptr_t)ptr, size, (uintptr_t)r);
    return r;
}

long __wrap_fn_80009CD4(void *ptr, u32 size, const char *file, int line)
{
    before("resize", lbl_801A6410, (uintptr_t)ptr, size);
    long r = __real_fn_80009CD4(ptr, size, file, line);
    if (r) record(ptr, size, __builtin_return_address(0), file, line);
    check("resize", lbl_801A6410, (uintptr_t)ptr, size, (uintptr_t)r);
    return r;
}

void *__real_fzgx_platform_mmu_address(uintptr_t va);

#define REPORTED_BAD_ADDRESSES 16

void *__wrap_fzgx_platform_mmu_address(uintptr_t va)
{
    static unsigned reported;
    void *p = __real_fzgx_platform_mmu_address(va);
    if (p && reported < REPORTED_BAD_ADDRESSES) {
        MemoryInfo mi;
        u32 pi;
        if (R_SUCCEEDED(svcQueryMemory(&mi, &pi, (u64)(uintptr_t)p)) && mi.type == MemType_Unmapped) {
            reported++;
            fzgx_log("heapcheck: FZGX_MMU_ADDR(%#lx) = %p is unmapped, called from elf+0x%lx", (unsigned long)va, p,
                     elf_offset(__builtin_return_address(0)));
        }
    }
    return p;
}
