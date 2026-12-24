# FZeroGX-nx (fzero-gx-port) — operating rules

Native Switch port (libnx + deko3d) of F-Zero GX built from the decomp in
`third_party/fzero-gx-decomp` (submodule, branch `port/portable-types`). Not an emulator port:
`../FZeroGX-Switch` is the separate Dolphin-derived project; never mix the two.
Remote: `git@github.com:Thaolia/FZeroGX-nx.git`. License: MIT.

## Core Principles

- Ryujinx proves boot, rendering and logs here, never pads, timing or memory; console results follow `~/.claude/rules/device-run-verification.md`.
- Quote the decomp HEAD (short hash) with every number: probe, abi-check, link analysis.
- Fix a bug at the layer that owns it: the port's platform code here, the decomp through `DECOMP_REQUESTS`, never a patch in the submodule.

## Always

- Treat `third_party/fzero-gx-decomp` as read-only (`make check` fails otherwise). When a game
  source is not portable, add an entry to `docs/DECOMP_REQUESTS.md` **and** `.fr.md` (manual
  block) instead of patching it; the fix is made in the decomp repo, where it must keep
  `ninja` → `16 files OK`.
- Never commit game code, game data, disc images, saves or anything copied from `orig/` or
  `build/` of the decomp. Assets are loaded at run time from the user's own disc. In
  `DECOMP_REQUESTS`, cite `path:line` and at most a one-line excerpt. GitHub releases (owner decision 2026-12-18) publish the
  game NROs (USA, and PAL since 2026-12-24 at the owner's request) built by `.github/workflows/release.yml` (started by hand: Actions > Release), one zip per region with `docs/release/{README,LISEZMOI}.txt` (`src/tools/package_release.sh`): compiled code as a release asset, never game data, never in a commit; change both texts together. One exception, owner decision 2026-12-12: the shader key
  lists `assets/shader_keys/{tev,xf}_keys.txt` (render state words) are committed; merge new keys into them with `make spec-keys`.
- Never copy Dolphin source (GPL) into this MIT repository; DolphinTool is only called as an
  external program. One exception, owner decision 2026-12-05: the Gekko `frsqrte` estimate table
  (decomp `include/fzgx_ppcfp.h`, `fzgx_frsqrte`) is admitted, and only that: `__frsqrte` calls it.
  Nothing else from Dolphin.
- After a decomp update: `make probe`, then refresh `docs/FINDINGS{,.fr}.md` and add
  `docs/reports/probe_<head>.md` in the same session; quote the decomp HEAD with every number.
- Graphics target is deko3d (owner decision, 2026-11-28); no OpenGL backend. Follow
  `.claude/rules/switch-homebrew.md` for libnx/deko3d/Ryujinx rules.
- Defaults decided by the owner: 4:3 stretch, EFB scale 1 and frame skip auto (2026-12-12, replacing 16:9, scale 2 and off), 60 Hz, saves in Dolphin's `.raw` card format,
  a launcher menu before the game. Floating point (2026-12-07): `-ffp-contract` stays at GCC's default
  (`fast`); real-GameCube ghosts and replays are not a goal, and the owner does not want the question asked again.
  Disc data byte order (2026-12-01): the game code reads disc
  files big-endian (`include/fzgx_endian.h` in the decomp, asked through `DECOMP_REQUESTS`); the
  port does not convert asset files (`convert-le` only for a format a profile shows to be costly).
- Build trees and probe checkouts on ext4 (`BUILD_DIR`, `FZGX_DECOMP`), not `/mnt/c`.
- Run `make test` before declaring a change to `src/platform`, `src/compat` or `src/tools` done.

## Routing & Delegation

- A game source that is not portable, or a game bug the port cannot fix: `DECOMP_REQUESTS{,.fr}` entry first,
  then a message to the peer session `port-decomp-requests-lp64` (`SendMessage`); the decomp is changed there only.
- "The decomp is updated": run the `decomp-update` skill (`.claude/skills/decomp-update`), then the follow-up in Operational Protocols.
- A diagnostic `.patch` from the peer: apply it in a scratch worktree, one Ryujinx run at a time, never in the submodule.
- A console symptom: fetch `fzerogx.log` from the console, read its first line (build stamp) before anything else, then the lines the symptom names.
- Ryujinx: one run per decomp round (up to three only for an unknown bug), killed after 10 minutes of wall-clock.

## Operational Protocols

### Decomp round follow-up (after the skill)
1. `FINDINGS`, `ARCHITECTURE`, `DECOMP_REQUESTS` in English and French, `docs/reports/{probe,probe_compat,link,abi}_<head>.md`; no `/home` path in any of them.
2. `git add third_party/fzero-gx-decomp`, then `make test` and `make check`.
3. Commit (no Claude co-author line) and push; relink with `make game-nro LTO=1 FZGX_DECOMP=$BUILD_DIR/decomp BUILD_DIR=$BUILD_DIR`
   so the NRO's stamp is the pushed commit; copy the NRO to `build/handoff/fzerogx.nro`.

### Console run
1. List `/switch/fzerogx/` on the console and read `fzerogx.log` twice, a few seconds apart; if its size or time moves, the game runs: do not overwrite the NRO.
2. Put `fzerogx.nro.new`, remove the old file, rename; read it back and compare its md5 with `build/handoff/fzerogx.nro`.
3. Touch only the NRO and the logs, never the memory card or `disc/`. Credentials come from the owner in the conversation; never write them to a file in the tree.
4. Keep each fetched log under `$BUILD_DIR/logs/`; resolve a crash with the ELF of the exact build named on the log's first line. Copy the ELF of every NRO you deposit to `$BUILD_DIR/elf/<commit>.elf` first: the next link overwrites it.
5. If the console does not answer, say so and point the owner to `build/handoff/fzerogx.nro`; do not retry in a loop.

## Coding Standards

- Every decomp translation unit is compiled with `-include src/compat/mwcc_intrinsics.h` and
  `-Werror=implicit-function-declaration`: an implicit `int` truncates pointers on LP64. A new
  intrinsic gets the exact prototype the decomp declares locally, and a model test in
  `tests/test_compat.c`.
- AArch64 does not extend `s16`/`u16` arguments: a platform function the decomp calls with such a parameter casts it on entry (`(s16)value`), as `src/platform/ax/mix.c` does.
- Code, comments, logs, launcher UI and commit messages: English.
- Main docs exist in English and French with the same sections, updated in the same commit:
  `README`, `docs/ARCHITECTURE`, `docs/FINDINGS`, `docs/DECOMP_REQUESTS` (`X.md` + `X.fr.md`).
  English only: this file, `.claude/rules/*`, `docs/reports/*_<head>.md`.

## Quality Gates

- `make test` green for any change in `src/platform`, `src/compat`, `src/tools`; `make check` clean (`check_third_party: <head> clean`).
- Heading counts equal between each `X.md` and `X.fr.md`: `diff <(grep -c '^#' docs/X.md) <(grep -c '^#' docs/X.fr.md)` prints nothing.
- `grep -l /home docs/reports/*_<head>.md` prints nothing.
- `strings <nro> | grep` finds the new log string before the NRO is handed over; the deposited NRO's md5 matches the handoff copy.

## Self-Improvement

- A lasting hardware lesson goes to `.claude/rules/switch-homebrew.md` (Ryujinx/console behaviour, deko3d, libnx), then to the skill's catalogue with `/optimize-claude-md scan`.
- A decision the owner makes ("do not ask again") goes to the auto-memory and, if it binds the code, to `## Always` with its date.
- Re-run `/optimize-claude-md` after a change to this file's sections; keep it free of `@imports` and of inventories.
- Personal preferences go to `CLAUDE.local.md`; add it to `.gitignore` before creating it, and do not copy its content here.

## File References

| Question | Document |
|----------|----------|
| How the port is built, what each platform file does, round-by-round results | `docs/ARCHITECTURE.md` (`.fr.md`) |
| What the decomp's last probe, abi-check and link analysis measured | `docs/FINDINGS.md` (`.fr.md`), `docs/reports/{probe,abi,link}_<head>.md` |
| What must change in the decomp, with its status | `docs/DECOMP_REQUESTS.md` (`.fr.md`) |
| libnx, deko3d, Ryujinx behaviour | `.claude/rules/switch-homebrew.md` |
| A decomp update round | `.claude/skills/decomp-update/SKILL.md` |
| Layout of `src/`, `tests/`, `docs/`, `third_party/` (build output goes outside the tree, in `BUILD_DIR`, or in the gitignored `build/`) | the file table of `docs/ARCHITECTURE.md` |
| How to get the sources and run the port | `README.md` (`.fr.md`) |
