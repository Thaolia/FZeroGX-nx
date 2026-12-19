/*
 * GFZP01 experiment (make game-nro FZGX_VERSION=GFZP01): stand-ins for the symbols the PAL objects of the decomp reference at
 * b34ee6931 and nothing defines (docs/DECOMP_REQUESTS.md, M-160). Not part of the USA build, and nothing here is the game's code:
 *  - data: zero-filled blocks of 0x800 bytes, enough for the offsets the objects use (the customize fragments' pointer tables read
 *    them as the PAL data they should be); the decomp's pal_split fragments define the rest of what PAL objects name, so only the
 *    names no PAL fragment defines yet are left here;
 *  - functions: log their first call and return 0;
 *  - OSGetEuRgb60Mode and the two PAL render modes: the port's TV format decides, the modes are copies of the USA tables lbl_8012AFB8
 *    (NTSC 480 interlaced, with the EURGB60 mode 0x14) and lbl_8012B0A8 (the PAL 528 table the USA code already carries).
 * lbl_1_bss_960 is the raw name of game_mode_state: the Makefile defines it with --defsym for this build.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "log.h"
#include "types.h"
#include "dol/gx_tables.h"

#define STUB_DATA(name) u8 name[0x800] __attribute__((aligned(32)))
#define STUB_FN(name)     void *name(void)     {         static int called;         if (!called++) fzgx_log("pal stub: %s called (no code for it in the decomp's PAL set)", #name);         return 0;     }


/* The PAL sequencer message handlers have no C in the decomp's PAL set (sasnd_core_pal42_r1.c, fn_80067974_dispatch picks one by
 * (msg >> 24) & 0xf0 and each reads the message back from lbl_801A6C80->command). The USA dispatcher fn_8005FDE0 does the same
 * switch whole, from the same stored message: forwarding to it is a test, not the PAL code. */
#include "sasnd/sasnd.h"
extern SndState *lbl_801A6C80;
extern void fn_8005FDE0(u32);
#define STUB_SEQ_HANDLER(name) void name(void) { static int called; if (!called++) fzgx_log("pal stub: %s forwards to the USA dispatcher fn_8005FDE0", #name); fn_8005FDE0(lbl_801A6C80->command); }

STUB_DATA(lbl_1_data_406C);
STUB_DATA(lbl_1_data_40C8);
STUB_DATA(lbl_1_data_4144);
STUB_DATA(lbl_1_data_4198);
STUB_DATA(lbl_3_data_4004);
STUB_DATA(lbl_3_data_4008);
STUB_DATA(lbl_3_data_401C);
STUB_DATA(lbl_3_data_4020);
STUB_DATA(lbl_3_data_4F58);
STUB_DATA(lbl_3_data_4F74);
STUB_DATA(lbl_3_data_4F90);
STUB_DATA(lbl_3_data_4FA4);
STUB_DATA(lbl_3_data_5044);
STUB_DATA(lbl_3_data_5078);
STUB_DATA(lbl_3_data_50A0);
STUB_DATA(lbl_3_data_5108);
STUB_DATA(lbl_3_data_5120);
STUB_DATA(lbl_3_data_5134);
STUB_DATA(lbl_3_data_5150);
STUB_DATA(lbl_3_data_5190);
STUB_DATA(lbl_3_data_51A0);
STUB_DATA(lbl_3_data_51BC);
STUB_DATA(lbl_3_data_51D0);
STUB_DATA(lbl_3_data_5214);
STUB_DATA(lbl_3_data_5228);
STUB_DATA(lbl_3_data_5244);
STUB_DATA(lbl_3_data_5258);
STUB_DATA(lbl_3_data_5290);
STUB_DATA(lbl_3_data_52B4);
STUB_DATA(lbl_3_data_52CC);
STUB_DATA(lbl_3_data_52E8);
STUB_DATA(lbl_3_data_52F8);
STUB_DATA(lbl_3_data_5344);
STUB_DATA(lbl_3_data_5364);
STUB_DATA(lbl_3_data_537C);
STUB_DATA(lbl_3_data_539C);
STUB_DATA(lbl_3_data_53E0);
STUB_DATA(lbl_3_data_5400);
STUB_DATA(lbl_3_data_5424);
STUB_DATA(lbl_3_data_543C);
STUB_DATA(lbl_3_data_556C);
STUB_DATA(lbl_3_data_5584);
STUB_DATA(lbl_3_data_55A0);
STUB_DATA(lbl_3_data_55B0);
STUB_DATA(lbl_3_data_55F8);
STUB_DATA(lbl_3_data_5610);
STUB_DATA(lbl_3_data_5628);
STUB_DATA(lbl_3_data_5638);
STUB_DATA(lbl_3_data_5680);
STUB_DATA(lbl_3_data_5698);
STUB_DATA(lbl_3_data_56A4);
STUB_DATA(lbl_3_data_56B0);
STUB_DATA(lbl_3_data_56C0);
STUB_DATA(lbl_3_data_5704);
STUB_DATA(lbl_3_data_572C);
STUB_DATA(lbl_3_data_575C);
STUB_DATA(lbl_3_data_5788);
STUB_DATA(lbl_3_data_57F8);
STUB_DATA(lbl_3_data_5808);
STUB_DATA(lbl_3_data_5814);
STUB_DATA(lbl_3_data_5820);
STUB_DATA(lbl_3_data_5844);
STUB_DATA(lbl_3_data_5850);
STUB_DATA(lbl_3_data_585C);
STUB_DATA(lbl_3_data_5868);
STUB_DATA(rgn_lbl_3_data_4024);

