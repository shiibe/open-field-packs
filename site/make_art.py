"""Writes site/public/footage.svg, the footage T3 page at its default values (without them, as pump's); site/public/pump.svg, the pump T3 page mid-duck; site/public/t1.svg, the hypersaw T1 page at its default knob settings, thumbs/hypersaw.svg, the catalog tile (the
lumberjack's head, on transparency), thumbs/footage.svg, thumbs/flamingo.svg and thumbs/smash.svg (their catalog tiles), site/public/smash.svg (the smash T3 page with its knobs only), and site/public/favicon.svg, a cartridge for the site's tab.
The site reads each pack's version and size itself. Run from the repository root after ./build.sh: python3 -I site/make_art.py, then make the tile's PNG with
"/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" --headless --hide-scrollbars --default-background-color=00000000 --window-size=300,240 --screenshot=thumbs/hypersaw.png "file://$PWD/thumbs/hypersaw.svg\""""
import math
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
DETUNE, SPREAD, DRAWN = 0.45, 0.60, (6, 0, 5, 1, 3)
TURN = -900 / 65536 * 360                                                               # the saw in the log, as the page holds it

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
make = open(os.path.join(root, "packs/hypersaw/hypersaw.svg.make")).read()
body = make.split("\na ", 1)[1].split("\n", 1)[1].rsplit("\nc 0 43989 7", 1)[0]
for pattern in (r'<g id="(value|name)_\d+">.*?</g>\n', r'<g id="(status|rule)">.*?</g>\n'):
    body = re.sub(pattern, "", body, flags=re.S)
curve = 0.1 * DETUNE + 0.9 * DETUNE ** 1.6
reach = 0
saw = "rotate(%.4f 115 112)" % TURN
for i in DRAWN:
    dy = OFF[i] / 0.11 * SPREAD * 24
    reach = max(reach, abs(dy))
    body = body.replace('<g id="blade_%d">' % i, '<g id="blade_%d" transform="%s translate(0 %.2f)">' % (i, saw, dy))
    lag = OFF[i] / 0.11 * 0.11 * curve * 24 % 6                                        # detune sets each saw's teeth out of step
    for p in range(6):
        k = "" if i == 3 else "_2"
        body = body.replace('<g id="teeth_%d_%d%s" visibility="hidden">' % (i, p, k),
                            '<g id="teeth_%d_%d%s" class="chain" style="animation-delay:-%.3fs">' % (i, p, k, ((6 - p + lag) % 6) * 0.05))
half = reach + 8
mid = (half - 4) / 10
for name, local in (("handle", ""), ("body", ""), ("starter", ""), ("plate_mid", " matrix(1 0 0 %.4f 0 %.2f)" % (mid, 112 * (1 - mid))),
                    ("plate_top", " translate(0 %.2f)" % (14 - half)), ("plate_bot", " translate(0 %.2f)" % (half - 14))):
    body = body.replace('<g id="%s">' % name, '<g id="%s" transform="%s%s">' % (name, saw, local))
c, s_ = math.cos(math.radians(TURN)), math.sin(math.radians(TURN))
for k, (sx, sy, gx, gy) in enumerate(((68, 101, 112.5, 78.5), (70, 118, 91, 116)), 1):     # each arm turns and stretches from its shoulder to its grip
    hx, hy = 115 + (gx - 115) * c - (gy - 112) * s_, 112 + (gx - 115) * s_ + (gy - 112) * c
    vx, vy, wx, wy = gx - sx, gy - sy, hx - sx, hy - sy
    n = vx * vx + vy * vy
    al, be = (wx * vx + wy * vy) / n, (wy * vx - wx * vy) / n
    body = body.replace('<g id="arm_%d">' % k, '<g id="arm_%d" transform="matrix(%.4f %.4f %.4f %.4f %.3f %.3f)">' % (k, al, be, -be, al, sx - (al * sx - be * sy), sy - (be * sx + al * sy)))
    body = body.replace('<g id="hand_%d">' % k, '<g id="hand_%d" transform="translate(%.3f %.3f)">' % (k, hx - gx, hy - gy))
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
open(os.path.join(root, "site/public/favicon.svg"), "w").write(                         # the site's tab: one of its cartridges, in the first card's red
    '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32">'
    '<path d="M5,3.5 Q5,1.5 7,1.5 H25 Q27,1.5 27,3.5 V25 Q27,27 25,27 H7 Q5,27 5,25Z" fill="#fbe0dc" stroke="#e0312b" stroke-width="2.4" stroke-linejoin="round"/>'
    '<path d="M10,7 H22" stroke="#e0312b" stroke-width="2" stroke-linecap="round"/>'
    '<rect x="8.5" y="11.5" width="15" height="11" rx="1.5" fill="#fff" stroke="#e0312b" stroke-width="1.4"/>'
    '<rect x="10.5" y="13.5" width="11" height="5" rx="0.6" fill="#1c1d1f"/>'
    '<path d="M10,27 V30.5 H22 V27" fill="none" stroke="#e0312b" stroke-width="1.6" stroke-linejoin="round"/>'
    '<path d="M12.5,28 V30 M15,28 V30 M17.5,28 V30 M20,28 V30" stroke="#e0312b" stroke-width="1"/></svg>\n')
