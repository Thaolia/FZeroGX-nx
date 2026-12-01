#!/usr/bin/env python3
"""Declarations that disagree across translation units, as GCC's link-time type merging sees them
(make abi-check).

Every object of the game's archive (make game-nro: the compile-game objects less the sources the
port or newlib replaces) is compiled again with -flto, and an LTO partial link (`gcc -flto -r`)
reports each symbol whose declaration in one file does not match its definition in another
(-Wlto-type-mismatch). The decomp checks each file on its own, so these are invisible to it and to
the probe. MWCC's PowerPC ABI forgave most of them; AArch64's does not:

- pointer: a pointer on one side, a 32-bit integer on the other (the high half is lost);
- struct_by_value: a structure passed by value on one side, a pointer on the other (MWCC passes
  structures by value through a pointer to a copy; AArch64 passes small ones in registers);
- float_double: f32 against f64 (s0 against d0: the bits are reinterpreted);
- float_int: a floating-point type against an integer (different register files);
- void_return: a value expected from a function defined void (MWCC's void wrappers that tail-call
  a hook passed its r3 through; on AArch64 the caller reads whatever x0 holds);
- arg_count: fewer parameters declared than defined (the rest is whatever the registers hold);
- unprototyped: `T f();` called with arguments the definition does not take;
- pointer_storage: a pointer (or array of pointers) declared over a definition that reserves 4
  bytes per element (u32, s32, f32, u8[4]): storing an 8-byte pointer overwrites the next object;
- overflow: an object declared larger than its definition, sizes measured on AArch64 (a sizeof
  probe compiled with the declaration against the defining object's symbol size): writes through
  the declaration land on the next object (sasnd's track table over the heap's state);
- data: an object declared with another type than its definition (sizes or layouts may differ);
- benign: integer widths, signedness, enums, qualifiers, array bounds.

An object that holds a function pointer (`void (*cb)(T *)`) is judged by its storage, as data: a
pointer-sized definition (`uptr`, a pointer) is benign, a 4-byte one is pointer_storage.

Writes a Markdown report (the dangerous ones listed, the benign ones counted). Read only on the
decomp; objects go to --work.
"""
from __future__ import annotations

import argparse
import collections
import concurrent.futures
import json
import os
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(HERE / "src" / "tools"))
sys.path.insert(0, str(HERE / "src"))
import compile_game  # noqa: E402

GAME_MAIN = "dol/av/game_main.c"
ENTRY_POINTS = ("_prolog", "_epilog", "_unresolved")
POINTER_INTS = {"uptr", "sptr", "uintptr_t", "intptr_t", "size_t", "long", "unsigned long", "ptrdiff_t"}
FLOATS = {"f32": "f32", "float": "f32", "f64": "f64", "double": "f64"}
SCALAR_WORDS = {"u8", "u16", "u32", "u64", "s8", "s16", "s32", "s64", "int", "char", "short", "long",
                "unsigned", "signed", "BOOL", "GXBool", "uptr", "sptr", "size_t", "void", "f32", "f64",
                "float", "double", "vu8", "vu16", "vu32", "vs32", "OSPriority", "OSTime", "OSTick"}

WARN = re.compile(r"^(?P<file>\S+?):(?P<line>\d+):\d+: warning: type of '(?P<sym>[^']+)' does not match "
                  r"original declaration \[-Wlto-type-mismatch\]")
NOTE = re.compile(r"^(?P<file>\S+?):(?P<line>\d+):\d+: note: (?P<what>.*)$")
SRC = re.compile(r"^\s*\d+ \| (?P<text>.*)$")


def game_sources(game: Path) -> list[str]:
    """The decomp sources the game's archive holds: compiled, and not replaced by the port or newlib."""
    compiled = json.loads((game / "compile_game.json").read_text())
    link = json.loads((game / "link_game.json").read_text())
    left_out = (set(link["port_clash"]) | set(link["libc_clash"])) - {GAME_MAIN}
    return [e["source"] for e in compiled if e["ok"] and e["source"] not in left_out]


