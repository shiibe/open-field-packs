"""Writes hypersaw.svg.make: the T1 page as an open-field Format 2 picture (tempo.svg's header and closing tag
around our own markup), and hypersaw_shape.h: each top-level part in the document's order with the box it covers at
rest, for the page's partial redraws. Run from this folder: python3 -I make_picture.py

A lumberjack in a night forest saws into a log with a chainsaw whose bars are the saws: the white one in front and two
blue and two brown behind, each with its chain of teeth. The page code (hypersaw.cpp) moves and shows the parts named
here; the picture itself holds no transforms, as the firmware's parser wants."""
import math
import re

OFF = [-0.11002313, -0.06288439, -0.01952356, 0, 0.01991221, 0.06216538, 0.10745242]
DRAWN = [6, 0, 5, 1, 3]
VALUE_COLOURS = ["#3C6087", "#8A653C", "#A2A4A6", "#E52817"]
CHIP_COLOURS = ["#CDA27A", "#B0834F", "#E6E7E8", "#E8503F"]
K = 0.5523
CHAIN = (148, 349, 112, 6, 10)
PITCH = 14
TOOTH = (1.8, 3.2, 4.6)
CHIPS = 16
LOG = (262, 120, 40)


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


def line(x1, y1, x2, y2, colour, width, cap="round"):
    capped = ' stroke-linecap="%s"' % cap if cap else ""
    return ('<line fill="none" stroke="%s" stroke-width="%s"%s x1="%s" y1="%s" x2="%s" y2="%s"/>\n'
            % (colour, n(width), capped, n(x1), n(y1), n(x2), n(y2)))


def circle(x, y, r, fill, stroke=None, width=0):
    st = ' stroke="%s" stroke-width="%s"' % (stroke, n(width)) if stroke else ""
    return '<circle fill="%s"%s cx="%s" cy="%s" r="%s"/>\n' % (fill, st, n(x), n(y), n(r))


def group(name, body, hidden=False):
    return '<g id="%s"%s>\n%s</g>\n' % (name, ' visibility="hidden"' if hidden else "", body)


def chain_path(x0, x1, yc, r, pitch, height, phase, nose=6):
    """The chain as on a real chainsaw: along the top edge, round the nose and back along the bottom, each tooth ramping
    outward over one pitch and dropping back, drawn as one line; phase moves it on by a sixth of a pitch. The first
    tooth starts from its own height, so the bar's end does not jump when the phase wraps."""
    ls, total = x1 - x0, 2 * (x1 - x0) + math.pi * r

    def at(u, h):
        if u <= ls:
            x, y, nx, ny = x0 + u, yc - r, 0, -1
        elif u <= ls + math.pi * r:
            a = -math.pi / 2 + (u - ls) / r
            x, y, nx, ny = x1 + r * math.cos(a), yc + r * math.sin(a), math.cos(a), math.sin(a)
        else:
            x, y, nx, ny = x1 - (u - ls - math.pi * r), yc + r, 0, 1
        return ",".join(("%.1f" % v).rstrip("0").rstrip(".") for v in (x + nx * h, y + ny * h))

    s = phase * pitch / 6 - pitch
    while s + pitch <= 0:
        s += pitch
    d = "M" + at(0, height * (0 - s) / pitch)
    while s < total:
        a, b = max(0, s), min(total, s + pitch)
        steps = 1 if b <= ls or a >= ls + math.pi * r else nose
        for k in range(1, steps + 1):
            u = a + (b - a) * k / steps
            d += " L" + at(u, height * (u - s) / pitch)
        if b == s + pitch and b < total:
            d += " L" + at(b, 0)
        s += pitch
    return d


def side(i):
    return "#E6E7E8" if i == 3 else ("#4C7DA8" if OFF[i] < 0 else "#B0834F")


def echo(i):
    return "#3C6087" if OFF[i] < 0 else "#8A653C"


