/* Host tests for the CARD API over a raw card image (src/platform/card/card_api.c), compiled
 * against the decomp's dolphin/card.h. */
#include "card_port.h"
#include "gcmc.h"

#include <dolphin/card.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define EQ(a, b) do { long _a = (long)(a), _b = (long)(b); if (_a != _b) { fprintf(stderr, "%s:%d: %s == %ld, expected %ld\n", __FILE__, __LINE__, #a, _a, _b); failures++; } } while (0)

enum { READY = FZGX_CARD_RESULT_READY, BUSY = FZGX_CARD_RESULT_BUSY };

static int cb_calls;
static s32 cb_chan, cb_result;
static void cb(s32 chan, s32 result) { cb_calls++; cb_chan = chan; cb_result = result; }
static uint32_t fixed_clock(void) { return 123456; }

/* Runs an async call to completion: the call queues, the callback only comes from the pump. */
static s32 run(s32 queued)
{
    if (queued != READY) return queued;
    int before = cb_calls;
    EQ(cb_calls, before);
    fzgx_card_pump();
    EQ(cb_calls, before + 1);
    return cb_result;
}

static void new_card(const char *path, uint16_t mbits, uint16_t encoding)
{
    gcmc mc;
    EQ(gcmc_format(&mc, mbits, encoding, 99), GCMC_OK);
    EQ(gcmc_save(&mc, path), GCMC_OK);
    gcmc_free(&mc);
}

static void test_mount(const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s/card_mount.raw", dir);
    remove(path);

    fzgx_card_configure(0, NULL, NULL, NULL, 0);
    EQ(CARDMountAsync(0, NULL, NULL, cb), FZGX_CARD_RESULT_NOCARD);
    EQ(CARDProbeEx(0, NULL, NULL), FZGX_CARD_RESULT_NOCARD);
    EQ(CARDMountAsync(1, NULL, NULL, cb), FZGX_CARD_RESULT_NOCARD);
    EQ(CARDMountAsync(7, NULL, NULL, cb), FZGX_CARD_RESULT_FATAL_ERROR);

    fzgx_card_configure(0, path, "GFZE", "8P", 0);
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), FZGX_CARD_RESULT_NOCARD);

    new_card(path, 16, 0);
    s32 mem = 0, sector = 0;
    EQ(CARDProbeEx(0, &mem, &sector), READY);
    EQ(mem, 16);
    EQ(sector, 0x2000);
    /* Pending: result code BUSY, other calls BUSY; GetResultCode completes it. */
    cb_calls = 0;
    EQ(CARDMountAsync(0, NULL, NULL, cb), READY);
    EQ(cb_calls, 0);
    EQ(CARDCheck(0), BUSY);
    EQ(CARDGetResultCode(0), READY);
    EQ(cb_calls, 1);
    EQ(cb_result, READY);
    EQ(CARDCheck(0), READY);
    s32 bytes, files;
    EQ(CARDFreeBlocks(0, &bytes, &files), READY);
    EQ(bytes, 251 * 0x2000);
    EQ(files, 127);
    u64 serial = 0;
    EQ(CARDGetSerialNo(0, &serial), READY);
    CHECK(serial != 0);
    EQ(CARDUnmount(0), READY);
    EQ(CARDCheck(0), FZGX_CARD_RESULT_NOCARD);

    /* A Japanese console sees an ANSI card as wrongly encoded (still mounted). */
    fzgx_card_configure(0, path, "GFZJ", "8P", 1);
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), FZGX_CARD_RESULT_ENCODING);
    EQ(CARDCheck(0), FZGX_CARD_RESULT_ENCODING);
    EQ(CARDUnmount(0), READY);
}

