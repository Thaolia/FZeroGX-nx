#!/usr/bin/env python3
"""Compile the fzero-gx-decomp C sources with clang for non-GameCube targets.

Measures what blocks a native port: every source the matching build compiles is
syntax-checked (`-fsyntax-only`) for a 32-bit big-endian PowerPC target (same
data model as the GameCube, isolates CodeWarrior dialect issues) and for
AArch64 LP64 (the Switch). Diagnostics are classified per category, module and
kind of source. The decomp tree is only read, never written.
"""
from __future__ import annotations

import argparse
import collections
import concurrent.futures
import hashlib
import json
import os
import re
import subprocess
import sys
from pathlib import Path

TARGETS = {
    "ppc32": "powerpc-none-eabi",
    "a64": "aarch64-none-elf",
}

# BUILD_VERSION is the index of the version in configure.py's VERSIONS.
VERSIONS = ["GFZE01", "GFZP01", "GFZJ01"]

DIAG_RE = re.compile(
    r"^(?P<file>[^:\n]+):(?P<line>\d+):(?P<col>\d+): (?P<sev>fatal error|error|warning): "
    r"(?P<msg>.*?)(?: \[(?P<flag>-W[^\]]+)\])?$",
    re.M,
)

# Ordered: the first match wins.
CATEGORIES = [
    ("missing_header", re.compile(r"file not found")),
    ("inline_asm", re.compile(r"\basm\b|invalid instruction|unknown register|invalid operand|"
                              r"unrecognized instruction|invalid output constraint|invalid input constraint")),
    ("layout_check", re.compile(r"'layout_(size|offset)_\w*' declared as an array with a negative size")),
    ("negative_array", re.compile(r"declared as an array with a negative size|array size is negative")),
    ("mwcc_intrinsic", re.compile(r"(implicit declaration of function|call to undeclared function) '__\w+'")),
    ("ptr_int_cast", re.compile(r"cast to smaller integer type|from smaller integer type|pointer-to-int|int-to-pointer|"
                                r"incompatible (integer to pointer|pointer to integer) conversion|"
                                r"makes (integer from pointer|pointer from integer)")),
    ("declspec", re.compile(r"__declspec|declspec")),
    ("pragma", re.compile(r"pragma")),
    ("conflicting_decl", re.compile(r"conflicting types|redefinition of|redeclar|"
                                    r"previous (definition|declaration)")),
    ("implicit_function", re.compile(r"implicit declaration of function|call to undeclared function")),
    ("type_mismatch", re.compile(r"incompatible|invalid operands|cannot be|assigning to")),
]

# Source-level constructs a port must replace, counted whatever the compiler says.
SOURCE_SCANS = {
    "asm_block": re.compile(r"\b(asm|__asm__?)\s*(\(|\{|void|volatile|static|[a-zA-Z_]+\s*\()"),
    "hw_literal": re.compile(r"\b0x(CC00|CC008|E000)[0-9A-Fa-f]{2,4}\b"),
    "paired_single": re.compile(r"\bpsq_(l|st)u?x?\b|__vec2x32float__"),
    "mwcc_intrinsic": re.compile(r"\b__(fabs|rlwnm|rlwinm|cntlzw|fmadds|fnmsubs|fres|frsqrte|dcbz|dcbf|dcbst|"
                                 r"lwbrx|stwbrx|lhbrx|sthbrx|sync|isync|mfspr|mtspr|abs|labs|"
                                 r"begin_critical_region|end_critical_region)\s*\("),
    "declspec_section": re.compile(r"__declspec\s*\(\s*section"),
    "pragma": re.compile(r"^\s*#\s*pragma\b", re.M),
}


# Decomp sources the port replaces with its own implementation: not compiled, not probed.
PORT_REPLACED = {
    # Relocates a REL image in place: its 32-bit offset fields cannot hold an LP64 address.
    "dol/os/OSLink.c": "src/platform/os/os_module.c",
}


