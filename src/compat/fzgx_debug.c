#include "fzgx_debug.h"

#include <stdio.h>
#include <string.h>

#define ROOT "sdmc:/switch/fzerogx/"

static const struct { const char *name, *label; } DEFS[FZGX_DBG_COUNT] = {
    { "trace_boot", "Boot trace (OS, DVD, CARD calls in the log)" },
    { "capture_frames", "Frame captures (1 frame in 30 to captures/)" },
    { "gpu_profile", "GPU and decode profile in the log" },
    { "sync_decode", "Decode on the game thread (no decode thread)" },
    { "frame_uncached", "Uncached memory for the frame's vertices" },
    { "no_draw_cache", "Decode every draw afresh (no draw cache)" },
    { "no_native_tex", "Textures as RGBA8 only (no BC1, R8, RG8)" },
    { "no_mips", "Textures without mip maps" },
    { "draw_cache_ab", "A/B: draw cache off every other 2 s" },
    { "state_stats", "Count the state changes between draws (log)" },
    { "cpu_profile", "CPU profile: sample the game, decode, render threads" },
    { "backlog_skip", "Frame skip auto: also when decode backs up" },
    { "keep_logs", "Keep each run's log as fzerogx.log.N (always)" },
    { "uber_only", "Ubershader only (no specialised shaders)" },
    { "no_fmt_reuse", "Vertex format key compared at every draw" },
    { "desc_rewrite", "Rewrite identical descriptors (old behaviour)" },
    { "dl_copy_all", "Copy every display list at its call" },
    { "desc_inplace", "Initialise descriptors in place (old code)" },
    { "dl_check", "Check display lists changed before decoding" },
    { "state_hash", "Determinism test: hash the game's memory per page" },
    { "deterministic", "Deterministic mode (virtual clock, session card)" },
    { "cpu_pilot", "CPU pilot: L hands your machine to the computer" },
};

static const char *const MODES[FZGX_DBG_MODES] = { "off", "once", "always" };

static unsigned g_run;

const char *fzgx_dbg_name(int id) { return id >= 0 && id < FZGX_DBG_COUNT ? DEFS[id].name : ""; }
const char *fzgx_dbg_label(int id) { return id >= 0 && id < FZGX_DBG_COUNT ? DEFS[id].label : ""; }
const char *fzgx_dbg_mode_name(int mode) { return mode >= 0 && mode < FZGX_DBG_MODES ? MODES[mode] : MODES[0]; }

int fzgx_dbg_mode_from(const char *text)
{
    for (int i = 0; i < FZGX_DBG_MODES; i++)
        if (!strcmp(text, MODES[i])) return i;
    return -1;
}

int fzgx_dbg_id_from(const char *name)
{
    for (int i = 0; i < FZGX_DBG_COUNT; i++)
        if (!strcmp(name, DEFS[i].name)) return i;
    return -1;
}

void fzgx_dbg_set_run(unsigned mask) { g_run = mask; }

int fzgx_dbg_on(int id)
{
    if (id < 0 || id >= FZGX_DBG_COUNT) return 0;
    if (g_run >> id & 1u) return 1;
    char path[96];
    snprintf(path, sizeof path, ROOT "%s", DEFS[id].name);
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}
