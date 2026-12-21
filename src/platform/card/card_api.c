/*
 * The SDK's CARD API (prototypes in the decomp's dolphin/card.h) over a Dolphin raw card image
 * (gcmc.c). Every call works on the image in memory and writes the file back after each change,
 * so a crash loses at most the operation in progress.
 *
 * Asynchronous calls do their work at once but report it later: the result code reads BUSY and
 * the callback runs from fzgx_card_pump(), as the SDK's would from an interrupt after the call
 * returned. A call made while one is pending returns BUSY, as in the SDK.
 */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "card_port.h"
#include "gcmc.h"

#include <dolphin/card.h>
#include <dolphin/dvd.h>

#define NUM_CHANS 2
#define SECS_1970_TO_2000 946684800u
/* BUSY answers in a row, with no completion between, after which the pending one is delivered. */
#define BUSY_SPIN_LIMIT 4096u

typedef struct slot {
    char path[512];
    uint8_t game[4], maker[2];
    uint16_t encoding;
    bool configured;
    bool mounted;
    bool unreadable;         /* mounted, but the file is not a card image: only format helps */
    gcmc mc;
    s32 result;              /* what CARDGetResultCode reports */
    bool pending;
    s32 pending_result;
    CARDCallback pending_cb;
    unsigned busy_polls;     /* BUSY answers since the pending operation was queued */
    s32 xferred;             /* bytes of the last read or write (CARDGetXferredBytes) */
    DVDDiskID disk_id;       /* what CARDGetDiskID hands out: game and maker codes */
    s32 probed_mbits;        /* size a probe of the unmounted card read, 0 until one succeeds */
} slot;

static slot g_slots[NUM_CHANS];
static bool g_session;

void fzgx_card_set_session(int on) { g_session = on != 0; }

static uint32_t clock_utc(void)
{
    time_t t = time(NULL);
    return t > (time_t)SECS_1970_TO_2000 ? (uint32_t)(t - SECS_1970_TO_2000) : 0;
}

static uint32_t (*g_now)(void) = clock_utc;

void fzgx_card_set_clock(uint32_t (*now)(void)) { g_now = now ? now : clock_utc; }

void fzgx_card_configure(int chan, const char *path, const char game[4], const char maker[2],
                         uint16_t encoding)
{
    if (chan < 0 || chan >= NUM_CHANS) return;
    slot *s = &g_slots[chan];
    if (s->mounted) gcmc_free(&s->mc);
    memset(s, 0, sizeof *s);
    if (!path || strlen(path) >= sizeof s->path) return;
    strcpy(s->path, path);
    memcpy(s->game, game, 4);
    memcpy(s->maker, maker, 2);
    s->encoding = encoding;
    s->configured = true;
}

static s32 from_gcmc(int rc)
{
    switch (rc) {
    case GCMC_OK: return FZGX_CARD_RESULT_READY;
    case GCMC_E_EXIST: return FZGX_CARD_RESULT_EXIST;
    case GCMC_E_NOENT: return FZGX_CARD_RESULT_NOENT;
    case GCMC_E_SPACE: return FZGX_CARD_RESULT_INSSPACE;
    case GCMC_E_NOFILE: return FZGX_CARD_RESULT_NOFILE;
    case GCMC_E_RANGE: return FZGX_CARD_RESULT_LIMIT;
    case GCMC_E_NAME: return FZGX_CARD_RESULT_NAMETOOLONG;
    case GCMC_E_IO: return FZGX_CARD_RESULT_IOERROR;
    case GCMC_E_HEADER:
    case GCMC_E_DIR:
    case GCMC_E_BAT:
    case GCMC_E_SIZE: return FZGX_CARD_RESULT_BROKEN;
    default: return FZGX_CARD_RESULT_FATAL_ERROR;
    }
}

static void pump_one(s32 chan);

/* Whether a call must answer BUSY. The SDK finishes an operation from an interrupt, whereas here the
 * retrace hook does, and a game thread that spins on BUSY (the memory card code loops on CARDMount,
 * CARDCheck, CARDFreeBlocks and, in the PAL game, CARDGetSerialNo) holds the only CPU, so no retrace
 * would come. After BUSY_SPIN_LIMIT answers in a row the completion is delivered as the interrupt
 * would have done; a caller that polls between retraces never gets there. */