static void test_files(const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s/card_files.raw", dir);
    new_card(path, 16, 0);
    fzgx_card_set_clock(fixed_clock);
    fzgx_card_configure(0, path, "GFZE", "8P", 0);
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), READY);

    CARDFileInfo fi;
    EQ(CARDCreateAsync(0, "f_zero.dat", 0x3000, &fi, cb), FZGX_CARD_RESULT_FATAL_ERROR);
    EQ(CARDCreateAsync(0, "0123456789abcdef0123456789abcdefX", 0x2000, &fi, cb), FZGX_CARD_RESULT_NAMETOOLONG);
    EQ(run(CARDCreateAsync(0, "f_zero.dat", 3 * 0x2000, &fi, cb)), READY);
    EQ(fi.chan, 0);
    EQ(fi.length, 3 * 0x2000);
    EQ(run(CARDCreateAsync(0, "f_zero.dat", 0x2000, &fi, cb)), FZGX_CARD_RESULT_EXIST);
    EQ(run(CARDCreateAsync(0, "huge", 300 * 0x2000, NULL, cb)), FZGX_CARD_RESULT_INSSPACE);
    EQ(CARDClose(&fi), READY);
    EQ(fi.chan, -1);

    EQ(CARDOpen(0, "missing", &fi), FZGX_CARD_RESULT_NOFILE);
    EQ(CARDOpen(0, "f_zero.dat", &fi), READY);
    static uint8_t w[2 * 0x2000], r[2 * 0x2000];
    for (size_t i = 0; i < sizeof w; i++) w[i] = (uint8_t)(i * 13 + 1);
    EQ(CARDWriteAsync(&fi, w, 0x2000, 0x200, cb), FZGX_CARD_RESULT_FATAL_ERROR);
    EQ(CARDWriteAsync(&fi, w, 2 * 0x2000, 2 * 0x2000, cb), FZGX_CARD_RESULT_LIMIT);
    EQ(run(CARDWriteAsync(&fi, w, 2 * 0x2000, 0x2000, cb)), READY);
    EQ(CARDReadAsync(&fi, r, 0x100, 0, cb), FZGX_CARD_RESULT_FATAL_ERROR);
    EQ(run(CARDReadAsync(&fi, r, 2 * 0x2000, 0x2000, cb)), READY);
    CHECK(memcmp(w, r, sizeof w) == 0);
    EQ(run(CARDReadAsync(&fi, r, 0x200, 0x3E00, cb)), READY);
    CHECK(memcmp(w + 0x1E00, r, 0x200) == 0);

    CARDStat st;
    EQ(CARDGetStatus(0, fi.fileNo, &st), READY);
    CHECK(!strncmp(st.fileName, "f_zero.dat", 32));
    EQ(st.length, 3 * 0x2000);
    EQ(st.time, 123456);
    CHECK(!memcmp(st.gameName, "GFZE", 4) && !memcmp(st.company, "8P", 2));
    EQ(st.iconAddr, 0xFFFFFFFFu);
    EQ(st.offsetData, 0);

    st.bannerFormat = 2;           /* RGB5A3 banner */
    st.iconAddr = 0x40;
    st.iconFormat = 0x0001 | (0x0002 << 2); /* icon 0 C8, icon 1 RGB5A3 */
    st.iconSpeed = 0x0005;
    st.commentAddr = 0;
    EQ(run(CARDSetStatusAsync(0, fi.fileNo, &st, cb)), READY);
    EQ(st.offsetBanner, 0x40);
    EQ(st.offsetBannerTlut, 0xFFFFFFFFu);
    EQ(st.offsetIcon[0], 0x40 + 6144);
    EQ(st.offsetIcon[1], 0x40 + 6144 + 1024);
    EQ(st.offsetIcon[2], 0xFFFFFFFFu);
    EQ(st.offsetIconTlut, 0x40 + 6144 + 1024 + 2048);
    EQ(st.offsetData, 0x40 + 6144 + 1024 + 2048 + 512);
    st.iconAddr = 512;
    EQ(CARDSetStatusAsync(0, fi.fileNo, &st, cb), FZGX_CARD_RESULT_FATAL_ERROR);
    CARDStat back;
    EQ(CARDGetStatus(0, fi.fileNo, &back), READY);
    EQ(back.iconAddr, 0x40);
    EQ(back.iconFormat, 0x0009);
    EQ(back.offsetData, 0x40 + 6144 + 1024 + 2048 + 512);

    EQ(run(CARDRenameAsync(0, "f_zero.dat", "renamed", cb)), READY);
    EQ(CARDOpen(0, "renamed", &fi), READY);
    EQ(run(CARDRenameAsync(0, "nothing", "x", cb)), FZGX_CARD_RESULT_NOFILE);
    EQ(CARDUnmount(0), READY);

    /* The file outlives the session, in a file Dolphin can read. */
    gcmc mc;
    EQ(gcmc_load(&mc, path, NULL), GCMC_OK);
    EQ(gcmc_check(&mc), GCMC_OK);
    int f = gcmc_find(&mc, (const uint8_t *)"GFZE", (const uint8_t *)"8P", "renamed");
    CHECK(f >= 0);
    EQ(gcmc_read(&mc, f, 0x2000, r, sizeof r), GCMC_OK);
    CHECK(memcmp(w, r, sizeof w) == 0);
    gcmc_free(&mc);

    /* Another game sees the public file's status but cannot open or delete it. */
    fzgx_card_configure(0, path, "GALE", "01", 0);
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), READY);
    EQ(CARDOpen(0, "renamed", &fi), FZGX_CARD_RESULT_NOFILE);
    EQ(CARDGetStatus(0, f, &st), READY);
    EQ(run(CARDFastDeleteAsync(0, f, cb)), FZGX_CARD_RESULT_NOPERM);
    EQ(CARDUnmount(0), READY);

    fzgx_card_configure(0, path, "GFZE", "8P", 0);
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), READY);
    EQ(run(CARDDeleteAsync(0, "renamed", cb)), READY);
    EQ(run(CARDDeleteAsync(0, "renamed", cb)), FZGX_CARD_RESULT_NOFILE);
    EQ(run(CARDFastDeleteAsync(0, f, cb)), FZGX_CARD_RESULT_NOFILE);
    s32 bytes;
    EQ(CARDFreeBlocks(0, &bytes, NULL), READY);
    EQ(bytes, 251 * 0x2000);
    EQ(CARDCreate(0, "sync", 0x2000, &fi), READY);
    EQ(CARDCheck(0), READY);
    EQ(CARDUnmount(0), READY);
    fzgx_card_set_clock(NULL);
}

