# FZeroGX-nx top-level build.
#   make test     host tests (gcc, sanitizers)
#   make check    verify the vendored decomp is untouched
#   make probe    re-run the LP64 probe (plain and with src/compat) and refresh docs/DECOMP_REQUESTS*.md
#   make compile-game  compile every decomp C source with devkitA64 GCC, failures sorted by cause
#   make link-game     link-level analysis of those objects (duplicates, undefined references)
#   make abi-check     declarations that disagree across files (GCC LTO type merging), by danger
#   make nro      Switch build: $(BUILD_DIR)/nx/fzerogx.nro (DEBUG=1 links the validating deko3dd)
#   make game-nro the same with the decomp's game linked in: $(BUILD_DIR)/nx/fzerogx_game.nro
#   make trace-nro TRACE_FUNCS="f g" the game NRO with calls to f and g traced (fzerogx_trace.nro)
#   make heapcheck-nro the game NRO with OSCheckHeap after every heap operation (fzerogx_heapcheck.nro)
#   make shaders  compile the deko3d shaders (uam, devkitPro) into $(BUILD_DIR)/shaders
#   make spec-keys LOGS="a.log crash/fzerogx.log*"  (patterns allowed) merge the TEV and XF keys a run logged into TEV_KEYS and XF_KEYS;
#                 the next NRO build compiles one specialised shader per key (src/tools/tev_spec.py); LOGS also takes the
#                 keys files the console writes (sdmc:/switch/fzerogx/shaders/*_keys_new.txt)
#   make spec-sd    packs of the keys the NRO's packs lack, to copy to sdmc:/switch/fzerogx/shaders/
# Build trees go to BUILD_DIR, on ext4 by default: building on /mnt/c (9p) is several times slower.

BUILD_DIR   ?= $(HOME)/build/fzero-gx-port
FZGX_DECOMP ?= $(CURDIR)/third_party/fzero-gx-decomp
export FZGX_DECOMP
# The game version the decomp's code is compiled for. Only GFZE01 is a supported build; GFZP01 is an experiment
# (BUILD_DIR of its own, USA_GAME = the compile-game tree of a GFZE01 build, whose objects fill in what PAL has no C for).
FZGX_VERSION ?= GFZE01
USA_GAME     ?=
# dolphin/hw_regs.h includes sdk_addresses.h, which the decomp's configure.py generates from its
# linker script; the port generates the same header into the build tree.
SDK_ADDR    := $(BUILD_DIR)/include/sdk_addresses.h
DECOMP_INC  := -I$(FZGX_DECOMP)/include -I$(BUILD_DIR)/include
CPU_RATES   := $(BUILD_DIR)/include/cpu_rates.h
# The port's own sources include the decomp's headers like any other (with -Werror since M-029).
DECOMP_SYS  := $(DECOMP_INC)

HOST_CC     ?= gcc
HOST_CFLAGS := -std=c99 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined
HOST_GNU_CFLAGS := $(subst -std=c99,-std=gnu11,$(HOST_CFLAGS))

.PHONY: ui-preview bench-gx-decode all test check probe compile-game link-game abi-check nro game-nro trace-nro heapcheck-nro shaders spec-keys spec-sd clean

all: check test nro

$(SDK_ADDR): $(FZGX_DECOMP)/config/$(FZGX_VERSION)/ldscript.tpl src/probe_build.py
	python3 src/probe_build.py --decomp $(FZGX_DECOMP) --version $(FZGX_VERSION) --sdk-addresses $(@D)

$(CPU_RATES): $(FZGX_DECOMP)/src/rel/main_rel/enemy_ctrl.c src/tools/gen_cpu_rates.py
	python3 -I src/tools/gen_cpu_rates.py $(FZGX_DECOMP) $@

# Everything compiled against the decomp's headers waits for it.
$(addprefix $(BUILD_DIR)/tests/,test_card_api test_compat test_cpu_drive test_os test_os_module test_os_mmu test_os_thread test_os_sdk \
    test_dvd_asan test_dvd_tsan test_vi_asan test_vi_tsan test_gx_gp test_pad \
    test_ar_asan test_ar_tsan test_ax_asan test_ax_tsan): | $(SDK_ADDR)

check:
	@sh src/tools/check_third_party.sh

$(BUILD_DIR)/tests/test_memcard: src/platform/card/gcmc.c src/platform/card/gcmc.h tests/test_memcard.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -Isrc/platform/card src/platform/card/gcmc.c tests/test_memcard.c -o $@

$(BUILD_DIR)/tests/test_gci_import: src/tools/gci_import.c src/platform/card/gcmc.c src/platform/card/gcmc.h tests/test_gci_import.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -Isrc/platform/card src/platform/card/gcmc.c tests/test_gci_import.c -o $@

# gci_import: a .gci save into a memory card image (see the header of src/tools/gci_import.c)
$(BUILD_DIR)/tools/gci_import: src/tools/gci_import.c src/platform/card/gcmc.c src/platform/card/gcmc.h
	@mkdir -p $(@D)
	$(HOST_CC) -std=c99 -O2 -Wall -Wextra -Isrc/platform/card src/tools/gci_import.c src/platform/card/gcmc.c -o $@

$(BUILD_DIR)/tests/test_ghost_probe: src/launcher/ghost_probe.c src/launcher/ghost_probe.h tests/test_ghost_probe.c
	@mkdir -p $(@D)
	$(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -Isrc/launcher $(DECOMP_INC) \
		-include src/compat/mwcc_intrinsics.h src/launcher/ghost_probe.c tests/test_ghost_probe.c -o $@

$(BUILD_DIR)/tests/test_cpu_drive: src/launcher/cpu_drive.c src/launcher/cpu_drive.h tests/test_cpu_drive.c $(CPU_RATES)
	@mkdir -p $(@D)
	$(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -Isrc/launcher $(DECOMP_INC) \
		-include src/compat/mwcc_intrinsics.h src/launcher/cpu_drive.c tests/test_cpu_drive.c -o $@

$(BUILD_DIR)/tests/test_launcher: src/launcher/config.c src/launcher/discscan.c src/launcher/config.h \
                                  src/launcher/discscan.h src/compat/fzgx_debug.c src/compat/fzgx_debug.h tests/test_launcher.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -D_DEFAULT_SOURCE -Isrc/launcher -Isrc/compat src/launcher/config.c src/launcher/discscan.c \
		src/compat/fzgx_debug.c tests/test_launcher.c -o $@

$(BUILD_DIR)/tests/test_card_api: src/platform/card/gcmc.c src/platform/card/card_api.c \
                                  src/platform/card/gcmc.h src/platform/card/card_port.h tests/test_card_api.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_GNU_CFLAGS) -Isrc/platform/card $(DECOMP_INC) \
		src/platform/card/gcmc.c src/platform/card/card_api.c tests/test_card_api.c -o $@

$(BUILD_DIR)/tests/test_compat: src/compat/mwcc_intrinsics.h src/compat/fzgx_platform.h \
                                src/compat/fzgx_platform.c src/compat/mwcc_frsqrte.c tests/test_compat.c $(SDK_ADDR)
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_GNU_CFLAGS) -Isrc/compat $(DECOMP_INC) src/compat/fzgx_platform.c src/compat/mwcc_frsqrte.c \
		tests/test_compat.c -lm -lpthread -o $@

# Platform code is tested as game code is built: compat header force-included, decomp headers.
$(BUILD_DIR)/tests/test_os: src/platform/os/os_core.c src/platform/os/os_port.h src/compat/fzgx_platform.c \
                            src/compat/mwcc_intrinsics.h tests/test_os.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_GNU_CFLAGS) -include src/compat/mwcc_intrinsics.h -Isrc/compat -Isrc/platform/os \
		$(DECOMP_INC) src/compat/fzgx_platform.c src/platform/os/os_core.c tests/test_os.c -o $@

