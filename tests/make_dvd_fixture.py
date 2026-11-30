"""Builds the DVD layer's test discs from synthetic data (no game data): an ISO, its extraction by
src/tools/fzgx_disc.py, and a copy of the extraction with little-endian replacements.

    python3 -I tests/make_dvd_fixture.py OUT_DIR
"""
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent / "src" / "tools"))
import fzgx_disc  # noqa: E402
from test_fzgx_disc import build_disc  # noqa: E402


def pattern(seed: int, n: int) -> bytes:
    return bytes((seed * 31 + i * 7 + (i >> 8)) & 0xFF for i in range(n))


def main() -> int:
    out = Path(sys.argv[1])
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    tree = {
        "a.bin": pattern(1, 100),                  # not a multiple of 32
        "Sub": {"b.bin": pattern(2, 5000), "Deep": {"c.dat": pattern(3, 64)}},
        "conv.bin": pattern(4, 256),
        "grow.bin": pattern(5, 40),
        "z.bin": pattern(6, 1),
    }
    image = out / "disc.iso"
    image.write_bytes(build_disc(tree))
    plain = out / "plain"
    if fzgx_disc.main(["extract", str(image), str(plain)]) != 0:
        return 1
    le = out / "le"
    shutil.copytree(plain, le)
    (le / "le/files").mkdir(parents=True)
    (le / "le/files/conv.bin").write_bytes(bytes(255 - b for b in pattern(4, 256)))  # same size: used
    (le / "le/files/grow.bin").write_bytes(pattern(9, 41))                         # size differs: ignored
    (le / "le/files.txt").write_text("files/conv.bin\nfiles/grow.bin\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