def version_sources(decomp: Path, version: str) -> list[dict]:
    """The C files to compile for VERSION, from the decomp's version manifest: the files configure.py selects for it, then
    its `arm_files` (USA units with `#ifdef VERSION_<ID>` arms that the version does not build, `arm` True): compiled with
    the version's defines they carry the arms into the link instead of the USA object."""
    import tempfile
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / "manifest.json"
        run = subprocess.run([sys.executable, str(decomp / "tools/portable/version_manifest.py"), "--version", version,
                              "--out", str(out)], capture_output=True, text=True, errors="replace")
        if run.returncode:
            sys.exit(f"version_manifest.py --version {version} failed (exit {run.returncode}):\n{run.stdout}{run.stderr}")
        entry = json.loads(out.read_text())["versions"][version]
    seen: dict[str, dict] = {}
    for arm, rows in ((False, entry["files"]), (True, entry.get("arm_files", []))):
        for f in rows:
            if f["file"].endswith(".c") and (decomp / "src" / f["file"]).exists() and f["file"] not in PORT_REPLACED:
                seen.setdefault(f["file"], {"source": f["file"], "module": f["module"], "kind": f["kind"], "arm": arm})
    return sorted(seen.values(), key=lambda e: e["source"])


def unit_sources(decomp: Path, version: str = "GFZE01") -> list[dict]:
    """Every C file the matching build compiles, once: real unit sources and whole TU files."""
    if version != "GFZE01":
        return version_sources(decomp, version)
    units = json.loads((decomp / "config/GFZE01/units.json").read_text())
    per_tu = collections.Counter(u["tu"] for u in units if u.get("tu"))
    seen: dict[str, dict] = {}
    for u in units:
        if u.get("asm"):
            continue
        if u.get("tu"):
            rel = u["tu"]
            # tu_whole: the TU already links as one unit (R1 met); tu_split: still several units.
            kind = "tu_whole" if per_tu[rel] == 1 and u.get("collapsed") else "tu_split"
        else:
            rel = u["source"]
            kind = "data" if u.get("data") else ("collapsed" if u.get("collapsed") else "unit")
        if not rel.endswith(".c") or not (decomp / "src" / rel).exists() or rel in PORT_REPLACED:
            continue
        seen.setdefault(rel, {"source": rel, "module": u["module"], "kind": kind})
    return sorted(seen.values(), key=lambda e: e["source"])


def write_sdk_addresses(decomp: Path, out_include: Path, version: str = "GFZE01") -> None:
    """Same header configure.py generates under build/<version>/include."""
    template = decomp / "config" / version / "ldscript.tpl"
    addresses = re.findall(r"^\s*(\w+)\s*=\s*(0x[0-9A-Fa-f]+)\s*;", template.read_text(), re.M)
    content = "/* Generated from ldscript.tpl by fzero-gx-port probe_build.py. */\n" + "".join(
        f"#define FZGX_ADDR_{name} {address}\n" for name, address in addresses)
    out_include.mkdir(parents=True, exist_ok=True)
    header = out_include / "sdk_addresses.h"
    if not header.exists() or header.read_text() != content:
        header.write_text(content)


QUOTED_TYPE = re.compile(r"'([^']*)'(?: \(aka '([^']*)'\))?")
_LONG = re.compile(r"\b(unsigned |signed )?long( int)?\b")
_INT = re.compile(r"\b(unsigned |signed )?int\b")


def _decayed(t: str) -> str:
    """Arrays and functions decay to pointers; a pointer's own qualifiers do not matter."""
    t = re.sub(r"\(\*\)\s*\[\d*\]", "*", t)
    t = re.sub(r"\s*\[\d*\]$", " *", t)
    t = t.replace("(*)(", "(")
    t = re.sub(r"\*\s*(const|volatile)\b", "*", t)
    return re.sub(r"\s+", " ", t).replace(" *", "*").strip()


def _width_free(t: str) -> str:
    t = re.sub(r"\blong long\b", "LL", t)
    t = _LONG.sub(lambda m: f"{m[1] or ''}W", t)
    return _INT.sub(lambda m: f"{m[1] or ''}W", t)


