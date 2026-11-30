#!/usr/bin/env python3
"""Link-level analysis of the decomp objects `compile_game.py` produced, as the port links them:
every module in one executable, the SDK the port replaces taken from src/platform.

Reads each object's global symbols (devkitA64 nm) and reports:
- duplicate strong definitions (same module, across modules; the per-module REL entry points
  `_prolog`/`_epilog`/`_unresolved`, which the port build renames, are counted apart);
- decomp definitions that the port's own objects also define (the SDK sources the port leaves out
  of the link) and those newlib/libgcc also define;
- undefined references no decomp object defines, attributed through the decomp's config
  (`units.json`, `symbols.txt`, `ldscript.tpl`): defined by the port or the C library, owned by a
  source that failed to compile, by an asm unit, by no unit at all (retail code with no C yet), a
  linker-script symbol, or unknown.

    python3 src/tools/link_game.py --decomp DIR --objs DIR --port-objs DIR [--json FILE] [--md FILE]
"""
import argparse
import collections
import concurrent.futures
import json
import os
import re
import subprocess
import sys
from pathlib import Path

DEVKITPRO = Path(os.environ.get("DEVKITPRO", "/opt/devkitpro"))
NM = DEVKITPRO / "devkitA64/bin/aarch64-none-elf-nm"
GCC = DEVKITPRO / "devkitA64/bin/aarch64-none-elf-gcc"
ENTRY_POINTS = {"_prolog", "_epilog", "_unresolved"}
STRONG = set("TDBRG")
SYMBOL_LINE = re.compile(r"^(\S+) = (\.\w+):0x([0-9A-Fa-f]+); // (.*)$")
LDSCRIPT_SYMBOL = re.compile(r"^\s*(\w+)\s*=", re.M)
# The decomp's matching tooling: interior references its object-level pool binding resolves
# (`OWNER__fzgx_offset_HEX`), and the literal-pool primers and sinks it compiles into `.fzgxpool`.
INTERIOR = re.compile(r"__fzgx_offset_[0-9A-Fa-f]+$")
SPLIT_LINE = re.compile(r"^\s+(\.\w+)\s+start:0x([0-9A-Fa-f]+) end:0x([0-9A-Fa-f]+)")
TOOLING = re.compile(r"fzgx|primer|(^|_)pool_")


def nm(path: Path) -> list[tuple[str, str]]:
    """(name, type letter) of every global symbol, undefined ones included."""
    r = subprocess.run([str(NM), "-P", "-g", str(path)], capture_output=True, text=True, errors="replace")
    out = []
    for line in r.stdout.splitlines():
        parts = line.split()
        if len(parts) >= 2 and not line.endswith(":"):
            out.append((parts[0], parts[1]))
    return out


def library_definitions() -> set[str]:
    """Symbols newlib, libm and libgcc define (the C library the Switch link pulls in)."""
    names = set()
    libs = subprocess.run([str(GCC), "-print-file-name=libc.a"], capture_output=True, text=True).stdout.strip()
    libdir = Path(libs).parent
    libgcc = Path(subprocess.run([str(GCC), "-print-libgcc-file-name"], capture_output=True, text=True).stdout.strip())
    for lib in (libdir / "libc.a", libdir / "libm.a", libgcc):
        if lib.exists():
            for name, kind in nm(lib):
                if kind.upper() in STRONG | {"W", "V"} and kind != "U":
                    names.add(name)
    return names


def _module_files(decomp: Path, name: str) -> list[tuple[str, Path]]:
    cfg = decomp / "config/GFZE01"
    return [("main", cfg / name)] + [(p.parent.name, p) for p in sorted(cfg.glob(f"*/{name}"))]


