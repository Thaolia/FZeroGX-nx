#!/usr/bin/env python3
"""Report of the CPU sampling profiler (debug option cpu_profile, src/launcher/nx_cpuprof.c).

The log holds, every 10 s and for each of the game, decode and render threads, the number of samples and the most counted
(pc, lr) pairs as offsets from the image start. Give this tool the log and the fzerogx_game.elf of the SAME build (the log's
first line names the commit; the offsets are ELF addresses): it adds the windows up, names the function of each pc and of each lr
with the ELF's symbols, and prints for each thread the share of the samples by function (exclusive: where the pc is) and by
caller (the function of the lr), and with --lines the source line of the hottest pcs.

    cpuprof_report.py --elf build/nx/fzerogx_game.elf console.log [--thread game] [--top 25] [--lines 12] [--from T --to T]
"""
import argparse
import bisect
import collections
import re
import subprocess
import sys

LINE = re.compile(r"cpuprof (\w+): (\d+) pc elf\+0x([0-9a-f]+) lr elf\+0x([0-9a-f]+)(?: ra (?:elf\+0x([0-9a-f]+)|-))?(?: ra2 (?:elf\+0x([0-9a-f]+)|-))?")
HEAD = re.compile(r"cpuprof (\w+): (\d+) samples in (\d+) s \((\d+) not stored, (\d+) failed")
NM_LINE = re.compile(r"^([0-9a-f]+) (?:([0-9a-f]+) )?[tTwW] (\S.*)$")   # the size is missing for assembler stubs


STAMP = re.compile(r"^\[\s*([\d.]+)\]")


def parse_log(lines, lo=None, hi=None):
    """{thread: {"samples": n, "seconds": s, "lost": n, "failed": n, "pairs": Counter((pc, lr, ra, ra2))}} (ra and ra2 0 when the log has none)"""
    out = {}
    for line in lines:
        if lo is not None or hi is not None:   # only the windows reported between two log times (seconds, as in "[252147.251]")
            ts = STAMP.match(line)
            if not ts or (lo is not None and float(ts.group(1)) < lo) or (hi is not None and float(ts.group(1)) > hi):
                continue
        m = HEAD.search(line)
        if m:
            t = out.setdefault(m.group(1), {"samples": 0, "seconds": 0, "lost": 0, "failed": 0, "pairs": collections.Counter()})
            t["samples"] += int(m.group(2))
            t["seconds"] += int(m.group(3))
            t["lost"] += int(m.group(4))
            t["failed"] += int(m.group(5))
            continue
        m = LINE.search(line)
        if m:
            t = out.setdefault(m.group(1), {"samples": 0, "seconds": 0, "lost": 0, "failed": 0, "pairs": collections.Counter()})
            t["pairs"][(int(m.group(3), 16), int(m.group(4), 16), int(m.group(5) or "0", 16), int(m.group(6) or "0", 16))] += int(m.group(2))
    return out


class Symbols:
    """The text symbols of an ELF, from `nm -n -S`: name(address) gives the function holding it."""

    def __init__(self, nm_text):
        syms = []
        for line in nm_text.splitlines():
            m = NM_LINE.match(line.strip())
            if m:
                syms.append((int(m.group(1), 16), int(m.group(2) or "0", 16), m.group(3)))
        syms.sort()
        self.addr = [s[0] for s in syms]
        self.syms = syms

    def name(self, a):
        i = bisect.bisect_right(self.addr, a) - 1
        if i < 0:
            return "?"
        start, size, name = self.syms[i]
        if size == 0:   # assembler stubs (libnx's svc wrappers) have no size: they run up to the next symbol
            end = self.addr[i + 1] if i + 1 < len(self.addr) else start + 1
        else:
            end = start + size
        if a < end:
            return name
        return "~" + name   # past the symbol's size: the nearest one before it


