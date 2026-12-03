"""Writes footage.svg.make: the T3 page as an open-field Format 2 picture (tempo.svg's header and closing tag around our
own markup, and the unit's own FX OFF card from its lfo_popup.svg). Run from this folder: python3 -I make_picture.py

Found footage: a camcorder tape of bigfoot walking along a creek between firs, behind a fallen log. Bigfoot is drawn in
white lines. The values sit in the
camcorder's on-screen text, in our own capital letters. The page code (footage.cpp) moves and shows the parts named here;
the picture holds no transforms, as the firmware's parser wants."""

import math
import re

GREEN = "#5DAA5B"
LINE, GREY, WATER, OCHRE, RED = "#E6E7E8", "#A2A4A6", "#4C7DA8", "#8A653C", "#E52817"
COLOURS = [WATER, OCHRE, GREY, RED]
SPECKS = 10
HOME = (240, 188.8)
FIG_X, FIG_Y = 1.28, 1.6


def n(v):
    s = ("%.1f" % v).rstrip("0").rstrip(".")
    return "0" if s == "-0" else s


def path(d, fill="none", stroke=None, width=0, cap="round"):
    st = ' stroke="%s" stroke-width="%s" stroke-linecap="%s" stroke-linejoin="round"' % (stroke, n(width), cap) if stroke else ""
    return '<path fill="%s"%s d="%s"/>\n' % (fill, st, d)


def group(name, inner, hidden=False):
    return '<g id="%s"%s>\n%s</g>\n' % (name, ' visibility="hidden"' if hidden else "", inner)


def mapped(d, f):
    """A path in M L H V C z with absolute coordinates, every point through f; H and V become L."""
    out, cur, kind, nums = [], (0.0, 0.0), "M", []

    def flush():
        nonlocal cur
        if kind in "ML":
            for i in range(0, len(nums), 2):
                cur = (nums[i], nums[i + 1])
                x, y = f(*cur)
                out.append(("M" if kind == "M" and i == 0 else "L") + n(x) + "," + n(y))
        elif kind in "HV":
            for v in nums:
                cur = (v, cur[1]) if kind == "H" else (cur[0], v)
                x, y = f(*cur)
                out.append("L" + n(x) + "," + n(y))
        elif kind == "C":
            for i in range(0, len(nums), 6):
                ps = [f(nums[i + j], nums[i + j + 1]) for j in (0, 2, 4)]
                cur = (nums[i + 4], nums[i + 5])
                out.append("C" + " ".join(n(x) + "," + n(y) for x, y in ps))

    for tok in re.findall(r"[MLHVCz]|-?[\d.]+", d):
        if tok in "MLHVCz":
            flush()
            nums, kind = [], tok
            if tok == "z":
                out.append("z")
        else:
            nums.append(float(tok))
    flush()
    return " ".join(out).replace(" z", "z")


def scene_pt(x, y):
    return 1.6 * x - 144, 1.6 * y - 67.2


def fig_pt(x, y):
    return HOME[0] + FIG_X * x, HOME[1] + FIG_Y * y


MOUNTAINS = ("M80,140 L110,104 L128,116 L160,84 L186,108 L206,98 L240,122 L272,92 L300,112 L322,96 L350,118 L378,90 "
             "L400,112 V160 H80z")
HILLS = "M80,146 C120,128 160,128 200,140 C240,152 270,130 310,132 C350,134 370,146 400,140 V160 H80z"


