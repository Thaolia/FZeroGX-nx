/*
 * GFZP01 experiment (make game-nro FZGX_VERSION=GFZP01): fn_8003A7C4, the PAL viewport writer. The decomp's GXSetViewport (PAL
 * fn_80038EEC, GXTransform_pal57_r*.c) stores the viewport in the GXData and calls it; it has no C in the decomp's PAL set (it is one
 * 0x90-byte auto text object). Written from the neighbouring fn_80038DE8 and the decomp's description of the PAL GXInit (z scale
 * 16777216.0 and z offset 0.0 kept at gx+0x510 / +0x50C), not from the PAL bytes: a test, not the game's code. Without it no viewport
 * word reaches the FIFO and every draw is degenerate.
 */
#define VERSION_GFZP01 1
#define BUILD_VERSION 1
#include <dolphin/gx.h>
#include <dolphin/gx/GXPriv.h>
#include <types.h>

void fzgx_platform_gx_write_u8(u8 v);
void fzgx_platform_gx_write_u32(u32 v);
void fzgx_platform_gx_write_f32(f32 v);
extern void fn_80038878(f32 near_z, f32 side_x);

void fn_8003A7C4(void)
{
    f32 wd = gx->vpWd, ht = gx->vpHt;
    f32 sx = wd / 2.0f;
    f32 sy = -ht / 2.0f;
    f32 ox = 342.0f + (gx->vpLeft + wd / 2.0f);
    f32 oy = 342.0f + (gx->vpTop + ht / 2.0f);
    f32 zmin = 16777216.0f * gx->vpNearz;
    f32 zmax = 16777216.0f * gx->vpFarz;
    f32 sz = zmax - zmin;
    f32 oz = zmax;
    if (gx->fgRange != 0) fn_80038878(gx->vpNearz, gx->fgSideX);
    fzgx_platform_gx_write_u8(0x10);
    fzgx_platform_gx_write_u32(0x5101a);
    fzgx_platform_gx_write_f32(sx);
    fzgx_platform_gx_write_f32(sy);
    fzgx_platform_gx_write_f32(sz);
    fzgx_platform_gx_write_f32(ox);
    fzgx_platform_gx_write_f32(oy);
    fzgx_platform_gx_write_f32(oz);
}
