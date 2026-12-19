/*
 * The SDK's DVD library for the port.
 *
 * Every read, by file or by absolute disc offset, is queued by priority (0 first, FIFO within a
 * priority) for one I/O thread, which reads through dvdfs_read and never runs game code. The
 * game's DVDCommandBlock is the queue node, as in the SDK. Completions are handed back to the
 * game thread: callbacks run from fzgx_dvd_pump(), and a synchronous read waits with the CPU
 * given to the other game threads (fzgx_os_block_begin/end), as the console's main thread slept
 * while the drive worked.
 */
#include <pthread.h>
#include <stdbool.h>
#include <string.h>

#include "dvd_fs.h"
#include "fzgx_platform.h"
#include "dvd_port.h"
#include "os_port.h"

#include <dolphin/dvd.h>

/* SDK prototypes the decomp's dvd.h does not carry. */
void DVDInit(void);
BOOL DVDOpen(const char *fileName, DVDFileInfo *fileInfo);
BOOL DVDFastOpen(s32 entrynum, DVDFileInfo *fileInfo);
BOOL DVDClose(DVDFileInfo *fileInfo);
s32 DVDConvertPathToEntrynum(const char *pathPtr);
BOOL DVDConvertEntrynumToPath(s32 entrynum, char *path, u32 maxlen);
BOOL DVDChangeDir(const char *dirName);
BOOL DVDGetCurrentDir(char *path, u32 maxlen);
s32 DVDReadPrio(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset, s32 prio);
s32 DVDRead(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset);
BOOL DVDReadAsyncPrio(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset, DVDCallback callback, s32 prio);
BOOL DVDReadAsync(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset, DVDCallback callback);
BOOL DVDReadAbsAsyncPrio(DVDCommandBlock *block, void *addr, s32 length, s32 offset, DVDCBCallback callback, s32 prio);
s32 DVDGetCommandBlockStatus(const DVDCommandBlock *block);
s32 DVDGetDriveStatus(void);
BOOL DVDCancelAsync(DVDCommandBlock *block, DVDCBCallback callback);
s32 DVDCancel(DVDCommandBlock *block);
s32 DVDGetTransferredSize(DVDFileInfo *fileInfo);
DVDDiskID *DVDGetCurrentDiskID(void);
BOOL DVDCheckDisk(void);
void OSReport(const char *msg, ...);
void fzgx_log_frame_chain(void) __attribute__((weak)); /* the launcher's, in the Switch build */

enum {
    DVD_STATE_FATAL_ERROR = -1,
    DVD_STATE_END = 0,
    DVD_STATE_BUSY = 1,
    DVD_STATE_WAITING = 2,
    DVD_STATE_NO_DISK = 4,
    DVD_STATE_CANCELED = 10,
};
enum { DVD_RESULT_FATAL_ERROR = -1, DVD_RESULT_CANCELED = -3 };
enum { DVD_COMMAND_READ = 1 };

#define NPRIO 4
#define MAX_CANCEL_CALLBACKS 16

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_work = PTHREAD_COND_INITIALIZER;   /* queue not empty, or stop */
static pthread_cond_t g_done = PTHREAD_COND_INITIALIZER;   /* a block finished */
static pthread_t g_thread;
static bool g_running, g_stop, g_mounted;
static bool g_det; /* the deterministic mode: every read is done at its call (fzgx_dvd_set_deterministic) */
static struct { DVDCommandBlock *head, *tail; } g_queue[NPRIO];
static DVDCommandBlock *g_current;
static bool g_cancel_current;
static DVDCommandBlock *g_completed_head, *g_completed_tail;
static struct { DVDCommandBlock *block; DVDCBCallback cb; } g_cancel_cbs[MAX_CANCEL_CALLBACKS];
static int32_t g_cwd;
static DVDDiskID g_disk_id;

/* --- queue (g_lock held) ---------------------------------------------------------------- */

