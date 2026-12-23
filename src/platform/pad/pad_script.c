#include "pad_script.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "pad_port.h"

static const struct {
    const char *name;
    uint32_t bit;
} NAMES[] = {
    {"A", FZGX_PAD_IN_A},         {"B", FZGX_PAD_IN_B},       {"X", FZGX_PAD_IN_X},
    {"Y", FZGX_PAD_IN_Y},         {"START", FZGX_PAD_IN_START}, {"Z", FZGX_PAD_IN_Z},
    {"L", FZGX_PAD_IN_L},         {"R", FZGX_PAD_IN_R},       {"UP", FZGX_PAD_IN_UP},
    {"DOWN", FZGX_PAD_IN_DOWN},   {"LEFT", FZGX_PAD_IN_LEFT}, {"RIGHT", FZGX_PAD_IN_RIGHT},
    {"CPU", FZGX_PAD_SCRIPT_CPU},
    {"NXL", FZGX_PAD_SCRIPT_NXL},
};

static fzgx_pad_step g_steps[FZGX_PAD_SCRIPT_MAX];
static int g_seen[FZGX_PAD_SCRIPT_MAX]; /* file steps: their file was opened (atomic) */
static int g_count;
static int g_index;        /* step being waited for or held (atomic: read by file opens) */
static uint32_t g_elapsed; /* frames spent in the current phase */
static uint32_t g_buttons; /* held until the next frame (atomic) */
static int g_port;         /* the port of g_buttons (atomic) */
static unsigned g_ports;   /* ports the steps name, port 1 included */
static int g_holding;      /* 1 while the current step's buttons are down */

static int parse_uint(const char **p, uint32_t *out)
{
    const char *s = *p;
    if (!isdigit((unsigned char)*s)) return 0;
    char *end;
    unsigned long v = strtoul(s, &end, 10);
    if (v > 1000000ul) return 0;
    *out = (uint32_t)v;
    *p = end;
    return 1;
}

static int parse_buttons(const char **p, uint32_t *out)
{
    uint32_t bits = 0;
    const char *s = *p;
    for (;;) {
        size_t len = 0;
        while (isalpha((unsigned char)s[len])) len++;
        uint32_t bit = 0;
        for (size_t i = 0; i < sizeof NAMES / sizeof NAMES[0] && !bit; i++) {
            if (strlen(NAMES[i].name) != len) continue;
            size_t j = 0;
            while (j < len && toupper((unsigned char)s[j]) == NAMES[i].name[j]) j++;
            if (j == len) bit = NAMES[i].bit;
        }
        if (!bit) return 0;
        bits |= bit;
        s += len;
        if (*s != '+') break;
        s++;
    }
    *out = bits;
    *p = s;
    return 1;
}

int fzgx_pad_script_parse(const char *text, fzgx_pad_step *steps, int max, int *bad_line)
{
    int n = 0, line = 0;
    while (*text) {
        line++;
        const char *end = text + strcspn(text, "\r\n");
        const char *p = text;
        while (p < end && (*p == ' ' || *p == '\t')) p++;
        if (p < end && *p == '@') {
            size_t len = 0;
            p++;
            while (p + len < end && p[len] != ' ' && p[len] != '\t' && p[len] != '#') len++;
            const char *q = p + len;
            while (q < end && (*q == ' ' || *q == '\t')) q++;
            if (len == 0 || len >= FZGX_PAD_SCRIPT_FILE || (q < end && *q != '#') || n == max) {
                if (bad_line) *bad_line = line;
                return -1;
            }
            memset(&steps[n], 0, sizeof steps[n]);
            memcpy(steps[n].file, p, len);
            n++;
        } else if (p < end && *p != '#') {
            fzgx_pad_step st = {"", 0, 0, 6, 0, 0};
            if (end - p >= 3 && (p[0] == 'P' || p[0] == 'p') && p[1] >= '1' && p[1] <= '4' && (p[2] == ' ' || p[2] == '\t')) {
                st.port = (uint32_t)(p[1] - '1');
                p += 2;
                while (*p == ' ' || *p == '\t') p++;
            }
            int ok = parse_uint(&p, &st.wait);
            if (ok) {
                while (*p == ' ' || *p == '\t') p++;
                ok = parse_buttons(&p, &st.buttons);
            }
            if (ok) {
                while (*p == ' ' || *p == '\t') p++;
                if (p < end && *p != '#') ok = parse_uint(&p, &st.hold) && st.hold > 0;
                while (*p == ' ' || *p == '\t') p++;
                if (ok && p < end && *p != '#') ok = parse_uint(&p, &st.every) && st.every > 0;
                while (*p == ' ' || *p == '\t') p++;
                if (p < end && *p != '#') ok = 0;
            }
            if (!ok || n == max) {
                if (bad_line) *bad_line = line;
                return -1;
            }
            steps[n++] = st;
        }
        text = end;
        while (*text == '\r' || *text == '\n') text++;
    }
    return n;
}

