"""Writes docs/t1.svg, the hypersaw T1 page at its default knob settings, thumbs/hypersaw.svg, the catalog tile (the
lumberjack's head, on transparency), and docs/favicon.svg, the same head for the site's tab, from the pack's own picture;
and sets the pack's version and size on docs/index.html's card. Run it after copying the built pack to docs/packs.
Run from the repository root after ./build.sh: python3 -I docs/make_art.py, then make the tile's PNG with
"/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" --headless --hide-scrollbars --default-background-color=00000000 --window-size=300,240 --screenshot=thumbs/hypersaw.png "file://$PWD/thumbs/hypersaw.svg\""""
import os
import re

OFF = [-0.11002313, -0.06288439, -0.01952356, 0, 0.01991221, 0.06216538, 0.10745242]
DETUNE, SPREAD = 0.45, 0.60

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
make = open(os.path.join(root, "packs/hypersaw/hypersaw.svg.make")).read()
body = make.split("\na ", 1)[1].split("\n", 1)[1].rsplit("\nc 0 43989 7", 1)[0]
for pattern in (r'<g id="(value|name)_\d+">.*?</g>\n', r'<g id="status">.*?</g>\n', r'<line[^>]*y1="172.5"[^>]*/>\n',
                r'<g id="chip_\d+">.*?</g>\n', r'<g id="pile">.*?</g>\n'):
    body = re.sub(pattern, "", body, flags=re.S)
body = re.sub(r'<g id="eyes_shut">.*?</g>\n', "", body, flags=re.S)
for p in range(1, 6):
    body = body.replace('<g id="teeth_%d">' % p, '<g id="teeth_%d" visibility="hidden">' % p)
curve = 0.1 * DETUNE + 0.9 * DETUNE ** 1.6
reach = 0
for i, off in enumerate(OFF):
    dy, depth = off / 0.11 * SPREAD * 24, 1 + off * curve * 1.2
    reach = max(reach, abs(dy))
    body = body.replace('<g id="blade_%d">' % i, '<g id="blade_%d" transform="matrix(%.4f 0 0 1 %.2f %.2f)">' % (i, depth, 140 * (1 - depth), dy))
half = reach + 8
mid = (half - 4) / 10
body = body.replace('<g id="plate_mid">', '<g id="plate_mid" transform="matrix(1 0 0 %.4f 0 %.2f)">' % (mid, 112 * (1 - mid)))
body = body.replace('<g id="plate_top">', '<g id="plate_top" transform="translate(0 %.2f)">' % (14 - half))
body = body.replace('<g id="plate_bot">', '<g id="plate_bot" transform="translate(0 %.2f)">' % (half - 14))
head = body[body.index('<g id="head">'):]
head = head[:head.index("</g>\n", head.index('<g id="pom">')) + 5] + "</g>\n"
head = head.replace('<g id="pom">\n<circle fill="#E6E7E8"', '<g id="pom">\n<circle fill="#A2A4A6"')
tile = re.sub(r' id="[^"]*"', "", head)
open(os.path.join(root, "thumbs/hypersaw.svg"), "w").write(
    '<svg xmlns="http://www.w3.org/2000/svg" width="300" height="240" viewBox="16.25 39.1 73.5 58.8">' + tile + "</svg>\n")
print("wrote thumbs/hypersaw.svg")
open(os.path.join(root, "docs/favicon.svg"), "w").write(
    '<svg xmlns="http://www.w3.org/2000/svg" viewBox="29 44.5 48 48">' + tile + "</svg>\n")
print("wrote docs/favicon.svg")
body = re.sub(r' id="[^"]*"', "", body)
svg = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 480 168">' + body + "</svg>\n"
open(os.path.join(root, "docs/t1.svg"), "w").write(svg)
print("wrote docs/t1.svg")
recipe = open(os.path.join(root, "packs/hypersaw/recipe.json")).read()
version = re.search(r'"version": (\d+)', recipe).group(1)
size = os.path.getsize(os.path.join(root, "docs/packs/hypersaw.pack")) / 1000
page = open(os.path.join(root, "docs/index.html")).read()
page, found = re.subn(r"synth · v\d+ · [\d.]+ KB", "synth · v%s · %.1f KB" % (version, size), page)
assert found == 1, "docs/index.html: the card's version and size line is gone"
open(os.path.join(root, "docs/index.html"), "w").write(page)
print("docs/index.html: v%s, %.1f KB" % (version, size))
