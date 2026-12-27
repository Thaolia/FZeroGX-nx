/*
 * Runs the decomp's game in the launcher's process (built only when the game is linked: see the
 * Makefile's game-nro target; otherwise game_stub.c answers). It does what the console's boot
 * did before the game's main: the memory arena, the clock, the disc, the video mode, the memory
 * card, audio and the renderer, then every REL module registered under its id.
 *
 * The game never returns from main. It leaves through a longjmp back here: when the user closes
 * the app (checked at each retrace), on OSPanic, and on OSResetSystem. Its threads stay parked
 * and its memory stays allocated, so a process runs the game once; the launcher quits after it.
 */
#include <malloc.h>
#include <pthread.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <sys/stat.h>

#include <switch.h>

#include "arena.h"
#include "ax_port.h"
#include "built_id.h"
#include "card_port.h"
#include "cpu_drive.h"
#include "net_play.h"
#include "dvd_fs.h"
#include "dvd_port.h"
#include "fzgx_debug.h"
#include "fzgx_platform.h"
#include "gx_addr.h"
#include "gx_dk.h"
#include "gx_frame.h"
#include "gx_game.h"
#include "ghost_probe.h"
#include "game_state.h"
#include "launch.h"
#include "net_sum.h"
#include "one_view.h"
#include "log.h"
#include "nx_abort.h"
#include "nx_clock.h"
#include "nx_cpuprof.h"
#include "nx_watchdog.h"
#include "os_port.h"
#include "pad_port.h"
#include "pad_script.h"
#include "state_hash.h"
#include "vi_port.h"
#include "ord_pool.h"

#define SECS_1970_TO_2000 946684800

void fzgx_game_main(int argc, char **argv); /* the game's main, renamed when the game is archived */

/* Every module's _prolog/_epilog, renamed per module when the game is archived. A prolog
 * reference pulls the module's objects into the link; _epilog lives in the same object when the
 * module has one, hence weak. No module defines _unresolved. */
#define MODULE(name)                                       \
    void fzgx_rel_##name##__prolog(void);                  \
    void fzgx_rel_##name##__epilog(void) __attribute__((weak));
/* The variable ranges of a module retail relinks at each entry (the linker script game_archive.py
 * writes defines the symbols). main_rel (id 1) and sample (id 18) are linked once. */
#define RELINKED(name)                                                                      \
    extern char fzgx_reldata_##name##_start[], fzgx_reldata_##name##_end[], fzgx_relbss_##name##_start[], \
        fzgx_relbss_##name##_end[];
MODULE(main_rel)
MODULE(customize)
MODULE(option)
MODULE(movie)
MODULE(story)
MODULE(title)
MODULE(car_colchg)
MODULE(sel)
MODULE(movie_module)
MODULE(replay)
MODULE(pilotpoint)
MODULE(winning)
MODULE(profile)
MODULE(interview)
MODULE(sample)
#undef MODULE
RELINKED(customize) RELINKED(option) RELINKED(movie) RELINKED(story) RELINKED(title) RELINKED(car_colchg)
RELINKED(sel) RELINKED(movie_module) RELINKED(replay) RELINKED(pilotpoint) RELINKED(winning)
RELINKED(profile) RELINKED(interview)
#undef RELINKED

