"""Writes docs/footage.svg, the footage T3 page at its default values (without them, as pump's); docs/pump.svg, the pump T3 page mid-duck; docs/t1.svg, the hypersaw T1 page at its default knob settings, thumbs/hypersaw.svg, the catalog tile (the
lumberjack's head, on transparency), thumbs/footage.svg, thumbs/flamingo.svg and thumbs/smash.svg (their catalog tiles), docs/smash.svg (the smash T3 page with its knobs only), and docs/favicon.svg, a cartridge for the site's tab;
and sets the pack's version and size on docs/index.html's card. Run it after copying the built pack to docs/packs.
Run from the repository root after ./build.sh: python3 -I docs/make_art.py, then make the tile's PNG with
"/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" --headless --hide-scrollbars --default-background-color=00000000 --window-size=300,240 --screenshot=thumbs/hypersaw.png "file://$PWD/thumbs/hypersaw.svg\""""
import os
import shutil
import re


def wrap(body, start, end=None, cls=""):
    """Wraps the group with id `start` (or every element from it up to the group with id `end`) in <g class="cls">."""
    a = body.index('<g id="%s"' % start)
    if end:
        b = body.index('<g id="%s"' % end, a)
    else:
        depth, at = 0, a
        while True:
            o, c = body.find("<g", at), body.find("</g>", at)
            if o != -1 and o < c:
                depth, at = depth + 1, o + 2
            else:
                depth, at = depth - 1, c + 4
                if depth == 0:
                    b = at + 1
                    break
    return body[:a] + '<g class="%s">' % cls + body[a:b] + "</g>\n" + body[b:]


def animated(view, body, css):
    calm = "@media (prefers-reduced-motion: reduce) { * { animation: none !important; } }"
    x, y, w, h = view.split()
    back = '<rect x="%s" y="%s" width="%s" height="%s" fill="#000"/>' % (x, y, w, h)       # its own black, so it reads on a white page too
    return '<svg xmlns="http://www.w3.org/2000/svg" viewBox="%s"><style>%s %s</style>%s%s</svg>\n' % (view, css, calm, back, body)

OFF = [-0.11002313, -0.06288439, -0.01952356, 0, 0.01991221, 0.06216538, 0.10745242]
DETUNE, SPREAD = 0.45, 0.60

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
make = open(os.path.join(root, "packs/hypersaw/hypersaw.svg.make")).read()
body = make.split("\na ", 1)[1].split("\n", 1)[1].rsplit("\nc 0 43989 7", 1)[0]
for pattern in (r'<g id="(value|name)_\d+">.*?</g>\n', r'<g id="status">.*?</g>\n', r'<line[^>]*y1="172.5"[^>]*/>\n',
                r'<g id="chip_\d+">.*?</g>\n', r'<g id="pile">.*?</g>\n'):
    body = re.sub(pattern, "", body, flags=re.S)
body = re.sub(r'<g id="eyes_shut">.*?</g>\n', "", body, flags=re.S)
for p in range(6):
    body = body.replace('<g id="teeth_%d">' % p, '<g id="teeth_%d" class="chain" style="animation-delay:-%.3fs">' % (p, (6 - p) * 0.05))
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
open(os.path.join(root, "docs/favicon.svg"), "w").write(                         # the site's tab: one of its cartridges, in the first card's red
    '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32">'
    '<path d="M5,3.5 Q5,1.5 7,1.5 H25 Q27,1.5 27,3.5 V25 Q27,27 25,27 H7 Q5,27 5,25Z" fill="#fbe0dc" stroke="#e0312b" stroke-width="2.4" stroke-linejoin="round"/>'
    '<path d="M10,7 H22" stroke="#e0312b" stroke-width="2" stroke-linecap="round"/>'
    '<rect x="8.5" y="11.5" width="15" height="11" rx="1.5" fill="#fff" stroke="#e0312b" stroke-width="1.4"/>'
    '<rect x="10.5" y="13.5" width="11" height="5" rx="0.6" fill="#1c1d1f"/>'
    '<path d="M10,27 V30.5 H22 V27" fill="none" stroke="#e0312b" stroke-width="1.6" stroke-linejoin="round"/>'
    '<path d="M12.5,28 V30 M15,28 V30 M17.5,28 V30 M20,28 V30" stroke="#e0312b" stroke-width="1"/></svg>\n')
print("wrote docs/favicon.svg")
body = wrap(body, "saw", cls="buzz")
body = re.sub(r' id="[^"]*"', "", body)
svg = animated("0 -28 480 224", body,
               ".chain { opacity: 0; animation: chain .3s steps(1) infinite; } @keyframes chain { 0% { opacity: 1; } 16.6% { opacity: 0; } }"
               " .buzz { animation: buzz .12s steps(1) infinite; } @keyframes buzz { 0% { transform: translate(0, 0); } 33% { transform: translate(.6px, -.4px); } 66% { transform: translate(-.4px, .5px); } }")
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
    body = wrap(body, "pulse_%d" % k, cls="flow\" style=\"animation-delay:%.2fs" % (k * 0.08))
