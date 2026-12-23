/* Debug options of the port: what a run can switch on to find a fault (traces, captures, profiles) and the
 * launcher's "Debug options" view that sets them. Each option is off, on for the next run only, or on
 * for every run; a run asks fzgx_dbg_on, which also honours the SD file of the same name in
 * sdmc:/switch/fzerogx/ (how the options were switched on before the launcher had a view for them, and
 * how scripted runs still do it). */
#ifndef FZGX_DEBUG_H
#define FZGX_DEBUG_H

typedef enum { FZGX_DBG_OFF = 0, FZGX_DBG_ONCE = 1, FZGX_DBG_ALWAYS = 2, FZGX_DBG_MODES } fzgx_dbg_mode;

/* The options with a state of their own (the order is the view's). */
typedef enum {
    FZGX_DBG_TRACE_BOOT,      /* boot_trace: OS, DVD and CARD calls in the log */
    FZGX_DBG_CAPTURE_FRAMES,  /* one rendered frame in 30 written to captures/ (the SD file may set another interval) */
    FZGX_DBG_GPU_PROFILE,     /* GPU timestamps and the decode profile in the log */
    FZGX_DBG_SYNC_DECODE,     /* decode the GX FIFO on the game thread instead of its own thread */
    FZGX_DBG_FRAME_UNCACHED,  /* the frame's vertices in uncached GPU memory (the old behaviour) */
    FZGX_DBG_NO_DRAW_CACHE,   /* every draw decoded afresh: the decoded draw cache is not used (an A/B switch for a rendering fault) */
    FZGX_DBG_NO_NATIVE_TEX,   /* every texture uploaded as RGBA8, none as BC1, R8 or RG8 (an A/B switch for a texture fault) */
    FZGX_DBG_NO_MIPS,         /* only the base level of every texture uploaded and sampled (the behaviour before mip maps) */
    FZGX_DBG_DRAW_CACHE_AB,   /* every other 2 s stats window decodes with the draw cache off (the vi line says which): is the cache worth its lookups */
    FZGX_DBG_STATE_STATS,     /* per frame, how the bound state differs from the previous one (the perf lines gain a "state changes" line) */
    FZGX_DBG_CPU_PROFILE,     /* sample the game, decode and render threads' PC about 450 times a second each (cpuprof lines in the log; tools/cpuprof_report.py) */
    FZGX_DBG_BACKLOG_SKIP,    /* Frame skip auto also reacts to the decode queue backing up, not to lateness alone (off by default: console runs showed no gain) */
    FZGX_DBG_KEEP_LOGS,       /* each start keeps the previous run's log as fzerogx.log.1, .2 ... (read at start from config.ini, so it takes effect from the next start) */
    FZGX_DBG_UBER_ONLY,       /* every state drawn with the ubershader, no specialised module (an A/B switch for the GPU fault) */
    FZGX_DBG_NO_FMT_REUSE,    /* the vertex format's key compared with the CP registers at every draw, as before cp_serial (an A/B switch for the GPU fault) */
    FZGX_DBG_DESC_REWRITE,    /* every descriptor written again even when its bytes are the ones already there, as before the skip (an A/B switch for the GPU fault) */
    FZGX_DBG_DL_COPY_ALL,     /* every display list up to 1 MiB copied into the stream at its call, not only those of 16 KB or less (an A/B switch for the GPU fault) */
    FZGX_DBG_DESC_INPLACE,    /* the descriptor initialisers called on the set the GPU reads, as before the skip: the real old code (an A/B switch for the GPU fault) */
    FZGX_DBG_DL_CHECK,        /* display lists left as calls fingerprinted at the call and again when decoded, a changed one reported (off by default: 7 % of the game and decode threads each in a two-player race, and no list seen changed) */
    FZGX_DBG_STATE_HASH,      /* the determinism test: the game's memory hashed per page every 60 ticks (the SD file may set another interval) into state_hash.bin, the run before kept as state_hash.prev.bin (tools/state_diff.py compares two runs) */
    FZGX_DBG_DETERMINISTIC,   /* the deterministic mode online play needs: the game's clock, the retrace, the disc, the audio frames and the pads no longer follow the host's timing, and the memory card is a copy in memory that is never written back */
    FZGX_DBG_CPU_PILOT,       /* in a race the Switch's L hands that player's machine to the game's computer driver and back (cpu_drive.h); off in the deterministic mode */
    FZGX_DBG_COUNT
} fzgx_dbg_id;

/* File name (also the config.ini key, as "debug_<name>") and the text the launcher shows. */
const char *fzgx_dbg_name(int id);
const char *fzgx_dbg_label(int id);
const char *fzgx_dbg_mode_name(int mode);   /* "off", "once", "always" */
/* The mode named by text, -1 if it is none of the three. */
int fzgx_dbg_mode_from(const char *text);
/* The option named by its file name, -1 if there is none. */
int fzgx_dbg_id_from(const char *name);

/* The options (bit n = option n) the launcher switched on for this run. */
void fzgx_dbg_set_run(unsigned mask);
/* 1 if the launcher switched the option on for this run or its SD file exists. */
int fzgx_dbg_on(int id);

#endif
