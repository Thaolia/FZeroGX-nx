/* Online play over real sockets: two processes on 127.0.0.1, the host here, the guest in a child, a stranger beside. */
#include "net_play.h"
#include "net_udp.h"

#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int g_failed;
static const char *g_who = "host";
#define CHECK(c)                                                              \
    do {                                                                      \
        if (!(c)) {                                                           \
            printf("%s:%d: %s: FAILED: %s\n", __FILE__, __LINE__, g_who, #c); \
            g_failed++;                                                       \
        }                                                                     \
    } while (0)

static char g_log[1 << 16];
static void log_line(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    const size_t at = strlen(g_log);
    vsnprintf(g_log + at, sizeof g_log - at, fmt, ap);
    va_end(ap);
    strncat(g_log, "\n", sizeof g_log - strlen(g_log) - 1);
}

static uint64_t now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000;
}

static uint64_t g_deadline;
static bool running(void) { return now_ms() < g_deadline; }

static const fzgx_np_env ENV = {now_ms, running, log_line};
static const fzgx_net_identity ID = {"test build", "GFZE01", 0, 0};
static const fzgx_net_settings SET = {2, 60, 1, 1, 0};
static const fzgx_net_range RANGES[2][3] = {{{1, 2, 1, 1}, {3, 4, 1, 2}, {5, 6, 0, 3}}, {{11, 12, 1, 1}, {13, 14, 1, 2}, {15, 16, 0, 3}}};
enum { TICKS = 700, DELAY = 2, CARD = 65536 + 77 };

static uint8_t card_byte(int i) { return (uint8_t)(i * 7 + (i >> 8)); }

static fzgx_pad_input held(int player, int t)
{
    fzgx_pad_input p = {true, (uint32_t)(t * (player + 3)) & 0xFFF, (int16_t)(t * 40 - 9000), (int16_t)-t, (int16_t)(player * 100 + t), -32768,
                        (uint8_t)t, (uint8_t)(255 - t)};
    return p;
}

static bool same(const fzgx_pad_input *a, const fzgx_pad_input *b)
{
    return a->connected == b->connected && a->buttons == b->buttons && a->stick_x == b->stick_x && a->stick_y == b->stick_y &&
           a->substick_x == b->substick_x && a->substick_y == b->substick_y && a->trigger_l == b->trigger_l && a->trigger_r == b->trigger_r;
}

static void nap(long ms)
{
    struct timespec t = {ms / 1000, ms % 1000 * 1000000};
    nanosleep(&t, NULL);
}

static void play(int me)
{
    while (fzgx_np_status() != FZGX_NET_LAUNCH && running() && fzgx_np_status() < FZGX_NET_REFUSED) fzgx_np_step(5);
    CHECK(fzgx_np_status() == FZGX_NET_LAUNCH);
    for (int i = 0; i < 20; i++) fzgx_np_step(5); /* the other side's DONE may come again */
    size_t n = 0;
    const uint8_t *card = fzgx_net_card(fzgx_np_session(), &n);
    CHECK(n == CARD);
    for (int i = 0; i < CARD && n == CARD; i++)
        if (card[i] != card_byte(i)) {
            CHECK(!"card");
            break;
        }
    if (me == 0) nap(150); /* its game loads longer */
    CHECK(fzgx_np_enter_game(RANGES[me]));
    CHECK(fzgx_net_peer_ranges(fzgx_np_session())[1].lo == RANGES[1 - me][1].lo);
    int wrong = 0;
    for (int t = 1; t <= TICKS; t++) {
        const fzgx_pad_input mine = held(me, t);
        fzgx_pad_input in[FZGX_PAD_PORTS];
        memset(in, 0, sizeof in);
        fzgx_np_exchange(&mine, in);
        for (int p = 0; p < FZGX_PAD_PORTS; p++) {
            fzgx_pad_input want;
            memset(&want, 0, sizeof want);
            if (p < 2 && t <= DELAY) want.connected = true;
            else if (p < 2) want = held(p, t - DELAY);
            wrong += !same(&in[p], &want);
        }
        fzgx_np_sum((uint32_t)t, (uint32_t)(t * 3 + (me == 1 && t == 100)), 652);
        if (t % (me ? 7 : 5) == 0) nap(1);
    }
    CHECK(wrong == 0);
}

