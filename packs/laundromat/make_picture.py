"""Writes laundromat.svg.make, the T3 page as an open-field Format 2 picture (tempo.svg's header and closing tag around
our own markup, and the unit's own FX OFF card from its lfo_popup.svg), and laundromat_shape.h, the places and sizes the
page code needs. Run from this folder: python3 -I make_picture.py

A laundromat in thin lines: eight washers in a row, each one a repeat of the echo, with a face on its panel. A window
with curtains and a plant, a clock that ticks once a repeat, four coin-op dials on the wall, and laundry baskets. The
dials' names and values are set in Allo. The picture holds no transforms, as the firmware's parser wants; the page
(laundromat.cpp) shows, hides and moves the parts named here."""

import importlib.util
import math
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("flamingo_picture", os.path.join(HERE, "..", "flamingo", "make_picture.py"))
fl = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fl)
n, path, group, mapped = fl.n, fl.path, fl.group, fl.mapped
spec = importlib.util.spec_from_file_location("laundromat_glyphs", os.path.join(HERE, "glyphs.py"))
gl = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gl)

INK, DIM, BLACK = "#E6E7E8", "#555759", "#000000"
BLUE, GREEN, PINK, YELLOW, RED, WATER, ICE = "#4FA3FF", "#55E08A", "#FF7AC8", "#FFD24A", "#F0642A", "#3A7BFF", "#A8DCFF"
KNOB = ["#4C7DA8", "#8A653C", "#A2A4A6", "#E52817"]
CLOTHES = [("tee", PINK), ("sock", YELLOW), ("tee", BLUE), ("sock", GREEN)]

VP, DEPTH = (240, 56), 0.12
W, H, X0, Y0 = 50, 82, 40, 100
B = Y0 + H
MACHINES, LEVELS, ROCK, WAVES, LOADS = 8, 6, 64, 3, 3
DOOR_R = min((H - 24) * 0.38, W * 0.36)
DIAL_X, DIAL_Y, DIAL_R, VALUE_Y, NAME_Y = (167, 237, 307, 377), 31, 14, 61, 75
VALUE_PX, NAME_PX, SEGMENTS = 15, 11.5, 20
CLOCK = (432, 33, 16)
# The window is drawn at (24, 8) and set down smaller at WINDOW_AT, clear of the wall.
WINDOW_AT, WINDOW_K = (40, 13), 0.82
CLOUD_Y = 35


def back(x, y, d=DEPTH):
    return x + (VP[0] - x) * d, y + (VP[1] - y) * d


def P(*pts):
    return "M" + " L".join("%s,%s" % (n(x), n(y)) for x, y in pts)


def arc(cx, cy, r, a0, a1, move=True):
    """A circular arc as cubics, angles in radians clockwise from +x (y down)."""
    segs = max(1, int(math.ceil(abs(a1 - a0) / (math.pi / 2) - 1e-9)))
    step = (a1 - a0) / segs
    k = 4 / 3 * math.tan(step / 4)
    out = ("M%s,%s" % (n(cx + r * math.cos(a0)), n(cy + r * math.sin(a0)))) if move else ""
    a = a0
    for _ in range(segs):
        b = a + step
        p1 = (cx + r * (math.cos(a) - k * math.sin(a)), cy + r * (math.sin(a) + k * math.cos(a)))
        p2 = (cx + r * (math.cos(b) + k * math.sin(b)), cy + r * (math.sin(b) - k * math.cos(b)))
        out += " C%s,%s %s,%s %s,%s" % tuple(n(v) for v in (*p1, *p2, cx + r * math.cos(b), cy + r * math.sin(b)))
        a = b
    return out.strip()


def ellipse(cx, cy, rx, ry):
    k = 0.5523
    return "M%s,%s C%s,%s %s,%s %s,%s C%s,%s %s,%s %s,%s C%s,%s %s,%s %s,%s C%s,%s %s,%s %s,%sz" % tuple(n(v) for v in (
        cx + rx, cy, cx + rx, cy + ry * k, cx + rx * k, cy + ry, cx, cy + ry,
        cx - rx * k, cy + ry, cx - rx, cy + ry * k, cx - rx, cy,
        cx - rx, cy - ry * k, cx - rx * k, cy - ry, cx, cy - ry,
        cx + rx * k, cy - ry, cx + rx, cy - ry * k, cx + rx, cy))


