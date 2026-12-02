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

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    test_mount(dir);
    test_files(dir);
    test_broken(dir);
    test_probe_cache(dir);
    if (failures) {
        fprintf(stderr, "test_card_api: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_card_api: OK\n");
    return 0;
}