static void enqueue(DVDCommandBlock *b, s32 prio)
{
    b->next = NULL;
    b->prev = g_queue[prio].tail;
    if (g_queue[prio].tail) g_queue[prio].tail->next = b;
    else g_queue[prio].head = b;
    g_queue[prio].tail = b;
    b->state = DVD_STATE_WAITING;
}

static bool dequeue(DVDCommandBlock *b)
{
    for (int p = 0; p < NPRIO; p++) {
        for (DVDCommandBlock *q = g_queue[p].head; q; q = q->next) {
            if (q != b) continue;
            if (b->prev) b->prev->next = b->next;
            else g_queue[p].head = b->next;
            if (b->next) b->next->prev = b->prev;
            else g_queue[p].tail = b->prev;
            b->next = b->prev = NULL;
            return true;
        }
    }
    return false;
}

static DVDCommandBlock *pop_best(void)
{
    for (int p = 0; p < NPRIO; p++) {
        DVDCommandBlock *b = g_queue[p].head;
        if (b) {
            dequeue(b);
            return b;
        }
    }
    return NULL;
}

/* Hands a finished block to the game thread; a block without callback needs nothing more. */
static void complete(DVDCommandBlock *b)
{
    bool cancel_cb = false;
    for (int i = 0; i < MAX_CANCEL_CALLBACKS; i++) cancel_cb |= g_cancel_cbs[i].block == b;
    if (b->callback || cancel_cb) {
        b->next = NULL;
        if (g_completed_tail) g_completed_tail->next = b;
        else g_completed_head = b;
        g_completed_tail = b;
    }
    pthread_cond_broadcast(&g_done);
}

/* --- I/O thread ------------------------------------------------------------------------- */

static void *io_thread(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&g_lock);
    for (;;) {
        DVDCommandBlock *b;
        while (!g_stop && !(b = pop_best())) pthread_cond_wait(&g_work, &g_lock);
        if (g_stop) break;
        g_current = b;
        g_cancel_current = false;
        b->state = DVD_STATE_BUSY;
        void *dst = b->addr;
        u32 len = b->length, off = b->offset;
        pthread_mutex_unlock(&g_lock);

        int rc = dvdfs_read(off, dst, len);

        pthread_mutex_lock(&g_lock);
        if (g_cancel_current) {
            b->state = DVD_STATE_CANCELED;
        } else if (rc != 0) {
            b->state = DVD_STATE_FATAL_ERROR;
            OSReport("DVD: read of %u bytes at disc offset 0x%x failed\n", len, off);
        } else {
            b->transferredSize = len;
            b->state = DVD_STATE_END;
        }
        g_current = NULL;
        complete(b);
    }
    pthread_mutex_unlock(&g_lock);
    return NULL;
}

int fzgx_dvd_mount(const char *path)
{
    fzgx_dvd_unmount();
    int rc = dvdfs_mount(path);
    if (rc) return rc;
    memcpy(&g_disk_id, g_disc.boot, sizeof g_disk_id);
    g_cwd = 0;
    g_stop = false;
    if (pthread_create(&g_thread, NULL, io_thread, NULL) != 0) {
        dvdfs_unmount();
        return FZGX_DVD_E_THREAD;
    }
    g_running = true;
    g_mounted = true;
    return 0;
}

void fzgx_dvd_unmount(void)
{
    if (g_running) {
        pthread_mutex_lock(&g_lock);
        g_stop = true;
        pthread_cond_broadcast(&g_work);
        pthread_mutex_unlock(&g_lock);
        pthread_join(g_thread, NULL);
        g_running = false;
    }
    pthread_mutex_lock(&g_lock);
    for (int p = 0; p < NPRIO; p++) g_queue[p].head = g_queue[p].tail = NULL;
    g_completed_head = g_completed_tail = NULL;
    memset(g_cancel_cbs, 0, sizeof g_cancel_cbs);
    g_mounted = false;
    pthread_mutex_unlock(&g_lock);
    dvdfs_unmount();
}

int fzgx_dvd_le_count(void) { return g_disc.le_count; }

