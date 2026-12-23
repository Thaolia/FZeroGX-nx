/*
 * libnx backend of the PAD layer: players 1-4 as GameCube ports 1-4, the handheld Joy-Cons on
 * player 1. Buttons follow their printed labels, which sit where the GameCube's do (A right,
 * B bottom, X top... on Nintendo's layout): A/B/X/Y to A/B/X/Y (B and Y were swapped from 2026-12-08 to 2026-12-09 at the
 * owner's request, then put back), Plus to Start, R to Z, ZR and ZL
 * to the R and L triggers (digital on the Switch: fully pressed, with the end-of-travel click),
 * D-pad to D-pad, left stick to the main stick, right stick to the C stick. L is no GameCube button:
 * the CPU pilot's key (fzgx_pad_nx_l_held). Minus
 * is not a GameCube button: held for 3 seconds on any pad it quits the app (fzgx_minus_poll). Rumble is one fixed vibration, on or off; a controller that refuses it only logs.
 */
#include <switch.h>

#include "pad_port.h"

void OSReport(const char *msg, ...);
void fzgx_minus_poll(bool down);   /* the launcher (main.c): Minus held 3 s quits the app */

static const struct { u64 nx; uint32_t gc; } g_map[] = {
    { HidNpadButton_A, FZGX_PAD_IN_A },       { HidNpadButton_B, FZGX_PAD_IN_B },
    { HidNpadButton_X, FZGX_PAD_IN_X },       { HidNpadButton_Y, FZGX_PAD_IN_Y },
    { HidNpadButton_Plus, FZGX_PAD_IN_START }, { HidNpadButton_R, FZGX_PAD_IN_Z },
    { HidNpadButton_ZL, FZGX_PAD_IN_L },      { HidNpadButton_ZR, FZGX_PAD_IN_R },
    { HidNpadButton_Up, FZGX_PAD_IN_UP },     { HidNpadButton_Down, FZGX_PAD_IN_DOWN },
    { HidNpadButton_Left, FZGX_PAD_IN_LEFT }, { HidNpadButton_Right, FZGX_PAD_IN_RIGHT },
};

static PadState g_pad[FZGX_PAD_PORTS];
static u64 g_last_raw[FZGX_PAD_PORTS];   /* the Switch's own button word at the last log line, to tell a button the console never saw from one the map drops */
static unsigned g_raw_logs;
#define RAW_LOG_MAX 400
static bool g_started;
static unsigned g_l_held;
static bool g_connected[FZGX_PAD_PORTS];
static HidVibrationDeviceHandle g_vib[FZGX_PAD_PORTS][2];
static int g_vib_count[FZGX_PAD_PORTS];
static u32 g_vib_key[FZGX_PAD_PORTS]; /* (id << 16 | style) the handles belong to, 0 for none */

/* Four players, each with a whole controller: a Pro Controller, the handheld, or a pair of Joy-Cons. A Joy-Con on its own is
 * left out of the styles the game accepts, so the console's Controller screen only offers pairs. */
void fzgx_pad_nx_configure(void)
{
    padConfigureInput(FZGX_PAD_PORTS, HidNpadStyleTag_NpadFullKey | HidNpadStyleTag_NpadHandheld | HidNpadStyleTag_NpadJoyDual);
}

static void start(void)
{
    fzgx_pad_nx_configure();
    padInitialize(&g_pad[0], HidNpadIdType_No1, HidNpadIdType_Handheld);
    padInitialize(&g_pad[1], HidNpadIdType_No2);
    padInitialize(&g_pad[2], HidNpadIdType_No3);
    padInitialize(&g_pad[3], HidNpadIdType_No4);
    g_started = true;
}

