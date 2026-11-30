> Version française : [FINDINGS.fr.md](FINDINGS.fr.md)

# What blocks a native port — probe findings (decomp `54e34b508`, 2026-11-30)

Raw numbers: [probe_54e34b508.md](probe_54e34b508.md), with src/compat:
[probe_compat_54e34b508.md](probe_compat_54e34b508.md) (previous runs: [probe_76d4bf790.md](probe_76d4bf790.md),
[probe_871ba8e22.md](probe_871ba8e22.md),
[probe_62b2be4de.md](probe_62b2be4de.md),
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
Link-level analysis: [link_54e34b508.md](link_54e34b508.md) (previous: [link_76d4bf790.md](link_76d4bf790.md),
[link_871ba8e22.md](link_871ba8e22.md),
[link_62b2be4de.md](link_62b2be4de.md), [link_e0b5ac7bf.md](link_e0b5ac7bf.md)).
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
3. **Integer-to-pointer casts: none** at `54e34b508`. The 16 that `c1b08c4b8` brought back (tables
   typed `u32 *` whose words hold addresses) are fixed in `1165c6cf3` (M-019): each table is
   pointer-width slots, or fixed 32-bit words written with `FZGX_MMU_HANDLE` and read with
   `FZGX_MMU_ADDR`. Earlier counts: 27 at `200ed9bb9` (all in `OSLink.c`, which the port
   replaces and the probe no longer compiles), 110 at `d23526cd5`, 237 at `cfd21e501`, 343 at
   `4f39d395e`, 453 at `5515fbcce`, 587 at `cc36288dc`, 841 at `3b7f98a9a`, 881 at `02a6d0302`, 985
   at `29f94a5a2`, 1,467 at `f7b3333`. `DECOMP_REQUESTS.md` lists no automatic entry.
4. **Errors common to both targets: 558 distinct sites** (560 at `76d4bf790`, 972 at `871ba8e22`, 973 at `e0b5ac7bf`,
   1,001 at `02a6d0302`, 11,270 at `143202a`). `conflicting_decl` is gone (6,502 diagnostics in 58
   files at `143202a`, 87 in 22 at `871ba8e22`), `other` is down to 386 in 66 files. What is left:
   parse errors (97 + 80), undeclared identifiers (91), lvalue casts (67), `static` after a
   non-static declaration (23), nearly all in SDK sources the port replaces.
5. **Inline assembly: 178 errors in 17 files** (306 in 26 at `871ba8e22`). The probe counts 1,963
   asm lines in 32 files, most of them the MWCC branch of functions that now have a C version
   under `#else`; 17 asm units still have none (M-024).
6. **Platform constructs in `src/`**: 796 MWCC intrinsic calls in 124 files (all covered by
   `src/compat/mwcc_intrinsics.h`: with it, `probe_build.py --compat` reports no undeclared
   intrinsic), 384 paired-single uses in 6 files, 41 hardware-register literals in 16 files.
   `__declspec(section)` (14,183) and `#pragma` (24,350) are placement and optimizer settings:
   ignored by clang. The Gekko locked cache, the one hardware address game code dereferenced
   (`LC_BASE`), is a port buffer outside MWCC since `e6fcd3cc5` (M-023).
7. **Data units are clean but one** (3,428/3,429): it includes an extracted asset `.inc`. The two
   that defined as `u32` globals their headers declare `uptr` are fixed (M-012).
8. **Seen only with `--compat`** (undeclared calls as errors): MWCC varargs builtins (request
   M-004) and game functions called without a prototype (request M-005), whose implicit `int`
   truncates returned pointers on LP64. Both are fixed for game code at `02a6d0302`; what
   remains (125 calls in 31 files at `54e34b508`) is in the SDK code the port replaces.
9. **Found by reading, not by the probe**: `CARDGetResultCode` retyped `sptr` (M-001, fixed);
   local CARD prototypes (M-003, fixed); arena functions declared with `u32` (M-006), local thread
   prototypes (M-007), REL entry points read from the loaded image (M-008), the frame buffer
   passed as `u32` (M-009), the GX FIFO writes (M-010), FIFO writes through the hardware address
   `GX_FIFO_BASE` in 11 game files (M-011: `GX_FIFO_LITERAL_*`/`PLAIN_*`/`PTR_*` keep the retail
   stores under MWCC and go through `GX_WRITE_*` elsewhere) and data units that contradicted
   retyped headers (M-012): all fixed at `4f39d395e` and still at `54e34b508`. The car data table
   the game maps through the MMU at virtual 0x23800000 is read through `FZGX_MMU_ADDR`
   (`include/mmu_addr.h`, `4939c80ae`), which the port implements; the direct read and the VM
   prototypes (M-013) are fixed in `e0b5ac7bf`. The car descriptors keep their retail layout on
   every target since `c1b08c4b8` (M-014): word 0 is a `u32`, and the custom machine's name, a
   host pointer, is stored as `FZGX_MMU_HANDLE(p)`, which the port maps back (`os_mmu.c`).
10. **Pointers mixing 64-bit and 32-bit pointees: none** (60 in 26 files at `e0b5ac7bf`, fixed in
    `c1b08c4b8` and `1165c6cf3`). A `uptr *` walking `u32` data (or the reverse) reads and writes
    8-byte words over 4-byte ones on LP64; function pointers counted too (`sasnd_core.c` passed
    `void (uptr)` callbacks as `ARQCallback`). Local prototypes hide more of them from the probe:
    found by writing the platform layers, requests M-022 (SI/PAD callbacks), M-025 (ARQ), M-026
    (AX/MIX/AXFX), M-028 (GX calls).
11. **Full compile with devkitA64 GCC: 3,824 of 3,898 files** (74 fail, all in `main.dol`; 75 at
    `76d4bf790`, 122 at `871ba8e22`, 138 at `e0b5ac7bf`). Every game source compiles. By first error: MWCC
    absolute-address declarations `T x : ADDR;` (33), MWCC `asm` (16), implicit declarations (16),
    lvalue casts (4), conflicting declarations (3), the extracted asset `.inc` (1), `EXIUart.c` (1):
    SDK code the port replaces, MSL code newlib stands for (`printf.c`, `__mem.c`), and three that
    still matter: `GXInit.c`/`GXMisc.c` (M-027), `dol/mtx/mtx.c` (the SDK's MTX library, paired-single
    asm: the port needs C for it); `dol/lg/lg.c` compiles since `e6fcd3cc5`.
12. **Link level** ([link_54e34b508.md](link_54e34b508.md)), over the 3,824 objects and the port's
    own objects:
    - Undefined references: 188 symbols belong to the 74 sources that do not compile (none in
      `rel/`), 17 to asm units, 18 to sources that compile but define them only under MWCC
      (M-024, the M-018 fix), 1 is undefined anywhere (`fn_1_9AA2C__lbl_1_data_2A0C0`). 97 are
      what the port provides (`src/platform`, `src/compat`: OS, DVD, CARD, VI, PAD, AR/ARQ,
      AX/MIX/AXFX, GX texture objects and display lists), 11 newlib provides.
    - The port's objects also define 66 symbols of 17 decomp sources: the SDK the port replaces,
      left out of the link.
    - Duplicate definitions: two global primers and two initialised objects (M-024), and the
      per-module REL entry points, which the port renames. Without `-fcommon`, uninitialised
      objects defined twice (40 at `e0b5ac7bf`; MWCC's rule for tentative definitions merges them).
    - The decomp's runtime defines 33 symbols newlib also has (`string.c`, `mem.c`, `qsort.c`,
      `exit.c`, the fdlibm math): the port's link keeps one of each.
## Consequence for the Switch port

1. The decomp fixes M-023 (`DECOMP_REQUESTS.md`): the game's matrix code reads the locked cache at
   0xE0000000, which faults on the Switch at the first matrix operation.
2. M-022 and M-025 to M-028 are pointers cut to 32 bits by local prototypes in the SDK-facing calls
   (SI, ARQ, AX, GX): each crashes or corrupts memory once that path runs. M-024 is what keeps the
   objects that compile from linking.
3. R1 (TU collapse) continues in the decomp for the 558 common sites. M-022 and M-023 are fixed
   in `e6fcd3cc5`; M-024 to M-028 are open.
4. Game code is compiled with `-fcommon` (MWCC's tentative definitions). The port supplies
   `src/compat/` (done: intrinsics and the decomp's `fzgx_platform_*` hooks); the
   decomp supplies C for the asm blocks of game code.
5. Platform layer: GX → deko3d, OS/DVD/CARD/PAD/AR/AX → libnx (PAD, ARAM, audio and the GX
   texture API are written; the SDK's MTX library and GX's sync/PE functions are next). The memory card is written
   (`src/platform/card/`, see [ARCHITECTURE.md](ARCHITECTURE.md)).
