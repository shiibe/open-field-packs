"""Writes smash.svg.make, the T3 page as an open-field Format 2 picture (tempo.svg's header and closing tag around our own
markup, and the unit's own FX OFF card from its lfo_popup.svg), and smash_shape.h, the sizes the page code needs to
stack the burger and turn the dials. Run from this folder: python3 -I make_picture.py

A diner's flat-top at night: a tiled backsplash, a ticket rail, ketchup and mustard, and a burger under the cook's
spatula. Each band of the compressor has its part of the burger: the patty is the low band, the cheese and tomato the
mids, the top bun the highs. Each part is drawn in nine poses, from pushed right down to lifted right up, and the page
shows the one its band's gain is at and stacks the parts on each other. The four values are the stove's dials along
the grill: a pointer that turns, and a window onto a number drum that rolls. The picture holds no transforms, as the
firmware's parser wants; the page (smash.cpp) moves and shows the parts named here."""

import importlib.util
import math
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("flamingo_picture", os.path.join(HERE, "..", "flamingo", "make_picture.py"))
fl = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fl)
n, path, group, mapped = fl.n, fl.path, fl.group, fl.mapped
spec = importlib.util.spec_from_file_location("smash_glyphs", os.path.join(HERE, "glyphs.py"))
gl = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gl)
LABEL_CAP, LABELS, DIGIT_CAP, DIGITS = gl.LABEL_CAP, gl.LABELS, gl.DIGIT_CAP, gl.DIGITS

LINE, GREY, DIM = "#E6E7E8", "#A2A4A6", "#373D42"
BLUE, OCHRE, RED = "#4C7DA8", "#8A653C", "#E52817"
BUN, PATTY, CHEESE, LETTUCE, SEED = "#F2D27A", "#B0834F", "#F0642A", "#7FB069", "#F4EBD0"
COLOURS = [BLUE, OCHRE, GREY, RED]
NAMES = [["DOWNWARD", "UPWARD", "ATTACK", "RELEASE"], ["LOW", "MID", "HIGH", "MIX"]]

POSES = 9
# The kitchen and the burger are drawn at their own size around the burger's foot (CX, BASE), then placed on the page
# SCALE times larger with that foot on the grill's top edge (GRILL), so the top of the scene runs off the screen.
CX, W, BASE = 240, 120, 160
SCALE, GRILL = 1.3, 146
# The stove's front: four dials across it, each a pointer on the left and a drum's window on the right, its name below.
SLOT_X, DIAL_Y = (60, 180, 300, 420), 176
DIAL_DX, WINDOW = -26, (-6, 164, 46, 24)
# The names' capitals and the drums' digits, in px: how tall, and the names' extra spacing; how far a drum rolls a digit.
LABEL_PX, LABEL_TRACK, LABEL_Y, DIGIT_PX, DRUM_H = 7.5, 0.7, 212, 12, 16


def F(x, y):
    return CX + (x - CX) * SCALE, GRILL + (y - BASE) * SCALE


def spath(d, fill="none", stroke=None, width=0):
    """A path of the scene, placed on the page."""
    return path(mapped(d, F), fill, stroke, width * SCALE)


class Pen:
    """A path in M L C z only (Q is written as the C it equals)."""

    def __init__(self):
        self.d, self.cur, self.start = [], (0.0, 0.0), (0.0, 0.0)

    def M(self, x, y):
        self.d.append("M%s,%s" % (n(x), n(y)))
        self.cur = self.start = (x, y)
        return self

    def L(self, x, y):
        self.d.append("L%s,%s" % (n(x), n(y)))
        self.cur = (x, y)
        return self

    def C(self, x1, y1, x2, y2, x, y):
        self.d.append("C%s,%s %s,%s %s,%s" % tuple(n(v) for v in (x1, y1, x2, y2, x, y)))
        self.cur = (x, y)
        return self

    def Q(self, cx, cy, x, y):
        x0, y0 = self.cur
        return self.C(x0 + (cx - x0) * 2 / 3, y0 + (cy - y0) * 2 / 3, x + (cx - x) * 2 / 3, y + (cy - y) * 2 / 3, x, y)

    def Z(self):
        self.d.append("z")
        self.cur = self.start
        return self

    def __str__(self):
        return " ".join(self.d).replace(" z", "z")