def rrect(x, y, w, h, r):
    k = 0.5523 * r
    return ("M%s,%s L%s,%s C%s,%s %s,%s %s,%s L%s,%s C%s,%s %s,%s %s,%s L%s,%s C%s,%s %s,%s %s,%s L%s,%s C%s,%s %s,%s %s,%sz" % tuple(n(v) for v in (
        x + r, y, x + w - r, y, x + w - r + k, y, x + w, y + r - k, x + w, y + r,
        x + w, y + h - r, x + w, y + h - r + k, x + w - r + k, y + h, x + w - r, y + h,
        x + r, y + h, x + r - k, y + h, x, y + h - r + k, x, y + h - r,
        x, y + r, x, y + r - k, x + r - k, y, x + r, y)))


def circle(cx, cy, r, stroke=None, width=1, fill="none"):
    st = ' stroke="%s" stroke-width="%s"' % (stroke, n(width)) if stroke else ""
    return '<circle fill="%s"%s cx="%s" cy="%s" r="%s"/>\n' % (fill, st, n(cx), n(cy), n(r))


def quad(p0, c, p1):
    """A quadratic as the cubic it equals, written from p0 (not included)."""
    c1 = (p0[0] + (c[0] - p0[0]) * 2 / 3, p0[1] + (c[1] - p0[1]) * 2 / 3)
    c2 = (p1[0] + (c[0] - p1[0]) * 2 / 3, p1[1] + (c[1] - p1[1]) * 2 / 3)
    return " C%s,%s %s,%s %s,%s" % tuple(n(v) for v in (*c1, *c2, *p1))


# ---------------------------------------------------------------- Allo
def allo(text, x, baseline, px):
    k, at, d = px / 1000, x, ""
    for c in text:
        adv, g = gl.GLYPHS[c]
        if g:
            d += " " + mapped(g, lambda gx, gy, at=at: (at + gx * k, baseline + gy * k))
        at += adv * k
    return d.strip()


def allo_width(text, px):
    return sum(gl.GLYPHS[c][0] for c in text) * px / 1000


def centred(text, cx, baseline, px, colour):
    return path(allo(text, cx - allo_width(text, px) / 2, baseline, px), colour)


# ---------------------------------------------------------------- the room
def room():
    wb = back(0, B)[1]
    L, R = 18, 462
    out = path("M%s,-2 V%s H%s V-2" % (L, n(wb), R), stroke=DIM, width=1)

    def side(x0, y):
        return x0 + (x0 - VP[0]) * (y - wb) / (wb - VP[1])

    d = []
    for x0 in range(L, R + 1, 28):
        t = (224 - wb) / (wb - VP[1])
        d.append(P((x0, wb), (x0 + (x0 - VP[0]) * t, 224)))
    for k in range(1, 5):
        y = VP[1] + (wb - VP[1]) / (1 - 0.1 * k)
        if y < 224:
            d.append(P((max(0, side(L, y)), y), (min(480, side(R, y)), y)))
    d.append(P((L, wb), (side(L, 224), 224)))
    d.append(P((R, wb), (side(R, 224), 224)))
    out += path(" ".join(d), stroke=DIM, width=1)
    return out


