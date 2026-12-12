/* What it takes to turn a shader key into a module of a specialised pack, without a PC: the specialised GLSL source of a key,
 * the control-word rewrite of the compiled DKSH, and the pack file. These are the C twins of src/tools/tev_spec.py
 * (shader_source, write_pack) and src/tools/dksh_mesa_schedule.py (rewrite); tests/test_spec_build.py holds them to the
 * Python byte for byte. The compiler itself (uam) is not here: this file is plain C and runs on the host. */
#ifndef FZGX_GX_SPEC_BUILD_H
#define FZGX_GX_SPEC_BUILD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { FZGX_SPEC_TEV, FZGX_SPEC_XF, FZGX_SPEC_KINDS };
/* Where the console keeps the keys files and the second pack of each kind. */
#define FZGX_SPEC_SD_DIR "sdmc:/switch/fzerogx/shaders"
#define FZGX_SPEC_MAX_WORDS 96

const char *fzgx_spec_kind_name(int kind);    /* "tev", "xf" */
const char *fzgx_spec_kind_stage(int kind);   /* uam's stage name: "frag", "vert" */
uint32_t fzgx_spec_kind_words(int kind);      /* key words: 96, 26 */

/* The specialised source of a key: the ubershader's text (pre: its head up to the uniform declarations, core: the shared
 * evaluation code, main_: its entry point) with the key's words as constants and its loops unrolled. malloc'd, NUL
 * terminated; NULL without memory. */
char *fzgx_spec_source(int kind, const uint32_t *key, const char *pre, const char *core, const char *main_);

/* Rewrites the scheduling control words of a DKSH in place the way Mesa issues (no dual issue; a stall of 2 at least where
 * a barrier is set). Returns 0, or -1 for data that is not a DKSH. *scratch receives the largest per-warp scratch size of
 * its programs: a module that needs any is not usable (deko3d never checks a graphics shader's). */
int fzgx_dksh_fix(uint8_t *data, size_t size, unsigned *visited, unsigned *changed, uint32_t *scratch);

/* One module of a pack. */
typedef struct fzgx_spec_module {
    uint64_t hash;
    uint32_t key[FZGX_SPEC_MAX_WORDS];
    uint8_t *dksh;     /* malloc'd */
    uint32_t size;
} fzgx_spec_module;

typedef struct fzgx_spec_modules {
    fzgx_spec_module *m;
    uint32_t n, cap;
} fzgx_spec_modules;

/* Adds a module (taking the dksh pointer) unless one of that hash is there. False without memory or for a duplicate, and
 * the dksh is then freed. */
bool fzgx_spec_modules_add(fzgx_spec_modules *s, uint64_t hash, const uint32_t *key, uint32_t words, uint8_t *dksh, uint32_t size);
void fzgx_spec_modules_free(fzgx_spec_modules *s);

/* The stamp and entry count of a pack's header; false for a file that is not a version 3 pack of that word count. */
bool fzgx_spec_pack_header(const char *path, uint32_t words, uint64_t *stamp, uint32_t *count);
/* True when the pack holds an entry of that hash (reads the table only, never the modules). */
bool fzgx_spec_pack_has(const char *path, uint32_t words, uint64_t hash);
/* Appends the modules of a valid pack with that stamp to s (a missing, damaged or differently stamped pack adds none).
 * Returns the number added. */
uint32_t fzgx_spec_pack_load(const char *path, uint32_t words, uint64_t stamp, fzgx_spec_modules *s);
/* Writes the pack (entries sorted by hash) to path through path + ".tmp" and a rename. 0, or -1 on an I/O error. */
int fzgx_spec_pack_write(const char *path, uint32_t words, uint64_t stamp, fzgx_spec_modules *s);

/* The keys of a keys file (gx_spec_keys.h's format): malloc'd arrays of n hashes and n * words key words. Lines that are
 * not keys of that word count are skipped. Returns n. */
uint32_t fzgx_spec_keys_read(const char *path, uint32_t words, uint64_t **hashes, uint32_t **keys);

#endif
