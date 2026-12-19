/*
 * GFZP01 experiment (make game-nro FZGX_VERSION=GFZP01): stand-ins for the symbols the PAL objects of the decomp reference at
 * b34ee6931 and nothing defines (docs/DECOMP_REQUESTS.md, M-160). Not part of the USA build, and nothing here is the game's code:
 *  - data: zero-filled blocks of 0x800 bytes, enough for the offsets the objects use (the customize fragments' pointer tables read
 *    them as the PAL data they should be); the .rodata ones are weak: src/compat/pal_rodata_local.c (gitignored, the owner's PAL
 *    bytes, never committed) overrides them, and without it every float constant reads 0.0;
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
#define STUB_RODATA(name) const u8 name[0x800] __attribute__((aligned(32), weak))
#define STUB_FN(name)     void *name(void)     {         static int called;         if (!called++) fzgx_log("pal stub: %s called (no code for it in the decomp's PAL set)", #name);         return 0;     }


/* The PAL sequencer message handlers have no C in the decomp's PAL set (sasnd_core_pal42_r1.c, fn_80067974_dispatch picks one by
 * (msg >> 24) & 0xf0 and each reads the message back from lbl_801A6C80->command). The USA dispatcher fn_8005FDE0 does the same
 * switch whole, from the same stored message: forwarding to it is a test, not the PAL code. */
#include "sasnd/sasnd.h"
extern SndState *lbl_801A6C80;
extern void fn_8005FDE0(u32);
#define STUB_SEQ_HANDLER(name) void name(void) { static int called; if (!called++) fzgx_log("pal stub: %s forwards to the USA dispatcher fn_8005FDE0", #name); fn_8005FDE0(lbl_801A6C80->command); }

STUB_DATA(lbl_1_bss_716C0);
STUB_DATA(lbl_1_bss_718B4);
STUB_DATA(lbl_1_bss_718B8);
STUB_DATA(lbl_1_bss_7730A);
STUB_DATA(lbl_1_data_406C);
STUB_DATA(lbl_1_data_40C8);
STUB_DATA(lbl_1_data_4144);
STUB_DATA(lbl_1_data_4198);
STUB_DATA(lbl_3_data_3644);
STUB_DATA(lbl_3_data_3660);
STUB_DATA(lbl_3_data_3680);
STUB_DATA(lbl_3_data_36B4);
STUB_DATA(lbl_3_data_36D4);
STUB_DATA(lbl_3_data_37AC);
STUB_DATA(lbl_3_data_3810);
STUB_DATA(lbl_3_data_3868);
STUB_DATA(lbl_3_data_38CC);
STUB_DATA(lbl_3_data_3A14);
STUB_DATA(lbl_3_data_3A60);
STUB_DATA(lbl_3_data_3AA0);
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

