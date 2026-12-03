"""Writes flamingo.svg.make: the T3 page as an open-field Format 2 picture (tempo.svg's header and closing tag around
our own markup, and the unit's own FX OFF card from its lfo_popup.svg). Run from this folder: python3 -I make_picture.py

A flamingo on one leg in a pond with lily pads and cattails. Its neck is a row of beads the page slides sideways, so a
wave runs up it; rings spread on the water. The values sit in the corners in our own capital letters. The page code
(flamingo.cpp) moves and shows the parts named here; the picture holds no transforms, as the firmware's parser wants."""

import math
import re

LINE, GREY, DIM, WATER, OCHRE, RED = "#E6E7E8", "#A2A4A6", "#373D42", "#4C7DA8", "#8A653C", "#E52817"
PINK, GREEN = "#F28AA0", "#5DAA5B"
COLOURS = [WATER, OCHRE, GREY, RED]
RINGS, POSES, SIZES, AMPS = 4, 15, 3, (3, 5.5, 8)
NECK = [((262, 92), (276, 80), (276, 62), (266, 52)), ((266, 52), (258, 44), (262, 34), (270, 32))]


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


def bez(seg, t):
    (x0, y0), (x1, y1), (x2, y2), (x3, y3) = seg
    u = 1 - t
    return (u ** 3 * x0 + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t ** 3 * x3, u ** 3 * y0 + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t ** 3 * y3)


LIFT = -14


def up(d):
    return mapped(d, lambda x, y: (x, y + LIFT))


def neck_at(t):
    return bez(NECK[0], t / 0.55) if t < 0.55 else bez(NECK[1], (t - 0.55) / 0.45)


def pad(x, y, r):
    return "M%s,%s L%s,%s C%s,%s %s,%s %s,%s C%s,%s %s,%s %s,%sz" % tuple(n(v) for v in (
        x, y, x + r, y - r * 0.18, x + r, y - r * 0.5, x - r, y - r * 0.5, x - r, y, x - r, y + r * 0.45, x + r, y + r * 0.45, x + r, y + r * 0.12))


def neck(amp, phase):
    """The neck as one smooth curve, bent by a wave of `amp` px at `phase` (a whole turn is 1), with the head on top."""
    count = 8
    pts = []
    for k in range(count + 1):
        t = k / count
        x, y = neck_at(t)
        y += LIFT
        pts.append((x + amp * math.sin(2 * math.pi * (phase - t * 0.75)) * min(1, t * 3), y))
    d = "M%s,%s" % (n(pts[0][0]), n(pts[0][1]))
    for i in range(count):
        p0, p1, p2, p3 = pts[max(0, i - 1)], pts[i], pts[i + 1], pts[min(count, i + 2)]
        c1 = (p1[0] + (p2[0] - p0[0]) / 6, p1[1] + (p2[1] - p0[1]) / 6)
        c2 = (p2[0] - (p3[0] - p1[0]) / 6, p2[1] - (p3[1] - p1[1]) / 6)
        d += " C%s,%s %s,%s %s,%s" % tuple(n(v) for v in (c1[0], c1[1], c2[0], c2[1], p2[0], p2[1]))
    hx = pts[-1][0] - 270
    out = path(d, stroke=PINK, width=3)
    out += '<circle fill="#000000" stroke="%s" stroke-width="2.2" cx="%s" cy="%s" r="6"/>\n<circle fill="%s" cx="%s" cy="%s" r="1.2"/>\n' % (PINK, n(274 + hx), n(32 + LIFT), LINE, n(276 + hx), n(30 + LIFT))
    out += path(mapped("M279,32 L290,36 C292,37 291,40 288,40 L282,38", lambda x, y: (x + hx, y + LIFT)), "#000000", LINE, 2)
    return out


SUN, FAR = "#F2C14E", "#8E4F5C"


def little(x, y, sc):
    """A small flamingo on the far shore, feet at (x, y)."""
    at = lambda px, py: (x + px * sc, y + py * sc)
    d = mapped("M0,0 V-26 M-4,0 H4 M-6,-26 C-6,-34 6,-38 14,-34 C20,-31 18,-24 10,-23 C2,-22 -6,-22 -6,-26z", at)
    d += " " + mapped("M12,-34 C20,-42 18,-52 12,-56 C8,-59 10,-64 16,-64 L22,-62", at)
    return path(d, stroke=FAR, width=1.4)


