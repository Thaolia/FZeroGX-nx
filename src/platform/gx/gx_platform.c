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
 *   and reads return what was written (zeros at first). The CP status register is the exception:
 *   the port consumes the FIFO as it is written, so it always reads drained and idle (the game
 *   waits for the underflow bit before it switches FIFOs, fn_8006FD1C).
 * - fzgx_platform_gx_init_write_gather: retail sets the write-gather pipe's address and enables
 *   it in HID2; the port's FIFO is the fzgx_platform_gx_write_* sink, which needs no set-up.
 */
#include <string.h>

#include <dolphin/gx_platform.h>
#include <dolphin/types.h>

#include "gx_addr.h"

/* The OS layer's boot trace (os_core.c); weak, so host tests that link GX alone need no OS. */
void fzgx_os_trace(int *seen, const char *fmt, ...) __attribute__((weak, format(printf, 2, 3)));
#define TRACE_ONCE(...)                                         \
    do {                                                        \
        static int seen_;                                       \
        if (fzgx_os_trace) fzgx_os_trace(&seen_, __VA_ARGS__);  \
    } while (0)

/* The register bases GXInit sets (the decomp's data units define them pointer-wide). */
extern uptr __cpReg, __peReg, __piReg, __memReg;

/* CP status bits (register 0, read-only on the console): underflow, read idle, command idle. */
#define CP_STATUS_IDLE 0x000E

/* Each bank covers its block's register range: CP 0x80 bytes, PE, PI and MI 0x100. */
static struct {
    u16 cp[0x40];
    u16 pe[0x80];
    u32 pi[0x40];
    u16 mem[0x80];
} g_regs __attribute__((aligned(32)));

u32 fzgx_platform_gx_address(const void *p)
{
    u32 a = fzgx_gx_addr(p, 1);
    if (fzgx_os_trace) { /* the first calls only: the game makes many a frame */
        static int calls;
        if (calls < 64) {
            calls++;
            fzgx_os_trace(NULL, "fzgx_platform_gx_address(%p) = 0x%x", p, (unsigned)a);
        }
    }
    return a;
}

void *fzgx_platform_gx_pointer(u32 phys)
{
    TRACE_ONCE("fzgx_platform_gx_pointer(0x%x) (first)", (unsigned)phys);
    return fzgx_gx_addr_host(phys, 0);
}

void fzgx_platform_gx_map_registers(void)
{
    TRACE_ONCE("fzgx_platform_gx_map_registers");
    memset(&g_regs, 0, sizeof g_regs);
    g_regs.cp[0] = CP_STATUS_IDLE;
    __cpReg = (uptr)g_regs.cp;
    __peReg = (uptr)g_regs.pe;
    __piReg = (uptr)g_regs.pi;
    __memReg = (uptr)g_regs.mem;
}

void fzgx_platform_gx_init_write_gather(void)
{
}
