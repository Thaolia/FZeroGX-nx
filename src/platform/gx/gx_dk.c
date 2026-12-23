/*
 * deko3d backend of the GX renderer (see gx_dk.h). Memory follows the console's limits: a few
 * large blocks, suballocated (never a block per resource), two frames in flight with one command
 * buffer, fence and data ring per slot, fence waits in 2 s steps that give up only when the queue
 * reports a fault.
 */
#include "gx_dk.h"

#include <pthread.h>
#include <stdarg.h>
#include <stddef.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <deko3d.h>
#include <switch.h>

#include "fzgx_debug.h"
#include "gx_addr.h"
#include "gx_copy.h"
#include "gx_gp.h"
#include "gx_spec_build.h"
#include "gx_spec_keys.h"
#include "gx_texture.h"

#define SCREEN_W 1280
#define SCREEN_H 720
/* render-target pixels per EFB pixel: fzgx_dk_config.efb_scale, 2 unless 1 was asked for */
#define EFB_SCALE (g.scale == 1 ? 1 : 2)
#define EFB_W (FZGX_EFB_W * EFB_SCALE)
#define EFB_H (FZGX_EFB_H * EFB_SCALE)
#define SLOTS 2
/* Three images: with two, the display copy's dkQueueAcquireImage (mid-recording) waited for the flip of the
 * image on screen, so a frame whose recording and GPU time passed one retrace together took two. */
#define SCREEN_IMAGES 3
/* A title-scene frame reaches 212,161 vertices, 3,018 states and 60 copies (decomp 6c391e907): about
 * 23 MiB of vertices and 12 MiB of uniforms, with room to spare here. */
#define CMD_SIZE (4u << 20)
#define VTX_SIZE (32u << 20)
#define UBO_SIZE (16u << 20)
#define STAGE_SIZE (8u << 20)
/* Decoded textures and EFB copies have separate pools and descriptor ranges: decoded textures are
 * dropped together when theirs fills up, while a copy keeps its image and contents, which the game
 * may draw for many frames after a single copy (menu buttons rendered once, then reused). */
#define TEX_POOL_SIZE (96u << 20)
#define COPY_POOL_SIZE (64u << 20)
#define MAX_TEX 2048             /* descriptors: 0 a white texel, decoded textures, copies, the EFB */
#define COPY_BASE 1536           /* 1 to COPY_BASE - 1 decoded textures, COPY_BASE to DEPTH_DESC - 1 copies */
#define EFB_DESC (MAX_TEX - 1)   /* the EFB colour, read by the texture copy pass */
#define DEPTH_DESC (MAX_TEX - 2) /* the EFB depth, read by depth copies */
#define SAMPLER_KEYS 64          /* sampler descriptors MAX_TEX + key: one per sampler_key, for copies */
#define COPY_UBO_SIZE 256u       /* one texture copy's uniforms (DK_UNIFORM_BUF_ALIGNMENT) */
#define XF_UBO_SIZE 3328u        /* sizeof(fzgx_xf_uniforms) rounded to DK_UNIFORM_BUF_ALIGNMENT */
#define TEV_UBO_SIZE 512u
#define FENCE_STEP_NS 2000000000ull
#define FENCE_STEPS 10
#define PERF_PERIOD_NS 2000000000ull  /* a perf line at most every 2 s, the watchdog's silence is 5 s */
#define SLOW_FRAME_NS 100000000ull    /* a frame whose GPU or recording time passes 100 ms is logged */
#define SLOW_FRAME_LINES 20           /* then one slow frame in 50 */
#define LIGHT_FRAME_LINES 40          /* presented frames with a quarter of the usual draws logged, then one in 20 */
#define BASE_CODE_SIZE (512u << 10)   /* the ubershaders, copy and debug shaders */
#define SPEC_CACHE 8192               /* specialisation lookups remembered by key hash (power of 2) */
#define SPEC_LOG_MAX 4096             /* unknown keys logged per run */

typedef struct tex_entry {
    uint64_t hash;               /* of the source bytes and palette when decoded */
    uint32_t epoch;              /* g.tex_epoch at which the source last matched hash */
    uint32_t address, tlut_address;
    uint16_t width, height;
    uint8_t format, tlut_format;
    uint8_t sampler_key;
    uint8_t kind;                /* FZGX_NT_*: the format of the image */
    uint8_t levels;              /* mip levels the image holds: fewer than asked when BC1 or the readable memory cuts them */
    uint32_t lod_key;            /* what the sampler was built from besides the key: lod_key_of */
    uint32_t src_bytes;          /* source bytes the hash covers: the chain's, or its base level's if the rest was unreadable */
    unsigned frame;              /* last frame that drew it */
    uint8_t efb_copy;            /* an image the EFB is copied into (texture copy), not a decode */
    uint16_t next;               /* next decoded slot with the same lookup bucket (0: end), in slot order */
} tex_entry;

#define TEX_BUCKETS 2048         /* lookup buckets of the decoded textures: a power of two */

/* A pack of specialised shaders (src/tools/tev_spec.py): a 16-byte header, then entries sorted by
 * hash, each a 64-bit hash, the offset and size of its DKSH and `words` key words. */
typedef struct spec_cache_slot {
    uint64_t hash;
    int32_t entry;               /* index into a pack, with the pack (SPEC_*) in bit 30; -1 for a key no pack has */
    bool used;
} spec_cache_slot;

/* One pack file: the one built into the NRO (romfs) or the one on the SD card. */
typedef struct spec_pack {
    uint8_t *data;               /* the whole pack file */
    uint32_t n;
    uint64_t stamp;              /* of the shader sources its modules were compiled from (tev_spec.py Kind.abi) */
    DkShader *shader;            /* n, initialised on first use */
    uint8_t *ready;              /* 1 initialised, 2 unusable */
} spec_pack;

enum { SPEC_ROMFS, SPEC_SD, SPEC_PACKS };
#define SPEC_HEADER 24           /* magic, version, count, words, stamp */
#define SPEC_SD_DIR FZGX_SPEC_SD_DIR

typedef struct spec_set {
    const char *kind;            /* "tev" or "xf": the pack's name and the log lines' */
    uint32_t words;              /* key words per entry */
    spec_pack pack[SPEC_PACKS];
    uint32_t loaded, failed;
    spec_cache_slot *cache;
    unsigned logged;
    unsigned fallbacks;          /* states drawn with the all-divides variant of their key (tev) */
    fzgx_spec_keys new_keys;     /* the SD card's <kind>_keys_new.txt: the keys no pack has, each written once */
} spec_set;

/* GPU profile (debug option gpu_profile): a timestamp and the GPU's counts of fragment and vertex shader runs every few
 * draws, and what each group of draws did, so a least-squares fit over a perf window tells what the GPU time of a frame is
 * made of. */
#define EV_FRAMES 96   /* the frames the GPU error report remembers: about 1.6 s at 60 fps */
#define PROF_GROUPS 96
#define PROF_REGS 6 /* draws, 1000 vertex shader runs, 1M fragment shader runs, shader switches, texture-set changes, EFB copies */
#define PROF_STRIDE 48 /* a boundary between groups: three 16-byte reports (timestamp, fragment shader runs, vertex shader runs) */
typedef struct prof_group {
    uint32_t draws, vertices, shader_sw, tex_chg, efb;
} prof_group;

/* One frame in PROF_SAMPLE_EVERY is profiled draw by draw instead (PROF_DRAWS draws at most): a boundary after each draw, with the
 * GPU's clock, its fragment shader runs and its samples passed (the fragments that survived the depth test), and what each draw
 * was, so the log can say which shaders and states shade the most fragments. */
#define PROF_DRAWS 1536
#define PROF_SAMPLE_EVERY 300
#define PROF_SAMPLE_AT 150
typedef struct prof_draw {
    uint32_t tev;        /* hash of the state's TEV configuration words */
    uint32_t indices;
    uint8_t z_test, z_write, blend, cull;
    uint8_t src, dst, stages, ntex, uber;   /* blend factors; TEV stages and textures; the ubershader is bound */
} prof_draw;

typedef struct slot {
    DkCmdBuf cmd;
    DkFence fence;
    bool pending;
    bool timed;                  /* the submitted frame carries GPU timestamps (gpu_time) */
    uint32_t data_off;           /* this slot's staging ring in data_mem */
    uint32_t fr_off;             /* this slot's vertices and uniform blocks in fr_mem */
    unsigned frame_no;
    unsigned draws;              /* of that frame, for the slow-frame line */
    size_t vertices, copies;
    uint64_t record_ns;
    prof_group grp[PROF_GROUPS];
    prof_draw pdraw[PROF_DRAWS];
    unsigned npd;                /* draws of the submitted frame profiled one by one; its npd + 1 boundaries are at pd_off */
    unsigned ngrp;               /* groups of the submitted frame; its ngrp + 1 timestamps are in data_mem */
} slot;

/* One perf window: CPU times of the render thread and the GPU time of each frame (timestamps
 * written by the GPU at the start and the end of its command list). */
static float point_pixels(uint8_t sixths);

typedef struct perf_window {
    uint64_t start, last_present;
    unsigned frames, gpu_frames;
    uint64_t wait, wait_max, record, record_max, gpu, gpu_max, interval_max;
    /* where the render thread's recording time goes (summed over the window's frames) */
    uint64_t t_upload, t_upwait, t_flush, t_textures, t_loop, t_acquire, t_display, t_copies, t_submit;
    uint64_t t_shsel, t_thash;   /* inside the command loop: shader pair lookups; inside the textures: content hashing */
    uint64_t draws, vertices, copies, shader_binds;
    /* debug option state_stats: per state bound, which parts differ from the previous bound state. bit 0 raster (cull, depth, blend,
     * viewport, scissor), 1 vertex uniforms, 2 TEV uniforms, 3 texture handles; and the draws that need no new state */
    uint64_t st_binds, st_shader, st_hist[16], st_same_state_draws, st_same_state_contig, st_merge;
    /* texture lookups of the frames: calls, slots compared, contents hashed (and their bytes) */
    uint64_t tex_calls, tex_probes, tex_hashes, tex_hash_bytes;
    double pa[PROF_REGS][PROF_REGS], pb[PROF_REGS], psum, psq;   /* normal equations of the GPU profile */
    double pt[PROF_REGS];                                         /* summed regressors: for per-frame shares */
    unsigned pn;
} perf_window;

/* Periodic captures stop after this many images (about 170 KB each at 320x180). */
#define MAX_PERIODIC_CAPTURES 200

static struct {
    fzgx_dk_config cfg;
    Thread thread;
    bool running;
    DkDevice device;
    DkQueue queue;
    DkMemBlock image_mem, data_mem, code_mem, cmd_mem;
    DkMemBlock fr_mem;           /* per slot: the frame's vertices, then its uniform blocks; CPU-cached, flushed */
    bool prof;                   /* debug option gpu_profile: timestamps between groups of draws */
    bool stats;                  /* debug option state_stats: counts of the state changes between draws */
    uint32_t prof_off;           /* the groups' timestamps in data_mem */
    uint32_t pd_off;             /* the draw-by-draw boundaries of each slot */
    bool fr_cached;              /* fr_mem is CPU-cached (default); the debug option frame_uncached makes it uncached */
    unsigned last_frame, last_draws; /* the last frame submitted, for a GPU error report */
    /* What each of the last EV_FRAMES frames submitted did, for a GPU error report (the fault comes from one of them, the abort
     * some frames later). All fields are 32-bit so that two records compare with memcmp. */
    struct frame_sig {
        unsigned draws, copies, shaders, tex_new, tex_reuse, pool_kb, ncopy, copy_kb;   /* ncopy, copy_kb: the EFB copy images and their pool, after the frame */
        unsigned desc_written, desc_same;   /* descriptors (an image and a sampler) written, and rewrites skipped because the bytes were already there */
        unsigned nre;            /* textures rewritten in place this frame, of which the first two follow */
        struct { unsigned id, w, h; } re[2];
        unsigned ncp;            /* EFB copies this frame (not the display copy), of which the first three follow */
        struct { unsigned dest, w, h, flags; } cp[3];   /* flags: 1 clears the EFB afterwards, bits 4-7 the pixel format (3: depth) */
    } cur;
    struct frame_events {
        unsigned frame, ms;
        struct frame_sig sig;
    } ev[EV_FRAMES];
    unsigned ev_count;           /* frames recorded so far */
    DkImage screen[SCREEN_IMAGES], efb, depth;
    DkSwapchain swapchain;
    DkShader vsh, fsh, zfsh, copy_vsh, copy_fsh, dbg_vsh, dbg_vsh2, dbg_fsh, dbg_ubo_fsh, dbg_tex_fsh;   /* dbg_vsh2: a second copy of dbg_vsh, for the cost experiment */
    volatile unsigned debug;     /* FZGX_DK_DEBUG_* */
    volatile int wide;
    int scale;                   /* EFB_SCALE */
    slot slots[SLOTS];
    uint32_t desc_off, readback_off, ts_off, tex_pool_off, tex_pool_used, copy_pool_off, copy_pool_used;
    unsigned ncopy;              /* copies at COPY_BASE .. COPY_BASE + ncopy - 1 */
    fzgx_copy_key copy_key[DEPTH_DESC - COPY_BASE]; /* what identifies each copy image, in the same order (fzgx_copy_pick) */
    unsigned tex_resets, copy_resets;
    unsigned cur_frame;          /* frame being recorded */
    int reuse_barrier;           /* this frame already waits before overwriting a texture */
    perf_window perf;
    unsigned slow_frames;
    unsigned light_frames;
    double draw_avg;             /* running average of the draws of a presented frame */
    spec_set tev_spec, xf_spec;
    uint32_t code_off;
    uint32_t vtx_used, ubo_used, stage_used;
    DkImage tex_img[MAX_TEX];
    tex_entry tex[MAX_TEX];
    uint16_t tex_bucket[TEX_BUCKETS]; /* first decoded slot of each lookup bucket (0: none) */
    unsigned ntex;
    int no_native, no_mips;      /* debug options no_native_tex, no_mips */
    uint8_t *src_snap;           /* the texture source being decoded, copied while it is mapped (texture_handle) */
    size_t src_snap_cap;
    uint8_t *tex_scratch;        /* the levels of the texture being decoded, in upload layout (render thread only) */
    size_t tex_scratch_cap;
    unsigned tex_kind[4];        /* textures uploaded as each FZGX_NT_* since start */
    unsigned tex_logged;         /* uploads logged so far (the first few) */
    unsigned tex_mipped, tex_bc1_kept; /* textures uploaded with more than one level; CMPR kept RGBA8 for a transparent entry */
    uint32_t tex_epoch;          /* bumped by a frame that invalidated the texture cache */
    char capture_path[256];
    char capture_dir[200];       /* periodic captures (fzgx_dk_capture_every), 0 when off */
    volatile unsigned capture_every;
    volatile int capture_ab;     /* each periodic capture also drawn with the ubershader first; 2: both
                                  * passes with the ubershader (the method's own differences) */
    bool force_uber;             /* this pass draws every state with the ubershader */
    bool uber_only;              /* debug option uber_only: every pass does */
    bool desc_rewrite;           /* debug option desc_rewrite: a descriptor is written again even when identical */
    bool desc_inplace;           /* debug option desc_inplace: the initialisers write straight into the set (the code before the skip) */
    bool ab_first;               /* this pass is the first of an A/B capture (frame_N_uber.ppm) */
    volatile int cull_override;            /* fzgx_dk_cull_override */
    volatile unsigned scissor_div;         /* fzgx_dk_scissor_experiment: 0 off */
    volatile int scissor_on;               /* the current perf window draws only 1/scissor_div of the width */
    volatile int ab_mode;                  /* fzgx_dk_ab_experiment: 0 off, 1 blending off, 2 depth writes off, 3 colour writes off */
    volatile int ab_on;                    /* the current perf window runs with that part of the raster state removed */
    volatile bool cost_exp;                /* fzgx_dk_cost_experiment */
    volatile unsigned cost_phase;          /* the current perf window: 0 as drawn, 1 one triangle a draw, 2 constant fragment shader, 3 one triangle a draw and one fixed shader pair, 4 one triangle a draw and two tiny shaders swapped whenever the game's pair changes */
    volatile int filter_on, filter_only;   /* fzgx_dk_draw_filter */
    volatile unsigned long long filter_hash;
    volatile unsigned trace_frame; /* fzgx_dk_trace_frames: first frame whose commands are all logged, 0 off */
    volatile unsigned trace_count; /* how many frames, trace_step apart */
    volatile unsigned trace_step;
    unsigned fps_value, fps_n;     /* the displayed rate, and the frames presented since fps_t0 */
    uint64_t fps_t0;
    unsigned captures;
    volatile unsigned frames;
    unsigned logged_debug;
    uint32_t logged_copy_controls[8];
    unsigned nlogged_copy_controls;
} g;

static void logf_(const char *fmt, ...)
{
    if (!g.cfg.log) return;
    char buf[384];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    g.cfg.log("%s", buf);
}

static uint32_t align_up(uint32_t v, uint32_t a) { return (v + a - 1) & ~(a - 1); }

/* The release deko3d says nothing about a GPU fault but its abort, some frames after it: the events of the last EV_FRAMES frames
 * say what the screen was doing. Consecutive frames that did the same are one line. */
static void log_frame_events(void)
{
    const unsigned n = g.ev_count < EV_FRAMES ? g.ev_count : EV_FRAMES;
    const unsigned now = (unsigned)(armTicksToNs(armGetSystemTick()) / 1000000u);
    for (unsigned i = 0; i < n;) {
        const struct frame_events *a = &g.ev[(g.ev_count - n + i) % EV_FRAMES];
        unsigned k = i + 1;
        while (k < n && !memcmp(&g.ev[(g.ev_count - n + k) % EV_FRAMES].sig, &a->sig, sizeof a->sig)) k++;
        const struct frame_events *z = &g.ev[(g.ev_count - n + k - 1) % EV_FRAMES];
        const struct frame_sig *s = &a->sig;
        char line[360];
        int w = snprintf(line, sizeof line,
                         "gx_dk: frames %u to %u (%d to %d ms before the report): %u draws, %u shader modules loaded, %u textures new and %u rewritten, "
                         "pool %u KB, %u EFB copy images in %u KB, %u EFB copies, %u descriptors written and %u identical rewrites skipped",
                         a->frame, z->frame, (int)(now - a->ms), (int)(now - z->ms), s->draws, s->shaders, s->tex_new, s->nre, s->pool_kb,
                         s->ncopy, s->copy_kb, s->ncp, s->desc_written, s->desc_same);
        for (unsigned r = 0; r < s->nre && r < 2 && w > 0 && (size_t)w < sizeof line; r++)
            w += snprintf(line + w, sizeof line - (size_t)w, "; rewrote %u (%ux%u)", s->re[r].id, s->re[r].w, s->re[r].h);
        for (unsigned c = 0; c < s->ncp && c < 3 && w > 0 && (size_t)w < sizeof line; c++)
            w += snprintf(line + w, sizeof line - (size_t)w, "; copy to 0x%x %ux%u flags 0x%x", s->cp[c].dest, s->cp[c].w, s->cp[c].h,
                          s->cp[c].flags);
        logf_("%s", line);
        i = k;
    }
}

/* A wait for a slot's frame at or above this is logged: it holds the decoder, and the game's one second for the GP runs meanwhile. */
#define SLOT_WAIT_LOG_NS 300000000ull

static void wait_slot(slot *s)
{
    if (!s->pending) return;
    uint64_t t_wait = armGetSystemTick();
    for (int step = 0; step < FENCE_STEPS; step++) {
        if (dkFenceWait(&s->fence, FENCE_STEP_NS) == DkResult_Success) {
            s->pending = false;
            uint64_t waited_ns = armTicksToNs(armGetSystemTick() - t_wait);
            if (waited_ns >= SLOT_WAIT_LOG_NS)
                logf_("gx_dk: waited %.0f ms for the GPU to finish frame %u before reusing its slot", (double)waited_ns / 1e6, s->frame_no);
            return;
        }
        logf_("gx_dk: fence wait step %d", step + 1);
        if (dkQueueIsInErrorState(g.queue)) {
            logf_("gx_dk: GPU queue in error state");
            break;
        }
    }
    s->pending = false;
}

