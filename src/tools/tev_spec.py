#!/usr/bin/env python3
"""Specialised GX shaders (TEV fragment, XF vertex): collect keys from logs, compile, pack.

The TEV and XF ubershaders read their configuration from uniforms: the TEV one needs 134
registers, the XF one 62, which leaves a Maxwell SM few warps (console: a full-screen quad took
60 ms at 307 MHz). A specialised shader takes the structural words of one state as constants
(gx_tev_spec_mask.inc, gx_xf_spec_mask.inc) and runs its stages, channels, lights and texgens
unrolled, so uam folds them away (one modulate TEV stage: 13 registers). deko3d has no run-time
compiler: the renderer logs each key it has no shader for ("gx_dk: tev key" / "gx_dk: xf key"
lines, parts of up to 24 words), `collect` merges them into a keys file per kind, and `build`
compiles every key with uam and writes the pack the renderer loads from romfs
(romfs:/shaders/tev_spec.pack, romfs:/shaders/xf_spec.pack).

Pack (little endian): magic "FZTS", version 3, entry count, key words per entry, then a 64-bit stamp of
the shader sources the modules were compiled from (Kind.abi); then the entries sorted by hash, each a
64-bit hash, the offset and size of its DKSH in the file and the key words; then the DKSH modules.
The renderer also loads a second pack of each kind from the SD card (sdmc:/switch/fzerogx/shaders/), used
only when its stamp is the one of the pack in romfs: `build --exclude-pack` writes such a pack with the keys
the romfs one lacks. The keys a run found in neither are appended by the renderer to
sdmc:/switch/fzerogx/shaders/<kind>_keys_new.txt, in the format of a keys file, which `collect` reads like a log. The hash is the one of src/platform/gx/gx_spec_hash.h (key_hash below), as
fzgx_tev_spec_hash and fzgx_xf_spec_hash compute it; keys and logs of version 1 carry FNV-1a 64 hashes (fnv_hash),
which the readers still accept and rehash.
"""
import argparse
import concurrent.futures
import math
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

MAGIC = 0x53545A46  # "FZTS"
VERSION = 3
HEADER = 24  # magic, version, count, words, stamp (64 bits)
ABI_SALT = b"fzgx-spec-1"  # change it when a pack must not be used with another build for a reason the sources do not show
PART = 24  # key words per log line
KEY_LINE = re.compile(r"gx_dk: (tev|xf) key ([0-9a-f]{16}) (\d+)/(\d+):((?: [0-9a-f]{1,8})+)\s*$")


def read(path):
    with open(path) as f:
        return f.read()