def is_ptr_width(msg: str) -> bool:
    """An incompatible-pointer diagnostic whose two types differ only by `long` against `int`:
    a 64-bit pointee (uptr/sptr) over 32-bit data, or the reverse, under LP64."""
    if "incompatible" not in msg or "pointer types" not in msg:
        return False
    types = [_decayed(m[2] or m[1]) for m in QUOTED_TYPE.finditer(msg)][:2]
    if len(types) != 2 or types[0] == types[1]:
        return False
    return _width_free(types[0]) == _width_free(types[1])


def classify(msg: str) -> str:
    if is_ptr_width(msg):
        return "ptr_width"
    for name, rx in CATEGORIES:
        if rx.search(msg):
            return name
    return "other"


def compile_one(clang: str, triple: str, decomp: Path, out_include: Path, rel: str,
                extra: tuple[str, ...] = ()) -> list[dict]:
    src = decomp / "src" / rel
    cmd = [
        clang, f"--target={triple}", "-fsyntax-only", "-std=gnu11", "-ffreestanding", "-nostdinc",
        "-fno-builtin", "-ferror-limit=0", "-fno-caret-diagnostics", "-fno-color-diagnostics",
        "-fdeclspec",
        "-Wno-everything", "-Wpointer-to-int-cast", "-Wint-to-pointer-cast", "-Wint-conversion",
        "-Wincompatible-pointer-types", "-Wincompatible-function-pointer-types", "-Wunknown-pragmas",
        "-I", str(decomp / "include"), "-I", str(out_include),
        f"-DBUILD_VERSION={VERSIONS.index('GFZE01')}", "-DVERSION_GFZE01", "-DNDEBUG=1",
        *extra,
        str(src),
    ]
    proc = subprocess.run(cmd, cwd=decomp, capture_output=True, text=True, errors="replace")
    diags = []
    for m in DIAG_RE.finditer(proc.stderr):
        sev = "error" if m["sev"] != "warning" else "warning"
        diags.append({
            "file": os.path.relpath(m["file"], decomp) if os.path.isabs(m["file"]) else m["file"],
            "line": int(m["line"]),
            "severity": sev,
            "category": classify(m["msg"]),
            "message": m["msg"],
        })
    if proc.returncode != 0 and not any(d["severity"] == "error" for d in diags):
        diags.append({"file": rel, "line": 0, "severity": "error", "category": "other",
                      "message": f"clang exit {proc.returncode}: {proc.stderr.strip()[-300:]}"})
    return diags


def scan_source(path: Path) -> dict[str, int]:
    text = path.read_text(errors="replace")
    return {name: len(rx.findall(text)) for name, rx in SOURCE_SCANS.items()}


def probe(args: argparse.Namespace) -> int:
    decomp = args.decomp.resolve()
    out = args.out.resolve()
    if not (decomp / "config/GFZE01/units.json").exists():
        print(f"error: {decomp} is not a fzero-gx-decomp checkout", file=sys.stderr)
        return 2
    out_include = out / "include"
    write_sdk_addresses(decomp, out_include)
    sources = unit_sources(decomp)
    if args.module:
        sources = [s for s in sources if s["module"] in args.module]
    if args.limit:
        sources = sources[: args.limit]
    head = subprocess.run(["git", "-C", str(decomp), "rev-parse", "--short", "HEAD"],
                          capture_output=True, text=True).stdout.strip()

    scans = {s["source"]: scan_source(decomp / "src" / s["source"]) for s in sources}
    report = {"decomp": str(decomp), "head": head, "targets": {}, "sources": sources, "scans": scans,
              "compat": bool(args.compat)}
    extra: tuple[str, ...] = ()
    if args.compat:
        # The port's build: intrinsics from src/compat, and a call to an undeclared function is
        # an error again (-Wno-everything turned it into a silent implicit int).
        compat_h = Path(__file__).resolve().parent / "compat/mwcc_intrinsics.h"
        extra = ("-include", str(compat_h), "-Werror=implicit-function-declaration")

    for target in args.targets:
        triple = TARGETS[target]
        results: dict[str, list[dict]] = {}
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
            futures = {pool.submit(compile_one, args.clang, triple, decomp, out_include, s["source"], extra): s
                       for s in sources}
            for n, fut in enumerate(concurrent.futures.as_completed(futures), 1):
                results[futures[fut]["source"]] = fut.result()
                if n % 250 == 0:
                    print(f"  {target}: {n}/{len(sources)}", file=sys.stderr)
        report["targets"][target] = {"triple": triple, "results": results}
        print(f"{target}: {len(sources)} files checked", file=sys.stderr)

    out.mkdir(parents=True, exist_ok=True)
    (out / "probe.json").write_text(json.dumps(report, indent=1))
    summary = summarize(report)
    (out / "probe_summary.md").write_text(summary)
    print(summary)
    return 0