for k, (dx, dy) in enumerate([(0, 2), (0.4, 5), (8, 6.2), (20, 7.5), (0, 0), (0, 0)]):
    body = body.replace('<g id="spit_%d">' % k, '<g id="spit_%d"%s>' % (k, ' visibility="hidden"' if k > 3 else ' transform="translate(%s %s)"' % (dx, dy)))
    if k <= 3:
        body = wrap(body, "spit_%d" % k, cls="flow\" style=\"animation-delay:%.2fs" % (0.4 + k * 0.03))
pulses = re.findall(r'<g class="flow" style="animation-delay:[\d.]+s"><g id="pulse_\d+".*?</g>\n</g>\n', body, flags=re.S)
for g in pulses:
    body = body.replace(g, "")
body += "".join(pulses)
body = wrap(body, "water", cls="duck")
body = wrap(body, "float", cls="duck")
body = wrap(body, "wheel", cls="turn")
body = wrap(body, "pump", cls="shudder")
body = body.replace('<g id="led_on">', '<g id="led_on" class="led">')
body = re.sub(r' id="[^"]*"', "", body)
pump_css = (".duck { animation: duck .5s cubic-bezier(.2, .8, .3, 1) infinite; } @keyframes duck { 0% { transform: translateY(26px); } 100% { transform: translateY(0); } }"
            " .turn { transform-box: view-box; transform-origin: 240px 114px; animation: turn 8s linear infinite; } @keyframes turn { to { transform: rotate(360deg); } }"
            " .shudder { animation: shudder .5s steps(1) infinite; } @keyframes shudder { 0% { transform: translate(.8px, 0); } 10% { transform: translate(-.8px, .4px); } 20% { transform: translate(0, 0); } }"
            " .flow { opacity: 0; animation: flow .5s linear infinite; } @keyframes flow { 0% { opacity: 1; } 30% { opacity: 0; } }"
            " .led { animation: led .5s steps(1) infinite; } @keyframes led { 0% { opacity: 1; } 30% { opacity: 0; } }")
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
open(os.path.join(root, "docs/pump.svg"), "w").write(animated("0 0 480 224", body, pump_css))
print("wrote docs/pump.svg")
recipe = open(os.path.join(root, "packs/pump/recipe.json")).read()
version = re.search(r'"version": (\d+)', recipe).group(1)
size = os.path.getsize(os.path.join(root, "docs/packs/pump.pack")) / 1000
page = open(os.path.join(root, "docs/index.html")).read()
page, found = re.subn(r"effect · v\d+ · [\d.]+ KB(?=</span>(?:<button class=\"log-btn\" type=\"button\">Changelog</button></div>)?<a class=\"dl\" href=\"packs/pump.pack\")", "effect · v%s · %.1f KB" % (version, size), page)
assert found == 1, "docs/index.html: pump's version and size line is gone"
open(os.path.join(root, "docs/index.html"), "w").write(page)
print("docs/index.html: pump v%s, %.1f KB" % (version, size))


vhs = open(os.path.join(root, "packs/footage/footage.svg.make")).read()
body = vhs.split("\na ", 1)[1].split("\n", 1)[1].split("<g id=\"status_off\"", 1)[0]
body = wrap(body, "bleed_b", "speck_0", cls="walk")
body = re.sub(r'<g id="(?:num_|mode_|rate_|name_|speck_|band|eyes|tc_)[^"]*" visibility="hidden">.*?</g>\n', "", body, flags=re.S)
body = re.sub(r'<g id="name_[^"]*">.*?</g>\n', "", body, flags=re.S)
body = body.replace('<g id="bleed_b">', '<g id="bleed_b" class="jb">').replace('<g id="bleed_r">', '<g id="bleed_r" class="jr">')
for part, cls in [("leg_n_w", "leg"), ("leg_f_w", "leg back"), ("arm_n_w", "arm back"), ("arm_f_w", "arm")]:
    body = body.replace('<g id="%s">' % part, '<g id="%s" class="%s">' % (part, cls))
body = body.replace('<circle id="dot"', '<circle id="dot" class="blink"')
body = re.sub(r' id="[^"]*"', "", body)
vhs_css = (".walk { animation: walk 36s linear infinite; animation-delay: -18s; } @keyframes walk { from { transform: translateX(-310px); } to { transform: translateX(310px); } }"
           " .leg, .arm { transform-box: view-box; animation: swing 1.6s ease-in-out infinite alternate; }"
           " .leg { transform-origin: 240px 140.8px; } .arm { transform-origin: 247.7px 76.8px; animation-name: reach; } .back { animation-delay: -1.6s; }"
           " @keyframes swing { from { transform: rotate(-14deg); } to { transform: rotate(14deg); } } @keyframes reach { from { transform: rotate(16deg); } to { transform: rotate(-16deg); } }"
           " .jb { animation: jb .4s steps(1) infinite; } .jr { animation: jr .4s steps(1) infinite; }"
           " @keyframes jb { 0% { transform: translate(-4px, 0); } 25% { transform: translate(-6px, 1px); } 50% { transform: translate(-3px, -1px); } 75% { transform: translate(-5px, 0); } }"
           " @keyframes jr { 0% { transform: translate(4px, 0); } 25% { transform: translate(3px, -1px); } 50% { transform: translate(6px, 1px); } 75% { transform: translate(5px, 0); } }"
           " .blink { animation: blink 1.4s steps(1) infinite; } @keyframes blink { 50% { opacity: 0; } }")
