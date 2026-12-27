#include "config.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void fzgx_config_defaults(fzgx_config *c)
{
    memset(c, 0, sizeof *c);
    c->aspect = FZGX_ASPECT_4_3_STRETCH;
    c->refresh_hz = 60;
    c->memcard_blocks = 251;
    c->efb_scale = 1;
    c->show_fps = 1;
    c->audio = 1;
    c->overclock = 0;
    c->frame_skip = FZGX_SKIP_AUTO;
    c->online_delay = 2;
    c->online_one_view = 1;
}

unsigned fzgx_config_debug_take(fzgx_config *c)
{
    unsigned mask = 0;
    for (int i = 0; i < FZGX_DBG_COUNT; i++) {
        if (c->debug[i] != FZGX_DBG_OFF) mask |= 1u << i;
        if (c->debug[i] == FZGX_DBG_ONCE) c->debug[i] = FZGX_DBG_OFF;
    }
    return mask;
}

const char *fzgx_skip_name(int mode)
{
    static const char *const names[FZGX_SKIP_COUNT] = { "off", "auto", "half", "third" };
    return mode >= 0 && mode < FZGX_SKIP_COUNT ? names[mode] : names[FZGX_SKIP_OFF];
}

const char *fzgx_online_name(int mode)
{
    static const char *const names[FZGX_ONLINE_COUNT] = { "off", "host", "join" };
    return mode >= 0 && mode < FZGX_ONLINE_COUNT ? names[mode] : names[FZGX_ONLINE_OFF];
}

int fzgx_memcard_mbits(int blocks)
{
    /* A card of N Mbit has N*16 blocks, 5 of them reserved for the system. */
    static const int mbits[] = { 4, 8, 16, 32, 64, 128 };
    for (size_t i = 0; i < sizeof mbits / sizeof mbits[0]; i++)
        if (blocks == mbits[i] * 16 - 5) return mbits[i];
    return 0;
}

