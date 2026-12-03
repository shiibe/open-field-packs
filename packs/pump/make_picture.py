"""Writes pump.svg.make: the T3 page as an open-field Format 2 picture (tempo.svg's header and closing tag around our
own markup). Run from this folder: python3 -I make_picture.py

A sump pump in its pit, in cross-section, in lines; the four values in the corners. The page code (pump.cpp) moves
the parts named here; the picture itself holds no transforms, as the firmware's parser wants."""

import math
import re

LINE, DIM, SHINE, WATER, RED = "#A2A4A6", "#373D42", "#5E6368", "#4C7DA8", "#E52817"
COLOURS = [WATER, "#8A653C", LINE, RED]
K = 0.5523


def n(v):
    s = ("%.4f" % v).rstrip("0").rstrip(".")
    return "0" if s == "-0" else s


def rounded(x, y, w, h, r):
    k = r * K
    p = lambda a, b: n(a) + "," + n(b)
    return ("M" + p(x + r, y) + " L" + p(x + w - r, y) + " C" + p(x + w - r + k, y) + " " + p(x + w, y + r - k) + " "
            + p(x + w, y + r) + " L" + p(x + w, y + h - r) + " C" + p(x + w, y + h - r + k) + " " + p(x + w - r + k, y + h)
            + " " + p(x + w - r, y + h) + " L" + p(x + r, y + h) + " C" + p(x + r - k, y + h) + " " + p(x, y + h - r + k)
            + " " + p(x, y + h - r) + " L" + p(x, y + r) + " C" + p(x, y + r - k) + " " + p(x + r - k, y) + " " + p(x + r, y) + "z")


def path(d, fill="none", stroke=None, width=0, cap=None):
    st = ' stroke="%s" stroke-width="%s"' % (stroke, n(width)) if stroke else ""
    if cap:
        st += ' stroke-linecap="%s"' % cap
    return '<path fill="%s"%s d="%s"/>\n' % (fill, st, d)


def circle(x, y, r, fill, stroke=None, width=0):
    st = ' stroke="%s" stroke-width="%s"' % (stroke, n(width)) if stroke else ""
    return '<circle fill="%s"%s cx="%s" cy="%s" r="%s"/>\n' % (fill, st, n(x), n(y), n(r))


# The unit's own FX OFF card, copied from its lfo_popup.svg on the unit.
FX_OFF = ((404, 389), (6345, 3076))


def group(name, inner):
    return '<g id="%s">\n%s</g>\n' % (name, inner)


def text_mark(name, x, top, colour):
    return group(name, path("M%s,%sV%s" % (n(x), n(top + 15), n(top)), stroke=colour, width=1.3, cap="square"))


def hatch(boxes, step):
    d = ""
    for x0, y0, x1, y1 in boxes:
        c = math.ceil((x0 + y0) / step) * step
        while c < x1 + y1:
            a, b = max(x0, c - y1), min(x1, c - y0)
            if b - a > 1:
                d += "M%s,%s L%s,%s " % (n(a), n(c - a), n(b), n(c - b))
            c += step
    return d.strip()


def pipe_wall(o, start=160):
    r = 14 + o
    k = r * K
    x0, y0, x1 = 240 - o, 30 - o, 336 + o
    return ("M%s,%s V44 C%s,%s %s,%s 254,%s H322 C%s,%s %s,%s %s,44 V50"
            % (n(x0), n(start), n(x0), n(44 - k), n(254 - k), n(y0), n(y0), n(322 + k), n(y0), n(x1), n(44 - k), n(x1)))


def surface():
    d = "M181,196"
    for x in range(183, 300, 3):
        d += " L%d,%s" % (x, n(196 + math.sin((x - 181) / 4.2) * 1.4))
    return d


def pit():
    out = group("pit_top", path("M96,64.5 H178 M302,64.5 H384", stroke=DIM, width=1.5)
                + path(hatch([(96, 67, 172, 75), (308, 67, 384, 75)], 7), stroke=DIM, width=1.2, cap="round"))
    for name, box, wall, edge in (("pit_left", (164, 75, 172, 204), "M178,64 V190", "M172,64 V196"),
                                  ("pit_right", (308, 75, 316, 204), "M302,64 V190", "M308,64 V196"),
                                  ("pit_floor", (164, 204, 316, 212), "M178,190 V198 H302 V190", "M172,196 V204 H308 V196")):
        out += group(name, path(hatch([box], 7), stroke=DIM, width=1.2, cap="round") + path(wall, stroke=LINE, width=2.4)
                     + path(edge, stroke=DIM, width=1.4))
    return out + group("water", path(surface(), stroke=WATER, width=1.8, cap="round"))


