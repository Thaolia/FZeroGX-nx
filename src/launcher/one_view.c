#include "one_view.h"

#include <string.h>

enum { TWO_STACKED = 1, TWO_SIDE_BY_SIDE = 2, VIEW_COUNT_AT = 0x49, CAMERA_BYTES = 0x1FC, ASPECT_AT = 0x0C };

static uint8_t g_turned_from; /* the mode turned into quarters, 0: none; set at the same ticks on both consoles */

/* The game gave a stacked view twice the screen's aspect ratio and a side-by-side one half of it. */
static void scale_aspects(uint8_t *cameras, float by)
{
    for (int i = 0; i < 2; i++) {
        float aspect;
        memcpy(&aspect, cameras + i * CAMERA_BYTES + ASPECT_AT, sizeof aspect);
        aspect *= by;
        memcpy(cameras + i * CAMERA_BYTES + ASPECT_AT, &aspect, sizeof aspect);
    }
}

void fzgx_one_view_layout(uint8_t *manager, uint8_t *cameras, int racing)
{
    if (!manager || !cameras) return;
    const uint8_t mode = manager[FZGX_VIEW_MODE_AT];
    if (mode != FZGX_VIEWS_QUARTERS && g_turned_from) g_turned_from = 0; /* the game chose a layout itself */
    if (racing && (mode == TWO_STACKED || mode == TWO_SIDE_BY_SIDE)) {
        scale_aspects(cameras, mode == TWO_STACKED ? 0.5f : 2.0f);
        g_turned_from = mode;
        manager[VIEW_COUNT_AT] = 2;
        manager[FZGX_VIEW_MODE_AT] = FZGX_VIEWS_QUARTERS;
    } else if (!racing && g_turned_from) {
        scale_aspects(cameras, g_turned_from == TWO_STACKED ? 2.0f : 0.5f);
        manager[FZGX_VIEW_MODE_AT] = g_turned_from;
        g_turned_from = 0;
    }
}

/* The display, after FZGX-Native's views.c (CC0). Sprite positions are on the game's 640x480 screen. */
enum {
    GLYPH = 0x400000,       /* flags: a character of a font, its image is no picture number */
    PIXELS = 0x800000,      /* drawn from pixels, not from a picture */
    WIDE_ANCHOR = 0x8000000, /* on a wide screen the width shrinks towards wide_anchor_x */
    RACE_GROUP = 0x94,      /* picture numbers of the race display */
    ENERGY_LIGHT0 = 0x940F, ENERGY_LIGHT6 = 0x9415, REVERSE = 0x9435, CHECK_MARK = 0x944F, PARTITION = 0x9457, MASK_4P = 0x9458
};

static void shrink(fzgx_sprite *p, float scale, float x, float y)
{
    p->x = x + (p->x - x) * scale;
    p->y = y + (p->y - y) * scale;
    p->scale_x *= scale;
    p->scale_y *= scale;
    if (p->flags & WIDE_ANCHOR) p->wide_anchor_x = x + (p->wide_anchor_x - x) * scale;
}

/* A quarter twice as large fills the screen, but its display is made for a small part of it: then it gets the size
 * and the margins it has for one player. */
static void enlarge(fzgx_sprite *p, int view)
{
    const float left = view & 1 ? 320.0f : 0.0f, top = view & 2 ? 240.0f : 0.0f;
    const uint32_t image = p->flags & GLYPH ? 0 : p->image;
    p->x = (p->x - left) * 2.0f;
    p->y = (p->y - top) * 2.0f;
    p->scale_x *= 2.0f;
    p->scale_y *= 2.0f;
    if (p->flags & WIDE_ANCHOR) p->wide_anchor_x = (p->wide_anchor_x - left) * 2.0f;
    if (p->flags & WIDE_ANCHOR && image >> 8 == RACE_GROUP) /* in a corner: energy, lap, place, speed */
        shrink(p, 0.6f, p->wide_anchor_x > 320.0f ? 570.0f : 73.0f, p->y < 240.0f ? 5.0f : 470.0f);
    else if (image == CHECK_MARK || image == REVERSE) shrink(p, 0.625f, p->x, p->y);
    else shrink(p, 0.625f, 320.0f, 150.0f); /* messages */
}

void fzgx_one_view_hud(fzgx_sprite *sprites, unsigned count, const fzgx_view_range *ranges, unsigned nranges, int own)
{
    unsigned done = 0;
    for (unsigned i = 0; i < count; i++) {
        fzgx_sprite *p = &sprites[i];
        if (!(p->flags & (GLYPH | PIXELS)) && (p->image == PARTITION || p->image == MASK_4P)) p->alpha = 0.0f;
    }
    for (unsigned r = 0; r < nranges; r++) {
        for (unsigned i = ranges[r].first; i < ranges[r].end && i < count; i++) {
            fzgx_sprite *p = &sprites[i];
            if (p->alpha == 0.0f) continue;
            if (ranges[r].view != own) p->alpha = 0.0f;
            else enlarge(p, own);
        }
        if (ranges[r].end > done) done = ranges[r].end;
    }
    /* Drawn after all views but belonging to one: the energy lights and the wrong-way sign, told apart by place. */
    for (unsigned i = done; i < count; i++) {
        fzgx_sprite *p = &sprites[i];
        if (p->flags & (GLYPH | PIXELS)) continue;
        if (p->image != REVERSE && (p->image < ENERGY_LIGHT0 || p->image > ENERGY_LIGHT6)) continue;
        const int view = (p->x >= 320.0f) | (p->y >= 240.0f) << 1;
        if (view == own) enlarge(p, view);
        else p->alpha = 0.0f;
    }
}