open(os.path.join(root, "docs/footage.svg"), "w").write(animated("0 0 480 224", body, vhs_css))
print("wrote docs/footage.svg")
recipe = open(os.path.join(root, "packs/footage/recipe.json")).read()
version = re.search(r'"version": (\d+)', recipe).group(1)
size = os.path.getsize(os.path.join(root, "docs/packs/footage.pack")) / 1000
page = open(os.path.join(root, "docs/index.html")).read()
page, found = re.subn(r"effect · v\d+ · [\d.]+ KB(?=</span>(?:<button class=\"log-btn\" type=\"button\">Changelog</button></div>)?<a class=\"dl\" href=\"packs/footage.pack\")", "effect · v%s · %.1f KB" % (version, size), page)
assert found == 1, "docs/index.html: footage's version and size line is gone"
open(os.path.join(root, "docs/index.html"), "w").write(page)
print("docs/index.html: footage v%s, %.1f KB" % (version, size))


flamingo = open(os.path.join(root, "packs/flamingo/flamingo.svg.make")).read()
body = flamingo.split("\na ", 1)[1].split("\n", 1)[1].split("<g id=\"status_off\"", 1)[0]
import importlib.util
spec = importlib.util.spec_from_file_location("flamingo_picture", os.path.join(root, "packs/flamingo/make_picture.py"))
flamingo_picture = importlib.util.module_from_spec(spec)
spec.loader.exec_module(flamingo_picture)
body = re.sub(r'<g id="neck_still">.*?</g>\n', "", body, flags=re.S)
POSES, CYCLE = 32, 1.6
body += "".join('<g class="pose" style="animation-delay:-%.3fs">%s</g>\n' % ((POSES - k) * CYCLE / POSES, flamingo_picture.neck(5.5, k / POSES)) for k in range(POSES))
for k in range(2):
    body = body.replace('<g id="ring_%d" visibility="hidden">' % k, '<g id="ring_%d" class="ring" style="animation-delay:-%.1fs">' % (k, k * 1.2))
body = re.sub(r'<g id="[^"]*" visibility="hidden">.*?</g>\n', "", body, flags=re.S)
body = re.sub(r' id="[^"]*"', "", body)
flamingo_css = (".pose { opacity: 0; animation: pose 1.6s steps(1) infinite; } @keyframes pose { 0% { opacity: 1; } 3.125% { opacity: 0; } }"
                " .ring { animation: ring 2.4s linear infinite; }"
                " @keyframes ring { from { transform: translate(246px, 158px) scale(.4, .3); opacity: 1; } to { transform: translate(246px, 158px) scale(2.8, 1.3); opacity: 0; } }")
open(os.path.join(root, "docs/flamingo.svg"), "w").write(animated("0 0 480 224", body, flamingo_css))
print("wrote docs/flamingo.svg")
recipe = open(os.path.join(root, "packs/flamingo/recipe.json")).read()
version = re.search(r'"version": (\d+)', recipe).group(1)
size = os.path.getsize(os.path.join(root, "docs/packs/flamingo.pack")) / 1000
page = open(os.path.join(root, "docs/index.html")).read()
page, found = re.subn(r"effect · v\d+ · [\d.]+ KB(?=</span>(?:<button class=\"log-btn\" type=\"button\">Changelog</button></div>)?<a class=\"dl\" href=\"packs/flamingo.pack\")", "effect · v%s · %.1f KB" % (version, size), page)
assert found == 1, "docs/index.html: flamingo's version and size line is gone"
open(os.path.join(root, "docs/index.html"), "w").write(page)
print("docs/index.html: flamingo v%s, %.1f KB" % (version, size))


import importlib.util as _iu
_spec = _iu.spec_from_file_location("footage_picture", os.path.join(root, "packs/footage/make_picture.py"))
_fp = _iu.module_from_spec(_spec)
_spec.loader.exec_module(_fp)
_at = lambda x, y: (75 + x * 0.72, 104 + y * 0.9)
_fig = " ".join(_fp.mapped(d, _at) for d in (_fp.LEG, _fp.ARM, _fp.TORSO))
footage_tile = ('<svg xmlns="http://www.w3.org/2000/svg" width="300" height="240" viewBox="0 0 150 120">'
                '<path d="M18,22 V12 H30 M120,12 H132 V22 M18,98 V108 H30 M120,108 H132 V98" fill="none" stroke="#111111" stroke-width="5" stroke-linecap="round" stroke-linejoin="round"/>'
                '<path d="M44,104 H110" stroke="#111111" stroke-width="5" stroke-linecap="round"/>'
                '<path fill="#111111" stroke="#111111" stroke-width="2.5" stroke-linejoin="round" d="%s"/>'
                '<circle fill="#FFFFFF" cx="%s" cy="%s" r="1.8"/><circle fill="#E52817" cx="36" cy="26" r="6"/></svg>\n'
                % (_fig, _fp.n(_at(28, -73)[0]), _fp.n(_at(28, -73)[1])))
