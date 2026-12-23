#include "menu_view.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* ---- palette ---- */
#define C_TEXT      FZGX_RGB(238, 242, 255)
#define C_DIM       FZGX_RGB(141, 155, 200)
#define C_DIMMER    FZGX_RGB(93, 106, 150)
#define C_CYAN      FZGX_RGB(34, 211, 238)
#define C_BLUE      FZGX_RGB(59, 130, 246)
#define C_GOOD      FZGX_RGB(74, 222, 128)
#define C_WARN      FZGX_RGB(251, 191, 36)
#define C_BAD       FZGX_RGB(248, 113, 113)
#define C_INK       FZGX_RGB(8, 14, 32)

/* ---- geometry ---- */
#define HEADER_LINE_Y 122
#define FOOT_BASE 702

typedef struct list_geom {
    int x, y, w, step, row_h, visible;
} list_geom;

static list_geom geometry(int screen)
{
    if (screen == FZGX_SCREEN_DEBUG) return (list_geom){ 64, 144, 1152, 32, 28, 14 };
    return (list_geom){ 496, 148, 720, 42, 38, 11 };
}

static float target_scroll(const fzgx_view *v)
{
    if (v->screen != FZGX_SCREEN_DEBUG) return 0;
    list_geom g = geometry(v->screen);
    float max_first = (float)(v->nrows - g.visible);
    if (max_first < 0) max_first = 0;
    float first = (float)v->selected - (float)(g.visible - 1) / 2.0f;
    return first < 0 ? 0 : first > max_first ? max_first : first;
}

void fzgx_view_anim_reset(fzgx_view_anim *a, const fzgx_view *v)
{
    a->pos = (float)v->selected;
    a->scroll = target_scroll(v);
    a->started = true;
}

bool fzgx_view_anim_step(fzgx_view_anim *a, const fzgx_view *v, int dt_ms)
{
    if (!a->started) {
        fzgx_view_anim_reset(a, v);
        return false;
    }
    float k = 1.0f - expf(-(float)dt_ms / 55.0f);
    float want_pos = (float)v->selected, want_scroll = target_scroll(v);
    a->pos += (want_pos - a->pos) * k;
    a->scroll += (want_scroll - a->scroll) * k;
    bool moving = false;
    if (fabsf(want_pos - a->pos) < 0.01f) a->pos = want_pos; else moving = true;
    if (fabsf(want_scroll - a->scroll) < 0.01f) a->scroll = want_scroll; else moving = true;
    return moving;
}

/* ---- small helpers ---- */

static uint32_t tone_color(int tone)
{
    switch (tone) {
    case FZGX_TONE_DIM: return C_DIM;
    case FZGX_TONE_GOOD: return C_GOOD;
    case FZGX_TONE_WARN: return C_WARN;
    case FZGX_TONE_BAD: return C_BAD;
    default: return C_TEXT;
    }
}

/* The baseline that centres a line of this face in a box of height h whose top is y. */
static int centered_base(int font, int y, int h)
{
    return y + (h - fzgx_font_height(font)) / 2 + fzgx_font_ascent(font) - 1;
}

static int text_right(fzgx_canvas *c, int font, int right, int base, const char *text, uint32_t color)
{
    int w = fzgx_text_width(font, text);
    fzgx_draw_text(c, font, right - w, base, text, color);
    return right - w;
}

static void text_center(fzgx_canvas *c, int font, int cx, int base, const char *text, uint32_t color)
{
    fzgx_draw_text(c, font, cx - fzgx_text_width(font, text) / 2, base, text, color);
}

static void fit_text(fzgx_canvas *c, int font, int x, int base, int max_w, const char *text, uint32_t color)
{
    char buf[256];
    fzgx_draw_text(c, font, x, base, fzgx_text_fit(font, text, max_w, buf, sizeof buf), color);
}

