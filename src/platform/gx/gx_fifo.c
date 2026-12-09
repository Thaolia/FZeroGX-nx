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

void fzgx_platform_gx_write_u8(uint8_t v)
{
    uint8_t *p = reserve(1);
    if (p) p[0] = v;
}

void fzgx_platform_gx_write_u16(uint16_t v)
{
    uint8_t *p = reserve(2);
    if (p) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
}

void fzgx_platform_gx_write_u32(uint32_t v)
{
    uint8_t *p = reserve(4);
    if (p) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
}

void fzgx_platform_gx_write_f32(float v)
{
    uint32_t u;
    memcpy(&u, &v, sizeof u);
    fzgx_platform_gx_write_u32(u);
}

int fzgx_gx_fifo_write_bytes(const void *p, size_t n)
{
    if (g_list) return 0;
    uint8_t *d = reserve(n);
    if (!d) return 0;
    memcpy(d, p, n);
    return 1;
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
