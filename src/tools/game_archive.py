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

--version GFZP01 (an experiment, nothing of it is on the console): the decomp's PAL set holds fragments
next to the USA translation unit that still carries the code of the units PAL does not build from C, so
a symbol can be defined twice. The owner stays strong (the unit that lists the symbol for the version,
else a fragment), the other definitions are made weak. --usa adds, as weak members, the objects of a
USA compile-game tree whose source the PAL set does not compile: the archive takes one only for a
symbol nothing else defines, which is how the PAL code that has no C falls back to the USA function.
"""
import argparse
import collections
import importlib.util
import json
import shutil
import subprocess
import sys
from pathlib import Path

GAME_MAIN = "dol/av/game_main.c"
ENTRY_POINTS = ("_prolog", "_epilog", "_unresolved")
# Modules retail never relinks (REL ids 1 and 18).
RELINKED_ONCE = {"main_rel", "sample"}


def defined_globals(prefix, objs):
    """object -> {symbol: nm type} of its strong global definitions (common symbols and weak ones left out)."""
    out = {}
    for i in range(0, len(objs), 400):
        chunk = objs[i:i + 400]
        res = subprocess.run([prefix + "nm", "-g", "--defined-only", "-A", *map(str, chunk)],
                             capture_output=True, text=True, check=True).stdout
        for line in res.splitlines():
            head, _, rest = line.rpartition(":")
            parts = rest.split()
            if len(parts) < 3 or parts[1] in "CVWvwu":
                continue
            out.setdefault(Path(head), {})[parts[2]] = parts[1]
    return out


def owners_of(decomp, version):
    """symbol -> {compile file} for the units (and fragments) the decomp selects for the version."""
    spec = importlib.util.spec_from_file_location("version_manifest", decomp / "tools/portable/version_manifest.py")
    vm = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(vm)
    versions, units, frags = vm.load()
    import collections as c
    per_tu_all = c.Counter(u["tu"] for u in units if u.get("tu"))
    owners, fragment_files = c.defaultdict(set), set()
    for u, frag in vm.selected(version, versions, units, frags):
        per_tu = c.Counter({u["tu"]: 1}) if frag and u.get("tu") else per_tu_all
        f, _ = vm.compile_file(u, per_tu)
        if frag:
            fragment_files.add(f)
        for sym in u.get("symbols", []):
            owners[sym].add(f)
    return owners, fragment_files


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--game", type=Path, required=True, help="make compile-game's output directory")
    ap.add_argument("--prefix", required=True, help="devkitA64 tool prefix (…/aarch64-none-elf-)")
    ap.add_argument("--out", type=Path, required=True, help="archive to write")
    ap.add_argument("--linker-script", type=Path, required=True, help="libnx's switch.ld")
    ap.add_argument("--version", default="GFZE01", help="the game version of --game (default GFZE01)")
    ap.add_argument("--decomp", type=Path, help="with a version other than GFZE01: the decomp checkout")
    ap.add_argument("--usa", type=Path, help="with a version other than GFZE01: a GFZE01 compile-game tree whose "
                    "objects fill in what the version has no C for")
    args = ap.parse_args()

    compiled = json.loads((args.game / "compile_game.json").read_text())
    link = json.loads((args.game / "link_game.json").read_text())
    left_out = (set(link["port_clash"]) | set(link["libc_clash"])) - {GAME_MAIN}

    work = args.out.with_suffix(".objs")
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    members = []
    modules = set()
    fallback = set()   # members of the USA tree: weak
    source_of = {}

    def add_member(tree, source, weak_all):
        obj = tree / "obj" / (source[:-2] + ".o")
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
        source_of[dst] = source
        if weak_all:
            fallback.add(dst)

    pal_sources = set()
    arm_sources = set()   # USA units compiled with the version's defines (compile_game.json "arm"): stand-ins for the fallback
    for entry in compiled:
        source = entry["source"]
        pal_sources.add(source)
        if entry.get("arm"):
            arm_sources.add(source)
        if not entry["ok"] or source in left_out:
            continue
        add_member(args.game, source, False)

    if args.usa:
        usa_compiled = json.loads((args.usa / "compile_game.json").read_text())
        usa_link = json.loads((args.usa / "link_game.json").read_text())
        usa_left_out = (set(usa_link["port_clash"]) | set(usa_link["libc_clash"])) - {GAME_MAIN}
        for entry in usa_compiled:
            source = entry["source"]
            if source in pal_sources or not entry["ok"] or source in usa_left_out or source in left_out:
                continue
            add_member(args.usa, source, True)

    # The USA members: weak definitions only. `objcopy --weaken` would also make their undefined references weak, and a
    # weak reference does not pull an archive member: `gx` (dol/data/gx.c) kept a null `&gxData` that way (GXInit's
    # first store, found on Ryujinx).
    for m, syms in defined_globals(args.prefix, sorted(fallback)).items():
        cmd = [args.prefix + "objcopy"]
        for sym in sorted(syms):
            cmd += ["--weaken-symbol", sym]
        subprocess.run(cmd + [str(m)], check=True)

    if args.version != "GFZE01":
        # One owner per symbol: the unit that lists it for the version, else a fragment, else any file but an arm file
        # (which takes over only what nothing else the version compiles defines); the others go weak.
        owners, fragment_files = owners_of(args.decomp.resolve(), args.version)
        file_of = source_of
        strong = defined_globals(args.prefix, [m for m in members if m not in fallback])
        definers = collections.defaultdict(list)
        for m, syms in strong.items():
            for sym in syms:
                definers[sym].append(m)
        weaken = collections.defaultdict(set)
        for sym, ms in definers.items():
            if len(ms) < 2:
                continue
            keep = [m for m in ms if file_of[m] in owners.get(sym, ())]
            if not keep:
                keep = ([m for m in ms if file_of[m] in fragment_files]
                        or [m for m in ms if file_of[m] not in arm_sources] or ms)
            for m in ms:
                if m != sorted(keep)[0]:
                    weaken[m].add(sym)
        for m, syms in weaken.items():
            cmd = [args.prefix + "objcopy"]
            for sym in sorted(syms):
                cmd += ["--weaken-symbol", sym]
            subprocess.run(cmd + [str(m)], check=True)
        print(f"{args.version}: {sum(len(v) for v in weaken.values())} duplicate definitions made weak in {len(weaken)} objects, "
              f"{len(fallback)} USA objects added as weak members")

    # Member names are <source path with / as __>.o: rel__<module>__<file>.o. A module's name may be a
    # prefix of another's (movie, movie_module): the separator after it keeps them apart.
    # The glob takes in the USA fallback archive (<stem>_usa.a) too: its variables are the game's like the version's own.
    archive = f"{args.out.stem}*.a"
    data_sections, bss_sections = [], []
    for module in sorted(modules - RELINKED_ONCE):
        for out, name, kind, inputs in ((data_sections, "data", "reldata", ".data .data.*"),
                                        (bss_sections, "bss", "relbss", ".bss .bss.* COMMON")):
            out += [f"\t.fzgx_rel_{module}_{name} : ALIGN(16)", "\t{",
                    f"\t\tfzgx_{kind}_{module}_start = .;",
                    f"\t\t*{archive}:rel__{module}__*.o({inputs})",
                    "\t\t. = ALIGN(16);",
                    f"\t\tfzgx_{kind}_{module}_end = .;", "\t} :data", ""]
    # The rest of the game's variables (main.dol, main_rel, sample) right after the modules', between
    # fzgx_gamedata_start/_end and fzgx_gamebss_start/_end with them: one range of the image that is the game's
    # and nothing else, which the determinism checksum hashes (the port's own variables change from run to run).
    # The data goes in an output section of its own; the bss must stay inside libnx's .bss, the range the loader
    # and crt0 zero (__bss_start__ is ADDR(.bss)), so it opens that section.
    data_sections[:0] = ["\t.fzgx_gamedata_head : ALIGN(16)", "\t{", "\t\tfzgx_gamedata_start = .;", "\t} :data", ""]
    data_sections += ["\t.fzgx_gamedata : ALIGN(16)", "\t{", f"\t\t*{archive}:*(.data .data.*)", "\t\t. = ALIGN(16);",
                      "\t\tfzgx_gamedata_end = .;", "\t} :data", ""]
    bss_sections[:0] = ["\t.fzgx_gamebss_head : ALIGN(16)", "\t{", "\t\tfzgx_gamebss_start = .;", "\t} :data", ""]
    script = args.linker_script.read_text()
    bss_open = "\t.bss :\n\t{\n"
    if script.count(bss_open) != 1:
        sys.exit(f"{args.linker_script}: expected one `.bss : {{` opening")
    script = script.replace(bss_open, bss_open + f"\t\t*{archive}:*(.bss .bss.* COMMON)\n\t\t. = ALIGN(16);\n"
                            "\t\tfzgx_gamebss_end = .;\n")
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
    pal_members = [m for m in members if m not in fallback]
    if fallback and args.version != "GFZE01":
        # The version's own objects are linked whole and the USA fallback sits in an archive of its own: in one archive
        # ld takes a member for a symbol the first time something refers to it, and a USA member pulled after the
        # version's member was passed over (`game_main` asking for `lbl_80095EA0`) kept its weak "fze.sample.rel" over
        # the strong "fzp.sample.rel".
        usa_out = args.out.with_name(args.out.stem + "_usa.a")
        usa_out.unlink(missing_ok=True)
        rsp_usa = work / "members_usa.rsp"
        rsp_usa.write_text("\n".join(str(m) for m in members if m in fallback) + "\n")
        subprocess.run([args.prefix + "ar", "rcs", str(usa_out), f"@{rsp_usa}"], check=True)
        members = pal_members
        rsp.write_text("\n".join(str(m) for m in members) + "\n")
    subprocess.run([args.prefix + "ar", "rcs", str(args.out), f"@{rsp}"], check=True)
    by_port = set(link["port_clash"]) - {GAME_MAIN}
    print(f"{args.out}: {len(members)} objects, {len(left_out)} sources left out "
          f"({len(by_port)} replaced by the port, {len(left_out - by_port)} more by newlib)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