void fzgx_pad_nx_sample(fzgx_pad_input in[FZGX_PAD_PORTS])
{
    if (!g_started) start();
    bool minus = false;
    unsigned l_held = 0;
    for (int port = 0; port < FZGX_PAD_PORTS; port++) {
        PadState *pad = &g_pad[port];
        padUpdate(pad);
        fzgx_pad_input *o = &in[port];
        o->connected = padIsConnected(pad);
        if (o->connected != g_connected[port]) {
            g_connected[port] = o->connected;
            if (o->connected)
                OSReport("pad: port %d style 0x%x%s\n", port + 1, (unsigned)padGetStyleSet(pad),
                         padIsHandheld(pad) ? " (handheld)" : "");
        }
        if (!o->connected) continue;
        u64 held = padGetButtons(pad);
        minus |= (held & HidNpadButton_Minus) != 0;
        if (held & HidNpadButton_L) l_held |= 1u << port;
        u64 raw = held & 0xFFFF;   /* A B X Y, the stick clicks, L R ZL ZR, plus, minus and the D-pad: not the sticks' direction bits */
        if (raw != g_last_raw[port] && g_raw_logs < RAW_LOG_MAX) {
            OSReport("pad: port %d Switch buttons 0x%x -> 0x%x\n", port + 1, (unsigned)g_last_raw[port], (unsigned)raw);
            g_raw_logs++;
        }
        g_last_raw[port] = raw;
        o->buttons = 0;
        for (size_t i = 0; i < sizeof g_map / sizeof g_map[0]; i++)
            if (held & g_map[i].nx) o->buttons |= g_map[i].gc;
        HidAnalogStickState l = padGetStickPos(pad, 0), r = padGetStickPos(pad, 1);
        o->stick_x = (int16_t)l.x;
        o->stick_y = (int16_t)l.y;
        o->substick_x = (int16_t)r.x;
        o->substick_y = (int16_t)r.y;
        o->trigger_l = (held & HidNpadButton_ZL) ? 255 : 0;
        o->trigger_r = (held & HidNpadButton_ZR) ? 255 : 0;
    }
    g_l_held = l_held;
    fzgx_minus_poll(minus);
}

unsigned fzgx_pad_nx_l_held(void) { return g_l_held; }

/* Vibration handles depend on the style the player holds now: (re)initialise them when it
 * changed since the last command. */
static int vibration_handles(int port)
{
    HidNpadIdType id = (port == 0 && padIsHandheld(&g_pad[0])) ? HidNpadIdType_Handheld : (HidNpadIdType)port;
    static const u32 styles[] = { HidNpadStyleTag_NpadFullKey, HidNpadStyleTag_NpadHandheld, HidNpadStyleTag_NpadJoyDual };
    u32 set = hidGetNpadStyleSet(id), style = 0;
    for (size_t i = 0; i < sizeof styles / sizeof styles[0] && !style; i++)
        if (set & styles[i]) style = styles[i];
    if (!style) return 0;
    u32 key = ((u32)id << 16) | style;
    if (key == g_vib_key[port]) return g_vib_count[port];
    g_vib_key[port] = key;
    int count = 2;
    Result rc = hidInitializeVibrationDevices(g_vib[port], count, id, (HidNpadStyleTag)style);
    if (R_FAILED(rc)) {
        OSReport("pad: port %d vibration unavailable (0x%x)\n", port + 1, (unsigned)rc);
        count = 0;
    }
    g_vib_count[port] = count;
    return count;
}

void fzgx_pad_nx_motor(int port, bool on)
{
    if (!g_started || port < 0 || port >= FZGX_PAD_PORTS) return;
    int count = vibration_handles(port);
    if (!count) return;
    HidVibrationValue v = { on ? 0.5f : 0.0f, 160.0f, on ? 0.5f : 0.0f, 320.0f };
    HidVibrationValue values[2] = { v, v };
    Result rc = hidSendVibrationValues(g_vib[port], values, count);
    if (R_FAILED(rc)) OSReport("pad: port %d vibration failed (0x%x)\n", port + 1, (unsigned)rc);
}
