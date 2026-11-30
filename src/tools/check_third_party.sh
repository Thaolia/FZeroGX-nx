#!/bin/sh
# Fails when the vendored decomp checkout differs from the commit the port pins.
# The port never edits it: changes go to docs/DECOMP_REQUESTS.md instead.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
decomp="${FZGX_DECOMP:-$root/third_party/fzero-gx-decomp}"
if [ ! -d "$decomp/.git" ] && [ ! -f "$decomp/.git" ]; then
    echo "check_third_party: $decomp is not a git checkout (run: git submodule update --init)" >&2
    exit 1
fi
dirty=$(git -C "$decomp" status --porcelain --untracked-files=no)
if [ -n "$dirty" ]; then
    echo "check_third_party: $decomp has local changes; the decomp is read-only for the port:" >&2
    echo "$dirty" | head -20 >&2
    exit 1
fi
if [ "$decomp" = "$root/third_party/fzero-gx-decomp" ]; then
    # The index, not HEAD: a staged bump of the submodule is the pin being changed.
    pinned=$(git -C "$root" ls-files -s third_party/fzero-gx-decomp 2>/dev/null | awk '{print $2}')
    actual=$(git -C "$decomp" rev-parse HEAD)
    if [ -n "$pinned" ] && [ "$pinned" != "$actual" ]; then
        echo "check_third_party: checkout is at $actual, the port pins $pinned" >&2
        echo "  run: git submodule update third_party/fzero-gx-decomp" >&2
        exit 1
    fi
fi
echo "check_third_party: $(git -C "$decomp" rev-parse --short HEAD) clean"