LEG = "M-6,-34 C2,-32 10,-24 13,-16 C13,-10 12,-6 12,-3 L23,-1 L23,1 H3 L4,-4 C4,-10 2,-16 -2,-20 C-6,-24 -9,-28 -9,-32z"
ARM = "M2,-76 C8,-78 14,-73 14,-65 L16,-58 L15,-54 L18,-46 L17,-42 C19,-34 21,-27 22,-22 L25,-17 L22,-12 L15,-13 L14,-18 C11,-30 7,-44 3,-56 C0,-63 -1,-71 2,-76z"
TORSO = ("M8,-84 C10,-90 16,-93 20,-89 C24,-87 26,-83 26,-79 L31,-77 L30,-74 C32,-72 34,-70 33,-66 L30,-63 C30,-60 27,-58 24,-59 "
         "L22,-61 C24,-56 26,-50 25,-44 C24,-36 22,-32 18,-30 C14,-28 10,-28 6,-30 L-8,-30 C-14,-32 -17,-38 -16,-44 L-18,-48 "
         "L-15,-52 L-17,-56 L-13,-60 L-14,-64 L-10,-68 L-9,-72 L-5,-74 L-3,-79 L2,-82 C4,-84 6,-84 8,-84z")
FUR = "M24,-79 L30,-77 M28,-68 L31,-67 M12,-60 C14,-52 16,-44 18,-38 M-6,-60 L-3,-57 M-9,-48 L-6,-46"


def tuft(x):
    y = HOME[1] - 1
    blades = [(-5, -5, -7), (-2, -2, -11), (1, 1, -13), (4, 3, -9), (7, 7, -6)]
    return " ".join("M%s,%s C%s,%s %s,%s %s,%s" % (n(x + bx * 0.4), n(y), n(x + bx * 0.4), n(y + h * 0.5), n(x + tx), n(y + h * 0.8), n(x + tx * 1.2), n(y + h)) for bx, tx, h in blades)


def figure():
    shape = lambda d: path(mapped(d, fig_pt), "#000000", LINE, 2.2)
    out = group("arm_f_w", shape(ARM)) + group("leg_f_w", shape(LEG))
    out += shape(TORSO) + path(mapped(FUR, fig_pt), stroke=LINE, width=1.5)
    ex, ey = fig_pt(28, -73)
    out += group("eye_side", '<circle fill="%s" cx="%s" cy="%s" r="1.3"/>\n' % (LINE, n(ex), n(ey)))
    eyes = "".join('<circle fill="%s" cx="%s" cy="%s" r="1.6"/>\n' % ((RED,) + tuple(n(v) for v in fig_pt(x, -73))) for x in (25.5, 29.5))
    out += group("eyes", eyes, hidden=True)
    out += group("leg_n_w", shape(LEG)) + group("arm_n_w", shape(ARM))
    return group("fig_w", out)


