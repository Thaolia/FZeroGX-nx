#!/usr/bin/env python3
"""Write the assembly of a call tracer for `make trace-nro`: one __wrap_<name> per function
named on the command line. Linked with -Wl,--wrap=<name>, every call to <name> from another
object goes through its wrapper, which reports "trace: call <name>(x0, x1, x2)" (its first three
integer argument registers, in hex) through the boot trace
(fzgx_os_trace, os_core.c; the SD file trace_boot must be present) and then jumps to the real
function with every argument register (x0-x8, d0-d7) as it was.

This finds where the game stops on Ryujinx, which does not deliver guest CPU exceptions to the
app: the last traced call before the crash. Calls inside one object are not wrapped (the linker
only redirects references between objects).
"""
import re
import sys

HEADER = """\
    .section .rodata.fzgx_wrap_fmt,"a"
fzgx_wrap_fmt:
    .asciz "call %s(%#lx, %#lx, %#lx)"

.macro WRAP name
    .section .rodata.fzgx_wrap_name_\\name,"a"
1:  .asciz "\\name"
    .text
    .global __wrap_\\name
    .type __wrap_\\name, %function
    .p2align 2
__wrap_\\name:
    stp x29, x30, [sp, #-160]!
    mov x29, sp
    stp x0, x1, [sp, #16]
    stp x2, x3, [sp, #32]
    stp x4, x5, [sp, #48]
    stp x6, x7, [sp, #64]
    str x8, [sp, #80]
    stp d0, d1, [sp, #96]
    stp d2, d3, [sp, #112]
    stp d4, d5, [sp, #128]
    stp d6, d7, [sp, #144]
    mov x0, #0
    adrp x1, fzgx_wrap_fmt
    add x1, x1, :lo12:fzgx_wrap_fmt
    adrp x2, 1b
    add x2, x2, :lo12:1b
    ldr x3, [sp, #16]
    ldr x4, [sp, #24]
    ldr x5, [sp, #32]
    bl fzgx_os_trace
    ldp x0, x1, [sp, #16]
    ldp x2, x3, [sp, #32]
    ldp x4, x5, [sp, #48]
    ldp x6, x7, [sp, #64]
    ldr x8, [sp, #80]
    ldp d0, d1, [sp, #96]
    ldp d2, d3, [sp, #112]
    ldp d4, d5, [sp, #128]
    ldp d6, d7, [sp, #144]
    ldp x29, x30, [sp], #160
    b __real_\\name
.endm
"""


def main(argv):
    names = [n for a in argv for n in a.split()]
    bad = [n for n in names if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", n)]
    if bad or not names:
        print(f"usage: wrap_trace.py NAME...  (bad: {bad})" if bad else "usage: wrap_trace.py NAME...",
              file=sys.stderr)
        return 2
    sys.stdout.write(HEADER)
    for n in dict.fromkeys(names):
        sys.stdout.write(f"WRAP {n}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
