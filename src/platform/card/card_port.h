/* Port side of the memory card: what the platform layer calls around the SDK's CARD API
 * (dolphin/card.h in the decomp). The API itself is in card_api.c. */
#ifndef FZGX_CARD_PORT_H
#define FZGX_CARD_PORT_H

#include <stdint.h>

/* Result codes the CARD API returns, with the SDK's values. */
enum {
    FZGX_CARD_RESULT_UNLOCKED = 1,
    FZGX_CARD_RESULT_READY = 0,
    FZGX_CARD_RESULT_BUSY = -1,
    FZGX_CARD_RESULT_WRONGDEVICE = -2,
    FZGX_CARD_RESULT_NOCARD = -3,
    FZGX_CARD_RESULT_NOFILE = -4,
    FZGX_CARD_RESULT_IOERROR = -5,
    FZGX_CARD_RESULT_BROKEN = -6,
    FZGX_CARD_RESULT_EXIST = -7,
    FZGX_CARD_RESULT_NOENT = -8,
    FZGX_CARD_RESULT_INSSPACE = -9,
    FZGX_CARD_RESULT_NOPERM = -10,
    FZGX_CARD_RESULT_LIMIT = -11,
    FZGX_CARD_RESULT_NAMETOOLONG = -12,
    FZGX_CARD_RESULT_ENCODING = -13,
    FZGX_CARD_RESULT_CANCELED = -14,
    FZGX_CARD_RESULT_FATAL_ERROR = -128
};

#define FZGX_CARD_SECTOR_SIZE 0x2000

/* Plugs an image file into slot `chan` (0 = A, 1 = B). game/maker are the disc's IDs (the
 * files the game may open), encoding is 0 (ANSI) or 1 (Shift-JIS, Japanese consoles). A NULL
 * path leaves the slot empty. Call before the game's first CARD call. */
void fzgx_card_configure(int chan, const char *path, const char game[4], const char maker[2],
                         uint16_t encoding);

/* Completes the pending asynchronous operation of each slot and calls its callback. Called
 * once a frame by the platform layer (and by CARDGetResultCode). The SDK finishes its
 * operations from interrupts, after the call that started them has returned: completing here,
 * never inside the call, keeps that order. */
void fzgx_card_pump(void);

/* Seconds since 2000-01-01, the clock written into directory entries. Settable for tests. */
void fzgx_card_set_clock(uint32_t (*now)(void));

/* The 4:3 stretch mode shows the game's own Wide Screen option on (the picture is stretched back to
 * the screen), so with `on` set every read of the game's save file `f_zero.dat` returns it with that
 * option set to wide, at file offset 0x2063, and with the file's checksum (2 bytes at offset 0, CRC-16
 * 0x8408 over the rest of the file) recomputed to match. The card image itself is not changed, and a
 * file whose checksum is already wrong is returned as it is. Off by default. */
void fzgx_card_force_wide(int on);

/* A session card: the image read at the mount lives in memory and no call writes the file again, so a
 * session leaves the user's card as it found it (the deterministic mode; later the card two consoles share). */
void fzgx_card_set_session(int on);

/* Called with the name and result of each CARD call that finishes (NULL: no trace). The launcher logs
 * the first few hundred, which tells what the game was told when it calls a save corrupted. */
extern void (*fzgx_card_trace)(const char *call, int result);

#endif
