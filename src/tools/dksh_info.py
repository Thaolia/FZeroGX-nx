#!/usr/bin/env python3
"""Print the program headers of deko3d shader modules (.dksh) and check their scratch memory.

deko3d checks a compute shader's per-warp scratch against the queue's, never a graphics
shader's: one that needs more silently overruns it. --max-scratch fails the build instead.
"""
import argparse
import struct
import sys

MAGIC = 0x48534B44  # "DKSH"
STAGES = {0: "vertex", 1: "fragment", 2: "geometry", 3: "tess_ctrl", 4: "tess_eval", 5: "compute"}


def programs(data):
    if len(data) < 24:
        raise ValueError("too short for a DKSH header")
    magic, header_sz, control_sz, code_sz, programs_off, count = struct.unpack_from("<6I", data, 0)
    if magic != MAGIC:
        raise ValueError("bad magic 0x%08X" % magic)
    if programs_off + count * 24 > len(data) or control_sz > len(data):
        raise ValueError("program table out of range")
    for i in range(count):
        kind, entry, gprs, cb1_off, cb1_sz, scratch = struct.unpack_from("<6I", data, programs_off + 24 * i)
        yield {"type": kind, "entry": entry, "gprs": gprs, "scratch": scratch, "code": code_sz}


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("files", nargs="+")
    ap.add_argument("--max-scratch", type=int, default=None, help="fail above this many bytes per warp")
    args = ap.parse_args()
    ok = True
    for path in args.files:
        with open(path, "rb") as f:
            data = f.read()
        try:
            progs = list(programs(data))
        except ValueError as e:
            print("%s: %s" % (path, e), file=sys.stderr)
            ok = False
            continue
        for p in progs:
            print("%s: %s, %d GPRs, %d bytes of scratch per warp, %d bytes of code"
                  % (path, STAGES.get(p["type"], p["type"]), p["gprs"], p["scratch"], p["code"]))
            if args.max_scratch is not None and p["scratch"] > args.max_scratch:
                print("%s: scratch %d > %d" % (path, p["scratch"], args.max_scratch), file=sys.stderr)
                ok = False
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
