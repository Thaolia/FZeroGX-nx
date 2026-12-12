#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "paint.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_fail = 1; } } while (0)

#define W 64
#define H 48

/* A canvas of exactly W x H pixels on the heap, so the address sanitizer sees any write or read outside it. */
static fzgx_canvas make(uint32_t fill)
{
    fzgx_canvas c;
    uint32_t *px = malloc((size_t)W * H * sizeof *px);
    for (int i = 0; i < W * H; i++) px[i] = fill;
    fzgx_canvas_init(&c, px, W, H);
    return c;
}

static uint32_t at(const fzgx_canvas *c, int x, int y) { return c->px[y * c->w + x]; }
static int red(uint32_t p) { return (int)(p & 255); }
static int green(uint32_t p) { return (int)((p >> 8) & 255); }
static int blue(uint32_t p) { return (int)((p >> 16) & 255); }

static int near(int a, int b, int tol) { return a >= b - tol && a <= b + tol; }

int main(void)
{
    const uint32_t BLACK = FZGX_RGB(0, 0, 0);

    /* Rectangles: opaque, half transparent, clipped, and partly off the canvas. */
    fzgx_canvas c = make(BLACK);
    fzgx_fill_rect(&c, 10, 10, 5, 5, FZGX_RGB(200, 100, 50));
    CHECK(at(&c, 10, 10) == FZGX_RGB(200, 100, 50));
    CHECK(at(&c, 14, 14) == FZGX_RGB(200, 100, 50));
    CHECK(at(&c, 15, 15) == BLACK && at(&c, 9, 9) == BLACK);
    fzgx_fill_rect(&c, 20, 20, 4, 4, FZGX_RGBA(255, 255, 255, 128));
    CHECK(near(red(at(&c, 21, 21)), 128, 1) && near(blue(at(&c, 21, 21)), 128, 1));
    CHECK((at(&c, 21, 21) >> 24) == 255);                       /* the canvas stays opaque */
    fzgx_fill_rect(&c, -10, -10, 14, 14, FZGX_RGB(1, 2, 3));    /* off the top left corner */
    fzgx_fill_rect(&c, W - 3, H - 3, 20, 20, FZGX_RGB(4, 5, 6));
    CHECK(at(&c, 0, 0) == FZGX_RGB(1, 2, 3) && at(&c, 3, 3) == FZGX_RGB(1, 2, 3) && at(&c, 4, 4) == BLACK);
    CHECK(at(&c, W - 1, H - 1) == FZGX_RGB(4, 5, 6));
    fzgx_canvas_clip(&c, 30, 30, 4, 4);
    fzgx_fill_rect(&c, 0, 0, W, H, FZGX_RGB(9, 9, 9));
    CHECK(at(&c, 30, 30) == FZGX_RGB(9, 9, 9) && at(&c, 33, 33) == FZGX_RGB(9, 9, 9));
    CHECK(at(&c, 29, 30) == BLACK && at(&c, 34, 30) == BLACK && at(&c, 30, 34) == BLACK);
    fzgx_canvas_unclip(&c);
    free(c.px);

    /* Colours. */
    CHECK(fzgx_color_lerp(FZGX_RGB(0, 0, 0), FZGX_RGB(255, 255, 255), 0) == FZGX_RGB(0, 0, 0));
    CHECK(fzgx_color_lerp(FZGX_RGB(0, 0, 0), FZGX_RGB(255, 255, 255), 256) == FZGX_RGB(255, 255, 255));
    CHECK(near(red(fzgx_color_lerp(FZGX_RGB(0, 0, 0), FZGX_RGB(200, 0, 0), 128)), 100, 1));
    CHECK((fzgx_color_alpha(FZGX_RGBA(1, 2, 3, 200), 128) >> 24) == 100);
    CHECK((fzgx_color_alpha(FZGX_RGBA(1, 2, 3, 200), 500) >> 24) == 200);   /* clamped */

    /* A rounded rectangle: the corner pixel stays out, the middle and the straight edges are in, the curve is soft. */
    c = make(BLACK);
    const uint32_t WHITE = FZGX_RGB(255, 255, 255);
    fzgx_fill_round_rect(&c, 4, 4, 40, 30, 10, WHITE);
    CHECK(at(&c, 4, 4) == BLACK);                               /* the corner's own pixel is outside the arc */
    CHECK(at(&c, 24, 19) == WHITE);
    CHECK(at(&c, 24, 4) == WHITE && at(&c, 4, 19) == WHITE && at(&c, 43, 19) == WHITE && at(&c, 24, 33) == WHITE);
    CHECK(at(&c, 3, 19) == BLACK && at(&c, 44, 19) == BLACK);
    int soft = 0;
    for (int y = 4; y < 14; y++) {   /* in the top left corner there are pixels that are neither black nor white */
        for (int x = 4; x < 14; x++) {
            int v = red(at(&c, x, y));
            if (v > 0 && v < 255) soft++;
        }
    }
    CHECK(soft >= 6);
    free(c.px);
    c = make(BLACK);
    fzgx_fill_round_rect(&c, 4, 4, 6, 6, 50, WHITE);            /* the radius is clamped to half the side: a disc */
    CHECK(at(&c, 7, 7) == WHITE && at(&c, 4, 4) == BLACK);
    fzgx_fill_round_rect(&c, 20, 20, 0, 10, 4, WHITE);          /* nothing to draw, nothing written */
    fzgx_fill_round_rect(&c, 20, 20, 10, -3, 4, WHITE);
    CHECK(at(&c, 20, 20) == BLACK);
    free(c.px);

    /* Gradients run from the first colour to the second. */
    c = make(BLACK);
    fzgx_fill_round_rect_vgrad(&c, 0, 0, 20, 21, 0, FZGX_RGB(0, 0, 0), FZGX_RGB(200, 100, 0));
    CHECK(at(&c, 5, 0) == FZGX_RGB(0, 0, 0));
    CHECK(near(red(at(&c, 5, 20)), 200, 1) && near(green(at(&c, 5, 20)), 100, 1));
    CHECK(near(red(at(&c, 5, 10)), 100, 6));
    fzgx_fill_round_rect_hgrad(&c, 30, 0, 21, 10, 0, FZGX_RGB(0, 0, 0), FZGX_RGB(0, 0, 200));
    CHECK(blue(at(&c, 30, 5)) == 0 && near(blue(at(&c, 50, 5)), 200, 1) && near(blue(at(&c, 40, 5)), 100, 6));
    free(c.px);

    /* A stroke leaves the inside alone. */
    c = make(BLACK);
    fzgx_stroke_round_rect(&c, 4, 4, 30, 30, 8, 2, WHITE);
    CHECK(at(&c, 19, 4) == WHITE && at(&c, 19, 5) == WHITE && at(&c, 19, 6) == BLACK);
    CHECK(at(&c, 19, 19) == BLACK);
    CHECK(at(&c, 4, 19) == WHITE && at(&c, 33, 19) == WHITE);
    free(c.px);

    /* A glow brightens the outside of the shape, more near it than far. */
    c = make(BLACK);
    fzgx_glow_round_rect(&c, 20, 20, 10, 10, 2, 8, FZGX_RGBA(255, 255, 255, 160));
    int near_edge = red(at(&c, 19, 25)), far_edge = red(at(&c, 13, 25));
    CHECK(near_edge > far_edge && far_edge > 0);
    CHECK(red(at(&c, 5, 25)) == 0);
    free(c.px);

    /* Circles, triangles, quadrilaterals, a radial light. */
    c = make(BLACK);
    fzgx_fill_circle(&c, 20, 20, 8, WHITE);
    CHECK(at(&c, 20, 20) == WHITE && at(&c, 20, 13) == WHITE && at(&c, 20, 10) == BLACK && at(&c, 12, 12) == BLACK);
    fzgx_fill_triangle(&c, 40, 5, 60, 5, 40, 25, WHITE);
    CHECK(at(&c, 43, 8) == WHITE && at(&c, 58, 22) == BLACK && at(&c, 39, 10) == BLACK);
    int partial = 0;
    for (int y = 0; y < 30; y++) {                              /* the slanted edge is anti-aliased */
        for (int x = 36; x < 64; x++) {
            int v = red(at(&c, x, y));
            if (v > 0 && v < 255) partial++;
        }
    }
    CHECK(partial >= 8);
    free(c.px);
    c = make(BLACK);
    const float quad[8] = { 10, 10, 50, 10, 50, 30, 10, 30 };
    fzgx_fill_quad(&c, quad, WHITE);
    CHECK(at(&c, 10, 10) == WHITE && at(&c, 49, 29) == WHITE && at(&c, 30, 20) == WHITE && at(&c, 9, 10) == BLACK && at(&c, 50, 10) == BLACK);
    const float cw[8] = { 10, 40, 10, 35, 50, 35, 50, 40 };     /* the other winding fills the same way */
    fzgx_fill_quad(&c, cw, WHITE);
    CHECK(at(&c, 30, 37) == WHITE);
    free(c.px);
    c = make(BLACK);
    fzgx_fill_radial(&c, 32, 24, 20, FZGX_RGBA(255, 255, 255, 255));
    CHECK(red(at(&c, 32, 24)) > 240 && red(at(&c, 32, 34)) < red(at(&c, 32, 24)) && red(at(&c, 32, 34)) > 0 && red(at(&c, 32, 44)) == 0);
    fzgx_fill_radial(&c, -100, -100, 20, WHITE);                /* far off the canvas: nothing, and no write */
    free(c.px);

    /* Fonts: the tables are sorted (the lookup is a binary search) and every glyph can be drawn without leaving its atlas. */
    for (int f = 0; f < FZGX_FONT_COUNT; f++) {
        const fzgx_font *font = &fzgx_fonts[f];
        CHECK(font->count > 90 && font->ascent > 0 && font->size > 0);
        for (int i = 1; i < font->count; i++) CHECK(font->glyphs[i - 1].codepoint < font->glyphs[i].codepoint);
        CHECK(fzgx_font_height(f) >= font->size - 2);
    }
    int prev_height = 0;
    for (int f = 0; f < FZGX_FONT_COUNT; f++) {                 /* the faces grow in the order of the enum */
        CHECK(fzgx_font_height(f) >= prev_height);
        prev_height = fzgx_font_height(f);
        c = make(BLACK);
        for (int i = 0; i < fzgx_fonts[f].count; i++) {
            const fzgx_glyph *g = &fzgx_fonts[f].glyphs[i];
            char s[8] = { 0 };
            if (g->codepoint < 0x80) s[0] = (char)g->codepoint;
            else if (g->codepoint < 0x800) { s[0] = (char)(0xC0 | (g->codepoint >> 6)); s[1] = (char)(0x80 | (g->codepoint & 0x3F)); }
            else { s[0] = (char)(0xE0 | (g->codepoint >> 12)); s[1] = (char)(0x80 | ((g->codepoint >> 6) & 0x3F)); s[2] = (char)(0x80 | (g->codepoint & 0x3F)); }
            fzgx_draw_text(&c, f, 2, 30, s, WHITE);
        }
        free(c.px);
    }

    /* Text: widths add up, drawing marks the canvas inside the clip only, a stray byte reads as '?'. */
    CHECK(fzgx_font_height(FZGX_FONT_DISPLAY) > fzgx_font_height(FZGX_FONT_TITLE) && fzgx_font_height(FZGX_FONT_BODY) > fzgx_font_height(FZGX_FONT_SMALL));
    int wa = fzgx_text_width(FZGX_FONT_BODY, "A"), wb = fzgx_text_width(FZGX_FONT_BODY, "B"), wab = fzgx_text_width(FZGX_FONT_BODY, "AB");
    CHECK(wa > 4 && wb > 4 && near(wab, wa + wb, 1));
    CHECK(fzgx_text_width(FZGX_FONT_BODY, "") == 0);
    CHECK(fzgx_text_width(FZGX_FONT_DISPLAY, "A") > fzgx_text_width(FZGX_FONT_SMALL, "A"));
    CHECK(fzgx_text_width(FZGX_FONT_BODY, "\xC2\xB7") > 0 && fzgx_text_width(FZGX_FONT_BODY, "\xE2\x80\xA6") > 0);
    CHECK(fzgx_text_width(FZGX_FONT_BODY, "\xFF") == fzgx_text_width(FZGX_FONT_BODY, "?"));
    CHECK(fzgx_text_width(FZGX_FONT_BODY, "\xC3\xA9") == fzgx_text_width(FZGX_FONT_BODY, "?"));   /* e acute: not in the face */
    CHECK(fzgx_text_width(FZGX_FONT_BODY, "\xE2\x80") == fzgx_text_width(FZGX_FONT_BODY, "??"));    /* a cut sequence: stray bytes */
    c = make(BLACK);
    int end = fzgx_draw_text(&c, FZGX_FONT_BODY, 4, 30, "Hello", WHITE);
    CHECK(end == 4 + fzgx_text_width(FZGX_FONT_BODY, "Hello"));
    int lit = 0;
    for (int i = 0; i < W * H; i++) lit += red(c.px[i]) > 0;
    CHECK(lit > 40);
    CHECK(at(&c, 0, 0) == BLACK && at(&c, W - 1, H - 1) == BLACK);
    free(c.px);
    c = make(BLACK);
    fzgx_canvas_clip(&c, 0, 0, 3, 3);
    fzgx_draw_text(&c, FZGX_FONT_BODY, 4, 30, "Hello", WHITE);
    lit = 0;
    for (int i = 0; i < W * H; i++) lit += red(c.px[i]) > 0;
    CHECK(lit == 0);                                            /* all outside the clip */
    free(c.px);
    c = make(BLACK);
    fzgx_draw_text(&c, FZGX_FONT_DISPLAY, -20, 20, "Wide text off the edge", WHITE);   /* partly off every side: no write outside */
    fzgx_draw_text(&c, FZGX_FONT_DISPLAY, 30, H + 30, "Below", WHITE);
    fzgx_draw_text(&c, FZGX_FONT_DISPLAY, W - 5, 20, "Right", WHITE);
    free(c.px);

    /* Fitting text: whole when it fits, cut with an ellipsis that fits otherwise, never past the buffer. */
    char out[64];
    const char *long_text = "A very long line of text that cannot fit in a narrow box";
    CHECK(!strcmp(fzgx_text_fit(FZGX_FONT_BODY, "short", 200, out, sizeof out), "short"));
    fzgx_text_fit(FZGX_FONT_BODY, long_text, 150, out, sizeof out);
    CHECK(fzgx_text_width(FZGX_FONT_BODY, out) <= 150);
    CHECK(strlen(out) > 5 && !strcmp(out + strlen(out) - 3, "\xE2\x80\xA6"));
    CHECK(!strncmp(out, long_text, strlen(out) - 3));
    fzgx_text_fit(FZGX_FONT_BODY, long_text, 4, out, sizeof out);          /* nothing fits: just the ellipsis, or nothing */
    CHECK(!strcmp(out, "\xE2\x80\xA6") || out[0] == 0);
    char tiny[6];
    fzgx_text_fit(FZGX_FONT_BODY, long_text, 100000, tiny, sizeof tiny);   /* fits the box, not the buffer */
    CHECK(!strcmp(tiny, "A ver"));
    fzgx_text_fit(FZGX_FONT_BODY, long_text, 150, tiny, sizeof tiny);      /* cut by the buffer on a character boundary */
    CHECK(strlen(tiny) <= 5 && fzgx_text_width(FZGX_FONT_BODY, tiny) <= 150);
    char two[3];
    fzgx_text_fit(FZGX_FONT_BODY, long_text, 150, two, sizeof two);        /* no room for an ellipsis: an empty string */
    CHECK(two[0] == 0);
    fzgx_text_fit(FZGX_FONT_BODY, long_text, 150, out, 0);                 /* no buffer: untouched */
    fzgx_text_fit(FZGX_FONT_BODY, "x\xC2\xB7y long long long long long", 40, out, sizeof out);   /* a two-byte character cut in two never happens */
    for (size_t i = 0; out[i]; i++) CHECK(((unsigned char)out[i] & 0xC0) != 0x80 || i > 0);
    CHECK(fzgx_text_width(FZGX_FONT_BODY, out) <= 40);

    if (g_fail) return 1;
    puts("test_paint: OK");
    return 0;
}
