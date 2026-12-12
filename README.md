> Version française : [README.fr.md](README.fr.md)

# FZeroGX-nx

![The port running on a Switch: the home menu, the launcher, the Nintendo and Sega logos, the title screen and the mode selection](assets/demo.gif)

Native Nintendo Switch port (libnx, deko3d) of F-Zero GX, built from the
[fzero-gx-decomp](https://github.com/Thaolia/fzero-gx-decomp) decompilation (branch
`port/portable-types`). No emulator is involved: the decompiled game C is compiled for AArch64
on top of a replacement platform layer.

This repository contains no game code and no game data. The decomp is a git submodule in
`third_party/`, used read only. Game assets come only from the user's own disc.

## Status

The port runs F-Zero GX on a retail Nintendo Switch, from the user's own disc, with the game's own code compiled for
AArch64. Everything below was seen on a console run by the owner (Ryujinx 1.1.1375 only proves boot, rendering and logs).

### What works

- **Launcher.** A deko3d menu before the game, drawn as a real interface (a card for the disc, one for the memory card, one for the
  players, a list of settings whose highlight slides): disc (an extracted folder, or an `.iso` / `.gcm` image), aspect (16:9, 4:3,
  4:3 stretch), 60 or 50 Hz, the memory card (creation, size), EFB scale, the FPS counter, audio, clocks, frame skip and the
  debug options. It launches the game and takes the console back when the game quits; holding minus for 3 seconds quits.
- **The game, from the logo to the finish line.** Boot, title screen, main menu, Grand Prix, Practice, the garage with the
  machine settings and the custom machine editor, the pilot and circuit selections, the loading screens, the races
  (circuits played on the console include Mute City, Green Plant, Dragon Slope and Big Blue), the
  results. Files are read from the disc at run time; nothing of the game is stored in this repository.
- **Picture.** The GX pipeline runs on deko3d: the TEV and vertex ubershaders (specialised from the keys a run logs),
  fog, lines and points, indirect texturing, bump mapping, texture copies and depth copies. 16:9 widens the perspective
  to the whole screen; 4:3 centres the picture; 4:3 stretch stretches it and makes the game read its own Wide Screen
  option as on, so the game draws its wide layout.
- **Sound.** The game's AX mixer (voices, effects, the AXFX reverbs) plays through the console's audio output.
- **Controls.** The GameCube pad on the Switch's controllers (see Controls below), the sticks, the triggers, rumble.
- **Saves.** A Dolphin `.raw` memory card image on the SD card: the game reads and writes its saves (records, options,
  custom machines) and the same file moves between Dolphin and the console.
- **Disc formats.** Extracted folders and `.iso` / `.gcm` images; RVZ, WIA and GCZ through the disc tool. GFZE01 is the
  reference disc; GFZP01 and GFZJ01 are supported.

### Performance

The race holds **60 frames a second at EFB scale 1 with the system's stock clocks** (no overclock), on every circuit the
owner has played: the game gets its 60 ticks a second and the picture is drawn at the same rate (console run of build
`a0ca2a3` on decomp `3dd44ca44`). EFB scale 2, which the launcher selects by default, draws four times the pixels and is
slower; the overclock and frame skip options are off by default and no longer needed. A few screens are still below 60:
the loading screens, and the Machine Settings screen with its grid of 1,500 draws a frame (about 50 fps).

### Known issues

- Machine Settings in Practice showed the grid of machines and no big model: the port took a stale screen snapshot for the model's image (M-153, fixed in
  the port and confirmed on the console on 2026-12-10, see [docs/DECOMP_REQUESTS.md](docs/DECOMP_REQUESTS.md)); the same screen in Time Attack has not been run again.
- Saving a ghost in Time Attack works on the console since decomp `5e648b9c5` (M-154, a wrong handler table; log of 2026-12-10); saving a replay works too.
- Machine Settings opened from the Grand Prix ends the game on a GPU fault (`GPU queue in error state`, `ABORT 0x367`, seen on 2026-12-10 (Grand Prix Machine Settings, frame 11123, 1,507 draws recorded) and on 2026-12-11 (the pilot and machine selection, frame 957, 1,505 draws recorded), and five times more on 2026-12-11 (frames 808, 957, 1147, 1487 and 2499, 1,500 to 1,519 draws), 0.3 to 6 s after the screen's first frame, so intermittent; the GPU profile option was on for two of the six faults, not for the other four; the builds of 2026-12-11 from `9017a5f-dirty` on fault in 5 runs of 7, the earlier builds in 1 run of 13 (see ARCHITECTURE); not the vertex-format reuse (it faulted with that off); a run with every state on the ubershader (3 fps) did not fault in about 120 frames of the screen, which is too few to say; with the decode on the game thread (`sync_decode`) two runs drew 2,557 frames of the screen without a fault where the decode thread's runs fault about once in 470 (about 0.5 % to see none by chance), and the official build `7106e1b` with no option faulted at frame 1421; the display lists of more than 16 KB, which the decoder reads when it reaches them, were the candidate: the detector of lists rewritten before they are read compared 1,126 of them in a run that faulted and none had changed, and they only occur while the screen loads, none in the 12 s before the fault; a run with every list copied at its call (`dl_copy_all`) stayed clean for 3,232 frames in two visits and the next run with it faulted at frame 1172, 4 s into its first visit, so the lists are out; the async decode with frame skip `half` (the decode thread as busy as before, the renderer drawing one frame in two) did 5 visits and 4,924 drawn frames without a fault: all 8 faulting runs drew the screen at 50 to 60 fps and none of the 4 runs at 38 fps or less did (`sync_decode`, `uber_only`, `half`; 1.5 % by chance), so the fault needs the renderer to draw at full rate, not the decode thread; the diag v17, which no longer writes a descriptor again when its bytes are unchanged, did 5 visits and 5,746 frames at 45 to 60 fps without a fault, and so did 6 visits and 6,351 frames with `desc_rewrite` (which writes the same bytes again through a copy, not the old in-place initialisation, so it is not the old behaviour: the same binary, the diag v18, with the old in-place initialisation put back by the option `desc_inplace`, faulted in 2 visits of 6 (the second one with the heavy screen's signature, 1,519 draws and the 4x128 texture rewritten every frame) and with it off in none of 8, so the new write path, which has 0 faults in 19 visits against 9 in 17 for the in-place initialisation, is the fix: in the tree and the default, supported by the console logs, a single-binary contrast alone being too small to prove it (0.16)); fixed in the tree, not proved to a single-binary test, M-153's entry in [docs/DECOMP_REQUESTS.md](docs/DECOMP_REQUESTS.md)).
- The garage shop crashed in a data abort (M-152): the decomp fixed it (decomp `6412a170a`, pulled), and the fix has not run
  on the console yet.
- A race on circuit st38 aborts (M-144, open).
- The port's own remaining work, with the measurements behind each item, is in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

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

Two to four players: the launcher's Controllers row shows what each player holds and opens the console's own Controller screen, where each player gets a Pro Controller or a
pair of Joy-Cons (a Joy-Con on its own is not accepted). Not run on the console yet.

## License

MIT for the code of this repository ([LICENSE](LICENSE)). The game, its code and its data are not
covered; the decomp submodule has its own license. The launcher's text is drawn with bitmaps rendered from the Lato font (SIL Open Font
License 1.1, [assets/fonts/LICENSE-Lato.txt](assets/fonts/LICENSE-Lato.txt)).