static bool slot_busy(s32 chan)
{
    slot *s = &g_slots[chan];
    if (!s->pending) return false;
    if (++s->busy_polls < BUSY_SPIN_LIMIT) return true;
    pump_one(chan);
    return s->pending;
}

/* The slot of a call that needs a mounted card, or an error code in *err. */
static slot *mounted_slot_any(s32 chan, s32 *err)
{
    if (chan < 0 || chan >= NUM_CHANS) {
        *err = FZGX_CARD_RESULT_FATAL_ERROR;
        return NULL;
    }
    slot *s = &g_slots[chan];
    if (slot_busy(chan)) {
        *err = FZGX_CARD_RESULT_BUSY;
        return NULL;
    }
    if (!s->mounted) {
        *err = FZGX_CARD_RESULT_NOCARD;
        return NULL;
    }
    return s;
}

/* Same, and the image must be readable. */
static slot *mounted_slot(s32 chan, s32 *err)
{
    slot *s = mounted_slot_any(chan, err);
    if (s && s->unreadable) {
        *err = s->result = FZGX_CARD_RESULT_BROKEN;
        return NULL;
    }
    return s;
}

static s32 save(slot *s)
{
    s->probed_mbits = 0;
    if (g_session) return FZGX_CARD_RESULT_READY; /* the image in memory is the card: the file is never written */
    return gcmc_save(&s->mc, s->path) == GCMC_OK ? FZGX_CARD_RESULT_READY : FZGX_CARD_RESULT_IOERROR;
}

void (*fzgx_card_trace)(const char *call, int result);

static void trace_call(const char *call, s32 result)
{
    if (fzgx_card_trace) fzgx_card_trace(call, (int)result);
}

#define finish_sync(s, result) finish_sync_(__func__, (s), (result))
#define finish_async(s, result, cb) finish_async_(__func__, (s), (result), (cb))

static s32 finish_sync_(const char *call, slot *s, s32 result)
{
    trace_call(call, result);
    s->result = result;
    return result;
}

static s32 finish_async_(const char *call, slot *s, s32 result, CARDCallback cb)
{
    trace_call(call, result);
    s->pending = true;
    s->busy_polls = 0;
    s->pending_result = result;
    s->pending_cb = cb;
    s->result = FZGX_CARD_RESULT_BUSY;
    return FZGX_CARD_RESULT_READY;
}

static void pump_one(s32 chan)
{
    slot *s = &g_slots[chan];
    if (!s->pending) return;
    s->pending = false;
    s->result = s->pending_result;
    CARDCallback cb = s->pending_cb;
    s->pending_cb = NULL;
    if (cb) cb(chan, s->result);
}

void fzgx_card_pump(void)
{
    for (s32 c = 0; c < NUM_CHANS; c++) pump_one(c);
}

/* A file this game may use: its own, or one marked public. */
static bool own_file(const slot *s, const gcmc_entry *e)
{
    return !memcmp(e->gamecode, s->game, 4) && !memcmp(e->maker, s->maker, 2);
}

static bool name_fits(const char *name)
{
    return name && memchr(name, 0, GCMC_NAME_LEN + 1) != NULL;
}

/* --- mount, check, format ---------------------------------------------------------------- */

s32 CARDProbeEx(s32 chan, s32 *memSize, s32 *sectorSize)
{
    if (chan < 0 || chan >= NUM_CHANS) return FZGX_CARD_RESULT_FATAL_ERROR;
    slot *s = &g_slots[chan];
    if (!s->configured) return FZGX_CARD_RESULT_NOCARD;
    if (s->mounted) {
        if (memSize) *memSize = gcmc_size_mbits(&s->mc);
    } else if (s->probed_mbits) {
        if (memSize) *memSize = s->probed_mbits;
    } else {
        /* The game probes every frame while a card is not mounted, and loading the image reads the
         * whole file from the SD: keep the size, the only thing a probe reports. Only this layer
         * writes the file (save() forgets it). */
        gcmc t;
        if (gcmc_load(&t, s->path, NULL) == GCMC_OK) {
            s->probed_mbits = gcmc_size_mbits(&t);
            if (memSize) *memSize = s->probed_mbits;
            gcmc_free(&t);
        } else {
            FILE *f = fopen(s->path, "rb");
            if (!f) return FZGX_CARD_RESULT_NOCARD;
            fclose(f);
            if (memSize) *memSize = 0; /* present but unreadable: mount will say BROKEN */
        }
    }
    if (sectorSize) *sectorSize = FZGX_CARD_SECTOR_SIZE;
    return FZGX_CARD_RESULT_READY;
}

