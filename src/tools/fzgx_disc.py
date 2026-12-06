#!/usr/bin/env python3
"""Unpack a GameCube disc image for the Switch port, and convert its data to little-endian.

  info       <image>          print the disc header (game ID, region, sizes)
  extract    <image> <out>    write out/sys/* and out/files/** (ISO/GCM directly, RVZ/WIA/GCZ
                              through DolphinTool, which must be installed separately)
  pack       <dir> <image>    build an ISO from a folder written by extract (the files keep the
                              offsets the disc's FST gives them), for testing the port's image reader
  convert-le <out>            run the registered per-format converters into out/le/ and write
                              out/le/manifest.json and out/le/files.txt; files no converter
                              claims stay big-endian and the port swaps them at load time

The disc image is untrusted input: every offset, size and name is validated before use.
Run it with `python3 -I`. Nothing here writes into the repository.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path
from typing import Callable

DISC_MAGIC = 0xC2339F3D
BOOT_SIZE = 0x440
BI2_OFFSET, BI2_SIZE = 0x440, 0x2000
APPLOADER_OFFSET = 0x2440
GC_DISC_SIZE = 1_459_978_240  # full-size GameCube disc
FST_ENTRY = 12

REGIONS = {"E": "USA", "P": "EUR", "J": "JAP"}  # Dolphin's memory card file suffixes
KNOWN_GAMES = {"GFZE01", "GFZP01", "GFZJ01"}
COMPRESSED = {".rvz", ".wia", ".gcz", ".ciso", ".wbfs"}


class DiscError(Exception):
    pass


@dataclass
class Header:
    game_id: str
    disc_number: int
    version: int
    title: str
    dol_offset: int
    fst_offset: int
    fst_size: int

    @property
    def region(self) -> str:
        return REGIONS.get(self.game_id[3:4], "UNK")


@dataclass
class Entry:
    path: str       # relative, '/'-separated, under files/
    offset: int
    size: int


def read_at(f, offset: int, size: int, image_size: int) -> bytes:
    if offset < 0 or size < 0 or offset + size > image_size:
        raise DiscError(f"read of {size:#x} bytes at {offset:#x} is outside the image ({image_size:#x})")
    f.seek(offset)
    data = f.read(size)
    if len(data) != size:
        raise DiscError(f"short read at {offset:#x}")
    return data


def parse_header(boot: bytes) -> Header:
    if len(boot) < BOOT_SIZE:
        raise DiscError("image smaller than a disc header")
    (magic,) = struct.unpack_from(">I", boot, 0x1C)
    if magic != DISC_MAGIC:
        raise DiscError(f"not a GameCube disc (magic {magic:#010x}, expected {DISC_MAGIC:#010x})")
    game_id = boot[0:6].decode("ascii", "replace")
    if not all(c.isalnum() for c in game_id):
        raise DiscError(f"invalid game ID {game_id!r}")
    title = boot[0x20:0x400].split(b"\0", 1)[0].decode("shift_jis" if game_id[3] == "J" else "latin-1", "replace")
    dol, fst, fst_size = struct.unpack_from(">III", boot, 0x420)
    return Header(game_id, boot[6], boot[7], title, dol, fst, fst_size)


def dol_size(dol_head: bytes) -> int:
    """End of the furthest text/data section of a DOL header (0x100 bytes)."""
    offsets = struct.unpack_from(">18I", dol_head, 0)
    sizes = struct.unpack_from(">18I", dol_head, 0x90)
    end = 0x100
    for off, size in zip(offsets, sizes):
        if size:
            end = max(end, off + size)
    return end


def safe_name(raw: bytes) -> str:
    name = raw.decode("shift_jis", "replace")
    if not name or name in (".", "..") or "/" in name or "\\" in name or "\0" in name:
        raise DiscError(f"unsafe file name {raw!r} in the FST")
    return name


def parse_fst(fst: bytes, image_size: int) -> list[Entry]:
    if len(fst) < FST_ENTRY:
        raise DiscError("FST too small")
    flags, count = fst[0], struct.unpack_from(">I", fst, 8)[0]
    if flags != 1 or count < 1 or count * FST_ENTRY > len(fst):
        raise DiscError(f"bad FST root (flags {flags}, {count} entries, {len(fst)} bytes)")
    strings = count * FST_ENTRY

    def name_at(off: int) -> bytes:
        start = strings + off
        if start >= len(fst):
            raise DiscError("FST name offset past the string table")
        end = fst.find(b"\0", start)
        return fst[start:end if end >= 0 else len(fst)]

    entries: list[Entry] = []
    # Stack of (end index, path prefix); entry i belongs to every directory whose end > i.
    stack: list[tuple[int, str]] = [(count, "")]
    i = 1
    while i < count:
        while stack and i >= stack[-1][0]:
            stack.pop()
        if not stack:
            raise DiscError("FST directory nesting is inconsistent")
        word0, a, b = struct.unpack_from(">III", fst, i * FST_ENTRY)
        is_dir, name = word0 >> 24, safe_name(name_at(word0 & 0xFFFFFF))
        path = stack[-1][1] + name
        if is_dir:
            if not (i < b <= stack[-1][0]):
                raise DiscError(f"FST directory {path!r} ends at {b}, outside its parent")
            stack.append((b, path + "/"))
        else:
            if a + b > image_size:
                raise DiscError(f"{path!r} ({b:#x} bytes at {a:#x}) lies outside the image")
            entries.append(Entry(path, a, b))
        i += 1
    return entries


def find_dolphin_tool() -> str | None:
    env = os.environ.get("FZGX_DOLPHINTOOL")
    if env:
        return env
    for name in ("DolphinTool", "dolphin-tool", "DolphinTool.exe"):
        found = shutil.which(name)
        if found:
            return found
    return None


def to_windows_path(path: Path) -> str:
    try:
        return subprocess.run(["wslpath", "-w", str(path)], check=True, capture_output=True, text=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return str(path)


def decompress(image: Path, work: Path) -> Path:
    tool = find_dolphin_tool()
    if not tool:
        raise DiscError(f"{image.suffix} images need DolphinTool (set FZGX_DOLPHINTOOL to its path), "
                        "or convert the image to ISO in Dolphin first")
    out = work / (image.stem + ".iso")
    conv = to_windows_path if tool.lower().endswith(".exe") else str
    cmd = [tool, "convert", "-i", conv(image), "-o", conv(out), "-f", "iso"]
    print("running:", " ".join(cmd), file=sys.stderr)
    res = subprocess.run(cmd)
    if res.returncode != 0 or not out.is_file():
        raise DiscError(f"DolphinTool failed (exit {res.returncode})")
    return out


CISO_HEADER = 0x8000                 # "CISO", block size (LE), then a 0x7FF8-byte block map
GAMECUBE_DISC_SIZE = 0x57058000


def expand_ciso(image: Path, work: Path) -> Path:
    """A CISO image to a plain ISO: blocks marked 1 in the map are stored in order after the
    header, blocks marked 0 are zeros. DolphinTool cannot convert a CISO, whose disc size is not
    recorded."""
    size = image.stat().st_size
    with image.open("rb") as f:
        head = f.read(CISO_HEADER)
        if len(head) != CISO_HEADER or head[:4] != b"CISO":
            raise DiscError(f"{image.name}: not a CISO image")
        block = int.from_bytes(head[4:8], "little")
        if block == 0 or block & (block - 1) or block > 64 << 20:
            raise DiscError(f"{image.name}: implausible CISO block size {block:#x}")
        bmap = head[8:]
        if any(b > 1 for b in bmap):
            raise DiscError(f"{image.name}: corrupt CISO block map")
        present = bmap.count(1)
        if CISO_HEADER + present * block > size:
            raise DiscError(f"{image.name}: {present} blocks mapped but the file is too short")
        last = max((i for i, b in enumerate(bmap) if b), default=-1)
        out = work / (image.stem + ".iso")
        print(f"expanding CISO: {present} blocks of {block:#x} bytes", file=sys.stderr)
        zero = bytes(block)
        with out.open("wb") as o:
            for i in range(last + 1):
                o.write(f.read(block) if bmap[i] else zero)
            if o.tell() < GAMECUBE_DISC_SIZE:
                o.truncate(GAMECUBE_DISC_SIZE)
    return out


def open_image(image: Path, work: Path) -> Path:
    if image.suffix.lower() == ".ciso":
        return expand_ciso(image, work)
    if image.suffix.lower() in COMPRESSED:
        return decompress(image, work)
    return image


def read_layout(f, image_size: int) -> tuple[Header, bytes, list[Entry]]:
    boot = read_at(f, 0, BOOT_SIZE, image_size)
    hdr = parse_header(boot)
    if hdr.fst_size == 0 or hdr.fst_size > 64 << 20:
        raise DiscError(f"implausible FST size {hdr.fst_size:#x}")
    fst = read_at(f, hdr.fst_offset, hdr.fst_size, image_size)
    return hdr, boot, parse_fst(fst, image_size)


def copy_range(f, out: Path, offset: int, size: int, image_size: int) -> str:
    if offset + size > image_size:
        raise DiscError(f"{out.name}: range outside the image")
    h = hashlib.sha1()
    f.seek(offset)
    with open(out, "wb") as o:
        left = size
        while left:
            chunk = f.read(min(left, 1 << 20))
            if not chunk:
                raise DiscError(f"{out.name}: short read")
            o.write(chunk)
            h.update(chunk)
            left -= len(chunk)
    return h.hexdigest()


def cmd_info(args) -> int:
    with tempfile.TemporaryDirectory() as tmp:
        image = open_image(args.image, Path(tmp))
        size = image.stat().st_size
        with open(image, "rb") as f:
            hdr, _, entries = read_layout(f, size)
    print(f"game ID   {hdr.game_id} (disc {hdr.disc_number + 1}, revision {hdr.version})")
    print(f"region    {hdr.region}")
    print(f"title     {hdr.title}")
    print(f"files     {len(entries)}, {sum(e.size for e in entries)} bytes")
    if hdr.game_id not in KNOWN_GAMES:
        print(f"warning: {hdr.game_id} is not a disc this port supports ({', '.join(sorted(KNOWN_GAMES))})")
    return 0


def cmd_extract(args) -> int:
    out: Path = args.out
    if out.exists() and any(out.iterdir()) and not args.force:
        raise DiscError(f"{out} is not empty (use --force to overwrite)")
    with tempfile.TemporaryDirectory(dir=args.work) as tmp:
        image = open_image(args.image, Path(tmp))
        size = image.stat().st_size
        with open(image, "rb") as f:
            hdr, boot, entries = read_layout(f, size)
            if hdr.game_id not in KNOWN_GAMES and not args.any_game:
                raise DiscError(f"{hdr.game_id} is not F-Zero GX ({', '.join(sorted(KNOWN_GAMES))}); "
                                "pass --any-game to extract it anyway")
            sysdir, files = out / "sys", out / "files"
            sysdir.mkdir(parents=True, exist_ok=True)
            files.mkdir(parents=True, exist_ok=True)
            hashes: dict[str, str] = {}
            hashes["sys/boot.bin"] = copy_range(f, sysdir / "boot.bin", 0, BOOT_SIZE, size)
            hashes["sys/bi2.bin"] = copy_range(f, sysdir / "bi2.bin", BI2_OFFSET, BI2_SIZE, size)
            app_head = read_at(f, APPLOADER_OFFSET, 0x20, size)
            app_size, trailer = struct.unpack_from(">II", app_head, 0x14)
            hashes["sys/apploader.img"] = copy_range(f, sysdir / "apploader.img", APPLOADER_OFFSET,
                                                     0x20 + app_size + trailer, size)
            dol_len = dol_size(read_at(f, hdr.dol_offset, 0x100, size))
            hashes["sys/main.dol"] = copy_range(f, sysdir / "main.dol", hdr.dol_offset, dol_len, size)
            hashes["sys/fst.bin"] = copy_range(f, sysdir / "fst.bin", hdr.fst_offset, hdr.fst_size, size)
            root = files.resolve()
            for e in entries:
                dest = (files / e.path).resolve()
                if root not in dest.parents:
                    raise DiscError(f"{e.path!r} escapes the output directory")
                dest.parent.mkdir(parents=True, exist_ok=True)
                hashes["files/" + e.path] = copy_range(f, dest, e.offset, e.size, size)
    (out / "disc.json").write_text(json.dumps({
        "game_id": hdr.game_id, "region": hdr.region, "revision": hdr.version,
        "disc": hdr.disc_number, "title": hdr.title, "files": len(entries),
        "sha1": hashes,
    }, indent=1, sort_keys=True) + "\n")
    print(f"{hdr.game_id} ({hdr.region}): {len(entries)} files extracted to {out}")
    return 0


def cmd_pack(args) -> int:
    src: Path = args.dir
    image: Path = args.image
    if image.exists() and not args.force:
        raise DiscError(f"{image} exists (use --force to overwrite)")
    sysdir, files = src / "sys", src / "files"
    parts = {n: (sysdir / n).read_bytes() if (sysdir / n).is_file() else None
             for n in ("boot.bin", "bi2.bin", "apploader.img", "main.dol", "fst.bin")}
    missing = [n for n, v in parts.items() if v is None]
    if missing:
        raise DiscError(f"{sysdir} lacks {', '.join(missing)}: is {src} a folder written by extract?")
    hdr = parse_header(parts["boot.bin"])
    if len(parts["boot.bin"]) != BOOT_SIZE or len(parts["bi2.bin"]) != BI2_SIZE:
        raise DiscError("boot.bin or bi2.bin has the wrong size")
    if hdr.fst_size != len(parts["fst.bin"]):
        raise DiscError(f"fst.bin is {len(parts['fst.bin'])} bytes, the header says {hdr.fst_size}")
    entries = parse_fst(parts["fst.bin"], GC_DISC_SIZE)
    root = files.resolve()
    with open(image, "wb") as out:
        def put(offset: int, data: bytes) -> None:
            out.seek(offset)
            out.write(data)
        put(0, parts["boot.bin"])
        put(BI2_OFFSET, parts["bi2.bin"])
        put(APPLOADER_OFFSET, parts["apploader.img"])
        put(hdr.dol_offset, parts["main.dol"])
        put(hdr.fst_offset, parts["fst.bin"])
        end = max([hdr.fst_offset + hdr.fst_size, hdr.dol_offset + len(parts["main.dol"]),
                   APPLOADER_OFFSET + len(parts["apploader.img"])] + [e.offset + e.size for e in entries])
        for e in entries:
            path = (files / e.path).resolve()
            if root not in path.parents or not path.is_file():
                raise DiscError(f"{e.path!r}: not a file under {files}")
            if path.stat().st_size != e.size:
                raise DiscError(f"{e.path!r}: {path.stat().st_size} bytes, the FST says {e.size}")
            out.seek(e.offset)
            with open(path, "rb") as f:
                shutil.copyfileobj(f, out, 1 << 20)
        size = GC_DISC_SIZE if args.full_size else (end + 0x7FF) & ~0x7FF
        out.truncate(size)   # the gaps stay zero, as unused disc space reads on the console
    print(f"{hdr.game_id} ({hdr.region}): {len(entries)} files packed into {image} ({size} bytes)")
    return 0


# --- little-endian conversion -------------------------------------------------------------
# A converter takes the big-endian bytes of one file and returns the little-endian bytes the
# port's loader expects. Register one per asset format as the platform layer learns it
# (see docs/ARCHITECTURE.md, "Endianness").
Converter = Callable[[bytes], bytes]
CONVERTERS: list[tuple[str, Callable[[str], bool], Converter]] = []


def register(name: str, match: Callable[[str], bool]):
    def wrap(fn: Converter) -> Converter:
        CONVERTERS.append((name, match, fn))
        return fn
    return wrap


def cmd_convert_le(args) -> int:
    src: Path = args.out
    info = json.loads((src / "disc.json").read_text())
    le = src / "le"
    le.mkdir(exist_ok=True)
    manifest = {"game_id": info["game_id"], "converters": [n for n, _, _ in CONVERTERS], "files": {}}
    converted = 0
    for rel in sorted(info["sha1"]):
        for name, match, fn in CONVERTERS:
            if not match(rel):
                continue
            data = (src / rel).read_bytes()
            outp = le / rel
            outp.parent.mkdir(parents=True, exist_ok=True)
            result = fn(data)
            outp.write_bytes(result)
            manifest["files"][rel] = {"format": name, "source_sha1": info["sha1"][rel],
                                      "sha1": hashlib.sha1(result).hexdigest()}
            converted += 1
            break
    (le / "manifest.json").write_text(json.dumps(manifest, indent=1, sort_keys=True) + "\n")
    # The port reads this plain list (one "files/..." path per line) at mount time; a converted
    # file must keep its size, since offsets into it come from the disc's FST.
    (le / "files.txt").write_text("".join(f"{rel}\n" for rel in sorted(manifest["files"])))
    print(f"{converted} of {len(info['sha1'])} files converted ({len(CONVERTERS)} converters registered)")
    return 0


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("info")
    p.add_argument("image", type=Path)
    p.set_defaults(fn=cmd_info)
    p = sub.add_parser("extract")
    p.add_argument("image", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--force", action="store_true", help="write into a non-empty directory")
    p.add_argument("--any-game", action="store_true", help="accept a disc other than F-Zero GX")
    p.add_argument("--work", type=Path, default=None, help="where to put a decompressed RVZ (default: system temp)")
    p.set_defaults(fn=cmd_extract)
    p = sub.add_parser("pack")
    p.add_argument("dir", type=Path)
    p.add_argument("image", type=Path)
    p.add_argument("--force", action="store_true", help="overwrite an existing image")
    p.add_argument("--full-size", action="store_true", help="pad to the 1,459,978,240 bytes of a full disc")
    p.set_defaults(fn=cmd_pack)
    p = sub.add_parser("convert-le")
    p.add_argument("out", type=Path)
    p.set_defaults(fn=cmd_convert_le)
    args = ap.parse_args(argv)
    try:
        return args.fn(args)
    except DiscError as e:
        print(f"error: {e}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
