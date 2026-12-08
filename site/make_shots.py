"""Writes packs/<pack>/page.png, each pack's page as its code draws it at its starting values, for its manual.
Each page test, run with a file name, writes what the page showed, moved and wrote (packs/shot.h); this applies that to the
pack's own picture and renders it in Chrome. Text a page sets goes in the base's own 5x7 font, which only stands in
for the unit's. The stock parts the unit copies in (the header and the switched-off card) are left out. Roll paints its own
page, so its test/shot.sh draws it. From the repository root: python3 -I site/make_shots.py [pack ...]"""
import json
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHROME = os.environ.get("CHROME", "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")
TESTS = {
    "flamingo": ("page_test.cpp", ["-include", "array", "-include", "algorithm"]),
    "footage": ("page_test.cpp", ["-include", "array"]),
    "hypersaw": ("svg_page_test.cpp", []),
    "laundromat": ("page_test.cpp", ["-include", "array"]),
    "pump": ("page_test.cpp", ["-include", "array"]),
    "smash": ("page_test.cpp", ["-include", "array"]),
    "soda": ("svg_page_test.cpp", []),
    "sunken": ("page_test.cpp", []),
}


def font():
    src = open(os.path.join(ROOT, "open-field", "module", "build_r6b_paint.cpp")).read()
    table = src[src.index("static const u8 FONT[GLYPHS]"):]
    table = table[:table.index("\n};")]
    rows = re.findall(r"\{((?:\s*0x[0-9a-fA-F]+,?){7})\s*\}", table)
    assert len(rows) == 95
    return [[int(v, 16) for v in re.findall(r"0x[0-9a-fA-F]+", r)] for r in rows]


def added(make):
    """The pack's own parts of its .svg.make: every `a` run, in order; the `c` runs copied from stock pictures are left out."""
    data, at, out = open(make, "rb").read(), 0, []
    while at < len(data):
        end = data.index(b"\n", at)
        line = data[at:end].decode()
        at = end + 1
        if line.startswith("a "):
            n = int(line[2:])
            out.append(data[at:at + n].decode())
            at += n
    return "".join(out)


def text_paths(body, texts, glyphs):
    """Each text set on a placeholder, in the base font at twice size, centred on the placeholder's stroke."""
    paths = []
    for part, words in texts.items():
        m = re.search(r'<g id="%s"[^>]*>\s*<path[^>]*stroke="(#\w+)"[^>]*d="M([\d.]+),([\d.]+)V([\d.]+)"' % re.escape(part), body)
        if not m:
            continue
        body = re.sub(r'(<g id="%s")' % re.escape(part), r'\1 visibility="hidden"', body, count=1)
        if not words:
            continue
        colour, x, y0, y1 = m.group(1), float(m.group(2)), float(m.group(3)), float(m.group(4))
        scale, top = 2, min(y0, y1) + (abs(y1 - y0) - 14) / 2
        left = x - (len(words) * 6 - 1) * scale / 2
        d = []
        for i, ch in enumerate(words):
            g = glyphs[ord(ch) - 0x20] if 0x20 <= ord(ch) <= 0x7e else glyphs[ord("?") - 0x20]
            for r, bits in enumerate(g):
                for b in range(5):
                    if bits & (0x10 >> b):
                        d.append("M%g,%gh%dv%dh-%dz" % (left + (i * 6 + b) * scale, top + r * scale, scale, scale, scale))
        paths.append('<path fill="%s" d="%s"/>' % (colour, "".join(d)))
    return body, "".join(paths)


def apply(body, dump):
    texts = {}
    for line in dump.splitlines():
        kind, part, rest = (line.split(" ", 2) + [""])[:3]
        tag = re.compile(r'<g id="%s"([^>]*)>' % re.escape(part))
        if kind == "show":
            body = tag.sub(lambda m: '<g id="%s"%s%s>' % (part, re.sub(r' visibility="\w+"', "", m.group(1)), "" if rest == "1" else ' visibility="hidden"'), body, count=1)
        elif kind == "move":
            m = [int(v) / 1024 for v in rest.split()]
            mat = ' transform="matrix(%g %g %g %g %g %g)"' % (m[0], m[1], m[3], m[4], m[6], m[7])
            body = tag.sub(lambda g: '<g id="%s"%s%s>' % (part, re.sub(r' transform="[^"]*"', "", g.group(1)), mat), body, count=1)
        elif kind == "text":
            texts[part] = rest
    return body, texts


def shoot(name, tmp, glyphs):
    if name == "roll":
        subprocess.run([os.path.join(ROOT, "packs", "roll", "test", "shot.sh")], check=True)
        return
    test, flags = TESTS[name]
    where = os.path.join(ROOT, "packs", name, "test")
    exe, dump = os.path.join(tmp, name), os.path.join(tmp, name + ".txt")
    subprocess.run(["clang++", "-std=c++17", "-O1", "-w", "-DNDEBUG", *flags, "-Ishim", test, "-o", exe], cwd=where, check=True)
    recipe = json.load(open(os.path.join(ROOT, "packs", name, "recipe.json")))
    starts = [str(k["start"]) for a in recipe["card"]["asks"] for k in a.get("params", [])]
    subprocess.run([exe, dump, *starts], cwd=where, check=True, stdout=subprocess.DEVNULL)
    body, texts = apply(added(os.path.join(ROOT, "packs", name, name + ".svg.make")), open(dump).read())
    body, words = text_paths(body, texts, glyphs)
    page = os.path.join(tmp, name + ".html")
    with open(page, "w") as f:
        f.write('<!doctype html><style>html,body{margin:0;background:#000}svg{display:block;width:960px;height:448px}</style>'
                '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 480 224">%s%s</svg>' % (body, words))
    out = os.path.join(ROOT, "packs", name, "page.png")
    subprocess.run([CHROME, "--headless", "--disable-gpu", "--hide-scrollbars", "--window-size=960,448",
                    "--screenshot=" + out, "file://" + page], check=True, capture_output=True)
    print("packs/%s/page.png" % name)


def main():
    names = sys.argv[1:] or ["roll", *TESTS]
    glyphs = font()
    with tempfile.TemporaryDirectory() as tmp:
        for name in names:
            shoot(name, tmp, glyphs)


if __name__ == "__main__":
    main()