static void test_broken(const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s/card_broken.raw", dir);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    fputs("not a memory card", f);
    fclose(f);
    fzgx_card_configure(0, path, "GFZE", "8P", 0);
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), FZGX_CARD_RESULT_BROKEN);
    CARDFileInfo fi;
    EQ(CARDOpen(0, "x", &fi), FZGX_CARD_RESULT_BROKEN);
    EQ(CARDCheck(0), FZGX_CARD_RESULT_BROKEN);
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), FZGX_CARD_RESULT_BROKEN);
    /* Untouched until the game formats. */
    f = fopen(path, "rb");
    char buf[32] = { 0 };
    CHECK(f && fgets(buf, sizeof buf, f));
    if (f) fclose(f);
    CHECK(!strcmp(buf, "not a memory card"));
    EQ(run(CARDFormatAsync(0, cb)), READY);
    EQ(CARDCheck(0), READY);
    EQ(CARDCreate(0, "after", 0x2000, &fi), READY);
    EQ(CARDUnmount(0), READY);

    /* Orphan blocks (stale directory copy) are freed by CARDCheck and written back. */
    gcmc mc;
    EQ(gcmc_load(&mc, path, NULL), GCMC_OK);
    uint8_t *img = malloc(mc.size);
    memcpy(img, mc.data, mc.size);
    uint32_t size = mc.size;
    img[(1u + mc.dir_cur) * GCMC_BLOCK_SIZE + 0x10] ^= 1; /* current directory copy broken */
    gcmc_free(&mc);
    f = fopen(path, "wb");
    fwrite(img, 1, size, f);
    fclose(f);
    free(img);
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), FZGX_CARD_RESULT_BROKEN);
    EQ(CARDCheck(0), READY);
    s32 bytes;
    EQ(CARDFreeBlocks(0, &bytes, NULL), READY);
    EQ(bytes, 251 * 0x2000);
    EQ(CARDUnmount(0), READY);
    EQ(gcmc_load(&mc, path, NULL), GCMC_OK);
    EQ(gcmc_check(&mc), GCMC_OK);
    gcmc_free(&mc);
}

/* A probe of an unmounted card reads the image once: the game probes every frame. A save through
 * this layer forgets the size, and a new configuration starts over. */
