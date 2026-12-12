#include "paint.h"

#include <math.h>
#include <string.h>

static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }

void fzgx_canvas_init(fzgx_canvas *c, uint32_t *px, int w, int h)
{
    c->px = px;
    c->w = w;
    c->h = h;
    fzgx_canvas_unclip(c);
}

void fzgx_canvas_unclip(fzgx_canvas *c)
{
    c->clip_x0 = 0;
    c->clip_y0 = 0;
    c->clip_x1 = c->w;
    c->clip_y1 = c->h;
}

void fzgx_canvas_clip(fzgx_canvas *c, int x, int y, int w, int h)
{
    c->clip_x0 = imax(0, x);
    c->clip_y0 = imax(0, y);
    c->clip_x1 = imin(c->w, x + w);
    c->clip_y1 = imin(c->h, y + h);
}

void fzgx_canvas_copy(fzgx_canvas *dst, const fzgx_canvas *src)
{
    memcpy(dst->px, src->px, (size_t)dst->w * (size_t)dst->h * sizeof *dst->px);
}

/* v / 255, rounded, for v up to 255 * 255. */
static unsigned div255(unsigned v)
{
    v += 128;
    return (v + (v >> 8)) >> 8;
}

uint32_t fzgx_color_lerp(uint32_t a, uint32_t b, int t256)
{
    unsigned t = (unsigned)(t256 < 0 ? 0 : t256 > 256 ? 256 : t256), s = 256 - t, out = 0;
    for (int sh = 0; sh < 32; sh += 8)
        out |= (((((a >> sh) & 255u) * s + ((b >> sh) & 255u) * t) + 128u) >> 8) << sh;
    return out;
}

uint32_t fzgx_color_alpha(uint32_t c, int a)
{
    unsigned na = div255((c >> 24) * (unsigned)(a < 0 ? 0 : a > 255 ? 255 : a));
    return (c & 0x00FFFFFFu) | (na << 24);
}

/* The destination keeps its alpha at 255: the canvas is opaque. Red and blue are blended in one multiplication (their
 * 16-bit lanes cannot carry into each other: 255 * 256 fits), green in another; the weight a + a / 128 maps 255 to 256,
 * so an opaque colour is written exactly and the others are within one level of the exact blend. */
static void blend(uint32_t *d, uint32_t s, unsigned a)
{
    if (a == 0) return;
    unsigned t = a + (a >> 7), dv = *d;
    uint32_t rb = (((s & 0x00FF00FFu) * t + (dv & 0x00FF00FFu) * (256u - t)) >> 8) & 0x00FF00FFu;
    uint32_t g = ((((s >> 8) & 255u) * t + ((dv >> 8) & 255u) * (256u - t)) & 0xFF00u);
    *d = rb | g | 0xFF000000u;
}

static void plot(fzgx_canvas *c, int x, int y, uint32_t color, unsigned cover)
{
    if (x < c->clip_x0 || x >= c->clip_x1 || y < c->clip_y0 || y >= c->clip_y1) return;
    blend(&c->px[(size_t)y * (size_t)c->w + (size_t)x], color, div255((color >> 24) * cover));
}

void fzgx_fill_rect(fzgx_canvas *c, int x, int y, int w, int h, uint32_t color)
{
    int x0 = imax(x, c->clip_x0), x1 = imin(x + w, c->clip_x1);
    int y0 = imax(y, c->clip_y0), y1 = imin(y + h, c->clip_y1);
    unsigned a = color >> 24;
    if (a == 0) return;
    uint32_t solid = (color & 0x00FFFFFFu) | 0xFF000000u;
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = c->px + (size_t)yy * (size_t)c->w;
        if (a == 255) {
            for (int xx = x0; xx < x1; xx++) row[xx] = solid;
        } else {
            for (int xx = x0; xx < x1; xx++) blend(&row[xx], color, a);
        }
    }
}

void fzgx_fill_vgradient(fzgx_canvas *c, int x, int y, int w, int h, uint32_t top, uint32_t bottom)
{
    for (int i = 0; i < h; i++)
        fzgx_fill_rect(c, x, y + i, w, 1, fzgx_color_lerp(top, bottom, h > 1 ? i * 256 / (h - 1) : 0));
}

