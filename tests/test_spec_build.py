#!/usr/bin/env python3
"""src/platform/gx/gx_spec_build.c against the Python tools it mirrors, through src/tools/spec_build_host.c:
the specialised sources, the control-word rewrite and the pack file must come out byte for byte the same.

    test_spec_build.py SPEC_BUILD_HOST [KEYS_FILE...]    a keys file of 96 or 26 words a line adds its real keys"""
import os
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "src", "tools"))
sys.path.insert(0, HERE)
import dksh_mesa_schedule as ms  # noqa: E402
import tev_spec  # noqa: E402
from test_dksh_tools import control, entry, module  # noqa: E402
from test_tev_spec import tev_key, xf_key  # noqa: E402

TOOL = None
REAL_KEYS = []
TEV = tev_spec.Kind("tev")
XF = tev_spec.Kind("xf")
GX = os.path.join(HERE, "..", "src", "platform", "gx")


def run(*args, ok=(0,)):
    p = subprocess.run([TOOL] + [str(a) for a in args], capture_output=True, text=True)
    if p.returncode not in ok:
        raise AssertionError("%s: exit %d\n%s" % (" ".join(str(a) for a in args), p.returncode, p.stderr))
    return p


def keyset(kind, keys):
    keys = [kind.normalize(k) for k in keys]
    return {tev_spec.key_hash(k): k for k in keys}


def synthetic(kind):
    if kind is TEV:
        return keyset(kind, [tev_key(s, z) for s in (1, 2, 3, 8, 16) for z in (False, True)])
    return keyset(kind, [xf_key(c, t, lights) for c in (0, 1, 2) for t in (0, 1, 2, 8) for lights in (0, 1, 8)])


class Source(unittest.TestCase):
    def check(self, kind, keys):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "keys.txt")
            tev_spec.write_keys(path, keys, kind)
            self.assertEqual(run("source", kind.name, GX, path, d).stdout.strip(), str(len(keys)))
            for h, key in keys.items():
                with open(os.path.join(d, "%016x.glsl" % h), newline="") as f:
                    self.assertEqual(f.read(), tev_spec.shader_source(key, kind), "%s key %016x" % (kind.name, h))

    def test_synthetic_keys(self):
        for kind in (TEV, XF):
            keys = synthetic(kind)
            self.assertGreater(len(keys), 5)
            self.check(kind, keys)

    def test_real_keys(self):
        for path in REAL_KEYS:
            for kind in (TEV, XF):
                with open(path) as f:
                    keys = tev_spec.parse_key_lines(f, kind)
                if keys:
                    self.check(kind, keys)


class Fix(unittest.TestCase):
    def fix(self, data, ok=(0,)):
        with tempfile.TemporaryDirectory() as d:
            a, b = os.path.join(d, "a.dksh"), os.path.join(d, "b.dksh")
            with open(a, "wb") as f:
                f.write(data)
            p = run("fix", a, b, ok=ok)
            if p.returncode:
                return None, None
            with open(b, "rb") as f:
                return f.read(), [int(x) for x in p.stdout.split()]

    def groups(self):
        return [(control(entry(0, 1), entry(1, 0, 3, 7), entry(0, 0, 7, 2)), (1, 2, 3)),
                (control(entry(2), entry(15, 1), entry(1, 0, 7, 7)), (4, 5, 6)),
                (control(entry(0, 1, 0, 0), entry(3), entry(0)), (7, 8, 9))]

    def test_same_as_python(self):
        for kind, cb1 in ((1, None), (4, None), (ms.COMPUTE, None), (4, b"\x55" * 64)):
            data, _ = module(kind, self.groups(), cb1)
            want, visited, changed = ms.rewrite(data)
            got, counts = self.fix(data)
            self.assertEqual(got, want)
            self.assertEqual(counts, [visited, changed, 0])
            self.assertGreater(changed, 0)

    def test_scratch_is_reported(self):
        data, _ = module(4, self.groups())
        data = bytearray(data)
        struct.pack_into("<I", data, 24 + 20, 4096)   # per_warp_scratch_sz of the one program
        _, counts = self.fix(bytes(data))
        self.assertEqual(counts[2], 4096)

    def test_not_a_dksh(self):
        data, _ = module(4, self.groups())
        for bad in (b"", data[:20], b"\0\0\0\0" + data[4:], data[:12] + struct.pack("<I", 1 << 30) + data[16:]):
            self.assertEqual(self.fix(bad, ok=(0, 1)), (None, None))


