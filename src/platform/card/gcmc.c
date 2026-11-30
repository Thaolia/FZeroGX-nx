#include "gcmc.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Header (block 0) */
#define HDR_SERIAL      0x0000u /* 32 bytes: serial[12], format time u64, RTC bias, language, DTV */
#define HDR_FORMAT_TIME 0x000Cu
#define HDR_DEVICE_ID   0x0020u
#define HDR_SIZE_MBITS  0x0022u
#define HDR_ENCODING    0x0024u
#define HDR_CHECKSUM    0x01FCu /* covers 0x0000-0x01FB */

/* Directory (blocks 1, 2) */
#define DIR_ENTRY_SIZE  0x40u
#define DIR_COUNTER     0x1FFAu
#define DIR_CHECKSUM    0x1FFCu /* covers 0x0000-0x1FFB */

/* Directory entry */
#define DE_GAMECODE     0x00u
#define DE_MAKER        0x04u
#define DE_UNUSED1      0x06u
#define DE_BANNER_FMT   0x07u
#define DE_NAME         0x08u
#define DE_MTIME        0x28u
#define DE_IMAGE_OFF    0x2Cu
#define DE_ICON_FMT     0x30u
#define DE_ANIM_SPEED   0x32u
#define DE_PERMISSIONS  0x34u
#define DE_COPY_COUNTER 0x35u
#define DE_FIRST_BLOCK  0x36u
#define DE_BLOCK_COUNT  0x38u
#define DE_UNUSED2      0x3Au
#define DE_COMMENT_OFF  0x3Cu

/* BAT (blocks 3, 4) */
#define BAT_CHECKSUM    0x0000u /* covers 0x0004-0x1FFF */
#define BAT_COUNTER     0x0004u
#define BAT_FREE        0x0006u
#define BAT_LAST_ALLOC  0x0008u
#define BAT_MAP         0x000Au /* u16 per block from block 5: 0 free, 0xFFFF last, else next */

#define BAT_LAST_LINK   0xFFFFu

static uint16_t rd16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
static uint32_t rd32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static uint64_t rd64(const uint8_t *p) { return ((uint64_t)rd32(p) << 32) | rd32(p + 4); }
static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}
static void wr64(uint8_t *p, uint64_t v) { wr32(p, (uint32_t)(v >> 32)); wr32(p + 4, (uint32_t)v); }

void gcmc_checksum(const uint8_t *p, size_t len, uint16_t *sum, uint16_t *inv)
{
    uint16_t s = 0, i = 0;
    for (size_t k = 0; k + 1 < len; k += 2) {
        uint16_t w = rd16(p + k);
        s = (uint16_t)(s + w);
        i = (uint16_t)(i + (w ^ 0xFFFFu));
    }
    /* 0xFFFF is reserved: an erased (all 0xFF) block must never look valid. */
    if (s == 0xFFFFu) s = 0;
    if (i == 0xFFFFu) i = 0;
    *sum = s;
    *inv = i;
}

static uint8_t *block(const gcmc *mc, uint32_t n) { return mc->data + n * GCMC_BLOCK_SIZE; }
static uint8_t *dir_block(const gcmc *mc, int copy) { return block(mc, 1u + (uint32_t)copy); }
static uint8_t *bat_block(const gcmc *mc, int copy) { return block(mc, 3u + (uint32_t)copy); }
static uint8_t *dir_cur(const gcmc *mc) { return dir_block(mc, mc->dir_cur); }
static uint8_t *bat_cur(const gcmc *mc) { return bat_block(mc, mc->bat_cur); }
static uint8_t *dentry(const uint8_t *dir, int file) { return (uint8_t *)dir + (uint32_t)file * DIR_ENTRY_SIZE; }

static uint16_t bat_get(const uint8_t *bat, uint16_t blk) { return rd16(bat + BAT_MAP + 2u * (blk - GCMC_SYSTEM_BLOCKS)); }
static void bat_put(uint8_t *bat, uint16_t blk, uint16_t v) { wr16(bat + BAT_MAP + 2u * (blk - GCMC_SYSTEM_BLOCKS), v); }