def edge(pen, l, r, y, bumps, amp, phase):
    for k in range(bumps * 2 + 1):
        pen.L(l + (r - l) * k / (bumps * 2), y - (amp if k % 2 else 0) * (0.7 + 0.3 * math.sin(k * 1.7 + phase)))


# ---------------------------------------------------------------- the burger's parts; each drawn standing on y, returning its height
def bun_bottom(y):
    l, r, h = CX - W / 2, CX + W / 2, 12
    p = Pen().M(l + 6, y).L(r - 6, y).Q(r, y, r, y - 5).L(r, y - h + 3).Q(r, y - h, r - 4, y - h).L(l + 4, y - h).Q(l, y - h, l, y - h + 3).L(l, y - 5).Q(l, y, l + 6, y).Z()
    return spath(str(p), "#000000", BUN, 1.3) + spath("M%s,%s H%s" % (n(l + 3), n(y - h + 4), n(r - 3)), stroke=BUN, width=0.6), h


def patty(y, a):
    """The patty: wider and flatter as it is squashed, its sides then turning crisp and lacy (a serrated edge along the
    same curve, part of the outline, so nothing hangs off it)."""
    h, ww, lace = 15 * (1 + a * 0.6), W * (1.04 - a * 0.16), max(0.0, -a) * 3
    l, r = CX - ww / 2, CX + ww / 2

    def side(p, x0, y0, cx, x1, y1, out):
        if lace < 0.3:
            p.Q(cx, (y0 + y1) / 2, x1, y1)
            return
        steps = 6
        for j in range(1, steps):
            s = j / steps
            x = (1 - s) ** 2 * x0 + 2 * (1 - s) * s * cx + s * s * x1
            yy = (1 - s) ** 2 * y0 + 2 * (1 - s) * s * (y0 + y1) / 2 + s * s * y1
            p.L(x + (out * lace if j % 2 else 0), yy)
        p.L(x1, y1)

    p = Pen().M(l + 4, y)
    edge(p, l + 4, r - 4, y, 9, -1.2, 1)
    side(p, r - 4, y, r + 3, r - 4, y - h, 1)
    edge(p, r - 4, l + 4, y - h, 9, 1.6, 2)
    side(p, l + 4, y - h, l - 3, l + 4, y, -1)
    p.Z()
    return spath(str(p), "#000000", PATTY, 1.4), h


def cheese(y, a):
    melt, h = max(0.0, -a), 2.4 * (1 + a * 0.35)
    l, r = CX - W * 0.54, CX + W * 0.54
    end = 6 + melt * 5
    p = Pen().M(l + 3, y - h).L(r - 3, y - h).Q(r + 1.5, y - h, r + 1.5, y + 1).L(r + 0.5, y + end - 1.5).Q(r, y + end + 0.8, r - 1.6, y + end - 1).L(r - 7, y)
    for fx, hw, s in reversed([(-0.27, 0.07, 1), (0.04, 0.06, 0.7), (0.3, 0.07, 0.9)]):
        x, half, length = CX + fx * W, hw * W, (11 + melt * 9) * s
        p.L(x + half, y).Q(x + 1.6, y + length * 0.55, x + 1.3, y + length - 1.4).Q(x, y + length + 1, x - 1.3, y + length - 1.4).Q(x - 1.6, y + length * 0.55, x - half, y)
    p.L(l + 7, y).L(l + 1.6, y + end - 1).Q(l, y + end + 0.8, l - 0.5, y + end - 1.5).L(l - 1.5, y + 1).Q(l - 1.5, y - h, l + 3, y - h).Z()
    return spath(str(p), "#000000", CHEESE, 1.2), h