def lumberjack():
    out = path(rounded(40, 136, 10, 20, 2) + " " + rounded(56, 136, 10, 20, 2), "#000000", "#4C7DA8", 1.6)
    out += path(rounded(36, 153, 16, 7, 3) + " " + rounded(54, 153, 16, 7, 3), "#000000", "#A2A4A6", 1.6)
    out += path(rounded(32, 96, 42, 44, 7), "#000000", "#E52817", 2)
    out += path("M46,97 V139 M60,97 V139 M33,111 H73 M33,126 H73", stroke="#8A1A10", width=1.2)
    head = circle(39.5, 75, 3.4, "none", "#CDA27A", 1.4) + circle(66.5, 75, 3.4, "none", "#CDA27A", 1.4)
    head += path(rounded(39, 64, 28, 28, 7), "#000000", "#CDA27A", 1.8)
    k = 6 * K
    head += path("M40,80 H66 V85 C66,%s %s,91 60,91 H46 C%s,91 40,%s 40,85z" % (n(85 + k), n(60 + k), n(46 - k), n(85 + k)), "none", "#7A6352", 1.4)
    head += line(50, 86, 56, 86, "#CDA27A", 1.4)
    head += group("eyes_open", circle(47, 73, 1.4, "#E6E7E8") + circle(59, 73, 1.4, "#E6E7E8"))
    head += group("eyes_shut", line(45, 73, 49, 73, "#E6E7E8", 1.3) + line(57, 73, 61, 73, "#E6E7E8", 1.3), True)
    head += path("M36,65 C36,55 43,50 53,50 C63,50 70,55 70,65z", "#000000", "#E52817", 1.8)
    head += path(rounded(35, 63, 36, 5, 2.5), "#000000", "#E52817", 1.4)
    head += group("pom", circle(53, 48, 3.6, "#000000", "#E6E7E8", 1.4))
    return group("jack", out + group("head", head))


def blades():
    out = ""
    for i in DRAWN:
        body = path(rounded(140, 106, 215, 12, 6), "#000000", side(i) if i == 3 else echo(i), 1.4 if i == 3 else 1)
        for p in range(6):
            if i == 3:
                body += group("teeth_3_%d" % p, path(chain_path(*CHAIN[:4], PITCH, 6.5, p), stroke=side(3), width=1.4), True)
                continue
            for k, h in enumerate(TOOTH):
                body += group("teeth_%d_%d_%d" % (i, p, k), path(chain_path(*CHAIN[:4], PITCH, h, p, 3), stroke=echo(i), width=1), True)
        out += group("blade_%d" % i, body)
    return out


def chainsaw():
    out = group("handle", path("M98,92 C100,74 124,72 128,92", stroke="#A2A4A6", width=3, cap="round"))
    out += blades()
    body = path(rounded(92, 94, 46, 36, 9), "#000000", "#E52817", 2) + path("M98,124 H132", stroke="#E52817", width=1)
    body += circle(113, 112, 10, "#000000", "#A2A4A6", 1.4) + path("M126,103 H134 M126,108 H134", stroke="#A2A4A6", width=1.2)
    out += group("body", body)
    out += group("starter", path("M113,106 V109 M118.2,115 L115.6,113.5 M107.8,115 L110.4,113.5", stroke="#E6E7E8", width=1.6, cap="round"))
    k = 4 * K
    cap_top = "M134,104 V102 C134,%s %s,98 138,98 H144 C%s,98 148,%s 148,102 V104" % (n(102 - k), n(138 - k), n(144 + k), n(102 - k))
    cap_bot = "M134,120 V122 C134,%s %s,126 138,126 H144 C%s,126 148,%s 148,122 V120" % (n(122 + k), n(138 - k), n(144 + k), n(122 + k))
    out += group("plate_mid", path("M134,102 H148 V122 H134z", "#000000") + path("M134,102 V122 M148,102 V122", stroke="#A2A4A6", width=1.4))
    out += group("plate_top", path(cap_top + "z", "#000000") + path(cap_top, stroke="#A2A4A6", width=1.4))
    out += group("plate_bot", path(cap_bot + "z", "#000000") + path(cap_bot, stroke="#A2A4A6", width=1.4))
    return out


def arms():
    out = ""
    for k, (sx, sy, gx, gy) in enumerate([(68, 101, 112.5, 78.5), (70, 118, 91, 116)], 1):
        out += group("arm_%d" % k, line(sx, sy, gx, gy, "#E52817", 2.4))
        out += group("hand_%d" % k, circle(gx, gy, 3, "#000000", "#CDA27A", 1.4))
    return out


