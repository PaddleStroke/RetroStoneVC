#!/usr/bin/env python3
"""Wingcase: the mill stream, code-drawn (DESIGN.md, "Art contract"). The same offers as art_wood.py, which also holds the shared parts:
ground_tile, OBJECTS, BACKDROPS and backdrop, PERCH, JARS3, MINI; and WALK, the objects that carry people over water.

    python3 games/wingcase/tools/art_stream.py [--preview FILE] [--check]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
"""
import collections
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import art_world as aw  # noqa: E402
import art_wood as kit  # noqa: E402

Canvas, _o, stamp, line, curve, poly, disc, mirror, under = aw.Canvas, aw._o, aw.stamp, aw.line, aw.curve, aw.poly, aw.disc, aw.mirror, aw.under
foliage, leaf_light, pick, leaf, rim, recolour, repaint = aw.foliage, aw.leaf_light, aw.pick, kit.leaf, kit.rim, kit.recolour, kit.repaint
JARS3 = kit.JARS3

# ---- the ground ------------------------------------------------------------------------------------------------------------------------
GR = dict(g1=(172, 220, 108), g2=(124, 188, 92), g3=(84, 152, 84), g4=(40, 96, 76), l1=(152, 208, 104),      # fresh grass
          p1=(236, 216, 172), p2=(208, 176, 132), p3=(148, 112, 88),                                      # the towpath, earth
          s1=(200, 204, 196), s2=(148, 156, 164), w1=(84, 168, 188), w2=(52, 124, 160))                   # pebbles, clear water
WATER_GLINT = [(224, 248, 244), (164, 216, 220), (116, 188, 204)]
GROUND_KINDS = ["grass", "lawn", "path", "water", "sand", "cobble"]


def _grass(v):
    cv = Canvas(16, 16)
    cv.rect(0, 0, 15, 15, GR["g2"])
    aw._tufts(cv, [[(3, 4, 3), (11, 11, 2), (13, 3, 1), (6, 13, 1)], [(2, 9, 4), (10, 2, 3), (12, 12, 3), (6, 5, 1)], [(4, 11, 3), (12, 5, 4), (2, 3, 2)],
                   [(3, 3, 4), (9, 11, 3), (13, 6, 2)]][v], GR["g3"], GR["g1"])
    if v == 2:                                              # clover leaves
        for x, y in ((8, 8), (13, 12)):
            for a, b in ((0, -1), (-1, 0), (1, 0)):
                cv.set(x + a, y + b, GR["g3"])
            cv.set(x, y, GR["g1"])
    if v == 3:                                              # a small white flower
        for a, b in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            cv.set(6 + a, 8 + b, GR["s1"])
        cv.set(6, 8, GR["p1"])
    return cv


def _lawn(x, y, v):
    """Mown in stripes, as the miller likes it."""
    c = GR["l1"] if x < 8 else GR["g1"]
    if (x, y) in [{(3, 5), (11, 12)}, {(5, 11), (12, 3)}, {(2, 3), (13, 9)}, {(6, 7), (10, 13)}][v]:
        return GR["g1"] if x < 8 else GR["l1"]
    return c


def _path(x, y, v):
    for px, py, n in [((10, 11, 2),), ((6, 10, 3), (12, 3, 2)), ((2, 12, 2), (9, 6, 3)), ((5, 3, 3), (12, 9, 2), (4, 12, 1))][v]:
        if y == py and px <= x < px + n:
            return GR["p2"]
    if v >= 2 and (x - v, y) in ((10, 11), (11, 11), (4, 5)):
        return GR["s2"]
    return GR["p1"]


GRAVEL = [(1, 0, 4, 0), (7, 1, 2, 1), (11, 0, 3, 2), (15, 3, 2, 0), (4, 4, 3, 1), (9, 5, 4, 0), (0, 6, 2, 1), (14, 7, 3, 2), (5, 8, 3, 2), (10, 9, 2, 1), (1, 10, 4, 0), (13, 11, 3, 1),
          (7, 12, 4, 0), (4, 14, 2, 1), (12, 14, 2, 0)]


