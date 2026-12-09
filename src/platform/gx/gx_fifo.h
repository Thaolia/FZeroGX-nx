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

/* Appends n bytes to the stream as they are (the commands of a display list). Returns 0, writing nothing, while a
 * display list is being recorded (its calls stay calls) or when the bytes did not fit. */
int fzgx_gx_fifo_write_bytes(const void *p, size_t n);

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