static int header_ok(const uint8_t *h)
{
    uint16_t s, i;
    gcmc_checksum(h, HDR_CHECKSUM, &s, &i);
    return s == rd16(h + HDR_CHECKSUM) && i == rd16(h + HDR_CHECKSUM + 2);
}
static int dir_ok(const uint8_t *d)
{
    uint16_t s, i;
    gcmc_checksum(d, DIR_CHECKSUM, &s, &i);
    return s == rd16(d + DIR_CHECKSUM) && i == rd16(d + DIR_CHECKSUM + 2);
}
static int bat_ok(const uint8_t *b)
{
    uint16_t s, i;
    gcmc_checksum(b + BAT_COUNTER, GCMC_BLOCK_SIZE - BAT_COUNTER, &s, &i);
    return s == rd16(b + BAT_CHECKSUM) && i == rd16(b + BAT_CHECKSUM + 2);
}
static void dir_seal(uint8_t *d)
{
    uint16_t s, i;
    gcmc_checksum(d, DIR_CHECKSUM, &s, &i);
    wr16(d + DIR_CHECKSUM, s);
    wr16(d + DIR_CHECKSUM + 2, i);
}
static void bat_seal(uint8_t *b)
{
    uint16_t s, i;
    gcmc_checksum(b + BAT_COUNTER, GCMC_BLOCK_SIZE - BAT_COUNTER, &s, &i);
    wr16(b + BAT_CHECKSUM, s);
    wr16(b + BAT_CHECKSUM + 2, i);
}

/* Of two valid copies the newer wins; counters wrap, so compare their signed difference. */
static int pick_current(int ok0, int ok1, uint16_t c0, uint16_t c1)
{
    if (ok0 && ok1) return (int16_t)(uint16_t)(c1 - c0) > 0 ? 1 : 0;
    return ok1 ? 1 : 0;
}

/* Starts a change: the stale copy becomes a copy of the current one with the next counter. */
static uint8_t *dir_begin(gcmc *mc)
{
    uint8_t *cur = dir_cur(mc), *next = dir_block(mc, mc->dir_cur ^ 1);
    memcpy(next, cur, GCMC_BLOCK_SIZE);
    wr16(next + DIR_COUNTER, (uint16_t)(rd16(cur + DIR_COUNTER) + 1u));
    return next;
}
static void dir_commit(gcmc *mc, uint8_t *next)
{
    dir_seal(next);
    mc->dir_cur ^= 1;
}
static uint8_t *bat_begin(gcmc *mc)
{
    uint8_t *cur = bat_cur(mc), *next = bat_block(mc, mc->bat_cur ^ 1);
    memcpy(next, cur, GCMC_BLOCK_SIZE);
    wr16(next + BAT_COUNTER, (uint16_t)(rd16(cur + BAT_COUNTER) + 1u));
    return next;
}
static void bat_commit(gcmc *mc, uint8_t *next)
{
    bat_seal(next);
    mc->bat_cur ^= 1;
}

int gcmc_valid_size_mbits(uint16_t mbits)
{
    return mbits == 4 || mbits == 8 || mbits == 16 || mbits == 32 || mbits == 64 || mbits == 128;
}

int gcmc_format(gcmc *mc, uint16_t size_mbits, uint16_t encoding, uint64_t format_time)
{
    if (!mc || !gcmc_valid_size_mbits(size_mbits)) return GCMC_E_SIZE;
    uint32_t size = (uint32_t)size_mbits * GCMC_MBIT_BYTES;
    uint8_t *d = malloc(size);
    if (!d) return GCMC_E_NOMEM;
    memset(d, 0xFF, size);

    uint8_t *h = d;
    /* Same generator as the SDK's format, seeded with the format time; the flash ID it adds
     * is the console's SRAM value, zero here as on a fresh Dolphin SRAM. */
    uint64_t rnd = format_time;
    for (int i = 0; i < 12; i++) {
        rnd = (rnd * 1103515245u + 12345u) >> 16;
        h[HDR_SERIAL + i] = (uint8_t)rnd;
        rnd = ((rnd * 1103515245u + 12345u) >> 16) & 0x7FFFu;
    }
    wr64(h + HDR_FORMAT_TIME, format_time);
    wr32(h + 0x14, 0);  /* RTC counter bias */
    wr32(h + 0x18, 0);  /* SRAM language */
    wr32(h + 0x1C, 0);  /* VI DTV status */
    wr16(h + HDR_DEVICE_ID, 0);
    wr16(h + HDR_SIZE_MBITS, size_mbits);
    wr16(h + HDR_ENCODING, encoding);
    uint16_t s, i;
    gcmc_checksum(h, HDR_CHECKSUM, &s, &i);
    wr16(h + HDR_CHECKSUM, s);
    wr16(h + HDR_CHECKSUM + 2, i);

    uint16_t total = (uint16_t)(size / GCMC_BLOCK_SIZE);
    for (int c = 0; c < 2; c++) {
        uint8_t *dir = d + (1u + (uint32_t)c) * GCMC_BLOCK_SIZE;
        wr16(dir + DIR_COUNTER, (uint16_t)c);
        dir_seal(dir);

        uint8_t *bat = d + (3u + (uint32_t)c) * GCMC_BLOCK_SIZE;
        memset(bat, 0, GCMC_BLOCK_SIZE);
        wr16(bat + BAT_COUNTER, (uint16_t)c);
        wr16(bat + BAT_FREE, (uint16_t)(total - GCMC_SYSTEM_BLOCKS));
        wr16(bat + BAT_LAST_ALLOC, (uint16_t)(GCMC_SYSTEM_BLOCKS - 1));
        bat_seal(bat);
    }

    mc->data = d;
    mc->size = size;
    mc->total_blocks = total;
    mc->dir_cur = 1;
    mc->bat_cur = 1;
    return GCMC_OK;
}