def tomato(y, a):
    h, ww = 5.5 * (1 + a * 0.5), W * 0.84
    l, r = CX - ww / 2, CX + ww / 2
    p = Pen().M(l + 3, y).L(r - 3, y).Q(r, y, r, y - h / 2).Q(r, y - h, r - 3, y - h).L(l + 3, y - h).Q(l, y - h, l, y - h / 2).Q(l, y, l + 3, y).Z()
    seeds = " ".join("M%s,%s H%s" % (n(l + 10 + k * (ww - 20) / 5), n(y - h / 2), n(l + 12 + k * (ww - 20) / 5)) for k in range(6))
    return spath(str(p), "#000000", RED, 1.2) + spath(seeds, stroke=RED, width=1), h


def lettuce(y):
    amp, l, r = 3.0, CX - W / 2 - 6, CX + W / 2 + 6
    h = 4 + amp
    p = Pen().M(l, y)
    edge(p, l, r, y - h, 11, amp, 0)
    edge(p, r, l, y, 11, -amp * 0.8, 1)
    p.Z()
    return spath(str(p), "#000000", LETTUCE, 1.2), h + amp


def bun_top(y, a):
    h, l, r = 30 * (1 + a * 0.45), CX - W / 2, CX + W / 2
    p = Pen().M(l, y).L(r, y).C(r + 4, y - h * 0.55, CX + W * 0.3, y - h, CX, y - h).C(CX - W * 0.3, y - h, l - 4, y - h * 0.55, l, y).Z()

    def dome(s, k):
        u = 1 - s
        bx = u ** 3 * CX + 3 * u * u * s * (CX - W * 0.3) + 3 * u * s * s * (l - 4) + s ** 3 * l
        by = u ** 3 * (y - h) + 3 * u * u * s * (y - h) + 3 * u * s * s * (y - h * 0.55) + s ** 3 * y
        return CX + (bx - CX) * k, y + (by - y) * k

    shine = Pen()
    for i in range(9):
        x, yy = dome(0.3 + i * 0.045, 0.84)
        (shine.M if i == 0 else shine.L)(x, yy)
    spread, seeds = 1 + a * 0.2, Pen()
    for fx, fy, ang in [(-0.3, 0.52, 0.5), (-0.15, 0.78, -0.4), (0.01, 0.88, 0.2), (0.17, 0.76, 0.7), (0.32, 0.5, -0.3), (-0.04, 0.6, -0.8), (0.23, 0.6, 0.1), (-0.24, 0.66, 0.9), (0.09, 0.7, -0.2)]:
        x, yy = CX + fx * W * spread, y - h * fy
        ux, uy = math.cos(ang) * 2.1, math.sin(ang) * 2.1
        nx, ny = -uy * 0.55, ux * 0.55
        seeds.M(x - ux, yy - uy).Q(x + nx, yy + ny, x + ux, yy + uy).Q(x - nx, yy - ny, x - ux, yy - uy).Z()
    out = spath(str(p), "#000000", BUN, 1.4) + spath(str(seeds), SEED)
    out += spath(str(shine), stroke=LINE, width=1.1) + spath("M%s,%s H%s" % (n(l + 2), n(y - 2), n(r - 2)), stroke=BUN, width=0.6)
    return out, h


def amount(k):
    return -1 + k * 2 / (POSES - 1)


