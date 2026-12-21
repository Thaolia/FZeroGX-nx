/* The light checksum (src/launcher/net_sum.c): equal for two runs whose addresses differ, different at
 * the tick whose slice holds a changed byte, and every byte in some slice. */
#include "net_sum.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failed;
#define CHECK(c)                                                    \
    do {                                                            \
        if (!(c)) {                                                 \
            printf("%s:%d: FAILED: %s\n", __FILE__, __LINE__, #c);  \
            g_failed++;                                             \
        }                                                           \
    } while (0)

enum { A_BYTES = 1000 * 8, B_BYTES = 37 * 8, SLICE = 256, PERIOD = (A_BYTES + B_BYTES + SLICE - 1) / SLICE };

typedef struct run {
    unsigned char *a, *b;
    fzgx_ns_block blocks[2];
    fzgx_sh_range ranges[4]; /* its own two, then the peer's two (pair) */
    int nranges;
} run;

static void put(unsigned char *at, uint64_t v) { memcpy(at, &v, 8); }

static void run_make(run *r)
{
    r->a = malloc(A_BYTES);
    r->b = malloc(B_BYTES);
    for (unsigned i = 0; i < A_BYTES; i++) r->a[i] = (unsigned char)(i * 11 + (i >> 7));
    for (unsigned i = 0; i < B_BYTES; i++) r->b[i] = (unsigned char)(i * 5 + 3);
    put(r->a + 0x200, (uint64_t)(uintptr_t)(r->b + 0x48)); /* pointers between the two blocks */
    put(r->b + 0x10, (uint64_t)(uintptr_t)(r->a + 0x1F0));
    r->blocks[0] = (fzgx_ns_block){r->a, A_BYTES};
    r->blocks[1] = (fzgx_ns_block){r->b, B_BYTES};
    r->ranges[0] = (fzgx_sh_range){(uintptr_t)r->a, (uintptr_t)r->a + A_BYTES, 1, 1};
    r->ranges[1] = (fzgx_sh_range){(uintptr_t)r->b, (uintptr_t)r->b + B_BYTES, 1, 2};
    r->nranges = 2;
}

/* What the handshake of two consoles gives each one: the other's ranges, after its own. */
static void pair(run *self, const run *peer)
{
    self->ranges[2] = peer->ranges[0];
    self->ranges[3] = peer->ranges[1];
    self->nranges = 4;
}

/* The checksums of ticks 0 .. n - 1 and the chain after them. */
static uint32_t play(const run *r, uint32_t n, uint32_t *sums, const void *fixed, size_t fixed_bytes)
{
    CHECK(fzgx_ns_init(r->blocks, 2, r->ranges, r->nranges, SLICE) == 0);
    for (uint32_t t = 0; t < n; t++) {
        sums[t] = fzgx_ns_tick(t, fixed, fixed_bytes);
        CHECK(sums[t] != 0);
    }
    return fzgx_ns_chain();
}

int main(void)
{
    static uint32_t sa[3 * PERIOD], sb[3 * PERIOD];
    run a, b;
    run_make(&a);
    run_make(&b);

    /* Before a description, and descriptions that cannot be used. */
    CHECK(fzgx_ns_period() == 0 && fzgx_ns_tick(0, NULL, 0) == 0);
    CHECK(fzgx_ns_init(a.blocks, 0, a.ranges, 2, SLICE) == -1);
    CHECK(fzgx_ns_init(a.blocks, FZGX_NS_BLOCKS + 1, a.ranges, 2, SLICE) == -1);
    CHECK(fzgx_ns_init(a.blocks, 2, a.ranges, 2, 0) == -1);
    CHECK(fzgx_ns_init(a.blocks, 2, a.ranges, 2, SLICE + 4) == -1);
    fzgx_ns_block odd[1] = {{a.a + 4, 64}};
    CHECK(fzgx_ns_init(odd, 1, NULL, 0, SLICE) == -1);
    odd[0] = (fzgx_ns_block){a.a, 61};
    CHECK(fzgx_ns_init(odd, 1, NULL, 0, SLICE) == -1);
    CHECK(fzgx_ns_period() == 0);

    /* Two runs with other addresses: the same checksums, the same chain. */
    uint32_t fixed = 0x1234;
    uint32_t ca = play(&a, 3 * PERIOD, sa, &fixed, sizeof fixed);
    CHECK(fzgx_ns_period() == PERIOD);
    uint32_t cb = play(&b, 3 * PERIOD, sb, &fixed, sizeof fixed);
    CHECK(ca == cb && !memcmp(sa, sb, sizeof sa));
    CHECK(sa[0] == sa[PERIOD] && sa[1] == sa[PERIOD + 1]); /* the memory did not change: a slice hashes alike */
    CHECK(sa[0] != sa[1]);

    /* One changed bit anywhere is seen at the tick of its slice, at every period, and nowhere else; the chain
     * differs from that tick on. Every byte of both blocks is tried at a step that reaches the last slice. */
    for (size_t at = 0; at < A_BYTES + B_BYTES; at += 193) {
        unsigned char *p = at < A_BYTES ? b.a + at : b.b + (at - A_BYTES);
        *p ^= 0x40;
        cb = play(&b, 2 * PERIOD, sb, &fixed, sizeof fixed);
        const uint32_t slice = (uint32_t)(at / SLICE);
        for (uint32_t t = 0; t < 2 * PERIOD; t++) CHECK((sb[t] != sa[t]) == (t % PERIOD == slice));
        *p ^= 0x40;
    }
    cb = play(&b, 3 * PERIOD, sb, &fixed, sizeof fixed);
    CHECK(cb == ca);

    /* The last slice is short (the blocks are not a whole number of slices) and still counts. */
    b.b[B_BYTES - 1] ^= 1;
    play(&b, PERIOD, sb, &fixed, sizeof fixed);
    CHECK(sb[PERIOD - 1] != sa[PERIOD - 1] && sb[PERIOD - 2] == sa[PERIOD - 2]);
    b.b[B_BYTES - 1] ^= 1;

    /* The detector's pieces: each the hash of its bytes with the same ranges, a piece ending where a block ends
     * (slice 31 holds the last 64 bytes of a and the first 192 of b), alike for the two runs, and a changed byte
     * changes its piece only. */
    {
        enum { PIECE = 64, STRADDLE = A_BYTES / SLICE };
        uint32_t pa[8], pb[8];
        CHECK(fzgx_ns_init(a.blocks, 2, a.ranges, a.nranges, SLICE) == 0);
        CHECK(fzgx_ns_pieces(3, PIECE + 4, pa, 8) == -1);
        CHECK(fzgx_ns_pieces(3, PIECE, pa, 8) == SLICE / PIECE);
        for (int k = 0; k < SLICE / PIECE; k++)
            CHECK(pa[k] == fzgx_sh_hash(a.a + 3 * SLICE + k * PIECE, PIECE, a.ranges, a.nranges));
        CHECK(fzgx_ns_pieces(STRADDLE, PIECE, pa, 8) == 4);
        CHECK(pa[0] == fzgx_sh_hash(a.a + STRADDLE * SLICE, A_BYTES - STRADDLE * SLICE, a.ranges, a.nranges));
        CHECK(pa[1] == fzgx_sh_hash(a.b, PIECE, a.ranges, a.nranges));
        CHECK(fzgx_ns_pieces(STRADDLE, PIECE, pa, 2) == 2);
        CHECK(fzgx_ns_pieces(0x200 / SLICE, PIECE, pa, 8) == SLICE / PIECE);
        CHECK(fzgx_ns_init(b.blocks, 2, b.ranges, b.nranges, SLICE) == 0);
        CHECK(fzgx_ns_pieces(0x200 / SLICE, PIECE, pb, 8) == SLICE / PIECE);
        CHECK(!memcmp(pa, pb, sizeof(uint32_t) * (SLICE / PIECE))); /* the pointer at 0x200 hashes alike */
        b.a[0x200 + PIECE + 5] ^= 1;
        CHECK(fzgx_ns_pieces(0x200 / SLICE, PIECE, pb, 8) == SLICE / PIECE);
        CHECK(pb[0] == pa[0] && pb[1] != pa[1] && pb[2] == pa[2] && pb[3] == pa[3]);
        b.a[0x200 + PIECE + 5] ^= 1;
    }

    /* The bytes passed whole change the checksum of the very tick. */
    CHECK(fzgx_ns_init(b.blocks, 2, b.ranges, 2, SLICE) == 0);
    CHECK(fzgx_ns_tick(0, &fixed, sizeof fixed) == sa[0]);
    fixed ^= 1;
    CHECK(fzgx_ns_tick(1, &fixed, sizeof fixed) != sa[1]);
    CHECK(fzgx_ns_chain() != 0);
    CHECK(fzgx_ns_tick(2, NULL, 0) != sa[2]);

    /* A pointer to another place is a difference; the same place in the other run is not. */
    put(b.a + 0x200, (uint64_t)(uintptr_t)(b.b + 0x50));
    play(&b, PERIOD, sb, &fixed, sizeof fixed);
    fixed ^= 1;
    play(&b, PERIOD, sb, &fixed, sizeof fixed);
    CHECK(sb[0x200 / SLICE] != sa[0x200 / SLICE]);
    put(b.a + 0x200, (uint64_t)(uintptr_t)(b.b + 0x48));
    fixed ^= 1;

    /* A pointer stored 4 bytes off an 8-byte boundary (a packed structure of the game) is hashed by what it
     * points to, as an aligned one. */
    unsigned char save_a[12], save_b[12];
    memcpy(save_a, a.a + 0x2FC, 12);
    memcpy(save_b, b.a + 0x2FC, 12);
    put(a.a + 0x304, (uint64_t)(uintptr_t)(a.b + 0x20));
    put(b.a + 0x304, (uint64_t)(uintptr_t)(b.b + 0x20));
    ca = play(&a, PERIOD, sa, &fixed, sizeof fixed);
    cb = play(&b, PERIOD, sb, &fixed, sizeof fixed);
    CHECK(ca == cb);
    put(b.a + 0x304, (uint64_t)(uintptr_t)(b.b + 0x28));
    play(&b, PERIOD, sb, &fixed, sizeof fixed);
    CHECK(sb[0x304 / SLICE] != sa[0x304 / SLICE]); /* and pointing elsewhere is still a difference */
    memcpy(a.a + 0x2FC, save_a, 12);
    memcpy(b.a + 0x2FC, save_b, 12);

    /* Data that one console's ranges would take for a pointer and the other's would not: each console checks the
     * other's ranges too, so both hash it alike. Here the same 8 bytes, an address inside run b's second block,
     * sit in both runs' memory. */
    const uint64_t looks_like_b = (uint64_t)(uintptr_t)(b.b + 0x30);
    put(a.a + 0x408, looks_like_b);
    put(b.a + 0x408, looks_like_b);
    pair(&a, &b);
    pair(&b, &a);
    ca = play(&a, PERIOD, sa, &fixed, sizeof fixed);
    cb = play(&b, PERIOD, sb, &fixed, sizeof fixed);
    CHECK(ca == cb && sa[0x408 / SLICE] == sb[0x408 / SLICE]);
    /* The real pointers between the blocks still hash alike once paired, and a changed one still shows. */
    put(b.a + 0x200, (uint64_t)(uintptr_t)(b.b + 0x50));
    play(&b, PERIOD, sb, &fixed, sizeof fixed);
    CHECK(sb[0x200 / SLICE] != sa[0x200 / SLICE]);

    free(a.a);
    free(a.b);
    free(b.a);
    free(b.b);
    if (g_failed) {
        printf("test_net_sum: %d FAILED\n", g_failed);
        return 1;
    }
    printf("test_net_sum: OK\n");
    return 0;
}
