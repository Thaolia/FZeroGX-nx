#!/usr/bin/env python3
"""Specialised TEV fragment shaders: collect keys from logs, compile one shader per key, pack them.

The TEV ubershader reads its configuration from uniforms and needs 134 registers, which leaves a
Maxwell SM few warps (console: a full-screen quad took 60 ms at 307 MHz). A specialised shader
takes the structural words of one state as constants (gx_tev_spec_mask.inc) and runs its stages
unrolled, so uam folds them away (one modulate stage: 13 registers). deko3d has no run-time
compiler: the renderer logs each key it has no shader for ("gx_dk: tev key" lines, four parts of
24 words), `collect` merges them into a keys file, and `build` compiles every key with uam and
writes the pack the renderer loads from romfs (romfs:/shaders/tev_spec.pack).

Pack (little endian): magic "FZTS", version 1, entry count, 0; then the entries sorted by hash,
each a 64-bit hash, the offset and size of its DKSH in the file and the 96 key words; then the
DKSH modules. The hash is FNV-1a 64 over the key's words as little-endian bytes, as
fzgx_tev_spec_hash computes it.
"""
import argparse
import concurrent.futures
import os
import re
import struct
import subprocess
import sys

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(TOOLS))
GX = os.path.join(ROOT, "src", "platform", "gx")
sys.path.insert(0, TOOLS)
import dksh_info  # noqa: E402
import dksh_mesa_schedule  # noqa: E402

WORDS = 96
MAGIC = 0x53545A46  # "FZTS"
VERSION = 1
ENTRY = struct.Struct("<QII%dI" % WORDS)
KEY_LINE = re.compile(r"gx_dk: tev key ([0-9a-f]{16}) ([1-4])/4:((?: [0-9a-f]{1,8}){24})\s*$")


def read_mask(path=os.path.join(GX, "gx_tev_spec_mask.inc")):
    with open(path) as f:
        words = [int(w, 16) for w in re.findall(r"0x([0-9A-Fa-f]+)u", f.read())]
    if len(words) != WORDS:
        raise ValueError("%s: %d mask words, expected %d" % (path, len(words), WORDS))
    return words