open(os.path.join(root, "thumbs/footage.svg"), "w").write(footage_tile)
print("wrote thumbs/footage.svg")
flamingo_tile = ('<svg xmlns="http://www.w3.org/2000/svg" width="300" height="240" viewBox="0 0 150 120">'
                 '<path d="M30,100 C38,95 46,95 54,100 C62,105 70,105 78,100 C86,95 94,95 102,100 C110,105 118,105 124,101" fill="none" stroke="#4C7DA8" stroke-width="5" stroke-linecap="round"/>'
                 '<path d="M74,66 L76,82 L74,98 M68,66 L63,80 L74,77" fill="none" stroke="#111111" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"/>'
                 '<path fill="#F28AA0" d="M48,54 C48,44 60,38 74,40 C86,42 94,48 92,56 C90,64 78,70 66,68 C56,67 48,62 48,54z"/>'
                 '<path d="M84,46 C96,36 96,26 88,19 C83,14 86,9 92,10" fill="none" stroke="#111111" stroke-width="5" stroke-linecap="round"/>'
                 '<circle cx="97" cy="12" r="6.5" fill="#FFFFFF" stroke="#111111" stroke-width="4"/>'
                 '<path d="M103,10 C108,9 113,11 115,17" fill="none" stroke="#111111" stroke-width="4.5" stroke-linecap="round"/>'
                 '<circle cx="98" cy="11" r="1.7" fill="#111111"/></svg>\n')
open(os.path.join(root, "thumbs/flamingo.svg"), "w").write(flamingo_tile)
print("wrote thumbs/flamingo.svg")
# smash: the flat-top at rest with its knobs at their starting places, the number windows and names left out, steam rising.
_spec = _iu.spec_from_file_location("smash_picture", os.path.join(root, "packs/smash/make_picture.py"))
_sp = _iu.module_from_spec(_spec)
_spec.loader.exec_module(_sp)
smash = open(os.path.join(root, "packs/smash/smash.svg.make")).read()
body = smash.split("\na ", 1)[1].split("\n", 1)[1].split("<g id=\"status_off\"", 1)[0]
# The burger on a loop, from the same poses the unit shows: at rest, the spatula comes down and squashes it (the patty
# hardest), it lets go and the parts puff up past rest, and it settles. Each step is (low, mid, high) poses.
KEYS = [(0, (4, 4, 4)), (0.15, (4, 4, 4)), (0.27, (1, 2, 3)), (0.42, (1, 2, 3)), (0.68, (6, 6, 7)), (0.84, (5, 5, 5)), (1, (4, 4, 4))]
FRAMES, LOOP = 24, 1.6                                       # 15 frames a second


def _pose_at(f):
    for (t0, a), (t1, b) in zip(KEYS, KEYS[1:]):
        if t0 <= f <= t1:
            s = (f - t0) / (t1 - t0) if t1 > t0 else 0
            return tuple(int(round(x + (y - x) * s)) for x, y in zip(a, b))
    return KEYS[-1][1]


STEPS = [_pose_at(k / FRAMES) for k in range(FRAMES)]
_, rest, heights, lettuce_h = _sp.burger()
mid = _sp.POSES // 2
moves = {name: [] for name in ("cheese", "tomato", "lettuce", "bun", "cook")}
for low, mids, high in STEPS:
    cheese = rest["patty"] - heights["patty"][low]
    tomato = cheese - heights["cheese"][mids]
    lettuce = tomato - heights["tomato"][mids] + 1
    bun = lettuce - (lettuce_h - 2)
    top = bun - heights["bun"][high]
    press = max(0, min(mid, mid - min(low, mids, high))) / mid
    for name, y in (("cheese", cheese), ("tomato", tomato), ("lettuce", lettuce), ("bun", bun), ("cook", top - 18 + press * 12)):
        moves[name].append((y - rest[name]) * _sp.SCALE)
at = lambda k: "%.1f%%" % (k * 100 / len(STEPS))
smash_steps = ""
for name, ys in moves.items():
    body = body.replace('<g id="%s">' % name, '<g class="m_%s">' % name, 1)
    smash_steps += " .m_%s { animation: m_%s %ss steps(1) infinite; } @keyframes m_%s { %s }" % (
        name, name, LOOP, name, " ".join("%s { transform: translateY(%.1fpx); }" % (at(k), y) for k, y in enumerate(ys)))
for layer, band in (("patty", 0), ("cheese", 1), ("tomato", 1), ("bun", 2)):
    for k in range(_sp.POSES):
        on = [step[band] == k for step in STEPS]
        if not any(on):
            body = re.sub(r'<g id="%s_%d"[^>]*>.*?</g>\n' % (layer, k), "", body, flags=re.S)
            continue
        body = re.sub(r'<g id="%s_%d"[^>]*>' % (layer, k), '<g class="p_%s_%d">' % (layer, k), body)
        smash_steps += " .p_%s_%d { animation: p_%s_%d %ss steps(1) infinite; } @keyframes p_%s_%d { %s }" % (
            layer, k, layer, k, LOOP, layer, k, " ".join("%s { opacity: %d; }" % (at(i), o) for i, o in enumerate(on)))
body = re.sub(r'<g id="[^"]*" visibility="hidden">.*?</g>\n', "", body, flags=re.S)
body = re.sub(r'<g id="(?:window|drum)_\d">.*?</g>\n', "", body, flags=re.S)
for i, sx in enumerate(_sp.SLOT_X):
    angle = -135 + [70, 70, 20, 30][i] * 2.7
    body = body.replace('<g id="ptr_%d">' % i, '<g transform="translate(%s %s) rotate(%s)">' % (sx + _sp.DIAL_DX, _sp.DIAL_Y, _sp.n(angle)))
