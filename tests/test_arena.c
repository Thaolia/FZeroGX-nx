/* The game's arena (src/launcher/arena.h): the game's own layout inside it must not depend on where the C library puts
 * the block. The session of 2026-12-24 between a Switch (arena at ...a40) and Ryujinx (...9e0) had 0x60 bytes between
 * their heaps. */
#include "arena.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { RUNS = 16 };

/* What _prolog.c does with the arena's end: size bytes under it, rounded down to a page. */
static size_t game_data_offset(const unsigned char *arena)
{
    return (size_t)((((uintptr_t)arena + ARENA_SIZE - 0x6000) & ~(uintptr_t)0xFFF) - (uintptr_t)arena);
}

int main(void)
{
    int failed = 0;
    void *arenas[RUNS], *before[RUNS];
    for (int i = 0; i < RUNS; i++) {
        before[i] = malloc((size_t)i * 0x60 + 0x20); /* a launcher that allocated something else first */
        arenas[i] = fzgx_arena_alloc();
        if (!before[i] || !arenas[i]) return 2;
        if (game_data_offset(arenas[i]) != ARENA_SIZE - 0x6000) {
            printf("test_arena: arena %p: the game's block is at 0x%zx, not 0x%x\n", arenas[i], game_data_offset(arenas[i]),
                   ARENA_SIZE - 0x6000);
            failed++;
        }
    }
    for (int i = 0; i < RUNS; i++) {
        free(arenas[i]);
        free(before[i]);
    }
    if (!failed) printf("test_arena: ok\n");
    return failed != 0;
}
