/*
 * Detector for the callers that hand sprite.c's packet buffer (lbl_1_bss_4E6D0) a FontDrawPacket whose last 16 bytes
 * were never set. In the fifteenth console against Ryujinx run (net sum slice 646, tick 1950) the first four packets
 * of the buffer hold, at +0x58 (vertex_callback), a 32-bit value with a zero high half, and at +0x60 an address in
 * the middle of a function, like a return address left on a stack. fn_1_4FC50 and fn_1_4F734 copy the whole 0x68
 * bytes of the caller's packet.
 *
 * Every call of fn_1_4FC50 (packet, format, width, height, pixels) and fn_1_4F734 (packet) from another object goes
 * through these wrappers (-Wl,--wrap in game-nro). In the deterministic mode, a packet whose vertex_callback is neither
 * 0 nor an address in the image is logged once for each caller: the tick, the caller's ELF offset, the 16 bytes at
 * +0x58, flags, z, format and size, then the frame chain (WATCH_CALLERS callers at most). The real function always
 * runs. Cause not known.
 */
#include <stdint.h>
#include <string.h>

#include "../launcher/game_state.h"
#include "../launcher/log.h"
#include "../launcher/nx_abort.h"

#define WATCH_CALLERS 32

int __real_fn_1_4FC50(const void *packet, uint32_t format, uint16_t width, uint16_t height, void *pixels);
int __real_fn_1_4F734(void *packet);
extern char _start[];
extern char __end__[];

static uintptr_t g_seen[WATCH_CALLERS];
static unsigned g_count;

static void watch(const char *fn, const unsigned char *packet, void *ret)
{
    if (!packet || !fzgx_game_net_sum_on() || g_count >= WATCH_CALLERS) return;
    uint64_t callback, tail;
    memcpy(&callback, packet + 0x58, sizeof callback);
    memcpy(&tail, packet + 0x60, sizeof tail);
    if (callback == 0 || (callback >= (uintptr_t)_start && callback < (uintptr_t)__end__)) return;
    const uintptr_t caller = (uintptr_t)ret - (uintptr_t)_start;
    for (unsigned k = 0; k < g_count; k++)
        if (g_seen[k] == caller) return;
    g_seen[g_count++] = caller;
    uint32_t flags, format;
    uint16_t width, height;
    float z;
    memcpy(&z, packet + 0x0c, sizeof z);
    memcpy(&flags, packet + 0x30, sizeof flags);
    memcpy(&format, packet + 0x40, sizeof format);
    memcpy(&width, packet + 0x44, sizeof width);
    memcpy(&height, packet + 0x46, sizeof height);
    fzgx_log("packet watch: tick %u %s caller elf+0x%lx, +0x58 %016llx +0x60 %016llx, flags 0x%x z %.1f format %u %ux%u",
             (unsigned)fzgx_game_ticks(), fn, (unsigned long)caller, (unsigned long long)callback, (unsigned long long)tail,
             (unsigned)flags, (double)z, (unsigned)format, (unsigned)width, (unsigned)height);
    fzgx_log_frame_chain();
}

int __wrap_fn_1_4FC50(const void *packet, uint32_t format, uint16_t width, uint16_t height, void *pixels)
{
    watch("fn_1_4FC50", packet, __builtin_return_address(0));
    return __real_fn_1_4FC50(packet, format, width, height, pixels);
}

int __wrap_fn_1_4F734(void *packet)
{
    watch("fn_1_4F734", packet, __builtin_return_address(0));
    return __real_fn_1_4F734(packet);
}
