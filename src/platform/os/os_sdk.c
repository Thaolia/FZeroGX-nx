/*
 * The rest of the SDK's OS, PPC and cache functions the game links, where the console's hardware
 * has nothing to do on the Switch.
 *
 * Interrupts: on the console, an interrupt handler runs on the CPU that runs the game, so
 * OSDisableInterrupts keeps it out of a critical section. Here the only "interrupt" that runs
 * game code is the audio frame callback, on the audio thread (ax.c calls fzgx_os_irq_enter/leave
 * around it). Disabling interrupts on a game thread waits for a running callback to finish and
 * keeps the next one out until restored; inside the callback, interrupts are already disabled.
 * Game threads never wait for each other here: the scheduler (os_thread.c) already runs one at
 * a time, and a thread that hands the CPU over with interrupts disabled only delays the audio.
 *
 * Caches: the Switch's caches are coherent between cores and nothing DMA-reads the game's memory
 * behind them, so the data cache calls are fences. The locked cache is plain memory
 * (fzgx_platform_locked_cache): its DMA is a copy.
 */
#include <pthread.h>
#include <stdbool.h>
#include <string.h>

#include "fzgx_platform.h"
#include "os_port.h"

#include <dolphin/base/PPCArch.h>
#include <dolphin/os.h>
#include <dolphin/os/OSCache.h>
#include <dolphin/os/OSContext.h>
#include <dolphin/os/OSInterrupt.h>
#include <dolphin/os/OSReset.h>

void OSReport(const char *msg, ...);

/* Declared by the game's own sources only. */
void DCStoreRange(void *addr, u32 nBytes);
u32 LCEnable(void);
u32 LCStoreBlocks(void *dest, void *src, u32 nBlocks);
u32 LCQueueWait(u32 len);
__OSInterruptHandler __OSSetInterruptHandler(__OSInterrupt interrupt, __OSInterruptHandler handler);
OSInterruptMask __OSMaskInterrupts(OSInterruptMask global);
OSContext *fn_8000BE5C(void);
void OSInit(void);
void OSRegisterVersion(const char *id);
void OSRegisterResetFunction(OSResetFunctionInfo *info);
void OSGetSavedRegion(void **start, void **end);
u32 OSGetPhysicalMemSize(void);
u32 OSGetConsoleSimulatedMemSize(void);
u16 OSGetFontEncode(void);
u32 fn_8000CEBC(void *fontData, void *temp);
char *fn_8000D1F0(char *string, void *image, s32 pos, s32 stride, s32 *width);
s32 fn_8000F5F0(void);

#define MEM1_SIZE 0x01800000u /* 24 MiB */

/* --- interrupts ---------------------------------------------------------------------------- */

static pthread_mutex_t g_irq_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_irq_cond = PTHREAD_COND_INITIALIZER;
static int g_irq_off;          /* game threads with interrupts disabled */
static bool g_in_irq;          /* the audio callback is running */
static _Thread_local bool t_off, t_in_irq;
/* Timing, under g_irq_lock: game threads blocked in OSDisableInterrupts by a running audio callback,
 * and how long that callback (the audio frame: mixing and the game's AX callback) runs. */
static long long g_wait_ticks, g_cb_start, g_cb_ticks, g_cb_max;
static unsigned g_cb_n;

BOOL OSDisableInterrupts(void)
{
    if (t_in_irq || t_off) return FALSE;
    pthread_mutex_lock(&g_irq_lock);
    if (g_in_irq) {
        long long t0 = fzgx_platform_real_time_base();
        while (g_in_irq) pthread_cond_wait(&g_irq_cond, &g_irq_lock);
        g_wait_ticks += fzgx_platform_real_time_base() - t0;
    }
    g_irq_off++;
    t_off = true;
    pthread_mutex_unlock(&g_irq_lock);
    return TRUE;
}

BOOL OSEnableInterrupts(void)
{
    if (t_in_irq) return FALSE;
    if (!t_off) return TRUE;
    pthread_mutex_lock(&g_irq_lock);
    if (--g_irq_off == 0) pthread_cond_broadcast(&g_irq_cond);
    t_off = false;
    pthread_mutex_unlock(&g_irq_lock);
    return FALSE;
}

BOOL OSRestoreInterrupts(BOOL level)
{
    if (t_in_irq) return FALSE;
    BOOL was_on = !t_off;
    if (level && t_off) OSEnableInterrupts();
    else if (!level && !t_off) OSDisableInterrupts();
    return was_on;
}

