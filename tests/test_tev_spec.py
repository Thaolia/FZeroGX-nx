#!/usr/bin/env python3
"""src/tools/tev_spec.py: masks, hash, log parsing, generated sources and pack layout."""
import os
import sys
import struct
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "tools"))
import tev_spec  # noqa: E402

TEV = tev_spec.Kind("tev")
XF = tev_spec.Kind("xf")


def tev_key(stages=1, ztex=False):
    key = [0] * 96
    key[0] = (stages - 1) << 10
    for s in range(stages):
        key[1 + s] = 0x08FA8F
        key[17 + s] = 0x08E930 | s
    key[33] = 0x40
    key[41], key[42] = 4, 14
    key[49] = 0x3F0000
    if ztex:
        key[93] = 2 << 2
    return key


def xf_key(ncol=1, ntex=2, lights=8):
    key = [0] * 26
    key[0] = ncol
    key[1] = 0x80000003   # 0x100E: a control word with bit 31 set (an unsigned literal in GLSL)
    key[7] = ntex
    key[8] = key[9] = 0x00000050
    key[24] = 0x6000
    key[25] = lights
    return key


class Masks(unittest.TestCase):
    def test_tev(self):
        m = dict(TEV.fields)
        self.assertEqual(TEV.words, 96)
        self.assertEqual((m[0], m[49], m[50], m[1]), (0x00073C00, 0x00FF0000, 0, 0x00FFFFFF))
        self.assertEqual((m[93], m[94], m[95]), (0xF, 0xFF, 0))   # word 94: the texgens with a q to divide by

    def test_xf(self):
        self.assertEqual(XF.words, 26)
        self.assertEqual(XF.fields[0], (736 + 0x09, 3))
        self.assertEqual(XF.fields[16], (736 + 0x50, 0x13F))
        self.assertEqual(XF.fields[24:], [(824, 0x1E000), (825, 0xFFFFFFFF)])


class Hash(unittest.TestCase):
    def test_matches_c(self):
        # the vectors tests/test_gx_tev.c and tests/test_gx_xf.c check
        self.assertEqual(tev_spec.key_hash([i * 0x01010101 & 0xFFFFFFFF for i in range(96)]), 0x76A2C05A1633709A)
        self.assertEqual(tev_spec.key_hash([i * 0x01010101 & 0xFFFFFFFF for i in range(26)]), 0xD9CF5918B10A2995)


class Normalize(unittest.TestCase):
    """The bits no active stage can read are cleared, as gx_tev.c fzgx_tev_spec_key does."""

    def test_konst_and_swap_tables(self):
        key = [0] * 96
        key[0] = 1 << 10                 # two stages
        key[1] = 0x00E000                # stage 0: colour input A is KONST (14)
        key[18] = (1 << 2) | 2           # stage 1: texture swap table 1, raster swap table 2
        for w in range(41, 49):
            key[w] = 0xFFFFFF
        out = TEV.normalize(key)
        self.assertEqual(out[41], 0x0001FF)   # stage 0 keeps its colour select (bits 4-8), loses the alpha one
        self.assertEqual((out[42], out[43], out[44], out[45], out[46]), (0xFFFFFF,) * 5)  # tables 0-2 are named
        self.assertEqual((out[47], out[48]), (0xFFFFF0, 0xFFFFF0))   # table 3 is not
        self.assertEqual(TEV.normalize(out), out)    # idempotent
        self.assertEqual(key[41], 0xFFFFFF)          # the argument is not modified

    def test_alpha_konst_kept(self):
        key = [0] * 96
        key[17] = 6 << 7                 # stage 0: alpha input C is KONST (6)
        key[41] = 0xFFFFFF
        self.assertEqual(TEV.normalize(key)[41], 0xFFFE0F)   # the alpha select (bits 9-13) stays, the colour one goes

    def test_xf_unchanged(self):
        key = xf_key()
        self.assertEqual(XF.normalize(key), key)

    def test_log_keys_are_rehashed(self):
        raw = [0] * 96
        raw[41] = 0x3FF0                 # constant selects of a stage with no KONST input
        norm = TEV.normalize(raw)
        self.assertNotEqual(tev_spec.key_hash(raw), tev_spec.key_hash(norm))
        keys = tev_spec.parse_logs(tev_spec.log_lines(raw, TEV), TEV)
        self.assertEqual(list(keys), [tev_spec.key_hash(norm)])