static void panel(fzgx_canvas *c, int x, int y, int w, int h, int r)
{
    fzgx_glow_round_rect(c, x, y + 6, w, h, r, 18, FZGX_RGBA(0, 0, 0, 150));
    fzgx_fill_round_rect_vgrad(c, x, y, w, h, r, FZGX_RGBA(27, 40, 82, 238), FZGX_RGBA(15, 23, 50, 242));
    fzgx_stroke_round_rect(c, x, y, w, h, r, 1, FZGX_RGBA(76, 98, 172, 150));
}

static void caption(fzgx_canvas *c, int x, int y, const char *text)
{
    fzgx_draw_text(c, FZGX_FONT_SMALL, x, y, text, C_DIMMER);
}

/* A pill with text; returns its width. */
static int chip(fzgx_canvas *c, int x, int y, const char *text, uint32_t bg, uint32_t fg)
{
    int w = fzgx_text_width(FZGX_FONT_SMALL, text) + 22;
    fzgx_fill_round_rect(c, x, y, w, 26, 13, bg);
    fzgx_draw_text(c, FZGX_FONT_SMALL, x + 11, centered_base(FZGX_FONT_SMALL, y, 26), text, fg);
    return w;
}

static void chevron(fzgx_canvas *c, int cx, int cy, int dir, uint32_t color)
{
    float s = 7.0f;
    if (dir > 0)
        fzgx_fill_triangle(c, (float)cx - s * 0.6f, (float)cy - s, (float)cx - s * 0.6f, (float)cy + s, (float)cx + s * 0.9f, (float)cy, color);
    else
        fzgx_fill_triangle(c, (float)cx + s * 0.6f, (float)cy - s, (float)cx + s * 0.6f, (float)cy + s, (float)cx - s * 0.9f, (float)cy, color);
}

/* ---- backdrop ---- */

void fzgx_view_paint_background(fzgx_canvas *bg)
{
    fzgx_canvas_unclip(bg);
    fzgx_fill_vgradient(bg, 0, 0, bg->w, bg->h, FZGX_RGB(8, 13, 32), FZGX_RGB(14, 24, 56));
    fzgx_fill_radial(bg, 180, 760, 760, FZGX_RGBA(34, 211, 238, 60));
    fzgx_fill_radial(bg, 1160, 40, 620, FZGX_RGBA(192, 38, 211, 54));
    fzgx_fill_radial(bg, 760, 380, 520, FZGX_RGBA(59, 130, 246, 22));
    /* Speed streaks: slanted bars, brighter towards the lower right. */
    static const struct { float x, y, len, thick; int alpha; } STREAK[] = {
        { 40, 700, 520, 6, 26 },  { 210, 640, 760, 3, 22 },  { 420, 720, 880, 9, 18 }, { 120, 540, 640, 2, 20 },
        { 700, 710, 700, 5, 22 }, { 900, 560, 600, 3, 18 },  { 560, 410, 520, 2, 14 },  { 980, 700, 420, 8, 24 },
        { 20, 300, 420, 2, 14 },  { 760, 250, 500, 3, 12 },
    };
    const float slope = 0.42f;
    for (size_t i = 0; i < sizeof STREAK / sizeof STREAK[0]; i++) {
        float x = STREAK[i].x, y = STREAK[i].y, l = STREAK[i].len, t = STREAK[i].thick;
        const float quad[8] = { x, y, x + l, y - l * slope, x + l, y - l * slope + t, x, y + t };
        fzgx_fill_quad(bg, quad, FZGX_RGBA(190, 235, 255, STREAK[i].alpha));
    }
}

/* ---- static layer: the panels of a screen, which do not change while it is up ---- */

void fzgx_view_paint_static(fzgx_canvas *layer, const fzgx_canvas *bg, int screen)
{
    fzgx_canvas_unclip(layer);
    fzgx_canvas_copy(layer, bg);
    fzgx_fill_round_rect_hgrad(layer, 48, HEADER_LINE_Y, 1184, 3, 1, FZGX_RGBA(34, 211, 238, 235), FZGX_RGBA(34, 211, 238, 0));
    if (screen == FZGX_SCREEN_MAIN) {
        panel(layer, 48, 140, 400, 232, 20);
        panel(layer, 48, 388, 400, 126, 20);
        panel(layer, 48, 530, 400, 120, 20);
        panel(layer, 480, 140, 752, 480, 22);
    } else if (screen == FZGX_SCREEN_DEBUG) {
        panel(layer, 48, 132, 1184, 468, 22);
    } else {
        panel(layer, 200, 220, 880, 250, 22);
    }
}

