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
- **Disc formats.** Extracted folders and `.iso` / `.gcm` images; RVZ, WIA and GCZ through the disc tool. Each NRO runs the disc of one
  region, the one its game code is built from: there is a USA NRO (GFZE01) and a PAL one (GFZP01). The PAL version has run races and a
  Grand Prix on a console and is far less tested; GFZJ01 was not tried. The launcher marks a disc the NRO cannot run
  ("not for this NRO"), greys Start for it and says which NRO it needs.

### Performance

The race holds **60 frames a second at EFB scale 1 with the system's stock clocks** (no overclock), on every circuit the
owner has played: the game gets its 60 ticks a second and the picture is drawn at the same rate. EFB scale 1 is the
launcher's default, with the 4:3 stretch aspect and frame skip on auto (it only skips drawing when the console falls behind).
EFB scale 2 draws four times the pixels and is slower: 35 to 47 fps in the busiest stretches of a race. A few screens are
still below 60: the loading screens, and the Machine Settings screen with its grid of 1,500 draws a frame (about 50 fps).

Probe findings: [docs/FINDINGS.md](docs/FINDINGS.md). What the decomp has to change:
[docs/DECOMP_REQUESTS.md](docs/DECOMP_REQUESTS.md). Design: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Releases

The [Releases](https://github.com/Thaolia/FZeroGX-nx/releases) page is filled by GitHub Actions (`.github/workflows/release.yml`,
started by hand) from the released commit and its pinned decomp. A release has one zip per disc region:

| Disc | Archive | NRO on the SD card |
|---|---|---|
| USA (GFZE01) | `FZeroGX-nx_<tag>_usa.zip` | `switch/fzerogx/fzerogx.nro` |
| Europe (GFZP01) | `FZeroGX-nx_<tag>_pal.zip` | `switch/fzerogx_pal/fzerogx.nro` |

