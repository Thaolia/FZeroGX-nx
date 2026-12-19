#!/usr/bin/env python3
"""src/tools/state_diff.py: reading a recording, the first tick that differs, naming the pages."""
import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "tools"))
import state_diff as sd  # noqa: E402

PAGE = 4096
REGIONS = [("arena", 3 * PAGE, 0), ("image", 2 * PAGE + 100, 0x562000)]  # 3 and 3 pages


def recording(samples, regions=REGIONS, page=PAGE):
    """The bytes state_hash.c writes: samples is [(tick, retraces, frame, mode, [hashes])]."""
    out = b"FZSH0001" + struct.pack("<II", page, len(regions))
    for name, size, addr in regions:
        out += name.encode().ljust(16, b"\0") + struct.pack("<QQ", size, addr)
    for tick, retraces, frame, mode, hashes in samples:
        out += b"SAMP" + struct.pack("<IIIiI", tick, retraces, frame, mode, 0xABCD) + struct.pack(f"<{len(hashes)}I", *hashes)
    return out


NM = """0000000000562000 0000000000000800 D lbl_80100000
0000000000562800 0000000000000010 d g_port_table
0000000000563000 0000000000001000 B fzgx_stats
0000000000564000 0000000000000040 b lbl_1_bss_10.lto_priv.0
0000000000564040 b no_size
"""
LIB = """
dol__av__game_main.o:
0000000000000000 D lbl_80100000
0000000000000000 0000000000000040 b lbl_1_bss_10
                 U OSReport
0000000000000000 T fn_80005000
"""


class Diff(unittest.TestCase):
    def test_parse(self):
        r = sd.parse(recording([(60, 61, 59, 12, [1, 2, 3, 4, 5, 6]), (120, 125, 118, -3, [1, 0, 3, 4, 5, 7])]))
        self.assertEqual(r.page, PAGE)
        self.assertEqual(r.regions, REGIONS)
        self.assertEqual([r.pages(0), r.pages(1), r.first_page(1)], [3, 3, 3])
        self.assertEqual(r.samples[120], (125, 118, -3, 0xABCD, (1, 0, 3, 4, 5, 7)))

    def test_parse_refuses_other_files(self):
        with self.assertRaises(ValueError):
            sd.parse(b"not a recording at all")
        with self.assertRaises(ValueError):
            sd.parse(recording([])[:20])
        data = recording([(60, 61, 59, 12, [1, 2, 3, 4, 5, 6])])
        with self.assertRaises(ValueError):
            sd.parse(data[:48 + 32] + b"XXXX" + data[48 + 36:])

    def test_cut_sample_dropped(self):
        data = recording([(60, 1, 1, 0, [1] * 6), (120, 2, 2, 0, [2] * 6)])
        r = sd.parse(data[:-5])  # the run ended while the second sample was written
        self.assertEqual(sorted(r.samples), [60])

    def test_same(self):
        a = sd.parse(recording([(60, 61, 59, 12, [1, 2, 3, 4, 5, 6]), (120, 125, 118, 12, [1, 9, 3, 4, 5, 6])]))
        b = sd.parse(recording([(60, 70, 50, 12, [1, 2, 3, 4, 5, 6]), (120, 140, 100, 12, [1, 9, 3, 4, 5, 6])]))
        lines, same = sd.report(a, b)
        self.assertTrue(same)
        self.assertIn("the game's memory is the same in the 2 common samples", "\n".join(lines))

    def test_first_difference_and_classes(self):
        syms, game = sd.parse_nm(NM), sd.parse_names(LIB)
        self.assertIn("lbl_1_bss_10", game)
        self.assertNotIn("OSReport", game)
        # tick 60: only the port's page (image page 1, fzgx_stats) differs; tick 120: an arena page and the game's page 2 too
        a = sd.parse(recording([(60, 1, 1, 5, [1, 2, 3, 4, 5, 6]), (120, 2, 2, 5, [1, 2, 3, 4, 5, 6]), (180, 3, 3, 5, [0] * 6)]))
        b = sd.parse(recording([(60, 1, 1, 5, [1, 2, 3, 4, 8, 6]), (120, 2, 2, 7, [1, 2, 9, 4, 8, 7])]))
        lines, same = sd.report(a, b, syms, game)
        text = "\n".join(lines)
        self.assertFalse(same)
        self.assertIn("3 and 2 samples, 2 at the same tick", text)
        self.assertIn("tick 60: mode 5, frames 1 and 1, retraces 1 and 1: arena 0 pages differ, game variables 0, mixed 0, port variables 1, unclassified 0", text)
        self.assertIn("tick 120: mode 5 (modes 5 and 7)", text)
        self.assertIn("arena 1 pages differ, game variables 0, mixed 1, port variables 1", text)
        self.assertIn("first difference in the game's memory: tick 120", text)
        self.assertIn("pages that differ at tick 120:", text)
        self.assertIn("  arena+0x2000, 1 page(s)", text)
        self.assertIn("  image+0x1000, 2 page(s) [mixed/port]: fzgx_stats, lbl_1_bss_10.lto_priv.0, no_size", text)
        # a tick asked for by hand
        lines, _ = sd.report(a, b, syms, game, tick=60)
        self.assertIn("pages that differ at tick 60:\n  image+0x1000, 1 page(s) [port]: fzgx_stats", "\n".join(lines))

    def test_without_symbols(self):
        a = sd.parse(recording([(60, 1, 1, 5, [1, 2, 3, 4, 5, 6])]))
        b = sd.parse(recording([(60, 1, 1, 5, [1, 2, 3, 4, 5, 7])]))
        lines, same = sd.report(a, b)
        text = "\n".join(lines)
        self.assertTrue(same)  # nothing says the page is the game's
        self.assertIn("unclassified 1", text)
        self.assertIn("arena only: no --game-lib", text)

    def test_other_build(self):
        a = sd.parse(recording([(60, 1, 1, 5, [1] * 6)]))
        b = sd.parse(recording([(60, 1, 1, 5, [1] * 7)], regions=[("arena", 3 * PAGE, 0), ("image", 4 * PAGE, 0x562000)]))
        lines, same = sd.report(a, b)
        self.assertFalse(same)
        self.assertIn("do not describe the same memory", lines[0])

    def test_symbols_in(self):
        syms = sd.parse_nm(NM)
        self.assertEqual(sd.symbols_in(syms, 0x562000, 0x563000), ["lbl_80100000", "g_port_table"])
        self.assertEqual(sd.symbols_in(syms, 0x563800, 0x564000), ["fzgx_stats"])
        self.assertEqual(sd.symbols_in(syms, 0x564000, 0x565000), ["lbl_1_bss_10.lto_priv.0", "no_size"])
        self.assertEqual(sd.runs([1, 2, 3, 7, 9, 10]), [(1, 3), (7, 1), (9, 2)])