print("wrote site/public/favicon.svg")
for name in ("handle", "body", "starter", "plate_mid", "plate_top", "plate_bot") + tuple("blade_%d" % i for i in DRAWN):
    body = wrap(body, name, cls="buzz")
body = re.sub(r' id="[^"]*"', "", body)
svg = animated("0 -28 480 224", body,
               ".chain { opacity: 0; animation: chain .3s steps(1) infinite; } @keyframes chain { 0% { opacity: 1; } 16.7% { opacity: 0; } }"
               " .buzz { animation: buzz .12s steps(1) infinite; } @keyframes buzz { 0% { transform: translate(0, 0); } 33% { transform: translate(.6px, -.4px); } 66% { transform: translate(-.4px, .5px); } }")
open(os.path.join(root, "site/public/t1.svg"), "w").write(svg)
print("wrote site/public/t1.svg")


pump = open(os.path.join(root, "packs/pump/pump.svg.make")).read()
body = pump.split("\na ", 1)[1].split("\n", 1)[1].split("<g id=\"status_off\"", 1)[0]
body = re.sub(r'<g id="(?:num|rate_|status_off|name_)[^"]*">.*?</g>\n', "", body, flags=re.S)
body = re.sub(r'<path fill="none" stroke="#A2A4A6" stroke-width="1.3"[^>]*/>\n', "", body)
cpp = open(os.path.join(root, "packs/pump/pump.cpp")).read()
path = {k: [int(v) for v in re.search(r"PATH_%s\[PATH\] = \{([^}]*)\}" % k, cpp).group(1).split(",")] for k in "XYCS"}
body = body.replace('<g id="water">', '<g id="water" transform="translate(0 -48)">')
body = body.replace('<g id="float">', '<g id="float" transform="translate(0 -11)">')
body = body.replace('<g id="wheel">', '<g id="wheel" transform="rotate(90 240 114)">')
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
open(os.path.join(root, "site/public/pump.svg"), "w").write(animated("0 0 480 224", body, pump_css))
print("wrote site/public/pump.svg")


vhs = open(os.path.join(root, "packs/footage/footage.svg.make")).read()
body = vhs.split("\na ", 1)[1].split("\n", 1)[1].split("<g id=\"status_off\"", 1)[0].split("<g id=\"lid\"", 1)[0]
body = wrap(body, "fig_w", "speck_0", cls="walk")
body = re.sub(r'<g id="(?:num_|mode_|rate_|name_|speck_|band|eyes|tc_)[^"]*" visibility="hidden">.*?</g>\n', "", body, flags=re.S)
body = re.sub(r'<g id="name_[^"]*">.*?</g>\n', "", body, flags=re.S)
for part, cls in [("leg_n_w", "leg"), ("leg_f_w", "leg back"), ("arm_n_w", "arm back"), ("arm_f_w", "arm")]:
    body = body.replace('<g id="%s">' % part, '<g id="%s" class="%s">' % (part, cls))
body = body.replace('<g id="dot">', '<g id="dot" class="blink">')
body = re.sub(r' id="[^"]*"', "", body)
vhs_css = (".walk { animation: walk 36s linear infinite; animation-delay: -18s; } @keyframes walk { from { transform: translateX(-310px); } to { transform: translateX(310px); } }"
           " .leg, .arm { transform-box: view-box; animation: swing 1.6s ease-in-out infinite alternate; }"
           " .leg { transform-origin: 240px 140.8px; } .arm { transform-origin: 247.7px 76.8px; animation-name: reach; } .back { animation-delay: -1.6s; }"
           " @keyframes swing { from { transform: rotate(-14deg); } to { transform: rotate(14deg); } } @keyframes reach { from { transform: rotate(16deg); } to { transform: rotate(-16deg); } }"
           " .blink { animation: blink 1.4s steps(1) infinite; } @keyframes blink { 50% { opacity: 0; } }")
open(os.path.join(root, "site/public/footage.svg"), "w").write(animated("0 0 480 224", body, vhs_css))
print("wrote site/public/footage.svg")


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
open(os.path.join(root, "site/public/flamingo.svg"), "w").write(animated("0 0 480 224", body, flamingo_css))
print("wrote site/public/flamingo.svg")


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
body = smash.split("\na ", 1)[1].split("\n", 1)[1].split("<g id=\"status_off\"", 1)[0].split("<g id=\"lid\"", 1)[0]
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
_sp.kitchen()
for k, (tx, ty) in enumerate(_sp.TICKETS):
    body = body.replace('<g id="ticket_%d">' % k, '<g class="ticket" style="transform-origin:%.1fpx %.1fpx;animation-duration:%.1fs;animation-delay:-%.1fs">' % (tx, ty, (2.6, 2.2, 3.0)[k], k * 0.9))
body = re.sub(r' id="[^"]*"', "", body)
smash_css = (".steam { animation: steam 2.4s cubic-bezier(.2, .7, .4, 1) infinite; }"
             " .ticket { transform-box: view-box; animation: sway ease-in-out infinite alternate; }"
             " @keyframes sway { from { transform: rotate(-2.5deg); } to { transform: rotate(2.5deg); } }"
             " @keyframes steam { 0% { transform: translate(0, 0); opacity: 0; } 12% { opacity: 1; } 35% { transform: translate(3px, -24px); }"
             " 65% { transform: translate(-3px, -38px); } 80% { opacity: 1; } 100% { transform: translate(1px, -46px); opacity: 0; } }" + smash_steps)