/* --- timing --- */

static double ms(uint64_t ns) { return (double)ns / 1e6; }

static uint64_t ns_since(uint64_t ticks) { return armTicksToNs(armGetSystemTick() - ticks); }

/* GPU time of the frame the slot last carried, from the two timestamps its command list wrote,
 * or UINT64_MAX. The timer counts at 614.4 MHz (ns = ticks * 625 / 384, Ryujinx's model of it;
 * a GPU time above the frame interval on the console would mean the rate is wrong). */
static uint64_t gpu_time(slot *s)
{
    if (!s->timed || s->pending) return UINT64_MAX;
    s->timed = false;
    const uint64_t *r = (const uint64_t *)((const uint8_t *)dkMemBlockGetCpuAddr(g.data_mem) + g.ts_off +
                                           (size_t)(s - g.slots) * 32);
    if (r[3] < r[1]) return UINT64_MAX;
    return (r[3] - r[1]) * 625 / 384;
}

/* A boundary between groups of draws: the GPU's clock, and how many fragment and vertex shader runs it has counted so far
 * (cumulative 32-bit counters: a group's runs are the difference of its two boundaries). */
static void prof_mark(DkCmdBuf cmd, DkGpuAddr addr)
{
    dkCmdBufReportCounter(cmd, DkCounter_Timestamp, addr);
    dkCmdBufReportCounter(cmd, DkCounter_FragmentShaderInvocations, addr + 16);
    dkCmdBufReportCounter(cmd, DkCounter_VertexShaderInvocations, addr + 32);
}

/* A boundary of the draw-by-draw profile: the GPU's clock, fragment shader runs and samples passed. */
static void prof_mark_draw(DkCmdBuf cmd, DkGpuAddr addr)
{
    dkCmdBufReportCounter(cmd, DkCounter_Timestamp, addr);
    dkCmdBufReportCounter(cmd, DkCounter_FragmentShaderInvocations, addr + 16);
    dkCmdBufReportCounter(cmd, DkCounter_SamplesPassed, addr + 32);
}

typedef struct prof_agg {
    uint32_t tev;
    uint8_t z_test, z_write, blend, cull, src, dst, stages, ntex, uber;
    uint32_t draws;
    uint64_t indices, frag, pass;
    double us;
} prof_agg;

static int prof_agg_key_cmp(const void *a, const void *b)
{
    const prof_agg *x = a, *y = b;
    if (x->tev != y->tev) return x->tev < y->tev ? -1 : 1;
    uint32_t kx = x->z_test | x->z_write << 1 | x->blend << 2 | x->cull << 3, ky = y->z_test | y->z_write << 1 | y->blend << 2 | y->cull << 3;
    return kx < ky ? -1 : kx > ky;
}

static int prof_agg_frag_cmp(const void *a, const void *b)
{
    const prof_agg *x = a, *y = b;
    return x->frag < y->frag ? 1 : x->frag > y->frag ? -1 : 0;
}

/* Logs what the draw-by-draw frame shaded: totals by state, then the TEV configurations with the most fragments. */
static void prof_draws_report(slot *s)
{
    if (!s->npd) return;
    const uint64_t *r = (const uint64_t *)((const uint8_t *)dkMemBlockGetCpuAddr(g.data_mem) + g.pd_off +
                                           (size_t)(s - g.slots) * (PROF_DRAWS + 1) * PROF_STRIDE);
    const unsigned w = PROF_STRIDE / 8;
    static prof_agg all[PROF_DRAWS];
    unsigned n = 0;
    uint64_t frag_total = 0, pass_total = 0, zoff = 0, blend = 0, nowrite = 0;
    double us_total = 0;
    for (unsigned i = 0; i < s->npd; i++) {
        uint64_t t0 = r[w * i + 1], t1 = r[w * (i + 1) + 1];
        uint32_t frag = (uint32_t)r[w * (i + 1) + 2] - (uint32_t)r[w * i + 2];
        uint32_t pass = (uint32_t)r[w * (i + 1) + 4] - (uint32_t)r[w * i + 4];
        double us = t1 >= t0 ? (double)((t1 - t0) * 625 / 384) / 1000.0 : 0.0;
        const prof_draw *d = &s->pdraw[i];
        all[n] = (prof_agg){d->tev, d->z_test, d->z_write, d->blend, d->cull, d->src, d->dst, d->stages, d->ntex, d->uber, 1, d->indices, frag, pass, us};
        n++;
        frag_total += frag;
        pass_total += pass;
        us_total += us;
        if (!d->z_test) zoff += frag;
        if (d->blend) blend += frag;
        if (!d->z_write) nowrite += frag;
    }
    logf_("gx_dk: draw profile frame %u: %u draws, %.2f M fragments shaded, %.2f M passed the depth test, %.1f ms summed; "
          "fragments with the depth test off %.2f M, with blending %.2f M, without depth write %.2f M",
          s->frame_no, n, frag_total / 1e6, pass_total / 1e6, us_total / 1000.0, zoff / 1e6, blend / 1e6, nowrite / 1e6);
    qsort(all, n, sizeof all[0], prof_agg_key_cmp);
    unsigned m = 0;
    for (unsigned i = 0; i < n; i++) {
        if (m && !prof_agg_key_cmp(&all[m - 1], &all[i])) {
            all[m - 1].draws++;
            all[m - 1].indices += all[i].indices;
            all[m - 1].frag += all[i].frag;
            all[m - 1].pass += all[i].pass;
            all[m - 1].us += all[i].us;
        } else {
            all[m++] = all[i];
        }
    }
    qsort(all, m, sizeof all[0], prof_agg_frag_cmp);
    for (unsigned i = 0; i < m && i < 12; i++) {
        const prof_agg *a = &all[i];
        logf_("gx_dk: draw profile frame %u: #%u tev %08x (%u stages, %u textures%s) z%u/%u blend %u (%u>%u) cull %u: %u draws, %llu indices, "
              "%.0f k fragments (%.0f k passed), %.0f us = %.1f ns each",
              s->frame_no, i + 1, a->tev, a->stages, a->ntex, a->uber ? ", UBERSHADER" : "", a->z_test, a->z_write, a->blend, a->src, a->dst,
              a->cull, a->draws, (unsigned long long)a->indices, a->frag / 1e3, a->pass / 1e3, a->us, a->frag ? a->us * 1e3 / a->frag : 0.0);
    }
    s->npd = 0;
}

/* Adds the groups of the slot's last frame to the window's normal equations. */
static void prof_harvest(slot *s)
{
    if (!g.prof) return;
    prof_draws_report(s);
    if (!s->ngrp) return;
    const uint64_t *r = (const uint64_t *)((const uint8_t *)dkMemBlockGetCpuAddr(g.data_mem) + g.prof_off +
                                           (size_t)(s - g.slots) * (PROF_GROUPS + 1) * PROF_STRIDE);
    perf_window *p = &g.perf;
    for (unsigned i = 0; i < s->ngrp; i++) {
        const unsigned w = PROF_STRIDE / 8;   /* 64-bit words a boundary takes: timestamp at +1, then the two 32-bit counters */
        uint64_t t0 = r[w * i + 1], t1 = r[w * (i + 1) + 1];
        if (t1 < t0) continue;
        double dt = (double)((t1 - t0) * 625 / 384) / 1000.0; /* us */
        const prof_group *q = &s->grp[i];
        uint32_t frag = (uint32_t)r[w * (i + 1) + 2] - (uint32_t)r[w * i + 2];
        uint32_t vtx = (uint32_t)r[w * (i + 1) + 4] - (uint32_t)r[w * i + 4];
        double x[PROF_REGS] = {q->draws, vtx / 1000.0, frag / 1e6, q->shader_sw, q->tex_chg, q->efb};
        for (int a = 0; a < PROF_REGS; a++) {
            for (int b = 0; b < PROF_REGS; b++) p->pa[a][b] += x[a] * x[b];
            p->pb[a] += x[a] * dt;
            p->pt[a] += x[a];
        }
        p->psum += dt;
        p->psq += dt * dt;
        p->pn++;
    }
    s->ngrp = 0;
}

/* Solves the window's least squares (columns that never varied are left out) and logs what the GPU time
 * of a frame is made of. */
static void prof_report(unsigned frames)
{
    perf_window *p = &g.perf;
    if (!g.prof || p->pn < 8 || !frames) return;
    static const char *const name[PROF_REGS] = {"draws", "1000 vertex shader runs", "1M fragment shader runs",
                                                "shader switches", "texture-set changes", "EFB copies"};
    int idx[PROF_REGS], n = 0;
    for (int a = 0; a < PROF_REGS; a++)
        if (p->pa[a][a] > 0) idx[n++] = a;
    double m[PROF_REGS][PROF_REGS + 1];
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) m[i][j] = p->pa[idx[i]][idx[j]];
        m[i][i] *= 1.0 + 1e-9;
        m[i][n] = p->pb[idx[i]];
    }
    for (int c = 0; c < n; c++) {
        int piv = c;
        for (int r = c + 1; r < n; r++)
            if (m[r][c] * m[r][c] > m[piv][c] * m[piv][c]) piv = r;
        if (m[piv][c] * m[piv][c] < 1e-18) return;
        for (int j = 0; j <= n; j++) {
            double t = m[c][j];
            m[c][j] = m[piv][j];
            m[piv][j] = t;
        }
        for (int r = 0; r < n; r++) {
            if (r == c) continue;
            double f = m[r][c] / m[c][c];
            for (int j = c; j <= n; j++) m[r][j] -= f * m[c][j];
        }
    }
    char line[800];
    int len = snprintf(line, sizeof line, "gx_dk: GPU profile (%u groups, %u frames, %.1f ms of GPU a frame in groups):", p->pn,
                       frames, p->psum / frames / 1000.0);
    double coef[PROF_REGS] = {0};
    for (int i = 0; i < n; i++) coef[idx[i]] = m[i][n] / m[i][i];
    for (int a = 0; a < PROF_REGS && len < (int)sizeof line; a++) {
        if (p->pa[a][a] <= 0) continue;
        double per_frame = p->pt[a] / frames;
        len += snprintf(line + len, sizeof line - (size_t)len, " %s %.2f us x %.1f = %.1f ms;", name[a], coef[a], per_frame,
                        coef[a] * per_frame / 1000.0);
    }
    double ss_res = p->psq, mean = p->psum / p->pn;
    for (int a = 0; a < PROF_REGS; a++) {
        ss_res -= 2 * coef[a] * p->pb[a];
        for (int b = 0; b < PROF_REGS; b++) ss_res += coef[a] * coef[b] * p->pa[a][b];
    }
    double ss_tot = p->psq - p->pn * mean * mean;
    snprintf(line + len, sizeof line - (size_t)len, " R2 %.2f", ss_tot > 0 ? 1.0 - ss_res / ss_tot : 0.0);
    logf_("%s", line);
}

static void perf_gpu(slot *s)
{
    uint64_t gpu = gpu_time(s);
    if (gpu == UINT64_MAX) return;
    prof_harvest(s);
    perf_window *p = &g.perf;
    p->gpu += gpu;
    if (gpu > p->gpu_max) p->gpu_max = gpu;
    p->gpu_frames++;
    if (gpu < SLOW_FRAME_NS && s->record_ns < SLOW_FRAME_NS) return;
    if (g.slow_frames++ >= SLOW_FRAME_LINES && g.slow_frames % 50) return;
    logf_("gx_dk: slow frame %u: GPU %.1f ms, recording %.1f ms, %u draws, %zu vertices, %zu copies (slow frame %u)",
          s->frame_no, ms(gpu), ms(s->record_ns), s->draws, s->vertices, s->copies, g.slow_frames);
}

/* t0: the render thread took the frame; wait_ns: spent waiting for its slot's previous frame. */
static void perf_frame(uint64_t t0, uint64_t wait_ns, const slot *s)
{
    perf_window *p = &g.perf;
    if (!p->start) p->start = t0;
    uint64_t interval = 0;
    if (p->last_present) {
        interval = armTicksToNs(t0 - p->last_present);
        if (interval > p->interval_max) p->interval_max = interval;
    }
    p->last_present = t0;
    p->frames++;
    p->wait += wait_ns;
    if (wait_ns > p->wait_max) p->wait_max = wait_ns;
    p->record += s->record_ns;
    if (s->record_ns > p->record_max) p->record_max = s->record_ns;
    p->draws += s->draws;
    p->vertices += s->vertices;
    p->copies += s->copies;
    /* A presented frame that holds a fraction of the usual draws is a candidate for the black frames seen in a race. */
    if (g.draw_avg > 100.0 && s->draws * 4.0 < g.draw_avg && (g.light_frames++ < LIGHT_FRAME_LINES || g.light_frames % 20 == 0))
        logf_("gx_dk: light frame %u: %u draws against an average of %.0f, %zu vertices, %zu copies, %.1f ms after the previous image (light frame %u)",
              s->frame_no, s->draws, g.draw_avg, s->vertices, s->copies, ms(interval), g.light_frames);
    g.draw_avg += ((double)s->draws - g.draw_avg) / 32.0;
    uint64_t span = armTicksToNs(armGetSystemTick() - p->start);
    if (span < PERF_PERIOD_NS) return;
    unsigned n = p->frames;
    char mark[200] = "";
    if (g.scissor_div > 1)
        snprintf(mark, sizeof mark, g.scissor_on ? " [scissor: 1/%u of the width]" : " [scissor: off]", g.scissor_div);
    if (g.ab_mode) {
        static const char *const what[4] = {"", "blending", "depth writes", "colour writes"};
        snprintf(mark + strlen(mark), sizeof mark - strlen(mark), " [%s %s]", what[g.ab_mode & 3], g.ab_on ? "off" : "as the game set it");
    }
    if (g.cost_exp) {
        static const char *const kind[5] = {"as drawn", "one triangle a draw", "constant fragment shader", "one triangle and one shader pair",
                                            "one triangle and two tiny shaders"};
        snprintf(mark + strlen(mark), sizeof mark - strlen(mark), " [cost: %s, %llu shader binds a frame]", kind[g.cost_phase % 5],
                 (unsigned long long)(p->shader_binds / n));
    }
    logf_("gx_dk: perf: %u frames in %.2f s (%.1f fps), slot wait %.1f/%.1f ms, recording %.1f/%.1f ms, "
          "GPU %.1f/%.1f ms over %u, worst interval %.1f ms; per frame %llu draws, %llu vertices, %llu copies "
          "(avg/max)%s",
          n, (double)span / 1e9, n * 1e9 / (double)span, ms(p->wait / n), ms(p->wait_max), ms(p->record / n),
          ms(p->record_max), p->gpu_frames ? ms(p->gpu / p->gpu_frames) : 0.0, ms(p->gpu_max), p->gpu_frames,
          ms(p->interval_max), (unsigned long long)(p->draws / n), (unsigned long long)(p->vertices / n),
          (unsigned long long)(p->copies / n), mark);
    logf_("gx_dk: render thread per frame: upload %.1f ms (+ %.1f waiting for the copy thread) + cache flush %.1f, textures %.1f (of which hashing %.1f), "
          "command loop %.1f (of which shader lookups %.1f, swapchain acquire %.1f, display copy %.1f, EFB copies %.1f), submit+present+flush %.1f",
          ms(p->t_upload / n), ms(p->t_upwait / n), ms(p->t_flush / n), ms(p->t_textures / n), ms(p->t_thash / n), ms(p->t_loop / n), ms(p->t_shsel / n),
          ms(p->t_acquire / n), ms(p->t_display / n), ms(p->t_copies / n), ms(p->t_submit / n));
    if (g.stats) {
        static const char *const part[4] = {"raster", "xf", "tev", "tex"};
        char hist[400] = "";
        size_t o = 0;
        for (unsigned m = 0; m < 16; m++) {
            if (!p->st_hist[m] || p->st_hist[m] / n < 5) continue;   /* 5 or more a frame */
            char what[40] = "";
            for (unsigned b = 0; b < 4; b++)
                if (m >> b & 1) snprintf(what + strlen(what), sizeof what - strlen(what), "%s%s", what[0] ? "+" : "", part[b]);
            o += (size_t)snprintf(hist + o, sizeof hist - o, "%s%s %llu", o ? ", " : "", m ? what : "nothing",
                                  (unsigned long long)(p->st_hist[m] / n));
            if (o >= sizeof hist) break;
        }
        logf_("gx_dk: state changes per frame: %llu state binds, %llu of them with another shader pair; differing parts: %s; "
              "%llu draws kept the bound state, %llu of them continuing the previous index range; %llu binds that changed nothing "
              "and continue the previous range (could be one draw)",
              (unsigned long long)(p->st_binds / n), (unsigned long long)(p->st_shader / n), hist,
              (unsigned long long)(p->st_same_state_draws / n), (unsigned long long)(p->st_same_state_contig / n),
              (unsigned long long)(p->st_merge / n));
    }
    logf_("gx_dk: texture lookups per frame: %llu calls, %llu slots compared, %llu contents hashed (%llu KB)",
          (unsigned long long)(p->tex_calls / n), (unsigned long long)(p->tex_probes / n),
          (unsigned long long)(p->tex_hashes / n), (unsigned long long)(p->tex_hash_bytes / n >> 10));
    prof_report(p->gpu_frames);
    uint64_t last = p->last_present;
    if (g.scissor_div > 1) g.scissor_on = !g.scissor_on;
    if (g.ab_mode) g.ab_on = !g.ab_on;
    if (g.cost_exp) g.cost_phase = (g.cost_phase + 1) % 5;
    memset(p, 0, sizeof *p);
    p->start = armGetSystemTick();
    p->last_present = last;
}

void fzgx_dk_mem_stats(fzgx_dk_mem *m)
{
    memset(m, 0, sizeof *m);
    m->tex_pool_used = g.tex_pool_used;
    m->tex_pool_size = TEX_POOL_SIZE;
    m->copy_pool_used = g.copy_pool_used;
    m->copy_pool_size = COPY_POOL_SIZE;
    m->textures = g.ntex > 1 ? g.ntex - 1 : 0;
    m->copies = g.ncopy;
    m->tex_resets = g.tex_resets;
    memcpy(m->tex_kind, g.tex_kind, sizeof m->tex_kind);
    m->tex_mipped = g.tex_mipped;
    m->tex_bc1_kept = g.tex_bc1_kept;
    m->copy_resets = g.copy_resets;
    DkMemBlock blocks[4] = { g.image_mem, g.data_mem, g.code_mem, g.cmd_mem };
    uint64_t *bytes[4] = { &m->image_bytes, &m->data_bytes, &m->code_bytes, &m->cmd_bytes };
    for (int i = 0; i < 4; i++)
        if (blocks[i]) {
            m->blocks++;
            *bytes[i] = dkMemBlockGetSize(blocks[i]);
        }
    if (g.fr_mem) {
        m->blocks++;
        m->data_bytes += dkMemBlockGetSize(g.fr_mem);
    }
}

/* --- set-up --- */

static void image_layout(DkImageLayout *l, uint32_t w, uint32_t h, DkImageFormat fmt, uint32_t flags)
{
    DkImageLayoutMaker m;
    dkImageLayoutMakerDefaults(&m, g.device);
    m.flags = flags;
    m.format = fmt;
    m.dimensions[0] = w;
    m.dimensions[1] = h;
    dkImageLayoutInitialize(l, &m);
}

static uint32_t layout_bytes(const DkImageLayout *l)
{
    return (uint32_t)align_up((uint32_t)dkImageLayoutGetSize(l), dkImageLayoutGetAlignment(l));
}

static DkImageFormat tex_format(unsigned kind)
{
    switch (kind) {
    case FZGX_NT_BC1: return DkImageFormat_RGBA_BC1;
    case FZGX_NT_R8: return DkImageFormat_R8_Unorm;
    case FZGX_NT_RG8: return DkImageFormat_RG8_Unorm;
    default: return DkImageFormat_RGBA8_Unorm;
    }
}

