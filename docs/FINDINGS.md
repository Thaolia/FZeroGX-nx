> Version française : [FINDINGS.fr.md](FINDINGS.fr.md)

# What blocks a native port — probe findings (decomp `871ba8e22`, 2026-11-30)

Raw numbers: [probe_871ba8e22.md](probe_871ba8e22.md), with src/compat:
[probe_compat_871ba8e22.md](probe_compat_871ba8e22.md) (previous runs: [probe_62b2be4de.md](probe_62b2be4de.md),
[probe_e0b5ac7bf.md](probe_e0b5ac7bf.md),
[probe_200ed9bb9.md](probe_200ed9bb9.md),
[probe_d23526cd5.md](probe_d23526cd5.md),
[probe_cfd21e501.md](probe_cfd21e501.md),
[probe_4f39d395e.md](probe_4f39d395e.md),
[probe_2282402c0.md](probe_2282402c0.md),
[probe_5515fbcce.md](probe_5515fbcce.md),
[probe_cc36288dc.md](probe_cc36288dc.md),
[probe_3b7f98a9a.md](probe_3b7f98a9a.md),
[probe_02a6d0302.md](probe_02a6d0302.md),
[probe_29f94a5a2.md](probe_29f94a5a2.md),
[probe_f7b3333.md](probe_f7b3333.md), [probe_143202a.md](probe_143202a.md)).
Link-level analysis: [link_871ba8e22.md](link_871ba8e22.md) (previous: [link_62b2be4de.md](link_62b2be4de.md),
[link_e0b5ac7bf.md](link_e0b5ac7bf.md)).
Per-file requests to the decomp: [DECOMP_REQUESTS.md](DECOMP_REQUESTS.md).
Regenerate with `make probe` (or `python3 src/probe_build.py` then `--requests`).

## Method and limits

- Every C file the matching build compiles (3,898: unit sources, data units and the 158 TU files;
  asm units and the `PORT_REPLACED` sources excluded) is passed to
  `clang -fsyntax-only -std=gnu11 -ffreestanding -nostdinc` with the decomp's include paths and defines, for `powerpc-none-eabi` (ILP32 big-endian, the
  GameCube's data model) and `aarch64-none-elf` (LP64 little-endian, the Switch).
- The difference between the two targets is what the change of data model alone breaks; the
  errors common to both are CodeWarrior dialect and source-consistency issues.
- `tu_split` files are compiled whole although the matching build still compiles them as several
  generated units: their errors measure the distance to R1 (one TU = one unit).
- Syntax-only: inline-asm mnemonics, endianness and link-level problems are not seen. Endianness
  surfaces only at run time, when data from the disc is read.
- Since `f7b3333` the probe classifies `cast to 'T *' from smaller integer type` as `ptr_int_cast`
  (it was `other`): the 143202a cast counts are not comparable.
- Since this run (`e0b5ac7bf`, second probe) clang also reports incompatible pointer types
  (`-Wincompatible-pointer-types`), and the probe classifies as `ptr_width` those whose two types,
  arrays and functions decayed, differ only by `long` against `int`. PPC32 reports the same
  messages, but there both widths are 32 bits: only the AArch64 sites are requests.
