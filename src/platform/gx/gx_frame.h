/*
 * Frame recording: what the game thread hands to the render thread. The recorder sits on the
 * command stream decoder (gx_gp.c): every primitive's vertices are packed once in the XF vertex
 * layout and an index list names the triangles, lines or points (quads, strips, fans), plus the state it was drawn with (TEV and XF uniform blocks, raster state, texture
 * maps), deduplicated against the previous draw; EFB copies and clears are commands of their own,
 * and a display copy ends the frame. Nothing here touches the GPU, so all of it is tested on PC.
 *
 * Addresses (textures, palettes, copy destinations) are recorded as the console's registers hold
 * them; the renderer resolves them to host memory.
 */
#ifndef FZGX_GX_FRAME_H
#define FZGX_GX_FRAME_H

#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

#include "gx_gp.h"
#include "gx_tev.h"
#include "gx_xf.h"

/* EFB size in pixels; viewport and scissor are clamped to it. */
enum { FZGX_EFB_W = 640, FZGX_EFB_H = 528 };

typedef struct fzgx_fr_raster {
    uint8_t cull;          /* GENMODE value: 0 none, 1 back, 2 front, 3 all (GX: clockwise is front) */
    uint8_t z_test, z_func, z_write;              /* z_func: GX compare 0 never ... 7 always */
    uint8_t blend, logic, color_write, alpha_write;
    uint8_t src_factor, dst_factor, subtract, logic_op;
    uint8_t line_width, point_size; /* BP 0x22, in sixths of a pixel */
    uint8_t pad[2];
    float vp_x, vp_y, vp_w, vp_h;  /* EFB pixels, top-left origin (w, h > 0 for the SDK's viewports) */
    float vp_near, vp_far;         /* depth range 0-1 for NDC z + 1 (see fzgx_fr_raster_from) */
    int32_t sc_x, sc_y, sc_w, sc_h; /* scissor in EFB pixels, clamped to the EFB */
} fzgx_fr_raster;

typedef struct fzgx_fr_texture {
    uint32_t address;      /* image address as the register holds it (base >> 5 << 5) */
    uint32_t tlut_address; /* palette source of the last TLUT load into this map's TMEM offset */
    uint16_t width, height;
    uint16_t tlut_entries;
    uint8_t format, tlut_format;
    uint8_t wrap_s, wrap_t;  /* 0 clamp, 1 repeat, 2 mirror */
    uint8_t mag_linear, min_filter; /* min_filter: GX 0-5 (near, near-mip-near, ...) */
    uint8_t levels;          /* mip levels the map reads: 1 unless the min filter uses mips (then the max LOD says, within the chain) */
    uint8_t min_lod, max_lod; /* in 1/16 of a level, 0 when levels is 1 */
    int8_t lod_bias;         /* in 1/32 of a level, 0 when levels is 1 */
} fzgx_fr_texture;

typedef struct fzgx_fr_state {
    fzgx_tev_uniforms tev;
    uint32_t xf;            /* index of its XF words among the frame's blocks (fzgx_frame.xf): a run of states shares one */
    fzgx_fr_raster raster;
    fzgx_fr_texture tex[8];
    uint32_t tex_used;      /* maps read by the active TEV and indirect stages */
} fzgx_fr_state;

/* DRAW is a triangle list, LINES a line list, POINTS a point list. Each is drawn indexed: first and count of the
 * command are a range of the frame's index list (fzgx_frame.idx), whose entries name vertices of fzgx_frame.v. */
enum { FZGX_FR_DRAW = 1, FZGX_FR_COPY = 2, FZGX_FR_LINES = 3, FZGX_FR_POINTS = 4 };

typedef struct fzgx_fr_copy {
    uint16_t x, y, w, h;   /* EFB source rectangle */
    uint32_t dest;         /* destination address as the register holds it */
    uint32_t control;      /* BP 0x52 as written */
    uint8_t display;       /* 1: copy to the external frame buffer (ends the frame) */
    uint8_t clear;         /* clear the EFB rectangle after the copy */
    uint8_t pe_format;     /* BP 0x43 bits 0-2 when copied: 3 (Z24) makes it a depth copy */
    uint8_t clear_rgba[4];
    uint32_t clear_z;      /* 24 bits */
} fzgx_fr_copy;

typedef struct fzgx_fr_cmd {
    uint32_t type;
    uint32_t state;        /* draw, lines, points: index into states */
    uint32_t first, count; /* draw, lines, points: a range of the frame's indices */
    fzgx_fr_copy copy;     /* copy */
} fzgx_fr_cmd;

typedef struct fzgx_frame {
    fzgx_xf_vertex *v;                      /* each vertex a primitive decoded, packed once */
    size_t nv, cap_v;
    uint32_t *idx;                          /* the triangle, line and point lists, as absolute indices into v */
    size_t ni, cap_i;
    fzgx_fr_state *s;
    size_t ns, cap_s;
    fzgx_xf_uniforms *xf;                   /* the XF words of the states, one block for each run of alike states; word 827 holds
                                               the raster's point size (1/6 pixel) here, the renderer turns it into pixels */
    size_t nxf, cap_xf;
    fzgx_fr_cmd *c;
    size_t nc, cap_c;
    int oom;                                /* a draw was lost to an allocation failure */
    int tex_invalidated;                    /* GXInvalidateTexAll (BP 0x66) ran during the frame:
                                               texture memory may hold new data at old addresses */
} fzgx_frame;

void fzgx_frame_reset(fzgx_frame *f);   /* keeps the buffers */
void fzgx_frame_free(fzgx_frame *f);

/* Raster state of the current registers (pure; exposed for tests). The viewport comes from XF
 * 0x101A-0x101F: the vertex shader maps GX's NDC depth -1..0 to 0..1, so near and far here are
 * the GX z range (oz - sz and oz) over 2^24 - 1. */
