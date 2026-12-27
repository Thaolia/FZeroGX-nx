/* Launcher settings, stored as key = value lines in sdmc:/switch/fzerogx/config.ini. */
#ifndef FZGX_CONFIG_H
#define FZGX_CONFIG_H

#include <stddef.h>

#include "fzgx_debug.h"

#define FZGX_PATH_MAX 512

/* 16:9: perspective widened, the EFB on the whole screen; 4:3: centred with bars; 4:3 stretch: the 4:3 picture stretched to the
 * whole screen, with the game's own Wide Screen option read as on (card_port.h, fzgx_card_force_wide). The order is the
 * launcher's cycle. */
typedef enum { FZGX_ASPECT_16_9 = 0, FZGX_ASPECT_4_3 = 1, FZGX_ASPECT_4_3_STRETCH = 2, FZGX_ASPECT_COUNT } fzgx_aspect;

const char *fzgx_aspect_name(fzgx_aspect a);

/* Frame skip: how many frames the port leaves undrawn so that the game keeps its 60 ticks a second (values are
 * those of vi_port.h's FZGX_VI_SKIP_*). */
enum { FZGX_SKIP_OFF = 0, FZGX_SKIP_AUTO = 1, FZGX_SKIP_HALF = 2, FZGX_SKIP_THIRD = 3, FZGX_SKIP_COUNT };

/* Online play (net_play.h): this console alone, waiting for another one, or calling the one at online_address. */
enum { FZGX_ONLINE_OFF = 0, FZGX_ONLINE_HOST = 1, FZGX_ONLINE_JOIN = 2, FZGX_ONLINE_COUNT };
enum { FZGX_ADDRESS_MAX = 24 }; /* "255.255.255.255:65535" */

typedef struct fzgx_config {
    char disc[FZGX_PATH_MAX];  /* extracted disc folder or ISO/GCM path; empty: first one found */
    fzgx_aspect aspect;        /* default 4:3 stretch (owner decision, 2026-12-12) */
    int refresh_hz;            /* 60 (default) or 50; 50 only applies to a PAL disc */
    int memcard_blocks;        /* user blocks of a new card: 59, 123, 251 (default), 507, 1019, 2043 */
    int efb_scale;             /* render-target pixels per EFB pixel: 1 (default) or 2 */
    int show_fps;              /* 1 (default): frames per second in the top right corner, 0: off */
    int audio;                 /* 1 (default): sound, 0: no audio thread at all (the game runs silent) */
    int overclock;             /* 0 (default): the system's clocks; 1: CPU 1785 MHz, GPU 768 MHz while the game runs */
    int frame_skip;            /* FZGX_SKIP_*: off, auto (when behind; default), half (1 frame of 2), third (1 of 3) */
    int online;                /* FZGX_ONLINE_*: off (default), host, join */
    char online_address[FZGX_ADDRESS_MAX]; /* join: "a.b.c.d" or "a.b.c.d:port"; empty: none yet */
    int online_delay;          /* host: ticks between a press and its effect, 1 to 10; 2 by default, both consoles use the host's */
    int online_one_view;       /* host: 1 (default) each console shows its own player on the whole screen, 0: split screen */
    int debug[FZGX_DBG_COUNT]; /* fzgx_dbg_mode of each debug option (config keys debug_<name>): off, once or always */
} fzgx_config;

void fzgx_config_defaults(fzgx_config *c);
/* Parses text; unknown keys and invalid values keep their defaults. Returns the number of
 * lines ignored, so callers can log a damaged file. */
int fzgx_config_parse(fzgx_config *c, const char *text);
/* Writes the canonical form into buf; returns the length, or -1 if buf is too small. */
int fzgx_config_format(const fzgx_config *c, char *buf, size_t size);

int fzgx_config_load(fzgx_config *c, const char *path);   /* 0 ok, 1 missing (defaults), -1 error */
int fzgx_config_save(const fzgx_config *c, const char *path);

/* The debug options on for the run about to start (bit n = option n: those set to once or always) and the config
 * with the once ones put back to off, which is what the launcher saves before the run: once is used up by the launch. */
unsigned fzgx_config_debug_take(fzgx_config *c);

/* The config text of a frame skip mode ("off", "auto", "half", "third"); "off" for a value out of range. */
const char *fzgx_skip_name(int mode);
/* The same for online: "off", "host", "join". */
const char *fzgx_online_name(int mode);

/* Card size in Mbit for a block count (59 -> 4 ... 2043 -> 128), 0 if not a valid count. */
int fzgx_memcard_mbits(int blocks);

#endif
