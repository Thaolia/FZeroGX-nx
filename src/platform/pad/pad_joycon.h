/* A single Joy-Con held sideways, as a GameCube controller. libnx hands over the Joy-Con's own frame (the
 * stick and the buttons as printed on a Joy-Con held upright), so the port turns them to the player's frame:
 * a left Joy-Con is held with its rail (SL, SR) up, turned clockwise, a right one turned counter-clockwise.
 * Only standard types: the libnx backend (pad_nx.c) checks the FZGX_JC_* values against HidNpadButton. */
#ifndef FZGX_PAD_JOYCON_H
#define FZGX_PAD_JOYCON_H

#include <stdbool.h>
#include <stdint.h>

#include "pad_port.h"

/* The bits of libnx's HidNpadButton that a Joy-Con alone sends. */
enum {
    FZGX_JC_A = 1u << 0, FZGX_JC_B = 1u << 1, FZGX_JC_X = 1u << 2, FZGX_JC_Y = 1u << 3,
    FZGX_JC_STICK_L = 1u << 4, FZGX_JC_STICK_R = 1u << 5,
    FZGX_JC_PLUS = 1u << 10, FZGX_JC_MINUS = 1u << 11,
    FZGX_JC_LEFT = 1u << 12, FZGX_JC_UP = 1u << 13, FZGX_JC_RIGHT = 1u << 14, FZGX_JC_DOWN = 1u << 15,
    FZGX_JC_LEFT_SL = 1u << 24, FZGX_JC_LEFT_SR = 1u << 25, FZGX_JC_RIGHT_SL = 1u << 26, FZGX_JC_RIGHT_SR = 1u << 27,
};

/* Fills buttons, stick_x/y, substick (zero) and the triggers of *out from the held bits (FZGX_JC_*) and the
 * stick of one Joy-Con; connected is left to the caller. The layout, in the player's frame:
 *   left  Joy-Con: stick (x, y) -> (y, -x); Up, Right, Left, Down -> A, B, X, Y (the diamond Nintendo labels:
 *                  A right, B bottom, X top, Y left); SL -> L (with its trigger), SR -> R; Minus -> Start;
 *                  the stick's click -> Z.
 *   right Joy-Con: stick (x, y) -> (-y, x); B, Y, A, X -> A, B, X, Y; SL -> L, SR -> R; Plus -> Start; click -> Z. */
void fzgx_pad_map_joycon(bool right, uint64_t held, int16_t stick_x, int16_t stick_y, fzgx_pad_input *out);

#endif