def pipe():
    out = group("pipe", path(pipe_wall(6), stroke=LINE, width=1.8) + path(pipe_wall(-6), stroke=LINE, width=1.8)
                + path(pipe_wall(3, 148), stroke=SHINE, width=1.2))
    for i in range(5):
        out += group("pulse_%d" % i, path("M240,157 V163", stroke=WATER, width=4, cap="round"))
    for i, y in enumerate((152, 128, 94, 70, 44)):
        out += group("clamp_%d" % i, path(rounded(232, y, 16, 6, 1.5), "#000000", LINE, 1.6))
    for i, x in enumerate((254, 286, 316)):
        out += group("clamp_%d" % (5 + i), path(rounded(x, 22, 6, 16, 1.5), "#000000", LINE, 1.6))
    out += group("clamp_8", path(rounded(326, 48, 20, 6, 1.5), "#000000", LINE, 1.6))
    out += group("splash", path("M324,64.5 V59 L372,64.5", stroke=LINE, width=1.6))
    out += group("valve", path(rounded(229, 100, 22, 28, 4), "#000000", LINE, 1.8))
    out += group("wheel", circle(240, 114, 7.5, "none", LINE, 1.6)
                 + path("M240,114 V106.5 M240,114 L233.5,117.75 M240,114 L246.5,117.75", stroke=LINE, width=1.4, cap="round")
                 + circle(240, 106.5, 1.8, RED))
    return out + group("hub", circle(240, 114, 1.6, LINE))


def pump():
    body = path(rounded(222, 162, 36, 34, 5), "#000000", LINE, 2)
    body += path("M226,172 H254 M226,178 H254", stroke=LINE, width=1.2)
    body += path("M226,186 H230 M234,186 H238 M242,186 H246 M250,186 H254", stroke=LINE, width=1.6, cap="round")
    body += circle(252, 167, 2, "none", RED, 1.4) + group("led_on", circle(252, 167, 2, RED, RED, 1.4))
    out = group("pump", body)
    out += group("rod", path("M258,168 H272 M272,168 V108 M267,110 H277 M267,163 H277", stroke=LINE, width=1.6, cap="round"))
    out += group("float", path(rounded(265, 153, 14, 10, 3.5), "#000000", RED, 1.8))
    for i in range(6):
        out += group("spit_%d" % i, circle(336, 55, 1.6, "none", WATER, 1.2))
    return out


# Our own letters, in lines: a unit where digits and tall letters stand 9 high on the baseline (y 0, up negative),
# small letters 6. Each is (advance, path in M L H V C z with absolute coordinates).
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
OVAL = "M2.5,-6 C4,-6 5,-4.6 5,-3 C5,-1.4 4,0 2.5,0 C1,0 0,-1.4 0,-3 C0,-4.6 1,-6 2.5,-6z"
ARCH = "M0,-3.6 C0,-5 1,-6 2.5,-6 C4,-6 5,-5 5,-3.6 V0"
GLYPHS = dict({d: (5, p) for d, p in DIGITS.items()}, **{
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
})
GAP = 1.6
MONO = 6.5                                     # the digits of a value stand in cells this wide, so they can be swapped


def placed(d, scale, x0, y0):
    """The glyph's path moved to (x0, y0) and scaled: the picture holds no transforms."""
    out, xs, kind = [], True, "M"
    for tok in re.findall(r"[MLHVCz]|-?[\d.]+", d):
        if tok in "MLHVCz":
            out.append(tok)
            kind, xs = tok, True
        elif kind == "H":
            out.append(n(x0 + float(tok) * scale))
        elif kind == "V":
            out.append(n(y0 + float(tok) * scale))
        else:
            out.append(n(x0 + float(tok) * scale) if xs else n(y0 + float(tok) * scale))
            xs = not xs
    return " ".join(out).replace(" z", "z")


def width_of(text, gap):
    return sum(GLYPHS[c][0] for c in text) + gap * (len(text) - 1)


