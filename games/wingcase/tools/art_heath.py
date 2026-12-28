#!/usr/bin/env python3
"""Wingcase: the red heath and its sand pit, code-drawn (DESIGN.md, "Art contract"). The same offers as art_wood.py, which also holds the
shared parts: ground_tile, OBJECTS, BACKDROPS and backdrop, PERCH, JARS3, MINI.

    python3 games/wingcase/tools/art_heath.py [--preview FILE] [--check]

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
GR = dict(g1=(204, 192, 116), g2=(166, 164, 96), g3=(130, 132, 84), h=(184, 104, 104), l1=(172, 196, 108),       # turf, its red stems, grazed green
          p1=(248, 236, 204), p2=(228, 204, 160), s1=(248, 216, 152), s2=(232, 188, 120), s3=(180, 132, 92),     # the track, the hot sand
          w1=(72, 80, 100), w2=(48, 52, 72))                                                                    # the bog
WATER_GLINT = [(196, 208, 212), (140, 156, 172), (104, 116, 136)]
GROUND_KINDS = ["grass", "lawn", "path", "water", "sand", "cobble"]


def _grass(v):
    """Heath turf: wiry grass, red stems, crumbs of lichen."""
    cv = Canvas(16, 16)
    cv.rect(0, 0, 15, 15, GR["g2"])
    aw._tufts(cv, [[(3, 4, 3), (12, 11, 2)], [(2, 10, 4), (11, 3, 3), (13, 13, 2)], [(4, 11, 3), (12, 5, 4)], [(10, 11, 3), (13, 4, 2)]][v], GR["g3"], GR["g1"])
    for x, y in [((9, 7), (5, 13), (14, 2)), ((6, 4), (8, 14), (1, 2)), ((3, 3), (10, 13), (8, 8)), ((7, 13), (13, 9))][v]:
        cv.set(x, y, GR["h"]), cv.set(x, y + 1, GR["h"]), cv.set(x + 1, y + 1, GR["g3"])
    if v == 3:                                              # a crumb of pale lichen, a few heather seedlings
        for x, y, c in ((3, 6, "p1"), (4, 6, "p2"), (3, 7, "p2"), (5, 7, "p1"), (4, 8, "g3"), (5, 8, "g3")):
            cv.set(x, y, GR[c])
    if v == 1:
        for x, y in ((6, 8), (8, 7), (7, 9)):
            cv.set(x, y, GR["h"]), cv.set(x, y + 1, GR["g3"])
    return cv


def _lawn(x, y, v):
    if (x, y) in [{(4, 5), (5, 5), (12, 12)}, {(2, 11), (3, 11), (11, 4)}, {(7, 3), (13, 9), (14, 9)}, {(3, 6), (10, 13), (11, 13)}][v]:
        return GR["g2"]
    if (x, y) in [{(9, 9)}, {(6, 6)}, {(3, 12)}, {(12, 4)}][v]:
        return GR["g1"]
    return GR["l1"]


def _path(x, y, v):
    for px, py, n in [((10, 11, 3), (3, 4, 2)), ((6, 10, 3), (12, 3, 2)), ((2, 12, 2), (9, 6, 3)), ((5, 3, 3), (12, 9, 2))][v]:
        if y == py and px <= x < px + n:
            return GR["p2"]
    if v == 2 and (x, y) in ((12, 11), (13, 11)):
        return GR["s2"]
    if v == 2 and (x, y) in ((12, 12), (13, 12)):
        return GR["s3"]
    return GR["p1"]


def _sand(x, y, v):
    """Ripples the wind has drawn, a shell of shade under each."""
    for i, (y0, x0, n) in enumerate([((3, 1, 9), (10, 6, 9)), ((5, 5, 10), (12, 1, 8)), ((2, 7, 8), (8, 2, 10), (13, 8, 6)), ((6, 3, 7),)][v]):
        Y = y0 + int(round(1.1 * math.sin((x - x0) * .7 + i)))
        if x0 <= x < x0 + n and y == Y:
            return GR["s2"]
    if v == 3 and (x, y) in ((11, 11), (12, 11), (11, 12)):
        return GR["s3"] if y == 12 else GR["p1"]
    if (x * 7 + y * 11) % 53 == 0:
        return GR["s2"]
    return GR["s1"]


def _cobble(x, y, v):
    """The pit's floor: sand pressed hard, the digger's tracks in it."""
    if v == 1 or v == 3:
        for x0 in (2, 10):
            if x0 <= x < x0 + 4 and y % 4 < 2:
                return GR["s3"] if y % 4 == 1 else GR["s2"]
    for px, py, n in ((6, 5, 2), (13, 10, 2), (3, 12, 3)):
        if v in (0, 2) and y == py + v // 2 and px <= x < px + n:
            return GR["s2"]
        if v == 2 and y == py + 2 and px <= x < px + n - 1:
            return GR["s3"]
    return GR["p2"]


def _water(x, y, v):
    for i, (gx, gy, n) in enumerate([[(3, 5, 5)], [(6, 3, 4), (1, 11, 4)], [(8, 9, 5)], [(9, 6, 3), (4, 13, 4)]][v]):
        if y == gy and gx <= x < gx + n:
            return WATER_GLINT[(i + v) % 3]
        if y == gy + 1 and gx + 1 <= x < gx + n + 1:
            return WATER_GLINT[(i + v + 1) % 3]
    if v == 2 and (x, y) in ((3, 3), (4, 3), (3, 4)):       # a leaf of bog moss
        return GR["g3"]
    return GR["w1"]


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
            dn = y - aw._wob(x, 0) if not S["n"] else 99
            if kind == "water":
                if d < 0:                                   # red bog moss round the pool
                    c = GR["h"] if d > -1.3 and (x + y) % 3 else GR["g3"] if d > -1.6 else GR["g2"]
                elif d < 1:
                    c = GR["w2"]
                elif dn < 4.6:
                    c = GR["w2"] if dn > 3.8 else GR["g3"]
                elif d < 3.4 or dn < 6.6:
                    c = GR["w2"]
            elif d < 0:
                c = GR["g2"]
                if d > -1.2 and (x * 3 + y * 5) % 4 == 0:
                    c = GR["g3"]
            elif d < 1:
                c = {"lawn": GR["g1"], "path": GR["p2"], "sand": GR["s3"], "cobble": GR["s3"]}[kind]
            elif kind in ("sand", "cobble") and dn < 3.6:   # the turf's edge stands over the sand
                c = GR["s3"] if dn < 2.4 else GR["s2"]
            cv.p[y][x] = c
    return cv


# ---- group a: plants of the heath ------------------------------------------------------------------------------------------------------------
PA = dict(o=(40, 44, 60), g1=(180, 200, 100), g2=(124, 160, 80), g3=(80, 120, 76), g4=(48, 76, 72),
          V=(232, 160, 224), v=(168, 92, 176), P=(255, 200, 212), p=(224, 96, 140), W=(255, 252, 240), y=(255, 216, 56), n=(228, 156, 44),
          c=(244, 216, 148), k=(196, 144, 84), b=(116, 76, 68))
LEAF4 = [PA["g1"], PA["g2"], PA["g3"], PA["g4"]]


def heather(light="V", dark="v", seed=2):
    """A cushion of upright sprigs, bells from the foot to the tip."""
    cv = Canvas(16, 16)
    disc(cv, 8, 11.5, 7, 3.4, PA["g4"]), disc(cv, 8, 10.6, 6.4, 3, PA["g3"])
    rnd = random.Random(seed)
    for x, top, lean in ((1, 7, -1), (14, 7, 1), (3, 4, -1), (12, 4, 1), (5, 2, 0), (10, 2, 1), (7, 4, 0), (8, 1, 0), (2, 10, -1), (13, 10, 0), (4, 8, 0), (11, 8, 0), (6, 7, 0), (9, 6, 0)):
        n = 12 - top
        for i in range(n):
            X = x + (lean if i > n * .6 else 0)
            Y = 12 - i
            t = i / float(n)
            if t > .12:
                cv.set(X, Y, PA[light] if (i + x) % 2 or t > .8 else PA[dark])
                if i % 2:
                    cv.set(X + (1 if (i // 2 + x) % 2 else -1), Y, PA[dark] if rnd.random() < .7 else PA[light])
            else:
                cv.set(X, Y, PA["g2"] if x % 2 else PA["g1"])
    for x in range(3, 14, 2):
        cv.set(x, 13, PA["g2"]), cv.set(x, 12, PA["g1"] if x % 4 == 1 else PA["g2"])
    cv.outline(PA["g4"])
    return cv


def gorse():
    """All spines, and yellow as an egg."""
    cv = Canvas(32, 32)
    foliage(cv, [(8, 14, 6.5, 6), (24, 14, 6.5, 6), (16, 10, 8.5, 7), (7, 22, 5.5, 6), (25, 22, 5.5, 6), (16, 20, 10, 8)], [PA["g2"], PA["g3"], PA["g3"], PA["g4"]], (16, 15, 15, 14), amp=.5, glob=.5, dark=PA["g4"], lx=.35)
    rnd = random.Random(9)
    for i in range(64):                                     # spines, away from the middle
        a, r = i * 2.39996, 12.6 * math.sqrt((i + 1) / 64.0)
        x, y = 16 + r * math.cos(a), 16.5 + r * math.sin(a) * .92
        ln = 3.2 if r > 9 else 2.6
        b = a if r > 6 else -1.57 + (x - 16) * .15
        line(cv, x, y, x + ln * math.cos(b), y + ln * math.sin(b), PA["g1"] if y < 15 and i % 3 else PA["g2"])
    f = Canvas(32, 32)
    for x, y in ((4, 10), (7, 5), (11, 3), (17, 3), (22, 5), (25, 9), (26, 14), (3, 16), (7, 13), (11, 7), (20, 8), (24, 18), (4, 21), (9, 23), (14, 25), (20, 23), (25, 22), (15, 6), (7, 18), (22, 13), (15, 1), (9, 9), (18, 6),
                 (2, 13), (27, 18), (12, 21)):
        stamp(f, x, y, [["yy.", "yyn", ".n."], [".yy", "yWy", "nyn"], ["yyy", "yyn", ".n."]][rnd.randrange(3)], PA)
    cv.outline(PA["o"])
    for y in range(32):
        for x in range(32):
            if f.p[y][x]:
                cv.set(x, y, f.p[y][x])
                if y < 31 and f.p[y + 1][x] is None and cv.p[y + 1][x] in LEAF4:
                    cv.set(x, y + 1, PA["g4"])
    out = under(cv, 16, 29, 12, 2, PA["g4"])
    out.outline(PA["o"])
    return out


def drygrass():
    """Straw-coloured, knee-high, whispering."""
    cv = Canvas(16, 16)
    for i, (x, top, lean) in enumerate(((1, 6, -1), (14, 5, 1), (3, 3, -2), (12, 4, 2), (5, 5, -1), (10, 2, 1), (7, 3, 0), (8, 6, 1), (2, 9, -1), (13, 9, 1), (4, 8, 0), (9, 8, 0), (11, 9, 0), (6, 9, 0))):
        aw._blade(cv, x, top, 14, lean, PA["k"] if i % 2 else PA["g2"], PA["c"] if i % 3 else PA["g1"])
    for x, y in ((1, 2), (11, 1), (14, 3), (7, 1)):
        cv.set(x, y, PA["c"]), cv.set(x, y + 1, PA["k"]), cv.set(x + 1, y + 1, PA["c"]), cv.set(x, y + 2, PA["c"])
    cv.rect(2, 14, 13, 14, PA["g3"])
    cv.outline(PA["b"])
    return cv


def cottongrass():
    cv = Canvas(16, 16)
    for x, top, lean in ((3, 6, -1), (6, 4, 0), (9, 3, 1), (12, 5, 1), (8, 8, 0), (5, 9, -1), (11, 9, 1)):
        aw._blade(cv, x, top, 14, lean, PA["g3"], PA["g2"])
    cv.outline(PA["g4"])
    for x, y in ((1, 4), (5, 2), (9, 1), (12, 4)):
        f = Canvas(16, 16)
        stamp(f, x, y, [".WW.", "WWWW", "WWWc", ".cc."], PA)
        f.outline(PA["g4"])
        cv.paste(f, 0, 0)
    return cv


def bilberry():
    cv = Canvas(16, 16)
    foliage(cv, [(5, 10, 4.4, 3.6), (11, 10, 4.4, 3.6), (8, 8, 5.4, 4.4), (8, 12, 6, 2.6)], LEAF4, (8, 9, 8, 6), amp=.6, glob=.4, dark=PA["g4"])
    for x, y in ((4, 9), (9, 6), (11, 11), (7, 11)):
        cv.rect(x, y, x + 1, y + 1, PA["o"]), cv.set(x, y, PA["v"])
    for x, y in ((6, 6), (12, 8), (3, 11)):
        cv.set(x, y, PA["p"])
    cv.outline(PA["o"])
    return cv


def juniper():
    """A dark flame, twice as tall as a child."""
    cv = Canvas(16, 32)
    for y in range(1, 30):
        w = 6.6 * math.sin(math.pi * min(1, ((y - 0) / 30.0) ** .8 * .72 + .03)) ** .85
        for x in range(16):
            u = (x + .5 - 8) / max(.8, w)
            if abs(u) <= 1 - (.12 if (y + x) % 3 == 0 else 0):
                nd = -.62 * u + .35 - y / 44.0 + leaf_light(x, y * 2 // 3, .6)
                cv.set(x, y, pick(nd, [PA["g1"], PA["g2"], PA["g3"], PA["g4"]], (.72, .22, -.32)))
    for x, y in ((6, 12), (10, 17), (5, 21), (9, 25), (7, 7)):
        cv.set(x, y, PA["v"]), cv.set(x + 1, y + 1, PA["o"])
    cv = under(cv, 8.5, 29, 6, 1.6, PA["g4"])
    cv.outline(PA["o"])
    return cv


# ---- group b: pines, stones, sand ----------------------------------------------------------------------------------------------------------------
PB = dict(o=(36, 40, 60), g1=(148, 188, 112), g2=(88, 144, 100), g3=(52, 104, 92), g4=(36, 68, 76),
          k1=(240, 156, 92), k2=(192, 112, 76), k3=(124, 84, 80), k4=(72, 52, 64), e1=(252, 224, 164), e2=(228, 180, 116),
          s1=(236, 232, 216), s2=(160, 156, 160), s3=(108, 104, 124), sh=(128, 124, 84))
PINE = [PB["g1"], PB["g2"], PB["g3"], PB["g4"]]


def pinetrunk():
    """A Scots pine: grey plates below, fox-red above, the crown in clouds."""
    cv = Canvas(48, 64)

    def mid(y):
        return 24 + 2.6 * math.sin((60 - y) / 30.0 * 2.2)
    for y in range(12, 61):
        t = (y - 12) / 48.0
        r = 2.4 + 3.4 * t + 3.2 * max(0, (y - 53) / 7.0) ** 2
        c0 = mid(y)
        for x in range(int(c0 - r), int(math.ceil(c0 + r))):
            f = (x + .5 - (c0 - r)) / (2 * r)
            if not 0 <= f <= 1:
                continue
            i = 0 if f < .24 else 1 if f < .58 else 2 if f < .86 else 3
            top = y < 36 + (x * 3) % 5                       # where the red bark begins
            ramp = [PB["e2"], PB["k1"], PB["k2"], PB["k3"]] if top else [PB["k1"], PB["k2"], PB["k3"], PB["k4"]]
            if not top and (y % 6 == (x // 3 % 2) * 3 or (x + (y // 6) * 2) % 5 == 0) and i < 3:
                i += 1
            elif top and (y * 3 + x) % 11 == 0 and i < 3:
                i += 1
            cv.set(x, y, ramp[i])
    for x0, y0, x1, y1 in ((24, 30, 11, 21), (26, 27, 38, 19), (25, 36, 35, 31)):           # limbs
        line(cv, x0, y0, x1, y1, PB["k2"], 2), line(cv, x0, y0 - 1, x1, y1 - 1, PB["k1"], 1)
    for cx, cy, rx, ry in ((24, 8, 12, 6.4), (10, 16, 9, 6), (38, 14, 9, 6), (24, 17, 11, 5.6), (37, 27, 7, 4.2), (12, 25, 7, 4)):
        c = Canvas(48, 64)
        foliage(c, [(cx - rx * .4, cy + 1, rx * .6, ry * .8), (cx + rx * .4, cy + 1, rx * .6, ry * .8), (cx, cy - .6, rx * .72, ry * .9)], PINE, (cx, cy, rx, ry), amp=.5, glob=.6, dark=PB["g4"], lx=.35)
        c.outline(PB["o"])
        cv.paste(c, 0, 0)
    cv = under(cv, 26, 60, 12, 2.6, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def pinewood():
    """The heath's border: clouds of pine over red limbs."""
    cv = Canvas(32, 32)
    cv.rect(0, 0, 31, 31, PB["o"])
    for cx, cy in ((8, 8), (24, 8), (0, 24), (16, 24)):
        for a, b in ((-3, 5), (2, 6)):
            for k in range(6):
                cv.set((cx + a + k // 2) % 32, (cy + b + k) % 32, PB["k2"]), cv.set((cx + a + 1 + k // 2) % 32, (cy + b + k) % 32, PB["k3"])
        foliage(cv, [(cx - 5, cy, 5.4, 5), (cx + 5, cy, 5.4, 5), (cx, cy - 3, 7, 5.4), (cx, cy + 2.4, 6, 4)], PINE, (cx, cy, 11, 9), wrap=(32, 32), amp=.5, glob=.55, dark=PB["g4"], lx=.35)
    return cv


def _b(f, **other):
    return lambda: recolour(f(), repaint(aw.PB, PB, **dict(dict(c="e1", W="s1"), **other)))


def barestone():
    """A flat warm stone, lichen on its shoulder: the best seat in the sun."""
    cv = Canvas(16, 16)
    disc(cv, 8, 9.6, 7.4, 5, PB["s3"]), disc(cv, 8, 8.2, 7.4, 5, PB["s2"]), disc(cv, 7.6, 7.6, 6.6, 4.2, PB["s1"])
    for x, y in ((3, 6), (4, 5), (3, 7)):
        cv.set(x, y, PB["e1"])
    for x, y in ((12, 9), (13, 9), (12, 10), (11, 10)):
        cv.set(x, y, PB["e2"])
    cv.rect(8, 11, 10, 11, PB["s2"]), cv.set(5, 10, PB["s2"])
    cv = under(cv, 9, 12, 7, 3, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def sandpatch():
    """Open sand among the heather. Flat."""
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            a = math.atan2(y + .5 - 16, x + .5 - 16)
            d = math.hypot((x + .5 - 16) / 15.2, (y + .5 - 16) / 12.6) / (1 + .06 * math.sin(3 * a + 2) + .05 * math.sin(5 * a + 1))
            if d < 1:
                c = PB["e1"]
                if d > .92:
                    c = PB["k2"] if a < 0 else PB["e2"]
                elif d > .84 and a < 0:
                    c = PB["e2"]
                elif d < .8 and (y - int(1.2 * math.sin(x * .6 + y // 6))) % 7 == 3 and (x + y * 3) % 17 > 4 and not (8 < x < 24 and 9 < y < 23):
                    c = PB["e2"]
                cv.set(x, y, c)
    for x, y in ((6, 20), (25, 12), (22, 24)):
        cv.set(x, y, PB["s2"]), cv.set(x + 1, y, PB["s1"]), cv.set(x, y + 1, PB["k2"]), cv.set(x + 1, y + 1, PB["k2"])
    return cv


def _face(cv, x, y, y0, y1):
    """One pixel of a sand wall: layers, a crumbling foot."""
    t = (y - y0) / float(max(1, y1 - y0))
    c = PB["e1"] if t < .5 else PB["e2"] if t < .85 else PB["k2"]
    q = y + int(1.4 * math.sin(x * .35))
    if q % 6 == 0:
        c = PB["e2"] if t < .5 else PB["k2"]
    cv.set(x, y, c)


def sandbank():
    """A little cliff of warm sand; half the holes have a tenant."""
    cv = Canvas(48, 32)
    for x in range(1, 47):
        u = (x + .5 - 24) / 23.0
        top = 6 + int(3.4 * abs(u) ** 3) + (x % 7 == 0)
        bot = 28 - int(3 * abs(u) ** 4)
        for y in range(top, bot + 1):
            _face(cv, x, y, top, bot)
        cv.set(x, top, PB["k2"]), cv.set(x, top + 1, PB["k2"] if x % 3 else PB["e2"])
        for y in range(top - 5 + (x * 5 % 3), top):         # the turf that hangs over
            cv.set(x, y, PB["g1"] if y < top - 3 else PB["g2"] if y < top - 1 else PB["g3"])
        if x % 4 == 1:
            cv.set(x, top, PB["g3"])
    for x, y, r in ((7, 14, 1.7), (12, 19, 1.5), (39, 13, 1.7), (35, 20, 1.4), (42, 20, 1.6), (9, 23, 1.2)):
        disc(cv, x + .4, y + .6, r + 1, r + .8, PB["e2"]), disc(cv, x, y, r, r, PB["o"]), cv.rect(int(x - 1), int(y + r + 1), int(x + 1), int(y + r + 1), PB["s1"])
    for x in (2, 14, 30, 43):                               # crumbs at its foot
        cv.rect(x, 29, x + 3, 29, PB["e2"]), cv.rect(x + 1, 28, x + 2, 28, PB["e1"])
    cv = under(cv, 24, 28.6, 23, 2.4, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def cliff(end=0):
    """The pit's wall in pieces of one cell: end -1 its left end, 0 the run, 1 its right one."""
    cv = Canvas(16, 32)
    for x in range(16):
        d = (x if end < 0 else 15 - x) if end else 99        # how far from the round end
        if d == 0:
            continue
        top, bot = 7 + (2 if d < 3 else 1 if d < 5 else 0), 29 - (2 if d < 3 else 0)
        for y in range(top, bot + 1):
            t = (y - top) / 22.0
            c = PB["e1"] if t < .5 else PB["e2"] if t < .85 else PB["k2"]
            q = (y * 2 + (x // 8) * 5 + (3 if 4 <= x % 16 < 11 else 0)) % 13
            if q < 2:
                c = PB["e2"] if t < .5 else PB["k2"]
            if d < 3 and end > 0:
                c = PB["e2"] if c == PB["e1"] else PB["k2"]
            cv.set(x, y, c)
        cv.set(x, top, PB["k2"]), cv.set(x, top + 1, PB["k2"] if x % 3 else PB["e2"])
        for y in range(top - 5 + (x * 5 % 3), top):
            cv.set(x, y, PB["g1"] if y < top - 3 else PB["g2"] if y < top - 1 else PB["g3"])
        if x % 4 == 1:
            cv.set(x, top, PB["g3"])
        cv.set(x, bot + 1, PB["o"])
        cv.set(x, top - 6 + (x * 5 % 3), PB["o"])
    if end:
        X, s = (1, -1) if end < 0 else (14, 1)
        cv.rect(X, 8, X, 27, PB["o"]), cv.set(X, 4, None)
        cv.set(X - s, 28, PB["o"])
    return cv


def burrow(stem=False):
    """The cricket's front door: a hole, and the doorstep it sings on, worn smooth."""
    cv = Canvas(16, 16)
    disc(cv, 8, 9.6, 7.2, 5, PB["e2"]), disc(cv, 8, 10.6, 5.8, 3.6, PB["e1"])
    disc(cv, 8, 6.4, 3.8, 3.0, PB["k2"]), disc(cv, 8, 6.8, 3.0, 2.4, PB["o"])
    cv.rect(5, 3, 11, 3, PB["k2"])
    for x, y in ((3, 12), (12, 11), (5, 13)):
        cv.set(x, y, PB["e2"])
    for x, lean in ((1, -1), (3, -1), (12, 1), (14, 1), (6, 0), (10, 0)):       # turf round it
        for k in range(4):
            cv.set(x + (lean if k > 2 else 0), 5 - k, PB["g1"] if k > 1 else PB["g2"])
    cv = under(cv, 8, 9.6, 7.8, 5.8, PB["sh"])
    if stem:                                                # a grass stem goes in
        curve(cv, [(8, 8), (11, 9), (14, 3)], PB["g4"]), curve(cv, [(8, 7), (11, 8), (14, 2)], PB["g1"])
        cv.rect(14, 0, 14, 2, PB["e1"]), cv.set(15, 1, PB["k2"]), cv.set(13, 1, PB["e2"])
    return cv


def antpit():
    """The antlion's funnel."""
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            dx, dy = (x + .5 - 8) / 7.4, (y + .5 - 8.4) / 6.0
            d = math.hypot(dx, dy)
            if d < 1:
                c = PB["s1"] if d > .84 and dy > 0 else PB["e1"] if d > .84 else PB["k2"] if dy < -.1 and d > .3 else PB["e2"] if d > .3 else PB["k4"]
                if .3 < d < .84 and abs(dx) > abs(dy) * 1.2:
                    c = PB["e2"] if dx > 0 else PB["k2"]
                if .3 < d < .84 and dy > .3 and abs(dx) < .5:
                    c = PB["e1"]
                if .5 < d < .56:
                    c = PB["e2"] if c == PB["k2"] else c
                cv.set(x, y, c)
    for x, y in ((3, 12), (12, 4), (13, 11)):
        cv.set(x, y, PB["e1"])
    for x in (7, 9):                                        # two jaws at the bottom
        cv.set(x, 8, PB["o"])
    return cv


def doorhole():
    """A small round hole in the sand, a crumb of spoil before it."""
    cv = Canvas(16, 16)
    disc(cv, 8, 9.4, 5.6, 4.0, PB["e2"]), disc(cv, 8, 10.4, 4.6, 2.8, PB["e1"])
    disc(cv, 8, 7.8, 3.0, 2.6, PB["k2"]), disc(cv, 8, 8.2, 2.3, 2.0, PB["o"])
    for x, y, c in ((5, 12, "s1"), (10, 12, "e2"), (12, 10, "k2"), (3, 9, "k2"), (8, 12, "s1")):
        cv.set(x, y, PB[c])
    return cv


def sandheap():
    cv = Canvas(32, 32)
    for y in range(7, 30):
        w = 14.6 * ((y - 6) / 23.0) ** .62
        for x in range(32):
            u = (x + .5 - 15) / max(1, w)
            if abs(u) <= 1:
                nd = -.8 * u - .05 + leaf_light(x // 2, y // 2, .28)
                cv.set(x, y, pick(nd, [PB["s1"], PB["e1"], PB["e2"], PB["k2"]], (.72, -.08, -.72)))
    for x0, y0, n in ((14, 11, 12), (18, 13, 10), (10, 17, 9)):       # little slides
        for k in range(n):
            cv.set(x0 + (1 if x0 > 12 else -1) * k // 3, y0 + k, PB["e2"] if x0 != 10 else PB["e1"])
    cv = under(cv, 17, 29, 14.6, 2.4, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def standingstone():
    """It has stood here for four thousand years and has seen every summer."""
    cv = Canvas(32, 48)
    pts = [(6, 45), (5, 30), (7, 14), (12, 4), (18, 2), (24, 9), (26, 26), (27, 45)]
    poly(cv, pts, PB["s2"])
    poly(cv, [(6, 45), (5, 30), (7, 14), (12, 4), (15, 5), (12, 18), (12, 34), (10, 45)], PB["s1"])
    poly(cv, [(12, 4), (18, 2), (22, 7), (15, 8)], PB["s1"])
    poly(cv, [(20, 12), (24, 9), (26, 26), (27, 45), (20, 45), (22, 28)], PB["s3"])
    for a, b, c, d in ((13, 14, 17, 20), (17, 20, 16, 27), (14, 33, 18, 38)):
        line(cv, a, b, c, d, PB["s3"])
    for y in range(14, 33):                                 # a very old spiral
        for x in range(9, 22):
            dx, dy = (x + .5 - 14.6) / 5.0, (y + .5 - 23) / 5.4
            d, a = math.hypot(dx, dy), math.atan2(dy, dx)
            if d < 1 and (d * 2.6 - a / 6.283) % 1 < .34:
                cv.set(x, y, PB["s3"])
    for x, y, w in ((8, 11, 2), (18, 5, 3), (8, 36, 3), (21, 39, 3), (7, 26, 1)):
        cv.rect(x, y, x + w, y, PB["e2"]), cv.rect(x, y + 1, x + w - 1, y + 1, PB["g2"])
    for x in (4, 8, 13, 18, 23, 26):
        aw._tufts(cv, [(x, 43, 3)], PB["g3"], PB["g1"])
    cv = under(cv, 18, 45, 13, 2.6, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


# ---- group c: people's things ----------------------------------------------------------------------------------------------------------------------
PC = dict(o=(40, 32, 56), c1=(255, 250, 236), c2=(232, 208, 172), t1=(188, 136, 92), t2=(136, 92, 72), t3=(84, 60, 64), y1=(255, 212, 76), y2=(232, 148, 44),
          r2=(212, 80, 60), g1=(136, 176, 116), g2=(80, 124, 96), b1=(156, 204, 220), s1=(192, 188, 188), s2=(124, 120, 136), sh=(128, 124, 84))


def _tyre(cv, x, y, r):
    """An iron wheel."""
    P = PC
    for Y in range(int(y - r) - 1, int(y + r) + 2):
        for X in range(int(x - r) - 1, int(x + r) + 2):
            d, a = math.hypot(X + .5 - x, Y + .5 - y), math.atan2(Y + .5 - y, X + .5 - x)
            if d <= r + 1:
                c = P["o"] if d > r else P["s1"] if d > r - 1.2 and X < x else P["s2"] if d > r - 1.6 else None
                if c is None and (min(abs(math.sin(a * 3)) * d / 3.0, 9) < .8 or d < 1.8):
                    c = P["s2"] if d > 1.8 else P["y2"]
                if c is None:
                    c = P["o"]
                cv.set(X, Y, c)


def hut():
    """The shepherdess lives on wheels: a round tin roof, green boards, a stove pipe."""
    cv = Canvas(64, 64)
    P = PC
    cv.rect(46, 1, 49, 16, P["s2"]), cv.rect(46, 1, 46, 16, P["s1"]), cv.rect(44, 0, 51, 2, P["t3"]), cv.rect(44, 0, 51, 0, P["s1"])
    cv.rect(6, 20, 57, 48, P["g1"])
    for x in range(6, 58):
        if (x - 6) % 5 == 4:
            cv.rect(x, 20, x, 48, P["g2"])
    cv.rect(6, 20, 57, 24, P["g2"]), cv.rect(6, 47, 57, 50, P["t2"]), cv.rect(6, 47, 57, 47, P["t1"]), cv.rect(6, 50, 57, 50, P["t3"])
    cv.rect(6, 20, 7, 47, P["c2"]), cv.rect(56, 20, 57, 47, P["c2"])
    for x in range(2, 62):                                  # the roof
        u = (x + .5 - 32) / 30.0
        t = 19 - int(14 * math.sqrt(max(0, 1 - abs(u) ** 2.3)))
        for y in range(t, 22):
            c = P["r2"] if x % 4 else P["t3"]
            if y == t or (x % 4 == 1 and y < t + 9):
                c = P["c2"] if x % 4 == 1 and y < t + 6 and x < 40 else P["r2"]
            if y > 19:
                c = P["t3"]
            cv.set(x, y, c)
    cv.rect(13, 27, 23, 46, P["t3"]), cv.rect(14, 28, 22, 46, P["t1"]), cv.rect(18, 28, 18, 46, P["t2"]), cv.rect(14, 37, 22, 37, P["t2"]), cv.rect(20, 39, 21, 40, P["y1"])       # a door in two halves
    cv.rect(15, 29, 21, 35, P["y1"]), cv.rect(15, 29, 17, 30, P["c1"]), cv.rect(18, 29, 18, 35, P["t2"])
    cv.rect(33, 27, 48, 39, P["c1"]), cv.rect(34, 28, 47, 38, P["y1"]), cv.rect(40, 28, 41, 38, P["c1"]), cv.rect(34, 33, 47, 33, P["c1"]), cv.rect(35, 29, 37, 30, P["c1"])
    for x in range(34, 48):                                 # a curtain, a box of heather
        cv.set(x, 28, P["r2"]) if x % 3 else None
    cv.rect(32, 41, 49, 43, P["t2"]), cv.rect(32, 41, 49, 41, P["t1"])
    for x in range(33, 49):
        cv.set(x, 40, P["g2"]), cv.set(x, 39, P["r2"] if x % 3 == 0 else P["c2"] if x % 3 == 1 else P["g2"])
    _tyre(cv, 11, 54, 6), _tyre(cv, 50, 54, 6)
    for i in range(3):                                      # the steps
        cv.rect(12 + 0, 49 + i * 4, 24 + i, 50 + i * 4, P["t1"]), cv.rect(12, 49 + i * 4, 24 + i, 49 + i * 4, P["c2"]), cv.rect(12, 51 + i * 4, 24 + i, 52 + i * 4, P["t3"])
    cv.rect(57, 49, 62, 50, P["t2"]), cv.rect(61, 51, 62, 58, P["t3"])                                    # the shaft
    cv = under(cv, 33, 60, 29, 2.6, P["sh"])
    return rim(cv, P["o"], P["sh"])


def digger():
    """Yellow, tired, on its lunch break."""
    cv = Canvas(64, 48)
    P = PC
    for x, y, r in ((9, 39, 5), (37, 39, 5)):
        disc(cv, x + .5, y + .5, r, r, P["t3"])
    cv.rect(9, 34, 37, 44, P["t3"])                         # tracks
    for x in range(6, 42, 3):
        cv.rect(x, 34, x, 35, P["s2"]), cv.rect(x, 43, x, 44, P["s2"])
    for x in (10, 19, 28, 37):
        disc(cv, x + .5, 39.5, 2.8, 2.8, P["s2"]), disc(cv, x + .2, 39.2, 1.4, 1.4, P["s1"])
    cv.rect(16, 31, 30, 33, P["s2"]), cv.rect(16, 31, 30, 31, P["s1"])
    cv.rect(3, 19, 40, 30, P["y1"]), cv.rect(3, 27, 40, 30, P["y2"]), cv.rect(3, 19, 40, 19, P["c1"]), cv.rect(2, 21, 2, 30, P["y2"])      # the body
    for x in (6, 9, 12):
        cv.rect(x, 22, x, 26, P["t3"])
    cv.rect(17, 28, 24, 29, P["o"])
    cv.rect(18, 4, 33, 26, P["y1"]), cv.rect(17, 3, 34, 5, P["y2"]), cv.rect(17, 3, 34, 3, P["y1"])                 # the cab
    cv.rect(20, 7, 31, 18, P["b1"]), cv.rect(20, 7, 31, 7, P["s2"]), cv.rect(25, 7, 25, 18, P["y2"]), cv.rect(28, 13, 30, 18, P["t3"])
    for i in range(6):
        cv.set(20 + i - (i > 4), 13 - i, P["c1"]), cv.set(21 + i - (i > 3), 14 - i, P["c1"])
    cv.rect(33, 6, 33, 26, P["y2"]), cv.rect(9, 12, 11, 18, P["s2"]), cv.rect(9, 12, 9, 18, P["s1"])
    for (x0, y0, x1, y1), w in (((36, 26, 47, 5), 5), ((47, 5, 57, 23), 4)):                                       # the arm
        line(cv, x0, y0, x1, y1, P["y2"], w), line(cv, x0, y0 - 1, x1, y1 - 1, P["y1"], w - 2)
    line(cv, 40, 13, 50, 10, P["s1"], 2), disc(cv, 49, 6, 2, 2, P["s2"]), disc(cv, 38.5, 26, 2.2, 2.2, P["s2"]), disc(cv, 59, 24, 1.8, 1.8, P["s2"])
    poly(cv, [(53, 25), (62, 25), (63, 36), (57, 41), (49, 38), (52, 34)], P["s2"]), poly(cv, [(53, 25), (58, 25), (56, 36), (50, 37), (52, 33)], P["s1"])
    for x in (49, 52, 55):
        cv.rect(x, 39 + (x > 50), x, 41 + (x > 50), P["c1"])
    cv.rect(56, 28, 60, 28, P["t3"])
    cv = under(cv, 26, 44, 25, 2.8, P["sh"])
    return rim(cv, P["o"], P["sh"])


def ramp():
    """Planks on sand: here one learns to fly, for a moment."""
    cv = Canvas(32, 32)
    P = PC
    for x in range(2, 30):
        t = 25 - int(17 * ((x - 2) / 27.0) ** 1.35)
        for y in range(t, 29):
            c = P["c2"] if y < t + 1 else P["t1"] if y < t + 5 else P["t2"] if y < t + 6 else P["t3"]
            if t + 1 <= y < t + 5 and x % 5 == 0:
                c = P["t2"]
            if y >= t + 6 and (x % 9 in (7, 8) or abs((x - 2) - (28 - y) * 1.6) < 1.2):
                c = P["t2"]
            cv.set(x, y, c)
    cv.rect(27, 7, 29, 28, P["t1"]), cv.rect(29, 7, 29, 28, P["t2"])
    cv.rect(28, 1, 28, 8, P["s1"])
    poly(cv, [(20, 1), (28, 1), (28, 6), (20, 6)], lambda x, y: P["c1"] if (x // 2 + y // 2) % 2 else P["o"])
    cv = under(cv, 17, 28.6, 15, 2, P["sh"])
    return rim(cv, P["o"], P["sh"])


def motorbike():
    """Broom's, more rust than orange."""
    cv = Canvas(32, 16)
    P = PC
    for x in (6, 25):
        disc(cv, x + .5, 10.5, 4.6, 4.6, P["t3"]), disc(cv, x + .5, 10.5, 2.8, 2.8, P["s1"]), disc(cv, x + .5, 10.5, 1.2, 1.2, P["t3"])
    line(cv, 25, 10, 21, 2, P["s2"], 2), line(cv, 6, 10, 14, 9, P["s2"], 2)
    poly(cv, [(10, 5), (15, 4), (21, 3), (22, 7), (17, 9), (12, 8)], P["y2"]), cv.rect(16, 4, 20, 4, P["y1"]), cv.rect(5, 4, 15, 5, P["t3"]), cv.rect(3, 4, 6, 4, P["y2"])
    cv.rect(13, 9, 18, 12, P["s2"]), cv.rect(14, 9, 15, 10, P["s1"]), cv.rect(19, 1, 22, 1, P["o"]), cv.rect(23, 5, 28, 5, P["y2"]), cv.rect(22, 3, 23, 4, P["c1"])
    cv = under(cv, 16, 14.6, 14, 1.4, P["sh"])
    return rim(cv, P["o"], P["sh"])


def sheep(graze=False):
    cv = Canvas(16, 16)
    P = PC
    for x in (4, 6, 10, 12):
        cv.rect(x, 11, x, 13, P["t3"])
    for cx, cy, r in ((5, 8, 3.4), (8, 6.6, 3.8), (11, 8, 3.4), (8, 9, 4)):
        disc(cv, cx, cy + .6, r, r - .4, P["c2"])
    for cx, cy, r in ((4.6, 7.4, 2.8), (7.6, 6, 3.2), (10.4, 7.2, 2.8)):
        disc(cv, cx, cy, r, r - .5, P["c1"])
    for x, y in ((6, 8), (9, 7), (11, 9), (4, 9), (8, 10)):
        cv.set(x, y, P["c2"])
    hx, hy = (12, 9) if graze else (12, 4)
    cv.rect(hx, hy, hx + 2, hy + 3, P["t3"]), cv.rect(hx, hy - 1, hx + 1, hy - 1, P["c1"]), cv.set(hx - 1, hy + 1, P["t2"])
    cv.set(hx + 1, hy + 1, P["c1"]), cv.set(hx + 2, hy + 3, P["t2"])
    if graze:
        cv.set(14, 13, P["g1"]), cv.set(12, 13, P["g1"])
    cv = under(cv, 8, 13.8, 6.4, 1.4, P["sh"])
    return rim(cv, P["o"], P["sh"])


def _rough_post(cv, x, y0=1, y1=14):
    P = PC
    cv.rect(x, y0, x + 3, y1, P["t1"]), cv.rect(x, y0 + 1, x, y1, P["c2"]), cv.rect(x + 3, y0 + 2, x + 3, y1, P["t3"]), cv.rect(x + 2, y0 + 5, x + 2, y0 + 8, P["t2"])
    cv.rect(x, y0, x + 2, y0, P["c2"]), cv.set(x + 3, y0, None), cv.set(x + 1, y0 + 9, P["t2"])


def fence_h():
    """A crooked post, two poles tied on with string."""
    cv = Canvas(16, 16)
    P = PC
    for y0, y1 in ((5, 5), (10, 10)):
        for x in range(16):
            y = y0 + (1 if 4 < x < 12 else 0)
            cv.set(x, y, P["c2"] if (x * 3) % 7 else P["t1"]), cv.set(x, y + 1, P["t2"])
            cv.set(x, y - 1, P["o"]), cv.set(x, y + 2, P["o"])
    f = Canvas(16, 16)
    _rough_post(f, 6)
    f.rect(6, 6, 9, 6, P["y1"]), f.rect(6, 11, 9, 11, P["y1"])
    f.outline(P["o"])
    cv.paste(f, 0, 0)
    return under(cv, 9, 14.6, 5, 1.3, P["sh"])


def fence_v():
    cv = Canvas(16, 16)
    P = PC
    cv.rect(6, 0, 9, 15, P["o"]), cv.rect(7, 0, 8, 15, P["t1"]), cv.rect(7, 0, 7, 15, P["c2"])
    f = Canvas(16, 16)
    _rough_post(f, 6, 4, 11)
    f.rect(6, 7, 9, 7, P["y1"]), f.outline(P["o"])
    cv.paste(f, 0, 0)
    return under(cv, 11, 13.6, 3, 1.3, P["sh"])


def fence_post():
    cv = Canvas(16, 16)
    _rough_post(cv, 6)
    cv.outline(PC["o"])
    return under(cv, 9, 14.4, 5, 1.4, PC["sh"])


def warnsign():
    """A yellow triangle: something heavy is at work."""
    cv = Canvas(16, 32)
    P = PC
    cv.rect(7, 14, 8, 29, P["s1"]), cv.rect(8, 14, 8, 29, P["s2"])
    poly(cv, [(8, 2), (15.4, 16), (.6, 16)], P["r2"]), poly(cv, [(8, 5), (13, 15), (3, 15)], P["y1"])
    cv.rect(7, 8, 8, 11, P["o"]), cv.rect(7, 13, 8, 13, P["o"])
    cv.rect(3, 19, 12, 23, P["c1"]), cv.rect(4, 21, 10, 21, P["t2"])
    cv = under(cv, 8.5, 29.4, 5, 1.5, P["sh"])
    return rim(cv, P["o"], P["sh"])


def showstump():
    """No tree grows old here: the shows are held on a flat round stone, flags about it."""
    cv = Canvas(48, 48)
    P = PC
    for x in range(2, 46):
        dx = (x + .5 - 24) / 21.6
        if abs(dx) < 1:
            for y in range(18, int(32 + 9 * math.sqrt(1 - dx * dx)) + 1):
                cv.set(x, y, P["s1"] if dx < -.8 else P["s2"] if (x * 5 + y // 5 * 3) % 13 else P["t3"])
    disc(cv, 24, 20, 21.6, 12.6, P["s2"]), disc(cv, 23.6, 19.4, 20.8, 11.8, P["c1"]), disc(cv, 24, 20, 20.2, 11.4, P["s1"])
    rnd = random.Random(6)
    for i in range(46):
        a, r = rnd.uniform(0, 6.28), math.sqrt(rnd.random())
        x, y = int(24 + 19 * r * math.cos(a)), int(20 + 10.4 * r * math.sin(a))
        cv.set(x, y, P["s2"] if i % 3 else P["c1"])
    for x, y, rx, ry in ((10, 15, 3, 1.8), (35, 25, 3.6, 2), (31, 12, 2, 1.2)):    # lichen
        disc(cv, x, y, rx, ry, P["g1"]), disc(cv, x, y, rx - 1.2, ry - .9, P["c2"])
    line(cv, 4, 23, 13, 25, P["s2"]), line(cv, 13, 25, 17, 30, P["s2"])
    for x in range(3, 45):
        dx = (x - 23.5) / 21.0
        y = int(26 + 9 * math.sqrt(max(0, 1 - dx * dx)))
        k, i = (x - 3) // 7, (x - 3) % 7
        for j in range([0, 2, 4, 6, 4, 2, 0][i]):
            cv.set(x, y + 1 + j, [P["r2"], P["y1"], P["b1"]][k % 3])
        cv.set(x, y, P["c1"])
    cv = under(cv, 25, 40, 22, 5, P["sh"])
    return rim(cv, P["o"], P["sh"])


def _field_gate(cv, x, y, n):
    """A gate of two poles and a brace, seen from in front, n px long."""
    P = PC
    line(cv, x + 1, y + 10, x + n - 2, y + 2, P["t2"], 2)
    for Y in (y, y + 9):
        cv.rect(x, Y, x + n - 1, Y, P["c2"]), cv.rect(x, Y + 1, x + n - 1, Y + 1, P["t1"]), cv.rect(x, Y + 2, x + n - 1, Y + 2, P["t2"])
    cv.rect(x + n // 2 - 2, y + 3, x + n // 2 + 1, y + 8, P["y1"]), cv.rect(x + n // 2 - 2, y + 8, x + n // 2 + 1, y + 8, P["y2"])


def gate_shut():
    """The gate across the road to the town (the road runs from left to right): seen along its edge, a yellow tag on it."""
    cv = Canvas(32, 48)
    P = PC
    for y in range(14, 42):                                 # the edge of the leaf, its bars foreshortened
        cv.rect(6, y, 8, y, P["t1"]), cv.set(6, y, P["c2"]), cv.set(8, y, P["t3"])
    for y in (18, 28, 38):
        cv.rect(5, y, 9, y + 1, P["c2"]), cv.rect(5, y + 2, 9, y + 2, P["t2"])
    cv.rect(5, 23, 10, 27, P["y1"]), cv.rect(5, 27, 10, 27, P["y2"]), cv.rect(7, 24, 8, 25, P["o"])
    _rough_post(cv, 5, 2, 15), _rough_post(cv, 5, 36, 46)
    cv = under(cv, 9, 46, 5, 1.4, P["sh"])
    return rim(cv, P["o"], P["sh"])


def gate_open():
    """Swung away along the hedge: the road is free."""
    cv = Canvas(32, 48)
    P = PC
    _field_gate(cv, 8, 3, 22), _rough_post(cv, 5, 1, 15), _rough_post(cv, 27, 3, 14)
    cv = under(cv, 17, 14.8, 14, 1.2, P["sh"])
    return rim(cv, P["o"], P["sh"])


# ---- group d: beside the shared camp -------------------------------------------------------------------------------------------------------------------
def noticeboard(K):
    """The tour's board: a little roof like two wing cases, a programme, a picture of a beetle."""
    cv = Canvas(16, 32)
    for x in (2, 12):                                       # two legs
        cv.rect(x, 10, x + 1, 29, K["w2"]), cv.rect(x, 10, x, 29, K["w1"])
    cv.rect(2, 9, 13, 23, K["w2"]), cv.rect(2, 23, 13, 23, K["w3"]), cv.rect(3, 10, 12, 22, K["w1"])
    cv.rect(3, 11, 7, 18, K["W"]), cv.rect(3, 18, 7, 18, K["c"])                       # the programme
    for y, n in ((13, 3), (15, 2), (17, 3)):
        cv.rect(4, y, 3 + n, y, K["w3"])
    cv.rect(9, 12, 12, 16, K["G1"]), cv.rect(10, 13, 11, 15, K["r2"]), cv.set(10, 13, K["o"]), cv.set(11, 13, K["o"])      # the beetle
    cv.rect(8, 18, 12, 21, K["y"]), cv.rect(9, 20, 11, 20, K["w2"]), cv.set(5, 21, K["g"]), cv.set(4, 20, K["g"])
    cv.set(5, 10, K["r2"]), cv.set(10, 11, K["r3"]), cv.set(10, 17, K["r3"])            # pins
    for i in range(6):                                      # the roof
        cv.rect(max(1, 7 - i * 2), 4 + i // 2 + i % 2, 7, 5 + i // 2 + i % 2, K["r2"])
        cv.rect(8, 4 + i // 2 + i % 2, min(14, 8 + i * 2), 5 + i // 2 + i % 2, K["r3"])
    cv.set(5, 5, K["r1"]), cv.set(6, 4, K["r1"]), cv.set(3, 6, K["r1"])
    cv = under(cv, 8.5, 29.6, 7, 1.5, K["sh"])
    return rim(cv, K["o"], K["sh"])


def doorflag(K):
    """A scrap of red paper on a stick: somebody is at home here."""
    cv = Canvas(16, 16)
    cv.rect(6, 3, 6, 13, K["w1"]), cv.rect(7, 4, 7, 13, K["w3"])
    poly(cv, [(8, 3), (14, 5.6), (8, 8.6)], K["r2"]), cv.rect(8, 3, 9, 3, K["r1"]), cv.set(8, 4, K["r1"]), cv.rect(8, 7, 9, 7, K["r3"])
    cv = under(cv, 7.5, 13.6, 3, 1, K["sh"])
    return rim(cv, K["o"], K["sh"])


def _c(f, **other):
    return lambda: recolour(f(), repaint(aw.PC, PC, **dict(dict(r1="c2", s="s1", b2="s2", y="y1"), **other)))


KD = dict(kit.KD, sh=(128, 124, 84))
OBJECTS = collections.OrderedDict([
    ("heather", _o(1, 1, "a", heather)), ("heather_pink", _o(1, 1, "a", lambda: heather("P", "p", 5))), ("heather_white", _o(1, 1, "a", lambda: heather("W", "P", 8))),
    ("gorse", _o(2, 2, "a", gorse, "##/##")), ("drygrass", _o(1, 1, "a", drygrass, None, "^")), ("cottongrass", _o(1, 1, "a", cottongrass)),
    ("bilberry", _o(1, 1, "a", bilberry)), ("juniper", _o(1, 2, "a", juniper, "./#", "^/.")),

    ("pinetrunk", _o(3, 4, "b", pinetrunk, ".../.../.#./.#.", "^^^/^^^/^.^/...")), ("pinewood", _o(2, 2, "b", pinewood, "##/##")),
    ("birch", _o(2, 4, "b", _b(aw.birch), "../../../##", "^^/^^/^^/..")), ("barestone", _o(1, 1, "b", barestone)), ("sandpatch", _o(2, 2, "b", sandpatch, "../..")),
    ("sandbank", _o(3, 2, "b", sandbank, "###/###")), ("cliff_l", _o(1, 2, "b", lambda: cliff(-1), "#/#")), ("cliff_m", _o(1, 2, "b", cliff, "#/#")),
    ("cliff_r", _o(1, 2, "b", lambda: cliff(1), "#/#")), ("burrow", _o(1, 1, "b", burrow)), ("burrow_stem", _o(1, 1, "b", lambda: burrow(True))), ("antpit", _o(1, 1, "b", antpit)),
    ("doorhole", _o(1, 1, "b", doorhole)),
    ("sandheap", _o(2, 2, "b", sandheap, "##/##")), ("standingstone", _o(2, 3, "b", standingstone, "../##/##", "^^/../..")),
    ("stone", _o(1, 1, "b", _b(aw.stone), "#")), ("rock", _o(2, 2, "b", _b(aw.rock), "##/##")), ("stump", _o(1, 1, "b", _b(aw.stump), "#")),

    ("hut", _o(4, 4, "c", hut, "..../####/####/####", "^^^^/..../..../....")), ("digger", _o(4, 3, "c", digger, "####/####/####")), ("ramp", _o(2, 2, "c", ramp, "##/##")),
    ("motorbike", _o(2, 1, "c", motorbike, "##")), ("sheep", _o(1, 1, "c", sheep, "#")), ("sheep_graze", _o(1, 1, "c", lambda: sheep(True), "#")),
    ("fence_h", _o(1, 1, "c", fence_h, "#")), ("fence_v", _o(1, 1, "c", fence_v, "#")), ("fence_post", _o(1, 1, "c", fence_post, "#")), ("warnsign", _o(1, 2, "c", warnsign, "./#", "^/.")),
    ("showstump", _o(3, 3, "c", showstump, "###/###/###")), ("bench", _o(2, 1, "c", _c(aw.bench), "##")), ("lamp", _o(1, 3, "c", _c(aw.lamp), "././#", "^/^/.")),
    ("gate_shut", _o(2, 3, "c", gate_shut, "#./#./#.")), ("gate_open", _o(2, 3, "c", gate_open, "##/../..")),
    ("noticeboard", _o(1, 2, "d", lambda: noticeboard(KD), "./#", "^/.")), ("doorflag", _o(1, 1, "d", lambda: doorflag(KD))),
] + kit.camp_objects(KD))

PERCH = dict(sandpatch=(16, 16), heather=(8, 6), gorse=(16, 14), barestone=(8, 7), pinetrunk=(24, 48), sandbank=(24, 17), drygrass=(8, 8), burrow=(8, 9), antpit=(8, 6))
MINI = dict(grass="g1", lawn="g1", path="paper", water="b2", sand="shade", cobble="rule", pinewood="g2", pinetrunk="g2", birch="g2", juniper="g2", heather="r1", heather_pink="r1",
            heather_white="white", gorse="y1", drygrass="y1", barestone="grey", rock="grey", stone="grey", standingstone="grey", sandpatch="shade", sandbank="y2", sandheap="y2", cliff_l="y2", cliff_m="y2", cliff_r="y2",
            hut="ink2", digger="y1", ramp="y2", showstump="grey", camp="r2", jar_table="r2")

# ---- backdrops -----------------------------------------------------------------------------------------------------------------------------
BACKDROPS = ["heather", "sand", "drygrass"]


def _b_heather():
    """Sprigs hung with bells."""
    cv = Canvas(128, 128)
    g = [(100, 116, 88), (80, 100, 84), (64, 84, 80), (52, 68, 76)]
    f = [(204, 160, 196), (172, 124, 172), (132, 96, 148)]
    cv.rect(0, 0, 127, 127, g[3])
    w = kit._Wrap(cv)
    from art_stream import disc_w
    for far, sprigs in ((1, ((14, 120, 6, 40, 0), (52, 60, 58, -20, 0), (90, 124, 84, 46, 0), (118, 64, 124, -14, 0), (34, 30, 30, -40, 0))),
                        (0, ((34, 126, 26, 62, 1), (72, 100, 80, 30, 1), (108, 128, 112, 78, 1), (8, 66, 14, 2, 1), (52, 34, 46, -26, 1), (98, 50, 104, -12, 1)))):
        for x0, y0, x1, y1, _k in sprigs:
            n = int(abs(y1 - y0))
            line(w, x0, y0, x1, y1, g[2] if far else g[1], 2)
            for i in range(0, n, 5):
                t = i / float(n)
                x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
                s = 1 if (i // 5) % 2 else -1
                if t < .42:                                 # little scale leaves
                    for q in (-1, 1):
                        aw._leaf_shape(cv, x, y, -1.57 + q * .9, 8, 1.8, (g[2], g[2], g[2], g[2]) if far else (g[0], g[0], g[1], g[2]), vein=False)
                else:                                       # bells
                    r = 3.6 - 1.6 * t
                    bx, by = x + s * (4.6 - 2 * t), y
                    line(w, x, y - 2, bx, by - 2, g[2] if far else g[1])
                    if far:
                        disc_w(w, bx, by, r, g[0] if i % 3 else f[2])
                    else:
                        disc_w(w, bx, by, r, f[1], r * 1.15), disc_w(w, bx - .7, by - .8, r * .6, f[0], r * .7), disc_w(w, bx, by + r, r * .5, f[2], 1)
    return cv


def _b_sand():
    """Ripples, grains, a few bright crumbs of quartz."""
    cv = Canvas(128, 128)
    s = [(224, 200, 156), (208, 180, 136), (192, 160, 120), (172, 140, 108)]
    t = 2 * math.pi / 128
    for y in range(128):
        for x in range(128):
            v = (y + 5 * math.sin(t * 2 * x + .7) + 2.4 * math.sin(t * 5 * x + t * y)) / 21.333
            f = v - math.floor(v)
            c = s[0] if f < .16 else s[1] if f < .66 else s[2] if f < .92 else s[3]
            if (x * 7 + y * 13) % 41 == 0:
                c = s[2] if c != s[2] else s[1]
            cv.p[y][x] = c
    w = kit._Wrap(cv)
    from art_stream import disc_w
    for x, y, r in ((22, 30, 3.4), (94, 18, 2.6), (64, 74, 3), (110, 92, 3.6), (30, 106, 2.4), (78, 118, 2.2)):
        disc_w(w, x + 1, y + 1.6, r, s[3], r * .7), disc_w(w, x, y, r, (176, 168, 164), r * .75), disc_w(w, x - .7, y - .7, r * .55, (212, 204, 192), r * .4)
    return cv


def _b_drygrass():
    """Straw against straw."""
    cv = Canvas(128, 128)
    c = [(220, 196, 140), (196, 168, 116), (164, 140, 100), (132, 116, 92), (104, 96, 84), (84, 80, 80)]
    g = [(156, 160, 104), (124, 136, 96)]
    cv.rect(0, 0, 127, 127, c[5])
    w = kit._Wrap(cv)
    rnd = random.Random(17)
    for layer, (n, hi, lo, wd) in enumerate(((26, c[4], c[4], 3), (18, c[3], c[4], 3), (11, c[1], c[2], 3), (5, g[0], g[1], 3))):
        for i in range(n):
            x0, y0 = i * 128.0 / n + rnd.uniform(-4, 4), rnd.uniform(0, 128)
            ln, lean = rnd.uniform(70, 118), rnd.uniform(-26, 26)
            for k in range(int(ln)):
                t = k / ln
                X, Y = int(x0 + lean * t * t), int(y0 - k)
                ww = max(1, int(round(wd * (1 - t) ** .6 + .4)))
                for q in range(ww):
                    w.set(X + q, Y, hi if q < (ww + 1) // 2 else lo)
            if layer == 2 and i % 3 == 0:                   # an ear
                for k in range(16):
                    X, Y = int(x0 + lean + (k - 8) * lean * .012), int(y0 - ln + 8 - k)
                    r = 2 if 2 < k < 12 else 1
                    for q in range(-r, r + 1):
                        w.set(X + q, Y, c[0] if (k + q) % 3 else c[1])
    return cv


def backdrop(name):
    return globals()["_b_" + name]()


SCENE = """
gggggggggggggggggggggggggggggggg
gggggggggggggggggggggggggggggggg
gggggggggggggggggggggggggggggggg
ggggggggggggggggggssssssssssssgg
gggllllllllggggggsccccccccccccss
ggllllllllllgggggsccccccccccccss
ggllllllllllggggssccccccccccccss
gglllllllllllgggsscccccccccccsss
ggggllllllllgggggsscccccccccssgg
gggggggppggggggggggssspppsssgggg
gggggggppgggggggggggggpppggggggg
ggggggpppgggggggggggggpppggggggg
ppppppppppppppppppppppppgggggggg
pppppppppppppppppppppppggggggggg
ggggggggggpppggggggggggggggggggg
gggggggggggpppgggggggggggaaagggg
gggggggggggpppggggggggggaaaaaagg
ggggggggggggpppgggggggggaaaaaaag
ggsssgggggggpppggggggggggaaaaagg
gssssssgggggppppggggggggggggaggg
gsssssssggggggpppppppppppggggggg
ggsssssggggggggppppppppppppppppp
gggssggggggggggggggggggpppppppp
gggggggggggggggggggggggggggggggg
"""
SCENE = "\n".join((r + "g" * 32)[:32] for r in SCENE.strip().split("\n"))
SCENE_OBJ = [("pinewood", x, 0) for x in range(0, 32, 2)] + [
    ("hut", 3, 3), ("sheep", 9, 5), ("sheep_graze", 10, 7), ("sheep", 5, 8), ("sheep_graze", 8, 4), ("fence_post", 1, 4), ("fence_v", 1, 5), ("fence_v", 1, 6), ("fence_post", 1, 7),
    ("fence_h", 9, 9), ("fence_h", 10, 9), ("fence_h", 11, 9), ("fence_post", 12, 9), ("pinetrunk", 13, 4), ("pinetrunk", 0, 8), ("birch", 14, 1),
    ("digger", 20, 4), ("sandheap", 26, 4), ("sandheap", 28, 5), ("cliff_l", 18, 2), ("cliff_r", 30, 2), ("sandbank", 2, 17), ("warnsign", 21, 8), ("ramp", 26, 7), ("motorbike", 28, 9),
    ("camp", 17, 9), ("jar_table", 26, 11), ("signpost", 14, 14), ("showstump", 18, 15), ("standingstone", 7, 15), ("gorse", 3, 14), ("gorse", 5, 16), ("gorse", 29, 13), ("gorse", 10, 20),
    ("sandpatch", 21, 18), ("sandpatch", 10, 10), ("barestone", 2, 21), ("barestone", 24, 14), ("barestone", 6, 20), ("antpit", 4, 20), ("antpit", 5, 18), ("burrow", 17, 19), ("burrow_stem", 9, 19),
    ("juniper", 13, 9), ("juniper", 30, 9), ("juniper", 0, 20), ("pinetrunk", 27, 18), ("cottongrass", 23, 16), ("cottongrass", 23, 17), ("cottongrass", 31, 17), ("bilberry", 2, 22), ("bilberry", 9, 22),
    ("rock", 0, 15), ("stone", 25, 20), ("bench", 9, 14)] + [("cliff_m", x, 2) for x in range(19, 30)] + \
    [("heather" + ("", "_pink", "", "_white", "")[(x * 3 + y) % 5], x, y) for x, y in
     ((5, 10), (4, 10), (5, 11), (3, 11), (4, 11), (12, 15 + 7), (11, 22), (13, 22), (14, 22), (13, 21), (15, 22), (16, 22), (12, 21), (14, 21), (17, 22), (18, 23), (19, 22), (20, 23),
      (1, 13 + 1), (2, 14), (1, 15), (16, 14), (17, 14), (16, 15), (21, 14), (22, 14), (22, 15), (21, 15), (8, 20), (8, 21), (16, 9), (15, 9), (16, 10), (15, 10), (15, 11), (30, 15), (30, 11), (31, 11), (31, 12))] + \
    [("drygrass", x, y) for x, y in ((24, 23), (25, 23), (26, 23), (25, 22), (5, 22), (6, 22), (7, 22), (6, 23), (7, 23), (10, 16), (10, 17), (9, 17), (10, 18), (11, 18), (28, 14), (27, 14), (28, 13))]
SCENE_PEOPLE = [("tansy", 0, 12, 14), ("sorrel", 0, 6, 9), ("moss", 0, 23, 10), ("fern", 4, 16, 17), ("reed", 0, 26, 10), ("tansy", 6, 20, 20), ("dot", 0, 8, 12)]

if __name__ == "__main__":
    sys.exit(kit.main(sys.modules[__name__]))
