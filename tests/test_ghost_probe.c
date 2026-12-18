/* The ghost detectors read ghost.c's block lbl_1_bss_7B180. The block is one GhostBssState whose members carry their RETAIL offsets in their names, but the
 * host layout widens its pointers: reading the block at the retail byte offsets (what the first three detectors did) returns other members. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "ghost_probe.h"
#include "types.h"
#include "rel/main_rel/ghost_state.h"

u8 lbl_1_bss_7B180[sizeof(GhostBssState)] __attribute__((aligned(16)));

int main(void)
{
    memset(lbl_1_bss_7B180, 0, sizeof lbl_1_bss_7B180);
    GHOST_BSS.unk_8 = 1;
    GHOST_BSS.unk_16C8 = (u32)-1;
    GHOST_BSS.unk_16CC = 0xFF;
    GHOST_BSS.unk_16D4 = 7;
    GHOST_BSS.unk_173C = 5;
    GHOST_BSS.unk_174E = 2;
    GHOST_BSS.unk_17BC = 33;
    GHOST_BSS.unk_17C8 = 1;
    GHOST_BSS.unk_38A8 = 120;
    GHOST_BSS.unk_3B30 = (u32)-992;

    /* the retail offsets do not hold on the host: this is the defect the detectors had */
    assert(GHOST_OFS(unk_16C8) != 0x16C8 && GHOST_OFS(unk_174E) != 0x174E && GHOST_OFS(unk_17C8) != 0x17C8);
    assert(lbl_1_bss_7B180[0x174E] != 2);

    struct fzgx_ghost_probe p;
    fzgx_ghost_probe_read(&p);
    assert(p.active == 1 && p.sel_story == -1 && p.sel_staff == 0xFF && p.bonus == 7);
    assert(p.time == 33);
    assert(p.calc == 5 && p.count == 2 && p.show == 1 && p.timer == 120 && p.diff == -992);

    struct fzgx_ghost_probe q = p;
    GHOST_BSS.unk_16D0 = 1; /* inside the first hashed range, between the named members */
    fzgx_ghost_probe_read(&p);
    assert(p.hash_sel != q.hash_sel && p.hash_run == q.hash_run);
    GHOST_BSS.unk_1740 = 9; /* inside the second */
    fzgx_ghost_probe_read(&p);
    assert(p.hash_run != q.hash_run);
    puts("test_ghost_probe OK");
    return 0;
}
