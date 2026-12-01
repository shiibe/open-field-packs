"""Writes docs/vhs.svg, the vhs T3 page at its default values (without them, as pump's); docs/pump.svg, the pump T3 page mid-duck; docs/t1.svg, the hypersaw T1 page at its default knob settings, thumbs/hypersaw.svg, the catalog tile (the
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
tile = ('<g fill="none" stroke-linecap="round" stroke-linejoin="round">'
        '<path stroke="#111111" stroke-width="1.4" d="M39,72.4 C35,72.4 35,77.6 39,77.6 M67,72.4 C71,72.4 71,77.6 67,77.6"/>'
        '<path stroke="#111111" stroke-width="1.8" d="M39,68 V85 C39,88.87 42.13,92 46,92 H60 C63.87,92 67,88.87 67,85 V68"/>'
        '<path fill="#111111" fill-rule="evenodd" d="M39.5,79.5 H66.5 V85 C66.5,88.59 63.59,91.5 60,91.5 H46 C42.41,91.5 39.5,88.59 39.5,85z M49,84.5 H57 C57.83,84.5 58.5,85.17 58.5,86 C58.5,86.83 57.83,87.5 57,87.5 H49 C48.17,87.5 47.5,86.83 47.5,86 C47.5,85.17 48.17,84.5 49,84.5z"/>'
        '<circle fill="#111111" cx="47" cy="73" r="1.5"/><circle fill="#111111" cx="59" cy="73" r="1.5"/>'
        '<path fill="#E52817" d="M35.5,64 C35.5,54.5 42.8,49.5 53,49.5 C63.2,49.5 70.5,54.5 70.5,64z"/>'
        '<path fill="#8A1A10" d="M37.5,63 H68.5 C69.88,63 71,64.12 71,65.5 C71,66.88 69.88,68 68.5,68 H37.5 C36.12,68 35,66.88 35,65.5 C35,64.12 36.12,63 37.5,63z"/>'
        '<circle stroke="#111111" stroke-width="1.4" cx="53" cy="46.2" r="3.6"/></g>\n')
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


pump = open(os.path.join(root, "packs/pump/pump.svg.make")).read()
body = pump.split("\na ", 1)[1].split("\n", 1)[1].split("<g id=\"status_off\"", 1)[0]
body = re.sub(r'<g id="(?:num|rate_|status_off)[^"]*">.*?</g>\n', "", body, flags=re.S)
body = re.sub(r'<path fill="none" stroke="#A2A4A6" stroke-width="1.3"[^>]*/>\n', "", body)
cpp = open(os.path.join(root, "packs/pump/pump.cpp")).read()
path = {k: [int(v) for v in re.search(r"PATH_%s\[PATH\] = \{([^}]*)\}" % k, cpp).group(1).split(",")] for k in "XYCS"}
body = body.replace('<g id="water">', '<g id="water" transform="translate(0 -48)">')
body = body.replace('<g id="float">', '<g id="float" transform="translate(0 -11)">')
body = body.replace('<g id="wheel">', '<g id="wheel" transform="rotate(150 240 114)">')
for k, at in enumerate([8, 22, 36, 48, 58]):
    c, s_ = path["C"][at] / 1024, path["S"][at] / 1024
    e, f = path["X"][at] - (c * 240 - s_ * 160), path["Y"][at] - (s_ * 240 + c * 160)
    body = body.replace('<g id="pulse_%d">' % k, '<g id="pulse_%d" transform="matrix(%.4f %.4f %.4f %.4f %.2f %.2f)">' % (k, c, s_, -s_, c, e, f))
for k, (dx, dy) in enumerate([(0, 2), (0.4, 5), (8, 6.2), (20, 7.5), (0, 0), (0, 0)]):
    body = body.replace('<g id="spit_%d">' % k, '<g id="spit_%d"%s>' % (k, ' visibility="hidden"' if k > 3 else ' transform="translate(%s %s)"' % (dx, dy)))
body = re.sub(r' id="[^"]*"', "", body)
pump_tile = ('<svg xmlns="http://www.w3.org/2000/svg" width="300" height="240" viewBox="0 0 150 120">'
             '<g fill="none" stroke-linecap="round" stroke-linejoin="round">'
             '<path stroke="#4C7DA8" stroke-width="4" d="M48,72 C52,69 56,69 60,72 C64,75 68,75 72,72 C76,69 80,69 84,72 C88,75 92,75 96,72 C99,70 101,70 102,71"/>'
             '<path stroke="#111111" stroke-width="5" d="M22,40 H42 V104 H108 V40 H128"/>'
             '<path stroke="#111111" stroke-width="5" d="M60.5,82 H77.5 C80,82 82,84 82,86.5 V97.5 C82,100 80,102 77.5,102 H60.5 C58,102 56,100 56,97.5 V86.5 C56,84 58,82 60.5,82z"/>'
             '<path stroke="#111111" stroke-width="5" d="M69,82 V24 C69,19 72,16 77,16 H110 C115,16 118,19 118,24 V30"/>'
             '<path stroke="#111111" stroke-width="3" d="M93,64 V36"/></g>'
             '<circle fill="#E52817" cx="93" cy="72" r="6.5"/></svg>\n')
open(os.path.join(root, "thumbs/pump.svg"), "w").write(pump_tile)
print("wrote thumbs/pump.svg")
open(os.path.join(root, "docs/pump.svg"), "w").write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 8 480 208">' + body + "</svg>\n")
print("wrote docs/pump.svg")
recipe = open(os.path.join(root, "packs/pump/recipe.json")).read()
version = re.search(r'"version": (\d+)', recipe).group(1)
size = os.path.getsize(os.path.join(root, "docs/packs/pump.pack")) / 1000
page = open(os.path.join(root, "docs/index.html")).read()
page, found = re.subn(r"effect · v\d+ · [\d.]+ KB(?=</span><a class=\"dl\" href=\"packs/pump.pack\")", "effect · v%s · %.1f KB" % (version, size), page)
assert found == 1, "docs/index.html: pump's version and size line is gone"
open(os.path.join(root, "docs/index.html"), "w").write(page)
print("docs/index.html: pump v%s, %.1f KB" % (version, size))


vhs = open(os.path.join(root, "packs/vhs/vhs.svg.make")).read()
body = vhs.split("\na ", 1)[1].split("\n", 1)[1].split("<g id=\"status_off\"", 1)[0]
body = re.sub(r'<g id="(?:num_|mode_|rate_|name_|speck_|band|eyes|tc_)[^"]*" visibility="hidden">.*?</g>\n', "", body, flags=re.S)
body = re.sub(r'<g id="name_[^"]*">.*?</g>\n', "", body, flags=re.S)
body = body.replace('<g id="bleed_b">', '<g id="bleed_b" transform="translate(-3.8 0)">').replace('<g id="bleed_r">', '<g id="bleed_r" transform="translate(3.8 0)">')
body = re.sub(r' id="[^"]*"', "", body)
open(os.path.join(root, "docs/vhs.svg"), "w").write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 480 224">' + body + "</svg>\n")
print("wrote docs/vhs.svg")
recipe = open(os.path.join(root, "packs/vhs/recipe.json")).read()
version = re.search(r'"version": (\d+)', recipe).group(1)
size = os.path.getsize(os.path.join(root, "docs/packs/vhs.pack")) / 1000
page = open(os.path.join(root, "docs/index.html")).read()
page, found = re.subn(r"effect · v\d+ · [\d.]+ KB(?=</span><a class=\"dl\" href=\"packs/vhs.pack\")", "effect · v%s · %.1f KB" % (version, size), page)
assert found == 1, "docs/index.html: vhs's version and size line is gone"
open(os.path.join(root, "docs/index.html"), "w").write(page)
print("docs/index.html: vhs v%s, %.1f KB" % (version, size))