for k in range(3):
    body = body.replace('<g id="steam_%d">' % k, '<g class="steam" style="animation-delay:-%.1fs">' % (k * 0.8))
body = re.sub(r' id="[^"]*"', "", body)
smash_css = (".steam { animation: steam 2.4s cubic-bezier(.2, .7, .4, 1) infinite; }"
             " @keyframes steam { 0% { transform: translate(0, 0); opacity: 0; } 12% { opacity: 1; } 35% { transform: translate(3px, -24px); }"
             " 65% { transform: translate(-3px, -38px); } 80% { opacity: 1; } 100% { transform: translate(1px, -46px); opacity: 0; } }" + smash_steps)
open(os.path.join(root, "docs/smash.svg"), "w").write(animated("0 0 480 224", body, smash_css))
print("wrote docs/smash.svg")
recipe = open(os.path.join(root, "packs/smash/recipe.json")).read()
version = re.search(r'"version": (\d+)', recipe).group(1)
size = os.path.getsize(os.path.join(root, "docs/packs/smash.pack")) / 1000
page = open(os.path.join(root, "docs/index.html")).read()
page, found = re.subn(r"effect · v\d+ · [\d.]+ KB(?=</span>(?:<button class=\"log-btn\" type=\"button\">Changelog</button></div>)?<a class=\"dl\" href=\"packs/smash.pack\")", "effect · v%s · %.1f KB" % (version, size), page)
assert found == 1, "docs/index.html: smash's version and size line is gone"
open(os.path.join(root, "docs/index.html"), "w").write(page)
print("docs/index.html: smash v%s, %.1f KB" % (version, size))
smash_tile = ('<svg xmlns="http://www.w3.org/2000/svg" width="300" height="240" viewBox="0 0 150 120">'
              '<path d="M30,56 H120 C121,33 101,16 75,16 C49,16 29,33 30,56z" fill="none" stroke="#111111" stroke-width="5" stroke-linejoin="round"/>'
              '<path d="M54,32 L60,30 M73,25 L79,26 M95,31 L100,35 M64,42 L70,41 M86,41 L91,43" stroke="#111111" stroke-width="4" stroke-linecap="round"/>'
              '<path d="M26,64 L34,59 L42,64 L50,59 L58,64 L66,59 L74,64 L82,59 L90,64 L98,59 L106,64 L114,59 L122,64" fill="none" stroke="#5DAA5B" stroke-width="5" stroke-linecap="round" stroke-linejoin="round"/>'
              '<path d="M26,70 H124 V75 H112 C109,75 108,77 107,80 C106,84 102,84 101,80 C100,77 99,75 96,75 H78 C75,75 74,78 73,82 C72,86 68,86 67,82 C66,78 65,75 62,75 H48 C45,75 44,77 43,80 C42,84 38,84 37,80 C36,77 35,75 32,75 H26z" fill="#F0642A" stroke="#111111" stroke-width="3.5" stroke-linejoin="round"/>'
              '<path d="M34,80 H116 C121,80 124,83 124,88 C124,93 121,96 116,96 H34 C29,96 26,93 26,88 C26,83 29,80 34,80z" fill="#111111"/>'
              '<path d="M38,101 H112 C116,101 118,103 118,106 C118,109 116,110 112,110 H38 C34,110 32,109 32,106 C32,103 34,101 38,101z" fill="none" stroke="#111111" stroke-width="5" stroke-linejoin="round"/></svg>\n')
open(os.path.join(root, "thumbs/smash.svg"), "w").write(smash_tile)
print("wrote thumbs/smash.svg")
for name in ("hypersaw", "pump", "footage", "flamingo", "smash"):                      # the site shows each tile beside its pack's name
    shutil.copy(os.path.join(root, "thumbs", name + ".svg"), os.path.join(root, "docs/thumbs", name + ".svg"))
print("copied the tiles to docs/thumbs")
# laundromat: the shop without its dials; a sound comes in and the washers wake one after another down the row,
# their drums rocking while their repeat plays, then fall asleep again.
_spec = _iu.spec_from_file_location("laundromat_picture", os.path.join(root, "packs/laundromat/make_picture.py"))
_lp = _iu.module_from_spec(_spec)
_spec.loader.exec_module(_lp)
laundromat = open(os.path.join(root, "packs/laundromat/laundromat.svg.make")).read()
body = laundromat.split("\na ", 1)[1].split("\n", 1)[1].split("<g id=\"status_off\"", 1)[0]


def _span(body, gid):
    a = body.index('<g id="%s"' % gid)
    depth, at = 0, a
    while True:
        o, c = body.find("<g", at), body.find("</g>", at)
        if o != -1 and o < c:
            depth, at = depth + 1, o + 2
        else:
            depth, at = depth - 1, c + 4
            if depth == 0:
                return a, at + 1


def _drop(body, gid):
    a, b = _span(body, gid)
    return body[:a] + body[b:]


def _shown(body, gid):
    return body.replace('<g id="%s" visibility="hidden">' % gid, '<g id="%s">' % gid, 1)


