#!/bin/sh
# Paints sf2go's page on the host with the base's own font, with PocketSongsGM loaded: ../page.png (twice size, for the
# manual) and the site's art, site/public/sf2go.svg: eight frames of the page, shown in turn.
set -e
cd "$(dirname "$0")"
TMP=$(mktemp -d)
sed -n '/^static const u8 FONT\[GLYPHS\]/,/^};/p' ../../../open-field/module/build_r6b_paint.cpp > "$TMP/font.h"
c++ -std=c++17 -O1 -Ishim -I"$TMP" shot.cpp -o "$TMP/shot"
"$TMP/shot" ../fonts/PocketSongsGM.sf2 "$TMP/page.ppm" 1
magick "$TMP/page.ppm" -filter point -resize 200% ../page.png
N=8
"$TMP/shot" ../fonts/PocketSongsGM.sf2 "$TMP/art" 1 $N
{
    printf '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 480 224"><style>image { image-rendering: pixelated; opacity: 0; animation: f 4s steps(1) infinite; } @keyframes f { 0%% { opacity: 1; } 12.5%% { opacity: 0; } } @media (prefers-reduced-motion: reduce) { image { animation: none; } image:first-of-type { opacity: 1; } }</style>'
    i=0
    while [ $i -lt $N ]; do
        magick "$TMP/art$i.ppm" -strip "$TMP/art$i.png"
        printf '<image width="480" height="224" style="animation-delay:%ss" href="data:image/png;base64,%s"/>' "$(echo "$i * 0.5" | bc)" "$(base64 < "$TMP/art$i.png" | tr -d '\n')"
        i=$((i + 1))
    done
    printf '</svg>\n'
} > ../../../site/public/sf2go.svg
rm -rf "$TMP"
echo packs/sf2go/page.png site/public/sf2go.svg