/* Layout of a decoded texture of `levels` mip levels. A chain gets the smallest block height level 0 fits in
 * (rows of 8 per GOB): deko3d's own pick is larger, its level offsets then shrink the block for level 0 while a copy
 * into level 0 keeps it, level 0 spills into level 1 and small mips show half an image (switch-homebrew rules). */
static void tex_layout(DkImageLayout *l, uint32_t w, uint32_t h, unsigned kind, unsigned levels)
{
    DkImageLayoutMaker m;
    dkImageLayoutMakerDefaults(&m, g.device);
    m.format = tex_format(kind);
    m.dimensions[0] = w;
    m.dimensions[1] = h;
    m.mipLevels = levels;
    if (levels > 1) {
        uint32_t rows = kind == FZGX_NT_BC1 ? (h + 3) / 4 : h;
        unsigned gobs_log2 = 0;
        while (gobs_log2 < 5 && (8u << gobs_log2) < rows) gobs_log2++;
        m.flags = DkImageFlags_CustomTileSize;
        m.tileSize = (DkTileSize)gobs_log2;
    }
    dkImageLayoutInitialize(l, &m);
}

/* Copies a DKSH module's code into code_mem at *code_off and initialises the shader from its
 * control section. */
static int init_shader(DkShader *sh, const uint8_t *data, size_t size, uint32_t *code_off, const char *name)
{
    uint32_t hdr[6];
    if (size < sizeof hdr) {
        logf_("gx_dk: %s is not a usable DKSH", name);
        return -1;
    }
    memcpy(hdr, data, sizeof hdr);
    uint32_t control_sz = hdr[2], code_sz = hdr[3];
    if (hdr[0] != 0x48534B44u || (size_t)control_sz + code_sz > size ||
        (size_t)*code_off + code_sz + DK_SHADER_CODE_UNUSABLE_SIZE > dkMemBlockGetSize(g.code_mem)) {
        logf_("gx_dk: %s is not a usable DKSH", name);
        return -1;
    }
    memcpy((uint8_t *)dkMemBlockGetCpuAddr(g.code_mem) + *code_off, data + control_sz, code_sz);
    DkShaderMaker m;
    dkShaderMakerDefaults(&m, g.code_mem, *code_off);
    m.control = data;
    dkShaderInitialize(sh, &m);
    *code_off = align_up(*code_off + code_sz, DK_SHADER_CODE_ALIGNMENT);
    return 0;
}

static int load_shader(DkShader *sh, const char *path, uint32_t *code_off)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        logf_("gx_dk: cannot open %s", path);
        return -1;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *data = malloc((size_t)size);
    if (!data || fread(data, 1, (size_t)size, f) != (size_t)size) {
        fclose(f);
        free(data);
        logf_("gx_dk: cannot read %s", path);
        return -1;
    }
    fclose(f);
    int rc = init_shader(sh, data, (size_t)size, code_off, path);
    free(data);
    return rc;
}

static const uint8_t *spec_entry_at(const spec_set *p, const spec_pack *k, uint32_t i)
{
    return k->data + SPEC_HEADER + (size_t)i * (16 + 4u * p->words);
}

static uint64_t spec_hash_at(const spec_set *p, const spec_pack *k, uint32_t i)
{
    uint64_t h;
    memcpy(&h, spec_entry_at(p, k, i), sizeof h);
    return h;
}

/* Reads one pack file into k and returns the code memory its modules need. A missing or damaged file leaves k empty. */
static uint32_t load_one_pack(spec_set *p, spec_pack *k, const char *path, bool optional)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        if (!optional) logf_("gx_dk: no specialised %s shaders (%s missing)", p->kind, path);
        return 0;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *data = size >= SPEC_HEADER ? malloc((size_t)size) : NULL;
    if (!data || fread(data, 1, (size_t)size, f) != (size_t)size) {
        fclose(f);
        free(data);
        logf_("gx_dk: cannot read %s", path);
        return 0;
    }
    fclose(f);
    uint32_t hdr[4];
    memcpy(hdr, data, sizeof hdr);
    k->data = data;
    uint64_t stride = 16 + 4ull * p->words, code = 0;
    bool ok = hdr[0] == 0x53545A46u && hdr[1] == 3 && hdr[3] == p->words && SPEC_HEADER + (uint64_t)hdr[2] * stride <= (uint64_t)size;
    for (uint32_t i = 0; ok && i < hdr[2]; i++) {
        uint32_t loc[2], mod[4];
        memcpy(loc, spec_entry_at(p, k, i) + 8, sizeof loc);
        ok = (uint64_t)loc[0] + loc[1] <= (uint64_t)size && loc[1] >= sizeof mod &&
             (i == 0 || spec_hash_at(p, k, i - 1) < spec_hash_at(p, k, i));
        if (!ok) break;
        memcpy(mod, data + loc[0], sizeof mod);
        ok = mod[0] == 0x48534B44u;
        code += align_up(mod[3], DK_SHADER_CODE_ALIGNMENT);
    }
    if (ok && code <= (256u << 20)) {
        k->shader = calloc(hdr[2] ? hdr[2] : 1, sizeof *k->shader);
        k->ready = calloc(hdr[2] ? hdr[2] : 1, 1);
        if (k->shader && k->ready) {
            k->n = hdr[2];
            memcpy(&k->stamp, data + 16, sizeof k->stamp);
            return (uint32_t)code;
        }
        logf_("gx_dk: no memory for %u specialised %s shaders", hdr[2], p->kind);
    } else {
        logf_("gx_dk: %s is damaged, not used", path);
    }
    free(k->shader);
    free(k->ready);
    free(k->data);
    memset(k, 0, sizeof *k);
    return 0;
}

static void drop_pack(spec_pack *k)
{
    free(k->data);
    free(k->shader);
    free(k->ready);
    memset(k, 0, sizeof *k);
}

/* Reads romfs:/shaders/<kind>_spec.pack, then the pack of the same name on the SD card (used only when it was compiled from
 * the same shader sources as the one in romfs), and returns the code memory their modules need; a missing or damaged pack
 * leaves none (with no pack that kind draws with its ubershader). A cache is set up either way, so unknown keys are logged. */
static uint32_t load_spec_pack(spec_set *p, const char *kind, uint32_t words)
{
    memset(p, 0, sizeof *p);
    p->kind = kind;
    p->words = words;
    p->cache = calloc(SPEC_CACHE, sizeof *p->cache);
    if (!p->cache) logf_("gx_dk: no memory for the %s key cache: no specialisation, no key logging", kind);
    char path[96];
    snprintf(path, sizeof path, "romfs:/shaders/%s_spec.pack", kind);
    uint32_t code = load_one_pack(p, &p->pack[SPEC_ROMFS], path, false);
    if (p->pack[SPEC_ROMFS].data)
        logf_("gx_dk: %u specialised %s shaders, %u KB of code", p->pack[SPEC_ROMFS].n, kind, (unsigned)(code >> 10));
    snprintf(path, sizeof path, SPEC_SD_DIR "/%s_spec.pack", kind);
    uint32_t sd_code = load_one_pack(p, &p->pack[SPEC_SD], path, true);
    spec_pack *sd = &p->pack[SPEC_SD];
    if (sd->data && (!p->pack[SPEC_ROMFS].data || sd->stamp != p->pack[SPEC_ROMFS].stamp)) {
        logf_("gx_dk: %s was built for other shader sources (stamp %016llx, this build %016llx), not used", path,
              (unsigned long long)sd->stamp, (unsigned long long)p->pack[SPEC_ROMFS].stamp);
        drop_pack(sd);
        sd_code = 0;
    } else if (sd->data) {
        logf_("gx_dk: %u more specialised %s shaders from %s, %u KB of code", sd->n, kind, path, (unsigned)(sd_code >> 10));
    }
    snprintf(path, sizeof path, SPEC_SD_DIR "/%s_keys_new.txt", kind);
    fzgx_spec_keys_open(&p->new_keys, path, words);
    return code + sd_code;
}

static void free_spec_pack(spec_set *p)
{
    uint32_t n = p->pack[SPEC_ROMFS].n + p->pack[SPEC_SD].n;
    if (n) logf_("gx_dk: %u of %u specialised %s shaders used, %u unusable; %u unknown keys logged, %u states drawn with the "
                 "all-divides variant", p->loaded, n, p->kind, p->failed, p->logged, p->fallbacks);
    else if (p->logged) logf_("gx_dk: %u unknown %s keys logged", p->logged, p->kind);
    if (p->new_keys.appended) logf_("gx_dk: %u new %s keys appended to %s (%u there in all)", p->new_keys.appended, p->kind,
                                    p->new_keys.path, p->new_keys.n);
    if (p->new_keys.dropped) logf_("gx_dk: %u new %s keys not written (more than %u waiting at once)", p->new_keys.dropped, p->kind,
                                   (unsigned)FZGX_SPEC_KEYS_QUEUE);
    for (int k = 0; k < SPEC_PACKS; k++) drop_pack(&p->pack[k]);
    free(p->cache);
    fzgx_spec_keys_close(&p->new_keys);
    memset(p, 0, sizeof *p);
}

/* What a key no pack has costs outside the draw loop: its line in the SD card's keys file (an open, a write and a close)
 * and its log lines, of up to 24 words each. */
static void write_new_key(spec_set *p, uint64_t h, const uint32_t *key)
{
    fzgx_spec_keys_add(&p->new_keys, h, key, SPEC_SD_DIR);
    unsigned parts = (p->words + 23) / 24;
    for (unsigned part = 0; part < parts; part++) {
        char line[24 * 9 + 1];
        size_t n = 0;
        for (unsigned w = part * 24; w < p->words && w < part * 24 + 24; w++)
            n += (size_t)snprintf(line + n, sizeof line - n, " %x", (unsigned)key[w]);
        logf_("gx_dk: %s key %016llx %u/%u:%s", p->kind, (unsigned long long)h, part + 1, parts, line);
    }
}

/* The thread that writes them: the render thread only queues a key (fzgx_spec_keys_queue) and goes on drawing. */
static struct {
    Thread th;
    pthread_mutex_t lock;
    pthread_cond_t wake;
    bool started, quit;
} s_kw;

static void keys_writer_main(void *arg)
{
    (void)arg;
    spec_set *const sets[2] = { &g.tev_spec, &g.xf_spec };
    pthread_mutex_lock(&s_kw.lock);
    for (;;) {
        bool any = false;
        for (int i = 0; i < 2; i++) {
            uint64_t h;
            uint32_t key[FZGX_TEV_CFG_WORDS];
            while (fzgx_spec_keys_take(&sets[i]->new_keys, &h, key)) {
                pthread_mutex_unlock(&s_kw.lock);
                write_new_key(sets[i], h, key);
                pthread_mutex_lock(&s_kw.lock);
                any = true;
            }
        }
        if (any) continue;
        if (s_kw.quit) break;
        pthread_cond_wait(&s_kw.wake, &s_kw.lock);
    }
    pthread_mutex_unlock(&s_kw.lock);
}

static void keys_writer_start(void)
{
    memset(&s_kw, 0, sizeof s_kw);
    pthread_mutex_init(&s_kw.lock, NULL);
    pthread_cond_init(&s_kw.wake, NULL);
    if (R_FAILED(threadCreate(&s_kw.th, keys_writer_main, NULL, NULL, 0x8000, 0x2B, 0)) || R_FAILED(threadStart(&s_kw.th))) {
        logf_("gx_dk: cannot start the keys thread, the render thread writes new shader keys itself");
        return;
    }
    s_kw.started = true;
}

/* Writes what still waits, then ends the thread. */
static void keys_writer_stop(void)
{
    if (!s_kw.started) return;
    pthread_mutex_lock(&s_kw.lock);
    s_kw.quit = true;
    pthread_cond_signal(&s_kw.wake);
    pthread_mutex_unlock(&s_kw.lock);
    threadWaitForExit(&s_kw.th);
    threadClose(&s_kw.th);
    s_kw.started = false;
}

/* The specialised shader for a key, or `uber` when no pack has it. Such a key is logged once (unless `quiet`) and appended
 * to the SD card's keys file, by the keys thread; `make spec-keys` collects either. *loaded is set when a module was copied
 * into code memory for this call. */
static const DkShader *spec_shader(spec_set *p, const uint32_t *key, uint64_t h, const DkShader *uber, bool *loaded, bool quiet)
{
    if (!p->cache || g.force_uber || g.uber_only) return uber;
    spec_cache_slot *c = NULL;
    for (unsigned i = 0, at = (unsigned)h & (SPEC_CACHE - 1); i < SPEC_CACHE; i++, at = (at + 1) & (SPEC_CACHE - 1)) {
        if (!p->cache[at].used || p->cache[at].hash == h) {
            c = &p->cache[at];
            break;
        }
    }
    if (!c) return uber; /* cache full: rare enough not to evict */
    if (!c->used) {
        c->used = true;
        c->hash = h;
        c->entry = -1;
        for (int src = 0; src < SPEC_PACKS && c->entry < 0; src++) {
            const spec_pack *k = &p->pack[src];
            uint32_t lo = 0, hi = k->n;
            while (lo < hi) {
                uint32_t mid = lo + (hi - lo) / 2;
                if (spec_hash_at(p, k, mid) < h) lo = mid + 1;
                else hi = mid;
            }
            if (lo < k->n && spec_hash_at(p, k, lo) == h && !memcmp(spec_entry_at(p, k, lo) + 16, key, 4u * p->words))
                c->entry = (int32_t)(lo | ((uint32_t)src << 30));
        }
        if (c->entry < 0 && !quiet && p->logged < SPEC_LOG_MAX) {
            p->logged++;
            if (s_kw.started) {
                pthread_mutex_lock(&s_kw.lock);
                fzgx_spec_keys_queue(&p->new_keys, h, key);
                pthread_cond_signal(&s_kw.wake);
                pthread_mutex_unlock(&s_kw.lock);
            } else {
                write_new_key(p, h, key);
            }
        }
    }
    if (c->entry < 0) return uber;
    spec_pack *k = &p->pack[(uint32_t)c->entry >> 30];
    uint32_t i = (uint32_t)c->entry & 0x3FFFFFFFu;
    if (k->ready[i] == 0) {
        uint32_t loc[2];
        memcpy(loc, spec_entry_at(p, k, i) + 8, sizeof loc);
        char name[48];
        snprintf(name, sizeof name, "%s key %016llx", p->kind, (unsigned long long)h);
        if (init_shader(&k->shader[i], k->data + loc[0], loc[1], &g.code_off, name) == 0) {
            k->ready[i] = 1;
            p->loaded++;
            *loaded = true;
        } else {
            k->ready[i] = 2;
            p->failed++;
        }
    }
    return k->ready[i] == 1 ? &k->shader[i] : uber;
}

/* The fragment shader for a state: its specialised shader; else the same key with the divide of S and T by q compiled for
 * every texgen (word 94 = 0xFF, which tev_spec.py build adds for each key with plain texgens, and which gives the same
 * pixels: x / 1.0 is exact); else the ubershader (tev_z_fsh when it writes the depth). */
static const DkShader *tev_shader(const fzgx_tev_uniforms *u, bool *loaded)
{
    uint32_t key[FZGX_TEV_CFG_WORDS];
    fzgx_tev_spec_key(u, key);
    const DkShader *uber = fzgx_tev_ztex(u) ? &g.zfsh : &g.fsh;
    const DkShader *sh = spec_shader(&g.tev_spec, key, fzgx_tev_spec_hash(key), uber, loaded, false);
    if (sh == uber && key[94] != 0xFFu) {
        key[94] = 0xFFu;
        sh = spec_shader(&g.tev_spec, key, fzgx_tev_spec_hash(key), uber, loaded, true);
        if (sh != uber) g.tev_spec.fallbacks++;
    }
    return sh;
}

/* The vertex shader for a state: its specialised shader, else the XF ubershader. */
static const DkShader *xf_shader(const fzgx_xf_uniforms *u, bool *loaded)
{
    uint32_t key[FZGX_XF_KEY_WORDS];
    fzgx_xf_spec_key(u, key);
    return spec_shader(&g.xf_spec, key, fzgx_xf_spec_hash(key), &g.vsh, loaded, false);
}

/* The image's descriptor and sampler. R8 and RG8 images hold what RGBA8 held in four channels: the view reads them
 * back as intensity in red, green and blue (and alpha: the same intensity for R8, the second channel for RG8). */
static void write_descriptor(unsigned id, const DkImage *img, const DkSampler *smp, unsigned kind)
{
    uint8_t *base = (uint8_t *)dkMemBlockGetCpuAddr(g.data_mem) + g.desc_off;
    DkImageView view;
    dkImageViewDefaults(&view, img);
    if (kind == FZGX_NT_R8 || kind == FZGX_NT_RG8) {
        view.swizzle[0] = view.swizzle[1] = view.swizzle[2] = DkImageSwizzle_Red;
        view.swizzle[3] = kind == FZGX_NT_R8 ? DkImageSwizzle_Red : DkImageSwizzle_Green;
    }
    /* One descriptor set serves every frame in flight: a texture rewritten in place every frame (the heavy screen's) used to have
     * its descriptors written again each time, while the previous frame's GPU could be fetching them. The bytes are built apart and
     * written only when they differ from those there. */
    uint8_t *ip = base + id * sizeof(DkImageDescriptor);
    uint8_t *sp = base + MAX_TEX * sizeof(DkImageDescriptor) + id * sizeof(DkSamplerDescriptor);
    if (g.desc_inplace) { /* the old calls: the initialisers write the set the GPU reads, field by field */
        dkImageDescriptorInitialize((DkImageDescriptor *)ip, &view, false, false);
        dkSamplerDescriptorInitialize((DkSamplerDescriptor *)sp, smp);
        g.cur.desc_written++;
        return;
    }
    DkImageDescriptor idesc;
    DkSamplerDescriptor sdesc;
    dkImageDescriptorInitialize(&idesc, &view, false, false);
    dkSamplerDescriptorInitialize(&sdesc, smp);
    if (!g.desc_rewrite && !memcmp(ip, &idesc, sizeof idesc) && !memcmp(sp, &sdesc, sizeof sdesc)) {
        g.cur.desc_same++;
        return;
    }
    memcpy(ip, &idesc, sizeof idesc);
    memcpy(sp, &sdesc, sizeof sdesc);
    g.cur.desc_written++;
}