def _sand(x, y, v):
    """The gravel bank: round pebbles the winter floods have washed."""
    for i, (sx, sy, w, k) in enumerate(GRAVEL):
        if (i * 3 + v) % 7 == 0:
            continue
        X, Y = (x - sx) % 16, (y - sy) % 16
        a, b = ((GR["s1"], GR["s2"]), (GR["p1"], GR["s1"]), (GR["s2"], GR["s2"]))[(k + (i + v) // 7) % 3]
        if Y == 0 and X < w:
            return a
        if Y == 1 and X < w:
            return b if X else a
        if Y == 2 and 0 < X < w and w > 2:
            return GR["p3"]
    return GR["p2"]


def _cobble(x, y, v):
    for i, (sx, sy, w) in enumerate(aw.COBBLES):
        X, Y = (x - sx) % 16, y - sy
        if 0 <= Y < 4 and X < w:
            if Y == 3:
                return GR["p3"] if X < w - 1 else GR["p2"]
            if X in (0, w - 1) and Y == 0:
                return GR["p2"]
            return GR["s1"] if (Y == 0 and X < w - 2) or (v and (i + v * 5) % 6 == 0 and Y == 1) else GR["s2"]
    return GR["p2"]


# running water: long bright threads; their three colours follow each other from left to right, so that the cycle makes them run
THREADS = [[(2, 5, 12)], [(1, 3, 7), (6, 11, 9)], [(3, 8, 11)], [(6, 3, 8), (1, 11, 9)]]


def _water(x, y, v):
    for i, (tx, ty, n) in enumerate(THREADS[v]):
        X = x - tx
        if 0 <= X < n and y == ty + int(round(.9 * math.sin(X * .5 + i))):
            return aw_glint(X // 2 + i)
        if 3 <= X < n - 4 and y == ty + 2 + int(round(.9 * math.sin(X * .5 + i))):
            return WATER_GLINT[2]
    if v == 2 and (x, y) in ((12, 3), (13, 3), (4, 12), (5, 12), (5, 13)):      # stones on its bed
        return GR["w2"]
    return GR["w1"]


def aw_glint(i):
    return WATER_GLINT[i % 3]


def ground_tile(kind, same=None, variant=0):
    S = dict(aw.SAME)
    S.update(same or {})
    v = variant % 4 if all(S.values()) or kind == "grass" else 0
    if kind == "grass":
        return _grass(v)
    fill = dict(lawn=_lawn, path=_path, water=_water, sand=_sand, cobble=_cobble)[kind]
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            d = aw._inside(x, y, S, 0, 1.0 if kind == "water" else 0.0)
            c = fill(x, y, v)
            if kind == "water":
                dn = y - aw._wob(x, 0) - 1 if not S["n"] else 99
                if d < 0:
                    c = GR["g3"] if d > -1.6 else GR["g2"]
                elif d < 1:
                    c = GR["g4"]
                elif dn < 4.6:                              # the bank from the front, stones in it
                    c = GR["g4"] if dn > 3.6 else GR["s2"] if (x * 3 + int(dn) * 5) % 9 < 2 else GR["p3"]
                elif d < 2.6 or dn < 6.6:
                    c = GR["w2"]
                elif d < 4.2 and (x * 5 + y * 3) % 7 == 0:   # pebbles under clear water
                    c = GR["s2"]
            elif d < 0:
                c = GR["g2"]
                if d > -1.2 and (x * 3 + y * 5) % 4 == 0:
                    c = GR["g3"]
            elif d < 1:
                c = {"lawn": GR["g3"], "path": GR["p2"], "sand": GR["p3"], "cobble": GR["g3"]}[kind]
                if kind == "path" and not S["n"] and y < 5:
                    c = GR["p3"]
            cv.p[y][x] = c
    return cv


# ---- group a: plants of bank and water -----------------------------------------------------------------------------------------------------
PA = dict(o=(24, 52, 60), g1=(192, 228, 104), g2=(128, 188, 80), g3=(72, 144, 76), g4=(36, 92, 72),
          W=(255, 252, 240), c=(248, 232, 180), y=(255, 212, 60), n=(212, 144, 52), k=(116, 72, 60), P=(248, 172, 208), p=(204, 88, 164),
          b1=(188, 236, 240), b2=(116, 188, 220), b3=(56, 112, 172))
LEAF4 = [PA["g1"], PA["g2"], PA["g3"], PA["g4"]]
FLAG = ["...y...", ".y.y.y.", ".yyyyy.", "yycycyy", "yynynyy", "yn.y.ny", "...n..."]


def sword(cv, x0, y0, x1, y1, wd, light, dark):
    """An upright leaf with a sharp tip, its left half in the light."""
    n = int(math.hypot(x1 - x0, y1 - y0) * 2)
    for i in range(n + 1):
        t = i / n
        x, y = x0 + (x1 - x0) * t * t, y0 + (y1 - y0) * t
        w = wd * (1 - t) ** .5
        for k in range(int(math.floor(x - w + .5)), int(math.floor(x + w + .5)) + 1):
            cv.set(k, int(y), light if k + .5 <= x + .2 else dark)


def iris():
    """Yellow flag: swords, and flowers like small silk cloths."""
    cv = Canvas(16, 32)
    for x0, x1, y1, w in ((4, 0, 15, 1.1), (12, 15, 14, 1.1), (6, 3, 10, 1.2), (10, 13, 11, 1.2), (8, 8, 13, 1.2), (5, 2, 21, 1), (11, 14, 21, 1)):
        sword(cv, x0, 30, x1, y1, w, PA["g2"] if y1 > 12 else PA["g1"], PA["g3"])
    line(cv, 8, 6, 8, 28, PA["g3"]), line(cv, 5, 12, 6, 24, PA["g3"]), line(cv, 12, 13, 11, 24, PA["g3"])
    cv.outline(PA["g4"])
    for x, y in ((5, 1), (1, 9), (8, 11)):
        f = Canvas(16, 32)
        stamp(f, x, y, FLAG, PA), f.outline(PA["k"])
        cv.paste(f, 0, 0)
    return cv


def meadowsweet():
    """Cream-coloured froth on red stems."""
    cv = Canvas(16, 32)
    for x0, x1, y1 in ((8, 8, 6), (7, 3, 13), (9, 13, 12)):
        curve(cv, [(x0, 30), (x0, 20), (x1, y1)], PA["k"])
    for y, s in ((26, -1), (25, 1), (21, -1), (20, 1)):
        for k in (0, 1, 2):
            leaf(cv, 8 + s * (1 + k * 2.2), y + 1 - k * .8, -math.pi / 2 + s * .7, 3.6, 1.3, PA["g1"] if s < 0 else PA["g2"], PA["g3"])
            leaf(cv, 8 + s * (1 + k * 2.2), y + 1 - k * .8, math.pi / 2 - s * .7, 3, 1.1, PA["g2"], PA["g3"])
    cv.rect(5, 29, 11, 30, PA["g3"])
    cv.outline(PA["g4"])
    f = Canvas(16, 32)
    for cx, cy, r in ((8, 4, 2.6), (5, 6, 2.6), (11, 6, 2.6), (8, 8, 3), (3, 12, 2.2), (2.6, 14, 1.8), (13, 11, 2.2), (13.4, 13, 1.8)):
        disc(f, cx, cy + .8, r, r * .85, PA["n"] if cy > 11 else PA["c"])
        disc(f, cx - .2, cy, r - .2, r * .8, PA["c"])
        disc(f, cx - .6, cy - .5, r * .6, r * .5, PA["W"])
    for x, y in ((6, 3), (10, 4), (5, 7), (11, 8), (8, 6), (9, 10), (3, 11), (2, 14), (13, 10), (12, 13)):
        f.set(x, y, PA["n"])
    f.outline(PA["n"])
    cv.paste(f, 0, 0)
    return cv


def rushes():
    """Round dark-green stems, each with its brown tuft a hand below the tip."""
    cv = Canvas(16, 32)
    for i, (x, top, lean) in enumerate(((2, 14, -2), (13, 13, 2), (4, 8, -1), (11, 7, 2), (6, 4, -1), (9, 3, 1), (7, 11, 0), (12, 18, 2), (3, 20, -2), (8, 8, 0))):
        n = 30 - top
        for k in range(n + 1):
            t = k / n
            X = int(round(x + lean * t * t * 1.4))
            cv.set(X, 30 - k, PA["g1"] if t > .55 and i % 2 == 0 else PA["g2"] if t > .3 else PA["g3"])
        if i in (0, 1, 2, 3, 4, 5):
            X, Y = int(round(x + lean * .55)), top + 5
            cv.rect(X + 1, Y, X + 2, Y + 1, PA["n"]), cv.set(X + 1, Y + 2, PA["k"]), cv.set(X + 2, Y + 1, PA["k"])
    cv.rect(2, 29, 13, 30, PA["g3"])
    cv.outline(PA["o"])
    return cv


def loosestrife():
    return recolour(aw.willowherb(), repaint(aw.PA, PA, V="p"))


def reeds():
    return recolour(aw.reeds(), repaint(aw.PA, PA, r="k"))


def longgrass():
    return recolour(aw.longgrass(), repaint(aw.PA, PA))


def forgetmenot():
    """A blue mist at the water's edge."""
    cv = Canvas(16, 16)
    for x, y, a in ((3, 13, 3.5), (12, 13, -.4), (6, 14, -2.2), (10, 14, -1), (8, 14, -1.57)):
        leaf(cv, x, y, a, 5, 1.6, PA["g2"], PA["g3"])
    for x, y in ((2, 7), (6, 4), (10, 6), (5, 9), (9, 10), (13, 9), (13, 4)):
        line(cv, x, y, 8, 14, PA["g3"])
    for x, y in ((2, 7), (6, 4), (10, 6), (5, 9), (9, 10), (13, 9), (13, 4)):
        for a, b in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            cv.set(x + a, y + b, PA["b2"] if a + b > 0 else PA["b1"])
        cv.set(x, y, PA["y"])
    cv.outline(PA["g4"])
    return cv


def butterbur():
    """Leaves like umbrellas."""
    cv = Canvas(32, 16)
    for x, y, rx, ry, k in ((7, 6, 6.4, 4.2, 1), (24, 5, 6.6, 4.2, 1), (15, 8, 7, 4.8, 0), (5, 12, 4.4, 2.8, 1), (26, 11.5, 5, 3.2, 0)):
        line(cv, x, y, x, 14, PA["g4"])
        t = Canvas(32, 16)
        disc(t, x, y, rx, ry, PA["g3"]), disc(t, x - .4, y - .5, rx - .8, ry - .7, PA["g2"])
        for a in (-2.9, -2.2, -1.57, -.9, -.2, .7, 2.4):
            line(t, x, y + 1, x + math.cos(a) * (rx - 1.6), y + 1 + math.sin(a) * (ry - 1.2), PA["g1"])
        t.outline(PA["g4"])
        cv.paste(t, 0, 0)
    return cv


def waterweed():
    """Water crowfoot: green tresses combed by the current, small white flowers. On water."""
    cv = Canvas(16, 16)
    for y, x0, x1, c in ((3, 3, 13, "g3"), (5, 0, 14, "g2"), (7, 1, 15, "g3"), (9, 0, 13, "g2"), (11, 2, 15, "g3"), (13, 4, 12, "g2")):
        for x in range(x0, x1 + 1):
            Y = y + int(round(.9 * math.sin(x * .55 + y)))
            cv.set(x, Y, PA[c]), cv.set(x, Y + 1, PA["g4"] if x % 5 else PA["g3"])
    for x, y in ((2, 3), (12, 12), (13, 4)):
        for a, b in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            cv.set(x + a, y + b, PA["W"])
        cv.set(x, y, PA["y"])
    return cv


def eddy():
    """Rings on the water where the current turns: whirligigs dance here."""
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            dx, dy = (x + .5 - 8) / 7.6, (y + .5 - 8) / 5.6
            d, a = math.hypot(dx, dy), math.atan2(dy, dx)
            q = (d * 3 - a / (2 * math.pi)) % 1.0           # a slow spiral
            if d < 1 and q < .36:
                cv.set(x, y, PA["W"] if -2.9 < a < -1.2 and d > .3 else PA["b1"] if a < .3 else PA["b2"])
            elif d < .95 and .36 <= q < .62 and a > -.6:
                cv.set(x, y, PA["b3"])
    return cv


def lily():
    return recolour(aw.lily(), repaint(aw.PA, PA))


def alder():
    """Round dark leaves with a notch, little black cones."""
    cv = Canvas(32, 32)
    for x0, x1, y1 in ((12, 6, 14), (15, 13, 8), (17, 21, 9), (19, 27, 15)):
        line(cv, x0, 30, x1, y1, PA["k"], 2)
    foliage(cv, [(9, 12, 8, 7), (22, 11, 9, 7.5), (15, 7, 9, 6), (7, 19, 6.5, 6), (25, 19, 6.5, 6.5), (16, 18, 9.5, 7.5)], [PA["g2"], PA["g3"], PA["g3"], PA["g4"]],
            (16, 13, 16, 14), amp=.25, glob=.5, dark=PA["g4"], lx=.35)
    for i, (x, y) in enumerate(((3, 9), (9, 3), (17, 2), (24, 7), (11, 9), (19, 10), (2, 17), (25, 15), (9, 16), (17, 17), (7, 22), (23, 21))):
        a, b = ("g2", "g3") if y < 14 else ("g3", "g4")
        disc(cv, x + 2.5, y + 2.2, 2.9, 2.5, PA[b]), disc(cv, x + 2.1, y + 1.8, 2.5, 2.1, PA[a]), cv.set(x + 2, y, PA["g4"]), cv.rect(x + 2, y + 1, x + 2, y + 3, PA["g1"] if y < 14 else PA["g2"])
    for x, y in ((14, 14), (22, 14), (6, 14), (14, 22)):
        cv.rect(x, y, x + 1, y + 2, PA["k"]), cv.set(x, y, PA["n"]), cv.rect(x + 3, y + 1, x + 4, y + 2, PA["k"]), cv.set(x + 3, y + 1, PA["n"]), cv.set(x + 2, y - 1, PA["o"])
    cv = under(cv, 16, 29.4, 10, 1.8, PA["g4"])
    cv.outline(PA["o"])
    return cv


# ---- group b: willows, poplars, stones -------------------------------------------------------------------------------------------------------
PB = dict(o=(28, 44, 56), g1=(196, 224, 128), g2=(132, 188, 96), g3=(76, 144, 92), g4=(40, 92, 80),
          k1=(212, 172, 124), k2=(164, 124, 96), k3=(116, 84, 80), k4=(68, 52, 64),
          s1=(220, 224, 216), s2=(156, 168, 176), s3=(96, 112, 132), W=(248, 254, 250), b=(120, 196, 212), sh=(80, 144, 84))
CROWN = [PB["g1"], PB["g2"], PB["g3"], PB["g4"]]
BARK = [PB["k1"], PB["k2"], PB["k3"], PB["k4"]]


def trunk(cv, cx, y0, y1, r, flare=3.0, furrow=1.3):
    for y in range(y0, y1 + 1):
        R = r + flare * max(0.0, (y - (y1 - 8)) / 8.0) ** 2.2
        for x in range(int(cx - R), int(math.ceil(cx + R))):
            f = (x + .5 - (cx - R)) / (2 * R)
            if 0 <= f <= 1:
                i = 0 if f < .2 else 1 if f < .55 else 2 if f < .84 else 3
                if math.sin((x - cx) * furrow + 1.2 * math.sin(y * .45)) + (.4 if y % 7 == 0 else 0) > .72:
                    i = min(3, i + 1)
                cv.set(x, y, BARK[i])


def willow():
    """A pollard: every few winters its rods are cut for baskets, and its head grows thick and knobbly."""
    cv = Canvas(48, 48)
    disc(cv, 24, 15, 20, 13, PB["g4"]), disc(cv, 24, 13, 17, 11, PB["g3"])
    rnd = random.Random(3)
    for k, i in enumerate([0, 18, 1, 17, 2, 16, 3, 15, 4, 14, 5, 13, 6, 12, 7, 11, 8, 10, 9]):
        a = -math.pi * (.02 + .96 * i / 18.0)
        ln = 21.5 + rnd.uniform(-1, 1)
        x1, y1 = 24 + math.cos(a) * ln, 25 + math.sin(a) * ln * 1.06 + (3 if abs(math.cos(a)) > .8 else 0)
        for j in range(3, 11):
            t = j / 10.0
            x, y = 24 + (x1 - 24) * t, 25 + (y1 - 25) * t - 5 * t * (1 - t) * 2
            for s in (-1, 1):
                b = a + s * .55
                up = math.sin(b) * .7 + math.cos(b) * .45 < -.1
                leaf(cv, x, y, b, 6.2 - 2.4 * t, 1.15, PB["g1"] if up else PB["g2"], PB["g2"] if up else PB["g3"])
    trunk(cv, 24, 26, 44, 8, 3.6, 1.15)
    for x, y, rx, ry in ((16.5, 26, 4.6, 3.6), (31.5, 26, 4.6, 3.6), (24, 24.4, 7, 3.8)):        # the knobbly head
        aw.hs.ellipse(cv, x, y, rx, ry, BARK)
    for x, y in ((15, 25), (22, 23), (30, 26), (26, 24), (19, 27)):
        cv.set(x, y, PB["k4"]), cv.set(x + 1, y, PB["k3"])
    cv = under(cv, 26, 44, 13, 2.6, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def poplar():
    """A green flame, twice as tall as a house door."""
    cv = Canvas(32, 80)
    trunk(cv, 16, 50, 76, 5.4, 3, 1.5)
    c = Canvas(32, 80)
    foliage(c, [(16, 7, 5, 7), (13, 15, 6, 8), (20, 17, 6, 8), (16, 23, 8, 8), (10.5, 29, 7, 8), (21.5, 31, 7, 8), (16, 36, 9, 8), (9.5, 42, 6.5, 7), (22.5, 43, 6.5, 7), (16, 47, 9, 6.5)],
            CROWN, (16, 28, 14, 32), amp=.6, glob=.6, dark=PB["g4"], lx=.35)
    cv.paste(c, 0, 0)
    for x in range(11, 22):
        cv.rect(x, 53, x, 55 + x % 2, PB["k4"]) if cv.get(x, 55) in BARK else None
    cv = under(cv, 18, 76, 11, 2.6, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def _again(f, **other):
    return lambda: recolour(f(), repaint(aw.PB, PB, **dict(dict(c="k1"), **other)))


def wetstone(step=False):
    """A dark stone in the current, foam at its foot; step: flat and dry on top, one treads on it."""
    cv = Canvas(16, 16)
    disc(cv, 8, 11, 7.6, 4.4, PB["b"]), disc(cv, 8, 10.6, 7, 3.8, PB["W"])
    if step:
        disc(cv, 8, 10, 6.8, 4.4, PB["s3"]), disc(cv, 8, 7.6, 6.8, 4.4, PB["s2"]), disc(cv, 7.6, 7.2, 5.8, 3.5, PB["s1"])
        cv.rect(9, 9, 11, 9, PB["s2"]), cv.set(5, 7, PB["s2"]), cv.set(4, 6, PB["W"]), cv.set(5, 5, PB["W"]), cv.set(6, 5, PB["W"])
    else:
        aw.hs.ellipse(cv, 8, 8.2, 6.4, 5.4, [PB["s2"], PB["s2"], PB["s3"], PB["k4"]])
        cv.rect(4, 5, 6, 5, PB["s1"]), cv.set(3, 6, PB["s1"]), cv.rect(9, 11, 11, 11, PB["g3"]), cv.set(10, 10, PB["g2"])
    for x, y in ((1, 13), (14, 12), (12, 14)):
        cv.set(x, y, PB["W"])
    out = []                                                # the outline of the stone alone
    for y in range(16):
        for x in range(16):
            if cv.p[y][x] in (None, PB["W"], PB["b"]) and any(cv.get(x + a, y + b) in (PB["s2"], PB["s3"], PB["k4"]) for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                out.append((x, y))
    for x, y in out:
        cv.p[y][x] = PB["o"]
    return cv


WALLSTONES = [(0, 5, 6), (7, 5, 4), (12, 5, 4), (3, 9, 4), (8, 9, 6), (15, 9, 3), (0, 12, 5), (6, 12, 4), (11, 12, 4)]


def _wallrow(cv, x0, x1):
    for x in range(x0, x1 + 1):
        for y in range(4, 15):
            c = PB["s3"]
            for sx, sy, w in WALLSTONES:
                X = (x - sx) % 16
                h = 4 if sy < 12 else 3
                if X < w - 0 and sy <= y < sy + h - 1:
                    c = PB["s1"] if y == sy and X < w - 1 else PB["s2"]
            cv.set(x, y, c)
        cv.set(x, 1, PB["s1"]), cv.set(x, 2, PB["s1"] if x % 8 != 7 else PB["s3"]), cv.set(x, 3, PB["s2"] if x % 8 != 7 else PB["s3"])      # the coping
        cv.set(x, 0, PB["o"]), cv.set(x, 4, PB["s3"]), cv.set(x, 15, PB["o"])


def wall_m():
    cv = Canvas(16, 16)
    _wallrow(cv, 0, 15)
    cv.rect(9, 1, 13, 1, PB["g2"]), cv.rect(10, 2, 12, 2, PB["g3"])
    return cv


def wall_l():
    cv = Canvas(16, 16)
    _wallrow(cv, 2, 15)
    cv.rect(1, 1, 1, 14, PB["o"]), cv.set(2, 0, None), cv.set(2, 1, PB["o"]), cv.rect(2, 2, 3, 14, PB["s1"])
    for y in (4, 8, 12):
        cv.rect(2, y, 3, y, PB["s3"])
    return cv


def wall_v():
    """The wall from its end: it runs up and down."""
    cv = Canvas(16, 16)
    cv.rect(3, 0, 12, 15, PB["s2"]), cv.rect(3, 0, 5, 15, PB["s1"]), cv.rect(11, 0, 12, 15, PB["s3"]), cv.rect(2, 0, 2, 15, PB["o"]), cv.rect(13, 0, 13, 15, PB["o"])
    for y in (3, 8, 13):
        cv.rect(3, y, 12, y, PB["s3"])
    cv.rect(6, 5, 8, 6, PB["g2"]), cv.rect(7, 7, 9, 7, PB["g3"]), cv.rect(14, 0, 14, 15, PB["sh"])
    return cv


# ---- group c: the mill and its works --------------------------------------------------------------------------------------------------------------
PC = dict(o=(36, 32, 56), c1=(255, 246, 224), c2=(228, 204, 164), t1=(188, 136, 88), t2=(132, 88, 68), t3=(84, 56, 60), r2=(228, 108, 72), r3=(168, 64, 60),
          s1=(188, 196, 200), s2=(124, 136, 152), y=(255, 220, 112), b1=(124, 200, 216), b2=(60, 128, 164), g=(108, 164, 84), sh=(80, 144, 84))


def _wheel(cv, cx, cy, r):
    P = PC
    for y in range(int(cy - r) - 4, int(cy + r) + 5):
        for x in range(int(cx - r) - 4, int(cx + r) + 5):
            dx, dy = x + .5 - cx, y + .5 - cy
            d, a = math.hypot(dx, dy), math.atan2(dy, dx)
            pad = abs((a * 16 / (2 * math.pi)) % 1 - .5) > .36
            lit = -dx * .5 - dy * .8 > 0
            if r - 1 < d < r + 3 and pad:
                cv.set(x, y, P["t1"] if lit else P["t2"])                          # the paddles
            elif r - 4 < d <= r:
                cv.set(x, y, P["c2"] if lit and d > r - 1.4 else P["t1"] if lit else P["t2"] if d > r - 2.6 else P["t3"])
            elif 4 <= d <= r - 4:
                if min(abs(math.sin(a * 4)) * d / 4.0, 9) < 1.15:                  # eight spokes
                    cv.set(x, y, P["t1"] if lit else P["t2"])
                elif abs(d - r * .56) < 1.1:
                    cv.set(x, y, P["t2"])
                else:
                    cv.set(x, y, P["o"] if d > 8 else P["t3"])
            elif d < 4:
                cv.set(x, y, P["s1"] if d < 1.8 else P["s2"] if d < 3 else P["o"])


def mill():
    """Stone below, timber and plaster above, a red roof, and the wheel."""
    cv = Canvas(112, 96)
    P = PC
    # stone below, stairs of light in the windows
    for y in range(68, 92):
        for x in range(6, 76):
            r = (y - 68) // 4
            X = (x + (r % 2) * 5) % 10
            cv.set(x, y, P["s2"] if (y - 68) % 4 == 3 or X == 9 else P["c1"] if (y - 68) % 4 == 0 and X < 3 and (x // 10 + r) % 3 == 0 else P["s1"])
    cv.rect(6, 46, 75, 68, P["c1"]), cv.rect(6, 46, 75, 51, P["c2"])
    for x in (6, 26, 52, 72):                               # timber
        cv.rect(x, 48, x + 3, 67, P["t1"]), cv.rect(x + 3, 48, x + 3, 67, P["t2"])
    cv.rect(6, 65, 75, 68, P["t1"]), cv.rect(6, 65, 75, 65, P["c2"]), cv.rect(6, 68, 75, 69, P["t3"])
    line(cv, 10, 64, 18, 52, P["t1"], 2), line(cv, 71, 64, 63, 52, P["t2"], 2)
    # the roof
    for y in range(8, 48):
        ins = max(0, 20 - y) // 2
        for x in range(1 + ins, 81 - ins):
            X = (x + (y // 4 % 2) * 4) % 8
            c = P["r3"] if y % 4 == 3 or X == 7 else P["y"] if y % 4 == 0 and X < 2 and (x // 8 + y // 4) % 5 == 0 else P["r2"]
            if x > 68 + (y % 4) and c == P["r2"]:
                c = P["r3"] if y % 4 > 1 else c
            if y < 11:
                c = P["c2"] if y == 8 else P["r3"]
            if y > 45:
                c = P["t3"]
            cv.set(x, y, c)
    # the hoist: a small gable with a beam, a sack on its way up
    poly(cv, [(26, 30), (41, 13), (56, 30)], P["t3"]), poly(cv, [(29, 30), (41, 16), (53, 30)], P["r2"]), poly(cv, [(33, 31), (41, 21), (49, 31)], P["c1"])
    cv.rect(33, 29, 48, 47, P["c1"]), cv.rect(32, 30, 32, 47, P["t3"]), cv.rect(49, 30, 49, 47, P["t3"])
    cv.rect(36, 31, 45, 47, P["t3"]), cv.rect(37, 32, 44, 47, P["o"]), cv.rect(39, 22, 42, 25, P["t1"]), cv.rect(39, 25, 42, 25, P["t3"])
    cv.rect(40, 26, 40, 37, P["c2"])
    disc(cv, 41, 42, 4, 4.4, P["c2"]), disc(cv, 40.4, 41.6, 2.8, 3.4, P["c1"]), cv.rect(39, 37, 42, 37, P["t2"])
    # windows, the door
    for x in (13, 60):
        cv.rect(x - 1, 53, x + 8, 62, P["t3"]), cv.rect(x, 54, x + 7, 61, P["y"]), cv.rect(x + 3, 54, x + 4, 61, P["t3"]), cv.rect(x, 57, x + 7, 57, P["t3"]), cv.rect(x + 1, 55, x + 1, 56, P["c1"])
    cv.rect(61, 75, 68, 83, P["t3"]), cv.rect(62, 76, 67, 82, P["y"]), cv.rect(64, 76, 65, 82, P["t3"]), cv.rect(60, 84, 69, 84, P["c1"])
    aw_door(cv, 40, 71, 91, 9)
    disc(cv, 18, 80, 7, 7, P["s2"]), disc(cv, 17.6, 79.6, 6, 6, P["c2"]), disc(cv, 18, 80, 2, 2, P["o"])            # an old millstone leans at the wall
    for a in range(6):
        line(cv, 18 + 3 * math.cos(a * 1.047), 80 + 3 * math.sin(a * 1.047), 18 + 5 * math.cos(a * 1.047 + .4), 80 + 5 * math.sin(a * 1.047 + .4), P["s2"])
    cv.rect(29, 92, 52, 93, P["s1"]), cv.rect(29, 92, 52, 92, P["c1"])
    # the flume, the wheel in its race
    cv.rect(77, 86, 110, 93, P["b2"])
    w = Canvas(112, 96)
    _wheel(w, 92, 67, 20)
    w.outline(P["o"])
    cv.paste(w, 0, 0)
    cv.rect(77, 38, 111, 39, P["t1"]), cv.rect(77, 40, 111, 42, P["t2"]), cv.rect(77, 43, 111, 43, P["t3"]), cv.rect(84, 37, 111, 37, P["b1"]), cv.rect(90, 37, 96, 37, P["c1"])
    cv.rect(79, 37, 111, 37, P["b1"]), cv.rect(84, 37, 88, 37, P["c1"]), cv.rect(98, 37, 101, 37, P["c1"])
    cv.rect(77, 44, 80, 86, P["t2"]), cv.rect(77, 44, 77, 86, P["t1"]), cv.rect(80, 44, 80, 86, P["t3"])
    for y in range(38, 70):                                 # the fall on the paddles
        for x in range(107, 112):
            cv.set(x, y, P["c1"] if (x * 3 + y) % 7 < 2 else P["b1"])
    cv.rect(108, 36, 111, 37, P["b1"])
    for x in range(77, 111):                                # foam
        h = int(1.6 + 1.6 * math.sin(x * .9) + (x > 98))
        cv.rect(x, 90 - h, x, 91, P["c1"]), cv.set(x, 92, P["b1"])
        if x % 5 == 0:
            cv.set(x, 94, P["b1"])
    cv = under(cv, 41, 92, 39, 2.8, P["sh"])
    return rim(cv, P["o"], P["sh"])


def aw_door(cv, cx, y0, y1, hw):
    """A wide round-topped door in two leaves."""
    P = PC
    for y in range(y0, y1 + 1):
        for x in range(cx - hw - 1, cx + hw + 1):
            top = y0 + (hw + 1 - math.sqrt(max(0, (hw + 1) ** 2 - (x + .5 - cx) ** 2))) * .7
            if y >= top:
                cv.set(x, y, P["t3"] if x in (cx - hw - 1, cx + hw, cx - 1, cx) or y < top + 1.2 else P["t2"] if (x - cx) % 4 == 2 else P["t1"])
    cv.rect(cx - 4, y0 + 11, cx - 3, y0 + 12, P["y"]), cv.rect(cx + 2, y0 + 11, cx + 3, y0 + 12, P["y"])


def weir(open_=False):
    """Boards between two stone piers. Open: a gate lifted, white water, and beside it a ramp of stones that small animals can climb."""
    cv = Canvas(64, 32)
    P = PC
    for x in range(10, 54):                                 # the boards
        for y in range(9, 25):
            c = P["t2"] if (x - 10) % 6 else P["t3"]
            if y in (9, 10):
                c = P["t1"] if y == 9 else P["t2"]
            elif y < 12:
                c = P["t3"]
            elif (x - 10) % 6 == 1:
                c = P["t1"]
            cv.set(x, y, c)
        if (x * 7) % 11 < 2 and not open_:                  # a few drops get through
            cv.rect(x, 14, x, 24, P["b1"])
        cv.set(x, 25, P["c1"] if x % 3 else P["b1"]), cv.set(x, 26, P["b1"] if x % 4 else P["c1"])
        cv.set(x, 8, P["b2"])
    if open_:
        for y in range(6, 32):                              # the rush of water through the gate
            for x in range(30, 47):
                w = 6 + max(0, y - 14) * .16
                if abs(x + .5 - 38.5) < w:
                    k = (x * 5 + (y + (x % 3) * 3) // 4 * 3) % 7
                    cv.set(x, y, P["c1"] if k < 3 or y in (22, 25, 28) and k < 5 else P["b1"])
        for x0 in (30, 45):                                 # posts, and the gate drawn up between them
            cv.rect(x0, 0, x0 + 2, 24, P["t1"]), cv.rect(x0 + 2, 0, x0 + 2, 24, P["t3"])
        cv.rect(33, 0, 44, 7, P["t2"]), cv.rect(33, 0, 44, 0, P["c2"]), cv.rect(33, 7, 44, 7, P["t3"]), cv.rect(36, 1, 36, 6, P["t3"]), cv.rect(41, 1, 41, 6, P["t3"])
        for y in range(7, 32):                              # the ramp
            for x in range(11, 29):
                cv.set(x, y, P["b1"] if (x + y * 2) % 5 else P["c1"])
        for i, (x, y, r) in enumerate(((14, 9, 3.4), (21, 10, 3.6), (26, 13, 3), (12, 15, 3), (18, 16, 3.6), (25, 19, 3.4), (14, 21, 3.6), (20, 23, 3.2), (12, 27, 3), (26, 26, 3), (18, 29, 3))):
            disc(cv, x, y + 1, r + .6, r * .75 + .6, P["o"]), disc(cv, x, y + .6, r, r * .72, P["s2"]), disc(cv, x - .5, y, r * .75, r * .5, P["s1"])
            cv.set(int(x - 1), int(y - 1), P["c1"])
            if i % 4 == 1:
                cv.rect(x - 1, y - 1, x + 1, y - 1, P["g"])
    else:
        for x0 in (22, 40):                                 # the gate's posts and its winch
            cv.rect(x0, 3, x0 + 2, 24, P["t1"]), cv.rect(x0 + 2, 3, x0 + 2, 24, P["t3"])
        cv.rect(21, 1, 43, 3, P["t2"]), cv.rect(21, 1, 43, 1, P["c2"]), cv.rect(31, 4, 32, 9, P["s2"]), cv.rect(29, 0, 34, 1, P["s1"])
    for x0 in (0, 54):                                      # the piers
        cv.rect(x0, 4, x0 + 9, 28, P["s1"]), cv.rect(x0 + 7, 4, x0 + 9, 28, P["s2"]), cv.rect(x0, 4, x0 + 9, 6, P["c2"]), cv.rect(x0, 4, x0 + 6, 4, P["c1"])
        for y in (7, 12, 17, 22, 27):
            cv.rect(x0, y, x0 + 9, y, P["s2"]), cv.rect(x0 + 2 + y % 4, y, x0 + 2 + y % 4, min(28, y + 5), P["s2"])
        cv.rect(x0 + 1, 24, x0 + 5, 25, P["g"]), cv.rect(x0, 29, x0 + 9, 29, P["c1"])
        cv.rect(x0 - 1, 3, x0 - 1, 28, P["o"]), cv.rect(x0 + 10, 3, x0 + 10, 28, P["o"])
        cv.rect(x0, 3, x0 + 9, 3, P["o"])
    return cv


def _planks_v(cv, x0, y0, x1, y1):
    """Boards side by side, one walks across them from left to right."""
    P = PC
    for x in range(x0, x1 + 1):
        k = (x - x0) % 5
        cv.rect(x, y0, x, y1, P["t2"] if k == 4 else P["c2"] if k == 0 else P["t1"])
        if k == 2:
            cv.set(x, y0 + 2 + (x * 3) % 5, P["t2"]), cv.set(x, y1 - 3, P["t2"])


def bridge_h(end=0):
    """1x2: a rail at the back, planks two cells deep, a rail in front. end -1: its left end, 1: its right one."""
    P = PC
    cv = Canvas(16, 32)
    _planks_v(cv, 0, 6, 15, 26)
    cv.rect(0, 27, 15, 29, P["t3"]), cv.rect(0, 30, 15, 30, P["o"]), cv.rect(0, 5, 15, 5, P["t3"])
    for y in (0, 23):
        cv.rect(0, y, 15, y, P["o"]), cv.rect(0, y + 1, 15, y + 1, P["c2"]), cv.rect(0, y + 2, 15, y + 2, P["t1"]), cv.rect(0, y + 3, 15, y + 3, P["o"])
    x = 0 if end < 0 else 11 if end > 0 else 6
    for y in (0, 22):
        cv.rect(x, y, x + 4, y + 8, P["o"]), cv.rect(x + 1, y + (y > 0), x + 3, y + 7, P["t1"]), cv.rect(x + 1, y + (y > 0), x + 1, y + 7, P["c2"]), cv.rect(x + 3, y + 1, x + 3, y + 7, P["t2"])
    if end:
        cv.rect(0 if end < 0 else 15, 9, 0 if end < 0 else 15, 21, P["t3"])
    return cv


def bridge_v(end=0):
    """2x1: planks across, a rail on both sides. end -1: its upper end, 1: its lower one."""
    P = PC
    cv = Canvas(32, 16)
    for y in range(16):
        k = y % 5 if y < 15 else 4
        cv.rect(3, y, 28, y, P["t2"] if k == 4 else P["c2"] if k == 0 else P["t1"])
    for x, y in ((7, 2), (20, 7), (13, 12), (24, 3)):
        cv.rect(x, y, x + 2, y, P["t2"])
    for x in (0, 28):
        cv.rect(x, 0, x, 15, P["o"]), cv.rect(x + 1, 0, x + 1, 15, P["c2"]), cv.rect(x + 2, 0, x + 2, 15, P["t1"]), cv.rect(x + 3, 0, x + 3, 15, P["o"])
    y = 0 if end < 0 else 8 if end > 0 else 5
    for x in (0, 27):
        cv.rect(x, y, x + 4, y + 7, P["o"]), cv.rect(x + 1, y + 1, x + 3, y + 6, P["t1"]), cv.rect(x + 1, y + 1, x + 1, y + 6, P["c2"]), cv.rect(x + 3, y + 2, x + 3, y + 6, P["t2"])
    return cv


def boat():
    """A small rowing boat, its oars laid in."""
    cv = Canvas(48, 32)
    P = PC

    def half(x):
        u = (x + .5 - 24) / 21.5
        return 8.2 * math.sqrt(max(0, 1 - abs(u) ** 2.6)) if u > 0 else 8.2 * math.sqrt(max(0, 1 - abs(u) ** 3.6))
    for x in range(3, 46):
        h = half(x)
        if h <= 0:
            continue
        for y in range(int(13 - h), int(13 + h) + 7):
            c = P["b2"] if y > 13 + h + 5 else P["r3"] if y > 13 + h + 2 else P["r2"]                  # the outside
            if y <= 13 + h:
                e = 13 + h - y if y > 13 else y - (13 - h)
                c = P["c1"] if e < 1.4 and y < 13 else P["c2"] if e < 1.6 else P["t3"] if y < 13 - h + 4 else P["t2"] if (y % 3) else P["t3"]
            cv.set(x, y, c)
    for x in (12, 24, 35):                                  # thwarts
        h = half(x) - 1.5
        cv.rect(x, int(13 - h), x + 3, int(13 + h), P["t1"]), cv.rect(x, int(13 - h), x, int(13 + h), P["c2"]), cv.rect(x + 4, int(13 - h), x + 4, int(13 + h), P["t3"])
    line(cv, 9, 16, 40, 10, P["o"], 1), line(cv, 9, 15, 40, 9, P["c2"], 1), cv.rect(5, 14, 10, 17, P["t1"]), cv.rect(5, 14, 10, 14, P["c2"])
    rim(cv, P["o"], P["b2"])
    for x in range(6, 42, 4):
        cv.rect(x, 27 + (x // 4) % 2, x + 2, 27 + (x // 4) % 2, P["b1"])
    return cv


def rodstand():
    """A rod on a forked stick, a red float, a bucket."""
    cv = Canvas(16, 32)
    P = PC
    cv.rect(4, 19, 5, 29, P["t2"]), cv.set(3, 18, P["t2"]), cv.set(6, 18, P["t2"]), cv.set(4, 19, P["t1"])
    line(cv, 1, 28, 13, 2, P["t3"], 2), line(cv, 1, 28, 13, 2, P["t1"]), cv.rect(3, 22, 4, 24, P["s1"])
    cv.rect(8, 22, 14, 29, P["s2"]), cv.rect(8, 22, 10, 29, P["s1"]), cv.rect(8, 21, 14, 22, P["b1"]), cv.rect(8, 21, 14, 21, P["c1"]), cv.rect(8, 25, 14, 25, P["o"])
    cv = under(cv, 9, 29.2, 7, 1.6, P["sh"])
    rim(cv, P["o"], P["sh"])
    for y in range(3, 14):
        cv.set(15, y, P["c1"])
    cv.rect(14, 13, 15, 14, P["r2"]), cv.rect(14, 15, 15, 15, P["c1"])
    return cv


def kingfisher():
    """An old mooring post, and who fishes from it."""
    cv = Canvas(16, 32)
    P = PC
    cv.rect(6, 15, 10, 28, P["t2"]), cv.rect(6, 15, 7, 28, P["t1"]), cv.rect(10, 15, 10, 28, P["t3"]), cv.rect(6, 14, 10, 15, P["c2"]), cv.rect(6, 19, 10, 20, P["c1"]), cv.rect(6, 25, 10, 28, P["g"])
    cv.rect(6, 5, 10, 8, P["b2"]), cv.rect(7, 4, 9, 4, P["b2"]), cv.rect(7, 5, 8, 5, P["b1"])                       # head
    cv.rect(1, 7, 5, 7, P["o"]), cv.rect(3, 6, 5, 6, P["o"]), cv.set(6, 7, P["r2"]), cv.set(6, 6, P["o"]), cv.rect(8, 7, 9, 7, P["r2"]), cv.set(10, 7, P["c1"])
    cv.rect(6, 8, 7, 9, P["c1"]), cv.rect(6, 9, 8, 13, P["r2"]), cv.rect(9, 8, 11, 12, P["b2"]), cv.rect(9, 9, 9, 11, P["b1"]), cv.rect(11, 12, 12, 15, P["b2"]), cv.set(7, 14, P["r3"])
    cv.outline(P["o"])
    for x, y, n in ((3, 29, 10), (5, 31, 7)):
        cv.rect(x, y, x + n, y, P["c1"] if y == 29 else P["b1"])
    return cv


def sacks():
    """Flour."""
    cv = Canvas(16, 16)
    P = PC
    for x, y in ((3, 7), (9, 7), (6, 2)):
        disc(cv, x + 2, y + 4, 3.8, 3.8, P["t3"]), disc(cv, x + 2, y + 3.6, 3.4, 3.4, P["c2"]), disc(cv, x + 1.4, y + 3, 2.2, 2.4, P["c1"])
        cv.rect(x + 1, y - 1, x + 3, y, P["c2"]), cv.rect(x + 1, y + 1, x + 3, y + 1, P["r3"])
    cv = under(cv, 8, 14, 7.4, 1.6, P["sh"])
    return rim(cv, P["o"], P["sh"])


def barrel():
    cv = Canvas(16, 16)
    P = PC
    for y in range(3, 15):
        w = 4.4 + 1.2 * math.sin((y - 3) / 11.0 * math.pi)
        for x in range(int(8 - w), int(8 + w) + 1):
            f = (x + .5 - 8 + w) / (2 * w)
            cv.set(x, y, P["s2"] if y in (5, 11) else P["c2"] if f < .2 else P["t1"] if f < .6 else P["t2"])
    disc(cv, 8, 3.4, 4.4, 2, P["t3"]), disc(cv, 8, 3.4, 3.4, 1.4, P["b1"])
    cv = under(cv, 9, 14, 6, 1.6, P["sh"])
    return rim(cv, P["o"], P["sh"])


def wheel():
    """The sluice's hand wheel: red iron on a post. Every one of them turns the same sluice."""
    cv = Canvas(16, 16)
    P = PC
    cv.rect(7, 9, 9, 14, P["s2"]), cv.rect(7, 9, 7, 14, P["s1"]), cv.rect(5, 14, 11, 14, P["s2"])
    for y in range(16):
        for x in range(16):
            d = math.hypot(x + .5 - 8.5, y + .5 - 6)
            if 3.7 < d < 5.7:
                cv.set(x, y, P["r2"] if x + y < 16 else P["r3"])
    cv.rect(8, 2, 8, 9, P["r3"]), cv.rect(4, 5, 12, 5, P["r2"]), cv.rect(7, 4, 9, 6, P["o"]), cv.set(8, 5, P["y"]), cv.set(5, 3, P["c1"]), cv.set(6, 2, P["c1"])
    cv = under(cv, 9, 14.4, 5.4, 1.5, P["sh"])
    return rim(cv, P["o"], P["sh"])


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


def _c(f, **other):
    """An object of the meadow's village in this palette."""
    return lambda: recolour(f(), repaint(aw.PC, PC, **dict(dict(r1="c2", s="s1"), **other)))


KD = dict(kit.KD, sh=(80, 144, 84))
OBJECTS = collections.OrderedDict([
    ("iris", _o(1, 2, "a", iris, "./.", "^/.")), ("meadowsweet", _o(1, 2, "a", meadowsweet, "./.", "^/.")), ("rushes", _o(1, 2, "a", rushes, "./.", "^/.")),
    ("reeds", _o(1, 2, "a", reeds, "./.", "^/.")), ("loosestrife", _o(1, 2, "a", loosestrife, "./.", "^/.")), ("longgrass", _o(1, 1, "a", longgrass, None, "^")),
    ("forgetmenot", _o(1, 1, "a", forgetmenot)), ("butterbur", _o(2, 1, "a", butterbur)), ("lily", _o(1, 1, "a", lily)),
    ("waterweed", _o(1, 1, "a", waterweed)), ("eddy", _o(1, 1, "a", eddy)), ("alder", _o(2, 2, "a", alder, "##/##")),

    ("willow", _o(3, 3, "b", willow, ".../.#./.#.", "^^^/^.^/...")), ("poplar", _o(2, 5, "b", poplar, "../../../##/##", "^^/^^/^^/../..")),
    ("tree", _o(3, 4, "b", _again(aw.tree), ".../.../.../.#.", "^^^/^^^/^^^/...")), ("tree_small", _o(2, 3, "b", _again(aw.tree_small), "../../##", "^^/^^/..")),
    ("wood", _o(2, 2, "b", _again(aw.wood), "##/##")), ("stone", _o(1, 1, "b", _again(aw.stone), "#")), ("rock", _o(2, 2, "b", _again(aw.rock), "##/##")),
    ("stump", _o(1, 1, "b", _again(aw.stump), "#")), ("wetstone", _o(1, 1, "b", wetstone, "#")), ("stepstone", _o(1, 1, "b", lambda: wetstone(True))),
    ("wall_l", _o(1, 1, "b", wall_l, "#")), ("wall_m", _o(1, 1, "b", wall_m, "#")), ("wall_r", _o(1, 1, "b", lambda: aw.hs.flip_h(wall_l()), "#")), ("wall_v", _o(1, 1, "b", wall_v, "#")),

    ("mill", _o(7, 6, "c", mill, "......./#######/#######/#######/#######/#######", "^^^^^^^/......./......./......./......./.......")),
    ("weir_shut", _o(4, 2, "c", weir, "####/####")), ("weir_open", _o(4, 2, "c", lambda: weir(True), "####/####")),
    ("bridge_h", _o(1, 2, "c", bridge_h)), ("bridge_hl", _o(1, 2, "c", lambda: bridge_h(-1))), ("bridge_hr", _o(1, 2, "c", lambda: bridge_h(1))),
    ("bridge_v", _o(2, 1, "c", bridge_v)), ("bridge_vt", _o(2, 1, "c", lambda: bridge_v(-1))), ("bridge_vb", _o(2, 1, "c", lambda: bridge_v(1))),
    ("jetty", _o(1, 1, "c", _c(aw.pier_v))), ("boat", _o(3, 2, "c", boat, "###/###")), ("rodstand", _o(1, 2, "c", rodstand, "./#", "^/.")),
    ("kingfisher", _o(1, 2, "c", kingfisher, "./#", "^/.")), ("sacks", _o(1, 1, "c", sacks, "#")), ("barrel", _o(1, 1, "c", barrel, "#")),
    ("lamp", _o(1, 3, "c", _c(aw.lamp), "././#", "^/^/.")), ("bench", _o(2, 1, "c", _c(aw.bench), "##")), ("showstump", _o(3, 3, "c", _c(aw.showstump), "###/###/###")),
    ("fence_h", _o(1, 1, "c", _c(aw.fence_h), "#")), ("fence_v", _o(1, 1, "c", _c(aw.fence_v), "#")), ("fence_post", _o(1, 1, "c", _c(aw.fence_post), "#")),
    ("gate_shut", _o(2, 1, "c", _c(aw.gate_shut), "##")), ("gate_open", _o(2, 1, "c", _c(aw.gate_open), "..")), ("wheel", _o(1, 1, "c", wheel, "#")),
] + kit.camp_objects(KD) + [("noticeboard", _o(1, 2, "d", noticeboard, "./#", "^/."))])

WALK = {"stepstone", "bridge_h", "bridge_hl", "bridge_hr", "bridge_v", "bridge_vt", "bridge_vb", "jetty"}
PERCH = dict(iris=(8, 14), meadowsweet=(8, 13), alder=(16, 12), waterweed=(8, 8), wetstone=(8, 6), eddy=(8, 8), rushes=(8, 8), willow=(24, 34), poplar=(16, 64))
MINI = dict(grass="g1", lawn="g1", path="paper", water="b1", sand="shade", cobble="rule", wood="g2", tree="g2", tree_small="g2", willow="g2", poplar="g2", alder="g2", reeds="g2", rushes="g2",
            iris="y1", meadowsweet="white", loosestrife="r1", longgrass="y1", mill="ink2", weir_shut="ink2", weir_open="b2", bridge_h="y2", bridge_hl="y2", bridge_hr="y2", bridge_v="y2",
            bridge_vt="y2", bridge_vb="y2", jetty="y2", boat="r2", wetstone="grey", stepstone="grey", rock="grey", stone="grey", wall_l="grey", wall_m="grey", wall_r="grey", wall_v="grey",
            showstump="y2", camp="r2", jar_table="r2", wheel="r1", gate_shut="y2", gate_open="y2", noticeboard="y2")

# ---- backdrops -----------------------------------------------------------------------------------------------------------------------------
BACKDROPS = ["weed", "overwater", "wetstones"]
_WA = [(72, 124, 144), (84, 140, 156), (100, 156, 168), (136, 184, 188), (60, 108, 132)]


def _ripples(cv, w, k=1.0):
    t = 2 * math.pi / 128
    for y in range(128):
        for x in range(128):
            v = math.sin(t * (4 * y + x) + 1.4 * math.sin(t * 2 * x)) + math.sin(t * (7 * y - 2 * x) + 1.2 * math.sin(t * 3 * x + 1)) * .7
            cv.p[y][x] = w[4] if v < -1.15 * k else w[0] if v < .4 else w[1] if v < 1.2 else w[2]
            if 1.45 < v < 1.52:
                cv.p[y][x] = w[3]


def _b_weed():
    """Green tresses under running water."""
    cv = Canvas(128, 128)
    _ripples(cv, _WA)
    w = kit._Wrap(cv)
    g = [(64, 116, 104), (76, 132, 100), (96, 152, 104), (124, 172, 116)]
    for i, (x0, y0, ln, n) in enumerate(((6, 20, 92, 5), (70, 50, 88, 5), (24, 84, 96, 6), (90, 112, 80, 4))):
        for j in range(n):
            for s in range(ln):
                t = s / float(ln)
                y = y0 + (j - n / 2.0) * (2 + 5 * math.sin(t * math.pi)) + 3 * math.sin(t * 7 + i + j * .3)
                r = 2.4 * math.sin(math.pi * min(1, t * .9 + .1)) + .4
                for k in range(int(-r), int(r) + 1):
                    w.set(int(x0 + s), int(y + k), g[3] if k == int(-r) and s % 9 < 5 else g[2] if k < 0 else g[1] if k < r - 1 else g[0])
    for x, y in ((40, 24), (100, 48), (62, 90), (120, 108), (16, 74)):
        for a in range(5):
            disc_w(w, x + 3.4 * math.cos(a * 1.257), y + 3.0 * math.sin(a * 1.257), 2.4, (216, 224, 216))
        disc_w(w, x, y, 1.6, (212, 188, 108))
    return cv


def disc_w(w, cx, cy, r, c, ry=None):
    ry = ry or r
    for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for x in range(int(cx - r) - 1, int(cx + r) + 2):
            if ((x + .5 - cx) / r) ** 2 + ((y + .5 - cy) / ry) ** 2 <= 1:
                w.set(x, y, c)


def _b_overwater():
    """Willow and alder leaves hang over the stream."""
    cv = Canvas(128, 128)
    _ripples(cv, _WA)
    w = kit._Wrap(cv)
    g = [(148, 184, 116), (116, 160, 104), (88, 132, 96), (64, 104, 88)]
    bark = (104, 92, 92)
    for i, pts in enumerate(([(-8, 10), (40, 6), (70, 40)], [(140, 60), (96, 62), (60, 96)], [(10, 134), (30, 92), (24, 66)], [(132, 138), (110, 112), (112, 88)])):
        way = []
        for k in range(41):
            t = k / 40.0
            way.append(tuple((1 - t) ** 2 * pts[0][q] + 2 * t * (1 - t) * pts[1][q] + t * t * pts[2][q] for q in (0, 1)))
        for sh in (1, 0):                                   # the shadow on the water, then the twig
            for k in range(3, 40, 5):
                x, y = way[k]
                a = math.atan2(way[k + 1][1] - way[k - 1][1], way[k + 1][0] - way[k - 1][0])
                for s in (-1, 1):
                    aw._leaf_shape(cv, x + sh * 4, y + sh * 6, a + s * .75, 23 - k * .2, 4.2, (_WA[4],) * 4 if sh else (g[0], g[1], g[2], g[3]), vein=not sh)
            for (x0, y0), (x1, y1) in zip(way, way[1:]):
                if not sh:
                    line(w, x0, y0, x1, y1, bark, 2)
    return cv


def _b_wetstones():
    """The bed at the water's edge: smooth stones, dark and shining."""
    cv = aw._b_stones()
    pairs = {(188, 184, 172): (156, 168, 172), (168, 164, 156): (116, 132, 144), (148, 144, 144): (96, 112, 128), (124, 120, 128): (76, 92, 112), (200, 180, 152): (168, 156, 148),
             (180, 160, 136): (136, 124, 124), (156, 136, 120): (112, 104, 112), (112, 92, 80): (60, 92, 112), (88, 72, 76): (48, 72, 96), (132, 152, 100): (100, 136, 108), (104, 128, 92): (80, 116, 100)}
    recolour(cv, pairs)
    w = kit._Wrap(cv)
    for x, y, n in ((20, 18, 6), (84, 40, 7), (52, 70, 6), (108, 96, 6), (24, 112, 7), (70, 118, 5)):      # the light on them
        for k in range(n):
            w.set(x + k, y - int(1.4 * math.sin(k * math.pi / n)), (204, 216, 212))
    return cv


def backdrop(name):
    return globals()["_b_" + name]()


SCENE = """
gggggggggggggaaaagggggggggggggggg
gggggggggggggaaaaggggggggggggggg
gggggggggggggaaaaggggggggggggggg
gggggggggggggaaaaggggllllllllggg
gggggggggccccaaaagggglllllllllgg
gggggggccccccaaaagggglllllllllgg
gggggggccccccaaaaagggllllllllggg
gggggggccccccaaaaaaggggggggggggg
gpppppppppccgaaaaaaaaagggggggggg
gppppppppppppaaaaaaaaaaaaggggggg
ggggggggggpppaaaaaaaaaaaaaaaaaaa
gggggggggggppggaaaaaaaaaaaaaaaaa
gggggggggggppgsssaaaaaaaaaaaaaaa
gggggggggggppgssssssaaaaaaaaaaaa
ggggggggggpppggssssgggggaaaaaaaa
gggggggppppppgggggggggggggpppggg
gppppppppppppppppppppppppppppppp
pppppppppggpppppppppppppppppppp
ppggggggggggggggggggggggppgggggg
ggggggggggggggggggggggggppgggggg
aaaaaaaaaggggggggggggggpppggaaaa
aaaaaaaaaaaaaaggggggaaaaaaaaaaaa
aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
"""
SCENE = "\n".join((r + "g" * 32)[:32] for r in SCENE.strip().split("\n"))
SCENE_OBJ = [(("wood"), x, 0) for x in list(range(0, 12, 2)) + list(range(18, 32, 2))] + [
    ("mill", 6, 1), ("weir_open", 13, 3), ("sacks", 6, 7), ("barrel", 5, 6), ("lamp", 4, 5), ("wall_l", 0, 6), ("wall_m", 1, 6), ("wall_m", 2, 6), ("wall_r", 3, 6), ("willow", 17, 5), ("tree", 1, 2),
    ("camp", 22, 3), ("jar_table", 26, 4), ("signpost", 13, 14), ("showstump", 4, 11), ("poplar", 29, 2), ("poplar", 20, 2), ("poplar", 0, 9), ("alder", 26, 8), ("willow", 8, 11), ("bench", 24, 7),
    ("bridge_vt", 24, 20), ("bridge_v", 24, 21), ("bridge_v", 24, 22), ("bridge_vb", 24, 23), ("boat", 9, 21), ("jetty", 7, 19), ("jetty", 7, 20), ("jetty", 7, 21), ("kingfisher", 13, 20), ("rodstand", 6, 18),
    ("bridge_hl", 13, 8), ("bridge_h", 14, 8), ("bridge_h", 15, 8), ("bridge_hr", 16, 8),
    ("stepstone", 23, 10), ("stepstone", 23, 11), ("stepstone", 23, 12), ("stepstone", 23, 13), ("wetstone", 20, 11), ("wetstone", 28, 12), ("wetstone", 3, 22), ("eddy", 26, 12), ("eddy", 17, 10), ("eddy", 5, 22),
    ("waterweed", 18, 12), ("waterweed", 19, 12), ("waterweed", 30, 12), ("waterweed", 29, 13), ("waterweed", 17, 22), ("waterweed", 18, 22), ("waterweed", 19, 23), ("lily", 21, 22), ("lily", 2, 21),
    ("iris", 19, 14), ("iris", 20, 13), ("iris", 0, 18), ("iris", 1, 18), ("iris", 12, 19), ("meadowsweet", 21, 14), ("meadowsweet", 22, 14), ("meadowsweet", 15, 19), ("meadowsweet", 16, 19), ("rushes", 28, 9),
    ("rushes", 29, 9), ("rushes", 27, 19), ("rushes", 28, 19), ("rushes", 19, 19), ("reeds", 20, 19), ("reeds", 21, 19), ("loosestrife", 30, 8), ("loosestrife", 31, 9), ("loosestrife", 9, 18), ("loosestrife", 10, 19),
    ("forgetmenot", 18, 13), ("forgetmenot", 14, 11), ("forgetmenot", 17, 19), ("butterbur", 3, 19), ("butterbur", 20, 7), ("longgrass", 12, 18), ("longgrass", 13, 18), ("longgrass", 14, 18), ("alder", 29, 17),
    ("tree_small", 17, 16), ("stone", 15, 12), ("rock", 28, 6), ("fence_post", 27, 18), ("fence_h", 28, 18)]
SCENE_PEOPLE = [("tansy", 0, 11, 9), ("rusk", 0, 9, 8), ("reed", 0, 7, 20), ("fern", 0, 23, 12), ("sorrel", 0, 25, 6), ("tansy", 5, 15, 16), ("tansy", 5, 14, 9), ("dot", 0, 25, 22), ("moss", 0, 8, 16)]

if __name__ == "__main__":
    sys.exit(kit.main(sys.modules[__name__]))
