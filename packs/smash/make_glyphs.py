"""Writes glyphs.py: the outlines of the few characters smash's page shows, from two fonts under the SIL Open Font License,
Allo (the dials' names) and Monaspace Argon (the drums' digits). Only needed when the letters change; it needs fontTools.

    python3 -I make_glyphs.py <Allo-Medium.otf> <MonaspaceArgon-Bold.otf>

Each glyph is (advance, path) in thousandths of the font's em, the baseline at y 0 and up negative, in M L C z."""

import sys

from fontTools.pens.basePen import BasePen
from fontTools.ttLib import TTFont

LABEL_CHARS = sorted(set("DOWNWARDUPWARDATTACKRELEASELOWMIDHIGHMIX"))
DIGIT_CHARS = "0123456789"


def num(v):
    s = ("%.1f" % v).rstrip("0").rstrip(".")
    return "0" if s == "-0" else s


class Outline(BasePen):
    def __init__(self, glyphs, scale):
        super().__init__(glyphs)
        self.d, self.k = [], scale

    def at(self, p):
        return "%s,%s" % (num(p[0] * self.k), num(-p[1] * self.k))

    def _moveTo(self, p):
        self.d.append("M" + self.at(p))

    def _lineTo(self, p):
        self.d.append("L" + self.at(p))

    def _curveToOne(self, a, b, c):
        self.d.append("C%s %s %s" % (self.at(a), self.at(b), self.at(c)))

    def _qCurveToOne(self, a, b):
        p0 = self._getCurrentPoint()
        c1 = (p0[0] + (a[0] - p0[0]) * 2 / 3, p0[1] + (a[1] - p0[1]) * 2 / 3)
        c2 = (b[0] + (a[0] - b[0]) * 2 / 3, b[1] + (a[1] - b[1]) * 2 / 3)
        self._curveToOne(c1, c2, b)

    def _closePath(self):
        self.d.append("z")


def outlines(file, chars):
    font = TTFont(file)
    glyphs, cmap, k = font.getGlyphSet(), font.getBestCmap(), 1000 / font["head"].unitsPerEm
    out = {}
    for c in chars:
        name = cmap[ord(c)]
        pen = Outline(glyphs, k)
        glyphs[name].draw(pen)
        out[c] = (round(glyphs[name].width * k, 1), " ".join(pen.d).replace(" z", "z"))
    cap = round(font["OS/2"].sCapHeight * k, 1)
    return cap, out


def main():
    label_cap, labels = outlines(sys.argv[1], LABEL_CHARS)
    digit_cap, digits = outlines(sys.argv[2], DIGIT_CHARS)
    with open("glyphs.py", "w") as f:
        f.write('"""Written by make_glyphs.py: outlines from Allo (Copyright 2026 Josh Puckett; portions Copyright 2016 The Inter\n'
                'Project Authors) and Monaspace Argon (Copyright GitHub), both under the SIL Open Font License 1.1."""\n\n')
        f.write("LABEL_CAP = %r\nLABELS = {\n" % label_cap)
        for c, g in labels.items():
            f.write("    %r: %r,\n" % (c, g))
        f.write("}\n\nDIGIT_CAP = %r\nDIGITS = {\n" % digit_cap)
        for c, g in digits.items():
            f.write("    %r: %r,\n" % (c, g))
        f.write("}\n")
    print("wrote glyphs.py: %d letters, %d digits" % (len(labels), len(digits)))


if __name__ == "__main__":
    main()
