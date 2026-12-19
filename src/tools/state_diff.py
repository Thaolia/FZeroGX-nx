#!/usr/bin/env python3
"""Compares two recordings of the determinism test (debug option state_hash, src/launcher/state_hash.c).

Each recording holds, every few game ticks, one hash per 4 KiB page of the game's arena and of the
program's variables. Two runs fed the same inputs should give the same hashes at the same tick; this
tool says at which tick they stop doing so, and which pages differ.

    state_diff.py state_hash.prev.bin state_hash.bin [--elf fzerogx.elf] [--game-lib libgame.a]

    state_diff.py --dumps state_dump.prev.bin state_dump.bin [--elf ...] [--game-lib ...]

The second form compares the whole memory of one tick, written by both runs (the SD file state_hash holds
"<interval> <tick>"), word by word: it tells a pointer the hash did not recognise from data that changed.

With --elf the pages of the program's variables are named by the symbols they hold; with --game-lib
(the archive of the game's objects) a page is counted as the game's when all its symbols are defined
there, as mixed when only some are, as the port's otherwise. Without them every such page is counted as "unclassified".
"""
import argparse
import bisect
import re
import struct
import subprocess
import sys

MAGIC = b"FZSH0001"
SAMPLE = b"SAMP"
DUMP_MAGIC = b"FZSD0001"
LTO_SUFFIX = re.compile(r"\.(lto_priv|constprop|isra|part|cold)\.?\d*")


class Recording:
    def __init__(self, page, regions, samples):
        self.page = page
        self.regions = regions  # [(name, bytes, file_addr)]
        self.samples = samples  # {tick: (retraces, frame, mode, total, [hashes of every region, in order])}

    def pages(self, r):
        return (self.regions[r][1] + self.page - 1) // self.page

    def first_page(self, r):
        return sum(self.pages(i) for i in range(r))


def parse(data):
    """A Recording from a file's bytes. A sample cut short by the end of the run is dropped."""
    if data[:8] != MAGIC:
        raise ValueError("not a state_hash recording (no FZSH0001 at the start)")
    page, nregions = struct.unpack_from("<II", data, 8)
    if page == 0 or not 1 <= nregions <= 16:
        raise ValueError("bad header")
    at = 16
    regions = []
    for _ in range(nregions):
        if at + 32 > len(data):
            raise ValueError("header cut short")
        name = data[at:at + 16].split(b"\0")[0].decode("ascii", "replace")
        size, addr = struct.unpack_from("<QQ", data, at + 16)
        regions.append((name, size, addr))
        at += 32
    rec = Recording(page, regions, {})
    total_pages = sum(rec.pages(r) for r in range(nregions))
    size = 24 + 4 * total_pages
    while at + size <= len(data):
        if data[at:at + 4] != SAMPLE:
            raise ValueError(f"no sample mark at offset {at}")
        tick, retraces, frame, mode, total = struct.unpack_from("<IIIiI", data, at + 4)
        hashes = struct.unpack_from(f"<{total_pages}I", data, at + 24)
        rec.samples[tick] = (retraces, frame, mode, total, hashes)
        at += size
    return rec


def diff_pages(a, b, tick):
    """Per region, the indices of the pages whose hashes differ at a tick both recordings have."""
    ha, hb = a.samples[tick][4], b.samples[tick][4]
    out = []
    for r in range(len(a.regions)):
        first, n = a.first_page(r), a.pages(r)
        out.append([i for i in range(n) if ha[first + i] != hb[first + i]])
    return out


def runs(pages):
    """Sorted page indices as (first, count) runs."""
    out = []
    for p in pages:
        if out and out[-1][0] + out[-1][1] == p:
            out[-1][1] += 1
        else:
            out.append([p, 1])
    return [(f, c) for f, c in out]


def parse_nm(text):
    """Sorted (address, size, name) of the symbols `nm -n -S` lists with an address; size 0 when nm gives none."""
    syms = []
    for line in text.splitlines():
        parts = line.split()
        try:
            if len(parts) == 4:
                syms.append((int(parts[0], 16), int(parts[1], 16), parts[3]))
            elif len(parts) == 3:
                syms.append((int(parts[0], 16), 0, parts[2]))
        except ValueError:
            continue
    syms.sort()
    return syms


def parse_names(text):
    """The names an archive defines (`nm --defined-only`), without the suffixes link-time optimisation adds."""
    names = set()
    for line in text.splitlines():
        parts = line.split()
        if len(parts) >= 2 and len(parts[-2]) == 1 and parts[-2] != "U" and not line.endswith(":"):
            names.add(LTO_SUFFIX.sub("", parts[-1]))
    return names


