/* SDK declarations of the AX, MIX, AXFX and AI libraries. The decomp has no header for them yet;
 * the game calls most of them by address (fn_800xxxxx), each caller with its own prototype
 * (docs/DECOMP_REQUESTS, AX entry). The macros give those symbols their SDK names.
 *
 * AXVPB keeps the retail 32-bit layout on every target: the game reads the user context at 0x14
 * (sasnd_ctrl.c's voice-drop callback) and the play state at 0x146 (sasnd_core.c) by offset. The
 * SDK's pointer words in it are not used by the port, which keeps its own voice lists. */
#ifndef FZGX_AX_SDK_H
#define FZGX_AX_SDK_H

#include <types.h>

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

typedef struct AXPBMIX {
    u16 vL, vDeltaL, vR, vDeltaR;
    u16 vAuxAL, vDeltaAuxAL, vAuxAR, vDeltaAuxAR;
    u16 vAuxBL, vDeltaAuxBL, vAuxBR, vDeltaAuxBR;
    u16 vAuxBS, vDeltaAuxBS, vS, vDeltaS;
    u16 vAuxAS, vDeltaAuxAS;
} AXPBMIX;

typedef struct AXPBITD { u16 flag, bufferHi, bufferLo, shiftL, shiftR, targetShiftL, targetShiftR; } AXPBITD;
typedef struct AXPBUPDATE { u16 updNum[5]; u16 dataHi, dataLo; } AXPBUPDATE;
typedef struct AXPBDPOP { s16 aL, aAuxAL, aAuxBL, aR, aAuxAR, aAuxBR, aS, aAuxAS, aAuxBS; } AXPBDPOP;
typedef struct AXPBVE { u16 currentVolume; s16 currentDelta; } AXPBVE;
typedef struct AXPBFIR { u16 numCoefs, coefsHi, coefsLo; } AXPBFIR;

typedef struct AXPBADDR {
    u16 loopFlag, format;
    u16 loopAddressHi, loopAddressLo;
    u16 endAddressHi, endAddressLo;
    u16 currentAddressHi, currentAddressLo;
} AXPBADDR;

typedef struct AXPBADPCM { u16 a[8][2]; u16 gain, pred_scale, yn1, yn2; } AXPBADPCM;
typedef struct AXPBSRC { u16 ratioHi, ratioLo, currentAddressFrac; u16 last_samples[4]; } AXPBSRC;
typedef struct AXPBADPCMLOOP { u16 loop_pred_scale, loop_yn1, loop_yn2; } AXPBADPCMLOOP;
typedef struct AXPBLPF { u16 on, yn1, a0, b0; } AXPBLPF;

typedef struct AXPB {
    u16 nextHi, nextLo, currHi, currLo;
    u16 srcSelect, coefSelect, mixerCtrl, state, type;
    AXPBMIX mix;
    AXPBITD itd;
    AXPBUPDATE update;
    AXPBDPOP dpop;
    AXPBVE ve;
    AXPBFIR fir;
    AXPBADDR addr;
    AXPBADPCM adpcm;
    AXPBSRC src;
    AXPBADPCMLOOP adpcmLoop;
    AXPBLPF lpf;
    u16 pad[25];
} AXPB;

typedef struct _AXVPB {
    u32 next, prev, next1;          /* SDK list links: unused, the port keeps its own lists */
    u32 priority;
    u32 callback;                   /* SDK slot, too narrow for a host pointer: unused */
    u32 userContext;
    u32 index;
    u32 sync, depop;
    u32 updateMS, updateCounter, updateTotal, updateWrite;
    u16 updateData[128];
    u32 itdBuffer;
    AXPB pb;
} AXVPB;

_Static_assert(__builtin_offsetof(AXVPB, userContext) == 0x14, "AXVPB layout");
_Static_assert(__builtin_offsetof(AXVPB, index) == 0x18, "AXVPB layout");
_Static_assert(__builtin_offsetof(AXVPB, pb) == 0x138, "AXVPB layout");
_Static_assert(__builtin_offsetof(AXVPB, pb.state) == 0x146, "AXVPB layout");
_Static_assert(__builtin_offsetof(AXVPB, pb.addr) == 0x1A6, "AXVPB layout");
_Static_assert(__builtin_offsetof(AXVPB, pb.adpcm) == 0x1B6, "AXVPB layout");
_Static_assert(__builtin_offsetof(AXVPB, pb.src) == 0x1DE, "AXVPB layout");
_Static_assert(__builtin_offsetof(AXVPB, pb.adpcmLoop) == 0x1EC, "AXVPB layout");

typedef void (*AXVoiceCallback)(void *voice);
typedef void (*AXUserCallback)(void);
typedef void (*AXAuxCallback)(void *data, void *context);

/* What an aux callback receives: the bus's three channels of one frame, processed in place. */
typedef struct AXFX_BUFFERUPDATE { s32 *left, *right, *surround; } AXFX_BUFFERUPDATE;