/* How much of the pixel (lx, ly) of a w x h rounded rectangle is inside it, 0 to 255. */
static unsigned rr_cover(int lx, int ly, int w, int h, int r)
{
    float fx = (float)lx + 0.5f, fy = (float)ly + 0.5f, dx = 0, dy = 0;
    if (fx < (float)r) dx = (float)r - fx;
    else if (fx > (float)(w - r)) dx = fx - (float)(w - r);
    if (fy < (float)r) dy = (float)r - fy;
    else if (fy > (float)(h - r)) dy = fy - (float)(h - r);
    if (dx <= 0 || dy <= 0) return 255;
    float cv = 0.5f - (sqrtf(dx * dx + dy * dy) - (float)r);
    return cv <= 0 ? 0 : cv >= 1 ? 255 : (unsigned)(cv * 255.0f + 0.5f);
}

#define FZGX_MAX_GRADIENT_W 1280

static int clamp_radius(int w, int h, int r)
{
    int m = imin(w, h) / 2;
    return r < 0 ? 0 : r > m ? m : r;
}

/* mode 0: color0; 1: vertical gradient; 2: horizontal gradient. */
static void rr_fill(fzgx_canvas *c, int x, int y, int w, int h, int r, uint32_t c0, uint32_t c1, int mode)
{
    if (w <= 0 || h <= 0) return;
    r = clamp_radius(w, h, r);
    int x0 = imax(x, c->clip_x0), x1 = imin(x + w, c->clip_x1);
    int y0 = imax(y, c->clip_y0), y1 = imin(y + h, c->clip_y1);
    uint32_t columns[FZGX_MAX_GRADIENT_W];   /* mode 2: the colour of each column, computed once */
    if (mode == 2) {
        if (w > FZGX_MAX_GRADIENT_W) return;
        for (int xx = x0; xx < x1; xx++) columns[xx - x] = fzgx_color_lerp(c0, c1, w > 1 ? (xx - x) * 256 / (w - 1) : 0);
    }
    for (int yy = y0; yy < y1; yy++) {
        int ly = yy - y;
        uint32_t row_color = c0;
        if (mode == 1) row_color = fzgx_color_lerp(c0, c1, h > 1 ? ly * 256 / (h - 1) : 0);
        int corner_row = ly < r || ly >= h - r;
        if (!corner_row) {
            uint32_t *row = c->px + (size_t)yy * (size_t)c->w;
            if (mode == 2) for (int xx = x0; xx < x1; xx++) blend(&row[xx], columns[xx - x], columns[xx - x] >> 24);
            else for (int xx = x0; xx < x1; xx++) blend(&row[xx], row_color, row_color >> 24);
            continue;
        }
        for (int xx = x0; xx < x1; xx++) {
            int lx = xx - x;
            uint32_t col = mode == 2 ? columns[lx] : row_color;
            unsigned cover = 255;
            if (corner_row && (lx < r || lx >= w - r)) cover = rr_cover(lx, ly, w, h, r);
            if (cover) blend(&c->px[(size_t)yy * (size_t)c->w + (size_t)xx], col, div255((col >> 24) * cover));
        }
    }
}

void fzgx_fill_round_rect(fzgx_canvas *c, int x, int y, int w, int h, int r, uint32_t color)
{
    rr_fill(c, x, y, w, h, r, color, color, 0);
}

void fzgx_fill_round_rect_vgrad(fzgx_canvas *c, int x, int y, int w, int h, int r, uint32_t c0, uint32_t c1)
{
    rr_fill(c, x, y, w, h, r, c0, c1, 1);
}

void fzgx_fill_round_rect_hgrad(fzgx_canvas *c, int x, int y, int w, int h, int r, uint32_t c0, uint32_t c1)
{
    rr_fill(c, x, y, w, h, r, c0, c1, 2);
}