def config_symbols(decomp: Path) -> dict[str, list[dict]]:
    """name -> [{module, type, scope, section, address}] from every module's symbols.txt."""
    cfg = decomp / "config/GFZE01"
    found = collections.defaultdict(list)
    for module, path in _module_files(decomp, "symbols.txt"):
        for line in path.read_text(errors="replace").splitlines():
            m = SYMBOL_LINE.match(line)
            if not m:
                continue
            attrs = dict(a.split(":", 1) for a in m[4].split() if ":" in a)
            found[m[1]].append({"module": module, "type": attrs.get("type", "?"),
                                "scope": attrs.get("scope", "?"), "section": m[2], "address": int(m[3], 16)})
    return found


def split_ranges(decomp: Path) -> dict[tuple[str, str], list[tuple[int, int, str]]]:
    """(module, section) -> [(start, end, source)] from every module's splits.txt: the source file
    whose unit holds each address range, data included (units.json lists functions only)."""
    ranges = collections.defaultdict(list)
    for module, path in _module_files(decomp, "splits.txt"):
        src = None
        for line in path.read_text(errors="replace").splitlines():
            if line and not line[0].isspace() and line.endswith(":"):
                src = line[:-1]
            elif src and (m := SPLIT_LINE.match(line)):
                ranges[(module, m[1])].append((int(m[2], 16), int(m[3], 16), src))
    return ranges


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--decomp", type=Path, required=True)
    ap.add_argument("--objs", type=Path, required=True, help="compile_game.py --out directory")
    ap.add_argument("--port-objs", type=Path, required=True, help="the port's Switch objects ($(BUILD_DIR)/nx/obj)")
    ap.add_argument("--json", type=Path, default=None, help="default: OBJS/link_game.json")
    ap.add_argument("--md", type=Path, default=None, help="also write the summary as Markdown")
    args = ap.parse_args()
    decomp = args.decomp.resolve()
    head = subprocess.run(["git", "-C", str(decomp), "rev-parse", "--short=9", "HEAD"],
                          capture_output=True, text=True).stdout.strip() or "?"
    results = json.loads((args.objs / "compile_game.json").read_text())
    ok = [r for r in results if r["ok"]]
    failed = {r["source"] for r in results if not r["ok"]}
    compiled = {r["source"] for r in results}

    def scan(r: dict):
        return r, nm(args.objs / "obj" / (r["source"][:-2] + ".o"))

    defs = collections.defaultdict(list)      # name -> [(source, module)]
    weak = collections.defaultdict(list)
    refs = collections.defaultdict(set)       # name -> {source}
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count()) as ex:
        for r, syms in ex.map(scan, ok):
            for name, kind in syms:
                if kind == "U":
                    refs[name].add(r["source"])
                elif kind in STRONG:
                    defs[name].append((r["source"], r["module"]))
                elif kind in ("W", "V", "C"):
                    weak[name].append((r["source"], r["module"]))

    port_defs = {}
    for obj in sorted(args.port_objs.rglob("*.o")):
        for name, kind in nm(obj):
            if kind in STRONG | {"W", "V"}:
                port_defs.setdefault(name, str(obj.relative_to(args.port_objs)))
    libc = library_definitions()

    # duplicates
    dup_entry, dup_tooling, dup_same, dup_cross = {}, {}, {}, {}
    for name, where in defs.items():
        if len(where) < 2:
            continue
        mods = {m for _, m in where}
        target = (dup_entry if name in ENTRY_POINTS else dup_tooling if TOOLING.search(name)
                  else dup_same if len(mods) == 1 else dup_cross)
        target[name] = sorted(where)

    # decomp definitions the port or the C library also has
    port_clash = collections.defaultdict(list)  # decomp source -> [names]
    libc_clash = collections.defaultdict(list)
    for name, where in defs.items():
        for src, _ in where:
            if name in port_defs:
                port_clash[src].append(name)
            elif name in libc:
                libc_clash[src].append(name)

    # undefined references, attributed
    unit_of = {}
    compiled_of = {}  # unit source -> the file compile_game.py compiled for it (its TU when collapsed)
    for u in json.loads((decomp / "config/GFZE01/units.json").read_text()):
        src = u.get("tu") if u.get("tu") in compiled else u.get("source")
        compiled_of[u.get("source")] = src
        for s in u.get("symbols", []):
            unit_of.setdefault(s, (src, bool(u.get("asm"))))
    cfg = config_symbols(decomp)
    splits = split_ranges(decomp)
    # Data symbols are in no unit's symbol list: their owner is the split range holding them.
    for name, entries in cfg.items():
        if name in unit_of:
            continue
        for e in entries:
            for start, end, src in splits.get((e["module"], e["section"]), ()):
                if start <= e["address"] < end:
                    unit_of[name] = (compiled_of.get(src, src), False)
                    break
            if name in unit_of:
                break
    ld = set(LDSCRIPT_SYMBOL.findall((decomp / "config/GFZE01/ldscript.tpl").read_text()))
    undefined = {n: sorted(s) for n, s in refs.items() if n not in defs and n not in weak}
    by_cause = collections.defaultdict(dict)
    for name, users in sorted(undefined.items()):
        if name in port_defs:
            cause = "port"
        elif name in libc:
            cause = "libc"
        elif name in ld:
            cause = "linker_script"
        elif name in unit_of and unit_of[name][1]:
            cause = "asm_unit"
        elif name in unit_of and unit_of[name][0] in failed:
            cause = "failed_source"
        elif name in unit_of and unit_of[name][0] in compiled:
            cause = "owner_lacks"
        elif name in unit_of:
            cause = "unit_not_compiled"
        elif name in cfg:
            cause = "no_c" if all(c["type"] == "function" for c in cfg[name]) else "no_c_data"
        elif INTERIOR.search(name):
            cause = "interior_offset"
        elif TOOLING.search(name):
            cause = "tooling"
        else:
            cause = "unknown"
        by_cause[cause][name] = {"users": users, "owner": unit_of.get(name, (None,))[0],
                                 "config": cfg.get(name, [])}

    report = {"decomp_head": head, "objects": len(ok), "failed_sources": len(failed),
              "duplicates": {"entry_points": dup_entry, "tooling": dup_tooling, "same_module": dup_same,
                             "cross_module": dup_cross},
              "port_clash": {k: sorted(v) for k, v in sorted(port_clash.items())},
              "libc_clash": {k: sorted(v) for k, v in sorted(libc_clash.items())},
              "undefined": by_cause}
    out_json = args.json or args.objs / "link_game.json"
    out_json.write_text(json.dumps(report, indent=1, sort_keys=True) + "\n")

    md = summary(report)
    print(md)
    if args.md:
        args.md.write_text(md)
    return 0