def window():
    wx, wy, ww, wh = 24, 8, 96, 70
    out = ""
    sky = [(0, 26), (14, 18), (26, 30), (40, 14), (54, 24), (70, 20)]
    d, dots = [], []
    for bx, bh in sky:
        x, top = wx + 6 + bx, wy + wh - 6 - bh
        d.append(P((x, wy + wh - 6), (x, top), (x + 12, top), (x + 12, wy + wh - 6)))
        y = wy + wh - bh + 1
        while y < wy + wh - 9:
            dots.append("M%s,%s H%s M%s,%s H%s" % (n(x + 3), n(y), n(x + 4), n(x + 8), n(y), n(x + 9)))
            y += 6
    out += path(" ".join(d), stroke=DIM, width=1) + path(" ".join(dots), stroke=DIM, width=1)
    sx, sy = wx + 62, wy + 20
    out += circle(sx, sy, 6, YELLOW, 1.3)
    rays_all = ""
    for k in range(1):
        rays = " ".join(P((sx + math.cos(a) * 9, sy + math.sin(a) * 9), (sx + math.cos(a) * 12, sy + math.sin(a) * 12))
                        for a in (j * math.pi / 4 + k * math.pi / 12 for j in range(8)))
        rays_all += path(rays, stroke=YELLOW, width=1.1)
    out += rays_all
    c0 = wx + 30
    cloud = "M%s,%s" % (n(c0), n(CLOUD_Y)) + " " + arc(c0 + 5, CLOUD_Y, 5, math.pi, 1.85 * math.pi, False)
    cloud += " L%s,%s " % (n(c0 + 12 + 6.5 * math.cos(1.15 * math.pi)), n(CLOUD_Y - 2 + 6.5 * math.sin(1.15 * math.pi)))
    cloud += arc(c0 + 12, CLOUD_Y - 2, 6.5, 1.15 * math.pi, 1.95 * math.pi, False)
    cloud += " L%s,%s " % (n(c0 + 20 + 4.5 * math.cos(1.2 * math.pi)), n(CLOUD_Y + 4.5 * math.sin(1.2 * math.pi)))
    cloud += arc(c0 + 20, CLOUD_Y, 4.5, 1.2 * math.pi, 2 * math.pi, False) + "z"
    out += path(cloud, BLACK, BLUE, 1.2)
    frame = "M%s,%s H%s V%s H%sz M%s,%s H%s V%s H%sz" % tuple(n(v) for v in (wx, wy, wx + ww, wy + wh, wx, wx + 6, wy + 6, wx + ww - 6, wy + wh - 6, wx + 6))
    frame += " " + P((wx, wy), (wx + 6, wy + 6)) + " " + P((wx + ww, wy), (wx + ww - 6, wy + 6))
    frame += " " + P((wx + ww / 2, wy + 6), (wx + ww / 2, wy + wh - 6)) + " " + P((wx + 6, wy + wh / 2), (wx + ww - 6, wy + wh / 2))
    out += path(frame, stroke=INK, width=1.4)
    out += path(P((wx - 6, wy + 9), (wx + ww + 6, wy + 9)), stroke=INK, width=1.6)
    for x0, dr in ((wx + 2, 1), (wx + ww - 2, -1)):
        d = "M%s,%s L%s,%s" % (n(x0), n(wy + 9), n(x0 + dr * 22), n(wy + 9))
        d += quad((x0 + dr * 22, wy + 9), (x0 + dr * 12, wy + 26), (x0 + dr * 7, wy + 42)) + " L%s,%sz" % (n(x0), n(wy + 44))
        out += path(d, BLACK, PINK, 1.2)
        folds = "M%s,%s L%s,%s M%s,%s" % (n(x0 + dr * 7), n(wy + 11), n(x0 + dr * 4), n(wy + 42), n(x0 + dr * 14), n(wy + 11))
        folds += quad((x0 + dr * 14, wy + 11), (x0 + dr * 9, wy + 26), (x0 + dr * 6, wy + 40))
        out += path(folds, stroke=PINK, width=0.8)
    out += path(P((wx - 4, wy + wh), (wx + ww + 4, wy + wh), (wx + ww + 8, wy + wh + 5), (wx - 8, wy + wh + 5)) + "z", BLACK, INK, 1.4)
    px, py = wx + 18, wy + wh
    out += path(P((px - 6, py - 9), (px + 6, py - 9), (px + 4.5, py), (px - 4.5, py)) + "z", BLACK, INK, 1.2)
    leaves = ""
    for a, l in ((-0.6, 9), (0, 12), (0.6, 9), (-0.25, 7), (0.3, 6)):
        p0 = (px, py - 9)
        leaves += "M%s,%s" % (n(p0[0]), n(p0[1])) + quad(p0, (px + math.sin(a) * l * 0.4, py - 9 - l * 0.6), (px + math.sin(a) * l, py - 9 - math.cos(a) * l)) + " "
    out += path(leaves.strip(), stroke=GREEN, width=1.3)
    return out


def placed(markup, at, k, from_=(24, 8)):
    f = lambda x, y: (at[0] + (x - from_[0]) * k, at[1] + (y - from_[1]) * k)
    markup = re.sub(r' d="([^"]+)"', lambda m: ' d="%s"' % mapped(m.group(1), f), markup)

    def circ(m):
        x, y = f(float(m.group(1)), float(m.group(2)))
        return 'cx="%s" cy="%s" r="%s"' % (n(x), n(y), n(float(m.group(3)) * k))
    return re.sub(r'cx="(-?[\d.]+)" cy="(-?[\d.]+)" r="([\d.]+)"', circ, markup)


def clock():
    x, y, r = CLOCK
    out = circle(x, y, r, INK, 1.8)
    out += path(" ".join(P((x + math.cos(a) * (r - 6), y + math.sin(a) * (r - 6)), (x + math.cos(a) * (r - 3), y + math.sin(a) * (r - 3)))
                         for a in (k * math.pi / 6 for k in range(12))), stroke=INK, width=1)
    out += path(P((x, y), (x + r * 0.45, y + r * 0.2)), stroke=INK, width=1.8)
    hands = ""
    for k in range(12):
        a = -math.pi / 2 + k * math.pi / 6
        hands += group("hand_%d" % k, path(P((x, y), (x + math.cos(a) * (r - 7), y + math.sin(a) * (r - 7))), stroke=RED, width=1.5), hidden=k > 0)
    return out + group("hands", hands)


