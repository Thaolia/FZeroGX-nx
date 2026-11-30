#!/usr/bin/env python3
"""Pack the decomp's compiled objects (make compile-game) into the static archive the Switch
build links the game from (make game-nro).

- Objects of the sources the port replaces are left out: those defining a symbol the port's own
  objects define, and those defining a symbol newlib provides (both lists come from
  link_game.json, make link-game). The game's main (dol/av/game_main.c) is the exception: its
  `main` is renamed fzgx_game_main, the launcher keeps `main`.
- Every REL module defines _prolog/_epilog/_unresolved: they become fzgx_rel_<module>__prolog
  and so on, which the launcher's game_run.c registers under the module's REL id.

Being an archive, the link takes only the objects the game reaches from its main and its module
entry points. The decomp tree is never written to; the renamed copies go under --out.
"""
import argparse
import json
import shutil
import subprocess
import sys
from pathlib import Path

GAME_MAIN = "dol/av/game_main.c"
ENTRY_POINTS = ("_prolog", "_epilog", "_unresolved")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--game", type=Path, required=True, help="make compile-game's output directory")
    ap.add_argument("--prefix", required=True, help="devkitA64 tool prefix (…/aarch64-none-elf-)")
    ap.add_argument("--out", type=Path, required=True, help="archive to write")
    args = ap.parse_args()

    compiled = json.loads((args.game / "compile_game.json").read_text())
    link = json.loads((args.game / "link_game.json").read_text())
    left_out = (set(link["port_clash"]) | set(link["libc_clash"])) - {GAME_MAIN}

    work = args.out.with_suffix(".objs")
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    members = []
    for entry in compiled:
        source = entry["source"]
        if not entry["ok"] or source in left_out:
            continue
        obj = args.game / "obj" / (source[:-2] + ".o")
        dst = work / (source[:-2].replace("/", "__") + ".o")
        renames = []
        if source == GAME_MAIN:
            renames.append("main=fzgx_game_main")
        if source.startswith("rel/"):
            module = source.split("/")[1]
            renames += [f"{e}=fzgx_rel_{module}_{e}" for e in ENTRY_POINTS]
        cmd = [args.prefix + "objcopy"]
        for r in renames:
            cmd += ["--redefine-sym", r]
        subprocess.run(cmd + [str(obj), str(dst)], check=True)
        members.append(dst)

    args.out.unlink(missing_ok=True)
    # ar takes the member list from a response file: thousands of paths overflow a command line.
    rsp = work / "members.rsp"
    rsp.write_text("\n".join(str(m) for m in members) + "\n")
    subprocess.run([args.prefix + "ar", "rcs", str(args.out), f"@{rsp}"], check=True)
    by_port = set(link["port_clash"]) - {GAME_MAIN}
    print(f"{args.out}: {len(members)} objects, {len(left_out)} sources left out "
          f"({len(by_port)} replaced by the port, {len(left_out - by_port)} more by newlib)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
