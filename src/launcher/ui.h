/* Text screen on deko3d: libnx's console (stdio, ANSI escapes) drawn by a renderer that writes
 * glyphs into a linear buffer and copies it to the swapchain image at each flush. No shader is
 * involved, so the launcher depends on nothing but libdeko3d. */
#ifndef FZGX_UI_H
#define FZGX_UI_H

#include <stdbool.h>

/* Takes nwindowGetDefault() and stdout. */
bool fzgx_ui_open(void);
/* Releases the window and the GPU, and gives stdout and stderr back to their previous devices
 * (consoleExit leaves them on the console, and the next printf would crash). */
void fzgx_ui_close(void);
/* Presents what has been printed since the last call. */
void fzgx_ui_present(void);

#endif
