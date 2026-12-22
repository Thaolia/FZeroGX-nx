/* Finds the user's F-Zero GX discs under sdmc:/switch/fzerogx/ and the NRO's own folder: folders written by
 * src/tools/fzgx_disc.py (disc/<ID>/sys/boot.bin) and raw ISO/GCM images. */
#ifndef FZGX_DISCSCAN_H
#define FZGX_DISCSCAN_H

#include <stddef.h>
#include <stdint.h>

#include "config.h"

#define FZGX_MAX_DISCS 16

typedef enum { FZGX_DISC_FOLDER, FZGX_DISC_IMAGE } fzgx_disc_kind;

typedef struct fzgx_disc {
    fzgx_disc_kind kind;
    char path[FZGX_PATH_MAX];  /* folder, or image file */
    char game_id[7];           /* "GFZE01" */
    uint8_t revision;
    int has_le;                /* folder has le/manifest.json (little-endian conversions) */
} fzgx_disc;

/* Validates a disc header (at least 0x440 bytes). Returns 1 and fills id/revision if the
 * magic is right and the game ID is one the port supports. */
int fzgx_parse_boot(const uint8_t *boot, size_t len, char game_id[7], uint8_t *revision);

/* "USA", "EUR", "JAP" from the game ID's region letter, NULL if unknown. */
const char *fzgx_region(const char *game_id);

/* Scans root (e.g. "sdmc:/switch/fzerogx"). Returns the number of discs found. */
int fzgx_scan_discs(const char *root, fzgx_disc *out, int max);

/* The data folder first, then the folder the NRO was started from (NULL or the same folder: skipped). */
int fzgx_scan_disc_dirs(const char *first, const char *second, fzgx_disc *out, int max);

/* The folder of the started program ("sdmc:/switch/x/y.nro" gives "sdmc:/switch/x"). Returns 1 when dir was
 * set; 0 (dir untouched) when path is NULL, names no folder or the folder does not fit. */
int fzgx_program_dir(const char *path, char *dir, size_t size);

#endif