# ---------------------------------------------------------------- the dials
RATES = ["1/16", "1/8t", "1/8", "1/4t", "1/8.", "1/4", "1/4.", "1/2"]
NAMES = [["cycle", "suds", "soak", "rinse"], ["temp", "wobble", "load", "tumble"]]


def ptr_angle(v):
    return math.radians(-135 + v * 2.7)


def dial_face(i):
    cx, cy, r = DIAL_X[i], DIAL_Y, DIAL_R
    out = path(arc(cx, cy, r, 0.75 * math.pi, 2.25 * math.pi), stroke=DIM, width=1.5)
    for s in range(SEGMENTS):
        a0 = 0.75 * math.pi + s * 1.5 * math.pi / SEGMENTS
        out += group("seg_%d_%d" % (i, s), path(arc(cx, cy, r, a0, a0 + 1.5 * math.pi / SEGMENTS), stroke=KNOB[i], width=2, cap="butt"), hidden=True)
    out += circle(cx, cy, r - 5, KNOB[i], 1.2)
    out += group("ptr_%d" % i, path("M0,0 V-10", stroke=KNOB[i], width=1.6))
    return out


def pills(i, marks, w2):
    cx, cy = DIAL_X[i], DIAL_Y
    gap = 16 if len(marks) == 3 else 26
    out = ""
    for j, t in enumerate(marks):
        x = cx + (j - (len(marks) - 1) / 2) * gap
        px = 10 if len(marks) == 3 else 9
        out += path(rrect(x - w2, cy - 11, w2 * 2, 22, 6), stroke=DIM, width=1.2)
        out += centred(t, x, cy + 3.5, px, DIM)
    lit = ""
    for j, t in enumerate(marks):
        x = cx + (j - (len(marks) - 1) / 2) * gap
        px = 10 if len(marks) == 3 else 9
        lit += group("lit_%d_%d" % (i, j), path(rrect(x - w2, cy - 11, w2 * 2, 22, 6), KNOB[i], KNOB[i], 1.2) + centred(t, x, cy + 3.5, px, BLACK), hidden=True)
    return out + lit


def dials():
    out = ""
    for i in range(4):
        inner = group("dial_%d" % i, dial_face(i), hidden=i == 2)
        if i == 2:
            inner += group("switch_2", pills(2, ["s", "m", "l"], 7), hidden=True)
        out += group("slot_%d" % i, inner)
    cells = ""
    for i in range(4):
        for c in range(3):
            for d in ("0" if i and c == 2 else "0123456789"):
                cells += group("num_%d_%d_%s" % (i, c, d), path(allo(d, 0, VALUE_Y, VALUE_PX), KNOB[i]), hidden=True)
    cells += group("unit_ms", path(allo("ms", 0, VALUE_Y, VALUE_PX), KNOB[0]), hidden=True)
    cells += group("unit_deg", path(allo("°", 0, VALUE_Y, VALUE_PX), KNOB[0]), hidden=True)
    out += group("digits", cells)
    words = "".join(group("rate_%d" % k, centred(r, DIAL_X[0], VALUE_Y, VALUE_PX, KNOB[0]), hidden=True) for k, r in enumerate(RATES))
    words += "".join(group("load_%d" % k, centred(w, DIAL_X[2], VALUE_Y, VALUE_PX, KNOB[2]), hidden=True) for k, w in enumerate(["small", "medium", "large"]))
    out += group("words", words)
    names = ""
    for i in range(4):
        for layer in (0, 1):
            names += group("name_%d_%d" % (i, layer), centred(NAMES[layer][i], DIAL_X[i], NAME_Y, NAME_PX, DIM), hidden=layer == 1)
    names += group("spin_on", centred("spin", DIAL_X[3], NAME_Y, NAME_PX, KNOB[3]), hidden=True)
    out += group("names", names)
    return out


