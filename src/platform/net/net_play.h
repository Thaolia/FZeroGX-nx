/* Online play as the launcher and the game see it: one session (net_session.h) over one socket (net_udp.h), and the
 * place where the game waits for the other console's controller.
 *
 * The launcher opens it and steps it until fzgx_np_status is FZGX_NET_LAUNCH; the game run then calls
 * fzgx_np_enter_game before its first tick, plugs fzgx_np_exchange into the pads (fzgx_pad_set_exchange) and hands
 * each tick's checksum to fzgx_np_sum. When the other console is gone the game goes on alone, its controller unplugged.
 * All on one thread at a time; standard types only. */
#ifndef FZGX_NET_PLAY_H
#define FZGX_NET_PLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "net_session.h"
#include "pad_port.h"

typedef struct fzgx_np_env {
    uint64_t (*now_ms)(void);
    /* Called every few milliseconds of a wait; false ends it (the app has to close). */
    bool (*running)(void);
    void (*log)(const char *fmt, ...);
} fzgx_np_env;

/* seed: any value that changes from one session to the next. False (logged) when the session cannot be opened. */
bool fzgx_np_host(const fzgx_np_env *env, const fzgx_net_identity *self, const fzgx_net_settings *settings, const void *card,
                  size_t card_bytes, uint32_t seed, uint16_t port);
bool fzgx_np_join(const fzgx_np_env *env, const fzgx_net_identity *self, uint32_t seed, const char *address);
/* Says goodbye and closes. Nothing without a session. */
void fzgx_np_close(void);

const fzgx_net *fzgx_np_session(void); /* NULL without one: the game is played on this console alone */
fzgx_net_state fzgx_np_status(void);

/* Receives and sends what is due, waiting at most wait_ms for a packet. */
void fzgx_np_step(int wait_ms);

/* Exchanges the pointer ranges with the other console, however long its game takes to load. True when both are ready. */
bool fzgx_np_enter_game(const fzgx_net_range ranges[FZGX_NET_RANGES]);
void fzgx_np_exchange(const fzgx_pad_input *mine, fzgx_pad_input in[FZGX_PAD_PORTS]);
/* period: how many ticks the checksum takes to cover the memory (0: not known); a tick that differs is logged with
 * its slice, tick % period. */
void fzgx_np_sum(uint32_t tick, uint32_t sum, uint32_t period);

#endif