int gcmc_attach(gcmc *mc, uint8_t *data, uint32_t size, int *repaired)
{
    if (repaired) *repaired = 0;
    if (!mc || !data) return GCMC_E_ARG;
    if (size < GCMC_MBIT_BYTES * 4u || size % GCMC_MBIT_BYTES) return GCMC_E_SIZE;
    if (!header_ok(data)) return GCMC_E_HEADER;
    uint16_t mbits = rd16(data + HDR_SIZE_MBITS);
    if (!gcmc_valid_size_mbits(mbits) || (uint32_t)mbits * GCMC_MBIT_BYTES != size) return GCMC_E_HEADER;

    gcmc t = { data, size, (uint16_t)(size / GCMC_BLOCK_SIZE), 0, 0 };
    int d0 = dir_ok(dir_block(&t, 0)), d1 = dir_ok(dir_block(&t, 1));
    if (!d0 && !d1) return GCMC_E_DIR;
    int b0 = bat_ok(bat_block(&t, 0)), b1 = bat_ok(bat_block(&t, 1));
    if (!b0 && !b1) return GCMC_E_BAT;

    t.dir_cur = (uint8_t)pick_current(d0, d1, rd16(dir_block(&t, 0) + DIR_COUNTER), rd16(dir_block(&t, 1) + DIR_COUNTER));
    t.bat_cur = (uint8_t)pick_current(b0, b1, rd16(bat_block(&t, 0) + BAT_COUNTER), rd16(bat_block(&t, 1) + BAT_COUNTER));

    /* Repair a broken copy from the good one, keeping the good one current. */
    if (!d0 || !d1) {
        uint8_t *bad = dir_block(&t, t.dir_cur ^ 1);
        memcpy(bad, dir_cur(&t), GCMC_BLOCK_SIZE);
        wr16(bad + DIR_COUNTER, (uint16_t)(rd16(dir_cur(&t) + DIR_COUNTER) - 1u));
        dir_seal(bad);
        if (repaired) *repaired = 1;
    }
    if (!b0 || !b1) {
        uint8_t *bad = bat_block(&t, t.bat_cur ^ 1);
        memcpy(bad, bat_cur(&t), GCMC_BLOCK_SIZE);
        wr16(bad + BAT_COUNTER, (uint16_t)(rd16(bat_cur(&t) + BAT_COUNTER) - 1u));
        bat_seal(bad);
        if (repaired) *repaired = 1;
    }
    *mc = t;
    return GCMC_OK;
}

static int entry_used(const uint8_t *e) { return rd32(e + DE_GAMECODE) != 0xFFFFFFFFu; }

/* Marks every block a file owns, following its chain. Fails on a broken or cross-linked
 * chain, which cannot be repaired without losing data. */