static void test_probe_cache(const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s/card_probe.raw", dir);
    remove(path);
    new_card(path, 16, 0);
    fzgx_card_configure(0, path, "GFZE", "8P", 0);
    s32 mem = 0;
    EQ(CARDProbeEx(0, &mem, NULL), READY);
    EQ(mem, 16);
    remove(path);
    mem = 0;
    EQ(CARDProbeEx(0, &mem, NULL), READY); /* the image is not read again */
    EQ(mem, 16);
    new_card(path, 32, 0);
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), READY);
    EQ(run(CARDFormatAsync(0, cb)), READY); /* saves: the next probe reads the file */
    EQ(CARDUnmount(0), READY);
    mem = 0;
    EQ(CARDProbeEx(0, &mem, NULL), READY);
    EQ(mem, 32);
    remove(path);
    fzgx_card_configure(0, path, "GFZE", "8P", 0);
    EQ(CARDProbeEx(0, &mem, NULL), FZGX_CARD_RESULT_NOCARD);
}

/* The game's save file keeps its Wide Screen option at offset 0x2063 and a CRC-16 (0x8408, init and final
 * xor 0xFFFF) of everything after its first two bytes at offset 0. Written here independently of the
 * port's code, and checked against two real saves (one with the option on, one off). */
static uint16_t save_crc(const uint8_t *p, size_t n)
{
    uint16_t c = 0xFFFF;
    for (size_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int b = 0; b < 8; b++) c = (c & 1) ? (uint16_t)((c >> 1) ^ 0x8408) : (uint16_t)(c >> 1);
    }
    return (uint16_t)(c ^ 0xFFFF);
}

static void make_save(uint8_t *save, uint8_t wide)
{
    for (size_t i = 0; i < 4 * 0x2000; i++) save[i] = (uint8_t)(i * 31 + 7);
    save[0x2063] = wide;
    uint16_t c = save_crc(save + 2, 4 * 0x2000 - 2);
    save[0] = (uint8_t)(c >> 8);
    save[1] = (uint8_t)c;
}

static s32 read_all(CARDFileInfo *fi, uint8_t *out, int chunk)
{
    for (int off = 0; off < 4 * 0x2000; off += chunk) {
        s32 r = run(CARDReadAsync(fi, out + off, chunk, off, cb));
        if (r != READY) return r;
    }
    return READY;
}

static void test_force_wide(const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s/card_wide.raw", dir);
    new_card(path, 16, 0);
    fzgx_card_force_wide(0);
    fzgx_card_set_clock(fixed_clock);
    fzgx_card_configure(0, path, "GFZE", "8P", 0);
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), READY);

    static uint8_t save[4 * 0x2000], got[4 * 0x2000], other[4 * 0x2000];
    make_save(save, 0);
    CARDFileInfo fi, fo;
    EQ(run(CARDCreateAsync(0, "f_zero.dat", 4 * 0x2000, &fi, cb)), READY);
    EQ(run(CARDWriteAsync(&fi, save, 4 * 0x2000, 0, cb)), READY);
    /* a file of another name with the same bytes, and a save whose checksum is wrong */
    EQ(run(CARDCreateAsync(0, "fzc.dat", 4 * 0x2000, &fo, cb)), READY);
    EQ(run(CARDWriteAsync(&fo, save, 4 * 0x2000, 0, cb)), READY);

    /* off by default: the bytes come back as written */
    EQ(read_all(&fi, got, 0x2000), READY);
    CHECK(memcmp(got, save, sizeof save) == 0);

    fzgx_card_force_wide(1);
    EQ(read_all(&fi, got, 0x2000), READY);
    EQ(got[0x2063], 1);
    EQ(((got[0] << 8) | got[1]), save_crc(got + 2, sizeof got - 2));
    size_t diffs = 0;
    for (size_t i = 0; i < sizeof got; i++) if (got[i] != save[i]) diffs++;
    EQ(diffs, 3); /* the option byte and the two checksum bytes, nothing else */

    /* any way of cutting the reads gives the same file */
    static uint8_t cut[4 * 0x2000];
    EQ(read_all(&fi, cut, 0x200), READY);
    CHECK(memcmp(cut, got, sizeof got) == 0);
    EQ(run(CARDReadAsync(&fi, cut, 0x200, 0x2000, cb)), READY);
    EQ(cut[0x63], 1);

    /* only that file is touched */
    EQ(read_all(&fo, other, 0x2000), READY);
    CHECK(memcmp(other, save, sizeof save) == 0);

    /* the card image keeps what was written: switching the option off gives it back */
    fzgx_card_force_wide(0);
    EQ(read_all(&fi, got, 0x2000), READY);
    CHECK(memcmp(got, save, sizeof save) == 0);

    /* an option already wide is left alone, bytes and checksum */
    make_save(save, 1);
    EQ(run(CARDWriteAsync(&fi, save, 4 * 0x2000, 0, cb)), READY);
    fzgx_card_force_wide(1);
    EQ(read_all(&fi, got, 0x2000), READY);
    CHECK(memcmp(got, save, sizeof save) == 0);

    /* a file whose checksum is already wrong is not a save to fix up: returned as it is */
    make_save(save, 0);
    save[0x100] ^= 0x55;
    EQ(run(CARDWriteAsync(&fi, save, 4 * 0x2000, 0, cb)), READY);
    EQ(read_all(&fi, got, 0x2000), READY);
    CHECK(memcmp(got, save, sizeof save) == 0);

    /* a file too short to hold the option is not touched either */
    CARDFileInfo fs;
    EQ(run(CARDCreateAsync(0, "short.dat", 0x2000, &fs, cb)), READY);
    EQ(run(CARDWriteAsync(&fs, save, 0x2000, 0, cb)), READY);
    EQ(run(CARDReadAsync(&fs, got, 0x2000, 0, cb)), READY);
    CHECK(memcmp(got, save, 0x2000) == 0);
    fzgx_card_force_wide(0);
}