def log():
    x, y, r = LOG
    pts = []
    for k in range(56):
        a = math.pi * k / 28
        rr = r + (1.6 if k % 2 else 0)
        pts.append("%s,%s" % (n(x + rr * math.cos(a)), n(y + rr * math.sin(a))))
    out = path("M" + " L".join(pts) + "z", "#000000", "#B0834F", 2) + circle(x, y, r - 5, "none", "#4A2A10", 1.2)
    for rr, dx in ((33, -1.5), (22, -1), (12, -.5)):
        out += circle(x + dx, y + .5, rr, "none", "#8A653C", 1.1)
    out += path("M%s,%s L%s,%s L%s,%s" % (n(x), n(y), n(x + 18), n(y - 10), n(x + 34), n(y - 27)), stroke="#8A653C", width=1.1, cap="round")
    out += path("M%s,%s L%s,%s" % (n(x - 4), n(y + 3), n(x - 20), n(y + 30)), stroke="#6B4A2A", width=1, cap="round")
    return group("log", out + circle(x + 20, y + 22, 3, "none", "#6B4A2A", 1))


def crescent(x, y, r):
    """The lit edge of the moon: its outline from horn to horn round the left, then back round an inner arc."""
    ix, iy, ir = x + r * .45, y - r * .3, r * .92
    d2 = (ix - x) ** 2 + (iy - y) ** 2
    a = math.atan2(iy - y, ix - x)
    h = math.acos((r * r + d2 - ir * ir) / (2 * r * math.sqrt(d2)))
    outer = [(x + r * math.cos(t), y + r * math.sin(t)) for t in [a + h + (2 * math.pi - 2 * h) * k / 24 for k in range(25)]]
    p1, p0 = outer[-1], outer[0]
    b1, b0 = math.atan2(p1[1] - iy, p1[0] - ix), math.atan2(p0[1] - iy, p0[0] - ix)
    span = (b0 - b1) % (2 * math.pi)
    mid = b1 + span / 2
    if math.hypot(ix + ir * math.cos(mid) - x, iy + ir * math.sin(mid) - y) > r:
        span -= 2 * math.pi
    inner = [(ix + ir * math.cos(t), iy + ir * math.sin(t)) for t in [b1 + span * k / 16 for k in range(1, 16)]]
    return path("M" + " L".join("%s,%s" % (n(u), n(v)) for u, v in outer + inner) + "z", "#000000", "#E6E7E8", 1.2)


def pine(x, base, h, colour):
    """One outline: three tiers stepping out and back in down each side, the trunk below as its own short stroke."""
    foot = base - h * .1
    right = []
    for k, (top, bot, half) in enumerate([(.0, .34, .18), (.26, .62, .3), (.52, 1.0, .44)]):
        if k:
            right.append((x + half * h * .38, foot - h * (1 - top) * .9 + h * .04))
        right.append((x + half * h, foot - h * (1 - bot) * .9))
    pts = [(x, foot - h * .9)] + right + [(2 * x - a, b) for a, b in reversed(right)]
    return path("M" + " L".join("%s,%s" % (n(a), n(b)) for a, b in pts) + "z", "#000000", colour, 1.2) + line(x, foot + .6, x, base, colour, 2, None)


def stump(x, w, top, base):
    ry, rx = 4, w / 2
    cx = x + rx
    ring = lambda r, q: "M%s,%s C%s,%s %s,%s %s,%s C%s,%s %s,%s %s,%s C%s,%s %s,%s %s,%s C%s,%s %s,%s %s,%sz" % tuple(n(v) for v in (
        cx - r, top, cx - r, top - q * K, cx - r * K, top - q, cx, top - q, cx + r * K, top - q, cx + r, top - q * K, cx + r, top,
        cx + r, top + q * K, cx + r * K, top + q, cx, top + q, cx - r * K, top + q, cx - r, top + q * K, cx - r, top))
    body = "M%s,%s L%s,%s L%s,%s L%s,%s L%s,%s L%s,%sz" % tuple(n(v) for v in (x, top, x, base - 3, x - 4, base, x + w + 4, base, x + w, base - 3, x + w, top))
    out = path(body, "#000000", "#8A653C", 1.2)
    out += path("M%s,%s V%s M%s,%s V%s" % (n(x + 8), n(top + 6), n(base - 4), n(x + w - 9), n(top + 8), n(base - 6)), stroke="#6B4A2A", width=1)
    return out + path(ring(rx, ry), "#000000", "#CDA27A", 1.2) + path(ring(rx * .5, ry * .5), stroke="#8A653C", width=1)


