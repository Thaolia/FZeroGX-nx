/*
 * gci_import: puts a .gci save file (one file of a GameCube memory card, as Dolphin and card dumpers
 * export it) into a memory card image in the raw format the port stores as MemoryCardA.<region>.raw.
 *
 *   gci_import --list card.raw
 *   gci_import --export card.raw NAME out.gci
 *   gci_import card.raw save.gci [--replace] [--create MBITS] [--serial HEX16]
 *
 * A .gci is the 0x40-byte directory entry followed by the file's blocks of 0x2000 bytes. The import
 * keeps every field of the entry (name, game and maker codes, time, icon and comment offsets,
 * permissions, copy counter) and takes new blocks from the card like the SDK does. The card is
 * written back only when it still passes the full consistency check.
 *
 * Some games (F-ZERO GX among them) store the serial number of the card a save was written on and
 * judge the save corrupted on a card with another one. --serial HEX16 gives the card that number:
 * the SDK's serial is the XOR of the four big-endian 64-bit words of the card header (0x00-0x1F), so
 * the first word (the flash ID bytes) is rewritten to make the XOR come out as asked, and the header
 * checksum is recomputed. Nothing else on the card changes.
 */
#include "gcmc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GCI_ENTRY_SIZE 0x40u
#define HDR_CHECKSUM   0x1FCu /* header checksum pair, over 0x0000-0x01FB */

static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* Adds the file in gci[0..len) to the card. Returns GCMC_OK or a GCMC_E_* code (-100: not a .gci). */
#define GCI_E_FORMAT (-100)
static int gci_import(gcmc *mc, const uint8_t *gci, size_t len, int replace)
{
    if (len < GCI_ENTRY_SIZE) return GCI_E_FORMAT;
    uint16_t blocks = be16(gci + 0x38);
    if (blocks == 0 || len != GCI_ENTRY_SIZE + (size_t)blocks * GCMC_BLOCK_SIZE) return GCI_E_FORMAT;

    char name[GCMC_NAME_LEN + 1];
    memcpy(name, gci + 8, GCMC_NAME_LEN);
    name[GCMC_NAME_LEN] = 0;
    uint32_t mtime = be32(gci + 0x28);

    int old = gcmc_find(mc, gci, gci + 4, name);
    if (old >= 0) {
        if (!replace) return GCMC_E_EXIST;
        int rc = gcmc_delete(mc, old);
        if (rc != GCMC_OK) return rc;
    }
    int file = gcmc_create(mc, gci, gci + 4, name, blocks, mtime);
    if (file < 0) return file;

    gcmc_entry e;
    int rc = gcmc_get(mc, file, &e);
    if (rc != GCMC_OK) return rc;
    e.banner_format = gci[7]; /* byte 6 is the 0xFF filler */
    e.image_offset = be32(gci + 0x2C);
    e.icon_format = be16(gci + 0x30);
    e.anim_speed = be16(gci + 0x32);
    e.permissions = gci[0x34];
    e.copy_counter = gci[0x35];
    e.comment_offset = be32(gci + 0x3C);
    rc = gcmc_set(mc, file, &e);
    if (rc != GCMC_OK) return rc;
    rc = gcmc_write(mc, file, 0, gci + GCI_ENTRY_SIZE, (uint32_t)blocks * GCMC_BLOCK_SIZE);
    if (rc != GCMC_OK) return rc;
    return gcmc_check(mc);
}

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put32(uint8_t *p, uint32_t v) { put16(p, v >> 16); put16(p + 2, v & 0xFFFF); }

/* The card file `name` of any game, as a .gci (the inverse of gci_import). *len gets its size; the
 * result is malloc'd, NULL if there is no such file. */
