#include "state_hash.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* File layout, in the machine's byte order (the reader is src/tools/state_diff.py):
 *   "FZSH0001", u32 page size, u32 region count, then per region char name[16], u64 bytes, u64 file_addr;
 *   then per sample "SAMP", u32 tick, u32 retraces, u32 frame, s32 mode, u32 total, u32 hash[pages of every region].
 * A dump: "FZSD0001", u32 tick, u32 region count, u32 range count, u32 0, then per region char name[16], u64 bytes,
 *   u64 file_addr, u64 address; per range u64 lo, u64 hi, u64 keep_offset; then the bytes of every region, in order. */
#define MAGIC "FZSH0001"
#define DUMP_MAGIC "FZSD0001"

static FILE *g_file;
static fzgx_sh_region g_regions[FZGX_SH_REGIONS];
static fzgx_sh_range g_ranges[FZGX_SH_RANGES];
static int g_nregions, g_nranges;
static uint32_t *g_hashes; /* one sample's page hashes, allocated once at the start */
/* The dump's copy buffer, allocated at the start too, page-aligned so that the pages an FS call takes hold nothing
 * else. */
#define DUMP_CHUNK (256u << 10)
static unsigned char *g_chunk_raw, *g_chunk;
static size_t g_pages;
static unsigned g_samples, g_max_samples;

static size_t pages_of(size_t bytes) { return (bytes + FZGX_SH_PAGE - 1) / FZGX_SH_PAGE; }

static uint64_t mix(uint64_t h, uint64_t w)
{
    h = (h ^ w) * 0x9E3779B97F4A7C15ull;
    return h ^ h >> 29;
}

uint32_t fzgx_sh_hash(const unsigned char *p, size_t bytes, const fzgx_sh_range *ranges, int nranges)
{
    /* One comparison rejects nearly every window: the span that covers all the ranges. */
    uintptr_t lo = UINTPTR_MAX, hi = 0;
    for (int i = 0; i < nranges; i++) {
        if (ranges[i].lo < lo) lo = ranges[i].lo;
        if (ranges[i].hi > hi) hi = ranges[i].hi;
    }
    const uint64_t span = nranges > 0 && hi > lo ? (uint64_t)(hi - lo) : 0;
    uint64_t h = 0x243F6A8885A308D3ull;
    /* Plain data goes in 4 bytes at a time, two by two into one 64-bit word (so aligned data without pointers
     * hashes as 64-bit words); a pointer goes in as one word of its own and moves the reading on by 8. */
    uint32_t half = 0;
    int have_half = 0;
    size_t at = 0;
    while (bytes - at >= 8) {
        uint64_t w;
        memcpy(&w, p + at, 8);
        /* The range of the lowest tag that holds the window, the first of that tag in order: both machines then
         * class a value the same way, even when one's heap covers the other's arena (a console launch did,
         * 2026-12-21). Only ranges of one tag that overlap still depend on the order. */
        int hit = -1;
        if (w - lo < span) {
            for (int i = 0; i < nranges; i++) {
                if (w >= ranges[i].lo && w < ranges[i].hi && (hit < 0 || ranges[i].tag < ranges[hit].tag)) hit = i;
            }
        }
        if (hit >= 0) {
            if (have_half) h = mix(h, half);
            have_half = 0;
            h = mix(h, 0xA5A5000000000000ull + ((uint64_t)(ranges[hit].tag & 0xFF) << 40) +
                           (ranges[hit].keep_offset ? w - ranges[hit].lo : 0));
            at += 8;
        } else if (have_half) {
            h = mix(h, half | w << 32); /* w's first 4 bytes, in the machine's (little-endian) order */
            have_half = 0;
            at += 4;
        } else {
            half = (uint32_t)w;
            have_half = 1;
            at += 4;
        }
    }
    unsigned char tail[12] = {0};
    size_t n = 0;
    if (have_half) {
        memcpy(tail, &half, 4);
        n = 4;
    }
    memcpy(tail + n, p + at, bytes - at);
    n += bytes - at;
    for (size_t k = 0; k < n; k += 8) {
        uint64_t w = 0;
        memcpy(&w, tail + k, n - k < 8 ? n - k : 8);
        h = mix(h, w);
    }
    const uint32_t out = (uint32_t)(h ^ h >> 32);
    return out ? out : 1;
}

void fzgx_sh_stop(void)
{
    if (g_file) fclose(g_file);
    g_file = NULL;
    free(g_hashes);
    g_hashes = NULL;
    free(g_chunk_raw);
    g_chunk_raw = g_chunk = NULL;
}