$(BUILD_DIR)/tests/test_os_mmu: src/platform/os/os_mmu.c src/platform/os/os_core.c src/platform/os/os_port.h \
                                src/platform/gx/gx_addr.c src/platform/gx/gx_addr.h src/compat/fzgx_platform.c \
                                tests/test_os_mmu.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_GNU_CFLAGS) -include src/compat/mwcc_intrinsics.h -Isrc/compat -Isrc/platform/os -Isrc/platform/gx \
		$(DECOMP_INC) src/compat/fzgx_platform.c src/platform/os/os_core.c src/platform/os/os_mmu.c \
		src/platform/gx/gx_addr.c tests/test_os_mmu.c -lpthread -o $@

$(BUILD_DIR)/tests/test_pad: src/platform/pad/pad.c src/platform/pad/pad_port.h src/platform/pad/pad_script.c \
                             src/platform/pad/pad_script.h \
                             src/platform/os/os_core.c src/compat/fzgx_platform.c tests/test_pad.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_GNU_CFLAGS) -include src/compat/mwcc_intrinsics.h -Isrc/compat -Isrc/platform/os -Isrc/platform/pad \
		$(DECOMP_INC) src/compat/fzgx_platform.c src/platform/os/os_core.c src/platform/pad/pad.c src/platform/pad/pad_script.c \
		tests/test_pad.c -o $@

# The online session: the protocol over a simulated link, then the whole of it between two processes over UDP.
$(BUILD_DIR)/tests/test_net_session: src/platform/net/net_session.c src/platform/net/net_session.h tests/test_net_session.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -D_DEFAULT_SOURCE -Isrc/platform/net src/platform/net/net_session.c tests/test_net_session.c -o $@

$(BUILD_DIR)/tests/test_net_play: src/platform/net/net_session.c src/platform/net/net_session.h src/platform/net/net_udp.c src/platform/net/net_udp.h \
                                  src/platform/net/net_play.c src/platform/net/net_play.h src/platform/pad/pad_port.h tests/test_net_play.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -D_DEFAULT_SOURCE -Isrc/platform/net -Isrc/platform/pad src/platform/net/net_session.c src/platform/net/net_udp.c \
		src/platform/net/net_play.c tests/test_net_play.c -o $@

# net_peer: a host without a game, to try one console's online play from the PC (see the header of src/tools/net_peer.c)
$(BUILD_DIR)/tools/net_peer: src/platform/net/net_session.c src/platform/net/net_session.h src/platform/net/net_udp.c src/platform/net/net_udp.h \
                             src/platform/net/net_play.c src/platform/net/net_play.h src/platform/pad/pad_port.h src/tools/net_peer.c
	@mkdir -p $(@D)
	$(HOST_CC) -std=c99 -O2 -Wall -Wextra -Werror -D_DEFAULT_SOURCE -Isrc/platform/net -Isrc/platform/pad src/platform/net/net_session.c \
		src/platform/net/net_udp.c src/platform/net/net_play.c src/tools/net_peer.c -o $@

# ARAM and audio. ARQ serves requests on the posting thread; the AX test runs its output thread.
AR_SRC := src/compat/fzgx_platform.c src/platform/os/os_core.c src/platform/ar/ar.c
AX_SRC := $(AR_SRC) src/platform/ax/ax.c src/platform/ax/mix.c src/platform/ax/axfx.c src/platform/ax/ax_out.c
AR_DEPS := src/platform/ar/ar_port.h
AX_DEPS := $(AR_DEPS) src/platform/ax/ax_port.h src/platform/ax/ax_sdk.h src/platform/ax/ax_internal.h
AUDIO_FLAGS := -std=gnu11 -O1 -g -Wall -Wextra -Werror -include src/compat/mwcc_intrinsics.h -Isrc/compat \
               -Isrc/platform/os -Isrc/platform/ar -Isrc/platform/ax $(DECOMP_SYS)

$(BUILD_DIR)/tests/test_ar_asan: $(AR_SRC) $(AR_DEPS) tests/test_ar.c
	@mkdir -p $(@D)
	$(HOST_CC) $(AUDIO_FLAGS) -fsanitize=address,undefined $(AR_SRC) tests/test_ar.c -lpthread -o $@

$(BUILD_DIR)/tests/test_ar_tsan: $(AR_SRC) $(AR_DEPS) tests/test_ar.c
	@mkdir -p $(@D)
	$(HOST_CC) $(AUDIO_FLAGS) -fsanitize=thread $(AR_SRC) tests/test_ar.c -lpthread -o $@

$(BUILD_DIR)/tests/test_ax_asan: $(AX_SRC) $(AX_DEPS) tests/test_ax.c
	@mkdir -p $(@D)
	$(HOST_CC) $(AUDIO_FLAGS) -fsanitize=address,undefined $(AX_SRC) tests/test_ax.c -lm -lpthread -o $@

$(BUILD_DIR)/tests/test_ax_tsan: $(AX_SRC) $(AX_DEPS) tests/test_ax.c
	@mkdir -p $(@D)
	$(HOST_CC) $(AUDIO_FLAGS) -fsanitize=thread $(AX_SRC) tests/test_ax.c -lm -lpthread -o $@

$(BUILD_DIR)/tests/test_mtx: src/platform/mtx/mtx.c tests/test_mtx.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_GNU_CFLAGS) src/platform/mtx/mtx.c tests/test_mtx.c -lm -o $@

$(BUILD_DIR)/tests/test_os_module: src/platform/os/os_module.c src/platform/os/os_core.c src/platform/os/os_port.h \
                                   src/compat/fzgx_platform.c tests/test_os_module.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_GNU_CFLAGS) -include src/compat/mwcc_intrinsics.h -Isrc/compat -Isrc/platform/os \
		$(DECOMP_INC) src/compat/fzgx_platform.c src/platform/os/os_core.c src/platform/os/os_module.c \
		tests/test_os_module.c -o $@

# DVD: test discs built from synthetic data by the real extraction tool, then the layer under
# both sanitizers (it runs an I/O thread).
DVD_SRC := src/compat/fzgx_platform.c src/platform/os/os_core.c src/platform/os/os_thread.c \
           src/platform/dvd/dvd_fs.c src/platform/dvd/dvd.c
DVD_FLAGS := -std=gnu11 -D_FILE_OFFSET_BITS=64 -O1 -g -Wall -Wextra -Werror -include src/compat/mwcc_intrinsics.h \
             -Isrc/compat -Isrc/platform/os -Isrc/platform/dvd $(DECOMP_INC)

$(BUILD_DIR)/tests/dvdfix/disc.iso: tests/make_dvd_fixture.py tests/test_fzgx_disc.py src/tools/fzgx_disc.py
	python3 -I tests/make_dvd_fixture.py $(BUILD_DIR)/tests/dvdfix > /dev/null

$(BUILD_DIR)/tests/test_dvd_asan: $(DVD_SRC) src/platform/dvd/dvd_fs.h src/platform/dvd/dvd_port.h tests/test_dvd.c
	@mkdir -p $(@D)
	$(HOST_CC) $(DVD_FLAGS) -fsanitize=address,undefined $(DVD_SRC) tests/test_dvd.c -lpthread -o $@

$(BUILD_DIR)/tests/test_dvd_tsan: $(DVD_SRC) src/platform/dvd/dvd_fs.h src/platform/dvd/dvd_port.h tests/test_dvd.c
	@mkdir -p $(@D)
	$(HOST_CC) $(DVD_FLAGS) -fsanitize=thread $(DVD_SRC) tests/test_dvd.c -lpthread -o $@

# VI: real-time pacing, so both sanitizers and generous timing bounds.
VI_SRC := src/compat/fzgx_platform.c src/platform/os/os_core.c src/platform/os/os_thread.c src/platform/vi/vi.c
VI_FLAGS := -std=gnu11 -O1 -g -Wall -Wextra -Werror -include src/compat/mwcc_intrinsics.h -Isrc/compat \
            -Isrc/platform/os -Isrc/platform/vi $(DECOMP_INC)