static uint8_t *gci_export(const gcmc *mc, const char *name, size_t *len)
{
    for (int f = 0; f < GCMC_DIR_ENTRIES; f++) {
        gcmc_entry e;
        if (gcmc_get(mc, f, &e) != GCMC_OK) continue;
        char n[GCMC_NAME_LEN + 1];
        memcpy(n, e.name, GCMC_NAME_LEN);
        n[GCMC_NAME_LEN] = 0;
        if (strcmp(n, name) != 0) continue;
        size_t data = (size_t)e.block_count * GCMC_BLOCK_SIZE;
        uint8_t *g = malloc(GCI_ENTRY_SIZE + data);
        if (!g) return NULL;
        memcpy(g, e.gamecode, 4);
        memcpy(g + 4, e.maker, 2);
        g[6] = 0xFF;
        g[7] = e.banner_format;
        memcpy(g + 8, e.name, GCMC_NAME_LEN);
        put32(g + 0x28, e.mtime);
        put32(g + 0x2C, e.image_offset);
        put16(g + 0x30, e.icon_format);
        put16(g + 0x32, e.anim_speed);
        g[0x34] = e.permissions;
        g[0x35] = e.copy_counter;
        put16(g + 0x36, e.first_block);
        put16(g + 0x38, e.block_count);
        put16(g + 0x3A, 0xFFFF);
        put32(g + 0x3C, e.comment_offset);
        if (gcmc_read(mc, f, 0, g + GCI_ENTRY_SIZE, (uint32_t)data) != GCMC_OK) {
            free(g);
            return NULL;
        }
        *len = GCI_ENTRY_SIZE + data;
        return g;
    }
    return NULL;
}

/* Makes gcmc_serial(mc) return `serial`. */
static int set_serial(gcmc *mc, uint64_t serial)
{
    uint64_t rest = 0;
    for (int i = 1; i < 4; i++) {
        uint64_t w = 0;
        for (int b = 0; b < 8; b++) w = w << 8 | mc->data[8 * i + b];
        rest ^= w;
    }
    uint64_t first = serial ^ rest;
    for (int b = 0; b < 8; b++) mc->data[b] = (uint8_t)(first >> (56 - 8 * b));
    uint16_t sum, inv;
    gcmc_checksum(mc->data, HDR_CHECKSUM, &sum, &inv);
    mc->data[HDR_CHECKSUM] = (uint8_t)(sum >> 8);
    mc->data[HDR_CHECKSUM + 1] = (uint8_t)sum;
    mc->data[HDR_CHECKSUM + 2] = (uint8_t)(inv >> 8);
    mc->data[HDR_CHECKSUM + 3] = (uint8_t)inv;
    return gcmc_serial(mc) == serial ? gcmc_check(mc) : GCMC_E_ARG;
}

#ifndef GCI_IMPORT_TEST

static uint8_t *read_all(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = n >= 0 ? malloc((size_t)n ? (size_t)n : 1) : NULL;
    if (buf && fread(buf, 1, (size_t)n, f) != (size_t)n) {
        free(buf);
        buf = NULL;
    }
    fclose(f);
    if (buf) *len = (size_t)n;
    return buf;
}

static void list_card(const gcmc *mc)
{
    int blocks, files;
    gcmc_free_blocks(mc, &blocks, &files);
    printf("%u Mbit card, serial %016llx, %d free blocks, %d free directory entries\n", (unsigned)gcmc_size_mbits(mc),
           (unsigned long long)gcmc_serial(mc), blocks, files);
    for (int f = 0; f < GCMC_DIR_ENTRIES; f++) {
        gcmc_entry e;
        if (gcmc_get(mc, f, &e) != GCMC_OK) continue;
        printf("  %.4s %.2s  %3u blocks  %.32s\n", (const char *)e.gamecode, (const char *)e.maker, (unsigned)e.block_count, e.name);
    }
}

static int usage(void)
{
    fprintf(stderr, "usage: gci_import --list card.raw\n"
                    "       gci_import --export card.raw NAME out.gci\n"
                    "       gci_import card.raw save.gci [--replace] [--create MBITS] [--serial HEX16]\n");
    return 2;
}

