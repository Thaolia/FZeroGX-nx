/* Host front end of src/platform/gx/gx_spec_build.c, for tests/test_spec_build.py (which compares it with the Python tools)
 * and for looking at what the console would generate:
 *
 *     spec_build_host source tev|xf GX_DIR KEYS_FILE OUT_DIR     OUT_DIR/<hash>.glsl for every key of the file
 *     spec_build_host fix IN.dksh OUT.dksh                       prints "visited changed scratch"
 *     spec_build_host pack tev|xf STAMP_HEX KEYS_FILE DKSH_DIR OUT.pack [OLD.pack]
 *                                                                a pack of DKSH_DIR/<hash>.dksh for every key, merged
 *                                                                with OLD.pack when its stamp is STAMP_HEX
 *     spec_build_host has tev|xf PACK HASH_HEX                   exit 0 when the pack has the hash */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gx_spec_build.h"

static char *slurp(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        exit(1);
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    char *s = malloc((size_t)n + 1);
    if (fread(s, 1, (size_t)n, f) != (size_t)n) exit(1);
    fclose(f);
    s[n] = 0;
    if (size) *size = (size_t)n;
    return s;
}

static int kind_of(const char *name)
{
    if (!strcmp(name, "tev")) return FZGX_SPEC_TEV;
    if (!strcmp(name, "xf")) return FZGX_SPEC_XF;
    fprintf(stderr, "unknown kind %s\n", name);
    exit(2);
}

int main(int argc, char **argv)
{
    char path[1024];
    if (argc == 6 && !strcmp(argv[1], "source")) {
        int kind = kind_of(argv[2]);
        uint32_t words = fzgx_spec_kind_words(kind);
        const char *names[2][3] = { { "shaders/tev_pre.glsl", "gx_tev_core.inc", "shaders/tev_main.glsl" },
                                    { "shaders/xf_pre.glsl", "gx_xf_core.inc", "shaders/xf_main.glsl" } };
        char *part[3];
        for (int i = 0; i < 3; i++) {
            snprintf(path, sizeof path, "%s/%s", argv[3], names[kind][i]);
            part[i] = slurp(path, NULL);
        }
        uint64_t *hashes;
        uint32_t *keys, n = fzgx_spec_keys_read(argv[4], words, &hashes, &keys);
        for (uint32_t i = 0; i < n; i++) {
            char *src = fzgx_spec_source(kind, keys + (size_t)i * words, part[0], part[1], part[2]);
            snprintf(path, sizeof path, "%s/%016llx.glsl", argv[5], (unsigned long long)hashes[i]);
            FILE *f = fopen(path, "wb");
            if (!src || !f) return 1;
            fwrite(src, 1, strlen(src), f);
            fclose(f);
            free(src);
        }
        printf("%u\n", (unsigned)n);
        for (int i = 0; i < 3; i++) free(part[i]);
        free(hashes);
        free(keys);
        return 0;
    }
    if (argc == 4 && !strcmp(argv[1], "fix")) {
        size_t size;
        uint8_t *data = (uint8_t *)slurp(argv[2], &size);
        unsigned visited, changed;
        uint32_t scratch;
        if (fzgx_dksh_fix(data, size, &visited, &changed, &scratch) != 0) {
            fprintf(stderr, "%s: not a DKSH\n", argv[2]);
            return 1;
        }
        FILE *f = fopen(argv[3], "wb");
        if (!f || fwrite(data, 1, size, f) != size) return 1;
        fclose(f);
        printf("%u %u %u\n", visited, changed, (unsigned)scratch);
        free(data);
        return 0;
    }
    if ((argc == 7 || argc == 8) && !strcmp(argv[1], "pack")) {
        int kind = kind_of(argv[2]);
        uint32_t words = fzgx_spec_kind_words(kind);
        uint64_t stamp = strtoull(argv[3], NULL, 16), *hashes;
        uint32_t *keys, n = fzgx_spec_keys_read(argv[4], words, &hashes, &keys);
        fzgx_spec_modules mods = { 0 };
        uint32_t kept = argc == 8 ? fzgx_spec_pack_load(argv[7], words, stamp, &mods) : 0, added = 0;
        for (uint32_t i = 0; i < n; i++) {
            size_t size;
            snprintf(path, sizeof path, "%s/%016llx.dksh", argv[5], (unsigned long long)hashes[i]);
            uint8_t *dksh = (uint8_t *)slurp(path, &size);
            added += fzgx_spec_modules_add(&mods, hashes[i], keys + (size_t)i * words, words, dksh, (uint32_t)size);
        }
        if (fzgx_spec_pack_write(argv[6], words, stamp, &mods) != 0) return 1;
        printf("%u %u\n", (unsigned)kept, (unsigned)added);
        fzgx_spec_modules_free(&mods);
        free(hashes);
        free(keys);
        return 0;
    }
    if (argc == 5 && !strcmp(argv[1], "has"))
        return fzgx_spec_pack_has(argv[3], fzgx_spec_kind_words(kind_of(argv[2])), strtoull(argv[4], NULL, 16)) ? 0 : 1;
    fprintf(stderr, "usage: see the head of src/tools/spec_build_host.c\n");
    return 2;
}