class Logs(unittest.TestCase):
    def test_parse(self):
        a, b = tev_key(1), tev_key(3, True)
        x = xf_key()
        lines = (tev_spec.log_lines(a, TEV) + ["noise"] + tev_spec.log_lines(b, TEV)[:3] +
                 ["[  1.0] " + l for l in tev_spec.log_lines(x, XF)])
        self.assertEqual(tev_spec.parse_logs(lines, TEV), {tev_spec.key_hash(a): a})  # b incomplete
        self.assertEqual(tev_spec.parse_logs(lines, XF), {tev_spec.key_hash(x): x})
        self.assertEqual(len(tev_spec.log_lines(x, XF)), 2)
        bad = tev_spec.log_lines(b, TEV)
        self.assertIn(" 8e931", bad[0])
        bad[0] = bad[0].replace(" 8e931", " 8e932")  # a word that does not match the hash
        self.assertEqual(tev_spec.parse_logs(bad, TEV), {})

    def test_version_1_hashes_are_accepted(self):
        key = tev_key(2)
        old = tev_spec.fnv_hash(key)
        self.assertNotEqual(old, tev_spec.key_hash(key))
        lines = [l.replace("%016x" % tev_spec.key_hash(key), "%016x" % old) for l in tev_spec.log_lines(key, TEV)]
        self.assertEqual(tev_spec.parse_logs(lines, TEV), {tev_spec.key_hash(key): key})
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "keys.txt")
            with open(path, "w") as f:
                f.write("%016x %s\n" % (old, " ".join("%x" % w for w in key)))
            self.assertEqual(tev_spec.read_keys(path, TEV), {tev_spec.key_hash(key): key})

    def test_keys_file_roundtrip(self):
        for kind, keys in ((TEV, (tev_key(1), tev_key(16))), (XF, (xf_key(), xf_key(2, 8, 4)))):
            keys = {tev_spec.key_hash(k): k for k in keys}
            with tempfile.TemporaryDirectory() as d:
                path = os.path.join(d, "keys.txt")
                tev_spec.write_keys(path, keys, kind)
                self.assertEqual(tev_spec.read_keys(path, kind), keys)


class Fallbacks(unittest.TestCase):
    def test_all_divides_variant(self):
        plain, proj = tev_key(1), tev_key(2)
        proj[94] = 0x4
        keys = {tev_spec.key_hash(k): k for k in (plain, proj)}
        out = tev_spec.with_fallbacks(keys, TEV)
        variant = list(plain)
        variant[94] = 0xFF
        self.assertEqual(len(out), 3)                       # the two keys, and the variant of the plain one only
        self.assertEqual(out[tev_spec.key_hash(variant)], variant)
        self.assertIn(tev_spec.key_hash(plain), out)
        self.assertIn(tev_spec.key_hash(proj), out)
        self.assertEqual(tev_spec.with_fallbacks(out, TEV), out)   # idempotent
        xfk = {tev_spec.key_hash(xf_key()): xf_key()}
        self.assertEqual(tev_spec.with_fallbacks(xfk, XF), xfk)    # XF keys are left alone


class Source(unittest.TestCase):
    def test_tev(self):
        src = tev_spec.shader_source(tev_key(3), TEV)
        self.assertTrue(src.startswith("#version 460\n"))
        self.assertIn("#define TEV_RUN_STAGES(n) tev_stage(0); tev_stage(1); tev_stage(2);", src)
        self.assertIn("    if (i == 1) return int(%du);" % 0x08FA8F, src)
        self.assertIn("    if (i == 49) return int((tev_word(49) & %du) | %du);" % (0xFF00FFFF, 0x3F0000), src)
        self.assertNotIn("if (i == 50)", src)  # fog data stays uniform
        # the structural fields of the partly specialised words are pure constants (TEV_STRUCT), which fold away the code of
        # the options that are off; reading them through the masked merge above kept all of a shader's fog code
        self.assertIn("#define TEV_STRUCT(i) tev_key_spec(i)", src)
        self.assertIn("int tev_key_spec(int i)\n{\n    if (i == 0) return int(%du);" % (2 << 10), src)
        self.assertIn("    if (i == 49) return int(%du);" % 0x3F0000, src)
        self.assertIn("    if (i == 54) return int(0u);", src)
        self.assertIn("    if (i == 93) return int(0u);", src)
        for w, m in TEV.fields:   # every partial word is one the core reads only through TEV_STRUCT in its masked fields
            if m not in (0, 0xFFFFFFFF, 0x00FFFFFF):
                self.assertIn("    if (i == %d) return int(" % w, src.split("int tev_key_spec(int i)", 1)[1])
        self.assertNotIn("TEV_ZTEX", src.split("\n", 2)[1])
        self.assertEqual(tev_spec.shader_source(tev_key(1, True), TEV).split("\n")[1], "#define TEV_ZTEX")

    def test_xf(self):
        src = tev_spec.shader_source(xf_key(ncol=1, ntex=2, lights=8), XF)
        self.assertIn("#define XF_W(i) xf_spec(i)", src)
        self.assertIn("    if (i == 750) return int(%du);" % 0x80000003, src)
        self.assertIn("    if (i == 745) return int(1u);", src)   # a partial word: its masked bits as a constant
        self.assertNotIn("xf_word(745)", src)
        self.assertIn("#define XF_RUN_CHANNELS(n) xf_channel(0);\n", src)
        self.assertIn("#define XF_RUN_TEXGENS(n) xf_texgen(0); xf_texgen(1);\n", src)
        self.assertIn("xf_light_rgb(cc, 7);", src)
        self.assertNotIn("    if (i == 0) return int(", src)  # matrices stay uniform
        self.assertIn("#define XF_RUN_CHANNELS(n) \n", tev_spec.shader_source(xf_key(ncol=0), XF))


