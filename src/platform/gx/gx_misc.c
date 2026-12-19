/*
 * GX's flush, synchronisation and pixel-engine functions (the decomp's GXMisc.c, whose waits
 * sleep until the GPU raises the PE token and finish interrupts). The port has no such
 * interrupts: its "GPU" for these purposes is the decoder (gx_game.c). With the decode thread
 * (the default) a token or a draw-done marker goes into the job queue after the bytes before it
 * and the decoder thread does the interrupt handlers' work (the PE token register, the draw-done
 * callback) when it reaches it, as the GP does on the console: the game waits for it only where
 * retail does (GXDrawDone, and its own spin on the done flag). A draw-sync callback is game code
 * that expects an interrupt handler's context, so while one is set a token waits for the decoder
 * and runs the handler on the game thread. With the SD file sync_decode the decoder runs
 * synchronously on the game thread at each flush, and a token or marker is reached when the flush
 * that follows it returns. The deko3d thread may still be drawing earlier frames: game memory a
 * frame reads at draw time (textures) is not guaranteed idle after GXDrawDone, which on the
 * console it is.
 *
 * The poke functions set up the CPU's direct access to the EFB and the peek functions read it;
 * the port's EFB lives on the GPU, so pokes change nothing and peeks read a cleared EFB (colour
 * 0, the far depth).
 */
#include <dolphin/gx.h>
#include <dolphin/gx/GXPriv.h>
#include <dolphin/os.h>
#include <dolphin/os/OSInterrupt.h>
#include <dolphin/types.h>

#include "gx_fifo.h"
#include "gx_game.h"
#include "os_port.h"

typedef void (*GXDrawSyncCallback)(u16 token);
typedef void (*GXDrawDoneCallback)(void);

/* The prototypes the game's sources declare; none of the decomp's headers carry them. */
void GXSetMisc(u32 op, u32 val);
void GXFlush(void);
void fn_80033E7C(void);
void fn_80033EB0(void);
void fn_8003401C(u16 token);
void GXSetDrawDone(void);
void GXDrawDone(void);
void GXPokeAlphaMode(u32 func, u32 threshold);
void GXPokeAlphaRead(u32 mode);
void GXPokeAlphaUpdate(u8 enable);
void GXPokeBlendMode(u32 type, u32 src, u32 dst, u32 op);
void GXPokeColorUpdate(u8 enable);
void GXPokeDstAlpha(GXBool enable, u8 alpha);
void GXPokeDither(u8 enable);
void GXPokeZMode(u32 enable, u32 func, u32 update);
u32 fn_8003432C(u32 x, u32 y, u32 *color);
u32 GXPeekZ(u32 x, u32 y, u32 *z);
GXDrawSyncCallback fn_80034378(GXDrawSyncCallback callback);
GXDrawDoneCallback fn_80034444(GXDrawDoneCallback callback);
void GXTokenInterruptHandler(s16 interrupt, OSContext *context);
void GXFinishInterruptHandler(s16 interrupt, OSContext *context);
void __GXPEInit(void);

void fn_8003458C(void); /* __GXSetDirtyState (the decomp's GXGeometry.c) */

extern uptr __peReg; /* GXInit points it at plain memory (gx_platform.c); the same type there, for LTO's sake */
#define PE_REGS ((volatile u16 *)__peReg)

#define PE_TOKEN 7 /* the PE register the token interrupt reads */

static GXDrawSyncCallback g_sync_cb;
static GXDrawDoneCallback g_done_cb;
static u16 g_token;

static void bp_write(u32 reg_and_value)
{
    fzgx_platform_gx_write_u8(0x61);
    fzgx_platform_gx_write_u32(reg_and_value);
}

/* 1: vertices per XF flush; 2: whether display lists save the GX state; 3: whether an abort
 * waits for an EFB copy (meaningless here, kept for GXGetMisc-style readers of GXData). */
void GXSetMisc(u32 op, u32 val)
{
    switch (op) {
    case 1:
        gx->vNum = (u16)val;
        gx->vNumNot = gx->vNum == 0;
        gx->bpSentNot = 1;
        if (gx->vNum) gx->dirtyState |= 8;
        break;
    case 2:
        gx->dlSaveContext = val != 0;
        break;
    case 3:
        gx->abtWaitPECopy = val != 0;
        break;
    default:
        break;
    }
}

void GXFlush(void)
{
    FZGX_TRACE_ONCE("GXFlush (first)");
    if (gx->dirtyState) fn_8003458C();
    fzgx_gx_game_flush();
}

/* __GXInitWriteGather's register set-up: the port's FIFO needs none. */
void fn_80033E7C(void)
{
}

/* GXAbortFrame: what the GPU has not run yet is dropped. */
void fn_80033EB0(void)
{
    fzgx_gx_game_abort();
}

/* GXSetDrawSync: the token goes into the stream as on the console, and is reached once the
 * decoder has decoded it. */
