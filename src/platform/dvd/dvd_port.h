/* Port side of the DVD layer: what the game glue sets up, and the per-frame pump. The SDK's DVD
 * functions are in dvd.c, with the SDK's types. */
#ifndef FZGX_DVD_PORT_H
#define FZGX_DVD_PORT_H

/* Mounts a disc: a folder written by src/tools/fzgx_disc.py (sys/boot.bin, sys/fst.bin, files/...,
 * optional le/ with le/files.txt) or a raw ISO/GCM image. Starts the I/O thread. 0 on success,
 * a negative FZGX_DVD_E_* code otherwise. */
int fzgx_dvd_mount(const char *path);
void fzgx_dvd_unmount(void);

enum {
    FZGX_DVD_E_IO = -1,       /* missing or unreadable file */
    FZGX_DVD_E_FORMAT = -2,   /* bad disc header or FST */
    FZGX_DVD_E_NOMEM = -3,
    FZGX_DVD_E_THREAD = -4
};

/* Calls the callbacks of the asynchronous reads that have completed, on the calling (game)
 * thread. Once a frame from the platform layer, and from the status calls. */
void fzgx_dvd_pump(void);

/* The deterministic mode: an asynchronous read is done before its call returns (the I/O thread stays idle) and
 * only its callback waits for the next pump, so nothing the game can see depends on the time the read took. */
void fzgx_dvd_set_deterministic(int on);

/* Called with the full disc path ("/a/b.bin") of every file the game opens, on the opening
 * thread; NULL removes it. Scripted input waits on these (pad_script.h). */
void fzgx_dvd_set_open_hook(void (*hook)(const char *path));

/* Called on the calling thread at the start of every read (sync or async), before anything is
 * queued; NULL removes it. The launcher decodes the GX FIFO there: display lists the game called are
 * read when the FIFO is decoded, so they must be decoded before a read overwrites the memory they
 * live in. */
void fzgx_dvd_set_read_hook(void (*hook)(void));

/* Number of files whose little-endian copy (le/) replaces the disc's, for the log. */
int fzgx_dvd_le_count(void);

#endif