/* A virtual card is never pulled out, so the detach callback is never called. */
s32 CARDMountAsync(s32 chan, void *workArea, CARDCallback detachCallback, CARDCallback attachCallback)
{
    (void)workArea;
    (void)detachCallback;
    if (chan < 0 || chan >= NUM_CHANS) return FZGX_CARD_RESULT_FATAL_ERROR;
    slot *s = &g_slots[chan];
    if (slot_busy(chan)) return FZGX_CARD_RESULT_BUSY;
    if (!s->configured) return finish_sync(s, FZGX_CARD_RESULT_NOCARD);
    if (s->mounted)
        return finish_async(s, s->unreadable ? FZGX_CARD_RESULT_BROKEN : FZGX_CARD_RESULT_READY, attachCallback);

    int repaired = 0;
    int rc = gcmc_load(&s->mc, s->path, &repaired);
    s32 result;
    if (rc == GCMC_OK) {
        s->mounted = true;
        if (gcmc_encoding(&s->mc) != s->encoding) result = FZGX_CARD_RESULT_ENCODING;
        else if (gcmc_check(&s->mc) != GCMC_OK) result = FZGX_CARD_RESULT_BROKEN;
        else result = repaired ? save(s) : FZGX_CARD_RESULT_READY;
    } else if (rc == GCMC_E_IO) {
        FILE *f = fopen(s->path, "rb");
        if (f) fclose(f);
        result = f ? FZGX_CARD_RESULT_IOERROR : FZGX_CARD_RESULT_NOCARD;
    } else if (rc == GCMC_E_NOMEM || rc == GCMC_E_ARG) {
        result = FZGX_CARD_RESULT_FATAL_ERROR;
    } else {
        /* Not a card image: mounted as broken, the file left untouched, so the game can offer
         * to format it. */
        result = FZGX_CARD_RESULT_BROKEN;
        s->mounted = true;
        s->unreadable = true;
    }
    return finish_async(s, result, attachCallback);
}

s32 CARDUnmount(s32 chan)
{
    if (chan < 0 || chan >= NUM_CHANS) return FZGX_CARD_RESULT_FATAL_ERROR;
    slot *s = &g_slots[chan];
    if (s->pending) pump_one(chan);
    if (s->mounted) gcmc_free(&s->mc);
    s->mounted = false;
    s->unreadable = false;
    return finish_sync(s, s->configured ? FZGX_CARD_RESULT_READY : FZGX_CARD_RESULT_NOCARD);
}

static s32 check_now(slot *s)
{
    int rc = gcmc_check(&s->mc);
    if (rc == GCMC_OK) return FZGX_CARD_RESULT_READY;
    if (rc != GCMC_E_BAT) return FZGX_CARD_RESULT_BROKEN;
    int fixed = gcmc_repair(&s->mc);
    if (fixed < 0 || gcmc_check(&s->mc) != GCMC_OK) return FZGX_CARD_RESULT_BROKEN;
    return save(s);
}

s32 CARDCheckExAsync(s32 chan, s32 *xferBytes, CARDCallback callback)
{
    s32 err;
    slot *s = mounted_slot(chan, &err);
    if (!s) return err;
    if (xferBytes) *xferBytes = 0;
    if (gcmc_encoding(&s->mc) != s->encoding) return finish_async(s, FZGX_CARD_RESULT_ENCODING, callback);
    return finish_async(s, check_now(s), callback);
}

s32 CARDCheckAsync(s32 chan, CARDCallback callback) { return CARDCheckExAsync(chan, NULL, callback); }

