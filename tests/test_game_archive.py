"""Host tests for src/tools/game_archive.py: which definition of a symbol stays strong in a PAL archive.

Every case builds tiny AArch64 objects with devkitA64 GCC, packs them with game_archive.main() under a
stand-in decomp manifest, links the result the way the Makefile does (the version's archive whole, the USA
fallback archive normally) and reads the winner of each symbol from the linked ELF."""
import contextlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE / "src" / "tools"))
import game_archive  # noqa: E402

BIN = Path(os.environ.get("DEVKITPRO", "/opt/devkitpro")) / "devkitA64/bin"
PREFIX = str(BIN / "aarch64-none-elf-")

MANIFEST_STUB = '''\
import json
from pathlib import Path

def load():
    d = json.loads((Path(__file__).parent / "units.json").read_text())
    return ["GFZE01", "GFZP01"], d["units"], d["frags"]

def selected(version, versions, units, frags):
    return [(u, False) for u in units] + [(u, True) for u in frags]

def compile_file(u, per_tu):
    return u["source"], "unit"
'''

LINKER_SCRIPT = "PHDRS\n{\n\tdata PT_LOAD;\n}\nSECTIONS\n{\n\t.data :\n\t{\n\t\t*(.data)\n\t}\n\t.bss :\n\t{\n\t\t*(.bss)\n\t}\n}\n"


def run(cmd):
    return subprocess.run(cmd, capture_output=True, text=True, check=True).stdout


