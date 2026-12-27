#include "net_session.h"

#include <stdlib.h>
#include <string.h>

enum { HELLO = 1, WELCOME, REFUSE, CARD_REQ, CARD, DONE, GO, READY, INPUT, BYE, WAIT /* gateway.py only */ };

enum {
    MAGIC = 0x4E5A4646, /* "FFZN" */
    HEADER = 12,        /* magic, type, protocol, 2 bytes at 0, session */
    IDENTITY = FZGX_NET_BUILD_MAX + 8 + 1 + 4,
    PAD = 12,
    PIECE = 1024,
    PIECES_ASKED = 32,
    WINDOW = 64, /* ticks a ring holds; the lockstep never has more than 2 * delay + 2 on the way */
    SUMS_SENT = 16,
    SUM_RING = 256,
    DESYNC_RING = 32,
    CALL_EVERY = 200,  /* ms between two packets that only repeat themselves */
    CARD_EVERY = 60,
    READY_EVERY = 50,
    INPUT_EVERY = 15,
    CALL_SILENCE = 30000, /* ms without a packet before the other side is given up */
    CARD_SILENCE = 10000,
    READY_SILENCE = 90000, /* the other side may still be starting its game */
    RUN_SILENCE = 15000    /* a load, or a memory dump of a test run, holds a console for seconds */
};

typedef struct sum_slot {
    uint32_t tick, sum; /* tick 0: empty */
} sum_slot;

struct fzgx_net {
    bool host;
    uint8_t player;
    fzgx_net_state state;
    fzgx_net_reason reason;
    fzgx_net_identity self;
    fzgx_net_settings settings;
    uint32_t session, nonce;
    uint64_t heard, sent; /* when the last valid packet came, when the last one left */
    bool fresh;           /* nothing sent in this state yet */

    uint8_t *card, *have_piece;
    uint32_t card_bytes, card_crc, pieces, pieces_here;

    /* host: answers owed */
    bool owe_welcome, owe_go;
    fzgx_net_reason owe_refuse;
    uint32_t refuse_nonce;
    uint32_t owed[PIECES_ASKED];
    unsigned owed_n, owed_at;

    fzgx_net_range ranges[FZGX_NET_RANGES], peer_ranges[FZGX_NET_RANGES];
    bool peer_ready, owe_ready;

    uint32_t tick;                  /* the one being played */
    uint32_t local_top, remote_top; /* the last tick each side's controller is known for */
    uint32_t acked;                 /* the last of ours the other side holds */
    bool dirty;                     /* a controller queued and not sent */
    fzgx_net_pad local[WINDOW], remote[WINDOW];

    uint32_t sum_top, their_sum_top;
    sum_slot ours[SUM_RING], theirs[SUM_RING];
    uint32_t compared, differing;
    struct { uint32_t tick, ours, theirs; } desync[DESYNC_RING];
    unsigned desync_n, desync_at;
};

/* --- bytes: little-endian, field by field ------------------------------------------------------ */

typedef struct writer { uint8_t *p; size_t n; } writer; /* the sizes above keep every packet under FZGX_NET_PACKET_MAX */
typedef struct reader { const uint8_t *p; size_t left; bool bad; } reader;

static void put(writer *w, uint64_t v, int bytes)
{
    for (int i = 0; i < bytes; i++) w->p[w->n++] = (uint8_t)(v >> (8 * i));
}

static void put_bytes(writer *w, const void *src, size_t bytes)
{
    memcpy(w->p + w->n, src, bytes);
    w->n += bytes;
}

static uint64_t get(reader *r, int bytes)
{
    if (r->left < (size_t)bytes) {
        r->bad = true;
        r->left = 0;
        return 0;
    }
    uint64_t v = 0;
    for (int i = 0; i < bytes; i++) v |= (uint64_t)r->p[i] << (8 * i);
    r->p += bytes;
    r->left -= (size_t)bytes;
    return v;
}

static void get_bytes(reader *r, void *dst, size_t bytes)
{
    if (r->left < bytes) {
        r->bad = true;
        r->left = 0;
        memset(dst, 0, bytes);
        return;
    }
    memcpy(dst, r->p, bytes);
    r->p += bytes;
    r->left -= bytes;
}

