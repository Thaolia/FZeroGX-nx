#!/bin/sh
# Release archive of one region's game NRO, on BO-Zombies_switch's model: one zip holding an SD card tree and its
# instructions (README.txt, LISEZMOI.txt). It holds no file of the game.
#   sh src/tools/package_release.sh <usa|pal> <nro> <build.txt> <tag> <out dir>
# writes <out>/FZeroGX-nx_<tag>_<region>.zip and its .sha256. Run from the repository root.
set -eu

[ $# -eq 5 ] || { echo "usage: $0 <usa|pal> <nro> <build.txt> <tag> <out dir>" >&2; exit 2; }
region=$1 nro=$2 stampfile=$3 tag=$4 out=$5
# The values the two texts take, per region and language. No '|' or '&' in them: they go through sed.
# The PAL NRO has a folder of its own, but reads its disc, its card and its settings in /switch/fzerogx/ like the USA one.
case "$region" in
usa)
    gameid=GFZE01 card=USA image=USA folder=fzerogx
    version_en="USA" version_fr="USA"
    other_en="The European disc (GFZP01) needs the PAL archive; the Japanese one (GFZJ01) was not tried."
    other_fr="Le disque européen (GFZP01) demande l'archive PAL ; le japonais (GFZJ01) n'a pas été essayé."
    data_en="" data_fr=""
    net_en="Tried with the USA version: a Switch hosting and the Ryujinx emulator joining, on one local network."
    net_fr="Essayé avec la version USA : une Switch qui héberge et l'émulateur Ryujinx qui rejoint, sur un même réseau local." ;;
pal)
    gameid=GFZP01 card=EUR image=Europe folder=fzerogx_pal
    version_en="European (PAL)" version_fr="PAL européenne"
    other_en="The USA disc (GFZE01) needs the USA archive. This PAL version is far less tested than the USA one."
    other_fr="Le disque USA (GFZE01) demande l'archive USA. Cette version PAL est bien moins testée que la version USA."
    data_en="     Put the disc in /switch/fzerogx/ (create it), as for the USA version: the card and the log are written there."
    data_fr="     Mettez le disque dans /switch/fzerogx/ (à créer), comme pour la version USA : la carte et le journal y sont écrits."
    net_en="Online play was never tried with the PAL version."
    net_fr="Le jeu en réseau n'a jamais été essayé avec la version PAL." ;;
*) echo "region: usa or pal" >&2; exit 2 ;;
esac
case "$tag" in *[!A-Za-z0-9._-]*|"") echo "tag: letters, digits, '.', '_' or '-' only" >&2; exit 1 ;; esac
[ -f "$nro" ] || { echo "no NRO at $nro" >&2; exit 1; }
stamp=$(sed -n 1p "$stampfile")
case "$stamp" in *[!A-Za-z0-9.,_:\ -]*|"") echo "unexpected build stamp '$stamp'" >&2; exit 1 ;; esac

name="FZeroGX-nx_${tag}_${region}"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
d="$work/$name"
mkdir -p "$d/switch/$folder" "$d/tools"
cp "$nro" "$d/switch/$folder/fzerogx.nro"
cp src/tools/fzgx_disc.py "$d/tools/"
cp LICENSE "$d/"
# fill <file> <version> <other> <data note> <network note>: an empty data note takes its whole line with it.
fill() {
    if [ -n "$4" ]; then note="s|@DATANOTE@|$4|"; else note="/^@DATANOTE@\$/d"; fi
    sed -e "s|@TAG@|$tag|g" -e "s|@STAMP@|$stamp|g" -e "s|@VERSION@|$2|g" -e "s|@OTHER@|$3|g" -e "$note" \
        -e "s|@NETNOTE@|$5|g" -e "s|@GAMEID@|$gameid|g" -e "s|@CARD@|$card|g" -e "s|@IMAGE@|$image|g" \
        -e "s|@FOLDER@|$folder|g" "docs/release/$1" > "$d/$1"
}
fill README.txt "$version_en" "$other_en" "$data_en" "$net_en"
fill LISEZMOI.txt "$version_fr" "$other_fr" "$data_fr" "$net_fr"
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
