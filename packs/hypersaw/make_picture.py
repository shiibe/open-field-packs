"""Writes hypersaw.svg.make: the T1 page as an open-field Format 2 picture (tempo.svg's header and closing tag
around our own markup). Run from this folder: python3 -I make_picture.py

A lumberjack saws into a log: one toothed saw, the other saws as dimmed outlines behind it. The page code (hypersaw.cpp) moves the parts named here; the picture itself holds no
transforms, as the firmware's parser wants."""
import math

OFF = [-0.11002313, -0.06288439, -0.01952356, 0, 0.01991221, 0.06216538, 0.10745242]
DRAW = [0, 6, 1, 5, 2, 4, 3]
VALUE_COLOURS = ["#3C6087", "#8A653C", "#A2A4A6", "#E52817"]
CHIP_COLOURS = ["#CDA27A", "#B0834F", "#E6E7E8", "#E8503F"]
K = 0.5523
CHAIN = (148, 349, 112, 6, 10)
CHIPS = 16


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


def chain_path(x0, x1, yc, r, pitch, height, phase):
    """The chain as on a real chainsaw: along the top edge, round the nose and back along the bottom, each tooth ramping
    outward over one pitch and dropping back, drawn as one line; phase moves it on by a sixth of a pitch."""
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
    d = "M" + at(0, height * (0 - s) / pitch)
    while s < total:
        a, b = max(0, s), min(total, s + pitch)
        if b > a:
            steps = 1 if b <= ls or a >= ls + math.pi * r else 6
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
    out = '<g id="jack">\n'
    out += path(rounded(40, 136, 10, 20, 2) + " " + rounded(56, 136, 10, 20, 2), "#000000", "#4C7DA8", 1.6)
    out += path(rounded(36, 153, 16, 7, 3) + " " + rounded(54, 153, 16, 7, 3), "#000000", "#A2A4A6", 1.6)
    out += path(rounded(32, 96, 42, 44, 7), "#000000", "#E52817", 2)
    out += path("M46,97 V139 M60,97 V139 M33,111 H73 M33,126 H73", stroke="#8A1A10", width=1.2)
    out += '<g id="head">\n'
    out += circle(39.5, 75, 3.4, "none", "#CDA27A", 1.4) + circle(66.5, 75, 3.4, "none", "#CDA27A", 1.4)
    out += path(rounded(39, 64, 28, 28, 7), "#000000", "#CDA27A", 1.8)
    k = 6 * K
    out += path("M40,80 H66 V85 C66,%s %s,91 60,91 H46 C%s,91 40,%s 40,85z" % (n(85 + k), n(60 + k), n(46 - k), n(85 + k)), "none", "#7A6352", 1.4)
    out += line(50, 86, 56, 86, "#CDA27A", 1.4)
    out += '<g id="eyes_open">\n' + circle(47, 73, 1.4, "#E6E7E8") + circle(59, 73, 1.4, "#E6E7E8") + "</g>\n"
    out += '<g id="eyes_shut">\n' + line(45, 73, 49, 73, "#E6E7E8", 1.3) + line(57, 73, 61, 73, "#E6E7E8", 1.3) + "</g>\n"
    out += path("M36,65 C36,55 43,50 53,50 C63,50 70,55 70,65z", "#000000", "#E52817", 1.8)
    out += path(rounded(35, 63, 36, 5, 2.5), "#000000", "#E52817", 1.4)
    out += '<g id="pom">\n' + circle(53, 48, 3.6, "#000000", "#E6E7E8", 1.4) + "</g>\n"
    return out + "</g>\n</g>\n"