body = _drop(body, "dials")
body = _shown(body, "hand_3")
body = body.replace('<g id="hand_0">', '<g id="hand_0" visibility="hidden">', 1)
LOOP, STEP = 4.8, 0.32
laundromat_css = (".up { opacity: 0; animation: up %ss steps(1) infinite; } .down { animation: down %ss steps(1) infinite; }"
                  " @keyframes up { 0%% { opacity: 1; } 14%% { opacity: 0; } } @keyframes down { 0%% { opacity: 0; } 14%% { opacity: 1; } }"
                  " .rock { animation: rock %ss ease-in-out infinite; }"
                  " @keyframes rock { 0%% { transform: rotate(0deg); } 3%% { transform: rotate(-38deg); } 7%% { transform: rotate(30deg); } 11%% { transform: rotate(-16deg); } 16%% { transform: rotate(0deg); } 100%% { transform: rotate(0deg); } }"
                  % (LOOP, LOOP, LOOP))
for m in range(_lp.MACHINES):
    delay = "animation-delay:%.2fs" % (m * STEP)
    body = body.replace('<g id="eye_%d_0">' % m, '<g class="down" style="%s">' % delay, 1)
    body = body.replace('<g id="eye_%d_1" visibility="hidden">' % m, '<g class="up" style="%s">' % delay, 1)
    body = body.replace('<g id="mouth_%d_0">' % m, '<g class="down" style="%s">' % delay, 1)
    body = body.replace('<g id="mouth_%d_1" visibility="hidden">' % m, '<g class="up" style="%s">' % delay, 1)
    a, b = _span(body, "drum_%d" % m)
    inner = body[a:b].replace('<g id="drum_%d">' % m, '<g class="rock" style="%s">' % delay, 1)
    body = body[:a] + '<g transform="translate(%s %s)">' % (_lp.n(_lp.X0 + m * _lp.W + _lp.W / 2), _lp.n(_lp.Y0 + 24 + (_lp.H - 24) / 2)) + inner + "</g>\n" + body[b:]
    for k in range(min(_lp.LA_BUBBLES[m] if hasattr(_lp, "LA_BUBBLES") else 9, round((m + 1) * 1.1 * 0.55))):
        body = _shown(body, "bub_%d_%d" % (m, k))
    body = body.replace('<g id="bubs_%d">' % m, '<g transform="translate(0 %s)">' % _lp.n(_lp.Y0 + 24 + (_lp.H - 24) / 2 - 2 * 0.55 * _lp.DOOR_R * 2 / (_lp.LEVELS - 1)), 1)
while True:
    m = re.search(r'<g id="([^"]*)" visibility="hidden">', body)
    if not m:
        break
    body = _drop(body, m.group(1))
body = re.sub(r' id="[^"]*"', "", body)
open(os.path.join(root, "docs/laundromat.svg"), "w").write(animated("0 0 480 224", body, laundromat_css))
print("wrote docs/laundromat.svg")
recipe = open(os.path.join(root, "packs/laundromat/recipe.json")).read()
version = re.search(r'"version": (\d+)', recipe).group(1)
size = os.path.getsize(os.path.join(root, "docs/packs/laundromat.pack")) / 1000
page = open(os.path.join(root, "docs/index.html")).read()
page, found = re.subn(r"effect · v\d+ · [\d.]+ KB(?=</span>(?:<button class=\"log-btn\" type=\"button\">Changelog</button></div>)?<a class=\"dl\" href=\"packs/laundromat.pack\")", "effect · v%s · %.1f KB" % (version, size), page)
assert found == 1, "docs/index.html: laundromat's version and size line is gone"
open(os.path.join(root, "docs/index.html"), "w").write(page)
print("docs/index.html: laundromat v%s, %.1f KB" % (version, size))
# The tile: one washer as the page draws it, in the tiles' thick lines: its top, its panel with a sleeping face, and its
# door with water, a tee and a sock inside.
_g = lambda kind, colour, x, y, size, rot: re.sub(r'stroke-width="[\d.]+"', 'stroke-width="2.6"', _lp.garment(kind, colour, x, y, size, rot)).replace('fill="#000000"', 'fill="#FFFFFF"')
_cx, _cy, _r = 75, 76, 19
_half = (_r * _r - 25) ** 0.5
laundromat_tile = ('<svg xmlns="http://www.w3.org/2000/svg" width="300" height="240" viewBox="0 0 150 120">'
                   '<path d="M40,22 L47,13 H103 L110,22" fill="none" stroke="#111111" stroke-width="4" stroke-linejoin="round" stroke-linecap="round"/>'
                   '<path d="M40,22 H110 V104 C110,108 108,110 104,110 H46 C42,110 40,108 40,104z" fill="none" stroke="#111111" stroke-width="5" stroke-linejoin="round"/>'
                   '<path d="M40,43 H110" stroke="#111111" stroke-width="3.5" stroke-linecap="round"/>'
                   '<path d="M60,30 C60,35 66,35 66,30 M84,30 C84,35 90,35 90,30 M71,35 C71,38.5 75,38.5 75,35 C75,38.5 79,38.5 79,35" fill="none" stroke="#111111" stroke-width="2.8" stroke-linecap="round"/>'
                   '<path d="M50,36 H55 M95,36 H100" stroke="#F28AA0" stroke-width="3" stroke-linecap="round"/>'
                   + '<path d="M%s,%s C%s,%s %s,%s %s,%s C%s,%s %s,%s %s,%s" fill="none" stroke="#4C7DA8" stroke-width="3" stroke-linecap="round"/>'
                   % tuple(_lp.n(v) for v in (_cx - _half, _cy + 5, _cx - _half / 2, _cy + 2, _cx - _half / 4, _cy + 8, _cx, _cy + 5, _cx + _half / 4, _cy + 2, _cx + _half / 2, _cy + 8, _cx + _half, _cy + 5))
                   + _g("tee", "#F28AA0", 67, 80, 19, -0.45) + _g("sock", "#F2C14E", 85, 81, 16, 0.55)
                   + '<circle cx="%d" cy="%d" r="%d" fill="none" stroke="#111111" stroke-width="2.5"/>' % (_cx, _cy, _r)
                   + '<circle cx="%d" cy="%d" r="%d" fill="none" stroke="#111111" stroke-width="5"/>' % (_cx, _cy, _r + 7)
                   + '<path d="%s" fill="none" stroke="#111111" stroke-width="2" stroke-linecap="round"/>' % _lp.arc(_cx, _cy, _r - 4, 3.6, 4.4)
                   + '<path d="M103.5,70 V82" stroke="#111111" stroke-width="4.5" stroke-linecap="round"/></svg>\n')
