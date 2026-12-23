/* Port side of the PAD/SI layer: the controller snapshot a backend hands over, and the poll the
 * port runs once per retrace. The SDK functions themselves are in pad.c, with the decomp's types.
 * Only standard types here: the libnx backend (pad_nx.c) includes this header but cannot include
 * the decomp's, whose u64/s64 differ from libnx's. */
#ifndef FZGX_PAD_PORT_H
#define FZGX_PAD_PORT_H

#include <stdbool.h>
#include <stdint.h>

#define FZGX_PAD_PORTS 4

/* Host-neutral controls, named after the GameCube controller they stand for. */
enum {
    FZGX_PAD_IN_A = 1u << 0,
    FZGX_PAD_IN_B = 1u << 1,
    FZGX_PAD_IN_X = 1u << 2,
    FZGX_PAD_IN_Y = 1u << 3,
    FZGX_PAD_IN_START = 1u << 4,
    FZGX_PAD_IN_Z = 1u << 5,
    FZGX_PAD_IN_L = 1u << 6,       /* digital click at the end of the L trigger's travel */
    FZGX_PAD_IN_R = 1u << 7,
    FZGX_PAD_IN_UP = 1u << 8,
    FZGX_PAD_IN_DOWN = 1u << 9,
    FZGX_PAD_IN_LEFT = 1u << 10,
    FZGX_PAD_IN_RIGHT = 1u << 11,
};

/* One port's controller. Sticks: -32768..32767, centre 0, right and up positive. Triggers:
 * 0 released .. 255 fully pressed. Fields other than connected are ignored when it is false. */
typedef struct fzgx_pad_input {
    bool connected;
    uint32_t buttons;              /* FZGX_PAD_IN_* */
    int16_t stick_x, stick_y;      /* main stick */
    int16_t substick_x, substick_y; /* C stick */
    uint8_t trigger_l, trigger_r;
} fzgx_pad_input;

/* sample fills all FZGX_PAD_PORTS entries; motor switches a port's rumble. Both run on the game
 * thread. NULL sample means no controller anywhere, NULL motor drops rumble. The Switch build
 * starts with the libnx backend below; host tests install their own. */
void fzgx_pad_set_backend(void (*sample)(fzgx_pad_input in[FZGX_PAD_PORTS]), void (*motor)(int port, bool on));

/* The console's SI polled the controllers at every field and then ran the polling handlers
 * (SIRegisterPollingHandler, PADSetSamplingCallback). Call once per retrace on the game thread:
 * takes a sample, makes it the SI response of the polled channels, runs the handlers. PADRead
 * takes its own sample, so the game sees fresh input even without this. */
void fzgx_pad_poll(void);

/* With the latch on, PADRead no longer takes a sample of its own: it returns the one of the last
 * fzgx_pad_poll, so every read of a tick sees the same controllers (the deterministic mode, and what an
 * exchange of inputs between two consoles needs). */
void fzgx_pad_set_latched(int on);

/* Online play: this console has one controller in the game, on `port` (0 to 3). At each sample `exchange` gets it
 * (player 1's controller here, with the buttons auto_input holds for that port) and fills all the ports with what the
 * game plays; it may wait. in arrives zeroed. The port's rumble goes to player 1's controller, the other ports' nowhere.
 * Use it with the latch on: one sample per tick. NULL: back to this console's own controllers. */
void fzgx_pad_set_exchange(int port, void (*exchange)(const fzgx_pad_input *mine, fzgx_pad_input in[FZGX_PAD_PORTS]));

#ifdef __SWITCH__
/* libnx backend (pad_nx.c): players 1-4, the handheld Joy-Cons on player 1. */
void fzgx_pad_nx_sample(fzgx_pad_input in[FZGX_PAD_PORTS]);
void fzgx_pad_nx_motor(int port, bool on);
/* The ports whose Switch L was down at the last sample (bit n = port n): no GameCube button, the CPU pilot's key. */
unsigned fzgx_pad_nx_l_held(void);
/* The four players and the styles they may use (whole controllers only); the launcher calls it too, before its Controller screen. */
void fzgx_pad_nx_configure(void);
#endif

#endif
