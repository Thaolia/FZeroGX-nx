#include "shader_build.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <switch.h>

#include "gx_spec_build.h"
#include "gx_spec_keys.h"
#include "log.h"
#include "uam_compile.h"

#define SD_DIR FZGX_SPEC_SD_DIR
#define TMP_DKSH SD_DIR "/compile.tmp"

static void paths(int kind, char *romfs, char *sd, char *keys, char *failed, size_t size)
{
    const char *name = fzgx_spec_kind_name(kind);
    if (romfs) snprintf(romfs, size, "romfs:/shaders/%s_spec.pack", name);
    if (sd) snprintf(sd, size, SD_DIR "/%s_spec.pack", name);
    if (keys) snprintf(keys, size, SD_DIR "/%s_keys_new.txt", name);
    if (failed) snprintf(failed, size, SD_DIR "/%s_keys_failed.txt", name);
}

/* The keys of a kind that no usable pack has and that did not fail before: malloc'd hashes and key words (the caller frees
 * both), and the stamp an SD pack must carry. */
static uint32_t pending(int kind, uint64_t **hashes, uint32_t **keys, uint64_t *stamp)
{
    char romfs[96], sd[96], new_keys[96], failed_path[96];
    uint32_t words = fzgx_spec_kind_words(kind), count, n, kept = 0;
    uint64_t sd_stamp;
    paths(kind, romfs, sd, new_keys, failed_path, sizeof romfs);
    *hashes = NULL;
    *keys = NULL;
    if (!fzgx_spec_pack_header(romfs, words, stamp, &count)) return 0;   /* no pack in the NRO: nothing to match a stamp with */
    bool sd_ok = fzgx_spec_pack_header(sd, words, &sd_stamp, &count) && sd_stamp == *stamp;
    fzgx_spec_keys failed;
    fzgx_spec_keys_open(&failed, failed_path, words);
    n = fzgx_spec_keys_read(new_keys, words, hashes, keys);
    for (uint32_t i = 0; i < n; i++) {
        uint64_t h = (*hashes)[i];
        if (fzgx_spec_keys_has(&failed, h) || fzgx_spec_pack_has(romfs, words, h) || (sd_ok && fzgx_spec_pack_has(sd, words, h))) continue;
        (*hashes)[kept] = h;
        memmove(*keys + (size_t)kept * words, *keys + (size_t)i * words, 4u * words);
        kept++;
    }
    fzgx_spec_keys_close(&failed);
    return kept;
}

int fzgx_shaders_pending(int counts[2])
{
    int total = 0;
    for (int kind = 0; kind < FZGX_SPEC_KINDS; kind++) {
        uint64_t *hashes, stamp;
        uint32_t *keys;
        counts[kind] = (int)pending(kind, &hashes, &keys, &stamp);
        free(hashes);
        free(keys);
        total += counts[kind];
    }
    return total;
}

static char *read_text(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);
    char *s = size >= 0 ? malloc((size_t)size + 1) : NULL;
    if (s && fread(s, 1, (size_t)size, f) != (size_t)size) {
        free(s);
        s = NULL;
    }
    fclose(f);
    if (s) s[size] = 0;
    return s;
}

static uint8_t *read_file(const char *path, uint32_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    uint8_t *d = n > 0 ? malloc((size_t)n) : NULL;
    if (d && fread(d, 1, (size_t)n, f) != (size_t)n) {
        free(d);
        d = NULL;
    }
    fclose(f);
    *size = d ? (uint32_t)n : 0;
    return d;
}

static unsigned ms_since(u64 tick)
{
    return (unsigned)(armTicksToNs(armGetSystemTick() - tick) / 1000000ull);
}

