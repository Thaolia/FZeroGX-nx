/*
 * The SDK's PAD and SI libraries for the port. One controller state per port feeds both: PADRead
 * (the game's input) and the raw SI calls (the SDK's steering wheel driver, dol/si/SISteering.c and
 * dol/fn_800137C4.c, which the game links), so the two paths always see the same controller.
 *
 * A backend (pad_port.h) hands over a host-neutral snapshot; PADRead turns it into PADStatus as
 * the SDK reports it: button bits of the GameCube controller, sticks relative to their origin
 * (the host's sticks are calibrated, the origin is 0), full deflection reaching +-100 like a real
 * stick's gate, triggers 0..255. Dead zones and the octagonal gate are PADClamp's job, which the
 * game calls itself (the decomp's dol/ClampStick.c). A port without a controller reads
 * PAD_ERR_NO_CONTROLLER, a newly connected or reset one PAD_ERR_NOT_READY once (the SDK read the
 * origin first), every field zeroed in both cases.
 *
 * Every port reports a standard controller with a rumble motor (SI type 0x09000000). Transfers
 * complete at once, so no channel is ever busy and callbacks run before the call returns.
 */
#include <stddef.h>
#include <string.h>

#include "fzgx_platform.h"
#include "pad_port.h"
#include "pad_script.h"

#include <dolphin/os.h>
#include <dolphin/pad.h>
#include <dolphin/si.h>

void OSReport(const char *msg, ...);

/* Not in dolphin/si.h. */
void SISetCommand(s32 chan, u32 command);

#define PAD_BUTTON_LEFT 0x0001
#define PAD_BUTTON_RIGHT 0x0002
#define PAD_BUTTON_DOWN 0x0004
#define PAD_BUTTON_UP 0x0008
#define PAD_TRIGGER_Z 0x0010
#define PAD_TRIGGER_R 0x0020
#define PAD_TRIGGER_L 0x0040
#define PAD_USE_ORIGIN 0x0080
#define PAD_BUTTON_A 0x0100
#define PAD_BUTTON_B 0x0200
#define PAD_BUTTON_X 0x0400
#define PAD_BUTTON_Y 0x0800
#define PAD_BUTTON_START 0x1000

#define PAD_ERR_NONE 0
#define PAD_ERR_NO_CONTROLLER -1
#define PAD_ERR_NOT_READY -2

#define PAD_MOTOR_RUMBLE 1

#define SI_ERROR_NO_RESPONSE 0x08u   /* channel status and transfer error: nothing answered */
#define SI_STATUS_RDST 0x20u          /* channel status: a polled response is waiting */
#define SI_GC_CONTROLLER 0x09000000u
#define SI_CMD_POLL 0x40u             /* top byte of a standard controller's poll command */
#define SI_CMD_TYPE 0x00u
#define SI_CMD_RESET 0xFFu
#define OS_INTERRUPT_PI_SI 20         /* what the console passed the polling handlers */

#define STICK_GATE 100

static const struct { u32 in; u16 out; } g_buttons[] = {
    { FZGX_PAD_IN_A, PAD_BUTTON_A },       { FZGX_PAD_IN_B, PAD_BUTTON_B },
    { FZGX_PAD_IN_X, PAD_BUTTON_X },       { FZGX_PAD_IN_Y, PAD_BUTTON_Y },
    { FZGX_PAD_IN_START, PAD_BUTTON_START }, { FZGX_PAD_IN_Z, PAD_TRIGGER_Z },
    { FZGX_PAD_IN_L, PAD_TRIGGER_L },      { FZGX_PAD_IN_R, PAD_TRIGGER_R },
    { FZGX_PAD_IN_UP, PAD_BUTTON_UP },     { FZGX_PAD_IN_DOWN, PAD_BUTTON_DOWN },
    { FZGX_PAD_IN_LEFT, PAD_BUTTON_LEFT }, { FZGX_PAD_IN_RIGHT, PAD_BUTTON_RIGHT },
};

