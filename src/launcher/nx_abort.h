#ifndef FZGX_NX_ABORT_H
#define FZGX_NX_ABORT_H

/* Logs the caller's frame-record chain as ELF offsets from _start (resolve them with addr2line on
 * fzerogx_game.elf). */
void fzgx_log_frame_chain(void);


#include <stdbool.h>
#include <stdint.h>

/* One frame record of a stack: the link may point anywhere (a stack mid-prologue, a debugger stopping the thread, a leaf
 * with a free fp, the end of the chain), and a fault while walking it ends the process. The record must be 16-aligned,
 * above the previous one (prev), within 1 MiB above sp and mapped readable. Fills the return address and the next
 * record's address. */
bool fzgx_frame_at(uint64_t fp, uint64_t prev, uint64_t sp, uint64_t *ra, uint64_t *next);

#endif