def axe(px, py, tilt, z):
    """An axe with its blade sunk in the stump's top at (px, py): the bit points down, tilted by `tilt`, the handle rises
    to the right, and the head stops where it meets the wood."""
    c, sn = math.cos(tilt), math.sin(tilt)
    at = lambda x, y: "%s,%s" % (n(px + z * ((x - 7) * sn + (y - 3) * c)), n(py + z * ((x - 7) * c - (y - 3) * sn)))
    handle = "M%s C%s %s %s" % (at(-2, 6), at(2.5, 12), at(-1.5, 28), at(.5, 44))
    head = "M%s L%s L%s L%s L%s L%sz" % (at(-6, -2), at(1, -2), at(7, -5.3), at(7, 11.9), at(1, 7), at(-6, 7))
    return (path(handle, stroke="#8A653C", width=2.2, cap="round") + path(head, "#000000", "#E6E7E8", 1.2)
            + path("M%s L%s" % (at(1, -2), at(1, 7)), stroke="#A2A4A6", width=1))


RIDGE = [(0, 112), (36, 96), (64, 104), (104, 78), (142, 96), (182, 86), (224, 100), (262, 80), (300, 94), (344, 72),
         (392, 92), (436, 82), (480, 96)]
STARS = [(160, 18), (196, 36), (232, 14), (290, 28), (330, 12), (372, 40), (456, 20), (20, 30), (96, 16), (262, 44)]
PINES = [(152, 62, "#2F4A3A"), (192, 80, "#373D42"), (336, 74, "#373D42"), (372, 56, "#2F4A3A"), (458, 86, "#2F4A3A")]


def forest():
    """The night behind the lumberjack, each piece a part of its own so a redraw names only what it reaches."""
    out = "".join(group("star_%d" % k, circle(a, b, .8, "#6B6E72")) for k, (a, b) in enumerate(STARS))
    out += group("comet", line(0, 0, 21, -7, "#373D42", 1.2) + line(0, 0, 12, -4, "#6B6E72", 1.2)
                 + line(0, 0, 5, -1.7, "#A2A4A6", 1.4) + circle(0, 0, 1.3, "#E6E7E8"), True)
    for k in range(4):
        pts = RIDGE[k * 3:k * 3 + 4]
        out += group("ridge_%d" % k, path("M" + " L".join("%d,%d" % p for p in pts), stroke="#2A2E32", width=1.2))
    out += group("moon", crescent(418, 34, 12))
    for k, (x, h, c) in enumerate(PINES):
        out += group("pine_%d" % k, pine(x, 160, h, c))
    out += group("stump", stump(400, 28, 140, 160)) + group("axe", axe(415.5, 139.6, math.radians(10), .95))
    for k in range(6):
        x0 = 80 * k
        tufts = [x for x in range(8, 470, 37) if x0 <= x < x0 + 80]
        body = path(" ".join("M%s,161 L%s,155 M%s,161 L%s,153 M%s,161 L%s,155" % (n(x), n(x - 2), n(x + 2), n(x + 2), n(x + 4), n(x + 6)) for x in tufts),
                    stroke="#3E5A44", width=1.1, cap="round") if tufts else ""
        body += line(x0, 160.5, x0 + 80, 160.5, "#A2A4A6", 1.5, None)
        body += path(" ".join("M%d,169 L%d,163" % (x, x + 6) for x in range(x0, x0 + 80, 10) if x < 476), stroke="#373D42", width=1.1)
        out += group("ground_%d" % k, body)
    return out


def text_mark(name, x, top, colour):
    return group(name, '<path fill="none" stroke="%s" stroke-width="1.3" stroke-linecap="square" d="M%s,%sV%s"/>\n' % (colour, n(x), n(top + 15), n(top)))