open(os.path.join(root, "site/public/smash.svg"), "w").write(animated("0 0 480 224", body, smash_css))
print("wrote site/public/smash.svg")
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
    shutil.copy(os.path.join(root, "thumbs", name + ".svg"), os.path.join(root, "site/public/thumbs", name + ".svg"))
print("copied the tiles to site/public/thumbs")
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
    _water = '<g transform="translate(%s %s)">' % (_lp.n(_lp.X0 + m * _lp.W + _lp.W / 2), _lp.n(_lp.Y0 + 24 + (_lp.H - 24) / 2 + _lp.level_y(0, _lp.DOOR_R, 2)))
    body = body.replace('<g id="bubs_%d">' % m, _water, 1).replace('<g id="waters_%d">' % m, _water, 1)
    body = body.replace('<g id="wash_%d_0">' % m, '<g id="wash_%d_0" visibility="hidden">' % m, 1)
    body = _shown(body, "wash_%d_1" % m)
while True:
    m = re.search(r'<g id="([^"]*)" visibility="hidden">', body)
    if not m:
        break
    body = _drop(body, m.group(1))
body = re.sub(r' id="[^"]*"', "", body)
open(os.path.join(root, "site/public/laundromat.svg"), "w").write(animated("0 0 480 224", body, laundromat_css))
print("wrote site/public/laundromat.svg")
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
shutil.copy(os.path.join(root, "thumbs/laundromat.svg"), os.path.join(root, "site/public/thumbs/laundromat.svg"))
# roll: its tile is a roll of dough, its last turn unrolled into a strip with notes on it, like a piano roll's.
import math as _m
_cx, _cy, _R = 47, 60, 34
_end = _m.pi / 2 + 4 * _m.pi
_sp = " L".join("%.1f,%.1f" % (_cx + _m.cos(_end - (1 - t) * 5 * _m.pi) * (3 + (_R - 11) * t), _cy + _m.sin(_end - (1 - t) * 5 * _m.pi) * (3 + (_R - 11) * t)) for t in (i / 150 for i in range(151)))
_bar = lambda x0, x1, y, c: '<path d="M%s,%s H%s" stroke="%s" stroke-width="5" stroke-linecap="round"/>' % (x0, y, x1, c)
roll_tile = ('<svg xmlns="http://www.w3.org/2000/svg" width="300" height="240" viewBox="0 0 150 120">'
             '<path d="M47,67 H127 C131,67 133,69 133,73 V88 C133,92 131,94 127,94 H47" fill="#FFFFFF" stroke="#111111" stroke-width="5" stroke-linejoin="round"/>'
             + _bar(88, 97, 74, "#F28AA0") + _bar(103, 116, 80.5, "#A9CFF2") + _bar(115, 124, 87, "#F2C14E") + _bar(90, 94, 87, "#AEE5BE") +
             '<circle cx="%d" cy="%d" r="%d" fill="#FFFFFF" stroke="#111111" stroke-width="5"/>' % (_cx, _cy, _R) +
             '<path d="M' + _sp + '" fill="none" stroke="#111111" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"/></svg>\n')
open(os.path.join(root, "thumbs/roll.svg"), "w").write(roll_tile)
shutil.copy(os.path.join(root, "thumbs/roll.svg"), os.path.join(root, "site/public/thumbs/roll.svg"))
print("wrote thumbs/roll.svg")
# roll's page as the unit paints it (v5, as packs/roll/test/shot.cpp draws page.png): two bars at zoom 1, the notes at
# their gates and velocities, a gate lane faint along the bottom, the 16-bar strip, and the playhead going round; no
# page row, bar numbers or note names.
PASTEL = ["#F4A3A3", "#F7BE9E", "#F3DC97", "#DDEBA2", "#AEE5BE", "#A3DED2", "#A9CFF2", "#ADBDEA", "#C3B7F0", "#DCC9F4", "#F2B8DA", "#F4C5CE"]
DIMS = ["#5A3C3C", "#5B453A", "#595137", "#51563B", "#405446", "#3C514D", "#3E4C59", "#404556", "#484358", "#514A59", "#594450", "#59484C"]
KW, RULER, TOP, RH, ROWS, LOW = 22, 14, 23, 6, 24, 48
UP = 3.5                                                                                # px a 64th at zoom 1
CUR_STEP, CUR_PITCH, CUR_LEN, HILITE, CURSOR, ROW_ON = 16, 67, 16, 4, "#A9CFF2", "#2A2219"
px = lambda u: KW + int(u * 7) // 2
rows = []
for r in range(ROWS):
    pitch = LOW + ROWS - 1 - r
    pc, octv = pitch % 12, pitch // 12
    blk = pc in (1, 3, 6, 8, 10)
    on = pitch == CUR_PITCH
    lane = ROW_ON if on else "#07080B" if blk else ("#0F1218" if octv & 1 else "#120F15")
    y = TOP + r * RH
    rows.append('<rect x="%d" y="%d" width="%d" height="%d" fill="%s"/>' % (KW, y, 480 - KW, RH, lane))
    rows.append('<rect x="1" y="%d" width="%d" height="%d" fill="%s"/>' % (y + 1, KW - 8 if blk else KW - 3, RH - 1, "#26292D" if blk else "#C8C9CB"))
    if on:
        rows.append('<rect x="%d" y="%d" width="1" height="%d" fill="#8A653C"/>' % (KW - 2, y + 1, RH - 1))