/* the PAL code walks this table until a key of -1: 0xFF bytes end it at once (the real table is game data the decomp has to define, M-160) */
const u8 lbl_1_rodata_3278[0x800] __attribute__((aligned(32))) = {[0 ... 0x7FF] = 0xFF};

STUB_FN(cursor_move)
STUB_FN(fn_1_7B2E8_bounds)
STUB_FN(fn_80027918)
STUB_FN(fn_8002424C)
STUB_FN(option_draw_caption)
STUB_FN(option_draw_title)

/* defined by no object once the nine PAL fragments of 9ca80445e compile (sel_static_disp_b_regional.c and others): the USA translation unit that used to supply them is no longer pulled */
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
STUB_DATA(lbl_3_data_3B40);
STUB_DATA(lbl_3_data_3B4C);
STUB_DATA(lbl_3_data_3B58);
STUB_DATA(lbl_3_data_3B64);
STUB_DATA(lbl_3_data_3BA4);
STUB_DATA(lbl_3_data_3BAC);
STUB_DATA(lbl_3_data_3BB4);
STUB_DATA(lbl_3_data_3BFC);
STUB_DATA(lbl_3_data_3C04);
STUB_DATA(lbl_3_data_3C4C);
STUB_DATA(lbl_3_data_3C64);
STUB_DATA(lbl_3_data_3C84);
STUB_DATA(lbl_3_data_3CA4);
STUB_DATA(lbl_3_data_3DCC);
STUB_DATA(lbl_3_data_3DE8);
STUB_DATA(lbl_3_data_3E08);
STUB_DATA(lbl_3_data_3E2C);
STUB_DATA(lbl_3_data_3E94);
STUB_DATA(lbl_3_data_3EAC);
STUB_DATA(lbl_3_data_3ECC);
STUB_DATA(lbl_3_data_3EEC);
STUB_DATA(lbl_3_data_3F70);
STUB_DATA(lbl_3_data_3F90);
STUB_DATA(lbl_3_data_3FB0);
STUB_DATA(rgn_lbl_3_data_3F58);

extern GXRenderModeObj lbl_8012AFB8, lbl_8012B0A8;
extern u32 VIGetTvFormat(void);

GXRenderModeObj avPal528Mode, avEuRgb60Mode;

/* VI_TVMODE_EURGB60_INT; the game picks the EURGB60 table only when this returns 1 (the port's TV format 5). */
u32 OSGetEuRgb60Mode(void)
{
    static int init;
    if (!init) {
        init = 1;
        memcpy(&avPal528Mode, &lbl_8012B0A8, sizeof avPal528Mode);
        memcpy(&avEuRgb60Mode, &lbl_8012AFB8, sizeof avEuRgb60Mode);
        avEuRgb60Mode.viTVmode = 0x14;
    }
    return VIGetTvFormat() == 5;
}

/* Added with the whole-archive link of the PAL objects: names its extra members refer to and nothing defines. */
STUB_SEQ_HANDLER(fn_80061D38)
STUB_SEQ_HANDLER(fn_80061DA8)
STUB_SEQ_HANDLER(fn_80061DF8)
STUB_SEQ_HANDLER(fn_80061E28)
STUB_SEQ_HANDLER(fn_80061E64)
STUB_SEQ_HANDLER(fn_80061FB4)
/* fn_8006A3A4, the sequencer's time step (the decomp read the PAL assembly: it is the first block of USA fn_80067974, plus a counter
 * at +0x468, `frames`, incremented for each sequence whose wait it lowers; it returns 1 when time has passed). A stub that does
 * nothing leaves every sequence at its first wait. Written from that description, not from the PAL bytes: a test. */
#include "dolphin/hw_regs.h"
extern u32 OSGetTick(void);
int fn_8006A3A4(void)
{
    static int called;
    if (!called++) fzgx_log("pal stub: fn_8006A3A4 runs the sequencer time step written from the decomp's description");
    u32 tick = OSGetTick();
    u32 elapsed = (u32)(0.5 + (double)(((tick - lbl_801A6C80->lastTick) * 8) / (OS_TIMER_CLOCK / 125000)) / 1000.0);
    lbl_801A6C80->elapsed = elapsed;
    if (elapsed != 0) {
        for (int i = 0; i < 0x10; i++) {
            s32 active = lbl_801A6C80->seq[i].flags;
            if (active != 0 && !(active & 1)) {
                lbl_801A6C80->seq[i].wait -= lbl_801A6C80->seq[i].tempo * elapsed;
                lbl_801A6C80->frames++;
            }
        }
    }
    lbl_801A6C80->lastTick = tick;
    return elapsed != 0;
}
STUB_DATA(lbl_1_data_3C7C4);
STUB_DATA(lbl_1_data_3C89C);
STUB_DATA(lbl_1_data_4695C);
STUB_DATA(lbl_1_data_46970);
STUB_DATA(lbl_1_data_46984);
STUB_DATA(lbl_1_data_46994);
STUB_DATA(lbl_1_data_469E0);
STUB_DATA(lbl_1_data_469EC);
STUB_DATA(lbl_1_data_46A04);
STUB_DATA(lbl_1_data_46A10);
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
STUB_DATA(sBackground);
STUB_DATA(sLanguage);
STUB_DATA(sLogo);
STUB_DATA(sMode);
STUB_DATA(sPlayer);
STUB_DATA(sPrevMain);
STUB_DATA(sSubtitleText);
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
