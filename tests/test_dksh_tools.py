"""Tests of the DKSH tools: the control-word rewrite (on synthetic modules, and on a real one when
given) and the program header reader. Run: python3 -I tests/test_dksh_tools.py [real.dksh ...]"""
import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "tools"))
import dksh_info  # noqa: E402
import dksh_mesa_schedule as ms  # noqa: E402

REAL = []


def entry(stall=0, yld=0, wr=7, rd=7, wait=0, reuse=0):
    return stall | yld << 4 | wr << 5 | rd << 8 | wait << 11 | reuse << 17


def control(a, b, c):
    return a | b << 21 | c << 42


def unpack(word, i):
    e = (word >> (21 * i)) & 0x1FFFFF
    return e & 0xF, (e >> 4) & 1, (e >> 5) & 7, (e >> 8) & 7, (e >> 11) & 0x3F, (e >> 17) & 0xF


def module(kind, groups, cb1=None):
    """A one-program DKSH: control section of 256 bytes, code = header (graphics) + groups."""
    code = bytearray()
    if kind != ms.COMPUTE:
        code += b"\xAA" * ms.HEADER_SIZE
    for ctl, instrs in groups:
        code += struct.pack("<Q", ctl)
        for ins in instrs:
            code += struct.pack("<Q", ins)
    cb1_off = cb1_sz = 0
    if cb1 is not None:
        cb1_off = len(code)
        cb1_sz = len(cb1)
        code += cb1
    control_sz = 256
    head = struct.pack("<6I", ms.MAGIC, 24, control_sz, len(code), 24, 1)
    prog = struct.pack("<6I", kind, 0, 32, cb1_off, cb1_sz, 0)
    ctl = (head + prog).ljust(control_sz, b"\0")
    return ctl + bytes(code), control_sz


class EntryRules(unittest.TestCase):
    def test_stall_zero(self):
        s, y, *_ = unpack(ms.fix_control(control(entry(0, 1), entry(0, 0), entry(5, 1))), 0)
        self.assertEqual((s, y), (1, 0))
        word = ms.fix_control(control(entry(0, 1), entry(0, 0), entry(5, 1)))
        self.assertEqual(unpack(word, 1)[:2], (1, 0))
        self.assertEqual(unpack(word, 2)[:2], (5, 1))  # untouched

    def test_barriers(self):
        word = ms.fix_control(control(entry(1, 1, wr=2), entry(0, 1, rd=0), entry(1, 0, wr=7, rd=7)))
        self.assertEqual(unpack(word, 0)[0], 2)
        self.assertEqual(unpack(word, 0)[1], 1)  # yield kept when the stall was not 0
        self.assertEqual(unpack(word, 1)[:2], (2, 0))
        self.assertEqual(unpack(word, 2)[0], 1)
        word = ms.fix_control(control(entry(6, 0, wr=1), entry(), entry()))
        self.assertEqual(unpack(word, 0)[0], 6)

    def test_other_fields_kept(self):
        e = entry(0, 1, wr=3, rd=4, wait=0x2A, reuse=0x9)
        word = ms.fix_control(control(e, e, e) | 1 << 63)
        for i in range(3):
            self.assertEqual(unpack(word, i), (2, 0, 3, 4, 0x2A, 0x9))
        self.assertEqual(word >> 63, 1)


class ModuleWalk(unittest.TestCase):
    def check(self, kind):
        groups = [(control(entry(0), entry(0), entry(0)), (0x1111, 0x2222, 0x3333)),
                  (control(entry(3), entry(3), entry(3)), (0x4444, 0x5555, 0x6666))]
        data, control_sz = module(kind, groups)
        new, visited, changed = ms.rewrite(data)
        self.assertEqual((visited, changed), (2, 1))
        base = control_sz + (0 if kind == ms.COMPUTE else ms.HEADER_SIZE)
        self.assertEqual(new[:base], data[:base])  # control section and program header kept
        (w0,) = struct.unpack_from("<Q", new, base)
        self.assertEqual([unpack(w0, i)[0] for i in range(3)], [1, 1, 1])
        for g in range(2):
            for k in range(1, 4):
                off = base + 32 * g + 8 * k
                self.assertEqual(new[off:off + 8], data[off:off + 8])
        self.assertEqual(new[base + 32:base + 40], data[base + 32:base + 40])
        return new

    def test_graphics_skips_header(self):
        self.check(1)

    def test_compute_has_no_header(self):
        self.check(ms.COMPUTE)

    def test_stops_at_constant_buffer(self):
        cb = struct.pack("<4Q", 0, 0, 0, 0)  # zeros that look like stall-0 control words
        data, control_sz = module(1, [(control(entry(2), entry(2), entry(2)), (1, 2, 3))], cb1=cb)
        new, visited, changed = ms.rewrite(data)
        self.assertEqual((visited, changed), (1, 0))
        self.assertEqual(new, data)

    def test_bad_input(self):
        with self.assertRaises(ValueError):
            ms.rewrite(b"\0" * 64)
        data, _ = module(1, [])
        with self.assertRaises(ValueError):
            ms.rewrite(data[:-1] if len(data) > 300 else data[:200])

    def test_info_reads_programs(self):
        data, _ = module(1, [(control(entry(2), entry(2), entry(2)), (1, 2, 3))])
        progs = list(dksh_info.programs(data))
        self.assertEqual(len(progs), 1)
        self.assertEqual((progs[0]["type"], progs[0]["gprs"], progs[0]["scratch"]), (1, 32, 0))


class RealModules(unittest.TestCase):
    def test_real(self):
        for path in REAL:
            with open(path, "rb") as f:
                data = f.read()
            new, visited, changed = ms.rewrite(data)
            self.assertGreater(visited, 0)
            again, _, changed2 = ms.rewrite(new)
            self.assertEqual(changed2, 0, path)  # the rewrite is idempotent
            self.assertEqual(again, new)
            control_sz = struct.unpack_from("<I", data, 8)[0]
            # outside control words, nothing moved
            for p in dksh_info.programs(data):
                start = control_sz + p["entry"] + (0 if p["type"] == ms.COMPUTE else ms.HEADER_SIZE)
                for off in range(len(data)):
                    if new[off] != data[off]:
                        self.assertTrue(off >= start and (off - start) % 32 < 8, (path, hex(off)))


if __name__ == "__main__":
    REAL[:] = sys.argv[1:]
    unittest.main(argv=sys.argv[:1], verbosity=1)