def compile_lto(decomp: Path, game: Path, work: Path, jobs: int) -> list[Path]:
    flags = [f for f in compile_game.gcc_flags(decomp, game / "include") if f != "-w"] + ["-flto"]
    sources = game_sources(game)
    work.mkdir(parents=True, exist_ok=True)

    def one(rel: str) -> Path | None:
        obj = work / (rel[:-2].replace("/", "__") + ".o")
        extra = []
        if rel == GAME_MAIN:
            extra = ["-Dmain=fzgx_game_main"]
        if rel.startswith("rel/"):  # one link: each module's entry points need their own names
            module = rel.split("/")[1]
            extra = [f"-D{e}=fzgx_rel_{module}_{e}" for e in ENTRY_POINTS]
        r = subprocess.run([*compile_game.LAUNCHER, str(compile_game.GCC), *flags, *extra, "-c",
                            str(decomp / "src" / rel), "-o", str(obj)], capture_output=True)
        return obj if r.returncode == 0 else None

    with concurrent.futures.ThreadPoolExecutor(jobs) as ex:
        objs = [o for o in ex.map(one, sources) if o]
    if len(objs) != len(sources):
        print(f"warning: {len(sources) - len(objs)} sources did not compile with -flto", file=sys.stderr)
    return objs


def lto_log(objs: list[Path], work: Path, jobs: int) -> str:
    rsp = work / "objs.rsp"
    rsp.write_text("\n".join(map(str, objs)) + "\n")
    r = subprocess.run([str(compile_game.GCC), f"-flto={jobs}", "-r", "-nostdlib", "-march=armv8-a+crc+crypto",
                        "-fPIE", "-Wlto-type-mismatch", f"@{rsp}", "-o", str(work / "lto_all.o")],
                       capture_output=True, text=True, errors="replace")
    return r.stderr


def params(text: str) -> tuple[str, list[str]] | None:
    """(return type, parameter types) of a one-line declaration or definition head."""
    m = re.match(r"^\s*(?:extern\s+|static\s+|inline\s+)*(?P<ret>.+?)\b(?P<name>\w+)\s*\((?P<args>.*)$", text)
    if not m:
        return None
    args, depth = "", 1  # up to the closing parenthesis, or the end of a declaration cut by a line break
    for ch in m["args"]:
        depth += ch == "("
        depth -= ch == ")"
        if depth == 0:
            break
        args += ch
    args = args.strip()
    parts, depth, cur = [], 0, ""
    for ch in args:
        depth += ch == "("
        depth -= ch == ")"
        if ch == "," and depth == 0:
            parts.append(cur)
            cur = ""
        else:
            cur += ch
    if cur.strip():
        parts.append(cur)
    return m["ret"].strip(), [p.strip() for p in parts]


def base_type(t: str) -> tuple[str, bool]:
    """(type words without the parameter name, is a pointer/array/function pointer)."""
    ptr = "*" in t or "[" in t or "(" in t
    words = [w for w in re.findall(r"[A-Za-z_]\w*", t) if w not in ("const", "volatile", "register", "struct", "enum")]
    if len(words) > 1 and not ptr and words[-1] not in SCALAR_WORDS:
        words = words[:-1]  # drop the parameter name
    elif ptr and len(words) > 1 and words[-1] not in SCALAR_WORDS:
        words = words[:-1]
    return " ".join(words), ptr


def kind_of(a: str, b: str) -> str:
    ta, pa = base_type(a)
    tb, pb = base_type(b)
    if pa != pb:
        other = tb if pa else ta
        if other in POINTER_INTS:
            return "benign"
        is_struct = other and all(w not in SCALAR_WORDS for w in other.split()) and other not in FLOATS
        return "struct_by_value" if is_struct else "pointer"
    fa, fb = FLOATS.get(ta), FLOATS.get(tb)
    if fa and fb and fa != fb:
        return "float_double"
    if bool(fa) != bool(fb) and not pa:
        return "float_int"
    return "benign"


def classify(log: str) -> list[dict]:
    lines = log.splitlines()
    out = []
    i = 0
    while i < len(lines):
        w = WARN.match(lines[i])
        if not w:
            i += 1
            continue
        rec = {"sym": w["sym"], "decl": f"{w['file']}:{w['line']}", "decl_text": "", "def": "", "def_text": "",
               "what": ""}
        j = i + 1
        if j < len(lines) and SRC.match(lines[j]):
            rec["decl_text"] = SRC.match(lines[j])["text"]
        previous = None  # the "previously declared here" note: the definition when nothing else names it
        while j < len(lines) and not WARN.match(lines[j]):
            n = NOTE.match(lines[j])
            text = SRC.match(lines[j + 1])["text"] if j + 1 < len(lines) and SRC.match(lines[j + 1]) else ""
            if n and ("mismatch" in n["what"] or "should match" in n["what"] or "bounds" in n["what"]) and not rec["def"]:
                rec["def"] = f"{n['file']}:{n['line']}"
                rec["what"] = n["what"]
                rec["def_text"] = text
            elif n and "previously declared here" in n["what"]:
                previous = (f"{n['file']}:{n['line']}", text)
            j += 1
        if previous and (not rec["def"] or not rec["def_text"]):
            rec["def"], rec["def_text"] = previous
        out.append(rec)
        i = j
    for r in out:
        r["kind"] = judge(r)
    return out