void fn_8003401C(u16 token)
{
    BOOL enabled = OSDisableInterrupts();
    bp_write(0x48000000u | token);
    bp_write(0x47000000u | token);
    g_token = token;
    if (fzgx_gx_game_deterministic()) {
        GXFlush();
        OSRestoreInterrupts(enabled);
        gx->bpSentNot = 0;
        GXTokenInterruptHandler(0x12, NULL);
        return;
    }
    if (fzgx_gx_game_async() && !g_sync_cb) {
        if (gx->dirtyState) fn_8003458C();
        fzgx_gx_game_flush_event(FZGX_GX_EV_TOKEN, token);
        OSRestoreInterrupts(enabled);
        gx->bpSentNot = 0;
        return;
    }
    GXFlush();
    fzgx_gx_game_drain();
    OSRestoreInterrupts(enabled);
    gx->bpSentNot = 0;
    GXTokenInterruptHandler(0x12, NULL);
}

void GXSetDrawDone(void)
{
    FZGX_TRACE_ONCE("GXSetDrawDone (first)");
    BOOL enabled = OSDisableInterrupts();
    bp_write(0x45000002u);
    if (fzgx_gx_game_async() && !fzgx_gx_game_deterministic()) {
        if (gx->dirtyState) fn_8003458C();
        fzgx_gx_game_flush_event(FZGX_GX_EV_DONE, 0);
        OSRestoreInterrupts(enabled);
        return;
    }
    GXFlush();
    OSRestoreInterrupts(enabled);
    GXFinishInterruptHandler(0x13, NULL);
}

void GXDrawDone(void)
{
    GXSetDrawDone();
    fzgx_gx_game_drain();
}

void GXPokeAlphaMode(u32 func, u32 threshold) { (void)func; (void)threshold; }
void GXPokeAlphaRead(u32 mode) { (void)mode; }
void GXPokeAlphaUpdate(u8 enable) { (void)enable; }
void GXPokeBlendMode(u32 type, u32 src, u32 dst, u32 op) { (void)type; (void)src; (void)dst; (void)op; }
void GXPokeColorUpdate(u8 enable) { (void)enable; }
void GXPokeDstAlpha(GXBool enable, u8 alpha) { (void)enable; (void)alpha; }
void GXPokeDither(u8 enable) { (void)enable; }
void GXPokeZMode(u32 enable, u32 func, u32 update) { (void)enable; (void)func; (void)update; }

/* GXPeekARGB. Both peeks return what retail returned: the EFB address they read (0 here). */
u32 fn_8003432C(u32 x, u32 y, u32 *color)
{
    (void)x;
    (void)y;
    *color = 0;
    return 0;
}

u32 GXPeekZ(u32 x, u32 y, u32 *z)
{
    (void)x;
    (void)y;
    *z = 0x00FFFFFFu;
    return 0;
}

/* GXSetDrawSyncCallback */
GXDrawSyncCallback fn_80034378(GXDrawSyncCallback callback)
{
    BOOL enabled = OSDisableInterrupts();
    GXDrawSyncCallback old = g_sync_cb;
    g_sync_cb = callback;
    OSRestoreInterrupts(enabled);
    return old;
}

/* GXSetDrawDoneCallback */
GXDrawDoneCallback fn_80034444(GXDrawDoneCallback callback)
{
    BOOL enabled = OSDisableInterrupts();
    GXDrawDoneCallback old = g_done_cb;
    g_done_cb = callback;
    OSRestoreInterrupts(enabled);
    return old;
}

/* What the console's PE token interrupt does: the token register, then the callback (with
 * interrupts disabled, as in a handler). */
void GXTokenInterruptHandler(s16 interrupt, OSContext *context)
{
    (void)interrupt;
    (void)context;
    PE_REGS[PE_TOKEN] = g_token;
    if (g_sync_cb) {
        BOOL enabled = OSDisableInterrupts();
        g_sync_cb(g_token);
        OSRestoreInterrupts(enabled);
    }
}

/* What the PE finish interrupt does for the game: the draw-done callback. */
void GXFinishInterruptHandler(s16 interrupt, OSContext *context)
{
    (void)interrupt;
    (void)context;
    if (g_done_cb) {
        BOOL enabled = OSDisableInterrupts();
        g_done_cb();
        OSRestoreInterrupts(enabled);
    }
}

/* On the decode thread, after the bytes that precede the token or the marker. The done callback the game
 * sets (avsystem.c) only stores a flag its loop spins on, so it runs here without the interrupt
 * bracket, which belongs to the game's threads. */
void fzgx_gx_misc_event(unsigned events, unsigned short token)
{
    if (events & FZGX_GX_EV_TOKEN) PE_REGS[PE_TOKEN] = token;
    if (events & FZGX_GX_EV_DONE) {
        GXDrawDoneCallback cb = g_done_cb;
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        if (cb) cb();
    }
}

void __GXPEInit(void)
{
    g_token = 0;
}