static int map_owned(const gcmc *mc, const uint8_t *bat, uint8_t *owned, uint32_t *used)
{
    uint16_t total = mc->total_blocks;
    const uint8_t *dir = dir_cur(mc);
    *used = 0;
    for (int f = 0; f < GCMC_DIR_ENTRIES; f++) {
        const uint8_t *e = dentry(dir, f);
        if (!entry_used(e)) continue;
        uint16_t b = rd16(e + DE_FIRST_BLOCK), n = rd16(e + DE_BLOCK_COUNT);
        if (n == 0) return GCMC_E_DIR;
        for (uint16_t k = 0; k < n; k++) {
            if (b < GCMC_SYSTEM_BLOCKS || b >= total || owned[b]) return GCMC_E_BAT;
            owned[b] = 1;
            (*used)++;
            uint16_t next = bat_get(bat, b);
            if (k + 1u == n) {
                if (next != BAT_LAST_LINK) return GCMC_E_BAT;
            } else {
                b = next;
            }
        }
    }
    return GCMC_OK;
}

int gcmc_check(const gcmc *mc)
{
    if (!mc || !mc->data) return GCMC_E_ARG;
    if (!header_ok(mc->data)) return GCMC_E_HEADER;
    if (!dir_ok(dir_cur(mc))) return GCMC_E_DIR;
    const uint8_t *bat = bat_cur(mc);
    if (!bat_ok(bat)) return GCMC_E_BAT;

    uint16_t total = mc->total_blocks;
    uint16_t nfree = 0;
    for (uint16_t b = GCMC_SYSTEM_BLOCKS; b < total; b++) {
        uint16_t v = bat_get(bat, b);
        if (v == 0) nfree++;
        else if (v != BAT_LAST_LINK && (v < GCMC_SYSTEM_BLOCKS || v >= total)) return GCMC_E_BAT;
    }
    if (nfree != rd16(bat + BAT_FREE)) return GCMC_E_BAT;

    /* Every used block belongs to exactly one file, through a chain of the entry's length. */
    uint8_t *owned = calloc(total, 1);
    if (!owned) return GCMC_E_NOMEM;
    uint32_t used;
    int rc = map_owned(mc, bat, owned, &used);
    free(owned);
    if (rc == GCMC_OK && used + nfree != (uint32_t)(total - GCMC_SYSTEM_BLOCKS)) rc = GCMC_E_BAT;
    return rc;
}

int gcmc_repair(gcmc *mc)
{
    if (!mc || !mc->data) return GCMC_E_ARG;
    if (!header_ok(mc->data)) return GCMC_E_HEADER;
    uint16_t total = mc->total_blocks;
    uint8_t *owned = calloc(total, 1);
    if (!owned) return GCMC_E_NOMEM;
    uint32_t used;
    int rc = map_owned(mc, bat_cur(mc), owned, &used);
    if (rc != GCMC_OK) { free(owned); return rc; }

    const uint8_t *cur = bat_cur(mc);
    int changed = rd16(cur + BAT_FREE) != (uint16_t)(total - GCMC_SYSTEM_BLOCKS - used);
    for (uint16_t b = GCMC_SYSTEM_BLOCKS; b < total && !changed; b++)
        if (!owned[b] && bat_get(cur, b) != 0) changed = 1;
    if (changed) {
        uint8_t *bat = bat_begin(mc);
        for (uint16_t b = GCMC_SYSTEM_BLOCKS; b < total; b++)
            if (!owned[b]) bat_put(bat, b, 0);
        wr16(bat + BAT_FREE, (uint16_t)(total - GCMC_SYSTEM_BLOCKS - used));
        bat_commit(mc, bat);
    }
    free(owned);
    return changed;
}

int gcmc_load(gcmc *mc, const char *path, int *repaired)
{
    if (!mc || !path) return GCMC_E_ARG;
    char tmp[1024];
    if (snprintf(tmp, sizeof tmp, "%s.new", path) >= (int)sizeof tmp) return GCMC_E_ARG;

    FILE *f = fopen(path, "rb");
    int from_new = 0;
    if (!f && errno == ENOENT) {
        f = fopen(tmp, "rb");
        from_new = 1;
    }
    if (!f) return GCMC_E_IO;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return GCMC_E_IO; }
    long len = ftell(f);
    if (len <= 0 || len > (long)(128u * GCMC_MBIT_BYTES)) { fclose(f); return GCMC_E_SIZE; }
    rewind(f);
    uint8_t *d = malloc((size_t)len);
    if (!d) { fclose(f); return GCMC_E_NOMEM; }
    size_t got = fread(d, 1, (size_t)len, f);
    fclose(f);
    if (got != (size_t)len) { free(d); return GCMC_E_IO; }
    int rc = gcmc_attach(mc, d, (uint32_t)len, repaired);
    if (rc != GCMC_OK) { free(d); return rc; }
    if (from_new && rename(tmp, path) != 0) return GCMC_E_IO;
    return GCMC_OK;
}