rows.append('<rect x="%d" y="%d" width="%d" height="%d" fill="#1B222C"/>' % (px(CUR_STEP), TOP, HILITE * 7 // 2, ROWS * RH))
grid = []
for u in range(0, 129, 4):                                                              # the default 1/16 grid
    grid.append('<rect x="%d" y="%d" width="1" height="%d" fill="%s"/>' % (px(u), TOP, ROWS * RH, "#3A3D42" if u % 64 == 0 else "#24272C" if u % 16 == 0 else "#191B1F"))
for u in range(0, 128, 16):
    if u % 64 == 0:
        grid.append('<rect x="%d" y="%d" width="1" height="%d" fill="%s"/>' % (px(u), RULER, TOP - RULER - 1, CURSOR))
    else:
        grid.append('<rect x="%d" y="%d" width="1" height="3" fill="#555759"/>' % (px(u), TOP - 4))
for k in range(32):                                                                     # the gate lane's points, faint
    v = 5 + (k >> 2)
    grid.append('<rect x="%d" y="%d" width="%d" height="1" fill="#6B5A3A"/>' % (px(k * 4), TOP + ROWS * RH - 1 - (v * 16 >> 2), int(4 * 7) // 2 - 1))
SONG = [(0, 12, 60, 100, 12), (16, 16, 67, 90, 8), (32, 8, 72, 110, 6), (40, 8, 71, 80, 6), (48, 16, 69, 95, 12), (64, 32, 64, 100, 12),
        (96, 8, 67, 85, 4), (104, 8, 69, 90, 6), (112, 16, 62, 105, 10), (0, 32, 48, 70, 12), (32, 32, 53, 70, 9), (64, 32, 55, 70, 12),
        (96, 32, 50, 70, 7), (72, 8, 76, 80, 12), (88, 8, 74, 80, 12), (24, 8, 64, 60, 3), (120, 8, 65, 60, 6)]
LOOP = 4.0                                                                              # two bars at 120
notes = []
for s, ln, pitch, vel, gate in SONG:
    r = LOW + ROWS - 1 - pitch
    if not 0 <= r < ROWS:                                                               # off the two octaves shown
        continue
    x0, full = px(s), int(ln * 7) // 2
    y, hh = TOP + r * RH + 1, RH - 1
    gated = max(1, full * gate // 12)
    fill = max(1, min(hh, (hh * vel + 63) >> 7))
    c, d = PASTEL[pitch % 12], DIMS[pitch % 12]
    notes.append('<g class="n" style="--c:%s;animation-delay:%.3fs"><rect x="%d" y="%d" width="%d" height="%d" fill="%s"/><rect x="%d" y="%d" width="%d" height="%d" fill="var(--c)"/><rect x="%d" y="%d" width="%d" height="1" fill="var(--c)"/></g>'
                 % (c, s / 128 * LOOP - LOOP, x0, y, full - 1, hh, d, x0, y + hh - fill, gated - 1, fill, x0, y, gated - 1))
STRIP_X, STRIP_Y, STRIP_H = 18, 170, 6
sx = lambda u: STRIP_X + (u * 111 >> 8)
roll_css = (".play { animation: play %ss linear infinite; } @keyframes play { from { transform: translateX(0); } to { transform: translateX(%dpx); } }"
            " .map { animation: map %ss linear infinite; } @keyframes map { from { transform: translateX(0); } to { transform: translateX(%dpx); } }"
            " .n rect:nth-child(2), .n rect:nth-child(3) { animation: flash %ss steps(1) infinite; animation-delay: inherit; }"
            " .n { animation-delay: inherit; } @keyframes flash { 0%% { fill: #FFF8EE; } 6%% { fill: var(--c); } }"
            % (LOOP, px(128) - KW, LOOP, sx(128) - STRIP_X, LOOP))
body = "".join(rows) + "".join(grid) + "".join(notes)
body += '<rect x="%.1f" y="%.1f" width="%d" height="%d" fill="none" stroke="%s" stroke-width="1"/>' % (px(16) + 0.5, TOP + (LOW + ROWS - 1 - CUR_PITCH) * RH + 0.5, 16 * 7 // 2 - 1, RH, CURSOR)
body += '<g class="play"><rect x="%d" y="%d" width="1" height="%d" fill="#F7BE9E"/></g>' % (KW, TOP, ROWS * RH)
for b in range(16):
    body += '<rect x="%d" y="%d" width="%d" height="%d" fill="%s"/>' % (sx(b * 64) + 1, STRIP_Y, (64 * 111 >> 8) - 2, STRIP_H, "#26292D" if b < 2 else "#14161A")
for s, ln, pitch, vel, gate in SONG:
    body += '<rect x="%d" y="%d" width="2" height="%d" fill="%s"/>' % (sx(s), STRIP_Y + 1, STRIP_H - 2, PASTEL[pitch % 12])
body += '<rect x="%.1f" y="%.1f" width="%d" height="%d" fill="none" stroke="%s" stroke-width="1"/>' % (sx(0) + 0.5, STRIP_Y - 1.5, (128 * 111 >> 8) - 1, STRIP_H + 3, CURSOR)
body += '<g class="map"><rect x="%d" y="%d" width="1" height="%d" fill="#F7BE9E"/></g>' % (STRIP_X, STRIP_Y - 2, STRIP_H + 4)
body += '<rect x="0" y="179" width="480" height="1" fill="#26292D"/>'
# The knobs' words and values, in the base's own font, as the page shows them with the cursor where it stands: roll's art is
# the one that keeps them.
_font = open(os.path.join(root, "open-field/module/build_r6b_paint.cpp")).read()
_font = _font[_font.index("static const u8 FONT[GLYPHS]"):]
GLYPHS = [[int(v, 16) for v in row.split(",")] for row in re.findall(r"^\s*\{ (0x[^}]*) \},", _font[:_font.index("\n};")], re.M)]


def pixel_text(x, y, text, colour, scale=1):
    d = []
    for n, ch in enumerate(text):
        rows = GLYPHS[ord(ch) - 0x20]
        for r, bits in enumerate(rows):
            for b in range(5):
                if bits & (0x10 >> b):
                    d.append("M%d %dh%dv%dh-%dz" % (x + (n * 6 + b) * scale, y + r * scale, scale, scale, scale))
    return '<path d="%s" fill="%s"/>' % ("".join(d), colour)


for k, (name, value) in enumerate((("time", "1.2.1"), ("pitch", "G4"), ("length", "4/16 67%"), ("velocity", "100"))):
    x = 8 + k * 118
    body += '<rect x="%d" y="186" width="7" height="7" fill="%s"/>' % (x, ("#3C6087", "#8A653C", "#A2A4A6", "#E52817")[k])
    body += pixel_text(x + 12, 185, name, "#555759") + pixel_text(x + 12, 196, value, "#E6E7E8", 2)
open(os.path.join(root, "site/public/roll.svg"), "w").write(animated("0 0 480 224", body, roll_css))
print("wrote site/public/roll.svg")
# soda: the alley and the machine without the lids on the right, played: every 0.9 s a note lights a button, opens the
# drawer and throws a can out, which tumbles end over end through the page's drawings, bounces and rolls toward us out
# of the picture (the page's own physics, soda.cpp's step_cans, run here at 60 frames a second); the cans on the
# shelves rattle and the cat on the roof beckons on the beat.
_spec = _iu.spec_from_file_location("soda_picture", os.path.join(root, "packs/soda/make_picture.py"))
_sd = _iu.module_from_spec(_spec)
_spec.loader.exec_module(_sd)
soda = open(os.path.join(root, "packs/soda/soda.svg.make")).read()
body = soda.split("\na ", 1)[1].split("\n", 1)[1].split('<g id="status"', 1)[0]
for gid in [g for g in re.findall(r'<g id="([^"]+)"', body) if re.match(r"(lid|seg|tab|rivet|num|name)_", g)]:
    body = _drop(body, gid)
_tx, _ty, _tz = _sd.P(_sd.TOSS_AT)
LOOP, BLOOP, EVERY, RATE = 2.7, 45, 0.9, 60
_N = int(LOOP * RATE)
THROWS = [(0.0, -6.0, -10.0, 70.0, 0.08), (EVERY, 8.0, 14.0, -85.0, -0.1), (2 * EVERY, -14.0, -26.0, 60.0, 0.02)]


def _throw(jit, vx, spin, aim):
    p, v = [_sd.MX + 60 + jit, 22.0, _sd.MZ - 4.0], [vx, 90 + BLOOP * 1.2, -170.0]
    ang, down, bounces, e, out = 0.0, False, 0, 0.28 + BLOOP / 256, []
    for _k in range(_N):
        dt = 1 / RATE
        if not down:
            v[1] -= 760 * dt
            p = [p[j] + v[j] * dt for j in range(3)]
            ang = (ang + spin * 1000 * dt / 8) % 4096
            if p[1] < _sd.CR and v[1] < 0:
                p[1] = _sd.CR
                bounces += 1
                up = -v[1] * e
                if up > 60 and bounces < 4:
                    v[1], v[0], v[2], spin = up, v[0] * 0.8, v[2] * 0.8, -spin * 0.6
                else:
                    down = True
                    dx, dz = _sd.EYE[0] - p[0], _sd.EYE[2] - p[2]
                    l = _m.hypot(dx, dz)
                    ux, uz = dx / l, dz / l
                    ax, az = ux - uz * aim, uz + ux * aim
                    sp = max(70.0, _m.hypot(v[0], v[2]))
                    v = [ax * sp, 0.0, az * sp]
        else:
            v = [v[0] * (1 - 0.35 * dt), 0.0, v[2] * (1 - 0.35 * dt)]
            p = [p[0] + v[0] * dt, p[1], p[2] + v[2] * dt]
        x, y, z = _sd.P(p)
        out.append((x, y, _tz / max(z, 1), 0 if down else int(ang * _sd.TUMBLE / 4096), z < 60 or y > 280))
    return out


def _steps(name, values):
    """Keyframes for a value that holds until it changes (one per frame of the loop, in order)."""
    keys, last = [], None
    for k, val in enumerate(values):
        if val != last:
            keys.append("%.2f%% { %s }" % (k / len(values) * 100, val))
            last = val
    return "@keyframes %s { %s }" % (name, " ".join(keys))


soda_css = ""
for i, (start, jit, vx, spin, aim) in enumerate(THROWS):
    path_ = _throw(jit, vx, spin, aim)
    lag = int(round(start * RATE))
    at = [path_[(k - lag) % _N] for k in range(_N)]
    soda_css += ".toss%d { transform-box: view-box; transform-origin: 0 0; animation: toss%d %ss step-end infinite; } " % (i, i, LOOP)
    soda_css += _steps("toss%d" % i, ["transform: translate(%.1fpx, %.1fpx) scale(%.3f);" % (x - _tx * sc, y - _ty * sc, sc) for x, y, sc, f, g in at]) + " "
    for f in range(_sd.TUMBLE):
        soda_css += ".t%df%d { animation: t%df%d %ss step-end infinite; } " % (i, f, i, f, LOOP)
        soda_css += _steps("t%df%d" % (i, f), ["opacity: %d;" % (1 if (ff == f and not g) else 0) for x, y, sc, ff, g in at]) + " "
    a_ = body.index('<g id="toss_%d_0"' % i)
    b_ = _span(body, "toss_%d_%d" % (i, _sd.TUMBLE - 1))[1]
    inner = body[a_:b_]
    for f in range(_sd.TUMBLE):
        inner = inner.replace('<g id="toss_%d_%d" visibility="hidden">' % (i, f), '<g class="t%df%d">' % (i, f), 1)
    body = body[:a_] + '<g class="toss%d">' % i + inner + "</g>\n" + body[b_:]
_hit = lambda k, span: any(0 <= (k / RATE - t) % LOOP < span for t, *_ in THROWS)
for c in range(len(THROWS)):
    soda_css += ".lit%d { animation: lit%d %ss step-end infinite; } " % (c, c, LOOP)
    soda_css += _steps("lit%d" % c, ["opacity: %d;" % (1 if 0 <= (k / RATE - THROWS[c][0]) % LOOP < 0.3 else 0) for k in range(_N)]) + " "
    body = _shown(body, "lit_%d" % c).replace('<g id="lit_%d">' % c, '<g class="lit%d">' % c, 1)
soda_css += ".open { animation: open %ss step-end infinite; } " % LOOP + _steps("open", ["opacity: %d;" % (1 if _hit(k, 0.26) else 0) for k in range(_N)]) + " "
body = _shown(body, "flap_3").replace('<g id="flap_3">', '<g class="open">', 1)
_px, _py = _sd.xy(_sd.W(_sd.PIVOT))
_wave = []
for k in range(_N):
    _wave.append("transform: rotate(%.1fdeg);" % (-_m.sin(k / RATE / EVERY * 2 * _m.pi) * (10 + BLOOP * 0.35)))
soda_css += ".paw { transform-box: view-box; transform-origin: %.1fpx %.1fpx; animation: paw %ss step-end infinite; } " % (_px, _py, LOOP) + _steps("paw", _wave) + " "
body = body.replace('<g id="paw">', '<g class="paw">', 1)
_reach = 0.5 + 80 * 15 / 1024
for k in range(8):
    _off = []
    for j in range(_N):
        t = min((j / RATE - st) % LOOP for st, *_ in THROWS)
        dx = _m.sin(t * 2 * _m.pi * 10 + k * 2.1) * _reach * _m.exp(-t / 0.3) if t < 0.3 else 0.0
        _off.append("transform: translateX(%.2fpx);" % dx)
    soda_css += ".jig%d { animation: jig%d %ss step-end infinite; } " % (k, k, LOOP) + _steps("jig%d" % k, _off) + " "
    body = body.replace('<g id="shelf_%d">' % k, '<g class="jig%d">' % k, 1)
while True:
    m = re.search(r'<g id="([^"]*)" visibility="hidden">', body)
    if not m:
        break
    body = _drop(body, m.group(1))
body = re.sub(r' id="[^"]*"', "", body)
body = '<defs><clipPath id="frame"><rect width="480" height="224"/></clipPath></defs><g clip-path="url(#frame)">' + body + "</g>"
open(os.path.join(root, "site/public/soda.svg"), "w").write(animated("0 0 480 224", body, soda_css))
print("wrote site/public/soda.svg")
# The tile: the machine from the front in the tiles' bold lines, its neon ソーダ on a black sign, six cans and the drawer.
_ks = 0.6
_kx, _ky = 45 + (60 - 52 * _ks) / 2 - 1 * _ks, 15 + (19 - 16.2 * _ks) / 2 + 0.4 * _ks
_kana = " ".join(_sd.mapped(d, lambda x, y, i=i: (_kx + (i * 18 + x) * _ks, _ky + y * _ks)) for i, d in enumerate(_sd.KANA))


def _can(x, y, colour):
    return ('<rect x="%.1f" y="%.1f" width="11" height="15" rx="3" fill="%s"/>' % (x, y, colour)
            + '<rect x="%.1f" y="%.1f" width="11" height="15" rx="3" fill="none" stroke="#111111" stroke-width="2.8"/>' % (x, y)
            + '<path d="M%.1f,%.1f H%.1f M%.1f,%.1f H%.1f" stroke="#111111" stroke-width="2.4" stroke-linecap="round"/>' % (x, y + 5, x + 11, x, y + 10, x + 11))


_cans = "".join(_can(49.5 + c * 14, 44.5 + r * 19, ["#F28AA0", "#7FB2E0", "#F2C14E", "#8FD3A4"][(c + r * 3) % 4]) for r in range(2) for c in range(3))
soda_tile = ('<svg xmlns="http://www.w3.org/2000/svg" width="300" height="240" viewBox="0 0 150 120">'
             '<path d="M47,106 V112 M103,106 V112" stroke="#111111" stroke-width="6" stroke-linecap="round"/>'
             '<rect x="38" y="8" width="74" height="98" rx="9" fill="#FFFFFF" stroke="#111111" stroke-width="5"/>'
             '<rect x="45" y="15" width="60" height="19" rx="3" fill="#111111"/>'
             '<path d="%s" fill="none" stroke="#FF7AC8" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/>' % _kana
             + '<rect x="45" y="40" width="50" height="42" rx="3" fill="none" stroke="#111111" stroke-width="3.5"/>' + _cans
             + '<rect x="98.5" y="42" width="6.5" height="14" rx="2.5" fill="none" stroke="#111111" stroke-width="3"/>'
             '<rect x="46" y="88" width="58" height="11" rx="3" fill="none" stroke="#111111" stroke-width="3.5"/></svg>\n')
open(os.path.join(root, "thumbs/soda.svg"), "w").write(soda_tile)
shutil.copy(os.path.join(root, "thumbs/soda.svg"), os.path.join(root, "site/public/thumbs/soda.svg"))
print("wrote thumbs/soda.svg")

# sf2go: its tile is the page's purple gorilla holding a floppy up over its head, in the page's own pixels and colours.
SF_COLOURS = {"k": "#11111B", "p": "#CBA6F7", "d": "#9C7FD0", "f": "#F5E0DC", "w": "#CDD6F4", "b": "#89B4FA", "s": "#BAC2DE",
              "n": "#45475A", "l": "#F5E0DC", "r": "#585B70"}
sf_rows = [
    "......kkkkkkkkkkkkkkkk......",
    "......kbbbbsssssssbbbk......",
    "......kbbbbsssnnssbbbk......",
    "......kbbbbsssnnssbbbk......",
    "......kbbbbsssssssbbbk......",
    "....kkkbbbbbbbbbbbbbbkkk....",
    "....kfkbbbllllllllbbbkfk....",
    "....kfkbbblrrrrrrlbbbkfk....",
    "....kpkbbbllllllllbbbkpk....",
    "....kpkbbblrrrrrrlbbbkpk....",
    "....kpkbbbllllllllbbbkpk....",
    "....kpkkkkkkkkkkkkkkkkpk....",
    "....kpkkpffffffffffpkkpk....",
    "....kpkfwwffffffwwfkkkpk....",
    "....kpkfwkffffffwkfkkkpk....",
    "....kkkkpffffffffffpkkkk....",
    "......kkpffkkkkkkffpkk......",
    "........kppffffffppk........",
    "........kppppppppppk........",
    "........kpddddddddpk........",
    "........kpddddddddpk........",
    "........kppppppppppk........",
    "........kpppkkkkpppk........",
    "........kfffk..kfffk........",
    "........kkkkk..kkkkk........",
]
px = 4
ox, oy = (150 - px * len(sf_rows[0])) / 2, (120 - px * len(sf_rows)) / 2
sf_rects = []
for y, row in enumerate(sf_rows):
    x = 0
    while x < len(row):
        ch, end = row[x], x
        while end < len(row) and row[end] == ch:
            end += 1
        if ch != ".":
            sf_rects.append('<rect x="%g" y="%g" width="%g" height="%g" fill="%s"/>' % (ox + x * px, oy + y * px, (end - x) * px, px, SF_COLOURS[ch]))
        x = end
sf_tile = ('<svg xmlns="http://www.w3.org/2000/svg" width="300" height="240" viewBox="0 0 150 120" shape-rendering="crispEdges">'
           + "".join(sf_rects) + "</svg>\n")
open(os.path.join(root, "thumbs/sf2go.svg"), "w").write(sf_tile)
shutil.copy(os.path.join(root, "thumbs/sf2go.svg"), os.path.join(root, "site/public/thumbs/sf2go.svg"))
print("wrote thumbs/sf2go.svg")

# sunken: the ballroom without the values row, as the page itself plays a tune: its test (packs/sunken/test/page_test.cpp
# --loop) records every part's place and whether it shows for 100 of the page's 45 ms steps, and each part that changes
# gets step keyframes from that.
import subprocess as _sp
import tempfile as _tf

_shots = _iu.spec_from_file_location("make_shots", os.path.join(root, "site/make_shots.py"))
_ms = _iu.module_from_spec(_shots)
_shots.loader.exec_module(_ms)
with _tf.TemporaryDirectory() as _tmp:
    _t = os.path.join(root, "packs/sunken/test")
    _sp.run(["clang++", "-std=c++17", "-O1", "-w", "-DNDEBUG", "-Ishim", "page_test.cpp", "-o", os.path.join(_tmp, "page")], cwd=_t, check=True)
    _sp.run([os.path.join(_tmp, "page"), "--loop", os.path.join(_tmp, "loop.txt")], cwd=_t, check=True)
    _rec = open(os.path.join(_tmp, "loop.txt")).read()
_frames = [dict((ln.split()[0], ln.split()[1:]) for ln in f.strip().splitlines()[1:]) for f in _rec.split("frame ")[1:]]
_N, _STEP = len(_frames), 0.045
body = _ms.added(os.path.join(root, "packs/sunken/sunken.svg.make")).split('<g id="row"', 1)[0]
_mat = lambda v: "matrix(%g,%g,%g,%g,%g,%g)" % tuple(int(v[i]) / 1024 for i in (1, 2, 4, 5, 7, 8))
sunken_css = ""
for _name in _frames[0]:
    _states = [f[_name] for f in _frames]
    _first = _states[0]
    _tag = re.compile(r'<g id="%s"([^>]*)>' % re.escape(_name))
    _attrs = "" if _first[0] == "1" else ' visibility="hidden"' if _first[0] == "0" else None
    if len(_first) > 1:
        _m = [int(v) / 1024 for v in _first[1:]]
        _extra = ' transform="matrix(%g %g %g %g %g %g)"' % (_m[0], _m[1], _m[3], _m[4], _m[6], _m[7])
    else:
        _extra = ""
    _cls = ""
    if any(s[0] != _first[0] for s in _states):
        _cls += " v_" + _name
        sunken_css += ".v_%s { animation: v_%s %ss step-end infinite; } " % (_name, _name, _N * _STEP)
        sunken_css += _steps("v_" + _name, ["visibility: %s;" % ("visible" if s[0] == "1" else "hidden") for s in _states]) + " "
    if len(_first) > 1 and any(s[1:] != _first[1:] for s in _states):
        _cls += " m_" + _name
        sunken_css += ".m_%s { transform-box: view-box; transform-origin: 0 26px; animation: m_%s %ss step-end infinite; } " % (_name, _name, _N * _STEP)
        sunken_css += _steps("m_" + _name, ["transform: %s;" % _mat(["0"] + s[1:]) for s in _states]) + " "

    def _sub(g, _name=_name, _attrs=_attrs, _extra=_extra, _cls=_cls):
        a = re.sub(r' (visibility|transform)="[^"]*"', "", g.group(1)) if _attrs is not None or _extra else g.group(1)
        a += (_attrs or "") + _extra + (' class="%s"' % _cls.strip() if _cls else "")
        return '<g id="%s"%s>' % (_name, a)
    body = _tag.sub(_sub, body, count=1)
open(os.path.join(root, "site/public/sunken.svg"), "w").write(animated("0 -26 480 224", body, sunken_css))
print("wrote site/public/sunken.svg: %d bytes" % os.path.getsize(os.path.join(root, "site/public/sunken.svg")))

# sunken's tile: a grand from the front with its lid up and its keys showing, in the tiles' bold lines, and blue bubbles rising off it.
_ink = 'stroke="#111111" stroke-width="4.5" stroke-linecap="round" stroke-linejoin="round"'
_keys = "".join('<path d="M%g,58 V71" stroke="#111111" stroke-width="2.2"/>' % (31 + i * 11.25) for i in range(1, 8))
_keys += "".join('<rect x="%g" y="58" width="5" height="7" rx="1" fill="#111111"/>' % (31 + i * 11.25 - 2.5) for i in (1, 2, 4, 5, 6))
sunken_tile = ('<svg xmlns="http://www.w3.org/2000/svg" width="300" height="240" viewBox="0 0 150 120">'
               '<path d="M34,108 V78 M116,108 V78" fill="none" %s/>' % _ink
               + '<path d="M36,48 L106,16 C112,13 118,17 117,24 L116,48 M84,48 L94,30" fill="none" %s/>' % _ink
               + '<rect x="22" y="48" width="106" height="30" rx="4" fill="none" %s/>' % _ink
               + '<rect x="31" y="58" width="90" height="13" rx="1.5" fill="none" stroke="#111111" stroke-width="3"/>' + _keys
               + "".join('<circle cx="%s" cy="%s" r="%s" fill="none" stroke="#3B8EDB" stroke-width="3"/>' % c for c in ((131, 30, 5.5), (140, 15, 4), (127, 8, 2.8)))
               + "</svg>\n")
open(os.path.join(root, "thumbs/sunken.svg"), "w").write(sunken_tile)
shutil.copy(os.path.join(root, "thumbs/sunken.svg"), os.path.join(root, "site/public/thumbs/sunken.svg"))
print("wrote thumbs/sunken.svg")
