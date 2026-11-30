/* Host tests for the memory card image (src/platform/card/gcmc.c). */
#include "gcmc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define EQ(a, b) do { long _a = (long)(a), _b = (long)(b); if (_a != _b) { fprintf(stderr, "%s:%d: %s == %ld, expected %ld\n", __FILE__, __LINE__, #a, _a, _b); failures++; } } while (0)

static const uint8_t GAME[4] = { 'G', 'F', 'Z', 'E' };
static const uint8_t MAKER[2] = { '8', 'P' };
static const uint8_t OTHER[4] = { 'G', 'A', 'L', 'E' };

static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }

static void test_format(void)
{
    gcmc mc;
    EQ(gcmc_format(&mc, 16, 0, 0x123456789ull), GCMC_OK);
    EQ(mc.size, 16 * 0x20000);
    EQ(mc.total_blocks, 256);
    EQ(gcmc_check(&mc), GCMC_OK);
    EQ(gcmc_size_mbits(&mc), 16);
    int blocks, files;
    gcmc_free_blocks(&mc, &blocks, &files);
    EQ(blocks, 251);
    EQ(files, 127);
    /* Fixed fields at their documented offsets. */
    EQ(be16(mc.data + 0x22), 16);
    EQ(be16(mc.data + 0x2000 + 0x1FFA), 0);  /* directory copy 0 counter */
    EQ(be16(mc.data + 0x4000 + 0x1FFA), 1);
    EQ(be16(mc.data + 0x6000 + 6), 251);     /* BAT free blocks */
    EQ(be16(mc.data + 0x6000 + 8), 4);       /* last allocated */
    EQ(mc.data[0x2000], 0xFF);               /* empty directory entry */
    EQ(gcmc_format(&mc, 12, 0, 0), GCMC_E_SIZE);
    for (int m = 4; m <= 128; m *= 2) {
        gcmc t;
        EQ(gcmc_format(&t, (uint16_t)m, 0, 1), GCMC_OK);
        EQ(gcmc_check(&t), GCMC_OK);
        gcmc_free(&t);
    }
    gcmc_free(&mc);
}

static void test_files(void)
{
    gcmc mc;
    gcmc_format(&mc, 16, 0, 42);
    int f = gcmc_create(&mc, GAME, MAKER, "f_zero.dat", 3, 1000);
    EQ(f, 0);
    EQ(gcmc_find(&mc, GAME, MAKER, "f_zero.dat"), 0);
    EQ(gcmc_find(&mc, OTHER, MAKER, "f_zero.dat"), GCMC_E_NOFILE);
    EQ(gcmc_create(&mc, GAME, MAKER, "f_zero.dat", 1, 0), GCMC_E_EXIST);
    EQ(gcmc_create(&mc, OTHER, MAKER, "f_zero.dat", 1, 0), 1); /* same name, other game */
    EQ(gcmc_create(&mc, GAME, MAKER, "big", 300, 0), GCMC_E_SPACE);
    EQ(gcmc_create(&mc, GAME, MAKER, "", 1, 0), GCMC_E_NAME);
    EQ(gcmc_create(&mc, GAME, MAKER, "0123456789abcdef0123456789abcdefX", 1, 0), GCMC_E_NAME);
    EQ(gcmc_create(&mc, GAME, MAKER, "0123456789abcdef0123456789abcdef", 1, 0), 2); /* exactly 32 */
    EQ(gcmc_check(&mc), GCMC_OK);

    uint8_t *w = malloc(3 * GCMC_BLOCK_SIZE), *r = malloc(3 * GCMC_BLOCK_SIZE);
    for (uint32_t i = 0; i < 3 * GCMC_BLOCK_SIZE; i++) w[i] = (uint8_t)(i * 7 + (i >> 13));
    EQ(gcmc_write(&mc, f, 0, w, 3 * GCMC_BLOCK_SIZE), GCMC_OK);
    EQ(gcmc_read(&mc, f, 0, r, 3 * GCMC_BLOCK_SIZE), GCMC_OK);
    CHECK(memcmp(w, r, 3 * GCMC_BLOCK_SIZE) == 0);
    EQ(gcmc_read(&mc, f, 0x2200, r, 0x400), GCMC_OK);       /* crosses nothing, mid-block */
    CHECK(memcmp(w + 0x2200, r, 0x400) == 0);
    EQ(gcmc_read(&mc, f, 0x1E00, r, 0x400), GCMC_OK);       /* crosses a block boundary */
    CHECK(memcmp(w + 0x1E00, r, 0x400) == 0);
    EQ(gcmc_write(&mc, f, 0x200, w, GCMC_BLOCK_SIZE), GCMC_E_RANGE);
    EQ(gcmc_read(&mc, f, 0x100, r, 0x200), GCMC_E_RANGE);
    EQ(gcmc_read(&mc, f, 0x4000, r, 0x4000), GCMC_E_RANGE); /* past the end */

    gcmc_entry e;
    EQ(gcmc_get(&mc, f, &e), GCMC_OK);
    EQ(e.block_count, 3);
    EQ(e.mtime, 1000);
    EQ(e.permissions, GCMC_PERM_PUBLIC);
    EQ(e.image_offset, GCMC_NO_ADDR);
    e.banner_format = 2;
    e.icon_format = 0x0002;
    e.anim_speed = 0x0003;
    e.image_offset = 0x40;
    e.comment_offset = 0;
    e.block_count = 99; /* must be ignored */
    EQ(gcmc_set(&mc, f, &e), GCMC_OK);
    gcmc_entry g;
    gcmc_get(&mc, f, &g);
    EQ(g.banner_format, 2);
    EQ(g.image_offset, 0x40);
    EQ(g.block_count, 3);
    EQ(gcmc_check(&mc), GCMC_OK);

    EQ(gcmc_rename(&mc, f, "renamed"), GCMC_OK);
    EQ(gcmc_find(&mc, GAME, MAKER, "renamed"), f);
    EQ(gcmc_find(&mc, GAME, MAKER, "f_zero.dat"), GCMC_E_NOFILE);
    EQ(gcmc_rename(&mc, f, "0123456789abcdef0123456789abcdef"), GCMC_E_EXIST);

    int blocks;
    gcmc_free_blocks(&mc, &blocks, NULL);
    EQ(blocks, 251 - 5);
    EQ(gcmc_delete(&mc, f), GCMC_OK);
    EQ(gcmc_delete(&mc, f), GCMC_E_NOFILE);
    gcmc_free_blocks(&mc, &blocks, NULL);
    EQ(blocks, 251 - 2);
    EQ(gcmc_check(&mc), GCMC_OK);

    /* Fill the card exactly, through the allocator's wrap-around. */
    EQ(gcmc_create(&mc, GAME, MAKER, "fill", 249, 0) >= 0, 1);
    gcmc_free_blocks(&mc, &blocks, NULL);
    EQ(blocks, 0);
    EQ(gcmc_check(&mc), GCMC_OK);
    EQ(gcmc_create(&mc, GAME, MAKER, "one", 1, 0), GCMC_E_SPACE);
    free(w);
    free(r);
    gcmc_free(&mc);
}

