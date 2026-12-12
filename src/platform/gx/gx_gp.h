/*
 * Decoder of the GameCube graphics command stream: what the game writes to the GX FIFO and what
 * display lists (built at run time or read from model files) contain. Register writes update the
 * BP, CP and XF register files; primitives come out as decoded vertices for the renderer.
 *
 * The stream is big-endian, as on the console. Array bases (vertex arrays, and XF indexed loads)
 * are host pointers: set with fzgx_gp_set_array, or, when resolve is set, from the GX addresses
 * and strides the stream writes into CP 0xA0-0xAF and 0xB0-0xBF (resolved with size 0).
 */
#ifndef FZGX_GX_GP_H
#define FZGX_GX_GP_H

#include <stddef.h>
#include <stdint.h>

enum {
    FZGX_GP_QUADS = 0x80, FZGX_GP_TRIANGLES = 0x90, FZGX_GP_TRISTRIP = 0x98, FZGX_GP_TRIFAN = 0xA0,
    FZGX_GP_LINES = 0xA8, FZGX_GP_LINESTRIP = 0xB0, FZGX_GP_POINTS = 0xB8
};

/* Array slots: 0 position, 1 normal, 2-3 colours, 4-11 texture coordinates, 12-15 the XF
 * indexed loads (position matrices, normal matrices, texture matrices, lights). */
enum { FZGX_GP_ARRAYS = 16 };

typedef struct fzgx_gp_vertex {
    float pos[3];
    float nrm[3];
    float bnm[3], tan[3];     /* binormal and tangent of an NBT normal, else 0 */
    uint8_t clr[2][4];        /* RGBA */
    float tex[8][2];
    uint8_t pnmtx;            /* position/normal matrix index, if sent */
    uint8_t texmtx[8];
} fzgx_gp_vertex;

/* A vertex as the shader reads it (attribute locations 0-12): position, normal, colours (RGBA8, normalised),
 * texture coordinates 0-7, then the matrix indices packed as bytes: byte 0 of idx = position/normal, bytes 1-8 =
 * texgens 0-7 (idx[0] = position/normal | texgen 0-2 << 8, 16, 24; idx[1] = texgens 3-6; idx[2] = texgen 7).
 * 132 bytes. The decoder writes it directly (draw_packed); fzgx_gp_vertex_pack makes it from a decoded vertex. */
typedef struct fzgx_gp_pvertex {
    float pos[3];
    float nrm[3];
    float bnm[3];
    float tan[3];
    uint8_t clr[2][4];
    float tex[8][2];
    uint32_t idx[3];
} fzgx_gp_pvertex;

void fzgx_gp_vertex_pack(fzgx_gp_pvertex *out, const fzgx_gp_vertex *v);

typedef struct fzgx_gp fzgx_gp;

struct fzgx_gp {
    uint32_t bp[256];
    uint32_t cp[256];
    uint32_t xf[0x1058];      /* XF memory 0x0000-0x0FFF (matrices, lights), registers 0x1000-0x1057 */
    uint32_t bp_mask;         /* applies to the next BP write (register 0xFE sets it) */
    uint32_t state_serial;    /* changes with every BP, XF or CP register write that changes the register's value: a draw with
                               * the same serial as the previous one runs with the same state */
    uint32_t cp_serial;       /* changes with every CP register write that changes the register's value: the vertex formats built from the
                               * CP registers are the same while it is */
    uint32_t xf_serial;       /* changes with every XF write and every write of CP VCD low that changes a value (the XF block holds it): the
                               * packed XF words of two draws with the same serial are alike */
    uint32_t xf_dirty_lo, xf_dirty_hi; /* [lo, hi): the XF words (gp->xf indices) whose value changed since the recorder
                               * last packed them; hi <= lo: none */
    const uint8_t *array_base[FZGX_GP_ARRAYS];
    uint32_t array_stride[FZGX_GP_ARRAYS];