static s32 result_of(const DVDCommandBlock *b)
{
    switch (b->state) {
    case DVD_STATE_END: return (s32)b->transferredSize;
    case DVD_STATE_CANCELED: return DVD_RESULT_CANCELED;
    default: return DVD_RESULT_FATAL_ERROR;
    }
}

void fzgx_dvd_pump(void)
{
    pthread_mutex_lock(&g_lock);
    DVDCommandBlock *list = g_completed_head;
    g_completed_head = g_completed_tail = NULL;
    pthread_mutex_unlock(&g_lock);
    while (list) {
        DVDCommandBlock *b = list;
        list = b->next;
        b->next = NULL;
        DVDCBCallback cancel_cb = NULL;
        pthread_mutex_lock(&g_lock);
        for (int i = 0; i < MAX_CANCEL_CALLBACKS; i++) {
            if (g_cancel_cbs[i].block == b) {
                cancel_cb = g_cancel_cbs[i].cb;
                g_cancel_cbs[i].block = NULL;
                g_cancel_cbs[i].cb = NULL;
            }
        }
        pthread_mutex_unlock(&g_lock);
        if (b->callback) b->callback(result_of(b), b);
        if (cancel_cb) cancel_cb(0, b);
    }
}

/* --- files and paths ------------------------------------------------------------------------ */

void DVDInit(void) { FZGX_TRACE_ONCE("DVDInit"); }

BOOL DVDCheckDisk(void) { return g_mounted; }

DVDDiskID *DVDGetCurrentDiskID(void) { return &g_disk_id; }
DVDDiskID *fn_80019C48(void) { return &g_disk_id; } /* DVDGetCurrentDiskID, by its address */

static void (*g_open_hook)(const char *path);

void fzgx_dvd_set_open_hook(void (*hook)(const char *path)) { g_open_hook = hook; }

static void (*g_read_hook)(void);
void fzgx_dvd_set_read_hook(void (*hook)(void)) { g_read_hook = hook; }

BOOL DVDFastOpen(s32 entrynum, DVDFileInfo *fileInfo)
{
    if (!g_mounted || entrynum < 0 || (u32)entrynum >= g_disc.nentries || g_disc.entries[entrynum].is_dir) return FALSE;
    FZGX_TRACE("DVDFastOpen(%d) = 0x%x bytes", (int)entrynum, (unsigned)g_disc.entries[entrynum].b);
    if (g_open_hook) {
        char path[256];
        if (dvdfs_path_of(entrynum, path, sizeof path)) g_open_hook(path);
    }
    memset(fileInfo, 0, sizeof *fileInfo);
    fileInfo->startAddr = g_disc.entries[entrynum].a;
    fileInfo->length = g_disc.entries[entrynum].b;
    fileInfo->cb.state = DVD_STATE_END;
    return TRUE;
}

BOOL DVDOpen(const char *fileName, DVDFileInfo *fileInfo)
{
    FZGX_TRACE("DVDOpen(%s)", fileName ? fileName : "(null)");
    s32 e = DVDConvertPathToEntrynum(fileName);
    if (e < 0) {
        OSReport("DVDOpen: no file '%s' on the disc\n", fileName ? fileName : "(null)");
        return FALSE;
    }
    return DVDFastOpen(e, fileInfo);
}

BOOL DVDClose(DVDFileInfo *fileInfo)
{
    (void)fileInfo;
    return TRUE;
}

s32 DVDConvertPathToEntrynum(const char *pathPtr)
{
    /* Callers that test the result themselves (avfile.c's loader) report nothing on a miss: name the
       first few misses here, with the directory a relative path was looked up in. */
    static int misses;
    s32 e = g_mounted ? dvdfs_lookup(pathPtr, g_cwd) : -1;
    if (e < 0 && misses < 16) {
        misses++;
        OSReport("DVDConvertPathToEntrynum: no '%s' (mounted %d, current directory entry %d)\n",
                 pathPtr ? pathPtr : "(null)", (int)g_mounted, (int)g_cwd);
    }
    return e;
}

BOOL DVDConvertEntrynumToPath(s32 entrynum, char *path, u32 maxlen)
{
    return g_mounted && dvdfs_path_of(entrynum, path, maxlen);
}