def words(text, x, baseline, scale, colour, width, right=False, gap=GAP):
    """A text in our letters, its left (or with right, its right) edge at x, `gap` between letters."""
    at = x - width_of(text, gap) * scale if right else x
    d = ""
    for c in text:
        adv, g = GLYPHS[c]
        if g:
            d += " " + placed(g, scale, at, baseline)
        at += (adv + gap) * scale
    return path(d.strip(), stroke=colour, width=width, cap="round")


def digit(name, ch, x, baseline, scale, colour, width):
    """One digit centred in a cell whose left is x, as a part the page shows or hides."""
    adv, g = GLYPHS[ch]
    return group(name, path(placed(g, scale, x + (MONO - adv) / 2 * scale, baseline), stroke=colour, width=width, cap="round"))


VALUE_SCALE, NAME_SCALE = 2.2, 1.15
NAME_GAP, WORD_GAP = 2.8, 2.2
CORNERS = [(16, 36, 54, False), (464, 36, 54, True), (16, 206, 175, False), (464, 206, 175, True)]
RATES = ["1 bar", "1/2", "1/4", "1/4t", "1/8", "1/8t", "1/16", "1/16t"]
NAMES = ["depth", "rate", "curve", "swing"]


def corners():
    """Each value as cells of digits the page shows one of (num<value>_<cell>_<digit>: cell 0 the first on the left for
    a value set from the left, the last on the right for one set from the right); rate as its eight words."""
    out = ""
    cell = MONO * VALUE_SCALE + GAP * VALUE_SCALE
    for i, (x, value_base, name_base, right) in enumerate(CORNERS):
        out += group("name_%d" % i, words(NAMES[i], x, name_base, NAME_SCALE, LINE, 1.3, right, NAME_GAP))
        if i == 1:
            for k, r in enumerate(RATES):
                out += group("rate_%d" % k, words(r, x, value_base, VALUE_SCALE, COLOURS[i], 2.2, right, WORD_GAP))
            continue
        for c in range(3):
            left = x - (c + 1) * cell + GAP * VALUE_SCALE if right else x + c * cell
            for ch in ("1" if right and c == 2 else "0" if not right and c == 2 else "0123456789"):
                out += digit("num%d_%d_%s" % (i, c, ch), ch, left, value_base, VALUE_SCALE, COLOURS[i], 2.2)
    return out


def markup():
    return group("bg", '<path fill="#000000" d="M0,0 L480,0 L480,224 L0,224z"/>\n') + pit() + pipe() + pump() + corners()


def boxes(markup):
    """Each top-level part in the document's order with the box it covers at rest (whole px, its strokes in) and
    whether it starts hidden."""
    out, depth, cur = [], 0, None
    for tag in re.finditer(r"<(/?)(g|path|circle)\b([^>]*)>", markup):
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
    return [(name, math.floor(x0), math.floor(y0), math.ceil(x1), math.ceil(y1), hid) for name, x0, y0, x1, y1, hid in out]


def main():
    before = (markup() + '<g id="status_off" visibility="hidden">\n'
              '<rect x="0" y="0" width="480" height="220" fill="#000000" fill-opacity="0.8"/>\n').encode()
    after = b"</g>\n"
    stock = sum(length for _, length in FX_OFF)
    text = (b"op1f picture 2\nsize %d\nfrom tempo.svg 43996 eb050950\nfrom lfo_popup.svg 9429 c015753e\n"
            b"c 0 0 371\na %d\n" % (371 + len(before) + stock + len(after) + 7, len(before)) + before + b"\n"
            + b"".join(b"c 1 %d %d\n" % span for span in FX_OFF)
            + b"a %d\n" % len(after) + after + b"\nc 0 43989 7\n")
    with open("pump.svg.make", "wb") as f:
        f.write(text)
    parts = boxes(markup()) + [("status_off", 0, 0, 480, 224, True)]
    table = ["enum { PP_PARTS = %d };" % len(parts), "struct PpPart { const char* name; short x0, y0, x1, y1, hidden; };",
             "static const PpPart PP_PART[PP_PARTS] = {"]
    table += ['    {"%s", %d, %d, %d, %d, %d},' % row for row in parts]
    with open("pump_shape.h", "w") as f:
        f.write("\n".join(table + ["};"]) + "\n")
    print("wrote pump.svg.make: %d bytes of our markup, %d parts; pump_shape.h" % (len(before) + len(after), len(parts)))


if __name__ == "__main__":
    main()