void fzgx_fr_raster_from(const fzgx_gp *gp, fzgx_fr_raster *out);
/* One player per screen (one_view.h): with the game in four quarters, a raster state whose scissor is quarter `own`
 * (0 top left, 1 top right, 2 and 3 below) is stretched over the whole screen of `screen_h` lines, one of another
 * quarter draws nothing, any other is left alone. own -1: off. */
void fzgx_fr_one_view(fzgx_fr_raster *r, int own, int screen_h);
/* Since the last call: states shown enlarged, hidden, and shown ones whose viewport was replaced by the whole screen
 * (counts[0..2]); `first` is x, y, w, h of one of the last kind. */
void fzgx_fr_take_view_stats(unsigned counts[3], int first[4]);
/* What the next recorded states get (game thread; the decode thread reads it). */
void fzgx_fr_set_view(int own, int screen_h);

/* Host memory held by the decoded draw cache (command bytes, gathered arrays, packed vertices) and the
 * number of cached draws; read from the game thread, which owns the cache. */
void fzgx_fr_cache_stats(size_t *bytes, unsigned *entries);

typedef struct fzgx_recorder fzgx_recorder;
struct fzgx_recorder {
    fzgx_gp *gp;
    fzgx_tev_regs regs;
    uint32_t tlut_src[1024];      /* TMEM palette offset -> source address of the last load */
    uint16_t tlut_entries[1024];
    fzgx_frame *frame;
    /* 1: the frame_done callback gave back a frame it took from the render queue unrendered (fzgx_fq_take_back), and that frame
     * had GXInvalidateTexAll in it: the next frame starts with the flag, so the renderer still drops its textures. */
    int carry_tex_invalidated;
    /* Called on a display copy with the finished frame; returns the frame to record into next. */
    fzgx_frame *(*frame_done)(void *user, fzgx_frame *finished);
    void *user;
    fzgx_fr_state scratch;        /* the state being compared with the last recorded one */
    fzgx_xf_uniforms xf_scratch;  /* the XF words of the registers, as of xf_serial */
    uint32_t xf_serial;           /* gp->xf_serial when xf_scratch was packed (xf_ok: it was) */
    int xf_ok;
    uint32_t xf_last_serial;      /* the same serial and point size of the frame's last block: a state with both alike uses it */
    uint8_t xf_last_psize;
    uint32_t state_serial;        /* gp->state_serial when scratch was built */
    int dc_pending;               /* the draw being decoded is to be cached (a miss of on_draw_cached) */
    uint32_t dc_offered_v, dc_hit_v; /* vertices of the draws offered to the cache this frame, and of those it served */
    unsigned dc_on_frames;        /* frames the lookups have been on, up to 2 (a cache needs a frame to fill) */
    unsigned dc_hold_frames;      /* frames since the lookups were held off */
    uint64_t dc_hash;
    uint32_t dc_ctx[8];
    const uint8_t *dc_src, *dc_gathered;
    size_t dc_nbytes, dc_glen;
};

/* Installs the recorder's draw and BP callbacks on gp (gp->user becomes the recorder; keep
 * gp->resolve for display lists). frame is the first frame to record into. */
void fzgx_recorder_init(fzgx_recorder *r, fzgx_gp *gp, fzgx_frame *frame,
                        fzgx_frame *(*frame_done)(void *, fzgx_frame *), void *user);

/* Frames in flight between the game thread (acquire, submit) and the render thread (next,
 * release). Waits of the game thread go through wait_begin/wait_end when set (the OS layer's
 * blocking hooks, so other game threads run meanwhile). */
enum { FZGX_FQ_MAX = 4 };
typedef struct fzgx_fq {
    pthread_mutex_t lock;
    pthread_cond_t cond;
    fzgx_frame *free_list[FZGX_FQ_MAX];
    fzgx_frame *ready[FZGX_FQ_MAX];
    int nfree, nready, closed;
    int stalled;   /* fzgx_fq_acquire_timed ran out of time; cleared when the renderer releases a frame */
    void (*wait_begin)(void);
    void (*wait_end)(void);
} fzgx_fq;

void fzgx_fq_init(fzgx_fq *q, fzgx_frame *frames, int n);
void fzgx_fq_destroy(fzgx_fq *q);
fzgx_frame *fzgx_fq_acquire(fzgx_fq *q);          /* NULL once closed */
void fzgx_fq_submit(fzgx_fq *q, fzgx_frame *f);
fzgx_frame *fzgx_fq_next(fzgx_fq *q);             /* oldest submitted frame; NULL once closed and empty */
void fzgx_fq_release(fzgx_fq *q, fzgx_frame *f);
void fzgx_fq_close(fzgx_fq *q);

/* A renderer stalled on the GPU (a host GPU compiling shaders, an emulator's first frames). The game waits one second for each
 * frame to be decoded; a decoder that blocks for a free frame behind a stuck renderer makes the game reset itself. So the
 * decoder waits for one only up to a limit: fzgx_fq_acquire_timed returns NULL with *stalled 1 when none was freed within
 * timeout_ms, and, until the renderer releases a frame, at once without waiting. The decoder then takes back the frame it has just
 * submitted (fzgx_fq_take_back) and records the next one into it: the frames made during the stall are not drawn.
 * NULL with *stalled 0: the queue is closed. Like fzgx_fq_acquire it blocks through wait_begin/wait_end. */
fzgx_frame *fzgx_fq_acquire_timed(fzgx_fq *q, unsigned timeout_ms, int *stalled);
/* The newest submitted frame the render thread has not taken yet, or NULL (it took it: then it has released the one before). */
fzgx_frame *fzgx_fq_take_back(fzgx_fq *q);

#endif
