#!/usr/bin/env python3
"""Wingcase: the old wood, code-drawn with the kit of art_world.py (DESIGN.md, "Art contract"; docs/art-direction.md).

  ground_tile(kind, same, variant)   16x16, opaque: grass (forest floor), lawn (a clearing), path, water (the spring), sand (leaf litter)
  OBJECTS                            name -> Obj(w, h, group, solid, over, draw), groups a, b, c, d of 15 colours
  BACKDROPS, backdrop(name)          128x128, they repeat
  PERCH                              plant -> the pixel an insect's middle sits on
  JARS3                              jar_table: the top-left pixel of the 16x16 inside each of the three jars
  MINI                               object or ground -> a colour of art_world.UI for the notebook's map

It also holds what the four new habitats share: the tent, the jar table, the signpost, compose, check and preview (art_stream.py,
art_heath.py and art_town.py import them from here).

    python3 games/wingcase/tools/art_wood.py [--preview FILE] [--check]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
"""
import argparse
import collections
import math
import os
import random
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import art_world as aw  # noqa: E402

hs = aw.hs
Canvas, Obj, _o = aw.Canvas, aw.Obj, aw._o
stamp, line, curve, poly, disc, mirror, under, crop = aw.stamp, aw.line, aw.curve, aw.poly, aw.disc, aw.mirror, aw.under, aw.crop
foliage, leaf_light, pick = aw.foliage, aw.leaf_light, aw.pick


# ---- shared: drawing ---------------------------------------------------------------------------------------------------------
def rim(cv, c, sh=None):
    """The outline of a drawing, not of its shadow sh."""
    aw._outline_not(cv, c, sh)
    return cv


def recolour(cv, pairs):
    """Every colour changed by the dictionary pairs; a colour that is not in it is a mistake."""
    for row in cv.p:
        for x, c in enumerate(row):
            if c is not None:
                row[x] = pairs[c]
    return cv


def repaint(src, dst, **other):
    """The dictionary for recolour: the palette src's names in the palette dst; other: src's name = dst's name."""
    return {c: dst[other.get(k, k)] for k, c in src.items() if other.get(k, k) in dst}


def leaf(cv, x, y, a, ln, wd, light, dark, vein=None):
    """A small leaf from its foot (x, y) in the direction a (radians, 0 = right)."""
    ca, sa = math.cos(a), math.sin(a)
    n = int(ln) + 2
    for Y in range(int(y) - n, int(y) + n + 1):
        for X in range(int(x) - n, int(x) + n + 1):
            u = ((X + .5 - x) * ca + (Y + .5 - y) * sa) / ln
            v = -(X + .5 - x) * sa + (Y + .5 - y) * ca
            if 0 <= u <= 1 and abs(v) <= wd * math.sin(math.pi * u ** .8) ** .8:
                c = light if v * (1 if ca > 0 else -1) < 0 else dark
                cv.set(X, Y, vein if vein and abs(v) < .55 and u < .85 else c)


def frond(cv, pts, w, light, dark, rib, gap=3.0, wd=.8, back=None):
    """A fern leaf along a quadratic curve: narrow leaflets in pairs, longest near its foot; back = the dark between them."""
    (ax, ay), (bx, by), (dx, dy) = pts
    n = int(math.hypot(ax - bx, ay - by) + math.hypot(dx - bx, dy - by)) * 4 + 1
    way, last, dist, foot = [], (ax, ay), 0.0, []
    for i in range(n + 1):
        t = i / float(n)
        x = (1 - t) ** 2 * ax + 2 * t * (1 - t) * bx + t * t * dx
        y = (1 - t) ** 2 * ay + 2 * t * (1 - t) * by + t * t * dy
        dist += math.hypot(x - last[0], y - last[1])
        last = (x, y)
        way.append((dist, x, y, math.atan2((1 - t) * (by - ay) + t * (dy - by), (1 - t) * (bx - ax) + t * (dx - bx))))
    k = gap
    for d, x, y, a in way:
        if d >= k and d < dist - .5:
            k += gap
            foot.append((x, y, a, max(1.6, w * min(1.0, .35 + 2.6 * d / dist) * (1 - d / dist) ** .7)))
    for q in ((1, 0) if back else (0,)):
        for x, y, a, ln in foot:
            for s in (-1, 1):
                b = a + s * 1.12
                if q:
                    leaf(cv, x, y, b, ln, wd + gap * .5, back, back)
                else:
                    c = light if math.sin(b) < -.15 or (abs(math.sin(b)) <= .15 and math.cos(b) < 0) else dark
                    leaf(cv, x, y, b, ln, wd, c, c if wd < 1.6 else dark)
    curve(cv, pts, rib)


