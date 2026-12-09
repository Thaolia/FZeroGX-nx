#include "gx_fifo.h"

/* The decomp's declarations of the same functions: a mismatch with gx_fifo.h fails the build. */
#include <dolphin/gx_wgpipe.h>

#include <stdlib.h>
#include <string.h>

#define INITIAL_CAPACITY (256u * 1024u)

static uint8_t *g_buf;
static size_t g_len, g_cap;
static int g_overflow;
static uint8_t *g_list;
static size_t g_list_len, g_list_cap;
static int g_list_overflow;

static uint8_t *reserve(size_t n)
{
    if (g_list) {
        if (n > g_list_cap - g_list_len) {
            g_list_overflow = 1;
            return NULL;
        }
        uint8_t *p = g_list + g_list_len;
        g_list_len += n;
        return p;
    }
    if (g_len + n > g_cap) {
        size_t cap = g_cap ? g_cap : INITIAL_CAPACITY;
        while (cap < g_len + n) cap *= 2;
        uint8_t *grown = realloc(g_buf, cap);
        if (!grown) {
            g_overflow = 1;
            return NULL;
        }
        g_buf = grown;
        g_cap = cap;
    }
    uint8_t *p = g_buf + g_len;
    g_len += n;
    return p;
}

/* The recogniser of a display list call (see gx_fifo.h): a 0x40 byte was written, then an address mapped, then the same address written,
 * and the next word is the size. Any other write, in between or after, drops it. */
#define DL_INLINE_MAX 16384u
enum { CL_NONE, CL_OPCODE, CL_MAPPED, CL_ADDRESS };
static int g_cl_state;
static const void *g_cl_ptr;
static uint32_t g_cl_address;
static size_t g_cl_start;                 /* the offset of the 0x40 byte in the stream */
static unsigned g_dl_copied_calls, g_dl_ref_calls;
static size_t g_dl_copied_bytes, g_dl_ref_bytes;

void fzgx_gx_dl_take_stats(unsigned *copied_calls, size_t *copied_bytes, unsigned *ref_calls, size_t *ref_bytes)
{
    *copied_calls = __atomic_exchange_n(&g_dl_copied_calls, 0, __ATOMIC_RELAXED);
    *copied_bytes = __atomic_exchange_n(&g_dl_copied_bytes, 0, __ATOMIC_RELAXED);
    *ref_calls = __atomic_exchange_n(&g_dl_ref_calls, 0, __ATOMIC_RELAXED);
    *ref_bytes = __atomic_exchange_n(&g_dl_ref_bytes, 0, __ATOMIC_RELAXED);
}

void fzgx_gx_fifo_note_address(const void *p, uint32_t gx_address)
{
    if (g_cl_state != CL_OPCODE) return;
    g_cl_ptr = p;
    g_cl_address = gx_address;
    g_cl_state = CL_MAPPED;
}

void fzgx_platform_gx_write_u8(uint8_t v)
{
    uint8_t *p = reserve(1);
    g_cl_state = CL_NONE;
    if (!p) return;
    p[0] = v;
    if (v == 0x40 && !g_list) {
        g_cl_state = CL_OPCODE;
        g_cl_start = g_len - 1;
    }
}

void fzgx_platform_gx_write_u16(uint16_t v)
{
    uint8_t *p = reserve(2);
    g_cl_state = CL_NONE;
    if (p) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
}

void fzgx_platform_gx_write_u32(uint32_t v)
{
    if (g_cl_state == CL_ADDRESS && !g_list) {
        /* The size of the call whose 0x40 byte and address are the last five bytes of the stream. */
        g_cl_state = CL_NONE;
        if (g_len == g_cl_start + 5 && v && v <= DL_INLINE_MAX) {
            size_t keep = g_len;
            g_len = g_cl_start;                       /* drop the 0x40 byte and the address ... */
            uint8_t *d = reserve(v);                  /* ... and put the list's commands there */
            if (d) {
                memcpy(d, g_cl_ptr, v);
                __atomic_add_fetch(&g_dl_copied_calls, 1, __ATOMIC_RELAXED);
                __atomic_add_fetch(&g_dl_copied_bytes, v, __ATOMIC_RELAXED);
                return;
            }
            g_len = keep;                             /* no memory: the call stays a call */
        }
        __atomic_add_fetch(&g_dl_ref_calls, 1, __ATOMIC_RELAXED);
        __atomic_add_fetch(&g_dl_ref_bytes, v, __ATOMIC_RELAXED);
    }
    int address_word = g_cl_state == CL_MAPPED && v == g_cl_address;
    g_cl_state = CL_NONE;
    uint8_t *p = reserve(4);
    if (p) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
    if (p && address_word) g_cl_state = CL_ADDRESS;
}

void fzgx_platform_gx_write_f32(float v)
{
    uint32_t u;
    memcpy(&u, &v, sizeof u);
    fzgx_platform_gx_write_u32(u);
}

const uint8_t *fzgx_gx_fifo_data(size_t *len)
{
    *len = g_len;
    return g_buf;
}

void fzgx_gx_fifo_consume(size_t n)
{
    if (n > g_len) n = g_len;
    memmove(g_buf, g_buf + n, g_len - n);
    g_len -= n;
    g_overflow = 0;
}

int fzgx_gx_fifo_overflowed(void) { return g_overflow; }

void fzgx_gx_fifo_begin_list(void *buf, size_t size)
{
    g_list = buf;
    g_list_len = 0;
    g_list_cap = size;
    g_list_overflow = 0;
}

size_t fzgx_gx_fifo_end_list(void)
{
    if (!g_list) return 0;
    size_t len = g_list_len;
    size_t padded = (len + 31) & ~(size_t)31;
    if (padded > g_list_cap) padded = g_list_cap;
    memset(g_list + len, 0, padded - len);
    int overflow = g_list_overflow;
    g_list = NULL;
    return overflow ? 0 : padded;
}