s32 CARDCheck(s32 chan)
{
    s32 err;
    slot *s = mounted_slot(chan, &err);
    if (!s) return err;
    if (gcmc_encoding(&s->mc) != s->encoding) return finish_sync(s, FZGX_CARD_RESULT_ENCODING);
    return finish_sync(s, check_now(s));
}

s32 CARDFormatAsync(s32 chan, CARDCallback callback)
{
    s32 err;
    slot *s = mounted_slot_any(chan, &err);
    if (!s) return err;
    /* Keep the size of a readable card; an unreadable file becomes a 251-block card. */
    uint16_t mbits = s->unreadable ? 16 : gcmc_size_mbits(&s->mc);
    gcmc fresh;
    int rc = gcmc_format(&fresh, mbits, s->encoding, (uint64_t)g_now() * 40500000u);
    if (rc != GCMC_OK) return finish_async(s, from_gcmc(rc), callback);
    gcmc_free(&s->mc);
    s->mc = fresh;
    s->unreadable = false;
    return finish_async(s, save(s), callback);
}

/* --- information --------------------------------------------------------------------------- */

s32 CARDFreeBlocks(s32 chan, s32 *byteNotUsed, s32 *filesNotUsed)
{
    s32 err;
    slot *s = mounted_slot(chan, &err);
    if (!s) return err;
    int blocks, files;
    gcmc_free_blocks(&s->mc, &blocks, &files);
    if (byteNotUsed) *byteNotUsed = blocks * FZGX_CARD_SECTOR_SIZE;
    if (filesNotUsed) *filesNotUsed = files;
    return finish_sync(s, FZGX_CARD_RESULT_READY);
}

s32 CARDGetSerialNo(s32 chan, u64 *serialNo)
{
    s32 err;
    slot *s = mounted_slot(chan, &err);
    if (!s) return err;
    if (serialNo) *serialNo = gcmc_serial(&s->mc);
    return finish_sync(s, FZGX_CARD_RESULT_READY);
}

s32 CARDGetResultCode(s32 chan)
{
    if (chan < 0 || chan >= NUM_CHANS) return FZGX_CARD_RESULT_FATAL_ERROR;
    pump_one(chan);
    return g_slots[chan].result;
}

/* Offsets of the banner, icons and data inside a file, from its image address and formats:
 * banner C8 96x32 + 256-colour palette, or RGB5A3 96x32; each icon C8 32x32 (shared palette
 * after the last icon), RGB5A3 32x32, or C8 32x32 followed by its own palette (format 3). */
static void icon_offsets(CARDStat *st)
{
    u32 off = st->iconAddr;
    if (off == GCMC_NO_ADDR) {
        st->offsetBanner = st->offsetBannerTlut = st->offsetIconTlut = GCMC_NO_ADDR;
        for (int i = 0; i < 8; i++) st->offsetIcon[i] = GCMC_NO_ADDR;
        st->offsetData = 0;
        return;
    }
    switch (st->bannerFormat & 3) {
    case 1:
        st->offsetBanner = off;
        st->offsetBannerTlut = off + 96 * 32;
        off += 96 * 32 + 512;
        break;
    case 2:
        st->offsetBanner = off;
        st->offsetBannerTlut = GCMC_NO_ADDR;
        off += 96 * 32 * 2;
        break;
    default:
        st->offsetBanner = st->offsetBannerTlut = GCMC_NO_ADDR;
        break;
    }
    bool shared_tlut = false;
    for (int i = 0; i < 8; i++) {
        switch ((st->iconFormat >> (2 * i)) & 3) {
        case 1:
            st->offsetIcon[i] = off;
            off += 32 * 32;
            shared_tlut = true;
            break;
        case 2:
            st->offsetIcon[i] = off;
            off += 32 * 32 * 2;
            break;
        case 3:
            st->offsetIcon[i] = off;
            off += 32 * 32 + 512;
            break;
        default:
            st->offsetIcon[i] = GCMC_NO_ADDR;
            break;
        }
    }
    if (shared_tlut) {
        st->offsetIconTlut = off;
        off += 512;
    } else {
        st->offsetIconTlut = GCMC_NO_ADDR;
    }
    st->offsetData = off;
}