class Kind:
    """One shader kind: where its key words sit in the uniform block and how to unroll it."""

    def __init__(self, name):
        self.name = name
        if name == "tev":
            words = [int(w, 16) for w in re.findall(r"0x([0-9A-Fa-f]+)u", read(os.path.join(GX, "gx_tev_spec_mask.inc")))]
            if len(words) != 96:
                raise ValueError("gx_tev_spec_mask.inc: %d mask words, expected 96" % len(words))
            self.fields = list(enumerate(words))  # every word, masked or not: the key is the 96 words
            self.pre, self.core, self.main = "shaders/tev_pre.glsl", "gx_tev_core.inc", "shaders/tev_main.glsl"
            self.word_fn, self.macro, self.stage = "tev_word", "TEV_CFG", "frag"
        elif name == "xf":
            pairs = re.findall(r"\{(\d+)u, 0x([0-9A-Fa-f]+)u\}", read(os.path.join(GX, "gx_xf_spec_mask.inc")))
            self.fields = [(int(w), int(m, 16)) for w, m in pairs]
            if len(self.fields) != 26:
                raise ValueError("gx_xf_spec_mask.inc: %d pairs, expected 26" % len(self.fields))
            self.pre, self.core, self.main = "shaders/xf_pre.glsl", "gx_xf_core.inc", "shaders/xf_main.glsl"
            self.word_fn, self.macro, self.stage = "xf_word", "XF_W", "vert"
        else:
            raise ValueError("unknown kind %r" % name)
        self.words = len(self.fields)
        self.entry = struct.Struct("<QII%dI" % self.words)
        self.mask = "gx_tev_spec_mask.inc" if name == "tev" else "gx_xf_spec_mask.inc"

    def abi(self):
        """A stamp of what a compiled module depends on (the GLSL sources and the mask): the renderer uses a pack from
        the SD card only when its stamp equals the one of the pack built into the NRO."""
        h = 0xCBF29CE484222325
        for part in [ABI_SALT] + [read(os.path.join(GX, p)).encode() for p in (self.pre, self.core, self.main, self.mask)]:
            for b in part + b"\0":
                h = ((h ^ b) * 0x100000001B3) & M64
        return h

    def normalize(self, key):
        """The key with the bits no active stage can read cleared (gx_tev.c fzgx_tev_spec_key does the
        same on the register words): constant selects of stages with no KONST input, swap tables no
        stage names. Idempotent; XF keys are returned as they are."""
        if self.name != "tev":
            return list(key)
        key = list(key)
        stages = ((key[0] >> 10) & 15) + 1
        tables = 0
        for s in range(stages):
            ce, ae = key[1 + s], key[17 + s]
            shift = (s & 1) * 10
            tables |= (1 << ((ae >> 2) & 3)) | (1 << (ae & 3))
            if all(((ce >> sh) & 15) != 14 for sh in (12, 8, 4, 0)):
                key[41 + (s >> 1)] &= ~(31 << (4 + shift))
            if all(((ae >> sh) & 7) != 6 for sh in (13, 10, 7, 4)):
                key[41 + (s >> 1)] &= ~(31 << (9 + shift))
        for t in range(4):
            if not tables >> t & 1:
                key[41 + 2 * t] &= ~0xF
                key[42 + 2 * t] &= ~0xF
        return key

    def value(self, key, word):
        """The key's value for a uniform word, or None when the word is not in the key."""
        for k, (w, m) in enumerate(self.fields):
            if w == word and m:
                return key[k]
        return None

    def defines(self, key):
        """Lines that go right after #version: variant switches."""
        if self.name == "tev" and ((key[93] >> 2) & 3) in (1, 2):
            return ["#define TEV_ZTEX"]
        return []

    def unroll(self, key):
        if self.name == "tev":
            stages = ((key[0] >> 10) & 15) + 1
            return ["#define TEV_RUN_STAGES(n) %s" % " ".join("tev_stage(%d);" % s for s in range(stages))]
        ncol = min(self.value(key, 736 + 0x09) & 3, 2)
        ntex = min(self.value(key, 736 + 0x3F) & 15, 8)
        lights = min(self.value(key, 825), 8)
        return [
            "#define XF_RUN_CHANNELS(n) %s" % " ".join("xf_channel(%d);" % c for c in range(ncol)),
            "#define XF_RUN_TEXGENS(n) %s" % " ".join("xf_texgen(%d);" % i for i in range(ntex)),
            "#define XF_LIGHTS_RGB(cc) %s" % " ".join("xf_light_rgb(cc, %d);" % l for l in range(lights)),
            "#define XF_LIGHTS_A(ac) %s" % " ".join("xf_light_a(ac, %d);" % l for l in range(lights)),
        ]


M64 = 0xFFFFFFFFFFFFFFFF


def key_hash(key):
    """gx_spec_hash.h: four lanes (word i goes to lane i & 3) of xor and multiply, folded and avalanched."""
    k = 0x9E3779B97F4A7C15
    h = [0x243F6A8885A308D3, 0x13198A2E03707344, 0xA4093822299F31D0, 0x082EFA98EC4E6C89]
    for i, w in enumerate(key):
        h[i & 3] = ((h[i & 3] ^ w) * k) & M64
    x = h[0]
    for j in range(1, 4):
        x = (((x ^ (x >> 32)) * 0xC2B2AE3D27D4EB4F) + h[j]) & M64
    x ^= x >> 33
    x = (x * 0xFF51AFD7ED558CCD) & M64
    x ^= x >> 29
    return x