$(BUILD_DIR)/tests/test_vi_asan: $(VI_SRC) src/platform/vi/vi_port.h tests/test_vi.c
	@mkdir -p $(@D)
	$(HOST_CC) $(VI_FLAGS) -fsanitize=address,undefined $(VI_SRC) tests/test_vi.c -lpthread -o $@

$(BUILD_DIR)/tests/test_vi_tsan: $(VI_SRC) src/platform/vi/vi_port.h tests/test_vi.c
	@mkdir -p $(@D)
	$(HOST_CC) $(VI_FLAGS) -fsanitize=thread $(VI_SRC) tests/test_vi.c -lpthread -o $@

$(BUILD_DIR)/tests/test_cpuprof: src/launcher/cpuprof_table.c src/launcher/cpuprof_table.h tests/test_cpuprof.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -fsanitize=address,undefined -Isrc/launcher src/launcher/cpuprof_table.c tests/test_cpuprof.c -o $@

LAUNCHER_VIEW_SRC := src/launcher/paint.c src/launcher/font_data.c src/launcher/menu_view.c src/launcher/menu_model.c \
                     src/launcher/config.c src/launcher/discscan.c src/compat/fzgx_debug.c
LAUNCHER_VIEW_HDR := src/launcher/paint.h src/launcher/menu_view.h src/launcher/menu_model.h src/launcher/config.h \
                     src/launcher/discscan.h src/compat/fzgx_debug.h src/platform/net/net_session.h

$(BUILD_DIR)/tests/test_spec_keys: src/platform/gx/gx_spec_keys.c src/platform/gx/gx_spec_keys.h tests/test_spec_keys.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -D_DEFAULT_SOURCE -Isrc/platform/gx src/platform/gx/gx_spec_keys.c tests/test_spec_keys.c -o $@

# The host front end of the console's shader build code, which tests/test_spec_build.py holds to the Python tools.
$(BUILD_DIR)/tools/spec_build_host: src/platform/gx/gx_spec_build.c src/platform/gx/gx_spec_build.h src/tools/spec_build_host.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -Isrc/platform/gx src/platform/gx/gx_spec_build.c src/tools/spec_build_host.c -o $@

$(BUILD_DIR)/tests/test_paint: src/launcher/paint.c src/launcher/font_data.c src/launcher/paint.h tests/test_paint.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -fsanitize=address,undefined -Isrc/launcher src/launcher/paint.c src/launcher/font_data.c tests/test_paint.c -lm -o $@

$(BUILD_DIR)/tests/test_menu_view: $(LAUNCHER_VIEW_SRC) $(LAUNCHER_VIEW_HDR) tests/test_menu_view.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -D_DEFAULT_SOURCE -fsanitize=address,undefined -Isrc/launcher -Isrc/compat -Isrc/platform/net $(LAUNCHER_VIEW_SRC) \
		tests/test_menu_view.c -lm -o $@

# The launcher's screens as PPM files, drawn on the host with the code the console runs: `make ui-preview`, then look at
# $(BUILD_DIR)/ui_preview/*.ppm (src/tools/ui_preview.c).
$(BUILD_DIR)/tools/ui_preview: $(LAUNCHER_VIEW_SRC) $(LAUNCHER_VIEW_HDR) src/tools/ui_preview.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -D_DEFAULT_SOURCE -O2 -Isrc/launcher -Isrc/compat -Isrc/platform/net $(LAUNCHER_VIEW_SRC) src/tools/ui_preview.c -lm -o $@

ui-preview: $(BUILD_DIR)/tools/ui_preview
	@mkdir -p $(BUILD_DIR)/ui_preview
	$(BUILD_DIR)/tools/ui_preview $(BUILD_DIR)/ui_preview

$(BUILD_DIR)/tests/test_quit_hold: src/launcher/quit_hold.c src/launcher/quit_hold.h tests/test_quit_hold.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -fsanitize=address,undefined -Isrc/launcher src/launcher/quit_hold.c tests/test_quit_hold.c -o $@

$(BUILD_DIR)/tests/test_state_hash: src/launcher/state_hash.c src/launcher/state_hash.h tests/test_state_hash.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -fsanitize=address,undefined -Isrc/launcher src/launcher/state_hash.c tests/test_state_hash.c -o $@

$(BUILD_DIR)/tests/test_one_view: src/launcher/one_view.c src/launcher/one_view.h tests/test_one_view.c
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) -std=c11 -Isrc/launcher src/launcher/one_view.c tests/test_one_view.c -o $@

$(BUILD_DIR)/tests/test_arena: src/launcher/arena.h tests/test_arena.c
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) -std=c11 -Isrc/launcher tests/test_arena.c -o $@

$(BUILD_DIR)/tests/test_net_sum: src/launcher/net_sum.c src/launcher/net_sum.h src/launcher/state_hash.c src/launcher/state_hash.h \
                                 tests/test_net_sum.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -fsanitize=address,undefined -Isrc/launcher src/launcher/state_hash.c src/launcher/net_sum.c \
		tests/test_net_sum.c -o $@

$(BUILD_DIR)/tests/test_log: src/launcher/log.c src/launcher/log.h tests/test_log.c tests/host_switch/switch.h
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -std=c11 -D_DEFAULT_SOURCE -pthread -Itests/host_switch -Isrc/launcher src/launcher/log.c tests/test_log.c -o $@

$(BUILD_DIR)/tests/test_log_rotate: src/launcher/log_rotate.c src/launcher/log_rotate.h tests/test_log_rotate.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -fsanitize=address,undefined -Isrc/launcher src/launcher/log_rotate.c tests/test_log_rotate.c -o $@

$(BUILD_DIR)/tests/test_gx_texture: src/platform/gx/gx_texture.c src/platform/gx/gx_texture.h tests/test_gx_texture.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -Isrc/platform/gx src/platform/gx/gx_texture.c tests/test_gx_texture.c -o $@

$(BUILD_DIR)/tests/test_gx_gp: src/platform/gx/gx_gp.c src/platform/gx/gx_gp.h src/platform/gx/gx_fifo.c \
                               src/platform/gx/gx_fifo.h tests/test_gx_gp.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_GNU_CFLAGS) -DFZGX_GP_VERIFY -Isrc/platform/gx $(DECOMP_INC) src/platform/gx/gx_gp.c \
		src/platform/gx/gx_fifo.c tests/test_gx_gp.c -lm -o $@

# The scheduler test runs under ThreadSanitizer (it cannot be combined with ASan).
$(BUILD_DIR)/tests/test_gx_tev: src/platform/gx/gx_tev.c src/platform/gx/gx_tev.h src/platform/gx/gx_tev_core.inc \
                                src/platform/gx/gx_tev_spec_mask.inc \
                                tests/test_gx_tev.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -Isrc/platform/gx src/platform/gx/gx_tev.c tests/test_gx_tev.c -lm -o $@

FRAME_SRC := src/platform/gx/gx_frame.c src/platform/gx/gx_gp.c src/platform/gx/gx_fifo.c src/platform/gx/gx_tev.c \
             src/platform/gx/gx_xf.c
FRAME_DEPS := $(FRAME_SRC) src/platform/gx/gx_frame.h src/platform/gx/gx_gp.h src/platform/gx/gx_tev.h \
              src/platform/gx/gx_xf.h src/platform/gx/gx_tev_core.inc src/platform/gx/gx_xf_core.inc tests/test_gx_frame.c
# FZGX_GP_VERIFY: gx_gp.c decodes every vertex with the generic reference too and stops on a difference.
FRAME_FLAGS := -std=gnu11 -O1 -g -Wall -Wextra -Werror -DFZGX_GP_VERIFY -Isrc/platform/gx $(DECOMP_INC)

