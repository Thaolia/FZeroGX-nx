#include "pad_joycon.h"

static int16_t negate(int16_t v) { return v == INT16_MIN ? INT16_MAX : (int16_t)-v; }

void fzgx_pad_map_joycon(bool right, uint64_t held, int16_t stick_x, int16_t stick_y, fzgx_pad_input *out)
{
    uint32_t b = 0;
    uint8_t tl = 0, tr = 0;
    if (right) {
        out->stick_x = negate(stick_y);
        out->stick_y = stick_x;
        if (held & FZGX_JC_B) b |= FZGX_PAD_IN_A;
        if (held & FZGX_JC_Y) b |= FZGX_PAD_IN_B;
        if (held & FZGX_JC_A) b |= FZGX_PAD_IN_X;
        if (held & FZGX_JC_X) b |= FZGX_PAD_IN_Y;
        if (held & FZGX_JC_PLUS) b |= FZGX_PAD_IN_START;
        if (held & FZGX_JC_STICK_R) b |= FZGX_PAD_IN_Z;
        if (held & FZGX_JC_RIGHT_SL) { b |= FZGX_PAD_IN_L; tl = 255; }
        if (held & FZGX_JC_RIGHT_SR) { b |= FZGX_PAD_IN_R; tr = 255; }
    } else {
        out->stick_x = stick_y;
        out->stick_y = negate(stick_x);
        if (held & FZGX_JC_UP) b |= FZGX_PAD_IN_A;
        if (held & FZGX_JC_RIGHT) b |= FZGX_PAD_IN_B;
        if (held & FZGX_JC_LEFT) b |= FZGX_PAD_IN_X;
        if (held & FZGX_JC_DOWN) b |= FZGX_PAD_IN_Y;
        if (held & FZGX_JC_MINUS) b |= FZGX_PAD_IN_START;
        if (held & FZGX_JC_STICK_L) b |= FZGX_PAD_IN_Z;
        if (held & FZGX_JC_LEFT_SL) { b |= FZGX_PAD_IN_L; tl = 255; }
        if (held & FZGX_JC_LEFT_SR) { b |= FZGX_PAD_IN_R; tr = 255; }
    }
    out->buttons = b;
    out->substick_x = 0;
    out->substick_y = 0;
    out->trigger_l = tl;
    out->trigger_r = tr;
}
