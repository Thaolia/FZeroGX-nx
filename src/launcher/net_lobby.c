#include "net_lobby.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <switch.h>

#include "log.h"
#include "menu_model.h"
#include "net_play.h"
#include "net_udp.h"
#include "pad_port.h"

#define SHARED_CARD FZGX_ROOT "/online_card.raw"
#define AUTO_INPUT FZGX_ROOT "/auto_input"
enum { LINGER_MS = 600 }; /* how long a launcher that is done still answers the other one */

static bool g_sockets;

static uint64_t now_ms(void) { return armTicksToNs(armGetSystemTick()) / 1000000ull; }

/* While the game waits for the other console: Minus still quits, and so does HOME. */
static bool running(void)
{
    fzgx_pad_input unused[FZGX_PAD_PORTS];
    memset(unused, 0, sizeof unused);
    fzgx_pad_nx_sample(unused);
    return fzgx_applet_running();
}

/* A whole file, NULL when it cannot be read, is empty or is larger than max. */
static uint8_t *read_file(const char *path, size_t max, size_t *bytes)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    uint8_t *data = NULL;
    long size = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
    if (size > 0 && (size_t)size <= max && fseek(f, 0, SEEK_SET) == 0) data = malloc((size_t)size);
    if (data && fread(data, 1, (size_t)size, f) != (size_t)size) {
        free(data);
        data = NULL;
    }
    fclose(f);
    *bytes = data ? (size_t)size : 0;
    return data;
}

bool fzgx_lobby_open(int role, const char *address, int delay, const char *build, const fzgx_launch *l, char shown[FZGX_ADDRESS_MAX])
{
    static const fzgx_np_env env = {now_ms, running, fzgx_log};
    fzgx_lobby_close();
    const Result rc = socketInitializeDefault();
    if (R_FAILED(rc)) {
        fzgx_log("online: socketInitialize failed (0x%x)", (unsigned)rc);
        return false;
    }
    g_sockets = true;

    fzgx_net_identity self;
    memset(&self, 0, sizeof self);
    snprintf(self.build, sizeof self.build, "%s", build);
    snprintf(self.game_id, sizeof self.game_id, "%s", l->disc.game_id);
    self.revision = l->disc.revision;
    size_t bytes;
    uint8_t *script = read_file(AUTO_INPUT, 16383, &bytes);
    if (script) self.script = fzgx_net_crc32(script, bytes);
    free(script);

    const uint32_t seed = (uint32_t)randomGet64();
    bool ok;
    if (role == FZGX_ONLINE_HOST) {
        const uint32_t ip = (uint32_t)gethostid(); /* network order */
        const uint8_t *b = (const uint8_t *)&ip;
        snprintf(shown, FZGX_ADDRESS_MAX, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
        const fzgx_net_settings settings = {(uint8_t)delay, (uint8_t)l->refresh_hz, l->wide != 0, l->audio != 0, l->one_view != 0};
        uint8_t *card = read_file(l->memcard_a, FZGX_NET_CARD_MAX, &bytes);
        if (!card) fzgx_log("online: cannot read %s", l->memcard_a);
        ok = card && fzgx_np_host(&env, &self, &settings, card, bytes, seed, FZGX_UDP_PORT);
        free(card);
    } else {
        snprintf(shown, FZGX_ADDRESS_MAX, "%s", address);
        ok = fzgx_np_join(&env, &self, seed, address);
    }
    fzgx_log("online: %s %s, script 0x%08x", fzgx_online_name(role), shown, (unsigned)self.script);
    if (!ok) fzgx_lobby_close();
    return ok;
}

/* In small pieces from a buffer nothing else shares a page with: the FS call takes its pages away while it runs. */
static bool write_card(const char *path, const uint8_t *card, size_t bytes)
{
    static _Alignas(0x1000) uint8_t piece[0x4000];
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    setvbuf(f, NULL, _IONBF, 0);
    bool ok = true;
    for (size_t at = 0; ok && at < bytes; at += sizeof piece) {
        const size_t n = bytes - at < sizeof piece ? bytes - at : sizeof piece;
        memcpy(piece, card + at, n);
        ok = fwrite(piece, 1, n, f) == n;
    }
    return fclose(f) == 0 && ok;
}

bool fzgx_lobby_finish(fzgx_launch *l)
{
    const fzgx_net *n = fzgx_np_session();
    if (!n || fzgx_np_status() != FZGX_NET_LAUNCH) return false;
    for (const uint64_t end = now_ms() + LINGER_MS; now_ms() < end;) fzgx_np_step(8);
    const fzgx_net_settings *s = fzgx_net_get_settings(n);
    if (!fzgx_net_is_host(n)) {
        size_t bytes;
        const void *card = fzgx_net_card(n, &bytes);
        if (!write_card(SHARED_CARD, card, bytes)) {
            fzgx_log("online: cannot write " SHARED_CARD);
            return false;
        }
        snprintf(l->memcard_a, sizeof l->memcard_a, SHARED_CARD);
        /* The game draws 16:9 when the save says so: a picture mode that agrees with it, else the guest's own. */
        if (s->wide && l->aspect != FZGX_ASPECT_4_3_STRETCH) l->aspect = FZGX_ASPECT_4_3_STRETCH;
        if (!s->wide && l->aspect == FZGX_ASPECT_4_3_STRETCH) l->aspect = FZGX_ASPECT_4_3;
        l->wide = s->wide;
        l->refresh_hz = s->refresh_hz;
        l->audio = s->audio;
    }
    l->online = 1;
    l->one_view = s->one_view;
    fzgx_log("online: player %d, delay %u ticks, %u Hz, wide %u, audio %u, one view %u, card %s", fzgx_net_player(n) + 1, (unsigned)s->delay,
             (unsigned)s->refresh_hz, (unsigned)s->wide, (unsigned)s->audio, (unsigned)s->one_view, l->memcard_a);
    return true;
}

void fzgx_lobby_close(void)
{
    fzgx_np_close();
    if (g_sockets) socketExit();
    g_sockets = false;
}
