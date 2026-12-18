#!/bin/sh
# Package a square frame rendered by the checked engine as a native app icon.
set -eu
work=$(mktemp -d "${TMPDIR:-/tmp}/ocean-icon.XXXXXX")
trap 'rm -rf "$work"' EXIT
setdir="$work/Ocean.iconset"
mkdir "$setdir"
# 1024x1024, 32-bit BGRA, top-origin uncompressed TGA header.
printf '\000\000\002\000\000\000\000\000\000\000\000\000\000\004\000\004\040\050' >"$work/scene.tga"
# A close breaking crest from this build. Ignore benchmark overrides.
unset OCEAN_MOONLIGHT OCEAN_PHASE OCEAN_REVERSE OCEAN_DIVE
out/test --frame 1024 1024 4 1 0 6 7 3.25 9.6 >>"$work/scene.tga"
for points in 16 32 128 256 512; do
    for scale in 1 2; do
        suffix=''
        if [ "$scale" = 2 ]; then suffix='@2x'; fi
        size=$((points*scale))
        sips -s format png -z "$size" "$size" "$work/scene.tga" \
            --out "$setdir/icon_${points}x${points}${suffix}.png" >/dev/null
    done
done
iconutil -c icns "$setdir" -o "$1"