static int gpu_init(void)
{
    DkDeviceMaker dm;
    dkDeviceMakerDefaults(&dm); /* depth 0..1, origin upper left: xf_main.glsl assumes both */
    g.device = dkDeviceCreate(&dm);
    DkQueueMaker qm;
    dkQueueMakerDefaults(&qm, g.device);
    qm.flags = DkQueueFlags_Graphics;
    g.queue = dkQueueCreate(&qm);

    DkImageLayout screen_l, efb_l, depth_l;
    image_layout(&screen_l, SCREEN_W, SCREEN_H, DkImageFormat_RGBA8_Unorm,
                 DkImageFlags_UsageRender | DkImageFlags_UsagePresent | DkImageFlags_Usage2DEngine);
    image_layout(&efb_l, EFB_W, EFB_H, DkImageFormat_RGBA8_Unorm, DkImageFlags_UsageRender | DkImageFlags_Usage2DEngine);
    image_layout(&depth_l, EFB_W, EFB_H, DkImageFormat_Z24S8, DkImageFlags_UsageRender);
    uint32_t screen_b = layout_bytes(&screen_l), efb_b = layout_bytes(&efb_l), depth_b = layout_bytes(&depth_l);
    uint32_t img_size = align_up(SCREEN_IMAGES * screen_b + efb_b + depth_b + TEX_POOL_SIZE + COPY_POOL_SIZE, DK_MEMBLOCK_ALIGNMENT);
    DkMemBlockMaker mm;
    dkMemBlockMakerDefaults(&mm, g.device, img_size);
    mm.flags = DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image;
    g.image_mem = dkMemBlockCreate(&mm);
    uint32_t off = 0;
    const DkImage *chain[SCREEN_IMAGES];
    for (int i = 0; i < SCREEN_IMAGES; i++) {
        dkImageInitialize(&g.screen[i], &screen_l, g.image_mem, off);
        chain[i] = &g.screen[i];
        off += screen_b;
    }
    dkImageInitialize(&g.efb, &efb_l, g.image_mem, off);
    off += efb_b;
    dkImageInitialize(&g.depth, &depth_l, g.image_mem, off);
    off += depth_b;
    g.tex_pool_off = off;
    g.tex_pool_used = 0;
    g.copy_pool_off = off + TEX_POOL_SIZE;
    g.copy_pool_used = 0;
    g.ncopy = 0;

    DkSwapchainMaker sm;
    dkSwapchainMakerDefaults(&sm, g.device, nwindowGetDefault(), chain, SCREEN_IMAGES);
    g.swapchain = dkSwapchainCreate(&sm);
    dkSwapchainSetSwapInterval(g.swapchain, 1);

    /* data: per slot vertices, uniforms and staging; then descriptors and the readback buffer */
    uint32_t per_slot = STAGE_SIZE;
    g.desc_off = SLOTS * per_slot;
    uint32_t desc_size = align_up(MAX_TEX * sizeof(DkImageDescriptor) +
                                      (MAX_TEX + SAMPLER_KEYS) * sizeof(DkSamplerDescriptor), 0x1000);
    g.readback_off = g.desc_off + desc_size;
    g.ts_off = g.readback_off + SCREEN_W * SCREEN_H * 4;
    g.prof_off = g.ts_off + SLOTS * 32;
    g.pd_off = g.prof_off + SLOTS * (PROF_GROUPS + 1) * PROF_STRIDE;
    uint32_t data_size = align_up(g.pd_off + SLOTS * (PROF_DRAWS + 1) * PROF_STRIDE, DK_MEMBLOCK_ALIGNMENT);
    g.prof = fzgx_dbg_on(FZGX_DBG_GPU_PROFILE) != 0;
    g.stats = fzgx_dbg_on(FZGX_DBG_STATE_STATS) != 0;
    dkMemBlockMakerDefaults(&mm, g.device, data_size);
    mm.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
    g.data_mem = dkMemBlockCreate(&mm);
    /* The frame's vertices and uniform blocks (about 15 MB in a race) were copied into uncached memory at
     * 1.7 GB/s, 9 of the render thread's 17 ms. Cached memory takes the copy at memory speed; the written
     * range is then flushed (dkMemBlockFlushCpuCache) before the GPU reads it. */
    dkMemBlockMakerDefaults(&mm, g.device, align_up(SLOTS * (VTX_SIZE + UBO_SIZE), DK_MEMBLOCK_ALIGNMENT));
    g.fr_cached = !fzgx_dbg_on(FZGX_DBG_FRAME_UNCACHED);
    g.no_native = fzgx_dbg_on(FZGX_DBG_NO_NATIVE_TEX);
    g.no_mips = fzgx_dbg_on(FZGX_DBG_NO_MIPS);
    if (g.no_native) logf_("gx_dk: every texture uploaded as RGBA8 (debug option no_native_tex)");
    if (g.no_mips) logf_("gx_dk: textures without mip maps (debug option no_mips)");
    g.desc_rewrite = fzgx_dbg_on(FZGX_DBG_DESC_REWRITE);
    if (g.desc_rewrite) logf_("gx_dk: identical descriptors written again (debug option desc_rewrite)");
    g.desc_inplace = fzgx_dbg_on(FZGX_DBG_DESC_INPLACE);
    if (g.desc_inplace) logf_("gx_dk: descriptors initialised in place in the set the GPU reads (debug option desc_inplace)");
    g.uber_only = fzgx_dbg_on(FZGX_DBG_UBER_ONLY);
    if (g.uber_only) logf_("gx_dk: every state drawn with the ubershader (debug option uber_only)");
    mm.flags = (g.fr_cached ? DkMemBlockFlags_CpuCached : DkMemBlockFlags_CpuUncached) | DkMemBlockFlags_GpuCached;
    g.fr_mem = dkMemBlockCreate(&mm);
    if (g.prof) {
        fzgx_dp_enable();
        logf_("gx_dk: GPU profile on (debug option gpu_profile): timestamps between groups of draws slow the GPU a little; "
              "the game thread's decode is timed too (%.0f ns a timer pair)", fzgx_dp_stats.pair_ticks * 1e9 / fzgx_dp_hz());
    }
    logf_("gx_dk: frame vertices and uniforms in %s memory%s", g.fr_cached ? "CPU-cached" : "uncached",
          g.fr_cached ? "" : " (debug option frame_uncached)");

    uint32_t spec_code = load_spec_pack(&g.tev_spec, "tev", FZGX_TEV_CFG_WORDS);
    spec_code += load_spec_pack(&g.xf_spec, "xf", FZGX_XF_KEY_WORDS);
    keys_writer_start();
    dkMemBlockMakerDefaults(&mm, g.device,
                            align_up(BASE_CODE_SIZE + spec_code + DK_SHADER_CODE_UNUSABLE_SIZE, DK_MEMBLOCK_ALIGNMENT));
    mm.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Code;
    g.code_mem = dkMemBlockCreate(&mm);
    uint32_t code_off = 0;
    if (load_shader(&g.vsh, "romfs:/shaders/xf_vsh.dksh", &code_off) ||
        load_shader(&g.fsh, "romfs:/shaders/tev_fsh.dksh", &code_off) ||
        load_shader(&g.zfsh, "romfs:/shaders/tev_z_fsh.dksh", &code_off) ||
        load_shader(&g.copy_vsh, "romfs:/shaders/copy_vsh.dksh", &code_off) ||
        load_shader(&g.copy_fsh, "romfs:/shaders/copy_fsh.dksh", &code_off) ||
        load_shader(&g.dbg_vsh, "romfs:/shaders/dbg_vsh.dksh", &code_off) ||
        load_shader(&g.dbg_vsh2, "romfs:/shaders/dbg_vsh.dksh", &code_off) ||
        load_shader(&g.dbg_fsh, "romfs:/shaders/dbg_fsh.dksh", &code_off) ||
        load_shader(&g.dbg_ubo_fsh, "romfs:/shaders/dbg_ubo_fsh.dksh", &code_off) ||
        load_shader(&g.dbg_tex_fsh, "romfs:/shaders/dbg_tex_fsh.dksh", &code_off))
        return -1;
    g.code_off = code_off; /* specialised shaders follow, initialised on first use */

    dkMemBlockMakerDefaults(&mm, g.device, SLOTS * CMD_SIZE);
    mm.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
    g.cmd_mem = dkMemBlockCreate(&mm);
    for (int i = 0; i < SLOTS; i++) {
        DkCmdBufMaker cm;
        dkCmdBufMakerDefaults(&cm, g.device);
        g.slots[i].cmd = dkCmdBufCreate(&cm);
        dkCmdBufAddMemory(g.slots[i].cmd, g.cmd_mem, (uint32_t)i * CMD_SIZE, CMD_SIZE);
        g.slots[i].data_off = (uint32_t)i * per_slot;
        g.slots[i].fr_off = (uint32_t)i * (VTX_SIZE + UBO_SIZE);
        g.slots[i].pending = false;
    }
    logf_("gx_dk: device up, EFB %ux%u, %u MB of images, %u MB of data", EFB_W, EFB_H, img_size >> 20,
          data_size >> 20);
    return 0;
}

static void gpu_fini(void)
{
    for (int i = 0; i < SLOTS; i++) wait_slot(&g.slots[i]);
    dkQueueWaitIdle(g.queue);
    for (int i = 0; i < SLOTS; i++) dkCmdBufDestroy(g.slots[i].cmd);
    dkQueueDestroy(g.queue);
    free(g.tex_scratch);
    g.tex_scratch = NULL;
    g.tex_scratch_cap = 0;
    free(g.src_snap);
    g.src_snap = NULL;
    g.src_snap_cap = 0;
    dkSwapchainDestroy(g.swapchain);
    dkMemBlockDestroy(g.cmd_mem);
    dkMemBlockDestroy(g.code_mem);
    keys_writer_stop();
    free_spec_pack(&g.tev_spec);
    free_spec_pack(&g.xf_spec);
    dkMemBlockDestroy(g.fr_mem);
    dkMemBlockDestroy(g.data_mem);
    dkMemBlockDestroy(g.image_mem);
    dkDeviceDestroy(g.device);
}

/* --- textures --- */

/* Bits 0-5: wrap s, wrap t, magnification, minification linear; bits 6-7: the mip filter (0 none, 1 nearest, 2 linear),
 * 0 for a map that reads one level. Copies and the EFB read through the first 64 keys only (SAMPLER_KEYS). */
static uint8_t sampler_key(const fzgx_fr_texture *t)
{
    unsigned mip = t->levels > 1 ? t->min_filter & 3u : 0;
    return (uint8_t)(t->wrap_s | t->wrap_t << 2 | t->mag_linear << 4 | (t->min_filter >= 4) << 5 | mip << 6);
}

/* The LOD settings of a map besides the key: the levels it asked for, its LOD clamps and bias. */
static uint32_t lod_key_of(const fzgx_fr_texture *t)
{
    return (uint32_t)t->levels | (uint32_t)t->min_lod << 8 | (uint32_t)t->max_lod << 16 | (uint32_t)(uint8_t)t->lod_bias << 24;
}

static void make_sampler(DkSampler *s, uint8_t key)
{
    static const DkWrapMode wraps[4] = {DkWrapMode_ClampToEdge, DkWrapMode_Repeat, DkWrapMode_MirroredRepeat,
                                        DkWrapMode_Repeat};
    dkSamplerDefaults(s);
    s->wrapMode[0] = wraps[key & 3];
    s->wrapMode[1] = wraps[(key >> 2) & 3];
    s->magFilter = (key >> 4) & 1 ? DkFilter_Linear : DkFilter_Nearest;
    s->minFilter = (key >> 5) & 1 ? DkFilter_Linear : DkFilter_Nearest;
    s->mipFilter = DkMipFilter_None;
}

/* The sampler of a decoded texture whose image holds `levels` levels: GX's mip filter, LOD clamps (1/16 of a level)
 * and LOD bias (1/32), the clamp's top kept within the levels the image has. */
static void make_tex_sampler(DkSampler *s, uint8_t key, uint32_t lod, unsigned levels)
{
    make_sampler(s, key & 0x3Fu);
    unsigned mip = key >> 6;
    if (levels < 2 || !mip) return;
    s->mipFilter = mip == 1 ? DkMipFilter_Nearest : DkMipFilter_Linear;
    s->lodClampMin = (float)((lod >> 8) & 0xFFu) / 16.0f;
    float top = (float)((lod >> 16) & 0xFFu) / 16.0f, last = (float)(levels - 1);
    s->lodClampMax = top < last ? top : last;
    s->lodBias = (float)(int8_t)(lod >> 24) / 32.0f;
}

/* Puts a texture's levels into image id, recorded into cmd. blob holds the levels in the image's format, level l at
 * off[l] (256-aligned), blob_bytes in all. reuse: id already holds an image of this kind, size and level count,
 * overwritten in place. */
static int upload(DkCmdBuf cmd, slot *s, unsigned id, const uint8_t *blob, const uint32_t *off, uint32_t blob_bytes,
                  unsigned kind, unsigned levels, unsigned w, unsigned h, uint8_t key, uint32_t lod, int reuse)
{
    if (g.stage_used + blob_bytes > STAGE_SIZE) return -1;
    if (!reuse) {
        DkImageLayout l;
        tex_layout(&l, w, h, kind, levels);
        uint32_t align = dkImageLayoutGetAlignment(&l);
        uint32_t o = align_up(g.tex_pool_used, align);
        uint32_t size = layout_bytes(&l);
        if (o + size > TEX_POOL_SIZE) return -2;
        dkImageInitialize(&g.tex_img[id], &l, g.image_mem, g.tex_pool_off + o);
        g.tex_pool_used = o + size;
        g.cur.tex_new++;
    } else if (!g.reuse_barrier) {
        /* frames still in flight may sample the old texels */
        dkCmdBufBarrier(cmd, DkBarrier_Full, 0);
        g.reuse_barrier = 1;
    }
    if (reuse) g.cur.tex_reuse++;

    uint32_t stage = s->data_off + g.stage_used;
    memcpy((uint8_t *)dkMemBlockGetCpuAddr(g.data_mem) + stage, blob, blob_bytes);
    g.stage_used = align_up(g.stage_used + blob_bytes, 256);
    for (unsigned lv = 0; lv < levels; lv++) {
        DkImageView view;
        dkImageViewDefaults(&view, &g.tex_img[id]);
        if (levels > 1) {
            view.mipLevelOffset = (uint8_t)lv;
            view.mipLevelCount = 1;
        }
        DkCopyBuf src = {dkMemBlockGetGpuAddr(g.data_mem) + stage + off[lv], 0, 0};
        DkImageRect rect = {0, 0, 0, fzgx_tex_dim(w, lv), fzgx_tex_dim(h, lv), 1};
        dkCmdBufCopyBufferToImage(cmd, &src, &view, &rect, 0);
    }
    DkSampler smp;
    make_tex_sampler(&smp, key, lod, levels);
    write_descriptor(id, &g.tex_img[id], &smp, kind);
    return 0;
}

/* Drops every decoded texture (EFB copies stay): their descriptors and pool memory are reused.
 * A frame that resolves its maps when this happens resolves them again (render). */
static void reset_textures(void)
{
    for (int i = 0; i < SLOTS; i++) wait_slot(&g.slots[i]);
    if (g.tex_resets++ < 20 || g.tex_resets % 100 == 0)
        logf_("gx_dk: decoded textures reset (%u slots, %u KB of pool in use; reset %u)", g.ntex - 1,
              g.tex_pool_used >> 10, g.tex_resets);
    g.ntex = 1;
    memset(g.tex_bucket, 0, sizeof g.tex_bucket);
    g.tex_pool_used = 0;
}

/* The address map hands out ranges that may reach past the memory the game really has (a texture
 * object caught half written declares a size the heap does not hold): reading one faults, and
 * Horizon has no handler to recover. Only bytes the kernel reports as mapped and readable are
 * read; anything else draws as the white texel. */
static int readable(const uint8_t *p, size_t size)
{
    uintptr_t a = (uintptr_t)p, end = a + size;
    if (!p || end < a) return 0;
    while (a < end) {
        MemoryInfo mi;
        u32 page;
        if (R_FAILED(svcQueryMemory(&mi, &page, a)) || !(mi.perm & Perm_R)) return 0;
        uintptr_t next = (uintptr_t)mi.addr + (uintptr_t)mi.size;
        if (next <= a) return 0;
        a = next;
    }
    return 1;
}

static const uint8_t *resolve_readable(uint32_t address, size_t size)
{
    const uint8_t *p = size ? g.cfg.resolve(g.cfg.user, address, (uint32_t)size) : NULL;
    if (p && !readable(p, size)) {
        static unsigned skipped;
        if (skipped++ < 20 || skipped % 100 == 0)
            logf_("gx_dk: texture source 0x%08x (%zu bytes) is not mapped memory, drawn white (%u)", address, size,
                  skipped);
        return NULL;
    }
    return p;
}


/* Lookup bucket of a decoded texture: the fields a slot must match to be reused. A slot is added at
 * the end of its bucket's list when it is created, so a lookup meets the slots in the order the
 * scan of every slot did (the first one whose contents still match wins). */
static unsigned tex_bucket_of(const fzgx_fr_texture *t, uint8_t key)
{
    uint64_t h = ((uint64_t)t->address << 32 | t->tlut_address) * 0x9E3779B97F4A7C15ull;
    h ^= ((uint64_t)t->width << 40 | (uint64_t)t->height << 24 | (uint64_t)t->format << 16 |
          (uint64_t)t->tlut_format << 8 | key) * 0xC2B2AE3D27D4EB4Full;
    return (unsigned)((h ^ h >> 29) * 0xFF51AFD7ED558CCDull >> 40) & (TEX_BUCKETS - 1);
}

static void tex_index_add(unsigned id, unsigned bucket)
{
    g.tex[id].next = 0;
    if (!g.tex_bucket[bucket]) {
        g.tex_bucket[bucket] = (uint16_t)id;
        return;
    }
    unsigned i = g.tex_bucket[bucket];
    while (g.tex[i].next) i = g.tex[i].next;
    g.tex[i].next = (uint16_t)id;
}
/* The copy image a map reads: the one of its own address and size, else the most recently copied one at that address
 * (two copies of different sizes can share an address, the older of them stale); 0 when none. */
static unsigned copy_lookup(const fzgx_fr_texture *t)
{
    const int i = fzgx_copy_pick(g.copy_key, g.ncopy, t->address, t->width, t->height);
    return i < 0 ? 0 : COPY_BASE + (unsigned)i;
}

/* Texture handle of a recorded texture map, decoding and uploading it on first use; descriptor 0
 * (white) when its memory cannot be resolved or decoded. A decoded texture has its own sampler
 * at its descriptor id; an EFB copy's image is shared by every map that reads it, each through
 * the sampler of its own wrap and filter (descriptors MAX_TEX + key). A cached decode from before
 * the last invalidation is used again only if its source bytes still hash the same.
 *
 * A texture is uploaded in the narrowest format that holds it (R8, RG8, BC1; see gx_texture.h), with the mip chain
 * its max LOD names (the base level alone when the chain's memory is not all readable, or when it will not fit
 * the frame's staging memory). */
