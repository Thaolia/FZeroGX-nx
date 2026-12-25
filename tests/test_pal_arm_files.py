"""Host tests for probe_build.version_sources: the PAL file list is the manifest's `files` plus its `arm_files`
(USA units with VERSION_GFZP01 arms that the version does not build), compiled with the version's defines."""
import json
import os
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE / "src"))
import probe_build  # noqa: E402

REAL_DECOMP = Path(os.environ.get("FZGX_PAL_DECOMP", str(Path.home() / "build/fzgx-pal/decomp")))

FAKE_MANIFEST = {"versions": {"GFZP01": {
    "files": [
        {"file": "dol/a.c", "module": "dol", "kind": "unit"},
        {"file": "rel/b.c", "module": "b", "kind": "collapsed"},
        {"file": "dol/data.s", "module": "dol", "kind": "asm"},
        {"file": "dol/os/OSLink.c", "module": "dol", "kind": "unit"},
    ],
    "arm_files": [
        {"file": "rel/c.c", "module": "c", "kind": "tu_whole", "arms": 3},
        {"file": "rel/b.c", "module": "b", "kind": "collapsed", "arms": 1},
        {"file": "dol/os/OSLink.c", "module": "dol", "kind": "unit", "arms": 1},
        {"file": "rel/missing.c", "module": "c", "kind": "unit", "arms": 1},
    ],
}, "GFZJ01": {"files": [{"file": "dol/a.c", "module": "dol", "kind": "unit"}]}}}

FAKE_SCRIPT = """import argparse, json, pathlib
ap = argparse.ArgumentParser()
ap.add_argument("--version")
ap.add_argument("--out")
a = ap.parse_args()
pathlib.Path(a.out).write_text((pathlib.Path(__file__).parent / "manifest.json").read_text())
"""


def fake_decomp(root: Path, manifest: dict) -> Path:
    (root / "tools/portable").mkdir(parents=True)
    (root / "tools/portable/version_manifest.py").write_text(FAKE_SCRIPT)
    (root / "tools/portable/manifest.json").write_text(json.dumps(manifest))
    for rel in ("dol/a.c", "rel/b.c", "rel/c.c", "dol/os/OSLink.c", "dol/data.s"):
        p = root / "src" / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text("")
    return root


class FakeDecompTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.decomp = fake_decomp(Path(tmp.name), FAKE_MANIFEST)

    def test_arm_files_are_listed_and_marked(self):
        rows = {r["source"]: r for r in probe_build.version_sources(self.decomp, "GFZP01")}
        self.assertEqual(sorted(rows), ["dol/a.c", "rel/b.c", "rel/c.c"])
        self.assertTrue(rows["rel/c.c"]["arm"])
        self.assertEqual(rows["rel/c.c"]["kind"], "tu_whole")
        self.assertEqual(rows["rel/c.c"]["module"], "c")

    def test_file_already_in_files_is_not_duplicated_nor_marked(self):
        rows = probe_build.version_sources(self.decomp, "GFZP01")
        self.assertEqual([r["source"] for r in rows].count("rel/b.c"), 1)
        self.assertFalse({r["source"]: r for r in rows}["rel/b.c"]["arm"])

    def test_port_replaced_and_missing_files_are_skipped(self):
        sources = {r["source"] for r in probe_build.version_sources(self.decomp, "GFZP01")}
        self.assertNotIn("dol/os/OSLink.c", sources)
        self.assertNotIn("rel/missing.c", sources)

    def test_failing_manifest_reports_what_the_script_said(self):
        # The script prints its problems on stdout and exits 1: a captured, unprinted output left the CI log without them.
        (self.decomp / "tools/portable/version_manifest.py").write_text(
            "import sys\n"
            "print('PROBLEM: GFZP01: config.yml unreadable')\n"
            "print('trace on stderr', file=sys.stderr)\n"
            "sys.exit(1)\n")
        with self.assertRaises(SystemExit) as caught:
            probe_build.version_sources(self.decomp, "GFZP01")
        self.assertIn("config.yml unreadable", str(caught.exception))
        self.assertIn("trace on stderr", str(caught.exception))

    def test_manifest_without_arm_files(self):
        manifest = json.loads(json.dumps(FAKE_MANIFEST))
        del manifest["versions"]["GFZP01"]["arm_files"]
        with tempfile.TemporaryDirectory() as tmp:
            sources = {r["source"] for r in probe_build.version_sources(fake_decomp(Path(tmp), manifest), "GFZP01")}
        self.assertEqual(sources, {"dol/a.c", "rel/b.c"})

    def test_other_version_has_no_arm_rows(self):
        rows = probe_build.version_sources(self.decomp, "GFZJ01")
        self.assertEqual([r["source"] for r in rows], ["dol/a.c"])
        self.assertFalse(rows[0]["arm"])


@unittest.skipUnless((REAL_DECOMP / "tools/portable/version_manifest.py").exists(), "no PAL decomp clone")
class RealDecompTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import subprocess
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "m.json"
            subprocess.run([sys.executable, str(REAL_DECOMP / "tools/portable/version_manifest.py"), "--version", "GFZP01",
                            "--out", str(out)], check=True, capture_output=True)
            cls.manifest = json.loads(out.read_text())["versions"]["GFZP01"]
        cls.rows = probe_build.version_sources(REAL_DECOMP, "GFZP01")

    def test_every_arm_row_is_selected(self):
        arms = [a["file"] for a in self.manifest.get("arm_files", [])
                if a["file"].endswith(".c") and (REAL_DECOMP / "src" / a["file"]).exists()
                and a["file"] not in probe_build.PORT_REPLACED]
        self.assertTrue(arms)
        sources = [r["source"] for r in self.rows]
        self.assertTrue(set(arms) <= set(sources), sorted(set(arms) - set(sources)))
        marked = {r["source"] for r in self.rows if r["arm"]}
        in_files = {f["file"] for f in self.manifest["files"]}
        self.assertEqual(marked, set(arms) - in_files)

    def test_no_duplicate_source(self):
        sources = [r["source"] for r in self.rows]
        self.assertEqual(len(sources), len(set(sources)))

    def test_usa_list_is_not_marked(self):
        usa = REAL_DECOMP / "config/GFZE01/units.json"
        if not usa.exists():
            self.skipTest("no USA units.json")
        self.assertTrue(all("arm" not in r for r in probe_build.unit_sources(REAL_DECOMP, "GFZE01")))


if __name__ == "__main__":
    unittest.main()