void fzgx_stroke_round_rect(fzgx_canvas *c, int x, int y, int w, int h, int r, int t, uint32_t color)
{
    if (w <= 0 || h <= 0 || t <= 0) return;
    r = clamp_radius(w, h, r);
    int ri = imax(r - t, 0), iw = w - 2 * t, ih = h - 2 * t;
    int x0 = imax(x, c->clip_x0), x1 = imin(x + w, c->clip_x1);
    int y0 = imax(y, c->clip_y0), y1 = imin(y + h, c->clip_y1);
    int side_top = imax(t, r), side_bottom = h - imax(t, r);   /* between these rows only the two straight sides are inked */
    for (int yy = y0; yy < y1; yy++) {
        int ly = yy - y;
        if (iw > 0 && ih > 0 && ly >= side_top && ly < side_bottom) {
            for (int xx = x0; xx < imin(x1, x + t); xx++) plot(c, xx, yy, color, 255);
            for (int xx = imax(x0, x + w - t); xx < x1; xx++) plot(c, xx, yy, color, 255);
            continue;
        }
        for (int xx = x0; xx < x1; xx++) {
            int lx = xx - x;
            unsigned outer = rr_cover(lx, ly, w, h, r), inner = 0;
            if (lx >= t && ly >= t && lx < w - t && ly < h - t && iw > 0 && ih > 0)
                inner = rr_cover(lx - t, ly - t, iw, ih, ri);
            if (inner == 255) continue;
            plot(c, xx, yy, color, div255(outer * (255 - inner)));
        }
    }
}

void fzgx_glow_round_rect(fzgx_canvas *c, int x, int y, int w, int h, int r, int spread, uint32_t color)
{
    if (spread <= 0 || w <= 0 || h <= 0) return;
    r = clamp_radius(w, h, r);
    /* The distance from a pixel to the rounded rectangle; the halo is the colour's alpha at the edge, falling off with the
     * square of the distance to nothing at spread. */
    float hx = (float)w * 0.5f - (float)r, hy = (float)h * 0.5f - (float)r, cx = (float)x + (float)w * 0.5f, cy = (float)y + (float)h * 0.5f;
    float inv = 1.0f / (float)spread;
    unsigned a0 = color >> 24;
    int x0 = imax(x - spread, c->clip_x0), x1 = imin(x + w + spread, c->clip_x1);
    int y0 = imax(y - spread, c->clip_y0), y1 = imin(y + h + spread, c->clip_y1);
    for (int yy = y0; yy < y1; yy++) {
        float dy = fabsf((float)yy + 0.5f - cy) - hy;
        for (int xx = x0; xx < x1; xx++) {
            float dx = fabsf((float)xx + 0.5f - cx) - hx;
            float ox = dx > 0 ? dx : 0, oy = dy > 0 ? dy : 0;
            float d = (ox > 0 || oy > 0) ? sqrtf(ox * ox + oy * oy) - (float)r : (dx > dy ? dx : dy) - (float)r;
            if (d <= 0 || d >= (float)spread) continue;      /* inside the shape, or past the halo */
            float t = 1.0f - d * inv;
            blend(&c->px[(size_t)yy * (size_t)c->w + (size_t)xx], color, (unsigned)((float)a0 * t * t + 0.5f));
        }
    }
}

void fzgx_fill_circle(fzgx_canvas *c, int cx, int cy, int r, uint32_t color)
{
    fzgx_fill_round_rect(c, cx - r, cy - r, 2 * r, 2 * r, r, color);
}

#define RADIAL_STEPS 4096

void fzgx_fill_radial(fzgx_canvas *c, int cx, int cy, int radius, uint32_t color)
{
    if (radius <= 0) return;
    /* alpha by squared distance, tabulated: no square root per pixel. */
    static uint8_t table[RADIAL_STEPS + 1];
    unsigned a0 = color >> 24;
    for (int i = 0; i <= RADIAL_STEPS; i++) {
        float t = 1.0f - sqrtf((float)i / (float)RADIAL_STEPS);
        table[i] = (uint8_t)((float)a0 * t * t + 0.5f);
    }
    long r2 = (long)radius * radius;
    int x0 = imax(cx - radius, c->clip_x0), x1 = imin(cx + radius + 1, c->clip_x1);
    int y0 = imax(cy - radius, c->clip_y0), y1 = imin(cy + radius + 1, c->clip_y1);
    for (int y = y0; y < y1; y++) {
        long dy2 = (long)(y - cy) * (y - cy);
        uint32_t *row = c->px + (size_t)y * (size_t)c->w;
        for (int x = x0; x < x1; x++) {
            long d2 = dy2 + (long)(x - cx) * (x - cx);
            if (d2 >= r2) continue;
            blend(&row[x], color, table[d2 * RADIAL_STEPS / r2]);
        }
    }
}

/* A convex polygon with n corners: a pixel well inside every edge is solid, one well outside any is skipped,
 * and the ones along the edges are sampled 4 x 4. */
