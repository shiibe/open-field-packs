"""Writes soda.svg.make, the T1 page as an open-field Format 2 picture (tempo.svg's header and closing tag around our
own markup), soda_shape.h, the parts the page code names with the box each covers, and prototype/picture.preview.svg.
Run from this folder: python3 -I make_picture.py

A vending machine at the dead end of an alley at night, seen from low down and off to one side in three-point
perspective, every point put through one camera here: light lines on black, a neon ソーダ sign set into its top, its
cans standing against a lit panel, a lucky cat on its roof. The parts the page moves (the cat's paw, the thrown cans,
the lids that show the four values) are drawn at rest; the page shows, hides and moves them and redraws only the
rectangles that change. No transforms, no text, no opacity: the light's levels and the neon's colours are drawn as
separate parts in solid colours, and the page shows one of each."""

import colorsys
import importlib.util
import math
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("flamingo_picture", os.path.join(HERE, "..", "flamingo", "make_picture.py"))
fl = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fl)
mapped = fl.mapped
spec = importlib.util.spec_from_file_location("soda_glyphs", os.path.join(HERE, "glyphs.py"))
gl = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gl)

LN, GR, DM, PINK, GOLD, RED, WARM = "#E6E7E8", "#555759", "#A2A4A6", "#FF7AC8", "#8A6A3C", "#C0453A", (0xF4, 0xEB, 0xD0)
CANS = ["#C76F9E", "#4C7DA8", "#B0834F", "#6E9E78"]
KNOB = ["#4C7DA8", "#B0834F", "#A2A4A6", "#E52817"]
NAMES = [["flavour", "bloop", "sweet", "pop"], ["detune", "vibrato", "sub", "fizz"]]
STEPS, POOLS, PANELS, FLAPS, TOSSES, TUMBLE, BUBBLES, SEGMENTS, FANS = 9, 3, 4, 4, 4, 16, 6, 20, 8
VALUE_PX, NAME_PX = 21, 13.5
DIAL = [(376 + (i % 2) * 70, 30 + (i >> 1) * 88) for i in range(4)]


def n(v):
    s = ("%.1f" % v).rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


# ---------------------------------------------------------------- the camera
def sub(a, b): return [a[i] - b[i] for i in range(3)]
def add(a, b): return [a[i] + b[i] for i in range(3)]
def mul(a, k): return [x * k for x in a]
def dot(a, b): return sum(a[i] * b[i] for i in range(3))
def cross(a, b): return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
def norm(a): l = math.sqrt(dot(a, a)) or 1; return [x / l for x in a]


EYE, AT, F, C = [-170, 52, -370], [10, 112, -36], 288, (180, 104)
FWD = norm(sub(AT, EYE))
RIGHT = norm(cross([0, 1, 0], FWD))
UP = cross(FWD, RIGHT)


def P(p):
    d = sub(p, EYE)
    z = max(1, dot(d, FWD))
    return (C[0] + F * dot(d, RIGHT) / z, C[1] - F * dot(d, UP) / z, z)


def xy(p):
    q = P(p)
    return (q[0], q[1])


# ---------------------------------------------------------------- drawing
BOXES = []   # (name, x0, y0, x1, y1) of every named part, in the document's order
_ink = []    # the points drawn into the part being made


def ink(*pts):
    _ink.extend(pts)
    return pts


def path(d, fill="none", stroke=None, width=0):
    st = ' stroke="%s" stroke-width="%s" stroke-linecap="round" stroke-linejoin="round"' % (stroke, n(width)) if stroke else ""
    return '<path fill="%s"%s d="%s"/>\n' % (fill, st, d)


def poly(pts, close=True):
    pts = ink(*pts)
    return "M" + " L".join("%s,%s" % (n(x), n(y)) for x, y in pts) + ("z" if close else "")


def line(a, b, col, w):
    return path(poly([xy(a), xy(b)], False), stroke=col, width=w)


def poly3(ps, fill, stroke=None, width=0):
    return path(poly([xy(p) for p in ps]), fill, stroke, width)


def mapped_ink(d, f):
    def g(x, y):
        q = f(x, y)
        _ink.append(q)
        return q
    return mapped(d, g)


def group(name, inner, hidden=False, pad=1.5, opaque=None):
    """A named part; `opaque` is a rectangle it paints over completely, so a redraw inside it needs nothing beneath."""
    if _ink:
        xs, ys = [p[0] for p in _ink], [p[1] for p in _ink]
        BOXES.append((name, math.floor(min(xs) - pad), math.floor(min(ys) - pad), math.ceil(max(xs) + pad), math.ceil(max(ys) + pad), hidden, opaque or (0, 0, 0, 0)))
    _ink.clear()
    return '<g id="%s"%s>\n%s</g>\n' % (name, ' visibility="hidden"' if hidden else "", inner)


def inside(poly_pts, x, y):
    n_ = len(poly_pts)
    sign = 0
    for i in range(n_):
        (ax, ay), (bx, by) = poly_pts[i], poly_pts[(i + 1) % n_]
        c = (bx - ax) * (y - ay) - (by - ay) * (x - ax)
        if c != 0:
            if sign == 0: sign = 1 if c > 0 else -1
            elif (c > 0) != (sign > 0): return False
    return True


def inscribed(pts):
    """A rectangle (whole px) inside a convex outline: the outline's box shrunk about its middle until its corners fit."""
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    cx, cy = sum(xs) / len(xs), sum(ys) / len(ys)
    hw, hh = (max(xs) - min(xs)) / 2, (max(ys) - min(ys)) / 2
    lo, hi = 0.0, 1.0
    for _ in range(30):
        k = (lo + hi) / 2
        if all(inside(pts, cx + sx * hw * k, cy + sy * hh * k) for sx in (-1, 1) for sy in (-1, 1)): lo = k
        else: hi = k
    return (math.ceil(cx - hw * lo) + 1, math.ceil(cy - hh * lo) + 1, math.floor(cx + hw * lo) - 1, math.floor(cy + hh * lo) - 1)