# ---------------------------------------------------------------- the washers
def garment(kind, colour, x, y, size, rot):
    c, s = math.cos(rot), math.sin(rot)
    f = lambda px, py: (x + (px * c - py * s) * size, y + (px * s + py * c) * size)
    if kind == "tee":
        pts = [(-0.18, -0.46), (-0.5, -0.4), (-0.78, -0.08), (-0.56, 0.06), (-0.38, -0.12), (-0.38, 0.5), (0.38, 0.5), (0.38, -0.12), (0.56, 0.06), (0.78, -0.08), (0.5, -0.4), (0.18, -0.46)]
        d = P(*[f(*p) for p in pts]) + quad(f(0.18, -0.46), f(0, -0.24), f(-0.18, -0.46)) + "z"
        detail = P(f(-0.38, -0.12), f(-0.38, -0.3)) + " " + P(f(0.38, -0.12), f(0.38, -0.3))
    else:
        d = P(f(-0.2, -0.62), f(0.2, -0.62), f(0.2, 0.22)) + quad(f(0.2, 0.22), f(0.2, 0.52), f(-0.1, 0.52))
        d += " L%s,%s" % tuple(n(v) for v in f(-0.52, 0.52)) + quad(f(-0.52, 0.52), f(-0.72, 0.52), f(-0.72, 0.36))
        d += quad(f(-0.72, 0.36), f(-0.72, 0.2), f(-0.52, 0.2)) + " L%s,%sz" % tuple(n(v) for v in f(-0.2, 0.2))
        detail = P(f(-0.2, -0.44), f(0.2, -0.44)) + " M%s,%s" % tuple(n(v) for v in f(0.2, 0.2)) + quad(f(0.2, 0.2), f(0.02, 0.24), f(0, 0.52))
    return path(d, BLACK, colour, 1.2) + path(detail, stroke=colour, width=0.85)


def level_y(cy, r, k):
    """Water level k of LEVELS (soak 0 to 100), or LEVELS for drained (spin)."""
    if k >= LEVELS:
        return cy + r * 0.85
    return cy + r - (0.15 + k / (LEVELS - 1) * 0.55) * r * 2


def water(r, k, wave):
    """Level k's water line about its own middle, at 0: higher waves for rinse. The page sets it on its level and
    tilts it about the door's middle, so its ends stay on the glass."""
    ly = level_y(0, r, k)
    half = math.sqrt(max(0, r * r - ly * ly))
    amp, humps = (1.6, 2.8, 4.2)[wave], (2, 2, 4)[wave]
    d, x0 = "M%s,0" % n(-half), -half
    for j in range(humps):
        x1 = -half + (j + 1) * 2 * half / humps
        d += quad((x0, 0), ((x0 + x1) / 2, -amp if j % 2 == 0 else amp), (x1, 0))
        x0 = x1
    return path(d, stroke=WATER, width=1)


def face(i, x, y):
    ex = 8
    eyes = [
        " ".join(arc(x + sx * ex, y - 1.5, 3, 0.35, 2.8) for sx in (-1, 1)),
        None,
        " ".join(P((x + sx * ex - sx * 2.5, y - 2.5), (x + sx * ex + sx * 1.5, y), (x + sx * ex - sx * 2.5, y + 2.5)) for sx in (-1, 1)),
        " ".join(P(*[(x + sx * ex + math.cos(a) * a * 0.28, y + math.sin(a) * a * 0.28) for a in [j * 0.8 for j in range(15)]]) for sx in (-1, 1)),
    ]
    out = ""
    for k, d in enumerate(eyes):
        inner = (circle(x - ex, y, 2, fill=INK) + circle(x + ex, y, 2, fill=INK)) if d is None else path(d, stroke=INK, width=1.4 if k != 3 else 1)
        out += group("eye_%d_%d" % (i, k), inner, hidden=k > 0)
    smile = arc(x - 1.8, y + 3, 1.8, math.pi, 0, True) + " " + arc(x + 1.8, y + 3, 1.8, math.pi, 0, False)
    out += group("mouth_%d_0" % i, path(smile.replace("M%s,%s" % (n(x), n(y + 3)), "L%s,%s" % (n(x), n(y + 3)), 1), stroke=INK, width=1.2))
    open_ = P((x - 3.5, y + 3.5), (x + 3.5, y + 3.5)) + " " + arc(x, y + 3.5, 3.5, 0, math.pi, False) + "z"
    out += group("mouth_%d_1" % i, path(open_, stroke=INK, width=1.2), hidden=True)
    out += path(" ".join(P((x + sx * 14 - 2, y + 3.5), (x + sx * 14 + 2, y + 3.5)) for sx in (-1, 1)), stroke=PINK, width=1.4)
    return group("face_%d" % i, out)


# Each load's clothes as (kind, angle from straight down, distance out in r, size in r, turn).
WASH = [
    [(0, 0, 0.42, 0.66, 0.3)],
    [(0, -0.7, 0.42, 0.62, 0), (1, 0.7, 0.42, 0.62, 2.4)],
    [(0, -0.75, 0.45, 0.56, 0), (1, 0.75, 0.45, 0.56, 2.4), (2, 2.3, 0.4, 0.52, 1.2), (3, -2.2, 0.42, 0.5, 3.6)],
]


