/* One player per screen in online play: both consoles lay the game's two views out as quarters of the screen, which
 * have the screen's shape, and each renderer shows its own quarter on the whole screen (fzgx_fr_one_view). The
 * change of layout is the same on both, so their memory stays equal. After FZGX-Native's views.c (CC0). */
#ifndef FZGX_ONE_VIEW_H
#define FZGX_ONE_VIEW_H

#include <stddef.h>
#include <stdint.h>

/* One sprite of the game's buffer (include/font.h of the decomp, FontDrawPacket). */
typedef struct fzgx_sprite {
    uint32_t image;
    float x, y, z, scale_x, scale_y, u0, v0, u1, v1;
    int16_t rotation_z, rotation_y;
    float alpha;
    uint32_t flags;
    float wide_anchor_x;
    uint8_t color[4], color_add[4];
    uint32_t format;
    uint16_t width, height;
    void *pixels, *mask, *callback;
    float callback_param;
} fzgx_sprite;
_Static_assert(sizeof(fzgx_sprite) == 104 && offsetof(fzgx_sprite, alpha) == 44 && offsetof(fzgx_sprite, pixels) == 72,
               "the game's sprite packet");

/* The sprites first to end (excluded) of the buffer were drawn by view `view`. */
typedef struct fzgx_view_range { uint16_t first, end; uint8_t view; } fzgx_view_range;

/* Before the buffer is drawn, with view `own` on the whole screen: its display is enlarged, the other views' and
 * the lines between views are hidden. The caller puts the buffer back afterwards: it is the game's memory. */
void fzgx_one_view_hud(fzgx_sprite *sprites, unsigned count, const fzgx_view_range *ranges, unsigned nranges, int own);

/* The game's camera manager (lbl_1_bss_F68) and its camera records (game_camera_entries): the mode at 0x48, the view
 * count at 0x49, records of 0x1FC bytes with the aspect ratio at 0x0C. */
enum { FZGX_VIEW_MODE_AT = 0x48, FZGX_VIEWS_QUARTERS = 8 };

/* While `racing`, turns a two-view layout into quarters; once not, puts back the layout it turned (the menus keep
 * the game's last one). Anything else, and NULL, is left alone. */
void fzgx_one_view_layout(uint8_t *manager, uint8_t *cameras, int racing);

#endif
