#ifndef FZGX_NX_ABORT_H
#define FZGX_NX_ABORT_H

/* Logs the caller's frame-record chain as ELF offsets from _start (resolve them with addr2line on
 * fzerogx_game.elf). */
void fzgx_log_frame_chain(void);

#endif
