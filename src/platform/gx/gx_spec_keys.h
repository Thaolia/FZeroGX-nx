/* The file of shader keys a run found in no pack: one line per key (its 64-bit hash in 16 hex digits, then the key words in
 * hex), the format of src/tools/tev_spec.py's keys files. The renderer appends to it on the SD card, each key once across
 * runs, so that new shaders can be compiled from the file without reading a log. Plain C and stdio: tested on the host. */
#ifndef FZGX_GX_SPEC_KEYS_H
#define FZGX_GX_SPEC_KEYS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct fzgx_spec_keys {
    char path[128];      /* empty when the path given did not fit: the file is then neither read nor written */
    uint32_t words;      /* key words per line */
    uint64_t *hash;      /* the hashes in the file, sorted */
    uint32_t n, cap;
    unsigned appended;   /* lines this run added */
} fzgx_spec_keys;

/* Remembers the path and reads the hashes of the lines already there (a missing file is an empty one; a line that is not a
 * key of `words` words is ignored). */
void fzgx_spec_keys_open(fzgx_spec_keys *k, const char *path, uint32_t words);
bool fzgx_spec_keys_has(const fzgx_spec_keys *k, uint64_t hash);
/* Appends the key unless its hash is already there. Returns true when a line was written. make_dir, if not NULL, is created
 * when the file cannot be opened (the first key of a new SD card). */
bool fzgx_spec_keys_add(fzgx_spec_keys *k, uint64_t hash, const uint32_t *key, const char *make_dir);
void fzgx_spec_keys_close(fzgx_spec_keys *k);

#endif