static unsigned long file_sum(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    unsigned long sum = 1;
    for (int c; (c = fgetc(f)) != EOF;) sum = sum * 31 + (unsigned long)c;
    fclose(f);
    return sum;
}

/* A session card: files are created and written in the image in memory, the card's file is never touched. */
static void test_session(const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s/card_session.raw", dir);
    new_card(path, 16, 0);
    const unsigned long before = file_sum(path);
    CHECK(before != 0);
    fzgx_card_set_clock(fixed_clock);
    fzgx_card_set_session(1);
    fzgx_card_configure(0, path, "GFZE", "8P", 0);
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), READY);
    CARDFileInfo fi;
    EQ(run(CARDCreateAsync(0, "session.dat", 0x2000, &fi, cb)), READY);
    static uint8_t w[0x2000], r[0x2000];
    for (unsigned i = 0; i < sizeof w; i++) w[i] = (uint8_t)(i * 13 + 5);
    EQ(run(CARDWriteAsync(&fi, w, sizeof w, 0, cb)), READY);
    EQ(run(CARDReadAsync(&fi, r, sizeof r, 0, cb)), READY);
    CHECK(memcmp(w, r, sizeof w) == 0);
    EQ(CARDClose(&fi), READY);
    EQ(CARDOpen(0, "session.dat", &fi), READY); /* the image in memory has the file */
    EQ(CARDClose(&fi), READY);
    EQ(CARDUnmount(0), READY);
    CHECK(file_sum(path) == before);
    fzgx_card_set_session(0);
    fzgx_card_configure(0, path, "GFZE", "8P", 0);
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), READY);
    EQ(CARDOpen(0, "session.dat", &fi), FZGX_CARD_RESULT_NOFILE); /* the card's file never had it */
    EQ(CARDUnmount(0), READY);
}

/* CARDMount of the SDK (fn_8002DFE0 in the decomp), which the game spins on while it answers BUSY. */
s32 fn_8002DFE0(s32 chan, void *workArea, CARDCallback detachCallback);

/* A game thread that spins on a call has the CPU: the retrace that pumps the completions comes only
 * when it waits for one, so the spin must end on its own. Far above what any spin needs. */
#define SPIN_BOUND 100000

/* The PAL callback of the decomp (memcard.c, fn_1_AB4F4 PAL arm, retail fn_1_ABFD0): asks for the serial
 * again while the card answers BUSY. Returns the number of calls, SPIN_BOUND + 1 if it never ended. */
