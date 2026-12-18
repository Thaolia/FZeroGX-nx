#include <stddef.h>
#include <string.h>

#include "ghost_probe.h"
#include "types.h"
#include "rel/main_rel/ghost_state.h"

static uint32_t fnv32(const unsigned char *p, size_t n)
{
    uint32_t h = 2166136261u;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}

void fzgx_ghost_probe_read(struct fzgx_ghost_probe *out)
{
    const GhostBssState *g = &GHOST_BSS;
    out->active = g->unk_8;
    out->sel_story = (int32_t)g->unk_16C8;
    out->sel_staff = g->unk_16CC;
    out->v16d0 = g->unk_16D0;
    out->bonus = g->unk_16D4;
    out->v16d8 = g->unk_16D8;
    out->calc = (int32_t)g->unk_173C;
    out->count = g->unk_174E;
    out->time = (int32_t)g->unk_17BC;
    out->show = g->unk_17C8;
    out->timer = g->unk_38A8;
    out->diff = (int32_t)g->unk_3B30;
    out->hash_sel = fnv32((const unsigned char *)&g->unk_16C8,
                          offsetof(GhostBssState, unk_16D8) + sizeof g->unk_16D8 - offsetof(GhostBssState, unk_16C8));
    out->hash_run = fnv32((const unsigned char *)&g->unk_173C,
                          offsetof(GhostBssState, unk_17C8) + sizeof g->unk_17C8 - offsetof(GhostBssState, unk_173C));
}
