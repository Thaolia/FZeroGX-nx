#!/usr/bin/env python3
"""Pack the decomp's compiled objects (make compile-game) into the static archive the Switch
build links the game from (make game-nro).

- Objects of the sources the port replaces are left out: those defining a symbol the port's own
  objects define, and those defining a symbol newlib provides (both lists come from
  link_game.json, make link-game). The game's main (dol/av/game_main.c) is the exception: its
  `main` is renamed fzgx_game_main, the launcher keeps `main`.
- Every REL module defines _prolog/_epilog/_unresolved: they become fzgx_rel_<module>__prolog
  and so on, which the launcher's game_run.c registers under the module's REL id.
- A copy of libnx's linker script (<out dir>/dkp/libnx/switch.ld, found by linking with
  DEVKITPRO=<out dir>/dkp: libnx.specs reads the script from there) gathers each module's writable
  variables into two output sections, .data* (fzgx_reldata_<module>_start/_end around it) and
  .bss*/COMMON (fzgx_relbss_<module>_start/_end, no file space). Retail relinks a module at every entry (OSLink zeroes its bss, its .data is read again);
  the port's OSLink restores that range from a copy taken at the first link
  (src/platform/os/os_module.c). main_rel and the boot stub `sample` are linked once in retail and
  are left out. (An INSERT script cannot do this: ld rejects it after libnx's full script.)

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
# Modules retail never relinks (REL ids 1 and 18).
RELINKED_ONCE = {"main_rel", "sample"}


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--game", type=Path, required=True, help="make compile-game's output directory")
    ap.add_argument("--prefix", required=True, help="devkitA64 tool prefix (…/aarch64-none-elf-)")
    ap.add_argument("--out", type=Path, required=True, help="archive to write")
    ap.add_argument("--linker-script", type=Path, required=True, help="libnx's switch.ld")
    args = ap.parse_args()

    compiled = json.loads((args.game / "compile_game.json").read_text())
    link = json.loads((args.game / "link_game.json").read_text())
    left_out = (set(link["port_clash"]) | set(link["libc_clash"])) - {GAME_MAIN}

    work = args.out.with_suffix(".objs")
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    members = []
    modules = set()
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
            modules.add(module)
            renames += [f"{e}=fzgx_rel_{module}_{e}" for e in ENTRY_POINTS]
        cmd = [args.prefix + "objcopy"]
        for r in renames:
            cmd += ["--redefine-sym", r]
        subprocess.run(cmd + [str(obj), str(dst)], check=True)
        members.append(dst)

    # Member names are <source path with / as __>.o: rel__<module>__<file>.o. A module's name may be a
    # prefix of another's (movie, movie_module): the separator after it keeps them apart.
    data_sections, bss_sections = [], []
    for module in sorted(modules - RELINKED_ONCE):
        for out, name, kind, inputs in ((data_sections, "data", "reldata", ".data .data.*"),
                                        (bss_sections, "bss", "relbss", ".bss .bss.* COMMON")):
            out += [f"\t.fzgx_rel_{module}_{name} : ALIGN(16)", "\t{",
                    f"\t\tfzgx_{kind}_{module}_start = .;",
                    f"\t\t*{args.out.name}:rel__{module}__*.o({inputs})",
                    "\t\t. = ALIGN(16);",
                    f"\t\tfzgx_{kind}_{module}_end = .;", "\t} :data", ""]
    script = args.linker_script.read_text()
    for anchor, sections in (("\t.data :\n", data_sections), ("\t.bss :\n", bss_sections)):
        if script.count(anchor) != 1:
            sys.exit(f"{args.linker_script}: expected one `{anchor.strip()}` output section")
        script = script.replace(anchor, "\n".join(sections) + "\n" + anchor)
    shadow = args.out.parent / "dkp" / "libnx" / "switch.ld"
    shadow.parent.mkdir(parents=True, exist_ok=True)
    shadow.write_text(script)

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