SEVERITY = ["overflow", "pointer_storage", "struct_by_value", "pointer", "float_double", "float_int", "void_return", "arg_count", "unprototyped", "data",
            "unparsed", "benign"]


FOUR_BYTES = {"u32", "s32", "int", "unsigned", "f32", "float", "BOOL", "vu32", "vs32"}
DATA_DECL = re.compile(r"^\s*(?:extern\s+)?(?:const\s+|volatile\s+|struct\s+)*(?P<type>[A-Za-z_]\w*)\s*(?P<ptr>[*\s]*)"
                       r"\s*(?:const\s+)?(?P<name>[A-Za-z_]\w*)\s*(?P<array>\[[^\]]*\])?")


def data_decl(text: str) -> tuple[str, bool, str | None] | None:
    """(element type, element is a pointer, array bound or None) of a one-line object declaration
    or definition; __declspec(...) and __attribute__((...)) are left out."""
    text = re.sub(r"__declspec\s*\([^)]*\)", "", text)
    text = re.sub(r"__attribute__\s*\(\(.*?\)\)", "", text)
    m = DATA_DECL.match(text)
    if not m:
        return None
    return m["type"], "*" in m["ptr"], (m["array"][1:-1].strip() if m["array"] else None)


def judge_data(r: dict) -> str:
    d, f = data_decl(r["decl_text"]), data_decl(r["def_text"])
    if not d or not f or not d[1] or f[1]:
        return "data"
    ftype, _, fbound = f
    if fbound is None or d[2] is not None:  # element for element: a scalar, or an array of pointers
        return "pointer_storage" if ftype in FOUR_BYTES else "data"
    if ftype in ("u8", "s8", "char") and fbound.isdigit() and int(fbound) < 8:  # one pointer over a few bytes
        return "pointer_storage"
    return "data"


FNPTR_OBJECT = re.compile(r"^[^(]*\(\s*\*\s*(?:const\s+)?\w+\s*(?:\[[^\]]*\])?\s*\)\s*\(")


def judge_fnptr_object(r: dict) -> str:
    """An object holding function pointers on one side: only its storage can break."""
    sides = [r["decl_text"], r["def_text"]]
    if all(FNPTR_OBJECT.search(s) for s in sides):
        return "benign"  # pointers on both sides; a prototype differs, which a call through it uses
    other = data_decl(next(s for s in sides if not FNPTR_OBJECT.search(s)))
    if not other:
        return "data"
    otype, optr, _ = other
    if optr or otype in POINTER_INTS:
        return "benign"
    return "pointer_storage" if otype in FOUR_BYTES else "data"


def judge(r: dict) -> str:
    """The most dangerous difference over the whole signature: GCC's note names only the first."""
    if FNPTR_OBJECT.search(r["decl_text"]) or FNPTR_OBJECT.search(r["def_text"]):
        return judge_fnptr_object(r)
    if "(" not in r["decl_text"] and r["decl_text"]:
        return judge_data(r)
    d, f = params(r["decl_text"]), params(r["def_text"])
    if not d or not f:
        return "benign" if "bounds" in r["what"] else "unparsed"
    (dret, dargs), (fret, fargs) = d, f
    dvoid, fvoid = dargs in ([], ["void"]), fargs in ([], ["void"])
    void_d, void_f = base_type(dret) == ("void", False), base_type(fret) == ("void", False)
    kinds = ["void_return" if void_f and not void_d else "benign" if void_d else kind_of(dret, fret)]
    if not dargs and not fvoid:
        kinds.append("unprototyped")
    elif not dvoid and not fvoid:
        kinds += [kind_of(a, b) for a, b in zip(dargs, fargs)]
        if len(dargs) < len(fargs) and "..." not in dargs:
            kinds.append("arg_count")
    elif dvoid != fvoid:
        kinds.append("arg_count")
    return min(kinds, key=SEVERITY.index)


VOID_DEF = re.compile(r"^void\s+(?P<name>\w+)\s*\([^;]*\)\s*\{?\s*$")
VALUE_DECL = re.compile(r"^\s*(?:extern\s+)?(?:const\s+|unsigned\s+|signed\s+|struct\s+)*"
                        r"(?!void\b|return\b|typedef\b|else\b)\w+\s*\**\s*(?P<name>\w+)\s*\([^;{}]*\)\s*;")