def drum(i, r):
    """The drum's insides around (0, 0): each load's clothes, and three ribs. The page turns it about its middle."""
    out = ""
    for load, items in enumerate(WASH):
        inner = ""
        for k, a, out_r, size, turn in items:
            kind, colour = CLOTHES[(i + k * 2 + (i >> 1) + k) % 4]
            a += math.pi / 2
            inner += garment(kind, colour, math.cos(a) * r * out_r, math.sin(a) * r * out_r, r * size, turn + i)
        out += group("wash_%d_%d" % (i, load), inner, hidden=load != 0)
    ribs = " ".join(P((math.cos(a) * r, math.sin(a) * r), (math.cos(a) * (r - 3), math.sin(a) * (r - 3))) for a in (k * 2.094 for k in range(3)))
    return out + path(ribs, stroke=DIM, width=1.5)


def bubbles(i, r):
    """Up to (i + 1) * 1.1 bubbles on the water line, about the door's middle at 0; the page sets them on the water."""
    out = ""
    for b in range(round((i + 1) * 1.1)):
        bx = -r * 0.8 + ((b * 37 + i * 11) % 17) / 17 * r * 1.6
        by = -1 - ((b * 5) % 4) * 1.6
        out += group("bub_%d_%d" % (i, b), circle(bx, by, 1 + (b % 3) * 0.5, INK, 0.8), hidden=True)
    return out


def steam(i, cx, cy, r, pose):
    """Hot water: three wisps rising inside the glass, swaying one way and then the other."""
    d = []
    for j, sx in enumerate((-7, 0, 7)):
        x, y0, s = cx + sx, cy + 2 - (j % 2) * 3, (1 if (j + pose) % 2 else -1) * 2.2
        d.append("M%s,%s" % (n(x), n(y0)) + quad((x, y0), (x + s, y0 - 4), (x, y0 - 8)) + quad((x, y0 - 8), (x - s, y0 - 12), (x, y0 - 16)))
    return group("steam_%d_%d" % (i, pose), path(" ".join(d), stroke=INK, width=0.9), hidden=True)


def frost(i, cx, cy, r):
    """Cold water: frost on the rim and along the bottom of the glass."""
    d = []
    for a in (0.55, 0.95, 1.35, 1.8, 2.25, 2.65, 3.9, 4.4):
        for rr, size in ((r + 2, 1.6), (r - 2.5, 1.2)):
            x, y = cx + math.cos(a) * rr, cy + math.sin(a) * rr
            d.append(" ".join(P((x + math.cos(b) * size, y + math.sin(b) * size), (x - math.cos(b) * size, y - math.sin(b) * size)) for b in (a, a + 1.05, a + 2.1)))
    return group("frost_%d" % i, path(" ".join(d), stroke=ICE, width=0.8), hidden=True)


def washer(i):
    x, y, w, h = X0 + i * W, Y0, W, H
    out = path(P((x, y), (x + w, y), back(x + w, y), back(x, y)) + "z", BLACK, INK, 1.2)
    body = "M%s,%s H%s V%s" % (n(x), n(y), n(x + w), n(y + h - 5)) + quad((x + w, y + h - 5), (x + w, y + h), (x + w - 5, y + h))
    body += " H%s" % n(x + 5) + quad((x + 5, y + h), (x, y + h), (x, y + h - 5)) + "z"
    out += path(body, BLACK, INK, 1.4)
    out += path(P((x, y + 24), (x + w, y + 24)), stroke=INK, width=1)
    out += face(i, x + w / 2, y + 11)
    cx, cy, r = x + w / 2, y + 24 + (h - 24) / 2, DOOR_R
    out += group("rim_%d" % i, circle(cx, cy, r + 4, INK, 1.4))
    levels = "".join(group("water_%d_%d_%d" % (i, k, a), water(r, k, a), hidden=(k, a) != (2, 0)) for k in range(LEVELS + 1) for a in range(WAVES))
    out += group("waters_%d" % i, levels)
    out += group("bubs_%d" % i, bubbles(i, r))
    out += group("drum_%d" % i, drum(i, r))
    door = circle(cx, cy, r, INK, 1) + path(arc(cx, cy, r - 3, 3.5, 4.3), stroke=INK, width=1)
    door += path(rrect(cx + r + 1, cy - 5, 2.6, 10, 1.3), stroke=INK, width=1.2)
    door += steam(i, cx, cy, r, 0) + steam(i, cx, cy, r, 1) + frost(i, cx, cy, r)
    out += group("door_%d" % i, door)
    out += path(P((x + 4, y + h - 4), (x + w - 4, y + h - 4)), stroke=DIM, width=1)
    return out