# Our own letters, in lines: capitals and digits stand 9 high on the baseline (y 0, up negative). Each is
# (advance, path in M L H V C z with absolute coordinates).
DIGITS = {
    "0": "M2.5,-9 C4,-9 5,-7.5 5,-4.5 C5,-1.5 4,0 2.5,0 C1,0 0,-1.5 0,-4.5 C0,-7.5 1,-9 2.5,-9z",
    "1": "M1.4,-7.4 L3.2,-9 V0",
    "2": "M0.1,-7 C0.1,-8.2 1.2,-9 2.5,-9 C3.9,-9 5,-8.1 5,-6.7 C5,-5.3 4,-4.4 2.8,-3.5 L0,0 H5",
    "3": "M0.3,-8 C0.8,-8.7 1.5,-9 2.5,-9 C3.9,-9 4.8,-8.1 4.8,-6.8 C4.8,-5.5 3.8,-4.7 2.3,-4.7 C3.9,-4.7 5,-3.8 5,-2.4 C5,-0.9 3.9,0 2.5,0 C1.4,0 0.5,-0.5 0,-1.3",
    "4": "M3.8,0 V-9 L0,-2.8 H5",
    "5": "M4.7,-9 H0.6 L0.3,-5 C0.9,-5.5 1.6,-5.7 2.4,-5.7 C3.9,-5.7 5,-4.6 5,-2.9 C5,-1.1 3.9,0 2.4,0 C1.3,0 0.5,-0.5 0,-1.3",
    "6": "M4.4,-8.4 C3.9,-8.8 3.3,-9 2.7,-9 C1.1,-9 0,-7.2 0,-4.2 C0,-1.5 1,0 2.6,0 C4,0 5,-1.1 5,-2.7 C5,-4.3 4,-5.3 2.6,-5.3 C1.4,-5.3 0.4,-4.6 0,-3.5",
    "7": "M0,-9 H5 L1.8,0",
    "8": "M2.5,-4.8 C1.2,-4.8 0.3,-5.6 0.3,-6.9 C0.3,-8.2 1.2,-9 2.5,-9 C3.8,-9 4.7,-8.2 4.7,-6.9 C4.7,-5.6 3.8,-4.8 2.5,-4.8 C1,-4.8 0,-3.8 0,-2.4 C0,-0.9 1,0 2.5,0 C4,0 5,-0.9 5,-2.4 C5,-3.8 4,-4.8 2.5,-4.8z",
    "9": "M0.6,-0.6 C1.1,-0.2 1.7,0 2.3,0 C3.9,0 5,-1.8 5,-4.8 C5,-7.5 4,-9 2.4,-9 C1,-9 0,-7.9 0,-6.3 C0,-4.7 1,-3.7 2.4,-3.7 C3.6,-3.7 4.6,-4.4 5,-5.5",
}
PEE = "M0,0 V-9 H4 C5.4,-9 6,-8 6,-6.6 C6,-5.2 5.4,-4.2 4,-4.2 H0"
GLYPHS = dict({d: (5, p) for d, p in DIGITS.items()}, **{
    " ": (3, ""),
    "/": (4, "M4,-9.5 L0,1"),
    "+": (5, "M2.5,-6.5 V-1.5 M0,-4 H5"),
    ":": (3, "M1.5,-6.6 V-6.4 M1.5,-1.1 V-0.9"),
    "A": (6, "M0,0 L3,-9 L6,0 M1,-3 H5"),
    "B": (6, "M0,0 V-9 H3.8 C5.2,-9 5.8,-8.1 5.8,-6.9 C5.8,-5.6 5,-4.7 3.8,-4.7 H0 M3.8,-4.7 C5.3,-4.7 6,-3.6 6,-2.4 C6,-1 5.2,0 3.8,0 H0"),
    "C": (6, "M6,-7.6 C5.4,-8.6 4.4,-9 3.3,-9 C1.3,-9 0,-7.2 0,-4.5 C0,-1.8 1.3,0 3.3,0 C4.4,0 5.4,-0.4 6,-1.4"),
    "D": (6, "M0,0 V-9 H2.8 C5,-9 6,-7.2 6,-4.5 C6,-1.8 5,0 2.8,0z"),
    "E": (5.5, "M5.5,-9 H0 V0 H5.5 M0,-4.6 H4.5"),
    "F": (5.5, "M5.5,-9 H0 V0 M0,-4.6 H4.5"),
    "H": (6, "M0,-9 V0 M6,-9 V0 M0,-4.6 H6"),
    "I": (3, "M0,-9 H3 M1.5,-9 V0 M0,0 H3"),
    "K": (6, "M0,-9 V0 M5.8,-9 L0,-3 M2,-5 L6,0"),
    "L": (5.5, "M0,-9 V0 H5.5"),
    "M": (7, "M0,0 V-9 L3.5,-3 L7,-9 V0"),
    "N": (6, "M0,0 V-9 L6,0 V-9"),
    "O": (6, "M3,-9 C5,-9 6,-7 6,-4.5 C6,-2 5,0 3,0 C1,0 0,-2 0,-4.5 C0,-7 1,-9 3,-9z"),
    "P": (6, PEE),
    "R": (6, PEE + " M3.4,-4.2 L6,0"),
    "S": (6, "M5.6,-7.8 C5.1,-8.6 4.2,-9 3,-9 C1.4,-9 0.3,-8.1 0.3,-6.8 C0.3,-3.8 6,-5.4 6,-2.3 C6,-0.9 4.8,0 3,0 C1.7,0 0.6,-0.5 0,-1.4"),
    "T": (6, "M0,-9 H6 M3,-9 V0"),
    "V": (6, "M0,-9 L3,0 L6,-9"),
    "W": (7, "M0,-9 L1.8,0 L3.5,-6 L5.2,0 L7,-9"),
    "X": (6, "M0,-9 L6,0 M6,-9 L0,0"),
    "Y": (6, "M0,-9 L3,-4.5 L6,-9 M3,-4.5 V0"),
    "Z": (6, "M0,-9 H6 L0,0 H6"),
    ".": (2, "M1,-0.6 V-0.4"),
})

