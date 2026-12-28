#!/usr/bin/env python3
"""Wingcase: Thistlebridge, the town, code-drawn (DESIGN.md, "Art contract"). Mostly seen by night, so the windows are lit. The same offers
as art_wood.py, which also holds the shared parts: ground_tile, OBJECTS, BACKDROPS and backdrop, PERCH, JARS3, MINI, WALK.

Here every ground closes itself with a straight stone edge (streets lie lower than the pavement, water behind a rim); the grass
of the park keeps to its edging.

    python3 games/wingcase/tools/art_town.py [--preview FILE] [--check]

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
import art_heath  # noqa: E402  (the notice board)
import art_stream as stream  # noqa: E402

Canvas, _o, stamp, line, curve, poly, disc, mirror, under = aw.Canvas, aw._o, aw.stamp, aw.line, aw.curve, aw.poly, aw.disc, aw.mirror, aw.under
foliage, leaf_light, pick, leaf, rim, recolour, repaint = aw.foliage, aw.leaf_light, aw.pick, kit.leaf, kit.rim, kit.recolour, kit.repaint
JARS3 = kit.JARS3

# ---- the ground ------------------------------------------------------------------------------------------------------------------------
GR = dict(c1=(152, 168, 200), c2=(112, 128, 168), c3=(76, 88, 132),                                     # wet cobbles
          p1=(216, 212, 208), p2=(180, 176, 188), g1=(164, 204, 112), g2=(116, 172, 96), g3=(76, 128, 88),  # slabs, the park
          e1=(136, 100, 92), e2=(100, 72, 80), w1=(64, 116, 168), s1=(232, 212, 176))                     # beds, water, gravel
WATER_GLINT = [(208, 232, 248), (140, 188, 224), (96, 152, 200)]
GROUND_KINDS = ["cobble", "path", "grass", "lawn", "water", "sand"]


def _cobble(x, y, v):
    """Round stones after the rain; here and there a little water stands."""
    if v == 2:
        d = ((x + .5 - 8) / 6.4) ** 2 + ((y + .5 - 8) / 3.8) ** 2
        if d < 1:
            if y == 6 and 5 <= x < 10:
                return WATER_GLINT[(x // 2) % 3]
            if y == 9 and 8 <= x < 12:
                return WATER_GLINT[(x // 2 + 1) % 3]
            return GR["c3"] if d > .72 and y < 8 else GR["w1"]
    for i, (sx, sy, w) in enumerate(aw.COBBLES):
        X, Y = (x - sx) % 16, y - sy
        if 0 <= Y < 4 and X < w:
            if Y == 3 or (X in (0, w - 1) and Y == 0):
                return GR["c3"]
            if Y == 0:
                return GR["p2"] if v == 1 and i % 4 == 1 and X < w - 2 else GR["c1"] if X < w - 1 else GR["c2"]
            return GR["c1"] if v == 3 and i % 5 == 2 else GR["c2"]
    return GR["c3"]


def _path(x, y, v):
    """Big slabs, laid in bond."""
    r = y // 8
    X, Y = (x + r * 8) % 16, y % 8
    if Y == 7 or X == 15:
        return GR["p2"] if (x + y) % 5 else GR["c2"]
    if v == 1 and r == 0 and 2 < X < 9 and Y == 2 + (X > 5):    # a crack
        return GR["p2"]
    if v == 2 and r == 1 and (X, Y) in ((14, 5), (13, 6), (14, 6), (12, 6), (14, 4)):          # grass in a joint
        return GR["g3"] if Y == 6 else GR["g2"]
    if v == 3 and r == 1:
        return GR["p2"] if Y == 6 or X == 14 or (X, Y) in ((4, 3), (10, 5), (9, 2)) else GR["p1"]
    if Y == 0 and X < 4:
        return GR["s1"] if v == 3 else GR["p1"]
    return GR["p2"] if (X * 5 + Y * 3) % 29 == 4 else GR["p1"]


def _grass(v):
    cv = Canvas(16, 16)
    cv.rect(0, 0, 15, 15, GR["g2"])
    aw._tufts(cv, [[(3, 4, 3), (11, 11, 2)], [(2, 9, 4), (11, 3, 3), (12, 12, 2)], [(4, 11, 3), (12, 5, 4)], [(9, 11, 3), (13, 6, 2)]][v], GR["g3"], GR["g1"])
    if v == 3:                                              # daisies of the park
        for x, y in ((5, 5), (3, 11)):
            for a, b in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                cv.set(x + a, y + b, GR["p1"])
            cv.set(x, y, GR["s1"])
    return cv


def _lawn(x, y, v):
    """Raked earth between the flowers."""
    if y % 4 == 3 and (x + y // 4 * 5 + v * 3) % 11 < 8:
        return GR["e2"]
    if v == 1 and (x, y) in ((4, 5), (5, 4), (6, 5), (11, 12), (12, 11), (13, 12)):
        return GR["g2"]
    if v == 1 and (x, y) in ((5, 5), (5, 6), (12, 12), (12, 13)):
        return GR["g3"]
    if v == 2 and (x, y) in ((9, 5), (3, 13)):
        return GR["p2"]
    return GR["e1"]


GRAVEL = [[(2, 2, 0), (9, 4, 1), (5, 8, 2), (13, 10, 0), (3, 13, 1), (10, 14, 2)], [(4, 1, 1), (12, 3, 0), (8, 7, 0), (1, 9, 2), (13, 13, 1), (6, 12, 0)],
          [(1, 4, 0), (7, 2, 2), (12, 7, 1), (4, 10, 0), (9, 12, 1), (14, 14, 0)], [(3, 5, 1), (10, 1, 0), (14, 5, 2), (7, 10, 1), (2, 14, 0), (12, 12, 2)]]


def _sand(x, y, v):
    """Raked gravel: a few pebbles with a light and a shade."""
    for gx, gy, k in GRAVEL[v]:
        if y == gy and x in (gx, gx + 1):
            return GR["p1"] if k < 2 else GR["p2"]
        if y == gy + 1 and x in (gx + (k == 0), gx + 1):
            return GR["p2"] if k < 2 else GR["c2"]
    return GR["s1"]


def _water(x, y, v):
    for i, (gx, gy, n) in enumerate([[(2, 5, 4)], [(6, 3, 5), (1, 11, 3)], [(3, 9, 5)], [(9, 6, 4), (4, 13, 3)]][v]):
        if y == gy and gx <= x < gx + n:
            return WATER_GLINT[(i + v) % 3]
        if y == gy + 1 and gx + 1 <= x < gx + n + 2:
            return WATER_GLINT[(i + v + 1) % 3]
    return GR["w1"]


def _edge(x, y, same):
    """How far a pixel is from the nearest edge of its own ground (straight), and the side of that edge."""
    out = (99, "")
    for d, s in ((y, "n"), (15 - y, "s"), (x, "w"), (15 - x, "e")):
        if not same[s] and d < out[0]:
            out = (d, s)
    for v, h, o in (("n", "w", "nw"), ("n", "e", "ne"), ("s", "w", "sw"), ("s", "e", "se")):
        if same[v] and same[h] and not same[o]:
            a, b = y if v == "n" else 15 - y, x if h == "w" else 15 - x
            if max(a, b) < out[0]:
                out = (max(a, b), v if a >= b else h)
    return out


def ground_tile(kind, same=None, variant=0):
    S = dict(aw.SAME)
    S.update(same or {})
    v = variant % 4 if all(S.values()) else 0
    turf = _grass(v) if kind == "grass" else None
    fill = dict(cobble=_cobble, path=_path, lawn=_lawn, water=_water, sand=_sand, grass=lambda x, y, _v: turf.p[y][x])[kind]
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            c = fill(x, y, v)
            d, s = _edge(x, y, S)
            q = x if s in "ns" else y                       # along the edge
            if d > 8:
                pass
            elif kind == "cobble":                          # the kerb's shadow, a gutter of long stones
                if d == 0:
                    c = GR["c3"]
                elif d < 4 and s:
                    c = GR["c3"] if d == 3 or q % 8 == 7 else GR["c2"] if s == "n" and d == 1 else GR["c1"]
            elif kind == "path":                            # kerb stones
                if s == "s" and d < 2:
                    c = GR["c2"] if d == 1 else GR["c3"]
                elif d < 3 + 2 * (s == "s"):
                    c = GR["c2"] if q % 8 == 7 or d == 2 + 2 * (s == "s") else GR["p1"]
            elif kind in ("grass", "lawn"):                 # a low stone edging
                if d < 2:
                    c = GR["c2"] if d == 0 or q % 4 == 3 else GR["p1"] if s in "nw" else GR["p2"]
                elif d == 2:
                    c = GR["g3"] if kind == "grass" else GR["e2"]
            elif kind == "sand":
                if d == 0:
                    c = GR["p2"]
            elif kind == "water":                           # a rim of dressed stone; behind it the wall goes down
                if d < 3:
                    c = GR["c2"] if d == 0 or q % 8 == 7 else GR["p1"] if d == 1 else GR["p2"]
                elif s == "n" and d < 8:
                    c = GR["c3"] if d in (3, 7) or (q + (d > 5) * 4) % 8 == 7 else GR["c2"]
                elif d == 3:
                    c = GR["c3"]
            cv.p[y][x] = c
    return cv


# ---- group a: pots, roses, hedges, books --------------------------------------------------------------------------------------------------------
PA = dict(o=(36, 36, 60), g1=(168, 212, 112), g2=(108, 168, 88), g3=(68, 124, 84), g4=(40, 80, 76), W=(255, 252, 240), y=(255, 212, 88), r=(220, 64, 76), P=(255, 180, 196),
          p=(232, 104, 144), v=(120, 96, 176), t1=(236, 160, 112), t2=(196, 108, 80), t3=(132, 72, 72), sh=(92, 104, 144))
LEAF4 = [PA["g1"], PA["g2"], PA["g3"], PA["g4"]]


def _pot(cv, x0, x1, y0, y1):
    """A terracotta pot with its rim."""
    for y in range(y0 + 3, y1 + 1):
        t = (y - y0) / float(y1 - y0)
        a, b = x0 + 1 + int(t * 1.6), x1 - 1 - int(t * 1.6)
        for x in range(a, b + 1):
            f = (x - a) / float(b - a)
            cv.set(x, y, PA["t1"] if f < .25 else PA["t2"] if f < .75 else PA["t3"])
    cv.rect(x0, y0, x1, y0 + 2, PA["t2"]), cv.rect(x0, y0, x0 + 3, y0 + 2, PA["t1"]), cv.rect(x1 - 1, y0, x1, y0 + 2, PA["t3"]), cv.rect(x0 + 1, y0 + 3, x1 - 1, y0 + 3, PA["t3"])


def flowerpot():
    """Upside down on a stick's end, as gardeners leave them: an earwig's hotel."""
    cv = Canvas(16, 16)
    for y in range(3, 14):
        w = 3.4 + (y - 3) * .24
        for x in range(int(8 - w), int(math.ceil(8 + w))):
            f = (x + .5 - 8 + w) / (2 * w)
            cv.set(x, y, PA["t1"] if f < .28 else PA["t2"] if f < .74 else PA["t3"])
    cv.rect(2, 11, 13, 13, PA["t2"]), cv.rect(2, 11, 5, 13, PA["t1"]), cv.rect(12, 11, 13, 13, PA["t3"]), cv.rect(3, 10, 12, 10, PA["t3"])
    disc(cv, 8, 3.6, 3.4, 1.4, PA["t1"]), disc(cv, 8, 3.6, 1.2, .8, PA["o"])
    cv.rect(4, 7, 4, 8, PA["W"])
    cv = under(cv, 9, 13.4, 7, 1.8, PA["sh"])
    return rim(cv, PA["o"], PA["sh"])


def flowerpot_up():
    """Lifted: it lies on its side, straw and a damp ring where it stood."""
    cv = Canvas(16, 16)
    disc(cv, 6, 11.5, 5.4, 3, PA["t3"]), disc(cv, 6, 11.7, 4.2, 2.1, PA["o"])
    for x, y in ((4, 11), (7, 12), (5, 13), (8, 11)):
        cv.set(x, y, PA["t1"]), cv.set(x + 1, y, PA["y"])
    for x in range(7, 15):
        for y in range(1, 9):
            u = (x - 7) / 7.0
            if abs(y + .5 - 5) < 2.4 + 1.7 * (1 - u):
                cv.set(x, y, PA["t1"] if y < 3 else PA["t2"] if y < 7 else PA["t3"])
    disc(cv, 7.4, 5, 2, 4.2, PA["t1"]), disc(cv, 7.6, 5, 1.2, 3.2, PA["o"])
    return rim(cv, PA["o"], PA["sh"])


def rosepot():
    """A standard rose in a pot; the leafcutter has been at its leaves."""
    cv = Canvas(16, 32)
    line(cv, 8, 12, 8, 22, PA["g3"], 1)
    foliage(cv, [(5, 8, 4.6, 5), (11, 8, 4.6, 5), (8, 6, 5.6, 5), (8, 12, 6, 4.6)], LEAF4, (8, 9, 8, 9), amp=.45, glob=.5, dark=PA["g4"])
    for x, y in ((1, 9), (13, 12), (4, 14)):                # the neat round bites
        cv.set(x, y, None), cv.set(x + 1, y, None)
    cv.outline(PA["o"])
    for x, y in ((2, 4), (9, 2), (10, 10), (3, 11)):
        stamp(cv, x, y, [".pp.", "pPPr", "pPrr", ".rr."], PA)
    p = Canvas(16, 32)
    _pot(p, 2, 13, 20, 29)
    p.rect(4, 19, 11, 19, PA["g4"])
    p.outline(PA["o"])
    cv.paste(p, 0, 0)
    out = Canvas(16, 32)
    disc(out, 9, 29.4, 6.6, 1.8, PA["sh"])
    out.paste(cv, 0, 0)
    return out


def windowbox():
    """A long box on a low wall under somebody's window: geraniums, and lady's bedstraw between them."""
    cv = Canvas(32, 16)
    cv.rect(1, 9, 30, 14, PA["t2"]), cv.rect(1, 9, 30, 9, PA["t1"]), cv.rect(1, 13, 30, 14, PA["t3"])
    for x in range(1, 31):
        if x % 8 == 0:
            cv.rect(x, 10, x, 12, PA["t3"])
    for x in range(2, 30):
        h = 3 + (x * 5) % 3
        for y in range(9 - h, 10):
            cv.set(x, y, PA["g1"] if y < 9 - h + 1 else PA["g2"] if (x + y) % 3 else PA["g3"])
    for x, y in ((2, 3), (9, 2), (20, 2), (27, 3), (15, 4)):
        stamp(cv, x, y, [".r.", "rPr", ".rr"] if x % 2 else [".p.", "pPp", "pp."], PA)
    for x, y in ((6, 3), (13, 2), (18, 5), (25, 4)):
        cv.set(x, y, PA["y"]), cv.set(x + 1, y + 1, PA["y"]), cv.set(x, y + 2, PA["y"])
    for x, y in ((4, 10), (22, 10), (12, 10)):              # some of it hangs over
        cv.rect(x, y, x + 1, y + 1, PA["g2"]), cv.set(x, y + 2, PA["g3"])
    return rim(cv, PA["o"])


def _hedge(cv):
    """Clipped by the town's gardener with a string."""
    for y in range(4, 31):
        for x in range(16):
            if y < 11:                                      # its top
                nd = .55 + leaf_light(x, y, .5) - (y - 4) * .02
            else:
                nd = .05 - (y - 11) / 26.0 + leaf_light(x, y, .55)
            c = pick(nd, LEAF4, (.48, .02, -.42))
            if y == 11:
                c = PA["g3"]
            cv.set(x, y, c)
        cv.set(0, 3, PA["o"])
    cv.rect(0, 3, 15, 3, PA["o"]), cv.rect(0, 30, 15, 30, PA["g4"]), cv.rect(0, 31, 15, 31, PA["o"])
    return cv