/* ---- header and footer ---- */

static void draw_header(fzgx_canvas *c, const fzgx_view *v)
{
    int x = 48;
    x = fzgx_draw_text(c, FZGX_FONT_DISPLAY, x, 80, "FZeroGX", C_TEXT);
    fzgx_draw_text(c, FZGX_FONT_DISPLAY, x + 2, 80, "-nx", C_CYAN);
    const char *sub = v->screen == FZGX_SCREEN_DEBUG ? "Debug options" : v->screen == FZGX_SCREEN_NOTICE ? "" : "Native port launcher";
    fzgx_draw_text(c, FZGX_FONT_BODY, 50, 110, sub, C_DIM);
    char buf[128];
    fzgx_text_fit(FZGX_FONT_SMALL, v->build, 560, buf, sizeof buf);
    text_right(c, FZGX_FONT_SMALL, 1232, 58, buf, C_DIMMER);
}

static void dpad_glyph(fzgx_canvas *c, int cx, int cy, int vertical)
{
    fzgx_fill_round_rect(c, cx - 15, cy - 15, 30, 30, 8, FZGX_RGBA(60, 78, 140, 255));
    float a = 4.0f, d = 8.0f;
    if (vertical) {
        fzgx_fill_triangle(c, (float)cx, (float)cy - d - 3, (float)cx - a - 1, (float)cy - 2, (float)cx + a + 1, (float)cy - 2, C_TEXT);
        fzgx_fill_triangle(c, (float)cx, (float)cy + d + 3, (float)cx - a - 1, (float)cy + 2, (float)cx + a + 1, (float)cy + 2, C_TEXT);
    } else {
        fzgx_fill_triangle(c, (float)cx - d - 3, (float)cy, (float)cx - 2, (float)cy - a - 1, (float)cx - 2, (float)cy + a + 1, C_TEXT);
        fzgx_fill_triangle(c, (float)cx + d + 3, (float)cy, (float)cx + 2, (float)cy - a - 1, (float)cx + 2, (float)cy + a + 1, C_TEXT);
    }
}

static void button_glyph(fzgx_canvas *c, int cx, int cy, const char *letter)
{
    fzgx_fill_circle(c, cx, cy, 15, FZGX_RGBA(60, 78, 140, 255));
    text_center(c, FZGX_FONT_BODY, cx, centered_base(FZGX_FONT_BODY, cy - 15, 30), letter, C_TEXT);
}

enum { HINT_UPDOWN, HINT_LEFTRIGHT, HINT_BUTTON };

static int hint(fzgx_canvas *c, int x, int kind, const char *letter, const char *label)
{
    int cy = FOOT_BASE - 8;
    if (kind == HINT_BUTTON) button_glyph(c, x + 15, cy, letter);
    else dpad_glyph(c, x + 15, cy, kind == HINT_UPDOWN);
    int tx = x + 38;
    fzgx_draw_text(c, FZGX_FONT_BODY, tx, FOOT_BASE, label, C_DIM);
    return tx + fzgx_text_width(FZGX_FONT_BODY, label) + 30;
}