#define ENTRY(id, name) {id, #name, fzgx_rel_##name##__prolog, fzgx_rel_##name##__epilog, NULL, NULL, NULL, NULL, NULL}
#define RELINKED_ENTRY(id, name)                                                                  \
    {id, #name, fzgx_rel_##name##__prolog, fzgx_rel_##name##__epilog, NULL, fzgx_reldata_##name##_start, \
     fzgx_reldata_##name##_end, fzgx_relbss_##name##_start, fzgx_relbss_##name##_end}
static const fzgx_module MODULES[] = {
    ENTRY(1, main_rel),
    RELINKED_ENTRY(3, customize),
    RELINKED_ENTRY(4, option),
    RELINKED_ENTRY(5, movie),
    RELINKED_ENTRY(7, story),
    RELINKED_ENTRY(8, title),
    RELINKED_ENTRY(9, car_colchg),
    RELINKED_ENTRY(10, sel),
    RELINKED_ENTRY(12, movie_module),
    RELINKED_ENTRY(13, replay),
    RELINKED_ENTRY(14, pilotpoint),
    RELINKED_ENTRY(15, winning),
    RELINKED_ENTRY(16, profile),
    RELINKED_ENTRY(17, interview),
    ENTRY(18, sample),
};
#undef RELINKED_ENTRY
#undef ENTRY

/* A 640x480 CMPR image of main.dol's .data that game_main.c draws (the decomp's
 * dol/data/lbl_80095EC0.c, whose bytes are a disc asset). os_sdk.c defines the buffer; its bytes
 * come from the user's own main.dol at start, for the version the code was built from. */
extern unsigned char lbl_80095EC0[0x8C000];
extern unsigned int __OSTVMode; /* vi.c: the TV format fzgx_vi_init chose */
#ifdef FZGX_BUILT_GAME_ID /* the Makefile's FZGX_VERSION, for a version other than GFZE01 */
#define DOL_IMAGE_ADDR FZGX_DOL_IMAGE_ADDR
#else
#define DOL_IMAGE_ADDR 0x80095EC0u
#endif
#define BUILT_GAME_ID FZGX_BUILT_ID
#define CAPTURE_PATH "sdmc:/switch/fzerogx/capture_frames"
#define CAPTURE_DIR "sdmc:/switch/fzerogx/captures"
#define DRAW_TRACE_PATH "sdmc:/switch/fzerogx/trace_draws"
#define DRAW_FILTER_PATH "sdmc:/switch/fzerogx/draw_filter"
#define AUTO_INPUT_PATH "sdmc:/switch/fzerogx/auto_input"

/* A capture_frames file on the SD turns on periodic frame captures: its number is the interval in
 * rendered frames (30 when empty). They show which screen a colour or a hang belongs to. */
/* trace_draws holds a rendered frame number, optionally followed by a count and a step: every command
 * of that frame (and of the count - 1 frames a step apart after it) is logged. */
static void start_draw_trace(void)
{
    FILE *f = fopen(DRAW_TRACE_PATH, "r");
    if (!f) return;
    unsigned frame = 0, count = 1, step = 1;
    int n = fscanf(f, "%u %u %u", &frame, &count, &step);
    if (n >= 1 && frame) {
        if (n < 2) count = 1;
        if (n < 3) step = 1;
        fzgx_dk_trace_frames(frame, count, step);
        fzgx_log("game: trace_draws present: every command of %u frame(s) from frame %u, %u apart, logged", count, frame, step);
    }
    fclose(f);
    /* One shot: a forgotten file made every 50th frame of every later run cost 0.5 to 3.5 s of logging
     * (a stale "1300 30 50" on the console's SD froze the ship selection and the race countdown). */
    if (remove(DRAW_TRACE_PATH) == 0) fzgx_log("game: trace_draws removed: it applies to this run only");
}

/* draw_filter holds "skip <hash>" or "only <hash>" (hex, the `tev` field of a trace line): the run hides the triangle
 * draws with that TEV hash, or all the others, to see what a surface is made of; or "cull none" / "cull swap": face
 * culling off, or front and back swapped, for every draw; or "scissor N" (2 to 64): every other perf window draws
 * only 1/N of the width, so a GPU time that falls with it is fill-rate bound and one that does not is bound by the
 * draws and shader switches; or "ab noblend" / "ab nozwrite" / "ab nocolor": every other perf window runs with blending,
 * depth writes or colour writes off for every draw (the image is wrong on purpose), so the GPU time that falls is what
 * that part of the ROP work costs. Used up by the run, like trace_draws. */
static void start_draw_filter(void)
{
    FILE *f = fopen(DRAW_FILTER_PATH, "r");
    if (!f) return;
    char mode[8] = "", arg[8] = "";
    unsigned long long hash = 0;
    unsigned divisor = 0;
    if (fscanf(f, "%7s", mode) == 1 && !strcmp(mode, "cull") && fscanf(f, "%7s", arg) == 1 &&
        (!strcmp(arg, "none") || !strcmp(arg, "swap"))) {
        fzgx_dk_cull_override(arg[0] == 'n' ? 1 : 2);
        fzgx_log("game: draw_filter present: face culling %s", arg[0] == 'n' ? "off for every draw" : "swapped (front and back)");
    } else if (!strcmp(mode, "cost")) {
        fzgx_dk_cost_experiment();
        fzgx_log("game: draw_filter present: the perf windows cycle through the game's frames, one triangle a draw, a constant fragment shader, one triangle with one shader pair and one with two tiny shaders swapped");
    } else if (!strcmp(mode, "ab") && fscanf(f, "%7s", arg) == 1 &&
               (!strcmp(arg, "noblend") || !strcmp(arg, "nozwrite") || !strcmp(arg, "nocolor"))) {
        fzgx_dk_ab_experiment(!strcmp(arg, "noblend") ? 1 : !strcmp(arg, "nozwrite") ? 2 : 3);
        fzgx_log("game: draw_filter present: every other perf window runs with %s", !strcmp(arg, "noblend") ? "blending off" : !strcmp(arg, "nozwrite") ? "depth writes off" : "colour writes off");
    } else if (!strcmp(mode, "scissor") && fscanf(f, "%u", &divisor) == 1 && divisor >= 2 && divisor <= 64) {
        fzgx_dk_scissor_experiment(divisor);
        fzgx_log("game: draw_filter present: every other perf window draws 1/%u of the width", divisor);
    } else if (fscanf(f, "%llx", &hash) == 1 && (!strcmp(mode, "skip") || !strcmp(mode, "only"))) {
        fzgx_dk_draw_filter(mode[0] == 'o', 1, hash);
        fzgx_log("game: draw_filter present: %s the triangle draws with TEV hash %016llx", mode, hash);
    }
    fclose(f);
    if (remove(DRAW_FILTER_PATH) == 0) fzgx_log("game: draw_filter removed: it applies to this run only");
}

/* 300 ran out in the middle of a ghost save's 127-file scan and looked like a stall in the log (M-154) */
#define CARD_LOG_MAX 3000
static unsigned g_card_logs;

static void log_card_call(const char *call, int result)
{
    if (++g_card_logs <= CARD_LOG_MAX) fzgx_log("card: %s -> %d", call, result);
}

/* Every file the game opens, by its path on the disc: which course, model or sound a screen loads. The count is
 * bounded; auto_input's script steps that wait for a file go through the same hook. */
#define FILE_LOG_MAX 2000
static unsigned g_file_logs;
static bool g_script_on_open;

static void on_file_open(const char *path)
{
    if (++g_file_logs <= FILE_LOG_MAX) fzgx_log("dvd: open %s", path);
    else if (g_file_logs == FILE_LOG_MAX + 1) fzgx_log("dvd: %u files opened, the rest is not logged", FILE_LOG_MAX);
    if (g_script_on_open) fzgx_pad_script_file_opened(path);
}

/* auto_input holds a button script for port 1 (format in pad_script.h): test runs reach a menu
 * by themselves. */
static void start_auto_input(void)
{
    static char text[16384];
    static fzgx_pad_step steps[FZGX_PAD_SCRIPT_MAX];
    FILE *f = fopen(AUTO_INPUT_PATH, "r");
    if (!f) return;
    size_t len = fread(text, 1, sizeof text - 1, f);
    bool whole = feof(f);
    fclose(f);
    text[len] = 0;
    if (!whole) {
        fzgx_log("game: auto_input larger than %u bytes, ignored", (unsigned)(sizeof text - 1));
        return;
    }
    int bad = 0;
    int n = fzgx_pad_script_parse(text, steps, FZGX_PAD_SCRIPT_MAX, &bad);
    if (n < 0) {
        fzgx_log("game: auto_input line %d is not a step, script ignored", bad);
        return;
    }
    fzgx_pad_script_start(steps, n);
    g_script_on_open = true;
    fzgx_dvd_set_read_hook(fzgx_gx_game_flush);
    fzgx_log("game: auto_input present: %d steps on port 1", n);
}

static void start_captures(void)
{
    FILE *f = fopen(CAPTURE_PATH, "r");
    if (!f && !fzgx_dbg_on(FZGX_DBG_CAPTURE_FRAMES)) return;
    unsigned every = 0;
    char mode[8] = "";
    if (f) {
        if (fscanf(f, "%u %7s", &every, mode) < 1) every = 0;
        fclose(f);
    }
    if (every == 0) every = 30;
    mkdir(CAPTURE_DIR, 0777);
    int ab = strcmp(mode, "ab") == 0 ? 1 : strcmp(mode, "aa") == 0 ? 2 : 0;
    fzgx_dk_capture_ab(ab);
    fzgx_dk_capture_every(every, CAPTURE_DIR);
    fzgx_log("game: frame captures on: one frame in %u to %s (320x180)%s", every, CAPTURE_DIR,
             ab == 1 ? ", each drawn with the ubershader too" : ab == 2 ? ", each drawn twice with the ubershader" : "");
}

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void load_dol_image(const char *game_id)
{
    if (strcmp(game_id, BUILT_GAME_ID) != 0) {
        fzgx_log("game: %s is not the version the code was built from (%s): main.dol image left blank",
                 game_id, BUILT_GAME_ID);
        return;
    }
    uint8_t boot[0x440], dol[0xE4];
    if (dvdfs_read(0, boot, sizeof boot) != 0) return;
    uint32_t dol_off = be32(boot + 0x420);
    if (dvdfs_read(dol_off, dol, sizeof dol) != 0) return;
    for (int i = 0; i < 11; i++) { /* DOL data sections: offsets 0x1C, addresses 0x64, sizes 0xAC */
        uint32_t off = be32(dol + 0x1C + 4 * i), addr = be32(dol + 0x64 + 4 * i), size = be32(dol + 0xAC + 4 * i);
        if (addr <= DOL_IMAGE_ADDR && DOL_IMAGE_ADDR - addr <= size && size - (DOL_IMAGE_ADDR - addr) >= sizeof lbl_80095EC0) {
            int rc = dvdfs_read((uint64_t)dol_off + off + (DOL_IMAGE_ADDR - addr), lbl_80095EC0, sizeof lbl_80095EC0);
            fzgx_log("game: main.dol image at 0x%08x %s", DOL_IMAGE_ADDR, rc == 0 ? "loaded" : "unreadable");
            return;
        }
    }
    fzgx_log("game: main.dol has no data section holding 0x%08x", DOL_IMAGE_ADDR);
}

static jmp_buf g_exit;
static int g_exit_code;
static int g_frame_skip; /* the launch's frame skip mode, for the vi: log line */
static int g_audio;      /* the launch's audio switch, for the ax: log line */

/* The game's own state, read for the periodic log (the decomp's headers cannot be included here: their u32 is not libnx's).
 * game_mode_state is the decomp's GameModeState (rel/main_rel/game_mode.h), lbl_1_bss_26C28 a signed int of game.c, and
 * live_camera_state a large object whose word at 0x668 (unk_668) is read by offset. */
struct game_mode_view {
    int16_t mode, submode, prev_mode, prev_submode, next_mode, next_submode;
    int32_t unk_C;
};
extern struct game_mode_view game_mode_state;
enum { MODE_RACE = 2, MODE_STORY = 9 }; /* game_mode_state.mode while a race, or the story module, is loaded and runs */
extern int32_t lbl_1_bss_26C28;
extern unsigned char live_camera_state[];
extern unsigned char lbl_1_data_5B7C;
/* gx_fifo.c: the display list calls of the last period (copied into the stream, or left as calls). */
void fzgx_gx_dl_take_stats(unsigned *inline_calls, size_t *inline_bytes, unsigned *ref_calls, size_t *ref_bytes);
void fzgx_gx_dl_take_check_stats(unsigned *checked, unsigned *changed, unsigned *unmatched, unsigned *dropped);
unsigned fzgx_gx_dl_take_reports(char (*lines)[240], unsigned max);
extern uint32_t lbl_1_bss_6F5F0; /* prog.c: the video mode the game applied; 1 and 2 are its Wide Screen */
_Static_assert((int)FZGX_SKIP_AUTO == (int)FZGX_VI_SKIP_AUTO && (int)FZGX_SKIP_HALF == (int)FZGX_VI_SKIP_HALF &&
                   (int)FZGX_SKIP_THIRD == (int)FZGX_VI_SKIP_THIRD,
               "the config's frame skip values are the VI layer's");
static pthread_t g_main;

static _Noreturn void leave(int code)
{
    g_exit_code = code;
    longjmp(g_exit, 1);
}

/* GOT guard: the game's code reaches every global through the GOT, which nothing writes after
 * start-up relocation. A copy is taken when the game's main starts, and each line the game
 * reports first checks it: the first line after an overwrite logs the changed slots (offsets from
 * _start, values before and after), so a stray store into the image shows near its cause instead
 * of as a NULL access later. */
extern uint64_t __got_start__[], __got_end__[];
extern char _start[];
static uint64_t *g_got_copy;
static bool g_got_reported;

static void got_snapshot(void)
{
    size_t bytes = (size_t)((char *)__got_end__ - (char *)__got_start__);
    g_got_copy = malloc(bytes);
    if (g_got_copy) memcpy(g_got_copy, __got_start__, bytes);
}

static void got_check(void)
{
    if (!g_got_copy || g_got_reported) return;
    size_t n = (size_t)(__got_end__ - __got_start__);
    if (!memcmp(g_got_copy, __got_start__, n * sizeof *g_got_copy)) return;
    g_got_reported = true;
    int shown = 0, changed = 0;
    for (size_t i = 0; i < n; i++) {
        if (__got_start__[i] == g_got_copy[i]) continue;
        changed++;
        if (shown++ < 16)
            fzgx_log("game: GOT slot elf+0x%lx changed: 0x%llx -> 0x%llx",
                     (unsigned long)((char *)&__got_start__[i] - _start), (unsigned long long)g_got_copy[i],
                     (unsigned long long)__got_start__[i]);
    }
    fzgx_log("game: GOT overwritten (%d slots) before this line:", changed);
}

static void report(const char *text)
{
    got_check();
    size_t n = strlen(text);
    while (n && (text[n - 1] == '\n' || text[n - 1] == '\r')) n--;
    if (n) fzgx_log("game: %.*s", (int)n, text);
}

static void on_panic(void)
{
    fzgx_log("game: panic, stopping; called from:");
    fzgx_log_frame_chain();
    if (pthread_equal(pthread_self(), g_main)) leave(-2);
    /* another game thread: its stack is not the one to unwind to */
    fzgx_log("game: panic on a secondary thread; exiting");
    exit(1);
}

static void on_reset(int reset, unsigned int code)
{
    fzgx_log("game: OSResetSystem(%d, 0x%x)", reset, code);
    if (pthread_equal(pthread_self(), g_main)) leave(0);
    exit(0);
}

#define VI_STAT_LOG_MAX 300 /* "vi:" lines, one per 2 s: 10 minutes */
#define MEM_LOG_EVERY 5     /* a "mem:" line with every 5th "vi:" line: 10 s */

static const unsigned char *g_arena_base;

/* heap.c's state as the decomp defines it (the layout heap_check.c also reads: HeapDesc 0x18 bytes). */
typedef struct {
    long size;
    void *free, *allocated;
} heap_desc;
extern heap_desc *lbl_801A6744; /* HeapArray */
extern int lbl_801A6740;        /* NumHeaps */
long fn_800090A4(int heap);     /* OSCheckHeap: free bytes, or -1 */
void *OSGetArenaLo(void);
void *OSGetArenaHi(void);

#define MIB(x) ((double)(x) / (1 << 20))

/* One line on what the port and the game hold: the process heap, the game's arena and heaps, the GPU
 * blocks and pools, the draw cache. Only the numbers a console run cannot get otherwise. */
static void log_memory(void)
{
    fzgx_clock_poll();
    struct mallinfo mi = mallinfo();
    u64 total = 0;
    svcGetInfo(&total, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
    const unsigned char *lo = OSGetArenaLo(), *hi = OSGetArenaHi();
    double arena_used = MIB((size_t)(lo - g_arena_base) + (size_t)(g_arena_base + ARENA_SIZE - hi));
    char heaps[160] = "";
    int len = 0;
    int nheaps = lbl_801A6744 ? lbl_801A6740 : 0;
    for (int h = 0; h < nheaps && h < 4 && len < (int)sizeof heaps - 40; h++) {
        /* A heap the game has not created yet, or has destroyed (size -1), is not a failed check, and
         * OSCheckHeap would print "Failed 0 <= hd->size" for it. */
        if (lbl_801A6744[h].size < 0) {
            len += snprintf(heaps + len, sizeof heaps - (size_t)len, " heap %d not created;", h);
            continue;
        }
        long freeb = fn_800090A4(h);
        if (freeb < 0)
            len += snprintf(heaps + len, sizeof heaps - (size_t)len, " heap %d failed its check;", h);
        else
            len += snprintf(heaps + len, sizeof heaps - (size_t)len, " heap %d %.2f of %.2f MiB free;", h, MIB(freeb),
                            MIB(lbl_801A6744[h].size));
    }
    fzgx_dk_mem gm;
    fzgx_dk_mem_stats(&gm);
    size_t cache;
    unsigned cached;
    fzgx_fr_cache_stats(&cache, &cached);
    fzgx_log("mem: process %.0f MiB of %.0f MiB, malloc in use %.1f MiB (arena %.1f, mmap'd %.1f); game arena %.1f of %u MiB used;%s "
             "gpu %u blocks, images %.0f / data %.0f / code %.0f / cmd %.0f MiB; textures %u in %.1f of %.0f MiB "
             "(%u resets; uploaded since start: %u RGBA8, %u BC1, %u R8, %u RG8, %u with mip maps, %u CMPR kept RGBA8), "
             "EFB copies %u in %.1f of %.0f MiB (%u resets); draw cache %u draws, %.1f MiB; GX address failures %u",
             MIB(mi.uordblks + mi.hblkhd), MIB(total), MIB(mi.uordblks), MIB(mi.arena), MIB(mi.hblkhd), arena_used,
             ARENA_SIZE >> 20, heaps, gm.blocks, MIB(gm.image_bytes), MIB(gm.data_bytes), MIB(gm.code_bytes),
             MIB(gm.cmd_bytes), gm.textures, MIB(gm.tex_pool_used), MIB(gm.tex_pool_size), gm.tex_resets,
             gm.tex_kind[0], gm.tex_kind[1], gm.tex_kind[2], gm.tex_kind[3], gm.tex_mipped, gm.tex_bc1_kept, gm.copies,
             MIB(gm.copy_pool_used), MIB(gm.copy_pool_size), gm.copy_resets, cached, MIB(cache), fzgx_gx_addr_failures());
}

/* M-159: logs every retrace on which a ghost field of ghost.c's block moves, with the retrace number and the presented frame, from the first retrace
 * (before fn_1_E9680 has run the block is zero; after it unk_16C8 must be -1 and unk_16CC 0xFF). Besides the named fields it hashes the two ranges
 * around them: a change of a hash alone points to a write over a wider range. */
static void ghost_watch(void)
{
    struct watch_state {
        int mode;
        unsigned type;
        struct fzgx_ghost_probe gp;
    };
    static struct watch_state prev;
    static unsigned retraces, lines, hash_only_lines;
    static bool first = true;
    enum { WATCH_MAX_LINES = 400, WATCH_MAX_HASH_ONLY = 60 };
    struct watch_state cur;
    cur.mode = game_mode_state.mode;
    cur.type = lbl_1_data_5B7C;
    fzgx_ghost_probe_read(&cur.gp);
    retraces++;
    const struct fzgx_ghost_probe *c = &cur.gp, *o = &prev.gp;
    bool named = cur.mode != prev.mode || cur.type != prev.type || c->active != o->active || c->sel_story != o->sel_story ||
                 c->sel_staff != o->sel_staff || c->v16d0 != o->v16d0 || c->bonus != o->bonus || c->v16d8 != o->v16d8 || c->calc != o->calc ||
                 c->count != o->count || c->time != o->time || c->show != o->show || c->timer != o->timer || c->diff != o->diff;
    bool hash = c->hash_sel != o->hash_sel || c->hash_run != o->hash_run;
    if (!first && !named && !hash) return;
    if (!first && !named) hash_only_lines++;
    if (lines < WATCH_MAX_LINES && (first || named || hash_only_lines <= WATCH_MAX_HASH_ONLY)) {
        lines++;
        fzgx_log("ghost watch: retrace %u frame %u mode %d race type %u; active %u story 0x%x staff 0x%x unk_16D0 %u bonus %u unk_16D8 %u; "
                 "GhostCalc id %d count %u time %d show %u lap timer %u diff %d; hash 16C8.. 0x%08x, 173C.. 0x%08x%s%s",
                 retraces, fzgx_dk_frames(), cur.mode, cur.type, (unsigned)c->active, (unsigned)c->sel_story, (unsigned)c->sel_staff,
                 (unsigned)c->v16d0, (unsigned)c->bonus, (unsigned)c->v16d8, (int)c->calc, (unsigned)c->count, (int)c->time,
                 (unsigned)c->show, (unsigned)c->timer, (int)c->diff, (unsigned)c->hash_sel, (unsigned)c->hash_run, first ? " (first retrace)" : "",
                 (!first && !named) ? " (a hash only)" : "");
    }
    prev = cur;
    first = false;
}

/* The determinism test (debug option state_hash): every g_sh_every ticks of the main game thread, the arena (the
 * game's heaps are made in it, between OSGetArenaLo and OSGetArenaHi) and the program's variables (.data to the end of .bss: the game's and the port's, the reader
 * tells them apart by symbol) are hashed per page into state_hash.bin. A tick is one wait for a retrace by the main
 * thread, which is what the game counts its frames by; the retrace count is the wall clock's. */
#define STATE_HASH_PATH "sdmc:/switch/fzerogx/state_hash.bin"
#define STATE_HASH_PREV "sdmc:/switch/fzerogx/state_hash.prev.bin"
#define STATE_HASH_OPTION "sdmc:/switch/fzerogx/state_hash"
#define STATE_DUMP_PATH "sdmc:/switch/fzerogx/state_dump.bin"
#define STATE_DUMP_PREV "sdmc:/switch/fzerogx/state_dump.prev.bin"
enum { STATE_HASH_EVERY = 60, STATE_HASH_MAX_SAMPLES = 600 };
static unsigned g_sh_every; /* 0: no recording */
static unsigned g_sh_dump;  /* the tick whose memory is also written whole, 0: none */
extern char __data_start[], __end__[];      /* switch.ld */
extern char *fake_heap_start, *fake_heap_end; /* libnx: the process heap malloc takes from */

/* The address ranges a pointer stored in the game's memory may fall in (state_hash.h), and where the program
 * is loaded: the start of the mapping that holds this code (.text is the image's first section), __data_start
 * when the kernel does not say. The arena is part of the process heap: it comes first, a word is given to the
 * first range that holds it. */
static uintptr_t pointer_ranges(fzgx_sh_range ranges[3])
{
    uintptr_t image = (uintptr_t)__data_start;
    MemoryInfo mi;
    u32 page_info;
    if (R_SUCCEEDED(svcQueryMemory(&mi, &page_info, (u64)(uintptr_t)pointer_ranges)) && mi.addr < (uintptr_t)__data_start)
        image = (uintptr_t)mi.addr;
    else
        fzgx_log("state hash: the image's start is not known: pointers to code are hashed as they are");
    ranges[0] = (fzgx_sh_range){(uintptr_t)g_arena_base, (uintptr_t)g_arena_base + ARENA_SIZE, 1, 1};
    ranges[1] = (fzgx_sh_range){image, (uintptr_t)__end__, 1, 2};
    ranges[2] = (fzgx_sh_range){(uintptr_t)fake_heap_start, (uintptr_t)fake_heap_end, 0, 3};
    return image;
}

/* The light checksum (net_sum.h), computed at every tick of the deterministic mode: what two consoles will
 * compare. Hashed whole: the racers' blocks (car.c's array of 0x620-byte records, one per machine, NULL outside a
 * race), the random state of effect.c and the game's mode; in slices of NET_SUM_SLICE, one a tick: the arena and
 * the game's variables (fzgx_gamedata/gamebss, the ranges game_archive.py's linker script gathers them in). The
 * log gets the chain every NET_SUM_LOG ticks, with what a tick cost. */
enum { NET_SUM_SLICE = 64 * 1024, NET_SUM_LOG = 300, RACER_BLOCK = 0x620 };
void *fn_1_8C994(void);         /* car.c: the racers' blocks */
unsigned char fn_1_86624(void); /* car.c: how many there are */
/* The checksum's pointer ranges: this console's three, then the peer's (net_sum.h: data one console's ranges would
 * take for a pointer is then hashed alike by both). An online session's handshake brings the peer's; without one they
 * come from NET_SUM_PEER, a copy of the "net sum: ranges" line of the other machine's log. */
static fzgx_sh_range g_sum_ranges[6];
static int g_nsum_ranges;
#define NET_SUM_PEER "sdmc:/switch/fzerogx/net_sum_peer.txt"
/* Every tick's sum, 4 bytes each in tick order from tick 1, written every NET_SUM_LOG ticks: two runs compared
 * offline (src/tools/state_diff.py --sums) give the exact tick at which they first differ. */
#define NET_SUM_PATH "sdmc:/switch/fzerogx/net_sum.bin"
#define NET_SUM_PREV "sdmc:/switch/fzerogx/net_sum.prev.bin"
static uint32_t g_sum_buf[NET_SUM_LOG];
static unsigned g_sum_n;
static FILE *g_sum_file;
extern char fzgx_gamedata_start[], fzgx_gamedata_end[], fzgx_gamebss_start[], fzgx_gamebss_end[];
extern uint32_t lbl_801A63C0;
static bool g_net_sum;
static unsigned g_ticks; /* waits for a retrace by the main game thread */

const unsigned char *fzgx_game_arena_base(void) { return g_arena_base; }
uint32_t fzgx_game_ticks(void) { return g_ticks; }
int fzgx_game_net_sum_on(void) { return g_net_sum; }

static void start_net_sum(void)
{
    fzgx_sh_range *ranges = g_sum_ranges;
    pointer_ranges(ranges);
    g_nsum_ranges = 3;
    fzgx_log("net sum: ranges %llx %llx %d %d %llx %llx %d %d %llx %llx %d %d", (unsigned long long)ranges[0].lo,
             (unsigned long long)ranges[0].hi, ranges[0].keep_offset, ranges[0].tag, (unsigned long long)ranges[1].lo,
             (unsigned long long)ranges[1].hi, ranges[1].keep_offset, ranges[1].tag, (unsigned long long)ranges[2].lo,
             (unsigned long long)ranges[2].hi, ranges[2].keep_offset, ranges[2].tag);
    const fzgx_net_range *theirs = fzgx_np_session() ? fzgx_net_peer_ranges(fzgx_np_session()) : NULL;
    for (int i = 0; theirs && i < FZGX_NET_RANGES; i++)
        ranges[g_nsum_ranges++] = (fzgx_sh_range){(uintptr_t)theirs[i].lo, (uintptr_t)theirs[i].hi, theirs[i].keep_offset, theirs[i].tag};
    FILE *peer = theirs ? NULL : fopen(NET_SUM_PEER, "r");
    if (peer) {
        unsigned long long lo, hi;
        int keep, tag;
        while (g_nsum_ranges < 6 && fscanf(peer, "%llx %llx %d %d", &lo, &hi, &keep, &tag) == 4) {
            if (lo >= hi || (keep != 0 && keep != 1) || tag < 1 || tag > 255) break;
            ranges[g_nsum_ranges++] = (fzgx_sh_range){(uintptr_t)lo, (uintptr_t)hi, keep, tag};
        }
        fclose(peer);
        fzgx_log("net sum: %d of the peer's ranges read from %s", g_nsum_ranges - 3, NET_SUM_PEER);
    }
    const fzgx_ns_block blocks[3] = {
        {g_arena_base, ARENA_SIZE},
        {(const unsigned char *)fzgx_gamedata_start, (size_t)(fzgx_gamedata_end - fzgx_gamedata_start) & ~(size_t)7},
        {(const unsigned char *)fzgx_gamebss_start, (size_t)(fzgx_gamebss_end - fzgx_gamebss_start) & ~(size_t)7},
    };
    if (fzgx_ns_init(blocks, 3, ranges, g_nsum_ranges, NET_SUM_SLICE) != 0) {
        fzgx_log("net sum: the game's memory cannot be described (data %p..%p, bss %p..%p)", (void *)fzgx_gamedata_start,
                 (void *)fzgx_gamedata_end, (void *)fzgx_gamebss_start, (void *)fzgx_gamebss_end);
        return;
    }
    g_net_sum = true;
    remove(NET_SUM_PREV);
    rename(NET_SUM_PATH, NET_SUM_PREV);
    g_sum_file = fopen(NET_SUM_PATH, "wb");
    if (!g_sum_file) fzgx_log("net sum: cannot write %s", NET_SUM_PATH);
    fzgx_log("net sum: every tick, the racers' blocks whole and %u KiB of the arena (%u MiB), the game's data (%.1f MiB) and bss (%.1f MiB) in turn: all of it "
             "every %u ticks", NET_SUM_SLICE >> 10, ARENA_SIZE >> 20, MIB(blocks[1].bytes), MIB(blocks[2].bytes), (unsigned)fzgx_ns_period());
}

/* Detector for the GX FIFO objects whose slices (632/633 and 648/649 of the sum) differ between the console and
 * Ryujinx at every period: avsystem.c:551-568 allocates the game's FIFOs and the frame table. Each tick of the
 * deterministic mode a change of their bytes is logged (FIFO_WATCH_LINES lines at most), and their state every
 * NET_SUM_LOG ticks, pointers written as arena or image offsets or "heap": two machines' logs then compare line by
 * line and the first line that differs says what, and from which tick. Cause not known yet. */
extern unsigned char lbl_8019E18C[], FifoObj[], lbl_801A6CD8[];
extern uint32_t lbl_801A6CE0, lbl_801A6CE4, lbl_801A6CD4;
extern uintptr_t *lbl_801A6D30;
enum { FIFO_WATCH_LINES = 150, FIFO_WATCH_TABLE = 7 * sizeof(uintptr_t), FIFO_WATCH_BYTES = 0x98 };
static struct fifo_watch {
    const char *name;
    const unsigned char *at;
    size_t bytes;
    unsigned char last[FIFO_WATCH_BYTES];
    bool seen;
} g_fw[] = {
    {"lbl_8019E18C", lbl_8019E18C, 0x84, {0}, false},
    {"FifoObj", FifoObj, 0x98, {0}, false},
    {"lbl_801A6CD8", lbl_801A6CD8, 8, {0}, false},
    {"lbl_801A6CD4", (const unsigned char *)&lbl_801A6CD4, 4, {0}, false},
    {"lbl_801A6CE0", (const unsigned char *)&lbl_801A6CE0, 4, {0}, false},
    {"lbl_801A6CE4", (const unsigned char *)&lbl_801A6CE4, 4, {0}, false},
    {"lbl_801A6D30", (const unsigned char *)&lbl_801A6D30, 8, {0}, false},
    {"*lbl_801A6D30", NULL, FIFO_WATCH_TABLE, {0}, false}, /* the table it points to, read when it lies in the arena */
};
static unsigned g_fw_lines;

/* A 64-bit word as this machine's ranges class it (the lowest tag first, as fzgx_sh_hash does). */
static int fifo_word(char *out, size_t room, uint64_t w)
{
    int hit = -1;
    for (int i = 0; i < 3; i++)
        if (w >= g_sum_ranges[i].lo && w < g_sum_ranges[i].hi && (hit < 0 || g_sum_ranges[i].tag < g_sum_ranges[hit].tag)) hit = i;
    if (hit >= 0 && g_sum_ranges[hit].tag == 1) return snprintf(out, room, " a+%llx", (unsigned long long)(w - g_sum_ranges[hit].lo));
    if (hit >= 0 && g_sum_ranges[hit].tag == 2) return snprintf(out, room, " i+%llx", (unsigned long long)(w - g_sum_ranges[hit].lo));
    if (hit >= 0) return snprintf(out, room, " heap");
    return snprintf(out, room, " %llx", (unsigned long long)w);
}

static void fifo_watch_log(const char *why, const struct fifo_watch *o, const unsigned char *bytes, size_t n)
{
    char line[512];
    int len = snprintf(line, sizeof line, "fifo watch: %s tick %u %s:", why, g_ticks, o->name);
    if (!bytes) len += snprintf(line + len, sizeof line - (size_t)len, " not in the arena");
    for (size_t at = 0; bytes && at < n && len < (int)sizeof line - 24; at += 8) {
        uint64_t w = 0;
        memcpy(&w, bytes + at, n - at < 8 ? n - at : 8);
        len += fifo_word(line + len, sizeof line - (size_t)len, w);
    }
    fzgx_log("%s", line);
}

static void fifo_watch(void)
{
    const uintptr_t table = (uintptr_t)lbl_801A6D30, arena = (uintptr_t)g_arena_base;
    g_fw[7].at = table >= arena && table - arena <= ARENA_SIZE - FIFO_WATCH_TABLE ? (const unsigned char *)table : NULL;
    const bool state = g_ticks % NET_SUM_LOG == 0;
    for (size_t k = 0; k < sizeof g_fw / sizeof g_fw[0]; k++) {
        struct fifo_watch *o = &g_fw[k];
        unsigned char now[FIFO_WATCH_BYTES] = {0};
        if (o->at) memcpy(now, o->at, o->bytes);
        const bool changed = !o->seen || memcmp(now, o->last, o->bytes) != 0;
        o->seen = true;
        memcpy(o->last, now, o->bytes);
        if (changed && g_fw_lines < FIFO_WATCH_LINES) {
            if (++g_fw_lines == FIFO_WATCH_LINES) fzgx_log("fifo watch: %u changes logged, only the state every %u ticks from now", g_fw_lines, (unsigned)NET_SUM_LOG);
            fifo_watch_log("change", o, o->at ? now : NULL, o->bytes);
        } else if (state) {
            fifo_watch_log("state", o, o->at ? now : NULL, o->bytes);
        }
    }
}

/* Detector for the ordering table's node pool (ord_tbl.c's static fzgx_ord_tbl_pool, net sum slice 641): in the two
 * dumps of 2026-12-21 its only differing words held addresses rounded down to 64 KiB (low 16 bits 0 or 1) in the
 * image or the arena, so they sit at another offset of each machine's range. Each deterministic tick scans the whole
 * pool (OrdTblWork's initPtr and initSize, the allocator lbl_801A66CC points at; the game rewinds it every frame, so at
 * the retrace the nodes of the frames before are still there) for such words. A value seen for the first time is
 * logged with its offset in the pool, the two words before it and the one after (ORD_WATCH_VALUES values at most:
 * the same value recurs at many offsets); every NET_SUM_LOG ticks, how many such words the pool holds. Cause not
 * known. */
enum { ORD_WATCH_VALUES = 48, ORD_WATCH_BYTES = 0x30000 };
static uint64_t g_ow_values[ORD_WATCH_VALUES]; /* the values logged, as this machine holds them */
static unsigned g_ow_nvalues;

static void ord_watch(void)
{
    const void *pool, *end;
    unsigned size;
    if (fzgx_ord_pool(&pool, &size, &end) != 0) return;
    const uintptr_t base = (uintptr_t)pool;
    if (!base || (base & 7) || size > ORD_WATCH_BYTES) return;
    const size_t words = size / 8;
    const uint64_t *word = (const uint64_t *)base;
    unsigned count = 0;
    for (size_t k = 0; k < words; k++) {
        const uint64_t v = word[k];
        if ((v & 0xFFFE) != 0) continue;
        int hit = -1;
        for (int i = 0; i < 2; i++) /* arena and image: the heap's offsets are not hashed */
            if (v >= g_sum_ranges[i].lo && v < g_sum_ranges[i].hi) hit = i;
        if (hit < 0) continue;
        count++;
        bool known = false;
        for (unsigned j = 0; j < g_ow_nvalues && !known; j++) known = g_ow_values[j] == v;
        if (known || g_ow_nvalues >= ORD_WATCH_VALUES) continue;
        g_ow_values[g_ow_nvalues++] = v;
        char line[256];
        int len = snprintf(line, sizeof line, "ord watch: tick %u new value at pool+0x%zx:", g_ticks, k * 8);
        for (long d = -2; d <= 1; d++) {
            const long at = (long)k + d;
            if (at < 0 || (size_t)at >= words) continue;
            len += snprintf(line + len, sizeof line - (size_t)len, "%s", d == 0 ? " [" : "");
            len += fifo_word(line + len, sizeof line - (size_t)len, word[at]);
            if (d == 0) len += snprintf(line + len, sizeof line - (size_t)len, " ]");
        }
        fzgx_log("%s", line);
        if (g_ow_nvalues == ORD_WATCH_VALUES) fzgx_log("ord watch: %u values logged, only the counts from now", g_ow_nvalues);
    }
    if (g_ticks % NET_SUM_LOG == 0)
        fzgx_log("ord watch: tick %u, %u words of the pool are addresses rounded to 64 KiB (pool used to +0x%llx)", g_ticks,
                 count, (unsigned long long)((uintptr_t)end - base));
}

/* Detector for net sum slices that differ between the console and Ryujinx only at ticks a dump does not cover: slice 71
 * (arena+0x470000, at tick 2027 of the VS script in three runs; cause not known), slice 309 (arena+0x1350000, at tick 961;
 * its records lie in sel.c's heap block, M-170), slice 640 (its last 0xc20 bytes the start of ord_tbl.c's pool, kept as
 * the check of M-166, whose fix made it equal), slice 646 (game bss, at tick 1950 in five runs; M-173, kept as its check)
 * and slice 651 (the last slice of the game's bss, at tick 2607 only in the seventeenth run; cause not known). At each tick that hashes one of
 * them, the hashes of its SLICE_WATCH_PIECE-byte pieces are logged with the same rule and ranges as the sum,
 * SLICE_WATCH_ROW to a line: the pieces that differ between two logs give the addresses, and nm the symbols of a slice
 * outside the arena. */
static const unsigned g_slice_watch[] = {71, 309, 640, 646, 651};
enum { SLICE_WATCH_PIECE = 128, SLICE_WATCH_ROW = 32, SLICE_WATCH_PIECES = NET_SUM_SLICE / SLICE_WATCH_PIECE };

static void slice_watch(void)
{
    static uint32_t hashes[SLICE_WATCH_PIECES];
    const uint32_t period = fzgx_ns_period();
    if (!period) return;
    const unsigned slice = g_ticks % period;
    bool watched = false;
    for (size_t k = 0; k < sizeof g_slice_watch / sizeof g_slice_watch[0]; k++) watched |= g_slice_watch[k] == slice;
    if (!watched) return;
    const int n = fzgx_ns_pieces(g_ticks, SLICE_WATCH_PIECE, hashes, SLICE_WATCH_PIECES);
    const size_t data = (size_t)(fzgx_gamedata_end - fzgx_gamedata_start) & ~(size_t)7;
    const size_t at = (size_t)slice * NET_SUM_SLICE;
    char where[32] = " the game's data";
    if (at < ARENA_SIZE) snprintf(where, sizeof where, " a+%zx", at);
    else if (at >= (size_t)ARENA_SIZE + data) fifo_word(where, sizeof where, (uint64_t)(uintptr_t)(fzgx_gamebss_start + (at - ARENA_SIZE - data)));
    fzgx_log("slice watch: tick %u slice %u starts at%s, %d pieces of %d bytes", g_ticks, slice, where, n, SLICE_WATCH_PIECE);
    for (int row = 0; row < n; row += SLICE_WATCH_ROW) {
        char line[400];
        int len = snprintf(line, sizeof line, "slice watch: tick %u piece %d:", g_ticks, row);
        for (int k = row; k < n && k < row + SLICE_WATCH_ROW; k++) len += snprintf(line + len, sizeof line - (size_t)len, " %08x", (unsigned)hashes[k]);
        fzgx_log("%s", line);
    }
}

/* Detector for axrna_obj (dol/adx/ax_rna.c, 16 AXRNAHandles of 0x158 bytes on the host, net sum slice 648): in the
 * dumps of tick 3560 of the ninth console against Ryujinx run its only differing words are the 4 bytes after `len` in
 * the handles' SJCK chunks (input_chunks and buffer_chunks at +0x60, 16 bytes each on LP64), 3 on the console and 0 on
 * Ryujinx. A change of a handle's `used` byte or of one of those padding words is logged with the chunks' `len`
 * (AXRNA_WATCH_LINES lines at most), and every NET_SUM_LOG ticks the handles in use: two machines' logs then show at
 * which tick and in which handle the padding parts. Cause not known. */
extern unsigned char axrna_obj[];
enum { AXRNA_HANDLES = 16, AXRNA_HANDLE = 0x158, AXRNA_CHUNK0 = 0x60, AXRNA_CHUNKS = 4, AXRNA_WATCH_LINES = 150 };
static uint32_t g_ax_last[AXRNA_HANDLES][1 + AXRNA_CHUNKS];
static bool g_ax_seen;
static unsigned g_ax_lines;

static void axrna_watch(void)
{
    const bool state = g_ticks % NET_SUM_LOG == 0;
    for (int h = 0; h < AXRNA_HANDLES; h++) {
        const unsigned char *o = axrna_obj + h * AXRNA_HANDLE;
        uint32_t now[1 + AXRNA_CHUNKS], len[AXRNA_CHUNKS];
        now[0] = o[0];
        for (int c = 0; c < AXRNA_CHUNKS; c++) {
            memcpy(&len[c], o + AXRNA_CHUNK0 + c * 16 + 8, 4);
            memcpy(&now[1 + c], o + AXRNA_CHUNK0 + c * 16 + 12, 4);
        }
        const bool changed = !g_ax_seen || memcmp(now, g_ax_last[h], sizeof now) != 0;
        memcpy(g_ax_last[h], now, sizeof now);
        const char *why = NULL;
        if (changed && g_ax_lines < AXRNA_WATCH_LINES) {
            if (++g_ax_lines == AXRNA_WATCH_LINES) fzgx_log("axrna watch: %u changes logged, only the state every %u ticks from now", g_ax_lines, (unsigned)NET_SUM_LOG);
            why = "change";
        } else if (state && now[0]) {
            why = "state";
        }
        if (why)
            fzgx_log("axrna watch: %s tick %u handle %d: used %u, len/padding in0 %d/%x in1 %d/%x buf0 %d/%x buf1 %d/%x", why, g_ticks, h,
                     (unsigned)now[0], (int)len[0], (unsigned)now[1], (int)len[1], (unsigned)now[2], (int)len[2], (unsigned)now[3], (int)len[3],
                     (unsigned)now[4]);
    }
    g_ax_seen = true;
}

/* Detector for slice 71's differing piece (arena+0x47a680..0x47a740, the last `Car` of sel.c's lbl_10_bss_49380,
 * inside the padding of its CarJoint unk_208[10..13]): equal at ticks 71, 723 and 1375, different at 2027 in every
 * console against Ryujinx run, with words that read as each machine's addresses with the high half byte-swapped. Each
 * deterministic tick compares the window with the tick before; a change is logged with the tick, the game mode and
 * every 8-byte word that changed, raw, ARENA_WATCH_ROW to a line (ARENA_WATCH_CHANGES changes at most). Two machines'
 * logs then give the tick of the write and its words. Cause not known. */
enum { ARENA_WATCH_LO = 0x47a680, ARENA_WATCH_HI = 0x47a740, ARENA_WATCH_CHANGES = 64, ARENA_WATCH_ROW = 8 };

static void arena_watch(void)
{
    static unsigned char last[ARENA_WATCH_HI - ARENA_WATCH_LO];
    static bool seen;
    static unsigned changes;
    if (!g_arena_base || changes >= ARENA_WATCH_CHANGES) return;
    const unsigned char *now = g_arena_base + ARENA_WATCH_LO;
    if (seen && memcmp(now, last, sizeof last) != 0) {
        char line[600];
        int len = 0, words = 0;
        for (size_t at = 0; at < sizeof last; at += 8) {
            if (memcmp(now + at, last + at, 8) == 0) continue;
            if (words % ARENA_WATCH_ROW == 0)
                len = snprintf(line, sizeof line, "arena watch: tick %u (mode %d submode %d):", g_ticks, game_mode_state.mode,
                               game_mode_state.submode);
            uint64_t was, is;
            memcpy(&was, last + at, 8);
            memcpy(&is, now + at, 8);
            len += snprintf(line + len, sizeof line - (size_t)len, " a+%zx %016llx->%016llx", ARENA_WATCH_LO + at,
                            (unsigned long long)was, (unsigned long long)is);
            if (++words % ARENA_WATCH_ROW == 0) fzgx_log("%s", line);
        }
        if (words % ARENA_WATCH_ROW) fzgx_log("%s", line);
        if (++changes == ARENA_WATCH_CHANGES) fzgx_log("arena watch: %u changes logged, no more", changes);
    }
    memcpy(last, now, sizeof last);
    seen = true;
}

static void net_sum_tick(void)
{
    static long long spent, worst;
    if (!g_net_sum) return;
    fifo_watch();
    ord_watch();
    slice_watch();
    axrna_watch();
    arena_watch();
    const long long t0 = fzgx_platform_real_time_base();
    const unsigned char *racers = fn_1_8C994();
    const unsigned nracers = racers ? fn_1_86624() : 0;
    struct {
        uint32_t racers, nracers, random;
        struct game_mode_view mode;
    } fixed = {nracers ? fzgx_sh_hash(racers, (size_t)nracers * RACER_BLOCK, g_sum_ranges, g_nsum_ranges) : 0, nracers, lbl_801A63C0,
               game_mode_state};
    const uint32_t sum = fzgx_ns_tick(g_ticks, &fixed, sizeof fixed);
    fzgx_np_sum(g_ticks, sum, fzgx_ns_period()); /* compared with the other console's, online */
    const long long dt = fzgx_platform_real_time_base() - t0;
    spent += dt;
    if (dt > worst) worst = dt;
    g_sum_buf[g_sum_n++] = sum;
    if (g_sum_n == NET_SUM_LOG) {
        if (g_sum_file && (fwrite(g_sum_buf, sizeof g_sum_buf, 1, g_sum_file) != 1 || fflush(g_sum_file) != 0)) {
            fzgx_log("net sum: %s could not be written, it stops", NET_SUM_PATH);
            fclose(g_sum_file);
            g_sum_file = NULL;
        }
        g_sum_n = 0;
    }
    if (g_ticks % NET_SUM_LOG) return;
    const double us = 1e6 / (double)FZGX_TIME_BASE_HZ;
    fzgx_log("net sum: tick %u (mode %d submode %d, %u racers) sum 0x%08x chain 0x%08x; %.0f us a tick, %.0f worst in the last %u",
             g_ticks, game_mode_state.mode, game_mode_state.submode, nracers, (unsigned)sum, (unsigned)fzgx_ns_chain(), (double)spent * us / NET_SUM_LOG,
             (double)worst * us, (unsigned)NET_SUM_LOG);
    spent = worst = 0;
}

static void start_state_hash(void)
{
    if (!fzgx_dbg_on(FZGX_DBG_STATE_HASH)) return;
    /* The SD file may hold "<interval> [<tick to dump>]"; the tick is rounded up to a sample. */
    unsigned every = STATE_HASH_EVERY, n = 0, dump = 0;
    FILE *f = fopen(STATE_HASH_OPTION, "r");
    if (f) {
        const int got = fscanf(f, "%u %u", &n, &dump);
        if (got >= 1 && n) every = n;
        if (got < 2) dump = 0;
        fclose(f);
    }
    fzgx_sh_range ranges[3];
    const uintptr_t image = pointer_ranges(ranges);
    const fzgx_sh_region regions[2] = {
        {"arena", g_arena_base, ARENA_SIZE, 0},
        {"image", (const unsigned char *)__data_start, (size_t)(__end__ - __data_start), (uintptr_t)__data_start - image},
    };
    if (fzgx_sh_start(STATE_HASH_PATH, STATE_HASH_PREV, regions, 2, ranges, 3, STATE_HASH_MAX_SAMPLES) != 0) {
        fzgx_log("state hash: cannot write %s", STATE_HASH_PATH);
        return;
    }
    g_sh_every = every;
    g_sh_dump = dump ? (dump + every - 1) / every * every : 0;
    if (g_sh_dump) fzgx_log("state hash: the memory of tick %u will be written whole to %s", g_sh_dump, STATE_DUMP_PATH);
    fzgx_log("state hash: recording to %s every %u ticks, %u samples at most; arena %u MiB, image variables %.1f MiB at image offset 0x%llx; "
             "the previous recording is kept as state_hash.prev.bin",
             STATE_HASH_PATH, every, (unsigned)STATE_HASH_MAX_SAMPLES, ARENA_SIZE >> 20, MIB(regions[1].bytes),
             (unsigned long long)regions[1].file_addr);
}

/* The kernel ids of the port's threads: a console crash report names the faulting thread by its id only, and the
 * console's tick-3560 dump ended in a fault of a thread the report could not place. (svcGetThreadList would list the
 * others too, but Ryujinx 1.1.1375 does not implement it and stops the emulator.) */
static void log_threads(const char *when)
{
    const struct { const char *name; Handle h; } named[] = {
        {"game", threadGetCurHandle()},
        {"render", fzgx_dk_thread_handle()},
        {"copier", fzgx_dk_copier_handle()},
        {"keys", fzgx_dk_keys_handle()},
        {"decode", (Handle)fzgx_gx_game_decode_handle()},
        {"audio out", (Handle)fzgx_ax_out_thread()},
        {"watchdog", fzgx_watchdog_thread()},
        {"cpuprof", fzgx_cpuprof_thread()},
    };
    char line[512];
    int len = snprintf(line, sizeof line, "threads (%s):", when);
    for (size_t k = 0; k < sizeof named / sizeof named[0]; k++) {
        u64 id;
        if (named[k].h == INVALID_HANDLE || R_FAILED(svcGetThreadId(&id, named[k].h))) continue;
        len += snprintf(line + len, sizeof line - (size_t)len, " %s 0x%llx", named[k].name, (unsigned long long)id);
        if (len >= (int)sizeof line) break;
    }
    fzgx_log("%s", line);
}

static void state_hash_tick(void)
{
    const unsigned ticks = g_ticks;
    if (!g_sh_every || ticks % g_sh_every) return;
    if (!fzgx_sh_active()) {
        fzgx_log("state hash: recording over after %u samples", fzgx_sh_samples());
        fzgx_sh_stop();
        g_sh_every = 0;
        return;
    }
    const long long t0 = fzgx_platform_real_time_base();
    fzgx_vi_state vi;
    fzgx_vi_get_state(&vi);
    const unsigned frame = fzgx_dk_frames();
    const uint32_t total = fzgx_sh_sample(ticks, vi.retrace_count, frame, game_mode_state.mode);
    fzgx_log("state hash: sample %u at tick %u (retrace %u, frame %u, mode %d submode %d): 0x%08x, %.1f ms", fzgx_sh_samples(), ticks,
             (unsigned)vi.retrace_count, frame, game_mode_state.mode, game_mode_state.submode, (unsigned)total,
             (double)(fzgx_platform_real_time_base() - t0) * 1000.0 / (double)FZGX_TIME_BASE_HZ);
    if (ticks == g_sh_dump) {
        /* On the console the write of about 60 MB outlasts the watchdog's 5 s of log silence, and the game faulted
         * during it twice: these lines date the write and name the threads around it. */
        log_threads("before the dump");
        fzgx_log("state hash: writing the memory of tick %u to state_dump.bin", ticks);
        const long long w0 = fzgx_platform_real_time_base();
        const int rc = fzgx_sh_dump(STATE_DUMP_PATH, STATE_DUMP_PREV, ticks);
        const double ms = (double)(fzgx_platform_real_time_base() - w0) * 1000.0 / (double)FZGX_TIME_BASE_HZ;
        if (rc == 0)
            fzgx_log("state hash: tick %u written to state_dump.bin in %.0f ms", ticks, ms);
        else
            fzgx_log("state hash: the dump of tick %u could not be written (%.0f ms)", ticks, ms);
    }
}

/* The deterministic mode (debug option deterministic): what the game sees no longer depends on the host's
 * timing. Its clock is virtual and starts at DET_START; a retrace is one event for all its threads; a disc read
 * is done at its call; the audio frames run here, a fixed number per retrace; PADRead returns the sample of
 * the retrace; the memory card is the image read at the mount, never written back. */
#define DET_START 820540800ll /* 2026-01-01 00:00:00, in seconds since 2000 */
static bool g_det;
static bool g_pilot; /* debug option cpu_pilot, never in the deterministic mode */
static unsigned g_video_hz = 60;

static uint32_t det_card_clock(void) { return (uint32_t)(DET_START + fzgx_platform_get_time_base() / FZGX_TIME_BASE_HZ); }

/* One player per screen (one_view.h): the view this console shows, -1 the game's own screen. Online it is the
 * console's player; alone in the deterministic mode a file one_view holding 0 or 1 picks it, so that two runs of
 * one script, one per view, can be compared. */
#define ONE_VIEW_PATH "sdmc:/switch/fzerogx/one_view"
static int g_one_view = -1;

extern u8 *lbl_1_bss_F68, *game_camera_entries; /* the game's camera manager and camera records */
u16 fn_1_A5DB0(void);                     /* its picture's height, in lines */

static void start_one_view(const fzgx_launch *launch)
{
    g_one_view = -1;
    if (launch->online) {
        if (launch->one_view && fzgx_np_session()) g_one_view = fzgx_net_player(fzgx_np_session());
    } else if (g_det) {
        FILE *f = fopen(ONE_VIEW_PATH, "r");
        if (f) {
            if (fscanf(f, "%d", &g_one_view) != 1 || g_one_view < 0 || g_one_view > 1) g_one_view = -1;
            fclose(f);
        }
    }
    if (g_one_view >= 0) fzgx_log("game: one player per screen: this console shows view %d", g_one_view + 1);
}

/* The display, of which the renderer only sees draws: the game's calls are wrapped (Makefile, --wrap). Which
 * sprites a view draws is known from where its setup (fn_1_5948) and its end (fn_1_627C) come; the buffer is
 * changed for the drawing only and put back, so the game's memory is the same on both consoles. */
enum { VIEW_RANGES = 64, SPRITES_MAX = 0x400 };
extern fzgx_sprite *lbl_1_data_1C504; /* the sprite buffer */
extern u16 lbl_1_bss_646D2;           /* how many sprites it holds */
static fzgx_view_range g_ranges_of_views[VIEW_RANGES];
static unsigned g_nranges_of_views;
static int g_open_view = -1;

static int quarters_shown(void)
{
    return g_one_view >= 0 && lbl_1_bss_F68 && lbl_1_bss_F68[FZGX_VIEW_MODE_AT] == FZGX_VIEWS_QUARTERS;
}

static void close_view(void)
{
    if (g_open_view < 0) return;
    fzgx_view_range *r = &g_ranges_of_views[g_nranges_of_views];
    if (g_nranges_of_views < VIEW_RANGES && lbl_1_bss_646D2 > r->first) {
        r->end = lbl_1_bss_646D2;
        r->view = (uint8_t)g_open_view;
        g_nranges_of_views++;
    }
    g_open_view = -1;
}

void __real_fn_1_5948(u32 view);
void __wrap_fn_1_5948(u32 view)
{
    close_view();
    __real_fn_1_5948(view);
    if (quarters_shown() && g_nranges_of_views < VIEW_RANGES) {
        g_open_view = (int)view;
        g_ranges_of_views[g_nranges_of_views].first = lbl_1_bss_646D2;
    }
}

void __real_fn_1_627C(s32 view);
void __wrap_fn_1_627C(s32 view)
{
    close_view();
    __real_fn_1_627C(view);
}

void __real_fn_1_4FD64(void);
void __wrap_fn_1_4FD64(void)
{
    static fzgx_sprite kept[SPRITES_MAX];
    close_view();
    const unsigned count = lbl_1_bss_646D2 < SPRITES_MAX ? lbl_1_bss_646D2 : SPRITES_MAX;
    if (!quarters_shown() || !lbl_1_data_1C504 || !count) {
        __real_fn_1_4FD64();
    } else {
        fzgx_sprite *sprites = lbl_1_data_1C504;
        memcpy(kept, sprites, count * sizeof *kept);
        fzgx_one_view_hud(sprites, count, g_ranges_of_views, g_nranges_of_views, g_one_view);
        __real_fn_1_4FD64();
        memcpy(sprites, kept, count * sizeof *kept);
    }
    g_nranges_of_views = 0;
}

/* Every retrace, before the game's next frame: in the deterministic mode this happens at the same point of the game
 * on every console, and the layout it writes is the same on all of them; only what the renderer shows differs. */
static void one_view_tick(void)
{
    if (g_one_view < 0) return;
    fzgx_one_view_layout(lbl_1_bss_F68, game_camera_entries, fn_1_8C994() && fn_1_86624() > 0);
    const int quarters = lbl_1_bss_F68 && lbl_1_bss_F68[FZGX_VIEW_MODE_AT] == FZGX_VIEWS_QUARTERS;
    fzgx_fr_set_view(quarters ? g_one_view : -1, quarters ? fn_1_A5DB0() : 480);
    static unsigned last = ~0u;
    const unsigned seen = lbl_1_bss_F68 ? (unsigned)lbl_1_bss_F68[FZGX_VIEW_MODE_AT] << 16 | (unsigned)lbl_1_bss_F68[FZGX_VIEW_MODE_AT + 1] << 8 |
                                              (fn_1_8C994() && fn_1_86624() > 0)
                                        : ~0u;
    if (seen != last && lbl_1_bss_F68) fzgx_log("one view: camera layout %u, %u view(s), %s", seen >> 16, seen >> 8 & 0xFF, seen & 1 ? "racing" : "no racer");
    last = seen;
    static unsigned ticks;
    if (++ticks % 120) return;
    unsigned n[3];
    int first[4];
    fzgx_fr_take_view_stats(n, first);
    if (n[0] || n[1])
        fzgx_log("one view: %u states enlarged, %u hidden, %u with a viewport off screen (first %d,%d %dx%d)", n[0], n[1], n[2], first[0],
                 first[1], first[2], first[3]);
}

/* At each retrace, on the game thread, after the game's own callbacks. */
static void retrace(void)
{
    static unsigned seen;
    static uint32_t held;
    if (g_det) {
        /* one script step per retrace: the frames the renderer presented are the host's business */
        int step;
        held = fzgx_pad_script_frame(&step);
        seen++;
        if (step >= 0) fzgx_log("game: auto_input step %d at tick %u", step + 1, seen);
    } else {
        /* auto_input counts presented frames: retraces run far faster than frames while the game boots */
        for (unsigned now = fzgx_dk_frames(); seen != now; seen++) {
            int step;
            held = fzgx_pad_script_frame(&step);
            if (step >= 0) fzgx_log("game: auto_input step %d at frame %u", step + 1, seen + 1);
        }
    }
    fzgx_dvd_pump();
    fzgx_card_pump();
    fzgx_pad_poll();
    if (g_det) fzgx_ax_push_tick(g_video_hz);
    fzgx_gx_game_flush();
    ghost_watch();
    if (pthread_equal(pthread_self(), g_main)) {
        g_ticks++;
        const int racing = game_mode_state.mode == MODE_RACE;
        unsigned l_held = fzgx_pad_nx_l_held();
        if (held & FZGX_PAD_SCRIPT_NXL) l_held |= 1u << fzgx_pad_script_port();
        const uint32_t handed = fzgx_cpu_drive_tick((held & FZGX_PAD_SCRIPT_CPU) && racing,
                                                    g_pilot && (racing || game_mode_state.mode == MODE_STORY), l_held);
        if (handed) fzgx_log("game: machines 0x%x handed to the computer driver at tick %u", handed, g_ticks);
        static unsigned piloted;
        if (piloted != fzgx_cpu_pilot_ports()) {
            piloted = fzgx_cpu_pilot_ports();
            fzgx_dk_set_pilot(piloted);
            fzgx_log("game: cpu pilot drives ports 0x%x at tick %u", piloted, g_ticks);
        }
        net_sum_tick();
        state_hash_tick();
        one_view_tick();
    }
    static long long stat_t0;
    static int stat_logs, cache_on = 1, ab_cache = -1;
    if (ab_cache < 0) ab_cache = fzgx_dbg_on(FZGX_DBG_DRAW_CACHE_AB) != 0;   /* asked once: it may look for an SD file */
    long long now_ticks = fzgx_platform_real_time_base();
    if (stat_logs < VI_STAT_LOG_MAX && now_ticks - stat_t0 >= 2 * FZGX_TIME_BASE_HZ) {
        fzgx_vi_thread_stats th[FZGX_VI_STAT_SLOTS];
        fzgx_vi_take_stats(th);
        double irq_wait, cb_avg, cb_max;
        unsigned cbs = fzgx_os_take_irq_stats(&irq_wait, &cb_avg, &cb_max);
        double dec_ms, dec_kib, dec_wait_ms;
        unsigned decodes;
        fzgx_gx_game_take_stats(&dec_ms, &decodes, &dec_kib, &dec_wait_ms);
        double block_ms;
        unsigned blocks;
        fzgx_gx_game_take_flush_block(&block_ms, &blocks);
        unsigned n = 0;
        for (int i = 0; i < FZGX_VI_STAT_SLOTS; i++) n += th[i].calls;
        if (stat_t0 && n) {
            char line[480];
            int len = snprintf(line, sizeof line, "vi: %u retraces in 2 s;", n);
            for (int i = 0; i < FZGX_VI_STAT_SLOTS && len < (int)sizeof line; i++)
                if (th[i].calls)
                    len += snprintf(line + len, sizeof line - (size_t)len, " thread %d: %u waits, work %.1f ms avg / %.1f worst, wait %.1f avg;", i,
                                    th[i].calls, th[i].work_avg_ms, th[i].work_max_ms, th[i].wait_avg_ms);
            if (ab_cache) len += snprintf(line + len, sizeof line - (size_t)len, " [draw cache: %s]", cache_on ? "on" : "off");
            unsigned ticks, skipped = fzgx_vi_take_skipped(&ticks);
            if (g_frame_skip) len += snprintf(line + len, sizeof line - (size_t)len, " frames not drawn: %u of %u;", skipped, ticks);
            fzgx_log("%s audio: %u callbacks, %.2f ms avg / %.1f ms worst, game threads blocked by them %.1f ms; "
                     "gx decode (own thread unless sync_decode): %u flushes, %.0f ms in 2 s (%.0f of them waiting for the renderer), %.0f KiB; "
                     "game thread blocked in a flush by a full job queue: %.0f ms, %u times",
                     line, cbs, cb_avg, cb_max, irq_wait, decodes, dec_ms, dec_wait_ms, dec_kib, block_ms, blocks);
            {
                unsigned dl_inl, dl_ref;
                size_t dl_inl_bytes, dl_ref_bytes;
                fzgx_gx_dl_take_stats(&dl_inl, &dl_inl_bytes, &dl_ref, &dl_ref_bytes);
                unsigned chk, chg, unm, drp;
                fzgx_gx_dl_take_check_stats(&chk, &chg, &unm, &drp);
                fzgx_log("gx display lists in 2 s: %u copied into the stream at the call (%.0f KiB), %u called by address (%.0f KiB; %u read by the "
                         "decoder and compared with the call, %u changed, %u without a record, %u not recorded)", dl_inl,
                         (double)dl_inl_bytes / 1024.0, dl_ref, (double)dl_ref_bytes / 1024.0, chk, chg, unm, drp);
                char dl_reports[4][240];
                const unsigned ndl = fzgx_gx_dl_take_reports(dl_reports, 4);
                for (unsigned i = 0; i < ndl; i++) fzgx_log("%s", dl_reports[i]);
            }
            if (g_audio) {
                fzgx_ax_stats as;
                fzgx_ax_take_stats(&as);
                fzgx_log("ax: %u frames; music (stream voices): up to %u, mean |s| %.0f, peak %u; effects (normal voices): up to %u, mean |s| %.0f, peak %u; "
                         "main bus peak %u, %u samples clipped",
                         as.frames, as.voices_stream, as.mean_stream, as.peak_stream, as.voices_normal, as.mean_normal, as.peak_normal,
                         as.peak_out, as.clipped);
                char vl[600];
                int vn = 0;
                for (unsigned k = 0; k < as.nvoices && vn < (int)sizeof vl - 80; k++) {
                    const fzgx_ax_voice *v = &as.voice[k];
                    vn += snprintf(vl + vn, sizeof vl - (size_t)vn, " [#%u %s %s ratio %.3f ve 0x%04x mix L 0x%04x R 0x%04x, %u frames, mean %.0f peak %u]",
                                   v->id, v->format == 0 ? "ADPCM" : v->format == 0x0A ? "PCM16" : v->format == 0x19 ? "PCM8" : "?",
                                   v->type ? "stream" : "normal", v->ratio / 65536.0, v->ve, v->mix_l, v->mix_r, v->frames, v->mean, v->peak);
                }
                if (as.nvoices) fzgx_log("ax voices (loudest first):%s", vl);
                fzgx_mix_hot hot[FZGX_MIX_HOT_MAX];
                unsigned nh = fzgx_mix_take_hot(hot);
                char hl[600];
                int hn = 0;
                for (unsigned k = 0; k < nh; k++)
                    hn += snprintf(hl + hn, sizeof hl - (size_t)hn, " [#%u %c mode 0x%x input %d auxA %d auxB %d pan %d span %d fader %d level %d]",
                                   hot[k].id, hot[k].at, (unsigned)hot[k].mode, hot[k].input, hot[k].aux_a, hot[k].aux_b, hot[k].pan, hot[k].span,
                                   hot[k].fader, hot[k].level);
                if (nh) fzgx_log("mix at the +6 dB clamp (first voices):%s", hl);
            }
            uint32_t cam668;
            memcpy(&cam668, live_camera_state + 0x668, sizeof cam668);
            fzgx_log("state: mode %d submode %d (next %d/%d, previous %d/%d), lbl_1_bss_26C28 %d, live camera word 0x668 0x%x, wide mode %u",
                     game_mode_state.mode, game_mode_state.submode, game_mode_state.next_mode, game_mode_state.next_submode,
                     game_mode_state.prev_mode, game_mode_state.prev_submode, (int)lbl_1_bss_26C28, (unsigned)cam668, (unsigned)lbl_1_bss_6F5F0);
            {
                struct fzgx_ghost_probe gp;
                fzgx_ghost_probe_read(&gp);
                /* ghostActive, ghostMode, ghostBonus, ghostCount, ghostShowTime, ghostTime, ghostTimer and ghostDiff, the names fn_1_ED540 reads, are macros over these members */
                if (gp.count != 0 || gp.show != 0)
                    fzgx_log("ghost: mode %d; count %u show %u time %d lap timer %u diff %d bonus %u",
                             game_mode_state.mode, (unsigned)gp.count, (unsigned)gp.show, (int)gp.time, (unsigned)gp.timer, (int)gp.diff, (unsigned)gp.bonus);
                fzgx_log("ghost2: mode %d race type %u; active %u GhostCalc id %d story 0x%x staff 0x%x bonus %u",
                         game_mode_state.mode, (unsigned)lbl_1_data_5B7C, (unsigned)gp.active, (int)gp.calc, (unsigned)gp.sel_story,
                         (unsigned)gp.sel_staff, (unsigned)gp.bonus);
            }
            char prof[1500];
            if (fzgx_gx_game_take_profile(prof, sizeof prof)) fzgx_log("%s", prof);
            char fmt_lines[6][300];
            const unsigned nfmt = fzgx_gx_game_take_formats(fmt_lines, 6);
            for (unsigned i = 0; i < nfmt; i++) fzgx_log("%s", fmt_lines[i]);
            if (stat_logs % MEM_LOG_EVERY == 0) log_memory();
            stat_logs++;
            if (ab_cache) fzgx_gx_game_set_draw_cache(cache_on = !cache_on);   /* the next window runs the other way */
        }
        stat_t0 = now_ticks;
    }
    if (!fzgx_applet_running() && pthread_equal(pthread_self(), g_main)) {
        fzgx_log("game: exit requested");
        leave(0);
    }
}

/* Online: waits for the other console's game to be loaded too, gives it this one's pointer ranges for the checksum, and
 * hands the pads to the session. False when it did not come. */
static bool join_other_console(void)
{
    fzgx_sh_range own[3];
    fzgx_net_range ranges[FZGX_NET_RANGES];
    pointer_ranges(own);
    for (int i = 0; i < FZGX_NET_RANGES; i++)
        ranges[i] = (fzgx_net_range){own[i].lo, own[i].hi, (uint8_t)own[i].keep_offset, (uint8_t)own[i].tag};
    fzgx_log("online: this console's game is loaded, waiting for the other one");
    if (!fzgx_np_enter_game(ranges)) return false;
    fzgx_pad_set_exchange(fzgx_net_player(fzgx_np_session()), fzgx_np_exchange);
    return true;
}

int fzgx_game_run(const fzgx_launch *launch)
{
    static bool ran;
    if (ran) return -1;
    ran = true;
    const fzgx_disc *d = &launch->disc;

    void *arena = fzgx_arena_alloc();
    if (!arena) {
        fzgx_log("game: no memory for the %u MiB arena", ARENA_SIZE >> 20);
        return -1;
    }
    memset(arena, 0, ARENA_SIZE);
    g_arena_base = arena;
    fzgx_dbg_set_run(launch->debug);
    g_det = fzgx_dbg_on(FZGX_DBG_DETERMINISTIC) != 0 || launch->online;
    g_pilot = !g_det && fzgx_dbg_on(FZGX_DBG_CPU_PILOT) != 0;
    if (g_pilot) fzgx_log("game: cpu pilot on: L hands a player's machine to the computer driver and back");
    long long now = g_det ? DET_START : (long long)time(NULL) - SECS_1970_TO_2000;
    fzgx_platform_virtual_time(g_det);
    fzgx_os_init(arena, ARENA_SIZE, now);
    fzgx_gx_addr_set_arena(arena, ARENA_SIZE);
    /* The whole program image right after the arena, before anything is mapped on first use: an image pointer's GX
     * address (the texture images and display lists of the game's static data) is then its offset from the image's
     * start plus a base that only the arena's size sets, the same on every machine and at every load address. Mapped
     * on first use, its 1 MiB span was clipped by where the kernel loaded the image, which moved every later base. */
    fzgx_sh_range image_ranges[3];
    const uintptr_t image = pointer_ranges(image_ranges);
    if (fzgx_gx_addr_add((const void *)image, (size_t)((uintptr_t)__end__ - image)) != 0)
        fzgx_log("game: the program image has no GX addresses of its own: they will depend on the load address");
    fzgx_os_set_report(report);
    fzgx_os_set_exit(on_panic, on_reset);
    fzgx_os_thread_init();
    fzgx_os_set_deterministic(g_det);
    fzgx_vi_set_deterministic(g_det);
    fzgx_dvd_set_deterministic(g_det);
    fzgx_gx_game_set_deterministic(g_det);
    fzgx_pad_set_latched(g_det);
    fzgx_card_set_session(g_det);
    fzgx_card_set_clock(g_det ? det_card_clock : NULL);
    fzgx_ax_set_pushed(g_det);
    if (g_det)
        fzgx_log("game: deterministic mode: virtual clock from 2026-01-01, one retrace for all threads, disc reads done at "
                 "their call, audio frames on the game thread, pads latched per retrace, memory card not written back");
    g_main = pthread_self();
    for (int i = 0; i < FZGX_DBG_COUNT; i++)
        if (fzgx_dbg_on(i)) fzgx_log("game: debug option %s on (%s)", fzgx_dbg_name(i), launch->debug >> i & 1u ? "launcher" : "SD file");
    if (fzgx_dbg_on(FZGX_DBG_TRACE_BOOT)) fzgx_os_set_trace(1);

    if (fzgx_dvd_mount(d->path) != 0) {
        fzgx_log("game: cannot mount %s", d->path);
        return -1;
    }
    fzgx_log("game: %s mounted, %d little-endian files", d->game_id, fzgx_dvd_le_count());
    load_dol_image(d->game_id);
    /* The video modes the game accepts are those of the version its code was built from (the
     * USA code panics on EURGB60), whatever the disc's region. */
    bool pal_code = BUILT_GAME_ID[3] == 'P';
    if ((d->game_id[3] == 'P') != pal_code)
        fzgx_log("game: %s disc run by %s code: %s video", d->game_id, BUILT_GAME_ID, pal_code ? "PAL" : "NTSC");
    fzgx_vi_init(pal_code, pal_code ? launch->refresh_hz : 60);
    fzgx_os_set_eurgb60(pal_code && launch->refresh_hz != 50);
    g_video_hz = pal_code && launch->refresh_hz == 50 ? 50 : 60;
    g_frame_skip = launch->frame_skip;
    fzgx_vi_set_frame_skip(launch->frame_skip);   /* the config's FZGX_SKIP_* are vi_port.h's FZGX_VI_SKIP_* */
    if (launch->frame_skip) fzgx_log("game: frame skip %s", fzgx_skip_name(launch->frame_skip));
    uint8_t disk_id[0x20];
    if (dvdfs_read(0, disk_id, sizeof disk_id) != 0) {
        fzgx_log("game: cannot read the disc ID");
        fzgx_dvd_unmount();
        return -1;
    }
    fzgx_os_init_low_memory(disk_id, __OSTVMode);
    fzgx_card_trace = log_card_call;
    fzgx_card_configure(0, launch->memcard_a, d->game_id, d->game_id + 4, d->game_id[3] == 'J' ? 1 : 0);
    /* 4:3 stretch stretches the game's 4:3 picture over the screen, which only looks right with the game's own Wide
     * Screen option on (it draws 16:9 into that picture): the save is read with the option set, the card image is not
     * changed. Choosing normal in the options menu holds for the session only. */
    fzgx_card_force_wide(launch->wide);
    if (launch->wide) fzgx_log("game: 4:3 stretch: the Wide Screen option of f_zero.dat is read as on");

    /* The REL modules' bss lies between fzgx_gamebss_start and libnx's .bss (game_archive.py), which only the loader
     * zeroes: registration clears each module's range, but not the alignment padding between two of them, which the
     * determinism checksum hashes too. Nothing else lies there. */
    extern char __bss_start__[];
    const uintptr_t rel_bss = (uintptr_t)fzgx_gamebss_start, libnx_bss = (uintptr_t)__bss_start__;
    if (libnx_bss > rel_bss) memset(fzgx_gamebss_start, 0, (size_t)(libnx_bss - rel_bss));
    for (size_t i = 0; i < sizeof MODULES / sizeof MODULES[0]; i++)
        if (fzgx_os_register_module(&MODULES[i]) != 0) fzgx_log("game: module %s not registered", MODULES[i].name);

    fzgx_ax_set_irq_lock(fzgx_os_irq_enter, fzgx_os_irq_leave);
    g_audio = launch->audio;
    int ax = launch->audio ? fzgx_ax_start() : -1;
    if (!launch->audio) fzgx_log("game: audio = 0: no audio thread, running silent");
    else if (ax != 0) fzgx_log("game: audio output did not start (%d); running silent", ax);
    if (fzgx_gx_game_start(launch->aspect == FZGX_ASPECT_16_9 ? FZGX_DK_ASPECT_16_9 : launch->aspect == FZGX_ASPECT_4_3_STRETCH ? FZGX_DK_ASPECT_4_3_STRETCH : FZGX_DK_ASPECT_4_3, launch->efb_scale, fzgx_log) != 0) {
        if (ax == 0) fzgx_ax_stop();
        fzgx_dvd_unmount();
        return -1;
    }
    fzgx_clock_start(launch->overclock);
    fzgx_dk_set_show_fps(launch->show_fps);
    fzgx_vi_set_retrace_hook(retrace);
    fzgx_dvd_set_open_hook(on_file_open);
    fzgx_vi_set_skip_callback(fzgx_gx_game_set_skip);
    if (fzgx_dbg_on(FZGX_DBG_BACKLOG_SKIP)) {
        fzgx_log("game: frame skip auto also reacts to a backed-up decode queue (debug option backlog_skip)");
        fzgx_vi_set_backlog_callback(fzgx_gx_game_backlog);
    }
    start_captures();
    start_draw_trace();
    start_draw_filter();
    start_auto_input();
    start_state_hash();
    const bool alone = launch->online && !join_other_console();
    start_one_view(launch);
    if (g_det) start_net_sum();

    got_snapshot();
    fzgx_log("game: entering main");
    fzgx_watchdog_start(threadGetCurHandle(), fzgx_dk_thread_handle());
    if (fzgx_dbg_on(FZGX_DBG_CPU_PROFILE))
        fzgx_cpuprof_start(threadGetCurHandle(), fzgx_gx_game_decode_handle(), fzgx_dk_thread_handle());
    log_threads("at start");
    if (alone) {
        g_exit_code = 0; /* the other console's game never came: nothing to play */
    } else if (setjmp(g_exit) == 0) {
        static char arg0[] = "fzerogx";
        static char *argv[] = {arg0, NULL};
        fzgx_game_main(1, argv);
        g_exit_code = 0;
    }
    fzgx_cpuprof_stop();
    fzgx_watchdog_stop();
    fzgx_clock_stop();
    fzgx_log("game: left main (%d)", g_exit_code);

    fzgx_pad_set_exchange(0, NULL);
    fzgx_np_close();
    fzgx_vi_set_skip_callback(NULL);
    fzgx_vi_set_backlog_callback(NULL);
    fzgx_vi_set_retrace_hook(NULL);
    fzgx_dvd_set_open_hook(NULL);
    fzgx_dvd_set_read_hook(NULL);
    fzgx_pad_script_start(NULL, 0);
    fzgx_sh_stop();
    if (g_sum_file) {
        if (g_sum_n) fwrite(g_sum_buf, sizeof *g_sum_buf, g_sum_n, g_sum_file);
        fclose(g_sum_file);
        g_sum_file = NULL;
    }
    /* While the renderer, the sound and the disc still serve their waits. */
    int left = fzgx_os_thread_shutdown(2000);
    fzgx_gx_game_stop();
    if (ax == 0) fzgx_ax_stop();
    fzgx_dvd_unmount();
    if (left != 0) left = fzgx_os_thread_shutdown(2000); /* those whose wait ended with the teardown */
    if (left != 0) fzgx_log("game: %d game host thread(s) did not stop: close hbmenu before the next game", left);
    return g_exit_code;
}