def log_x(cv, x0, x1, cy, r, ramp, seed=1, grain=9):
    """The bark of a trunk that lies from left to right: light on top, dark below, broken by short grooves."""
    rnd = random.Random(seed)
    for y in range(int(cy - r), int(cy + r) + 1):
        f = (y + .5 - (cy - r)) / (2.0 * r)
        if not 0 <= f <= 1:
            continue
        c = ramp[0] if f < .2 else ramp[1] if f < .52 else ramp[2] if f < .84 else ramp[3]
        for x in range(x0, x1 + 1):
            cv.set(x, y, c)
    for i in range((x1 - x0) * int(2 * r) // (grain * 4)):
        x, f = rnd.randrange(x0, max(x0 + 1, x1 - 4)), rnd.uniform(.12, .92)
        y = int(cy - r + 2 * r * f)
        c = ramp[1] if f < .2 else ramp[2] if f < .52 else ramp[3]
        for k in range(rnd.choice((3, 4, 6))):
            if x + k <= x1:
                cv.set(x + k, y, c)


def cut_end(cv, cx, cy, rx, ry, light, mid, dark):
    """A sawn end: rings, a rim of bark."""
    for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            d = math.hypot((x + .5 - cx) / rx, (y + .5 - cy) / ry)
            if d <= 1:
                k = 1.0 / min(rx, ry)
                cv.set(x, y, dark if d > 1 - k else mid if .52 < d < .52 + k * .9 or d < k * .8 else light)


def conifer(cv, cx, top, bottom, w, tiers, ramp, dark):
    """Branches in storeys, each hanging over the next one; the light from the top-left."""
    H = float(bottom - top)
    for k in range(tiers - 1, -1, -1):
        y0 = top + H * k / (tiers + .8) - (2 if k else 0)
        h = H * 1.75 / (tiers + .8)
        W = w * (.36 + .64 * (k + .6) / (tiers - .4)) if tiers > 1 else w
        for x in range(int(cx - W) - 1, int(cx + W) + 1):
            u = (x + .5 - cx) / W
            if abs(u) > 1:
                continue
            a = y0 + h * abs(u) ** 1.25 * .82
            b = y0 + h - 1.6 * abs(u) + (1.6 if int(abs(x + .5 - cx)) % 4 < 2 else -.6)
            for y in range(int(a), int(b) + 1):
                v = (y - y0) / h
                nd = .62 - 1.05 * v - .42 * u + leaf_light(x, y + k, .42)
                c = pick(nd, ramp, (.42, .02, -.42))
                if y >= int(b) - 1 and v > .55:
                    c = dark
                cv.set(x, y, c)


# ---- shared: the field station's camp, group d ---------------------------------------------------------------------------------------
KD = dict(o=(40, 26, 48), r1=(255, 184, 128), r2=(224, 96, 56), r3=(172, 52, 44), r4=(112, 32, 48),      # the wing cases of the station
          W=(255, 250, 236), c=(236, 212, 168), G1=(212, 236, 236), G2=(144, 188, 204), y=(255, 216, 96),
          w1=(212, 160, 104), w2=(164, 112, 76), w3=(112, 72, 60), g=(92, 148, 96), sh=(60, 92, 60))
SHELL = [KD["r1"], KD["r2"], KD["r3"], KD["r4"]]
JARS3 = [(16 * i, 4) for i in range(3)]          # jar_table: the insides touch (3 cells are 48 px): the glass stands in their outer columns


def camp(K):
    """A tent like the station's roof: two wing cases that part over the entrance."""
    cv = Canvas(48, 48)
    for y in range(4, 43):
        for x in range(1, 47):
            dx, dy = (x + .5 - 24) / 22.0, (y + .5 - 27) / 22.0
            lim = abs(dx) ** 2.2 + abs(dy) ** 2.2 if dy < 0 else abs(dx) ** 2.2 + (dy * .62) ** 4
            if lim > 1:
                continue
            u = (abs(x + .5 - 24) - 9) / 14.0
            nd = .72 - .95 * math.hypot(u, (y - 14) / 25.0) - .28 * dy - .22 * u * (-1 if dx < 0 else 1)
            c = pick(nd, SHELL, (.95, .30, -.16))
            a = abs(x + .5 - 24) / max(5.0, 22 * math.sqrt(max(.03, 1 - min(1, abs(dy)) ** 2.2)) if dy < 0 else 22)
            if .2 < a < .95 and abs(a * 4 - round(a * 4)) < .07 and y % 6 < 5 and y > 8:                    # the grooves
                c = SHELL[min(3, SHELL.index(c) + 1)]
            cv.set(x, y, c)
    for i in range(18):                                     # the gloss
        t = i / 17.0
        disc(cv, 14 - 6 * t, 12 + 11 * t * t, 1.5 * math.sin(math.pi * min(1, t + .1)) + .3, 1.2, K["r1"])
        disc(cv, 35 - 3.5 * t, 11 + 7 * t * t, 1.1 * math.sin(math.pi * min(1, t + .1)) + .2, 1.0, K["r1"])
    for y in range(5, 20):
        cv.set(23, y, K["r4"]), cv.set(24, y, K["r4"])
    poly(cv, [(20, 4), (28, 4), (24, 10)], K["w3"])
    # the entrance: canvas tied back on both sides, a lantern, a blanket
    poly(cv, [(24, 16), (35, 43), (13, 43)], K["r4"])
    poly(cv, [(24, 18), (33, 43), (15, 43)], K["c"])
    poly(cv, [(24, 21), (30.5, 43), (17.5, 43)], K["o"])
    for y in range(30, 43):                                 # warm light inside
        for x in range(17, 31):
            if cv.get(x, y) == K["o"] and math.hypot(x + .5 - 24, (y - 36) * .8) < 5.4:
                cv.set(x, y, K["w3"])
    cv.rect(20, 40, 27, 42, K["g"]), cv.rect(20, 40, 27, 40, K["W"])
    cv.rect(23, 25, 24, 27, K["w2"]), cv.rect(22, 28, 25, 32, K["y"]), cv.rect(23, 29, 23, 31, K["W"])
    for s in (-1, 1):                                       # feelers with brass clubs
        X = 24 if s > 0 else 23
        curve(cv, [(X + s * 3, 8), (X + s * 8, 6), (X + s * 9, 2)], K["o"], 2)
        cv.rect(X + s * 9 - (s < 0), 0, X + s * 9 + (s > 0), 1, K["y"])
    for x in (2, 45):                                       # pegs
        cv.rect(x, 40, x, 43, K["w2"])
    cv = under(cv, 25, 42.5, 22, 3.4, K["sh"])
    return rim(cv, K["o"], K["sh"])


def jar_table(K):
    """An outdoor table; three glasses side by side, a cloth tied over each."""
    cv = Canvas(48, 32)
    for x in (4, 39):                                       # trestle legs
        cv.rect(x, 24, x + 1, 30, K["w2"]), cv.rect(x + 2, 24, x + 3, 30, K["w3"])
    cv.rect(8, 27, 38, 28, K["w3"])
    cv.rect(1, 15, 46, 22, K["w1"]), cv.rect(1, 23, 46, 25, K["w2"]), cv.rect(1, 25, 46, 25, K["w3"]), cv.rect(0, 16, 0, 25, K["o"]), cv.rect(47, 16, 47, 25, K["o"])
    for i, (x, y) in enumerate(JARS3):
        cv.rect(x, y, x + 15, y + 15, K["G1"])
        cv.rect(x, y, x, y + 15, K["G2"]), cv.rect(x + 15, y, x + 15, y + 15, K["G2"]), cv.rect(x + 1, y + 15, x + 14, y + 15, K["G2"])
        cv.rect(x + 2, y + 3, x + 2, y + 8, K["W"]), cv.set(x + 2, y + 10, K["W"]), cv.rect(x + 13, y + 11, x + 13, y + 13, K["W"])
        cv.rect(x + 1, y + 16, x + 14, y + 16, K["o"]), cv.set(x, y + 15, K["o"]), cv.set(x + 15, y + 15, K["o"])
        cv.rect(x + 1, 2, x + 14, 3, K["W"]), cv.rect(x + 1, 3, x + 14, 3, K["c"]), cv.rect(x + 1, 4, x + 14, 4, K["r2"]), cv.rect(x + 2, 1, x + 13, 1, K["o"])
        cv.set(x + 1, 2, K["o"]), cv.set(x + 14, 2, K["o"]), cv.set(x, 3, K["o"]), cv.set(x + 15, 3, K["o"]), cv.set(x, 4, K["o"]), cv.set(x + 15, 4, K["o"])
        cv.rect(x + 4, 22, x + 11, 24, K["W"]), cv.rect(x + 5, 23, x + 9, 23, K["w3"])
    cv.rect(0, 5, 0, 18, K["o"]), cv.rect(47, 5, 47, 18, K["o"])
    cv = under(cv, 24, 29.5, 22, 2, K["sh"])
    return rim(cv, K["o"], K["sh"])


def signpost(K):
    """Two arrow boards on a post."""
    cv = Canvas(16, 32)
    cv.rect(7, 4, 8, 29, K["w2"]), cv.rect(7, 4, 7, 29, K["w1"]), cv.rect(9, 6, 9, 29, K["w3"]), cv.rect(7, 3, 9, 3, K["r2"])
    for y, s in ((7, 1), (15, -1)):
        for i in range(6):
            d = abs(i * 2 - 5) // 2
            x0, x1 = (2, 14 - d) if s > 0 else (1 + d, 13)
            cv.rect(x0, y + i, x1, y + i, K["c"] if i < 5 else K["w1"])
            if i == 0:
                cv.rect(x0, y, x1, y, K["W"])
        cv.rect(4, y + 2, 10, y + 2, K["w3"]), cv.rect(5, y + 4, 9, y + 4, K["w2"])
    rim(cv, K["o"])
    cv = under(cv, 8.5, 29.4, 4.6, 1.6, K["sh"])
    return cv


def noticeboard():
    """What is on tonight: papers under a little roof, beside the show stump."""
    cv = Canvas(16, 32)
    K = KD
    for x in (2, 12):
        cv.rect(x, 8, x + 1, 29, K["w2"]), cv.rect(x, 8, x, 29, K["w1"])
    cv.rect(1, 10, 14, 22, K["w2"]), cv.rect(1, 10, 14, 10, K["w3"]), cv.rect(1, 22, 14, 22, K["w3"])
    cv.rect(3, 12, 7, 18, K["W"]), cv.rect(4, 14, 6, 14, K["w3"]), cv.rect(4, 16, 5, 16, K["w3"]), cv.set(5, 12, K["r2"])
    cv.rect(9, 11, 12, 15, K["y"]), cv.set(10, 13, K["r3"]), cv.set(11, 13, K["r3"]), cv.rect(9, 17, 12, 20, K["G1"]), cv.rect(10, 18, 11, 18, K["w3"])
    for i, c in enumerate(("r1", "r2", "r2", "r3")):
        cv.rect(4 - i if i < 4 else 0, 5 + i, 11 + i, 5 + i, K[c])
    cv.rect(1, 9, 14, 9, K["r4"])
    cv = under(cv, 8.5, 29.4, 7, 1.6, K["sh"])
    return rim(cv, K["o"], K["sh"])


def camp_objects(K):
    """The three things every habitat has, in its own shadow colour."""
    return [("camp", _o(3, 3, "d", lambda: camp(K), ".../###/#.#", "^^^/.../...")),
            ("jar_table", _o(3, 2, "d", lambda: jar_table(K), ".../###", "^^^/...")),
            ("signpost", _o(1, 2, "d", lambda: signpost(K), "./#", "^/."))]


# ---- the ground ------------------------------------------------------------------------------------------------------------------------
GR = dict(m1=(116, 156, 80), m2=(84, 124, 72), m3=(64, 100, 64), m4=(40, 68, 56),                    # moss: light .. deep
          l1=(144, 184, 88), l2=(184, 212, 112),                                                   # where the sun comes down
          e1=(180, 140, 100), e2=(152, 112, 80), e3=(108, 76, 64), b=(204, 136, 72),               # soft earth, last year's leaves
          w1=(52, 96, 112), w2=(36, 64, 88))                                                       # the spring
WATER_GLINT = [(176, 220, 212), (104, 160, 168), (72, 124, 140)]
GROUND_KINDS = ["grass", "lawn", "path", "water", "sand"]

# fallen leaves on 16x16: (x, y, shape, colour, its dark side)
LEAVES3 = [["ab", ".b"], [".a", "ab"], ["aab", ".b."], ["a.", "ab"]]


def _fallen(cv, spots, a="b", b="e3"):
    for x, y, k in spots:
        stamp(cv, x, y, LEAVES3[k], dict(a=GR[a], b=GR[b]))


def _grass(v):
    """Moss, and a few brown leaves on it."""
    cv = Canvas(16, 16)
    cv.rect(0, 0, 15, 15, GR["m2"])
    for x, y, n in [((2, 3, 2), (11, 10, 3), (6, 13, 1), (14, 4, 1)), ((3, 9, 3), (12, 12, 2), (8, 3, 1)), ((12, 4, 3), (2, 13, 1), (7, 9, 2)),
                    ((4, 11, 2), (11, 2, 2), (13, 13, 1))][v]:
        aw._tufts(cv, [(x, y, n)], GR["m3"], GR["m1"])
    _fallen(cv, [(), ((13, 6, 1), (6, 13, 2)), ((3, 3, 2), (10, 12, 0), (8, 14, 1)), ((7, 7, 3),)][v], "e2" if v == 1 else "b")
    if v == 3:                                              # a small cushion of moss
        for x, y, w in ((2, 5, 3), (1, 6, 5), (2, 7, 4)):
            cv.rect(x, y, x + w - 1, y, GR["m1"])
        cv.rect(2, 8, 5, 8, GR["m3"]), cv.set(3, 5, GR["l1"]), cv.set(2, 6, GR["l1"])
    return cv


def _lawn(x, y, v):
    spots = [{(4, 5), (5, 5), (12, 12)}, {(2, 11), (3, 11), (11, 4), (12, 4)}, {(7, 3), (13, 9), (14, 9)}, {(3, 6), (10, 13), (11, 13)}][v]
    if (x, y) in spots:
        return GR["l2"]
    if v and (x - 1, y - 1) in spots:
        return GR["m1"]
    return GR["l1"]


def _path(x, y, v):
    for px, py, n in [((10, 11, 3), (3, 4, 2)), ((6, 10, 3), (12, 3, 2)), ((2, 12, 2), (9, 6, 3)), ((5, 3, 3), (12, 9, 2))][v]:
        if y == py and px <= x < px + n:
            return GR["e2"]
    if v == 2 and (x, y) in ((11, 12), (12, 12), (13, 11)):
        return GR["b"]
    if v == 2 and (x, y) in ((12, 13), (13, 12)):
        return GR["e3"]
    if v == 3 and ((y == 6 + (x > 5) + (x > 9) and 2 < x < 13) or (y == 7 + (x > 5) + (x > 9) and 3 < x < 13)):      # a root crosses the way
        return GR["e2"] if y == 6 + (x > 5) + (x > 9) else GR["e3"]
    return GR["e1"]


LITTER = [(1, 1, 2), (8, 0, 0), (12, 3, 1), (4, 4, 3), (0, 7, 0), (7, 6, 2), (13, 8, 3), (3, 10, 1), (9, 10, 0), (6, 13, 2), (12, 13, 0), (1, 13, 3)]


def _litter(v):
    """Leaves upon leaves."""
    cv = Canvas(16, 16)
    cv.rect(0, 0, 15, 15, GR["e2"])
    for i, (x, y, k) in enumerate(LITTER):
        if (i * 5 + v * 7) % 6 == 0 and v:
            continue
        stamp(cv, x, y, LEAVES3[(k + v * (i % 2)) % 4], dict(a=GR["b"] if (i + v) % 3 else GR["e1"], b=GR["e3"]))
    if v == 2:                                              # a twig
        line(cv, 3, 12, 11, 7, GR["m4"])
    if v == 3:
        aw._tufts(cv, [(10, 4, 3)], GR["m3"], GR["m1"])
    return cv


def _water(x, y, v):
    for i, (gx, gy, n) in enumerate([[(3, 5, 4)], [(6, 3, 4), (1, 11, 3)], [(9, 9, 4)], [(9, 6, 3), (4, 13, 3)]][v]):
        if y == gy and gx <= x < gx + n:
            return WATER_GLINT[(i + v) % 3]
        if y == gy + 1 and gx + 1 <= x < gx + n + 1:
            return WATER_GLINT[(i + v + 1) % 3]
    return GR["w1"]


def ground_tile(kind, same=None, variant=0):
    """16x16, opaque; same: n e s w ne nw se sw -> is the neighbour the same kind. The forest floor grows over every edge."""
    S = dict(aw.SAME)
    S.update(same or {})
    v = variant % 4 if all(S.values()) or kind == "grass" else 0
    if kind == "grass":
        return _grass(v)
    lit = _litter(v) if kind == "sand" else None
    fill = dict(lawn=_lawn, path=_path, water=_water, sand=lambda x, y, _v: lit.p[y][x])[kind]
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            d = aw._inside(x, y, S, 0, 1.0 if kind == "water" else 0.0)
            c = fill(x, y, v)
            if kind == "water":
                dn = y - aw._wob(x, 0) - 1 if not S["n"] else 99
                if d < 0:
                    c = GR["m1"] if d > -1.4 else GR["m2"]                  # wet moss on its rim
                elif d < 1:
                    c = GR["m4"]
                elif dn < 4.2:
                    c = GR["m4"] if dn > 3.2 else GR["e3"]
                elif d < 3.4 or dn < 6.4:
                    c = GR["w2"]
            elif d < 0:
                c = GR["m2"]
                if d > -1.2 and (x * 3 + y * 5) % 4 == 0:
                    c = GR["m3"]
            elif d < 1:
                c = {"lawn": GR["m1"], "path": GR["e2"], "sand": GR["e3"]}[kind]
                if kind == "path" and not S["n"] and y < 5:
                    c = GR["e3"]
            cv.p[y][x] = c
    return cv


# ---- group a: plants of the forest floor ---------------------------------------------------------------------------------------------------
PA = dict(o=(24, 44, 48), g1=(184, 212, 96), g2=(120, 172, 76), g3=(68, 124, 68), g4=(32, 72, 56),
          W=(250, 250, 236), w=(188, 204, 188), y=(236, 196, 80), P=(250, 184, 208), p=(216, 96, 152), r=(208, 64, 52),
          c=(236, 208, 152), n=(204, 132, 68), b=(140, 88, 60), k=(80, 52, 52))
LEAF4 = [PA["g1"], PA["g2"], PA["g3"], PA["g4"]]


def bracken():
    """Chest-high: broad feathers from one foot, the tops arching over."""
    cv = Canvas(16, 32)
    g1, g2, g3, g4 = PA["g1"], PA["g2"], PA["g3"], PA["g4"]
    line(cv, 7, 20, 7, 30, PA["n"]), line(cv, 8, 18, 8, 30, PA["b"])
    frond(cv, [(8, 29), (4, 20), (0, 23)], 4.5, g2, g3, g2, 3, .8, g4)
    frond(cv, [(8, 29), (12, 20), (15, 23)], 4.5, g2, g3, g2, 3, .8, g4)
    frond(cv, [(8, 22), (8, 12), (9, 3)], 6, g2, g3, g2, 3, .8, g4)
    frond(cv, [(8, 27), (5, 4), (0, 11)], 6, g1, g2, g1, 3, .9, g4)
    frond(cv, [(8, 27), (11, 4), (15, 11)], 6, g1, g2, g1, 3, .9, g4)
    cv.outline(g4)
    return cv


def fern():
    """A low shuttlecock."""
    cv = Canvas(16, 16)
    g1, g2, g3, g4 = PA["g1"], PA["g2"], PA["g3"], PA["g4"]
    for x in (1, 14):
        frond(cv, [(8, 14), (4 if x < 8 else 11, 9), (x, 13)], 3, g2, g3, g2, 2, .5, g4)
        frond(cv, [(8, 14), (4 if x < 8 else 11, 3), (x, 6)], 3.6, g1, g2, g1, 2, .5, g4)
    frond(cv, [(8, 14), (8, 8), (8, 1)], 3.4, g1, g2, g1, 2, .5, g4)
    cv.outline(g4)
    return cv


def mushrooms():
    cv = Canvas(16, 16)
    aw._tufts(cv, [(1, 12, 3), (12, 12, 3)], PA["g3"], PA["g2"])
    cv.rect(6, 8, 8, 14, PA["W"]), cv.rect(8, 8, 8, 14, PA["w"]), cv.rect(5, 9, 9, 9, PA["w"])               # the red one
    poly(cv, [(2, 8), (3, 4), (6, 1), (9, 1), (12, 4), (13, 8)], PA["r"])
    cv.rect(3, 8, 12, 8, PA["k"]), cv.set(4, 4, PA["P"]), cv.set(5, 3, PA["P"])
    for x, y in ((6, 2), (9, 4), (5, 6), (11, 6)):
        cv.set(x, y, PA["W"]), cv.set(x + 1, y, PA["W"])
    for x, y in ((12, 11), (3, 12)):                       # two brown ones
        cv.rect(x, y, x, y + 2, PA["c"]), cv.rect(x - 1, y - 1, x + 1, y, PA["n"]), cv.set(x - 1, y - 1, PA["c"]), cv.set(x + 1, y, PA["b"])
    cv.outline(PA["o"])
    return cv


def foxglove():
    """A spire of bells, all to one side."""
    cv = Canvas(16, 32)
    for a in (-2.7, -2.2, -.9, -.45, 2.9, .2):             # the rosette
        leaf(cv, 8, 28, a, 7.5, 2.2, PA["g2"], PA["g3"])
    line(cv, 8, 2, 8, 28, PA["g3"]), line(cv, 9, 12, 9, 28, PA["g2"])
    for i, y in enumerate((3, 5, 7, 10, 13, 16, 19)):
        w = 1 if i < 2 else 2 if i < 4 else 3
        for s in (-1, 1):
            Y = y + (s > 0)
            x = 8 + s * (1 + (s > 0)) if w > 1 else 8 + s
            cv.rect(min(x, x + s * w), Y, max(x, x + s * w), Y + (w > 1), PA["p"])
            cv.set(x + s * w, Y + 1 + (w > 1), PA["p"]), cv.set(min(x, x + s * w), Y, PA["P"])
            if w > 2:
                cv.set(x + s * w, Y + 2, PA["W"]), cv.set(x + s * (w - 1), Y + 2, PA["P"])
    cv.rect(8, 1, 8, 3, PA["g1"])
    for x, y in ((6, 24), (11, 23)):
        leaf(cv, 8, y + 2, -2.4 if x < 8 else -.7, 5, 1.6, PA["g1"], PA["g2"])
    cv.outline(PA["g4"])
    return cv


def _bush(clumps, centre, ramp=None, amp=.5, w=32, h=32, dark=None):
    cv = Canvas(w, h)
    foliage(cv, clumps, ramp or LEAF4, centre, amp=amp, glob=.5, dark=dark or PA["g4"], lx=.35)
    return cv


def hazel():
    """Round soft leaves, straight rods from the ground, nuts in their ragged husks."""
    cv = Canvas(32, 32)
    for x0, x1 in ((12, 6), (14, 12), (17, 19), (19, 26)):
        line(cv, x0, 30, x1, 16, PA["b"], 2), line(cv, x0, 30, x1, 16, PA["n"])
    cv.paste(_bush([(9, 11, 8, 7), (22, 10, 9, 7.5), (15, 7, 9, 6.5), (7, 19, 6.5, 6), (25, 19, 6.5, 6.5), (16, 18, 9.5, 7.5)], (16, 13, 16, 14), amp=.2), 0, 0)
    for x, y in ((4, 9), (9, 4), (17, 3), (24, 8), (11, 12), (19, 14), (3, 18), (25, 17), (11, 20), (18, 21)):          # big round leaves
        disc(cv, x + 2.5, y + 2, 3.2, 2.5, PA["g3"]), disc(cv, x + 2, y + 1.6, 2.8, 2.0, PA["g2"] if y > 8 else PA["g1"])
        line(cv, x + 1, y + 2, x + 4, y + 2, PA["g3"] if y > 8 else PA["g2"])
    for x, y in ((14, 9), (22, 13), (7, 15), (14, 17)):
        stamp(cv, x, y, ["gGg.", "cnnb", "cnnb", ".nb."], dict(g=PA["g1"], G=PA["W"], c=PA["c"], n=PA["n"], b=PA["b"]))
    cv = under(cv, 16, 29.4, 9, 1.8, PA["g4"])
    cv.outline(PA["o"])
    return cv


OAKLEAF = ["..G.GG..", ".GGgGgG.", "GGggggmm", ".gmggmm.", "..m.mm.."]


def oakbush():
    """A young oak: lobed leaves in rosettes, a few acorns."""
    cv = _bush([(8, 13, 7, 6.5), (23, 12, 8, 7), (15, 8, 9, 6.5), (7, 21, 6.5, 6.5), (25, 21, 6.5, 6.5), (16, 20, 9.5, 8)], (16, 15, 16, 14), [PA["g2"], PA["g3"], PA["g3"], PA["g4"]], .3)
    pal = [dict(G=PA["g1"], g=PA["g2"], m=PA["g3"]), dict(G=PA["g2"], g=PA["g2"], m=PA["g3"])]
    flip = [r[::-1] for r in OAKLEAF]
    for i, (x, y) in enumerate(((1, 7), (9, 1), (19, 4), (24, 10), (12, 8), (0, 16), (6, 13), (17, 13), (24, 18), (4, 22), (12, 20), (20, 23))):
        stamp(cv, x, y, OAKLEAF if i % 2 else flip, pal[0 if y < 14 else 1])
    for x, y in ((8, 19), (22, 11), (18, 19)):
        stamp(cv, x, y, ["bb.", "nnb", "cnn", ".n."], PA)
    cv = under(cv, 16, 29, 11, 2, PA["g4"])
    cv.rect(14, 28, 17, 30, PA["b"])
    cv.outline(PA["o"])
    return cv


BRAMBLE_FLOWER = [".W.W.", "WWyWW", ".yyw.", "WWnWw", ".w.w."]


def brambleflower():
    """Arching thorny canes, white flowers on top."""
    cv = Canvas(32, 32)
    for a, b, c in (((12, 26), (4, 8), (1, 22)), ((20, 26), (28, 6), (30, 21)), ((14, 26), (10, 2), (3, 9)), ((18, 26), (23, 2), (29, 9))):
        curve(cv, [a, b, c], PA["b"], 2)
    cv.paste(_bush([(9, 16, 7.5, 6), (23, 16, 7.5, 6), (16, 12, 9, 6), (7, 23, 6, 5.5), (25, 23, 6, 5.5), (16, 22, 10, 7)], (16, 17, 15, 12), [PA["g2"], PA["g3"], PA["g3"], PA["g4"]], .45), 0, 0)
    for x, y, a in ((3, 11, 2.6), (28, 11, .5), (2, 21, 2.0), (30, 20, 1.2), (6, 8, -2.2), (25, 7, -.9), (12, 21, 1.9), (21, 22, 1.1), (16, 26, 1.5)):
        for d in (-.9, 0, .9):
            leaf(cv, x + .5, y + .5, a + d, 4.4, 1.5, PA["g1"], PA["g2"])
    for x, y in ((9, 7), (18, 5), (14, 12), (22, 12), (5, 15)):
        stamp(cv, x, y, BRAMBLE_FLOWER, PA)
        for i in range(5):
            if cv.get(x + i, y + 5) in LEAF4:
                cv.set(x + i, y + 5, PA["g4"])
    cv.set(25, 19, PA["p"]), cv.set(26, 19, PA["P"]), cv.set(10, 19, PA["p"]), cv.set(9, 19, PA["P"])
    cv = under(cv, 16, 28.6, 12, 2, PA["g4"])
    cv.outline(PA["o"])
    return cv


def sallow():
    """The purple emperor's willow: upright rods, long pale leaves."""
    cv = Canvas(32, 32)
    for x0, x1, y1 in ((13, 5, 9), (15, 11, 4), (16, 17, 2), (17, 22, 5), (19, 27, 10)):
        line(cv, x0, 30, x1, y1, PA["b"])
    cv.paste(_bush([(8, 17, 6, 8), (24, 17, 6, 8), (16, 14, 8, 10), (16, 23, 9, 6)], (16, 14, 16, 16), [PA["g2"], PA["g3"], PA["g3"], PA["g4"]], .4), 0, 0)
    for x0, y0, x1, y1 in ((13, 28, 4, 8), (15, 26, 10, 3), (16, 26, 17, 1), (17, 26, 23, 4), (19, 28, 28, 9)):
        for i in range(8):
            t = .1 + i * .125
            x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
            for s in (-1, 1):
                leaf(cv, x + .5, y + .5, -math.pi / 2 + s * .95, 6 - 2 * t, 1.25, PA["w"] if (i + s) % 3 == 0 else PA["g1"], PA["g2"] if s < 0 else PA["g3"])
    cv = under(cv, 16, 29.4, 9, 1.8, PA["g4"])
    cv.outline(PA["o"])
    return cv


def droppings():
    """What a deer left: nobody minds, least of all a dor beetle."""
    cv = Canvas(16, 16)
    for x, y in ((4, 8), (9, 7), (2, 11), (7, 11), (11, 10), (5, 13), (10, 13)):
        disc(cv, x + 1, y, 2.2, 1.7, PA["k"]), cv.rect(x, y - 1, x + 1, y - 1, PA["b"]), cv.set(x, y - 1, PA["n"])
    cv.outline(PA["o"])
    aw._tufts(cv, [(13, 12, 3), (0, 6, 2)], PA["g3"], PA["g2"])
    return cv


HEAP = [(5, 5, 0), (8, 4, 1), (3, 8, 2), (7, 7, 0), (11, 7, 3), (1, 11, 1), (5, 11, 0), (9, 10, 2), (12, 11, 1), (3, 13, 3), (7, 13, 1), (11, 13, 0)]


def leafheap():
    """Fallen leaves, swept together by the wind."""
    cv = Canvas(16, 16)
    for y in range(3, 15):
        for x in range(1, 15):
            if ((x + .5 - 8) / 7.2) ** 2 + ((y + .5 - 14.5) / 11.0) ** 2 < 1:
                cv.set(x, y, PA["b"])
    for i, (x, y, k) in enumerate(HEAP):
        a, b = [("n", "b"), ("y", "n"), ("n", "k"), ("c", "n")][i % 4]
        stamp(cv, x, y, [["aab", ".ab"], ["ab.", "aab"], [".aa", "abb"], ["aa.", "bab"]][k], dict(a=PA[a], b=PA[b]))
    cv.outline(PA["o"])
    return cv


def leafheap_up():
    """Turned over: a hollow of black earth, the leaves pushed to its rim."""
    cv = Canvas(16, 16)
    disc(cv, 8, 9.5, 7.4, 5.6, PA["b"]), disc(cv, 8, 9.6, 5.2, 3.6, PA["k"])
    for i, (x, y, k) in enumerate(((1, 5, 1), (5, 3, 2), (10, 4, 0), (0, 9, 0), (13, 8, 1), (2, 12, 3), (6, 13, 1), (11, 12, 2))):
        a, b = [("n", "b"), ("y", "n"), ("c", "n")][i % 3]
        stamp(cv, x, y, [["aab", ".ab"], ["ab.", "aab"], [".aa", "abb"], ["aa.", "bab"]][k], dict(a=PA[a], b=PA[b]))
    for x, y in ((6, 9), (10, 10), (8, 11)):
        cv.set(x, y, PA["b"])
    cv.outline(PA["o"])
    return cv


def anthill():
    """A dome of needles and little sticks, a road of ants up to the top."""
    cv = Canvas(32, 32)
    rnd = random.Random(5)
    for y in range(4, 30):
        for x in range(1, 31):
            dx, dy = (x + .5 - 16) / 14.6, (y + .5 - 29) / 24.0
            if abs(dx) ** 1.9 + abs(dy) ** 1.7 > 1:
                continue
            nd = -dx * .55 - dy * .75 - .42
            cv.set(x, y, pick(nd, [PA["c"], PA["n"], PA["b"], PA["k"]], (.42, -.12, -.62)))
    for i in range(120):                                    # needles
        x, y = rnd.randrange(3, 28), rnd.randrange(6, 29)
        c = cv.get(x, y)
        if c is None or cv.get(x + 3, y) is None or cv.get(x + 2, y + 1) is None:
            continue
        ramp = [PA["c"], PA["n"], PA["b"], PA["k"]]
        q = ramp[max(0, min(3, ramp.index(c) + rnd.choice((-1, 1))))]
        s = rnd.choice((0, 1))
        cv.set(x, y, q), cv.set(x + 1, y + (s if i % 2 else 0), q), cv.set(x + 2, y + s, q)
    for x, y in ((13, 20), (15, 22), (19, 18), (18, 24), (14, 26), (23, 22), (9, 23), (20, 27), (12, 17)):     # its people
        cv.set(x, y, PA["r"]), cv.set(x + 1, y, PA["o"])
    for x, y in ((8, 26), (22, 26)):
        disc(cv, x, y, 1.6, 1.3, PA["o"])
    for x in (2, 5, 25, 28):
        aw._tufts(cv, [(x, 27, 3)], PA["g3"], PA["g1"])
    cv = under(cv, 17, 29, 14, 2, PA["g4"])
    cv.outline(PA["o"])
    return cv


def sunspot():
    """Sun that fell through the crowns: flat, one walks over it."""
    cv = Canvas(32, 32)
    for cx, cy, rx, ry in ((11, 11, 7.6, 5), (21, 19, 8, 5.4), (24, 8, 4.4, 2.8), (7, 23, 5, 3), (17, 28, 3, 1.8)):
        for y in range(32):
            for x in range(32):
                d = ((x + .5 - cx) / rx) ** 2 + ((y + .5 - cy) / ry) ** 2
                if d < 1 + .22 * leaf_light(x, y):
                    cv.set(x, y, PA["g2"] if d > .5 or leaf_light(x, y) < -.1 else PA["g1"])
    return cv


def woodgrass():
    """Tall soft grass of the clearings."""
    cv = Canvas(16, 16)
    for x, top, lean in ((2, 7, -2), (4, 4, -1), (6, 6, -1), (8, 3, 1), (10, 5, 1), (12, 7, 2), (13, 9, 2), (3, 10, -2), (7, 9, 0), (9, 10, 1)):
        aw._blade(cv, x, top, 14, lean, PA["g2"] if x % 3 else PA["g3"], PA["g1"])
    for x, y in ((3, 3), (9, 2), (12, 4)):
        cv.set(x, y, PA["c"]), cv.set(x, y + 1, PA["c"]), cv.set(x + 1, y + 1, PA["n"])
    cv.outline(PA["g4"])
    return cv


# ---- group b: trees, dead wood, stone ------------------------------------------------------------------------------------------------------
PB = dict(o=(28, 36, 48), g1=(148, 192, 84), g2=(88, 148, 72), g3=(52, 108, 68), g4=(32, 72, 60),
          k1=(212, 152, 96), k2=(160, 108, 72), k3=(112, 72, 60), k4=(68, 44, 52),
          c=(244, 212, 148), s1=(220, 220, 204), s2=(152, 156, 156), s3=(96, 100, 116), r=(224, 60, 52), sh=(56, 88, 60))
CROWN = [PB["g1"], PB["g2"], PB["g3"], PB["g4"]]
BARKS = dict(oak=[PB["k1"], PB["k2"], PB["k3"], PB["k4"]], beech=[PB["s1"], PB["s2"], PB["s2"], PB["s3"]], birch=[PB["s1"], PB["s1"], PB["s1"], PB["s2"]])


def trunk(cv, cx, y0, y1, r, kind="oak", flare=4.0):
    """A standing trunk: oak in furrows, beech smooth and grey, birch white with black marks."""
    ramp = BARKS[kind]
    for y in range(y0, y1 + 1):
        t = max(0.0, (y - (y1 - 8)) / 8.0)
        R = r + flare * t ** 2.2
        for x in range(int(cx - R), int(math.ceil(cx + R))):
            f = (x + .5 - (cx - R)) / (2 * R)
            if not 0 <= f <= 1:
                continue
            i = 0 if f < .2 else 1 if f < .55 else 2 if f < .84 else 3
            if kind == "oak":
                w = math.sin((x - cx) * 1.35 + 1.3 * math.sin(y * .3)) + (.35 if y % 9 == 0 else 0)
                i = min(3, i + 1) if w > .7 else i
            elif kind == "beech":
                if (y * 7 + (x // 4) * 5) % 23 == 0 and .15 < f < .9:
                    i = 3 if i else 1
            elif (y * 5 + (x // 4) * 7) % 13 == 0 and f > .08:
                cv.set(x, y, PB["o"] if (x // 4 + y) % 3 else PB["s3"])
                continue
            cv.set(x, y, ramp[i])
    if flare > 2:                                           # the ground between the roots
        for x0 in (int(cx - r - flare * .3), int(cx + r * .1), int(cx + r + flare * .2)):
            cv.set(x0, y1, None), cv.set(x0, y1 - 1, ramp[3])


def _under_crown(cv, x0, x1, y, kind):
    """The crown's shadow on the trunk."""
    d = dict(oak=PB["k4"], beech=PB["s3"], birch=PB["s2"])[kind]
    for x in range(x0, x1):
        for k in range(12):
            if cv.get(x, y + k) in BARKS[kind] + [PB["s3"], PB["o"]] and cv.get(x, y + k - 1) in CROWN:
                for j in range(3 + (x % 2)):
                    cv.set(x, y + k + j, d)
                break


def _mark(cv, cx, y, mark):
    """The forester's paint: a red cross (to fell) or a green ring (to keep)."""
    if mark == "cross":
        for i in range(9):
            for s in (i, 8 - i):
                cv.set(cx - 4 + s, y + i, PB["r"]), cv.set(cx - 3 + s, y + i, PB["r"])
        cv.set(cx - 4, y + 9, PB["r"]), cv.set(cx + 5, y + 9, PB["r"]), cv.set(cx + 5, y + 10, PB["r"])
    elif mark == "ring":
        for Y in range(y - 1, y + 11):
            for x in range(cx - 6, cx + 7):
                d = math.hypot(x + .5 - cx - .5, Y + .5 - y - 5)
                if 2.9 < d <= 5.1:
                    cv.set(x, Y, PB["g1"])
                elif 5.1 < d <= 5.9 or 2.1 < d <= 2.9:
                    cv.set(x, Y, PB["g4"])


def beech(mark=None):
    """The wood's great trees: silver columns, the leaves in flat storeys."""
    cv = Canvas(64, 80)
    trunk(cv, 32, 44, 76, 6.6, "beech", 5)
    for s in (-1, 1):                                       # two limbs
        line(cv, 32 + s * 4, 54, 32 + s * 13, 44, PB["s2"] if s < 0 else PB["s3"], 3)
    cl = [(32, 7, 13, 6.5), (20, 12, 12, 7), (45, 12, 12, 7), (32, 16, 15, 7.5), (12, 21, 11, 7), (52, 21, 11, 7), (26, 24, 14, 7.5), (42, 24, 14, 7.5),
          (9, 32, 8.5, 7), (55, 32, 8.5, 7), (20, 34, 13, 7.5), (45, 34, 13, 7.5), (32, 38, 13, 7), (13, 43, 9, 6), (51, 43, 9, 6), (24, 45, 9, 5.5), (41, 45, 9, 5.5)]
    c = Canvas(64, 80)
    foliage(c, cl, CROWN, (32, 25, 33, 27), amp=.42, glob=.55, dark=PB["g4"], lx=.3)
    cv.paste(c, 0, 0)
    _under_crown(cv, 20, 45, 44, "beech")
    _mark(cv, 32, 58, mark)
    cv = under(cv, 34, 75.5, 15, 3, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def oak(mark=None, sap=False):
    cv = Canvas(48, 64)
    trunk(cv, 24, 34, 60, 7.2, "oak", 4)
    c = Canvas(48, 64)
    foliage(c, [(24, 8, 11, 7.5), (13, 12, 10, 7.5), (35, 12, 10, 7.5), (7.5, 22, 7, 7.5), (40.5, 22, 7, 7.5), (24, 17, 12, 8.5), (16, 24, 9.5, 8), (32, 24, 9.5, 8),
                (11, 31, 8.5, 6), (37, 31, 8.5, 6), (24, 32, 10, 6.5)], CROWN, (24, 20, 25, 20), amp=.55, glob=.6, dark=PB["g4"], lx=.12)
    cv.paste(mirror(c), 0, 0)
    _under_crown(cv, 16, 33, 32, "oak")
    _mark(cv, 24, 46, mark)
    if sap:                                                 # the wound, and the sweet sap that runs from it
        for y in range(41, 53):
            for x in range(20, 29):
                d = ((x + .5 - 24.5) / 3.9) ** 2 + ((y + .5 - 46) / 5.6) ** 2
                if d < 1:
                    cv.set(x, y, PB["k1"] if d > .6 and x < 25 else PB["k3"] if d > .6 else PB["k4"])
        for x, y0, y1 in ((22, 45, 55), (24, 47, 59), (27, 46, 53)):
            cv.rect(x, y0, x, y1, PB["c"]), cv.rect(x + 1, y0 + 1, x + 1, y1, PB["k1"]), cv.set(x, y1 + 1, PB["k1"])
        cv.rect(23, 44, 25, 45, PB["c"])
    cv = under(cv, 26, 60, 13, 2.6, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def birch(mark=None):
    """Peppered moths sit on its bark: the trunk is broad and bare."""
    cv = Canvas(32, 64)
    trunk(cv, 16, 33, 60, 5.2, "birch", 2.6)
    c = Canvas(32, 64)
    foliage(c, [(16, 8, 8, 7), (9, 15, 8, 7), (23, 15, 8, 7), (16, 20, 9, 7), (7, 25, 6, 6), (25, 25, 6, 6), (5, 32, 4, 5), (27, 32, 4, 5), (11, 30, 5, 4.5), (21, 30, 5, 4.5)],
            [PB["g1"], PB["g1"], PB["g2"], PB["g3"]], (16, 18, 16, 17), amp=.6, glob=.6, dark=PB["g3"], lx=.25)
    cv.paste(c, 0, 0)
    _under_crown(cv, 10, 23, 30, "birch")
    for x, y, w in ((11, 41, 4), (17, 58, 4), (13, 59, 3)):
        if not mark or y > 50:
            cv.rect(x, y, x + w, y + 1, PB["o"]), cv.rect(x + 1, y + 1, x + w - 1, y + 1, PB["s3"])
    if mark:                                                # the bark comes off in curls: somebody lives under it
        _mark(cv, 16, 42, mark)
        cv.rect(20, 53, 21, 57, PB["k2"]), cv.rect(22, 52, 23, 56, PB["s1"]), cv.rect(23, 55, 24, 57, PB["s2"]), cv.rect(9, 52, 10, 55, PB["s1"])
    cv = under(cv, 18, 60, 10, 2.4, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def pine():
    cv = Canvas(32, 80)
    trunk(cv, 16, 58, 76, 3.6, "oak", 3)
    conifer(cv, 16, 1, 66, 15, 6, [PB["g2"], PB["g3"], PB["g3"], PB["g4"]], PB["o"])
    cv = under(cv, 17, 76, 10, 2.6, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def deadpine(mark):
    """A pine that died standing: grey, bare, full of holes and full of life."""
    cv = Canvas(32, 80)
    for y in range(6, 77):
        t = (y - 6) / 70.0
        R = 1.2 + 4.6 * t ** .8 + 2.6 * max(0.0, (y - 69) / 7.0) ** 2
        for x in range(int(16 - R), int(math.ceil(16 + R))):
            f = (x + .5 - 16 + R) / (2 * R)
            if 0 <= f <= 1:
                i = 0 if f < .24 else 1 if f < .62 else 2
                if math.sin((x - 16) * 1.7 + 1.1 * math.sin(y * .23)) > .8:
                    i = min(2, i + 1)
                cv.set(x, y, (PB["s1"], PB["s2"], PB["s3"])[i])
    for y, dx, dy in ((15, -6, -4), (20, 8, -5), (27, -10, -4), (32, 11, -3), (39, -12, 2), (44, 10, 3), (50, -7, 3)):     # broken branches
        c = PB["s2"] if dx < 0 else PB["s3"]
        line(cv, 16, y, 16 + dx, y + dy, c, 2)
        if abs(dx) > 7:
            line(cv, 16 + dx * .6, y + dy * .6, 16 + dx * .8, y + dy * .6 + 5, c)
    for y0, y1 in ((22, 30), (66, 72)):                     # the last of the bark
        cv.rect(16, y0, 18, y1, PB["k2"]), cv.rect(18, y0 + 1, 18, y1, PB["k3"])
    for x, y in ((15, 36), (17, 46)):
        cv.rect(x, y, x + 1, y + 2, PB["o"])
    _mark(cv, 16, 53, mark)
    cv = under(cv, 17, 76, 9, 2.4, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def tree_small():
    """A young beech."""
    cv = Canvas(32, 48)
    trunk(cv, 16, 26, 44, 2.8, "beech", 2)
    c = Canvas(32, 48)
    foliage(c, [(16, 6, 8, 5.5), (10, 12, 9, 6), (22, 13, 9, 6), (16, 18, 11, 6), (8, 23, 7, 5), (24, 23, 7, 5), (16, 27, 9, 5)], CROWN, (16, 15, 16, 16), amp=.42, glob=.55, dark=PB["g4"], lx=.3)
    cv.paste(c, 0, 0)
    cv = under(cv, 17, 44, 8, 2.2, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def wood():
    """The edge of the map: crowns that repeat both ways."""
    return recolour(aw.wood(), repaint(aw.PB, PB))


def wood_pine():
    """The same with the dark tops of pines."""
    cv = Canvas(32, 32)
    cv.rect(0, 0, 31, 31, PB["g4"])
    for k in range(-2, 3):
        cx, y0 = (8, 24)[k % 2], k * 16 - 6
        t = Canvas(64, 64)
        conifer(t, 32, 8, 38, 11.5, 3, [PB["g2"], PB["g3"], PB["g3"], PB["g4"]], PB["g4"])
        t.outline(PB["o"])
        for y in range(64):
            for x in range(64):
                if t.p[y][x] is not None and 0 <= y - 8 + y0 < 32:
                    cv.set((x - 32 + cx) % 32, y - 8 + y0, t.p[y][x])
    return cv


def owlbox():
    """A straight old trunk; a wooden box, and somebody at home."""
    cv = Canvas(32, 64)
    trunk(cv, 16, 18, 60, 6, "beech", 3.4)
    c = Canvas(32, 64)
    foliage(c, [(16, 6, 9, 5.5), (8, 12, 8, 6), (24, 12, 8, 6), (16, 15, 10, 6), (7, 20, 6.5, 5), (25, 20, 6.5, 5), (16, 22, 9, 4.5)], CROWN, (16, 13, 16, 14), amp=.42, glob=.55, dark=PB["g4"], lx=.12)
    cv.paste(mirror(c), 0, 0)
    _under_crown(cv, 8, 25, 22, "beech")
    cv.rect(9, 33, 22, 48, PB["o"]), cv.rect(10, 34, 21, 47, PB["k2"]), cv.rect(10, 34, 11, 47, PB["k1"]), cv.rect(20, 34, 21, 47, PB["k3"])
    cv.rect(13, 43, 13, 47, PB["k3"]), cv.rect(17, 43, 17, 47, PB["k3"])
    poly(cv, [(7, 34), (9, 30), (23, 30), (25, 34)], PB["k3"]), cv.rect(8, 33, 23, 33, PB["k4"]), cv.rect(9, 30, 21, 30, PB["g2"]), cv.rect(9, 31, 13, 31, PB["g3"])
    disc(cv, 16, 39, 4, 3.8, PB["o"])
    for x in (13, 17):                                      # the owl looks out
        cv.rect(x, 38, x + 1, 39, PB["c"]), cv.set(x + (x == 13), 39, PB["o"])
    cv.set(15, 40, PB["k1"]), cv.set(16, 40, PB["k1"]), cv.rect(13, 41, 18, 41, PB["k2"])
    cv = under(cv, 18, 60, 11, 2.6, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def _moss(cv, x, y, w):
    """A cushion of moss on a trunk or a stone."""
    cv.rect(x, y, x + w, y, PB["g1"]), cv.rect(x - 1, y + 1, x + w + 1, y + 1, PB["g2"])
    for i in range(x - 1, x + w + 2):
        if (i * 5) % 3:
            cv.set(i, y + 2, PB["g3"])


def _bracket(cv, x, y, w):
    cv.rect(x, y, x + w, y, PB["c"]), cv.rect(x - 1, y + 1, x + w + 1, y + 1, PB["k1"]), cv.rect(x, y + 2, x + w, y + 2, PB["k4"])


def pinelog():
    """A felled pine, red-barked, sweet with resin."""
    cv = Canvas(48, 32)
    ramp = BARKS["oak"]
    log_x(cv, 9, 44, 17, 8.6, ramp, 4, 6)
    for x in range(14, 44, 7):                              # plates of bark
        for y in range(10, 25):
            if cv.get(x + (y // 5 % 2) * 3, y) and (y + x) % 5:
                cv.set(x + (y // 5 % 2) * 3, y, ramp[2] if y < 17 else ramp[3])
    for y in range(8, 27):                                  # the far end is round too
        d = int(3 - 3 * math.sqrt(max(0, 1 - ((y + .5 - 17) / 8.8) ** 2)))
        for x in range(45 - d, 46):
            cv.set(x, y, None)
    for x, y in ((24, 6), (36, 7)):                         # stubs of branches
        cv.rect(x, y, x + 3, y + 4, ramp[1]), cv.rect(x, y, x + 3, y, PB["c"]), cv.rect(x + 3, y + 1, x + 3, y + 4, ramp[2])
    cut_end(cv, 8.5, 17, 6.4, 8.6, PB["c"], PB["k1"], PB["k3"])
    for x, y in ((33, 18), (39, 14), (28, 21)):             # woodwasps were here
        cv.set(x, y, PB["o"]), cv.set(x, y + 1, PB["c"])
    cv = under(cv, 26, 26, 21, 2.6, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def fallen():
    """The giant that fell long ago: six cells of moss, holes and brackets. Half the wood lives in it."""
    cv = Canvas(96, 32)
    ramp = BARKS["oak"]
    for a in range(-8, 9):                                  # the root plate
        x = 13 - 11 * math.cos(a * .17) - (a % 2) * 2
        y = 15 + 15 * math.sin(a * .19)
        line(cv, 15, 15 + a * .7, x, y, ramp[2] if a % 2 else ramp[1], 3)
    disc(cv, 12, 16, 6, 12, ramp[3])
    for a in (-2.4, -1.2, 0, 1.3, 2.5):
        line(cv, 13, 16 + a * 3, 6, 16 + a * 4.6, ramp[1], 2)
    log_x(cv, 14, 82, 17, 11, ramp, 8, 6)
    for i, y in enumerate(range(6, 28)):                    # it broke off here
        n = [2, 6, 4, 9, 5, 8, 3, 7, 10, 5, 8, 4, 9, 6, 3, 7, 5, 9, 4, 6, 3, 1][i]
        cv.rect(82, y, 82 + n, y, PB["c"] if i % 3 == 0 else PB["k1"] if y < 18 else PB["k2"])
    for x, y, rx, ry in ((38, 17, 4, 3), (66, 20, 3, 2.4)):   # holes
        disc(cv, x, y, rx + 1, ry + 1, ramp[0]), disc(cv, x + .4, y + .4, rx, ry, PB["o"])
    for x, y, w in ((18, 6, 12), (34, 6, 8), (47, 6, 15), (66, 6, 9), (24, 9, 5), (53, 9, 6), (72, 10, 5)):
        _moss(cv, x, y, w)
    for x, y, w in ((48, 17, 6), (52, 21, 5), (76, 17, 4), (24, 20, 5)):
        _bracket(cv, x, y, w)
    for x in (30, 58, 80):
        aw._tufts(cv, [(x, 27, 3), (x + 3, 26, 3)], PB["g3"], PB["g1"])
    cv = under(cv, 48, 28, 43, 2.8, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def rootarch():
    """An old stump on stilts: one walks through under its roots."""
    cv = Canvas(48, 48)
    ramp = BARKS["oak"]
    for y in range(3, 46):
        for x in range(48):
            dx = x + .5 - 24
            out = 14.5 - 1.5 * math.sin(max(0, y - 6) / 9.0) if y < 18 else 13.2 + ((y - 18) / 28.0) ** 1.6 * 10
            inn = 0 if y < 16 else 8.6 * min(1, (y - 15) / 9.0) ** .5 + max(0, y - 34) * .06
            if inn <= abs(dx) <= out:
                f = (dx + out) / (2 * out)
                i = 0 if f < .1 else 1 if f < .42 else 2 if f < .82 else 3
                w = math.sin((abs(dx) - max(0, y - 20) * .22) * 1.55 + math.sin(y * .2) * .5)
                if w > .55:
                    i = min(3, i + 1)
                elif w < -.8:
                    i = max(0, i - 1)
                cv.set(x, y, ramp[i])
            elif abs(dx) < inn and y < 24:                  # the dark under the arch
                cv.set(x, y, PB["o"] if y < 21 else ramp[3])
    for i in range(15):                                     # its broken top
        h = [4, 2, 5, 3, 1, 3, 0, 2, 4, 1, 3, 5, 2, 4, 5][i]
        cv.rect(9 + i * 2, 0, 10 + i * 2, 2 + h, None), cv.rect(9 + i * 2, 3 + h, 10 + i * 2, 5 + h, PB["c"] if i % 2 else PB["k1"])
    for x, y in ((5, 45), (10, 45), (35, 45), (41, 45)):
        cv.rect(x, y - 1, x + 1, y, None)
    for x, y, w in ((13, 10, 7), (28, 9, 6), (5, 32, 4), (38, 30, 4), (20, 12, 5)):
        _moss(cv, x, y, w)
    _bracket(cv, 32, 19, 4), _bracket(cv, 11, 23, 4)
    sh = Canvas(48, 48)
    disc(sh, 9, 45, 9, 2.4, PB["sh"]), disc(sh, 40, 45, 8, 2.4, PB["sh"])
    sh.paste(cv, 0, 0)
    return rim(sh, PB["o"], PB["sh"])


def woodstack():
    """Split logs between two stakes, their pale ends to us."""
    cv = Canvas(48, 32)
    cv.rect(4, 7, 43, 28, PB["k4"])
    for r in range(4):
        for i in range(6 if r % 2 == 0 else 5):
            x, y = 8 + i * 6.6 + (r % 2) * 3.3, 25 - r * 5.2
            cut_end(cv, x, y, 3.5, 3.1, PB["c"] if (i + r) % 3 else PB["k1"], PB["k1"] if (i + r) % 3 else PB["k2"], PB["k3"])
    for i in range(5):                                      # the roof of bark
        cv.rect(3 + i * 8, 4 + i % 2, 12 + i * 8, 6 + i % 2, PB["k2"]), cv.rect(3 + i * 8, 4 + i % 2, 12 + i * 8, 4 + i % 2, PB["k1"])
    for x in (2, 43):
        cv.rect(x, 3, x + 2, 29, PB["k2"]), cv.rect(x, 3, x, 29, PB["k1"]), cv.rect(x + 2, 4, x + 2, 29, PB["k3"])
    _moss(cv, 10, 3, 6), _moss(cv, 31, 4, 4)
    cv = under(cv, 25, 28.4, 22, 2.4, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def sawhorse():
    cv = Canvas(32, 16)
    for x in (7, 22):                                       # crossed legs
        line(cv, x - 4, 14, x + 3, 3, PB["k3"], 2), line(cv, x + 4, 14, x - 3, 3, PB["k2"], 2)
    log_x(cv, 4, 28, 6, 3, BARKS["oak"], 2, 6)
    cut_end(cv, 4, 6, 2.4, 3, PB["c"], PB["k1"], PB["k3"])
    cv.rect(13, 0, 14, 5, PB["s1"]), cv.rect(15, 1, 15, 5, PB["s3"]), cv.rect(12, 0, 16, 0, PB["r"]), cv.set(14, 6, PB["o"])
    for x in (12, 14, 17, 15):
        cv.set(x, 14, PB["c"])
    cv = under(cv, 16, 14, 14, 1.6, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def _reused(f, **other):
    return lambda: recolour(f(), repaint(aw.PB, PB, W="s1", **other))


# ---- group c: the cabin, the spring --------------------------------------------------------------------------------------------------------------
PC = dict(o=(36, 28, 48), c1=(248, 232, 196), c2=(220, 180, 132), t1=(176, 116, 76), t2=(128, 80, 64), t3=(84, 52, 56),
          y=(255, 212, 104), r2=(208, 80, 60), r3=(144, 48, 56), b1=(116, 172, 180), b2=(60, 108, 124), g1=(140, 184, 88), g3=(60, 108, 72),
          s=(156, 160, 160), sh=(60, 92, 64))


def cabin():
    """The forester's house: round logs, a mossy roof, lamplight."""
    cv = Canvas(80, 80)
    P = PC
    cv.rect(56, 2, 66, 24, P["s"]), cv.rect(64, 2, 66, 24, P["b2"]), cv.rect(55, 1, 67, 3, P["c2"])                 # a chimney of field stones
    for y in range(5, 24, 4):
        cv.rect(56, y, 66, y, P["b2"]), cv.set(58 + (y % 8), y + 1, P["b2"]), cv.set(58 + (y % 8), y + 2, P["b2"])
    for i in range(6):                                      # the logs
        y = 42 + i * 6
        cv.rect(5, y, 74, y + 5, P["t1"]), cv.rect(5, y, 74, y, P["c2"]), cv.rect(5, y + 4, 74, y + 4, P["t2"]), cv.rect(5, y + 5, 74, y + 5, P["t3"])
        for x in range(9 + (i * 13) % 11, 72, 17):
            cv.rect(x, y + 2, x + 4, y + 2, P["t2"])
        for x in (6, 73):
            disc(cv, x + .5, y + 2.6, 3.4, 2.9, P["t3"]), disc(cv, x + .3, y + 2.4, 2.4, 2.0, P["c2"]), cv.set(x, y + 2, P["t2"])
    for x in range(8, 72):
        cv.set(x, 46, P["t3"]), cv.set(x, 47, P["t3"]), cv.set(x, 45, P["t2"])                                    # the eaves' shadow
    cv.rect(5, 75, 74, 77, P["s"]), cv.rect(5, 77, 74, 77, P["b2"])
    for x in range(9, 74, 9):
        cv.rect(x, 75, x, 76, P["b2"])
    for y in range(10, 46):                                 # the roof
        ins = max(0, (18 - y)) // 2
        for x in range(1 + ins, 79 - ins):
            r = y // 4
            X = (x + r * 4) % 8
            c = P["t3"] if y % 4 == 3 or X == 7 else P["t1"] if y % 4 == 0 and X < 5 else P["t2"]
            m = sum(((x + .5 - a) / b) ** 2 + ((r * 4 + 2 - d) / e) ** 2 < 1 for a, b, d, e in ((14, 11, 20, 7), (30, 8, 36, 6), (62, 13, 30, 7)))
            if m and c != P["t3"]:
                c = P["g1"] if y % 4 < 2 else P["g3"]
            elif m:
                c = P["g3"]
            if y > 43:
                c = P["t3"]
            cv.set(x, y, c)
    cv.rect(6, 9, 73, 11, P["t1"]), cv.rect(6, 9, 73, 9, P["c2"]), cv.rect(6, 12, 73, 12, P["t3"])                  # the ridge
    for x0 in (13, 55):                                     # lit windows, green shutters
        cv.rect(x0 - 1, 51, x0 + 11, 63, P["t3"]), cv.rect(x0, 52, x0 + 10, 62, P["y"]), cv.rect(x0 + 5, 52, x0 + 5, 62, P["t3"]), cv.rect(x0, 57, x0 + 10, 57, P["t3"])
        cv.rect(x0 + 1, 53, x0 + 2, 54, P["c1"]), cv.rect(x0 + 7, 53, x0 + 8, 54, P["c1"])
        for s in (x0 - 5, x0 + 12):
            cv.rect(s, 51, s + 3, 63, P["g3"]), cv.rect(s, 51, s, 63, P["g1"]), cv.rect(s, 57, s + 3, 57, P["o"])
        cv.rect(x0 - 5, 64, x0 + 15, 64, P["c2"]), cv.rect(x0 - 5, 65, x0 + 15, 65, P["t3"])
    cv.rect(33, 51, 47, 76, P["t3"]), cv.rect(34, 52, 46, 76, P["r3"]), cv.rect(34, 52, 36, 76, P["r2"])                # the door, a leaf cut into it
    cv.rect(40, 52, 40, 76, P["t3"]), cv.rect(44, 64, 45, 65, P["y"])
    leaf(cv, 40.5, 63, -1.57, 8, 2.6, P["y"], P["y"], P["t3"])
    cv.rect(31, 77, 49, 78, P["s"]), cv.rect(31, 77, 49, 77, P["c1"])
    for x in (30, 50):                                      # antler hooks? no: two little lanterns
        cv.rect(x - 1, 52, x + 1, 52, P["o"]), cv.rect(x - 1, 53, x + 1, 55, P["y"]), cv.rect(x - 1, 56, x + 1, 56, P["o"])
    for x, y, r in ((9, 71, 3), (14, 73, 2.6), (69, 72, 3)):   # ferns against the wall
        for a in (-2.6, -2.0, -1.57, -1.1, -.5):
            line(cv, x, 77, x + math.cos(a) * r * 2.2, 77 + math.sin(a) * r * 2, P["g1"] if a < -1.5 else P["g3"])
    cv = under(cv, 41, 77, 38, 2.6, P["sh"])
    return rim(cv, P["o"], P["sh"])


def spring():
    """Mossy stones; clear water comes out between them."""
    cv = Canvas(32, 32)
    P = PC
    for cx, cy, rx, ry in ((16, 10, 9, 7), (7, 17, 6.5, 7), (25, 17, 6.5, 7), (6, 25, 5, 4), (26, 25, 5, 4)):
        for y in range(32):
            for x in range(32):
                dx, dy = (x + .5 - cx) / rx, (y + .5 - cy) / ry
                if dx * dx + dy * dy < 1:
                    nd = -dx * .5 - dy * .8
                    cv.set(x, y, P["c1"] if nd > .72 else P["s"] if nd > -.3 else P["b2"])
                elif dx * dx + dy * dy < 1.25 and cv.get(x, y) is not None:
                    cv.set(x, y, P["o"])
    disc(cv, 16, 18, 4.6, 3.6, P["o"])
    for y in range(17, 31):                                 # the water
        w = 2 + (y - 17) * .36
        for x in range(int(16 - w), int(16 + w) + 1):
            cv.set(x, y, P["b1"] if (x + y // 3) % 4 == 0 else P["b2"])
    for x, y in ((15, 20), (17, 24), (14, 27), (18, 28)):
        cv.set(x, y, P["c1"]), cv.set(x, y + 1, P["c1"])
    for x, y, w in ((11, 4, 9), (3, 11, 5), (23, 11, 5), (4, 22, 3), (25, 22, 3)):
        cv.rect(x, y, x + w, y, P["g1"]), cv.rect(x - 1, y + 1, x + w + 1, y + 1, P["g3"])
        for i in range(x, x + w, 2):
            cv.set(i, y + 2, P["g3"])
    cv = under(cv, 16, 29, 14, 2.4, P["sh"])
    return rim(cv, P["o"], P["sh"])


def puddle():
    """Mud and rain water on the forest road: the purple emperor comes down to drink its salts. Flat."""
    cv = Canvas(32, 32)
    P = PC
    for y in range(32):
        for x in range(32):
            a = math.atan2(y + .5 - 16, x + .5 - 16)
            d = math.hypot((x + .5 - 16) / 14.6, (y + .5 - 16) / 11.0) / (1 + .08 * math.sin(3 * a + 1) + .05 * math.sin(5 * a))
            if d < 1:
                c = P["t2"] if d > .86 else P["t3"] if d > .76 else P["b2"]
                if d < .76 and (y + .5 - 16) / 11 < -.42:
                    c = P["o"] if d > .7 else P["b2"]
                if .76 < d < .92 and a > .3 and a < 2.6 and (x + y) % 3:
                    c = P["t1"]
                cv.set(x, y, c)
    for x, y, n in ((9, 12, 5), (12, 14, 3), (18, 19, 5), (21, 17, 3)):                                            # the sky in it
        cv.rect(x, y, x + n, y, P["b1"])
    cv.rect(10, 11, 12, 11, P["c1"])
    for x, y in ((5, 22), (26, 10), (24, 25)):               # hoof prints
        cv.rect(x, y, x, y + 1, P["t3"]), cv.rect(x + 2, y, x + 2, y + 1, P["t3"])
    return cv


def showstump():
    return recolour(aw.showstump(), repaint(aw.PC, PC))


def lamp():
    return recolour(aw.lamp(), repaint(aw.PC, PC, r1="c2"))


def bench():
    return recolour(aw.bench(), repaint(aw.PC, PC))


def _village(f, **other):
    """An object of the meadow's village in this palette."""
    return lambda: recolour(f(), repaint(aw.PC, PC, **other))


OBJECTS = collections.OrderedDict([
    ("bracken", _o(1, 2, "a", bracken, "./.", "^/.")), ("fern", _o(1, 1, "a", fern)), ("woodgrass", _o(1, 1, "a", woodgrass, None, "^")),
    ("mushrooms", _o(1, 1, "a", mushrooms)), ("foxglove", _o(1, 2, "a", foxglove, "./.", "^/.")),
    ("hazel", _o(2, 2, "a", hazel, "##/##")), ("oakbush", _o(2, 2, "a", oakbush, "##/##")), ("brambleflower", _o(2, 2, "a", brambleflower, "##/##")),
    ("sallow", _o(2, 2, "a", sallow, "##/##")), ("anthill", _o(2, 2, "a", anthill, "##/##")),
    ("droppings", _o(1, 1, "a", droppings)), ("leafheap", _o(1, 1, "a", leafheap, "#")), ("leafheap_up", _o(1, 1, "a", leafheap_up, "#")),
    ("sunspot", _o(2, 2, "a", sunspot, "../..")),

    ("beech", _o(4, 5, "b", beech, "..../..../..../.##./.##.", "^^^^/^^^^/^^^^/^..^/....")),
    ("beech_marked", _o(4, 5, "b", lambda: beech("cross"), "..../..../..../.##./.##.", "^^^^/^^^^/^^^^/^..^/....")),
    ("beech_ring", _o(4, 5, "b", lambda: beech("ring"), "..../..../..../.##./.##.", "^^^^/^^^^/^^^^/^..^/....")),
    ("oak", _o(3, 4, "b", oak, ".../.../.../.#.", "^^^/^^^/^^^/...")),
    ("oak_marked", _o(3, 4, "b", lambda: oak("cross"), ".../.../.../.#.", "^^^/^^^/^^^/...")),
    ("oak_ring", _o(3, 4, "b", lambda: oak("ring"), ".../.../.../.#.", "^^^/^^^/^^^/...")),
    ("saptree", _o(3, 4, "b", lambda: oak(sap=True), ".../.../.../.#.", "^^^/^^^/^^^/...")),
    ("birch", _o(2, 4, "b", birch, "../../../##", "^^/^^/^^/..")),
    ("birch_marked", _o(2, 4, "b", lambda: birch("cross"), "../../../##", "^^/^^/^^/..")), ("birch_ring", _o(2, 4, "b", lambda: birch("ring"), "../../../##", "^^/^^/^^/..")),
    ("pine_marked", _o(2, 5, "b", lambda: deadpine("cross"), "../../../../##", "^^/^^/^^/^^/..")), ("pine_ring", _o(2, 5, "b", lambda: deadpine("ring"), "../../../../##", "^^/^^/^^/^^/..")),
    ("pine", _o(2, 5, "b", pine, "../../../../##", "^^/^^/^^/^^/..")),
    ("tree_small", _o(2, 3, "b", tree_small, "../../##", "^^/^^/..")), ("owlbox", _o(2, 4, "b", owlbox, "../../##/##", "^^/^^/../..")),
    ("wood", _o(2, 2, "b", wood, "##/##")), ("wood_pine", _o(2, 2, "b", wood_pine, "##/##")),
    ("pinelog", _o(3, 2, "b", pinelog, "###/###")), ("fallen", _o(6, 2, "b", fallen, "######/######")),
    ("rootarch", _o(3, 3, "b", rootarch, "#.#/#.#/#.#", "^^^/^^^/...")),
    ("woodstack", _o(3, 2, "b", woodstack, "###/###")), ("sawhorse", _o(2, 1, "b", sawhorse, "##")),
    ("stump", _o(1, 1, "b", _reused(aw.stump), "#")), ("stone", _o(1, 1, "b", _reused(aw.stone), "#")), ("rock", _o(2, 2, "b", _reused(aw.rock), "##/##")),

    ("cabin", _o(5, 5, "c", cabin, "...../#####/#####/#####/#####", "^^^^^/...../...../...../.....")),
    ("spring", _o(2, 2, "c", spring, "##/##")), ("puddle", _o(2, 2, "c", puddle, "../..")),
    ("showstump", _o(3, 3, "c", showstump, "###/###/###")), ("lamp", _o(1, 3, "c", lamp, "././#", "^/^/.")), ("bench", _o(2, 1, "c", bench, "##")),
    ("gate_shut", _o(2, 1, "c", _village(aw.gate_shut), "##")), ("gate_open", _o(2, 1, "c", _village(aw.gate_open), "..")),
] + camp_objects(KD) + [("noticeboard", _o(1, 2, "d", noticeboard, "./#", "^/."))])
OBJ_TILES = 736                                  # the limit for this wood with its marked trees; only what data/wood.map places counts:
UNPLACED = {"owlbox", "bench"}                   # these are drawn, but not on the map

PERCH = dict(bracken=(8, 10), anthill=(16, 12), hazel=(16, 13), brambleflower=(17, 10), oakbush=(16, 12), pinelog=(28, 15), puddle=(16, 21), saptree=(24, 48),
             droppings=(8, 5), leafheap=(8, 6), birch=(16, 48), sallow=(16, 12))
MINI = dict(grass="g1", lawn="g1", path="paper", water="b1", sand="shade", wood="g2", wood_pine="g2", beech="g2", beech_marked="g2", beech_ring="g2", oak="g2", oak_marked="g2",
            oak_ring="g2", saptree="g2", birch="g2", birch_marked="g2", birch_ring="g2", pine_marked="g2", pine_ring="g2", noticeboard="y2", gate_shut="y2", gate_open="y2", pine="g2", tree_small="g2", owlbox="g2", hazel="g2", oakbush="g2", sallow="g2", brambleflower="r1", foxglove="r1",
            anthill="y2", pinelog="y2", fallen="y2", rootarch="y2", woodstack="y2", showstump="y2", cabin="ink2", camp="r2", jar_table="r2", spring="b2", puddle="b2", stone="grey",
            rock="grey")


# ---- backdrops: 128x128, they repeat ----------------------------------------------------------------------------------------------------------------
BACKDROPS = ["bark", "ferns", "litter"]


def _b_bark():
    """Old bark in the shade: long plates, green on their weather side."""
    cv = Canvas(128, 128)
    b = [(140, 124, 108), (116, 100, 92), (96, 80, 80), (76, 64, 72), (56, 48, 60)]
    m = [(112, 136, 92), (88, 116, 84)]
    t = 2 * math.pi / 128
    for y in range(128):
        for x in range(128):
            warp = 4 * math.sin(t * 2 * y + .8) + 2.4 * math.sin(t * 4 * y + 2 * t * x)
            p = (x + warp) / 21.333
            col = int(math.floor(p)) % 6
            f = p - math.floor(p)
            q = (y + col * 37 + 3 * math.sin(t * 6 * x)) % 64
            e = min(f, 1 - f) * 21.333
            gap = 1.6 + 1.2 * math.sin(t * 6 * y + col)
            c = b[1]
            if e < gap or q < 2.4:
                c = b[4]
            elif q < 4 or (f < .5 and e < gap + 1.6):
                c = b[0]
            elif f > .5 and e < gap + 3:
                c = b[3]
            elif f > .55:
                c = b[2]
            elif (y // 2 + col * 3) % 9 == 0 and (x + y) % 7 < 4:
                c = b[2]
            cv.p[y][x] = c
    for cx, cy, r in ((24, 34, 12), (92, 84, 15), (60, 118, 9), (112, 16, 8)):
        for Y in range(cy - r, cy + r):
            for X in range(cx - r * 2, cx + r * 2):
                d = ((X - cx) / (r * 1.1)) ** 2 + ((Y - cy) / (r * 1.0)) ** 2
                if d < 1 - .5 * (leaf_light(X, Y) < 0) and cv.p[Y % 128][X % 128] != b[4]:
                    cv.set(X % 128, Y % 128, m[0] if leaf_light(X, Y) > .1 else m[1])
    return cv


class _Wrap:
    """A canvas whose edges meet, for things drawn over them."""

    def __init__(self, cv):
        self.cv, self.w, self.h = cv, cv.w, cv.h

    def set(self, x, y, c):
        self.cv.p[y % self.h][x % self.w] = c

    def get(self, x, y):
        return self.cv.p[y % self.h][x % self.w]

    def rect(self, x0, y0, x1, y1, c):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                self.set(x, y, c)


def _b_ferns():
    """Fronds over fronds in the green shade."""
    cv = Canvas(128, 128)
    g = [(52, 88, 76), (60, 100, 80), (72, 116, 84), (92, 140, 92), (112, 156, 100), (44, 72, 68)]
    cv.rect(0, 0, 127, 127, g[5])
    w = _Wrap(cv)
    for pts in ([(24, 126), (30, 80), (6, 34)], [(88, 126), (76, 84), (102, 36)], [(124, 84), (104, 40), (126, -6)], [(56, 64), (68, 20), (44, -20)]):
        frond(w, pts, 22, g[0], g[0], g[0], 7, 2.6)
    for pts in ([(62, 134), (56, 70), (18, 60)], [(66, 134), (76, 76), (114, 74)], [(0, 70), (8, 8), (42, 4)], [(-4, 70), (-12, 12), (-48, 12)]):
        frond(w, pts, 20, g[3], g[2], g[4], 7, 2.8, g[5])
    return cv


def _b_litter():
    """Last year's beech leaves, close up."""
    cv = Canvas(128, 128)
    k = [(76, 60, 64), (96, 72, 68), (120, 88, 76), (144, 108, 84), (168, 132, 96), (188, 156, 116), (132, 96, 84)]
    cv.rect(0, 0, 127, 127, k[0])
    rnd = random.Random(12)
    for layer, (n, ramp, vein) in enumerate(((20, (k[1], k[1], k[1], k[0]), False), (20, (k[1], k[2], k[6], k[1]), True), (15, (k[2], k[4], k[3], k[1]), True))):
        for i in range(n):
            x, y = (i % 5) * 25.6 + rnd.uniform(-9, 9), (i // 5) * 32 + rnd.uniform(-10, 10) + layer * 14
            a, ln, wd = rnd.uniform(0, 6.28), rnd.uniform(26, 34), rnd.uniform(7, 9.5)
            if layer:                                       # its shadow
                aw._leaf_shape(cv, x + 1, y + 2, a, ln, wd, (k[0],) * 4, vein=False)
            aw._leaf_shape(cv, x, y, a, ln, wd, ramp, vein=vein)
    w = _Wrap(cv)
    for x0, y0, x1, y1 in ((20, 20, 58, 44), (90, 100, 70, 124)):
        line(w, x0, y0, x1, y1, k[0], 3), line(w, x0, y0 - 1, x1, y1 - 1, k[5], 1)
    for x, y in ((40, 84), (106, 36)):                      # a bit of moss
        for a, b in ((0, 0), (1, -1), (2, 0), (3, -1), (1, 1), (4, 0), (2, 1)):
            w.set(x + a, y + b, (112, 136, 92))
    return cv


def backdrop(name):
    return globals()["_b_" + name]()


# ---- shared: a mock-up of a habitat, its sheet, its counts --------------------------------------------------------------------------------------------
CODES = dict(g="grass", l="lawn", p="path", a="water", s="sand", c="cobble")


def compose(mod, rows, objs, people):
    """A map of letters, its objects and people, drawn as the game would (art_world.compose with another module's pictures)."""
    H, W = len(rows), len(rows[0])
    cv = Canvas(W * 16, H * 16)

    def kind(x, y):
        return CODES[rows[min(H - 1, max(0, y))][min(W - 1, max(0, x))]]
    for y in range(H):
        for x in range(W):
            k = kind(x, y)
            s = {n: kind(x + a, y + b) == k for n, a, b in (("n", 0, -1), ("s", 0, 1), ("w", -1, 0), ("e", 1, 0), ("nw", -1, -1), ("ne", 1, -1), ("sw", -1, 1), ("se", 1, 1))}
            h = (x * 73856093 ^ y * 19349663) >> 3
            cv.paste(mod.ground_tile(k, s, [0, 1, 0, 2, 0, 1, 0, 3][h % 8]), x * 16, y * 16)
    top, cache = Canvas(cv.w, cv.h), {}
    for name, x, y in objs:
        o = mod.OBJECTS[name]
        if name not in cache:
            cache[name] = o.draw()
        cv.paste(cache[name], x * 16, y * 16)
        for j, row in enumerate(o.over):
            for i, c in enumerate(row):
                if c == "^":
                    top.paste(crop(cache[name], i * 16, j * 16, 16, 16), (x + i) * 16, (y + j) * 16)
    for n, f, x, y in sorted(people, key=lambda p: p[3]):
        cv.paste(aw.sprite(n, f), x * 16, y * 16 - 9)
    cv.paste(top, 0, 0)
    return cv


def _rgba(cv):
    im = Image.new("RGBA", (cv.w, cv.h), (0, 0, 0, 0))
    im.putdata([(0, 0, 0, 0) if c is None else tuple(c) + (255,) for r in cv.p for c in r])
    return im


def shelf_sheet(mod, group=None, k=3, width=1100):
    """Every object (of a group) on the habitat's own ground, enlarged k times, with a red dot where an insect sits."""
    im = Image.new("RGBA", (width, 6000), mod.GR["m2"] if "m2" in mod.GR else mod.GR["g2"])
    x = y = h = 0
    for n, o in mod.OBJECTS.items():
        if group and o.group not in group:
            continue
        p = _rgba(o.draw())
        if x + p.width * k > width:
            x, y, h = 0, y + h + 8, 0
        p = p.resize((p.width * k, p.height * k), 0)
        im.paste(p, (x, y), p)
        x, h = x + p.width + 10, max(h, p.height)
    return im.crop((0, 0, width, y + h)).convert("RGB")


def ground_sheet(mod, k=3):
    im = Image.new("RGB", (17 * 16 * k, len(mod.GROUND_KINDS) * 32 * k))
    for j, kind in enumerate(mod.GROUND_KINDS):
        for i in range(34):
            t = mod.ground_tile(kind, aw.SAME, [0, 1, 0, 2, 0, 0, 3, 1][i * 5 % 8]) if i < 21 else mod.ground_tile(kind, aw.all_same(aw.EDGE_CASES[i - 21]), 0)
            im.paste(_rgba(t).convert("RGB").resize((16 * k, 16 * k), 0), (i % 17 * 16 * k, (j * 2 + i // 17) * 16 * k))
    return im


def preview(mod, path):
    """path: the scene at 2x; -ground, -a, -b, -c, -d, -back beside it."""
    base = os.path.splitext(path)[0]
    a = compose(mod, mod.SCENE.strip().split("\n"), mod.SCENE_OBJ, mod.SCENE_PEOPLE)
    a.image().resize((a.w * 2, a.h * 2), 0).save(path)
    ground_sheet(mod).save(base + "-ground.png")
    for g in "abcd":
        shelf_sheet(mod, g).save(base + "-" + g + ".png")
    im = Image.new("RGB", (len(mod.BACKDROPS) * 388, 384))
    for i, n in enumerate(mod.BACKDROPS):
        im.paste(mod.backdrop(n).image().resize((384, 384), 0), (i * 388, 0))
    im.save(base + "-back.png")


def check(mod, verbose=True):
    """The plan's limits: 185 ground tiles, 700 object tiles, 15 colours in the ground, in each group and in each backdrop."""
    res, ok = [], True

    def rep(name, n, cap, what):
        res.append("%-22s %4d %s%s" % (name, n, what, "" if n <= cap else "   TOO MANY (%d)" % cap))
        return n <= cap
    ground, seen = [], set()
    for k in mod.GROUND_KINDS:
        n0 = len(seen)
        for v in range(4):
            for m in range(256):
                cv = mod.ground_tile(k, {q: bool(m >> i & 1) for i, q in enumerate(("n", "e", "s", "w", "ne", "nw", "se", "sw"))}, v)
                assert all(c is not None for r in cv.p for c in r)
                ground.append(cv), aw._tiles_of(cv, seen)
        res.append("  ground %-13s %4d tiles" % (k, len(seen) - n0))
    ok &= rep("ground", len(seen), 185, "tiles")
    ok &= rep("ground", len(aw._colours(ground) | set(mod.WATER_GLINT)), 15, "colours")
    alls = set()
    for grp in "abcd":
        cvs = []
        for n, o in mod.OBJECTS.items():
            if o.group == grp:
                cvs.append(o.draw())
                assert (cvs[-1].w, cvs[-1].h) == (o.w * 16, o.h * 16), n
                n0 = len(alls)
                if n not in getattr(mod, "UNPLACED", ()):
                    aw._tiles_of(cvs[-1], alls)
                res.append("  %s %-18s %4d tiles" % (grp, n, len(alls) - n0))
        ok &= rep("objects " + grp, len(aw._colours(cvs)), 15, "colours")
    ok &= rep("objects", len(alls), getattr(mod, "OBJ_TILES", 700), "tiles")
    for n in mod.BACKDROPS:
        b = mod.backdrop(n)
        ok &= rep("backdrop " + n, len(aw._colours([b])), 15, "colours")
        ok &= rep("backdrop " + n, len(aw._tiles_of(b, set())), 256, "tiles")
    for n, (x, y) in mod.PERCH.items():
        o = mod.OBJECTS[n]
        assert 0 <= x < o.w * 16 and 0 <= y < o.h * 16, n
    bad = [n for n in mod.MINI if n not in mod.OBJECTS and n not in mod.GROUND_KINDS] + [c for c in mod.MINI.values() if c not in aw.UI]
    assert not bad, bad
    if verbose:
        print("\n".join(res))
    return bool(ok)


def main(mod, argv=None):
    ap = argparse.ArgumentParser(description=mod.__doc__.split("\n")[0])
    ap.add_argument("--preview", metavar="FILE", help="a mock-up scene at 2x, and FILE-ground, -a, -b, -c, -d, -back")
    ap.add_argument("--check", action="store_true", help="count the tiles and the colours")
    a = ap.parse_args(argv)
    if a.preview:
        preview(mod, a.preview)
    if a.check or not a.preview:
        return 0 if check(mod) else 1
    return 0


SCENE = """
gggggggggggggggggggggggggggggggg
gggggggggggggggggggggggggggggggg
gggggggggggggggggggggggggggggggg
gggggggggggggggggggggggggggggggg
ggggggggggggggggggggggggggssgggg
gggggggggggggggggggggggggsssssgg
gggggggggggppgggggggggggggsssggg
gggggggggggpppgggggggggggggggggg
ggggggggggggpppppggggggggggggggg
gggggggggggggpppppppppggggggggpp
ggllllllggggggggppppppppppppppppp
gllllllllllggggggggppppppppppppp
gllllllllllllgggggpppggggggggggg
llllllllllllllggggppgggggggggggg
gllllllllllllggggpppgggggaaagggg
ggllllllllllgggggppggggaaaaaaggg
ggggpppppppppppppppgggaaaaaaaagg
gpppppppppppppppppggggaaaaaaaagg
ppppppggggggggppppggggggaaaaaggg
ppggggggggggggggpppggggggggggggg
gggggggsssggggggggpppggggggggggg
ggggggssssssggggggggpppggggggggg
gggggggsssgggggggggggpppgggggggg
gggggggggggggggggggggppppggggggg
"""
SCENE_OBJ = [(("wood", "wood_pine")[x // 2 % 5 in (1, 2)], x, 0) for x in range(0, 32, 2)] + [
    ("cabin", 5, 3), ("beech_marked", 13, 2), ("woodstack", 1, 6), ("sawhorse", 1, 9), ("lamp", 10, 4), ("bench", 4, 8),
    ("pine", 18, 2), ("pine", 21, 1), ("oak_marked", 23, 3), ("birch", 29, 2), ("leafheap", 27, 6), ("leafheap_up", 28, 5), ("mushrooms", 26, 7),
    ("camp", 2, 11), ("jar_table", 6, 11), ("signpost", 14, 14), ("showstump", 10, 12),
    ("fallen", 24, 7), ("anthill", 21, 6), ("hazel", 14, 10), ("oakbush", 24, 11), ("brambleflower", 27, 11), ("sallow", 30, 12),
    ("spring", 26, 12), ("bracken", 21, 11), ("bracken", 22, 11), ("bracken", 23, 12), ("bracken", 22, 13), ("fern", 21, 14), ("fern", 23, 13), ("foxglove", 0, 9), ("foxglove", 13, 7),
    ("rootarch", 13, 18), ("saptree", 28, 18), ("puddle", 22, 20), ("pinelog", 9, 18), ("droppings", 15, 22), ("beech_ring", 2, 18), ("oak_ring", 24, 19), ("owlbox", 19, 17),
    ("tree_small", 11, 20), ("stump", 9, 22), ("stone", 8, 23), ("rock", 0, 21), ("mushrooms", 7, 20), ("sunspot", 16, 6), ("sunspot", 20, 12), ("sunspot", 17, 21),
    ("woodgrass", 5, 14), ("woodgrass", 6, 14), ("woodgrass", 7, 15), ("woodgrass", 9, 11), ("bracken", 27, 20), ("bracken", 27, 22), ("pine", 30, 14), ("birch", 6, 19), ("pine", 0, 13), ("tree_small", 18, 13), ("bracken", 5, 21), ("bracken", 12, 5), ("fern", 11, 6),
    ("bracken", 17, 5), ("fern", 20, 8), ("fern", 31, 21), ("foxglove", 31, 22)]
SCENE_PEOPLE = [("tansy", 0, 12, 17), ("sorrel", 0, 5, 15), ("moss", 0, 19, 10), ("tansy", 5, 8, 16), ("fern", 0, 14, 21), ("reed", 0, 22, 18), ("tansy", 4, 16, 6)]

if __name__ == "__main__":
    sys.exit(main(sys.modules[__name__]))
