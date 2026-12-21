/* Where the ordering table's node pool lies, how big it is and how much of it this frame has allocated, for
 * game_run.c's detector: the decomp's OrdTblWork (include/rel/main_rel/ord_tbl_work.h) is read here, in a file of its
 * own, because the decomp's types.h and libnx's switch.h declare u64 and s64 differently. Game side only
 * (NX_GAME_SRC). */
#include "ord_pool.h"

#include "rel/main_rel/ord_tbl_work.h"

extern uptr lbl_801A66CC; /* the game's shared work block, OrdTblWork at its start */

int fzgx_ord_pool(const void **base, unsigned *size, const void **used)
{
    const OrdTblWork *w = (const OrdTblWork *)lbl_801A66CC;
    if (!w) return -1;
    *base = w->initPtr;
    *size = w->initSize;
    *used = w->currPtr;
    return 0;
}