def _module_counts(entries) -> str:
    c = collections.Counter(m for where in entries for m in {m for _, m in where})
    return ", ".join(f"{m} {n}" for m, n in sorted(c.items(), key=lambda kv: (-kv[1], kv[0])))


def summary(rep: dict) -> str:
    dup, und = rep["duplicates"], rep["undefined"]
    lines = [f"# Port link analysis — fzero-gx-decomp `{rep['decomp_head']}`", "",
             f"{rep['objects']} objects from `make compile-game` ({rep['failed_sources']} sources did not "
             "compile and are absent), global symbols read with devkitA64 `nm`, every module linked into "
             "one executable as the port does. Generated by `src/tools/link_game.py`.", "",
             "## Duplicate strong definitions", "",
             "| Kind | symbols |", "|---|---|",
             f"| REL entry points (`_prolog`/`_epilog`/`_unresolved`, renamed per module by the port) | "
             f"{len(dup['entry_points'])} |",
             f"| matching-tooling primers (`.fzgxpool`) | {len(dup['tooling'])} |",
             f"| within one module | {len(dup['same_module'])} |",
             f"| across modules | {len(dup['cross_module'])} |", ""]
    for title, key in (("Matching-tooling primers", "tooling"), ("Within one module", "same_module"),
                       ("Across modules", "cross_module")):
        if dup[key]:
            lines += [f"{title} (by module: {_module_counts(dup[key].values())}):", ""]
            for name, where in sorted(dup[key].items()):
                lines.append(f"- `{name}`: " + ", ".join(f"`{s}`" for s, _ in where))
            lines.append("")
    lines += ["## Decomp definitions that the port or the C library also has", "",
              f"- defined by the port's own objects: {sum(map(len, rep['port_clash'].values()))} symbols in "
              f"{len(rep['port_clash'])} decomp sources (the SDK the port replaces: left out of the link)",
              f"- defined by newlib/libm/libgcc: {sum(map(len, rep['libc_clash'].values()))} symbols in "
              f"{len(rep['libc_clash'])} decomp sources", ""]
    for src, names in rep["libc_clash"].items():
        lines.append(f"  - `{src}`: " + ", ".join(f"`{n}`" for n in names[:12])
                     + (f" (+{len(names) - 12})" if len(names) > 12 else ""))
    lines += ["", "## Undefined references", "",
              "| Owner of the missing definition | symbols | referencing objects |", "|---|---|---|"]
    labels = {"port": "the port (`src/platform`, `src/compat`)", "libc": "newlib/libm/libgcc",
              "linker_script": "the decomp's linker script (hardware registers, arena bounds)",
              "failed_source": "a source that does not compile yet", "asm_unit": "an asm unit (no C)",
              "unit_not_compiled": "a unit the probe list does not compile",
              "owner_lacks": "a source that compiles but does not define it (guarded for MWCC, or lost)",
              "no_c": "retail code with no C unit yet (function)", "no_c_data": "retail data with no C unit yet",
              "interior_offset": "an interior reference `OWNER__fzgx_offset_HEX` (resolved by the matching "
                                 "build's object-level pool binding, never defined in C)",
              "tooling": "a matching-tooling primer or sink (`fzgx_*`, `*primer*`)",
              "unknown": "nothing in the decomp config"}
    for cause in labels:
        entries = und.get(cause, {})
        users = {u for e in entries.values() for u in e["users"]}
        lines.append(f"| {labels[cause]} | {len(entries)} | {len(users)} |")
    lines.append("")
    owners = collections.Counter(e["owner"] for e in und.get("failed_source", {}).values())
    if owners:
        lines += ["Sources that do not compile, by the undefined symbols they own:", "",
                  "| Source | symbols |", "|---|---|"]
        lines += [f"| `{src}` | {n} |" for src, n in sorted(owners.items(), key=lambda kv: (-kv[1], kv[0]))[:30]]
        if len(owners) > 30:
            lines.append(f"| … {len(owners) - 30} more sources | {sum(sorted(owners.values())[:-30])} |")
        lines.append("")
    users = collections.Counter(u for e in und.get("interior_offset", {}).values() for u in e["users"])
    if users:
        lines += ["Interior references by referencing object: "
                  + ", ".join(f"`{u}` {n}" for u, n in sorted(users.items(), key=lambda kv: (-kv[1], kv[0]))), ""]
    for cause in ("asm_unit", "failed_source", "owner_lacks", "no_c", "no_c_data", "tooling", "unit_not_compiled",
                  "unknown"):
        entries = und.get(cause, {})
        if not entries:
            continue
        lines += [f"### {labels[cause]}", ""]
        for name, e in sorted(entries.items(), key=lambda kv: (-len(kv[1]["users"]), kv[0]))[:40]:
            mods = sorted({c["module"] for c in e["config"]})
            extra = f" (owner `{e['owner']}`)" if e["owner"] else (f" ({', '.join(mods)})" if mods else "")
            lines.append(f"- `{name}`{extra}: {len(e['users'])} objects, e.g. `{e['users'][0]}`")
        if len(entries) > 40:
            lines.append(f"- … {len(entries) - 40} more in `link_game.json`")
        lines.append("")
    return "\n".join(lines)


if __name__ == "__main__":
    sys.exit(main())
