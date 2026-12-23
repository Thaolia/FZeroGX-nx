#ifndef FZGX_CPU_DRIVE_H
#define FZGX_CPU_DRIVE_H

#include <stdint.h>

/* Test runs: hands the players' machines to the game's own computer driver, what the game itself does with a machine
 * that crosses the finish line (car.c's fn_1_8D894). A button script cannot steer, so this is how a scripted race
 * reaches its end. Call it at every tick, on the game thread: with on = 1 (only while the race module runs) each
 * machine still driven from a controller is handed over at the end of its own input step; with on = 0 the game's
 * callback is put back. Returns the machines handed over since the last call (bit n = machine n). */
uint32_t fzgx_cpu_drive_tick(int on);

#endif