# Times the game thread's GX decode on a synthetic race frame (not part of `make test`).
bench-gx-decode: $(FRAME_SRC) tests/bench_gx_decode.c | $(SDK_ADDR)
	@mkdir -p $(BUILD_DIR)/tests
	$(HOST_CC) -std=gnu11 -O2 -g -Wall -Wextra -Isrc/platform/gx $(DECOMP_INC) $(FRAME_SRC) tests/bench_gx_decode.c -lm -lpthread -o $(BUILD_DIR)/tests/bench_gx_decode
	$(BUILD_DIR)/tests/bench_gx_decode

$(BUILD_DIR)/tests/test_gx_frame_asan: $(FRAME_DEPS) | $(SDK_ADDR)
	@mkdir -p $(@D)
	$(HOST_CC) $(FRAME_FLAGS) -fsanitize=address,undefined $(FRAME_SRC) tests/test_gx_frame.c -lm -lpthread -o $@

$(BUILD_DIR)/tests/test_gx_frame_tsan: $(FRAME_DEPS) | $(SDK_ADDR)
	@mkdir -p $(@D)
	$(HOST_CC) $(FRAME_FLAGS) -fsanitize=thread $(FRAME_SRC) tests/test_gx_frame.c -lm -lpthread -o $@

# GX API (texture objects, palettes, display lists) and the GX address map, through the decoder.
GXAPI_SRC := src/platform/gx/gx_api.c src/platform/gx/gx_addr.c src/platform/gx/gx_texture.c src/platform/gx/gx_platform.c
GXAPI_DEPS := $(FRAME_DEPS) $(GXAPI_SRC) src/platform/gx/gx_api.h src/platform/gx/gx_addr.h tests/test_gx_api.c

$(BUILD_DIR)/tests/test_gx_api_asan: $(GXAPI_DEPS) | $(SDK_ADDR)
	@mkdir -p $(@D)
	$(HOST_CC) $(FRAME_FLAGS) -fsanitize=address,undefined $(FRAME_SRC) $(GXAPI_SRC) tests/test_gx_api.c -lm -lpthread -o $@

$(BUILD_DIR)/tests/test_gx_api_tsan: $(GXAPI_DEPS) | $(SDK_ADDR)
	@mkdir -p $(@D)
	$(HOST_CC) $(FRAME_FLAGS) -fsanitize=thread $(FRAME_SRC) $(GXAPI_SRC) tests/test_gx_api.c -lm -lpthread -o $@

$(BUILD_DIR)/tests/test_gx_copy: src/platform/gx/gx_copy.c src/platform/gx/gx_copy.h src/platform/gx/gx_copy_core.inc \
                                 tests/test_gx_copy.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -Isrc/platform/gx src/platform/gx/gx_copy.c tests/test_gx_copy.c -o $@

$(BUILD_DIR)/tests/test_gx_xf: src/platform/gx/gx_xf.c src/platform/gx/gx_xf.h src/platform/gx/gx_xf_core.inc \
                               src/platform/gx/gx_xf_spec_mask.inc src/platform/gx/gx_gp.h src/platform/gx/gx_gp.c tests/test_gx_xf.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -std=gnu11 -Isrc/platform/gx src/platform/gx/gx_xf.c src/platform/gx/gx_gp.c tests/test_gx_xf.c -lm -o $@

