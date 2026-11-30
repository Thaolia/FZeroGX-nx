/* libnx's diagAbortWithResult is weak. The release deko3d library reports every error through
 * it (error 2359-<DkResult>) without logging anything: log the result and the frame-record
 * chain first, as ELF offsets from the image start, then break as libnx would. */
#include <stdint.h>

#include <switch.h>

#include "log.h"

extern char __start__[];

void NX_NORETURN diagAbortWithResult(Result res)
{
    fzgx_log("ABORT result 0x%x (module %u, description %u)", res, R_MODULE(res), R_DESCRIPTION(res));
    const uintptr_t *fp = __builtin_frame_address(0);
    for (int i = 0; i < 24 && fp; i++) {
        uintptr_t lr = fp[1];
        if (!lr) break;
        fzgx_log("  frame %2d: elf+0x%lx", i, (unsigned long)(lr - (uintptr_t)__start__));
        fp = (const uintptr_t *)fp[0];
    }
    fzgx_log_close();
    svcBreak(BreakReason_Panic, (uintptr_t)&res, sizeof res);
    for (;;) svcSleepThread(1000000000LL);
}