void fzgx_os_irq_enter(void)
{
    pthread_mutex_lock(&g_irq_lock);
    /* The caller's own disabled interrupts do not hold its callback off: in the deterministic mode the audio
     * frame runs on a game thread. */
    while (g_irq_off > (t_off ? 1 : 0) || g_in_irq) pthread_cond_wait(&g_irq_cond, &g_irq_lock);
    g_in_irq = true;
    t_in_irq = true;
    g_cb_start = fzgx_platform_real_time_base();
    pthread_mutex_unlock(&g_irq_lock);
}

void fzgx_os_irq_leave(void)
{
    pthread_mutex_lock(&g_irq_lock);
    long long cb = fzgx_platform_real_time_base() - g_cb_start;
    g_cb_ticks += cb;
    if (cb > g_cb_max) g_cb_max = cb;
    g_cb_n++;
    g_in_irq = false;
    t_in_irq = false;
    pthread_cond_broadcast(&g_irq_cond);
    pthread_mutex_unlock(&g_irq_lock);
}

unsigned fzgx_os_take_irq_stats(double *wait_ms, double *cb_avg_ms, double *cb_max_ms)
{
    const double ms = 1000.0 / FZGX_TIME_BASE_HZ;
    pthread_mutex_lock(&g_irq_lock);
    unsigned n = g_cb_n;
    *wait_ms = (double)g_wait_ticks * ms;
    *cb_avg_ms = n ? (double)g_cb_ticks * ms / n : 0.0;
    *cb_max_ms = (double)g_cb_max * ms;
    g_wait_ticks = g_cb_ticks = g_cb_max = 0;
    g_cb_n = 0;
    pthread_mutex_unlock(&g_irq_lock);
    return n;
}

/* Handlers are recorded and never called: the port raises no hardware interrupt (the GX FIFO
 * watermarks and the PE token and finish interrupts are handled by gx_misc.c instead). */
static __OSInterruptHandler g_handlers[32];
static OSInterruptMask g_mask = 0xFFFFFFFFu;

__OSInterruptHandler __OSSetInterruptHandler(__OSInterrupt interrupt, __OSInterruptHandler handler)
{
    if (interrupt < 0 || interrupt >= 32) return NULL;
    FZGX_TRACE("__OSSetInterruptHandler(%d)", interrupt);
    __OSInterruptHandler old = g_handlers[interrupt];
    g_handlers[interrupt] = handler;
    return old;
}

OSInterruptMask __OSMaskInterrupts(OSInterruptMask global)
{
    OSInterruptMask old = g_mask;
    g_mask |= global;
    return old;
}

OSInterruptMask __OSUnmaskInterrupts(OSInterruptMask global)
{
    FZGX_TRACE("__OSUnmaskInterrupts(0x%x)", (unsigned)global);
    OSInterruptMask old = g_mask;
    g_mask &= ~global;
    return old;
}

/* Contexts: the floating-point state they save on the console is the host thread's own here. */
static OSContext g_context;

void OSClearContext(OSContext *context)
{
    (void)context;
}

void OSSetCurrentContext(OSContext *context)
{
    (void)context;
}

OSContext *fn_8000BE5C(void) /* OSGetCurrentContext */
{
    return &g_context;
}

/* --- caches -------------------------------------------------------------------------------- */

/* A sequentially consistent read-modify-write: a full barrier (and one ThreadSanitizer models,
 * unlike a bare fence). */
static int g_fence;
static void full_fence(void)
{
    __atomic_fetch_add(&g_fence, 0, __ATOMIC_SEQ_CST);
}

void DCInvalidateRange(void *addr, u32 nBytes)
{
    (void)addr;
    (void)nBytes;
    full_fence();
}

void DCFlushRange(void *addr, u32 nBytes)
{
    (void)addr;
    (void)nBytes;
    full_fence();
}

void DCFlushRangeNoSync(void *addr, u32 nBytes)
{
    (void)addr;
    (void)nBytes;
    full_fence();
}

void DCStoreRange(void *addr, u32 nBytes)
{
    (void)addr;
    (void)nBytes;
    full_fence();
}

u32 LCEnable(void)
{
    return 0;
}

/* The DMA length is in 32-byte blocks; 0 means 128, as in the hardware's 7-bit field. */
static size_t lc_bytes(u32 nBlocks)
{
    nBlocks &= 0x7Fu;
    return (size_t)(nBlocks ? nBlocks : 128u) * 32u;
}

void LCLoadBlocks(void *dest, void *src, u32 nBlocks)
{
    memmove(dest, src, lc_bytes(nBlocks));
}

u32 LCStoreBlocks(void *dest, void *src, u32 nBlocks)
{
    memmove(dest, src, lc_bytes(nBlocks));
    return 0;
}

/* The copies above are done when they return: nothing is ever queued. */
u32 LCQueueWait(u32 len)
{
    (void)len;
    return 0;
}

/* --- PowerPC special registers ------------------------------------------------------------- */

