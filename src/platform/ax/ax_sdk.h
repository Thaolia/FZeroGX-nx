/* SDK declarations of the AX, MIX, AXFX and AI libraries beyond what the decomp's own headers
 * declare (dolphin/ax.h, mix.h and axfx.h: the parameter blocks, AXVPB in the retail 32-bit
 * layout, the callbacks and the entry points the game calls by name). The game calls most of the
 * others by address (fn_800xxxxx); the macros give those symbols their SDK names.
 *
 * AXVPB keeps the retail layout on every target: the game reads the user context at 0x14
 * (sasnd_ctrl.c's voice-drop callback) and the play state at 0x146 (sasnd_core.c) by offset. Its
 * pointer words are 32 bits outside MWCC; the port keeps its own voice lists and callbacks. */
#ifndef FZGX_AX_SDK_H
#define FZGX_AX_SDK_H

#include <types.h>

#include <dolphin/ax.h>
#include <dolphin/axfx.h>
#include <dolphin/mix.h>

#define AX_MAX_VOICES 64
#define AX_PRIORITY_STACKS 32
#define AX_SAMPLE_RATE 32000
#define AX_FRAME_SAMPLES 160   /* 5 ms at 32 kHz */

enum { AX_PB_STATE_STOP = 0, AX_PB_STATE_RUN = 1 };
enum { AX_PB_TYPE_NORMAL = 0, AX_PB_TYPE_STREAM = 1 };
enum { AX_PB_FORMAT_ADPCM = 0x00, AX_PB_FORMAT_PCM16 = 0x0A, AX_PB_FORMAT_PCM8 = 0x19 };
enum { AX_PB_SRCSEL_POLYPHASE = 0, AX_PB_SRCSEL_LINEAR = 1, AX_PB_SRCSEL_NONE = 2 };
enum { AX_SRC_TYPE_NONE = 0, AX_SRC_TYPE_LINEAR = 1, AX_SRC_TYPE_4TAP_8K = 2, AX_SRC_TYPE_4TAP_12K = 3,
       AX_SRC_TYPE_4TAP_16K = 4 };

_Static_assert(__builtin_offsetof(AXVPB, userContext) == 0x14, "AXVPB layout");
_Static_assert(__builtin_offsetof(AXVPB, index) == 0x18, "AXVPB layout");
_Static_assert(__builtin_offsetof(AXVPB, pb) == 0x138, "AXVPB layout");
_Static_assert(__builtin_offsetof(AXVPB, pb.state) == 0x146, "AXVPB layout");
_Static_assert(__builtin_offsetof(AXVPB, pb.addr) == 0x1A6, "AXVPB layout");
_Static_assert(__builtin_offsetof(AXVPB, pb.adpcm) == 0x1B6, "AXVPB layout");
_Static_assert(__builtin_offsetof(AXVPB, pb.src) == 0x1DE, "AXVPB layout");
_Static_assert(__builtin_offsetof(AXVPB, pb.adpcmLoop) == 0x1EC, "AXVPB layout");

/* What an aux callback receives: the bus's three channels of one frame, processed in place. */
typedef struct AXFX_BUFFERUPDATE { s32 *left, *right, *surround; } AXFX_BUFFERUPDATE;

/* --- AX ---------------------------------------------------------------------------------- */
#define AXInit fn_80020778
#define AXQuit fn_800207B4
#define AXFreeVoice fn_80020ABC
#define AXAcquireVoice fn_80020B3C
#define AXSetVoicePriority fn_80020CB0
#define AXSetMode fn_80021914
#define AXGetMode fn_80021928
#define AXSetVoiceSrcType fn_800230A4
#define AXSetVoiceState fn_80023168
#define AXSetVoiceItdOn fn_800231C4
#define AXSetVoiceItdTarget fn_80023228
#define AXSetVoiceAddr fn_80023284
#define AXSetVoiceAdpcm fn_80023394
#define AXSetVoiceSrc fn_80023438
#define AXSetVoiceSrcRatio fn_800234D0
#define AXSetVoiceAdpcmLoop fn_80023568
#define AXGetProfile fn_80023638

