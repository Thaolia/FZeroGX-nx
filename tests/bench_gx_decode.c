/* Not part of make test: times the game thread's GX decode (gx_gp.c + the recorder in gx_frame.c) on a
 * synthetic frame shaped like a console race frame (about 1,400 draws, 140,000 vertices), to see where
 * the time goes. Build: make bench-gx-decode. */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "gx_fifo.h"
#include "gx_frame.h"

static uint8_t *g_buf;
static size_t g_len, g_cap;

static void put8(unsigned v)
{
    if (g_len + 1 > g_cap) g_buf = realloc(g_buf, g_cap = g_cap ? g_cap * 2 : 1 << 20);
    g_buf[g_len++] = (uint8_t)v;
}
static void put16(unsigned v) { put8(v >> 8); put8(v); }
static void put32(uint32_t v) { put16(v >> 16); put16(v & 0xFFFF); }
static void putf(float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    put32(u);
}
static void cp(unsigned reg, uint32_t v) { put8(0x08); put8(reg); put32(v); }
static void bp(unsigned reg, uint32_t v) { put8(0x61); put32((uint32_t)reg << 24 | (v & 0xFFFFFF)); }

static fzgx_frame g_frames[2];
static fzgx_frame *frame_done(void *u, fzgx_frame *f) { (void)u; return f == &g_frames[0] ? &g_frames[1] : &g_frames[0]; }

static double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

int main(int argc, char **argv)
{
    unsigned draws = argc > 1 ? (unsigned)atoi(argv[1]) : 1400;
    unsigned verts = argc > 2 ? (unsigned)atoi(argv[2]) : 100; /* per draw, triangles */
    unsigned frames = argc > 3 ? (unsigned)atoi(argv[3]) : 20;
    int indexed = argc > 4 && atoi(argv[4]);
    /* position, normal, colour 0 and texture 0: f32 x3, f32 x3, RGBA8, f32 x2; direct, or 16-bit indices
     * into arrays as the game's models do */
    unsigned mode = indexed ? 3u : 1u;
    cp(0x50, mode << 9 | mode << 11 | mode << 13);
    cp(0x60, mode);
    cp(0x70, 1u | 4u << 1 | 4u << 10 | 1u << 13 | 5u << 14 | 1u << 21 | 4u << 22);
    enum { ARR = 4096 };
    static float pos_a[ARR][3], nrm_a[ARR][3], tex_a[ARR][2];
    static uint32_t clr_a[ARR];
    for (unsigned i = 0; i < ARR; i++) {
        for (unsigned k = 0; k < 3; k++) { uint32_t u; float v = (float)(i + k); memcpy(&u, &v, 4); u = __builtin_bswap32(u); memcpy(&pos_a[i][k], &u, 4); nrm_a[i][k] = pos_a[i][k]; }
        tex_a[i][0] = pos_a[i][0]; tex_a[i][1] = pos_a[i][1];
        clr_a[i] = 0x80808080u;
    }
    for (unsigned d = 0; d < draws; d++) {
        if (d % 3 == 0) bp(0x80, d);            /* a texture state change now and then */
        put8(0x10);                             /* a position matrix at every draw: the state changes */
        put32(11u << 16 | 0);
        for (unsigned k = 0; k < 12; k++) putf((float)(d + k));
        put8(0x90);
        put16(verts);
        for (unsigned i = 0; i < verts; i++) {
            if (indexed) {
                unsigned ix = (d * 37 + i) % ARR;
                put16(ix); put16(ix); put16(ix); put16(ix);
                continue;
            }
            putf((float)i); putf((float)d); putf(1);
            putf(0); putf(0); putf(1);
            put32(0x80808080u);
            putf(0.5f); putf(0.25f);
        }
    }
    fzgx_gp gp;
    fzgx_gp_init(&gp);
    if (indexed) {
        fzgx_gp_set_array(&gp, 0, pos_a, sizeof pos_a[0]);
        fzgx_gp_set_array(&gp, 1, nrm_a, sizeof nrm_a[0]);
        fzgx_gp_set_array(&gp, 2, clr_a, sizeof clr_a[0]);
        fzgx_gp_set_array(&gp, 4, tex_a, sizeof tex_a[0]);
    }
    fzgx_recorder rec;
    fzgx_recorder_init(&rec, &gp, &g_frames[0], frame_done, NULL);
    double t0 = now_ms(), worst = 0, best = 1e9;
    for (unsigned f = 0; f < frames; f++) {
        double a = now_ms();
        fzgx_frame_reset(&g_frames[0]);
        size_t used = fzgx_gp_run(&gp, g_buf, g_len);
        if (used != g_len || gp.error) { fprintf(stderr, "decode stopped: used %zu of %zu, error %d\n", used, g_len, gp.error); return 1; }
        double d = now_ms() - a;
        if (d > worst) worst = d;
        if (d < best) best = d;
    }
    double total = now_ms() - t0;
    printf("sizeof state %zu, vertex %zu\n", sizeof(fzgx_fr_state), sizeof(fzgx_xf_vertex));
    printf("%u draws x %u vertices (%zu KiB of commands): %.2f ms per frame avg, %.2f best, %.2f worst; %zu recorded vertices\n",
           draws, verts, g_len / 1024, total / frames, best, worst, g_frames[0].nv);
    return 0;
}
