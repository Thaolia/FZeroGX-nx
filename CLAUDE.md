# FZeroGX-nx (fzero-gx-port) — operating rules

Native Switch port (libnx + deko3d) of F-Zero GX built from the decomp in
`third_party/fzero-gx-decomp` (submodule, branch `port/portable-types`). Not an emulator port:
`../FZeroGX-Switch` is the separate Dolphin-derived project; never mix the two.
Remote: `git@github.com:Thaolia/FZeroGX-nx.git`. License: MIT.

## Always

- Treat `third_party/fzero-gx-decomp` as read-only (`make check` fails otherwise). When a game
  source is not portable, add an entry to `docs/DECOMP_REQUESTS.md` **and** `.fr.md` (manual
  block) instead of patching it; the fix is made in the decomp repo, where it must keep
  `ninja` → `16 files OK`.
- Never commit game code, game data, disc images, saves or anything copied from `orig/` or
  `build/` of the decomp. Assets are loaded at run time from the user's own disc. In
  `DECOMP_REQUESTS`, cite `path:line` and at most a one-line excerpt.
- Never copy Dolphin source (GPL) into this MIT repository; DolphinTool is only called as an
  external program. One exception, owner decision 2026-12-05: the Gekko `frsqrte` estimate table
  (decomp `include/fzgx_ppcfp.h`, `fzgx_frsqrte`) is admitted, and only that: `__frsqrte` calls it.
  Nothing else from Dolphin.
- After a decomp update: `make probe`, then refresh `docs/FINDINGS{,.fr}.md` and add
  `docs/probe_<head>.md` in the same session; quote the decomp HEAD with every number.
- Graphics target is deko3d (owner decision, 2026-11-28); no OpenGL backend. Follow
  `.claude/rules/switch-homebrew.md` for libnx/deko3d/Ryujinx rules.
- Defaults decided by the owner: 16:9 output, 60 Hz, saves in Dolphin's `.raw` card format,
  a launcher menu before the game. Floating point (2026-12-07): `-ffp-contract` stays at GCC's default
  (`fast`); real-GameCube ghosts and replays are not a goal, and the owner does not want the question asked again.
  Disc data byte order (2026-12-01): the game code reads disc
  files big-endian (`include/fzgx_endian.h` in the decomp, asked through `DECOMP_REQUESTS`); the
  port does not convert asset files (`convert-le` only for a format a profile shows to be costly).
- Build trees and probe checkouts on ext4 (`BUILD_DIR`, `FZGX_DECOMP`), not `/mnt/c`.
- Run `make test` before declaring a change to `src/platform`, `src/compat` or `src/tools` done.
- Every decomp translation unit is compiled with `-include src/compat/mwcc_intrinsics.h` and
  `-Werror=implicit-function-declaration`: an implicit `int` truncates pointers on LP64. A new
  intrinsic gets the exact prototype the decomp declares locally, and a model test in
  `tests/test_compat.c`.

## Language

- Code, comments, logs, launcher UI and commit messages: English.
- Main docs exist in English and French with the same sections, updated in the same commit:
  `README`, `docs/ARCHITECTURE`, `docs/FINDINGS`, `docs/DECOMP_REQUESTS` (`X.md` + `X.fr.md`).
  English only: this file, `.claude/rules/*`, `docs/probe_<head>.md`.

## Layout

`src/` platform layer, launcher and tools, `tests/` host tests, `docs/` findings and design
(start with `docs/ARCHITECTURE.md`), `third_party/` decomp submodule, build output outside the
tree (`BUILD_DIR`) or in `build/` (gitignored).
