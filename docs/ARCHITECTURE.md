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
| `src/launcher/` | NRO entry point: the menu's rows and settings (`menu_model.c`), its picture (`menu_view.c`, the painter `paint.c`, the Lato bitmaps `font_data.c`), disc scan, the deko3d screen buffer (`ui.c`), log, abort handler; the game's start (`game_run.c`, with `ord_pool.c`, the ordering table pool reader of its detectors, built on the game side only, and `cpu_drive.c`, the script word `CPU` and the CPU pilot) |
| `src/compat/` | what game code needs from any non-CodeWarrior build: MWCC intrinsics, the decomp's `fzgx_platform_*` hooks, the CodeWarrior runtime (`mwcc_runtime.c`) |
| `src/platform/os/` | SDK OS library: arena, time and calendar, reports/panics, modes, reset (`os_core.c`); threads (`os_thread.c`); REL modules (`os_module.c`); interrupts, caches, PPC registers and the rest (`os_sdk.c`) |
| `src/platform/dvd/` | SDK DVD library: FST and paths, reads from an extracted folder or an ISO, I/O thread (`dvd_fs.c`, `dvd.c`) |
| `src/platform/vi/` | SDK VI library: retrace pacing, frame buffer state for the renderer (`vi.c`) |
| `src/platform/gx/` | GX: FIFO sink, command stream decoder, texture decoder, TEV and XF ubershaders, frame recorder and queue, deko3d render thread, GX address map and MEM1 views, texture objects, palettes and display lists (`gx_fifo.c`, `gx_gp.c`, `gx_texture.c`, `gx_tev.c`, `gx_xf.c`, `gx_frame.c`, `gx_dk.c`, `gx_addr.c`, `gx_api.c`, sync and PE (`gx_misc.c`), the game's render path (`gx_game.c`), `shaders/`) |
| `src/platform/pad/` | SDK PAD and SI libraries: one controller state per port feeding PADRead and the raw SI calls (`pad.c`), libnx backend (`pad_nx.c`) |
| `src/platform/net/` | the online session: protocol, UDP transport, exchange of the controllers (see Online play, step 2) |
| `src/platform/ar/` | SDK AR and ARQ libraries: ARAM as a 16 MiB host buffer, stack allocator, synchronous ARQ (`ar.c`) |
| `src/platform/ax/` | SDK AX, MIX, AXFX and AI: voice mixer in C (`ax.c`), MIX levels (`mix.c`), effects API (`axfx.c`), output thread and 32→48 kHz resampler (`ax_out.c`) |
| `src/platform/mtx/` | the SDK's MTX functions the decomp has only in paired-single assembly: identity, scale, quaternion, light projections (`mtx.c`) |
| `src/platform/card/` | memory card: Dolphin-compatible `.raw` image (`gcmc.c`) |
| `src/tools/fzgx_disc.py` | PC tool: disc image → file tree, little-endian conversion |
| `src/tools/dksh_info.py`, `dksh_mesa_schedule.py` | DKSH program headers and scratch check; control words rewritten to Mesa's issue rules |
| `src/tools/gen_cpu_rates.py` | the computer driver's top levels read from the decomp's `enemy_ctrl.c` into `BUILD_DIR/include/cpu_rates.h` at build time (values of the game, never committed) |
| `src/tools/check_third_party.sh` | fails if the submodule is modified or not at the pinned commit |
| `src/tools/compile_game.py`, `link_game.py`, `game_archive.py` | every decomp source compiled for the Switch, the link analysis (duplicates, undefined references, retail objects split into several copies), the game's archive for `make game-nro` |
| `src/tools/abi_check.py`, `wrap_trace.py` | cross-file declaration mismatches (`make abi-check`); the call tracer of `make trace-nro` |
| `src/tools/make_icon.py`, `assets/icon_{USA,PAL,JPN}.jpg` | the NRO's icon, one per region (256x256 JPEG, an original picture: a neon track and a hover machine, the region in a band at the bottom); the Makefile takes the icon (`APP_ICON`) and the title (`FZeroGX-nx (PAL)`) from `FZGX_VERSION`, and `python3 -I src/tools/make_icon.py PAL assets/icon_PAL.jpg` draws one again |
| `src/tools/gen_font.py`, `assets/fonts/` | renders the launcher's five text faces from Lato (SIL OFL 1.1) into `src/launcher/font_data.c`, 4 bits of coverage a pixel; the generated file is committed, so building the port needs neither Pillow nor the font; the font's licence text |
| `third_party/uam/` | devkitPro's shader compiler (submodule, zlib licence, Mesa's MIT for `mesa-imported/`), built for the PC by devkitPro's package and for the Switch by `make` (`libuam_nx.a`), unmodified |
| `src/platform/uamc/` | the one C entry point of the Switch build of uam: `fzgx_uam_compile` (GLSL text and stage in, DKSH file out), on uam's `DekoCompiler` class |
| `src/platform/gx/gx_spec_build.c` | what turns a shader key into a module of a pack without a PC: the specialised source of a key, the control-word rewrite of a DKSH, reading and writing a pack; plain C, the twin of `tev_spec.py` and `dksh_mesa_schedule.py` |
| `src/launcher/shader_build.c` | the launcher's Shaders row: counts the keys waiting on the SD card and compiles them into the SD packs |
| `src/tools/spec_build_host.c` | host front end of `gx_spec_build.c`, which `tests/test_spec_build.py` holds to the Python tools byte for byte |
| `src/tools/uam_switch.cross`, `uam_cflags.py`, `meson_shim/` | the Switch build of uam: meson's cross file, the include and define flags of its build for the wrapper, and a stand-in for the `distutils` module uam's build file asks for (gone from Python 3.12) |
| `src/tools/ui_preview.c` | host tool (`make ui-preview`): draws the launcher's screens into PPM files with the code the console runs |
| `src/launcher/state_hash.c`, `src/tools/state_diff.py` | the determinism test for online play: page hashes of the game's memory recorded during a run (debug option `state_hash`), and the PC tool that compares two runs |
| `assets/shader_keys/` | the TEV and XF keys the specialised shader packs are built from (`make spec-keys` adds the keys of logs and of a console's `*_keys_new.txt` files) |
| `assets/demo.gif` | the illustration at the top of the READMEs: a 24 s phone recording of the port on a Switch (home menu, launcher, logos, title screen, mode selection), made from the unrotated pixels of the video (its rotation tag made players show it sideways), 480 px wide, 10 fps, 64 colours, 9.2 MB |
| `src/debug/heap_check.c` | `make heapcheck-nro`: the game's `OSCheckHeap` before and after every heap operation |
| `src/debug/cri_error.c` | in `game-nro` (`-Wl,--wrap=fn_800595A4`): logs every error text of the CRI libraries (ADX, Sofdec) as `cri error N: …` |
| `src/debug/alloc_watch.c` | in `game-nro` (`-Wl,--wrap=fn_80009830`, `fn_80008E34`): in the deterministic mode, logs the game heap blocks that overlap a watched arena window, with the frame chain, as `alloc watch: …` |
| `src/debug/packet_watch.c` | in `game-nro` (`-Wl,--wrap=fn_1_4FC50`, `fn_1_4F734`): in the deterministic mode, logs once for each caller a font packet whose `vertex_callback` is neither 0 nor an image address, with the frame chain, as `packet watch: …` |
| `src/debug/tev_stages.c` | in `game-nro` (`-Wl,--wrap=fn_80073678`): logs a TEV stage count above 8 (`tev stages: N …`, the multiply/add colour flags, the material hook, the frame chain) to catch a request for 16 stages (438 such shader keys came from one run of a transient build on 2026-12-05 and were not seen again; they were dropped from the key file) |
| `src/probe_build.py` | LP64 probe of the decomp, writes `docs/DECOMP_REQUESTS*.md` |
| `tests/` | host tests (`make test`) |
| `.github/workflows/release.yml` | release of the USA and PAL game NROs, started by hand with a tag and a prerelease box (BO-Zombies_switch's model: the release step creates the tag on the built commit). `make test` runs on the bare Ubuntu 24.04 runner; `make game-nro LTO=1` runs in devkitPro's Docker image pinned by digest (devkitA64 r29.2, GCC 15.2.0; devkitPro's servers refuse GitHub's runners with a 403), with seccomp unconfined for uam's `setarch -R`: USA first, then PAL (`FZGX_VERSION=GFZP01`, a `BUILD_DIR` of its own, `USA_GAME` the USA build's objects, its shader work directory and uam library); each build stamp must name a clean commit and be in its NRO. The release holds one zip per region on BO-Zombies_switch's model, made by `src/tools/package_release.sh usa|pal` (entries dated by the commit, so one commit gives the same archive): the SD card tree (`switch/fzerogx/fzerogx.nro` or `switch/fzerogx_pal/fzerogx.nro`), `tools/fzgx_disc.py`, `LICENSE`, and the instructions `README.txt` and `LISEZMOI.txt` from `docs/release/` (tag, build stamp and the region's values filled in), with the zip's SHA-256; the ELFs stay a 90-day workflow artifact for resolving crashes |
| `docs/` | findings, requests to the decomp, this file |
| `docs/reports/` | one `probe_<head>.md`, `probe_compat_<head>.md`, `link_<head>.md` and `abi_<head>.md` per decomp round (raw numbers of `make probe`, `link-game` and `abi-check`), linked from `FINDINGS.md` |

Planned: linking the game into the NRO. Its start-up calls `fzgx_os_init`, then
`fzgx_gx_addr_set_arena` on the same arena, `fzgx_ax_start`, and once per retrace on the game
thread `fzgx_dvd_pump`, `fzgx_card_pump` and `fzgx_pad_poll`.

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

## Compatibility layer (`src/compat/`)

- `mwcc_intrinsics.h` is force-included (`-include`) into every decomp translation unit. It
  defines, outside `__MWERKS__`, the CodeWarrior intrinsics the decomp calls, with the exact
  prototypes of the decomp's local declarations (`extern f64 __fabs(f64);` stays valid after it):
  `__fabs`, `__fabsf`, `__abs`, `__fmadds` (fused), `__frsqrte`, `__cntlzw`, `__rlwinm`, `__rlwnm`,
  `__rlwimi` (PowerPC bit numbering, wrapping masks), `__lwbrx`/`__lhbrx`/`__stwbrx` (little-endian
  access at base + offset), `__dcbz` (zeroes the whole 32-byte block: code uses it to clear
  memory), `__dcbt` (prefetch), `__sync` (full fence). Compiler builtins only, no libc header.
- `fzgx_platform.c` supplies the hooks the decomp's portable headers declare: GQR0-7 per thread
  (`include/gqr.h`), and the 40.5 MHz time base (`include/ppc_ops.h`), from the 19.2 MHz system
  counter (× 135 / 64, exact) on the Switch and from `CLOCK_MONOTONIC` on a host.
- `python3 src/probe_build.py --compat` measures the decomp the way the port compiles it:
  header force-included, and a call to an undeclared function is an error again (the plain probe's
  `-Wno-everything` hides them, and an implicit `int` truncates a returned pointer on LP64).
  The asm blocks are not covered here: the SDK ones go away with the platform layer, the game
  ones need C in the decomp.

## OS core (`src/platform/os/os_core.c`)

The SDK OS functions the game calls that do not involve threads, with the SDK's types (the
decomp's `dolphin/os/OSArena.h` declares the arena ones since request M-006 was fixed):

- Arena: `OSGetArenaLo/Hi`, `OSSetArenaLo/Hi`, `OSAllocFromArenaLo/Hi`. `fzgx_os_init()` hands
  the OS a block of host memory (the console's MEM1 arena). Allocations round both the start and
  the size to the alignment, as the SDK does; running out is an `OSPanic`.
- Time: `OSGetTime` is the 40.5 MHz time base plus an offset that makes it count from
  2000-01-01 00:00 local time (given to `fzgx_os_init`, as the console's IPL set it from the
  RTC); `OSGetTick` its low 32 bits. `OSTicksToCalendarTime` converts with the SDK's
  conventions (months 0-11, days of the year from 0, Sunday = 0, msec/usec), tested against the
  C library from 1990 to 2090.
- `OSReport` and `OSPanic` go through a hook (`fzgx_os_set_report`, default stderr); after a
  panic another hook stops the game (`fzgx_os_set_exit`, default `abort`).
- `OSGet/SetProgressiveMode` (set by the launcher), `OSGet/SetEuRgb60Mode` (one stored bit as in the SDK's SRAM word; the launcher sets its boot value through `fzgx_os_set_eurgb60`, 1 for a PAL disc at 60 Hz), `OSGetSoundMode` (stereo), `OSGetResetCode`
  (0: always a cold start), `OSSetSaveRegion` (nothing survives a restart), `OSResetSystem`
  (reset hook, default `exit`).
- What the decomp's `dolphin/hw_regs.h` declares outside MWCC for the port to define:
  `__OSBusClock` (162 MHz, so `OS_TIMER_CLOCK` is the 40.5 MHz time base) and
  `fzgx_platform_locked_cache`, the Gekko's 16 KiB locked cache (`LC_BASE`), where the engine keeps
  its working matrices: a 32-byte aligned buffer (request M-023, fixed).

## OS threads (`src/platform/os/os_thread.c`)

The console has one CPU: the highest-priority ready thread runs, a lower one only while every
higher one waits. The port keeps that rule. Each `OSThread` is a host thread (its own 256 KiB+
stack; the game's stack buffer is too small for 64-bit code), but only the thread holding the
"CPU" runs game code; the others are parked.

- The CPU changes hands at scheduling points: `OSResumeThread` of a higher-priority thread (it runs
  before the call returns), `OSYieldThread` (same priority, FIFO), the end or cancellation of the
  running thread, and `fzgx_os_block_begin`/`fzgx_os_block_end` around the platform layer's host
  waits (vsync, DVD), where the console's main thread slept.
- No preemption between those points: a thread that becomes ready while a lower one runs waits for
  its next scheduling point. The game creates one thread (`bg_common.c`, priority 30, detached,
  one job per resume) against the main thread's 16, so the main thread waits at most for one job.
- `OSCancelThread` marks the thread terminated at once and frees the game's `OSThread` for reuse
  (the game recreates its worker in the same structure); the parked host thread ends when it wakes.
  A detached thread ends with state 0, another with `MORIBUND` and its result in `val`.
- Host threads are pooled (at most 32 workers, `fzgx_os_thread_workers()`): a game thread that ends
  or is cancelled hands its host thread back (a `longjmp` out of the game's entry point), and the next
  `OSCreateThread` reuses an idle worker whose stack is large enough. The game creates a thread for
  every gantry JPEG frame (`bg_common.c`), and one detached pthread each ran the console out of
  memory (`ENOMEM`) after a few dozen: no race countdown digits, an accelerator that did nothing
  (FZeroGX-nx, console, 2026-12-04). A create that finds no worker fails and logs the pool size.
- The pool is joined when the game leaves `main` (`fzgx_os_thread_shutdown`, called by `game_run.c` before the
  renderer, the sound and the disc stop, so that a thread's last wait is still served). libnx takes a thread's stack
  from the process heap and lends it to the kernel until the thread is joined, and hbloader gives the same process
  heap to the next NRO: with the workers left parked, the second launch without closing hbmenu faulted on those pages
  (console, 2026-12-22, `_malloc_r`, about 396 MiB into the heap). The launcher logs `heap at start` / `heap at exit`
  with the number of blocks that are not read/write: on Ryujinx 4 blocks of 266,240 bytes without the shutdown, 0 with
  it. Fixed, not run on the console.
- Game functions used: `OSCreateThread`, `OSResumeThread`, `OSCancelThread`, `OSIsThreadTerminated`;
  also provided: `OSGetCurrentThread`, `OSYieldThread`. The decomp declares the first four in
  `dolphin/os/OSThread.h` (request M-007, fixed).
- `tests/test_os_thread.c` runs under ThreadSanitizer: order of execution by priority, run during a
  platform wait, cancel before and after resume, reuse of the `OSThread`, yield, suspend,
  priority changes and the scheduler lock.
- Also for the linked game: `OSSuspendThread` (a thread suspending itself gives the CPU away),
  `OSSetThreadPriority` (a scheduling point), `OSGetThreadPriority`, `OSDisableScheduler`/
  `OSEnableScheduler` (no switch while disabled) and `__OSReschedule`.

## OS: the rest of the SDK (`src/platform/os/os_sdk.c`)

What else of the SDK's OS, PPC and cache libraries the linked game calls, where the console's
hardware has nothing left to do:

- Interrupts. The only "interrupt" that runs game code is the audio frame callback, on the audio
  thread: `ax.c` calls `fzgx_os_irq_enter/leave` around it. `OSDisableInterrupts` on a game thread
  waits for a running callback and keeps the next one out until `OSRestoreInterrupts`/
  `OSEnableInterrupts`; inside the callback interrupts are already off. Game threads never wait for
  each other here (the scheduler runs one at a time), so a thread that hands the CPU over with
  interrupts off only delays the audio. Handlers given to `__OSSetInterruptHandler` are recorded and
  never called; contexts (`OSClearContext`, `OSSetCurrentContext`, `OSGetCurrentContext`) are the
  host thread's own.
- Caches: the `DC*` calls are full barriers (the Switch's caches are coherent, nothing DMA-reads
  game memory behind them). The locked cache is `fzgx_platform_locked_cache`: `LCLoadBlocks` and
  `LCStoreBlocks` copy n 32-byte blocks (0 is 128, as in the hardware field) and are done when
  they return.
- PPC registers: `PPCSync` is a barrier, `PPCMfhid2` reports paired singles, write gather and the
  locked cache on, the performance counters (THP's timing) read 0.
- `OSInit` does nothing (the launcher's glue did it), `OSRegisterVersion` logs, reset functions
  are not kept (a reset ends the game), nothing survives a restart, memory size 24 MiB, font
  encoding ANSI, the reset button is never pressed. The ROM font is not on the disc: `OSInitFont`
  returns 0 and glyphs have no width, so the disc error screens show no text.
- `lbl_80095EC0`: a 0x8C000-byte buffer of main.dol's data that `game_main.c` draws as a 640x480
  CMPR image. The port defines it zeroed, and the launcher copies its bytes from the user's own
  `main.dol` when the disc is the version the code is built from (GFZE01); the decomp's unit,
  built from the extracted asset, is never compiled.
- `src/compat/mwcc_runtime.c`: the CodeWarrior helpers (`__cvt_fp2unsigned` saturating, taking a
  double as the decomp declares it,
  `__div2i`, `__shl2i`, `__cvt_sll_dbl`) and the MSL functions the game calls by address
  (`vsprintf`, `atof`, `fread`) on top of newlib. `vsprintf` follows MSL: a NULL `%s` prints
  nothing, not newlib's "(null)" (the game tests a formatted path for a bare `.skl`/`.mta` to skip
  the open of a missing part, which is where the `(null).skl` lookups came from).
- `tests/test_os_sdk.c` (ThreadSanitizer): interrupts against a callback thread, nesting, handlers,
  locked cache copies, runtime helpers.

## REL modules (`src/platform/os/os_module.c`)

The console loads the game's code in modules: `main.rel` (decoded from `enemy_line/line__.bin`
by the `sample` module) and the `fze.*.rel` files, read from the disc and relocated in place by
`OSLink`, after which the game calls the module's `_prolog` through the relocated header. The
port links every module into the executable.

- The build registers each module (`fzgx_os_register_module`) with its REL id and its entry
  points: main_rel 1, customize 3, option 4, movie 5, story 7, title 8, car_colchg 9, sel 10,
  movie_module 12, replay 13, pilotpoint 14, winning 15, profile 16, interview 17, sample 18 (ids
  read from the REL headers, matching the decomp's `fn_<id>_` symbol prefixes). Every module
  defines `_prolog`/`_epilog`/`_unresolved`: the port build renames them per module.
- The game still reads the REL file (its buffer and bss sizes come from it). `OSLink` and
  `OSLinkFixed` read the header big-endian, refuse an unknown id, a REL version above 3 or an image
  linked twice, clear the bss buffer and record the image; `OSUnlink` forgets it.
- `fzgx_platform_module_entry(image, which)` gives the prolog, epilog or unresolved function of a
  linked image. The game calls it outside MWCC through `FZGX_MODULE_ENTRY` (the decomp's
  `rel_module.h`, request M-008, fixed): the image's 32-bit fields cannot hold a 64-bit address.
- Retail relinks every module but main_rel (1) and the boot stub `sample` (18) at each entry into its mode (the REL is read
  again, `OSLink` zeroes its bss, `.data` comes back from the file), so a module's variables start from their initial values
  each time. In the port they live in the executable and would keep the last visit's values (pilotpoint's fade and reward
  counters, the option and customize screens' state, the interview's random seed). `game_archive.py` therefore writes a copy of
  libnx's linker script (`dkp/libnx/switch.ld` under the game build directory; the game links run with `DEVKITPRO` pointing
  there, which `switch.specs` reads, because an `INSERT` script is refused after libnx's full one) that gathers each relinked
  module's `.data*` in one output section and its `.bss*`/`COMMON` in another, with `fzgx_reldata_<module>_start/_end` and
  `fzgx_relbss_<module>_start/_end` around them (no variable is shared between modules: checked on the objects). `game_run.c`
  puts the ranges in the registry (`fzgx_module.data_*`, `bss_*`). `OSLink` copies the `.data` range (about 1.7 MiB in all) at a
  module's first link, and at each later link puts it back and zeroes the bss range; main_rel and `sample` have no range. The
  module bss sections sit before libnx's own `.bss`, which only the loader's start-up code clears: they are zeroed by the
  module's first `OSLink`, and no module code runs before it.
  `tests/test_os_module.c` covers it. Not fixed by this, and a retail bug too: pilotpoint's `fn_14_80B4` then `fn_14_2AFC`
  use a freed block.

## MMU windows (`src/platform/os/os_mmu.c`)

Retail builds a PowerPC page table and maps buffers at virtual addresses through it
(`src/dol/av/mmu.c` in the decomp, assembly around C). The game uses one window: `_prolog.c`
maps the decompressed car data table (24 KiB) at 0x23800000, and `car.c` / `sel_static_disp_c.c`
read it through the decomp's `FZGX_MMU_ADDR` (`include/mmu_addr.h`), which calls
`fzgx_platform_mmu_address` outside MWCC.

- `fn_800074C4` records a window (virtual base, host buffer, size rounded up to 4 KiB pages, as
  retail maps whole pages); mapping the same base again replaces it. Four windows at most, none
  over the handle range.
- A car descriptor's word 0 is its 32-bit name address: a window address for a built-in machine,
  a host pointer for the custom one, too wide for 32 bits on the console. The game stores the
  latter as `FZGX_MMU_HANDLE(p)` (`include/mmu_addr.h`), which calls `fzgx_platform_mmu_handle`
  outside MWCC: the pointer goes into a table of 64 and its handle is 0xFFFF0000 + its index (the
  same pointer always gets the same handle, NULL is 0).
- `fzgx_platform_mmu_address` returns base + offset inside a window, the pointer of a handle, and
  any other address unchanged.
- The VM set-up (`fn_800071B8`, which reserves the page table from the arena) and the protection
  change (`fn_800075AC`, returning 0) are no-ops: the port has no page table.
- The three functions are declared once by the decomp's `include/mmu.h`, which `os_mmu.c`
  includes (M-013, fixed in `e0b5ac7bf`). The structures that read the descriptors keep their
  retail layout on every target since `62b2be4de` (M-014), with the handle above.

## DVD (`src/platform/dvd/`)

- `fzgx_dvd_mount(path)` takes a folder written by `fzgx_disc.py` or a raw ISO/GCM image. The disc
  header (magic checked) and the FST are validated like the extraction tool does (name rules,
  nesting, files inside the image). Entry numbers are the disc's FST indices.
- Every read is a read at a disc offset. An image is read directly. A folder is a sorted table
  of regions: `sys/boot.bin`, `bi2.bin`, `apploader.img`, `main.dol`, `fst.bin` at their disc
  offsets, and each file at its FST offset. Bytes in no region read as zero, and a read that runs
  past the end of a file returns the bytes that follow on the disc, as on the console. The test
  reads a whole synthetic disc both ways and gets the same bytes.
- Little-endian copies: a file listed in `le/files.txt` (written by `convert-le`) is read from
  `le/files/...` if it has the disc file's size; otherwise the disc file is kept.
- Paths: relative to the current directory (`DVDChangeDir`), `/` from the root, `.` and `..`,
  case-insensitive. The few files a folder read touches stay open in an 8-entry cache (every open
  is an IPC on the console).
- One I/O thread does all reads, by priority (0 first, FIFO within one), with the game's
  `DVDCommandBlock` as the queue node. It never runs game code. Callbacks run on the game thread
  from `fzgx_dvd_pump()`, at each retrace and at each `DVDGetDriveStatus()` (the game polls the
  status until a read callback clears its flag, as the drive's interrupt did); a synchronous read waits with `fzgx_os_block_begin/end`, so the other
  game threads run meanwhile. `DVDCancelAsync` drops a queued block and marks a running one
  cancelled (its callback gets -3, then the cancel callback 0).
- Functions: `DVDOpen`, `DVDFastOpen`, `DVDClose`, `DVDConvertPathToEntrynum`,
  `DVDConvertEntrynumToPath`, `DVDChangeDir`, `DVDGetCurrentDir`, `DVDRead(Prio)`,
  `DVDReadAsync(Prio)`, `DVDReadAbsAsyncPrio`, `DVDGetCommandBlockStatus`, `DVDGetDriveStatus`,
  `DVDGetTransferredSize`, `DVDCancel(Async)`, `DVDGetCurrentDiskID`, `DVDCheckDisk`, `DVDInit`.
  The `DVDLow*` functions belong to the SDK code the port replaces.
- Every read checks that its destination is mapped, writable memory (`fzgx_platform_writable`,
  `svcQueryMemory` on the console) and refuses it otherwise: `DVD: read of N bytes at disc offset
  X into P refused: not writable memory`, then the frame chain. A destination the game computed
  wrong (a pointer cut to 32 bits) would otherwise reach the FS service, which on Ryujinx stops the
  emulator inside the service (`Not mapped` in `MapBufferFromClientProcess`) with nothing in the
  game's log (M-057).

## VI (`src/platform/vi/vi.c`)

- `fzgx_vi_init(pal_disc, refresh_hz)` sets the TV format the game sees: NTSC for a USA or JAP
  disc, EURGB60 for a PAL disc at 60 Hz (the default), PAL at 50 Hz if chosen in the launcher.
  `__OSTVMode` (the console's low-memory TV mode, which `dolphin/hw_regs.h` asks the port for) is
  PAL for a PAL disc whatever the refresh rate, NTSC otherwise.
- `VIWaitForRetrace` sleeps to the next boundary of a fixed-rate clock on the 40.5 MHz time base,
  with the CPU handed to the other game threads (`fzgx_os_block_begin/end`), as the console's main
  thread slept until the retrace interrupt. A late frame counts every boundary it missed; the clock
  never drifts. A renderer that presents on the real vsync replaces the clock with
  `fzgx_vi_set_waiter`.
- At each retrace, on the game thread: the game's pre-retrace callback, the switch to the frame
  buffer flushed since the last retrace (`VISetNextFrameBuffer` + `VIFlush`), the post-retrace
  callback, then the port's retrace hook (where the DVD and CARD completions will be pumped).
- `fzgx_vi_get_state` gives the renderer the current frame buffer, the black flag (`VISetBlack`;
  black from `VIInit` until the game turns the picture on), the TV format and the sizes from
  `VIConfigure`.
- `VIGetDTVStatus` reports a component cable, so the game may offer progressive scan;
  `VIGetNextField` is 1 in progressive mode and alternates otherwise; `VIGetCurrentLine` is
  computed from the time since the last boundary (525 or 625 lines).
- The prototypes come from the decomp's `dolphin/vi.h` (request M-009, fixed: `avsystem.c` passed
  the frame buffer address as `u32`).

## GX (`src/platform/gx/`), first part

F-Zero GX draws mostly through command streams, not through GX function calls: the game writes the
FIFO directly in a dozen files, and the models read from the disc carry display lists in the
console's command format. The port therefore decodes that format, the one place every draw goes
through; the renderer (TEV shaders, deko3d, its own thread) will consume the decoded draws.

- `gx_fifo.c`: the write-gather pipe. `fzgx_platform_gx_write_u8/u16/u32/f32` append the value
  big-endian to a growing buffer, as the console's pipe sent it to the GPU. Outside MWCC the decomp's
  `GX_WRITE_*` call these (`dolphin/gx_wgpipe.h`, request M-010, fixed). Eleven game files
  still store to the hardware address `GX_FIFO_BASE` themselves: request M-011.
- `gx_gp.c`: the command decoder. BP writes (with the `0xFE` mask register), CP writes, XF writes
  and the four indexed XF loads, display list calls, primitives (quads, triangles, strips, fans,
  lines, points). Vertices are decoded from the VCD and the eight VAT formats: position, normal
  (N, NBT, NBT with three indices: the binormal and tangent are kept, vector i of an NBT3 normal
  read i * 3 components into its own entry), two colours (565, 888, 888x, 4444, 6666, 8888), eight texture
  coordinates, matrix indices (from CP MATINDEX_A/B when the vertex sends none); direct or indexed (8 or 16 bits); integer formats scaled by their
  fraction bits. Array bases are host pointers set by the port, never the console's 32-bit
  addresses. An incomplete command at the end of the data is left for the next call, since the
  FIFO arrives in pieces. An unknown command or a missing array stops decoding with an error.
- `gx_texture.c`: GameCube textures to RGBA8: I4, I8, IA4, IA8, RGB565, RGB5A3, RGBA8, C4, C8,
  C14X2 (palettes IA8, RGB565, RGB5A3) and CMPR (DXT1 sub-blocks, big-endian colours, interpolated
  at 5/8 and 3/8, the transparent entry keeping the midpoint colour). Texture
  data is read as stored on the console (tiles, big-endian), so textures need no little-endian
  conversion. Components widen by repeating their high bits, as the hardware does. The tests check
  every format against an independent encoder, sizes that are not whole tiles included.

### TEV: one ubershader

deko3d has no run-time shader compiler: uam compiles GLSL when the port is built. The TEV
combinations the game will set are not known then, so the fragment shader is an **ubershader**
that reads the TEV registers from a uniform block and interprets them per pixel. Specialised
shaders for the frequent combinations can come later as an optimisation, never as a requirement.

- `gx_tev_core.inc` holds the evaluation, written in the subset common to C99 and GLSL 4.60 (ints
  and functions). `gx_tev.c` includes it as the reference model the host tests check
  (`fzgx_tev_eval`); the build appends it to `shaders/tev_pre.glsl` and `shaders/tev_main.glsl`
  to make `tev.frag`. The shader and the tested model are therefore the same code.
- Covered: 1 to 16 stages, colour and alpha combiners (all inputs, bias, subtract, scale, clamp,
  destination register), the eight compare modes, konstant colours and fractions, the four swap
  tables, TEV orders (texture map, coordinate, colour channel), the alpha test with its two
  comparisons and logic op, fog, indirect texturing, bump alpha and z texturing.
- Z texturing (`tev_ztex`, words 92-93, BP 0xF4-0xF5; encoding from the decomp's
  `GXSetZTexture`): the last stage's texel, plus the 24-bit bias, replaces the pixel's depth or
  is added to it, modulo 2^24. As an 8-bit depth the texel is its alpha (I8 / Z8 have the value in
  every component), as 16 bits alpha then red (Z16 stored like IA8), as 24 bits red, green, blue
  (Z24X8 like RGBA8): a model to check against console captures. Fog still uses the rasterised
  depth. A shader that writes `gl_FragDepth` loses early depth tests, so the build makes a second
  variant of the ubershader with `TEV_ZTEX` defined (`tev_z_fsh.dksh`, 138 registers) and the
  renderer binds it only for states whose z texturing is on (`fzgx_tev_ztex`). The game itself
  never enables z texturing (only `GXInit` disables it).
- Indirect texturing (`tev_texcoord`): each stage's coordinate is fixed point in 1/128 texel of
  its map (the size comes from TX_SETIMAGE0, words 84-91), as on the hardware. A stage whose
  indirect command (BP 0x10 + stage, words 65-80) is zero reads its map directly. Otherwise:
  - the indirect stage it names reads its own map and coordinate (IREF, BP 0x27) scaled down by
    2^n (BP 0x25-0x26), and gives S from alpha, T from blue and U from green;
  - the format keeps their low 8, 5, 4 or 3 bits; the bits above (5 at most) are the bump alpha
    the stage may select;
  - the bias adds -128 (8 bits) or +1 (other formats);
  - the offset is a static matrix times (S, T, U) (s1.10 entries, BP 0x06-0x0E) or a dynamic
    matrix (the stage's coordinate times S or T, >> 8), scaled by 2^(exponent - 17);
  - the stage's coordinate is wrapped (256 to 16 texels, or zero), then the offset and,
    optionally, the previous stage's coordinate are added. With `utcLod` the sampler takes its
    level of detail from the unmodified coordinate (`textureGrad`).

  Indirect stages beyond GENMODE's count read zero, and the recorder binds their maps with the
  stages'. Field encodings were checked against the decomp's `GXBump.c` and enums. Model choices
  to check against console captures: the bump alpha goes to all four components of the
  rasterised colour (channel 6 adds its top 3 bits below), and an indirect stage is read only
  when its result is used (a matrix or a bump alpha).
- Fog (`tev_fog`, after the alpha test, colour only) reads BP 0xEE-0xF2 from words 50-55 of the
  block: A and C as the top 20 bits of a float, B's mantissa and shift, the projection and the
  function, the colour. The encoding comes from the SDK's `GXSetFog`: in perspective the depth
  fraction is `a * 2^24 / (b_m - (z >> b_s)) - c`, in orthographic `a * z / 2^24 - c`, with `z`
  the 24-bit window depth. Linear uses the fraction; exp, exp2, backexp and backexp2 use base 2
  with a factor of 8, a model to check against console captures. The colour moves towards the fog
  colour by `round(fog * 256) / 256`.
- Arithmetic model: a, b and c are 8 bits, d and the registers signed 11 bits; the output keeps
  the last stage's result (whatever its destination) reduced to its low 8 bits. The rounding of
  intermediate fractions, a disabled texture reading 0 and the 8-bit output are the model's
  choices, to be checked against console captures.
- `fzgx_tev_pack` copies the BP registers into the uniform block (`fzgx_tev_uniforms`, 512 bytes,
  std140: 96 configuration words, then the colour and konstant registers). The colour and konstant registers share BP addresses 0xE0-0xE7 (bit 23 picks one), so
  `fzgx_tev_regs_bp` tracks them from the decoder's `bp_written` callback.
- No array is indexed by a run-time value in the shader: a first version did so and needed 18 KiB
  of scratch memory per warp, which deko3d never checks for a graphics shader. Registers are now
  scalars behind if-chains. `make shaders` runs uam without address randomisation (its output is
  then the same from build to build) and `src/tools/dksh_info.py --max-scratch 0` fails the build
  if scratch comes back. The shader uses 134 registers and 65 KB of code (128 and 56 KB before
  indirect texturing), the price of an ubershader; occupancy is to be measured on the console.
- `romfs:/shaders/tev_fsh.dksh` ships in the NRO.

#### Cross-check with Aurora

[Aurora](https://github.com/encounter/aurora) (MIT, `f77492f`, 2026-11-05) is a GameCube SDK
layer for decomp ports on WebGPU (Dawn) and SDL3. Neither exists on libnx, so it cannot replace
this layer, but its GX is a second reading of the same hardware. Compared on 2026-12-03:

- CMPR: it interpolates at 5/8 and 3/8 and keeps the midpoint colour in the transparent entry,
  as Dolphin does; `gx_texture.c` used DXT1's 2/3 and 1/3 and transparent black. Fixed to match.
- Indirect formats 5, 4 and 3 bits: Aurora keeps the *high* bits of each 8-bit component
  (`floor(v / 8)` and so on); `tev_texcoord` keeps the low bits (`v & 31`), as Dolphin's
  software renderer does. Kept, to be settled by a console capture.
- Fog: Aurora clamps the depth fraction to 0-1 *before* the exp/exp2/backexp functions,
  `tev_fog` clamps the result after them. They differ only where the fraction is outside 0-1
  (exp of a fraction above 1 gives up to 1 - 2^-8 against 1). Open, console capture.
- TEV combiner: Aurora computes in floats (`mix`, then bias and scale) and clamps the unclamped
  path to -4..4; the integer model here gives the same range (signed 11 bits) with the
  hardware's 8-bit rounding. No change.
- Bump alpha (masks 0xF8/0xE0/0xF0/0xF8, `BUMPN` widened to 0-255), compare modes and konstant
  selections agree.
- Fog range adjustment (BP 0xE8-0xED) is not modelled here: in the decomp only the SDK's
  `GXInit` calls `GXSetFogRangeAdj`, to switch it off.

### XF: the vertex ubershader

Same construction as the TEV: `gx_xf_core.inc` is written in the C/GLSL subset, `gx_xf.c`
includes it as the reference (`fzgx_xf_eval`), the build appends it to `shaders/xf_pre.glsl` and
`shaders/xf_main.glsl` to make `xf.vert`.

- Covered: position through the vertex's position matrix (XF 0x000-0x0FF), normal through its
  normal matrix (XF 0x400, normalised), perspective and orthographic projection (registers
  0x1020-0x1026; the output is GX clip space, perspective w = -z), both colour channels with
  separate colour and alpha controls (material and ambient from registers or the vertex, eight
  lights with diffuse none/sign/clamp, spot and specular attenuation), the eight texgens (ST or
  STQ, AB11 or ABC1, sources position, normal, binormal, tangent, texture coordinates 0-7,
  colour texgens) with the dual texture transform (normalise, post matrices at XF 0x500), and
  bump (emboss) texgens. Encodings were checked against the decomp's `GXSetTexCoordGen2`.
- Bump texgens: the source texgen's S, T, Q (computed earlier in the same vertex) plus the
  direction from the vertex to the light's position (view space, normalised) projected on the
  tangent for S and on the binormal for T. The binormal and tangent go through the normal matrix
  and are normalised, like the normal. Which vector offsets which coordinate, and the NBT3
  layout, are model choices to check against console captures. The game uses a bump texgen
  (`GX_TG_BUMP0` in `avdisp_mat.c`).
- Lighting is computed in floats, not in the console's fixed point.
- Choices of the model, to check against console captures: a vertex colour the vertex does not
  carry reads as white; the normal is normalised after the normal matrix.
- A matrix index the vertex does not send comes from CP MATINDEX_A/B (`gx_gp.c` fills it in), so
  the shader always reads per-vertex indices (`fzgx_xf_vertex.idx`).
- `fzgx_xf_pack` builds the uniform block (`fzgx_xf_uniforms`, 3,312 bytes: the four XF memory
  ranges, the registers, CP VCD low, the light count, then two words the renderer overwrites: 826
  the horizontal scale of perspective projections and 827 the point size in pixels). `fzgx_xf_vertex` (132 bytes: position, normal,
  binormal, tangent, colours, texture coordinates, matrix indices) is the vertex layout the
  shader reads.
- The light and texgen loops take their bounds from the uniform block: with constant bounds the
  shader compiler unrolled them and the vertex shader reached 200 KB of code; it is 67 KB, 62
  registers, no scratch memory.
- The TEV fragment shader now receives S, T and Q and divides by Q before sampling.
- `romfs:/shaders/xf_vsh.dksh` and `tev_fsh.dksh` ship in the NRO (`*_vsh` vertex, `*_fsh`
  fragment), with the diagnostic shaders `dbg_*`.

### Render path: recorder, frame queue, deko3d thread

- `gx_frame.c` sits on the decoder: each primitive's vertices are packed once in the XF vertex layout and
  an index list (32-bit, absolute into the frame's vertices) names the triangles (quads, strips with their winding,
  fans), the line strips' lines and the points; the renderer draws them indexed. A draw of a race frame packs about
  half the vertices the triangle lists did (68 499 drawn from 35 813 packed on Ryujinx at frame 3000), and the decoded
  draw cache keeps its vertices and its indices relative to them. Each draw has its state: TEV and XF uniform blocks, raster state (cull, z, blend/logic, write masks, viewport,
  scissor with its box offset; the offset, BP 0x59, moves the viewport as well: menus draw each item at the
  origin of its own offset), the texture maps the active stages read and the palettes loaded
  into TMEM. A state equal to the previous draw's is not stored again, and consecutive draws of
  one state and type merge. The raster state also carries the line width and point size (BP 0x22,
  sixths of a pixel). EFB copies (with their clear and the PE pixel format) are commands; a
  display copy ends the frame.
  Register encodings were checked against the decomp's GX library (the SDK swaps front and back
  culling when it writes GENMODE).
- `fzgx_fq` carries frames between the game thread (acquire, submit) and the render thread (next,
  release); a wait of the game thread goes through the OS layer's blocking hooks.
- `gx_dk.c` is the render thread (core 1). It owns the device, a 1280x720 swapchain, an EFB render
  target at twice the console's resolution (1280x1056, RGBA8 and Z24S8; `efb_scale = 1` in
  `config.ini` keeps the console's 640x528), a few large memory blocks
  (images, CPU-written data, shader code, commands; never a block per resource) and two frames in
  flight. Per frame: the vertices and each state's uniform blocks go into the slot's ring,
  textures not yet resident are decoded (`gx_texture.c`) and uploaded into a 96 MB pool with their
  sampler, then the draws run. Texture copies have their own 64 MB pool; 2048 descriptors are shared
  (decoded textures below 1536, copies above, the EFB and its depth last). A full pool is emptied
  and the frame's prepass recorded again (`gx_dk: decoded textures reset` / `EFB copy images reset` in the log);
  a reset of the decoded textures keeps the copies. A texture whose source bytes changed since it was
  decoded (animated or rewritten texels at the same address, size and format) is decoded again into
  its own slot and image, behind one full barrier per frame, unless the frame already drew it: the
  SELECT MACHINE screen otherwise took a new slot every frame and filled the 1535 slots in ~600 frames
  (3 min on Ryujinx). The game invalidates the texture cache every frame, so every resident texture a frame uses is
  checked again by hashing its source bytes (the whole mip chain and the palette): on the console about 336 contents and
  2.5 MB a frame, 3 to 4 ms of the render thread. The hash (`fzgx_tex_hash`) runs four independent chains (2.7 times the
  speed of the single chain it replaced on a x86 host, 3.7 against 1.4 GB/s; not measured on the console) and still reads
  every byte, so a changed texel is always seen. A reset in the middle of a frame keeps the uploads already recorded (the GPU
  runs them in order); clearing the command buffer there left the textures resolved after the reset
  empty. A display copy blits the copied EFB rectangle to the screen and presents; its clear clears the
  EFB rectangle. Texture and palette addresses are the console's; `resolve` turns them into host bytes,
  which are read only if the kernel reports them mapped and readable (`svcQueryMemory`): the address map
  can hand out a range past the memory the game really has (a texture object caught half written
  declares a size the heap does not hold), and reading it faulted the render thread on the console
  while hashing the source. Such a map draws as the white texel and logs `texture source ... is not
  mapped memory`.
- Every frame's command list writes a GPU timestamp at its start and its end (`dkCmdBufReportCounter`,
  read once the slot's fence has signalled; 614.4 MHz ticks). At most every 2 s the render thread
  logs `gx_dk: perf:` (frames and fps, slot wait, CPU recording time and GPU time, avg/max, worst
  interval, draws, vertices and copies per frame), and `gx_dk: slow frame` for a frame whose GPU or
  recording time passes 100 ms (20 lines, then one in 50), and `gx_dk: light frame` for a presented frame whose draws are under a quarter of the running
  average (40 lines, then one in 20; added for the owner's black frames of about 0.1 s in a race at EFB scale 2, where the 65 `perf:` windows of the console log of `56dfed3`
  showed no race window with an interval over 30 ms: the black frames are presented images, not gaps, so the line gives the frame number, its draws, vertices, copies and the
  interval since the previous image). "Recording" is wall time and includes the
  swapchain acquire, which blocks on the display: the next line, `gx_dk: render thread per frame:`, splits it
  (upload of vertices and uniforms, then the flush of their CPU cache, texture resolution, the command loop with its
  swapchain acquire, display copy and EFB copies, submit+present+flush). The game thread's `gx decode` time in
  the `vi:` line includes the wait for a free frame (`N of them waiting for the renderer`): only the rest is
  decoding. On the console (2026-12-06, boosted clocks, steady 30 FPS race frame: 853 draws, 89,000 vertices)
  the render thread spent 8.8 of its 16.6 ms copying the frame's vertices (132 bytes each) and uniform blocks
  (3,840 bytes a state), about 15 MB, into CPU-uncached memory (1.7 GB/s) while the GPU needed 13.4 ms: the GPU
  was not the limit. Those two ranges now live in `fr_mem`, a CPU-cached block that is flushed
  (`dkMemBlockFlushCpuCache`) before the GPU reads it; the line's `cache flush` figure is that cost. The SD file `frame_uncached` puts `fr_mem` back in uncached memory
  (no flush): an A/B switch for a GPU fault. A queue in error state (a GPU fault: `dkQueueAcquireImage` then aborts
  with 2359-0001, `diagAbortWithResult`) is logged by `render` right after the flush, before the next frame or before the display copy's acquire,
  with the last frame submitted. The SD file `gpu_profile` turns on a GPU profile: a GPU timestamp every few draws
  (groups of at least 16, at most 96 a frame, `PROF_GROUPS`), and each 2 s a least-squares fit of the groups' GPU time on
  1 per group, draws, 1000 vertices, shader switches, texture-set changes and EFB copies (`gx_dk: GPU profile …`:
  coefficient in µs × count a frame = ms a frame, and R2). It says what a frame's GPU time is made of; the
  timestamps slow the GPU a little, so use it for a diagnostic run only. Since `87c0908` the fit no longer has a per-group
  constant (its groups hold 16 draws each, so it was collinear with the draws, which is why the coefficients of the first
  run came out negative): every boundary between groups also reports the GPU's own counts of fragment and vertex shader
  runs (`DkCounter_FragmentShaderInvocations` and `DkCounter_VertexShaderInvocations`, cumulative 32-bit counters), and the
  regressors are the draws, 1000 vertex shader runs, 1M fragment shader runs, shader switches, texture-set changes and EFB
  copies; the "x N" of each term in the log line is its count a frame, so the fragment runs a frame say how many pixels the
  frame shades (the EFB at scale 1 holds 0.34 M). Console run of `a110fd5` (2026-12-07, system clocks: GPU 307 MHz, EFB scale 1,
  4:3 stretch, R2 0.76 to 0.90): in Green Plant: Intersection (st10, 39 race windows) the GPU spends 12.3 ms a frame, of which
  1.3 M fragment shader runs cost 10.1 ms (about 8 ns each: 82 %) and 30,000 vertex shader runs 2.4 ms (20 %); the draws
  themselves (700 a frame), the shader switches and the EFB copies come out at about zero, the texture-set changes at 2.2 ms.
  In Mobius Ring (st11, 8 windows) 2.5 M fragments cost 12.3 ms of 15.3 (about 5 ns each). The frame shades 3.8 to 7 times the
  EFB's pixels, so the GPU is limited by fragments (overdraw and the cost of each), not by vertices, draws or state changes.
  One frame in 300 (`PROF_SAMPLE_EVERY`) is now profiled draw by draw instead of in groups: a boundary after each draw
  (GPU clock, fragment shader runs, samples passed by the depth test), and the log gives that frame's totals (fragments shaded
  and passed, those with the depth test off, with blending and without depth write) and the 12 TEV configurations (hash of
  the state's TEV words, z test/write, blend, cull) that shade the most fragments (`gx_dk: draw profile frame N`). On Ryujinx
  the fragment counter reads 0 and the samples-passed counter works. Console run of `a08643d` (st05, st14, st17, st29, 59 sampled
  frames; hashes change from frame to frame, so only the shape is reliable): a race frame shades 1.0 to 1.7 M fragments and 90 to
  95 % of them pass the depth test, so early depth rejection is not wasting much; none of them has the depth test off (the frames
  with 2 to 3.5 M fragments, 2 to 2.6 M of them with the test off, are the menu and results screens); the 12 biggest TEV
  configurations of a frame hold 70 to 80 % of its fragments, each draw covering 30 to 60 % of the EFB (the track, the sky, the
  machines), at 5 to 17 ns a fragment (a 17 ns one: 92 k fragments in 1.55 ms). At 307 MHz 10 ns is 3 GPU cycles for 256 lanes,
  about 800 lane-operations a fragment, which looked like ALU work; the next run (below) shows it is not. The log line now also gives each configuration's TEV stage and texture counts, whether the
  ubershader was bound, the blend factors and the nanoseconds a fragment, to see what a stage costs. Console run of `bbf150e`
  (425 configurations of 5 or more k fragments, no ubershader among them): 89 % of the fragments run one-stage shaders (one
  texture: 26.4 M of the 29.6 M sampled, at 5.5 ns each; two stages 7.5 ns; four stages 14.6 ns), and a weighted fit gives
  ns a fragment = 0.8 + 0.65 per TEV stage + 1.5 per texture + 2.1 for a depth-writing draw + 1.2 for a blended one + 0.7 for
  front-face culling (R2 0.40, 365 configurations). Same shader class (one stage, one texture, blended): 4.5 to 4.8 ns without
  depth write, 6.1 to 7.8 ns with it. So the stage count, the ALU part, is the smallest term; 52 % of the draw time is in
  depth-writing draws, and 88 % of all fragments are drawn with blending on although most of them belong to opaque surfaces
  (the game sets SRC_ALPHA / INV_SRC_ALPHA nearly everywhere). The costs are those of the raster operations and the texture
  fetch. To see which, the file `draw_filter` now takes `ab noblend`, `ab nozwrite` or `ab nocolor` (every other perf window
  runs with blending, depth writes or colour writes off for every draw: the image is wrong on purpose, the GPU time that falls
  is what that part costs; the perf line says `[blending off]` or `[blending as the game set it]`). Console run of `7fd6bda` with
  `ab nocolor` (Port Town: Aero Dive, st07, 33 race windows): GPU 9.27 ms a frame with colour writes as the game set them
  (16 windows, 1,044 draws, 105 k vertices) and 10.15 ms with them off (17 windows, 1,115 draws, 112 k vertices: the scene
  differs a little from window to window, and the time follows its vertices), so the colour raster work, the framebuffer read and
  write and the blending, costs nothing measurable: the GPU is bound by the fragment shader. Code size says the same: the
  specialised TEV shaders hold a median of 6,144 bytes of code and 13 registers; a shader of one unrolled stage still has 4,352
  bytes (about 408 instructions), then 480 (two stages), 600 (three), 696 (four), 816 (six), so a stage is about 70 instructions
  and the rest, about 340, is paid by every fragment. At 256 lanes and 307 MHz 408 instructions are 5.2 ns a fragment, which is
  what the draw profile measured (5.5 ns for one stage and one texture). Taking pieces out of a one-stage shader of the pack
  (uam, code bytes): with the `tev_fog()` call 4,096, without it 3,072, so fog, when the key enables it (linear: an integer
  subtract and shift, a float divide, the clamp, three colour mixes), is a quarter of the code; with the final colour made
  constant 3,584 (the stage itself is 512); alpha compare and z texturing cost nothing in this key. The levers are therefore the
  instruction count of the TEV core (fog first, then the fixed part of `tev_stage`: the rasterised colour rounded to integers,
  the texture sample converted to 8 bits, the final conversion), checked against the C reference with the self-test images, not
  the draw count or the colour raster state. The `ab nozwrite` and `ab noblend` runs were not needed for that and are not run.
  The fog code turned out to be in every shader, fog on or off: a specialised shader reads a partly specialised word (GENMODE's
  stage counts, the alpha compare's functions and logic, the fog mode, the z texturing mode) as `(tev_word(i) & ~mask) | key`,
  and uam cannot see that a field inside the mask does not depend on the uniform, so `fsel != 2 && fsel < 4` stayed a run-time
  test and the whole fog block, the alpha functions and the z texturing were compiled in (a one-stage shader without fog: 3,648
  raw bytes, 2,496 with the call removed). The core now reads those fields through `TEV_STRUCT(i)`: the word itself in the
  ubershader and the C reference, a pure constant of the key in a specialised shader (`tev_key_spec`, `tev_spec.py`; only fields
  inside the mask are read that way, `tests/test_tev_spec.py`). Raw code of four sample shaders: 3,648 to 1,024, 3,904 to 1,984,
  3,200 to 1,408, 3,904 to 1,920 bytes; the pack of 1,008 shaders went from 6.7 to 4.4 MB, the median code from 6,144 to 3,584
  bytes (registers unchanged, median 13). On Ryujinx the A/B capture pairs (ubershader first, then the specialised shader,
  `capture_frames` `20 ab`) show the same differences as the previous pack in the race frames (about 1,000 pixels of 57,600 in
  frames 400 to 640, 3 to 11 later; the frames that differ widely are screen transitions, where the two passes see different
  frames), so the folded shaders draw what the others drew (a few tens of pixels differ more than before at frames 660 to 700, 42 to 47
  against 3 to 6 of 57,600, which float rounding of the fog maths in the differently folded code explains; the ubershader and
  the specialised shaders already differed by about 1,000 pixels there). The XF vertex shaders had the same flaw: a register
  kept in part (the colour and texgen counts, the dual transform controls, VCD low's colour bits) was merged with the uniform
  and its off options stayed compiled in. A specialised XF shader now gets such a register's masked bits as a pure constant
  (`gx_xf_spec_mask.inc` says the shader reads only those bits): code of twelve sample shaders 1,344 to 1,024, 3,200 to 1,856, 12,416 to 10,944
  bytes and so on (20 to 45 % less), the pack of 322 shaders from 2.2 to 1.6 MB, median code 4,096 bytes. Console run of `37f9660`
  (Big Blue: Drift Highway, st14, 59 race windows, every debug option off, system clocks, EFB scale 1, 4:3 stretch): the GPU
  needs 8.8 ms a frame (13.9 before, 62 k vertices, 885 draws), 59.1 fps drawn (56.4), 2.1 % of the frames not drawn (5.3 %), the
  decode thread busy 1,034 ms in 2 s (1,084): a 37 % cut of the GPU time from smaller shaders alone, with nothing else changed.
  What a stage costs now (code of the pack, median bytes: one stage 1,792, two 2,816, three 3,840, four 4,608, five 5,248;
  fog adds about 500): about 1,000 bytes, 90 instructions, a stage, and about 170 instructions a shader whatever its stages.
  Taking pieces out of sample shaders (uam, raw code bytes): the divide of S and T by q (`tev_st`, 12 instructions) is the
  largest single piece, 128 bytes a texture read (384 of a three-stage shader's 3,000); the 8-bit rounding of the texture
  sample 0 to 128 bytes; the rounding of the rasterised colour, the lod gradients and the final conversion nothing measurable.
  The vertex shader writes q = 1 for a 2x4 geometry texgen, so the divide is now compiled only for the texgens that can have
  another q: word 94 of the TEV configuration (bit i: texgen i is STQ, a bump texgen, or a matrix texgen whose dual-texture post matrix can give another q), which the frame recorder sets
  from the XF registers (`state_from`), is part of the specialisation key (mask 0xFF), and `tev_st` reads it through
  `TEV_STRUCT`. The keys already collected have word 94 at 0, which is right for every state with plain texgens; a state with a
  projective one logs a new key (and draws with the ubershader until the next pack: 4 on the first Ryujinx run). Code of the
  pack: median 3,584 to 3,328 bytes, mean 3,729 to 3,400 (a version that tested the bit at run time instead made it 4,352 and was
  dropped). Ryujinx A/B pairs: 12 of 15 identical, the others a screen transition and 18 and 42 pixels of 57,600. The console's
  GPU time is not measured yet.
  Console run of this build (`df0cec1`, 2026-12-08, 4:3 stretch, EFB scale 1, system clocks, `gpu_profile` and `state_stats` on):
  st01's demo ran at 60 fps, st10 at **4.6 fps** (GPU 213 to 226 ms a frame, 1,416 draws, 92,000 vertices). The draw profile of
  frames 1650 and 1950 shows draws marked UBERSHADER at 238 to 625 ns a fragment against 1 to 6 ns for the specialised ones
  (36 and 40 ms for a single draw each), and the log holds 74 new TEV keys, **all with word 94 equal to 255**. The recorder's test
  was wrong: `bits(tg, 4, 7)` takes 7 bits (4 to 10, the type and part of the source row), where the vertex shader's
  `xf_bits(g, 4, 7)` has 7 as a mask (3 bits), so the flag was set for every texgen whose source was not the position (the usual
  texture coordinate rows 5 to 12), and no state matched the collected keys (word 94 at 0). With the word at 0, all 74 keys are
  already in the pack: the pack had no gap. The flag now follows the vertex shader exactly: STQ bit, bump type 1, or a matrix texgen
  with the dual-texture transform on (XF register 0x12 bit 0) whose normalisation bit is on or whose post matrix row 2 does not
  give 1 from (s, t, 1, 1). A first correction that flagged every texgen as soon as the transform was on still gave 255: the game
  switches it on with identity post matrices, which keep q at 1. The test covers the source rows, the colour type, and the
  dual-texture cases (nothing loaded, identity, normalisation). The test of the flag had only tried the other bits of the
  register, which is why nothing caught it. The 52 keys merged from the Ryujinx run came from the bug and are removed; with the
  corrected flag the Ryujinx story-intro run logs 82 TEV keys (word 94 from 2 to 15: texgens 1 to 3 that are STQ or bump), which are
  real and merged (1,090 TEV keys). Ryujinx A/B (`20 ab`, 38 pairs): 15 identical, the others 1 to 1,263 pixels of 57,600, the same
  size as the build before the word 94 (`new_struct2`: 47 of 100 identical, up to 1,047 pixels), which is the usual difference
  between the specialised and the generic shader.
  Console run of the corrected flag (`be2b350`, 2026-12-08, no debug option, system clocks, the GPU at 307.2 MHz all along):
  st10 twice at 6.5 to 8.8 fps, 114 to 154 ms of GPU a frame for only 180 to 335 draws and 20,000 to 36,000 vertices, and 97
  TEV keys logged (word 94 from 2 to 15: texgens 1 to 3 that are STQ or bump). Zero word 94 and the 97 keys fall to 64 distinct
  ones, all in the pack: the pack lacked their exact keys because the flag now makes a real projective state a different key,
  and each such state drew with the ubershader (250 to 600 ns a fragment, against 2 to 6). Two changes: the 97 keys are merged
  (1,187 TEV keys), and a state whose key is not in the pack is now looked up a second time with word 94 at 0xFF (the divide
  compiled for all eight texgens, which gives the same pixels since x / 1.0 is exact), and only then drawn with the ubershader.
  `tev_spec.py build` adds that variant for every key whose word 94 is 0 (`with_fallbacks`; tested): the pack holds 2,195
  shaders, 8.5 MB (1,090 before), the NRO 16.4 MB. The log's last line counts the states drawn with the variant. Ryujinx with a
  pack lacking the projective keys (1,008 keys and their variants): 112 unknown keys logged, no draw marked UBERSHADER in the
  draw profiles, A/B 52 of 100 pairs identical (47 of 100 before the word 94). `make` does not rebuild the pack when only
  the key file is older than it (a test build with another `TEV_KEYS` left a 2,016 shader pack in place): touch the keys file.
  Console run of the build with the fallback (`543013b`, 2026-12-08, every debug option off, system clocks, EFB scale 1, 4:3
  stretch; st09, st10 and st14, windows with 300 draws or more and 20,000 vertices or more): st10 57.2 fps and 7.0 ms of GPU a
  frame (41 windows, 665 draws, 61 k vertices; 4.6 fps and 213 to 226 ms with the first flag, 6.5 to 8.8 fps with the corrected
  flag), st14 56.3 fps and 7.9 ms (33 windows, 980 draws, 65 k vertices; 8.8 ms, 885 draws and 62 k vertices before the flag
  changed, in a differently chosen set of windows), st09 49.1 fps and 9.7 ms (5 windows, 872 draws, 72 k vertices). The windows
  below 54 fps are the fly-over intros (1,400 to 1,650 draws, 94 k to 103 k vertices): the render thread's recording takes 15 to
  16 ms there against 9 to 10 ms of GPU, so they are bound by the recording, not the GPU. The log holds 220 unknown exact keys
  (served by the all-divides variant: no sign of the ubershader in the frame times); the run ended without the closing line of
  the pack (the count of states served by the variant). Merged with the 19 of a Ryujinx run: 1,426 TEV keys, 323 XF, a pack of 2,434
  TEV shaders (8.1 MB of code) and 323 XF. Ryujinx with that pack: A/B 53 of 99 pairs identical, no fault.
  The intro fly-overs (st10 and st14, `543013b`; 1,440 to 1,650 draws, one state each, 94 k to 103 k vertices, 45 fps and 23 to 31 %
  of the frames not drawn) are not bound by one thread: the game's main thread works 14.4 to 15.2 ms a tick (91 % of it busy),
  the decode thread 1.3 to 1.4 s in 2 s, the render thread 14.5 to 15.3 ms (upload 2.3, textures 4.8 with 396 contents hashed a
  frame, 4.4 MB, command loop 6.5, about 4.4 us a state); the three cores are near full, so any of them alone gains little. Two
  render thread costs were reduced in this step, without changing what is drawn. (1) The hash of a specialisation key was FNV-1a
  over the bytes: 384 multiplies in a chain for a TEV key, about 2 us at 1 GHz, paid at every state whose configuration differs
  from the previous one, that is most of the command loop's 4.4 us a state if the estimate holds. `gx_spec_hash.h` now has four
  lanes of xor-and-multiply over the words (24 multiplies a lane), folded and avalanched; `tev_spec.py` computes the same
  (`key_hash`), the pack is version 2, and the readers still accept the version 1 hashes of old logs and keys files, which
  they rehash (tested), so no key was lost; C and Python are pinned to the same two vectors. (2) The content hash of a
  texture (revalidated once a frame for every texture used after an invalidation) runs on four 128-bit vectors (16 lanes of 32
  bits: NEON on the console, SSE on the host, GCC vector types) instead of four chains of 64-bit multiplies; every bit of
  every size from 1 to 260 bytes is tested to change it. The log's `render thread per frame` line now says how much of the
  textures' time is hashing and how much of the command loop is shader lookups, so the next console run says whether the
  estimate held. Ryujinx with the new hashes: pack of 2,434 shaders loaded, 25 unknown TEV keys (the story intro varies
  between runs), A/B 46 of 94 identical, no fault.
  Console run of `8a35194` (2026-12-08, every debug option off, 4:3 stretch, EFB scale 1; st10 and st14, same windows as above): the
  recording falls from 7.3 to 5.6 ms (st10, 41 windows) and from 9.5 to 6.6 ms (st14, 44 windows); in the windows of 1,200 draws or more
  from 14.7 to 10.4 ms (st10, 4 windows, 1,416 draws) and from 13.3 to 10.7 ms (st14, 4 windows, 1,550 draws). Per frame in the first
  heavy window: command loop 3.4 ms (6.5 before; shader lookups still 2.0 of it, about 1.3 us a state: the key is built, then
  hashed, so the hash was not the whole cost), textures 4.2 (4.8; hashing 2.6, then 1.8 to 2.1 in the next windows: 4 to 5 MB in
  2 ms is about 2 GB/s, which looks like the reads from memory rather than the arithmetic: not measured apart), upload 2.2, flush 0.9. The fps
  barely moves where it was low (st10 57.2 to 57.5, st14 56.3 to 58.6 over all the windows; the heavy ones 43.9 to 47.6 and 49.2 to
  46.1) because the render thread is no longer what holds the pace: the game's main thread still works 14.2 ms a tick with 36 of
  120 frames not drawn, and the decode thread's 1.56 s in 2 s includes its waits for the renderer (the profile line of a
  `gpu_profile` run gives its own work: 4.2 ms in a 12,000-vertex frame, the rest waiting). The next lever is the game thread, which
  needs a profile of its own. 61 new TEV keys (36 from this log, 25 from a Ryujinx run) are merged: 1,487 TEV keys.
  CPU profile of the game's threads (debug option `cpu_profile`, `src/launcher/nx_cpuprof.c`; asked for because the intro fly-overs
  are held by the game's main thread, 14 ms a tick, and the decode thread's busy time includes its waits): a thread, at priority
  0x24 on core 2, pauses the game, decode and render threads in turn about every 2 ms each (`svcSetThreadActivity`, then
  `svcGetThreadContext3`, the calls the stall watchdog already makes), reads pc, lr and, where the kernel says the memory is readable
  (`svcQueryMemory`), the return addresses of the first two frame records, resumes the thread and counts the tuple in a fixed table
  (`cpuprof_table.c`, host-tested); nothing is logged or allocated while a thread is paused, since it may hold the log's mutex or a
  newlib lock. About 4,000 to 5,000 samples a thread every 10 s; each window logs the 40 most counted tuples as `elf+0x...` offsets
  (`cpuprof <thread>: <n> pc ... lr ... ra ... ra2 ...`, the image address on its first line). `python3 src/tools/cpuprof_report.py
  --elf <fzerogx_game.elf of the same build> <log> [--thread game] [--lines 12]` names the functions with `nm` (the sizeless libnx
  svc stubs run to the next symbol), and gives the share by function (where the pc is), by function and caller, by call chain, and with
  `--lines` the source lines of the hottest pcs (the ELF is `nx/fzerogx_game.elf` in the build directory; keep the one of each hand-off
  NRO). A thread that waits shows at its wait (`svcSleepThread <- VIWaitForRetrace` is the game thread idle until the retrace,
  `svcWaitProcessWideKeyAtomic <- ... <- flush_async` the game thread blocked in a flush), so work and waiting tell apart. The
  sampling costs the paused thread a few tens of microseconds each time (under 1 % of it), which is why it is a debug option.
  Ryujinx (60 s, `Config.json` restored): 565 lines with the chain, the game thread 71.6 % in `VIWaitForRetrace`, 9.6 % in `flush_async`
  and 6.8 % in `fzgx_os_block_end`: the tool works there, the shares of the emulator mean nothing for the console.
  Console run of `0be5d69` (2026-12-08, `gpu_profile` on, debug mask 0x4: the option asked for, `cpu_profile`, is bit 10 of the
  view and was not switched on, so the log has no `cpuprof` lines; st14, st10, st14): the decode profile of the heavy intro windows
  (1,300 to 1,600 draws, 49 k to 58 k packed vertices a frame) gives the decode thread's own work, with its waits for the renderer
  at 0.0 to 0.5 ms: 16.1 to 19.9 ms a frame, 12.0 to 13.6 in the lighter ones. Per frame in the st10 window: vertex decode 4.0, state
  build 2.2 (1,452 builds, 1,431 of them new states), pack 1.7, format 1.1, BP 0.9 (23,800 writes), XF 0.8 (5,300 words), cache hit
  copy 0.7, cache lookup 0.5, state compare 0.5, and 3.1 ms of "other" (the command loop around the leaves, 8,600 GX draws a
  frame). The thread is busy 1.2 to 1.5 s of every 2 s at 40 to 44 fps drawn, so at 60 fps drawn it would need 1.95 s: it has no
  room left, which is why the render thread's savings did not show in the fps there. The game thread's 13.5 to 14.9 ms a tick
  (`vi:` thread 0, 31 to 46 of 120 frames not drawn) is still unexplained: work and blocking in a flush are mixed in it. 11 new TEV
  keys merged (1,502).
  First console run of the CPU profile (`0be5d69`, 2026-12-08, debug mask 0x400, st09, st14, st10, 32 windows of 10 s at about
  4,900 samples a thread): in the heavy st14 intro window (1,349 draws, 44 fps) the **game thread** spends 27.0 % of its samples
  blocked in `flush_async` on a condition (`svcWaitProcessWideKeyAtomic <- ... <- flush_async`), 23.2 % asleep to the retrace
  (`svcSleepThread <- VIWaitForRetrace`) and the rest, about half of its time, working, spread over many small functions (the biggest
  1 % each: `fn_1_4EDAC`, `set_su_scale`...); in the st10 window (888 draws, 49 fps) 22.2 % blocked in `flush_async` and 38.1 % asleep.
  The **decode thread** waits for work (`svcWaitProcessWideKeyAtomic <- ... <- decode_main`) 34.6 % and 53.8 % of the time, the **render
  thread** 57.7 % and 69.6 % (its work: `hash_part` 7.9 %, `memcpy` 6.4 %, `render` 4.2 %, the cache flush 3.5 %). So no thread is busy
  all the time at 44 to 49 fps: the game blocks while the decoder works through a burst of flushes (the job queue held 4, about one
  frame's flushes), then the decoder starves while the game computes, which is a bubble in the pipeline and not a lack of CPU, and
  the frame skip then reads the game's lateness. The queue now holds 16 jobs (`JOBS`, `gx_game.c`; `BACKLOG_JOBS` follows it) and the
  `vi:` line says how long the game thread was blocked by a full queue and how many times
  (`game thread blocked in a flush by a full job queue: X ms, N times`): to be measured on the console. The game's own draw-done wait
  (`GXDrawDone` and the flag spin at the end of its loop) still keeps it at most a frame ahead of the decoder, so more jobs only smooth
  the bursts within a frame. `cpuprof_report.py` now gives its shares of all the samples (the log keeps the most counted tuples of a
  window, 57 to 91 % of them) and takes `--from` and `--to` log times to look at one window.
  Console run of `a0e8956` (16 jobs, 2,542 TEV shaders, `cpu_profile` on, 8 min, st08/st14/st10/st38): the intro fly-overs of st14 and
  st10 (1,429 to 1,575 draws) now hold 53 to 60 fps (recording 11.2 ms, GPU 9 to 13 ms, no slot wait), against 44 to 49 before, and
  the menus and the races stay at 60. The counter of the blocked game thread could not be read: the logger's 512-byte line cut the
  `vi:` line before it (raised to 1,024 bytes). The run ended in st38 at 18 to 30 fps with only 233 to 353 draws and a GPU time of 53
  to 57 ms: 24 TEV keys that appear for the first time (merged, 1,558 keys) fall back to the ubershader (11 of them appear 8 s before the slowdown), which is fragment-bound: the likely cause, confirmed by the next run.
  Console run of `85953e2` (the 24 keys in the pack, logger at 1,024 bytes, 7 min, st29 then st38): the game thread was never blocked
  by a full job queue (`0 ms, 0 times` on every `vi:` line, so the 16 jobs removed the 27 % of the intro fly-overs), the median is 60
  fps, and st38 now runs at 60 fps with 247 to 315 draws and a GPU time of 7 ms where the ubershader gave 55 ms. 15 more TEV keys
  appeared (st29, st38; merged, 1,573 keys). The run ended 42 s into the st38 race with a data abort in `lbl_8006D7DC`, whose
  argument `fn_1_DE9C4` takes from `arg0->unk_16C`, a float there (M-144, open). The log's crash report (registers and frames) is
  how it was resolved against that build's ELF.
  The owner heard the music quieter than the effects in a race, the effects clipping. The log now carries an `ax:` line every 2 s
  (`fzgx_ax_take_stats`, `ax.c`): per voice class, the stream voices (the ADX music, `AXRNA`) and the normal ones (effects), the
  most voices running, the mean and the peak of what each adds to the main bus left and right, then the main bus peak and the
  number of output samples the clip cut. The levels in the owner's next log say which class is off, instead of a guess.
  The first logs showed no stream voice at all and at most three normal ones in a race, with a single voice adding up to 48,468 to the bus (above full scale: its
  envelope and mix volumes exceed unity) and 8,000 to 12,000 of 38,400 output samples clipped in 2 s: the ADX music is not of the "stream" type here, so the classes
  cannot tell it from the effects. An `ax voices` line now follows the `ax:` line: the eight loudest voices of the window one by one (slot, sample format ADPCM / PCM16
  / PCM8, type, source ratio, envelope volume, main bus left and right volumes, frames run, mean and peak), whence the music (long-running PCM16 voices, probably a
  left / right pair) and the effects' gains can be read apart (`fzgx_ax_voice`, host-tested).
  The race log of build `f26323e` (2026-12-08) reads it: the music is two PCM16 voices (ratio 1.378, envelope 0x32f5, hard left and hard right at unity, peak about
  13,000), the effects are 20 to 30 ADPCM voices whose main bus volumes sit at 0xFF65 on both sides (the +6 dB clamp of `MIX`) with peaks of 39,000 to 52,000, a main bus
  peak of 143,000 to 186,000 and 18,000 to 30,000 samples clipped per 400 frames. Fader, pan and span can only add up to the clamp if one of the game's arguments is
  out of range (the fader tables of `sasnd` are -900 to 0 and `region->fader` is a `u8` that indexes 16 entries), so a `mix at the +6 dB clamp` line now lists the raw
  `MIXInitChannel` / `MIXUpdateSettings` arguments (mode, input, aux sends, pan, span, fader, summed level) of the first six voices of each window that reach it
  (`fzgx_mix_take_hot`, `mix.c`, host-tested).
  The line found it on the console (build `cb1b825`, 2026-12-08): the voices at the clamp had `fader 65446` and `65506`, that is 0xFFA6 (-90) and 0xFFE2 (-30) read as
  unsigned. `sasnd` declares `MIXSetFader` (and `MIXSetPan`, `MIXSetSPan`, and `MIXInitChannel`'s pan and span) with `s16` parameters, AArch64 leaves the upper half of such
  an argument unextended, and the port's MIX read a full `s32`: every negative fader became about +6,500 tenths of a dB and sat at the +6 dB clamp. `mix.c` now cuts those
  four arguments to 16 bits (host test: a zero-extended 0xFFA6 ramps the voice down, and no voice is reported at the clamp).
  Confirmed on the console (build `56dfed3`, 2026-12-08, owner's race): 65 windows of 2 s, main bus peak at most 32,236 and no sample clipped, against a peak of 313,151 and 1,291,301
  samples clipped over 99 windows of the earlier log (`f26323e`); no `mix at the +6 dB clamp` line at all. The effects' main bus volumes now read 0x1fc9 to 0x4027 (about -6 to -12 dB)
  and the music's two PCM16 voices keep unity with a mean |s| of 2,300 to 3,600, level with the loudest effect voices (1,500 to 3,800). The `mix at the +6 dB clamp` line stays as a guard.
  The debug option `keep_logs` (launcher, "Keep each run's log as fzerogx.log.N (always)"; or an SD file of that name) makes each
  start rename the previous `fzerogx.log` to `fzerogx.log.1`, then `.2`, `.3` and so on (the lowest free number; 40 kept, the oldest goes
  after that; a log under 8 KiB, a visit to the menu that never started the game, is not kept), so that a session of tests leaves one
  file a run to copy at once; `make spec-keys LOGS="crash/fzerogx.log*"` (patterns are allowed) merges them all. It is read from
  `config.ini` before the log is opened, so set it to `always` (a `once` is used up by the Start that follows). Host test of the
  rotation (`test_log_rotate`); on Ryujinx three runs left `fzerogx.log`, `.1`, `.2` and `.3` as they should.
  First console run with it (2026-12-06, boosted clocks, 4:3, build `3d72ce6`): the fit explains little (R2 0.06 to 0.5,
  negative draw and texture-set coefficients), so it does not apportion the GPU time; the per-thread figures do. In the
  29-bot race (1,340 to 1,450 draws, 114,000 to 117,000 vertices, steady 30 FPS) the GPU needs 16.3 ms, just under the
  16.6 ms of a refresh, while the render thread records for 22.3 ms (upload 7.6 + flush 0.8, textures 9.1, command loop
  4.7) and the game thread works 23 to 24 ms, of which about 20.5 ms is GX decoding (1,230 ms in 2 s): in boost the race is
  limited by the two CPU threads, then by the GPU. A second 30 FPS plateau (1,483 draws, 102,000 vertices, 2 EFB copies, a
  scene not identified) is GPU-bound: GPU 27.5 ms for 20.5 ms of recording. The 9.1 ms of texture resolution came from
  `texture_handle` scanning every resident slot (1,046 at the time) for every map of every state; the slots are now
  found through a hash of the fields they must match (address, size, format, palette, sampler), with the slot order and
  so the choice of slot unchanged, and the render thread line is followed by `gx_dk: texture lookups per frame:` (calls, slots
  compared, contents hashed and their bytes). On Ryujinx (the story scenes, 500 draws) the texture phase went from 27 ms
  to 4 ms with about one slot compared a call and the same images; the console figure is not measured yet. The upload
  (7.6 ms: about 15 MB of vertices and uniform blocks a frame) and the GX decoding are the next two costs.
  The same SD file `gpu_profile` also times the game thread's decode (`gx_gp.h`, `fzgx_dp_*`): each 2 s, after the
  `vi:` line, `gx decode profile per frame` gives the run's milliseconds a frame split into the wait for the renderer,
  the draw cache sweep, the vertex format, the gather of indexed attributes, the cache lookup, the cache-hit copy, the
  vertex decode, triangulation, the state build (`state_from`) and its compare and copy, the vertex packing, the cache
  insert, and the BP, XF and CP writes (with their counts), then `other` (what no bucket covers), the draws, cache hits,
  vertices decoded and packed, and what the timers themselves cost (a begin and end pair is measured when the profile
  starts: the clock is `cntpct_el0`, 19.2 MHz). The buckets do not overlap: a display copy runs the wait and the sweep
  inside a BP write, and those are taken out of the BP time. `make bench-gx-decode 1400 100 30 0 1` prints the same
  buckets on the PC, for a synthetic frame that the draw cache serves almost entirely (1,353 hits of 1,400 draws).
  First console figures (2026-12-06, boost, build `01ec86b`, the 29-bot race, 30 FPS): the game thread decodes for 21.9 ms
  a frame (24.8 ms of work with the game itself) for 13,500 draw commands of about four vertices each, which the
  renderer merges into 1,350 GPU draws: vertex decode 9.1 ms (58,000 vertices, 157 ns each), vertex packing 2.8,
  vertex format 2.7 (about 200 ns a draw: ten divisions for the fixed-point scales and a 400-byte memset), state build 1.4
  and compare+copy 1.0, cache-hit copy 1.3 (the cache serves only 374 of those draws), gather 0.6, lookup 0.4, BP 0.3
  (14,900 writes), other 1.9. The render thread (15.4 ms after the texture lookup change) and the GPU (15.5 ms) are
  just under a refresh there; the game thread is the limit, and in the garage-like scene at 12 to 18 s (GPU 7.5 ms,
  130,000 vertices) it is the only one. `gx_gp.c` now keeps, per VAT, the parsed format, the vertex's stream size, the
  gather operations and the template vertex while the seven CP registers they come from are unchanged, and decodes a
  vertex through a short list of operations built with them (`vfmt_entry`, `decode_vertex_fast`); `decode_vertex` stays
  as the reference, and the host tests are built with `FZGX_GP_VERIFY`, which decodes every vertex both ways and stops on
  a difference. On the PC (13,000 draws of four vertices) the format went from 3.3 to 0.8 ms and the vertex decode from
  7.9 to 4.1; on Ryujinx the same buckets from 10.2 to 2.4 and 74 to 33. The console figure is not measured yet.
  The vertex decode then went straight to the layout the recorder stores (`fzgx_gp_pvertex`, which `fzgx_xf_vertex` now is;
  `draw_packed` in `gx_gp.h`): the program of a format has one converter per attribute (`cvt_fn`: the component format and
  count fixed, so no switch per component) and the byte offset it writes at, the arrays of the indexed attributes are looked
  up once for the draw, the matrix indices are written as bytes of `idx`, and the 132-byte decoded vertex, its copy of the
  template and the separate packing pass are gone: the recorder copies the draw's vertices from the decoder's buffer in one
  `memcpy`. `fzgx_gp_vertex_pack` (moved from `gx_xf.c`) stays as the reference and for the NBT3 draws, `decode_vertex` as
  the check of `FZGX_GP_VERIFY`, and `test_gx_gp` now runs every stream through both paths and compares the packed vertices.
  On the PC (13,000 draws of four indexed vertices, three runs of each build) vertex decode + pack went from 6.2 to 3.9 ms a
  frame (decode 3.7-4.0 to 2.6-2.9, pack 2.1-2.5 to 1.1-1.3); the 7 self-test images on Ryujinx are identical and the story
  run draws the race for 150 s (frame 3,600) with no fault. Console run of `ce31fda` (st14, every debug option off, 37 race windows, no profile): the decode thread busy 1,182 ms in 2 s against 1,242 before (`570bb72`), 6.3 % of the frames not drawn against 8.6 %, 56.8 fps drawn against 54.5; st09, not measured before, gives 1,316 ms, 15.6 % and 49.7 fps. 2 new TEV keys and 7 XF keys came from the same log (1,007 / 317).
  State build (the decode thread's `state build` 1.9 ms and `state compare+copy` 1.3 ms a frame on st14, for about 1,100
  builds): a PC microbenchmark of the parts puts the whole of one build at about 230 ns (the TEV pack 40-65, the raster 15,
  the textures 7 each, the XF block pack 70-85 for its 3,312 bytes, the state's compare and copy 25-35, the XF block's 50-60),
  so it is the number of builds and the size of the XF block that count. Two changes: `gx_gp.c` bumps `state_serial` (and
  `xf_serial`) only when a write changes a register's value, so a game that sets the same blend mode, TEV stage or matrix
  before each draw no longer makes the recorder build a state for it (the callbacks still see every BP write); and the
  recorder updates its XF block from the words written since its last pack (`xf_dirty_lo/hi` in the decoder,
  `fzgx_xf_pack_range`, which `fzgx_xf_pack` now calls too) instead of clearing and copying all 828 words
  (`FZGX_GP_VERIFY` builds compare the result with a full pack on every pack, `test_pack_range` with random writes). On the PC
  bench (a matrix at every draw) the frame went from about 26 to 17 ms and state build from 7.0 to 4.5 ms. The profile line
  now also gives the state records a frame that were new (the other builds equalled the previous state), the BP writes that
  changed nothing, and the XF words written and the unchanged ones. Console run of `87c0908` (st14, `gpu_profile` on, 37 race windows): the decode thread busy 1,084 ms in 2 s (1,182 before), 5.3 % of the frames not drawn (6.3 %), 56.4 fps drawn (56.8: the GPU is the limit now); st17 gives 1,131 ms, 6.5 % and 56.2 fps; st10, not measured before, 1,569 ms, 29.7 % and 42.3 fps. The profile of the st14 race windows (27 windows over 8 ms; the previous run's profile was taken in other windows, so the comparison is rough) reads: state build 1.3 ms a frame (1.9 before), state compare+copy 0.3 (1.3), vertex decode 2.9 (4.0), pack 1.1 (1.3), about 350 state builds a frame of which 96 % add a new state, and 4.5 % of the BP writes (about 200 a frame) rewrote a value. So the unchanged-write skip saves little (the game does not rewrite many registers); the gain is the XF block's incremental pack and the smaller copy. No new key came from the log.
  The render thread's own time in that race (`upload 6.1 ms + cache flush 0.8, textures 2.3, command loop 3.5`) was
  mostly the copy of the frame's vertices (15 MB) and uniform blocks into GPU-visible memory. A copy thread on core 2
  (`copier_*` in `gx_dk.c`; the game's threads are on core 0, the render thread on core 1, the audio thread on core 2
  needs little) now copies the vertices of a frame of 512 KB or more while the render thread copies the uniform blocks
  and resolves the textures; it waits for the copy only before the cache flush. The `render thread per frame` line
  shows `upload X ms (+ Y waiting for the copy thread)`: Y near 0 means the copy is hidden. On Ryujinx (200 s, no
  fault, captures unchanged) the figure is not representative of the console; the console figure is not measured yet.
  The GX decoder now runs on a thread of its own (`gx_game.c`, core 2, with the audio thread, which has the higher
  priority). At its flush points (`GXFlush`, `GXSetDrawSync`, `GXSetDrawDone`, each retrace) the game thread copies the
  FIFO into one of four jobs and goes on; the decode thread runs `gp_run` on them in order, keeping the tail of a flush that
  ended inside a command for the next job. That is the console's own pipeline: the GP runs behind the CPU, and the
  game (`_prolog.c`'s loop, `avsystem.c`) sets a draw-done marker at the start of its loop (`fn_8006FD1C`) and spins on its
  flag at the end (`fn_8006FDEC`, one second at most), so a frame decodes while the next one is built. The PE token and the
  draw-done callback run on the decode thread after the bytes that precede them (`fzgx_gx_misc_event`; the only draw-done
  callback the game sets, `fn_800700F4`, stores a flag; a draw-sync callback, set only by the debug profiler in `perf.c`,
  makes a token wait for the decoder and run on the game thread); `GXDrawDone` waits for the decoder. `GXAbortFrame`
  drops the queued jobs. The vertex arrays and display lists the decoder reads are therefore read up to a frame later than
  before, which retail also allows (they are double buffered or idle until the draw-done flag). The SD file `sync_decode`
  returns to decoding on the game thread at each flush, to tell the two apart. The copy thread of the render thread moved
  to core 0, at a priority above the game's threads, since the game thread no longer decodes. The `vi:` line's
  `gx decode` figures now count the decode thread's busy time. On Ryujinx (200 s, no fault, captures unchanged, the race
  starts and the timer runs) the figures are not representative of the console; the console figure is not measured yet.
- Native texture formats and mip maps (`gx_texture.c`, `texture_handle` and `upload` in `gx_dk.c`; measured on the console
  and Ryujinx 2026-12-07 at decomp a2b798a98): a decoded texture is no longer always RGBA8. CMPR is repacked as BC1 (its
  blocks reordered, the index bytes reversed pairwise, 4 bits a texel instead of 32), I4 and I8 as R8 and IA4 and IA8 as
  RG8, each read through a view swizzle (R, R, R, R or R, R, R, G) so the shader sees the four channels the RGBA8 decode
  gave: R8 and RG8 are bit-exact with it (host test against the decoder), BC1 is not. The console interpolates CMPR at
  3/8 and 5/8 where BC1 uses 1/3 and 2/3, so a block's two middle colours differ by up to 1/24 of its contrast (11 levels
  at most in the self-test's red to blue gradient; solid blocks are identical), and its transparent entry keeps the
  midpoint colour where BC1's is black: a texture with a block that uses that entry (c0 <= c1 and an index 3) is uploaded
  RGBA8 whole (the `CMPR kept RGBA8` count: 56 of 903 CMPR textures in a Ryujinx race run). RGB565, RGB5A3, RGBA8 and the
  palette formats stay RGBA8. At the last `mem:` line of each run (not at the same point of the race) the pool held 1,178 textures in 20.0 MiB where
  the RGBA8 path held 793 in 42.8 MiB, and the last console log 1,159 in 65 MiB (its pool was reset once later). Mip maps: the map's min filter
  (GX 1, 2, 5 and 6 use mips) and its max LOD give the chain's length (`levels`, with the min LOD and the LOD bias
  recorded in `fzgx_fr_texture`), every level is decoded and copied (`mipLevelOffset` of the copy's view) and the sampler
  carries GX's mip filter, LOD clamps and bias; 91 % of the textures traced in detail draws asked for mips and none had
  them before. The layout of a chain gets `DkImageFlags_CustomTileSize` with the smallest block height level 0 fits in
  (the switch-homebrew rule on mip chains); BC1 holds only the levels whose sides are multiples of 4; a chain whose memory
  is not all readable, or that does not fit the frame's staging memory, is uploaded as its base level. The self-test
  checks it (below). At EFB scale 2 Ryujinx picks levels one lower than the GL formula for a quad's size (a 32-texel
  chain on quads 16, 8, 4, 2 and 1 EFB pixels wide read levels 0, 0, 1, 2 and 3, not 0, 1, 2, 3 and 4); no LOD bias is
  added for the EFB scale. First console run (2026-12-07, st29 then st14): no fault, BC1, R8, RG8 and the chains draw (3,363
  uploads: 2,157 BC1, 582 R8, 89 RG8, 535 RGBA8, 1,563 with mips, 175 CMPR kept RGBA8; 1,192 textures in 11.3 MiB where the
  previous log had 1,159 in 65 MiB). On st14, the course both logs share, the GPU time a frame went from 22.4 to 21.7 ms
  (median 22.4 to 21.0) and the wait for a slot from 4.8 to 1.9 ms, a small gain: the GPU was not texture bound; the render
  thread's recording stayed 13 ms, its texture step rose from 3.3 to 3.8 ms (the chains are hashed too: 2,020 to 2,543 KB a
  frame, 336 contents a frame, because the game invalidates the texture cache every frame). The frames not drawn went from
  24 to 32 % with the backlog trigger while the main thread kept 59 ticks a second, so there it only cost drawn images (45
  to 41 fps; a second run of `1aaa2f4` on st14: 30 % not drawn, 41.9 fps, 60.1 ticks a second again), so the backlog trigger is off by default (debug option `backlog_skip`); the `scissor` run (`237d63d`, console, st14, 18 windows each way) drew 1/4 of the width: GPU 21.5 ms a frame (16.3 to 29.8) fell to 15.8 ms (10.6 to 23.6), 5.8 ms less when each window is paired with its neighbour, and the drawn images went from 47.3 to 52.6 fps, with the same ~1,000 draws and 62,000 to 63,000 vertices a frame and the recording unchanged (11.9 ms). A quarter of the pixels buys 26 % of the GPU time: about 7.7 ms of the 21.5 are per-pixel work, the other ~14 ms are the same whatever the pixel count (draws, shader switches, vertex and setup work, clears and EFB copies; about 14 us a draw). So fill-rate is a third of the GPU time on st14 and the draw count and state changes the larger part; st09 gave the same sign (27.8 to 23.3 ms, 3 and 2 windows). The debug option `state_stats` adds a `gx_dk: state changes per frame` line to each perf window: state binds, those that change the shader pair, which parts differ from the previous bound state (raster = cull, depth, blend, viewport, scissor; vertex uniforms; TEV uniforms; texture handles), and the draws that keep the bound state. On Ryujinx's menu scene (not the console's figures): 416 to 441 binds for 418 draws, every draw with a state of its own (none kept the bound state, and fewer than 5 a frame changed nothing), 120 with another shader pair; the vertex uniforms differ in 58 % of the binds, the TEV uniforms in 67 %, the textures in 53 %, the raster state in 37 %, yet `bind_raster` writes its seven pieces and the two uniform buffers and the texture table on every one of them. On the console (`37bb8ba`, st14, 48 windows): 984 draws, 978 binds, 328 of them with another shader pair; the TEV uniforms differ in 92 % of the binds, the textures in 72 %, the raster state in 57 %, the vertex uniforms in 35 %; no draw kept the bound state, so no two draws can be merged as they are. Skipping the binds of the parts that did not change did not pay: an A/B of every other 2 s window on the console (`4a87bdb`, st14, 31 windows at EFB scale 2, the images identical on Ryujinx's self-test) gave GPU 52.6 ms with the skip against 50.7 ms without, and the render thread's recording 14.1 ms against 12.4 (the comparisons of the uniform blocks cost more than the writes saved); paired with the neighbouring window the GPU differed by 0.2 ms at most. The register writes are not what the ~14 ms of GPU time that do not follow the pixel count are spent on (the experiment's code was removed again). The same run shows what the pixels cost: EFB scale 2 (4 times the pixels of scale 1) took the GPU from 21.5 to 50.7 ms a frame on st14 (20 fps), which agrees with ~7.7 ms of per-pixel work at scale 1 on top of the fixed ~14 ms. The `cost` experiment of `draw_filter` (`ed1d2f0`, console, st14, 10 to 12 windows of each kind with 170 to 1,670 draws a frame as the scene moves) fits the GPU time a frame to the draws: as drawn 14.5 us a draw + 7.6 ms (R2 0.65: the pixel work moves with the scene), with the constant fragment shader 13.4 us a draw + 0.1 ms (R2 0.95), with one triangle a draw 9.9 us a draw + 4.0 ms (R2 0.83). So with the TEV shaders, the texture fetches, the vertices or the pixels removed, ~10 to 13 us stay for each draw, about 4 times what a draw should cost on this GPU; the draws and the shader binds keep a fixed ratio (about 0.3 a draw), so the fit cannot tell a cost a draw from ~37 us a shader bind. A fourth kind of window, one triangle a draw with one fixed shader pair for all of them (`a35b8e5`, console, st14, 17 windows of each kind), tells them apart: its GPU time is 2.0 ms for 747 draws (1.1 us a draw + 1.2 ms), against 11.9 ms for 732 draws and 218 shader binds with the game's pairs (one triangle a draw) and 10.9 ms for 755 draws and 194 binds with the constant fragment shader (only the vertex shaders then change). The difference is ~45 us per shader bind in both (9.9 ms over 218 binds, 8.9 ms over 194), and the constant-fragment kind, whose fragment shader never changes, costs as much as the one with the game's: the vertex shader switches are the cost, ~200 to 330 a frame, which is 9 to 15 ms of the frame's ~21 on st14. The specialised vertex shaders are large: the 310 XF shaders of the pack have a median of 45 KB (7.5 to 103 KB) against 6 KB (3 to 10) for the 1,001 TEV shaders, which fits the cost being the instruction fetch of a program that was not just run (~45 KB in ~45 us); the fifth kind of window, one triangle a draw swapping two copies of a tiny vertex shader (1 KB) each time the game's pair changes (`c88be57`, console, st14, 14 windows of each kind), settles it: 489 draws and 140 swaps cost 1.5 ms of GPU, as much as the single pair (1.8 ms for 568 draws and 5 binds), against 10.4 ms for 638 draws and 192 binds with the game's shaders: a switch costs nothing in itself, the ~45 us are the big vertex shader's. Where the size came from: each XF matrix read (`xf_memf`) went through `xf_mem`'s address ranges, a modulo and `xf_word`'s four-way component select, a dozen times a texgen. The position, texture and post matrix rows are now one read of a 16-byte unit of the block (`XF_ROWDOT`, the row index the only run-time index) and the normal matrix words skip the modulo, which takes the median XF shader from 45.5 to 6.5 KB (the pack from 15.4 to 2.2 MB, the XF code the GPU loads from 14.8 MB to 2.0 MB, the ubershader from 67 to 41 KB), with the Ryujinx self-test's seven images bit-identical and the C model's tests unchanged (a matrix index past 63, which GX's 6-bit fields cannot send, no longer reads the next range's words). On the console (`adb1b1c`, EFB scale 1, no debug option): st14 went from 21.1 to 22.3 ms of GPU a frame to 15.3 ms (94 windows), the drawn images from 41.9 to 45.2 fps to 51.2, the frames not drawn from 25 to 30 % to 13 % with the game's 60 ticks a second kept; st21 went from 28.8 ms and 34 fps (the earlier run, `no_backlog_skip`) to 11.0 ms and 51 fps, with about the same draws a frame. The render thread's recording (12.7 ms on st14) is now the longer of the two: upload 2.9 ms (about 4 MB of uniform blocks a frame, 1,070 states of 3.3 KB of XF words and 0.5 KB of TEV), flush 0.7, textures 3.1, command loop 5.7 (5.4 us a draw), submit 0.3; the decode thread's profile of an earlier run reads vertex decode 3.8 ms, state build 1.8, state compare and copy 1.2, pack 1.2 of its 13 ms. The frame now holds one XF block for each run of consecutive states whose XF words and point size are alike (a measured two thirds of the binds repeat them; the TEV blocks, 8 % alike, stay one a state): the recorder packs the XF words again only when `gp->xf_serial` says an XF write or a CP VCD write came since, appends a block only when the words differ from the frame's last, and a state holds the block's index instead of its 3.3 KB (word 827 of the block holds the raster's point size, which the renderer turns into pixels), which also takes the copy of those words out of the decode thread's state build and compare. The render thread binds the raster state, the vertex uniform block and the texture table only when they differ from the previous bound state (a state after an EFB copy or clear binds all), looks a shader up once for each XF block and reuses the previous state's fragment shader when its TEV configuration words are alike, and gives a state the texture handle of the previous state's identical map without a lookup; the uniform area is the TEV blocks, the XF blocks, then the texture copies' blocks, and only the used part is flushed. The Ryujinx self-test's images are unchanged (its `wide` image alternates between two variants from run to run, as before). On the console, st14 (33 windows each): with the binds skipped and the shaders and textures reused (`7ca480d`, 1,032 draws a frame) the loop went from 5.7 to 4.3 ms and the recording from 12.7 to 11.5 ms, but the upload from 2.9 to 3.5 (the render thread read the whole 4.6 MB state array the decode thread had just written, across the cores); with the XF blocks shared in the frame (`d490721`, 946 draws a frame, a lighter stretch of the track) the recording is 9.0 ms (upload 1.3, flush 0.5, textures 2.8, loop 4.1), the drawn images 56.0 fps (52.7 and 51.2 before), the frames not drawn 7 % (12 %), the game thread's work 8.9 ms (10.4) and the decode thread's busy time 1,138 ms in 2 s (1,227); per draw the recording went from 11.8 to 9.5 us. The debug options `no_native_tex` (every texture RGBA8) and
  `no_mips` (the base level only) switch each half off for an A/B run; the `mem:` line counts the uploads by format and
  the first 24 are logged (`gx_dk: texture 0x… format F WxH -> KIND, n of m levels`).
- Frame skipping (launcher row "Frame skip", `config.ini` `frame_skip`: `off` default, `auto`, `half`, `third`): the game's
  own work is cheap (3 ms of the main thread's 14 in the last console log); what a frame costs is decoding its draws
  (6 to 9 ms), recording them, the render thread and the GPU, and below 60 fps the game's ticks slow down with them
  (it runs one tick per frame). A skipped frame keeps its tick and loses its drawing: the decoder reads past the
  primitives without decoding them (`gp->skip_draws`; register writes, loads and display lists still run, so the GX
  state stays what the game made it), the recorder records neither its EFB copies (an empty EFB would overwrite
  textures) nor its display copy (the screen keeps the last frame drawn; the invalidation flag of a texture memory
  reload waits in the open frame), and nothing reaches the render thread or the GPU. The decision is made in `vi.c`
  after each wait of the main game thread (the first to wait): with a skip mode on, that thread keeps a schedule of its
  own (one tick per 60 Hz boundary) instead of sleeping to the boundary after a late frame, so a skipped frame, which is
  short, pays back the frame that ran long; the other two waiting threads keep sleeping to the clock, which still gives
  every thread the same `VIGetRetraceCount`. `auto` skips the next frame when the main thread arrived more than a quarter
  of a retrace behind its schedule, at most two in a row (20 images a second at the least), and also while the decode thread's queue is backed up (3
  of its 4 jobs waiting: the render thread is waiting for the GPU, or the decoder is slow, and the game thread is about to
  block at its next flush), at most six in a row, only when the debug option `backlog_skip` is on (off by default: on the console it cost 3 to 4 drawn images a second and gained no ticks, see the console runs of st14 in the texture-format entry). A drawn frame
  costs what the GPU needs, however late the main thread is, so this keeps the game's 60 ticks a second at fewer drawn
  images instead of slowing it down; on Ryujinx (200 s, the same script, not the console's figures) the lateness-only
  policy skipped 26 % of 4,545 ticks (22.7 ticks a second, 16.8 images), the backlog threshold of 2 jobs 62 % of 7,527
  (37.6 ticks a second, 14.3 images) and the threshold of 3 that stayed 56 % of 6,788 (33.9 ticks a second, 15.1 images). Whether the
  console skips too often in a light scene is for its logs to say; `half` draws 1 frame
  of 2,
  `third` 1 of 3, both with the same schedule. More than 4 retraces behind (a load, a stall), the schedule starts over.
  The flag travels with the job of the decode thread (`job.skip`), set from the retrace hook after the frame's last
  flush. The `vi:` line gains `frames not drawn: N of M` when a mode is on. Off, nothing changes (the clock path is the
  old one). On Ryujinx (auto, 170 s, no fault, race and menu captures right) the main thread ran about 22 ticks a second
  with 1 frame of 3 not drawn and 14.8 images a second, against about 10 ticks without a skip mode in the earlier runs
  (not the console's figures). Not measured on the console yet.
- Texture copies: the first copy to an address creates an RGBA8 image at the copy's size (halved
  when control bit 9 asks for it) in the texture pool, and a texture map whose address is a
  copy's destination samples that image before any decoded texture, whatever format it declares.
  Each copy is a render pass into that image: `copy.vert` covers it, `copy.frag` reads the EFB
  (`texelFetch`, 2x2 averaged for a half-size copy) and writes what the console's texture unit
  returns for the copied data read in the copy's own format (`gx_copy_core.inc`, shared with the
  C reference `fzgx_copy_convert` the host tests check):
  - the PE pixel format first: RGB8 and RGB565 have no alpha (255), RGBA6 keeps 6 bits a
    component, RGB565 5, 6 and 5;
  - then the copy format (control bits 4-6 and 3): I4, I8, IA4, IA8 (intensity, bit 15: BT.601
    studio-range Y), R4, RA4, RA8, A8, R8, G8, B8, RG8, GB8, RGB565, RGB5A3, RGBA8 and YUVA8,
    quantised and expanded as `gx_texture.c` decodes them.

  Encodings come from the decomp's `GXFrameBuf.c` (`fn_80034BB8` and `fn_8003526C`, the SDK's
  `GXSetTexCopyDst` and `GXCopyTex`). The game copies
  in I4 (shadow map, effects), RGB565, RGB5A3, Z8 and formats from its data. Model choices to
  check against console captures: the YUV coefficients, and RG8 / GB8 read back as IA8 with the
  first component as intensity. A map reading a copy uses its own wrap and filter: the 64 sampler
  keys have their own sampler descriptors (MAX_TEX + key), and the texture handle pairs the
  copy's image with the reading map's sampler. Each new copy control word is logged once with its
  rectangle, destination and pixel format.
- Depth copies: for a Z format the SDK sets the PE pixel format to Z24 (3), and the pass then reads
  the EFB's depth (descriptor 254, the uncompressed Z24S8 image, averaged 2x2 for a half-size
  copy) instead of its colour. Z4 and Z8 keep the depth's high byte, Z8M the middle one, Z8L the
  low one, read back as I4 / I8; Z16 and Z16L keep two bytes read back as IA8 with the higher one
  as alpha; Z24X8 reads back as RGBA8 (red the high byte). This matches the z texturing model, so
  a depth copy used as a z texture gives the same depth back; the byte order of the 16 and
  24-bit formats is a model to check on the console. The game makes a Z8 copy (`bg_cas_c.c`).
- A depth of 1.0 is converted to 24 bits with a clamp: `1.0 * 16777215 + 0.5` rounds to 2^24 in a
  float, whose high byte reads 0. The copy pass and the TEV shader's `tev_depth` (fog, z
  texturing) both had it; the self-test's depth copy found it, the cleared depth reading black.
- Lines and points: the width and size go to the rasteriser in render-target pixels (sixths times
  the EFB scale, at least 1). Points take their size from the vertex shader (`gl_PointSize` from
  XF word 827): `dkCmdBufSetPointSize` alone drew 1-pixel points on Ryujinx. Texture coordinates
  across lines and points (GX's line and point texture offsets) are not generated.
- 16:9 (`fzgx_dk_set_wide`): the display copy fills the 1280 pixels and perspective projections
  get an X scale of 0.75 (word 826, applied when XF 0x1026 says perspective), so the 3D view
  widens without stretching. Orthographic drawing (HUD, menus) is stretched to 16:9. 4:3 blits
  the copy centred, at 960x720. 4:3 stretch (`FZGX_DK_ASPECT_4_3_STRETCH`, config `aspect = 4:3 stretch`) leaves the
  perspective projections as the game made them and blits the 4:3 copy over the whole 1280x720 screen, so the picture
  is stretched horizontally by a third and shows no more than the console did (the self-test's `_stretch` image). That picture only looks right with the
  game's own Wide Screen option on (the game then draws 16:9 into the 4:3 copy), so in this mode the card layer returns the save with that option set (see CARD API).
- Clip space: deko3d (device defaults: depth 0..1, origin upper left) puts NDC +1 at the top row,
  as GX does, and measures winding with the same orientation: no Y flip, front face clockwise.
  The vertex shader only maps GX's NDC depth -1..0 to 0..1 (`z + w`).
- `src/tools/dksh_mesa_schedule.py` rewrites every shader's control words to Mesa's issue rules
  at build time (`.claude/rules/switch-homebrew.md`); uam's own output is kept as `*.uam`.
- **Ubershaders on Ryujinx 1.1.1375:** a vector component picked with a run-time index
  (`v[i & 3]`), a sampler array or an input array indexed at run time all read element 0. The
  shaders select components, samplers and texture coordinates with constant indices instead
  (`tev_word`/`xf_word`, `tev_sample`/`tev_coord`, `pick4`). Whether the console's GPU shares
  this is not measured; the selection is correct on both.
- Self-test: with `gx_selftest` on the SD card, the launcher draws a synthetic scene through the
  whole path (vertex colours, an RGB565 texture times vertex colour, a konstant colour, 50 % blending,
  back-face culling, texture copies of the coloured triangle in RGBA8 and I8 drawn back as
  thumbnails (the I8 one grey, its background at the predicted 46, read twice side by side
  through a repeating sampler), a Z8 depth copy drawn back
  (128 where a quad wrote half the depth range, 255 for the cleared depth), a fogged
  quad, a line strip, points, a square under a perspective projection, the checkerboard shifted
  by an indirect stage in bands, a quad whose depth comes from a z texture in front of another,
  the checkerboard shifted by one square by a bump texgen with NBT vertices, a 32x32 I8 mip chain of five grey levels
  drawn at five sizes to read levels 0 to 4 (greys 20, 70, 120, 170, 220), a 16x16 CMPR texture of solid and gradient
  blocks (uploaded as BC1) and an 8x8 one with the transparent entry (kept RGBA8); run with `no_native_tex` and `no_mips`
  and compared with `compare -metric AE`, only the mip quads and the BC1 gradient columns differ)
  for 90 frames and writes
  captures to `gx_selftest*.ppm`: the normal frame, the same frame in 16:9 and
  frames with diagnostic shaders (`fzgx_dk_debug`: texture alone, constant red, position from the
  attribute, and a dump of both uniform blocks as the GPU reads them, 16 bits per 8x8 cell). The
  log carries the C reference of the first vertex and the words the dump must show. On Ryujinx
  the normal frame shows every shape as expected, the 16:9 frame keeps the perspective square's
  width while the orthographic shapes widen, the indirect bands are where the C model puts them,
  the z-textured quad shows in the stripes its texture puts in front, the bump quad starts with
  the square the offset predicts, and the dump matches all
  924 words.

## GX API and addresses (`src/platform/gx/gx_api.c`, `gx_addr.c`)

- Game memory is laid out as the console's MEM1. The OS arena is physical 0
  (`fzgx_gx_addr_set_arena`, base aligned to 32 bytes, size under 512 MiB - 64 KiB), seen by the
  CPU at 0x80000000 (cached) and 0xC0000000 (uncached).
  - A pointer in the arena has GX address `p - arena`, and its MMU handle is `0x80000000 + offset`
    (`fzgx_platform_mmu_handle`), so loaders' 32-bit `base + offset` arithmetic stays valid.
  - `fzgx_platform_mmu_address` resolves, in order: MMU windows, the handle table (pointers outside
    the arena only), then the three views. NULL stays NULL.
- Other memory the GPU reads gets regions above the arena, below 512 MiB (a 24-bit register field
  holding address >> 5): registered blocks (`fzgx_gx_addr_add`), or the 1 MiB-aligned span around a
  stray pointer, clipped to its neighbours. Regions never overlap and never move, keep the
  pointer's low 5 bits, and are looked up by binary search under a mutex: a host byte keeps one
  address, freed and reused memory included. A range crossing a region's end gets 0 and is counted
  (`fzgx_gx_addr_failures`).
- After `GXInvalidateTexAll` (BP 0x66) the renderer re-hashes a cached texture's source bytes and
  palette before reusing it, so memory reused at the same address is decoded again.
- `gx_api.c` replaces the decomp's `GXTexture.c` and `GXDisplayList.c`: texture objects (GXTexObj
  stays 32 bytes and holds address >> 5), palettes, TMEM regions, texture coordinate scales, and
  display lists (the FIFO sink writes into the list buffer, padded to 32 bytes). It shares the
  decomp's `GXData` shadow state. `GXGetTexObjAll` (`fn_80036070`) returns the GX address, which
  the game turns into a cached address and reads through `FZGX_MMU_ADDR` (`screen_effect_b.c`).
  The rest of the decomp's GX library is kept as is. Where retail masked a pointer into a register
  (`GXSetArray`, `GXCopyTex`, `GXCopyDisp`, `GXCallDisplayList`) it calls
  `fzgx_platform_gx_address` (`dolphin/gx_platform.h`), which `gx_platform.c` answers from the same
  map; `GXInit`'s hardware set-up calls `fzgx_platform_gx_map_registers`, which points the CP, PE,
  PI and memory-interface register bases at plain memory (the decoder reads the command stream,
  not those registers; the CP status register reads drained and idle, 0x000E, since the FIFO is
  consumed as it is written, and the game waits for that before switching FIFOs), and `fzgx_platform_gx_init_write_gather`, which has nothing to do.
- The decoder resolves CALL_DL and the CP array registers (0xA0-0xBF) through the same map, and
  `gx_dk` uses it when its config gives no `resolve`.
- `tests/test_gx_api.c` (ASan and TSan): API → FIFO → decoder → recorded state round trips, the
  cached view of arena and static images, the address map (alignment, uniqueness, clipping,
  exhaustion, concurrent resolution), palettes, TMEM, display lists, CP arrays.

## GX sync and PE (`src/platform/gx/gx_misc.c`, `gx_game.c`)

`gx_misc.c` replaces the decomp's `GXMisc.c`, whose waits sleep until the GPU raises the PE token
and finish interrupts. The port's "GPU" for these purposes is the decoder, which runs on the game
thread at each flush (`gx_game.c`): `GXFlush` (after the pending state, `__GXSetDirtyState`)
decodes everything the FIFO holds into the recorded frame. A draw-sync token (`GXSetDrawSync`)
and a draw-done marker (`GXSetDrawDone`, `GXDrawDone`) go into the stream as on the console and
are reached when that flush returns; what the interrupt handlers did then happens at once: the PE
token register, the sync or done callback (with interrupts disabled). `GXAbortFrame` drops what
the FIFO holds. The poke functions set up the CPU's EFB access, which the port does not have:
they change nothing, and the peeks read a cleared EFB (colour 0, the far depth). The deko3d thread
may still draw earlier frames after `GXDrawDone`: memory a frame reads at draw time (textures) is
not idle yet, unlike on the console.

`gx_game.c` is the game's render path: the deko3d thread with two frames, the decoder and its
recorder; a full frame queue waits through the OS layer's blocking hooks. Each retrace also
flushes, so a frame reaches the renderer even when the game does not flush.

- The decoder gets the GX address map as its `resolve` (`fzgx_gx_addr_resolve`): without it every
  CALL_DL and every indexed vertex array failed, which nothing showed until the menu's models
  called the first display list.
- A flush decodes a private copy of the FIFO. Waiting for a free frame lets the game's other
  threads run; one could append to the FIFO (which may move it in memory) or flush again and
  `memmove` it under the decoder: the AV logo then decoded floats as commands and stopped
  drawing. A flush that starts during another returns at once; what was written meanwhile waits
  for the next one.
- When decoding stops, the log says why (`FZGX_GP_ERR_*`: unknown command, array not set,
  display list not mapped, out of memory), on what (byte, slot, or address and size), where
  (FIFO or list depth, offset, the 16 bytes from there) and, in the FIFO, the 128 bytes before.

## PAD (`src/platform/pad/`)

The SDK's PAD and SI libraries. One controller state per port feeds both the game's `PADRead` and
the raw SI calls of the SDK's steering wheel driver (`dol/si/SISteering.c`, `dol/fn_800137C4.c`),
so the two paths always see the same controller.

- A backend (`pad_port.h`) hands over a host-neutral snapshot per port: connected flag, GameCube
  buttons, two sticks (-32768..32767, up positive), two triggers (0..255). `fzgx_pad_set_backend`
  installs it; the Switch build starts with the libnx one, host tests install a fake.
- `PADRead` takes a fresh sample and fills `PADStatus` as the SDK does: the controller's button
  bits (never the "use origin" bit 0x0080), sticks relative to their origin (the host's are
  calibrated: origin 0) with full deflection at +-100 like a real stick's gate, triggers 0..255.
  Dead zones and the octagonal gate are `PADClamp`'s job, which the game calls itself (the decomp's
  `dol/ClampStick.c`). It returns the mask of ports read with a rumble motor.
- Errors: no controller, or `PADInit` not called yet: `PAD_ERR_NO_CONTROLLER`. A controller that
  just connected, or a port given to `PADReset`/`PADRecalibrate`: `PAD_ERR_NOT_READY` once, as the
  SDK reads the origin first. Every field is zeroed in both cases.
- Rumble: `PADControlMotor` goes, as in the SDK, through the channel's poll command
  (`SISetCommand` + `SITransferCommands`); the host motor hook is only called when the state
  changes, and a controller that comes back after a disconnection starts still.
- SI: every connected port is a standard controller with a motor (type 0x09000000), an empty one
  answers nothing. Transfers complete at once and callbacks run before the call returns.
  `SIGetResponse` gives the controller's answer to the poll in analog mode 3, once per sample, for
  the channels `SIEnablePolling` enabled; `SITransfer` answers only the type/reset command.
- `fzgx_pad_poll()`, called once per retrace on the game thread, stands for the console's SI poll:
  it takes a sample and runs the polling handlers (`SIRegisterPollingHandler`, four slots).
- Each connection and disconnection is logged with its time; the libnx backend adds the
  controller's style and whether it is handheld.
- Switch mapping (`pad_nx.c`, drawn in [controls.svg](controls.svg)), by printed label, which sits where the GameCube's does: A to A, B to B, X to X, Y to Y (B and Y were swapped from 2026-12-08
  to 2026-12-09 at the owner's request and put back), Plus to Start, R to Z, ZR/ZL to the R/L triggers (digital on the Switch: analog 255 plus
  the end-of-travel click bit), D-pad to D-pad, left stick to the main stick, right stick to the C
  stick; L is unused. Minus is not a GameCube button: held for 3 seconds on any pad (launcher menus and game alike) it quits the app
  by the path HOME's close takes (`fzgx_minus_poll` in `main.c`, fed by the menus and by `pad_nx.c`'s poll; the pure timer is
  `quit_hold.c`, host-tested; the log says `pad: Minus held 3 s, quitting`; letting go earlier re-arms it). From the first instant of the hold a countdown popup shows how long is left
  (`fzgx_quit_hold_left_ms`, host-tested: whole delay at the press, 0 at the end, -1 when Minus is up): in the game, "QUIT IN N" with a bar that fills, drawn
  on the screen image after the blit like the FPS counter (`quit_overlay` in `gx_dk.c`, fed by `fzgx_dk_set_quit_countdown`; seen on Ryujinx in a capture
  series, the bar growing from frame 318 to 372); in the launcher menus a box of text under the menu, redrawn ten times a second
  (`draw_quit_popup`, `main.c`; not seen on a screen yet: the emulator's window cannot be captured). The quit needs the game's pad poll to run, so a
  game thread stuck in a long stall (a 1 s `GP WAIT`) delays it. Players 1-4 are ports 1-4, the handheld Joy-Cons are player 1.
  Rumble is one fixed vibration; a controller that refuses it only logs.
- Two to four players (written 2026-12-09, **not run on the console**: the owner has no log of it yet). The backend already read players 1-4 as ports 1-4;
  what was missing is the way to give each player a controller. The owner does not want a Joy-Con on its own as a player (decision of 2026-12-09), so the port
  accepts whole controllers only: `fzgx_pad_nx_configure` (`pad_nx.c`, called by the game's pad start and by the launcher) configures four players with
  the Pro Controller, handheld and Joy-Con pair styles, without `JoyLeft` and `JoyRight`, which makes the console's Controller screen offer pairs of Joy-Cons
  and Pro Controllers only. The launcher's **Controllers** row (`main.c`) lists what each player holds (`P1 Pro  P2 Joy-Con pair  P3 -  P4 -`, redrawn
  when a controller comes or goes, logged as `controllers: ...`) and A opens that screen (`hidLaShowControllerSupport`, 1 to 4 players, existing connections
  kept; its result is logged as `controllers: the Controller applet closed, N player(s)`, a failure as `controllers: the Controller applet failed (0x...)` with
  a message under the menu). The launcher used to configure one player (`padConfigureInput(1, ...)`), which the applet and the reads of players 2-4 do not
  accept. A first version of this section (`f6142cf`) turned a lone Joy-Con to the player's frame (`pad_joycon.c`); it was removed the same day.


## ARAM (`src/platform/ar/`)

- ARAM is a 16 MiB host buffer; an ARAM address is an offset into it and a DMA is a memcpy
  (`ARStartDMA`, both directions; a range outside ARAM is reported and ignored).
- `ARInit` / `ARAlloc` / `ARFree`: the SDK's stack allocator above the 16 KiB the SDK reserves for
  the system. Running out is an `OSPanic`.
- ARQ: requests by priority (high first, FIFO within one). A request is served, callback included,
  before `ARQPostRequest` returns, on the posting thread: the game waits for ARQ callbacks by
  spinning on a flag with no OS call in the loop (`font.c`, `ghost.c`, `load.c`, `sasnd_core.c`),
  so a callback deferred to a pump would never run. A request posted from a callback is served by
  the same drain, in priority order; one thread drains at a time.
- The declarations are the decomp's `dolphin/ar.h` and `dolphin/arq.h` (request M-025, fixed):
  main-memory addresses are `uptr`, an ARAM address is 32 bits. `ARQSetChunkSize` returns the size
  asked for.
- `tests/test_ar.c` (ASan and TSan): allocator, DMA, ARQ order and callbacks, two posting threads.

## Audio (`src/platform/ax/`)

- AX voices are the game's `AXVPB` in the retail layout (the game reads the user context at 0x14
  and the state at 0x146). The setters write the parameter block as the SDK does; the renderer
  reads it every 5 ms frame (160 samples at 32 kHz) and writes back what the DSP did: address,
  decoder history, resampling position, ramped volumes, the stop at the end of a sample that does
  not loop.
- Per voice: DSP-ADPCM (coefficient table, loop predictor and scale, history restored on a loop
  unless the voice is a stream), PCM16 (host byte order, as the ADX decoder writes it) and PCM8,
  read from ARAM; pitch ratio up to 4.0 with linear interpolation; envelope volume, then main, aux
  A and aux B buses (L, R, S) with per-sample volume deltas.
- Voices: 64, priorities 1-31: a free voice first, else the oldest voice of the lowest priority
  below the caller's, whose owner is told through its drop callback.
- Each frame: voices, then each aux bus through its callback (an AXFX effect) and back into the main
  bus, then the game's frame callback, then surround folded into L/R at -3 dB. Game callbacks run
  between the hooks of `fzgx_ax_set_irq_lock`, where the OS layer's interrupt lock goes once it
  exists.
- MIX: levels in tenths of a dB, constant-power pan, front/rear span, pre/post-fader sends, mute,
  mono; changes ramp over one frame at `MIXUpdateSettings`. AXFX: the API is in place and every
  effect returns silence (effect off) until the reverb and chorus are written. AI: `AIInit` only.
- Output thread (`fzgx_ax_start`/`fzgx_ax_stop`): 20 ms blocks resampled to 48 kHz. Switch: audout
  with three blocks queued, thread on core 2 above the game's priority; host: an injected sink. The
  game's AX callback therefore runs every 5 ms of audio played, whatever the game's frame rate.
  Stop joins the thread before closing audout.
- Types and the entry points the game calls by name come from the decomp's `dolphin/ax.h`,
  `mix.h` and `axfx.h` (request M-026, fixed); `ax_sdk.h` declares the rest. Since M-029 was
  fixed (`66b895148`) they build with `-Werror` like any other header.
- `tests/test_ax.c` (ASan and TSan): ADPCM against hand-computed samples, loops, PCM, pitch,
  volumes and ramps, callbacks and cadence, voice allocation, MIX, resampler, output thread.

## MTX (`src/platform/mtx/mtx.c`)

The SDK's MTX library (`dol/mtx/mtx.c` in the decomp) does not build outside CodeWarrior: its
matrix routines are paired-single assembly. The port provides the whole file, written from the
library's documented maths, for the five functions game code calls: `PSMTXIdentity`,
`PSMTXScale`, `PSMTXQuat` (a quaternion that need not be normalised: divided by its squared
length), and the two light projections `C_MTXLightFrustum` (`fn_80015C1C`) and
`C_MTXLightPerspective`. These build the texture matrices of projected textures: a view-space
point maps to (s q, t q, q) with q = -z, so after the divide s and t span [0, 1] across the frustum;
row 2 is (0, 0, -1, 0). The rest of the library the game uses (concatenation, inverse, look-at,
vectors) lives in other decomp sources, which compile. `C_MTXLightPerspective` takes the cotangent from the decomp's `fn_800885DC`
(retail's tangent, built on its own libm C), not newlib's `tanf`, which rounds differently in the last bit. `tests/test_mtx.c`
(with libm's tangent standing in) checks the matrices against hand-worked values and projects frustum corners to the texture's corners.

## Linking and starting the game (`src/tools/game_archive.py`, `src/launcher/game_run.c`)

- `make game-nro` builds `fzerogx_game.nro`: the launcher, the port, and the game from
  `libfzgx_game.a`. `game_archive.py` packs every object `make compile-game` produced, leaving out
  the sources the port replaces and those whose symbols newlib provides (both from
  `link_game.json`). The game's `main` is renamed `fzgx_game_main` (the launcher keeps `main`), each
  module's `_prolog`/`_epilog` `fzgx_rel_<module>__prolog`/`__epilog`. Being an archive, the link
  takes only what the game's main and the fifteen module prologs reach. `make nro` still builds the
  launcher alone (with `game_stub.c`). `make game-nro LTO=1` compiles and links the port's own sources (the GX
  decoder, the recorder, the renderer) with `-flto`, into `nx/obj-lto/` so that a plain build's objects stay valid;
  the game archive's objects are not LTO (their 934 mismatching declarations would fail under `-Werror`). The link
  takes about 3.5 minutes; what it gains is measured on the console from the `gx decode profile` and `render thread`
  lines, against the plain NRO. LTO found a real fault in the port's own code: `__peReg` was declared `uptr` in
  `gx_platform.c` and `volatile u16 *` in `gx_misc.c` (`-Wlto-type-mismatch`), now one type. The linker's
  "size of symbol `__nx_exception_stack` changed from 1024 to 32768" is the plugin's placeholder size: the ELF holds 0x8000.
  The link analysis (`link-game`) always reads the plain objects in `nx/obj/`, which an LTO build compiles as well:
  devkitA64's `nm` cannot read LTO objects ("plugin needed"). Until 2026-12-18 it read `nx/obj/` whatever was there, so
  a fresh `BUILD_DIR` built with `LTO=1` found no port replacement at all, and the game archive kept `OSInterrupt.c`,
  `OSCache.c` and `OSMemory.c`, which clash with `os_sdk.c` at the link (seen in the first build of the release workflow).
- Game objects are compiled with `-fsigned-char`, `-fcommon` and `-fno-strict-aliasing`
  (`compile_game.py`). The game reads typed objects through byte and structure views, and MWCC never
  relied on type-based aliasing. Under GCC's default a write through such a view could leave a
  stale value in a register: `replay.c` kept a pointer at NULL until the decomp fixed it (M-041).
- `fzgx_game_run` does the console's boot: a 32 MiB arena (MEM1's 24 MiB with room for 64-bit
  structures), the clock, the disc, the main.dol image above, the video mode, memory card A, the
  module registry, audio (with the interrupt hooks) and the renderer; then a retrace hook that pumps
  DVD and CARD completions, polls the pads and flushes GX. Then it calls the game's `main`.
- The game never returns: it leaves by a `longjmp` back to `fzgx_game_run` when the user closes the
  app (seen at a retrace), on `OSPanic` and on `OSResetSystem`. Its threads stay parked, so a
  process runs the game once and the launcher quits after it. Every loop calls
  `fzgx_applet_running()`, which stops calling `appletMainLoop()` after its first false.
- Before `main`, the OS low memory the decomp reads through `OS_LOWMEM` (`fzgx_platform_os_low_memory`,
  0x3100 bytes) is filled as the IPL left it: the disc ID, the boot magic, memory sizes, the TV
  mode, bus and core clocks. `fzgx_platform_gx_pointer` gives back the host memory of a GX address
  (`GXGetFifoPtrs`).
- The code is built for GFZE01. The video mode follows the code, not the disc: another version's
  disc runs in that version's modes (the USA code rejects EURGB60), and its main.dol image is left
  blank.
- `nx_abort.c` also installs libnx's CPU exception handler: on the console, a data abort logs the
  cause, the faulting address, PC, LR, the registers and the frame chain as ELF offsets. Ryujinx
  1.1.1375 does not deliver guest exceptions to it (it reports `InvalidAccessHandler` and stops):
  there, the boot trace (`trace_boot`) locates a crash.
- Locating a crash on Ryujinx: the boot trace, then `make trace-nro TRACE_FUNCS="f g ..."`, which
  links the game with every call to the named functions from another object going through a
  wrapper that logs `trace: call <name>(x0, x1, x2)` (the first three integer arguments, in hex) and
  jumps to the real function with its argument registers intact (`src/tools/wrap_trace.py`,
  `-Wl,--wrap`). Read the trace in Ryujinx's own log
  (`svcOutputDebugString`): the virtual SD loses the last lines when the process dies.
- The cell walk also checks each cell's size (at least the 0x40-byte header, a multiple of 32, inside
  the arena) and names the first bad one, since OSCheckHeap's `0 < ftotal && ftotal <= hd->size`
  fails on an overwritten size whose links are intact.
- Unmapped handles: the heapcheck build also wraps `fzgx_platform_mmu_address` and logs the first
  16 translations whose result is unmapped (`svcQueryMemory`), with the value and the caller, as
  `heapcheck: FZGX_MMU_ADDR(<va>) = <p> is unmapped, called from elf+0x...`.
- Specialised TEV shaders (`src/tools/tev_spec.py`, `gx_tev_spec_mask.inc`). The ubershader reads
  its configuration from uniforms and needs 134 registers and 64 KB of code: few warps per SM, the
  console's limit above. `fzgx_tev_spec_key` keeps the words that decide a state's code (stage
  counts, combiners, orders, swap and konstant selections, alpha functions, fog and z texturing
  modes, indirect commands and orders), clears inactive stages and leaves the data words (fog
  parameters, matrices, scales, texture sizes, z bias, colour registers) in the uniform block. A
  specialised shader is the ubershader's source with those words as constants (an if-chain
  function: uam does not fold a `const` array) and its stages unrolled (`TEV_RUN_STAGES`): one
  modulate stage needs 13 registers, the 98 first keys 10-23. A loop over a constant count is not
  unrolled and is worse than the ubershader (255 registers, 64 KB of scratch per warp). There is no
  run-time compiler: the renderer logs each key its pack lacks (`gx_dk: tev key <hash> n/4: ...`,
  once per key) and draws that state with the ubershader; the key is normalised: the constant selects of a
  stage with no KONST input and the swap tables no active stage names are cleared (`fzgx_tev_spec_key`, same
  rule in `tev_spec.py`, which normalises every key it reads: one shader per state that draws alike,
  checked on 4000 random states by `tests/test_gx_tev.c`); `make spec-keys LOGS="..."` merges logged
  keys into `TEV_KEYS` and `XF_KEYS` (`assets/shader_keys/tev_keys.txt`, `xf_keys.txt`; in the
  repository since 2026-12-12 by the owner's decision: a key is a list of render state words, no game code and no game data, and a clone then builds every shader known so far; 2,511 tev and 354 xf keys at that date, the last 13 from the console's own `tev_keys_new.txt`), and the NRO build compiles one module per key
  (cached by source) into `romfs:/shaders/tev_spec.pack` and `xf_spec.pack`, loaded at start-up; a
  module goes into the code block on first use, behind a shader-cache invalidation. The XF vertex
  ubershader (62 registers, 67 KB) is specialised the same way (`fzgx_xf_spec_key`,
  `gx_xf_spec_mask.inc`: colour channel and texgen controls, dual transform, projection type,
  vertex colours present; matrices, colours and lights stay uniform data) with its channels,
  texgens and lights unrolled (`XF_RUN_CHANNELS`, `XF_RUN_TEXGENS`, `XF_LIGHTS_RGB`/`_A`), so only
  the lights a channel enables remain: the 38 first keys need 10-31 registers. `capture_frames` containing `20 ab` draws each captured
  frame with the ubershader first (`frame_N_uber.ppm`) then normally; `20 aa` draws both with the
  ubershader, which measures what a second draw of the same frame changes by itself (EFB copies
  the frame both reads and writes). On Ryujinx, A/B and A/A gave the same differences frame by
  frame (identical up to frame 360, then the same counts), so the specialised shaders draw what
  the ubershader draws; with the XF shaders too, the 19 A/B pairs of a run were identical.
- Frame captures: a `capture_frames` file in `sdmc:/switch/fzerogx/` makes every game build write one
  rendered frame in N (the number in the file, 30 when empty) to `captures/frame_NNNNN.ppm` at
  320x180, up to 200 images (`fzgx_dk_capture_every`, `src/platform/gx/gx_dk.c`). They show which
  screen a colour or a hang belongs to. Captures of the user's disc stay on the SD; never commit
  them. The renderer also logs each change of the EFB clear colour (first 64) as `gx_dk: frame N:
  EFB clear colour now RR GG BB AA`. First use (`7804d27d0`): the red screen the owner saw between
  the AV logo and the memory card screen is frames 290-300, the AV screen's fade-out. Its overlay
  goes 45, 124, 205 in red with green and blue near 0, while the clear colour stays black: the
  fade's alpha ramp lands in the red channel of the colour that draws it.
- Heap checking: `make heapcheck-nro` (`fzerogx_heapcheck.nro`, `TRACE_FUNCS` may be added) wraps
  the heap operations other objects call (`heap.c`'s allocs, frees, resizes and heap creation,
  `src/debug/heap_check.c`) and runs the game's own `OSCheckHeap` (`fn_800090A4`) on the touched
  heap before and after each one. The first 8 failures are logged as `heapcheck: heap N corrupt
  before|after <op>(args)` with the frame chain, next to `OSCheckHeap: Failed <condition>`. A
  report "before" means other code corrupted the heap since the previous operation; "after"
  means the operation did. An operation that faults on its own (M-051's resize) faults before
  its after-check; no "before" report then says the heap was sound when it started. The wrappers
  also keep the live blocks they handed out (address, size, caller), and the first failure walks the
  heap's cell lists: it logs the cell whose links disagree, the block that cell holds and the
  recorded block just below its header, with who allocated each and how far that block ends from
  the header. An overrun of the lower block is the usual cause (M-054). The callers are those of
  the heap call; when the game allocates through a wrapper of its own (`fn_1_45D0`), find the real
  caller from the file and line the report prints: the wrappers pass the game's own source tag
  (`car.c:1996`, retail line numbers) to the allocator, and the heap check keeps it with each block.
- `make abi-check` (`src/tools/abi_check.py`) compiles the game archive with `-flto` and lets GCC's
  type merging compare every declaration with its definition in another file; the report sorts
  them by what AArch64's ABI makes of them (structure by value against a pointer, pointer against a
  32-bit integer, f32 against f64, missing parameters...).
  The kind `pointer_storage` is a pointer declared over a definition of 4 bytes per element. The
  kind `overflow` is measured: for every data declaration a probe that includes the declaring file
  is compiled for AArch64 with `char x[sizeof(sym)]`. Its size is compared with the defining
  object's symbol size (`nm -S` on the compile-game object). A declaration larger than its
  definition writes onto the next object, wherever the link puts it. An object that holds a
  function pointer is judged by its storage, not as a function. A table read through an object's
  pointer (CRI's stream joints, M-048) escapes the check: GCC compares only what a symbol's name
  links. GCC also stays silent when only a `void` return differs, so the tool scans the game's
  sources for values used from functions defined `void` (`void_return`).
- `log.c`: a line goes to a 256 KiB ring and a thread of the log's own writes it to the SD; no other thread waits for the card.
  Issue #3 (2026-12-27, USA v0.1.0 on another owner's console): after the last race of a Grand Prix the game reset itself
  (`GP WAIT Timeout`, `OSResetSystem`), twice. Its log shows the render and decoder threads taking 160 to 474 ms to get from
  one log line to the next just then (3 ms otherwise), and six lines in a row about 285 ms apart: each write, `fflush` under one
  mutex, was holding the next logger, the decoder included, past the second the game gives the GPU. Why the card was that slow
  then is not known (no card save in the window; the console runs its memory at 2,933 MHz). A write of 100 ms or more is now
  logged; a line that finds the ring full is dropped and counted; a crash or abort waits for the ring to be written
  (`tests/test_log.c`, on the real `log.c` with a pipe nobody reads). Ryujinx 1.4.0 (2026-12-27): boot, the title, a VS race
  loaded, then a quit forced by a throwaway build: 3,485 well-formed lines through `Shutdown complete`, none dropped, no thread
  left behind (heap check at exit). Not run on a console.
- `nx_watchdog.c` (started by `game_run.c` around the game's `main`): when the log stays silent
  for 5 s it pauses the game thread, then the render thread (`svcSetThreadActivity`), logs each
  one's PC, LR, registers and frame chain as ELF offsets (`svcGetThreadContext3`) and resumes it,
  three times per stall. A game that
  spins logs nothing and Ryujinx shows no PC: resolve the offsets with `addr2line` on
  `fzerogx_game.elf`. Works on Ryujinx 1.1.1375 for a thread that waits or makes system calls;
  for a guest thread that spins (the race set-up hang at `5c6638905`), Ryujinx never returns from
  the pause, so the watchdog logs `pausing the game thread` first and then nothing: that line
  alone means a spin, to be located on the console or with a trace build.
  The frame walk validates each record (16-aligned, above the previous one, within 1 MiB of the stack pointer, mapped readable
  by `svcQueryMemory`, as the CPU profiler does): with the game thread stopped by a debugger the walk read `0xf9412c00f00018a0`
  as a frame pointer, the watchdog thread faulted, and the exception handler's `svcBreak` ended the process (console, 2026-12-08:
  the first attempt with the Atmosphere GDB stub, a breakpoint on every task registration silencing the log for 5 s).
  The story movie's missing picture (M-131) was the port's: the planes held the picture (the game's own dump, then the renderer's view of the same
  bytes and the reference TEV model on the same texels all agreed) but every capture of the presented image was black, with only the movie's state drawn
  and with the fade hidden, and the movie's trace line said `z-0.000`. The quad (`FIFO_Z` 0.0001) lies just in front of the 2D camera's near plane and
  deko3d's depth clip removed it whole, whereas the GameCube clamps an orthographic draw's depth. `xf_main.glsl` now clamps the depth of orthographic draws
  (`xf_reg(0x26) != 0`, w is 1) to the viewport range, perspective draws keep their clipping; confirmed on the console (2026-12-08, `abbee18`): the intro of mission 4
  shows the picture (mean colour of the middle half 85 72 75 after the fade-in, letterbox bars black), with or without face culling. Measuring it cost a
  crash: a 1.7 MB capture written on the render thread held it for over a second and the game's `GP WAIT` timeout sent it into its reset path (M-146), so a
  capture inside the render thread stays at 320x180, and every capture's log line gives the mean colour of its middle half and the share of near-black pixels.
  The same walk is now shared (`fzgx_frame_at`, `nx_abort.c`) by the CPU exception handler and by `diagAbortWithResult`: the handler's own walk
  had followed the main thread's chain past its end into garbage (`0xf9413c00f00018a8`) and taken a second exception that hid the end of the
  report (console, 2026-12-08, the story mission 4 crash of M-147: 24 identical `frame` lines, no more registers).
- Debugging on the console with the Atmosphere GDB stub (2026-12-08, owner's console on the LAN): `system_settings.ini` needs
  `enable_standalone_gdbstub = u8!0x1` (and `enable_htc = u8!0x0`) under `[atmosphere]`, Atmosphere >= 1.2.4, a reboot. From WSL:
  `gdb-multiarch`, `target extended-remote <ip>:22225`, `monitor wait application`, launch the game from hbmenu, `attach 0xNN` when
  gdb prints it (attaching to a game already running fails with `failed: 01`), `continue`. The NRO base is the first `r-x AliasCode`
  line of `monitor get mappings`; `symbol-file <elf of the same build> -o <base>` then names every frame. Python breakpoints whose
  `stop()` logs and returns False work for a few dozen hits; hundreds a second (`fn_1_435C`, `fn_1_3F8C` in a race) leave gdb deaf
  to SIGINT: log the first 16 hits, then disable. The game's task managers can be walked from `lbl_1_bss_DAC` (current manager;
  slots at +0x28, nodes 0x40 bytes with `func` at 0 and `next` at +0x10, pause mask at +0x1C). Reading the *current* manager is not
  reading the race's: `fn_1_37AA8` selects three of them a frame (M-145).
- A game `OSPanic` logs the frame-record chain (`fzgx_log_frame_chain`, `nx_abort.c`) after its
  message, as ELF offsets. Frame 0 is `on_panic`, then `OSPanic` and the SDK function that
  panicked; the game's caller follows.
- GOT guard (`game_run.c`): a copy of the GOT is taken when the game's `main` starts, and each line
  the game reports first compares it. The first line after an overwrite logs the changed slots (ELF
  offsets, old and new values). A NULL read through a global then shows where its slot was hit.
  Ryujinx's register dump is taken at the start of the JIT block that faulted, not at the faulting
  instruction: check a GOT theory with the guard before believing it.
- On Ryujinx with the USA disc (`f6a18f4dd`):
  - `main` gets past its set-up, keeps a 64-bit arena (M-033 fixed), runs the whole of `GXInit`
    and the display set-up of `fn_80071D30` (M-036, M-037 fixed), and switches GX FIFOs.
  - It reads `fze.str` and links `fze.sample.rel` (M-038 fixed), whose `_prolog` decrypts
    `enemy_line/line__.bin` (M-039 fixed). The game links module 1, runs its `_prolog`, and loads
    and decodes `./font/fnt_asc_24x24.bin` (M-040, M-041 fixed).
  - It opens `bmp_e/bmp_com.tpl.lz` by entry number (`DVDFastOpen` is traced) and loads its 19
    textures (M-044 fixed).
  - It loads `game/cardata.lz` and maps it at 0x23800000 (M-045 fixed), then starts the sound
    (`fn_1_9FFD8`, `sound.c`). It creates the four sound threads (priorities 8, 12, 14, 24) and
    allocates from heap 0, which `fn_1_44B4` creates over 0xDF4E0 bytes. The allocations are
    0x28000 bytes, then 0x100 inside `fn_80068BFC` (freed again by it), then 0x974A0.
  - At `0c06854e3` it then died on a NULL access: `fn_800631EC` initialised the sound engine's 16
    tracks, declared `SndTrack[16]` (0x580 bytes on AArch64) over a `u8[1344]` definition. The last
    0x40 bytes landed on the heap's state, which the port's link puts right after the table:
    `OSCheckHeap: Failed HeapArray in 848`, then a NULL write (M-047, fixed for this table in
    `1bf8c8bf2`).
  - At `e40aa622b` the heap is intact and the sound start-up reaches ADXT create (`fn_8004CD70` →
    `fn_8004B4E0`). It dies there on a write to address 0 in `fn_80057DB8`: the stream joint's
    function table keeps 32-bit reserved words, so the call for `get_count` (offset 72) lands on
    `get_chunk`, one slot further, which writes through a missing fourth argument (M-048, fixed in
    `bb961e5a9`). The frame chain gives the calls; the PC (`mutexUnlock`, `x0` = 0) is the start of
    the faulting JIT block, not the faulting instruction.
  - At `cce01cffc` the sound start-up completes. main_rel's `_prolog` then calls `fn_8007785C`
    (`fn_1_ECC` → `fn_1_A96FC` → `fn_1_451C`), which allocates the display's matrix tables through
    `fn_80071794`, a `void` wrapper whose callers expect a value. Its hook gets no size and returns
    0, and the table's fill writes to address 0 (M-049, fixed in `7e43d7b89`).
  - At `ee372625b` `_prolog` gets through the display set-up and loads the first game mode's module:
    `fn_1_A96FC` asks for `fze.advertise.rel`, mode 0, which the USA disc does not have.
    `DVDOpen` logs the missing file, the game's `OSPanic` follows, and `on_panic` stops the game
    and goes back to the launcher (exit -2) with the frame chain. The mode is 0 because
    `fn_1_ECC` reads its own copy of the pending-mode request, never written (M-050, fixed in
    `bcd0c2a9d`).
  - At `9c81825b4` the game opens `fze.title.rel` and shrinks the module's buffer with `heap.c`'s
    `fn_80009CD4`, which walks the heap cells by PowerPC offsets through `u32` words. Ryujinx stops
    on an access at 0x326000, the arena address 0x200326000 cut to 32 bits (M-051). An unmapped
    address that matches the low half of an arena or heap pointer points to such a truncation.
  - At `71b216520` (M-051 fixed in `89f1afd68`) the resize runs, and `make heapcheck-nro` reports heap 1
    corrupt right after it: `fn_1_A5AA0` read the REL header's bss size natively (0x556 on the
    disc, 0x56050000 read) and asked the resize for that much. The next allocation from heap 1
    returns 0 and a write through it faults at address 0 (M-052).
  - At `2a6b85d69` the heap stays sound and the title module links, though with its own image as bss:
    the header structure's function pointer moves fixSize to 0x50 on AArch64 (M-052, reopened).
    `OSLink` now logs a bss inside the module's image and does not clear it. The title then asks
    for submode 158, and `fn_8_B7C` reads the submode table with a 16-byte PowerPC entry: it calls
    a name string, and Ryujinx stops on an undefined instruction (M-053).
  - At `233ecb4dc` (M-052 and M-053 fixed) the title module links with its bss past its fixed part, its
    `_prolog` runs, and its submode code opens `bmp_e/bmp_logo.tpl.lz`. `make heapcheck-nro` reports
    heap 1 corrupt before the texture bank's allocation: the task-node pools the `_prolog`
    allocated with their PowerPC size (0x173C, 0x2420 needed) overran the next cell (M-054).
  - At `c0ed0790e` (M-054 fixed) the heap check stays silent, the logo texture bank loads, and the title
    opens the sound effect bank `/snd/normal_se/PACK0.bin`. Its copy into a bank slot faults at
    0x2FE000: the slots' base is the sound engine's work buffer cut to 32 bits, because
    `fn_80068BFC` takes it as `u32` through an unprototyped call (M-055).
  - At `1108ee231` (M-055 fixed) the sound effect bank is copied, and the title's task runner `fn_8_AA8`
    selects a task pool that reads 0: the `_prolog` stored it through a view of `lbl_8_bss_0` that
    spans several retail objects (M-056). `fn_1_407C` then faults reading the pool manager.
    Ryujinx reports a faulting address rounded down to its page (0x2FED00 showed as 0x2FE000, a
    read at `NULL + 0x1C` as 0): compare it with the registers before trusting it.
  - At `6cff9afe3` (M-056 fixed) the title runs its tasks and draws frames, and loads
    `bmp_e/bmp_adv.tpl.lz` through main_rel's file loader into a work buffer whose address was cut
    to 32 bits at start-up (M-057). The DVD layer refuses the read and the game stops on its own
    `OSPanic("load.c", 0x150, "cannot read file")`, back to the launcher.
  - At `1306f8689` (M-057 fixed) the title loads its banks and draws 300 frames, then `fn_1_F7A20`
    fills its time tables through `fn_1_F2740`, which indexes a table with `(a - 1) * 6 + b` in
    `u32` for `a == 0`: the read lands 16 GiB past the table (0x40897C000; M-058). The register
    dump gives the index away: the table base plus `4 * 0xFFFFFFFA`.
  - At `7b0ea8dd5` (M-058 fixed) the title screen runs at 60 frames a second, 173 draws a frame, for
    about 40 s. The game then loads `bmp_e/bmp_selac.tpl.lz` and `init/sel.gma`, and the AV
    library's model loader `fn_80078DA8` relocates the `.gma` from its header read natively: it
    faults at 0xE05E14E0 (M-059). The watchdog's "log silent" lines between two `gx_dk: frame`
    lines (one every 300 frames) are not a stall when the next frame line follows.
  - At `b57f8d4d6` (M-059 fixed) `init/sel.gma` loads, and the title's name entry `fn_8_EFA4` reads
    its menu entries at PowerPC offsets: `strncpy` gets a source of 0x0878D25800000000 (M-060).
    In Ryujinx's default memory mode (`HostMappedUnsafe`) such a wild access kills the emulator
    itself, with nothing in the guest log; Windows' Application log then shows an
    `AccessViolationException` in `ARMeilleure.Translation.Translator.Execute`. Running once with
    `memory_manager_mode` set to `HostMapped` in `Config.json` (backed up and restored, md5
    checked) gives the guest fault with its stack and registers instead.
  - Before the probe fix below, some runs drew three frames and then nothing: the game probes the
    memory card every frame while it is not mounted, and each probe loaded the whole 2 MiB image
    from the SD (a watchdog sample of such a run was inside that load; 3 of 5 runs stalled before
    the fix, and neither of the 2 complete runs after it did). A traced build once also jumped to
    0xFF through `lg_view.c`'s draw hook
    `lbl_801A6CAC`, which nothing in the source writes with that value: a stray write that only
    that build's layout put there, not chased further.
  - At `c5c21abf9` (M-060 fixed) the name entry gets past its menu entries and calls the selection
    screen's `fn_1_133E04`, which dereferences a model's 32-bit MMU handle (0x805D14E0, the
    first model of `init/sel.gma`) as a pointer (M-061). Ryujinx's register dump starts at
    `fn_1_56000`, a three-store function the caller had just called: the JIT block went on past
    its return, and the faulting load was the caller's, after the return address.
  - At `60c6e5b85` (M-061 fixed) the selection screen's set-up gets past the model, and the name
    entry's `fn_8_DD64` copies a NULL text with `strcpy`: it reads the option table through a
    local view of the wrong size (M-062).
  - At `1bb31d8da` (M-062 fixed) the game ran on with nothing drawn after the menu files loaded: the
    port's decoder had no address map (see the render path). With it, and with the FIFO decoded
    from a copy, the AV logo, the title and the menu draw (frame 600: 268 draws, 113 textures).
    The name entry's NG-word filter `fn_1_14CEB8` then reads NULL word pointers from two zeroed
    copies of its tables (M-063).
  - At `3cf2aebad` (M-063 fixed) the name entry runs and draws to frame 900 (273 to 319 draws a
    frame); when it closes, `fn_8_FF9C` reads its task handles at PowerPC offsets and releases
    task 0x70000 (M-064).
  - At `da0b4b0af` (M-064 fixed) the game goes on to the memory card, whose task runner `fn_1_B4AC0`
    calls a state handler read at a 4-byte stride from a table of 8-byte pointers (M-065).
  - At `a7f9ff445` (M-065 fixed) the memory card task runner reads `./memcard/sys_e.bin`; at 28.7 s the
    heap check finds heap 1 corrupt: `game.c` allocated its 20-node task pool at its PowerPC size
    (0x80C bytes, 0xE68 on AArch64) and `fn_1_3CF0` wrote past it into the next cell (M-066). The
    game faults at address 0 a second later.
  - At `bf3ac65fb` (M-066 fixed) the heap stays sound. After the title (frame 300 at 24 s) the game
    reloads `/snd/normal_se/PACK0.bin` and sets up the race machines; the machine reset
    `fn_1_22F90` reads the body's pointer slots at PowerPC offsets and `memset`s
    0x00b0778000000000 (M-067). In `HostMappedUnsafe` mode this kills Ryujinx itself
    (AccessViolationException in the Windows event log); `HostMapped` gives the guest fault.
  - At `4fa80e16e` (M-067 fixed) the reset reaches the machines' track-query records and clears 0xC8
    bytes of 0xC0-byte blocks: at 18.3 s the heap check finds heap 3 corrupt (a cell's `prev` is
    0, the `alloc(0xC0)` below it ends at its header), and the game faults at address 0 in
    `fn_1_C487C` a second later (M-068).
  - At `f04f46a66` (M-068 fixed) the heap stays sound through the machine set-up; the CPU set-up
    `fn_1_C489C` reads the CPU block pointer at the PowerPC offset 0x484, gets 0, and faults at
    address 0 at 14.3 s (M-069).
  - At `0c150c85a` (M-069 fixed) the machine set-up completes; the race loader opens disc file 3907
    as an ARC archive, and `ARCInitHandle` (`dol/arc.c`) compares the big-endian magic natively
    and stops with `OSPanic ... bad archive format` at 15.6 s; the launcher logs the panic and
    leaves the game cleanly (M-070).
  - At `ae4996421` (M-070 fixed) the same panic remains: disc file 3907 is `vehicle/rgaze_e.arc.lz`,
    and a trace build (`make trace-nro TRACE_FUNCS=...`) shows the loader reading it raw, because
    its suffix test reads `d + 0x58` from a 4-byte object (M-071). The decomp's LZSS, run on the
    same file on the PC, gives the ARC magic: the data and the decoder are sound.
  - At `77554535f` (M-071 fixed) the race set-up loads its archives (some forty `DVDFastOpen` from
    18.2 to 21.7 s, the `.arc.lz` ones decompressed), then the burner object's init `fn_1_9885C`
    reads its owner pointer as a `u32` at the PowerPC offset 0x48 and faults at 0x7C at 22.1 s
    (M-072).
  - At `fc5340282` (M-072 fixed) the burner objects initialise; the race set-up loads its models
    (the game's own `ARCOpen` warnings for `gazelle_100.tpl` and `.gma` under `/chara/` are
    followed by reads from the disc) and sets up 30 shadow maps in a block sized for 0x4C-byte
    records while `ShadowMap` is 0x60: the heap check names the block `car.c:1996` (M-074), and
    the game faults at 0x3E3B6000 at 17.7 s.
  - At `232f2dc3d` (M-074 fixed) the heap stays sound through the race set-up, and the fault at
    0x3E3B6000 remains (14.9 s): `fn_1_A8270` passes the driver model object's `unk_104` to
    `fn_80071268`, and that field holds 0x3E3B60AF, a float `fn_1_A7B5C` stored through another
    view of the same object (M-075).
  - At `5c6638905` (M-075 fixed) the race set-up hangs instead of faulting, in the heap-check and the
    plain game builds alike: after frame 300 and the driver models' loads (`gazelle_100.tpl` and
    `.gma` from the disc), no frame is presented and nothing is logged, while one guest thread
    keeps a host core busy. A trace build places it after the sixth `fn_80071268` call from
    `fn_1_A8270`, which never returns to a traced call; `fn_80071268` itself is bounded by a
    count `fn_80078DA8` reads big-endian. The watchdog's pause of the spinning thread never
    returns on Ryujinx (see the watchdog above), and a finer trace build faulted earlier at 0xFF,
    the layout-dependent jump seen once before. Cause not found yet.
  - At `77db8c473` `fn_1_A8270` reads the `.gma` record's flags big-endian (`771e5a9d3`); the hang
    remains at the same point (14.5 s). `fn_80077F8C`'s model walk reads its counts big-endian and
    is bounded too.
  - At `d1e0b7ac4` the hang is gone: `fn_1_3EF14` copied the game task object with its LP64 size into
    callers' 0x14B8-byte stack buffers, `fn_1_8DBB0`'s on the race set-up path among them
    (`a6026944d`). The game then faults at address 0 at 21.0 s: `fn_1_7ACDC` formats the course
    map's file name from a pool copy cut before its terminator, the load returns NULL and
    `fn_80077BD4` reads it (M-076).
  - At `b4f661d35` (M-076 fixed) the course map loads; the motion loader `fn_1_9D420` then indexes
    two five-pointer tables allocated as 0x14 bytes and faults at 0xA00000000 (M-077). In
    `HostMappedUnsafe` mode this kills Ryujinx itself; `HostMapped` gives the guest fault. The
    fault's JIT block starts in the port's `LCQueueWait`, a `return 0`: the dump's PC is a
    callee that returned, as the caveat above says.
  - At `b4b194c0b` (M-077 fixed) the motion tables are allocated as 0x28 bytes, and the game faults
    while `fn_1_4630` clears the second one: once the locked cache is enabled, `fn_800793D4`
    writes the buffer whose address `fn_800791A4` cut to 32 bits (M-078). The fault address
    moves with the layout (0 and 0x6C5192000). The heap check now logs any game allocation that
    returns NULL (`fn_1_4630` clears the block even then); it logged none here.
  - At `a259a586d` (M-078 fixed) the fault stays at address 0 in the same place, which corrects the
    previous reading: the dumps' registers already showed the 0x28-byte clear done, and the JIT
    block, started in `LCQueueWait`, ran on through the returns into `fn_1_9D420`, whose motion
    loop calls `strlen` on a name read from a zero-filled layout copy (M-079). M-078's truncation
    was real but not this fault.
  - At `c5ec3810f` (M-079 fixed) the motion names are right and the fault at 0 stays: `fn_1_9D420`
    walks the course's `ColiSub54` records (0x58 bytes) as 0x50-byte local views, so the model
    name chain reads NULL (M-080). The ADX decoder now reads its stream big-endian; the run does
    not reach audio playback yet, so it is not judged.
  - At `9821e4f78` (M-080 fixed) the motion loader gets past, and `fn_1_9AABC` faults at 0 on the
    NULL `fn_1_D3A4C` returns: it asks the disc for `s0x8895780t.`. Its pool copies hold the
    retail bytes as `u32` words read through a `char` view, so every four bytes come out reversed
    on AArch64, and its second format has no terminator (M-081). `DVDConvertPathToEntrynum` now
    logs its first 16 misses with the current directory, since the game's own loader reports
    none.
  - At `a54c17c07` (M-081 fixed) `fn_1_9AABC` loads the stage background's `.tpl.lz` and `.gma.lz`,
    then faults in `strlen` inside `fn_1_9CF78` on `0x8098637f80986720`, two 32-bit handles read
    as one pointer: the filter walks the model's 8-byte entries as 16-byte records (M-082).
    `HostMappedUnsafe` mode only shows Ryujinx dying; `HostMapped` gives the guest fault.
  - At `0c60fd91a` (M-082 fixed) the filter matches the stage model's names and calls the stage's
    callback `fn_1_DCB9C`, which writes at 0x1584 through a NULL `lbl_1_data_2A7E0.unk_3C`:
    `fn_1_9AABC` stored the stage work block in its own copy of that object (M-083). The
    `ARCOpen()` warnings about `gazelle_100.tpl`/`.gma` under `/chara/` are not chased yet.
  - At `269e77d6b` (M-083 fixed) the filter matches all 39 names of the fire stage model and the stage
    callback writes into the work block; the walk then reads its list of groups past a 4-byte
    terminator, `0x6D6F746900000000`, which Ryujinx reports as 0x900000000 (M-084).
  - At `f74079116` (M-084 fixed) `fn_1_9AABC` returns and the game opens about fifteen more files; then
    `fn_1_9A1E8` → `fn_1_DAD6C` → `fn_1_9A508` → `fn_1_9D0EC` faults at 0 on a NULL rule table:
    the stage index comes from a static copy of `lbl_1_data_2A7E0` that nothing writes (M-085).
  - At `85c52caa3` (M-085 fixed) nothing faults: the game stops itself with `ERROR in coli.c (0)
    m_search: 00000000` and an `OSPanic` from `fn_1_207DC`, called by the CPU line builder
    `fn_1_C3A0C`, which reads the collision probes at their PowerPC offset (M-086). The launcher
    gets exit code -2 and comes back.
  - At `fdcf4abf5` (M-086 fixed, and the decomp's sweep of the M-081 to M-085 shapes) nothing faults or
    panics: the game thread loops in `fn_1_C3A0C`, which calls `fn_1_214C4` for every record of
    the course's CPU zone table, still in disc byte order, so its -1.0 terminator never comes
    (M-087). The screen stays on its last frame and the emulator keeps responding. Here the
    watchdog's pause worked on Ryujinx: three dumps at the entry of `fn_1_214C4`.
  - At `7804d27d0` (M-087 fixed) the line builder ends, and the outcome changes from run to run: a fault
    at 0xF00000000 in `fn_1_C40A0`, or heap 2 found corrupt at the motion loader's next allocation.
    Both come from `fn_1_C40A0` stepping through the machines with a 0x628-byte view of the
    0x640-byte `CarBody` and writing through the `ai` pointers it misreads (M-088).
  - At `32f4b7e82` (M-088 fixed, second colour pass) the game thread no longer faults and heapcheck
    reports nothing; about 2 s after frame 300 the ADX server thread faults at 0 in `fn_800546A0`
    on a CVFS handle `0x0003D80000000000` (M-089), the first time an audio stream runs. The AV
    fade-out is still red in the captures (M-090).
  - At `f6a18f4dd` (M-089 and M-090 fixed) the AV fade-out darkens to black in the captures, and the
    ADX server thread opens its stream file: `cvFsOpen` calls the device vtable's slot 24 at
    +0xC0, past the 0xA8-byte `u32`-tailed vtable, and jumps to a wild address (M-091).
  - At `837667198` (M-091 fixed) the ADX server opens `adv_gc.adx` and the boot reaches the attract
    demo's race setup, about 24 s in. Two outcomes alternate there:
    - `fn_1_2E268` faults at 0xF00000000. It reads the racer pointers of `lbl_1_bss_3C30.unk_2C`,
      and only the first two are pointers: one bulk write of 4-byte floats fills slots 2 to 29
      (M-092).
    - Heap 2 runs out (`mdlload.c:122`, `som.c:579`), and the caller uses the NULL block.

    To place that write without a debugger, three probes were tried on the heapcheck build. Only
    the third gave an answer.
    - `--wrap` of `fn_80008BA8` and `fn_800793D4` (the game's copy and fill) to log writes to the
      range: the game then faulted at a call through a 0xFF function pointer early in boot, even
      with wrappers that return the real call's `x0`. These two cannot be wrapped as they are.
    - Making the page read-only with `svcSetMemoryPermission`: it returns 0 on Ryujinx
      (HostMapped), but guest writes still go through, so a page watch does not work there.
    - A polling thread that logs a change of the watched words, together with `--wrap` probes on
      the calls of the setup path: it gave the window, between the second `fn_1_D2FB0` and the
      first `fn_1_9A578`.
  - At `9605b0b26` (M-092 fixed in `bb9bc9725`: not a bulk write but `game.c` `fn_1_3181C` reading
    the `CarBody` array through a 0x628-byte `Racer`) the attract demo's race runs. Three runs, two
    outcomes:
    - Twice, the wheel suspension step faults at `0xB19000` in `fn_1_17098`: `coli_b.c`'s view reads
      `CarBody.unk_498` as a `u32` at its PowerPC offset and passes the low half as a pointer (M-093).
    - Once, the background setup faults at `0x80AB8000` in `GXInitTexObjLOD`, called with an MMU
      handle that `fn_1_FB87C` did not translate (M-094).

    Heap 2 did not run out in these runs. The polling probe's "same 50 µs window" was the wrong
    stride's loop storing every slot at once.
  - At `1d35b8665` (M-093 and M-094 fixed), one run with frame captures every 15 frames: the last
    presented frame is 360, the memory card message. The race loop then runs, and before its first
    frame `fn_1_864E8` faults at `0x7EF654000`, called from the background camera `fn_1_9C724` with the
    camera's target index (M-095). The dump's registers do not explain the address, so the cause is
    still open.
  - At `662269b34` (the decomp's view and byte-order round) `fn_1_864E8` no longer faults; the race
    task faults at 0 in `fn_1_17098` on a `TrackQuery` cursor reached through `coli_b.c`. At
    `142df4454` (M-095 fixed in `d9b23c85f`: the other units' 0x620-stride view of the machine array)
    that fault is gone too, and the background step faults at `0x900000` in `cloth.c` `fn_1_1030D4`:
    the stage's spot-light pointers were stored as 4-byte words by `bg_san.c` `fn_1_D8FC4` (M-096).
    The captures still end at frame 360: the race has not presented a frame yet.
  - At `e3fab6214` (M-096 fixed) the background step gets past the lights, and the frame's draw pass
    faults in `ord_tbl.c` `fn_1_545B8` on a wild `next`: the `bg_san` stage allocates its 24-byte
    order-table nodes with PowerPC's 12 bytes (M-097). The captures still end at frame 360.
  - At `ee114bb51` (M-097 fixed) the draw pass is fine. The fault first seen at `662269b34` comes
    back: the race task's wheel collision query faults at 0 inside `coli.c` `fn_1_17098` (M-098).
    A `--wrap` probe on `fn_1_15578` showed its `TrackQuery` arguments are sound. Ryujinx's dump
    gives the registers at the function's entry, so the faulting instruction inside the
    1,832-byte function is still unknown. The captures still end at frame 360.
  - The fault point at `ee114bb51` moved from run to run, even on the plain build: three runs gave
    `bg_san.c` `fn_1_D8F4C`, `som.c` `fn_1_1361C` and `memmove`. So the faults were symptoms, and
    the work turned to finding the corruption itself. Two tools did not help on Ryujinx:
    - the game's own exception handler (`nx_abort.c`): Ryujinx never delivers the exception to it;
    - recompiling one unit with `-fsanitize=null` and a minimal handler: any relink moves the objects,
      and the boot then fails elsewhere first.

    What worked was a watch thread in the heapcheck build. At `f53c4ff39` it saw `OrdTblWork.currPtr`
    and `initPtr` become `0x270DC0` at 8.8 s: `_prolog.c` reads the 8-byte arena pointer
    `fn_1_668` stored through a `u32` view (M-099). The shared work block itself sits at `LC + 0x1C00`,
    clear of `avdisp`'s locked-cache buffer at `LC + 0x2800`. The other fault of that round,
    `0x900000` in `cloth.c` `fn_1_1030D4`, is M-096's shape in another stage's light hook,
    `bg_for.c` `fn_1_DCBF4` (M-100): each row of `background.c`'s stage hook table has its own.
  - At `38c84bf68` (M-099 and M-100 fixed) the order table's buffers are sound, and a watch thread on
    the table's first heads shows a 16-byte record written over `entries[0].drawFunc` once a frame
    (2.0f, a countdown, two words). The draw walk then calls it (M-101). The probe also logged the
    current task of `fn_1_407C`'s manager: none is running at the write, so the writer is in the
    frame loop or the draw pass. The captures still end at frame 360.
  - At `6ebe4d985` (the order-table split fixed) M-101 is gone, and three runs fault in three places
    (M-102). One is a return to a garbage address with no frame chain, the first sign of a stack
    overwrite on this port. To name the frame, every game object was compiled again with
    `-fstack-protector-all` into a separate archive, linked with a `__stack_chk_fail` that logs its
    return address and the frame chain. Unlike UBSan, the option adds code and one global
    (`__stack_chk_guard`) but no data per unit, so the run reached the same point. Its report named
    `live_camera.c` `fn_1_EE44` (M-103). That build is diagnostic only and is not part of the
    Makefile.
  - At `b2cb0efe9` (M-102 and M-103 fixed) the fault is the same in all three runs for the first
    time since `0d0e730a2`: an MMU handle kept as an address in `lbl_1_data_2A7E0.unk_7C` (M-104).
    The captures still end at frame 360.
  - At `ae1ef0fb0` (M-104 fixed) M-101 faults in two runs of three and M-105 (`memmove` at 0 from
    `ARStartDMA`, for `som.c`) in the third. The fault at `0x00E57000` first blamed on `burner.c`
    `fn_1_98F28` was in the walk's next load after that callback (`fn_1_545B8`: `ldr x19, [x19]`
    then `ldr x1, [x19, #8]`): the dump's `LR` and `FP`=`SP` are the caller's, after the
    epilogue. A walk probe (a `--wrap` of `fn_1_545B8` that checks each link before following it)
    found M-101's record over `entries[0].drawFunc` and `entries[1].next` before the draw pass.
    Wrapping the frame loop's calls as well made the boot fault at `0xFF` in `fn_8006CDA8`, the
    layout-dependent fault already seen with other relinks. That fault is M-106: a watch thread
    started from a constructor reads the hooked variable by its ELF offset (`_start` + offset), so
    the probe pulls no archive member and the data layout stays the one that faults (an `extern`
    of the variable in the probe moved it 5.6 MB and the fault went away). When the watched bytes
    change, it pauses the main thread (`svcSetThreadActivity`), reads its registers and frame
    chain (`svcGetThreadContext3`) and resumes it; on Ryujinx a pause costs about 20 ms, so the
    sample brackets the writer between two calls rather than naming the instruction.
  - At `2b2c2ac3f` (round r120) and `4feb4aad7` (M-106 fixed) all six runs fault in the order-table
    walk `fn_1_545B8` on M-101's record (`0x56440000000`, or `0xE57000`/`0xE75000`/`0xEA6000` from
    `entries[1].next`); the captures still end at frame 360.
  - Finding a writer: the port runs one game thread at a time (`os_thread.c`'s turn, `g_running`),
    and the only game code outside it is the AX callback (`ax.c`, between `enter` and `leave`). A
    probe that reads the turn holder and an AX flag the moment the watched bytes change names the
    writing thread; pausing threads to read their stacks (`svcSetThreadActivity` +
    `svcGetThreadContext3`) lands 20-45 ms late on Ryujinx. On the main thread, a check of the
    watched bytes in the heapcheck's heap and `FZGX_MMU_ADDR` wrappers, which most game code calls,
    brackets the write between two such calls and logs the frame chain there. That found M-101's
    writer (a 100-byte file handle holding a 0x80-byte `LoadFile`).
  - At `809795972` (M-101 fixed) the race task runs for the first time: two runs of three fault in
    `coli.c` `fn_1_17098` (M-098), the third at 0 in `fn_80077BD4` on the stage model heap 2 could
    not load (M-105). The captures still end at frame 360.
  - M-098's instruction was found by rebuilding `coli.c` alone with outline ASan hooks
    (`-fsanitize=kernel-address -fasan-shadow-offset=… --param asan-instrumentation-with-call-threshold=0
    --param asan-globals=0 --param asan-stack=0`) and hooks that log the address of each access with
    the caller: every load and store calls a hook, and no redzone moves data. `-fsanitize=null` saw
    nothing there, because the pointer was not NULL but had its halves swapped, an address Ryujinx
    cuts to 36 bits and reports as page 0. At `8c17437c0` (M-098 and M-105 fixed) the three runs
    fault in three new places (M-107).
  - At `1083daa2f` (M-107 #2 and #3 fixed) the runs fault in the load queue (M-107 #1), an effect
    view and `car.c` (M-108); heap 2's corruption is back at the same check count as at `4feb4aad7`.
  - At `3124ae2e0` (M-108 fixed) one run of four runs 197 s without a fault, to frame 10,200 (title
    screen over a black 3D scene, 68 draws and 105 textures a frame; captures with a
    `capture_frames` file on the SD, see `game_run.c`). Another stops presenting at frame 600: the
    game thread waits in `fzgx_fq_acquire` (`gx_frame.c`), from `on_copy` ← `fzgx_gp_run` ←
    `fzgx_gx_game_flush`, for a free frame in the port's frame queue, and the watchdog dumps it after
    5 s of silence. That hang is the port's, not the decomp's. A watch probe on the order table's first head saw M-101's record
    land while `lbl_1_data_2A7E0.unk_68` and `unk_6C` were 0, so the table was not split then.
    The captures still end at frame 360.
  - At `7f25e6747` (GCMF headers read big-endian, M-109 fixed) the 3D scene behind the title renders:
    captures up to frame 3,900 show the logo over the track, then a machine (up to 128 draws and 235
    textures a frame). Two runs of three reach 150 s without a fault; the watchdog's samples during
    log silences show the game thread in `VIWaitForRetrace` and in the port's GX decoding
    (`fzgx_gp_run`), still presenting frames. The third run faults in the burner draw task on a NULL
    pool pointer (M-110). M-107 #1's guard fires once in every run.
  - Both pointers were found by watching them, then by a build whose game objects call a hook on
    every store (outline `-fsanitize=kernel-address`, reads off, `memset`/`memcpy`/`memmove`
    wrapped): a polling thread and checks in the port's DVD, ARQ, ARAM, heap, REL and AX paths only
    bound when a word changes; the store hook names the instruction. The hook must not reach a
    global through the GOT: libnx's crt0 calls `memset` before relocating it (declare the variable
    hidden). The writer was `effect_car.c`'s out-of-range sound-level store (M-110).
  - At `d47b60687` (M-110 fixed) the title screen's 3D scene draws frames larger than one slot of `gx_dk.c` held:
    `VTX_SIZE` (8 MiB, about 77,600 vertices of 108 bytes) and `UBO_SIZE` (4 MiB, about 1,090 states
    at 3,840 bytes) against up to 210,333 vertices, 2,995 states and 60 copies; 232 to 996 frames a
    run are skipped ("frame N too large"). That limit is the port's: the buffers need about 23 MiB
    and 12 MiB a slot. They are now 32 MiB (`VTX_SIZE`), 16 MiB (`UBO_SIZE`) and 4 MiB of commands
    (`CMD_SIZE`, so a frame of thousands of draws cannot run out: release deko3d aborts then), about
    120 MiB of `data_mem` and `cmd_mem` for the two slots; no frame is skipped since.
  - The store hook only sees stores through a pointer: GCC does not instrument a direct store to a
    global at a constant in-bounds offset (`lbl_X = v`, `lbl_X.field = v`), even with
    `asan-instrumentation-with-call-threshold=0`. Such a writer needs the watch thread and the
    port-side checks instead. For a fault at a low address, instrument loads too and log every access
    below 0x10000 with its return address: Ryujinx's PC is the start of a translated unit, which can
    be a callee (`floor`, a hook) far from the faulting load (M-112).
  - At `6c391e907` (M-113 fixed) three runs end without a fault. In two, from frame 374, `gx_dk.c`
    skipped every frame of the title screen's lightning scene (976 and 986 a run, up to 212,161
    vertices, 3,018 states and 60 copies; first written here as the race, which captures disproved).
    The third run stays in the attract loop to frame 2,700; its log silences are the port's frame
    queue wait (`condvarWaitTimeout`) and GX decoding, not a hang. With the larger buffers the scene
    is drawn (859 draws, 128,395 vertices at frame 600) and the next fault is M-114.
  - At `f1c1cb694` (M-114 fixed) no run faults in 150 s, but the title's lightning scene runs at about
    1.4 frames a second on Ryujinx: frames 374 to 600 take some 156 s and the next periodic frame
    line (900) never comes. The watchdog's samples put the game thread in `fzgx_gp_run`'s vertex
    decoding (`decode_vertex`, `component`, `attr_data`), in `on_draw` and in `fzgx_fq_acquire`'s
    wait for a free frame. Decoding 130,000 to 210,000 vertices a frame on the CPU is the port's next
    cost to cut (measure it on the console before optimising: Ryujinx's JIT is slower).
  - First console run (port `dff69d0`, decomp `f1c1cb694`): a data abort 0.9 s after `entering main`,
    a write into a string literal in `.rodata` (M-115), invisible on Ryujinx, which maps `.rodata`
    writable. The port's crash line (`esr` 0x92000xxx with DFSC 0x0F: permission fault) plus the
    ELF of the exact build resolve such faults: rebuild that build in a separate `BUILD_DIR` with a
    decomp worktree at the right head rather than guessing from the current ELF.
  - Second console run (port `253f9fc`, decomp `9e84d2ec2`): frame 304, then a write through a
    `LoadFile *` cut to 32 bits (M-116). Ryujinx loads the NRO at `0x8500000`, below 4 GiB, so a
    pointer into the executable's `.data`/`.bss` kept in a `u32`/`s32` survives there; on the console
    the image sits above 4 GiB (here `0x6fd1…`). A `far` that equals the low half of a register or
    of a nearby image address is this class.
  - Third and fourth console runs (port `0da7397` + the perf lines, decomp `e1b321d0f`, handheld, GPU
    at 307 MHz): no fault, the GPU is the limit. Recording a frame costs 1-15 ms of CPU; the GPU
    time, at EFB scale 2 then 1: one draw 17 / 5 ms, the logo's two draws 118 / ~31 ms, the title
    menu's 138-173 draws 86 / 20 ms; at scale 1 a transition of 290 draws and 2,076 vertices takes
    212 ms and the lightning scene (~900 draws, ~127,000 vertices) 125-380 ms, 3-8 fps. The
    earlier "freeze" after frame 304 was that scene at scale 2. Scale 1 divides the GPU time by
    the pixel count, so the cost is per pixel: the TEV ubershader, the next thing to replace.
  - Fifth console run (specialised TEV shaders, 98 keys, EFB scale 2): one draw 3 ms of GPU (17
    with the ubershader), the lightning scene (~830 draws, ~126,000 vertices) 67-94 ms, 10-14 fps
    (it took seconds a frame at scale 2 before). Scenes of 1,100-1,300 draws still took 200-900 ms;
    the run logged 26 keys the pack lacked, drawn with the ubershader. Next: the XF vertex
    ubershader (62 registers, 67 KB of code).
  - Ryujinx at `d8277858c` (heapcheck build): faster frames now carry the attract sequence past the
    title to the SELECT MODE screen; about 95 s in (frame ~1280), while the sound packs load, the
    game panics "ctgr is wrong" in `bitmap.c` (`fn_1_48004`) through `load.c` `fn_1_479F0`, which reads
    the byte-ordered part of `lbl_1_data_67F0` as native words (M-117). Same panic in the five runs
    since `e1b321d0f`.
  - Ryujinx at `429c8c5ca` (M-117 fixed; heapcheck build with the specialised XF shaders): no panic
    past SELECT MODE. 33-93 s in, every frame waited 2-8 s on its fence while Ryujinx logged "GPU
    processing thread is too slow" and syncpoint waits over 1 s; frames then ran at 60 fps again.
    The run without the XF pack had no such stall: Ryujinx translating the new vertex shaders on a
    loaded host is the likely cost, to be checked on the console. About 283 s in, on the
    selection screen, the game thread faults (`Invalid memory access` at `0x43251000`) under
    `sel_static_disp.c` `fn_1_13C1A0` ← `fn_1_140EE8` ← `font_b_regional.c` `fn_1_4E724`. Resolved
    on the console the same day (M-118): `fn_1_140EE8` reads the disc-order bytes of
    `lbl_1_rodata_85AC` as `u32` image ids, so `fn_1_4EB74` indexes the bitmap table far out of range.
  - At `fc6b07e59` (three more M-117-shaped tables typed, `.mta` conversions bounded): numbers
    unchanged (3,896/3,898, abi-check 979). The heapcheck build, driven by `auto_input`, reaches
    SELECT MACHINE (step 6 at frame 990, 75 s) and faults there at 175 s on M-118's chain, at the
    same address (`0xDE51BF000`) as the console.
  - At `6525142af` (M-118 fixed): numbers unchanged. The heapcheck build stays on SELECT MACHINE for
    4.5 minutes without a fault; there the decoded textures reached 1535 slots and their reset blanked
    the screen, a port bug fixed the same day (texture slots above). The game build then stays at
    ~617 textures and reaches the cup screen.
  - On the console the same build faults after the cup screen (`strcmp(NULL)` in `rob.c`
    `fn_1_92554`): the part tables were 32-bit word arrays read as LP64 records (M-119).
  - At `55c8f78e8` (M-119 fixed): numbers unchanged. The heapcheck build gets past the cup screen into
    the race load (frame ~1800, 1023 textures) and faults at 215 s in `driver.c` `fn_1_A75DC`, whose
    private view of the driver model keeps retail offsets (M-120).
  - At `58be4b92e` (M-120 fixed): numbers unchanged. The race load gets past `fn_1_A75DC` and shows
    the course name; at 261 s the face loader `fn_1_D123C` DMAs a face texture to a garbage address:
    `face.c` sized its pointer lists for 4-byte pointers (M-121). The console run of that build
    faulted at the same address; it ran the course-name screen at 60 fps and the cup intro at
    12-15 fps (GPU-bound, 50-75 ms a frame).
  - At `fe769c765` (M-121 fixed): numbers unchanged. The race load gets past the face loader and
    faults at 180 s in `fn_1_86810`, called with car index 160: `face.c` `fn_1_D2404` walks the
    face entries with a 0x64-byte private record while they are 0x68 bytes on LP64 (M-122).
  - At `61a6c7b99` (M-122 fixed): numbers unchanged. **The race starts** on Ryujinx (frame ~2400,
    290 s): HUD, countdown, the player's machine and the other 29. The stage files are read
    (`st01.gma.lz`, `COLI_COURSE01.lz`, `bg_mut.gma.lz`), but neither the track nor the background is
    drawn and nothing holds the machines: they fall and the race ends in RETIRED (frame ~2700). The
    retry menu's next race faults in `fn_1_D123C` with a DMA to address 0x20 (a face block the heap
    did not give). Both are open.
  - At `4905c63f9` (r170 tables and views, M-124 fixed in the code): numbers unchanged except abi-check
    978. The Ryujinx run (cut by hand before the second race) is the same as before: the race starts
    without track, sky or collision (M-123), and the six ranking portraits are the same helmet because
    every racer loads the pilot "gazelle" (M-125). The M-124 fix is not confirmed by two races in a row.
  - At `3415d496f` (M-123's course id fix, `2a36d98e0`): numbers unchanged. The race HUD now draws the
    minimap's course outline, but still no track, sky or collision, and the portraits are the same.
    The retry menu starts a second race (M-124 holds); about 385 s in, the audio thread faults in
    `AXARTRemoveSound` on a sound that is not in the list (M-126). On the console, `auto_input` goes
    from the title to the race by itself and keeps playing the race screen.
  - At `905dbc081` (M-126 fixed, `9739a3b3d`: the `SndVoice` articulator slots follow the 64-bit AXART
    types): numbers unchanged. The heapcheck build on Ryujinx plays 11 minutes and several races in a
    row (retry menu between them) without a fault, so M-124 and M-126 hold; there is still no track,
    sky or collision (M-123), and the portraits are still the same helmet (M-125).
  - At `3365aa20e` (round r175 and M-123's second defect, the GMA model bounds read big-endian):
    abi-check 980. On Ryujinx the race shows the start platform, the other machines, the minimap and
    six different portraits (M-125 fixed: no more `gazelle_100` opens); the road itself is not
    drawn (the owner confirmed it), the sky is still black, the machine still falls through the floor (RETIRED),
    and 19 `(null).skl` lookups remain. The console build embeds 233 TEV and 75 XF shaders.
  - At `5c60fe8ff` (rounds r180/r185 and M-123's third pass; `771051ea4` was passed through): abi-check
    971. On Ryujinx SELECT MODE shows its nine buttons, the machine selection shows its grid of
    tiles, and the race screen draws more than at `3365aa20e` (the owner sees more on screen),
    but the machine still falls through the floor (RETIRED at frame ~2280, M-123's collision). No
    `(null).skl` lookup is left: the decomp fixed the four `rob.c` sites and the port's `vsprintf` now
    prints a NULL `%s` as nothing, as MSL does. The story mode (M-127) has not been entered since the
    fix. The console build embeds 361 TEV and 99 XF shaders; the previous console run (266 TEV) ran the
    race at 6 fps and logged 95 TEV and 14 XF keys more, since added.
  - At `53a593ddf` (rounds r190-r200, M-123's fourth pass: the collision query's context layouts, the
    sub54 animation tracks, the sky chain's burner types; `be3dc8368` and the regional copies passed
    through): abi-check 972. On Ryujinx the machine no longer falls: it stands on the track for 20 s
    of race time (frames 2880 to 3480, no RETIRED), the grid road, the walls, the tunnel and the
    buildings are drawn, and the lap timer runs; the speed reads 0 km/h with `auto_input`'s A pulses.
    The sky and the signs are not compared with the owner's reference yet. The PCM16 sound banks are
    converted once by the decomp (`sasnd: PCM16 bank wave ... converted to host order` in the log).
    The recording time on Ryujinx is 130 ms per frame (1037 draws), so the race runs at 3.6 fps
    there; the console build embeds 459 TEV and 121 XF shaders.
    Sky, measured on Ryujinx (scratch builds, nothing kept): the huge models of `bg_mut` (`MUT_GROUND_A`,
    radius 28850, the night-city ground; `MUT_STARS_A`, radius 8184, four star panels) pass the game's
    culling, reach the draw and are decoded and projected correctly: drawn flat red with the z-test off
    they cover the whole viewport, red with the game's z-test shows only in the sky pixels, and with their
    own material and no z-test they show the city-lights texture. Disabling the backend's face culling
    changes nothing. The black sky is therefore the star panels over black; the cloud dome and the yellow
    line of the owner's reference are not among the 74 models of `bg_mut`.
  - At `da5c2835a` (rounds r205-r215: byte lists read as words, the story movie, regional font copies):
    abi-check 972, probe 3,896 of 3,898, link analysis unchanged. On Ryujinx the story mode goes from
    the chapter screen to the machine screen and opens `movie/story00.sfd` (the crash of M-127 is gone),
    but the screen then stays black: the movie file is never read (no read of 4 KB or more after the
    open) and the frame holds one fade quad (M-129). Port side: the GX FIFO is now decoded at the start
    of every DVD read (`fzgx_dvd_set_read_hook`), because a display list the game called is read when
    the FIFO is decoded: a 6 MB read into the freed arena had overwritten it (the `unknown command
    0x3b` error); and a decoder error drops the rest of its flush instead of stopping all drawing (the
    game then waited for frames until the watchdog). The log lists the DVD reads of 4 KB and more
    (`trace: DVD read N bytes at disc offset`, 600 at most) and the CALL_DL address and size on a
    decoder error. The console build embeds 667 TEV and 130 XF shaders.
  - At `488a48720` (the story stream fix, regional copies, SELECT tables, AX voices): abi-check 968,
    probe 3,896 of 3,898, link analysis unchanged. On Ryujinx the story movie's stream now reads five
    consecutive 1 MiB chunks of `movie/story00.sfd` and then stops (the 5 MiB ring is full and nothing
    drains it): the screen stays black with one fade quad per frame (M-129, the consumer side).
    The TEV key is now normalised (see the shader paragraph): 667 logged keys reduce to 240, and with the
    600 TEV and 108 XF keys the peer replayed from the real disc's 897 GMA files (`tev_spec.py` takes them
    from `disc.norm.log`) the console build embeds 735 TEV (4.2 MB) and 185 XF (8.1 MB) shaders; the menus
    log no missing key any more.
  - At `69e8ccefa` (the story demux fix: the MPS callback and error words stay 32-bit slots, the transports read
    at their retail offsets): abi-check 968 (unchanged), probe 3,896 of 3,898, link analysis unchanged. On Ryujinx the
    story movie's file is now read in six 1 MiB chunks (the demux drains the ring), then the MPV decoder calls
    address `0x100000000` from `fn_12_11254`, which reads its callback through a private 32-bit struct layout
    (M-130); the emulator stops there, so no movie frame is drawn yet.
  - At `a3d98353b` (M-130 fixed: the MPV context views follow the host offsets, the video bitstream is read
    big-endian; the r240 float-to-int, PAL and regional rounds): abi-check 966, probe 3,896 of 3,898, link analysis
    unchanged. On Ryujinx the story movie's file is read to its end (30 reads, 70 s) and the decoder runs without a
    fault, but the screen stays black: with the peer's trace patches every decoded picture leaves `fn_12_27478` with
    a frame pointer, yet `fn_12_33C78` never gets a frame from the display queue (`fn_12_2B25C`), so
    `sFrame.valid` stays 0 and `movie.c` draws only its fade quad (M-131).
  - At `b68b64521` (the save image big-endian, the PhysElem kind mask, replay garage conversion, host-layout fixes across
    effects, collision, car, UI and backgrounds) and `08ba58524` (the missing `fzgx_skl_block_size` /
    `fzgx_noted_block_size` definitions, the Sofdec SFH header read, null returns of the motion lookups): abi-check 954
    at both (506 `data` rows against 517), probe 3,896 of 3,898, link analysis unchanged but for the port's own
    symbol count. `b68b64521` did not link: its `rob.c` used two symbols defined only in the peer's working tree.
    A first bridge, weak definitions in the port, made things worse at `08ba58524`: `game_archive.py` leaves out every
    decomp object that defines a symbol the port defines, so `game_b.o` (with the game's own functions) fell out of the
    archive and the link failed on 216 references. A symbol the decomp defines must never be defined in the port.
    On Ryujinx the owner's real save loads once the card carries its serial number (M-132): the story menu shows chapter
    9, the best time and the machine settings of the save.
  - At `6c850dd13` (M-134 only: the emblem preview's texture object is a host object, `fn_1_FD324` reads the machine
    by name): abi-check 953 (one `data` row fewer), probe 3,896 of 3,898, link analysis unchanged; on Ryujinx the
    story movie runs for 240 s with no fault and no new shader key. The CUSTOMIZE freeze on the console is not retried
    yet. The link map shows `lbl_1_data_3EFB0` (8 bytes, a byte counter) right before `lbl_1_data_3EFA8`
    (`0x1654c10` / `0x1654c18`), the decomp side's hypothesis for the pointer that held 4. A trace build on the console
    (patch `trace_m134`) did not reproduce the 4: `lbl_1_data_3EFA8` held a sane pointer, its counter 0. The same run
    found M-135: leaving "Apply Emblem" crashes in the heap free of `fn_3_12B14`, a pointer array walked in 4-byte steps.
  - At `b0a3ccf25` (text words big-endian: customize prompts, ghost / operation / title strings, M-133; screen
    rectangles of `bg_cas` / `bg_san`, machine colour tables, `CardSlot` passed by value, `.skl` / `.mal` bounds, and the
    decomp's new `linkcheck.py`): abi-check 943 (10 fewer, one `data` row more), probe 3,896 of 3,898, link analysis 32
    retail data objects with several storages (34 before), Ryujinx story movie 240 s with no fault; 13 TEV and 11 XF keys
    merged from these logs and the console's (797 / 219).
  - At `5aa8e4b5d` (M-135: the emblem editor frees its pool by index, a banks row allocated for 128 pointers; the invisible
    emblem: `FD844_Slot`'s scale fields at the retail offsets, the 128x128 projective pass no longer draws with a
    frustum of 1e-30): abi-check 943, probe 3,896 of 3,898, link analysis unchanged, Ryujinx story movie 240 s with no
    fault and no new key. The emblem screen is not retried yet (console only). On the console the emblem was still
    invisible at `5aa8e4b5d`: the 128x128 pass is a shadow map (a Z8 depth copy) and the overlay samples it with a
    4-map TEV (alpha compare), a port-side rendering question, not a proved decomp defect.
  - At `6c553de75` (M-136: the race start no longer dies on `darks_cv<garbage>.tpl`, the `%d` read register r6 in retail;
    destination = source `sprintf` through a copy; Sofdec counters no longer overlap the callback context): abi-check
    942, probe 3,896 of 3,898, link analysis unchanged; on Ryujinx the Grand Prix starts, the countdown draws and the
    machine accelerates (517 km/h in the owner's screenshot), the story movie runs 240 s without a fault; TEV / XF keys
    804 / 220. On the console the race starts, the countdown draws and the machine accelerates (owner, 2026-12-04);
    the videos still do not show, and the frame rate stays at 30 fps with the GPU at 22 ms a frame (`efb_scale = 1`
    halves it to about 10 ms and the game thread's work is measured next, the `vi:` log line).
  - At `910cb4e8a` (replay text buffer at the host offsets of `unk_34` / `unk_35`, the ghost "empty" test on a u32,
    the PAL sound loader, and the decomp's new `gccsweep.py` / `namedoff_audit.py`): abi-check 942, probe 3,896 of
    3,898, link analysis unchanged, Ryujinx story movie 240 s with no fault and no new key; keys 810 / 223.
  - At `757efa3df` (r330/r340: 5,484 lines of dead host declarations removed, regional PAL/JP copies audited, the
    PAL/JP rodata templates `lbl_1_rodata_92C0` / `lbl_1_rodata_9318` now defined by the decomp, new `idxunder` and
    `threadsites` audits): abi-check 942, probe 3,896 of 3,898, link analysis unchanged (the port's USA-only link
    closes none of the PAL/JP undefined data the decomp lists). On Ryujinx the story run reaches the race load at
    171 s and faults there: `Invalid memory access` at `0x700875000` (the stage's placed-object array lives at
    `0x200875xxx`, so the pointer is 5 x 2^32 too high), PC in `lbl_8006E13C` (`mathutil.c`, scale matrix), called
    from `fn_1_9BBE4` (`background.c`, the placed-object / burner draw loop) through `fn_1_9CC6C` and `fn_1_9AD88`;
    the same last disc read (`0x4f59d104`) ends the Ryujinx runs of `910cb4e8a`, `6c553de75`, `b0a3ccf25` and
    `5aa8e4b5d`, whose emulator logs are gone, so the same address cannot be confirmed. The console race starts and
    runs, so this is Ryujinx / story-stage specific so far. The cause is not found yet (the `Obj` and `ColiSub54`
    strides are asserted equal); reported to the decomp session. One new TEV key, 820 / 224.
  - At `95b107f49` (M-138: `RankingModel`, `DispObject` and `DrawRecord`, views of a `ColiSub54`, now sit at the host
    offsets; r350 adds the `regread` and `heapbudget` audits): abi-check 942, probe 3,896 of 3,898, link analysis
    unchanged. The Ryujinx fault of the story race was the ranking screen writing the object position at the retail
    offset 0xC, over the high half of the `model` pointer of 15 placed objects (the decomp's `m138_trace2` patch
    showed the high word turning into a float at pass 318 of `fn_1_9BBE4`); with the fix the story run draws the
    race for 420 s with no fault (frame 3,900, a Cosmo Terminal race). Removing the OS-CPU hand-over from the GX
    frame queue wait was tried first and changed nothing, so it was not kept. One new TEV key, 821 / 224.
  - At `ccc9f1f22` (M-139: the engine-flame descriptors of the `.fmi` image are byte-swapped too, `burner.c`
    `fn_1_983CC` read them as retail big-endian floats): abi-check 942, probe 3,896 of 3,898, link analysis unchanged,
    no new key (821 / 224). On Ryujinx the story race (300 s, frame 3,300) shows glowing rear lights on the opponent
    machine ahead, which earlier captures never had; the console check of the flames is still to do.
  - At `af37513ec` (r361: `Display151054`, the selection screen's view of a `ColiSub54`, at the host offsets, found by the
    decomp's new `viewshift_audit.py`): abi-check 942, probe 3,896 of 3,898, link analysis unchanged, no new key (821 / 224).
    On Ryujinx the story run draws the story level select (chapter 9 shown) the same as before and the race for 300 s with
    no fault.
  - Console race frames (owner log, 2026-12-05): the game thread's work was 36-73 ms a frame at 12-25 fps, and 91-94 % of it
    was the GX decode (`gx_gp.c` + the recorder), measured by the new `gx decode on the game thread` part of the `vi:` line
    (about 0.5 us a vertex, 1,400 draws and 140,000 vertices in a busy frame; the GPU and the render thread were at 16-25
    ms). `make bench-gx-decode` rebuilds such a frame on the PC (56 ms before, about 20 ms after): the per-vertex matrix
    index defaults and fixed-point scales are computed once per draw instead of per vertex or per component, a draw
    that follows a register-free draw reuses the state record (`gp->state_serial`), and the draw's index scratch is
    kept. Not yet measured on the console.
  - Second console log of the decode work (owner, 2026-12-05): the decode fell from about 70 to 19 ms a frame
    (about 215 ns a vertex), but the game thread still took 17-26 ms, over the 16.7 ms of one retrace, so the game
    missed every second retrace: 30 fps with the CPU (one busy thread out of three cores) and the GPU (15 ms) not
    saturated. To get under 16.7 ms the draws are now cached: a draw whose attributes are all direct is looked up
    by its vertex bytes and the registers that shape its vertices (`gx_frame.c`, "decoded draw cache"); a hit copies
    the packed vertices and skips the byte-swap, conversion, triangulation and packing; entries unused for two frames
    are dropped. `make bench-gx-decode`: 20 ms down to about 9 ms for a race-like frame (the static models of a race
    are the same display lists every frame). On the console's st14 the cache turned out not to pay (`draw_cache_ab`, `9c55543`, 22 windows
    on and 20 off, with the decode profile): 5 % of the draws hit it (294 of 6,009 a frame), its lookups, gathers, hit copies, inserts and sweep cost
    1.3 ms of the decode thread's frame and it spared 0.9 (vertex decode 4.7 ms without it, 4.1 with; pack 1.6 and 1.3), so a frame took 12.9 ms of decode
    with it and 12.0 without (the thread busy 1,318 against 1,248 ms in 2 s, the frames not drawn 12 % against 10 %). The lookups are now held off
    (`dc_adapt`) when, after a frame with a filled cache, fewer than a quarter of the vertices offered to it hit, and tried again after 30 frames for
    two frames (a cache needs one to fill): a menu that draws the same big models every frame keeps them on. Console run of `570bb72` (st14, every debug option off, 52 race windows): the decode thread busy 1,242 ms in 2 s (1,318 with the cache always on, 1,248 with it off), 8.6 % of the frames not drawn (12 % and 10 %), 54.5 fps drawn over 50 perf windows; st17 gives 1,243 ms, 7.1 % and 54.6 fps, so the policy gets the cost of the cache back without a menu setting. 467 new TEV keys and 5 XF keys came from the same log (1,317 / 231).
  - At `84c9b081b` (r380-r410: the bitfield order of the camera view and the air brake sound, the emblem slices, `LineEntry`,
    the short arrays, three more audits): abi-check 942, probe 3,896 of 3,898, link analysis unchanged, no new key
    (1,347 / 243 with the console log of the draw cache). On Ryujinx the story run draws the race for 330 s (frame 4,500)
    with no fault. The game objects are now compiled with `-fno-aggressive-loop-optimizations` (M-140). The console log of
    the first draw cache showed the decode still at about 230 ns a vertex: the game's models use indexed attributes, which
    the first cache did not take; the cache now also takes them, gathering the array bytes a draw reads and comparing
    them with the cached ones (`make bench-gx-decode 1400 100 30 1`: about 8 ms for a hit). The decomp's static reading
    of the two console logs adds that the game's own code takes 1.5-5 ms a frame, and that the GPU alone is at 15-29 ms a
    frame with 12 EFB copies in the busy windows (2 in the lighter ones): both the game thread and the GPU are over
    16.7 ms, so the 30 fps lock needs both lowered; the EFB copies are to be counted per call site.
  - Compile flags added on the decomp session's measurement (1,042 files, 5,567 functions): `-fno-delete-null-pointer-checks` (39 `brk #1000`
    traps in 37 functions gone: car.c, OSRtc, avload, alloc, phys), `-fwrapv` (MWCC wraps signed integers) and `-fno-math-errno`
    (no fallback call to `sqrt`/`sqrtf`). Story run on Ryujinx, 150 s, frame 3,600, no fault. `-ffp-contract` stays at GCC's
    default (fuse): no global flag reproduces MWCC's fused multiply-adds (2,268 at retail), so ghosts and replays imported from a
    real GameCube would need `-ffp-contract=off` plus explicit `__fmadds` at the retail sites (+1 % instructions, 1.4 % in the physics
    files); those recorded on the Switch replay exactly. Owner decision 2026-12-07: `-ffp-contract` stays at GCC's default (`fast`); ghosts and replays from a real GameCube or Dolphin are not a goal, and a replay recorded with one setting does not replay with the other.
  - At `3281670bc` (r420-r430: the complete audit of the bitfield order, 7 more sites: replay recording / pause state, the
    pad button views of the title and memory card menus, the garage halves, the MSL file mode): abi-check 942, probe
    3,896 of 3,898, link analysis unchanged, no new key (1,347 / 243). On Ryujinx the story run draws the race for 330 s
    (frame 6,000) with no fault. `SIBios.c` is not in the game archive, so `__SITransfer` never runs on the host.
  - At `035186203` (r450-r550: exact floating point, TU repairs, the material hook record offset): abi-check 936 (5 `benign` rows
    and one `unparsed` row fewer), probe 3,896 of 3,898, link analysis unchanged. The decomp now has explicit Gekko operations
    (`include/fzgx_ppcfp.h`: `fzgx_fmadds` and the other fused forms as `fmaf`, `fzgx_frsqrte`, the 32-entry estimate, and the
    f64 helpers `FZGX_FRSQRTE` and `FZGX_DNMSUB`); under MWCC they give back the original expressions. The port's `__frsqrte`
    (`src/compat/mwcc_frsqrte.c`, in the game link and in `test_compat`) now calls `fzgx_frsqrte` instead of returning the exact
    1/sqrt: the table is Dolphin's measured `frsqrte_expected` (GPL-2.0-or-later), the one piece of Dolphin the owner admitted
    here (CLAUDE.md), kept in the decomp's header and only called from the port. The decomp's measurement with the helpers in
    place: `-ffp-contract=off` is the setting that makes 1,012 of 1,188 floating-point functions exact (fast 741, on 886) and
    the 170 or so functions where retail fuses go through the explicit helpers, so it is the port's exact setting; the port
    still compiles with GCC's default (the owner kept `fast` on 2026-12-07). Three scenery hooks (`fn_1_103B00`, `fn_1_E87FC`,
    `fn_1_FBFE4`) named the hook record's `state` at 0xC and read or wrote the high half of two pointers (0x18 on the host):
    fixed with `AV_HOOK_STATE_OFS`. Shader keys: the decomp's `shaderkeys.py` (display lists and constant-argument GX calls
    of every disc file through the port's own key functions, the harness copied read-only) lists 10,112 TEV and 240 XF
    candidate keys; its `exact` tier (33 TEV, 42 XF not yet logged) is merged, giving 979 TEV and 287 XF (the 438 sixteen-stage
    keys of one transient build were dropped earlier). Story run on Ryujinx, 240 s, frame 3,000, no fault.
  - At `99894478d` (r560-r600: exact libm and floating-point conversions, stale-object and libm audits, cluster extents):
    abi-check 936, probe 3,896 of 3,898. The decomp's libm entry points `__ieee754_log10`, `__ieee754_rem_pio2`,
    `__kernel_cos` (and `__kernel_rem_pio2`) are now exact (explicit fused operations, same results as retail), newlib's are
    compiled with contraction: `link_game.py` no longer counts them, nor `modf`, as newlib's (`LIBM_FROM_DECOMP`: 39 symbols in 19
    decomp sources left to newlib instead of 44 in 24), so the game archive keeps their objects and the link takes them before
    libm.a (nothing the game reaches calls `modf`, so that one is not linked). newlib's `cos` and `log10` wrappers, which
    `ax/mix.c` uses for its tables, now run on the decomp's `__ieee754_log10`, `__ieee754_rem_pio2` and `__kernel_cos`; `pow` and
    `__kernel_sin` are still newlib's, so those tables are not retail-exact yet. `C_MTXLightPerspective` calls `fn_800885DC` (above), and the REL relink reset (above) is new. The decomp's
    measurement of `-ffp-contract`: 979 functions where GCC's default fuses and retail does not (`off` 973, `fast` 649, `on` 755
    against retail), the explicit macros stay needed under any setting, and the 320 `F-fuse` MED rows all close with `off`: the
    owner kept `fast` on 2026-12-07. Story run on Ryujinx, 240 s, frame 2,850 with a capture every 30 frames, no fault; the log shows each module's
    data kept at its first link (title, sel, story, movie, movie_module) and put back at the second link of story and sel.
  - At `01793b53c` (r610: pragma resets at the end of each collapsed unit, floating-point pins, wide helpers merged into
    `fzgx_ppcfp.h`, hook view): abi-check 936 (unchanged), probe 3,896 of 3,898. The decomp's 24 `#pragma ... reset` lines
    (`fp_contract`, `opt_common_subs`, `opt_lifetimes`, `opt_propagation`, `opt_unroll_loops`) end each block's pragma before the
    next block of a collapsed unit: its MWCC objects are unchanged (4,554 identical, 16 of 16 gate hashes), only the portable
    side changes. `live_camera` `fn_1_11C08_follow` is now exact in all three contraction modes. `mdlload.c` names the hook
    record's word at +8 (`void *unk_8`, checked against `AV_HOOK_STATE_OFS`) and `replay_mode.c` uses `GameTaskHooks`. The
    decomp's link check no longer lists the bounds the port's own linker script defines around each REL module's data and bss
    (`fzgx_reldata_*`, `fzgx_relbss_*`) as undefined: they come from `game_archive.py`, which its replay of the link does not use.
    Nothing to change in the port. Story run on Ryujinx, 240 s, frame 3,689 with a capture every 30 frames, no fault; the
    module relink log lines are the same as at `99894478d` (story reset at 115 s and 138 s, sel at 122 s) and the story race still
    shows the garbled road. Shader keys: the run added 7 TEV and 12 XF (986 TEV, 299 XF merged).
  - At `73231ba33` (r610 tools: callback view and size audits, REL re-entry audit, tumatch `bound` bucket): no source or MWCC
    byte changed, so probe (3,896 of 3,898) and abi-check (936) are the same as at `01793b53c`, and no game run was made. The
    decomp's `reentry_audit.py` lists the REL module state that retail renews at each entry (90 HIGH, 152 MED, 143 LOW, 19
    triaged at that head; about 30 minutes cold, outside `auditall`): read it as what the port's `.data` snapshot and bss reset
    have to cover, not as defects. COMMON objects need the module's bss range to collect them: the port's script does
    (`.bss .bss.* COMMON` over each module's archive members, `game_archive.py`).
  - At `40e18c3d2` (r610 integration: tumatch triage to OPEN 0, customize TU split, host fixes, stable audit keys): probe
    3,898 of 3,900 (two more files, `emb_memcard_b.c` and `emblem_b.c`: `units.json` changed, the probe's source list follows
    it), abi-check 935 (one `data` row fewer), 4,554 MWCC objects identical, 16 of 16 gate hashes on GFZE01 and GFZP01. Host
    fixes the port gets for free: `toolkit_b.c` `fn_3_23A1C` read the two s16 halves of each pool word in native order (the
    customize text lines came out 0x18, 0x17, 0x1F, 0x19 instead of 0x17, 0x18, 0x19, 0x1F), now through
    `FZGX_BE32_STORE` / `FZGX_BE16S_LOAD`; `ord_tbl.c`'s node pool was the retail 0x18000 bytes for nodes that are bigger on
    the host (`ObjPutNode` 0x78 to 0xA0, `OrdTblCtxNode` 12 to 24), so it held half to three quarters of the nodes and every
    caller skips its drawing in silence when it is full: it is 0x30000 now, and `OSReport` says `ord_tbl: node pool full ...`
    at the first refusal and every 1024th after. The decomp named that pool a suspect for the garbled road of the story race.
    Story run on Ryujinx (170 s, frame 4,050 with a capture every 30 frames, no fault, Config.json restored): no
    `ord_tbl: node pool full` line in the log (`OSReport` reaches it: the `OSCheckHeap` lines are there) and the road is
    still garbled in the captures, so the pool is not the cause on this run; next, as the decomp says, the draw cache off and
    `trace_draws` on a road draw. Shader keys: the run added none (992 TEV, 306 XF). Decomp-side audit pending a fix: `sel_b.c`
    `fn_10_12E34` writes the selection screen's IA8 noise texture as native u16 (intensity and alpha swapped).
  - At `a2b798a98` (r620 / r630: movie_module `sfd_lib`, `mpv_dec`, `mwsfdsfx`, `mwsfdsvr`, `sfd_buf`, `sfx_cnv`, `sfd_ply`,
    `sfd_mps`, `mpv_vlc`, `mpv_hdec`, `mwsfdlib` and `sfd_tim` collapsed, `get_line.c` and `sfx_lib.c` hoisted into units that
    own their data, `sfd_hds`, `mpv_cmc` and `sfd_tim` cut by compiler version; `units.json` changes, so the probe's source
    list does too): probe 3,897 of 3,899 (one `data` unit and a dozen split files fewer), abi-check 934 (one `data` row
    fewer), 16 of 16 gate hashes on GFZE01 and GFZP01. Host fixes the port gets for free: `sel_b.c` `fn_10_12E34` writes the
    selection screen's IA8 noise texture through `FZGX_BE16_STORE` (intensity and alpha were swapped), `sfx_cnv.c` `fn_12_1578`
    lost a message literal retail does not have (it shifted the unit's `.rodata`), `SfxLibState` is 0x4A8 bytes (the two words at
    0x4B8 are separate objects), `.bss` extents are declared once per run in a header, and the `ord_tbl.c` / `font_c_regional.c`
    host pools are 0x30000. Story run on Ryujinx (240 s, frame 5,750, no fault, `Config.json` restored): menu, chapter select
    and race reached as before; the road overlay is unchanged. Shader keys: 2 TEV keys added from the console log of the same
    day (994 TEV, 306 XF).
  - At `00ee9ce56` (r640: movie_module `mwsfdsl`, `mwsfdcre` and `mwsfdset` hoisted, `option/_prolog` in three units,
    `customize/toolkit` with a new `toolkit_regional.c` for its 16 PAL/JP objects, `bg_aur` recut into `bg_aur.c` and
    `bg_aur_b.c`; the data objects of these units are now defined in the unit under their retail names, so the
    `src/rel/*/data/lbl_*` files they replace are gone; the new header `include/fzgx_emb_texel.h` defines the EMB_TEXEL
    device once, 839 devices against 841; no MWCC byte changed and both regions pass 16 of 16 gates, as the decomp reports):
    probe 3,897 of 3,899 (the same two files; `collapsed` 286 of 287), abi-check 932 (two `data` rows and one `benign` fewer,
    one `arg_count` new), no strong duplicate in the link analysis. The decomp's audit now reads the table that `mwsfdcre.c`
    defines for the reader interface (35 ADX/SJ/AX rows, `unproven`, known noise of that subsystem). Story run on Ryujinx
    with the heapcheck build (240 s, frame 7,200, courses st13 and st45, no fault, `Config.json` restored): menu, chapter
    select and race reached as before; the road overlay is unchanged. Shader keys: none added (994 TEV, 306 XF).
  - At `506c4d874` (`mwsfdcre.c` declares `fn_12_3AA58` as `u32 (MwsPlayer *)`, as `mwsfdsvr.c` defines it, and the MWCC table
    casts it as the host one does; no MWCC byte changed): probe 3,897 of 3,899, abi-check 931 (the `arg_count` row gone), no
    strong duplicate. Story run on Ryujinx with the heapcheck build (200 s, frame 6,000, courses st16 and st45, no fault,
    `Config.json` restored): as before, the road overlay unchanged. Shader keys: none added (994 TEV, 306 XF).
  - At `d67699c1c` (round r650: `load.c` and `enemy_ctrl.c` hoisted, `driver.c`/`print.c` and the spline units recut, the generator's `head`
    key; MWCC objects unchanged, 16 of 16 on USA and PAL): probe 3,884 of 3,886 (13 fewer files, the same two failing; the
    hoists merge sources into units), abi-check 907 (23 `data` rows and one `benign` row fewer), link analysis without a
    strong duplicate (31 retail objects stored more than once, 32 before). Story run on Ryujinx with the heapcheck build (200 s,
    frame 5,700, courses st02, st14 and st45, no fault, `Config.json` restored): the road overlay is unchanged. Shader
    keys: one TEV key added (995 TEV, 306 XF).
  - At `4de44cdf8` (round r660: `fn_1_4502C` and `fn_1_451D4` moved from `motasglist_b.c` to `load.c`, `LoadRun` under the generator's
    `head` key, `spline_b.c` hoisted; 16 of 16 on USA and PAL, 4,430 MWCC objects): probe 3,883 of 3,885 (one file fewer, the same two
    failing), abi-check 907 (unchanged), link analysis without a strong duplicate (31 retail objects stored more than once). Story run
    on Ryujinx with the heapcheck build (200 s, frame 6,600, courses st02, st15 and st45, no fault, `Config.json` restored). Shader
    keys: none added (1,002 TEV, 310 XF). The decomp's new audit finds `lbl_17_data_63190` declared `u8[0xA40]` in `interview.h` while the
    host object is 5,248 bytes (41 sets of 16 pointers): undefined behaviour with no known fault, a later decomp lot.
  - At `13070f56e` (round r670: `lbl_17_data_63190` declared `u8[41 * 16 * sizeof(void *)]` in `interview.h` (5,248 bytes on the host),
    11 functions moved from `archive.c` to `custom_memcard.c`, `fn_1_789AC` to `screen_effect_b.c`, new decomp tools
    (`rel_diag.py`, `cbslot_audit.py`, `rel_hoist_src.py --extern`); no MWCC byte changed, 835 devices, 16 of 16 on USA and PAL as the
    decomp reports): probe 3,883 of 3,885 (the same two files; `tu_split` 90, `tu_whole` 66), abi-check 906 (one `data` row fewer),
    link analysis without a strong duplicate (31 retail objects stored more than once). The decomp read M-131 end to end and finds
    no width defect in the put/get chain of the story movie: it asks for run-time traces (the list is in its `PORTABLE_TYPES.md`),
    taken in the next step. Heapcheck build on Ryujinx, two runs, no fault: the first, stopped at 88 s (frame 374), printed one
    `OSCheckHeap: Failed 0 <= hd->size in 852` 50 ms after a `CARDUnmount`; the second (293 s, frame 605, 390 draws in a 3D scene, course st29
    loaded) printed none, with the same `CARDUnmount` calls. Both runs were slow (a frame in 0.5 s, "GPU processing thread is too
    slow" and `recording` of 100 to 230 ms even with no draw) because the machine was loaded by the decomp session's jobs (load
    average 4.4): timings of these runs mean nothing, and the heap check was to be watched in the next round: it was the diagnostic's own race (see `65a1dc000`), not a request.
    Shader keys: 52 TEV keys logged, all with word 94 not zero: an artefact of the flag of `50a9fe7`, wrong, corrected and
    removed (see the console run of `df0cec1` above).
  - At `65a1dc000` (round r680: `camera_c.c` hoisted, 835 to 837 devices by the owner's decision, with two pool-order helpers and
    `camera_c_regional.c` keeping the JP and PAL units; then 837 to 836, the `fn_1_12A290` marker of `archive.c` removed by an
    anonymous union in `ArchiveTable`; `screen_effect_b` is not hoisted, only its data windows and a `char[4]` typedef for
    `lbl_1_data_1DCF0` landed; no MWCC byte changed, 16 of 16 on USA and PAL as the decomp reports): probe 3,875 of 3,877 (eight
    files fewer, the same two failing), abi-check 903 (three `data` rows fewer), link analysis without a strong duplicate (31
    retail objects stored more than once). Story run on Ryujinx with the heapcheck build (200 s, frame 7,200, `Config.json` restored,
    no fault). The five `OSCheckHeap: Failed 0 <= hd->size in 852` lines of that run, and the one of the r670 run, are the
    diagnostic's own race, not a heap fault of the game: each is printed right before a `mem:` line (3 of its 20, all in the first 50
    s, while the game loads), and `log_memory` (`game_run.c`) runs `OSCheckHeap` (`fn_800090A4`) on the game's heaps from the thread
    that logs, while the game thread allocates (`OSDisableInterrupts` here is a per-thread flag against the audio callback, not a lock
    between game threads); the game thread's own check before and after every heap operation said nothing in 200 s. Shader keys:
    61 added from the last console log and a Ryujinx run, 4 more from this run (1,491 TEV, 323 XF).
  - At `d4d8ded7b` (round r690: `screen_effect_b.c` hoisted, 27 of 27, 836 to 835 devices and 4,410 to 4,391 units, the regional
    fragment kept, `6D600` and `6D78C` split into the retail objects, the host `screen_fade` moved into the unit; before it `854d101f5`
    made `lbl_1_bss_6D778` a pointer and `fn_1_7ACDC` read `texture_size` and `map_size` at the retail offsets, an LP64 overlap, with
    the MWCC bytes unchanged): probe 3,866 of 3,868 (nine files fewer, the same two failing), abi-check 900 (three `data` rows
    fewer: `lbl_1_rodata_3278`, `3330`, `3344`), link analysis without a strong duplicate (31 retail objects stored more than
    once, as before). `fn_1_7ACDC` is one of M-123's leads, but M-123 stays as it is until a race run shows the track.
    Ryujinx with the heapcheck build: three runs fault the same way, 22 s after the start (frame 374, after `GP WAIT Timeout`),
    in `memset(0x80700000)` of the game's own soft-reset path (`fn_1_D3474`, `RESET_AREA`, request M-146). The control run, with
    the handoff build of `a464e9c` (decomp `65a1dc000`) on the same machine, faults identically, so it is not a regression of this
    decomp; why the clean 200 s run of the previous round did not take the path is not established (the stall of frame 374 is a
    1.55 s interval; Ryujinx's shader and host load are the first suspects, not measured). `Config.json` restored (md5 checked).
  - At `c0e413359` (round r700: M-144 to M-147 taken, `spline_e.c` hoisted, `spline_d.c` recut, devices 835 to 835, units 4,391 to 4,390, no MWCC byte
    changed): probe 3,866 of 3,868 (unchanged), abi-check 899 (one `data` row fewer), link analysis without a strong duplicate (31 retail objects stored more than
    once, as before). Story run on Ryujinx with the heapcheck build: the `GP WAIT Timeout` of frame 374 (a 3,260-draw frame recorded in 355 ms there) no longer
    ends in a data abort: the game's reset path writes into a private buffer (M-146 fixed), reaches the port's `OSResetSystem`, and the app leaves cleanly (`game: left main (0)`,
    `Shutdown complete`, 22 s). `Config.json` restored (md5 checked). M-147's fix (`LoadArgs.d` a `uptr`) is the one the port tested on the console in a scratch tree
    (mission 4 passes its second stage set-up); M-145's livecam byte swap and M-144's `hit_vel` move are not run on the console yet. The periodic log gains a `state:` line
    (`game_mode_state`, `lbl_1_bss_26C28`, the live camera's word at 0x668, read from the game's own symbols) for M-145's checks: the counter read at two moments, and
    the phase the story is in.
    Console run of `3a9677d` (2026-12-08, story mission 4, owner: "it works"): the intro movie, `course_view`, then the race (mode 9, submode 140) at 56 to 60 fps with
    700 to 1,150 draws and 70,000 to 150,000 vertices a frame; `lbl_1_bss_26C28` read 174, then 60, then counted down to 1, and the mission ended into the story menu (submode 135):
    M-145's livecam byte swap and M-147's `LoadArgs` fix are confirmed on the console, no crash, clean exit by the Minus hold.
    Same build, story mission 2 (st38, where M-144 crashed 42 s after the load): a 139 s race at 60 fps, 30 pad events, `retire.adx` loaded at 125 s (the owner retired), no fault; M-144 is
    probably fixed by the `hit_vel` move but the log does not say whether the machine touched the objects that crashed it.
  - At `763f0b294` (round r710: M-148 taken, `spline_d.c` recut into two units and hoisted, `sfd_mpv.c`, `mwsfdlib.c` and `cloth.c` hoisted, the `rlwnm` and flag-helper markers kept as owner
    decisions, devices 835 to 821, no MWCC byte changed): probe 3,860 of 3,862 on both targets (the same two failures; six files fewer, sources merged into units), abi-check 892
    (six `data` rows and one `benign` row fewer), link analysis without a strong duplicate (31 retail objects stored more than once, as before). Story run on Ryujinx with the
    heapcheck build: the same course as r700, the `GP WAIT Timeout` of frame 374 then the game's reset path, `OSResetSystem` and `Shutdown complete` (19 s), no fault; `Config.json`
    restored (md5 checked). M-148 (`HudSource.unk_8` read as `CarProgress *` and `unk_C` as `Obj3C30 *`, by member) is not run on the console yet: the distance counter of a story mission
    is the check. The decomp answered the open question on the four `S-likely` stream rows through `lbl_1_bss_6D774`: they are host-built (`fn_1_D35D4` allocates a distinct 32-byte
    header before the decompressed `.gma`, and `fn_80078DA8` rewrites every `{model, name}` entry as host handles); one risk is unproved, an entry with the marker 0xFFFFFFFF would give
    `unk_0 == 0` and `fn_1_7B2E8_bounds` would dereference NULL, and nothing says the `selst*.gma` files contain one (a log of `count` and of the entries with `unk_0 == 0` would settle it).
    `nm` on the game's ELF (build `7942cf9`) finds neither `__OSReboot` nor `__DBExceptionDestinationAux`, as the decomp's triage of the `rawaddr` rows assumed.
  - At `76e9d1059` (the r710 follow-up: `bg_for.c` merged into `phys.c`, the retail TU being the group `bg_san_d`; M-148 confirmed on the console in the decomp's docs; devices 821 unchanged, no MWCC
    byte moved): probe 3,859 of 3,861 on both targets (the same two failures, one file fewer), abi-check 891 (one `unparsed` row fewer), link analysis without a strong duplicate
    (31 retail objects stored more than once, as before). The Ryujinx run with the heapcheck build reaches the same `GP WAIT Timeout` of frame 374, the game's reset path and
    `Shutdown complete`, no fault; `Config.json` restored (md5 checked). The port names no `bg_for` source, so nothing changed on its side.
  - Console run of `92763ac` (2026-12-09, the owner's race with `frame_skip` auto at EFB scale 2: a freeze, then a crash): the `light frame` line fired 40 times, all in the
    loading and fade screens before the race (1 or 2 draws against an average of 100 to 800, 140 ms after the previous image at the start of each), none in the 36 s of the race
    itself (modes 2/36), so the detector found no black frame in the race. The run ends in `ABORT result 0x367` (2359-0001), frames `dkQueueAcquireImage` (the display copy's
    acquire, mid-recording) called from `render`, 80 ms after a second `gx: decoder error` (`unknown command 0x7`, 0xdc the first time, 31 s earlier): the display list called at
    FIFO offset 2725 (GX address 0x1294d00, 1472 bytes) holds bytes that are not GX commands. The earlier console log (`dec08_ae`) has nine such errors in a race and no crash, so the
    errors alone do not kill the run. The queue-in-error check logged before each frame (`GPU queue already in error state`) did not fire, and the one after the submit neither:
    the fault, if it is one, came after the last submit. `render` now also tests `dkQueueIsInErrorState` right before the display copy's acquire and logs `GPU queue in error state at the
    display copy of frame N`, so the next such abort says whether the queue had faulted. The decoder reads a display list from game memory when it decodes, on its own thread, while the game
    builds the next frame: a display list the game rewrites or frees in between would give exactly these bytes. The debug option `sync_decode` (decoding on the game thread) tells: with it on,
    a race must log no `decoder error`. Open.
  - At `08f383034` (round r720 and the `mpv_umc.c` hoist: `fn_12_12564` becomes an asm function of the TU under `#ifdef __MWERKS__` and the host branch keeps the port's
    `fzgx_platform_set_gqr(4/3/5)` calls; the 27 remaining `__rlwnm` markers become plain comments; ABI declarations aligned; devices 794, MWCC output unchanged): probe
    3,859 of 3,861 on both targets (the same two failures; one `tu_split` unit becomes `collapsed`), abi-check 886 (five rows fewer: one `struct_by_value`, three `void_return`,
    one `data`), link analysis without a strong duplicate (31 retail objects stored more than once, as before). The Ryujinx run with the heapcheck build did not stop at
    `GP WAIT Timeout` (first written here as if r720 had removed it, as was the commit message of `5961f97`: the r730 runs showed it is intermittent, 2 of the 4 runs since r710): it passes the loading screens, shows a race (Captain Falcon, lap 1/3) from 54 s and runs 303 s to frame 11,400 at 27 to 32 fps, with no fault and no
    `decoder error`; the 40 `light frame` lines all fall before the race (20 to 50 s). The five
    `OSCheckHeap: Failed 0 <= hd->size` lines fall on the seconds of the periodic `mem:` line, whose heap check runs from `retrace()` (`src/launcher/game_run.c`), possibly while
    the game thread is inside a heap operation; no `heapcheck: heap N corrupt` report was logged, and the console logs since 6 December show the same lines. No port source changed.
  - Console runs of `5961f97` (2026-12-09, the r720 build with the 855f06a diagnostic, EFB scale 1, `sync_decode` off in all three): two races with the same machine ended at load with
    `CRASH exception 0x101` in `strcpy` (`far 0x73746160`, `esr 0x92000006`, the same `pc`, `lr` and `x1` = the bytes `fats`): M-149, `fn_1_34E08` preloads the player's slot with car
    type 50 and `fn_1_7F518` indexes the 41-entry name table `lbl_1_data_1F4FC` out of range (the host's neighbour is a string; retail's is a code address). The decomp's side prepared a
    host-only fix (`fzgx_car_name`, an empty name outside 0..40, MWCC bytes unchanged; pushed afterwards in `5d8b6a715`). A test NRO with that patch applied in a scratch tree (`5961f97-dirty`, link 12:48Z)
    ran a race on the console with no crash: the log carries `DVDConvertPathToEntrynum: no '_p.arc.lz'` (the empty name, the game goes on), the race ran about 80 s at 47 to 52 fps
    (1,300 draws, 140,000 vertices) and the run ended by the owner's Minus hold; no `decoder error`, no `GPU queue in error state` and no `light frame` in the race, and a 1.97 s
    interval just before the exit (not explained). The earlier crash (`92763ac`) is not tested by these runs, `sync_decode` having been off.
    The owner reports that the screen going black for a few frames was seen only at EFB scale 2. Of the four console logs of 9 December, the `92763ac` run is the only one at scale 2, and
    the only one with `decoder error` (two) and `ABORT result 0x367`; the three later runs are at scale 1 and have neither. A correlation: the cause is not proved. The `light frame`
    lines (33 to 41 a run, 1 draw and 6 vertices, all before the race) appear at both scales, so they do not mark the black frames.
  - At `5d8b6a715` (round r730: the commit fixes M-149 with the host-only `fzgx_car_name` in `car.c`, recuts `title.c` and `operation.c`, moves declarations from `cloth.h` to
    `bg_common.h` and hoists three `movie_module` units, `mpv_lib.c`, `uty_ppc.c` and `dct_fsri.c`): probe 3,861 of 3,863 on both targets (the same two failures), abi-check 885 (one
    `data` row fewer: the `movie_module` rodata unit is recut from `lbl_12_rodata_4E8` to `lbl_12_rodata_668`), link analysis without a strong duplicate (31 retail objects stored more
    than once, as before). Two Ryujinx runs with the heapcheck build: run 1 hit the `GP WAIT Timeout` at 16.7 s, then the game's reset path and `Shutdown complete` at 18.5 s; run 2
    passed the loading screens, entered a race at about 56 s and ran 303 s to frame 10,500 (292 s, about 1,093 textures), with no fault, no `GP WAIT`, no `decoder error` and no `light frame`
    once the race had started. The timeout is therefore intermittent on Ryujinx (hit at r710 and r730 run 1, not at r720 and r730 run 2). The four `heap N failed its check` lines are those of
    the periodic `mem:` check, and no `heapcheck: heap N corrupt` report was logged. M-149 is not exercised by Ryujinx (no custom machine there): only the console's log decides. No port
    source changed.
  - Console run of `04b2d1e` (2026-12-09, the official r730 build; 4:3 stretch, EFB scale 2, `sync_decode` on, 150 s): the game loaded the custom machine of M-149 without the crash (the
    name-table fix works on the official build), ran a race for about 12 s at 26 to 34 fps (1,400 draws) and then crashed in `fn_1_A2E5C` at `far 0x6c0` (M-150: a null `Car::unk_3A0` read
    through `data->unk_6C0`, the same custom machine, 0.7 s after a pad change). No `decoder error` (the decoding was on the game thread), no `GPU queue in error state`, no `ABORT 0x367` and
    no black frame was reported; the 27 `light frame` lines all fall before the race. The 12 s of race do not test the `92763ac` abort, which came after 191 s. A second run of the same build (17:12, 4:3 stretch, EFB scale 2, decoding thread on, 68 s) crashed at the same `pc` and `far 0x6c0` in a race, so M-150 is
    reproducible; the next NRO (`aa99710`) carries the decomp's fix (`3dd44ca44`).
  - At `3dd44ca44` (round r740, one commit: M-150, `sound.c` and `sound_regional.c` read `Car::unk_3A0` through a private view whose pointer sat at 0x3A0 where the host's `Car` has it at
    0x410; the host branch now aliases `SoundObject` to `Car` and skips the sound when the part pointer is NULL, the `__MWERKS__` branch unchanged): probe 3,861 of 3,863 on both
    targets (the same two failures, every count unchanged), abi-check 885 (unchanged, only line numbers move), link analysis without a strong duplicate (31 retail objects stored more
    than once, as before). One Ryujinx run with the heapcheck build (`8cc4d51-dirty`, 16:9, the Ryujinx card has the option on in its own file, so `wide mode` reads 1 once it is
    loaded without the 4:3 stretch forcing): the `GP WAIT Timeout` at frame 374 (18.7 s), the game's reset path and `Shutdown complete` at 19.2 s, no fault, no `decoder error`, no heap
    report. The timeout has now hit 3 of the 5 Ryujinx runs since r710 (r710, r730 run 1, r740; not r720 or r730 run 2). Ryujinx has no custom machine, so M-150 is not exercised: the
    console decides. No port source changed by the round itself.
  - Console run of `aa99710` (2026-12-09, the official r740 build; 4:3 stretch, EFB scale 2, `sync_decode` on, 227 s): no crash and a clean exit (`left main (0)`, `Shutdown complete`). The log
    carries the forcing line and the option was read as wide (`wide mode` 1). The custom machine of M-149 and M-150 loaded and two races ran, 74 s and 56 s, at 22 to 60 fps (42.6 on average,
    up to 1,500 draws a frame, worst interval 604 ms), where `04b2d1e` had crashed in M-150 12 s and 68 s into a race. No `decoder error`, no `GPU queue in error state`, no `ABORT 0x367`, and
    the owner reports no black frame. The 19 `light frame` lines all fall in loading and menu transitions, none during a race. On the decoding thread: at scale 2 with it on, `92763ac`
    showed the decoder errors and the abort (191 s) and `04b2d1e` showed nothing in 68 s (cut short by M-150); with it off, `04b2d1e` (150 s, cut short by M-150) and `aa99710` (227 s) showed
    nothing. That points at the thread but proves nothing yet: one run at scale 2 with the thread on, in a race longer than 3 minutes, will separate the two.
  - Console run of `fa48ab3` (2026-12-09, 4:3 stretch, EFB scale 2, decoding thread on, 210 s, one race of 72 s): the black frames came back with the decoder errors. The race has 7 `decoder error`
    lines (88519 to 88574 s), each followed within 0.1 s by a `light frame` (79 to 102 draws against an average of 500 to 1,000), and the owner saw a black frame about 4 s before quitting, which is the last
    one (88574.25 s, quit at 88578.2 s), after several earlier ones. All 7 are the same: the first command of a display list that the FIFO calls (`CALL_DL`, GX addresses such as 0x1297500, 0x128f1a0
    and 0x1299e80, 1,056 to 1,184 bytes) is noise (`32 f9 2a b9 ...`), so the decoder drops the rest of that flush: the decode thread reads the list after the game thread has reused its memory. The
    count by run: scale 2 with the thread on, two of three races have errors (`92763ac`, `fa48ab3`; not `04b2d1e`, 68 s, cut short by M-150); scale 2 with the thread off, none in the two runs (130 s of
    races of `aa99710`); scale 1 with the thread on, none in three races (254 s). The race at scale 2 averages 46.5 fps with the thread (slot wait 11.8 ms) against 42.6 without (5.9 ms): decoding on
    the game thread costs about 8 %. The cause is no longer a correlation: the decoder's input is garbage exactly when the thread lags, and the bad bytes are the display list's, never the FIFO's.
  - Console run of `2a49ae4` (2026-12-09, 4:3 stretch, EFB scale 2, decode thread on, 150 s): the fix of the line before did nothing, and the log says why: `gx display lists in 2 s` reads 0 and 0 on every
    line, because the game never calls `GXCallDisplayList`: its lists go through `fn_80078344` (`avdisp_mat.c`, called from `avdisp_mat.c` and `avdisp_tail.c`), which writes the CALL_DL command itself.
    The last race (Green Plant: Intersection, `st10`) has 5 `decoder error` lines (91660 to 91668 s), all of the same kind (the first command of a list of 512 to 3,104 bytes reads as noise), and the owner saw
    black screens just before quitting and during the 3-second Minus hold. By circuit, with the decode thread on: Mute City (`st01`) has no error in four races of three runs (`04b2d1e`, `fa48ab3`,
    `2a49ae4`), Green Plant: Intersection (`st10`) has them in two of three races (`92763ac`, `2a49ae4`), Dragon Slope (`st21`, `fa48ab3`) 7 in its race; with the thread off, none on Mute City or on Green
    Plant (`aa99710`). The owner confirms: no black screen on Mute City. The lists that break belong to the circuit's own display code, not to the machines or the HUD.
  - The next fix (not yet run on the console) sits where every list call passes, the port's FIFO writer (`gx_fifo.c`): a 0x40 byte, then the mapping of a pointer to a GX address (`fzgx_gx_fifo_note_address`,
    called by `fzgx_gx_addr`), then that same address, then a size of 16 KB or less, is the CALL_DL written by the game's own code or by `GXCallDisplayList`, and the writer replaces it by the list's bytes, copied
    at the call, so the decode thread no longer reads memory the game has reused. Anything else, bigger lists and calls made while a list is being recorded stay as written. The tests (`tests/test_gx_api.c`, run
    under ASan, UBSan and TSan) check both writers with the list's memory overwritten with noise after the call, and a 0x40 data byte followed by an address mapping that is not a call; the raw-sequence one failed
    before the change. The log line `gx display lists in 2 s` counts the lists copied and the ones left as calls, which shows the cost and what the 16 KB limit leaves out.
  - The Z button: the pad backend now logs the Switch's own button word on each change (`pad: port 1 Switch buttons 0x.. -> 0x..`, 400 lines at most). In the run of `2a49ae4` the console reported A, B, X, Y,
    L (once), ZL, ZR, plus, minus and the D-pad, and never R (bit 7), although the owner pressed R in the menu and in the race: the Switch's R, which the map sends to the GameCube's Z, does not reach the app, so
    the map is not what drops it (the table was read back from the built ELF: R to Z). The owner then confirmed that the R button of that controller is the faulty one: no port bug. L, which the map leaves
    unused, could carry Z as well for such a controller.
  - Console run of `a0ca2a3` (2026-12-09, 4:3 stretch, EFB scale 2, decode thread on, 718 s): no `decoder error`, no `GPU queue in error state`, no `ABORT`, and the owner saw no black screen, in two races on
    the circuits that broke before: Green Plant: Intersection (76 s; five errors at `2a49ae4`, two at `92763ac`) and Dragon Slope (86 s; seven at `fa48ab3`). The display list line shows the copy at work in
    those races: per 2 s about 62,500 lists copied into the stream (151 MB, 2.4 KB a list) and about 1,190 left as calls (29.6 MB, the lists above 16 KB), at 47.0 fps on average (22.6 at the worst), against
    46.5 fps measured without the copy: it costs nothing visible. The 38 `light frame` lines all fall outside the races. The fix is confirmed on the console for these two circuits, each of which failed with
    the code before it. The run ended with a crash in the garage's shop view, M-152 (below in `DECOMP_REQUESTS`): `fn_1_15BB34` stores a pointer into a 4-byte slot of retail whose two `u16` neighbours, at +4 and
    +6, overwrite the host pointer's upper half; the first use faults at `far 0xfffff93bcf70`.
  - At `6412a170a` (round r740 of the decomp, two commits, `83efa46a5` and `6412a170a`): M-152, the two `u16` of the garage shop's cursor (`fn_1_15BB34`, `fn_1_15BBC4`) become two host-only
    objects, `bg_win_cursor_pos` and `bg_win_cursor_hold`, instead of living at +4 and +6 of the 8-byte object `lbl_1_bss_8FD60` that now holds the whole pointer, with a compile-time check
    that the object fits a pointer; M-150b, a second shadow view of the family of M-150 found by the new audits, `fn_1_A2E5C_SoundData` holds `CarPart unk_0[2]` in place of `u8 unk_0[0x6C0]`
    (a retail-layout check that `sizeof(CarPart)` is 0x360); layout checks on `phys.c` for M-144 (no behaviour change, M-144 stays open); `cloth.c` and `bg_common.c` recut at `fn_1_102FD0`;
    config-only hoists of `effect`, `accessory` and `font`; four audits added to the decomp (shadowpad, slotwalk, idxext, ownerwide: classes 45, 48, 49, 50). The second commit only adds M-152
    and class 50 to the decomp's docs. Probe 3,861 of 3,863 on both targets (the same two failures; `collapsed` 308 of 309 and `tu_split` 79 of 79 after the recut, 305 of 306 and 82 of 82
    before), abi-check 885 (unchanged: 463 `data`, 398 `benign`, 20 `unparsed`, 3 `void_return`, 1 `struct_by_value`), link analysis without a strong duplicate (31 retail objects stored more than
    once, as before). One Ryujinx run with the heapcheck build (`5f0c6b8-dirty`, 16:9, the Ryujinx card has the option on in its own file, so `wide mode` reads 1 once it is loaded): the
    `GP WAIT Timeout` at frame 374 (16.5 s), the game's reset path and `Shutdown complete` at 17.1 s, no fault, no `decoder error`, no `light frame`, no `heap N failed its check`. The timeout has now
    hit 4 of the 6 Ryujinx runs since r710 (r710, r730 run 1, r740, r750; not r720 or r730 run 2). Ryujinx does not draw the garage's shop or a custom machine, so M-152 and M-150b are not exercised:
    the console decides. No port source changed by the round itself.
  - At `e1540c47c` (round r760 of the decomp, two commits, `cab93496e` and `e1540c47c`): M-153 is analysed with no host cause proved (the decomp documents a test and a trace), and one defect
    on the way is fixed, `fn_10_4D78` in `sel.c` read `unk_B0`, `unk_C0` and `unk_D0` past the widened course pointer, now at the host offsets (`SEL_PAST_A4`); M-154 is analysed with no host
    cause proved either, and the decomp's side hands the port a host-only trace patch for each (M-154 trace v3 on `memcard.c` and `ghost.c`, M-153 traces on `sel.c`, not committed, built in a scratch
    worktree). The second commit applies 66 config-only hoists (4,372 units, 0 differing objects, `16 files OK` on GFZE01 and GFZP01) and decides the audit backlog of 164 keys, with two host defects:
    `fn_1_13354C` of `sel_static_disp.c` read the `u32` word table `lbl_1_rodata_8700` as `s16`, which swapped the width and the height of the panel bands (now `u16[32]` in `lbl_1_rodata_83C0.c`),
    and `adx_sje.c` wrote the ADX header in native order where `adx_dcd.c` reads it big-endian, which breaks the movie audio of `ADXT_InsertHdrSfa` (now stored big-endian). Host guards: `som.c`
    `fn_1_1304C` rejects a NULL `dst` (heap 2 full, M-105) and `arc.c` `fn_8006A3DC` returns 0 for a NULL `src`; `fn_10_21C20` reads `lbl_10_data_1E80` as rows of six pointers (the old view was 816
    bytes over a 1,632-byte host object, undefined behaviour only). None of these is run on the console. Probe 3,861 of 3,863 on both targets (the same two failures; `collapsed` 374 of 375, `tu_split`
    49 of 49 and `tu_whole` 27 of 27 after the hoists, 308 of 309, 79 of 79 and 63 of 63 before), abi-check 885 (unchanged, only line numbers move), link analysis without a strong duplicate (31 retail
    objects stored more than once, as before). One Ryujinx run with the heapcheck build (`46249c6-dirty`, 16:9): 74 files opened, frame 374 at 23.3 s, the `GP WAIT Timeout` at 24.5 s, the game's reset
    path and `Shutdown complete` at 26.5 s, no fault, no `decoder error`, no `light frame`, no `heapcheck: heap N corrupt` report (the `mem:` line shows heaps 2 and 3 as `failed its check`, as on every
    run since the console runs of 2026-12-06; explained at `b0bbc69ae`: those heaps are destroyed at the end of a mode with `size = -1` (`fn_80009064`), and `OSCheckHeap` reports a dead heap with that text, harmless; the port's `mem:` line now says `heap N not created`). The timeout has now hit 5 of the 7 Ryujinx runs since r710 (r710, r730 run 1, r740, r750, r760). The pair's
    open question, a NULL read in `car.c` `fn_1_8B9B8` when `lbl_1_bss_6D838` is NULL while `lbl_1_bss_3BE0` is not, needs a log line first: not added yet. No port source changed by the round itself.
  - At `5e648b9c5` (one commit after `e1540c47c`): M-154, `fn_1_E9BA8` (the ghost's per-frame runner) called the host's second handler table, `lbl_1_data_3E434`, where retail indexes the first one (`lbl_1_data_3E358 + 0x98`, `lbl_1_data_3E3E4` plus 12 bytes); the 17 functions of the first table, among them `fn_1_ECE04` and `fn_1_EEB44` (the recorder, which sets the "frame recorded" word `fn_1_EF5E0` waits for), were not in the linked game at all, so no ghost file could be created. Found by the port's side from the symbol table of the trace build, confirmed by the decomp's side on the retail assembly, fixed host-only (MWCC arm unchanged); a sweep of the other host `pool_native` aliases found no other wrong one (bug class 52). Not run on the console. Probe 3,861 of 3,863 on both targets (unchanged, with the same unit counts), abi-check 885 (unchanged, the line number of one `ghost.c` row moves), link analysis without a strong duplicate. One Ryujinx run with the heapcheck build (`46249c6-dirty`): frame 374 at 17.1 s, the `GP WAIT Timeout` at 18.2 s, the game's reset path and `Shutdown complete` at 19.0 s, 74 files opened, no fault; the timeout has hit 6 of the 8 Ryujinx runs since r710 (r760 twice). Ryujinx does not save a ghost: the console decides.
  - Console run of the r760 diagnostic build (2026-12-10, `46249c6-dirty` linked 12:40Z, two logs, Time Attack): the "scan stops after 71 files" of the first ghost-save log was the port's own log cap (`CARD_LOG_MAX`, 300 lines, now 3000; the pad log's `BUTTON_LOG_MAX`, 400 events, ended before the saves, now 3000). The replay save works; the ghost menu runs and returns, no ghost file is created and the game stays in mode 2 submode 36 (M-154). Shader keys: the two logs hold 26 TEV keys and one XF key that the pack did not have (`make spec-keys` merged them into the build's key files, outside the tree); one, `tev fab578431ed46942`, had never been logged before, on the Time Attack results screen. In Time Attack the Machine Settings screen shows no big model either (M-153): the log has only Time Attack visits, so the Practice and Grand Prix comparison is still to do.
  - At `b0bbc69ae` (one commit after `5e648b9c5`): M-155, `car.c` indexed the car table `lbl_1_bss_6D838` with `u32` parameters that the callers feed -1 (camera mode 5, no followed car, sets `unk_6 = -1`;
    retail reads the slot before the table, harmless); on LP64 the argument zero-extends and the address lands 4 GiB times 0x640 away. The decomp's side added `CAR_SLOT(i)` (identity under MWCC, `((s32)(i))` on the
    host) to the 7 functions concerned (bug class 53). Probe 3,861 of 3,863 and abi-check 885 unchanged (one `car.c` line number moves), no change at the link; the heapcheck run on Ryujinx reaches frame 374 and hits
    the known `GP WAIT Timeout` (7 of 9 runs since r710), 74 files opened, no fault. Not run on the console.
  - Console run of the diag v4 build (2026-12-10, `46249c6-dirty` linked 16:20Z, log `console_dec10_e.log`, with decomp `5e648b9c5`): the ghost save works (`EEB44-first-frame`, `EF5E0 -> CREATE`,
    `CARDCreateAsync` of `gho_e.bin`, back to the menu), M-154 confirmed. Playing back the replay of the Time Attack race crashes after about 35 s: `fn_1_862A8` (`car.c:5366`) takes the car index as `u32`
    and `fn_1_11ABC` (live camera) passes -1, so the access is `base + 0xffffffff * 0x640` (M-155, proved by the registers, asked of the decomp). The owner reports the big machine model still missing in
    Practice and Time Attack (M-153, open, the traces are with the decomp's side; the run did not visit the Grand Prix). 18 tev keys and 1 xf key were new and are merged into the key files (outside the tree).
  - Console run of the diag v5 build (2026-12-10, `46249c6-dirty` linked 18:31Z, log `console_dec10_f.log`, decomp `b0bbc69ae` with the traces of M-153 and the `fn_1_8B9B8` detector): the Time Attack replay no longer crashes (M-155 confirmed).
    The big ship is still missing in Practice although `fn_1_131C08` reaches its draw call with the stock machine (three times, no early exit). Machine Settings from the Grand Prix ended in `GPU queue in error state` at frame 11123 and
    `ABORT 0x367`, 0.4 s after the screen's first frame (open). Five new `tev` keys merged (1,635 lines in the key file, outside the tree).
  - Console run of the diag v6 build (2026-12-10, `46249c6-dirty` linked 19:03Z, log `console_dec10_g.log`): Practice then Grand Prix in one run. The big ship is missing in Practice and shown in the Grand Prix, with identical
    traces of the game's calls in both (M-153, open: the difference is downstream, in the EFB copy, the sprite or the GX state). No GPU fault this time (the Grand Prix Machine Settings went on to a race), so the fault of the
    previous run is intermittent (open). No `OSCheckHeap` message and no `8B9B8` detector line; the `mem:` line says `heap 3 not created`. Four new `tev` keys merged (1,639 lines in the key file, outside the tree).
    The diag v7 build adds `[cf]` lines to `gx_dk.c` (at most 240 per run): each EFB copy of 160x160 texels or more with its destination, clear and copy count, and the first three draws that read it after each copy, with the
    image's age, blend, viewport, scissor and TEV hash.
  - Console run of the diag v7 build (2026-12-10, `46249c6-dirty` linked 21:02Z, log `console_dec10_h.log`): the `[cf]` budget (240 lines) was spent on the Practice visit, so there is no Grand Prix line to compare
    (see M-153). The diag v8 build (linked 21:09Z) writes a `[cf]` line only when a copy or a read changes (a fingerprint of its values) and adds a `[cf] summary` line every 120 frames per big copy image
    (copies and reads since the last summary, last copy and read command), so the second visit shows even when it equals the first.
  - Console run of the official build (2026-12-10, `f7eb053` linked 21:53Z, log `console_dec10_k.log`, 350 s, a race at the end): no GPU fault and no `OSCheckHeap` line. The owner reports the pilot and machine selection
    screens below 60 fps and suspects missing shaders. Measured on the screens of mode 1 submodes 16, 20 and 18 (stock clocks, EFB scale 1): 45 to 52 fps with 1,450 to 1,520 draws and about 100,000 vertices a frame;
    the decode thread is busy 1,666 to 1,925 ms of every 2,000 (140 to 176 MB of commands in 2 s, about 18 ms a frame), the draw cache holds 217 to 398 entries for those 1,500 draws, the render thread spends 12 ms a
    frame (350 textures hashed, 4.8 MB, 2.6 to 2.9 ms; shader lookups 2.3 ms) and the GPU 12 to 14 ms, so the decode thread is the limit; why it is slow on this screen is not proved (the profile of the debug option
    "GPU profile" would say). Shaders: 31 new `tev` keys (4 log lines each), 8 lines before the selection screens and the others in the race, merged into the key file (1,669 lines, outside the tree); 34,213 states
    of the run were drawn with the all-divides variant; none of the 31 keys appeared during the selection screens themselves, so missing shaders do not explain their frame rate.
  - Console crash of the official build (2026-12-11, `f7eb053` linked 21:53Z, log `console_dec11_a.log`, debug mask 0x1004 = GPU profile on): a data abort in the **render thread**, 4 ms after the owner pressed A on the main
    menu and the game began reading `fze.sel.rel` (`CRASH exception 0x101: far 0x529ff4bc0, esr 0x92000007`, a translation fault at the first byte of the source: `x1` = `x4` = `x19` = far, `x2` = 0xf300 = 62,208 bytes).
    The build named by the stamp was rebuilt from its commit (its ELF had been overwritten by the next round's link; the ELF is now kept as `$BUILD_DIR/elf/f7eb053.elf`): `hash_part` <- `fzgx_tex_hash`
    (`gx_texture.c:332`) <- `texture_handle` (`gx_dk.c:1309`, the hash that follows the decode and the upload of a texture met for the first time) <- `render` <- `thread_main`. `readable()` had accepted the bytes (a source it
    refuses is drawn white), so the memory was released after that check and before the hash, a few milliseconds later. Earlier logs (2026-12-04 to 2026-12-09) hold `not mapped memory, drawn white` lines for sources of
    the same 62,208 bytes at guest addresses near 0x00410c60, so a short-lived object's memory is already known to disappear under the renderer. Which free runs is **not proved** (the log has no line for it); the owner saw
    it once. Open. Mitigation applied, not run on the console: `texture_handle` copies the source (and its palette) right after the `readable()` check and decodes and hashes the copy, which shrinks the window from the
    decode and upload to the copy; the window is not closed, and the hash of a texture met again (after `GXInvalidateTexAll`) still reads the game's memory directly. A race, so no host test.
  - Console tests of the selection screens (2026-12-11, `2d6b1b0` linked 23:16Z, logs `console_dec11_b.log` stock clocks and `console_dec11_c.log` Clocks = boost, both with the GPU profile on, Practice then the selection of mode 1
    submodes 14 to 16 and 20): stock clocks 48 to 52 fps with the decode thread busy 1,636 to 1,923 ms of every 2,000; **boost (CPU 1785 MHz) 56 to 60 fps (59.9 to 60.3 on most windows) with the decode thread at 1,308 to 1,498 ms**, so
    the screen is bound by the CPU and boost nearly clears it. The decode profile at stock clocks (submode 16, per frame, 97 to 104 frames): 18.3 to 19.1 ms = vertex decode 6.7 to 7.0, state build 2.4, pack 2.1 to 2.2, format 0.9, BP 0.8,
    cache lookup 0.4 and hit copy 0.7, others 2.6, for about 10,800 draws a frame of 49,200 vertices decoded (55,800 packed) of which only 405 hit the draw cache (draws under 12 vertices are not cached), 1,590 state builds a frame and
    1,500 of them new. Shaders: the key file now holds 1,671 tev keys (2 new in these three logs); with the 31 keys of the previous round the run used 2,677 specialised shaders and drew 1 state with the all-divides variant
    (34,213 before), so missing shaders are not behind the frame rate. The crash of the previous log did not repeat in these two runs (no `CRASH` line); two runs prove nothing about a race.
  - Vertex decode on the selection screens (2026-12-11, read of `gx_gp.c` and `gx_frame.c`, host bench, nothing run on the console yet). What the code does per vertex: `decode_draw_packed` copies the 132-byte `pproto`
    and then runs one converter call for each attribute of the format; `pack` is only the `memcpy` of those vertices into the frame's vertex array plus the index writes. The console's figures (vertex decode 6.7 to 7.0 ms for
    49,200 vertices and 10,800 draws, about 142 ns a vertex and 650 ns a draw) are the host bench's ratio (about 18 ns a vertex on x86) of 8, the same as the state build's (7.7), so no hidden fault in that bucket **if** the
    screen's format resembles the bench's (position and normal f32 x3, colour, texture f32 x2, direct), which is not known. To stay at 60 fps at stock clocks the decode thread needs about 3 ms less a frame of 18.5, so vertex
    decode alone (7 ms) would have to lose 45 %; it may not get there by itself. The detector for the next console run: while the GPU profile is on, `gx vertex format N` lines (at most 6 every 2 s, most drawn first) give each
    vertex format of the window with its draws, vertices and the vertex-decode time a draw and a vertex (`fzgx_dp_formats_take`, host-tested; the first version missed the unpacked path and the test caught it) and flag the `complex`
    path (NBT with three indices), which runs `decode_vertex` and a pack for each vertex. Not an optimisation: nothing is specialised until the formats are known. `bench-gx-decode` takes a matrix period and a draw opcode
    (`10800 4 50 0 1 7 0x80` is the screen's shape); its host timings were noisy on a busy machine.
  - Console run of the diag v10 build (2026-12-11, `2d6b1b0-dirty` linked 00:09Z, log `console_dec11_d.log`, stock clocks, GPU profile on): the selection screen (mode 1 submode 16) ran at 46 to 47 fps with the decode
    run at 19.9 to 20.8 ms a frame, and the `gx vertex format` lines say what it draws: **every format is direct s16, none takes the complex path**: position s16x3 and normal s16x3 with one, two or three s16x2 texture
    coordinates, no colour (six formats cover about 85 % of the draws: 2 s windows of about 360,000 draws of position + normal + 3 coordinate sets at 790 ns a draw and 162 ns a vertex, 315,000 of position + normal + 1 at 542 ns
    and 122 ns, 160,000 of position + normal + 2 at 695 ns and 140 ns, then three formats of 26,000 to 29,000 draws; 4.4 to 5.9 vertices a draw). Each added coordinate set costs about 20 ns a vertex, so a vertex is about 62 ns
    of fixed work (the 132-byte copy of the prototype vertex, the operation loop) plus 20 ns an attribute. A straight-line decoder for exactly this format was written (`decode_draw_s16`, `vfmt_entry.s16_ntex`; the same arithmetic
    as `convert()`, integer to float then the scale): `test_s16_path` (all three coordinate counts, the fractions of each attribute, the generic path for a colour) checks it bit for bit against the reference decode through
    `run_fifo` and counts the draws on it (`fzgx_dp_stats.s16_draws`); an equivalence test, so it passes on the old code too and says so through the counter. Host figures, taken while the machine was loaded by another
    job (load 17) and so poor evidence: about 15 % off a frame of 10,800 four-vertex draws, nothing on 399-vertex draws; whether the Cortex-A57 gains more (it pays for every indirect call) is for the console to say. The diag v11
    build (linked 00:24Z) carries it: the same `gx vertex format` lines give the per-vertex time to compare with the 122, 140 and 162 ns above, and the profile line counts the draws on the path.
  - Console run of the diag v11 build (2026-12-11, `2d6b1b0-dirty` linked 00:24Z, log `console_dec11_e.log`, same conditions as the v10 run: stock clocks, GPU profile on, selection screen of mode 1 submode 16, no `CRASH`): **the s16
    path works and about halves the vertex time**. Per vertex, v10 then v11: 162 -> 89 to 91 ns (position + normal + 3 coordinate sets), 122 -> 63 to 65 ns (+ 1), 140 -> 77 to 81 ns (+ 2); a draw 790 -> 422 to 445 ns,
    542 -> 281 to 298, 695 -> 385 to 426. The vertex decode bucket goes from 6.7 to 7.6 ms to 4.5 to 5.3 ms a frame, the decode run from 19.9 to 20.8 ms to 16.5 to 17.1 ms on the same scene (10,750 to 10,840 draws, 9,650 to
    9,707 of them, 89 to 90 %, on the path; the scene later shows 11,800 to 12,100 draws and runs 18.2 to 19.0 ms), and the frame rate from 46 to 47 to 52.6 to 58.9 fps (50 to 52 on the heavier scene). The profile's own timers
    cost 1.7 to 1.8 ms of those figures, so a run with the profile off should be faster again; its frame rate has not been measured with this build. Left in the 17.1 ms run (first scene): vertex decode 4.7, other 2.7, state
    build 2.5 (1,510 of its 1,594 builds make a new state), pack 2.4 (the `memcpy` of the vertices and the index writes), format 1.1, cache hit copy 0.7, BP 0.7, XF 0.4, cache lookup 0.4, wait 0.4, triangulate 0.3. One v10 window
    reads 21,669 draws a frame against 10,800 in its neighbours: a counter read at the wrong moment, not a doubled decode (its vertex counts are normal).
  - The rest of the decode (2026-12-11, read of `gx_frame.c` and `gx_gp.c`, `gprof` of the host bench on the screen's shape; the console figures are those of the diag v11 run). Two work items that are done again for nothing, now
    skipped: (1) `vfmt_get` (the `format` bucket, 1.1 to 1.3 ms for 10,800 draws) rebuilt the 28-byte key and compared it at every draw; `gp->cp_serial` (a CP register write that changes a value) now lets it return the entry
    as it was when nothing changed (`fzgx_dp_stats.fmt_reused`); (2) `begin_draw` ran the whole `state_from` (`fzgx_tev_pack` alone was 17.7 % of the host profile) at every change of the state serial, including a change of one position-matrix word, which the record does not contain: skipping it by `bp_serial` and `xfreg_serial` (host test, VERIFY check, 10 to 15 % off a frame where only matrices change) was tried and REMOVED after the diag v12 run: the console kept the record 0 times in 1,431 builds (3 of 694 in another window), because 18,362 BP writes a frame (7,926 changing nothing) alter the registers it reads before almost every draw. Only the vertex-format reuse stays (`fzgx_dp_stats.fmt_reused`; the profile line prints it). Not done, with the figures that point at them: the `memcpy` of the vertices into the
    frame (pack 2.4 ms), the 768-byte state record and 3.3 KB XF block copied for each new state, and the 2.7 ms the buckets do not cover.
  - Console run of the diag v12 build (2026-12-11, `9017a5f-dirty` linked 01:24Z, log `console_dec11_f.log`, 29 s, stock clocks, GPU profile on, debug mask 0x1004): the run ends on the pilot and machine selection (mode 1 submode 16) with `GPU queue in error state at the display copy of frame 957, 1505 draws recorded (last submitted: frame 956, 1505 draws)` and `ABORT result 0x367`, 0.26 s after the last perf window (52.3 fps, GPU 13.3 ms a frame). It is the fault of 2026-12-10 (`46249c6-dirty`, Machine Settings, frame 11123, 1,507 draws, debug mask 0x1000) again: the same message, the same abort, the same order of draws, no GPU error line before it. Correction (v13 run below): the 2026-12-10 run did NOT have the GPU profile option on (its log says `keep_logs` only); only this one did. Open, cause not proved; the v12 changes are not a suspect on the evidence (the vertex-format reuse is exactly the old key comparison, since `cp_serial` counts every write of `gp->cp`, and the state reuse was taken 0 times in 1,431 builds of that window), and the first fault was on a build without them. What the faults have in common is a frame of about 1,500 draws, right after the screen's first frame. The command memory is excluded by reading: the release library aborts with `DkResult_OutOfMemory` (2359-0003) when a command buffer is full, and never calls `cbDebug`, whereas this abort is `DkResult_Fail` (description 1) from `dkQueueAcquireImage` (symbolised with the ELF of the build, `render` at `gx_dk.c:2336`), which is how the release library reports a GPU channel fault. Detector added in the diag v13: the events of the last four submitted frames (draws, EFB copies, shader modules loaded, textures new in the pool and rewritten, pool size) are logged right after any `GPU queue in error state` line, to see whether the fault follows a shader load, a texture creation or a copy. Still to do: a run of the same screen without the profile option.
    The decode on the selection screen (the first heavy window, 1,433 draws a frame): run 15.5 ms against 16.5 to 17.1 ms (light scene) and 18.2 to 19.0 ms (heavy scene) of the v11 log; format 0.8 ms (v11 1.1 to 1.3). The vertex-format reuse works (9,757 reuses for 9,558 draws a frame, counted per call); the state reuse does not: 0 kept of 1,431 builds, 3 of 694 in another window, because 18,362 BP writes a frame (7,926 changing nothing) alter the registers the record reads before nearly every draw. It was dead weight (two serials, a scratch record and a VERIFY branch) and is removed (diag v13). 52.3 fps with the profile on at stock clocks (v11: 53 to 59).
  - Console run of the diag v13 build (2026-12-11, `9017a5f-dirty` linked 06:44Z, on the decomp `393435981`, logs `console_dec11_g.log` with the GPU profile on and `console_dec11_h.log` without it): the first run ends on the pilot and machine selection with `GPU queue in error state at the display copy of frame 1487, 1507 draws recorded (last submitted: frame 1486, 1507 draws)` and `ABORT result 0x367`, 1.4 s after the game state reads mode 1 submode 16 and about 1 s after the first 1,300-draw window. The event journal of the four frames before it is the same four times: 1,505 to 1,507 draws, 2 EFB copies, 0 shader modules loaded, 0 textures new in the pool and 1 rewritten, pool 23,313 KB: no shader load, no new texture, no pool reset (no `decoded textures reset` line in the run) in those frames; the journal does not count new EFB copy images, and the log's last count is 32 images. The second run (profile off, debug mask 0x1000) went through the same screen twice, 12 s of 1,475 to 1,517 draws a frame at 54 to 60 fps, and ended on the exit request (`game: exit requested`, `Shutdown complete`), with no GPU error. So the three faults known (2026-12-10 frame 11123 without the profile, 2026-12-11 frames 957 and 1487 with it) all came 0.3 to 1.5 s after the screen's first frame (the fourth, below, did not), and one clean run is the only evidence about the profile option: it is not shown to cause the fault (the first fault had none), nor to be harmless. Open, cause not proved. The journal rules out a shader load, a new texture and a pool reset in the four frames before the abort; it says nothing about what the first frames of the screen do. Next detector (diag v14, built, not run): the journal now remembers the last 96 frames (about 1.6 s, the span of the three faults), one line per run of identical frames, each with its age before the report: draws, shader modules loaded, textures new and rewritten (with the id and size of the first two rewritten), pool size, the EFB copy images and their pool (so a new image shows as a change), and the destination, size and flags (clear, pixel format) of the first three EFB copies. To do after its run: several visits without the profile to count the faults.
  - Console run of the diag v14 build (2026-12-11, `9017a5f-dirty` linked 06:57Z, log `console_dec11_i.log`, one run, GPU profile off, debug mask 0x1000): the run ends on the pilot and machine selection with `GPU queue in error state at the display copy of frame 2499, 1500 draws recorded (last submitted: frame 2498, 1501 draws)` and `ABORT result 0x367`, in its third visit of the heavy screen, about 5 s after entering it. The journal of the last 96 frames (the new 96-frame journal) shows one special frame, 1.43 s before the report: frame 2418, 1,594 draws, 6 shader modules loaded, 24 textures new, 5 new EFB copy images (32 to 37, 2,080 to 2,400 KB) and 12 EFB copies, among them depth copies of 128x128 (flags 0x31); every other frame of the 96 is alike: 1,499 to 1,522 draws, 0 shader modules, 1 texture rewritten (id 1133, 4x128), 2 EFB copies (to 0xcc4ea0 320x224 and to 0xb98e60 640x480), the pool unchanged; one more texture is rewritten in frame 2493 (id 1149, 172x32), 5 frames before the end. Nothing in the 139 ms before the report differs from the 1.4 s before it, so the journal gives no event to blame; the fault is in what the frames contain, not in what they allocate or load. Two results: (1) the fault does not need the GPU profile (this run had none, nor had the first one of 2026-12-10); (2) it does not always come in the first second of a visit (this one came after about 5 s), so the earlier remark that it was "right after the screen's first frame" is withdrawn.
    Faults against builds, from the perf windows of every console log of 2026-12-09 to 2026-12-11 (the heavy screen is a window of 1,400 draws or more a frame; runs and seconds in those windows): `f6142cf`, `f7eb053` and `2d6b1b0` builds: 6 runs, 104 s, 0 faults; `46249c6-dirty`: 7 runs, 48 s, 1 fault (2026-12-10 frame 11123); `9017a5f-dirty` (the diag v12, v13 and v14): 4 runs, 24 s, 3 faults. The numbers are small (3 of 4 against 0 of 6 gives p of about 0.03 on counts alone, and the seconds of exposure differ), but the three builds that fault share what the earlier ones lack: the vertex-format reuse (`cp_serial`, which the code reading says is the old key comparison), the six shader keys added at v12 (four `tev`, two `xf`, nothing unusual in their size, registers or scratch: every module of both packs has a per-warp scratch of 0, so the unchecked scratch of the release library is out), and, from v13, the decomp r780 and the journal. Not proved to matter. Checked and out: the command memory (see above) and the queue's scratch. Next, not done: a v15 with two debug options, `uber_only` (every state with the ubershader, no specialised module) and `no_fmt_reuse` (the old key comparison at every draw), so that one NRO can be run on the same screen with each on and both off.
  - Console run of the diag v17 with `desc_rewrite` (2026-12-11, `7106e1b-dirty` linked 08:31Z, log `console_dec11_v.log`, mask 0x9000: `desc_rewrite` and `keep_logs`, frame skip auto, GPU profile off): no GPU error, left on the exit request. 6 visits, 108 s, 6,351 drawn frames in windows of 1,400 draws or more, 47 to 60 fps. The prediction was a fault; there was none (a chance of 0.2 % by the baseline's 0.64 a visit). The error is in the test: `desc_rewrite` does not bring the old behaviour back. The old `write_descriptor` called `dkImageDescriptorInitialize` and `dkSamplerDescriptorInitialize` on the descriptor set's memory itself; the v17 code, with or without the option, builds both descriptors apart and copies the finished bytes (the option only drops the comparison, so the same bytes are written again). Writing the bytes that are already there cannot show a half-written descriptor whatever the order of the stores, so that mode cannot fault by this mechanism, and it did not. What the two v17 runs say is that no run of the build with the new write path has faulted (11 visits, 12,097 drawn frames, 0.001 % by the baseline's rate), against 8 faults in 10 fast runs of the builds with the old one (`7106e1b`, v12 to v16). What changed between them is only that write path and the journal's two descriptor counters, so the in-place initialisation of the descriptors, which may pass through invalid values on its way to the final bytes, is the likely cause: still unproved, for want of the run of the same build with the old path put back. Next: the diag v18 (next bullet) with a debug option `desc_inplace` that restores the old calls (the initialisers on the descriptor set), the default being the new path; six visits with it must fault if this is the cause.
  - Diag v18 (2026-12-11, `7106e1b-dirty` linked 10:28Z, md5 `c1d1ab7e6d714256783897839cf3df90`, deposited on the console and read back; its run is the next bullet): the v17 build plus a debug option `desc_inplace` that puts the OLD `write_descriptor` back: `dkImageDescriptorInitialize` and `dkSamplerDescriptorInitialize` called on the descriptor set's own memory, the one every frame in flight reads (the log says `gx_dk: descriptors initialised in place in the set the GPU reads (debug option desc_inplace)`; the journal counts each call as a descriptor written). Without the option the new path (built apart, written only when different) stays the default, so the same NRO holds both: this is the A/B the v17 `desc_rewrite` was not. It was linked with the shader keys of the v17 build (`tev_keys.txt` 1,675 and `xf_keys.txt` 328 keys, the copies from before the 2026-12-11 merge; the packs are byte for byte those of the v17, md5 `d98568ea…` and `4eb780c2…`), not with the merged ones, so that only the descriptor path differs. What to run: `desc_inplace` on ("next run only" or "always"), keep_logs on, the Grand Prix pilot and machine selection screens at full rate; the prediction is a fault within 1 to 12 s of a visit, about 0.64 a visit, so six visits without one would count against the descriptor theory (a chance of 0.2 % by that rate) and the cause would be somewhere else that the v17 build changed (nothing but the write path and two journal counters).
  - Console run of the diag v18 with `desc_inplace` (2026-12-11, `7106e1b-dirty` linked 10:28Z, log `console_dec11_w.log`, 47,146 bytes, mask 0x21000: `keep_logs` and `desc_inplace`, the log says `descriptors initialised in place`, `frame skip off`): a GPU fault, `GPU queue in error state at the display copy of frame 441, 453 draws recorded (last submitted: frame 440, 413 draws)` then `ABORT result 0x367`, 9 s after the launch, in the first visit to the pilot and machine selection screen (state mode 10 submode 156; about 1.1 s after the first drawn frames of the screen). Frames 375 to 440 ran at 60 fps with 207 to 1,046 draws and 0 EFB copies, and almost each of them rewrote one 16x16 texture (id 648 or 652) in place. The journal: frame 440 loaded 7 shader modules, 23 new textures and 2 rewrites, 25 descriptors written, while frame 439 (361 draws, 6 descriptors written) was in flight; for the 60 frames before, one descriptor a frame had been written without a fault. The display-list detector: 62 lists read by the decoder, 0 changed. Read: with the old in-place initialisation the fault is back at the first visit, where the new write path had 0 faults in 11 visits (v17, runs u and v) and the old builds 7 in 11. That points at the descriptor write path, but it is one visit, with an NRO other than the v17 ones, and one setting differs: this run had `frame_skip` off (every other run `auto`, `half` in two), so the test is not closed. To close it, the same v18 NRO with frame skip `auto`: `desc_inplace` off for six visits (the new path must stay clean), then `desc_inplace` on for six visits (it must fault at about 0.64 a visit).
  - Console runs of the diag v18, the same NRO, frame skip `auto` (2026-12-11, `7106e1b-dirty` linked 10:28Z, logs `console_dec11_x`, `_y` and `_z`; a visit is an entry into mode 1 submode 16): (x) no option, 72 s, 2 visits, 2,533 drawn frames in windows of 1,400 draws or more, 46 to 60 fps, clean exit; (z) no option, 196 s, 6 visits, 8,443 frames, 44.5 to 60 fps, clean exit; (y) `desc_inplace` on (mask 0x21000), 98 s, 5 visits, 3,411 frames, 46 to 60 fps, then a GPU fault at the display copy of frame 4971, 1,519 draws, 13.6 s into the fifth visit, and `ABORT 0x367`. The journal of that fault is the heavy screen's signature: 1,519 to 1,525 draws, 2 EFB copies and the 4x128 texture 1113 rewritten in place every frame, 59.4 fps in the last window. Counted by visits, the new write path (default) has 0 faults in 19 visits (11 of the v17 and 8 here), the in-place initialisation 2 in 6 in this NRO (with the first v18 run) and 7 in 11 in the builds before the skip: 9 in 17 against 0 in 19 (one-sided Fisher, 0.0003; by the baseline's 0.64 a visit, 8 clean visits come once in 3,500). Inside this one NRO alone the samples are small (on 2 of 6 against off 0 of 8, 0.16; with the frame skip auto runs only, 1 of 5 against 0 of 8, 0.38), so the same-binary contrast is suggestive, not significant by itself. Status of the GPU fault: the cause is the in-place initialisation of the image and sampler descriptors in the one set that all frames in flight read (a GPU fetch can meet a descriptor part way through its initialisation), and the fix is the build-apart-and-copy path, now the default; `desc_rewrite`, which copies identical bytes every time, was clean in 6 visits, so what matters is the initialiser writing in place, not a write as such. Supported by the console logs, not proved by a trace of the fetch itself.
  - Console runs of the diag v17 (2026-12-11, `7106e1b-dirty` linked 08:31Z, logs `console_dec11_t.log` and `_u`): (t) frame skip `half`, 32 KB, ended on the exit request without reaching the screen (a start, no result). (u) no option, frame skip auto, mask 0x1000, 222 KB, the new behaviour (identical descriptors skipped), at full rate: no GPU error, left on the exit request (`Shutdown complete`); 5 visits, 102 s, 5,746 drawn frames in windows of 1,400 draws or more, 45 to 60 fps drawn (the median 59.3, from 51 windows; 381 of 6,096 game frames not drawn there, so the auto skip was not halving the rate). With the async baseline's 0.64 a visit, five clean visits are a chance of 0.6 %, and its 8 faults in 10 fast runs make this the 3rd fast run to stay clean (h, q, u) against 8 faults; the run's own rate is above the baseline's (about 55 to 58), consistent with the CPU work saved. It is the first half of the A/B: the run with `desc_rewrite`, which must fault if the descriptor writes are the cause, is still to do, and only a fault in it (6 visits) with the new behaviour clean in 6 turns the mechanism from a candidate to a result. The journal's descriptor counts print only with an error, so a clean run carries none.
  - Shader keys (2026-12-11, `make spec-keys` over the 392 logs of `BUILD_DIR/logs`, the fetched console logs and the Ryujinx and build logs together): `tev_keys.txt` 1,675 to 2,443 keys (768 new), `xf_keys.txt` 328 to 340 (12 new); both files are outside the tree. The NRO built from `f01ff88` compiles one specialised shader per key (next bullet). Many of the new keys come from the older logs (2026-12-04 to 2026-12-09, other builds and the Ryujinx runs), so some may no longer be asked for.
  - Official NRO with the merged shader keys (2026-12-11, built from the clean tree at `f01ff88`, linked 13:49Z, stamp `f01ff88`; the logs `console_dec11_w` to `_z` added no key: 0 new of 2,443 tev and 340 xf): the pack build (uam) took 1,232 s. `tev_spec.pack` 25,467,792 bytes against 10,886,208, 3,768 modules against 2,683, 22,457 KB of code against 8,912; `xf_spec.pack` 1,646,448 bytes, 340 modules, 1,483 KB; the NRO 32,828,462 bytes against 18,195,262. The estimate of "about 46 % more" above was wrong: the modules grow 40 % but the code 152 %, the added modules being bigger (6.0 KB of code a module against 3.4). The pack passes the loader's own tests, run apart on its bytes (magic, version 2, entries in hash order, offsets inside the file, the DKSH magic of every module: 0 bad entries; code far under the 256 MiB limit). Cost, estimated and not measured: the console's process is at 451 of 3,189 MiB, so the pack file in memory (+14 MB) and the code memory (+13 MB) are a small step; the start-up read took 0.14 s for the old pack at that rate, so about 0.3 to 0.4 s now. What it buys: the run x logged 62 unknown tev keys and 66,332 states drawn with the all-divides variant, the run z none; those 62 are in the merged set, and many of the other keys come from older logs and other builds, so the gain is bounded. The diag v18 and the runs w to z used the old pack. Not run on the console.
  - Console runs of the official NRO with the merged shader keys (2026-12-11, stamp `cffa91e` linked 14:12Z, mask 0x1000, frame skip auto, logs `console_dec11_aa` and `_ab`): (aa) 25 s up to the first menu (mode 1 submode 14), the log ends there with no `Shutdown complete` line and no fault line, cause of the stop not known (the run filmed for the README). (ab) 701 s, clean exit, no GPU error. Start-up: the tev pack read and checked in 310 ms (136 ms for the old one; the 0.3 to 0.4 s estimated above holds), 353 ms from the vertex-memory line to `device up`; the process 396 MiB at the start and 555 MiB at most, of 3,189 MiB (451 at most with the old pack). The heavy screen was entered 5 times (1,571 frames in windows of 1,400 draws or more, 35 to 60 fps) with the new descriptor path and no fault, which makes 24 visits without one in all (19 above and these 5). The race (mode 2 submode 36): 254 windows, median 59.9 fps; the dips to 33 to 35 fps (1,200 to 1,500 draws, at 126 to 134 s and 243 s) have a GPU at 8 to 12 ms and a recording at 12 ms or less, so they are not the shaders' cost; the cause was not looked at (the GPU profile was off). Shader keys: 351 of 3,768 tev modules used and 95 of 340 xf; 8 tev keys and 1 xf key were not in the pack, all at the entry of the race or a few seconds in (120 s, 237 to 238 s, 257 s, 414 s), and 43,256 states were drawn with the all-divides variant of their key. A missing key never draws wrong: its all-divides variant (the same pixels) is tried, then the ubershader; it only costs time. The 9 keys are merged (`tev_keys.txt` 2,451, `xf_keys.txt` 341), the NRO built from `3d3403f` (clean tree, linked 15:37Z, 57 s, 32,872,526 bytes, md5 `8f08d5963f261cade838bdbe88e5b050`; tev pack 3,778 modules and 22,491 KB of code, xf 341 modules, 0 bad entries) was deposited on the console at 16:38 and read back with the same md5; not run on the console.
  - Console logs (2026-12-11): the 41 log files of `/switch/fzerogx/` (`fzerogx.log` and `.1` to `.40`, 7.6 MB) were each compared by md5 with the copies in `BUILD_DIR/logs` (all 41 there) and deleted on the owner's request; the card, `config.ini`, `auto_input`, `disc/` and the NRO are untouched.
  - Diag v17 (2026-12-11, `7106e1b-dirty` linked 08:31Z, not run on the console): the test of the descriptor mechanism above. `write_descriptor` now builds the image and sampler descriptors apart, compares them with the 64 bytes already in the shared descriptor set and writes nothing when they are the same (the heavy screen's texture rewritten in place every frame leaves its descriptors alone); a changed descriptor is written as before. The journal gains `N descriptors written and N identical rewrites skipped` for each run of frames. Debug option `desc_rewrite` brings the old behaviour back (every descriptor written again, identical or not; the log says `gx_dk: identical descriptors written again (debug option desc_rewrite)`). The A/B at full rate, no frame skip, no `sync_decode`: six visits with no option (the new behaviour) and six with `desc_rewrite`. If the mechanism is right the first is clean (a chance of 0.2 % by the async baseline's 0.64 a visit if it changed nothing) and the second faults; if both fault, the descriptor writes are not the cause. A changed descriptor of a texture a previous frame still reads would remain a hazard (it does not happen in steady state: `desc_written` in the journal would show it). Host tests: the option name parses (`test_launcher`); the rest is NX code with no host test.
  - Console run of the async decode with frame skip `half` (2026-12-11, `7106e1b-dirty` linked 08:10Z, log `console_dec11_s.log`, mask 0x1000, frame skip half, 318 KB): no GPU error, left on the exit request (`Shutdown complete`). 5 visits (runs of the screen's submode in the 2 s samples), 164 s, 4,924 drawn frames in windows of 1,400 draws or more, 28 to 30 fps drawn (the game still ticks at 60: `frames not drawn: 60 of 120`), and the decode thread as busy as in a baseline run (480 flushes and 1,127 ms in 2 s). The decode thread's concurrency is therefore intact and the run is clean: with the visit rate of the async baseline (0.64) five clean visits are a chance of 0.6 %. Table of the runs from v12 on, with their drawn fps in windows of 1,400 draws or more: faults at 52 to 59 fps in f, g, i, j, l, n, p and r (8 runs); clean at 54 to 60 fps in h (700 frames) and q (3,232 frames, 2 visits); clean at 3 fps (`uber_only`, k), 27 to 38 fps (`sync_decode`, m and o) and 28 to 30 fps (`half`, s): 4 runs, 13 visits. All 8 faults came at 50 fps or more and none of the 4 slow runs faulted: by chance 1.5 % (8 faults among the 10 fast runs, none among the 4 slow). Reading: the fault needs the renderer to draw the screen at full rate, not the decode thread; the decode thread's own part in `sync_decode`'s result was its slowing the game down.
    A mechanism that fits, from reading `gx_dk.c`, not yet shown: at 55 fps the renderer's recording (about 12 ms) and the GPU's work (about 13 ms) of consecutive frames overlap (period 18 ms), at 30 fps they do not (period 33 ms). `write_descriptor` writes the image and sampler descriptors of every texture it uploads into ONE descriptor set in `data_mem` that every frame in flight reads. The heavy screen rewrites a texture in place every frame (id 1133, 4x128: `1 rewritten` in every journal), so each frame the CPU rewrites 64 bytes of descriptors that the previous frame's GPU may be fetching; the bytes are the same, but if the write is not atomic for the GPU's read (a descriptor seen half written, with an address of zero), the fetch is a fault. Not proved. The test is built into the diag v17 (below).
  - Console run of the diag v16 with `dl_copy_all` again (2026-12-11, `7106e1b-dirty` linked 08:10Z, log `console_dec11_r.log`, mask 0x9000: `dl_copy_all` and `keep_logs`, GPU profile off): `GPU queue in error state at the display copy of frame 1172, 1519 draws recorded` and `ABORT result 0x367`, 223 frames (4 s) into its first visit of the heavy screen, with no list called by address in the run (0 of 0). The option copies every list at its call, so no list is read late, and the fault came all the same: the display lists are not the cause (nor are the vertex-format reuse, the GPU profile, the command memory and the shader scratch, each excluded above). With run q the `dl_copy_all` runs are 3 visits and 1 fault. What still stands, from the visit tally: `sync_decode` made 6 visits without a fault where the async runs fault in 0.64 of their visits (0.2 % by chance). The two settings that stayed clean, `sync_decode` (28 to 34 fps) and `uber_only` (3 fps), are also the two that make the heavy screen slow, so the decode thread's concurrency and the frame rate are not told apart by any run so far. Next, no new build: the same async decode with the launcher's frame skip on `half` (the game decodes and runs as before, the renderer draws one frame in two, the GPU's load halves): clean visits there would point at the GPU's rate, a fault at the decode thread's concurrency; six visits each way, and the baseline (frame skip off) as the control.
  - Console runs of the diag v16 (2026-12-11, `7106e1b-dirty` linked 08:10Z, logs `console_dec11_p.log` and `_q`, GPU profile off): (p) no option, mask 0x1000: `GPU queue in error state at the display copy of frame 1532, 1519 draws recorded` and `ABORT result 0x367`, 582 frames (10 s) into the heavy screen, one visit. The detector: 1,126 lists called by address, all read by the decoder and compared with their call, 0 changed, 0 without a record, 0 not recorded; they come only in the five 2 s windows while the screen loads (105, 463, 516, 0, 42 lists), none in the 12 s from the screen's first sample to the fault. A detector that sees nothing in the window of the fault is a result: lists rewritten between their call and their decoding are not what faulted here (a rewrite during the decoder's own read of a list, a fraction of a millisecond, would not show). (q) `dl_copy_all` on, mask 0x9000: no list called by address in the whole run (the option copies them, 0 of 0), 3,232 frames in windows of 1,400 draws or more (60 s, 46 to 60 fps), two long visits (about 36 s and 26 s), no GPU error, left on the exit request. Against the one fault per 470 frames of the async runs that would be a chance of 0.1 %, but the faults come in the first 0.3 to 12 s of a visit (j after 15 frames, f and g after 100, l after 330, i 5 s into its third visit, p after 582, n after 673), never later, and no async run has ever stayed past 12 s in one visit, so the unit that fits is the visit: the async runs of v12 to v15 and `7106e1b` made 11 visits and faulted in 7 (a rate of 0.64 a visit), the `sync_decode` runs (m and o) made 6 visits without a fault (a chance of 0.2 %), and q made 2 (a chance of 13 %). So `sync_decode` still stands, and `dl_copy_all` is not shown to matter. Next, no new build: `dl_copy_all` alone for six separate visits (entering the screen, staying 12 s, going back, entering again), which would be 0.7 % by chance if it changed nothing, then the same with no option as a control.
  - Diag v16 (2026-12-11, `7106e1b-dirty` linked 08:10Z, not run on the console): the detector of display lists rewritten under the decoder and the A/B option for it. (1) `gx_fifo.c`: each list left as a call (more than 16 KB) whose memory the address map gives (`fzgx_gx_fifo_set_resolver`, set by `gx_game.c` to `fzgx_gx_addr_resolve`, so a bad size is bounded like the decoder's) is fingerprinted on the game thread at the call: a hash of each block of the list, at most 64 blocks of 1 KB or more, with the time, in a 64-record ring read by the decoder. `fzgx_gp.dl_check` (new, optional) is called by the decoder on a call from the stream (not from another list) with the memory it resolved; `fzgx_gx_dl_check` matches the oldest record with the same address and size (the records before it are calls never decoded), hashes the memory again and counts a changed list with a report line: address, size, the milliseconds after the call, how many of the blocks differ and the first and last. The log's `gx display lists in 2 s` line gains `N read by the decoder and compared with the call, N changed, N without a record, N not recorded`, and each report is a line of its own (up to four every 2 s). (2) Debug option `dl_copy_all`: every list up to 1 MiB is copied into the stream at its call (the old limit is 16 KB), so no list is read late; the log says `gx: every display list up to 1 MiB copied at its call (debug option dl_copy_all)` and the compared count is then 0. Host tests (`test_dl_check`): an unchanged 20 KB list counts as checked, not changed; a byte rewritten after the call is one changed list with a report naming the block (`1 of 20 blocks of 1024 bytes`, first 8, last 8); a call with no resolver has no record; `dl_copy_all` puts the 20 KB in the stream; disabling the comparison fails the test. To run: a few visits of the heavy screen with no option (the detector counts, the fault may come), then with `dl_copy_all` alone: if the fault goes with it and the detector found changed lists in the first runs, the cause is proved; if the lists never change and the fault still comes, the candidate is out.
  - Console runs of the official build `7106e1b` with no option and with `sync_decode` alone (2026-12-11, logs `console_dec11_n.log` and `console_dec11_o.log`, GPU profile off in both): (n) debug mask 0x1000 (`keep_logs` only): `GPU queue in error state at the display copy of frame 1421, 1519 draws recorded` and `ABORT result 0x367`, after 673 frames of the heavy screen (12 s, one visit, 50 to 59 fps); the journal's frames are all alike (1,509 to 1,523 draws, 1 texture rewritten, 37 EFB copy images, 0 shader module loaded). (o) mask 0x1008 (`sync_decode` and `keep_logs`): 1,175 frames in windows of 1,400 draws or more (1,242 of 1,000 or more), 38 s, 28 to 34 fps, three visits, no GPU error, left on the exit request. With run m (`sync_decode` and three more options, 1,382 frames) that is 2,557 frames and 82 s of the heavy screen in `sync_decode` without a fault. The async runs of v12 to v15 and `7106e1b` that are not `uber_only` drew 2,817 frames in all (about 15, 100, 105, 330, 673 and 894 before six faults, 700 clean): one fault per 470 frames, so 2,557 clean frames is a chance of about 0.5 % if `sync_decode` made no difference (in seconds the gap is wider: the faults came within 1 to 12 s of the screen, `sync_decode` ran 82 s, `uber_only` 42 s). The fault needs the decode thread; whether the cost is the thread's concurrency with the game or its being a frame behind is not known. `sync_decode` costs the screen half its fps (28 to 34 against 55 to 58).
    A candidate in the code, not proved to be the cause: `gx_fifo.c` copies a display list into the stream at its call only up to `DL_INLINE_MAX` (16 KB); a bigger one stays a call and the decode thread reads the game's memory when it reaches the command, up to a frame later, when the game may have rewritten or freed it (the header says so). The log counts 13 such calls of about 33 KB every 2 s on this screen (433 KiB), against 147,485 copied; they are most likely the machine models' lists, which change when a machine or a pilot is picked. A list rewritten under the decoder would give wrong GX commands (a BP write of a wrong copy rectangle, viewport or scissor), which nothing in the decoder rejects. In `sync_decode` the decode runs on the game thread before the game goes on, so the memory cannot change under it. Next, not done: a detector on the lists left as calls (a checksum at the call, compared when the decoder reads it, counting and logging the lists that changed), and a debug option that copies every list at its call whatever its size, to run as an A/B.
  - Console run of the official build `7106e1b` (2026-12-11, linked 07:49Z, log `console_dec11_m.log`, 117 s, debug mask 0x130c: `gpu_profile`, `sync_decode`, `draw_cache_ab`, `state_stats` and `keep_logs` on, the launcher's own settings of that run; neither `uber_only` nor `no_fmt_reuse`): no GPU error, left on the exit request (`Shutdown complete`). The heavy screen was visited three times (about 15, 6 and 5 two-second samples in its submode): 1,382 frames in windows of 1,400 draws or more, 1,511 of 1,000 or more, 44 s, at 27 to 38 fps (the decode runs on the game thread with `sync_decode`, so the game and the decode share a frame). That is more than the baseline ever lasted without a fault except run h (700 frames): the six baseline runs of v12 to v15 faulted after about 15, 100, 105, 330 and 900 frames and h stayed clean for 700. With a fault rate like the baseline's (a median of about 300 frames) the chance of 1,382 clean frames is about 4 %, and in seconds too (44 s against 1 to 5 s before the faults). The run differs from the baseline by four options at once, so it points at none of them: `sync_decode` (no decode thread: the decode does not overlap the game), the GPU profile (on in f and g, which faulted), the draw cache switched off every other 2 s and the state counting; and the lower fps. The suspect it raises is the decode thread, which fits the peer's lot 5 (the draw-done flag means decoded, not drawn). Not a result about any one option. Next, with the official build and no new build: a run with no option (to see the baseline on 7106e1b) and a run with `sync_decode` alone, a few visits each.
  - Console runs of the diag v15 (2026-12-11, `9017a5f-dirty` linked 07:20Z, logs `console_dec11_j.log`, `_k` and `_l`, GPU profile off in all three): (j) no option: `GPU queue in error state at the display copy of frame 808, 1514 draws recorded` and `ABORT result 0x367`, in the first visit of the heavy screen; the journal shows the entry exactly: frame 792 with 1 draw, then frame 793, 334 ms before the report, with 1,511 draws, 13 shader modules loaded, 326 textures new (pool 12,637 to 19,810 KB) and 2 new EFB copy images (30 to 32), frame 794 with 1 shader module and 1 texture (pool 22,330 KB), then eleven alike frames of 1,511 to 1,516 draws, 2 EFB copies and 1 texture rewritten. (l) `no_fmt_reuse` on: the same fault at frame 1147, 1,519 draws, about 4 s of the heavy screen (226 frames in windows of 1,400 draws or more, 330 of 1,000 or more); the journal's 96 frames are all alike (1,508 to 1,527 draws, 37 EFB copy images, 1 texture rewritten) and the entry is out of its window. So the vertex-format reuse is not the cause: the fault comes with it off. (k) `uber_only` on: 148 s, 21 two-second samples in the screen's submode, about three episodes of the 1,500-draw scene, no fault, left on the exit request (`Shutdown complete`); but the ubershader draws that scene at 2.6 to 3.1 fps (about 330 ms a frame; the specialised shaders take 14 ms), so the run drew only 115 frames at 1,400 draws or more (127 at 1,000 or more) against about 15 frames of the heavy scene before j's fault, 100 before g's, 105 before f's, 330 before l's and 900 before i's (run h stayed clean for 700): by 127 frames, three of the six runs without `uber_only` had faulted, so no fault in that many frames is what the baseline gives about half the time. It is no evidence for or against the specialised shaders. Whether the hazard grows with frames or with seconds on the screen is not known; the 15 s visits of the `uber_only` run without a fault speak a little for frames.
    Tally of the builds from `9017a5f-dirty` on (v12 to v15), without the `uber_only` run: 6 runs, 5 faults (a profile on in f and g only). To tell the specialised shaders from the rest the ubershader run needs about a thousand frames of the heavy screen, six minutes at 3 fps in one stay. Open, cause not proved.
  - Diag v15 (2026-12-11, `9017a5f-dirty` linked 07:20Z, built on the decomp `393435981`, not run on the console): two debug options for an A/B on the GPU fault, in the launcher's Debug options view and as SD files of the same name. `uber_only`: every state is drawn with the ubershader, `spec_shader` returns it before any lookup (no specialised module is loaded, so the log lists no missing key either; the GPU is slower, so the fps drop); the start of the run logs `gx_dk: every state drawn with the ubershader (debug option uber_only)`. `no_fmt_reuse`: `vfmt_get` compares the format's key with the CP registers at every draw as it did before `cp_serial` (`fzgx_gp_no_fmt_reuse`, set by `gx_game.c`; the profile line's `vertex formats kept` is then 0); the log says `gx: vertex format key compared at every draw (debug option no_fmt_reuse)`. Host tests: the option names parse (`test_launcher`), the config text no longer fits the test's 512-byte buffer (now 1,024; the production buffer is `FZGX_PATH_MAX + 512`), and `test_s16_path` checks that a draw with `no_fmt_reuse` counts no reuse; removing the check from `vfmt_get` fails that test. `test_vi` flaked twice at a load average of 31 (the peer's audit) and passed on the reruns. How to use it: a visit of the heavy screen with each of the three settings (`uber_only` on, `no_fmt_reuse` on, both off), the GPU profile off, several visits each; a setting that never faults in as many visits as the baseline does is the one to look at (the baseline faulted in 3 runs of 4 and in 1 of 13 before).
  - Decomp round r780 (`393435981`, pulled on the owner's "go ronde"): no host-side source change (docs, audits and `witness.py`; `car.c` accessors hardened with the host-only `CAR_SLOT`; `memcard.c` `fn_1_C1394` closed with the read proof, no guard; a recut of `enemy_ctrl_c`, `mwsfdsst` and `relocation`). Probe, probe_compat and link: 3,861 of 3,863 files, the same two failures; only the unit counts move (`collapsed` 377 of 378, `tu_split` 47 of 47, `tu_whole` 26 of 26); `abi-check` 882, unchanged; the link report is identical. The chain found one error of the port's own, in the `9017a5f` commit: the `snprintf` of the vertex-format lines in `gx_game.c` failed the non-LTO `-Werror=format-truncation` (GCC bounds each `%f` at its widest value; the LTO diag builds had not shown it). The line is now built in a 3,000-byte local and cut to 300 bytes; `make test` stays green. `game-nro` and `heapcheck-nro` build; one Ryujinx run hit the known `GP WAIT Timeout` at 21.4 s (10 of 12 runs since r710).
  - Decomp round r790 (`5c8f06724`, pulled on the owner's "go ronde"): no host-side source change (audit tooling: `witness.py` covers 62 of 68 audits, the per-file audit runs now agree with the whole-tree run; two TU hoists, `background_b` and `ranking_b`, USA config and data units only; one triage text; no new host guard, no new M- entry). Probe, probe_compat and link: 3,863 of 3,865 files, the same two failures (two files more; `collapsed` 379 of 380, `tu_split` 46 of 46, `tu_whole` 25 of 25); `abi-check` 881 (one fewer: `data` 461, the hoist of `ranking_b.c` removes one row); the link report counts 3,863 objects. `game-nro` and `heapcheck-nro` build; one Ryujinx run (the heapcheck NRO, stamp `3d3403f-dirty` linked 16:03Z) opened 74 files and reached frame 374 and mode 10 submode 156 at 25.7 s, then the known `GP WAIT Timeout` and `left main (0)` at 26.3 s (11 of 13 runs since r710), no guest fault. The peer's read-only findings: `car.c` `fn_1_8B9B8` cannot see a NULL `lbl_1_bss_6D838` (both teardown paths free the table and wipe the task list in one call, no task runs between), so the port's NULL detector should stay silent; three suspicions for a custom machine id outside the 41-entry domain, not fixed (`fn_1_12C710` returns -1 for an unmapped id into `fn_1_7F49C`, debug screens only; `fn_1_8472C` and `car.c` 4807 compute `unk_6 - 50` for types 41 to 49; `game.c` 4937 shifts `1ULL` by `fn_1_12C7B8(id)` of 50 or more); class 51 (allocator NULL, `fn_1_45D0` and `fn_1_4630`): the decomp wrote a recommendation for the owner, a loud host-side failure at the two allocators, nothing applied there (the owner chose it in the follow-up below); the heap 2 budget (M-105) stays a port-side job.
  - Decomp follow-up of r790 (`a3ffdbce3`, pulled on the owner's second "go ronde" of the day; the owner's decisions on the peer's r790 findings): `font.c` loses two markers (devices 794 to 792, comment only), the customize unit `emb_memcard` is renamed (config only, byte-identical objects), and class 51, option 2: a host-only `fzgx_alloc_failed` in `_prolog_b.c`, called by `fn_1_45D0` and `fn_1_4630` when the heap returns NULL, logs `fzgx: heap N cannot give B bytes (caller file ADDR line L)` through `OSReport` (the file argument is printed as a hex address, not dereferenced); `fn_1_4630` also calls `OSPanic`, because its next statement is `memset(NULL, 0, size)`, whereas `fn_1_45D0`, whose result about 20 callers test, only logs. The function is `static` and uses only `OSReport` and `OSPanic`, which the port provides: nothing to add on the port side, and `OSPanic` is fatal here (the hook of `os_port.h` must not return). A full heap 2 (M-105) therefore shows as that line, and for `fn_1_4630` as a panic naming `_prolog_b.c`, instead of a fault at 0, 0x20 or 0xFC far from the cause. Probe, probe_compat and link: 3,863 of 3,865 files, the same two failures; the unit counts move (`collapsed` 380 of 381, `tu_split` 45 of 45, `tu_whole` 25 of 25); `abi-check` 881 and the link report unchanged. `game-nro`, `heapcheck-nro` and `abi-check` build; the Ryujinx run (heapcheck NRO) opened 74 files, reached frame 374 and mode 10 submode 156, then the known `GP WAIT Timeout` at 16.7 s and `left main (0)` at 17.2 s (12 of 14 runs since r710), no guest fault and no allocator line (the heap does not fill there). Not run on the console.
  - NRO from `902c157` (the decomp `a3ffdbce3`, clean tree, linked 17:25Z, 24 s, 32,872,526 bytes, md5 `ac9acbda64ab1ab3002b15ee777d8f70`, the same shader packs): deposited on the console at 18:27 and read back with the same md5; it holds the allocator failure line of the decomp follow-up (`fzgx: heap N cannot give B bytes`). Run on the console by the owner (`console_dec11_ad`, 586 s, stamp `902c157`, ends with `Shutdown complete`): one visit of the heavy screen (mode 1 submode 16, 2 windows of 1,400 draws or more) without a GPU fault, so 25 visits with the new descriptor path and none faulting; the race at a median of 59.9 fps over 238 windows (10th percentile 59.2, lowest 44.7); no `cannot give` line, heap 2 at 0.05 MiB free at its lowest (once, before the heavy screen) and 2.06 MiB free in the race; 8 tev and 10 xf keys missing from the pack (855 tev states drawn with the all-divides variant), now merged into the key files outside the tree (2,459 tev and 351 xf keys; the pack is not rebuilt yet). Before the deposit the log of the NRO `3d3403f` showed a 19 s run (`console_dec11_ac`, 18:25): the 3,778 tev and 341 xf modules loaded, the game reached the menu's load (mode 10 submode 156), exit requested and `Shutdown complete`, 108 tev and 62 xf modules used, 0 unknown keys, no fault.
  - NRO from `912d294` (the docs commit after `902c157`, the decomp `a3ffdbce3`, clean tree, linked 21:17Z, 1 min 35 s, 32,971,934 bytes, md5 `f831d2788c134f6f6a49203c397d6bb0`): the packs now built from 2,459 tev and 351 xf keys (tev 25,563,344 bytes with 3,788 modules, xf 1,694,360 with 351), pack headers checked (magic, version 2). Deposited on the console at 22:19 (the log read twice, unchanged, ending in `Shutdown complete`; `.new` read back, then replaced and read back, same md5); the ELF is kept as `912d294.elf`. Run on the console by the owner, twice (the first log is `fzerogx.log.10`). First run (`console_dec11_af`, 22:28, 383 s, stamp `912d294`, EFB scale 1, frame skip auto, ends with `Shutdown complete`): one visit of the heavy screen (1,514 draws in one window) without a GPU fault; the race at a median of 59.9 fps over 153 windows (10th percentile 54.2, lowest 27.6); no `cannot give` line, heap 2 at 0.05 MiB free at its lowest; 15 tev keys missing from the pack (77,925 states drawn with the all-divides variant, the median unchanged) and no xf key. Second run (`console_dec11_ae`, 22:32, 199 s, stamp `912d294`, EFB scale 2, frame skip half, so the race runs at 30 fps by design, median 30.1 over 60 windows, GPU 17 to 19 ms per frame, ends with `Shutdown complete`): one more visit of the heavy screen (1,520 draws) without a GPU fault; no `cannot give` line, heap 2 at 3.15 MiB free at the end; 3 tev and 3 xf keys missing (287 tev states with the all-divides variant). In all 27 visits with the new descriptor path, none faulting. The 18 keys merged after the run `ad` were not reported again. The 21 tev and 3 xf keys of these two runs are merged into the key files outside the tree (2,477 tev and 354 xf keys; the pack is not rebuilt yet).
  - Decomp round r800 (`f0e1b64db`, pulled on the owner's "go ronde"): no host-side source change and no new M- entry (`DECOMP_REQUESTS` has 0 files and 0 sites). On the decomp side: a new audit, class 54 (`sentinel_audit.py`, 204 baseline keys, 97 of them high or medium and unproven), `witness.py` covering 64 of 69 audits (78 entries), three TU hoists (`pilotpoint`, `story_mode`, `replay_mode`, GFZE01 config only), five marker removals (devices 792 to 787), and a cold audit run 3 to 4 times faster. Probe, probe_compat and link: 3,863 of 3,865 files, the same two failures (only the unit counts move: `collapsed` 383 of 384, `tu_split` 42 of 42, `tu_whole` 25 of 25); `abi-check` 881 (unchanged); the link report counts 3,863 objects. `game-nro` and `heapcheck-nro` build; one Ryujinx run (the heapcheck NRO, stamp `912d294-dirty` linked 16:27Z) opened 74 files and reached frame 374 and mode 10 submode 156, then the known `GP WAIT Timeout` and `left main (0)` at 25.0 s (13 of 15 runs since r710), no guest fault. The peer's two open leads, reachability not proved and no port-side log yet: `accessory_b.c` 332-352 (`fn_1_6B48` returns -1, then `lbl_1_bss_6D838[-1]` is indexed) and `car.c` 4535-4542 and 4806-4809 (the garage index for types 41 to 49, the same domain as the r790 suspicions).
  - NRO from `ba9f1c3` (the r800 round commit, the decomp `f0e1b64db`, clean tree, linked 16:31Z, 33,048,606 bytes, md5 `d871cdfeead8eda5cee513af3682aefd`): the packs built from 2,477 tev and 354 xf keys (tev 25,629,936 bytes with 3,806 modules, xf 1,704,448 with 354), headers checked (magic, version 2), the allocator failure line present; the ELF is kept as `ba9f1c3.elf`. Deposited on the console at 17:34 on the owner's "depose", after a first attempt that found no route to the console (it answered a few minutes later): the log read twice, unchanged (803 bytes, a menu launch that closed, ending in `Shutdown complete`); the `.new` read back with the same md5, then replaced and read back again, same md5. Run on the console by the owner, twice (stamp `ba9f1c3` on both, both end with `Shutdown complete`). First run (`console_dec12_ag`, 300 s, EFB scale 2, frame skip half, so 30 fps by design): the game modes 12 and 5 (menus, 147 windows at a median of 30.1 fps), no GPU fault, no `cannot give` line, one window of 1,494 draws in mode 5 submode 109 without a fault, two stalls of 1.7 s at screen loads (6.9 and 7.3 fps windows: 280 and 311 draws, texture files decoded); 18 tev keys missing from the pack (89,714 states drawn with the all-divides variant), no xf key. Second run (`console_dec12_ah`, 100 s, EFB scale 2, frame skip auto): the whole way to the race with 0 unknown tev or xf keys and 0 states drawn with the all-divides variant (253 of 3,806 tev and 88 of 354 xf modules used), one visit of the heavy screen (mode 1 submode 16) and the race without a GPU fault, 28 visits in all with the new descriptor path, none faulting; the race at a median of 56.5 fps over 27 windows (10th percentile 35.9, lowest 24.3 in the first window, GPU 34.6 ms), the busy stretches of 1,000 to 1,500 draws at 35 to 47 fps with the GPU at 15 to 17 ms per frame at scale 2 (GPU-bound against the 16.7 ms budget, not shaders); heap 2 at 0.17 MiB free at its lowest and no `cannot give` line. The 18 tev keys of the first run are merged into the key files outside the tree (2,495 tev and 354 xf keys; the pack is not rebuilt yet).
  - NRO from `efae605` (the launcher's new interface, the decomp `f0e1b64db`, clean tree, linked 17:48Z, 33,237,566 bytes, md5 `c8bdf1393b34eddce60f30ccb6e9898f`): the packs built from 2,495 tev and 354 xf keys (the 18 tev keys of the run `ag` included: 3,824 tev modules, 354 xf), the `gui:` log lines present; the ELF is kept as `efae605.elf`. Deposited on the console at 18:49 (the log read twice, unchanged, ending in `Shutdown complete`; `.new` read back with the same md5, then replaced and read back again, same md5). Run on the console by the owner (`console_dec12_ai`, 118 s, stamp `efae605`, ends with `Shutdown complete`): the launcher's drawing speed from its `gui:` lines: backdrop painted in 46 ms, panels in 24 ms (20 ms for the debug screen), the first frames drawn in 6 to 8 ms and presented after 9 to 16 ms, no frame over 50 ms (the log keeps the first 12 of them); the owner navigated the menus and started the game (4:3 stretch, EFB scale 1, frame skip auto; 3,824 tev and 354 xf modules loaded) into the replay screens (mode 12 submodes 167 and 168, `replay.adx` opened, 3,300 frames), no GPU fault, quit with Minus held; 3 tev keys missing from the pack (9 states with the all-divides variant), merged into the key files outside the tree. The owner's report from that run: the replay's camera name is drawn at the bottom of the screen instead of the top, M-156 (open: a `f32` view over the swapped halves of the doubles of the host pool `lbl_1_rodata_4E0` puts it at y 484 instead of 32).
  - Shader keys and packs on the SD card (2026-12-12, asked by the owner so that someone who finds new shader states needs no log reading and no new NRO; not committed to a console yet): a key no pack has is now also appended by the renderer to `sdmc:/switch/fzerogx/shaders/tev_keys_new.txt` or `xf_keys_new.txt` (`gx_spec_keys.c`: one line per key in the format of the keys files, each key once across runs, the hashes already there read at start, one write per line so that a run that dies leaves whole lines; `test_spec_keys` on the host with the sanitizers), and `make spec-keys LOGS=...` takes those files like logs. The packs are version 3: the 24-byte header carries a 64-bit stamp of the GLSL sources and the mask the modules were compiled from (`tev_spec.py` `Kind.abi`). The renderer loads the pack of romfs, then a second pack of the same name from `sdmc:/switch/fzerogx/shaders/`, used only when its stamp equals the romfs one (otherwise `was built for other shader sources ... not used`); a key is looked up in romfs first, then on the SD. `make spec-sd` builds those SD packs from the keys the NRO's packs lack (`--exclude-pack`). Checked on Ryujinx with an NRO built from half the keys (1,965 tev and 177 xf modules): run 1 without SD packs wrote 1 tev and 2 xf keys to the SD files, which `collect` then merged; run 2 with the SD packs of the other half (1,862 tev, 177 xf) logged `more specialised ... from sdmc:`, used 79 tev and 43 xf modules, 0 unknown keys and reached the usual frame 374; run 3 with one byte of the xf SD pack's stamp changed refused that pack and appended nothing twice. Not run on the console. A trap met on the way: a pack built from a smaller keys file is newer than the full keys file, so `make` keeps it; touch the keys files after such a test. Compiling on the console (the owner's second request) is not done: a read-and-build spike of `libuamrt` (a run-time deko3d compiler one day old, zlib-style licence text for its own code, Mesa 26.3 fetched and patched at configure time) stopped at the build for lack of `bindgen` and the `rust-src` component, which were not installed; it takes SPIR-V, not GLSL, so the console would also need a GLSL front end or SPIR-V modules specialised through constants, and `tev_spec.py` specialises by source text today. Our 9 shaders convert to SPIR-V unmodified with glslang. Nothing of it was run, so its output, speed and size are unknown.
  - NRO from `7415558` (the SD keys files and SD packs, the decomp `f0e1b64db`, clean tree, linked 19:16Z, 33,250,574 bytes, md5 `061f1037c029115d53d27adfed3693ae`; version 3 packs of 3,827 tev and 354 xf modules): deposited on the console at 20:17 (the log read twice, unchanged, ending in `Shutdown complete`; `.new` read back with the same md5, then replaced and read back again, same md5); the ELF is kept as `7415558.elf`. Not run on the console.
  - NRO from `c670672` (the launcher's Shaders row, the new defaults; linked 20:22Z, 35,561,606 bytes, md5 `be19cddeb6631829856b2241d6ae7d94`): deposited on the console at 21:24 (the log read twice, unchanged, ending in `Shutdown complete`; `.new` read back with the same md5, then replaced and read back again, same md5), then two runs by the owner, both with `shaders: 0 tev and 0 xf keys waiting to be compiled` and a launch line of `4:3 stretch, 60 Hz, EFB scale 1, frame skip auto`. (1) The European image `GFZP01.iso` (converted from the owner's RVZ, 1,459,978,240 bytes): listed as disc 1, mounted, a new `MemoryCardA.EUR.raw` created, then a black screen: `DVDOpen: no file 'fze.str' on the disc`, the same for `fze.sample.rel`, and the watchdog finds the game thread in `fn_8000659C` (`game_main_disc.c`, the disc check: `PADRead`, `DVDGetDriveStatus`) three times over 25 s until the owner quits. Cause proved on the image: its root holds `fzp.str`, and the game code is the USA build, which names `fze.*`. A second try (NRO `c4b65cc`) ended at once instead: after the same two missing files, `OSLink: module 0 has REL version 0` and a jump to address 0 from `fn_8000591C` (`pc` 0, `esr 0x82000006`), the entry of the module that was not loaded. A European disc cannot run on this code; the READMEs said GFZP01 and GFZJ01 were supported and now say what was run. (2) GFZE01, story mode: at the start of chapter 6's movie (`/movie/story06Ae.txt` opened, 45 s into the run) a data abort at `far 0`, `fn_5_20FC` (`movie.c:1205`, `sPlayer->vtbl->start`) with `sPlayer` null: the Sofdec create function `fn_12_364CC` (`mwsfdcre.c:560`) returned 0 at `movie.c:1039`. Which of its refusals it was is not known: the library hands its error text to `fn_800595A4`, which logs nothing. The last movie played on the console was on 2026-12-09 (`story04A.sfd`, NRO `92763ac`). Open; `src/debug/cri_error.c` now wraps `fn_800595A4` in `game-nro` and logs each text as `cri error N: …`, for the owner's next run of that chapter. That run (NRO `c4b65cc`, linked 20:38Z, md5 `6ec280bbf01513358c6b0538f9279d4e`, deposited at 21:39 with the same checks; an earlier run of `c670672` had failed the same way at chapter 1's movie) logged `cri error 1: E20010703C mwPlyCreateSofdec: create error` and `cri error 2: E2012 mwPlyCreate:can't create SFD` before the same fault: the Sofdec create `fn_12_2BCF4` returns 0 (M-157 in `DECOMP_REQUESTS`, open). The same run wrote the first key file of a console, `shaders/tev_keys_new.txt` (two tev keys). (3) The owner reports that in story mode the times of Very Hard and Normal are swapped; which times (the time limit of a mission or the BEST TIME of the chapter screen) is not yet known, nothing found in `story_mode.c` (the record is read and written as `times[difficulty][chapter]`). Open. Before this deposit, one launcher-only run of `7415558` logged `controllers: the Controller applet failed (0x5d59)` twice (and once more at `c670672`): the owner pressed A on the Controllers row and nothing else, and no applet screen appeared. `0x5d59` is libnx's `LibAppletBadExit` (module 345, description 46): the applet was started and did not exit normally. The cause is not known (the supported styles and the four player ids are configured before, `fzgx_pad_nx_configure`). Open; the row now tries three forms of the applet's arguments in turn (four players with take-over and left-justify as before, four players only, libnx's defaults) and logs which one the applet accepts (`(form: …)`). Console run of that NRO (`ba3eca1`, linked 20:51Z, md5 `38628580625145a9a382b815bc061d37`, deposited at 21:54 with the usual checks): the three forms fail alike, `0x5d59` after 0.9 s each, twice over: the arguments are not the cause. Still open; the row now asks two other questions in the log: the applet with every standard style supported while it runs (`(with every standard style)`; the game's set, whole controllers only, is put back after), then, if it still fails, libnx's error applet as a control (`controllers: control, the error applet: 0x…`), which tells whether any library applet opens from the launcher. Console run (NRO `582ec99`, the r810 round, linked 21:16Z, md5 `67dfac08ffe144b10242c98ab07cae7f`, deposited at 22:18 with the usual checks): `0x5d59` with the game's styles and with every standard style, then `control, the error applet: 0x0` (the owner saw the dialog): library applets open, the styles are not the cause. In the same run the owner checked the replay: the camera name is at the top (M-156 confirmed). Still open; libnx folds two things into `LibAppletBadExit` (the applet's exit reason and a non-zero `res` word of its reply) and its header says the handheld mode is not allowed without `enableSingleMode`, while the owner plays handheld. The row now starts the applet itself (`controller_applet`, the steps of libnx's call) and logs the exit reason, `res`, the player count and the system version for two forms: up to four players, then single mode. Console run (NRO `8155bd1`, linked 21:39Z, md5 `a20686bb68d323ffeb1a738568c28a23`, deposited at 22:40 with the usual checks; system 21.2.0, handheld): both forms give `exit reason 0, res 2, 0 player(s)`, twice. So the applet ends normally and answers 2 by itself, which the SDK turns into the result 0x183CCA (switchbrew's Controller Applet page); single mode changes nothing. That page also notes that the plain call shows the screen only when it is needed, unlike the ForSystem one. Still open; the second form is now the ForSystem call (`flag1` of the private argument), and the line logs the style set passed. Console runs (NRO `38b9bb7`, linked 21:47Z, md5 `82bdf468b63bd0ce0e04b713c37fbe5e`, deposited at 22:48 with the usual checks): the application form still answers `res 2` (styles `0x7`); the for-system form shows the screen. In handheld it came back after 26 s with `res 1` and no player (left without assigning); with the Joy-Cons detached it answered `res 0`, `1 player(s)`, then `2 player(s)` once a Pro Controller was added (`P1 Joy-Con pair   P2 Pro`), and the game started with `port 1 style 0x4`, `port 2 style 0x1` and ran a two-player session of 98 s with no fault. **Cause established**: the application form of the call shows no screen on this system; the row now makes the for-system call only (`controller_applet`), and a `res` other than 0 is logged as closed with nothing assigned, not as an error. In the same runs the launcher compiled three more tev keys on the console (7.8 s). The owner also gave the best times his chapter 6 screen shows (Normal 2'37"515, Hard 2'41"991, Very Hard 2'42"092) for his report of swapped times: chapter 6's script sets a minimum speed by difficulty (700, 750, 800 km/h, `story_mode.c` `lbl_7_data_C958`) and no time limit, and nothing in the code crosses the difficulties, so the report stays open until a run tells which threshold each difficulty applies. Console run of the for-system-only NRO (`877ee01`, linked 22:04Z, md5 `4ba9582ffa849da2c50d17602d1f3996`, deposited at 23:05 with the usual checks): `the Controller applet closed, 2 player(s)` at the first call, `P1 Joy-Con pair   P2 Pro`, and a two-player session of 70 s with no fault: the Controllers row is confirmed on the console. For chapter 9 the owner's screen shows Very Hard 2'18"453 and Normal 2'25"112, the opposite order of chapter 6: the two chapters together show no swap of the difficulties, only the owner's own times.
  - Decomp round r810 (`9466f1375`, pulled on the owner's "go ronde", two commits): the fix of M-156 (`src/rel/main_rel/data/lbl_1_rodata_4E0.c`, the host pool keeps the word order the `f32` reads of `live_camera.c` expect) and the owner-approved readings of r800's lot 5 (`car.c`, `coli.c`, `enemy_ctrl.c`, `game.c`, `GXInit.c`, one line each or a few). Probe, probe_compat and compile 3,863 of 3,865 files (the same two failures, the same unit counts), link analysis unchanged, abi-check 881 (the same split). The chain builds; one Ryujinx run of the heapcheck NRO reaches frame 374 and the known `GP WAIT Timeout` with no fault. M-156 is fixed, and confirmed by the owner's replay on the console (below). Not in this head: the `heap.c` Cell header commit and the fix of M-157 (story movies).
  - Shader management audit (2026-12-12, owner request; packs of 3,840 tev and 354 xf entries, console logs of the day). Measured: 1,318 of the tev entries and 40 of the xf ones are byte-for-byte copies of another module (2,522 and 314 distinct, 8.7 MB of 23.7); zlib takes the tev pack from 25.2 MB to 2.9; a run uses 66 to 351 tev shaders; the shader lookups cost the render thread 0.7 ms a frame at 60 fps and 1.6 to 2.3 ms in the heaviest windows (half of its command loop); two of the three windows of one run where an unknown key first appeared had a worst frame interval of 321 and 530 ms (not proved to be the key: course loads fall in the same windows). Done from it: a key no pack has is no longer written in the draw loop. `spec_shader` queues it (`fzgx_spec_keys_queue`, a ring of 256 keys in `gx_spec_keys.c`, host-tested: order kept, a full ring refuses and counts) and a keys thread (`keys_writer_main`, core 0) appends it to the SD file and writes its log lines; the thread is stopped, after writing what waits, before the packs are freed. Ryujinx, a half-pack NRO: 1 tev and 3 xf keys written to the SD files and logged by the thread, the run as before. Not run on the console. Left for later, by gain: sharing identical modules (NRO and code memory 8.7 MB smaller), memoising the fragment shader by TEV block as the vertex shader is by XF block, compressing the packs (a decompressor would be a new dependency: the owner's call).
  - CPU reading of the same logs (194 windows of 2 s over three runs with a two-player race, CPU at the system's 1,020 MHz): at 60 fps (143 windows, 518 draws) the game thread works 5.1 ms a tick, the decode thread is busy 33 % of a core, the render thread 3.7 ms a frame, the GPU 6.7 ms; under 45 fps (15 windows, 1,034 draws, 113,000 vertices) 11.0 ms, 68 %, 9.1 ms (upload 1.8, cache flush 1.2, textures 2.5 of which hashing 1.3, command loop 3.3 of which shader lookups 1.6) and 8.0 ms, with 30 of 120 frames not drawn by the auto frame skip. No thread is saturated on average in the slow windows: they hold bursts (game ticks of up to 25 ms, and loads: eight `vehicle/*.arc.lz` opened 70 ms apart at a race start). What each thread spends its time on there is not known from these logs: a run with `cpu_profile` and `gpu_profile` on is needed before choosing a CPU optimisation.
  - Console run of the NRO `d7dee25` (the keys thread; linked 22:50Z, md5 `7d5df33ef133c90d44539375adb7d700`, deposited at 23:51 with the usual checks) with `cpu_profile` and `gpu_profile` on, two players, system clocks (1,020 MHz), 177 s, no fault; one xf key written by the keys thread (its window also holds loads, so it says nothing about the hitch). The CPU audit the owner asked for, read in the two-player race (10 s from 7653 s: 600 to 700 draws presented, 160,000 vertices, 36 to 42 fps, 30 to 48 of 120 frames not drawn). **The decode thread is the limit**: busy 1,874 to 1,903 ms of every 2 s, 6 % of its samples waiting. Its own profile, per frame (the timers add 2.2 ms): 15,735 GX draws of 4.5 vertices on average (301 cache hits), vertex decode 8.3 ms (439 ns a draw plus 100 ns a vertex on the four main formats, all direct `f32` positions, normals and texture coordinates), pack 3.5, the command loop around the leaves 6.4, cache hit copy 1.8, state build 1.2, cache lookup 1.1, format 1.1: the fixed cost of each small draw is what costs, not the vertices. Sampled: `memcpy` 9.5 % (the cached draws 5.1, the others 4.3), `fzgx_gp_run` 8.0, `fingerprint` 7.0 (`fzgx_gx_dl_check`), `cvt_f32_3` 5.9, `fs_note` 5.5 (the profile's own bookkeeping). **The game thread** (13.0 ms a tick): 24.5 % in `fn_8006FDEC` and 5.7 % in the `OSGetTime` it calls, the game's busy loop on its draw-done flag (`avsystem.c:218`: it spins until the decoder has finished), 19.2 % asleep to the retrace, 10.0 % blocked, 7.5 % in `fingerprint` (from `fzgx_platform_gx_write_u32`), 7.9 % in `memcpy`; so about a third of its "work" is waiting for the decoder. **The render thread** waits 65.5 % (cache flush 6.3, texture hashing 6.0, `memcpy` 5.1, `fzgx_tev_spec_key` 1.3). `fingerprint` is the display list detector of diag v16: over the day's 345 windows it compared thousands of lists and found 0 changed, and it costs 7 % of the saturated thread and 7.5 % of the game thread. Candidates, by expected gain, none done: (1) the detector behind a debug option, off by default; (2) a path for runs of small draws of the same format and state in the decoder (per-draw set-up, pack and loop: 18 of the 25.7 ms); (3) the game's spin gives no frame rate, only a core's worth of heat; (4) nothing to gain on the render thread while it waits.
  - The two CPU changes chosen from that audit (2026-12-13, not run on the console). (1) The display list detector is a debug option, `dl_check`, off by default (added last, so the bits of a saved debug mask stay): `gx_game.c` sets `fzgx_gp.dl_check` and the FIFO's resolver only when it is on, and the `gx display lists` line then reads 0 compared. (2) The decoder, for runs of small draws: `decode_draw_f32` (`gx_gp.c`, `vfmt_entry.f32_ntex`) decodes the race models' formats (direct f32 position and normal, an optional direct RGBA8 colour 0, one to three direct f32x2 texture coordinates) straight into the packed vertex, with no converter call per attribute, as `decode_draw_s16` does for the selection screens; and the decoder writes a draw's vertices where the recorder would copy them (`fzgx_gp.draw_dst`, `on_draw_dst` in `gx_frame.c`: the end of the frame's vertex array), so `on_draw` no longer copies 132 bytes a vertex. `test_gx_gp` (built with the reference decode compared bit for bit, `FZGX_GP_VERIFY`): the six formats of the family take the new path with the expected values, three formats outside it do not; the recorder's tests pass with the sanitizers. Host bench (`bench_gx_decode 15700 4 80 0 0 22 0x98 0 22 1`, a frame shaped like the two-player race, no cache hit as on the console; best of six runs, twice): 1.85 ms before, 1.16 to 1.22 after (35 % less); the other shapes are unchanged or better (1,400 draws of 100 vertices without the cache 4.02 to 2.91, the s16 screen 1.61 to 1.55, the fully cached frame 3.2 to 3.3 both ways). The host says the direction, not the console's milliseconds. The decode profile line (`gpu_profile`) now says how many draws a frame took each fast path: `N cache hits, N on the s16 path, N on the f32 path`, so a console profile shows whether the race models took the new path (the owner's profile of 2026-12-12 could not: the counter did not exist). Ryujinx: frame 300 has the same commands, draws and vertices as before, and the run reaches frame 374 and the known timeout (that frame's own counts differ from run to run on Ryujinx, 3,172 to 4,096 draws over twelve earlier logs, so they compare nothing).
  - Decomp round r810, second pull (`0d2b25352`, on the owner's "go ronde", one commit of 46 files): the fix of M-157 (the SFH handle table sized for LP64, `include/sofdec/sfh_handle.h`), the heap's Cell header back to 0x20 bytes (`heap.c`; the port's `src/debug/heap_check.c` follows: `CELL_HEADER` 0x20), host-only guards and an allocator-failure log line. Probe, probe_compat and compile 3,863 of 3,865 files (the same two failures; `collapsed` 384 of 385, `tu_split` 41 of 41), abi-check 881 (the same split), and the link analysis counts 8 retail data objects defined as more than one storage where it counted 31. The chain builds; `lbl_12_bss_7A50` is 0x308 bytes in the ELF (0x208 before); one Ryujinx run of the heapcheck NRO with the new header reaches frame 374 and the known `GP WAIT Timeout` with no heap check failure. M-157 is fixed and confirmed on the console: the owner reports that the story movie plays (his log, NRO `00673c3`, opens `story05A.sfd` with no `cri error` and no fault). The peer asks for the free space of heap 2 after a circuit's `.mal` lists: the `mem:` line of every console log gives each heap's free space every 10 s.
  - Console run of the NRO `c682cc6` (decode counter; linked 23:38Z, md5 `0fd33d3486c2716807ee60adcfefc48a`, deposited at 00:39 with the usual checks) with `cpu_profile` and `gpu_profile` on, two players, system clocks, 121 s, no fault, the same windows measured as in the `d7dee25` run. The counter shows the new path in use: in the heavy race windows 82 to 92 % of the draws are on the f32 path (16,366 of 17,707; 14,586 of 16,936), and a few dozen in the menus, 10,575 of 11,599 draws on the s16 path in the selection screen. Decode profile of the windows over 12,000 draws a frame, per 1,000 draws: the run 1.68 ms before (8 windows, 13,700 draws) and 1.32 after (19 windows, 16,100 draws), pack 0.21 to 0.06, the command loop around the leaves 0.38 to 0.23, vertex decode 0.49 to 0.43 (the profile's own timers are in all of these). So the gain is 21 % of the decode run per draw, against the 35 % the host bench gave on a bare frame, and it comes from the pack and the loop, not from the vertex conversion. The decode thread stays saturated in the heaviest windows, 1,843 to 1,895 ms of every 2 s, and the frame rate there is 32 to 40 fps with 17,000 to 20,000 draws a frame (this race draws more than the one of the first run: 20,078 draws at most against 15,735, so the two runs are not the same load and their fps cannot be compared). In the CPU profile `fingerprint` and `cvt_f32_3` no longer appear among the sampled functions of the decode and game threads. The owner said nothing of the models' shapes or colours in this run. Heap 2 at the new header: 6.09 of 12.00 MiB free in the race (the decomp's question: the free space after the circuit's `.mal` lists is in the `mem:` line). Owner decision (2026-12-13): the port's decode work stops here; reducing the number of draws a frame (15,000 to 20,000 of about 4.5 vertices in a two-player race) is a future decomp project, to be written up as a request when it starts, not a port change.
  - Owner's report (2026-12-13, after the runs above, no log or screenshot yet): in a replay of a race with a custom machine, the pilot is drawn under the machine. Not known: the NRO it was seen with (the decoder's f32 path of `c682cc6` rewrites every model's vertices, bit for bit against the reference in the host tests, but nothing in a log says it is innocent), whether a stock machine does the same, whether the race itself shows it, and whether it already happened before today. Answers of the owner: it was already so before today, and a stock machine does not do it. The two replay screenshots of 2026-12-10 19:43 in `crash/` (a purple custom machine, "SELECT CAMERA" at the bottom, the pilot a small figure close to the machine's underside) belong to the console run `console_dec10_f` (NRO `46249c6-dirty`, linked 18:31Z, the replay module loaded at 182139 s): so it is not a regression of the decoder's f32 path, which came three days later. **Gone on the new NRO, by the owner's report** (2026-12-13, the NRO deposited that night, `c682cc6`; no log or screenshot of that replay was read): the pilot is where it belongs. Cause not established. The only changes between the NRO of the screenshots and this one that touch what a custom machine is built from are the decomp's r810 rounds (the heap's Cell header back to 0x20 bytes, which changes every allocation, the SFH table, host-only guards), so a fix by the decomp is likely, but nothing here shows which; the port's f32 decode path cannot have fixed a placement. Closed on the owner's word; if the pilot is under the machine again, the screenshots of 2026-12-10 and `console_dec10_f` are the reference. It joins the custom machine's faults (M-150, M-152, M-153 in `DECOMP_REQUESTS`). 
  - Console crash of the NRO `c682cc6` in a replay (2026-12-13, log `console_c682cc6_cr.log`, 115,273 bytes, stamp `c682cc6`, debug mask 0x1000, no `cri error`): about 68 s after the launch, game mode 12 submode 168, `CRASH exception 0x101: far 0x100000cd7895e40, pc elf+0x1570b0, esr 0x92000004`, in `fn_1_F2820` (`replay.c`, decomp `0d2b25352`). The faulting load is `ReplayBuffer::index` through `g_ctrl.buffer` (`ldr x15,[x8,#64]` then `ldrh w14,[x15,#160]`), and the pointer read is `0x0100000cd7895da0`: byte 7 of the 8-byte pointer holds 1 where a heap pointer has 0 (`x21` shows the same value plus 0xA4). In the port's ELF the object `lbl_1_bss_7EFD8` is 0x48 bytes (the retail one 0x44, with a 4-byte pointer at +0x40), so a store at +0x44..+0x47 that is harmless on the GameCube lands in the pointer here. Open, cause not proved: which store writes the byte is not known, and the replay was a race with a custom machine (the owner's word; a replay of the same circuit, st01 Twist Road, with a stock machine on the same NRO ran 94 s and 48 windows of submode 168 with no fault, log `console_c682cc6_orig.log`, against 68 s and 21 windows for the crash: one run each, and that replay was not a Grand Prix (the owner), so the machine and the game mode both differ from the crashes: the custom machine is not shown to matter; it repeated on 2026-12-13 01:24 (log `console_c682cc6_cr2.log`, same NRO, same `pc` and frames, a Grand Prix replay with a custom car, the stray byte 3 this time: `0x0300000266137ca0`; both crashes were a Grand Prix race with a custom car, the first one on the same circuit by the owner's word, and the clean replay was neither, so the machine and the mode are not separated); the owner's pilot-under-the-machine report is also a custom-machine replay, and no link between the two is shown); the port's code does not write that object (`replay.c` did not change between `9466f1375` and `0d2b25352`, and the earlier replays of the session ran). A reading candidate only: the loops of `fn_13_0` (`replay_mode.c:313`, `:317`) write `unk_3C[k]` and `unk_38[k]` for `k < n` with `n` up to 31 against arrays of 4. A second reading candidate, which fits a byte that changes between runs: the store `(&lbl_1_bss_7EFD8.unk_38)[r->unk_4] = r->unk_590` of `fn_1_331EC` (`game.c:4587`), where `r->unk_4` is the racer index (up to 29 in a Grand Prix field) against a 4-byte array; slot 15 gives +0x47 (the owner started last on the grid in the second crash's race: with a 30-racer field and `r->unk_4` as the grid slot that is 29, +0x55, not +0x47, so the candidate stands only if the index is not the grid position; the decomp's reading then excluded it for a human, whose index is 0..3, and its hardening `e6adb411a`, pulled in the round below, is not a fix). Entered as M-158 in `DECOMP_REQUESTS`; nothing is changed in the port. Next detector, only if the owner meets it again with a log that does not decide: log the `n` of `fn_13_0` and the bytes +0x40..+0x47 of the object when a replay starts.
  - Shader keys merged again (2026-12-13, on the owner's request, `make spec-keys` over the console's `tev_keys_new.txt` and `xf_keys_new.txt` and the 33 `fzerogx.log*` fetched that night, plus the logs kept on the PC): 8 tev keys the lists lacked (all 8 in the console's keys file and in two logs each, from the runs of `c682cc6`), none for xf; `assets/shader_keys/tev_keys.txt` now holds 2,529 keys and `xf_keys.txt` 359. A second merge adds 0. Not built: the next NRO compiles the 8 specialised shaders; the SD packs of the console are untouched.
  - Decomp round of lot 17 (`e6adb411a`, pulled on the owner's "go ronde" 2026-12-13, two commits of the decomp's side: 7 files, 296 insertions): `e6adb411a` bounds the racer-slot stores of the replay state in `fn_1_331EC` (`game.c`, new `include/rel/main_rel/replay_racer.h`) on the host only, MWCC text unchanged, as a hardening that the decomp says is **not** the cause of M-158, and `053c3a27b` adds `tools/portable/version_manifest.py` and `docs/NRO_REGIONS.md` (three regions in one NRO: plan, cost, blockers; no port change). Probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat (unchanged), abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value, unchanged), link analysis and `docs/reports/{probe,probe_compat,link,abi}_e6adb411a.md` (the four equal to the previous round's but for the `game.c` line numbers in the abi list); the NRO, the heapcheck NRO and `abi-check` build. One Ryujinx run of the heapcheck NRO (21 s): frame 374, the `GP WAIT Timeout` and the game's reset path (`OSResetSystem`, `left main (0)`), no fault, the same end as the previous rounds. M-158 is still open (see `DECOMP_REQUESTS`); the trace patch the decomp holds for it (`held_trace.patch`, logs any change of bytes 0x44..0x47 of `lbl_1_bss_7EFD8`) is built from a scratch worktree of the decomp for one console run.
  - M-158 trace run (console, 2026-12-13 16:25; NRO `ad08e43` built from a scratch worktree of the decomp with `held_trace.patch` on `e6adb411a`, stamp `ad08e43, linked 2026-12-13T15:06Z`, md5 `904344ab61d5d848f8500fce85d542dc`, deposited on the owner's "depot" after two identical reads of the log, a `.new` file and the md5 read back): the Grand Prix replay with a custom car crashed again in `fn_1_F2820`, the byte 7 of `g_ctrl.buffer` at 1. The trace is blind for the replay: its budget of 24 lines went in mode 10 submode 156 to `fn_1_331EC` for the racers 29 to 18 (the `slot >= 4` test), none in mode 12. M-158 stays open; the slot stores of `fn_1_331EC` are bounded in that build and the crash stays, so they are not the writer. Next trace: log a change of bytes 0x44..0x47 only (see `DECOMP_REQUESTS`).
  - M-158 second trace run (console, 2026-12-13 16:39; NRO with `held_trace2.patch` on `e6adb411a`, stamp `9fb58ba, linked 2026-12-13T15:32Z`, md5 `42dbfaec1cdd486cc8e479ffa0af0d70`, deposited on the owner's "depose le" after three identical reads of the first trace's crash log, a `.new` file and the md5 read back): crashed again in `fn_1_F2820` (byte 7 at 3). The trace was alive in mode 12 and saw byte 7 go from 0 to 3 at `331EC_begin` of racer 29, 45 ms before the crash, with no change at the three sites of `fn_1_3308`: the writer is outside the traced sites. All four crash logs crash 11 to 27 s after the replay-end screen loads, not during the replay; the stock-machine clean run sat there 75 s without a fault. M-158 stays open (see `DECOMP_REQUESTS`).
  - M-158 third trace run (console, 2026-12-13 16:54; NRO with `held_trace3.patch` on `e6adb411a`, stamp `1dc8694, linked 2026-12-13T15:48Z`, md5 `4132e77634d3d74f2b9d6f7e433ef32e`, deposited on the owner's "depose le" after three identical reads of the previous crash log, a `.new` file and the md5 read back): crashed again in `fn_1_F2820` (byte 7 at 1). The call ring shows no change at `3308_end` and the change at the next call, `fn_1_331EC` for racer 29, 0.56 ms later: the writer is in the window between the end of `fn_1_3308` and the first racer callback of the frame, in the game thread or in another thread of the port. The 331EC loop runs every frame in the replay-end screen. Byte 7 alternates 1, 3, 1, 3, 1 over the five crashes. M-158 stays open (see `DECOMP_REQUESTS`).
  - M-158 fourth trace run (console, 2026-12-13 17:13; NRO with `held_trace4.patch` on `e6adb411a`, stamp `1dc8694-dirty, linked 2026-12-13T16:03Z`, md5 `f343f6aeb9a0b40226e4b41cc1fab6d3`, built and deposited on the owner's "reconstruis avec le quatrième patch" and "depose le", the console log read three times unchanged before the swap, a `.new` file and the md5 read back): crashed again in `fn_1_F2820` (byte 7 at 3; the byte alternates 1, 3, 1, 3, 1, 3 over six crashes). The 64-call ring puts the change between the `task_begin` and the `task_end` of the scheduler task `fn_1_35124` (priority 5, a call of the sound update `fn_1_A0978`), a window of 103 ticks (5.4 us). Either the writer is inside that sound call, or it is a write from outside the game thread; the log does not decide. M-158 stays open (see `DECOMP_REQUESTS`).
  - M-158 fix test (console, 2026-12-13 17:31; NRO = `e6adb411a` + the decomp's `fix_m158_sound.patch` + `held_trace4.patch`, stamp `1dc8694-dirty, linked 2026-12-13T16:17Z`, md5 `624b4feaf6c1c1e85a87202f722d733b`, built on the owner's "reconstruis avec le correctif et la trace" and deposited on his "depose le", the console log read three times unchanged before the swap, a `.new` file and the md5 read back): cause found. The sound update `fn_1_A0978` (scheduler task `fn_1_35124`, priority 5) increments a counter byte at `idle[id]` with `id = 0xFF` for a sound slot without a car, 255 pairs past a 30-entry array, which in the port's link is `lbl_1_bss_7EFD8 + 0x47`, the top byte of the replay buffer pointer (1 or 3 slots without a car = the alternation 1, 3, 1, 3, 1, 3). With a host-only guard `if ((u32)id >= 30) continue;` the replay-end screen of the same kind of replay stayed up 79 s (the crashes came after 11 to 27 s), no `CRASH`, `Shutdown complete`, byte 7 at 0 all through the log. One run: the cause is supported, the fix is not shown complete. The decomp pushed the guard as `d9a66023c` (with the PAL commits below it); it is not pulled here, so M-158 stays open in `DECOMP_REQUESTS` until the owner's "go ronde" and a console run of a clean NRO.
  - Decomp round of the M-158 fix (`d9a66023c`, pulled on the owner's "go ronde" of 2026-12-13, four commits of the decomp's side: `fe6f680f`, `10416c4a` and `02010c76` are PAL work (a version sweep tool, `units.json` and `regional_fragments.json`, whole-file PAL fragments under `src/**/regional/` and `*_pal_regional.c`, 12 files) that the port does not compile, and `d9a66023c` is the host-only guard `if ((u32)id >= 30) continue;` in `sound.c` `fn_1_A0978`, the fix of M-158 as tested on the console). Probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat (unchanged: the new PAL files are not among the 3,865), abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value, unchanged), link analysis and `docs/reports/{probe,probe_compat,link,abi}_d9a66023c.md` (the four equal to the previous round's, but for the `sound.c` line number in the abi list, 4043 to 4051: the guard adds 8 lines); `make check` clean at `d9a66023c`; the NRO, the heapcheck NRO and `abi-check` build. One Ryujinx run of the heapcheck NRO (about 30 s): frame 374, the `GP WAIT Timeout` and the game's reset path (`OSResetSystem`, `left main (0)`), `Shutdown complete`, no fault, the same end as the previous rounds. M-158 stays open until a console run of a clean NRO built from the pulled commit. The decomp pushed one more commit after the pull, `cfb377b0`, with the same guard in `fn_1_A3A1C` (the same defect, counters at `lbl_1_bss_6F31C`, whose `[255]` lands in an unnamed gap of 0x18 bytes between `lbl_1_bss_7ACF8` and `lbl_1_bss_7AD00` in the port's link): not pulled, it waits for the owner's word.
  - M-158 clean NRO run (console, 2026-12-13 18:24; the standard NRO relinked from the pushed `99140a4`, stamp `99140a4, linked 2026-12-13T16:58Z`, md5 `8e8cd45a21515bcd2fc38efe6ca75bee`, deposited on the owner's "depose le" after three identical reads of a log that ended on `Shutdown complete`, a `.new` file and the md5 read back): no crash, `Shutdown complete`, two replays of `st01` that stayed in the end screen 94 s and 236 s (the crashes came after 11 to 27 s). With the test build's run, three replays passed the screen where five crashed. M-158 is marked fixed at `d9a66023c` in `DECOMP_REQUESTS`; the owner's machine and mode are not visible in the log, only the owner can say whether it was the Grand Prix with a custom car; the retail out-of-range writes (`idle[255]`, `recent[255]`, `counters[255]`) still exist in the other builds, and `cfb377b0` (a defensive guard in `fn_1_A3A1C`) is pushed in the decomp, not pulled and not in these runs.
  - Decomp round of `8556d5ac3` (pulled on the owner's "go ronde" of 2026-12-13, three commits of the decomp's side after `d9a66023c`: `cfb377b0` is the host-only guard `if ((u32)id >= 30) continue;` in `sound.c` `fn_1_A3A1C` (the same defect as M-158, `counters[255]` of `lbl_1_bss_6F31C`, defensive in the port's link), `adf935eac` and `8556d5ac3` are `docs/PORTABLE_TYPES.md` only: M-158 fixed and confirmed on the console, caveats recorded). Probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat (unchanged), abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value, unchanged), link analysis and `docs/reports/{probe,probe_compat,link,abi}_8556d5ac3.md` (the four equal to the previous round's but for the title line); `make test` 14 tests OK; `make check` clean at `8556d5ac3`; the NRO, the heapcheck NRO and `abi-check` build. The guard is in the link: `fn_1_A3A1C` grows from 0x1c8 to 0x1dc bytes, `fn_1_A0978` stays at 0x11c. One Ryujinx run of the heapcheck NRO (about 19 s of emulated time): frame 374, the `GP WAIT Timeout` and the game's reset path (`OSResetSystem`, `left main (0)`), `Shutdown complete`, no fault, the same end as the previous rounds. This round's NRO has not run on the console: the console still holds the `99140a4` NRO, which does not contain the `cfb377b0` guard.
  - M-158 run of the round's NRO (console, 2026-12-13; NRO built from the pushed `fc445f4` on `8556d5ac3`, stamp `fc445f4, linked 2026-12-13T20:39Z`, md5 `e76370a217e809e586eafed8a76935d1`, deposited on the owner's "depose le"): no crash, `Shutdown complete`, about 644 s ended by the owner, three loads of the replay-end screen that stayed up about 79 s, 116 s and 242 s; it is the first console run with the `cfb377b0` guard in `fn_1_A3A1C`. The machine and the mode are still not visible in the log.
  - Decomp round of `e72c1fb03` (pulled on the owner's "go ronde" of 2026-12-13, one commit of the decomp's side after `8556d5ac3`: "PAL round 2", GFZP01 at 9,896 of 17,401 functions verified byte-exact (56.9 %, from 28.0 %), 115 files: `config/GFZP01/**/symbols.txt`, `config/GFZE01/{units,regional_fragments}.json`, `docs/NRO_REGIONS.md`, `state/portable/audit_baseline.json` and whole-file PAL fragments under `src/**/regional/` and `*_pal_regional.c`/`*_pal28_regional.c`; three existing PAL fragment files change, `interview_pal_regional.c`, `sel_static_disp_c_pal_regional.c` and `operation_c_pal_regional.c`, none of them one the port compiles; the decomp states USA bytes unchanged, 4,750 objects equal, 777 devices). Probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value): unchanged, and `docs/reports/{probe,probe_compat,link,abi}_e72c1fb03.md` equal to the previous round's but for the title line; `make test` 14 tests OK; `make check` clean at `e72c1fb03`; the NRO, the heapcheck NRO and `abi-check` build, and `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes. One Ryujinx run of the heapcheck NRO (about 32 s of emulated time): frame 374, the `GP WAIT Timeout` and the game's reset path (`OSResetSystem`, `left main (0)`), `Shutdown complete`, no fault, the same end as the previous rounds. The first chain run of this round was misread once: the wait read the previous round's `round2.done` before the script removed it, so the reports were copied too early (same title as the previous round); they were deleted, the chain was waited for again and the reports copied from the files dated after the build. This round's NRO has not run on the console, which holds `fc445f4` (the code is the same, only the decomp pointer moves).
  - Decomp round of `db0e9e879` (pulled on the owner's "go ronde" of 2026-12-14, three commits of the decomp's side after `e72c1fb03`: `9e4dae823` "PAL round 2, lot 24" (GFZP01 at 10,579 of 17,401 functions verified byte-exact, 60.8 %), `0088513a4` (the 13 device-marked units, 10 interview and 3 customize, cut as PAL fragments on the owner's go in the decomp session: 10,603 of 17,401 by its message, devices 777 to 784, USA bytes unchanged) and `db0e9e879` (`docs/NRO_REGIONS.md` only: the total after the 13 units is 10,612 of 17,401, 61.0 %, the message of `0088513a4` was an arithmetic slip); 65 files, config, `symbols.txt`, `docs/NRO_REGIONS.md`, the audit baseline and PAL fragments under `src/**/regional/` and `*_pal_regional.c`; three existing PAL fragment files change, `_prolog_pal_regional.c` and `toolkit_b_pal_regional.c` of `customize` and `interview_pal_regional.c`, none of them one the port compiles; the decomp states 4,750 USA objects equal). Probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value): unchanged, and `docs/reports/{probe,probe_compat,link,abi}_db0e9e879.md` equal to the previous round's but for the title line; `make test` 14 tests OK; `make check` clean at `db0e9e879`; the NRO, the heapcheck NRO and `abi-check` build, and `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes. One Ryujinx run of the heapcheck NRO (about 33 s of emulated time): frame 374, the `GP WAIT Timeout` and the game's reset path (`OSResetSystem`, `left main (0)`), `Shutdown complete`, no fault, the same end as the previous rounds. The wait on the build chain read nothing stale this time (`round2.done` was removed before the launch, the Monitor waited for its `finished` line, and the output files were dated after the build). This round's NRO has not run on the console, which holds `fc445f4` (the same code, only the decomp pointer moves).
  - Decomp round of `9d0c8d954` (pulled on the owner's "go ronde" of 2026-12-14, three commits of the decomp's side after `db0e9e879`: `a9781b0b0` "PAL round 3" (lots 32-37, GFZP01 at 11,004 of 17,401 functions verified byte-exact, 63.2 %), `9e2559a46` (round 3 add-ons, 11,062, 63.6 %, devices 802) and `9d0c8d954` "PAL round 4" (lots 38-47 and the held patches applied on the owner's go in the decomp session: 12,517 of 17,401, 71.9 %, devices 841, USA bytes unchanged); 130 files, 289,377 lines added: config, `symbols.txt`, `docs/{ASM_POLICY,NRO_REGIONS}.md`, the audit baseline, `tools/portable/auditall.py` and PAL fragments). Three source files that the port compiles change, each only inside `VERSION_GFZP01`, so the USA branches the port builds are the same: `include/dolphin/ax.h` (PAL's 0xF4-byte `AXPB`, `AXVPB` 0x22C; the USA `AXPB` stays 0xEC and `AXVPB` 0x224), `include/dolphin/gx/GXPriv.h` (PAL's `GXData` with three texture-region sets, 0x5B0; the USA one stays 0x4F8) and `src/rel/main_rel/accessory.c` (the macro `ACCESSORY_NO_DRAW_ID`, 184 for USA and 185 for PAL, in `fn_1_115BE8` and `fn_1_11677C`; the decomp says its USA objects are identical). Probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value): unchanged, and `docs/reports/{probe,probe_compat,link,abi}_9d0c8d954.md` equal to the previous round's but for the title line and two line numbers in the abi list (`GXPriv.h` 1269 to 1282, `accessory.c` 2794 to 2800, the lines the three diffs add); `make test` 14 tests OK; `make check` clean at `9d0c8d954`; the NRO, the heapcheck NRO and `abi-check` build, and `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes. One Ryujinx run of the heapcheck NRO (about 19 s of emulated time): frame 374, the `GP WAIT Timeout` and the game's reset path (`OSResetSystem`, `left main (0)`), `Shutdown complete`, no fault, the same end as the previous rounds. This round's NRO has not run on the console, which holds `fc445f4`; unlike the last two rounds the code is not the same, the headers above changed (only inside `VERSION_GFZP01`).
  - NRO of `acaae35` (the round of `9d0c8d954`; linked 2026-12-15T12:26Z, 35,696,454 bytes, md5 `83078fc97149a07cc6da9c8e028bf09a`) deposited on the console at 15:23, after one stop: the third read of `fzerogx.log` before the swap returned an entry with size 0, date 1970 and no mode (twice), so the NRO was not replaced; the owner closed the game (it was running, a launcher-only run of `fc445f4` that wrote a new 1,674-byte log), after which the log read the same three times and the swap went through: `.new` read back with the same md5, then replaced and read back, same md5. Not run since: nothing is known of this NRO on the console. Shader keys merged again (the same day, on the owner's request, `make spec-keys` over the console's `tev_keys_new.txt` and `xf_keys_new.txt`, fetched after the deposit): 26 tev and 3 xf keys the lists lacked; `assets/shader_keys/tev_keys.txt` now holds 2,555 keys and `xf_keys.txt` 362 (the files are the ones of 2026-12-13 22:45 and 22:53, so these keys come from runs after the previous merge); a second merge adds 0, no line removed. Not built: the next NRO compiles the 29 specialised shaders; the SD packs of the console are untouched.
  - Console run of the NRO `acaae35` (log `fzerogx.log`, stamp `acaae35, linked 2026-12-15T12:26Z` on line 1, 230,441 bytes, 15:32; the file did not move across two reads): GFZE01, handheld, 4:3 stretch, EFB scale 1, frame skip auto, about 146 s of game, 8,466 frames, stages `st05` (the demo, a few seconds after the launch) and `st34`; 0 `CRASH`, 0 fault, `pad: Minus held 3 s, quitting` by the owner, `game: left main (0)`, `launch: game returned 0`, `Shutdown complete`. The first console run of a round whose compiled sources changed (`ax.h`, `GXPriv.h`, `accessory.c`, inside `VERSION_GFZP01` only): it shows boot, two stages and a clean exit on the USA disc, which is what the unchanged USA branches predict; it does not exercise a PAL disc, a replay or story mode. Performance over 71 samples of `gx_dk: perf`: 39.7 to 60.7 fps (59.7 fps in the last one, 585 draws per frame). Shaders: the launcher listed `26 tev and 3 xf keys waiting to be compiled` (the keys merged the same day are in no pack of this NRO; it was built before the merge) and the owner did not run the compile row; the game loaded 3,858 tev and 359 xf modules from romfs plus 21 tev and 1 xf from the SD packs, used 289 tev and 94 xf, and logged 1 unknown tev key (2 states drawn with the all-divides variant), appended to `shaders/tev_keys_new.txt` on the console (58 lines there now, not yet merged into `assets/shader_keys/`).
  - Shader key merged (2026-12-15, on the owner's request, `make spec-keys` over the console's `tev_keys_new.txt`, 58 lines, and `xf_keys_new.txt`, 8 lines, fetched after the run of `acaae35`): the 1 tev key that run logged as unknown, none for xf; `assets/shader_keys/tev_keys.txt` now holds 2,556 keys and `xf_keys.txt` 362; a second merge adds 0, no line removed. Not built: the next NRO compiles it; the SD packs of the console are untouched.
  - Decomp round of `cd3251674` (pulled on the owner's "go ronde" of 2026-12-16, three commits of the decomp's side after `9d0c8d954`: `e3bb739d8` "PAL round 5" (lots 48-57 and the held patches applied on the owner's go: GFZP01 at 16,248 of 17,401 functions verified byte-exact, 93.4 %, devices 850, USA bytes unchanged), `cdbbe63fa` "PAL round 6" (lots 58-67: 16,502, 94.8 %) and `cd3251674` (the audit triage of the 172 untriaged rows of round 6: 159 verdicts, 13 real PAL host-build defects left open, none reachable while the port compiles GFZE01 only); 326 files, 200,118 lines added and 1,670 removed: config (`GFZP01` and `GFZE01` fragments, units and splits), `symbols.txt`, `docs/{ASM_POLICY,NRO_REGIONS}.md`, the audit baseline, `tools/portable/auditall.py` and 311 files under `src/`, every one a PAL regional fragment (309 added, `cloth_pal47_regional.c` deleted, `sel_b_pal43k_regional.c` changed). Unlike the last round, no source or header outside those fragments changed, so the compiled sources are the ones of `acaae35`. Probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value): unchanged, and `docs/reports/{probe,probe_compat,link,abi}_cd3251674.md` equal to the previous round's but for the title line (no line number moved); `make test` 14 tests OK; `make check` clean at `cd3251674`; the NRO, the heapcheck NRO and `abi-check` build, and `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes. One Ryujinx run of the heapcheck NRO (Shutdown complete at 38.3 s of the guest clock, against about 19 s the last round; Ryujinx timing proves nothing here): frame 374, two `GP WAIT Timeout`, the game's reset path (`OSResetSystem` twice, `left main (0)`), `Shutdown complete`, no fault, the same end as the previous rounds. This round's NRO has not run on the console, which holds `acaae35`.
  - The game's `GP WAIT Timeout` on Ryujinx, found and removed (2026-12-16, on the owner's request; it had ended 4 of the 6 earlier Ryujinx runs at frame 374 through the game's reset path, M-146). Cause proved by a detector (two log lines: `the decoder waited N ms for the renderer to free a frame` and `the draw-done event ran N ms after the game queued it`, plus `waited N ms for the GPU to finish frame F before reusing its slot`): at frame 374, the first race frame (3,600 to 3,800 draws), Ryujinx's GPU thread held the render thread 4,627 ms at the slot's fence (its own log: `WaitOnSyncpoint ... took more than 1000ms`); the decoder, blocked for a free frame in the display copy, waited 4,636 ms; the draw-done event behind it ran 4,678 ms after the game queued it, 4,678 in the queue, 0 decoding, 4,636 waiting for the renderer, so the game's one-second wait (`avsystem.c`, then its reset path in `_prolog.c`) expired. Game thread on core 0, decoder on core 2: not a scheduling problem; the event was not queued late. The decode statistics had hidden it: their counters grow when a wait ends, so a wait still running when the 2-second line is written is missing from it (856 ms of 2 s looked idle). A run with the SD file `uber_only` (every draw with the ubershader) hit the timeout earlier, on a frame of one draw (`sending object 0/0`, a syncpoint wait over 1 s at its first draw): what stalls is Ryujinx's GPU thread on the first use of heavy shaders, not the volume the decoder gives it (the shader translation itself is inferred from that, not measured). Fix, in the platform code: the decoder waits for a free frame at most `RENDERER_STALL_MS` (250 ms, `gx_game.c`); then `fzgx_fq_acquire_timed` (`gx_frame.c`, a timed wait checked against the monotonic clock) reports a stall, the decoder takes back the frame it has just submitted (`fzgx_fq_take_back`) and records the next one into it, without waiting, until the renderer releases a buffer. The frames made meanwhile are not drawn (the screen keeps the last one), a texture invalidation in one is carried to the next (`carry_tex_invalidated`), and the log says when a stall starts and how long it lasted with how many frames were not handed over. A first version, the render thread signalling the stall after 250 ms of fence wait, did not work: Ryujinx returns from `dkFenceWait` after about a second whatever the timeout, past the game's second. Tests: `test_queue_stall` and `test_carry_invalidate` in `test_gx_frame` (ASan and TSan), `make test` OK. Ryujinx run (heapcheck NRO, the SD config of the earlier rounds: 16:9, EFB scale 2, frame skip off): no `GP WAIT`, no `OSResetSystem`, no fault, no `decoder error`, no heap check failure; five stalls (411, 594, 635, 3,155 and 7,350 ms, with 6, 7, 10, 2 and 109 frames not handed over); the game went on to frame 7,800 in a story race (`mode 9 submode 140`) at about 32 fps and 310 draws a frame, and was stopped after 326 s of the guest clock by the Ryujinx process being killed. A Ryujinx run of the heapcheck build therefore no longer ends at frame 374 by itself: stop it (10 minutes at most). Limits: the picture after a stall was not looked at; not run on the console, whose recent logs show a longest slot wait of 11 ms, so the new path should not run there (a renderer stalled for 250 ms would now drop frames where the game used to reset itself); this session made five Ryujinx runs, two more than the three allowed for an unknown bug (the owner asked for the fix; one run was invalid, the debug option being an SD file and not a `config.ini` line, and one launched a second instance over a first still alive).
  - Decomp round of `4dc02337c` (pulled on the owner's "go ronde" of 2026-12-16, two commits of the decomp's side after `cd3251674`: `a0dccfb9e` (three PAL fragments no `regional_fragments.json` entry references, `rodata_0_pal52_0`, `rodata_0_pal52_1` and `rodata_6A0_pal52_1`, deleted; audit baseline 13,194 to 13,185 keys) and `4dc02337c` (the 13 PAL host-build defects the audit triage of `cd3251674` had left open fixed: USA layouts for the `pal61b` burner and motion data, char text in `data_pal67_B18`, host-only view pads of `pal59s` under `__MWERKS__`; baseline 13,185 to 13,168 keys; the decomp states the MWCC bytes unchanged, 850 devices)); 9 files, 71 lines added and 712 removed: `config/GFZP01/main_rel/symbols.txt`, `docs/NRO_REGIONS.md`, the audit baseline, the three deleted fragments and three changed ones (`lbl_1_data_2BD54_pal61b.c`, `sel_static_disp_c_pal59s_regional.c`, `data_pal67_B18.c`), all PAL regional fragments the port does not compile (it builds GFZE01 only), so the compiled sources are still those of `acaae35`. Probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value): unchanged, and `docs/reports/{probe,probe_compat,link,abi}_4dc02337c.md` equal to the previous round's but for the title line; `make test` 14 tests OK; `make check` clean at `4dc02337c`; the NRO, the heapcheck NRO and `abi-check` build, and `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes. One Ryujinx run of the heapcheck NRO, the first of a round since the GP WAIT fix: 483 s of wall-clock, frame 13,200 of a story race (`mode 9 submode 140`), no `GP WAIT Timeout`, no `OSResetSystem`, no fault, no `decoder error`, no `failed its check`; five renderer stalls absorbed (the renderer drew again after 2,804, 493, 299, 3,474 and 300 ms, with 2, 1, 2, 96 and 1 frames not handed over), the decoder waited 491 ms once for a frame, two slot waits of 300 ms or more logged. I stopped Ryujinx at 483 s, so the run ends without `Shutdown complete`, unlike the runs of the earlier rounds that the game's reset ended at frame 374; the picture after a stall was still not looked at. This round's NRO has not run on the console, which holds `acaae35`.
  - Console session of 2026-12-17 to 2026-12-18 (NRO `fbae94a` and three detector builds, each deposited on the owner's word with the full protocol: three identical reads of `fzerogx.log`, `.new`, md5 of the read-back, swap, md5 of the final file; only the NRO and the logs were written, never the memory card, `disc/` or `config.ini`). (1) `fbae94a` itself (md5 `5b121029`): console log 21:54, 1,300 s, frame 75,000, 630 perf samples from 23.2 to 61.2 fps, longest slot wait 13 ms, no `renderer is stalled` line (the GP WAIT fix's queue path was never needed on the console), `Shutdown complete`. (2) The owner asked for the USA disc as an ISO: `GFZE01.iso` (1,459,978,240 bytes, packed by `fzgx_disc.py pack`) was uploaded as `.part` then renamed, with no download or checksum afterwards as asked; the console's run from it (22:18) lists `disc 2: GFZE01 ...GFZE01.iso`, launches it, runs 152 s to frame 8,400 with no fault or stall, 74 perf samples from 41.2 to 60.6 fps, and reached the menu in 14.4 s against 18.5 s from the folder (one run each); a second run (22:21, 58 s) opened `staff_ghost/ghost1.dat` again. ISO loading works on the console; the contents were not compared bit for bit. (3) The owner saw no red time difference above the minimap in Time Attack against a ghost, and then that only the ghost's thruster flames are drawn, not its body: M-159. Three detector builds (stamps `fbae94a-dirty` of 21:25Z, 22:56Z and 23:17Z): the first two read the ghost block `lbl_1_bss_7B180` at the RETAIL byte offsets, which is wrong on the host (`unk_16C8` is at `0x1998`, not `0x16C8`; pointers widen), so everything they printed for the block except `unk_8` was withdrawn in M-159 and the peer was told; `src/launcher/ghost_probe.c` now reads the block through the decomp's own `GhostBssState` (test `tests/test_ghost_probe.c`, in `make test`), and the log has `ghost:` (every 2 s while a field is non-zero), `ghost2:` and `ghost watch:` (one line per retrace on which a field or a hash of the two ranges moves, from the first retrace, capped). Console result of the 23:17Z build (log 00:31, 117 s, no fault): the block holds `active` 1, GhostCalc id 44, count 1 and show time 1 from 0.19 s into each race (the staff-ghost race and the own-ghost race, race type 2), while every plain global `fn_1_ED540` reads (`ghostCount`, `ghostShowTime`, `ghostTimer`, `ghostDiff`, `ghostTime`, `ghostActive`, `ghostMode`, `ghostBonus`) stays 0: the split-object defect of M-159 is proved at run time. The fix is the decomp's (the 20 plain names of the reader block made members of `GHOST_BSS`, queued behind its audit); whether it brings the difference and the ghost body back is not known. Also: M-129 marked fixed on the decomp's word (its open status was stale), and a port check of M-105 and M-123 recorded in `DECOMP_REQUESTS` (no heap allocation failure line in the console run of `acaae35` nor the Ryujinx run of `4dc02337c`; the track is drawn).
  - Decomp round of `b34ee6931` (pulled on the owner's "go ronde" of 2026-12-18, seven commits of the decomp's side after `4dc02337c`: `896057e03` (PAL view pads), `ae19bd754` (`fn_1_9BBE4` as a PAL block, host-only NULL guards for 8 `nullres` rows and `fn_1_155120`), the audit rounds `097eb8081`, `a13320acd`, `f20f1c6a2` (host NULL guards, PAL fragment fixes, class 57 audit, verdict-merge and edit-check tools), the baseline `7c7e88151` and the r850 round `b34ee6931` (the remaining unproven rows closed, 14 PAL fragments that compile on the host, the M-159 ghost reader names, round-closing tools; audit baseline 9,703 keys, 0 untriaged, 0 unproven, as the decomp states)); 180 files, 12,918 lines added and 8,130 removed, 134 of them under `src/` or `include/` (60 without a PAL name, among them `src/rel/main_rel/*.c`, `src/dol/*` and `include/fzgx_nonnull.h`), so unlike the previous round this one changes sources the port compiles. The decomp states the MWCC bytes unchanged (for the M-159 change: mwcc compare 4,374 units, 0 differing, `shasum` 16 of 16 on GFZE01 and GFZP01, 850 devices); the port did not re-run that gate. Port side: probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat, link analysis and abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value): unchanged, and `docs/reports/{probe,probe_compat,link,abi}_b34ee6931.md` equal to the previous round's but for the title line and the line numbers of the abi rows; the NRO, the heapcheck NRO and `abi-check` build, and `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes. **M-159**: the plain names `ghostCount`, `ghostShowTime`, `ghostTimer`, `ghostDiff`, `ghostActive`, `ghostMode` and `ghostTime` no longer exist as symbols (macros over `GhostBssState` members, host only), so the port dropped its `extern` declarations of them from `game_run.c`: the `ghost:` line (count, show time, `unk_17BC` time, lap timer, difference, bonus) and the `ghost2:` and `ghost watch:` lines read the members through the typed probe, which gained `time` (`unk_17BC`) first as a failing assertion in `test_ghost_probe`; `ghost:` no longer prints a second column. One Ryujinx run of the heapcheck NRO (the `auto_input` of the game directory, a story race; the ghost is not exercised there): 422 s of wall-clock, last frame logged 16,500 (`mode 9 submode 140`), 50 fps in the race, no `GP WAIT Timeout`, no `OSResetSystem`, no fault, no `decoder error`, no `failed its check`, six renderer stalls absorbed (slot waits of 4,543, 523, 426 and 1,960 ms logged), stopped by me at the 7-minute limit, so the run ends without `Shutdown complete`. The ghost block before the race reads `unk_16C8` -1 and `unk_16CC` 0xFF from frame 8, as on the console. This round's NRO has not run on the console, which holds the detector build `fbae94a-dirty` of 2026-12-17T23:17Z; the M-159 fix is therefore not confirmed: it needs the owner's log of a staff-ghost and an own-ghost Time Attack race.
  - Console run of the round of `b34ee6931` (2026-12-18, the NRO of commit `b170608` deposited on the owner's word with the full protocol: eight identical reads of `fzerogx.log` (210,561 bytes, 00:31) before and a last one just before the swap, `.new` read back with the same md5 `e01e4d99…`, final file read back and compared, no `.new` left): the owner's log of 12:13 (stamp `b170608, linked 2026-12-18T02:00Z`, 204 s, `Shutdown complete`, 41.3 to 60.8 fps, no fault) holds two Time Attack races, the staff ghost then the owner's own. **M-159 confirmed on the console**: the reader's names see the block (count 1, show time 1 and `GhostCalc` id 44 from the start of each race), `time` moves, the lap timer is set at each lap change and the lap difference stored (546, -1,123, -3,679, -6,586), all of which stayed 0 at `fbae94a`; the owner reports "ça fonctionne", without detail on the picture. Two port-side notes: `ghost watch:` reached its 400-line cap at frame 3,557 because `time` changes every few frames (the second race is covered by the `ghost:` lines only), and the first race's `diff` (546) is still there when the second begins. The details are in M-159 of `DECOMP_REQUESTS`.
  - Decomp round of `9ca80445e` (pulled on the owner's "go ronde" of 2026-12-18, one commit of the decomp's side after `b34ee6931`: `9ca80445e`, its answer to the request M-160 item 2: the nine PAL regional files that did not compile with GCC for AArch64 (`emb_paste_editor`, `toolkit`, `font`, `font_b`, `font_d`, `load`, `memcard`, `sel_static_disp_b`, `sel_static_disp_c`, all `_regional.c`) now compile as one file with the GFZP01 flags, and `tools/portable/linkcheck.py` builds the whole-file fragments for PAL and JP); 11 files, 450 lines added and 4 removed, nine of them PAL fragments the port does not compile (it builds GFZE01 only), the other two a tool and its README, so the compiled sources are still those of `b34ee6931`. The decomp states 0 errors from its own whole-file compile of the nine and 0 differing objects per its `regcheck`, MWCC text unchanged per that check only; the port did not re-run it. Probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat, link analysis, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value): unchanged, and `docs/reports/{probe,probe_compat,link,abi}_9ca80445e.md` equal to the previous round's but for the title line; the NRO, the heapcheck NRO and `abi-check` build, and `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes. One Ryujinx run of the heapcheck NRO (the `auto_input` of the game directory, a story race): 156 s of wall-clock, frame 4,800 logged (`mode 9 submode 140`), 33 fps in the race, no `GP WAIT Timeout`, no `OSResetSystem`, no guest fault, no `decoder error`, no `failed its check`, four renderer stalls absorbed (slot waits up to 2,980 ms); the run ended at 156 s: Ryujinx's own log shows the window closing (`TerminationRequested`), the game logged no shutdown and no fault, and who closed the window is not known, so the run is shorter than the 7-minute limit. The GFZP01 experiment of the previous days (`--version` of `compile_game.py`, `link_game.py` and `game_archive.py`, `FZGX_VERSION` in the Makefile, `src/compat/pal_stubs.c`, request M-160) was set aside with `git stash` for this round and is not part of this commit. This round's NRO has not run on the console, which holds the NRO of `b170608`.
  - Decomp round of `23b315e8b` (pulled on the owner's "go ronde" of 2026-12-18, two commits of the decomp's side after `9ca80445e`, answers to the request M-160: `c3ec515cc` (`memcard_pal56w_regional.c`: a host-only `#undef lbl_1_bss_960` removed the `game_mode.h` macro for the rest of the file and unguarded self-referential defines let the raw label reach the object; now only `U game_mode_state` remains in it, `regcheck` 14 objects 0 differing) and `23b315e8b` (host-only, under `#ifndef __MWERKS__`: `fn_1_7B2E8_bounds` as a static copy of the USA body in `screen_effect_b_pal56w_regional.c`, whose PAL56w retail bytes no fragment verifies; `interview_rodata` defined in `lbl_17_rodata_0_pal54_0.c` with the PAL54 values, 0x328 bytes against the 0x324 of the header struct; aliases `lbl_3_data_6CE4` to `lbl_3_data_3D7C` and `lbl_3_data_789C` to `lbl_3_data_4308` in `data_3780_pal52_1.c` and `data_3780_pal52_25.c`)); the four files of the second commit and the one of the first are PAL fragments the port does not compile (it builds GFZE01 only), so the compiled sources are still those of `b34ee6931`: the 3,928 objects of `make compile-game` have the same md5 before and after the pull (checked with `md5sum` of every `.o`, 0 differing). Probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat, link analysis, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value): unchanged, and `docs/reports/{probe,probe_compat,link,abi}_23b315e8b.md` equal to the previous round's but for the title line; the NRO, the heapcheck NRO and `abi-check` build, and `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes. One Ryujinx run of the heapcheck NRO, made on the build of `c3ec515cc` (the first commit of this round, before the second was pulled; the compiled objects being identical, it stands for this round): the `auto_input` of the game directory, a story race, 426 s of wall-clock, frame 9,600 logged (`mode 9 submode 140`), no `GP WAIT Timeout`, no `OSResetSystem`, no guest fault, no `decoder error`, no `failed its check`, four renderer stalls absorbed (slot waits up to 3,335 ms), stopped by me at the 7-minute limit, so the run ends without `Shutdown complete`; the 190 statistics periods read from 0.7 to 60.1 fps, median 23.4 (the last one 18.3 fps), the cause of the low median was not looked into, and the machine was loaded by report copies and FINDINGS edits during part of the run. The ghost detectors, read in this story race: the ghost block was active (`ghost2:` `active 1`, GhostCalc id 43, story selector 0x2, race type 5, count 1, show time 1, time and lap timer 0) for the whole race; the block was not compared with the story race of an earlier build, so this is an observation, not a change. `make test` first failed on `test_vi` (a timing test: windows of a few milliseconds around 16.7 ms ticks) while the decomp session's Rust builds loaded this machine (load average near 60): it failed in 1 of 6 isolated runs and in both `make test` runs tried under that load (each stopped at 18 tests); the test and `vi.c` did not change in this round, and `make test` then passed in full (35 OK) with the load average near 11. The GFZP01 experiment of the previous days was set aside with `git stash` and is not part of this commit. This round's NRO has not run on the console, which holds the NRO of `b170608`.
  - Decomp round of `c6584438c` (pulled on the owner's "go ronde" of 2026-12-18, two commits of the decomp's side after `23b315e8b`, answers to the request M-160: `08927eea8` (`lbl_1_rodata_3278`: the five-entry `ScreenFxEntry` table of 0x50 bytes in `screen_effect_b_pal34_regional.c`, and a static 0xB4-byte object in `screen_effect_b_regional.c` under `!__MWERKS__ && VERSION_GFZP01`, with the five floats the code reads) and `c6584438c` (host-only definitions: the static texts `lbl_1_data_406C`, `40C8`, `4128`, `4144` and `4198` in `camera_c_regional.c`, byte-equal to the PAL assembly per the decomp, and the common symbols `lbl_1_bss_716C0`, `718B4`, `718B8` and `7730A` in `memcard_pal28_regional.c`)); four PAL fragments the port does not compile (it builds GFZE01 only), so the compiled sources are still those of `b34ee6931`: the 3,928 objects of `make compile-game` have the same md5 before and after the pull (0 differing). Probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat, link analysis, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value): unchanged, and `docs/reports/{probe,probe_compat,link,abi}_c6584438c.md` equal to the previous round's but for the title line; the NRO, the heapcheck NRO and `abi-check` build, and `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes. No Ryujinx run in this round: the objects being identical, the heapcheck run of the previous round (426 s, frame 9,600, no `GP WAIT Timeout`, no `OSResetSystem`, no guest fault) stands for it. This round's NRO has not run on the console, which holds the NRO of `b170608`. The GFZP01 experiment (request M-160) was set aside with `git stash` and is not part of this commit.
  - Decomp round of `dfc444cd2` (pulled on the owner's "go ronde" of 2026-12-19, two commits of the decomp's side after `c6584438c`, the answer to the port's question about the PAL disc file names for request M-160): `0d0d4e81e` (the five PAL fragments that still asked the disc for `fze.*` now say `fzp`: `face_pal40_regional.c` `"fzp."`, `print_pal56n/56w/58w_regional.c` `"fzp.%s.rel"`, `movie_pal64w_regional.c` `"fzp.movie_module.rel"`; the PAL retail images hold those strings and no `fze` form) and `dfc444cd2` (`tools/portable/palstrings.py`, a read-only check of the text cells of the PAL fragments against the PAL retail bytes, with its baseline of 2,953 findings in 54 files; no game source changed; the decomp says about 480 distinct literals of about 25 PAL fragments are still USA text or English stand-ins, a content the PAL gate does not see). Eight files of the decomp changed (the five PAL fragments, the tool, its baseline and its README), none of them compiled by the port (it builds GFZE01 only), so the compiled decomp sources are still those of `b34ee6931`. Probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat, link analysis, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value): unchanged, and `docs/reports/{probe,probe_compat,link,abi}_dfc444cd2.md` equal to the previous round's but for the title line; the NRO, the heapcheck NRO and `abi-check` build, and `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes. This round the objects were not compared before and after the pull (the stash that set the experiment aside made `make` rebuild 7,849 of them); the NRO's ELF was compared with the ELF of the deposited build `3a3a6d3` instead: `.text` and `.rodata` have the same sizes, `.data` is byte-equal, and 372 bytes of one 4 KiB page of `.text` and 3 bytes of `.rodata` differ, which is the one-line change of the launcher's `src/launcher/main.c` made since (`Cannot create %s` became `Cannot create %.*s`, commit `20079c3`). `make test` 35 OK, `make check` clean. No Ryujinx run in this round: no decomp source the port compiles changed, and the machine was loaded (load average 64 while the decomp session built), so the heapcheck run of `c3ec515cc` (426 s, frame 9,600, no `GP WAIT Timeout`, no `OSResetSystem`, no guest fault) stands. This round's NRO has not run on the console, which holds the NRO of `3a3a6d3`. The GFZP01 experiment (request M-160) was set aside with `git stash` and is not part of this commit; its stub file and its `fze` to `fzp` retry in `dvd.c` are still open decisions.
  - Decomp round of `8f532c4e3` (pulled on the owner's "go ronde" of 2026-12-19, two commits of the decomp's side after `dfc444cd2`, the second one answering request M-160): `bbc431487` (`palstrings.py` takes `-fsigned-char` and `-D__SWITCH__` from `portflags.json`, so the gate's `portflags` step passes) and `8f532c4e3` (the first PAL fragment placed at explicit PAL addresses: `configure.py` and `version_sweep.py` accept `pal_split` in `regional_fragments.json`, and `src/rel/main_rel/data/regional/lbl_1_data_46EB8_palonly.c` holds the 118 names of the PAL `main_rel` `.data` from 0x46EB8 to 0x47B80; on the host it defines the 97 names `lbl_1_data_46F58` to `47990` that `rod6FF0_pal61.c` refers to, which takes the decomp's PAL link analysis from 690 to 593 undefined names with no new row; 116 of the 118 objects are byte-equal to retail on AArch64, the other two, `lbl_1_data_47A5C` and `47B40`, are pointer tables of 104 and 112 bytes on LP64 where PAL has 60 and 64; the decomp measured PAL and USA at 16/16 and its gate passes, JP not verified, nothing run on a console). Seven files of the decomp changed (that fragment, `configure.py`, `version_sweep.py`, `palstrings.py`, `config/GFZE01/regional_fragments.json` and two region documents), none of them compiled by the port (it builds GFZE01 only), so the compiled decomp sources are still those of `b34ee6931`. Probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat, link analysis, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value): unchanged, and `docs/reports/{probe,probe_compat,link,abi}_8f532c4e3.md` equal to the previous round's but for the title line; the NRO, the heapcheck NRO and `abi-check` build, and `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes. The NRO's ELF against the one of the previous round (`7b6c1fe`): `.text` (4,562,256 bytes), `.rodata` (453,256) and `.data` (477,360) are byte-equal. `make test` 35 OK, `make check` clean. No Ryujinx run in this round: the code the port links is byte-equal to the one that ran, so the heapcheck run of `c3ec515cc` (426 s, frame 9,600, no `GP WAIT Timeout`, no `OSResetSystem`, no guest fault) stands. This round's NRO has not run on the console, which holds the NRO of `3a3a6d3`. The GFZP01 experiment (request M-160) was set aside with `git stash` and is not part of this commit.
  - GFZP01 experiment (request M-160, 2026-12-19; Ryujinx only, nothing run on a console): `make game-nro FZGX_VERSION=GFZP01 BUILD_DIR=<own dir> USA_GAME=<compile-game tree of a GFZE01 build>` compiles the decomp's PAL file set (`probe_build.py`, `compile_game.py`, `link_game.py` take `--version`), `game_archive.py` links the PAL objects whole and keeps the USA objects as a weak fallback in a second archive, and `src/compat/pal_stubs.c` / `pal_gx.c` stand in for what the decomp's PAL set does not define (about 430 zero-filled data objects, the sequencer time step and six message handlers, `fn_8003A7C4`, the PAL render modes). The default build is unchanged (`FZGX_VERSION ?= GFZE01`; `make -n` shows no new flag for it). On Ryujinx, with the PAL disc, the title reaches the memory card screen and draws it whole (frame, text, YES / NO, 0 GX decoder errors) when three things the decomp does not have yet are supplied in a scratch copy or a local file: the file-level `static` objects of `memcard.c` and `memcard_pal56w_regional.c` shared (33 names), the USA GX units compiled with `-DVERSION_GFZP01` and `GXInit.c` guarded, and the PAL `.rodata` bytes (read from the owner's PAL disc build into the gitignored `src/compat/pal_rodata_local.c`; without it `pal_stubs.c` gives weak zero objects, every float constant reads 0.0, and the screen shows a window corner at the centre and no text). Details and the list of what the decomp needs are in M-160 of `DECOMP_REQUESTS`. Nothing of the game's data or code is in the commit. Follow-up of 2026-12-19 on a scratch clone of the decomp at `c66bf3e4d` (GX library for PAL in C; the submodule stays at `a731bc4e0`): `compile_game.py` now also compiles, for a version other than GFZE01, the 16 USA `dol/gx/*.c` units the version has no C for, with the version's defines (they replace the hand-recompiled units of the experiment; `GXInit.c` compiles for PAL as it is), the decomp's `pal_split` fragments define 258 of the 400 data names and 21 of the 22 `.rodata` names the port had stubbed (`lbl_1_rodata_27B0` is the decomp's `lbl_1_rodata_2A98`: a linker `--defsym`), and `fn_8003A7C4` is in the decomp, so `src/compat/pal_gx.c` and the local `.rodata` file are gone and `pal_stubs.c` keeps 172 zero-filled data objects (30 of them the relocation targets of the pointer tables of `lbl_1_rodata_97A0_palonly.c`). With that head the PAL NRO links with no undefined symbol and, on Ryujinx, draws the memory card screen whole and centred (0 decoder errors) with the decomp's own `.rodata`, but its text is dark blue: the decomp's typed `.rodata` fragments hold some colour words as `f32` (their bytes reversed on the host) and some doubles as two words in the wrong order (reported in M-160). Not run on a console.
  - Decomp round of `e86c72736` (pulled in the round of 2026-12-19, three commits of the decomp's side after `8f532c4e3`, all answering request M-160): `3d4894ada` (31 more PAL-only `.data` runs as `pal_split` fragments and `tools/portable/pal2c.py`, which rebuilds the 32 fragments byte for byte), `c1c818e4a` (39 runs that start 4 mod 8, appended between `pal2c:begin`/`pal2c:end` markers to the fragment that ends where they start) and `e86c72736` (the 33 file-level `static` objects of `memcard.c` and `memcard_pal56w_regional.c`, `lbl_1_bss_716C0` to `7ABB8`, are `MEMCARD_SHARED`: `static` under MWCC, a common definition on the host, the PAL file's `MEMCARD_FWD` is `extern` on the host; the decomp measured 0 of 4,374 MWCC objects differing, PAL and USA 16/16, and its PAL link analysis 593 -> 337 undefined names with no new row). The first two touch PAL files the port does not compile in its default build; the third changes `memcard.c`, which it does: the NRO's ELF against the previous round's (`13506a0`) is `.text` 4,565,840 bytes (+3,584), `.rodata` 454,184 (+928), `.data` 477,360 (equal), `.bss` +288, which is the host objects no longer being `static`. Probe and compile 3,863 of 3,865 files, link analysis and abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) unchanged, `docs/reports/{probe,probe_compat,link,abi}_e86c72736.md` equal to the previous round's but for the title line; `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes. Ryujinx, heapcheck NRO (stamp `v0.1.0-rc1-8-g2afd71d-dirty, linked 2026-12-19T12:49Z`): the scripted run reached a race and frame 9,000 and beyond in 334 s, with no guest fault, no `GP WAIT Timeout`, no `OSResetSystem` and no decoder error, and the emulator was then closed from outside (the log stops with `TerminationRequested`, not a guest abort). `make test` 36 OK (one more than the previous round: the determinism test of the commit that came in during this round), `make check` clean. This round's NRO has not run on the console, which holds the NRO of `3a3a6d3`. The PAL experiment's stand-ins still list names the decomp now defines (254 of the 400 data names, the four memcard objects), to trim in a follow-up.
  - Decomp round of `a731bc4e0` (pulled in the round of 2026-12-19, one commit of the decomp's side after `e86c72736`, answering request M-160): `a731bc4e0` writes the 15 PAL-only `main_rel` `.rodata` units that start 0 mod 8 (`lbl_1_rodata_<address>_palonly.c`, 107 objects, placed with `pal_split`; `tools/portable/pal2c.py --new-ro`) as typed C: `f32`, `f64` and `u32` as host-native values, colour and text words as bytes in retail order, pointer tables with the retail relocation targets, mixed objects as `PalRo_<name>` structs. They define the 22 `.rodata` names the port's PAL stand-ins still held as zero bytes, and the PAL link analysis loses the 15 `lbl_1_rodata_*` undefined rows (0 new duplicate; 383 new MEDIUM latent rows, the relocation targets of pointer tables whose PAL data objects have no C); the decomp measured PAL and USA at 16/16 and 0 of 4,374 MWCC objects differing. Four files of the decomp changed outside the fragments (`config/GFZE01/regional_fragments.json`, `docs/NRO_REGIONS.md`, `tools/portable/README.md`, `pal2c.py`), and none of the sources the port compiles (it builds GFZE01 only), so the compiled decomp sources are the ones of the previous round. Probe and compile 3,863 of 3,865 files, link analysis and abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) unchanged, `docs/reports/{probe,probe_compat,link,abi}_a731bc4e0.md` equal to the previous round's but for the title line; `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes. The NRO's ELF against the one of the previous round differs (`.text` +2,880 bytes, `.rodata` +384, `.bss` +41,664), and the cause is the port's own commit `c744407` (online play, step 1: the deterministic mode) that came in between, not the decomp. No Ryujinx run in this round: nothing the port compiles from the decomp changed, so the heapcheck run of the previous round (`e86c72736`: frame 9,000 and beyond, no guest fault) stands for the decomp's side. `make test` 36 OK, `make check` clean. This round's NRO has not run on the console, which holds the NRO of `3a3a6d3`. The PAL experiment's stand-ins can now drop the 22 `.rodata` names, the 254 data names of the two previous batches and the four memcard objects (258 names with them), to do in a follow-up with a PAL link.
  - Decomp round of `c3485e8a0` (pulled in the round of 2026-12-19, three commits of the decomp's side after `a731bc4e0`, answering request M-160): `c66bf3e4d` (the GX library for PAL in C: `GXInit.c` compiles under `VERSION_GFZP01` with the PAL arms of the texture region callback, of the initialisation and of `__GXInitGX`, `GXBump.c` gets `__GXSetIndirectMask`, `GXPriv.h` the PAL z-scale and offset macros, and `GXTransform_pal57_r1.c` the PAL viewport tail `fn_8003A7C4`), `573edfcd3` (175 more PAL-only `.rodata` objects of the other modules as typed `pal_split` fragments, and the PAL title arms in `title.c` and `operation_c.c`: the title window is 600 x 350 on PAL where USA has 500 x 300) and `c3485e8a0` (the `.rodata` fragments' typing: colour words that read as tiny floats are bytes in retail order, 71 of them, a word pair the PAL text loads with `lfd` is an `f64`, structs holding a double are `pack(4)` with an MWCC-only `sizeof` check; this answers the port's findings of the previous round). The decomp measured PAL and USA at 16/16 and 0 of 4,374 MWCC objects differing. Six files outside the fragments changed in the sources the port compiles (`GXInit.c`, `GXBump.c`, `GXPriv.h`, `title.c`, `operation_c.c`, `GXTransform_pal57_r1.c`), the first two are USA files whose USA arms the decomp says are unchanged. Probe and compile 3,863 of 3,865 files, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) and the probe reports unchanged; the link analysis differs only by two line numbers in `GXInit.c` (`__GXVersion` 51 -> 77, `__cpReg` 45 -> 71); `docs/reports/{probe,probe_compat,link,abi}_c3485e8a0.md`; `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes. The NRO's ELF against the previous round's (`cb0c8b3`) cannot be compared for the decomp alone: the port's own online-play commits (`4a8f167`, `401edac`, and the change of `game_archive.py` that puts the game's data in a `.fzgx_gamedata` section, 451,488 bytes, `.data` 25,904) came in between; its `.text` is 4,570,192 bytes (+1,472) and `.rodata` 455,112 (+544). Ryujinx, heapcheck NRO (stamp `v0.1.0-rc1-17-g45d60f2-dirty, linked 2026-12-19T17:05Z`): 483 s, the scripted run reached a race and frame 19,800, no guest fault, no `GP WAIT Timeout`, no `OSResetSystem`, no decoder error; the emulator was stopped at the time limit. `make test` 37 OK (one more than the round before: `test_net_sum`, from the port's online-play commits), `make check` clean. This round's NRO has not run on the console, which holds the NRO of `3a3a6d3`.
  - Decomp round of `4e6283bd7` (pulled in the round of 2026-12-19, three commits of the decomp's side after `c3485e8a0`): `b1e114414` (the rest of the PAL title as PAL arms and host-only C in `title.c`, `operation_c.c` and `_prolog.c`: `fn_8_1400` is the PAL twin of the intro logo fade `fn_8_1394`, the PAL scene table's 13th record `sel50_60`, the per-language name prompt and tables; `fn_80008E30`, the 60 Hz to 50 Hz frame scaler, is defined for the host in `render_util_pal42_r1.c`), `6d0753e83` (the five `.rodata` runs that start 4 mod 8 and the title's PAL data as fragments) and `4e6283bd7` (M-161: `fn_1_7BB80` clears the three reserved words of its stored copy of a light object on the host, one fix for its four callers; the port's own request for the determinism of online play). The decomp measured PAL and USA at 16/16 and 0 of 4,374 MWCC objects differing for each. Four sources the port compiles changed (`light.c`, `title.c`, `operation_c.c`, `_prolog.c`); probe and compile 3,863 of 3,865 files, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) and the probe reports unchanged; the link analysis differs only by two line numbers in `title.c` (`lbl_1_bss_718C0` and `718E0`); `docs/reports/{probe,probe_compat,link,abi}_4e6283bd7.md`; `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes, `fn_1_7BB80` is 0x10c bytes. The NRO's ELF against the previous round's (`72b7735`, `.text` 4,570,192, `.rodata` 455,112, `.bss` 20,461,704) is `.text` 4,570,768 (+576), `.rodata` 455,272 (+160), `.bss` 20,461,992 (+288), mixed with the port's own online-play commits that came in between (`c069aef`, `e6f9809`: module registration zeroes the bss of modules not linked yet, the checksum reads pointers at every 4-byte step). Ryujinx, heapcheck NRO (stamp `v0.1.0-rc1-22-g67514f7-dirty, linked 2026-12-19T18:47Z`): 481 s, the scripted run reached a race and frame 24,600, no guest fault, no `GP WAIT Timeout`, no `OSResetSystem`, no decoder error; the emulator was stopped at the time limit. `make test` 37 OK, `make check` clean. This round's NRO has not run on the console, which holds the NRO of `3a3a6d3`. For the PAL experiment the decomp lists, as still undefined on the host, `fn_1_A721C`, `rgn_fn_1_A728C` and `lbl_1_bss_7031C` (PAL `main_rel`, no C yet), and asks the port to provide `OSGetEuRgb60Mode`.
  - Decomp round of `48de627c9` (pulled in the round of 2026-12-20, three commits of the decomp's side after `4e6283bd7`): `e8f310f2c` (tools for the PAL work: `hostbytes`, `lcdiff`, `palsym`, `paltwin`, `asmcheck`, `pal_ownership`, `pal_differs`, a lock on the background runner and on the gate, lint rule B1, and `arm_files` in the version manifest: the USA units whose `#ifdef VERSION_GFZP01` arms the PAL build must compile instead of taking the USA object, 19 for GFZP01 and none for GFZJ01), `f2d93f0ff` (the PAL data of `customize` and `main_rel` as typed `pal_split` fragments, 14 new PAL-only units) and `48de627c9` (PAL arms and host-only C in the AX, sasnd, avsystem, reverb, memcard, prog, title, option and winning sources, and M-162: the archive handle table is its own host object, `fzgx_archive_handles[12]`, that the three views of `archive.c` use). The decomp measured PAL and USA at 16/16 and 0 of 4,374 MWCC objects differing for each. Sources the port compiles that changed in the decomp's diff: `avsystem.c`, `AXVPB_r3.c`, `archive.c`, `memcard.c`, `prog.c`, `operation_c.c`, `title.c`; probe and compile 3,863 of 3,865 files, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value), the probe, probe_compat and link reports unchanged, the abi report differs only by eight line numbers (`archive.c`, `title.c`, `operation_c.c`); `docs/reports/{probe,probe_compat,link,abi}_48de627c9.md`; `fn_1_A0978` (0x11c bytes) and `fn_1_A3A1C` (0x1dc bytes) keep their sizes, `fn_1_7BB80` is 0x10c bytes. The NRO's ELF against the previous round's (`d597c45`, `.text` 4,570,768, `.rodata` 455,272, `.bss` 20,461,992) is `.text` 4,571,280 (+512), `.rodata` 455,368 (+96), `.bss` 20,462,184 (+192), `.data` and `.fzgx_gamedata` unchanged, mixed with the port's own commit `746e001` (`game_run.c`: the program image is mapped whole after the arena, so static data has the same GX address at every load address). Ryujinx, heapcheck NRO (stamp `v0.1.0-rc1-29-g2b8ed2f-dirty, linked 2026-12-20T02:04Z`): 482 s, the scripted run opened `st05` at 11 s and the race `st45` at 63 s and reached frame 18,600, no guest fault, no `GP WAIT Timeout`, no `OSResetSystem`, no decoder error; the emulator was stopped at the time limit. The online-play session ran the same decomp head on its own build (stamp `g2b8ed2f-dirty`) for 480 s: `st45` loaded at 75 s, frame 13,500, no guest fault, no `GP WAIT Timeout`, and `fzgx_archive_handles` is 0xc0 bytes in both ELFs. `make test` 37 OK, `make check` clean. This round's NRO has not run on the console, which holds the NRO of `3a3a6d3`. For the PAL experiment the port still has to compile the `arm_files` units for PAL (not done: the PAL build still takes their USA objects) and to provide `OSSetEuRgb60Mode`; the decomp warns that defining `fn_8006A3A4` brings the sasnd fragments into the PAL link (46 rows MEDIUM to HIGH, 6 undefined: `fn_8006331C`, `fn_8005C7C0`, `fn_800643F4`), not measured here.
  - Decomp round of `4a92599a1` (pulled in the second round of 2026-12-20, three commits of the decomp's side after `48de627c9`): `52529ae38` (round 8, data: `lbl_15_rodata_A4` as colour bytes, a pointer to `lbl_1_data_4203C` instead of the USA-only `lbl_1_data_42078`), `18ee3c911` (round 8: host-only PAL arms, `#if defined(VERSION_GFZP01) && !defined(__MWERKS__)` with the USA text unchanged in the `#else`, for about 60 of the 97 USA functions whose PAL code differs, in `main_rel`, `option`, `sel`, `winning`, `customize`, `profile`, `story`, `replay` and in the DOL: GX display-list WPAR waits, MSL `ftell`/`_fseek` newlines, disc-error messages in five languages; `gccone.sh --whole` compiles a `*_regional.c` as one unit like the port) and `4a92599a1` (round 9, tools and docs only: `pal_differs.json` version 2 with the classes `equivalent` and `equivalent_initial`, `paltwin.py` reads the DOL). The decomp measured PAL and USA at 16/16 and 0 of 4,374 MWCC objects differing for each. 27 sources the port compiles changed in the decomp's diff, all through PAL-only arms: probe and compile 3,863 of 3,865 files, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value), the probe, probe_compat and link reports unchanged, the abi report differs only by line numbers (39 rows); `docs/reports/{probe,probe_compat,link,abi}_4a92599a1.md`; `fn_1_A0978` (0x11c bytes), `fn_1_A3A1C` (0x1dc bytes) and `fn_1_7BB80` (0x10c bytes) keep their sizes. The NRO's ELF against the previous round's NRO (`c18ce7a`) has `.text`, `.rodata`, `.data` and `.fzgx_gamedata` byte for byte identical (`.text` 4,571,280, `.rodata` 455,368, `.bss` 20,462,184): the USA game did not change. Ryujinx, heapcheck NRO (stamp `v0.1.0-rc1-30-gc18ce7a-dirty, linked 2026-12-20T19:36Z`): 481 s, the scripted run opened `st05` at 16 s and the race `st45` at 79 s and reached frame 12,300, no guest fault, no `GP WAIT Timeout`, no `OSResetSystem`, no decoder error; the emulator was stopped at the time limit. `make test` 37 OK, `make check` clean. The NRO of `c18ce7a` was deposited on the console on 2026-12-20 (md5 read back equal); no log from it yet. For the PAL experiment the decomp asks the port for the symbols it leaves undefined on the host: `OSGetEuRgb60Mode`, `OSSetEuRgb60Mode`, `OSGetLanguage` and the PAL-only `main_rel` functions `fn_1_4FF78` and `fn_1_50008`, and to compile the `arm_files` units itself; it holds back on purpose the PAL console-language read in `_prolog` and `OSResetSystem` (a low-memory write, the owner's decision). Table after round 9: `differs` 240, `equivalent` 43, `equivalent_initial` 31; 30 USA functions without an arm, 28 once the two `equivalent_initial` ones are set aside.
  - Decomp round of `1e7d3acd8` (pulled in the third round of 2026-12-20, one commit of the decomp's side after `4a92599a1`): round 10 of M-160, which worked the decomp's own pendings (no entry after M-162 in `DECOMP_REQUESTS`): `pal_differs.json` version 3 (reviewed verdicts, orphan twins paired by opcode similarity, arm detection), host-only PAL arms for the option functions `fn_4_1444` and `fn_4_2394` (`_prolog_b.c`), `toolkit_b.c` and host bodies of `fn_1_4FF78` and `fn_1_50008` (`sprite_pal56w_regional.c`), `rgn_lbl_16_bss_21C` in `profile.c` becomes `FontDrawPacket[2000]` (the byte array it replaces overflowed), and two audits. The decomp measured PAL and USA at 16/16 and 0 of 4,374 MWCC objects differing for each. Three sources the port compiles changed in the decomp's diff (`toolkit_b.c`, `_prolog_b.c`, `profile.c`), through PAL-only arms: probe and compile 3,863 of 3,865 files, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value), the four reports unchanged line for line; `docs/reports/{probe,probe_compat,link,abi}_1e7d3acd8.md`; `fn_1_A0978` (0x11c bytes), `fn_1_A3A1C` (0x1dc bytes) and `fn_1_7BB80` (0x10c bytes) keep their sizes. The NRO's ELF has `.text`, `.rodata`, `.data` and `.fzgx_gamedata` byte for byte identical to the NRO of `9dd5c0a` (`.text` 4,571,280, `.rodata` 455,368, `.bss` 20,462,184), which is also identical to the NRO of `c18ce7a`: the USA game is the program that ran on Ryujinx in the two previous rounds, so no Ryujinx run was made this round. `make test` 37 OK, `make check` clean. This round's NRO has not run on the console, which holds the NRO of `c18ce7a` (deposited 2026-12-20, no log yet). For the PAL experiment the decomp's manifest now lists 43 `arm_files`, not 19 (`_prolog_b.c` and `profile.c` reach PAL only if the port compiles them with the GFZP01 defines, as the sasnd units that define `fn_8006331C`, `fn_8005C7C0` and `fn_800643F4` do), and the port still has to provide `OSSetEuRgb60Mode`. A note from the decomp for later: `__CARDAccess` and `CARDReadAsync` are equivalent by value only while `__CARDPermMask` (`lbl_801A99CA`, 0x1C) stays read-only. The decomp also reported `fn_1_2D524` in `game.c` (a table indexed by `unk_EB`, into which 0xFF is stored) as a possible out-of-bounds read, and withdrew it in round 11: that branch runs only when `unk_EB` is not 0xFF.
  - Decomp round of `e774068e2` (pulled in the fourth round of 2026-12-20, one commit of the decomp's side after `1e7d3acd8`): round 11 of M-160: the 32 orphan-twin rows of round 10 were read, 18 now have host-only PAL arms (option `name_entry`, customize `editor_b`, `emblem` and `emb_memcard_b`, movie `fn_5_2E00`, five in `profile`, DOL `CARDStatEx` `fn_800322D0`, `main_rel` `font` `fn_1_4DE14` and `memcard` `fn_1_AF1BC`, `fn_1_B630C` and the `MC_LINE` words), 9 need no arm and 5 are held; `docs/pal_differs.json` says `differs_without_arm` 19, all held with a reason, none untriaged. Four `idxdomain` findings were triaged harmless (the `fn_1_2D524` one withdrawn), and a new audit `stridemix` (class 61, M-162: one object walked with two element sizes) has one open row, `_ctors` in `__ppc_eabi_init.c` (a u32 table walked as `u32 (*)(void)`, 4 bytes on retail, 8 on the host). The decomp measured PAL and USA at 16/16 and 0 of 4,374 MWCC objects differing for each. Nine sources the port compiles changed in the decomp's diff (`CARDStatEx.c`, `editor_b.c`, `emb_memcard_b.c`, `emblem.c`, `font.c`, `memcard.c`, `movie.c`, `name_entry.c`, `profile.c`), through PAL-only arms: probe and compile 3,863 of 3,865 files, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value), the probe, probe_compat and link reports unchanged, the abi report by line numbers only (19 rows); `docs/reports/{probe,probe_compat,link,abi}_e774068e2.md`; `fn_1_A0978` (0x11c bytes), `fn_1_A3A1C` (0x1dc bytes) and `fn_1_7BB80` (0x10c bytes) keep their sizes. The NRO's ELF has `.text`, `.rodata`, `.data` and `.fzgx_gamedata` byte for byte identical to the NRO of `958e290` (`.text` 4,571,280, `.rodata` 455,368, `.bss` 20,462,184), so no Ryujinx run was made this round either: the USA game is the program that ran on Ryujinx in the round of `4a92599a1`. `make test` 37 OK, `make check` clean. This round's NRO has not run on the console, which holds the NRO of `c18ce7a` (no log yet). Answer to the decomp's question on `_ctors`: the port does not define `_ctors` and its USA link does not contain `__ppc_eabi_init.c` (no `_ctors`, `__init_cpp` or `__ppc_eabi_init` symbol in the ELF; the link report lists `_ctors` as retail data with no C unit), so that row closes by the file not being linked. For the PAL experiment, the 18 new arms live in `arm_files` units or selected PAL units, so they reach PAL only if the port compiles `arm_files` with the GFZP01 defines. A PAL host defect the decomp reports: `movie_pal64w_regional.c` keeps its own statics (`sBackground`, `sLogo`, `sCmdIndex`, ...) and leaves its `fn_5_1404` and `fn_5_2E00` blocks empty, so on the PAL host those two functions come from `movie.c` and read its zeroed statics instead of the ones the fragment writes; the PAL movie display is wrong until the state is shared.
  - Decomp round of `55c51fd49` (pulled in the round of 2026-12-21, one commit of the decomp's side after `e774068e2`): round 12 of M-160: host-only C for the six PAL text helpers of `font.c` (`fn_1_4A140`, `fn_1_4B14C`, `fn_1_4E3D0`, `fn_1_4E408`, `fn_1_4E440`, `fn_1_4E478`) and PAL arms for `fn_1_4A0D8` and `fn_1_4B1D4`; memory card `fn_1_AD264`, the callback `fn_1_AB4F4` (PAL `fn_1_ABFD0`) and `fn_1_AAEB0`; the PAL movie state is now defined once, in `movie.c` (56 objects through the macro `MOVIE_SHARED`, plus `sRefresh50` for the 50.00 / 59.94 line of `fn_5_1404`) and declared `extern` by the `movie_pal47` and `movie_pal64w` fragments; option arms (`fn_4_A78C`, `fn_4_A82C`, `fn_4_D1A8`, `fn_4_4DF8`) and 54 PAL language tables holding the real German, French, Spanish and Italian text (984 slots equal to the dtk object); customize arms (`fn_3_18960`, `fn_3_1C278`, `fn_3_1C8D0`) and the PAL-only `fn_3_1C364` and `fn_1_136E04`; AXOut arms (`fn_80021930`, `fn_80021AB8`, `fn_80021C7C`) with the PAL buffer objects. `docs/pal_differs.json` is tool version 4: `differs_without_arm` 9, all held with a reason, none untriaged (19 after round 11). A new audit, `splitcopy` (class 62), leaves four untriaged pairs of C twins that depend on how a port links: `VI_pal42_r1` to `r4` (each fragment keeps its own statics) and `memcard_pal56w_regional.c` with `memcard.c`. The decomp measured PAL and USA at 16/16 and 0 of 4,374 MWCC objects differing for each. Eight sources the port compiles changed in the decomp's diff (`dol/ax/AXOut.c`, `rel/customize/toolkit.c`, `toolkit_b.c`, `rel/main_rel/font.c`, `memcard.c`, `rel/movie/movie.c`, `rel/option/_prolog_b.c`, `name_entry.c`), through PAL-only arms: probe and compile 3,863 of 3,865 files, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value); the link report unchanged; the probe and probe_compat reports differ by one row, `asm_block` 1,917 occurrences in 41 files becoming 1,918 in 42 (not traced to a file this round); the abi report by line numbers only; `docs/reports/{probe,probe_compat,link,abi}_55c51fd49.md`; `fn_1_A0978` (0x11c bytes), `fn_1_A3A1C` (0x1dc bytes) and `fn_1_7BB80` (0x10c bytes) keep their sizes. The NRO's ELF has `.text`, `.rodata`, `.data` and `.fzgx_gamedata` byte for byte identical to the NRO of `08a22ca` (`.text` 4,571,280, `.rodata` 455,368, `.bss` 20,462,184), so no Ryujinx run was made this round either: the USA game is the program that ran on Ryujinx in the round of `4a92599a1`. `make test` 37 OK, `make check` clean. This round's NRO has not run on the console, which holds the NRO of `c18ce7a` (no log yet). For the PAL experiment nothing is done on the port's side: the port does not compile `arm_files` with the GFZP01 defines, defines none of the new host symbols (the 56 movie objects, `lbl_80162F00`, `lbl_801A9FD4`, `lbl_801AA000`) and did not define `OSSetEuRgb60Mode` (`OSGetEuRgb60Mode` was already a stand-in in `pal_stubs.c`: this bullet first said the port provided neither); which `VI_pal42_r*` fragments a PAL link takes is not measured. The decomp also notes that PAL `fn_1_ABFD0` loops on `CARDGetSerialNo` while it returns -1, so a CARD layer that returns -1 forever would spin there.
  - Decomp round of `fdc843ae4` (pulled in the second round of 2026-12-21, one commit of the decomp's side after `55c51fd49`): round 13 of M-160, tools and host-only C: `asmcheck.py` now runs the frame helpers (`_savegpr`, `_restgpr`, `_savefpr`, `_restfpr`), the paired-single frame saves and the DOL; `paltwin.py` compares a load through a pool base by the bytes it reads, and `pal_differs.py` is tool version 5 (identical rows judged by value too); four customize functions (`fn_3_12D4`, `fn_3_5500`, `fn_3_8A90`, `fn_3_A12C`) turn out to read PAL constants or structure offsets that the USA text does not, and have no arm yet; `fn_1_4F734` is held (sprite packet capacity 0x600 in PAL, 0x400 in USA). The four split-copy pairs of round 12 are closed on the PAL host: `PreCB`, `PostCB`, `CurrTiming` and `CurrTvMode` of the `VI_pal42_r1` to `r4` fragments are `common` objects, so they merge into one whichever subset of the four a PAL link takes, and `lbl_1_data_3C1E4` is a weak object (= 100) in both `memcard.c` and `memcard_pal56w_regional.c`; the port defines none of those five names, and must not define another global with one of the four `common` names and another size, since a `common` symbol merges with it without a message. The decomp measured PAL and USA at 16/16 and 0 of 4,374 MWCC objects differing for each. One source the port compiles changed in the decomp's diff (`rel/main_rel/memcard.c`, the weak definition): probe and compile 3,863 of 3,865 files, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value), the probe, probe_compat, link and abi reports unchanged apart from their header line; `docs/reports/{probe,probe_compat,link,abi}_fdc843ae4.md`; `fn_1_A0978` (0x11c bytes), `fn_1_A3A1C` (0x1dc bytes) and `fn_1_7BB80` (0x10c bytes) keep their sizes. The NRO's ELF has `.text`, `.rodata`, `.data` and `.fzgx_gamedata` byte for byte identical to the NRO of `15a041a` (`.text` 4,571,280, `.rodata` 455,368, `.bss` 20,462,184), so no Ryujinx run was made this round either: the USA game is the program that ran on Ryujinx in the round of `4a92599a1`. `make test` 37 OK, `make check` clean. This round's NRO has not run on the console, which holds the NRO of `c18ce7a` (no log yet). For the PAL experiment nothing is done on the port's side: `arm_files` are not compiled with the GFZP01 defines, `OSSetEuRgb60Mode` is not provided (`OSGetEuRgb60Mode` was already a stand-in; corrected on 2026-12-21), and which `VI_pal42_r*` fragments a PAL link takes is not measured (it no longer changes the result for those four objects).
  - Port side of the PAL experiment (2026-12-21, after the round of `fdc843ae4`; Ryujinx only, nothing run on a console, and the PAL NRO linked here has not run on Ryujinx either): (1) `probe_build.py` `version_sources` now also returns the manifest's `arm_files` (48 at `fdc843ae4`, not the 43 an earlier bullet counted: USA units with `VERSION_GFZP01` arms that are not built for PAL), marked `arm` in `compile_game.json`; all 48 compile with the PAL defines, the PAL compile is 3,709 of 3,711 files (3,698 from the manifest plus 13 USA `dol/gx` units compiled with the PAL defines) and its two failures, `dol/av/mmu.c` (inline asm) and `dol/data/lbl_80095EC0.c` (a missing `.inc`), fail the same way on USA; `tests/test_pal_arm_files.py` (8 tests, 4 failed first). (2) `game_archive.py`: an arm file ranks after every other file of the version when no unit lists a symbol; a failed arm file gets no USA fallback (a silent USA-layout fallback had broken GX on Ryujinx); the linker-script patterns matched `libfzgx_game.a:` only, so the writable data and bss of the USA fallback archive `libfzgx_game_usa.a` fell outside `fzgx_gamedata_*`, `fzgx_gamebss_*` and the per-module REL ranges (outside the determinism hash and the REL restore): they now match both archives, and on the map of the PAL link 562,350 bytes of USA data sit inside the ranges and 8 outside (`.data.rel.ro` of `gx.o`, relro by construction); `tests/test_game_archive.py` (15 tests, two failed first). (3) `pal_stubs.c`: of its 186 stubs, 114 were names that PAL objects already define strongly or as common symbols, and each one made `link_game.py` flag a `port_clash` that made `game_archive.py` drop the whole PAL source, 36 sources in all (`rel/movie/movie.c` with its 7 state stubs, the real `sasnd_core_pal42_r4.c` and `sasnd_voice_pal42_r4.c`, 24 customize data fragments, 4 `main_rel` fragments): the stubs cancelled the decomp's own work. 122 stubs are removed (the 114 and 8 nothing references), 64 zero-filled data stubs stay, and four AX functions (`fn_8002424C`, `fn_800278AC`, `fn_80027918`, `fn_80027964`) are added for names that `AXVPB_r3.c`, `reverb_hi.c` and `delay_pal36_r2.c` define and the port owns; `--defsym lbl_1_bss_960` is removed, `--defsym lbl_1_rodata_27B0=lbl_1_rodata_2A98` stays (`font_b_regional.c:1511` names the USA label). (4) `OSGetEuRgb60Mode` and `OSSetEuRgb60Mode` are a stored flag in `os_core.c` (the launcher sets its boot value), `PPCMfwpar` returns 0 in `os_sdk.c` (the PAL GX code spins on it), and `OSGetLanguage` is referenced by no PAL object; `test_eurgb60` and `test_write_gather` failed to link first. (5) The CARD layer's `BUSY` guard (see the CARD API section). Result: the PAL link succeeds with no undefined symbol (NRO 35,967,254 bytes, stamp of `466dfbc-dirty`, `GFZP01` in its strings); which `VI_pal42_r*` fragments it takes is answered: the census modelled all four as dropped by the clash with `platform/vi/vi.c`, and the linked ELF has none of their symbols (`PreCB`, `CurrTiming`), so none reaches the link and the decomp's common-symbol merge is not exercised here. The USA fallback still supplies 134 objects and 299 symbols (36 functions from `OSAlarm.c`, `trk/targimpl.c`, eight `main_rel` units and `title/data/lbl_8_data_8420.c`). The port sources changed, so the USA game is no longer byte for byte the one of `466dfbc` (`.text` 4,571,280 to 4,570,000 bytes, `.bss` 20,462,184 to 20,462,216, the four sections differ): `make test` 37 OK, `make check` clean, one Ryujinx run of the heapcheck NRO (480 s, last frame logged 15,900 in a race, no guest fault, no `GP WAIT Timeout`, no `OSResetSystem`, no `decoder error`, no `failed its check`, config restored). Open: the PAL title forces the EuRgb60 flag to 0 for its 50 Hz screen while the port's VI stays at 60 Hz when the launcher chose 60 Hz (the 528-line table under 60 Hz pacing, not measured); the PAL NRO has not run on Ryujinx.
  - Decomp round of `a945a2e00` (pulled in the third round of 2026-12-21, two commits of the decomp's side after `fdc843ae4`: `03af40b0b`, round 14 of M-160, and `a945a2e00`, round 15): host-only C and tools; the decomp measured the 4,374 MWCC objects and the 16 + 16 hashes unchanged at both heads. Round 14: PAL arms for the movie, the sprite packet buffer (0x600 in PAL, `fn_1_4F734` group), the chapter titles, the memory-card text (the 113 x 6 table) and the customize pendings, a PAL font helper `fn_1_4E4C8`, PAL build strings in `OSInit`; one fix for every version: `fn_1_C24A4_string` indexed a table of 8-byte pointers with a byte offset of 4-byte pointers, so the USA program changes too. Round 15: the PAL text of title, sel, name entry (the erase dialog YES / NO tables of `fn_10_261E4`, which showed USA English for the four other languages), winning, interview and customize on the host, the 19 arms of `fn_1_BC310`, the 21 address bits of `GXTexture_pal57` `fn_80036058`, `font_b_regional.c` naming `lbl_1_rodata_2A98` instead of the USA labels, `winning_pal34s_regional.c` as the single definer of seven `lbl_15_data` names (the port defines none of them), and two new tools: `pal_differs.py` tool version 7, which writes `docs/pal_fallback_units.json` (226 units, 889 symbols, each with class, reason and host role), and `usalabel_audit.py` (261 uses of USA address names in 74 PAL host files, not triaged yet). USA, measured: probe and compile 3,863 of 3,865 files, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value, the same rows with other line numbers), probe and probe_compat differ from `fdc843ae4` by one row (`declspec_section` 13,771 to 13,791 declarations, 3,441 files), the link report counts 264 symbols defined by the port's own objects in 58 decomp sources (263 before; the added name is not identified); `docs/reports/{probe,probe_compat,link,abi}_a945a2e00.md`; `fn_1_A0978` (0x11c bytes), `fn_1_A3A1C` (0x1dc bytes) and `fn_1_7BB80` (0x10c bytes) keep their sizes. The ELF of the NRO has the same section sizes as the NRO of `14de51b` (`.text` 4,570,000, `.rodata` 455,368, `.bss` 20,462,216); `.rodata` and `.data` are byte for byte identical, `.text` and `.fzgx_gamedata` differ in content (`.text` md5 prefix `0aa96c3da215`, `.fzgx_gamedata` `09b67f5d39ae`), so compiled sources changed and one Ryujinx run was made with the heapcheck NRO (stamp `v0.1.0-rc1-36-g14de51b-dirty`, linked 2026-12-21T15:02Z): 484 s, the game reached frame 24,900 in a race (mode 9, submode 140) with no fault marker in the emulator's log and none in the game's log (the only lines the marker search finds name the `crashmdl` files, as in earlier runs), and the config file's md5 was restored. PAL, measured on this head with the port's changes of `14de51b` and without the `--defsym lbl_1_rodata_27B0`, which is removed from the Makefile: the PAL link succeeds with no undefined symbol (ELF 15,237,640 bytes, NRO 35,914,006 bytes, `GFZP01` in its strings, stamp `v0.1.0-rc1-36-g14de51b-dirty`; `.text` 4,589,584, `.rodata` 540,744, `.fzgx_gamedata` 429,632, `.data` 25,904, `.bss` 20,688,520); the ELF has `lbl_1_rodata_2A98` and no `lbl_1_rodata_27B0`, no `PreCB` and no `CurrTiming`. 3,709 of 3,711 PAL sources compile (48 `arm_files`; the two failures, `dol/av/mmu.c` and `dol/data/lbl_80095EC0.c`, fail the same way on USA); the PAL archive has 3,601 members and the link pulls 122 members of the USA fallback archive (134 at `fdc843ae4`). Of the 58 code names those members define that `pal_fallback_units.json` lists, 36 have the host role `weak_usa_fallback` (35) or `foreign_only` (1): 31 identical, `OSInitAlarm` and `fn_8008C124` held, `fn_1_FA1D8` reviewed, `fn_1_53830` equivalent, and `fn_1_51564` (`differs_without_arm`: `sth r3,-32676(r9)` against `sth r3,12380(r9)`); the 122 members define 2,742 global names and the file lists 336 of them. The PAL NRO has not run on Ryujinx or on a console.
  - Decomp round of `3443539d8` (pulled in the fourth round of 2026-12-21, three commits of the decomp's side after `a945a2e00`): host-only C and tools; the decomp measured the 4,374 MWCC objects and the 16 + 16 hashes unchanged. `47d0dcea`: the PAL text of the dead MWCC filler of `sel_static_disp_b_pal56w_regional.c` on the host (20 stand-in cells). `f86b7f99f` and `3443539d8` close M-163, the console crash of `fn_1_7AA50` (`screen_effect_b.c`, and its PAL twin `screen_effect_b_pal56w_regional.c`, the only PAL file that defines it): under `#ifndef __MWERKS__` the function returns at the top when one of its five curves has `count == 0`, instead of indexing `keys[count - 1]` with an unsigned 0xFFFFFFFF; the MWCC text is unchanged, and the decomp checked it with a native x86-64 harness (the old text segfaults, the new one returns with the state untouched); the decomp also corrected the reason of two `idxunder` triage entries ("`keys[0]` is read just before" did not prove a key exists) and says the 12 entries that argue "at least N keys" are invariants of data, not proven for a damaged or missing file. USA, measured: probe and compile 3,863 of 3,865 files, abi-check 881 (same rows, other line numbers), the probe, probe_compat and link reports identical to `a945a2e00` apart from their header line; `docs/reports/{probe,probe_compat,link,abi}_3443539d8.md`; `fn_1_A0978` (0x11c bytes), `fn_1_A3A1C` (0x1dc bytes) and `fn_1_7BB80` (0x10c bytes) keep their sizes, `fn_1_7AA50` is 0x234 bytes. Only one compiled USA source changed (`screen_effect_b.c`): the link of that tree had `.text` 4,570,064 (64 bytes more than the NRO of `96c52d0`), `.rodata` and `.bss` unchanged. The tree also holds the merge `f636edb` of the online-determinism branch (the log names the port's threads and dates the state dump), so the final link of this round has `.text` 4,571,024, `.rodata` 455,560, `.data` 25,904 and `.bss` 20,462,216. One Ryujinx run with the heapcheck NRO linked before that merge (stamp `v0.1.0-rc1-37-g96c52d0-dirty`, linked 2026-12-21T16:38Z): the game reached frame 6,900 in a race (mode 9, submode 140) with no fault marker in either log and the config file's md5 restored; Ryujinx ended at 232 s of a 480 s limit because the owner closed its window (confirmed by the owner through the online session), so the run proves boot and a race only, and whether it went through `fn_1_7AA50` with an empty curve is not known. M-163 is fixed in the decomp and checked on the console with the NRO of this round (`v0.1.0-rc1-40-gccadb0d`): the story stages that crashed with `96c52d0` (`no 'livecam_44.bin'` twice, then `fn_1_7AA50`) go on to the race, the log reaches frame 10,800 and ends with `Shutdown complete`; it does not say whether the guard was taken. `make test` 37 OK, `make check` clean. PAL, measured on this head: the link succeeds with no undefined symbol (ELF and NRO sizes as at `a945a2e00`, NRO 35,914,006 bytes; `.text` 4,589,648, 64 bytes more than at `a945a2e00`, the guard of the PAL twin), 3,709 of 3,711 sources compile (48 `arm_files`), the link pulls 122 USA-fallback members. The PAL NRO of `a945a2e00` ran once on Ryujinx (GFZP01 disc, 28 s of emulated time): boot, the title files, mode 10 with submodes 158 and 165, 60 fps, one draw of 6 vertices per image; Ryujinx ended with a termination request and no fault marker, and the cause is not established. Not run on a console.
  - Decomp round of `919588c0a` (pulled in the fifth round of 2026-12-21, round 16 of M-160 with M-164 and M-165, one commit of the decomp's side after `3443539d8`): host-only C and tools; the decomp measured the 4,374 MWCC objects and the 16 + 16 hashes unchanged. M-164: PAL's submode table `lbl_1_data_7C0` has 201 entries (USA 200: `SMD_OPTION_LANGUAGE` inserted at 80, `SMD_OPTION_DMY1` removed, `SMD_TITLE_SEL50_60` inserted at 165), defined by the new fragment `lbl_1_data_820_palonly.c`; the host submode numbers of PAL sources are fixed and the PAL Language scene is host C (`option/_prolog_b.c`). M-165: `GXSetCPUFifo` and `GXSetGPFifo` store and read the FIFO pointers through `FZGX_GX_ADDRESS` outside MWCC. M-163: `fn_1_7AA50` logs once `curve with no key (counts ..., first empty i), effect state not updated` when its guard is taken (the decomp reads the five curves as `ColiAnim.tracks[0..4]` of the stage collision file, probably unrelated to the missing `livecam_43` / `44` files). The residue of 1,277 names the port measured came from the query "no defs row": the decomp compiled all 3,174 main, main_rel and profile manifest files and finds 419 of the 522 names of 15 objects defined by a PAL file (the PAL definition has to win over the weak USA member), 25 code names only the member defines (all with rows), 66 data names and 12 host-only; `pal_fallback_units.json` is regenerated (223 units, 884 symbols); the real cases of USA bytes under a PAL name are `lbl_1_data_41BC0`, `41E78`, `1BCAC` and five names of `spline_e` (not rebuilt on the decomp's side). The decomp commit `fdd1b514c` (M-166, `ord_tbl.c` `fn_1_548AC` zeroes what it hands out on the host) came after this round and is not pulled. USA, measured: probe and compile 3,863 of 3,865 files, abi-check 881 (same rows, other line numbers), the link report identical to `3443539d8`, probe and probe_compat differ by one row (`mwcc_intrinsic` 779 to 781, 117 files); `docs/reports/{probe,probe_compat,link,abi}_919588c0a.md`; `fn_1_A0978` (0x11c bytes), `fn_1_A3A1C` (0x1dc bytes) and `fn_1_7BB80` (0x10c bytes) keep their sizes, `fn_1_7AA50` is 0x304 bytes (0x234 before the log line). The link of this tree (which also holds the port commits of the online-determinism branch merged since `ccadb0d`, so the figures are not the decomp's alone) has `.text` 4,574,032, `.rodata` 456,296, `.data` 27,376, `.bss` 20,464,616 and `.fzgx_gamedata` 451,488 (4,571,024, 455,560, 25,904, 20,462,216 and 451,488 at `ccadb0d`). One Ryujinx run with the heapcheck NRO (stamp `v0.1.0-rc1-64-g7b96551-dirty`, linked 2026-12-21T19:27Z): the game reached frame 3,900 in a race (mode 9, submode 140) with no fault marker in either log and the config file's md5 restored; Ryujinx ended at 166 s of a 480 s limit with no fault, and the cause is not established; the `fn_1_7AA50` guard line did not appear in that log. `make test` 37 OK, `make check` clean. PAL, measured on this head: the link succeeds with no undefined symbol (NRO 35,926,294 bytes; `.text` 4,595,280, `.rodata` 542,440, `.fzgx_gamedata` 429,712, `.data` 27,376, `.bss` 20,688,840), 3,712 of 3,714 sources compile (49 `arm_files`; the same two failures as USA), the link pulls 118 USA-fallback members (122 before) and `lbl_1_data_7C0` is the PAL object of 201 entries (0x2bf8 bytes, 56 bytes an entry). One Ryujinx run of the PAL NRO (stamp `v0.1.0-rc1-64-g7b96551-dirty`, linked 2026-12-21T19:35Z): mode 10, submode 158 at about 16 s, one draw of 6 vertices per image until the guest jumps to 0x4F444E45544E494E (the text `NINTENDO`) at about 23 s, `Invalid memory access` in Ryujinx, config and cards restored by md5. Cause (M-167, from the link map and the code, not isolated by a test): the PAL link takes `lbl_8_data_318` from `title_pal46_regional.c`, which has the USA 12 records, while the `sel50_60` scene reads a thirteenth. Not run on a console.
  - Decomp round of `22d7b12f8` (pulled in the sixth round of 2026-12-21, one commit of the decomp's side after `fdd1b514c`, the round of the online-determinism session): M-167, the PAL title scene table `lbl_8_data_318` in `title_pal46_regional.c` gets the host-only arm of `title.c` (13 records, the thirteenth being `sel50_60`, 0x200 bytes instead of 0x1e0); MWCC text identical, the 4,374 MWCC objects and the 16 + 16 hashes unchanged; it also holds M-166. USA, measured: probe and compile 3,863 of 3,865, the four reports (`docs/reports/{probe,probe_compat,link,abi}_22d7b12f8.md`) identical to those of `919588c0a` apart from their header line, no compiled USA source changed in this commit, so no USA Ryujinx run was made; the link of the tree has `.text` 4,574,032, `.rodata` 456,296, `.data` 27,376, `.bss` 20,464,616, `.fzgx_gamedata` 451,488 (as at `b6ad0d5`), `make test` 37 OK, `make check` clean. PAL, measured: the link succeeds with no undefined symbol (NRO 35,930,390 bytes; `.text` 4,597,200, `.rodata` 544,328, `.fzgx_gamedata` 429,712, `.data` 27,376, `.bss` 20,690,888), 3,712 of 3,714 sources compile (49 `arm_files`), 118 USA-fallback members, `lbl_8_data_318` is 0x200 bytes. One Ryujinx run of the PAL NRO (stamp `v0.1.0-rc1-70-g0eb425e-dirty`, linked 2026-12-21T20:09Z): the jump to the text `NINTENDO` of the previous run is gone; the game goes mode 10, submode 158 at about 12 s, draws (2 draws of 12 vertices at frame 300), and at about 16.4 s the guest faults with `Invalid memory access at virtual address 0x3F800000` at the entry of `fn_1_545B8`, a function of `ord_tbl.c` that comes from the USA fallback member (M-168; config and cards restored by md5; the 50 / 60 Hz screen was not shown). Not run on a console.
  - Decomp round of `9e803249d` (pulled in the seventh round of 2026-12-21, two commits of the decomp's side after `22d7b12f8`: `835903a67`, M-168, and `9e803249d`, M-169): host-only C and tools, the 4,374 MWCC objects and the 16 + 16 hashes unchanged. M-168: `font_c_regional.c` defines `fzgx_ord_tbl_order` and `lbl_1_bss_64710` and carries M-166's memset in its `fn_1_548AC`, so the PAL link no longer pulls the USA `ord_tbl.o` (it had given a second copy of the ordering table's functions); `fn_800057CC` logs `work block %p, pool base %p, arena lo %p hi %p`. M-169: `axrna_transfer` and `axrna_flash` store the SJCK chunks member by member on the host, so the 4 padding bytes after `len` stay 0 (the decomp read the other SJCK users and found no other whole-chunk store into a static object). USA, measured: probe and compile 3,863 of 3,865, the four reports (`docs/reports/{probe,probe_compat,link,abi}_9e803249d.md`) identical to those of `22d7b12f8` apart from their header line (abi by line numbers), `fn_1_A0978` (0x11c bytes), `fn_1_A3A1C` (0x1dc bytes) and `fn_1_7BB80` (0x10c bytes) keep their sizes; the link of the tree has `.text` 4,574,288, `.rodata` 456,584, `.data` 27,376, `.bss` 20,464,968, `.fzgx_gamedata` 451,488 (4,574,032, 456,296, 27,376, 20,464,616 and 451,488 at `22d7b12f8`); `make test` 37 OK, `make check` clean. One Ryujinx run of the heapcheck NRO (stamp `v0.1.0-rc1-79-g2f36d13-dirty`, linked 2026-12-21T21:16Z) with the owner's test settings for the runs of this session, EFB scale 1 and 4:3 stretch: frame 6,000 in a race (mode 9, submode 140), no fault marker in either log, config restored by md5, Ryujinx ended at 143 s of 480 without a fault (cause not established); the new log line reads `work block 0x93f9c40, pool base 0x93f8040, arena lo 0x20001be40 hi 0x201df6e40`. PAL, measured: the link succeeds with no undefined symbol (NRO 36,130,342 bytes, 200 KB more than at `22d7b12f8`, not traced to a cause, the 50 new shader keys of `a3ea8ab` are the likely one; `.text` 4,597,456, `.rodata` 544,584, `.fzgx_gamedata` 429,712, `.data` 27,376, `.bss` 20,691,240), 3,712 of 3,714 sources compile (49 `arm_files`), 117 USA-fallback members (118 before) and no `rel__main_rel__ord_tbl.o` among them. The PAL Ryujinx run of that NRO faults at about 17.8 s exactly as at `22d7b12f8` (`Invalid memory access at virtual address 0x3F800000`, registers at the start of the block: PC `fn_1_545B8`, now the definition of `font_c_regional.o`, LR main_rel `_prolog`); its log line reads `work block 0xa5c2ca0, pool base 0xa5c10a0, arena lo 0x20001be40 hi 0x201df6e40`. M-168 stays open for the fault. Not run on a console.
  - Decomp round of `2a82aac14` (pulled in the eighth round of 2026-12-21; four decomp commits after `9e803249d`: `e766a806f`, a host-only detector for M-168, then `2a82aac14`, the M-168 fix; `d320513f3`, M-170, came after and is not in this round): host-only C and tools, the 4,374 MWCC objects unchanged. M-168's cause was not a stray pointer but the size of an object: PAL's `GXData` is 0x5B8 bytes, `dol/data/gxData.c` is a USA file, so the PAL link took the USA fallback member `dol__data__gxData.o` with `gxData` at 0x500 bytes and the PAL viewport words (`vpLeft` at +0x4FC to `vpFarz` at +0x510) ran over `lbl_801A66B0`, `lbl_801A66C8` (the frame counter) and `lbl_801A66CC` (the pointer `fn_1_545B8` reads). `GXInit.c` now defines `gxData` at `sizeof(GXData)` for PAL, host only. How it was found: the first PAL run of the new detector could not be read (it is only a log line), so the link map's symbols below `lbl_801A66CC` were sent to the decomp session (`gxData`, 0x500 bytes, ends exactly at `lbl_801A66B0`), and a Ryujinx 1.4.0 run with its GDB stub (`enable_gdb_stub`, `gdb_stub_port` in `Config.json`; `aarch64-none-elf-gdb` from WSL on the Windows host's address; the NRO is at 0x8500000 there, so ELF address + 0x8500000) stopped a conditional breakpoint at the first call of `fzgx_work_block_check` that saw the pointer change: `lbl_801A66CC` held 0x3f800000 and the words before it 640.0 and 448.0 (the viewport). The stub has software breakpoints with conditions, memory reads and `continue`; no hardware watchpoint was found in it. USA, measured: probe and compile 3,863 of 3,865, the four reports (`docs/reports/{probe,probe_compat,link,abi}_2a82aac14.md`) identical to those of `9e803249d` apart from their header line, `fn_1_A0978` (0x11c), `fn_1_A3A1C` (0x1dc), `fn_1_7BB80` (0x10c) and `fn_1_7AA50` (0x304) keep their sizes; the link of the tree (stamp `v0.1.0-rc1-88-g8bf8644-dirty`) has `.text` 4,574,928, `.rodata` 456,840, `.data` 27,376, `.bss` 20,464,968, `.fzgx_gamedata` 451,488 (+640 bytes of `.text` against `9e803249d`: the decomp's detector `fzgx_work_block_check` with its 15 call sites and the port's own launcher sources merged from the online session on the way, the two shares not separated); `make test` 37 OK. No Ryujinx run of the USA NRO this round (its decomp objects are unchanged). PAL, measured: the link succeeds (3,712 of 3,714 sources compile, 49 `arm_files`, 116 USA-fallback members against 117: `dol__data__gxData.o` is gone; `gxData` is 0x5B8 bytes at ELF 0xd790e0; `.text` 4,598,160, `.rodata` 544,840, `.data` 27,376, `.bss` 20,691,432, `.fzgx_gamedata` 429,712). Ryujinx 1.4.0 with the GDB stub (a first attempt failed at the connection: the stub refuses a client while the application is not running, so the script retries): the PAL NRO no longer faults at 0x3F800000, shows no `fzgx_work_block_check` line, runs 126 s (mode 10 submode 158 at 13 s, then 156), opens `/fzp.sel.rel`, `PACK2.bin` and `PACK2.tbl`, and faults at 126.4 s at 0x2F0000 inside `memcpy` called by `fn_800686C4` (M-171: destination 0x2f0260 looks like the low half of an arena address). The game also mounted and checked the PAL memory card on the SD (`CARDMountAsync`, `CARDCheck`, `CARDFreeBlocks`) and wrote it: `MemoryCardA.EUR.raw` of the Ryujinx SD changed from md5 `741bdd55…` to `712d223f…`; I had no copy of it to put back (the script saves the other files' md5 only), it is the emulator's PAL card, not the console's. The other restored files (Config.json `e4f4bee2`, config.ini `5f98933d`, `MemoryCardA.USA.raw` `5c0059d2`) are as before. Not run on a console.
  - Decomp round of `a980f8503` (pulled in the ninth round of 2026-12-21; two decomp commits after `2a82aac14`: `d320513f3`, M-170, and `a980f8503`, M-171): host-only C and tools, the 4,374 MWCC objects unchanged. M-170: `fn_80009830` zeroes the heap block it hands out on the host (the function grows from 0xf8 to 0x100 bytes). M-171: `fn_800678E4`, the PAL sound bank pool layout, computed each bank's address in a `u32 end` and stored it in the pointer table `unk_104[]`, so the entries from index 2 on lost their upper half (`0x2002f0260` became `0x2f0260`) and `fn_800686C4` copied the `PACK2.tbl` header there; `end` is now a `uptr` in `sasnd_core.c` and the six PAL fragments. USA, measured: probe and compile 3,863 of 3,865, the four reports (`docs/reports/{probe,probe_compat,link,abi}_a980f8503.md`) identical to those of `2a82aac14` apart from their header line, `fn_1_A0978` (0x11c), `fn_1_A3A1C` (0x1dc), `fn_1_7BB80` (0x10c) and `fn_1_7AA50` (0x304) keep their sizes; the link has `.text` 4,574,928, `.rodata` 456,840, `.data` 27,376, `.bss` 20,464,968, `.fzgx_gamedata` 451,488 (the same as the link of `2a82aac14`); `make test` 37 OK. Ryujinx 1.1.1375 runs of the USA heapcheck NRO (EFB scale 1, 4:3 stretch): `d320513f3`, 220 s, frame 5,400 in a race (mode 9, submode 140); `a980f8503`, 111 s, frame 4,200 in the same race; no fault marker and no heapcheck complaint in either, Ryujinx ended each on its own (cause not established). PAL, measured: the link succeeds (3,712 of 3,714 sources compile, 49 `arm_files`, 116 USA-fallback members, the same sizes as at `2a82aac14`, NRO 36,130,342 bytes). Ryujinx 1.4.0 with the GDB stub, NRO stamp `v0.1.0-rc1-90-g5d15f44-dirty` linked 2026-12-21T22:44Z: no guest fault in 337 s. The log goes through the title (mode 10), the menus (modes 1 and 2), a race mode (mode 9, submode 135 at 146 s), modes 8 and 5 and the car selection (mode 1 submode 16, `/stage/selst05.*` opened at 307.9 s), frame 6,300 at 307 s. The bank table `unk_104[]` read through GDB at the first `fn_800686C4` call holds whole addresses (`0x2002dfec0`, `0x2002efec0`, `0x2002ffec0`...); in the run of `d320513f3` the same read showed the truncated `0x2f0000`, `0x300000` that M-171 describes. The run ended at 337 s with a Ryujinx `NullReferenceException` in its GDB stub (`BreakpointManager.ClearAll`) after my GDB's own 330 s time limit dropped the connection: an emulator fault, not a guest one. Config.json, config.ini, both memory cards and the EUR card were restored by md5 (the EUR card is `712d223f…`, as after the run of `2a82aac14`). Not run on a console.
  - Decomp round of `db735dc8e` (pulled in the first round of 2026-12-22; one decomp commit after `a980f8503`, round 17, M-172): four audit tools for the bug classes of M-168..M-171 (implicit narrowing, copies over padding, USA fallback members and extent sizes) and host-only fixes, the 4,374 MWCC objects unchanged and the dtk shasum 16/16 for PAL and USA as the decomp reports them. The fixes: `__count_trailing_zerol` (`ansi_fp.c`) used `~0UL >> n`, a 64-bit mask on LP64, and its loop never ended; `fn_80006DAC` (`avfile.c`) has a guard for a result whose low 32 bits are 0 while the 64-bit value is not; `__flush_buffer` takes a `size_t *`; `CARDUnlock.c` sends the DSP mail through `FZGX_MMU_HANDLE(card->workArea)`; the PAL `Pad` fragments read `lbl_801A9E38` where they read the second word of `lbl_801A697C`; `sel_b_pal43k_regional.c` uses `lbl_10_bss_51752`; `AXVPB_pal36_r1.c` defines the host `lbl_80164D60` at 0x11800 bytes so that PAL `fn_80022EA4` no longer runs 0x200 bytes past the USA member; `memcard.c` `fn_1_C00EC` has a PAL arm and `ranking_b_pal35_regional.c` carries PAL's credit tables and 25 PAL strings. Nothing to change in the port: `fzgx_platform_mmu_address` (`src/platform/os/os_mmu.c`) is the consumer the `CARDUnlock.c` change needs, the link's undefined references to the port still name 26 symbols, in 139 objects instead of 138. Held in the decomp, as it reports (`docs/NRO_REGIONS.md`, "Held or open after round 17"): the PAL DSP image, `GXAttr.c` weak functions, the USA `AXVPB.c` overrun, 14 padding-copy rows, `coli_host_alloc`, two doubly defined `title` symbols, and names held for the owner; the 50 / 60 Hz screen is still not shown. The peer asked whether the PAL link takes the USA member for the `GXAttr.c` functions: it does not, the link map has `dol__gx__GXAttr.o` and the `GXAttr_pal36_r*` fragments from the PAL archive (`libfzgx_game.a`) and the USA fallback archive has no `GXAttr` member.
  - Decomp round of `b1272836e` (pulled in the second round of 2026-12-22; one decomp commit after `db735dc8e`, round 18): three more audit tools (`partinit_audit.py`, `ptrmask_audit.py`, `alloczero_audit.py`, bug classes 67 to 69) and host-only fixes, the 4,374 MWCC objects unchanged and the dtk shasum 16/16 for PAL and USA as the decomp reports them. The fixes: `fn_800087F4` (`render_util.c` and its PAL fragment) never wrote the GXColor alpha byte before `fn_800736C0` stored all four bytes in the TEV colour cache, so it is zero on the host now; `fn_1_8F62C_part` (`rob.c` and four PAL regionals) zeroes `Fn8F62CResult::unk_A` (a precaution, no reader found); `OSCreateThread` (`OSThread.c`) cut a 64-bit stack address with `& 0xFFFFFFF8` and now uses `& ~(uptr)7`; `title.c` no longer defines `lbl_8_data_200` and `lbl_8_data_6C4` for the PAL host; the eight PAL `Pad` fragments read `lbl_801A9E48`, `lbl_801A9E50` and `lbl_801A9E54` where they read three USA words, and `dol/data/lbl_801A6990.c` is an `arm_files` member now (49 to 50); `coli_host_alloc` (`stcoli.c`) panics on a request over 32 bits; the PAL arm of `fn_80008E30` is guarded with `!defined(VERSION_GFZE01)`. Closed by the decomp as false positives or harmless: USA `AXVPB.c` overrun, `lbl_1_data_418D4` and `lbl_1_data_3B74C` reads, 44 `.bss` size rows. Held for the owner, as the decomp lists them (`docs/NRO_REGIONS.md`, "Held or open after round 18"): the PAL DSP image fragment, PAL `SPEC2_MakeStatus`, the host `AXPB` relayout, 14 padding-copy rows, the K3 4BEA0 fragment and the `sel_static_disp` objects. Nothing to change in the port. The decomp asked three questions, answered by message: the port's `ARStartDMA` (`src/platform/ar/ar.c`) takes a plain host pointer and reads no register object, so the truncated pointer the decomp's AR and EXI code stores in a register object is never read by the port (the port defines no `__ARReadDMA`, `__ARWriteDMA` or `EXIDma`); my runs have not reached the PAL language screen, and whether to bring the K7 strings is the owner's decision; the game arena starts 32-byte aligned (`aligned_alloc(32, ...)` in `game_run.c`), `OSAllocFromArenaLo` rounds both ends to the alignment asked, and no file states more.
  - Decomp round of `047814407` (pulled in the third round of 2026-12-22; one decomp commit after `b1272836e`, round 19): a class-70 audit (`dupdef_audit.py`, two compile files of one region defining one global with different contents), five audits wired into `auditall` (85 audits), the held allocators and `palextent` judged in full, and host-only fixes, the 4,374 MWCC objects unchanged and the dtk shasum 16/16 for PAL and USA as the decomp reports them. The fixes: the PAL `SPEC2_MakeStatus` has its barrel arm (`lbl_801A9E4C`, a new object in `dol/data/lbl_801A6990.c`) and the eight PAL `Pad` fragments share the real `lbl_8015D0B0` / `lbl_8015D0C0` through `FZGX_OWNER` instead of private static copies, so the PAL stick clamps use the origin read from the pad; `stcoli.c` keeps its collision share table and grid cell counts at 64 bits and panics past 2^27 slots / 0x7FFFFFFF cells; `fn_8000613C` and `fn_800063AC` (`game_main_disc.c`) clear the 0x120-byte glyph block on the host; the PAL title record 3 of `lbl_8_data_318` names `fn_8_1400` (the 50 Hz intro) and `lbl_8_data_62D0` is defined once, by `title_pal46_regional.c`; `ranking_b.c` skips `lbl_1_data_4C788` under the PAL host; `fn_1_40F54` returns its pointer. Nothing to change in the port. Held for the owner, as the decomp lists them (`docs/NRO_REGIONS.md`, "Held or open after round 19"): the PAL DSP image patch, the PAL language strings (K7, now with measured bytes: the host prints "Novice SPA", "Novice ITA" and "Standard GER" where PAL retail has other words), three USA-named PAL objects, the six `sel_static_disp` objects, `OSInitAlarm`, `OSResetSystem`, `fn_8008C124` and the host `AXPB` relayout. The decomp asked four questions, answered by message: the game arena is zeroed by `memset` in `game_run.c` before `fzgx_os_init`, and `fzgx_platform_locked_cache` is a zero static (`os_core.c`); the port defines no `__OSReadROM`, no build links it or the read loop of `OSFont.c`, and the port's `OSInitFont` stub (`os_sdk.c`) writes no font buffer; the port never calls `__ARChecksize`, and in the PAL link map its section is discarded; for a function that an arm file and a fragment with no listed owner both define, `src/tools/game_archive.py` keeps the fragment and makes the other definition weak (read in the PAL map for `fn_1_AA6D8` and `fn_15_5460`; the `fn_4_*` and `fn_5_*` ones follow the same rule and were not read one by one).
  - Decomp round of `85cdaeea0` (pulled in the fourth round of 2026-12-22; three decomp commits after `047814407`, round 20): `21e979d5` (M4) brings the PAL DSP image `lbl_80128B00` (7,872 bytes) as a main `pal_split` fragment, named by `fn_80021BB0` under the PAL host arm instead of USA's `lbl_80126240`; `d6eb19c0` (K7) defines on the host the six cells of `lbl_1_data_418D4` (PAL texts), 15 difficulty-name objects of `lbl_1_rodata_90F0`, PAL's 0x98-byte `lbl_17_data_6445C` and has `fn_1_F79C8` restore the saved language (byte bounded 0..4), so a PAL save whose language byte is 1..4 now switches the host to that language at load (the placeholder tables `lbl_1_data_3B74C` and `lbl_8_data_62D0` become reachable from a save; my runs did not reach a language screen or load such a save); `85cdaeea0` (M-173, the online session's entry) ends `struct fn_1_13A460_Loc` and five more structs of `sel_static_disp.c` and the five regionals with `FONT_PACKET_HOST_TAIL`, with a new audit `fontpacket_audit.py` (class 71). The 4,374 MWCC objects are unchanged and the dtk shasum is 16/16 for PAL and USA as the decomp reports them. Nothing to change in the port. Held by the decomp for the owner's word: the port's M-174 (below) and M-175; 39 names of the 4BEA0 family (K3's fragment). Answers sent to the decomp's question: the port's runs do not cover slice 646 (the console-against-Ryujinx dumps are the online session's, planned after the merge).
  - Decomp round of `0f9133b65` (pulled in the fifth round of 2026-12-22; one decomp commit after `85cdaeea0`): M-174, the PAL host `fn_1_49410` reads its six text defaults from the objects `10C0`, `10D4` and `10E0` by name (new audit `castpast_audit.py`, class 72); M-175, `lbl_1_data_414D8` is now PAL's own table of 21 rows by 6 cells (0x3F0 bytes on LP64) in `data/regional/lbl_1_data_414C0_pal50.c`, so id 20 no longer reads the next object and the other languages have PAL's texts, with 72 PAL-only static strings added (new audit `rowindex_audit.py`, class 73). The decomp reports the 4,374 MWCC objects unchanged and the dtk shasum 16/16 for PAL and USA. Nothing to change in the port.
  - Decomp round of `fbc5b3c4b` (pulled in the sixth round of 2026-12-22; two decomp commits after `0f9133b65`): `ad8504993` (M-176) zeroes the whole stack `RacerStatus` of `fn_1_32A40` on the host; `fbc5b3c4b` fixes two more stack copies found by the path-aware `partinit_audit.py` (class 74): `fn_1_B277C`'s `buf8` is zeroed first, and `fn_10_23990` copies its default font packet from `lbl_1_rodata_26F8` instead of running retail's word loop, which overran a stack variable on the host. The decomp reports the 4,374 MWCC objects unchanged and the dtk shasum 16/16 for PAL and USA. Nothing to change in the port.
  - Decomp round of `016f811a4` (pulled on 2026-12-29; three decomp commits after `ba799e318`: `fb601268d`, Japanese hosts only, `4439f2ff7`, and `016f811a4`, baselines and witnesses of its tooling): host-only fixes, the decomp states the MWCC objects unchanged on the three versions; the port did not re-run that gate. Both regions: `camera_b.c` declares `fn_1_862D4` with an `int` (with an `s16` prototype a car index of -1 reached `car.c` as 65535); the sound note-on passes `MIXSetFader`'s value as 32 bits (no audible change here: `src/platform/ax/mix.c` already cuts it back to `s16`); `fn_1_CFB28`, `fn_1_5B578` and `fn_1_8DD54` no longer use a value or a table row that nothing sets (in story mode the last one differs from retail, says the decomp). PAL only: memory card banners per language, the language written in the save, the machines kept in selection modes 20 and 16, the pause confirmation box, the interview class names, the ordinal suffixes, the title screen languages. Port side, measured: probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat; abi-check 880 (one `benign` declaration fewer, two line numbers of `interview.c` moved); the probe and link reports differ from those of `ba799e318` by their title only; PAL compile 3,714 of 3,716. The NRO, the heapcheck NRO, `abi-check` and the PAL NRO build. One Ryujinx 1.4.0 run of the heapcheck NRO (4:3 stretch, EFB 1, the story `auto_input` of the game directory): 481 s of wall-clock (the 8-minute limit), frame 27,000 logged (`mode 9 submode 140`), no guest fault, no heap report, no `GP WAIT Timeout`, two renderer stalls absorbed. Which of the changed paths the run took was not checked. The PAL build was not run; nothing of this round was run on the console.
  - Decomp round of `ba799e318` (pulled on 2026-12-29; two decomp commits after `572c1dec7`: `c9df03411`, a witness of its own tooling, and `ba799e318`): `fn_10_12024` (`src/rel/sel/sel_b.c` and its PAL fragments `sel_b_pal28_regional.c` and `sel_b_pal43k_regional.c`) read the animation of the players' icons on the course screen through a view of 0x94 bytes over `GameLinkRec`, 0xE8 on the host, so 4 bytes too far. The decomp found it with its cell view audit, fixed it for the host only and states the MWCC objects unchanged; the port did not re-run that gate. Port side, measured: probe 3,863 of 3,865 files on ppc32 and on a64 with src/compat; abi-check 881, two line numbers of `sel_b.c` moved; the probe and link reports differ from those of `572c1dec7` by their title only; PAL compile 3,714 of 3,716. The NRO, the heapcheck NRO, `abi-check` and the PAL NRO build. One Ryujinx 1.4.0 run of the heapcheck NRO (4:3 stretch, EFB 1, the story `auto_input` of the game directory): 245 s of wall-clock, frame 12,600 logged (`mode 9 submode 140`), no guest fault, no heap report, no `GP WAIT Timeout`, two renderer stalls absorbed; the run ended when the emulator was asked to terminate (`TerminationRequested`, no Windows error event), before the 8-minute limit. The script of that run does not visit the course screen, so the fix is not exercised there; not run on the console.
  - Decomp round of `572c1dec7` (pulled on 2026-12-27; one decomp commit after `d7054f7dd`): M-179, the crash of the two-player victory scene. `winning.c` (and the four PAL fragments) wrote the winner's position into its placement through a private view laid out as on PowerPC (`pos` at 0x0C): on the host, x landed in the upper half of the placement's model pointer. The view now takes `pos` from `ColiSub54`, and the table of the four placements has four entries. A solo victory does not write there. Nothing to change in the port. Sources that compile and the four reports are those of `d7054f7dd` but for the head and, in the abi report, four line numbers of `winning.c`. One Ryujinx run of the heapcheck build (480 s, EFB scale 1, 4:3 stretch): 24,600 frames up to story mode (submode 140), no fault. The two-player victory itself was not run.
  - Decomp round of `d7054f7dd` (pulled on 2026-12-27; two decomp commits after `d6e47122c`): host only. PAL chapter 4 runs the retail PAL trigger list (827 records; the USA's 830 were run). Twelve host faults the upstream decompilation fixes (the decomp's `docs/PORTABLE_TYPES.md`, "Twelve host faults"): out-of-range or unset values the console tolerates, six glyph widths and the two YUYV converters in the wrong byte order, a race-order portrait, the sound waits. On the port's side: it compensated neither the glyph widths nor the converters, so nothing is converted twice; in the deterministic mode the clock moves by 10 microseconds at each read, so `sound.c`'s 100 ms waits still end, the same on both consoles, and the host now clears the flag and goes on without restarting the sound system.
USA, measured: 3,863 of 3,865 sources compile; the four reports differ from those of `d6e47122c` by the head and two line numbers in the abi report. Ryujinx 1.4.0, heapcheck NRO, one run of 482 s: 25,800 frames up to the story mode (submode 140), no fault. That run is not deterministic, so the sound waits' new path is not exercised by it, or not shown to be.
PAL, measured: 3,714 of 3,716 sources compile; linked, not run. Nothing of this round ran on the console.
  - Decomp round of `d6e47122c` (pulled on 2026-12-27; two decomp commits after `537217cfe`): host only, PAL only. Every PAL host definition of the story chapter table `lbl_7_rodata_0` held the USA text in its five language columns; the four definitions now take `include/story/chapters_pal.inc`, generated from the retail PAL object. The port links the `story_mode_pal35_regional.c` one (the only strong definition in `libfzgx_game.a`). PAL English differs from USA English too (title spacing, colour codes). Nothing to change in the port. Two machines that play together need the same build.
USA, measured: the four reports are identical to those of `537217cfe` but for the head, and none of the 3,863 game objects changed. No Ryujinx run this round: the USA code is the one the last run executed.
PAL, measured: 3,714 of 3,716 sources compile and the source list is the same; four objects changed (`story_mode`, `story_mode_pal35_regional`, `story_mode_pal45_regional`, `story_mode_pal63w_regional`). Read from the linked PAL ELF, the five title slots of chapter 1 point to the English, German, French, Spanish and Italian titles; in the ELF of the previous round the five held one English title. Run afterwards on Ryujinx 1.4.0 with the NRO of `910998169` (4:3 stretch, EFB 1, the Story mode script with the PAL module names `fzp.*`: with the USA names `fze.*` none of its steps fires): 481 s, no fault, no heap report, 0 GX address failures. The chapter select drew the English titles and summaries of the Prologue and of chapter 1 from the new table, with their colour codes, and the prologue movie was opened. Not seen: the four other languages, the accented letters, the mission texts, the inside of a chapter. Nothing of this round ran on the console. Open on the decomp's side: chapter 4, `triggers[3]` of retail PAL has 3 records fewer than the USA array `lbl_7_data_6E40` that the PAL build runs.
  - Decomp round of `537217cfe` (pulled on 2026-12-27; one decomp commit after `2cd8f17bc`, round 930): host-only fixes. PAL: the profile screen indexed the PAL constant table with USA word numbers (`fn_16_6834` returned 0 for every row, `fn_16_6B24` drew its text at scale -70; the host reference `rgn_lbl_16_rodata_154` is defined by `profile/data/regional/rodata_pal54_90.c`), and ten functions whose copy had no PAL code now have it (`fn_5_4C8`, `fn_10_24BD0`, `fn_10_1E67C`, `fn_15_5460`, `fn_15_5730`, `fn_4_40C4`, `fn_4_82A0`, `fn_4_7DEC`, `fn_1_2EBB8`, `fn_7_3AB0`). All versions: `fn_17_72C0` (interview) read a table of pointers as `u32`, and `fn_1_ED540` (`ghost.c`) no longer passes to `fn_1_556B8` the model of a level of detail that a ghost car kept from before the ghost count grew never loaded: it takes the car's loaded level, or skips the call (retail reads a NULL there). The other changes are Japanese only. Open on the decomp's side: the story mode chapter table repeats the English text in its five language columns. Nothing to change in the port. Two machines that play together need the same build.
USA, measured: probe and compile 3,863 of 3,865; abi-check 881 mismatching declarations as before, one row moved from `data` to `benign` (`lbl_1_rodata_D8C8`); the link analysis is that of `2cd8f17bc` but for the head. The source list is the same and two game objects changed: `interview.o` and `ghost.o` (the other sources the decomp names compile to the same code for USA). `make test` and `make check` pass. One run of the heapcheck build on Ryujinx 1.4.0 (4:3 stretch, EFB 1, Story mode script): 481 s, a race reached, files of the stages `st16` and `st45` opened, no fault, no heap report, 60 fps at the end; the interview module was not loaded, and the log does not show whether `fn_1_ED540` ran.
PAL, measured: 3,714 of 3,716 sources compile and the source list is the same; twelve objects changed (`interview`, `ghost`, `game_pal32k_regional`, `movie_pal64w_regional`, `_prolog_b_pal63w_regional`, `profile`, `profile_pal67_regional`, `profile_pal_regional`, `name_entry_pal63w_regional`, `sel_b_pal43k_regional`, `story_mode_pal63w_regional`, `winning_pal64w_regional`). The PAL link succeeds; `armshadow.py --check` reports 0 rows. Linked, not run: none of the PAL screens was looked at. Nothing of this round ran on the console.
  - Decomp round of `2cd8f17bc` (pulled on 2026-12-24; one decomp commit after `69f61a34d`, round 920): host-only fixes found by the decomp's full audit. All versions: `strcmp` of `dol/runtime/string.c` reads its words big-endian (the port does not link it, newlib's wins, so nothing changes here). USA and PAL: the interview timeline words are read in their order. USA: `fn_10_1772C` (`sel_b.c`) reads its timer from `lbl_10_bss_51752`, not 2 bytes past a 1-byte object. PAL: two text words were byte-reversed, and the link had kept the Japanese copies over the PAL arms of `fn_1_138144` (a panel's constants) and `fn_1_4B1D4` (`font.c`, accented letters); the copies are now kept out of PAL (new check `tools/portable/armshadow.py --check`, 0 rows). The rest is the Japanese version. The port's `OSGetFontEncode` returns 0 (ANSI), so a Japanese build would take the wrong language index; there is no Japanese NRO. Nothing to change in the port. Two machines that play together need the same build.
USA, measured: probe and compile 3,863 of 3,865; the four reports differ from those of `69f61a34d` only in their header (881 mismatching declarations as before). The source list is the same and four game objects changed: `game_main.o` (the work block pointer of the M-168 check is now one object, shared with its PAL fragment), `string.o` (not linked), `interview.o` and `sel_b.o`. `make test` and `make check` pass. One run of the heapcheck build on Ryujinx 1.4.0, with the emulator SD's own settings (16:9, EFB 2) and its Story mode script: 476 s, files of the stages `st02`, `st03` and `st45` opened, no fault and no heap report.
PAL, measured: 3,714 of 3,716 sources compile and the source list is the same; nine objects changed (`game_main`, `game_main_r2`, `string`, `interview`, `interview_pal46_regional`, `lbl_1_data_370_palonly`, `lbl_1_rodata_97A0_palonly`, `font_regional`, `sel_static_disp_regional`). In the linked ELF `fn_1_4B1D4` goes from 0x514 to 0x740 bytes and `fn_1_138144` from 0x5CC to 0x59C. Linked, not run: the accented letters were not looked at. Nothing of this round ran on the console.
  - Decomp round of `69f61a34d` (pulled on 2026-12-24; three decomp commits after `e918c15a7`: rounds 900 and 910 and a tool fix): host-only fixes and more of the Japanese version. M-178: `fn_1_581AC` (`avline.c`) copies the vertex count it is given and zeroes the other slots. M-177, DVD branch: `fn_1_12A7C4` (`archive.c`) zeroes what follows the file's length, and the whole buffer when the file is missing. Found by a new audit of the decomp: `fn_1_DCFA4` (`phys.c`) drew a line with a second vertex outside its array. Five PAL rows (`fn_1_A1FE8`, `fn_10_23284`, `fn_10_25CB0`, `fn_1_5233C`, `fn_1_14037C`). The decomp reports 16/16 for the three versions and the 4,374 USA MWCC objects unchanged. Nothing to change in the port. Two machines that play together need the same build.
USA, measured: probe and compile 3,863 of 3,865; the four reports differ from those of `e918c15a7` in their header, in two probe construct counts (`declspec_section` 13,847, `pragma` 23,729) and in ABI line numbers (881 mismatching declarations as before). The source list is the same (3,865) and four game objects changed: `archive.o`, `avline.o`, `phys.o` and `game.o`. In `game.o` only `fn_1_2D524` differs (4 bytes shorter, 32 bytes less stack: the decomp moved two name buffers into an inner block for the Japanese arm); the old source compiled again gives the old object byte for byte. The CPU pilot's generated rates are unchanged and its two wrappers are still used in the USA, PAL and heapcheck ELFs. One run of the heapcheck build on Ryujinx 1.4.0 (4:3 stretch, EFB 1, `assets/auto_input_vs_race.example`), stopped by the 10 minute limit at frame 6,000 with both machines driven by the computer and the race not finished (about 11 frames per second): no fault and no heap report. The DVD branch of `fn_1_12A7C4` serves the custom parts, which this script does not use.
PAL, measured: 3,714 of 3,716 sources compile and the source list is the same (3,703); nine objects changed (`archive`, `avline`, `phys`, `game`, `font_b_regional`, `sel_static_disp`, `sprite_pal56w_regional`, `sprite_pal59w_regional`, `name_entry_pal63w_regional`). Linked, not run. No Japanese file enters either build, there is no Japanese NRO, and nothing of this round ran on the console.
  - Decomp round of `e918c15a7` (pulled on 2026-12-23; four decomp commits after `818ad51fc`): the Japanese version `GFZJ01` only (two sweeps that build more of it from C, two fixes to the decomp's audit tools). Nothing to change in the port, and nothing moves for USA or PAL: the source lists are the same (USA 3,865, PAL 3,703), no Japanese file enters either build, and every game object (3,863 USA, 3,714 PAL) is byte-identical to the one of `818ad51fc`. The decomp reports 16/16 for the three versions. There is no Japanese NRO, and nothing of this round ran on the console.
USA, measured: probe and compile 3,863 of 3,865; the four reports differ from those of `818ad51fc` only in their header, in source line numbers of the ABI list and in one more occurrence in the probe's `mwcc_intrinsic` construct count (782). `make test`: every test passes but `test_vi`, a timing test, which failed once on the loaded host and passed three times alone; `make check` clean. One run of the heapcheck build on Ryujinx 1.4.0 (4:3 stretch, EFB 1, the host busy compiling other projects): 8,400 frames in 420 s, no fault and no heap report.
  - Decomp round of `818ad51fc` (pulled in the eighth round of 2026-12-22; one decomp commit after `42d454bf0`): M-177. The archive branch of `fn_1_12A7C4` (`archive.c`) copies on the host at most the file's length and zeroes the rest of the size asked for. Every caller of that branch gets it, USA and PAL; the DVD branch, which the decomp says `fn_1_14D728`'s custom parts take, is unchanged: past a short file its buffer keeps what it held before. The decomp reports the 4,374 MWCC objects unchanged and the dtk shasum 16/16 for PAL and USA. Nothing to change in the port. Two machines that play together need the same build: the bytes past a short `.fmi` are now zero where they were the archive's next file.
USA, measured: probe and compile 3,863 of 3,865; the four reports are identical to those of `42d454bf0` apart from their header; LTO build: `.text` 4,579,312 to 4,579,376 bytes (`fn_1_12A7C4` 0xd0 to 0x114), `.rodata`, `.data`, `.bss`, `.fzgx_gamedata` and `__end__` unchanged; `make test` rc 0. Ryujinx 1.4.0 (deterministic mode, the VS script, `config.ini` and memory card of the twentieth console run), stamp `v0.1.0-rc1-114-gc4659e5-dirty` linked 2026-12-22T21:25Z: 4,456 ticks, no guest fault; at tick 1390 `Car` 40 +0x2e0..+0x31f is no longer written with addresses and stays zero. Against the Ryujinx run of `968f14c`, 145 of the 4,456 sums change; in the dumps at tick 2607 every changed word of the arena and of the game's data and bss is either a pointer to the same function, moved by the longer `fn_1_12A7C4` (1,898 words), or the end of the `.fmi` of one of the two racing machines, now zero (18 words). PAL not built in this round. Checked on the console on 2026-12-23 (twenty-first console run): slice 71 is equal at tick 2027.
  - Decomp round of `42d454bf0` (pulled in the seventh round of 2026-12-22; one decomp commit after `fbc5b3c4b`): PAL numbers the flag word of `fn_1_13ABA8` (the hints of the bottom bar) one bit lower than USA from bit 4 on, and ten callers of the story, option, sel and name entry modules still passed USA's `0x28000000`, so the PAL host drew `Save changes` beside `Return`; they now pass PAL's words, read from retail's PAL assembly. The decomp reports the 4,374 MWCC objects unchanged and the dtk shasum 16/16 for PAL and USA. Nothing to change in the port. On the Y button the decomp found no PAL difference in the input path and fixed nothing.
USA, measured: probe and compile 3,863 of 3,865; the four reports are identical to those of `fbc5b3c4b` apart from their header; section sizes unchanged; `make test` rc 0.
PAL, measured: 3,714 of 3,716 sources compile, 50 `arm_files`, 7,471 duplicate definitions made weak in 145 objects, 806 USA objects as weak members; section sizes unchanged, `fn_4_82A0` 0x33c to 0x32c bytes; in the linked ELF the calls to `fn_1_13ABA8` of the fixed functions carry PAL's words (`0x24000000` for `0x28000000`) and no call passes a USA constant. Ryujinx 1.4.0 (`HostMapped`, EFB scale 1, 4:3 stretch, disc folder `GFZP01`, `auto_input`: repeated START, Options, Controller Settings, back, Story), stamp `v0.1.0-rc1-109-g6ef5762-dirty` linked 2026-12-22T18:40Z: the bottom bar of Select Mode, Options, Controller Settings and Story draws `Return` and `Enter` with no `Save changes`; a PAL race (story chapter 1) from 168 s, the first reached; no guest fault, `heap at start: 0 block(s) lent`. The run ended at 260 s of wall clock when the emulator was asked to terminate (`TerminationRequested`, no Windows error event; cause not established). Not run on the console with this decomp.
USA, measured: probe and compile 3,863 of 3,865; the four reports are identical to those of `0f9133b65` apart from their header; the section sizes are those of the port's build at `1f2bd46` (`.text` 4,578,800, `.rodata` 457,704, `.data` 27,408, `.bss` 20,465,480, `.fzgx_gamedata` 451,488), the changes fitting in the alignment (`fn_1_32A40` 0x634 to 0x63c bytes, `fn_10_23990` 0x53c to 0x52c, `fn_1_B277C` 0xdac to 0xdb4); `make test` rc 0.
PAL, measured: 3,714 of 3,716 sources compile, 50 `arm_files`, 7,471 duplicate definitions made weak in 145 objects, 806 USA objects as weak members; `.text` 4,601,840, `.rodata` 545,528, `.data` 27,408, `.bss` 20,691,912, `.fzgx_gamedata` 426,048, NRO 36,130,342 bytes, all as at `1f2bd46`. Ryujinx 1.4.0 (`HostMapped`, EFB scale 1, 4:3 stretch, disc folder `GFZP01`, `auto_input`: repeated START then Story), stamp `v0.1.0-rc1-108-g1f2bd46-dirty` linked 2026-12-22T17:04Z: 333 s, no fault, `heap at start: 0 block(s) lent`; Select Mode from 58 s, Story, the prologue cutscene, a memory card save, then the chapter 1 screen until the end (last frame line 12,000 at 322 s). No race was reached. Not run on the console with this decomp.
USA, measured: probe and compile 3,863 of 3,865; the four reports are identical to those of `85cdaeea0` apart from their header; the link has the same `.text` (4,577,936), `.rodata` (457,512), `.data`, `.bss` and `.fzgx_gamedata`; `make test` rc 0.
PAL, measured: the link succeeds (3,714 of 3,716 sources compile, 50 `arm_files`, 7,471 duplicate definitions made weak in 145 objects and 806 USA objects added as weak members, as at `85cdaeea0`); `.text` 4,601,104 (64 bytes more), `.rodata` 545,304 (208 less), `.data` 27,376, `.bss` 20,691,656, `.fzgx_gamedata` 426,048 (1,568 more); NRO 36,130,342 bytes; `fn_1_49410` is 0x94 bytes (0x84 before) and `lbl_1_data_414D8` 0x3F0 (0x3C0). Ryujinx 1.4.0 (`memory_manager_mode` `HostMapped`, EFB scale 1, 4:3 stretch, disc folder `GFZP01`, `auto_input`: repeated START then Practice), stamp `v0.1.0-rc1-105-g7d252fa-dirty` linked 2026-12-22T14:58Z: 235 s, no fault; the title, then the menus (`mode 1`) from 59 s to the end, last frame line 7,200 at 233 s; the Select Cup screens draw `[ PRACTICE ]` and `[ RUBY CUP ]` in the pale colour, no longer dark blue, and the bottom bar draws `Save changes` (text id 20). Not run on the console with this decomp.
USA, measured: probe and compile 3,863 of 3,865; the probe and probe_compat reports (`docs/reports/{probe,probe_compat}_85cdaeea0.md`) differ from those of `047814407` in their header and in one count (`asm_block`, 1,919 instead of 1,918), the link report is identical, the abi report differs only in line numbers (48 raw lines, 0 once the numbers are normalised); `fn_1_A0978` (0x11c), `fn_1_A3A1C` (0x1dc), `fn_1_7BB80` (0x10c), `fn_1_7AA50` (0x304) and `fn_80009830` (0x100) keep their sizes; the link has `.text` 4,577,936 (2,688 bytes more), `.rodata` 457,512 (416 more), `.data` 27,376, `.bss` 20,465,224 (256 more), `.fzgx_gamedata` 451,488; `make test` rc 0. Ryujinx 1.1.1375, USA heapcheck NRO (EFB scale 1, 4:3 stretch, `auto_input`: the owner's script with the region prefix of its module names dropped so that the same file drives both regions, one frame captured in 300), stamp `v0.1.0-rc1-100-gbea6783-dirty` linked 2026-12-22T11:55Z: 482 s, last frame line 24,300 at 480 s, a race (mode 9, submode 140) from 61 s to the end, no fault marker, no heapcheck complaint.
PAL, measured: the link succeeds (3,714 of 3,716 sources compile, 50 `arm_files`, 7,471 duplicate definitions made weak in 145 objects and 806 USA objects added as weak members, as at `047814407`); `.text` 4,601,040 (2,816 bytes more), `.rodata` 545,512 (384 more), `.data` 27,376, `.bss` 20,691,656 (256 more), `.fzgx_gamedata` 424,480 (80 more); NRO 36,126,246 bytes; `fn_1_49410` is 0x84 bytes (USA 0x68). Ryujinx 1.4.0 with the same `auto_input`, stamp linked 2026-12-22T11:56Z: 422 s, last frame line 13,800 at 409 s, no guest fault; the title (mode 10) then the attract demo (mode 8, submode 131) from 375 s; no menu was reached because the script's START came at frame 655, before the title took it. A second PAL run with a repeated START (`650 START 1500 150`) reached `mode 1` at 44 s and Ryujinx 1.4.0 itself then crashed (Windows event 1000, 0xC0000005 in `ARMeilleure.Translation.Translator.Execute`), with no message in its own log; a third run with `memory_manager_mode` `HostMapped` (the baseline `Config.json` put back by md5) reported the guest fault `Invalid memory access at 0x643000` in `fn_1_4B1D4`, called from `fn_1_13ABA8` with a text argument of 0x3f80000000643125: the PAL-only text id 20 of `DRAW_CASE_PAL`, one row past the 20 of `lbl_1_data_414D8` (M-175, opened). The same day's earlier PAL runs of this NRO (stamp `v0.1.0-rc1-99-g366eb11`) with a Practice script showed the Select Cup screens with dark blue text on Ryujinx as on the owner's console, and the USA build white: `fn_1_49410` reads its defaults past the 0xF0 bytes of `lbl_1_rodata_FD0` (M-174, opened). Not run on the console with this decomp.
USA, measured: probe and compile 3,863 of 3,865; the probe and probe_compat reports (`docs/reports/{probe,probe_compat}_047814407.md`) differ from those of `b1272836e` in their header and in one count (`declspec_section`, 13,795 instead of 13,794), the link report is identical, the abi report differs only in three `title.c` line numbers; `fn_1_A0978` (0x11c), `fn_1_A3A1C` (0x1dc), `fn_1_7BB80` (0x10c), `fn_1_7AA50` (0x304) and `fn_80009830` (0x100) keep their sizes; the link has `.text` 4,575,248 (192 bytes more), `.rodata` 457,096 (192 more), `.data` 27,376, `.bss` 20,464,968, `.fzgx_gamedata` 451,488; `make test` rc 0. Ryujinx 1.1.1375, USA heapcheck NRO (EFB scale 1, 4:3 stretch), stamp `v0.1.0-rc1-95-g2954059-dirty` linked 2026-12-22T09:24Z: stopped at 484 s by the time limit, last frame line 15,000 at 470 s (the earlier rounds reached 23,400 to 24,900 in 481 s, so this run drew fewer frames per second; the cause was not looked for), a race (mode 9, submode 140) from 91 s to the end, no fault marker, no heapcheck complaint.
PAL, measured: the link succeeds (3,713 of 3,715 sources compile, 50 `arm_files`, 7,471 duplicate definitions made weak in 145 objects and 806 USA objects added as weak members); `.text` 4,598,224 (64 bytes less), `.rodata` 545,128 (192 more), `.data` 27,376, `.bss` 20,691,400, `.fzgx_gamedata` 424,400; NRO 36,122,150 bytes. Ryujinx 1.4.0 without the GDB stub and without input, NRO stamp `v0.1.0-rc1-95-g2954059-dirty` linked 2026-12-22T09:26Z: 420 s, last frame line 12,600 at 400 s, no guest fault; the title (mode 10, submodes 158, 165, 154, 156) from 12 s, the attract demo (mode 8, submode 131) from 401.8 s to the end. As in the runs of the two earlier rounds, no menu and no race were reached because nothing pressed a button. Not run on the console.
USA, measured: probe and compile 3,863 of 3,865; the probe and probe_compat reports (`docs/reports/{probe,probe_compat}_b1272836e.md`) differ from those of `db735dc8e` in their header and in one count (`declspec_section`, 13,794 instead of 13,791), the link report is identical, the abi report differs only in three `title.c` line numbers; `fn_1_A0978` (0x11c), `fn_1_A3A1C` (0x1dc), `fn_1_7BB80` (0x10c), `fn_1_7AA50` (0x304) and `fn_80009830` (0x100) keep their sizes; the link has `.text` 4,575,056 (64 bytes more), `.rodata` 456,904 (64 more), `.data` 27,376, `.bss` 20,464,968, `.fzgx_gamedata` 451,488; `make test` rc 0. Ryujinx 1.1.1375, USA heapcheck NRO (EFB scale 1, 4:3 stretch), stamp `v0.1.0-rc1-94-ga5b6c87-dirty` linked 2026-12-22T05:03Z: 481 s, frame 23,400 in a race (mode 9, submode 140), no fault marker, no heapcheck complaint.
PAL, measured: the link succeeds (3,713 of 3,715 sources compile, 50 `arm_files`, 7,473 duplicate definitions made weak in 145 objects and 806 USA objects added as weak members); `.text` 4,598,288 (64 bytes more), `.rodata` 544,936 (64 more), `.data` 27,376, `.bss` 20,691,400, `.fzgx_gamedata` 424,400; NRO 36,122,150 bytes. Ryujinx 1.4.0 without the GDB stub and without input, NRO stamp `v0.1.0-rc1-94-ga5b6c87-dirty` linked 2026-12-22T05:05Z: 422 s, frame 17,100, no guest fault; the title (mode 10) from 12.7 s, the attract demo (mode 8, submode 131) from 293.9 s to 378.7 s, then the title again. As in the run of `db735dc8e`, no menu and no race were reached because nothing pressed a button. Not run on the console.
USA, measured: probe and compile 3,863 of 3,865; the probe and probe_compat reports (`docs/reports/{probe,probe_compat}_db735dc8e.md`) are identical to those of `a980f8503` apart from their header line, the link report differs in one count (139 referencing objects, above) and one line number (`CARDUnlock.c:20` for `lbl_801A6510`), the abi report in the same line number only; `fn_1_A0978` (0x11c), `fn_1_A3A1C` (0x1dc), `fn_1_7BB80` (0x10c), `fn_1_7AA50` (0x304) and `fn_80009830` (0x100) keep their sizes; the link has `.text` 4,574,992 (64 bytes more), `.rodata` 456,840, `.data` 27,376, `.bss` 20,464,968, `.fzgx_gamedata` 451,488; `make test` rc 0. Ryujinx 1.1.1375, USA heapcheck NRO (EFB scale 1, 4:3 stretch), stamp `v0.1.0-rc1-93-g045aa0a-dirty` linked 2026-12-22T01:11Z: 481 s, frame 24,900 in a race (mode 9, submode 140), no fault marker, no heapcheck complaint.
PAL, measured: the link succeeds (3,712 of 3,714 sources compile, 49 `arm_files`, 7,475 duplicate definitions made weak in 145 objects and 807 USA objects added as weak members, as at `a980f8503`); `.text` 4,598,224 (64 bytes more), `.rodata` 544,872 (32 more), `.data` 27,376, `.bss` 20,691,400 (32 less), `.fzgx_gamedata` 424,400 (5,312 less); NRO 36,122,150 bytes. Ryujinx 1.4.0 without the GDB stub and without input, NRO stamp `v0.1.0-rc1-93-g045aa0a-dirty` linked 2026-12-22T01:12Z: 422 s, frame 16,200, no guest fault; the title (mode 10, submodes 158, 165, 154, 156) from 12 s, the attract demo (mode 8, submode 131) from 313.6 s to 398 s, then the title again. No menu and no race were reached in this run because nothing pressed a button; the run of `a980f8503` reached menus and a race. Not run on the console.
  - Decomp round of `fdd1b514c` (pulled in the sixth round of 2026-12-21, M-166, one commit of the decomp's side after `919588c0a`): host-only C; `ord_tbl.c` `fn_1_548AC`, the pool's only allocator, clears the rounded size it hands out under `!FZGX_RETAIL_LAYOUT`, so the `ObjPutNode` padding after `unk_3C` (and any other pool record's padding) no longer keeps an earlier pointer's bytes; the decomp measured the MWCC text unchanged. USA, measured: the probe, probe_compat, link and abi reports are those of `919588c0a` but for the head (3,863 of 3,865 files, abi-check 881); `docs/reports/{probe,probe_compat,link,abi}_fdd1b514c.md`. One Ryujinx 1.1.1375 run with the heapcheck NRO (stamp `v0.1.0-rc1-69-g16b10f5-dirty`, linked 2026-12-21T19:51Z, the tree dirty with the probe's generated header only): the game reached frame 3,600 in a race (mode 9, submode 140) with no fault marker; Ryujinx logged a termination request at 138 s of a 150 s limit, cause not established (the run of `919588c0a` ended the same way at 166 s). M-165 and M-166 are not yet checked by a console against Ryujinx run. Not measured: PAL on this head.
  - Spike: `uam` itself built for the Switch (2026-12-12, on the owner's suggestion; throwaway, outside the tree; integrated afterwards as the launcher's Shaders row, see Launcher). devkitPro's `uam` 1.1.0 (`5a5afc2`, zlib licence for its own code, Mesa's MIT for `mesa-imported/`) cross-compiles with devkitA64 through a meson cross file with no source change beyond removing a `distutils` check of the build file: 187 steps, 2 min 23 s, no error; linked statically with a small wrapper it is 2.38 MB of code. No dynamic linker is needed for it (`libnx-dlink`, Unlicense with an ISC notice, was read and left aside). A test NRO compiled three of our specialised shaders on Ryujinx and wrote DKSH files that are byte for byte those of the PC `uam` run without address randomisation (the build's own `.uam` files): a small TEV key 13.4 s (PC 0.87 s), the largest TEV key 56.4 s (PC 8.8 s), the largest XF key 4.4 s (PC 0.65 s); malloc in use grew from 104 to 159 KB over the four compiles (the peak was not measured). Run on the console by the owner (the test NRO deposited as `/switch/uamtest.nro`, md5 `f9419e28…`, application mode, its `out.log` and three DKSH files fetched): the small TEV key 2.35 s, the largest TEV key 33.5 s, the largest XF key 2.0 s (2.7, 3.8 and 3.1 times the PC), the three files byte for byte those of the PC. Memory, measured by this second version of the test on the console and on Ryujinx alike: malloc in use stays at 14 MB after each compile, but the arena taken from the system grows to 74 MB for the small TEV key and to 800 MB for the largest one, so a compile belongs in the launcher (application mode, before the game takes its memory), never in the game. Open before any integration: the first call through `main` returning 0 with no output (its `getopt` state; the `DekoCompiler` class can be called directly instead), and the two steps that are Python today and would have to exist in C on the console: the specialised source of a key (`tev_spec.py` `shader_source`) and the control word rewrite (`dksh_mesa_schedule.py`).
    The peer's lot 5 (read-only analysis of the free under the renderer, no decomp defect): retail waits for the draw-done flag (`fn_8006FDEC`, the callback `fn_800700F4`) before every write over freed memory (module switches, bank loads, bitmap sub-heap destroy, EFB-copy buffer free), and the decomp keeps these 26 calls. In the port the flag means "decoded" (the decode thread sets it at the marker), not "drawn", so the renderer may still read a texture the game has freed and overwritten. Suggested for the port, not done: wrap `fn_8006FDEC` (`-Wl,--wrap`, `src/tools/wrap_trace.py`) so it also waits until the render thread has consumed the frames before the marker (it covers the 1 s timeout path too; the cost is to measure, the call also ends every frame). The peer says that does not explain the render-thread crash alone: the arena is one `aligned_alloc` that is never freed, so a fault at the first byte of a source that `readable()` accepted means a pointer outside the arena. Next detector, open: log the arena offset, the GX address and `svcQueryMemory` of the faulting source in `fzgx_tex_hash`. The crash stays open.
  - Decomp round 746026a3a (pulled on the owner's "go ronde"): one docs-only commit of the decomp's side on top of r770 (`docs/PORTABLE_TYPES.md`: M-153 closed, the cause was the port's, no decomp change). Probe, probe_compat, link and
    abi reports identical to `e58bb25f4` (3,861 of 3,863 files; 882 abi declarations); `game-nro` and `heapcheck-nro` build; one Ryujinx run hit the known `GP WAIT Timeout` at 18.8 s (9 of 11 runs since r710).
  - Decomp round r770 (`e58bb25f4`, pulled on the owner's "go ronde"): no host-side source change. Three translation-unit cuts move (`fn_1_D123C` from `enemy_ctrl_c` to `face`, `fn_1_A5AA0` from `sound` to `relocation`,
    `MWSST_StartSj` to `mwsfdsst`, the unit `MWSST_StartSj.c` renamed `cftyp422_ppc.c`), with the function bodies byte for byte; two new audits in the decomp's `auditall` (`uidx`, class 53 of M-155; `aliasarm`, class 52 of M-154).
    `make probe`: 3,861 of 3,863 files on both targets, the probe and probe_compat reports identical to `b0bbc69ae`; the link report identical; `abi-check`: 882 declarations (885 before: one `data`, one `benign` and one
    `unparsed` fewer; the recut removes the `lbl_12_data_E90` row and the rows of the other moved functions change file or line); `game-nro` and `heapcheck-nro` build. One Ryujinx run: `GP WAIT Timeout` at 20.7 s (frame about 374,
    the known intermittent one, 8 of 10 runs since r710). The peer's `port_logmemory.patch` was already applied; the `OSCheckHeap` lines are the port's own probe of the never-created heaps 2 and 3.
  - Console run of the diag v8 build (2026-12-10, `46249c6-dirty` linked 21:09Z, log `console_dec10_i.log`): Practice and the Grand Prix draw the same copies and reads in the port (see M-153), so the `[cf]` trace does not
    separate them. It found a port defect: two EFB copies of different sizes at one address (0x00b98f40) and a map that read the stale one, because `texture_handle` matched a copy image by address alone; it now takes the
    image of the map's own address and size, else the most recently copied one (`copy_lookup`). The diag v9 build (linked 21:38Z, on the scratch decomp of `b0bbc69ae`) carries this fix and `[cf] pixels` lines: the texels
    of each big copy image read back one frame in 30 (lit texels, mean colour, alpha range, box; 80 lines at most). Not run on the console.
  - Console run of the diag v9 build (2026-12-10, `46249c6-dirty` linked 21:38Z, log `console_dec10_j.log`): **M-153 is solved and confirmed**, the owner says the Machine Settings screen in Practice is right. The cause was in the port:
    `texture_handle` matched an EFB copy image by address alone, and the 560x400 copy of mode 1 submode 18 shares the address of the grid screen's 640x480 snapshot, so the sprite showed the stale snapshot. `fzgx_copy_pick` (in
    `gx_copy.c`, host-tested with the log's values: it failed on the old rule, picking image 1 where image 3 was wanted) now takes the image of the map's own address and size, else the most recently copied one at that address;
    `gx_copy.c` joins the NRO sources. The `[cf]` trace and its pixel readback served their purpose and are not kept in the code (a scratch copy stays outside the tree). The Grand Prix Machine Settings GPU fault did not appear in
    the runs of the diag v6 to v9 (four visits), and stays open as an intermittent defect.
  - The NRO has its own icon: `assets/icon.jpg` (256x256, drawn by `src/tools/make_icon.py`, an original picture), taken by every `elf2nro` rule through `APP_ICON`. The owner saw it on the console on 2026-12-10 (diag builds) and approved it. Since 2026-12-22 there is one per region (see the file table).
  - The decomp's new platform hooks `fzgx_platform_init_context` (`uptr` pc and sp) and
    `fzgx_platform_set_context_entry` are called only by `dol/os/OSContext.c` and
    `dol/os/OSThread.c`, which the port replaces (`src/platform/os/os_thread.c`): the link analysis
    lists them as undefined, the game link does not need them.
  - The place of the crash moved with each trace build, and it looked like a race between the
    main thread and the audio callback or the ADX threads. It was the layout: every trace build
    places the objects differently. Two things settled it: a dump register (`X[08]` =
    0xFFFF0000FFFF0000) that is exactly the tracks' `00 00 ff ff` pattern, and `nm -S` around
    `lbl_801A6730`. Ruled out on the way: the heap code (the decomp's `heap.c` replayed on the host
    with the same calls works) and a GOT overwrite (the GOT guard below saw none).
  - Ryujinx stops the guest on an unmapped access and prints the guest's stack trace and registers
    itself, as `rtld:` offsets that `addr2line` resolves on `fzerogx_game.elf`. A `mov x0, #0x0`
    followed by a load from `[x0]` in the disassembly is GCC's trap for undefined behaviour, not a
    pointer the game computed.

## Run-time data flow

```
user's disc (ISO/GCM/RVZ) --fzgx_disc.py extract--> sdmc:/switch/fzerogx/disc/<GAMEID>/{sys,files}
                          --fzgx_disc.py convert-le--> .../le/** + le/manifest.json
launcher (NRO) --picks a disc, writes config.ini--> game (same process)
game DVD calls --> platform/dvd: le/ copy if the manifest lists the file, else files/ (swapped at load)
game CARD calls --> platform/card --> sdmc:/switch/fzerogx/MemoryCardA.<USA|EUR|JAP>.raw
```

## Launcher (`src/launcher/`)

`make nro` builds `$(BUILD_DIR)/nx/fzerogx.nro` (`DEBUG=1` links the validating `deko3dd`).
Everything lives under `sdmc:/switch/fzerogx/`:

| File | Role |
|---|---|
| `disc/<GAMEID>/` | disc extracted by `fzgx_disc.py` (`sys/boot.bin` identifies it); `*.iso`/`*.gcm` next to `config.ini` are found too |
| `config.ini` | `disc`, `aspect` (`4:3 stretch` default since 2026-12-12, `16:9`, `4:3`), `refresh` (`60` default, `50` for a PAL disc only), `memcard_blocks` (size of a card the launcher creates: 59 … 2043, default 251), `efb_scale` (`1` default since 2026-12-12: the EFB at the console's resolution; `2`: four times the pixels), `show_fps` (`1` default: "NN FPS" in the top right corner, drawn on the screen image after the EFB blit, over the last 0.5 s of presented frames; `0` hides it), `audio` (`1` default, `0`: no audio thread and no audout, the game runs silent: the AX frame callback never runs, the race still starts on Ryujinx; for telling a sound cost from other limits), `debug_<name>` (`off` default, `once`, `always`: the launcher's Debug options view, see Debug options below), `frame_skip` (`auto` default since 2026-12-12; `off`, `half`, `third`: the launcher's "Frame skip" row, see Frame skipping above), `overclock` (`0` default: the system's clocks; `1`, the launcher's "Clocks" row: CPU 1785 MHz and GPU 768 MHz while the game runs, through clkrst, `nx_clock.c`; the rates are logged at start whatever the value (`clock: system: cpu …`), checked and set again every 10 s with the `mem:` line, and put back when the game returns; Ryujinx reports 0 MHz and does not implement `GetPossibleClockRates`, so only the console tells) |
| `MemoryCardA.<USA\|EUR\|JAP>.raw` | the save card, created formatted at start if missing; an unreadable card is reported and never overwritten |
| `fzerogx.log` | the log (also sent to `svcOutputDebugString`); its first line gives the commit and link time from `romfs:/build.txt`, the second `image at <address>` (the relocated start of the executable: with it every address of a console log resolves against the ELF of that build); `pad: port 1 buttons A -> B` lines (400 at most) show the buttons the game gets from the controller, and `card: <call> -> <result>` lines (300 at most, every CARD call that finishes) tell what the game was answered when it judges a save corrupted, and `OSCreateThread: host thread failed (N): entry …, game stack …, host stack …, priority …` names a thread the host refused (12 = `ENOMEM`), and `vi: N retraces in 2 s; thread 0: K waits, work A ms avg / W worst, wait X avg; thread 1: …; audio: N callbacks, A ms avg / W ms worst, game threads blocked by them B ms; gx decode (its own thread unless the SD file sync_decode): F flushes, D ms in 2 s, K KiB` (300 at most; D is the part of thread 0's work spent decoding the GX FIFO, the rest is the game's own code) splits, per thread that waits for retraces (three of them: the main game thread is thread 0), the time between its own work and the vsync wait: work above 16.7 ms is why a game locked at 30 fps misses every second retrace; the audio part gives the audio frame callback's cost (it runs with game threads held out of `OSDisableInterrupts`) and the time they waited for it; the render thread's `gx_dk: perf` lines tell whether the GPU is the limit. Every 10 s, a line `mem: process P MiB of T MiB, malloc in use ... game arena A of 32 MiB used; heap N F of S MiB free; gpu B blocks, images/data/code/cmd MiB; textures N in U of 96 MiB (R resets; uploaded since start: A RGBA8, B BC1, C R8, D RG8, E with mip maps, F CMPR kept RGBA8), EFB copies N in U of 64 MiB (R resets); draw cache N draws, M MiB` (the process figure is `mallinfo` and includes the deko3d blocks, which come from the same heap; heaps are the game's own, read with its `OSCheckHeap`). |
| `skip_menu` | if present, the launcher starts the configured disc at once (scripted Ryujinx runs) |
| `gx_selftest` | if present, the launcher runs the GX self-test first; captures go to `gx_selftest*.ppm` |
| `trace_boot` | if present, the game's boot trace is on: the first call of each SDK entry point of the OS, DVD and VI layers, each arena change and each file opened, as `trace:` lines |
| `trace_draws` | a rendered frame number, optionally followed by a count and a step (`1300 30 50`: 30 frames, 50 apart): every command of those frames is logged (`trace N:` lines: state, projection, viewport, scissor, TEV key, textures; a draw of 200 vertices or more adds a `detail` block: the texture maps it reads with format, size, wrap and address, the TEV registers, each TEV stage's combiner words, the texgens with their matrix rows, and its first four vertices; each such texture is also written as `captures/tex_<address>_f<format>_<w>x<h>.ppm`); the game deletes the file once read, it applies to one run (a stale `1300 30 50` on the console made every 50th frame cost 0.5 to 3.5 s of logging) |
| `draw_filter` | `skip <hash>` or `only <hash>` (hex, the `tev` field of a `trace N:` line): the run hides the triangle draws with that TEV hash, or all the others, to see what a surface is made of; `cull none` / `cull swap` switch face culling off, or swap front and back, for every draw; `scissor N` (2 to 64) makes every other 2 s perf window draw only 1/N of the EFB's width (the `gx_dk: perf` line says `[scissor: 1/N of the width]` or `[scissor: off]`): the same vertices, draws and shader switches and a fraction of the pixels, so a GPU time that falls with it is fill-rate bound and one that stays is bound by the draws and shader switches; `cost` makes the perf windows cycle through three kinds of frame (the perf line names it and counts the shader binds a frame): as drawn, every triangle draw cut to one triangle (the draws, state changes and shader switches stay, the vertices and pixels go), and every draw with a constant-colour fragment shader (no TEV, no texture fetch, the vertex shaders stay), to find where the GPU time that does not follow the pixel count goes; the picture is wrong in the last two on purpose; `ab noblend`, `ab nozwrite` or `ab nocolor` make every other perf window run with blending, depth writes or colour writes off for every draw (the image is wrong on purpose; the GPU time that falls is what that part of the raster work costs); used up by the run like `trace_draws` |
| `auto_input` | a button script (`pad_script.h`), port 1 unless a step starts with `P2` to `P4`: `@<text>` waits until the game opens a disc file whose path contains the text, `<frames> <BUTTON[+BUTTON]> [held [every]]` waits that many presented frames then holds the buttons for `held` frames (6 by default); with `every`, it presses them for the first min(6, every / 2) frames of each `every` frames instead (`240 A 1800 50`: A every 50 frames for 30 s). The word `CPU` in the place of a button (`900 CPU 60`) presses nothing: while it is held during a race, the players' machines are handed to the game's own computer driver (`cpu_drive.c`), which steers them to the finish; the log then shows `game: machines 0x3 handed to the computer driver at tick N`. The word `NXL` is the Switch's own L, the key of the CPU pilot (debug option `cpu_pilot`), for the step's port. The log shows `game: auto_input step N at frame F`. `assets/auto_input.example` goes from the title screen to SELECT MACHINE and leaves the rest to the player (the real controller keeps working all the time); `assets/auto_input_race.example` goes on to the race for scripted test runs (its `@init/race.gma` step is the "race loaded" marker); `assets/auto_input_vs2.example` starts a two-player VS. BATTLE race, `assets/auto_input_vs_race.example` runs it to the finish and back to SELECT MODE |

- Debug options: the launcher's "Debug options" row (A opens a view, B returns) lists `trace_boot`, `capture_frames`,
  `gpu_profile`, `sync_decode`, `frame_uncached`, `no_draw_cache` (every draw decoded afresh, an A/B switch for a
  rendering fault), `no_native_tex`, `no_mips`, `draw_cache_ab`, `state_stats`, `cpu_profile` (below), `keep_logs` (below), `uber_only`, `no_fmt_reuse`, `dl_copy_all`, `desc_rewrite`, `desc_inplace` (below), `dl_check` (the detector of display lists changed before their decoding), `state_hash` and `deterministic` (the determinism test and the deterministic mode, in their own section) and `backlog_skip` (A/B switches for the texture formats and the mip maps, the
  decoded draw cache off every other 2 s window (the `vi:` line says `[draw cache: on]` or `[draw cache: off]`, and its decode time and the
  decode profile are those of that window), the count of the state changes between draws, and the opt-in backlog trigger of the auto frame skip), each `off`, `once` ("next run only") or `always`, then the FPS counter,
  audio and EFB scale, which are plain settings. They are the config keys `debug_<name>`. At Start the launcher hands the
  options set to `once` or `always` to the game (`fzgx_launch.debug`, `fzgx_dbg_set_run`) and saves the config with the
  `once` ones back to `off`; a game that does not start gives them back. The game asks `fzgx_dbg_on(id)`
  (`src/compat/fzgx_debug.c`), true for the launcher's choice or when the SD file of the same name exists, so the files
  below keep working (scripted runs); the log names the source of each option that is on (`game: debug option X on
  (launcher)` or `(SD file)`). `trace_draws` and `auto_input` carry a value (frame numbers, a script) and stay SD files;
  `trace_draws` is still used up by the run.
- Files opened: each file the game opens is logged as `dvd: open <path on the disc>` (2,000 at most, then one line saying
  so), whatever the debug options: a log says which course, model or sound each screen loads, which the numbers of
  `DVDFastOpen(n)` in the boot trace did not.
- Disc images: `*.iso` and `*.gcm` next to `config.ini` are scanned like the folders; when both exist for a game, the Disc
  row cycles through them and names each one (`folder <name>` or `image <file>`), and the choice is kept in `config.ini`.
  `fzgx_disc.py pack <folder> <image.iso>` builds an image back from a folder written by `extract` (every file at the offset
  the disc's FST gives it; compact by default, `--full-size` pads to 1,459,978,240 bytes), to test the image reader with
  the user's own disc; it refuses a folder whose files do not match its FST. RVZ, WIA and GCZ images go through `extract`
  first. Run from an image on Ryujinx (the extracted folder of the same disc packed with `pack`, 1,459,978,240 bytes, 4,605
  files, 40 of them checked against `disc.json`): the game mounts it, reaches rendered frame 3,420 (150 s) with no fault, and
  the captures match the folder's. The same run set `debug_gpu_profile = once` in `config.ini`: the log says `debug option
  gpu_profile on (launcher)` and the config afterwards has it back at `off`. The story race of that run loads
  `/stage/st26.gma.lz` (and `COLI_COURSE26.lz`, `bg_san.gma.lz`).
- Shaders row (`shader_build.c`, owner request 2026-12-12: a player who meets new shaders compiles them without a PC and without sending
  anything). The game appends every key no pack has to `shaders/<kind>_keys_new.txt` (GX section); at start the launcher counts the keys of
  those files that are in neither the NRO's pack, the SD pack (when its stamp is the NRO's) nor `<kind>_keys_failed.txt`, logs
  `shaders: N tev and N xf keys waiting to be compiled`, and the row says `N new · A to compile` or `up to date`. A compiles them one by one:
  the specialised source from `romfs:/shaders/src/` (the six files the packs' stamp is computed over) and the key (`fzgx_spec_source`),
  `fzgx_uam_compile` into `shaders/compile.tmp`, the control-word rewrite (`fzgx_dksh_fix`; a module that needs scratch memory is refused),
  then the SD pack written again through a `.tmp` and a rename after every module, so a stop or a power cut loses one shader at most. A key
  that does not compile goes to `<kind>_keys_failed.txt` and is not tried again. The screen shows `Compiling shader i of N`, a bar, the time of
  the last one, and is still during each compile (uam does not return before the end); B held stops after the current one. uam is linked in the
  NRO (2.4 MB of code) and runs in the launcher only: on the console a compile took the arena to 800 MB for the largest TEV key (the spike
  above), memory the game needs. The compiler is called through `DekoCompiler`, never uam's `main` (its `getopt` state made a first call
  return with no output). `fzgx_spec_pack_load` refuses a pack with one module out of the file (cut while it was copied) as a whole.
  Checked: `tests/test_spec_build.py` (the C source of a key, the rewrite and the pack file equal to the Python tools' on synthetic keys and
  modules; by hand on the 2,498 tev and 354 xf keys and on their 2,852 raw modules, all equal); on Ryujinx, a NRO whose packs lacked half
  the keys and five keys placed in the keys files: the row counted 3 tev and 2 xf, the five compiled in 18.7 s with no failure, their modules
  in the SD packs are byte for byte the PC's `.dksh`, and the next start counted 0 and loaded `3 more specialised tev shaders` and `2 more
  specialised xf shaders` from the SD, frame 374 reached as usual. On the console (owner's runs of the NRO `c4b65cc`, 2026-12-12): the game wrote two tev keys, the row counted `2 tev and 0 xf`, both compiled in 2.5 and 1.5 s and the next game start loaded `2 more specialised tev shaders` from the SD pack; a second visit compiled eight more in 29.6 s (1.4 to 5.6 s each, no failure) into the pack that held the two, and the game then loaded 10. The pack fetched from the console has the NRO's stamp and its ten modules are byte for byte those the PC `uam` builds from the same keys file.
- Screen: `ui.c` owns the deko3d side: a linear RGBA8 buffer copied into the swapchain image (1280×720, swap interval 1). No shader, so the launcher
  needs no uam output. The menus are drawn on the CPU with nothing beyond libdeko3d (owner decision, 2026-12-12: deko3d, no new dependency; Plutonium, which
  needs SDL2 with EGL, and Dear ImGui were left out). `menu_model.c` holds the rows, what each one changes (`menu_change`, `menu_change_debug`) and the
  description of the screen, an `fzgx_view`; `menu_view.c` draws it (header with the build line, the disc card, the memory card bar, the four players,
  the list with a highlight that slides to the selected row and a debug list that scrolls, the toast, the footer's button hints, the quit window,
  the refusal screen) with `paint.c`, a small 2D painter (anti-aliased rounded rectangles, gradients, glows computed from the distance to the shape,
  circles, triangles, UTF-8 text from the Lato bitmaps of `font_data.c`, cut with an ellipsis to fit); `main.c` keeps the input, the SD and the game's
  start. An NRO runs one disc version, the one its game code is built from (`built_id.h`: GFZE01 for the USA NRO, GFZP01 for the EUR build): the
  model marks a disc of another version in the Disc row and the disc card ("not for this NRO", "Needs the EUR NRO"), greys Start, refuses it with a
  message naming the NRO it needs (`menu_can_start`, the same text goes to the log as `launch refused`), and starts on the first disc it can run
  (`menu_first_compatible`) when the saved one is not; the check is a game ID comparison, written 2026-12-22 after a USA NRO was started on the EUR disc
  and crashed in `OSLink` (the log said `GFZP01 is not the version the code was built from`). Not run on the console. The launcher reads the discs of `sdmc:/switch/fzerogx/` first, then those of the folder the NRO was started from (`fzgx_scan_disc_dirs`, the folder taken from `argv[0]`; the same folder, whatever its case, is read once); settings, cards, logs and shaders stay in `sdmc:/switch/fzerogx/`, so a PAL NRO in `sdmc:/switch/fzerogx_pal/` shares them with the USA one, and the log says `discs: N found, looked in ... (started as ...)`. Written 2026-12-22 and run on the console that evening (both NROs of `6b02af7`: the PAL one, started from `sdmc:/switch/fzerogx_pal/`, found the 3 discs of `sdmc:/switch/fzerogx/` and ran about 20 s; the USA one listed the same 3 discs once, ran about 13.5 minutes, started 4 s after the PAL one exited; both exited cleanly with 0 heap blocks lent). Three 1280×720 canvases (the backdrop, the panels of the current screen, the frame) are allocated when the menu is first drawn and freed before
  the game starts. The backdrop and the panels, whose shadows cost the most, are painted once per screen; each frame copies them, draws the text, the
  highlight and the overlays, and `fzgx_ui_blit` copies it into the buffer (the libnx console is still stdout's device; the menus print nothing to it).
  The log says what this costs: `gui: backdrop painted in N ms`, `gui: panels of screen S painted in N ms`, and the first six frames and any frame over
  50 ms as `gui: frame F drawn in N ms, presented after N ms`. Measured on the host: backdrop 27 ms, panels 11 ms, a frame 3.5 ms (7 ms with the quit
  window); on Ryujinx, whose emulated CPU gives only an upper bound: 350 ms, 211 ms, 28 to 35 ms and about 80 ms with the quit window. The screens look
  the same on Ryujinx (captured with the keys driving the menu: selection, a value cycling, the quit window) as in `make ui-preview`, which draws them
  as PPM files on the host with the code the console runs. Not run on the console. Host tests: `test_paint` (the painter and the text, with the
  sanitizers: every glyph of every face drawn, clipping, fitting) and `test_menu_view` (the rows' cycles, the animation, every screen drawn into
  canvases of exactly their size, and that no string, however long, leaves its panel or reaches its label). The fonts are Lato (SIL OFL 1.1) rendered by
  `src/tools/gen_font.py`; the generated file is committed and the licence text is `assets/fonts/LICENSE-Lato.txt`.
- `fzgx_game_run()` has a weak placeholder in `game_stub.c` that logs and returns -1 until the
  game code links (step 4); the launcher then shows the error and stays in the menu.
- Refuses applet mode (album) with a message: application mode is needed for memory.
- `nx_abort.c` replaces libnx's weak `diagAbortWithResult` to log the result and the frame
  records (offsets from `_start`: `__start__` is an absolute 0 in a PIE link, so offsets taken
  from it were run-time addresses) before breaking.
- The link step fails if the ELF contains `cntvct_el0`.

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

### CARD API (`src/platform/card/card_api.c`)

The SDK functions the game calls (list taken from `src/rel`), with the prototypes of the decomp's
`dolphin/card.h`, implemented over `gcmc`: mount/unmount, probe, check (frees orphan blocks and
writes the card back), format, free blocks, serial number, result code, open/close, create,
read/write, get/set status (banner, icon and data offsets computed from the formats), delete by
name or number, rename.

- `fzgx_card_configure(chan, path, game, maker, encoding)` plugs an image into slot A or B
  (`card_port.h`); the game's files are those of the disc's game and maker codes. Another game's
  file is visible to `CARDGetStatus` only if public, and never opened or deleted.
- `fzgx_card_force_wide(on)`: with `on` (the launcher sets it when the aspect is 4:3 stretch), a read of `f_zero.dat` returns the save with the game's Wide Screen option set
  (`lbl_1_bss_718E0.unk_3`, file offset 0x2063: 0 normal, 1 wide, found on 2026-12-09 by diffing two console cards saved with the option on and off) and the file's CRC-16
  (2 bytes at offset 0, polynomial 0x8408, initial value and final xor 0xFFFF, over the rest of the file) recomputed, so the game's own check passes. The card image is not
  changed, a file whose checksum is already wrong or that is too short is returned as it is, and choosing normal in the options menu holds for that session only. The CRC
  was checked against both real saves; on Ryujinx with the real console card (`04b2d1e-dirty`, the option off in the file) the log's `wide mode` field reads 0 until the
  save is read and 1 after it, with every card call at 0. On the console (log of `aa99710`, 4:3 stretch) the log carries the forcing line and `wide mode` reads 1 from the first `state:` line after the card is read. The data after offset 0x2260 is encrypted and is not touched.
- Every change is written back to the file at once (`gcmc_save`).
- `CARDProbeEx` on a card that is not mounted reads the image once and keeps its size (the game
  probes every frame); a save through this layer forgets it, and so does a new configuration.
- Asynchronous calls do the work at once, then read `BUSY` until `fzgx_card_pump()` (once a
  frame, and from `CARDGetResultCode`) completes them and calls their callback, never inside the
  call that started them. A call made while one is pending returns `BUSY`. A game thread that spins on `BUSY` holds the only CPU, so no retrace would ever complete the pending call: after 4,096 `BUSY` answers in a row (`BUSY_SPIN_LIMIT`) the call that answers delivers the completion, as the SDK's interrupt would; a caller that polls between retraces never gets there (found for the PAL callback `fn_1_ABFD0`, which spins on `CARDGetSerialNo`; the USA `CARDMount`, `CARDCheck` and `CARDFreeBlocks` loops had the same hang).
- A file that is not a card image mounts as `BROKEN` and stays untouched until the game formats
  it (251 blocks). An image with the other encoding mounts as `ENCODING`.
- Argument checks as in the SDK: names of at most 32 bytes (`NAMETOOLONG`), sizes in whole
  sectors, reads aligned on 512 bytes and writes on 8 KiB (`FATAL_ERROR`), past the end `LIMIT`.
- Directory times are UTC seconds since 2000 (`fzgx_card_set_clock` replaces the clock).
- The game's CARD calls go through the decomp's `dolphin/card.h` (request M-003, fixed in
  `7cd31b32e`), with the prototypes this layer implements.

## Disc tool (`src/tools/fzgx_disc.py`)

- `info` / `extract` read ISO and GCM directly, and CISO too (its block map expanded to an ISO in
  `--work`: DolphinTool refuses to convert a CISO, whose disc size it does not know). RVZ, WIA and
  GCZ go through `DolphinTool convert`
  (an external program, found on `PATH` or through `FZGX_DOLPHINTOOL`; never linked or copied).
- The image is untrusted: magic `0xC2339F3D`, every offset and size against the image size, FST
  nesting, and file names (`..`, separators, empty names refused) are checked before use.
- `extract` writes `sys/{boot.bin,bi2.bin,apploader.img,main.dol,fst.bin}`, `files/**`, and
  `disc.json` (game ID, region, SHA-1 of every file).
- `convert-le` runs the converters registered in the tool (one per asset format, added as the
  platform layer meets each format) into `le/`, with `le/manifest.json`. None are registered.
- Byte order of disc data (owner decision, 2026-12-01): the game's own parsers read the disc's
  big-endian structures through the decomp's `include/fzgx_endian.h` (`FZGX_BE*_LOAD`, plain
  accesses under MWCC). Each parser the game reaches is a `DECOMP_REQUESTS` entry. The port converts
  no asset file. `convert-le` stays for a format that a profile shows to be costly to read
  big-endian. Texture data stays big-endian in any case, since the GX decoder reads it as stored.

## Online play: the determinism test (step 0)

Online play is planned as input lockstep between two consoles running the same NRO: both start the game together and
exchange the pads of every tick, which only works if the same inputs give the same game on both. This step
measures that property first, on one console, with two runs of the same button script.

- What is recorded (debug option `state_hash`, `src/launcher/state_hash.c`, hooked in `game_run.c`'s retrace hook): every
  60 ticks of the main game thread (the number in the SD file `state_hash` sets another interval), one hash per 4 KiB page
  of the game's 32 MiB arena (all of it: the game makes its heaps between `OSGetArenaLo` and `OSGetArenaHi`, so that
  middle is where its objects live; a first version left it out and hashed 5.2 MiB that never change) and of the program's
  variables (`__data_start` to `__end__`: the game's and the port's), appended to `sdmc:/switch/fzerogx/state_hash.bin`,
  600 samples at most. The recording of the run before is kept as `state_hash.prev.bin`, so two runs in a row leave the
  pair to compare. The log gets one line per sample (`state hash: sample N at tick T (retrace R, frame F, mode M submode
  S): 0x..., X ms`). A tick is one wait for a retrace by the main thread, what the game counts its frames by; the retrace
  count is the wall clock's. A second number in the SD file (`60 600`) also writes the whole memory of that tick to
  `state_dump.bin` (59 MiB, the dump before kept as `state_dump.prev.bin`), with the addresses of the run.
- Addresses: the process heap (which holds the arena) and the program image are placed at random at each start, so a
  stored pointer would make its page differ in every run. The hash reads aligned 64-bit words and replaces a word that
  falls in the arena or in the image by its offset there, and one that falls elsewhere in the process heap by a constant
  (that layout is not the same in every run). A pointer stored unaligned, or one to a thread's stack, is not recognised
  and shows as a difference.
- Reading it: `python3 src/tools/state_diff.py state_hash.prev.bin state_hash.bin --elf <the build's ELF> --game-lib
  <BUILD_DIR>/game/libfzgx_game.a` prints, per common tick, how many pages differ in the arena, in the game's variables
  and in the port's (a page is the game's when all its symbols are defined in the game's archive, mixed when only some
  are), then the first tick
  at which the game's memory differs and that tick's pages with their symbols. Exit status 0 when the game's memory is
  the same in every common sample. `state_diff.py --dumps state_dump.prev.bin state_dump.bin` compares two dumps word by
  word and sorts each differing word: data, a pointer to another place, a pointer on one side only, a pointer stored at
  an address that is 4 modulo 8; it lists the symbols that hold them and the most frequent differences between the two
  values (one repeated often is a block of pointers the ranges do not know). `--who-points arena+0x...` lists the words of
  each dump that point to a place (what leads to it).
- What is already known to differ without a fix (read in the decomp `8f532c4e3`, not measured): the game seeds random
  choices from `OSGetTick` (`rel/title/_prolog.c:295`, `rel/main_rel/replay.c:1108`, `rel/pilotpoint/pilotpoint.c:3735`,
  `dol/av/game_main.c:277`), which here is the real clock; disc and card completions are delivered at the retrace after
  the host thread finishes, whichever that is; `VIGetRetraceCount` follows the wall clock. The measurement says which of
  these reach the race's state, and what else does.
- Tests: `tests/test_state_hash.c` (two fake runs whose every address differs hash alike; a moved pointer, a changed bit
  and a pointer turned into data do not; the layout of the recording and of the dump, the kept previous files, the sample
  limit) and `tests/test_state_diff.py`.
- First result, Ryujinx only (2026-12-19, NRO `13506a0-dirty` linked 03:45Z, decomp `8f532c4e3`, `assets/auto_input_race.example`,
  the PC loaded by other builds; **not run on the console**): two runs dumped at tick 600 (boot, mode 10) are not in the
  same state. In the arena 1,981,920 words differ over 4,068 pages, most of them a file one run had loaded and the other
  not yet (`arena+0x2e00` onwards: data on one side, zeros on the other); in the game's variables the random state of
  `effect.c` (`lbl_801A63C0`, `0x70a998bf` against `0xc513d06b`) and a counter of `lbl_1_data_2A7E0` one apart
  (`0xdc` / `0xdd`); in the port's, `g_aram` (520,064 words: sound data loaded further in one run). So the game as it runs
  today is not deterministic from its inputs, for the reasons listed above: the disc completions and the clock are the
  first two to fix (step 1: a virtual clock and completions delivered at fixed ticks), and the measurement is to be
  repeated after it. The pointer ranges cannot be judged until then: `pointer moved` and `pointer or data` words (356 and
  27,670 in the arena) are expected between two different states. One sample costs 300 to 600 ms on Ryujinx under that
  load (59 MiB hashed); the console's figure is not measured.
- Status: host-tested, recorder and dump seen working on Ryujinx. **Not run on the console.**

### The deterministic mode (step 1)

Debug option `deterministic` (`game_run.c` switches each layer; off by default, the normal mode is unchanged). With it
nothing the game can see follows the host's timing any more:

- Clock (`fzgx_platform.c`): `fzgx_platform_get_time_base`, which `OSGetTime`, `OSGetTick` and the decomp's time base
  reads all come from, is virtual: it starts at 0 (2026-01-01 00:00:00 for `OSGetTime`), moves by one video period at
  each retrace and by 10 microseconds at each read, so code that spins on the clock (`sound.c`'s 100 ms waits, the 1 s
  wait of `avsystem.c`) still sees it move. The port's own pacing and statistics read `fzgx_platform_real_time_base`.
- Retrace (`os_thread.c`, `vi.c`): three game threads wait for the retrace; which one the host woke first decided what
  ran between two retraces. `fzgx_os_retrace_wait` makes the retrace one event: once every game thread waits (or is
  suspended), one of them does the host's wait, then all are ready at once and run by priority. `VIGetRetraceCount`
  counts those events (it followed the wall clock), the retrace callbacks and the port's hook run on the main thread
  only, and a thread that reads the count 1,000 times without waiting gets a retrace (the game also waits by spinning on
  it). A thread keeps the CPU through a disc or renderer wait (`fzgx_os_block_begin/end` do nothing).
- Disc (`dvd.c`): a read is done before its call returns; only its callback waits for the next pump.
- GX (`gx_misc.c`): the token and draw-done handlers run on the game thread at the call that sends them, not on the
  decode thread when it reaches them. The decoder still runs on its own thread.
- Audio (`ax_out.c`): the game thread renders the AX frames at each retrace, 200 a second whatever the video rate
  (3, 3, 4 at 60 Hz), with or without an output; the output thread plays them from a ring of 64 frames (silence when it
  is empty). `fzgx_os_irq_enter` lets a thread run the callback through its own disabled interrupts.
- Pads (`pad.c`): `PADRead` returns the sample of the retrace's poll; the button script advances once per retrace.
- Memory card (`card_api.c`): a session card, the image read at the mount; no call writes the file. Its clock is the
  virtual one.
- Tests: `test_os_thread` (three threads leave the retrace in the same order whatever each one's host wait lasts),
  `test_vi`, `test_dvd`, `test_ax`, `test_pad`, `test_card_api`, `test_compat` (the virtual clock).
- Result, Ryujinx only (2026-12-19, NRO `2afd71d-dirty` linked 12:53Z with the decomp `e86c72736`,
  `assets/auto_input_race.example`; **not run on the console**): two runs give the same game from the boot into the
  race. In the 99 samples both have (ticks 60 to 5,940, the race from about tick 1,500) no arena page differs and no
  page of game variables alone; the one or two mixed pages that do hold the port's words. The dump of tick 6,000: 0
  words differ in the arena, 19,469 in the program's variables, none of them the game's (`malloc`'s state, the
  renderer's `g`, counters and timers). The two runs did not keep the same pace (tick 3,300 after 175 s in one, 127 s in
  the other). At tick 600 the same comparison gave 0 and 844 words.
- Two players in VS. BATTLE (2026-12-19, Ryujinx only, NRO `cb0c8b3-dirty` linked 15:16Z, decomp `a731bc4e0`; **not
  run on the console**): a script that goes to VS. BATTLE and presses on ports 1 and 2 in turn (`P2` steps) reaches a
  split-screen race with both machines (captured at tick 3,000) about tick 2,400. Three runs: A and B with the same script
  (A with frame captures, B without) have the same game memory in all 74 common samples and the same light checksum
  chain at every log line up to tick 4,500; C, whose one change is a press of B instead of A by player 2 at tick 3,550,
  has the same memory up to the sample of tick 3,540 and differs from tick 3,600 (12 arena pages, 19 pages of game
  variables), and its chain differs from the line of tick 3,600 on.
- The light checksum (`src/launcher/net_sum.c`, computed at every tick of the deterministic mode): hashed whole every
  tick, the racers' blocks (one 0x620-byte record a machine, which `car.c` hands out through `fn_1_8C994` and
  `fn_1_86624`; none outside a race), the game's random state and its mode; and one 64 KiB slice of the game's memory a
  tick (the arena, then the game's data and bss: `game_archive.py`'s linker script gathers every game variable between
  `fzgx_gamedata_start/_end` and `fzgx_gamebss_start/_end`, the bss part opening libnx's `.bss` so that the loader still
  zeroes it), so all of it is hashed every 652 ticks (10.9 s). Each tick's sum is written to `net_sum.bin` (4 bytes a
  tick, the run before kept as `net_sum.prev.bin`) and folded into a chain the log prints every 300 ticks with the cost;
  `state_diff.py --sums` gives the first tick two runs differ. The file is written every 300 ticks, so a run that is
  killed loses its last block: end a run a few hundred ticks past the ticks to compare.
- Its measurement (2026-12-19, Ryujinx only, NRO `4a8f167-dirty` linked 15:41Z, decomp `a731bc4e0`; **not run on the
  console**): two runs of `assets/auto_input_vs2.example` have the same sum at all 3,256 common ticks, and the same
  memory at tick 3,560 (0 differing words in the arena, none of the 1,932 differing words of the image is the game's).
  A third run whose one change is a player 2 press at tick 3,550 has a different sum from tick 3,551. It costs 0.41 to
  0.57 ms a tick on average on Ryujinx and up to 6.5 ms (PC loaded by other builds); the console's figure is not
  measured. A first version (256 KiB slices, no racers' blocks) cost 2.1 to 3.3 ms and only saw a difference within a
  period: `effect.c`'s random state does not move during a VS race.
- Console against Ryujinx (2026-12-19, NRO `45d60f2`, decomp `a731bc4e0`, the console's memory card copied to Ryujinx, the
  same launcher settings, the VS script on both): the console's checksum costs 100 to 160 us a tick (295 us at worst), a
  page-hash sample 108 ms. The sums first differed at tick 22, but that was the checksum's own fault, not the game: each
  machine took for pointers the words that fall in its own address ranges, and Ryujinx's ranges are low
  (`0x8500000..`, `0x2_00000000..`), so it neutralised plain data (`0x0a000000`, a big-endian 10) that the console hashed
  as it is: the bytes of slices 22 to 27 were equal on both. The game also packs some 8-byte pointers 4 bytes off an
  8-byte boundary (148 words at tick 3,560), which a test of aligned words never sees. Fixed: the hash reads a 64-bit
  window at every 4-byte step, a range has a kind tag (arena 1, image 2, heap 3), and each machine checks its own ranges
  then the peer's (`net_sum_peer.txt` on the SD, a copy of the other machine's `net sum: ranges` log line, until the
  online handshake carries them). Recomputed offline from the two tick-3,560 dumps with that rule, the arena differs in
  one slice only, the light objects of `DECOMP_REQUESTS` M-161 (uninitialised `GXLightObj` words). The game's bss differs
  in the bss of REL modules not linked yet (menu leftovers on the console, zeros on Ryujinx: registration now zeroes it,
  `os_module.c`) and in a few render and audio variables (`gxData`, `FifoObj`, `fzgx_ord_tbl_pool`, `axrna_obj`, some
  `lbl_8019...`, owned by `dol/av`). They do not follow the frames drawn: two Ryujinx runs of the same NRO, one with frame
  skip off and one that left 1,382 of 3,674 frames undrawn, have the same sum at every tick. The texture objects and
  `gxData` hold GX addresses that differ by a constant (`0x6D000`, `0x93000`, the image word holding the address shifted
  right by 5): the port mapped static data on first use as the 1 MiB span around the pointer, clipped by where the kernel
  had loaded the program, so every later region's GX base followed the load address. The program image is now mapped
  whole right after the arena at start (`game_run.c`, model test in `test_gx_api.c`); not run on either machine. Still
  open: the game's GX FIFO object `lbl_8019E18C` is zero on the console and holds an arena FIFO on Ryujinx, although
  `game_main.c:196` always asks for it, and `FifoObj`, `lbl_801A6CD8` and `axrna_obj` differ on one side only; cause not
  known. Ryujinx's ranges are the same at
  every launch; the console's change. Still open for two consoles: a word in one console's arena and only in the other's
  heap is tagged differently by each (own ranges are checked first), and two 3 GB heap ranges make that likely. **The new
  hash has not run on either machine yet.**
- Second console against Ryujinx run (2026-12-19, NRO `58c621d`, decomp `4e6283bd7` with M-161, the new hash, each machine
  given the other's ranges, the console's card and settings on both): 46 of 3,300 per-tick sums differ (1,033 in the first
  run), the arena is equal at tick 3,560 (0 words), and the console's checksum costs 125 to 150 us a tick in the race
  (327 at worst). The ticks that differ at every period are the game bss slices of: the 16-byte alignment gaps between REL
  modules' bss (menu leftovers on the console, zeroed per module but not between modules: the whole span from
  `fzgx_gamebss_start` to libnx's `.bss` is now zeroed before the modules are registered, `game_run.c`); the archive
  handle table `lbl_1_bss_8B56C`, where an LP64 stride mismatch leaves the high half of a pointer under a handle
  (`DECOMP_REQUESTS` M-162); and the GX FIFO objects, `fzgx_ord_tbl_pool` and `axrna_obj` (still open). Slice 309 of the
  arena differs at ticks 961, 1,613 and 2,265 only, in the menus, and is equal again before the race.
- Third console against Ryujinx run (2026-12-21, NRO `96c52d0`, decomp `a945a2e00` with M-162, the zeroed gaps between
  REL modules' bss, the same script and setup as the second run): 34 of 3,300 per-tick sums differ, and the arena is equal
  at tick 3,560. Slices 616/617 (the REL gaps) and 634 (the archive handle table, M-162) no longer differ: both fixes hold
  on the console. Still differing: slices 632/633, 640/641 and 648/649 (the GX FIFO objects, `fzgx_ord_tbl_pool`,
  `axrna_obj` and `FifoObj`, 5 ticks each), slice 309 at the same three menu ticks, and one tick each in slices 71, 646
  and 651. The image slices of the dump that differ are the port's own renderer state (`g` of `gx_dk.c`, the ordering
  table pool, the exception stack) and some `dol` GX variables. The console faulted while it wrote the tick-3,560 dump,
  in this run and, by the same truncated files, in the second one: the Atmosphère crash report shows the game thread in
  `fwrite` of `fzgx_sh_dump` (`state_hash.c:188`, called from `det_wait`) and another thread whose exception made libnx's
  own exception entry fault while it stored `__nx_exceptiondump`, so the first fault's place is lost. Ryujinx writes the
  same dump in 145 ms; the console's write time is not known, and if it passes the watchdog's 5 s of log silence,
  `nx_watchdog.c` pauses the game thread in the middle of it. Detector: the log gives the kernel id of each of the
  port's threads (game, render, copier, keys, decode, audio out, watchdog, cpuprof) at start and before the dump, and
  dates the dump's write (`game_run.c`). (Listing every thread of the process with `svcGetThreadList` stopped Ryujinx
  1.1.1375: SVC 0x66 is not implemented there.) Its console run (NRO `f636edb`, 2026-12-21) faulted again during the
  write, and the crash report names the faulting thread: `0x4c7`, the audio output thread, not the watchdog. Its
  exception entry faulted on a plain `str` to `__nx_exceptiondump`, a variable of the image's bss. The dump handed the
  image's 27 MiB of variables to `fwrite` as they are; newlib passes a large write's buffer on, libnx's `fsdev_write`
  sends it to the FS service as an IPC buffer, and the kernel takes a buffer's whole pages away from the process for the
  call. The audio thread then faulted on its next read of `g_stop`, and the exception entry on `__nx_exceptiondump`,
  in the same pages; Ryujinx keeps the pages mapped and never faulted. Fix: the dump goes out through a 256 KiB
  page-aligned copy buffer allocated with the recording (`state_hash.c`); `test_state_hash.c` writes a dump into an
  unbuffered stream that records each buffer it receives and fails when one lies in a region (it failed on the old
  code). Confirmed on the console (NRO `825232b`, 2026-12-21): the whole dump (61,948,200 bytes) written in 3,156 ms,
  the game went on to tick 3,900 and later, and the log ends with `Shutdown complete`.
- Fourth console against Ryujinx run (2026-12-21, NRO `825232b` on both, same script and setup): 111 of 3,556 per-tick
  sums differ and 23 arena slices differ at tick 3,560, all of them in the pointer marks only (the data words are equal).
  This launch put the console's heap range at `0x1c4082000..0x289000000`, which covers Ryujinx's arena
  (`0x20001be40..0x20201be40`). A plain word that is the same on both machines, `0x20060c000` for example (two `u32`s
  read as one 64-bit window), is then the console's own heap on the console (tag 3) and Ryujinx's own arena on Ryujinx
  (tag 1 with its offset): the rule "own ranges first" gives two tags to one value as soon as one machine's range
  overlaps a range of the other kind on the other machine. In the third run the console's heap was at
  `0x776082000..`, clear of Ryujinx's ranges. These are false differences of the hash rule, not of the game. Fixed: a
  window now goes to the range of the lowest tag that holds it (arena, then image, then heap), own ranges first within a
  tag (`fzgx_sh_hash`, `state_hash.c`), so both machines class a value alike; `test_overlap` in `test_state_hash.c`
  hashes this run's words with both machines' ranges and failed on the old rule. Recomputed offline from this run's two
  dumps with the new rule, the arena differs in 0 slices (23 with the old one). Not run on either machine. Ranges of one
  tag that overlap (the two 32 MiB arenas, the two images) would still be classed by order.
- Fifth console against Ryujinx run (2026-12-21, NRO `e087ceb` on both, decomp `3443539d8`, the new rule, same script and
  setup): 34 of 3,556 per-tick sums differ, in the same slices as the third run (632/633, 640/641, 648/649, 309 at the
  three menu ticks, one tick each in 71, 646 and 651), and the arena is equal at tick 3,560. The console wrote the whole
  dump in 4,828 ms and shut down cleanly. This launch put the console's heap at `0x3e5483000..`, clear of Ryujinx's
  ranges: the run shows the new rule changes nothing where the ranges do not overlap; the overlap case itself is
  checked offline on the fourth run's dumps only.
- GX FIFO detector (the slices 632/633 and 648/649 that still differ, cause not known): in the deterministic mode each
  tick compares the bytes of the game's FIFO objects (`lbl_8019E18C`, `FifoObj`), of `avsystem.c`'s `lbl_801A6CD8`,
  `lbl_801A6CD4`, `lbl_801A6CE0`, `lbl_801A6CE4` and `lbl_801A6D30` and of the table it points to when it lies in the
  arena (the FIFOs and frame table of `avsystem.c:551-568`) with the tick before, and logs a change as `fifo watch:
  change tick N name: words` (150 lines at most), then the state of all of them every 300 ticks (`game_run.c`). A
  pointer is written as an arena or image offset (`a+...`, `i+...`) or `heap`, so the console's and Ryujinx's logs
  compare line by line. On Ryujinx (NRO with `e087ceb`'s sources): at tick 1 `lbl_8019E18C` and `FifoObj` hold arena
  FIFOs, and their read and write pointers move every tick.
- Sixth console against Ryujinx run (2026-12-21, NRO `669e8bd` on both, decomp `3443539d8`, Ryujinx 1.4.0 at the
  owner's request, same script and setup): 29 of 3,556 per-tick sums differ (slices 632/633, 640/641, 648, 309, and one
  tick each in 71, 646 and 651), and the FIFO detector's logs part at tick 2. On the console, `FifoObj`'s base, end,
  read and write pointers become 0 and `lbl_8019E18C`'s write pointer 0, with a count of `0xe66461c0`; from then on they
  hold 0 or the arena's first byte. On Ryujinx every FIFO pointer moves by exactly `0x1be40` at each save
  (`a+1e9b000`, `a+1eb6e40`, `a+1ed2c80`). Cause, read in the decomp at `3443539d8`: `GXSetCPUFifo`
  (`GXFifo.c:109-111` and `:122-124`) stores a FIFO's base, end and write pointer in the PI registers with retail's
  mask, `(uptr)p & 0x3FFFFFFF`, while `__GXSaveCPUFifoAux` and `GXGetFifoPtrs` (`:175-177`, `:182`, `:210`, `:216`)
  read them back through `FZGX_GX_CPU_POINTER`, the port's GX address map. On the host the mask keeps the low 30 bits
  of a 64-bit pointer, which is not a GX address: Ryujinx's arena at `0x20001be40` leaves `0x1be40`, a GX address inside
  the arena, so a pointer comes back `0x1be40` further on each round; the console's arena at `0x117c9ee40` leaves
  `0x17c9ee40`, outside the GX map, so it comes back NULL. Both machines hold wrong FIFO pointers, and differently. The
  fix belongs to the decomp: store `FZGX_GX_ADDRESS(p)` (the platform map the reading side mirrors) with the same
  alignment bits. Requested as `DECOMP_REQUESTS` M-165 (2026-12-21).
- Ordering table pool detector (net sum slice 641, `ord_tbl.c`'s static `fzgx_ord_tbl_pool`, cause not known): in the
  sixth run's two tick-3,560 dumps the pool's only differing words (9 of 24,576) are addresses rounded down to 64 KiB,
  low 16 bits 0 or 1, in the image or the arena (`i+da8000` on the console for `i+da0000` on Ryujinx, `i+148001` for
  `i+140001`, `a+10511c1` for `a+10441c1`): the rounding is done on the absolute address, so the value sits at another
  offset of each machine's range (the console's image started at `0x...48000` that launch, Ryujinx's at `0x8500000`).
  The detector (`game_run.c`, with `src/launcher/ord_pool.c`, which reads the decomp's `OrdTblWork` in a file of its
  own because the decomp's `types.h` and libnx declare `u64` differently) scans the whole pool at every deterministic
  tick (the game rewinds the allocator every frame, so at the retrace the earlier nodes are still there), logs each
  new such value once with its pool offset, the two words before it and the one after (48 values at most), and the
  count every 300 ticks. On Ryujinx (NRO of this change): 16 values in the menus (ticks 381 to 654) and 5 in the race
  (ticks 2,793 to 3,367), 6 to 10 such words in the pool at a time; the words before them read as pairs of floats and
  the word after as `0xffffffff`, not as `{next, drawFunc}` nodes. The scan costs about 300 us a tick on Ryujinx.
  Seventh console against Ryujinx run (2026-12-21, NRO `d1fbad4` on both, Ryujinx 1.4.0, same script and setup): 24 of
  3,556 per-tick sums differ (632/633, 640/641, 309, and one tick each in 71, 646 and 651; the console ran on to tick
  39,000 and shut down cleanly, its checksum at 149 us a tick). The 16 values the console logged appear on Ryujinx at the
  same tick and pool offset with the same neighbouring words, bit for bit; only the rounded word differs (`i+143000` on
  the console for `i+140000`, `i+da3001` for `i+da0001`, `a+d101c1` for `a+d141c1`), and the records holding them are
  0xa0 bytes apart. Ryujinx logs 3 more, real pointers that happen to fall on a 64 KiB boundary there. So the pool's
  difference is one field per record that holds an absolute address rounded down to 64 KiB, with a flag in bit 0, in
  records whose other words are equal. Writer found (2026-12-21): the records are `ObjPutNode`s
  (`include/rel/main_rel/objput_node.h:58-66`), which `objput.c:167`, `:216`, `:330` and `:368` allocate from the pool.
  Compiled for the host (devkitA64, the decomp's header) an `ObjPutNode` is 0xa0 bytes: the matrix at 0x18 (the two
  words of floats before the field), the `u16 unk_3C` at 0x48, then 6 bytes of padding, then `state` at 0x50 (its
  colour, the `0xffffffff` after the field). So the field is not an address the game rounds: its low 16 bits are
  `unk_3C` (`fn_1_7BE94()`, 0 or 1, written at `objput.c:173`, `:222`, `:336`, `:374`), and its other 6 bytes are
  padding that nothing writes. The allocator hands out pool memory as earlier frames left it (`fn_1_548AC` does not
  clear it), so those bytes keep the high bytes of a pointer an earlier allocation stored there, and pointers differ
  between machines. The game does not read padding; the bytes only make the pool differ in memory. The fix belongs to
  the decomp (clearing the block on allocation on the host, or the padding), requested as `DECOMP_REQUESTS` M-166 (2026-12-21); nothing changes in the
  port.
  Slice 640 differs in the fifth, sixth and seventh runs only at ticks 640, 1292 and 1944 (intro and menus), and is
  equal from 2596 on and in the dumps of tick 3560 (compared with the hash rule, not word by word), so a dump cannot
  show it. A detector logs it (2026-12-21): at each tick that hashes the slice, `fzgx_ns_pieces` (`net_sum.c`, the walk
  of `fzgx_ns_tick`, a piece also ending where its block ends) hashes its 128-byte pieces with the same rule and ranges,
  and `slice_watch` in `game_run.c` logs the slice's image offset and the 512 hashes, 32 to a `slice watch:` line. The
  pieces that differ between two machines' logs give the addresses, `nm` of that build's ELF the symbols.
  Eighth console against Ryujinx run (2026-12-21, NRO `e54fe6a` on both, decomp `3443539d8`, Ryujinx 1.4.0, same script
  and setup): 24 of 3,856 per-tick sums differ, at the same ticks as the seventh run (632/633, 640/641, 309, 71, 646,
  651; record `i` of `net_sum.bin` is tick `i + 1`). Slice 640 is image 0xd6cb00..0xd7cb00 (in `d1fbad4` too); its last
  0xc20 bytes are the start of `fzgx_ord_tbl_pool` (0xd7bee0, 0x30000 bytes, the rest in slice 641). Of its 512 pieces
  one differs at each of ticks 640, 1292 and 1944: pool+0x2a0..0x320 at 640, pool+0x320..0x3a0 at 1292 and 1944; none
  at 2596 and 3248, as the sums say. Those pieces hold, for 0xa0-byte records from the pool's start, the `ObjPutNode`
  padding of records 4 (pool+0x2ca..0x2d0) and 5 (pool+0x36a..0x370), so slice 640 is the M-166 pool too, not another
  cause. M-166 is fixed in the decomp at `fdd1b514c` (with M-165, 2026-12-21: `fn_1_548AC` clears each block it hands
  out); not pulled into the port yet, not checked on a machine.
  Ninth console against Ryujinx run (2026-12-21, NRO `0eb425e` on both, decomp `fdd1b514c` with M-165 and M-166,
  Ryujinx 1.4.0, same script and setup): 11 of 3,556 per-tick sums differ (24 with `e54fe6a`). Slices 632/633 (the GX
  FIFO objects) and 640/641 (the pool) no longer differ: the FIFO detector's 247 lines of the ticks both machines logged
  are equal, the pool detector finds no address-like word on the console (9 at ticks 3000 and 3900 with `e54fe6a`), and
  no piece of slice 640 differs. What still differs: slice 648 at ticks 648, 1300, 1952, 2604 and 3256, slice 309 at the
  three menu ticks, and one tick each in slices 71, 646 and 651. In the dumps of tick 3560 slice 648's only differing
  words are six of `axrna_obj` (`dol/adx/ax_rna.c:227`, 16 `AXRNAHandle`s of 0x158 bytes on the host): +0x8c and +0x9c
  of handle 0, +0x6c, +0x7c, +0x8c and +0x9c of handle 1, `3` on the console and `0` on Ryujinx. Cause not known; the
  console finished cleanly (dump in 4,881 ms, `Shutdown complete`).
  Those six words are padding (2026-12-21, offsets checked with devkitA64 on a copy of the struct's first fields):
  `AXRNAHandle` holds `SJCK input_chunks[2]` at +0x60 and `buffer_chunks[2]` at +0x80, and an `SJCK` (`ax_rna.c:15`, a
  pointer and an `int len`) is 16 bytes on LP64, so +0x6c, +0x7c, +0x8c and +0x9c are the 4 bytes after each `len`. Who
  writes them is not established. A detector logs them (`axrna_watch` in `game_run.c`): a change of a handle's `used`
  byte or of one of its four padding words, with the chunks' `len` (150 lines at most), and the handles in use every
  300 ticks, so two machines' logs show at which tick and in which handle the padding parts.
  Tenth console against Ryujinx run (2026-12-21, NRO `48562ea` on both, decomp `22d7b12f8`, Ryujinx 1.4.0, same script
  and setup): 11 of 3,556 per-tick sums differ, at the same ticks; in this build `axrna_obj` is slice 632 and `FifoObj`
  633 (the bss moved), so the 5 ticks of slice 632 are `axrna_obj`. Once the padding words are masked, the detector's
  lines agree: both machines log the same handles (0 and 1), ticks and `len` values; the console logs more changes only
  because its padding changes more often. Both hold stray padding: the console `a` in the buffer chunks from tick 382 on,
  `30000000` in the input chunks at tick 384 on both. Writer found (2026-12-21, source): `ax_rna.c:309` and `:310`
  (`axrna_transfer`) and `:339` (`axrna_flash`) assign whole `SJCK`s from locals of the function (`ax_rna.c:278-281`,
  `:321`). Nothing writes those locals' padding: the `get_chunk` of the ring buffer (`sj_rbf.c:211-233`) and of the
  memory stream (`sj_mem.c:172-193`) write `len` and `data` only, and `fn_800589BC` (`SJ_SearchTag.c:55`) copies the
  chunk into itself and writes the remainder's `len` and `data`. So the 4 bytes after `len` carry whatever the stack held
  there, which differs between machines. The fix belongs to the decomp (zeroed locals on the host, or copying `data` and
  `len` only); nothing changes in the port.
  The slice detector now watches a list (2026-12-21): slice 309 (arena+0x1350000, differing at ticks 309, 961 and 1613,
  intro and menus, in every run since the fifth; cause not known) and slice 640 (kept as the check of M-166). An arena
  slice's start is logged as an arena offset; its pieces name arena offsets, not symbols. A Ryujinx 1.4.0 run of the NRO
  of this change logged slice 309 at ticks 309, 961, 1613, 2265, 2917 and 3569, and slice 640 in between.
  Eleventh console against Ryujinx run (2026-12-21, NRO `fcdb294` on both, decomp `22d7b12f8`, Ryujinx 1.4.0, same
  script and setup, the dump at tick 961 instead of 3560): slice 309 is equal at tick 309 this time and differs at 961,
  in 17 of its 512 pieces, arena+0x135b780..0x135c280, three pieces of every four. In the dumps of tick 961 the bytes
  there are records 0x208 bytes apart (from arena+0x135b7c0) that hold pointers at 4-byte aligned offsets (the image
  pointer `fn_1_407C`, i+0x7f900 on both machines, and heap pointers), which hash alike, and one 32-bit value that
  differs, at +0x4 and +0x10c of each record: `0x435069f0` on the console, `0x081019f0` on Ryujinx. Both are the low
  half of an address in that machine's heap (`0x8435069f0` and `0x2081019f0` fall in the heap ranges), so the field
  looks like a heap pointer kept in 32 bits. Not established: which structure the records are, who writes the field,
  and whether the game reads it back as a pointer.
  Search for the writer (2026-12-21, source and link map of `fcdb294`), not found yet. Read as 64-bit values at 4-byte
  aligned offsets, each record's first 0x48 bytes hold the 32-bit field, then four pairs of an image address and a heap
  address: i+0x7f900 (`fn_1_407C`+0xb0 of `main_rel/_prolog_b.o`, the instruction after `blr x25`, its call of a task
  function, so a return address), i+0xd210b8 twice (`lbl_1_bss_D7C`) and i+0x780b6c (`__OSBusClock`); the rest is
  32-bit words that look like floats and colours. Values a function keeps in callee-saved registers, but at offsets a
  native AArch64 frame does not use (4 mod 8), and not on a game thread's stack: the port runs each game thread on a
  host stack and ignores the one the game gives (`os_thread.c:363`). Next step: find which allocation holds
  arena+0x135b7c0 and who fills it.
  The port's arena allocator does not hand it out: in the Ryujinx log of that run the only large `OSAllocFromArenaLo`
  block is arena+0x2e40 (0x249ee4 bytes), and the game takes the rest through `OSSetArenaLo` / `OSSetArenaHi` for its
  own heaps. An allocation detector (`src/debug/alloc_watch.c`, 2026-12-21, game NRO only: the heapcheck link wraps the
  same functions in `heap_check.c`) wraps the game's allocators `fn_80009830` (heap, size, file, line) and `fn_80008E34`
  (heap, size) and, in the deterministic mode, logs a block that overlaps arena+0x135b7c0..+0x820 with the tick, heap,
  size, offset, the file and line passed and the frame chain: `fn_80009830`'s only callers are the main_rel wrappers
  `fn_1_45D0` and `fn_1_4630`, so the chain, not the direct caller, names the code that asked. `game_state.h` gives
  it the arena base, the tick and whether the net sum runs.
  Twelfth console against Ryujinx run (2026-12-21, NRO `2d79f3e` on both, decomp `9e803249d` with M-168 and M-169,
  Ryujinx 1.4.0, the dump at tick 961): M-169 checked, the `axrna_obj` detector logs 0 in every padding word on both
  machines and no per-tick sum of the first 856 ticks differs (tick 632, `axrna_obj`, did before). Slice 309 still
  differs at tick 961 in the same 17 pieces. The allocation detector logs the same blocks at the same ticks on both
  machines: heap 1, 0x6590 bytes at arena+0x135b700 at tick 374 (`avline.c:288`, 100 `AvLine`s of 0x104 bytes), then
  heap 1, 0x16e3dc0 bytes at arena+0x6e0400 at tick 675 (`sel.c:2015`, `lbl_10_data_578`, all of heap 1 but 0x10000,
  handed to `fn_1_46BA0` before `vehicle/vehicle_sel.arc.lz` is loaded), and the console a third at tick 1438
  (`sel.c`, the tag `0x16AD`). At tick 961 the differing records lie in `sel.c`'s block, at its offset 0xc7b3c0; an
  `AvLine` holds no pointer (two `u16` and 16 vertices of three floats and a colour) and its period is 0x104, not
  0x108, so the avline array did not write them. `fn_80009830` does not clear what it hands out, so the bytes are
  either written by `sel.c`'s user of the block or left by an earlier user of that memory; which one is not
  established.
  The slice detector watches slice 71 too (2026-12-21): arena+0x470000, which differs once in the runs of `e54fe6a`,
  `0eb425e` and `48562ea`, at tick 2027 (its fourth pass, in the race), and was not reached by the runs that stopped at
  tick 961. Cause not known; a dump at tick 2027 (`state_hash` `2027 2027`) covers it.
  Thirteenth console against Ryujinx run (2026-12-21, NRO `14ac030` on both, decomp `9e803249d`, Ryujinx 1.4.0, the dump
  at tick 2027): 4 of 2,056 per-tick sums differ, ticks 961 and 1613 (slice 309, the same 17 pieces, M-170), 1950
  (slice 646) and 2027 (slice 71). Slice 71 is equal at ticks 71, 723 and 1375 and differs at 2027 in one piece,
  arena+0x47a680..0x47a700. In the dumps of tick 2027 that piece starts with ASCII names (`..._rainbow_phenix_...`,
  `steem1_r`) and its differing bytes are at arena+0x47a6c0..0x47a6f8 (and +0x47a718, +0x47a738 just after): words
  that look like addresses of each machine (a 4 on the console where Ryujinx has a 2, as in the high halves of their
  arena and heap addresses) but are not stored as little-endian 64-bit pointers. Which allocation holds them and who
  writes them is not established; the allocation detector watches only slice 309's window. It now watches a list (2026-12-21):
  slice 309's window and arena+0x47a680..0x47a740.
  Fourteenth console against Ryujinx run (2026-12-21, NRO `8bf8644` on both, the dump at tick 2027): the allocation
  detector logs the same blocks at the same ticks on both machines up to tick 2165. Around arena+0x47a680 heap 1 hands
  out, in turn, `som.c` 0x8000 at tick 7, `sound.c` 0x78480 at 10, `objput.c` 0x4da80 at arena+0x460100 at 374,
  `sound.c` 0x44b220 at arena+0x46c620 at 675, then at the same tick `sel.c` 0xcf90 at arena+0x46d960 (the tag 682 is
  `sel.c:1973`, `lbl_10_bss_49380`, 41 `Car`s of 0x510 bytes on the host, `sizeof(Car)` checked with devkitA64 and
  gdb), which is the block alive at tick 2027. The differing bytes are in its last `Car` (index 40, at
  arena+0x47a3e0), at +0x2e0..+0x314: inside `CarJoint unk_208[10..13]` (`car_types.h:181-184`, a `Vec3` and 8 bytes
  of padding, 20 bytes, of which the game reads the vector), where a 64-bit host address cannot be a field. They read
  as addresses of each machine with the high half byte-swapped. `Car.parts` (+0x338) points to the same arena offset
  on both machines and hashes alike. Who wrote those bytes is not established: `fn_80009830` hands the array out
  uncleared (M-170) over memory that `objput.c`'s and `sound.c`'s blocks used before, so they may be stale, and M-170's
  fix would then remove them too.
  The slice detector watches slice 646 too (2026-12-21): game bss, image 0xdccb00..0xddcb00 in `8bf8644`, which
  differs at tick 1950 (its third pass, in the race) in all five runs that reached it (`e54fe6a`, `0eb425e`,
  `48562ea`, `14ac030`, `8bf8644`), and at no other tick. Cause not known; a dump at tick 1950 covers it.
  Fifteenth console against Ryujinx run (2026-12-22, NRO `10962d2` on both, decomp `047814407` with M-170, Ryujinx
  1.4.0, the Switch's `config.ini` and memory card copied to Ryujinx, the dump at tick 1950): 2 of 2,056 per-tick sums
  differ, ticks 1950 (slice 646) and 2027 (slice 71). Slice 309 no longer differs at ticks 961 and 1613, so M-170 is
  checked on the console. Slice 71 still differs at tick 2027 in the same piece, arena+0x47a680..0x47a700 (open). In
  slice 646 four pieces differ, image 0xdd6180..0xdd6380: the first four `FontDrawPacket`s of `sprite.c`'s buffer
  `lbl_1_bss_4E6D0` (0x400 packets of 0x68 bytes on the host). In each, `vertex_callback` (+0x58) holds a 32-bit value
  with a zero high half (0x6029f4c0 on the console, 0x081034c0 on Ryujinx), and `unk_54` with the padding after it
  (+0x60) holds an image address 0xb0 bytes into `fn_1_407C`, not a function start: it reads like a return address left
  on a stack. The other differing words of the slice in the dumps are high halves of pointers that the hash recognises.
  Who builds these packets is not established: the template `lbl_1_rodata_26F8` is 0x68 bytes with zeros there, and the
  packets' z (160) and flags (0xa before the bits `fn_1_4FC50` adds) do not match `fn_10_12C14` (`sel_b.c:3575`, z 0.4).
  A caller probably passes a stack packet whose last 16 bytes it never sets.
  The first Ryujinx run of this check used Ryujinx's own card and settings (16:9, EFB 2, frame skip off) and was
  discarded: comparison runs now copy the Switch's `config.ini` (keeping Ryujinx's `disc` line) and memory card to
  Ryujinx first, and the `launch:` lines of both logs must match.
  A packet detector (`src/debug/packet_watch.c`, 2026-12-22, game NRO only) wraps `fn_1_4FC50` and `fn_1_4F734`: in
  the deterministic mode it logs, once for each caller, a packet whose `vertex_callback` is neither 0 nor an image
  address, with the 16 bytes at +0x58, flags, z, format, size and the frame chain. All 15 calls of `fn_1_4FC50` go
  through it; 30 calls of `fn_1_4F734` inside `sprite.c` do not.
  Sixteenth console run (2026-12-22, NRO `ac58fc0` on the Switch alone, the same VS script): the packet detector logs
  one caller, at tick 1680: `fn_1_4FC50` from `fn_1_8D3F8` (`car.c:9705`), from `fn_1_13A460` (`sel_static_disp.c`),
  whose local packet `struct fn_1_13A460_Loc` is 0x58 bytes (retail size) while `fn_1_4FC50` copies 0x68: 16 bytes
  past it on the stack go into the buffer. Requested as M-173 (end the struct with `FONT_PACKET_HOST_TAIL`).
  Seventeenth console run (2026-12-22, NRO `da1d08b` with decomp `85cdaeea0`, the same VS script, against Ryujinx
  1.4.0 with the Switch's `config.ini` and memory card, both run to tick 4500, dumps at tick 1950): of the 4,456 ticks
  both recorded, two differ: 2027 (slice 71, the piece at a+47a680, still open) and 2607 (slice 651, the last slice of
  the game's bss; equal at ticks 651, 1303, 1955, 3259 and 3911; not watched yet, cause open). Slice 646 is equal at
  tick 1950 and the packet detector logs nothing: M-173 is checked on the console. Slice 309 is also equal during the
  race (ticks 2265, 2917 and 3569). The slice detector watches slice 651 too (2026-12-22): its pieces at tick 2607 in
  two logs give the differing addresses, and nm the symbols.
  Eighteenth console run (2026-12-22, NRO `95e4d24`, the same setup; the console run ended at tick 4232): again ticks
  2027 (slice 71, the same piece) and 2607 (slice 651) differ, and no other. In slice 651 one piece of 128 bytes differs,
  `ranking_entries`+0x38..+0xb8 (`RankingEntry`, 0x58 bytes on the host): the end of entry 0 and all of entry 1, which
  hold the 0x1c bytes that `fn_1_1566F8` (`ranking.c:823`) copies from `game.c`'s stack `RacerStatus` (`game.c:4430`)
  once a frame for each racer. `RacerStatus` is 0x1a bytes of fields padded to 0x1c, and its `else` branch sets
  `unk_0` only: stale stack bytes may be copied there. Not established which bytes differ: a dump at tick 2607 shows them.
  Nineteenth console run (2026-12-22, NRO `95e4d24`, the same setup, dumps at tick 2607): again only ticks 2027 and 2607
  differ. In `ranking_entries`, only entry 0's `unk_34` + 4..+0xc differ, `RacerStatus.unk_4`..`unk_C` of `fn_1_32A40`
  (`game.c:4373`), whose `else` branch (`game.c:4428`) sets `unk_0` alone: they hold stale stack bytes, the high half of a
  host pointer (0xb on the console, 0x2 on Ryujinx, a Ryujinx heap address) and the address of `lbl_1_bss_6D84A` (the
  same image offset on both, unaligned). Established: host pointers left on the stack reach the copy. Requested as M-176
  (set the whole `RacerStatus` on the host).
  An arena detector (`arena_watch` in `game_run.c`, 2026-12-22) watches slice 71's differing piece, arena+0x47a680..
  0x47a740: each deterministic tick compares it with the tick before and logs a change with the tick, the game mode and
  each 8-byte word that changed, raw (`arena watch:` lines, 64 changes at most). Two machines' logs give the tick of the
  write that makes slice 71 differ at tick 2027.
  Twentieth console run (2026-12-22, NRO `968f14c` with decomp `42d454bf0`, the same VS script, against Ryujinx 1.4.0
  with the Switch's `config.ini` and memory card, dumps at tick 2607): of the 3,952 ticks both recorded, only tick 2027
  (slice 71) differs. Slice 651 is equal at tick 2607: M-176 is checked on the console; slices 646 and 309 stay equal,
  and the decomp's `memcard.c` and `name_entry.c` stack fixes move no sum. The arena detector logs the same ticks on both
  machines (9, 11, 375, 676, 1390, 2161, 2166); only words written at tick 1390 differ, at `Car` 40 +0x2e0, +0x2e8, +0x308
  and +0x310 (and two plain heap pointers, +0x338 and +0x358, which the hash recognises). At that tick `fn_10_924C` (`sel.c`) loads the 41 machines from `vehicle/vehicle_sel.arc`, and `fn_1_80294`
  (`car.c`) copies each one's `.fmi` into its `Car` through `fn_1_12A7C4(fmi, car, 0x320)`, which copies 0x320 bytes
  whatever the file's length. The `.fmi` files are 0x2a0..0x2dd bytes (measured on the owner's disc); the last one of
  the archive, `Car` 40's, starts 0x2e0 bytes before the end of the archive's block, so the copy reads 0x40 bytes past the
  block: host heap addresses of each machine, whose high half the joint swap (`fzgx_fmi_swap`, joints 11..13) then
  byte-swaps. Established; requested as M-177 (copy the file's length and zero the rest on the host).
  Twenty-first console run (2026-12-23, NRO `6b02af7` with decomp `818ad51fc`, the same VS script, against Ryujinx 1.4.0
  with the same NRO and the Switch's `config.ini` and memory card, dumps at tick 2607): none of the 3,151 ticks both
  recorded differs, the first run of this script with no difference. Slice 71 is equal at tick 2027: M-177 is checked on
  the console. In the two dumps every word of the arena, the game's data and the game's bss that differs is a host
  pointer, to the same offset when it points into the arena or the image; the other differences are in the port's own variables. This covers one
  script of about 53 seconds of game time, a console against an emulator, and what the sums and dumps hold: the arena
  and the game's variables, not the port's heap, and a pointer into the heap only as "a heap pointer".
- A whole race (2026-12-23, `assets/auto_input_vs_race.example`, first on Ryujinx 1.4.0 only, then on the console, below): a script
  presses buttons and cannot steer (a machine whose player only held A for 32,100 ticks stayed against a wall of the
  first lap), and a ghost cannot drive one either: it holds positions and angles, not the pads. The script word `CPU`
  (`src/launcher/cpu_drive.c`) therefore hands the players' machines to the game's own computer driver, with
  `fn_1_8D894`, the function the game itself calls for a machine that crosses the line, from the callback each machine's
  input step ends with. The game's debug switch for the same handover (`lbl_1_bss_6D820` and X on port 2) is left alone:
  while it is on, A on port 2 writes a `lineNN.bin` file. Both machines are handed over at tick 3239, finish the three
  laps of Fire Field by tick 15,000 or so, and the script quits to SELECT MODE (loaded before tick 16,200) with no real
  button pressed and no guest fault; the run goes on to tick 17,356. Two runs whose scripts differ only after the finish
  have the same sum at the 16,067 ticks before the first press that differs. A real controller's buttons add to the
  script's: leave it alone during such a run.
  Twenty-second console run (2026-12-23, NRO `90117c1` with decomp `e918c15a7`, this script, against Ryujinx 1.4.0 with
  the same NRO and the Switch's `config.ini` and memory card, dumps at tick 13035): the console plays the whole script,
  17,755 ticks, and the game returns 0. Of those 17,755 ticks, all recorded on both sides, 17,735 have the same sum, and
  each sum holds the racers' blocks whole: the race is the same on both. The 20 others are the ticks of slice 319 while
  the race runs (3579 to 15967, every 652). In the dumps, the only words of the arena, the game's data and the game's bss
  that no pointer to the same place explains are 49 copies of one stack address in that slice, in the pool of lines the
  effects draw (`lbl_1_bss_6C840`): `fn_1_581AC` copies 16 vertices from a 12-entry stack array. The game draws the 12
  only; requested as M-178. This is still a console against an emulator, one script and one course.
- CPU pilot (2026-12-23, debug option `cpu_pilot`, asked by the owner): the Switch's L, which no GameCube button uses,
  hands that player's machine to the computer driver and back. `cpu_drive.c` does it from the same callback: a press
  toggles the port's wish, the machine goes over with `fn_1_8D894` at its next input step, and comes back through
  `fn_1_8DAB4`, the game's own give-back. That one returns every port's machine at once, so the others that the computer
  drives (another pilot, a player who finished) are handed over again in the same call. A finished machine never comes
  back, and a machine driven from a recording is never taken. A press counts only while the port's machine takes input
  steps (not in a pause or on the results) and lasts one race: the game calls the same give-back at a retry, a quit and
  the race's end, and a machine found back in its player's hands clears the port's choice. The level is one object for the whole race
  (`lbl_1_bss_7AC64`), so the link wraps the driver's setup and step (`fn_1_C487C`, `fn_1_C4ABC`, `--wrap`; the task's
  function pointer is the wrapper too, checked in the ELF) and puts the top level (3, or 7 in the story mode) in it only
  while the pilot's machine runs. The rates come from the decomp's `enemy_ctrl.c` at build time
  (`gen_cpu_rates.py`). Off in the deterministic mode, which two machines playing together need. Checked on Ryujinx 1.4.0 with a script in a two-player VS. BATTLE (both players given over, player 1 taken back and given again: the label, the given-back machine stopped at 0 km/h for want of input, no guest fault). A second run, on the heapcheck build, retries the race and then quits with player 1 piloted: each time the machine comes back to the player and is not taken again until the next press, no heap report and no fault. First console run (2026-12-24, PAL NRO `20b3e27`, the owner): L gave the machine over and took it back, but a Grand Prix finished under the pilot never ended (no result screen, Continue only closed the pause menu). The status callback (`fn_1_32A40`) reads the machine's port before it counts a finished player, and the pilot's machine carried -1. `cpu_drive.c` now wraps `fn_1_835E0`, which registers that callback (`--wrap`), and shows the pilot's port during the call until the finish is processed; the player's ranking entry is kept up during the race the same way. Reproduced, then checked, on Ryujinx 1.4.0 with a Grand Prix script (USA): with `20b3e27` the finish camera is still up 75 s after the finish; with the fix the result screen comes (no button pressed past it). The script word `CPU` is left as it was: a race it finishes is not counted either, and the test scripts leave it with Quit. Checked on the console (2026-12-24, PAL NRO `cf597e4`, the owner): a Grand Prix of five races with the pilot on in each; it finished races 2 to 5 (no L press before the label went), each next race loaded, the winning screen (mode 14) came, and the game returned 0. Race 1 was taken back with L. The USA NRO of that commit has not run on the console, and the top level's effect on the lap times is not measured.
- Not covered yet: a save during the session, other courses and modes, custom parts, two different consoles (two runs of one machine share its CPU and its build). The page hashes cost 480 to 590 ms a sample on Ryujinx: a
  diagnostic, not a netplay check.

### The online session (step 2)

Lockstep with an input delay: at tick T each console queues its own controller for tick T + `delay` (2 by default, set by
the host) and plays T with what both queued for it. Ticks 1 to `delay` are played with both controllers at rest. An
online session turns the deterministic mode on; nothing else than the controllers crosses the network while the game
runs. One controller per console: the host is player 1, the guest player 2 (the gateway and one player per screen: step 3, below).

| File | Role |
|---|---|
| `src/platform/net/net_session.c` | the protocol, with no socket, clock or thread: handshake, shared card, lockstep, checksums |
| `src/platform/net/net_udp.c` | one UDP socket and one peer (port 41990); the guest's socket is connected and uses `recv`, since Ryujinx 1.1.1375 stops at a `recvfrom` that returns an address |
| `src/platform/net/net_play.c` | what the launcher and the game call; the wait for the other console's controller |
| `src/launcher/net_lobby.c` | the console's network, its identity, the card shared by the host and the guest's copy of it |
| `src/tools/net_peer.c` | a host or a guest without a game, on the PC, to try one console or the gateway alone (`make $BUILD_DIR/tools/net_peer`) |
| `src/tools/gateway.py` | a host for two consoles that both join it; records their controllers and checksums |
| `src/tools/gateway_ui.py` | the gateway's curses screen: status, pads, sync and log views; it only reads |
| `src/launcher/one_view.c` | one player per screen: the camera layout and the display of the console's own view |

- Meeting (`main.c`, `meet_online`): the launcher's "Online" row is Off, Host or Join (A types the host's address on the
  system keyboard); config keys `online` (`off`, `host`, `join`), `online_address` (`a.b.c.d` or `a.b.c.d:port`) and
  `online_delay` (1 to 10). Start then opens the session and a screen shows where it is at; B gives up. The guest is
  refused, with the reason on its screen, unless both have the same build line (link time included), disc ID and
  revision, and the same `auto_input` file. It takes the host's refresh rate, Wide Screen option, audio setting, delay and
  memory card: the card comes in pieces of 1 KiB, is checked by CRC-32 and is written to `online_card.raw`, never over the
  guest's own. No card is written during the session (the deterministic mode).
- Starting: a console knows where its memory lies only once its game is laid out, so the two exchange the checksum's
  pointer ranges (`net_sum_peer.txt` did it by hand) just before the first tick, each waiting for the other's (90 s at most).
- Each tick: `pad.c`'s sample goes to `fzgx_np_exchange` (`fzgx_pad_set_exchange`), on the main game thread, in the retrace
  hook. It queues this console's controller, sends every one the other has not acknowledged, and waits. While it waits
  it repeats its packet every 15 ms, so a lost packet costs a few milliseconds, and still serves Minus and HOME. The
  game on the console that is ahead waits for the other one: the pair runs at the pace of the slower. Rumble of this
  console's port goes to its first controller. Of an `auto_input` script each console sends only its own port's buttons,
  so both can hold the same script.
- End: a console that leaves says goodbye, one that is silent for 15 s is given up. The other one plays on alone, the
  missing player's controller unplugged.
- Checksums: every packet carries the last 16 ticks' `net_sum.c` sums; a tick that differs is logged with its slice
  (`online: tick N differs`), the game goes on. Every 600 ticks the log says how long this
  console waited and how many sums were compared.
- Tests: `test_net_session` (a link that loses 20 % of the packets, repeats and reorders them, noise, forged packets,
  refusals, silence; sixteen deliberate faults put in the protocol are each caught), `test_net_play` (two processes over
  127.0.0.1, with a stranger sending all along), `test_pad` (the exchange), `test_launcher`, `test_menu_view`, `test_arena`.
- First runs (2026-12-23, Ryujinx 1.4.0 as the guest of `net_peer` on the same PC, a build of this change with the decomp
  `e918c15a7`; **not run on the console, and not between two games**): the 2 MiB card arrives in about 2 s, both sides are
  ready 1 s later, and the VS script's buttons, player 1's from the PC and player 2's from the emulator, lead to the
  two-player race. Two such runs have the same checksum at the 4,156 ticks both files hold. In the second one the host left
  at tick 4,239 of the race: the game logged it and played on past tick 5,100. No checksum was compared between the two
  sides, since `net_peer` has no game.
- First session between two games (2026-12-24, NRO `8fb59c3`, decomp `69f61a34d`, `assets/auto_input_vs_race.example`; the
  owner's Switch as host, Ryujinx 1.4.0 on a PC of the same network as guest): the whole VS race and back to SELECT MODE.
  The Switch left at tick 16,685 and both logs have it at that tick. Ryujinx is the slower one: the Switch waited at
  most ticks. Of the 16,685 sums both `net_sum.bin` hold, 550 differ, always in the same 28 slices and never because of the
  racers (they are in every sum, and the sums between those slices are equal). Slice 319 is equal at its 26 ticks: M-178 is
  fixed. The log lists the first 200 differing ticks only, the files have them all.
- Cause of the 550: the arena was aligned to 32 bytes only, and the game rounds the arena's end down to 0x1000
  (`_prolog.c:838`), so the size of its heap depends on where the C library put the arena. It was at `...a40` on the Switch
  and at `...9e0` on Ryujinx: the first big allocation (`sel.c:749`) had 0x16e41c0 and 0x16e4220 bytes, 0x60 apart as the
  two addresses are. The Switch had `...e40` in the five runs compared before it, with the
  same size as Ryujinx in the last one. The arena now starts on a page (`arena.h`, `ARENA_ALIGN`; `test_arena` fails with 32).
- Second session (2026-12-24, NRO `bed9393` with the arena on a page, same decomp, script, machines and roles): no checksum
  differs. The Switch's log has 17,222 ticks compared and 0 differing, and the two `net_sum.bin` are equal at all their 17,056
  common ticks, the whole race and the return to SELECT MODE included; all 550 came from the arena. Ryujinx was stopped after
  the race: the Switch logged that the other side no longer answers at tick 17,226 and played on alone past tick 22,000.
- Not done at this step: more than one player per console, a message in the game when
  the other console leaves (the log only), a session over the Internet (the host's UDP port 41990 must reach it), rollback.

### The gateway and one player per screen (step 3)

- Protocol 2 (`net_session.c`): the welcome carries the console's player number and `one_view`; a gateway holds a console that has
  the card with `WAIT` packets until the other has it too, and refuses a third one. A console that hosts gives its guest number 2.
- `src/tools/gateway.py` is the host for two consoles that both join it: it gives the card and the settings, relays the `READY` and
  `INPUT` packets, and writes what they carry: every controller of every tick and both sides' checksums, in the format of
  `net_sum.bin`. `tests/test_gateway.py` runs it with two consoles that are the real protocol code (`net_peer join`), once over a
  line that loses and reorders their input packets: the records have no gap (a console takes ticks in order only, and the
  gateway reads every packet before the other console gets it). Its screen (`gateway_ui.py`) is drawn every 100 ms (5.6 ms at
  worst, Windows Python 3.13 with `windows-curses`) and reads the keys every 20 ms: read at each packet, they slowed the relay.
- One player per screen, after FZGX-Native's `views.c` (CC0): while there are racers, a stacked or side-by-side layout of two views
  becomes the game's four quarters (`one_view.c`), which have the screen's shape, the same on both consoles. The renderer shows the
  console's quarter on the whole screen and draws the other without writing anything (`fzgx_fr_one_view`, `gx_frame.c`); a
  stretched viewport that would start off screen becomes the whole screen. The display is changed for its drawing only and put
  back (`--wrap` of `fn_1_5948`, `fn_1_627C`, `fn_1_4FD64`). Alone, in the deterministic mode, a file `one_view` (0 or 1) on the SD
  picks a view, to compare two runs.
- Measured on Ryujinx 1.4.0 with the VS script (2026-12-27): two runs of one build, one per view, have no differing checksum at the
  9,856 ticks both hold (the second stopped at the time limit under the GDB stub; not a whole race). Ryujinx lost its GPU
  (`ErrorDeviceLost`) in the run of view 2 of each of two earlier builds; a counter then showed viewports starting at x -640 (216 states).
  With those replaced and the other view no longer drawn with an empty scissor, a whole race of view 2 ran without a fault; which
  of the two was the cause is not established. Through the gateway a game joined as player 1 with `net_peer` as player 2: 17,661
  ticks recorded, and the gateway's `net_sum_p1.bin` equals the game's `net_sum.bin` at the 17,356 common ticks (`net_peer`'s own
  checksums are made up, so every tick is reported different).
- Open: after the race, the whole of SELECT MODE, background included, is drawn in the top left quarter of the screen. The
  game's camera layout is then its single view, so the layout change is not left behind; whether the split screen does the same
  has not been looked at, nor a second race of the same session. The PAL NRO builds and was not run.
- On the console (2026-12-27, build `6f5ce6a`, USA): the gateway on a PC (Windows Python), a Switch as player 1 and Ryujinx 1.4.0
  on that PC as player 2. The gateway's two checksum files, the Switch's and Ryujinx's `net_sum.bin` agree on all 7,116 ticks
  they all hold. The game got about 58 of its 60 ticks a second over the session; the Switch, the faster of the two, did the
  waiting (up to 4.9 s in all over 600 ticks), and drew 34 to 60 frames a second in the race (median 55; Ryujinx 26 to 57,
  median 41). The session was quit from the Switch some
  70 s into the race, so the finish and the menu after it were not reached; player 2 pressed little. No fault on either side.

## Display and timing

- Output 1280×720, deko3d swapchain of three images with `presentInterval = 1`: 60 Hz by default. (Two images made the display copy's `dkQueueAcquireImage`, called while recording, wait for the flip of the image on screen: a frame whose recording and GPU time passed one retrace together then took two, a game stuck at 30 fps with the CPU and GPU half idle; the owner saw 60 fps only in the cockpit view, 2026-12-04.) A PAL disc runs
  in its 60 Hz mode (EURGB60) unless the user picks 50 Hz in the launcher.
- 16:9 by default: perspective projections are scaled by 0.75 horizontally ((4/3)/(16/9)) in the
  vertex shader and the picture fills the screen; orthographic drawing (HUD, menus) is stretched.
  A launcher option restores 4:3. The renderer has the switch (`fzgx_dk_set_wide`); the launcher
  setting reaches it once the game runs.

## Switch rules this code follows

From `.claude/rules/switch-homebrew.md`: build trees on ext4 (`BUILD_DIR`), `-fsigned-char`,
`armGetSystemTick` only (never `cntvct_el0`), application mode required, one process-wide log
writer plus `svcOutputDebugString`, deko3d suballocation from a few large memory blocks, two
frames in flight, fences with timeouts, scissor always set, RGBA8 instead of RGB565/RGB5A1 render
targets, uam run under `setarch -R` with its control words rewritten before use.