    /* Called for each primitive, with the register state at that point. Vertices are only valid
     * during the call. prim is FZGX_GP_*; vat the vertex format (0-7). */
    void (*draw)(void *user, const fzgx_gp *gp, unsigned prim, unsigned vat, const fzgx_gp_vertex *v, unsigned count);
    /* Optional, and used instead of draw when set: the same, with the vertices already in the layout the shader
     * reads, decoded straight into it (no intermediate vertex, no packing pass). */
    void (*draw_packed)(void *user, const fzgx_gp *gp, unsigned prim, unsigned vat, const fzgx_gp_pvertex *v,
                        unsigned count);
    /* Optional: offered each draw before it is decoded (data: its vertex bytes; gathered: the bytes it
     * reads from the arrays for its indexed attributes, none for a direct draw). Returns 1 if it
     * handled the draw (the decoder then skips it). NBT3 draws are not offered. */
    int (*draw_cached)(void *user, fzgx_gp *gp, unsigned prim, unsigned vat, const uint8_t *data, size_t nbytes,
                       unsigned count, const uint8_t *gathered, size_t glen);
    int cache_offered;        /* the draw being decoded was offered to draw_cached and missed */
    int cache_hold_off;       /* the recorder holds the lookups off: the cache pays only when enough vertices hit it (see dc_adapt) */
    volatile int no_draw_cache; /* set from another thread: no draw is offered to draw_cached while it is (the A/B of the cache) */
    /* Set by the owner of the decoder: primitives are read past without being decoded or drawn (register
     * writes, loads and display lists still run, so the state stays what the game made it). */
    int skip_draws;
    /* Optional: told about every BP write after it is applied (texture loads, copies, draw done). */
    void (*bp_written)(void *user, fzgx_gp *gp, unsigned reg, uint32_t value);
    /* Optional: host memory behind a GX address of the stream (CALL_DL list, CP array base), or
     * NULL; fzgx_gx_addr_resolve for the port's address map. size 0: the address alone. */
    const uint8_t *(*resolve)(void *user, uint32_t address, uint32_t size);
    /* Optional: called with a display list the stream calls (not one called from another list) and the memory resolve gave for it, just before
     * the list is decoded (the detector of lists rewritten between their call and their decoding, fzgx_gx_dl_check). */
    void (*dl_check)(void *user, uint32_t address, uint32_t size, const uint8_t *list);
    void *user;

    int error;                /* FZGX_GP_ERR_*, set once; decoding stops */
    uint32_t error_detail;    /* the opcode, array slot or display list address it stopped on */
    uint32_t error_size;      /* FZGX_GP_ERR_DISPLAY_LIST: the list's size */
    unsigned error_depth;     /* display list nesting where it stopped (0: the FIFO) */
    uint32_t error_pos;       /* offset of the command it stopped on, in that list or the FIFO */
    uint8_t error_bytes[16];  /* the bytes from there (fewer at the end of the buffer: zeros) */
    fzgx_gp_vertex *vbuf;
    unsigned vcap;
    fzgx_gp_pvertex *pbuf;     /* the vertices of the draw being decoded for draw_packed */
    /* Optional: room for count packed vertices that the next draw_packed call will be given (the receiver then has them in
     * place), or NULL for the decoder's own buffer. The room stays valid until that call. */
    fzgx_gp_pvertex *(*draw_dst)(void *user, unsigned count);
    unsigned pcap;
    void *vfmt;               /* per-format cache of the decoder (gx_gp.c), allocated at the first draw */
    uint8_t *gbuf;            /* gathered array bytes of the draw being offered to draw_cached */
    size_t gcap;
    unsigned depth;           /* display list nesting */
    uint32_t dl_address, dl_size; /* the outermost display list being run: where it is and its size */
    uint32_t dl_pos;              /* ... and the offset of its CALL_DL in the FIFO */
};

/* Why decoding stopped (fzgx_gp.error); error_detail says on what. */
enum {
    FZGX_GP_ERR_OPCODE = 1,       /* unknown command byte (detail: the byte) */
    FZGX_GP_ERR_ARRAY = 2,        /* indexed data from an array never set (detail: the slot) */
    FZGX_GP_ERR_DISPLAY_LIST = 3, /* CALL_DL address not in the map, or nested too deep (detail: address) */
    FZGX_GP_ERR_MEMORY = 4,       /* the vertex buffer could not grow (detail: vertex count) */
};

/* A zeroed decoder with BP masks reset. */
void fzgx_gp_init(fzgx_gp *gp);
void fzgx_gp_free(fzgx_gp *gp);
void fzgx_gp_set_array(fzgx_gp *gp, unsigned slot, const void *base, uint32_t stride);

/* Decodes the complete commands at the start of data. Returns the bytes consumed: an incomplete
 * command at the end is left for the next call (prepend the rest of the stream to it). */
size_t fzgx_gp_run(fzgx_gp *gp, const uint8_t *data, size_t len);

/* Bytes one vertex of format vat takes in the stream, with the current VCD/VAT registers. */
unsigned fzgx_gp_vertex_size(const fzgx_gp *gp, unsigned vat);

/* Decode profile (SD file gpu_profile): where the game thread's decode time goes. Each bucket is the time
 * between a fzgx_dp_begin and its fzgx_dp_end; the leaf buckets do not overlap (BP leaves out the frame
 * wait and the cache sweep that a display copy runs inside it), so "other" in the log is what no bucket
 * covers. Off, a begin costs one branch. Written by the decoding thread, read by fzgx_dp_take. */