def summarize(report: dict) -> str:
    sources = {s["source"]: s for s in report["sources"]}
    title = "Port probe with src/compat" if report.get("compat") else "Port probe"
    lines = [f"# {title} — fzero-gx-decomp `{report['head']}`", ""]
    lines.append(f"{len(sources)} C files (asm units excluded). Counts are clang diagnostics; "
                 "a file with a fatal error stops early, so later errors in it are hidden.")
    replaced = ", ".join(f"`{k}` (`{v}`)" for k, v in sorted(PORT_REPLACED.items()))
    lines.append(f"Not probed, replaced by the port: {replaced}.")
    lines.append("")
    for target, data in report["targets"].items():
        results = data["results"]
        clean = sum(1 for r in results.values() if not any(d["severity"] == "error" for d in r))
        lines += [f"## {target} (`{data['triple']}`)", "",
                  f"Files without errors: **{clean}/{len(results)}**", ""]

        by_kind: dict[str, list[int]] = collections.defaultdict(lambda: [0, 0])
        for src, r in results.items():
            k = sources[src]["kind"]
            by_kind[k][1] += 1
            if not any(d["severity"] == "error" for d in r):
                by_kind[k][0] += 1
        lines += ["| Kind | clean / files |", "|---|---|"]
        lines += [f"| {k} | {v[0]} / {v[1]} |" for k, v in sorted(by_kind.items())]
        lines.append("")

        # A header error is reported once per including file: count each distinct site once too.
        cat_total: collections.Counter = collections.Counter()
        cat_sites: dict[str, set] = collections.defaultdict(set)
        cat_files: dict[str, set] = collections.defaultdict(set)
        for src, r in results.items():
            for d in r:
                if d["severity"] != "error":
                    continue
                cat_total[d["category"]] += 1
                cat_sites[d["category"]].add((d["file"], d["line"], d["message"]))
                cat_files[d["category"]].add(src)
        lines += ["| Error category | diagnostics | distinct sites | files affected |", "|---|---|---|---|"]
        for cat, n in cat_total.most_common():
            lines.append(f"| {cat} | {n} | {len(cat_sites[cat])} | {len(cat_files[cat])} |")
        lines.append("")

        warn_total: collections.Counter = collections.Counter(
            d["category"] for r in results.values() for d in r if d["severity"] == "warning")
        if warn_total:
            lines += ["| Warning category | diagnostics |", "|---|---|"]
            lines += [f"| {cat} | {n} |" for cat, n in warn_total.most_common()]
            lines.append("")

        by_module: dict[str, list[int]] = collections.defaultdict(lambda: [0, 0, 0])
        for src, r in results.items():
            m = sources[src]["module"]
            errs = sum(1 for d in r if d["severity"] == "error")
            by_module[m][0] += 1
            by_module[m][1] += errs == 0
            by_module[m][2] += errs
        lines += ["| Module | files | clean | errors |", "|---|---|---|---|"]
        for m, (n, c, e) in sorted(by_module.items(), key=lambda kv: (-kv[1][2], kv[0])):
            lines.append(f"| {m} | {n} | {c} | {e} |")
        lines.append("")

        top: collections.Counter = collections.Counter()
        for r in results.values():
            for d in r:
                if d["severity"] == "error" and d["category"] in ("other", "type_mismatch"):
                    top[re.sub(r"'[^']*'", "'…'", d["message"])] += 1
        if top:
            lines += ["Most frequent uncategorised errors:", ""]
            lines += [f"- {n} × `{msg}`" for msg, n in top.most_common(12)]
            lines.append("")

    totals: collections.Counter = collections.Counter()
    for s in report["scans"].values():
        totals.update(s)
    lines += ["## Source constructs a platform layer must replace", "",
              "| Construct | occurrences | files |", "|---|---|---|"]
    for name in SOURCE_SCANS:
        files = sum(1 for s in report["scans"].values() if s.get(name))
        lines.append(f"| {name} | {totals[name]} | {files} |")
    lines.append("")
    return "\n".join(lines)