def scene():
    out = group("bg", '<path fill="#000000" d="M0,0 L480,0 L480,224 L0,224z"/>\n')
    out += group("sun", '<circle fill="none" stroke="%s" stroke-width="1.8" cx="420" cy="0" r="10"/>\n' % SUN
                 + path("M420,-16 V-20 M420,16 V20 M404,0 H400 M436,0 H440 M409,-11 L406,-14 M431,-11 L434,-14 M409,11 L406,14 M431,11 L434,14", stroke=SUN, width=1.6), hidden=True)
    out += group("moon", path("M424,-10 C416,-10 410,-4 410,3 C410,10 416,15 424,15 C418,12 415,8 415,3 C415,-3 418,-7 424,-10z", LINE), hidden=True)
    out += group("flock_0", little(150, 147 + LIFT + 6, 0.55), hidden=True) + group("flock_1", little(352, 147 + LIFT + 4, 0.5), hidden=True)
    out += group("pond", path(up("M70,172 C70,158 410,158 410,172 C410,190 70,190 70,172z"), "#000000", WATER, 1.8)
                 + path(up("M120,180 H170 M300,182 H350 M200,186 H250"), stroke=DIM, width=1.2))
    for k in range(RINGS):
        out += group("ring_%d" % k, path("M-30,0 C-30,-6 30,-6 30,0 C30,6 -30,6 -30,0z", stroke=WATER, width=1.4), hidden=True)
    out += group("pads_l", path(up(pad(150, 172, 14)), "#000000", GREEN, 1.6))
    out += group("pads_r", path(" ".join(up(pad(*p)) for p in [(330, 176, 11), (372, 168, 8)]), "#000000", GREEN, 1.6)
                 + path(up("M326,170 C322,164 326,160 330,164 C334,160 338,164 334,170z"), PINK))
    out += group("reeds", path(up("M94,172 C92,150 96,132 100,118 M102,172 C104,146 108,136 112,128 M86,172 C82,156 80,146 76,138"), stroke=GREEN, width=1.8)
                 + path(up("M100,118 V108 M112,128 V118"), stroke=OCHRE, width=4.5))
    bird = path(up("M246,118 L248,144 L246,170 M246,170 L238,172 M246,170 L254,172 M236,118 L230,140 L246,134"), stroke=PINK, width=2.2)
    bird += '<circle fill="%s" cx="248" cy="%s" r="1.8"/>\n<circle fill="%s" cx="230" cy="%s" r="1.8"/>\n' % (PINK, n(144 + LIFT), PINK, n(140 + LIFT))
    bird += path(up("M210,104 C210,90 230,82 252,86 C268,88 278,98 274,108 C270,118 250,124 232,120 C218,118 210,112 210,104z"), "#000000", PINK, 2.4)
    bird += path(up("M222,104 C232,98 246,98 256,104"), stroke=PINK, width=1.6)
    necks = group("neck_still", neck(0, 0))
    for size in range(SIZES):
        for pose in range(POSES):
            necks += group("neck_%d_%d" % (size, pose), neck(AMPS[size], pose / POSES), hidden=True)
    dunk = path(up("M262,92 C286,92 300,112 302,140"), stroke=PINK, width=3)
    dunk += '<circle fill="#000000" stroke="%s" stroke-width="2.2" cx="303" cy="%s" r="5.5"/>\n' % (PINK, n(145 + LIFT))
    dunk += path(up("M306,149 L310,158"), stroke=LINE, width=2.2) + path(up("M292,158 C294,154 298,154 300,158 M308,158 C310,154 314,154 316,158"), stroke=WATER, width=1.4)
    necks += group("neck_dunk", dunk, hidden=True)
    out += group("bird", bird)
    out += group("necks", necks)
    for k in range(2):
        out += group("sing_%d" % k, '<circle fill="%s" cx="0" cy="0" r="2.4"/>\n' % LINE + path("M2.2,0 V-10 C5,-9 6,-7 5,-5", stroke=LINE, width=1.4), hidden=True)
    return out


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
    "G": (6, "M6,-7.6 C5.4,-8.6 4.4,-9 3.3,-9 C1.3,-9 0,-7.2 0,-4.5 C0,-1.8 1.3,0 3.3,0 C4.6,0 6,-0.8 6,-2.6 V-4 H3.6"),
    "J": (5, "M5,-9 V-2.6 C5,-0.9 4,0 2.6,0 C1.3,0 0.3,-0.8 0,-2"),
    "U": (6, "M0,-9 V-3 C0,-1 1.3,0 3,0 C4.7,0 6,-1 6,-3 V-9"),
    "#": (6, "M2.2,-8 L1.6,-1 M4.8,-8 L4.2,-1 M0.4,-5.6 H6 M0,-3.2 H5.6"),
    "-": (5, "M0.5,-4 H4.5"),
    ".": (2, "M1,-0.6 V-0.4"),
})

