/*
 * GFZP01 experiment (make game-nro FZGX_VERSION=GFZP01): stand-ins for the symbols the PAL objects of the decomp reference at
 * fdc843ae4 and no object of the PAL compile tree defines, arm files included (docs/DECOMP_REQUESTS.md, M-160). Not part of the USA
 * build, and nothing here is the game's code. A name an object defines, even as a common symbol, must not be here: the link
 * analysis would take the stub for a clash with the port and drop that PAL source whole.
 *  - data: zero-filled blocks of 0x800 bytes, enough for the offsets the objects use (the pointer tables read them as the PAL
 *    data they should be);
 *  - functions: the four AX ones below.
 */
#include <stdint.h>

#include "ax_internal.h"
#include "ax_sdk.h"
#include "sasnd/axfx_exp.h"
#include "types.h"

#define STUB_DATA(name) u8 name[0x800] __attribute__((aligned(32)))

/* PAL-only AX functions of files the port replaces (the link analysis drops AXVPB_r3.c, reverb_hi.c and delay_pal36_r2.c whole, as they
 * define the SDK names the port owns, so these four names, which USA lacks, have no definition): the port's own AX voice writes and its
 * silent AXFX effect (axfx.c) stand in. */
void fn_8002424C(AXVPB *voice, const AXPBLPF *lpf)
{
    fzgx_ax_lock();
    voice->pb.lpf = *lpf;
    fzgx_ax_unlock();
}

s32 fn_800278AC(SndFx4 *fx)
{
    (void)fx;
    return 1;
}

s32 fn_80027918(SndFx4 *fx)
{
    (void)fx;
    return 1;
}

void fn_80027964(AXFXExpBuf *buf, SndFx4 *fx)
{
    AXFXReverbHiCallback(buf, fx);
}

/* names no object defines since the PAL fragments (sel_static_disp_b_regional.c and others) replaced the USA translation unit that supplied them */
STUB_DATA(lbl_1_data_42478);
STUB_DATA(lbl_1_data_4247C);
STUB_DATA(lbl_1_data_42488);
STUB_DATA(lbl_1_data_424A0);
STUB_DATA(lbl_1_data_424AC);
STUB_DATA(lbl_1_data_424CC);
STUB_DATA(lbl_1_data_425C8);
STUB_DATA(lbl_1_data_425D8);
STUB_DATA(lbl_1_data_42808);
STUB_DATA(lbl_1_data_42810);

STUB_DATA(lbl_1_data_4ADEC);
STUB_DATA(lbl_1_data_4AE24);
STUB_DATA(lbl_1_data_4AE64);
STUB_DATA(lbl_1_data_4AEA0);
STUB_DATA(lbl_1_data_4AED4);
STUB_DATA(lbl_1_data_4B804);
STUB_DATA(lbl_1_data_4B84C);
STUB_DATA(lbl_1_data_4B8A0);
STUB_DATA(lbl_1_data_4B8F0);
STUB_DATA(lbl_1_data_4B97C);
STUB_DATA(lbl_1_data_4B98C);
STUB_DATA(lbl_1_data_4B998);
STUB_DATA(lbl_1_data_4B9A4);
STUB_DATA(lbl_1_data_4B9B0);
STUB_DATA(lbl_1_data_4B9C8);
STUB_DATA(lbl_1_data_4B9D4);
STUB_DATA(lbl_1_data_4B9E0);
STUB_DATA(lbl_1_data_4B9E8);
STUB_DATA(lbl_1_data_4B9F0);
STUB_DATA(lbl_1_data_4B9F8);
STUB_DATA(lbl_1_data_4BA08);
STUB_DATA(lbl_1_data_4BEA0);
STUB_DATA(lbl_1_data_4BEA8);
STUB_DATA(lbl_1_data_4BEB0);
/* Relocation targets of the pointer tables in the decomp's rodata fragment lbl_1_rodata_97A0_palonly.c: PAL data objects with no C yet. */
STUB_DATA(lbl_1_data_4C488);
STUB_DATA(lbl_1_data_4C498);
STUB_DATA(lbl_1_data_4C4A8);
STUB_DATA(lbl_1_data_4C4B4);
STUB_DATA(lbl_1_data_4C4C0);
STUB_DATA(lbl_1_data_4C4CC);
STUB_DATA(lbl_1_data_4C4D4);
STUB_DATA(lbl_1_data_4C4E4);
STUB_DATA(lbl_1_data_4C4F4);
STUB_DATA(lbl_1_data_4C500);
STUB_DATA(lbl_1_data_4C50C);
STUB_DATA(lbl_1_data_4C518);
STUB_DATA(lbl_1_data_4C520);
STUB_DATA(lbl_1_data_4C530);
STUB_DATA(lbl_1_data_4C538);
STUB_DATA(lbl_1_data_4C544);
STUB_DATA(lbl_1_data_4C550);
STUB_DATA(lbl_1_data_4C558);
STUB_DATA(lbl_1_data_4C560);
STUB_DATA(lbl_1_data_4C570);
STUB_DATA(lbl_1_data_4C578);
STUB_DATA(lbl_1_data_4C584);
STUB_DATA(lbl_1_data_4C58C);
STUB_DATA(lbl_1_data_4C594);
STUB_DATA(lbl_1_data_4C59C);
STUB_DATA(lbl_1_data_4C5B8);
STUB_DATA(lbl_1_data_4C5D8);
STUB_DATA(lbl_1_data_4C5FC);
STUB_DATA(lbl_1_data_4C61C);
STUB_DATA(lbl_1_data_4C63C);