- `make compile-game` (`src/tools/compile_game.py`) compiles every one of these files to an object
  with devkitA64 GCC and the port's flags, which sees what clang only warns about. `make
  link-game` (`src/tools/link_game.py`) reads those objects' global symbols, links every module
  into one executable as the port does, and attributes each undefined reference through the
  decomp's `units.json`, `symbols.txt` and `ldscript.tpl`.

## Findings

1. **The portable types work.** On `port/portable-types`, `u32`/`s32` are `int` outside MWCC and
   addresses go in `uptr`/`sptr`. The 15 `CHECK_SIZE`/`CHECK_OFFSET` failures and 51 negative-size
   assertions that were AArch64-only at `143202a` are gone, and so is the last one
   (`strtold.c`, fixed in `bb97a147a`).
2. **AArch64-only errors: none.** Both targets now report the same errors. The last 21 were
   file-scope tables initialised with `(u32)&symbol` (request M-002, fixed in `4939c80ae`; 22 at
   `29f94a5a2`).
3. **Integer-to-pointer casts: 16 again** (none at `e0b5ac7bf`). `c1b08c4b8` gave several pointers
   `u32 *` where the words they walk hold addresses the code casts back to pointers (`driver.c`,
   `bg_common.c`, `bg_for.c`, `screen_effect_b.c`, `mpv_cdec.c`...): request M-019. Before that,
   the last 27 AArch64 warnings were all in
   `src/dol/os/OSLink.c`, which the port replaces (`src/platform/os/os_module.c`); the probe no
   longer compiles the sources listed in `PORT_REPLACED` (`src/probe_build.py`) (27 at `200ed9bb9`
   before that exclusion, 110 at `d23526cd5`, 237 at `cfd21e501`,
   343 at `4f39d395e` and `2282402c0`, 453 at `5515fbcce`,
   587 at `cc36288dc`,
   841 at `3b7f98a9a`,
   881 at `02a6d0302`, 985 at `29f94a5a2`, 1,467 at `f7b3333`: the decomp kept re-running its `tools/portable/` codemods). They were mostly `(T *)u32_value`, an
   integer holding an address not yet retyped `uptr`, each a pointer truncated at run time.
4. **Errors common to both targets: 972 distinct sites** (973 at `e0b5ac7bf`, 979 at `200ed9bb9` with `OSLink.c`, 980 at `cfd21e501`, 984 at `4f39d395e`, 990 at `2282402c0`, 984 at `cc36288dc`, 1,001 at
   `02a6d0302`, 11,270 at
   `143202a`). TU
   collapse has removed most of them: `conflicting_decl` went from 6,502 diagnostics in 58 files to
   87 in 22 (99 in 27 during the M-012 regression, fixed), `other` from 5,127 in 200 files to 594 in 97. What is left: undeclared identifiers
   (155), parse errors (100 + 83), lvalue casts (67), `static` after a non-static declaration (35).
5. **Inline assembly: 306 errors in 26 files**; 152 asm blocks in 27 source files, plus the asm
   units the probe does not compile. Each needs a C version, or a platform-layer replacement for
   SDK code.
6. **Platform constructs in `src/`**: 795 MWCC intrinsic calls in 124 files (all covered by
   `src/compat/mwcc_intrinsics.h`: with it, `probe_build.py --compat` reports no undeclared
   intrinsic), 384 paired-single uses
   in 6 files, 40 hardware-register literals in 15 files (43 in 16 at `2282402c0`, before M-011). `__declspec(section)` (14,183) and
   `#pragma` (24,350) are placement and optimizer settings: ignored by clang.
7. **Data units are clean but one** (3,428/3,429): it includes an extracted asset `.inc`. The two
   that defined as `u32` globals their headers declare `uptr` are fixed (M-012).
8. **Seen only with `--compat`** (undeclared calls as errors): MWCC varargs builtins (request
   M-004) and game functions called without a prototype (request M-005), whose implicit `int`
   truncates returned pointers on LP64. Both are fixed for game code at `02a6d0302`; what
   remains (136 calls in 33 files at `871ba8e22`) is in the SDK code the port replaces.
9. **Found by reading, not by the probe**: `CARDGetResultCode` retyped `sptr` (M-001, fixed);
   local CARD prototypes (M-003, fixed); arena functions declared with `u32` (M-006), local thread
   prototypes (M-007), REL entry points read from the loaded image (M-008), the frame buffer
   passed as `u32` (M-009), the GX FIFO writes (M-010), FIFO writes through the hardware address
   `GX_FIFO_BASE` in 11 game files (M-011: `GX_FIFO_LITERAL_*`/`PLAIN_*`/`PTR_*` keep the retail
   stores under MWCC and go through `GX_WRITE_*` elsewhere) and data units that contradicted
   retyped headers (M-012): all fixed at `4f39d395e` and still at `871ba8e22`. The car data table
   the game maps through the MMU at virtual 0x23800000 is read through `FZGX_MMU_ADDR`
   (`include/mmu_addr.h`, `4939c80ae`), which the port implements; the direct read and the VM
   prototypes (M-013) are fixed in `e0b5ac7bf`. The car descriptors keep their retail layout on
   every target since `c1b08c4b8` (M-014): word 0 is a `u32`, and the custom machine's name, a
   host pointer, is stored as `FZGX_MMU_HANDLE(p)`, which the port maps back (`os_mmu.c`).