static DkResHandle texture_handle(DkCmdBuf cmd, slot *s, const fzgx_fr_texture *t)
{
    fzgx_fr_texture flat;
    if (g.no_mips && t->levels > 1) {
        flat = *t;
        flat.levels = 1;
        flat.min_lod = flat.max_lod = 0;
        flat.lod_bias = 0;
        t = &flat;
    }
    const uint8_t key = sampler_key(t);
    const uint32_t lod = lod_key_of(t);
    /* memory the game copied the EFB into: the copy's image, whatever format the map reads */
    const unsigned copy_id = copy_lookup(t);
    if (copy_id) return dkMakeTextureHandle(copy_id, MAX_TEX + (key & 0x3Fu));
    const DkResHandle white = dkMakeTextureHandle(0, 0);
    const size_t chain = fzgx_tex_chain_size(t->format, t->width, t->height, t->levels);
    const size_t tlut_size = (size_t)t->tlut_entries * 2u;
    const int indexed = t->format == FZGX_TF_C4 || t->format == FZGX_TF_C8 || t->format == FZGX_TF_C14X2;
    unsigned stale = 0; /* a slot of the same shape whose source changed: re-uploaded in place */
    const unsigned bucket = tex_bucket_of(t, key);
    g.perf.tex_calls++;
    for (unsigned i = g.tex_bucket[bucket]; i; i = g.tex[i].next) {
        tex_entry *e = &g.tex[i];
        g.perf.tex_probes++;
        if (e->efb_copy || e->address != t->address || e->width != t->width || e->height != t->height ||
            e->format != t->format || e->tlut_address != t->tlut_address || e->tlut_format != t->tlut_format ||
            e->sampler_key != key || e->lod_key != lod)
            continue;
        if (e->epoch != g.tex_epoch) {
            const uint8_t *seen = resolve_readable(t->address, e->src_bytes);
            const uint8_t *seen_tlut = indexed ? resolve_readable(t->tlut_address, tlut_size) : NULL;
            g.perf.tex_hashes++;
            g.perf.tex_hash_bytes += e->src_bytes + (seen_tlut ? tlut_size : 0);
            const uint64_t th = armGetSystemTick();
            const uint64_t now_hash = seen ? fzgx_tex_hash(seen, e->src_bytes, seen_tlut, tlut_size) : 0;
            g.perf.t_thash += ns_since(th);
            if (!seen || now_hash != e->hash) {
                /* animated or rewritten texels: reuse the slot unless this frame already drew it */
                if (!stale && e->frame != g.cur_frame) stale = i;
                else e->address = 0; /* never matched again */
                continue;
            }
            e->epoch = g.tex_epoch;
        }
        e->frame = g.cur_frame;
        return dkMakeTextureHandle(i, i);
    }

    unsigned levels = t->levels;
    size_t src_bytes = chain;
    const uint8_t *src = chain ? resolve_readable(t->address, chain) : NULL;
    if (!src && levels > 1) { /* the chain reaches past readable memory: the base level alone */
        levels = 1;
        src_bytes = fzgx_tex_size(t->format, t->width, t->height);
        src = resolve_readable(t->address, src_bytes);
    }
    const uint8_t *tlut = indexed ? resolve_readable(t->tlut_address, tlut_size) : NULL;
    if (!src) return white;

    /* The game frees the memory of a short-lived object while this thread still draws the frame that named it (a data abort
     * in the hash, 2026-12-11, 0.004 s after the game began loading the next module; earlier logs hold "not mapped memory" lines
     * for 62,208-byte sources). readable() above holds at one instant only, so the bytes are copied now and the decode and the
     * hash read the copy. */
    {
        const size_t pal_at = align_up((uint32_t)src_bytes, 16);
        const size_t snap = pal_at + (tlut ? tlut_size : 0);
        if (snap > g.src_snap_cap) {
            uint8_t *grown = realloc(g.src_snap, snap);
            if (!grown) return white;
            g.src_snap = grown;
            g.src_snap_cap = snap;
        }
        memcpy(g.src_snap, src, src_bytes);
        src = g.src_snap;
        if (tlut) {
            memcpy(g.src_snap + pal_at, tlut, tlut_size);
            tlut = g.src_snap + pal_at;
        }
    }

    /* where each level starts in the source, and the levels in the format the texture is uploaded in: BC1 can fail
     * on a transparent entry, and the whole texture is then decoded again as RGBA8 */
    size_t src_off[FZGX_TEX_MAX_LEVELS];
    for (unsigned l = 0, o = 0; l < levels; l++) {
        src_off[l] = o;
        o += (unsigned)fzgx_tex_size(t->format, fzgx_tex_dim(t->width, l), fzgx_tex_dim(t->height, l));
    }
    unsigned kind = g.no_native ? FZGX_NT_RGBA8 : fzgx_tex_native_kind(t->format);
    unsigned nl;
    uint32_t off[FZGX_TEX_MAX_LEVELS], bytes;
    for (;;) {
        nl = fzgx_tex_native_levels(kind, t->width, t->height, levels);
        if (!nl) {
            kind = FZGX_NT_RGBA8;
            continue;
        }
        bytes = 0;
        for (unsigned l = 0; l < nl; l++) {
            off[l] = bytes;
            bytes = align_up(bytes + (uint32_t)fzgx_tex_native_size(kind, fzgx_tex_dim(t->width, l), fzgx_tex_dim(t->height, l)), 256);
        }
        if (bytes > g.tex_scratch_cap) {
            uint8_t *grown = realloc(g.tex_scratch, bytes);
            if (!grown) return white;
            g.tex_scratch = grown;
            g.tex_scratch_cap = bytes;
        }
        int retry = 0;
        for (unsigned l = 0; l < nl && !retry; l++) {
            unsigned lw = fzgx_tex_dim(t->width, l), lh = fzgx_tex_dim(t->height, l);
            if (kind == FZGX_NT_RGBA8) {
                if (fzgx_tex_decode(g.tex_scratch + off[l], src + src_off[l], t->format, lw, lh, tlut, t->tlut_format) != 0)
                    return white;
            } else if (fzgx_tex_pack(g.tex_scratch + off[l], src + src_off[l], t->format, kind, lw, lh) != 0) {
                g.tex_bc1_kept += kind == FZGX_NT_BC1;
                kind = FZGX_NT_RGBA8;
                retry = 1;
            }
        }
        if (!retry) break;
    }
    if (nl > 1 && g.stage_used + bytes > STAGE_SIZE) { /* the chain does not fit this frame's staging memory */
        nl = 1;
        bytes = align_up((uint32_t)fzgx_tex_native_size(kind, t->width, t->height), 256);
    }
    if (stale && (g.tex[stale].kind != kind || g.tex[stale].levels != nl)) {
        g.tex[stale].address = 0; /* its image has another shape: a new slot takes the texture */
        stale = 0;
    }

    unsigned id = 0;
    int rc;
    if (stale) {
        id = stale;
        if (g.cur.nre < 2) g.cur.re[g.cur.nre] = (typeof(g.cur.re[0])){id, t->width, t->height};
        g.cur.nre++;
        rc = upload(cmd, s, id, g.tex_scratch, off, bytes, kind, nl, t->width, t->height, key, lod, 1);
    } else {
        if (g.ntex == COPY_BASE) reset_textures();
        id = g.ntex;
        rc = upload(cmd, s, id, g.tex_scratch, off, bytes, kind, nl, t->width, t->height, key, lod, 0);
        if (rc == -2 && g.ntex > 1) { /* pool full before the descriptors */
            reset_textures();
            id = g.ntex;
            rc = upload(cmd, s, id, g.tex_scratch, off, bytes, kind, nl, t->width, t->height, key, lod, 0);
        }
    }
    if (rc != 0) return dkMakeTextureHandle(0, 0);

    tex_entry *e = &g.tex[id];
    g.perf.tex_hashes++;
    g.perf.tex_hash_bytes += src_bytes + (tlut ? tlut_size : 0);
    const uint64_t th0 = armGetSystemTick();
    e->hash = fzgx_tex_hash(src, src_bytes, tlut, tlut_size);
    g.perf.t_thash += ns_since(th0);
    e->src_bytes = (uint32_t)src_bytes;
    e->epoch = g.tex_epoch;
    e->address = t->address;
    e->tlut_address = t->tlut_address;
    e->width = t->width;
    e->height = t->height;
    e->format = t->format;
    e->tlut_format = t->tlut_format;
    e->sampler_key = key;
    e->kind = (uint8_t)kind;
    e->levels = (uint8_t)nl;
    e->lod_key = lod;
    e->efb_copy = 0;
    e->frame = g.cur_frame;
    g.tex_kind[kind]++;
    g.tex_mipped += nl > 1;
    if (g.tex_logged < 24) { /* the first uploads, to see which format and chain a texture got */
        static const char *const NAMES[4] = {"RGBA8", "BC1", "R8", "RG8"};
        logf_("gx_dk: texture 0x%08x format %u %ux%u -> %s, %u of %u levels", t->address, t->format, t->width,
              t->height, NAMES[kind], nl, t->levels);
        g.tex_logged++;
    }
    if (id == g.ntex) {
        tex_index_add(id, bucket);
        g.ntex++;
    }
    return dkMakeTextureHandle(id, id);
}

/* Image an EFB texture copy of w x h texels (after the copy's halving) at dest goes into: kept
 * from frame to frame for the same destination and size, at the EFB's scale. */
static unsigned find_copy(uint32_t dest, unsigned w, unsigned h)
{
    for (unsigned i = COPY_BASE; i < COPY_BASE + g.ncopy; i++)
        if (g.tex[i].address == dest && g.tex[i].width == w && g.tex[i].height == h) return i;
    return 0;
}

static unsigned copy_target(uint32_t dest, unsigned w, unsigned h)
{
    unsigned id = find_copy(dest, w, h);
    if (id) return id;
    DkImageLayout l;
    image_layout(&l, w * EFB_SCALE, h * EFB_SCALE, DkImageFormat_RGBA8_Unorm,
                 DkImageFlags_UsageRender | DkImageFlags_Usage2DEngine);
    uint32_t off = align_up(g.copy_pool_used, dkImageLayoutGetAlignment(&l));
    uint32_t size = layout_bytes(&l);
    if (COPY_BASE + g.ncopy == DEPTH_DESC || off + size > COPY_POOL_SIZE) {
        /* full: the game has copied into this many places; start over (logged: copies drawn later
         * from an image dropped here show as missing) */
        for (int i = 0; i < SLOTS; i++) wait_slot(&g.slots[i]);
        logf_("gx_dk: EFB copy images reset (%u images, %u KB; reset %u)", g.ncopy, g.copy_pool_used >> 10,
              ++g.copy_resets);
        g.ncopy = 0;
        g.copy_pool_used = 0;
        off = 0;
        if (size > COPY_POOL_SIZE) return 0;
    }
    id = COPY_BASE + g.ncopy;
    dkImageInitialize(&g.tex_img[id], &l, g.image_mem, g.copy_pool_off + off);
    g.copy_pool_used = off + size;
    DkSampler smp;
    make_sampler(&smp, 0); /* not used: maps read a copy through the sampler of their own key */
    write_descriptor(id, &g.tex_img[id], &smp, FZGX_NT_RGBA8);
    tex_entry *e = &g.tex[id];
    memset(e, 0, sizeof *e);
    e->address = dest;
    e->width = (uint16_t)w;
    e->height = (uint16_t)h;
    e->efb_copy = 1;
    g.copy_key[id - COPY_BASE] = (fzgx_copy_key){dest, (uint16_t)w, (uint16_t)h, 0};
    g.ncopy++;
    if (g.ncopy == 1 || g.ncopy % 32 == 0)
        logf_("gx_dk: %u EFB copy images, %u KB", g.ncopy, g.copy_pool_used >> 10);
    return id;
}

static unsigned copy_size(unsigned v, uint32_t control)
{
    return (control >> 9) & 1 ? (v + 1) / 2 : v; /* bit 9: box-filtered to half size */
}

/* --- state --- */

static DkBlendFactor blend_factor(unsigned f, bool src)
{
    switch (f) {
    case 0: return DkBlendFactor_Zero;
    case 1: return DkBlendFactor_One;
    case 2: return src ? DkBlendFactor_DstColor : DkBlendFactor_SrcColor;
    case 3: return src ? DkBlendFactor_InvDstColor : DkBlendFactor_InvSrcColor;
    case 4: return DkBlendFactor_SrcAlpha;
    case 5: return DkBlendFactor_InvSrcAlpha;
    case 6: return DkBlendFactor_DstAlpha;
    default: return DkBlendFactor_InvDstAlpha;
    }
}

static void bind_raster(DkCmdBuf cmd, const fzgx_fr_raster *r)
{
    static const DkFace culls[4] = {DkFace_None, DkFace_Back, DkFace_Front, DkFace_FrontAndBack};
    DkRasterizerState rs;
    dkRasterizerStateDefaults(&rs);
    unsigned cull = r->cull & 3u;
    if (g.cull_override == 1) cull = 0;
    else if (g.cull_override == 2 && (cull == 1 || cull == 2)) cull ^= 3u;
    rs.cullMode = culls[cull];
    /* GX's front faces are clockwise on screen; with NDC +1 at the top (as GX's NDC) deko3d's CW
     * is the same orientation (GX self-test on Ryujinx: CW kept, CCW culled) */
    rs.frontFace = DkFrontFace_CW;
    dkCmdBufBindRasterizerState(cmd, &rs);

    DkDepthStencilState ds;
    dkDepthStencilStateDefaults(&ds);
    ds.depthTestEnable = r->z_test;
    ds.depthWriteEnable = r->z_test && r->z_write && !(g.ab_on && g.ab_mode == 2);
    ds.depthCompareOp = (DkCompareOp)(r->z_func + 1);
    dkCmdBufBindDepthStencilState(cmd, &ds);

    DkColorState cs;
    dkColorStateDefaults(&cs);
    cs.blendEnableMask = (r->blend || r->subtract) && !(g.ab_on && g.ab_mode == 1) ? 1 : 0;
    cs.logicOp = (!r->blend && r->logic) ? (DkLogicOp)r->logic_op : DkLogicOp_Copy;
    dkCmdBufBindColorState(cmd, &cs);
    DkColorWriteState cw;
    dkColorWriteStateDefaults(&cw);
    dkColorWriteStateSetMask(&cw, 0, g.ab_on && g.ab_mode == 3 ? 0 : (r->color_write ? DkColorMask_R | DkColorMask_G | DkColorMask_B : 0) |
                                     (r->alpha_write ? DkColorMask_A : 0));
    dkCmdBufBindColorWriteState(cmd, &cw);
    DkBlendState bs;
    dkBlendStateDefaults(&bs);
    if (r->subtract) {
        bs.colorBlendOp = bs.alphaBlendOp = DkBlendOp_RevSub;
        bs.srcColorBlendFactor = bs.dstColorBlendFactor = DkBlendFactor_One;
        bs.srcAlphaBlendFactor = bs.dstAlphaBlendFactor = DkBlendFactor_One;
    } else {
        bs.colorBlendOp = bs.alphaBlendOp = DkBlendOp_Add;
        bs.srcColorBlendFactor = bs.srcAlphaBlendFactor = blend_factor(r->src_factor, true);
        bs.dstColorBlendFactor = bs.dstAlphaBlendFactor = blend_factor(r->dst_factor, false);
    }
    dkCmdBufBindBlendStates(cmd, 0, &bs, 1);

    DkViewport vp = {r->vp_x * EFB_SCALE, r->vp_y * EFB_SCALE, r->vp_w * EFB_SCALE, r->vp_h * EFB_SCALE,
                     r->vp_near, r->vp_far};
    dkCmdBufSetViewports(cmd, 0, &vp, 1);
    DkScissor sc = {(uint32_t)r->sc_x * EFB_SCALE, (uint32_t)r->sc_y * EFB_SCALE, (uint32_t)r->sc_w * EFB_SCALE,
                    (uint32_t)r->sc_h * EFB_SCALE};
    if (g.scissor_div > 1 && g.scissor_on) sc.width /= g.scissor_div;
    dkCmdBufSetScissors(cmd, 0, &sc, 1);
}

/* vsh, fsh: the state's XF vertex and TEV fragment shaders, unless a debug mode replaces them. */
static void bind_shaders(DkCmdBuf cmd, unsigned debug, const DkShader *vsh, const DkShader *fsh)
{
    const DkShader *shaders[2] = {(debug & (FZGX_DK_DEBUG_VERTEX | FZGX_DK_DEBUG_UBO)) ? &g.dbg_vsh : vsh,
                                  (debug & FZGX_DK_DEBUG_TEX)      ? &g.dbg_tex_fsh
                                  : (debug & FZGX_DK_DEBUG_UBO)    ? &g.dbg_ubo_fsh
                                  : (debug & FZGX_DK_DEBUG_FRAGMENT) ? &g.dbg_fsh
                                                                     : fsh};
    dkCmdBufBindShaders(cmd, DkStageFlag_GraphicsMask, shaders, 2);
}

static void bind_fixed(DkCmdBuf cmd, unsigned debug)
{
    bind_shaders(cmd, debug, &g.vsh, &g.fsh);
    static DkVtxAttribState attribs[15];
    attribs[0] = (DkVtxAttribState){0, 0, offsetof(fzgx_xf_vertex, pos), DkVtxAttribSize_3x32, DkVtxAttribType_Float, 0};
    attribs[1] = (DkVtxAttribState){0, 0, offsetof(fzgx_xf_vertex, nrm), DkVtxAttribSize_3x32, DkVtxAttribType_Float, 0};
    attribs[2] = (DkVtxAttribState){0, 0, offsetof(fzgx_xf_vertex, clr), DkVtxAttribSize_4x8, DkVtxAttribType_Unorm, 0};
    attribs[3] = (DkVtxAttribState){0, 0, offsetof(fzgx_xf_vertex, clr) + 4, DkVtxAttribSize_4x8, DkVtxAttribType_Unorm, 0};
    for (int t = 0; t < 8; t++)
        attribs[4 + t] = (DkVtxAttribState){0, 0, (uint32_t)(offsetof(fzgx_xf_vertex, tex) + 8 * t),
                                            DkVtxAttribSize_2x32, DkVtxAttribType_Float, 0};
    attribs[12] = (DkVtxAttribState){0, 0, offsetof(fzgx_xf_vertex, idx), DkVtxAttribSize_3x32, DkVtxAttribType_Uint, 0};
    attribs[13] = (DkVtxAttribState){0, 0, offsetof(fzgx_xf_vertex, bnm), DkVtxAttribSize_3x32, DkVtxAttribType_Float, 0};
    attribs[14] = (DkVtxAttribState){0, 0, offsetof(fzgx_xf_vertex, tan), DkVtxAttribSize_3x32, DkVtxAttribType_Float, 0};
    dkCmdBufBindVtxAttribState(cmd, attribs, 15);
    DkVtxBufferState vb = {sizeof(fzgx_xf_vertex), 0};
    dkCmdBufBindVtxBufferState(cmd, &vb, 1);
    DkGpuAddr desc = dkMemBlockGetGpuAddr(g.data_mem) + g.desc_off;
    dkCmdBufBindImageDescriptorSet(cmd, desc, MAX_TEX);
    dkCmdBufBindSamplerDescriptorSet(cmd, desc + MAX_TEX * sizeof(DkImageDescriptor), MAX_TEX + SAMPLER_KEYS);
}

static void bind_efb(DkCmdBuf cmd)
{
    DkImageView color, depth;
    dkImageViewDefaults(&color, &g.efb);
    dkImageViewDefaults(&depth, &g.depth);
    dkCmdBufBindRenderTarget(cmd, &color, &depth);
}

/* --- frames --- */

/* step 1 writes the 1280x720 image, step 4 every fourth pixel of every fourth row (320x180). */
static void write_ppm(const char *path, int step)
{
    FILE *f = fopen(path, "wb");
    if (!f) {
        logf_("gx_dk: cannot write %s", path);
        return;
    }
    const uint8_t *p = (const uint8_t *)dkMemBlockGetCpuAddr(g.data_mem) + g.readback_off;
    const int w = SCREEN_W / step, h = SCREEN_H / step;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    uint8_t row[SCREEN_W * 3];
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) memcpy(row + 3 * x, p + ((size_t)y * step * SCREEN_W + (size_t)x * step) * 4, 3);
        fwrite(row, 1, (size_t)w * 3, f);
    }
    fclose(f);
    /* what the picture holds, for a log read without the image: the mean colour of the middle half, and the share of
     * near-black pixels over the whole image */
    uint64_t sum[3] = {0, 0, 0}, n = 0, dark = 0, total = 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const uint8_t *px = p + ((size_t)y * step * SCREEN_W + (size_t)x * step) * 4;
            total++;
            if (px[0] < 8 && px[1] < 8 && px[2] < 8) dark++;
            if (x >= w / 4 && x < w * 3 / 4 && y >= h / 4 && y < h * 3 / 4) {
                sum[0] += px[0];
                sum[1] += px[1];
                sum[2] += px[2];
                n++;
            }
        }
    logf_("gx_dk: frame %u captured to %s: middle mean RGB %u %u %u, %u%% of the pixels below 8", g.frames, path,
          n ? (unsigned)(sum[0] / n) : 0, n ? (unsigned)(sum[1] / n) : 0, n ? (unsigned)(sum[2] / n) : 0,
          total ? (unsigned)(dark * 100 / total) : 0);
}

/* Outside g: fzgx_dk_start wipes g, and the launcher sets this once the game is up. */
static volatile int s_show_fps;
/* The quit countdown of the launcher (Minus held): milliseconds left and the whole delay, left < 0 when no hold is running. */
static volatile int s_quit_left_ms = -1, s_quit_total_ms = 1;
static volatile unsigned s_pilot_ports; /* the CPU pilot's label: ports the computer drives */

/* 5x7 glyphs of the overlays (rate counter, quit countdown, CPU pilot): the digits, then F, P, S, Q, U, I, T, N, C, L, O
 * (rows top to bottom, bit 4 on the left). */
static const uint8_t FPS_FONT[21][7] = {
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E},
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D},
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11},
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
};

/* The glyph of a character (the digits, F, P, S, Q, U, I, T, N, C, L, O), or -1: a space or anything else draws nothing. */
static int glyph_of(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    static const char LETTERS[] = "FPSQUITNCLO";
    for (int i = 0; LETTERS[i]; i++)
        if (LETTERS[i] == c) return 10 + i;
    return -1;
}