int main(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1], "--list")) {
        gcmc mc;
        int rc = gcmc_load(&mc, argv[2], NULL);
        if (rc != GCMC_OK) {
            fprintf(stderr, "gci_import: %s is not a valid card image (%d)\n", argv[2], rc);
            return 1;
        }
        list_card(&mc);
        gcmc_free(&mc);
        return 0;
    }
    if (argc == 5 && !strcmp(argv[1], "--export")) {
        gcmc mc;
        int rc = gcmc_load(&mc, argv[2], NULL);
        if (rc != GCMC_OK) {
            fprintf(stderr, "gci_import: %s is not a valid card image (%d)\n", argv[2], rc);
            return 1;
        }
        size_t len = 0;
        uint8_t *g = gci_export(&mc, argv[3], &len);
        gcmc_free(&mc);
        FILE *o = g ? fopen(argv[4], "wb") : NULL;
        if (!g || !o || fwrite(g, 1, len, o) != len) {
            fprintf(stderr, "gci_import: cannot export %s to %s\n", argv[3], argv[4]);
            if (o) fclose(o);
            free(g);
            return 1;
        }
        fclose(o);
        free(g);
        printf("%s: %zu bytes\n", argv[4], len);
        return 0;
    }
    if (argc < 3) return usage();
    const char *card = argv[1], *gci_path = argv[2];
    int replace = 0;
    unsigned create_mbits = 0;
    int have_serial = 0;
    uint64_t serial = 0;
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "--replace")) replace = 1;
        else if (!strcmp(argv[i], "--create") && i + 1 < argc) create_mbits = (unsigned)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--serial") && i + 1 < argc) {
            char *end;
            serial = strtoull(argv[++i], &end, 16);
            if (*end || end == argv[i]) return usage();
            have_serial = 1;
        }
        else return usage();
    }

    size_t len = 0;
    uint8_t *gci = read_all(gci_path, &len);
    if (!gci) {
        fprintf(stderr, "gci_import: cannot read %s\n", gci_path);
        return 1;
    }
    gcmc mc;
    int rc = gcmc_load(&mc, card, NULL);
    if (rc == GCMC_E_IO && create_mbits) {
        rc = gcmc_format(&mc, (uint16_t)create_mbits, 0, 0);
        if (rc == GCMC_OK) printf("new %u Mbit card\n", create_mbits);
    }
    if (rc != GCMC_OK) {
        fprintf(stderr, "gci_import: %s: cannot open the card (%d); a missing card needs --create MBITS\n", card, rc);
        free(gci);
        return 1;
    }
    rc = gci_import(&mc, gci, len, replace);
    free(gci);
    if (rc == GCMC_OK && have_serial) {
        rc = set_serial(&mc, serial);
        if (rc != GCMC_OK) fprintf(stderr, "gci_import: cannot set the serial number (%d)\n", rc);
    }
    if (rc == GCI_E_FORMAT) fprintf(stderr, "gci_import: %s is not a .gci file (0x40-byte entry + whole blocks)\n", gci_path);
    else if (rc == GCMC_E_EXIST) fprintf(stderr, "gci_import: the card already has this file; --replace overwrites it\n");
    else if (rc == GCMC_E_SPACE) fprintf(stderr, "gci_import: not enough free blocks on the card\n");
    else if (rc == GCMC_E_NOENT) fprintf(stderr, "gci_import: the card's directory is full\n");
    else if (rc != GCMC_OK) fprintf(stderr, "gci_import: import failed (%d)\n", rc);
    if (rc == GCMC_OK) {
        rc = gcmc_save(&mc, card);
        if (rc != GCMC_OK) fprintf(stderr, "gci_import: cannot write %s (%d)\n", card, rc);
        else list_card(&mc);
    }
    gcmc_free(&mc);
    return rc == GCMC_OK ? 0 : 1;
}

#endif