BOOL DVDChangeDir(const char *dirName)
{
    s32 e = DVDConvertPathToEntrynum(dirName);
    if (e < 0 || !g_disc.entries[e].is_dir) return FALSE;
    g_cwd = e;
    return TRUE;
}

BOOL DVDGetCurrentDir(char *path, u32 maxlen)
{
    return g_mounted && dvdfs_path_of(g_cwd, path, maxlen);
}

/* --- reads --------------------------------------------------------------------------------- */

static void file_callback(s32 result, DVDCommandBlock *block)
{
    DVDFileInfo *fi = (DVDFileInfo *)block; /* the command block is the first member */
    if (fi->callback) fi->callback(result, fi);
}

static BOOL submit(DVDCommandBlock *b, void *addr, s32 length, u32 disc_offset, DVDCBCallback cb, s32 prio)
{
    if (!g_mounted || length < 0 || !addr) return FALSE;
    if (g_read_hook) g_read_hook();
    if (length >= 0x1000) { /* reads of 4 KB and more: a movie or a bank streaming in shows up in the log */
        static unsigned big;
        if (big++ < 600) FZGX_TRACE("DVD read %d bytes at disc offset 0x%x", (int)length, (unsigned)disc_offset);
    }
    if (!fzgx_platform_writable(addr, (unsigned long)length)) {
        /* A destination the game computed wrong (a pointer cut to 32 bits, a bad view): refuse it
         * here, where the caller is known, instead of letting the FS service fault on it. */
        OSReport("DVD: read of %d bytes at disc offset 0x%x into %p refused: not writable memory\n", (int)length,
                 (unsigned)disc_offset, addr);
        if (fzgx_log_frame_chain) fzgx_log_frame_chain();
        return FALSE;
    }
    if (prio < 0 || prio >= NPRIO) prio = 2;
    pthread_mutex_lock(&g_lock);
    if (b->state == DVD_STATE_BUSY || b->state == DVD_STATE_WAITING) {
        pthread_mutex_unlock(&g_lock);
        return FALSE; /* the block is already in use */
    }
    b->command = DVD_COMMAND_READ;
    b->addr = addr;
    b->length = (u32)length;
    b->offset = disc_offset;
    b->transferredSize = 0;
    b->callback = cb;
    if (g_det) {
        /* The read is done here and now: its state never changes behind the game's back, and its callback
         * runs at the next pump (the next retrace, or the game's next status poll), whatever the disc took. */
        b->state = DVD_STATE_BUSY;
        pthread_mutex_unlock(&g_lock);
        int rc = dvdfs_read(disc_offset, addr, (u32)length);
        pthread_mutex_lock(&g_lock);
        if (rc != 0) {
            b->state = DVD_STATE_FATAL_ERROR;
            OSReport("DVD: read of %d bytes at disc offset 0x%x failed\n", (int)length, (unsigned)disc_offset);
        } else {
            b->transferredSize = (u32)length;
            b->state = DVD_STATE_END;
        }
        complete(b);
        pthread_mutex_unlock(&g_lock);
        return TRUE;
    }
    enqueue(b, prio);
    pthread_cond_signal(&g_work);
    pthread_mutex_unlock(&g_lock);
    return TRUE;
}

void fzgx_dvd_set_deterministic(int on)
{
    pthread_mutex_lock(&g_lock);
    g_det = on != 0;
    pthread_mutex_unlock(&g_lock);
}

static bool file_range_ok(const DVDFileInfo *fi, s32 length, s32 offset)
{
    /* Reads may run past the end of the file (games read whole 32-byte blocks): the bytes that
     * follow on the disc come back, as on the console. Only the start must be in the file. */
    return offset >= 0 && length >= 0 && (u32)offset <= fi->length;
}

BOOL DVDReadAsyncPrio(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset, DVDCallback callback, s32 prio)
{
    if (!fileInfo || !file_range_ok(fileInfo, length, offset)) return FALSE;
    fileInfo->callback = callback;
    return submit(&fileInfo->cb, addr, length, fileInfo->startAddr + (u32)offset, file_callback, prio);
}