static void draw_footer(fzgx_canvas *c, const fzgx_view *v)
{
    int x = 48;
    if (v->screen == FZGX_SCREEN_NOTICE) {
        if (v->cancel) hint(c, x, HINT_BUTTON, "B", "Cancel");
        else if (v->progress_total > 0 && v->progress_done < v->progress_total) hint(c, x, HINT_BUTTON, "B", "Hold to stop");
        else if (v->progress_total > 0) hint(c, x, HINT_BUTTON, "A", "Back");
        else hint(c, x, HINT_BUTTON, "+", "Quit");
        return;
    }
    const fzgx_view_row *row = v->selected >= 0 && v->selected < v->nrows ? &v->rows[v->selected] : NULL;
    x = hint(c, x, HINT_UPDOWN, NULL, "Select");
    x = hint(c, x, HINT_LEFTRIGHT, NULL, "Change");
    if (v->screen == FZGX_SCREEN_DEBUG) {
        x = hint(c, x, HINT_BUTTON, "B", "Back");
    } else {
        const char *a = !row ? "Confirm" : row->kind == FZGX_ROW_START ? "Start game" : row->kind == FZGX_ROW_OPEN ? "Open" : "Next";
        x = hint(c, x, HINT_BUTTON, "A", a);
    }
    hint(c, x, HINT_BUTTON, "+", "Quit");
    text_right(c, FZGX_FONT_SMALL, 1232, FOOT_BASE, "Hold Minus for 3 s to quit, in the game too", C_DIMMER);
}

/* ---- the list ---- */

static void row_value_color(const fzgx_view_row *r, int selected, uint32_t *color)
{
    *color = r->enabled ? tone_color(r->tone) : C_DIMMER;
    if (!selected && r->tone == FZGX_TONE_NORMAL && r->enabled) *color = FZGX_RGB(214, 222, 246);
}

static void draw_start_row(fzgx_canvas *c, const list_geom *g, const fzgx_view_row *r, int y, int selected)
{
    int x = g->x, w = g->w, h = g->row_h;
    uint32_t text = C_TEXT;
    if (!r->enabled) {
        fzgx_fill_round_rect(c, x, y, w, h, 14, FZGX_RGBA(60, 70, 100, 110));
        text = C_DIMMER;
    } else if (selected) {
        fzgx_glow_round_rect(c, x, y, w, h, 14, 18, FZGX_RGBA(255, 140, 40, 150));
        fzgx_fill_round_rect_vgrad(c, x, y, w, h, 14, FZGX_RGB(255, 178, 52), FZGX_RGB(255, 104, 28));
        text = FZGX_RGB(255, 255, 255);
    } else {
        fzgx_fill_round_rect_hgrad(c, x, y, w, h, 14, FZGX_RGBA(255, 159, 28, 70), FZGX_RGBA(255, 107, 26, 40));
        fzgx_stroke_round_rect(c, x, y, w, h, 14, 1, FZGX_RGBA(255, 150, 60, 130));
        text = FZGX_RGB(255, 200, 130);
    }
    int cy = y + h / 2, base = centered_base(FZGX_FONT_BOLD, y, h);
    int tw = fzgx_text_width(FZGX_FONT_BOLD, r->label), left = x + w / 2 - (tw + 30) / 2;
    fzgx_fill_triangle(c, (float)left, (float)cy - 9, (float)left, (float)cy + 9, (float)left + 16, (float)cy, text);
    fzgx_draw_text(c, FZGX_FONT_BOLD, left + 30, base, r->label, text);
    if (!r->enabled && r->value[0]) text_right(c, FZGX_FONT_SMALL, x + w - 24, centered_base(FZGX_FONT_SMALL, y, h), r->value, C_DIMMER);
}

