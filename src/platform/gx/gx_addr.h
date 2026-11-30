/*
 * GX addresses: the 32-bit values the port writes where the console's registers hold physical
 * addresses (texture images, palettes, copy destinations, display lists, vertex arrays), and the
 * way back to host memory for the decoder, the renderer and the game's own reads.
 *
 * The game's memory is laid out as the console's MEM1: the OS arena (one contiguous host block)
 * is physical 0 (fzgx_gx_addr_set_arena), so a pointer p in it has GX address p - arena, and
 * arithmetic on such addresses stays valid. Other host memory the GPU reads (static data) gets
 * regions above the arena: registered blocks (fzgx_gx_addr_add), or, for a pointer outside every
 * region, the 1 MiB-aligned span around it clipped to its neighbours. Everything lies below
 * 512 MiB, what a 24-bit register field holding address >> 5 reaches.
 *
 * A region's host start is 32-byte aligned (the arena must be) and its GX base 64 KiB aligned, so
 * an address keeps the host pointer's low 5 bits and a register that drops them loses what the
 * console's register loses. Regions never overlap in host memory or in GX space (64 KiB at least
 * between two), are never moved, and are only dropped all at once: a host byte keeps one address
 * for as long as the map lives, freed and reused memory included, like a physical address. A range
 * that crosses a region's end has no address (0, counted as a failure).
 *
 * The CPU sees MEM1 at 0x80000000 (cached) and 0xC0000000 (uncached) too: the game turns GX
 * addresses into those (screen_effect_b.c adds 0x80000000 to GXGetTexObjAll's image address) and
 * dereferences them through the decomp's FZGX_MMU_ADDR, which os_mmu.c answers with
 * fzgx_gx_addr_cpu.
 *
 * Thread-safe: the game thread maps, the decoder and the render thread resolve.
 */
#ifndef FZGX_GX_ADDR_H
#define FZGX_GX_ADDR_H

#include <stddef.h>
#include <stdint.h>

/* Places the OS arena [base, base + size) at GX address 0. The map must be empty (first call, or
 * after fzgx_gx_addr_clear) and base 32-byte aligned; size at most 512 MiB minus 64 KiB. 0 on
 * success, -1 otherwise. */
int fzgx_gx_addr_set_arena(const void *base, size_t size);

/* 1 and *offset = p - arena when p is inside the arena, else 0. */
int fzgx_gx_addr_arena_offset(const void *p, uint32_t *offset);

/* Registers [base, base + size) at the next free GX base. 0 on success; -1 if the block overlaps
 * a region (registering the same block again succeeds), is empty, or does not fit. */
int fzgx_gx_addr_add(const void *base, size_t size);

/* GX address of p, valid for size bytes (0 counts as 1); 0 for NULL or when the range has no
 * address (see fzgx_gx_addr_failures). The arena's first byte is 0 too, as physical 0 is. */
uint32_t fzgx_gx_addr(const void *p, size_t size);

/* Host memory behind [address, address + size) (size 0: the address alone), or NULL. */
void *fzgx_gx_addr_host(uint32_t address, size_t size);

/* fzgx_gx_addr_host with the signature of the decoder's and the renderer's resolve callbacks
 * (fzgx_gp.resolve, fzgx_dk_config.resolve); user is ignored. */
const uint8_t *fzgx_gx_addr_resolve(void *user, uint32_t address, uint32_t size);

/* Host memory behind a CPU view of a GX address: physical, cached (+ 0x80000000) or uncached
 * (+ 0xC0000000). NULL for 0 (a null pointer word, never MEM1's first byte) and outside the map. */
void *fzgx_gx_addr_cpu(uintptr_t va);

/* Forgets every region, the arena included (no frame in flight may still use an address). */
void fzgx_gx_addr_clear(void);

/* Ranges given address 0 since the last clear: region table or GX space full, or a range that
 * crosses a region's end. */
unsigned fzgx_gx_addr_failures(void);

#endif