def hull(ps):
    ps = sorted(set((round(x, 3), round(y, 3)) for x, y in ps))
    if len(ps) < 3:
        return ps
    def cr(o, a, b): return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lo, hi = [], []
    for p in ps:
        while len(lo) > 1 and cr(lo[-2], lo[-1], p) <= 0: lo.pop()
        lo.append(p)
    for p in reversed(ps):
        while len(hi) > 1 and cr(hi[-2], hi[-1], p) <= 0: hi.pop()
        hi.append(p)
    return lo[:-1] + hi[:-1]


def hull_path(pts3, fill, stroke, width):
    return path(poly(hull([xy(p) for p in pts3])), fill, stroke, width)


def ellipsoid(c, r, W=lambda p: p, nn=10, m=18):
    return [W([c[0] + r[0] * math.sin(i / nn * math.pi) * math.cos(j / m * 2 * math.pi), c[1] + r[1] * math.cos(i / nn * math.pi),
               c[2] + r[2] * math.sin(i / nn * math.pi) * math.sin(j / m * 2 * math.pi)]) for i in range(nn + 1) for j in range(m)]


def capsule(a, b, r, W):
    return ellipsoid(a, [r, r, r], W, 6, 12) + ellipsoid(b, [r, r, r], W, 6, 12)


def rounded_box(x0, x1, y0, y1, z0, z1, R):
    out = []
    for x in (x0 + R, x1 - R):
        for y in (y0 + R, y1 - R):
            for z in (z0 + R, z1 - R):
                out += ellipsoid([x, y, z], [R, R, R], nn=6, m=12)
    return out


def mix(hexc, k, base=(0, 0, 0)):
    c = hexc if isinstance(hexc, tuple) else tuple(int(hexc[i:i + 2], 16) for i in (1, 3, 5))
    return "#%02X%02X%02X" % tuple(round(base[i] + (c[i] - base[i]) * k) for i in range(3))


def neon_of(fl_):
    k = fl_ / 50
    h0, l0, h1, l1 = (324, 74, 206, 68) if k < 1 else (206, 68, 35, 64)
    t = k if k < 1 else k - 1
    r, g, b = colorsys.hls_to_rgb((h0 + (h1 - h0) * t) / 360, (l0 + (l1 - l0) * t) / 100, 1)
    return "#%02X%02X%02X" % (round(r * 255), round(g * 255), round(b * 255))


NEON = [neon_of(s * 100 / (STEPS - 1)) for s in range(STEPS)]

# ---------------------------------------------------------------- the machine
MW, MH, MD, MX, MZ, WR = 170, 196, 72, -85, -72, 117


def FP(u, v, d=0):
    return [MX + u, MH - v, MZ + d]


def frect(u, v, w, h, fill, stroke=None, width=0, d=0):
    return poly3([FP(u, v, d), FP(u + w, v, d), FP(u + w, v + h, d), FP(u, v + h, d)], fill, stroke, width)


def fpath(d, f):
    return mapped_ink(d, lambda x, y: xy(f(x, y)))


KANA = ["M2.5,3.5 L5,8.5 M13.5,2 C12.8,9 8.5,14 2,15.5", "M1,8.5 L15,8.5",
        "M6.5,1 C5.5,4.5 3.5,7.5 1,9.5 M5.5,3.5 L13,3.5 C12,9.5 8,13.8 2.5,15.8 M4.8,7.5 L11,10.8 M13.4,0 L14.6,2.6 M15.8,-0.4 L17,2.2"]


def kana():
    ks, kx = 1.5, MW / 2 - (3 * 18 - 2) * 1.5 / 2
    return " ".join(fpath(d, lambda x, y, i=i: FP(kx + (i * 18 + x) * ks, 12 + y * ks)) for i, d in enumerate(KANA))


# A can as a solid, as the prototype draws it: the hull of its rings, the label band and seams on the near side, the
# lid or the foot where it faces us.
CR, CH = 8, 15


def can3d(p, ax, col, sw=1.4, N=24):
    ax = norm(ax)
    n1 = cross(ax, [0, 1, 0])
    if math.sqrt(dot(n1, n1)) < 0.2:
        n1 = cross(ax, [1, 0, 0])
    n1 = norm(n1)
    n2 = cross(ax, n1)
    def ring(t, r): return [add(add(p, mul(ax, t)), add(mul(n1, math.cos(k / N * 2 * math.pi) * r), mul(n2, math.sin(k / N * 2 * math.pi) * r))) for k in range(N)]
    to_eye = norm(sub(EYE, p))
    def facing(k): return dot(add(mul(n1, math.cos(k / N * 2 * math.pi)), mul(n2, math.sin(k / N * 2 * math.pi))), to_eye) > 0
    def near(pts):
        st = next((k for k in range(N) if facing(k) and not facing((k - 1) % N)), 0)
        out = []
        for j in range(N):
            k = (st + j) % N
            if not facing(k): break
            out.append(pts[k])
        return out
    lid, sh, ft, base = ring(CH, CR * 0.8), ring(CH - 3.2, CR), ring(-CH + 1.6, CR), ring(-CH, CR * 0.88)
    o = path(poly(hull([xy(q) for q in lid + sh + ft + base])), "#000000", LN, sw)
    b1, b2 = near(ring(5, CR)), near(ring(-5, CR))
    if len(b1) > 1:
        o += path(poly([xy(q) for q in b1 + b2[::-1]]), col)
    for t, r in ((5, CR), (-5, CR), (CH - 3.2, CR), (-CH + 1.6, CR)):
        arc = near(ring(t, r))
        if len(arc) > 1:
            o += path(poly([xy(q) for q in arc], False), stroke=LN, width=sw * (0.55 if abs(t) == 5 else 0.7))
    side = dot(ax, to_eye)
    if side > 0.02:
        o += path(poly([xy(q) for q in lid]), "#000000", LN, sw * 0.8) + path(poly([xy(q) for q in ring(CH, CR * 0.55)]), stroke=DM, width=sw * 0.5)
    elif side < -0.02:
        o += path(poly([xy(q) for q in base]), "#000000", LN, sw * 0.8) + path(poly([xy(q) for q in ring(-CH, CR * 0.5)]), stroke=GR, width=sw * 0.5)
    return o


