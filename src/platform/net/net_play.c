#include "net_play.h"

#include <errno.h>
#include <string.h>

#include "net_udp.h"

enum {
    WAIT_STEP = 4,       /* ms of one wait for a packet: how late `running` may be asked */
    WAIT_LOG = 2000,     /* ms: a wait this long is logged, and again each time it lasts as long */
    STAT_TICKS = 600,    /* ticks between two lines of the log on how the exchange goes */
    DESYNC_LOGS = 200,
    GOODBYES = 3,
    RECEIVE_MAX = 256    /* packets of one step: a flood does not hold the game for ever */
};

static fzgx_np_env g_env;
static fzgx_net *g_net;
static fzgx_udp *g_udp;
static bool g_gone; /* the end of the exchange was logged */
static unsigned g_desync_logs;
static struct { uint64_t ms, worst; unsigned ticks, waits; } g_stat;

const fzgx_net *fzgx_np_session(void) { return g_net; }
fzgx_net_state fzgx_np_status(void) { return g_net ? fzgx_net_status(g_net) : FZGX_NET_LEFT; }

static bool opened(const char *what)
{
    if (g_net && g_udp) {
        g_gone = false;
        g_desync_logs = 0;
        memset(&g_stat, 0, sizeof g_stat);
        return true;
    }
    g_env.log("online: %s failed: %s", what, g_net ? strerror(errno) : "no memory, or settings that cannot be shared");
    fzgx_net_free(g_net);
    fzgx_udp_close(g_udp);
    g_net = NULL;
    g_udp = NULL;
    return false;
}

bool fzgx_np_host(const fzgx_np_env *env, const fzgx_net_identity *self, const fzgx_net_settings *settings, const void *card,
                  size_t card_bytes, uint32_t seed, uint16_t port)
{
    fzgx_np_close();
    g_env = *env;
    g_net = fzgx_net_host(self, settings, card, card_bytes, seed);
    if (g_net) g_udp = fzgx_udp_listen(port);
    if (!opened("hosting")) return false;
    env->log("online: hosting on UDP port %u, delay %u ticks, card of %u KiB", (unsigned)port, (unsigned)settings->delay, (unsigned)(card_bytes >> 10));
    return true;
}

bool fzgx_np_join(const fzgx_np_env *env, const fzgx_net_identity *self, uint32_t seed, const char *address)
{
    fzgx_np_close();
    g_env = *env;
    g_net = fzgx_net_join(self, seed, env->now_ms());
    if (g_net) g_udp = fzgx_udp_call(address);
    if (!opened("joining")) return false;
    env->log("online: calling %s", address);
    return true;
}

void fzgx_np_close(void)
{
    if (!g_net) return;
    uint8_t out[FZGX_NET_PACKET_MAX];
    const size_t n = fzgx_net_goodbye(g_net, out);
    for (int i = 0; n && i < GOODBYES; i++) fzgx_udp_send(g_udp, out, n);
    uint32_t compared, differing;
    fzgx_net_sum_counts(g_net, &compared, &differing);
    g_env.log("online: closed at tick %u, %u ticks compared, %u differing", (unsigned)fzgx_net_ticks(g_net), (unsigned)compared, (unsigned)differing);
    fzgx_net_free(g_net);
    fzgx_udp_close(g_udp);
    g_net = NULL;
    g_udp = NULL;
}

/* A host listens to anyone until someone's hello is accepted, then to them alone. */
static void receive_all(void)
{
    uint8_t in[FZGX_NET_PACKET_MAX + 1]; /* one more: a longer packet is seen as too long, not cut to size */
    uint8_t out[FZGX_NET_PACKET_MAX];
    size_t n;
    for (int i = 0; i < RECEIVE_MAX && (n = fzgx_udp_receive(g_udp, in, sizeof in)) != 0; i++) {
        fzgx_net_receive(g_net, in, n, g_env.now_ms());
        const bool open = fzgx_net_status(g_net) == FZGX_NET_LISTEN;
        fzgx_udp_hold(g_udp, !open);
        if (open) /* its answer (a refusal) goes to this sender, before the next one is heard */
            for (size_t k; (k = fzgx_net_send(g_net, out, g_env.now_ms())) != 0;) fzgx_udp_send(g_udp, out, k);
    }
}

static void send_all(void)
{
    uint8_t out[FZGX_NET_PACKET_MAX];
    for (size_t n; (n = fzgx_net_send(g_net, out, g_env.now_ms())) != 0;) fzgx_udp_send(g_udp, out, n);
    if (fzgx_net_status(g_net) == FZGX_NET_LISTEN) fzgx_udp_hold(g_udp, false); /* the guest gave up */
}

void fzgx_np_step(int wait_ms)
{
    if (!g_net) return;
    receive_all();
    send_all();
    if (wait_ms <= 0) return;
    fzgx_udp_wait(g_udp, wait_ms);
    receive_all();
    send_all();
}