/* A rectangle of the screen image in one colour: a clear inside a scissor. */
static void fill_rect(DkCmdBuf cmd, uint32_t x, uint32_t y, uint32_t w, uint32_t h, float r, float gr, float b)
{
    DkScissor sc = {x, y, w, h};
    dkCmdBufSetScissors(cmd, 0, &sc, 1);
    dkCmdBufClearColorFloat(cmd, 0, DkColorMask_RGBA, r, gr, b, 1.0f);
}

/* A text line in white at (x0, y0), each font pixel S screen pixels square; the glyph cell is 6 pixels wide. */
static void draw_text(DkCmdBuf cmd, uint32_t x0, uint32_t y0, uint32_t S, const char *text)
{
    for (int i = 0; text[i]; i++) {
        int glyph = glyph_of(text[i]);
        if (glyph < 0) continue;
        for (uint32_t row = 0; row < 7; row++)
            for (uint32_t col = 0; col < 5; col++)
                if (FPS_FONT[glyph][row] >> (4 - col) & 1u)
                    fill_rect(cmd, x0 + (uint32_t)i * 6 * S + col * S, y0 + row * S, S, S, 1.0f, 1.0f, 1.0f);
    }
}

/* The presented frames per second over the last half second, updated at each display copy. */
static void fps_tick(void)
{
    uint64_t now = armGetSystemTick();
    if (!g.fps_t0) g.fps_t0 = now;
    g.fps_n++;
    uint64_t ns = armTicksToNs(now - g.fps_t0);
    if (ns >= 500000000ull) {
        g.fps_value = (unsigned)((g.fps_n * 1000000000ull + ns / 2) / ns);
        g.fps_n = 0;
        g.fps_t0 = now;
    }
}

/* "NN FPS" in the top right corner of the screen image, on a black box: drawn after the blit, so it
 * is on the picture the player sees (and in captures) and never in the game's own EFB. */
static void fps_overlay(DkCmdBuf cmd)
{
    fps_tick();
    if (!s_show_fps || !g.fps_value) return;
    char text[16];
    int len = snprintf(text, sizeof text, "%u FPS", g.fps_value);
    const uint32_t S = 3, advance = 6 * S, pad = 6;
    uint32_t width = (uint32_t)len * advance - S;
    uint32_t x0 = SCREEN_W - 16 - width, y0 = 14;
    dkCmdBufBarrier(cmd, DkBarrier_Full, 0); /* the blit (2D engine), then the clears (3D engine) */
    fill_rect(cmd, x0 - pad, y0 - pad, width + 2 * pad, 7 * S + 2 * pad, 0.0f, 0.0f, 0.0f);
    draw_text(cmd, x0, y0, S, text);
    DkScissor full = {0, 0, SCREEN_W, SCREEN_H};
    dkCmdBufSetScissors(cmd, 0, &full, 1);
}

/* "QUIT IN N" with a bar that fills while Minus is held, in the middle of the screen image: the player sees at once
 * that the hold has begun and how long is left; letting go removes it. Drawn like the rate counter, after the blit. */
static void quit_overlay(DkCmdBuf cmd)
{
    int left = s_quit_left_ms, total = s_quit_total_ms;
    if (left < 0 || total <= 0) return;
    if (left > total) left = total;
    char text[16];
    snprintf(text, sizeof text, "QUIT IN %d", (left + 999) / 1000);
    const uint32_t S = 5, pad = 18, edge = 3, bar_h = 14, gap = 14;
    uint32_t tw = (uint32_t)strlen(text) * 6 * S - S;
    uint32_t bw = tw + 2 * pad;
    uint32_t bx = (SCREEN_W - bw) / 2, by_text = SCREEN_H * 2 / 5;
    uint32_t box_x = bx - edge, box_y = by_text - pad - edge, box_w = bw + 2 * edge;
    uint32_t box_h = 7 * S + gap + bar_h + 2 * pad + 2 * edge;
    dkCmdBufBarrier(cmd, DkBarrier_Full, 0);
    fill_rect(cmd, box_x, box_y, box_w, box_h, 1.0f, 1.0f, 1.0f);
    fill_rect(cmd, bx, box_y + edge, bw, box_h - 2 * edge, 0.0f, 0.0f, 0.0f);
    draw_text(cmd, bx + pad, by_text, S, text);
    uint32_t bar_y = by_text + 7 * S + gap;
    uint32_t done = (uint32_t)((uint64_t)tw * (uint32_t)(total - left) / (uint32_t)total);
    fill_rect(cmd, bx + pad, bar_y, tw, bar_h, 0.25f, 0.25f, 0.25f);
    if (done) fill_rect(cmd, bx + pad, bar_y, done, bar_h, 1.0f, 0.55f, 0.1f);
    DkScissor full = {0, 0, SCREEN_W, SCREEN_H};
    dkCmdBufSetScissors(cmd, 0, &full, 1);
}

/* "CPU PILOT" in the top left corner of the screen image while the computer drives a player's machine; with more
 * than player 1 alone, the players' numbers follow. */
static void pilot_overlay(DkCmdBuf cmd)
{
    const unsigned ports = s_pilot_ports;
    if (!ports) return;
    char text[32] = "CPU PILOT";
    size_t len = strlen(text);
    for (int port = 0; ports != 1u && port < 4; port++)
        if (ports >> port & 1u) len += (size_t)snprintf(text + len, sizeof text - len, " P%d", port + 1);
    const uint32_t S = 3, pad = 6, x0 = 16, y0 = 14;
    dkCmdBufBarrier(cmd, DkBarrier_Full, 0);
    fill_rect(cmd, x0 - pad, y0 - pad, (uint32_t)len * 6 * S - S + 2 * pad, 7 * S + 2 * pad, 0.0f, 0.0f, 0.0f);
    draw_text(cmd, x0, y0, S, text);
    DkScissor full = {0, 0, SCREEN_W, SCREEN_H};
    dkCmdBufSetScissors(cmd, 0, &full, 1);
}

static void display_copy(DkCmdBuf cmd, const fzgx_fr_copy *k, int screen, bool capture)
{
    dkCmdBufBarrier(cmd, DkBarrier_Fragments, 0);
    DkImageView dst;
    dkImageViewDefaults(&dst, &g.screen[screen]);
    dkCmdBufBindRenderTarget(cmd, &dst, NULL);
    DkScissor full = {0, 0, SCREEN_W, SCREEN_H};
    dkCmdBufSetScissors(cmd, 0, &full, 1);
    dkCmdBufClearColorFloat(cmd, 0, DkColorMask_RGBA, 0.0f, 0.0f, 0.0f, 1.0f);
    dkCmdBufBarrier(cmd, DkBarrier_Fragments, 0);

    /* the copied rectangle, 4:3 and centred, or the whole screen (16:9, or the 4:3 picture stretched) */
    uint32_t h = SCREEN_H, w = g.wide != FZGX_DK_ASPECT_4_3 ? SCREEN_W : SCREEN_H * 4 / 3;
    DkImageView src;
    dkImageViewDefaults(&src, &g.efb);
    DkImageRect sr = {(uint32_t)k->x * EFB_SCALE, (uint32_t)k->y * EFB_SCALE, 0, (uint32_t)k->w * EFB_SCALE,
                      (uint32_t)k->h * EFB_SCALE, 1};
    DkImageRect dr = {(SCREEN_W - w) / 2, 0, 0, w, h, 1};
    dkCmdBufBlitImage(cmd, &src, &sr, &dst, &dr, DkBlitFlag_FilterLinear, 0);
    fps_overlay(cmd);
    pilot_overlay(cmd);
    quit_overlay(cmd);
    if (capture) {
        dkCmdBufBarrier(cmd, DkBarrier_Full, 0);
        DkImageRect all = {0, 0, 0, SCREEN_W, SCREEN_H, 1};
        DkCopyBuf rb = {dkMemBlockGetGpuAddr(g.data_mem) + g.readback_off, 0, 0};
        dkCmdBufCopyImageToBuffer(cmd, &dst, &all, &rb, 0);
    }
    dkCmdBufBarrier(cmd, DkBarrier_Full, 0);
    bind_efb(cmd);
}

/* EFB rectangle into the copy's image (copy_target allocated it before the frame started),
 * through the copy pass: copy.vert covers the image, copy.frag reads the EFB (2x2 averaged when
 * the copy halves) and converts each pixel to what the copy's format reads back as
 * (gx_copy_core.inc); a depth copy (PE pixel format 3) reads the depth buffer instead. The pass's
 * uniforms go to ucpu / ugpu. Each new control word is logged once. */
static void texture_copy(DkCmdBuf cmd, const fzgx_fr_copy *k, uint8_t *ucpu, DkGpuAddr ugpu)
{
    unsigned w = copy_size(k->w, k->control), h = copy_size(k->h, k->control);
    unsigned id = 0;
    id = find_copy(k->dest, w, h);
    if (id) g.copy_key[id - COPY_BASE].copy_frame = g.cur_frame;
    bool seen = false;
    for (unsigned i = 0; i < g.nlogged_copy_controls; i++) seen |= g.logged_copy_controls[i] == k->control;
    if (!seen && g.nlogged_copy_controls < 8) {
        g.logged_copy_controls[g.nlogged_copy_controls++] = k->control;
        logf_("gx_dk: texture copy %ux%u at %u,%u to 0x%08x, control 0x%06x, pixel format %u%s", k->w, k->h, k->x,
              k->y, (unsigned)k->dest, (unsigned)k->control, k->pe_format, id ? "" : " (no image)");
    }
    if (!id) return;
    const int32_t u[4] = {k->x * EFB_SCALE, k->y * EFB_SCALE, (int32_t)(k->control & 0xFFFFFFu), k->pe_format};
    memcpy(ucpu, u, sizeof u);
    dkCmdBufBarrier(cmd, DkBarrier_Fragments, DkInvalidateFlags_Image); /* the EFB's draws, then sampled */
    DkImageView dst;
    dkImageViewDefaults(&dst, &g.tex_img[id]);
    dkCmdBufBindRenderTarget(cmd, &dst, NULL);
    DkViewport vp = {0.0f, 0.0f, (float)(w * EFB_SCALE), (float)(h * EFB_SCALE), 0.0f, 1.0f};
    dkCmdBufSetViewports(cmd, 0, &vp, 1);
    DkScissor sc = {0, 0, w * EFB_SCALE, h * EFB_SCALE};
    dkCmdBufSetScissors(cmd, 0, &sc, 1);
    DkRasterizerState rs;
    dkRasterizerStateDefaults(&rs);
    rs.cullMode = DkFace_None;
    dkCmdBufBindRasterizerState(cmd, &rs);
    DkDepthStencilState ds;
    dkDepthStencilStateDefaults(&ds);
    ds.depthTestEnable = false;
    ds.depthWriteEnable = false;
    dkCmdBufBindDepthStencilState(cmd, &ds);
    DkColorState cs;
    dkColorStateDefaults(&cs);
    dkCmdBufBindColorState(cmd, &cs);
    DkColorWriteState cw;
    dkColorWriteStateDefaults(&cw);
    dkCmdBufBindColorWriteState(cmd, &cw);
    const DkShader *shaders[2] = {&g.copy_vsh, &g.copy_fsh};
    dkCmdBufBindShaders(cmd, DkStageFlag_GraphicsMask, shaders, 2);
    dkCmdBufBindUniformBuffer(cmd, DkStage_Fragment, 0, ugpu, COPY_UBO_SIZE);
    const DkResHandle th[2] = {dkMakeTextureHandle(EFB_DESC, EFB_DESC), dkMakeTextureHandle(DEPTH_DESC, DEPTH_DESC)};
    dkCmdBufBindTextures(cmd, DkStage_Fragment, 0, th, 2);
    dkCmdBufDraw(cmd, DkPrimitive_Triangles, 3, 1, 0, 0);
    dkCmdBufBarrier(cmd, DkBarrier_Fragments, DkInvalidateFlags_Image); /* the image, then sampled */
    bind_efb(cmd);
}

static void clear_efb(DkCmdBuf cmd, const fzgx_fr_copy *k)
{
    DkScissor sc = {(uint32_t)k->x * EFB_SCALE, (uint32_t)k->y * EFB_SCALE, (uint32_t)k->w * EFB_SCALE,
                    (uint32_t)k->h * EFB_SCALE};
    dkCmdBufSetScissors(cmd, 0, &sc, 1);
    /* A wrong clear colour fills the screen behind everything: log each change (the first 64). */
    static uint32_t last_rgba = 0xFFFFFFFFu;
    static unsigned logged;
    uint32_t rgba = (uint32_t)k->clear_rgba[0] << 24 | (uint32_t)k->clear_rgba[1] << 16 |
                    (uint32_t)k->clear_rgba[2] << 8 | k->clear_rgba[3];
    if (rgba != last_rgba && logged < 64) {
        logged++;
        logf_("gx_dk: frame %u: EFB clear colour now %02x %02x %02x %02x (RGBA)", g.frames, k->clear_rgba[0],
              k->clear_rgba[1], k->clear_rgba[2], k->clear_rgba[3]);
    }
    last_rgba = rgba;
    dkCmdBufClearColorFloat(cmd, 0, DkColorMask_RGBA, k->clear_rgba[0] / 255.0f, k->clear_rgba[1] / 255.0f,
                            k->clear_rgba[2] / 255.0f, k->clear_rgba[3] / 255.0f);
    dkCmdBufClearDepthStencil(cmd, true, (float)k->clear_z / 16777215.0f, 0xFF, 0);
}

static float word_f(uint32_t w)
{
    float v;
    memcpy(&v, &w, sizeof v);
    return v;
}

/* A texture a traced draw reads, decoded as the renderer does and written beside the captures as
 * tex_<address>_f<format>_<w>x<h>.ppm (alpha is dropped; I4/I8/IA formats show their intensity), once per image. */
static void trace_dump_texture(const fzgx_fr_texture *t)
{
    static uint32_t seen[64];
    static unsigned nseen;
    if (!g.capture_dir[0] || t->tlut_entries || t->width > 1024 || t->height > 1024) return;
    for (unsigned i = 0; i < nseen; i++)
        if (seen[i] == t->address) return;
    if (nseen < 64) seen[nseen++] = t->address;
    size_t size = fzgx_tex_size(t->format, t->width, t->height);
    const uint8_t *src = size ? resolve_readable(t->address, size) : NULL;
    uint8_t *rgba = src ? malloc((size_t)t->width * t->height * 4) : NULL;
    if (!rgba) return;
    if (fzgx_tex_decode(rgba, src, t->format, t->width, t->height, NULL, 0) == 0) {
        char path[260];
        snprintf(path, sizeof path, "%s/tex_%08x_f%u_%ux%u.ppm", g.capture_dir, (unsigned)t->address, t->format, t->width,
                 t->height);
        FILE *f = fopen(path, "wb");
        if (f) {
            fprintf(f, "P6\n%u %u\n255\n", t->width, t->height);
            for (size_t i = 0; i < (size_t)t->width * t->height; i++) fwrite(rgba + i * 4, 1, 3, f);
            fclose(f);
        }
    }
    free(rgba);
}

/* A large draw's second line: what decides how its pixels come out, for finding a rendering fault from a log. The
 * texture maps it reads (format, size, wrap), the TEV stage count with each stage's colour and alpha combiner and
 * order words, the texture generators' XF words, and the first vertices as the decoder packed them (position,
 * colour 0, texture coordinate 0). */
#define TRACE_DETAIL_MIN 200u

/* The lighting a lit draw runs with (colour channel 0 control, ambient and material colours, the lights it enables as
 * the XF memory holds them), the normal matrix of its first vertex, and the diffuse term the port gets for the
 * first vertices with the light's position and with its direction: what to compare with the game's values. */
static void trace_lighting(const fzgx_frame *f, const fzgx_fr_cmd *k, const fzgx_fr_state *st, unsigned frame_no, size_t c)
{
    const uint32_t *w = f->xf[st->xf].w;
    const uint32_t ctrl = w[736 + 0x0E];
    if (!(ctrl >> 1 & 1u)) return;   /* channel 0 not lit */
    const unsigned mask = (ctrl >> 2 & 15u) | (ctrl >> 11 & 15u) << 4;
    logf_("trace %u: %zu   light chan0 ctrl %05x (matsrc %u, light %u, mask %02x, ambsrc %u, diff %u, attn %u/%u) ncolors %u amb0 %08x mat0 %08x chan1 ctrl %05x alpha0 %05x",
          frame_no, c, (unsigned)ctrl, ctrl & 1u, ctrl >> 1 & 1u, mask, ctrl >> 6 & 1u, ctrl >> 7 & 3u, ctrl >> 9 & 1u,
          ctrl >> 10 & 1u, (unsigned)(w[736 + 0x09] & 3u), (unsigned)w[736 + 0x0A], (unsigned)w[736 + 0x0C],
          (unsigned)w[736 + 0x0F], (unsigned)w[736 + 0x10]);
    for (unsigned i = 0; i < 8; i++) {
        if (!(mask >> i & 1u)) continue;
        const uint32_t *l = &w[608 + 16 * i];
        logf_("trace %u: %zu   light%u color %08x cos %g %g %g dist %g %g %g pos %g %g %g dir %g %g %g", frame_no, c, i,
              (unsigned)l[3], word_f(l[4]), word_f(l[5]), word_f(l[6]), word_f(l[7]), word_f(l[8]), word_f(l[9]),
              word_f(l[10]), word_f(l[11]), word_f(l[12]), word_f(l[13]), word_f(l[14]), word_f(l[15]));
    }
    const fzgx_xf_vertex *v0 = &f->v[f->idx[k->first]];
    const unsigned pn = v0->idx[0] & 255u;
    const uint32_t *nm = &w[256 + (pn & 31u) * 3u];
    logf_("trace %u: %zu   normal matrix (position matrix %u) %g %g %g / %g %g %g / %g %g %g", frame_no, c, pn, word_f(nm[0]),
          word_f(nm[1]), word_f(nm[2]), word_f(nm[3]), word_f(nm[4]), word_f(nm[5]), word_f(nm[6]), word_f(nm[7]),
          word_f(nm[8]));
    for (unsigned i = 0; i < 4 && i < k->count; i++) {
        const fzgx_xf_vertex *v = &f->v[f->idx[k->first + i]];
        const uint32_t *pm = &w[(v->idx[0] & 255u) * 4u];
        float vp[3], n[3];
        for (int r = 0; r < 3; r++) {
            vp[r] = word_f(pm[r * 4]) * v->pos[0] + word_f(pm[r * 4 + 1]) * v->pos[1] + word_f(pm[r * 4 + 2]) * v->pos[2] +
                    word_f(pm[r * 4 + 3]);
            n[r] = word_f(nm[r * 3]) * v->nrm[0] + word_f(nm[r * 3 + 1]) * v->nrm[1] + word_f(nm[r * 3 + 2]) * v->nrm[2];
        }
        const float nl = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        char dots[160];
        int len = snprintf(dots, sizeof dots, "n %g %g %g (|n| %g) view %g %g %g clr0 %02x%02x%02x%02x", n[0], n[1], n[2], nl,
                           vp[0], vp[1], vp[2], v->clr[0][0], v->clr[0][1], v->clr[0][2], v->clr[0][3]);
        for (unsigned l = 0; l < 8 && len < (int)sizeof dots - 50; l++) {
            if (!(mask >> l & 1u)) continue;
            const uint32_t *lw = &w[608 + 16 * l];
            float d[3] = {word_f(lw[10]) - vp[0], word_f(lw[11]) - vp[1], word_f(lw[12]) - vp[2]};
            float dl = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            float dn = sqrtf(word_f(lw[13]) * word_f(lw[13]) + word_f(lw[14]) * word_f(lw[14]) + word_f(lw[15]) * word_f(lw[15]));
            float dp = dl > 0 ? (n[0] * d[0] + n[1] * d[1] + n[2] * d[2]) / dl : 0;
            float dd = dn > 0 ? -(n[0] * word_f(lw[13]) + n[1] * word_f(lw[14]) + n[2] * word_f(lw[15])) / dn : 0;
            len += snprintf(dots + len, sizeof dots - (size_t)len, " L%u:pos%.2f/dir%.2f", l, dp, dd);
        }
        logf_("trace %u: %zu   lv%u %s", frame_no, c, i, dots);
    }
}

