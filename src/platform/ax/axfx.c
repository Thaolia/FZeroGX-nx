/*
 * The SDK's AXFX effects for the port, not yet rendered: the API the sound engine drives
 * (sasnd_fx.c, sasnd_core.c) is in place and each effect returns silence on its aux bus. An effect
 * outputs only its wet signal, the dry one being on the main bus already: silence is the effect
 * turned off, where handing the send back unprocessed would add the dry signal a second time.
 * The effects allocate nothing, so the memory hooks are not needed.
 */
#include <string.h>

#include "ax_sdk.h"

static void silence(void *data)
{
    AXFX_BUFFERUPDATE *u = data;
    memset(u->left, 0, AX_FRAME_SAMPLES * sizeof *u->left);
    memset(u->right, 0, AX_FRAME_SAMPLES * sizeof *u->right);
    memset(u->surround, 0, AX_FRAME_SAMPLES * sizeof *u->surround);
}

#define AXFX_EFFECT(Init, Shutdown, Callback)                         \
    s32 Init(void *effect) { (void)effect; return 1; }                 \
    s32 Shutdown(void *effect) { (void)effect; return 1; }             \
    void Callback(void *data, void *context) { (void)context; silence(data); }

AXFX_EFFECT(AXFXReverbHiInit, AXFXReverbHiShutdown, AXFXReverbHiCallback)
AXFX_EFFECT(AXFXReverbStdInit, AXFXReverbStdShutdown, AXFXReverbStdCallback)
AXFX_EFFECT(AXFXChorusInit, AXFXChorusShutdown, AXFXChorusCallback)
AXFX_EFFECT(AXFXDelayInit, AXFXDelayShutdown, AXFXDelayCallback)

void AXFXSetHooks(AXFXAllocFunc alloc, AXFXFreeFunc free)
{
    (void)alloc;
    (void)free;
}
