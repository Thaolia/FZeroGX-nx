/*
 * Guard for TEV stage counts above 8: 438 shader keys with 16 stages came from one console run of a
 * transient build (2026-12-05), in 2D scenes, and never again (the next run, same scenes: none). No game
 * path should ask for more than a handful.
 *
 * Every call of fn_80073678 (avdisp's cached GXSetNumTevStages, the only caller with a run-time count:
 * avdisp_mat.c fn_80075908 passes its stage counter) from another object goes through a wrapper
 * (-Wl,--wrap in game-nro). A count above 8 is logged with the state that can add stages (the
 * multiply and add colour flags, the material hook) and the frame chain, which names the material
 * routine and the draw that called it. The first events are logged one by one, then every 1000th.
 * The real function always runs.
 */
#include <stdint.h>

#include "../launcher/log.h"
#include "../launcher/nx_abort.h"

typedef uint32_t u32;

void __real_fn_80073678(u32 n);

/* avdisp's colour multiply and add flags and its material hook (src/dol/av/avdisp_mtx.c). */
extern int32_t lbl_801A6D84;
extern int32_t lbl_801A6D88[2];
extern uintptr_t lbl_801A6D40;

#define LOGGED_EVENTS 24
#define THEN_EVERY 1000

static unsigned g_calls, g_big, g_max;

void __wrap_fn_80073678(u32 n)
{
    unsigned count = n & 0xFF;
    g_calls++;
    if (count > 8) {
        g_big++;
        if (count > g_max) g_max = count;
        if (g_big <= LOGGED_EVENTS || g_big % THEN_EVERY == 0) {
            fzgx_log("tev stages: %u (call %u of the stage setter, %u above 8, largest %u); multiply %d add %d hook %#lx",
                     count, g_calls, g_big, g_max, (int)lbl_801A6D88[0], (int)lbl_801A6D84, (unsigned long)lbl_801A6D40);
            fzgx_log_frame_chain();
        }
    }
    __real_fn_80073678(n);
}
