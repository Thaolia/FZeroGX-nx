#ifndef FZGX_GHOST_PROBE_H
#define FZGX_GHOST_PROBE_H

#include <stdint.h>

/* A copy of the ghost display state of ghost.c's one .bss block (lbl_1_bss_7B180), read through the decomp's own GhostBssState: the host layout widens
 * the pointers of the block, so the members are NOT at their retail offsets (unk_16C8 is at 0x1998, not 0x16C8). Names are the retail ones. */
struct fzgx_ghost_probe {
    uint32_t active;   /* unk_8: fn_1_E9770 sets it after its gate */
    int32_t sel_story; /* unk_16C8: -1 after fn_1_E9680 */
    uint8_t sel_staff; /* unk_16CC: 0xFF after fn_1_E9680 */
    uint32_t v16d0, bonus, v16d8;
    int32_t calc;      /* unk_173C: the GhostCalc task id */
    uint8_t count;     /* unk_174E */
    int32_t time;      /* unk_17BC: ghostTime in fn_1_ED540 */
    uint32_t show;     /* unk_17C8 */
    uint32_t timer;    /* unk_38A8 */
    int32_t diff;      /* unk_3B30 */
    uint32_t hash_sel; /* FNV-1a of the bytes from unk_16C8 to the end of unk_16D8 */
    uint32_t hash_run; /* FNV-1a of the bytes from unk_173C to the end of unk_17C8 */
};

void fzgx_ghost_probe_read(struct fzgx_ghost_probe *out);

#endif
