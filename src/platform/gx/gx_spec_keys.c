#include "gx_spec_keys.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static uint32_t lower_bound(const fzgx_spec_keys *k, uint64_t hash)
{
    uint32_t lo = 0, hi = k->n;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (k->hash[mid] < hash) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

bool fzgx_spec_keys_has(const fzgx_spec_keys *k, uint64_t hash)
{
    uint32_t at = lower_bound(k, hash);
    return at < k->n && k->hash[at] == hash;
}

static bool insert(fzgx_spec_keys *k, uint64_t hash)
{
    if (k->n == k->cap) {
        uint32_t cap = k->cap ? k->cap * 2 : 256;
        uint64_t *grown = realloc(k->hash, (size_t)cap * sizeof *grown);
        if (!grown) return false;
        k->hash = grown;
        k->cap = cap;
    }
    uint32_t at = lower_bound(k, hash);
    memmove(k->hash + at + 1, k->hash + at, (size_t)(k->n - at) * sizeof *k->hash);
    k->hash[at] = hash;
    k->n++;
    return true;
}

/* 1 if the line is a hash of 16 hex digits followed by exactly `words` hex words of up to 8 digits. */
static int key_line(const char *line, uint32_t words, uint64_t *hash)
{
    char *end;
    for (int i = 0; i < 16; i++)
        if (!strchr("0123456789abcdef", line[i]) || !line[i]) return 0;
    if (line[16] != ' ') return 0;
    *hash = strtoull(line, &end, 16);
    const char *p = line + 16;
    uint32_t n = 0;
    while (*p == ' ') {
        p++;
        int digits = 0;
        while (*p && strchr("0123456789abcdef", *p)) { p++; digits++; }
        if (digits < 1 || digits > 8) return 0;
        n++;
    }
    return n == words && (*p == '\n' || *p == '\r' || *p == 0);
}

void fzgx_spec_keys_open(fzgx_spec_keys *k, const char *path, uint32_t words)
{
    memset(k, 0, sizeof *k);
    k->words = words;
    if (strlen(path) >= sizeof k->path) return;   /* a path that does not fit is no file: nothing is read or written */
    memcpy(k->path, path, strlen(path) + 1);
    FILE *f = fopen(path, "r");
    if (!f) return;
    size_t size = 16 + 9 * (size_t)words + 8;   /* the longest valid line, and room to see that a line is longer */
    char *line = malloc(size);
    while (line && fgets(line, (int)size, f)) {
        uint64_t hash;
        bool whole = strchr(line, '\n') != NULL || feof(f);
        if (whole && key_line(line, words, &hash) && !fzgx_spec_keys_has(k, hash)) insert(k, hash);
        while (!whole && fgets(line, (int)size, f)) whole = strchr(line, '\n') != NULL;   /* skip the rest of a long line */
    }
    free(line);
    fclose(f);
}

bool fzgx_spec_keys_add(fzgx_spec_keys *k, uint64_t hash, const uint32_t *key, const char *make_dir)
{
    if (!k->path[0] || fzgx_spec_keys_has(k, hash)) return false;
    FILE *f = fopen(k->path, "a");
    if (!f && make_dir) {
        mkdir(make_dir, 0777);
        f = fopen(k->path, "a");
    }
    if (!f) return false;
    /* One write per line: a run that dies in the middle leaves whole lines, or a cut last one that readers skip. */
    size_t size = 16 + 9 * (size_t)k->words + 2, n = 0;
    char *line = malloc(size);
    bool ok = false;
    if (line) {
        n = (size_t)snprintf(line, size, "%016llx", (unsigned long long)hash);
        for (uint32_t w = 0; w < k->words; w++) n += (size_t)snprintf(line + n, size - n, " %x", (unsigned)key[w]);
        line[n++] = '\n';
        ok = fwrite(line, 1, n, f) == n;
        free(line);
    }
    ok = fclose(f) == 0 && ok;
    if (ok && insert(k, hash)) k->appended++;
    return ok;
}

bool fzgx_spec_keys_queue(fzgx_spec_keys *k, uint64_t hash, const uint32_t *key)
{
    if (!k->path[0]) return false;
    size_t stride = 2 + (size_t)k->words;
    if (!k->queue) k->queue = malloc(FZGX_SPEC_KEYS_QUEUE * stride * sizeof *k->queue);
    if (!k->queue || k->qcount == FZGX_SPEC_KEYS_QUEUE) {
        k->dropped++;
        return false;
    }
    uint32_t *e = k->queue + ((k->qhead + k->qcount) % FZGX_SPEC_KEYS_QUEUE) * stride;
    e[0] = (uint32_t)hash;
    e[1] = (uint32_t)(hash >> 32);
    memcpy(e + 2, key, k->words * sizeof *key);
    k->qcount++;
    return true;
}

bool fzgx_spec_keys_take(fzgx_spec_keys *k, uint64_t *hash, uint32_t *key)
{
    if (!k->qcount) return false;
    const uint32_t *e = k->queue + (size_t)k->qhead * (2 + (size_t)k->words);
    *hash = e[0] | (uint64_t)e[1] << 32;
    memcpy(key, e + 2, k->words * sizeof *key);
    k->qhead = (k->qhead + 1) % FZGX_SPEC_KEYS_QUEUE;
    k->qcount--;
    return true;
}

void fzgx_spec_keys_close(fzgx_spec_keys *k)
{
    free(k->queue);
    free(k->hash);
    memset(k, 0, sizeof *k);
}
