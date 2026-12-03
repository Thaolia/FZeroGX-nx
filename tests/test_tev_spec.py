#!/usr/bin/env python3
"""src/tools/tev_spec.py: mask, hash, log parsing, generated source and pack layout."""
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "tools"))
import tev_spec  # noqa: E402


def log_lines(key, prefix="[  12.345] "):
    """The four lines gx_dk.c logs for a key (log_spec_key)."""
    h = tev_spec.key_hash(key)
    return ["%sgx_dk: tev key %016x %d/4: %s" % (prefix, h, p + 1, " ".join("%x" % w for w in key[24 * p:24 * p + 24]))
            for p in range(4)]


def sample_key(stages=1, ztex=False):
    key = [0] * tev_spec.WORDS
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


class TevSpec(unittest.TestCase):
    def test_mask(self):
        m = tev_spec.read_mask()
        self.assertEqual(len(m), 96)
        self.assertEqual(m[0], 0x00073C00)
        self.assertEqual(m[49], 0x00FF0000)
        self.assertEqual(m[50], 0)
        self.assertEqual(m[1], 0x00FFFFFF)

    def test_hash_matches_c(self):
        # the vector tests/test_gx_tev.c checks against fzgx_tev_spec_hash
        self.assertEqual(tev_spec.key_hash([i * 0x01010101 & 0xFFFFFFFF for i in range(96)]), 0xFA9E677A24D4BDE5)

    def test_parse_logs(self):
        a, b = sample_key(1), sample_key(3, True)
        lines = log_lines(a) + ["noise"] + log_lines(b)[:3]  # b incomplete
        self.assertEqual(tev_spec.parse_logs(lines), {tev_spec.key_hash(a): a})
        bad = log_lines(b)
        self.assertIn(" 8e931", bad[0])
        bad[0] = bad[0].replace(" 8e931", " 8e932")  # a word that does not match the hash
        self.assertEqual(tev_spec.parse_logs(bad), {})

    def test_keys_file_roundtrip(self):
        keys = {tev_spec.key_hash(k): k for k in (sample_key(1), sample_key(16))}
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "keys.txt")
            tev_spec.write_keys(path, keys)
            self.assertEqual(tev_spec.read_keys(path), keys)

    def test_source(self):
        mask = tev_spec.read_mask()
        src = tev_spec.shader_source(sample_key(3), mask)
        self.assertTrue(src.startswith("#version 460\n"))
        self.assertIn("#define TEV_RUN_STAGES(n) tev_stage(0); tev_stage(1); tev_stage(2);", src)
        self.assertIn("    if (i == 1) return %d;" % 0x08FA8F, src)
        self.assertIn("    if (i == 49) return int((tev_word(49) & %du) | %du);" % (0xFF00FFFF, 0x3F0000), src)
        self.assertNotIn("if (i == 50)", src)  # fog data stays uniform
        self.assertNotIn("TEV_ZTEX", src.split("\n", 2)[1])
        self.assertEqual(tev_spec.shader_source(sample_key(1, True), mask).split("\n")[1], "#define TEV_ZTEX")

    def test_pack_roundtrip(self):
        entries = [(tev_spec.key_hash(k), k, bytes([i]) * (10 + i)) for i, k in
                   enumerate((sample_key(2), sample_key(1), sample_key(4, True)))]
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "p.pack")
            tev_spec.write_pack(path, entries)
            back = tev_spec.read_pack(path)
        self.assertEqual(back, sorted(entries, key=lambda e: e[0]))


if __name__ == "__main__":
    unittest.main()