static char *trim(char *s)
{
    while (isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}

static int parse_int(const char *v, int *out)
{
    char *end;
    long n = strtol(v, &end, 10);
    if (end == v || *end || n < 0 || n > 100000) return 0;
    *out = (int)n;
    return 1;
}

static int apply(fzgx_config *c, const char *key, const char *val)
{
    int n;
    if (!strcmp(key, "disc")) {
        if (strlen(val) >= sizeof c->disc) return 0;
        strcpy(c->disc, val);
        return 1;
    }
    if (!strcmp(key, "aspect")) {
        int found = 0;
        for (int a = 0; a < FZGX_ASPECT_COUNT; a++)
            if (!strcmp(val, fzgx_aspect_name((fzgx_aspect)a))) {
                c->aspect = (fzgx_aspect)a;
                found = 1;
            }
        return found;
    }
    if (!strcmp(key, "refresh")) {
        if (!parse_int(val, &n) || (n != 50 && n != 60)) return 0;
        c->refresh_hz = n;
        return 1;
    }
    if (!strcmp(key, "memcard_blocks")) {
        if (!parse_int(val, &n) || !fzgx_memcard_mbits(n)) return 0;
        c->memcard_blocks = n;
        return 1;
    }
    if (!strcmp(key, "efb_scale")) {
        if (!parse_int(val, &n) || (n != 1 && n != 2)) return 0;
        c->efb_scale = n;
        return 1;
    }
    if (!strcmp(key, "show_fps")) {
        if (!parse_int(val, &n) || (n != 0 && n != 1)) return 0;
        c->show_fps = n;
        return 1;
    }
    if (!strcmp(key, "audio")) {
        if (!parse_int(val, &n) || (n != 0 && n != 1)) return 0;
        c->audio = n;
        return 1;
    }
    if (!strcmp(key, "overclock")) {
        if (!parse_int(val, &n) || (n != 0 && n != 1)) return 0;
        c->overclock = n;
        return 1;
    }
    if (!strcmp(key, "online")) {
        int i = 0;
        while (i < FZGX_ONLINE_COUNT && strcmp(val, fzgx_online_name(i))) i++;
        if (i == FZGX_ONLINE_COUNT) return 0;
        c->online = i;
        return 1;
    }
    if (!strcmp(key, "online_address")) {
        if (strlen(val) >= sizeof c->online_address) return 0;
        strcpy(c->online_address, val);
        return 1;
    }
    if (!strcmp(key, "online_delay")) {
        if (!parse_int(val, &n) || n < 1 || n > 10) return 0;
        c->online_delay = n;
        return 1;
    }
    if (!strcmp(key, "online_one_view")) {
        if (!parse_int(val, &n) || (n != 0 && n != 1)) return 0;
        c->online_one_view = n;
        return 1;
    }
    if (!strncmp(key, "debug_", 6)) {
        int id = fzgx_dbg_id_from(key + 6), mode = fzgx_dbg_mode_from(val);
        if (id < 0 || mode < 0) return 0;
        c->debug[id] = mode;
        return 1;
    }
    if (!strcmp(key, "frame_skip")) {
        int i = 0;
        while (i < FZGX_SKIP_COUNT && strcmp(val, fzgx_skip_name(i))) i++;
        if (i == FZGX_SKIP_COUNT) return 0;
        c->frame_skip = i;
        return 1;
    }
    return 0;
}

int fzgx_config_parse(fzgx_config *c, const char *text)
{
    int ignored = 0;
    char line[FZGX_PATH_MAX + 64];
    while (*text) {
        size_t len = strcspn(text, "\r\n");
        if (len >= sizeof line) {
            ignored++;
        } else {
            memcpy(line, text, len);
            line[len] = 0;
            char *s = trim(line);
            if (*s && *s != '#' && *s != ';') {
                char *eq = strchr(s, '=');
                if (!eq) {
                    ignored++;
                } else {
                    *eq = 0;
                    if (!apply(c, trim(s), trim(eq + 1))) ignored++;
                }
            }
        }
        text += len;
        while (*text == '\r' || *text == '\n') text++;
    }
    return ignored;
}

const char *fzgx_aspect_name(fzgx_aspect a)
{
    return a == FZGX_ASPECT_4_3 ? "4:3" : a == FZGX_ASPECT_4_3_STRETCH ? "4:3 stretch" : "16:9";
}

int fzgx_config_format(const fzgx_config *c, char *buf, size_t size)
{
    int n = snprintf(buf, size,
                     "# FZeroGX-nx launcher settings\n"
                     "disc = %s\n"
                     "aspect = %s\n"
                     "refresh = %d\n"
                     "memcard_blocks = %d\n"
                     "efb_scale = %d\n"
                     "show_fps = %d\n"
                     "audio = %d\n"
                     "overclock = %d\n"
                     "frame_skip = %s\n"
                     "online = %s\n"
                     "online_address = %s\n"
                     "online_delay = %d\n"
                     "online_one_view = %d\n",
                     c->disc, fzgx_aspect_name(c->aspect), c->refresh_hz,
                     c->memcard_blocks, c->efb_scale, c->show_fps, c->audio, c->overclock,
                     fzgx_skip_name(c->frame_skip), fzgx_online_name(c->online), c->online_address, c->online_delay, c->online_one_view);
    for (int i = 0; n >= 0 && (size_t)n < size && i < FZGX_DBG_COUNT; i++) {
        int k = snprintf(buf + n, size - (size_t)n, "debug_%s = %s\n", fzgx_dbg_name(i), fzgx_dbg_mode_name(c->debug[i]));
        n = k < 0 ? -1 : n + k;
    }
    return (n < 0 || (size_t)n >= size) ? -1 : n;
}

int fzgx_config_load(fzgx_config *c, const char *path)
{
    fzgx_config_defaults(c);
    FILE *f = fopen(path, "rb");
    if (!f) return 1;
    char buf[4096];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    int err = ferror(f);
    fclose(f);
    if (err) return -1;
    buf[n] = 0;
    fzgx_config_parse(c, buf);
    return 0;
}

int fzgx_config_save(const fzgx_config *c, const char *path)
{
    char buf[FZGX_PATH_MAX + 1536]; /* the disc path, then every key and debug option at its longest */
    int n = fzgx_config_format(c, buf, sizeof buf);
    if (n < 0) return -1;
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    size_t put = fwrite(buf, 1, (size_t)n, f);
    if (fclose(f) != 0 || put != (size_t)n) return -1;
    return 0;
}