# ---------------------------------------------------------------- the cat
FACE = {
    "eyes": "M-11,-40 C-9.6,-43 -5.4,-43 -4,-40 M4,-40 C5.4,-43 9.6,-43 11,-40",
    "nose": "M-1.7,-36.4 L1.7,-36.4 C1.7,-35.3 0.7,-34.5 0,-34.5 C-0.7,-34.5 -1.7,-35.3 -1.7,-36.4z",
    "mouth": "M-4,-33.2 C-3,-31.2 -0.6,-31.6 0,-33.6 C0.6,-31.6 3,-31.2 4,-33.2",
    "whiskers": "M-15.4,-37 L-11,-36.2 M-15.4,-33.2 L-11,-34 M15.4,-37 L11,-36.2 M15.4,-33.2 L11,-34",
}
CK, CS, YAW = [MX + MW - 32, MZ + 18], 0.92, 0.35


def W(p):
    c, s = math.cos(YAW), math.sin(YAW)
    return [CK[0] + (p[0] * c + p[2] * s) * CS, MH + p[1] * CS, CK[1] + (-p[0] * s + p[2] * c) * CS]


HEAD, HR = [0, 38, 0], [17, 14, 13]
PIVOT = [11, 25, -5]


def cat_body():
    def on_head(fx, fy):
        nz = 1 - (fx / HR[0]) ** 2 - (fy / HR[1]) ** 2
        return xy(W([fx, HEAD[1] + fy, -HR[2] * math.sqrt(max(0, nz)) - 0.3]))
    def face(d): return mapped_ink(d, lambda x, y: on_head(x, -y - 38))
    def ear(s):
        out = []
        for i in range(6):
            t = i / 5
            c, r = [s * (8.8 + 2.6 * t), 47.5 + 12.5 * t, -1 + t], 5.2 * (1 - t) + 0.9
            out += [W([c[0] + math.cos(k / 12 * 2 * math.pi) * r, c[1], c[2] + math.sin(k / 12 * 2 * math.pi) * r * 0.55]) for k in range(12)]
        return out
    parts = [poly(hull([xy(q) for q in pts])) for pts in
             [ellipsoid([0, 14, 0], [14.5, 14.5, 12.5], W), ellipsoid(HEAD, HR, W), ear(-1), ear(1)] + [ellipsoid([7.6 * s, 2.8, -8.6], [5.2, 3.2, 4.8], W, 6, 12) for s in (-1, 1)]]
    o = "".join(path(d, stroke=LN, width=3.4) for d in parts) + "".join(path(parts[i], "#000000") for i in (0, 4, 5, 2, 3))
    col = []
    for k in range(49):
        la = k / 48 * 2 * math.pi
        q = W([math.cos(la) * 12.8, 22, math.sin(la) * 11.2])
        if dot(sub(q, W([0, 22, 0])), sub(EYE, q)) > 0:
            col.append(xy(q))
    o += path(parts[1], "#000000")
    if len(col) > 1:
        o += path(poly(col, False), stroke=LN, width=5) + path(poly(col, False), stroke=RED, width=2.8)
    for s in (-1, 1):
        o += path(poly([xy(W(q)) for q in ([s * 6.6, 50.6, -4.6], [s * 11.2, 51.2, -4.6], [s * 10.6, 57.4, -3.4])]), PINK)
    chin = [xy(W([-HR[0] * 0.82 * math.cos(math.pi * (0.12 + 0.76 * k / 14)), HEAD[1] - HR[1] * 0.58, -HR[2] * 0.82 * math.sin(math.pi * (0.12 + 0.76 * k / 14))])) for k in range(15)]
    o += path(poly(chin, False), stroke=LN, width=1.4)
    for s in (-1, 1):
        for dx in (-1.7, 1.7):
            o += line(W([7.6 * s + dx, 1.4, -13.2]), W([7.6 * s + dx, 3.8, -12.8]), LN, 1.1)
    o += path(poly(hull([xy(q) for q in capsule([-12.5, 21, -6], [-6, 10, -11.6], 3.8, W)])), "#000000", LN, 1.6)
    o += path(poly(hull([xy(q) for q in ellipsoid([0, 18.6, -12], [2.5, 2.5, 2.1], W, 6, 12)])), GOLD, LN, 1) + line(W([0, 18.2, -14.2]), W([0, 16.6, -14]), "#000000", 0.9)
    o += path(face(FACE["eyes"]), stroke=LN, width=1.6) + path(face(FACE["nose"]), PINK) + path(face(FACE["mouth"]), stroke=LN, width=1.3) + path(face(FACE["whiskers"]), stroke=LN, width=1.1)
    return o


def cat_paw():
    parts = [poly(hull([xy(q) for q in capsule([11.5, 25, -5], [15.5, 37, -7], 4.2, W)])), poly(hull([xy(q) for q in ellipsoid([16, 41, -7], [6, 6, 5], W, 7, 14)]))]
    o = "".join(path(d, stroke=LN, width=3.2) for d in parts) + "".join(path(d, "#000000") for d in parts)
    for dx in (-2, 0, 2):
        o += line(W([16 + dx, 40.2, -11.6]), W([16 + dx, 42.6, -11.6]), LN, 1.1)
    pad = [xy(W(q)) for q in ([12.8, 39.2, -11.2], [14.4, 36.6, -11.6], [17.6, 36.6, -11.6], [19.2, 39.2, -11.2])]
    ink(*pad)
    o += path("M%s,%s C%s,%s %s,%s %s,%s" % tuple(n(v) for p in pad for v in p), stroke=PINK, width=1.2)
    return o