def parkhedge_m():
    return _hedge(Canvas(16, 32))


def parkhedge():
    """The piece where vapourer moths live: a few pale young shoots, small white flowers."""
    cv = _hedge(Canvas(16, 32))
    for x, y in ((2, 7), (12, 6), (1, 20), (13, 22), (4, 26), (12, 28)):
        for a, b in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            cv.set(x + a, y + b, PA["W"])
        cv.set(x, y, PA["y"])
    return cv


def parkhedge_l():
    cv = _hedge(Canvas(16, 32))
    cv.rect(0, 0, 0, 31, None), cv.rect(1, 4, 1, 30, PA["o"]), cv.set(1, 3, None), cv.set(1, 31, None)
    for y in range(6, 28):
        if cv.get(2, y) == PA["g3"]:
            cv.set(2, y, PA["g2"])
    return cv


def _spines(cv, x0, y0, n, seed):
    rnd = random.Random(seed)
    x = x0
    for i in range(n):
        c = [PA["r"], PA["g3"], PA["v"], PA["y"], PA["W"], PA["g2"], PA["p"]][(i * 3 + seed) % 7]
        h = rnd.choice((5, 6, 6))
        cv.rect(x, y0 - h, x + 1, y0, c), cv.set(x + 1, y0 - h + 1, PA["o"] if i % 2 else PA["t1"])
        x += 2


def bookcrate():
    """Old books, one coin each."""
    cv = Canvas(16, 16)
    _spines(cv, 3, 8, 5, 2)
    cv.rect(1, 7, 14, 13, PA["t2"]), cv.rect(1, 7, 14, 7, PA["t1"]), cv.rect(1, 10, 14, 10, PA["t3"]), cv.rect(1, 8, 2, 13, PA["t1"]), cv.rect(13, 8, 14, 13, PA["t3"])
    cv.rect(5, 11, 10, 12, PA["W"])
    cv = under(cv, 9, 13.6, 7, 1.6, PA["sh"])
    return rim(cv, PA["o"], PA["sh"])


def bookcrate_up():
    """Lifted at one end: dust, and a page somebody has nibbled."""
    cv = Canvas(16, 16)
    cv.rect(1, 11, 9, 14, PA["sh"]), cv.rect(2, 12, 6, 14, PA["W"]), cv.set(6, 14, PA["sh"]), cv.set(5, 12, PA["sh"]), cv.rect(3, 13, 4, 13, PA["t1"])
    t = Canvas(16, 16)
    _spines(t, 6, 5, 4, 2)
    for x in range(4, 16):
        y0 = 4 + (15 - x) // 5
        for y in range(y0, y0 + 6):
            t.set(x, y, PA["t1"] if y == y0 or x < 5 else PA["t3"] if y == y0 + 3 or x > 14 else PA["t2"])
    t.outline(PA["o"])
    cv.paste(t, 0, 0)
    return cv


def bedflowers(k=0):
    """What the park puts into its beds."""
    cv = Canvas(16, 16)
    a, b, c = (("P", "p", "y"), ("W", "y", "y"), ("y", "t1", "r"))[k]
    for x, y in ((3, 12), (8, 13), (13, 12), (5, 8), (11, 8)):
        for q in (-2.5, -.6, -1.57):
            leaf(cv, x, y + 2, q, 4, 1.2, PA["g2"], PA["g3"])
    for x, y in ((2, 8), (8, 9), (12, 8), (5, 3), (10, 3)):
        stamp(cv, x - 1, y, [".ab.", "abcb", "bcab", ".bb."] if (x + y) % 2 else [".aa.", "abca", "aacb", ".bb."], dict(a=PA[a], b=PA[b], c=PA[c]))
    cv.outline(PA["g4"])
    return cv


def cat():
    """It belongs to nobody and lives everywhere."""
    cv = Canvas(16, 16)
    cv.rect(5, 7, 10, 13, PA["t3"]), cv.rect(4, 10, 11, 13, PA["t3"]), cv.rect(5, 2, 10, 7, PA["t3"]), cv.set(5, 1, PA["t3"]), cv.set(10, 1, PA["t3"])
    cv.rect(5, 2, 6, 7, PA["t2"]), cv.rect(5, 8, 6, 12, PA["t2"]), cv.rect(7, 9, 8, 13, PA["W"]), cv.rect(7, 6, 8, 6, PA["W"]), cv.set(6, 4, PA["y"]), cv.set(9, 4, PA["y"])
    cv.rect(12, 12, 13, 13, PA["t3"]), cv.rect(13, 9, 13, 12, PA["t3"]), cv.set(13, 8, PA["W"])
    cv = under(cv, 8.5, 13.6, 6, 1.5, PA["sh"])
    return rim(cv, PA["o"], PA["sh"])