static void trace_detail(const fzgx_frame *f, const fzgx_fr_cmd *k, const fzgx_fr_state *st, unsigned frame_no,
                         size_t c)
{
    const uint32_t *cfg = st->tev.cfg, *w = f->xf[st->xf].w;
    unsigned ntev = ((cfg[0] >> 10) & 15u) + 1, ntexgen = cfg[0] & 15u, ncolors = (cfg[0] >> 4) & 31u;
    char buf[640];
    int n = snprintf(buf, sizeof buf, "tevs%u texgens%u colors%u maps0x%x", ntev, ntexgen, ncolors, (unsigned)st->tex_used);
    for (unsigned m = 0; m < 8 && n < (int)sizeof buf - 60; m++) {
        if (!(st->tex_used >> m & 1u)) continue;
        const fzgx_fr_texture *t = &st->tex[m];
        trace_dump_texture(t);
        n += snprintf(buf + n, sizeof buf - (size_t)n, " map%u=f%u,%ux%u,w%u%u,mip%u@%08x", m, t->format, t->width, t->height,
                      t->wrap_s, t->wrap_t, t->min_filter, (unsigned)t->address);
    }
    logf_("trace %u: %zu detail %s", frame_no, c, buf);
    logf_("trace %u: %zu   regs prev %d,%d,%d,%d c0 %d,%d,%d,%d c1 %d,%d,%d,%d c2 %d,%d,%d,%d konst %d,%d,%d,%d / %d,%d,%d,%d", frame_no, c,
          st->tev.reg[0][0], st->tev.reg[0][1], st->tev.reg[0][2], st->tev.reg[0][3], st->tev.reg[1][0], st->tev.reg[1][1],
          st->tev.reg[1][2], st->tev.reg[1][3], st->tev.reg[2][0], st->tev.reg[2][1], st->tev.reg[2][2], st->tev.reg[2][3],
          st->tev.reg[3][0], st->tev.reg[3][1], st->tev.reg[3][2], st->tev.reg[3][3], st->tev.konst[0][0],
          st->tev.konst[0][1], st->tev.konst[0][2], st->tev.konst[0][3], st->tev.konst[1][0], st->tev.konst[1][1],
          st->tev.konst[1][2], st->tev.konst[1][3]);
    for (unsigned i = 0; i < ntev && i < 16; i++)
        logf_("trace %u: %zu   tev%u color %06x alpha %06x order %03x", frame_no, c, i, (unsigned)(cfg[1 + i] & 0xFFFFFFu),
              (unsigned)(cfg[17 + i] & 0xFFFFFFu), (unsigned)((cfg[33 + i / 2] >> (i & 1u ? 12 : 0)) & 0xFFFu));
    for (unsigned i = 0; i < ntexgen && i < 8; i++) {
        const fzgx_xf_vertex *v0 = &f->v[f->idx[k->first]];
        unsigned mi = i < 3 ? v0->idx[0] >> (8 * (i + 1)) : i < 7 ? v0->idx[1] >> (8 * (i - 3)) : v0->idx[2];
        mi &= 255u;
        const uint32_t *row = &w[mi * 4];
        logf_("trace %u: %zu   texgen%u matrix %u rows %g %g %g %g / %g %g %g %g / %g %g %g %g", frame_no, c, i, mi,
              word_f(row[0]), word_f(row[1]), word_f(row[2]), word_f(row[3]), word_f(row[4]), word_f(row[5]),
              word_f(row[6]), word_f(row[7]), word_f(row[8]), word_f(row[9]), word_f(row[10]), word_f(row[11]));
    }
    for (unsigned i = 0; i < ntexgen && i < 8; i++) logf_("trace %u: %zu   texgen%u xf %06x dual %06x", frame_no, c, i, (unsigned)(w[736 + 0x40 + i] & 0xFFFFFFu), (unsigned)(w[736 + 0x50 + i] & 0xFFFFFFu));
    {
        /* A model matrix with a negative determinant mirrors the model and turns its triangles' winding round: which
         * of the two faces a cull mode keeps then depends on it. */
        const fzgx_xf_vertex *v0 = &f->v[f->idx[k->first]];
        const uint32_t *pm = &w[(v0->idx[0] & 255u) * 4u];
        float m[3][3];
        for (int r = 0; r < 3; r++)
            for (int q = 0; q < 3; q++) m[r][q] = word_f(pm[r * 4 + q]);
        const float det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
                          m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
        logf_("trace %u: %zu   position matrix %u determinant %g, cull hw %u", frame_no, c, (unsigned)(v0->idx[0] & 255u),
              det, (unsigned)st->raster.cull);
    }
    for (unsigned i = 0; i < 4 && i < k->count; i++) {
        const fzgx_xf_vertex *v = &f->v[f->idx[k->first + i]];
        logf_("trace %u: %zu   v%u pos %g %g %g clr %02x%02x%02x%02x uv0 %g %g uv1 %g %g uv2 %g %g mtx idx %08x %08x %08x", frame_no, c, i, v->pos[0], v->pos[1],
              v->pos[2], v->clr[0][0], v->clr[0][1], v->clr[0][2], v->clr[0][3], v->tex[0][0], v->tex[0][1],
              v->tex[1][0], v->tex[1][1], v->tex[2][0], v->tex[2][1], (unsigned)v->idx[0], (unsigned)v->idx[1],
              (unsigned)v->idx[2]);
    }
    trace_lighting(f, k, st, frame_no, c);
}

/* One line per command of a traced frame: a draw's raster state, TEV key, first texture, and
 * where its first vertex lands (NDC x, y and window depth, from the XF words on the CPU). */
static void trace_cmd(const fzgx_frame *f, size_t c, unsigned frame_no)
{
    const fzgx_fr_cmd *k = &f->c[c];
    if (k->type == FZGX_FR_COPY) {
        const fzgx_fr_copy *y = &k->copy;
        logf_("trace %u: %zu copy %ux%u at %u,%u to 0x%08x control 0x%06x%s%s", frame_no, c, y->w, y->h, y->x, y->y,
              (unsigned)y->dest, (unsigned)y->control, y->display ? " display" : "", y->clear ? " clear" : "");
        return;
    }
    const fzgx_fr_state *st = &f->s[k->state];
    const fzgx_fr_raster *r = &st->raster;
    const uint32_t *w = f->xf[st->xf].w;
    float ndc_x = 0, ndc_y = 0, z = 0;
    if (k->count && k->first < f->ni) {
        const fzgx_xf_vertex *v = &f->v[f->idx[k->first]];
        unsigned m = (v->idx[0] & 255u) * 4u;
        float e[3];
        for (unsigned row = 0; row < 3; row++) {
            unsigned a = (m + row * 4) & 255u;
            e[row] = word_f(w[a]) * v->pos[0] + word_f(w[(a + 1) & 255u]) * v->pos[1] +
                     word_f(w[(a + 2) & 255u]) * v->pos[2] + word_f(w[(a + 3) & 255u]);
        }
        float p[6];
        for (int i = 0; i < 6; i++) p[i] = word_f(w[736 + 0x20 + i]);
        float px, py, pz, pw;
        if (w[736 + 0x26] == 0) {
            px = p[0] * e[0] + p[1] * e[2];
            py = p[2] * e[1] + p[3] * e[2];
            pz = p[4] * e[2] + p[5];
            pw = -e[2];
        } else {
            px = p[0] * e[0] + p[1];
            py = p[2] * e[1] + p[3];
            pz = p[4] * e[2] + p[5];
            pw = 1.0f;
        }
        if (pw != 0.0f) {
            ndc_x = px / pw;
            ndc_y = py / pw;
            z = (pz + pw) / pw; /* GX NDC z -1..0, as the vertex shader maps it to 0..1 */
        }
    }
    uint32_t key[FZGX_TEV_CFG_WORDS];
    fzgx_tev_spec_key(&st->tev, key);
    const fzgx_fr_texture *t = &st->tex[0];
    logf_("trace %u: %zu %s n%u st%u z%u/%u/%u cu%u cw%u aw%u bl%u %u>%u%s ac%06x proj%u vp%.0f,%.0f,%.0fx%.0f "
          "sc%d,%d,%dx%d ndc%.2f,%.2f z%.3f tev%016llx tex%x:%08x %ux%u f%u",
          frame_no, c, k->type == FZGX_FR_DRAW ? "tri" : k->type == FZGX_FR_LINES ? "line" : "pt", k->count,
          k->state, r->z_test, r->z_func, r->z_write, r->cull, r->color_write, r->alpha_write, r->blend, r->src_factor,
          r->dst_factor, r->subtract ? " sub" : "", (unsigned)(st->tev.cfg[49] & 0xFFFFFFu), (unsigned)w[736 + 0x26],
          r->vp_x, r->vp_y, r->vp_w, r->vp_h, r->sc_x, r->sc_y, r->sc_w, r->sc_h, ndc_x, ndc_y, z,
          (unsigned long long)fzgx_tev_spec_hash(key), st->tex_used, (unsigned)t->address, t->width, t->height,
          t->format);
    if (k->type == FZGX_FR_DRAW && k->count >= TRACE_DETAIL_MIN) trace_detail(f, k, st, frame_no, c);
}

/* The frame's vertices are copied into GPU-visible memory by a helper thread on core 0 (the game's threads
 * run there, but the game thread no longer decodes; the render thread is on core 1, the GX decoder and the
 * audio thread on core 2), at a priority above theirs so that a copy never waits for the game's loop: the copy is 15 MB
 * a frame in the 29-bot race and took 5 to 6 ms of the render thread's 13, which does the uniform blocks and
 * the texture lookups meanwhile. render() hands the copy over before them and waits for it before the cache
 * flush; a frame below COPY_THREAD_MIN bytes is copied inline. */
#define COPY_THREAD_MIN (512u << 10)

typedef struct copier {
    pthread_mutex_t lock;
    pthread_cond_t wake, done;
    Thread th;
    bool started, quit, pending;
    void *dst;
    const void *src;
    size_t n;
} copier;
static copier s_cp;

static void copier_main(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&s_cp.lock);
    for (;;) {
        while (!s_cp.pending && !s_cp.quit) pthread_cond_wait(&s_cp.wake, &s_cp.lock);
        if (s_cp.quit) break;
        void *dst = s_cp.dst;
        const void *src = s_cp.src;
        size_t n = s_cp.n;
        pthread_mutex_unlock(&s_cp.lock);
        memcpy(dst, src, n);
        pthread_mutex_lock(&s_cp.lock);
        s_cp.pending = false;
        pthread_cond_signal(&s_cp.done);
    }
    pthread_mutex_unlock(&s_cp.lock);
}

static void copier_start(void)
{
    memset(&s_cp, 0, sizeof s_cp);
    pthread_mutex_init(&s_cp.lock, NULL);
    pthread_cond_init(&s_cp.wake, NULL);
    pthread_cond_init(&s_cp.done, NULL);
    if (R_FAILED(threadCreate(&s_cp.th, copier_main, NULL, NULL, 0x10000, 0x2B, 0)) || R_FAILED(threadStart(&s_cp.th))) {
        logf_("gx_dk: cannot start the copy thread, the render thread copies the vertices itself");
        return;
    }
    s_cp.started = true;
}

static void copier_stop(void)
{
    if (!s_cp.started) return;
    pthread_mutex_lock(&s_cp.lock);
    s_cp.quit = true;
    pthread_cond_signal(&s_cp.wake);
    pthread_mutex_unlock(&s_cp.lock);
    threadWaitForExit(&s_cp.th);
    threadClose(&s_cp.th);
    s_cp.started = false;
}

/* false: no helper, the caller copies. A job is outstanding until copier_wait returns. */
static bool copier_submit(void *dst, const void *src, size_t n)
{
    if (!s_cp.started) return false;
    pthread_mutex_lock(&s_cp.lock);
    s_cp.dst = dst;
    s_cp.src = src;
    s_cp.n = n;
    s_cp.pending = true;
    pthread_cond_signal(&s_cp.wake);
    pthread_mutex_unlock(&s_cp.lock);
    return true;
}

static void copier_wait(void)
{
    pthread_mutex_lock(&s_cp.lock);
    while (s_cp.pending) pthread_cond_wait(&s_cp.done, &s_cp.lock);
    pthread_mutex_unlock(&s_cp.lock);
}