open(os.path.join(root, "thumbs/laundromat.svg"), "w").write(laundromat_tile)
print("wrote thumbs/laundromat.svg")
shutil.copy(os.path.join(root, "thumbs/laundromat.svg"), os.path.join(root, "docs/thumbs/laundromat.svg"))
# roll: its tile is a glazed cinnamon roll unrolling into a strip of dough with notes on it, like a piano roll's.
import math as _m
_sp = " L".join("%.1f,%.1f" % (40 + _m.cos(t * 3.2 * 2 * _m.pi) * (2 + t * 22), 64 + _m.sin(t * 3.2 * 2 * _m.pi) * (2 + t * 22)) for t in (i / 90 for i in range(91)))
_bar = lambda x, y, w, c: '<rect x="%d" y="%d" width="%d" height="6" rx="3" fill="%s" stroke="#111111" stroke-width="2.3"/>' % (x, y, w, c)
roll_tile = ('<svg xmlns="http://www.w3.org/2000/svg" width="300" height="240" viewBox="0 0 150 120">'
             '<path d="M40,36 H132 C136,36 138,38 138,42 V86 C138,90 136,92 132,92 H40z" fill="#F2C27A" stroke="#111111" stroke-width="5" stroke-linejoin="round"/>'
             '<path d="M74,46 C90,44 110,47 132,45 M74,64 C92,62 112,66 132,63 M74,82 C90,80 108,83 132,81" fill="none" stroke="#D9A35E" stroke-width="2" stroke-linecap="round"/>'
             + _bar(76, 50, 18, "#F4A3A3") + _bar(98, 57, 24, "#A9CFF2") + _bar(82, 70, 12, "#F3DC97") + _bar(110, 70, 18, "#AEE5BE") + _bar(96, 41, 12, "#C3B7F0") +
             '<circle cx="40" cy="64" r="28" fill="#F2C27A" stroke="#111111" stroke-width="5"/>'
             '<path d="M' + _sp + '" fill="none" stroke="#8A5A2B" stroke-width="3.4" stroke-linecap="round" stroke-linejoin="round"/>'
             '<path d="M13.5,55 A28,28 0 0 1 66.5,55 C66.8,58 65,59.5 63.8,61 C62.5,65.5 58.3,65.5 58.3,61 C58.3,58.5 56,57.5 53.8,58.6 C51.8,59.6 50.6,61 49.9,64 C48.6,71.5 43.2,71.5 43.2,64.2 C43.2,59.8 40.6,58.4 37.4,58.4 C34.4,58.4 33,60.2 32.2,62.8 C31.2,67.2 26.6,67.2 26.6,62.6 C26.6,58.8 24,57.6 20.8,58.4 C17.8,59.2 14.2,58.6 13.5,55z" fill="#FFF8EE" stroke="#111111" stroke-width="2.6" stroke-linejoin="round"/>'
             '<path d="M22,47 C27,42 33,40 39,40" fill="none" stroke="#FFFFFF" stroke-width="2.6" stroke-linecap="round"/>'
             '<path d="M22,49.6 C27,44.6 33,42.6 39,42.6" fill="none" stroke="#E7DCCB" stroke-width="0.8" stroke-linecap="round"/></svg>\n')
