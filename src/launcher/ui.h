/* The launcher's screen on deko3d: a linear buffer copied to the swapchain image at each present. libnx's
 * console (stdio, ANSI escapes) draws its glyphs into the buffer, and the menus draw whole pictures into it
 * (fzgx_ui_blit). No shader is involved, so the launcher depends on nothing but libdeko3d. */
#ifndef FZGX_UI_H
#define FZGX_UI_H

#include <stdbool.h>
#include <stdint.h>

/* Takes nwindowGetDefault() and stdout. */
bool fzgx_ui_open(void);
/* Releases the window and the GPU, and gives stdout and stderr back to their previous devices
 * (consoleExit leaves them on the console, and the next printf would crash). */
void fzgx_ui_close(void);
/* Presents what has been printed since the last call. */
void fzgx_ui_present(void);
/* Presents a picture of the launcher's own instead: FB_W x FB_H pixels (1280 x 720), RGBA8 in memory order R, G, B, A. It
 * replaces whatever the console drew, so the menus that use it print nothing. */
void fzgx_ui_blit(const uint32_t *rgba);

#endif
