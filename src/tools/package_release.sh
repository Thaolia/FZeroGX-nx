#!/bin/sh
# Release archive of the USA game NRO, on BO-Zombies_switch's model: one zip holding an SD card tree and its
# instructions (README.txt, LISEZMOI.txt). It holds no file of the game.
#   sh src/tools/package_release.sh <nro> <build.txt> <tag> <out dir>
# writes <out>/FZeroGX-nx_<tag>_usa.zip and its .sha256. Run from the repository root.
set -eu

[ $# -eq 4 ] || { echo "usage: $0 <nro> <build.txt> <tag> <out dir>" >&2; exit 2; }
nro=$1 stampfile=$2 tag=$3 out=$4
case "$tag" in *[!A-Za-z0-9._-]*|"") echo "tag: letters, digits, '.', '_' or '-' only" >&2; exit 1 ;; esac
[ -f "$nro" ] || { echo "no NRO at $nro" >&2; exit 1; }
stamp=$(sed -n 1p "$stampfile")
case "$stamp" in *[!A-Za-z0-9.,_:\ -]*|"") echo "unexpected build stamp '$stamp'" >&2; exit 1 ;; esac

name="FZeroGX-nx_${tag}_usa"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
d="$work/$name"
mkdir -p "$d/switch/fzerogx" "$d/tools"
cp "$nro" "$d/switch/fzerogx/fzerogx.nro"
cp src/tools/fzgx_disc.py "$d/tools/"
cp LICENSE "$d/"
for f in README.txt LISEZMOI.txt; do
    sed -e "s/@TAG@/$tag/g" -e "s/@STAMP@/$stamp/g" "docs/release/$f" > "$d/$f"
done
if grep -n '@[A-Z]*@' "$d/README.txt" "$d/LISEZMOI.txt"; then echo "placeholder left in the readme" >&2; exit 1; fi

# The commit's time on every entry, so that one commit gives the same archive.
epoch=$(git log -1 --format=%ct)
find "$d" -exec touch -h -d "@$epoch" {} +
mkdir -p "$out"
out=$(cd "$out" && pwd)
rm -f "$out/$name.zip"
(cd "$work" && find "$name" -print | LC_ALL=C sort | TZ=UTC zip -q -X -D -@ "$out/$name.zip")
(cd "$out" && sha256sum "$name.zip" > "$name.zip.sha256" && cat "$name.zip.sha256")
unzip -l "$out/$name.zip"
