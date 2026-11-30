#include "gx_fifo.h"

/* The decomp's declarations of the same functions: a mismatch with gx_fifo.h fails the build. */
#include <dolphin/gx_wgpipe.h>

#include <stdlib.h>
#include <string.h>

#define INITIAL_CAPACITY (256u * 1024u)

static uint8_t *g_buf;
static size_t g_len, g_cap;
static int g_overflow;

static uint8_t *reserve(size_t n)
{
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
