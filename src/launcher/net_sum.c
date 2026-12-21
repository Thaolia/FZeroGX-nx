#include "net_sum.h"

#include <string.h>

static fzgx_ns_block g_blocks[FZGX_NS_BLOCKS];
static fzgx_sh_range g_ranges[FZGX_SH_RANGES];
static int g_nblocks, g_nranges;
static size_t g_slice;
static uint32_t g_period, g_chain;

int fzgx_ns_init(const fzgx_ns_block *blocks, int nblocks, const fzgx_sh_range *ranges, int nranges, size_t slice_bytes)
{
    g_period = 0;
    if (nblocks < 1 || nblocks > FZGX_NS_BLOCKS || nranges < 0 || nranges > FZGX_SH_RANGES || !slice_bytes || slice_bytes % 8) return -1;
    size_t total = 0;
    for (int i = 0; i < nblocks; i++) {
        if ((uintptr_t)blocks[i].base % 8 || !blocks[i].bytes || blocks[i].bytes % 8) return -1; /* a slice must start on a word */
        total += blocks[i].bytes;
    }
    memcpy(g_blocks, blocks, (size_t)nblocks * sizeof *blocks);
    if (nranges) memcpy(g_ranges, ranges, (size_t)nranges * sizeof *ranges);
    g_nblocks = nblocks;
    g_nranges = nranges;
    g_slice = slice_bytes;
    g_chain = 0x811C9DC5u;
    g_period = (uint32_t)((total + slice_bytes - 1) / slice_bytes);
    return 0;
}

uint32_t fzgx_ns_period(void) { return g_period; }

static uint32_t fold(uint32_t acc, uint32_t v)
{
    uint64_t h = ((uint64_t)acc << 32 | v) * 0x9E3779B97F4A7C15ull;
    return (uint32_t)(h ^ h >> 32);
}

uint32_t fzgx_ns_tick(uint32_t tick, const void *fixed, size_t fixed_bytes)
{
    if (!g_period) return 0;
    uint32_t sum = fixed_bytes ? fzgx_sh_hash(fixed, fixed_bytes, NULL, 0) : 1;
    /* The slice is a run of bytes of the blocks laid end to end; it may straddle two of them. */
    size_t at = (size_t)(tick % g_period) * g_slice, left = g_slice;
    for (int i = 0; i < g_nblocks && left; i++) {
        if (at >= g_blocks[i].bytes) {
            at -= g_blocks[i].bytes;
            continue;
        }
        const size_t n = g_blocks[i].bytes - at < left ? g_blocks[i].bytes - at : left;
        sum = fold(sum, fzgx_sh_hash(g_blocks[i].base + at, n, g_ranges, g_nranges));
        left -= n;
        at = 0;
    }
    if (!sum) sum = 1;
    g_chain = fold(g_chain, sum);
    return sum;
}

uint32_t fzgx_ns_chain(void) { return g_chain; }

int fzgx_ns_pieces(uint32_t tick, size_t piece_bytes, uint32_t *hashes, int max)
{
    if (!g_period || !piece_bytes || piece_bytes % 8 || g_slice % piece_bytes || max < 0) return -1;
    /* The same walk as fzgx_ns_tick; a piece also ends where its block ends. */
    size_t at = (size_t)(tick % g_period) * g_slice, left = g_slice;
    int count = 0;
    for (int i = 0; i < g_nblocks && left && count < max; i++) {
        if (at >= g_blocks[i].bytes) {
            at -= g_blocks[i].bytes;
            continue;
        }
        size_t n = g_blocks[i].bytes - at < left ? g_blocks[i].bytes - at : left;
        left -= n;
        for (const uint8_t *p = g_blocks[i].base + at; n && count < max; count++) {
            const size_t k = n < piece_bytes ? n : piece_bytes;
            hashes[count] = fzgx_sh_hash(p, k, g_ranges, g_nranges);
            p += k;
            n -= k;
        }
        at = 0;
    }
    return count;
}
