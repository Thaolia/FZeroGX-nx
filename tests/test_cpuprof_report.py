#!/usr/bin/env python3
"""src/tools/cpuprof_report.py: log parsing, symbol lookup and the shares."""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "tools"))
import cpuprof_report as cr  # noqa: E402

NM = """0000000000001000 0000000000000100 T hot_loop
0000000000001100 0000000000000040 t helper
0000000000002000 0000000000000200 T caller
0000000000003000 0000000000000000 W weak_zero
0000000000004000 0000000000000010 T last
0000000000005000 T stub_without_size
0000000000005010 0000000000000020 T after_stub
"""

LOG = """[1.0] cpuprof game: 100 samples in 10 s (0 not stored, 0 failed)
[1.0] cpuprof game: 60 pc elf+0x1010 lr elf+0x2010 ra elf+0x2020 ra2 elf+0x1020
[1.0] cpuprof game: 30 pc elf+0x1110 lr elf+0x1020 ra - ra2 -
[1.0] cpuprof game: 10 pc elf+0x9000 lr elf+0x2010
[1.0] cpuprof render: 5 samples in 10 s (0 not stored, 2 failed)
[1.0] cpuprof render: 5 pc elf+0x2004 lr elf+0x2008
[2.0] cpuprof game: 100 samples in 10 s (0 not stored, 0 failed)
[2.0] cpuprof game: 100 pc elf+0x1010 lr elf+0x2010 ra elf+0x2020 ra2 elf+0x1020
"""


class Report(unittest.TestCase):
    def test_parse_adds_windows(self):
        t = cr.parse_log(LOG.splitlines())
        self.assertEqual(t["game"]["samples"], 200)
        self.assertEqual(t["game"]["seconds"], 20)
        self.assertEqual(t["game"]["pairs"][(0x1010, 0x2010, 0x2020, 0x1020)], 160)
        self.assertEqual(t["game"]["pairs"][(0x1110, 0x1020, 0, 0)], 30)
        self.assertEqual(t["render"]["failed"], 2)

    def test_time_range(self):
        t = cr.parse_log(LOG.splitlines(), lo=1.5)   # the window reported at 2.0 only
        self.assertEqual(t["game"]["samples"], 100)
        self.assertNotIn("render", t)
        self.assertEqual(cr.parse_log(LOG.splitlines(), hi=0.5), {})

    def test_symbols(self):
        s = cr.Symbols(NM)
        self.assertEqual(s.name(0x1010), "hot_loop")
        self.assertEqual(s.name(0x10FF), "hot_loop")
        self.assertEqual(s.name(0x1110), "helper")
        self.assertEqual(s.name(0x3008), "weak_zero")   # no size: up to the next symbol
        self.assertEqual(s.name(0x4020), "~last")   # past the symbol's size
        self.assertEqual(s.name(0x10), "?")
        self.assertEqual(s.name(0x5008), "stub_without_size")   # nm prints no size for an assembler stub

    def test_shares(self):
        text = cr.report(cr.parse_log(LOG.splitlines()), cr.Symbols(NM), 5, "game")
        self.assertIn("hot_loop", text)
        first = text.splitlines()[2]
        self.assertTrue("hot_loop" in first and "80.0 %" in first, first)   # 160 of the 200 samples
        self.assertIn("200 samples in 20 s (200 in the logged tuples = 100 %", text)
        self.assertIn("hot_loop  <- caller", text)
        self.assertIn("hot_loop  <- caller  <- caller  <- hot_loop", text)
        self.assertIn("helper  <- hot_loop  <- -  <- -", text)
        self.assertNotIn("render", text)


if __name__ == "__main__":
    unittest.main()