# ---- group b: limes, bricks, stone, iron ----------------------------------------------------------------------------------------------------------
PB = dict(o=(32, 36, 60), g1=(160, 204, 104), g2=(96, 156, 88), g3=(60, 116, 88), g4=(36, 76, 80), k1=(196, 160, 132), k2=(144, 108, 100), k3=(108, 60, 76),
          b1=(212, 124, 96), b2=(172, 84, 80), b3=(108, 60, 76), s1=(212, 216, 224), s2=(144, 152, 176), s3=(92, 100, 132), sh=(76, 96, 116), y=(255, 208, 104))
CROWN = [PB["g1"], PB["g2"], PB["g3"], PB["g4"]]


def lime():
    """A town lime, clipped into a heart; round its foot, where the seeds fall, the firebugs meet."""
    cv = Canvas(48, 64)
    for y in range(34, 60):
        R = 5 + 4 * max(0.0, (y - 50) / 9.0) ** 2
        for x in range(int(24 - R), int(math.ceil(24 + R))):
            f = (x + .5 - 24 + R) / (2 * R)
            c = 0 if f < .24 else 1 if f < .7 else 2
            if math.sin((x - 24) * 1.4 + math.sin(y * .3)) > .75:
                c = min(2, c + 1)
            cv.set(x, y, [PB["k1"], PB["k2"], PB["k3"]][c])
    c = Canvas(48, 64)
    foliage(c, [(24, 7, 8, 6), (16, 12, 9, 7), (32, 12, 9, 7), (24, 16, 12, 8), (10, 20, 8, 8), (38, 20, 8, 8), (16, 25, 10, 8), (32, 25, 10, 8), (12, 31, 8, 6), (36, 31, 8, 6), (24, 32, 11, 7)],
            CROWN, (24, 20, 24, 21), amp=.5, glob=.62, dark=PB["g4"], lx=.12)
    for x, y in ((8, 16), (15, 9), (20, 20), (12, 27), (21, 30), (18, 14)):                      # pale wings of its seeds
        c.set(x, y, PB["y"]), c.set(x, y + 1, PB["g1"]), c.set(x + 1, y + 1, PB["y"])
    cv.paste(mirror(c), 0, 0)
    for x in range(19, 29):
        cv.rect(x, 38, x, 40 + x % 2, PB["k3"]) if cv.get(x, 40) else None
    base = Canvas(48, 64)                                   # a square of earth, an iron ring round it
    for y in range(52, 63):
        for x in range(8, 40):
            d = ((x + .5 - 24) / 15.6) ** 2 + ((y + .5 - 57.4) / 5.4) ** 2
            if d < 1:
                base.set(x, y, PB["s3"] if d > .82 else PB["k3"] if d > .7 or (x * 3 + y * 5) % 7 == 0 else PB["k2"])
    base.paste(cv, 0, 0)
    return rim(base, PB["o"])