def symbols_in(syms, lo, hi, starts=None):
    """Names of the symbols that overlap [lo, hi). A symbol without a size runs to the next one.
    starts is the list of the symbols' addresses, for a caller that asks many times."""
    if starts is None:
        starts = [s[0] for s in syms]
    i = max(bisect.bisect_right(starts, lo) - 1, 0)
    out = []
    while i < len(syms) and syms[i][0] < hi:
        addr, size, name = syms[i]
        end = addr + size if size else (syms[i + 1][0] if i + 1 < len(syms) else addr + 1)
        if end > lo and name not in out:
            out.append(name)
        i += 1
    return out


class Classifier:
    """Says whose a page is. One per comparison: the answers are kept, the same pages come back at every tick."""

    def __init__(self, rec, syms, game):
        self.rec, self.syms, self.game = rec, syms, game
        self.starts = [s[0] for s in syms] if syms else []
        self.known = {}

    def page(self, r, page):
        """'game', 'port', 'mixed' (symbols of both: only a dump says whose words differ) or 'unclassified' for
        a page of region r, and the symbols it holds."""
        key = (r, page)
        if key not in self.known:
            self.known[key] = self.look(r, page)
        return self.known[key]

    def look(self, r, page):
        name, _, addr = self.rec.regions[r]
        if name == "arena":
            return "game", []
        if not self.syms:
            return "unclassified", []
        lo = addr + page * self.rec.page
        names = symbols_in(self.syms, lo, lo + self.rec.page, self.starts)
        if self.game is None:
            return "unclassified", names
        mine = [LTO_SUFFIX.sub("", n) in self.game for n in names]
        return ("game" if names and all(mine) else "mixed" if any(mine) else "port"), names


def report(a, b, syms=None, game=None, tick=None, limit=40):
    """The comparison as text lines, and whether the game's memory was the same in every common sample."""
    lines = []
    if a.page != b.page or a.regions != b.regions:
        return ["the two recordings do not describe the same memory (another build, or another arena):",
                f"  first:  page {a.page}, {a.regions}", f"  second: page {b.page}, {b.regions}"], False
    common = sorted(set(a.samples) & set(b.samples))
    lines.append(f"{len(a.samples)} and {len(b.samples)} samples, {len(common)} at the same tick")
    if not common:
        return lines + ["nothing to compare"], False
    cls = Classifier(a, syms, game)
    first_game = None
    detail = None
    for t in common:
        sa, sb = a.samples[t], b.samples[t]
        counts = {"arena": 0, "game": 0, "mixed": 0, "port": 0, "unclassified": 0}
        per_region = diff_pages(a, b, t)
        for r, pages in enumerate(per_region):
            for p in pages:
                kind, _ = cls.page(r, p)
                counts["arena" if a.regions[r][0] == "arena" else kind] += 1
        note = "" if sa[2] == sb[2] else f" (modes {sa[2]} and {sb[2]})"
        lines.append(f"tick {t}: mode {sa[2]}{note}, frames {sa[1]} and {sb[1]}, retraces {sa[0]} and {sb[0]}: "
                     f"arena {counts['arena']} pages differ, game variables {counts['game']}, "
                     f"mixed {counts['mixed']}, port variables {counts['port']}, unclassified {counts['unclassified']}")
        if first_game is None and (counts["arena"] or counts["game"]):
            first_game = t
        if (tick is None and first_game == t) or tick == t:
            detail = (t, per_region)
    if first_game is None:
        lines.append(f"the game's memory is the same in the {len(common)} common samples"
                     + ("" if game is not None else " (arena only: no --game-lib to tell the game's variables)"))
    else:
        lines.append(f"first difference in the game's memory: tick {first_game}")
    if detail:
        t, per_region = detail
        lines.append(f"pages that differ at tick {t}:")
        shown = 0
        for r, pages in enumerate(per_region):
            name = a.regions[r][0]
            for first, count in runs(pages):
                if shown >= limit:
                    break
                kinds, names = set(), []
                for p in range(first, first + count):
                    kind, n = cls.page(r, p)
                    kinds.add(kind)
                    names += [x for x in n if x not in names]
                what = "" if name == "arena" else f" [{'/'.join(sorted(kinds))}]"
                text = f"  {name}+0x{first * a.page:x}, {count} page(s){what}"
                if names:
                    text += ": " + ", ".join(names[:12]) + (f" and {len(names) - 12} more" if len(names) > 12 else "")
                lines.append(text)
                shown += 1
        total = sum(len(runs(p)) for p in per_region)
        if total > shown:
            lines.append(f"  ... {total - shown} more runs of pages (--limit)")
    return lines, first_game is None