static void log_end(void)
{
    if (g_gone) return;
    g_gone = true;
    g_env.log("online: the other console %s at tick %u: play goes on here alone",
              fzgx_net_status(g_net) == FZGX_NET_LEFT ? "left" : "no longer answers", (unsigned)fzgx_net_ticks(g_net));
}

bool fzgx_np_enter_game(const fzgx_net_range ranges[FZGX_NET_RANGES])
{
    if (!g_net) return false;
    const uint64_t t0 = g_env.now_ms();
    fzgx_net_enter_game(g_net, ranges, t0);
    while (fzgx_net_status(g_net) == FZGX_NET_READY && g_env.running()) fzgx_np_step(WAIT_STEP);
    if (fzgx_net_status(g_net) != FZGX_NET_RUN) {
        g_env.log("online: the other console did not start its game (state %d)", (int)fzgx_net_status(g_net));
        return false;
    }
    char peer[32];
    g_env.log("online: both games are ready after %u ms; this console is player %d, the other one is %s", (unsigned)(g_env.now_ms() - t0),
              fzgx_net_player(g_net) + 1, fzgx_udp_peer(g_udp, peer));
    return true;
}

static fzgx_net_pad to_net(const fzgx_pad_input *p)
{
    return (fzgx_net_pad){(uint16_t)p->buttons, p->stick_x, p->stick_y, p->substick_x, p->substick_y, p->trigger_l, p->trigger_r};
}

static fzgx_pad_input from_net(const fzgx_net_pad *p)
{
    return (fzgx_pad_input){true, p->buttons, p->stick_x, p->stick_y, p->substick_x, p->substick_y, p->trigger_l, p->trigger_r};
}

void fzgx_np_exchange(const fzgx_pad_input *mine, fzgx_pad_input in[FZGX_PAD_PORTS])
{
    if (!g_net) {
        in[0] = *mine;
        return;
    }
    const int me = fzgx_net_player(g_net);
    if (fzgx_net_status(g_net) == FZGX_NET_RUN) {
        const fzgx_net_pad local = to_net(mine);
        fzgx_net_tick(g_net, &local);
        const uint64_t t0 = g_env.now_ms();
        uint64_t logged = t0;
        fzgx_np_step(0);
        bool waited = false;
        while (!fzgx_net_have(g_net) && fzgx_net_status(g_net) == FZGX_NET_RUN && g_env.running()) {
            waited = true;
            fzgx_np_step(WAIT_STEP);
            const uint64_t now = g_env.now_ms();
            if (now - logged < WAIT_LOG) continue;
            logged = now;
            g_env.log("online: tick %u has waited %u ms for the other console", (unsigned)fzgx_net_ticks(g_net), (unsigned)(now - t0));
        }
        const uint64_t ms = g_env.now_ms() - t0;
        g_stat.waits += waited;
        g_stat.ms += ms;
        if (ms > g_stat.worst) g_stat.worst = ms;
        if (++g_stat.ticks == STAT_TICKS) {
            uint32_t compared, differing;
            fzgx_net_sum_counts(g_net, &compared, &differing);
            g_env.log("online: tick %u: %u of the last %u ticks waited, %u ms in all, %u worst; %u checksums compared, %u differing",
                      (unsigned)fzgx_net_ticks(g_net), g_stat.waits, g_stat.ticks, (unsigned)g_stat.ms, (unsigned)g_stat.worst, (unsigned)compared,
                      (unsigned)differing);
            memset(&g_stat, 0, sizeof g_stat);
        }
        /* What came before the end is still played: both consoles stop at the same controllers. */
        if (fzgx_net_have(g_net)) {
            fzgx_net_pad pads[FZGX_NET_PLAYERS];
            fzgx_net_pads(g_net, pads);
            for (int p = 0; p < FZGX_NET_PLAYERS; p++) in[p] = from_net(&pads[p]);
            return;
        }
    }
    if (fzgx_net_status(g_net) != FZGX_NET_RUN) log_end();
    in[me] = *mine;
}

void fzgx_np_sum(uint32_t tick, uint32_t sum, uint32_t period)
{
    if (!g_net || fzgx_net_status(g_net) != FZGX_NET_RUN) return;
    fzgx_net_sum(g_net, tick, sum);
    uint32_t at, ours, theirs;
    while (fzgx_net_take_desync(g_net, &at, &ours, &theirs)) {
        if (g_desync_logs >= DESYNC_LOGS) continue;
        g_env.log("online: tick %u differs: checksum 0x%08x here, 0x%08x there (slice %u)", (unsigned)at, (unsigned)ours, (unsigned)theirs,
                  period ? (unsigned)(at % period) : 0u);
        if (++g_desync_logs == DESYNC_LOGS) g_env.log("online: %u differing ticks logged, no more", g_desync_logs);
    }
}