# ---------------------------------------------------------------- the cook's spatula and arm, the blade's foot on y
def cook(y):
    x, w = CX - 42, 84
    blade = spath("M%s,%s H%s V%s H%sz" % (n(x), n(y), n(x + w), n(y - 5), n(x)), "#000000", LINE, 1.3)
    blade += spath("M%s,%s L%s,%s L%s,%s" % (n(x + w), n(y - 3), n(x + w + 38), n(y - 17.4), n(x + w + 90), n(y - 34)), stroke=LINE, width=1.6)
    hx, hy, ux, uy, nx, ny = x + w + 76, y - 29.6, 0.952, -0.305, 0.305, 0.952
    at = lambda s, q: (hx + ux * s + nx * q, hy + uy * s + ny * q)
    pt = lambda s, q: "%s,%s" % tuple(n(v) for v in at(s, q))
    arm = "M%s L%s L%s L%s L%s L%s" % (pt(9, -7), pt(40, -9), pt(90, -14), pt(90, 14), pt(40, 9.5), pt(9, 8))
    fist = Pen().M(*at(-8, -2)).Q(*at(-9, -8), *at(-2, -8)).L(*at(7, -8)).Q(*at(10, -8), *at(10, -3)).L(*at(10, 6)).Q(*at(10, 10), *at(4, 10)).L(*at(-4, 10)).Q(*at(-9, 10), *at(-8, 4)).Z()
    return blade + spath(arm, "#000000", LINE, 1.3) + spath("M%s L%s" % (pt(40, -9), pt(40, 9.5)), stroke=LINE, width=1.3) + spath(str(fist), "#000000", LINE, 1.3)


# ---------------------------------------------------------------- the kitchen around it
def bottle(x, top, colour):
    body = "M%s,164 V%s C%s,%s %s,%s %s,%s H%s C%s,%s %s,%s %s,%s V164z" % tuple(n(v) for v in (
        x, top + 8, x, top + 4, x + 2, top + 2, x + 6, top + 2, x + 14, x + 18, top + 2, x + 20, top + 4, x + 20, top + 8))
    cap = "M%s,%s V%s H%s V%s" % tuple(n(v) for v in (x + 6, top + 2, top - 1, x + 14, top + 2))
    nozzle = Pen().M(x + 8, top - 1).L(x + 9.2, top - 9).Q(x + 10, top - 11, x + 10.8, top - 9).L(x + 12, top - 1)
    return spath(body, "#000000", colour, 1.2) + spath(cap, "#000000", colour, 1.1) + spath(str(nozzle), "#000000", colour, 1.1)


TICKETS = []   # where each ticket hangs from the rail, on the page


def kitchen():
    out = group("bg", '<path fill="#000000" d="M0,0 L480,0 L480,224 L0,224z"/>\n')
    # The backsplash's tiles cover the wall right across the page, on the scene's own grid (40 by 34, scaled).
    tx, ty = F(70, 88)
    tw, th = 40 * SCALE, 34 * SCALE
    xs = [tx + k * tw for k in range(-3, 12) if 0 < tx + k * tw < 480]
    ys = [ty + k * th for k in range(-4, 6) if 0 < ty + k * th < GRILL]
    tiles = " ".join("M%s,0 V%d" % (n(x), GRILL) for x in xs) + " " + " ".join("M0,%s H480" % n(y) for y in ys)
    out += group("tiles", path(tiles, stroke=DIM, width=0.6 * SCALE))
    # The ticket rail and its orders hang low enough to be seen whole above the burger.
    drop = 33
    rail = spath("M60,%d H300" % (18 + drop), stroke=GREY, width=1.6)
    tickets = ""
    for x in (92, 128, 164):
        y = 22 + drop
        ticket = spath("M%d,%d H%d V%d L%d,%d L%d,%d L%d,%d L%d,%d L%d,%d L%d,%d L%d,%dz" % (
            x, y, x + 26, y + 34, x + 22, y + 37, x + 18, y + 34, x + 14, y + 37, x + 10, y + 34, x + 6, y + 37, x + 2, y + 34, x, y + 37), "#000000", LINE, 0.9)
        ticket += spath("M%d,%d H%d M%d,%d H%d M%d,%d H%d M%d,%d H%d" % (x + 4, y + 8, x + 20, x + 4, y + 14, x + 16, x + 4, y + 20, x + 21, x + 4, y + 26, x + 13), stroke=DIM, width=1)
        tickets += group("ticket_%d" % len(TICKETS), ticket)
        TICKETS.append(F(x + 13, 18 + drop))
    return out + group("rail", rail) + tickets + group("ketchup", bottle(86, 112, RED)) + group("mustard", bottle(112, 116, BUN))


# ---------------------------------------------------------------- steam rising over the burger: each wisp an S the page lifts and lets go
STEAM_X, STEAM_Y = (210, 236, 262), 146