static void test_directory_full(void)
{
    gcmc mc;
    gcmc_format(&mc, 128, 0, 1);
    char name[16];
    for (int i = 0; i < GCMC_DIR_ENTRIES; i++) {
        snprintf(name, sizeof name, "f%d", i);
        EQ(gcmc_create(&mc, GAME, MAKER, name, 1, 0), i);
    }
    EQ(gcmc_create(&mc, GAME, MAKER, "extra", 1, 0), GCMC_E_NOENT);
    EQ(gcmc_check(&mc), GCMC_OK);
    gcmc_free(&mc);
}

static void test_save_load_repair(const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s/MemoryCardA.USA.raw", dir);
    remove(path);
    gcmc mc;
    gcmc_format(&mc, 16, 0, 7);
    int f = gcmc_create(&mc, GAME, MAKER, "save", 2, 5);
    uint8_t blk[GCMC_BLOCK_SIZE];
    memset(blk, 0xA5, sizeof blk);
    gcmc_write(&mc, f, GCMC_BLOCK_SIZE, blk, sizeof blk);
    EQ(gcmc_save(&mc, path), GCMC_OK);
    EQ(gcmc_save(&mc, path), GCMC_OK); /* replaces an existing file */

    gcmc back;
    int repaired = -1;
    EQ(gcmc_load(&back, path, &repaired), GCMC_OK);
    EQ(repaired, 0);
    EQ(back.size, mc.size);
    CHECK(memcmp(back.data, mc.data, mc.size) == 0);
    EQ(back.dir_cur, mc.dir_cur);
    EQ(back.bat_cur, mc.bat_cur);
    EQ(gcmc_serial(&back), gcmc_serial(&mc));
    gcmc_free(&back);

    /* Corrupt the current directory copy: the older one is used and the bad one rewritten. */
    uint8_t *img = malloc(mc.size);
    memcpy(img, mc.data, mc.size);
    img[(1u + mc.dir_cur) * GCMC_BLOCK_SIZE + 0x10] ^= 0x01;
    EQ(gcmc_attach(&back, img, mc.size, &repaired), GCMC_OK);
    EQ(repaired, 1);
    /* The older copy predates the create, so the file is gone and its blocks are orphans. */
    EQ(gcmc_find(&back, GAME, MAKER, "save"), GCMC_E_NOFILE);
    EQ(gcmc_check(&back), GCMC_E_BAT);
    EQ(gcmc_repair(&back), 1);
    EQ(gcmc_check(&back), GCMC_OK);
    EQ(gcmc_repair(&back), 0);
    int nb;
    gcmc_free_blocks(&back, &nb, NULL);
    EQ(nb, 251);
    gcmc_free(&back);

    /* Corrupt the stale copy instead: nothing is lost. */
    img = malloc(mc.size);
    memcpy(img, mc.data, mc.size);
    img[(1u + (mc.dir_cur ^ 1u)) * GCMC_BLOCK_SIZE + 0x10] ^= 0x01;
    img[(3u + (mc.bat_cur ^ 1u)) * GCMC_BLOCK_SIZE + 0x20] ^= 0x01;
    EQ(gcmc_attach(&back, img, mc.size, &repaired), GCMC_OK);
    EQ(repaired, 1);
    EQ(gcmc_find(&back, GAME, MAKER, "save"), f);
    EQ(gcmc_check(&back), GCMC_OK);
    gcmc_free(&back);

    /* Both copies bad, header bad, wrong size. */
    img = malloc(mc.size);
    memcpy(img, mc.data, mc.size);
    img[GCMC_BLOCK_SIZE + 1] ^= 1;
    img[2 * GCMC_BLOCK_SIZE + 1] ^= 1;
    EQ(gcmc_attach(&back, img, mc.size, NULL), GCMC_E_DIR);
    img[GCMC_BLOCK_SIZE + 1] ^= 1;
    img[2 * GCMC_BLOCK_SIZE + 1] ^= 1;
    img[0x22] ^= 1;
    EQ(gcmc_attach(&back, img, mc.size, NULL), GCMC_E_HEADER);
    img[0x22] ^= 1;
    EQ(gcmc_attach(&back, img, mc.size - GCMC_BLOCK_SIZE, NULL), GCMC_E_SIZE);
    free(img);

    /* Interrupted save: only path.new is left. */
    char tmp[600];
    snprintf(tmp, sizeof tmp, "%s.new", path);
    EQ(rename(path, tmp), 0);
    EQ(gcmc_load(&back, path, NULL), GCMC_OK);
    EQ(gcmc_find(&back, GAME, MAKER, "save"), f);
    FILE *chk = fopen(path, "rb");
    CHECK(chk != NULL);
    if (chk) fclose(chk);
    gcmc_free(&back);
    gcmc_free(&mc);
}

