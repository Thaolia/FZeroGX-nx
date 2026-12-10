#include "gx_copy.h"

/* Not thread-safe: the shared code keeps its result in globals. */
#define CP_GLOBAL static
#define CP_FN static
#include "gx_copy_core.inc"

void fzgx_copy_convert(uint32_t control, unsigned pe_format, const uint8_t in[4], uint32_t z, uint8_t out[4])
{
    cp_convert((int)(control & 0xFFFFFFu), (int)pe_format, in[0], in[1], in[2], in[3], (int)(z & 0xFFFFFFu));
    out[0] = (uint8_t)cp_r;
    out[1] = (uint8_t)cp_g;
    out[2] = (uint8_t)cp_b;
    out[3] = (uint8_t)cp_a;
}

int fzgx_copy_pick(const fzgx_copy_key *keys, unsigned n, uint32_t address, unsigned width, unsigned height)
{
    int best = -1;
    for (unsigned i = 0; i < n; i++) {
        if (keys[i].address != address) continue;
        if (keys[i].width == width && keys[i].height == height) return (int)i;
        if (best < 0 || keys[i].copy_frame >= keys[best].copy_frame) best = (int)i;
    }
    return best;
}