def steam():
    out = ""
    for k, x in enumerate(STEAM_X):
        p = Pen().M(x, STEAM_Y).Q(x - 5, STEAM_Y - 7, x, STEAM_Y - 14).Q(x + 5, STEAM_Y - 21, x, STEAM_Y - 28)
        out += group("steam_%d" % k, spath(str(p), stroke=GREY, width=0.9))
    return out


# ---------------------------------------------------------------- the dials, their drums and their names
def outline(table, cap, px, text, x, baseline, track=0.0):
    """Filled outlines of text from a glyph table, cap height px, starting at x on the baseline."""
    k, at, d = px / cap, x, ""
    for c in text:
        adv, g = table[c]
        d += " " + mapped(g, lambda gx, gy, at=at: (at + gx * k, baseline + gy * k))
        at += adv * k + track
    return d.strip()


def outline_width(table, cap, px, text, track=0.0):
    k = px / cap
    return sum(table[c][0] * k + track for c in text) - track


def dials():
    out = group("stove", path("M0,%d H480 V224 H0z" % GRILL, "#000000", GREY, 1.4))
    for i, sx in enumerate(SLOT_X):
        x = sx + DIAL_DX
        ticks = " ".join("M%s,%s L%s,%s" % (n(x + math.sin(a) * 15.5), n(DIAL_Y - math.cos(a) * 15.5), n(x + math.sin(a) * 18.5), n(DIAL_Y - math.cos(a) * 18.5))
                         for a in (math.radians(-135 + k * 27) for k in range(11)))
        out += group("knob_%d" % i, path(ticks, stroke=DIM, width=1)
                     + '<circle fill="#000000" stroke="%s" stroke-width="1.3" cx="%d" cy="%d" r="13"/>\n' % (GREY, x, DIAL_Y)
                     + '<circle fill="#000000" stroke="%s" stroke-width="2.2" cx="%d" cy="%d" r="9.5"/>\n' % (COLOURS[i], x, DIAL_Y))
        out += group("ptr_%d" % i, path("M0,-3 V-8.5", stroke=LINE, width=2.2))
        wx, wy, ww, wh = sx + WINDOW[0], WINDOW[1], WINDOW[2], WINDOW[3]
        cell = DIGITS["0"][0] * DIGIT_PX / DIGIT_CAP
        left = wx + ww / 2 - cell * 1.5
        cells = ""
        for c in range(3):
            for d in "0123456789":
                cells += group("dg_%d_%d_%s" % (i, c, d), path(outline(DIGITS, DIGIT_CAP, DIGIT_PX, d, left + c * cell, wy + wh / 2 + DIGIT_PX / 2), COLOURS[i]), hidden=True)
        out += group("drum_%d" % i, cells)
        # Black above and below the window, over the drum, so a digit rolling out of the window is hidden.
        out += '<g id="window_%d">\n' % i
        out += path("M%s,%s H%s V%s H%sz M%s,%s H%s V%s H%sz" % tuple(n(v) for v in (
            wx - 2, wy - DRUM_H - 1, wx + ww + 2, wy, wx - 2, wx - 2, wy + wh, wx + ww + 2, wy + wh + DRUM_H + 1, wx - 2)), "#000000")
        out += '<rect fill="none" stroke="%s" stroke-width="1.3" x="%s" y="%s" width="%s" height="%s" rx="3"/>\n' % (GREY, n(wx), n(wy), n(ww), n(wh))
        out += '</g>\n'
        mid = (x - 18.5 + wx + ww) / 2
        for layer in (0, 1):
            name = NAMES[layer][i]
            w = outline_width(LABELS, LABEL_CAP, LABEL_PX, name, LABEL_TRACK)
            out += group("name_%d_%d" % (i, layer), path(outline(LABELS, LABEL_CAP, LABEL_PX, name, mid - w / 2, LABEL_Y, LABEL_TRACK), GREY), hidden=True)
    out += group("grill", path("M0,%d H480" % GRILL, stroke=GREY, width=1.4))
    return out

