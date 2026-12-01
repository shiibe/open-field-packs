"""Writes footage.svg.make: the T3 page as an open-field Format 2 picture (tempo.svg's header and closing tag around our
own markup, and the unit's own FX OFF card from its lfo_popup.svg). Run from this folder: python3 -I make_picture.py

Found footage: a camcorder tape of bigfoot walking along a creek between firs, behind a fallen log. The scene is drawn
three times, white over a red and a blue copy that the page slides apart for the colour bleed. The values sit in the
camcorder's on-screen text, in our own capital letters. The page code (footage.cpp) moves and shows the parts named here;
the picture holds no transforms, as the firmware's parser wants."""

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


def ghost(colour):
    """A copy of bigfoot's head and body only, for the colour bleed: the page moves it with him."""
    return path(mapped(TORSO, fig_pt), stroke=colour, width=1.8)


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
    out = '<circle id="dot" fill="%s" cx="21" cy="21" r="4.5"/>\n' % RED
    out += osd("REC", 32, 27, LINE) + osd("OCT 20 1987", RIGHT, 186, LINE, True)
    clock = "AM 3:04:00"
    CLOCK_DIGITS = ["123456789", "012345", "0123456789", "012345", "0123456789"]
    at = RIGHT - width(clock)
    cell, ticks = 0, ""
    for c in clock:
        adv = GLYPHS[c][0]
        if c.isdigit():
            for d in CLOCK_DIGITS[cell]:
                ticks += group("tc_%d_%s" % (cell, d), osd(d, at, 27, LINE), hidden=d != c)
            cell += 1
        elif c != " ":
            out += osd(c, at, 27, LINE)
        at += (adv + GAP) * SCALE
    out += group("clock", ticks)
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
        out += group("cells_%d" % i, cells)
    out += group("names", names)
    start = LEFT + max(width(NAMES[0][0]), width(NAMES[1][0])) + SPACE
    out += group("modes", "".join(group("mode_%d" % k, osd(m, start, TOP, COLOURS[0]), hidden=True) for k, m in enumerate(MODES)))
    out += group("rates", "".join(group("rate_%d" % k, osd(r, RIGHT, TOP, COLOURS[1], True), hidden=True) for k, r in enumerate(RATES)))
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
    out += group("rnums", rnums)
    out += group("rate_hz", path(fixed.strip(), stroke=COLOURS[1], width=INK), hidden=True)
    return out


def markup():
    out = '<path fill="#000000" d="M0,0 L480,0 L480,224 L0,224z"/>\n'
    out += path(mapped(MOUNTAINS, scene_pt), "#000000", WATER, 1.6)
    out += path(mapped(HILLS, scene_pt), "#000000", GREEN, 1.8)
    out += path(mapped("M60,160.5 H420", scene_pt), stroke=OCHRE, width=2.4)
    out += path(" ".join(tuft(x) for x in (14, 71, 152, 177, 263, 346)), stroke=GREEN, width=1.6)
    out += group("bleed_b", ghost(WATER)) + group("bleed_r", ghost(RED))
    out += figure()
    for k in range(SPECKS):
        out += group("speck_%d" % k, '<rect fill="%s" x="0" y="0" width="2" height="1.4"/>\n' % LINE, hidden=True)
    out += group("band", path("M0,0 H130 M152,0 H300 M322,0 H480 M24,3 H200 M236,3 H430", stroke=GREY, width=1.2, cap="butt"), hidden=True)
    return out + text_parts()


# The unit's own FX OFF card, copied from its lfo_popup.svg on the unit.
FX_OFF = ((404, 389), (6345, 3076))


def main():
    before = (markup() + '<g id="status_off" visibility="hidden">\n'
              '<rect x="0" y="0" width="480" height="220" fill="#000000" fill-opacity="0.8"/>\n').encode()
    after = b"</g>\n"
    stock = sum(length for _, length in FX_OFF)
    text = (b"op1f picture 2\nsize %d\nfrom tempo.svg 43996 eb050950\nfrom lfo_popup.svg 9429 c015753e\n"
            b"c 0 0 371\na %d\n" % (371 + len(before) + stock + len(after) + 7, len(before)) + before + b"\n"
            + b"".join(b"c 1 %d %d\n" % span for span in FX_OFF)
            + b"a %d\n" % len(after) + after + b"\nc 0 43989 7\n")
    with open("footage.svg.make", "wb") as f:
        f.write(text)
    print("wrote footage.svg.make: %d bytes of our markup" % (len(before) + len(after)))
    print("rate widths (Q10):", [round(width(r) * 1024) for r in RATES], "free", round(width(FREE) * 1024), "space", round(SPACE * 1024), "cell", round(CELL * 1024), "gap", round(GAP * SCALE * 1024))


if __name__ == "__main__":
    main()