# --- docs/DECOMP_REQUESTS.md ---------------------------------------------------------------
# Hand-off to the decomp project: sources that are not yet portable to LP64, one entry per file.
# Only AArch64 errors that the PPC32 run does not have, plus pointer/integer cast warnings and
# pointers mixing 64-bit and 32-bit pointees, are listed automatically: those are what the data
# model change breaks, i.e. what the port/portable-types work has still to convert. CodeWarrior
# dialect and TU-collapse errors (common to both targets) are tracked by the decomp's own R1 work
# and summarised only.

REQUEST_CATEGORIES = ("ptr_int_cast", "ptr_width", "layout_check", "negative_array", "type_mismatch",
                      "conflicting_decl", "inline_asm", "mwcc_intrinsic", "other")
MAX_SITES = 12

FIX_EN = {
    "ptr_int_cast": "an integer holds an address: retype it `uptr`/`sptr` (`tools/portable/ptrcast.py`, "
                    "`ptrbases.py`, `ptrfields.py`, `ptrglobals.py` or `ptrreturns.py` depending on the site; "
                    "`i2p_census.py` tells which)",
    "ptr_width": "a pointer's pointee is 64-bit (`uptr`/`sptr`) on one side and 32-bit (`u32`/`s32`) on "
                 "the other: under LP64 the accesses read or write 8-byte words over 4-byte data (or the "
                 "reverse); give the pointer the width of the data it walks, `u32 *` over 32-bit words and "
                 "`uptr *` only over real address slots",
    "layout_check": "a struct changes size under LP64: a field is `long`, a pointer, or an integer that holds "
                    "an address; give the field a fixed-width type, or a `uptr` and a port-only layout check",
    "negative_array": "a compile-time size assertion fails under LP64 only: same cause as a layout check",
    "type_mismatch": "a type differs between pointer and integer only under LP64: align the declarations on "
                     "`uptr`/`sptr` or a real pointer type",
    "conflicting_decl": "two prototypes disagree only under LP64 (`u32` vs `uptr` typically): give every "
                        "prototype the same type",
    "inline_asm": "assembly that compiles for PPC32 only: provide a C version for non-MWCC builds",
    "mwcc_intrinsic": "a CodeWarrior intrinsic: guard it, or call a portable helper for non-MWCC builds",
    "other": "AArch64-only error: inspect",
}
FIX_FR = {
    "ptr_int_cast": "un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, "
                    "`ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; "
                    "`i2p_census.py` indique lequel)",
    "ptr_width": "la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) "
                 "de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 "
                 "(ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des "
                 "mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse",
    "layout_check": "une struct change de taille en LP64 : un champ est `long`, un pointeur, ou un entier qui "
                    "porte une adresse ; lui donner un type à taille fixe, ou un `uptr` et un contrôle de layout "
                    "propre au port",
    "negative_array": "une assertion de taille à la compilation échoue seulement en LP64 : même cause qu'un "
                      "contrôle de layout",
    "type_mismatch": "un type diffère entre pointeur et entier seulement en LP64 : aligner les déclarations "
                     "sur `uptr`/`sptr` ou un vrai type pointeur",
    "conflicting_decl": "deux prototypes divergent seulement en LP64 (`u32` contre `uptr` en général) : donner "
                        "le même type à chaque prototype",
    "inline_asm": "assembleur qui ne compile que pour PPC32 : fournir une version C pour les builds non-MWCC",
    "mwcc_intrinsic": "intrinsic CodeWarrior : la garder sous condition, ou appeler une fonction portable hors MWCC",
    "other": "erreur propre à AArch64 : à examiner",
}
TEXT = {
    "en": {
        "twin": "Version française : [DECOMP_REQUESTS.fr.md](DECOMP_REQUESTS.fr.md)",
        "title": "Decomp requests — sources to convert in `port/portable-types`",
        "intro": [
            "Hand-off from the Switch port to [fzero-gx-decomp](https://github.com/Thaolia/fzero-gx-decomp), "
            "branch `port/portable-types`. The port never edits the decomp: every change listed here is made "
            "in the decomp repository.",
            "",
            "Every change must keep the matching build: `python3 configure.py --version GFZE01 && ninja` prints "
            "`16 files OK`, and `tools/portable/mwcc_objs.py compare BEFORE AFTER` reports 0 differing objects "
            "(see `docs/PORTABLE_TYPES.md` in the decomp).",
            "",
            "Generated by `python3 src/probe_build.py --requests` from the last probe. The automatic list "
            "holds AArch64 errors the PPC32 run does not have, pointer/integer cast warnings and pointers whose "
            "pointee is 64-bit on one side and 32-bit on the other (`ptr_width`): what the "
            "LP64 data model breaks. Manual entries (run-time bugs, endianness) go between the `manual` "
            "markers and survive regeneration. Sources the port replaces (`PORT_REPLACED` in "
            "`src/probe_build.py`, e.g. `src/dol/os/OSLink.c`) are not probed.",
        ],
        "summary": "Summary",
        "head": "decomp HEAD",
        "files": "files with requests",
        "sites": "sites",
        "common": "Errors common to PPC32 and AArch64 (CodeWarrior dialect, TU collapse; tracked by the decomp's R1 work, not listed here)",
        "manual": "Manual entries",
        "auto": "Automatic entries",
        "fixed": "Fixed (no longer reported by the probe)",
        "fixed_at": "fixed at",
        "replaced_at": "not probed from `{head}` on: replaced by the port (`{port}`)",
        "category": "Category",
        "fix": "Proposed fix",
        "more": "more sites",
        "status": "Status",
        "open": "open",
        "none": "None.",
        "colon": ":",
    },
    "fr": {
        "twin": "English version: [DECOMP_REQUESTS.md](DECOMP_REQUESTS.md)",
        "title": "Demandes pour la décomp — sources à convertir dans `port/portable-types`",
        "intro": [
            "Transmission du port Switch vers [fzero-gx-decomp](https://github.com/Thaolia/fzero-gx-decomp), "
            "branche `port/portable-types`. Le port ne modifie jamais la décomp : chaque changement listé ici "
            "se fait dans le dépôt de la décomp.",
            "",
            "Chaque changement doit garder le build matching : `python3 configure.py --version GFZE01 && ninja` "
            "affiche `16 files OK`, et `tools/portable/mwcc_objs.py compare AVANT APRES` rapporte 0 objet "
            "différent (voir `docs/PORTABLE_TYPES.md` dans la décomp).",
            "",
            "Généré par `python3 src/probe_build.py --requests` à partir du dernier probe. La liste automatique "
            "contient les erreurs AArch64 absentes du run PPC32, les warnings de cast pointeur/entier et les "
            "pointeurs dont la cible fait 64 bits d'un côté et 32 de l'autre (`ptr_width`) : ce que "
            "le modèle de données LP64 casse. Les entrées manuelles (bugs à l'exécution, endianness) vont entre "
            "les marqueurs `manual` et survivent à la régénération. Les sources que le port remplace "
            "(`PORT_REPLACED` dans `src/probe_build.py`, par exemple `src/dol/os/OSLink.c`) ne sont pas sondées.",
        ],
        "summary": "Résumé",
        "head": "HEAD de la décomp",
        "files": "fichiers concernés",
        "sites": "sites",
        "common": "Erreurs communes à PPC32 et AArch64 (dialecte CodeWarrior, TU collapse ; suivies par le travail R1 de la décomp, non listées ici)",
        "manual": "Entrées manuelles",
        "auto": "Entrées automatiques",
        "fixed": "Corrigées (plus signalées par le probe)",
        "fixed_at": "corrigée à",
        "replaced_at": "plus sondée à partir de `{head}` : remplacée par le port (`{port}`)",
        "category": "Catégorie",
        "fix": "Correction proposée",
        "more": "autres sites",
        "status": "Statut",
        "open": "ouverte",
        "none": "Aucune.",
        "colon": " :",
    },
}
MARK = "<!-- {}:{} -->"