#ifdef __SWITCH__
static void (*g_sample)(fzgx_pad_input in[FZGX_PAD_PORTS]) = fzgx_pad_nx_sample;
static void (*g_motor_hook)(int port, bool on) = fzgx_pad_nx_motor;
#else
static void (*g_sample)(fzgx_pad_input in[FZGX_PAD_PORTS]);
static void (*g_motor_hook)(int port, bool on);
#endif

static void (*g_exchange)(const fzgx_pad_input *mine, fzgx_pad_input in[FZGX_PAD_PORTS]); /* online play */
static int g_exchange_port;

static fzgx_pad_input g_in[FZGX_PAD_PORTS];
static bool g_pad_on;                     /* PADInit done: the PAD library reads the ports */
static bool g_latched;                    /* PADRead uses the last poll's sample (fzgx_pad_set_latched) */
static bool g_ready[FZGX_PAD_PORTS];      /* origin read since the controller came or was reset */
static bool g_fresh[FZGX_PAD_PORTS];      /* SI response not read yet */
static bool g_motor[FZGX_PAD_PORTS];
#define BUTTON_LOG_MAX 3000 /* a console run's log shows whether the player's presses reach the game; 400 ran out before the saves of a Time Attack run */
static unsigned g_button_logs;
static u32 g_poll;                        /* SI polling mask, 0x80000000 >> chan */
static u32 g_cmd[FZGX_PAD_PORTS];
static u32 g_cmd_pending;
static __OSInterruptHandler g_handlers[4];
static OSContext g_context;

static u32 chan_bit(s32 chan) { return 0x80000000u >> chan; }
static bool valid(s32 chan) { return chan >= 0 && chan < FZGX_PAD_PORTS; }

void fzgx_pad_set_backend(void (*sample)(fzgx_pad_input in[FZGX_PAD_PORTS]), void (*motor)(int port, bool on))
{
    g_sample = sample;
    g_motor_hook = motor;
}

void fzgx_pad_set_exchange(int port, void (*exchange)(const fzgx_pad_input *mine, fzgx_pad_input in[FZGX_PAD_PORTS]))
{
    g_exchange_port = port;
    g_exchange = exchange;
}

static void set_motor(int chan, bool on)
{
    if (g_motor[chan] == on) return;
    g_motor[chan] = on;
    if (!g_motor_hook) return;
    if (!g_exchange) g_motor_hook(chan, on);
    else if (chan == g_exchange_port) g_motor_hook(0, on);
}

static void sample(void)
{
    fzgx_pad_input in[FZGX_PAD_PORTS];
    memset(in, 0, sizeof in);
    if (g_sample) g_sample(in);
    u32 scripted = fzgx_pad_script_buttons(); /* auto_input */
    if (g_exchange) {
        fzgx_pad_input mine = in[0];
        mine.connected = true;
        if (fzgx_pad_script_port() == g_exchange_port) mine.buttons |= scripted;
        memset(in, 0, sizeof in);
        g_exchange(&mine, in);
    } else if (scripted || fzgx_pad_script_active()) {
        const unsigned ports = fzgx_pad_script_ports();
        for (int chan = 0; chan < FZGX_PAD_PORTS; chan++)
            if (ports >> chan & 1u) in[chan].connected = true;
        in[fzgx_pad_script_port()].buttons |= scripted;
    }
    for (int chan = 0; chan < FZGX_PAD_PORTS; chan++) {
        if (in[chan].connected != g_in[chan].connected) {
            long long ms = fzgx_platform_real_time_base() / (FZGX_TIME_BASE_HZ / 1000);
            OSReport("pad: port %d %s at %lld ms\n", chan + 1, in[chan].connected ? "connected" : "disconnected", ms);
            g_ready[chan] = false;
            g_motor[chan] = false; /* a controller that comes back starts still */
        }
        if (chan == 0 && in[chan].buttons != g_in[chan].buttons && ++g_button_logs <= BUTTON_LOG_MAX)
            OSReport("pad: port 1 buttons 0x%x -> 0x%x (stick %d,%d)\n", g_in[chan].buttons, in[chan].buttons,
                     in[chan].stick_x, in[chan].stick_y);
        g_in[chan] = in[chan];
        g_fresh[chan] = in[chan].connected && (g_poll & chan_bit(chan));
    }
}