10. **Pointers mixing 64-bit and 32-bit pointees: 1 site left** (`sfd_lib.c:305`; 60 in 26 files
    at `e0b5ac7bf`, fixed in `c1b08c4b8`, some of them into the truncations of finding 3). A
    `uptr *` walking `u32` data (or the reverse) reads and writes 8-byte words over 4-byte ones on
    LP64: `driver.c:1035`, `car.c:6263`, `emblem.c`, `emb_memcard.c`, `sfd_ply.c`, `sfd_mps.c` were
    such sites. Function pointers counted too: `sasnd_core.c` passed `void (uptr)` callbacks as
    `ARQCallback` (`void (*)(u32)`), so the callee read a 64-bit register the caller filled on 32
    bits.
11. **Full compile with devkitA64 GCC: 3,776 of 3,898 files** (122 fail: 91 in `main.dol`, 15
    `main_rel`, 11 `movie_module`, 3 `customize`, 1 `interview`, 1 `option`; 3,760 at
    `e0b5ac7bf`). By first error: MWCC absolute-address declarations `T x : ADDR;` (37, all in
    `src/dol/`, three of them in libraries the port keeps: `__OSBusClock` in `av/avsystem.c:71`,
    `adx/gcci.c:13` and `sasnd/sasnd_core.c:889`, request M-020), MWCC `asm` functions and blocks
    (27), conflicting declarations (26), implicit declarations in SDK code (20), lvalue casts (5),
    incompatible pointer types, an error since GCC 14 (3: structure types duplicated by TU
    collapse), an undeclared interior reference in `_prolog_b.c` (1), the extracted asset `.inc`
    (1), and `EXIUart.c` and `bg_san.c`, already counted by the probe. The one error only GCC
    reported, `return;` in an `s32` function (M-015), is fixed in `c1b08c4b8`.
12. **Link level** ([link_871ba8e22.md](link_871ba8e22.md)), over the 3,776 objects:
    - Undefined references: 985 symbols belong to the 122 sources that do not compile yet
      (625 to game code in `rel/`, the rest to `dol/`, `av` first with 103), 69 are known to
      `symbols.txt` but defined by no unit (M-021: 22 entry labels inside `mathutil.c`, 46 data
      objects, `_dtors`), 12 are asm units. 60 are what the port already provides (`src/platform`,
      `src/compat`), 10 newlib provides. No function is referenced without a C unit.
    - Interior references (344 at `62b2be4de`, M-016), matching-tooling primers and sinks (13
      undefined, five defined in several modules, M-017) and initialised data defined twice (31,
      M-018): none left, fixed in `7fe857060`.
    - Duplicate definitions: only the per-module REL entry points, which the port renames, and,
      without `-fcommon`, uninitialised objects defined twice (40 at `e0b5ac7bf`; MWCC's rule for
      tentative definitions merges them).
    - The decomp's runtime defines 33 symbols newlib also has (`string.c`, `mem.c`, `qsort.c`,
      `exit.c`, the fdlibm math), and 10 the port defines (`OSArena.c`, `OSRtc.c`,
      `CARDGetSerialNo.c`): the port's link keeps one of each, the decomp's runtime or newlib.

## Consequence for the Switch port

1. The decomp fixes M-019 (`DECOMP_REQUESTS.md`): each of those 16 casts truncates a host pointer
   at run time; the port cannot widen a 32-bit word back into an address.
2. M-021 is what keeps the objects that compile from linking, M-020 the game libraries the port
   keeps from compiling.
3. R1 (TU collapse) continues in the decomp for the 972 common sites.
4. Game code is compiled with `-fcommon` (MWCC's tentative definitions). The port supplies
   `src/compat/` (done: intrinsics and the decomp's `fzgx_platform_*` hooks); the
   decomp supplies C for the asm blocks of game code.
5. Platform layer: GX → deko3d, OS/DVD/CARD/PAD/AX → libnx. The memory card is written
   (`src/platform/card/`, see [ARCHITECTURE.md](ARCHITECTURE.md)).
