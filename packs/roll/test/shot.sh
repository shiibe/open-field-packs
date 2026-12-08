#!/bin/sh
# Paints roll's pages on the host with the base's own font and writes ../page.png and ../shots/<page>.png, twice size,
# for the manual.
set -e
cd "$(dirname "$0")"
TMP=$(mktemp -d)
sed -n '/^static const u8 FONT\[GLYPHS\]/,/^};/p' ../../../open-field/module/build_r6b_paint.cpp > "$TMP/font.h"
c++ -std=c++17 -O1 -Ishim -I"$TMP" shot.cpp -o "$TMP/shot"
"$TMP/shot" "$TMP/page.ppm" "$TMP/"
magick "$TMP/page.ppm" -filter point -resize 200% ../page.png
mkdir -p ../shots
for p in loop shape auto files help; do magick "$TMP/$p.ppm" -filter point -resize 200% "../shots/$p.png"; done
rm -rf "$TMP"
echo packs/roll/page.png packs/roll/shots
