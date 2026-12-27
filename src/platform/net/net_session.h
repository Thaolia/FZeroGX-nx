/* The online session between two consoles that run the same NRO: who is there, the settings and the memory card
 * the host shares, then the controllers of every tick (lockstep with an input delay). Written for this port.
 *
 * The host is one of the two consoles, or a gateway (src/tools/gateway.py) that both consoles join: it shares a card
 * it holds, gives each console its player number and passes their packets on.
 *
 * Lockstep: at tick T each console queues its own controller for tick T + delay and plays T with what both queued
 * for it. Nothing else crosses the network while the game runs, which the deterministic mode makes enough: the same
 * inputs from the same start give the same game. Ticks 1 to `delay` are played with both controllers at rest.
 *
 * The order of a session (H host, G guest):
 *   G HELLO -> H WELCOME (settings, player number, card size and checksum) or REFUSE (reason)
 *   a gateway answers a G that holds the card with WAIT until the other one does too
 *   G CARD_REQ (up to 32 piece numbers) -> H one CARD per piece, until G holds them all and the checksum matches
 *   G DONE -> H GO: both launchers start the game (FZGX_NET_LAUNCH)
 *   both READY: where this console's memory lies (the checksum's pointer ranges, net_sum.h), known only now
 *   both INPUT, every tick: the controllers the other has not acknowledged, and the last ticks' checksums
 *   BYE when one leaves
 * UDP loses, repeats and reorders packets: whoever waits asks again, and an answer is never needed twice.
 *
 * No socket, clock or thread here: the caller passes the packets in and out and the time in milliseconds
 * (net_udp.h is the transport). Standard types only. One caller at a time. */
#ifndef FZGX_NET_SESSION_H
#define FZGX_NET_SESSION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    FZGX_NET_PROTOCOL = 2,
    FZGX_NET_PACKET_MAX = 1200, /* under any usual path's limit: no packet is cut in two on the way */
    FZGX_NET_PLAYERS = 2,       /* one controller per console: port 1 or 2, as the host or the gateway says */
    FZGX_NET_DELAY_MAX = 10,
    FZGX_NET_DELAY_DEFAULT = 2,
    FZGX_NET_RANGES = 3,
    FZGX_NET_CARD_MAX = 16 << 20, /* the largest card image, 128 Mbit */
    FZGX_NET_BUILD_MAX = 64
};

typedef enum {
    FZGX_NET_LISTEN,  /* host: no guest yet */
    FZGX_NET_CALLING, /* guest: no answer yet */
    FZGX_NET_CARD,    /* the card is on its way */
    FZGX_NET_DONE,    /* guest: holds the card, waits for GO */
    FZGX_NET_LAUNCH,  /* the launchers' part is over: start the game, then fzgx_net_enter_game */
    FZGX_NET_READY,   /* the game is loaded here, not known to be on the other side */
    FZGX_NET_RUN,
    FZGX_NET_REFUSED, /* fzgx_net_refusal says why */
    FZGX_NET_LOST,    /* nothing received for too long */
    FZGX_NET_LEFT     /* the other side said goodbye */
} fzgx_net_state;

typedef enum {
    FZGX_NET_OK,
    FZGX_NET_BAD_PROTOCOL,
    FZGX_NET_BAD_BUILD,  /* another NRO: the same source built twice does not count as the same */
    FZGX_NET_BAD_DISC,
    FZGX_NET_BAD_SCRIPT, /* the auto_input scripts differ (test runs) */
    FZGX_NET_BAD_CARD,   /* the card cannot be shared or came through wrong */
    FZGX_NET_BUSY        /* a gateway whose two places are taken */
} fzgx_net_reason;

/* What must be equal on both consoles. */
typedef struct fzgx_net_identity {
    char build[FZGX_NET_BUILD_MAX]; /* the log's build line, link time included */
    char game_id[8];
    uint8_t revision;
    uint32_t script; /* CRC-32 of auto_input, 0 without one */
} fzgx_net_identity;