GAP, SCALE, INK = 1.6, 1.2, 2
CELL = (5 + GAP) * SCALE
SPACE = (3 + GAP) * SCALE
LEFT, RIGHT, TOP, BOTTOM = 16, 464, 48, 208
NAMES = [["MODE", "RATE", "DEPTH", "MIX"], ["TONE", "HISS", "TRACK", "WIDTH"]]
MODES = ["VHS", "TAPE", "I", "II", "I+II"]
RATES = ["4 BAR", "2 BAR", "1 BAR", "1/2", "1/4", "1/8"]
FREE = "0.00 HZ"


def width(text):
    return sum((GLYPHS[c][0] + GAP) * SCALE for c in text) - GAP * SCALE


def letters(text, x, baseline):
    at, d = x, ""
    for c in text:
        adv, g = GLYPHS[c]
        if g:
            d += " " + mapped(g, lambda gx, gy, at=at: (at + gx * SCALE, baseline + gy * SCALE))
        at += (adv + GAP) * SCALE
    return d.strip()


def osd(text, x, baseline, colour, right=False):
    d = letters(text, x - width(text) if right else x, baseline)
    return path(d, stroke=colour, width=INK)


def text_parts():
    out = group("dot", '<circle fill="%s" cx="21" cy="21" r="4.5"/>\n' % RED)
    out += group("rec", osd("REC", 32, 27, LINE)) + group("date", osd("OCT 20 1987", RIGHT, 186, LINE, True))
    clock = "AM 3:04:00"
    CLOCK_DIGITS = ["123456789", "012345", "0123456789", "012345", "0123456789"]
    at = RIGHT - width(clock)
    cell, ticks, fixed = 0, "", ""
    for c in clock:
        adv = GLYPHS[c][0]
        if c.isdigit():
            for d in CLOCK_DIGITS[cell]:
                ticks += group("tc_%d_%s" % (cell, d), osd(d, at, 27, LINE), hidden=d != c)
            cell += 1
        elif c != " ":
            fixed += osd(c, at, 27, LINE)
        at += (adv + GAP) * SCALE
    out += group("clock_text", fixed) + ticks
    names = ""
    for i in range(4):
        right, base = i & 1, BOTTOM if i >= 2 else TOP
        for layer in (0, 1):
            name = NAMES[layer][i]
            names += group("name_%d_%d" % (i, layer), osd(name, RIGHT if right else LEFT, base, LINE, right), hidden=True)
        start = LEFT + max(width(NAMES[0][i]), width(NAMES[1][i])) + SPACE
        cells = ""
        for c in range(3):
            for d in ("1" if right else "0") if c == 2 else "0123456789":
                x = RIGHT - 5 * SCALE - c * CELL if right else start + c * CELL
                cells += group("num_%d_%d_%s" % (i, c, d), osd(d, x, base, COLOURS[i]), hidden=True)
        out += cells
    out += names
    start = LEFT + max(width(NAMES[0][0]), width(NAMES[1][0])) + SPACE
    out += "".join(group("mode_%d" % k, osd(m, start, TOP, COLOURS[0]), hidden=True) for k, m in enumerate(MODES))
    out += "".join(group("rate_%d" % k, osd(r, RIGHT, TOP, COLOURS[1], True), hidden=True) for k, r in enumerate(RATES))
    rnums = ""
    at, cell = RIGHT - width(FREE), 0
    fixed = ""
    for c in FREE:
        if c == "0":
            for d in "0123456789":
                rnums += group("rnum_%d_%s" % (cell, d), osd(d, at, TOP, COLOURS[1]), hidden=True)
            cell += 1
        elif c != " ":
            fixed += letters(c, at, TOP) + " "
        at += (GLYPHS[c][0] + GAP) * SCALE
    out += rnums
    out += group("rate_hz", path(fixed.strip(), stroke=COLOURS[1], width=INK), hidden=True)
    return out