BOOL DVDReadAsync(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset, DVDCallback callback)
{
    return DVDReadAsyncPrio(fileInfo, addr, length, offset, callback, 2);
}

BOOL DVDReadAbsAsyncPrio(DVDCommandBlock *block, void *addr, s32 length, s32 offset, DVDCBCallback callback, s32 prio)
{
    if (!block || offset < 0) return FALSE;
    return submit(block, addr, length, (u32)offset, callback, prio);
}

/* Waits for a block to leave the queue and the drive. The CPU goes to the other game threads
 * meanwhile, as on the console. */
static void wait_block(const DVDCommandBlock *b)
{
    fzgx_os_block_begin();
    pthread_mutex_lock(&g_lock);
    while (b->state == DVD_STATE_BUSY || b->state == DVD_STATE_WAITING) pthread_cond_wait(&g_done, &g_lock);
    pthread_mutex_unlock(&g_lock);
    fzgx_os_block_end();
}

s32 DVDReadPrio(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset, s32 prio)
{
    if (!fileInfo || !file_range_ok(fileInfo, length, offset)) return DVD_RESULT_FATAL_ERROR;
    if (!submit(&fileInfo->cb, addr, length, fileInfo->startAddr + (u32)offset, NULL, prio)) return DVD_RESULT_FATAL_ERROR;
    wait_block(&fileInfo->cb);
    return result_of(&fileInfo->cb);
}

s32 DVDRead(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset)
{
    return DVDReadPrio(fileInfo, addr, length, offset, 2);
}

s32 DVDGetCommandBlockStatus(const DVDCommandBlock *block)
{
    pthread_mutex_lock(&g_lock);
    s32 s = block->state;
    pthread_mutex_unlock(&g_lock);
    return s;
}

/* Finished reads are delivered first: on the console the drive's interrupt ran their callbacks
 * as soon as they ended, and the game polls this status until a callback has cleared its flag,
 * without waiting for a retrace (fn_80006354 in game_main_disc.c). */
s32 DVDGetDriveStatus(void)
{
    if (!g_mounted) return DVD_STATE_NO_DISK;
    fzgx_dvd_pump();
    pthread_mutex_lock(&g_lock);
    bool busy = g_current != NULL;
    for (int p = 0; p < NPRIO && !busy; p++) busy = g_queue[p].head != NULL;
    pthread_mutex_unlock(&g_lock);
    return busy ? DVD_STATE_BUSY : DVD_STATE_END;
}

s32 DVDGetTransferredSize(DVDFileInfo *fileInfo)
{
    return (s32)fileInfo->cb.transferredSize;
}

/* A queued block is dropped at once; the block being read finishes its transfer and is reported
 * cancelled. The block's callback gets DVD_RESULT_CANCELED, then `callback` gets 0, both from the
 * pump. A block that is not queued or running is left alone. */
BOOL DVDCancelAsync(DVDCommandBlock *block, DVDCBCallback callback)
{
    if (!block) return FALSE;
    pthread_mutex_lock(&g_lock);
    bool queued = dequeue(block), running = block == g_current;
    if (callback && (queued || running)) {
        int i = 0;
        while (i < MAX_CANCEL_CALLBACKS && g_cancel_cbs[i].block) i++;
        if (i < MAX_CANCEL_CALLBACKS) {
            g_cancel_cbs[i].block = block;
            g_cancel_cbs[i].cb = callback;
        }
    }
    if (queued) {
        block->state = DVD_STATE_CANCELED;
        complete(block);
    } else if (running) {
        g_cancel_current = true;
    }
    pthread_mutex_unlock(&g_lock);
    return TRUE;
}

s32 DVDCancel(DVDCommandBlock *block)
{
    DVDCancelAsync(block, NULL);
    wait_block(block);
    return block->state == DVD_STATE_CANCELED || block->state == DVD_STATE_END ? 0 : -1;
}
