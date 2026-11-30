/*
 * The GX platform hooks of the decomp's dolphin/gx_platform.h, outside MWCC.
 *
 * - fzgx_platform_gx_address: the GX (physical) address of host memory, from the port's address
 *   map (gx_addr.c). The decomp's GX library calls it where retail masked a pointer
 *   (GXSetArray, GXCopyTex, GXCopyDisp, GXCallDisplayList).
 * - fzgx_platform_gx_pointer: the reverse, the host memory behind a GX address the game read back
 *   from a register (GXGetFifoPtrs reads the FIFO's write and read pointers); NULL outside the map.
 * - fzgx_platform_gx_map_registers: GXInit points the CP, PE, PI and memory-interface register
 *   bases at the console's 0xCC00xxxx blocks; here they point at plain memory. The decoder reads
 *   the command stream, not these registers, so what GX writes there only has to land somewhere,
 *   and reads return what was written (zeros at first).
 * - fzgx_platform_gx_init_write_gather: retail sets the write-gather pipe's address and enables
 *   it in HID2; the port's FIFO is the fzgx_platform_gx_write_* sink, which needs no set-up.
 */
#include <string.h>

#include <dolphin/gx_platform.h>
#include <dolphin/types.h>

#include "gx_addr.h"

/* The register bases GXInit sets (the decomp's data units define them pointer-wide). */
extern uptr __cpReg, __peReg, __piReg, __memReg;

/* Each bank covers its block's register range: CP 0x80 bytes, PE, PI and MI 0x100. */
static struct {
    u16 cp[0x40];
    u16 pe[0x80];
    u32 pi[0x40];
    u16 mem[0x80];
} g_regs __attribute__((aligned(32)));

u32 fzgx_platform_gx_address(const void *p)
{
    return fzgx_gx_addr(p, 1);
}

void *fzgx_platform_gx_pointer(u32 phys)
{
    return fzgx_gx_addr_host(phys, 0);
}

void fzgx_platform_gx_map_registers(void)
{
    memset(&g_regs, 0, sizeof g_regs);
    __cpReg = (uptr)g_regs.cp;
    __peReg = (uptr)g_regs.pe;
    __piReg = (uptr)g_regs.pi;
    __memReg = (uptr)g_regs.mem;
}

void fzgx_platform_gx_init_write_gather(void)
{
}