/* --- AX ---------------------------------------------------------------------------------- */
#define AXInit fn_80020778
#define AXQuit fn_800207B4
#define AXFreeVoice fn_80020ABC
#define AXAcquireVoice fn_80020B3C
#define AXSetVoicePriority fn_80020CB0
#define AXRegisterAuxACallback fn_800211E0
#define AXRegisterAuxBCallback fn_800211EC
#define AXSetMode fn_80021914
#define AXGetMode fn_80021928
#define AXRegisterCallback fn_80022014
#define AXSetVoiceSrcType fn_800230A4
#define AXSetVoiceState fn_80023168
#define AXSetVoiceItdOn fn_800231C4
#define AXSetVoiceItdTarget fn_80023228
#define AXSetVoiceAddr fn_80023284
#define AXSetVoiceAdpcm fn_80023394
#define AXSetVoiceSrc fn_80023438
#define AXSetVoiceSrcRatio fn_800234D0
#define AXSetVoiceAdpcmLoop fn_80023568
#define AXInitProfile fn_8002361C
#define AXGetProfile fn_80023638

void AXInit(void);
void AXQuit(void);
AXVPB *AXAcquireVoice(u32 priority, AXVoiceCallback callback, u32 userContext);
void AXFreeVoice(AXVPB *voice);
void AXSetVoicePriority(AXVPB *voice, u32 priority);
void AXRegisterCallback(AXUserCallback callback);
void AXRegisterAuxACallback(AXAuxCallback callback, void *context);
void AXRegisterAuxBCallback(AXAuxCallback callback, void *context);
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
void AXInitProfile(void *profile, u32 maxProfiles);
u32 AXGetProfile(void);
/* Called by sound.c after AXInit; clears SDK-private flags the port does not have. */
void fn_80020724(void);

/* --- MIX --------------------------------------------------------------------------------- */
enum { MIX_SOUND_MODE_MONO = 0, MIX_SOUND_MODE_STEREO = 1, MIX_SOUND_MODE_SURROUND = 2,
       MIX_SOUND_MODE_DPL2 = 3 };
enum { MIX_MODE_AUXA_PREFADER = 1, MIX_MODE_AUXB_PREFADER = 2, MIX_MODE_MUTE = 4 };

#define MIXInit fn_80025E18
#define MIXQuit fn_80025EE0
#define MIXSetSoundMode fn_80025EE4
#define MIXGetSoundMode fn_80025EEC
#define MIXInitChannel fn_80025EF4
#define MIXReleaseChannel fn_80026D70
#define MIXSetInput fn_80026D90
#define MIXGetInput fn_80026DB8
#define MIXAuxAPostFader fn_80026DD4
#define MIXAuxAPreFader fn_80026E04
#define MIXSetAuxA fn_80026E2C
#define MIXAuxBPostFader fn_80026E54
#define MIXAuxBPreFader fn_80026E84
#define MIXSetAuxB fn_80026EAC
#define MIXSetPan fn_80026EE0
#define MIXSetSPan fn_80026F4C
#define MIXSetFader fn_80026FB8
#define MIXUpdateSettings fn_80026FE0

/* Levels are in tenths of a dB (0 = unity, -904 = silence, +60 at most); pan and span 0-127
 * (pan 0 left, 64 centre; span 127 front, 0 rear). */
void MIXInit(void);
void MIXQuit(void);
void MIXSetSoundMode(u32 mode);
u32 MIXGetSoundMode(void);
void MIXInitChannel(AXVPB *voice, u32 mode, s32 input, s32 auxA, s32 auxB, s32 pan, s32 span, s32 fader);
void MIXReleaseChannel(AXVPB *voice);
void MIXSetInput(AXVPB *voice, s32 input);
s32 MIXGetInput(AXVPB *voice);
void MIXAuxAPostFader(AXVPB *voice);
void MIXAuxAPreFader(AXVPB *voice);
void MIXSetAuxA(AXVPB *voice, s32 auxA);
void MIXAuxBPostFader(AXVPB *voice);
void MIXAuxBPreFader(AXVPB *voice);
void MIXSetAuxB(AXVPB *voice, s32 auxB);
void MIXSetPan(AXVPB *voice, s32 pan);
void MIXSetSPan(AXVPB *voice, s32 span);
void MIXSetFader(AXVPB *voice, s32 fader);
void MIXUpdateSettings(void);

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
#define AXFXSetHooks fn_80025D50

typedef void *(*AXFXAllocFunc)(u32 size);
typedef void (*AXFXFreeFunc)(void *ptr);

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
void AXFXSetHooks(AXFXAllocFunc alloc, AXFXFreeFunc free);

/* --- AI ---------------------------------------------------------------------------------- */
void AIInit(u8 *stack);

#endif
