#!/usr/bin/env python3
"""src/tools/tev_spec.py: masks, hash, log parsing, generated sources and pack layout."""
import os
import sys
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

    def test_xf(self):
        self.assertEqual(XF.words, 26)
        self.assertEqual(XF.fields[0], (736 + 0x09, 3))
        self.assertEqual(XF.fields[16], (736 + 0x50, 0x13F))
        self.assertEqual(XF.fields[24:], [(824, 0x1E000), (825, 0xFFFFFFFF)])


class Hash(unittest.TestCase):
    def test_matches_c(self):
        # the vectors tests/test_gx_tev.c and tests/test_gx_xf.c check
        self.assertEqual(tev_spec.key_hash([i * 0x01010101 & 0xFFFFFFFF for i in range(96)]), 0xFA9E677A24D4BDE5)
        self.assertEqual(tev_spec.key_hash([i * 0x01010101 & 0xFFFFFFFF for i in range(26)]), 0x2707B507142354D9)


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

    def test_keys_file_roundtrip(self):
        for kind, keys in ((TEV, (tev_key(1), tev_key(16))), (XF, (xf_key(), xf_key(2, 8, 4)))):
            keys = {tev_spec.key_hash(k): k for k in keys}
            with tempfile.TemporaryDirectory() as d:
                path = os.path.join(d, "keys.txt")
                tev_spec.write_keys(path, keys, kind)
                self.assertEqual(tev_spec.read_keys(path, kind), keys)


class Source(unittest.TestCase):
    def test_tev(self):
        src = tev_spec.shader_source(tev_key(3), TEV)
        self.assertTrue(src.startswith("#version 460\n"))
        self.assertIn("#define TEV_RUN_STAGES(n) tev_stage(0); tev_stage(1); tev_stage(2);", src)
        self.assertIn("    if (i == 1) return int(%du);" % 0x08FA8F, src)
        self.assertIn("    if (i == 49) return int((tev_word(49) & %du) | %du);" % (0xFF00FFFF, 0x3F0000), src)
        self.assertNotIn("if (i == 50)", src)  # fog data stays uniform
        self.assertNotIn("TEV_ZTEX", src.split("\n", 2)[1])
        self.assertEqual(tev_spec.shader_source(tev_key(1, True), TEV).split("\n")[1], "#define TEV_ZTEX")

    def test_xf(self):
        src = tev_spec.shader_source(xf_key(ncol=1, ntex=2, lights=8), XF)
        self.assertIn("#define XF_W(i) xf_spec(i)", src)
        self.assertIn("    if (i == 750) return int(%du);" % 0x80000003, src)
        self.assertIn("    if (i == 745) return int((xf_word(745) & %du) | 1u);" % 0xFFFFFFFC, src)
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


if __name__ == "__main__":
    unittest.main()