class Dump:
    def __init__(self, tick, regions, ranges, data):
        self.tick = tick
        self.regions = regions  # [(name, bytes, file_addr, address)]
        self.ranges = ranges    # [(lo, hi, keep_offset)]
        self.data = data        # the bytes of each region

    def range_of(self, word):
        """The index of the first pointer range that holds word, None when there is none."""
        for i, (lo, hi, _) in enumerate(self.ranges):
            if lo <= word < hi:
                return i
        return None


def parse_dump(data):
    """A Dump from the bytes of a state_dump file (state_hash.c's fzgx_sh_dump)."""
    if data[:8] != DUMP_MAGIC:
        raise ValueError("not a state dump (no FZSD0001 at the start)")
    tick, nregions, nranges, _ = struct.unpack_from("<IIII", data, 8)
    if not 1 <= nregions <= 16 or nranges > 16:
        raise ValueError("bad header")
    at = 24
    regions, ranges, blocks = [], [], []
    for _ in range(nregions):
        name = data[at:at + 16].split(b"\0")[0].decode("ascii", "replace")
        regions.append((name,) + struct.unpack_from("<QQQ", data, at + 16))
        at += 40
    for _ in range(nranges):
        ranges.append(struct.unpack_from("<QQQ", data, at))
        at += 24
    for _, size, _, _ in regions:
        if at + size > len(data):
            raise ValueError("dump cut short")
        blocks.append(data[at:at + size])
        at += size
    return Dump(tick, regions, ranges, blocks)


def word_class(a, b, wa, wb):
    """What a pair of differing 64-bit words is: None when the hash would not see it (the same place in a range
    whose layout is the same in every run, or anywhere in one whose layout is not), else 'pointer moved' (the same
    range, another place), 'pointer or data' (a pointer on one side only) or 'data'."""
    ra, rb = a.range_of(wa), b.range_of(wb)
    if ra is None and rb is None:
        return "data"
    if ra != rb:
        return "pointer or data"
    lo_a, _, keep = a.ranges[ra]
    if not keep or wa - lo_a == wb - b.ranges[rb][0]:
        return None
    return "pointer moved"


def dump_report(a, b, syms=None, game=None, limit=40):
    """The word-by-word comparison of two dumps as text lines, and whether no word the hash sees differs."""
    if [r[:3] for r in a.regions] != [r[:3] for r in b.regions] or len(a.ranges) != len(b.ranges):
        return ["the two dumps do not describe the same memory (another build)"], False
    lines = [f"dumps of ticks {a.tick} and {b.tick}" + ("" if a.tick == b.tick else " (not the same tick)")]
    starts = [x[0] for x in syms] if syms else []
    same = True
    for r, (name, size, addr, _) in enumerate(a.regions):
        da, db = a.data[r], b.data[r]
        counts = {"pointer moved": 0, "pointer or data": 0, "data": 0, "unaligned pointer": 0}
        deltas, shown, by_symbol = {}, [], {}
        pages = 0
        for page in range(0, size, 4096):
            if da[page:page + 4096] == db[page:page + 4096]:
                continue
            hit = False
            end = min(page + 4096, size - size % 8)
            for at in range(page, end, 8):
                if da[at:at + 8] == db[at:at + 8]:
                    continue
                wa, wb = struct.unpack_from("<Q", da, at)[0], struct.unpack_from("<Q", db, at)[0]
                kind = word_class(a, b, wa, wb)
                if kind is None:
                    continue
                if kind == "data":
                    # A pointer stored at an address that is 4 modulo 8 shows as two half words.
                    for shift in (-4, 4):
                        if 0 <= at + shift and at + shift + 8 <= size:
                            ua = struct.unpack_from("<Q", da, at + shift)[0]
                            ub = struct.unpack_from("<Q", db, at + shift)[0]
                            ia = a.range_of(ua)
                            if ia is not None and ia == b.range_of(ub):
                                kind = "unaligned pointer"
                                break
                counts[kind] += 1
                hit = True
                if kind == "data":
                    d = (wa - wb) & 0xFFFFFFFFFFFFFFFF
                    deltas[d] = deltas.get(d, 0) + 1
                names = symbols_in(syms, addr + at, addr + at + 8, starts) if syms and name != "arena" else []
                owner = "" if not names else (" [game]" if game is not None and any(LTO_SUFFIX.sub("", n) in game for n in names)
                                              else " [port]" if game is not None else "")
                key = (names[0] if names else f"{name}+0x{at & ~0xFFFF:x}") + owner
                by_symbol[key] = by_symbol.get(key, 0) + 1
                if len(shown) < limit:
                    shown.append(f"    {name}+0x{at:x} {kind}: 0x{wa:016x} / 0x{wb:016x}" + (f" in {names[0]}{owner}" if names else ""))
            pages += hit
        total = sum(counts.values())
        lines.append(f"{name}: {total} words differ in {pages} pages: " + ", ".join(f"{k} {v}" for k, v in counts.items()))
        if total:
            same = False
            top = sorted(by_symbol.items(), key=lambda kv: -kv[1])[:limit]
            lines.append("  where (words per symbol, or per 64 KiB of the arena): " + ", ".join(f"{k} {v}" for k, v in top))
            common = sorted(deltas.items(), key=lambda kv: -kv[1])[:5]
            if common:
                lines.append("  most frequent differences between the two values of a data word (one repeated often is a "
                             "block of pointers the ranges do not know): " + ", ".join(f"0x{d:x} x{n}" for d, n in common))
            lines += shown
    return lines, same