def report(threads, syms, top, only=None):
    out = []
    for name, t in sorted(threads.items()):
        if only and name != only:
            continue
        kept = sum(t["pairs"].values())
        total = max(t["samples"], kept)   # the shares are of ALL the samples: the log keeps only the most counted tuples of a window
        out.append("== %s thread: %d samples in %d s (%d in the logged tuples = %.0f %%, the rest is spread over many small ones)" %
                   (name, t["samples"], t["seconds"], kept, 100.0 * kept / total))
        if not kept:
            continue
        self_by = collections.Counter()
        pair_by = collections.Counter()
        chain_by = collections.Counter()
        for (pc, lr, ra, ra2), n in t["pairs"].items():
            self_by[syms.name(pc)] += n
            pair_by[(syms.name(pc), syms.name(lr))] += n
            chain_by[(syms.name(pc), syms.name(lr), syms.name(ra) if ra else "-", syms.name(ra2) if ra2 else "-")] += n
        out.append("  by function (where the pc is):")
        for fn, n in self_by.most_common(top):
            out.append("    %5.1f %%  %6d  %s" % (100.0 * n / total, n, fn))
        out.append("  by function and its caller (the function of the lr):")
        for (fn, caller), n in pair_by.most_common(top):
            out.append("    %5.1f %%  %6d  %s  <- %s" % (100.0 * n / total, n, fn, caller))
        out.append("  by function and the call chain (lr, then the first two frame records; - when none):")
        for chain, n in chain_by.most_common(top):
            out.append("    %5.1f %%  %6d  %s" % (100.0 * n / total, n, "  <- ".join(chain)))
    return "\n".join(out)


def hottest_lines(threads, elf, addr2line, count, only=None):
    out = []
    for name, t in sorted(threads.items()):
        if only and name != only:
            continue
        pcs = collections.Counter()
        for (pc, _, _, _), n in t["pairs"].items():
            pcs[pc] += n
        hot = pcs.most_common(count)
        if not hot:
            continue
        res = subprocess.run([addr2line, "-f", "-C", "-e", elf] + ["0x%x" % pc for pc, _ in hot], capture_output=True, text=True, check=True)
        rows = res.stdout.splitlines()
        out.append("== %s thread: hottest pcs" % name)
        total = max(t["samples"], sum(t["pairs"].values()))
        for i, (pc, n) in enumerate(hot):
            out.append("    %5.1f %%  elf+0x%x  %s  %s" % (100.0 * n / total, pc, rows[2 * i], rows[2 * i + 1]))
    return "\n".join(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--elf", required=True, help="fzerogx_game.elf of the build that wrote the log")
    ap.add_argument("--nm", default="aarch64-none-elf-nm")
    ap.add_argument("--addr2line", default="aarch64-none-elf-addr2line")
    ap.add_argument("--thread", choices=("game", "decode", "render"))
    ap.add_argument("--top", type=int, default=25)
    ap.add_argument("--from", dest="lo", type=float, help="first log time to count (a window is reported at its end)")
    ap.add_argument("--to", dest="hi", type=float, help="last log time to count")
    ap.add_argument("--lines", type=int, default=0, help="also the source lines of the N hottest pcs of each thread")
    ap.add_argument("logs", nargs="+")
    args = ap.parse_args()
    lines = []
    for path in args.logs:
        with open(path, errors="replace") as f:
            lines.extend(f)
    threads = parse_log(lines, args.lo, args.hi)
    if not threads:
        print("no cpuprof lines in the log (debug option cpu_profile off?)", file=sys.stderr)
        return 1
    nm = subprocess.run([args.nm, "-n", "-S", "-C", args.elf], capture_output=True, text=True, check=True).stdout
    print(report(threads, Symbols(nm), args.top, args.thread))
    if args.lines:
        print(hottest_lines(threads, args.elf, args.addr2line, args.lines, args.thread))
    return 0


if __name__ == "__main__":
    sys.exit(main())