s32 CARDGetStatus(s32 chan, s32 fileNo, CARDStat *stat)
{
    s32 err;
    slot *s = mounted_slot(chan, &err);
    if (!s) return err;
    gcmc_entry e;
    if (gcmc_get(&s->mc, fileNo, &e) != GCMC_OK) return finish_sync(s, FZGX_CARD_RESULT_NOFILE);
    if (!own_file(s, &e) && !(e.permissions & GCMC_PERM_PUBLIC)) return finish_sync(s, FZGX_CARD_RESULT_NOPERM);
    memset(stat, 0, sizeof *stat);
    memcpy(stat->fileName, e.name, GCMC_NAME_LEN);
    stat->length = (u32)e.block_count * FZGX_CARD_SECTOR_SIZE;
    stat->time = e.mtime;
    memcpy(stat->gameName, e.gamecode, 4);
    memcpy(stat->company, e.maker, 2);
    stat->bannerFormat = e.banner_format;
    stat->iconAddr = e.image_offset;
    stat->iconFormat = e.icon_format;
    stat->iconSpeed = e.anim_speed;
    stat->commentAddr = e.comment_offset;
    icon_offsets(stat);
    return finish_sync(s, FZGX_CARD_RESULT_READY);
}

s32 CARDSetStatusAsync(s32 chan, s32 fileNo, CARDStat *stat, CARDCallback callback)
{
    s32 err;
    slot *s = mounted_slot(chan, &err);
    if (!s) return err;
    if (!stat || (stat->iconAddr != GCMC_NO_ADDR && stat->iconAddr >= 512) ||
        (stat->commentAddr != GCMC_NO_ADDR && stat->commentAddr % FZGX_CARD_SECTOR_SIZE > FZGX_CARD_SECTOR_SIZE - 64))
        return FZGX_CARD_RESULT_FATAL_ERROR;
    gcmc_entry e;
    if (gcmc_get(&s->mc, fileNo, &e) != GCMC_OK) return finish_async(s, FZGX_CARD_RESULT_NOFILE, callback);
    if (!own_file(s, &e)) return finish_async(s, FZGX_CARD_RESULT_NOPERM, callback);
    e.banner_format = stat->bannerFormat;
    e.image_offset = stat->iconAddr;
    e.icon_format = stat->iconFormat;
    e.anim_speed = stat->iconSpeed;
    e.comment_offset = stat->commentAddr;
    e.mtime = g_now();
    icon_offsets(stat);
    stat->time = e.mtime;
    s32 r = from_gcmc(gcmc_set(&s->mc, fileNo, &e));
    if (r == FZGX_CARD_RESULT_READY) r = save(s);
    return finish_async(s, r, callback);
}

/* --- files --------------------------------------------------------------------------------- */

static void fill_info(CARDFileInfo *fi, s32 chan, int file, const gcmc_entry *e)
{
    fi->chan = chan;
    fi->fileNo = file;
    fi->offset = 0;
    fi->length = (s32)e->block_count * FZGX_CARD_SECTOR_SIZE;
    fi->iBlock = e->first_block;
}

s32 CARDOpen(s32 chan, const char *fileName, CARDFileInfo *fileInfo)
{
    s32 err;
    slot *s = mounted_slot(chan, &err);
    if (!s) return err;
    if (!name_fits(fileName)) return finish_sync(s, FZGX_CARD_RESULT_NAMETOOLONG);
    int f = gcmc_find(&s->mc, s->game, s->maker, fileName);
    if (f < 0) return finish_sync(s, FZGX_CARD_RESULT_NOFILE);
    gcmc_entry e;
    gcmc_get(&s->mc, f, &e);
    fill_info(fileInfo, chan, f, &e);
    return finish_sync(s, FZGX_CARD_RESULT_READY);
}

s32 CARDClose(CARDFileInfo *fileInfo)
{
    if (!fileInfo || fileInfo->chan < 0 || fileInfo->chan >= NUM_CHANS) return FZGX_CARD_RESULT_NOCARD;
    slot *s = &g_slots[fileInfo->chan];
    fileInfo->chan = -1;
    return finish_sync(s, FZGX_CARD_RESULT_READY);
}