static void draw_list(fzgx_canvas *c, const fzgx_view *v, const fzgx_view_anim *a)
{
    list_geom g = geometry(v->screen);
    int small = v->screen == FZGX_SCREEN_DEBUG;
    int label_font = small ? FZGX_FONT_SMALL : FZGX_FONT_BODY, value_font = small ? FZGX_FONT_SMALL : FZGX_FONT_BOLD;
    fzgx_canvas_clip(c, g.x - 30, g.y - 8, g.w + 60, g.visible * g.step + 8);

    float scroll = a ? a->scroll : target_scroll(v), pos = a ? a->pos : (float)v->selected;
    int hl_y = g.y + (int)lroundf((pos - scroll) * (float)g.step);
    const fzgx_view_row *sel = v->selected >= 0 && v->selected < v->nrows ? &v->rows[v->selected] : NULL;
    if (!sel || sel->kind != FZGX_ROW_START || !sel->enabled) {
        fzgx_glow_round_rect(c, g.x, hl_y, g.w, g.row_h, 12, 16, FZGX_RGBA(34, 211, 238, 120));
        fzgx_fill_round_rect_hgrad(c, g.x, hl_y, g.w, g.row_h, 12, FZGX_RGBA(34, 211, 238, 78), FZGX_RGBA(59, 130, 246, 36));
        fzgx_stroke_round_rect(c, g.x, hl_y, g.w, g.row_h, 12, 2, FZGX_RGBA(34, 211, 238, 230));
    }
    for (int i = 0; i < v->nrows; i++) {
        int y = g.y + (int)lroundf(((float)i - scroll) * (float)g.step);
        if (y < g.y - g.step || y > g.y + g.visible * g.step) continue;
        const fzgx_view_row *r = &v->rows[i];
        int selected = i == v->selected;
        if (r->kind == FZGX_ROW_START) {
            draw_start_row(c, &g, r, y, selected);
            continue;
        }
        int base = centered_base(label_font, y, g.row_h);
        fzgx_draw_text(c, label_font, g.x + 24, base, r->label, selected ? C_TEXT : C_DIM);
        int right = g.x + g.w - 52, lw = fzgx_text_width(label_font, r->label);
        uint32_t vc;
        row_value_color(r, selected, &vc);
        char buf[160];
        int max_w = g.w - 24 - lw - 52 - 40;
        fzgx_text_fit(value_font, r->value, max_w, buf, sizeof buf);
        int left = text_right(c, value_font, right, centered_base(value_font, y, g.row_h), buf, vc);
        int cy = y + g.row_h / 2;
        if (r->kind == FZGX_ROW_CYCLE && selected) {
            chevron(c, left - 20, cy, -1, C_CYAN);
            chevron(c, right + 22, cy, 1, C_CYAN);
        } else if (r->kind == FZGX_ROW_OPEN) {
            chevron(c, right + 22, cy, 1, selected ? C_CYAN : C_DIMMER);
        }
    }
    fzgx_canvas_unclip(c);
}

/* ---- the main screen's side panels ---- */

static void draw_disc_card(fzgx_canvas *c, const fzgx_view *v)
{
    const int x = 48, y = 140, w = 400;
    caption(c, x + 26, y + 36, "DISC");
    if (!v->has_disc) {
        fzgx_fill_circle(c, x + 44, y + 98, 18, FZGX_RGBA(251, 191, 36, 60));
        text_center(c, FZGX_FONT_BOLD, x + 44, centered_base(FZGX_FONT_BOLD, y + 80, 36), "!", C_WARN);
        fzgx_draw_text(c, FZGX_FONT_TITLE, x + 76, y + 92, "No disc found", C_TEXT);
        fit_text(c, FZGX_FONT_SMALL, x + 26, y + 150, w - 52, "Put a disc folder (fzgx_disc.py extract) or an", C_DIM);
        fit_text(c, FZGX_FONT_SMALL, x + 26, y + 174, w - 52, "ISO or GCM image in sdmc:/switch/fzerogx/", C_DIM);
        return;
    }
    if (v->disc_count > 1) {
        char n[32];
        snprintf(n, sizeof n, "%d / %d", v->disc_index + 1, v->disc_count);
        text_right(c, FZGX_FONT_SMALL, x + w - 26, y + 36, n, C_DIM);
    }
    fzgx_draw_text(c, FZGX_FONT_TITLE, x + 26, y + 92, v->game_id, C_TEXT);
    int bw = fzgx_text_width(FZGX_FONT_SMALL, v->region) + 26;
    fzgx_fill_round_rect_hgrad(c, x + w - 26 - bw, y + 62, bw, 30, 15, C_CYAN, C_BLUE);
    text_center(c, FZGX_FONT_SMALL, x + w - 26 - bw / 2, centered_base(FZGX_FONT_SMALL, y + 62, 30), v->region, C_INK);
    char line[160];
    if (v->disc_ok) snprintf(line, sizeof line, "F-Zero GX  \xC2\xB7  revision %d", v->revision);
    else snprintf(line, sizeof line, "Needs the %s NRO", v->region);
    fzgx_draw_text(c, FZGX_FONT_BODY, x + 26, y + 134, line, v->disc_ok ? FZGX_RGB(214, 222, 246) : C_WARN);
    fit_text(c, FZGX_FONT_SMALL, x + 26, y + 164, w - 52, v->file, C_DIM);
    int cx = x + 26;
    cx += chip(c, cx, y + 186, v->kind, FZGX_RGBA(76, 98, 172, 120), C_TEXT) + 8;
    if (!v->disc_ok) cx += chip(c, cx, y + 186, "Not for this NRO", FZGX_RGBA(251, 191, 36, 50), C_WARN) + 8;
    if (v->has_le) chip(c, cx, y + 186, "LE data", FZGX_RGBA(74, 222, 128, 50), C_GOOD);
}

