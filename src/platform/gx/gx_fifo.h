/* The port's GX write-gather pipe: where the game's FIFO writes go (request M-010 routes the
 * decomp's GX_WRITE_* and GXWGFifo stores here outside MWCC). Bytes are kept big-endian, as the
 * console's pipe sent them to the GPU, for the command stream decoder (gx_gp.c). Written by the
 * game thread only. */
#ifndef FZGX_GX_FIFO_H
#define FZGX_GX_FIFO_H

#include <stddef.h>
#include <stdint.h>

void fzgx_platform_gx_write_u8(uint8_t v);
void fzgx_platform_gx_write_u16(uint16_t v);
void fzgx_platform_gx_write_u32(uint32_t v);
void fzgx_platform_gx_write_f32(float v);

/* Display list calls. A CALL_DL (a 0x40 byte, the list's GX address, its size) names the list's memory, and the decoder reads it
 * when it reaches the command: on its own thread, up to a frame behind the game, by which time the game may have rewritten the
 * list (the console's GP is never that late). So when the stream the game writes is exactly that, a 0x40 byte, then the mapping of
 * a pointer to a GX address (fzgx_gx_fifo_note_address, called by the address map), then that address, then a size of 16 KB or
 * less, the command is replaced by the list's own bytes, copied at the call. Bigger lists, calls made while a list is being
 * recorded and anything else stay as they were written. */
void fzgx_gx_fifo_note_address(const void *p, uint32_t gx_address);
/* The calls since the last call of this function: lists copied into the stream and lists left as calls, with their bytes. Any thread. */
void fzgx_gx_dl_take_stats(unsigned *copied_calls, size_t *copied_bytes, unsigned *ref_calls, size_t *ref_bytes);

/* The detector of lists rewritten under the decoder, for the lists left as calls. With a resolver set (the address map's, the game thread
 * and the decoder use the same), each such call is fingerprinted at the call (a hash of each block of the list, at most 64 blocks of 1 KB
 * or more); fzgx_gx_dl_check, set as fzgx_gp.dl_check, finds the call's record when the decoder reaches the command and hashes the memory
 * again: a block that differs is a list the game rewrote or freed between the two. Counted, and the first changes reported as text. */
typedef const uint8_t *(*fzgx_gx_fifo_resolver)(uint32_t address, uint32_t size);
void fzgx_gx_fifo_set_resolver(fzgx_gx_fifo_resolver resolver);
void fzgx_gx_dl_check(void *user, uint32_t address, uint32_t size, const uint8_t *list);
/* Since the last call: lists checked, found changed, calls the decoder reached that had no record, calls not recorded (record ring full). */
void fzgx_gx_dl_take_check_stats(unsigned *checked, unsigned *changed, unsigned *unmatched, unsigned *dropped);
/* The reports of changed lists made since the last call, one text line each (at most max, 240 bytes a line). */
unsigned fzgx_gx_dl_take_reports(char (*lines)[240], unsigned max);
/* Debug option dl_copy_all: every list up to 1 MiB is copied into the stream at its call, not only those of 16 KB or less. */
void fzgx_gx_fifo_copy_all(int on);

/* The bytes written and not yet consumed. */
const uint8_t *fzgx_gx_fifo_data(size_t *len);
/* Drops the first n bytes (what the decoder consumed); the rest stays for the next call. */
void fzgx_gx_fifo_consume(size_t n);
/* 1 if a write could not be stored (out of memory); cleared by fzgx_gx_fifo_consume. */
int fzgx_gx_fifo_overflowed(void);

/* Display list recording (GXBeginDisplayList): until fzgx_gx_fifo_end_list, writes go to
 * [buf, buf + size) instead of the stream. Lists do not nest. */
void fzgx_gx_fifo_begin_list(void *buf, size_t size);
/* Ends the list: its length padded with NOPs to 32 bytes (within the buffer), as the console's
 * write-gather pipe fills its last burst; 0 if a write did not fit. */
size_t fzgx_gx_fifo_end_list(void);

#endif