/* -32768..32767 to the gate, rounded to nearest (-32768 rounds to -100 too) */
static s8 axis(int16_t v)
{
    return (s8)(((int)v * STICK_GATE + (v >= 0 ? 32767 / 2 : -32767 / 2)) / 32767);
}

static void make_status(const fzgx_pad_input *in, PADStatus *st)
{
    u16 button = 0;
    for (size_t i = 0; i < sizeof g_buttons / sizeof g_buttons[0]; i++)
        if (in->buttons & g_buttons[i].in) button |= g_buttons[i].out;
    st->button = button;
    st->stickX = axis(in->stick_x);
    st->stickY = axis(in->stick_y);
    st->substickX = axis(in->substick_x);
    st->substickY = axis(in->substick_y);
    st->triggerLeft = in->trigger_l;
    st->triggerRight = in->trigger_r;
}

/* --- PAD ------------------------------------------------------------------------------------ */

BOOL PADInit(void)
{
    g_pad_on = true;
    return TRUE;
}

/* Returns the channels read with a rumble motor (all connected ones here). */
u32 PADRead(PADStatus *status)
{
    u32 motor = 0;
    if (!g_latched) sample();
    for (int chan = 0; chan < FZGX_PAD_PORTS; chan++, status++) {
        memset(status, 0, sizeof *status);
        if (!g_pad_on || !g_in[chan].connected) {
            status->err = PAD_ERR_NO_CONTROLLER;
        } else if (!g_ready[chan]) {
            g_ready[chan] = true;
            status->err = PAD_ERR_NOT_READY;
        } else {
            make_status(&g_in[chan], status);
            status->err = PAD_ERR_NONE;
            motor |= chan_bit(chan);
        }
    }
    return motor;
}

/* The SDK re-probes the masked channels and reads their origin again: their next read is
 * PAD_ERR_NOT_READY. */
BOOL PADReset(u32 mask)
{
    for (int chan = 0; chan < FZGX_PAD_PORTS; chan++)
        if (mask & chan_bit(chan)) g_ready[chan] = false;
    return TRUE;
}

BOOL PADRecalibrate(u32 mask) { return PADReset(mask); }

/* The analog mode only chose how the controller packed its 8-byte answer; PADRead rebuilt the
 * same PADStatus from every mode, and SIGetResponse here always answers in mode 3. */
void PADSetAnalogMode(u32 mode) { (void)mode; }

/* 0 stop, 1 rumble, 2 stop hard; the SDK sends it in the channel's poll command. */
void PADControlMotor(s32 chan, u32 command)
{
    if (!g_pad_on || !valid(chan) || !g_in[chan].connected) return;
    SISetCommand(chan, (SI_CMD_POLL << 16) | (3u << 8) | (command & 3));
    SITransferCommands();
}

/* PADControlAllMotors: one command per channel, from an array of four. */
void fn_8001D32C(const u32 *commands)
{
    for (s32 chan = 0; chan < FZGX_PAD_PORTS; chan++) PADControlMotor(chan, commands[chan]);
}

/* --- SI ------------------------------------------------------------------------------------- */

static u32 type_of(s32 chan) { return g_in[chan].connected ? SI_GC_CONTROLLER : SI_ERROR_NO_RESPONSE; }

u32 SIProbe(s32 chan) { return valid(chan) ? type_of(chan) : SI_ERROR_NO_RESPONSE; }

u32 SIGetTypeAsync(s32 chan, SITypeAndStatusCallback callback)
{
    u32 type = SIProbe(chan);
    if (callback) callback(chan, type);
    return type;
}

BOOL SIIsChanBusy(s32 chan)
{
    (void)chan;
    return FALSE;
}

