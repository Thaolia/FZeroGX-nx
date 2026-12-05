/* Launcher settings, stored as key = value lines in sdmc:/switch/fzerogx/config.ini. */
#ifndef FZGX_CONFIG_H
#define FZGX_CONFIG_H

#include <stddef.h>

#define FZGX_PATH_MAX 512

typedef enum { FZGX_ASPECT_16_9 = 0, FZGX_ASPECT_4_3 = 1 } fzgx_aspect;

typedef struct fzgx_config {
    char disc[FZGX_PATH_MAX];  /* extracted disc folder or ISO/GCM path; empty: first one found */
    fzgx_aspect aspect;        /* default 16:9 */
    int refresh_hz;            /* 60 (default) or 50; 50 only applies to a PAL disc */
    int memcard_blocks;        /* user blocks of a new card: 59, 123, 251 (default), 507, 1019, 2043 */
    int efb_scale;             /* render-target pixels per EFB pixel: 2 (default) or 1 */
    int show_fps;              /* 1 (default): frames per second in the top right corner, 0: off */
    int audio;                 /* 1 (default): sound, 0: no audio thread at all (the game runs silent) */
    int overclock;             /* 0 (default): the system's clocks; 1: CPU 1785 MHz, GPU 768 MHz while the game runs */
} fzgx_config;

void fzgx_config_defaults(fzgx_config *c);
/* Parses text; unknown keys and invalid values keep their defaults. Returns the number of
 * lines ignored, so callers can log a damaged file. */
int fzgx_config_parse(fzgx_config *c, const char *text);
/* Writes the canonical form into buf; returns the length, or -1 if buf is too small. */
int fzgx_config_format(const fzgx_config *c, char *buf, size_t size);

int fzgx_config_load(fzgx_config *c, const char *path);   /* 0 ok, 1 missing (defaults), -1 error */
int fzgx_config_save(const fzgx_config *c, const char *path);

/* Card size in Mbit for a block count (59 -> 4 ... 2043 -> 128), 0 if not a valid count. */
int fzgx_memcard_mbits(int blocks);

#endif