def first_sum_difference(a, b):
    """The first tick (counted from 1) at which two net_sum.bin files differ, None when the shorter is a prefix of
    the longer, and the number of ticks both have."""
    n = min(len(a), len(b)) // 4
    for i in range(n):
        if a[4 * i:4 * i + 4] != b[4 * i:4 * i + 4]:
            return i + 1, n
    return None, n


def who_points(dump, address):
    """The places of a dump (region name and offset) that hold a 64-bit pointer into [address, address + 8),
    or to the start of the 4 KiB page that holds it: the objects that lead to a word."""
    out = []
    for r, (name, size, _, base) in enumerate(dump.regions):
        data = dump.data[r]
        for at in range(0, size - size % 8, 8):
            w = struct.unpack_from("<Q", data, at)[0]
            if address <= w < address + 8 or w == address & ~0xFFF:
                out.append((name, at, w))
    return out


def nm(prefix, args):
    return subprocess.run([prefix + "nm"] + args, check=True, capture_output=True, text=True).stdout


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("first")
    ap.add_argument("second")
    ap.add_argument("--elf", help="the ELF of the build both runs used: names the pages of the program's variables")
    ap.add_argument("--game-lib", help="the archive of the game's objects: tells the game's variables from the port's")
    ap.add_argument("--nm-prefix", default="aarch64-none-elf-", help="prefix of the nm to run (default aarch64-none-elf-)")
    ap.add_argument("--dumps", action="store_true",
                    help="the two files are memory dumps (state_dump.bin): compare them word by word")
    ap.add_argument("--sums", action="store_true", help="the two files are net_sum.bin files: the first tick they differ")
    ap.add_argument("--who-points", metavar="REGION+HEXOFFSET",
                    help="with --dumps: the words of each dump that point to that place (arena+0x1050000, say)")
    ap.add_argument("--tick", type=int, help="list the pages of this tick instead of the first one that differs")
    ap.add_argument("--limit", type=int, default=40, help="page runs listed (default 40)")
    args = ap.parse_args()
    if args.sums:
        with open(args.first, "rb") as f, open(args.second, "rb") as g:
            tick, n = first_sum_difference(f.read(), g.read())
        print(f"{n} ticks in both: " + ("the same sums" if tick is None else f"first different sum at tick {tick}"))
        return 0 if tick is None else 1
    recs = []
    for path in (args.first, args.second):
        with open(path, "rb") as f:
            try:
                recs.append((parse_dump if args.dumps else parse)(f.read()))
            except ValueError as e:
                sys.exit(f"{path}: {e}")
    syms = parse_nm(nm(args.nm_prefix, ["-n", "-S", "--defined-only", args.elf])) if args.elf else None
    game = parse_names(nm(args.nm_prefix, ["--defined-only", args.game_lib])) if args.game_lib else None
    if args.dumps and args.who_points:
        region, offset = args.who_points.split("+")
        for d, path in zip(recs, (args.first, args.second)):
            r = [x[0] for x in d.regions].index(region)
            target = d.regions[r][3] + int(offset, 16)
            print(f"{path}: {region}+{offset} is at 0x{target:x}")
            for name, at, w in who_points(d, target)[:args.limit]:
                names = symbols_in(syms, d.regions[[x[0] for x in d.regions].index(name)][2] + at,
                                   d.regions[[x[0] for x in d.regions].index(name)][2] + at + 8) if syms and name != "arena" else []
                print(f"  {name}+0x{at:x} holds 0x{w:x}" + (f" ({names[0]})" if names else ""))
        return 0
    if args.dumps:
        lines, same = dump_report(recs[0], recs[1], syms, game, args.limit)
    else:
        lines, same = report(recs[0], recs[1], syms, game, args.tick, args.limit)
    print("\n".join(lines))
    return 0 if same else 1


if __name__ == "__main__":
    sys.exit(main())
