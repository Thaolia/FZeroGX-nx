#ifndef FZGX_ARENA_H
#define FZGX_ARENA_H

#include <stdlib.h>

#define ARENA_SIZE (32u << 20) /* the console's 24 MiB MEM1, with room for 64-bit structures */
/* The game rounds an address of its arena down to 0x1000 (_prolog.c, OSGetArenaHi), so an arena that starts elsewhere in
 * a page gives its heap another size and moves what is allocated from its end: two consoles would not have the same
 * memory. */
#define ARENA_ALIGN 0x1000

static inline void *fzgx_arena_alloc(void) { return aligned_alloc(ARENA_ALIGN, ARENA_SIZE); }

#endif
