#!/usr/bin/env python3
"""Compile every decomp C source the probe lists with devkitA64 GCC (-c), with the flags the
Switch build uses for game code, and sort the failures by their first error.

Unlike probe_build.py (clang -fsyntax-only), this produces objects and sees what GCC rejects and
clang only warns about (GCC 14+ makes incompatible pointer types an error). Warnings are off
(-w) except implicit declarations, an error as in the port's build: an implicit int truncates a
returned pointer on LP64. -fcommon gives tentative definitions (`u32 x;` at file scope) the
common-symbol semantics MWCC uses: the decomp defines such objects both in a TU and in its data
unit, which GCC 10+ (-fno-common by default) rejects at link time.

    python3 src/tools/compile_game.py --decomp DIR --out DIR [--json FILE]
"""
import argparse
import shutil
import collections
import concurrent.futures
import json
import os
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(HERE / "src"))
import probe_build  # noqa: E402

DEVKITPRO = Path(os.environ.get("DEVKITPRO", "/opt/devkitpro"))
GCC = DEVKITPRO / "devkitA64/bin/aarch64-none-elf-gcc"
# ccache in front of GCC when installed: a decomp update recompiles only the files it changed.
LAUNCHER = [c for c in [shutil.which("ccache")] if c]

# Ordered: the first match wins. Matched against the first error of a file.
CAUSES = [
    ("missing_file", re.compile(r"No such file or directory")),
    ("mwcc_absolute_address", re.compile(r"expected [^\n]*before ':' token|bit-field [^\n]* has invalid type")),
    ("inline_asm", re.compile(r"\basm\b|unknown register|impossible constraint|"
                              r"expected '\(' before ")),  # MWCC `asm void f()` and `asm {}` blocks
    ("incompatible_pointer", re.compile(r"incompatible pointer type|-Wincompatible-pointer-types")),
    ("implicit_function", re.compile(r"implicit declaration of function")),
    ("conflicting_decl", re.compile(r"conflicting types|redefinition of|static declaration of .* follows "
                                    r"non-static|redeclared")),
    ("lvalue_cast", re.compile(r"lvalue required")),
    ("undeclared", re.compile(r"undeclared")),
]


def classify(err: str) -> str:
    for name, rx in CAUSES:
        if rx.search(err):
            return name
    return "other"


def gcc_flags(decomp: Path, include: Path, version: str = "GFZE01") -> list[str]:
    # -fno-strict-aliasing: game code reads typed objects through byte and struct views (MWCC never
    # used type-based aliasing); GCC otherwise keeps stale values across such writes (replay.c, M-041).
    # -fno-aggressive-loop-optimizations: decompiled code indexes past the end of arrays the retail layout
    # continues (Manager.part[1] read up to [3]); GCC otherwise cuts such a loop after its first
    # iteration, with no warning (the emblems of a garage slice >= 1 were never drawn, M-140).
    # -fno-delete-null-pointer-checks: GCC inserts a trap (brk #1000) where it proves a NULL dereference and
    # drops tests the retail keeps (39 traps in 37 functions: car.c, OSRtc, avload...). -fwrapv: MWCC wraps
    # signed integers on PowerPC, GCC may assume they never overflow. -fno-math-errno: no fallback call to
    # sqrt/sqrtf for errno. All three measured on 1042 files / 5567 functions by the decomp's session.
    return ["-std=gnu11", "-O2", "-g0", "-fsigned-char", "-fno-strict-aliasing", "-fno-aggressive-loop-optimizations",
            "-fno-delete-null-pointer-checks", "-fwrapv", "-fno-math-errno",
            "-ffunction-sections", "-fdata-sections",
            "-march=armv8-a+crc+crypto", "-mtune=cortex-a57", "-mtp=soft", "-fPIE", "-fcommon", "-D__SWITCH__",
            "-nostdinc", "-ffreestanding", "-fno-builtin", "-w", "-Werror=implicit-function-declaration",
            "-include", str(HERE / "src/compat/mwcc_intrinsics.h"), "-I", str(HERE / "src/compat"),
            "-I", str(decomp / "include"), "-I", str(include),
            f"-DBUILD_VERSION={probe_build.VERSIONS.index(version)}", f"-DVERSION_{version}", "-DNDEBUG=1",
            "-D__declspec(x)="]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--decomp", type=Path, required=True)
    ap.add_argument("--out", type=Path, required=True, help="object tree (on ext4)")
    ap.add_argument("--json", type=Path, default=None, help="default: OUT/compile_game.json")
    ap.add_argument("--jobs", type=int, default=os.cpu_count())
    ap.add_argument("--version", default="GFZE01", choices=probe_build.VERSIONS,
                    help="the game version to compile (the files configure.py selects for it)")
    args = ap.parse_args()
    if not GCC.exists():
        raise SystemExit(f"error: {GCC} not found (set DEVKITPRO)")
    decomp = args.decomp.resolve()
    include = args.out / "include"
    probe_build.write_sdk_addresses(decomp, include, args.version)
    flags = gcc_flags(decomp, include, args.version)
    sources = probe_build.unit_sources(decomp, args.version)
    if args.version != "GFZE01":
        # The GX library's USA units that the version has no C for (the version's own fragments cover part of each) are
        # compiled here with the version's defines: GXData has a PAL arm, and a USA-layout object on the one gx object gave
        # the PAL fragments a different structure (decoder errors on Ryujinx, M-160).
        have = {s["source"] for s in sources}
        sources += [s for s in probe_build.unit_sources(decomp, "GFZE01")
                    if s["source"].startswith("dol/gx/") and s["source"] not in have]

    def one(s: dict) -> dict:
        rel = s["source"]
        obj = args.out / "obj" / (rel[:-2] + ".o")
        obj.parent.mkdir(parents=True, exist_ok=True)
        r = subprocess.run([*LAUNCHER, str(GCC), *flags, "-c", str(decomp / "src" / rel), "-o", str(obj)],
                           capture_output=True, text=True, errors="replace")
        errs = [ln for ln in r.stderr.splitlines() if ": error:" in ln or "fatal error:" in ln]
        ok = r.returncode == 0
        return {"source": rel, "module": s["module"], "arm": s.get("arm", False), "ok": ok,
                "cause": None if ok else classify(errs[0] if errs else r.stderr),
                "errors": errs[:20]}

    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as ex:
        results = list(ex.map(one, sources))
    results.sort(key=lambda r: r["source"])
    bad = [r for r in results if not r["ok"]]
    out_json = args.json or args.out / "compile_game.json"
    out_json.write_text(json.dumps(results, indent=1) + "\n")

    print(f"compiled {len(results) - len(bad)}/{len(results)}, failed {len(bad)} ({out_json})")
    for title, key in (("module", "module"), ("first error", "cause")):
        print(f"\nfailures by {title}:")
        for name, n in sorted(collections.Counter(r[key] for r in bad).items(), key=lambda kv: (-kv[1], kv[0])):
            print(f"  {n:5d}  {name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