enum {
    FZGX_DP_FIFO_COPY,  /* the flush's copy of the FIFO bytes */
    FZGX_DP_RUN,        /* the whole fzgx_gp_run of a flush (contains the buckets below) */
    FZGX_DP_WAIT,       /* waiting for the renderer to free a frame (display copy) */
    FZGX_DP_SWEEP,      /* the draw cache's end-of-frame sweep (display copy) */
    FZGX_DP_FORMAT,     /* vertex format of a draw: read_format, stream size */
    FZGX_DP_GATHER,     /* gathering the bytes of indexed attributes for the draw cache */
    FZGX_DP_LOOKUP,     /* draw cache: context, hash, find */
    FZGX_DP_HIT,        /* draw cache hit: copy of the cached vertices, draw command */
    FZGX_DP_VERTEX,     /* decoding the draw's vertices (cache miss) */
    FZGX_DP_TRI,        /* triangulation (miss) */
    FZGX_DP_STATE_BUILD,/* state_from: the register state packed into a state record */
    FZGX_DP_STATE_CMP,  /* compare with the last record, copy of a new one, room for the vertices */
    FZGX_DP_PACK,       /* packing the vertices into the renderer's 132-byte format (miss) */
    FZGX_DP_INSERT,     /* adding the draw to the cache (miss) */
    FZGX_DP_BP,         /* a BP register write, with its callback */
    FZGX_DP_XF,         /* XF loads, direct and indexed */
    FZGX_DP_CP,         /* CP register loads */
    FZGX_DP_COUNT
};

/* 1: vfmt_get compares the format's key with the CP registers at every draw instead of trusting cp_serial (debug option no_fmt_reuse). */
extern int fzgx_gp_no_fmt_reuse;

typedef struct fzgx_dp {
    int on;
    uint64_t ticks[FZGX_DP_COUNT], calls[FZGX_DP_COUNT];
    uint64_t nested;    /* time of buckets that run inside a BP write, to leave out of it */
    uint64_t draws, hits, vin, vout, frames;
    uint64_t states_new;  /* state records a state build added (the others equalled the previous one) */
    uint64_t s16_draws;   /* draws decoded by the selection screens' s16 path (decode_draw_s16) */
    uint64_t f32_draws;   /* draws decoded by the race models' f32 path (decode_draw_f32) */
    uint64_t fmt_reused;   /* draws whose vertex format was the one of the last draw with this VAT (no CP write since) */
    uint64_t bp_same, xf_words, xf_same; /* BP writes that rewrote the register's value; XF words written, and those that did */
    double pair_ticks;  /* measured cost of one begin + end */
} fzgx_dp;

extern fzgx_dp fzgx_dp_stats;

uint64_t fzgx_dp_now(void);       /* the profile's clock */
double fzgx_dp_hz(void);          /* its ticks a second */
void fzgx_dp_enable(void);        /* turns the profile on and measures the cost of one begin + end */
void fzgx_dp_take(fzgx_dp *out);  /* the counters since the last call, which restart from zero */

/* The vertex formats of the draws decoded while the profile is on (one record for each distinct format), to say what a screen
 * is made of: how many draws and vertices each format took and the time its vertex decode took. */
typedef struct fzgx_dp_format {
    char text[176];          /* the attributes: type (D direct, i8 or i16 indexed), component format and count */
    int complex;             /* NBT with three indices: the slow decode */
    uint64_t draws, vertices, ticks;
} fzgx_dp_format;
/* Up to max records, the most drawn first, since the last call; the table restarts from empty. Returns how many. */
unsigned fzgx_dp_formats_take(fzgx_dp_format *out, unsigned max);

static inline uint64_t fzgx_dp_begin(void) { return fzgx_dp_stats.on ? fzgx_dp_now() : 0; }

static inline void fzgx_dp_end(int what, uint64_t t0)
{
    if (!t0) return;
    fzgx_dp_stats.ticks[what] += fzgx_dp_now() - t0;
    fzgx_dp_stats.calls[what]++;
}

/* Like end, for a bucket that runs inside a BP write: its time is left out of the BP bucket. */
static inline void fzgx_dp_end_nested(int what, uint64_t t0)
{
    if (!t0) return;
    uint64_t dt = fzgx_dp_now() - t0;
    fzgx_dp_stats.ticks[what] += dt;
    fzgx_dp_stats.calls[what]++;
    fzgx_dp_stats.nested += dt;
}

/* A BP write: end leaves out what the nested buckets took since begin (n0 = fzgx_dp_stats.nested then). */
static inline void fzgx_dp_end_bp(uint64_t t0, uint64_t n0)
{
    if (!t0) return;
    fzgx_dp_stats.ticks[FZGX_DP_BP] += fzgx_dp_now() - t0 - (fzgx_dp_stats.nested - n0);
    fzgx_dp_stats.calls[FZGX_DP_BP]++;
}


#endif