static s32 create_now(slot *s, s32 chan, const char *fileName, u32 size, CARDFileInfo *fileInfo)
{
    if (!name_fits(fileName) || !fileName[0]) return FZGX_CARD_RESULT_NAMETOOLONG;
    if (size == 0 || size % FZGX_CARD_SECTOR_SIZE) return FZGX_CARD_RESULT_FATAL_ERROR;
    int f = gcmc_create(&s->mc, s->game, s->maker, fileName, size / FZGX_CARD_SECTOR_SIZE, g_now());
    if (f < 0) return from_gcmc(f);
    s32 r = save(s);
    if (r != FZGX_CARD_RESULT_READY) return r;
    gcmc_entry e;
    gcmc_get(&s->mc, f, &e);
    if (fileInfo) fill_info(fileInfo, chan, f, &e);
    return FZGX_CARD_RESULT_READY;
}

s32 CARDCreateAsync(s32 chan, const char *fileName, u32 size, CARDFileInfo *fileInfo, CARDCallback callback)
{
    s32 err;
    slot *s = mounted_slot(chan, &err);
    if (!s) return err;
    if (!name_fits(fileName) || !fileName[0]) return FZGX_CARD_RESULT_NAMETOOLONG;
    if (size == 0 || size % FZGX_CARD_SECTOR_SIZE) return FZGX_CARD_RESULT_FATAL_ERROR;
    return finish_async(s, create_now(s, chan, fileName, size, fileInfo), callback);
}

s32 CARDCreate(s32 chan, const char *fileName, u32 size, CARDFileInfo *fileInfo)
{
    s32 err;
    slot *s = mounted_slot(chan, &err);
    if (!s) return err;
    return finish_sync(s, create_now(s, chan, fileName, size, fileInfo));
}

static s32 delete_now(slot *s, int file)
{
    gcmc_entry e;
    if (gcmc_get(&s->mc, file, &e) != GCMC_OK) return FZGX_CARD_RESULT_NOFILE;
    if (!own_file(s, &e)) return FZGX_CARD_RESULT_NOPERM;
    int rc = gcmc_delete(&s->mc, file);
    return rc == GCMC_OK ? save(s) : from_gcmc(rc);
}

s32 CARDFastDeleteAsync(s32 chan, s32 fileNo, CARDCallback callback)
{
    s32 err;
    slot *s = mounted_slot(chan, &err);
    if (!s) return err;
    if (fileNo < 0 || fileNo >= GCMC_DIR_ENTRIES) return FZGX_CARD_RESULT_FATAL_ERROR;
    return finish_async(s, delete_now(s, fileNo), callback);
}

s32 CARDDeleteAsync(s32 chan, const char *fileName, CARDCallback callback)
{
    s32 err;
    slot *s = mounted_slot(chan, &err);
    if (!s) return err;
    if (!name_fits(fileName)) return FZGX_CARD_RESULT_NAMETOOLONG;
    int f = gcmc_find(&s->mc, s->game, s->maker, fileName);
    if (f < 0) return finish_async(s, FZGX_CARD_RESULT_NOFILE, callback);
    return finish_async(s, delete_now(s, f), callback);
}

s32 CARDRenameAsync(s32 chan, const char *oldName, const char *newName, CARDCallback callback)
{
    s32 err;
    slot *s = mounted_slot(chan, &err);
    if (!s) return err;
    if (!name_fits(oldName) || !name_fits(newName) || !newName[0]) return FZGX_CARD_RESULT_NAMETOOLONG;
    int f = gcmc_find(&s->mc, s->game, s->maker, oldName);
    if (f < 0) return finish_async(s, FZGX_CARD_RESULT_NOFILE, callback);
    int rc = gcmc_rename(&s->mc, f, newName);
    return finish_async(s, rc == GCMC_OK ? save(s) : from_gcmc(rc), callback);
}

/* Reads need 512-byte alignment, writes whole sectors; beyond the file is LIMIT. */
static s32 io_check(const CARDFileInfo *fi, s32 length, s32 offset, s32 align, slot **out)
{
    if (!fi || fi->chan < 0 || fi->chan >= NUM_CHANS) return FZGX_CARD_RESULT_FATAL_ERROR;
    s32 err;
    slot *s = mounted_slot(fi->chan, &err);
    if (!s) return err;
    if (offset < 0 || length < 0 || offset % align || length % align) return FZGX_CARD_RESULT_FATAL_ERROR;
    gcmc_entry e;
    if (gcmc_get(&s->mc, fi->fileNo, &e) != GCMC_OK) return FZGX_CARD_RESULT_NOFILE;
    if ((int64_t)offset + length > (int64_t)e.block_count * FZGX_CARD_SECTOR_SIZE) return FZGX_CARD_RESULT_LIMIT;
    *out = s;
    return FZGX_CARD_RESULT_READY;
}