void fzgx_shaders_compile(fzgx_shader_progress_fn progress, void *ctx, fzgx_shader_result *result)
{
    static const char *const SRC[FZGX_SPEC_KINDS][3] = {
        { "romfs:/shaders/src/tev_pre.glsl", "romfs:/shaders/src/gx_tev_core.inc", "romfs:/shaders/src/tev_main.glsl" },
        { "romfs:/shaders/src/xf_pre.glsl", "romfs:/shaders/src/gx_xf_core.inc", "romfs:/shaders/src/xf_main.glsl" } };
    uint64_t *hashes[FZGX_SPEC_KINDS], stamp[FZGX_SPEC_KINDS];
    uint32_t *keys[FZGX_SPEC_KINDS], count[FZGX_SPEC_KINDS];
    fzgx_shader_progress p = { 0 };
    u64 start = armGetSystemTick();
    bool stop = false;
    memset(result, 0, sizeof *result);
    mkdir(SD_DIR, 0777);
    for (int kind = 0; kind < FZGX_SPEC_KINDS; kind++) {
        count[kind] = pending(kind, &hashes[kind], &keys[kind], &stamp[kind]);
        p.total += (int)count[kind];
    }
    fzgx_log("shaders: %u tev and %u xf keys to compile", (unsigned)count[0], (unsigned)count[1]);

    for (int kind = 0; kind < FZGX_SPEC_KINDS; kind++) {
        uint32_t words = fzgx_spec_kind_words(kind);
        const char *name = fzgx_spec_kind_name(kind);
        char sd[96], failed_path[96];
        paths(kind, NULL, sd, NULL, failed_path, sizeof sd);
        char *part[3] = { NULL, NULL, NULL };
        fzgx_spec_modules mods = { 0 };
        fzgx_spec_keys failed;
        fzgx_spec_keys_open(&failed, failed_path, words);
        bool ready = count[kind] > 0 && !stop;
        if (ready) {
            for (int i = 0; i < 3; i++) part[i] = read_text(SRC[kind][i]);
            if (!part[0] || !part[1] || !part[2]) {
                fzgx_log("shaders: the %s sources are missing from romfs, nothing compiled", name);
                ready = false;
            } else {
                uint32_t had = fzgx_spec_pack_load(sd, words, stamp[kind], &mods);
                fzgx_log("shaders: %s pack on the SD card holds %u modules", name, (unsigned)had);
            }
        }
        for (uint32_t i = 0; ready && i < count[kind] && !stop && !result->write_error; i++) {
            p.kind = name;
            p.elapsed_ms = ms_since(start);
            if (progress && !progress(ctx, &p)) {
                stop = true;
                break;
            }
            const uint32_t *key = keys[kind] + (size_t)i * words;
            uint64_t h = hashes[kind][i];
            u64 t0 = armGetSystemTick();
            const char *why = NULL;
            uint8_t *dksh = NULL;
            uint32_t size = 0, scratch = 0;
            unsigned visited = 0, changed = 0;
            char *src = fzgx_spec_source(kind, key, part[0], part[1], part[2]);
            remove(TMP_DKSH);
            if (!src) why = "no memory for its source";
            else if (fzgx_uam_compile(src, fzgx_spec_kind_stage(kind), TMP_DKSH) != 0) why = "uam rejected its source";
            else if (!(dksh = read_file(TMP_DKSH, &size))) why = "uam wrote no module";
            else if (fzgx_dksh_fix(dksh, size, &visited, &changed, &scratch) != 0) why = "uam's output is not a DKSH";
            else if (scratch) why = "it needs scratch memory";
            free(src);
            p.last_ms = ms_since(t0);
            if (why) {
                fzgx_log("shaders: %s key %016llx failed after %u ms: %s", name, (unsigned long long)h, p.last_ms, why);
                free(dksh);
                fzgx_spec_keys_add(&failed, h, key, SD_DIR);
                p.failed++;
                result->failed++;
            } else {
                fzgx_log("shaders: %s key %016llx compiled in %u ms, %u bytes, %u of %u control words rewritten", name,
                         (unsigned long long)h, p.last_ms, (unsigned)size, changed, visited);
                /* The pack is written after every module: a run that is cut short keeps what it compiled. */
                if (!fzgx_spec_modules_add(&mods, h, key, words, dksh, size) || fzgx_spec_pack_write(sd, words, stamp[kind], &mods) != 0) {
                    fzgx_log("shaders: cannot write %s", sd);
                    result->write_error = true;
                } else {
                    result->compiled++;
                }
            }
            p.done++;
        }
        remove(TMP_DKSH);
        for (int i = 0; i < 3; i++) free(part[i]);
        fzgx_spec_modules_free(&mods);
        fzgx_spec_keys_close(&failed);
        free(hashes[kind]);
        free(keys[kind]);
    }
    result->left = p.total - result->compiled - result->failed;
    result->elapsed_ms = ms_since(start);
    p.elapsed_ms = result->elapsed_ms;
    p.kind = "";
    if (progress) progress(ctx, &p);
    fzgx_log("shaders: %d compiled, %d failed, %d left, %u ms", result->compiled, result->failed, result->left, result->elapsed_ms);
}