# ---------------------------------------------------------------- the baskets and the jug
def folded(cx, y, w, colour, kind):
    out = path(rrect(cx - w / 2, y - 6, w, 6, 2), BLACK, colour, 1.2)
    if kind == "towel":
        d = P((cx - w / 2 + 2, y - 2), (cx + w / 2 - 2, y - 2))
    else:
        d = "M%s,%s" % (n(cx - 3), n(y - 6)) + quad((cx - 3, y - 6), (cx, y - 3), (cx + 3, y - 6))
        d += " " + P((cx - w / 2 + 5, y - 6), (cx - w / 2 + 5, y)) + " " + P((cx + w / 2 - 5, y - 6), (cx + w / 2 - 5, y))
    return out + path(d, stroke=colour, width=0.9)


def basket(cx, by, w, h, pile):
    top, bw = by - h, w * 0.86
    out = ""
    if pile:
        out += folded(cx - 1, top + 1, w * 0.84, BLUE, "towel") + folded(cx + 1, top - 5, w * 0.7, PINK, "tee")
        out += path(ellipse(cx + w * 0.2, top - 14, 4.5, 3.2), BLACK, YELLOW, 1.2) + circle(cx + w * 0.2, top - 14, 1.6, YELLOW, 0.9)
    else:
        out += folded(cx, top + 1, w * 0.8, GREEN, "towel")
    d = P((cx - w / 2, top), (cx + w / 2, top), (cx + bw / 2, by - 3)) + quad((cx + bw / 2, by - 3), (cx + bw / 2, by), (cx + bw / 2 - 3, by))
    d += " L%s,%s" % (n(cx - bw / 2 + 3), n(by)) + quad((cx - bw / 2 + 3, by), (cx - bw / 2, by), (cx - bw / 2, by - 3)) + "z"
    out += path(d, BLACK, INK, 1.3) + path(P((cx - w / 2 + 0.6, top + 4), (cx + w / 2 - 0.6, top + 4)), stroke=INK, width=1)
    slots = []
    if h > 20:
        for sx in (-1, 1):
            out += path(rrect(cx + sx * w * 0.3 - 4, top + 6.5, 8, 3.5, 1.75), stroke=INK, width=1)
        for ri in range(2):
            y0 = top + 14 + ri * ((h - 18) / 2)
            half = (w / 2 + (bw - w) / 2 * (y0 - top) / h) - 6
            for ci in range(5):
                slots.append(rrect(cx - half + ci * (half * 2 / 4) - 1.2, y0, 2.4, (h - 18) / 2 - 4, 1.2))
    else:
        for ci in range(4):
            slots.append(rrect(cx - w * 0.3 + ci * w * 0.2 - 1, top + 7, 2, h - 10, 1))
    return out + path(" ".join(slots), stroke=DIM, width=1)


def jug():
    jx, jy = X0 + W * 7 + 20, Y0 - 22
    d = "M%s,%s L%s,%s" % (n(jx), n(jy + 22), n(jx), n(jy + 8)) + quad((jx, jy + 8), (jx, jy + 4), (jx + 4, jy + 4))
    d += " L%s,%s" % (n(jx + 13), n(jy + 4)) + quad((jx + 13, jy + 4), (jx + 17, jy + 4), (jx + 17, jy + 8)) + " L%s,%sz" % (n(jx + 17), n(jy + 22))
    out = path(d, BLACK, GREEN, 1.3)
    out += '<rect fill="#000000" stroke="%s" stroke-width="1.2" x="%s" y="%s" width="6" height="4"/>\n' % (GREEN, n(jx + 2), n(jy))
    out += path(rrect(jx + 11, jy + 6.5, 3.5, 5, 1.75), stroke=GREEN, width=1)
    out += path(rrect(jx + 3, jy + 13, 11, 7, 1.5), stroke=GREEN, width=0.9)
    drop = "M%s,%s" % (n(jx + 8.5), n(jy + 14.3)) + quad((jx + 8.5, jy + 14.3), (jx + 10.6, jy + 17), (jx + 8.5, jy + 18.6)) + quad((jx + 8.5, jy + 18.6), (jx + 6.4, jy + 17), (jx + 8.5, jy + 14.3))
    return out + path(drop, stroke=BLUE, width=0.9)


def scene():
    out = group("bg", '<path fill="#000000" d="M0,0 L480,0 L480,224 L0,224z"/>\n')
    out += group("room", room() + placed(window(), WINDOW_AT, WINDOW_K)) + group("clock", clock()) + group("dials", dials())
    for i in range(MACHINES):
        out += group("washer_%d" % i, washer(i))
    out += group("baskets", basket(X0 + W * 4 + 25, Y0 - 2, 26, 16, False) + jug() + basket(452, 218, 40, 34, True))
    return out