open(os.path.join(root, "thumbs/roll.svg"), "w").write(roll_tile)
shutil.copy(os.path.join(root, "thumbs/roll.svg"), os.path.join(root, "docs/thumbs/roll.svg"))
print("wrote thumbs/roll.svg")
# roll's page as the unit paints it, with a little pattern on it and the playhead going round; no numbers or names.
PASTEL = ["#F4A3A3", "#F7BE9E", "#F3DC97", "#DDEBA2", "#AEE5BE", "#A3DED2", "#A9CFF2", "#ADBDEA", "#C3B7F0", "#DCC9F4", "#F2B8DA", "#F4C5CE"]
DIMS = ["#5A3C3C", "#5B453A", "#595137", "#51563B", "#405446", "#3C514D", "#3E4C59", "#404556", "#484358", "#514A59", "#594450", "#59484C"]
KW, TOP, RH, ROWS, UP = 22, 11, 8, 22, 7
LOW = 50
rows = []
for r in range(ROWS):
    pitch = LOW + ROWS - 1 - r
    pc, octv = pitch % 12, pitch // 12
    blk = pc in (1, 3, 6, 8, 10)
    lane = "#07080B" if blk else ("#0F1218" if octv & 1 else "#120F15")
    y = TOP + r * RH
    rows.append('<rect x="%d" y="%d" width="%d" height="%d" fill="%s"/>' % (KW, y, 480 - KW, RH, lane))
    rows.append('<rect x="1" y="%d" width="%d" height="7" fill="%s"/>' % (y + 1, KW - 8 if blk else KW - 3, "#26292D" if blk else "#C8C9CB"))
grid = []
for u in range(0, 65, 2):
    x = KW + u * UP
    grid.append('<rect x="%d" y="%d" width="1" height="%d" fill="%s"/>' % (x, TOP, ROWS * RH, "#555759" if u % 32 == 0 else "#26292D" if u % 8 == 0 else "#14161A"))
    if u % 32 == 0:
        grid.append('<rect x="%d" y="0" width="1" height="%d" fill="#A9CFF2"/>' % (x, TOP - 1))
    elif u % 8 == 0:
        grid.append('<rect x="%d" y="%d" width="1" height="3" fill="#555759"/>' % (x, TOP - 4))
SONG = [(0, 6, 62, 120), (8, 4, 65, 90), (12, 4, 69, 100), (16, 8, 67, 110), (24, 4, 65, 70), (28, 4, 64, 80),
        (32, 6, 62, 120), (40, 4, 60, 90), (44, 4, 64, 100), (48, 12, 62, 127), (60, 4, 57, 60),
        (0, 16, 53, 70), (16, 16, 55, 70), (32, 16, 50, 70), (48, 16, 52, 70)]
notes = []
for s, ln, pitch, vel in SONG:
    r = LOW + ROWS - 1 - pitch
    x0, x1, y = KW + s * UP + 1, KW + (s + ln) * UP - 1, TOP + r * RH + 1
    fill = max(1, round(6 * vel / 127))
    c, d = PASTEL[pitch % 12], DIMS[pitch % 12]
    notes.append('<g class="n" style="--c:%s;animation-delay:%.3fs"><rect x="%d" y="%d" width="%d" height="6" fill="%s"/><rect x="%d" y="%d" width="%d" height="%d" fill="var(--c)"/><rect x="%.1f" y="%.1f" width="%d" height="5" fill="none" stroke="var(--c)" stroke-width="1"/></g>'
                 % (c, s / 64 * 4.0 - 4.0, x0, y, x1 - x0, d, x0, y + 6 - fill, x1 - x0, fill, x0 + 0.5, y + 0.5, x1 - x0 - 1))
LOOP = 4.0
roll_css = (".play { animation: play %ss linear infinite; } @keyframes play { from { transform: translateX(0); } to { transform: translateX(%dpx); } }"
            " .n rect:nth-child(2), .n rect:nth-child(3) { animation: flash %ss steps(1) infinite; animation-delay: inherit; }"
            " .n { animation-delay: inherit; } @keyframes flash { 0%% { fill: #FFF8EE; stroke: #FFF8EE; } 6%% { fill: var(--c); stroke: var(--c); } }"
            % (LOOP, 64 * UP, LOOP))
body = "".join(rows) + "".join(grid) + "".join(notes)
body += '<rect x="%d" y="%d" width="%d" height="%d" fill="none" stroke="#A9CFF2" stroke-width="1"/>' % (KW + 16 * UP, TOP + (LOW + ROWS - 1 - 67) * RH, 8 * UP, RH)
body += '<g class="play"><rect x="%d" y="%d" width="1" height="%d" fill="#F7BE9E"/></g>' % (KW, TOP, ROWS * RH)
body += '<rect x="0" y="%d" width="480" height="1" fill="#26292D"/>' % (TOP + ROWS * RH)
open(os.path.join(root, "docs/roll.svg"), "w").write(animated("0 -17 480 224", body, roll_css))
print("wrote docs/roll.svg")
recipe = open(os.path.join(root, "packs/roll/recipe.json")).read()
version = re.search(r'"version": (\d+)', recipe).group(1)
size = os.path.getsize(os.path.join(root, "docs/packs/roll.pack")) / 1000
page = open(os.path.join(root, "docs/index.html")).read()
page, found = re.subn(r"sequencer · v\d+ · [\d.]+ KB(?=</span>(?:<button class=\"log-btn\" type=\"button\">Changelog</button></div>)?<a class=\"dl\" href=\"packs/roll.pack\")", "sequencer · v%s · %.1f KB" % (version, size), page)
if found:
    open(os.path.join(root, "docs/index.html"), "w").write(page)
    print("docs/index.html: roll v%s, %.1f KB" % (version, size))