static int pal_serial_spin(s32 chan, u64 *serial, s32 *last)
{
    for (int n = 1; n <= SPIN_BOUND; n++) {
        *last = CARDGetSerialNo(chan, serial);
        if (*last != BUSY) return n;
    }
    return SPIN_BOUND + 1;
}

static u64 image_serial(const char *path)
{
    gcmc mc;
    EQ(gcmc_load(&mc, path, NULL), GCMC_OK);
    u64 serial = gcmc_serial(&mc);
    gcmc_free(&mc);
    return serial;
}

/* The way the decomp's callback is reached: the mount completed through CARDGetResultCode, then the loop. */
static void test_pal_serial_after_result(const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s/card_pal.raw", dir);
    new_card(path, 16, 0);
    const u64 want = image_serial(path);
    CHECK(want != 0);
    fzgx_card_configure(0, path, "GFZP", "8P", 0);
    cb_calls = 0;
    EQ(CARDMountAsync(0, NULL, NULL, cb), READY);
    EQ(CARDGetResultCode(0), READY);
    u64 serial = 0;
    s32 last = BUSY;
    EQ(pal_serial_spin(0, &serial, &last), 1);
    EQ(last, READY);
    CHECK(serial == want);
    EQ(cb_calls, 1);
    EQ(CARDUnmount(0), READY);

    /* No card: a slot never configured, one configured but not mounted, one mounted then unmounted. */
    serial = 0x1234;
    EQ(pal_serial_spin(1, &serial, &last), 1);
    EQ(last, FZGX_CARD_RESULT_NOCARD);
    EQ(pal_serial_spin(0, &serial, &last), 1);
    EQ(last, FZGX_CARD_RESULT_NOCARD);
    fzgx_card_configure(1, path, "GFZP", "8P", 0);
    EQ(pal_serial_spin(1, &serial, &last), 1);
    EQ(last, FZGX_CARD_RESULT_NOCARD);
    EQ(pal_serial_spin(5, &serial, &last), 1);
    EQ(last, FZGX_CARD_RESULT_FATAL_ERROR);
    CHECK(serial == 0x1234);

    /* A file that is not a card image mounts as unreadable: BROKEN, not BUSY. */
    char junk[512];
    snprintf(junk, sizeof junk, "%s/card_pal_junk.raw", dir);
    FILE *f = fopen(junk, "wb");
    CHECK(f != NULL);
    if (f) {
        static const char text[] = "not a memory card";
        fwrite(text, 1, sizeof text, f);
        fclose(f);
    }
    fzgx_card_configure(0, junk, "GFZP", "8P", 0);
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), FZGX_CARD_RESULT_BROKEN);
    EQ(pal_serial_spin(0, &serial, &last), 1);
    EQ(last, FZGX_CARD_RESULT_BROKEN);
    EQ(CARDUnmount(0), READY);
}

/* The loop entered while the mount, the check or the format is still pending: no retrace comes during the
 * spin, so BUSY must not last. The completion is then delivered as the SDK's interrupt would. */
static void test_pal_serial_while_pending(const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s/card_pal_pending.raw", dir);
    new_card(path, 16, 0);
    const u64 want = image_serial(path);
    fzgx_card_configure(0, path, "GFZP", "8P", 0);

    u64 serial = 0;
    s32 last = BUSY;
    cb_calls = 0;
    EQ(CARDMountAsync(0, NULL, NULL, cb), READY);
    EQ(cb_calls, 0);
    CHECK(pal_serial_spin(0, &serial, &last) <= SPIN_BOUND);
    EQ(last, READY);
    CHECK(serial == want);
    EQ(cb_calls, 1);
    EQ(cb_result, READY);
    EQ(CARDGetResultCode(0), READY);

    serial = 0;
    cb_calls = 0;
    EQ(CARDCheckAsync(0, cb), READY);
    CHECK(pal_serial_spin(0, &serial, &last) <= SPIN_BOUND);
    EQ(last, READY);
    CHECK(serial == want);
    EQ(cb_calls, 1);
    EQ(cb_result, READY);

    serial = 0;
    cb_calls = 0;
    EQ(CARDFormatAsync(0, cb), READY);
    CHECK(pal_serial_spin(0, &serial, &last) <= SPIN_BOUND);
    EQ(last, READY);
    CHECK(serial != 0);
    EQ(cb_calls, 1);
    EQ(CARDUnmount(0), READY);

    /* A mount that fails, still pending: the spin ends with no card, the callback has the error. */
    fzgx_card_configure(0, "/nonexistent/card.raw", "GFZP", "8P", 0);
    cb_calls = 0;
    EQ(CARDMountAsync(0, NULL, NULL, cb), READY);
    CHECK(pal_serial_spin(0, &serial, &last) <= SPIN_BOUND);
    EQ(last, FZGX_CARD_RESULT_NOCARD);
    EQ(cb_calls, 1);
    EQ(cb_result, FZGX_CARD_RESULT_NOCARD);
}

