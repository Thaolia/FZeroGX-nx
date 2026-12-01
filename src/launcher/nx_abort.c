/* libnx's diagAbortWithResult is weak. The release deko3d library reports every error through
 * it (error 2359-<DkResult>) without logging anything: log the result and the frame-record
 * chain first, as ELF offsets from the image start, then break as libnx would. */
#include <stdint.h>

#include <switch.h>

#include "log.h"
#include "nx_abort.h"

extern char _start[]; /* the image start, relocated (__start__ is an absolute 0 under PIE) */

/* Not inlined: frame 0 is then this function's caller. */
__attribute__((noinline)) void fzgx_log_frame_chain(void)
{
    const uintptr_t *fp = __builtin_frame_address(0);
    for (int i = 0; i < 24 && fp; i++) {
        uintptr_t lr = fp[1];
        if (!lr) break;
        fzgx_log("  frame %2d: elf+0x%lx", i, (unsigned long)(lr - (uintptr_t)_start));
        fp = (const uintptr_t *)fp[0];
    }
}

void NX_NORETURN diagAbortWithResult(Result res)
{
    fzgx_log("ABORT result 0x%x (module %u, description %u)", res, R_MODULE(res), R_DESCRIPTION(res));
    fzgx_log_frame_chain();
    fzgx_log_close();
    svcBreak(BreakReason_Panic, (uintptr_t)&res, sizeof res);
    for (;;) svcSleepThread(1000000000LL);
}

/* CPU exceptions (a data abort at an unmapped address, a misaligned PC...): libnx runs this on its
 * own stack instead of letting the system end the process silently. Log the cause, the faulting
 * address, PC, LR and the frame-record chain as ELF offsets (resolve them with addr2line on
 * fzerogx*.elf), then break as an abort does. __nx_exception_ignoredebug keeps the handler when a
 * debugger is attached (Ryujinx's GDB stub included). */
u8 __nx_exception_stack[0x8000] __attribute__((aligned(16)));
u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);
u32 __nx_exception_ignoredebug = 1;

static unsigned long elf_offset(uintptr_t a)
{
    return (unsigned long)(a - (uintptr_t)_start);
}

void __libnx_exception_handler(ThreadExceptionDump *ctx)
{
    fzgx_log("CRASH exception 0x%x: far 0x%lx, pc elf+0x%lx, lr elf+0x%lx, sp 0x%lx, esr 0x%x",
             ctx->error_desc, (unsigned long)ctx->far.x, elf_offset(ctx->pc.x), elf_offset(ctx->lr.x),
             (unsigned long)ctx->sp.x, ctx->esr);
    for (int i = 0; i < 29; i += 4)
        fzgx_log("  x%-2d %016lx %016lx %016lx %016lx", i, (unsigned long)ctx->cpu_gprs[i].x,
                 (unsigned long)ctx->cpu_gprs[i + 1 < 29 ? i + 1 : i].x,
                 (unsigned long)ctx->cpu_gprs[i + 2 < 29 ? i + 2 : i].x,
                 (unsigned long)ctx->cpu_gprs[i + 3 < 29 ? i + 3 : i].x);
    const uintptr_t *fp = (const uintptr_t *)ctx->fp.x;
    for (int i = 0; i < 24 && fp && ((uintptr_t)fp & 7) == 0; i++) {
        uintptr_t lr = fp[1];
        if (!lr) break;
        fzgx_log("  frame %2d: elf+0x%lx", i, elf_offset(lr));
        fp = (const uintptr_t *)fp[0];
    }
    fzgx_log_close();
    svcBreak(BreakReason_Panic, 0, 0);
    for (;;) svcSleepThread(1000000000LL);
}