/* --- the game's Wide Screen option, forced on in 4:3 stretch --------------------------------- */

#define SAVE_NAME "f_zero.dat"
#define SAVE_WIDE_OFFSET 0x2063u   /* lbl_1_bss_718E0.unk_3 of the decomp: 0 normal, 1 wide */
#define SAVE_VIEW_MAX 0x10000u     /* the save is 4 blocks; anything bigger is not it */

static int g_force_wide;

void fzgx_card_force_wide(int on) { g_force_wide = on != 0; }

/* CRC-16 of the save: polynomial 0x8408, initial value and final xor 0xFFFF. */
static uint16_t save_crc(const uint8_t *p, uint32_t n)
{
    uint16_t c = 0xFFFF;
    for (uint32_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int b = 0; b < 8; b++) c = (c & 1) ? (uint16_t)((c >> 1) ^ 0x8408) : (uint16_t)(c >> 1);
    }
    return (uint16_t)(c ^ 0xFFFF);
}

/* With the option forced, serves [offset, offset + length) of a valid save with the option set to wide
 * and the checksum recomputed. Returns false, having written nothing, when the file is not such a save
 * (another name, too short, unreadable or a checksum that is already wrong): the caller then reads the
 * image as usual. The view is rebuilt on every call, so a save the game writes is seen at once. */
static bool wide_save_view(const slot *s, int file, void *buf, u32 offset, u32 length)
{
    static uint8_t view[SAVE_VIEW_MAX];
    gcmc_entry e;
    if (!g_force_wide || gcmc_get(&s->mc, file, &e) != GCMC_OK) return false;
    if (strncmp(e.name, SAVE_NAME, GCMC_NAME_LEN) != 0) return false;
    u32 size = (u32)e.block_count * FZGX_CARD_SECTOR_SIZE;
    if (size <= SAVE_WIDE_OFFSET || size > SAVE_VIEW_MAX) return false;
    if (gcmc_read(&s->mc, file, 0, view, size) != GCMC_OK) return false;
    if ((uint16_t)((view[0] << 8) | view[1]) != save_crc(view + 2, size - 2)) return false;
    if (view[SAVE_WIDE_OFFSET] != 1) {
        view[SAVE_WIDE_OFFSET] = 1;
        uint16_t c = save_crc(view + 2, size - 2);
        view[0] = (uint8_t)(c >> 8);
        view[1] = (uint8_t)c;
    }
    memcpy(buf, view + offset, length);
    return true;
}

s32 CARDReadAsync(CARDFileInfo *fileInfo, void *buf, s32 length, s32 offset, CARDCallback callback)
{
    slot *s;
    s32 r = io_check(fileInfo, length, offset, GCMC_READ_ALIGN, &s);
    if (r != FZGX_CARD_RESULT_READY) {
        trace_call(__func__, r);
        return r;
    }
    if (wide_save_view(s, fileInfo->fileNo, buf, (u32)offset, (u32)length)) r = FZGX_CARD_RESULT_READY;
    else r = from_gcmc(gcmc_read(&s->mc, fileInfo->fileNo, (u32)offset, buf, (u32)length));
    if (r == FZGX_CARD_RESULT_READY) {
        fileInfo->offset = offset + length;
        s->xferred = length;
    }
    return finish_async(s, r, callback);
}

