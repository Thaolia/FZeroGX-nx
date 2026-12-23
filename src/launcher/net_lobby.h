/* The launcher's side of online play: the console's network, what this console says of itself, the card the host shares
 * and the copy the guest plays with. The session itself is net_play.h's. */
#ifndef FZGX_NET_LOBBY_H
#define FZGX_NET_LOBBY_H

#include <stdbool.h>

#include "config.h"
#include "launch.h"

/* Opens a session as a host (sharing l's card and settings) or as the guest of `address`. shown gets the address to put
 * on the screen: the host's own, or the one called. False (logged) without a network, a card or an address. */
bool fzgx_lobby_open(int role, const char *address, int delay, const char *build, const fzgx_launch *l, char shown[FZGX_ADDRESS_MAX]);
/* The session is at FZGX_NET_LAUNCH: l becomes the launch both consoles make. The guest takes the host's settings and a
 * copy of its card, kept in a file of its own (its own card is not touched). False when that copy cannot be written. */
bool fzgx_lobby_finish(fzgx_launch *l);
/* Ends the session, if any, and leaves the network. */
void fzgx_lobby_close(void);

#endif
