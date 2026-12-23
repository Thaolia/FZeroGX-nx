#ifndef FZGX_CPU_DRIVE_H
#define FZGX_CPU_DRIVE_H

#include <stdint.h>

/* The players' machines handed to the game's own computer driver, what the game itself does with a machine that
 * crosses the finish line (car.c's fn_1_8D894). Two things ask for it:
 * - test runs (the script word CPU), with all = 1: every machine still driven from a controller, for good. A button
 *   script cannot steer, so this is how a scripted race reaches its end;
 * - the CPU pilot (debug option cpu_pilot), with pilot = 1: l_held (bit n = port n) says whose Switch L is down, and
 *   each press gives that player's machine to the computer or back. The pilot drives at the game's top level (Master,
 *   Very Hard in the story) and only its machine does: the opponents keep the race's level. A press counts only while
 *   the machine races, and lasts one race: once the game gives the machine back (retry, quit, race's end) or it has
 *   finished, the choice is forgotten.
 * Call it at every tick, on the game thread, with all and pilot nonzero only while the race or story module runs;
 * all = pilot = 0 forgets the pilots and puts the game's callback back. Returns the machines handed over since the
 * last call (bit n = machine n). */
uint32_t fzgx_cpu_drive_tick(int all, int pilot, unsigned l_held);

/* The ports whose machine the pilot drives now (bit n = port n), for the label on the screen. */
unsigned fzgx_cpu_pilot_ports(void);

/* The game's CpuLevel (enemy_ctrl.c, lbl_1_bss_7AC64): the level in use and its rates, the same for every computer
 * driver of the race. */
typedef struct {
    uint8_t unk_0, unk_1, unk_2, unk_3;
    float unk_4, unk_8, unk_C, unk_10, unk_14, unk_18, unk_1C, unk_20;
} fzgx_cpu_level;

#endif