# ---------------------------------------------------------------- the alley
XL, XR, ZN = -260, 320, -260


def gpoly(ps, close=False):
    return poly([xy([x, 0, z]) for x, z in ps], close)


CRACKS = [[(-200, -90), (-176, -140), (-186, -190), (-150, -240), (-160, -290)], [(30, -300), (70, -262), (62, -226), (104, -196), (96, -160)],
          [(230, -60), (244, -110), (232, -150), (250, -200)], [(-90, -300), (-64, -276), (-72, -246)], [(-40, -110), (-14, -132), (-22, -160)]]


def disc(cx, cz, r, k=28):
    return [(cx + math.cos(i / k * 2 * math.pi) * r, cz + math.sin(i / k * 2 * math.pi) * r) for i in range(k)]


def ground_lines(g, d):
    out = [("gutter", lambda: path(gpoly([(XL, -18), (XR, -18)]), stroke=g, width=1.2)),
           ("grate", lambda: "".join(path(gpoly([(x, -3), (x, -15)]), stroke=g, width=1.2) for x in range(150, 197, 7)) + path(gpoly([(146, -2), (200, -2), (200, -16), (146, -16)], True), stroke=d, width=1.2))]
    for k, c in enumerate(CRACKS):
        out.append(("crack_%d" % k, lambda c=c: path(gpoly(c), stroke=g, width=1.3)))
    def manhole():
        o = path(gpoly(disc(150, -250, 26), True), stroke=d, width=1.4) + path(gpoly(disc(150, -250, 21), True), stroke=g, width=1.1)
        for dz in (-12, -6, 0, 6, 12):
            hw = math.sqrt(21 * 21 - dz * dz) - 3
            o += path(gpoly([(150 - hw, -250 + dz), (150 + hw, -250 + dz)]), stroke=g, width=1.1)
        return o
    out.append(("manhole", manhole))
    return out


def pool_oval(k):
    return [(math.cos(i / 36 * 2 * math.pi) * 200 * k, min(MZ + 2, -150 + math.sin(i / 36 * 2 * math.pi) * 150 * k)) for i in range(36)]


def clip_to(segs_pts, region):
    """Polylines on the ground (x, z) cut to a convex region, by Cyrus-Beck."""
    out = []
    reg = region if sum((region[i][0] * region[(i + 1) % len(region)][1] - region[(i + 1) % len(region)][0] * region[i][1]) for i in range(len(region))) > 0 else region[::-1]
    for pts in segs_pts:
        for a, b in zip(pts, pts[1:]):
            t0, t1, ok = 0.0, 1.0, True
            for i in range(len(reg)):
                p, q = reg[i], reg[(i + 1) % len(reg)]
                nx, nz = -(q[1] - p[1]), q[0] - p[0]
                num = nx * (a[0] - p[0]) + nz * (a[1] - p[1])
                den = nx * (b[0] - a[0]) + nz * (b[1] - a[1])
                if abs(den) < 1e-9:
                    if num < 0: ok = False; break
                    continue
                t = -num / den
                if den > 0: t0 = max(t0, t)
                else: t1 = min(t1, t)
                if t0 > t1: ok = False; break
            if ok:
                out.append([(a[0] + (b[0] - a[0]) * t0, a[1] + (b[1] - a[1]) * t0), (a[0] + (b[0] - a[0]) * t1, a[1] + (b[1] - a[1]) * t1)])
    return out


def lit_lines(col, region):
    lines = [[(XL, -18), (XR, -18)]] + CRACKS + [disc(150, -250, 26) + [disc(150, -250, 26)[0]]]
    return "".join(path(gpoly(s), stroke=col, width=1.3) for s in clip_to(lines, region))


def box3(x0, x1, y0, y1, z0, z1, R, sw=1.5):
    return path(poly(hull([xy(q) for q in rounded_box(x0, x1, y0, y1, z0, z1, R)])), "#000000", LN, sw)


def ring3(cx, cy, z, r, k=24):
    return poly([xy([cx + math.cos(i / k * 2 * math.pi) * r, cy + math.sin(i / k * 2 * math.pi) * r, z]) for i in range(k)])


