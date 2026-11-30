/* Disc contents for the DVD layer: the FST, and absolute reads mapped onto the mounted folder or
 * image. Internal to src/platform/dvd. Not thread-safe: mount/unmount on one thread, reads only
 * from the I/O thread (or before it starts). */
#ifndef FZGX_DVD_FS_H
#define FZGX_DVD_FS_H

#include <stdint.h>

typedef struct fst_entry {
    uint8_t is_dir;
    const char *name;   /* into the string table */
    uint32_t a;         /* file: disc offset; dir: parent index */
    uint32_t b;         /* file: length; dir: index after its last entry */
} fst_entry;

typedef struct dvd_disc {
    uint8_t boot[0x440];
    uint32_t nentries;
    fst_entry *entries;
    char *strings;
    int le_count;
} dvd_disc;

extern dvd_disc g_disc;

int dvdfs_mount(const char *path);
void dvdfs_unmount(void);

/* Path to FST index, relative to directory `cwd` (an FST index); -1 if absent. Case-insensitive,
 * '/' separators, "." and "..", a leading '/' starts at the root. */
int32_t dvdfs_lookup(const char *path, int32_t cwd);
/* Full path of an entry ("/a/b"), 0 if it does not fit. */
int dvdfs_path_of(int32_t entry, char *out, uint32_t maxlen);

/* Reads `len` bytes at disc offset `off`. Bytes in no file read as zero, as the gaps of a disc
 * image do. 0 on success, -1 on an I/O error. */
int dvdfs_read(uint64_t off, void *dst, uint32_t len);

#endif