class Pack(unittest.TestCase):
    def test_roundtrip(self):
        for kind, keys in ((TEV, (tev_key(2), tev_key(1), tev_key(4, True))), (XF, (xf_key(), xf_key(2)))):
            entries = [(tev_spec.key_hash(k), k, bytes([i]) * (10 + i)) for i, k in enumerate(keys)]
            with tempfile.TemporaryDirectory() as d:
                path = os.path.join(d, "p.pack")
                tev_spec.write_pack(path, entries, kind)
                self.assertEqual(tev_spec.read_pack(path, kind), sorted(entries, key=lambda e: e[0]))
                other = XF if kind is TEV else TEV
                self.assertRaises(ValueError, tev_spec.read_pack, path, other)
                self.assertEqual(tev_spec.pack_abi(path), kind.abi())   # the stamp of the sources is in the header
                with open(path, "rb") as f:
                    self.assertEqual(struct.unpack("<4I", f.read(16)), (tev_spec.MAGIC, 3, len(entries), kind.words))

    def test_stamp_differs_by_kind_and_is_stable(self):
        self.assertEqual(TEV.abi(), tev_spec.Kind("tev").abi())
        self.assertNotEqual(TEV.abi(), XF.abi())


class KeyLines(unittest.TestCase):
    """The keys file the renderer appends to on the SD card is collected like a log."""

    def line(self, key):
        return "%016x %s\n" % (tev_spec.key_hash(key), " ".join("%x" % w for w in key))

    def test_collects_key_lines_of_its_kind_only(self):
        t, x = TEV.normalize(tev_key(2)), xf_key(2)
        lines = ["# a comment\n", self.line(t), self.line(x), "\n", "garbage words here\n"]
        self.assertEqual(tev_spec.parse_key_lines(lines, TEV), {tev_spec.key_hash(t): t})
        self.assertEqual(tev_spec.parse_key_lines(lines, XF), {tev_spec.key_hash(x): x})

    def test_rejects_damaged_lines(self):
        t = TEV.normalize(tev_key(1))
        good = self.line(t)
        wrong_hash = "%016x%s" % (tev_spec.key_hash(t) ^ 1, good[16:])
        cut = good[:len(good) // 2] + "\n"                 # a line the console did not finish writing
        not_hex = good.replace(" ", " z", 1)
        for bad in (wrong_hash, cut, not_hex):
            self.assertEqual(tev_spec.parse_key_lines([bad], TEV), {})

    def test_collect_and_exclude_pack(self):
        a, b = TEV.normalize(tev_key(1)), TEV.normalize(tev_key(2))
        with tempfile.TemporaryDirectory() as d:
            new, keys, base = os.path.join(d, "tev_keys_new.txt"), os.path.join(d, "keys.txt"), os.path.join(d, "base.pack")
            with open(new, "w") as f:
                f.write(self.line(a) + self.line(b))
            args = type("A", (), {"keys": keys, "logs": [new]})
            self.assertEqual(tev_spec.cmd_collect(args, TEV), 0)
            self.assertEqual(set(tev_spec.read_keys(keys, TEV)), {tev_spec.key_hash(a), tev_spec.key_hash(b)})
            tev_spec.write_pack(base, [(tev_spec.key_hash(a), a, b"x")], TEV)
            have = {h for h, _, _ in tev_spec.read_pack(base, TEV)}
            self.assertEqual(have, {tev_spec.key_hash(a)})


if __name__ == "__main__":
    unittest.main()