@unittest.skipUnless((BIN / "aarch64-none-elf-gcc").exists(), "devkitA64 not installed")
class GameArchiveTests(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="test_game_archive_"))
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)
        self.pal, self.usa = self.tmp / "pal", self.tmp / "usa"
        self.entries = {self.pal: [], self.usa: []}
        self.owned = {"units": [], "frags": []}   # sources of the stand-in manifest: units and fragments with `symbols`

    def obj(self, tree, source, code, ok=True, **marks):
        """Compile `code` as <tree>/obj/<source minus .c>.o and list the source in the tree's compile_game.json."""
        path = tree / "obj" / (source[:-2] + ".o")
        path.parent.mkdir(parents=True, exist_ok=True)
        c = self.tmp / "c" / (source.replace("/", "__"))
        c.parent.mkdir(exist_ok=True)
        c.write_text(code)
        run([PREFIX + "gcc", "-c", "-O1", "-fcommon", "-ffunction-sections", "-fdata-sections", "-w",
             str(c), "-o", str(path)])
        self.entries[tree].append({"source": source, "module": "main", "ok": ok, **marks})

    def lists(self, source, *symbols, fragment=False):
        self.owned["frags" if fragment else "units"].append({"source": source, "symbols": list(symbols)})

    def pack(self, usa=True):
        decomp = self.tmp / "decomp"
        (decomp / "tools/portable").mkdir(parents=True, exist_ok=True)
        (decomp / "tools/portable/version_manifest.py").write_text(MANIFEST_STUB)
        (decomp / "tools/portable/units.json").write_text(json.dumps(self.owned))
        script = self.tmp / "switch.ld"
        script.write_text(LINKER_SCRIPT)
        for tree, entries in self.entries.items():
            tree.mkdir(parents=True, exist_ok=True)
            (tree / "compile_game.json").write_text(json.dumps(entries))
            (tree / "link_game.json").write_text(json.dumps({"port_clash": [], "libc_clash": []}))
        self.out = self.tmp / "out" / "libgame.a"
        self.out.parent.mkdir(exist_ok=True)
        argv = ["game_archive.py", "--game", str(self.pal), "--prefix", PREFIX, "--out", str(self.out),
                "--linker-script", str(script), "--version", "GFZP01", "--decomp", str(decomp)]
        if usa:
            argv += ["--usa", str(self.usa)]
        with mock.patch.object(sys, "argv", argv), contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(game_archive.main(), 0)

    def members(self, archive):
        return set(run([PREFIX + "ar", "t", str(archive)]).split()) if archive.exists() else set()

    def nm_type(self, archive, member, sym):
        for line in run([PREFIX + "nm", "-A", str(archive)]).splitlines():
            m = re.match(rf".*:{re.escape(member)}:\s*(?:[0-9a-f]+ )?(\w) {re.escape(sym)}$", line)
            if m:
                return m.group(1)
        return None

    def link(self, *wanted, extra=()):
        """Link a driver reading `wanted` (int objects) with the PAL archive whole and the USA fallback after it;
        return {symbol: (nm type, 32-bit value)}."""
        drv = self.tmp / "drv.c"
        drv.write_text("".join(f"extern int {s};\n" for s in wanted)
                       + "int main(void) { return " + " + ".join(wanted) + "; }\n")
        run([PREFIX + "gcc", "-c", "-O1", "-w", str(drv), "-o", str(self.tmp / "drv.o")])
        elf = self.tmp / "t.elf"
        usa = self.out.with_name(self.out.stem + "_usa.a")
        cmd = [PREFIX + "ld", "-e", "main", "-o", str(elf), str(self.tmp / "drv.o"),
               "--whole-archive", str(self.out), "--no-whole-archive", *([str(usa)] if usa.exists() else []), *extra]
        run(cmd)
        dump = run([PREFIX + "objdump", "-s", str(elf)])
        mem = {}
        for line in dump.splitlines():
            m = re.match(r" ([0-9a-f]+) ((?:[0-9a-f]{2,8} ?)+)", line)
            if m:
                addr = int(m.group(1), 16)
                raw = bytes.fromhex(m.group(2).replace(" ", ""))
                mem.update({addr + i: b for i, b in enumerate(raw)})
        out = {}
        for line in run([PREFIX + "nm", str(elf)]).splitlines():
            addr, typ, name = line.split()
            if name in wanted:
                out[name] = (typ, int.from_bytes(bytes(mem.get(int(addr, 16) + i, 0) for i in range(4)), "little"))
        return out

    # (a) a definition made by an arm file (a USA unit compiled with the version's defines) and by a fragment

    def test_a_listed_symbol_is_owned_by_its_unit_not_by_file_name_order(self):
        self.obj(self.pal, "dol/a_arm.c", "int v = 1;", arm=True)
        self.obj(self.pal, "dol/regional/z_frag.c", "int v = 2;")
        self.lists("dol/regional/z_frag.c", "v", fragment=True)
        self.pack()
        self.assertEqual(self.nm_type(self.out, "dol__a_arm.o", "v"), "V")
        self.assertEqual(self.nm_type(self.out, "dol__regional__z_frag.o", "v"), "D")
        self.assertEqual(self.link("v")["v"], ("D", 2))

    def test_a_unlisted_symbol_goes_to_the_fragment_over_the_arm_file(self):
        self.obj(self.pal, "dol/a_arm.c", "int v = 1;", arm=True)
        self.obj(self.pal, "dol/regional/z_frag.c", "int v = 2;")
        self.lists("dol/regional/z_frag.c", fragment=True)
        self.pack()
        self.assertEqual(self.link("v")["v"], ("D", 2))

    def test_a_unlisted_symbol_goes_to_a_version_file_over_the_arm_file(self):
        # No owner, no fragment: the arm file is the stand-in for the USA fallback, so every other file the version
        # compiles outranks it, whatever the path order says.
        self.obj(self.pal, "dol/a_arm.c", "int v = 1;", arm=True)
        self.obj(self.pal, "dol/z_unit.c", "int v = 2;")
        self.pack()
        self.assertEqual(self.link("v")["v"], ("D", 2))

    def test_a_entries_without_the_arm_key_keep_the_path_order(self):
        self.obj(self.pal, "dol/a_unit.c", "int v = 1;")
        self.obj(self.pal, "dol/z_unit.c", "int v = 2;")
        self.pack()
        self.assertEqual(self.link("v")["v"], ("D", 1))

    def test_a_arm_file_defines_what_nothing_else_does(self):
        self.obj(self.pal, "dol/a_arm.c", "int v = 1; int w = 3;", arm=True)
        self.obj(self.pal, "dol/regional/z_frag.c", "int v = 2;")
        self.lists("dol/regional/z_frag.c", "v", fragment=True)
        self.pack()
        self.assertEqual(self.link("v", "w"), {"v": ("D", 2), "w": ("D", 3)})
        self.assertEqual(self.nm_type(self.out, "dol__a_arm.o", "w"), "D")

    # (b) common and weak definitions

    def test_b_common_symbols_of_several_fragments_stay_common_and_merge(self):
        for i in (1, 2, 3):
            self.obj(self.pal, f"dol/vi/regional/VI_r{i}.c", "int __attribute__((common)) PreCB;")
            self.lists(f"dol/vi/regional/VI_r{i}.c", fragment=True)
        self.pack()
        for i in (1, 2, 3):
            self.assertEqual(self.nm_type(self.out, f"dol__vi__regional__VI_r{i}.o", "PreCB"), "C")
        self.assertEqual(self.link("PreCB")["PreCB"], ("B", 0))

    def test_b_a_strong_definition_beats_the_commons_and_is_not_weakened(self):
        self.obj(self.pal, "dol/vi/regional/VI_r1.c", "int __attribute__((common)) PreCB;")
        self.obj(self.pal, "dol/vi/regional/VI_r2.c", "int __attribute__((common)) PreCB;")
        self.obj(self.pal, "dol/vi/VI_arm.c", "int PreCB = 7;", arm=True)
        self.pack()
        self.assertEqual(self.nm_type(self.out, "dol__vi__VI_arm.o", "PreCB"), "D")
        self.assertEqual(self.link("PreCB")["PreCB"], ("D", 7))

    def test_b_a_weak_definition_in_two_files_is_left_alone(self):
        weak = "int __attribute__((weak)) lbl = 100;"
        self.obj(self.pal, "rel/main_rel/memcard.c", weak, arm=True)
        self.obj(self.pal, "rel/main_rel/memcard_pal56w_regional.c", weak)
        self.pack()
        for member in ("rel__main_rel__memcard.o", "rel__main_rel__memcard_pal56w_regional.o"):
            self.assertEqual(self.nm_type(self.out, member, "lbl"), "V")
        self.assertEqual(self.link("lbl")["lbl"][1], 100)

    def test_b_the_version_common_wins_over_the_weakened_usa_definition(self):
        # ld lets a common override a weak definition: PAL's zero-initialised object replaces the USA one even when the
        # USA member is pulled in for another symbol.
        self.obj(self.pal, "dol/vi/regional/VI_r1.c", "int __attribute__((common)) CurrTiming;")
        self.obj(self.usa, "dol/vi/VI.c", "int CurrTiming = 5; int viOther = 9;")
        self.pack()
        self.assertEqual(self.nm_type(self.out.with_name("libgame_usa.a"), "dol__vi__VI.o", "CurrTiming"), "V")
        self.assertEqual(self.link("CurrTiming", "viOther"), {"CurrTiming": ("B", 0), "viOther": ("V", 9)})

    # (c) the USA fallback

    def test_c_usa_members_are_weak_and_only_fill_in_what_the_version_lacks(self):
        self.obj(self.pal, "dol/pal.c", "int v = 2; int need = 1;")
        self.obj(self.usa, "dol/usa_only.c", "int v = 1; int u = 4; extern int need; int use(void) { return need; }")
        self.pack()
        usa = self.out.with_name("libgame_usa.a")
        self.assertEqual(self.nm_type(usa, "dol__usa_only.o", "v"), "V")
        self.assertEqual(self.nm_type(usa, "dol__usa_only.o", "use"), "W")
        self.assertEqual(self.nm_type(usa, "dol__usa_only.o", "need"), "U")  # references stay strong: they pull members
        self.assertEqual(self.link("v", "u"), {"v": ("D", 2), "u": ("V", 4)})

    def test_c_no_usa_member_for_a_source_compiled_as_an_arm_file(self):
        self.obj(self.pal, "dol/gx/GXInit.c", "int v = 2;", arm=True)
        self.obj(self.usa, "dol/gx/GXInit.c", "int v = 1; int onlyusa = 4;")
        self.obj(self.usa, "dol/gx/GXOther.c", "int o = 6;")
        self.pack()
        usa = self.out.with_name("libgame_usa.a")
        self.assertEqual(self.members(usa), {"dol__gx__GXOther.o"})
        self.assertEqual(self.members(self.out), {"dol__gx__GXInit.o"})
        self.assertEqual(self.link("v")["v"], ("D", 2))

    def test_c_a_failed_arm_entry_gets_no_usa_fallback(self):
        # Like any source of the version's set, a failed one stays missing (undefined at the link) instead of being replaced
        # by USA code that has no PAL arm.
        self.obj(self.pal, "dol/gx/GXInit.c", "int v = 2;", ok=False, arm=True)
        self.obj(self.usa, "dol/gx/GXInit.c", "int v = 1;")
        self.pack()
        self.assertEqual(self.members(self.out), set())
        self.assertEqual(self.members(self.out.with_name("libgame_usa.a")), set())

    def test_c_the_arm_files_of_a_module_rename_its_entry_points(self):
        self.obj(self.pal, "rel/title/title.c", "void _prolog(void) {}\nvoid _epilog(void) {}", arm=True)
        self.obj(self.pal, "rel/title/regional/title_pal_regional.c", "void _prolog(void) {}")
        self.lists("rel/title/regional/title_pal_regional.c", "fzgx_rel_title__prolog", fragment=True)
        self.pack()
        names = run([PREFIX + "nm", "-g", "--defined-only", "-A", str(self.out)])
        self.assertIn(" fzgx_rel_title__epilog", names)
        self.assertNotIn(" _prolog", names)
        self.assertEqual(self.nm_type(self.out, "rel__title__title.o", "fzgx_rel_title__prolog"), "W")
        self.assertEqual(self.nm_type(self.out, "rel__title__regional__title_pal_regional.o", "fzgx_rel_title__prolog"), "T")

    def test_c_usa_members_variables_land_inside_the_game_ranges(self):
        # The generated script's patterns name the archive: the USA fallback's variables (data, bss, a REL module's) belong to the
        # game's ranges as much as the version's own, or the determinism hash, the module restore and the zeroed bss miss them.
        self.obj(self.pal, "dol/pal.c", "int pd = 2; int pb; int need = 1;")
        self.obj(self.usa, "dol/usa_only.c", "int ud = 4; int ub; extern int need; int use(void) { return need; }")
        self.obj(self.pal, "rel/title/title.c", "int td = 5; int tb;")
        self.obj(self.usa, "rel/title/title_usa.c", "int utd = 6; int utb;")
        self.pack()
        drv = self.tmp / "drv.c"
        drv.write_text("extern int pd, pb, ud, ub, td, tb, utd, utb;\n"
                       "int main(void) { return pd + pb + ud + ub + td + tb + utd + utb; }\n")
        run([PREFIX + "gcc", "-c", "-O1", "-w", str(drv), "-o", str(self.tmp / "drv.o")])
        usa = self.out.with_name(self.out.stem + "_usa.a")
        elf = self.tmp / "t.elf"
        run([PREFIX + "ld", "-e", "main", "-T", str(self.out.parent / "dkp/libnx/switch.ld"), "-o", str(elf), str(self.tmp / "drv.o"),
             "--whole-archive", str(self.out), "--no-whole-archive", str(usa)])
        addr = {n: int(a, 16) for a, _, n in (line.split() for line in run([PREFIX + "nm", str(elf)]).splitlines())}
        for name in ("pd", "ud"):
            self.assertTrue(addr["fzgx_gamedata_start"] <= addr[name] < addr["fzgx_gamedata_end"], name)
        for name in ("pb", "ub"):
            self.assertTrue(addr["fzgx_gamebss_start"] <= addr[name] < addr["fzgx_gamebss_end"], name)
        for name in ("td", "utd"):
            self.assertTrue(addr["fzgx_reldata_title_start"] <= addr[name] < addr["fzgx_reldata_title_end"], name)
        for name in ("tb", "utb"):
            self.assertTrue(addr["fzgx_relbss_title_start"] <= addr[name] < addr["fzgx_relbss_title_end"], name)

    # (d) entries that failed to compile

    def test_d_failed_entries_are_left_out_even_with_an_object_on_disk(self):
        self.obj(self.pal, "dol/ok.c", "int a = 1;")
        self.obj(self.pal, "dol/bad.c", "int b = 2;", ok=False)
        self.obj(self.pal, "dol/bad_arm.c", "int c = 3;", ok=False, arm=True)
        self.obj(self.usa, "dol/usa_ok.c", "int d = 4;")
        self.obj(self.usa, "dol/usa_bad.c", "int e = 5;", ok=False)
        self.pack()
        self.assertEqual(self.members(self.out), {"dol__ok.o"})
        self.assertEqual(self.members(self.out.with_name("libgame_usa.a")), {"dol__usa_ok.o"})


if __name__ == "__main__":
    unittest.main()
