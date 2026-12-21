/*
 * Detector for the owner of arena+0x135b7c0 (net sum slice 309). In the eleventh console against Ryujinx run the slice
 * differs at tick 961 in records 0x208 bytes apart from that offset, whose 32-bit field at +0x4 holds the low half of a
 * heap address; the port's arena allocator does not hand that memory out (OSAllocFromArenaLo), the game's own heaps do.
 *
 * Every call of the game's allocators fn_80009830 (heap, size, file, line) and fn_80008E34 (heap, size) from another
 * object goes through these wrappers (-Wl,--wrap in game-nro). In the deterministic mode, a block that overlaps the
 * watched window is logged with the tick, the heap, its size and arena offset, the file and line the caller passes, and
 * the caller's ELF offset, then the frame chain (fn_80009830's only callers are the main_rel wrappers fn_1_45D0 and
 * fn_1_4630, so the chain names the code that asked; WATCH_LINES blocks at most). The real function always runs. Cause
 * not known.
 */
#include <stddef.h>
#include <stdint.h>

#include "../launcher/game_state.h"
#include "../launcher/log.h"
#include "../launcher/nx_abort.h"

#define WATCH_LO 0x135b7c0u
#define WATCH_HI (WATCH_LO + 4u * 0x208u)
#define WATCH_LINES 64

void *__real_fn_80009830(int heap, unsigned int size, const char *file, int line);
void *__real_fn_80008E34(int heap, unsigned int size);
extern char _start[];

static unsigned g_lines;

static void watch(const char *fn, int heap, unsigned int size, const void *p, const char *file, int line, void *ret)
{
    const unsigned char *arena = fzgx_game_arena_base();
    if (!p || !arena || !fzgx_game_net_sum_on() || g_lines >= WATCH_LINES) return;
    const uintptr_t at = (uintptr_t)p - (uintptr_t)arena;
    if ((uintptr_t)p < (uintptr_t)arena || at >= WATCH_HI || at + size <= WATCH_LO) return;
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