OVAL = "M2.5,-6 C4,-6 5,-4.6 5,-3 C5,-1.4 4,0 2.5,0 C1,0 0,-1.4 0,-3 C0,-4.6 1,-6 2.5,-6z"
ARCH = "M0,-3.6 C0,-5 1,-6 2.5,-6 C4,-6 5,-5 5,-3.6 V0"
LOWER = {
    "/": (4, "M4,-9.5 L0,1"),
    " ": (3, ""),
    "a": (5, OVAL + " M5,-6 V0"),
    "b": (5, "M0,-9 V0 " + OVAL),
    "c": (4.8, "M4.8,-4.8 C4.4,-5.6 3.6,-6 2.6,-6 C1.1,-6 0,-4.7 0,-3 C0,-1.3 1.1,0 2.6,0 C3.6,0 4.4,-0.4 4.8,-1.2"),
    "d": (5, OVAL + " M5,-9 V0"),
    "e": (5, "M0.2,-3 H5 C5,-4.8 3.9,-6 2.5,-6 C1,-6 0,-4.6 0,-3 C0,-1.3 1.1,0 2.6,0 C3.6,0 4.4,-0.5 4.8,-1.2"),
    "f": (3.6, "M3.6,-8.6 C3.3,-8.9 2.9,-9 2.5,-9 C1.6,-9 1,-8.3 1,-7.3 V0 M0,-6 H3.4"),
    "g": (5, OVAL + " M5,-6 V1 C5,2.3 4,3 2.5,3 C1.6,3 0.9,2.7 0.4,2.2"),
    "h": (5, "M0,-9 V0 " + ARCH),
    "i": (1, "M0.5,-6 V0 M0.5,-8.5 V-8.4"),
    "n": (5, "M0,-6 V0 " + ARCH),
    "o": (5, OVAL),
    "p": (5, OVAL + " M0,-6 V3"),
    "r": (3.6, "M0,-6 V0 M0,-3.4 C0.3,-5 1.4,-6 3,-6 H3.6"),
    "s": (4.8, "M4.6,-5.2 C4.2,-5.7 3.4,-6 2.5,-6 C1.2,-6 0.3,-5.3 0.3,-4.4 C0.3,-2.4 4.8,-3.4 4.8,-1.5 C4.8,-0.6 3.9,0 2.5,0 C1.5,0 0.6,-0.3 0.1,-0.9"),
    "t": (3.6, "M1.5,-8.5 V-1.2 C1.5,-0.4 2,0 2.8,0 H3.6 M0,-6 H3.6"),
    "u": (5, "M0,-6 V-2.4 C0,-1 1,0 2.5,0 C4,0 5,-1 5,-2.4 M5,-6 V0"),
    "v": (5, "M0,-6 L2.5,0 L5,-6"),
    "w": (7, "M0,-6 L1.6,0 L3.5,-4.6 L5.4,0 L7,-6"),
    "l": (1, "M0.5,-9 V0"),
    "j": (2.5, "M2,-6 V1.5 C2,2.7 1.3,3.2 0.2,3 M2,-8.5 V-8.4"),
    "z": (5, "M0,-6 H5 L0,0 H5"),
    "m": (8, "M0,-6 V0 M0,-3.6 C0,-5 0.8,-6 2,-6 C3.2,-6 4,-5 4,-3.6 V0 M4,-3.6 C4,-5 4.8,-6 6,-6 C7.2,-6 8,-5 8,-3.6 V0"),
    "x": (5, "M0,-6 L5,0 M5,-6 L0,0"),
    "k": (5, "M0,-9 V0 M4.6,-6 L0,-2.2 M1.6,-3.6 L5,0"),
}
GLYPHS.update(LOWER)

GAP, SLANT, VALUE, NAME, INK = 1.6, 0.22, 1.3, 0.9, 1.8
X, VALUE_Y, NAME_Y = (16, 165.33, 314.67, 464), 198, 216
ALIGN = "lccr"
NAMES = [["mode", "rate", "depth", "color"], ["manual", "mix", "tone", "width"]]
MODES = ["strut", "dunk", "sing"]
RATES = ["4 bar", "2 bar", "1 bar", "1/2", "1/4", "1/8"]
FREE = "0.00 hz"
NOTES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]


def advance(c, scale=VALUE):
    return (GLYPHS[c][0] + GAP) * scale


def width(text, scale=VALUE):
    return sum(advance(c, scale) for c in text) - GAP * scale


def letters(text, x, baseline, scale):
    at, d = x, ""
    for c in text:
        adv, g = GLYPHS[c]
        if g:
            d += " " + mapped(g, lambda gx, gy, at=at: (at + (gx - gy * SLANT) * scale, baseline + gy * scale))
        at += (adv + GAP) * scale
    return d.strip()