NOT_FUNCTIONS = {"if", "while", "for", "switch", "sizeof", "return"}


def void_value_uses(sources: dict[str, str]) -> list[dict]:
    """Values used from functions defined void. GCC's LTO merging does not report a declaration that
    differs from its definition only by a void return, and MWCC's void wrappers that end in a call left
    the callee's r3 for the caller. On AArch64 x0 survives only if GCC makes that call a tail call with
    x0 unchanged: `fn_80071794` loads its hook through x0 and its caller got 0 back. One row per
    declaring file whose code uses the value (assigned, compared, passed or returned)."""
    defs, decls = {}, collections.defaultdict(list)
    for src, text in sources.items():
        for i, line in enumerate(text.splitlines(), 1):
            m = VOID_DEF.match(line)
            if m:
                defs.setdefault(m["name"], f"{src}:{i}")
            m = VALUE_DECL.match(line)
            if m and m["name"] not in NOT_FUNCTIONS:
                decls[m["name"]].append(src)
    out = []
    for name, defined in defs.items():
        use = re.compile(r"(?:[=(,+\-*/&|!<>?:\[]|\breturn)\s*(?:\([^()]*\)\s*)?" + re.escape(name) + r"\s*\(")
        for src in sorted(set(decls.get(name, ()))):
            for i, line in enumerate(sources[src].splitlines(), 1):
                if use.search(line) and not VALUE_DECL.match(line):
                    out.append({"sym": name, "decl": f"{src}:{i}", "def": defined, "decl_text": line.strip(),
                                "def_text": "", "what": "value used from a void function", "kind": "void_return"})
                    break
    return out


NM_PATH = compile_game.GCC.parent / "aarch64-none-elf-nm"
SIZE_LINE = re.compile(r"^(?P<name>\S+) [A-Za-z] [0-9a-f]+ (?P<size>[0-9a-f]+)$")


def symbol_sizes(obj: Path) -> dict[str, int]:
    r = subprocess.run([str(NM_PATH), "-P", "-S", "--defined-only", str(obj)], capture_output=True, text=True,
                       errors="replace")
    out = {}
    for line in r.stdout.splitlines():
        m = SIZE_LINE.match(line)
        if m:
            out[m["name"]] = int(m["size"], 16)
    return out


def measure_sizes(recs: list[dict], decomp: Path, game: Path, work: Path, jobs: int) -> int:
    """Marks data declarations larger than their definition as "overflow"; returns how many rows could
    be measured. Declared sizes come from probes that include the declaring file (a source or a
    header) and size each symbol; defined sizes from the compile-game object of the defining source."""
    flags = compile_game.gcc_flags(decomp, game / "include") + ["-fno-common"]
    rows = [r for r in recs if "(" not in r["decl_text"] and r["def"].startswith(str(decomp / "src"))]
    by_file = collections.defaultdict(set)
    for r in rows:
        by_file[r["decl"].rsplit(":", 1)[0]].add(r["sym"])
    probes = work / "size_probes"
    probes.mkdir(parents=True, exist_ok=True)

    def probe(item: tuple[int, str, list[str]]) -> dict[str, int]:
        n, path, syms = item

        def run(tag: str, names: list[str]) -> dict[str, int] | None:
            src = probes / f"p{n}_{tag}.c"
            src.write_text(f'#include "{path}"\n' + "".join(f"char fzgx_size__{x}[sizeof({x})];\n" for x in names))
            obj = src.with_suffix(".o")
            r = subprocess.run([*compile_game.LAUNCHER, str(compile_game.GCC), *flags, "-c", str(src), "-o", str(obj)],
                               capture_output=True)
            if r.returncode:
                return None
            return {k[len("fzgx_size__"):]: v for k, v in symbol_sizes(obj).items() if k.startswith("fzgx_size__")}

        got = run("all", syms)
        if got is None:  # one incomplete type spoils the group: size each symbol alone
            got = {}
            for i, x in enumerate(syms):
                got.update(run(str(i), [x]) or {})
        return got

    items = [(i, f, sorted(v)) for i, (f, v) in enumerate(sorted(by_file.items()))]
    declared = collections.defaultdict(dict)
    with concurrent.futures.ThreadPoolExecutor(jobs) as ex:
        for (_, f, _), got in zip(items, ex.map(probe, items)):
            declared[f] = got
    defined_cache: dict[str, dict[str, int]] = {}
    measured = 0
    for r in rows:
        dsize = declared[r["decl"].rsplit(":", 1)[0]].get(r["sym"])
        src = rel(r["def"].rsplit(":", 1)[0], decomp)
        if src not in defined_cache:
            obj = game / "obj" / (src[:-2] + ".o")
            defined_cache[src] = symbol_sizes(obj) if obj.exists() else {}
        fsize = defined_cache[src].get(r["sym"])
        if dsize is None or fsize is None:
            continue
        measured += 1
        r["sizes"] = (dsize, fsize)
        if dsize > fsize:
            r["kind"] = "overflow"
    return measured


