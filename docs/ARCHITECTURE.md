> Version française : [ARCHITECTURE.fr.md](ARCHITECTURE.fr.md)

# Architecture

FZeroGX-nx compiles the C of [fzero-gx-decomp](https://github.com/Thaolia/fzero-gx-decomp)
(branch `port/portable-types`) for the Switch (AArch64, libnx) and replaces the GameCube SDK
underneath it with a platform layer. No emulator is involved. The repository holds no game code
and no game data: the decomp is a git submodule, and assets come from the user's own disc.

## Repository layout

| Path | Contents |
|---|---|
| `third_party/fzero-gx-decomp/` | decomp submodule, pinned commit, **read only** |
| `src/platform/card/` | memory card: Dolphin-compatible `.raw` image (`gcmc.c`) |
| `src/tools/fzgx_disc.py` | PC tool: disc image → file tree, little-endian conversion |
| `src/tools/check_third_party.sh` | fails if the submodule is modified or not at the pinned commit |
| `src/probe_build.py` | LP64 probe of the decomp, writes `docs/DECOMP_REQUESTS*.md` |
| `tests/` | host tests (`make test`) |
| `docs/` | findings, requests to the decomp, this file |

Planned, in this order: `src/launcher/` (step 2), `src/compat/` (MWCC intrinsics, C for asm
blocks), `src/platform/{os,dvd,vi,gx,pad,ax}` (step 4).

## The decomp is read only

The port never edits `third_party/fzero-gx-decomp`. When a game source does not build or behave
for LP64, the problem is written to `docs/DECOMP_REQUESTS.md` (and its French twin) and fixed in
the decomp repository, where the matching build must still print `16 files OK`.
`make check` runs `check_third_party.sh` before any build.

`docs/DECOMP_REQUESTS.md` has three marked blocks: `manual` (written by hand, kept as is),
`auto` (rewritten by `python3 src/probe_build.py --requests` from the last probe: AArch64 errors
the PPC32 run does not have, and pointer/integer cast warnings), and `fixed` (entries that left
the automatic list, with the decomp HEAD at which they disappeared). Regeneration is
deterministic: running it twice gives the same bytes.

## Run-time data flow

```
user's disc (ISO/GCM/RVZ) --fzgx_disc.py extract--> sdmc:/switch/fzerogx/disc/<GAMEID>/{sys,files}
                          --fzgx_disc.py convert-le--> .../le/** + le/manifest.json
launcher (NRO) --picks a disc, writes config.ini--> game (same process)
game DVD calls --> platform/dvd: le/ copy if the manifest lists the file, else files/ (swapped at load)
game CARD calls --> platform/card --> sdmc:/switch/fzerogx/MemoryCardA.<USA|EUR|JAP>.raw
```

## Memory card (`src/platform/card/gcmc.c`)

The save file is the raw card image Dolphin uses (`MemoryCardA.USA.raw`): it can be copied
between the Switch and Dolphin in both directions.

- 8 KiB blocks. Block 0: header (serial, format time, size in Mbit, encoding; checksum at
  0x1FC). Blocks 1-2: two directory copies (127 entries of 0x40 bytes; update counter at 0x1FFA,
  checksum at 0x1FFC). Blocks 3-4: two BAT copies (checksum at 0, counter at 4, free blocks at 6,
  last allocated at 8, one u16 per block from 0xA: 0 free, 0xFFFF end of file, else next block).
  Data from block 5.
- Checksum: sum of the big-endian 16-bit words, and sum of their complements; a result of
  0xFFFF is stored as 0.
- Of each pair, the valid copy with the higher counter (signed 16-bit difference, so the counter
  may wrap) is current. A change copies the current one into the other block, increments the
  counter and seals it, as the SDK does. A broken copy is rebuilt from the good one on load;
  `gcmc_repair` frees blocks no file owns. A cross-linked or broken chain is refused.
- Allocation starts after the last allocated block and wraps, as the SDK does.
- Saving writes `<card>.new`, removes the old file, then renames (Horizon's FS cannot rename onto
  an existing file); loading falls back to `<card>.new` if the card is missing.
- Default size: 251 blocks (16 Mbit). Encoding: 0 (ANSI) for USA/EUR, 1 (Shift-JIS) for JAP.
- Written from the public description of the format, not from Dolphin's code (GPL), so that the
  port stays MIT.

Still to write: the SDK API the game calls (`CARDMountAsync`, `CARDOpen`, `CARDCreateAsync`,
`CARDReadAsync`, `CARDWriteAsync`, `CARDGetStatus`/`CARDSetStatusAsync`, `CARDDeleteAsync`,
`CARDFastDeleteAsync`, `CARDRenameAsync`, `CARDCheck`, `CARDFreeBlocks`, `CARDGetSerialNo`,
`CARDProbeEx`, `CARDGetResultCode`, `CARDUnmount`, `CARDFormatAsync`; the list comes from the
calls in `src/rel`). Async calls complete on the next poll or frame, never inside the call, since
the game may still be setting up its state when the call returns.

## Disc tool (`src/tools/fzgx_disc.py`)

- `info` / `extract` read ISO and GCM directly. RVZ, WIA and GCZ go through `DolphinTool convert`
  (an external program, found on `PATH` or through `FZGX_DOLPHINTOOL`; never linked or copied).
- The image is untrusted: magic `0xC2339F3D`, every offset and size against the image size, FST
  nesting, and file names (`..`, separators, empty names refused) are checked before use.
- `extract` writes `sys/{boot.bin,bi2.bin,apploader.img,main.dol,fst.bin}`, `files/**`, and
  `disc.json` (game ID, region, SHA-1 of every file).
- `convert-le` runs the converters registered in the tool (one per asset format, added as the
  platform layer meets each format) into `le/`, with `le/manifest.json`. None are registered yet.

## Display and timing

- Output 1280×720, deko3d swapchain with `presentInterval = 1`: 60 Hz by default. A PAL disc runs
  in its 60 Hz mode (EURGB60) unless the user picks 50 Hz in the launcher.
- 16:9 by default: perspective projections get `m[0][0] *= 0.75` ((4/3)/(16/9)); orthographic
  projections (HUD, menus) stay 4:3 and centred. A launcher option restores 4:3.

## Switch rules this code follows

From `.claude/rules/switch-homebrew.md`: build trees on ext4 (`BUILD_DIR`), `-fsigned-char`,
`armGetSystemTick` only (never `cntvct_el0`), application mode required, one process-wide log
writer plus `svcOutputDebugString`, deko3d suballocation from a few large memory blocks, two
frames in flight, fences with timeouts, scissor always set, RGBA8 instead of RGB565/RGB5A1 render
targets, uam run under `setarch -R` with its control words rewritten before use.