class Pack(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.d = self.tmp.name

    def tearDown(self):
        self.tmp.cleanup()

    def path(self, name):
        return os.path.join(self.d, name)

    def put(self, name, kind, keys, salt=0):
        """A keys file and one fake module a key; returns the entries write_pack takes."""
        tev_spec.write_keys(self.path(name), keys, kind)
        entries = []
        for i, (h, key) in enumerate(sorted(keys.items())):
            data = bytes([(i + salt) & 0xFF]) * (40 + 8 * i)
            with open(self.path("%016x.dksh" % h), "wb") as f:
                f.write(data)
            entries.append((h, key, data))
        return entries

    def read(self, name):
        with open(self.path(name), "rb") as f:
            return f.read()

    def test_same_as_python(self):
        for kind in (TEV, XF):
            entries = self.put("keys.txt", kind, synthetic(kind))
            run("pack", kind.name, "%x" % kind.abi(), self.path("keys.txt"), self.d, self.path("c.pack"))
            tev_spec.write_pack(self.path("py.pack"), entries, kind)
            self.assertEqual(self.read("c.pack"), self.read("py.pack"))
            self.assertFalse(os.path.exists(self.path("c.pack.tmp")))
            for h, _, _ in entries:
                run("has", kind.name, self.path("c.pack"), "%x" % h)
            run("has", kind.name, self.path("c.pack"), "%x" % (entries[0][0] ^ 1), ok=(1,))
            other = XF if kind is TEV else TEV
            run("has", other.name, self.path("c.pack"), "%x" % entries[0][0], ok=(1,))   # another word count

    def test_merge_with_the_old_pack(self):
        keys = sorted(synthetic(TEV).items())
        old = self.put("old.txt", TEV, dict(keys[:4]))
        tev_spec.write_pack(self.path("old.pack"), old, TEV)
        # two keys the old pack has (their new modules differ: the old ones stay) and the rest
        new = self.put("new.txt", TEV, dict(keys[2:]), salt=100)
        p = run("pack", "tev", "%x" % TEV.abi(), self.path("new.txt"), self.d, self.path("out.pack"), self.path("old.pack"))
        self.assertEqual(p.stdout.split(), ["4", str(len(keys) - 4)])
        want = old + [e for e in new if e[0] not in dict(keys[:4])]
        self.assertEqual(tev_spec.read_pack(self.path("out.pack"), TEV), sorted(want, key=lambda e: e[0]))

    def test_old_pack_of_another_stamp_is_dropped(self):
        keys = sorted(synthetic(XF).items())
        old = self.put("old.txt", XF, dict(keys[:3]))
        tev_spec.write_pack(self.path("old.pack"), old, XF)
        new = self.put("new.txt", XF, dict(keys[3:5]))
        for damage in ("stamp", "cut", "missing"):
            stamp = XF.abi()
            if damage == "stamp":
                stamp ^= 1
            elif damage == "cut":
                with open(self.path("old.pack"), "r+b") as f:
                    f.truncate(os.path.getsize(self.path("old.pack")) - 5)
            else:
                os.remove(self.path("old.pack"))
            p = run("pack", "xf", "%x" % stamp, self.path("new.txt"), self.d, self.path("out.pack"), self.path("old.pack"))
            self.assertEqual(p.stdout.split(), ["0", "2"], damage)
            self.assertEqual(tev_spec.read_pack(self.path("out.pack"), XF), new)
            self.assertEqual(tev_spec.pack_abi(self.path("out.pack")), stamp)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    TOOL = sys.argv[1]
    REAL_KEYS = [p for p in sys.argv[2:] if os.path.exists(p)]
    unittest.main(argv=sys.argv[:1])
