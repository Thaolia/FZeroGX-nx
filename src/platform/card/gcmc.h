/*
 * GameCube memory card image (the raw format Dolphin stores as MemoryCardA.<region>.raw).
 *
 * Pure C99, no libnx or decomp dependency, so the same code runs in host tests. All on-card
 * values are big-endian and are read and written through explicit accessors, never by casting
 * the image to a struct.
 *
 * Layout: 8 KiB blocks. Block 0 header, blocks 1-2 two copies of the directory, blocks 3-4 two
 * copies of the block allocation table (BAT), file data from block 5. Of each pair, the copy with
 * a valid checksum and the higher update counter is current; a change is written into the other
 * copy with the counter incremented, which then becomes current.
 */
#ifndef FZGX_GCMC_H
#define FZGX_GCMC_H

#include <stddef.h>
#include <stdint.h>

#define GCMC_BLOCK_SIZE    0x2000u
#define GCMC_SYSTEM_BLOCKS 5u
#define GCMC_DIR_ENTRIES   127
#define GCMC_NAME_LEN      32
#define GCMC_READ_ALIGN    512u
#define GCMC_MBIT_BYTES    0x20000u /* one megabit of card = 16 blocks */
#define GCMC_NO_ADDR       0xFFFFFFFFu

/* Permission bits of a directory entry. */
#define GCMC_PERM_PUBLIC   0x04u
#define GCMC_PERM_NOCOPY   0x08u
#define GCMC_PERM_NOMOVE   0x10u

enum {
    GCMC_OK = 0,
    GCMC_E_SIZE = -1,    /* image size is not a valid card size */
    GCMC_E_HEADER = -2,  /* header checksum or size field wrong */
    GCMC_E_DIR = -3,     /* no valid directory copy */
    GCMC_E_BAT = -4,     /* no valid BAT copy, or BAT inconsistent with the directory */
    GCMC_E_EXIST = -5,   /* a file with that name already exists for that game */
    GCMC_E_NOENT = -6,   /* directory full */
    GCMC_E_SPACE = -7,   /* not enough free blocks */
    GCMC_E_NOFILE = -8,  /* no such file */
    GCMC_E_RANGE = -9,   /* offset/length outside the file or misaligned */
    GCMC_E_IO = -10,     /* host file I/O failed */
    GCMC_E_NOMEM = -11,
    GCMC_E_NAME = -12,   /* empty name or longer than 32 bytes */
    GCMC_E_ARG = -13
};

typedef struct gcmc_entry {
    uint8_t gamecode[4];
    uint8_t maker[2];
    uint8_t banner_format;
    char name[GCMC_NAME_LEN];   /* not NUL-terminated when 32 bytes long */
    uint32_t mtime;             /* seconds since 2000-01-01 00:00, local time */
    uint32_t image_offset;      /* icon/banner data offset in the file, GCMC_NO_ADDR if none */
    uint16_t icon_format;
    uint16_t anim_speed;
    uint8_t permissions;
    uint8_t copy_counter;
    uint16_t first_block;
    uint16_t block_count;
    uint32_t comment_offset;
} gcmc_entry;

typedef struct gcmc {
    uint8_t *data;
    uint32_t size;
    uint16_t total_blocks;
    uint8_t dir_cur;   /* 0 or 1: which directory copy is current */
    uint8_t bat_cur;   /* 0 or 1: which BAT copy is current */
} gcmc;

/* Valid sizes are 4, 8, 16, 32, 64 and 128 Mbit (59 to 2043 user blocks). */
int gcmc_valid_size_mbits(uint16_t mbits);

/* Formats a new image in memory (allocated with malloc, released by gcmc_free). */
int gcmc_format(gcmc *mc, uint16_t size_mbits, uint16_t encoding, uint64_t format_time);

/* Takes ownership of a malloc'd image, validates it and selects the current copies. A copy
 * with a bad checksum is repaired from the other one; *repaired (may be NULL) tells whether
 * the image changed. */
int gcmc_attach(gcmc *mc, uint8_t *data, uint32_t size, int *repaired);

/* Full consistency check: header, both pairs, BAT free count and every file's block chain. */
int gcmc_check(const gcmc *mc);
/* Frees blocks the BAT marks used but no file owns (left by an interrupted change, or by a
 * directory copy restored from an older one) and fixes the free count. Returns 1 if the BAT
 * changed, 0 if it was clean, GCMC_E_* if a chain is broken or cross-linked. */
int gcmc_repair(gcmc *mc);

int gcmc_load(gcmc *mc, const char *path, int *repaired);
/* Writes path.new, then replaces path with it (a crash leaves either file intact; gcmc_load
 * falls back to path.new when path is missing). */
int gcmc_save(const gcmc *mc, const char *path);
void gcmc_free(gcmc *mc);

uint16_t gcmc_size_mbits(const gcmc *mc);
uint16_t gcmc_encoding(const gcmc *mc);
/* The 64-bit serial number the SDK reports: XOR of the four big-endian words at 0x00-0x1F. */
uint64_t gcmc_serial(const gcmc *mc);
int gcmc_free_blocks(const gcmc *mc, int *blocks, int *files);

/* Returns the file number, or GCMC_E_NOFILE. */
int gcmc_find(const gcmc *mc, const uint8_t gamecode[4], const uint8_t maker[2], const char *name);
int gcmc_get(const gcmc *mc, int file, gcmc_entry *out);
/* Replaces the entry's metadata. first_block and block_count are kept from the card. */
int gcmc_set(gcmc *mc, int file, const gcmc_entry *in);

/* Returns the new file number. The entry gets PUBLIC permission, no icon/banner/comment. */
int gcmc_create(gcmc *mc, const uint8_t gamecode[4], const uint8_t maker[2], const char *name,
                uint32_t nblocks, uint32_t mtime);
int gcmc_delete(gcmc *mc, int file);
int gcmc_rename(gcmc *mc, int file, const char *new_name);

/* offset/len must lie inside the file; reads need 512-byte alignment, writes block alignment. */
int gcmc_read(const gcmc *mc, int file, uint32_t offset, void *buf, uint32_t len);
int gcmc_write(gcmc *mc, int file, uint32_t offset, const void *buf, uint32_t len);

/* The checksum pair used by the header, directory and BAT. */
void gcmc_checksum(const uint8_t *p, size_t len, uint16_t *sum, uint16_t *inv);

#endif
