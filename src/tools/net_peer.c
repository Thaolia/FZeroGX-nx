/* net_peer: the other console of an online session, without a game: hosts from the PC so that one console (or an
 * emulator) can be tried alone. It shares a memory card image, then holds player 1's buttons at given ticks.
 *
 *     net_peer PORT "BUILD LINE" GAME_ID CARD.raw SCRIPT|- [TICK:BUTTONS:HOLD ...]
 *
 * BUILD LINE is what the NRO's log says after "launcher, "; SCRIPT the auto_input file on that console's SD (- for none);
 * BUTTONS the FZGX_PAD_IN_* bits in hexadecimal (pad_port.h: A 1, B 2, X 4, Y 8, START 10, Z 20, L 40, R 80, UP 100, DOWN 200,
 * LEFT 400, RIGHT 800). A tick is the one at which the button is queued: the game sees it `delay` (2) ticks later.
 * Ends when the console leaves, or on Ctrl-C.
 *
 *     net_peer join ADDRESS "BUILD LINE" GAME_ID SCRIPT|- TICKS [TICK:BUTTONS:HOLD ...] [bad:TICK]
 *
 * The other side of it: a console that joins a host or the gateway (gateway.py), plays TICKS ticks and leaves. Its
 * checksum of a tick is the CRC-32 of the tick and of both players' buttons; bad:TICK makes that tick's wrong. */
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "net_play.h"

enum { PRESSES = 256 };

static volatile sig_atomic_t g_stop;
static void stop(int s) { (void)s; g_stop = 1; }
static bool running(void) { return !g_stop; }

static uint64_t now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000;
}

static void log_line(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    printf("[%10.3f] ", (double)now_ms() / 1000.0);
    vprintf(fmt, ap);
    putchar('\n');
    fflush(stdout);
    va_end(ap);
}

static unsigned char *read_file(const char *path, size_t *bytes)
{
    FILE *f = fopen(path, "rb");
    unsigned char *data = malloc(FZGX_NET_CARD_MAX);
    if (!f || !data) {
        perror(path);
        exit(1);
    }
    *bytes = fread(data, 1, FZGX_NET_CARD_MAX, f);
    fclose(f);
    return data;
}

static int join(int argc, char **argv)
{
    static struct { unsigned tick, buttons, hold; } press[PRESSES];
    unsigned presses = 0, bad = 0;
    if (argc < 7) return 2;
    for (int i = 7; i < argc; i++) {
        if (sscanf(argv[i], "bad:%u", &bad) == 1) continue;
        if (presses == PRESSES || sscanf(argv[i], "%u:%x:%u", &press[presses].tick, &press[presses].buttons, &press[presses].hold) != 3) {
            fprintf(stderr, "%s: not TICK:BUTTONS:HOLD\n", argv[i]);
            return 2;
        }
        presses++;
    }
    fzgx_net_identity self;
    memset(&self, 0, sizeof self);
    snprintf(self.build, sizeof self.build, "%s", argv[3]);
    snprintf(self.game_id, sizeof self.game_id, "%s", argv[4]);
    if (strcmp(argv[5], "-") != 0) {
        size_t bytes;
        unsigned char *script = read_file(argv[5], &bytes);
        self.script = fzgx_net_crc32(script, bytes);
        free(script);
    }
    const unsigned ticks = (unsigned)strtoul(argv[6], NULL, 10);
    const fzgx_np_env env = {now_ms, running, log_line};
    if (!fzgx_np_join(&env, &self, (uint32_t)(now_ms() ^ (uint64_t)getpid() << 16), argv[2])) return 1;
    while (running() && fzgx_np_status() < FZGX_NET_LAUNCH) fzgx_np_step(10);
    if (fzgx_np_status() != FZGX_NET_LAUNCH) {
        log_line("not started: %s", fzgx_np_status() == FZGX_NET_REFUSED ? fzgx_net_reason_text(fzgx_net_refusal(fzgx_np_session()))
                                                                          : "nobody answers");
        fzgx_np_close();
        return 1;
    }
    const uint64_t top = 0xFFFFFFFFFFFF0000u;
    const fzgx_net_range none[FZGX_NET_RANGES] = {{top, top + 1, 1, 1}, {top + 1, top + 2, 1, 2}, {top + 2, top + 3, 0, 3}};
    if (!fzgx_np_enter_game(none)) return 1;
    const int me = fzgx_net_player(fzgx_np_session()), other = 1 - me;
    uint32_t last = 0;
    unsigned t = 1;
    for (; running() && t <= ticks && fzgx_np_status() == FZGX_NET_RUN; t++) {
        fzgx_pad_input mine, in[FZGX_PAD_PORTS];
        memset(&mine, 0, sizeof mine);
        memset(in, 0, sizeof in);
        mine.connected = true;
        for (unsigned i = 0; i < presses; i++)
            if (t >= press[i].tick && t - press[i].tick < press[i].hold) mine.buttons |= press[i].buttons;
        fzgx_np_exchange(&mine, in);
        if (in[other].buttons != last) log_line("tick %u: player %d buttons 0x%x -> 0x%x", t, other + 1, (unsigned)last, (unsigned)in[other].buttons);
        last = in[other].buttons;
        uint8_t summed[8];
        const uint32_t words[3] = {t, in[0].buttons, in[1].buttons};
        for (int i = 0; i < 4; i++) summed[i] = (uint8_t)(words[0] >> 8 * i);
        for (int i = 0; i < 2; i++) summed[4 + i] = (uint8_t)(words[1] >> 8 * i), summed[6 + i] = (uint8_t)(words[2] >> 8 * i);
        fzgx_np_sum(t, fzgx_net_crc32(summed, sizeof summed) ^ (t == bad), 652);
    }
    for (const uint64_t end = now_ms() + 500; running() && now_ms() < end;) fzgx_np_step(10); /* the last checksums cross */
    fzgx_np_close();
    return t > ticks ? 0 : 1;
}