int fzgx_sh_start(const char *path, const char *prev_path, const fzgx_sh_region *regions, int nregions,
                  const fzgx_sh_range *ranges, int nranges, unsigned max_samples)
{
    fzgx_sh_stop();
    if (nregions < 1 || nregions > FZGX_SH_REGIONS || nranges < 0 || nranges > FZGX_SH_RANGES) return -1;
    size_t pages = 0;
    for (int i = 0; i < nregions; i++) {
        if ((uintptr_t)regions[i].base % 8 || !regions[i].bytes) return -1;
        pages += pages_of(regions[i].bytes);
    }
    uint32_t *hashes = malloc(pages * sizeof *hashes);
    unsigned char *chunk_raw = malloc(DUMP_CHUNK + FZGX_SH_PAGE - 1);
    if (!hashes || !chunk_raw) {
        free(hashes);
        free(chunk_raw);
        return -1;
    }
    if (prev_path) {
        remove(prev_path);
        rename(path, prev_path); /* fails when there is no earlier file, which is fine */
    }
    FILE *f = fopen(path, "wb");
    if (!f) {
        free(hashes);
        free(chunk_raw);
        return -1;
    }
    const uint32_t head[2] = {FZGX_SH_PAGE, (uint32_t)nregions};
    int ok = fwrite(MAGIC, 8, 1, f) == 1 && fwrite(head, sizeof head, 1, f) == 1;
    for (int i = 0; ok && i < nregions; i++) {
        char name[FZGX_SH_NAME] = {0};
        strncpy(name, regions[i].name, sizeof name - 1);
        const uint64_t nums[2] = {regions[i].bytes, regions[i].file_addr};
        ok = fwrite(name, sizeof name, 1, f) == 1 && fwrite(nums, sizeof nums, 1, f) == 1;
    }
    if (!ok || fflush(f) != 0) {
        fclose(f);
        free(hashes);
        free(chunk_raw);
        return -1;
    }
    memcpy(g_regions, regions, (size_t)nregions * sizeof *regions);
    for (int i = 0; i < nregions; i++) g_regions[i].name[FZGX_SH_NAME - 1] = 0;
    if (nranges) memcpy(g_ranges, ranges, (size_t)nranges * sizeof *ranges);
    g_nregions = nregions;
    g_nranges = nranges;
    g_hashes = hashes;
    g_chunk_raw = chunk_raw;
    g_chunk = (unsigned char *)(((uintptr_t)chunk_raw + FZGX_SH_PAGE - 1) & ~(uintptr_t)(FZGX_SH_PAGE - 1));
    g_pages = pages;
    g_samples = 0;
    g_max_samples = max_samples;
    g_file = f;
    return 0;
}

uint32_t fzgx_sh_sample(uint32_t tick, uint32_t retraces, uint32_t frame, int32_t mode)
{
    if (!g_file || g_samples >= g_max_samples) return 0;
    size_t n = 0;
    for (int r = 0; r < g_nregions; r++) {
        const unsigned char *base = g_regions[r].base;
        const size_t bytes = g_regions[r].bytes;
        for (size_t at = 0; at < bytes; at += FZGX_SH_PAGE) {
            const size_t len = bytes - at < FZGX_SH_PAGE ? bytes - at : FZGX_SH_PAGE;
            g_hashes[n++] = fzgx_sh_hash(base + at, len, g_ranges, g_nranges);
        }
    }
    uint32_t total = fzgx_sh_hash((const unsigned char *)g_hashes, g_pages * sizeof *g_hashes, NULL, 0);
    const uint32_t head[5] = {tick, retraces, frame, (uint32_t)mode, total};
    if (fwrite("SAMP", 4, 1, g_file) != 1 || fwrite(head, sizeof head, 1, g_file) != 1 ||
        fwrite(g_hashes, sizeof *g_hashes, g_pages, g_file) != g_pages || fflush(g_file) != 0) {
        fzgx_sh_stop();
        return 0;
    }
    g_samples++;
    return total;
}

int fzgx_sh_dump(const char *path, const char *prev_path, uint32_t tick)
{
    if (!g_file) return -1;
    if (prev_path) {
        remove(prev_path);
        rename(path, prev_path);
    }
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    int ok = fzgx_sh_dump_file(f, tick) == 0;
    if (fclose(f) != 0) ok = 0;
    return ok ? 0 : -1;
}

int fzgx_sh_dump_file(FILE *f, uint32_t tick)
{
    if (!g_file) return -1;
    const uint32_t head[4] = {tick, (uint32_t)g_nregions, (uint32_t)g_nranges, 0};
    int ok = fwrite(DUMP_MAGIC, 8, 1, f) == 1 && fwrite(head, sizeof head, 1, f) == 1;
    for (int i = 0; ok && i < g_nregions; i++) {
        char name[FZGX_SH_NAME];
        memcpy(name, g_regions[i].name, sizeof name);
        const uint64_t nums[3] = {g_regions[i].bytes, g_regions[i].file_addr, (uint64_t)(uintptr_t)g_regions[i].base};
        ok = fwrite(name, sizeof name, 1, f) == 1 && fwrite(nums, sizeof nums, 1, f) == 1;
    }
    for (int i = 0; ok && i < g_nranges; i++) {
        const uint64_t nums[3] = {g_ranges[i].lo, g_ranges[i].hi, (uint64_t)g_ranges[i].keep_offset};
        ok = fwrite(nums, sizeof nums, 1, f) == 1;
    }
    /* Through the copy buffer, never from the regions: on the Switch the buffer of a write goes to the FS service as
     * it is, and the kernel takes its whole pages away from the process for the call. The image's variables handed
     * over that way made the audio thread fault on its next read of one, and libnx's exception entry fault in turn
     * on __nx_exceptiondump, which lies in the same pages (console, 2026-12-21). */
    for (int i = 0; ok && i < g_nregions; i++) {
        for (size_t at = 0; ok && at < g_regions[i].bytes; at += DUMP_CHUNK) {
            const size_t n = g_regions[i].bytes - at < DUMP_CHUNK ? g_regions[i].bytes - at : DUMP_CHUNK;
            memcpy(g_chunk, g_regions[i].base + at, n);
            ok = fwrite(g_chunk, 1, n, f) == n;
        }
    }
    if (fflush(f) != 0) ok = 0;
    return ok ? 0 : -1;
}

unsigned fzgx_sh_samples(void) { return g_samples; }
int fzgx_sh_active(void) { return g_file != NULL && g_samples < g_max_samples; }
