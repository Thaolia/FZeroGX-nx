> Version française : [README.fr.md](README.fr.md)

# FZeroGX-nx

Native Nintendo Switch port (libnx, deko3d) of F-Zero GX, built from the
[fzero-gx-decomp](https://github.com/Thaolia/fzero-gx-decomp) decompilation (branch
`port/portable-types`). No emulator is involved: the decompiled game C is compiled for AArch64
on top of a replacement platform layer.

This repository contains no game code and no game data. The decomp is a git submodule in
`third_party/`, used read only. Game assets come only from the user's own disc.

## Status

| Step | State |
|---|---|
| 0. Repository, decomp submodule, LP64 probe, requests to the decomp | done |
| 1. Build tree, disc tool (ISO/GCM/RVZ → files) | done |
| 2. Launcher (deko3d menu: disc, 16:9 / 4:3 / 4:3 stretch, 60 / 50 Hz, memory card) | done: menu, card creation and launch-and-return checked on Ryujinx 1.1.1375 |
| 3. Memory card in Dolphin's `.raw` format | done: image library and CARD API (host tests) |
| 4. Platform layer (OS, DVD, VI, GX → deko3d, PAD, AX) | started: `src/compat` (MWCC intrinsics, decomp hooks) OS core (arena, time, reports) threads (GameCube priority scheduling) REL modules, MMU windows, DVD (folder or ISO, I/O thread) VI (retrace pacing), GX decoding (command stream, textures), the TEV and XF (vertex) ubershaders the deko3d render thread, fog, lines and points, texture copies, 16:9, indirect texturing, z texturing, bump texgens, texture copy formats and depth copies done (GX self-test checked on Ryujinx 1.1.1375); GX texture objects, palettes and display lists with a MEM1-style address map, PAD/SI (libnx HID), ARAM/ARQ and the AX/MIX/AXFX audio mixer (audout) done, host-tested only; the SDK's MTX library and GX sync next |

Probe findings: [docs/FINDINGS.md](docs/FINDINGS.md). What the decomp has to change:
[docs/DECOMP_REQUESTS.md](docs/DECOMP_REQUESTS.md). Design: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Getting the sources

```sh
git clone --recurse-submodules git@github.com:Thaolia/FZeroGX-nx.git
# or, in an existing clone:
git submodule update --init
```

## Usage

```sh
make test        # host tests: compat intrinsics, OS core, threads and modules, DVD, VI, GX, memory card image and CARD API, launcher, disc tool
make shaders     # deko3d shaders (uam), also built by make nro
make spec-keys LOGS="fzerogx.log"  # TEV and XF keys a run logged: the next NRO build specialises them
make nro         # Switch build: $BUILD_DIR/nx/fzerogx.nro, copy it to sdmc:/switch/
make check       # the decomp submodule is unmodified and at the pinned commit
make probe       # LP64 probe of the decomp (~3 min), then refresh docs/DECOMP_REQUESTS*.md
make compile-game  # every decomp C file compiled with devkitA64 GCC, failures sorted by first error
make link-game     # link-level analysis of those objects: duplicates, undefined references by owner
make game-nro      # the NRO with the game linked in: $BUILD_DIR/nx/fzerogx_game.nro (needs your own disc on the SD)
make abi-check     # declarations that contradict their definition in another file, sorted by AArch64 danger
make trace-nro TRACE_FUNCS="f g"  # the game NRO with calls to f and g logged (with trace_boot on the SD)
make heapcheck-nro                # the game NRO with OSCheckHeap before and after every heap operation
```

Build trees go to `BUILD_DIR` (default `~/build/fzero-gx-port`). Under WSL2 keep them, and a
decomp checkout used for the probe (`FZGX_DECOMP=...`), on the Linux filesystem: on `/mnt/c` the
work is several times slower.

### Preparing the disc

```sh
python3 -I src/tools/fzgx_disc.py info    "F-Zero GX (USA).iso"
python3 -I src/tools/fzgx_disc.py extract "F-Zero GX (USA).iso" ~/fzgx-disc/GFZE01
python3 -I src/tools/fzgx_disc.py convert-le ~/fzgx-disc/GFZE01
```

RVZ, WIA and GCZ images need Dolphin's `DolphinTool` (on `PATH`, or `FZGX_DOLPHINTOOL=/path`).
Copy the result to `sdmc:/switch/fzerogx/disc/GFZE01/`. Supported discs: GFZE01 (reference),
GFZP01, GFZJ01.

An `.iso` or `.gcm` image can also be put straight into `sdmc:/switch/fzerogx/`: the launcher's Disc row lists the
folders and the images, and the Debug options row holds the switches for tracing a fault (off, next run only, or always).
`fzgx_disc.py pack <folder> <image.iso>` builds an image back from an extracted folder.

### Saves

Saves are a Dolphin memory card image, `sdmc:/switch/fzerogx/MemoryCardA.USA.raw` (`.EUR.raw`,
`.JAP.raw` for the other regions). Copy it to Dolphin's `GC` folder, or the other way round, to
move saves between the two.

A single save in `.gci` form (one card file, as Dolphin and card dumpers export it) goes into a card
image with the host tool `make /path/to/build/tools/gci_import` (the BUILD_DIR path of the Makefile):
`gci_import --list card.raw` shows the card, `gci_import --export card.raw NAME out.gci` takes one file out as a `.gci`, `gci_import card.raw save.gci [--replace]` adds the save
(`--replace` overwrites the one of the same name; `--create MBITS` makes a missing card; `--serial HEX16` gives the card the serial number a save was written under: F-ZERO GX judges a save "corrupted" on a card with another one). Work on a copy
of the card and put it back on the SD while the game is not running.

### Controls

![Switch controller to GameCube controller](docs/controls.svg)

Buttons follow their printed labels: A, B, X and Y to the GameCube's A, B, X and Y, ZR and ZL to the R and L triggers, R to Z, plus to START, D-pad to D-pad, left stick to the
main stick, right stick to the C stick. L is unused. Holding minus for 3 seconds quits, in the menus and in the game.

## License

MIT for the code of this repository ([LICENSE](LICENSE)). The game, its code and its data are not
covered; the decomp submodule has its own license.