# ---------------------------------------------------------------- the burger's stack at rest, and every pose of each moving part
def burger():
    bottom, h = bun_bottom(BASE)
    out = group("bottom", bottom)
    rest = {}
    y = BASE - h
    heights = {}
    for name, draw in (("patty", patty), ("cheese", cheese), ("tomato", tomato)):
        poses, hs = "", []
        for k in range(POSES):
            svg, ph = draw(y, amount(k))
            poses += group("%s_%d" % (name, k), svg, hidden=k != POSES // 2)
            hs.append(ph)
        rest[name], heights[name] = y, hs
        out += group(name, poses)
        y -= hs[POSES // 2]
    y += 1
    svg, lh = lettuce(y)
    rest["lettuce"] = y
    out += group("lettuce", svg)
    y -= lh - 2
    poses, hs = "", []
    for k in range(POSES):
        svg, ph = bun_top(y, amount(k))
        poses += group("bun_%d" % k, svg, hidden=k != POSES // 2)
        hs.append(ph)
    rest["bun"], heights["bun"] = y, hs
    out += group("bun", poses)
    top = y - hs[POSES // 2]
    rest["cook"] = top - 6 - 12
    out += group("cook", cook(rest["cook"]))
    return out, rest, heights, lh


def header(rest, heights, lettuce_h):
    q = lambda v: str(round(v * 1024))
    on_page = lambda y: GRILL + (y - BASE) * SCALE
    lines = ["// Written by make_picture.py: the burger's parts at rest and each pose's height, and the dials, Q10 px on the page.",
             "#pragma once", "",
             "enum { SM_POSES = %d };" % POSES]
    for name in ("patty", "cheese", "tomato", "bun"):
        lines.append("static const int SM_%s_H[SM_POSES] = {%s};" % (name.upper(), ", ".join(q(h * SCALE) for h in heights[name])))
    lines.append("enum { SM_REST_PATTY = %s, SM_REST_CHEESE = %s, SM_REST_TOMATO = %s, SM_REST_LETTUCE = %s, SM_REST_BUN = %s, SM_REST_COOK = %s };" % (
        q(on_page(rest["patty"])), q(on_page(rest["cheese"])), q(on_page(rest["tomato"])), q(on_page(rest["lettuce"])), q(on_page(rest["bun"])), q(on_page(rest["cook"]))))
    lines.append("enum { SM_LETTUCE_H = %s, SM_LETTUCE_UP = %s, SM_COOK_GAP = %s, SM_COOK_PRESS = %s };" % (
        q((lettuce_h - 2) * SCALE), q(1 * SCALE), q(18 * SCALE), q(12 * SCALE)))
    cell = DIGITS["0"][0] * DIGIT_PX / DIGIT_CAP
    lines.append("enum { SM_DIAL_Y = %s, SM_DRUM_H = %s, SM_CELL = %s };" % (q(DIAL_Y), q(DRUM_H), q(cell)))
    lines.append("static const int SM_DIAL_X[4] = {%s};" % ", ".join(q(sx + DIAL_DX) for sx in SLOT_X))
    lines.append("enum { SM_TICKETS = %d, SM_TICKET_Y = %s };" % (len(TICKETS), q(TICKETS[0][1])))
    lines.append("static const int SM_TICKET_X[SM_TICKETS] = {%s};" % ", ".join(q(x) for x, _ in TICKETS))
    angles = [math.radians(-135 + v * 2.7) for v in range(101)]
    lines.append("static const short SM_COS[101] = {%s};" % ", ".join(str(round(math.cos(a) * 1024)) for a in angles))
    lines.append("static const short SM_SIN[101] = {%s};" % ", ".join(str(round(math.sin(a) * 1024)) for a in angles))
    return "\n".join(lines) + "\n"

def boxes(markup):
    """Each top-level part in the document's order with the box it covers at rest (whole px, its strokes in), and the
    rectangle it paints over completely where it has one."""
    opaque = {"bg": (0, 0, 480, 224), "stove": (0, GRILL + 1, 480, 224)}
    for i, sx in enumerate(SLOT_X):
        x = sx + DIAL_DX
        opaque["knob_%d" % i] = (x - 9, DIAL_Y - 9, x + 9, DIAL_Y + 9)
    out, depth, cur = [], 0, None
    for tag in re.finditer(r"<(/?)(g|path|circle|rect)\b([^>]*)>", markup):
        close, kind, attrs = tag.group(1), tag.group(2), tag.group(3)
        if kind == "g":
            if close:
                depth -= 1
                continue
            if depth == 0:
                name = re.search(r'id="([^"]+)"', attrs).group(1)
                cur = [name, 1e9, 1e9, -1e9, -1e9, "visibility=\"hidden\"" in attrs]
                out.append(cur)
            depth += 1
            continue
        assert depth > 0, "every mark sits in a named part"
        a = dict(re.findall(r'([\w-]+)="([^"]*)"', attrs))
        pad = float(a.get("stroke-width", 0)) / 2 + 1 if a.get("stroke") else 1
        pts = []
        if kind == "circle":
            cx, cy, r = float(a["cx"]), float(a["cy"]), float(a["r"])
            pts = [(cx - r, cy - r), (cx + r, cy + r)]
        elif kind == "rect":
            x, y = float(a["x"]), float(a["y"])
            pts = [(x, y), (x + float(a["width"]), y + float(a["height"]))]
        else:
            px = py = 0.0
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
    return [(name, math.floor(x0), math.floor(y0), math.ceil(x1), math.ceil(y1), hid, opaque.get(name, (0, 0, 0, 0)))
            for name, x0, y0, x1, y1, hid in out]


# The unit's own FX OFF card, copied from its lfo_popup.svg on the unit.
FX_OFF = ((404, 389), (6345, 3076))


def main():
    stack, rest, heights, lettuce_h = burger()
    # A black strip over the top rows, above everything but the FX OFF card: the spatula and arm cross the top edge, and
    # partial redraws left their old pixels stuck on the screen's top row, so nothing that moves is ever drawn there.
    lid = group("lid", '<rect fill="#000000" x="0" y="-2" width="480" height="3"/>\n')
    before = (kitchen() + stack + steam() + dials() + lid + '<g id="status_off" visibility="hidden">\n'
              '<rect x="0" y="0" width="480" height="220" fill="#000000" fill-opacity="0.8"/>\n').encode()
    after = b"</g>\n"
    stock = sum(length for _, length in FX_OFF)
    text = (b"op1f picture 2\nsize %d\nfrom tempo.svg 43996 eb050950\nfrom lfo_popup.svg 9429 c015753e\n"
            b"c 0 0 371\na %d\n" % (371 + len(before) + stock + len(after) + 7, len(before)) + before + b"\n"
            + b"".join(b"c 1 %d %d\n" % span for span in FX_OFF)
            + b"a %d\n" % len(after) + after + b"\nc 0 43989 7\n")
    with open("smash.svg.make", "wb") as f:
        f.write(text)
    parts = boxes(before.decode() + "</g>")
    parts[-1] = ("status_off", 0, 0, 480, 224, True, (0, 0, 0, 0))
    table = ["enum { SM_PARTS = %d };" % len(parts),
             "struct SmPart { const char* name; short x0, y0, x1, y1, hidden, ox0, oy0, ox1, oy1; };",
             "static const SmPart SM_PART[SM_PARTS] = {"]
    table += ['    {"%s", %d, %d, %d, %d, %d, %d, %d, %d, %d},' % (nm, x0, y0, x1, y1, hid, *op) for nm, x0, y0, x1, y1, hid, op in parts]
    table.append("};")
    with open("smash_shape.h", "w") as f:
        f.write(header(rest, heights, lettuce_h) + "\n".join(table) + "\n")
    print("wrote smash.svg.make: %d bytes of our markup, %d parts; smash_shape.h" % (len(before) + len(after), len(parts)))


if __name__ == "__main__":
    main()