def chainsaw():
    out = '<g id="saw">\n'
    out += path("M98,92 C100,74 124,72 128,92", stroke="#A2A4A6", width=3, cap="round")
    for i in DRAW:
        if i != 3:
            out += '<g id="blade_%d">\n' % i + path(rounded(140, 106, 215, 12, 6), stroke=echo(i), width=1) + "</g>\n"
            continue
        out += '<g id="blade_3">\n' + path(rounded(140, 106, 215, 12, 6), "#000000", side(3), 1.4)
        for p in range(6):
            out += '<g id="teeth_%d">' % p + path(chain_path(*CHAIN, 5, p), stroke=side(3), width=1.4).rstrip("\n") + "</g>\n"
        out += "</g>\n"
    out += path(rounded(92, 94, 46, 36, 9), "#000000", "#E52817", 2)
    out += path("M98,124 H132", stroke="#E52817", width=1)
    out += circle(113, 112, 10, "#000000", "#A2A4A6", 1.4)
    out += '<g id="starter">\n' + path("M113,106 V109 M118.2,115 L115.6,113.5 M107.8,115 L110.4,113.5", stroke="#E6E7E8", width=1.6, cap="round") + "</g>\n"
    out += path("M126,103 H134 M126,108 H134", stroke="#A2A4A6", width=1.2)
    k = 4 * K
    cap_top = "M134,104 V102 C134,%s %s,98 138,98 H144 C%s,98 148,%s 148,102 V104" % (n(102 - k), n(138 - k), n(144 + k), n(102 - k))
    cap_bot = "M134,120 V122 C134,%s %s,126 138,126 H144 C%s,126 148,%s 148,122 V120" % (n(122 + k), n(138 - k), n(144 + k), n(122 + k))
    out += '<g id="plate_mid">\n' + path("M134,102 H148 V122 H134z", "#000000") + path("M134,102 V122 M148,102 V122", stroke="#A2A4A6", width=1.4) + "</g>\n"
    out += '<g id="plate_top">\n' + path(cap_top + "z", "#000000") + path(cap_top, stroke="#A2A4A6", width=1.4) + "</g>\n"
    out += '<g id="plate_bot">\n' + path(cap_bot + "z", "#000000") + path(cap_bot, stroke="#A2A4A6", width=1.4) + "</g>\n"
    return out + "</g>\n"


def arms():
    out = ""
    for k, (sx, sy, gx, gy) in enumerate([(68, 101, 112.5, 78.5), (70, 118, 91, 116)], 1):
        out += '<g id="arm_%d">\n' % k + line(sx, sy, gx, gy, "#E52817", 2.4) + "</g>\n"
        out += '<g id="hand_%d">\n' % k + circle(gx, gy, 3, "#000000", "#CDA27A", 1.4) + "</g>\n"
    return out


def log():
    out = '<g id="log">\n' + circle(356, 104, 52, "#000000", "#B0834F", 2.2) + circle(356, 104, 48, "none", "#4A2A10", 1.2)
    for r in (36, 24, 12):
        out += circle(356, 104, r, "none", "#8A653C", 1.2)
    return out + path("M356,104 L390,78", stroke="#8A653C", width=1.2) + "</g>\n"


def text_mark(name, x, top, colour):
    return ('<g id="%s"><path fill="none" stroke="%s" stroke-width="1.3" stroke-linecap="square" d="M%s,%sV%s"/></g>\n'
            % (name, colour, n(x), n(top + 15), n(top)))


def markup():
    out = '<path fill="#000000" d="M0,0 L480,0 L480,224 L0,224z"/>\n'
    out += line(0, 160.5, 480, 160.5, "#A2A4A6", 1.5, None)
    out += path(" ".join("M%d,169 L%d,163" % (x, x + 6) for x in range(0, 476, 10)), stroke="#373D42", width=1.1)
    out += '<g id="pile">\n' + path("M296,160 C%s,%s %s,%s 364,160z" % (n(296 + 68 / 3), n(160 - 56 / 3), n(364 - 68 / 3), n(160 - 56 / 3)), "#CDA27A") + "</g>\n"
    out += lumberjack() + chainsaw() + arms() + log()
    for k in range(CHIPS):
        out += '<g id="chip_%d">' % k + path("M300,112 L303,111 L304,114 L301,115z", CHIP_COLOURS[k % 4]).rstrip("\n") + "</g>\n"
    out += text_mark("status", 240, 22, "#E52817")
    out += '<line fill="none" stroke="#373D42" stroke-width="1" x1="16" y1="172.5" x2="464" y2="172.5"/>\n'
    for i in range(4):
        out += text_mark("value_%d" % i, 60 + 120 * i, 178, VALUE_COLOURS[i])
        out += text_mark("name_%d" % i, 60 + 120 * i, 200, "#A2A4A6")
    return out


def main():
    body = markup()
    added = len(body.encode())
    head, tail = 371, 7
    text = ("op1f picture 2\nsize %d\nfrom tempo.svg 43996 eb050950\nc 0 0 %d\na %d\n%s\nc 0 43989 %d\n"
            % (head + added + tail, head, added, body, tail))
    with open("hypersaw.svg.make", "w", newline="\n") as f:
        f.write(text)
    print("wrote hypersaw.svg.make: %d bytes of our markup" % added)


if __name__ == "__main__":
    main()
