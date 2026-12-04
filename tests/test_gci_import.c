/* Host tests for the .gci importer (src/tools/gci_import.c, its main left out). */
#define GCI_IMPORT_TEST
#include "../src/tools/gci_import.c"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define EQ(a, b) do { long _a = (long)(a), _b = (long)(b); if (_a != _b) { fprintf(stderr, "%s:%d: %s == %ld, expected %ld\n", __FILE__, __LINE__, #a, _a, _b); failures++; } } while (0)


/* A save like F-Zero GX's: 4 blocks, banner, icon format, comment, copy counter 0. */
static uint8_t *make_gci(unsigned blocks, uint8_t fill, size_t *len)
{
    *len = GCI_ENTRY_SIZE + (size_t)blocks * GCMC_BLOCK_SIZE;
    uint8_t *g = malloc(*len);
    memset(g, fill, *len);
    memset(g, 0xFF, 0x40);
    memcpy(g, "GFZE8P", 6);
    g[6] = 0xFF;
    g[7] = 0x02;
    memset(g + 8, 0, 32);
    memcpy(g + 8, "f_zero.dat", 10);
    put32(g + 0x28, 0x1C7F7792);
    put32(g + 0x2C, 0x60);
    put16(g + 0x30, 2);
    put16(g + 0x32, 3);
    g[0x34] = 0x1C;
    g[0x35] = 0;
    put16(g + 0x36, 0x8F); /* first block in the source card: not used */
    put16(g + 0x38, blocks);
    put16(g + 0x3A, 0xFFFF);
    put32(g + 0x3C, 4);
    return g;
}

static void test_import(void)
{
    gcmc mc;
    EQ(gcmc_format(&mc, 16, 0, 1), GCMC_OK);
    size_t len;
    uint8_t *g = make_gci(4, 0xA5, &len);
    EQ(len, 32832);
    EQ(gci_import(&mc, g, len, 0), GCMC_OK);

    int file = gcmc_find(&mc, (const uint8_t *)"GFZE", (const uint8_t *)"8P", "f_zero.dat");
    CHECK(file >= 0);
    gcmc_entry e;
    EQ(gcmc_get(&mc, file, &e), GCMC_OK);
    EQ(e.block_count, 4);
    EQ(e.mtime, 0x1C7F7792u);
    EQ(e.image_offset, 0x60);
    EQ(e.icon_format, 2);
    EQ(e.anim_speed, 3);
    EQ(e.permissions, 0x1C);
    EQ(e.comment_offset, 4);
    EQ(e.banner_format, 0x02);
    CHECK(e.first_block >= GCMC_SYSTEM_BLOCKS);

    uint8_t *back = malloc(4 * GCMC_BLOCK_SIZE);
    EQ(gcmc_read(&mc, file, 0, back, 4 * GCMC_BLOCK_SIZE), GCMC_OK);
    CHECK(memcmp(back, g + GCI_ENTRY_SIZE, 4 * GCMC_BLOCK_SIZE) == 0);
    int blocks, files;
    gcmc_free_blocks(&mc, &blocks, &files);
    EQ(blocks, 247);
    EQ(files, 126);

    EQ(gci_import(&mc, g, len, 0), GCMC_E_EXIST); /* already there: the card is left alone */
    gcmc_free_blocks(&mc, &blocks, &files);
    EQ(blocks, 247);

    memset(g + GCI_ENTRY_SIZE, 0x5A, 4 * GCMC_BLOCK_SIZE);
    EQ(gci_import(&mc, g, len, 1), GCMC_OK); /* replaced by the new data */
    gcmc_free_blocks(&mc, &blocks, &files);
    EQ(blocks, 247);
    EQ(files, 126);
    file = gcmc_find(&mc, (const uint8_t *)"GFZE", (const uint8_t *)"8P", "f_zero.dat");
    EQ(gcmc_read(&mc, file, 0, back, 4 * GCMC_BLOCK_SIZE), GCMC_OK);
    CHECK(back[0] == 0x5A && back[4 * GCMC_BLOCK_SIZE - 1] == 0x5A);
    EQ(gcmc_check(&mc), GCMC_OK);

    /* export gives the .gci back: same entry fields, same data (the first block is the card's own) */
    size_t olen = 0;
    uint8_t *out = gci_export(&mc, "f_zero.dat", &olen);
    CHECK(out != NULL);
    EQ(olen, len);
    CHECK(memcmp(out, g, 0x36) == 0);
    CHECK(memcmp(out + 0x38, g + 0x38, 8) == 0);
    CHECK(memcmp(out + GCI_ENTRY_SIZE, g + GCI_ENTRY_SIZE, 4 * GCMC_BLOCK_SIZE) == 0);
    CHECK(gci_export(&mc, "nothing.dat", &olen) == NULL);
    free(out);
    free(back);
    free(g);
    gcmc_free(&mc);
}

static void test_refused(void)
{
    gcmc mc;
    EQ(gcmc_format(&mc, 4, 0, 1), GCMC_OK); /* 59 user blocks */
    size_t len;
    uint8_t *g = make_gci(4, 1, &len);
    EQ(gci_import(&mc, g, len - 1, 0), GCI_E_FORMAT);          /* truncated */
    EQ(gci_import(&mc, g, GCI_ENTRY_SIZE - 1, 0), GCI_E_FORMAT); /* shorter than the entry */
    put16(g + 0x38, 0);
    EQ(gci_import(&mc, g, len, 0), GCI_E_FORMAT);              /* no block */
    put16(g + 0x38, 5);
    EQ(gci_import(&mc, g, len, 0), GCI_E_FORMAT);              /* the size does not match the block count */
    free(g);

    g = make_gci(60, 2, &len); /* one block more than the card has */
    EQ(gci_import(&mc, g, len, 0), GCMC_E_SPACE);
    EQ(gcmc_check(&mc), GCMC_OK);
    int blocks, files;
    gcmc_free_blocks(&mc, &blocks, &files);
    EQ(blocks, 59);
    free(g);
    gcmc_free(&mc);
}

static void test_serial(void)
{
    gcmc mc;
    EQ(gcmc_format(&mc, 16, 0, 7), GCMC_OK);
    uint64_t other = gcmc_serial(&mc);
    CHECK(other != 0x89166863C2BA136Dull);
    uint8_t before[0x20];
    memcpy(before, mc.data + 8, 0x18);
    EQ(set_serial(&mc, 0x89166863C2BA136Dull), GCMC_OK);
    CHECK(gcmc_serial(&mc) == 0x89166863C2BA136Dull);
    CHECK(memcmp(before, mc.data + 8, 0x18) == 0); /* only the first word moved */
    EQ(gcmc_check(&mc), GCMC_OK);
    /* the serial survives a save and a reload: the header checksum is right */
    EQ(gcmc_save(&mc, "/tmp/test_gci_serial.raw"), GCMC_OK);
    gcmc re;
    EQ(gcmc_load(&re, "/tmp/test_gci_serial.raw", NULL), GCMC_OK);
    CHECK(gcmc_serial(&re) == 0x89166863C2BA136Dull);
    gcmc_free(&re);
    remove("/tmp/test_gci_serial.raw");
    gcmc_free(&mc);
}

int main(void)
{
    test_serial();
    test_import();
    test_refused();
    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    puts("test_gci_import: all passed");
    return 0;
}
