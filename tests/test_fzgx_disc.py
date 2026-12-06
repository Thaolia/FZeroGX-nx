"""Tests for src/tools/fzgx_disc.py on synthetic disc images (no game data involved)."""
import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "src" / "tools"))
import fzgx_disc as disc  # noqa: E402


def build_disc(tree: dict, game_id: bytes = b"GFZE01", names_override: dict | None = None) -> bytes:
    """tree: {"dir": {...}, "file": bytes}. Returns a minimal but well-formed disc image."""
    entries, strings = [], bytearray()
    blobs = []

    def add_name(name: str) -> int:
        off = len(strings)
        strings.extend((names_override or {}).get(name, name.encode()) + b"\0")
        return off

    def walk(node: dict, parent: int):
        for name in sorted(node):
            val = node[name]
            idx = len(entries)
            if isinstance(val, dict):
                entries.append([1, add_name(name), parent, 0])
                walk(val, idx)
                entries[idx][3] = len(entries)
            else:
                entries.append([0, add_name(name), 0, len(val)])
                blobs.append((idx, val))

    entries.append([1, 0, 0, 0])
    strings.extend(b"\0")
    walk(tree, 0)
    entries[0][3] = len(entries)
    entries[0][1] = 0

    dol_off = 0x4000
    dol = bytearray(0x100)
    struct.pack_into(">I", dol, 0, 0x100)        # text0 offset
    struct.pack_into(">I", dol, 0x90, 0x200)     # text0 size
    dol += b"\x11" * 0x200
    fst_off = dol_off + len(dol)
    fst_size = len(entries) * 12 + len(strings)
    data_off = (fst_off + fst_size + 0x7FFF) & ~0x7FFF
    img = bytearray(data_off)
    pos = data_off
    for idx, blob in blobs:
        entries[idx][2] = pos
        img += blob
        pos += len(blob)
    fst = bytearray()
    for flags, name, a, b in entries:
        fst += struct.pack(">III", (flags << 24) | name, a, b)
    fst += strings

    img[0:6] = game_id
    img[0x1C:0x20] = struct.pack(">I", disc.DISC_MAGIC)
    img[0x20:0x28] = b"TESTDISC"
    struct.pack_into(">III", img, 0x420, dol_off, fst_off, fst_size)
    struct.pack_into(">II", img, disc.APPLOADER_OFFSET + 0x14, 0x40, 0)
    img[dol_off:dol_off + len(dol)] = dol
    img[fst_off:fst_off + fst_size] = fst
    return bytes(img)


class DiscTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self.tmp.name)

    def tearDown(self):
        self.tmp.cleanup()

    def write(self, data: bytes) -> Path:
        p = self.dir / "disc.iso"
        p.write_bytes(data)
        return p

    def test_extract_tree(self):
        tree = {"a.bin": b"A" * 10, "sub": {"b.bin": b"B" * 3000, "deeper": {"c": b"C"}}, "z": b""}
        image = self.write(build_disc(tree))
        out = self.dir / "out"
        self.assertEqual(disc.main(["extract", str(image), str(out)]), 0)
        self.assertEqual((out / "files/a.bin").read_bytes(), b"A" * 10)
        self.assertEqual((out / "files/sub/b.bin").read_bytes(), b"B" * 3000)
        self.assertEqual((out / "files/sub/deeper/c").read_bytes(), b"C")
        self.assertEqual((out / "files/z").read_bytes(), b"")
        self.assertEqual((out / "sys/main.dol").stat().st_size, 0x300)
        self.assertEqual((out / "sys/apploader.img").stat().st_size, 0x60)
        info = json.loads((out / "disc.json").read_text())
        self.assertEqual(info["game_id"], "GFZE01")
        self.assertEqual(info["region"], "USA")
        self.assertEqual(info["files"], 4)
        # Refuses to overwrite.
        self.assertEqual(disc.main(["extract", str(image), str(out)]), 1)
        self.assertEqual(disc.main(["extract", str(image), str(out), "--force"]), 0)

    def test_pack_round_trip(self):
        tree = {"a.bin": b"A" * 10, "sub": {"b.bin": b"B" * 3000, "deeper": {"c": b"C"}}, "z": b""}
        original = self.write(build_disc(tree))
        first = self.dir / "first"
        self.assertEqual(disc.main(["extract", str(original), str(first)]), 0)
        packed = self.dir / "packed.iso"
        self.assertEqual(disc.main(["pack", str(first), str(packed)]), 0)
        self.assertEqual(disc.main(["pack", str(first), str(packed)]), 1)      # refuses to overwrite
        self.assertEqual(disc.main(["pack", str(first), str(packed), "--force"]), 0)
        self.assertEqual(disc.main(["info", str(packed)]), 0)
        second = self.dir / "second"
        self.assertEqual(disc.main(["extract", str(packed), str(second)]), 0)
        for rel in ("sys/boot.bin", "sys/bi2.bin", "sys/apploader.img", "sys/main.dol", "sys/fst.bin",
                    "files/a.bin", "files/sub/b.bin", "files/sub/deeper/c", "files/z"):
            self.assertEqual((first / rel).read_bytes(), (second / rel).read_bytes(), rel)
        # The files sit where the original FST puts them: the images agree on every byte they both fill.
        a, b = original.read_bytes(), packed.read_bytes()
        n = min(len(a), len(b))
        self.assertEqual(a[:n], b[:n])

    def test_pack_rejects_a_folder_that_is_not_an_extraction(self):
        (self.dir / "x").mkdir()
        self.assertEqual(disc.main(["pack", str(self.dir / "x"), str(self.dir / "o.iso")]), 1)
        first = self.dir / "first"
        self.assertEqual(disc.main(["extract", str(self.write(build_disc({"a": b"A"}))), str(first)]), 0)
        (first / "files/a").write_bytes(b"AA")                                   # size no longer the FST's
        self.assertEqual(disc.main(["pack", str(first), str(self.dir / "o.iso")]), 1)

    def test_convert_le_without_converters(self):
        image = self.write(build_disc({"a": b"xy"}))
        out = self.dir / "out"
        disc.main(["extract", str(image), str(out)])
        self.assertEqual(disc.main(["convert-le", str(out)]), 0)
        man = json.loads((out / "le/manifest.json").read_text())
        self.assertEqual(man["files"], {})

    def test_rejects_other_game(self):
        image = self.write(build_disc({"a": b"x"}, game_id=b"GALE01"))
        self.assertEqual(disc.main(["extract", str(image), str(self.dir / "o")]), 1)
        self.assertEqual(disc.main(["extract", str(image), str(self.dir / "o"), "--any-game"]), 0)

    def test_rejects_bad_magic(self):
        data = bytearray(build_disc({"a": b"x"}))
        data[0x1C] ^= 0xFF
        image = self.write(bytes(data))
        with self.assertRaises(disc.DiscError):
            with open(image, "rb") as f:
                disc.read_layout(f, len(data))

    def test_rejects_path_traversal(self):
        for bad in (b"..", b"a/b", b""):
            data = build_disc({"evil": b"x"}, names_override={"evil": bad})
            with self.assertRaises(disc.DiscError, msg=bad):
                fst_off, fst_size = struct.unpack_from(">II", data, 0x424)
                disc.parse_fst(data[fst_off:fst_off + fst_size], len(data))

    def test_rejects_file_outside_image(self):
        data = bytearray(build_disc({"a": b"xyz"}))
        fst_off, fst_size = struct.unpack_from(">II", data, 0x424)
        struct.pack_into(">I", data, fst_off + 12 + 8, 0x7FFFFFFF)  # entry 1 length
        with self.assertRaises(disc.DiscError):
            disc.parse_fst(bytes(data[fst_off:fst_off + fst_size]), len(data))

    def test_rejects_bad_nesting(self):
        data = bytearray(build_disc({"d": {"f": b"1"}}))
        fst_off, fst_size = struct.unpack_from(">II", data, 0x424)
        struct.pack_into(">I", data, fst_off + 12 + 8, 99)  # dir "d" ends past the root
        with self.assertRaises(disc.DiscError):
            disc.parse_fst(bytes(data[fst_off:fst_off + fst_size]), len(data))

    def make_ciso(self, image: bytes, block: int) -> Path:
        """CISO of image: all-zero blocks left out of the map, the rest stored in order."""
        blocks = [image[i:i + block].ljust(block, b"\0") for i in range(0, len(image), block)]
        bmap = bytearray(disc.CISO_HEADER - 8)
        data = bytearray()
        for i, blk in enumerate(blocks):
            if any(blk):
                bmap[i] = 1
                data += blk
        p = self.dir / "disc.ciso"
        p.write_bytes(b"CISO" + block.to_bytes(4, "little") + bmap + data)
        return p

    def test_ciso_matches_iso(self):
        tree = {"a.bin": b"A" * 70000, "sub": {"b.bin": b"B" * 3}}
        image = build_disc(tree)
        ciso = self.make_ciso(image, 0x8000)
        out_iso, out_ciso = self.dir / "iso", self.dir / "ciso"
        self.assertEqual(disc.main(["extract", str(self.write(image)), str(out_iso)]), 0)
        self.assertEqual(disc.main(["extract", str(ciso), str(out_ciso), "--work", str(self.dir)]), 0)
        for rel in ("files/a.bin", "files/sub/b.bin", "sys/main.dol", "sys/boot.bin", "sys/fst.bin"):
            self.assertEqual((out_iso / rel).read_bytes(), (out_ciso / rel).read_bytes(), rel)

    def test_ciso_rejects_corrupt(self):
        bad = self.dir / "bad.ciso"
        bad.write_bytes(b"CISO" + (3).to_bytes(4, "little") + bytes(disc.CISO_HEADER - 8))
        with self.assertRaises(disc.DiscError):
            disc.expand_ciso(bad, self.dir)                       # block size not a power of two
        short = self.dir / "short.ciso"
        bmap = bytearray(disc.CISO_HEADER - 8)
        bmap[0] = 1
        short.write_bytes(b"CISO" + (0x8000).to_bytes(4, "little") + bmap + b"x" * 10)
        with self.assertRaises(disc.DiscError):
            disc.expand_ciso(short, self.dir)                     # mapped block missing
        bmap[1] = 2
        short.write_bytes(b"CISO" + (0x8000).to_bytes(4, "little") + bmap + bytes(0x10000))
        with self.assertRaises(disc.DiscError):
            disc.expand_ciso(short, self.dir)                     # map values are 0 or 1

    def test_rvz_without_tool(self):
        p = self.dir / "x.rvz"
        p.write_bytes(b"RVZ\x01")
        import os
        old = os.environ.pop("FZGX_DOLPHINTOOL", None)
        try:
            if disc.find_dolphin_tool() is None:
                self.assertEqual(disc.main(["info", str(p)]), 1)
        finally:
            if old is not None:
                os.environ["FZGX_DOLPHINTOOL"] = old


if __name__ == "__main__":
    unittest.main()