def rel(path: str, decomp: Path) -> str:
    """A source under src/ as the decomp's own paths name it; a header from the decomp's root."""
    p = str(path)
    for root in (str(decomp / "src") + "/", str(decomp) + "/"):
        if p.startswith(root):
            return p[len(root):]
    return p


def report(recs: list[dict], decomp: Path, head: str) -> str:
    order = SEVERITY
    by = collections.defaultdict(list)
    for r in recs:
        by[r["kind"]].append(r)
    syms = {r["sym"] for r in recs}
    md = [f"# Cross-file declaration mismatches — fzero-gx-decomp `{head}`", "",
          f"GCC's LTO type merging over the game archive's objects (`make abi-check`, `src/tools/abi_check.py`): "
          f"{len(recs)} mismatching declarations of {len(syms)} symbols, each listed with the file and line of the "
          f"declaration and of the definition it contradicts (GCC's own messages, with the source lines, are in "
          f"`lto.log` of the work directory). Kinds are explained in the tool; it does not resolve typedefs, so a "
          f"typedef of a scalar can read as a structure: the list is for triage. `unparsed` is to read by hand.", "",
          "| Kind | declarations | symbols |", "|---|---|---|"]
    for k in order:
        if by[k]:
            md.append(f"| {k} | {len(by[k])} | {len({r['sym'] for r in by[k]})} |")
    for k in order[:-1]:
        if not by[k]:
            continue
        if k == "overflow":
            md += ["", f"## {k}", "", "| Symbol | declared | defined | bytes declared / defined |", "|---|---|---|---|"]
            for r in sorted(by[k], key=lambda r: (r["sym"], r["decl"])):
                md.append(f"| `{r['sym']}` | `{rel(r['decl'], decomp)}` | `{rel(r['def'], decomp)}` | "
                          f"0x{r['sizes'][0]:X} / 0x{r['sizes'][1]:X} |")
            continue
        md += ["", f"## {k}", "", "| Symbol | declared | defined |", "|---|---|---|"]
        for r in sorted(by[k], key=lambda r: (r["sym"], r["decl"])):
            md.append(f"| `{r['sym']}` | `{rel(r['decl'], decomp)}` | `{rel(r['def'], decomp)}` |")
    return "\n".join(md) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--decomp", type=Path, required=True)
    ap.add_argument("--game", type=Path, required=True, help="make compile-game's output (with link_game.json)")
    ap.add_argument("--work", type=Path, required=True)
    ap.add_argument("--md", type=Path, required=True)
    ap.add_argument("--jobs", type=int, default=os.cpu_count())
    args = ap.parse_args()
    decomp = args.decomp.resolve()
    head = subprocess.run(["git", "-C", str(decomp), "rev-parse", "--short=9", "HEAD"], capture_output=True,
                          text=True).stdout.strip()
    objs = compile_lto(decomp, args.game, args.work, args.jobs)
    log = lto_log(objs, args.work, args.jobs)
    (args.work / "lto.log").write_text(log)
    recs = classify(log)
    sources = {s: (decomp / "src" / s).read_text(errors="replace") for s in game_sources(args.game)}
    seen = {(r["sym"], r["decl"].rsplit(":", 1)[0]) for r in recs}
    recs += [r for r in void_value_uses(sources)
             if (r["sym"], str(decomp / "src" / r["decl"].rsplit(":", 1)[0])) not in seen]
    for r in recs:
        if r["what"] == "value used from a void function":
            r["decl"], r["def"] = str(decomp / "src" / r["decl"]), str(decomp / "src" / r["def"])
    measured = measure_sizes(recs, decomp, args.game, args.work, args.jobs)
    print(f"object sizes measured for {measured} data declarations")
    args.md.write_text(report(recs, decomp, head))
    counts = collections.Counter(r["kind"] for r in recs)
    print(f"{len(recs)} mismatches: " + ", ".join(f"{k} {n}" for k, n in counts.most_common()))
    return 0


if __name__ == "__main__":
    sys.exit(main())
