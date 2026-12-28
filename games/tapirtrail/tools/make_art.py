#!/usr/bin/env python3
"""Tapir Trail: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and tile is drawn here with games/common/tools/house_style.py. Four
parts: art_heroes.py (the tapir, its calves, the husks, the boss), art_props.py (plants, things, effects, buttons), art_land.py (the ground, the hills,
the sky), and art_worlds.py (all of that for worlds 2 to 5). Writes, in the art folder (default games/tapirtrail/art):
  sprites.png, sprites.json   every sprite, packed; where each one is, its palette, its loading group
  land.png, land2..5.png      the ground's 8x8 tiles, 16 a row (their names: art_land.tiles())
  extra2..5.png               the tiles only one world has (art_worlds.extras())
  far_*.png, mid_*.png        the hills behind, loops of 512 px
All indexed PNGs: a pixel is its place in its palette (0 clear); build_assets.py reads them as they are.

    python3 games/tapirtrail/tools/make_art.py [--out DIR] [--preview FILE.png]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
"""
import argparse
import json
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(HERE)
ROOT = os.path.abspath(os.path.join(GAME, "..", ".."))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, "games", "common", "tools"))
import art_heroes  # noqa: E402
import art_land  # noqa: E402
import art_props  # noqa: E402
import art_worlds  # noqa: E402

PALS = {}
for m in (art_heroes, art_props, art_land, art_worlds):
    PALS.update(m.PALS)
SHEET_W = 512


def indexed(cv, pal, what):
    """a canvas -> rows of palette places"""
    cols = {c: i + 1 for i, c in reversed(list(enumerate(PALS[pal])))}
    out = []
    for y in range(cv.h):
        row = []
        for x in range(cv.w):
            c = cv.p[y][x]
            if c is not None and c not in cols:
                sys.exit("%s: the colour %s at %d,%d is not in the palette %s" % (what, c, x, y, pal))
            row.append(0 if c is None else cols[c])
        out.append(row)
    return out


def save(path, rows, pal):
    im = Image.new("P", (len(rows[0]), len(rows)))
    p = [255, 0, 255]
    for c in (PALS[pal] + [(0, 0, 0)] * 15)[:15]:
        p += list(c)
    im.putpalette(p + [0] * (768 - len(p)))
    im.putdata([v for r in rows for v in r])
    im.save(path)


def write_all(out):
    os.makedirs(out, exist_ok=True)
    for name, cols in PALS.items():
        if len(cols) > 15:
            sys.exit("the palette %s has %d colours" % (name, len(cols)))
    sprites = art_heroes.sprites() + art_props.sprites() + art_worlds.sprites()        # (name, [canvases], palette, group)
    x = y = rowh = 0
    where, sheet = [], [[0] * SHEET_W for _ in range(2048)]
    for name, frames, pal, group in sprites:
        w, h = frames[0].w, frames[0].h
        if w % 8 or h % 8:
            sys.exit("%s is %d x %d: not in whole tiles" % (name, w, h))
        first = []
        for i, cv in enumerate(frames):
            if x + w > SHEET_W:
                x, y, rowh = 0, y + rowh, 0
            rows = indexed(cv, pal, "%s %d" % (name, i))
            for dy in range(h):
                sheet[y + dy][x:x + w] = rows[dy]
            first.append([x, y])
            x, rowh = x + w, max(rowh, h)
        where.append(dict(name=name, w=w, h=h, pal=pal, group=group, at=first))
    save(os.path.join(out, "sprites.png"), sheet[:y + rowh], "hero")
    with open(os.path.join(out, "sprites.json"), "w") as f:
        f.write("[\n" + ",\n".join(json.dumps(w) for w in where) + "\n]\n")
    def sheet_of(name, named, pal):                             # 8x8 tiles, 16 a row
        px = [[0] * 128 for _ in range((len(named) + 15) // 16 * 8)]
        for i, (n, t) in enumerate(named):
            r = indexed(t, pal, n)
            for dy in range(8):
                px[i // 16 * 8 + dy][i % 16 * 8:i % 16 * 8 + 8] = r[dy]
        save(os.path.join(out, name + ".png"), px, pal)

    sheet_of("land", list(zip(*art_land.tiles())), "land0")
    for k in range(1, 5):                                       # the other worlds: their ground, and what only they have
        g = list(zip(*art_worlds.ground(k)))
        if [n for n, _t in g] != art_land.tiles()[0]:
            sys.exit("world %d: its ground's tiles must have the names of art_land.tiles()" % (k + 1))
        sheet_of("land%d" % (k + 1), g, "land0")
        sheet_of("extra%d" % (k + 1), art_worlds.extras(k), "x%d" % k)
    for name, cv, pal in art_land.layers() + art_worlds.layers():
        save(os.path.join(out, name + ".png"), indexed(cv, pal, name), pal)


def preview(path, only=None):
    """every sprite four times as large, in its colours, on a mid ground"""
    sp = [s for s in art_heroes.sprites() + art_props.sprites() + art_worlds.sprites() if not only or any(o in s[0] for o in only)]
    k, W = 4, 1400
    pos, x, y, rh = [], 4, 4, 0
    for name, frames, pal, group in sp:
        for cv in frames:
            if x + cv.w * k > W:
                x, y, rh = 4, y + rh + 6, 0
            pos.append((cv, x, y))
            x, rh = x + cv.w * k + 6, max(rh, cv.h * k)
    im = Image.new("RGB", (W, y + rh + 4), (214, 190, 150))
    for cv, X, Y in pos:
        for dy in range(cv.h):
            for dx in range(cv.w):
                if cv.p[dy][dx] is not None:
                    im.paste(cv.p[dy][dx], (X + dx * k, Y + dy * k, X + dx * k + k, Y + dy * k + k))
    im.save(path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=os.path.join(GAME, "art"))
    ap.add_argument("--preview", default="")
    ap.add_argument("--only", nargs="*")
    a = ap.parse_args()
    if a.preview:
        preview(a.preview, a.only)
        return
    write_all(a.out)
    print("wrote", a.out)


if __name__ == "__main__":
    main()