static void fill_convex(fzgx_canvas *c, const float *xy, int n, uint32_t color)
{
    float area = 0, miny = xy[1], maxy = xy[1];
    float ex[8], ey[8], inv_len[8];
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        area += xy[2 * i] * xy[2 * j + 1] - xy[2 * j] * xy[2 * i + 1];
        miny = fminf(miny, xy[2 * i + 1]);
        maxy = fmaxf(maxy, xy[2 * i + 1]);
    }
    if (area == 0) return;
    float sign = area < 0 ? -1.0f : 1.0f;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        ex[i] = (xy[2 * j] - xy[2 * i]) * sign;
        ey[i] = (xy[2 * j + 1] - xy[2 * i + 1]) * sign;
        float len = sqrtf(ex[i] * ex[i] + ey[i] * ey[i]);
        inv_len[i] = len > 0 ? 1.0f / len : 0;
    }
    int ya = imax((int)floorf(miny), c->clip_y0), yb = imin((int)ceilf(maxy) + 1, c->clip_y1);
    for (int y = ya; y < yb; y++) {
        /* The x extent of the polygon inside the pixel row [y, y + 1]: its vertices in the row and where its edges cross the
         * row's two lines. */
        float lo = 1e9f, hi = -1e9f;
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            float px = xy[2 * i], py = xy[2 * i + 1], qx = xy[2 * j], qy = xy[2 * j + 1];
            if (py >= (float)y && py <= (float)y + 1.0f) { lo = fminf(lo, px); hi = fmaxf(hi, px); }
            for (int k = 0; k < 2; k++) {
                float ly = (float)(y + k);
                if (py != qy && (py - ly) * (qy - ly) <= 0) {
                    float x = px + (ly - py) * (qx - px) / (qy - py);
                    lo = fminf(lo, x);
                    hi = fmaxf(hi, x);
                }
            }
        }
        if (lo > hi) continue;
        int x0 = imax((int)floorf(lo) - 1, c->clip_x0), x1 = imin((int)ceilf(hi) + 2, c->clip_x1);
        for (int x = x0; x < x1; x++) {
            float px = (float)x + 0.5f, py = (float)y + 0.5f, least = 1e9f;
            for (int i = 0; i < n; i++) {
                float d = (ex[i] * (py - xy[2 * i + 1]) - ey[i] * (px - xy[2 * i])) * inv_len[i];
                if (d < least) least = d;
            }
            unsigned cover;
            if (least >= 0.75f) cover = 255;
            else if (least <= -0.75f) continue;
            else {
                int in = 0;
                for (int sy = 0; sy < 4; sy++) {
                    for (int sx = 0; sx < 4; sx++) {
                        float qx = (float)x + ((float)sx + 0.5f) * 0.25f, qy = (float)y + ((float)sy + 0.5f) * 0.25f;
                        int inside = 1;
                        for (int i = 0; i < n && inside; i++)
                            inside = (ex[i] * (qy - xy[2 * i + 1]) - ey[i] * (qx - xy[2 * i])) >= 0;
                        in += inside;
                    }
                }
                cover = (unsigned)in * 255u / 16u;
            }
            if (cover) plot(c, x, y, color, cover);
        }
    }
}

void fzgx_fill_triangle(fzgx_canvas *c, float x0, float y0, float x1, float y1, float x2, float y2, uint32_t color)
{
    const float xy[6] = { x0, y0, x1, y1, x2, y2 };
    fill_convex(c, xy, 3, color);
}

void fzgx_fill_quad(fzgx_canvas *c, const float xy[8], uint32_t color)
{
    fill_convex(c, xy, 4, color);
}

/* ---- text ---- */

static const fzgx_glyph *find_glyph(const fzgx_font *f, uint32_t cp)
{
    int lo = 0, hi = f->count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (f->glyphs[mid].codepoint == cp) return &f->glyphs[mid];
        if (f->glyphs[mid].codepoint < cp) lo = mid + 1;
        else hi = mid - 1;
    }
    return NULL;
}