/* The other loops of the game's memory card code, which spin on BUSY from CARDMount, CARDCheck and
 * CARDFreeBlocks (fn_1_B8338 and the callers of fn_1_B800C): with a completion pending they end too. */
static void test_busy_spins_end(const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s/card_spins.raw", dir);
    new_card(path, 16, 0);
    fzgx_card_configure(0, path, "GFZP", "8P", 0);
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), READY);

    s32 r = BUSY;
    int n = 0;
    EQ(CARDCheckAsync(0, cb), READY);
    for (n = 0; n < SPIN_BOUND && (r = CARDCheck(0)) == BUSY; n++) {}
    EQ(r, READY);
    EQ(CARDCheckAsync(0, cb), READY);
    s32 bytes = 0, files = 0;
    for (n = 0; n < SPIN_BOUND && (r = CARDFreeBlocks(0, &bytes, &files)) == BUSY; n++) {}
    EQ(r, READY);
    EQ(files, 127);
    EQ(CARDCheckAsync(0, cb), READY);
    for (n = 0; n < SPIN_BOUND && (r = CARDUnmount(0)) == BUSY; n++) {}
    EQ(r, READY);

    /* CARDMount while another call of the slot is pending: it asks again until it can start. */
    EQ(run(CARDMountAsync(0, NULL, NULL, cb)), READY);
    EQ(CARDCheckAsync(0, cb), READY);
    for (n = 0; n < SPIN_BOUND && (r = fn_8002DFE0(0, NULL, NULL)) == BUSY; n++) {}
    EQ(r, READY);
    EQ(CARDUnmount(0), READY);
}

/* What the guard must not change: a caller that polls once or a few times between retraces sees BUSY
 * and gets its callback from the pump (or GetResultCode), never earlier. */
static void test_busy_polls_before_pump(const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s/card_polls.raw", dir);
    new_card(path, 16, 0);
    fzgx_card_configure(0, path, "GFZP", "8P", 0);
    cb_calls = 0;
    EQ(CARDMountAsync(0, NULL, NULL, cb), READY);
    u64 serial = 0;
    for (int i = 0; i < 16; i++) {
        EQ(CARDGetSerialNo(0, &serial), BUSY);
        EQ(CARDCheck(0), BUSY);
        EQ(CARDMountAsync(0, NULL, NULL, cb), BUSY);
    }
    EQ(cb_calls, 0);
    fzgx_card_pump();
    EQ(cb_calls, 1);
    EQ(CARDGetSerialNo(0, &serial), READY);
    /* a pump between polls starts the count again */
    for (int round = 0; round < 8; round++) {
        EQ(CARDCheckAsync(0, cb), READY);
        for (int i = 0; i < 100; i++) EQ(CARDCheck(0), BUSY);
        fzgx_card_pump();
    }
    EQ(cb_calls, 9);
    EQ(CARDUnmount(0), READY);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    test_mount(dir);
    test_files(dir);
    test_broken(dir);
    test_probe_cache(dir);
    test_force_wide(dir);
    test_session(dir);
    test_pal_serial_after_result(dir);
    test_pal_serial_while_pending(dir);
    test_busy_spins_end(dir);
    test_busy_polls_before_pump(dir);
    if (failures) {
        fprintf(stderr, "test_card_api: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_card_api: OK\n");
    return 0;
}