def alley_back():
    """The wall and what is on it, as small pieces (a redraw names only those under it): (name, draw) in order."""
    out = [("wall", lambda: line([XL, 0, 0], [XR, 0, 0], LN, 1.4) + line([XR, 0, 0], [XR, 900, 0], LN, 1.4) + line([XR, 0, 0], [XR, 0, ZN], LN, 1.4))]
    for b_, (x0, y0, rows, cols) in enumerate(((-230, 210, 3, 2), (120, 60, 3, 2), (-200, 40, 3, 2), (90, 170, 2, 2))):
        out.append(("bricks_%d" % b_, lambda x0=x0, y0=y0, rows=rows, cols=cols: "".join(
            line([x0 + k * 30 + (r % 2) * 15, y0 + r * 14, 0], [x0 + k * 30 + (r % 2) * 15 + 22, y0 + r * 14, 0], GR, 1.3) for r in range(rows) for k in range(cols))))
    for c_, (y0, sag, z) in enumerate(((262, 26, -110), (246, 18, -60))):
        out.append(("cable_%d" % c_, lambda y0=y0, sag=sag, z=z: path(poly([xy([-300 + t / 20 * 620, y0 - math.sin(t / 20 * math.pi) * sag, z + t / 20 * 40]) for t in range(21)], False), stroke=DM, width=1.3)))
    out.append(("pipe", lambda: line([-118, 0, -3], [-118, 900, -3], DM, 2.4) + line([-124, 60, -1], [-112, 60, -1], DM, 1.2) + line([-124, 170, -1], [-112, 170, -1], DM, 1.2)))
    def ac():
        o = box3(-196, -131, 78, 124, -32, 0, 4) + path(ring3(-175, 101, -32.4, 16), stroke=LN, width=1.3) + path(ring3(-175, 101, -32.4, 4), stroke=DM, width=1)
        for x in range(-153, -136, 4):
            o += line([x, 86, -32.4], [x, 116, -32.4], GR, 1)
        return o + path(poly([xy(q) for q in ([-139, 78, -10], [-139, 56, -10], [-104, 50, -10], [-104, 0, -10])], False), stroke=DM, width=1.8)
    out.append(("aircon", ac))
    # The fan's blades a quarter turn in FANS drawings (the four blades look the same a quarter turn on): sub spins them.
    def blades(f):
        o = ""
        for k in range(4):
            a = k * math.pi / 2 + 0.4 + f / FANS * math.pi / 2
            o += line([-175 + math.cos(a) * 4, 101 + math.sin(a) * 4, -32.4], [-175 + math.cos(a) * 14, 101 + math.sin(a) * 14, -32.4], DM, 1)
        return o
    out += [("fan_%d" % f, lambda f=f: blades(f)) for f in range(FANS)]
    return out


def props():
    def crates():
        o = ""
        for y0, dz in ((0, 0), (24, 3)):
            o += box3(-160, -112, y0, y0 + 23, -78 + dz, -30 + dz, 2.5, 1.4)
            for yy in (y0 + 8, y0 + 15):
                o += line([-154, yy, -78.4 + dz], [-118, yy, -78.4 + dz], GR, 1.2)
            o += line([-145, y0 + 19, -78.4 + dz], [-127, y0 + 19, -78.4 + dz], DM, 2)
        return o
    def bin_():
        o = box3(100, 142, 0, 64, -50, -8, 5) + poly3([[104, 20, -50.4], [138, 20, -50.4], [138, 30, -50.4], [104, 30, -50.4]], "none", DM, 1.2)
        return o + "".join(path(ring3(cx, 48, -50.4, 6.5), "#000000", LN, 1.3) for cx in (111, 131))
    return [("crates", crates), ("bin", bin_)]


# ---------------------------------------------------------------- the lids
def arc(cx, cy, r, a0, a1):
    segs = max(1, int(math.ceil(abs(a1 - a0) / (math.pi / 2) - 1e-9)))
    step, k = (a1 - a0) / segs, 4 / 3 * math.tan((a1 - a0) / segs / 4)
    out, a = "M%s,%s" % (n(cx + r * math.cos(a0)), n(cy + r * math.sin(a0))), a0
    ink((cx + r * math.cos(a0), cy + r * math.sin(a0)))
    for _ in range(segs):
        b = a + step
        pts = [(cx + r * (math.cos(a) - k * math.sin(a)), cy + r * (math.sin(a) + k * math.cos(a))), (cx + r * (math.cos(b) + k * math.sin(b)), cy + r * (math.sin(b) - k * math.cos(b))), (cx + r * math.cos(b), cy + r * math.sin(b))]
        ink(*pts)
        out += " C" + " ".join("%s,%s" % (n(x), n(y)) for x, y in pts)
        a = b
    return out


def circle(cx, cy, r):
    return arc(cx, cy, r, 0, math.pi) + arc(cx, cy, r, math.pi, 2 * math.pi)[len("M%s,%s" % (n(cx - r), n(cy))):] + "z"


A0, SWEEP = math.pi * 0.75, math.pi * 1.5


def lid(i):
    cx, cy = DIAL[i]
    return (path(circle(cx, cy, 19.4), "#000000", LN, 1.6) + path(arc(cx, cy, 17, A0, A0 + SWEEP), stroke=GR, width=3.4)
            + path(circle(cx, cy, 12.6), stroke=DM, width=1.2))


def tab(i):
    cx, cy = DIAL[i]
    T = lambda x, y: (cx + x, cy + y)
    pts = [T(-3.4, -4), T(6.4, -4), T(11, -4), T(11, 4), T(6.4, 4), T(-3.4, 4), T(-6, 4), T(-6, -4), T(-3.4, -4)]
    ink(*pts)
    d = "M%s,%s L%s,%s C%s,%s %s,%s %s,%s L%s,%s C%s,%s %s,%s %s,%sz" % tuple(n(v) for p in pts for v in p)
    hole = [T(2.4, -1.7), T(6.4, -1.7), T(8.2, -1.7), T(8.2, 1.7), T(6.4, 1.7), T(2.4, 1.7)]
    dh = "M%s,%s L%s,%s C%s,%s %s,%s %s,%s L%s,%sz" % tuple(n(v) for p in hole for v in p)
    return path(arc(cx, cy, 8.6, math.pi - 0.9, math.pi + 0.9), stroke=GR, width=1.1) + path(d, KNOB[i], LN, 1.3) + path(dh, "#000000", LN, 0.9)


def seg(i, j):
    cx, cy = DIAL[i]
    a = A0 + SWEEP * j / SEGMENTS
    return path(arc(cx, cy, 17, a, A0 + SWEEP * (j + 1) / SEGMENTS), stroke=KNOB[i], width=3.4)


def allo(text, x, baseline, px):
    k, at, d = px / 1000, x, ""
    for c in text:
        adv, g = gl.GLYPHS[c]
        if g:
            d += " " + mapped_ink(g, lambda gx, gy, at=at: (at + gx * k, baseline + gy * k))
        at += adv * k
    return d.strip()


def allo_width(text, px):
    return sum(gl.GLYPHS[c][0] for c in text) * px / 1000


