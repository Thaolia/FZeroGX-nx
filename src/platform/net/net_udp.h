/* The online session's transport: one UDP socket and one peer. BSD sockets, the same code on the Switch (after
 * socketInitialize) and on the PC. IPv4 only. */
#ifndef FZGX_NET_UDP_H
#define FZGX_NET_UDP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { FZGX_UDP_PORT = 41990 };

typedef struct fzgx_udp fzgx_udp;

/* Waits for whoever calls on `port`: packets go back to the sender of the last one received, until the peer is held. */
fzgx_udp *fzgx_udp_listen(uint16_t port);
/* Calls "a.b.c.d" or "a.b.c.d:port". NULL for anything else, or without a socket (errno). */
fzgx_udp *fzgx_udp_call(const char *address);
void fzgx_udp_close(fzgx_udp *u);

/* True: only the sender of the last packet is listened to from now on. */
void fzgx_udp_hold(fzgx_udp *u, bool hold);

/* One packet if one is there (its size), else 0. Never waits. */
size_t fzgx_udp_receive(fzgx_udp *u, void *buf, size_t size);
/* Lost without a word when it cannot leave, like any packet. False only when nobody is known to send to, or the socket fails. */
bool fzgx_udp_send(fzgx_udp *u, const void *buf, size_t bytes);
/* Until a packet is there or ms have passed. */
void fzgx_udp_wait(fzgx_udp *u, int ms);

/* The peer as "a.b.c.d:port", "-" while unknown. */
const char *fzgx_udp_peer(const fzgx_udp *u, char out[32]);

/* Splits "a.b.c.d[:port]"; ip gets the four numbers. False for anything else. */
bool fzgx_udp_parse(const char *text, uint8_t ip[4], uint16_t *port);

#endif
