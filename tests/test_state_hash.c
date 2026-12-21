/* The determinism test's page hashes (src/launcher/state_hash.c): pointers that move from one run to
 * the next must not change a hash, anything else must, and the file must hold what the reader expects. */
#define _GNU_SOURCE /* fopencookie */
#include "state_hash.h"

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

enum { ARENA = 4 * FZGX_SH_PAGE };

/* A small "run": an arena that holds a pointer to itself, one to the host heap and one to the image, plus
 * plain data. Two runs differ by every address, never by what the pointers mean. */
typedef struct run {
    unsigned char *arena, *heap, *image;
    fzgx_sh_range ranges[3];
} run;

static void put(unsigned char *at, uint64_t v) { memcpy(at, &v, 8); }

static void run_make(run *r, size_t heap_offset)
{
    r->arena = malloc(ARENA);
    r->heap = malloc(1024);
    r->image = malloc(1024);
    memset(r->arena, 0, ARENA);
    for (unsigned i = 0; i < ARENA; i++) r->arena[i] = (unsigned char)(i * 7 + (i >> 8));
    put(r->arena + 0x40, (uint64_t)(uintptr_t)(r->arena + 0x1238));           /* into the arena */
    put(r->arena + 0x1008, (uint64_t)(uintptr_t)(r->heap + heap_offset));     /* into the host heap */
    put(r->arena + 0x2010, (uint64_t)(uintptr_t)(r->image + 0x200));          /* into the image */
    r->ranges[0] = (fzgx_sh_range){(uintptr_t)r->arena, (uintptr_t)r->arena + ARENA, 1, 1};
    r->ranges[1] = (fzgx_sh_range){(uintptr_t)r->heap, (uintptr_t)r->heap + 1024, 0, 2};
    r->ranges[2] = (fzgx_sh_range){(uintptr_t)r->image, (uintptr_t)r->image + 1024, 1, 3};
}

static void run_free(run *r)
{
    free(r->arena);
    free(r->heap);
    free(r->image);
}

static uint32_t run_hash(const run *r) { return fzgx_sh_hash(r->arena, ARENA, r->ranges, 3); }

