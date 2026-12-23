#include "net_udp.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

struct fzgx_udp {
    int fd;
    bool caller; /* connected: plain recv and send (Ryujinx 1.1.1375 stops at a recvfrom that returns an address) */
    bool held, known;
    struct sockaddr_in peer;
};

bool fzgx_udp_parse(const char *text, uint8_t ip[4], uint16_t *port)
{
    unsigned v[4], p = FZGX_UDP_PORT;
    const char *s = text;
    for (int i = 0; i < 4; i++) {
        if (i && *s++ != '.') return false;
        int digits = 0;
        for (v[i] = 0; *s >= '0' && *s <= '9' && digits < 4; digits++) v[i] = v[i] * 10 + (unsigned)(*s++ - '0');
        if (!digits || digits > 3 || v[i] > 255) return false;
        ip[i] = (uint8_t)v[i];
    }
    if (*s == ':') {
        int digits = 0;
        s++;
        for (p = 0; *s >= '0' && *s <= '9' && digits < 6; digits++) p = p * 10 + (unsigned)(*s++ - '0');
        if (!digits || !p || p > 65535) return false;
    }
    if (*s) return false;
    *port = (uint16_t)p;
    return true;
}

static fzgx_udp *open_socket(void)
{
    fzgx_udp *u = calloc(1, sizeof *u);
    if (!u) return NULL;
    u->fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (u->fd < 0) {
        free(u);
        return NULL;
    }
    const int flags = fcntl(u->fd, F_GETFL, 0);
    if (flags < 0 || fcntl(u->fd, F_SETFL, flags | O_NONBLOCK) != 0) {
        const int e = errno;
        fzgx_udp_close(u);
        errno = e;
        return NULL;
    }
    return u;
}

fzgx_udp *fzgx_udp_listen(uint16_t port)
{
    fzgx_udp *u = open_socket();
    if (!u) return NULL;
    struct sockaddr_in at;
    memset(&at, 0, sizeof at);
    at.sin_family = AF_INET;
    at.sin_addr.s_addr = htonl(INADDR_ANY);
    at.sin_port = htons(port);
    if (bind(u->fd, (struct sockaddr *)&at, sizeof at) != 0) {
        const int e = errno;
        fzgx_udp_close(u);
        errno = e;
        return NULL;
    }
    return u;
}

fzgx_udp *fzgx_udp_call(const char *address)
{
    uint8_t ip[4];
    uint16_t port;
    if (!fzgx_udp_parse(address, ip, &port)) {
        errno = EINVAL;
        return NULL;
    }
    fzgx_udp *u = open_socket();
    if (!u) return NULL;
    u->peer.sin_family = AF_INET;
    u->peer.sin_port = htons(port);
    memcpy(&u->peer.sin_addr, ip, 4);
    if (connect(u->fd, (struct sockaddr *)&u->peer, sizeof u->peer) != 0) {
        const int e = errno;
        fzgx_udp_close(u);
        errno = e;
        return NULL;
    }
    u->caller = u->known = true;
    return u;
}

void fzgx_udp_close(fzgx_udp *u)
{
    if (!u) return;
    close(u->fd);
    free(u);
}

void fzgx_udp_hold(fzgx_udp *u, bool hold) { u->held = hold && u->known; }

size_t fzgx_udp_receive(fzgx_udp *u, void *buf, size_t size)
{
    if (u->caller) {
        const ssize_t n = recv(u->fd, buf, size, 0); /* an error is a packet that never came: nobody there yet */
        return n > 0 ? (size_t)n : 0;
    }
    for (int foreign = 0; foreign < 64; foreign++) { /* a flood of strangers' packets does not hold the caller */
        struct sockaddr_in from;
        socklen_t len = sizeof from;
        memset(&from, 0, sizeof from);
        const ssize_t n = recvfrom(u->fd, buf, size, 0, (struct sockaddr *)&from, &len);
        if (n <= 0) return 0;
        if (u->held && (from.sin_addr.s_addr != u->peer.sin_addr.s_addr || from.sin_port != u->peer.sin_port)) continue;
        u->peer = from;
        u->known = true;
        return (size_t)n;
    }
    return 0;
}

bool fzgx_udp_send(fzgx_udp *u, const void *buf, size_t bytes)
{
    if (!u->known) return false;
    const ssize_t n = u->caller ? send(u->fd, buf, bytes, 0) : sendto(u->fd, buf, bytes, 0, (struct sockaddr *)&u->peer, sizeof u->peer);
    return n >= 0 || errno == EAGAIN || errno == EWOULDBLOCK || errno == ECONNREFUSED || errno == ENOBUFS || errno == EHOSTUNREACH ||
           errno == ENETUNREACH;
}

void fzgx_udp_wait(fzgx_udp *u, int ms)
{
    struct pollfd p = {u->fd, POLLIN, 0};
    poll(&p, 1, ms);
}

const char *fzgx_udp_peer(const fzgx_udp *u, char out[32])
{
    const uint8_t *ip = (const uint8_t *)&u->peer.sin_addr;
    if (!u->known) return strcpy(out, "-");
    snprintf(out, 32, "%u.%u.%u.%u:%u", ip[0], ip[1], ip[2], ip[3], (unsigned)ntohs(u->peer.sin_port));
    return out;
}