Each zip holds the SD card tree, the disc tool `tools/fzgx_disc.py` and the instructions, `README.txt` in English and `LISEZMOI.txt`
in French: copy its `switch` folder to the root of the SD card, add your own disc as described in
[Preparing the disc](#preparing-the-disc) (an `.iso` or `.gcm` image in `sdmc:/switch/fzerogx/` is enough), and start it in
application mode (hold R while launching a game). The two versions live side by side: both read their disc, settings and log in
`sdmc:/switch/fzerogx/` (create that folder if you install the PAL one alone), and each keeps its own memory card
(`MemoryCardA.USA.raw`, `MemoryCardA.EUR.raw`). The chosen disc is one setting for both, so pick it again when you switch.
A release contains no game data. A prerelease has not been run on a console yet.

## Getting the sources

```sh
git clone --recurse-submodules git@github.com:Thaolia/FZeroGX-nx.git
# or, in an existing clone:
git submodule update --init
```

Besides devkitPro (devkitA64, libnx, deko3d, uam), the Switch build needs `meson`, `ninja`, `bison`, `flex` and Python's `mako` module on the PC (and `PyYAML` for the PAL build):
it compiles the shader compiler `uam` (`third_party/uam`) for the console as well, so that the launcher can compile shaders there.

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

### Shaders found while playing

The NRO carries one compiled shader for every drawing state known when it was built. A state it does not know is drawn by a slower, general
shader (the picture is the same), and the game notes it in `sdmc:/switch/fzerogx/shaders/`. The launcher's Shaders row then says how many are
waiting: A compiles them on the console (from 2 to 35 seconds each, hold B to stop after the current one) and the game uses them from its next
start. Nothing has to be sent to anyone, and no PC is needed. Run on the console: ten shaders compiled in 1.4 to 5.6 seconds each.

### Preparing the disc

```sh
python3 -I src/tools/fzgx_disc.py info    "F-Zero GX (USA).iso"
python3 -I src/tools/fzgx_disc.py extract "F-Zero GX (USA).iso" ~/fzgx-disc/GFZE01
python3 -I src/tools/fzgx_disc.py convert-le ~/fzgx-disc/GFZE01
```

RVZ, WIA and GCZ images need Dolphin's `DolphinTool` (on `PATH`, or `FZGX_DOLPHINTOOL=/path`).
Copy the result to `sdmc:/switch/fzerogx/disc/GFZE01/`. Supported disc: GFZE01 (USA), and GFZP01 with the PAL NRO below
(experimental); GFZJ01 was not tried.

An `.iso` or `.gcm` image can also be put straight into `sdmc:/switch/fzerogx/`: the launcher's Disc row lists the
folders and the images, and the Debug options row holds the switches for tracing a fault (off, next run only, or always).
`fzgx_disc.py pack <folder> <image.iso>` builds an image back from an extracted folder.

A PAL NRO can sit beside the USA one: `make game-nro FZGX_VERSION=GFZP01 BUILD_DIR=<its own directory>
USA_GAME=<the game directory of a GFZE01 build>` builds it; copy `fzerogx_game.nro` to `sdmc:/switch/fzerogx_pal/fzerogx.nro`.
Its icon and title say PAL. Every NRO reads the discs of `sdmc:/switch/fzerogx/` first, then those of its own folder, and keeps
its settings, saves, logs and shaders in `sdmc:/switch/fzerogx/` (the two NROs share `config.ini` and the log file).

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
main stick, right stick to the C stick. L is unused, except by the CPU pilot below. Holding minus for 3 seconds quits, in the menus and in the game.

**CPU pilot** (Debug options, off by default): during a race, L gives your machine to the game's computer driver, and L again gives it back, each player with their own controller; the choice lasts one race. `CPU PILOT` shows in the top left corner while the computer drives. It drives at the game's hardest level (Master, Very Hard in the story mode); the opponents keep the level you chose. The game counts the race as yours: a record, a ghost or an unlock made by the computer goes to your memory card, over your own. Copy the card file first if you care about your times. Not available in the deterministic mode.

Two to four players: the launcher's Controllers row shows what each player holds and opens the console's own Controller screen, where each player gets a Pro Controller or a
pair of Joy-Cons (a Joy-Con on its own is not accepted). Run on the console with two players (a pair of Joy-Cons and a Pro Controller). In handheld mode, detach the Joy-Cons first: the console's screen assigns detached controllers.

## Network

Two players, one on each machine, over a local network. This is experimental. The launcher's **Online** row is Off, Host or Join.

1. Both sides need the very same NRO file (take it from the same release zip: a rebuild is refused), the same disc (game ID and
   revision) and, if one of them has an `auto_input` script, the same file on both.
2. On the first console choose **Online: Host**, then **Start game**: the screen shows its address.
3. On the second choose **Online: Join**, press A to type that address (for example `192.168.0.10`), then **Start game**.
4. The host is player 1 and the guest player 2. Choose VS. BATTLE in the game's menu. Each screen shows its own player on the whole
   screen; `online_one_view = 0` in the host's `config.ini` gives both the game's split screen instead.

For the length of the session the guest plays with the host's memory card, refresh rate, Wide Screen option and audio setting; its own
card is not touched. Nothing is saved on either side, and the CPU pilot is off. The pads cross the network with a delay of 2 ticks
(`online_delay`, 1 to 10, in the host's `config.ini`), and the faster machine waits for the slower one. If the other side leaves, the
game goes on alone. The host listens on UDP port 41990.

Tried with the USA disc only, on 2026-12-24: a Switch hosting and Ryujinx 1.4.0 joining on the same network. A scripted race showed no
difference between the two. A game played by hand ran at full speed, but 14 of its 11,590 memory checksums differed between the two
machines: the racers' state was the same at every tick, and the cause has not been found. Not tried: two consoles, the PAL version,
play over the Internet.

Two players who are not on the same network can both join a **gateway** instead: `src/tools/gateway.py` (Python 3, standard library
only) plays the host for them. Run it on a machine both can reach, its UDP port open, with a memory card image to play with:

```sh
python3 src/tools/gateway.py --card MemoryCardA.USA.raw
```

On both consoles choose **Online: Join** and type its address; the first to arrive is player 1. Options: `--port` (41990), `--delay`
(4 ticks, one per frame of the game, 1 to 10), `--split` (split screen), `--hz`, `--no-wide`, `--no-audio`, `--out`, `--plain`. It records each session in
`gateway-sessions/`: the controllers of both players at every tick (`inputs.csv`), both checksum files (`net_sum_p1.bin`,
`net_sum_p2.bin`) and the ticks that differ (`differ.csv`). It has no password: whoever reaches its port and speaks its protocol
while a place is free receives the card. The second console must have the same NRO, disc and script as the first. An NRO from before
the gateway does not speak the same protocol and is refused.

In a terminal the gateway shows four views, chosen with 1 to 4 or Tab: **Status** (the address to type, each console, the
session), **Pads** (both controllers, live), **Sync** (checksums compared and differing) and **Log**. q stops it (twice while a
session runs). `--plain` prints the log only, as does a redirected output. On Windows the views need
`python -m pip install windows-curses`.

Run through the gateway on 2026-12-27: a Switch (player 1) and Ryujinx 1.4.0 (player 2) on the same network as the PC running it,
one player per screen. No checksum differed over the 7,116 ticks both have, in a race quit before the finish, the second player
hardly playing. Not tried: two consoles, play over the Internet, the PAL version.

## License

MIT for the code of this repository ([LICENSE](LICENSE)). The game, its code and its data are not
covered; the decomp submodule has its own license. The launcher's text is drawn with bitmaps rendered from the Lato font (SIL Open Font
License 1.1, [assets/fonts/LICENSE-Lato.txt](assets/fonts/LICENSE-Lato.txt)). The NRO links devkitPro's shader compiler `uam` (zlib licence) and the
Mesa sources it imports (MIT): their notices are `third_party/uam/LICENSE`, copied into the NRO as `romfs:/licenses/uam.txt`.
