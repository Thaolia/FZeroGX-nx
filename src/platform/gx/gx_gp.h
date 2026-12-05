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

typedef struct fzgx_gp fzgx_gp;

struct fzgx_gp {
    uint32_t bp[256];
    uint32_t cp[256];
    uint32_t xf[0x1058];      /* XF memory 0x0000-0x0FFF (matrices, lights), registers 0x1000-0x1057 */
    uint32_t bp_mask;         /* applies to the next BP write (register 0xFE sets it) */
    uint32_t state_serial;    /* changes with every BP, XF or CP register write: a draw with the same
                               * serial as the previous one runs with the same state */
    const uint8_t *array_base[FZGX_GP_ARRAYS];
    uint32_t array_stride[FZGX_GP_ARRAYS];

    /* Called for each primitive, with the register state at that point. Vertices are only valid
     * during the call. prim is FZGX_GP_*; vat the vertex format (0-7). */
    void (*draw)(void *user, const fzgx_gp *gp, unsigned prim, unsigned vat, const fzgx_gp_vertex *v, unsigned count);
    /* Optional: offered each draw before it is decoded (data: its vertex bytes; gathered: the bytes it
     * reads from the arrays for its indexed attributes, none for a direct draw). Returns 1 if it
     * handled the draw (the decoder then skips it). NBT3 draws are not offered. */
    int (*draw_cached)(void *user, fzgx_gp *gp, unsigned prim, unsigned vat, const uint8_t *data, size_t nbytes,
                       unsigned count, const uint8_t *gathered, size_t glen);
    int cache_offered;        /* the draw being decoded was offered to draw_cached and missed */
    /* Optional: told about every BP write after it is applied (texture loads, copies, draw done). */
    void (*bp_written)(void *user, fzgx_gp *gp, unsigned reg, uint32_t value);
    /* Optional: host memory behind a GX address of the stream (CALL_DL list, CP array base), or
     * NULL; fzgx_gx_addr_resolve for the port's address map. size 0: the address alone. */
    const uint8_t *(*resolve)(void *user, uint32_t address, uint32_t size);
    void *user;

    int error;                /* FZGX_GP_ERR_*, set once; decoding stops */
    uint32_t error_detail;    /* the opcode, array slot or display list address it stopped on */
    uint32_t error_size;      /* FZGX_GP_ERR_DISPLAY_LIST: the list's size */
    unsigned error_depth;     /* display list nesting where it stopped (0: the FIFO) */
    uint32_t error_pos;       /* offset of the command it stopped on, in that list or the FIFO */
    uint8_t error_bytes[16];  /* the bytes from there (fewer at the end of the buffer: zeros) */
    fzgx_gp_vertex *vbuf;
    unsigned vcap;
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

#endif
