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
 * of its conditions failed through OSReport.
 */
#include <stdint.h>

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

static void report(const char *when, const char *op, int heap, uintptr_t a, uintptr_t b, uintptr_t result)
{
    if (++g_failures > REPORTED_FAILURES) return;
    fzgx_log("heapcheck: heap %d corrupt %s %s(%#lx, %#lx) = %#lx, check %u%s; called from:", heap, when, op,
             (unsigned long)a, (unsigned long)b, (unsigned long)result, g_checks,
             g_failures == REPORTED_FAILURES ? " (later failures not reported)" : "");
    fzgx_log_frame_chain();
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
    check("alloc", heap, size, 0, (uintptr_t)p);
    return p;
}

void __wrap_fn_80008E5C(int heap, void *ptr)
{
    before("free", heap, (uintptr_t)ptr, 0);
    __real_fn_80008E5C(heap, ptr);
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
    check("alloc", heap, size, (uintptr_t)line, (uintptr_t)p);
    return p;
}

void __wrap_fn_80009AA8(int heap, void *ptr, const char *file, int line)
{
    before("free", heap, (uintptr_t)ptr, (uintptr_t)line);
    __real_fn_80009AA8(heap, ptr, file, line);
    check("free", heap, (uintptr_t)ptr, (uintptr_t)line, 0);
}

/* The resizes work on the current heap. */
long __wrap_fn_80009CAC(void *ptr, u32 size)
{
    before("resize", lbl_801A6410, (uintptr_t)ptr, size);
    long r = __real_fn_80009CAC(ptr, size);
    check("resize", lbl_801A6410, (uintptr_t)ptr, size, (uintptr_t)r);
    return r;
}

long __wrap_fn_80009CD4(void *ptr, u32 size, const char *file, int line)
{
    before("resize", lbl_801A6410, (uintptr_t)ptr, size);
    long r = __real_fn_80009CD4(ptr, size, file, line);
    check("resize", lbl_801A6410, (uintptr_t)ptr, size, (uintptr_t)r);
    return r;
}