static void test_parse(void)
{
    uint8_t ip[4];
    uint16_t port;
    CHECK(fzgx_udp_parse("192.168.1.20", ip, &port) && ip[0] == 192 && ip[1] == 168 && ip[2] == 1 && ip[3] == 20 && port == FZGX_UDP_PORT);
    CHECK(fzgx_udp_parse("10.0.0.255:65535", ip, &port) && ip[3] == 255 && port == 65535);
    static const char *const BAD[] = {"", "1.2.3", "1.2.3.", "1.2.3.4.5", "256.1.1.1", "1.2.3.4:", "1.2.3.4:0", "1.2.3.4:65536", "1.2.3.4 ",
                                      "a.b.c.d", "1..2.3", "0001.2.3.4", "1.2.3.4:123456789012"};
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++)
        if (fzgx_udp_parse(BAD[i], ip, &port)) {
            printf("accepted: %s\n", BAD[i]);
            g_failed++;
        }
}

int main(void)
{
    signal(SIGPIPE, SIG_IGN);
    g_deadline = now_ms() + 40000;
    test_parse();
    static uint8_t card[CARD];
    for (int i = 0; i < CARD; i++) card[i] = card_byte(i);
    uint16_t port = (uint16_t)(20000 + getpid() % 30000);
    for (int tries = 0; tries < 20 && !fzgx_np_host(&ENV, &ID, &SET, card, CARD, 99, port); tries++) port++;
    CHECK(fzgx_np_session() != NULL && fzgx_np_status() == FZGX_NET_LISTEN);

    char address[40];
    snprintf(address, sizeof address, "127.0.0.1:%u", (unsigned)port);
    /* a stranger with another NRO is refused, and keeps on sending all along */
    fzgx_net_identity other = ID;
    strcpy(other.build, "another build");
    fzgx_net *stranger = fzgx_net_join(&other, 1, now_ms());
    fzgx_udp *s = fzgx_udp_call(address);
    uint8_t hello[FZGX_NET_PACKET_MAX], b[FZGX_NET_PACKET_MAX];
    const size_t hn = fzgx_net_send(stranger, hello, now_ms());
    for (int i = 0; i < 100 && fzgx_net_status(stranger) != FZGX_NET_REFUSED; i++) {
        fzgx_udp_send(s, hello, hn);
        fzgx_np_step(5);
        const size_t n = fzgx_udp_receive(s, b, sizeof b);
        fzgx_net_receive(stranger, b, n, now_ms());
    }
    CHECK(fzgx_net_status(stranger) == FZGX_NET_REFUSED && fzgx_net_refusal(stranger) == FZGX_NET_BAD_BUILD);
    CHECK(fzgx_np_status() == FZGX_NET_LISTEN);

    fflush(stdout);
    const pid_t child = fork();
    if (child == 0) {
        /* the host's session and socket belong to the parent: only forget them (np_close would log and say goodbye) */
        g_who = "guest";
        g_failed = 0;
        g_log[0] = 0;
        fzgx_np_close(); /* LISTEN: no goodbye is owed */
        CHECK(fzgx_np_join(&ENV, &ID, 7, address));
        play(1);
        CHECK(strstr(g_log, "tick 100 differs: checksum 0x0000012d here, 0x0000012c there (slice 100)") != NULL);
        fzgx_np_close();
        if (g_failed) fputs(g_log, stdout);
        fflush(stdout);
        _exit(g_failed != 0);
    }
    const pid_t noise = fork();
    if (noise == 0) {
        for (;;) {
            fzgx_udp_send(s, hello, hn);
            nap(1);
        }
    }
    play(0);
    CHECK(strstr(g_log, "tick 100 differs: checksum 0x0000012c here, 0x0000012d there (slice 100)") != NULL);
    int status = 1;
    CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    kill(noise, SIGKILL);
    waitpid(noise, NULL, 0);

    /* the guest is gone: what it had sent is played, then this console goes on alone */
    fzgx_pad_input in[FZGX_PAD_PORTS];
    const fzgx_pad_input mine = held(0, 1);
    for (int t = 0; t < 10; t++) {
        memset(in, 0, sizeof in);
        fzgx_np_exchange(&mine, in);
    }
    CHECK(fzgx_np_status() == FZGX_NET_LEFT);
    CHECK(same(&in[0], &mine) && !in[1].connected);
    CHECK(strstr(g_log, "the other console left at tick") != NULL);
    fzgx_np_close();
    CHECK(fzgx_np_session() == NULL);
    memset(in, 0, sizeof in);
    fzgx_np_exchange(&mine, in);
    CHECK(same(&in[0], &mine) && !in[1].connected);

    fzgx_net_free(stranger);
    fzgx_udp_close(s);
    if (g_failed) {
        printf("%stest_net_play: %d failed\n", g_log, g_failed);
        return 1;
    }
    printf("test_net_play: OK\n");
    return 0;
}