u32 SIGetStatus(s32 chan)
{
    if (!valid(chan) || !g_in[chan].connected) return SI_ERROR_NO_RESPONSE;
    return g_fresh[chan] ? SI_STATUS_RDST : 0;
}

/* A standard controller's answer to the poll in analog mode 3, as the SI received it: the
 * button bits (with "use origin" set) and the main stick in word 0, the C stick and the
 * triggers in word 1, stick bytes offset by 0x80. TRUE once per poll. */
BOOL SIGetResponse(s32 chan, void *data)
{
    if (!valid(chan) || !g_in[chan].connected || !g_fresh[chan]) return FALSE;
    PADStatus st;
    make_status(&g_in[chan], &st);
    u32 *w = data;
    w[0] = ((u32)(st.button | PAD_USE_ORIGIN) << 16) | ((u32)(u8)(st.stickX + 0x80) << 8) | (u8)(st.stickY + 0x80);
    w[1] = ((u32)(u8)(st.substickX + 0x80) << 24) | ((u32)(u8)(st.substickY + 0x80) << 16) |
           ((u32)st.triggerLeft << 8) | st.triggerRight;
    g_fresh[chan] = false;
    return TRUE;
}

u32 SIEnablePolling(u32 poll)
{
    g_poll |= poll & 0xF0000000u;
    return g_poll;
}

u32 SIDisablePolling(u32 poll)
{
    g_poll &= ~poll;
    return g_poll;
}

void SISetCommand(s32 chan, u32 command)
{
    if (!valid(chan)) return;
    g_cmd[chan] = command;
    g_cmd_pending |= chan_bit(chan);
}

/* Only a standard controller's poll command does anything: its low bits drive the motor.
 * Others (the steering wheel's force feedback) reach no device. */
void SITransferCommands(void)
{
    for (int chan = 0; chan < FZGX_PAD_PORTS; chan++) {
        if (!(g_cmd_pending & chan_bit(chan))) continue;
        if (((g_cmd[chan] >> 16) & 0xFF) == SI_CMD_POLL && g_in[chan].connected)
            set_motor(chan, (g_cmd[chan] & 3) == PAD_MOTOR_RUMBLE);
    }
    g_cmd_pending = 0;
}

/* A controller answers the type/reset command with its 3-byte type; nothing else gets an
 * answer. */
BOOL SITransfer(s32 chan, void *output, u32 outputBytes, void *input, u32 inputBytes, SICallback callback,
                OSTime delay)
{
    (void)delay;
    if (!valid(chan)) return FALSE;
    u32 sr = SI_ERROR_NO_RESPONSE;
    u8 cmd = outputBytes ? *(const u8 *)output : 0;
    if (g_in[chan].connected && outputBytes && (cmd == SI_CMD_TYPE || cmd == SI_CMD_RESET) && inputBytes >= 3) {
        u8 *in = input;
        in[0] = (u8)(SI_GC_CONTROLLER >> 24);
        in[1] = (u8)(SI_GC_CONTROLLER >> 16);
        in[2] = (u8)(SI_GC_CONTROLLER >> 8);
        sr = 0;
    }
    if (callback) callback(chan, sr, &g_context);
    return TRUE;
}

BOOL SIRegisterPollingHandler(__OSInterruptHandler handler)
{
    for (int i = 0; i < 4; i++)
        if (g_handlers[i] == handler) return TRUE;
    for (int i = 0; i < 4; i++)
        if (g_handlers[i] == NULL) {
            g_handlers[i] = handler;
            return TRUE;
        }
    return FALSE;
}

BOOL SIUnregisterPollingHandler(__OSInterruptHandler handler)
{
    for (int i = 0; i < 4; i++)
        if (g_handlers[i] == handler) {
            g_handlers[i] = NULL;
            return TRUE;
        }
    return FALSE;
}

void fzgx_pad_set_latched(int on) { g_latched = on != 0; }

void fzgx_pad_poll(void)
{
    sample();
    for (int i = 0; i < 4; i++)
        if (g_handlers[i]) g_handlers[i](OS_INTERRUPT_PI_SI, &g_context);
}