STUB_RODATA(lbl_1_rodata_2870);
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
STUB_RODATA(lbl_1_rodata_10C0);
STUB_RODATA(lbl_1_rodata_10D4);
STUB_RODATA(lbl_1_rodata_2750);
STUB_RODATA(lbl_1_rodata_2754);
STUB_RODATA(lbl_1_rodata_276C);
STUB_RODATA(lbl_1_rodata_2770);
STUB_RODATA(lbl_1_rodata_2788);
STUB_RODATA(lbl_1_rodata_27A4);
STUB_RODATA(lbl_1_rodata_27B0);
STUB_RODATA(lbl_1_rodata_2868);
STUB_RODATA(lbl_1_rodata_93F0);
STUB_RODATA(lbl_1_rodata_942C);
STUB_RODATA(lbl_1_rodata_9474);
STUB_RODATA(lbl_1_rodata_9478);
STUB_RODATA(lbl_1_rodata_9700);
STUB_RODATA(lbl_1_rodata_970C);
STUB_RODATA(lbl_1_rodata_FD0);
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
STUB_DATA(lbl_1_data_4AF50);
STUB_DATA(lbl_1_data_4AFAC);
STUB_DATA(lbl_1_data_4B000);
STUB_DATA(lbl_1_data_4B048);
STUB_DATA(lbl_1_data_4B0B0);
STUB_DATA(lbl_1_data_4B0EC);
STUB_DATA(lbl_1_data_4B124);
STUB_DATA(lbl_1_data_4B170);
STUB_DATA(lbl_1_data_4B1D4);
STUB_DATA(lbl_1_data_4B228);
STUB_DATA(lbl_1_data_4B268);
STUB_DATA(lbl_1_data_4B29C);
STUB_DATA(lbl_1_data_4B360);
STUB_DATA(lbl_1_data_4B394);
STUB_DATA(lbl_1_data_4B3D0);
STUB_DATA(lbl_1_data_4B454);
STUB_DATA(lbl_1_data_4B4A8);
STUB_DATA(lbl_1_data_4B4EC);
STUB_DATA(lbl_1_data_4B538);
STUB_DATA(lbl_1_data_4B5C8);
STUB_DATA(lbl_1_data_4B60C);
STUB_DATA(lbl_1_data_4B648);
STUB_DATA(lbl_1_data_4B668);
STUB_DATA(lbl_1_data_4B6DC);
STUB_DATA(lbl_1_data_4B710);
STUB_DATA(lbl_1_data_4B754);
STUB_DATA(lbl_1_data_4B78C);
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
STUB_DATA(lbl_1_data_4BA1C);
STUB_DATA(lbl_1_data_4BA2C);
STUB_DATA(lbl_1_data_4BA38);
STUB_DATA(lbl_1_data_4BA40);
STUB_DATA(lbl_1_data_4BA58);
STUB_DATA(lbl_1_data_4BA64);
STUB_DATA(lbl_1_data_4BA6C);
STUB_DATA(lbl_1_data_4BA74);
STUB_DATA(lbl_1_data_4BA7C);
STUB_DATA(lbl_1_data_4BA8C);
STUB_DATA(lbl_1_data_4BAA4);
STUB_DATA(lbl_1_data_4BAB0);
STUB_DATA(lbl_1_data_4BABC);
STUB_DATA(lbl_1_data_4BAC8);
STUB_DATA(lbl_1_data_4BB0C);
STUB_DATA(lbl_1_data_4BB18);
STUB_DATA(lbl_1_data_4BB24);
STUB_DATA(lbl_1_data_4BB30);
STUB_DATA(lbl_1_data_4BB40);
STUB_DATA(lbl_1_data_4BB70);
STUB_DATA(lbl_1_data_4BB80);
STUB_DATA(lbl_1_data_4BB94);
STUB_DATA(lbl_1_data_4BBA4);
STUB_DATA(lbl_1_data_4BBC4);
STUB_DATA(lbl_1_data_4BBC8);
STUB_DATA(lbl_1_data_4BBD0);
STUB_DATA(lbl_1_data_4BBD4);
STUB_DATA(lbl_1_data_4BBE4);
STUB_DATA(lbl_1_data_4BBE8);
STUB_DATA(lbl_1_data_4BBF0);
STUB_DATA(lbl_1_data_4BBF4);
STUB_DATA(lbl_1_data_4BC08);
STUB_DATA(lbl_1_data_4BC0C);
STUB_DATA(lbl_1_data_4BC1C);
STUB_DATA(lbl_1_data_4BC24);
STUB_DATA(lbl_1_data_4BC38);
STUB_DATA(lbl_1_data_4BC44);
STUB_DATA(lbl_1_data_4BC50);
STUB_DATA(lbl_1_data_4BC70);
STUB_DATA(lbl_1_data_4BC7C);
STUB_DATA(lbl_1_data_4BC88);
STUB_DATA(lbl_1_data_4BCA8);
STUB_DATA(lbl_1_data_4BCB8);
STUB_DATA(lbl_1_data_4BCC8);
STUB_DATA(lbl_1_data_4BCD8);
STUB_DATA(lbl_1_data_4BCFC);
STUB_DATA(lbl_1_data_4BD08);
STUB_DATA(lbl_1_data_4BD10);
STUB_DATA(lbl_1_data_4BD18);
STUB_DATA(lbl_1_data_4BD34);
STUB_DATA(lbl_1_data_4BD5C);
STUB_DATA(lbl_1_data_4BD70);
STUB_DATA(lbl_1_data_4BD80);
STUB_DATA(lbl_1_data_4BD88);
STUB_DATA(lbl_1_data_4BDA8);
STUB_DATA(lbl_1_data_4BDB0);
STUB_DATA(lbl_1_data_4BDBC);
STUB_DATA(lbl_1_data_4BDC8);
STUB_DATA(lbl_1_data_4BDEC);
STUB_DATA(lbl_1_data_4BDFC);
STUB_DATA(lbl_1_data_4BE08);
STUB_DATA(lbl_1_data_4BE18);
STUB_DATA(lbl_1_data_4BE44);
STUB_DATA(lbl_1_data_4BE58);
STUB_DATA(lbl_1_data_4BE6C);
STUB_DATA(lbl_1_data_4BE80);
STUB_DATA(lbl_1_data_4BEA0);
STUB_DATA(lbl_1_data_4BEA8);
STUB_DATA(lbl_1_data_4BEB0);
STUB_DATA(lbl_1_data_50570);
STUB_DATA(lbl_1_data_5057C);
STUB_DATA(lbl_1_data_50588);
STUB_DATA(lbl_1_data_50590);
STUB_DATA(lbl_1_data_505A8);
STUB_DATA(lbl_1_data_505B0);
STUB_DATA(lbl_1_data_505B8);
STUB_DATA(lbl_1_data_505DC);
STUB_DATA(lbl_1_data_505E4);
STUB_RODATA(lbl_1_rodata_4CA8);
STUB_RODATA(lbl_1_rodata_4CD0);
STUB_RODATA(lbl_1_rodata_4D18);
STUB_RODATA(lbl_1_rodata_5080);
STUB_DATA(lbl_3_data_6CCC);
STUB_DATA(lbl_3_data_6CD0);
STUB_DATA(lbl_3_data_6CD4);
STUB_DATA(lbl_3_data_6CE8);
STUB_DATA(lbl_3_data_6CF0);
STUB_DATA(lbl_3_data_6CF4);
STUB_DATA(lbl_3_data_6F38);
STUB_DATA(lbl_3_data_6F48);
STUB_DATA(lbl_3_data_6F60);
STUB_DATA(lbl_3_data_6F70);
STUB_DATA(lbl_3_data_6FA0);
STUB_DATA(lbl_3_data_6FB0);
STUB_DATA(lbl_3_data_6FC4);
STUB_DATA(lbl_3_data_6FD4);
STUB_DATA(lbl_3_data_7004);
STUB_DATA(lbl_3_data_7018);
STUB_DATA(lbl_3_data_702C);
STUB_DATA(lbl_3_data_703C);
STUB_DATA(lbl_3_data_7074);
STUB_DATA(lbl_3_data_7088);
STUB_DATA(lbl_3_data_70A4);
STUB_DATA(lbl_3_data_70B4);
STUB_DATA(lbl_3_data_70E8);
STUB_DATA(lbl_3_data_7100);
STUB_DATA(lbl_3_data_7110);
STUB_DATA(lbl_3_data_7120);
STUB_DATA(lbl_3_data_7168);
STUB_DATA(lbl_3_data_7198);
STUB_DATA(lbl_3_data_71C0);
STUB_DATA(lbl_3_data_71E4);
STUB_DATA(lbl_3_data_7254);
STUB_DATA(lbl_3_data_727C);
STUB_DATA(lbl_3_data_72AC);
STUB_DATA(lbl_3_data_72D8);
STUB_DATA(lbl_3_data_733C);
STUB_DATA(lbl_3_data_735C);
STUB_DATA(lbl_3_data_7380);
STUB_DATA(lbl_3_data_73A4);
STUB_DATA(lbl_3_data_7418);
STUB_DATA(lbl_3_data_7438);
STUB_DATA(lbl_3_data_745C);
STUB_DATA(lbl_3_data_747C);
STUB_DATA(lbl_3_data_74F8);
STUB_DATA(lbl_3_data_751C);
STUB_DATA(lbl_3_data_7544);
STUB_DATA(lbl_3_data_7560);
STUB_DATA(lbl_3_data_75B4);
STUB_DATA(lbl_3_data_75BC);
STUB_DATA(lbl_3_data_75DC);
STUB_DATA(lbl_3_data_75E8);
STUB_DATA(lbl_3_data_7608);
STUB_DATA(lbl_3_data_7610);
STUB_DATA(lbl_3_data_761C);
STUB_DATA(lbl_3_data_7628);
STUB_DATA(lbl_3_data_7644);
STUB_DATA(lbl_3_data_7650);
STUB_DATA(lbl_3_data_7660);
STUB_DATA(lbl_3_data_766C);
STUB_DATA(lbl_3_data_7694);
STUB_DATA(lbl_3_data_76A0);
STUB_DATA(lbl_3_data_76A8);
STUB_DATA(lbl_3_data_76D8);
STUB_DATA(lbl_3_data_76E0);
STUB_DATA(lbl_3_data_76EC);
STUB_DATA(lbl_3_data_7714);
STUB_DATA(lbl_3_data_7720);
STUB_DATA(lbl_3_data_772C);
STUB_DATA(lbl_3_data_7738);
STUB_DATA(lbl_3_data_7750);
STUB_DATA(lbl_3_data_7758);
STUB_DATA(lbl_3_data_7764);
STUB_DATA(lbl_3_data_776C);
STUB_DATA(lbl_3_data_7788);
STUB_DATA(lbl_3_data_7790);
STUB_DATA(lbl_3_data_77B0);
STUB_DATA(lbl_3_data_77B8);
STUB_DATA(lbl_3_data_77DC);
STUB_DATA(lbl_3_data_77E4);
STUB_DATA(lbl_3_data_77EC);
STUB_DATA(lbl_3_data_7808);
STUB_DATA(lbl_3_data_7810);
STUB_DATA(lbl_3_data_7818);
STUB_DATA(lbl_3_data_7834);
STUB_DATA(lbl_3_data_783C);
STUB_DATA(lbl_3_data_7848);
STUB_DATA(lbl_3_data_7850);
STUB_DATA(lbl_3_data_786C);
STUB_DATA(lbl_3_data_7874);
STUB_DATA(lbl_3_data_7880);
STUB_DATA(lbl_3_data_78A0);
STUB_DATA(lbl_3_data_78A4);
STUB_DATA(lbl_3_data_78BC);
STUB_DATA(lbl_3_data_78D4);
STUB_DATA(lbl_3_data_78EC);
STUB_DATA(lbl_3_data_7900);
STUB_DATA(lbl_3_data_7944);
STUB_DATA(lbl_3_data_7954);
STUB_DATA(lbl_3_data_7970);
STUB_DATA(lbl_3_data_7984);
STUB_DATA(lbl_3_data_7A2C);
STUB_DATA(lbl_3_data_7A50);
STUB_DATA(lbl_3_data_7A7C);
STUB_DATA(lbl_3_data_7A9C);
STUB_DATA(lbl_3_data_7B1C);
STUB_DATA(lbl_3_data_7B58);
STUB_DATA(lbl_3_data_7BA4);
STUB_DATA(lbl_3_data_7BD8);
STUB_DATA(lbl_3_data_7C9C);
STUB_DATA(lbl_3_data_7CD0);
STUB_DATA(lbl_3_data_7D00);
STUB_DATA(lbl_3_data_7D28);
STUB_DATA(lbl_3_data_7D78);
STUB_DATA(lbl_3_data_7D84);
STUB_DATA(lbl_3_data_7DA8);
STUB_DATA(lbl_3_data_7DBC);
STUB_DATA(lbl_3_data_7DD0);
STUB_DATA(lbl_3_data_7DE4);
STUB_DATA(lbl_3_data_7E14);
STUB_DATA(lbl_3_data_7E24);
STUB_DATA(lbl_3_data_7E34);
STUB_DATA(lbl_3_data_7E78);
STUB_DATA(lbl_3_data_7EA8);
STUB_DATA(lbl_3_data_7ED4);
STUB_DATA(lbl_3_data_7EFC);
STUB_DATA(lbl_3_data_7F64);
STUB_DATA(lbl_3_data_7F78);
STUB_DATA(lbl_3_data_7F88);
STUB_DATA(lbl_3_data_7FA0);
STUB_DATA(lbl_3_data_8020);
STUB_DATA(lbl_3_data_804C);
STUB_DATA(lbl_3_data_8074);
STUB_DATA(lbl_3_data_80A8);
STUB_DATA(lbl_3_data_8118);
STUB_DATA(lbl_3_data_8128);
STUB_DATA(lbl_3_data_8138);
STUB_DATA(lbl_3_data_8148);
STUB_DATA(lbl_3_data_8154);
STUB_DATA(lbl_3_data_8168);
STUB_DATA(lbl_3_data_8178);
STUB_DATA(lbl_3_data_8188);
STUB_DATA(sBackground);
STUB_DATA(sLanguage);
STUB_DATA(sLogo);
STUB_DATA(sMode);
STUB_DATA(sPlayer);
STUB_DATA(sPrevMain);
STUB_DATA(sSubtitleText);