def request_sites(report: dict) -> dict[str, list[dict]]:
    """AArch64-only errors, cast and pointer-width warnings, grouped by the file they point at."""
    targets = report["targets"]
    if "a64" not in targets:
        raise SystemExit("error: the probe has no a64 results; run it with --targets ppc32 a64")
    ppc = set()
    for r in targets.get("ppc32", {}).get("results", {}).values():
        for d in r:
            if d["severity"] == "error":
                ppc.add((d["file"], d["line"], d["message"]))
    have_ppc = "ppc32" in targets
    sites: dict[tuple, dict] = {}
    for r in targets["a64"]["results"].values():
        for d in r:
            key = (d["file"], d["line"], d["message"])
            if d["severity"] == "error":
                if not have_ppc or key in ppc:
                    continue
            elif d["category"] not in ("ptr_int_cast", "ptr_width"):
                continue
            cat = d["category"] if d["category"] in REQUEST_CATEGORIES else "other"
            sites.setdefault(key, {"file": d["file"], "line": d["line"], "category": cat,
                                   "severity": d["severity"], "message": d["message"]})
    by_file: dict[str, list[dict]] = collections.defaultdict(list)
    for s in sites.values():
        by_file[s["file"]].append(s)
    for lst in by_file.values():
        lst.sort(key=lambda s: (s["line"], s["category"], s["message"]))
    return dict(by_file)