# ---------------------------------------------------------------- the picture
WINBACK = (0, 0, 0, 0)
TOSS_AT = [0, CR, -150]
TOSS_AXIS = norm(cross([0, 1, 0], norm([EYE[0] - TOSS_AT[0], 0, EYE[2] - TOSS_AT[2]])))
def tumbled(f):
    """The thrown can's length at step f of a tumble end over end: 0 lying on its side as it rolls, a quarter turn on end."""
    th = f / TUMBLE * 2 * math.pi
    return norm(add(mul(TOSS_AXIS, math.cos(th)), mul([0, 1, 0], math.sin(th))))


SHELF = [(MX + 23 + c * 26, MH - (92 + r * 44) + CH, MZ + 22) for r in range(2) for c in range(4)]


def markup():
    _ink.extend([(0, 0), (480, 224)])
    o = group("bg", path("M0,0 L480,0 L480,224 L0,224z", "#000000"), pad=0, opaque=(0, 0, 480, 224))
    for name, draw in alley_back() + ground_lines(GR, DM):
        o += group(name, draw(), hidden=name.startswith("fan_") and name != "fan_0")
    lamp = [0.54 + k * 0.185 for k in range(POOLS)]
    ring = lambda k, i: tuple(round(WARM[c] * (1 - (1 - 0.075 * lamp[k]) ** (i + 1))) for c in range(3))
    lit = lambda k: mix(LN, 0.35 + 0.35 * lamp[k], (0x55, 0x57, 0x59))
    for k in range(POOLS):
        a = 0.12 * lamp[k] / lamp[-1]
        for s in range(STEPS):
            body = "".join(path(gpoly(pool_oval(1 - i * 0.28), True), mix(NEON[s], a, ring(k, i))) for i in range(3))
            o += group("pool_%d" % (k * STEPS + s), body, hidden=(k, s) != (1, 2), opaque=inscribed([xy([x, 0, z]) for x, z in pool_oval(1)]))
    for k in range(POOLS):
        o += group("shine_%d" % k, lit_lines(lit(k), pool_oval(1)), hidden=k != 1)
    for name, draw in props():
        o += group(name, draw())
    o += group("cat", cat_body())
    o += group("paw", cat_paw())
    feet = "".join(box3(MX + u, MX + u + 16, 0, 10, z, z + 16, 3.5, 1.4) for z in (-22, MZ + 6) for u in (8, MW - 24))
    rb = 8
    body = path(poly(hull([xy(q) for q in rounded_box(MX, MX + MW, 6, MH, MZ, 0, rb)])), "#000000")
    o += group("machine", feet + body, opaque=inscribed(hull([xy(q) for q in rounded_box(MX, MX + MW, 6, MH, MZ, 0, rb)])))
    # A black backing behind the window, square to the page: the frame drawn over it hides all of it but the opening,
    # and a redraw of the shelves inside it needs nothing beneath.
    win = [xy(FP(7, 48)), xy(FP(WR, 48)), xy(FP(WR, 138)), xy(FP(7, 138))]
    outer = [xy(FP(0, 30)), xy(FP(WR + 14, 30)), xy(FP(WR + 14, 154)), xy(FP(0, 154))]
    wx0, wy0 = math.floor(min(p[0] for p in win)), math.floor(min(p[1] for p in win))
    wx1, wy1 = math.ceil(max(p[0] for p in win)), math.ceil(max(p[1] for p in win))
    assert all(inside(outer, x, y) for x in (wx0, wx1) for y in (wy0, wy1)), "the frame must hide the backing's corners"
    global WINBACK
    WINBACK = (wx0, wy0, wx1, wy1)
    ink((wx0, wy0), (wx1, wy1))
    o += group("winback", path("M%d,%d L%d,%d L%d,%d L%d,%dz" % (wx0, wy0, wx1, wy0, wx1, wy1, wx0, wy1), "#000000"), pad=0, opaque=WINBACK)
    for j in range(PANELS):
        Lj = (0.5, 0.7, 0.9, 1.2)[j]
        o += group("panel_%d" % j, frect(7, 48, WR - 7, 90, mix(WARM, min(1, 0.26 + 0.4 * Lj))), hidden=j != 1, opaque=inscribed([xy(FP(7, 48)), xy(FP(WR, 48)), xy(FP(WR, 138)), xy(FP(7, 138))]))
    o += group("shelves", "".join(line(FP(7, sv, 22), FP(WR, sv, 22), DM, 1.4) for sv in (92, 136)))
    for k, p in enumerate(SHELF):
        o += group("shelf_%d" % k, can3d(list(p), [0, 1, 0], CANS[(k + k // 4) % 4], N=12))
    mask = poly3([FP(0, 30), FP(7, 30), FP(7, 154), FP(0, 154)], "#000000") + poly3([[MX, MH - 30, MZ], [MX, MH - 30, 0], [MX, MH - 154, 0], [MX, MH - 154, MZ]], "#000000")
    mask += frect(7, 30, WR - 7, 18, "#000000") + frect(7, 138, WR - 7, 16, "#000000") + frect(WR, 30, 14, 124, "#000000")
    o += group("cover", mask)
    outline = path(poly(hull([xy(q) for q in rounded_box(MX, MX + MW, 6, MH, MZ, 0, rb)])), stroke=LN, width=2)
    outline += path(poly([xy(q) for q in ([MX + rb, 6 + rb, MZ], [MX + rb, MH - rb, MZ], [MX + MW - rb, MH - rb, MZ])], False), stroke=GR, width=1.1)
    outline += path(poly([xy(q) for q in ([MX, 6 + rb, MZ + rb], [MX, MH - rb, MZ + rb], [MX, MH - rb, -rb])], False), stroke=GR, width=1.1)
    o += group("outline", outline)
    o += group("winframe", frect(7, 48, WR - 7, 90, "none", LN, 1.6) + line(FP(10, 52, 6), FP(WR - 3, 52, 6), "#FFFFFF", 2.6))
    o += group("signframe", frect(7, 7, MW - 14, 34, "none", LN, 1.6))
    o += group("buttons", "".join(frect(16 + c * 26, 144, 16, 7, "none", DM, 1.4) for c in range(4)))
    pu, pw = WR + 6, MW - 7 - WR - 6
    outline = frect(pu, 48, pw, 90, "none", DM, 1.4) + frect(pu + 3, 52, pw - 6, 13, "#0E1410", LN, 1.2)
    outline += frect(pu + 7, 72, pw - 14, 20, "#000000", LN, 1.4) + line(FP(pu + pw / 2, 76, -0.3), FP(pu + pw / 2, 88, -0.3), LN, 2)
    outline += path(fpath("M-4,0 C-4,-5.3 4,-5.3 4,0 C4,5.3 -4,5.3 -4,0z", lambda x, y: FP(pu + pw / 2 + x, 102 + y, -0.3)), "#000000", DM, 1.3)
    outline += line(FP(pu + pw / 2 - 2.4, 102, -0.4), FP(pu + pw / 2 + 2.4, 102, -0.4), LN, 1.4)
    outline += frect(pu + 3, 113, pw - 6, 10, "#000000", DM, 1.2) + line(FP(pu + 6, 118, -0.3), FP(pu + pw - 6, 118, -0.3), LN, 1.6)
    o += group("pay", outline)
    bu, bv, bw, bh = 9, 157, WR - 9, 25
    outline = frect(pu + 2, bv, pw - 4, bh, "#000000", DM, 1.4) + frect(pu + 6, bv + 9, pw - 12, bh - 13, "none", GR, 1.1)
    outline += frect(bu, bv, bw, bh, "#000000", LN, 1.6)
    o += group("drawer", outline)
    YEN = ["101", "101", "010", "111", "010"]
    glyph = {"3": ["111", "001", "111", "001", "111"], "0": ["111", "101", "101", "101", "111"], "Y": YEN}
    cx0 = pu + 3 + (pw - 6 - 4 * 6 + 1.5) / 2
    for s in range(STEPS):
        d = []
        for i, ch in enumerate("Y300"):
            for j, row in enumerate(glyph[ch]):
                for x, bit in enumerate(row):
                    if bit == "1":
                        u, v = cx0 + i * 6 + x * 1.5, 54.4 + j * 1.7
                        d.append(poly([xy(FP(u, v, -0.2)), xy(FP(u + 1.5, v, -0.2)), xy(FP(u + 1.5, v + 1.7, -0.2)), xy(FP(u, v + 1.7, -0.2))]))
        o += group("price_%d" % s, path(" ".join(d), NEON[s]), hidden=s != 2)
    for c in range(4):
        o += group("lit_%d" % c, frect(16 + c * 26, 144, 16, 7, PINK, PINK, 1.4), hidden=True)
    for f in range(FLAPS):
        op = math.sin(f / (FLAPS - 1) * math.pi / 2)
        o += group("flap_%d" % f, poly3([FP(bu + 2, bv + 2), FP(bu + bw - 2, bv + 2), FP(bu + bw - 2, bv + 2 + (bh - 4) * (1 - op), -op * 16), FP(bu + 2, bv + 2 + (bh - 4) * (1 - op), -op * 16)], "#000000", DM, 1.4), hidden=f != 0)
    for s in range(STEPS):
        t = NEON[s]
        k = kana()
        o += group("glow_%d" % s, path(k, stroke=mix(t, 0.32), width=5.4), hidden=s != 2)
    for s in range(STEPS):
        t = NEON[s]
        k = kana()
        o += group("neon_%d" % s, path(k, stroke=t, width=2), hidden=s != 2)
    for i in range(TOSSES):
        for f in range(TUMBLE):
            o += group("toss_%d_%d" % (i, f), can3d(TOSS_AT, tumbled(f), CANS[i], 1.5), hidden=True, pad=4)
    for b in range(BUBBLES):
        _ink.extend([(240 - 2.4, 112 - 2.4), (240 + 2.4, 112 + 2.4)])
        o += group("bub_%d" % b, '<circle cx="240" cy="112" r="1.8" fill="none" stroke="%s" stroke-width="1.1"/>\n' % LN, hidden=True)
    for i in range(4):
        o += group("lid_%d" % i, lid(i), opaque=(DIAL[i][0] - 12, DIAL[i][1] - 12, DIAL[i][0] + 12, DIAL[i][1] + 12))
        for j in range(SEGMENTS):
            o += group("seg_%d_%d" % (i, j), seg(i, j), hidden=True)
        o += group("tab_%d" % i, tab(i), pad=3)
        cx, cy = DIAL[i]
        _ink.extend([(cx - 2.6, cy - 2.6), (cx + 2.6, cy + 2.6)])
        o += group("rivet_%d" % i, '<circle cx="%s" cy="%s" r="2" fill="%s"/>\n' % (n(cx), n(cy), LN))
        for c in range(2):
            for d in "0123456789":
                o += group("num_%d_%d_%s" % (i, c, d), path(allo(d, 0, cy + 44, VALUE_PX), KNOB[i]), hidden=True)
        o += group("num_%d_100" % i, path(allo("100", cx - allo_width("100", VALUE_PX) / 2, cy + 44, VALUE_PX), KNOB[i]), hidden=True)
        for layer in (0, 1):
            w = allo_width(NAMES[layer][i], NAME_PX)
            o += group("name_%d_%d" % (i, layer), path(allo(NAMES[layer][i], cx - w / 2, cy + 60, NAME_PX), DM), hidden=layer == 1)
    # Beside flavour's number, the shape nearest its blend: a square, a saw or a bell.
    cx, cy = DIAL[0]
    x0, y0 = cx - 38, cy + 31
    for k, d in enumerate(("M0,8 V0 H6 V8 H12 V0", "M0,8 L6,0 V8 L12,0 V8", "M0,8 C3,8 3.5,0 6,0 C8.5,0 9,8 12,8")):
        _ink.extend([(x0 - 1, y0 - 1), (x0 + 13, y0 + 9)])
        d = re.sub(r"(-?[\d.]+),(-?[\d.]+)", lambda m: "%s,%s" % (n(x0 + float(m.group(1))), n(y0 + float(m.group(2)))), d)
        d = re.sub(r"([HV])(-?[\d.]+)", lambda m: m.group(1) + n((x0 if m.group(1) == "H" else y0) + float(m.group(2))), d)
        o += group("name_wave_%d" % k, path(d, stroke=KNOB[0], width=1.4), hidden=k != 0)
    return o


def header():
    q = lambda v: str(round(v * 1024))
    lines = ["// Written by make_picture.py: the page's parts in the document's order with the box each covers at rest (whole px),",
             "// and the numbers the page code needs. Q10 is a 1024th of a px.", "#pragma once", ""]
    lines.append("enum { SD_STEPS = %d, SD_POOLS = %d, SD_PANELS = %d, SD_FLAPS = %d, SD_TOSSES = %d, SD_TUMBLE = %d, SD_BUBBLES = %d, SD_SEGMENTS = %d, SD_FANS = %d, SD_PARTS = %d };"
                 % (STEPS, POOLS, PANELS, FLAPS, TOSSES, TUMBLE, BUBBLES, SEGMENTS, FANS, len(BOXES)))
    lines.append("struct SdPart { const char* name; short x0, y0, x1, y1, hidden, ox0, oy0, ox1, oy1; };")
    lines.append("static const SdPart SD_PART[SD_PARTS] = {")
    for name, x0, y0, x1, y1, hid, op in BOXES:
        lines.append('    {"%s", %d, %d, %d, %d, %d, %d, %d, %d, %d},' % ((name, max(-32000, x0), max(-32000, y0), min(32000, x1), min(32000, y1), 1 if hid else 0) + tuple(op)))
    lines.append("};")
    s16 = lambda v: str(round(v * 16384))
    lines.append("// the camera: eye (Q4 cm), right, up and forward (Q14), focal length and centre (px)")
    lines.append("static const int SD_EYE[3] = {%s};" % ", ".join(str(round(v * 16)) for v in EYE))
    lines.append("static const int SD_CAM[9] = {%s};" % ", ".join(s16(v) for v in RIGHT + UP + FWD))
    lines.append("enum { SD_FOCAL = %d, SD_CX = %d, SD_CY = %d };" % (F, C[0], C[1]))
    tp = P(TOSS_AT)
    lines.append("// a thrown can as drawn: its middle on the page (Q10) and its depth (Q4 cm); where it leaves the drawer (Q4 cm)")
    lines.append("enum { SD_TOSS_X = %s, SD_TOSS_Y = %s, SD_TOSS_Z = %d, SD_CAN_R = %d };" % (q(tp[0]), q(tp[1]), round(tp[2] * 16), CR * 16))
    lines.append("enum { SD_OUT_X = %d, SD_OUT_Y = %d, SD_OUT_Z = %d };" % ((MX + 60) * 16, 22 * 16, (MZ - 4) * 16))
    pv = xy(W(PIVOT))
    lines.append("enum { SD_PAW_X = %s, SD_PAW_Y = %s };" % (q(pv[0]), q(pv[1])))
    lines.append("// the window's backing (whole px): a shelf can's redraw is cut to it")
    lines.append("enum { SD_WIN_X0 = %d, SD_WIN_Y0 = %d, SD_WIN_X1 = %d, SD_WIN_Y1 = %d };" % WINBACK)
    lines.append("static const int SD_DIAL_X[4] = {%s};" % ", ".join(q(d[0]) for d in DIAL))
    lines.append("static const int SD_DIAL_Y[4] = {%s};" % ", ".join(q(d[1]) for d in DIAL))
    lines.append("static const int SD_ADV[10] = {%s};" % ", ".join(q(gl.GLYPHS[d][0] * VALUE_PX / 1000) for d in "0123456789"))
    tab_a = [A0 + SWEEP * v / 100 for v in range(101)]
    lines.append("static const short SD_TAB_COS[101] = {%s};" % ", ".join(str(round(math.cos(a) * 1024)) for a in tab_a))
    lines.append("static const short SD_TAB_SIN[101] = {%s};" % ", ".join(str(round(math.sin(a) * 1024)) for a in tab_a))
    lines.append("static const short SD_COS64[64] = {%s};" % ", ".join(str(round(math.cos(k / 64 * 2 * math.pi) * 1024)) for k in range(64)))
    lines.append("static const short SD_SIN64[64] = {%s};" % ", ".join(str(round(math.sin(k / 64 * 2 * math.pi) * 1024)) for k in range(64)))
    return "\n".join(lines) + "\n"


def main():
    body = markup()
    added = len(body.encode())
    head, tail = 371, 7
    text = ("op1f picture 2\nsize %d\nfrom tempo.svg 43996 eb050950\nc 0 0 %d\na %d\n%s\nc 0 43989 %d\n" % (head + added + tail, head, added, body, tail))
    with open("soda.svg.make", "w", newline="\n") as f:
        f.write(text)
    with open("soda_shape.h", "w") as f:
        f.write(header())
    os.makedirs("prototype", exist_ok=True)
    with open("prototype/picture.preview.svg", "w") as f:
        f.write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 480 224" width="100%%" style="background:#000">%s</svg>\n' % body)
    print("wrote soda.svg.make: %d bytes of our markup, %d parts; soda_shape.h" % (added, len(BOXES)))


if __name__ == "__main__":
    main()