def key_hash(key):
    h = 0xCBF29CE484222325
    for w in key:
        for b in range(4):
            h ^= (w >> (8 * b)) & 0xFF
            h = (h * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


def ztex(key):
    return ((key[93] >> 2) & 3) in (1, 2)


def parse_logs(lines):
    """Keys from "gx_dk: tev key" lines: {hash: key}. Incomplete or inconsistent keys are dropped."""
    parts = {}
    for line in lines:
        m = KEY_LINE.search(line)
        if not m:
            continue
        h = int(m.group(1), 16)
        parts.setdefault(h, {})[int(m.group(2))] = [int(w, 16) for w in m.group(3).split()]
    keys = {}
    for h, p in parts.items():
        if sorted(p) != [1, 2, 3, 4]:
            continue
        key = p[1] + p[2] + p[3] + p[4]
        if key_hash(key) == h:
            keys[h] = key
    return keys


def read_keys(path):
    keys = {}
    if not os.path.exists(path):
        return keys
    with open(path) as f:
        for n, line in enumerate(f, 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            fields = line.split()
            key = [int(w, 16) for w in fields[1:]]
            if len(key) != WORDS or key_hash(key) != int(fields[0], 16):
                raise ValueError("%s:%d: not a key line" % (path, n))
            keys[key_hash(key)] = key
    return keys


def write_keys(path, keys):
    tmp = path + ".tmp"
    with open(tmp, "w") as f:
        f.write("# TEV specialisation keys (src/tools/tev_spec.py): hash, then the 96 key words\n")
        for h in sorted(keys):
            f.write("%016x %s\n" % (h, " ".join("%x" % w for w in keys[h])))
    os.replace(tmp, path)


def shader_source(key, mask):
    """The ubershader's source with the key's words as constants and the stages unrolled."""
    with open(os.path.join(GX, "shaders", "tev_pre.glsl")) as f:
        pre = f.read()
    with open(os.path.join(GX, "gx_tev_core.inc")) as f:
        core = f.read()
    with open(os.path.join(GX, "shaders", "tev_main.glsl")) as f:
        main = f.read()
    lines = pre.split("\n", 1)
    out = [lines[0]]
    if ztex(key):
        out.append("#define TEV_ZTEX")
    out.append(lines[1])
    out.append("// specialised: the key's words are constants, the others still come from the uniforms")
    out.append("#undef TEV_CFG")
    out.append("int tev_spec(int i)")
    out.append("{")
    for i, m in enumerate(mask):
        if m == 0:
            continue
        # fzgx_tev_pack keeps 24 bits of every structural word: a 24-bit mask makes it constant
        if m in (0xFFFFFFFF, 0x00FFFFFF):
            out.append("    if (i == %d) return %d;" % (i, key[i]))
        else:
            out.append("    if (i == %d) return int((tev_word(%d) & %du) | %du);"
                       % (i, i, ~m & 0xFFFFFFFF, key[i] & m))
    out.append("    return int(tev_word(i));")
    out.append("}")
    out.append("#define TEV_CFG(i) tev_spec(i)")
    stages = ((key[0] >> 10) & 15) + 1
    out.append("#define TEV_RUN_STAGES(n) %s" % " ".join("tev_stage(%d);" % s for s in range(stages)))
    out.append(core)
    out.append(main)
    return "\n".join(out)


def compile_key(h, key, mask, work, uam):
    """Compiles one key into work/<hash>.dksh unless the same source was compiled before."""
    src = shader_source(key, mask)
    base = os.path.join(work, "%016x" % h)
    frag, dksh = base + ".frag", base + ".dksh"
    if os.path.exists(dksh) and os.path.exists(frag):
        with open(frag) as f:
            if f.read() == src:
                return h, dksh, None
    with open(frag, "w") as f:
        f.write(src)
    raw = base + ".uam"
    # uam's output depends on its heap addresses: no address randomisation (see the Makefile)
    arch = os.uname().machine
    r = subprocess.run(["setarch", arch, "-R", uam, "-s", "frag", "-o", raw, frag],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0 or not os.path.exists(raw):
        if os.path.exists(dksh):
            os.remove(dksh)
        return h, None, "uam failed: " + r.stdout.strip()[-400:]
    with open(raw, "rb") as f:
        data, _, _ = dksh_mesa_schedule.rewrite(f.read())
    progs = list(dksh_info.programs(data))
    if any(p["scratch"] for p in progs):
        return h, None, "needs scratch memory"
    with open(dksh, "wb") as f:
        f.write(data)
    return h, dksh, None


def write_pack(path, entries):
    """entries: [(hash, key, dksh bytes)]."""
    entries = sorted(entries, key=lambda e: e[0])
    off = 16 + ENTRY.size * len(entries)
    table = []
    for h, key, data in entries:
        table.append(ENTRY.pack(h, off, len(data), *key))
        off += len(data)
    tmp = path + ".tmp"
    with open(tmp, "wb") as f:
        f.write(struct.pack("<4I", MAGIC, VERSION, len(entries), 0))
        for t in table:
            f.write(t)
        for _, _, data in entries:
            f.write(data)
    os.replace(tmp, path)


def read_pack(path):
    with open(path, "rb") as f:
        data = f.read()
    magic, version, count, _ = struct.unpack_from("<4I", data, 0)
    if magic != MAGIC or version != VERSION:
        raise ValueError("%s: not a TEV pack" % path)
    out = []
    for i in range(count):
        e = ENTRY.unpack_from(data, 16 + i * ENTRY.size)
        out.append((e[0], list(e[3:]), data[e[1]:e[1] + e[2]]))
    return out


def cmd_collect(args):
    keys = read_keys(args.keys)
    before = len(keys)
    for path in args.logs:
        with open(path, errors="replace") as f:
            keys.update(parse_logs(f))
    write_keys(args.keys, keys)
    print("%s: %d keys (%d new)" % (args.keys, len(keys), len(keys) - before))
    return 0


def cmd_build(args):
    mask = read_mask()
    keys = read_keys(args.keys) if args.keys else {}
    os.makedirs(args.work, exist_ok=True)
    entries, failed = [], 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        jobs = [pool.submit(compile_key, h, k, mask, args.work, args.uam) for h, k in keys.items()]
        for j in concurrent.futures.as_completed(jobs):
            h, dksh, err = j.result()
            if err:
                failed += 1
                print("tev_spec: key %016x: %s" % (h, err), file=sys.stderr)
                continue
            with open(dksh, "rb") as f:
                entries.append((h, keys[h], f.read()))
    os.makedirs(os.path.dirname(os.path.abspath(args.output)), exist_ok=True)
    write_pack(args.output, entries)
    print("%s: %d specialised shaders, %d keys failed" % (args.output, len(entries), failed))
    return 1 if failed and args.strict else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    c = sub.add_parser("collect", help="merge the keys logged by the renderer into a keys file")
    c.add_argument("--keys", required=True)
    c.add_argument("logs", nargs="+")
    b = sub.add_parser("build", help="compile every key and write the pack")
    b.add_argument("--keys", help="keys file (absent: an empty pack)")
    b.add_argument("--work", required=True, help="directory for the generated sources and modules")
    b.add_argument("--uam", required=True)
    b.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    b.add_argument("--strict", action="store_true", help="fail when a key does not compile")
    b.add_argument("-o", "--output", required=True)
    args = ap.parse_args()
    return cmd_collect(args) if args.cmd == "collect" else cmd_build(args)


if __name__ == "__main__":
    sys.exit(main())