def mound(a, b):
    return "M%s,160 C%s,%s %s,%s %s,160z" % (n(a), n(a + (b - a) / 3), n(160 - (b - a) * .28), n(b - (b - a) / 3), n(160 - (b - a) * .28), n(b))


def markup():
    x, _, r = LOG
    out = group("bg", '<path fill="#000000" d="M0,0 L480,0 L480,224 L0,224z"/>\n') + forest()
    out += group("pile", path(mound(x - r - 30, x - r + 8) + " " + mound(x + r - 8, x + r + 30), "#CDA27A"), True)
    out += lumberjack() + chainsaw() + log() + arms()
    for k in range(CHIPS):
        out += group("chip_%d" % k, path("M300,112 L303,111 L304,114 L301,115z", CHIP_COLOURS[k % 4]), True)
    out += text_mark("status", 240, 22, "#E52817")
    out += group("rule", line(16, 172.5, 464, 172.5, "#373D42", 1, None))
    for i in range(4):
        out += text_mark("value_%d" % i, 60 + 120 * i, 178, VALUE_COLOURS[i])
        out += text_mark("name_%d" % i, 60 + 120 * i, 200, "#A2A4A6")
    return out


# Boxes the page may grow a part into, past where it is drawn at rest: the cap's bobble hops, the log shakes up, the
# texts are as wide as their slot.
GROW = {"jack": (0, -14, 0, 0), "log": (0, -7, 0, 0)}
SLOTS = {"status": (120, 12, 360, 44)}
for _i in range(4):
    SLOTS["value_%d" % _i] = (120 * _i + 4, 174, 120 * _i + 116, 198)
    SLOTS["name_%d" % _i] = (120 * _i + 4, 198, 120 * _i + 116, 224)


def boxes(markup):
    """Each top-level part in the document's order with the box it covers at rest (whole px, its strokes in), whether
    it starts hidden, and the rectangle it paints over completely where it has one."""
    out, depth, cur = [], 0, None
    for tag in re.finditer(r"<(/?)(g|path|circle|line)\b([^>]*)>", markup):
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
        elif kind == "line":
            pts = [(float(a["x1"]), float(a["y1"])), (float(a["x2"]), float(a["y2"]))]
        else:
            pts, px, py = [], 0.0, 0.0
            for cmd, args in re.findall(r"([MLHVCSz])([^MLHVCSz]*)", a["d"]):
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
        box = [math.floor(x0), math.floor(y0), math.ceil(x1), math.ceil(y1)]
        if name in SLOTS:
            box = list(SLOTS[name])
        g = GROW.get(name, (0, 0, 0, 0))
        box = [box[0] + g[0], box[1] + g[1], box[2] + g[2], box[3] + g[3]]
        rows.append((name, *box, hid, (0, 0, 480, 224) if name == "bg" else (0, 0, 0, 0)))
    return rows


def main():
    body = markup()
    added = len(body.encode())
    head, tail = 371, 7
    text = ("op1f picture 2\nsize %d\nfrom tempo.svg 43996 eb050950\nc 0 0 %d\na %d\n%s\nc 0 43989 %d\n"
            % (head + added + tail, head, added, body, tail))
    with open("hypersaw.svg.make", "w", newline="\n") as f:
        f.write(text)
    parts = boxes(body)
    table = ["enum { HS_PARTS = %d };" % len(parts),
             "struct HsPart { const char* name; short x0, y0, x1, y1, hidden, ox0, oy0, ox1, oy1; };",
             "static const HsPart HS_PART[HS_PARTS] = {"]
    table += ['    {"%s", %d, %d, %d, %d, %d, %d, %d, %d, %d},' % (nm, x0, y0, x1, y1, hid, *op) for nm, x0, y0, x1, y1, hid, op in parts]
    table.append("};")
    with open("hypersaw_shape.h", "w") as f:
        f.write("\n".join(table) + "\n")
    print("wrote hypersaw.svg.make: %d bytes of our markup, %d parts; hypersaw_shape.h" % (added, len(parts)))


if __name__ == "__main__":
    main()
