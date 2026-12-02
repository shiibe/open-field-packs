#!/bin/sh
# Builds packs into out/: ./build.sh (every pack) or ./build.sh hypersaw
set -e
root=$(cd "$(dirname "$0")" && pwd)
[ -d "$root/open-field/open-xy/local/toolchain" ] || { echo "open-field and its Blackfin toolchain are missing: see README.md, Setup" >&2; exit 1; }
mkdir -p "$root/out"
names=${*:-$(ls "$root/packs")}
for name in $names; do
    pack="$root/packs/$name"
    [ -f "$pack/recipe.json" ] || { echo "no recipe at packs/$name" >&2; exit 1; }
    if [ -f "$pack/make_picture.py" ]; then (cd "$pack" && python3 -I make_picture.py); fi
    cd "$root/open-field"
    rm -f "$pack/${name}_card.s" "$pack/${name}_pictures.s" "$root/out/$name.pack"
    python3 -I tools/pack_build.py card --recipe "../packs/$name/recipe.json" --out "../packs/$name/${name}_card.s" > /dev/null
    if grep -q '"pictures": true' "$pack/recipe.json"; then
        python3 -I tools/pack_build.py pictures --recipe "../packs/$name/recipe.json" --out "../packs/$name/${name}_pictures.s" > /dev/null
    fi
    python3 -I tools/pack_build.py build3 --recipe "../packs/$name/recipe.json" --profile profiles/op1f-1.7.3.json --out "../out/$name.pack" | tail -1 | cut -c1-120
    mkdir -p "$root/site/public/packs" && cp "$root/out/$name.pack" "$root/site/public/packs/"
done