/* What the game reads of the settings: the guest plays with the host's. */
typedef struct fzgx_net_settings {
    uint8_t delay;      /* ticks, 1 to FZGX_NET_DELAY_MAX */
    uint8_t refresh_hz; /* 50 or 60 */
    uint8_t wide;       /* the save's Wide Screen option read as on (4:3 stretch) */
    uint8_t audio;
    uint8_t one_view; /* each console shows its own player only, on the whole screen; 0: the game's split screen */
} fzgx_net_settings;

/* One controller, a pad_port.h snapshot: the buttons' low 16 bits, raw sticks and triggers. */
typedef struct fzgx_net_pad {
    uint16_t buttons;
    int16_t stick_x, stick_y, substick_x, substick_y;
    uint8_t trigger_l, trigger_r;
} fzgx_net_pad;

typedef struct fzgx_net_range {
    uint64_t lo, hi;
    uint8_t keep_offset, tag;
} fzgx_net_range;

typedef struct fzgx_net fzgx_net;

/* The host shares `card` (copied); the guest receives it (fzgx_net_card). `id` picks the session's number: give it a
 * random value. NULL without memory or for settings or a card that cannot be used. */
fzgx_net *fzgx_net_host(const fzgx_net_identity *self, const fzgx_net_settings *settings, const void *card, size_t card_bytes, uint32_t id);
fzgx_net *fzgx_net_join(const fzgx_net_identity *self, uint32_t id, uint64_t now_ms);
void fzgx_net_free(fzgx_net *n);

fzgx_net_state fzgx_net_status(const fzgx_net *n);
fzgx_net_reason fzgx_net_refusal(const fzgx_net *n);
bool fzgx_net_is_host(const fzgx_net *n);
int fzgx_net_player(const fzgx_net *n); /* this console's controller, 0 or 1; a guest learns it with the welcome */
const fzgx_net_settings *fzgx_net_get_settings(const fzgx_net *n); /* the host's, once past CALLING */
const void *fzgx_net_card(const fzgx_net *n, size_t *bytes);       /* the shared card, once at LAUNCH */
void fzgx_net_progress(const fzgx_net *n, unsigned *done, unsigned *total); /* card pieces, guest only */
const char *fzgx_net_reason_text(fzgx_net_reason r);

/* A packet arrived. Anything malformed, foreign or out of place is ignored. */
void fzgx_net_receive(fzgx_net *n, const void *packet, size_t bytes, uint64_t now_ms);
/* The next packet due, written to out; 0 when none is. Call until it returns 0, whenever something was received or
 * queued and every few milliseconds while waiting. Also where silence turns into FZGX_NET_LOST. */
size_t fzgx_net_send(fzgx_net *n, uint8_t out[FZGX_NET_PACKET_MAX], uint64_t now_ms);
/* The goodbye packet, for the caller to send a few times as it leaves. */
size_t fzgx_net_goodbye(const fzgx_net *n, uint8_t out[FZGX_NET_PACKET_MAX]);

/* From LAUNCH: the game's memory is laid out, ranges say where. RUN follows once the other side's are here. */
void fzgx_net_enter_game(fzgx_net *n, const fzgx_net_range ranges[FZGX_NET_RANGES], uint64_t now_ms);
const fzgx_net_range *fzgx_net_peer_ranges(const fzgx_net *n); /* NULL before they came */

/* In RUN, at each tick in order from 1: queues this console's controller, then once fzgx_net_have is true
 * fzgx_net_pads gives both players' for the tick. */
void fzgx_net_tick(fzgx_net *n, const fzgx_net_pad *local);
bool fzgx_net_have(const fzgx_net *n);
void fzgx_net_pads(const fzgx_net *n, fzgx_net_pad out[FZGX_NET_PLAYERS]);
uint32_t fzgx_net_ticks(const fzgx_net *n);

/* This console's checksum of a tick. The other side's are compared as they come; each tick that differs is returned
 * once by fzgx_net_take_desync (false: no more; the oldest are dropped if nobody asks). */
void fzgx_net_sum(fzgx_net *n, uint32_t tick, uint32_t sum);
bool fzgx_net_take_desync(fzgx_net *n, uint32_t *tick, uint32_t *ours, uint32_t *theirs);
/* Ticks compared so far, and how many differed. */
void fzgx_net_sum_counts(const fzgx_net *n, uint32_t *compared, uint32_t *differing);

uint32_t fzgx_net_crc32(const void *data, size_t bytes);

#endif
