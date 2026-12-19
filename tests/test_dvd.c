/* Host tests for the DVD layer (src/platform/dvd) on the discs made by tests/make_dvd_fixture.py:
 * an ISO, its extraction, and the extraction with little-endian replacements. */
#include "dvd_port.h"
#include "os_port.h"

#include <dolphin/dvd.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

BOOL DVDOpen(const char *fileName, DVDFileInfo *fileInfo);
BOOL DVDFastOpen(s32 entrynum, DVDFileInfo *fileInfo);
BOOL DVDClose(DVDFileInfo *fileInfo);
s32 DVDConvertPathToEntrynum(const char *pathPtr);
BOOL DVDConvertEntrynumToPath(s32 entrynum, char *path, u32 maxlen);
BOOL DVDChangeDir(const char *dirName);
BOOL DVDGetCurrentDir(char *path, u32 maxlen);
s32 DVDReadPrio(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset, s32 prio);
BOOL DVDReadAsyncPrio(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset, DVDCallback callback, s32 prio);
BOOL DVDReadAbsAsyncPrio(DVDCommandBlock *block, void *addr, s32 length, s32 offset, DVDCBCallback callback, s32 prio);
s32 DVDGetCommandBlockStatus(const DVDCommandBlock *block);
s32 DVDGetDriveStatus(void);
BOOL DVDCancelAsync(DVDCommandBlock *block, DVDCBCallback callback);
DVDDiskID *DVDGetCurrentDiskID(void);

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define EQ(a, b) do { long _a = (long)(a), _b = (long)(b); if (_a != _b) { fprintf(stderr, "%s:%d: %s == %ld, expected %ld\n", __FILE__, __LINE__, #a, _a, _b); failures++; } } while (0)

static const char *g_dir;

static unsigned char *slurp(const char *rel, long *size)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", g_dir, rel);
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    *size = ftell(f);
    rewind(f);
    unsigned char *buf = malloc((size_t)*size + 1);
    if (fread(buf, 1, (size_t)*size, f) != (size_t)*size) { free(buf); buf = NULL; }
    fclose(f);
    return buf;
}

static void quiet(const char *text) { (void)text; }

/* Whole disc through absolute reads, in uneven chunks that straddle file boundaries. */
static unsigned char *read_disc(long size)
{
    unsigned char *buf = calloc(1, (size_t)size);
    DVDCommandBlock block;
    memset(&block, 0, sizeof block);
    long off = 0, step = 777;
    while (off < size) {
        long n = off + step > size ? size - off : step;
        CHECK(DVDReadAbsAsyncPrio(&block, buf + off, (s32)n, (s32)off, NULL, 1));
        while (DVDGetCommandBlockStatus(&block) != 0) {}
        EQ(block.transferredSize, n);
        off += n;
        step = step * 3 % 5000 + 64;
    }
    return buf;
}

static int g_calls;
static s32 g_result;
static DVDFileInfo *g_fi;
static void on_read(s32 result, DVDFileInfo *fi) { g_calls++; g_result = result; g_fi = fi; }

static void test_paths(void)
{
    s32 a = DVDConvertPathToEntrynum("/a.bin");
    CHECK(a > 0);
    EQ(DVDConvertPathToEntrynum("a.bin"), a);               /* relative to the root */
    EQ(DVDConvertPathToEntrynum("/SUB/b.BIN"), DVDConvertPathToEntrynum("/Sub/b.bin"));
    CHECK(DVDConvertPathToEntrynum("/Sub/b.bin") > 0);
    EQ(DVDConvertPathToEntrynum("/nope"), -1);
    EQ(DVDConvertPathToEntrynum("/a.bin/x"), -1);           /* a file is not a directory */
    CHECK(DVDChangeDir("Sub/Deep"));
    char path[64];
    CHECK(DVDGetCurrentDir(path, sizeof path));
    CHECK(!strcmp(path, "/Sub/Deep"));
    CHECK(DVDConvertPathToEntrynum("c.dat") > 0);
    EQ(DVDConvertPathToEntrynum("../b.bin"), DVDConvertPathToEntrynum("/Sub/b.bin"));
    EQ(DVDConvertPathToEntrynum("../../a.bin"), a);
    EQ(DVDConvertPathToEntrynum("/../a.bin"), a);           /* .. of the root is the root */
    CHECK(!DVDChangeDir("c.dat"));                          /* not a directory */
    CHECK(DVDChangeDir("/"));
    CHECK(DVDConvertEntrynumToPath(DVDConvertPathToEntrynum("sub/deep/C.DAT"), path, sizeof path));
    CHECK(!strcmp(path, "/Sub/Deep/c.dat"));
    CHECK(!DVDConvertEntrynumToPath(a, path, 4));            /* does not fit */
    DVDFileInfo fi;
    CHECK(!DVDOpen("/Sub", &fi));                           /* a directory */
    CHECK(!DVDOpen("/missing.bin", &fi));
    CHECK(!DVDFastOpen(9999, &fi));
    CHECK(!memcmp(DVDGetCurrentDiskID()->gameName, "GFZE", 4));
    CHECK(!memcmp(DVDGetCurrentDiskID()->company, "01", 2));
}

static int g_read_hook_calls;
static void read_hook(void) { g_read_hook_calls++; }

static void test_reads(const unsigned char *disc)
{
    DVDFileInfo fi;
    g_read_hook_calls = 0;
    fzgx_dvd_set_read_hook(read_hook);
    CHECK(DVDOpen("/Sub/b.bin", &fi));
    EQ(fi.length, 5000);
    long size;
    unsigned char *want = slurp("plain/files/Sub/b.bin", &size);
    _Alignas(32) static unsigned char buf[8192];
    EQ(DVDReadPrio(&fi, buf, 4992, 0, 2), 4992);
    CHECK(!memcmp(buf, want, 4992));
    EQ(DVDReadPrio(&fi, buf, 32, 4992, 2), 32);              /* past the end: the next disc bytes */
    CHECK(!memcmp(buf, disc + fi.startAddr + 4992, 32));
    EQ(DVDReadPrio(&fi, buf, 32, 5001, 2), -1);              /* starts past the end */
    EQ(g_read_hook_calls, 2);                                /* once per read queued, the refused one not counted */
    fzgx_dvd_set_read_hook(NULL);
    free(want);
    CHECK(DVDClose(&fi));

    /* Asynchronous: the callback comes from the pump, not from the I/O thread. */
    CHECK(DVDOpen("a.bin", &fi));
    g_calls = 0;
    CHECK(DVDReadAsyncPrio(&fi, buf, 96, 0, on_read, 0));
    while (DVDGetCommandBlockStatus(&fi.cb) != 0) {}
    EQ(g_calls, 0);
    fzgx_dvd_pump();
    EQ(g_calls, 1);
    EQ(g_result, 96);
    CHECK(g_fi == &fi);
    CHECK(!memcmp(buf, disc + fi.startAddr, 96));
    EQ(DVDGetDriveStatus(), 0);

    /* The deterministic mode: the read is done when the call returns, the callback still waits for the pump. */
    fzgx_dvd_set_deterministic(1);
    g_calls = 0;
    memset(buf, 0xEE, 96);
    CHECK(DVDReadAsyncPrio(&fi, buf, 96, 0, on_read, 0));
    EQ(DVDGetCommandBlockStatus(&fi.cb), 0);
    CHECK(!memcmp(buf, disc + fi.startAddr, 96));
    EQ(g_calls, 0);
    EQ(DVDGetDriveStatus(), 0); /* which pumps */
    EQ(g_calls, 1);
    EQ(g_result, 96);
    memset(buf, 0xEE, 64);
    EQ(DVDReadPrio(&fi, buf, 64, 32, 2), 64);
    CHECK(!memcmp(buf, disc + fi.startAddr + 32, 64));
    fzgx_dvd_set_deterministic(0);

    /* A game loop that polls the drive status until its callback ran, with no retrace between:
     * the status call delivers the callback. */
    g_calls = 0;
    CHECK(DVDReadAsyncPrio(&fi, buf, 64, 32, on_read, 2));
    for (long spins = 0; g_calls == 0 && spins < 100000000L; spins++) (void)DVDGetDriveStatus();
    EQ(g_calls, 1);
    EQ(g_result, 64);
    CHECK(!memcmp(buf, disc + fi.startAddr + 32, 64));

    /* Many queued reads, one cancelled: every callback exactly once, cancelled or complete. */
    enum { N = 40 };
    static DVDFileInfo many[N];
    static unsigned char bufs[N][512];
    DVDOpen("/Sub/b.bin", &many[0]);
    for (int i = 1; i < N; i++) many[i] = many[0];
    g_calls = 0;
    for (int i = 0; i < N; i++) CHECK(DVDReadAsyncPrio(&many[i], bufs[i], 512, 512 * (i % 9), on_read, 3));
    CHECK(DVDCancelAsync(&many[N - 1].cb, NULL));
    int done = 0;
    while (done < N) {
        done = 0;
        for (int i = 0; i < N; i++) {
            s32 st = DVDGetCommandBlockStatus(&many[i].cb);
            done += st == 0 || st == 10;
        }
    }
    fzgx_dvd_pump();
    EQ(g_calls, N);
    s32 last = DVDGetCommandBlockStatus(&many[N - 1].cb);
    CHECK(last == 10 || last == 0);
    for (int i = 0; i < N - 1; i++) CHECK(!memcmp(bufs[i], disc + many[i].startAddr + 512 * (i % 9), 512));
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    g_dir = argv[1];
    fzgx_os_set_report(quiet);
    char path[1024];

    snprintf(path, sizeof path, "%s/none", g_dir);
    EQ(fzgx_dvd_mount(path), FZGX_DVD_E_IO);
    EQ(DVDGetDriveStatus(), 4);

    long iso_size;
    unsigned char *iso = slurp("disc.iso", &iso_size);
    CHECK(iso != NULL);
    snprintf(path, sizeof path, "%s/disc.iso", g_dir);
    EQ(fzgx_dvd_mount(path), 0);
    unsigned char *from_iso = read_disc(iso_size);
    CHECK(!memcmp(from_iso, iso, (size_t)iso_size));
    test_paths();
    test_reads(iso);

    /* The extracted folder gives the same bytes everywhere, gaps included. */
    snprintf(path, sizeof path, "%s/plain", g_dir);
    EQ(fzgx_dvd_mount(path), 0);
    EQ(fzgx_dvd_le_count(), 0);
    unsigned char *from_folder = read_disc(iso_size);
    for (long i = 0; i < iso_size; i++) {
        if (from_folder[i] != iso[i]) {
            fprintf(stderr, "folder differs from the image at 0x%lx\n", i);
            failures++;
            break;
        }
    }
    test_paths();
    test_reads(iso);

    /* Little-endian replacements: a same-size copy is used, a resized one ignored. */
    snprintf(path, sizeof path, "%s/le", g_dir);
    EQ(fzgx_dvd_mount(path), 0);
    EQ(fzgx_dvd_le_count(), 1);
    DVDFileInfo fi;
    _Alignas(32) static unsigned char buf[256];
    long n;
    CHECK(DVDOpen("/conv.bin", &fi));
    EQ(DVDReadPrio(&fi, buf, 256, 0, 2), 256);
    unsigned char *conv = slurp("le/le/files/conv.bin", &n);
    CHECK(conv && !memcmp(buf, conv, 256));
    CHECK(DVDOpen("/grow.bin", &fi));
    EQ(DVDReadPrio(&fi, buf, 40, 0, 2), 40);
    unsigned char *grow = slurp("plain/files/grow.bin", &n);
    CHECK(grow && !memcmp(buf, grow, 40));

    fzgx_dvd_unmount();
    EQ(DVDGetDriveStatus(), 4);
    free(iso); free(from_iso); free(from_folder); free(conv); free(grow);
    if (failures) {
        fprintf(stderr, "test_dvd: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_dvd: OK\n");
    return 0;
}