def dump(tick, arena_base, image_base, heap_base, arena, image):
    regions = [("arena", len(arena), 0, arena_base), ("image", len(image), 0x562000, image_base)]
    ranges = [(arena_base, arena_base + len(arena), 1), (image_base - 0x562000, image_base + len(image), 1),
              (heap_base, heap_base + 0x10000, 0)]
    out = b"FZSD0001" + struct.pack("<IIII", tick, 2, 3, 0)
    for name, size, addr, base in regions:
        out += name.encode().ljust(16, b"\0") + struct.pack("<QQQ", size, addr, base)
    for r in ranges:
        out += struct.pack("<QQQ", *r)
    return out + arena + image


class Dumps(unittest.TestCase):
    A, B = (0x2100000000, 0x7100000000, 0x2000000000), (0x2200400000, 0x7200800000, 0x2000100000)

    def words(self, bases, moved=0x100, heap=0x40, value=7, half=0x200):
        arena_base, image_base, heap_base = bases
        arena = bytearray(2 * PAGE)
        struct.pack_into("<Q", arena, 0x10, arena_base + moved)        # a pointer into the arena
        struct.pack_into("<Q", arena, 0x18, heap_base + heap)          # into the host heap, anywhere
        struct.pack_into("<Q", arena, 0x20, image_base + 0x30)         # into the image
        struct.pack_into("<Q", arena, 0x1004, arena_base + half)       # a pointer stored at 4 modulo 8
        image = bytearray(PAGE + 100)
        struct.pack_into("<Q", image, 0x800, value)                    # plain data, in g_port_table's page
        return bytes(arena), bytes(image)

    def test_same_meaning(self):
        a = sd.parse_dump(dump(600, *self.A, *self.words(self.A, heap=0x40)))
        b = sd.parse_dump(dump(600, *self.B, *self.words(self.B, heap=0x900)))
        self.assertNotEqual(a.data[0], b.data[0])
        lines, same = sd.dump_report(a, b)
        text = "\n".join(lines)
        # the unaligned pointer is all the hash would see
        self.assertFalse(same)
        self.assertIn("arena: 2 words differ in 1 pages: pointer moved 0, pointer or data 0, data 0, unaligned pointer 2", text)
        self.assertIn("image: 0 words differ in 0 pages", text)

    def test_differences(self):
        a = sd.parse_dump(dump(600, *self.A, *self.words(self.A)))
        b = sd.parse_dump(dump(660, *self.B, *self.words(self.B, moved=0x108, value=9, half=0x200)))
        lines, same = sd.dump_report(a, b, sd.parse_nm(NM), sd.parse_names(LIB))
        text = "\n".join(lines)
        self.assertFalse(same)
        self.assertIn("dumps of ticks 600 and 660 (not the same tick)", text)
        self.assertIn("pointer moved 1", text)
        self.assertIn("image: 1 words differ in 1 pages: pointer moved 0, pointer or data 0, data 1, unaligned pointer 0", text)
        self.assertIn("image+0x800 data: 0x0000000000000007 / 0x0000000000000009 in g_port_table [port]", text)
        self.assertIn("0xfffffffffffffffe x1", text)

    def test_who_points(self):
        a = sd.parse_dump(dump(600, *self.A, *self.words(self.A)))
        # arena+0x10 holds a pointer to arena+0x100; arena+0x1004 one to arena+0x200, unaligned: not found
        self.assertEqual(sd.who_points(a, self.A[0] + 0x100), [("arena", 0x10, self.A[0] + 0x100)])
        self.assertEqual(sd.who_points(a, self.A[0] + 0x200), [])
        self.assertEqual(sd.who_points(a, self.A[1] + 0x30), [("arena", 0x20, self.A[1] + 0x30)])

    def test_sums(self):
        a = struct.pack("<5I", 1, 2, 3, 4, 5)
        self.assertEqual(sd.first_sum_difference(a, a), (None, 5))
        self.assertEqual(sd.first_sum_difference(a, a[:12]), (None, 3))
        self.assertEqual(sd.first_sum_difference(a, struct.pack("<4I", 1, 2, 9, 4)), (3, 4))

    def test_refuses(self):
        with self.assertRaises(ValueError):
            sd.parse_dump(recording([]))
        with self.assertRaises(ValueError):
            sd.parse_dump(dump(1, *self.A, *self.words(self.A))[:-10])


if __name__ == "__main__":
    unittest.main()