def fnv_hash(key):
    """The hash of version 1 (FNV-1a 64 over the words as little-endian bytes), still in old logs and keys files."""
    h = 0xCBF29CE484222325
    for w in key:
        for b in range(4):
            h ^= (w >> (8 * b)) & 0xFF
            h = (h * 0x100000001B3) & M64
    return h


def parse_logs(lines, kind):
    """Keys of one kind from "gx_dk: <kind> key" lines: {hash: key}. Incomplete or inconsistent
    keys are dropped."""
    parts, counts = {}, {}
    for line in lines:
        m = KEY_LINE.search(line)
        if not m or m.group(1) != kind.name:
            continue
        h = int(m.group(2), 16)
        parts.setdefault(h, {})[int(m.group(3))] = [int(w, 16) for w in m.group(5).split()]
        counts[h] = int(m.group(4))
    keys = {}
    for h, p in parts.items():
        if sorted(p) != list(range(1, counts[h] + 1)):
            continue
        key = [w for n in sorted(p) for w in p[n]]
        if len(key) == kind.words and h in (key_hash(key), fnv_hash(key)):
            key = kind.normalize(key)
            keys[key_hash(key)] = key
    return keys


def log_lines(key, kind):
    """The lines gx_dk.c logs for a key (log_key), for tests."""
    h = key_hash(key)
    n = math.ceil(len(key) / PART)
    return ["gx_dk: %s key %016x %d/%d: %s" % (kind.name, h, p + 1, n, " ".join("%x" % w for w in key[PART * p:PART * p + PART]))
            for p in range(n)]


def read_keys(path, kind):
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
            if len(key) != kind.words or int(fields[0], 16) not in (key_hash(key), fnv_hash(key)):
                raise ValueError("%s:%d: not a %s key line" % (path, n, kind.name))
            key = kind.normalize(key)
            keys[key_hash(key)] = key
    return keys


def write_keys(path, keys, kind):
    tmp = path + ".tmp"
    with open(tmp, "w") as f:
        f.write("# %s specialisation keys (src/tools/tev_spec.py): hash, then the %d key words\n"
                % (kind.name.upper(), kind.words))
        for h in sorted(keys):
            f.write("%016x %s\n" % (h, " ".join("%x" % w for w in keys[h])))
    os.replace(tmp, path)


def shader_source(key, kind):
    """The ubershader's source with the key's words as constants and its loops unrolled."""
    pre = read(os.path.join(GX, kind.pre))
    version, rest = pre.split("\n", 1)
    out = [version] + kind.defines(key) + [rest]
    out.append("// specialised: the key's words are constants, the others still come from the uniforms")
    out.append("#undef %s" % kind.macro)
    out.append("int %s_spec(int i)" % kind.name)
    out.append("{")
    for k, (w, m) in enumerate(kind.fields):
        if m == 0:
            continue
        # fzgx_tev_pack keeps 24 bits of every structural TEV word: a 24-bit mask makes it constant
        if m in (0xFFFFFFFF, 0x00FFFFFF):
            out.append("    if (i == %d) return int(%du);" % (w, key[k]))
        elif kind.name == "xf":
            # the shader reads such a register only in the masked bits (counts, dual transform controls, the vertex colour
            # bits of VCD low): a pure constant lets the compiler fold the code of what is off, which the merge with the
            # uniform below does not (it cannot see through the mask)
            out.append("    if (i == %d) return int(%du);" % (w, key[k] & m))
        else:
            out.append("    if (i == %d) return int((%s(%d) & %du) | %du);" % (w, kind.word_fn, w, ~m & 0xFFFFFFFF, key[k] & m))
    out.append("    return int(%s(i));" % kind.word_fn)
    out.append("}")
    out.append("#define %s(i) %s_spec(i)" % (kind.macro, kind.name))
    if kind.name == "tev":
        # the structural fields of the partly specialised words as pure constants (TEV_STRUCT, gx_tev_core.inc)
        out.append("int tev_key_spec(int i)")
        out.append("{")
        for k, (w, m) in enumerate(kind.fields):
            if m not in (0, 0xFFFFFFFF, 0x00FFFFFF):
                out.append("    if (i == %d) return int(%du);" % (w, key[k] & m))
        out.append("    return int(tev_word(i));")
        out.append("}")
        out.append("#define TEV_STRUCT(i) tev_key_spec(i)")
    out += kind.unroll(key)
    out.append(read(os.path.join(GX, kind.core)))
    out.append(read(os.path.join(GX, kind.main)))
    return "\n".join(out)