def _brickrow(x, y):
    X = (x + (y // 4 % 2) * 4) % 8
    return PB["b3"] if y % 4 == 3 or X == 7 else PB["b1"] if y % 4 == 0 and X < 5 else PB["b2"]


def brickwall():
    """A quiet old wall. Nothing on it but time, and perhaps a red underwing."""
    cv = Canvas(32, 32)
    for y in range(3, 31):
        for x in range(1, 31):
            cv.set(x, y, _brickrow(x, y))
    for x, y in ((3, 8), (24, 24), (4, 24), (25, 8)):       # a few paler bricks, away from the middle
        cv.rect(x, y, x + 3, y + 2, PB["b1"])
    cv.rect(0, 1, 31, 3, PB["s2"]), cv.rect(0, 1, 31, 1, PB["s1"]), cv.rect(0, 4, 31, 4, PB["b3"]), cv.rect(15, 1, 15, 3, PB["s3"])
    for x, n in ((28, 9), (29, 14), (30, 11), (27, 5)):     # ivy comes over it
        for k in range(n):
            if (k + x) % 3:
                cv.set(x, 3 + k, PB["g2"] if (k + x) % 2 else PB["g3"])
    cv.rect(24, 0, 30, 2, PB["g3"]), cv.rect(25, 0, 28, 1, PB["g2"]), cv.set(26, 0, PB["g1"])
    cv.rect(1, 30, 30, 30, PB["s3"])
    return rim(cv, PB["o"])


def drain():
    """An iron grate in the gutter; it is warm down there."""
    cv = Canvas(16, 16)
    cv.rect(1, 3, 14, 13, PB["s2"]), cv.rect(1, 3, 14, 3, PB["s1"]), cv.rect(1, 13, 14, 13, PB["s3"])
    cv.rect(3, 5, 12, 11, PB["o"])
    for x in (4, 7, 10):
        cv.rect(x, 5, x, 11, PB["s3"]), cv.set(x, 5, PB["s2"])
    cv.rect(3, 8, 12, 8, PB["s3"])
    cv.outline(PB["o"])
    return cv


def bin_():
    """A dented bin; its lid does not shut any more, and somebody left a jam tart."""
    cv = Canvas(16, 16)
    for y in range(6, 15):
        for x in range(3, 13):
            c = PB["s1"] if x == 4 else PB["s2"] if x < 9 else PB["s3"]
            if x in (6, 9) and y > 7:
                c = PB["s3"]
            cv.set(x, y, c)
    cv.rect(2, 5, 13, 6, PB["s2"]), cv.rect(2, 5, 9, 5, PB["s1"])
    cv.rect(4, 4, 11, 4, PB["o"]), cv.rect(5, 3, 7, 4, PB["b1"]), cv.set(6, 3, PB["y"]), cv.rect(9, 3, 10, 4, PB["y"]), cv.set(10, 3, PB["g2"])
    line(cv, 11, 3, 15, 8, PB["s1"], 1), line(cv, 12, 3, 15, 7, PB["s2"], 1)
    cv = under(cv, 9, 14.4, 7, 1.5, PB["sh"])
    return rim(cv, PB["o"], PB["sh"])


def _b(f, **other):
    return lambda: recolour(f(), repaint(aw.PB, PB, **dict(dict(W="s1", c="y", k4="o"), **other)))


def _iron(cv, x0, x1, y0=2):
    """Railings: bars with little spear tips between two rails."""
    for x in range(x0, x1 + 1):
        cv.set(x, 5, PB["s3"]), cv.set(x, 12, PB["s3"]), cv.set(x, 6, PB["o"]), cv.set(x, 13, PB["o"])
        if x % 4 == 1:
            cv.rect(x, y0, x, 14, PB["o"]), cv.set(x, y0, PB["s2"]), cv.set(x, y0 + 5, PB["s2"]), cv.set(x, y0 + 7, PB["s3"])


def rail_h():
    cv = Canvas(16, 16)
    _iron(cv, 0, 15)
    return cv


def rail_v():
    cv = Canvas(16, 16)
    cv.rect(7, 0, 7, 15, PB["s3"]), cv.rect(8, 0, 8, 15, PB["o"])
    for y in (2, 6, 10, 14):
        cv.set(7, y, PB["s2"]), cv.rect(6, y + 1, 9, y + 1, PB["o"])
    return cv


def rail_post():
    cv = Canvas(16, 16)
    cv.rect(5, 4, 10, 14, PB["s2"]), cv.rect(5, 4, 6, 14, PB["s1"]), cv.rect(10, 4, 10, 14, PB["s3"]), cv.rect(4, 3, 11, 4, PB["s1"]), cv.rect(9, 3, 11, 4, PB["s2"]), cv.rect(4, 13, 11, 14, PB["s2"])
    disc(cv, 8, 1.6, 2, 1.6, PB["s2"]), cv.set(7, 1, PB["s1"])
    return rim(cv, PB["o"])


def parkgate():
    """Two stone pillars; its iron wings stand open."""
    cv = Canvas(48, 32)
    for x0 in (1,):
        cv.rect(x0, 9, x0 + 10, 29, PB["s2"]), cv.rect(x0, 9, x0 + 2, 29, PB["s1"]), cv.rect(x0 + 9, 9, x0 + 10, 29, PB["s3"])
        for y in (14, 19, 24):
            cv.rect(x0, y, x0 + 10, y, PB["s3"])
        cv.rect(x0 - 1, 7, x0 + 11, 9, PB["s1"]), cv.rect(x0 - 1, 9, x0 + 11, 9, PB["s3"]), cv.rect(x0 - 1, 28, x0 + 11, 30, PB["s2"])
        aw.hs.ellipse(cv, x0 + 5.5, 4, 3.6, 3.4, [PB["s1"], PB["s1"], PB["s2"], PB["s3"]])
    rim(cv, PB["o"])
    for i in range(4):                                      # a wing, seen almost from its edge
        x = 13 + i
        cv.rect(x, 6 + (3 - i), x, 30 + i // 2, PB["o"] if i % 2 == 0 else PB["s3"])
    cv.rect(13, 14, 16, 14, PB["o"]), cv.rect(13, 25, 16, 25, PB["o"]), cv.set(13, 8, PB["y"]), cv.set(15, 6, PB["y"])
    return mirror(cv)


# ---- group c: houses, lamps, the fountain ------------------------------------------------------------------------------------------------------------
PC = dict(o=(36, 30, 60), c1=(252, 240, 216), c2=(216, 196, 188), r1=(208, 104, 88), r2=(152, 68, 80), b1=(136, 164, 204), b2=(88, 112, 164), b3=(56, 68, 116),
          t1=(176, 116, 84), t2=(112, 72, 76), y=(255, 224, 120), y2=(244, 164, 76), g=(88, 144, 112), s=(176, 180, 196), sh=(76, 88, 132))


def _lit(cv, x, y, w, h, frame="t2", sill=True, lit=True):
    """A window: warm behind its panes."""
    P = PC
    cv.rect(x - 1, y - 1, x + w, y + h, P[frame])
    cv.rect(x, y, x + w - 1, y + h - 1, P["y"] if lit else P["b3"])
    if lit:
        cv.rect(x, y + h - 2, x + w - 1, y + h - 1, P["y2"]), cv.rect(x + 1, y + 1, x + 1, y + 2, P["c1"])
        cv.rect(x, y, x + w - 1, y, P["y2"])
    else:
        for i in range(min(w, h) - 3):
            cv.set(x + i + 1, y + h - 3 - i, P["b2"])
    cv.rect(x + w // 2, y, x + w // 2, y + h - 1, P[frame]), cv.rect(x, y + h // 2 - 1, x + w - 1, y + h // 2 - 1, P[frame])
    if sill:
        cv.rect(x - 2, y + h + 1, x + w + 1, y + h + 1, P["c1"])


def _bricks(x, y):
    X = (x + (y // 4 % 2) * 4) % 8
    return PC["r2"] if y % 4 == 3 or X == 7 else PC["r1"]


def _slates(x, y):
    X = (x + (y // 4 % 2) * 4) % 8
    return PC["b3"] if y % 4 == 3 or X == 7 else PC["b1"] if y % 4 == 0 and X < 4 else PC["b2"]


def _tiles(x, y):
    X = (x + (y // 4 % 2) * 4) % 8
    return PC["r2"] if y % 4 == 3 or X == 7 else PC["y2"] if y % 4 == 0 and X < 2 else PC["r1"]


def _door(cv, cx, y0, y1, hw, c):
    P = PC
    cv.rect(cx - hw - 1, y0, cx + hw, y1, P["t2"]), cv.rect(cx - hw, y0 + 1, cx + hw - 1, y0 + 4, P["y"]), cv.rect(cx - hw, y0 + 5, cx + hw - 1, y0 + 5, P["t2"])
    cv.rect(cx - hw, y0 + 6, cx + hw - 1, y1, P[c]), cv.rect(cx - hw + 2, y0 + 8, cx + hw - 3, y0 + 11, P["t2"]), cv.rect(cx - hw + 2, y0 + 14, cx + hw - 3, y1 - 1, P["t2"])
    cv.set(cx + hw - 2, y0 + 12, P["y"])


def _ground_line(cv, x0, x1, y):
    cv.rect(x0, y - 2, x1, y, PC["s"]), cv.rect(x0, y - 2, x1, y - 2, PC["c2"])
    for x in range(x0 + 7, x1, 8):
        cv.rect(x, y - 1, x, y, PC["b2"])


def townhouse_a():
    """Brick, with a stair for a gable: chimney sweeps loved it."""
    cv = Canvas(80, 96)
    P = PC
    for y in range(4, 93):
        hw = 32 if y >= 34 else 8 + (y - 4) // 6 * 6
        for x in range(40 - hw, 40):
            c = _bricks(x, y)
            if y < 34 and (y - 4) % 6 < 2 and x < 40 - hw + 7:
                c = P["c1"] if (y - 4) % 6 == 0 else P["c2"]
            cv.set(x, y, c)
    cv.rect(33, 3, 39, 5, P["c1"]), cv.rect(32, 5, 39, 5, P["c2"])
    for y in (34, 68):                                      # bands of stone
        cv.rect(7, y, 39, y + 1, P["c1"]), cv.rect(7, y + 2, 39, y + 2, P["r2"])
    disc(cv, 40, 17, 5.6, 5.6, P["c2"]), disc(cv, 40, 17, 4.2, 4.2, P["y"]), cv.rect(39, 13, 39, 21, P["t2"]), cv.rect(36, 16, 39, 16, P["t2"])
    for y in (40, 54):
        _lit(cv, 14, y, 8, 10), _lit(cv, 36, y, 8, 10)
        cv.rect(13, y - 2, 22, y - 2, P["c2"]), cv.rect(35, y - 2, 44, y - 2, P["c2"])
    _lit(cv, 28, 23, 5, 7)
    _lit(cv, 12, 75, 14, 11)
    cv.rect(11, 72, 26, 73, P["c2"])
    _ground_line(cv, 8, 39, 92)
    _door(cv, 40, 72, 92, 6, "g")
    mirror(cv)
    _door(cv, 40, 72, 92, 6, "g")
    cv.rect(33, 93, 46, 94, P["s"]), cv.rect(33, 93, 46, 93, P["c1"])
    cv.rect(59, 47, 62, 49, P["o"]), cv.set(59, 46, P["o"]), cv.set(61, 46, P["o"])                      # a cat in the window
    cv = under(cv, 41, 92, 35, 2.8, P["sh"])
    return rim(cv, P["o"], P["sh"])


def townhouse_b():
    """Plaster and shutters under a tall slate roof."""
    cv = Canvas(80, 96)
    P = PC
    cv.rect(16, 0, 23, 14, P["r1"]), cv.rect(22, 0, 23, 14, P["r2"]), cv.rect(15, 0, 24, 1, P["c2"]), cv.rect(16, 6, 23, 6, P["r2"]), cv.rect(16, 10, 23, 10, P["r2"])
    cv.rect(7, 36, 39, 92, P["c1"])
    for y in range(6, 38):
        hw = 27 + int(10 * ((y - 6) / 31.0) ** 2.2) + (y > 34)
        for x in range(40 - hw, 40):
            cv.set(x, y, _slates(x, y) if 8 < y < 35 else P["s"] if y <= 7 else P["b3"] if y in (8, 37) else P["c2"])
    for x0 in (15,):                                        # dormers
        cv.rect(x0 - 3, 17, x0 + 11, 33, P["c1"]), cv.rect(x0 + 10, 17, x0 + 11, 33, P["c2"]), poly(cv, [(x0 - 5, 17), (x0 + 4.5, 10), (x0 + 14, 17)], P["b3"]), cv.rect(x0 - 4, 17, x0 + 12, 17, P["o"])
        _lit(cv, x0, 20, 9, 11, "t2", False)
    for y in range(38, 92):                                 # corner stones
        cv.rect(7, y, 10 + (y // 6) % 2 * 2, y, P["c2"]) if y % 6 else cv.rect(7, y, 12, y, P["s"])
    cv.rect(7, 38, 39, 39, P["c2"])
    for y, lit in ((44, True), (62, True)):
        _lit(cv, 17, y, 8, 12, "t2", True, lit)
        for x in (12, 27):
            cv.rect(x, y - 1, x + 3, y + 12, P["g"]), cv.rect(x + 3, y - 1, x + 3, y + 12, P["b3"])
            for k in range(y + 1, y + 12, 2):
                cv.rect(x, k, x + 2, k, P["b3"])
    _lit(cv, 36, 44, 8, 15, "t2", False)                    # the balcony
    cv.rect(31, 59, 39, 60, P["s"]), cv.rect(31, 61, 39, 61, P["b2"]), cv.rect(31, 52, 39, 52, P["o"])
    for x in range(31, 40, 2):
        cv.rect(x, 52, x, 58, P["o"])
    cv.rect(7, 80, 39, 80, P["c2"])
    _ground_line(cv, 7, 39, 92)
    mirror(cv)
    cv.rect(17 + 38, 45, 17 + 45, 56, P["b3"]), cv.rect(58, 44, 58, 56, P["t2"]), cv.rect(55, 49, 62, 49, P["t2"]), cv.set(56, 53, P["b2"]), cv.set(57, 52, P["b2"])    # one sleeps already
    cv.rect(57, 0, 64, 5, P["r1"]), cv.rect(63, 0, 64, 5, P["r2"])
    _door(cv, 40, 70, 92, 6, "r1")
    cv.rect(33, 93, 46, 94, P["s"]), cv.rect(33, 93, 46, 93, P["c1"])
    cv = under(cv, 41, 92, 36, 2.8, P["sh"])
    return rim(cv, P["o"], P["sh"])


def _display(cv, x0, x1, y0, y1, seed):
    """A shop window full of books."""
    P = PC
    cv.rect(x0 - 1, y0 - 1, x1 + 1, y1 + 1, P["t2"]), cv.rect(x0, y0, x1, y1, P["y"])
    rnd = random.Random(seed)
    for base in ((y0 + y1) // 2, y1):
        x = x0 + 1
        i = 0
        while x < x1 - 1:
            h = rnd.choice((4, 5, 6))
            if i % 5 != 4:
                cv.rect(x, base - h, x + 1, base, [P["r1"], P["b2"], P["g"], P["r2"], P["t1"], P["b3"]][rnd.randrange(6)])
                cv.set(x, base - h + 1, P["c1"])
            else:                                           # one stands open
                cv.rect(x, base - 3, x + 1, base - 1, P["c1"])
            x += 2
            i += 1
        cv.rect(x0, base, x1, base, P["t2"]) if base != y1 else None


def bookshop():
    """Silverfish and Sons, second-hand."""
    cv = Canvas(80, 80)
    P = PC
    cv.rect(58, 0, 65, 14, P["r1"]), cv.rect(64, 0, 65, 14, P["r2"]), cv.rect(57, 0, 66, 1, P["c2"])
    cv.rect(6, 28, 73, 76, P["c1"])
    for y in range(6, 31):
        ins = max(0, 14 - y) // 2
        for x in range(2 + ins, 78 - ins):
            cv.set(x, y, _slates(x, y) if 7 < y < 29 else P["s"] if y < 8 else P["b3"])
    cv.rect(6, 31, 73, 33, P["c2"])
    for x in (13, 36, 59):
        _lit(cv, x, 34, 8, 8)
    cv.rect(4, 46, 75, 76, P["g"]), cv.rect(4, 46, 75, 46, P["c2"])                                       # the green shop front
    cv.rect(6, 47, 73, 54, P["b3"]), cv.rect(6, 54, 73, 54, P["o"])
    for x in range(12, 32, 2):                              # golden letters nobody can read from here
        cv.rect(x, 49 + (x // 2) % 2, x, 52, P["y"]), cv.rect(79 - x, 49 + (x // 2) % 2, 79 - x, 52, P["y"])
    poly(cv, [(40, 50), (34, 47), (34, 53), (40, 55)], P["c1"]), poly(cv, [(40, 50), (46, 47), (46, 53), (40, 55)], P["c2"]), cv.rect(40, 50, 40, 54, P["t2"])
    _display(cv, 9, 29, 58, 71, 4), _display(cv, 50, 70, 58, 71, 9)
    for x0 in (5, 31, 47, 73):
        cv.rect(x0, 56, x0 + 1, 76, P["b3"])
    _door(cv, 40, 56, 76, 6, "r2")
    cv.rect(36, 63, 43, 69, P["y"]), cv.rect(36, 69, 43, 69, P["y2"]), cv.rect(38, 65, 41, 67, P["c1"])
    _ground_line(cv, 5, 30, 77), _ground_line(cv, 49, 74, 77)
    cv.rect(33, 77, 46, 78, P["s"]), cv.rect(33, 77, 46, 77, P["c1"])
    cv = under(cv, 41, 77, 38, 2.4, P["sh"])
    return rim(cv, P["o"], P["sh"])


def _table(cv, x, y):
    """A round table with a candle, two chairs."""
    P = PC
    for s in (-1, 1):
        X = x + s * 11
        cv.rect(X - 2, y - 5, X + 1, y + 1, P["t1"]), cv.rect(X - 2, y - 5, X + 1, y - 5, P["y2"]), cv.rect(X - 2, y + 2, X - 2, y + 6, P["t2"]), cv.rect(X + 1, y + 2, X + 1, y + 6, P["t2"])
        cv.rect(X - 2, y - 2, X + 1, y - 2, P["t2"])
    cv.rect(x - 1, y + 2, x, y + 7, P["t2"]), cv.rect(x - 3, y + 7, x + 2, y + 7, P["t2"])
    disc(cv, x, y + 1.4, 7.6, 4, P["c2"]), disc(cv, x, y, 7.6, 4, P["c1"])
    cv.rect(x - 1, y - 4, x, y - 1, P["y2"]), cv.set(x - 1, y - 5, P["y"]), cv.set(x, y - 5, P["y"]), cv.rect(x + 3, y - 1, x + 4, y, P["b1"]), cv.rect(x - 5, y - 1, x - 4, y, P["r1"])


def cafe():
    """The cafe that never quite closes; Basil cooks at night."""
    cv = Canvas(80, 80)
    P = PC
    cv.rect(6, 16, 73, 60, P["r1"])
    for y in range(16, 60):
        for x in range(6, 74):
            cv.set(x, y, _bricks(x, y))
    cv.rect(3, 8, 76, 16, P["c1"]), cv.rect(3, 14, 76, 15, P["c2"]), cv.rect(3, 16, 76, 16, P["r2"]), cv.rect(5, 5, 74, 8, P["c2"]), cv.rect(5, 5, 74, 5, P["c1"])         # the cornice
    for x in range(6, 75, 8):
        cv.rect(x, 10, x + 3, 12, P["c2"])
    for x in (12, 60):
        _lit(cv, x, 20, 8, 9)
    disc(cv, 40, 17, 12, 11, P["o"]), disc(cv, 40, 17, 11, 10, P["b3"]), disc(cv, 40, 17, 9.4, 8.4, P["c1"])        # the sign: a steaming cup
    cv.rect(34, 17, 43, 21, P["r1"]), cv.rect(35, 22, 42, 22, P["r2"]), cv.rect(44, 18, 45, 20, P["r1"]), cv.rect(34, 17, 43, 17, P["t2"]), cv.rect(33, 24, 45, 24, P["b2"])
    for x in (36, 39, 42):
        cv.set(x, 15, P["b1"]), cv.set(x + 1, 14, P["b1"]), cv.set(x, 13, P["b1"]), cv.set(x + 1, 12, P["b1"])
    for x in range(3, 77):                                  # the awning
        st = (x // 4) % 2
        for y in range(32, 43 + (1 if x % 4 in (1, 2) else 0)):
            cv.set(x, y, (P["g"] if st else P["c1"]) if y < 41 else (P["b3"] if st else P["c2"]))
        cv.set(x, 32, P["c2"])
    for x0 in (9, 51):
        cv.rect(x0 - 1, 44, x0 + 20, 58, P["t2"]), cv.rect(x0, 45, x0 + 19, 57, P["y"]), cv.rect(x0, 55, x0 + 19, 57, P["y2"]), cv.rect(x0 + 9, 45, x0 + 10, 57, P["t2"])
        cv.rect(x0 + 2, 46, x0 + 2, 49, P["c1"]), cv.rect(x0 + 13, 46, x0 + 13, 49, P["c1"])
        for x in (x0 + 4, x0 + 15):                         # guests
            cv.rect(x - 1, 51, x + 1, 53, P["t1"]), cv.rect(x - 2, 54, x + 2, 57, P["b2"] if x < 20 or x > 60 else P["r2"])
    _door(cv, 40, 43, 61, 6, "g")
    _ground_line(cv, 6, 31, 61), _ground_line(cv, 48, 73, 61)
    cv.rect(33, 61, 46, 62, P["s"]), cv.rect(33, 61, 46, 61, P["c1"])
    sh = Canvas(80, 80)
    disc(sh, 41, 61, 38, 2, P["sh"]), disc(sh, 17, 76, 14, 2.4, P["sh"]), disc(sh, 64, 76, 14, 2.4, P["sh"])
    rim(cv, P["o"])
    t = Canvas(80, 80)
    _table(t, 16, 69), _table(t, 63, 69)
    t.outline(P["o"])
    cv.paste(t, 0, 0), sh.paste(cv, 0, 0)
    return sh


def vent():
    """The bakery's cellar grating: light, warmth, the smell of bread."""
    cv = Canvas(16, 16)
    P = PC
    cv.rect(1, 4, 14, 14, P["s"]), cv.rect(1, 4, 14, 4, P["c1"]), cv.rect(1, 14, 14, 14, P["b2"])
    cv.rect(3, 6, 12, 12, P["y2"]), cv.rect(4, 7, 11, 11, P["y"])
    for x in (3, 6, 9, 12):
        cv.rect(x, 6, x, 12, P["t2"])
    cv.rect(3, 9, 12, 9, P["t1"])
    cv.outline(P["o"])
    for x, y in ((4, 2), (5, 1), (4, 0), (10, 2), (11, 1), (10, 0)):
        cv.set(x, y, P["c1"])
    return cv


def lamp(lit=True):
    """The town's lamps: a lantern on a curled neck."""
    cv = Canvas(16, 48)
    P = PC
    cv.rect(7, 16, 8, 43, P["b3"]), cv.rect(7, 16, 7, 43, P["b1"]), cv.rect(6, 27, 9, 28, P["b2"]), cv.rect(6, 38, 9, 43, P["b3"]), cv.rect(6, 38, 6, 43, P["b1"]), cv.rect(5, 43, 10, 45, P["b3"]), cv.rect(5, 43, 6, 44, P["b1"])
    poly(cv, [(3, 6), (13, 6), (11, 15), (5, 15)], P["y"] if lit else P["b2"])
    if lit:
        cv.rect(6, 7, 9, 12, P["c1"]), cv.rect(7, 12, 8, 14, P["y2"])
    else:
        cv.rect(5, 7, 5, 11, P["b1"]), cv.set(6, 7, P["b1"]), cv.rect(7, 11, 8, 14, P["b3"])
    cv.rect(2, 5, 13, 5, P["b3"]), cv.rect(4, 3, 11, 4, P["b2"]), cv.rect(4, 3, 6, 3, P["b1"]), cv.rect(7, 1, 8, 2, P["b3"]), cv.rect(5, 15, 10, 16, P["b3"])
    cv = under(cv, 9, 45, 5, 1.8, P["sh"])
    return rim(cv, P["o"], P["sh"])


def fountain():
    """Two bowls; the water sings all night."""
    cv = Canvas(64, 64)
    P = PC
    for y in range(28, 63):
        for x in range(2, 33):
            dx = (x + .5 - 32) / 29.4
            if abs(dx) < 1 and 43 <= y <= 47 + 14 * math.sqrt(1 - dx * dx):
                cv.set(x, y, P["c2"] if dx < -.86 else P["s"] if (x + (y // 6) * 5) % 10 else P["b2"])
    disc(cv, 32, 43, 29.4, 14.4, P["b2"]), disc(cv, 32, 42.4, 29.4, 14.2, P["c1"]), disc(cv, 32, 43.4, 26, 11.8, P["b3"]), disc(cv, 32, 44.6, 25.4, 10.8, P["b2"])
    for rx, ry in ((20, 8.2), (13, 5)):                     # rings
        for a in range(200):
            x, y = 32 + rx * math.cos(a * .0314), 45 + ry * math.sin(a * .0314)
            if a % 40 < 24:
                cv.set(int(x), int(y), P["b1"])
    cv.rect(28, 24, 35, 45, P["s"]), cv.rect(28, 24, 29, 45, P["c1"]), cv.rect(26, 43, 37, 46, P["s"]), cv.rect(26, 43, 37, 43, P["c1"]), cv.rect(27, 30, 36, 31, P["c2"])
    disc(cv, 32, 22, 13, 5.6, P["b3"]), disc(cv, 32, 21, 13, 5, P["c1"]), disc(cv, 32, 21.4, 10.8, 3.6, P["b2"])
    cv.rect(30, 10, 33, 21, P["s"]), cv.rect(30, 10, 30, 21, P["c1"]), disc(cv, 32, 9, 3, 2.6, P["y2"]), cv.set(30, 8, P["y"]), cv.set(31, 7, P["y"])          # a brass beetle on top
    cv.rect(31, 7, 31, 11, P["t2"])
    for s, top, w, y1 in ((0, 3, 9, 19), (1, 20, 16, 43)):   # falling water
        for i in range(60):
            t = i / 59.0
            x = 32 - (3 if s == 0 else 11) - (w - (3 if s == 0 else 11)) * math.sin(t * 1.57)
            y = top + (y1 - top) * t * t - (3 * math.sin(t * 3.14) if s == 0 else 0)
            cv.set(int(x), int(y), P["c1"] if i % 5 < 3 else P["b1"]), cv.set(int(x) - 1, int(y), P["b1"])
    for y in range(24, 45):
        for x in (23, 26):
            cv.set(x, y, P["c1"] if (y + x) % 4 < 2 else P["b1"])
    for x, y in ((13, 45), (16, 46), (23, 46), (26, 47), (19, 45)):
        cv.set(x, y, P["c1"]), cv.set(x + 1, y, P["c1"])
    mirror(cv)
    cv = under(cv, 33, 58, 30, 5, P["sh"])
    return rim(cv, P["o"], P["sh"])


def showstump():
    """Here it is a round step of stone from the old fountain, with flags."""
    cv = Canvas(48, 48)
    P = PC
    for x in range(2, 46):
        dx = (x + .5 - 24) / 21.6
        if abs(dx) < 1:
            for y in range(18, int(32 + 9 * math.sqrt(1 - dx * dx)) + 1):
                cv.set(x, y, P["c2"] if dx < -.8 else P["s"] if (x + 2) % 9 and y % 7 != 5 else P["b2"])
    disc(cv, 24, 20, 21.6, 12.6, P["b2"]), disc(cv, 24, 19.4, 21, 11.9, P["c1"]), disc(cv, 24, 19.8, 19, 10.4, P["c2"]), disc(cv, 24, 20.2, 18.4, 9.8, P["c1"])
    for y in range(8, 31):                                  # a compass rose, let into the stone
        for x in range(5, 43):
            dx, dy = (x + .5 - 24), (y + .5 - 20) * 1.8
            d, a = math.hypot(dx, dy), math.atan2(dy, dx)
            k = abs(((a / 1.5708) % 1) - .5) * 2            # 1 at the four points
            if 13.6 < d < 14.7:
                cv.set(x, y, P["c2"])
            elif d < 12.6 * k ** 2.4 + 1.6:
                cv.set(x, y, P["s"] if ((a / 1.5708) % 1) < .5 else P["b1"])
    for x in range(3, 45):
        dx = (x - 23.5) / 21.0
        y = int(26 + 9 * math.sqrt(max(0, 1 - dx * dx)))
        k, i = (x - 3) // 7, (x - 3) % 7
        for j in range([0, 2, 4, 6, 4, 2, 0][i]):
            cv.set(x, y + 1 + j, [P["r1"], P["y"], P["b2"]][(k if k < 3 else 5 - k) % 3])
        cv.set(x, y, P["t2"])
    mirror(cv)
    cv = under(cv, 25, 40, 22, 5, P["sh"])
    return rim(cv, P["o"], P["sh"])


def tramstop():
    cv = Canvas(16, 32)
    P = PC
    cv.rect(7, 13, 8, 29, P["b2"]), cv.rect(7, 13, 7, 29, P["b1"]), cv.rect(6, 28, 9, 29, P["b3"])
    disc(cv, 8, 7.5, 7, 6.6, P["y2"]), disc(cv, 8, 7.5, 5.8, 5.4, P["c1"])
    cv.rect(4, 5, 11, 10, P["r1"]), cv.rect(5, 6, 6, 7, P["b1"]), cv.rect(9, 6, 10, 7, P["b1"]), cv.rect(4, 9, 11, 9, P["c1"]), cv.set(5, 11, P["o"]), cv.set(10, 11, P["o"]), cv.rect(7, 3, 8, 4, P["o"])
    cv.rect(3, 17, 12, 23, P["c1"]), cv.rect(3, 17, 12, 17, P["b2"]), cv.rect(4, 19, 10, 19, P["b2"]), cv.rect(4, 21, 8, 21, P["b2"])
    cv = under(cv, 8.5, 29.4, 5, 1.5, P["sh"])
    return rim(cv, P["o"], P["sh"])


def stall():
    """Tomorrow's apples under a striped roof."""
    cv = Canvas(48, 48)
    P = PC
    cv.rect(4, 16, 43, 30, P["o"]), cv.rect(6, 18, 41, 30, P["t2"])
    for x in (3, 43):
        cv.rect(x, 14, x + 1, 42, P["t1"])
    cv.rect(2, 29, 45, 31, P["t1"]), cv.rect(2, 29, 45, 29, P["y2"]), cv.rect(3, 32, 44, 42, P["t1"]), cv.rect(3, 32, 44, 32, P["t2"])
    for x in range(3, 45):
        if x % 8 == 7:
            cv.rect(x, 33, x, 42, P["t2"])
    for i, (a, b) in enumerate((("r1", "y2"), ("g", "y"), ("y", "c1"))):       # crates of fruit
        x0 = 5 + i * 13
        cv.rect(x0, 25, x0 + 11, 29, P["t1"]), cv.rect(x0, 25, x0 + 11, 25, P["c2"])
        for k in range(4):
            disc(cv, x0 + 2 + k * 2.7, 23.6 - (k % 2), 1.8, 1.8, P[a]), cv.set(int(x0 + 1 + k * 2.7), 22 - (k % 2), P[b])
    for x in range(1, 47):
        st = ((x - 1) // 6) % 2 if x < 24 else ((46 - x) // 6) % 2
        for y in range(3, 17 + (2 if (x if x < 24 else 47 - x) % 6 in (3, 4) else 1)):
            if y < 6 and (x < 4 or x > 43):
                continue
            cv.set(x, y, (P["r1"] if st else P["c1"]) if y < 14 else (P["r2"] if st else P["c2"]))
    cv.rect(4, 3, 43, 3, P["c2"]), cv.rect(23, 18, 24, 19, P["o"]), cv.rect(22, 19, 25, 23, P["y"]), cv.rect(23, 20, 23, 22, P["c1"])
    cv = under(cv, 25, 42.4, 22, 2.6, P["sh"])
    return rim(cv, P["o"], P["sh"])


def observatory():
    """Rue's: a white drum, a dome that opens, and nothing to see in it since the lamps burn all night."""
    cv = Canvas(80, 80)
    P = PC
    for x in range(10, 40):
        f = (x + .5 - 40) / 30.0
        base = 76 - int(4 * f * f)
        for y in range(40, base + 1):
            c = P["c1"] if f > -.86 else P["c2"]
            if y < 50 - int(3 * abs(f)):
                c = P["c2"]
            if y > base - 5:
                c = P["s"] if (x + (y > base - 2) * 4) % 8 != 7 and y != base - 2 else P["b2"]
            cv.set(x, y, c)
    for y in range(3, 47):
        for x in range(5, 40):
            dx, dy = (x + .5 - 40) / 34.0, (y + .5 - 40) / 36.0
            if dy > 0:
                ok = abs(dx) < 1 - dy * .2 and dy < .17
            else:
                ok = dx * dx + dy * dy < 1
            if ok:
                nd = -dx * .75 - dy * .75 - .12 + .3 * (dx > -.35)
                c = pick(nd, [P["c1"], P["s"], P["b1"], P["b2"]], (.86, .42, .02))
                a = math.asin(max(-1, min(1, dx / math.sqrt(max(.02, 1 - min(1, dy * dy))))))
                if abs(a * 4 - round(a * 4)) < .1 and dy < 0:                        # the ribs
                    c = {P["c1"]: P["s"], P["s"]: P["b1"], P["b1"]: P["b2"]}.get(c, P["b3"])
                if dy > 0:
                    c = P["b2"] if dy < .06 else P["b3"]
                cv.set(x, y, c)
    _lit(cv, 18, 56, 7, 9)
    mirror(cv)
    for y in range(6, 41):                                  # the slit, the telescope
        w = 6.4 if y > 9 else 4
        cv.rect(int(40 - w), y, int(39 + w), y, P["o"])
        cv.set(int(40 - w), y, P["b3"]), cv.set(int(39 + w), y, P["c1"])
    for x, y in ((37, 12), (43, 17), (36, 21), (41, 9)):
        cv.set(x, y, P["c1"])
    line(cv, 38, 38, 45, 14, P["t2"], 6), line(cv, 38, 38, 45, 14, P["y2"], 5), line(cv, 38, 37, 45, 13, P["y"], 2)
    line(cv, 44, 15, 46, 9, P["b3"], 7), line(cv, 44, 14, 46, 8, P["b1"], 3), cv.rect(45, 7, 51, 8, P["c1"]), cv.rect(37, 31, 43, 32, P["t2"])
    _door(cv, 40, 54, 76, 7, "b2")
    stamp(cv, 37, 62, ["..y..", "..y..", "yyyyy", ".yyy.", ".y.y."], P)
    cv.rect(32, 77, 47, 78, P["s"]), cv.rect(32, 77, 47, 77, P["c1"])
    cv = under(cv, 41, 74, 33, 3.6, P["sh"])
    return rim(cv, P["o"], P["sh"])


def lampworks():
    """Saffron's office: everything that can shine does."""
    cv = Canvas(64, 64)
    P = PC
    for y in range(4, 61):
        hw = 14 if y < 10 else 22 if y < 16 else 29
        cv.rect(32 - hw, y, 31, y, P["c1"])
    for y, hw in ((4, 14), (10, 22), (16, 29)):
        cv.rect(32 - hw - 1, y, 31, y + 1, P["y2"]), cv.rect(32 - hw - 1, y, 31, y, P["y"])
    for x in (5, 9, 19):
        cv.rect(x, 20, x + 1, 56, P["c2"])
    for a in range(-9, 1):                                  # the great lamp over the door, its rays
        q = a * .1745 * 2
        line(cv, 32 + 11 * math.sin(q), 20 - 11 * math.cos(q), 32 + 15 * math.sin(q), 20 - 15 * math.cos(q), P["y2"], 1) if abs(q) < 1.7 else None
    disc(cv, 32, 20, 9, 9, P["t2"]), disc(cv, 32, 20, 7.6, 7.6, P["y"]), disc(cv, 30.4, 18.4, 3.6, 3.6, P["c1"]), cv.rect(28, 28, 32, 31, P["s"]), cv.rect(28, 29, 32, 29, P["b2"])
    cv.rect(12, 26, 17, 48, P["t2"]), cv.rect(13, 27, 16, 47, P["y"]), cv.rect(13, 44, 16, 47, P["y2"]), cv.rect(13, 33, 16, 33, P["t2"]), cv.rect(13, 40, 16, 40, P["t2"]), cv.rect(13, 28, 13, 31, P["c1"])
    cv.rect(22, 34, 31, 60, P["t2"]), cv.rect(23, 35, 31, 60, P["y2"]), cv.rect(25, 37, 30, 46, P["y"]), cv.rect(25, 50, 30, 58, P["t1"]), cv.rect(31, 35, 31, 60, P["t2"]), cv.rect(29, 48, 29, 49, P["c1"])
    _ground_line(cv, 3, 21, 60)
    cv.rect(18, 60, 31, 61, P["s"]), cv.rect(18, 60, 31, 60, P["c1"])
    mirror(cv)
    cv = under(cv, 33, 60, 30, 2.6, P["sh"])
    return rim(cv, P["o"], P["sh"])


def roofstairs():
    """Iron stairs up to the gardens on the roofs; a pot on every third step."""
    cv = Canvas(32, 48)
    P = PC
    for i in range(11):
        y = 2 + i * 4
        cv.rect(4, y, 27, y + 1, P["s"]), cv.rect(4, y, 27, y, P["c1"]), cv.rect(4, y + 2, 27, y + 3, P["b3"])
        if i % 2:
            cv.rect(9, y + 2, 22, y + 2, P["b2"])
    for x in (2, 28):
        cv.rect(x - 1, 0, x + 2, 47, P["o"]), cv.rect(x, 0, x + 1, 46, P["b2"]), cv.rect(x, 0, x, 46, P["b1"])
        for y in range(2, 46, 8):
            cv.rect(x - 1, y, x + 2, y + 1, P["b3"])
    for x, y in ((5, 10), (22, 22), (5, 34)):
        cv.rect(x, y, x + 4, y + 4, P["r1"]), cv.rect(x + 3, y, x + 4, y + 4, P["r2"]), disc(cv, x + 2.5, y - 2, 3, 2.6, P["g"]), cv.set(x + 1, y - 3, P["y"]), cv.set(x + 3, y - 2, P["c1"])
        cv.rect(x, y + 5, x + 4, y + 5, P["o"])
    return cv


def roofs():
    """The edge of the map: roofs behind roofs, here and there somebody is still up."""
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            row = y // 16
            X, Y = (x + row * 16) % 32, y % 16
            red = X < 16
            u = X % 16
            c = (_tiles if red else _slates)(x, y)
            if Y == 0:
                c = PC["c2"]
            elif Y == 1:
                c = PC["r2"] if red else PC["b3"]
            elif Y == 15:
                c = PC["o"]
            elif u in (0, 15):
                c = PC["o"] if u == 0 else PC["r2"] if red else PC["b3"]
            if red and 5 <= u <= 10 and 5 <= Y <= 12:       # a dormer
                c = PC["o"] if u in (5, 10) or Y in (5, 12) else PC["y"] if row == 0 else PC["b3"]
            if not red and u in (10, 11, 12) and 0 <= Y < 6:
                c = PC["r1"] if u < 12 else PC["r2"]
            cv.set(x, y, c)
    return cv


def _c(f, **other):
    return lambda: recolour(f(), repaint(aw.PC, PC, **dict(dict(r1="c2", r2="r1", r3="r2", r4="r2"), **other)))


def _s(f):
    """The stream's bridges, in the town's colours."""
    return lambda: recolour(f(), repaint(stream.PC, PC, t3="o"))


KD = dict(kit.KD, sh=(76, 88, 132))
OBJECTS = collections.OrderedDict([
    ("rosepot", _o(1, 2, "a", rosepot, "./#", "^/.")), ("windowbox", _o(2, 1, "a", windowbox, "##")), ("flowerpot", _o(1, 1, "a", flowerpot, "#")), ("flowerpot_up", _o(1, 1, "a", flowerpot_up, "#")),
    ("bookcrate", _o(1, 1, "a", bookcrate, "#")), ("bookcrate_up", _o(1, 1, "a", bookcrate_up, "#")),
    ("parkhedge", _o(1, 2, "a", parkhedge, "#/#")), ("parkhedge_l", _o(1, 2, "a", parkhedge_l, "#/#")), ("parkhedge_m", _o(1, 2, "a", parkhedge_m, "#/#")),
    ("parkhedge_r", _o(1, 2, "a", lambda: aw.hs.flip_h(parkhedge_l()), "#/#")),
    ("bed_pink", _o(1, 1, "a", bedflowers)), ("bed_white", _o(1, 1, "a", lambda: bedflowers(1))), ("bed_gold", _o(1, 1, "a", lambda: bedflowers(2))), ("cat", _o(1, 1, "a", cat, "#")),

    ("lime", _o(3, 4, "b", lime, ".../.../.../.#.", "^^^/^^^/^^^/...")), ("tree_small", _o(2, 3, "b", _b(aw.tree_small), "../../##", "^^/^^/..")),
    ("brickwall", _o(2, 2, "b", brickwall, "##/##")), ("drain", _o(1, 1, "b", drain)), ("bin", _o(1, 1, "b", bin_, "#")),
    ("rail_h", _o(1, 1, "b", rail_h, "#")), ("rail_v", _o(1, 1, "b", rail_v, "#")), ("rail_post", _o(1, 1, "b", rail_post, "#")), ("parkgate", _o(3, 2, "b", parkgate, "#.#/#.#")),

    ("townhouse_a", _o(5, 6, "c", townhouse_a, "...../#####/#####/#####/#####/#####", "^^^^^/...../...../...../...../.....")),
    ("townhouse_b", _o(5, 6, "c", townhouse_b, "...../#####/#####/#####/#####/#####", "^^^^^/...../...../...../...../.....")),
    ("bookshop", _o(5, 5, "c", bookshop, "...../#####/#####/#####/#####", "^^^^^/...../...../...../.....")),
    ("cafe", _o(5, 5, "c", cafe, "...../#####/#####/#####/##.##", "^^^^^/...../...../...../.....")),
    ("observatory", _o(5, 5, "c", observatory, "...../#####/#####/#####/#####", "^^^^^/...../...../...../.....")),
    ("lampworks", _o(4, 4, "c", lampworks, "..../####/####/####", "^^^^/..../..../....")), ("roofs", _o(2, 2, "c", roofs, "##/##")),
    ("vent", _o(1, 1, "c", vent)), ("lamp", _o(1, 3, "c", lamp, "././#", "^/^/.")), ("lamp_out", _o(1, 3, "c", lambda: lamp(False), "././#", "^/^/.")),
    ("fountain", _o(4, 4, "c", fountain, "..../####/####/####", "^^^^/..../..../....")), ("showstump", _o(3, 3, "c", showstump, "###/###/###")),
    ("tramstop", _o(1, 2, "c", tramstop, "./#", "^/.")), ("stall", _o(3, 3, "c", stall, ".../###/###", "^^^/.../...")), ("roofstairs", _o(2, 3, "c", roofstairs)), ("bench", _o(2, 1, "c", _c(aw.bench), "##")),
    ("bridge_h", _o(1, 2, "c", _s(stream.bridge_h))), ("bridge_hl", _o(1, 2, "c", _s(lambda: stream.bridge_h(-1)))), ("bridge_hr", _o(1, 2, "c", _s(lambda: stream.bridge_h(1)))),
    ("bridge_v", _o(2, 1, "c", _s(stream.bridge_v))), ("bridge_vt", _o(2, 1, "c", _s(lambda: stream.bridge_v(-1)))), ("bridge_vb", _o(2, 1, "c", _s(lambda: stream.bridge_v(1)))),
    ("noticeboard", _o(1, 2, "d", lambda: art_heath.noticeboard(KD), "./#", "^/.")),
] + kit.camp_objects(KD))

WALK = {"bridge_h", "bridge_hl", "bridge_hr", "bridge_v", "bridge_vt", "bridge_vb"}
PERCH = dict(lime=(24, 52), rosepot=(8, 9), windowbox=(16, 6), bin=(8, 5), parkhedge=(8, 14), flowerpot=(8, 7), bookcrate=(8, 7), drain=(8, 8), vent=(8, 8), lamp=(8, 20), brickwall=(15, 17))
MINI = dict(grass="g1", lawn="y2", path="paper", water="b1", sand="shade", cobble="rule", lime="g2", tree_small="g2", parkhedge="g2", parkhedge_l="g2", parkhedge_m="g2", parkhedge_r="g2",
            bed_pink="r1", bed_white="white", bed_gold="y1", rosepot="r1", windowbox="r1", brickwall="r2", townhouse_a="ink2", townhouse_b="ink2", bookshop="ink2", cafe="ink2", observatory="b2",
            lampworks="y1", roofs="ink", lamp="y1", lamp_out="grey", fountain="b2", showstump="grey", stall="r1", roofstairs="grey", parkgate="grey", rail_h="grey", rail_v="grey", rail_post="grey",
            bridge_h="y2", bridge_hl="y2", bridge_hr="y2", bridge_v="y2", bridge_vt="y2", bridge_vb="y2", camp="r2", jar_table="r2")

# ---- backdrops -----------------------------------------------------------------------------------------------------------------------------
BACKDROPS = ["brick", "paving", "lampleaves"]


def _b_brick():
    """Old bricks by night, soft light from one side."""
    cv = Canvas(128, 128)
    b = [(156, 104, 100), (132, 84, 92), (112, 72, 88), (92, 60, 80)]
    m, d, moss = (104, 92, 112), (72, 56, 80), [(100, 124, 100), (80, 104, 92)]
    rnd = random.Random(31)
    tone = {(r, k): rnd.choice((0, 1, 1, 1, 2, 2)) for r in range(8) for k in range(4)}
    for y in range(128):
        for x in range(128):
            r = y // 16
            X = (x + (r % 2) * 16) % 128
            k, u, v = X // 32, X % 32, y % 16
            t = tone[(r, k)]
            if v >= 14 or u >= 30:
                c = m if v == 14 and u < 30 else d
            else:
                c = b[t + 0] if 1 <= u < 29 and 1 <= v < 13 else b[max(0, t - 1)] if v == 0 or u == 0 else b[min(3, t + 1)]
                if (x * 7 + y * 13) % 71 == 0 or (x * 5 - y * 11) % 89 == 0:
                    c = b[min(3, t + 1)]
            cv.p[y][x] = c
    w = kit._Wrap(cv)
    for x0, y0, n, seed in ((4, 46, 30, 1), (88, 94, 34, 2), (60, 14, 20, 3), (40, 110, 16, 4)):       # moss follows the joints
        for i in range(n):
            t_ = i / float(n - 1)
            h = 1.2 + 2.6 * math.sin(t_ * math.pi) + 1.3 * math.sin(i * 1.3 + seed) * math.sin(t_ * math.pi)
            for k in range(int(-h), int(h * .8) + 1):
                w.set(x0 + i, y0 + k, moss[0] if k <= -int(h) + 1 and (i + seed) % 3 else moss[1])
    return cv


def _b_paving():
    """Wet slabs that hold a little of the lamps."""
    cv = Canvas(128, 128)
    s = [(148, 156, 180), (124, 132, 164), (104, 112, 148), (72, 80, 120)]
    gold = [(212, 180, 128), (176, 152, 136)]
    t = 2 * math.pi / 128
    for y in range(128):
        for x in range(128):
            r = y // 32
            X = (x + (r % 2) * 32) % 128
            k, u, v = X // 64, X % 64, y % 32
            wet = math.sin(t * (2 * x + y) + r + k * 2) + math.sin(t * (3 * y - x) + 1.3)
            if v >= 30 or u >= 62:
                c = s[3]
            elif v == 0 or u == 0:
                c = s[0]
            elif v == 29 or u == 61:
                c = s[2]
            else:
                c = s[2] if wet > 1.05 else s[1]
                if (x * 7 + y * 11) % 67 == 0:
                    c = s[2] if c == s[1] else s[1]
            cv.p[y][x] = c
    w = kit._Wrap(cv)
    for cx, cy, rx in ((40, 14, 13), (100, 78, 14), (22, 78, 12), (78, 110, 13)):      # thin water, a lamp in it
        for j in range(-6, 7):
            for i in range(-rx, rx + 1):
                d = (i / float(rx)) ** 2 + (j / 6.0) ** 2 + .16 * math.sin(i * .6 + cx) * math.cos(j * .8)
                if d < 1:
                    q = abs(i + (j % 3 - 1)) / 4.2 + abs(j) / 5.5
                    w.set(cx + i, cy + j, gold[0] if q < .55 else gold[1] if q < 1 else s[2] if d < .8 else s[3] if j < 0 else s[0])
    return cv


def _b_lampleaves():
    """Lime leaves round a lamp: gold where the light comes through."""
    cv = Canvas(128, 128)
    n = [(44, 56, 88), (52, 72, 96), (60, 92, 100)]
    g = [(180, 192, 112), (136, 168, 104), (100, 140, 100), (72, 112, 100)]
    y_ = [(244, 220, 148), (216, 196, 124)]
    cv.rect(0, 0, 127, 127, n[0])
    w = kit._Wrap(cv)

    def heart(x, y, a, r, cols, vein):
        """A lime leaf: heart-shaped, toothed, its tip drawn out; a is the way the tip points."""
        ca, sa = math.cos(a), math.sin(a)
        if vein:
            line(w, x - ca * r * .62, y - sa * r * .62, x - ca * r * 1.35 + sa * 2, y - sa * r * 1.35 - ca * 2, cols[2], 1)
        for Y in range(int(y - r * 1.5), int(y + r * 1.5)):
            for X in range(int(x - r * 1.5), int(x + r * 1.5)):
                dx, dy = X + .5 - x, Y + .5 - y
                u, v = (dx * ca + dy * sa) / r, (-dx * sa + dy * ca) / r
                q = abs(v)
                if u < -.2:                                 # two round lobes behind the stalk
                    e = .84 * math.sqrt(max(0, 1 - ((u + .2) / .72) ** 2))
                    ok = q < e and (u > -.62 or q > (-.62 - u) * 3)
                elif u < 1.2:                               # narrowing to the tip
                    e = .84 * max(0, 1 - ((u + .2) / 1.4) ** 1.5) ** .9
                    ok = q < e
                else:
                    ok = False
                if not ok:
                    continue
                if vein and q > e - .09 and int((u + 2) * r / 2) % 2:                   # teeth
                    continue
                lit = v * ca < 0 if abs(ca) > .3 else v * sa > 0
                c = cols[1] if lit else cols[2]
                rib = (u + .62 - q * .75) * 3.4
                if vein and u > -.62 and q < .045:
                    c = cols[0]
                elif vein and rib > .5 and abs(rib - round(rib)) < .13 and q < e - .12:
                    c = cols[0] if lit else cols[1]
                elif q > e - .13:
                    c = cols[2] if lit else cols[3]
                w.set(X, Y, c)
    for x, y, a, r in ((20, 14, .6, 15), (84, 30, 2.4, 16), (50, 66, 1.2, 15), (112, 84, 2.8, 16), (24, 104, .2, 16), (76, 112, 1.9, 15)):
        heart(x, y, a, r, (n[1], n[1], n[1], n[1]), False)
    from art_stream import disc_w
    for x, y, r in ((62, 8, 6), (116, 50, 5), (8, 62, 5), (94, 104, 6)):               # far lamps, out of focus
        disc_w(w, x, y, r, y_[1]), disc_w(w, x - .5, y - .5, r - 2, y_[0])
    for x, y, a, r, k in ((32, 34, 1.1, 18, 0), (98, 14, 2.1, 17, 1), (72, 84, .7, 18, 1), (14, 88, 1.8, 16, 0), (112, 112, 1.3, 16, 0), (44, 118, 2.5, 15, 1), (76, 46, 1.9, 13, 0)):
        heart(x + 2, y + 3, a, r, (n[0],) * 4, False)
        heart(x, y, a, r, (g[0], g[0], g[1], g[2]) if k else (g[1], g[1], g[2], g[3]), True)
    return cv


def backdrop(name):
    return globals()["_b_" + name]()


SCENE = """
pppppppppppppppppppppppppppppppp
pppppppppppppppppppppppppppppppp
pppppppppppppppppppppppppppppppp
pppppppppppppppppppppppppppppppp
pppppppppppppppppppppppppppppppp
pppppppppppppppppppppppppppppppp
pppppppppppppppppppppppppppppppp
pppppppppppppppppppppppppppppppp
cccccccccccccccccccccccccccccccc
cccccccccccccccccccccccccccccccc
cccccccccccccccccccccccccccccccc
pppppppppppppppppcccpppppppppppp
gggggggsssggggggpcccpppppppppppp
gggggggsssggggggpcccpppppppppppp
ggllgggsssgggllgpcccpppppppppppp
ggllgssssssssllgpcccpppppppppppp
ggllgssssssssllgpcccpppppppppppp
gggggssssssssgggpcccpppppppppppp
gggggssssssssgggpcccpppppppppppp
gggggsssssssssssscccpppppppppppp
gggggggggggggggggcccpppppppppppp
aaaaaaaaaaaaaaaaacccaaaaaaaaaaaa
aaaaaaaaaaaaaaaaacccaaaaaaaaaaaa
aaaaaaaaaaaaaaaaacccaaaaaaaaaaaa
"""
SCENE_OBJ = [("roofs", x, 0) for x in range(0, 32, 2)] + [
    ("townhouse_a", 0, 1), ("bookshop", 5, 2), ("townhouse_b", 10, 1), ("cafe", 16, 2), ("lampworks", 22, 3), ("observatory", 27, 2),
    ("bookcrate", 5, 7), ("bookcrate", 9, 7), ("bookcrate_up", 8, 7), ("windowbox", 0, 7), ("flowerpot", 3, 7), ("rosepot", 15, 6), ("vent", 21, 7), ("bin", 26, 7), ("cat", 13, 7), ("tramstop", 21, 5),
    ("lamp", 4, 9), ("lamp", 14, 9), ("lamp_out", 24, 9), ("drain", 11, 8), ("drain", 22, 10),
    ("parkgate", 7, 11), ("fountain", 7, 14), ("lime", 0, 13), ("lime", 12, 16), ("bench", 5, 18), ("bench", 11, 15), ("tree_small", 4, 13), ("showstump", 21, 13), ("camp", 26, 12), ("jar_table", 26, 16), ("signpost", 25, 14),
    ("stall", 21, 17), ("brickwall", 30, 11), ("brickwall", 30, 13), ("brickwall", 30, 15), ("roofstairs", 30, 17), ("flowerpot", 29, 19), ("flowerpot_up", 28, 19), ("rosepot", 24, 18), ("rosepot", 29, 17), ("lamp", 15, 12), ("lamp", 20, 17),
    ("bridge_vt", 9, 21), ("bridge_v", 9, 22), ("bridge_vb", 9, 23), ("rail_post", 20, 20), ("rail_h", 21, 20), ("rail_h", 22, 20), ("rail_h", 23, 20), ("rail_post", 24, 20), ("rail_h", 25, 20), ("rail_h", 26, 20), ("rail_h", 27, 20),
    ("rail_post", 28, 20), ("cat", 26, 19), ("bin", 25, 19)] + \
    [("parkhedge_l", 0, 11), ("parkhedge_m", 1, 11), ("parkhedge", 2, 11), ("parkhedge_m", 3, 11), ("parkhedge", 4, 11), ("parkhedge_m", 5, 11), ("parkhedge_r", 6, 11), ("parkhedge_l", 10, 11), ("parkhedge", 11, 11),
     ("parkhedge_m", 12, 11), ("parkhedge", 13, 11), ("parkhedge_r", 14, 11)] + \
    [("bed_" + ("pink", "white", "gold")[(x + y) % 3], x, y) for x in (3, 13, 14) for y in (14, 15)]
SCENE_PEOPLE = [("tansy", 0, 8, 13), ("rusk", 0, 18, 7), ("teasel", 0, 24, 8), ("moss", 0, 16, 9), ("sorrel", 0, 28, 15), ("fern", 4, 19, 14), ("dot", 0, 10, 19), ("reed", 0, 6, 9), ("tansy", 5, 18, 21), ("clover", 0, 31, 8)]

if __name__ == "__main__":
    sys.exit(kit.main(sys.modules[__name__]))