static writer begin(uint8_t *out, int type, uint32_t session)
{
    writer w = {out, 0};
    put(&w, MAGIC, 4);
    put(&w, (uint64_t)type, 1);
    put(&w, FZGX_NET_PROTOCOL, 1);
    put(&w, 0, 2);
    put(&w, session, 4);
    return w;
}

static void put_identity(writer *w, const fzgx_net_identity *id)
{
    put_bytes(w, id->build, sizeof id->build);
    put_bytes(w, id->game_id, sizeof id->game_id);
    put(w, id->revision, 1);
    put(w, id->script, 4);
}

static void put_pad(writer *w, const fzgx_net_pad *p)
{
    put(w, p->buttons, 2);
    put(w, (uint16_t)p->stick_x, 2);
    put(w, (uint16_t)p->stick_y, 2);
    put(w, (uint16_t)p->substick_x, 2);
    put(w, (uint16_t)p->substick_y, 2);
    put(w, p->trigger_l, 1);
    put(w, p->trigger_r, 1);
}

static fzgx_net_pad get_pad(reader *r)
{
    fzgx_net_pad p;
    p.buttons = (uint16_t)get(r, 2);
    p.stick_x = (int16_t)(uint16_t)get(r, 2);
    p.stick_y = (int16_t)(uint16_t)get(r, 2);
    p.substick_x = (int16_t)(uint16_t)get(r, 2);
    p.substick_y = (int16_t)(uint16_t)get(r, 2);
    p.trigger_l = (uint8_t)get(r, 1);
    p.trigger_r = (uint8_t)get(r, 1);
    return p;
}

