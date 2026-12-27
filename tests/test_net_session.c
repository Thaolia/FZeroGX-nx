/* The online session (src/platform/net/net_session.c) over a simulated link that loses, repeats and delays packets. */
#include "net_session.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failed;
#define CHECK(c)                                                    \
    do {                                                            \
        if (!(c)) {                                                 \
            printf("%s:%d: FAILED: %s\n", __FILE__, __LINE__, #c);  \
            g_failed++;                                             \
        }                                                           \
    } while (0)

static uint32_t g_rand = 12345;
static uint32_t rnd(void)
{
    g_rand ^= g_rand << 13;
    g_rand ^= g_rand >> 17;
    g_rand ^= g_rand << 5;
    return g_rand;
}

/* --- the link: packets in flight, each with the time it arrives ----------------------------------- */

enum { FLIGHT = 4096 };
typedef struct packet { bool used; int to; uint64_t at; size_t n; uint8_t b[FZGX_NET_PACKET_MAX]; } packet;
static packet g_air[FLIGHT];
static struct { unsigned loss, repeat, min_ms, spread_ms; } g_link; /* loss and repeat in percent */
static uint64_t g_now;
static size_t g_largest;

static void link_reset(unsigned loss, unsigned repeat, unsigned min_ms, unsigned spread_ms)
{
    memset(g_air, 0, sizeof g_air);
    g_link.loss = loss;
    g_link.repeat = repeat;
    g_link.min_ms = min_ms;
    g_link.spread_ms = spread_ms;
}

static void launch(int to, const uint8_t *b, size_t n)
{
    if (n > g_largest) g_largest = n;
    const int copies = rnd() % 100 < g_link.repeat ? 2 : 1;
    for (int c = 0; c < copies; c++) {
        if (rnd() % 100 < g_link.loss) continue;
        for (int i = 0; i < FLIGHT; i++) {
            if (g_air[i].used) continue;
            g_air[i].used = true;
            g_air[i].to = to;
            g_air[i].at = g_now + g_link.min_ms + (g_link.spread_ms ? rnd() % g_link.spread_ms : 0);
            g_air[i].n = n;
            memcpy(g_air[i].b, b, n);
            break;
        }
    }
}

/* Both ends exchange what is due now. */
static void pump(fzgx_net *s[2])
{
    for (int i = 0; i < FLIGHT; i++)
        if (g_air[i].used && g_air[i].at <= g_now) {
            g_air[i].used = false;
            if (s[g_air[i].to]) fzgx_net_receive(s[g_air[i].to], g_air[i].b, g_air[i].n, g_now);
        }
    uint8_t out[FZGX_NET_PACKET_MAX];
    for (int k = 0; k < 2; k++)
        if (s[k])
            for (size_t n; (n = fzgx_net_send(s[k], out, g_now)) != 0;) launch(1 - k, out, n);
}

/* --- a pair of consoles --------------------------------------------------------------------------------- */

static const fzgx_net_identity ID = {"v0.1.0-test, linked 2026-12-23T19:42Z", "GFZE01", 0, 0x1234};
static const fzgx_net_settings SET = {3, 60, 1, 1, 1};
static const fzgx_net_range RANGES[2][FZGX_NET_RANGES] = {
    {{0x20001be40, 0x20201be40, 1, 1}, {0x8500000, 0xa57d418, 1, 2}, {0x200000000, 0x2cb000000, 0, 3}},
    {{0x281aa2e40, 0x283aa2e40, 1, 1}, {0x766e9000, 0x78766418, 1, 2}, {0x281a87000, 0x346a00000, 0, 3}}};

static uint8_t *make_card(size_t n)
{
    uint8_t *c = malloc(n);
    for (size_t i = 0; i < n; i++) c[i] = (uint8_t)rnd();
    return c;
}

/* Runs the launchers' part; true when both reach LAUNCH. */
static bool meet(fzgx_net *s[2], unsigned max_ms)
{
    for (uint64_t end = g_now + max_ms; g_now < end; g_now++) {
        pump(s);
        if (fzgx_net_status(s[0]) == FZGX_NET_LAUNCH && fzgx_net_status(s[1]) == FZGX_NET_LAUNCH) return true;
    }
    return false;
}

static void make_pair(fzgx_net *s[2], const uint8_t *card, size_t n)
{
    s[0] = fzgx_net_host(&ID, &SET, card, n, 0xABCD);
    s[1] = fzgx_net_join(&ID, 0x77, g_now);
}

static void free_pair(fzgx_net *s[2])
{
    fzgx_net_free(s[0]);
    fzgx_net_free(s[1]);
}

static fzgx_net_pad pad_of(int player, uint32_t t)
{
    uint32_t h = (t + 1) * 2654435761u ^ (uint32_t)player * 0x9E3779B9u;
    fzgx_net_pad p = {(uint16_t)(h & 0xFFF), (int16_t)(h >> 7), (int16_t)(h >> 13), (int16_t)(h * 31), (int16_t)(h * 17), (uint8_t)(h >> 3),
                      (uint8_t)(h >> 21)};
    return p;
}

static bool same_pad(const fzgx_net_pad *a, const fzgx_net_pad *b)
{
    return a->buttons == b->buttons && a->stick_x == b->stick_x && a->stick_y == b->stick_y && a->substick_x == b->substick_x &&
           a->substick_y == b->substick_y && a->trigger_l == b->trigger_l && a->trigger_r == b->trigger_r;
}

typedef struct console { bool waiting; uint64_t next; unsigned period; uint32_t wrong; } console;

/* Plays up to tick `last` on both, one console a tick every period[k] ms at best. bad_from: from that tick on, every
 * bad_every-th checksum of the guest is wrong. Returns the ms it took, 0 when it never ended. */
static uint64_t play(fzgx_net *s[2], uint32_t last, const unsigned period[2], uint32_t bad_from, uint32_t bad_every, uint32_t wrong[2])
{
    console c[2] = {{false, g_now, period[0], 0}, {false, g_now, period[1], 0}};
    const uint64_t t0 = g_now;
    for (; g_now < t0 + 600000; g_now++) {
        pump(s);
        for (int k = 0; k < 2; k++) {
            if (fzgx_net_status(s[k]) != FZGX_NET_RUN) continue;
            if (!c[k].waiting && g_now >= c[k].next && fzgx_net_ticks(s[k]) < last) {
                const fzgx_net_pad mine = pad_of(k, fzgx_net_ticks(s[k]) + 1);
                fzgx_net_tick(s[k], &mine);
                c[k].waiting = true;
                c[k].next = g_now + c[k].period;
            }
            if (c[k].waiting && fzgx_net_have(s[k])) {
                fzgx_net_pad got[2];
                const uint32_t t = fzgx_net_ticks(s[k]);
                fzgx_net_pads(s[k], got);
                for (int p = 0; p < 2; p++) {
                    static const fzgx_net_pad rest;
                    const fzgx_net_pad want = t > SET.delay ? pad_of(p, t - SET.delay) : rest;
                    c[k].wrong += !same_pad(&got[p], &want);
                }
                const bool bad = k == 1 && bad_from && t >= bad_from && (t - bad_from) % bad_every == 0;
                fzgx_net_sum(s[k], t, t * 77 + bad);
                c[k].waiting = false;
            }
        }
        if (fzgx_net_ticks(s[0]) == last && fzgx_net_ticks(s[1]) == last && !c[0].waiting && !c[1].waiting) {
            /* the last checksums still cross */
            for (uint64_t end = g_now + 500; g_now < end; g_now++) pump(s);
            wrong[0] = c[0].wrong;
            wrong[1] = c[1].wrong;
            return g_now - t0;
        }
    }
    return 0;
}

static void test_clean_link(void)
{
    link_reset(0, 0, 2, 0);
    const size_t size = 2097152;
    uint8_t *card = make_card(size);
    fzgx_net *s[2];
    make_pair(s, card, size);
    CHECK(fzgx_net_status(s[0]) == FZGX_NET_LISTEN && fzgx_net_status(s[1]) == FZGX_NET_CALLING);
    CHECK(fzgx_net_is_host(s[0]) && !fzgx_net_is_host(s[1]));
    CHECK(fzgx_net_player(s[0]) == 0);
    const uint64_t t0 = g_now;
    CHECK(meet(s, 20000));
    CHECK(g_now - t0 < 5000);
    size_t n;
    const void *got = fzgx_net_card(s[1], &n);
    CHECK(n == size && memcmp(got, card, size) == 0);
    CHECK(memcmp(fzgx_net_get_settings(s[1]), &SET, sizeof SET) == 0);
    CHECK(fzgx_net_player(s[1]) == 1); /* what the host told it */
    CHECK(!fzgx_net_peer_ranges(s[0]));
    fzgx_net_enter_game(s[0], RANGES[0], g_now);
    for (int i = 0; i < 3000; i++, g_now++) pump(s); /* the guest is still loading */
    CHECK(fzgx_net_status(s[0]) == FZGX_NET_READY);
    fzgx_net_enter_game(s[1], RANGES[1], g_now);
    const unsigned period[2] = {16, 16};
    uint32_t wrong[2] = {9, 9}, compared, differing;
    CHECK(play(s, 3000, period, 0, 1, wrong) != 0);
    CHECK(wrong[0] == 0 && wrong[1] == 0);
    for (int k = 0; k < 2; k++) {
        CHECK(fzgx_net_peer_ranges(s[k])[0].lo == RANGES[1 - k][0].lo);
        CHECK(fzgx_net_peer_ranges(s[k])[2].hi == RANGES[1 - k][2].hi && fzgx_net_peer_ranges(s[k])[2].keep_offset == 0);
        fzgx_net_sum_counts(s[k], &compared, &differing);
        CHECK(compared == 3000 && differing == 0);
    }
    CHECK(g_largest <= FZGX_NET_PACKET_MAX);
    free_pair(s);
    free(card);
}

static void test_bad_link(void)
{
    /* 20 % lost, 10 % repeated, 5 to 45 ms late so that packets overtake one another; the guest plays at 37 ticks/s */
    link_reset(20, 10, 5, 40);
    const size_t size = 100001; /* the last piece is short */
    uint8_t *card = make_card(size);
    fzgx_net *s[2];
    make_pair(s, card, size);
    CHECK(meet(s, 60000));
    size_t n;
    const void *got = fzgx_net_card(s[1], &n);
    CHECK(n == size && memcmp(got, card, size) == 0);
    fzgx_net_enter_game(s[1], RANGES[1], g_now);
    fzgx_net_enter_game(s[0], RANGES[0], g_now);
    const unsigned period[2] = {16, 27};
    uint32_t wrong[2] = {9, 9}, compared, differing;
    CHECK(play(s, 3000, period, 0, 1, wrong) != 0);
    CHECK(wrong[0] == 0 && wrong[1] == 0);
    for (int k = 0; k < 2; k++) {
        fzgx_net_sum_counts(s[k], &compared, &differing);
        CHECK(compared > 2900 && compared <= 3000 && differing == 0);
    }
    free_pair(s);
    free(card);
}

static void test_desync(void)
{
    link_reset(5, 5, 3, 10);
    uint8_t *card = make_card(5000);
    fzgx_net *s[2];
    make_pair(s, card, 5000);
    CHECK(meet(s, 20000));
    fzgx_net_enter_game(s[0], RANGES[0], g_now);
    fzgx_net_enter_game(s[1], RANGES[1], g_now);
    const unsigned period[2] = {16, 16};
    uint32_t wrong[2], compared, differing, tick, ours, theirs;
    CHECK(play(s, 700, period, 400, 100, wrong) != 0);
    for (int k = 0; k < 2; k++) {
        fzgx_net_sum_counts(s[k], &compared, &differing);
        CHECK(differing == 4 && compared == 700);
        for (uint32_t want = 400; want <= 700; want += 100) {
            CHECK(fzgx_net_take_desync(s[k], &tick, &ours, &theirs));
            CHECK(tick == want && ours == want * 77 + (k == 1) && theirs == want * 77 + (k == 0));
        }
        CHECK(!fzgx_net_take_desync(s[k], &tick, &ours, &theirs));
    }
    free_pair(s);
    free(card);
}

static void refused(const fzgx_net_identity *guest, fzgx_net_reason why)
{
    link_reset(0, 0, 1, 0);
    uint8_t card[2000] = {1};
    fzgx_net *s[2] = {fzgx_net_host(&ID, &SET, card, sizeof card, 5), fzgx_net_join(guest, 6, g_now)};
    for (int i = 0; i < 1000; i++, g_now++) pump(s);
    CHECK(fzgx_net_status(s[1]) == FZGX_NET_REFUSED && fzgx_net_refusal(s[1]) == why);
    CHECK(fzgx_net_status(s[0]) == FZGX_NET_LISTEN); /* still open to the right one */
    fzgx_net_free(s[1]);
    s[1] = fzgx_net_join(&ID, 7, g_now);
    CHECK(meet(s, 5000));
    free_pair(s);
}

static void test_refusals(void)
{
    fzgx_net_identity g = ID;
    g.build[4] = '9';
    refused(&g, FZGX_NET_BAD_BUILD);
    g = ID;
    memcpy(g.game_id, "GFZP01", 7);
    refused(&g, FZGX_NET_BAD_DISC);
    g = ID;
    g.revision = 1;
    refused(&g, FZGX_NET_BAD_DISC);
    g = ID;
    g.script = 0;
    refused(&g, FZGX_NET_BAD_SCRIPT);
    /* What follows the end of a string is no difference. */
    g = ID;
    memset(g.build + strlen(ID.build) + 1, 'x', 4);
    link_reset(0, 0, 1, 0);
    uint8_t card[10] = {1};
    fzgx_net *s[2] = {fzgx_net_host(&ID, &SET, card, sizeof card, 5), fzgx_net_join(&g, 6, g_now)};
    CHECK(meet(s, 5000));
    free_pair(s);

    /* Another protocol version, whatever its hello holds: refused, and the guest reads the refusal. */
    uint8_t hello[FZGX_NET_PACKET_MAX], out[FZGX_NET_PACKET_MAX];
    fzgx_net *host = fzgx_net_host(&ID, &SET, card, sizeof card, 5), *guest = fzgx_net_join(&ID, 6, g_now);
    CHECK(fzgx_net_send(guest, hello, g_now) > 20);
    hello[5]++;
    fzgx_net_receive(host, hello, 20, g_now);
    size_t n = fzgx_net_send(host, out, g_now);
    CHECK(n != 0);
    out[5]++;
    fzgx_net_receive(guest, out, n, g_now);
    CHECK(fzgx_net_status(guest) == FZGX_NET_REFUSED && fzgx_net_refusal(guest) == FZGX_NET_BAD_PROTOCOL);
    fzgx_net_free(host);
    fzgx_net_free(guest);

    const fzgx_net_settings bad[] = {{0, 60, 0, 0, 0}, {FZGX_NET_DELAY_MAX + 1, 60, 0, 0, 0}, {2, 59, 0, 0, 0}, {2, 60, 2, 0, 0}, {2, 60, 0, 0, 2}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) CHECK(!fzgx_net_host(&ID, &bad[i], card, sizeof card, 5));
    CHECK(!fzgx_net_host(&ID, &SET, card, 0, 5) && !fzgx_net_host(&ID, &SET, NULL, 10, 5));
}

static void test_silence_and_goodbye(void)
{
    link_reset(0, 0, 1, 0);
    uint8_t card[3000] = {1};
    /* nobody answers */
    fzgx_net *s[2] = {NULL, fzgx_net_join(&ID, 6, g_now)};
    for (int i = 0; i < 29000; i++, g_now++) pump(s);
    CHECK(fzgx_net_status(s[1]) == FZGX_NET_CALLING);
    for (int i = 0; i < 2000; i++, g_now++) pump(s);
    CHECK(fzgx_net_status(s[1]) == FZGX_NET_LOST);
    fzgx_net_free(s[1]);

    /* the guest vanishes during the card: the host waits for another */
    make_pair(s, card, sizeof card);
    while (fzgx_net_status(s[0]) != FZGX_NET_CARD) {
        pump(s);
        g_now++;
    }
    fzgx_net_free(s[1]);
    s[1] = NULL;
    for (int i = 0; i < 11000; i++, g_now++) pump(s);
    CHECK(fzgx_net_status(s[0]) == FZGX_NET_LISTEN);
    s[1] = fzgx_net_join(&ID, 8, g_now);
    CHECK(meet(s, 5000));

    /* in the game a stall of 10 s is waited out, a silence of more than 15 s is not */
    fzgx_net_enter_game(s[0], RANGES[0], g_now);
    fzgx_net_enter_game(s[1], RANGES[1], g_now);
    const unsigned period[2] = {16, 16};
    uint32_t wrong[2];
    CHECK(play(s, 100, period, 0, 1, wrong) != 0);
    fzgx_net *alone[2] = {s[0], NULL};
    const fzgx_net_pad rest = {0};
    while (fzgx_net_have(s[0])) fzgx_net_tick(s[0], &rest);
    CHECK(fzgx_net_ticks(s[0]) == 100u + SET.delay + 1);
    for (int i = 0; i < 10000; i++, g_now++) pump(alone);
    CHECK(fzgx_net_status(s[0]) == FZGX_NET_RUN && !fzgx_net_have(s[0]));
    fzgx_net_tick(s[1], &rest);
    for (int i = 0; i < 100; i++, g_now++) pump(s);
    CHECK(fzgx_net_have(s[0]));
    for (int i = 0; i < 16000; i++, g_now++) pump(alone);
    CHECK(fzgx_net_status(s[0]) == FZGX_NET_LOST);
    free_pair(s);

    /* goodbye */
    link_reset(0, 0, 1, 0);
    make_pair(s, card, sizeof card);
    uint8_t out[FZGX_NET_PACKET_MAX];
    CHECK(fzgx_net_goodbye(s[1], out) == 0);
    CHECK(meet(s, 5000));
    const size_t n = fzgx_net_goodbye(s[1], out);
    CHECK(n != 0);
    fzgx_net_receive(s[0], out, n, g_now);
    CHECK(fzgx_net_status(s[0]) == FZGX_NET_LEFT);
    free_pair(s);
}

/* The host's GO never arrives and its launcher is gone: its READY says the same thing. */
static void test_lost_go(void)
{
    link_reset(0, 0, 1, 0);
    uint8_t card[10] = {1}, out[FZGX_NET_PACKET_MAX];
    fzgx_net *s[2];
    make_pair(s, card, sizeof card);
    while (fzgx_net_status(s[0]) != FZGX_NET_LAUNCH) {
        pump(s);
        g_now++;
    }
    link_reset(0, 0, 1, 0); /* what was in the air is lost */
    CHECK(fzgx_net_status(s[1]) == FZGX_NET_DONE);
    fzgx_net_enter_game(s[0], RANGES[0], g_now);
    const size_t n = fzgx_net_send(s[0], out, g_now);
    fzgx_net_receive(s[1], out, n, g_now);
    CHECK(fzgx_net_status(s[1]) == FZGX_NET_LAUNCH);
    fzgx_net_enter_game(s[1], RANGES[1], g_now);
    CHECK(fzgx_net_status(s[1]) == FZGX_NET_RUN);
    for (int i = 0; i < 200; i++, g_now++) pump(s);
    CHECK(fzgx_net_status(s[0]) == FZGX_NET_RUN);
    free_pair(s);
}

/* --- packets made by hand, with the right session ------------------------------------------------------- */

typedef struct forged { uint8_t b[FZGX_NET_PACKET_MAX]; size_t n; } forged;
enum { T_CARD = 5, T_INPUT = 9 };

static void f_put(forged *f, uint64_t v, int bytes)
{
    for (int i = 0; i < bytes; i++) f->b[f->n++] = (uint8_t)(v >> (8 * i));
}

static forged forge(int type)
{
    forged f = {{'F', 'F', 'Z', 'N', (uint8_t)type, FZGX_NET_PROTOCOL, 0, 0}, 8};
    f_put(&f, 0xABCD, 4);
    return f;
}

static forged forge_input(uint32_t ack, uint32_t first, unsigned count, uint16_t buttons)
{
    forged f = forge(T_INPUT);
    f_put(&f, ack, 4);
    f_put(&f, first, 4);
    f_put(&f, count, 1);
    for (unsigned i = 0; i < count; i++) {
        f_put(&f, buttons, 2);
        f_put(&f, 0, 5);
        f_put(&f, 0, 5);
    }
    f_put(&f, 1, 4);
    f_put(&f, 0, 1);
    return f;
}

static void playing_pair(fzgx_net *s[2])
{
    static const uint8_t card[10] = {1};
    link_reset(0, 0, 1, 0);
    make_pair(s, card, sizeof card);
    CHECK(meet(s, 5000));
    fzgx_net_enter_game(s[0], RANGES[0], g_now);
    fzgx_net_enter_game(s[1], RANGES[1], g_now);
    for (int i = 0; i < 100; i++, g_now++) pump(s);
    CHECK(fzgx_net_status(s[0]) == FZGX_NET_RUN && fzgx_net_status(s[1]) == FZGX_NET_RUN);
}

static void test_forged_input(void)
{
    const fzgx_net_pad rest = {0};
    fzgx_net *s[2];
    playing_pair(s);
    while (fzgx_net_have(s[0])) fzgx_net_tick(s[0], &rest);
    const uint32_t t = fzgx_net_ticks(s[0]);
    /* a gap: the controllers of ticks after the one missing are not taken for it, nor kept */
    forged f = forge_input(0, t + 1, 4, 5);
    fzgx_net_receive(s[0], f.b, f.n, g_now);
    CHECK(!fzgx_net_have(s[0]));
    /* more than the ring holds: what was already here is not written over */
    for (uint32_t k = 0; k < 4; k++) {
        f = forge_input(0, t + k * 60, 60, (uint16_t)(k + 1));
        fzgx_net_receive(s[0], f.b, f.n, g_now);
    }
    fzgx_net_pad got[2];
    CHECK(fzgx_net_have(s[0]));
    fzgx_net_pads(s[0], got);
    CHECK(got[1].buttons == 1);
    free_pair(s);

    /* an acknowledgement of what was never sent */
    playing_pair(s);
    f = forge_input(1000, 1, 0, 0);
    fzgx_net_receive(s[0], f.b, f.n, g_now);
    fzgx_net_receive(s[1], f.b, f.n, g_now);
    const unsigned period[2] = {16, 16};
    uint32_t wrong[2] = {9, 9};
    CHECK(play(s, 200, period, 0, 1, wrong) != 0);
    CHECK(wrong[0] == 0 && wrong[1] == 0);
    free_pair(s);
}

static void test_forged_card(void)
{
    static uint8_t card[1500];
    for (int bad = 0; bad < 2; bad++) {
        link_reset(0, 0, 1, 0);
        fzgx_net *s[2];
        make_pair(s, card, sizeof card);
        while (fzgx_net_status(s[1]) != FZGX_NET_CARD) {
            pump(s);
            g_now++;
        }
        forged f = forge(T_CARD);
        f_put(&f, 0, 4);
        memset(f.b + f.n, 7, 1024); /* not the card's bytes */
        f.n += bad ? 1000 : 1024;
        fzgx_net_receive(s[1], f.b, f.n, g_now);
        for (int i = 0; i < 2000 && fzgx_net_status(s[1]) == FZGX_NET_CARD; i++, g_now++) pump(s);
        if (bad) CHECK(meet(s, 5000)); /* a piece cut short is no piece: the real one came after it */
        else CHECK(fzgx_net_status(s[1]) == FZGX_NET_REFUSED && fzgx_net_refusal(s[1]) == FZGX_NET_BAD_CARD);
        free_pair(s);
    }
}

/* Everything on the way is lost while both wait for one another, once in the hello of the two games, once in play. */
static void test_burst_loss(void)
{
    static const uint8_t card[10] = {1};
    const fzgx_net_pad rest = {0};
    fzgx_net *s[2];
    link_reset(0, 0, 1, 0);
    make_pair(s, card, sizeof card);
    CHECK(meet(s, 5000));
    fzgx_net_enter_game(s[0], RANGES[0], g_now);
    fzgx_net_enter_game(s[1], RANGES[1], g_now);
    uint8_t out[FZGX_NET_PACKET_MAX];
    size_t n = fzgx_net_send(s[1], out, g_now);
    fzgx_net_receive(s[0], out, n, g_now); /* the host plays, its own READY and all that follows for a while is lost */
    CHECK(fzgx_net_status(s[0]) == FZGX_NET_RUN && fzgx_net_status(s[1]) == FZGX_NET_READY);
    while (fzgx_net_send(s[0], out, g_now)) {}
    for (int i = 0; i < 300; i++, g_now++) pump(s);
    CHECK(fzgx_net_status(s[1]) == FZGX_NET_RUN);

    for (int k = 0; k < 2; k++)
        while (fzgx_net_have(s[k])) {
            fzgx_net_tick(s[k], &rest);
            while (fzgx_net_send(s[k], out, g_now)) {} /* lost */
        }
    for (int i = 0; i < 100; i++, g_now++) pump(s);
    CHECK(fzgx_net_have(s[0]) && fzgx_net_have(s[1]));
    free_pair(s);
}

/* Noise, cut packets and damaged ones: nothing crashes (the sanitizers watch), and no foreign packet changes a game. */
static void test_hostile(void)
{
    link_reset(0, 0, 1, 0);
    uint8_t *card = make_card(40000);
    for (int round = 0; round < 60; round++) {
        fzgx_net *s[2];
        make_pair(s, card, 40000);
        const int steps = (int)(rnd() % 400);
        for (int i = 0; i < steps; i++, g_now++) pump(s);
        if (meet(s, 3000)) {
            fzgx_net_enter_game(s[0], RANGES[0], g_now);
            fzgx_net_enter_game(s[1], RANGES[1], g_now);
            for (int i = 0; i < 100; i++, g_now++) pump(s);
        }
        for (int i = 0; i < 4000; i++) {
            uint8_t b[FZGX_NET_PACKET_MAX + 8];
            size_t n = rnd() % sizeof b;
            for (size_t k = 0; k < n; k++) b[k] = (uint8_t)rnd();
            if (n >= 12 && rnd() % 8) { /* a plausible header, often with the right session */
                memcpy(b, "FFZN", 4);
                b[4] = (uint8_t)(rnd() % 12);
                b[5] = FZGX_NET_PROTOCOL;
                const uint32_t id = rnd() % 4 ? 0xABCD : rnd();
                memcpy(b + 8, &id, 4);
                if (b[4] == 10) b[4] = 9; /* a goodbye with the right session is a goodbye */
            }
            fzgx_net_receive(s[i & 1], b, n, g_now);
            uint8_t out[FZGX_NET_PACKET_MAX];
            CHECK(fzgx_net_send(s[i & 1], out, g_now) <= FZGX_NET_PACKET_MAX);
        }
        free_pair(s);
    }

    /* A game goes on under noise that does not know the session. */
    fzgx_net *s[2];
    make_pair(s, card, 40000);
    CHECK(meet(s, 5000));
    fzgx_net_enter_game(s[0], RANGES[0], g_now);
    fzgx_net_enter_game(s[1], RANGES[1], g_now);
    for (uint32_t last = 50; last <= 500; last += 50) {
        /* play() restarts its own count of pads from the session's tick */
        const unsigned period[2] = {5, 5};
        uint32_t wrong[2] = {9, 9};
        for (int i = 0; i < 200; i++) {
            uint8_t b[300];
            for (size_t k = 0; k < sizeof b; k++) b[k] = (uint8_t)rnd();
            memcpy(b, "FFZN", 4);
            b[4] = (uint8_t)(1 + rnd() % 10);
            b[5] = FZGX_NET_PROTOCOL;
            memset(b + 8, 0x11, 4);
            fzgx_net_receive(s[i & 1], b, rnd() % sizeof b, g_now);
        }
        CHECK(play(s, last, period, 0, 1, wrong) != 0);
        CHECK(wrong[0] == 0 && wrong[1] == 0);
    }
    free_pair(s);
    free(card);
}

/* A gateway holds a guest that has the card until the second console is there: its WAIT packets must keep it. */
static void test_wait_keeps_a_guest_that_holds_the_card(void)
{
    link_reset(0, 0, 1, 0);
    uint8_t card[10] = {1};
    fzgx_net *s[2];
    make_pair(s, card, sizeof card);
    for (unsigned i = 0; i < 5000 && fzgx_net_status(s[1]) != FZGX_NET_DONE; i++, g_now++) pump(s);
    CHECK(fzgx_net_status(s[1]) == FZGX_NET_DONE);
    link_reset(0, 0, 1, 0); /* nothing of the host reaches it any more */
    const uint8_t wait[12] = {0x46, 0x46, 0x5A, 0x4E, 11, FZGX_NET_PROTOCOL, 0, 0, 0xCD, 0xAB, 0, 0};
    uint8_t out[FZGX_NET_PACKET_MAX];
    for (unsigned i = 0; i < 30000; i++, g_now++) {
        if (i % 1000 == 0) fzgx_net_receive(s[1], wait, sizeof wait, g_now);
        (void)fzgx_net_send(s[1], out, g_now);
    }
    CHECK(fzgx_net_status(s[1]) == FZGX_NET_DONE);
    for (unsigned i = 0; i < 12000; i++, g_now++) (void)fzgx_net_send(s[1], out, g_now);
    CHECK(fzgx_net_status(s[1]) == FZGX_NET_LOST);
    free_pair(s);
}

int main(void)
{
    CHECK(fzgx_net_crc32("123456789", 9) == 0xCBF43926u);
    test_clean_link();
    test_bad_link();
    test_desync();
    test_refusals();
    test_silence_and_goodbye();
    test_lost_go();
    test_forged_input();
    test_forged_card();
    test_burst_loss();
    test_hostile();
    test_wait_keeps_a_guest_that_holds_the_card();
    if (g_failed) {
        printf("test_net_session: %d failed\n", g_failed);
        return 1;
    }
    printf("test_net_session: OK\n");
    return 0;
}