static void test_hash(void)
{
    run a, b;
    run_make(&a, 0x10);
    run_make(&b, 0x380); /* the host heap's layout is not the same in both runs */
    CHECK(a.arena != b.arena);
    /* The raw bytes differ (three pointers), the hashes do not. */
    CHECK(memcmp(a.arena, b.arena, ARENA) != 0);
    CHECK(fzgx_sh_hash(a.arena, ARENA, NULL, 0) != fzgx_sh_hash(b.arena, ARENA, NULL, 0));
    CHECK(run_hash(&a) == run_hash(&b));
    CHECK(run_hash(&a) != 0);

    /* A pointer to another place in the arena or in the image is a difference. */
    put(b.arena + 0x40, (uint64_t)(uintptr_t)(b.arena + 0x1240));
    CHECK(run_hash(&a) != run_hash(&b));
    put(b.arena + 0x40, (uint64_t)(uintptr_t)(b.arena + 0x1238));
    CHECK(run_hash(&a) == run_hash(&b));
    put(b.arena + 0x2010, (uint64_t)(uintptr_t)(b.image + 0x208));
    CHECK(run_hash(&a) != run_hash(&b));
    put(b.arena + 0x2010, (uint64_t)(uintptr_t)(b.image + 0x200));
    CHECK(run_hash(&a) == run_hash(&b));

    /* A pointer that becomes plain data, and the reverse, are differences; so is one changed bit anywhere. */
    put(b.arena + 0x1008, 0);
    CHECK(run_hash(&a) != run_hash(&b));
    put(b.arena + 0x1008, (uint64_t)(uintptr_t)b.heap);
    CHECK(run_hash(&a) == run_hash(&b));
    b.arena[ARENA - 1] ^= 0x10;
    CHECK(run_hash(&a) != run_hash(&b));
    b.arena[ARENA - 1] ^= 0x10;
    b.arena[0x3000] ^= 1;
    CHECK(run_hash(&a) != run_hash(&b));
    b.arena[0x3000] ^= 1;

    /* The end of a range is not in it: that word is hashed as the number it is. */
    put(a.arena + 0x48, (uint64_t)(uintptr_t)a.arena + ARENA);
    put(b.arena + 0x48, (uint64_t)(uintptr_t)b.arena + ARENA);
    CHECK(run_hash(&a) != run_hash(&b));
    put(a.arena + 0x48, 5);
    put(b.arena + 0x48, 5);
    CHECK(run_hash(&a) == run_hash(&b));

    /* A length that is not a multiple of 8: the last bytes count. */
    unsigned char tail[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    uint32_t h13 = fzgx_sh_hash(tail, 13, NULL, 0);
    tail[12] ^= 1;
    CHECK(fzgx_sh_hash(tail, 13, NULL, 0) != h13);
    tail[12] ^= 1;
    tail[13] ^= 1; /* past the length */
    CHECK(fzgx_sh_hash(tail, 13, NULL, 0) == h13);

    run_free(&a);
    run_free(&b);
}

static uint32_t rd32(FILE *f)
{
    uint32_t v = 0;
    CHECK(fread(&v, 4, 1, f) == 1);
    return v;
}

static uint64_t rd64(FILE *f)
{
    uint64_t v = 0;
    CHECK(fread(&v, 8, 1, f) == 1);
    return v;
}

/* The ranges of the fourth console against Ryujinx run (2026-12-21): that launch put the console's heap over Ryujinx's
 * arena. Each machine passes its own ranges, then the peer's, as game_run.c does. */
static void test_overlap(void)
{
    const fzgx_sh_range console[6] = {
        {0x1c409de40, 0x1c609de40, 1, 1}, {0xc08ab0000, 0xc0ab28078, 1, 2}, {0x1c4082000, 0x289000000, 0, 3},
        {0x20001be40, 0x20201be40, 1, 1}, {0x8500000, 0xa578078, 1, 2},       {0x200000000, 0x2cb000000, 0, 3},
    };
    const fzgx_sh_range ryujinx[6] = {
        {0x20001be40, 0x20201be40, 1, 1}, {0x8500000, 0xa578078, 1, 2},       {0x200000000, 0x2cb000000, 0, 3},
        {0x1c409de40, 0x1c609de40, 1, 1}, {0xc08ab0000, 0xc0ab28078, 1, 2}, {0x1c4082000, 0x289000000, 0, 3},
    };
    unsigned char a[64] = {0}, b[64] = {0};
    /* The same plain data on both: two u32s that read as a value in the console's heap and in Ryujinx's arena. */
    put(a + 0, 0x20060c000);
    put(b + 0, 0x20060c000);
    /* A pointer into each machine's own arena, at the same offset (the console's arena lies in its heap too). */
    put(a + 8, 0x1c409de40 + 0x1238);
    put(b + 8, 0x20001be40 + 0x1238);
    /* Into each one's own image, at the same offset. */
    put(a + 16, 0xc08ab0000 + 0x4410);
    put(b + 16, 0x8500000 + 0x4410);
    /* Into each one's own heap, anywhere. */
    put(a + 24, 0x1d0000000);
    put(b + 24, 0x210000040);
    CHECK(fzgx_sh_hash(a, sizeof a, console, 6) == fzgx_sh_hash(b, sizeof b, ryujinx, 6));
    /* The arena offset still counts. */
    put(b + 8, 0x20001be40 + 0x1240);
    CHECK(fzgx_sh_hash(a, sizeof a, console, 6) != fzgx_sh_hash(b, sizeof b, ryujinx, 6));
}

/* A stream that records what reaches its write call. Unbuffered, so stdio hands it the caller's own pointers: on the
 * Switch, libnx's fsdev passes them on to the FS service, and the kernel takes the whole pages of an IPC buffer away
 * from the process until the call returns, so any other thread that touches a variable there faults. */
typedef struct sink {
    const unsigned char *lo[FZGX_SH_REGIONS], *hi[FZGX_SH_REGIONS];
    int nregions, region_pointers;
    unsigned char *bytes;
    size_t n, cap;
} sink;

static ssize_t sink_write(void *c, const char *buf, size_t size)
{
    sink *s = c;
    const unsigned char *p = (const unsigned char *)buf;
    for (int i = 0; i < s->nregions; i++)
        if (p < s->hi[i] && p + size > s->lo[i]) s->region_pointers++;
    if (s->n + size > s->cap) return -1;
    memcpy(s->bytes + s->n, buf, size);
    s->n += size;
    return (ssize_t)size;
}

/* The dump hands the FS copies of the regions, never the regions' own memory. */
static void test_dump_copies(const fzgx_sh_region *regions, int nregions, const char *file_dump)
{
    sink s = {.nregions = nregions, .cap = 1 << 20};
    for (int i = 0; i < nregions; i++) {
        s.lo[i] = regions[i].base;
        s.hi[i] = regions[i].base + regions[i].bytes;
    }
    s.bytes = malloc(s.cap);
    FILE *f = fopencookie(&s, "wb", (cookie_io_functions_t){.write = sink_write});
    CHECK(f != NULL);
    if (!f || !s.bytes) return;
    setvbuf(f, NULL, _IONBF, 0);
    CHECK(fzgx_sh_dump_file(f, 60) == 0);
    fclose(f);
    CHECK(s.region_pointers == 0);
    /* The same bytes as the file dump of the same tick. */
    FILE *g = fopen(file_dump, "rb");
    CHECK(g != NULL);
    if (g) {
        unsigned char *want = malloc(s.cap);
        const size_t n = want ? fread(want, 1, s.cap, g) : 0;
        CHECK(n == s.n && n > 0 && !memcmp(want, s.bytes, n));
        free(want);
        fclose(g);
    }
    free(s.bytes);
}

/* A region larger than the copy buffer goes out whole, in order, still without its own pointers. */
static void test_dump_chunks(const char *dir)
{
    enum { BIG = 600 * 1024 + 24 };
    char path[512];
    snprintf(path, sizeof path, "%s/state_hash_big.bin", dir);
    unsigned char *big = malloc(BIG);
    if (!big) return;
    for (unsigned i = 0; i < BIG; i++) big[i] = (unsigned char)(i * 13 + (i >> 11));
    fzgx_sh_region region = {"big", big, BIG, 0};
    CHECK(fzgx_sh_start(path, NULL, &region, 1, NULL, 0, 1) == 0);
    sink s = {.nregions = 1, .lo = {big}, .hi = {big + BIG}, .cap = 1 << 20};
    s.bytes = malloc(s.cap);
    FILE *f = s.bytes ? fopencookie(&s, "wb", (cookie_io_functions_t){.write = sink_write}) : NULL;
    CHECK(f != NULL);
    if (f) {
        setvbuf(f, NULL, _IONBF, 0);
        CHECK(fzgx_sh_dump_file(f, 7) == 0);
        fclose(f);
        const size_t head = 8 + 16 + FZGX_SH_NAME + 24;
        CHECK(s.region_pointers == 0);
        CHECK(s.n == head + BIG && !memcmp(s.bytes + head, big, BIG));
    }
    fzgx_sh_stop();
    remove(path);
    free(s.bytes);
    free(big);
}

static void test_record(const char *dir)
{
    char path[512], prev[512];
    snprintf(path, sizeof path, "%s/state_hash.bin", dir);
    snprintf(prev, sizeof prev, "%s/state_hash.prev.bin", dir);
    remove(path);
    remove(prev);

    run a;
    run_make(&a, 0);
    static unsigned char globals[FZGX_SH_PAGE + 100] __attribute__((aligned(8)));
    memset(globals, 0x5A, sizeof globals);
    fzgx_sh_region regions[2] = {{"arena", a.arena, ARENA, 0}, {"image", globals, sizeof globals, 0x562000}};

    /* Descriptions that cannot be recorded. */
    CHECK(fzgx_sh_start(path, prev, regions, 0, a.ranges, 3, 4) == -1);
    CHECK(fzgx_sh_start(path, prev, regions, FZGX_SH_REGIONS + 1, a.ranges, 3, 4) == -1);
    fzgx_sh_region odd = {"odd", a.arena + 4, 64, 0};
    CHECK(fzgx_sh_start(path, prev, &odd, 1, a.ranges, 3, 4) == -1);
    CHECK(!fzgx_sh_active());
    CHECK(fzgx_sh_sample(1, 1, 1, 0) == 0);
    char dump[512], dump_prev[512];
    snprintf(dump, sizeof dump, "%s/state_dump.bin", dir);
    snprintf(dump_prev, sizeof dump_prev, "%s/state_dump.prev.bin", dir);
    remove(dump);
    remove(dump_prev);
    CHECK(fzgx_sh_dump(dump, dump_prev, 1) == -1); /* no recording */

    CHECK(fzgx_sh_start(path, prev, regions, 2, a.ranges, 3, 2) == 0);
    CHECK(fzgx_sh_active());
    uint32_t t1 = fzgx_sh_sample(60, 61, 59, 12);
    CHECK(t1 != 0);
    CHECK(fzgx_sh_dump(dump, dump_prev, 60) == 0);
    test_dump_copies(regions, 2, dump);
    globals[FZGX_SH_PAGE + 99] ^= 1; /* the last byte of the last, short, page */
    uint32_t t2 = fzgx_sh_sample(120, 125, 118, -3);
    CHECK(fzgx_sh_dump(dump, dump_prev, 120) == 0);
    CHECK(t2 != 0 && t2 != t1);
    CHECK(fzgx_sh_samples() == 2);
    CHECK(!fzgx_sh_active()); /* the limit of 2 */
    CHECK(fzgx_sh_sample(180, 185, 178, 0) == 0);
    fzgx_sh_stop();

    FILE *f = fopen(path, "rb");
    CHECK(f != NULL);
    if (f) {
        char magic[9] = {0}, name[FZGX_SH_NAME];
        CHECK(fread(magic, 8, 1, f) == 1 && !strcmp(magic, "FZSH0001"));
        CHECK(rd32(f) == FZGX_SH_PAGE);
        CHECK(rd32(f) == 2);
        CHECK(fread(name, sizeof name, 1, f) == 1 && !strcmp(name, "arena"));
        CHECK(rd64(f) == ARENA);
        CHECK(rd64(f) == 0);
        CHECK(fread(name, sizeof name, 1, f) == 1 && !strcmp(name, "image"));
        CHECK(rd64(f) == sizeof globals);
        CHECK(rd64(f) == 0x562000);
        uint32_t s1[6], s2[6];
        for (int s = 0; s < 2; s++) {
            uint32_t *h = s ? s2 : s1;
            char tag[5] = {0};
            CHECK(fread(tag, 4, 1, f) == 1 && !strcmp(tag, "SAMP"));
            CHECK(rd32(f) == (s ? 120u : 60u));
            CHECK(rd32(f) == (s ? 125u : 61u));
            CHECK(rd32(f) == (s ? 118u : 59u));
            CHECK((int32_t)rd32(f) == (s ? -3 : 12));
            CHECK(rd32(f) == (s ? t2 : t1));
            for (int i = 0; i < 6; i++) h[i] = rd32(f); /* 4 arena pages, 2 image pages */
        }
        CHECK(fgetc(f) == EOF);
        fclose(f);
        for (int i = 0; i < 4; i++) CHECK(s1[i] != 0 && s2[i] == s1[i]);
        CHECK(s1[0] == fzgx_sh_hash(a.arena, FZGX_SH_PAGE, a.ranges, 3));
        CHECK(s1[1] == fzgx_sh_hash(a.arena + FZGX_SH_PAGE, FZGX_SH_PAGE, a.ranges, 3));
        CHECK(s2[4] == s1[4]);  /* the image's first page did not change */
        CHECK(s2[5] != s1[5]);  /* its short last page did */
    }

    /* The dump: the description with the addresses, then the bytes; the first dump kept as the previous file. */
    f = fopen(dump, "rb");
    CHECK(f != NULL);
    if (f) {
        char magic[9] = {0}, name[FZGX_SH_NAME];
        CHECK(fread(magic, 8, 1, f) == 1 && !strcmp(magic, "FZSD0001"));
        CHECK(rd32(f) == 120);
        CHECK(rd32(f) == 2);
        CHECK(rd32(f) == 3);
        CHECK(rd32(f) == 0);
        CHECK(fread(name, sizeof name, 1, f) == 1 && !strcmp(name, "arena"));
        CHECK(rd64(f) == ARENA);
        CHECK(rd64(f) == 0);
        CHECK(rd64(f) == (uint64_t)(uintptr_t)a.arena);
        CHECK(fread(name, sizeof name, 1, f) == 1 && !strcmp(name, "image"));
        CHECK(rd64(f) == sizeof globals);
        CHECK(rd64(f) == 0x562000);
        CHECK(rd64(f) == (uint64_t)(uintptr_t)globals);
        for (int i = 0; i < 3; i++) {
            CHECK(rd64(f) == a.ranges[i].lo);
            CHECK(rd64(f) == a.ranges[i].hi);
            CHECK(rd64(f) == (uint64_t)a.ranges[i].keep_offset);
        }
        static unsigned char back[ARENA];
        CHECK(fread(back, 1, ARENA, f) == ARENA && !memcmp(back, a.arena, ARENA));
        CHECK(fread(back, 1, sizeof globals, f) == sizeof globals && !memcmp(back, globals, sizeof globals));
        CHECK(fgetc(f) == EOF);
        fclose(f);
    }
    f = fopen(dump_prev, "rb");
    CHECK(f != NULL);
    if (f) {
        char magic[9] = {0};
        CHECK(fread(magic, 8, 1, f) == 1 && !strcmp(magic, "FZSD0001"));
        CHECK(rd32(f) == 60);
        fclose(f);
    }
    remove(dump);
    remove(dump_prev);

    /* A second recording keeps the first as the previous file. */
    CHECK(fzgx_sh_start(path, prev, regions, 1, NULL, 0, 1) == 0);
    fzgx_sh_stop();
    f = fopen(prev, "rb");
    CHECK(f != NULL);
    if (f) {
        fseek(f, 0, SEEK_END);
        CHECK(ftell(f) == 8 + 8 + 2 * 32 + 2 * (24 + 6 * 4));
        fclose(f);
    }
    f = fopen(path, "rb");
    CHECK(f != NULL);
    if (f) {
        fseek(f, 0, SEEK_END);
        CHECK(ftell(f) == 8 + 8 + 32);
        fclose(f);
    }
    remove(path);
    remove(prev);
    run_free(&a);
}

int main(int argc, char **argv)
{
    test_hash();
    test_overlap();
    test_record(argc > 1 ? argv[1] : ".");
    test_dump_chunks(argc > 1 ? argv[1] : ".");
    if (g_failed) {
        printf("test_state_hash: %d FAILED\n", g_failed);
        return 1;
    }
    printf("test_state_hash: OK\n");
    return 0;
}