def common_error_count(report: dict) -> int:
    targets = report["targets"]
    if "ppc32" not in targets:
        return 0
    seen = set()
    for r in targets["ppc32"]["results"].values():
        for d in r:
            if d["severity"] == "error":
                seen.add((d["file"], d["line"], d["message"]))
    return len(seen)


def request_id(path: str) -> str:
    return "P-" + hashlib.sha1(path.encode()).hexdigest()[:6]


def split_marked(text: str, name: str) -> str | None:
    begin, end = MARK.format(name, "begin"), MARK.format(name, "end")
    if begin in text and end in text:
        return text.split(begin, 1)[1].split(end, 1)[0].strip("\n")
    return None


def previous_ids(text: str) -> dict[str, str]:
    block = split_marked(text, "auto") or ""
    return dict(re.findall(r"^### (P-[0-9a-f]{6}) · `([^`]+)`", block, re.M))


def render_requests(lang: str, report: dict, by_file: dict, manual: str | None,
                    fixed: str | None) -> str:
    t, fixes = TEXT[lang], FIX_EN if lang == "en" else FIX_FR
    head = report["head"]
    n_sites = sum(len(v) for v in by_file.values())
    cats = collections.Counter(s["category"] for v in by_file.values() for s in v)
    out = [f"> {t['twin']}", "", f"# {t['title']}", ""] + t["intro"] + [""]
    out += [f"## {t['summary']}", "",
            f"- {t['head']}{t['colon']} `{head}`",
            f"- {t['files']}{t['colon']} {len(by_file)}, {t['sites']}{t['colon']} {n_sites}",
            ]
    out += [f"  - `{c}`: {n}" for c, n in sorted(cats.items(), key=lambda kv: (-kv[1], kv[0]))]
    out += [f"- {t['common']}{t['colon']} {common_error_count(report)}", ""]

    out += [f"## {t['manual']}", "", MARK.format("manual", "begin")]
    out += [manual if manual is not None else ""]
    out += [MARK.format("manual", "end"), ""]

    out += [f"## {t['auto']}", "", MARK.format("auto", "begin")]
    if not by_file:
        out.append(t["none"])
    order = sorted(by_file.items(), key=lambda kv: (-len(kv[1]), kv[0]))
    for path, lst in order:
        fcats = collections.Counter(s["category"] for s in lst)
        out += ["", f"### {request_id(path)} · `{path}`", "",
                f"- {t['head']}{t['colon']} `{head}` · {t['status']}{t['colon']} {t['open']}",
                f"- {t['category']}{t['colon']} " + ", ".join(f"`{c}` ×{n}" for c, n in fcats.most_common())]
        for c, _ in fcats.most_common():
            out.append(f"- {t['fix']} (`{c}`){t['colon']} {fixes[c]}")
        out.append("")
        for s in lst[:MAX_SITES]:
            sev = "" if s["severity"] == "error" else " (warning)"
            out.append(f"  - `{path}:{s['line']}` `{s['category']}`{sev}: {s['message']}")
        if len(lst) > MAX_SITES:
            out.append(f"  - … {len(lst) - MAX_SITES} {t['more']}")
    out += [MARK.format("auto", "end"), ""]

    out += [f"## {t['fixed']}", "", MARK.format("fixed", "begin")]
    out += [fixed if fixed else ""]
    out += [MARK.format("fixed", "end"), ""]
    return "\n".join(out)


