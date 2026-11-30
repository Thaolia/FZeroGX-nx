# FZeroGX-nx top-level build.
#   make test     host tests (gcc, sanitizers)
#   make check    verify the vendored decomp is untouched
#   make probe    re-run the LP64 probe and refresh docs/DECOMP_REQUESTS*.md
# Build trees go to BUILD_DIR, on ext4 by default: building on /mnt/c (9p) is several times slower.

BUILD_DIR   ?= $(HOME)/build/fzero-gx-port
FZGX_DECOMP ?= $(CURDIR)/third_party/fzero-gx-decomp
export FZGX_DECOMP

HOST_CC     ?= gcc
HOST_CFLAGS := -std=c99 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined

.PHONY: all test check probe clean

all: check test

check:
	@sh src/tools/check_third_party.sh

$(BUILD_DIR)/tests/test_memcard: src/platform/card/gcmc.c src/platform/card/gcmc.h tests/test_memcard.c
	@mkdir -p $(@D)
	$(HOST_CC) $(HOST_CFLAGS) -Isrc/platform/card src/platform/card/gcmc.c tests/test_memcard.c -o $@

test: $(BUILD_DIR)/tests/test_memcard
	$(BUILD_DIR)/tests/test_memcard $(BUILD_DIR)/tests
	python3 -I tests/test_fzgx_disc.py

probe: check
	python3 src/probe_build.py --decomp $(FZGX_DECOMP)
	python3 src/probe_build.py --requests

clean:
	rm -rf $(BUILD_DIR)