uint32_t fzgx_net_crc32(const void *data, size_t bytes)
{
    const uint8_t *p = data;
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < bytes; i++) {
        c ^= p[i];
        for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

/* --- life ---------------------------------------------------------------------------------------- */

static void enter(fzgx_net *n, fzgx_net_state state, uint64_t now)
{
    n->state = state;
    n->heard = now;
    n->fresh = true;
}

static bool settings_ok(const fzgx_net_settings *s)
{
    return s->delay >= 1 && s->delay <= FZGX_NET_DELAY_MAX && (s->refresh_hz == 50 || s->refresh_hz == 60) && s->wide <= 1 && s->audio <= 1 &&
           s->one_view <= 1;
}

static bool card_size_ok(uint64_t bytes) { return bytes > 0 && bytes <= FZGX_NET_CARD_MAX; }

/* Padded with zeros, so that two equal identities have equal bytes on the wire. */
static fzgx_net_identity clean(const fzgx_net_identity *id)
{
    fzgx_net_identity c;
    memset(&c, 0, sizeof c);
    memcpy(c.build, id->build, strnlen(id->build, sizeof c.build - 1));
    memcpy(c.game_id, id->game_id, strnlen(id->game_id, sizeof c.game_id - 1));
    c.revision = id->revision;
    c.script = id->script;
    return c;
}

fzgx_net *fzgx_net_host(const fzgx_net_identity *self, const fzgx_net_settings *settings, const void *card, size_t card_bytes, uint32_t id)
{
    if (!settings_ok(settings) || !card || !card_size_ok(card_bytes)) return NULL;
    fzgx_net *n = calloc(1, sizeof *n);
    if (!n) return NULL;
    n->card = malloc(card_bytes);
    if (!n->card) {
        free(n);
        return NULL;
    }
    memcpy(n->card, card, card_bytes);
    n->card_bytes = (uint32_t)card_bytes;
    n->card_crc = fzgx_net_crc32(card, card_bytes);
    n->pieces = (n->card_bytes + PIECE - 1) / PIECE;
    n->host = true;
    n->state = FZGX_NET_LISTEN;
    n->self = clean(self);
    n->settings = *settings;
    n->session = id ? id : 1;
    return n;
}

fzgx_net *fzgx_net_join(const fzgx_net_identity *self, uint32_t id, uint64_t now_ms)
{
    fzgx_net *n = calloc(1, sizeof *n);
    if (!n) return NULL;
    n->self = clean(self);
    n->nonce = id ? id : 1;
    enter(n, FZGX_NET_CALLING, now_ms);
    return n;
}

void fzgx_net_free(fzgx_net *n)
{
    if (!n) return;
    free(n->card);
    free(n->have_piece);
    free(n);
}

fzgx_net_state fzgx_net_status(const fzgx_net *n) { return n->state; }
fzgx_net_reason fzgx_net_refusal(const fzgx_net *n) { return n->reason; }
bool fzgx_net_is_host(const fzgx_net *n) { return n->host; }
int fzgx_net_player(const fzgx_net *n) { return n->player; }
const fzgx_net_settings *fzgx_net_get_settings(const fzgx_net *n) { return &n->settings; }
const fzgx_net_range *fzgx_net_peer_ranges(const fzgx_net *n) { return n->peer_ready ? n->peer_ranges : NULL; }

const void *fzgx_net_card(const fzgx_net *n, size_t *bytes)
{
    *bytes = n->card_bytes;
    return n->card;
}

void fzgx_net_progress(const fzgx_net *n, unsigned *done, unsigned *total)
{
    *done = n->pieces_here;
    *total = n->pieces;
}

const char *fzgx_net_reason_text(fzgx_net_reason r)
{
    switch (r) {
    case FZGX_NET_OK: return "none";
    case FZGX_NET_BAD_PROTOCOL: return "the other console runs another version of the online mode";
    case FZGX_NET_BAD_BUILD: return "the two consoles do not run the same NRO";
    case FZGX_NET_BAD_DISC: return "the two consoles do not have the same disc";
    case FZGX_NET_BAD_SCRIPT: return "the two consoles do not have the same auto_input script";
    case FZGX_NET_BAD_CARD: return "the memory card could not be shared";
    case FZGX_NET_BUSY: return "the gateway already has two consoles";
    }
    return "unknown";
}

/* --- receiving ------------------------------------------------------------------------------------- */

static fzgx_net_reason compare(const fzgx_net_identity *a, const fzgx_net_identity *b)
{
    if (memcmp(a->build, b->build, sizeof a->build) != 0) return FZGX_NET_BAD_BUILD;
    if (memcmp(a->game_id, b->game_id, sizeof a->game_id) != 0 || a->revision != b->revision) return FZGX_NET_BAD_DISC;
    if (a->script != b->script) return FZGX_NET_BAD_SCRIPT;
    return FZGX_NET_OK;
}

static void on_hello(fzgx_net *n, reader *r, int protocol, uint64_t now)
{
    const uint32_t nonce = (uint32_t)get(r, 4);
    if (r->bad) return;
    fzgx_net_reason why = FZGX_NET_BAD_PROTOCOL;
    if (protocol == FZGX_NET_PROTOCOL) { /* another version's identity may be laid out otherwise */
        fzgx_net_identity id;
        get_bytes(r, id.build, sizeof id.build);
        get_bytes(r, id.game_id, sizeof id.game_id);
        id.revision = (uint8_t)get(r, 1);
        id.script = (uint32_t)get(r, 4);
        if (r->bad || r->left) return;
        why = compare(&n->self, &id);
    }
    /* A guest that starts over (another nonce) is welcomed again as long as the game has not started. */
    if (n->state != FZGX_NET_LISTEN && n->state != FZGX_NET_CARD) return;
    if (why != FZGX_NET_OK) {
        if (n->state == FZGX_NET_LISTEN) {
            n->owe_refuse = why;
            n->refuse_nonce = nonce;
        }
        return;
    }
    if (n->state == FZGX_NET_LISTEN) enter(n, FZGX_NET_CARD, now);
    n->nonce = nonce;
    n->owe_welcome = true;
    n->owe_refuse = FZGX_NET_OK;
    n->heard = now;
}

static void refuse(fzgx_net *n, fzgx_net_reason why)
{
    n->state = FZGX_NET_REFUSED;
    n->reason = why;
}

static void on_welcome(fzgx_net *n, reader *r, uint32_t session, uint64_t now)
{
    const uint32_t nonce = (uint32_t)get(r, 4);
    fzgx_net_settings s;
    s.delay = (uint8_t)get(r, 1);
    s.refresh_hz = (uint8_t)get(r, 1);
    s.wide = (uint8_t)get(r, 1);
    s.audio = (uint8_t)get(r, 1);
    s.one_view = (uint8_t)get(r, 1);
    const unsigned player = (unsigned)get(r, 1);
    const uint32_t bytes = (uint32_t)get(r, 4), crc = (uint32_t)get(r, 4);
    if (r->bad || r->left || n->state != FZGX_NET_CALLING || nonce != n->nonce || !session) return;
    if (!settings_ok(&s) || !card_size_ok(bytes) || player >= FZGX_NET_PLAYERS) return;
    n->pieces = (bytes + PIECE - 1) / PIECE;
    n->card = calloc(1, bytes);
    n->have_piece = calloc(1, n->pieces);
    if (!n->card || !n->have_piece) {
        refuse(n, FZGX_NET_BAD_CARD);
        return;
    }
    n->session = session;
    n->settings = s;
    n->player = (uint8_t)player;
    n->card_bytes = bytes;
    n->card_crc = crc;
    enter(n, FZGX_NET_CARD, now);
}

static uint32_t piece_bytes(const fzgx_net *n, uint32_t piece)
{
    return piece + 1 < n->pieces ? PIECE : n->card_bytes - piece * PIECE;
}

static void on_card_req(fzgx_net *n, reader *r)
{
    const unsigned count = (unsigned)get(r, 1);
    if (count > PIECES_ASKED || r->left != count * 4u || n->state != FZGX_NET_CARD) return;
    n->owed_n = n->owed_at = 0; /* the newest request says what is missing now */
    for (unsigned i = 0; i < count; i++) {
        const uint32_t piece = (uint32_t)get(r, 4);
        if (piece < n->pieces) n->owed[n->owed_n++] = piece;
    }
}

static void on_card(fzgx_net *n, reader *r, uint64_t now)
{
    const uint32_t piece = (uint32_t)get(r, 4);
    if (r->bad || n->state != FZGX_NET_CARD || piece >= n->pieces || r->left != piece_bytes(n, piece) || n->have_piece[piece]) return;
    get_bytes(r, n->card + (size_t)piece * PIECE, r->left);
    n->have_piece[piece] = 1;
    if (n->owed_n && --n->owed_n == 0) n->fresh = true; /* the batch is here: ask for the next one at once */
    if (++n->pieces_here < n->pieces) return;
    if (fzgx_net_crc32(n->card, n->card_bytes) != n->card_crc) refuse(n, FZGX_NET_BAD_CARD);
    else enter(n, FZGX_NET_DONE, now);
}

static void on_ready(fzgx_net *n, reader *r, uint64_t now)
{
    const bool has_ours = get(r, 1) != 0;
    fzgx_net_range g[FZGX_NET_RANGES];
    for (int i = 0; i < FZGX_NET_RANGES; i++) {
        g[i].lo = get(r, 8);
        g[i].hi = get(r, 8);
        g[i].keep_offset = (uint8_t)get(r, 1);
        g[i].tag = (uint8_t)get(r, 1);
        if (r->bad || g[i].lo >= g[i].hi || g[i].keep_offset > 1 || g[i].tag == 0) return;
    }
    if (r->left) return;
    if (n->state == FZGX_NET_DONE) enter(n, FZGX_NET_LAUNCH, now); /* the host's GO was lost, its game is there */
    if (n->state != FZGX_NET_LAUNCH && n->state != FZGX_NET_READY && n->state != FZGX_NET_RUN) return;
    if (!n->peer_ready) {
        memcpy(n->peer_ranges, g, sizeof g);
        n->peer_ready = true;
    }
    if (!has_ours) n->owe_ready = true;
    if (n->state == FZGX_NET_READY) {
        enter(n, FZGX_NET_RUN, now);
        n->owe_ready = true; /* it may have asked before this console could answer */
    }
}

static void check_sum(fzgx_net *n, uint32_t tick)
{
    const sum_slot *a = &n->ours[tick % SUM_RING], *b = &n->theirs[tick % SUM_RING];
    if (!tick || a->tick != tick || b->tick != tick) return;
    n->compared++;
    if (a->sum != b->sum) {
        n->differing++;
        unsigned at = (n->desync_at + n->desync_n) % DESYNC_RING;
        if (n->desync_n == DESYNC_RING) n->desync_at = (n->desync_at + 1) % DESYNC_RING;
        else n->desync_n++;
        n->desync[at].tick = tick;
        n->desync[at].ours = a->sum;
        n->desync[at].theirs = b->sum;
    }
}

static void on_input(fzgx_net *n, reader *r)
{
    const uint32_t ack = (uint32_t)get(r, 4), first = (uint32_t)get(r, 4);
    const unsigned count = (unsigned)get(r, 1);
    if (r->bad || count > WINDOW || r->left < count * (size_t)PAD + 5) return;
    if (n->state != FZGX_NET_RUN) return;
    fzgx_net_pad pads[WINDOW];
    for (unsigned i = 0; i < count; i++) pads[i] = get_pad(r);
    const uint32_t sum_first = (uint32_t)get(r, 4);
    const unsigned sums = (unsigned)get(r, 1);
    if (r->bad || sums > SUMS_SENT || r->left != sums * 4u) return;

    if (ack > n->acked && ack <= n->local_top) n->acked = ack;
    for (unsigned i = 0; i < count; i++) {
        const uint32_t tick = first + i;
        /* In order only: a packet starts at the first tick its sender does not know we hold, so there is no gap to
         * fill, and a tick is never written over once it is here. */
        if (tick != n->remote_top + 1 || tick >= n->tick + WINDOW) continue;
        n->remote[tick % WINDOW] = pads[i];
        n->remote_top = tick;
    }
    for (unsigned i = 0; i < sums; i++) {
        const uint32_t tick = sum_first + i, sum = (uint32_t)get(r, 4);
        /* Each packet repeats the last ones: a tick is compared once, and only within what the rings hold. */
        if (tick <= n->their_sum_top || tick > n->tick + WINDOW || tick + SUM_RING <= n->sum_top) continue;
        n->their_sum_top = tick;
        n->theirs[tick % SUM_RING] = (sum_slot){tick, sum};
        check_sum(n, tick);
    }
}

void fzgx_net_receive(fzgx_net *n, const void *packet, size_t bytes, uint64_t now_ms)
{
    reader r = {packet, bytes, false};
    if (bytes > FZGX_NET_PACKET_MAX || get(&r, 4) != MAGIC) return;
    const int type = (int)get(&r, 1), protocol = (int)get(&r, 1);
    get(&r, 2);
    const uint32_t session = (uint32_t)get(&r, 4);
    if (r.bad) return;
    if (type == HELLO) {
        if (n->host) on_hello(n, &r, protocol, now_ms);
        return;
    }
    if (type == REFUSE) { /* read whatever the version: it may be the reason */
        const uint32_t nonce = (uint32_t)get(&r, 4);
        const unsigned why = (unsigned)get(&r, 1);
        if (!r.bad && !n->host && n->state == FZGX_NET_CALLING && nonce == n->nonce)
            refuse(n, why > FZGX_NET_OK && why <= FZGX_NET_BUSY ? (fzgx_net_reason)why : FZGX_NET_BAD_PROTOCOL);
        return;
    }
    if (protocol != FZGX_NET_PROTOCOL) return;
    if (type == WELCOME) {
        if (!n->host) on_welcome(n, &r, session, now_ms);
        return;
    }
    /* From here on both sides know the session, and nothing revives one that ended. */
    if (session != n->session || n->state == FZGX_NET_LISTEN || n->state == FZGX_NET_CALLING || n->state >= FZGX_NET_REFUSED) return;
    n->heard = now_ms;
    switch (type) {
    case CARD_REQ:
        if (n->host) on_card_req(n, &r);
        break;
    case CARD:
        if (!n->host) on_card(n, &r, now_ms);
        break;
    case DONE:
        if (!n->host) break;
        if (n->state == FZGX_NET_CARD) enter(n, FZGX_NET_LAUNCH, now_ms);
        n->owe_go = true;
        break;
    case GO:
        if (!n->host && n->state == FZGX_NET_DONE) enter(n, FZGX_NET_LAUNCH, now_ms);
        break;
    case READY: on_ready(n, &r, now_ms); break;
    case INPUT: on_input(n, &r); break;
    case BYE: n->state = FZGX_NET_LEFT; break;
    default: break;
    }
}

/* --- sending --------------------------------------------------------------------------------------- */

static bool due(const fzgx_net *n, uint64_t now, unsigned every) { return n->fresh || now - n->sent >= every; }

static size_t ship(fzgx_net *n, const writer *w, uint64_t now)
{
    n->sent = now;
    n->fresh = false;
    return w->n;
}

static size_t send_card_req(fzgx_net *n, uint8_t *out, uint64_t now)
{
    writer w = begin(out, CARD_REQ, n->session);
    const size_t count_at = w.n;
    put(&w, 0, 1);
    n->owed_n = 0;
    for (uint32_t p = 0; p < n->pieces && n->owed_n < PIECES_ASKED; p++)
        if (!n->have_piece[p]) {
            put(&w, p, 4);
            n->owed_n++;
        }
    out[count_at] = (uint8_t)n->owed_n;
    return ship(n, &w, now);
}

static size_t send_ready(fzgx_net *n, uint8_t *out, uint64_t now)
{
    writer w = begin(out, READY, n->session);
    put(&w, n->peer_ready, 1);
    for (int i = 0; i < FZGX_NET_RANGES; i++) {
        put(&w, n->ranges[i].lo, 8);
        put(&w, n->ranges[i].hi, 8);
        put(&w, n->ranges[i].keep_offset, 1);
        put(&w, n->ranges[i].tag, 1);
    }
    n->owe_ready = false;
    return ship(n, &w, now);
}

static size_t send_input(fzgx_net *n, uint8_t *out, uint64_t now)
{
    writer w = begin(out, INPUT, n->session);
    const uint32_t count = n->local_top - n->acked;
    put(&w, n->remote_top, 4);
    put(&w, n->acked + 1, 4);
    put(&w, count, 1);
    for (uint32_t t = n->acked + 1; t <= n->local_top; t++) put_pad(&w, &n->local[t % WINDOW]);
    const uint32_t sums = n->sum_top < SUMS_SENT ? n->sum_top : SUMS_SENT, first = n->sum_top - sums + 1;
    put(&w, first, 4);
    put(&w, sums, 1);
    for (uint32_t t = first; t < first + sums; t++) put(&w, n->ours[t % SUM_RING].sum, 4);
    n->dirty = false;
    return ship(n, &w, now);
}

static unsigned silence_allowed(const fzgx_net *n)
{
    switch (n->state) {
    case FZGX_NET_CALLING: return CALL_SILENCE;
    case FZGX_NET_CARD:
    case FZGX_NET_DONE: return CARD_SILENCE;
    case FZGX_NET_READY: return READY_SILENCE;
    case FZGX_NET_RUN: return RUN_SILENCE;
    default: return 0; /* no limit */
    }
}

size_t fzgx_net_send(fzgx_net *n, uint8_t out[FZGX_NET_PACKET_MAX], uint64_t now_ms)
{
    const unsigned limit = silence_allowed(n);
    if (limit && now_ms > n->heard && now_ms - n->heard > limit) {
        if (n->host && n->state == FZGX_NET_CARD) enter(n, FZGX_NET_LISTEN, now_ms); /* the guest gave up: wait for another */
        else n->state = FZGX_NET_LOST;
    }
    if (n->owe_refuse != FZGX_NET_OK) {
        writer w = begin(out, REFUSE, 0);
        put(&w, n->refuse_nonce, 4);
        put(&w, (uint64_t)n->owe_refuse, 1);
        n->owe_refuse = FZGX_NET_OK;
        return w.n;
    }
    if (n->owe_welcome) {
        writer w = begin(out, WELCOME, n->session);
        put(&w, n->nonce, 4);
        put(&w, n->settings.delay, 1);
        put(&w, n->settings.refresh_hz, 1);
        put(&w, n->settings.wide, 1);
        put(&w, n->settings.audio, 1);
        put(&w, n->settings.one_view, 1);
        put(&w, 1, 1); /* the guest is player 2 of a console that hosts */
        put(&w, n->card_bytes, 4);
        put(&w, n->card_crc, 4);
        n->owe_welcome = false;
        return w.n;
    }
    if (n->owe_go) {
        writer w = begin(out, GO, n->session);
        n->owe_go = false;
        return w.n;
    }
    switch (n->state) {
    case FZGX_NET_CALLING: {
        if (!due(n, now_ms, CALL_EVERY)) return 0;
        writer w = begin(out, HELLO, 0);
        put(&w, n->nonce, 4);
        put_identity(&w, &n->self);
        return ship(n, &w, now_ms);
    }
    case FZGX_NET_CARD:
        if (n->host) {
            if (n->owed_at >= n->owed_n) return 0;
            const uint32_t piece = n->owed[n->owed_at++];
            writer w = begin(out, CARD, n->session);
            put(&w, piece, 4);
            put_bytes(&w, n->card + (size_t)piece * PIECE, piece_bytes(n, piece));
            return w.n;
        }
        return due(n, now_ms, CARD_EVERY) ? send_card_req(n, out, now_ms) : 0;
    case FZGX_NET_DONE: {
        if (!due(n, now_ms, CALL_EVERY)) return 0;
        writer w = begin(out, DONE, n->session);
        return ship(n, &w, now_ms);
    }
    case FZGX_NET_READY: return due(n, now_ms, READY_EVERY) ? send_ready(n, out, now_ms) : 0;
    case FZGX_NET_RUN:
        if (n->owe_ready) return send_ready(n, out, now_ms);
        return n->dirty || due(n, now_ms, INPUT_EVERY) ? send_input(n, out, now_ms) : 0;
    default: return 0;
    }
}

size_t fzgx_net_goodbye(const fzgx_net *n, uint8_t out[FZGX_NET_PACKET_MAX])
{
    if (n->state == FZGX_NET_LISTEN || n->state == FZGX_NET_CALLING || n->state >= FZGX_NET_REFUSED) return 0;
    return begin(out, BYE, n->session).n;
}

/* --- the game ---------------------------------------------------------------------------------------- */

void fzgx_net_enter_game(fzgx_net *n, const fzgx_net_range ranges[FZGX_NET_RANGES], uint64_t now_ms)
{
    if (n->state != FZGX_NET_LAUNCH) return;
    memcpy(n->ranges, ranges, sizeof n->ranges);
    n->local_top = n->remote_top = n->acked = n->settings.delay; /* both at rest until then: the rings are zeroed */
    enter(n, n->peer_ready ? FZGX_NET_RUN : FZGX_NET_READY, now_ms);
    n->owe_ready = true;
}

void fzgx_net_tick(fzgx_net *n, const fzgx_net_pad *local)
{
    if (n->state != FZGX_NET_RUN) return;
    n->tick++;
    if (n->local_top - n->acked >= WINDOW) return; /* cannot be: the tick before would still be waiting */
    n->local_top++;
    n->local[n->local_top % WINDOW] = *local;
    n->dirty = true;
}

bool fzgx_net_have(const fzgx_net *n) { return n->remote_top >= n->tick; }
uint32_t fzgx_net_ticks(const fzgx_net *n) { return n->tick; }

void fzgx_net_pads(const fzgx_net *n, fzgx_net_pad out[FZGX_NET_PLAYERS])
{
    const int me = fzgx_net_player(n);
    out[me] = n->local[n->tick % WINDOW];
    out[1 - me] = n->remote[n->tick % WINDOW];
}

void fzgx_net_sum(fzgx_net *n, uint32_t tick, uint32_t sum)
{
    if (tick != n->sum_top + 1) return;
    n->sum_top = tick;
    n->ours[tick % SUM_RING] = (sum_slot){tick, sum};
    check_sum(n, tick);
}

bool fzgx_net_take_desync(fzgx_net *n, uint32_t *tick, uint32_t *ours, uint32_t *theirs)
{
    if (!n->desync_n) return false;
    *tick = n->desync[n->desync_at].tick;
    *ours = n->desync[n->desync_at].ours;
    *theirs = n->desync[n->desync_at].theirs;
    n->desync_at = (n->desync_at + 1) % DESYNC_RING;
    n->desync_n--;
    return true;
}

void fzgx_net_sum_counts(const fzgx_net *n, uint32_t *compared, uint32_t *differing)
{
    *compared = n->compared;
    *differing = n->differing;
}
