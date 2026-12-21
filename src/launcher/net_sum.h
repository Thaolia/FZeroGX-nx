/* The light checksum two consoles will compare while they play: cheap enough for every tick, where
 * the determinism test's page hashes (state_hash.h) cost a whole frame and more.
 *
 * Each tick it hashes a few bytes the caller passes whole (the state that moves at once when two
 * games part: the game's random state, its mode) and one slice of the game's memory, a different one
 * every tick, so that all of it is covered every fzgx_ns_period() ticks. A difference anywhere in the
 * game's memory therefore shows within one period, and at the tick it happens when it reaches the
 * bytes passed whole. Pointers are hashed as in state_hash.h: by what they point to.
 *
 * The chain folds every tick's checksum into one number: two runs whose chains are equal at tick N
 * had equal checksums at every tick up to N.
 *
 * No game or platform symbol here: the caller describes the memory. Standard types only. */
#ifndef FZGX_NET_SUM_H
#define FZGX_NET_SUM_H

#include <stddef.h>
#include <stdint.h>

#include "state_hash.h"

#define FZGX_NS_BLOCKS 4

/* A block of the game's memory; its first byte must be 8-byte aligned and its size a multiple of 8. */
typedef struct fzgx_ns_block {
    const unsigned char *base;
    size_t bytes;
} fzgx_ns_block;

/* Describes the memory (copied) and restarts the chain. slice_bytes is how much of it one tick hashes,
 * a multiple of 8. Returns 0, or -1 for a description that cannot be used (no block, too many, a base
 * a size or a slice not aligned, an empty block). */
int fzgx_ns_init(const fzgx_ns_block *blocks, int nblocks, const fzgx_sh_range *ranges, int nranges, size_t slice_bytes);

/* Ticks after which every byte of the blocks has been hashed once; 0 before fzgx_ns_init. */
uint32_t fzgx_ns_period(void);

/* The checksum of a tick: the fixed bytes (may be NULL with 0) and slice tick % period of the blocks.
 * Also folds it into the chain. 0 before fzgx_ns_init, never 0 after. */
uint32_t fzgx_ns_tick(uint32_t tick, const void *fixed, size_t fixed_bytes);

/* Every checksum since fzgx_ns_init, folded in order. */
uint32_t fzgx_ns_chain(void);

/* A detector's view of the slice a tick hashes: its bytes cut into pieces of piece_bytes (a multiple of 8; a
 * piece also ends where a block ends), each hashed with the same rule and ranges. Two machines' lists then say
 * which pieces of a differing slice differ. Writes at most max hashes and returns how many, -1 before
 * fzgx_ns_init or for a piece size that cannot be used. */
int fzgx_ns_pieces(uint32_t tick, size_t piece_bytes, uint32_t *hashes, int max);

#endif