static void test_counter_wrap(void)
{
    gcmc mc;
    gcmc_format(&mc, 4, 0, 3);
    /* Copy 0 at 0xFFFF and copy 1 at 0x0000: 0x0000 is the newer one. */
    uint8_t *d0 = mc.data + GCMC_BLOCK_SIZE, *d1 = mc.data + 2 * GCMC_BLOCK_SIZE;
    d0[0x1FFA] = 0xFF; d0[0x1FFB] = 0xFF;
    d1[0x1FFA] = 0x00; d1[0x1FFB] = 0x00;
    for (int c = 0; c < 2; c++) {
        uint8_t *d = c ? d1 : d0;
        uint16_t s, i;
        gcmc_checksum(d, 0x1FFC, &s, &i);
        d[0x1FFC] = (uint8_t)(s >> 8); d[0x1FFD] = (uint8_t)s;
        d[0x1FFE] = (uint8_t)(i >> 8); d[0x1FFF] = (uint8_t)i;
    }
    uint8_t *img = mc.data;
    gcmc t;
    EQ(gcmc_attach(&t, img, mc.size, NULL), GCMC_OK);
    EQ(t.dir_cur, 1);
    gcmc_free(&t);
}

static void test_checksum(void)
{
    uint8_t ff[16];
    memset(ff, 0xFF, sizeof ff);
    uint16_t s, i;
    gcmc_checksum(ff, sizeof ff, &s, &i);
    EQ(s, (uint16_t)(8 * 0xFFFF));
    EQ(i, 0);
    uint8_t one[2] = { 0xFF, 0xFF };
    gcmc_checksum(one, 2, &s, &i);
    EQ(s, 0); /* 0xFFFF is folded to 0 */
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    test_checksum();
    test_format();
    test_files();
    test_directory_full();
    test_save_load_repair(dir);
    test_counter_wrap();
    if (failures) {
        fprintf(stderr, "test_memcard: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_memcard: OK\n");
    return 0;
}