static void render(const fzgx_frame *f, unsigned frame_no)
{
    slot *s = &g.slots[frame_no % SLOTS];
    uint64_t t0 = armGetSystemTick();
    if (dkQueueIsInErrorState(g.queue)) {
        logf_("gx_dk: GPU queue already in error state before frame %u (last submitted: frame %u, %u draws)", frame_no,
              g.last_frame, g.last_draws);
        log_frame_events();
    }
    wait_slot(s);
    uint64_t t1 = armGetSystemTick();
    perf_gpu(s);
    DkCmdBuf cmd = s->cmd;
    dkCmdBufClear(cmd);
    g.stage_used = 0;
    g.cur_frame = frame_no;
    g.reuse_barrier = 0;
    if (f->tex_invalidated) g.tex_epoch++;
    DkGpuAddr gpu = dkMemBlockGetGpuAddr(g.data_mem);
    uint8_t *fcpu = dkMemBlockGetCpuAddr(g.fr_mem);
    DkGpuAddr fgpu = dkMemBlockGetGpuAddr(g.fr_mem);
    DkGpuAddr ts = gpu + g.ts_off + (DkGpuAddr)(s - g.slots) * 32;
    dkCmdBufReportCounter(cmd, DkCounter_Timestamp, ts);

    /* vertices of the whole frame, then the uniform blocks of each state */
    size_t vbytes = f->nv * sizeof(fzgx_xf_vertex);
    const size_t ioff = (vbytes + 255u) & ~(size_t)255u;   /* the index list follows the vertices */
    const size_t ibytes = f->ni * sizeof(uint32_t);
    size_t states = f->ns;
    size_t copies = 0;
    for (size_t c = 0; c < f->nc; c++) copies += f->c[c].type == FZGX_FR_COPY && !f->c[c].copy.display;
    if (ioff + ibytes > VTX_SIZE || states * (XF_UBO_SIZE + TEV_UBO_SIZE) + copies * COPY_UBO_SIZE > UBO_SIZE) {
        logf_("gx_dk: frame %u too large (%zu vertices, %zu indices, %zu states, %zu copies), skipped", frame_no, f->nv,
              f->ni, f->ns, copies);
        return;
    }
    uint64_t tm = armGetSystemTick();
    const bool helper = vbytes >= COPY_THREAD_MIN && copier_submit(fcpu + s->fr_off, f->v, vbytes);
    if (!helper) memcpy(fcpu + s->fr_off, f->v, vbytes);
    if (ibytes) memcpy(fcpu + s->fr_off + ioff, f->idx, ibytes);
    /* The uniform area: each state's TEV block, then the XF blocks, one for each run of consecutive states whose XF words
     * (and point size) are alike (a state is a draw, and the matrices change in about a third of the binds), then the
     * texture copies' blocks. */
    uint32_t ubo = s->fr_off + VTX_SIZE;
    const uint32_t xf_base = ubo + (uint32_t)(states * TEV_UBO_SIZE);
    const float hscale = g.wide == FZGX_DK_ASPECT_16_9 ? 0.75f : 1.0f;   /* only 16:9 shows more to the sides */
    const size_t nblk = f->nxf;
    const DkShader **vsh_of_blk = calloc(nblk ? nblk : 1, sizeof *vsh_of_blk);
    if (!vsh_of_blk) {
        if (helper) copier_wait();
        return;
    }
    for (size_t i = 0; i < states; i++) memcpy(fcpu + ubo + i * TEV_UBO_SIZE, &f->s[i].tev, sizeof f->s[i].tev);
    for (size_t b = 0; b < nblk; b++) {
        uint8_t *dst = fcpu + xf_base + b * XF_UBO_SIZE;
        memcpy(dst, &f->xf[b], sizeof f->xf[b]);
        memcpy(dst + 826 * 4, &hscale, 4);
        const float psize = point_pixels((uint8_t)f->xf[b].w[827]);   /* the frame holds the raster's point size there */
        memcpy(dst + 827 * 4, &psize, 4);
    }
    const uint32_t copy_base = xf_base + (uint32_t)(nblk * XF_UBO_SIZE);

    g.perf.t_upload += ns_since(tm);
    tm = armGetSystemTick();

    /* images for this frame's texture copies, then the textures it needs that are not resident */
    DkResHandle *tex_handles = calloc(states ? states : 1, 8 * sizeof(DkResHandle));
    if (!tex_handles) {
        free(vsh_of_blk);
        if (helper) copier_wait();
        return;
    }
    for (int pass = 0;; pass++) {
        unsigned resets = g.tex_resets + g.copy_resets;
        for (size_t c = 0; c < f->nc; c++) {
            const fzgx_fr_copy *k = &f->c[c].copy;
            if (f->c[c].type == FZGX_FR_COPY && !k->display)
                copy_target(k->dest, copy_size(k->w, k->control), copy_size(k->h, k->control));
        }
        for (size_t i = 0; i < states; i++) {
            for (unsigned m = 0; m < 8; m++) {
                if (!(f->s[i].tex_used & (1u << m))) continue;
                /* the same map as the previous state's: its handle, resolved a moment ago in this pass */
                if (i && (f->s[i - 1].tex_used & (1u << m)) && !memcmp(&f->s[i].tex[m], &f->s[i - 1].tex[m], sizeof f->s[i].tex[m]))
                    tex_handles[i * 8 + m] = tex_handles[(i - 1) * 8 + m];
                else
                    tex_handles[i * 8 + m] = texture_handle(cmd, s, &f->s[i].tex[m]);
            }
        }
        if (resets == g.tex_resets + g.copy_resets || pass == 1) break;
        /* textures were dropped while this frame resolved its maps: handles resolved before name
         * reused slots; resolve again. The uploads recorded so far stay: the GPU runs them in
         * order, so a later upload into reused memory wins, and the textures resolved after the
         * reset need theirs (clearing the command buffer here left them empty for good). */
    }
    dkCmdBufBarrier(cmd, DkBarrier_Primitives, DkInvalidateFlags_Image | DkInvalidateFlags_Descriptors);
    g.perf.t_textures += ns_since(tm);

    /* the debug mode and the capture request are taken together, for the same frame */
    unsigned debug = g.debug;
    char capture_path[sizeof g.capture_path];
    memcpy(capture_path, g.capture_path, sizeof capture_path);
    g.capture_path[0] = 0;
    int capture_step = 1;
    unsigned every = g.capture_every;
    if (!capture_path[0] && every && frame_no % every == 0 && g.captures < MAX_PERIODIC_CAPTURES) {
        snprintf(capture_path, sizeof capture_path, "%s/frame_%05u%s.ppm", g.capture_dir, frame_no,
                 g.ab_first ? "_uber" : "");
        capture_step = 4;
        g.captures++;
    }
    if (debug != g.logged_debug) logf_("gx_dk: frame %u: debug shaders 0x%x", frame_no, debug);
    g.logged_debug = debug;
    bind_fixed(cmd, debug);
    bind_efb(cmd);
    dkCmdBufBindVtxBuffer(cmd, 0, fgpu + s->fr_off, (uint32_t)vbytes ? (uint32_t)vbytes : 4);
    dkCmdBufBindIdxBuffer(cmd, DkIdxFormat_Uint32, fgpu + s->fr_off + ioff);
    uint32_t bound = UINT32_MAX;
    const DkShader *vbound = &g.vsh, *fbound = &g.fsh;
    uint32_t copy_no = 0;
    int screen = -1;
    bool capture = capture_path[0] != 0;
    unsigned draws = 0;
    bool trace = g.trace_frame && frame_no >= g.trace_frame && (frame_no - g.trace_frame) % g.trace_step == 0 &&
                 (frame_no - g.trace_frame) / g.trace_step < g.trace_count && !g.ab_first;
    if (trace) logf_("trace %u: %zu commands, %zu states, %zu vertices, %zu indices", frame_no, f->nc, f->ns, f->nv, f->ni);
    const bool prof = g.prof;
    const bool dsample = prof && frame_no % PROF_SAMPLE_EVERY == PROF_SAMPLE_AT;   /* this frame is profiled draw by draw */
    const bool gprof = prof && !dsample;
    const uint32_t pd_base = g.pd_off + (uint32_t)(s - g.slots) * (PROF_DRAWS + 1) * PROF_STRIDE;
    s->npd = 0;
    const uint32_t prof_base = g.prof_off + (uint32_t)(s - g.slots) * (PROF_GROUPS + 1) * PROF_STRIDE;
    const unsigned grp_size = prof ? (unsigned)((f->nc + PROF_GROUPS - 3) / (PROF_GROUPS - 2)) < 16 ? 16 : (unsigned)((f->nc + PROF_GROUPS - 3) / (PROF_GROUPS - 2)) : 0;
    unsigned ngrp = 0, in_grp = 0;
    prof_group cur = {0};
    DkResHandle prev_th[8];
    memset(prev_th, 0, sizeof prev_th);
    if (gprof) prof_mark(cmd, gpu + prof_base);
    if (dsample) prof_mark_draw(cmd, gpu + pd_base);
    tm = armGetSystemTick();
    const unsigned cost_phase = g.cost_exp ? g.cost_phase : 0;   /* fzgx_dk_cost_experiment: this frame's kind */
    const DkShader *real_v = NULL, *real_f = NULL;   /* the game's last pair, in kind 4 */
    bool swap_tiny = false;
    const DkShader *prev_fsh = NULL;   /* the TEV shader of the previous bound state */
    const fzgx_fr_cmd *last_draw = NULL;   /* the previous drawn command, for the state_stats counts */
    bool hide = false;   /* the bound state's draws are hidden by the diagnostic draw filter */
    for (size_t c = 0; c < f->nc; c++) {
        const fzgx_fr_cmd *k = &f->c[c];
        if (trace) trace_cmd(f, c, frame_no);
        if (k->type == FZGX_FR_DRAW || k->type == FZGX_FR_LINES || k->type == FZGX_FR_POINTS) {
            const fzgx_fr_cmd *pk = last_draw;
            if (g.stats && k->state == bound && pk) {
                g.perf.st_same_state_draws++;
                if (k->type == pk->type && k->first == pk->first + pk->count) g.perf.st_same_state_contig++;
            }
            if (k->state != bound) {
                const fzgx_fr_state *ps = bound != UINT32_MAX ? &f->s[bound] : NULL;
                bound = k->state;
                const fzgx_fr_state *st = &f->s[bound];
                unsigned diff = 0;
                if (g.stats && ps) {
                    diff = (memcmp(&ps->raster, &st->raster, sizeof st->raster) ? 1u : 0u) |
                           (ps->xf != st->xf ? 2u : 0u) |
                           (memcmp(&ps->tev, &st->tev, sizeof st->tev) ? 4u : 0u);
                }
                if (g.filter_on) {
                    uint32_t fkey[FZGX_TEV_CFG_WORDS];
                    fzgx_tev_spec_key(&st->tev, fkey);
                    hide = (fzgx_tev_spec_hash(fkey) == g.filter_hash) != (g.filter_only != 0);
                } else {
                    hide = false;
                }
                /* What the previous bound state already set stays set: a state after an EFB copy or clear binds all. */
                if (!ps || memcmp(&ps->raster, &st->raster, sizeof st->raster)) bind_raster(cmd, &st->raster);
                bool loaded = false;
                const uint64_t tsel = armGetSystemTick();
                const DkShader *vsh = vsh_of_blk[st->xf];
                if (!vsh) vsh = vsh_of_blk[st->xf] = xf_shader(&f->xf[st->xf], &loaded);
                const DkShader *fsh = ps && !memcmp(ps->tev.cfg, st->tev.cfg, sizeof st->tev.cfg) ? prev_fsh : tev_shader(&st->tev, &loaded);
                prev_fsh = fsh;
                g.perf.t_shsel += ns_since(tsel);
                if (cost_phase == 2 || cost_phase == 3) fsh = &g.dbg_fsh;
                if (cost_phase == 3) vsh = &g.dbg_vsh;
                if (cost_phase == 4) {
                    if (vsh != real_v || fsh != real_f) {
                        real_v = vsh;
                        real_f = fsh;
                        swap_tiny = !swap_tiny;
                    }
                    vsh = swap_tiny ? &g.dbg_vsh2 : &g.dbg_vsh;
                    fsh = &g.dbg_fsh;
                }
                /* new code in code_mem: drop whatever the GPU's shader caches hold of that range */
                if (loaded) {
                    dkCmdBufBarrier(cmd, DkBarrier_None, DkInvalidateFlags_Shader);
                    g.cur.shaders++;
                }
                if (vsh != vbound || fsh != fbound) {
                    cur.shader_sw++;
                    g.perf.shader_binds++;
                    if (g.stats) g.perf.st_shader++;
                    bind_shaders(cmd, debug, vsh, fsh);
                    vbound = vsh;
                    fbound = fsh;
                }
                const DkGpuAddr uxf = fgpu + xf_base + (DkGpuAddr)st->xf * XF_UBO_SIZE;
                if (!ps || ps->xf != st->xf) dkCmdBufBindUniformBuffer(cmd, DkStage_Vertex, 0, uxf, XF_UBO_SIZE);
                dkCmdBufBindUniformBuffer(cmd, DkStage_Fragment, 0, fgpu + ubo + bound * TEV_UBO_SIZE, TEV_UBO_SIZE);
                if (debug & FZGX_DK_DEBUG_UBO) dkCmdBufBindUniformBuffer(cmd, DkStage_Fragment, 1, uxf, XF_UBO_SIZE);
                DkResHandle th[8];
                for (unsigned m = 0; m < 8; m++) {
                    th[m] = tex_handles[bound * 8 + m];
                }
                const bool tex_new = memcmp(th, prev_th, sizeof th) != 0;
                if (!ps || tex_new) dkCmdBufBindTextures(cmd, DkStage_Fragment, 0, th, 8);
                if (tex_new) cur.tex_chg++;
                if (g.stats && ps) {
                    if (tex_new) diff |= 8u;
                    g.perf.st_binds++;
                    g.perf.st_hist[diff]++;
                    if (!diff && pk && k->type == pk->type && k->first == pk->first + pk->count) g.perf.st_merge++;
                }
                memcpy(prev_th, th, sizeof th);
            }
            const fzgx_fr_raster *ra = &f->s[k->state].raster;
            DkPrimitive prim = DkPrimitive_Triangles;
            if (k->type == FZGX_FR_LINES) {
                prim = DkPrimitive_Lines;
                float w = ra->line_width * (float)EFB_SCALE / 6.0f;
                dkCmdBufSetLineWidth(cmd, w < 1.0f ? 1.0f : w);
            } else if (k->type == FZGX_FR_POINTS) {
                prim = DkPrimitive_Points; /* the vertex shader writes gl_PointSize (XF word 827) */
            }
            if (hide && k->type == FZGX_FR_DRAW) continue;
            dkCmdBufDrawIndexed(cmd, prim, (cost_phase == 1 || cost_phase == 3 || cost_phase == 4) && k->type == FZGX_FR_DRAW && k->count > 3 ? 3 : k->count, 1, k->first, 0, 0);
            last_draw = k;
            draws++;
            if (dsample && s->npd < PROF_DRAWS) {
                const fzgx_fr_state *ds = &f->s[k->state];
                uint32_t h = 2166136261u;
                for (unsigned i = 0; i < FZGX_TEV_CFG_WORDS; i++) h = (h ^ ds->tev.cfg[i]) * 16777619u;
                s->pdraw[s->npd] = (prof_draw){h, k->count, ds->raster.z_test, ds->raster.z_write, ds->raster.blend, ds->raster.cull, ds->raster.src_factor,
                                               ds->raster.dst_factor, (uint8_t)(((ds->tev.cfg[0] >> 10) & 15u) + 1u), (uint8_t)__builtin_popcount(ds->tex_used),
                                               (uint8_t)(fbound == &g.fsh || fbound == &g.zfsh)};
                s->npd++;
                prof_mark_draw(cmd, gpu + pd_base + s->npd * PROF_STRIDE);
            }
            if (gprof && ngrp < PROF_GROUPS) {
                cur.draws++;
                cur.vertices += k->count;
                if (++in_grp >= grp_size) {
                    s->grp[ngrp++] = cur;
                    prof_mark(cmd, gpu + prof_base + ngrp * PROF_STRIDE);
                    memset(&cur, 0, sizeof cur);
                    in_grp = 0;
                }
            }
        } else if (k->type == FZGX_FR_COPY) {
            if (k->copy.display) {
                uint64_t ta = armGetSystemTick();
                if (screen < 0) {
                    /* The release library aborts inside the acquire when the GPU faulted since the frame's start: say so first. */
                    if (dkQueueIsInErrorState(g.queue)) {
                        logf_("gx_dk: GPU queue in error state at the display copy of frame %u, %u draws recorded (last submitted: frame %u, %u draws)",
                              frame_no, draws, g.last_frame, g.last_draws);
                        log_frame_events();
                    }
                    screen = dkQueueAcquireImage(g.queue, g.swapchain);
                }
                g.perf.t_acquire += ns_since(ta);
                ta = armGetSystemTick();
                display_copy(cmd, &k->copy, screen, capture);
                g.perf.t_display += ns_since(ta);
                bound = UINT32_MAX;
            } else {
                uint32_t uoff = copy_base + copy_no * COPY_UBO_SIZE;
                uint64_t tc = armGetSystemTick();
                texture_copy(cmd, &k->copy, fcpu + uoff, fgpu + uoff);
                if (g.cur.ncp < 3)
                    g.cur.cp[g.cur.ncp] = (typeof(g.cur.cp[0])){k->copy.dest, copy_size(k->copy.w, k->copy.control),
                                                               copy_size(k->copy.h, k->copy.control),
                                                               (k->copy.clear ? 1u : 0u) | (unsigned)k->copy.pe_format << 4};
                g.cur.ncp++;
                copy_no++;
                cur.efb++;
                bind_fixed(cmd, debug);
                vbound = &g.vsh;
                fbound = &g.fsh;
                bound = UINT32_MAX;
                g.perf.t_copies += ns_since(tc);
            }
            if (k->copy.clear) {
                uint64_t tc = armGetSystemTick();
                clear_efb(cmd, &k->copy);
                bound = UINT32_MAX;
                g.perf.t_copies += ns_since(tc);
            }
        }
    }
    free(tex_handles);
    free(vsh_of_blk);
    if (gprof && ngrp < PROF_GROUPS && (in_grp || cur.efb)) {
        s->grp[ngrp++] = cur;
        prof_mark(cmd, gpu + prof_base + ngrp * PROF_STRIDE);
    }
    s->ngrp = prof ? ngrp : 0;
    g.perf.t_loop += ns_since(tm);
    if (helper) {
        tm = armGetSystemTick();
        copier_wait();
        g.perf.t_upwait += ns_since(tm);
    }
    tm = armGetSystemTick();
    if (vbytes && g.fr_cached) dkMemBlockFlushCpuCache(g.fr_mem, s->fr_off, (uint32_t)(ioff + ibytes));
    uint32_t ubytes = (uint32_t)(copy_base - ubo + copy_no * COPY_UBO_SIZE);
    if (ubytes && g.fr_cached) dkMemBlockFlushCpuCache(g.fr_mem, ubo, ubytes);
    g.perf.t_flush += ns_since(tm);
    tm = armGetSystemTick();
    dkCmdBufReportCounter(cmd, DkCounter_Timestamp, ts + 16);
    dkQueueSubmitCommands(g.queue, dkCmdBufFinishList(cmd));
    /* flush: the timestamps must leave the GPU's L2 before the CPU reads them */
    dkQueueSignalFence(g.queue, &s->fence, true);
    s->pending = true;
    if (screen >= 0) dkQueuePresentImage(g.queue, g.swapchain, screen);
    dkQueueFlush(g.queue);
    g.cur.draws = draws;
    g.cur.copies = copy_no;
    g.cur.pool_kb = g.tex_pool_used >> 10;
    g.cur.ncopy = g.ncopy;
    g.cur.copy_kb = g.copy_pool_used >> 10;
    g.ev[g.ev_count++ % EV_FRAMES] = (struct frame_events){frame_no, (unsigned)(armTicksToNs(armGetSystemTick()) / 1000000u), g.cur};
    memset(&g.cur, 0, sizeof g.cur);
    if (dkQueueIsInErrorState(g.queue)) {
        logf_("gx_dk: GPU queue in error state after submitting frame %u (%u draws, %zu vertices, %zu states, %u EFB copies, "
              "previous frame %u with %u draws)", frame_no, draws, f->nv, f->ns, copy_no, g.last_frame, g.last_draws);
        log_frame_events();
    }
    g.last_frame = frame_no;
    g.last_draws = draws;
    g.perf.t_submit += ns_since(tm);
    s->timed = true;
    s->frame_no = frame_no;
    s->draws = draws;
    s->vertices = f->ni;   /* vertices drawn (indices), as the triangle lists counted them */
    s->copies = copy_no;
    s->record_ns = armTicksToNs(armGetSystemTick() - t1);
    perf_frame(t0, armTicksToNs(t1 - t0), s);
    if (frame_no < 3 || frame_no % 300 == 0)
        logf_("gx_dk: frame %u: %zu commands, %u draws, %zu states, %zu vertices drawn from %zu packed, %u textures, %s",
              frame_no, f->nc, draws, f->ns, f->ni, f->nv, g.ntex - 1 + g.ncopy,
              screen >= 0 ? "presented" : "no display copy");
    if (capture && screen >= 0) {
        wait_slot(s);
        write_ppm(capture_path, capture_step);
    }
    if (screen >= 0) g.frames++;
}

static void thread_main(void *arg)
{
    (void)arg;
    unsigned n = 0;
    fzgx_frame *f;
    while ((f = fzgx_fq_next(g.cfg.queue)) != NULL) {
        /* A/B check of the specialised shaders: the same frame drawn with the ubershader first,
         * captured as frame_N_uber.ppm next to frame_N.ppm */
        unsigned every = g.capture_every;
        if (g.capture_ab && every && n % every == 0 && g.captures < MAX_PERIODIC_CAPTURES) {
            g.force_uber = true;
            g.ab_first = true;
            render(f, n);
            g.ab_first = false;
            g.force_uber = false;
        }
        g.force_uber = g.capture_ab == 2 && every && n % every == 0;
        render(f, n++);
        g.force_uber = false;
        fzgx_fq_release(g.cfg.queue, f);
    }
    gpu_fini();
    logf_("gx_dk: render thread done after %u frames", n);
}

int fzgx_dk_start(const fzgx_dk_config *cfg)
{
    if (g.running) return -1;
    memset(&g, 0, sizeof g);
    g.cfg = *cfg;
    if (!g.cfg.resolve) g.cfg.resolve = fzgx_gx_addr_resolve;
    g.wide = cfg->wide;
    g.scale = cfg->efb_scale == 1 ? 1 : 2;
    if (gpu_init() != 0) return -1;
    /* descriptor 0: a white texel for maps that cannot be resolved */
    static const uint8_t white[4] = {255, 255, 255, 255};
    slot *s = &g.slots[0];
    dkCmdBufClear(s->cmd);
    static const uint32_t white_off[1] = {0};
    if (upload(s->cmd, s, 0, white, white_off, sizeof white, FZGX_NT_RGBA8, 1, 1, 1, 0, 0, 0) != 0) return -1;
    dkQueueSubmitCommands(g.queue, dkCmdBufFinishList(s->cmd));
    dkQueueSignalFence(g.queue, &s->fence, false);
    dkQueueFlush(g.queue);
    s->pending = true;
    wait_slot(s);
    g.ntex = 1;
    memset(g.tex_bucket, 0, sizeof g.tex_bucket);
    /* descriptors EFB_DESC and DEPTH_DESC: the EFB's colour and depth for the copy pass
     * (texelFetch: the sampler is unused; the depth image is not compressed, so it is read as is) */
    DkSampler nearest;
    make_sampler(&nearest, 0);
    write_descriptor(EFB_DESC, &g.efb, &nearest, FZGX_NT_RGBA8);
    write_descriptor(DEPTH_DESC, &g.depth, &nearest, FZGX_NT_RGBA8);
    /* descriptors MAX_TEX + key: the samplers maps read EFB copies through */
    uint8_t *samplers = (uint8_t *)dkMemBlockGetCpuAddr(g.data_mem) + g.desc_off + MAX_TEX * sizeof(DkImageDescriptor);
    for (unsigned key = 0; key < SAMPLER_KEYS; key++) {
        DkSampler smp;
        make_sampler(&smp, (uint8_t)key);
        dkSamplerDescriptorInitialize((DkSamplerDescriptor *)(samplers + (MAX_TEX + key) * sizeof(DkSamplerDescriptor)), &smp);
    }
    copier_start();
    /* core 1: the game's threads run on core 0 */
    if (R_FAILED(threadCreate(&g.thread, thread_main, NULL, NULL, 0x40000, 0x2C, 1)) ||
        R_FAILED(threadStart(&g.thread))) {
        logf_("gx_dk: cannot start the render thread");
        copier_stop();
        gpu_fini();
        return -1;
    }
    g.running = true;
    return 0;
}

void fzgx_dk_stop(void)
{
    if (!g.running) return;
    fzgx_fq_close(g.cfg.queue);
    threadWaitForExit(&g.thread);
    threadClose(&g.thread);
    copier_stop();
    g.running = false;
}

void fzgx_dk_capture_next(const char *path)
{
    snprintf(g.capture_path, sizeof g.capture_path, "%s", path);
}

void fzgx_dk_capture_ab(int on) { g.capture_ab = on; }

void fzgx_dk_set_show_fps(int on) { s_show_fps = on; }
void fzgx_dk_set_pilot(unsigned ports) { s_pilot_ports = ports; }
void fzgx_dk_set_quit_countdown(int left_ms, int total_ms)
{
    s_quit_total_ms = total_ms;
    s_quit_left_ms = left_ms;
}

void fzgx_dk_cull_override(int mode) { g.cull_override = mode; }

void fzgx_dk_ab_experiment(int mode)
{
    g.ab_mode = mode;
    g.ab_on = 0;
}

void fzgx_dk_scissor_experiment(unsigned divisor)
{
    g.scissor_div = divisor;
    g.scissor_on = 0;
}

void fzgx_dk_cost_experiment(void)
{
    g.cost_phase = 0;
    g.cost_exp = true;
}

void fzgx_dk_draw_filter(int only, int on, unsigned long long hash)
{
    g.filter_hash = hash;
    g.filter_only = only;
    g.filter_on = on;
}

void fzgx_dk_trace_frames(unsigned frame, unsigned count, unsigned step)
{
    g.trace_count = count ? count : 1;
    g.trace_step = step ? step : 1;
    g.trace_frame = frame;
}

void fzgx_dk_capture_every(unsigned every, const char *dir)
{
    snprintf(g.capture_dir, sizeof g.capture_dir, "%s", dir);
    g.captures = 0;
    g.capture_every = every;
}

unsigned fzgx_dk_frames(void) { return g.frames; }

Handle fzgx_dk_thread_handle(void) { return g.running ? g.thread.handle : INVALID_HANDLE; }
Handle fzgx_dk_copier_handle(void) { return s_cp.started ? s_cp.th.handle : INVALID_HANDLE; }
Handle fzgx_dk_keys_handle(void) { return s_kw.started ? s_kw.th.handle : INVALID_HANDLE; }

void fzgx_dk_debug(unsigned mode) { g.debug = mode; }

static float point_pixels(uint8_t sixths)
{
    const float p = sixths * (float)EFB_SCALE / 6.0f;
    return p < 1.0f ? 1.0f : p;
}

float fzgx_dk_point_pixels(const fzgx_fr_raster *r) { return point_pixels(r->point_size); }

void fzgx_dk_set_wide(int wide) { g.wide = wide; }