def compile_key(h, key, kind, work, uam):
    """Compiles one key into work/<hash>.dksh unless the same source was compiled before."""
    src = shader_source(key, kind)
    base = os.path.join(work, "%016x" % h)
    glsl, dksh = base + "." + kind.stage, base + ".dksh"
    if os.path.exists(dksh) and os.path.exists(glsl):
        with open(glsl) as f:
            if f.read() == src:
                return h, dksh, None
    with open(glsl, "w") as f:
        f.write(src)
    raw = base + ".uam"
    # uam's output depends on its heap addresses: no address randomisation (see the Makefile)
    r = subprocess.run(["setarch", os.uname().machine, "-R", uam, "-s", kind.stage, "-o", raw, glsl],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0 or not os.path.exists(raw):
        if os.path.exists(dksh):
            os.remove(dksh)
        return h, None, "uam failed: " + r.stdout.strip()[-400:]
    with open(raw, "rb") as f:
        data, _, _ = dksh_mesa_schedule.rewrite(f.read())
    if any(p["scratch"] for p in dksh_info.programs(data)):
        return h, None, "needs scratch memory"
    with open(dksh, "wb") as f:
        f.write(data)
    return h, dksh, None


def write_pack(path, entries, kind):
    """entries: [(hash, key, dksh bytes)]."""
    entries = sorted(entries, key=lambda e: e[0])
    off = HEADER + kind.entry.size * len(entries)
    table = []
    for h, key, data in entries:
        table.append(kind.entry.pack(h, off, len(data), *key))
        off += len(data)
    tmp = path + ".tmp"
    with open(tmp, "wb") as f:
        f.write(struct.pack("<4IQ", MAGIC, VERSION, len(entries), kind.words, kind.abi()))
        for t in table:
            f.write(t)
        for _, _, data in entries:
            f.write(data)
    os.replace(tmp, path)


def read_pack(path, kind):
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < HEADER:
        raise ValueError("%s: not a %s pack" % (path, kind.name))
    magic, version, count, words, _ = struct.unpack_from("<4IQ", data, 0)
    if magic != MAGIC or version != VERSION or words != kind.words:
        raise ValueError("%s: not a %s pack" % (path, kind.name))
    out = []
    for i in range(count):
        e = kind.entry.unpack_from(data, HEADER + i * kind.entry.size)
        out.append((e[0], list(e[3:]), data[e[1]:e[1] + e[2]]))
    return out


def pack_abi(path):
    """The stamp in a pack's header."""
    with open(path, "rb") as f:
        return struct.unpack("<4IQ", f.read(HEADER))[4]


def parse_key_lines(lines, kind):
    """Keys of one kind from lines in the format of a keys file (hash, then the words), as the renderer appends them to
    <kind>_keys_new.txt on the SD card: {hash: key}. Lines of another kind (another word count) or damaged are skipped."""
    keys = {}
    for line in lines:
        fields = line.split()
        if len(fields) != kind.words + 1 or not re.fullmatch(r"[0-9a-f]{16}", fields[0]):
            continue
        try:
            key = [int(w, 16) for w in fields[1:]]
        except ValueError:
            continue
        if max(key) > 0xFFFFFFFF or int(fields[0], 16) != key_hash(key):
            continue
        key = kind.normalize(key)
        keys[key_hash(key)] = key
    return keys


def cmd_collect(args, kind):
    keys = read_keys(args.keys, kind)
    before = len(keys)
    for path in args.logs:
        with open(path, errors="replace") as f:
            lines = f.readlines()
        keys.update(parse_logs(lines, kind))
        keys.update(parse_key_lines(lines, kind))
    write_keys(args.keys, keys, kind)
    print("%s: %d %s keys (%d new)" % (args.keys, len(keys), kind.name, len(keys) - before))
    return 0


ALL_DIVIDES = 0xFF  # word 94 of a TEV key with the divide of S and T by q compiled for all eight texgens


def with_fallbacks(keys, kind):
    """The keys plus, for each TEV key whose word 94 is 0, the same key with every divide compiled: gx_dk.c looks it up
    when a state's own key is not in the pack (a state with a projective texgen nobody collected yet), so that such a
    state draws with the old specialised code (x / 1.0 is exact) and not with the ubershader."""
    if kind.name != "tev":
        return keys
    out = dict(keys)
    for key in keys.values():
        if key[94] == 0:
            v = list(key)
            v[94] = ALL_DIVIDES
            out.setdefault(key_hash(v), v)
    return out


def cmd_build(args, kind):
    keys = with_fallbacks(read_keys(args.keys, kind), kind) if args.keys else {}
    if args.exclude_pack:  # an SD pack: only what the pack built into the NRO lacks
        have = {h for h, _, _ in read_pack(args.exclude_pack, kind)}
        keys = {h: k for h, k in keys.items() if h not in have}
    os.makedirs(args.work, exist_ok=True)
    entries, failed = [], 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        jobs = [pool.submit(compile_key, h, k, kind, args.work, args.uam) for h, k in keys.items()]
        for j in concurrent.futures.as_completed(jobs):
            h, dksh, err = j.result()
            if err:
                failed += 1
                print("tev_spec: %s key %016x: %s" % (kind.name, h, err), file=sys.stderr)
                continue
            with open(dksh, "rb") as f:
                entries.append((h, keys[h], f.read()))
    os.makedirs(os.path.dirname(os.path.abspath(args.output)), exist_ok=True)
    write_pack(args.output, entries, kind)
    print("%s: %d specialised %s shaders, %d keys failed" % (args.output, len(entries), kind.name, failed))
    return 1 if failed and args.strict else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    c = sub.add_parser("collect", help="merge the keys logged by the renderer (logs, or the SD card's <kind>_keys_new.txt) into a keys file")
    c.add_argument("--kind", choices=("tev", "xf"), default="tev")
    c.add_argument("--keys", required=True)
    c.add_argument("logs", nargs="+")
    b = sub.add_parser("build", help="compile every key and write the pack")
    b.add_argument("--kind", choices=("tev", "xf"), default="tev")
    b.add_argument("--keys", help="keys file (absent: an empty pack)")
    b.add_argument("--work", required=True, help="directory for the generated sources and modules")
    b.add_argument("--uam", required=True)
    b.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    b.add_argument("--strict", action="store_true", help="fail when a key does not compile")
    b.add_argument("--exclude-pack", help="leave out the keys this pack already has (the pack built into the NRO)")
    b.add_argument("-o", "--output", required=True)
    args = ap.parse_args()
    kind = Kind(args.kind)
    return cmd_collect(args, kind) if args.cmd == "collect" else cmd_build(args, kind)


if __name__ == "__main__":
    sys.exit(main())