int gcmc_save(const gcmc *mc, const char *path)
{
    if (!mc || !mc->data || !path) return GCMC_E_ARG;
    char tmp[1024];
    if (snprintf(tmp, sizeof tmp, "%s.new", path) >= (int)sizeof tmp) return GCMC_E_ARG;
    FILE *f = fopen(tmp, "wb");
    if (!f) return GCMC_E_IO;
    size_t put = fwrite(mc->data, 1, mc->size, f);
    int closed = fclose(f);
    if (put != mc->size || closed != 0) { remove(tmp); return GCMC_E_IO; }
    /* Horizon's FS cannot rename onto an existing file: remove first. The window where only
     * path.new exists is covered by gcmc_load. */
    if (remove(path) != 0 && errno != ENOENT) return GCMC_E_IO;
    if (rename(tmp, path) != 0) return GCMC_E_IO;
    return GCMC_OK;
}

void gcmc_free(gcmc *mc)
{
    if (!mc) return;
    free(mc->data);
    memset(mc, 0, sizeof *mc);
}

uint16_t gcmc_size_mbits(const gcmc *mc) { return rd16(mc->data + HDR_SIZE_MBITS); }
uint16_t gcmc_encoding(const gcmc *mc) { return rd16(mc->data + HDR_ENCODING); }

uint64_t gcmc_serial(const gcmc *mc)
{
    uint64_t s = 0;
    for (int i = 0; i < 4; i++) s ^= rd64(mc->data + HDR_SERIAL + 8 * i);
    return s;
}

int gcmc_free_blocks(const gcmc *mc, int *blocks, int *files)
{
    if (!mc || !mc->data) return GCMC_E_ARG;
    if (blocks) *blocks = rd16(bat_cur(mc) + BAT_FREE);
    if (files) {
        int n = 0;
        for (int f = 0; f < GCMC_DIR_ENTRIES; f++)
            if (!entry_used(dentry(dir_cur(mc), f))) n++;
        *files = n;
    }
    return GCMC_OK;
}

static int name_len_ok(const char *name)
{
    return name && name[0] && memchr(name, 0, GCMC_NAME_LEN + 1) != NULL;
}

/* Length of a card file name, at most 32 (names of exactly 32 bytes are not NUL-terminated). */
static size_t name_len(const char *name)
{
    size_t n = 0;
    while (n < GCMC_NAME_LEN && name[n]) n++;
    return n;
}

static int names_equal(const uint8_t *e, const char *name)
{
    return strncmp((const char *)e + DE_NAME, name, GCMC_NAME_LEN) == 0;
}

int gcmc_find(const gcmc *mc, const uint8_t gamecode[4], const uint8_t maker[2], const char *name)
{
    if (!mc || !mc->data || !name_len_ok(name)) return GCMC_E_NAME;
    const uint8_t *dir = dir_cur(mc);
    for (int f = 0; f < GCMC_DIR_ENTRIES; f++) {
        const uint8_t *e = dentry(dir, f);
        if (!entry_used(e)) continue;
        if (memcmp(e + DE_GAMECODE, gamecode, 4) || memcmp(e + DE_MAKER, maker, 2)) continue;
        if (names_equal(e, name)) return f;
    }
    return GCMC_E_NOFILE;
}

static int file_ok(const gcmc *mc, int file)
{
    return mc && mc->data && file >= 0 && file < GCMC_DIR_ENTRIES && entry_used(dentry(dir_cur(mc), file));
}

int gcmc_get(const gcmc *mc, int file, gcmc_entry *out)
{
    if (!file_ok(mc, file)) return GCMC_E_NOFILE;
    const uint8_t *e = dentry(dir_cur(mc), file);
    memcpy(out->gamecode, e + DE_GAMECODE, 4);
    memcpy(out->maker, e + DE_MAKER, 2);
    out->banner_format = e[DE_BANNER_FMT];
    memcpy(out->name, e + DE_NAME, GCMC_NAME_LEN);
    out->mtime = rd32(e + DE_MTIME);
    out->image_offset = rd32(e + DE_IMAGE_OFF);
    out->icon_format = rd16(e + DE_ICON_FMT);
    out->anim_speed = rd16(e + DE_ANIM_SPEED);
    out->permissions = e[DE_PERMISSIONS];
    out->copy_counter = e[DE_COPY_COUNTER];
    out->first_block = rd16(e + DE_FIRST_BLOCK);
    out->block_count = rd16(e + DE_BLOCK_COUNT);
    out->comment_offset = rd32(e + DE_COMMENT_OFF);
    return GCMC_OK;
}