def write_requests(out: Path, docs: Path) -> int:
    probe_json = out / "probe.json"
    if not probe_json.exists():
        print(f"error: {probe_json} missing; run the probe first", file=sys.stderr)
        return 2
    report = json.loads(probe_json.read_text())
    by_file = request_sites(report)
    for lang, name in (("en", "DECOMP_REQUESTS.md"), ("fr", "DECOMP_REQUESTS.fr.md")):
        path = docs / name
        old = path.read_text() if path.exists() else ""
        manual = split_marked(old, "manual")
        fixed = split_marked(old, "fixed") or ""
        def gone(f: str) -> str:
            # a source the port replaces is no longer probed, which does not make it fixed
            port = PORT_REPLACED.get(f.removeprefix("src/"))
            if port:
                return TEXT[lang]["replaced_at"].format(head=report["head"], port=port)
            return f"{TEXT[lang]['fixed_at']} `{report['head']}`"
        newly = [f"- {pid} · `{f}` — {gone(f)}"
                 for pid, f in sorted(previous_ids(old).items(), key=lambda kv: kv[1]) if f not in by_file]
        fixed = "\n".join(x for x in [fixed] + newly if x)
        text = render_requests(lang, report, by_file, manual, fixed)
        if text != old:
            path.write_text(text)
        print(f"{path}: {len(by_file)} files")
    return 0


def main() -> int:
    here = Path(__file__).resolve().parent.parent
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    default_decomp = Path(os.environ.get("FZGX_DECOMP", here / "third_party/fzero-gx-decomp"))
    ap.add_argument("--decomp", type=Path, default=default_decomp,
                    help="fzero-gx-decomp checkout, read only (default: $FZGX_DECOMP or third_party/fzero-gx-decomp)")
    ap.add_argument("--out", type=Path, default=None, help="default: build/probe, build/probe_compat with --compat")
    ap.add_argument("--compat", action="store_true",
                    help="force-include src/compat/mwcc_intrinsics.h and fail on undeclared functions")
    ap.add_argument("--targets", nargs="+", choices=sorted(TARGETS), default=["ppc32", "a64"])
    ap.add_argument("--module", action="append", help="restrict to a module (repeatable)")
    ap.add_argument("--limit", type=int, default=0, help="check only the first N files")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--clang", default="clang")
    ap.add_argument("--requests", action="store_true",
                    help="regenerate docs/DECOMP_REQUESTS{,.fr}.md from the last probe.json, without probing")
    ap.add_argument("--version", default="GFZE01", choices=VERSIONS, help="with --sdk-addresses: the game version's linker script")
    ap.add_argument("--sdk-addresses", type=Path, metavar="DIR",
                    help="only write DIR/sdk_addresses.h (dolphin/hw_regs.h includes it) and exit")
    args = ap.parse_args()
    if args.sdk_addresses:
        write_sdk_addresses(args.decomp.resolve(), args.sdk_addresses, args.version)
        return 0
    if args.out is None:
        args.out = here / ("build/probe_compat" if args.compat else "build/probe")
    if args.requests:
        return write_requests(args.out.resolve(), here / "docs")
    return probe(args)


if __name__ == "__main__":
    sys.exit(main())