def placed(text, i, scale=VALUE):
    """Where `text` starts in column i: from the column's left edge, its middle or its right edge."""
    return X[i] - {"l": 0, "c": width(text, scale) / 2, "r": width(text, scale)}[ALIGN[i]]


def ink(text, x, baseline, colour, scale=VALUE):
    return path(letters(text, x, baseline, scale), stroke=colour, width=INK * scale / VALUE)


def text_parts():
    out = ""
    cell = advance("0")
    for i in range(4):
        for layer in (0, 1):
            name = NAMES[layer][i]
            out += group("name_%d_%d" % (i, layer), ink(name, placed(name, i, NAME), NAME_Y, PINK, NAME), hidden=True)
        digits = ""
        for c in range(3):
            for d in ("1" if ALIGN[i] == "r" else "0") if c == 2 else "0123456789":
                x = X[i] - 5 * VALUE - c * cell if ALIGN[i] == "r" else X[i] + c * cell
                digits += group("num_%d_%d_%s" % (i, c, d), ink(d, x, VALUE_Y, COLOURS[i]), hidden=True)
        out += group("digits_%d" % i, digits)
    out += "".join(group("mode_%d" % k, ink(m, X[0], VALUE_Y, COLOURS[0]), hidden=True) for k, m in enumerate(MODES))
    out += "".join(group("note_%d" % k, ink(note, X[0], VALUE_Y, COLOURS[0]), hidden=True) for k, note in enumerate(NOTES))
    out += "".join(group("oct_%d" % o, ink(str(o), X[0] + advance("C") + advance("#"), VALUE_Y, COLOURS[0]), hidden=True) for o in range(2, 6))
    out += "".join(group("rate_%d" % k, ink(r, placed(r, 1), VALUE_Y, COLOURS[1]), hidden=True) for k, r in enumerate(RATES))
    at, cell_no, fixed = placed(FREE, 1), 0, ""
    for c in FREE:
        if c == "0":
            for d in "0123456789":
                out += group("rnum_%d_%s" % (cell_no, d), ink(d, at, VALUE_Y, COLOURS[1]), hidden=True)
            cell_no += 1
        elif c != " ":
            fixed += letters(c, at, VALUE_Y, VALUE) + " "
        at += advance(c)
    out += group("rate_hz", path(fixed.strip(), stroke=COLOURS[1], width=INK), hidden=True)
    for sign, name in (("-", "minus"), ("+", "plus")):
        out += group("sign_" + name, ink(sign, X[3] - width(sign), VALUE_Y, COLOURS[3]), hidden=True)
    return out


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
        rows.append((name, math.floor(x0), math.floor(y0), math.ceil(x1), math.ceil(y1), hid))
    return rows


# The unit's own FX OFF card, copied from its lfo_popup.svg on the unit.
FX_OFF = ((404, 389), (6345, 3076))


def main():
    before = (scene() + text_parts() + '<g id="status_off" visibility="hidden">\n'
              '<rect x="0" y="0" width="480" height="220" fill="#000000" fill-opacity="0.8"/>\n').encode()
    after = b"</g>\n"
    stock = sum(length for _, length in FX_OFF)
    text = (b"op1f picture 2\nsize %d\nfrom tempo.svg 43996 eb050950\nfrom lfo_popup.svg 9429 c015753e\n"
            b"c 0 0 371\na %d\n" % (371 + len(before) + stock + len(after) + 7, len(before)) + before + b"\n"
            + b"".join(b"c 1 %d %d\n" % span for span in FX_OFF)
            + b"a %d\n" % len(after) + after + b"\nc 0 43989 7\n")
    with open("flamingo.svg.make", "wb") as f:
        f.write(text)
    parts = boxes(scene() + text_parts()) + [("status_off", 0, 0, 480, 224, True)]
    table = ["enum { FL_PARTS = %d };" % len(parts), "struct FlPart { const char* name; short x0, y0, x1, y1, hidden; };",
             "static const FlPart FL_PART[FL_PARTS] = {"]
    table += ['    {"%s", %d, %d, %d, %d, %d},' % row for row in parts]
    with open("flamingo_shape.h", "w") as f:
        f.write("\n".join(table + ["};"]) + "\n")
    print("wrote flamingo.svg.make: %d bytes of our markup" % (len(before) + len(after)))
    print("digit cell %d, gap %d (Q10)" % (round(advance("0") * 1024), round(GAP * VALUE * 1024)))


if __name__ == "__main__":
    main()
