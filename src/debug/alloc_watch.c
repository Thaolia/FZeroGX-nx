/*
 * Detector for the owners of arena windows that differ between the console and Ryujinx: arena+0x135b7c0 (net sum slice
 * 309, records whose 32-bit field holds the low half of a heap address, at tick 961; M-170) and arena+0x47a680 (slice 71,
 * address-like words after model names, at tick 2027). The port's arena allocator does not hand that memory out
 * (OSAllocFromArenaLo), the game's own heaps do.
 *
 * Every call of the game's allocators fn_80009830 (heap, size, file, line) and fn_80008E34 (heap, size) from another
 * object goes through these wrappers (-Wl,--wrap in game-nro). In the deterministic mode, a block that overlaps one of the
 * watched windows is logged with the tick, the heap, its size and arena offset, the file and line the caller passes, and
 * the caller's ELF offset, then the frame chain (fn_80009830's only callers are the main_rel wrappers fn_1_45D0 and
 * fn_1_4630, so the chain names the code that asked; WATCH_LINES blocks at most). The real function always runs. Cause
 * not known.
 */
#include <stddef.h>
#include <stdint.h>

#include "../launcher/game_state.h"
#include "../launcher/log.h"
#include "../launcher/nx_abort.h"

#define WATCH_LINES 64

static const struct {
    uintptr_t lo, hi;
} g_windows[] = {
    {0x135b7c0u, 0x135b7c0u + 4u * 0x208u},
    {0x47a680u, 0x47a740u},
};

void *__real_fn_80009830(int heap, unsigned int size, const char *file, int line);
void *__real_fn_80008E34(int heap, unsigned int size);
extern char _start[];

static unsigned g_lines;

static void watch(const char *fn, int heap, unsigned int size, const void *p, const char *file, int line, void *ret)
{
    const unsigned char *arena = fzgx_game_arena_base();
    if (!p || !arena || !fzgx_game_net_sum_on() || g_lines >= WATCH_LINES) return;
    const uintptr_t at = (uintptr_t)p - (uintptr_t)arena;
    if ((uintptr_t)p < (uintptr_t)arena) return;
    int hit = 0;
    for (size_t k = 0; k < sizeof g_windows / sizeof g_windows[0]; k++) hit |= at < g_windows[k].hi && at + size > g_windows[k].lo;
    if (!hit) return;
    g_lines++;
    fzgx_log("alloc watch: tick %u %s heap %d size 0x%x at a+%lx (%s:%d), caller elf+0x%lx", (unsigned)fzgx_game_ticks(), fn, heap, size,
             (unsigned long)at, file ? file : "?", line, (unsigned long)((uintptr_t)ret - (uintptr_t)_start));
    fzgx_log_frame_chain();
}

void *__wrap_fn_80009830(int heap, unsigned int size, const char *file, int line)
{
    void *p = __real_fn_80009830(heap, size, file, line);
    watch("fn_80009830", heap, size, p, file, line, __builtin_return_address(0));
    return p;
}

void *__wrap_fn_80008E34(int heap, unsigned int size)
{
    void *p = __real_fn_80008E34(heap, size);
    watch("fn_80008E34", heap, size, p, NULL, 0, __builtin_return_address(0));
    return p;
}