RIDGE = [(80, 140), (110, 104), (128, 116), (160, 84), (186, 108), (206, 98), (240, 122), (272, 92), (300, 112), (322, 96),
         (350, 118), (378, 90), (400, 112)]
HILL_PARTS = [("M80,146 C120,128 160,128 200,140", (80, 146), (200, 140)), ("M200,140 C240,152 270,130 310,132", (200, 140), (310, 132)),
              ("M310,132 C350,134 370,146 400,140", (310, 132), (400, 140))]

# Firs on the hills, behind bigfoot: (x on the screen, height in px). Each is its own part, so only the ones he passes
# are drawn again.
TREES = [(30, 40), (96, 30), (182, 46), (318, 36), (404, 50), (452, 32)]


def hill_y(x):
    """Where the hills' line crosses screen x, on the screen."""
    best = None
    for d, a, b in HILL_PARTS:
        v = [float(t) for t in re.findall(r"-?[\d.]+", d)]
        p = [(v[k], v[k + 1]) for k in range(0, 8, 2)]
        for i in range(201):
            t = i / 200
            px = sum(c * q[0] for c, q in zip(((1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3), p))
            py = sum(c * q[1] for c, q in zip(((1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3), p))
            sx, sy = scene_pt(px, py)
            if best is None or abs(sx - x) < best[0]:
                best = (abs(sx - x), sy)
    return best[1]


def fir(x, h):
    """A fir in three tiers, black inside so the mountains don't show through, and its trunk down into the hill."""
    y = hill_y(x) + 1
    tiers = [(0.68, 0.18, 0.08), (0.4, 0.27, 0.1), (0.12, 0.36, 0.0)]
    right = [(x + w * h, y - at * h) for at, w, _ in tiers]
    inner = [(x + w * h, y - at * h) for at, _, w in tiers[:2]]
    pts = [(x, y - h), right[0], inner[0], right[1], inner[1], right[2]]
    pts += [(2 * x - px, py) for px, py in reversed(pts[1:])]
    crown = "M" + " L".join("%s,%s" % (n(px), n(py)) for px, py in pts) + "z"
    return path(crown, "#000000", GREEN, 1.5) + path("M%s,%s V%s" % (n(x), n(y - 0.12 * h), n(y + 2)), stroke=GREEN, width=1.5, cap="butt")


def snow(i):
    """A snow cap on the peak RIDGE[i]: filled white down to a ragged snow line about 7 high (in the scene's units)."""
    (ax, ay), (px, py), (bx, by) = RIDGE[i - 1], RIDGE[i], RIDGE[i + 1]
    lx, ly = px + (ax - px) * 7 / (ay - py), py + 7
    rx, ry = px + (bx - px) * 7 / (by - py), py + 7
    jag = [(0.25, 2.5), (0.45, -1), (0.7, 3)]
    line = [(lx, ly)] + [(lx + (rx - lx) * t, ly + (ry - ly) * t + dy) for t, dy in jag] + [(rx, ry)]
    d = "M%s,%s L%s,%s L%s,%s" % (lx, ly, px, py, rx, ry) + "".join(" L%s,%s" % p for p in reversed(line[:-1]))
    return path(mapped(d + "z", scene_pt), LINE, LINE, 1.4)


PEAKS = [i for i in range(1, len(RIDGE) - 1) if RIDGE[i][1] < RIDGE[i - 1][1] and RIDGE[i][1] < RIDGE[i + 1][1]]


# The moon, in five phases for tone: a dark new moon at 0 to full at 100 (each phase its own part, shown one at a time).
MOON = (140, 30, 8)
MOON_LIT = [0, 0.22, 0.5, 0.78, 1]


def moon(lit):
    """The moon's outline in grey, and its lit part: the right half circle, then back along the terminator, a half
    ellipse that bulges right for a crescent and left for a gibbous moon."""
    cx, cy, r = MOON
    k = 0.5523
    out = '<circle fill="#000000" stroke="%s" stroke-width="1" cx="%s" cy="%s" r="%s"/>\n' % (GREY, cx, cy, r)
    if not lit:
        return out
    t = r * (1 - 2 * lit)
    d = "M%s,%s C%s,%s %s,%s %s,%s C%s,%s %s,%s %s,%s" % tuple(n(v) for v in (
        cx, cy - r, cx + r * k, cy - r, cx + r, cy - r * k, cx + r, cy, cx + r, cy + r * k, cx + r * k, cy + r, cx, cy + r))
    d += " C%s,%s %s,%s %s,%s C%s,%s %s,%s %s,%sz" % tuple(n(v) for v in (
        cx + t * k, cy + r, cx + t, cy + r * k, cx + t, cy, cx + t, cy - r * k, cx + t * k, cy - r, cx, cy - r))
    return out + path(d, LINE)


def scene():
    """The mountains, hills, firs, ground and grass, each cut into parts a few dozen px wide. The mountains are lines only (the
    sky behind them is black anyway); each hill is its black fill, which hides the mountains' feet, then its line."""
    out = ""
    for k in range(0, len(RIDGE) - 1, 3):
        pts = RIDGE[k:k + 4]
        caps = "".join(snow(i) for i in PEAKS if k < i <= k + 3)
        out += group("ridge_%d" % (k // 3), caps + path(mapped("M" + " L".join("%s,%s" % p for p in pts), scene_pt), stroke=WATER, width=1.6))
    for k, (d, a, b) in enumerate(HILL_PARTS):
        fill = mapped(d + " L%s,160 L%s,160z" % (b[0], a[0]), scene_pt)
        out += group("hill_%d" % k, path(fill, "#000000") + path(mapped(d, scene_pt), stroke=GREEN, width=1.8))
    for k, (x, h) in enumerate(TREES):
        out += group("tree_%d" % k, fir(x, h))
    for k in range(6):
        out += group("ground_%d" % k, path(mapped("M%s,160.5 H%s" % (60 + 60 * k, 120 + 60 * k), scene_pt), stroke=OCHRE, width=2.4, cap="butt"))
    for k, x in enumerate((14, 71, 152, 177, 263, 346)):
        out += group("tuft_%d" % k, path(tuft(x), stroke=GREEN, width=1.6))
    return out


def markup():
    out = group("bg", '<path fill="#000000" d="M0,0 L480,0 L480,224 L0,224z"/>\n')
    for k, lit in enumerate(MOON_LIT):
        out += group("moon_%d" % k, moon(lit), hidden=k != 2)
    out += scene()
    out += figure()
    for k in range(SPECKS):
        out += group("speck_%d" % k, '<rect fill="%s" x="0" y="0" width="2" height="1.4"/>\n' % LINE, hidden=True)
    out += group("band", path("M0,0 H130 M152,0 H300 M322,0 H480 M24,3 H200 M236,3 H430", stroke=GREY, width=1.2, cap="butt"), hidden=True)
    return out + text_parts()


# Bigfoot's box takes in his limbs at their widest swing.
GROW = {"fig_w": (-14, -6, 14, 4)}


def boxes(markup):
    """Each top-level part in the document's order with the box it covers at rest (whole px, its strokes in) and
    whether it starts hidden."""
    out, depth, cur = [], 0, None
    for tag in re.finditer(r"<(/?)(g|path|circle|rect)\b([^>]*)>", markup):
        close, kind, attrs = tag.group(1), tag.group(2), tag.group(3)
        if kind == "g":
            if close:
                depth -= 1
                continue
            if depth == 0:
                cur = [re.search(r'id="([^"]+)"', attrs).group(1), 1e9, 1e9, -1e9, -1e9, 'visibility="hidden"' in attrs]
                out.append(cur)
            depth += 1
            continue
        assert depth > 0, "every mark sits in a named part"
        a = dict(re.findall(r'([\w-]+)="([^"]*)"', attrs))
        pad = float(a.get("stroke-width", 0)) / 2 + 1 if a.get("stroke") else 1
        if kind == "circle":
            cx, cy, rr = float(a["cx"]), float(a["cy"]), float(a["r"])
            pts = [(cx - rr, cy - rr), (cx + rr, cy + rr)]
        elif kind == "rect":
            x, y = float(a["x"]), float(a["y"])
            pts = [(x, y), (x + float(a["width"]), y + float(a["height"]))]
        else:
            assert not re.search(r"[a-y]", a["d"]), "absolute commands only"
            pts, px, py = [], 0.0, 0.0
            for cmd, args in re.findall(r"([MLHVCz])([^MLHVCz]*)", a["d"]):
                v = [float(t) for t in re.findall(r"-?[\d.]+", args)]
                if cmd == "H":
                    for x in v: px = x; pts.append((px, py))
                elif cmd == "V":
                    for y in v: py = y; pts.append((px, py))
                elif cmd != "z":
                    for k in range(0, len(v), 2):
                        px, py = v[k], v[k + 1]
                        pts.append((px, py))
        for x, y in pts:
            cur[1], cur[2] = min(cur[1], x - pad), min(cur[2], y - pad)
            cur[3], cur[4] = max(cur[3], x + pad), max(cur[4], y + pad)
    rows = []
    for name, x0, y0, x1, y1, hid in out:
        g = GROW.get(name, (0, 0, 0, 0))
        rows.append((name, math.floor(x0) + g[0], math.floor(y0) + g[1], math.ceil(x1) + g[2], math.ceil(y1) + g[3], hid))
    return rows


# The unit's own FX OFF card, copied from its lfo_popup.svg on the unit.
FX_OFF = ((404, 389), (6345, 3076))


# A black strip over the top rows, above everything but the FX OFF card: the tracking band and the snow reach the top
# edge, and partial redraws left their old pixels stuck on the screen's top row, so nothing that moves is drawn there.
LID = '<g id="lid">\n<rect fill="#000000" x="0" y="-2" width="480" height="3"/>\n</g>\n'


def main():
    before = (markup() + LID + '<g id="status_off" visibility="hidden">\n'
              '<rect x="0" y="0" width="480" height="220" fill="#000000" fill-opacity="0.8"/>\n').encode()
    after = b"</g>\n"
    stock = sum(length for _, length in FX_OFF)
    text = (b"op1f picture 2\nsize %d\nfrom tempo.svg 43996 eb050950\nfrom lfo_popup.svg 9429 c015753e\n"
            b"c 0 0 371\na %d\n" % (371 + len(before) + stock + len(after) + 7, len(before)) + before + b"\n"
            + b"".join(b"c 1 %d %d\n" % span for span in FX_OFF)
            + b"a %d\n" % len(after) + after + b"\nc 0 43989 7\n")
    with open("footage.svg.make", "wb") as f:
        f.write(text)
    parts = boxes(markup() + LID) + [("status_off", 0, 0, 480, 224, True)]
    table = ["enum { FT_PARTS = %d };" % len(parts), "struct FtPart { const char* name; short x0, y0, x1, y1, hidden; };",
             "static const FtPart FT_PART[FT_PARTS] = {"]
    table += ['    {"%s", %d, %d, %d, %d, %d},' % row for row in parts]
    with open("footage_shape.h", "w") as f:
        f.write("\n".join(table + ["};"]) + "\n")
    print("wrote footage.svg.make: %d bytes of our markup" % (len(before) + len(after)))
    print("rate widths (Q10):", [round(width(r) * 1024) for r in RATES], "free", round(width(FREE) * 1024), "space", round(SPACE * 1024), "cell", round(CELL * 1024), "gap", round(GAP * SCALE * 1024))


if __name__ == "__main__":
    main()