static void entry_store(uint8_t *e, const gcmc_entry *in)
{
    memcpy(e + DE_GAMECODE, in->gamecode, 4);
    memcpy(e + DE_MAKER, in->maker, 2);
    e[DE_UNUSED1] = 0xFF;
    e[DE_BANNER_FMT] = in->banner_format;
    memcpy(e + DE_NAME, in->name, GCMC_NAME_LEN);
    wr32(e + DE_MTIME, in->mtime);
    wr32(e + DE_IMAGE_OFF, in->image_offset);
    wr16(e + DE_ICON_FMT, in->icon_format);
    wr16(e + DE_ANIM_SPEED, in->anim_speed);
    e[DE_PERMISSIONS] = in->permissions;
    e[DE_COPY_COUNTER] = in->copy_counter;
    wr16(e + DE_FIRST_BLOCK, in->first_block);
    wr16(e + DE_BLOCK_COUNT, in->block_count);
    wr16(e + DE_UNUSED2, 0xFFFF);
    wr32(e + DE_COMMENT_OFF, in->comment_offset);
}

int gcmc_set(gcmc *mc, int file, const gcmc_entry *in)
{
    if (!file_ok(mc, file)) return GCMC_E_NOFILE;
    if (!in) return GCMC_E_ARG;
    gcmc_entry cur;
    gcmc_get(mc, file, &cur);
    gcmc_entry v = *in;
    v.first_block = cur.first_block;
    v.block_count = cur.block_count;
    uint8_t *dir = dir_begin(mc);
    entry_store(dentry(dir, file), &v);
    dir_commit(mc, dir);
    return GCMC_OK;
}

int gcmc_create(gcmc *mc, const uint8_t gamecode[4], const uint8_t maker[2], const char *name,
                uint32_t nblocks, uint32_t mtime)
{
    if (!mc || !mc->data || !gamecode || !maker) return GCMC_E_ARG;
    if (!name_len_ok(name)) return GCMC_E_NAME;
    if (nblocks == 0) return GCMC_E_RANGE;
    if (gcmc_find(mc, gamecode, maker, name) >= 0) return GCMC_E_EXIST;

    int slot = -1;
    for (int f = 0; f < GCMC_DIR_ENTRIES; f++)
        if (!entry_used(dentry(dir_cur(mc), f))) { slot = f; break; }
    if (slot < 0) return GCMC_E_NOENT;
    if (nblocks > rd16(bat_cur(mc) + BAT_FREE)) return GCMC_E_SPACE;

    /* Allocate like the SDK: from the block after the last allocated one, wrapping around. */
    uint8_t *bat = bat_begin(mc);
    uint16_t total = mc->total_blocks;
    uint16_t blk = rd16(bat + BAT_LAST_ALLOC);
    uint16_t first = 0, prev = 0;
    for (uint32_t got = 0; got < nblocks;) {
        blk++;
        if (blk >= total) blk = GCMC_SYSTEM_BLOCKS;
        if (bat_get(bat, blk) != 0) continue;
        if (got == 0) first = blk;
        else bat_put(bat, prev, blk);
        bat_put(bat, blk, BAT_LAST_LINK);
        prev = blk;
        got++;
    }
    wr16(bat + BAT_FREE, (uint16_t)(rd16(bat + BAT_FREE) - nblocks));
    wr16(bat + BAT_LAST_ALLOC, prev);
    bat_commit(mc, bat);

    gcmc_entry e;
    memset(&e, 0, sizeof e);
    memcpy(e.gamecode, gamecode, 4);
    memcpy(e.maker, maker, 2);
    memcpy(e.name, name, name_len(name));
    e.mtime = mtime;
    e.image_offset = GCMC_NO_ADDR;
    e.permissions = GCMC_PERM_PUBLIC;
    e.first_block = first;
    e.block_count = (uint16_t)nblocks;
    e.comment_offset = GCMC_NO_ADDR;
    uint8_t *dir = dir_begin(mc);
    entry_store(dentry(dir, slot), &e);
    dir_commit(mc, dir);
    return slot;
}

