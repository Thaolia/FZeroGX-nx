/* State hashes for the determinism test (debug option state_hash): every few game ticks the game's
 * memory is hashed per 4 KiB page and the hashes are appended to a file. Two runs fed the same
 * inputs are then compared page by page (src/tools/state_diff.py): the first tick at which a page
 * differs, and which one, is where the two simulations parted.
 *
 * Addresses change from one run to the next (the process heap and the program image are placed at
 * random), so a stored pointer would make every page that holds one differ. The hash therefore
 * reads memory as 64-bit windows at every 4-byte step (the game packs some 8-byte pointers 4 bytes
 * off an 8-byte boundary) and replaces a window that falls in a known address range with that
 * range's tag, plus its offset in the range when the range's layout is the same in every run.
 * Two machines that compare hashes each pass their own ranges and then the other's, with one tag
 * per kind of range: data that one machine's ranges would take for a pointer is then taken for one
 * on both, and hashes alike.
 *
 * No game or platform symbol here: the caller describes the memory. Standard types only. */
#ifndef FZGX_STATE_HASH_H
#define FZGX_STATE_HASH_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define FZGX_SH_PAGE 4096u
#define FZGX_SH_REGIONS 4
#define FZGX_SH_RANGES 8
#define FZGX_SH_NAME 16

/* An address range a stored pointer may fall in: [lo, hi). */
typedef struct fzgx_sh_range {
    uintptr_t lo, hi;
    int keep_offset; /* 1: the pointer's offset in the range is hashed (same layout in every run); 0: only that it points there */
    int tag;         /* the kind of range (arena, image, heap), 1 to 255: equal for a machine's range and its peer's */
} fzgx_sh_range;

/* A block of memory to hash. Its first byte must be 8-byte aligned. */
typedef struct fzgx_sh_region {
    char name[FZGX_SH_NAME];
    const unsigned char *base;
    size_t bytes;
    uint64_t file_addr; /* written to the file for the reader: the block's address in the linked image, 0 when it has none */
} fzgx_sh_region;

/* The hash of bytes of memory at p (8-byte aligned), never 0. A window is given to the range of the lowest tag that
 * holds it, the first one in order among ranges of that tag (own ranges first), so that two machines class a value
 * alike whatever the other's ranges cover. */
uint32_t fzgx_sh_hash(const unsigned char *p, size_t bytes, const fzgx_sh_range *ranges, int nranges);

/* Starts a recording in a new file at path (an existing file is renamed to prev_path first when prev_path is
 * not NULL, so the last two runs stay side by side). max_samples bounds the file. Returns 0, or -1 when the
 * file cannot be written or the description is not valid (no region, too many, a base not aligned). */
int fzgx_sh_start(const char *path, const char *prev_path, const fzgx_sh_region *regions, int nregions,
                  const fzgx_sh_range *ranges, int nranges, unsigned max_samples);

/* One sample: every page of every region hashed and appended. The four numbers are stored with the sample.
 * Returns the hash of the sample's page hashes, 0 when nothing was written (no recording, the sample limit
 * reached, a write error: the recording then stops). */
uint32_t fzgx_sh_sample(uint32_t tick, uint32_t retraces, uint32_t frame, int32_t mode);

/* Writes the bytes of every region of the recording, as they are now, to a new file at path (an existing file
 * is renamed to prev_path first when prev_path is not NULL), with the regions' addresses and the pointer
 * ranges: what the reader needs to tell a moved pointer from changed data, word by word. Returns 0, or -1
 * without a recording or when the file cannot be written. */
int fzgx_sh_dump(const char *path, const char *prev_path, uint32_t tick);
/* The same dump into an open stream, which stays open (flushed). */
int fzgx_sh_dump_file(FILE *f, uint32_t tick);

/* Samples written so far, and whether the recording is still open. */
unsigned fzgx_sh_samples(void);
int fzgx_sh_active(void);

/* Closes the file. */
void fzgx_sh_stop(void);

#endif