static void draw_card_panel(fzgx_canvas *c, const fzgx_view *v)
{
    const int x = 48, y = 388, w = 400;
    caption(c, x + 26, y + 36, "MEMORY CARD A");
    if (!v->has_disc) {
        fzgx_draw_text(c, FZGX_FONT_BODY, x + 26, y + 72, "Waiting for a disc", C_DIMMER);
        return;
    }
    fit_text(c, FZGX_FONT_BODY, x + 26, y + 70, w - 52, v->card_file, FZGX_RGB(214, 222, 246));
    int bx = x + 26, bw = w - 52;
    fzgx_fill_round_rect(c, bx, y + 84, bw, 10, 5, FZGX_RGBA(8, 14, 34, 200));
    char t[128];
    if (v->card_state == 1) {
        int used = v->card_blocks > 0 ? v->card_blocks - v->card_free : 0;
        int fill = v->card_blocks > 0 ? bw * used / v->card_blocks : 0;
        if (fill > 0) fzgx_fill_round_rect_hgrad(c, bx, y + 84, fill < 10 ? 10 : fill, 10, 5, C_CYAN, C_BLUE);
        snprintf(t, sizeof t, "%d blocks  \xC2\xB7  %d free", v->card_blocks, v->card_free);
        fzgx_draw_text(c, FZGX_FONT_SMALL, x + 26, y + 116, t, C_DIM);
    } else if (v->card_state == 0) {
        fzgx_draw_text(c, FZGX_FONT_SMALL, x + 26, y + 116, "Missing: created when the game starts", C_WARN);
    } else {
        snprintf(t, sizeof t, "Unreadable (error %d), not touched", v->card_state);
        fzgx_draw_text(c, FZGX_FONT_SMALL, x + 26, y + 116, t, C_BAD);
    }
}

static void draw_players(fzgx_canvas *c, const fzgx_view *v)
{
    const int x = 48, y = 530;
    caption(c, x + 26, y + 36, "PLAYERS");
    for (int i = 0; i < 4; i++) {
        int cx = x + 26 + (i % 2) * 182, cy = y + 68 + (i / 2) * 32;
        fzgx_fill_circle(c, cx + 6, cy, 6, v->player_on[i] ? C_GOOD : FZGX_RGBA(93, 106, 150, 160));
        char t[64];
        snprintf(t, sizeof t, "P%d  %s", i + 1, v->players[i][0] ? v->players[i] : "-");
        fit_text(c, FZGX_FONT_SMALL, cx + 22, cy + 6, 150, t, v->player_on[i] ? FZGX_RGB(214, 222, 246) : C_DIMMER);
    }
}

static void draw_toast(fzgx_canvas *c, const fzgx_view *v)
{
    if (!v->message[0]) return;
    const int x = 480, y = 628, w = 752, h = 36;
    fzgx_fill_round_rect(c, x, y, w, h, 18, FZGX_RGBA(251, 191, 36, 40));
    fzgx_stroke_round_rect(c, x, y, w, h, 18, 1, FZGX_RGBA(251, 191, 36, 170));
    fit_text(c, FZGX_FONT_SMALL, x + 20, centered_base(FZGX_FONT_SMALL, y, h), w - 40, v->message, C_WARN);
}