int main(int argc, char **argv)
{
    signal(SIGINT, stop);
    signal(SIGTERM, stop);
    if (argc > 1 && strcmp(argv[1], "join") == 0) return join(argc, argv);
    static struct { unsigned tick, buttons, hold; } press[PRESSES];
    if (argc < 6 || argc - 6 > PRESSES) {
        fprintf(stderr, "usage: %s PORT BUILD_LINE GAME_ID CARD SCRIPT|- [TICK:BUTTONS:HOLD ...]\n", argv[0]);
        return 2;
    }
    const int presses = argc - 6;
    for (int i = 0; i < presses; i++)
        if (sscanf(argv[6 + i], "%u:%x:%u", &press[i].tick, &press[i].buttons, &press[i].hold) != 3) {
            fprintf(stderr, "%s: not TICK:BUTTONS:HOLD\n", argv[6 + i]);
            return 2;
        }
    fzgx_net_identity self;
    memset(&self, 0, sizeof self);
    snprintf(self.build, sizeof self.build, "%s", argv[2]);
    snprintf(self.game_id, sizeof self.game_id, "%s", argv[3]);
    size_t bytes;
    if (strcmp(argv[5], "-") != 0) {
        unsigned char *script = read_file(argv[5], &bytes);
        self.script = fzgx_net_crc32(script, bytes);
        free(script);
    }
    unsigned char *card = read_file(argv[4], &bytes);
    const fzgx_np_env env = {now_ms, running, log_line};
    const fzgx_net_settings settings = {FZGX_NET_DELAY_DEFAULT, 60, 1, 1, 0};
    if (!fzgx_np_host(&env, &self, &settings, card, bytes, (uint32_t)time(NULL), (uint16_t)atoi(argv[1]))) return 1;
    free(card);

    int shown = -1;
    while (running() && fzgx_np_status() < FZGX_NET_LAUNCH) {
        fzgx_np_step(10);
        if ((int)fzgx_np_status() != shown) log_line("state %d", shown = (int)fzgx_np_status());
    }
    for (int i = 0; i < 60; i++) fzgx_np_step(10);
    /* no memory here to compare: addresses no word of the game holds */
    const uint64_t top = 0xFFFFFFFFFFFF0000u;
    const fzgx_net_range none[FZGX_NET_RANGES] = {{top, top + 1, 1, 1}, {top + 1, top + 2, 1, 2}, {top + 2, top + 3, 0, 3}};
    if (!fzgx_np_enter_game(none)) return 1;
    uint32_t last = 0;
    for (unsigned t = 1; running() && fzgx_np_status() == FZGX_NET_RUN; t++) {
        fzgx_pad_input mine, in[FZGX_PAD_PORTS];
        memset(&mine, 0, sizeof mine);
        memset(in, 0, sizeof in);
        mine.connected = true;
        for (int i = 0; i < presses; i++)
            if (t >= press[i].tick && t - press[i].tick < press[i].hold) mine.buttons |= press[i].buttons;
        fzgx_np_exchange(&mine, in);
        if (in[1].buttons != last) log_line("tick %u: player 2 buttons 0x%x -> 0x%x", t, (unsigned)last, (unsigned)in[1].buttons);
        last = in[1].buttons;
    }
    fzgx_np_close();
    return 0;
}