# ---------------------------------------------------------------- the page code's numbers
def header():
    q = lambda v: str(round(v * 1024))
    r = DOOR_R
    lines = ["// Written by make_picture.py: where the page's moving parts sit, Q10 px on the page.", "#pragma once", ""]
    lines.append("enum { LA_LEVELS = %d, LA_ROCK = %d, LA_SEGMENTS = %d, LA_BUBBLES_MOST = %d, LA_WAVES = %d, LA_LOADS = %d };" % (LEVELS, ROCK, SEGMENTS, round(MACHINES * 1.1), WAVES, LOADS))
    lines.append("static const int LA_DOOR_X[%d] = {%s};" % (MACHINES, ", ".join(q(X0 + i * W + W / 2) for i in range(MACHINES))))
    lines.append("enum { LA_DOOR_Y = %s };" % q(Y0 + 24 + (H - 24) / 2))
    lines.append("// Each water level's line below the door's middle (drained last).")
    lines.append("static const int LA_LEVEL_Y[%d] = {%s};" % (LEVELS + 1, ", ".join(q(level_y(0, r, k)) for k in range(LEVELS + 1))))
    lines.append("static const unsigned char LA_BUBBLES[%d] = {%s};" % (MACHINES, ", ".join(str(round((i + 1) * 1.1)) for i in range(MACHINES))))
    lines.append("static const int LA_DIAL_X[4] = {%s};" % ", ".join(q(x) for x in DIAL_X))
    lines.append("enum { LA_DIAL_Y = %s };" % q(DIAL_Y))
    cx, cy, cr = CLOCK
    lines.append("// Where the page redraws, in whole px: each washer's front, the clock and the dials.")
    lines.append("enum { LA_ROW_X = %d, LA_ROW_W = %d, LA_FRONT_Y = %d, LA_FRONT_H = %d };" % (X0, W, Y0 + 2, H - 4))
    lines.append("enum { LA_CLOCK_X = %d, LA_CLOCK_Y = %d, LA_CLOCK_S = %d };" % (cx - cr - 3, cy - cr - 3, 2 * cr + 6))
    lines.append("enum { LA_DIALS_X = %d, LA_DIALS_Y = %d, LA_DIALS_W = %d, LA_DIALS_H = %d };" % (DIAL_X[0] - 35, DIAL_Y - DIAL_R - 6, DIAL_X[3] - DIAL_X[0] + 70, NAME_Y + 5 - (DIAL_Y - DIAL_R - 6)))
    lines.append("static const int LA_ADV[10] = {%s};" % ", ".join(q(gl.GLYPHS[d][0] * VALUE_PX / 1000) for d in "0123456789"))
    lines.append("enum { LA_ADV_MS = %s, LA_ADV_DEG = %s, LA_UNIT_GAP = %s };" % (q(allo_width("ms", VALUE_PX)), q(allo_width("°", VALUE_PX)), q(1.6)))
    ang = [ptr_angle(v) for v in range(101)]
    lines.append("static const short LA_PTR_COS[101] = {%s};" % ", ".join(str(round(math.cos(a) * 1024)) for a in ang))
    lines.append("static const short LA_PTR_SIN[101] = {%s};" % ", ".join(str(round(math.sin(a) * 1024)) for a in ang))
    turn = [k * 2 * math.pi / ROCK for k in range(ROCK)]
    lines.append("static const short LA_COS[LA_ROCK] = {%s};" % ", ".join(str(round(math.cos(a) * 1024)) for a in turn))
    lines.append("static const short LA_SIN[LA_ROCK] = {%s};" % ", ".join(str(round(math.sin(a) * 1024)) for a in turn))
    return "\n".join(lines) + "\n"


FX_OFF = ((404, 389), (6345, 3076))


def main():
    before = (scene() + '<g id="status_off" visibility="hidden">\n'
              '<rect x="0" y="0" width="480" height="220" fill="#000000" fill-opacity="0.8"/>\n').encode()
    after = b"</g>\n"
    stock = sum(length for _, length in FX_OFF)
    text = (b"op1f picture 2\nsize %d\nfrom tempo.svg 43996 eb050950\nfrom lfo_popup.svg 9429 c015753e\n"
            b"c 0 0 371\na %d\n" % (371 + len(before) + stock + len(after) + 7, len(before)) + before + b"\n"
            + b"".join(b"c 1 %d %d\n" % span for span in FX_OFF)
            + b"a %d\n" % len(after) + after + b"\nc 0 43989 7\n")
    with open("laundromat.svg.make", "wb") as f:
        f.write(text)
    with open("laundromat_shape.h", "w") as f:
        f.write(header())
    print("wrote laundromat.svg.make: %d bytes of our markup; laundromat_shape.h" % (len(before) + len(after)))


if __name__ == "__main__":
    main()