/* The next code point of a UTF-8 string, and its length in bytes (1 for a stray byte, which reads as '?'). */
static uint32_t next_cp(const char *s, int *len)
{
    const unsigned char *u = (const unsigned char *)s;
    if (u[0] < 0x80) { *len = 1; return u[0]; }
    if ((u[0] & 0xE0) == 0xC0 && (u[1] & 0xC0) == 0x80) { *len = 2; return ((uint32_t)(u[0] & 0x1F) << 6) | (u[1] & 0x3Fu); }
    if ((u[0] & 0xF0) == 0xE0 && (u[1] & 0xC0) == 0x80 && (u[2] & 0xC0) == 0x80) {
        *len = 3;
        return ((uint32_t)(u[0] & 0x0F) << 12) | ((uint32_t)(u[1] & 0x3F) << 6) | (u[2] & 0x3Fu);
    }
    *len = 1;
    return '?';
}

static const fzgx_glyph *glyph_for(const fzgx_font *f, uint32_t cp)
{
    const fzgx_glyph *g = find_glyph(f, cp);
    return g ? g : find_glyph(f, '?');
}

int fzgx_text_width(int font, const char *text)
{
    const fzgx_font *f = &fzgx_fonts[font];
    long pen = 0;
    while (*text) {
        int len;
        uint32_t cp = next_cp(text, &len);
        const fzgx_glyph *g = glyph_for(f, cp);
        if (g) pen += g->advance64;
        text += len;
    }
    return (int)((pen + 32) >> 6);
}

int fzgx_font_ascent(int font) { return fzgx_fonts[font].ascent; }
int fzgx_font_height(int font) { return fzgx_fonts[font].ascent + fzgx_fonts[font].descent; }

int fzgx_draw_text(fzgx_canvas *c, int font, int x, int baseline, const char *text, uint32_t color)
{
    const fzgx_font *f = &fzgx_fonts[font];
    long pen = (long)x * 64;
    unsigned alpha = color >> 24;
    while (*text) {
        int len;
        uint32_t cp = next_cp(text, &len);
        const fzgx_glyph *g = glyph_for(f, cp);
        text += len;
        if (!g) continue;
        int gx = (int)((pen + 32) >> 6) + g->x, gy = baseline + g->y;
        for (int row = 0; row < g->h; row++) {
            int yy = gy + row;
            if (yy < c->clip_y0 || yy >= c->clip_y1) continue;
            for (int col = 0; col < g->w; col++) {
                int xx = gx + col;
                if (xx < c->clip_x0 || xx >= c->clip_x1) continue;
                uint32_t i = g->offset + (uint32_t)row * g->w + (uint32_t)col;
                unsigned nib = (i & 1u) ? (f->atlas[i >> 1] & 15u) : (f->atlas[i >> 1] >> 4);
                if (nib == 0) continue;
                blend(&c->px[(size_t)yy * (size_t)c->w + (size_t)xx], color, div255(alpha * nib * 17u));
            }
        }
        pen += g->advance64;
    }
    return (int)((pen + 32) >> 6);
}

char *fzgx_text_fit(int font, const char *text, int max_w, char *out, size_t out_size)
{
    static const char ELLIPSIS[] = "\xE2\x80\xA6";   /* U+2026, 3 bytes and the terminator */
    if (out_size == 0) return out;
    if (fzgx_text_width(font, text) <= max_w) {
        size_t n = strlen(text);
        if (n > out_size - 1) n = out_size - 1;
        memcpy(out, text, n);
        out[n] = 0;
        return out;
    }
    if (out_size < sizeof ELLIPSIS) {
        out[0] = 0;
        return out;
    }
    const fzgx_font *f = &fzgx_fonts[font];
    int ell_w = fzgx_text_width(font, ELLIPSIS);
    long pen = 0;
    size_t pos = 0, keep = 0;
    while (text[pos]) {
        int len;
        uint32_t cp = next_cp(text + pos, &len);
        const fzgx_glyph *g = glyph_for(f, cp);
        long next = pen + (g ? g->advance64 : 0);
        if (((next + 32) >> 6) + ell_w > max_w) break;
        pen = next;
        pos += (size_t)len;
        keep = pos;
    }
    while (keep > 0 && keep + sizeof ELLIPSIS > out_size) {   /* the buffer is the tighter limit: cut on a character boundary */
        keep--;
        while (keep > 0 && ((unsigned char)text[keep] & 0xC0) == 0x80) keep--;
    }
    memcpy(out, text, keep);
    memcpy(out + keep, ELLIPSIS, sizeof ELLIPSIS);
    return out;
}
