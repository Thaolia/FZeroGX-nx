/* Port side of the OS layer: what the launcher/game glue sets up before the game's first OS
 * call. The SDK functions themselves are in os_core.c, with the decomp's prototypes. */
#ifndef FZGX_OS_PORT_H
#define FZGX_OS_PORT_H

#include <stddef.h>

/* The memory the game's arena functions hand out (the GameCube's MEM1 arena: OSInit set it to
 * the free part of 24 MiB), and the local wall-clock time at start, in seconds since
 * 2000-01-01 00:00 (the GameCube's epoch; its IPL set the time base from the RTC). */
void fzgx_os_init(void *arena, size_t size, long long local_seconds_since_2000);

/* Where OSReport text goes (default: stderr). One call per OSReport, text without a final
 * newline guarantee. */
void fzgx_os_set_report(void (*report)(const char *text));

/* Called by OSPanic after reporting, and by OSResetSystem; must not return (default: abort,
 * and exit for a reset). */
void fzgx_os_set_exit(void (*panic)(void), void (*reset)(int reset, unsigned int code));

/* Boot trace, for bring-up: when on, the platform layer reports through OSReport ("trace: ...")
 * the first call of its SDK entry points and every file the game opens, so the last line before a
 * crash says how far the game got. Off by default. */
void fzgx_os_set_trace(int on);
void fzgx_os_trace(int *seen, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#define FZGX_TRACE(...) fzgx_os_trace(NULL, __VA_ARGS__)
#define FZGX_TRACE_ONCE(...)                       \
    do {                                           \
        static int fzgx_seen_;                     \
        fzgx_os_trace(&fzgx_seen_, __VA_ARGS__);   \
    } while (0)

/* Video mode the launcher chose, read back through OSGetProgressiveMode (1 = progressive). */
void fzgx_os_set_progressive(unsigned int mode);
/* The console's EuRGB60 flag as it stands at boot (the SDK keeps it in the SRAM; OSGetEuRgb60Mode / OSSetEuRgb60Mode read and
 * write it): 1 when the launcher runs a PAL disc at 60 Hz. */
void fzgx_os_set_eurgb60(unsigned int mode);

/* Threads (os_thread.c). The calling host thread becomes the game's default thread
 * (priority 16) and holds the CPU. Call once, before the game's first OS call. */
void fzgx_os_thread_init(void);
/* Host threads started so far for game threads (they are reused: this stays small). For tests and logs. */
int fzgx_os_thread_workers(void);
/* At the game's end, from the main thread: ends every game thread and joins the pooled host threads. A host thread
 * left behind keeps its stack lent out of the process heap, which the next NRO of the same hbloader process then
 * faults on. Returns how many host threads are still running after timeout_ms (0: all joined). */
int fzgx_os_thread_shutdown(unsigned timeout_ms);

/* Around a host wait in the platform layer (vsync, DVD transfer...): the CPU goes to the best
 * ready game thread meanwhile, and comes back by priority once the wait is over. */
void fzgx_os_block_begin(void);
void fzgx_os_block_end(void);

/* The deterministic mode (os_thread.c): the two calls above do nothing (a thread keeps the CPU through a host
 * wait) and fzgx_os_retrace_wait makes the retrace one event for every game thread: pace, the host's wait,
 * runs once all of them wait, then they run again by priority. Without the mode it only calls pace. */
void fzgx_os_set_deterministic(int on);
void fzgx_os_retrace_wait(void (*pace)(void));
/* Nonzero on the game's main thread (the one that called fzgx_os_thread_init). */
int fzgx_os_is_main_thread(void);

/* Fills the OS low memory (os_sdk.c) as the console's IPL did before the game: disk_id is the
 * disc's first 0x20 bytes, tv_mode the VI_* format the game sees as __OSTVMode. */
void fzgx_os_init_low_memory(const void *disk_id, unsigned int tv_mode);

/* Around a game callback the platform layer runs on another host thread as the console ran it
 * from an interrupt (the audio frame callback): waits until no game thread has interrupts
 * disabled and keeps them out until leave (os_sdk.c). */
void fzgx_os_irq_enter(void);
void fzgx_os_irq_leave(void);

/* Since the last call: audio callbacks run (returned), their average and worst duration in ms, and the
 * total time game threads waited in OSDisableInterrupts for one to finish. The counters restart. */
unsigned fzgx_os_take_irq_stats(double *wait_ms, double *cb_avg_ms, double *cb_max_ms);

/* REL modules (os_module.c). Every module of the game is linked into the executable; the
 * build registers each one with its REL id (main_rel 1, customize 3, option 4, movie 5,
 * story 7, title 8, car_colchg 9, sel 10, movie_module 12, replay 13, pilotpoint 14,
 * winning 15, profile 16, interview 17, sample 18) and its entry points. fzgx_module_fn,
 * FZGX_MODULE_PROLOG/EPILOG/UNRESOLVED and fzgx_platform_module_entry come from the decomp's
 * rel_module.h (request M-008). */
#include <rel_module.h>

typedef struct fzgx_module {
    unsigned int id;
    const char *name;
    fzgx_module_fn prolog;
    fzgx_module_fn epilog;
    fzgx_module_fn unresolved;
    /* The module's variables in the executable (the linker script game_archive.py writes keeps them
     * together), or NULL. Retail relinks every module but main_rel and the boot stub at each mode
     * entry: OSLink zeroes the bss and the .data is read again from the REL file. OSLink copies the
     * initialised data (data_begin..data_end) at the module's first link and puts it back at every
     * later one, and zeroes bss_begin..bss_end at each link and once at registration. */
    void *data_begin;
    void *data_end;
    void *bss_begin;
    void *bss_end;
} fzgx_module;

/* 0 on success; -1 for id 0, a full registry, or another module with the same id. */
int fzgx_os_register_module(const fzgx_module *module);

/* fzgx_platform_module_entry (rel_module.h) gives the entry point of a module image the game
 * linked with OSLink/OSLinkFixed, or NULL. */

#endif