void PPCSync(void)
{
    full_fence();
}

/* HID2 as the game's start-up left it: paired singles, write gather and the locked cache on. */
u32 PPCMfhid2(void)
{
    return 0xF0000000u;
}

/* WPAR bit 0 says the write-gather pipe still holds data; the PAL GX code spins on it before each FIFO write. The port writes the FIFO
 * directly, so the pipe is always empty. */
u32 PPCMfwpar(void)
{
    return 0;
}

/* Performance monitor (THP's decoder timing): counters that never count. */
void PPCMtmmcr0(u32 newMmcr0) { (void)newMmcr0; }
void PPCMtmmcr1(u32 newMmcr1) { (void)newMmcr1; }
u32 PPCMfpmc1(void) { return 0; }
u32 PPCMfpmc2(void) { return 0; }
u32 PPCMfpmc3(void) { return 0; }
u32 PPCMfpmc4(void) { return 0; }

/* --- the rest of the OS -------------------------------------------------------------------- */

/* The launcher's glue (fzgx_game_run) did what OSInit does before the game's main ran. */
void OSInit(void)
{
    FZGX_TRACE_ONCE("OSInit");
}

void OSRegisterVersion(const char *id)
{
    OSReport("%s\n", id);
}

/* The port's reset ends the game: there is no hardware to quiesce first. */
void OSRegisterResetFunction(OSResetFunctionInfo *info)
{
    FZGX_TRACE("OSRegisterResetFunction(%p)", (void *)info);
    (void)info;
}

/* Nothing survives a restart (OSSetSaveRegion keeps nothing). */
void OSGetSavedRegion(void **start, void **end)
{
    *start = NULL;
    *end = NULL;
}

u32 OSGetPhysicalMemSize(void)
{
    return MEM1_SIZE;
}

u32 OSGetConsoleSimulatedMemSize(void)
{
    return MEM1_SIZE;
}

/* The IPL's font encoding: ANSI (the port builds the USA version). */
u16 OSGetFontEncode(void)
{
    return 0;
}

/* OSInitFont: the font is in the console's boot ROM, which the port does not have, so there is
 * none (0); the disc error screens that use it show no text. */
u32 fn_8000CEBC(void *fontData, void *temp)
{
    (void)fontData;
    (void)temp;
    OSReport("OSInitFont: no ROM font in the port\n");
    return 0;
}

/* OSGetFontTexture-like glyph copy: without a font, the glyph is left as it is and has no
 * width. Returns the next character (two bytes for a Shift-JIS lead byte). */
char *fn_8000D1F0(char *string, void *image, s32 pos, s32 stride, s32 *width)
{
    (void)image;
    (void)pos;
    (void)stride;
    if (width) *width = 0;
    if (!string || !*string) return string;
    return string + ((u8)*string >= 0x80 ? 2 : 1);
}

/* OSGetResetButtonState: the console's reset button is never pressed. */
s32 fn_8000F5F0(void)
{
    return 0;
}

/* The OS low memory, 0x80000000-0x800030FF on the console (the decomp's OS_LOWMEM, hw_regs.h):
 * the IPL's boot information. fzgx_os_init_low_memory fills what the IPL wrote; the words are
 * host-endian, as the game reads them as u32. */
u8 fzgx_platform_os_low_memory[0x3100] __attribute__((aligned(32)));

static void low_word(u32 offset, u32 value)
{
    memcpy(fzgx_platform_os_low_memory + offset, &value, sizeof value);
}

void fzgx_os_init_low_memory(const void *disk_id, u32 tv_mode)
{
    memset(fzgx_platform_os_low_memory, 0, sizeof fzgx_platform_os_low_memory);
    memcpy(fzgx_platform_os_low_memory, disk_id, 0x20); /* 0x00: the disc ID (boot.bin's first bytes) */
    low_word(0x20, 0x0D15EA5Eu);                         /* boot magic: booted from a disc */
    low_word(0x28, MEM1_SIZE);                           /* physical memory size */
    low_word(0xCC, tv_mode);
    low_word(0xF0, MEM1_SIZE);                           /* simulated memory size */
    low_word(0xF8, 162000000u);                          /* bus clock */
    low_word(0xFC, 486000000u);                          /* core clock */
}

/* A 0x8C000-byte buffer of the console's main .data (the decomp's dol/data/lbl_80095EC0.c,
 * whose initial bytes are an asset extracted from the disc): game_main.c draws it as a 640x480
 * CMPR texture, two modules reuse it as scratch memory. Never built from disc data: the
 * launcher's game_run.c copies its bytes from the user's main.dol at start. */
u8 lbl_80095EC0[0x8C000] __attribute__((aligned(32)));
