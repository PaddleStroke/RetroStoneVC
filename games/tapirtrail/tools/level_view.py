#!/usr/bin/env python3
"""Tapir Trail: a level's text as a picture, 8 px a cell, to look a whole level over (and where the checker has been).

    level_view.py LEVEL.txt OUT.png [--places FILE]      (FILE: tests/explore --places)

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
"""
import sys

from PIL import Image, ImageDraw

COL = {"#": (150, 90, 60), ":": (190, 130, 95), "-": (110, 60, 30), "=": (200, 150, 60), "^": (170, 60, 190), "v": (170, 60, 190), "o": (60, 150, 240),
       "S": (60, 50, 130), "G": (30, 130, 60), "C": (240, 110, 160), "1": (90, 50, 30), "2": (90, 50, 30), "3": (90, 50, 30), "a": (50, 170, 70), "b": (230, 60, 130),
       "m": (90, 50, 40), "D": (255, 255, 255), "U": (30, 90, 220), "g": (250, 180, 50), "H": (235, 245, 255), "V": (235, 245, 255), "B": (110, 40, 30),
       "~": (60, 170, 240), "*": (120, 210, 250), "s": (200, 150, 110), "l": (60, 190, 90), "n": (255, 200, 60), "u": (250, 180, 50), "j": (170, 160, 230),
       "[": (220, 150, 30), "]": (120, 110, 200), "%": (150, 220, 250), "|": (210, 235, 250), "d": (240, 200, 60), "!": (0, 0, 0), "k": (150, 90, 50),
       "c": (170, 60, 190), "e": (120, 90, 60), "q": (130, 80, 50), "i": (90, 190, 240), "z": (150, 110, 70)}


def rows(path):
    parts, cur, deep, on, rmin = [], None, 0, False, 0
    for ln in open(path).read().split("\n") + [""]:
        ln = ln.rstrip()
        if ln.startswith("deep="):
            deep = int(ln[5:])
        if ln.startswith("rows="):
            rmin = int(ln[5:])
        if ln.startswith("part"):
            cur, on = [], True
        elif on and ln:
            cur.append(ln)
        elif on and cur:
            parts.append(cur)
            on = False
    n = max(max(len(p) for p in parts), rmin - deep)
    out = [""] * n
    for p in parts:
        w = max(len(r) for r in p)
        for i in range(n):
            k = i - (n - len(p))
            out[i] += (p[k] if k >= 0 else "").ljust(w, ".")
    return out + [out[-1].translate({ord(c): "." for c in "^v"})] * deep


def main():
    g, K = rows(sys.argv[1]), 8
    w, h = len(g[0]), len(g)
    LINE = 130                                                  # cells a line of the picture
    n = (w + LINE - 1) // LINE
    im = Image.new("RGB", (LINE * K, n * (h + 2) * K), (250, 226, 180))
    d = ImageDraw.Draw(im)
    spot = lambda x, y: (x % LINE * K, (x // LINE * (h + 2) + y) * K)
    for y in range(h):
        for x in range(w):
            c = g[y][x]
            X, Y = spot(x, y)
            if c in COL:
                d.rectangle((X, Y, X + K - 1, Y + (2 if c in "-=" else K - 1)), fill=COL[c])
                if c in "123GCSBUDHVg":
                    d.text((X + 1, Y - 2), c, fill=(255, 255, 255) if c not in "DHV" else (0, 0, 0))
            elif c != ".":
                d.text((X + 1, Y - 2), c, fill=(200, 0, 0) if c.isalpha() else (120, 120, 120))
        for x in range(0, w, 10):
            X, Y = spot(x, 0)
            d.line((X, Y, X, Y + h * K), fill=(230, 205, 160))
    for x in range(0, w, 10):
        X, Y = spot(x, h)
        d.text((X, Y), str(x + 1), fill=(90, 60, 40))
    if "--places" in sys.argv:
        for ln in open(sys.argv[sys.argv.index("--places") + 1]):
            x, y, gr, ok = map(int, ln.split())
            X, Y = spot((x + 6) // 16, 0)
            p = (X + (x + 6) % 16 // 2, Y + (y + 7) // 2)
            if Y <= p[1] < Y + h * K:
                im.putpixel(p, (0, 120, 0) if ok else (255, 0, 0))
    im.save(sys.argv[2])


if __name__ == "__main__":
    main()