$(BUILD_DIR)/tests/test_os_sdk: src/platform/os/os_sdk.c src/compat/mwcc_runtime.c src/platform/os/os_core.c \
                                src/platform/os/os_port.h src/compat/fzgx_platform.c tests/test_os_sdk.c
	@mkdir -p $(@D)
	$(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=thread -include src/compat/mwcc_intrinsics.h \
		-Isrc/compat -Isrc/platform/os $(DECOMP_INC) src/compat/fzgx_platform.c src/platform/os/os_core.c \
		src/platform/os/os_sdk.c src/compat/mwcc_runtime.c tests/test_os_sdk.c -lpthread -o $@

$(BUILD_DIR)/tests/test_os_thread: src/platform/os/os_thread.c src/platform/os/os_core.c src/platform/os/os_port.h \
                                   src/compat/fzgx_platform.c tests/test_os_thread.c
	@mkdir -p $(@D)
	$(HOST_CC) -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=thread -include src/compat/mwcc_intrinsics.h \
		-Isrc/compat -Isrc/platform/os $(DECOMP_INC) src/compat/fzgx_platform.c \
		src/platform/os/os_core.c src/platform/os/os_thread.c tests/test_os_thread.c -lpthread -o $@

test: $(BUILD_DIR)/tools/spec_build_host $(BUILD_DIR)/tests/test_net_session $(BUILD_DIR)/tests/test_net_play $(BUILD_DIR)/tests/test_spec_keys $(BUILD_DIR)/tests/test_paint $(BUILD_DIR)/tests/test_menu_view $(BUILD_DIR)/tests/test_quit_hold $(BUILD_DIR)/tests/test_cpuprof $(BUILD_DIR)/tests/test_log_rotate $(BUILD_DIR)/tests/test_log $(BUILD_DIR)/tests/test_state_hash $(BUILD_DIR)/tests/test_net_sum $(BUILD_DIR)/tests/test_arena $(BUILD_DIR)/tests/test_one_view $(BUILD_DIR)/tests/test_memcard $(BUILD_DIR)/tests/test_gci_import $(BUILD_DIR)/tests/test_launcher $(BUILD_DIR)/tests/test_card_api \
      $(BUILD_DIR)/tests/test_compat $(BUILD_DIR)/tests/test_os $(BUILD_DIR)/tests/test_os_thread $(BUILD_DIR)/tests/test_os_sdk \
      $(BUILD_DIR)/tests/test_os_module $(BUILD_DIR)/tests/test_os_mmu $(BUILD_DIR)/tests/test_dvd_asan $(BUILD_DIR)/tests/test_dvd_tsan \
      $(BUILD_DIR)/tests/dvdfix/disc.iso $(BUILD_DIR)/tests/test_vi_asan $(BUILD_DIR)/tests/test_vi_tsan \
      $(BUILD_DIR)/tests/test_gx_texture $(BUILD_DIR)/tests/test_gx_gp $(BUILD_DIR)/tests/test_gx_tev \
      $(BUILD_DIR)/tests/test_gx_xf $(BUILD_DIR)/tests/test_gx_copy $(BUILD_DIR)/tests/test_gx_frame_asan \
      $(BUILD_DIR)/tests/test_gx_frame_tsan $(BUILD_DIR)/tests/test_pad $(BUILD_DIR)/tests/test_ar_asan \
      $(BUILD_DIR)/tests/test_ar_tsan $(BUILD_DIR)/tests/test_ax_asan $(BUILD_DIR)/tests/test_ax_tsan \
      $(BUILD_DIR)/tests/test_gx_api_asan $(BUILD_DIR)/tests/test_gx_api_tsan $(BUILD_DIR)/tests/test_mtx $(BUILD_DIR)/tests/test_ghost_probe \
      $(BUILD_DIR)/tests/test_cpu_drive
	$(BUILD_DIR)/tests/test_compat
	$(BUILD_DIR)/tests/test_os
	$(BUILD_DIR)/tests/test_os_thread
	$(BUILD_DIR)/tests/test_os_sdk
	$(BUILD_DIR)/tests/test_os_module
	$(BUILD_DIR)/tests/test_os_mmu
	$(BUILD_DIR)/tests/test_pad
	$(BUILD_DIR)/tests/test_ar_asan
	$(BUILD_DIR)/tests/test_ar_tsan
	$(BUILD_DIR)/tests/test_ax_asan
	$(BUILD_DIR)/tests/test_ax_tsan
	$(BUILD_DIR)/tests/test_gx_api_asan
	$(BUILD_DIR)/tests/test_gx_api_tsan
	$(BUILD_DIR)/tests/test_mtx
	$(BUILD_DIR)/tests/test_ghost_probe
	$(BUILD_DIR)/tests/test_cpu_drive
	$(BUILD_DIR)/tests/test_dvd_asan $(BUILD_DIR)/tests/dvdfix
	$(BUILD_DIR)/tests/test_dvd_tsan $(BUILD_DIR)/tests/dvdfix
	$(BUILD_DIR)/tests/test_vi_asan
	$(BUILD_DIR)/tests/test_vi_tsan
	$(BUILD_DIR)/tests/test_spec_keys $(BUILD_DIR)/tests
	$(BUILD_DIR)/tests/test_paint
	$(BUILD_DIR)/tests/test_menu_view
	$(BUILD_DIR)/tests/test_quit_hold
	$(BUILD_DIR)/tests/test_cpuprof
	$(BUILD_DIR)/tests/test_log_rotate
	$(BUILD_DIR)/tests/test_log $(BUILD_DIR)/tests
	$(BUILD_DIR)/tests/test_state_hash $(BUILD_DIR)/tests
	$(BUILD_DIR)/tests/test_net_sum
	$(BUILD_DIR)/tests/test_arena
	$(BUILD_DIR)/tests/test_one_view
	$(BUILD_DIR)/tests/test_net_session
	$(BUILD_DIR)/tests/test_net_play
	$(BUILD_DIR)/tests/test_gx_texture
	$(BUILD_DIR)/tests/test_gx_gp
	$(BUILD_DIR)/tests/test_gx_tev
	$(BUILD_DIR)/tests/test_gx_xf
	$(BUILD_DIR)/tests/test_gx_copy
	$(BUILD_DIR)/tests/test_gx_frame_asan
	$(BUILD_DIR)/tests/test_gx_frame_tsan
	$(BUILD_DIR)/tests/test_memcard $(BUILD_DIR)/tests
	$(BUILD_DIR)/tests/test_gci_import
	$(BUILD_DIR)/tests/test_card_api $(BUILD_DIR)/tests
	rm -rf $(BUILD_DIR)/tests/scan
	$(BUILD_DIR)/tests/test_launcher $(BUILD_DIR)/tests
	python3 -I tests/test_fzgx_disc.py
	python3 -I tests/test_gateway.py
	python3 -I tests/test_gateway_ui.py
	python3 -I tests/test_dksh_tools.py
	python3 -I tests/test_tev_spec.py
	python3 -I tests/test_spec_build.py $(BUILD_DIR)/tools/spec_build_host
	python3 -I tests/test_cpuprof_report.py
	python3 -I tests/test_state_diff.py
	python3 -I tests/test_probe_classify.py
	python3 -I tests/test_abi_check.py
	python3 -I tests/test_game_archive.py
	python3 -I tests/test_pal_arm_files.py

probe: check
	python3 src/probe_build.py --decomp $(FZGX_DECOMP)
	python3 src/probe_build.py --decomp $(FZGX_DECOMP) --compat --targets a64
	python3 src/probe_build.py --requests

# Every decomp C source compiled to an object with devkitA64 GCC, failures sorted by first error.
compile-game: check
	python3 src/tools/compile_game.py --decomp $(FZGX_DECOMP) --out $(BUILD_DIR)/game --version $(FZGX_VERSION)

# --- Switch (devkitA64 + libnx) -----------------------------------------------------------
DEVKITPRO ?= /opt/devkitpro
NX_PREFIX := $(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-
CCACHE    ?= $(shell command -v ccache 2>/dev/null)
NX_CC     := $(CCACHE) $(NX_PREFIX)gcc
NX_CXX    := $(CCACHE) $(NX_PREFIX)g++
UAM_NX    := $(BUILD_DIR)/uam-nx
UAM_LIB   := $(UAM_NX)/libuam_nx.a
NX_DIR    := $(BUILD_DIR)/nx
NX_ARCH   := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
# -fsigned-char: GameCube code assumes a signed plain char, AArch64's is unsigned.
NX_CFLAGS := -std=gnu11 -O2 -g -Wall -Wextra -Werror -fsigned-char -ffunction-sections $(NX_ARCH) \
             -D__SWITCH__ -I$(DEVKITPRO)/libnx/include -I$(DEVKITPRO)/portlibs/switch/include \
             -Isrc/launcher -Isrc/platform/uamc -Isrc/platform/card -Isrc/platform/os -Isrc/platform/dvd -Isrc/platform/vi -Isrc/platform/gx -Isrc/platform/pad -Isrc/platform/net -Isrc/platform/ar -Isrc/platform/ax -Isrc/compat \
             $(DECOMP_SYS)
NX_LDFLAGS := -specs=$(DEVKITPRO)/libnx/switch.specs -g $(NX_ARCH) -Wl,-Map,$(NX_DIR)/fzerogx.map \
              -L$(DEVKITPRO)/libnx/lib -L$(DEVKITPRO)/portlibs/switch/lib
# LTO=1: the port's own sources (not the game archive, whose objects are not LTO) are compiled and linked with -flto,
# into objects of their own, so that a plain build's objects stay valid: make game-nro LTO=1
NX_OBJ_DIR := $(NX_DIR)/obj$(if $(filter 1,$(LTO)),-lto)
ifeq ($(LTO),1)
NX_CFLAGS  += -flto=auto
NX_LDFLAGS += -flto=auto -O2
endif
ifeq ($(DEBUG),1)
NX_LIBS   := $(UAM_LIB) -lstdc++ -ldeko3dd -lnx -lm
else
NX_LIBS   := $(UAM_LIB) -lstdc++ -ldeko3d -lnx -lm
endif
NX_SRC    := $(filter-out src/launcher/game_run.c src/launcher/ord_pool.c src/launcher/cpu_drive.c,$(wildcard src/launcher/*.c)) src/platform/card/gcmc.c src/platform/card/card_api.c \
             src/compat/fzgx_platform.c src/compat/fzgx_debug.c src/platform/os/os_core.c src/platform/os/os_thread.c \
             src/platform/os/os_module.c src/platform/os/os_mmu.c src/platform/dvd/dvd_fs.c src/platform/dvd/dvd.c \
             src/platform/vi/vi.c src/platform/gx/gx_texture.c src/platform/gx/gx_gp.c src/platform/gx/gx_fifo.c \
             src/platform/gx/gx_tev.c src/platform/gx/gx_xf.c src/platform/gx/gx_frame.c src/platform/gx/gx_dk.c src/platform/gx/gx_spec_keys.c src/platform/gx/gx_spec_build.c src/platform/gx/gx_copy.c \
             src/platform/gx/gx_addr.c src/platform/gx/gx_platform.c src/platform/pad/pad.c src/platform/pad/pad_script.c src/platform/pad/pad_nx.c src/platform/net/net_session.c src/platform/net/net_udp.c src/platform/net/net_play.c src/platform/ar/ar.c src/platform/ax/ax.c \
             src/platform/ax/mix.c src/platform/ax/axfx.c src/platform/ax/ax_out.c src/platform/mtx/mtx.c
NX_OBJ    := $(patsubst src/%.c,$(NX_OBJ_DIR)/%.o,$(NX_SRC))
# What the game-nro link adds: the code that calls into the game or into the decomp's GX library.
NX_GAME_SRC := src/launcher/game_run.c src/launcher/ord_pool.c src/launcher/cpu_drive.c src/platform/os/os_sdk.c src/compat/mwcc_runtime.c src/compat/mwcc_frsqrte.c \
               src/platform/gx/gx_api.c src/platform/gx/gx_misc.c src/platform/gx/gx_game.c
# GFZP01 (experiment): stand-ins for the symbols the decomp's PAL objects reference and no object defines (M-160).
ifneq ($(FZGX_VERSION),GFZE01)
NX_GAME_SRC += src/compat/pal_stubs.c
# pal_stubs.c uses the decomp's PAL-only declarations (sasnd/axfx_exp.h), which are compiled out unless BUILD_VERSION says PAL.
$(NX_OBJ_DIR)/compat/pal_stubs.o $(NX_DIR)/obj/compat/pal_stubs.o: NX_CFLAGS += -DBUILD_VERSION=VERSION_PAL
endif
NX_GAME_OBJ := $(patsubst src/%.c,$(NX_OBJ_DIR)/%.o,$(NX_GAME_SRC))
# The shader compiler for the console: third_party/uam (devkitPro; read only, like the decomp) built by its own meson file
# with devkitA64, its objects but its main() put in an archive with the port's entry point (src/platform/uamc). The meson
# shim stands in for the distutils module its build file still asks for. Needs meson, ninja, bison, flex and python3-mako.
$(UAM_NX)/build.ninja: src/tools/uam_switch.cross
	rm -rf $(UAM_NX)
	PYTHONPATH=$(CURDIR)/src/tools/meson_shim meson setup $(UAM_NX) third_party/uam --cross-file src/tools/uam_switch.cross -Dstrip=false
$(UAM_LIB): $(UAM_NX)/build.ninja src/platform/uamc/uam_compile.cpp src/platform/uamc/uam_compile.h src/tools/uam_cflags.py
	ninja -C $(UAM_NX)
	$(NX_CXX) $(NX_ARCH) -O2 -D__SWITCH__ $$(python3 -I src/tools/uam_cflags.py $(UAM_NX)) -Ithird_party/uam/source -Isrc/platform/uamc \
		-c src/platform/uamc/uam_compile.cpp -o $(UAM_NX)/uam_compile.o
	rm -f $@
	$(NX_PREFIX)gcc-ar rcs $@ $(UAM_NX)/uam_compile.o $$(ls $(UAM_NX)/uam.p/*.o | grep -v 'source_main\.cpp\.o$$')
$(NX_DIR)/fzerogx.elf $(NX_DIR)/fzerogx_game.elf $(NX_DIR)/fzerogx_trace.elf $(NX_DIR)/fzerogx_heapcheck.elf: | $(UAM_LIB)

$(NX_OBJ) $(NX_GAME_OBJ): | $(SDK_ADDR)
$(NX_OBJ_DIR)/launcher/cpu_drive.o: $(CPU_RATES)
# Each NRO runs one region's disc: its title and icon say which. The icons are drawn by src/tools/make_icon.py
# (python3 -I src/tools/make_icon.py PAL assets/icon_PAL.jpg).
REGION_GFZE01 := USA
REGION_GFZP01 := PAL
REGION_GFZJ01 := JPN
APP_TITLE   := FZeroGX-nx ($(REGION_$(FZGX_VERSION)))
APP_AUTHOR  := FZeroGX-nx contributors
APP_VERSION := 0.1.0
APP_ICON    := assets/icon_$(REGION_$(FZGX_VERSION)).jpg

# The game id the launcher accepts, and where the disc's main.dol holds the image lbl_80095EC0 stands for (config/<id>/symbols.txt).
ifneq ($(FZGX_VERSION),GFZE01)
$(NX_OBJ_DIR)/launcher/main.o: NX_CFLAGS += -DFZGX_BUILT_GAME_ID='"$(FZGX_VERSION)"'
$(NX_OBJ_DIR)/launcher/game_run.o: NX_CFLAGS += -DFZGX_BUILT_GAME_ID='"$(FZGX_VERSION)"' \
    -DFZGX_DOL_IMAGE_ADDR=0x$(shell sed -n 's/^lbl_80095EC0 = \.data:0x\([0-9A-F]*\);.*/\1/p' $(FZGX_DECOMP)/config/$(FZGX_VERSION)/symbols.txt)u
endif

$(NX_OBJ_DIR)/%.o: src/%.c
	@mkdir -p $(@D)
	$(NX_CC) $(NX_CFLAGS) -MMD -MP -c $< -o $@

-include $(NX_OBJ:.o=.d) $(NX_GAME_OBJ:.o=.d)

# link_game.py reads the port's objects with devkitA64 nm, which cannot read LTO objects ("plugin needed"): the link
# analysis always takes the plain objects, also built when LTO=1. Reading obj-lto, or an obj/ that a fresh BUILD_DIR
# lacks, would leave every port replacement out of the analysis and the game archive would clash with the port.
NX_PLAIN_DIR := $(NX_DIR)/obj
NX_PLAIN_OBJ := $(patsubst src/%.c,$(NX_PLAIN_DIR)/%.o,$(NX_SRC) $(NX_GAME_SRC))
ifeq ($(LTO),1)
$(NX_PLAIN_DIR)/%.o: src/%.c
	@mkdir -p $(@D)
	$(NX_CC) $(filter-out -flto=auto,$(NX_CFLAGS)) -MMD -MP -c $< -o $@

-include $(NX_PLAIN_OBJ:.o=.d)
$(NX_PLAIN_OBJ): | $(SDK_ADDR)
$(NX_PLAIN_DIR)/launcher/cpu_drive.o: $(CPU_RATES)
endif

# Link-level analysis of the compile-game objects against the port's own Switch objects.
link-game: compile-game $(NX_PLAIN_OBJ)
	python3 src/tools/link_game.py --decomp $(FZGX_DECOMP) --objs $(BUILD_DIR)/game --port-objs $(NX_PLAIN_DIR) \
		--md $(BUILD_DIR)/game/link_summary.md --version $(FZGX_VERSION) > /dev/null
	@echo "link analysis: $(BUILD_DIR)/game/link_summary.md"

# The archive's objects again with -flto, and an LTO partial link: GCC's type merging reports every
# declaration that disagrees with the definition in another file, which AArch64's ABI does not forgive.
abi-check: link-game
	python3 src/tools/abi_check.py --decomp $(FZGX_DECOMP) --game $(BUILD_DIR)/game \
		--work $(BUILD_DIR)/game/lto --md $(BUILD_DIR)/game/abi_summary.md
	@echo "ABI mismatches: $(BUILD_DIR)/game/abi_summary.md"

$(NX_DIR)/fzerogx.elf: $(NX_OBJ)
	$(NX_CC) $(NX_LDFLAGS) $^ $(NX_LIBS) -o $@
	@if $(NX_PREFIX)objdump -d $@ | grep -q cntvct_el0; then echo "error: cntvct_el0 traps on the console" >&2; exit 1; fi

# The game: every object link-game analysed, minus the sources the port or newlib replaces, as an
# archive (only what the game's main and module entry points reach is linked).
GAME_LIB := $(BUILD_DIR)/game/libfzgx_game.a
ifneq ($(FZGX_VERSION),GFZE01)
# The version's objects are linked whole, the USA fallback is a second archive (game_archive.py says why).
GAME_LINK_LIB := -Wl,--whole-archive $(GAME_LIB) -Wl,--no-whole-archive $(BUILD_DIR)/game/libfzgx_game_usa.a
else
GAME_LINK_LIB := $(GAME_LIB)
endif
# game_archive.py also writes a copy of libnx's linker script with each REL module's writable data in an
# output section of its own, so OSLink can put the module's variables back at every entry. switch.specs
# reads the script from $(DEVKITPRO)/libnx: the game links run with DEVKITPRO at the copy (nothing else
# of the link reads that variable).
GAME_LD_ENV := DEVKITPRO=$(BUILD_DIR)/game/dkp
$(GAME_LIB): link-game src/tools/game_archive.py
	python3 -I src/tools/game_archive.py --game $(BUILD_DIR)/game --prefix $(NX_PREFIX) --out $@ \
		--linker-script $(DEVKITPRO)/libnx/switch.ld --version $(FZGX_VERSION) --decomp $(FZGX_DECOMP) $(if $(USA_GAME),--usa $(USA_GAME))

# src/launcher/cpu_drive.c wraps the computer driver's setup and step (fn_1_C487C, fn_1_C4ABC): the CPU pilot's machine
# runs them at the game's top level. Every game link needs both.
CPU_WRAPS := -Wl,--wrap=fn_1_C487C -Wl,--wrap=fn_1_C4ABC -Wl,--wrap=fn_1_835E0
# src/debug/tev_stages.c wraps fn_80073678 (the stage-count setter) to log a count above 8 with its caller.
# src/debug/cri_error.c wraps fn_800595A4 (the CRI libraries' error sink) to log each error text.
# src/debug/alloc_watch.c wraps the game's allocators fn_80009830 and fn_80008E34 to log, in the deterministic mode, the
# blocks that overlap a watched arena window (heap_check.c wraps them in the heapcheck link instead).
# src/debug/packet_watch.c wraps fn_1_4FC50 and fn_1_4F734 (sprite.c's packet copies) to log, in the deterministic mode,
# each caller whose packet has an unset tail (net sum slice 646).
$(NX_DIR)/fzerogx_game.elf: $(NX_OBJ) $(NX_GAME_OBJ) $(NX_OBJ_DIR)/debug/tev_stages.o $(NX_OBJ_DIR)/debug/cri_error.o \
		$(NX_OBJ_DIR)/debug/alloc_watch.o $(NX_OBJ_DIR)/debug/packet_watch.o $(GAME_LIB)
	$(GAME_LD_ENV) $(NX_CC) $(NX_LDFLAGS:fzerogx.map=fzerogx_game.map) $(NX_OBJ) $(NX_GAME_OBJ) $(NX_OBJ_DIR)/debug/tev_stages.o \
		$(NX_OBJ_DIR)/debug/cri_error.o $(NX_OBJ_DIR)/debug/alloc_watch.o $(NX_OBJ_DIR)/debug/packet_watch.o \
		-Wl,--wrap=fn_80073678 -Wl,--wrap=fn_800595A4 -Wl,--wrap=fn_80009830 -Wl,--wrap=fn_80008E34 \
		-Wl,--wrap=fn_1_4FC50 -Wl,--wrap=fn_1_4F734 -Wl,--wrap=fn_1_5948 -Wl,--wrap=fn_1_627C -Wl,--wrap=fn_1_4FD64 $(CPU_WRAPS) $(GAME_LINK_LIB) $(NX_LIBS) -o $@
	@if $(NX_PREFIX)objdump -d $@ | grep -q cntvct_el0; then echo "error: cntvct_el0 traps on the console" >&2; exit 1; fi

# The build stamp lives in romfs, never in a compile definition (it would defeat ccache).
$(NX_DIR)/romfs/build.txt: FORCE
	@mkdir -p $(@D)
	@printf '%s, linked %s\n' "$$(git describe --always --dirty 2>/dev/null || echo nogit)" "$$(date -u +%Y-%m-%dT%H:%MZ)" > $@.tmp
	@if cmp -s $@.tmp $@; then rm $@.tmp; else mv $@.tmp $@; fi

# Shaders: each ubershader is its shared core (also the C reference model) between its GLSL
# interface and entry point. uam's output depends on its heap addresses: run it without address
# randomisation. Its control words are then rewritten to Mesa's issue rules (no dual issue:
# src/tools/dksh_mesa_schedule.py). *_vsh.dksh are vertex programs, *_fsh.dksh fragment programs.
SHADER_DIR := $(BUILD_DIR)/shaders
UAM        := $(DEVKITPRO)/tools/bin/uam
TEV_GLSL   := src/platform/gx/shaders/tev_pre.glsl src/platform/gx/gx_tev_core.inc \
              src/platform/gx/shaders/tev_main.glsl
XF_GLSL    := src/platform/gx/shaders/xf_pre.glsl src/platform/gx/gx_xf_core.inc \
              src/platform/gx/shaders/xf_main.glsl
COPY_GLSL  := src/platform/gx/shaders/copy_pre.glsl src/platform/gx/gx_copy_core.inc \
              src/platform/gx/shaders/copy_main.glsl
SHADERS    := tev_fsh.dksh tev_z_fsh.dksh xf_vsh.dksh copy_vsh.dksh copy_fsh.dksh dbg_vsh.dksh dbg_fsh.dksh dbg_ubo_fsh.dksh dbg_tex_fsh.dksh

$(SHADER_DIR)/tev.frag: $(TEV_GLSL)
	@mkdir -p $(@D)
	cat $^ > $@

# The variant that writes the depth (z texturing), used only by states that need it.
$(SHADER_DIR)/tev_z.frag: $(TEV_GLSL)
	@mkdir -p $(@D)
	cat $^ | sed '1a #define TEV_ZTEX' > $@

$(SHADER_DIR)/copy.frag: $(COPY_GLSL)
	@mkdir -p $(@D)
	cat $^ > $@

$(SHADER_DIR)/copy.vert: src/platform/gx/shaders/copy.vert
	@mkdir -p $(@D)
	cp $< $@

$(SHADER_DIR)/xf.vert: $(XF_GLSL)
	@mkdir -p $(@D)
	cat $^ > $@

# Diagnostic shaders (gx_dk.c's debug modes): no uniforms, fixed position and colour.
$(SHADER_DIR)/dbg%: src/platform/gx/shaders/dbg%
	@mkdir -p $(@D)
	cp $< $@

$(SHADER_DIR)/%_fsh.uam: $(SHADER_DIR)/%.frag
	setarch $$(uname -m) -R $(UAM) -s frag -o $@ $<

$(SHADER_DIR)/%_vsh.uam: $(SHADER_DIR)/%.vert
	setarch $$(uname -m) -R $(UAM) -s vert -o $@ $<

$(SHADER_DIR)/%.dksh: $(SHADER_DIR)/%.uam src/tools/dksh_mesa_schedule.py src/tools/dksh_info.py
	python3 -I src/tools/dksh_mesa_schedule.py $< $@
	python3 -I src/tools/dksh_info.py --max-scratch 0 $@

$(NX_DIR)/romfs/shaders/%.dksh: $(SHADER_DIR)/%.dksh
	@mkdir -p $(@D)
	cp $< $@

shaders: $(addprefix $(SHADER_DIR)/,$(SHADERS))

# Specialised shaders, one per key a run logged ("gx_dk: tev key", "gx_dk: xf key"): TEV fragment
# and XF vertex. The keys are lists of render state words (no game code, no game data); they are in the
# repository since 2026-12-12 (owner decision), so that a clone builds every shader known so far. Without
# them a pack is empty and the renderer draws with the ubershaders.
TEV_KEYS ?= assets/shader_keys/tev_keys.txt
XF_KEYS  ?= assets/shader_keys/xf_keys.txt
LOGS     ?=
SPEC_TOOL_DEPS := src/tools/tev_spec.py src/tools/dksh_mesa_schedule.py src/tools/dksh_info.py
$(NX_DIR)/romfs/shaders/tev_spec.pack: $(wildcard $(TEV_KEYS)) $(TEV_GLSL) src/platform/gx/gx_tev_spec_mask.inc \
                                       $(SPEC_TOOL_DEPS)
	@mkdir -p $(@D)
	python3 -I src/tools/tev_spec.py build --kind tev $(if $(wildcard $(TEV_KEYS)),--keys $(TEV_KEYS)) \
		--work $(SHADER_DIR)/tev_spec --uam $(UAM) -o $@

$(NX_DIR)/romfs/shaders/xf_spec.pack: $(wildcard $(XF_KEYS)) $(XF_GLSL) src/platform/gx/gx_xf_spec_mask.inc \
                                      $(SPEC_TOOL_DEPS)
	@mkdir -p $(@D)
	python3 -I src/tools/tev_spec.py build --kind xf $(if $(wildcard $(XF_KEYS)),--keys $(XF_KEYS)) \
		--work $(SHADER_DIR)/xf_spec --uam $(UAM) -o $@

spec-keys:
	python3 -I src/tools/tev_spec.py collect --kind tev --keys $(TEV_KEYS) $(wildcard $(LOGS))
	python3 -I src/tools/tev_spec.py collect --kind xf --keys $(XF_KEYS) $(wildcard $(LOGS))

# Packs for the SD card (sdmc:/switch/fzerogx/shaders/): the keys of TEV_KEYS and XF_KEYS that the packs of the NRO lack, so
# that new shaders reach a console without a new NRO. BASE_PACKS is the directory of the packs that NRO was built with (by
# default the ones of this build tree: build the NRO first, merge the new keys, then run this).
BASE_PACKS ?= $(NX_DIR)/romfs/shaders
spec-sd:
	@mkdir -p $(BUILD_DIR)/sd/shaders
	python3 -I src/tools/tev_spec.py build --kind tev --keys $(TEV_KEYS) --exclude-pack $(BASE_PACKS)/tev_spec.pack \
		--work $(SHADER_DIR)/tev_spec --uam $(UAM) -o $(BUILD_DIR)/sd/shaders/tev_spec.pack
	python3 -I src/tools/tev_spec.py build --kind xf --keys $(XF_KEYS) --exclude-pack $(BASE_PACKS)/xf_spec.pack \
		--work $(SHADER_DIR)/xf_spec --uam $(UAM) -o $(BUILD_DIR)/sd/shaders/xf_spec.pack

# The GLSL the specialised shaders are generated from, in the NRO: the launcher compiles new keys on the console from them
# (src/launcher/shader_build.c). They are the files the packs' stamp is computed over.
SPEC_SRC := shaders/tev_pre.glsl gx_tev_core.inc shaders/tev_main.glsl shaders/xf_pre.glsl gx_xf_core.inc shaders/xf_main.glsl
ROMFS_SPEC_SRC := $(addprefix $(NX_DIR)/romfs/shaders/src/,$(notdir $(SPEC_SRC)))
$(NX_DIR)/romfs/shaders/src/%.glsl: src/platform/gx/shaders/%.glsl
	@mkdir -p $(@D)
	cp $< $@
$(NX_DIR)/romfs/shaders/src/%.inc: src/platform/gx/%.inc
	@mkdir -p $(@D)
	cp $< $@

# uam and the Mesa sources it imports are linked into the NRO: their licence text travels with it.
$(NX_DIR)/romfs/licenses/uam.txt: third_party/uam/LICENSE
	@mkdir -p $(@D)
	cp $< $@

ROMFS_SHADERS := $(addprefix $(NX_DIR)/romfs/shaders/,$(SHADERS)) $(NX_DIR)/romfs/shaders/tev_spec.pack \
                 $(NX_DIR)/romfs/shaders/xf_spec.pack $(ROMFS_SPEC_SRC) $(NX_DIR)/romfs/licenses/uam.txt

# Keep uam's own output next to the rewritten module (make would delete it as intermediate).
.SECONDARY: $(addprefix $(SHADER_DIR)/,$(SHADERS:.dksh=.uam))

$(NX_DIR)/fzerogx.nacp: Makefile
	@mkdir -p $(@D)
	$(DEVKITPRO)/tools/bin/nacptool --create "$(APP_TITLE)" "$(APP_AUTHOR)" "$(APP_VERSION)" $@

$(NX_DIR)/fzerogx.nro: $(NX_DIR)/fzerogx.elf $(NX_DIR)/fzerogx.nacp $(NX_DIR)/romfs/build.txt $(APP_ICON) \
                       $(ROMFS_SHADERS)
	$(DEVKITPRO)/tools/bin/elf2nro $< $@ --nacp=$(NX_DIR)/fzerogx.nacp --romfsdir=$(NX_DIR)/romfs \
		--icon=$(APP_ICON)

nro: check $(NX_DIR)/fzerogx.nro

$(NX_DIR)/fzerogx_game.nro: $(NX_DIR)/fzerogx_game.elf $(NX_DIR)/fzerogx.nacp $(NX_DIR)/romfs/build.txt $(APP_ICON) \
                            $(ROMFS_SHADERS)
	$(DEVKITPRO)/tools/bin/elf2nro $< $@ --nacp=$(NX_DIR)/fzerogx.nacp --romfsdir=$(NX_DIR)/romfs \
		--icon=$(APP_ICON)

game-nro: check $(NX_DIR)/fzerogx_game.nro

# Bring-up: every call to TRACE_FUNCS from another object reports "trace: call <name>" (with the
# SD file trace_boot present), then runs the real function (src/tools/wrap_trace.py).
TRACE_FUNCS ?=
$(NX_DIR)/trace_wrap.S: FORCE
	@mkdir -p $(@D)
	python3 -I src/tools/wrap_trace.py $(TRACE_FUNCS) > $@.tmp
	@if cmp -s $@.tmp $@; then rm $@.tmp; else mv $@.tmp $@; fi

$(NX_DIR)/trace_wrap.o: $(NX_DIR)/trace_wrap.S
	$(NX_CC) $(NX_ARCH) -c $< -o $@

$(NX_DIR)/fzerogx_trace.elf: $(NX_OBJ) $(NX_GAME_OBJ) $(GAME_LIB) $(NX_DIR)/trace_wrap.o
	$(GAME_LD_ENV) $(NX_CC) $(NX_LDFLAGS:fzerogx.map=fzerogx_trace.map) $(NX_OBJ) $(NX_GAME_OBJ) $(NX_DIR)/trace_wrap.o \
		$(foreach f,$(TRACE_FUNCS),-Wl,--wrap=$(f) -Wl,-u,$(f)) $(CPU_WRAPS) $(GAME_LIB) $(NX_LIBS) -o $@

$(NX_DIR)/fzerogx_trace.nro: $(NX_DIR)/fzerogx_trace.elf $(NX_DIR)/fzerogx.nacp $(NX_DIR)/romfs/build.txt $(APP_ICON) \
                             $(ROMFS_SHADERS)
	$(DEVKITPRO)/tools/bin/elf2nro $< $@ --nacp=$(NX_DIR)/fzerogx.nacp --romfsdir=$(NX_DIR)/romfs \
		--icon=$(APP_ICON)

trace-nro: check $(NX_DIR)/fzerogx_trace.nro

# Debug: the game's OSCheckHeap after every heap operation another object calls, the first failures
# logged with the operation and the frame chain (src/debug/heap_check.c). TRACE_FUNCS traces too.
HEAP_CHECK_FUNCS := fn_80008E34 fn_80008E5C fn_80008F60 fn_80008F88 fn_80008FB0 fn_80009830 fn_80009AA8 \
                    fn_80009CAC fn_80009CD4 fzgx_platform_mmu_address
HEAP_CHECK_TRACE := $(if $(strip $(TRACE_FUNCS)),$(NX_DIR)/trace_wrap.o)
$(NX_DIR)/fzerogx_heapcheck.elf: $(NX_OBJ) $(NX_GAME_OBJ) $(GAME_LIB) $(NX_OBJ_DIR)/debug/heap_check.o $(HEAP_CHECK_TRACE)
	$(GAME_LD_ENV) $(NX_CC) $(NX_LDFLAGS:fzerogx.map=fzerogx_heapcheck.map) $(NX_OBJ) $(NX_GAME_OBJ) \
		$(NX_OBJ_DIR)/debug/heap_check.o $(HEAP_CHECK_TRACE) \
		$(foreach f,$(HEAP_CHECK_FUNCS) $(TRACE_FUNCS),-Wl,--wrap=$(f)) $(CPU_WRAPS) $(GAME_LIB) $(NX_LIBS) -o $@

$(NX_DIR)/fzerogx_heapcheck.nro: $(NX_DIR)/fzerogx_heapcheck.elf $(NX_DIR)/fzerogx.nacp $(NX_DIR)/romfs/build.txt $(APP_ICON) \
                                 $(ROMFS_SHADERS)
	$(DEVKITPRO)/tools/bin/elf2nro $< $@ --nacp=$(NX_DIR)/fzerogx.nacp --romfsdir=$(NX_DIR)/romfs \
		--icon=$(APP_ICON)

heapcheck-nro: check $(NX_DIR)/fzerogx_heapcheck.nro

FORCE:

.PHONY: FORCE

clean:
	rm -rf $(BUILD_DIR)