/* ---- the screens ---- */

static void draw_debug_notes(fzgx_canvas *c, const fzgx_view *v)
{
    for (int i = 0; i < v->nnotes && i < 4; i++)
        fit_text(c, FZGX_FONT_SMALL, 52, 628 + i * 24, 1180, v->notes[i], C_DIMMER);
}

static void draw_notice(fzgx_canvas *c, const fzgx_view *v)
{
    fit_text(c, FZGX_FONT_TITLE, 236, 276, 808, v->nnotes ? v->notes[0] : "", C_TEXT);
    for (int i = 1; i < v->nnotes && i < 4; i++)
        fit_text(c, FZGX_FONT_BODY, 236, 276 + i * 40, 808, v->notes[i], C_DIM);
    if (v->progress_total > 0) {
        const int bx = 236, bw = 808, by = 424;
        int done = v->progress_done < 0 ? 0 : v->progress_done > v->progress_total ? v->progress_total : v->progress_done;
        int fill = (int)((long)bw * done / v->progress_total);
        fzgx_fill_round_rect(c, bx, by, bw, 14, 7, FZGX_RGBA(8, 14, 34, 220));
        if (fill > 0) fzgx_fill_round_rect_hgrad(c, bx, by, fill < 14 ? 14 : fill, 14, 7, C_CYAN, C_BLUE);
    }
}

static void draw_quit(fzgx_canvas *c, const fzgx_view *v)
{
    fzgx_fill_rect(c, 0, 0, c->w, c->h, FZGX_RGBA(4, 8, 20, 175));
    const int w = 600, h = 190, x = (c->w - w) / 2, y = (c->h - h) / 2;
    fzgx_glow_round_rect(c, x, y + 6, w, h, 24, 22, FZGX_RGBA(0, 0, 0, 190));
    fzgx_fill_round_rect_vgrad(c, x, y, w, h, 24, FZGX_RGB(33, 47, 94), FZGX_RGB(19, 29, 62));
    fzgx_stroke_round_rect(c, x, y, w, h, 24, 2, FZGX_RGBA(251, 191, 36, 220));
    int total = v->quit_total_ms > 0 ? v->quit_total_ms : 3000;
    int left = v->quit_left_ms > total ? total : v->quit_left_ms;
    char t[64];
    snprintf(t, sizeof t, "Quitting in %d s", (left + 999) / 1000);
    text_center(c, FZGX_FONT_TITLE, c->w / 2, y + 66, t, C_TEXT);
    const int bx = x + 56, bw = w - 112, by = y + 94;
    fzgx_fill_round_rect(c, bx, by, bw, 16, 8, FZGX_RGBA(8, 14, 34, 220));
    int fill = bw * (total - left) / total;
    if (fill > 0) fzgx_fill_round_rect_hgrad(c, bx, by, fill < 16 ? 16 : fill, 16, 8, FZGX_RGB(255, 200, 70), FZGX_RGB(255, 120, 30));
    text_center(c, FZGX_FONT_BODY, c->w / 2, y + 152, "Let go of Minus to cancel", C_DIM);
}

void fzgx_view_draw(fzgx_canvas *dst, const fzgx_canvas *layer, const fzgx_view *v, const fzgx_view_anim *a)
{
    fzgx_canvas_unclip(dst);
    fzgx_canvas_copy(dst, layer);
    draw_header(dst, v);
    if (v->screen == FZGX_SCREEN_MAIN) {
        draw_disc_card(dst, v);
        draw_card_panel(dst, v);
        draw_players(dst, v);
        draw_list(dst, v, a);
        draw_toast(dst, v);
    } else if (v->screen == FZGX_SCREEN_DEBUG) {
        draw_list(dst, v, a);
        draw_debug_notes(dst, v);
    } else {
        draw_notice(dst, v);
    }
    draw_footer(dst, v);
    if (v->quit_left_ms >= 0) draw_quit(dst, v);
}
