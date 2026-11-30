#!/usr/bin/env python3
"""Rewrite the scheduling control words of a deko3d shader module (.dksh) the way Mesa issues.

uam (deko3d's offline compiler) dual-issues an ALU instruction with the next texture, IPA, MUFU,
branch or memory one (stall 0 and the yield bit); Mesa 20.1, which the console's GL driver uses,
never dual-issues. On the console that made whole warps compute a wrong colour once many warps
share an SM (BO-Zombies_switch, see .claude/rules/switch-homebrew.md). Each Maxwell control word
covers three instructions with 21 bits each: stall cycles (0-3), yield (4), write barrier (5-7),
read barrier (8-10; 7 means none), wait mask (11-16), reuse (17-20). The rewrite makes every
stall of 0 a stall of 1 with the yield bit cleared, and gives every instruction that sets a write
or read barrier a stall of at least 2. It only delays issue; instructions are untouched.

A graphics program's first control word sits 0x50 bytes after its entry point (its program
header comes first); a compute program has no header. The walk stops at the end of the code
section, or at the program's constant buffer if one is embedded there.
"""
import argparse
import struct
import sys

MAGIC = 0x48534B44  # "DKSH"
COMPUTE = 5
HEADER_SIZE = 0x50
GROUP = 32  # one control word and three instructions


def fix_entry(e):
    stall = e & 0xF
    yld = (e >> 4) & 1
    wr = (e >> 5) & 7
    rd = (e >> 8) & 7
    if stall == 0:
        stall = 1
        yld = 0
    if (wr != 7 or rd != 7) and stall < 2:
        stall = 2
    return (e & ~0x1F) | stall | (yld << 4)


def fix_control(word):
    out = word & ~((1 << 63) - 1)  # bit 63 is not part of the three entries
    for i in range(3):
        e = (word >> (21 * i)) & 0x1FFFFF
        out |= fix_entry(e) << (21 * i)
    return out


def rewrite(data):
    """Returns (new bytes, control words visited, control words changed)."""
    if len(data) < 24:
        raise ValueError("too short for a DKSH header")
    magic, header_sz, control_sz, code_sz, programs_off, count = struct.unpack_from("<6I", data, 0)
    if magic != MAGIC:
        raise ValueError("bad magic 0x%08X" % magic)
    if control_sz + code_sz > len(data) or programs_off + 24 * count > control_sz:
        raise ValueError("sections out of range")
    out = bytearray(data)
    visited = changed = 0
    for p in range(count):
        kind, entry, _gprs, cb1_off, cb1_sz, _scratch = struct.unpack_from("<6I", data, programs_off + 24 * p)
        start = entry + (0 if kind == COMPUTE else HEADER_SIZE)
        end = code_sz
        if cb1_sz and start < cb1_off < end:
            end = cb1_off
        pos = start
        while pos + GROUP <= end:
            off = control_sz + pos
            (word,) = struct.unpack_from("<Q", out, off)
            new = fix_control(word)
            visited += 1
            if new != word:
                struct.pack_into("<Q", out, off, new)
                changed += 1
            pos += GROUP
    return bytes(out), visited, changed


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("input")
    ap.add_argument("output")
    args = ap.parse_args()
    with open(args.input, "rb") as f:
        data = f.read()
    try:
        new, visited, changed = rewrite(data)
    except ValueError as e:
        print("%s: %s" % (args.input, e), file=sys.stderr)
        return 1
    with open(args.output, "wb") as f:
        f.write(new)
    print("%s: %d control words, %d rewritten" % (args.output, visited, changed))
    return 0


if __name__ == "__main__":
    sys.exit(main())