void fzgx_pad_script_start(const fzgx_pad_step *steps, int n)
{
    if (n < 0) n = 0;
    if (n > FZGX_PAD_SCRIPT_MAX) n = FZGX_PAD_SCRIPT_MAX;
    if (n) memcpy(g_steps, steps, (size_t)n * sizeof *steps);
    memset(g_seen, 0, sizeof g_seen);
    g_count = n;
    g_ports = 1;
    for (int i = 0; i < n; i++)
        if (!g_steps[i].file[0] && g_steps[i].port < 4) g_ports |= 1u << g_steps[i].port;
    __atomic_store_n(&g_port, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_index, 0, __ATOMIC_RELEASE);
    g_elapsed = 0;
    g_holding = 0;
    __atomic_store_n(&g_buttons, 0, __ATOMIC_RELEASE);
}

static void next_step(void) { __atomic_store_n(&g_index, g_index + 1, __ATOMIC_RELEASE); }

static uint32_t advance(int *step)
{
    *step = -1;
    while (g_index < g_count && g_steps[g_index].file[0]) {
        if (!__atomic_load_n(&g_seen[g_index], __ATOMIC_ACQUIRE)) return 0;
        *step = g_index;
        next_step();
        g_elapsed = 0;
    }
    if (g_index >= g_count) return 0;
    const fzgx_pad_step *st = &g_steps[g_index];
    if (!g_holding) {
        if (g_elapsed < st->wait) {
            g_elapsed++;
            return 0;
        }
        g_holding = 1;
        g_elapsed = 0;
        *step = g_index;
    }
    uint32_t buttons = st->buttons;
    __atomic_store_n(&g_port, st->port < 4 ? (int)st->port : 0, __ATOMIC_RELEASE);
    if (st->every) {
        uint32_t press = st->every / 2 < 6 ? st->every / 2 : 6;
        if (press == 0) press = 1;
        if (g_elapsed % st->every >= press) buttons = 0;
    }
    if (++g_elapsed >= st->hold) {
        g_holding = 0;
        g_elapsed = 0;
        next_step();
    }
    return buttons;
}

uint32_t fzgx_pad_script_frame(int *step)
{
    uint32_t b = advance(step);
    __atomic_store_n(&g_buttons, b & ~(FZGX_PAD_SCRIPT_CPU | FZGX_PAD_SCRIPT_NXL), __ATOMIC_RELEASE);
    return b;
}

uint32_t fzgx_pad_script_buttons(void) { return __atomic_load_n(&g_buttons, __ATOMIC_ACQUIRE); }
int fzgx_pad_script_port(void) { return __atomic_load_n(&g_port, __ATOMIC_ACQUIRE); }
unsigned fzgx_pad_script_ports(void) { return g_ports; }

static int contains_nocase(const char *hay, const char *needle)
{
    for (; *hay; hay++) {
        size_t i = 0;
        while (needle[i] && tolower((unsigned char)hay[i]) == tolower((unsigned char)needle[i])) i++;
        if (!needle[i]) return 1;
    }
    return 0;
}

void fzgx_pad_script_file_opened(const char *path)
{
    int i = __atomic_load_n(&g_index, __ATOMIC_ACQUIRE);
    /* the current step if it waits for a file, else the step right after it */
    for (int j = i; j < g_count && j <= i + 1; j++) {
        if (!g_steps[j].file[0]) continue;
        if (contains_nocase(path, g_steps[j].file)) __atomic_store_n(&g_seen[j], 1, __ATOMIC_RELEASE);
        break;
    }
}

int fzgx_pad_script_active(void)
{
    return __atomic_load_n(&g_index, __ATOMIC_ACQUIRE) < g_count;
}