s32 CARDWriteAsync(CARDFileInfo *fileInfo, const void *buf, s32 length, s32 offset, CARDCallback callback)
{
    slot *s;
    s32 r = io_check(fileInfo, length, offset, FZGX_CARD_SECTOR_SIZE, &s);
    if (r != FZGX_CARD_RESULT_READY) return r;
    r = from_gcmc(gcmc_write(&s->mc, fileInfo->fileNo, (u32)offset, buf, (u32)length));
    if (r == FZGX_CARD_RESULT_READY) {
        /* The SDK stamps the entry's time once the write completes. */
        gcmc_entry e;
        gcmc_get(&s->mc, fileInfo->fileNo, &e);
        e.mtime = g_now();
        r = from_gcmc(gcmc_set(&s->mc, fileInfo->fileNo, &e));
    }
    if (r == FZGX_CARD_RESULT_READY) {
        r = save(s);
        fileInfo->offset = offset + length;
        s->xferred = length;
    }
    return finish_async(s, r, callback);
}

/* --- the rest of the SDK calls the game makes ---------------------------------------------- */

/* The slots are configured by the launcher (fzgx_card_configure) before the game starts. */
void CARDInit(void)
{
}

/* CARDGetEncoding / CARDSetEncoding: the encoding a mounted card must have (0 ANSI, 1 SJIS).
 * Setting it applies to both slots and returns the previous one; other values are ignored. */
u16 fn_8002A744(void)
{
    return g_slots[0].encoding;
}

u16 fn_8002A74C(u16 encode)
{
    u16 previous = g_slots[0].encoding;
    if (encode <= 1)
        for (int c = 0; c < NUM_CHANS; c++) g_slots[c].encoding = encode;
    return previous;
}

/* CARDGetDiskID / CARDSetDiskID: the game and maker codes whose files a slot treats as the
 * game's own. NULL sets nothing, as the port has no other disc to fall back to. */
const DVDDiskID *fn_8002A7AC(s32 chan)
{
    if (chan < 0 || chan >= NUM_CHANS) return NULL;
    slot *s = &g_slots[chan];
    memcpy(s->disk_id.gameName, s->game, 4);
    memcpy(s->disk_id.company, s->maker, 2);
    return &s->disk_id;
}

s32 fn_8002A7C4(s32 chan, const DVDDiskID *diskID)
{
    if (chan < 0 || chan >= NUM_CHANS) return FZGX_CARD_RESULT_FATAL_ERROR;
    slot *s = &g_slots[chan];
    if (slot_busy(chan)) return FZGX_CARD_RESULT_BUSY;
    if (diskID) {
        memcpy(s->game, diskID->gameName, 4);
        memcpy(s->maker, diskID->company, 2);
    }
    return FZGX_CARD_RESULT_READY;
}

/* CARDGetXferredBytes */
s32 fn_8002C0A0(s32 chan)
{
    return (chan < 0 || chan >= NUM_CHANS) ? 0 : g_slots[chan].xferred;
}

/* The synchronous forms: the asynchronous call, then its completion at once. */
static s32 complete(s32 chan, s32 started)
{
    if (started < 0) return started;
    pump_one(chan);
    return g_slots[chan].result;
}

/* CARDMount */
s32 fn_8002DFE0(s32 chan, void *workArea, CARDCallback detachCallback)
{
    return complete(chan, CARDMountAsync(chan, workArea, detachCallback, NULL));
}

/* CARDDelete */
s32 fn_8002FC14(s32 chan, const char *fileName)
{
    return complete(chan, CARDDeleteAsync(chan, fileName, NULL));
}

/* CARDRename */
s32 fn_80030338(s32 chan, const char *oldName, const char *newName)
{
    return complete(chan, CARDRenameAsync(chan, oldName, newName, NULL));
}

/* CARDSetAttributesAsync: the directory entry's permission byte (public, no copy, no move). */
s32 fn_80030754(s32 chan, s32 fileNo, u8 attr, CARDCallback callback)
{
    s32 err;
    slot *s = mounted_slot(chan, &err);
    if (!s) return err;
    gcmc_entry e;
    if (gcmc_get(&s->mc, fileNo, &e) != GCMC_OK) return finish_async(s, FZGX_CARD_RESULT_NOFILE, callback);
    if (!own_file(s, &e)) return finish_async(s, FZGX_CARD_RESULT_NOPERM, callback);
    e.permissions = attr;
    s32 r = from_gcmc(gcmc_set(&s->mc, fileNo, &e));
    if (r == FZGX_CARD_RESULT_READY) r = save(s);
    return finish_async(s, r, callback);
}