int gcmc_delete(gcmc *mc, int file)
{
    if (!file_ok(mc, file)) return GCMC_E_NOFILE;
    gcmc_entry e;
    gcmc_get(mc, file, &e);

    /* Directory first: an interrupted delete then leaks blocks instead of corrupting a file. */
    uint8_t *dir = dir_begin(mc);
    memset(dentry(dir, file), 0xFF, DIR_ENTRY_SIZE);
    dir_commit(mc, dir);

    uint8_t *bat = bat_begin(mc);
    uint16_t blk = e.first_block;
    uint16_t freed = 0;
    for (uint16_t k = 0; k < e.block_count; k++) {
        if (blk < GCMC_SYSTEM_BLOCKS || blk >= mc->total_blocks) break;
        uint16_t next = bat_get(bat, blk);
        bat_put(bat, blk, 0);
        freed++;
        if (next == BAT_LAST_LINK) break;
        blk = next;
    }
    wr16(bat + BAT_FREE, (uint16_t)(rd16(bat + BAT_FREE) + freed));
    bat_commit(mc, bat);
    return GCMC_OK;
}

int gcmc_rename(gcmc *mc, int file, const char *new_name)
{
    if (!file_ok(mc, file)) return GCMC_E_NOFILE;
    if (!name_len_ok(new_name)) return GCMC_E_NAME;
    gcmc_entry e;
    gcmc_get(mc, file, &e);
    int other = gcmc_find(mc, e.gamecode, e.maker, new_name);
    if (other >= 0 && other != file) return GCMC_E_EXIST;
    memset(e.name, 0, GCMC_NAME_LEN);
    memcpy(e.name, new_name, name_len(new_name));
    uint8_t *dir = dir_begin(mc);
    entry_store(dentry(dir, file), &e);
    dir_commit(mc, dir);
    return GCMC_OK;
}

/* Walks the file's chain to the block holding byte `offset`. */
static int seek_block(const gcmc *mc, const gcmc_entry *e, uint32_t offset, uint16_t *blk)
{
    uint16_t b = e->first_block;
    for (uint32_t k = offset / GCMC_BLOCK_SIZE; k > 0; k--) {
        b = bat_get(bat_cur(mc), b);
        if (b < GCMC_SYSTEM_BLOCKS || b >= mc->total_blocks) return GCMC_E_BAT;
    }
    *blk = b;
    return GCMC_OK;
}

static int io_range(const gcmc *mc, int file, uint32_t offset, uint32_t len, uint32_t align, gcmc_entry *e)
{
    if (!file_ok(mc, file)) return GCMC_E_NOFILE;
    gcmc_get(mc, file, e);
    uint64_t end = (uint64_t)offset + len;
    if (offset % align || len % align || end > (uint64_t)e->block_count * GCMC_BLOCK_SIZE) return GCMC_E_RANGE;
    return GCMC_OK;
}

int gcmc_read(const gcmc *mc, int file, uint32_t offset, void *buf, uint32_t len)
{
    gcmc_entry e;
    int rc = io_range(mc, file, offset, len, GCMC_READ_ALIGN, &e);
    if (rc != GCMC_OK) return rc;
    uint8_t *out = buf;
    while (len > 0) {
        uint16_t blk;
        if ((rc = seek_block(mc, &e, offset, &blk)) != GCMC_OK) return rc;
        uint32_t in_blk = offset % GCMC_BLOCK_SIZE;
        uint32_t n = GCMC_BLOCK_SIZE - in_blk;
        if (n > len) n = len;
        memcpy(out, block(mc, blk) + in_blk, n);
        out += n;
        offset += n;
        len -= n;
    }
    return GCMC_OK;
}

int gcmc_write(gcmc *mc, int file, uint32_t offset, const void *buf, uint32_t len)
{
    gcmc_entry e;
    int rc = io_range(mc, file, offset, len, GCMC_BLOCK_SIZE, &e);
    if (rc != GCMC_OK) return rc;
    const uint8_t *in = buf;
    for (; len > 0; offset += GCMC_BLOCK_SIZE, in += GCMC_BLOCK_SIZE, len -= GCMC_BLOCK_SIZE) {
        uint16_t blk;
        if ((rc = seek_block(mc, &e, offset, &blk)) != GCMC_OK) return rc;
        memcpy(block(mc, blk), in, GCMC_BLOCK_SIZE);
    }
    return GCMC_OK;
}
