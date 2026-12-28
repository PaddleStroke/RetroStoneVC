#!/usr/bin/env python3
"""Wingcase: the code-drawn world, people and interface, in the 8BCraft house style (docs/art-direction.md).

Everything is drawn here with games/common/tools/house_style.py: no image generation, nothing downloaded.
build_assets.py imports this module and calls the functions (DESIGN.md, "Art contract"):

  ground_tile(kind, same, variant)   16x16, opaque: grass lawn path water sand cobble floor wall
  OBJECTS                            name -> Obj(w, h, group, solid, over, draw)
  SPRITES, sprite(name, frame)       people, props, icons
  PORTRAITS, portrait(name)          48x48, a palette each
  ui_tile(name), UI_TILES            8x8: cards, the dialogue box, buttons, tabs
  backdrop(name), arena(), arena_ground()
  JARS                               rear_table: the top-left pixel of the 16x16 inside each of the five jars

    python3 games/wingcase/tools/art_world.py [--out DIR] [--preview FILE] [--check]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
"""
import argparse
import collections
import math
import os
import random
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(HERE)
ROOT = os.path.abspath(os.path.join(GAME, "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "games", "common", "tools"))
import house_style as hs  # noqa: E402

Canvas = hs.Canvas
Obj = collections.namedtuple("Obj", "w h group solid over draw")
CELL = 16


# ---- drawing helpers -------------------------------------------------------------------------------------------------
def stamp(cv, x0, y0, rows, pal):
    """Pixels written as text: '.' and ' ' are left alone, '_' erases."""
    for y, row in enumerate(rows):
        for x, c in enumerate(row):
            if c == "_":
                cv.set(x0 + x, y0 + y, None)
            elif c not in ". ":
                cv.set(x0 + x, y0 + y, pal[c])


def line(cv, x0, y0, x1, y1, c, wide=1):
    n = int(max(abs(x1 - x0), abs(y1 - y0), 1) * 2)
    for i in range(n + 1):
        x, y = x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n
        cv.rect(int(math.floor(x)), int(math.floor(y)), int(math.floor(x)) + wide - 1, int(math.floor(y)), c)


def curve(cv, pts, c, wide=1):
    """A smooth line through its control points (a quadratic for 3, else straight pieces)."""
    if len(pts) == 3:
        (ax, ay), (bx, by), (dx, dy) = pts
        n = int(math.hypot(ax - bx, ay - by) + math.hypot(dx - bx, dy - by)) * 2 + 2
        for i in range(n + 1):
            t = i / n
            x = (1 - t) ** 2 * ax + 2 * t * (1 - t) * bx + t * t * dx
            y = (1 - t) ** 2 * ay + 2 * t * (1 - t) * by + t * t * dy
            cv.rect(int(x), int(y), int(x) + wide - 1, int(y), c)
    else:
        for (ax, ay), (bx, by) in zip(pts, pts[1:]):
            line(cv, ax, ay, bx, by, c, wide)


def in_poly(x, y, pts):
    r, j = False, len(pts) - 1
    for i in range(len(pts)):
        (xi, yi), (xj, yj) = pts[i], pts[j]
        if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi) + xi:
            r = not r
        j = i
    return r


def poly(cv, pts, c):
    """A filled polygon; c a colour or a function (x, y) -> colour or None."""
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    for y in range(int(min(ys)) - 1, int(max(ys)) + 2):
        for x in range(int(min(xs)) - 1, int(max(xs)) + 2):
            if in_poly(x + 0.5, y + 0.5, pts):
                k = c(x, y) if callable(c) else c
                if k is not None:
                    cv.set(x, y, k)


def disc(cv, cx, cy, rx, ry, c):
    hs.ellipse(cv, cx, cy, rx, ry, [c] * 4, flat=c)


def mirror(cv):
    """The left half, mirrored onto the right one."""
    for y in range(cv.h):
        for x in range(cv.w // 2):
            cv.p[y][cv.w - 1 - x] = cv.p[y][x]
    return cv


def under(cv, cx, cy, rx, ry, c):
    """A shadow on the ground, under what is drawn already."""
    out = Canvas(cv.w, cv.h)
    disc(out, cx, cy, rx, ry, c)
    out.paste(cv, 0, 0)
    return out


def crop(cv, x0, y0, w, h):
    out = Canvas(w, h)
    for y in range(h):
        for x in range(w):
            out.p[y][x] = cv.get(x0 + x, y0 + y)
    return out


# small leaves: what the light does on 4x4 pixels of foliage, every second row of leaves half a leaf further
LEAF = [[.10, .42, .30, -.12], [.34, .22, -.02, -.30], [.12, -.06, -.30, -.42], [-.20, -.34, -.10, .06]]


def leaf_light(x, y, amp=1.0):
    r = (y // 4) % 2
    return LEAF[y % 4][(x + 2 * r) % 4] * amp


def pick(nd, ramp, cuts=(0.55, 0.12, -0.38)):
    for cut, c in zip(cuts, ramp):
        if nd > cut:
            return c
    return ramp[len(cuts)]


def foliage(cv, clumps, ramp, centre=None, wrap=None, amp=0.55, glob=0.5, dark=None, lx=0.5):
    """A crown of leaves: clumps (cx, cy, rx, ry) from back to front, each lit from the top-left, all of them also lit
    as one ball (centre = cx, cy, rx, ry). wrap = (w, h or None): the picture repeats."""
    for cx, cy, rx, ry in clumps:
        for y in range(int(cy - ry) - 2, int(cy + ry) + 3):
            for x in range(int(cx - rx) - 2, int(cx + rx) + 3):
                dx, dy = (x + .5 - cx) / rx, (y + .5 - cy) / ry
                d = dx * dx + dy * dy
                if d > 1.0 - 0.16 * (leaf_light(x, y) < -0.2):
                    continue
                nd = -(dx * lx + dy * .75)
                if centre:
                    gx, gy = (x + .5 - centre[0]) / centre[2], (y + .5 - centre[1]) / centre[3]
                    nd = nd * (1 - glob) - (gx * lx + gy * .8) * glob * 1.2
                nd += leaf_light(x, y, amp)
                c = pick(nd, ramp)
                if dark and d > 0.80 and dy > 0.1:
                    c = dark
                X, Y = x, y
                if wrap:
                    X = x % wrap[0]
                    Y = y % wrap[1] if wrap[1] else y
                cv.set(X, Y, c)


# ---- the ground: one palette of 15 ---------------------------------------------------------------------------------------
GR = dict(g1=(180, 212, 100), g2=(144, 188, 84), g3=(108, 160, 72), g4=(60, 112, 66),      # hay meadow: light .. deep
          l1=(180, 220, 120),                                                            # the village green
          p1=(240, 220, 172), p2=(220, 190, 138), p3=(188, 146, 96), b=(120, 80, 60),   # earth, boards, paper
          w1=(72, 148, 192), w2=(48, 108, 160),                                         # the pond
          s=(168, 168, 168))
WATER_GLINT = [(200, 236, 244), (128, 196, 224), (88, 164, 204)]
GROUND_KINDS = ["grass", "lawn", "path", "water", "sand", "cobble", "floor", "wall"]
SAME = dict(n=True, e=True, s=True, w=True, ne=True, nw=True, se=True, sw=True)


def _wob(i, k):
    """How far the grass comes over a border, at pixel i of 16; the same at both ends for every k."""
    t = i / 16.0 * 2 * math.pi
    return 2.2 + 0.9 * math.sin(t + 0.6) + (0.8, -0.7)[k % 2] * math.sin(3 * t) * math.sin(t / 2)


def _inside(x, y, same, k=0, pad=0.0, radius=6.0):
    """The distance of a pixel into its own ground (< 0: the grass that grows over the border)."""
    dn = y + .5 - _wob(x, k) - pad if not same["n"] else 99.0
    ds = 15.5 - y - _wob(15 - x, k) - pad if not same["s"] else 99.0
    dw = x + .5 - _wob(15 - y, k) - pad if not same["w"] else 99.0
    de = 15.5 - x - _wob(y, k) - pad if not same["e"] else 99.0
    d = min(dn, ds, dw, de)
    for a, b in ((dn, dw), (dn, de), (ds, dw), (ds, de)):
        if a < radius and b < radius:
            d = min(d, radius - math.hypot(radius - a, radius - b))
    for v, h, o in (("n", "w", "nw"), ("n", "e", "ne"), ("s", "w", "sw"), ("s", "e", "se")):
        if same[v] and same[h] and not same[o]:
            a = (y + .5) if v == "n" else (15.5 - y)
            b = (x + .5) if h == "w" else (15.5 - x)
            d = min(d, math.hypot(max(a - .2, 0), max(b - .2, 0)) - 3.0 - pad)
    return d


def _tufts(cv, spots, lo, hi):
    for x, y, n in spots:
        if n == 1:
            cv.set(x, y, lo)
        elif n == 2:
            cv.set(x, y, hi), cv.set(x, y + 1, lo)
        elif n == 3:                                       # three blades
            cv.set(x, y, hi), cv.set(x + 2, y, hi), cv.set(x + 1, y + 1, hi), cv.set(x, y + 1, lo), cv.set(x + 2, y + 1, lo)
            cv.set(x + 1, y + 2, lo)
        elif n == 4:                                       # a leaning pair
            cv.set(x, y, hi), cv.set(x + 1, y + 1, hi), cv.set(x + 1, y + 2, lo), cv.set(x + 3, y + 1, hi), cv.set(x + 2, y + 2, lo)


GRASS_SPOTS = [[(3, 4, 3), (11, 11, 2), (13, 3, 1), (6, 13, 1)],
               [(2, 9, 4), (10, 2, 3), (12, 12, 3), (6, 5, 1), (15, 8, 1)],
               [(4, 11, 3), (12, 5, 4), (2, 3, 2), (9, 8, 1)],
               [(3, 3, 4), (9, 11, 3), (13, 6, 2)]]


def _grass(v):
    cv = Canvas(16, 16)
    cv.rect(0, 0, 15, 15, GR["g2"])
    _tufts(cv, GRASS_SPOTS[v], GR["g3"], GR["g1"])
    if v == 2:                                             # two heads of ripe grass
        for x, y in ((7, 2), (13, 11)):
            cv.set(x, y, GR["p1"]), cv.set(x, y + 1, GR["p2"]), cv.set(x, y + 2, GR["g3"])
    if v == 3:                                             # a tiny white flower
        for x, y in ((6, 7),):
            for a, b in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                cv.set(x + a, y + b, GR["p1"])
            cv.set(x, y, GR["p3"])
    return cv


def _lawn(x, y, v):
    spots = [{(4, 5), (5, 5), (12, 12)}, {(2, 11), (3, 11), (11, 4), (12, 4)}, {(7, 3), (13, 9), (14, 9)},
             {(3, 6), (10, 13), (11, 13), (13, 2)}][v]
    if (x, y) in spots:
        return GR["g1"]
    if v == 3 and (x, y) == (8, 7):
        return GR["p1"]
    return GR["l1"]


def _path(x, y, v):
    a = [((10, 11, 2),), ((6, 10, 3), (12, 3, 2)), ((2, 12, 2), (9, 6, 3)), ((5, 3, 3), (12, 9, 2), (4, 12, 1))][v]
    for px, py, n in a:
        if y == py and px <= x < px + n:
            return GR["p2"]
    if v == 2 and (x, y) in ((12, 11), (13, 11)):          # a pebble
        return GR["s"]
    if v == 2 and (x, y) in ((12, 12), (13, 12)):
        return GR["p3"]
    return GR["p1"]


def _sand(x, y, v):
    """The bank: dry earth and flat stones."""
    stones = [((3, 3, 2, 0), (12, 10, 1, 1)), ((9, 4, 3, 0), (3, 12, 1, 1)), ((5, 10, 2, 1), (13, 4, 1, 0)),
              ((4, 5, 1, 0), (11, 11, 3, 0), (13, 3, 1, 1))][v]
    for sx, sy, r, k in stones:
        dx, dy = (x - sx) / (r + .6), (y - sy) / (r * .6 + .6)
        d = dx * dx + dy * dy
        if d <= 1:
            return GR["p1"] if dx + dy * 1.4 < -0.7 else GR["s"] if not k or dy < .3 else GR["p3"]
        if dy > 0 and (dx * dx + ((y - 1 - sy) / (r * .6 + .6)) ** 2) <= 1:
            return GR["p3"]
    if (x * 7 + y * 13 + v * 5) % 41 == 0:
        return GR["p3"]
    if (x * 5 + y * 11 + v * 3) % 23 == 0:
        return GR["p1"]
    return GR["p2"]


COBBLES = [(0, 0, 5), (6, 0, 4), (11, 0, 4), (2, 4, 5), (8, 4, 5), (14, 4, 3), (0, 8, 4), (5, 8, 6), (12, 8, 3), (2, 12, 4),
           (7, 12, 4), (12, 12, 5)]


def _cobble(x, y, v):
    """Round grey stones, pale earth between them."""
    for i, (sx, sy, w) in enumerate(COBBLES):
        X, Y = (x - sx) % 16, y - sy
        if 0 <= Y < 4 and X < w:
            if Y == 3:                                    # its shadow
                return GR["p3"] if X < w - 1 else GR["p2"]
            if X in (0, w - 1) and Y == 0:
                return GR["p2"]
            if Y == 0:
                return GR["p1"] if X < w - 2 else GR["s"]
            return GR["p1"] if v and (i + v * 5) % 6 == 0 and Y == 1 else GR["s"]
    return GR["p2"]


def _floor(x, y, v):
    """Two boards of 8 px, a joint here and there."""
    r, Y = y // 8, y % 8
    if Y == 7:
        return GR["b"]
    if x == {0: (99, 99), 1: (4, 99), 2: (99, 11), 3: (99, 99)}[v][r]:
        return GR["b"]
    if Y == 0:
        return GR["p2"]
    if Y == 4 - r and (x + 7 * r + 3 * (v // 2)) % 16 < 4 and v != 1:
        return GR["p2"]
    if v == 3 and r == 1 and (x, Y) in ((9, 3), (10, 3), (8, 4), (11, 4), (9, 5), (10, 5)):
        return GR["b"]
    return GR["p3"]


def _wall(x, y, v, same):
    if not same["s"] and y >= 9:                           # the skirting board
        return {9: GR["b"], 10: GR["p2"], 11: GR["p3"], 12: GR["p3"], 13: GR["p3"], 14: GR["p3"], 15: GR["b"]}[y]
    if not same["n"] and y < 3:
        return (GR["b"], GR["p3"], GR["p2"])[y]
    if x % 8 == 0:
        return GR["p2"]
    X, Y = x % 16, (y + 0) % 16                            # a little leaf in every second stripe, turn about
    for lx, ly in ((4, 3), (12, 11)):
        if not same["s"] and ly > 6:
            continue
        a, b = X - lx, Y - ly
        if (a, b) in ((0, 0), (0, 1), (0, 3)):
            return GR["g3"]
        if (a, b) in ((-1, 0), (1, 1), (-1, 2), (0, -1), (0, 2), (-2, -1), (2, 0), (-2, 1), (1, -2)):
            return GR["g1"]
    return GR["p1"]


GLINTS = [[(2, 5, 4), (10, 12, 3)], [(6, 3, 5), (1, 11, 3), (12, 8, 2)], [(3, 9, 5), (11, 3, 3)], [(9, 6, 4), (4, 13, 3)]]


def _water(x, y, v):
    for i, (gx, gy, n) in enumerate(GLINTS[v]):
        if y == gy and gx <= x < gx + n:
            return WATER_GLINT[(i + v) % 3]
        if y == gy + 1 and gx + 1 <= x < gx + n + 2:
            return WATER_GLINT[(i + v + 1) % 3]
    return GR["w1"]


def ground_tile(kind, same=None, variant=0):
    """16x16, opaque. same: n e s w ne nw se sw -> is the neighbour the same kind; the edge goes towards grass."""
    S = dict(SAME)
    S.update(same or {})
    v = variant % 4
    if kind == "grass":
        return _grass(v)
    cv = Canvas(16, 16)
    if kind in ("floor", "wall"):
        for y in range(16):
            for x in range(16):
                c = _floor(x, y, v) if kind == "floor" else _wall(x, y, v, S)
                if kind == "floor" and not S["n"] and y < 3:
                    c = GR["b"]                            # the wall's shadow
                cv.p[y][x] = c
        return cv
    k = 0
    if not all(S.values()):
        v = 0                                             # borders: the plain ground, so that few tiles are needed
    fill = dict(lawn=_lawn, path=_path, water=_water, sand=_sand, cobble=_cobble)[kind]
    grass = Canvas(16, 16)
    grass.rect(0, 0, 15, 15, GR["g2"])
    for y in range(16):
        for x in range(16):
            d = _inside(x, y, S, k, 1.0 if kind == "water" else 0.0)
            c = fill(x, y, v)
            if kind == "water":
                dn = y - _wob(x, k) - 1 if not S["n"] else 99
                if d < 0:
                    c = GR["g3"] if d > -1.6 else GR["g2"]
                elif d < 1:
                    c = GR["g4"]
                elif dn < 4.2:                             # the bank, seen from the front
                    c = GR["b"] if dn > 3.2 else GR["p3"]
                elif d < 3.4 or dn < 6.4:
                    c = GR["w2"]
                if d < 3.2 and d > -1 and dn > 4 and (x * 5 + y * 3) % 7 == 0:
                    c = GR["g3"]
            elif d < 0:
                c = GR["g2"]
                if d > -1.2 and (x * 3 + y * 5) % 4 == 0:
                    c = GR["g3"]
            elif d < 1:
                c = {"lawn": GR["g1"], "path": GR["p2"], "sand": GR["p3"], "cobble": GR["g3"]}[kind]
                if kind == "path" and not S["n"] and y < 5:
                    c = GR["p3"]
                if kind == "lawn" and not S["s"] and y > 10:
                    c = GR["g3"]
            cv.p[y][x] = c
    return cv


# ---- group a: plants ------------------------------------------------------------------------------------------------------
PA = dict(o=(28, 60, 52), g1=(188, 220, 96), g2=(124, 180, 72), g3=(72, 136, 64), g4=(40, 92, 60),
          W=(255, 252, 240), w=(208, 220, 208), y=(252, 212, 64), n=(216, 140, 44), P=(255, 188, 204), p=(236, 104, 156),
          V=(180, 108, 208), v=(108, 64, 156), r=(228, 60, 52), c=(248, 228, 168))
LEAVES = [PA["g1"], PA["g2"], PA["g3"], PA["g4"]]


def _blade(cv, x, y0, y1, lean, lo, hi):
    """A blade of grass from the ground up, its tip light."""
    n = y1 - y0
    for i in range(n + 1):
        t = i / max(1, n)
        X = int(round(x + lean * t * t))
        cv.set(X % cv.w, y1 - i, hi if t > 0.6 else lo)


def longgrass():
    """Hay up to the knee: the lower half is thick, the ripe tops stand free."""
    cv = Canvas(16, 16)
    tops = [9, 7, 10, 6, 8, 9, 5, 9, 7, 10, 6, 8, 10, 7, 9, 6]
    for x in range(16):
        for y in range(tops[x] + 1, 16):
            k = (x * 5 + y // 5 * 3) % 7
            c = PA["g1"] if (k in (0, 3) and y < 12) or y < tops[x] + 3 else PA["g2"] if y < 13 or k > 3 else PA["g3"]
            if y > 13 and k % 2 == 0:
                c = PA["g3"] if y == 14 else PA["g4"]
            cv.set(x, y, c)
    for x in (0, 2, 4, 7, 9, 12, 14):                      # the dark between the blades
        for y in range(tops[x] + 3, 13, 1):
            if (x + y) % 5 < 3:
                cv.set(x, y, PA["g3"])
    for x in (3, 6, 10, 15):                               # ears
        t = tops[x]
        cv.rect(x, t - 1, x, t + 3, PA["c"]), cv.set((x + 1) % 16, t, PA["n"]), cv.set((x + 1) % 16, t + 2, PA["n"]), cv.set(x, t + 4, PA["n"])
    return cv


def _base(cv, cx, y, r, seed=1, tall=5):
    """A tuft of leaves at a plant's foot."""
    rnd = random.Random(seed)
    for i in range(-r, r + 1):
        h = max(2, tall - abs(i) * tall // (r + 2) + rnd.randrange(2))
        for k in range(h):
            x = cx + i + (0 if k < h - 2 else (1 if i > 0 else -1 if i < 0 else 0))
            cv.set(x, y - k, PA["g3"] if k < h - 2 else PA["g2"] if i % 2 else PA["g1"])


DAISY = [".WW.", "WyyW", "WnyW", ".ww."]
DAISY5 = [".W.W.", "WWyWW", ".yyn.", "WWnWw", ".w.w."]
POPPY = [".rrr.", "rPrrr", "rrorr", ".rrr."]
POPPY2 = ["rr.rr", "rPrrr", "rroor", ".rrr."]
KNAP = ["p.V.p", ".pVp.", "pVPVp", ".vVv.", "..g.."]
CLOV = [".pPp.", "PpPpP", "pPpPp", ".pvp."]
TREF = [".yy.", "ycyy", "yynn", ".nn."]
THYM = [".Vp", "VPV", "vVv"]


def _flowers(kind, spots, base, stems=True, out=True):
    cv = Canvas(16, 16)
    for b in base:
        _base(cv, *b)
    pal = dict(PA, g=PA["g3"])
    if stems:
        for x, y, art in spots:
            line(cv, x + len(art[0]) // 2, y + 3, x + len(art[0]) // 2, 14, PA["g3"])
    for x, y, art in spots:
        stamp(cv, x, y, art, pal)
    if out:
        cv.outline(PA["g4"])
    return cv


def daisies():
    return _flowers("daisies", [(9, 2, DAISY5), (2, 4, DAISY5), (7, 8, DAISY5)], [(8, 14, 5, 3, 4)])


def poppies():
    return _flowers("poppies", [(9, 2, POPPY), (1, 4, POPPY2), (7, 8, POPPY2)], [(8, 14, 5, 4, 4)])


def knapweed():
    return _flowers("knapweed", [(9, 1, KNAP), (2, 3, KNAP), (7, 7, KNAP)], [(8, 14, 5, 5, 4)])


def clover():
    cv = Canvas(16, 16)
    for x, y in ((2, 10), (6, 12), (10, 12), (12, 9), (7, 8), (3, 13), (13, 13)):     # leaves in threes
        for a, b in ((0, 0), (1, 0), (0, 1), (1, 1), (-1, 1), (2, 1), (0, -1), (1, -1)):
            cv.set(x + a, y + b, PA["g2"] if (a, b) != (0, 0) else PA["g1"])
        cv.set(x, y + 1, PA["g3"]), cv.set(x + 1, y + 1, PA["g3"])
    pal = dict(PA)
    for x, y in ((9, 2), (2, 4), (7, 7)):
        line(cv, x + 2, y + 3, x + 2, 13, PA["g3"])
        stamp(cv, x, y, CLOV, pal)
    cv.outline(PA["g4"])
    return cv


def trefoil():
    cv = Canvas(16, 16)
    for x, y in ((3, 10), (7, 12), (11, 10), (5, 13), (12, 13), (8, 8)):
        disc(cv, x + .5, y + .5, 2.2, 1.5, PA["g3"]), cv.set(x, y, PA["g2"]), cv.set(x + 1, y - 1, PA["g1"])
    for x, y in ((9, 5), (2, 7), (7, 9), (12, 9), (5, 4)):
        stamp(cv, x - 1, y, TREF, PA)
    cv.outline(PA["g4"])
    return cv


def thyme():
    cv = Canvas(16, 16)
    disc(cv, 8, 11, 6.6, 3.4, PA["g3"])
    for x, y in ((3, 11), (6, 13), (10, 13), (12, 10), (8, 10), (5, 9)):
        cv.set(x, y, PA["g2"]), cv.set(x + 1, y, PA["g1"])
    for x, y in ((3, 7), (7, 6), (11, 7), (5, 10), (9, 10)):
        stamp(cv, x - 1, y - 1, THYM, PA)
    cv.outline(PA["g4"])
    return cv


def hogweed():
    """White umbels on tall ribbed stems."""
    cv = Canvas(16, 32)
    _base(cv, 8, 30, 5, 7, 6)
    for x, y, r in ((8, 6, 6), (4, 15, 3.4), (12, 17, 3)):
        line(cv, 8, 28, 8 if r > 5 else (6 if x < 8 else 9), 22, PA["g3"])
        curve(cv, [(7 if x < 8 else 8, 24), (x if r < 5 else 8, 20), (x, y + 1)], PA["g2"] if r > 5 else PA["g3"])
        if r > 5:
            for a in (-4, -2, 2, 4):                      # the umbel's rays
                line(cv, x, y + 5, x + a, y + 2, PA["g3"])
            line(cv, x, y, x, 28, PA["g2"]), line(cv, x + 1, y + 4, x + 1, 28, PA["g3"])
        disc(cv, x, y, r, r * .46, PA["W"])
        for i in range(int(-r), int(r) + 1):
            if i % 2 == 0:
                cv.set(int(x + i), int(y + r * .46 * (1 - (i / (r + 1)) ** 2)), PA["w"])
                cv.set(int(x + i) + 1, int(y - 1), PA["w"]) if r > 5 else None
    for x, y in ((4, 24.5), (12, 26)):                    # big cut leaves
        disc(cv, x, y, 3.2, 2.2, PA["g3"]), disc(cv, x, y - .8, 2.6, 1.3, PA["g2"]), cv.set(int(x) - 1, int(y) - 2, PA["g1"]), cv.set(int(x), int(y) + 1, PA["g4"])
    cv.outline(PA["g4"])
    return cv


NETTLE = """

.......GG
..GGg.GggG.GGg
.GgggGggmmggggm
.ggGgggmmggggmm
..gm.g.gm.m.gm
...m...gm...m
..GGg.GgmG.GGg
.GgggGggmmggggm
.ggGgggmmggggmm
..gm.g.gm.m.gm
...m...gm...m
..GGg.GgmG.GGg
.GgggGggmmggggm
..gm..mgmm..mm

"""


def nettle(fly=False):
    """Toothed leaves in pairs on one strong stem, their tips hanging."""
    cv = Canvas(16, 16)
    stamp(cv, 0, 0, _rows(NETTLE), dict(G=PA["g1"], g=PA["g2"], m=PA["g3"]))
    cv.outline(PA["o"])
    if fly:                                                # greenfly on the stem and the young leaves
        for x, y in ((7, 2), (8, 5), (7, 7), (8, 10), (3, 4), (11, 4), (4, 9), (12, 9), (7, 12), (3, 13), (11, 13)):
            cv.set(x, y, PA["c"]), cv.set(x + 1, y, PA["y"]), cv.set(x + 1, y + 1, PA["o"])
    return cv


def willowherb():
    """A tall spire of pink flowers, a younger one beside it."""
    cv = Canvas(16, 32)
    _base(cv, 8, 30, 4, 9, 4)
    for x, top, n, bot in ((3, 13, 8, 30), (13, 11, 9, 30), (8, 1, 15, 30)):
        line(cv, x, top, x, bot, PA["g3"])
        for y in range(top + n + 2, 28, 3):               # narrow leaves, going up
            for s_ in (-1, 1):
                cv.set(x + s_, y, PA["g2"]), cv.set(x + s_ * 2, y - 1, PA["g1"] if s_ < 0 else PA["g2"])
                if x == 8:
                    cv.set(x + s_ * 3, y - 2, PA["g1"] if s_ < 0 else PA["g2"])
        cv.set(x, top, PA["V"]), cv.set(x, top + 1, PA["V"])
        for i in range(2, n, 2):                          # flowers in pairs, bigger lower down
            w = 1 if i < n * .4 else 2 if i < n * .8 or x != 8 else 3
            y = top + i
            cv.rect(x - w, y, x + w, y + 1, PA["p"]), cv.rect(x - w, y, x - w + (w > 1), y, PA["P"]), cv.set(x + w, y + 1, PA["V"])
            cv.set(x - w, y + 1, None if w > 1 else PA["p"]), cv.set(x, y + 1, PA["V"])
    cv.outline(PA["g4"])
    return cv


def reeds():
    cv = Canvas(16, 32)
    for x, top, lean in ((13, 9, 1), (1, 13, -1), (10, 4, 2), (4, 6, -1), (7, 9, 0), (12, 16, 2), (3, 18, -2), (8, 17, 1)):
        n = 30 - top
        for k in range(n + 1):
            t = k / n
            X = int(round(x + lean * t * t * 1.6))
            cv.set(X, 30 - k, PA["g1"] if t > .6 else PA["g2"])
            if t < .8:
                cv.set(X + 1, 30 - k, PA["g3"])
    for x, y in ((5, 1), (11, 0)):                         # bulrushes
        line(cv, x, y + 8, x, 28, PA["g2"])
        cv.rect(x, y + 3, x + 1, y + 8, PA["n"]), cv.rect(x + 1, y + 4, x + 1, y + 8, PA["r"]), cv.rect(x, y + 1, x, y + 2, PA["c"])
    cv.rect(2, 29, 14, 30, PA["g3"])
    cv.outline(PA["o"])
    return cv


def lily():
    cv = Canvas(16, 16)
    for cx, cy, rx, ry, a in ((5, 9, 4.6, 3.4, 0.5), (11, 11, 4.2, 3.0, 2.4)):
        for y in range(16):
            for x in range(16):
                dx, dy = (x + .5 - cx) / rx, (y + .5 - cy) / ry
                if dx * dx + dy * dy <= 1 and not (abs(math.atan2(dy, dx) - a) < .32 and dx * dx + dy * dy > .1):
                    cv.set(x, y, PA["g1"] if dx + dy < -.7 else PA["g2"] if dx + dy < .45 else PA["g3"])
    cv.outline(PA["g4"])
    stamp(cv, 6, 3, ["..W..", "PWWWP", "WPyPW", ".PWp."], PA)
    return cv


def _round_bush(w, h, clumps, centre):
    cv = Canvas(w, h)
    foliage(cv, clumps, LEAVES, centre, amp=.5, glob=.45, dark=PA["g4"], lx=.12)
    return mirror(cv)


ROSE = [".pp.", "pPPp", "pPpp", ".pr."]
ROSE_W = [".PP.", "PWWP", "PWPP", ".Pp."]


def roses():
    cv = _round_bush(32, 32, [(10, 11, 8, 7), (21, 10, 9, 7.5), (7, 20, 6.5, 7), (25, 20, 6.5, 7), (16, 20, 10, 9)],
                     (16, 17, 15, 14))
    cv = under(cv, 16, 28.5, 12, 2.4, PA["g4"])
    cv.outline(PA["o"])
    for i, (x, y) in enumerate(((10, 5), (4, 12), (11, 14), (6, 20), (12, 23))):
        stamp(cv, x - 1, y, ROSE if i % 3 != 2 else ROSE_W, PA)
        cv.set(x + 3, y + 3, PA["g4"]), cv.set(x, y + 4, PA["g4"])
    return mirror(cv)


def buddleia():
    """Arching shoots, each with its long purple spike."""
    cv = _round_bush(32, 32, [(11, 15, 7.5, 6), (21, 14, 8, 6), (8, 22, 6.5, 6.5), (24, 22, 6.5, 6.5), (16, 21, 9, 8)], (16, 19, 14, 12))
    cv = under(cv, 16, 28.5, 12, 2.4, PA["g4"])
    spikes = [((16, 13), (16, 7), (16, 1)), ((10, 14), (9, 8), (6, 4)), ((22, 14), (23, 8), (26, 4)), ((7, 20), (4, 15), (2, 12)),
              ((25, 20), (28, 15), (30, 12)), ((13, 22), (12, 18), (10, 13)), ((20, 23), (20, 18), (22, 13))]
    cones = Canvas(32, 32)
    for a, b, c in spikes:
        n = 14
        for i in range(n + 1):
            t = i / n
            x = (1 - t) ** 2 * a[0] + 2 * t * (1 - t) * b[0] + t * t * c[0]
            y = (1 - t) ** 2 * a[1] + 2 * t * (1 - t) * b[1] + t * t * c[1]
            r = 1.9 * (1 - t) + .6
            for Y in range(int(y - r), int(y + r) + 1):
                for X in range(int(x - r), int(x + r) + 1):
                    if math.hypot(X + .5 - x, Y + .5 - y) <= r + .2:
                        k = (X * 3 + Y * 5) % 7
                        cones.set(X, Y, PA["P"] if k == 0 and X <= x else PA["v"] if X > x + .6 or k == 3 else PA["V"])
    cones.outline(PA["o"])
    cv.outline(PA["o"])
    cv.paste(cones, 0, 0)
    return mirror(cv)


def _hedge_run():
    """Three cells of clipped hedge that repeat: hedge_m is one of them."""
    cv = Canvas(16, 32)
    cl = [(3, 8, 6, 6), (11, 9.5, 6.5, 6), (15, 15, 6, 6), (7, 17, 6.5, 6), (2, 23, 6, 6), (11, 24, 6.5, 6)]
    for cx, cy, rx, ry in cl:
        foliage(cv, [(cx, cy, rx, ry)], LEAVES, (cx, 15, 40, 14), wrap=(16, None), amp=.5, glob=.45, dark=PA["g4"])
    for x in range(16):
        cv.set(x, 29, PA["g4"]), cv.set(x, 30, PA["g4"]), cv.set(x, 31, PA["o"])
        for y in range(28, 31):
            if cv.get(x, y) is None or (y == 28 and x % 3 == 0):
                cv.set(x, y, PA["g4"])
        for y in range(32):                               # the outline of its top
            if cv.get(x, y) is not None:
                cv.set(x, y - 1, PA["o"])
                break
    return cv


def hedge_m():
    return _hedge_run()


def hedge_l():
    cv = _hedge_run()
    for y in range(32):                                   # the round end
        t = (y - 16) / 15.0
        cut = int(1.5 + 6 * abs(t) ** 3)
        for x in range(cut + 1):
            if cv.get(x, y) is not None:
                cv.set(x, y, PA["o"] if x == cut else None)
        if cv.get(cut + 1, y) in (PA["g3"],) and y < 24:
            cv.set(cut + 1, y, PA["g2"])
    return cv


def hedge_r():
    return hs.flip_h(hedge_l())


def bramble():
    cv = _hedge_run()
    for x, y in ((3, 8), (11, 6), (7, 16), (13, 21), (2, 24)):       # ripe and unripe berries
        ripe = (x + y) % 2 == 1
        c, h = (PA["v"], PA["V"]) if ripe else (PA["r"], PA["P"])
        cv.rect(x, y, x + 2, y + 2, c), cv.set(x, y, h), cv.set(x + 2, y + 2, PA["o"]), cv.set(x + 1, y + 3, PA["o"]), cv.set(x + 1, y - 1, PA["g1"])
    for x, y in ((8, 11), (12, 14), (4, 19)):
        stamp(cv, x - 1, y - 1, [".W.", "WcW", ".w."], PA)
    return cv


def honeysuckle():
    cv = _hedge_run()
    art = ["c.c.c", "ccWcc", ".pcp.", ".ppp.", "..p.."]
    for x, y in ((1, 5), (9, 8), (3, 14), (10, 18), (2, 23)):
        stamp(cv, x, y, art, PA)
        cv.set(x + 1, y + 4, PA["o"]), cv.set(x + 3, y + 4, PA["o"])
    return cv


# ---- group b: trees, wood, stone ----------------------------------------------------------------------------------------------
PB = dict(o=(32, 44, 52), g1=(168, 208, 88), g2=(104, 164, 72), g3=(60, 120, 68), g4=(36, 80, 64),
          k1=(204, 156, 104), k2=(156, 108, 72), k3=(112, 72, 56), k4=(68, 44, 48),
          c=(240, 208, 152), W=(244, 240, 228), s1=(200, 204, 200), s2=(148, 156, 160), s3=(96, 104, 120),
          sh=(80, 128, 68))
CROWN = [PB["g1"], PB["g2"], PB["g3"], PB["g4"]]
BARK = [PB["k1"], PB["k2"], PB["k3"], PB["k4"]]


def _trunk(cv, cx, y0, y1, r, flare=2.5, white=False):
    ramp = BARK if not white else [PB["W"], PB["W"], PB["s1"], PB["s2"]]
    for y in range(y0, y1 + 1):
        t = max(0.0, (y - (y1 - 5)) / 5.0)
        R = r + flare * t * t
        for x in range(int(cx - R), int(cx + R) + 1):
            f = (x + .5 - (cx - R)) / (2 * R)
            c = ramp[0] if f < .22 else ramp[1] if f < .55 else ramp[2] if f < .85 else ramp[3]
            if not white and (x * 5 + (y // 3) * 3) % 7 == 0 and .15 < f < .9:
                c = ramp[2] if f < .55 else ramp[3]
            if white and (y * 7 + (x // 3) * 5) % 11 == 0:
                c = PB["s3"] if f < .8 else PB["o"]
            cv.set(x, y, c)


def _crown(cv, clumps, ramp, centre, amp, dark):
    """A crown whose right half is the mirror of its left one: half the tiles."""
    c = Canvas(cv.w, cv.h)
    foliage(c, clumps, ramp, centre, amp=amp, glob=.64, dark=dark, lx=.12)
    cv.paste(mirror(c), 0, 0)


def tree():
    cv = Canvas(48, 64)
    _trunk(cv, 24, 40, 60, 4.2)
    cl = [(24, 9, 11, 8), (13, 14, 10, 8), (35, 14, 10, 8), (8, 25, 7.5, 8), (40, 25, 7.5, 8), (24, 19, 12, 9), (16, 26, 9.5, 8), (32, 26, 9.5, 8), (13, 34, 9, 7.5), (35, 34, 9, 7.5),
          (24, 36, 11, 8.5)]
    _crown(cv, cl, CROWN, (24, 23, 25, 23), .5, PB["g4"])
    for x in range(20, 29):
        if cv.get(x, 45) in BARK:
            cv.set(x, 45, PB["k4"])
        if cv.get(x, 46) in BARK and x > 21:
            cv.set(x, 46, PB["k3"])
    cv = under(cv, 25, 60, 11, 2.6, PB["sh"])
    _outline_not(cv, PB["o"], PB["sh"])
    return cv


def _outline_not(cv, c, sh):
    """The outline of the drawing, not of its shadow sh."""
    add = []
    for y in range(cv.h):
        for x in range(cv.w):
            if cv.p[y][x] not in (None, sh):
                continue
            if any(cv.get(x + a, y + b) not in (None, sh, c) for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                add.append((x, y))
    for x, y in add:
        cv.p[y][x] = c


def birch():
    cv = Canvas(32, 64)
    _trunk(cv, 16, 24, 60, 2.4, 1.6, True)
    cl = [(16, 9, 8, 7.5), (9.5, 18, 8, 7.5), (22.5, 18, 8, 7.5), (16, 27, 9, 7), (8, 31, 6, 6), (24, 31, 6, 6), (16, 36, 6.5, 5)]
    _crown(cv, cl, [PB["g1"], PB["g1"], PB["g2"], PB["g3"]], (16, 21, 16, 20), .7, PB["g3"])
    cv = under(cv, 17, 60, 8, 2.2, PB["sh"])
    _outline_not(cv, PB["o"], PB["sh"])
    return cv


def tree_small():
    cv = Canvas(32, 48)
    _trunk(cv, 16, 30, 44, 2.8, 2)
    _crown(cv, [(16, 8, 9, 7), (9, 16, 8, 7.5), (23, 16, 8, 7.5), (16, 24, 10, 8)], CROWN, (16, 16, 16, 16), .5, PB["g4"])
    cv = under(cv, 17, 44, 8, 2.2, PB["sh"])
    _outline_not(cv, PB["o"], PB["sh"])
    return cv


def wood():
    """The map's border: crowns that repeat both ways."""
    cv = Canvas(32, 32)
    cv.rect(0, 0, 31, 31, PB["o"])
    for cx, cy in ((8, 8), (24, 8), (0, 24), (16, 24)):
        c = (cx, cy, 11, 10.5)
        foliage(cv, [(cx - 4, cy - 2, 6, 6), (cx + 4, cy - 2, 6, 6), (cx, cy - 4, 7, 6), (cx, cy + 3, 7.5, 6)],
                CROWN, c, wrap=(32, 32), amp=.45, glob=.55, dark=PB["g4"])
    return cv


def old_oak():
    """Very old, very wide, hollow: the stag beetles' house."""
    cv = Canvas(96, 112)
    # the trunk: broad, its roots spreading
    for y in range(52, 107):
        t = (y - 52) / 54.0
        R = 15 + 3 * (1 - t) ** 3 + 12 * max(0, (t - .62) / .38) ** 2.2
        for x in range(48 - int(R), 48 + int(R)):
            f = (x + .5 - (48 - R)) / (2 * R)
            c = BARK[0] if f < .14 else BARK[1] if f < .5 else BARK[2] if f < .84 else BARK[3]
            w = math.sin((x - 48) * (1.15 - t * .35) + math.sin(y * .22) * 1.3)      # deep furrows
            if w > .72:
                c = BARK[min(3, BARK.index(c) + 1)]
            elif w < -.9 and f < .8:
                c = BARK[max(0, BARK.index(c) - 1)]
            cv.set(x, y, c)
    for s in (-1, 1):                                     # two great limbs into the crown
        for i in range(24):
            x = 48 + s * (9 + i * .9)
            for k in range(-4, 5 - i // 7):
                cv.set(int(x + k * .8), int(62 - i * .9), BARK[1] if k < 0 else BARK[2])
    # its roots, between them the ground
    for x0, w in ((26, 5), (38, 4), (54, 4), (66, 5)):
        for i in range(w):
            for y in range(107 - (w - abs(i * 2 - w + 1)) // 1, 108):
                cv.set(x0 + i, y, None)
    # the hollow: an arch one could stand in
    for y in range(66, 104):
        for x in range(36, 62):
            dx, dy = (x + .5 - 48.5) / 8.4, (y + .5 - 84) / 17.0
            if y > 84:
                dy *= .55
            d = dx * dx + dy * dy
            if d < 1.42 and y < 103:
                cv.set(x, y, PB["k1"] if dx < 0 and dy < .4 else PB["k2"])
            if d < 1.0 and y < 103:
                cv.set(x, y, PB["o"] if d < .82 or dx < 0 else PB["k4"])
    for x, y in ((45, 98), (46, 99), (50, 97), (52, 99), (48, 100), (44, 101), (54, 101), (50, 101), (47, 102), (52, 102)):   # rotten wood
        cv.set(x, y, PB["k2"]), cv.set(x + 1, y, PB["k3"])
    mirror(cv)
    # a bracket fungus, moss on the shoulder
    for x, y, w in ((58, 76, 5), (60, 82, 4)):
        cv.rect(x, y, x + w, y, PB["c"]), cv.rect(x, y + 1, x + w, y + 1, PB["k1"]), cv.rect(x + 1, y + 2, x + w - 1, y + 2, PB["k4"])
    for x, y, w in ((29, 98, 6), (25, 102, 5), (60, 98, 6), (65, 102, 5)):
        cv.rect(x, y, x + w, y, PB["g2"]), cv.rect(x + 1, y + 1, x + w - 1, y + 1, PB["g3"]), cv.set(x + 1, y, PB["g1"])
    cl = [(48, 11, 17, 10), (28, 15, 15, 11), (68, 15, 15, 11), (13, 28, 11.5, 11), (83, 28, 11.5, 11), (38, 22, 14, 10), (60, 22, 14, 10),
          (11, 43, 10, 9.5), (85, 43, 10, 9.5), (27, 37, 14, 11), (69, 37, 14, 11), (48, 36, 15, 11), (22, 52, 11, 8), (74, 52, 11, 8),
          (38, 51, 12, 8.5), (58, 51, 12, 8.5)]
    _crown(cv, cl, CROWN, (48, 31, 49, 34), .5, PB["g4"])
    cv = under(cv, 50, 106, 34, 4, PB["sh"])
    _outline_not(cv, PB["o"], PB["sh"])
    return cv


def _cut_end(cv, cx, cy, r):
    disc(cv, cx, cy, r, r, PB["c"])
    for y in range(int(cy - r), int(cy + r) + 1):
        for x in range(int(cx - r), int(cx + r) + 1):
            d = math.hypot(x + .5 - cx, y + .5 - cy)
            if d <= r and (r - d < 1.0 or .3 * r < d < .3 * r + .9):
                cv.set(x, y, PB["k2"] if r - d < 1 else PB["k1"])


def logs():
    """Three trunks, one on the other two."""
    cv = Canvas(48, 32)
    for y, x0, x1 in ((21, 5, 43), (13, 5, 43)):
        y += 3
        hs.capsule(cv, x0, y, x1, y, 4.4, BARK)
        for x in range(x0 + 7, x1, 8):
            cv.rect(x, y - 1, x + 3, y - 1, PB["k3"]), cv.rect(x + 3, y + 1, x + 6, y + 1, PB["k4"])
        _cut_end(cv, x0, y, 4.3)
        cv.rect(x0 - 2, y + 4, x1 + 2, y + 4, PB["k4"])
    y = 8
    hs.capsule(cv, 13, y, 35, y, 4.4, BARK)
    for x in range(20, 35, 8):
        cv.rect(x, y - 1, x + 3, y - 1, PB["k3"]), cv.rect(x + 3, y + 1, x + 6, y + 1, PB["k4"])
    _cut_end(cv, 13, y, 4.3)
    cv.rect(11, y + 4, 37, y + 4, PB["k4"])
    for x, y in ((22, 4), (23, 4), (24, 5), (38, 12), (39, 12)):
        cv.set(x, y, PB["g2"]), cv.set(x + 1, y, PB["g1"]), cv.set(x, y + 1, PB["g3"])
    cv = under(cv, 24, 28.6, 21, 2, PB["sh"])
    _outline_not(cv, PB["o"], PB["sh"])
    return cv


def stump():
    cv = Canvas(16, 16)
    for y in range(6, 15):
        for x in range(2, 14):
            if x in (2, 13) and y > 12:
                continue
            f = (x - 2) / 11
            cv.set(x, y, BARK[0] if f < .15 else BARK[1] if f < .5 else BARK[2] if f < .85 else BARK[3])
    for x in (5, 8, 11):
        cv.rect(x, 9, x, 13, PB["k4"] if x > 6 else PB["k3"])
    disc(cv, 8, 5.5, 6, 3.4, PB["c"])
    for x, y in ((5, 5), (6, 4), (7, 4), (8, 4), (9, 4), (10, 5), (9, 6), (8, 7), (7, 7), (6, 6)):
        cv.set(x, y, PB["k1"])
    cv.set(8, 5, PB["k2"])
    cv = under(cv, 8.5, 14.2, 7, 1.6, PB["sh"])
    _outline_not(cv, PB["o"], PB["sh"])
    return cv


STONE = [PB["W"], PB["s1"], PB["s2"], PB["s3"]]


def stone():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 10.6, 6.6, 3.8, [PB["s3"]] * 4)
    hs.ellipse(cv, 8, 9, 6.6, 3.8, [PB["s1"], PB["s1"], PB["s2"], PB["s2"]])
    cv.rect(4, 7, 6, 7, PB["W"]), cv.set(10, 9, PB["s3"]), cv.set(11, 9, PB["s3"]), cv.set(9, 10, PB["s3"]), cv.set(5, 10, PB["g2"]), cv.set(6, 10, PB["g2"])
    _outline_not(cv, PB["o"], PB["sh"])
    return cv


def stone_up():
    """Turned over: it leans, and its bed of damp earth is open."""
    cv = Canvas(16, 16)
    disc(cv, 6, 11.6, 5.4, 3, PB["k3"]), disc(cv, 6, 12, 4.4, 2.2, PB["k4"])
    for x, y in ((4, 12), (7, 11), (8, 13)):
        cv.set(x, y, PB["k2"])
    hs.ellipse(cv, 11, 6.4, 3.6, 5.6, [PB["s1"], PB["s2"], PB["s2"], PB["s3"]])
    cv.rect(12, 4, 13, 9, PB["s3"]), cv.set(9, 4, PB["W"]), cv.set(9, 5, PB["W"]), cv.set(10, 10, PB["k2"]), cv.set(11, 10, PB["k2"])
    _outline_not(cv, PB["o"], PB["sh"])
    return cv


def rock():
    cv = Canvas(32, 32)
    poly(cv, [(3, 27), (2, 18), (7, 9), (15, 4), (23, 6), (29, 14), (30, 24), (28, 28)], PB["s2"])
    poly(cv, [(3, 24), (3, 18), (8, 10), (15, 5), (18, 12), (13, 20), (8, 27)], PB["s1"])
    poly(cv, [(15, 5), (23, 7), (26, 12), (18, 12)], PB["W"])
    poly(cv, [(8, 10), (15, 5), (17, 11), (11, 13)], PB["W"])
    poly(cv, [(20, 28), (22, 18), (28, 13), (30, 24), (28, 28)], PB["s3"])
    line(cv, 18, 12, 14, 19, PB["s3"]), line(cv, 14, 19, 16, 25, PB["s3"])
    for x, y, w in ((5, 23, 5), (12, 26, 7), (22, 25, 5), (9, 12, 3)):
        cv.rect(x, y, x + w, y, PB["g2"]), cv.rect(x + 1, y + 1, x + w - 1, y + 1, PB["g3"]), cv.set(x + 1, y, PB["g1"])
    cv = under(cv, 17, 28, 14, 2.4, PB["sh"])
    _outline_not(cv, PB["o"], PB["sh"])
    return cv


# ---- group c: what people built ---------------------------------------------------------------------------------------------------
PC = dict(o=(40, 26, 48), r1=(255, 184, 128), r2=(224, 96, 56), r3=(172, 52, 44), r4=(112, 32, 48),     # the station's wing cases
          c1=(252, 240, 212), c2=(228, 200, 160), t1=(172, 120, 76), t2=(108, 68, 56),                  # plaster, timber
          b1=(120, 152, 184), b2=(72, 96, 136), y=(255, 220, 112), g=(92, 148, 96), s=(172, 176, 184), sh=(80, 128, 68))
WING = [PC["r1"], PC["r2"], PC["r3"], PC["r4"]]


def _window(cv, x, y, w=8, h=8, frame=None):
    """Lit panes and their cross, a sill."""
    f = frame or PC["t2"]
    cv.rect(x - 1, y - 1, x + w, y + h, f)
    cv.rect(x, y, x + w - 1, y + h - 1, PC["b1"])
    cv.rect(x, y, x + w - 1, y + h // 2 - 1, PC["b1"])
    for i in range(min(w, h) - 2):
        cv.set(x + i, y + h - 3 - i, PC["c1"])
    cv.rect(x + w // 2 - 1, y, x + w // 2, y + h - 1, PC["c1"]) if w > 7 else None
    cv.rect(x, y + h // 2, x + w - 1, y + h // 2, PC["c1"])
    cv.rect(x - 2, y + h + 1, x + w + 1, y + h + 1, PC["c2"])


def _round_window(cv, cx, cy, r, lit=True):
    disc(cv, cx, cy, r + 1.6, r + 1.6, PC["t1"])
    disc(cv, cx, cy, r, r, PC["y"] if lit else PC["b1"])
    cv.rect(int(cx - r), int(cy) - 1, int(cx + r) - 1, int(cy) - 1, PC["t1"]) if r > 3.4 else None
    cv.rect(int(cx) - 1, int(cy - r), int(cx) - 1, int(cy + r) - 1, PC["t1"]) if r > 3.4 else None
    cv.set(int(cx - r * .5), int(cy - r * .5) - (r > 3.4), PC["c1"])


def _door(cv, cx, y0, y1, hw, c, arch=True):
    """A boarded door with a light over it."""
    for y in range(y0, y1 + 1):
        for x in range(cx - hw - 1, cx + hw + 1):
            top = y0 + (hw + 1 - math.sqrt(max(0, (hw + 1) ** 2 - (x + .5 - cx) ** 2))) * .7 if arch else y0
            if y < top:
                continue
            edge = x in (cx - hw - 1, cx + hw) or y < top + 1.2
            cv.set(x, y, PC["t2"] if edge else c)
    for x in range(2, hw, 4):
        cv.rect(cx - 1 - x, y0 + 5, cx - 1 - x, y1, PC["t2"]), cv.rect(cx + x, y0 + 5, cx + x, y1, PC["t2"])
    cv.set(cx + hw - 3, (y0 + y1) // 2 + 2, PC["y"]), cv.set(cx + hw - 3, (y0 + y1) // 2 + 3, PC["y"])


def _geranium(cv, x, y, w):
    """A window box."""
    cv.rect(x, y + 2, x + w - 1, y + 3, PC["t1"])
    for i in range(w):
        cv.set(x + i, y + 1, PC["g"]), cv.set(x + i, y, PC["r2"] if i % 3 != 2 else PC["g"])
        if i % 3 == 0:
            cv.set(x + i, y - 1, PC["r1"])


def station():
    cv = Canvas(128, 112)
    # the round wall
    for x in range(14, 114):
        f = (x + .5 - 64) / 50.0
        base = 107 - int(5 * f * f)
        for y in range(66, base + 1):
            c = PC["c1"] if abs(f) < .74 else PC["c2"]
            if y < 77 - int(4 * abs(f)):
                c = PC["c2"]                              # the eaves' shadow
            if y > base - 7:                              # the stone foot
                c = PC["s"] if (x + (y > base - 4) * 4) % 8 and y != base - 4 else PC["b2"]
            if y == base - 7:
                c = PC["t2"]
            cv.set(x, y, c)
    for x in (18, 44, 83, 109):                           # timber posts
        f = (x - 64) / 50.0
        cv.rect(x - 1, 70, x + 1, 99 - int(5 * f * f), PC["t1"])
        cv.rect(x + 1, 70, x + 1, 99 - int(5 * f * f), PC["t2"])
    for cx in (32, 96):
        _round_window(cv, cx, 86, 6)
        _geranium(cv, cx - 7, 94, 14)
    # the wing cases: two glossy shells that part over the door
    CX, CY, RX, RY = 64, 43, 61, 41
    for y in range(0, 82):
        for x in range(0, 128):
            dx, dy = (x + .5 - CX) / RX, (y + .5 - CY) / RY
            ry = 1.0 if dy < 0 else .84
            if abs(dx) ** 2.3 + (abs(dy) / ry) ** 2.1 > 1:
                continue
            gap = max(0, (y - 44) * .42)
            if abs(x + .5 - CX) < gap:
                cv.set(x, y, PC["o"])
                continue
            s = -1 if dx < 0 else 1
            u = (abs(x + .5 - CX) - 25) / 38.0            # each shell is a dome of its own
            v = (y + .5 - 36) / 42.0
            nd = .74 - 1.0 * math.hypot(u * .95, v * 1.0) - .30 * v - .26 * u * s * (1 if s < 0 else 1)
            c = pick(nd, WING, (.70, .24, -.16))
            if c is WING[0]:
                c = WING[1]
            # the fine grooves of a wing case, following its curve
            a = (abs(x + .5 - CX) - gap) / max(8.0, 62 * math.sqrt(max(.02, 1 - (dy / ry) ** 2)) - gap)
            g = a * 6.0
            if .10 < a < .93 and abs(g - round(g)) < .055 + .02 * (1 - abs(dy)) and 6 < y < 76 and (y % 6) < 5:
                c = WING[min(3, WING.index(c) + 1)]
            cv.set(x, y, c)
    # the gloss: a long window of light on each shell
    for cx, cy, ln in ((34, 20, 15), (82, 20, 13)):
        for i in range(ln * 2):
            t = i / (ln * 2.0)
            x = cx - 13 * t if cx < 64 else cx - 9 * t + 4
            y = cy - 6 + 24 * t * t + 3 * t
            r = 2.5 * math.sin(math.pi * min(1, t * .9 + .12)) + .5
            disc(cv, x, y, r, r * .8, WING[0])
    for x, y in ((35, 13), (34, 13), (33, 14), (32, 15), (86, 13), (85, 13), (84, 14)):
        cv.set(x, y, PC["c1"])
    for y in range(3, 50):                                # the seam
        cv.set(63, y, PC["r4"]), cv.set(64, y, PC["o"]), cv.set(62, y, WING[1] if y > 8 else WING[2])
    poly(cv, [(57, 1), (71, 1), (64, 13)], PC["o"]), poly(cv, [(59, 2), (69, 2), (64, 10)], PC["t2"])          # the scutellum
    # the lower rim
    for x in range(4, 124):
        ys = [y for y in range(50, 82) if cv.get(x, y) in WING]
        if ys and (x < 47 or x > 80):
            cv.set(x, ys[-1], PC["r4"]), cv.set(x, ys[-1] - 1, PC["r4"]), cv.set(x, ys[-1] - 2, WING[1] if x < 64 else WING[2])
    # the dormer in front: the beetle's neck shield, two lit round windows, two weather vanes for feelers
    for s in (-1, 1):
        pts = [(64 + s * 12, 52), (64 + s * 27, 45), (64 + s * 33, 29)]
        curve(cv, pts, PC["o"], 4)
        curve(cv, [(x, y + 1) for x, y in pts], PC["o"], 4)
    for s in (-1, 1):
        pts = [(64 + s * 12 + 1, 52), (64 + s * 27 + 1, 45), (64 + s * 33 + 1, 29)]
        curve(cv, pts, PC["b1"], 2)
        for k in range(3):                                # the club at the end: three brass leaves
            x = 64 + s * (32 + k)
            disc(cv, x + .5, 27.5 - k * 3.4, 4.4 - k * .4, 2.2, PC["o"])
        for k in range(3):
            x = 64 + s * (32 + k)
            disc(cv, x + .5, 27.5 - k * 3.4, 3.4 - k * .4, 1.3, PC["y"])
    for y in range(47, 77):
        for x in range(38, 90):
            dx, dy = (x + .5 - 64) / 23.5, (y + .5 - 64) / 15.0
            d = abs(dx) ** 2.5 + abs(dy) ** 2.5 if dy < 0 else abs(dx) ** 2.5 + abs(dy) ** 4 * 2.4
            if d < 1.18:
                cv.set(x, y, PC["o"])
            if d < .96:
                cv.set(x, y, PC["b1"] if d > .62 and dy < -.45 and dx < .25 else PC["b2"] if d < .8 or dy < 0 else PC["o"])
    for cx in (54, 74):
        _round_window(cv, cx, 64, 4)
    cv.rect(62, 57, 65, 57, PC["b1"]), cv.rect(61, 58, 66, 58, PC["b1"])
    # the door and its step
    _door(cv, 64, 82, 107, 9, PC["g"])
    disc(cv, 64, 90, 3, 3, PC["t2"]), disc(cv, 64, 90, 2, 2, PC["y"])
    cv.rect(52, 107, 75, 108, PC["s"]), cv.rect(52, 109, 75, 109, PC["b2"]), cv.rect(52, 107, 75, 107, PC["c1"])
    for x in (44, 79):                                    # a pot of flowers on both sides
        cv.rect(x, 103, x + 4, 107, PC["r3"]), cv.rect(x, 103, x + 1, 107, PC["r2"]), cv.rect(x - 1, 102, x + 5, 102, PC["r2"])
        disc(cv, x + 2.5, 99, 4, 3.2, PC["g"])
        for a, b in ((0, 97), (3, 96), (5, 99), (2, 100)):
            cv.set(x + a, b, PC["y"]), cv.set(x + a, b + 1, PC["c1"])
    mirror(cv)
    cv.set(57, 96, PC["g"]), cv.set(57, 97, PC["g"])
    cv = under(cv, 64, 106.5, 55, 4.5, PC["sh"])
    _outline_not(cv, PC["o"], PC["sh"])
    return cv


def _tiles(kind, x, y):
    """A roof that repeats every 8 pixels."""
    if kind == "slate":
        X = (x + (y // 4 % 2) * 4) % 8
        return PC["o"] if y % 4 == 3 else PC["b2"] if X == 7 or y % 4 == 2 else PC["b1"]
    if kind == "thatch":
        if y % 8 == 7 and x % 4 != 1:
            return PC["t1"]
        k = (x * 3 + (y % 8) // 3) % 8
        return PC["t1"] if k == 0 else PC["y"] if k in (3, 4) and y % 8 < 5 else PC["c2"]
    X = (x + (y // 4 % 2) * 4) % 8               # shingles
    return PC["t2"] if y % 4 == 3 or X == 7 else PC["c2"] if y % 4 == 0 and X < 3 else PC["t1"]


def _house(roof, door, chimney=60, windows=(12, 60)):
    cv = Canvas(80, 80)
    if chimney:                                           # behind the ridge
        cv.rect(chimney, 1, chimney + 7, 16, PC["r3"]), cv.rect(chimney, 1, chimney + 2, 16, PC["r2"]), cv.rect(chimney - 1, 0, chimney + 8, 1, PC["s"])
        for y in (5, 9, 13):
            cv.rect(chimney, y, chimney + 7, y, PC["r4"])
    # the wall
    cv.rect(6, 40, 73, 76, PC["c1"])
    cv.rect(6, 44, 73, 49, PC["c2"])
    for x in (6, 70):
        cv.rect(x, 44, x + 3, 76, PC["t1"]), cv.rect(x + 3, 44, x + 3, 76, PC["t2"])
    cv.rect(6, 72, 73, 76, PC["s"]), cv.rect(6, 72, 73, 72, PC["t2"])
    for x in range(6, 74, 8):
        cv.rect(x + 1, 73, x + 1, 74, PC["b2"]), cv.rect(x + 5, 75, x + 5, 76, PC["b2"])
    # the roof
    for y in range(6, 47):
        ins = max(0, (20 - y) // 2) if y < 20 else 0
        for x in range(2 + ins, 78 - ins):
            c = _tiles(roof, x, y)
            if y < 9:
                c = {"slate": PC["s"], "thatch": PC["t1"], "shingle": PC["t2"]}[roof]
            if y > 43:
                c = {"slate": PC["b2"], "thatch": PC["t1"], "shingle": PC["t2"]}[roof]
            cv.set(x, y, c)
    if roof == "thatch":                                  # its scalloped ridge
        for x in range(9, 71):
            cv.set(x, 9, PC["t1"])
            if (x // 4) % 2:
                cv.set(x, 10, PC["t1"]), cv.set(x, 11, PC["t2"])
            else:
                cv.set(x, 10, PC["t2"])
    if windows:
        _window(cv, windows[0], 54)
    keep = crop(cv, 40, 0, 40, 6)
    mirror(cv)
    for x in range(40, 80):
        for y in range(6):
            cv.p[y][x] = keep.p[y][x - 40]
    if chimney and chimney < 40:                          # the chimney stands on one side only
        cv.rect(40, 0, 79, 5, None)
    _door(cv, 40, 53, 76, 6, door, arch=roof != "slate")
    cv.rect(33, 77, 46, 78, PC["s"]), cv.rect(33, 77, 46, 77, PC["c1"])
    return cv


def _finish(cv, cx=40, cy=76, rx=38, ry=3):
    cv = under(cv, cx, cy, rx, ry, PC["sh"])
    _outline_not(cv, PC["o"], PC["sh"])
    return cv


def house_a():
    cv = _house("slate", PC["r3"], 56)
    _geranium(cv, 11, 64, 10), _geranium(cv, 59, 64, 10)
    # a dormer window in the roof
    poly(cv, [(28, 30), (40, 17), (52, 30)], PC["o"]), poly(cv, [(30, 30), (40, 19.5), (50, 30)], PC["b1"])
    cv.rect(33, 28, 46, 40, PC["c1"]), cv.rect(33, 28, 33, 40, PC["o"]), cv.rect(46, 28, 46, 40, PC["o"]), cv.rect(33, 41, 46, 41, PC["o"])
    _window(cv, 36, 30, 8, 7)
    return _finish(cv)


def house_b():
    cv = _house("thatch", PC["b2"], 16)
    # climbing roses round the door
    for x, y in ((31, 74), (30, 70), (31, 66), (30, 62), (31, 58), (32, 54), (34, 51), (37, 49)):
        for X in (x + .5, 79.5 - x):
            disc(cv, X, y, 2.4, 2.4, PC["g"])
    for x, y in ((30, 71), (31, 64), (30, 58), (33, 52), (37, 48)):
        for X in (x, 78 - x):
            cv.set(X, y, PC["r1"]), cv.set(X + 1, y, PC["r1"]), cv.set(X + (x < X), y + 1, PC["r2"])
    return _finish(cv)


def bakery():
    cv = _house("shingle", PC["t1"], 58, windows=None)
    # the striped awning, the bread in the window
    for x in range(4, 76):
        for y in range(46, 54):
            stripe = (x // 4) % 2
            h = 52 if x % 4 in (0, 3) else 53
            if y <= h:
                cv.set(x, y, PC["r2"] if stripe else PC["c1"])
            if y in (h, h - 1) and y > 50:
                cv.set(x, y, PC["r3"] if stripe else PC["c2"])
    for x0 in (12, 56):
        cv.rect(x0, 56, x0 + 11, 66, PC["t2"]), cv.rect(x0 + 1, 57, x0 + 10, 65, PC["y"])
        for x in (x0 + 4,):
            cv.rect(x, 62, x + 4, 64, PC["t1"]), cv.rect(x, 61, x + 3, 61, PC["t1"]), cv.set(x + 1, 62, PC["c2"]), cv.set(x + 3, 62, PC["c2"])
        cv.rect(x0 + 1, 59, x0 + 10, 59, PC["t1"]), cv.rect(x0 - 1, 67, x0 + 12, 67, PC["c2"]), cv.rect(x0 - 1, 68, x0 + 12, 68, PC["t2"])
    # the sign: a loaf
    disc(cv, 40, 31, 13, 8, PC["o"]), disc(cv, 40, 31, 12, 7, PC["c1"])
    disc(cv, 40, 31.5, 8.6, 4.4, PC["t2"]), disc(cv, 40, 31, 8, 3.8, PC["t1"])
    for x in (35, 39, 43):
        line(cv, x, 32, x + 2, 28, PC["y"]), line(cv, x + 1, 32, x + 3, 28, PC["c2"])
    return _finish(cv)


def well():
    cv = Canvas(32, 32)
    for x in (5, 24):                                     # the posts and their little roof
        cv.rect(x, 8, x + 2, 20, PC["t1"]), cv.rect(x + 2, 8, x + 2, 20, PC["t2"])
    cv.rect(8, 11, 23, 12, PC["t2"]), cv.rect(15, 13, 15, 17, PC["c2"])
    for y in range(1, 10):
        for x in range(9 - y, 23 + y):
            cv.set(x, y, _tiles("shingle", x, y + 2))
    for y in range(16, 30):
        for x in range(3, 29):
            dx = (x + .5 - 16) / 13.0
            top, bot = 20 - 4 * math.sqrt(max(0, 1 - dx * dx)), 25 + 4.6 * math.sqrt(max(0, 1 - dx * dx))
            if top <= y <= bot:
                r = (y - 20) // 3
                c = PC["s"] if dx < .5 else PC["b1"]
                if (y - 20) % 3 == 2 or (x + r * 3) % 6 == 0:
                    c = PC["b2"]
                cv.set(x, y, c)
    mirror(cv)
    disc(cv, 16, 20, 13, 4, PC["c1"]), disc(cv, 16, 20.4, 12, 3.4, PC["s"]), disc(cv, 16, 20.3, 9.6, 2.4, PC["o"])
    cv.rect(13, 16, 17, 19, PC["t1"]), cv.rect(13, 16, 14, 19, PC["c2"]), cv.rect(13, 18, 17, 18, PC["b2"])
    cv = under(cv, 17, 27.5, 14, 3, PC["sh"])
    _outline_not(cv, PC["o"], PC["sh"])
    return cv


def lamp():
    cv = Canvas(16, 48)
    cv.rect(7, 15, 8, 43, PC["b2"]), cv.rect(7, 15, 7, 43, PC["b1"])
    cv.rect(6, 40, 9, 43, PC["b2"]), cv.rect(5, 44, 10, 45, PC["b2"]), cv.rect(6, 40, 6, 44, PC["b1"]), cv.rect(6, 28, 9, 28, PC["b1"])
    cv.rect(4, 16, 11, 16, PC["b2"])
    cv.rect(4, 6, 11, 14, PC["y"]), cv.rect(5, 7, 6, 12, PC["c1"]), cv.rect(3, 15, 12, 15, PC["b2"])
    cv.rect(7, 6, 8, 14, PC["r1"]), cv.rect(7, 10, 8, 13, PC["c1"])
    cv.rect(3, 5, 12, 5, PC["b2"]), cv.rect(4, 4, 11, 4, PC["b1"]), cv.rect(5, 3, 10, 3, PC["b2"]), cv.rect(7, 1, 8, 2, PC["y"])
    cv.rect(8, 17, 8, 39, PC["b1"]), mirror(cv)
    cv = under(cv, 8, 45, 5, 1.8, PC["sh"])
    _outline_not(cv, PC["o"], PC["sh"])
    return cv


def bench():
    cv = Canvas(32, 16)
    for x in (4, 26):
        cv.rect(x, 3, x + 1, 13, PC["t2"])
    for y in (3, 6):
        cv.rect(2, y, 29, y + 1, PC["t1"]), cv.rect(2, y, 29, y, PC["c2"])
    cv.rect(1, 9, 30, 11, PC["t1"]), cv.rect(1, 9, 30, 9, PC["c2"]), cv.rect(1, 11, 30, 11, PC["t2"])
    cv = under(cv, 16, 13.6, 14, 1.6, PC["sh"])
    _outline_not(cv, PC["o"], PC["sh"])
    return cv


def sign():
    cv = Canvas(16, 32)
    cv.rect(7, 12, 8, 28, PC["t1"]), cv.rect(8, 12, 8, 28, PC["t2"])
    cv.rect(2, 9, 13, 18, PC["t1"]), cv.rect(2, 9, 13, 9, PC["c2"]), cv.rect(2, 18, 13, 18, PC["t2"])
    cv.rect(4, 11, 11, 16, PC["c1"])
    cv.rect(5, 12, 10, 12, PC["t2"]), cv.rect(5, 14, 9, 14, PC["t2"])
    cv.rect(8, 19, 8, 28, PC["t1"]), cv.rect(7, 19, 8, 19, PC["t2"])
    cv = under(cv, 8, 28.4, 4, 1.4, PC["sh"])
    _outline_not(cv, PC["o"], PC["sh"])
    return cv


def hive():
    """A white wooden hive with a pitched roof, bees about it."""
    cv = Canvas(16, 32)
    for i, y in enumerate((11, 16, 21)):
        cv.rect(2, y, 13, y + 4, PC["c1"]), cv.rect(11, y, 13, y + 4, PC["c2"]), cv.rect(2, y + 4, 13, y + 4, PC["t1"])
        if i < 2:
            cv.rect(6, y + 2, 9, y + 2, PC["c2"])
    cv.rect(2, 26, 13, 27, PC["t1"]), cv.rect(5, 23, 10, 24, PC["o"]), cv.rect(4, 25, 11, 25, PC["c2"])
    cv.rect(3, 28, 4, 29, PC["t2"]), cv.rect(11, 28, 12, 29, PC["t2"])
    poly(cv, [(1, 11), (15, 11), (15, 9), (11, 5), (5, 5), (1, 9)], lambda x, y: PC["b1"] if x < 9 and y < 9 else PC["b2"])
    cv.rect(1, 10, 14, 10, PC["s"])
    cv = under(cv, 8.5, 29, 7.4, 1.8, PC["sh"])
    _outline_not(cv, PC["o"], PC["sh"])
    for x, y in ((2, 2), (12, 1), (13, 20)):
        cv.set(x, y, PC["y"]), cv.set(x + 1, y, PC["o"]), cv.set(x + 2, y, PC["y"]), cv.set(x + 1, y - 1, PC["c1"])
    return cv


def _rails(cv, x0, x1):
    for y in (5, 10):
        cv.rect(x0, y - 1, x1, y - 1, PC["o"]), cv.rect(x0, y, x1, y, PC["c2"]), cv.rect(x0, y + 1, x1, y + 1, PC["t1"]), cv.rect(x0, y + 2, x1, y + 2, PC["o"])


def _post(cv, x, y0=1, y1=14):
    cv.rect(x - 1, y0, x + 4, y1, PC["o"]), cv.rect(x, y0 - 1, x + 3, y1, PC["o"])
    cv.rect(x, y0, x + 3, y1 - 1, PC["t1"]), cv.rect(x, y0, x + 1, y1 - 1, PC["c2"]), cv.rect(x + 3, y0 + 1, x + 3, y1 - 1, PC["t2"])


def fence_h():
    cv = Canvas(16, 16)
    cv.rect(0, 14, 15, 15, PC["sh"])
    _rails(cv, 0, 15), _post(cv, 6)
    return cv


def fence_v():
    cv = Canvas(16, 16)
    cv.rect(10, 0, 11, 15, PC["sh"])
    cv.rect(6, 0, 9, 15, PC["o"]), cv.rect(7, 0, 8, 15, PC["t1"]), cv.rect(7, 0, 7, 15, PC["c2"])
    _post(cv, 6, 2, 13)
    return cv


def fence_post():
    cv = Canvas(16, 16)
    disc(cv, 9, 14, 5, 1.6, PC["sh"])
    _post(cv, 6)
    return cv


def gate_shut():
    """A white field gate: two rails and a brace."""
    cv = Canvas(32, 16)
    cv.rect(2, 14, 29, 15, PC["sh"])
    line(cv, 5, 11, 25, 4, PC["o"], 3), line(cv, 5, 12, 25, 5, PC["o"], 3)
    line(cv, 6, 11, 25, 4, PC["c2"], 1), line(cv, 6, 12, 25, 5, PC["c2"], 1)
    for y in (3, 11):
        cv.rect(4, y - 1, 27, y + 2, PC["o"]), cv.rect(4, y, 27, y, PC["c1"]), cv.rect(4, y + 1, 27, y + 1, PC["c2"])
    _post(cv, 1), _post(cv, 27)
    return cv


def gate_open():
    """Swung back towards us: one sees its edge."""
    cv = Canvas(32, 16)
    disc(cv, 3, 14.4, 4, 1.4, PC["sh"]), disc(cv, 29, 14.4, 3, 1.4, PC["sh"])
    cv.rect(5, 2, 9, 15, PC["o"]), cv.rect(6, 3, 8, 14, PC["c2"]), cv.rect(6, 3, 7, 14, PC["c1"]), cv.rect(6, 3, 8, 3, PC["c1"])
    cv.rect(6, 7, 8, 7, PC["t1"]), cv.rect(6, 12, 8, 12, PC["t1"])
    _post(cv, 1), _post(cv, 27)
    return cv


def showstump():
    """Where the shows are held: a broad stump, bunting round it."""
    cv = Canvas(48, 48)
    for y in range(18, 44):
        for x in range(2, 46):
            dx = (x + .5 - 24) / 21.0
            if abs(dx) < 1 and y <= 34 + 8 * math.sqrt(1 - dx * dx) + (1.6 if (x // 5) % 2 else 0):
                f = (dx + 1) / 2
                c = PC["c2"] if f < .10 else PC["t1"] if f < .62 else PC["t2"]
                if (x * 3 + (y // 6) * 2) % 7 == 0:
                    c = PC["t2"] if f < .62 else PC["o"]
                cv.set(x, y, c)
    disc(cv, 24, 20, 21.5, 12.5, PC["t2"]), disc(cv, 24, 19.6, 20.2, 11.4, PC["c1"])
    for r, c in ((17.5, PC["c2"]), (13.4, PC["c2"]), (9, PC["c2"]), (4.6, PC["t1"])):
        for y in range(7, 33):
            for x in range(3, 45):
                d = math.hypot((x + .5 - 24) / 1.0, (y + .5 - 19.6) * 1.77)
                if r - .9 < d < r + .1:
                    cv.set(x, y, c)
    line(cv, 24, 19, 37, 14, PC["c2"]), cv.set(24, 19, PC["t1"])
    for y in range(27, 46):                               # plain bark behind the flags
        for x in range(48):
            if cv.get(x, y) in (PC["t1"], PC["o"]) and y > 28 + 8 * math.sqrt(max(0, 1 - ((x + .5 - 24) / 21.0) ** 2)) - 1:
                cv.set(x, y, PC["t2"])
    # flags on a string along the front
    for x in range(3, 45):
        dx = (x - 23.5) / 21.0
        y = int(26 + 9 * math.sqrt(max(0, 1 - dx * dx)))
        k = (x - 3) // 7
        i = (x - 3) % 7
        for j in range([0, 2, 4, 6, 4, 2, 0][i]):
            cv.set(x, y + 1 + j, [PC["r2"], PC["y"], PC["b1"], PC["y"]][k % 4])
        cv.set(x, y, PC["c1"])
    mirror(cv)
    cv = under(cv, 24, 40, 22, 6, PC["sh"])
    _outline_not(cv, PC["o"], PC["sh"])
    return cv


def pier_v():
    cv = Canvas(16, 16)
    cv.rect(0, 0, 15, 15, PC["t1"])
    for y in (0, 5, 10):
        cv.rect(1, y, 14, y, PC["c2"]), cv.rect(1, y + 4, 14, y + 4, PC["t2"])
    cv.rect(1, 14, 14, 14, PC["t1"]), cv.rect(1, 15, 14, 15, PC["t2"])
    cv.rect(0, 0, 0, 15, PC["o"]), cv.rect(15, 0, 15, 15, PC["o"])
    for x, y in ((3, 2), (12, 7), (3, 12), (9, 2), (6, 7)):
        cv.set(x, y, PC["t2"])
    return cv


def postbox():
    cv = Canvas(16, 16)
    cv.rect(7, 9, 8, 13, PC["t2"])
    cv.rect(3, 3, 12, 9, PC["r2"]), cv.rect(9, 3, 12, 9, PC["r3"]), cv.rect(4, 2, 11, 2, PC["r1"]), cv.rect(3, 3, 3, 8, PC["r1"])
    cv.rect(5, 5, 9, 5, PC["o"]), cv.rect(5, 7, 8, 7, PC["c1"])
    cv = under(cv, 8, 13.6, 4, 1.4, PC["sh"])
    _outline_not(cv, PC["o"], PC["sh"])
    return cv


def sheet():
    """A white cloth between two poles, a lamp on a hook: moths come to it at night."""
    cv = Canvas(48, 32)
    for x in range(4, 44):
        sag = int(1.6 * math.sin((x - 4) / 39.0 * math.pi) + .3)
        fold = (x - 4) % 10
        for y in range(5 + sag, 27):
            c = PC["c1"] if fold < 6 else PC["c2"] if fold == 9 else PC["c1"]
            if y == 26 or (y > 21 and fold in (7, 8)):
                c = PC["c2"]
            cv.set(x, y, c)
    disc(cv, 24, 14, 9, 8, PC["y"]), disc(cv, 24, 13, 6.4, 5.8, PC["c1"])
    for x in (2, 44):
        cv.rect(x, 1, x + 1, 29, PC["t1"]), cv.rect(x + 1, 1, x + 1, 29, PC["t2"])
    cv.rect(3, 4, 5, 4, PC["t2"]), cv.rect(42, 4, 44, 4, PC["t2"])
    cv.rect(23, 1, 24, 6, PC["o"]), cv.rect(21, 7, 26, 8, PC["b2"]), cv.rect(21, 9, 26, 14, PC["y"]), cv.rect(23, 10, 24, 13, PC["c1"]), cv.rect(21, 15, 26, 15, PC["b2"])
    cv.rect(20, 7, 20, 15, PC["o"]), cv.rect(27, 7, 27, 15, PC["o"]), cv.rect(21, 16, 26, 16, PC["o"]), cv.rect(3, 1, 44, 1, PC["t2"])
    for x, y in ((11, 11), (36, 9), (33, 20), (14, 20)):   # moths have come already
        cv.rect(x - 1, y, x + 1, y, PC["t1"]), cv.set(x, y + 1, PC["t2"])
    mirror(cv)
    cv = under(cv, 24, 28.6, 22, 2, PC["sh"])
    _outline_not(cv, PC["o"], PC["sh"])
    return cv


# ---- group d: the station's room --------------------------------------------------------------------------------------------------
PD = dict(o=(44, 28, 44), w1=(232, 184, 124), w2=(188, 132, 84), w3=(136, 88, 64), w4=(88, 56, 56),
          G1=(212, 236, 236), G2=(152, 196, 208), W=(255, 252, 240), g1=(136, 188, 88), g2=(68, 124, 76),
          r1=(228, 96, 76), r2=(160, 48, 60), b=(88, 124, 176), c=(244, 220, 172), y=(255, 216, 96))
JARS = [(4 + 18 * i, 3) for i in range(5)]      # rear_table: the top-left pixel of the 16x16 inside each jar


def _books(cv, x0, x1, y1, seed):
    rnd = random.Random(seed)
    x = x0
    cols = [PD["r1"], PD["b"], PD["g2"], PD["c"], PD["r2"], PD["g1"], PD["w1"]]
    last = None
    while x <= x1:
        w = min(rnd.choice((2, 2, 3)), x1 - x + 1)
        h = rnd.choice((6, 7, 7, 8))
        c = rnd.choice([k for k in cols if k != last])
        last = c
        cv.rect(x, y1 - h + 1, x + w - 1, y1, c)
        if w > 1:
            cv.rect(x + w - 1, y1 - h + 1, x + w - 1, y1, PD["o"] if rnd.random() < .5 else PD["w4"])
        if w == 3:
            cv.rect(x, y1 - h + 3, x + 1, y1 - h + 3, PD["y"])
        x += w


def bookshelf():
    cv = Canvas(32, 32)
    cv.rect(1, 1, 30, 30, PD["w2"]), cv.rect(1, 1, 30, 2, PD["w1"]), cv.rect(1, 1, 1, 30, PD["w1"]), cv.rect(30, 3, 30, 30, PD["w3"])
    for i, y in enumerate((4, 14, 23)):
        h = 8 if i < 2 else 6
        cv.rect(3, y, 28, y + h - 1, PD["w4"])
        if i < 2:
            _books(cv, 3, 16 if i else 28, y + h - 1, 3 + i)
        cv.rect(2, y + h, 29, y + h, PD["w1"])
    # a skull-less naturalist's shelf: a snail shell, a pinned drawing, a jar
    disc(cv, 22, 19, 3, 2.6, PD["c"]), cv.rect(21, 18, 22, 19, PD["w2"]), cv.rect(18, 21, 24, 21, PD["c"])
    cv.rect(26, 17, 28, 21, PD["G2"]), cv.set(26, 17, PD["W"])
    for x, c in ((4, PD["c"]), (13, PD["G1"]), (21, PD["c"])):
        cv.rect(x, 24, x + 6, 28, c), cv.rect(x + 2, 26, x + 4, 26, PD["w3"])
    cv.outline(PD["o"])
    return cv


def _jar(cv, x, y):
    """x, y: the inside's top-left; glass round 16x16, a cloth tied over it."""
    cv.rect(x - 1, y, x + 16, y + 16, PD["G1"])
    cv.rect(x - 1, y, x - 1, y + 16, PD["o"]), cv.rect(x + 16, y, x + 16, y + 16, PD["o"]), cv.rect(x, y + 17, x + 15, y + 17, PD["o"])
    cv.rect(x, y, x, y + 16, PD["G2"]), cv.rect(x + 15, y, x + 15, y + 16, PD["G2"]), cv.rect(x + 1, y + 16, x + 14, y + 16, PD["G2"])
    cv.rect(x + 2, y + 2, x + 2, y + 8, PD["W"]), cv.set(x + 2, y + 10, PD["W"]), cv.rect(x + 13, y + 11, x + 13, y + 13, PD["W"])
    cv.rect(x, y - 2, x + 15, y - 1, PD["c"]), cv.rect(x, y - 2, x + 15, y - 2, PD["W"]), cv.rect(x + 1, y - 3, x + 14, y - 3, PD["o"])
    cv.set(x - 1, y - 2, PD["o"]), cv.set(x + 16, y - 2, PD["o"]), cv.set(x - 1, y - 1, PD["o"]), cv.set(x + 16, y - 1, PD["o"])
    cv.rect(x, y, x + 15, y, PD["r1"])


def rear_table():
    cv = Canvas(96, 32)
    cv.rect(1, 14, 94, 23, PD["w1"]), cv.rect(1, 14, 94, 14, PD["c"]), cv.rect(1, 23, 94, 23, PD["w2"])
    for x in range(1, 95):
        if (x // 8) % 2 == 0:
            cv.set(x, 22, PD["w2"])
    cv.rect(1, 24, 94, 27, PD["w2"]), cv.rect(1, 27, 94, 27, PD["w3"])
    for x in (2, 90):
        cv.rect(x, 24, x + 3, 30, PD["w2"]), cv.rect(x + 3, 24, x + 3, 30, PD["w3"])
    cv.rect(6, 28, 89, 30, PD["w4"])
    for i, (x, y) in enumerate(JARS):
        _jar(cv, x, y)
        cv.rect(x + 3, 25, x + 12, 28, PD["W"]), cv.rect(x + 5, 26, x + 10, 26, PD["w3"]), cv.rect(x + 3, 28, x + 12, 28, PD["c"])    # its label
    mirror(cv)
    cv.outline(PD["o"])
    return cv


def bed():
    cv = Canvas(32, 48)
    cv.rect(2, 3, 29, 12, PD["w2"]), cv.rect(2, 3, 29, 4, PD["w1"]), cv.rect(2, 12, 29, 12, PD["w3"])       # the headboard
    cv.rect(3, 11, 28, 40, PD["W"]), cv.rect(6, 12, 25, 18, PD["W"]), cv.rect(6, 18, 25, 19, PD["G2"]), cv.rect(26, 12, 28, 20, PD["G1"]), cv.rect(3, 12, 5, 20, PD["G1"])
    for y in range(20, 42):                               # a patchwork blanket
        for x in range(3, 29):
            a, b = (x - 3) // 7, (y - 20) // 6
            c = [PD["r1"], PD["c"], PD["b"], PD["g1"]][(a + 2 * b + (b // 2)) % 4]
            if (x - 3) % 7 == 6 or (y - 20) % 6 == 5:
                c = PD["W"] if (x + y) % 2 else c
            cv.set(x, y, c)
    cv.rect(3, 20, 28, 21, PD["W"]), cv.rect(3, 22, 28, 22, PD["G2"])
    cv.rect(2, 41, 29, 45, PD["w2"]), cv.rect(2, 41, 29, 41, PD["w1"]), cv.rect(2, 45, 29, 45, PD["w3"])
    mirror(cv)
    cv.outline(PD["o"])
    return cv


def desk():
    cv = Canvas(32, 32)
    cv.rect(1, 11, 30, 20, PD["w1"]), cv.rect(1, 11, 30, 11, PD["c"])
    cv.rect(1, 21, 30, 29, PD["w2"]), cv.rect(1, 21, 30, 21, PD["w3"]), cv.rect(11, 22, 20, 30, PD["w4"])
    for x in (3, 22):
        cv.rect(x, 23, x + 6, 27, PD["w1"]), cv.rect(x, 27, x + 6, 27, PD["w3"]), cv.rect(x + 3, 25, x + 3, 25, PD["y"])
    # the notebook, open; a pencil
    cv.rect(11, 13, 24, 19, PD["w4"]), cv.rect(12, 12, 17, 18, PD["W"]), cv.rect(18, 12, 23, 18, PD["c"]), cv.rect(17, 12, 17, 18, PD["G2"])
    cv.rect(13, 14, 15, 14, PD["w3"]), cv.rect(13, 16, 15, 16, PD["w3"]), cv.rect(20, 14, 21, 16, PD["r1"]), cv.set(19, 15, PD["o"]), cv.set(22, 15, PD["o"])
    line(cv, 26, 18, 29, 13, PD["y"])
    # the lamp
    cv.rect(3, 15, 8, 16, PD["g2"]), cv.rect(5, 8, 6, 15, PD["y"])
    poly(cv, [(3, 2), (9, 2), (11, 8), (1, 8)], PD["g1"]), cv.rect(2, 7, 10, 8, PD["g2"]), cv.rect(3, 9, 9, 9, PD["y"])
    cv.outline(PD["o"])
    return cv


def pot():
    cv = Canvas(16, 16)
    cv.rect(4, 10, 11, 14, PD["r1"]), cv.rect(9, 10, 11, 14, PD["r2"]), cv.rect(3, 9, 12, 10, PD["r1"]), cv.rect(10, 9, 12, 10, PD["r2"])
    for pts, c in (([(8, 9), (5, 5), (1, 5)], PD["g2"]), ([(8, 9), (11, 4), (14, 6)], PD["g2"]), ([(7, 9), (6, 3), (3, 1)], PD["g1"]),
                   ([(8, 9), (9, 3), (12, 1)], PD["g1"]), ([(7, 9), (8, 4), (8, 1)], PD["g1"])):
        curve(cv, pts, c, 2)
    cv.outline(PD["o"])
    return cv


def rug():
    cv = Canvas(48, 32)
    for y in range(32):
        for x in range(48):
            dx, dy = (x + .5 - 24) / 23.5, (y + .5 - 16) / 15.5
            d = dx * dx + dy * dy
            if d <= 1:
                c = PD["r2"] if d > .88 else PD["c"] if d > .72 else PD["r1"] if d > .34 else PD["c"] if d > .24 else PD["b"]
                if .40 < d < .66 and int((math.atan2(dy, dx) + math.pi) / (2 * math.pi) * 16 + .5) % 2 == 0 and .46 < d < .60:
                    c = PD["y"]
                cv.set(x, y, c)
    return cv


def mat():
    cv = Canvas(32, 16)
    cv.rect(2, 3, 29, 13, PD["g2"]), cv.rect(3, 4, 28, 12, PD["g1"]), cv.rect(5, 6, 26, 10, PD["g2"])
    for i in range(4):                                    # an arrow: this way out
        cv.rect(13 + i, 7 + i, 18 - i, 7 + i, PD["c"])
    for y in range(3, 14, 2):
        cv.set(1, y, PD["c"]), cv.set(30, y, PD["c"])
    return cv


def window():
    cv = Canvas(32, 32)
    cv.rect(4, 3, 27, 25, PD["w3"]), cv.rect(5, 4, 26, 24, PD["w1"])
    cv.rect(7, 6, 24, 22, PD["G1"]), cv.rect(7, 17, 24, 22, PD["g1"])
    disc(cv, 11, 17, 4, 3, PD["g2"]), disc(cv, 21, 18, 4.4, 4, PD["g2"]), cv.rect(7, 19, 24, 22, PD["g1"])
    cv.rect(9, 8, 13, 9, PD["W"]), cv.rect(10, 7, 12, 7, PD["W"]), cv.rect(19, 10, 23, 11, PD["W"])
    cv.rect(15, 6, 16, 22, PD["w1"]), cv.rect(7, 13, 24, 14, PD["w1"]), cv.rect(7, 14, 24, 14, PD["w2"])
    for x in (2, 25):                                     # curtains
        for i in range(5):
            cv.rect(x + i, 3, x + i, 21 - (i if x < 9 else 4 - i), PD["r1"] if i % 2 == 0 else PD["r2"])
    mirror(cv)
    cv.rect(1, 2, 30, 3, PD["w2"]), cv.rect(1, 2, 30, 2, PD["w1"]), cv.rect(3, 25, 28, 26, PD["c"]), cv.rect(3, 27, 28, 27, PD["w2"])
    return cv


def stove():
    cv = Canvas(16, 32)
    cv.rect(6, 0, 9, 10, PD["w4"]), cv.rect(6, 0, 6, 10, PD["b"])
    cv.rect(2, 12, 13, 27, PD["w4"]), cv.rect(2, 12, 3, 27, PD["b"]), cv.rect(1, 10, 14, 12, PD["b"]), cv.rect(1, 10, 14, 10, PD["G2"])
    cv.rect(4, 16, 11, 22, PD["o"]), cv.rect(5, 17, 10, 21, PD["r1"]), cv.rect(6, 18, 9, 21, PD["y"]), cv.rect(7, 19, 8, 21, PD["W"])
    cv.rect(7, 16, 8, 22, PD["o"]), cv.rect(5, 25, 10, 25, PD["G2"]), cv.rect(2, 28, 4, 30, PD["w4"]), cv.rect(11, 28, 13, 30, PD["w4"])
    cv.rect(3, 7, 5, 9, PD["r1"]), cv.set(2, 8, PD["r2"]), cv.rect(3, 6, 5, 6, PD["r2"])                             # a kettle
    cv.outline(PD["o"])
    return cv


def stool():
    cv = Canvas(16, 16)
    for x in (4, 10):
        cv.rect(x, 8, x + 1, 14, PD["w3"])
    disc(cv, 8, 7, 5.6, 3.2, PD["w3"]), disc(cv, 8, 6, 5.6, 3.2, PD["w1"]), cv.rect(5, 5, 9, 5, PD["c"]), cv.rect(6, 7, 11, 7, PD["w2"])
    cv.outline(PD["o"])
    return cv


def _o(w, h, group, draw, solid=None, over=None):
    if solid is None:
        solid = "." * w
    if len(solid) == 1:
        solid = [solid * w] * h
    elif isinstance(solid, str):
        solid = solid.split("/") if "/" in solid else [solid] * h
    over = ["." * w] * h if over is None else over.split("/")
    assert len(solid) == h and len(over) == h and all(len(r) == w for r in list(solid) + list(over)), draw
    return Obj(w, h, group, list(solid), list(over), draw)


OBJECTS = collections.OrderedDict([
    ("longgrass", _o(1, 1, "a", longgrass, None, "^")),
    ("daisies", _o(1, 1, "a", daisies)), ("poppies", _o(1, 1, "a", poppies)), ("knapweed", _o(1, 1, "a", knapweed)),
    ("clover", _o(1, 1, "a", clover)), ("trefoil", _o(1, 1, "a", trefoil)),
    ("hogweed", _o(1, 2, "a", hogweed, "./.", "^/.")),
    ("nettle", _o(1, 1, "a", nettle, "#")), ("nettle_fly", _o(1, 1, "a", lambda: nettle(True), "#")),
    ("willowherb", _o(1, 2, "a", willowherb, "./.", "^/.")), ("reeds", _o(1, 2, "a", reeds, "./.", "^/.")),
    ("lily", _o(1, 1, "a", lily)), ("thyme", _o(1, 1, "a", thyme)),
    ("roses", _o(2, 2, "a", roses, "##/##")), ("buddleia", _o(2, 2, "a", buddleia, "##/##")),
    ("hedge_l", _o(1, 2, "a", hedge_l, "#/#")), ("hedge_m", _o(1, 2, "a", hedge_m, "#/#")), ("hedge_r", _o(1, 2, "a", hedge_r, "#/#")),
    ("bramble", _o(1, 2, "a", bramble, "#/#")), ("honeysuckle", _o(1, 2, "a", honeysuckle, "#/#")),

    ("tree", _o(3, 4, "b", tree, ".../.../.../.#.", "^^^/^^^/^^^/...")),
    ("birch", _o(2, 4, "b", birch, "../../../##", "^^/^^/^^/..")),
    ("tree_small", _o(2, 3, "b", tree_small, "../../##", "^^/^^/..")),
    ("wood", _o(2, 2, "b", wood, "##/##")),
    ("old_oak", _o(6, 7, "b", old_oak, "....../....../....../....../..##../.####./.####.",
                   "^^^^^^/^^^^^^/^^^^^^/^^^^^^/^....^/....../......")),
    ("logs", _o(3, 2, "b", logs, "###/###")), ("stump", _o(1, 1, "b", stump, "#")),
    ("stone", _o(1, 1, "b", stone, "#")), ("stone_up", _o(1, 1, "b", stone_up, "#")), ("rock", _o(2, 2, "b", rock, "##/##")),

    ("station", _o(8, 7, "c", station, "......../......../.######./########/########/.######./.##..##.",
                   "^^^^^^^^/^^^^^^^^/^......^/......../......../......../........")),
    ("house_a", _o(5, 5, "c", house_a, "...../#####/#####/#####/#####", "^^^^^/...../...../...../.....")),
    ("house_b", _o(5, 5, "c", house_b, "...../#####/#####/#####/#####", "^^^^^/...../...../...../.....")),
    ("bakery", _o(5, 5, "c", bakery, "...../#####/#####/#####/#####", "^^^^^/...../...../...../.....")),
    ("well", _o(2, 2, "c", well, "##/##")), ("lamp", _o(1, 3, "c", lamp, "././#", "^/^/.")),
    ("bench", _o(2, 1, "c", bench, "##")), ("sign", _o(1, 2, "c", sign, "./#", "^/.")), ("hive", _o(1, 2, "c", hive, "./#", "^/.")),
    ("fence_h", _o(1, 1, "c", fence_h, "#")), ("fence_v", _o(1, 1, "c", fence_v, "#")), ("fence_post", _o(1, 1, "c", fence_post, "#")),
    ("gate_shut", _o(2, 1, "c", gate_shut, "##")), ("gate_open", _o(2, 1, "c", gate_open, "..")),
    ("showstump", _o(3, 3, "c", showstump, "###/###/###")), ("pier_v", _o(1, 1, "c", pier_v)),
    ("postbox", _o(1, 1, "c", postbox, "#")), ("sheet", _o(3, 2, "c", sheet, "###/###")),

    ("bookshelf", _o(2, 2, "d", bookshelf, "##/##")), ("rear_table", _o(6, 2, "d", rear_table, "######/######")),
    ("bed", _o(2, 3, "d", bed, "##/##/..")), ("desk", _o(2, 2, "d", desk, "##/##")), ("pot", _o(1, 1, "d", pot, "#")),
    ("rug", _o(3, 2, "d", rug, ".../...")), ("mat", _o(2, 1, "d", mat, "..")), ("window", _o(2, 2, "d", window, "##/##")),
    ("stove", _o(1, 2, "d", stove, "#/#")), ("stool", _o(1, 1, "d", stool, "#")),
])


# ---- people: 16x24, the feet on row 22 ----------------------------------------------------------------------------------------------
HERO = dict(o=(48, 24, 52), S=(255, 224, 192), s=(244, 184, 144), d=(224, 124, 104),
            Y=(255, 244, 176), y=(248, 212, 112), u=(200, 144, 64),
            D=(255, 204, 24), e=(244, 156, 16), f=(192, 96, 32), R=(236, 56, 64),
            W=(255, 255, 248), w=(188, 212, 232), C=(168, 92, 52), c=(112, 56, 48))
HERO["E"] = HERO["o"]
PEOPLE1 = dict(o=(40, 26, 52), S=(255, 224, 192), s=(240, 184, 148), d=(204, 132, 104), W=(255, 252, 240), w=(204, 212, 220), h=(140, 148, 172),
               G=(124, 184, 104), g=(60, 120, 84), O=(252, 148, 60), q=(204, 88, 40), B=(84, 152, 220), b=(48, 92, 164), Y=(252, 212, 88),
               k=(128, 80, 60))
PEOPLE1["E"] = PEOPLE1["o"]
PEOPLE2 = dict(o=(36, 24, 48), S=(255, 224, 192), s=(240, 184, 148), d=(208, 136, 108), W=(255, 252, 240), w=(200, 208, 220),
               N=(92, 104, 144), n=(56, 60, 96), V=(168, 108, 208), v=(108, 64, 156), R=(236, 88, 76), r=(168, 44, 64), k=(164, 108, 68), K=(100, 60, 48),
               Y=(255, 216, 96))
PEOPLE2["E"] = PEOPLE2["o"]

# heads: 13 rows from row 1; down, up, side (facing right)
HEADS = dict(
    tansy=("""
....YYYYyyyu
....YYYyyyyu
....RRRRRRRR
.YYYYYyyyyyyyyu
.YYYyyyyyyyyyuu
..uuuuuuuuuuuu
..CCssssssssCc
..CCSSSSSSSSCc
..CSSESSSSESsc
..CSSESSSSESsc
..cSdSSSSSSdsc
..c.SSSddSSs.c
....RRRRRRRR
""", """
....YYYYyyyu
....YYYyyyyu
....RRRRRRRR
.YYYYYyyyyyyyyu
.YYYyyyyyyyyyuu
..uuuuuuuuuuuu
..CCCCCCCCCCcc
..CCCCCcCCCCcc
..CCCCCcCCCCcc
..CCCCccCCCCcc
..cCCCcCCCCccc
..cc.ccccccccc
....RRRRRRRR
""", """
....YYYYyyu
....YYYyyyu
....RRRRRRR
.YYYYYyyyyyyyyu
.YYyyyyyyyyyyuu
...uuuuuuuuuuu
...CCCCsssss
...CCCcSSSSSS
...CCcSSSSESS
...CcSsSSSESSS
...CcSSSSdSSS
...cc.sSSSSd
.....RRRRRR
"""),
    sorrel=("""
......wWwh
......wwhh
....wWwwwwwh
...wWwwwwwwwh
...wwwwwwwwwh
...wwSSSSSSwh
...wSSSSSSSSh
...whhhSShhhh
...ShEhhhhEhs
...ShhhSShhhs
...sSdSSSSdSs
....SSSddSSs
......ssss
""", """
.....wWwwh
.....wwwhh
....wWwwwwwh
...wWwwwwwwwh
...wwwwwwwwwh
...wwwwwwwwhh
...wwwwwwwwhh
...wwwwhwwwhh
...swwwhwwhhs
...swwwhwwhhs
....wwwhwwhh
.....hhhhhh
......ssss
""", """
..ww
.wwwhwwwww
.wwhwWwwwwww
..hwwwwwwwwwh
...wwwwwwwwSS
...wwwwwwSSSS
...wwwwSSSSSS
...wwwhSShhhS
...wwhshhhEh
...hhsSSShhhS
....hsSSdSSSs
.....sSSSSdS
......ssss
"""),
    fern=("""

.....OOOOOq
....OOOOOOOq
...OOOOOOOOOq
...OOOOOOOOqq
...OOSOOSSOOq
...OSSSSSSSSq
...OSSSSSSSSq
..GOSESSSSESGG
.OOSSESSSSESsOq
.OqSdSSSSSSdsOq
.Oq.SSdddSSs.Oq
.qO...ssss...qO
""", """

.....OOqOOq
....OOOqOOOq
...OOOOqOOOOq
...OOOOqOOOqq
...OOOOqOOOqq
...OOOOqOOOqq
...OOOOqOOOqq
..GOOOOqOOOqGG
.OOOOOOqOOOqqOq
.OqqOOOqOOOq.Oq
.Oq.qqqqqqq..Oq
.qO...ssss...qO
""", """

....OOOOOOq
...OOOOOOOOO
...OOOOOOOOOO
...OOOOOOOOSO
...OOOOOOSSSS
...OOOOSSSSSS
...OOOqSSSSSS
...OOqsSSSESS
..GGqSsSSSESSS
..OOqsSSdSSSS
..OqO.sSSSdd
..qOq..sss
"""),
    reed=("""

....BBBBBBBb
...BBWBBBBBbb
...BBBBBBBBbb
..bbbbbbbbbbbb
...kssssssssk
...kSSSSSSSSk
...kSSSSSSSSk
...SSESSSSESs
...SSESSSSESs
...sdSSSSSSds
....SSSSddSs
......ssss
""", """

....BBBBBBBb
...BBBBBBBBbb
...BBBBBBBBbb
...bbbbbbbbbb
...kkkkkkkkkk
...kkkkkkkkkk
...kkkkkkkkkk
...skkkkkkkks
...skkkkkkkks
....kkkkkkkk
.....ssssss
......ssss
""", """

....BBBBBBb
...BBBWBBBBb
...BBBBBBBBbb
...bbbbbbbbbbbb
...kkkksssss
...kkkkSSSSSS
...kkkkSSSSSS
...kkssSSSESS
...kksSSSSESSS
....ksSSdSSSS
.....sSSSSdd
......ssss
"""),
    clover=("""
....WWWWWWWw
....WWWWWWww
....YYYYYYYY
..WWWWWWWWWWww
.WWWWWWWWWWWWww
..hhhhhhhhhhhh
.wkkkkkkkkkkkkw
.wkkddddddddkkw
.wkddEddddEdkkw
.hkddEddddEdkkh
.hkqddddddddqkh
.h..dddWWddk..h
.....WWWWWWw
""", """
....WWWWWWWw
....WWWWWWww
....YYYYYYYY
..WWWWWWWWWWww
.WWWWWWWWWWWWww
..hhhhhhhhhhhh
.whwhwhwhwhwhwh
.hwhwhwhwhwhwhw
.whwhwhwhwhwhwh
.hwhwhwhwhwhwhw
.whwhwhwhwhwhwh
..hwhwhwhwhwhw
...hhhhhhhhhh
""", """
....WWWWWWw
....WWWWWww
....YYYYYYY
..WWWWWWWWWWww
.WWWWWWWWWWWWww
..hhhhhhhhhhhh
.whwkkkddddd
.hwhkkkdddddd
.whwkkddddEdd
.hwhkkkdddEddd
.whwhkdddqddd
..hwhkddddWW
...hh.WWWWw
"""),
    moss=("""

....NNNNNNNn
...NNNNNNNNnn
...nNNNNNNNnn
..nnnnnnnnnnnn
...wssssssssw
...wWWsSSsWWw
...wSSSSSSSSw
...SSESSSSESs
...WSESddSESW
...WWWWddWWWw
...WWWWWWWWWw
....WWWddWWw
""", """

....NNNNNNNn
...NNNNNNNNnn
...NNNNNNNNnn
...nnnnnnnnnn
...wwwwwwwwww
...wwwwwwwwww
...wWwwwwwwww
...swwwwwwwws
...swwwwwwwws
....wwwwwwww
.....wwwwww
....nnnnnnnn
""", """

....NNNNNNn
...NNNNNNNNn
...NNNNNNNNnn
...nnnnnnnnnnnn
...wwwwsssss
...wwwwSSSWWS
...wwwsSSSSSS
...wwssSSSESS
...wwsSSSSESdd
....wWWWWWWWd
....WWWWWWWW
.....WWWWWWw
"""),
    teasel=("""
......kVkk
.....kVkKVk
....kkKkVkKk
....kVkKkkVK
...kkKkkKkkKK
...kkKkkKkkKK
...kKSkSSkSKK
...KSKKSSKKSK
...SSESSSSESs
...SSESSSSESs
...SdSSddSSds
....SKKKKKKs
.....WWssWW
""", """
......kVkk
.....kVkKVk
....kkKkVkKk
....kVkKkkVK
...kkKkkKkkKK
...kkKkkKkkKK
...kkKkkKkkKK
...kkKkkKkkKK
...skKkkKkkKs
...skKkkKkkKs
....KKkKKkKK
.....ssssss
.....WWWWWW
""", """
......kVkk
.....kVkKVk
....kkKkVkKk
....kVkKkkVK
...kkKkkKkkKk
...kkKkkKkSSS
...kkKkSSSSSS
...kkKkSSSKKS
...kkssSSSESS
...kKsSSSSESSS
....KsSSdSSdS
.....sSSSKKKK
......WWWWs
"""),
    rusk=("""
...WWWWWWWWww
..WWWWWWWWWWww
..WWWwWWWwWWww
...WWwWWWwWww
....wwwwwwww
...KSSSSSSSSK
...KSSSSSSSSK
...SSKKSSKKSs
...SSESSSSESs
...SSESSSSESs
...SdSSddSSds
...sKKKKKKKKs
....RRssssRR
""", """
...WWWWWWWWww
..WWWWWWWWWWww
..WWWwWWWwWWww
...WWwWWWwWww
....wwwwwwww
...KKKKKKKKKK
...KKKKKKKKKK
...KKKKKKKKKK
...sSKKKKKKss
...sSSSSSSsss
...sSSSSSSSss
....ssssssss
....RRRRRRRR
""", """
...WWWWWWWww
..WWWWWWWWWww
..WWWwWWwWWww
...WWwWWwWww
....wwwwwwww
...KKKKSSSSS
...KKKKSSSSSS
...KKKSSSSKKS
...KKsSSSSESS
...SssSSSSESSS
...SSSSSdSSSd
....sSSSSKKKK
.....RRRssR
"""),
    dot=("""
..KK......KK
.KkKK....KkKK
.KKKRKKKKRKKK
..KRKKkkKKKRK
...KKkKKKKKKK
...KKKKKKKKKK
...KKSKKSSKKK
...KSSSSSSSSK
...SSESSSSESs
...SSESSSSESs
...SdSSSSSSds
....SSSrrSSs
......ssss
""", """
..KK......KK
.KkKK....KkKK
.KKKRKKKKRKKK
..KRKKkkKKKRK
...KKkKKKKKKK
...KKKKKKKKKK
...KKKKKKKKKK
...KKKKKKKKKK
...sKKKKKKKKs
...sKKKKKKKKs
....KKKKKKKK
.....ssssss
......ssss
""", """
....KKK
...KkKKK
...KKKRKKK
....RKkkKKKK
...KKkKKKKKKK
...KKKKKKKKKK
...KKKKKKSSSK
...KKKKSSSSSS
...KKssSSSESS
...KKsSSSSESSS
....KsSSdSSSS
.....sSSSSSr
......ssss
"""),
)

# bodies: 9 rows from row 14; A a the top, L l the skirt or trousers, F the shoes, S s the hands
BODIES = dict(
    legs=dict(d0="....AAAAAAAa/...AAAAAAAAaa/..AAaAAAAAAaAa/..AAaAAAAAAaAa/..SSaAAAAAaaSs/....LLLLLLLl/....LLLLLLLl/....LLl..LLl/....FFF..FFF",
              d1="....AAAAAAAa/...AAAAAAAAaa/..AAaAAAAAAaAa/..SSaAAAAAAaAa/....aAAAAAaaSs/....LLLLLLLl/....LLLl.LLl/....LLL..FFF/....FFF",
              s0=".....AAAAAa/.....AAAAAa/.....AaAAAa/.....AaAAAa/.....aSSAAa/.....LLLLLl/.....LLLLLl/.....LLLLl/.....FFFFF",
              s1=".....AAAAAa/.....AAAAAa/.....AaaAAAA/.....AAAAAaSS/.....AAAAAa/....LLLLLLl/...LLLl.LLl/..FLLl...LLl/..FF.....FFFF"),
    skirt=dict(d0="....AAAAAAAa/...AAAAAAAAaa/..AAaAAAAAAaAa/..AAaAAAAAAaAa/..SSLLLLLLLlSs/...LLLLLLLLll/...LLLLLLLLll/...lLLLLLLLll/....FFF..FFF",
               d1="....AAAAAAAa/...AAAAAAAAaa/..AAaAAAAAAaAa/..SSaAAAAAAaAa/...LLLLLLLLlSs/...LLLLLLLLll/...LLLLLLLLll/...lLLLLLFFFl/....FFF",
               s0=".....AAAAAa/.....AAAAAa/.....AaAAAa/.....AaAAAa/.....LSSLLl/....LLLLLLl/....LLLLLLl/....LLLLLLll/.....FFFFF",
               s1=".....AAAAAa/.....AAAAAa/.....AaaAAAA/.....AAAAAaSS/.....LLLLLl/....LLLLLLl/...LLLLLLLll/...LLLLLLLLl/..FFF....FFFF"),
    small=dict(d0="////....AAAAAAAa/...SAAWAAAAaS/...AAAAAWAAaa/...aAWAAAAWaa/....FFF..FFF",
               d1="////....AAAAAAAa/...SAAWAAAAaS/...AAAAAWAAaa/...aAWAAAFFFa/....FFF",
               s0="////.....AAAAAa/.....AAWSAa/....AAAAAAa/....AWAAAWaa/.....FFFFF",
               s1="////.....AAAAAa/.....AAWAASS/....AAAAAAa/....AWAAAWaa/...FFF..FFFF"),
)
for _b in BODIES.values():
    _b["u0"], _b["u1"] = _b["d0"], _b["d1"]

# who wears what: the body, its colours, the palette, 4 px lower for the small one
WEAR = dict(
    sorrel=("skirt", dict(A="g", a="g", L="k", l="k", F="o"), PEOPLE1),
    fern=("skirt", dict(A="W", a="w", L="G", l="g", F="q"), PEOPLE1),
    reed=("legs", dict(A="W", a="w", L="b", l="b", F="G"), PEOPLE1),
    clover=("legs", dict(A="W", a="w", L="W", l="w", F="k", S="Y", s="Y"), PEOPLE1),
    moss=("skirt", dict(A="N", a="n", L="N", l="n", F="K"), PEOPLE2),
    teasel=("legs", dict(A="V", a="v", L="v", l="v", F="K"), PEOPLE2),
    rusk=("legs", dict(A="W", a="w", L="k", l="K", F="K"), PEOPLE2),
    dot=("small", dict(A="R", a="r", L="R", l="r", F="K"), PEOPLE2),
)


def _rows(txt):
    r = txt.split("\n")[1:-1] if "\n" in txt else txt.split("/")
    assert all(len(x) <= 16 for x in r), r
    return r


def _happy(cv, y0, ink, skin, mouth):
    """Eyes shut with joy, the mouth open."""
    eyes = [(x, y) for y in range(y0, y0 + 2) for x in range(16) if cv.get(x, y) == ink and cv.get(x, y + 1) == ink]
    for x, y in eyes:
        cv.set(x, y + 1, skin), cv.set(x - 1, y + 1, ink), cv.set(x + 1, y + 1, ink)
    for x in (7, 8):
        cv.set(x, y0 + 3, mouth)


EXTRAS = {}


def extra(name):
    def deco(f):
        EXTRAS[name] = f
        return f
    return deco


@extra("sorrel")
def _x_sorrel(cv, d, f, P):
    if d == "d":                                          # the open cardigan over a white blouse
        for y in range(14, 18):
            cv.rect(7, y + f, 8, y + f, P["W"])
        cv.rect(6, 14 + f, 9, 14 + f, P["W"]), cv.set(4, 15 + f, P["G"]), cv.set(4, 14 + f, P["G"]), cv.set(3, 15 + f, P["G"])
        cv.rect(5, 18, 6, 20, P["q"])
    elif d == "u":
        cv.rect(4, 14 + f, 6, 14 + f, P["G"]), cv.set(3, 15 + f, P["G"])
    else:
        cv.rect(9, 14 + f, 10, 16 + f, P["W"]), cv.rect(5, 14 + f, 6, 14 + f, P["G"]), cv.rect(6, 19, 6, 21, P["q"])


@extra("fern")
def _x_fern(cv, d, f, P):
    if d in "du":
        for x in (1, 13):
            cv.set(x, 14 + f, P["O"]), cv.set(x + 1, 14 + f, P["q"]), cv.set(x, 15 + f, P["G"])
        for x in (5, 10):                                 # the straps
            cv.rect(x, 14 + f, x, 17 + f, P["G"])
        cv.rect(5, 17 + f, 10, 17 + f, P["G"])
    else:
        cv.rect(2, 14 + f, 3, 14 + f, P["q"]), cv.set(2, 15 + f, P["G"]), cv.rect(8, 14 + f, 8, 17 + f, P["G"])


@extra("reed")
def _x_reed(cv, d, f, P):
    for y in (15, 17):                                    # a striped jersey
        for x in range(2, 14):
            if cv.get(x, y + f) in (P["W"], P["w"]):
                cv.set(x, y + f, P["B"])
    for x in range(16):                                   # tall rubber boots
        for y in (21, 22):
            c = cv.get(x, y)
            if c in (P["b"], P["G"]):
                cv.set(x, y, P["G"] if x < 9 or d == "s" else P["g"])


@extra("clover")
def _x_clover(cv, d, f, P):
    for x in range(4, 12):
        if cv.get(x, 18 + f) in (P["W"], P["w"]):
            cv.set(x, 18 + f, P["k"])
    if d == "d":
        cv.rect(8, 14 + f, 8, 17 + f, P["w"])


@extra("moss")
def _x_moss(cv, d, f, P):
    if d == "d":
        for y, a, b in ((14, 5, 10), (15, 5, 10), (16, 6, 9), (17, 7, 8)):
            cv.rect(a, y + f, b, y + f, P["W"]), cv.set(b, y + f, P["w"])
        cv.rect(8, 18 + f, 8, 21, P["n"])
        x, y = 12, 18 + f
    elif d == "s":
        cv.rect(8, 14 + f, 11, 15 + f, P["W"]), cv.rect(9, 16 + f, 10, 16 + f, P["w"])
        x, y = (6, 19) if not f else (11, 18)
    else:
        x, y = 1, 18 + f
    cv.rect(x, y, x + 2, y + 3, P["Y"]), cv.set(x + 1, y + 1, P["W"]), cv.set(x + 1, y + 2, P["W"])          # the lantern
    cv.rect(x, y, x + 2, y, P["K"]), cv.rect(x, min(22, y + 4), x + 2, min(22, y + 4), P["K"])


@extra("teasel")
def _x_teasel(cv, d, f, P):
    if d == "d":                                          # the sash of office, its medal
        cv.rect(7, 14 + f, 8, 15 + f, P["W"])
        for i in range(5):
            cv.rect(4 + i + (i > 2), 14 + i + f, 6 + i + (i > 2), 14 + i + f, P["R"])
        cv.rect(9, 18 + f, 10, 19 + f, P["Y"])
    elif d == "u":
        for i in range(5):
            cv.rect(9 - i, 14 + i + f, 10 - i, 14 + i + f, P["R"])
    else:
        for i in range(5):
            cv.rect(7 + (i + 1) // 2, 14 + i + f, 8 + (i + 1) // 2, 14 + i + f, P["R"])


@extra("rusk")
def _x_rusk(cv, d, f, P):
    if d == "d":
        for y in range(15, 20):
            cv.set(4, y + f, P["w"]), cv.set(11, y + f, P["w"])
        cv.rect(5, 19 + f, 10, 20, P["W"]), cv.rect(6, 17 + f, 9, 17 + f, P["w"]), cv.rect(7, 14 + f, 8, 14 + f, P["R"])
    elif d == "u":
        cv.rect(4, 18 + f, 11, 18 + f, P["k"]), cv.rect(7, 18 + f, 8, 20, P["W"])
    else:
        cv.rect(8, 19, 10, 20, P["W"])


@extra("dot")
def _x_dot(cv, d, f, P):
    pass


def person(name, frame):
    """down 0 1, up 0 1, side 0 1, delighted."""
    kind, wear, P = WEAR[name]
    pal = dict(P)
    d, f = ("d", "u", "s", "d")[frame // 2], frame % 2 if frame < 6 else 0
    low = 4 if kind == "small" else 0
    cv = Canvas(16, 24)
    bpal = dict(pal)
    if name == "clover":
        pal["S"], pal["s"] = P["d"], P["k"]
    for k, v in wear.items():
        bpal[k] = P[v]
    body = _rows(BODIES[kind][d + str(f)])
    lo = 5 + low // 2 if not low else 7
    stamp(cv, 0, 14 + f, body[:lo], bpal), stamp(cv, 0, 14 + lo, body[lo:], bpal)
    EXTRAS[name](cv, d, f, P)
    stamp(cv, 0, 1 + low + f, _rows(HEADS[name]["dus".index(d)]), pal)
    if frame == 6:
        _happy(cv, 9 + low, P["o"], pal["S"], P["r"] if "r" in P else P["q"])
        if name == "moss":
            cv.rect(7, 13, 8, 13, P["r"])
        for y in range(14 + low, 20 + low):               # its arms go up
            for x in list(range(0, 4)) + list(range(12, 16)):
                if y < (19 if not low else 20) and not (kind == "skirt" and y == 18 and x in (3, 12)):
                    cv.set(x, y, None)
        A, a, H = bpal["A"], bpal["a"], bpal["S"]
        if name == "dot":
            A = a = H
        for y in range(9 + low, 15 + low):
            c = H if y < 11 + low else A
            cv.rect(1, y, 2, y, c), cv.rect(13, y, 14, y, H if y < 11 + low else a)
        cv.rect(2, 15 + low, 3, 15 + low, A), cv.rect(12, 15 + low, 13, 15 + low, a)
        if name == "fern":                                # the plaits fly
            for x in (1, 13):
                cv.rect(x, 7, x + 1, 8, P["O"])
    cv.outline(P["o"])
    return cv


# Tansy: the body of her own
T_BODY = dict(
    d0="...WWDDRRDDWw/..WWWDDWWDDwWw/..WwWDDDDDDwww/..WwDDDeeDDews/..SSDDDeeDDeSS/....DDDDDDee/....DDDe.Dee/....DDe..Dee/....CCc..CCc",
    d1="...WWDDRRDDWw/..WWWDDWWDDwWw/..WwWDDDDDDwww/..SSDDDeeDDeww/....DDDeeDDeSS/....DDDDDDee/....DDDe.Dee/....DDe..CCc/....CCc",
    u0="...WWDWWWWDWw/..WWWDDWWDDwWw/..WwWWDDDDwwww/..WwDDDDDDDews/..SSDDDDDDDeSS/....DDDDDDee/....DDDe.Dee/....DDe..Dee/....CCc..CCc",
    u1="...WWDWWWWDWw/..WWWDDWWDDwWw/..WwWWDDDDwwww/..SSDDDDDDDeww/....DDDDDDDeSS/....DDDDDDee/....DDDe.Dee/....DDe..CCc/....CCc",
    s0=".....WWWDDw/.....WWWDDe/.....DWwDDe/.....DWwDDe/.....DSSDDe/.....DDDDDe/.....DDDDee/.....DDDDe/.....CCCCc",
    s1=".....WWWDDw/.....WWWDDe/.....DWWWWDe/.....DDDwWSS/.....DDDDDe/....DDDDDDe/...DDDe.DDe/..CDDe...DDe/..Cc.....CCCc")


def _hoop(cv, x, y, w=4, h=4):
    """The net's bag, seen small: white mesh."""
    P = HERO
    for j in range(h):
        for i in range(w):
            if (i in (0, w - 1)) and (j in (0, h - 1)):
                continue
            cv.set(x + i, y + j, P["W"] if (i + j) % 2 == 0 or j == 0 else P["w"])


def tansy(frame):
    P = HERO
    d, f = [("d", 0), ("d", 1), ("u", 0), ("u", 1), ("s", 0), ("s", 1), ("d", 0), ("d", 0)][frame]
    cv = Canvas(16, 24)
    body = _rows(T_BODY[d + str(f)])
    if frame < 6:                                         # the net over her shoulder
        if d == "s":
            _hoop(cv, 1, 1 + f, 3, 4)
        else:
            _hoop(cv, 12, 1 + f, 3, 4)
            cv.rect(14, 7 + f, 14, 17 + f, P["C"])
    stamp(cv, 0, 14 + f, body[:5], P), stamp(cv, 0, 19, body[5:], P)
    # the satchel and its strap
    if d == "s":
        cv.rect(4, 16 + f, 6, 19 + f, P["C"]), cv.rect(4, 17 + f, 6, 17 + f, P["c"]), cv.set(5, 18 + f, P["y"])
    elif d == "d":
        cv.rect(3, 18 + f, 5, 20 + f, P["C"]), cv.rect(3, 19 + f, 5, 19 + f, P["c"]), cv.set(4, 19 + f, P["y"])
    else:
        for i in range(5):
            cv.set(5 + i, 14 + i + f, P["C"])
        cv.rect(9, 18 + f, 11, 20 + f, P["C"]), cv.rect(9, 19 + f, 11, 19 + f, P["c"])
    stamp(cv, 0, 1 + f, _rows(HEADS["tansy"]["dus".index(d)]), P)
    if frame >= 6:
        _happy(cv, 9, P["o"], P["S"], P["R"])
    if frame == 6:                                        # hooray
        for y in range(14, 19):
            for x in (0, 1, 2, 3, 12, 13, 14, 15):
                cv.set(x, y, None)
        cv.rect(3, 18, 5, 20, P["C"]), cv.rect(3, 19, 5, 19, P["c"])
        for y in range(8, 15):
            cv.rect(1, y, 1, y, P["S"] if y < 10 else P["W"]), cv.rect(14, y, 14, y, P["S"] if y < 10 else P["w"])
        cv.rect(2, 13, 2, 15, P["W"]), cv.rect(13, 13, 13, 15, P["w"]), cv.set(3, 15, P["W"]), cv.set(12, 15, P["w"])
    if frame == 7:                                        # the net held out before her
        cv.outline(P["o"])
        net = Canvas(16, 24)
        for y in range(13, 23):
            for x in range(5, 16):
                r = math.hypot((x + .5 - 10.5) / 4.6, (y + .5 - 18) / 4.4)
                if r <= 1:
                    net.set(x, y, P["u"] if r > .76 else P["W"] if (x + y) % 2 else P["w"])
        line(net, 3, 16, 6, 17, P["C"], 2), cv.rect(3, 15, 4, 17, P["S"])
        net.outline(P["o"])
        cv.paste(net, 0, 0)
        return cv
    cv.outline(P["o"])
    return cv


# ---- props and icons --------------------------------------------------------------------------------------------------------------
PP = dict(o=(32, 24, 48), W=(255, 252, 240), c=(248, 224, 168), Y=(255, 212, 72), O=(240, 144, 48), R=(236, 76, 68), r=(160, 40, 64),
          B=(100, 176, 236), b=(52, 92, 172), G=(160, 212, 88), g=(76, 148, 76), D=(40, 88, 68), s=(176, 188, 208), k=(152, 100, 64), P=(255, 168, 184))


def _art(w, h, txt, out=True, x=0, y=0):
    cv = Canvas(w, h)
    stamp(cv, x, y, _rows(txt), PP)
    if out:
        cv.outline(PP["o"])
    return cv


def alarm(f):
    """An eye that opens: half shut, open, wide."""
    cv = Canvas(16, 16)
    if f == 3:                                            # it has seen you: a red burst behind the eye
        for i in range(8):
            a = i * math.pi / 4
            line(cv, 8, 8, 8 + 6.5 * math.cos(a), 8 + 6.5 * math.sin(a), PP["R"], 1)
    ry = (1.6, 3.2, 4.4, 5.0)[f]
    disc(cv, 8, 8, 5.6, ry, PP["W"])
    if f == 0:
        cv.rect(3, 7, 12, 7, PP["s"]), cv.rect(7, 8, 8, 8, PP["b"])
    else:
        r = (0, 1.8, 2.3, 2.2)[f]
        disc(cv, 8, 8, r, r, PP["b"] if f < 3 else PP["R"]), cv.rect(7, 7, 8, 8, PP["o"])
        cv.set(9 if f > 1 else 8, 6 if f > 1 else 7, PP["W"])
    cv.outline(PP["o"])
    if f == 0:
        for x in (4, 8, 11):
            cv.set(x, 11, PP["o"])
    if f in (1, 2):
        for x, y in ((3, 3), (7, 1), (12, 3)):
            cv.set(x, y + (1 if f == 1 else 0), PP["o"])
    return cv


def goal(f):
    """The way to go: up, up and right, right."""
    cv = Canvas(16, 16)
    if f == 1:
        pts = [(4, 3), (13, 3), (13, 12), (10, 9), (5, 14), (2, 11), (7, 6)]
    else:
        pts = [(8, 1), (14, 8), (10.5, 8), (10.5, 14), (5.5, 14), (5.5, 8), (2, 8)]
        if f == 2:
            pts = [(16 - y, x) for x, y in pts]
    poly(cv, pts, lambda x, y: PP["Y"] if x + y < 15 + (3 if f == 1 else 0) else PP["O"])
    cv.outline(PP["o"])
    return cv


def leafpuff(f):
    """Bits of leaf that fly up from a plant."""
    cv = Canvas(8, 8)
    for x, y, d in ([(2, 3, 0), (4, 4, 1)], [(1, 1, 0), (4, 2, 1), (2, 5, 1)], [(0, 0, 1), (5, 1, 0), (1, 5, 0), (5, 6, 1)])[f]:
        cv.set(x, y + d, PP["G"]), cv.set(x + 1, y, PP["G"]), cv.set(x + 1, y + 1, PP["D"]), cv.set(x + 2, y + (1 - d), PP["D"])
    return cv


def sparkle(f):
    cv = Canvas(8, 8)
    r = 3 if f == 0 else 1
    for i in range(-r, r + 1):
        cv.set(3 + i, 3, PP["Y"]), cv.set(3, 3 + i, PP["Y"])
    cv.set(3, 3, PP["W"])
    if f:
        for a, b in ((-2, -2), (2, -2), (-2, 2), (2, 2)):
            cv.set(3 + a, 3 + b, PP["c"])
    return cv


def petal(f):
    return _art(8, 8, (".WW/WWWW/.WWc", "..W/.WW/WWc/Wc")[f], True, 2 - f, 2)


def dust(f):
    cv = Canvas(8, 8)
    r = (2.0, 3.2)[f]
    for y in range(8):
        for x in range(8):
            d = math.hypot(x + .5 - 4, y + .5 - 4)
            if d < r and (f == 0 or hs.checker(x, y)):
                cv.set(x, y, PP["W"] if d < r - 1 else PP["c"])
    return cv


def zzz(f):
    return _art(8, 8, ("WWWW/..W/.W/WWWW", "WWW/.W/WWW")[f], True, 1 + f, 2)


def talk(f):
    cv = Canvas(16, 16)
    disc(cv, 8, 6.5, 6.6, 5.2, PP["W"]), cv.rect(4, 11, 6, 12, PP["W"]), cv.set(4, 13, PP["W"])
    cv.rect(4, 10, 11, 10, PP["c"])
    for i, x in enumerate((4, 7, 10)):
        y = 6 - (1 if i == f * 2 else 0)
        cv.rect(x, y, x + 1, y + 1, PP["o"])
    cv.outline(PP["o"])
    return cv


def flower(n):
    """Frame n: 6 - n petals are left; at the end the heart hangs its head."""
    cv = Canvas(24, 24)
    cx, cy = 12, 11
    left = 6 - n
    curve(cv, [(12, 12), (13, 18), (11, 22)], PP["g"], 2)
    if n < 6:
        poly(cv, [(12, 20), (17, 17), (20, 18), (16, 21)], PP["G"])
    pet = Canvas(24, 24)
    for i in range(6):
        if i >= left:
            continue
        a = -math.pi / 2 - i * math.pi / 3 + math.pi / 6
        one = Canvas(24, 24)
        x, y = cx + 5.6 * math.cos(a), cy + 5.6 * math.sin(a)
        for Y in range(24):
            for X in range(24):
                u = (X + .5 - x) * math.cos(a) + (Y + .5 - y) * math.sin(a)
                v = -(X + .5 - x) * math.sin(a) + (Y + .5 - y) * math.cos(a)
                if (u / 4.4) ** 2 + (v / 2.9) ** 2 <= 1:
                    one.set(X, Y, PP["W"] if v * (1 if math.cos(a) > 0 else -1) < 1.2 and u > -2.6 else PP["s"])
        one.outline(PP["o"])
        pet.paste(one, 0, 0)
    cv.outline(PP["o"])
    cv.paste(pet, 0, 0)
    h = Canvas(24, 24)
    hs.ellipse(h, cx, cy + (1 if n == 6 else 0), 3.4, 3.3, [PP["c"], PP["Y"], PP["Y"], PP["O"]])
    h.outline(PP["o"])
    cv.paste(h, 0, 0)
    return cv


def ring(f):
    """The hoop seen from above, empty inside; lit when the insect is in it."""
    cv = Canvas(64, 64)
    A, B, C = (PP["W"], PP["s"], PP["s"]) if f == 0 else (PP["W"], PP["Y"], PP["O"])
    for y in range(64):
        for x in range(64):
            dx, dy = x + .5 - 32, y + .5 - 32
            r = math.hypot(dx, dy)
            if 28.0 <= r < 31.6:
                lit = -(dx * .62 + dy * .78) / r
                c = PP["o"] if r >= 30.7 or r < 28.9 else (A if lit > .2 else B if lit > -.6 or f else C)
                if f and r < 30.7 and r >= 28.9 and lit < -.4:
                    c = C
                cv.set(x, y, c)
    for i in range(8):                                    # the cloth sewn to it
        a = i * math.pi / 4 + math.pi / 8
        x, y = 32 + 29.8 * math.cos(a), 32 + 29.8 * math.sin(a)
        cv.rect(int(x) - 1, int(y) - 1, int(x), int(y), PP["b"] if not f else PP["R"])
    return cv


def ringdot(f):
    cv = Canvas(8, 8)
    hs.ellipse(cv, 4, 4, 3.0, 3.0, [PP["W"], PP["Y"], PP["Y"], PP["O"]] if f == 0 else [PP["s"], PP["k"], PP["k"], PP["k"]])
    cv.outline(PP["o"])
    return cv


def netfall(f):
    """The cloth comes down: wide, half shut, tied."""
    cv = Canvas(48, 48)
    R, cy = (22.0, 16.5, 12.0)[f], 24 + f * 3
    for y in range(48):
        for x in range(48):
            dx, dy = x + .5 - 24, y + .5 - cy
            r = math.hypot(dx, dy)
            if r > R + 1:
                continue
            if r > R:
                cv.set(x, y, PP["o"])
            elif r > R - 2:
                cv.set(x, y, PP["Y"] if dx + dy < 0 else PP["O"])
            elif r > R - 3:
                cv.set(x, y, PP["o"])
            else:                                         # cloth: threads across, folds towards the middle
                fold = (math.atan2(dy, dx) + math.pi) / (2 * math.pi) * (10 + 2 * f)
                k = fold - math.floor(fold)
                if (x + y) % 6 == 0 or (x - y) % 6 == 0:
                    cv.set(x, y, PP["W"])
                elif k < .13 * (1 + f) and r > 3:
                    cv.set(x, y, PP["s"])
                elif f == 2 and (x + y) % 2:
                    cv.set(x, y, PP["W"])
    if f:                                                 # gathered at the top
        t = (5, 7)[f - 1]
        neck = Canvas(48, 48)
        poly(neck, [(24 - t, cy - R + 3), (24 + t, cy - R + 3), (27, cy - R - 3), (30, cy - R - 7), (18, cy - R - 7), (21, cy - R - 3)], PP["W"])
        neck.rect(21, int(cy - R - 3), 26, int(cy - R - 2), PP["R"])
        neck.rect(26, int(cy - R - 6), 27, int(cy - R - 5), PP["s"])
        neck.outline(PP["o"])
        cv.paste(neck, 0, 0)
    return cv


def fam_strength():
    """A stag beetle's jaws."""
    return _art(16, 16, """

...R......R
..RR......RR
.RR........RR
.RR........rR
.RRP......RrR
.RRRP....RRrR
.RRRR....RRrr
..RRRRRRRRRr
...RRRRRRrr
....RRRRrr
....RWRRWr
....RRRRrr
.....rrrr
""")


def fam_display():
    """A wing with an eyespot."""
    cv = Canvas(16, 16)
    poly(cv, [(2, 14), (1.5, 6), (5, 2), (11, 1), (15, 3), (14, 9), (9, 13)], PP["Y"])
    poly(cv, [(2, 14), (14, 9), (13.5, 11), (8, 14)], PP["O"])
    disc(cv, 8, 6.6, 3.9, 3.8, PP["W"]), disc(cv, 8, 6.6, 2.9, 2.8, PP["b"]), disc(cv, 8.4, 7, 1.6, 1.6, PP["o"]), cv.set(7, 5, PP["W"])
    cv.outline(PP["o"])
    return cv


def fam_speed():
    cv = Canvas(16, 16)
    poly(cv, [(5, 13), (6, 7), (10, 3), (15, 1), (14.6, 7), (11, 11)], PP["B"])
    poly(cv, [(6.4, 9), (10, 4.6), (13.6, 2.6), (9.6, 6.6)], PP["W"])
    line(cv, 6, 12, 12, 5, PP["b"]), line(cv, 9, 10, 13, 6, PP["b"])
    for x0, x1, y in ((1, 4, 5), (0, 3, 8), (1, 3, 11)):
        cv.rect(x0 + 1, y, x1, y, PP["W"])
    cv.outline(PP["o"])
    return cv


def fam_any():
    return _art(16, 16, """

....WWWWWW
...WWWWWWWs
...WWs..WWs
...Ws...WWs
.......WWWs
......WWWs
.....WWWs
.....WWs
.....WWs

.....WWs
.....WWs
""", True, 1, 1)


def _sun(cv, cx, cy, r, ray, rays=8):
    for i in range(rays):
        a = i * 2 * math.pi / rays
        x, y = cx + ray * math.cos(a), cy + ray * math.sin(a)
        cv.rect(int(round(x - 1)), int(round(y - 1)), int(round(x)), int(round(y)), PP["O"])
    hs.ellipse(cv, cx, cy, r, r, [PP["W"], PP["Y"], PP["Y"], PP["O"]])


def fam_rest():
    cv = Canvas(16, 16)
    _sun(cv, 8, 8, 3.6, 5.8)
    cv.outline(PP["o"])
    return cv


def warm(f):
    cv = Canvas(8, 8)
    if f == 0:                                            # a small sun: a round face, short rays, air on the right
        stamp(cv, 0, 0, ["...r....", ".rYYYr..", ".YWYYY..", "rYYYYYr.", ".YYYYO..", ".rYYOr..", "...r...."], PP)
    else:
        cv.rect(2, 2, 5, 5, PP["s"]), cv.rect(3, 3, 4, 4, PP["o"])
        cv.outline(PP["o"])
    return cv


def nerve(f):
    full = "....GG/..GGGg/.GGWgg/.GWGgg/.WGgg/.gg"
    cv = Canvas(8, 8)
    stamp(cv, 0, 1, _rows(full), PP)
    if f:
        for y in range(8):
            for x in range(8):
                if cv.get(x, y) is not None and (f == 2 or x + (y > 3) >= 4):
                    cv.set(x, y, PP["D"])
    cv.outline(PP["o"])
    return cv


def heart(f):
    cv = Canvas(8, 8)
    stamp(cv, 0, 1, [".RR.RR", "RPRRRRR"[:6] + "r", "RRRRRRr", ".RRRRr", "..RRr", "...r"], PP)
    if f:
        for y in range(8):
            for x in range(8):
                if cv.get(x, y) is not None:
                    cv.set(x, y, PP["s"])
    cv.outline(PP["o"])
    return cv


def sun():
    cv = Canvas(16, 16)
    _sun(cv, 8, 8, 4.2, 6.4)
    cv.outline(PP["o"])
    return cv


def dusk():
    """The sun half down behind the meadow."""
    cv = Canvas(16, 16)
    _sun(cv, 8, 10, 4.6, 7.0, 12)
    for y in range(10, 16):
        cv.rect(0, y, 15, y, None)
    cv.rect(1, 10, 14, 11, PP["b"]), cv.rect(3, 13, 12, 13, PP["b"])
    for x in range(4, 12):
        for y in range(4, 10):
            if cv.get(x, y) == PP["Y"] and y > 7:
                cv.set(x, y, PP["O"])
    cv.outline(PP["o"])
    return cv


def moon():
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            if math.hypot(x + .5 - 7.5, y + .5 - 8) < 5.8 and math.hypot(x + .5 - 10.4, y + .5 - 6.4) > 4.6:
                cv.set(x, y, PP["c"] if x + y < 14 else PP["Y"])
    for x, y in ((12, 4), (11, 8)):
        cv.set(x, y, PP["W"])
    cv.outline(PP["o"])
    return cv


def _button():
    cv = Canvas(24, 24)
    disc(cv, 12, 12.6, 10.6, 10.4, PP["k"]), disc(cv, 12, 11.6, 10.6, 10.4, PP["c"]), disc(cv, 12, 11.8, 9.4, 9.2, PP["W"])
    cv.outline(PP["o"])
    return cv


def btn_book():
    cv = _button()
    b = Canvas(24, 24)
    b.rect(6, 6, 17, 16, PP["g"]), b.rect(6, 6, 7, 16, PP["D"]), b.rect(9, 8, 15, 11, PP["c"])
    b.rect(8, 16, 17, 17, PP["W"]), b.rect(11, 9, 13, 10, PP["R"]), b.set(12, 9, PP["o"]), b.rect(15, 5, 16, 9, PP["R"])
    b.outline(PP["o"])
    cv.paste(b, 0, 0)
    return cv


NET = """
.......OOOOOO
......OssssssO
......OOOOOOOO
......kWWsWWsW
.....kkWsWWsWW
....kk.sWWsWWs
...kk..WWsWWsW
..kk...WsWWsWW
.kk....sWWsWW
kk......WsWWs
k........WWsW
..........sW
"""


def _net(cv, x, y):
    """A butterfly net: the hoop, its stick, its bag hanging down."""
    stamp(cv, x, y, _rows(NET), PP)


def btn_hand(f):
    """What the round button does: 0 the net, 1 a talk (a bubble)."""
    cv = _button()
    b = Canvas(24, 24)
    if f:
        b.paste(talk(1), 4, 5)
    else:
        _net(b, 5, 6)
        b.outline(PP["o"])
    cv.paste(b, 0, 0)
    return cv


FINGER = """
...ooo..........
..oWWWo.........
..oWWWo.........
..oWWWo.........
..oWWWo.........
..oWWWooo.......
..oWWWoWWooo....
..oWWWoWWoWWoo..
.ooWWWWWWoWWoWo.
oWoWWWWWWWWWWWo.
oWWWWWWWWWWWWWo.
.oWWWWWWWWWWWWo.
..oWWWWWWWWWWo..
...oWWWWWWWWWo..
...oBBBBBBBBo...
...oooooooooo...
"""


def finger():
    """A hand with one finger out: drag here."""
    cv = Canvas(16, 16)
    stamp(cv, 0, 0, _rows(FINGER), PP)
    return cv


def feather(f):
    cv = Canvas(16, 16)
    s = 0 if f == 0 else 1
    poly(cv, [(3, 12), (4, 6), (9, 2 + s), (14, 1 + s), (13, 6 + s), (9, 11), (5, 13)], lambda x, y: PP["W"] if x + y < 14 else PP["B"])
    line(cv, 1, 14, 11, 4 + s, PP["b"])
    cv.set(10, 8 + s, None), cv.set(11, 8 + s, None), cv.set(6, 5, None)
    cv.outline(PP["o"])
    if f:
        cv.set(2, 3, PP["Y"]), cv.set(1, 4, PP["Y"]), cv.set(2, 4, PP["W"]), cv.set(3, 4, PP["Y"]), cv.set(2, 5, PP["Y"])
    return cv


def youngleaf():
    cv = Canvas(16, 16)
    poly(cv, [(2, 13), (2, 7), (6, 3), (13, 2), (13, 8), (9, 12), (5, 13)], lambda x, y: PP["G"] if y < 14 - x * .85 else PP["g"])
    line(cv, 1, 14, 11, 4, PP["D"])
    cv.outline(PP["o"])
    grub = Canvas(16, 16)                                 # and on it a small somebody
    for x, y in ((5, 8), (7, 6), (9, 6), (11, 7)):
        grub.rect(x, y, x + 1, y + 1, PP["Y"]), grub.set(x, y, PP["W"]), grub.set(x + 1, y + 1, PP["O"])
    grub.rect(11, 7, 12, 8, PP["r"]), grub.set(12, 7, PP["W"])
    grub.outline(PP["o"])
    cv.paste(grub, 0, 0)
    return cv


def lantern():
    return _art(16, 16, """

.....ssss
....s....s
....s....s
...kkkkkkkk
....kkkkkk
...cYYWWYYc
...YYWWWWYY
...YYWWWWYY
...YYWOOWYY
...cYYOOYYc
....kkkkkk
...kkkkkkkk
""")


def net():
    cv = Canvas(16, 16)
    _net(cv, 1, 2)
    cv.outline(PP["o"])
    return cv


def pondnet():
    """A flat-bottomed net, dripping."""
    cv = Canvas(16, 16)
    line(cv, 8, 6, 13, 1, PP["k"], 2)
    poly(cv, [(1, 6), (11, 6), (10, 12), (3, 12)], lambda x, y: PP["B"] if (x + y) % 2 else PP["W"])
    cv.rect(1, 5, 11, 6, PP["s"])
    cv.outline(PP["o"])
    for x, y in ((4, 14), (8, 14)):
        cv.set(x, y, PP["B"])
    return cv


def tick():
    return _art(16, 16, """


............GG
...........GGg
..........GGg
.........GGg
..GG....GGg
..GGG..GGg
...GGGGGg
....GGGg
.....Gg
""", True, 0, 1)


PEOPLE = ["tansy", "sorrel", "fern", "reed", "clover", "moss", "teasel", "rusk", "dot"]
SPRITES = [("tansy", 16, 24, 8, "hero")] + \
    [(n, 16, 24, 7, "people1") for n in PEOPLE[1:5]] + [(n, 16, 24, 7, "people2") for n in PEOPLE[5:]] + [
    ("alarm", 16, 16, 4, "props"), ("goal", 16, 16, 3, "props"), ("leafpuff", 8, 8, 3, "props"), ("sparkle", 8, 8, 2, "props"),
    ("petal", 8, 8, 2, "props"), ("dust", 8, 8, 2, "props"), ("zzz", 8, 8, 2, "props"), ("talk", 16, 16, 2, "props"),
    ("flower", 24, 24, 7, "props"), ("ring", 64, 64, 2, "props"), ("ringdot", 8, 8, 2, "props"), ("netfall", 48, 48, 3, "props"),
    ("fam_strength", 16, 16, 1, "props"), ("fam_display", 16, 16, 1, "props"), ("fam_speed", 16, 16, 1, "props"),
    ("fam_any", 16, 16, 1, "props"), ("fam_rest", 16, 16, 1, "props"),
    ("warm", 8, 8, 2, "props"), ("nerve", 8, 8, 3, "props"), ("heart", 8, 8, 2, "props"),
    ("sun", 16, 16, 1, "props"), ("dusk", 16, 16, 1, "props"), ("moon", 16, 16, 1, "props"),
    ("btn_book", 24, 24, 1, "props"), ("btn_hand", 24, 24, 2, "props"), ("feather", 16, 16, 2, "props"), ("finger", 16, 16, 1, "props"),
    ("youngleaf", 16, 16, 1, "props"), ("lantern", 16, 16, 1, "props"), ("net", 16, 16, 1, "props"), ("pondnet", 16, 16, 1, "props"),
    ("tick", 16, 16, 1, "props"),
]
_SIZE = {r[0]: r for r in SPRITES}


def sprite(name, frame=0):
    """One frame of a row of SPRITES."""
    _n, w, h, n, _g = _SIZE[name]
    assert 0 <= frame < n, (name, frame)
    if name == "tansy":
        cv = tansy(frame)
    elif name in WEAR:
        cv = person(name, frame)
    else:
        cv = globals()[name](frame) if n > 1 else globals()[name]()
    assert (cv.w, cv.h) == (w, h), name
    return cv


# ---- portraits: 48x48, 15 colours each, stuck into the notebook like a drawing ------------------------------------------------------------
PORTRAITS = PEOPLE[1:]
SKIN = [(255, 232, 208), (248, 204, 168), (224, 156, 124), (164, 100, 84)]
BROWN = [(224, 160, 116), (188, 120, 84), (148, 84, 64), (96, 52, 52)]
TAN = [(248, 208, 164), (228, 172, 124), (192, 128, 92), (132, 80, 68)]
P_INK, P_PAPER = (44, 28, 52), (255, 250, 236)


def _page(bg, bg2):
    """The sheet of paper, its corners held; behind the head a soft round of light."""
    cv = Canvas(48, 48)
    cv.rect(0, 0, 47, 47, P_PAPER)
    cv.rect(2, 2, 45, 45, bg)
    disc(cv, 24, 22, 20, 19, bg2)
    return cv


def _frame(cv):
    for i in range(48):
        for a in (0, 1, 46, 47):
            cv.set(i, a, P_PAPER), cv.set(a, i, P_PAPER)
    for i in range(48):
        cv.set(i, 0, P_INK), cv.set(i, 47, P_INK), cv.set(0, i, P_INK), cv.set(47, i, P_INK)
    return cv


def _layer(cv, draw, ink=P_INK):
    """Draw on a layer of its own, outline it, lay it over the picture."""
    c = Canvas(48, 48)
    draw(c)
    if ink:
        c.outline(ink)
    cv.paste(c, 0, 0)


def _face(c, cx, cy, rx, ry, sk, jaw=1.0):
    """A head: round above, its jaw narrower (jaw < 1) or fuller; lit from the top-left."""
    for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            dy = (y + .5 - cy) / ry
            w = rx * (1 if dy < 0 else 1 - (1 - jaw) * dy)
            dx = (x + .5 - cx) / w
            d = abs(dx) ** 2.3 + abs(dy) ** 2.3
            if d <= 1:
                nd = -(dx * .7 + dy * .6)
                c.set(x, y, sk[1] if nd > -.62 else sk[2])
                if nd > .30 and d < .62 and dy < 0:
                    c.set(x, y, sk[0])


def _ears(c, cx, cy, rx, sk):
    for s in (-1, 1):
        disc(c, cx + s * (rx + .4), cy + 1, 2.4, 3.2, sk[1] if s < 0 else sk[2])
        c.set(int(cx + s * (rx + .6)), int(cy + 1), sk[2] if s < 0 else sk[3])


def _eyes(cv, cx, cy, gap, w=3, h=4, look=0, lash=False, ink=P_INK):
    for s in (-1, 1):
        x = int(cx + s * gap - w / 2.0 + .5)
        cv.rect(x, cy, x + w - 1, cy + h - 1, ink)
        if w > 2:                                         # its lower corners round, the light in it
            cv.set(x, cy + h - 1, cv.get(x - 1, cy + h - 1)), cv.set(x + w - 1, cy + h - 1, cv.get(x + w, cy + h - 1))
            cv.rect(x, cy - 1, x + w - 1, cy - 1, ink)
            cv.rect(x, cy, x + (0 if w < 4 else 1), cy + (0 if h < 5 else 1), P_PAPER)
        else:
            cv.set(x, cy, P_PAPER)
        if lash:
            cv.set(x + (-1 if s < 0 else w), cy - 1, ink), cv.set(x + (-1 if s < 0 else w), cy - 2, ink)


def _brows(cv, cx, cy, gap, c, w=5, tilt=0, thick=1):
    for s in (-1, 1):
        for i in range(w):
            x = int(cx + s * gap - w / 2.0 + .5) + i
            k = (i if s < 0 else w - 1 - i)
            y = cy - (1 if tilt > 0 and k >= w // 2 else 0) + (1 if tilt < 0 and k >= w // 2 else 0)
            cv.rect(x, y, x, y + thick - 1, c)


def _nose(cv, cx, cy, sk, big=False):
    if big:
        cv.rect(cx - 2, cy, cx + 1, cy + 1, sk[2]), cv.rect(cx - 1, cy - 1, cx, cy - 1, sk[2]), cv.set(cx - 1, cy, sk[0]), cv.rect(cx - 1, cy + 2, cx, cy + 2, sk[3])
    else:
        cv.set(cx, cy, sk[2]), cv.set(cx, cy + 1, sk[2]), cv.set(cx - 1, cy + 1, sk[2])


def _smile(cv, cx, cy, w, c, open_=None, teeth=None):
    """A mouth with its corners up; open_: the colour inside."""
    for i in range(-w, w + 1):
        y = cy + (0 if abs(i) == w else 1 if abs(i) > w - 2 else 2) - (0 if w > 2 else (1 if abs(i) < 1 and w < 2 else 0))
        cv.set(cx + i, y, c)
        if open_ and abs(i) < w:
            cv.rect(cx + i, cy, cx + i, cy + (3 if abs(i) < w - 1 else 1), open_)
            cv.set(cx + i, cy + (4 if abs(i) < w - 1 else 2), c)
            cv.set(cx + i, cy, teeth or open_)
    if open_:
        cv.rect(cx - w, cy - 1, cx + w, cy - 1, c)


def _cheeks(cv, cx, cy, gap, c):
    for s in (-1, 1):
        x = int(cx + s * gap)
        cv.rect(x - 1, cy, x + 1, cy, c), cv.rect(x - 1, cy + 1, x + (1 if s < 0 else 0), cy + 1, c)


def _shoulders(c, y0, r3, wide=19, neck=None, slope=5):
    """The shoulders: light, mid, dark."""
    for y in range(y0, 46):
        t = min(1, (y - y0 + 1) / float(slope))
        w = wide * math.sqrt(1 - (1 - t) ** 2) * .5 + wide * .5 * t
        for x in range(int(24 - w), int(24 + w)):
            f = (x + .5 - (24 - w)) / (2 * w)
            c.set(x, y, r3[0] if f < .3 and y < y0 + 6 else r3[1] if f < .76 else r3[2])


def _strands(c, cols, paths, wide=1):
    for pts, k in paths:
        curve(c, pts, cols[k], wide)


def _p_sorrel():
    hair, g = [P_PAPER, (196, 204, 212), (140, 148, 172)], [(148, 196, 116), (92, 148, 92), (56, 100, 80)]
    pink, brass = (240, 148, 132), (188, 124, 60)
    cv = _page((196, 216, 188), (224, 236, 208))
    _layer(cv, lambda c: hs.ellipse(c, 24, 8, 6, 5, [hair[0], hair[1], hair[1], hair[2]]))                    # the bun
    curve(cv, [(20, 6), (24, 10), (28, 7)], hair[2])
    line(cv, 14, 12, 33, 5, brass), cv.set(33, 5, P_INK), cv.set(14, 12, P_INK)                                # a pencil through it

    def body(c):
        _shoulders(c, 38, g, 18)
        poly(c, [(18, 38), (30, 38), (27, 46), (21, 46)], P_PAPER)
        c.rect(21, 34, 26, 40, SKIN[2])
        poly(c, [(17, 38), (21, 37), (24, 42), (21, 44)], P_PAPER), poly(c, [(31, 38), (27, 37), (24, 42), (27, 44)], hair[1])
        for y in (42, 45):
            c.set(16, y, g[2]), c.set(32, y, g[2])
    _layer(cv, body)

    def head(c):
        disc(c, 24, 21, 13.4, 11, hair[1]), _ears(c, 24, 25, 11, SKIN), _face(c, 24, 25, 11, 12, SKIN, .86)
        for y in range(9, 28):                            # combed back, a parting
            for x in range(9, 40):
                dx, dy = (x + .5 - 24) / 13.6, (y + .5 - 21.5) / 11.6
                if dx * dx + dy * dy <= 1 and y < 16.5 + 11 * abs(dx) ** 2.2:
                    f = (x * 2 + int(abs(x - 24) * .6) + y) % 7
                    c.set(x, y, hair[2] if f == 0 or dx > .72 else hair[0] if (dx + dy < -.75 and f < 4) else hair[1])
    _layer(cv, head)
    _brows(cv, 24, 19, 5.5, hair[2], 5, 1)
    for s in (-1, 1):                                     # round glasses
        for y in range(18, 33):
            for x in range(10, 38):
                d = math.hypot(x + .5 - (24 + s * 5.8), y + .5 - 25)
                if 4.1 <= d < 5.2:
                    cv.set(x, y, brass)
                elif d < 4.1 and x + y < 24 + s * 5.8 + 25 - 4.5:
                    cv.set(x, y, P_PAPER)
    cv.rect(23, 24, 24, 24, brass)
    _eyes(cv, 24, 24, 5.8, 2, 3)
    for s in (-1, 1):                                     # laughter lines
        cv.set(int(24 + s * 11) - (s > 0), 28, SKIN[2])
    _nose(cv, 24, 28, SKIN), _cheeks(cv, 24, 31, 7.4, pink), _smile(cv, 24, 32, 3, SKIN[3])
    return _frame(cv)


def _p_fern():
    o, g = [(255, 188, 92), (244, 132, 52), (192, 76, 44)], [(148, 208, 120), (84, 160, 96), (52, 108, 84)]
    pink = (248, 148, 128)
    cv = _page((180, 212, 232), (212, 232, 240))

    def body(c):
        _shoulders(c, 39, [P_PAPER, P_PAPER, (212, 232, 240)], 15)
        c.rect(21, 34, 26, 40, SKIN[2])
        c.rect(15, 41, 18, 46, g[1]), c.rect(29, 41, 32, 46, g[2]), c.rect(15, 44, 32, 46, g[1])
    _layer(cv, body)

    def hairback(c):
        disc(c, 24, 20, 14, 13, o[1])
    _layer(cv, hairback)

    def head(c):
        _ears(c, 24, 25, 11.4, SKIN), _face(c, 24, 25, 11.6, 11.6, SKIN, .84)
        for y in range(6, 27):
            for x in range(9, 40):
                dx, dy = (x + .5 - 24) / 13.8, (y + .5 - 20) / 13.0
                edge = 17 + (3 if (x // 3) % 2 else 1) - 3 * abs(x - 23) / 13 + 9 * max(0, abs(dx) - .62) * 3
                if dx * dx + dy * dy <= 1 and y < edge:
                    f = (x + (abs(x - 24) * y) // 24) % 5
                    c.set(x, y, o[0] if dx + dy < -.55 and f != 0 else o[2] if dx > .72 or f == 0 else o[1])
        for y in range(7, 16):
            c.set(24, y, o[2])                            # the parting
    _layer(cv, head)
    for s in (-1, 1):                                     # the plaits, thrown forward
        def plait(c, s=s):
            x = 24 + s * 14.6
            for i in range(5):
                hs.ellipse(c, x + s * (.5 if i % 2 else -.3), 27 + i * 3.6, 3.3 - i * .15, 2.5, [o[0], o[1], o[1], o[2]])
            for i in range(4):
                c.rect(int(x) - 1, int(29 + i * 3.6), int(x) + 1, int(29 + i * 3.6), o[2])
            c.rect(int(x) - 2, 43, int(x) + 1, 43, g[1]), c.rect(int(x) - 2, 44, int(x) + 1, 45, o[1])
        _layer(cv, plait)
        cv.rect(int(24 + s * 14.6) - 3, 25, int(24 + s * 14.6) + 2, 26, g[0])
    _brows(cv, 24, 20, 5.6, o[2], 4, 1)
    _eyes(cv, 24, 23, 5.6, 3, 5, 0, True)
    for x, y in ((16, 29), (18, 30), (20, 29), (27, 29), (29, 30), (31, 29), (17, 27), (31, 27)):
        cv.set(x, y, SKIN[2])                             # freckles
    _nose(cv, 24, 27, SKIN), _smile(cv, 24, 31, 4, SKIN[3], (208, 72, 80), P_PAPER)
    cv.set(23, 31, (208, 72, 80))                         # a tooth is missing
    return _frame(cv)


def _p_reed():
    b, h = [(136, 192, 240), (76, 140, 212), (44, 84, 152)], [(164, 108, 68), (112, 68, 52)]
    leaf, pink = (124, 180, 84), (240, 160, 128)
    cv = _page((184, 220, 204), (216, 236, 216))

    def body(c):
        _shoulders(c, 39, [P_PAPER, P_PAPER, (216, 236, 216)], 15)
        for y in (41, 42, 45):
            for x in range(8, 40):
                if c.get(x, y):
                    c.set(x, y, b[1] if x < 31 else b[2])
        c.rect(21, 34, 26, 39, TAN[2]), c.rect(19, 39, 28, 40, b[1])
    _layer(cv, body)

    def head(c):
        for x, y in ((12, 21), (13, 25), (36, 21), (35, 25), (12, 24), (36, 24)):
            disc(c, x, y, 2.6, 3.4, h[0] if x < 24 else h[1])
        _ears(c, 24, 26, 11.2, TAN), _face(c, 24, 25, 11.4, 12, TAN, .86)
        for x in range(13, 36):                           # hair under the cap
            for y in range(16, 21 + (x * 7 % 4)):
                if x < 17 or x > 31 or y < 19 + (x % 3):
                    c.set(x, y, h[0] if (x + y) % 5 else h[1])
    _layer(cv, head)

    def cap(c):
        for y in range(4, 18):
            for x in range(8, 40):
                dx, dy = (x + .5 - 24) / 13.8, (y + .5 - 17) / 11.0
                if abs(dx) ** 2.5 + abs(dy) ** 2.5 <= 1:
                    nd = -(dx * .7 + dy * .7)
                    c.set(x, y, b[0] if nd > .72 else b[1] if nd > -.1 else b[2])
        curve(c, [(23, 7), (18, 10), (17, 15)], b[2]), curve(c, [(24, 7), (30, 10), (31, 15)], b[2])
        c.rect(22, 5, 25, 6, b[2]), c.rect(11, 15, 36, 16, b[2])
        poly(c, [(9, 17), (39, 17), (38, 21), (31, 19.4), (17, 19.4), (10, 21)], b[1]), c.rect(12, 17, 27, 17, b[0])
    _layer(cv, cap)
    _brows(cv, 24, 21, 5.6, h[1], 4, 0)
    _eyes(cv, 24, 25, 5.6, 3, 4, 0)
    cv.rect(16, 23, 20, 23, TAN[2]), cv.rect(27, 23, 31, 23, TAN[2])                                            # heavy lids: he takes his time
    _nose(cv, 24, 28, TAN), _cheeks(cv, 24, 31, 7.6, pink)
    for i, y in enumerate((33, 34, 34, 34, 33, 32)):
        cv.set(21 + i, y, TAN[3])
    curve(cv, [(27, 33), (34, 34), (41, 27)], leaf), curve(cv, [(27, 34), (34, 35), (41, 28)], P_INK)            # a stalk of grass
    for x, y in ((41, 26), (42, 25), (43, 24), (42, 27), (43, 26), (41, 24)):
        cv.set(x, y, leaf)
    return _frame(cv)


def _p_clover():
    w = [P_PAPER, (224, 224, 216), (172, 176, 188)]
    y3 = [(255, 224, 104), (228, 160, 48)]
    h = [(92, 60, 72), (60, 36, 56)]
    pink = (224, 112, 96)
    cv = _page((240, 212, 148), (252, 232, 180))

    def veil(c):                                          # thrown back over the hat, falling behind
        for y in range(14, 46):
            for x in range(3, 45):
                dx = (x + .5 - 24) / (19 + (y - 14) * .05)
                if abs(dx) < 1:
                    c.set(x, y, w[2] if (x + y) % 3 == 0 or (x - y) % 3 == 0 else w[1])
    _layer(cv, veil)

    def body(c):
        _shoulders(c, 38, w, 17)
        c.rect(21, 34, 26, 39, BROWN[2]), poly(c, [(17, 38), (22, 37), (25, 43), (20, 44)], w[0]), poly(c, [(31, 38), (26, 37), (24, 43), (28, 44)], w[1])
        c.rect(24, 43, 24, 45, w[2])
    _layer(cv, body)

    def head(c):
        for x, y in ((12, 20), (11, 25), (13, 30), (36, 20), (37, 25), (35, 30)):
            hs.ellipse(c, x, y, 3.8, 3.8, [h[0], h[0], h[1], h[1]])
        _face(c, 24, 25, 11, 12, BROWN, .84)
        for x in range(14, 35, 3):
            hs.ellipse(c, x, 16 + abs(x - 24) * .25, 2.8, 3, [h[0], h[0], h[1], h[1]])
    _layer(cv, head)

    def hat(c):
        hs.ellipse(c, 24, 11, 10, 8, [w[0], w[0], w[1], w[2]])
        c.rect(14, 11, 33, 13, y3[0]), c.rect(27, 11, 33, 13, y3[1])
        disc(c, 24, 15, 20, 3.4, w[1]), disc(c, 23, 14.2, 18, 2.2, w[0])
        for x in range(5, 44):
            if c.get(x, 17) and x % 2:
                c.set(x, 17, w[2])
    _layer(cv, hat)
    _brows(cv, 24, 21, 5.6, h[1], 5, 1)
    _eyes(cv, 24, 25, 5.6, 3, 4, 0, True)
    _nose(cv, 24, 28, BROWN, True), _cheeks(cv, 24, 30, 7.6, pink), _smile(cv, 24, 32, 4, BROWN[3], P_PAPER)
    cv.rect(21, 35, 26, 35, BROWN[2])

    def bee(c):                                           # one of hers, come along
        hs.ellipse(c, 7.6, 8.4, 3.4, 2.4, [y3[0], y3[0], y3[0], y3[1]])
        c.rect(6, 7, 6, 10, P_INK), c.rect(8, 6, 8, 10, P_INK)
        disc(c, 8.4, 5, 1.9, 1.5, w[0]), disc(c, 5.4, 5.4, 1.5, 1.3, w[1])
    _layer(cv, bee)
    return _frame(cv)


def _p_moss():
    n, w = [(104, 116, 156), (68, 76, 116), (44, 48, 84)], [P_PAPER, (212, 220, 228), (152, 164, 188)]
    y3 = [(255, 224, 112), (232, 156, 56)]
    cv = _page((60, 72, 116), (96, 104, 148))
    for x, y in ((7, 7), (40, 9), (36, 5), (5, 18), (43, 20)):
        cv.set(x, y, y3[0])

    def body(c):
        _shoulders(c, 38, n, 20)
        poly(c, [(12, 38), (18, 35), (21, 46), (14, 46)], n[0]), poly(c, [(36, 38), (30, 35), (27, 46), (34, 46)], n[2])
    _layer(cv, body)

    def head(c):
        _ears(c, 24, 23, 11, SKIN), _face(c, 24, 23, 11, 12, SKIN, .9)
        for x in (12, 13, 35, 34):
            c.rect(x, 18, x, 25, w[1])
    _layer(cv, head)

    def beard(c):
        for y in range(24, 46):
            for x in range(9, 40):
                dx, dy = (x + .5 - 24) / 13.4, (y + .5 - 30) / 14.5
                if dx * dx + (dy * dy if dy > 0 else dy * dy * 4) > 1 + (.12 if (x // 2) % 2 else 0):
                    continue
                if y < 29 and abs(x + .5 - 24) < 10.5 - (y - 24) * .9:
                    continue
                f = (x + int(2.2 * math.sin(y * .5 + abs(x - 24) * .3))) % 5
                c.set(x, y, w[2] if f == 0 and y > 32 or dx > .74 else w[1] if f == 3 or dx > .5 else w[0])
    _layer(cv, beard)

    def cap(c):
        for y in range(3, 17):
            for x in range(8, 40):
                dx, dy = (x + .5 - 24) / 14.2, (y + .5 - 13) / 9.6
                if dx * dx + dy * dy <= 1:
                    nd = -(dx * .7 + dy * .7)
                    c.set(x, y, n[0] if nd > .55 else n[1] if nd > -.35 else n[2])
        c.rect(11, 13, 36, 15, n[2]), poly(c, [(12, 15), (36, 15), (39, 18), (9, 18)], n[1]), c.rect(11, 17, 37, 17, n[2])
        disc(c, 24, 13.6, 2.4, 2.4, y3[0]), c.set(24, 14, y3[1])
    _layer(cv, cap)
    for s in (-1, 1):                                     # eyebrows like moths
        x = int(24 + s * 5.8)
        cv.rect(x - 3, 20, x + 2, 21, w[0]), cv.set(x + (-4 if s < 0 else 3), 21, w[0]), cv.set(x + (-4 if s < 0 else 3), 22, w[1])
        cv.rect(x - 2, 19, x + 1, 19, w[0]), cv.rect(x - 2, 22, x + 1, 22, w[2])
    _eyes(cv, 24, 23, 5.4, 2, 3)
    _nose(cv, 24, 27, SKIN, True)
    for s in (-1, 1):                                     # the moustache
        poly(cv, [(24, 30), (24 + s * 5, 30), (24 + s * 9, 33.6), (24 + s * 4, 34)], w[0])
        curve(cv, [(24 + s, 34), (24 + s * 5, 35), (24 + s * 9, 33)], w[2])
    cv.rect(22, 35, 25, 35, SKIN[3])
    for x in range(2, 18):                                # the lantern's light from below
        for y in range(38, 46):
            if cv.get(x, y) == n[0] and x + y > 48:
                cv.set(x, y, n[0])

    def lamp(c):
        c.rect(4, 36, 11, 45, y3[0]), c.rect(6, 38, 9, 45, P_PAPER), c.rect(3, 34, 12, 35, n[1]), c.rect(5, 32, 10, 33, n[1]), c.rect(4, 36, 4, 45, y3[1]), c.rect(11, 36, 11, 45, y3[1])
    _layer(cv, lamp)
    return _frame(cv)


def _p_teasel():
    v, k = [(200, 148, 232), (148, 92, 192), (96, 56, 140)], [(196, 136, 104), (140, 84, 80), (88, 48, 64)]
    red, gold = (228, 76, 72), (252, 208, 88)
    cv = _page((236, 212, 200), (248, 232, 216))

    def body(c):
        _shoulders(c, 38, v, 19)
        poly(c, [(18, 37), (30, 37), (26, 46), (22, 46)], P_PAPER)
        poly(c, [(15, 37), (19, 36), (23, 46), (17, 46)], v[0]), poly(c, [(33, 37), (29, 36), (25, 46), (31, 46)], v[2])
        poly(c, [(7, 40), (12, 38), (32, 46), (20, 46)], red)
        poly(c, [(20, 38), (24, 40), (28, 38), (28, 42), (24, 40.6), (20, 42)], gold)                          # a bow tie
    _layer(cv, body)

    def hair(c):                                          # combed up like a teasel's head, spine by spine
        for y in range(2, 25):
            t = (y - 2) / 22.0
            w = 11.4 * math.sin(min(1, t * 1.15 + .24) * math.pi / 2)
            for x in range(int(24 - w), int(24 + w) + 1):
                q = (x + .5 - 24) / w
                u = (q + 1) * 5.5                         # eleven locks, side by side, from the brow to the tip
                n, m = int(u), u - int(u)
                if y < 2 + (2 if m < .3 or m > .8 else 0) + abs(n - 5) * .4:
                    continue
                col = k[2] if m > .74 or q > .82 else k[0] if m < .36 and q < .3 else k[1]
                if y < 7 + abs(n - 5) and m < .74:
                    col = v[1] if q > 0 else v[0]         # their ends are lilac, as the plant's are
                c.set(x, y, col)
    _layer(cv, hair)

    def head(c):
        _ears(c, 24, 26, 10.6, SKIN), _face(c, 24, 26.5, 10.8, 11.6, SKIN, .84)
        for x in range(13, 36):
            for y in range(12, 18 + abs(x - 24) // 5 - 2 * (x % 4 == 0)):
                c.set(x, y, k[1] if x % 4 != 3 else k[2])
        c.rect(13, 18, 14, 25, k[1]), c.rect(33, 18, 34, 25, k[2])
    _layer(cv, head)
    for y in range(8, 16):                                # no line between his brow and his hair
        for x in range(11, 38):
            if cv.get(x, y) == P_INK and cv.get(x, y - 1) in k and cv.get(x, y + 1) in k + [P_INK] and 13 < x < 35:
                cv.set(x, y, k[1] if x % 4 != 3 else k[2])
    _brows(cv, 24, 21, 5.4, k[2], 5, 1, 2)
    _eyes(cv, 24, 25, 5.4, 3, 4)
    for y in range(19, 34):                               # a monocle on its cord
        for x in range(23, 38):
            d = math.hypot(x + .5 - 29.8, y + .5 - 27)
            if 3.9 <= d < 4.9:
                cv.set(x, y, gold)
    curve(cv, [(34, 29), (37, 34), (34, 41)], gold)
    _nose(cv, 24, 29, SKIN, True)
    for s in (-1, 1):                                     # the moustache, waxed
        curve(cv, [(24, 33), (24 + s * 5, 35), (24 + s * 8, 31)], k[2], 1), curve(cv, [(24, 32), (24 + s * 4, 34), (24 + s * 7, 31)], k[2], 1)
    cv.rect(21, 35, 26, 35, SKIN[3]), cv.rect(22, 36, 25, 36, SKIN[2])
    for row in cv.p:                                      # 15 colours: his deepest skin shade is his hair's
        for x in range(48):
            row[x] = k[1] if row[x] == SKIN[3] else row[x]
    return _frame(cv)


def _p_rusk():
    w, k = [P_PAPER, (228, 228, 220), (180, 184, 196)], [(156, 96, 60), (100, 56, 48)]
    r3, pink = [(248, 124, 92), (212, 64, 64)], (240, 140, 120)
    cv = _page((224, 196, 148), (244, 224, 180))

    def body(c):
        _shoulders(c, 38, w, 20)
        c.rect(14, 41, 15, 46, w[2]), c.rect(32, 41, 33, 46, w[2]), c.rect(16, 42, 31, 46, w[0])
        poly(c, [(15, 37), (33, 37), (28, 42), (20, 42)], r3[0]), poly(c, [(26, 37), (33, 37), (28, 42), (25, 42)], r3[1]), poly(c, [(22, 41), (26, 41), (28, 46), (24, 44), (20, 46)], r3[1])
    _layer(cv, body)

    def head(c):
        _ears(c, 24, 25, 12.4, SKIN), _face(c, 24, 26, 12.8, 11.8, SKIN, .96)
        c.rect(12, 18, 13, 24, k[0]), c.rect(34, 18, 35, 24, k[1])
    _layer(cv, head)

    def hat(c):
        for x, y, r in ((12.5, 10.5, 5.6), (35.5, 10.5, 5.6), (18, 8.6, 5.4), (30, 8.6, 5.4), (24, 9, 5.8)):
            hs.ellipse(c, x, y, r, r - .6, [w[0], w[0], w[1], w[2]])
        c.rect(13, 11, 34, 18, w[0]), c.rect(29, 11, 34, 18, w[1])
        for x in (16, 20, 24, 28, 32):
            c.rect(x, 13, x, 16, w[2])
        c.rect(12, 18, 35, 18, w[2])
    _layer(cv, hat)
    _brows(cv, 24, 21, 5.8, k[1], 5, 1, 2)
    _eyes(cv, 24, 25, 5.8, 2, 3)
    _cheeks(cv, 24, 29, 8.6, pink), _cheeks(cv, 24, 30, 8.6, pink), _nose(cv, 24, 27, SKIN, True)
    for s in (-1, 1):                                     # a broad moustache
        poly(cv, [(24, 30), (24 + s * 6, 30.4), (24 + s * 9.4, 32), (24 + s * 6, 34.4), (24, 33)], k[0] if s < 0 else k[1])
    cv.rect(20, 31, 22, 31, k[0]), cv.rect(21, 35, 26, 35, SKIN[3]), cv.rect(22, 36, 25, 36, r3[1])
    for x, y in ((17, 26), (15, 27), (16, 25), (33, 23), (34, 24)):                                            # flour
        cv.set(x, y, P_PAPER)
    return _frame(cv)


def _p_dot():
    k, r3 = [(116, 76, 64), (76, 44, 48), (52, 32, 44)], [(255, 132, 112), (232, 76, 76), (168, 44, 72)]
    pink = (240, 132, 112)
    cv = _page((252, 220, 140), (255, 236, 184))

    def body(c):
        _shoulders(c, 41, r3, 13, slope=3)
        c.rect(21, 37, 26, 41, TAN[2])
        for x, y in ((15, 44), (21, 43), (27, 45), (32, 43)):
            c.rect(x, y, x + 1, y + 1, P_PAPER)
        poly(c, [(17, 41), (31, 41), (24, 45)], P_PAPER)
    _layer(cv, body)
    for s in (-1, 1):                                     # two buns
        _layer(cv, lambda c, s=s: hs.ellipse(c, 24 + s * 13.5, 10, 6.2, 6, k + [k[2]]))
        cv.rect(int(24 + s * 10.6) - 1, 13, int(24 + s * 10.6), 16, r3[1])

    def head(c):
        disc(c, 24, 21, 15, 13.4, k[1]), _ears(c, 24, 28, 13, TAN), _face(c, 24, 27, 13.2, 12, TAN, .92)
        for y in range(7, 30):
            for x in range(8, 41):
                dx, dy = (x + .5 - 24) / 15.2, (y + .5 - 21) / 13.6
                if dx * dx + dy * dy <= 1 and y < 20 - (2 if (x // 4) % 2 else 0) + 16 * max(0, abs(dx) - .72):
                    nd = -(dx * .7 + dy * .7)
                    c.set(x, y, k[0] if .5 < nd < .72 or nd > .86 else k[1] if nd > -.4 else k[2])
        c.rect(24, 8, 24, 16, k[2])
    _layer(cv, head)
    _brows(cv, 24, 22, 6.4, k[1], 4, 1)
    _eyes(cv, 24, 25, 6.4, 4, 5, 0, True)
    _nose(cv, 24, 30, TAN), _cheeks(cv, 24, 31, 9, pink)
    _smile(cv, 24, 33, 3, TAN[3], r3[2], P_PAPER)
    return _frame(cv)


def portrait(name):
    return globals()["_p_" + name]()


# ---- the interface: 8x8 tiles, one palette of 15 -----------------------------------------------------------------------------------------
UI = dict(paper=(252, 244, 220), shade=(232, 216, 176), rule=(200, 180, 140), ink=(60, 44, 68), ink2=(132, 108, 112), white=(255, 255, 248),
          r1=(240, 132, 108), r2=(184, 60, 64), y1=(252, 208, 96), y2=(200, 132, 40), b1=(136, 188, 232), b2=(60, 104, 172),
          g1=(164, 208, 116), g2=(80, 140, 76), grey=(184, 176, 172))
_NINE = ["tl", "t", "tr", "l", "m", "r", "bl", "b", "br"]
UI_TILES = ["card_" + n for n in _NINE] + ["rule"] + ["box_" + n for n in _NINE] + \
           ["btn%d_%s" % (i, n) for i in range(4) for n in _NINE] + ["btnoff_" + n for n in _NINE] + ["tab_l", "tab_m", "tab_r"]


def _nine(part, draw, size=24):
    """One of nine tiles of a 24x24 picture."""
    cv = draw()
    i = _NINE.index(part)
    return crop(cv, (i % 3) * 8, (i // 3) * 8, 8, 8)


def _card():
    """A page of the notebook: a thin line, a soft shadow at the bottom and the right."""
    U, cv = UI, Canvas(24, 24)
    cv.rect(1, 1, 22, 22, U["ink2"]), cv.rect(2, 2, 21, 21, U["paper"])
    cv.rect(2, 2, 21, 2, U["white"]), cv.rect(2, 2, 2, 21, U["white"])
    cv.rect(3, 21, 21, 21, U["shade"]), cv.rect(21, 3, 21, 21, U["shade"])
    cv.rect(2, 23, 22, 23, U["rule"]), cv.rect(23, 2, 23, 23, U["rule"])
    for x, y in ((1, 1), (22, 1), (1, 22), (22, 22)):
        cv.set(x, y, None)
    for x, y in ((2, 2), (21, 2), (2, 21), (21, 21)):
        cv.set(x, y, U["ink2"])
    cv.set(23, 2, None), cv.set(2, 23, None)
    return cv


def _box():
    """The dialogue box: a double line of ink, its corners folded."""
    U, cv = UI, Canvas(24, 24)
    cv.rect(0, 0, 23, 23, U["ink"]), cv.rect(1, 1, 22, 22, U["paper"]), cv.rect(2, 2, 21, 21, U["ink2"]), cv.rect(3, 3, 20, 20, U["paper"])
    for a, b in ((0, 0), (1, 0), (0, 1)):
        for x, y in ((a, b), (23 - a, b), (a, 23 - b), (23 - a, 23 - b)):
            cv.set(x, y, None)
    for x, y in ((1, 1), (22, 1), (1, 22), (22, 22), (2, 0), (0, 2)):
        cv.set(x, y, U["ink"])
    for sx in (0, 1):                                     # the corners: small triangles of darker paper
        for sy in (0, 1):
            for j in range(5):
                for i in range(5 - j):
                    x, y = 2 + i, 2 + j
                    x, y = (23 - x) if sx else x, (23 - y) if sy else y
                    cv.set(x, y, U["ink2"] if i == 4 - j else U["shade"])
    return cv


def _btn(light, dark, off=False):
    U, cv = UI, Canvas(24, 24)
    line_ = U["ink"] if not off else U["ink2"]
    cv.rect(0, 0, 23, 23, line_), cv.rect(1, 1, 22, 21, light), cv.rect(1, 20, 22, 22, dark)
    cv.rect(2, 1, 21, 1, U["white"] if not off else U["paper"]), cv.set(1, 2, U["white"] if not off else U["paper"]), cv.set(2, 2, U["white"] if not off else U["paper"])
    for x, y in ((0, 0), (23, 0), (0, 23), (23, 23)):
        cv.set(x, y, None)
    for x, y in ((1, 1), (22, 1), (1, 22), (22, 22)):
        cv.set(x, y, line_)
    return cv


def ui_tile(name):
    """8x8. Nines: <set>_tl t tr l m r bl b br; tabs stand on a card's upper edge."""
    U = UI
    kind, _u, part = name.partition("_")
    if name == "rule":
        cv = Canvas(8, 8)
        cv.rect(0, 0, 7, 7, U["paper"])
        for x in (0, 1, 4, 5):
            cv.set(x, 6, U["rule"])
        return cv
    if kind == "card":
        return _nine(part, _card)
    if kind == "box":
        return _nine(part, _box)
    if kind == "tab":
        cv = Canvas(24, 8)
        cv.rect(1, 1, 22, 7, U["ink2"]), cv.rect(2, 2, 21, 7, U["shade"]), cv.rect(3, 2, 20, 2, U["white"])
        cv.set(1, 1, None), cv.set(22, 1, None), cv.set(2, 2, U["ink2"]), cv.set(21, 2, U["ink2"])
        return crop(cv, {"l": 0, "m": 8, "r": 16}[part], 0, 8, 8)
    if kind == "btnoff":
        return _nine(part, lambda: _btn(U["shade"], U["grey"], True))
    i = int(kind[3])
    a, b = (("r1", "r2"), ("y1", "y2"), ("b1", "b2"), ("g1", "g2"))[i]
    return _nine(part, lambda: _btn(U[a], U[b]))


# ---- backdrops: 128x128, they repeat ------------------------------------------------------------------------------------------------------
BACKDROPS = ["flowers", "water", "bark", "stones"]


def _leaf_shape(cv, x, y, a, ln, wd, cols, wrap=128, vein=True):
    """A big soft leaf from its foot (x, y) in the direction a."""
    ca, sa = math.cos(a), math.sin(a)
    n = int(ln) + 3
    for Y in range(int(y) - n, int(y) + n):
        for X in range(int(x) - n, int(x) + n):
            u = ((X + .5 - x) * ca + (Y + .5 - y) * sa) / ln
            v = -(X + .5 - x) * sa + (Y + .5 - y) * ca
            if not 0 <= u <= 1:
                continue
            w = wd * math.sin(math.pi * u ** .8) ** .8
            if abs(v) > w:
                continue
            c = cols[1] if v * (1 if ca > 0 else -1) < 0 else cols[2]
            if vein and abs(v) < .7:
                c = cols[0]
            elif vein and abs((u * ln - abs(v) * 1.1) % 9 - 4.5) < .5 and abs(v) < w - 1.5:
                c = cols[0] if c == cols[1] else cols[1]
            elif abs(v) > w - 1.1:
                c = cols[2] if c == cols[1] else cols[3]
            cv.set(X % wrap, Y % wrap, c)


def _b_flowers():
    cv = Canvas(128, 128)
    base = [(76, 120, 88), (88, 136, 92), (108, 152, 100), (124, 168, 108), (64, 104, 84), (56, 92, 80)]
    pale = [(196, 176, 196), (172, 144, 180), (148, 120, 160), (216, 196, 140)]
    cv.rect(0, 0, 127, 127, base[4])
    for x, w in ((14, 3), (50, 2), (84, 3), (112, 2), (34, 2), (70, 2)):                                      # far stems
        for y in range(128):
            X = int(x + 4 * math.sin(y * 2 * math.pi / 128 + x))
            cv.set(X % 128, y, base[5])
            for k in range(1, w + 1):
                cv.set((X + k) % 128, y, base[0])
    far = [base[0], base[0], base[4], base[5]]
    for x, y, a, ln, wd in ((20, 30, -.6, 40, 10), (60, 12, 2.5, 44, 11), (100, 50, -2.4, 40, 10), (40, 90, .4, 44, 11), (110, 110, -1.2, 42, 11), (6, 120, -.9, 38, 9)):
        _leaf_shape(cv, x, y, a, ln, wd, far, vein=False)
    near = [base[3], base[2], base[1], base[4]]
    for x, y, a, ln, wd in ((36, 60, -2.5, 38, 9), (38, 62, -.7, 42, 10), (92, 24, .5, 40, 10), (90, 22, 2.8, 34, 9), (74, 118, -2.2, 40, 10),
                            (76, 120, -.4, 40, 10), (4, 96, .9, 30, 8)):
        _leaf_shape(cv, x, y, a, ln, wd, near)
    for x, y, r in ((18, 14, 11), (66, 70, 12), (112, 76, 10), (52, 112, 9)):                                  # big pale flowers, out of focus
        for i in range(9):
            a = i * 2 * math.pi / 9
            px, py = x + r * .62 * math.cos(a), y + r * .62 * math.sin(a)
            for Y in range(int(py - r), int(py + r)):
                for X in range(int(px - r), int(px + r)):
                    if math.hypot(X + .5 - px, Y + .5 - py) < r * .38:
                        cv.set(X % 128, Y % 128, pale[0] if math.sin(a) < .3 else pale[1])
        for Y in range(y - r, y + r):
            for X in range(x - r, x + r):
                d = math.hypot(X + .5 - x, Y + .5 - y)
                if d < r * .36:
                    cv.set(X % 128, Y % 128, pale[3] if d < r * .28 else pale[2])
    return cv


def _b_water():
    cv = Canvas(128, 128)
    w = [(68, 120, 144), (80, 136, 156), (96, 152, 168), (124, 176, 184), (56, 104, 132)]
    g = [(104, 148, 96), (84, 128, 92), (64, 104, 88), (128, 168, 108)]
    t = 2 * math.pi / 128
    for y in range(128):
        for x in range(128):
            v = math.sin(t * (3 * y + 2 * x) + 1.6 * math.sin(t * (2 * x))) + math.sin(t * (5 * y - x) + 1.3 * math.sin(t * 3 * x + 1)) * .7
            cv.p[y][x] = w[4] if v < -1.15 else w[0] if v < .35 else w[1] if v < 1.15 else w[2]
            if 1.42 < v < 1.5:
                cv.p[y][x] = w[3]
    for cx, cy, r, a0 in ((26, 30, 15, .6), (92, 22, 11, 2.6), (70, 88, 17, -1.0), (16, 100, 10, 1.9), (116, 72, 9, 3.8)):
        for Y in range(cy - r - 3, cy + r + 4):
            for X in range(cx - r - 1, cx + r + 2):
                dx, dy = (X + .5 - cx) / r, (Y + .5 - cy) / (r * .8)
                d, a = dx * dx + dy * dy, math.atan2(dy, dx)
                notch = abs((a - a0 + math.pi) % (2 * math.pi) - math.pi) < .22 and d > .04
                sd = dx * dx + ((Y - 2 + .5 - cy) / (r * .8)) ** 2
                if d <= 1 and not notch:
                    ray = abs(((a - a0) * 9 / (2 * math.pi)) % 1 - .5) > .46 and d > .05
                    cv.set(X % 128, Y % 128, g[2] if d > .9 else g[3] if ray else g[0] if dx + dy < .2 else g[1])
                elif sd <= 1:
                    cv.set(X % 128, Y % 128, w[4])
    return cv


def _b_bark():
    cv = Canvas(128, 128)
    b = [(148, 120, 100), (128, 100, 88), (108, 84, 80), (88, 68, 72), (68, 52, 64)]
    m = [(124, 144, 92), (96, 120, 84)]
    t = 2 * math.pi / 128
    for y in range(128):
        for x in range(128):
            warp = 5 * math.sin(t * 2 * y + 1) + 3 * math.sin(t * 5 * y + t * x) + 2 * math.sin(t * 3 * x)
            p = (x + warp) / 16.0
            f = p - math.floor(p)                         # ridges 16 px wide, broken by cracks
            col = int(math.floor(p)) % 8
            q = (y + col * 23 + 4 * math.sin(t * 3 * x)) % 64
            c = b[4] if f < .10 else b[0] if f < .22 else b[1] if f < .55 else b[2] if f < .82 else b[3]
            if q < 2.2:
                c = b[4]
            elif q < 4 and f > .1:
                c = b[0]
            elif (x * 3 + y) % 13 == 0 and (y // 5 + col) % 3 == 0 and .2 < f < .8:
                c = b[3]
            cv.p[y][x] = c
    for cx, cy, r in ((30, 40, 12), (100, 92, 14), (72, 10, 8), (8, 108, 7)):
        for Y in range(cy - r, cy + r):
            for X in range(cx - r * 2, cx + r * 2):
                d = ((X - cx) / (r * 1.4)) ** 2 + ((Y - cy) / (r * .8)) ** 2
                if d < 1 - .5 * (leaf_light(X, Y) < 0) and cv.p[Y % 128][X % 128] != b[4]:
                    cv.set(X % 128, Y % 128, m[0] if leaf_light(X, Y) > .1 else m[1])
    return cv


def _b_stones():
    """Flat stones of the bank, close up: cells round points on a jittered grid."""
    cv = Canvas(128, 128)
    s = [(188, 184, 172), (168, 164, 156), (148, 144, 144), (124, 120, 128)]
    warm = [(200, 180, 152), (180, 160, 136), (156, 136, 120)]
    earth, dark, m = (112, 92, 80), (88, 72, 76), [(132, 152, 100), (104, 128, 92)]
    rnd = random.Random(21)
    pts = []
    for j in range(5):
        for i in range(4):
            pts.append((i * 32 + (j % 2) * 16 + rnd.uniform(-6, 6), j * 25.6 + rnd.uniform(-4, 4), rnd.random()))

    def near(x, y):
        ds = []
        for k, (px, py, _r) in enumerate(pts):
            dx = (x - px + 64) % 128 - 64
            dy = ((y - py + 64) % 128 - 64) * 1.25
            ds.append((math.hypot(dx, dy), k, dx, dy))
        ds.sort()
        return ds
    for y in range(128):
        for x in range(128):
            a, b = near(x, y)[:2]
            gap = b[0] - a[0]
            r = pts[a[1]][2]
            ramp = warm if r < .34 else s
            if gap < 3.0:
                c = dark if gap < 1.6 else earth
            else:
                nd = -(a[2] * .6 + a[3] * .8) / 16.0
                edge = gap < 5.2
                c = ramp[0] if edge and nd > .25 else ramp[2] if edge and nd < -.1 else ramp[1]
                if not edge and ((x * 7 + y * 13) % 61 == 0 or (x * 5 - y * 9) % 97 == 0):
                    c = ramp[2]
                if ramp is s and r > .8 and edge and nd < -.45:
                    c = s[3]
            if 2 < gap < 6 and r > .72 and leaf_light(x, y) > -.1 and a[3] > 0:
                c = m[0] if leaf_light(x, y) > .2 else m[1]
            cv.p[y][x] = c
    return cv


def backdrop(name):
    return globals()["_b_" + name]()


# ---- the stump show: the arena seen from above ---------------------------------------------------------------------------------------------
PZ = dict(c0=(252, 232, 184), c1=(240, 212, 156), c2=(224, 188, 128), c3=(200, 156, 100), k1=(168, 116, 76), k2=(124, 80, 60), k3=(84, 52, 52), o=(52, 32, 48),
          m1=(152, 196, 92), m2=(100, 152, 76), g1=(148, 196, 92), g2=(128, 176, 84), g3=(104, 152, 72), g4=(76, 120, 68), w=(255, 248, 224))
PZ["m1"], PZ["m2"] = PZ["g1"], PZ["g3"]


def arena():
    """224x224: a sawn stump from above; the left half mirrored."""
    cv = Canvas(224, 224)
    C = 112.0
    for y in range(224):
        for x in range(112):
            dx, dy = x + .5 - C, y + .5 - C
            a = math.atan2(dy, -dx)                       # 0 to the left; symmetric by the mirror
            r = math.hypot(dx, dy)
            R = 108.5 + 1.5 * math.cos(4 * a) + .8 * math.cos(12 * a) + .6 * math.sin(a) * math.cos(8 * a)
            if r > R:
                continue
            t = r / R
            if r > R - 1.4:
                c = PZ["o"]
            elif r > R - 11:                              # the bark: ridges
                f = (a * 40 / math.pi + .6 * math.sin(r * .8)) % 1.0
                c = PZ["k3"] if f < .24 else PZ["k2"] if f < .62 else PZ["k1"]
                if r < R - 9.4:
                    c = PZ["k3"]
            elif r > R - 13.5:
                c = PZ["w"] if dy < 0 else PZ["c0"]
            else:
                q = r + 2.2 * math.cos(6 * a) * t + 1.4 * math.cos(3 * a + 1) * t          # the years
                step = 9.0
                k = q % step
                ring_ = int(q // step)
                c = PZ["c1"] if ring_ % 2 else PZ["c0"]
                if k < 1.0:
                    c = PZ["c3"] if ring_ % 3 == 0 else PZ["c2"]
                if q < 5:
                    c = PZ["c3"] if q > 2.4 else PZ["k1"]
            cv.p[y][x] = c
    # cracks from the heart, and moss on the bark
    for a, r0, r1 in ((.5, 30, 92), (-.9, 46, 93), (1.32, 60, 93)):
        for i in range(int((r1 - r0) * 2)):
            r = r0 + i / 2.0
            aa = a + .03 * math.sin(r * .22)
            x, y = C - r * math.cos(aa), C + r * math.sin(aa)
            cv.set(int(x), int(y), PZ["k1"] if r > r0 + 14 else PZ["c3"])
            if r > r0 + 34:
                cv.set(int(x), int(y) + 1, PZ["k2"])
    for a0, w in ((-.35, .16), (.95, .2), (-1.25, .12), (.25, .1)):
        for y in range(224):
            for x in range(112):
                dx, dy = x + .5 - C, y + .5 - C
                r, a = math.hypot(dx, dy), math.atan2(dy, -dx)
                e = abs(a - a0) / w
                if e < 1 and 95 + 5 * e < r < 107 - 3 * e and cv.p[y][x] is not None and cv.p[y][x] != PZ["o"] and leaf_light(x, y) > -.3 - .2 * (1 - e):
                    cv.p[y][x] = PZ["m1"] if leaf_light(x, y) > .15 else PZ["m2"]
    return mirror(cv)


def arena_ground():
    """64x64, repeating: the trodden grass round the stump."""
    cv = Canvas(64, 64)
    cv.rect(0, 0, 63, 63, PZ["g2"])
    rnd = random.Random(8)
    for i in range(34):
        x, y, k = rnd.randrange(64), rnd.randrange(64), rnd.randrange(3)
        for a, b, c in (((0, 0, "g1"), (0, 1, "g3"), (2, 0, "g1"), (2, 1, "g3"), (1, 1, "g1"), (1, 2, "g3")), ((0, 0, "g3"), (1, -1, "g3")),
                        ((0, 0, "g1"), (1, 1, "g1"), (1, 2, "g4"), (3, 1, "g1"), (2, 2, "g4")))[k]:
            cv.set((x + a) % 64, (y + b) % 64, PZ[c])
    for x, y in ((12, 40), (46, 12), (52, 54)):
        for a, b in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            cv.set((x + a) % 64, (y + b) % 64, PZ["w"])
        cv.set(x, y, PZ["c3"])
    return cv


# ---- the sheets ------------------------------------------------------------------------------------------------------------------------------
def _shelves(items, width=256, gap=0):
    """[(name, canvas)] -> one canvas."""
    x = y = h = 0
    pos = []
    for _n, c in items:
        if x + c.w > width:
            x, y, h = 0, y + h + gap, 0
        pos.append((x, y))
        x, h = x + c.w + gap, max(h, c.h)
    out = Canvas(width, y + h)
    for (_n, c), (px, py) in zip(items, pos):
        out.paste(c, px, py)
    return out


EDGE_CASES = [dict(), dict(n=0, nw=0, ne=0), dict(s=0, sw=0, se=0), dict(w=0, nw=0, sw=0), dict(e=0, ne=0, se=0),
              dict(n=0, w=0, nw=0, ne=0, sw=0), dict(n=0, e=0, nw=0, ne=0, se=0), dict(s=0, w=0, sw=0, se=0, nw=0), dict(s=0, e=0, sw=0, se=0, ne=0),
              dict(nw=0), dict(ne=0), dict(sw=0), dict(se=0)]


def all_same(d):
    s = dict(SAME)
    s.update({k: bool(v) for k, v in d.items()})
    return s


def sheets():
    """name -> Canvas: every picture of this module."""
    out = collections.OrderedDict()
    g = []
    for k in GROUND_KINDS:
        for v in range(4):
            g.append((k, ground_tile(k, SAME, v)))
        for e in EDGE_CASES[1:]:
            g.append((k, ground_tile(k, all_same(e), 0)))
    out["ground"] = _shelves(g)
    for grp, nm in zip("abcd", ("plants", "trees", "built", "room")):
        out[nm] = _shelves([(n, o.draw()) for n, o in OBJECTS.items() if o.group == grp])
    for grp in ("hero", "people1", "people2", "props"):
        out[grp] = _shelves([(r[0], sprite(r[0], f)) for r in SPRITES if r[4] == grp for f in range(r[3])], 128 if grp != "props" else 256)
    out["portraits"] = _shelves([(n, portrait(n)) for n in PORTRAITS], 192)
    out["ui"] = _shelves([(n, ui_tile(n)) for n in UI_TILES], 128)
    for n in BACKDROPS:
        out["backdrop_" + n] = backdrop(n)
    out["arena"] = arena()
    out["arena_ground"] = arena_ground()
    return out


def write_all(out):
    """Every sheet, as <out>/world/<name>.png."""
    d = os.path.join(out, "world")
    os.makedirs(d, exist_ok=True)
    for n, cv in sheets().items():
        cv.image().save(os.path.join(d, n + ".png"), optimize=True)


# ---- counting ---------------------------------------------------------------------------------------------------------------------------------
def _tiles_of(cv, seen):
    """Adds a canvas's 8x8 tiles to the set seen (flips count as one, empty ones not at all)."""
    for ty in range(0, cv.h, 8):
        for tx in range(0, cv.w, 8):
            t = tuple(tuple(cv.p[ty + y][tx:tx + 8]) for y in range(8))
            if all(c is None for r in t for c in r):
                continue
            h = tuple(r[::-1] for r in t)
            seen.add(min((t, h, t[::-1], h[::-1]), key=repr))
    return seen


def _colours(cvs):
    s = set()
    for cv in cvs:
        for r in cv.p:
            s.update(r)
    s.discard(None)
    return s


def check(verbose=True):
    """The counts of tiles and colours; raises when a palette is too big."""
    res = []

    def rep(name, n, cap, what):
        res.append("%-22s %4d %s%s" % (name, n, what, "" if n <= cap else "   TOO MANY (%d)" % cap))
        return n <= cap
    ok = True
    ground, seen = [], set()
    for k in GROUND_KINDS:
        n0 = len(seen)
        for v in range(4):
            for m in range(256 if k not in ("grass", "wall", "floor") else 16):
                keys = ("n", "e", "s", "w", "ne", "nw", "se", "sw")
                cv = ground_tile(k, {q: bool(m >> i & 1) for i, q in enumerate(keys)}, v)
                assert all(c is not None for r in cv.p for c in r)
                ground.append(cv), _tiles_of(cv, seen)
        res.append("  ground %-13s %4d tiles" % (k, len(seen) - n0))
    ok &= rep("ground", len(seen), 300, "tiles") & rep("ground", len(_colours(ground)), 15, "colours")
    alls = set()
    for grp in "abcd":
        cvs = []
        for n, o in OBJECTS.items():
            if o.group != grp:
                continue
            cv = o.draw()
            assert (cv.w, cv.h) == (o.w * 16, o.h * 16), n
            cvs.append(cv)
            n0 = len(alls)
            _tiles_of(cv, alls)
            res.append("  %s %-18s %4d tiles" % (grp, n, len(alls) - n0))
        ok &= rep("objects " + grp, len(_colours(cvs)), 15, "colours")
    ok &= rep("objects", len(alls), 640, "tiles")
    for grp in ("hero", "people1", "people2", "props"):
        ok &= rep(grp, len(_colours([sprite(r[0], f) for r in SPRITES if r[4] == grp for f in range(r[3])])), 15, "colours")
    for n in PORTRAITS:
        cv = portrait(n)
        assert (cv.w, cv.h) == (48, 48)
        ok &= rep("portrait " + n, len(_colours([cv])), 15, "colours")
    ok &= rep("ui", len(_colours([ui_tile(n) for n in UI_TILES])), 15, "colours")
    for n in BACKDROPS:
        ok &= rep("backdrop " + n, len(_colours([backdrop(n)])), 15, "colours")
        ok &= rep("backdrop " + n, len(_tiles_of(backdrop(n), set())), 256, "tiles")
    ok &= rep("arena", len(_colours([arena(), arena_ground()])), 15, "colours")
    s = _tiles_of(arena(), set())
    ok &= rep("arena", len(s), 400, "tiles")
    ok &= rep("arena ground", len(_tiles_of(arena_ground(), set())), 64, "tiles")
    if verbose:
        print("\n".join(res))
    return ok


# ---- a mock-up of the game, to judge the pictures together -----------------------------------------------------------------------------------
SCENE = """
wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww
wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww
gggggggggggggggggggggggggggggggg
gggggggggggggggggggggggggggggggg
gllllllllllgggggggllllllllllgggg
gllllllllllgggggggllllllllllgggg
gllllllllllgggggggllllllllllgggg
gllllllllllgggggggllllllllllgggg
gllllllllllgggggggllllccllllgggg
gllllllllllgggggggllllccllllgggg
gllllppllllgggggggllllccllllgggg
ggggpppppppppppppppppccccccppppp
ggggpppppppppppppppppccccccppppp
gggggggggggppggggggggccccccggggg
gggggggggggppgggggggggggpppggggg
ggggggggggpppgggggggggggpppggggg
gggggggggpppgggggggggggggppggggg
gaaaaaaggppgggaaaaaaaggggppggggg
aaaaaaaaappggaaaaaaaaaggggpggggg
aaaaaaaaaaaggaaaaaaaaaaggppgssss
aaaaaaaaaaaggggaaaaaaagggppsssss
gaaaaaaaaaggggggggggggggppssssss
ggaaaaaaggggggggggggggggpsssssss
ggggggggggggggggggggggggssssssss
gggggggggggggggggggggggggsssssss
"""
SCENE_OBJ = [(x, 0, "wood") for x in range(0, 32, 2)] + [
    ("station", 2, 4), ("house_a", 19, 3), ("bakery", 25, 3), ("lamp", 20, 8), ("longgrass", 5, 14), ("postbox", 11, 10), ("bench", 26, 9), ("well", 23, 8), ("hive", 1, 8),
    ("hedge_l", 11, 5), ("hedge_m", 12, 5), ("honeysuckle", 13, 5), ("hedge_m", 14, 5), ("bramble", 15, 5), ("hedge_r", 16, 5),
    ("tree", 28, 13), ("birch", 0, 12), ("tree_small", 16, 1), ("roses", 12, 8), ("buddleia", 15, 8), ("sign", 13, 12),
    ("showstump", 20, 13), ("old_oak", 26, 16), ("sheet", 14, 13), ("logs", 21, 21), ("stump", 24, 19), ("stone", 28, 23), ("stone_up", 30, 23), ("rock", 24, 22),
    ("longgrass", 2, 14), ("longgrass", 3, 14), ("longgrass", 4, 14), ("longgrass", 3, 15), ("longgrass", 4, 15), ("longgrass", 5, 15), ("longgrass", 4, 16),
    ("daisies", 6, 14), ("poppies", 7, 14), ("knapweed", 7, 15), ("clover", 8, 14), ("trefoil", 6, 16), ("thyme", 31, 21), ("hogweed", 14, 16), ("nettle", 18, 15),
    ("nettle_fly", 17, 15), ("willowherb", 12, 21), ("willowherb", 13, 21), ("reeds", 0, 17), ("reeds", 1, 16), ("reeds", 11, 18), ("lily", 3, 19), ("lily", 5, 20),
    ("lily", 18, 19), ("pier_v", 7, 17), ("pier_v", 7, 18), ("pier_v", 7, 19),
    ("fence_post", 14, 22), ("fence_h", 15, 22), ("fence_h", 16, 22), ("gate_open", 17, 22), ("gate_shut", 19, 22), ("poppies", 19, 17), ("daisies", 20, 17)]
SCENE_PEOPLE = [("tansy", 0, 10, 12), ("sorrel", 0, 7, 11), ("fern", 4, 13, 14), ("reed", 0, 7, 18), ("clover", 0, 2, 10), ("teasel", 0, 22, 12), ("rusk", 6, 27, 10),
                ("dot", 0, 24, 11), ("moss", 0, 25, 22), ("tansy", 5, 4, 14), ("tansy", 7, 8, 21), ("tansy", 6, 17, 12)]
CODES = dict(g="grass", l="lawn", p="path", a="water", s="sand", c="cobble", w="grass", f="floor", W="wall")


def compose(rows, objs, people):
    """A map of letters, its objects and its people, drawn as the game would: ground, objects, people, what is over them."""
    H, W = len(rows), len(rows[0])
    cv = Canvas(W * 16, H * 16)

    def kind(x, y):
        return CODES[rows[min(H - 1, max(0, y))][min(W - 1, max(0, x))]]
    for y in range(H):
        for x in range(W):
            k = kind(x, y)
            s = {n: kind(x + a, y + b) == k for n, a, b in (("n", 0, -1), ("s", 0, 1), ("w", -1, 0), ("e", 1, 0), ("nw", -1, -1), ("ne", 1, -1), ("sw", -1, 1), ("se", 1, 1))}
            h = (x * 73856093 ^ y * 19349663) >> 3
            cv.paste(ground_tile(k, s, [0, 1, 0, 2, 0, 1, 0, 3][h % 8]), x * 16, y * 16)
    top = Canvas(cv.w, cv.h)
    cache = {}
    for o in objs:
        name, x, y = o if isinstance(o[0], str) else (o[2], o[0], o[1])
        if name not in cache:
            cache[name] = OBJECTS[name].draw()
        cv.paste(cache[name], x * 16, y * 16)
        for j, row in enumerate(OBJECTS[name].over):
            for i, c in enumerate(row):
                if c == "^":
                    top.paste(crop(cache[name], i * 16, j * 16, 16, 16), (x + i) * 16, (y + j) * 16)
    for n, f, x, y in sorted(people, key=lambda p: p[3]):
        cv.paste(sprite(n, f), x * 16, y * 16 - 9)
    cv.paste(top, 0, 0)
    return cv


ROOM = ["WWWWWWWWWWWW", "WWWWWWWWWWWW"] + ["ffffffffffff"] * 7
ROOM_OBJ = [("window", 5, 0), ("window", 9, 0), ("bookshelf", 0, 1), ("bookshelf", 2, 1), ("rear_table", 4, 2), ("stove", 11, 1), ("bed", 0, 5), ("desk", 9, 5), ("stool", 8, 6),
            ("rug", 4, 5), ("mat", 5, 8), ("pot", 11, 4), ("pot", 3, 3)]


def preview(path):
    rows = SCENE.strip().split("\n")
    a = compose(rows, SCENE_OBJ, SCENE_PEOPLE)
    a.image().resize((a.w * 2, a.h * 2), 0).save(path)
    base = os.path.splitext(path)[0]
    r = compose(ROOM, ROOM_OBJ, [("tansy", 3, 5, 5), ("sorrel", 0, 7, 5)])
    r.image().resize((r.w * 3, r.h * 3), 0).save(base + "-room.png")
    im = Image.new("RGB", (1060, 2400), (120, 150, 110))
    x = y = h = 0
    for n, cv in sheets().items():
        k = 3 if n in ("hero", "people1", "people2", "portraits", "ui") else 2
        if n == "props":
            k = 2
        if n.startswith("backdrop") or n.startswith("arena"):
            k = 1
        p = cv.image().convert("RGBA")
        d = p.load()
        for Y in range(p.height):
            for X in range(p.width):
                if d[X, Y][:3] == hs.MAG:
                    d[X, Y] = (0, 0, 0, 0)
        p = p.resize((p.width * k, p.height * k), 0)
        if x + p.width > im.width:
            x, y, h = 0, y + h + 8, 0
        im.paste(p, (x, y), p)
        x, h = x + p.width + 8, max(h, p.height)
    im.crop((0, 0, im.width, min(im.height, y + h))).save(base + "-sheet.png")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(GAME, "art"))
    ap.add_argument("--preview", metavar="FILE", help="write a mock-up scene at 2x, FILE-room and FILE-sheet, and no sheets")
    ap.add_argument("--check", action="store_true", help="count the tiles and the colours")
    a = ap.parse_args(argv)
    if a.check:
        return 0 if check() else 1
    if a.preview:
        preview(a.preview)
        return 0
    write_all(a.out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