void AXInit(void);
void AXQuit(void);
AXVPB *AXAcquireVoice(u32 priority, AXVoiceCallback callback, u32 userContext);
void AXFreeVoice(AXVPB *voice);
void AXSetVoicePriority(AXVPB *voice, u32 priority);
void AXSetMode(u32 mode);
u32 AXGetMode(void);
void AXSetVoiceSrcType(AXVPB *voice, u32 type);
void AXSetVoiceState(AXVPB *voice, u16 state);
void AXSetVoiceItdOn(AXVPB *voice);
void AXSetVoiceItdTarget(AXVPB *voice, u16 lShift, u16 rShift);
void AXSetVoiceAddr(AXVPB *voice, const AXPBADDR *addr);
void AXSetVoiceAdpcm(AXVPB *voice, const AXPBADPCM *adpcm);
void AXSetVoiceSrc(AXVPB *voice, const AXPBSRC *src);
void AXSetVoiceSrcRatio(AXVPB *voice, f32 ratio);
void AXSetVoiceAdpcmLoop(AXVPB *voice, const AXPBADPCMLOOP *loop);
u32 AXGetProfile(void);
/* Called by sound.c after AXInit; clears SDK-private flags the port does not have. */
void fn_80020724(void);

/* --- MIX --------------------------------------------------------------------------------- */
enum { MIX_MODE_AUXA_PREFADER = 1, MIX_MODE_AUXB_PREFADER = 2, MIX_MODE_MUTE = 4 };

#define MIXSetInput fn_80026D90
#define MIXGetInput fn_80026DB8
#define MIXAuxAPostFader fn_80026DD4
#define MIXAuxAPreFader fn_80026E04
#define MIXSetAuxA fn_80026E2C
#define MIXAuxBPostFader fn_80026E54
#define MIXAuxBPreFader fn_80026E84
#define MIXSetAuxB fn_80026EAC
#define MIXSetSPan fn_80026F4C
#define MIXSetFader fn_80026FB8

/* Levels are in tenths of a dB (0 = unity, -904 = silence, +60 at most); pan and span 0-127
 * (pan 0 left, 64 centre; span 127 front, 0 rear). */
void MIXSetInput(AXVPB *voice, s32 input);
s32 MIXGetInput(AXVPB *voice);
void MIXAuxAPostFader(AXVPB *voice);
void MIXAuxAPreFader(AXVPB *voice);
void MIXSetAuxA(AXVPB *voice, s32 auxA);
void MIXAuxBPostFader(AXVPB *voice);
void MIXAuxBPreFader(AXVPB *voice);
void MIXSetAuxB(AXVPB *voice, s32 auxB);
void MIXSetSPan(AXVPB *voice, s32 span);
void MIXSetFader(AXVPB *voice, s32 fader);

/* --- AXFX -------------------------------------------------------------------------------- */
#define AXFXReverbHiInit fn_80024308
#define AXFXReverbHiShutdown fn_80024378
#define AXFXReverbHiCallback fn_800243C4
#define AXFXReverbStdInit fn_80024D84
#define AXFXReverbStdShutdown fn_80024DF0
#define AXFXReverbStdCallback fn_80024E3C
#define AXFXChorusInit fn_800251F0
#define AXFXChorusShutdown fn_800253F0
#define AXFXChorusCallback fn_80025504
#define AXFXDelayCallback fn_80025854
#define AXFXDelayInit fn_80025C28
#define AXFXDelayShutdown fn_80025C70

s32 AXFXReverbHiInit(void *reverb);
s32 AXFXReverbHiShutdown(void *reverb);
void AXFXReverbHiCallback(void *data, void *context);
s32 AXFXReverbStdInit(void *reverb);
s32 AXFXReverbStdShutdown(void *reverb);
void AXFXReverbStdCallback(void *data, void *context);
s32 AXFXChorusInit(void *chorus);
s32 AXFXChorusShutdown(void *chorus);
void AXFXChorusCallback(void *data, void *context);
s32 AXFXDelayInit(void *delay);
s32 AXFXDelayShutdown(void *delay);
void AXFXDelayCallback(void *data, void *context);

/* --- AI ---------------------------------------------------------------------------------- */
void AIInit(u8 *stack);

#endif
