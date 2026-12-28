#!/usr/bin/env python3
"""Wingcase: the insects of the wood, the stream, the heath and the town, drawn by code (DESIGN.md "Art contract").

The second part of art_insects.py, with its drawing kit and its rules: seen from above, head up, light from the
top-left, a dark 1-px outline that is never black, three sizes that are three drawings.

  SPECIES2          habitat -> the ids that are finished; REARED2: those with stage pictures
  big(id, frame)    64x64: 0 rest, 1 a step, 2 the show pose
  mid(id, frame)    32x32: 0, 1 the two beats
  field(id, frame)  16x16: 0, 1 head up; 2, 3 head right (in art_insects.FIELD_PALETTE)
  stage(id, k)      32x32 for REARED2: 0 eggs, 1 larva or nymph, 2 pupa (mayfly, mantis: the last skin and the adult)
  PAL2              id -> key -> colour, 15 at most for big, mid and stages
  write_all(dir)    <id>.png (3 big; below: 2 mid, 3 stages) and field2.png (a row per species, in the order of SPECIES2)

    python3 games/wingcase/tools/art_insects2.py [--out DIR] [--preview FILE] [--scale 3] [--only ID,ID] [--habitat wood]

Above each species: the marks that make it recognisable and the page that describes them.

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
"""
import argparse
import math
import os
from collections import OrderedDict

import numpy as np
from PIL import Image, ImageDraw

import art_insects as kit
from art_insects import Art, FIELD_PALETTE, SHADE, colours, curve, ell, fuzz, hs, leaf, turn

GAME = kit.GAME
PAL2, FIELD2, LEGS2, DOTS2 = {}, {}, {}, {}


# ==== more of the kit =================================================================================================
def spread(s, w=64):
    """A butterfly's wings opened to s (1 = flat): the points drawn towards the body."""
    c = w / 2.0
    return lambda pts: [(c + (p[0] - c) * s, p[1]) + tuple(p[2:]) for p in pts]


def zoom(k, cy, w=64, dy=0.0):
    """The whole insect smaller (for a pose with wings or a thing beside it), about the line cy."""
    c = w / 2.0
    return lambda pts: [(c + (p[0] - c) * k, cy + dy + (p[1] - cy) * k) + tuple(p[2:]) for p in pts]


def glass(a, shape, at, deg, s=1.0, sx=None, ramp="s", edge="S", veins=(), lead=None, clip=None):
    """A pair of clear wings with veins; `lead`: the colour of the front edge (the outer side of the local points)."""
    ms = a.pair(turn(shape, at, deg, s, sx), ramp, bulge=0.3)
    for m in ms:
        if edge:
            a.rim(m, edge, 1.0, lambda x, y: True)
    for q in veins:
        a.line(turn(q, at, deg, s, sx), edge or "S", clip=ms[0] | ms[1])
    if lead:
        a.line(turn(lead[1], at, deg, s, sx), lead[0], clip=ms[0] | ms[1])
    return ms[0] | ms[1]


def seam(a, x, y0, y1, dark, light=None, ly0=0, ly1=0):
    """The line between two wing cases: dark on the left of the middle, a lit pixel on the right."""
    a.dots([(x - 1, y) for y in range(int(y0), int(y1))], dark, both=False)
    if light:
        a.dots([(x, y) for y in range(int(y0 + ly0), int(y1 - ly1))], light, both=False)


def only(a, m, keys):
    """The part of a mask whose pixels have one of these keys now."""
    r = np.zeros_like(m)
    for y, x in zip(*np.nonzero(m)):
        r[y, x] = a.p[y][x] is not None and a.p[y][x] in keys
    return r


#@@WOOD
# ==== the wood ========================================================================================================
# speckled wood, Pararge aegeria (tircis): brown wings with about a dozen cream spots; one black eyespot with a white
# pupil near the tip of the fore wing; a row of eyespots in a cream band along the hind wing; rounded, wavy hind wing.
# https://www.ukbutterflies.co.uk/species.php?species=aegeria
PAL2["speckled"] = dict(o=(42, 24, 32), k=(34, 26, 40), d=(76, 50, 44), D=(106, 72, 54), b=(138, 100, 68), c=(250, 230, 166),
                        C=(212, 176, 112), w=(255, 252, 238), g=(92, 72, 62), G=(156, 128, 98))


def big_speckled(f):
    a = Art()
    X = spread((0.72, 0.62, 1.0)[f])
    hind = X([(33, 31, 1), (46, 29), (55, 31.4), (60, 36), (59.4, 39.6), (60, 43), (57, 46), (56.6, 50), (52, 52), (49.6, 56), (45, 56),
              (41, 58.6), (36.6, 56), (34, 50, 1)])
    fore = X([(33, 24, 1), (41, 16), (50, 10.4), (57, 8), (61.4, 10.6), (61.4, 16), (59.6, 20), (60, 24.6), (58, 29), (57.4, 33.6),
              (47, 35.6), (33, 34, 1)])
    r, l = a.pair(hind, "bDd", bulge=0.22, cuts=(0.93, 0.42))
    m = r | l
    a.rim(m, "c", 1.0, lambda x, y: y > 36 and int(y + x) % 4 > 1)
    a.mark(X([(35, 29), (42, 31), (43, 42), (40, 50), (34, 50)]), "g", m)
    for q in ([(36, 34), (47, 38), (56, 41)], [(36, 36), (45, 43), (51, 49)], [(36, 38), (41, 46), (44, 54)]):
        a.line(X(q), "d", clip=m)
    a.mark(X(ell(46, 36.4, 2.6, 2.0)), "c", m)
    a.mark(X(ell(50.4, 34.2, 1.8, 1.6)), "C", m)
    for x, y, q in ((55.4, 36.2, 1.5), (55, 41.6, 2.0), (51.2, 47, 2.1), (45.4, 51.2, 2.0)):
        a.mark(X(ell(x, y, q + 1.5, q + 1.3)), "c", m)
        a.mark(X(ell(x, y, q, q)), "k", m)
        if q > 1.6:
            a.dots([(int(X([(x, 0)])[0][0]), int(y - 0.4))], "w")
    r, l = a.pair(fore, "bDd", bulge=0.22, cuts=(0.93, 0.42))
    m = r | l
    for q in ([(35, 26), (46, 22), (59, 21)], [(35, 28), (46, 28), (58, 29)], [(35, 30), (46, 32.4), (57, 33)], [(35, 25), (44, 18), (52, 12)]):
        a.line(X(q), "d", clip=m)
    a.rim(m, "k", 1.0, lambda x, y: x > 32 + 25 * (X([(33, 0)])[0][0] - 32))
    for x, y, rx, ry, c in ((41.6, 21.4, 1.6, 2.0, "c"), (45.4, 17.4, 1.5, 2.4, "c"), (49.6, 14.4, 1.3, 2.4, "c"), (46.4, 25.4, 1.9, 1.6, "c"),
                            (41.4, 28.8, 1.5, 1.3, "C"), (51.4, 21.6, 1.8, 1.6, "c"), (51.6, 27.6, 2.0, 1.5, "c"), (47, 31.4, 1.7, 1.2, "C"),
                            (56.4, 25, 1.4, 1.5, "c"), (55.2, 31, 1.5, 1.2, "C")):
        a.mark(X(ell(x, y, rx, ry)), c, m)
    a.mark(X(ell(56.4, 15.4, 3.6, 3.7)), "c", m)
    a.mark(X(ell(56.4, 15.4, 2.3, 2.5)), "k", m)
    a.dots([(int(X([(56.4, 0)])[0][0]), 14)], "w")
    dx = (0, 1, 2)[f]
    a.line([(33, 17), (36 + dx, 10), (41 + dx, 3)], "D", smooth=True)
    a.dots([(41 + dx, 3), (42 + dx, 2), (41 + dx, 2), (42 + dx, 3)], "k")
    a.dots([(42 + dx, 2)], "C")
    a.body([(32, 32), (34.4, 34), (34.4, 42), (33.6, 48), (32, 50)], "GDd")
    for y in (37, 40, 43, 46):
        a.line([(32, y), (34, y - 1)], "d")
    a.body([(32, 20), (34.8, 21.5), (35.6, 27), (34.6, 32), (32, 34)], "GgD", bulge=0.9, cuts=(0.95, 0.62))
    a.body([(32, 16), (34.6, 17), (34.6, 20), (32, 21)], "GD")
    a.dots([(34, 17), (34, 18)], "k")
    return a


def mid_speckled(f):
    a = Art(32)
    X = spread((1.0, 0.66)[f], 32)
    r, l = a.pair(X([(17, 16, 1), (24, 15), (29, 17.4), (30, 21), (28.4, 25), (25, 27.6), (21, 29.2), (18, 28), (17, 25, 1)]), "Dd", bulge=0.2, cuts=(0.4,))
    m = r | l
    a.mark(X([(16, 15), (20, 16), (20, 26), (16, 26)]), "g", m)
    a.mark(X([(27, 16.6), (29.6, 20), (27, 25), (22, 28.4), (19.4, 27), (23, 24.6), (25.6, 20.4), (25, 17)]), "c", m)
    for x, y in ((27, 19), (26, 23), (22, 26)):
        q = int(X([(x + 0.5, 0)])[0][0])
        a.dots([(q, y), (q, y + 1), (q - 1, y), (q - 1, y + 1)], "k")
        a.dots([(q - 1, y)], "w")
    r, l = a.pair(X([(17, 12.6, 1), (21, 8.4), (26, 5), (30, 5), (30.6, 8.6), (29.6, 12), (29, 17), (22, 18), (17, 17.4, 1)]), "Dd", bulge=0.2, cuts=(0.4,))
    m = r | l
    for x, y in ((20, 11), (22, 8), (23, 12), (20, 15), (25, 10), (26, 14), (23, 15), (28, 12)):
        q = int(X([(x + 0.5, 0)])[0][0])
        a.dots([(q, y)] + ([(q, y + 1)] if x % 2 == 0 else []), "c")
    a.mark(X(ell(27.4, 8, 2.5, 2.5)), "c", m)
    a.mark(X(ell(27.4, 8, 1.4, 1.5)), "k", m)
    a.dots([(int(X([(27, 0)])[0][0]), 7)], "w")
    a.line([(17, 9), (19, 5), (21, 1.4)], "D", smooth=False)
    a.dots([(21, 1), (20, 1)], "k")
    a.body([(16, 10.4), (17.6, 12), (17.6, 17), (17, 24), (16, 25)], "GD")
    a.body([(16, 8.6), (17.4, 9.4), (17.2, 11), (16, 11.4)], "g")
    return a


FIELD2["speckled"] = (["", ".....o..", ".ooo..o.", "oyyyno.o", "oykynnoo", "oyyynynn", "onnnnnnn", "onynnynn", ".onnynnn", "..onnnnn",
                       ".oyynnnn", ".oykynnn", ".onyynno", "..oykyo.", "...ooo..", ""],
                      ["", ".....o..", "..oo..o.", ".oyyno.o", ".oykyooo", ".oyyynnn", ".onnnnyn", "..onynnn", "..onnnnn", "...onnnn",
                       "..oyynnn", "..oykynn", "..onyyno", "...oyko.", "....oo..", ""])


# southern wood ant, Formica rufa, a worker: red thorax and sides of the head, a dark patch on the head and on the
# thorax, a brown-black gaster, one upright scale at the waist, elbowed antennae. The show pose, from the side: jaws
# wide, the gaster bent forward under the body, a jet of formic acid from its tip.
# https://en.wikipedia.org/wiki/Formica_rufa
PAL2["woodant"] = dict(o=(40, 18, 32), k=(52, 34, 46), K=(84, 60, 68), h=(134, 106, 106), H=(248, 150, 94), R=(208, 88, 52), r=(164, 56, 44),
                       d=(108, 36, 42), w=(250, 246, 226), s=(214, 232, 206), S=(158, 188, 170))


def ant_acid():
    """She stands up and shoots: seen from her right side, the gaster drawn forward under the body, the jet from its tip."""
    a = Art()
    def leg(q, c="R"):
        m = a.stroke(q) | a.stroke(q[:2], 0.8)
        a.ring(m)
        a.fill(m, c)
        a.fill(a.stroke(q[-2:]), "d")
    # the legs of the far side, darker
    leg([(24, 33), (36, 38), (38, 52), (42, 61)], "r")
    leg([(32, 22), (43, 26), (51, 24), (55, 26)], "r")
    leg([(19, 38), (12, 41), (12, 54), (15, 61)], "r")
    # the gaster, bent forward: from the waist down and round to the tip on the right
    m = a.part([(16, 43), (20, 41.6), (27, 41.6), (35, 41.4), (42, 41), (46.6, 41.4, 1), (43.6, 46), (37, 51.4), (28, 54.4), (20, 53), (15.6, 48.6)], "hKkk",
               bulge=1.0, cuts=(0.975, 0.76, 0.24))
    a.mark([(14, 41), (20, 41), (19, 45), (15, 47)], "d", m, both=False)
    for q in ([(23, 41), (24.4, 47), (22, 55)], [(29.4, 41), (31.4, 47), (30, 55)], [(35.6, 40), (37.6, 45), (37, 52)], [(41, 40), (42.6, 43.4), (42.4, 48)]):
        a.line(q, "o", clip=m, both=False)
    a.dots([(20, 45), (21, 44), (26, 44), (27, 44)], "h", both=False)
    a.dots([(45, 41), (45, 42)], "H", both=False)     # the ring of hairs round the opening
    # the waist with its upright scale, the thorax
    a.part([(18.6, 38), (21, 40), (20, 43), (17, 43), (16, 40)], "Rr", bulge=0.9, cuts=(0.6,))
    a.part([(17.6, 40), (13.4, 39.6), (11.6, 36.8), (13.6, 36), (17.4, 37.6)], "HRr", bulge=0.8)
    m = a.part([(33, 17), (36.4, 20), (36, 25), (32, 29.4), (28, 33), (24, 38), (20, 40), (17, 38), (18, 33), (21.4, 29), (23, 24), (27, 18.6)], "HRrd", bulge=1.0,
               cuts=(0.97, 0.62, 0.2))
    a.mark([(27, 18), (31, 17.4), (30, 22), (26, 25.4), (23.4, 26)], "k", m, both=False)
    a.line([(23, 28.4), (26, 30), (28, 33)], "d", clip=m, both=False)
    a.line([(30.6, 20), (31.4, 25), (34, 27)], "d", clip=m, both=False)
    # the near legs: the hind and the middle one stand, the front one feels ahead
    leg([(20, 37), (9, 31), (6, 47), (3, 60)])
    leg([(26, 32), (32, 43), (29, 54), (31, 62)])
    leg([(31, 27), (39, 33), (47, 31), (51, 33)])
    # the head: big, the jaws wide open, the elbowed feelers thrown back out of the way
    for q in ([(41, 7), (43, 2.6), (51, 2), (57, 4.6)], [(43, 9), (48, 5), (55, 7), (59, 11)]):
        a.line(q, "r", out="o", smooth=False, both=False)
        a.line(q[2:], "R", smooth=False, both=False)
    for q in ([(46.6, 10.4), (50.4, 10.4), (53.4, 14, 1), (50.4, 13.4), (46.6, 14)], [(43.6, 16), (46, 17), (48.6, 21, 1), (50.4, 18), (47, 14.4)]):
        a.part(q, "Rrd", bulge=0.9)
    m = a.part([(30.6, 12), (33, 6.6), (39, 4.8), (44.4, 7), (47.6, 11.6), (46.6, 16), (41, 18.6), (34.6, 18.8)], "HRrd", bulge=0.9, cuts=(0.95, 0.62, 0.2))
    a.mark([(33, 8.4), (38, 6), (42, 7.6), (39, 10.4), (34, 12.4)], "k", m, both=False)
    a.dots([(35, 8), (36, 8), (35, 9)], "K", both=False)
    a.part(ell(39.4, 12.6, 1.9, 1.5, 30), "k", out=None)
    a.dots([(39, 12)], "w", both=False)
    # the jet of formic acid, from the tip of the gaster
    for i, (x, y) in enumerate(((48, 40), (49, 40), (50, 39), (51, 39), (51, 40), (53, 38), (53, 39), (54, 37), (55, 39), (56, 36), (56, 38), (57, 40), (58, 35),
                                (58, 37), (59, 39), (60, 34), (60, 36), (60, 41), (61, 38), (62, 33), (62, 36))):
        a.dots([(x, y)] + ([(x, y + 1)] if i % 3 == 1 else []), "wsS"[i % 3] if i > 2 else "w", both=False)
    return a


def big_woodant(f):
    if f == 2:
        return ant_acid()
    a = Art()
    st = f == 1
    a.legs([[(36, 25), (46, 24), (53, 18), (57, 15)], [(37, 30), (49, 31), (55, 38), (59, 41)], [(36, 35), (47, 40), (52, 52), (56, 57)]],
           "R", f, 0.8, foot="d")
    ant = [(34.6, 9), (43, 4), (47, 4.4 + st), (52, 9 + st * 1.4)]
    a.line(ant, "r", out="o", smooth=False)
    a.line(ant[2:], "R", smooth=False)
    a.pair([(32.6, 7.4), (36.4, 6.4), (36.8, 3.8), (34.4, 1.4, 1), (34.6, 4), (33, 5)], "Rrd", bulge=0.9)
    m = a.body([(32, 39), (37, 40), (41.4, 45), (42, 51), (39, 57), (34.6, 61), (32, 61.8)], "hKkk", bulge=1.0, cuts=(0.975, 0.76, 0.24))
    a.mark([(32, 38), (36, 39.4), (35, 43), (32, 44)], "d", m)
    for y in (46, 50.6, 55):
        a.line([(32, y + 1), (37, y), (43, y - 2.2)], "o", clip=m)
    for x, y in ((25, 45), (24, 46), (24, 47)):
        a.dots([(x, y)], "h", both=False)
    a.body([(32, 35.6), (34.4, 36), (34.8, 38), (34, 39.6), (32, 40)], "HRr", bulge=0.8)         # the scale
    m = a.body([(32, 28.4), (35, 29), (35.8, 32), (34.6, 35.6), (32, 36.6)], "HRrd", bulge=1.1, cuts=(0.97, 0.62, 0.2))
    m = a.body([(32, 18), (35.6, 19), (38, 22.6), (37, 27), (34.6, 29.6), (32, 30.4)], "HRrd", bulge=1.1, cuts=(0.97, 0.62, 0.2))
    a.mark([(32, 20.4), (34.6, 21.4), (35, 24.6), (32, 27.4)], "k", m)
    a.dots([(30, 22), (31, 22)], "K", both=False)
    m = a.body([(32, 6), (36.4, 6.4), (40, 10), (40, 14), (37, 18), (32, 18.6)], "HRrd", bulge=0.9, cuts=(0.95, 0.62, 0.2))
    a.mark([(32, 9.6), (35.6, 10), (37, 13), (35, 17), (32, 17.6)], "k", m)
    a.dots([(29, 11), (30, 11), (29, 12)], "K", both=False)
    a.pair(ell(38.8, 10.6, 1.2, 1.9, -14), "k")
    a.dots([(24, 9), (38, 9)], "w", both=False)
    return a


def mid_woodant(f):
    a = Art(32)
    a.legs([[(18, 12), (23, 10), (25, 6), (27, 4)], [(18.4, 14.6), (24, 14.6), (27, 18), (29, 20)], [(18, 17), (23, 20), (26, 26), (28, 29)]], "r", f,
           out=None, amp=1)
    a.line([(17, 5), (21.6, 2), (24, 2.4 + f), (26, 5 + f)], "r", smooth=False)
    a.pair([(16.4, 3.6), (18.4, 3), (17.6, 0.8, 1), (16.4, 2)], "d")
    m = a.body([(16, 19.4), (19, 20), (21.2, 23), (21, 27), (18.4, 30), (16, 30.8)], "hKk", bulge=1.0, cuts=(0.96, 0.6))
    for y in (23, 26):
        a.line([(16, y + 0.6), (19, y), (22, y - 1.4)], "o", clip=m, smooth=False)
    a.dots([(15, 20), (16, 20)], "d", both=False)
    a.body([(16, 17.2), (17.4, 17.4), (17.4, 19), (16, 19.4)], "R")
    a.body([(16, 9.4), (18.2, 10), (19, 12), (18, 14.4), (17.6, 16.6), (16, 17.4)], "HRr", bulge=1.1, cuts=(0.95, 0.5))
    a.dots([(15, 11), (16, 11), (15, 12), (16, 12)], "k", both=False)
    a.body([(16, 2.6), (18.6, 3), (20, 5.4), (19, 8.6), (16, 9.4)], "HRr", bulge=0.9, cuts=(0.95, 0.5))
    a.dots([(15, 5), (16, 5), (15, 6), (16, 6), (15, 7), (16, 7), (14, 6), (17, 6)], "k", both=False)
    a.dots([(19, 5)], "k")
    return a


FIELD2["woodant"] = (["...n....", "..n.n.o.", "..n..nor", ".....orr", ".....ork", ".....orr", "......or", "......rk", "......rr", "......or",
                      "......or", ".....okk", "....okkk", "....okkk", ".....okk", "......oo"], None)
LEGS2["woodant"] = ("n", [(10, 7, 13, 6), (10, 8, 13, 9), (10, 9, 12, 12), (11, 7, 12, 7), (11, 8, 12, 8), (11, 10, 11, 11)])


# nut weevil, Curculio nucum, a female: a red-brown snout as long as the body, thin and bowed, the elbowed antennae in
# its middle; a heart-shaped body in fawn scales; thick thighs. The show pose: she drills her hole into a hazelnut.
# https://en.wikipedia.org/wiki/Curculio_nucum
PAL2["nutweevil"] = dict(o=(46, 26, 32), k=(56, 38, 44), d=(108, 68, 50), t=(152, 104, 64), T=(196, 148, 90), c=(234, 200, 140), H=(255, 236, 188),
                         R=(202, 92, 54), r=(146, 58, 44), w=(255, 252, 238), L=(178, 208, 98), l=(116, 160, 70), n=(66, 104, 58))


def big_nutweevil(f):
    a = Art()
    k = 1.0 if f < 2 else 0.80
    Q = zoom(k, 62)
    if f == 2:                                       # the nut in its husk, the hole and the crumbs
        a.part([(32, 3), (40, 3.4), (45.6, 7), (46.4, 12), (43, 17), (37, 20.4), (32, 21.6, 1), (27, 20.4), (21, 17), (17.6, 12), (18.4, 7), (24, 3.4)],
               "HcTt", bulge=0.8, cuts=(0.97, 0.72, 0.3))
        for q in ([(24, 5), (22, 11), (26, 17)], [(40, 5), (42, 11), (38, 17)]):
            a.line(q, "t", both=False)
        a.part([(32, 1.4), (40, 1.4), (46, 4), (49, 9, 1), (44.4, 8.4), (43, 11, 1), (38.4, 7.4), (35, 10, 1), (32, 6.6), (28, 10, 1), (25, 7.4),
                (21, 11, 1), (19.6, 8.4), (15, 9, 1), (18, 4), (24, 1.4)], "Lln", bulge=0.5, cuts=(0.8, 0.3))
        a.mark(ell(32, 16, 2.8, 2.0), "k")
        for x, y in ((27, 19), (37, 19), (25, 22), (39, 23), (28, 23)):
            a.dots([(x, y)], "H", both=False)
    a.legs([Q(q) for q in ([(37, 33), (47, 29), (52, 21), (54, 18)], [(41, 41), (52, 41), (57, 48), (59, 51)],
                           [(40, 49), (49, 52), (52, 57), (54.6, 60)])], "T", 1 if f == 1 else 0, 1.3, foot="r")
    sn = [(32, 27), (31.4, 20), (32.4, 13), (34.6, 6), (36, 2)] if f < 2 else [(32, 34), (32, 27), (32, 21), (32, 16)]
    if f == 1:
        sn = [(32, 27), (31.6, 20), (31.6, 13), (30.6, 6), (30, 2.8)]
    ex, ey = curve(sn, closed=False)[(len(sn) - 1) * 5] if f < 2 else (32, 27)
    d = 1.4 if f == 1 else 0
    for sg in (-1, 1):
        ant = [(ex, ey), (ex + sg * 7, ey - 3 + d), (ex + sg * 12, ey - 8 + d)] if f < 2 else [(ex, ey), (ex + sg * 8, ey + 1), (ex + sg * 15, ey - 3)]
        a.line(ant, "r", smooth=False, both=False, out="o")
        a.line([(ant[2][0] - sg * 1.4, ant[2][1] + 1.2), ant[2]], "R", r=0.8, smooth=False, both=False, out="o")
    a.line(sn, "r", r=0.9, smooth=True, both=False, out="o")
    a.line([(x - 0.7, y) for x, y in sn], "R", smooth=True, both=False)
    m = a.body(Q([(32, 36), (40, 36), (44.6, 39.6), (45, 45), (41.6, 52), (36.4, 58.6), (32, 62)]), "HcTt", bulge=0.95, cuts=(0.985, 0.66, 0.16))
    for q in ([(36, 37), (37.4, 46), (34, 58)], [(40, 37), (41.4, 45), (37.6, 54)]):
        a.line(Q(q), "t", clip=m)
    for x, y in ((35, 42), (36, 42), (39, 45), (40, 45), (39, 46), (34, 48), (35, 48), (38, 51), (43, 42), (43, 43), (34, 54), (35, 54), (38, 40)):
        a.dots([(int(p), int(q)) for p, q in Q([(x + 0.5, y + 0.5)])], "d")
    for x, y in ((37, 44), (36, 50), (41, 41), (41, 48), (34, 45)):
        a.dots([(int(p), int(q)) for p, q in Q([(x + 0.5, y + 0.5)])], "H")
    seam(a, 32, Q([(0, 40)])[0][1], Q([(0, 61)])[0][1], "d")
    a.body(Q([(32, 35.6), (34, 36), (32, 40.4, 1)]), "H", out="t")
    m = a.body(Q([(32, 28), (36, 28.4), (39, 32), (38.8, 35.6), (36, 37), (32, 37.4)]), "HcTt", bulge=1.0, cuts=(0.97, 0.6, 0.16))
    a.line(Q([(35, 29), (36, 36)]), "t", clip=m)
    m = a.body(Q([(32, 23), (34.6, 23.4), (36.2, 26), (35, 29), (32, 29.6)]), "cTt", bulge=1.0)
    a.pair(ell(*Q([(35.2, 25.8)])[0], 1.8, 1.9), "k")
    x, y = Q([(28, 25)])[0]
    a.dots([(int(x), int(y))], "w", both=False)
    return a


def mid_nutweevil(f):
    a = Art(32)
    a.legs([[(18.6, 17), (23, 14), (26, 10), (27, 8)], [(20.6, 21), (26, 21), (28, 24), (29, 26)], [(20, 25), (24, 26), (26, 29)]], "d", f, r=0.8, out=None,
           amp=1)
    sn = [(16, 13), (15.6, 9), (16.4, 5), (17.2 - f * 2.4, 2.2)]
    for sg in (-1, 1):
        a.line([(16, 7), (16 + sg * 4, 5.4), (16 + sg * 6.6, 2 + f)], "r", smooth=False, both=False)
    a.line(sn, "R", smooth=True, both=False, out="o")
    m = a.body([(16, 17.6), (20.4, 17.6), (22.6, 20), (22, 23.6), (19, 28), (16, 30.8)], "HcTt", cuts=(0.985, 0.6, 0.12))
    for q in ((18, 20), (20, 22), (18, 24), (19, 24), (17, 27), (21, 20)):
        a.dots([q], "d")
    a.dots([(19, 21), (18, 26)], "H")
    seam(a, 16, 20, 30, "d")
    a.body([(16, 13.4), (18.4, 13.6), (20, 16), (19, 18.2), (16, 18.6)], "HcTt", cuts=(0.97, 0.55, 0.1))
    a.body([(16, 11), (17.6, 11.4), (18, 13), (16, 14.2)], "Tt")
    a.dots([(18, 12)], "k")
    return a


FIELD2["nutweevil"] = (["........", ".......n", "...nn..n", ".....nnn", ".......n", ".......n", ".....okn", ".....ott", "....oooo", "...otttt",
                        "...ottnt", "...onttt", "....ottn", "....ottt", ".....ott", "......oo"], None)
LEGS2["nutweevil"] = ("n", [(12, 7, 13, 5), (13, 10, 14, 11), (12, 13, 13, 14)])
DOTS2["nutweevil"] = [(4, 9, "y"), (4, 10, "y"), (7, 10, "n"), (7, 12, "n"), (7, 13, "n"), (5, 7, "y")]


# wasp beetle, Clytus arietis: a slender black longhorn with yellow bands: the front and hind edge of the round neck
# shield, a short bar at each shoulder, a curved band that runs forward to the seam (the V), a straight one behind it
# and the tip; long thin red-brown legs, the front thighs dark; feelers short for a longhorn.
# https://en.wikipedia.org/wiki/Clytus_arietis
PAL2["waspbeetle"] = dict(o=(36, 22, 38), k=(48, 38, 52), K=(82, 70, 86), h=(126, 114, 126), Y=(255, 226, 96), y=(240, 182, 48), u=(184, 120, 44),
                          R=(222, 122, 60), r=(160, 74, 48), w=(255, 252, 232), s=(218, 214, 204), S=(170, 160, 160))


def big_waspbeetle(f):
    a = Art()
    k = 1.0 if f < 2 else 0.86
    Q = zoom(k, 4 if f < 2 else 2)
    a.legs([Q(q) for q in ([(37, 23), (46, 18), (50, 11), (53, 8)], [(38, 31), (50, 33), (55, 41), (58, 44)],
                           [(37, 34), (47, 43), (51, 55), (55, 59)])], "R", 1 if f == 1 else 0, 0.85, foot="r")
    for q in ([(39, 22), (43, 19.6)],):
        a.line(Q(q), "k", r=0.6) if f != 1 else None
    d = 1.6 if f == 1 else 0
    q = [(34.6, 9), (38, 5.4), (43, 4 + d), (49, 5 + d), (53, 9.4 + d), (54, 14 + d)] if f < 2 else [(34, 9), (38, 5), (44, 2.6), (50, 2.6), (55, 5)]
    a.line(q, "r", out="o", smooth=True, r=0)
    a.line(q[:4], "R", smooth=True)
    if f == 2:
        w = [(0, 0), (5, 4), (8, 14), (7, 25), (2, 31), (-4, 26), (-6, 12)]
        glass(a, w, (36, 27), 52, 0.92, veins=([(0, 0), (4, 12), (4, 26)], [(0, 0), (0, 14), (1, 28)], [(-1, 8), (-3, 22)]))
        m = a.body(Q([(32, 26), (36.6, 28), (37, 40), (35.6, 52), (32, 58)]), "hKkk", bulge=0.9, cuts=(0.97, 0.76, 0.3))
        for y in (34, 40, 46, 52):
            a.mark(Q([(24, y), (32, y + 0.8), (40, y), (40, y + 2.2), (32, y + 3), (24, y + 2.2)]), "y", m, smooth=False)
        case = [(-2.6, 0), (3, 0), (4.6, 4), (4.2, 16), (3.4, 27), (0, 31.6), (-2.6, 28)]
        at, deg, s = (36.4, 23), 98, 0.72
        T = lambda p: turn(p, at, deg, s)
        ms = a.pair(T(case), "hKkk", bulge=0.9, cuts=(0.985, 0.8, 0.3))
        m = ms[0] | ms[1]
        for p in ([(0, 4.4), (6, 4), (6, 7), (0, 7.4)], [(-4, 9), (0, 11), (2, 14.6), (6, 15.4), (6, 18), (0, 17.6), (-4, 12.4)],
                  [(-4, 21), (6, 20), (6, 23), (-4, 24)], [(-4, 29), (6, 28), (6, 34), (-4, 34)]):
            a.mark(T(p), "y", m, smooth=False)
    else:
        m = a.body([(32, 24), (38, 24.4), (39.6, 28), (39, 42), (38, 54), (35.4, 60.4), (32, 61.4)], "hKkk", bulge=0.95, cuts=(0.985, 0.78, 0.24))
        a.mark([(35.4, 27), (40, 26.6), (40, 29.6), (35.6, 29.4)], "Y", m, smooth=False)
        a.mark([(32.6, 33.6), (34.4, 36.4), (36.4, 39.4), (40, 40.2), (40, 43.4), (35.6, 42.4), (33.6, 39.4), (32.6, 36.8)], "Y", m, smooth=False)
        a.mark([(32.6, 48.4), (40, 46.8), (40, 50), (32.6, 51.4)], "Y", m, smooth=False)
        a.mark([(32, 57.8), (40, 55.6), (40, 63), (32, 63)], "Y", m, smooth=False)
        for y in range(24, 62):                      # the bands turn with the body: darker on the right edge
            xs = [x for x in range(32, 41) if m[y][x]]
            for x in xs[-2:]:
                if a.p[y][x] == "Y":
                    a.p[y][x] = "y" if x == xs[-2] else "u"
            if xs and a.p[y][xs[-3] if len(xs) > 2 else xs[0]] == "Y":
                a.p[y][xs[-3]] = "y"
        seam(a, 32, 28, 61, "o")
        a.body([(32, 23.4), (34, 24), (32, 27.6, 1)], "Y", out="o")
    m = a.body(Q([(32, 12), (36, 12.4), (38.6, 16), (38, 21), (35, 24.4), (32, 24.8)]), "hKkk", bulge=1.1, cuts=(0.97, 0.76, 0.24))
    y1, y2 = Q([(0, 13.6)])[0][1], Q([(0, 23)])[0][1]
    a.mark([(20, y1 - 3), (44, y1 - 3), (44, y1 + 0.8), (32, y1 - 0.4), (20, y1 + 0.8)], "Y", m, smooth=False)
    a.mark([(20, y2 - 1.2), (32, y2 + 0.2), (44, y2 - 1.2), (44, y2 + 4), (20, y2 + 4)], "y", m, smooth=False)
    a.body(Q([(32, 4), (34.6, 4.6), (36, 8), (35, 12), (32, 12.8)]), "Kkk", bulge=1.0)
    a.dots([(int(x), int(y)) for x, y in Q([(32.5, 6.5), (33.5, 6.5), (33.5, 10.5)])], "y")
    a.pair(ell(*Q([(35.4, 8.6)])[0], 1.2, 1.9), "k")
    a.dots([(int(Q([(28.6, 0)])[0][0]), int(Q([(0, 7.6)])[0][1]))], "w", both=False)
    return a


def mid_waspbeetle(f):
    a = Art(32)
    a.legs([[(18.4, 11), (23, 9), (26, 5)], [(19, 15), (25, 16), (28, 20)], [(18.6, 17), (23, 21), (26, 28)]], "r", f, out=None, amp=1)
    a.line([(17, 4), (20, 2 + f), (24, 2.4 + f), (27, 6 + f)], "r", smooth=False)
    m = a.body([(16, 11.6), (19, 11.6), (20.2, 14), (19.8, 24), (18.6, 29), (16, 30.8)], "hKk", bulge=0.9, cuts=(0.985, 0.5))
    a.dots([(18, 13), (19, 13), (18, 14), (19, 14), (16, 16), (17, 17), (16, 17), (17, 18), (18, 18), (18, 19), (19, 19), (16, 23), (17, 23), (18, 23),
            (16, 24), (17, 24), (18, 22), (19, 22), (19, 23), (16, 28), (17, 28), (18, 28), (16, 29), (17, 29), (16, 30)], "Y")
    a.dots([(19, 13), (19, 14), (19, 19), (19, 22), (19, 23), (18, 28), (17, 29)], "y", both=False)
    seam(a, 16, 14, 30, "o")
    m = a.body([(16, 6), (18.4, 6.4), (19.6, 8.6), (18.6, 11.4), (16, 12)], "hKk", bulge=1.1, cuts=(0.97, 0.5))
    a.dots([(15, 6), (16, 6), (14, 7), (17, 7), (13, 7), (18, 7), (15, 11), (16, 11), (14, 11), (17, 11)], "Y", both=False)
    a.body([(16, 2.2), (17.6, 2.8), (18, 5), (16, 6.4)], "Kk")
    a.dots([(15, 3), (16, 3)], "y", both=False)
    return a


FIELD2["waspbeetle"] = (["", "..nn..oo", "...nn.ok", ".....onk", ".....oyy", "....okkk", "....oyyy", ".....ooo", "....oykk", "....okky", "....oyyk",
                         "....okkk", "....oyyy", "....okkk", ".....oyy", "......oo"], None)
LEGS2["waspbeetle"] = ("n", [(12, 5, 13, 3), (12, 9, 14, 10), (12, 11, 13, 13), (13, 9, 13, 9)])

# common snakefly, Phaeostigma notatum, a female: a long thin neck (the first ring of the thorax) under a flat head that
# narrows behind like a snake's; black, the abdomen edged and barred with pale yellow; four clear wings with a net of
# dark veins and a dark mark near the tip; a needle-long egg-layer. The show pose: head up, jaws open, wings spread.
# https://www.naturespot.org.uk/species/phaeostigma-notata
PAL2["snakefly"] = dict(o=(34, 24, 38), k=(48, 36, 48), K=(84, 66, 74), h=(134, 112, 112), y=(244, 214, 128), u=(178, 136, 82), t=(150, 96, 62),
                        w=(252, 252, 238), s=(222, 232, 226), S=(146, 160, 158), n=(98, 70, 58))


def snake_wings(a, at1, d1, at2, d2, s):
    fw = [(0, 0), (3.4, 5), (5.4, 16), (5.4, 28), (2.6, 35), (-2.2, 33), (-4.4, 22), (-3.4, 8)]
    hw = [(0, 0), (3, 5), (4.6, 15), (4.4, 25), (1.4, 31), (-3, 28), (-4.6, 18), (-3, 6)]
    for sh, at, deg, k in ((hw, at2, d2, 0.92), (fw, at1, d1, 1.0)):
        k *= s
        vs = [[(0, 1), (1.6, 14), (2.4, 27)], [(0, 3), (-1.2, 14), (0, 30)]] + [[(4.8, y), (1.7, y + 1.4)] for y in range(6, 24, 3)] + \
            [[(1.8, y), (-1, y + 2)] for y in (12, 18, 24)] + [[(-1, y), (-5, y + 3)] for y in (9, 15, 21)]
        glass(a, sh, at, deg, k, veins=vs)
        m = a.mask(turn(sh, at, deg, k))
        a.line(turn([(4.6, 24), (4, 28.6)] if sh is fw else [(3.8, 21), (3, 25.4)], at, deg, k), "n", r=0.85, clip=m | m[:, ::-1], smooth=False)


def big_snakefly(f):
    a = Art()
    if f == 2:
        a.legs([[(33, 24), (41, 18), (45, 11), (47, 9)], [(35, 34), (43, 40), (46, 47), (48, 50)], [(34, 37), (39, 46), (40, 54), (43, 57)]], "t", 0,
               None)
    else:
        a.legs([[(33, 24), (43, 19), (49, 12), (52, 10)], [(35, 31), (47, 30), (53, 36), (56, 38)], [(35, 36), (46, 41), (51, 51), (54, 55)]], "t", f,
               None)
    a.line([(32, 50), (32, 62)], "n", r=0.8, both=False, out="o")                     # the egg-layer
    if f < 2:
        m = a.body([(32, 36), (35, 37), (35.6, 44), (34.4, 51), (32, 54)], "Kk")
        snake_wings(a, (35, 29), 13 + f * 4, (35, 33), 24 + f * 4, 0.86)
        m = a.body([(32, 36), (33.6, 37), (34, 44), (33.4, 50), (32, 52)], "Kkk")
    else:
        snake_wings(a, (35, 29), 103, (35, 34), 68, 0.74)
        m = a.body([(32, 34), (36, 35.4), (36.8, 42), (35, 50), (32, 54)], "hKkk", bulge=1.0, cuts=(0.97, 0.72, 0.25))
    for y in range(38, 52, 3):
        a.line([(32, y + 0.6), (34, y), (37, y - 0.6)], "y", clip=m, smooth=False)
    m = a.body([(32, 26.4), (35.4, 27), (37, 30), (36, 34), (34.6, 37), (32, 38)], "hKkk", bulge=1.1, cuts=(0.96, 0.66, 0.24))
    a.dots([(33, 29), (34, 30)], "u")
    a.dots([(32, 33), (32, 34), (31, 33), (31, 34)], "u", both=False)
    dy = -1 if f == 2 else 0
    a.line([(33, 5 + dy), (36, 2), (42, 1.4 + (f == 1)), (49, 3 + (f == 1)), (55, 7 + (f == 1))] if f < 2 else [(33, 5), (38, 2), (45, 1.6), (52, 4), (57, 9)], "t",
           out="o", smooth=False)
    m = a.body([(32, 14 + dy), (33.6, 14.4 + dy), (34, 18), (34.4, 24), (34, 27), (32, 27.6)], "hKkk", bulge=1.0, cuts=(0.96, 0.62, 0.2))    # the neck
    a.rim(m, "u", 1.0, lambda x, y: y > 18 and x > 33.4)
    if f == 2:
        a.pair([(32.4, 4), (35, 3.6), (35.6, 1.2), (33.4, 0.8, 1), (33.6, 2.4)], "t")
    m = a.body([(32, 3.4 + dy), (35, 3.8 + dy), (37, 7 + dy), (36.4, 10 + dy), (34.4, 13 + dy), (33.4, 15 + dy), (32, 15.4 + dy)], "hKkk", bulge=0.9,
               cuts=(0.95, 0.62, 0.2))
    a.dots([(31, y + dy) for y in range(8, 14)] + [(32, y + dy) for y in range(8, 14)], "t", both=False)
    a.pair(ell(36.4, 6.6 + dy, 1.3, 1.9, 10), "n")
    a.dots([(27, 5 + dy)], "w", both=False)
    return a


def mid_snakefly(f):
    a = Art(32)
    a.legs([[(17, 11), (21, 9), (24, 6)], [(18, 15), (24, 15), (27, 18)], [(18, 18), (22, 21), (24, 27)]], "t", 0, out=None)
    a.line([(16, 25), (16, 30)], "n", both=False)
    a.dots([(15, y) for y in range(25, 31)], "o", both=False)
    fw = [(0, 0), (2.4, 4), (3.2, 10), (1.6, 16), (-1.6, 15), (-2.6, 8)]
    for at, deg, k in (((17.6, 16), (30, 66)[f], 0.9), ((17.6, 14), (16, 100)[f], (0.95, 0.80)[f])):
        ms = a.pair(turn(fw, at, deg, k), "s")
        m = ms[0] | ms[1]
        for w in ms:
            a.rim(w, "S", 1.0, lambda x, y: x > 19 or f)
        for y in (5, 8, 11):
            a.line(turn([(2.6, y), (-2.4, y + 1.6)], at, deg, k), "S", clip=m, smooth=False)
        a.dots([(int(x), int(y)) for x, y in turn([(2.4, 11.4), (2.2, 12.6)], at, deg, k)], "n")
    m = a.body([(16, 16), (17.8, 17), (18, 21), (17, 25), (16, 26)], "Kk")
    a.dots([(x, y) for y in (19, 21, 23) for x in (15, 16)], "y", both=False)
    a.body([(16, 12.6), (18, 13), (18.6, 15), (17.6, 17.6), (16, 18)], "hKk", bulge=1.1, cuts=(0.95, 0.5))
    a.body([(16, 6.6), (17, 7), (17.2, 12), (16, 13)], "Kk")
    a.line([(17, 3), (19, 1 + f), (24, 1 + f), (28, 3 + f)], "t", smooth=False)
    a.body([(16, 1.8), (18, 2.4), (18.6, 4), (17.6, 6), (17, 7.6), (16, 8)], "hKk", cuts=(0.95, 0.5))
    a.dots([(18, 3)], "n")
    a.dots([(15, 5), (16, 5), (15, 6), (16, 6)], "t", both=False)
    return a


FIELD2["snakefly"] = (["......kk", ".....okk", ".....okk", "......kk", ".......k", ".......k", "......kk", ".....okk", "....osok", "...oksok",
                       "...osnky", "..osksok", "..onsoky", "..osso.k", "...oo..n", ".......n"],
                      ["......kk", ".....okk", ".....okk", "......kk", ".......k", ".......k", "oooo..kk", "osnsosok", ".osksskk", "..ooossk",
                       ".ossnsky", "osnssook", ".osso.ky", "..oo...k", ".......n", ".......n"])
LEGS2["snakefly"] = ("n", [(10, 5, 11, 4)])


# giant woodwasp, Urocerus gigas, a female: a long cylinder without a waist, black, with yellow first and last rings
# and a black belt between them; a yellow patch behind each eye; long yellow feelers and shins; amber wings; a horn at
# the tail, and under it the long straight egg-layer. The show pose: she takes off, all wings out.
# https://www.sawflies.org.uk/urocerus-gigas/ and https://en.wikipedia.org/wiki/Urocerus_gigas
PAL2["horntail"] = dict(o=(38, 22, 34), k=(48, 36, 46), K=(80, 66, 78), h=(124, 108, 118), Y=(255, 224, 96), y=(244, 180, 44), u=(196, 120, 40),
                        n=(124, 70, 46), w=(255, 252, 234), s=(236, 206, 146), S=(190, 142, 88))


def big_horntail(f):
    a = Art()
    k = 0.90 if f == 2 else 1.0
    Q = zoom(k, 1)
    a.legs([Q(q) for q in ([(37, 13), (46, 10), (50, 6), (52, 4)], [(38, 18), (49, 21), (54, 27), (57, 30)],
                           [(37, 24), (46, 33), (50, 43), (53, 47)])], "y", 1 if f == 1 else 0, None, foot="u")
    for q in ([(37, 13), (42, 11)], [(38, 18), (44, 19.6)], [(37, 24), (42, 29)]):
        a.line(Q(q), "k", r=0.6) if f != 1 else None
    d = f == 1
    q = [(34, 5), (38, 2.4), (45, 1.6 + d), (52, 4.4 + d), (57, 9 + d * 2)] if f < 2 else [(34, 5), (39, 2), (46, 1.6), (53, 1.6), (59, 4)]
    a.line(q, "y", out="o", smooth=True)
    a.line([(33, 55), (33, 62.6)] if f < 2 else [(33, 50), (33, 60)], "n", both=False, out="o")
    def abdomen():
        m = a.body(Q([(32, 25), (37, 26), (38.6, 32), (39, 42), (38, 50), (35.4, 54.4), (33.4, 56), (32.8, 60, 1), (32, 60.4)]), "Yyyu", bulge=0.95,
                   cuts=(0.86, 0.6, 0.2))
        t = Art()
        t.shade(m, "hKkk", 0.95, cuts=(0.97, 0.74, 0.24))
        y0, y1 = Q([(0, 32.6)])[0][1], Q([(0, 46.4)])[0][1]
        for y, x in zip(*np.nonzero(m)):
            if y0 <= y + 0.6 * abs(x - 31.5) / 6 < y1:
                a.p[y][x] = t.p[y][x]
        for y in (29.4, 33, 37.4, 42, 46.4, 50):
            y = Q([(0, y)])[0][1]
            a.line([(32, y + 0.8), (36, y + 0.2), (41, y - 1)], "o" if y0 < y < y1 else "u", clip=m)
        return m
    fw = [(0, 0), (4, 4), (7.4, 16), (8, 28), (5, 36.6), (0.6, 36), (-3.4, 26), (-4, 10)]
    hw = [(0, 0), (4, 4), (6, 14), (4, 24), (0, 27), (-3, 18), (-3, 6)]
    vf = ([(0, 0), (3.4, 14), (4.4, 34)], [(0, 2), (0, 16), (1.6, 34)], [(3.2, 14), (0, 18)], [(4, 24), (0.4, 27)], [(-1.6, 10), (0, 18)])
    vh = ([(0, 0), (2.4, 12), (2, 24)], [(-0.6, 4), (-0.6, 18)])
    if f == 2:
        abdomen()
        glass(a, hw, (37, 23), 64, 0.90, veins=vh, lead=("u", [(2, 2), (5.4, 12)]))
        glass(a, fw, (37, 18), 98, 0.72, veins=vf, lead=("u", [(3.6, 4), (6.8, 16), (7, 28)]))
    else:
        abdomen()
        glass(a, hw, (37, 24), 34 + f * 4, 0.96, veins=vh)
        glass(a, fw, (37, 19), 30 + f * 4, 0.97, veins=vf, lead=("u", [(3.6, 4), (6.8, 16), (7.2, 28)]))
    m = a.body(Q([(32, 11.6), (37, 12.4), (39.6, 16), (39, 22), (36, 25.6), (32, 26.6)]), "hKkk", bulge=1.0, cuts=(0.97, 0.76, 0.24))
    a.line(Q([(32, 17), (36, 16), (39, 14)]), "o", clip=m)
    a.line(Q([(34, 18), (34, 24)]), "o", clip=m)
    m = a.body(Q([(32, 3), (36, 3.6), (38.4, 7), (37.6, 11), (35, 12.8), (32, 13)]), "hKkk", bulge=1.0, cuts=(0.97, 0.76, 0.24))
    a.mark(Q([(35, 7), (39, 6), (39, 11), (35.6, 12)]), "Y", m)
    a.pair(ell(*Q([(37.2, 6)])[0], 1.2, 2.0, -16), "n")
    a.dots([(int(x), int(y)) for x, y in Q([(28.4, 5.6)])], "w", both=False)
    return a


def mid_horntail(f):
    a = Art(32)
    a.legs([[(18, 7), (23, 5), (25, 2)], [(19, 10), (25, 12), (28, 16)], [(18.6, 13), (23, 18), (25, 24)]], "y", 0, out=None)
    a.line([(17, 3), (20, 1), (25, 1.4), (28, 4)], "y", smooth=False)
    a.dots([(16, y) for y in range(28, 31)], "n", both=False)
    a.dots([(15, y) for y in range(28, 32)] + [(16, 31)], "o", both=False)
    m = a.body([(16, 12), (19, 13), (20, 17), (19.6, 24), (17.6, 27), (16, 29.6)], "Yyu", bulge=0.9, cuts=(0.8, 0.2))
    a.fill(a.mask([(8, 16), (24, 16), (24, 22.6), (8, 22.6)], smooth=False), "k", m)
    a.dots([(13, 17), (13, 18), (13, 20)], "K", both=False)
    a.line([(16, 25.6), (20, 24.6)], "u", clip=m, smooth=False)
    fw = [(0, 0), (2.4, 3), (3.6, 9), (3, 16), (0, 17.4), (-2, 10)]
    hw = [(0, 0), (2, 3), (2.6, 8), (0.6, 12), (-1.6, 8)]
    for sh, at, deg, k in ((hw, (18.4, 12), (42, 66)[f], 0.84), (fw, (18.4, 9.6), (35, 98)[f], (0.90, 0.66)[f])):
        for w in a.pair(turn(sh, at, deg, k, 1.0), "s"):
            a.rim(w, "S", 1.0, lambda x, y: y > (12, 11)[f])
        a.line(turn([(0, 1), (1, 9), (1, 15)], at, deg, k, 1.0), "S")
        if sh is fw:
            a.line(turn([(2, 3), (3, 9), (2.6, 14)], at, deg, k, 1.0), "u")
    a.body([(16, 5.6), (18.8, 6.4), (20, 9), (18.8, 12.6), (16, 13.4)], "hKk", cuts=(0.96, 0.6))
    a.body([(16, 1.6), (18.4, 2), (19.4, 4), (18.2, 6.4), (16, 6.8)], "hKk", cuts=(0.96, 0.6))
    a.dots([(18, 4), (18, 5), (17, 5), (17, 4)], "Y")
    return a


FIELD2["horntail"] = (["....yyok", "...y.oky", "..y.oooy", ".....okk", ".....okk", "....onkk", "...oanoy", "..oaonoy", "..oaookk", ".oao.okk",
                       ".oao.okk", ".oo..oyy", "......oy", ".......y", ".......n", ".......n"],
                      ["...yyyok", "..y..oky", ".....ooy", "oooo.okk", "oaaaaokk", ".onannkk", "..ooaaoy", "...onaoy", "..onaokk", "..ooookk",
                       ".....okk", ".....oyy", "......oy", ".......y", ".......n", ".......n"])


# purple emperor, Apatura iris, the male: black-brown wings that flash purple from one side only; white spots on the
# fore wing and a white band with a tooth across the hind wing; an orange-ringed eyespot near the hind corner; a pointed
# fore wing with a hollow edge. Eggs like small green domes, purple at the base; a green slug-like caterpillar with
# two horns and pale stripes; a flat leaf-green pupa, hanging.
# https://www.ukbutterflies.co.uk/species.php?species=iris
PAL2["emperor"] = dict(o=(36, 20, 40), k=(54, 38, 52), D=(82, 58, 60), d=(66, 46, 56), V=(168, 116, 240), v=(112, 70, 190), B=(100, 130, 246),
                       w=(252, 252, 246), W=(204, 198, 210), a=(236, 142, 58), L=(190, 222, 122), l=(128, 178, 80), n=(66, 114, 66), y=(246, 232, 146),
                       t=(150, 112, 84))


def big_emperor(f):
    a = Art()
    X = spread((0.72, 0.62, 1.0)[f])
    hind = X([(33, 30, 1), (46, 29), (55, 31.4), (60, 37), (59.6, 42), (58, 46), (56, 50), (53, 54), (49.6, 57.4, 1), (45, 56.6), (40, 55), (34, 49, 1)])
    fore = X([(33, 23, 1), (41, 15), (50, 9), (57, 6.4), (61.8, 8, 1), (61.6, 13), (59, 19), (58.4, 25), (59.4, 31), (57.4, 34.4), (47, 35.6), (33, 33, 1)])
    def flash(m, left, right):
        """The colour comes and goes with the angle: the whole left side, on the right only the inner half."""
        for y, x in zip(*np.nonzero(m)):
            q = abs(x + 0.5 - 32) / (X([(33, 0)])[0][0] - 32)
            on = left if x < 32 else right
            if a.p[y][x] in "Ddk" and on:
                deep = q + abs(y - 28) * 0.4
                if on == 2 and deep < 25:
                    a.p[y][x] = "V" if (6 < deep < 16 and a.p[y][x] == "D") else "v"
                elif on == 1 and deep < 13:
                    a.p[y][x] = "v"
    lit = ((2, 0), (0, 2), (2, 2))[f]
    r, l = a.pair(hind, "Ddk", bulge=0.22, cuts=(0.80, 0.36))
    m = r | l
    for q in ([(36, 32), (47, 36), (57, 38)], [(36, 34), (46, 42), (54, 49)], [(36, 36), (42, 45), (47, 54)]):
        a.line(X(q), "k", clip=m)
    flash(m, *lit)
    a.mark(X([(33, 28), (37, 30), (38, 40), (37, 52), (33, 50)]), "D", m)
    a.mark(X([(38, 33), (47, 34.4), (57, 35), (56.6, 39.4), (50, 39.4), (48.6, 43, 1), (46, 39.8), (40, 40.4), (37.6, 43), (36.6, 38)]), "w", m)
    a.line(X([(38, 43), (47, 41), (56, 39.6)]), "W", clip=only(a, m, "w"))
    a.mark(X(ell(49.6, 48.6, 3.2, 3.2)), "a", m)
    a.mark(X(ell(49.6, 48.6, 1.9, 1.9)), "k", m)
    a.dots([(int(X([(49.6, 0)])[0][0]), 48)], "B")
    a.rim(m, "D", 1.0, lambda x, y: y > 36)
    r, l = a.pair(fore, "Ddk", bulge=0.22, cuts=(0.80, 0.36))
    m = r | l
    for q in ([(35, 24), (46, 20), (59, 18)], [(35, 26), (46, 26.6), (58, 27)], [(35, 28), (46, 31), (57, 33)], [(35, 23), (44, 16), (55, 9)]):
        a.line(X(q), "k", clip=m)
    flash(m, *lit)
    a.rim(m, "k", 1.0, lambda x, y: x > 32 + 24 * (X([(33, 0)])[0][0] - 32))
    a.mark(X([(46.6, 13), (49.4, 12), (50.6, 16.4), (51, 20), (48.4, 21), (47, 17)]), "w", m)
    a.mark(X(ell(56, 12, 1.6, 1.5)), "w", m)
    a.mark(X(ell(53, 20.6, 1.4, 1.3)), "W", m)
    a.mark(X(ell(41.6, 27.4, 2.3, 1.9)), "w", m)
    a.mark(X(ell(46.4, 30.4, 2.0, 1.6)), "w", m)
    a.mark(X(ell(51.6, 28.6, 1.4, 1.2)), "W", m)
    dx = (0, 1, 2)[f]
    a.line([(33, 17), (36 + dx, 10), (41 + dx, 3)], "D", smooth=True)
    a.dots([(41 + dx, 3), (42 + dx, 2), (41 + dx, 2), (42 + dx, 3)], "k")
    a.dots([(42 + dx, 2)], "a")
    a.body([(32, 32), (34.6, 34), (34.6, 42), (33.6, 49), (32, 51)], "Ddk")
    for y in (38, 42, 46):
        a.line([(32, y), (34, y - 1)], "k")
    a.body([(32, 20), (35, 21.5), (35.8, 27), (34.8, 32), (32, 34)], "tDk", bulge=0.9, cuts=(0.95, 0.55))
    a.body([(32, 16), (34.8, 17), (34.8, 20), (32, 21)], "tD")
    a.dots([(34, 17), (34, 18)], "k")
    a.dots([(29, 17)], "w", both=False)
    return a


def mid_emperor(f):
    a = Art(32)
    X = spread((1.0, 0.66)[f], 32)
    r, l = a.pair(X([(17, 16, 1), (24, 15), (29, 17.4), (30, 21), (28, 26), (25, 29, 1), (20, 27.6), (17, 25, 1)]), "Dk", bulge=0.2, cuts=(0.4,))
    m = r | l
    side = np.zeros((32, 32), bool)
    side[:, :16] = True
    if f:
        side = ~side
    a.fill(only(a, m, "D"), "v", side)
    a.mark(X([(19, 17), (24, 17.6), (29, 18), (28.6, 20.6), (25.4, 20.4), (24, 22.4, 1), (22, 20.4), (18.4, 22)]), "w", m)
    a.mark(X(ell(25, 24.6, 1.9, 1.7)), "a", m)
    a.dots([(int(X([(25, 0)])[0][0]), 24)], "k")
    r, l = a.pair(X([(17, 12.6, 1), (21, 8), (26, 4.4), (30.6, 3.6, 1), (29.6, 9), (29.8, 15), (28.6, 17.4), (22, 18), (17, 17.4, 1)]), "Dk", bulge=0.2, cuts=(0.4,))
    m = r | l
    a.fill(only(a, m, "D"), "v", side)
    a.line(X([(20, 12), (23, 10), (27, 7)]), "V", clip=m & side, smooth=False)
    for x, y in ((23, 7), (24, 8), (24, 9), (25, 10), (28, 6), (21, 14), (22, 14), (24, 15), (26, 13)):
        a.dots([(int(X([(x + 0.5, 0)])[0][0]), y)], "w")
    a.line([(17, 9), (19, 5), (21, 1.4)], "D", smooth=False)
    a.dots([(21, 1), (20, 1)], "k")
    a.body([(16, 10.4), (17.6, 12), (17.6, 17), (17, 24), (16, 25)], "tD")
    a.body([(16, 8.6), (17.4, 9.4), (17.2, 11), (16, 11.4)], "t")
    return a


FIELD2["emperor"] = (["", ".....o..", "ooo...o.", "owBoo..o", "oBBBwoon", "oBBwBBkn", ".oBBBBkn", ".oBwBwkn", "oBBBBBkn", "oowwwwkn",
                      ".oBBwkkn", ".oBaaBkn", "..oaaBoo", "...oBo..", "....o...", ""],
                     ["", ".....o..", ".oo...o.", ".owoo..o", ".oBBwoon", ".oBwBBkn", "..oBBBkn", "..owBwkn", "..oBBBkn", "..owwwkn",
                      "..oBwkkn", "..oBaakn", "...oaBoo", "....oo..", "", ""])


def stage_emperor(k):
    a = Art(32)
    if k == 0:                                        # a dome with a purple foot, on top of a sallow leaf
        a.line([(16, 28), (15, 31)], "l", r=0.8, both=False, out="o")
        leaf(a, [(16, 1, 1), (23, 6), (28, 13), (28, 20), (23, 26), (16, 29.4), (9, 26), (4, 20), (4, 13), (9, 6)], "lln", "n",
             ([(16, 3), (16, 29)], [(16, 9), (22, 7)], [(16, 9), (10, 7)], [(16, 16), (27, 12)], [(16, 16), (5, 12)], [(16, 23), (26, 19)], [(16, 23), (6, 19)]))
        for x, y in ((12.6, 14.4),):                 # always one alone
            a.part([(x - 3.4, y + 3), (x - 2.6, y - 1.4), (x, y - 3.4), (x + 2.6, y - 1.4), (x + 3.4, y + 3), (x, y + 4)], "wLLl", bulge=1.2,
                   cuts=(0.97, 0.6, 0.3))
            m = a.mask([(x - 3.6, y + 1.6), (x + 3.6, y + 1.6), (x + 3.6, y + 5), (x - 3.6, y + 5)], False)
            a.fill(only(a, m, "wLl") & a.mask(ell(x, y + 1, 3.4, 3.2)), "v")
            for dx in (-1.6, 1.4):
                a.line([(x + dx, y - 1.4), (x + dx * 1.3, y + 1)], "l", both=False, smooth=False)
            a.dots([(int(x - 1), int(y - 2.4))], "w", both=False)
    elif k == 1:                                      # the "slug" with two horns
        a.pair([(16.8, 8), (18.4, 7.6), (20, 4), (20.4, 0.8), (18.8, 1), (17.6, 4)], "Ll")
        a.dots([(19, 1), (20, 1)], "t")
        m = a.body([(16, 10), (20, 10.4), (22, 14), (22, 19), (20, 25), (17, 30.8, 1), (16, 30.8)], "yLLl", bulge=0.85, cuts=(0.985, 0.7, 0.25))
        for y in range(13, 28, 3):                    # pale oblique stripes, like the veins of the leaf
            a.line([(16.6, y + 2.4), (19, y + 1), (23, y - 1.4)], "y", clip=m, smooth=False)
        a.dots([(15, y) for y in range(12, 30)], "l", both=False)
        for x, y in ((18, 13), (18, 16), (18, 19), (17, 22), (17, 25), (20, 14), (20, 17), (20, 20)):
            a.dots([(x, y)], "l")
        a.dots([(17, 29), (17, 30)], "y")
        a.body([(16, 6.4), (18.6, 7), (19.4, 9), (18.4, 11), (16, 11.6)], "Lln")
        a.line([(17, 7), (17.6, 10)], "y", smooth=False)
        a.dots([(18, 9)], "k")
    else:                                             # hanging under a sallow leaf
        leaf(a, [(1.4, 6), (9, 1.8), (20, 1.4), (30.4, 5, 1), (22, 8.4), (10, 9)], "lln", "n", ([(2, 6), (16, 5), (29, 5)], [(9, 5), (12, 3)], [(17, 5), (20, 3)],
                                                                                              [(9, 6), (12, 8)], [(17, 5), (20, 7)]))
        a.part([(15, 8), (17, 8), (17, 11), (15, 11)], "t", smooth=False)
        m = a.part([(16, 9.4), (18.4, 11), (21, 14.6), (22.4, 19), (21.4, 23.6), (19, 27), (18.4, 30.6, 1), (16, 28.8), (13.6, 30.6, 1), (13, 27),
                    (10.6, 23.6), (9.6, 19), (11, 14.6), (13.6, 11)], "wLLl", bulge=0.8, cuts=(0.985, 0.62, 0.36))
        for q in ([(16, 11), (16, 28)], [(16, 21), (20, 17), (22, 16)], [(16, 21), (12, 17), (10, 16)], [(17, 27), (20, 21)], [(15, 27), (12, 21)],
                  [(13, 13), (16, 14.4), (19, 13)], [(12, 15.6), (16, 17), (20, 15.6)]):
            a.line(q, "l", clip=m, both=False)
        a.rim(m, "y", 1.0, lambda x, y: x > 19 and 13 < y < 24)
    return a

# European hornet, Vespa crabro, a worker: big and broad; a red-brown and black thorax (no yellow on it), a yellow face,
# red-brown on top of the head; brown legs; amber wings; the first ring of the abdomen brown, the others yellow with
# brown-black drops hanging from a dark front edge. The show pose: jaws open, wings out.
# https://en.wikipedia.org/wiki/European_hornet and https://frelonasiatique.mnhn.fr (identification sheet)
PAL2["hornet"] = dict(o=(42, 20, 30), k=(58, 34, 40), K=(92, 54, 48), H=(226, 130, 74), R=(178, 84, 50), r=(128, 54, 42), Y=(255, 218, 88),
                      y=(244, 172, 48), u=(200, 114, 40), w=(255, 252, 232), s=(236, 204, 154), S=(184, 130, 88))


def big_hornet(f):
    a = Art()
    k, cy = (1.0, 2) if f < 2 else (0.94, 3)
    Q = zoom(k, cy)
    if f == 2:
        L = [[(38, 20), (45, 13), (47, 6), (49, 3)], [(40, 30), (48, 40), (51, 47), (54, 50)], [(38, 32), (44, 45), (47, 55), (51, 59)]]
    else:
        L = [[(38, 20), (47, 16), (51, 9), (54, 6)], [(40, 25), (51, 26), (57, 33), (60, 36)], [(39, 30), (49, 40), (53, 51), (57, 56)]]
    a.legs([Q(q) for q in L], "R", 1 if f == 1 else 0, 0.9, foot="u")
    d = f == 1
    q = [(34, 6), (39, 3), (45, 2 + d), (50, 6 + d * 1.4), (52, 11 + d)] if f < 2 else [(34, 6), (38, 3), (44, 1.6), (51, 2.4), (56, 6)]
    a.line(q, "r", out="o", smooth=True)
    a.line(q[:3], "u", smooth=True)
    if f == 2:
        a.pair(Q([(33, 8), (36.4, 6.4), (38, 3.4), (35.4, 1.0, 1), (35.6, 4), (33.4, 5.4)]), "yu")
    # the abdomen: ring by ring, each with its dark edge and three drops
    m = a.body(Q([(32, 33), (37, 33.4), (42.4, 37), (43.8, 43), (42, 51), (37.6, 58), (33.6, 62), (32, 62.4)]), "Yyyu", bulge=0.95, cuts=(0.90, 0.6, 0.16))
    q0 = Q([(0, 37.4)])[0][1]
    t = Art()
    t.shade(m, "HRrk", 0.95, cuts=(0.95, 0.6, 0.16))
    for y, x in zip(*np.nonzero(m)):
        if y + abs(x - 31.5) * 0.18 < q0:
            a.p[y][x] = t.p[y][x]
    for i, (y, th) in enumerate(((37.4, 2.6), (42.8, 2.2), (47.8, 2.0), (52.6, 1.8), (57, 1.4))):
        a.mark(Q([(18, y - 1.6), (32, y + 0.6), (46, y - 1.6), (46, y - 1.6 + th), (32, y + 0.6 + th), (18, y - 1.6 + th)]), "k", m, smooth=False)
        if i < 4:
            a.mark(Q([(29.6, y + 1), (34.4, y + 1), (32, y + 5.0 - i * 0.3)]), "k", m, smooth=False, both=False)
            x = (38.4, 38.4, 37.2, 35.4)[i]
            a.mark(Q([(x - 1.2, y + 1), (x + 1.6, y + 0.4), (x + 1.4, y + 3.8 - i * 0.2), (x - 1.0, y + 4 - i * 0.2)]), "k", m)
    m = a.body(Q([(32, 12.6), (37, 13.4), (41.6, 17), (42, 24), (39, 30), (35, 33.4), (32, 34)]), "HRrk", bulge=1.0, cuts=(0.975, 0.62, 0.18))
    a.mark(Q([(32, 15), (36.4, 16), (37.6, 22), (35.4, 26.4), (32, 27)]), "k", m)
    a.line(Q([(33.6, 17), (34, 25)]), "K", clip=m)
    a.line(Q([(36, 28.4), (32, 29.4)]), "k", clip=m)
    a.dots([(int(x), int(y)) for x, y in Q([(23.6, 18), (22.8, 19.4)])], "H", both=False)
    fw = [(0, 0), (3.4, 4), (5, 14), (4.8, 26), (2, 33), (-1.4, 31), (-3, 20), (-2.4, 6)]
    hw = [(0, 0), (3, 4), (4.6, 12), (3, 20), (-0.6, 21), (-3, 12)]
    vs = ([(0, 0), (1.6, 14), (2, 31)], [(-1, 6), (-0.6, 20), (0, 30)])
    if f == 2:
        glass(a, hw, Q([(41, 25)])[0], 66, 0.86, veins=([(0, 0), (1.6, 10), (1, 20)],))
        glass(a, fw, Q([(41, 19)])[0], 100, 0.60, 0.9, veins=vs, lead=("R", [(2.6, 2), (4.4, 14), (4.4, 26)]))
    else:
        glass(a, fw, Q([(40.4, 22)])[0], 30 + 6 * f, 0.98, veins=vs, lead=("R", [(2.6, 2), (4.4, 14), (4.4, 26)]))
    m = a.body(Q([(32, 4), (37, 4.2), (40.6, 7), (40.6, 11), (37, 14), (32, 14.6)]), "Yyu", bulge=0.8, cuts=(0.84, 0.3))
    a.mark(Q([(32, 7), (36, 7.6), (38, 12), (36, 14), (32, 15)]), "R", m)
    a.mark(Q([(32, 10.6), (34.4, 11.4), (34, 14), (32, 15)]), "r", m)
    a.dots([(int(x), int(y)) for x, y in Q([(32.5, 9.5)])], "Y")
    a.pair(Q([(37.4, 5.6), (40.4, 6), (41, 9), (39.6, 12), (37.6, 11), (38.6, 9), (37.4, 7.4)]), "rk", bulge=1.0)
    a.dots([(int(x), int(y)) for x, y in Q([(24.4, 7.4)])], "w", both=False)
    return a


def mid_hornet(f):
    a = Art(32)
    a.legs([[(19, 9), (24, 7), (26, 3)], [(20, 13), (26, 14), (29, 18)], [(19, 16), (25, 21), (27, 28)]], "r", 0, out=None)
    a.line([(17, 4), (20, 1.6), (24, 1.6), (26, 5)] if not f else [(17, 4), (20, 1), (26, 1.4)], "r", smooth=False)
    m = a.body([(16, 16), (19, 16.4), (22, 19), (22, 23), (20, 28), (17, 30.8), (16, 30.8)], "Yyu", bulge=0.9, cuts=(0.84, 0.2))
    a.fill(a.mask([(8, 15), (24, 15), (24, 18), (16, 18.6), (8, 18)], smooth=False), "R", m)
    a.dots([(12, 18), (13, 17)], "H", both=False)
    for y in (19, 22, 25, 28):
        a.line([(16, y + 0.4), (19, y), (23, y - 1.4)], "k", clip=m, smooth=False)
        if y < 28:
            a.dots([(16, y + 1), (19 - (y == 25), y + 1)], "k")
    m = a.body([(16, 6.4), (19.6, 7), (21.4, 10), (20, 14.4), (17.4, 16.4), (16, 17)], "HRr", cuts=(0.97, 0.5))
    a.dots([(x, y) for y in range(8, 13) for x in (14, 15, 16, 17)], "k", both=False)
    a.dots([(15, 9), (15, 10), (15, 11)], "K", both=False)
    fw = [(0, 0), (2, 3), (2.8, 9), (1.6, 15), (-0.8, 14), (-1.8, 7)]
    hw = [(0, 0), (1.8, 3), (2, 7), (0, 9.4), (-1.6, 6)]
    for sh, at, deg, k in (((fw, (20.4, 11), 34, 1.0),) if not f else ((hw, (20.4, 13), 66, 0.9), (fw, (20.4, 10), 100, 0.68))):
        for w in a.pair(turn(sh, at, deg, k, 1.0), "s"):
            a.rim(w, "S", 1.0, lambda x, y: y > (14, 9)[f])
        if sh is fw:
            a.line(turn([(1.6, 3), (2.3, 9), (1.4, 13)], at, deg, k, 1.0), "R")
    m = a.body([(16, 2), (19, 2.2), (20.8, 4), (19.4, 6.8), (16, 7.4)], "Yyu", cuts=(0.7, 0.1))
    a.dots([(15, 4), (16, 4), (15, 5), (16, 5), (14, 5), (17, 5), (14, 6), (17, 6), (15, 6), (16, 6)], "R", both=False)
    a.dots([(19, 3), (19, 4), (19, 5)], "k")
    return a


FIELD2["hornet"] = (["...n....", "....noaa", "....okan", "....okaa", "...onnkk", "...onnkk", ".oootnkk", ".osoonnn", "osso.oon", "oso.onnn",
                     "oo.onnnn", "...oaakk", "...oayyk", "...okkkk", "....oayk", ".....okk"],
                    ["...n....", "....noaa", "....okan", "....okaa", "oooonnkk", "otttnnkk", ".ootnnkk", "..ossonn", "...oooon", "....onnn",
                     "...onnnn", "...oaakk", "...oayyk", "...okkkk", "....oayk", ".....okk"])


# woodland dor beetle, Anoplotrupes stercorosus: a high round dome, nearly black, with a blue sheen where the light falls;
# a wide smooth neck shield; seven shallow grooves on each wing case; a shovel-shaped head; red-brown feelers with a
# three-leaved club; toothed digging shins. The show pose: off into the dusk, cases up, wings out.
# https://en.wikipedia.org/wiki/Anoplotrupes_stercorosus
PAL2["dorbeetle"] = dict(o=(16, 14, 26), k=(27, 27, 38), K=(40, 43, 60), h=(54, 74, 122), H=(150, 182, 226),
                         R=(216, 118, 74), r=(150, 70, 58), w=(244, 248, 252), s=(214, 206, 196), S=(160, 148, 150))


def big_dorbeetle(f):
    a = Art()
    k, cy = (1.0, 34) if f < 2 else (0.78, 26)
    Q = zoom(k, cy)
    a.legs([Q(q) for q in ([(43, 20), (52, 15), (56, 9), (58, 6)], [(48, 34), (57, 35), (60, 42), (61, 45)],
                           [(45, 47), (54, 50), (56, 57), (59, 60)])], "K", 1 if f == 1 else 0, 1.4)
    if f == 0:                                     # the teeth of the digging shin
        a.dots([(54, 9), (56, 12), (53, 12)], "K")
    d = f == 1
    ant = Q([(37, 9), (42, 5 + d), (46, 3.4 + d)])
    a.line(ant, "r", out="o", smooth=False)
    a.pair(ell(ant[2][0] + 0.8, ant[2][1] + 0.4, 2.6, 1.9, -30), "Rr")
    if f == 2:
        w = [(0, 0), (6, 5), (9, 16), (8, 28), (2, 33), (-5, 28), (-7, 14)]
        glass(a, w, (40, 28), 44, 0.90, veins=([(0, 0), (4, 14), (5, 28)], [(0, 0), (0, 15), (1, 30)], [(-1, 8), (-3, 24)], [(4, 15), (0, 21)]))
        m = a.body(Q([(32, 28), (41, 30), (44, 40), (41, 51), (32, 58)]), "HhKk", bulge=0.9, cuts=(0.985, 0.72, 0.3))
        for y in (36, 41, 46, 51):
            a.line(Q([(32, y + 1), (38, y), (45, y - 2)]), "k", clip=m)
        case = [(-1.4, 0), (8, 1), (13, 8), (13.4, 17), (10, 26), (3, 31), (-1.4, 32)]
        at, deg, s = (39, 23), 98, 0.70
        m = np.logical_or(*a.pair(turn(case, at, deg, s), "HhKk", bulge=1.1, cuts=(0.985, 0.82, 0.3)))
        for x in (2, 5, 8):
            a.line(turn([(x, 3), (x * 1.2, 14), (x * 0.8, 27)], at, deg, s), "o", clip=m)
    else:
        m = a.body([(32, 28), (44, 28), (50, 33), (51, 42), (47.6, 52), (40, 59.4), (32, 61.6)], "HhKk", bulge=1.0, cuts=(0.992, 0.84, 0.26))
        for x0, x1, x2 in ((35, 35.4, 34), (38.4, 39.4, 37), (42, 43.4, 40), (45.4, 47, 43.4)):
            a.line([(x0, 30), (x1, 44), (x2, 58 - (x0 - 35) * 0.5)], "o", clip=m, smooth=True)
        seam(a, 32, 31, 61, "o", "K", 2, 1)
        a.dots([(20, 35), (19, 36), (19, 37), (18, 38)], "H", both=False)
    a.body(Q([(32, 28), (35, 28.4), (32, 33, 1)]), "Kk")
    m = a.body(Q([(32, 13), (39, 13.4), (46.4, 18), (49, 25), (48.4, 28.6), (40, 30), (32, 30.4)]), "HhKk", bulge=0.95, cuts=(0.985, 0.82, 0.26))
    a.dots([(int(x), int(y)) for x, y in Q([(24, 18), (23, 19), (22, 20), (25, 17)])], "H", both=False)
    a.dots([(31, y) for y in range(int(Q([(0, 21)])[0][1]), int(Q([(0, 29)])[0][1]))], "k", both=False)
    m = a.body(Q([(32, 4.4), (35.4, 5.4), (39.6, 9), (39.6, 13), (36, 14.6), (32, 15)]), "hKk", bulge=0.9, cuts=(0.93, 0.36))
    a.line(Q([(32, 11), (37, 8.6)]), "k", clip=m)
    a.pair(ell(*Q([(39.2, 11.6)])[0], 1.2, 1.5), "k")
    a.dots([(int(x), int(y)) for x, y in Q([(28, 7)])], "H", both=False)
    return a


def mid_dorbeetle(f):
    a = Art(32)
    a.legs([[(22, 10), (26, 7), (28, 4)], [(25, 17), (29, 17), (30, 21)], [(23, 24), (27, 25), (29, 29)]], "o", f, r=0.8, out=None, amp=1)
    a.line([(18, 4), (21, 2 + f)], "r", smooth=False)
    a.dots([(22, 1 + f), (22, 2 + f), (23, 2 + f), (23, 1 + f)], "R")
    m = a.body([(16, 13.6), (22, 13.6), (25.4, 16.6), (25.6, 21.4), (23.4, 26.6), (19.6, 30), (16, 30.8)], "HhKk", cuts=(0.992, 0.82, 0.24))
    for q in ([(18, 15), (18, 29)], [(20, 15), (20.6, 28)], [(22.4, 15), (23, 25)]):
        a.line(q, "o", clip=m, smooth=False)
    seam(a, 16, 15, 30, "o")
    m = a.body([(16, 6), (20, 6.2), (23.6, 9), (24.6, 13.4), (20, 14.8), (16, 15)], "HhKk", cuts=(0.985, 0.8, 0.2))
    a.dots([(12, 8), (11, 9), (9, 18), (9, 19)], "H", both=False)
    a.body([(16, 2.4), (18, 3), (19.6, 5), (18, 7), (16, 7.2)], "hKk", cuts=(0.9, 0.3))
    return a


FIELD2["dorbeetle"] = (["...aa...", "....noko", "....okkk", "...okkkk", "..okkkkk", "..okkkkk", "..oooooo", ".okkokko", ".okkokko", ".okkokko",
                        ".okkokko", ".okkokko", "..okokko", "...okkko", "....oooo", ""], None)
LEGS2["dorbeetle"] = ("o", [(13, 4, 14, 3), (15, 9, 15, 10), (13, 13, 14, 14)])
DOTS2["dorbeetle"] = [(5, 4, "b"), (4, 4, "B"), (4, 5, "B"), (5, 3, "B"), (6, 4, "B"), (2, 7, "B"), (3, 7, "b"), (2, 8, "B"), (3, 8, "B"), (5, 7, "B"), (6, 2, "B")]


# common sexton beetle, Nicrophorus vespilloides: black, with two jagged orange bands across squarish wing cases that leave
# the tip of the abdomen bare; a broad bald shield, flattened at its rim; a big head, all black; club-shaped feelers, all black. The
# show pose: in flight the cases stand turned over, and the wings are out.
# https://en.wikipedia.org/wiki/Nicrophorus_vespilloides
PAL2["sexton"] = dict(o=(32, 22, 40), k=(46, 38, 56), K=(74, 64, 84), h=(120, 110, 128), H=(184, 178, 190), O=(255, 176, 74), a=(242, 128, 44),
                      r=(196, 80, 40), t=(214, 170, 110), w=(255, 252, 240), s=(222, 214, 204), S=(168, 156, 156), n=(130, 92, 72))


def sexton_bands(a, T, m):
    a.mark(T([(-2, 3.4), (2, 5), (5, 3), (9, 3.6), (14, 2), (14, 8.6), (10.6, 11), (8, 9.4), (5, 11.4), (2.4, 9.4), (-2, 10)]), "a", m)
    a.mark(T([(1.6, 21), (5, 18.4), (8, 20), (14, 17.6), (14, 23.4), (9, 26), (5.4, 24), (2.4, 25.6)]), "a", m)


def big_sexton(f):
    a = Art()
    k, cy = (1.0, 34) if f < 2 else (0.84, 24)
    Q = zoom(k, cy)
    a.legs([Q(q) for q in ([(42, 18), (51, 14), (55, 8), (57, 5)], [(44, 32), (54, 32), (58, 39), (60, 42)],
                           [(43, 44), (52, 49), (55, 57), (58, 60)])], "K", 1 if f == 1 else 0, 1.2)
    d = f == 1
    ant = Q([(36, 7), (42, 4.6 + d), (47, 4 + d)])
    a.line(ant, "K", out="o", smooth=False)
    a.pair(ell(ant[2][0] + 1.2, ant[2][1] + 0.2, 2.7, 2.2, 10), "hKk")
    m = a.body(Q([(32, 44), (41, 45), (40.6, 52), (37, 59), (33, 62.4), (32, 62.4)]) if f < 2 else Q([(32, 26), (40, 28), (42, 38), (40, 50), (36, 58), (32, 62)]),
               "hKkk", bulge=0.8, cuts=(0.96, 0.7, 0.3))
    for y in ((53, 57, 60) if f < 2 else (34, 39, 44, 49, 54, 58)):
        a.line(Q([(32, y + 1), (37, y), (43, y - 2)]), "t" if y < 58 else "o", clip=m)
    if f == 2:
        w = [(0, 0), (6, 5), (9, 16), (8, 28), (2, 33), (-5, 28), (-7, 14)]
        glass(a, w, (39, 26), 47, 0.90, veins=([(0, 0), (4, 14), (5, 28)], [(0, 0), (0, 15), (1, 30)], [(-1, 8), (-3, 24)], [(4, 15), (0, 21)]))
        case = [(-1.4, 0), (7, 0), (11.6, 4), (12.4, 14), (11.4, 25), (7, 29.4), (-1.4, 29.6)]
        at, deg, s = (39, 22), 100, 0.70
        T = lambda p: turn(p, at, deg, s)
        m = np.logical_or(*a.pair(T(case), "hKkk", bulge=1.0, cuts=(0.985, 0.8, 0.26)))
        sexton_bands(a, T, m)
    else:
        m = a.body([(32, 24), (42, 24), (46, 28), (47.4, 38), (47, 47), (43, 51), (36, 51.6), (32, 51)], "hKkk", bulge=0.9, cuts=(0.985, 0.76, 0.22))
        sexton_bands(a, lambda p: [(32 + q[0], 25 + q[1]) for q in p], m)
        a.dots([(20, 28), (19, 29), (19, 41)], "O", both=False)
        a.dots([(19, 30), (18, 31), (18, 32), (18, 43), (18, 44), (18, 45)], "O", both=False)
        for x, y in ((44, 30), (45, 31), (45, 32), (45, 33), (44, 34), (45, 44), (45, 45), (45, 46), (44, 47)):
            a.dots([(x, y)], "r", both=False)
        seam(a, 32, 25, 51, "o")
        a.dots([(22, 38), (21, 38)], "h", both=False)
    a.body(Q([(32, 24), (37, 24.4), (34.6, 29), (32, 31.4)]), "Kk")
    m = a.body(Q([(32, 12), (39, 11.6), (45, 14.4), (46, 19), (42.6, 24), (36, 25.6), (32, 25.4)]), "hKkk", bulge=0.8, cuts=(0.975, 0.70, 0.22))
    a.line(Q([(33, 17), (38, 17.4), (43, 15.6)]), "o", clip=m)
    a.line(Q([(40, 17), (41, 22)]), "o", clip=m)
    a.dots([(31, y) for y in range(int(Q([(0, 14)])[0][1]), int(Q([(0, 24)])[0][1]))], "o", both=False)
    a.dots([(int(x), int(y)) for x, y in Q([(23.4, 14), (22.4, 14.6), (21.4, 15.4)])], "H", both=False)
    a.pair(Q([(32.6, 4), (34.6, 3.6), (34, 1.2, 1), (32.6, 2.2)]), "n")
    m = a.body(Q([(32, 3.4), (35.6, 4), (39, 7), (39, 11), (36, 13), (32, 13.2)]), "hKkk", bulge=0.9, cuts=(0.96, 0.66, 0.2))
    a.pair(ell(*Q([(38.2, 8.6)])[0], 1.3, 2.0), "k")
    a.dots([(int(x), int(y)) for x, y in Q([(26, 7.4), (28, 5.4)])], "H", both=False)
    return a


def mid_sexton(f):
    a = Art(32)
    a.legs([[(21, 9), (26, 7), (28, 4)], [(23, 16), (28, 16), (30, 20)], [(22, 22), (26, 25), (28, 29)]], "o", f, r=0.8, out=None, amp=1)
    a.line([(18, 4), (22, 2 + f)], "o", smooth=False)
    a.dots([(23, 1 + f), (24, 1 + f), (23, 2 + f), (24, 2 + f), (25, 2 + f)], "K")
    m = a.body([(16, 23), (20.4, 23), (19.6, 27.6), (17, 30.8), (16, 30.8)], "Kk")
    a.line([(16, 27.6), (21, 26.4)], "t", clip=m, smooth=False)
    m = a.body([(16, 12), (21, 12), (23.4, 14.4), (23.8, 22), (21.6, 25.6), (16, 25.8)], "hKk", cuts=(0.985, 0.7))
    for y, xs in ((14, (17, 18, 20, 21, 22, 23)), (15, range(16, 24)), (16, range(16, 24)), (17, (18, 21, 22)), (20, (19, 22, 23)), (21, range(17, 24)),
                  (22, range(17, 24)), (23, (18, 21, 22))):
        a.fill(a.mask([(0, y), (32, y), (32, y + 1), (0, y + 1)], False) & np.isin(np.arange(32), list(xs) + [31 - x for x in xs])[None, :], "a", m)
    a.dots([(9, 15), (9, 16), (8, 21)], "O", both=False)
    a.dots([(22, 16), (22, 22), (23, 21)], "r", both=False)
    seam(a, 16, 13, 26, "o")
    a.body([(16, 6), (20.4, 5.8), (23, 8), (21.4, 12), (16, 12.8)], "hKk", bulge=0.8, cuts=(0.96, 0.6))
    a.dots([(12, 7), (11, 8)], "H", both=False)
    a.body([(16, 1.8), (18.6, 2.4), (19.6, 4.4), (18, 6.6), (16, 6.8)], "hKk", cuts=(0.95, 0.5))
    a.dots([(12, 4)], "H", both=False)
    return a


FIELD2["sexton"] = (["...kk...", ".....okk", "....okkk", "....okkk", "...okkkk", "...okkkk", "...ooooo", "..oaakao", "..oaaaao", "..okaakk",
                     "..okkkko", "..oaakao", "..okaaao", "...ooooo", "....okkk", ".....ooo"], None)
LEGS2["sexton"] = ("o", [(13, 5, 14, 4), (14, 9, 15, 9), (14, 12, 15, 13)])
DOTS2["sexton"] = [(4, 4, "s"), (3, 7, "y"), (3, 11, "y")]


# peppered moth, Biston betularia, the light form, a male: white, stout and furry, dusted all over with black; thin broken
# black lines across long wings, dark nicks at the front edge; feathered feelers. Pale green eggs in a crack of the
# bark; a caterpillar like a twig, held out stiff, with a notched head; a dark red-brown pupa in the earth.
# https://en.wikipedia.org/wiki/Peppered_moth
PAL2["peppered"] = dict(o=(44, 36, 52), k=(58, 50, 66), K=(108, 102, 116), s=(200, 196, 196), S=(160, 154, 160), w=(250, 250, 242), n=(92, 58, 50),
                        N=(132, 88, 62), t=(180, 130, 86), L=(196, 220, 142), l=(112, 160, 84), r=(140, 62, 52), R=(192, 96, 70), d=(70, 42, 44))


def pepper(a, m, dens, seed=0):
    """Black dust on the white scales: a fixed scatter, never two grains touching in a row."""
    for y, x in zip(*np.nonzero(m)):
        q = x if x < a.w // 2 else a.w - 1 - x
        h = (q * 73 + y * 151 + (q * y) % 29 * 37 + seed * 11) % 97
        if h < dens and a.p[y][x] in ("w", "s"):
            if a.p[y][x - 1] != "k" and a.p[y - 1][x] != "k":
                a.p[y][x] = "k" if h * 3 < dens * 2 else "K"


def big_peppered(f):
    a = Art()
    if f == 2:
        fw = [(34, 19, 1), (43, 14), (54, 10.6), (61, 10.4, 1), (59.6, 17), (55, 25), (48, 32), (35, 33, 1)]
        hw = [(34, 30, 1), (46, 30), (55, 33), (57.6, 39), (54, 46), (47, 51), (40, 51), (35, 45, 1)]
        ls = [[(40, 14), (40.6, 21), (38, 32)], [(53, 9), (51, 14), (52.6, 18), (49, 23), (45, 25), (43, 32)], [(47, 11), (46.4, 18), (43, 24), (41, 31)]]
        nick = [(41, 15), (47, 13), (54, 10.6)]
    else:
        d = f * 1.6
        fw = [(34, 19, 1), (43, 18 - d), (53, 24 - d * 1.6), (60.8, 35 - d * 2, 1), (59, 42 - d * 1.4), (52, 48 - d * 0.6), (42, 50), (35, 45, 1)]
        hw = [(35, 38), (46, 44), (53, 48 - d * 0.6), (51, 53), (44, 57), (37, 55), (34, 48)]
        ls = [[(42, 17 - d), (43, 26 - d / 2), (39, 36), (35, 40)], [(55, 25 - d * 1.6), (51.6, 31 - d), (53, 36 - d), (48, 41 - d / 2), (45, 41), (43, 50)],
              [(48.6, 20 - d), (47.6, 29 - d), (43, 37), (38, 45)]]
        nick = [(43, 18 - d), (49, 21 - d), (55, 26 - d * 1.6)]
    r, l = a.pair(hw, "ws", bulge=0.25, cuts=(0.5,))
    m = r | l
    a.line([(35, 40), (45, 41), (56, 37)] if f == 2 else [(36, 51), (44, 53), (52, 49)], "k", clip=m)
    pepper(a, m, 21, 3)
    r, l = a.pair(fw, "ws", bulge=0.25, cuts=(0.5,))
    m = r | l
    pepper(a, m, 27)
    for i, q in enumerate(ls):
        a.line(q, "k" if i < 2 else "K", clip=m, smooth=False)
    for x, y in nick:
        a.mark(ell(x, y + 1.4, 1.9, 1.7), "k", m)
    a.rim(m, "k", 1.0, lambda x, y: 44 < x < 60 and (int(x + y) % 4 == 0) and y > (12 if f == 2 else 34))
    # the furry body with a black collar line, and dark spots down the back
    m = a.body([(32, 28), (36.4, 30), (37, 40), (35, 50), (32, 55)], "wsS", bulge=0.9, cuts=(0.42, 0.1))
    for y in (34, 38, 42, 46, 50):
        a.line([(32, y + 0.8), (35, y), (38, y - 1)], "S", clip=m)
        a.dots([(31, y + 1), (32, y + 1), (35, y)], "k", both=False)
    th = fuzz(a, a.mask(a.half([(32, 13), (38, 14), (40.6, 20), (39, 27), (35, 31), (32, 32)])), 4)
    m = a.part(th, "wsS", bulge=0.9, cuts=(0.40, 0.08))
    pepper(a, m, 16, 5)
    a.line([(33, 14.6), (36.4, 17), (39, 16.6)], "k", clip=m)
    a.line([(34, 21), (34.6, 27)], "K", clip=m)
    dd = 1 if f == 1 else 0
    q = [(34, 10), (38, 6.4), (44, 4 + dd), (50, 4 + dd)] if f < 2 else [(34, 10), (37, 6), (42, 3.6), (49, 3)]
    for i in range(1, 8):                             # the combs of the feelers
        c = curve(q, closed=False)
        x, y = c[int(i * len(c) / 8.6)]
        a.line([(x, y - 1), (x, y + 1.6)], "K", smooth=False)
    a.line(q, "k", smooth=True)
    a.body([(32, 7.4), (35, 8.4), (36, 11), (34.6, 14), (32, 14.6)], "wsS", bulge=0.9)
    a.pair(ell(35.4, 11, 1.3, 1.6), "k")
    return a


def mid_peppered(f):
    a = Art(32)
    if f:
        fw = [(17, 9.6, 1), (22, 7), (29.8, 5.4, 1), (28.4, 10), (24, 15.4), (17, 16.4, 1)]
        hw = [(17, 15), (23, 15), (28, 17.4), (26, 22.6), (21, 25), (17, 22)]
        ls = [[(20, 8), (20, 12), (19, 16)], [(27, 5), (25, 9), (25, 11), (22, 13), (21, 16)]]
    else:
        fw = [(17, 9, 1), (22, 9), (26.6, 13), (30, 18, 1), (28.4, 21.6), (23, 24), (17, 22.4, 1)]
        hw = [(17, 19), (23, 22), (26, 24), (24, 27.4), (18, 27.4), (17, 24)]
        ls = [[(21, 9), (21, 13), (18, 18)], [(27, 13), (25, 16), (26, 18), (23, 20), (22, 24)]]
    r, l = a.pair(hw, "ws", bulge=0.3, cuts=(0.45,))
    pepper(a, r | l, 15, 3)
    r, l = a.pair(fw, "ws", bulge=0.3, cuts=(0.45,))
    m = r | l
    pepper(a, m, 17)
    for q in ls:
        a.line(q, "k", clip=m, smooth=False)
    a.body([(16, 14), (18.2, 15), (18, 22), (16, 27.6)], "wsS", cuts=(0.7, 0.2))
    a.dots([(15, y) for y in (18, 20, 22, 24)] + [(16, y) for y in (18, 20, 22, 24)], "k", both=False)
    a.body([(16, 6.6), (19, 7.4), (20, 10.4), (18.4, 14.6), (16, 15.4)], "wsS", bulge=1.1, cuts=(0.7, 0.2))
    a.dots([(15, 9), (17, 8), (14, 12), (17, 12), (18, 10)], "k", both=False)
    a.line([(17, 4), (20, 2), (24, 1.4)], "k", smooth=False)
    a.dots([(19, 4), (21, 3), (23, 3), (19, 1)], "K")
    a.body([(16, 3.4), (17.6, 4), (17.8, 6), (16, 7.4)], "ws", cuts=(0.4,))
    a.dots([(17, 5)], "k")
    return a


FIELD2["peppered"] = (["..o.o...", "...o.o..", ".....ooo", "......ok", "....ooww", "...okwww", "..owwwsw", ".okwkksw", "owwkwwsw", "owkwwwww",
                       "okwwkkso", ".ookwwsw", "..owwkso", "...owwsw", "....ooos", ".......o"],
                      ["..o.o...", "...o.o..", ".....ooo", "ooo...ok", "okwoooww", "owwkwksw", ".owkwwsw", ".okwwksw", "..owwwww", "..okkkso",
                       ".owwwwsw", ".owkwwso", "..owwwow", "...ooooo", ".......o", ""])


def stage_peppered(k):
    a = Art(32)
    if k == 0:                                        # eggs in a crack of birch bark
        m = a.part([(3, 3, 1), (29, 2, 1), (30, 16), (29, 30, 1), (4, 30, 1), (2, 16)], "wsS", bulge=0.35, cuts=(0.76, 0.3))
        for x0, x1, y in ((4, 10, 6), (22, 28, 8), (5, 9, 24), (20, 27, 26), (24, 28, 18), (4, 7, 15), (13, 18, 4), (12, 17, 28)):
            a.dots([(x, y) for x in range(x0, x1)] + [(x, y + 1) for x in range(x0 + 1, x1 - 2)], "K", both=False)
        a.mark([(4, 20), (9, 13), (16, 9.6), (23, 9), (28.6, 12), (25, 18), (18, 22), (10, 24)], "d", m, both=False)
        for x, y in ((9, 19.4), (13, 15), (13.6, 20), (17.4, 12.6), (18, 17.4), (22, 11.6), (22.6, 16), (26, 13)):
            a.part(ell(x, y, 2.4, 1.9, -20), "wLl", bulge=1.3, cuts=(0.9, 0.3), out="n")
    elif k == 1:                                      # a birch twig, and a "twig" that is none
        a.line([(2, 27), (12, 24), (23, 25), (30, 22)], "n", r=1.0, both=False, smooth=True, out="o")
        a.line([(3, 26), (12, 23), (23, 24), (29, 21.6)], "K", both=False, smooth=True)
        leaf(a, [(21, 23, 1), (21, 15), (26, 10), (30, 9, 1), (31, 16), (27, 21)], "Lln", "d", ([(22, 22), (29, 11)], [(24, 18), (23, 14)], [(24, 18), (29, 17)]))
        leaf(a, [(4, 26, 1), (9, 28), (10, 31, 1), (4, 31), (2, 29)], "Ll", "d")
        c = curve([(14.6, 22), (14.4, 17), (12.6, 11), (9.6, 5.4)], closed=False)
        body = a.stroke(c, 2.3)
        a.ring(body)
        a.shade(body, "tNn", bulge=1.0, cuts=(0.55, 0.1))
        for i in (6, 13, 20, 26):                     # rings and buds like the scars of leaves
            x, y = c[i]
            a.line([(x - 2.4, y + 1), (x + 2.4, y - 1)], "n", clip=body, both=False, smooth=False)
        for x, y in ((11, 14), (17, 13), (17, 14)):
            a.dots([(x, y)], "N", both=False)
        for q in ([(12.6, 22), (12, 25)], [(16.6, 22), (17.4, 25)]):                       # the claspers
            a.line(q, "N", r=0.9, both=False, smooth=False, out="o")
        a.part([(6, 3), (7.6, 0.8), (8.6, 2.2), (10.4, 1), (12, 3), (10.6, 6), (7.4, 6.4)], "Rr", bulge=1.0, out="o")          # the notched head
        a.dots([(7, 3)], "t", both=False)
        a.dots([(6, 8), (6, 9), (7, 10), (14, 5), (14, 6)], "r", both=False)                                                  # the true legs
    else:                                             # the pupa in the earth
        a.part([(3, 6), (12, 2), (22, 2.4), (29.6, 7), (30, 18), (28, 28), (17, 30.4), (5, 28.4), (1.6, 18)], "Nnd", bulge=0.4, cuts=(0.9, 0.3))
        for x, y in ((6, 9), (25, 6), (27, 20), (5, 23), (23, 27), (9, 27), (26, 12)):
            a.dots([(x, y), (x + 1, y)], "t", both=False)
        a.part(ell(16, 16.4, 8.4, 11.6), "d", out=None)
        q = [(0, -10.4), (3, -9.6), (4.8, -5), (4.8, 0), (3.6, 4.4), (1.8, 8), (0.5, 10.6), (-0.5, 10.6), (-1.8, 8), (-3.6, 4.4), (-4.8, 0), (-4.8, -5), (-3, -9.6)]
        m = a.part([(16 + p[0], 16 + p[1]) for p in q], "tRrn", bulge=1.0, cuts=(0.985, 0.6, 0.16))
        for y in (17, 19.6, 22, 24):
            a.line([(10, y - 0.8), (16, y + 0.8), (22, y - 0.8)], "n", clip=m, both=False)
        for sg in (-1, 1):
            a.line([(16 + sg * 1, 7), (16 + sg * 3.4, 11), (16 + sg * 0.6, 16)], "n", clip=m, both=False)
        a.dots([(13, 9), (13, 10)], "w", both=False)
    return a


# oak bush-cricket, Meconema thalassinum, the male: small and slim, pale green, a yellow line down the back with two brown
# marks on the neck shield; wings to the tip of the abdomen; long bowed tail claspers; thread feelers more than twice
# the body. The show pose: he has no song and drums on a leaf with one hind foot.
# https://www.naturespot.org/species/oak-bush-cricket and https://en.wikipedia.org/wiki/Meconema_thalassinum
PAL2["oakcricket"] = dict(o=(34, 62, 48), H=(238, 252, 176), G=(192, 230, 120), g=(142, 194, 88), d=(88, 146, 74), y=(255, 226, 104), Y=(228, 168, 64),
                          b=(150, 94, 56), k=(52, 48, 48), w=(255, 255, 240), L=(166, 200, 98), l=(126, 168, 78), n=(78, 122, 62))


def big_oakcricket(f):
    a = Art()
    st = 1 if f == 1 else 0
    if f == 2:                                       # the oak leaf that is the drum
        a.part([(41, 36), (47, 33), (52, 36), (57, 35), (60, 40), (58.6, 45), (61.6, 50), (58, 55), (54, 56), (51, 61), (45, 61.6), (42, 57), (38, 55),
                (39, 49), (37, 44)], "Lln", bulge=0.3, cuts=(0.84, 0.2))
        for q in ([(40, 38), (47, 48), (53, 59)], [(44, 43), (52, 40)], [(47, 48), (57, 48)], [(45, 46), (41, 51)], [(50, 53), (46, 58)]):
            a.line(q, "n", both=False, smooth=False)
    a.legs([[(35, 18), (43, 14), (47, 8), (49, 6)], [(35.6, 23), (45, 23), (51, 30), (53, 33)]], "g", st)
    hip, knee, foot, toe = (35, 29), (49, 41 - st), (53, 54 - st), (56, 57 - st)
    def shin(q, both=True):
        a.line(q, "g", smooth=False, out="o", both=both)
    def thigh(hip, knee, both=True):
        th = [(0, -1.0), (0.16, -2.1), (0.4, -1.9), (0.7, -0.9), (1.03, -0.9), (1.03, 0.9), (0.7, 0.9), (0.4, 1.4), (0.16, 1.6), (0, 1.0)]
        dx, dy = knee[0] - hip[0], knee[1] - hip[1]
        L = math.hypot(dx, dy)
        p = [(hip[0] + dx * t - dy / L * q, hip[1] + dy * t + dx / L * q) for t, q in th]
        a.pair(p, "HGgd", bulge=1.2) if both else a.part(p, "HGgd", bulge=1.2)
    if f == 2:
        shin([(64 - x, y) for x, y in (knee, foot, toe)], False)
        shin([(48, 36), (49, 46), (50, 51)], False)
    else:
        shin([knee, foot, toe])
    m = a.body([(32, 45), (34.4, 46), (34, 53), (32, 56)], "Ggd")
    a.pair([(32.6, 53), (34.4, 54), (36.4, 58), (35.6, 62), (34.6, 61.4), (34.8, 58), (32.8, 56)], "Yb", bulge=1.0)                      # the claspers
    m = a.body([(32, 23), (35.4, 24), (36.8, 30), (36.6, 42), (35, 50), (32.6, 54), (32, 54)], "HGgd", bulge=0.9, cuts=(0.975, 0.70, 0.22))
    for q in ([(35.6, 27), (35.8, 40), (34, 51)],):
        a.line(q, "d", clip=m)
    for y in (31, 36, 41, 46):
        a.line([(34, y), (37, y + 2)], "d", clip=m)
    a.line([(32.5, 24), (32.5, 52)], "y")
    a.dots([(32, y) for y in range(26, 54)], "Y", both=False)
    if f == 2:
        a.legs([], "g", 0)
        thigh((29, 29), (15, 41), False)
        thigh(hip, (48, 35), False)
        for q in ([(54, 47), (55.4, 51), (54, 55)], [(46, 47), (44.6, 51), (46, 55)], [(57, 45), (58.6, 51), (57, 57)]):
            a.line(q, "w", both=False)
    else:
        thigh(hip, knee)
    m = a.body([(32, 14), (35.6, 14.6), (37, 19), (36, 24), (32, 26)], "HGgd", bulge=1.0, cuts=(0.96, 0.62, 0.2))
    a.dots([(x, y) for x in (31, 32) for y in range(14, 26)], "y", both=False)
    a.dots([(33, 21), (33, 22), (34, 22), (34, 23), (33, 23)], "b")
    m = a.body([(32, 6.4), (35, 7.4), (36.6, 11), (35, 14), (32, 14.6)], "HGg", bulge=1.0, cuts=(0.95, 0.5))
    a.dots([(x, y) for x in (31, 32) for y in range(9, 15)], "y", both=False)
    a.pair(ell(36, 9.8, 1.4, 1.8), "b")
    a.dots([(27, 9), (35, 9)], "w", both=False)
    d = (0, 1.4, 0)[f]
    q = [(33.6, 6.6), (37, 3), (45, 1.4 + d / 2), (54, 4 + d), (60, 13 + d), (62.4, 27), (62, 42), (58, 56 + d)] if f < 2 else \
        [(33.6, 6.6), (36, 3), (42, 1.4), (50, 2), (57, 6), (61.4, 14), (62.4, 24), (61.4, 33)]
    if f == 2:
        a.line(q, "b", smooth=True, both=False)
        a.line([(64 - x, y) for x, y in q[:-1] + [(62, 34), (60, 46), (55, 57)]], "b", smooth=True, both=False)
    else:
        a.line(q, "b", smooth=True)
    return a


def mid_oakcricket(f):
    a = Art(32)
    a.legs([[(17.6, 8), (22, 6), (24, 3)], [(18, 11), (23, 11), (26, 15)]], "d", f, out=None, amp=1)
    knee, foot = (24, 20 - f), (26.4, 28 - f)
    a.line([knee, foot], "d", smooth=False)
    a.line([(16.6, 26), (18, 28.4), (17.4, 30.4)], "Y", smooth=False)
    m = a.body([(16, 11), (18, 12), (18.6, 16), (18.2, 23), (16.6, 27), (16, 27)], "HGg", bulge=0.9, cuts=(0.96, 0.4))
    a.dots([(x, y) for x in (15, 16) for y in range(12, 27)], "y", both=False)
    a.dots([(18, 17), (18, 21)], "d")
    a.pair([(17.8, 13.6), (19, 13.4), (24.6, 19 - f), (24.4, 20.6 - f), (18.4, 16.4)], "HGg", bulge=1.2)
    a.body([(16, 7), (18, 7.4), (18.8, 9.6), (18, 11.8), (16, 12.6)], "HGg", cuts=(0.95, 0.4))
    a.body([(16, 3), (17.6, 3.6), (18.4, 5.4), (17.4, 7), (16, 7.4)], "HGg", cuts=(0.95, 0.4))
    a.dots([(x, y) for x in (15, 16) for y in range(5, 12)], "y", both=False)
    a.dots([(14, 10), (17, 10), (14, 11), (17, 11)], "b", both=False)
    a.dots([(18, 4), (18, 5)], "b")
    a.line([(17, 3), (19, 1.4), (24, 1.6), (28 + f, 6), (29.8, 14), (29.2, 24), (28, 28)], "b", smooth=True)
    return a


FIELD2["oakcricket"] = (["...nnn..", "..n...oG", ".n....kG", "n.....oy", "n....oGn", "n....oGy", "n....oGy", "n...ooGy", "n..oGoGy", ".noG.oGy",
                         ".n.o.oGy", ".n.o.oGy", "...o..oy", "......oy", ".....a..", ".....a.."],
                        ["..nnn...", ".n...noG", "n.....kG", "n.....oy", "n....oGn", "n....oGy", "n....oGy", "n..oooGy", "n.oGGoGy", ".n.o.oGy",
                         ".no..oGy", ".n.o.oGy", "...o..oy", "......oy", ".....a..", ".....a.."])
LEGS2["oakcricket"] = ("g", [(11, 4, 12, 3), (11, 6, 12, 6)])


# ==== the stream ======================================================================================================

# banded demoiselle, Calopteryx splendens, the male: a needle-thin body of metallic blue; a broad ink-blue band across
# the outer half of each wing that leaves the tip clear; eyes far apart on a wide head (a damselfly); thin black
# bristly legs; at rest the wings swept back. The show pose: his courtship, all four wings opened wide.
# https://british-dragonflies.org.uk/species/banded-demoiselle/
PAL2["demoiselle"] = dict(o=(20, 26, 56), k=(32, 40, 78), u=(38, 80, 156), b=(54, 132, 214), B=(124, 208, 246), g=(46, 156, 150), G=(126, 220, 178),
                          w=(248, 254, 246), s=(204, 232, 212), S=(138, 180, 176), i=(44, 62, 134), I=(76, 104, 190), t=(120, 84, 74))


def demo_wings(a, at1, d1, at2, d2, s=1.0, s2=None):
    fw = [(0, 0), (2, 4), (5.4, 14), (6.6, 23), (4.4, 32), (1, 34), (-3, 30), (-4.6, 21), (-3.4, 10), (-1.4, 3)]
    for sh_at, deg, k in ((at2, d2, s * 0.96), (at1, d1, s)):
        ms = a.pair(turn(fw, sh_at, deg, k), "ws", bulge=0.25, cuts=(0.80,))
        m = ms[0] | ms[1]
        for w in ms:
            a.rim(w, "S", 1.0, lambda x, y: True)
        T = lambda p: turn(p, sh_at, deg, k)
        for q in ([(0, 2), (1.6, 12)], [(0, 2), (-1.4, 12)], [(1, 29), (1, 33)]):
            a.line(T(q), "S", clip=m)
        a.mark(T([(8, 13), (2, 14.6), (-7, 12), (-7, 28), (0, 29.4), (8, 27)]), "i", m)
        for q in ([(1, 16), (1.6, 27)], [(3.8, 15), (4.6, 25)], [(-2, 15), (-2, 27)]):
            a.line(T(q), "I", clip=m)
        a.line(T([(2.2, 4), (5.2, 14), (6.2, 23), (5, 29)]), "g", clip=m)


def big_demoiselle(f):
    a = Art()
    L = [[(34, 14), (40, 10), (43, 5), (44, 3)], [(35, 16), (43, 14), (48, 11), (50, 9)], [(35, 18), (43, 19), (48, 23), (50, 25)]]
    a.legs(L if f < 2 else [[(34, 13), (39, 9), (41, 5), (42, 3)]], "k", 1 if f == 1 else 0, amp=1)
    a.line([(33, 6), (35, 3), (36, 1.6)], "k", smooth=False)
    def tail():
        a.pair([(32.5, 59), (33.6, 59), (34.4, 62.4), (33.6, 62.6)], "k", smooth=False)
        m = a.body([(32, 24), (34, 25), (33.7, 32), (33.6, 46), (34.2, 54), (34, 59.6), (32, 60)], "Bbbu", bulge=0.8, cuts=(0.90, 0.5, 0.2))
        a.dots([(31, y) for y in range(26, 58)], "B", both=False)
        for y in (27, 33, 39, 45, 51, 55):
            a.dots([(31, y), (32, y), (33, y), (30, y)], "k", both=False)
    if f < 2:
        tail()
        demo_wings(a, (34.6, 18), 21 + f * 5, (34.6, 21), 33 + f * 5, 0.98)
        a.dots([(x, y) for x in (31, 32) for y in range(26, 40)], "b", both=False)
        a.dots([(31, y) for y in range(26, 40) if a.p[y][30] in ("o", "s", "S", "w", "i", "I")], "B", both=False)
    else:
        demo_wings(a, (34.6, 16), 100, (34.6, 21), 66, 0.84)
        tail()
    m = a.body([(32, 10.4), (35, 11.4), (36.4, 15), (36, 20), (34.4, 24), (32, 25.6)], "Bbbu", bulge=1.0, cuts=(0.94, 0.5, 0.2))
    a.line([(33.6, 12), (34.4, 17), (33.6, 23)], "u", clip=m)
    a.dots([(31, y) for y in range(12, 25)], "k", both=False)
    a.dots([(29, 14), (29, 15), (29, 16)], "G", both=False)
    a.body([(32, 5), (35, 5.6), (36, 8), (34, 10), (32, 10.4)], "bu")
    a.dots([(31, 6), (32, 6)], "B", both=False)
    a.pair(ell(37, 7.6, 2.3, 2.6), "tk", bulge=1.2, cuts=(0.86,))
    a.dots([(25, 6), (37, 6)], "w", both=False)
    return a


def mid_demoiselle(f):
    a = Art(32)
    a.legs([[(17, 7), (20, 4), (21, 2)], [(18, 9), (23, 7), (25, 5)]], "k", 0, out=None)
    fw = [(0, 0), (2, 4), (3.2, 10), (2, 15.4), (-0.6, 16), (-2.2, 10), (-1.6, 4)]
    m = a.body([(16, 12), (17, 13), (17, 29), (16, 30)], "Bbu", cuts=(0.7, 0.2))
    for at, deg, k in (((17.4, 11), (34, 66)[f], (0.95, 0.88)[f]), ((17.4, 9), (18, 102)[f], (0.98, 0.76)[f])):
        ms = a.pair(turn(fw, at, deg, k), "s")
        for w in ms:
            a.rim(w, "S", 1.0, lambda x, y: x > 18 or f)
        a.mark(turn([(5, 6), (-4, 6), (-4, 12.6), (5, 12.6)], at, deg, k), "i", ms[0] | ms[1], smooth=False)
        a.line(turn([(0.6, 7), (0.6, 12)], at, deg, k), "I", clip=ms[0] | ms[1])
    a.dots([(x, y) for x in (15, 16) for y in range(13, 28)], "b", both=False)
    a.dots([(15, y) for y in range(13, 28)], "B", both=False)
    for y in (16, 20, 24):
        a.dots([(15, y), (16, y)], "k", both=False)
    a.body([(16, 5), (18, 6), (18.6, 9), (17.4, 12.4), (16, 13)], "Bbu", cuts=(0.9, 0.3))
    a.dots([(15, y) for y in range(6, 12)], "k", both=False)
    a.body([(16, 2.4), (18, 3), (17.4, 5), (16, 5.4)], "b")
    a.dots([(18, 3), (19, 3), (18, 4), (19, 4)], "k")
    a.dots([(12, 3)], "w", both=False)
    return a


FIELD2["demoiselle"] = (["....k...", ".....kob", ".....okb", "......ob", "......bb", "......ob", ".....osb", ".....osb", "....osob", "....oBob",
                         "...oBBob", "...oBBob", "...oBoob", "...osoob", "....o.ob", ".......B"],
                        ["....k...", ".....kob", "ooo..okb", "osBooobb", "osBBBsob", ".oBBBsbb", "..ooosob", "..ooosob", ".oBBBoob",
                         "oBBBo.ob", "osBo..ob", ".oo...ob", "......ob", "......ob", "......ob", ".......B"])
DOTS2["demoiselle"] = [(8, y, "B") for y in range(7, 15)]


# green drake, Ephemera danica: the largest mayfly: tall triangular wings with a net of brown veins and brown blotches,
# tiny hind wings; an ivory body with brown marks towards its end; three long tails; front legs held out before the
# head. At rest the wings stand shut and upright over the back, drawn a little from the side; the show pose spreads
# them. Eggs sunk among the gravel; a pale nymph with tusks and feathered gills laid over its back; the empty skin.
# https://en.wikipedia.org/wiki/Ephemera_danica
PAL2["mayfly"] = dict(o=(46, 38, 44), k=(70, 54, 52), n=(122, 84, 62), t=(182, 136, 88), T=(222, 186, 128), c=(252, 240, 200), w=(255, 255, 242),
                      s=(226, 232, 190), S=(158, 164, 124), g=(190, 206, 142), G=(150, 160, 164), K=(108, 116, 128), b=(150, 200, 226), l=(196, 206, 206))


def upright(a, W, far, near, hind, veins, cross, spots, lead):
    """A mayfly's wings, shut over the back and seen a little from the side: a sail, the far pair a step behind it."""
    for q, r in ((far, "g"), (hind, "sg"), (near, "ws")):
        m = a.part(W(q), r, bulge=0.25, **({"cuts": (0.80,)} if len(r) > 1 else {}))
        a.rim(m, "S", 1.0, lambda x, y: True)
    for q in veins:
        a.line(W(q), "S", clip=m, both=False)
    for q in cross:
        a.line(W(q), "S", clip=m, both=False, smooth=False)
    for x, y, r in spots:
        c = W([(x, y)])[0]
        a.mark(ell(c[0], c[1], r * 1.1, r), "n", m, both=False)
    a.line(W(lead), "t", clip=m, both=False)
    return m


def mayfly_body(a, f):
    m = a.body([(32, 25), (35, 26), (35, 36), (34, 45), (33.4, 49), (32, 49.6)], "wcTt", bulge=0.9, cuts=(0.95, 0.5, 0.2))
    for i, y in enumerate((28, 31.4, 34.8, 38.2, 41.6, 45)):
        a.line([(32, y + 0.6), (36, y - 0.4)], "t", clip=m, smooth=False)
        if i > 0:                                     # the marks grow towards the tail
            a.mark([(33, y + 1), (35.6, y + 0.6), (34.4, y + 3.4), (33, y + 2.6)], "n", m, smooth=False)
    m = a.body([(32, 12), (35.4, 13), (37, 18), (36, 23), (34, 26.4), (32, 27)], "cTtn", bulge=1.1, cuts=(0.96, 0.62, 0.2))
    a.line([(34, 14), (34.6, 19), (33.6, 25)], "n", clip=m)
    a.dots([(31, y) for y in range(14, 26)], "c", both=False)
    a.body([(32, 7.6), (34.6, 8.4), (35.4, 11), (34, 13), (32, 13.4)], "Ttn")
    a.pair(ell(35.4, 9.6, 1.8, 2.2), "nk", bulge=1.1, cuts=(0.88,))
    a.dots([(27, 8), (35, 8)], "w", both=False)
    a.line([(33, 7), (34, 5)], "n", smooth=False)


def big_mayfly(f):
    a = Art()
    st = f == 1
    if f < 2:                                        # at rest: the wings shut, upright; all six legs
        a.line([(33.4, 14), (37, 9), (36 + st, 4), (38 + st, 1.6)], "n", out="o", smooth=False)
        d = st * 1.4
        for q in ([(29, 20), (21, 19 - d), (16, 14 - d), (13, 13 - d)], [(29, 24), (21, 29 + d), (17, 37 + d), (14, 40 + d)],
                  [(35, 18), (43, 14 + d), (48, 8 + d), (51, 7 + d)], [(35, 26), (40, 40 - d), (46, 48 - d), (49, 50 - d)]):
            a.line(q, "T", out="o", both=False, smooth=False)
        a.line([(33, 47), (37, 54), (41 + st, 62)], "n", smooth=True)
        a.line([(32, 48), (32, 62)], "n", both=False)
        mayfly_body(a, f)
        W = lambda p: [(q[0] + 0.0, q[1] + (q[0] - 34) * 0.05 * st) + tuple(q[2:]) for q in p]
        near = [(33, 15, 1), (42, 16.4), (51, 20), (59, 26.4), (59, 30.4), (52, 36.4), (45, 38.6), (38, 34.6), (33, 26.6, 1)]
        upright(a, W, [(x + 1.6, y - 2) + tuple(r) for x, y, *r in near], near, [(33, 24, 1), (39, 31), (42.4, 38), (41, 42.4), (37, 41), (33, 33, 1)],
                ([(34, 17), (46, 21), (58, 28)], [(34, 19), (45, 25), (55, 33)], [(34, 21), (43, 28.4), (49, 36)], [(34, 23.6), (40, 30.4), (43, 37)]),
                ([(42, 16), (37, 34)], [(48, 18), (42, 38)], [(54, 22), (49, 38)]), ((44, 21.4, 1.5), (50, 24.4, 1.6), (45.6, 28, 1.5), (52, 30, 1.2), (39.4, 24, 1.1)),
                [(34, 15.6), (42, 17), (51, 20.8), (58, 26.4)])
        b = Art()
        b.paste(a, -6, 0)
        return b
    a.line([(34, 14), (39, 10), (40, 5), (43, 2)], "n", out="o", smooth=False)
    a.legs([[(35, 21), (43, 27), (51, 31), (54, 32)], [(35, 24), (40, 35), (43, 43), (45, 46)]], "T", 0, None, amp=1)
    a.line([(33, 46), (41, 53), (50, 60)], "n", smooth=True)
    a.line([(32, 48), (32, 62)], "n", both=False)
    fw = [(0, 0), (4, 3), (8, 13), (9, 25), (6, 32.4, 1), (0, 29), (-6, 21), (-8, 11), (-4, 3)]
    hw = [(0, 0), (3, 3), (4, 9), (1, 13), (-3, 10), (-3, 4)]
    at, deg, s = (35, 17), 96, 0.84
    glass(a, hw, (35, 23), 58, 1.0, ramp="sg", veins=([(0, 1), (0.6, 10)],))
    T = lambda p: turn(p, at, deg, s)
    ms = a.pair(T(fw), "ws", bulge=0.25, cuts=(0.80,))
    m = ms[0] | ms[1]
    for w in ms:
        a.rim(w, "S", 1.0, lambda x, y: True)
    for q in ([(0, 1), (5.4, 14), (6.4, 29)], [(0, 1), (3, 14), (3.4, 30)], [(0, 2), (0.4, 14), (0.6, 28)], [(0, 3), (-2.4, 13), (-2.6, 24)],
              [(-1, 3), (-5, 11), (-5.4, 18)]):
        a.line(T(q), "S", clip=m)
    for q in ([(8, 10), (-7, 12)], [(9, 17), (-7, 18)], [(9, 24), (-4, 24)]):
        a.line(T(q), "S", clip=m, smooth=False)
    for x, y, r in ((4.4, 12, 1.5), (1.6, 17.4, 1.6), (5.6, 20, 1.3), (-2.6, 14, 1.2), (6, 6.8, 0.9)):
        c = T([(x, y)])[0]
        a.mark(ell(c[0], c[1], r * 1.1, r), "n", m)
    a.line(T([(1, 1), (4.6, 5), (7.6, 13), (8.4, 24)]), "t", clip=m)
    mayfly_body(a, f)
    return a


def mid_mayfly(f):
    a = Art(32)
    a.line([(17, 7), (18.4, 4), (18 + f, 1)], "n", smooth=False)
    a.line([(16.6, 24), (19 + f * 2, 28), (21 + f * 4, 30)], "n", smooth=False)
    a.dots([(16, y) for y in range(24, 31)], "n", both=False)
    if f:
        a.legs([[(17.6, 10), (22, 10), (24, 7)], [(17.6, 13), (21, 18), (23, 22)]], "n", 0, out=None)
        fw = [(0, 0), (2.4, 2), (4.4, 8), (4.6, 14), (2.4, 16.6, 1), (-1.6, 13), (-4, 7), (-2, 1)]
        at, deg, k = (17.6, 9.4), 98, 0.84
        a.pair(turn([(0, 0), (2, 3), (0.6, 7), (-2, 4)], (17.6, 12), 60), "g")
        ms = a.pair(turn(fw, at, deg, k), "s")
        m = ms[0] | ms[1]
        for w in ms:
            a.rim(w, "S", 1.0, lambda x, y: x > 19)
        for q in ([(0, 1), (2.6, 8), (2.4, 14)], [(0, 1), (-0.4, 8), (0.4, 13)]):
            a.line(turn(q, at, deg, k), "S", clip=m)
        for x, y in ((2.4, 6.4), (0.4, 8.6), (3, 10)):
            c = turn([(x, y)], at, deg, k)[0]
            a.dots([(int(c[0]), int(c[1]))], "n")
    else:
        for q in ([(14, 10), (10, 9), (8, 6)], [(14, 13), (10, 16), (8, 20)], [(17, 9), (22, 7), (24, 4)], [(17, 14), (20, 21), (23, 25)]):
            a.line(q, "n", both=False, smooth=False)
    m = a.body([(16, 13), (17.8, 14), (17.6, 20), (16.8, 24.6), (16, 25)], "wcT", cuts=(0.8, 0.2))
    a.dots([(14, y) for y in (17, 19, 21, 23)] + [(17, y) for y in (17, 19, 21, 23)], "n", both=False)
    a.body([(16, 6), (18, 6.6), (18.8, 9.4), (17.6, 13), (16, 13.6)], "cTt", cuts=(0.94, 0.4))
    a.dots([(17, 8), (17, 9), (17, 10), (17, 11)], "n")
    a.body([(16, 3.6), (17.6, 4), (17.6, 6), (16, 6.6)], "T")
    a.dots([(18, 4), (18, 5)], "k")
    if not f:                                         # the wings shut over the back, a little from the side
        near = [(16.6, 7.6, 1), (21, 8.4), (26, 10.6), (30, 14), (29.6, 16), (25, 19), (21.4, 19.6), (18, 17), (16.6, 13, 1)]
        upright(a, lambda p: p, [(x + 0.6, y - 1) + tuple(r) for x, y, *r in near], near, [(16.6, 12, 1), (19.6, 16), (20.6, 20), (18.6, 21), (16.6, 17, 1)],
                ([(17, 9), (23, 11.6), (29, 15)], [(17, 11), (21, 15), (25, 18)]), (), (), [(17, 8), (21, 9), (26, 11), (30, 14)])
        a.dots([(22, 11), (25, 13), (22, 14), (26, 16)], "n", both=False)
    return a


FIELD2["mayfly"] = ([".....n....n.....", "......n..n......", "......okko......", "...n..ottooo....", "....n.ottoswoo..", ".....nottoswnso.", "......ottosswswo", "......oyyoswnso.",
                     ".....noyyosswo..", "....n.oyyooso...", "...n..oyyo.o....", "......onno.n....", "......oyyo..n...", ".......nn.......", "......nnn.......", ".....n.nn.n....."],
                    [".....n..", "......n.", ".....knt", "oooo..ot", "oswsooot", "owsnswot", ".oswswot", "..osnsoy", "...oosoy", ".....ooy",
                     "......ny", "......oy", "......ny", ".......n", ".....n..", "....n..."])
DOTS2["mayfly"] = [(7, 14, "n"), (8, 14, "n"), (7, 15, "n"), (8, 15, "n")]


def stage_mayfly(k):
    a = Art(32)
    if k == 0:                                        # eggs between the pebbles of the stream bed
        a.part([(2, 14), (6, 7), (15, 5), (25, 6), (30, 13), (30, 23), (24, 29), (10, 29.6), (3, 24)], "K", bulge=0.4)
        for x, y, rx, ry, c in ((8, 12, 5, 4, "lGK"), (19, 10.6, 5.6, 4.4, "TtnK"[:3]), (26, 18, 4.4, 4.6, "lGK"), (7, 21.6, 4.6, 4.6, "Ttn"),
                                (17, 24.6, 5.8, 4.2, "lGK"), (26, 26, 3.4, 2.6, "Ttn")):
            a.part(ell(x, y, rx, ry), c, bulge=1.0, cuts=(0.86, 0.36))
        for x, y in ((13, 14), (17, 13), (15, 17), (19, 16), (12, 19), (17, 20), (21, 19), (10, 16)):
            a.dots([(x, y), (x + 1, y)], "w", both=False)
            a.dots([(x, y + 1), (x + 1, y + 1)], "T", both=False)
        for x0, x1, y in ((3, 10, 2), (18, 27, 3), (12, 16, 1)):
            a.dots([(x, y) for x in range(x0, x1)], "b", both=False)
    elif k == 1:                                      # the nymph that digs
        a.legs([[(18.6, 9), (22, 6), (22, 3)], [(19, 11), (24, 11), (26, 14)], [(18.6, 13), (23, 16), (25, 20)]], "T", 0, None)
        for q in ([(16.6, 26), (18.6, 29), (19.6, 31)],):
            a.line(q, "t", smooth=False, out="o")
        a.line([(16, 26), (16, 31)], "t", smooth=False, both=False, out="o")
        a.pair([(17, 5), (18.4, 4), (18.4, 1, 1), (17.2, 2.4)], "Tt")                               # the tusks
        m = a.body([(16, 13), (18.6, 14), (18.8, 20), (17.6, 26), (16, 27)], "wcTt", bulge=0.9, cuts=(0.95, 0.5, 0.2))
        for i, y in enumerate((14.6, 16.8, 19, 21.2, 23.2)):                                        # the gills, laid back
            a.line([(17.4, y), (20.8 - i * 0.3, y + 1.4), (21.4 - i * 0.5, y + 4)], "G", r=0.7, smooth=False)
            a.line([(18, y), (20 - i * 0.3, y + 1)], "l", smooth=False)
        a.dots([(x, y) for x in (14, 17) for y in (21, 23, 25)], "n", both=False)
        a.body([(16, 7.6), (18.8, 8.4), (19.4, 11), (18.4, 14), (16, 14.6)], "wcTt", bulge=1.0, cuts=(0.96, 0.6, 0.2))
        a.pair([(16.6, 11), (18.6, 11.6), (18.4, 16), (17, 15.6)], "tn", bulge=0.8)
        a.body([(16, 3.6), (18.2, 4.2), (18.8, 6.4), (17.6, 8.4), (16, 8.8)], "cTt")
        a.pair(ell(18.6, 5.8, 1.2, 1.4), "k")
        a.line([(17.6, 4), (20.6, 2)], "t", smooth=False)
    else:                                             # on the water: the split skin, the winged one just out of it
        for x0, x1, y in ((1, 9, 27), (22, 31, 26), (3, 8, 18), (25, 30, 17), (24, 29, 30), (2, 6, 31)):
            a.dots([(x, y) for x in range(x0, x1)], "b", both=False)
        for q in ([(16.6, 28), (18, 31)],):
            a.line(q, "t", smooth=False)
        a.legs([[(18, 20), (21, 18), (22, 16)], [(18.6, 22), (22, 23), (23, 25)]], "t", 0, out=None)
        m = a.body([(16, 17), (18.6, 18), (19.4, 21), (18.6, 26), (17, 30), (16, 30)], "cTt", bulge=0.8, cuts=(0.86, 0.3))
        a.dots([(15, y) for y in range(18, 24)] + [(16, y) for y in range(18, 24)], "o", both=False)
        for y in (25, 27):
            a.line([(16, y + 0.4), (19, y - 0.4)], "t", clip=m)
        a.line([(16.6, 19), (18, 22), (19, 25)], "n", smooth=False)
        a.legs([[(17, 7), (20, 4), (20, 2)], [(17.6, 10), (21, 9), (23, 7)]], "n", 0, out=None)
        a.body([(16, 11), (17.8, 12), (17.4, 18), (16, 20)], "cT", cuts=(0.4,))
        a.dots([(17, 15), (17, 17)], "n")
        a.body([(16, 5.6), (18, 6.4), (18.4, 9), (17.4, 12), (16, 12.6)], "cTt", cuts=(0.94, 0.4))
        a.body([(16, 3), (17.6, 3.4), (17.6, 5.4), (16, 6)], "T")
        a.dots([(18, 4), (18, 3)], "k")
        near = [(16.8, 7.6, 1), (20.4, 8), (25, 9.6), (29, 12.4), (28.6, 14.4), (24.4, 17), (20.8, 17.6), (18, 15.4), (16.8, 12, 1)]
        upright(a, lambda p: p, [(x + 0.6, y - 1) + tuple(r) for x, y, *r in near], near, [(16.8, 11, 1), (19.4, 15), (20, 18.4), (18.4, 19), (16.8, 16, 1)],
                ([(17, 9), (23, 11), (28, 13.4)], [(17, 10.6), (21, 14), (24, 16.4)]), (), (), [(17, 8), (20.4, 8.6), (25, 10), (29, 12.6)])
        a.dots([(22, 10), (24, 12), (21, 13)], "n", both=False)
    return a


# cinnamon sedge, Limnephilus lunatus, a caddisfly: narrow cinnamon wings folded like a roof, longer than the body, a
# pale half-moon with a dark edge at the end of each; thread feelers as long as the wings, held forward; spurs on the
# shins; wide clear hind wings. Eggs in a clear jelly on a leaf above the water; the larva in a tube of leaf bits
# and sand; the tube closed for the pupa.
# https://www.naturespot.org/species/limnephilus-lunatus
PAL2["caddis"] = dict(o=(46, 28, 32), k=(74, 46, 42), n=(118, 72, 48), t=(172, 110, 62), T=(210, 152, 88), H=(238, 194, 126), c=(254, 236, 188),
                      s=(232, 226, 200), S=(176, 160, 132), w=(255, 254, 240), g=(104, 146, 84), l=(148, 186, 100), d=(66, 104, 66), b=(196, 226, 230),
                      G=(150, 148, 140))


def caddis_marks(a, T, m):
    for q in ([(1, 5), (2.4, 18), (1.4, 32)], [(3.6, 6), (5, 18), (4, 30)], [(-1.2, 8), (-0.6, 20), (-1, 32)]):
        a.line(T(q), "n", clip=m)
    a.mark(T([(4, 15), (7.4, 14), (7, 20), (3.6, 21)]), "H", m)
    a.mark(T([(1, 9), (3, 8.4), (3, 12), (1, 13)]), "H", m)
    a.mark(T([(7.6, 26), (4, 28), (2.4, 33), (4.6, 37), (8, 34)]), "k", m)        # the half-moon and its dark edge
    a.mark(T([(8, 27.4), (5, 29.4), (4, 32.6), (5.4, 35.4), (8, 33)]), "c", m)


def big_caddis(f):
    a = Art()
    a.legs([[(35, 17), (43, 13), (47, 8), (49, 6)], [(36, 21), (47, 22), (53, 28), (56, 31)], [(36, 25), (47, 36), (52, 47), (55, 51)]], "T",
           1 if f == 1 else 0, None, foot="t")
    if f == 0:
        a.dots([(50, 25), (50, 40), (52, 44)], "n")
    d = f * 2.0
    a.line([(33, 9), (37, 4), (45, 1.6 + d / 2), (54, 4 + d), (60.6, 12 + d)] if f < 2 else [(33, 9), (36, 4), (43, 1.6), (52, 2), (61, 4.6)], "n", smooth=True)
    if f == 2:
        hw = [(0, 0), (5, 5), (8.6, 15), (8, 25), (3, 29.4), (-4, 25), (-7.4, 15), (-5, 4)]
        glass(a, hw, (36, 26), 50, 0.92, veins=([(0, 1), (4, 13), (5, 26)], [(0, 1), (0, 14), (1, 28)], [(-1, 3), (-4, 14), (-3, 24)], [(4, 14), (0, 18)]))
        m = a.body([(32, 26), (36, 27), (36.4, 37), (34.6, 46), (32, 50)], "HTtn", bulge=0.9)
        for y in (31, 35, 39, 43):
            a.line([(32, y + 0.8), (37, y - 0.6)], "n", clip=m)
        fw = [(0, 0), (4.6, 3), (7, 14), (7.6, 26), (6, 35), (0.6, 37), (-2.4, 32), (-3, 18), (-2, 5)]
        T = lambda p: turn(p, (36, 19), 97, 0.72)
        m = np.logical_or(*a.pair(T(fw), "HTtn", bulge=0.5, cuts=(0.97, 0.6, 0.15)))
        caddis_marks(a, T, m)
    else:
        m = a.body([(32, 18), (37.6, 19), (41, 27), (42.6, 42), (42.4 + f, 54), (39.4 + f, 60.4), (34, 60.6 - f), (32, 57)], "HTtn", bulge=0.8,
                   cuts=(0.985, 0.62, 0.18))
        T = lambda p: [(34 + q[0] * 1.06, 21 + q[1] * 1.02) for q in p]
        caddis_marks(a, T, m)
        for x, y in ((34, 30), (36, 34), (38, 30), (39, 45), (36, 46), (34, 40), (35, 53), (38, 40)):
            a.dots([(x, y), (x, y + 1)], "k")
        seam(a, 32, 26, 57, "k")
    m = a.body([(32, 13), (36, 14), (38, 18), (37, 23), (34, 26), (32, 27)], "HTtn", bulge=1.0, cuts=(0.96, 0.55, 0.16))
    a.line([(34.6, 15), (35, 22)], "n", clip=m)
    a.dots([(31, y) for y in range(15, 26)], "k", both=False)
    a.body([(32, 7.6), (35, 8), (36.6, 11), (35, 14), (32, 14.4)], "HTtn", bulge=0.9, cuts=(0.95, 0.55, 0.15))
    a.pair(ell(36.4, 10.4, 1.7, 2.0), "k")
    a.dots([(26, 9), (36, 9)], "w", both=False)
    a.dots([(33, 9), (33, 10)], "c")
    return a


def mid_caddis(f):
    a = Art(32)
    a.legs([[(18, 9), (22, 6), (24, 3)], [(18.6, 12), (24, 13), (27, 16)], [(18.6, 14), (24, 20), (27, 26)]], "n", 0, out=None)
    a.line([(16.6, 5), (19, 1.6), (25, 1.6 + f * 0.4), (29, 6 - f * 2)], "n", smooth=True)
    if f:
        for w in a.pair([(17, 14), (23, 14), (28, 18), (27, 24), (21, 25), (17, 20)], "s", bulge=0.3):
            a.rim(w, "S", 1.0, lambda x, y: x > 19)
        a.line([(18, 15), (23, 18), (26, 22)], "S")
        a.body([(16, 13), (18, 14), (17.6, 21), (16, 25)], "Ttn", cuts=(0.85, 0.3))
        m = np.logical_or(*a.pair([(17.4, 9, 1), (23, 7), (29, 7), (30, 10), (28, 13.4), (22, 15), (17.4, 14, 1)], "HTt", bulge=0.5, cuts=(0.97, 0.3)))
        a.line([(18, 11), (27, 9.4)], "n", clip=m, smooth=False)
        a.dots([(28, 9), (28, 10), (28, 11), (27, 12)], "c")
        a.dots([(27, 9), (26, 10), (26, 11), (26, 12)], "k")
    else:
        m = a.body([(16, 9), (18.8, 9.6), (20.6, 14), (21.4, 22), (21, 28), (18, 30.4), (16, 29)], "HTtn", bulge=0.8, cuts=(0.985, 0.6, 0.15))
        a.line([(18, 12), (18.6, 20), (18, 28)], "n", clip=m)
        a.dots([(20, 23), (20, 24), (20, 25), (20, 26), (19, 24), (19, 25)], "c")
        a.dots([(19, 22), (20, 22), (18, 23), (18, 24), (18, 25), (19, 26), (19, 27), (20, 27)], "k")
        a.dots([(19, 15), (20, 15), (19, 16)], "H")
        seam(a, 16, 13, 29, "k")
    a.body([(16, 6.4), (18.4, 7), (19, 9.6), (17.6, 12), (16, 13)], "HTt", cuts=(0.95, 0.4))
    a.body([(16, 3.4), (17.8, 4), (18.2, 5.8), (17, 7), (16, 7.2)], "Tt", cuts=(0.6,))
    a.dots([(18, 5), (18, 4)], "k")
    return a


FIELD2["caddis"] = (["...nnn..", "..n..noo", ".....okt", ".....ott", "....ottt", "....ottt", "....ontt", "...ottnt", "...ottnt", "...otnnt",
                     "...onknt", "...owknt", "...oyknt", "...ooktt", "....oott", "......oo"],
                    ["...nnn..", "..n..noo", ".....okt", ".oooooot", "oyknttot", "owknttnt", "oyktttnt", ".ooootnt", "..osssot", ".ossssot",
                     ".osssoot", "..osooot", "...o.oot", "......ot", ".......o", ""])
DOTS2["caddis"] = [(7, y, "n") for y in range(6, 15)]


def stage_caddis(k):
    a = Art(32)
    if k == 0:                                        # the clear jelly with its rows of eggs, on a leaf over the water
        leaf(a, [(3, 13, 1), (10, 5), (20, 3), (30, 6, 1), (27, 15), (18, 21), (8, 20)], "lgd", "d",
             ([(4, 13), (16, 11), (29, 6)], [(10, 12), (13, 7)], [(18, 10.6), (21, 5)], [(11, 12), (13, 18)], [(18, 11), (21, 17)]))
        a.part(ell(16.4, 12, 7.2, 5.6, -10), "wbbS", bulge=0.8, cuts=(0.93, 0.5, 0.2))
        for x, y in ((12, 11), (15, 9), (18, 9), (21, 10), (12, 14), (15, 12), (18, 12), (21, 13), (14, 15), (17, 15), (20, 15)):
            a.dots([(x, y), (x + 1, y)], "t", both=False)
            a.dots([(x, y)], "H", both=False)
        a.dots([(12, 8), (13, 8), (11, 9)], "w", both=False)
        for x0, x1, y in ((2, 11, 27), (15, 28, 25), (8, 20, 30), (24, 30, 29)):
            a.dots([(x, y) for x in range(x0, x1)], "b", both=False)
    else:
        if k == 1:                                    # head and legs out of the tube
            a.legs([[(18, 6), (21, 4), (22, 1.6)], [(18.4, 8), (23, 7), (25, 4)], [(18.4, 10), (24, 11), (26, 9)]], "T", 0, None)
            m = a.body([(16, 7), (18.8, 7.6), (19, 13), (16, 13)], "Htn", cuts=(0.8, 0.2))
            a.line([(16, 9.6), (19.4, 9.6)], "k", clip=m)
            a.body([(16, 2), (18, 2.6), (18.8, 5), (18, 7.4), (16, 7.8)], "Ttn", cuts=(0.8, 0.2))
            a.dots([(15, 4), (16, 4), (15, 5), (16, 5), (14, 6), (17, 6)], "k", both=False)
        else:                                         # shut with a stone lid, fixed to a pebble
            a.part([(2, 26), (6, 21), (16, 19), (26, 21), (30.4, 26), (27, 30.6), (5, 30.6)], "sSG", bulge=0.8, cuts=(0.88, 0.4))
            a.line([(12, 25), (7, 27)], "w", smooth=False)
            a.line([(12, 21), (8, 24)], "w", smooth=False)
        m = a.body([(16, 11), (20, 11.4), (20.4, 16), (19.4, 26), (18.6, 30), (16, 30.4)], "Ttn", bulge=0.8, cuts=(0.86, 0.3)) if k == 1 else \
            a.body([(16, 3.4), (20, 3.8), (20.8, 9), (20, 19), (18.8, 25), (16, 25.4)], "Ttn", bulge=0.8, cuts=(0.86, 0.3))
        y0 = 11 if k == 1 else 4
        # bits of leaf laid on crosswise, sand between them
        for i, (x, y, w, c) in enumerate(((12, 1, 5, "l"), (16, 3, 4, "n"), (12, 5, 4, "H"), (15, 7, 5, "g"), (12, 9, 5, "n"), (17, 11, 3, "H"),
                                          (13, 13, 4, "l"), (16, 15, 3, "n"), (13, 17, 4, "g"))):
            q = a.mask([(x, y0 + y + (0.8 if i % 2 else 0)), (x + w, y0 + y + (0 if i % 2 else 0.8)), (x + w, y0 + y + 2), (x, y0 + y + 2)], False)
            a.fill(q, c, m)
        for x, y in ((13, 4), (18, 2), (14, 11), (17, 9), (15, 16), (18, 14), (12, 15)):
            a.dots([(x, y0 + y)], "c" if x % 2 else "k", both=False)
        if k == 2:
            a.part(ell(16, 4, 3.8, 2.6), "sSG", bulge=1.0, cuts=(0.8, 0.3))
            a.dots([(14, 4), (16, 5), (18, 4), (16, 3)], "k", both=False)
    return a


# great diving beetle, Dytiscus marginalis, the male: a smooth, streamlined oval, dark olive-brown, a yellow border round
# all four sides of the neck shield and down the edge of the smooth wing cases; yellow-brown legs, the hind ones
# oars with a fringe, round sucker pads on the front feet. The show pose: a full stroke, a silver bubble at the tail.
# https://en.wikipedia.org/wiki/Dytiscus_marginalis
PAL2["divingbeetle"] = dict(o=(28, 28, 36), k=(42, 42, 44), K=(64, 68, 56), h=(100, 108, 78), H=(178, 190, 140), Y=(252, 214, 104), y=(222, 164, 62),
                            u=(164, 104, 48), t=(206, 146, 76), w=(252, 254, 246), s=(200, 226, 232), S=(140, 178, 194), n=(104, 66, 44))


def oar(a, pts, core, hair, side=1, n=9, both=True):
    """A swimming leg: a thick line with a fringe of hairs behind it."""
    c = curve(pts, closed=False)
    m = a.stroke(c, 1.3)
    if both:
        m |= m[:, ::-1]
    for i in range(len(c) // 3, len(c) - 1, max(1, len(c) // (n + 4))):
        (x, y), (x2, y2) = c[i], c[i + 1]
        L = math.hypot(x2 - x, y2 - y) or 1
        nx, ny = -(y2 - y) / L * side, (x2 - x) / L * side
        a.line([(x, y), (x + nx * 4 + (x2 - x) / L * 2, y + ny * 4 + (y2 - y) / L * 2)], hair, both=both, smooth=False)
    a.ring(m, "o", None)
    a.fill(m, core)


def big_divingbeetle(f):
    a = Art()
    if f == 2:
        for x, y, r in ((32, 59.4, 2.4), (26.6, 60, 1.4), (37.4, 60, 1.5)):
            a.part(ell(x, y, r, r), "wsS", out="S", bulge=1.2)
    oars = ([(42, 38), (51, 37), (57, 43), (60, 51)], [(42, 38), (51, 40), (56, 47), (58, 55)], [(42, 36), (49, 33), (53, 31), (56, 28)])[f]
    oar(a, oars, "t", "u", side=(1, 1, 1)[f])
    a.line(oars[:2], "Y", smooth=False)
    st = f == 1
    a.legs([[(41, 17), (51, 16), (56, 11.4), (58, 8)], [(43, 27), (53, 27), (57, 31), (59, 33)]], "t", 1 if st else 0, 0.8)
    for sg in (0, 1):                                 # the round pads of the front feet
        d = 0 if not st else (-2 if sg == 0 else 2)
        x = 55.6 if sg == 0 else 64 - 55.6
        a.part(ell(x, 12 + d, 2.2, 2.2), "Ytu", bulge=1.0, cuts=(0.86, 0.3))
    a.line([(36, 8), (42, 5 + st), (48, 3 + st * 2)], "y", smooth=False, out="o")
    m = a.body([(32, 22), (43, 22), (47, 28), (48.6, 37), (46, 48), (40, 56.4), (34, 60), (32, 60.4)], "HhKk", bulge=0.9, cuts=(0.992, 0.82, 0.22))
    a.rim(m, "y", 2.2, lambda x, y: x > 40 and 22 < y < 52)
    a.rim(m, "Y", 1.4, lambda x, y: x > 41 and 23 < y < 46)
    for q in ([(37, 25), (38, 38), (35.4, 54)], [(41, 26), (42.4, 38), (39, 51)]):
        for i, (x, y) in enumerate(curve(q, closed=False)):
            if i % 3 == 0:
                a.dots([(int(x), int(y))], "k")
    seam(a, 32, 24, 60, "o", "h", 5, 4)
    a.dots([(22, 28), (21, 29), (21, 30), (20, 31), (20, 32)], "H", both=False)
    a.body([(32, 22), (35.4, 22), (32, 26.4, 1)], "Kk")
    m = a.body([(32, 11.6), (38.6, 12), (43, 16), (45.4, 21), (44.6, 23.2), (32, 23.6)], "Yyyu", bulge=0.7, cuts=(0.8, 0.5, 0.1))
    q = a.mask(a.half([(32, 13.6), (38, 14), (41.4, 17), (42.6, 21.4), (32, 21.8)]))
    a.shade(q, "hKk", 0.8, cuts=(0.9, 0.24))
    a.dots([(25, 15), (24, 16), (26, 15)], "H", both=False)
    m = a.body([(32, 4), (36.4, 4.6), (39.4, 8), (38.6, 12), (32, 12.8)], "hKk", bulge=0.9, cuts=(0.93, 0.3))
    a.mark([(32, 3), (36, 4), (36.6, 5.6), (32, 5.8)], "y", m)
    a.dots([(x, 8) for x in (30, 31, 32, 33)] + [(29, 7), (34, 7)], "n", both=False)
    a.pair(ell(38.2, 9.4, 1.6, 2.0), "k")
    a.dots([(25, 8), (38, 8)], "w", both=False)
    return a


def mid_divingbeetle(f):
    a = Art(32)
    q = ([(21, 18), (26, 18), (29, 22), (29.6, 26)], [(21, 18), (26, 15), (29, 12), (30, 10)])[f]
    m = a.stroke(q, 0.9)
    m |= m[:, ::-1]
    for (x, y), (u, v) in zip(((25, 19), (27, 20), (28, 22)) if not f else ((26, 16), (28, 14), (29, 12)),
                              ((24, 22), (26, 24), (27, 25)) if not f else ((27, 19), (29, 17), (30, 15))):
        a.line([(x, y), (u, v)], "u", smooth=False)
    a.ring(m)
    a.fill(m, "t")
    a.legs([[(20, 9), (24, 7), (26, 5)], [(22, 13), (27, 13), (29, 15)]], "u", 0, out=None)
    a.dots([(26, 4), (27, 4), (26, 5), (27, 5)], "t")
    a.line([(18, 4), (21, 2), (24, 1)], "y", smooth=False)
    m = a.body([(16, 10.6), (21.4, 10.8), (24, 15), (24, 20), (21, 26.6), (17.4, 30.4), (16, 30.6)], "HhKk", bulge=0.9, cuts=(0.992, 0.78, 0.2))
    a.rim(m, "Y", 1.0, lambda x, y: x > 20 and y < 25)
    seam(a, 16, 12, 30, "o")
    a.dots([(10, 14), (10, 15), (9, 16)], "H", both=False)
    a.body([(16, 5.4), (19.6, 5.8), (22.6, 10), (21.8, 11.4), (16, 11.6)], "Yy", bulge=0.7, cuts=(0.3,))
    a.shade(a.mask(a.half([(16, 6.6), (19, 7), (20.8, 10), (16, 10.4)])), "Kk", 0.8)
    a.body([(16, 2), (18.6, 2.6), (19.6, 4.6), (18.6, 6), (16, 6.2)], "hKk", cuts=(0.9, 0.3))
    a.dots([(15, 2), (16, 2)], "y", both=False)
    a.dots([(19, 4)], "k")
    return a


FIELD2["divingbeetle"] = (["......oo", ".....okk", "....oyyy", "...oyhkk", "...oyyyy", "...ooooo", "..oyhkkk", "..oykkkk", "tooykkkk", "ttoykkkk",
                           "t.oykkkk", "t..oykkk", "...oykkk", "....okkk", ".....okk", "......oo"],
                          ["......oo", ".....okk", "....oyyy", "...oyhkk", "t..oyyyy", "tt.ooooo", ".toyhkkk", "..oykkkk", "..oykkkk", "..oykkkk",
                           "..oykkkk", "...oykkk", "...oykkk", "....okkk", ".....okk", "......oo"])
LEGS2["divingbeetle"] = ("t", [(12, 3, 13, 2)])
DOTS2["divingbeetle"] = [(7, y, "o") for y in range(6, 14)] + [(5, 7, "s")]

# water scorpion, Nepa cinerea: a flat leaf-shaped, mud-brown body; the front legs are a pair of grabbing arms that fold
# like pocket knives; a tiny head with small black eyes; a thin breathing tube at the tail, half as long as the body. The show pose: the
# arms wide and the wings lifted, and the red abdomen shows.
# https://en.wikipedia.org/wiki/Nepa_cinerea
PAL2["waterscorpion"] = dict(o=(40, 28, 34), k=(58, 42, 42), d=(84, 62, 52), t=(120, 90, 68), T=(154, 122, 88), H=(190, 162, 120), R=(240, 104, 62),
                             r=(200, 66, 50), D=(146, 44, 48), w=(252, 250, 234), s=(226, 206, 188), S=(180, 150, 136))


def big_waterscorpion(f):
    a = Art()
    k = 0.80                                          # the body smaller, to leave room for the breathing tube: half as long again
    Q = zoom(k, 2, dy=0.6)
    a.legs([[Q([(40, 28)])[0], (46, 23), (54, 27), (58, 30)], [Q([(40, 34)])[0], (46, 34), (51, 43), (54, 48)]], "t", 1 if f == 1 else 0, 0.7, foot="d")
    y1 = Q([(32, 50)])[0][1]
    m = a.mask([(30.99, y1), (33.01, y1), (33.01, 63), (30.99, 63)], False)              # the tube: two half pipes laid together
    a.ring(m)
    a.fill(m, "t")
    a.dots([(32, y) for y in range(int(y1), 63)], "d", both=False)
    # the arms: a thick thigh forward, the shin folded back against it like a blade
    arm, shin = (([(38, 16), (46, 14), (49, 7)], [(49, 7), (45, 3), (41, 4)]), ([(38, 16), (47, 15), (50, 8)], [(50, 8), (45, 4), (42, 6)]),
                 ([(38, 16), (51, 16), (59, 8)], [(59, 8), (56, 3), (50, 2)]))[f]
    m = a.stroke(Q(shin), 0.7)
    m |= m[:, ::-1]
    a.ring(m)
    a.fill(m, "d")
    c = curve(Q(arm), closed=False)
    m = a.stroke(c[8:], 1.7) | a.stroke(c, 1.1)
    m |= m[:, ::-1]
    a.ring(m)
    a.shade(m, "HTtd", 1.0, cuts=(0.95, 0.6, 0.2))
    a.line([(c[10][0] + 1, c[10][1] - 1.4), (c[-1][0] - 1, c[-1][1] + 1)], "d", smooth=False)
    dot = lambda x, y: (int(Q([(x + 0.5, 0)])[0][0]), int(Q([(0, y + 0.5)])[0][1]))
    if f == 2:
        w = [(0, 0), (5, 4), (8, 14), (7, 24), (1, 28), (-5, 23), (-6, 11)]
        glass(a, w, Q([(39, 27)])[0], 62, 0.86, veins=([(0, 0), (4, 12), (4, 24)], [(0, 0), (0, 13), (0, 26)], [(-1, 8), (-3, 20)]))
        m = a.body(Q([(32, 26), (39, 27), (42.6, 34), (41.6, 43), (37, 50), (32, 53)]), "RRrD", bulge=0.8, cuts=(0.9, 0.6, 0.2))
        for y in (32, 36.4, 40.8, 45):
            a.line(Q([(32, y + 0.8), (37, y), (43, y - 1.6)]), "D", clip=m)
        a.rim(m, "k", 1.0, lambda x, y: x > 36)
        wing = [(-1.6, 0), (6, 0), (10, 5), (11, 15), (8.4, 24), (2.6, 29), (-1.6, 27)]
        T = lambda p: turn(p, Q([(39, 24)])[0], 104, 0.70)
        ms = a.pair(T(wing), "HTtd", bulge=0.6, cuts=(0.95, 0.55, 0.15))
        for q in ([(1, 3), (2, 15), (1, 26)], [(6, 3), (7, 14), (4, 24)]):
            a.line(T(q), "d", clip=ms[0] | ms[1])
    else:
        a.body(Q([(32, 26), (40, 27), (44.4, 33), (44, 42), (39, 49.6), (33.6, 53), (32, 53)]), "td", out="o")
        m = a.body(Q([(32, 25), (40, 25.6), (43, 31), (42.8, 41), (38, 48.6), (33.4, 52), (32, 52)]), "HTtd", bulge=0.55, cuts=(0.96, 0.5, 0.12))
        a.line(Q([(38, 27), (39, 34), (34, 43)]), "d", clip=m)                       # the leathery part ends, the membrane begins
        a.line(Q([(32.6, 38), (36, 42), (42, 41)]), "k", clip=m)
        a.line(Q([(32.6, 44), (36, 45), (38, 47)]), "d", clip=m)
        a.line(Q([(35, 27), (35.6, 36)]), "d", clip=m)
        a.dots([dot(x, y) for x, y in ((41, 31), (41, 36), (34, 32), (40, 44))], "d")
        a.dots([dot(x, y) for x, y in ((24, 28), (23, 30), (22, 33), (28, 47))], "H", both=False)
        a.line(Q([(32, 38), (36, 49)]), "k", both=False, clip=m)
    a.body(Q([(32, 24.6), (36.6, 25), (35, 31), (32, 34.6, 1)]), "Ttd", bulge=0.7)
    m = a.body(Q([(32, 11.6), (37, 11), (40.4, 14), (41.6, 20), (41.6, 25.4), (36, 26), (32, 26.4)]), "HTtd", bulge=0.6, cuts=(0.95, 0.5, 0.12))
    a.line(Q([(35, 13), (36, 24)]), "d", clip=m)
    a.line(Q([(33, 21.6), (41, 20.6)]), "d", clip=m)
    a.mark(ell(*Q([(38.6, 17)])[0], 1.0, 1.5), "d", m)
    a.dots([(31, y) for y in range(dot(0, 13)[1], dot(0, 24)[1])], "d", both=False)
    a.body(Q([(32, 5), (33.6, 6), (35.4, 9), (34.6, 12), (32, 12.6)]), "Ttd", bulge=0.9)
    a.pair(ell(*Q([(35.4, 9.4)])[0], 1.1, 1.3), "k")
    a.dots([dot(28, 8)], "w", both=False)
    return a


def mid_waterscorpion(f):
    a = Art(32)
    Q = zoom(0.82, 2, 32, 0.4)
    a.legs([[(19, 12), (24, 10.6), (28, 13), (29, 15)], [(19, 14), (23, 17), (26, 23)]], "d", f, out=None, amp=1)
    a.dots([(x, y) for x in (14, 17) for y in range(21, 32)] + [(15, 31), (16, 31)], "o", both=False)
    a.dots([(15, y) for y in range(21, 31)], "t", both=False)
    a.dots([(16, y) for y in range(21, 31)], "d", both=False)
    for q, r, c in (([(24.6, 4 - f * 0.4), (22, 1.6), (20, 2)], 0.0, "d"), ([(19, 8), (23, 7.4), (24.6, 4)], 0.7, "T")):
        a.line(Q(q), c, r=r, smooth=False, out="o")
    a.body(Q([(16, 13), (20, 13.4), (22.4, 17), (22, 21), (19, 25), (16, 27)]), "d")
    m = a.body(Q([(16, 12.6), (20, 13), (21.6, 16), (21.2, 21), (18.4, 25), (16, 26.4)]), "HTtd", bulge=0.6, cuts=(0.94, 0.4, 0.1))
    a.line(Q([(16, 19), (18, 21), (21, 20.4)]), "k", clip=m, smooth=False)
    a.line(Q([(19, 14), (19.4, 18)]), "d", clip=m, smooth=False)
    a.body(Q([(16, 12.4), (18.4, 12.6), (16, 17.4)]), "td")
    a.body(Q([(16, 6), (18.6, 5.6), (20.6, 8), (20.8, 12.4), (16, 13)]), "HTtd", bulge=0.6, cuts=(0.94, 0.4, 0.1))
    a.dots([(17, 8), (17, 9), (18, 9)], "d")
    a.body(Q([(16, 2.6), (17.2, 3.4), (17.4, 5.4), (16, 6)]), "t")
    a.dots([(17, 4)], "k")
    return a


FIELD2["waterscorpion"] = (["...no...", "..no....", "..no..on", "...ntook", "....oott", "....ottn", "....oooo", "...oottn", "...ottot", "...otnno", "....otno", ".....oon",
                            ".......n", ".......n", ".......n", ".......n"],
                           ["...no...", "...no...", "..no..on", "...ntook", "....oott", "....ottn", "....oooo", "...oottn", "...ottot", "...otnno", "....otno", ".....oon",
                            ".......n", ".......n", ".......n", ".......n"])
LEGS2["waterscorpion"] = ("n", [(12, 7, 13, 8), (12, 10, 13, 11)])


# common backswimmer, Notonecta glauca: a boat-shaped body, straw-coloured wings with dark flecks along the edge, a big
# black triangle between their bases, large red-brown eyes, and two very long fringed oars held straight out. It swims on
# its back, so we see the dark keel of the belly between two silver films of air; the show pose turns the back up.
# https://en.wikipedia.org/wiki/Notonecta_glauca
PAL2["backswimmer"] = dict(o=(36, 30, 42), k=(52, 44, 54), K=(80, 72, 80), t=(150, 116, 74), T=(204, 172, 112), c=(238, 216, 156), H=(255, 246, 210),
                           R=(192, 82, 62), r=(136, 50, 52), w=(252, 254, 250), s=(206, 226, 234), S=(142, 170, 188), g=(136, 146, 94), G=(178, 186, 124))


def big_backswimmer(f):
    a = Art()
    oars = ([(38, 33), (47, 33), (54, 28), (59, 20)], [(38, 33), (47, 36), (54, 34), (58.4, 29)], [(38, 34), (48, 40), (56, 43), (60, 50)])[f]
    oar(a, oars, "T", "t", side=1, n=8)
    if f < 2:                                        # as it swims: on its back, we look at the belly
        e = f * 1.4
        a.legs([[(35, 18), (42, 14), (47, 8 + e), (48, 5 + e)], [(35, 24), (44, 22), (49, 17 + e), (51, 15 + e)]], "T", 0, 0.7)
        m = a.body([(32, 9), (37, 11), (40.6, 17), (41.4, 30), (39.6, 44), (36, 56), (33, 61.6), (32, 61.6)], "wsS", bulge=0.8, cuts=(0.62, 0.3))
        for x, y in ((25, 24), (24, 31), (25, 38), (26, 46), (38, 27), (38, 36), (37, 46), (28, 52)):
            a.dots([(x, y), (x, y + 1)], "w", both=False)
        a.rim(m, "S", 1.0, lambda x, y: y > 24)
        m = a.body([(32, 25), (36.4, 26), (37, 36), (35.4, 48), (33, 58), (32, 59)], "Kkk", bulge=0.9, cuts=(0.88, 0.4))
        a.line([(32, 28), (32, 57)], "t", both=False)                                   # the keel with its fringe of hairs
        a.line([(31, 28), (31, 57)], "o", both=False)
        for y in (32, 37, 42, 47, 52):
            a.line([(33, y + 0.6), (37, y - 1)], "o", clip=m, smooth=False)
        a.body([(32, 12), (36.6, 13), (37.4, 18), (36, 25), (32, 27)], "TtK", bulge=0.9, cuts=(0.84, 0.3))
        a.line([(33, 15), (33.6, 24)], "K", smooth=False)
        for q in ([(33.4, 17), (39, 15)], [(33.4, 22), (39.4, 22)], [(33.6, 27), (39, 32)]):             # the hips of the three pairs
            a.line(q, "T", r=1.0, smooth=False, out="o")
        a.body([(32, 3.4), (36, 4), (38.4, 8), (37, 12.4), (32, 13.4)], "GgK", bulge=0.8, cuts=(0.84, 0.3))
        a.pair([(35, 4.6), (38.4, 5), (40, 8.6), (38.6, 12.4), (36.4, 11), (36.6, 8)], "Rr", bulge=1.1)
        a.pair([(32.4, 7), (33.8, 7), (33.4, 14), (32.4, 16)], "tK", bulge=0.8)          # the beak
        a.dots([(25, 6), (38, 6)], "w", both=False)
        return a
    a.legs([[(38, 16), (45, 13), (49, 8), (50, 6)], [(39, 24), (47, 23), (51, 19), (53, 16)]], "T", 0, 0.7, amp=1)
    m = a.body([(32, 21), (39, 21), (42, 26), (42, 38), (39.4, 49), (36, 58), (33, 61.6), (32, 61.6)], "HcTt", bulge=0.95, cuts=(0.94, 0.62, 0.18))
    a.rim(m, "S", 2.2, lambda x, y: y > 25)                                              # the film of air shines at the sides
    a.rim(m, "s", 1.0, lambda x, y: y > 25)
    a.dots([(23, y) for y in range(28, 34)] + [(23, 36), (23, 37), (24, 42), (25, 47), (27, 53)], "w", both=False)
    for x, y in ((39, 28), (39, 31), (39, 34), (38, 38), (38, 41), (37, 45), (36, 49)):
        a.dots([(x, y), (x, y + 1)], "k")
    a.line([(36.4, 24), (37, 34), (35, 44)], "t", clip=m)
    a.line([(32.6, 45), (36, 44.6), (39, 41)], "K", clip=m)
    a.line([(32, 36), (34, 46), (33, 60)], "t", clip=m)
    seam(a, 32, 36, 61, "o")
    a.body([(32, 20.6), (38.4, 21), (36, 29), (32, 37.4, 1)], "Kkk", bulge=0.9, cuts=(0.92, 0.4))
    a.dots([(29, 23), (28, 23), (29, 24)], "K", both=False)
    m = a.body([(32, 11), (37.6, 11.4), (40.6, 15), (41, 20.6), (36, 21.8), (32, 22)], "HcTt", bulge=0.8, cuts=(0.94, 0.6, 0.16))
    a.mark([(16, 18), (32, 19.4), (48, 18), (48, 24), (16, 24)], "K", m, smooth=False)
    a.body([(32, 3.6), (36, 4.2), (38, 8), (37, 11.4), (32, 12.4)], "GGg", bulge=0.8, cuts=(0.95, 0.5))
    a.pair([(34.6, 5), (38, 4.8), (40.4, 8.4), (39.6, 13), (36.8, 12.6), (35, 9)], "Rrr", bulge=1.1, cuts=(0.8, 0.3))
    a.dots([(26, 7), (25, 7), (38, 7)], "w", both=False)
    return a


def mid_backswimmer(f):
    a = Art(32)
    q = ([(19, 16), (24, 16), (27, 13), (29.4, 9)], [(19, 16), (24, 18), (28, 18), (30, 21)])[f]
    m = a.stroke(q, 0.8)
    m |= m[:, ::-1]
    for (x, y), (u, v) in zip(((25, 15), (27, 13), (28, 11)) if not f else ((25, 18), (27, 18), (28, 19)),
                              ((27, 18), (29, 16), (30, 13)) if not f else ((25, 21), (27, 21), (28, 22))):
        a.line([(x, y), (u, v)], "t", smooth=False)
    a.ring(m)
    a.fill(m, "T")
    a.legs([[(19, 8), (23, 6), (24, 3)], [(20, 11), (24, 11), (26, 8)]], "t", 0, out=None)
    a.body([(16, 5), (19, 5.8), (20.8, 10), (20.8, 19), (18.4, 27), (16.6, 30.8), (16, 30.8)], "wsS", bulge=0.8, cuts=(0.62, 0.3))      # belly up
    a.dots([(12, 13), (12, 14), (12, 18), (13, 23)], "w", both=False)
    a.body([(16, 13), (18, 13.4), (18.2, 19), (17, 27), (16, 28)], "Kk", cuts=(0.7,), out=None)
    a.dots([(16, y) for y in range(14, 28)], "t", both=False)
    a.dots([(15, y) for y in range(14, 28)], "o", both=False)
    a.body([(16, 6), (18.4, 6.6), (18.4, 11), (17.4, 13), (16, 13.4)], "Tt", cuts=(0.7,), out=None)
    for y in (8, 11, 14):
        a.dots([(18, y), (19, y + (y == 14))], "t")
    a.dots([(17, 9), (17, 10), (17, 12)], "K")
    a.body([(16, 1.8), (18.4, 2.2), (18.8, 5), (16, 6.2)], "Gg")
    a.dots([(18, 3), (19, 3), (18, 4), (19, 4), (19, 5), (18, 5)], "R")
    a.dots([(19, 5), (18, 5)], "r")
    a.dots([(16, y) for y in range(4, 8)], "K")
    a.dots([(12, 3)], "w", both=False)
    return a


FIELD2["backswimmer"] = ([".....ooo", "....orhh", "....orhh", "....oott", "....osnt", "t...osnt", ".t..oskk", "..ttoskn", "....oskn", "....oskn",
                          "....oskn", "....oskn", ".....osn", ".....osk", "......oo", ""],
                         [".....ooo", "....orhh", "....orhh", "....oott", "....osnt", "....osnt", "....oskk", "..ttoskn", ".t..oskn", "t...oskn",
                          "....oskn", "....oskn", ".....osn", ".....osk", "......oo", ""])
LEGS2["backswimmer"] = ("n", [(12, 4, 13, 3)])


# large stonefly, Dinocras cephalotes, a female: long and flat; the head and the neck shield nearly black, the shield of
# one colour (a yellow shield with a dark line down the middle is the other large one, Perla bipunctata); the rest of the
# body and the legs red-brown; smoky, strongly veined wings laid flat one over the other, longer than the body; two long
# tails, two long feelers. The show pose: the wings spread, the hind pair broad like a fan.
# http://iberfauna.mncn.csic.es/showficha.aspx?rank=T&idtax=26031
PAL2["stonefly"] = dict(o=(34, 26, 34), k=(52, 40, 46), K=(80, 62, 62), h=(124, 102, 94), n=(98, 66, 54), Y=(206, 136, 88), y=(172, 102, 66), u=(138, 80, 58),
                        w=(255, 252, 232), s=(206, 196, 164), S=(140, 124, 104), G=(176, 164, 134), g=(116, 102, 88))


def big_stonefly(f):
    a = Art()
    d = f == 1
    a.legs([[(36, 17), (45, 14), (50, 8), (52, 5)], [(37, 23), (48, 24), (54, 31), (57, 34)], [(37, 27), (47, 37), (52, 47), (55, 51)]], "u",
           1 if d else 0, 0.9, foot="n")
    a.line([(34, 5.4), (39, 2.4), (47, 1.4 + d / 2), (55, 3 + d), (61.4, 7 + d * 2)], "n", smooth=True)
    a.line([(33, 52), (35, 58), (38 + d, 62.4)] if f < 2 else [(33, 50), (37, 57), (42, 62)], "n", smooth=True, out="o")
    fw = [(0, 0), (4, 3), (6.6, 14), (7, 26), (5, 35), (0, 38), (-4, 34), (-4.6, 20), (-3, 6)]
    if f == 2:
        hw = [(0, 0), (5, 4), (8, 14), (8, 25), (4, 31), (-4, 28), (-10, 20), (-11, 9), (-6, 1)]
        m = glass(a, hw, (36, 27), 58, 0.84, veins=([(0, 1), (4, 13), (5, 28)], [(0, 1), (0, 14), (0, 29)], [(-1, 3), (-5, 14), (-6, 25)], [(-2, 3), (-9, 10)],
                                                    [(6.4, 9), (2, 10)], [(7.6, 16), (0, 17)], [(7.6, 22), (0, 23)]))
        m = a.body([(32, 26), (36, 27), (36.4, 38), (35, 48), (32, 52)], "Yyu", bulge=0.9, cuts=(0.8, 0.25))
        for y in (31, 35, 39, 43, 47):
            a.line([(32, y + 0.6), (37, y - 0.6)], "n", clip=m)
        a.dots([(x, y) for x in (31, 32) for y in range(29, 49)], "u", both=False)
        T = lambda p: turn(p, (36.4, 20), 98, 0.68)
        m = np.logical_or(*a.pair(T(fw), "GG", bulge=0.3, cuts=(0.5,)))
    else:
        # flat, one over the other: the left wing lies on top
        m = a.part([(33.4 + q[0] + q[1] * 0.02 * (1 + 2 * d), 21.6 + q[1] * 1.0) for q in fw], "sGg", bulge=0.4, cuts=(0.86, 0.3))
        mr = m
        ml = a.part([(30.6 - q[0] - q[1] * 0.02 * (1 + 2 * d), 21 + q[1] * 1.0) for q in fw], "sGg", bulge=0.4, cuts=(0.86, 0.3))
        for sg, mm in ((1, mr & ~ml), (-1, ml)):
            U = (lambda p: [(33.4 + q[0] + q[1] * 0.02 * (1 + 2 * d), 21.6 + q[1]) for q in p]) if sg > 0 else \
                (lambda p: [(30.6 - q[0] - q[1] * 0.02 * (1 + 2 * d), 21 + q[1]) for q in p])
            mm = only(a, mm, "sGg")                   # never over the outline between the two
            for q in ([(0, 1), (4, 14), (4.6, 26), (3, 36)], [(0, 1), (1.6, 14), (1.4, 37)], [(-1, 3), (-1.4, 18), (-1.6, 35)], [(5, 4), (6, 16), (6, 28)]):
                a.line(U(q), "S", clip=mm, both=False)
            for y in (7, 11, 15, 19, 23, 27, 31):
                a.line(U([(6.8, y - 1), (4.4, y)]), "S", clip=mm, both=False, smooth=False)
                a.line(U([(1.6, y + 1), (-1.4, y + 2)]), "S", clip=mm, both=False, smooth=False)
            a.line(U([(1, 1), (4.6, 5), (6.6, 15), (6.8, 26)]), "n", clip=mm, both=False)
    if f == 2:
        for q in ([(0, 1), (4, 14), (4.6, 26), (3, 36)], [(0, 1), (1.6, 14), (1.4, 37)], [(-1, 3), (-1.4, 18), (-1.6, 35)]):
            a.line(T(q), "S", clip=m)
        for y in (8, 14, 20, 26, 32):
            a.line(T([(6.8, y - 1), (-4, y + 2)]), "S", clip=m, smooth=False)
        a.line(T([(1, 1), (4.6, 5), (6.6, 15), (6.8, 26)]), "n", clip=m)
    m = a.body([(32, 19), (36.6, 19.4), (38, 23), (36.6, 27.6), (32, 28.6)], "yun", bulge=0.9, cuts=(0.9, 0.3))
    a.dots([(31, 21), (32, 21), (31, 22), (32, 22), (31, 23), (32, 23)], "y", both=False)
    m = a.body([(32, 12.4), (38, 12), (39.4, 15), (38, 19), (32, 20)], "hKkk", bulge=0.6, cuts=(0.95, 0.5, 0.15))
    a.rim(m, "k", 1.0, lambda x, y: y > 17 or y < 13)
    a.dots([(34, 14), (34, 15), (35, 16), (35, 17)], "k")
    m = a.body([(32, 3.6), (35, 4), (38, 7), (38, 10.6), (35.4, 12.6), (32, 13)], "hKkk", bulge=0.7, cuts=(0.95, 0.5, 0.15))
    a.dots([(33, 10), (34, 11)], "u")
    a.dots([(31, 11), (32, 11)], "u", both=False)
    a.pair(ell(37.6, 8.8, 1.3, 1.8), "o")
    a.dots([(26, 7), (38, 8)], "w", both=False)
    return a


def mid_stonefly(f):
    a = Art(32)
    a.legs([[(18, 8), (23, 6), (25, 3)], [(18.6, 11), (24, 12), (28, 16)], [(18.6, 13), (23, 18), (26, 25)]], "u", 0, out=None)
    a.line([(17, 3), (20, 1.4), (25, 1.6), (29, 4)], "n", smooth=False)
    a.line([(17, 26), (18, 29), (19 + f * 2, 30.6)], "n", smooth=False)
    if f:
        for w in a.pair([(17, 14), (23, 13.6), (28, 17), (28, 22), (23, 25), (18, 21)], "s", bulge=0.3):
            a.rim(w, "S", 1.0, lambda x, y: x > 18)
        for q in ([(18, 15), (27, 19)], [(18, 16), (23, 23)], [(23, 14), (22, 23)]):
            a.line(q, "S", smooth=False)
        m = a.body([(16, 13), (18.2, 14), (18, 22), (16, 26)], "Yyu", cuts=(0.7, 0.2))
        a.dots([(x, y) for x in (15, 16) for y in range(15, 24, 2)], "n", both=False)
        m = np.logical_or(*a.pair([(18, 9.6, 1), (24, 7), (29.6, 6), (30.4, 9), (28, 12.4), (22, 14), (18, 13.6, 1)], "G"))
        a.line([(19, 11), (29, 8.6)], "S", clip=m, smooth=False)
        for x in (22, 25, 28):
            a.line([(x, 6), (x, 14)], "S", clip=m, smooth=False)
    else:
        m = a.body([(16, 10.6), (19.4, 11), (20.6, 16), (20.6, 24), (18.6, 28.4), (16, 28.8)], "sGg", bulge=0.6, cuts=(0.9, 0.3))
        for q in ([(18, 12), (18.6, 20), (18, 28)], [(16, 14), (16, 28)]):
            a.line(q, "S", clip=m, both=False if q[0][0] == 16 else True)
        for y in (15, 18, 21, 24):
            a.dots([(19, y), (17, y + 1)], "S")
        a.rim(m, "n", 1.0, lambda x, y: y < 22 and x > 19)
        a.line([(17, 13), (18, 20), (17, 28)], "o", both=False, clip=m, smooth=False)
    a.body([(16, 9.6), (18.6, 10), (18, 13.4), (16, 14)], "yu")
    m = a.body([(16, 6.4), (19, 6.2), (19.6, 8), (18.8, 9.8), (16, 10.4)], "hKk", bulge=0.7, cuts=(0.9, 0.3))
    a.body([(16, 2), (18, 2.4), (19, 4.4), (17.8, 6.2), (16, 6.6)], "hKk", bulge=0.7, cuts=(0.9, 0.3))
    a.dots([(15, 5), (16, 5)], "u", both=False)
    a.dots([(18, 4), (19, 4)], "o")
    return a


FIELD2["stonefly"] = (["...nn...", ".....noo", "....oknk", ".....okk", "....okkk", "....okkk", ".....ooo", "....otsk", "....osts", "....otst",
                       "....osts", "....otst", "....osts", ".....ots", ".....noo", "....n..."],
                      ["...nn...", ".....noo", "....oknk", ".....okk", ".ooookkk", "ohshsokk", ".ohshsoo", "..oosonn", ".ossston", ".otsston",
                       "..osston", "...oo.on", "......on", "......oo", ".....n..", "....n..."])
LEGS2["stonefly"] = ("n", [(12, 6, 13, 7), (12, 10, 13, 12)])
DOTS2["stonefly"] = [(8, y, "n") for y in range(7, 13)]

# common whirligig, Gyrinus substriatus: a small glossy black oval that shines like steel, rows of fine points on the wing
# cases; long thin orange front legs, the other four short flat orange paddles; the eyes are cut in two, one half
# looks up over the water. The show pose: it whirls, and the rings run out over the pool.
# https://www.naturespot.org/species/Gyrinus-substriatus and https://en.wikipedia.org/wiki/Gyrinidae
PAL2["whirligig"] = dict(o=(20, 20, 40), k=(34, 36, 58), K=(54, 62, 92), h=(92, 110, 146), H=(164, 190, 214), w=(250, 254, 254), Y=(255, 196, 96),
                         y=(232, 146, 58), u=(172, 92, 48), s=(196, 228, 238), S=(126, 176, 210), r=(120, 60, 62))


def big_whirligig(f):
    a = Art()
    deg = (0, 0, -38)[f]
    ca, sa = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    k = 1.0 if f < 2 else 0.72

    def T(pts):
        return [(32 + ((p[0] - 32) * ca - (p[1] - 34) * sa) * k, 34 + ((p[0] - 32) * sa + (p[1] - 34) * ca) * k) + tuple(p[2:]) for p in pts]

    def side(pts):                                    # the mirror before the turn
        return [(64 - p[0], p[1]) + tuple(p[2:]) for p in pts]
    if f == 2:                                       # the rings
        for r0, c, gaps in ((29.4, "S", ((20, 95), (150, 250), (290, 340))), (25, "s", ((-20, 70), (110, 215), (250, 310)))):
            for g0, g1 in gaps:
                q = [(32 + r0 * math.cos(math.radians(t)), 33 + r0 * 0.94 * math.sin(math.radians(t))) for t in range(g0, g1 + 1, 5)]
                a.line(q, c, both=False, smooth=False)
        a.line([(32 + 27.4 * math.cos(math.radians(t)), 33 + 25.6 * math.sin(math.radians(t))) for t in range(200, 236, 4)], "w", both=False, smooth=False)
    d = (0, 3, 0)[f]
    for i, fn in enumerate((lambda p: p, side)):      # long front legs, short paddles
        dy = d if i else -d
        q = T(fn([(42, 21), (52, 14 + dy * 0.5), (54, 8 + dy * 0.8), (56, 5.4 + dy)]))
        a.line(q, "y", r=0.8, both=False, smooth=False, out="o")
        a.line(q[2:], "u", both=False, smooth=False)
        for pts in ([(45, 36 + d * 0.4), (55, 36 + dy), (58, 40 + dy), (54, 43 + dy), (45, 41)], [(43, 45), (52, 48 - dy), (54, 53 - dy), (49.6, 55 - dy), (41, 50)]):
            m = a.part(T(fn(pts)), "Yyu", bulge=0.8, cuts=(0.86, 0.3))
        for (x, y), (u, v) in (((50, 38 + dy), (53, 43 + dy)), ((47, 48 - dy), (48, 53 - dy))):
            a.line(T(fn([(x, y), (u, v)])), "u", both=False, smooth=False)
    m = a.part(T(a.half([(32, 48), (39, 49), (38, 57), (35, 61), (32, 61.6)])), "Kk", bulge=0.8)
    a.line(T([(25, 57), (32, 58.6), (39, 57)]), "o", clip=m, both=False)
    m = a.part(T(a.half([(32, 24), (43, 24), (47.6, 30), (48.6, 38), (46, 48), (40.6, 54.6), (36, 56.4, 1), (32, 56)])), "HhKk", bulge=1.0,
               cuts=(0.985, 0.86, 0.3))
    for x0, x1, x2 in ((35.4, 36, 35), (39, 40.4, 38), (42.6, 44.4, 41)):
        for fn in (lambda p: p, side):
            for i, (x, y) in enumerate(curve(T(fn([(x0, 27), (x1, 39), (x2, 52)])), closed=False)):
                if i % 3 == 1 and 0 <= int(y) < 64 and a.p[int(y)][int(x)] in "hKk":
                    a.p[int(y)][int(x)] = "o" if a.p[int(y)][int(x)] == "k" else "k"
    a.line(T([(32, 26), (32, 56)]), "o", both=False)
    for q in ([(20.4, 31), (19.4, 36), (20, 41)], [(22, 30), (23.4, 28)]):
        a.line(T(q), "w" if q[0][0] < 21 else "H", both=False, clip=m)
    m = a.part(T(a.half([(32, 14), (38.6, 14.4), (43.6, 19), (45, 24), (40, 25), (32, 25.6)])), "HhKk", bulge=0.9, cuts=(0.985, 0.84, 0.26))
    a.line(T([(23, 18), (32, 17), (41, 18)]), "k", clip=m, both=False)
    a.line(T([(22.4, 20.4), (24, 17.6)]), "w", clip=m, both=False)
    m = a.part(T(a.half([(32, 5), (36, 6), (39.4, 10), (39, 14), (32, 15)])), "hKk", bulge=0.9, cuts=(0.92, 0.3))
    for fn in (lambda p: p, side):
        a.part(T(fn(ell(38, 10.6, 2.0, 2.6, -16))), "r", out="o")
        a.dots([(int(x), int(y)) for x, y in T(fn([(37.4 if fn(((0, 0),)) == ((0, 0),) else 38.4, 9.6)]))], "Y", both=False)
        a.line(T(fn([(35.4, 6.4), (38.4, 4), (40, 5)])), "k", both=False, smooth=False)
    a.line(T([(30, 8), (34, 8)]), "H", both=False, clip=m)
    return a


def mid_whirligig(f):
    a = Art(32)
    d = f * 1.6
    for sg, dy in ((1, d), (-1, -d)):
        q = [(16 + sg * 5, 11), (16 + sg * 10, 7 + dy / 2), (16 + sg * 11, 3.4 + dy)]
        a.line(q, "y", both=False, smooth=False, out="o")
        for y, w in ((19, 1), (24, -1)):
            a.part([(16 + sg * 7, y - 1), (16 + sg * 12, y - 1 + dy * w), (16 + sg * 13, y + 1.6 + dy * w), (16 + sg * 7, y + 2)], "Yy", bulge=0.8)
    a.body([(16, 24), (19, 25), (17.6, 30), (16, 30.4)], "Kk")
    m = a.body([(16, 12), (21.4, 12), (24, 16), (23.6, 22), (20.4, 27.4), (16, 28)], "HhKk", cuts=(0.985, 0.84, 0.26))
    for x in (18, 20, 22):
        a.dots([(x, y) for y in range(14, 26, 2)], "k")
    seam(a, 16, 13, 28, "o")
    a.dots([(10, 15), (10, 16), (9, 17)], "w", both=False)
    a.body([(16, 7), (20, 7.4), (22.4, 11), (21, 12.6), (16, 13)], "HhKk", cuts=(0.985, 0.8, 0.2))
    a.dots([(11, 9), (12, 8)], "w", both=False)
    a.body([(16, 2.6), (18.4, 3.2), (19.6, 6), (16, 7.8)], "hKk", cuts=(0.9, 0.3))
    a.dots([(18, 5), (19, 5), (18, 6)], "r")
    return a


FIELD2["whirligig"] = (["", "", ".a...ook", ".aa..okk", "..a.okkk", "...oskkk", "...okkkk", "..okskkk", ".aokskkk", "aaokkkkk", "..okkkkk", ".aokkkkk",
                        "..aokkkk", "....okkk", ".....ook", ""],
                       ["", "", ".....ook", "a....okk", "aa..okkk", ".a.oskkk", "...okkkk", "..okskkk", "..okskkk", ".aokkkkk", "aaokkkkk", "..okkkkk",
                        "..aokkkk", ".aa.okkk", ".....ook", ""])
DOTS2["whirligig"] = [(11, 5, "k"), (12, 7, "k"), (11, 7, "k"), (11, 8, "k"), (4, 8, "b"), (8, 8, "o"), (8, 9, "o"), (8, 10, "o"), (8, 11, "o"), (8, 12, "o"),
                      (8, 13, "o"), (5, 5, "w"), (4, 7, "w")]


# golden-ringed dragonfly, Cordulegaster boltonii, a female: very long, black with yellow rings; two yellow stripes on a black
# thorax; bright green eyes that touch in a single point; clear wings with thin black marks; the egg-layer a spike at
# the end. The show pose: she drives her eggs into the gravel like a sewing machine, and the water splashes.
# https://british-dragonflies.org.uk/species/golden-ringed-dragonfly/
PAL2["goldenring"] = dict(o=(30, 24, 36), k=(42, 36, 48), K=(72, 64, 78), Y=(255, 228, 92), y=(236, 178, 48), G=(150, 226, 116), g=(66, 170, 96), d=(34, 104, 80),
                          w=(253, 254, 248), s=(222, 234, 236), S=(146, 160, 176), b=(150, 208, 236), n=(96, 72, 62))


def big_goldenring(f):
    a = Art()
    fd, hd = ((95, 80), (89, 87), (114, 62))[f]
    k = 1.0 if f < 2 else 0.92
    Q = zoom(k, 1)
    if f == 2:                                       # the splash at the tail
        for q in ([(26, 60), (23, 57), (21.6, 53)], [(38, 60), (41, 57), (42.4, 53)], [(24, 62), (18, 60)], [(40, 62), (46, 60)]):
            a.line(q, "b", both=False, smooth=False)
        a.dots([(20, 50), (44, 50), (17, 56), (47, 56), (25, 54), (39, 54), (15, 60), (49, 60)], "w", both=False)
    a.legs([Q(q) for q in ([(35, 13), (40, 9), (42, 4), (43, 2)], [(36, 15), (43, 12), (47, 8), (49, 6)], [(35, 25), (40, 33), (42, 41), (44, 44)])], "k", 1 if f == 1 else 0, amp=1)
    fw = [(0, 0), (2.6, 3), (4.4, 13), (4.4, 25), (1.6, 30.4), (-3.4, 27), (-5.2, 15), (-3, 3)]
    hw = [(0, 0), (2.4, 3), (3.8, 13), (3.8, 25), (0.8, 29.6), (-5, 25), (-8.4, 12), (-7, 3), (-3, -1)]
    for shape, at, deg, s in ((hw, Q([(35, 24)])[0], hd, 0.90 * k), (fw, Q([(35, 16.6)])[0], fd, 0.90 * k)):
        T = lambda p: turn(p, at, deg, s)
        for m in a.pair(T(shape), "ws", bulge=0.25, cuts=(0.80,)):
            a.rim(m, "S", 1.0, lambda x, y: True)
        for q in (([(0, 1), (1.4, 12), (1.6, 25)], [(-1, 2), (-2.2, 12), (-1.4, 25)], [(-3, 2), (-5.4, 10), (-4.4, 19)]) if shape is hw else
                  ([(0, 1), (1.6, 12), (2, 26)], [(-0.6, 3), (-1.4, 14), (-0.6, 26)])):
            a.line(T(q), "S")
        a.line(T([(2, 2), (3.4, 12), (3.4, 23)]), "k")
        a.line(T([(3.2, 19), (3, 24)]), "o", r=0.7, smooth=False)
        a.line(T([(1.8, 1), (2.4, 5)]), "y")
    a.line(Q([(32, 58), (32, 61.6)]), "k", r=0.9, both=False, smooth=False, out="o")
    m = a.body(Q([(32, 25), (36.6, 27), (35, 31), (34.8, 38), (35.8, 46), (36, 53), (35, 58), (32, 60)]), "KKkk", bulge=0.9, cuts=(0.93, 0.7, 0.36))
    for y in (28.6, 33.4, 38.2, 43, 47.8, 52.2, 56):
        a.mark(Q([(24, y), (31.2, y + 0.4), (31.2, y + 2.3), (24, y + 1.9)]), "Y", m, smooth=False, both=False)
        a.mark(Q([(32.8, y + 0.4), (40, y), (40, y + 1.9), (32.8, y + 2.3)]), "y", m, smooth=False, both=False)
    m = a.body(Q([(32, 11.4), (36.4, 12.4), (39, 17), (38.6, 22), (36, 26.6), (32, 28)]), "KKkk", bulge=1.0, cuts=(0.93, 0.7, 0.32))
    a.mark(Q([(33.4, 13), (35.8, 13.4), (37, 18.4), (35.6, 18.8)]), "Y", m)
    a.mark(Q([(36.8, 19.6), (38.4, 20), (37, 24.4), (35.8, 23.6)]), "y", m)
    a.dots([(int(p), int(q)) for p, q in Q([(31.6, 21), (32.4, 21), (31.6, 24.6), (32.4, 24.6)])], "Y", both=False)
    a.body(Q([(32, 3.6), (35, 4), (36, 8), (32, 10)]), "Yy")
    a.pair(Q([(32.4, 8.4), (34, 5), (38, 4.4), (40.8, 7.6), (39, 11.4), (34.8, 12)]), "Ggdd", bulge=1.1, cuts=(0.93, 0.55, 0.15))
    a.dots([(int(p), int(q)) for p, q in Q([(25.6, 6), (26.6, 6), (37.4, 6)])], "w", both=False)
    return a


def mid_goldenring(f):
    a = Art(32)
    fw = [(0, 0), (1.6, 3), (2.2, 8), (1.4, 14.4), (-1.6, 13.4), (-2.4, 7), (-1.2, 1)]
    hw = [(0, 0), (1.4, 3), (1.8, 8), (1, 14), (-2.6, 12.4), (-4.2, 6), (-3, 0.6)]
    for sh, at, deg in ((hw, (17.4, 12), (79, 60)[f]), (fw, (17.4, 8.4), (96, 118)[f])):
        for w in a.pair(turn(sh, at, deg, 0.93), "s"):
            a.rim(w, "S", 1.0, lambda x, y: y > at[1] + (3 if sh is hw else 0))
        a.line(turn([(1.3, 9.4), (1.2, 12)], at, deg, 0.93), "o", smooth=False)
    a.dots([(15, 30), (16, 30), (15, 29), (16, 29)], "k", both=False)
    a.body([(16, 13), (18.2, 14.6), (17.6, 18), (18, 25), (17.4, 28.6), (16, 29.4)], "Kk", cuts=(0.86,))
    for y in (15, 18, 21, 24, 27):
        a.dots([(14, y), (15, y)], "Y", both=False)
        a.dots([(16, y), (17, y)], "y", both=False)
    a.body([(16, 6), (18.6, 6.8), (19.4, 10), (18, 13.6), (16, 14.6)], "Kk", cuts=(0.86,))
    a.dots([(17, 8), (18, 9), (18, 10)], "Y")
    a.dots([(15, 12), (16, 12)], "y", both=False)
    a.pair([(16.2, 4), (17.6, 2), (20, 2.6), (20.4, 4.8), (18.6, 6.4), (16.6, 6)], "Ggd", bulge=1.1, cuts=(0.95, 0.3))
    a.dots([(12, 3), (18, 3)], "w", both=False)
    a.dots([(15, 2), (16, 2)], "Y", both=False)
    return a


FIELD2["goldenring"] = ([".....oGG", ".....oGG", "ooooooko", "osssskyk", ".oosooyk", "ooooooky", "osssssok", ".ooooooy", "......ok", "......oy",
                         "......ok", "......oy", "......ok", "......oy", "......ok", ".......o"],
                        [".oo..oGG", "osso.oGG", ".osssoko", "..oskkyk", "...oooyk", "...oosky", ".ossssok", "ossso.oy", "ooo...ok", "......oy",
                         "......ok", "......oy", "......ok", "......oy", "......ok", ".......o"])


# musk beetle, Aromia moschata, the male: a slender longhorn, all metal: green with an even copper sheen, blue legs; feelers longer than the
# body, in bowed joints; a sharp spine on each side of the wrinkled neck shield; long narrow finely wrinkled wing
# cases with two faint ribs; long blue-green legs. The show pose: cases up, wings out.
# https://en.wikipedia.org/wiki/Aromia_moschata
PAL2["muskbeetle"] = dict(o=(20, 32, 50), k=(28, 52, 66), d=(36, 88, 74), g=(62, 134, 78), G=(132, 178, 84), H=(240, 232, 160), C=(188, 172, 88),
                          c=(150, 120, 62), b=(52, 92, 150), B=(102, 150, 204), w=(252, 254, 240), s=(224, 210, 178), S=(172, 146, 116))


def big_muskbeetle(f):
    a = Art()
    k = 1.0 if f < 2 else 0.84
    Q = zoom(k, 2)
    a.legs([Q(q) for q in ([(37, 22), (46, 19), (51, 12), (53, 9)], [(38, 29), (49, 31), (54, 39), (57, 42)],
                           [(37, 32), (46, 43), (51, 55), (54, 59)])], "b", 1 if f == 1 else 0, 0.85, foot="B")
    d = f == 1
    q = [(34.4, 8), (39, 4), (46, 1.8), (53, 3.6 + d), (58.6, 10 + d), (61, 20 + d), (61, 31), (58.4, 41 - d)] if f < 2 else \
        [(34.4, 8), (39, 4), (46, 2), (53, 2), (59, 6), (62, 13), (62, 22), (61, 29)]
    a.line(q, "b", smooth=True, out="o")
    c = curve(q, closed=False)
    for i in range(5, len(c), 7):                     # the joints
        a.dots([(int(c[i][0]), int(c[i][1]))], "B")
    if f == 2:
        w = [(0, 0), (5, 4), (8, 14), (7, 25), (2, 31), (-4, 26), (-6, 12)]
        glass(a, w, (36.4, 26), 50, 0.98, veins=([(0, 0), (4, 12), (4, 26)], [(0, 0), (0, 14), (1, 28)], [(-1, 8), (-3, 22)]), lead=("c", [(3, 2), (7, 13), (6.6, 22)]))
        m = a.body(Q([(32, 26), (37, 28), (37.4, 40), (35.6, 52), (32, 58)]), "Bbdk", bulge=0.9, cuts=(0.95, 0.66, 0.25))
        for y in (34, 40, 46, 52):
            a.line(Q([(32, y + 1), (36, y), (39, y - 1)]), "k", clip=m)
        case = [(-2.6, 0), (3, 0), (5, 4), (4.6, 16), (3.4, 28), (0, 33), (-2.6, 30)]
        T = lambda p: turn(p, (36.6, 22), 99, 0.72)
        m = np.logical_or(*a.pair(T(case), "HCGgd", bulge=0.9, cuts=(0.985, 0.80, 0.5, 0.12)))
        a.line(T([(2.4, 2), (3, 16), (1.6, 29)]), "d", clip=m)
        a.line(T([(-0.4, 3), (0.4, 16), (0, 30)]), "d", clip=m)
    else:
        m = a.body([(32, 23), (38.4, 23.4), (41, 27), (40, 40), (38.6, 53), (36, 60), (33, 61.4), (32, 60.6)], "HCGgd", bulge=0.95, cuts=(0.988, 0.80, 0.52, 0.14))
        a.line([(37.4, 26), (37.4, 42), (35.6, 57)], "d", clip=m)
        a.line([(34.6, 28), (35, 42), (34, 56)], "d", clip=m)
        a.rim(m, "b", 1.0, lambda x, y: y > 30 and x > 37)
        for x, y in ((36, 30), (39, 33), (33, 35), (36, 38), (39, 42), (33, 45), (36, 48), (38, 50), (39, 28), (33, 53)):   # the wrinkles
            a.dots([(x, y), (x + 1, y)], "d")
        seam(a, 32, 26, 60, "o", "G", 2, 6)
        a.dots([(24, 28), (24, 29), (24, 30), (25, 33)], "H", both=False)
    a.body(Q([(32, 23), (34, 23.4), (32, 27.6, 1)]), "gd")
    m = a.body(Q([(32, 12.4), (36, 13), (38, 15.4), (41, 18, 1), (38.4, 20), (37.4, 23), (32, 24.2)]), "HCGgd", bulge=1.0, cuts=(0.975, 0.80, 0.52, 0.16))
    a.rim(m, "c", 1.0, lambda x, y: y < 13.6 * k + 2 or y > 22.4 * k)
    for q in ([(33, 16), (36, 15.4)], [(33.4, 19), (36.6, 18.4)]):
        a.line(Q(q), "d", clip=m, smooth=False)
    m = a.body(Q([(32, 4), (34.8, 4.4), (36.6, 7.6), (35.6, 12), (32, 13.2)]), "HCGgd", bulge=1.0, cuts=(0.965, 0.78, 0.50, 0.16))
    a.dots([(31, y) for y in range(6, 11)], "d", both=False)
    a.pair(ell(*Q([(36, 8.4)])[0], 1.2, 1.9), "k")
    a.dots([(int(Q([(28.4, 0)])[0][0]), 7)], "w", both=False)
    return a


def mid_muskbeetle(f):
    a = Art(32)
    a.legs([[(18.6, 11), (23, 9), (26, 5)], [(19, 15), (24, 16), (27, 20)], [(18.6, 17), (23, 22), (26, 28)]], "b", f, out=None, amp=1)
    a.line([(17, 4), (20, 1.6), (25, 1.6 + f * 0.6), (29, 5 + f), (30.4, 11), (30, 18), (28.6, 22)], "k", smooth=True)
    a.dots([(20, 1), (25, 1), (29, 6), (30, 11), (30, 16)], "B")
    m = a.body([(16, 11.4), (19.6, 11.8), (20.4, 15), (19.6, 25), (18, 30), (16, 30.6)], "HCGgd", bulge=0.9, cuts=(0.985, 0.78, 0.45, 0.10))
    a.dots([(17, 16), (19, 18), (17, 21), (18, 25)], "d")
    seam(a, 16, 13, 30, "o")
    a.body([(16, 6.2), (18.4, 6.8), (20.6, 9.4, 1), (18.8, 10.6), (18.4, 11.8), (16, 12.4)], "HCGgd", cuts=(0.97, 0.76, 0.42, 0.10))
    a.dots([(15, 7), (16, 7), (17, 11), (14, 11)], "c", both=False)
    a.body([(16, 2.2), (17.6, 2.8), (18.2, 5), (16, 6.6)], "Gg")
    a.dots([(18, 4)], "k")
    return a


FIELD2["muskbeetle"] = ([".BBB....", "B...B.oG", "B....okG", "B.....og", ".....oGG", "....oGGG", ".....oog", "....oGGG", "....oGGG", "....oGGG",
                         "....oGGG", "....oGGG", "....oGGG", ".....oGG", ".....oGG", "......oo"], None)
LEGS2["muskbeetle"] = ("B", [(12, 6, 13, 5), (12, 9, 13, 10), (12, 11, 13, 13)])
DOTS2["muskbeetle"] = [(8, y, "g") for y in range(7, 15)] + [(6, 5, "h"), (5, 7, "h"), (6, 7, "y"), (5, 8, "h"), (5, 9, "h")]


# poplar hawk-moth, Laothoe populi: grey and stout, scalloped wings; at rest the hind wings stick out in front of the fore
# wings, like a bunch of dead leaves; a darker band with a white comma in it. Glossy green eggs under a poplar leaf; a green
# caterpillar with yellow slanting stripes and a horn; a rough black-brown pupa in the earth. The show pose: the fore wings
# go forward, and the rust-red patches of the hind wings flash.
# https://en.wikipedia.org/wiki/Laothoe_populi
PAL2["poplarhawk"] = dict(o=(46, 34, 46), k=(74, 60, 70), d=(112, 98, 104), g=(150, 136, 136), G=(188, 174, 166), H=(224, 212, 196), w=(255, 252, 240),
                          R=(226, 108, 66), r=(168, 66, 54), L=(178, 218, 104), l=(114, 170, 78), n=(66, 112, 66), y=(250, 232, 130), b=(92, 58, 52),
                          t=(146, 100, 74))


def big_poplarhawk(f):
    a = Art()
    if f == 2:
        fw = [(34, 19, 1), (42, 12), (52, 7), (60, 6.4), (62, 9), (59, 12), (59.4, 16), (55, 18.4), (54.4, 23), (49, 24.4), (45, 29), (35, 31, 1)]
        hw = [(34, 27, 1), (46, 26), (55, 27), (58.6, 31), (56, 34), (57, 38.4), (52, 40), (51, 45), (46, 45), (42, 49), (35, 44, 1)]
        band = [(44, 9), (52, 8), (53, 17), (49, 26), (42, 31), (41, 24)]
        ls = [[(43, 12), (42, 21), (39, 31)], [(55, 7), (53, 16), (46, 26)]]
        spot = (46, 18)
    else:
        d = f * 1.8
        # the hind wing first: its front half looks out before the fore wing
        hw = [(34, 23, 1), (43, 16 - d * 0.6), (51, 15.6 - d), (57, 19 - d), (57.6, 24 - d), (54, 30), (46, 35), (36, 36)]
        fw = [(34, 22, 1), (43, 23 - d * 0.6), (52, 28 - d), (59, 35 - d * 1.4), (60.6, 41 - d * 1.4), (56.6, 42.6 - d), (57, 47 - d), (52.6, 48 - d * 0.6), (52, 52.4 - d * 0.4),
              (47, 51.6), (44.6, 54.4), (39, 50), (35, 43, 1)]
        band = [(46, 23 - d), (54, 29 - d), (54, 38 - d), (48, 45), (39, 49), (37, 42), (43, 36)]
        ls = [[(44, 23 - d), (42, 33), (36, 41)], [(56, 32 - d), (53, 40 - d), (47, 47), (41, 51)]]
        spot = (47.6, 32 - d)
    r, l = a.pair(hw, "HGg", bulge=0.3, cuts=(0.9, 0.4))
    m = r | l
    if f == 2:
        a.mark([(33, 26), (42, 28), (46.6, 33), (44, 39), (38, 43), (33, 45)], "R", m)
        a.mark([(33, 32), (38, 33), (40, 38), (37, 43), (33, 45)], "r", m)
        a.line([(46, 27), (50, 33), (48, 39), (42, 47)], "d", clip=m)
        a.line([(50, 27), (54, 33), (52, 39)], "g", clip=m)
        a.rim(m, "d", 1.0, lambda x, y: x > 41 and y > 29)
    else:
        a.line([(44, 17 - d), (50, 19 - d), (55, 24 - d)], "g", clip=m)
        a.line([(46, 16 - d), (54, 18 - d)], "d", clip=m)
        a.rim(m, "d", 1.0, lambda x, y: x > 50)
    r, l = a.pair(fw, "HGgd", bulge=0.3, cuts=(0.93, 0.45, 0.1))
    m = r | l
    a.fill(only(a, a.mask(band), "HGg") | only(a, a.mask(band)[:, ::-1], "HGg"), "g", m)

    for q in ls:
        a.line(q, "k", clip=m)
    a.line([(q[0] + (1.6 if f == 2 else 1), q[1] + 1.4) for q in ls[1]], "H", clip=m)
    a.rim(m, "k", 1.0, lambda x, y: (x > 52 and y > 8) if f == 2 else (x > 44 and y > 40 - 2 * f))
    x, y = int(spot[0]), int(spot[1])
    a.dots([(x, y), (x, y + 1), (x + 1, y + 2), (x + 1, y - 1)], "w")
    a.dots([(x - 1, y), (x - 1, y + 1), (x, y + 2)], "k")
    # the thick furry body, the tail bent up at rest
    if f < 2:
        m = a.body([(32, 30), (37, 32), (38, 40), (36.4, 50), (34.6, 57), (32, 59.6)], "HGgd", bulge=1.0, cuts=(0.93, 0.5, 0.14))
        rings = (36, 40.4, 44.8, 49, 53)
    else:
        m = a.body([(32, 28), (37, 30), (38, 39), (36, 50), (34, 57), (32, 59.6)], "HGgd", bulge=1.0, cuts=(0.93, 0.5, 0.14))
        rings = (35, 39.6, 44, 48.4, 52.8)
    for y in rings:
        a.line([(32, y + 0.8), (35, y), (39, y - 1.4)], "d", clip=m)
    th = fuzz(a, a.mask(a.half([(32, 13), (38, 14), (41, 20), (39.6, 27), (36, 32), (32, 33)])), 6)
    m = a.part(th, "HGgd", bulge=1.0, cuts=(0.93, 0.5, 0.14))
    a.line([(37, 16), (37.4, 23), (34, 31)], "d", clip=m)
    a.dots([(31, y) for y in range(17, 31)], "g", both=False)
    e = 1 if f == 1 else 0
    q = [(34, 10), (39, 7), (45, 5 + e), (50, 5.4 + e)] if f < 2 else [(34, 10), (37, 5), (41, 2.4), (46, 1.6)]
    a.line(q, "H", out="o", smooth=True)
    a.body([(32, 6.6), (35, 7.6), (36.6, 11), (35, 14.6), (32, 15.4)], "HGg", bulge=0.9, cuts=(0.9, 0.4))
    a.pair(ell(36, 11, 1.4, 1.8), "k")
    a.dots([(27, 10)], "w", both=False)
    return a


def mid_poplarhawk(f):
    a = Art(32)
    if f:
        hw = [(17, 13), (24, 12.6), (28.4, 15), (27.4, 17.4), (28, 19), (25, 20.4), (24, 23), (20, 24), (17, 21)]
        fw = [(17, 9.6, 1), (21, 6), (26, 3.6), (30, 3.4), (29.4, 7), (27, 9), (26, 12), (22, 14), (17, 15.4, 1)]
        ln, sp = [[(22, 5), (21, 10), (19, 15)], [(27, 4), (25, 9), (22, 14)]], (23, 8)
    else:
        hw = [(17, 11, 1), (22, 7.4), (27, 8), (28.4, 11), (26, 15), (18, 17)]
        fw = [(17, 11, 1), (22, 11.4), (27, 14.6), (30, 19), (28.4, 20.6), (28.4, 23), (26, 23.6), (25.4, 26), (22.6, 25.4), (21, 27), (17.6, 22.6, 1)]
        ln, sp = [[(22, 12), (21, 17), (18, 21)], [(28, 16), (26, 20), (21, 25)]], (24, 15)
    r, l = a.pair(hw, "Gg", bulge=0.4, cuts=(0.4,))
    if f:
        a.mark([(16, 13), (22, 14), (23, 17), (19, 21), (16, 22)], "R", r | l)
        a.mark([(16, 17), (19, 17), (18, 21), (16, 22)], "r", r | l)
    r, l = a.pair(fw, "HGg", bulge=0.3, cuts=(0.9, 0.36))
    m = r | l
    a.fill(only(a, a.mask([ln[0][0], ln[0][1], ln[0][2], ln[1][2], ln[1][1], ln[1][0]], False), "HG"), "g", m)
    a.fill(only(a, a.mask([ln[0][0], ln[0][1], ln[0][2], ln[1][2], ln[1][1], ln[1][0]], False)[:, ::-1], "HG"), "g", m)
    for q in ln:
        a.line(q, "k", clip=m, smooth=False)
    a.dots([sp, (sp[0], sp[1] + 1)], "w")
    m = a.body([(16, 14), (18.8, 15), (18.4, 23), (16, 29.6)], "HGg", cuts=(0.86, 0.3))
    for y in (19, 22, 25):
        a.line([(16, y + 0.6), (19, y - 0.4)], "d", clip=m, smooth=False)
    a.body([(16, 6.4), (19, 7.2), (20, 10.4), (18.4, 14.6), (16, 15.6)], "HGgd", bulge=1.1, cuts=(0.9, 0.42, 0.1))
    a.line([(17, 5), (20, 3), (23.6, 2.6 - f)], "H", smooth=False, out="o")
    a.body([(16, 3.4), (17.8, 4), (18, 6.4), (16, 7.6)], "Gg")
    a.dots([(17, 5)], "k")
    return a


FIELD2["poplarhawk"] = (["...oo...", ".....oo.", "......os", "..oooosh", ".ossoohs", ".oshnohs", "..onssoh", ".onsswoh", "osssnsoh", "onsnnssn",
                         "osnsssoh", ".oonsnoh", "...ossos", "....oooh", "......os", ".......o"],
                        ["...oo...", ".....oo.", ".ooo..os", "osssoosh", "onsnsohs", ".onswnhs", "..ooooos", "..onrrro", ".onsrrro", ".onnsrro",
                         "..oossno", "....oooh", "......os", "......oh", ".......o", ""])


def stage_poplarhawk(k):
    a = Art(32)
    if k == 0:                                        # two glossy eggs under a poplar leaf
        a.line([(16, 25), (17, 31)], "t", r=0.8, both=False, out="o")
        leaf(a, [(16, 1, 1), (19.6, 6), (24, 9, 1), (24.6, 11), (28.4, 14, 1), (28.6, 17), (30, 20.6, 1), (26, 24.6), (20, 26.6), (16, 25.4), (12, 26.6), (6, 24.6), (2, 20.6, 1),
                 (3.4, 17), (3.6, 14, 1), (7.4, 11), (8, 9, 1), (12.4, 6)], "Lln", "n",
             ([(16, 3), (16, 26)], [(16, 23), (27, 17)], [(16, 23), (5, 17)], [(16, 16), (23, 11)], [(16, 16), (9, 11)], [(16, 9), (19, 7)], [(16, 9), (13, 7)]))
        for x, y in ((11, 18), (20.6, 16.6)):
            a.part(ell(x, y, 3.0, 2.8), "wyLl", bulge=1.2, cuts=(0.975, 0.62, 0.25))
            a.dots([(int(x - 1), int(y - 2)), (int(x), int(y - 2))], "w", both=False)
    elif k == 1:                                      # feet at the sides, a horn at the end
        for y in (17.4, 20.4, 23.4):
            a.line([(19, y), (21.6, y + 0.6)], "R", smooth=False, out="o")
        a.legs([[(18, 6), (21, 4)], [(18.6, 8), (22, 7)]], "R", 0)
        a.line([(16, 27), (17, 31)], "y", r=0.8, both=False, smooth=False, out="o")
        ys = [27, 24, 21, 18, 15, 12, 9]
        for i, y in enumerate(ys):
            a.part(ell(16, y, 3.6 + min(i, 4) * 0.35 - (i > 5) * 0.5, 2.7), "wLll", bulge=0.8, cuts=(0.985, 0.7, 0.3))
        for y in ys[:-1]:                             # the slanting stripes meet in the middle
            a.line([(17, y + 2), (19, y + 0.6), (21, y - 1.6)], "y", smooth=False, clip=only(a, np.ones((32, 32), bool), "wLl"))
            a.dots([(20, int(y + 1))], "R")
        for y in ys:
            a.dots([(16, int(y - 1)), (14, int(y - 1)), (17, int(y))], "L" if y % 2 else "w", both=False)
        a.body([(16, 2.4), (18.6, 5), (18.8, 8), (16, 8.8)], "Ll")
        a.line([(16, 3), (18, 7)], "y", smooth=False)
        a.dots([(17, 7)], "k")
    else:                                             # rough and dark, in the earth
        m = a.part([(3, 7), (11, 2), (23, 2), (30, 8), (30.4, 19), (28, 28), (16, 30.6), (4, 27.6), (1.6, 17)], "tbb", bulge=0.4, cuts=(0.93, 0.3))
        for x, y in ((6, 8), (25, 6), (27, 21), (5, 22), (22, 27), (9, 27), (26, 13)):
            a.dots([(x, y), (x + 1, y)], "t", both=False)
        for x, y in ((8, 5), (24, 25), (4, 15)):
            a.dots([(x, y), (x + 1, y), (x, y + 1)], "k", both=False)
        a.part(ell(16, 16, 8.6, 12), "k", out=None)
        q = [(16, 5), (19.6, 6.4), (21.4, 11), (21, 16.4), (19.4, 21), (17.4, 25), (16.6, 27.6), (15.4, 27.6), (14.6, 25), (12.6, 21), (11, 16.4), (10.6, 11), (12.4, 6.4)]
        m = a.part(q, "dkbo", bulge=1.0, cuts=(0.95, 0.75, 0.1))
        for y in (17, 19.6, 22, 24):
            a.line([(10, y - 0.8), (16, y + 0.8), (22, y - 0.8)], "o", clip=m, both=False)
        for sg in (-1, 1):
            a.line([(16 + sg * 1, 6), (16 + sg * 3.6, 11), (16 + sg * 0.6, 16)], "o", clip=m, both=False)
        a.dots([(13, 9), (13, 10), (14, 8)], "g", both=False)
        a.dots([(17, 9), (18, 12), (14, 13), (16, 19), (18, 19)], "k", both=False)
    return a


# ==== the heath =======================================================================================================

# green tiger beetle, Cicindela campestris: bright green with cream spots, one of them dark-ringed in the middle of each
# wing case; bulging eyes, wider than the neck shield; pale sickle jaws; long copper-brown running legs. The show
# pose: jaws wide, cases up, ready for one of its short low flights.
# https://en.wikipedia.org/wiki/Cicindela_campestris
PAL2["tigerbeetle"] = dict(o=(20, 40, 44), k=(38, 48, 56), d=(26, 98, 70), g=(44, 154, 78), G=(108, 208, 92), H=(218, 248, 150), c=(255, 244, 200),
                           C=(214, 186, 130), R=(222, 130, 84), r=(156, 80, 62), w=(255, 255, 246), s=(218, 222, 212), S=(160, 172, 168))


def big_tigerbeetle(f):
    a = Art()
    k = 1.0 if f < 2 else 0.86
    Q = zoom(k, 8 if f < 2 else 6)
    a.legs([Q(q) for q in ([(38, 20), (47, 16), (52, 9), (54, 6)], [(40, 27), (51, 27), (57, 35), (60, 38)],
                           [(39, 31), (50, 42), (55, 54), (58, 58)])], "R", 1 if f == 1 else 0, 0.9, foot="r")
    d = f == 1
    a.line(Q([(35, 10), (41, 6), (48, 4.4 + d), (54, 8 + d * 1.4)]), "r", smooth=True, out="o")
    jaw = [(32.4, 7.4), (36, 6.6), (37, 3.8), (34.4, 0.9, 1), (34.8, 3.4), (33.6, 4), (32.8, 3, 1)] if f < 2 else \
        [(33, 9.4), (37, 9), (39.4, 5.4), (37, 1.4, 1), (37, 5), (35.4, 6.4), (34.4, 4.8, 1)]
    a.pair(jaw, "wcC", bulge=1.0)
    if f == 2:
        w = [(0, 0), (6, 5), (9, 15), (8, 27), (2, 32), (-5, 27), (-7, 13)]
        glass(a, w, (38, 30), 50, 0.90, veins=([(0, 0), (4, 13), (5, 27)], [(0, 0), (0, 15), (1, 29)], [(-1, 8), (-3, 23)], [(4, 14), (0, 20)]))
        m = a.body(Q([(32, 28), (39, 30), (41, 40), (38, 52), (32, 59)]), "Ggdk", bulge=0.9, cuts=(0.96, 0.7, 0.25))
        for y in (36, 41, 46, 51):
            a.line(Q([(32, y + 1), (37, y), (42, y - 2)]), "k", clip=m)
        case = [(-1.4, 0), (6, 0), (9, 5), (9.6, 16), (8, 26), (3, 31), (-1.4, 31)]
        T = lambda p: turn(p, (38, 26), 101, 0.72)
        m = np.logical_or(*a.pair(T(case), "HGgd", bulge=1.0, cuts=(0.975, 0.62, 0.15)))
        sp = ((7.4, 4), (8.4, 11), (3.4, 15), (8, 19), (6.6, 25.6), (2, 29))
    else:
        m = a.body([(32, 26), (40, 26), (43.6, 29), (45.4, 39), (44.6, 49), (39.6, 57.6), (34, 61), (32, 61)], "HGgd", bulge=0.95, cuts=(0.988, 0.68, 0.18))
        T = lambda p: [(32 + q[0] * 1.22, 26 + q[1] * 1.08) for q in p]
        sp = ((8, 4), (9.4, 11), (4, 15.4), (9, 19.4), (7, 26), (2.4, 30.6))
        seam(a, 32, 29, 61, "o", "G", 2, 6)
        for x, y in ((23, 30), (22, 31), (21, 33), (21, 34)):
            a.dots([(x, y)], "w", both=False)
        for x, y in ((35, 32), (38, 36), (35, 40), (40, 42), (34, 47), (38, 50), (36, 55), (41, 34)):       # the fine grain
            a.dots([(x, y)], "d")
    for i, q in enumerate(sp):
        x, y = T([q])[0]
        if i == 2:
            a.mark(ell(x, y, 2.6, 2.3), "k", m)
        a.mark(ell(x, y, (1.5, 1.6, 1.7, 1.7, 1.5, 1.3)[i], (1.4, 1.5, 1.4, 1.5, 1.4, 1.1)[i]), "c", m)
    a.body(Q([(32, 26), (35, 26.4), (32, 31, 1)]), "Gd")
    m = a.body(Q([(32, 15.6), (37.6, 16), (39.6, 19), (38.6, 23.6), (36.6, 26), (32, 26.4)]), "HGgd", bulge=1.0, cuts=(0.97, 0.62, 0.18))
    a.rim(m, "R", 1.0, lambda x, y: x > 32 + 5.6 * k)
    a.line(Q([(32, 18), (38, 17.4)]), "d", clip=m)
    a.line(Q([(32, 24), (38, 23.4)]), "d", clip=m)
    m = a.body(Q([(32, 6.4), (36, 7), (38, 10), (37, 14.6), (32, 16.4)]), "HGgd", bulge=0.9, cuts=(0.95, 0.55, 0.15))
    a.mark(Q([(32, 5.8), (35.6, 6.4), (35, 8.4), (32, 8.6)]), "c", m)
    a.pair(ell(*Q([(39, 11.4)])[0], 2.5 * k, 3.0 * k, -14), "rk", bulge=1.2, cuts=(0.9,))
    for x in (25, 38):
        a.dots([(int(Q([(x, 0)])[0][0]), int(Q([(0, 10)])[0][1]))], "w", both=False)
    return a


def mid_tigerbeetle(f):
    a = Art(32)
    a.legs([[(19, 10), (23, 8), (26, 4)], [(20, 14), (26, 14), (29, 18)], [(19.6, 16), (24, 21), (27, 28)]], "r", f, out=None, amp=1)
    a.line([(17.6, 5), (21, 2.4), (25, 3.4 + f)], "r", smooth=False)
    a.pair([(16.2, 3.6), (18.4, 3), (17.6, 0.6, 1), (17, 2)], "c")
    m = a.body([(16, 13), (20.4, 13), (22.4, 17), (22.2, 24), (19.4, 29), (16, 30.6)], "HGgd", cuts=(0.985, 0.62, 0.15))
    seam(a, 16, 15, 30, "o")
    a.dots([(18, 20), (19, 20), (18, 21), (19, 21), (17, 21), (18, 22), (20, 21), (18, 19)], "k")
    a.dots([(18, 20), (19, 20), (18, 21), (19, 21), (20, 15), (21, 18), (21, 19), (21, 23), (20, 24), (19, 27)], "c")
    a.dots([(11, 15)], "w", both=False)
    m = a.body([(16, 7.6), (19, 8), (20, 10), (19, 12.6), (16, 13.2)], "HGgd", cuts=(0.97, 0.55, 0.15))
    a.body([(16, 3.2), (18.4, 3.8), (18.8, 6), (16, 8)], "Gg", cuts=(0.5,))
    a.dots([(15, 3), (16, 3)], "c", both=False)
    a.pair(ell(19.4, 5.6, 1.4, 1.7), "r")
    a.dots([(11, 5), (19, 5)], "w", both=False)
    return a


FIELD2["tigerbeetle"] = ([".......y", ".....ooy", "....okog", "....okGG", ".....ogG", "....onGG", ".....ooo", "....oGGg", "...oyGGg", "...oGGGg",
                          "...oGkyg", "...oykGg", "...oGGGg", "....oGyg", ".....oGg", "......oo"], None)
LEGS2["tigerbeetle"] = ("n", [(12, 5, 13, 3), (13, 9, 14, 10), (12, 13, 13, 14), (12, 4, 12, 4)])
DOTS2["tigerbeetle"] = [(8, y, "o") for y in range(8, 15)]


# red-banded sand wasp, Ammophila sabulosa, a female: black, and thin as a thread: a waist of two long joints, then a
# club, orange in front, black with a blue shine behind; short smoky wings, long legs. The show pose: on the way
# home, astride a smooth green caterpillar as long as herself, which she holds by its neck.
# https://en.wikipedia.org/wiki/Ammophila_sabulosa
PAL2["sandwasp"] = dict(o=(30, 24, 40), k=(44, 40, 54), K=(74, 70, 88), h=(122, 120, 138), b=(70, 96, 140), H=(255, 184, 104), R=(240, 126, 54),
                        r=(186, 78, 46), w=(252, 252, 246), s=(218, 206, 186), S=(156, 136, 122), L=(196, 226, 118), l=(130, 182, 84), n=(76, 126, 70))


def big_sandwasp(f):
    a = Art()
    if f == 2:                                       # the caterpillar under her
        m = a.body([(32, 6), (36, 7), (39.6, 11), (41.4, 20), (41.4, 40), (39.6, 53), (36, 60), (32, 61.6)], "LLln", bulge=0.8, cuts=(0.9, 0.6, 0.15))
        for y in range(12, 58, 5):
            a.line([(32, y + 1), (37, y + 0.4), (42, y - 0.8)], "n", clip=m)
            if y < 50:
                a.dots([(39, y + 2)], "w")
        a.body([(32, 3), (34.6, 3.6), (35.4, 6.4), (32, 8)], "Rr")
        a.legs([[(35, 18), (43, 14), (47, 8), (50, 5)], [(36, 24), (47, 24), (53, 31), (56, 34)], [(35, 28), (46, 38), (51, 50), (55, 54)]], "k", 0, 0.8)
    else:
        a.legs([[(35, 17), (44, 13), (48, 7), (51, 5)], [(36, 23), (47, 23), (53, 31), (57, 35)], [(35, 27), (46, 36), (52, 49), (56, 55)]], "k", f, 0.8)
    d = f == 1
    a.line([(33.6, 6.4), (37, 3), (43, 1.6 + d), (48, 4 + d)] if f < 2 else [(33.6, 9), (38, 5), (44, 5), (48, 9)], "k", out="o", smooth=True)
    # the waist: two thin joints, then the club
    a.line([(32, 29), (32, 45)], "K", r=0.9, both=False, smooth=False, out="o")
    a.dots([(32, y) for y in range(30, 45)], "k", both=False)
    a.body([(32, 34), (33.4, 34.4), (33.6, 36), (32, 37)], "Kk")
    m = a.body([(32, 41), (33.6, 42), (36, 47), (36.8, 52), (35.4, 57.6), (32, 62.4)], "HRRr", bulge=1.0, cuts=(0.95, 0.5, 0.2))
    t = Art()
    t.shade(m, "hbkk", 1.0, cuts=(0.95, 0.6, 0.2))
    for y, x in zip(*np.nonzero(m)):
        if y >= 53 - abs(x - 31.5) * 0.2:
            a.p[y][x] = t.p[y][x]
    for y in (48.6, 53.4, 57.6):
        a.line([(32, y + 0.6), (37, y - 0.8)], "r" if y < 50 else "o", clip=m, smooth=False)
    fw = [(0, 0), (2.8, 3), (4.4, 11), (4.4, 19), (1.8, 24.6), (-1.6, 22), (-3, 13), (-2.4, 4)]
    hw = [(0, 0), (2.4, 3), (3.4, 9), (2, 15), (-1, 15), (-2.6, 8)]
    vs = ([(0, 0), (1.4, 10), (1.6, 23)], [(-0.6, 4), (-0.8, 14), (0, 22)], [(1.4, 12), (4, 14)])
    if f == 2:
        glass(a, hw, (35.6, 24), 30, 0.9)
        glass(a, fw, (35.6, 21), 40, 0.9, veins=vs, lead=("S", [(2, 3), (4, 11), (4, 20)]))
    else:
        glass(a, hw, (35.6, 23), 26 + 4 * f, 0.96)
        glass(a, fw, (35.6, 20), 34 + 5 * f, 1.0, veins=vs, lead=("S", [(2, 3), (4, 11), (4, 20)]))
    m = a.body([(32, 12.4), (35, 13), (37.4, 17), (37, 23), (34.4, 28), (32, 29.6)], "hKkk", bulge=1.0, cuts=(0.97, 0.7, 0.26))
    a.line([(32, 16.6), (37, 15.6)], "o", clip=m)
    a.line([(32, 24), (36.6, 22.6)], "o", clip=m)
    a.dots([(35, 25), (34, 26)], "h")                                              # the silver sides
    a.body([(32, 10.4), (33.6, 10.8), (33.8, 12.4), (32, 13)], "k")
    if f == 2:
        a.pair([(32.6, 6), (35, 5.4), (35, 2.8), (33.4, 1.8, 1), (33.8, 4)], "r")
    m = a.body([(32, 4.6), (35.6, 5), (38, 7.4), (37, 10.4), (32, 11.4)], "hKkk", bulge=0.9, cuts=(0.95, 0.66, 0.26))
    a.pair(ell(37, 7.8, 1.5, 2.2, 8), "bk", bulge=1.0, cuts=(0.9,))
    a.dots([(26, 7), (37, 7)], "w", both=False)
    return a


def mid_sandwasp(f):
    a = Art(32)
    a.legs([[(17.6, 8), (22, 6), (25, 3)], [(18, 11), (24, 12), (28, 16)], [(17.6, 13), (23, 18), (26, 27)]], "o", f, out=None, amp=1)
    a.line([(16.6, 3), (19, 1.4), (23, 1.6 + f)], "k", smooth=False)
    a.line([(16, 14), (16, 22)], "k", both=False, smooth=False, out="o")
    m = a.body([(16, 20), (17, 21), (18.6, 24.6), (18, 28), (16, 30.8)], "HRr", cuts=(0.9, 0.3))
    for y, x in zip(*np.nonzero(m)):
        if y >= 27:
            a.p[y][x] = "b" if x < 15 else "k"
    fw = [(0, 0), (1.8, 3), (2.4, 8), (0.8, 12), (-1.4, 10), (-1.6, 4)]
    for w in a.pair(turn(fw, (18, 10), (34, 78)[f], 1.0), "s"):
        a.rim(w, "S", 1.0, lambda x, y: x > 19)
    a.body([(16, 6.6), (18, 7.2), (18.8, 10), (17.4, 13.6), (16, 14.4)], "hKk", cuts=(0.95, 0.5))
    a.body([(16, 2.4), (18, 2.8), (19, 4.2), (18, 5.8), (16, 6.2)], "hKk", cuts=(0.95, 0.5))
    a.dots([(18, 4)], "b")
    return a


FIELD2["sandwasp"] = (["....kk..", "...k..oo", ".....okk", "......ok", ".....okk", "....ookk", "..osssok", ".ossso.o", ".ooo...o", ".......k",
                       ".......o", "......oa", ".....oaa", ".....oaa", ".....okB", "......ok"],
                      ["....kk..", "...k..oo", ".....okk", "......ok", ".....okk", ".ooookkk", "ossssokk", ".oooo.ok", ".......o", ".......k",
                       ".......o", "......oa", ".....oaa", ".....oaa", ".....okB", "......ok"])
LEGS2["sandwasp"] = ("k", [(10, 4, 12, 3), (11, 3, 13, 2), (11, 9, 12, 11), (10, 8, 13, 13)])


# silver-studded blue, Plebejus argus, the male: small; deep violet-blue wings in a wide black border with a white
# fringe; black dots along the edge of the hind wing; a furry silver-blue body, ringed feelers with a club.
# https://www.ukbutterflies.co.uk/species.php?species=argus
PAL2["studdedblue"] = dict(o=(34, 26, 56), k=(44, 38, 62), B=(62, 76, 176), b=(88, 116, 220), V=(138, 172, 248), H=(198, 220, 255), w=(255, 255, 252),
                           s=(204, 208, 224), S=(142, 150, 182), a=(240, 150, 70))


def big_studdedblue(f):
    a = Art()
    X = spread((0.72, 0.62, 1.0)[f])
    hind = X([(33, 32, 1), (44, 31), (52, 33), (57, 38), (57.6, 44), (54.6, 50), (49, 54.6), (42, 56), (36, 53.4), (34, 47, 1)])
    fore = X([(33, 24, 1), (42, 17.4), (51, 12.4), (58, 11), (60.6, 14), (60, 20), (57.4, 27), (53, 34), (45, 36), (33, 35, 1)])
    def edge(m, w0, where):
        a.rim(m, "k", w0, where)
        a.rim(m, "w", 1.0, where)
    r, l = a.pair(hind, "VbB", bulge=0.25, cuts=(0.93, 0.5))
    m = r | l
    for q in ([(36, 35), (46, 38), (56, 42)], [(36, 36), (45, 44), (51, 51)], [(35, 38), (41, 46), (43, 55)], [(36, 34), (47, 34.6), (55, 36.4)]):
        a.line(X(q), "B", clip=m)
    a.mark(X([(33, 31), (36, 33), (37.4, 42), (37, 52), (33, 50)]), "V", m)
    edge(m, 3.2, lambda x, y: y > 34 and x > 35)
    for x, y in ((52.4, 40), (51.4, 44.6), (47.4, 48.4), (42.6, 50.4)):
        a.mark(X(ell(x, y, 1.4, 1.4)), "k", m)
    r, l = a.pair(fore, "VbB", bulge=0.25, cuts=(0.93, 0.5))
    m = r | l
    for q in ([(35, 27), (46, 23), (58, 19)], [(35, 28.6), (46, 28), (57, 26)], [(35, 30), (46, 32), (53, 32)], [(35, 26), (44, 20), (54, 14)]):
        a.line(X(q), "B", clip=m)
    edge(m, 4.2, lambda x, y: x > 32 + 13 * (X([(33, 0)])[0][0] - 32) and (y > 14.5 or x > 32 + 24 * (X([(33, 0)])[0][0] - 32)))
    a.rim(m, "H", 1.0, lambda x, y: y < 22 and x < 32 + 24 * (X([(33, 0)])[0][0] - 32))
    dx = (0, 1, 2)[f]
    q = [(33, 18), (36 + dx, 11), (41 + dx, 4)]
    a.line(q, "k", smooth=True)
    c = curve(q, closed=False)
    for i in range(3, len(c), 5):
        a.dots([(int(c[i][0]), int(c[i][1]))], "w")
    a.dots([(41 + dx, 4), (42 + dx, 3), (41 + dx, 3), (42 + dx, 4)], "k")
    a.dots([(42 + dx, 3)], "a")
    m = a.body([(32, 33), (34.8, 35), (35, 42), (33.8, 48), (32, 50)], "HVB", bulge=1.0, cuts=(0.7, 0.2))
    for y in (38, 41, 44, 47):
        a.line([(32, y), (35, y - 1)], "S", clip=m)
    m = a.part(fuzz(a, a.mask(a.half([(32, 20), (35.6, 21.5), (36.6, 27), (35.4, 33), (32, 35)])), 5), "wHVB", bulge=1.0, cuts=(0.95, 0.6, 0.2))
    a.body([(32, 16.6), (34.8, 17.4), (34.8, 20.4), (32, 21.4)], "sS")
    a.dots([(34, 18), (34, 19)], "k")
    return a


def mid_studdedblue(f):
    a = Art(32)
    X = spread((1.0, 0.66)[f], 32)
    r, l = a.pair(X([(17, 16.6, 1), (23, 15.6), (27.6, 18), (28.4, 22), (25.6, 26), (21, 27.6), (18, 26), (17, 23, 1)]), "bB", bulge=0.3, cuts=(0.4,))
    m = r | l
    a.rim(m, "w", 1.0, lambda x, y: y > 17 and x > 17.6)
    for x, y in ((26, 20), (25, 23), (22, 25)):
        a.dots([(int(X([(x + 0.5, 0)])[0][0]), y)], "k")
    r, l = a.pair(X([(17, 12.6, 1), (22, 9), (27, 6.6), (30, 7.4), (29.6, 11), (27.6, 15), (25, 18), (17, 17.4, 1)]), "VbB", bulge=0.3, cuts=(0.92, 0.4))
    m = r | l
    a.rim(m, "k", 2.0, lambda x, y: x > 16 + 9.6 * (X([(17, 0)])[0][0] - 16) and y > 7.6)
    a.rim(m, "w", 1.0, lambda x, y: x > 16 + 9 * (X([(17, 0)])[0][0] - 16) and y > 7.6)
    a.line([(17, 9), (19, 5), (21, 2.4)], "k", smooth=False)
    a.dots([(21, 2), (20, 2)], "k")
    a.dots([(18, 6)], "w")
    a.body([(16, 10.4), (17.8, 12), (17.6, 17), (17, 23), (16, 24)], "HV", cuts=(0.6,))
    a.body([(16, 8.6), (17.4, 9.4), (17.2, 11), (16, 11.4)], "s")
    return a


FIELD2["studdedblue"] = (["", "", ".....o..", ".ooo..o.", "owkBoo.o", "owkBBbos", ".owkBBBb", "..owkBBb", "..oookBb", ".owBBBBb", ".owBBBBs", ".owkBBBs",
                          "..owkBoo", "...ooo..", "", ""],
                         ["", "", ".....o..", "..oo..o.", ".owkoo.o", ".owkBbos", "..owkBBb", "..owkBBb", "...ookBb", "..owBBBb", "..owBBBs", "..owkBBs",
                          "...owkoo", "....oo..", "", ""])
DOTS2["studdedblue"] = [(x, y, "b") for x, y in ((3, 5), (4, 5), (5, 6), (4, 6), (3, 9), (4, 9), (5, 7), (4, 10))]


# heath potter wasp, Eumenes coarctatus, a female: black with yellow; a pear-shaped stalk of a waist, a round bell-shaped
# second ring with a yellow edge and two yellow slashes, wings folded lengthwise. The show pose: she builds her round
# clay pot with its rolled lip, big enough for one egg.
# https://pmc.ncbi.nlm.nih.gov/articles/PMC10208603 (key to the European Eumenes)
PAL2["potterwasp"] = dict(o=(36, 24, 34), k=(48, 38, 48), K=(80, 66, 76), h=(124, 110, 116), Y=(255, 226, 98), y=(242, 178, 50), u=(186, 112, 44),
                          w=(255, 252, 234), s=(224, 206, 176), S=(162, 136, 112), T=(222, 180, 128), t=(178, 134, 92), n=(122, 86, 66))


def big_potterwasp(f):
    a = Art()
    k = 1.0 if f < 2 else 0.74
    Q = zoom(k, 62)
    if f == 2:                                       # the pot: a ball, its neck and the wet lip
        m = a.part(ell(32, 9.4, 13.6, 8.6), "sTtn", bulge=0.8, cuts=(0.95, 0.62, 0.2))
        for y in (4, 7, 10, 13):                     # built up ring by ring
            a.line([(18, y - 1.6), (25, y + 0.4), (32, y + 1), (39, y + 0.4), (46, y - 1.6)], "t" if y < 9 else "n", clip=m, both=False)
        a.dots([(23, 5), (24, 5), (28, 3), (22, 8)], "w", both=False)
        a.part(ell(32, 15, 7.4, 4.0), "sTt", bulge=0.8, cuts=(0.7, 0.2))
        a.mark(ell(32, 15.6, 4.8, 2.3), "k")
        a.line([(28, 14), (32, 13), (36, 14)], "n", both=False)
    a.legs([Q(q) for q in ([(37, 16), (45, 12), (48, 6), (50, 4)] if f < 2 else [(37, 18), (43, 15), (41, 8), (38, 5)], [(38, 21), (49, 22), (54, 28), (57, 31)],
                           [(37, 26), (47, 35), (51, 47), (54, 51)])], "y", 1 if f == 1 else 0, 0.8, foot="u")
    d = f == 1
    a.line(Q([(33.6, 6), (37, 2.6), (43, 2 + d), (48, 6 + d)] if f < 2 else [(34, 8), (39, 6), (46, 6), (50, 10)]), "k", out="o", smooth=True)
    a.line(Q([(33.6, 6), (36, 3.4)] if f < 2 else [(34, 8), (37, 6.6)]), "y")
    # the stalk like a pear, then the bell
    m = a.body(Q([(32, 29), (33.4, 30), (35.6, 35), (36, 39), (34, 41), (32, 41.4)]), "hKk", bulge=1.0, cuts=(0.94, 0.5))
    a.mark(Q([(24, 38.4), (40, 38.4), (40, 43), (24, 43)]), "Y", m, smooth=False)
    a.dots([(int(p), int(q)) for p, q in Q([(34.4, 35.6)])], "y")
    m = a.body(Q([(32, 49), (38, 50), (37.6, 55), (35, 60), (32, 62)]), "Yyu", bulge=0.8, cuts=(0.8, 0.2))
    for y in (52.6, 56, 59):
        a.line(Q([(32, y + 0.8), (39, y - 1)]), "k", r=0.6, clip=m, smooth=False)
    m = a.body(Q([(32, 40.6), (36, 41.4), (41, 45.4), (42.4, 49.6), (41, 53), (36, 54), (32, 54.4)]), "hKkk", bulge=1.0, cuts=(0.97, 0.72, 0.24))
    a.mark(Q([(26, 51.4), (32, 52.6), (38, 51.4), (46, 48.6), (46, 56), (18, 56), (18, 48.6)]), "Y", m, smooth=False, both=False)
    a.mark(Q([(35, 45.4), (38, 45), (40, 48.4), (38, 49), (36, 47.4)]), "Y", m)
    a.line(Q([(37, 53.6), (42, 50.6)]), "y", clip=m)
    fw = [(0, 0), (2.8, 3), (4.2, 12), (4, 23), (1.4, 29), (-1.6, 26), (-3, 15), (-2.4, 4)]
    vs = ([(0, 0), (1.2, 12), (1.6, 27)], [(-1, 5), (-1, 16), (0, 26)])
    for i, (deg, s) in enumerate(((36 + 5 * f, k),) if f < 2 else ((52, 0.72),)):
        glass(a, fw, Q([(37.4, 18)])[0], deg, s, veins=vs, lead=("u", [(2, 3), (3.8, 12), (3.6, 23)]))
    m = a.body(Q([(32, 11.4), (36.6, 12), (39.4, 15.6), (39, 21.4), (36.4, 26), (32, 29.6)]), "hKkk", bulge=1.0, cuts=(0.97, 0.74, 0.24))
    a.mark(Q([(32, 11), (36.6, 11.6), (39, 15), (36, 14.4), (32, 13.6)]), "Y", m)
    a.mark(Q([(33.4, 23), (36, 22), (35.6, 24), (33.4, 24.8)]), "Y", m)
    a.dots([(int(p), int(q)) for p, q in Q([(37.6, 18.6)])], "Y")
    m = a.body(Q([(32, 4), (36, 4.4), (38, 7), (37, 10.6), (32, 11.6)]), "hKkk", bulge=0.9, cuts=(0.95, 0.7, 0.26))
    a.mark(Q([(32, 3.4), (34.6, 4), (34, 6), (32, 6.4)]), "Y", m)
    a.pair(ell(*Q([(37, 7.4)])[0], 1.5, 2.2, 8), "nk", bulge=1.0, cuts=(0.9,))
    a.dots([(int(Q([(26.4, 0)])[0][0]), int(Q([(0, 6.6)])[0][1]))], "w", both=False)
    return a


def mid_potterwasp(f):
    a = Art(32)
    a.legs([[(18, 8), (22, 6), (24, 3)], [(18.6, 11), (24, 12), (27, 16)], [(18, 13), (23, 18), (26, 25)]], "u", 0, out=None)
    a.line([(16.6, 3), (19, 1.4), (22, 1.6 + f)], "k", smooth=False)
    a.body([(16, 14), (17.4, 16), (17.6, 19), (16, 20)], "Kk")
    a.dots([(x, 18) for x in (14, 15, 16, 17)], "Y", both=False)
    m = a.body([(16, 25), (19, 25), (18, 29), (16, 30.8)], "Yy", cuts=(0.4,))
    a.dots([(x, 28) for x in range(14, 18)], "k", both=False)
    m = a.body([(16, 19.6), (18.4, 20), (21, 23), (20.6, 26), (16, 27)], "hKk", cuts=(0.97, 0.5))
    a.dots([(x, 25) for x in range(11, 21)], "Y", both=False)
    a.dots([(18, 22), (19, 22), (19, 23)], "Y")
    fw = [(0, 0), (1.8, 3), (2.4, 8), (1, 13.6), (-1.2, 12), (-1.6, 5)]
    for w in a.pair(turn(fw, (18.6, 9), (36, 92)[f], (1.0, 0.86)[f]), "s"):
        a.rim(w, "S", 1.0, lambda x, y: x > 19)
    a.line(turn([(1.4, 3), (2, 8), (1, 12)], (18.6, 9), (36, 92)[f], (1.0, 0.86)[f]), "u")
    a.body([(16, 6), (18.6, 6.4), (19.6, 9), (18, 13), (16, 14.6)], "hKk", cuts=(0.96, 0.6))
    a.dots([(x, 6) for x in (14, 15, 16, 17)] + [(13, 7), (18, 7), (15, 12), (16, 12)], "Y", both=False)
    a.body([(16, 2), (18.2, 2.4), (19, 4), (18, 5.8), (16, 6)], "hKk", cuts=(0.95, 0.6))
    a.dots([(15, 2), (16, 2), (15, 3), (16, 3)], "Y", both=False)
    a.dots([(18, 4)], "n")
    return a


FIELD2["potterwasp"] = (["....kk..", "...k..oo", ".....oky", ".....okk", ".....oyy", "....ookk", "..osokky", ".osso.ok", ".oso...o", ".oo...ok",
                         "......oy", "....ookk", "...oyykk", "...okkkk", "...oyyyy", "....ooky"],
                        ["....kk..", "...k..oo", ".....oky", ".....okk", ".ooooyyy", "osssokkk", ".oooskky", "....ooky", ".......o", "......ok",
                         "......oy", "....ookk", "...oyykk", "...okkkk", "...oyyyy", "....ooky"])
LEGS2["potterwasp"] = ("a", [(11, 4, 12, 3), (11, 8, 13, 10), (11, 9, 12, 12)])


# blue-winged grasshopper, Oedipoda caerulescens: stout, the colour of the stones, grey-brown with two or three dark
# bands across the wings; a notch in the upper edge of the thick thighs. The show pose: it flies up, and the hind
# wings are turquoise with a black band; when it lands they are gone.
# https://en.wikipedia.org/wiki/Oedipoda_caerulescens
PAL2["bluewing"] = dict(o=(42, 32, 40), k=(62, 48, 52), d=(98, 76, 72), t=(142, 116, 104), T=(184, 158, 138), H=(222, 202, 176), B=(48, 128, 190),
                        b=(92, 190, 224), W=(176, 232, 240), w=(255, 252, 240), r=(168, 98, 72))


def big_bluewing(f):
    a = Art()
    fly = f == 2
    if fly:
        a.legs([[(36, 16), (42, 10), (44, 5), (46, 3)]], "t", 0, 0.7)
        hip, knee, foot, toe = (36, 32), (43, 46), (40, 57), (42, 61)
    else:
        a.legs([[(37, 18), (45, 15), (50, 9), (52, 7)], [(37, 25), (48, 26), (53, 31), (56, 34)]], "t", 1 if f == 1 else 0, 0.8, foot="d")
        hip, knee, foot, toe = (37, 30), (50, 44 - f * 2), (55, 57 - f), (58, 59 - f)
    a.line([(33.6, 7), (38, 3.4), (43 + (f == 1), 2 + (f == 1))], "d", smooth=True, out="o")
    a.line([knee, foot, toe], "B", smooth=False, out="o")
    if fly:
        hw = [(0, 0), (6, 3), (11, 12), (11.6, 22), (7, 28.6), (0, 29), (-7, 24), (-11, 15), (-9, 5), (-4, 0)]
        T = lambda p: turn(p, (36, 25), 66, 0.92)
        ms = a.pair(T(hw), "Wbb", bulge=0.25, cuts=(0.93, 0.2))
        m = ms[0] | ms[1]
        for q in ([(0, 1), (5, 12), (6, 20)], [(0, 1), (1, 13), (1, 22)], [(-1, 1), (-4, 11), (-4, 20)], [(-2, 1), (-7, 9), (-8, 15)]):
            a.line(T(q), "B", clip=m)
        band = [(13, 14), (8, 18.4), (0, 21), (-7, 18), (-12, 11), (-13, 15), (-8, 22.4), (0, 26), (8, 24), (13, 20)]
        a.mark(T(band), "k", m)
        a.fill(only(a, a.mask(T([(12, 21), (8, 25), (0, 27), (-8, 23), (-12, 17), (-14, 28), (0, 34), (14, 30)])) , "bBW"), "W")
        a.fill(only(a, a.mask(T([(12, 21), (8, 25), (0, 27), (-8, 23), (-12, 17), (-14, 28), (0, 34), (14, 30)]))[:, ::-1], "bBW"), "W")
        fw = [(0, 0), (3.4, 2), (4.6, 12), (4.6, 26), (2.6, 32), (-1, 32.6), (-2.6, 24), (-2.6, 10), (-2, 2)]
        T = lambda p: turn(p, (36.4, 20), 108, 0.80)
        m = np.logical_or(*a.pair(T(fw), "HTtd", bulge=0.5, cuts=(0.97, 0.5, 0.1)))
        for y0, y1 in ((5, 9), (15, 19.6), (25, 27.6)):
            a.mark(T([(6, y0), (-4, y0 + 1), (-4, y1 + 1), (6, y1)]), "k", m, smooth=False)
    m = a.body([(32, 28), (37, 30), (37.6, 40), (35.4, 52), (32, 57.4)], "HTtd", bulge=1.0, cuts=(0.97, 0.55, 0.15))
    for y in range(33, 56, 4):
        a.line([(32, y + 1), (35, y), (38, y - 1)], "d", clip=m)
    if not fly:
        m = a.body([(32, 26), (37, 27), (39.4, 34), (39.6, 46), (38, 56), (35, 61.6), (32, 60.6)], "HTtd", bulge=0.7, cuts=(0.97, 0.55, 0.12))
        for y0, y1 in ((31, 35.6), (42, 47.4), (54, 56.6)):
            a.mark([(32, y0 + 1), (40, y0 - 1), (41, y1 - 1), (32, y1 + 1)], "k", m, smooth=False)
            a.mark([(32, y0 + 2), (36, y0 + 1), (36, y0 + 2.4), (32, y0 + 3.4)], "d", m, smooth=False)
        for x, y in ((35, 38), (37, 40), (34, 50), (37, 50), (36, 52), (34, 58)):
            a.dots([(x, y)], "d")
        a.line([(36, 28), (37, 44), (35, 60)], "d", clip=m)
        seam(a, 32, 32, 61, "k")
    dx, dy = knee[0] - hip[0], knee[1] - hip[1]
    L = math.hypot(dx, dy)
    ux, uy = dx / L, dy / L
    # the notch: the upper edge drops in one step past the middle
    th = [(hip[0] + ux * t * L - uy * -q, hip[1] + uy * t * L + ux * -q) + tuple(s) for t, q, s in
          ((0, 1.6, ()), (0.2, 3.8, ()), (0.46, 4.0, ()), (0.55, 3.6, (1,)), (0.57, 2.0, (1,)), (0.8, 1.7, ()), (1.02, 1.5, ()), (1.02, -1.5, ()),
           (0.75, -1.6, ()), (0.45, -2.8, ()), (0.2, -2.8, ()), (0, -1.6, ()))]
    a.pair(th, "HTtd", bulge=1.2, cuts=(0.95, 0.5, 0.1))
    m = a.mask(th) | a.mask(th)[:, ::-1]
    for t0 in (0.28, 0.66):
        x, y = hip[0] + ux * t0 * L, hip[1] + uy * t0 * L
        a.line([(x + uy * 5, y - ux * 5), (x - uy * 5, y + ux * 5)], "k", r=0.9, clip=m, smooth=False)
    a.mark(ell(knee[0], knee[1], 1.8), "k", m)
    m = a.body([(32, 14), (37, 15), (38, 20), (40, 27), (36, 30), (32, 32.4)], "HTtd", bulge=0.9, cuts=(0.96, 0.5, 0.12))
    a.line([(35, 15.6), (34, 20), (36, 28)], "d", clip=m)
    a.dots([(31, y) for y in range(16, 31)], "d", both=False)
    a.line([(33, 21.4), (39, 20.6)], "k", clip=m)
    a.dots([(37, 24), (37, 25), (34, 27)], "k")
    m = a.body([(32, 4.6), (35, 6), (38, 10.6), (37.4, 15), (32, 16.4)], "HTtd", bulge=0.9, cuts=(0.95, 0.5, 0.12))
    a.line([(33.4, 6), (34, 14)], "d", clip=m)
    a.pair(ell(37, 10, 1.7, 2.2, -16), "rk", bulge=1.0, cuts=(0.9,))
    a.dots([(26, 9), (37, 9)], "w", both=False)
    return a


def mid_bluewing(f):
    a = Art(32)
    if f:
        ms = a.pair([(18, 13), (25, 11.6), (30, 14), (30, 19), (26, 23), (21, 23), (18, 20)], "b")
        m = ms[0] | ms[1]
        a.line([(18, 15), (24, 16)], "B", clip=m)
        a.line([(18, 17), (23, 20)], "B", clip=m)
        a.line([(27.6, 12), (27.6, 18), (24.4, 21), (20, 22)], "k", r=1.0, clip=m)
        ms = a.pair([(18, 9.6), (24, 6.6), (29.4, 5.4), (30, 7.6), (25, 10.6), (18, 13)], "Tt", bulge=0.4)
        for x in (21, 25):
            a.line([(x, 5), (x + 1, 13)], "k", r=0.7, clip=ms[0] | ms[1], smooth=False)
        knee, foot, th = (21, 24), (20, 29), [(18, 15), (20, 16), (22, 23.6), (20.6, 25), (18, 20)]
    else:
        a.legs([[(18.6, 9), (23, 6), (25, 4)], [(19, 12), (24, 13), (27, 16)]], "d", 0, out=None)
        knee, foot, th = (25, 21), (28, 29), [(18.6, 14), (21, 13.6), (23, 16.6), (22.6, 18, 1), (26.2, 21), (25, 22.6), (22, 20), (19, 18)]
    a.line([knee, foot], "B", smooth=False)
    a.line([(17, 4), (19, 2), (21.6, 1.4)], "d", smooth=False)
    if f:
        m = a.body([(16, 13), (18.4, 14), (18, 24), (16, 28.6)], "HTt", cuts=(0.95, 0.4))
        for y in (17, 20, 23):
            a.line([(16, y), (18.6, y - 0.6)], "d", clip=m, smooth=False)
    else:
        m = a.body([(16, 12), (19, 13), (20, 18), (19.6, 27), (17.4, 30.6), (16, 30.4)], "HTt", bulge=0.8, cuts=(0.96, 0.4))
        for y in (15, 16, 21, 22, 27):
            a.line([(16, y + 0.4), (20, y)], "k", clip=m, smooth=False)
        seam(a, 16, 15, 30, "d")
    a.pair(th, "HTt", bulge=1.2, cuts=(0.9, 0.3))
    a.dots([(int(knee[0]), int(knee[1])), (21, 16 if not f else 20)], "k")
    a.body([(16, 7.4), (18.6, 8), (19.8, 13), (16, 15.8)], "HTt", cuts=(0.95, 0.4))
    a.dots([(15, y) for y in range(9, 15)] + [(18, 10), (13, 10)], "d", both=False)
    a.body([(16, 2.6), (17.8, 3.4), (19, 6), (18, 8), (16, 8.2)], "HTt", cuts=(0.95, 0.4))
    a.dots([(18, 5), (18, 6)], "k")
    return a


FIELD2["bluewing"] = (["", ".....o..", "......ot", ".....ott", ".....okt", "....ottn", "....ottn", "...ottnt", "...okkkk", "..ootttt", ".otottnt",
                       ".onnkkkk", ".okottnt", ".b.otttt", "b...okkk", ".....ooo"],
                      ["", ".....o..", "......ot", ".....ott", "oooo.okt", "otkttott", "oootkotn", "obkoobtt", "obbkbbon", ".obbkbot", ".obbbkon",
                       "..oobkot", "....ooon", ".....bot", ".....b.o", ""])
LEGS2["bluewing"] = ("n", [(11, 5, 12, 4), (12, 7, 13, 8)])

# grayling, Hipparchia semele: a large brown butterfly with a broad ochre band, broken by the veins; two black eyespots
# with white pupils on the fore wing, a small one on the hind wing; a wavy, pale-fringed hind wing. Settled, it
# shuts its marbled wings and is gone; the show pose flashes both eyes.
# https://www.ukbutterflies.co.uk/species.php?species=semele
PAL2["grayling"] = dict(o=(44, 28, 34), k=(38, 30, 42), d=(82, 60, 54), D=(116, 88, 70), b=(150, 120, 92), a=(228, 158, 82), A=(250, 204, 126), r=(178, 108, 62),
                        w=(255, 252, 238), g=(136, 118, 104), G=(196, 180, 158))


def big_grayling(f):
    a = Art()
    X = spread((0.72, 0.62, 1.0)[f])
    hind = X([(33, 31, 1), (45, 29.6), (54, 31.6), (59, 36.6), (59.4, 41), (57.4, 43.4), (57.6, 47.4), (54.4, 49.4), (53, 53.4), (49, 54), (46.6, 57.4), (41, 57),
              (36, 55), (34, 49, 1)])
    fore = X([(33, 23.6, 1), (41, 15), (50, 9.6), (57, 7.4), (61, 9.4), (62, 15), (61.4, 22), (59.6, 29), (57, 34.6), (47, 36), (33, 34, 1)])
    r, l = a.pair(hind, "bDd", bulge=0.22, cuts=(0.94, 0.42))
    m = r | l
    a.mark(X([(41, 34), (52, 34), (57, 37.6), (55.4, 45), (49.6, 51), (43, 53), (41, 49), (46.6, 45), (49.4, 40.6), (47, 38)]), "a", m)
    a.mark(X([(47, 36.6), (53.6, 37), (53, 42), (50.6, 43)]), "A", m)
    for q in ([(36, 34), (47, 38), (58, 41)], [(36, 36), (45, 43), (54, 48)], [(36, 38), (41, 46), (47, 54)], [(36, 33), (47, 33.4), (57, 36)]):
        a.line(X(q), "d", clip=m)
    a.mark(X(ell(48, 47.6, 1.7, 1.7)), "k", m)
    a.dots([(int(X([(48, 0)])[0][0]), 47)], "w")
    a.rim(m, "d", 2.0, lambda x, y: y > 36)
    a.rim(m, "G", 1.0, lambda x, y: y > 37)
    r, l = a.pair(fore, "bDd", bulge=0.22, cuts=(0.94, 0.42))
    m = r | l
    a.mark(X([(50, 12), (56.4, 10.6), (58.6, 15), (57.4, 25), (54, 33), (48.4, 33.6), (50.4, 26), (51.4, 18)]), "a", m)
    a.mark(X([(52, 13), (55.4, 12.6), (56, 20), (53.4, 26), (52, 20)]), "A", m)
    for q in ([(35, 25), (46, 20.6), (60, 19)], [(35, 27), (46, 26.6), (59, 26.4)], [(35, 29), (46, 31.4), (57, 32)], [(35, 24), (44, 17), (57, 10.6)]):
        a.line(X(q), "d", clip=m)
    a.line(X([(48.4, 12), (49.6, 18), (47.4, 26), (46, 34)]), "d", clip=m)
    a.rim(m, "d", 2.0, lambda x, y: x > 32 + 22 * (X([(33, 0)])[0][0] - 32) and y > 9)
    a.rim(m, "G", 1.0, lambda x, y: x > 32 + 26 * (X([(33, 0)])[0][0] - 32) and int(y) % 3)
    for x, y, q in ((54.6, 15.6, 2.6), (53, 28.4, 2.3)):
        a.mark(X(ell(x, y, q, q)), "k", m)
        a.dots([(int(X([(x, 0)])[0][0]), int(y - 0.4))], "w")
    dx = (0, 1, 2)[f]
    a.line([(33, 17), (36 + dx, 10), (41 + dx, 3)], "D", smooth=True)
    a.dots([(41 + dx, 3), (42 + dx, 2), (41 + dx, 2), (42 + dx, 3)], "k")
    a.dots([(42 + dx, 2)], "a")
    a.body([(32, 32), (34.6, 34), (34.8, 42), (33.8, 49), (32, 51)], "gDd")
    for y in (37, 40, 43, 46):
        a.line([(32, y), (35, y - 1)], "d")
    a.part(fuzz(a, a.mask(a.half([(32, 20), (35, 21.5), (35.8, 27), (34.8, 32), (32, 34)])), 5), "GgDd", bulge=0.9, cuts=(0.95, 0.6, 0.2))
    a.body([(32, 16), (34.8, 17), (34.8, 20), (32, 21)], "gD")
    a.dots([(34, 17), (34, 18)], "k")
    return a


def mid_grayling(f):
    a = Art(32)
    X = spread((1.0, 0.66)[f], 32)
    r, l = a.pair(X([(17, 16, 1), (24, 15), (28.6, 17.4), (29.6, 21), (27.6, 23.4), (26.4, 26.4), (23, 28.6), (19, 28), (17, 25, 1)]), "Dd", bulge=0.2, cuts=(0.4,))
    m = r | l
    a.mark(X([(20, 17.6), (26, 17.4), (28, 20), (26, 24.4), (21, 26.6), (21, 24), (24, 21), (22.6, 19.4)]), "a", m)
    a.line(X([(18, 18), (28, 21)]), "d", clip=m, smooth=False)
    a.line(X([(18, 19), (24, 26)]), "d", clip=m, smooth=False)
    a.dots([(int(X([(23.5, 0)])[0][0]), 24)], "k")
    r, l = a.pair(X([(17, 12.6, 1), (21, 8), (26, 4.6), (30, 4.6), (30.6, 9), (29.6, 14), (28.4, 18), (22, 18.4), (17, 17.4, 1)]), "Dd", bulge=0.2, cuts=(0.4,))
    m = r | l
    a.mark(X([(24.6, 6), (28.4, 5.4), (29, 9), (27.6, 14), (26, 17.4), (23, 17), (25, 12)]), "a", m)
    a.line(X([(18, 13), (24, 10.4), (30, 10)]), "d", clip=m, smooth=False)
    a.line(X([(18, 15), (29, 14.6)]), "d", clip=m, smooth=False)
    for y, x in ((7, 27), (12, 26)):
        q = int(X([(x, 0)])[0][0])
        a.dots([(q, y), (q, y + 1), (q - 1, y), (q - 1, y + 1)] if not f else [(q, y), (q, y + 1)], "k")
        a.dots([(q, y)], "w")
    a.line([(17, 9), (19, 5), (21, 1.4)], "D", smooth=False)
    a.dots([(21, 1), (20, 1)], "k")
    a.body([(16, 10.4), (17.6, 12), (17.6, 17), (17, 24), (16, 25)], "gD")
    a.body([(16, 8.6), (17.4, 9.4), (17.2, 11), (16, 11.4)], "g")
    return a


FIELD2["grayling"] = (["", ".....o..", "oooo..o.", "onaanooo", "onakanon", "onaaannn", ".oaannnn", ".onakann", "..oannnn", ".onnnnnn", ".oaannnn",
                       ".onaannn", ".onkanno", "..onano.", "...ooo..", ""],
                      ["", ".....o..", ".ooo..o.", ".onano.o", ".oakanon", ".oaaannn", "..oaannn", "..okannn", "...oannn", "..onnnnn", "..oaannn",
                       "..onaann", "..okanno", "...onao.", "....oo..", ""])


# large velvet ant, Mutilla europaea, a female: a wasp without wings, like a big furry ant; black head, a box-shaped
# brick-red thorax, a black velvet abdomen with silver bands, the front one whole, the next ones open in the middle.
# The show pose: she squeaks, rears her tail and shows the longest sting of the heath.
# https://en.wikipedia.org/wiki/Mutilla_europaea
PAL2["velvetant"] = dict(o=(34, 20, 34), k=(48, 36, 50), K=(74, 60, 80), h=(114, 100, 122), b=(70, 78, 120), H=(248, 142, 92), R=(212, 82, 54), r=(166, 52, 46),
                         d=(112, 34, 44), w=(255, 253, 244), s=(214, 208, 206), S=(158, 150, 158), n=(150, 88, 58))


def big_velvetant(f):
    a = Art()
    k = 1.0 if f < 2 else 0.88
    Q = zoom(k, 3)
    a.legs([Q(q) for q in ([(38, 20), (47, 16), (52, 9), (54, 6)], [(39, 26), (50, 26), (56, 33), (59, 36)], [(38, 32), (48, 41), (53, 53), (57, 57)])],
           "K", 1 if f == 1 else 0, 1.1, foot="n")
    for q in Q([(45.5, 17.5), (47.5, 26.5), (45.5, 39.5)]) if f != 1 else ():      # silver bristles on the legs
        a.dots([(int(q[0]), int(q[1]))], "s")
    d = f == 1
    a.line(Q([(34, 8), (40, 3.4), (45, 3.6 + d), (50, 8 + d * 1.4)]), "k", r=0.0, out="o", smooth=True)
    a.line(Q([(34, 8), (39, 4)]), "n", smooth=False)
    if f == 2:                                       # the sting
        a.line([(32, 53), (32, 62)], "n", both=False, smooth=False, out="o")
        a.dots([(32, 61), (32, 62)], "o", both=False)
        for q in ([(37, 61), (40.6, 59.4), (43, 56.4)], [(41, 62), (45, 60), (47.6, 56.6)]):
            a.line(q, "w")
    ab = Q([(32, 34), (36.4, 35), (43, 39.6), (45, 46), (42.4, 53.6), (36.4, 60), (32, 62)] if f < 2 else [(32, 34), (36.4, 35), (43, 39.6), (45, 45), (42, 52), (36, 57), (32, 58.6)])
    m = a.part(fuzz(a, a.mask(a.half(ab)), 4), "hKkk", bulge=1.0, cuts=(0.985, 0.76, 0.24))
    a.rim(m, "b", 1.0, lambda x, y: x > 36 and y > 40)
    def band(y, x0, x1, th, sag):
        a.mark(Q([(x0, y), (x1, y - sag), (x1, y - sag + th), (x0, y + th)]), "s", m, smooth=False)
        a.dots([(int(p), int(q)) for p, q in Q([((x0 + x1) / 2.0 - 1, y - sag / 2 + 0.6), ((x0 + x1) / 2.0 + 2, y - sag / 2 + 0.4)])], "w")
    band(38.6, 32, 43, 1.9, 1.0)
    band(46.4, 34.6, 46, 2.8, 2.0)
    band(52.6, 35, 45, 2.6, 2.4)
    for y in (43, 50.6, 56.4):
        a.line(Q([(32, y + 0.8), (37, y), (45, y - 3)]), "o", clip=only(a, m, "hKkb"))
    m = a.part(fuzz(a, a.mask(a.half(Q([(32, 13), (37, 13.4), (40, 17), (40, 24), (38.4, 31), (35, 34), (32, 34.6)]))), 5), "HRrd", bulge=1.0, cuts=(0.97, 0.62, 0.18))
    for x, y in ((35, 17), (37, 21), (34, 23), (36, 27), (34, 30), (38, 18), (33, 19)):          # coarse dents
        x, y = Q([(x + 0.5, y + 0.5)])[0]
        a.dots([(int(x), int(y))], "d")
    a.line(Q([(32, 14.6), (38, 14.4)]), "k", clip=m)
    m = a.part(fuzz(a, a.mask(a.half(Q([(32, 4), (36.4, 4.6), (39, 8), (37.6, 12.4), (32, 13.6)]))), 5), "hKkk", bulge=0.9, cuts=(0.95, 0.66, 0.24))
    a.pair(ell(*Q([(37.8, 8.4)])[0], 1.2, 1.6), "k")
    a.dots([(int(x), int(y)) for x, y in Q([(26.2, 7.4), (30, 6), (34, 9.6), (29.6, 10.4)])], "S", both=False)
    a.pair(Q([(33, 4.6), (35.4, 4), (34.6, 1.8, 1), (33, 2.8)]), "n")
    return a


def mid_velvetant(f):
    a = Art(32)
    a.legs([[(18.6, 10), (23, 8), (26, 4)], [(19, 13), (25, 13), (28, 17)], [(18.6, 16), (23, 20), (27, 28)]], "k", f, r=0.7, out=None, amp=1)
    a.line([(17, 4), (20, 1.6), (24, 3 + f)], "k", smooth=False)
    m = a.part(fuzz(a, a.mask(a.half([(16, 17), (18.6, 17.6), (22, 21), (22, 25), (19, 29.4), (16, 30.6)])), 4), "hKk", cuts=(0.97, 0.6))
    a.dots([(x, 19) for x in range(12, 20)] + [(20, 23), (21, 22), (19, 23), (11, 23), (10, 22), (12, 23), (18, 26), (19, 26), (20, 25), (13, 26), (12, 26), (11, 25)],
           "s", both=False)
    a.dots([(13, 19), (11, 22), (12, 25)], "w", both=False)
    m = a.part(fuzz(a, a.mask(a.half([(16, 6.6), (18.8, 7), (20, 10), (19, 15.4), (16, 17)])), 5), "HRr", cuts=(0.95, 0.5))
    a.dots([(17, 9), (18, 12), (16, 14), (14, 11)], "d", both=False)
    a.body([(16, 2.4), (18.4, 2.8), (19.2, 4.6), (18, 6.4), (16, 6.8)], "hKk", cuts=(0.95, 0.5))
    a.dots([(14, 4), (17, 5)], "S", both=False)
    return a


FIELD2["velvetant"] = (["....kk..", "...k..oo", ".....okk", ".....okk", "......oo", "....orrr", "....orrr", "....orrr", ".....orr", "...ookkk", "...okwww",
                        "..okkkkk", "..owwkkk", "..okkkkk", "...owwkk", "....okkk"], None)
LEGS2["velvetant"] = ("k", [(11, 4, 12, 3), (12, 2, 13, 1), (12, 6, 13, 7), (12, 8, 13, 10), (13, 7, 14, 8), (13, 10, 14, 12)])


# European mantis, Mantis religiosa, green: a three-cornered head with the eyes at its corners, a long thin neck
# shield, two folded catching arms with spines, long green wings over the back. The show pose: its threat: the wings
# up like sails, the arms apart, and on the inside of each a black eye with a white heart. A foam egg case, a tiny
# nymph, the last skin with the green one out of it.
# https://en.wikipedia.org/wiki/European_mantis
PAL2["mantis"] = dict(o=(26, 54, 42), H=(226, 246, 138), G=(158, 214, 84), g=(100, 172, 66), d=(56, 118, 60), k=(38, 40, 50), w=(255, 255, 240), s=(224, 238, 190),
                      S=(160, 192, 134), a=(236, 176, 78), t=(214, 184, 132), T=(170, 132, 90), n=(110, 80, 62), c=(246, 232, 190))


def mantis_arm(a, sh, el, wr, tip, spot=False, kw=1.0):
    """A catching arm: the long hip joint, the thick thigh with its spines, the shin folded back, on the right side."""
    for p, q, r, c in ((wr, tip, 0.7 * kw, "Gd"),):
        m = a.stroke([p, q], r)
        a.part(m, c, bulge=1.0)
    def taper(p, q, r0, r1):
        m = np.zeros((a.h, a.w), bool)
        for i in range(17):
            t = i / 16.0
            m |= a.mask(ell(p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t, r0 + (r1 - r0) * t))
        return m
    a.part(taper(sh, el, 1.3 * kw, 1.7 * kw), "HGgd", bulge=1.1, cuts=(0.95, 0.55, 0.15))
    m = a.part(taper(el, wr, 2.6 * kw, 1.4 * kw), "HGgd", bulge=1.0, cuts=(0.95, 0.6, 0.15))
    if spot:
        c = (sh[0] + (el[0] - sh[0]) * 0.42, sh[1] + (el[1] - sh[1]) * 0.42)
        a.mark(ell(c[0], c[1], 2.9, 2.5), "k", both=False)
        a.mark(ell(c[0], c[1], 1.2, 1.1), "w", both=False)
    return m


def big_mantis(f):
    a = Art()
    k = 0.84                                          # the whole insect a little smaller: the feelers need the room
    Q = zoom(k, 62)
    yy = lambda y: Q([(0, y)])[0][1]
    if f == 2:
        fw = [(0, 0), (5, 3), (8, 13), (8, 25), (4, 32), (-1, 33), (-4, 26), (-4, 12)]
        hw = [(0, 0), (6, 4), (10, 14), (9, 25), (3, 30), (-6, 27), (-11, 18), (-10, 7), (-4, 0)]
        a.legs([Q(q) for q in ([(34, 38), (43, 46), (47, 55), (50, 59)], [(34, 42), (39, 50), (41, 58), (43, 62)])], "g", 0, 0.7)
        m = glass(a, hw, Q([(35, 33)])[0], 70, 0.88, ramp="s", veins=([(0, 1), (5, 13), (6, 26)], [(0, 1), (1, 14), (1, 29)], [(-1, 2), (-4, 13), (-4, 26)],
                                                                      [(-2, 2), (-8, 11), (-8, 21)], [(9, 11), (0, 14), (-10, 12)], [(9, 19), (0, 22), (-9, 19)]))
        T = lambda p: turn(p, Q([(35, 31)])[0], 116, 0.76)
        m = np.logical_or(*a.pair(T(fw), "HGgd", bulge=0.4, cuts=(0.97, 0.45, 0.05)))
        for q in ([(0, 1), (4, 13), (4.6, 30)], [(-1, 3), (-0.6, 15), (1, 31)], [(6, 7), (3, 12)], [(7, 16), (3, 21)]):
            a.line(T(q), "d", clip=m)
        m = a.body(Q([(32, 32), (35.6, 34), (36.4, 42), (35, 52), (33, 59.4), (32, 60)]), "HGgd", bulge=1.0, cuts=(0.96, 0.6, 0.15))
        for y in (38, 42.4, 46.8, 51.2, 55):
            a.line(Q([(32, y + 0.8), (37, y - 0.8)]), "d", clip=m)
        pro = [(32, 11), (34, 12), (36, 15), (35, 20), (34.4, 27), (35, 32), (32, 33.4)]
        arms = [((35, 15), (45, 21), (52, 13), (47, 6))]
    else:
        d = f * 1.4
        a.legs([Q(q) for q in ([(35, 29), (47, 25), (56, 33), (61, 37)], [(35, 34), (46, 41), (52, 53), (57, 58)])], "g", f, 0.7)
        a.pair(Q([(32.6, 57), (34, 57), (36, 61), (35, 62)]), "g", smooth=False)
        a.body(Q([(32, 30), (36, 31), (37, 44), (35, 57), (32, 60)]), "HGgd")
        m = a.body(Q([(32, 27), (35.6, 28), (38.4, 33), (39.6, 44), (38.4, 53), (35, 60), (32, 60.6)]), "HGgd", bulge=0.75, cuts=(0.985, 0.62, 0.14))
        a.line(Q([(37.4, 32), (38.2, 44), (36.6, 55)]), "d", clip=m)
        a.line(Q([(34.6, 31), (35.2, 44), (34, 57)]), "d", clip=m)
        for y in (34, 38.8, 43.6, 48.4, 53.2):
            a.line(Q([(35, y), (38, y + 1.4)]), "d", clip=m, smooth=False)
        a.rim(m, "H", 1.0, lambda x, y: x > 35.4 and y < yy(52))
        seam(a, 32, yy(33), yy(60), "d", "H", 0, 12)
        pro = [(32, 11), (33.8, 12), (35.8, 15), (35, 19), (33.8, 24), (34.4, 28.4), (32, 30)]
        arms = [((35, 16), (43.6, 21 - d), (46.4, 10 - d), (41.6, 15 - d))]
    for arm in arms:
        sh, el, wr, tip = Q(arm)
        t = Art()
        mantis_arm(t, sh, el, wr, tip, f == 2, 0.88)
        for i in range(1, 5):                         # the spines on the inner side of the thigh
            q = i / 5.0
            x, y = el[0] + (wr[0] - el[0]) * q, el[1] + (wr[1] - el[1]) * q
            t.dots([(int(x - 2.1 + q), int(y))], "o", both=False)
        for y in range(64):
            for x in range(64):
                if t.p[y][x]:
                    a.p[y][x] = t.p[y][x]
                    a.p[y][63 - x] = t.p[y][x]
    a.body(Q(pro), "HGgd", bulge=1.0, cuts=(0.94, 0.55, 0.12))
    a.dots([(31, y) for y in range(int(yy(14)), int(yy(29)))], "d", both=False)
    # the feelers: threads as long as the neck shield, in an open bow
    e = f == 1
    a.line([(33.4, 14), (35.4, 8), (40, 3.6), (46, 1.6 + e), (52, 2.4 + e * 1.6)] if f < 2 else [(33.4, 14), (35.6, 8), (41, 4), (48, 2.4), (55, 4)], "T", smooth=True)
    m = a.body(Q([(32, 4), (35, 3.6), (37.6, 4.4), (37, 7), (34, 10), (32, 11.6)]), "HGg", bulge=0.8, cuts=(0.9, 0.35))
    x, y = Q([(37.4, 5.4)])[0]
    a.pair(ell(x, y, 1.6, 2.0, 24), "HG", bulge=1.1, cuts=(0.7,))
    a.dots([(int(x), int(y))], "k")
    a.dots([(31, 15), (32, 15)], "g", both=False)
    a.dots([(33, 17), (30, 17)], "a", both=False)
    return a


def mid_mantis(f):
    a = Art(32)
    Q = zoom(0.86, 31, 32)
    n = lambda x, y: (int(Q([(x + 0.5, 0)])[0][0]), int(Q([(0, y + 0.5)])[0][1]))
    a.legs([Q(q) for q in ([(17.6, 14), (24, 12), (29, 17), (31, 19)], [(17.6, 17), (23, 21), (27, 27)])], "d", 0, out=None)
    if f:
        for w in a.pair(Q([(17, 16), (24, 14), (31, 16), (31, 21), (25, 25), (18, 21)]), "s"):
            a.rim(w, "S", 1.0, lambda x, y: x > 18)
        for q in ([(18, 17), (30, 19)], [(18, 18), (26, 23)]):
            a.line(Q(q), "S", smooth=False)
        a.pair(Q([(17.4, 15), (23, 9.6), (30, 6.4), (31.4, 8.6), (27, 13), (18, 17)]), "Ggd", bulge=0.5, cuts=(0.8, 0.2))
        m = a.body(Q([(16, 15), (18, 16), (18, 23), (16, 30)]), "HGg", cuts=(0.95, 0.4))
        for y in (20, 23, 26):
            a.dots([(17, y), (14, y)], "d", both=False)
        arm = Q([(17.6, 7.6), (22, 10), (24.6, 5), (22.4, 2.6)])
    else:
        m = a.body(Q([(16, 13), (18.4, 14), (19.8, 18), (19.4, 25), (17.4, 30), (16, 30.6)]), "HGgd", bulge=0.8, cuts=(0.97, 0.55, 0.1))
        a.line(Q([(18.4, 16), (18.6, 22), (17.6, 28)]), "d", clip=m)
        a.dots([(15, y) for y in range(18, 30)], "d", both=False)
        arm = Q([(17.6, 8), (21.8, 10), (22.8, 4.6), (20.8, 7)])
    a.line(arm[2:], "g", smooth=False, out="o")
    a.line(arm[:2], "G", r=0.75, smooth=False, out="o")
    a.line(arm[1:3], "G", r=1.0, smooth=False, out="o")
    a.line([(arm[1][0] + 1, arm[1][1]), (arm[2][0] + 0.6, arm[2][1] + 0.6)], "g", smooth=False)
    if f:
        x, y = n(19, 8)
        a.dots([(x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1)], "k")
        a.dots([(x, y)], "w")
    a.body(Q([(16, 5), (17.6, 6.4), (17, 10), (17.2, 14), (16, 15)]), "HGg", cuts=(0.9, 0.3))
    a.line([(17, 6), (18.4, 3), (21, 1.2), (25, 1.2 + f * 0.8)], "T", smooth=False)
    a.body(Q([(16, 2), (18.8, 1.4), (18.4, 3.6), (16, 5.8)]), "HG", cuts=(0.6,))
    a.dots([(18, 6)], "k")
    return a


FIELD2["mantis"] = (["....oGkG", "....ooGG", "..oGo.oG", "..oGo.oG", "..oGo.og", "..oGGooG", "...ooGoG", ".....ooG", ".....oGG", "....oGGg", "....oGGg",
                     "....oGGg", "....oGGg", "....oGGg", ".....oGg", "......oo"],
                    [".oo.oGkG", "oGGoooGG", ".oGo..oG", ".oGGo.oG", "..oGooog", "..ookGoG", ".oGowkoG", "oGGGGooG", "oGgGGGoG", ".osssooG", ".ossssoG",
                     "..ossooG", "...oo.oG", "......oG", "......oG", ".......o"])
LEGS2["mantis"] = ("g", [(12, 9, 13, 8), (12, 12, 13, 13)])


def stage_mantis(k):
    a = Art(32)
    if k == 0:                                        # the foam case on a dry stem
        for q in ([(21, 31), (20, 16), (22, 1)], [(26, 31), (27, 18), (30, 7)]):
            a.line(q, "T", r=0.9, both=False, smooth=True, out="o")
            a.line([(x - 0.6, y) for x, y in q], "t", both=False, smooth=True)
        m = a.part([(12, 4.4), (17, 4), (21, 7), (22.4, 14), (21.6, 22), (18, 27), (12.6, 27.6), (8, 24), (6.4, 16), (8, 8)], "cttT", bulge=0.9, cuts=(0.95, 0.62, 0.25))
        for i, y in enumerate(range(7, 27, 3)):
            a.line([(6, y + 1.4), (13, y - 0.6), (22, y + 1.4)], "T", clip=m, both=False)
            a.dots([(10, y + 1), (17, y + 1)], "c", both=False)
        a.line([(14, 5), (14.6, 16), (14, 27)], "n", clip=m, both=False)                      # the seam where they come out
        a.line([(12.6, 6), (13, 16), (12.6, 26)], "c", clip=m, both=False)
    elif k == 1:                                      # like a small ant with folded arms, tail up
        a.line([(3, 29), (15, 25), (30, 23)], "T", r=0.9, both=False, smooth=True, out="o")
        a.line([(3, 28), (15, 24), (30, 22.2)], "t", both=False, smooth=True)
        a.legs([[(17.4, 14), (22, 11), (25, 16), (26, 20)], [(17.6, 16), (22, 19), (24, 24)]], "T", 0, None)
        m = a.body([(16, 14), (18, 15), (19.4, 19), (18.6, 23), (17, 25.6), (16, 26)], "ctTn", bulge=1.0, cuts=(0.95, 0.55, 0.2))
        for y in (18, 20.4, 22.8):
            a.line([(16, y + 0.4), (20, y - 0.6)], "n", clip=m, smooth=False)
        for q, r in (([(20.6, 10), (18.8, 12.4)], 0.0), ([(17.4, 9), (20.4, 12)], 0.6), ([(20.4, 12), (21.4, 7)], 0.9)):
            a.line(q, "t", r=r, smooth=False, out="o")
        a.body([(16, 7), (17.4, 8), (17, 12), (17.4, 15), (16, 15.6)], "ctT", cuts=(0.9, 0.3))
        a.line([(16.6, 3), (20, 1.2), (24, 1.6), (27, 4), (28, 7)], "T", smooth=False)
        a.body([(16, 2.6), (19, 2.2), (19, 4.6), (17, 6.8), (16, 7.6)], "ctT", bulge=0.9, cuts=(0.85, 0.2))
        a.pair(ell(19, 3.6, 1.2, 1.5, 20), "k")
        a.dots([(12, 3)], "w", both=False)
    else:                                             # head down out of the old skin that hangs on a stem
        a.line([(3, 3), (16, 2.4), (30, 4)], "T", r=1.0, both=False, smooth=True, out="o")
        a.line([(3, 2.4), (16, 1.6), (30, 3.2)], "t", both=False, smooth=True)
        a.legs([[(17, 9), (22, 7), (24, 4)], [(17, 7), (20, 5), (20, 3)]], "t", 0, None)
        m = a.body([(16, 4), (17.8, 5), (18.6, 9), (17.8, 14), (16, 15.4)], "wctT", bulge=0.9, cuts=(0.93, 0.5, 0.15))
        for y in (7, 9.4, 11.8):
            a.line([(16, y + 0.4), (19, y - 0.4)], "T", clip=m, smooth=False)
        a.legs([[(17.6, 18), (23, 16), (26, 12)], [(17.6, 20), (23, 20), (27, 17)]], "g", 0, None)
        a.pair([(17, 15), (19.6, 15), (21.4, 13), (21, 17.4), (18.6, 21), (17, 20)], "sS", bulge=0.5, cuts=(0.5,))                          # the wings, still crumpled
        a.body([(16, 13.6), (18, 14.4), (18.4, 18), (17, 21), (16, 21.4)], "HGg", cuts=(0.9, 0.3))
        for q, r in (([(17, 24), (21, 21.6)], 0.6), ([(21, 21.6), (22, 27.4)], 1.0), ([(22, 27.4), (20, 25)], 0.0)):
            a.line(q, "G", r=r, smooth=False, out="o")
        a.body([(16, 20), (17.2, 21), (17.6, 25), (16, 27.4)], "HGg", cuts=(0.9, 0.3))
        a.body([(16, 25.6), (18, 26.6), (19.2, 29), (18, 30.4), (16, 30)], "HGg", bulge=0.9, cuts=(0.9, 0.3))
        a.pair(ell(18.8, 29, 1.2, 1.3), "H")
        a.dots([(19, 29)], "k")
    return a

# field cricket, Gryllus campestris, the male: heavy, shining black, a head as round as a ball and wider than the neck
# shield; short brown wings, richly veined, with a yellow band at their base; two long tail threads; thick jumping
# thighs. The show pose: he sings at his door, the wings raised and rubbed.
# https://en.wikipedia.org/wiki/Gryllus_campestris
PAL2["fieldcricket"] = dict(o=(28, 20, 32), k=(42, 34, 46), K=(70, 58, 72), h=(118, 104, 118), H=(190, 180, 190), y=(248, 192, 74), Y=(255, 230, 138), t=(184, 122, 66),
                            b=(130, 80, 54), n=(90, 54, 46), r=(178, 60, 46), w=(255, 252, 238), s=(226, 208, 170), S=(178, 146, 106))


def big_fieldcricket(f):
    a = Art()
    st = f == 1
    a.legs([[(38, 18), (47, 15), (51, 9), (53, 6)], [(40, 25), (50, 26), (54, 32), (56, 35)]], "K", 1 if st else 0, 1.1)
    hip, knee, foot, toe = (39, 34), (53, 45 - st * 2), (54, 57 - st), (57, 60 - st)
    a.line([(33.6, 7), (38, 2.6), (46, 1.6 + st), (55, 5 + st * 1.4), (60.6, 13 + st), (62, 23 + st)], "n", smooth=True)
    a.line([(34.6, 53), (37.6, 57), (39 + st, 62)], "n", smooth=True, out="o")                 # the tail threads
    a.line([knee, foot, toe], "K", r=0.8, smooth=False, out="o")
    if f != 1:
        for y in (48, 51, 54):
            a.dots([(56, y)], "k")
    def thigh():
        dx, dy = knee[0] - hip[0], knee[1] - hip[1]
        L = math.hypot(dx, dy)
        ux, uy = dx / L, dy / L
        th = [(hip[0] + ux * t * L - uy * q, hip[1] + uy * t * L + ux * q) for t, q in
              ((0, -1.8), (0.2, -4.2), (0.45, -4.0), (0.75, -2.2), (1.02, -1.7), (1.02, 1.6), (0.75, 1.8), (0.45, 3.4), (0.2, 3.2), (0, 1.8))]
        a.pair(th, "hKkk", bulge=1.1, cuts=(0.95, 0.66, 0.24))
        m = a.mask(th) | a.mask(th)[:, ::-1]
        a.line([(hip[0] + ux * t * L - uy * 2.4, hip[1] + uy * t * L + ux * 2.4) for t in (0.1, 0.45, 0.8)], "r", clip=m)
    m = a.body([(32, 28), (38, 30), (39, 42), (37, 51), (33, 55.4), (32, 55.4)], "hKkk", bulge=0.9, cuts=(0.97, 0.72, 0.25))
    for y in (47, 50, 53):
        a.line([(32, y + 1), (36, y), (40, y - 1.4)], "o", clip=m)
    wing = [(-5, 0), (2, 0), (4.4, 6), (4.6, 16), (2.4, 23), (-2.6, 25), (-5, 22)]
    if f == 2:
        thigh()
        T = lambda p: turn(p, (37, 28), 30, 1.0)
        ms = a.pair(T(wing), "Stbn", bulge=0.5, cuts=(0.96, 0.4, 0.05))
        m = ms[0] | ms[1]
        for q in ([(56, 22), (59.6, 28), (60, 35)], [(52, 26), (54.4, 30), (54.6, 34)]):
            a.line(q, "w")
    else:
        m = a.body([(32, 27), (40, 27), (42, 33), (41.6, 44), (38.4, 50.4), (32, 51.6)], "Stbn", bulge=0.6, cuts=(0.975, 0.45, 0.05))
        T = lambda p: [(37 + q[0], 28 + q[1]) for q in p]
    a.mark(T([(-7, -2), (6, -2), (6, 3.4), (-7, 4)]), "y", m, smooth=False)
    a.line(T([(-4, 0.4), (3, 0.4)]), "Y", clip=m, smooth=False)
    for q in ([(-4, 5), (0, 7), (3.4, 5)], [(-4.4, 9), (-1, 11), (2, 9), (4, 10)], [(-1, 11), (-2, 16), (1, 19), (3, 14), (2, 9)], [(-4.4, 13), (-2, 16)],
              [(1, 19), (-1, 24)], [(-4, 20), (0.6, 20)], [(3, 5), (4, 18)]):
        a.line(T(q), "n", clip=m)
    if f < 2:
        seam(a, 32, 28, 51, "n")
        thigh()
    m = a.body([(32, 16.6), (39.6, 16.6), (41.6, 20), (41.4, 26), (39, 28.4), (32, 28.8)], "hKkk", bulge=0.9, cuts=(0.96, 0.72, 0.24))
    a.dots([(31, y) for y in range(18, 28)], "o", both=False)
    a.mark(ell(36.6, 22, 1.8, 1.2), "o", m)
    a.dots([(24, 19), (25, 18), (24, 20)], "H", both=False)
    m = a.body([(32, 3.6), (37, 4.4), (41, 9), (41, 14), (38, 17), (32, 17.6)], "hKkk", bulge=1.1, cuts=(0.95, 0.74, 0.22))
    a.pair(ell(40, 9.4, 1.4, 2.0, -10), "n")
    a.dots([(25, 7), (26, 6), (27, 5), (25, 8)], "H", both=False)
    a.dots([(26, 7)], "w", both=False)
    a.line([(33, 5.6), (35, 5)], "n", smooth=False)
    a.dots([(32, 8), (31, 8)], "y", both=False)
    return a


def mid_fieldcricket(f):
    a = Art(32)
    a.legs([[(19, 9), (23, 7), (26, 4)], [(20, 13), (25, 13), (27, 17)]], "k", 0, r=0.7, out=None)
    a.line([(17, 26), (19, 30.4)], "n", smooth=False)
    a.line([(17, 4), (20, 1.4), (26, 2 + f), (30, 7 + f)], "n", smooth=False)
    a.line([(26, 22 - f), (27, 29 - f)], "k", r=0.7, smooth=False)
    a.body([(16, 14), (19, 15), (19, 23), (16, 27.4)], "Kk")
    if f:
        ms = a.pair(turn([(-2, 0), (1.4, 0), (2.6, 4), (2, 10), (-1.4, 12), (-2.4, 8)], (18.6, 14), 30), "Stb", bulge=0.6, cuts=(0.95, 0.3))
        m = ms[0] | ms[1]
    else:
        m = a.body([(16, 13), (20.4, 13), (21, 18), (19.4, 25), (16, 25.8)], "Stb", bulge=0.6, cuts=(0.97, 0.3))
        for q in ([(16, 18), (20, 17)], [(18, 18), (18, 22), (20, 20)], [(16, 23), (19, 22)]):
            a.line(q, "n", clip=m, smooth=False)
    a.fill(a.mask([(8, 13), (24, 13), (24, 15.4), (8, 15.4)], False), "y", m)
    a.pair([(19.6, 16), (22.4, 15.4), (26.8, 21 - f), (25.6, 23 - f), (22, 21.6), (19.6, 19)], "hKk", bulge=1.1, cuts=(0.94, 0.5))
    m = a.body([(16, 8), (20.4, 8), (21, 11), (20, 13.4), (16, 13.8)], "hKk", cuts=(0.94, 0.5))
    a.body([(16, 1.8), (19.4, 2.4), (21, 5), (20, 8), (16, 8.6)], "hKk", cuts=(0.94, 0.5))
    a.dots([(12, 4), (13, 3)], "w", both=False)
    a.dots([(20, 5)], "n")
    return a


FIELD2["fieldcricket"] = (["..nnnooo", ".n..okkk", "n..okkkk", "n..okkkk", "...ooooo", "...okkkk", "...okkkk", "...oyyyy", "..okanan", ".okkonan",
                           ".okoanan", ".oo.onan", ".o..okkk", ".o...okk", "....n.oo", "...n...."],
                          ["..nnnooo", ".n..okkk", "n..okkkk", "n..okkkk", "...ooooo", "...okkkk", "...okkkk", "..oyyyyo", ".onanaok", "onankokk",
                           "oano.okk", ".oo..okk", ".o..okkk", "....o.kk", "....n.oo", "...n...."])
LEGS2["fieldcricket"] = ("o", [(13, 5, 14, 4)])
DOTS2["fieldcricket"] = [(4, 1, "s"), (5, 1, "s"), (4, 2, "s")]


# garden tiger, Arctia caja: chocolate-brown fore wings with a net of cream-white rivers, never twice the same; orange-red
# hind wings with blue-black spots; a brown furry back with a red collar, a red abdomen with black bars; white feelers.
# Pale green eggs in a flat patch; the "woolly bear": long black hair with white tips, rust-red at the sides; a
# dark pupa in a loose web of hair. The show pose: the sudden red.
# https://en.wikipedia.org/wiki/Garden_tiger_moth
PAL2["gardentiger"] = dict(o=(42, 22, 32), k=(52, 38, 52), n=(98, 58, 48), N=(130, 80, 58), c=(255, 242, 214), C=(222, 200, 170), R=(250, 130, 64), r=(222, 80, 48),
                           d=(152, 46, 46), b=(58, 70, 128), w=(255, 254, 246), L=(176, 214, 128), l=(118, 168, 84), g=(72, 114, 68), G=(204, 226, 188))


def big_gardentiger(f):
    a = Art()
    if f == 2:
        fw = [(34, 19, 1), (43, 12.6), (53, 8), (61, 7.6), (61.6, 11), (58, 19), (52, 27), (45, 31.6), (35, 31, 1)]
        hw = [(34, 28, 1), (45, 28.6), (54, 30), (58.6, 36), (57, 44), (50, 50), (41, 51), (35, 45, 1)]
        riv = [[(35, 25), (43, 24), (50, 15), (53, 8)], [(43, 24), (47, 31)], [(43, 24), (41, 13)], [(50, 15), (60, 17)], [(47, 19), (54, 25)], [(56, 16), (60, 9)]]
    else:
        d = f * 1.6
        fw = [(34, 19, 1), (43, 20 - d), (52, 28 - d * 1.4), (59.4, 41 - d * 1.6), (59, 46 - d), (53, 50 - d * 0.4), (44, 51), (36, 46, 1)]
        hw = [(35, 36), (47, 44), (53, 48), (51, 53), (44, 56), (36, 52)]
        riv = [[(34, 34), (42, 32), (49, 37 - d), (58, 38 - d * 1.4)], [(42, 32), (44, 20 - d)], [(49, 37 - d), (52, 28 - d)], [(42, 32), (40, 47)], [(49, 37 - d), (47, 51)],
               [(41, 40), (47, 44), (59, 46 - d)], [(55, 38 - d), (54, 49)]]
    r, l = a.pair(hw, "Rrd", bulge=0.3, cuts=(0.8, 0.2))
    m = r | l
    if f == 2:
        for x, y, q in ((41, 34, 2.3), (49, 35, 2.8), (54.6, 39, 2.0), (46.4, 43.6, 2.7), (39.6, 45.6, 1.9)):
            a.mark(ell(x, y, q + 0.8, q + 0.6), "k", m)
            a.mark(ell(x, y, q - 0.7, q - 0.9), "b", m)
        a.rim(m, "R", 1.0, lambda x, y: y > 32 and x > 38)
    r, l = a.pair(fw, "Nn", bulge=0.3, cuts=(0.55,))
    m = r | l
    for i, q in enumerate(riv):
        a.line(q, "c", r=1.05 if i < 4 else 0.8, clip=m)
    for y, x in zip(*np.nonzero(m)):                  # the rivers in the shade
        if a.p[y][x] == "c" and (y + (x if x > 32 else 63 - x)) % 9 == 0:
            a.p[y][x] = "C"
    a.rim(m, "c", 1.0, lambda x, y: x > 54 and int(y) % 5 < 2)
    ab = [(32, 28), (37.6, 30), (38, 40), (36, 50), (32, 56.6)]
    m = a.body(ab, "Rrd", bulge=1.0, cuts=(0.86, 0.25))
    for y in (34.6, 39, 43.4, 47.6, 51.4):
        a.mark([(29, y), (32, y + 0.8), (35, y), (34, y + 2.2), (30, y + 2.2)], "k", m, smooth=False)
        a.line([(32, y + 2.8), (38, y + 1.4)], "d", clip=only(a, m, "Rr"))
    th = fuzz(a, a.mask(a.half([(32, 13), (38, 14), (41, 20), (39.6, 27), (36, 31), (32, 32)])), 4)
    m = a.part(th, "CNnk", bulge=1.0, cuts=(0.985, 0.62, 0.14))
    a.mark([(24, 13), (32, 14.4), (40, 13), (41, 16), (32, 17), (23, 16)], "r", m, both=False)
    a.line([(32, 15), (38, 14)], "R", clip=m)
    a.line([(36, 18), (37, 24), (34.6, 30)], "k", clip=m)
    e = f == 1
    q = [(34, 10), (39, 6.6), (45, 4.6 + e), (50, 5 + e)] if f < 2 else [(34, 10), (37, 5), (42, 2.6), (48, 2)]
    a.line(q, "w", out="o", smooth=True)
    a.body([(32, 6.8), (35.4, 7.8), (36.8, 11), (35, 14), (32, 14.6)], "Nnk", bulge=0.9, cuts=(0.9, 0.3))
    a.pair(ell(36, 10.8, 1.4, 1.7), "k")
    a.dots([(27, 10)], "w", both=False)
    return a


def mid_gardentiger(f):
    a = Art(32)
    if f:
        hw = [(17, 14), (24, 14), (28.4, 17), (27.4, 21.6), (22, 24.6), (17, 22)]
        fw = [(17, 9.6, 1), (22, 6), (29.6, 3.6), (30, 6), (27, 12), (22, 15.4), (17, 15.4, 1)]
        riv = [[(17, 13), (21, 12), (25, 7), (26, 4)], [(21, 12), (23, 15)], [(21, 12), (20, 7)], [(25, 7), (29, 9)]]
    else:
        hw = [(17, 18), (24, 22), (26, 24.6), (24, 27.6), (18, 27)]
        fw = [(17, 9, 1), (22, 10), (27, 16), (29.4, 22), (27, 24.6), (21, 25), (17, 22, 1)]
        riv = [[(17, 17), (21, 16), (25, 18), (29, 19)], [(21, 16), (22, 10)], [(25, 18), (26, 14)], [(21, 16), (20, 25)], [(25, 18), (24, 25)]]
    ms = a.pair(hw, "Rr", bulge=0.4, cuts=(0.5,))
    if f:
        for x, y in ((21, 17), (25, 18), (23, 21)):
            a.dots([(x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1)], "k")
            a.dots([(x, y)], "b")
    ms = a.pair(fw, "Nn", bulge=0.3, cuts=(0.5,))
    m = ms[0] | ms[1]
    for q in riv:
        a.line(q, "c", clip=m, smooth=False)
    a.dots([(x + 1, y) for x, y in ((21, 16), (24, 18))] if not f else [(22, 12), (25, 8)], "c")
    m = a.body([(16, 14), (18.6, 15), (18.4, 23), (16, 28)], "Rrd", cuts=(0.8, 0.2))
    for y in (18, 21, 24):
        a.dots([(15, y), (16, y), (15, y + 1), (16, y + 1)], "k", both=False)
    a.body([(16, 6.6), (19, 7.4), (20, 10.4), (18.4, 14.6), (16, 15.4)], "CNn", bulge=1.1, cuts=(0.98, 0.4))
    a.dots([(x, 8) for x in range(13, 19)], "r", both=False)
    a.line([(17, 5), (20, 3), (24, 2.4)], "w", smooth=False, out="o")
    a.body([(16, 3.4), (17.8, 4), (18, 6), (16, 7.2)], "n")
    a.dots([(17, 5)], "k")
    return a


FIELD2["gardentiger"] = (["..ww....", "....w...", ".....ooo", "......on", "....oorr", "...ownnn", "..onwnnn", ".onnwwnn", ".owwnwnn", "onnwwnwr",
                          "onnwnnwk", "owwnwnwr", ".ooonwrk", "..orrorr", "...oo.ok", ".......o"],
                         ["..ww....", "....w...", ".....ooo", "ooo...on", "owwnoorr", "onnwwnnn", ".onwnnnn", ".owwnwnn", "..onnnwn", "..oooorr",
                          ".orrkrrk", ".orkrrrr", ".orrrkrk", "..orrorr", "...oo.ok", ".......o"])


def stage_gardentiger(k):
    a = Art(32)
    if k == 0:                                        # a flat patch of eggs under a dock leaf
        a.line([(15, 26), (14, 31)], "d", r=0.8, both=False, out="o")
        leaf(a, [(17, 1, 1), (24, 5), (27, 12), (25.6, 20), (20, 26), (15, 28), (9, 25.6), (5.4, 19), (6, 11), (10.6, 4.4)], "Llg", "g",
             ([(17, 3), (16, 14), (15, 27)], [(16, 9), (23, 6)], [(16, 9), (10, 7)], [(16, 16), (25, 13)], [(16, 16), (7, 13)], [(15, 22), (23, 20)], [(15, 22), (8, 20)]))
        for j, (y, xs) in enumerate(((10, (12, 15, 18, 21)), (12.6, (10.6, 13.6, 16.6, 19.6, 22.4)), (15.2, (12, 15, 18, 21)), (17.8, (10.6, 13.6, 16.6, 19.6)),
                                     (20.4, (12, 15, 18)))):
            for x in xs:
                a.part(ell(x + 0.3, y, 1.55, 1.5), "wG", bulge=1.4, cuts=(0.86,), out="g")
    elif k == 1:                                      # the woolly bear
        ys = [5.4 + i * 2.9 for i in range(8)]
        cx = lambda i: 16 + 1.2 * math.sin(i * 0.9)
        for i, y in enumerate(ys):                    # the hair: rust below and at the sides, black above with white tips
            up = -2.0 + i * 0.6
            for sg in (-1, 1):
                for dy, L, c in ((-1.0, 8.6, "r"), (0.2, 9.6, "d"), (1.4, 8.4, "r")):
                    a.line([(cx(i) + sg * 3, y + dy), (cx(i) + sg * L, y + dy + up)], c, smooth=False, both=False)
        body = np.zeros((32, 32), bool)
        for i, y in enumerate(ys):
            body |= a.mask(ell(cx(i), y, (3.8, 4.8, 5.4, 5.6, 5.6, 5.4, 4.8, 3.6)[i], 2.5))
        a.ring(body)
        a.shade(body, "nkk", 1.0, cuts=(0.8, 0.3))
        for i, y in enumerate(ys):
            c = cx(i)
            for dx, dy in ((-5.6, -2), (-3, -2.6), (0, -3), (3, -2.6), (5.6, -2)):
                a.line([(c + dx * 0.6, y + 1), (c + dx, y + dy + i * 0.2)], "k" if dx else "o", smooth=False, both=False)
                a.dots([(int(c + dx), int(y + dy + i * 0.2))], "C" if (i + int(dx)) % 2 else "w", both=False)
            a.dots([(int(c - 3), int(y + 1)), (int(c + 2), int(y + 1))], "w", both=False)
        a.part(ell(16, 3.4, 2.4, 2.0), "nk", bulge=1.0)
        a.dots([(15, 3), (17, 3)], "C", both=False)
    else:                                             # the pupa in its web
        leaf(a, [(1.6, 20, 1), (8, 12), (20, 8.6), (30.4, 11, 1), (28, 22), (18, 29), (7, 28)], "Llg", "g", ([(2, 20), (14, 18), (30, 11)], [(9, 18.6), (12, 11)], [(18, 16.6), (22, 9)],
                                                                                                          [(9, 19), (13, 27)], [(18, 17), (23, 25)]))
        for q in ([(4, 13), (12, 7), (22, 6), (28, 14)], [(5, 24), (10, 28), (22, 27), (28, 19)], [(6, 10), (4, 18), (8, 27)], [(24, 5), (29, 12), (26, 24)], [(3, 16), (14, 6)],
                  [(20, 28), (29, 16)], [(9, 8), (26, 9)], [(7, 25), (24, 24)]):
            a.line(q, "C", both=False, smooth=True)
        q = turn([(0, -10.6), (3.2, -9.4), (5, -4.6), (4.8, 0.4), (3.6, 5), (1.8, 8.6), (0.4, 10.4), (-0.4, 10.4), (-1.8, 8.6), (-3.6, 5), (-4.8, 0.4), (-5, -4.6), (-3.2, -9.4)],
                 (15.6, 16.6), -58)
        m = a.part(q, "Nnkk", bulge=1.0, cuts=(0.95, 0.55, 0.1))
        for y in (1.6, 4, 6.4):
            a.line(turn([(-6, y - 0.8), (0, y + 0.6), (6, y - 0.8)], (15.6, 16.6), -58), "d", clip=m, both=False)
        a.line(turn([(-1, -9), (-3, -5), (-0.6, 0)], (15.6, 16.6), -58), "k", clip=m, both=False)
        for q in ([(8, 9), (14, 14), (24, 14)], [(7, 21), (16, 23), (25, 20)], [(14, 7), (18, 26)]):       # threads over it
            for i, (x, y) in enumerate(curve(q, closed=False, n=8)):
                if i % 2:
                    a.dots([(int(x), int(y))], "w", both=False)
        for x, y in ((10, 6), (25, 7), (5, 21), (27, 21), (17, 28)):
            a.dots([(x, y), (x + 1, y - 1)], "r", both=False)
    return a


# antlion, Euroleon nostras: like a slack dragonfly, but with short, thick, clubbed feelers; four long narrow clear wings
# with dark-brown spots, laid like a roof over a long thin grey-brown abdomen. Eggs in the sand; the larva at the
# bottom of its funnel, only the sickle jaws out; a ball of sand spun with silk, the pupa in it.
# https://en.wikipedia.org/wiki/Euroleon_nostras
PAL2["antlion"] = dict(o=(42, 32, 40), k=(62, 48, 52), n=(98, 74, 66), t=(144, 114, 92), T=(188, 158, 122), w=(255, 254, 242), s=(226, 226, 212), S=(156, 152, 148),
                       y=(238, 206, 142), Y=(255, 232, 176), u=(204, 160, 104), U=(162, 118, 82), r=(140, 60, 50))


def lion_wings(a, at1, d1, at2, d2, s):
    fw = [(0, 0), (2.6, 4), (4.4, 14), (5.2, 26), (4, 35), (1, 38.6, 1), (-2, 33), (-3.6, 22), (-3, 8)]
    hw = [(0, 0), (2.4, 4), (3.6, 13), (4, 24), (2.6, 32), (0, 35, 1), (-2.4, 28), (-3.4, 18), (-2.8, 6)]
    for sh, at, deg, k in ((hw, at2, d2, s * 0.96), (fw, at1, d1, s)):
        T = lambda p: turn(p, at, deg, k)
        vs = [[(0, 1), (1.6, 14), (2.4, 30)], [(-0.6, 4), (-1, 18), (0.4, 32)]] + [[(4.6, y), (2, y + 1)] for y in range(7, 32, 3)] + [[(-1, y), (-3.6, y + 2)] for y in range(9, 30, 4)]
        glass(a, sh, at, deg, k, veins=vs)
        m = a.mask(T(sh))
        m |= m[:, ::-1]
        a.line(T([(2.4, 5), (4, 14), (4.8, 26), (4, 33)]), "n", clip=m)
        for x, y, r in (((3, 9.6, 1.0), (0.6, 15, 1.3), (3.4, 18, 1.2), (-1.4, 22, 1.1), (3.6, 25.4, 1.3), (0.6, 29, 1.2)) if sh is fw else
                        ((2.4, 12, 0.9), (0, 20, 1.1), (3, 25, 1.2))):
            c = T([(x, y)])[0]
            a.mark(ell(c[0], c[1], r, r), "k", m)
        c = T([(2.8, 30.6 if sh is fw else 28)])[0]
        a.dots([(int(c[0]), int(c[1]))], "w")


def big_antlion(f):
    a = Art()
    a.legs([[(35, 15), (41, 12), (45, 7), (47, 5)], [(36, 19), (45, 19), (50, 24), (52, 26)]] + ([[(35, 23), (42, 30), (45, 38), (47, 41)]] if f == 2 else []), "t",
           1 if f == 1 else 0, 0.7, foot="k", amp=1.4)
    def tail():
        m = a.body([(32, 26), (34.4, 27), (34.4, 34), (34, 42), (33.4, 47), (32, 48)], "Ttnk", bulge=0.9, cuts=(0.95, 0.55, 0.2))
        for y in (30, 34, 38, 42, 45):
            a.line([(32, y + 0.4), (35, y)], "k", clip=m, smooth=False)
            a.dots([(33, y + 1), (30, y + 1)], "y", both=False)
    tail()
    if f < 2:
        lion_wings(a, (35, 17), 11 + f * 4, (35, 21), 17 + f * 4, 1.16)           # far beyond the end of the abdomen
    else:
        lion_wings(a, (35.4, 17), 107, (35.4, 23), 66, 0.72)
    m = a.body([(32, 11.6), (36, 12.4), (38, 17), (37.4, 22), (35, 27), (32, 28)], "Ttnk", bulge=1.0, cuts=(0.95, 0.55, 0.16))
    a.dots([(31, y) for y in range(13, 27)], "k", both=False)
    a.line([(34.6, 14), (35.4, 19), (34, 25)], "k", clip=m)
    a.dots([(36, 15), (36, 20)], "y")
    # the feelers: short, bent outwards, a club at the end
    e = (0, 1, 0)[f]
    q = [(33.6, 6), (36, 3), (40, 2 + e), (43.6, 3.6 + e)]
    m = a.stroke(q, 0, True) | a.stroke(q[2:], 1.1, True)
    a.part(m | m[:, ::-1], "n")
    a.dots([(41, 2 + e), (42, 2 + e)], "T")
    m = a.body([(32, 5), (35, 5.6), (36, 9), (34.4, 11.6), (32, 12.4)], "yTn", bulge=0.8, cuts=(0.8, 0.2))
    a.dots([(31, 7), (32, 7), (31, 10), (32, 10)], "k", both=False)
    a.pair(ell(36.4, 7.8, 2.1, 2.5), "nk", bulge=1.1, cuts=(0.88,))
    a.dots([(26, 6), (36, 6)], "w", both=False)
    return a


def mid_antlion(f):
    a = Art(32)
    a.legs([[(17.6, 7), (22, 5), (24, 3)], [(18, 9), (23, 10), (26, 13)]], "n", 0, out=None)
    a.body([(16, 13), (17.4, 14), (17.2, 21), (16, 24)], "Ttn", cuts=(0.7, 0.2))
    fw = [(0, 0), (1.8, 3), (2.6, 10), (1.8, 17), (0, 18.6, 1), (-1.8, 13), (-1.8, 5)]
    for at, deg, k in (((17.6, 11), (19, 64)[f], (1.04, 0.74)[f]), ((17.6, 9), (11, 104)[f], (1.18, 0.77)[f])):
        T = lambda p: turn(p, at, deg, k, 1.0)
        ms = a.pair(T(fw), "s")
        m = ms[0] | ms[1]
        for w in ms:
            a.rim(w, "S", 1.0, lambda x, y: x > 18)
        for p in ((1.2, 5), (-0.4, 8.4), (1.4, 11), (0.6, 14.6)):
            c = T([p])[0]
            a.dots([(int(c[0]), int(c[1]))], "k")
    for y in (16, 19, 22):
        a.dots([(15, y), (16, y)], "k" if f else "n", both=False)
    a.body([(16, 5.6), (18, 6.2), (19, 9), (17.6, 13), (16, 14)], "Ttn", cuts=(0.9, 0.3))
    a.dots([(15, y) for y in range(7, 13)], "k", both=False)
    a.line([(17, 3), (18, 1.4), (20, 1.4)], "n", smooth=False)
    a.dots([(20, 1), (21, 1), (20, 2), (21, 2)], "k")
    a.body([(16, 2.6), (17.6, 3), (17.4, 5.4), (16, 6)], "T")
    a.dots([(18, 3), (18, 4)], "k")
    return a


FIELD2["antlion"] = (["...kk...", ".....noo", ".....okt", "......ot", ".....ott", "....ootn", "....osot", "...oskot", "...ossok", "...oksot", "..ossook", "..osksoo",
                      "..ossso.", "..okso..", ".osso...", ".ooo...."],
                     ["...kk...", ".....noo", ".....okt", "......ot", "oooooott", "oskssktn", "ooooosok", "..ooskot", ".osssook", "osksoo.t", ".ooo...k", ".......o",
                      "", "", "", ""])
LEGS2["antlion"] = ("n", [(11, 3, 12, 2)])


def stage_antlion(k):
    a = Art(32)
    if k == 0:                                        # one egg rolled in sand, just under the surface (they are laid one by one)
        m = a.part([(2, 9), (9, 5), (18, 6), (27, 4.6), (30.4, 10), (29.6, 23), (24, 28.4), (10, 28.6), (2.4, 24)], "Yyu", bulge=0.4, cuts=(0.93, 0.3))
        for x, y in ((5, 9), (12, 7), (20, 8), (26, 7), (27, 14), (4, 16), (6, 23), (14, 26), (22, 26), (27, 22), (17, 6), (9, 12), (23, 11)):
            a.dots([(x, y)], "u" if (x + y) % 2 else "U", both=False)
        a.mark([(7, 15), (12, 12), (20, 12), (25, 16), (23, 21.6), (15, 23.4), (8, 21)], "u", m, both=False)
        for x, y in ((16, 17.4),):
            a.part(ell(x, y, 4.4, 2.8, -14), "wYyU", bulge=1.2, cuts=(0.95, 0.55, 0.2), out="U")
            a.dots([(int(x + 1), int(y)), (int(x - 2), int(y))], "t", both=False)
    elif k == 1:                                      # the funnel, and two sickles at the bottom
        a.part([(16, 1), (25, 2.4), (30.6, 9), (31, 18), (26.4, 27), (16, 30.6), (5.4, 27), (1, 18), (1.4, 9), (7, 2.4)], "y", out="U")
        for rx, ry, cy, c in ((13.6, 13, 16, "u"), (12.4, 11.6, 16.6, "U")):
            a.mark(ell(16, cy, rx, ry), c, both=False)
        # the slope away from the light is bright, the near one lies in the shade
        lit = a.mask([(16, 17), (31, 5), (32, 20), (27, 30), (8, 31)], False)
        m = a.mask(ell(16, 16.6, 12.4, 11.6))
        a.fill(m & lit, "y")
        a.fill(a.mask(ell(16, 17, 9.4, 8.6)) & lit, "u")
        a.fill(a.mask(ell(16, 17, 9.4, 8.6)) & ~lit, "t")
        a.mark(ell(16, 17.4, 6.4, 5.6), "n", both=False)
        for x, y in ((6, 6), (25, 5), (27, 22), (4, 22), (10, 28), (23, 27), (20, 4), (3, 13), (29, 13), (9, 21), (22, 12), (23, 20), (12, 8)):
            a.dots([(x, y)], "Y" if (x + y) % 2 else "U", both=False)
        m = a.body([(16, 17), (19.4, 17), (21.4, 20), (19.6, 24), (16, 25)], "TtUn", bulge=1.0, cuts=(0.9, 0.5, 0.1))      # half buried
        a.line([(16, 20.6), (22, 19.6)], "n", clip=m, smooth=False)
        a.body([(16, 13.4), (18.4, 13.4), (19.4, 15.4), (18, 17.6), (16, 18)], "TtU", cuts=(0.8, 0.3))
        for sg in (-1, 1):
            a.line([(16 + sg * 2.0, 13), (16 + sg * 5.6, 10.4), (16 + sg * 5.8, 6.8), (16 + sg * 2.8, 4.6)], "r", both=False, smooth=True, out="o")
            a.dots([(int(16 + sg * 4.4), 9), (int(16 + sg * 4.4), 7)], "r", both=False)
        a.dots([(13, 14), (18, 14)], "k", both=False)
        a.dots([(16, 7), (15, 2), (17, 4)], "Y", both=False)                                  # sand it throws
    else:                                             # the ball of sand, cut open
        a.part([(2, 21), (8, 17), (24, 17), (30, 21), (29, 28), (20, 30.6), (9, 30.4), (3, 27)], "Yyu", bulge=0.4, cuts=(0.9, 0.3))
        for x, y in ((5, 22), (27, 21), (26, 27), (7, 28), (14, 29), (21, 29)):
            a.dots([(x, y)], "U", both=False)
        m = a.part(ell(16, 14, 11.4, 11.6), "YyuU", bulge=0.8, cuts=(0.93, 0.5, 0.1))
        for i in range(30):
            x, y = 6 + (i * 7) % 21, 4 + (i * 11) % 21
            if m[y][x]:
                a.dots([(x, y)], "Ut"[i % 2] if i % 3 else "w", both=False)
        a.part([(15, 6.4), (21, 8), (23, 13.4), (21.6, 19), (16.6, 21.6), (12, 19.6), (10.4, 14), (11.6, 9)], "s", out="U")                                 # the silk lining
        a.dots([(12, 11), (12, 12), (13, 9), (14, 8)], "w", both=False)
        m = a.part([(14, 9), (18, 8.6), (21, 11), (21.4, 15), (19, 19), (15, 19.6), (13.4, 17.4), (16.6, 16), (17, 13.4), (13.4, 13)], "wyTt", bulge=1.0, cuts=(0.95, 0.5, 0.1))
        for q in ([(18, 12), (21, 11)], [(18, 14.6), (22, 15)], [(17, 16.6), (20, 18.6)]):
            a.line(q, "t", clip=m, both=False, smooth=False)
        a.dots([(14, 11), (15, 11)], "k", both=False)
        a.line([(16, 13), (13, 15.6)], "T", both=False, smooth=False)
    return a


# ==== the town ========================================================================================================

# firebug, Pyrrhocoris apterus: a flat oval of red and black: black head, a red-framed neck shield with a black field, a
# black triangle behind it, one big round black spot and one small one on each red wing cover; the covers are short and
# leave the black, red-edged tail bare. The show pose: it never sits alone: young ones gather round it in the sun.
# https://en.wikipedia.org/wiki/Pyrrhocoris_apterus
PAL2["firebug"] = dict(o=(40, 20, 34), k=(46, 36, 50), K=(72, 60, 80), h=(120, 108, 128), H=(255, 158, 104), R=(238, 82, 54), r=(200, 50, 50), d=(142, 34, 48),
                       w=(255, 250, 240))


def bug_child(a, cx, cy, deg, s=1.0):
    """A young firebug: a red drop with a black front and black wing buds."""
    T = lambda p: turn(p, (cx, cy), deg, s)
    for q in ([(2, -2), (5, -4)], [(3, 0), (6, 1)], [(2.4, 2), (5, 5)]):
        for sg in (-1, 1):
            a.line(T([(sg * x, y) for x, y in q]), "k", smooth=False, both=False)
    a.line(T([(1, -5), (3, -7.6)]), "k", smooth=False, both=False)
    a.line(T([(-1, -5), (-3, -7.6)]), "k", smooth=False, both=False)
    a.part(T(ell(0, 1.4, 3.6, 4.6)), "HRr", bulge=1.0, cuts=(0.94, 0.4))
    a.mark(T(ell(0, -4.6, 1.8, 1.8)), "k", both=False)
    a.mark(T([(-3, -2), (3, -2), (2.6, 0.6), (0.4, -0.4), (-0.4, -0.4), (-2.6, 0.6)]), "k", both=False, smooth=False)
    c = T([(0, 3)])[0]
    a.dots([(int(c[0]), int(c[1]))], "k", both=False)


def big_firebug(f):
    a = Art()
    k = 1.0 if f < 2 else 0.70
    Q = zoom(k, 26)
    if f == 2:
        for q in ((10.6, 13, 150, 1.3), (53, 12, 205, 1.25), (10.6, 46, 30, 1.3), (53, 48, -34, 1.25), (31, 55, 4, 1.1)):
            bug_child(a, *q)
    a.legs([Q(q) for q in ([(38, 18), (47, 14), (52, 8), (54, 5)], [(40, 25), (51, 26), (57, 33), (60, 36)], [(39, 31), (50, 42), (54, 53), (57, 57)])], "K",
           1 if f == 1 else 0, 1.0 if f < 2 else 0.7)
    d = f == 1
    a.line(Q([(34.6, 7), (39, 4), (44, 3 + d), (50, 7 + d * 1.6)]), "k", r=0.5 if f < 2 else 0, out="o", smooth=False)
    m = a.body(Q([(32, 26), (42, 27), (46, 36), (45.4, 46), (41, 55), (35, 60.6), (32, 61.4)]), "HRrd", bulge=0.8, cuts=(0.97, 0.45, 0.08))
    a.mark(Q([(32, 40), (41.4, 41), (41, 50), (37, 56.6), (32, 58)]), "k", m)                     # the bare tail
    for y in (50.4, 54):
        a.line(Q([(32, y + 1), (37, y + 0.4), (42, y - 1.6)]), "K", clip=only(a, m, "k"))
    cov = Q([(32, 26), (41, 25.4), (44.6, 31), (45.4, 40), (42, 47.6), (37, 49.6), (33, 46), (32, 43.4)])
    m = a.body(cov, "HRrd", bulge=0.55, cuts=(0.965, 0.42, 0.05))
    a.line(Q([(32, 36), (36, 43), (38.4, 50)]), "d", clip=m)
    a.line(Q([(41.4, 27), (42.4, 34), (40.6, 45)]), "d", clip=m)
    a.mark(Q(ell(39.6, 39.4, 3.5, 3.7)), "k", m)
    a.dots([(int(x), int(y)) for x, y in Q([(23, 37.6), (38.5, 37.6)])], "h", both=False)
    a.mark(Q(ell(38.4, 30, 1.6, 1.6)), "k", m)
    a.mark(Q([(32, 26), (37.6, 26), (34.6, 32), (32, 36.6)]), "k", m)
    a.line(Q([(33.6, 28), (33, 32)]), "K", clip=m)
    m = a.body(Q([(32, 14.6), (38, 15), (41, 19), (42.6, 25), (41, 27), (32, 27.6)]), "HRrd", bulge=0.6, cuts=(0.95, 0.42, 0.06))
    a.mark(Q([(32, 17), (37, 17.4), (39.4, 24.8), (32, 25.4)]), "k", m, smooth=False)
    a.line(Q([(32, 20.4), (38, 20)]), "K", clip=only(a, m, "k"))
    a.line(Q([(32, 24), (32, 27)]), "R", clip=m)
    m = a.body(Q([(32, 4), (34.6, 6), (37, 11), (36.4, 14.6), (32, 15.4)]), "hKkk", bulge=1.0, cuts=(0.95, 0.72, 0.24))
    a.pair(ell(*Q([(37.4, 11.8)])[0], 1.5 * k, 1.7 * k), "r")
    a.dots([(int(x), int(y)) for x, y in Q([(26.4, 11)])], "w", both=False)
    return a


def mid_firebug(f):
    a = Art(32)
    a.legs([[(19, 9), (23, 7), (26, 3)], [(20, 13), (26, 13), (29, 17)], [(19, 16), (25, 21), (28, 28)]], "k", f, r=0.7, out=None, amp=1)
    a.line([(17, 4), (20, 2), (25, 3 + f)], "k", smooth=False)
    m = a.body([(16, 13), (20.6, 13.4), (23, 18), (22.4, 24), (19, 29.4), (16, 30.8)], "HRr", bulge=0.8, cuts=(0.97, 0.35))
    a.mark([(16, 21), (20.6, 23), (19, 28), (16, 29)], "k", m)
    m2 = a.mask([(9, 13), (23, 13), (23, 22), (20, 24.6), (16, 22), (12, 24.6), (9, 22)], False) & m
    a.shade(m2, "HRr", 0.6, cuts=(0.96, 0.3))
    a.line([(16, 18), (19, 24)], "d", clip=m)
    a.mark(ell(19.8, 19.6, 1.9, 2.0), "k", m)
    a.dots([(18, 15), (19, 15)], "k")
    a.mark([(16, 13), (18.6, 13.4), (16, 18.4)], "k", m)
    m = a.body([(16, 7.4), (19, 7.6), (21, 12), (20.4, 13.6), (16, 14)], "HRr", cuts=(0.95, 0.35))
    a.mark([(16, 9), (18.6, 9), (19.4, 12.4), (16, 12.8)], "k", m, smooth=False)
    a.body([(16, 1.8), (17.4, 3), (18.8, 5.6), (18, 7.4), (16, 7.8)], "hKk", cuts=(0.95, 0.55))
    a.dots([(18, 6)], "r")
    a.dots([(13, 5)], "w", both=False)
    return a


FIELD2["firebug"] = (["....kk..", "......oo", "......ok", ".....okk", "....orkk", "....orkk", "...orrkk", "...orrkk", "..orrrrk", "..orkkrr", "..orkkrr", "..orrrrk",
                      "..orrrkk", "...orkkk", "....orkk", ".....ooo"], None)
LEGS2["firebug"] = ("k", [(11, 4, 13, 2), (12, 7, 14, 7), (13, 11, 15, 13)])


# patchwork leafcutter bee, Megachile centuncularis, a female: a stout dark bee with a broad head and big jaws; golden
# hair on the thorax; a flat, dark, heart-shaped abdomen with thin pale bands, and the orange pollen brush under it
# shining out at the sides (never on the legs). The show pose: home with a rolled green piece of a rose leaf.
# https://en.wikipedia.org/wiki/Megachile_centuncularis
PAL2["leafcutter"] = dict(o=(40, 26, 38), k=(54, 42, 52), K=(84, 68, 76), h=(130, 114, 116), H=(255, 226, 150), T=(222, 166, 84), t=(166, 112, 66), R=(248, 144, 58),
                          c=(240, 214, 168), w=(255, 253, 242), s=(224, 224, 222), S=(158, 152, 160), L=(172, 214, 92), l=(108, 168, 72), n=(62, 112, 66))


def big_leafcutter(f):
    a = Art()
    k = 1.0 if f < 2 else 0.88
    Q = zoom(k, 3)
    if f == 2:                                       # the leaf, rolled lengthwise, below her
        m = a.body([(32, 22), (39, 23), (42.6, 30), (43, 44), (40, 56), (35, 61.4), (32, 61.8)], "LLln", bulge=0.8, cuts=(0.9, 0.55, 0.12))
        for y in (36, 44, 52, 58):
            a.line([(32, y + 3), (38, y), (43, y - 3)], "n", clip=m)
        a.legs([[(37, 18), (45, 16), (47, 22), (43, 27)], [(37, 24), (47, 28), (48, 36), (43, 39)], [(36, 28), (46, 36), (47, 46), (42, 48)]], "k", 0, 0.9)
    else:
        a.legs([[(38, 18), (46, 14), (50, 8), (52, 5)], [(40, 24), (50, 25), (55, 32), (58, 35)], [(39, 29), (49, 38), (52, 48), (55, 53)]], "k", f, 1.1)
    d = f == 1
    a.line(Q([(34, 7), (38, 3), (43, 2 + d), (48, 6 + d * 1.4)]), "k", out="o", smooth=True)
    # the brush, then the abdomen on it
    sh = Q([(32, 32), (38, 32.6), (43.4, 37), (44.6, 44), (41.4, 53), (35.6, 60), (32, 61.6)]) if f < 2 else Q([(32, 32), (37, 32.6), (41.4, 37), (42, 43), (38.6, 50), (34, 55), (32, 56)])
    m = a.part(fuzz(a, a.mask(a.half(sh)), 3), "R", bulge=0.8)
    a.rim(m, "t", 1.0, lambda x, y: x > 40 and y > 44)
    sh = [(32 + (x - 32) * 0.86, y - (y - 33) * 0.035) for x, y in sh]
    m = a.mask(a.half(sh))
    a.shade(m, "hKkk", 0.8, cuts=(0.975, 0.74, 0.22))
    for y in ((38, 43, 48, 53, 57) if f < 2 else (37.4, 41.8, 46, 50)):
        a.line(Q([(32, y + 1.2), (38, y + 0.2), (45, y - 2.4)]), "o", clip=m)
        a.line(Q([(33.4, y + 2.4), (38, y + 1.4), (45, y - 1.2)]), "c", clip=m)
    fw = [(0, 0), (3.4, 4), (5.2, 13), (4.6, 23), (1.6, 28), (-1.6, 25), (-3.4, 15), (-2.4, 4)]
    hw = [(0, 0), (3, 4), (4.4, 10), (2.6, 17), (-0.6, 17.4), (-2.8, 10)]
    vs = ([(0, 0), (1.6, 12), (2, 26)], [(-1, 5), (-1, 15), (0, 24)], [(1.6, 14), (4.8, 16)])
    if f == 2:
        glass(a, hw, (37, 23), 70, 0.86, veins=([(0, 0), (1.4, 8), (1, 16)],))
        glass(a, fw, (37, 18), 104, 0.88, veins=vs, lead=("K", [(2.8, 2), (4.8, 13), (4.4, 21)]))
    else:
        glass(a, fw, (39, 21), 33 + 6 * f, 1.0, veins=vs, lead=("K", [(2.8, 2), (4.8, 13), (4.4, 21)]))
    m = a.part(fuzz(a, a.mask(a.half(Q([(32, 13), (37, 13.4), (41, 18), (41, 25), (38, 30.6), (32, 32.4)]))), 4), "HTtk", bulge=1.0, cuts=(0.94, 0.52, 0.1))
    a.mark(Q([(32, 17), (36, 18), (36.6, 24), (34, 27.4), (32, 28)]), "k", m)                       # the bare black shield between the hair
    a.line(Q([(33.4, 19), (33.8, 25)]), "K", clip=m)
    for x, y in ((26, 17), (24.6, 21), (38, 20), (37.6, 26), (28, 29.4), (35, 15.4)):
        x, y = Q([(x, y)])[0]
        a.dots([(int(x), int(y)), (int(x), int(y) + 1)], "H" if x < 32 else "T", both=False)
    a.pair(Q([(32.8, 6), (36.4, 5), (36.4, 2.4), (33.6, 1.2, 1), (33.6, 3)]), "Kk")
    m = a.body(Q([(32, 4.4), (37.4, 4.8), (40.4, 8), (39, 12.4), (32, 13.8)]), "hKkk", bulge=0.8, cuts=(0.96, 0.7, 0.22))
    a.mark(Q([(32, 5.6), (35, 6.4), (34.4, 9), (32, 9.6)]), "t", m)
    a.dots([(int(x), int(y)) for x, y in Q([(30.5, 6.6), (32.5, 6.6), (31.5, 8.4)])], "T", both=False)
    a.pair(ell(*Q([(38.6, 8.6)])[0], 1.5, 2.6, 8), "Kk", bulge=1.0, cuts=(0.9,))
    a.dots([(int(x), int(y)) for x, y in Q([(24.6, 7.6)])], "w", both=False)
    return a


def mid_leafcutter(f):
    a = Art(32)
    a.legs([[(19, 9), (23, 7), (25, 3)], [(20, 12), (25, 13), (28, 17)], [(19, 15), (24, 20), (26, 26)]], "k", 0, r=0.7, out=None)
    a.line([(17, 4), (19, 1.4), (23, 1.6 + f)], "k", smooth=False)
    m = a.part(fuzz(a, a.mask(a.half([(16, 16), (19, 16.4), (22, 19), (22, 23), (19.4, 28.6), (16, 30.6)])), 3), "R")
    m = a.mask(a.half([(16, 16), (18.8, 16.4), (20.8, 19), (20.6, 23), (18.4, 27.4), (16, 29.2)]))
    a.shade(m, "hKk", 0.8, cuts=(0.97, 0.55))
    for y in (19, 22, 25):
        a.line([(16, y + 0.6), (22, y - 1)], "c", clip=m, smooth=False)
    a.body([(16, 6.8), (19, 7), (20.8, 10), (19.4, 14.6), (16, 16)], "HTt", cuts=(0.93, 0.45))
    a.dots([(x, y) for y in range(9, 14) for x in (15, 16)] + [(14, 10), (17, 10), (14, 11), (17, 11)], "k", both=False)
    fw = [(0, 0), (2, 3), (2.8, 8), (1.6, 13.4), (-1, 12), (-1.8, 5)]
    hw = [(0, 0), (1.8, 3), (2, 7), (0, 9), (-1.6, 5)]
    for sh, at, deg, k in (((fw, (19.8, 10.6), 34, 1.0),) if not f else ((hw, (19.6, 12.6), 64, 0.9), (fw, (19.8, 9.6), 100, 0.78))):
        for w in a.pair(turn(sh, at, deg, k, 1.0), "s"):
            a.rim(w, "S", 1.0, lambda x, y: x > 20)
        a.line(turn([(0, 2), (0.6, 7), (0.6, 11)], at, deg, k, 1.0), "S", smooth=False)
    a.body([(16, 2.2), (19, 2.6), (20.4, 4.4), (19, 6.8), (16, 7.2)], "hKk", cuts=(0.95, 0.5))
    a.dots([(15, 3), (16, 3), (15, 4), (16, 4)], "T", both=False)
    a.dots([(12, 4)], "w", both=False)
    return a


FIELD2["leafcutter"] = (["....kk..", "...k.ooo", "....okkt", "....okkk", ".....ott", "....otkk", "...osttk", "..osoott", ".ossoooo", ".osoakkk", ".oo.akww",
                         "....akkk", "....awww", "....akkk", ".....aak", "......oo"],
                        ["....kk..", "...k.ooo", "....okkt", "....okkk", ".oooottt", "osssstkk", ".osssttk", "..osoott", "..oosooo", "...oakkk", "....akww",
                         "....akkk", "....awww", "....akkk", ".....aak", "......oo"])
LEGS2["leafcutter"] = ("k", [(11, 3, 12, 2), (12, 11, 13, 12)])


# hummingbird hawk-moth, Macroglossum stellatarum: brown-grey fore wings with two black wavy lines, small orange hind
# wings, a broad body with white patches at its sides and a black tail that opens like a fan. The show pose: standing in
# the air before a flower, the long tongue out. Pale round egg on the bedstraw; a green caterpillar with a pale side
# stripe and a blue, orange-tipped horn; a brownish pupa with the keel of the tongue.
# https://en.wikipedia.org/wiki/Hummingbird_hawk-moth
PAL2["hummingmoth"] = dict(o=(44, 32, 42), k=(58, 46, 54), d=(94, 76, 76), D=(130, 108, 100), g=(166, 144, 130), G=(208, 190, 170), a=(246, 152, 56), A=(255, 200, 104),
                           r=(196, 98, 52), w=(255, 254, 246), L=(190, 220, 120), l=(126, 178, 86), n=(74, 122, 74), b=(82, 122, 186), y=(250, 234, 170))


def big_hummingmoth(f):
    a = Art()
    if f == 2:
        hw = [(35, 28, 1), (43, 28), (50, 31), (52, 36), (47, 40), (40, 40), (35, 37, 1)]
        fw = [(35, 19.6, 1), (44, 16), (54, 12.4), (61.4, 11.6), (61, 15), (56, 21.6), (49, 27), (42, 30), (35, 30, 1)]
        ls = [[(43.6, 15), (44.6, 21), (42.4, 31)], [(52.6, 12), (52.6, 18), (49.4, 28)]]
        spot = (48, 19)
    else:
        d = f * 1.8
        hw = [(35, 28), (45, 30 - d * 0.4), (52, 34 - d), (52, 40 - d), (45, 44), (37, 42)]
        fw = [(35, 20, 1), (43, 22 - d * 0.5), (51, 28 - d), (58.6, 38 - d * 1.3), (60, 45 - d * 1.4), (56.4, 46.6 - d), (49, 45.4 - d * 0.5), (41, 41), (35, 34, 1)]
        ls = [[(46, 22 - d), (44.6, 30 - d * 0.6), (38.4, 38)], [(55, 31 - d), (53, 38 - d), (46.4, 45.6)]]
        spot = (48.6, 33 - d)
    r, l = a.pair(hw, "Aar", bulge=0.3, cuts=(0.86, 0.25))
    m = r | l
    if f == 2:
        a.rim(m, "r", 2.0, lambda x, y: x > 42)
        a.rim(m, "k", 1.0, lambda x, y: x > 44)
    r, l = a.pair(fw, "GgDd", bulge=0.3, cuts=(0.95, 0.5, 0.08))
    m = r | l
    for q in ls:
        a.line(q, "k", clip=m, smooth=True)
    a.line([(x + 1.4, y + 0.8) for x, y in ls[1]], "G", clip=m)
    a.rim(m, "d", 1.8, lambda x, y: x > (56 if f == 2 else 50) and y > (14 if f == 2 else 32))
    a.dots([(int(spot[0]), int(spot[1])), (int(spot[0]), int(spot[1]) + 1)], "k")
    # the fan of the tail, black with a white edge
    e = (0, 0.6, 1.8)[f]
    m = a.body([(32, 50), (35, 50), (38.4 + e, 55), (39.4 + e * 1.4, 60), (36, 61.6), (32, 62)], "dkk", bulge=0.8, cuts=(0.9, 0.3))
    for x in (33.4, 36.4):
        a.line([(32 + (x - 32) * 0.5, 52), (x + e * 0.6, 62)], "o", clip=m)
    a.line([(35.4, 53), (38 + e, 59)], "d", clip=m)
    ab = [(32, 30), (37.6, 31), (39.4, 38), (38.6, 46), (35.6, 52), (32, 54)]
    m = a.body(ab, "GgDd", bulge=1.0, cuts=(0.94, 0.5, 0.12))
    for y in (36, 40.6, 45, 49):
        a.line([(32, y + 0.8), (36, y), (40, y - 1.4)], "d", clip=m)
    for y0, y1, c in ((38, 41, "w"), (41, 44, "k"), (44, 47.4, "w"), (47.4, 50.4, "k")):
        a.mark([(36.8 - (y0 > 43), y0), (41, y0 - 1.4), (41, y1 - 1.4), (36.4 - (y0 > 43), y1)], c, m, smooth=False)
    th = fuzz(a, a.mask(a.half([(32, 12.6), (37.6, 13.4), (40.8, 19), (39.6, 26), (36, 31), (32, 32)])), 5)
    m = a.part(th, "GgDd", bulge=1.0, cuts=(0.94, 0.5, 0.12))
    a.line([(36.4, 16), (37, 23), (34.8, 29)], "d", clip=m)
    if f == 2:                                       # the tongue, longer than it seems possible
        a.line([(32, 9), (32.4, 5), (31.4, 1.4)], "k", both=False, smooth=True)
    q = [(34, 9), (37.4, 5), (42, 2), (46, 1.4)] if f == 2 else [(34, 9), (39, 5.6), (44, 4 + f * 1.4), (49, 5.4 + f * 1.6)]
    m = a.stroke(q, 0, True) | a.stroke(q[2:], 0.7, True)
    a.part(m | m[:, ::-1], "D")
    m = a.body([(32, 6), (35.6, 7), (37, 10.6), (35.6, 14), (32, 14.6)], "GgDd", bulge=1.0, cuts=(0.95, 0.5, 0.12))
    a.pair(ell(36.4, 9.8, 1.7, 2.2), "dk", bulge=1.0, cuts=(0.86,))
    a.dots([(27, 9)], "w", both=False)
    a.line([(35, 12.6), (37, 13)], "w", smooth=False)
    if f == 2:                                       # drawn a little shorter, which leaves room for the tongue
        for y in (57, 47, 42, 24, 17):
            del a.p[y]
            a.p.insert(0, [None] * 64)
        for y in range(1, 10):
            a.dots([(31 + (y < 3), y)], "k", both=False)
    return a


def mid_hummingmoth(f):
    a = Art(32)
    if f:
        hw = [(17, 14), (22, 14), (26, 17), (24, 20), (18, 20)]
        fw = [(17, 9.6, 1), (23, 7.4), (29.8, 5.4), (30, 7.6), (26, 12.6), (21, 15.4), (17, 15, 1)]
        ls = [[(21.6, 7), (21, 16)], [(26, 5), (25.4, 14)]]
    else:
        hw = [(17, 15), (23, 17), (25.6, 20), (23, 22.6), (18, 21)]
        fw = [(17, 10, 1), (22, 12), (27, 17.4), (29.6, 22.6), (27.6, 23.6), (22, 22), (17, 17, 1)]
        ls = [[(23, 11), (20, 20)], [(28, 17), (24.4, 23)]]
    a.pair(hw, "Aa", bulge=0.3, cuts=(0.6,))
    ms = a.pair(fw, "gD", bulge=0.3, cuts=(0.45,))
    for q in ls:
        a.line(q, "k", clip=ms[0] | ms[1])
    a.body([(16, 25), (18, 26), (20 + f * 0.6, 30.4), (16, 30.9)], "k")
    m = a.body([(16, 14), (19, 15), (19.4, 21), (18, 26), (16, 27)], "gDd", cuts=(0.7, 0.2))
    for y, c in ((20, "w"), (21, "w"), (22, "k"), (23, "w"), (24, "w"), (25, "k")):
        a.fill(m & (np.indices(m.shape)[0] == y) & ((np.indices(m.shape)[1] > 17) | (np.indices(m.shape)[1] < 14)), c)
    a.body([(16, 6.6), (19, 7.4), (20, 10.4), (18.4, 14.6), (16, 15.4)], "GgD", bulge=1.0, cuts=(0.95, 0.4))
    a.line([(17, 5), (20, 2.6), (24, 2)], "D", smooth=False, out="o")
    a.body([(16, 3.2), (18, 4), (18.2, 6.4), (16, 7.4)], "gD", cuts=(0.5,))
    a.dots([(18, 5)], "k")
    if f:
        a.line([(16, 3), (16, 1)], "k", both=False, smooth=False)
    return a


FIELD2["hummingmoth"] = (["..nnn...", ".....n..", ".....ook", "......ot", "....oost", "...otnts", "..otknts", ".ottkoss", ".oknkost", "ottkoont", ".ooaaont",
                          "...aoown", "....okkn", "....owwn", ".....okk", ".....kkk"],
                         [".......k", "..nnn..k", ".....ook", "ooo...ot", "ottooost", "onkttnts", ".otknkts", "..okkoss", "...oaaot", "..oaaaon", "...oooon",
                          "....oown", "....okkn", "....owwn", ".....okk", "....kkkk"])


def stage_hummingmoth(k):
    a = Art(32)
    def whorl(cx, cy, rx, ry, n=7, c="l"):
        for i in range(n):
            t = i * 2 * math.pi / n + 0.4
            a.part(a.stroke([(cx + 1.4 * math.cos(t), cy + 1.0 * math.sin(t)), (cx + rx * math.cos(t), cy + ry * math.sin(t))], 0.8), c, out="n")
    if k == 0:                                        # one egg among the buds of the bedstraw
        a.line([(16, 31), (15.4, 20), (17, 9), (16, 1)], "l", r=0.8, both=False, smooth=True, out="n")
        whorl(16, 24, 11, 4.6)
        whorl(16.4, 12.6, 9.6, 4.4)
        for x, y in ((9, 4), (12, 2.6), (22, 3.4), (24, 6), (19.6, 1.8), (7, 7)):
            a.line([(16.4, 9), (x, y)], "n", both=False, smooth=False)
        for x, y in ((9, 4), (12, 2.6), (22, 3.4), (24.4, 6.4), (6.6, 7.4)):
            a.dots([(int(x), int(y)), (int(x) + 1, int(y)), (int(x), int(y) + 1)], "y", both=False)
        a.part(ell(21.4, 17.6, 4.4, 4.3), "wyLl", bulge=1.2, cuts=(0.96, 0.62, 0.16))
        a.dots([(19, 15), (20, 15), (19, 16)], "w", both=False)
    elif k == 1:
        a.line([(27, 31), (26, 16), (28, 1)], "l", r=0.7, both=False, smooth=True, out="n")
        for y in (6, 15, 24):
            for q in ([(27, y), (22, y - 3)], [(27, y), (23, y + 2)], [(27, y), (31, y - 3)], [(27, y), (31, y + 2)]):
                a.line(q, "l", r=0.4, both=False, smooth=False, out="n")
        a.line([(14, 26), (13, 31)], "b", r=0.8, both=False, smooth=False, out="o")
        a.dots([(13, 30), (12, 30), (13, 31), (12, 31)], "a", both=False)
        ys = [26, 23, 20, 17, 14, 11, 8, 5.6]
        for i, y in enumerate(ys):
            a.part(ell(14, y, 3.4 + min(i, 3) * 0.45 - max(0, i - 5) * 0.7, 2.6), "Llln", bulge=0.9, cuts=(0.75, 0.4, 0.06))
        body = only(a, np.ones((32, 32), bool), "Ll")
        for sg in (-1, 1):
            a.line([(14 + sg * 2.0, 4), (14 + sg * 2.6, 12), (14 + sg * 2.4, 20), (14 + sg * 0.6, 27)], "w", clip=body, both=False)
            a.line([(14 + sg * 3.4, 6), (14 + sg * 3.8, 13), (14 + sg * 3.6, 20), (14 + sg * 1.8, 27)], "D", clip=body, both=False)
        for i, y in enumerate(ys):
            a.dots([(13 + i % 2, int(y))], "y", both=False)
        a.part(ell(14, 3.8, 1.9, 1.8), "Ll", bulge=1.0)
        a.dots([(12, 4), (15, 4)], "k", both=False)
    else:                                             # the pupa in thin silk under dry leaves
        leaf(a, [(2, 25, 1), (3, 14), (11, 6), (23, 3), (29.6, 4, 1), (29, 15), (22, 25), (11, 29)], "gDd", "d",
             ([(3, 25), (15, 16), (29, 5)], [(9, 20), (8, 11)], [(15, 16), (15, 7)], [(9, 20.6), (17, 25)], [(16, 15), (25, 19)]))
        T = lambda p: turn(p, (15.6, 16), 45)
        q = T([(0, -11), (2.6, -10), (4.2, -5), (4.2, 0), (3.2, 5), (1.6, 9), (0.4, 11.6), (-0.4, 11.6), (-1.6, 9), (-3.2, 5), (-4.2, 0), (-4.2, -5), (-2.6, -10)])
        m = a.part(q, "yGgr", bulge=1.0, cuts=(0.95, 0.5, 0.1))
        a.line(T([(0, -11), (-0.4, -4), (0, 2)]), "r", clip=m, both=False)
        a.line(T([(1, -10), (0.8, -4)]), "y", clip=m, both=False)
        a.line(T([(3, -7), (2.4, 0), (0.6, 3)]), "D", clip=m, both=False)
        a.line(T([(-3, -7), (-2.6, 0), (-0.6, 3)]), "D", clip=m, both=False)
        for y in (3.4, 5.6, 7.6):
            a.line(T([(-5, y - 0.6), (0, y + 0.6), (5, y - 0.6)]), "D", clip=m, both=False)
        a.dots([(int(x), int(y)) for x, y in T([(2.6, -8.4), (-2.6, -8.4)])], "k", both=False)
        for q in ([(5, 12), (16, 8), (27, 10)], [(4, 21), (15, 24), (25, 20)], [(10, 7), (20, 17), (23, 24)], [(6, 25), (12, 14), (22, 5)]):
            for i, (x, y) in enumerate(curve(q, closed=False, n=8)):
                if i % 2 == 0:
                    a.dots([(int(x), int(y))], "w", both=False)
    return a


# common wasp, Vespula vulgaris, a worker: slim and small beside the hornet; lemon yellow and pure black; a black thorax with
# two narrow parallel yellow shoulder lines and four yellow spots behind; black feelers; on every ring of the abdomen a
# black point in the middle and a free black dot at each side; yellow legs. The show pose: in the air with a grey ball
# of wood pulp for the paper nest.
# https://en.wikipedia.org/wiki/Vespula_vulgaris
PAL2["commonwasp"] = dict(o=(38, 26, 36), k=(46, 38, 48), K=(76, 66, 78), h=(124, 114, 124), H=(255, 246, 156), Y=(255, 222, 60), y=(240, 174, 44), u=(180, 116, 46),
                          w=(255, 254, 240), s=(228, 218, 192), S=(162, 142, 120), g=(196, 192, 184), G=(142, 136, 136))


def big_commonwasp(f):
    a = Art()
    if f == 2:
        L = [[(36, 17), (43, 12), (41, 6), (37, 4)], [(37, 25), (45, 33), (47, 40), (50, 43)], [(36, 28), (42, 38), (45, 48), (48, 52)]]
    else:
        L = [[(37, 17), (45, 14), (49, 8), (51, 5)], [(38, 22), (49, 23), (54, 30), (57, 33)], [(37, 26), (47, 35), (50, 46), (54, 50)]]
    a.legs(L, "y", 1 if f == 1 else 0, 0.7, foot="u")
    for q in L:                                       # black thighs
        a.line(q[:2], "k", r=0.7, smooth=False, out="o") if f != 1 else None
    d = f == 1
    a.line([(33.6, 7), (37, 3), (42, 1.8 + d), (47, 5 + d * 1.6)] if f < 2 else [(34, 9), (39, 6), (43, 2.6), (49, 1.6)], "k", r=0.4, out="o", smooth=True)
    m = a.body([(32, 32.6), (35, 33), (39.4, 36), (40.6, 41), (39.4, 48), (36, 55.6), (33, 61.6), (32, 62.4)], "HYYy", bulge=0.95, cuts=(0.95, 0.6, 0.14))
    a.mark([(24, 30), (40, 30), (41, 35.4), (32, 36.6), (23, 35.4)], "k", m, smooth=False, both=False)
    for i, y in enumerate((39.6, 44.6, 49.4, 53.8, 57.6)):
        a.line([(32, y + 0.8), (36, y), (42, y - 1.8)], "k", r=0.9 if i < 4 else 0, clip=m)
        if i < 4:
            a.mark([(30, y + 1), (34, y + 1), (32, y + 4.4 - i * 0.2)], "k", m, smooth=False, both=False)
            x = (37.4, 37, 36, 34.8)[i]
            a.dots([(int(x), int(y + 2.4)), (int(x) - 1, int(y + 2.4))] + ([(int(x), int(y + 3.4)), (int(x) - 1, int(y + 3.4))] if i < 2 else []), "k")
    a.dots([(32, 61), (31, 61)], "k", both=False)
    fw = [(0, 0), (2.4, 4), (3.6, 13), (3.4, 25), (1.2, 32), (-1.6, 29), (-2.6, 18), (-2, 5)]
    hw = [(0, 0), (2.6, 4), (3.8, 11), (2.4, 18), (-0.4, 19), (-2.6, 11)]
    vs = ([(0, 0), (1.0, 13), (1.4, 30)], [(-0.8, 6), (-0.8, 18), (0, 28)])
    if f == 2:
        glass(a, hw, (37.4, 24), 64, 0.92, veins=([(0, 0), (1.2, 9), (1, 17)],))
        glass(a, fw, (37.4, 18.6), 98, 0.72, 1.24, veins=vs, lead=("u", [(2, 2), (3.2, 13), (3, 25)]))
    else:
        glass(a, fw, (37.4, 20), 27 + 6 * f, 1.0, veins=vs, lead=("u", [(2, 2), (3.2, 13), (3, 25)]))
    m = a.body([(32, 12.6), (36, 13), (39, 16.6), (39, 23), (36.6, 28.6), (32, 31.6)], "hKkk", bulge=1.0, cuts=(0.97, 0.74, 0.24))
    a.line([(34.6, 13), (37, 16), (38.4, 21)], "Y", r=0.6, clip=m, smooth=False)                    # the shoulder lines
    a.mark([(33, 23.6), (36, 23), (35.6, 25.2), (33, 25.8)], "Y", m, smooth=False)
    a.mark([(33, 27.2), (35.6, 26.6), (34.8, 28.6), (33, 29.2)], "Y", m, smooth=False)
    a.dots([(38, 22), (38, 23)], "Y")
    if f == 2:
        a.part(ell(32, 4.2, 3.4, 3.0), "wgG", bulge=1.1, cuts=(0.94, 0.4))
        a.dots([(30, 4), (33, 3), (32, 5)], "G", both=False)
    m = a.body([(32, 4.6 + (f == 2)), (36, 5), (38.8, 7.4), (38.2, 11), (35.4, 13.2), (32, 13.6)], "HYyu", bulge=0.8, cuts=(0.93, 0.5, 0.1))
    a.mark([(32, 7.6), (36.4, 8), (37.4, 11), (35, 14), (32, 14)], "k", m)
    a.dots([(31, 7), (32, 7)], "Y", both=False)
    a.dots([(35, 12)], "Y")
    a.pair(ell(37.6, 8.8, 1.4, 2.5, 8), "Kk", bulge=1.0, cuts=(0.86,))
    a.dots([(26, 8)], "w", both=False)
    return a


def mid_commonwasp(f):
    a = Art(32)
    a.legs([[(18, 8), (22, 6), (25, 3)], [(18.6, 11), (24, 12), (27, 16)], [(18, 13), (23, 18), (25, 25)]], "y", 0, out=None)
    a.line([(16.6, 3), (19, 1.4), (22, 2 + f)], "k", smooth=False)
    m = a.body([(16, 16), (18, 16.4), (20.4, 19), (20, 23.6), (17.8, 28.6), (16, 30.8)], "HYy", bulge=0.95, cuts=(0.95, 0.4))
    a.dots([(x, y) for x in range(11, 21) for y in (16, 17)], "k", both=False)
    for y in (19, 22, 25, 28):
        a.line([(16, y + 0.4), (18.4, y), (22, y - 1)], "k", clip=m, smooth=False)
        if y < 28:
            a.dots([(15, y + 1), (16, y + 1)] + [(18, y + 1), (13, y + 1)] * (y < 25), "k", both=False)
    a.fill(only(a, a.mask([(12, 17), (20, 17), (20, 18.2), (12, 18.2)], False), "HYy"), "Y")
    m = a.body([(16, 6.4), (18.4, 6.8), (19.8, 9), (19, 13), (16, 15.6)], "hKk", cuts=(0.96, 0.55))
    a.dots([(18, 7), (18, 8), (19, 9), (17, 12), (16, 14)], "Y")
    fw = [(0, 0), (1.7, 3), (2.3, 9), (1.2, 15), (-1, 13.6), (-1.6, 6)]
    hw = [(0, 0), (1.7, 3), (1.8, 7), (0, 8.6), (-1.5, 5)]
    for sh, at, deg, k in (((fw, (18.8, 9.4), 28, 1.0),) if not f else ((hw, (18.8, 11.4), 62, 0.9), (fw, (18.8, 9), 98, 0.76))):
        for w in a.pair(turn(sh, at, deg, k, 1.0), "s"):
            a.rim(w, "S", 1.0, lambda x, y: x > 19)
        if sh is fw:
            a.line(turn([(1.3, 3), (1.9, 9), (1.0, 13)], at, deg, k, 1.0), "u")
    a.body([(16, 2.2), (18.4, 2.6), (19.4, 4.4), (18, 6.4), (16, 6.8)], "HYy", cuts=(0.9, 0.3))
    a.dots([(x, y) for x in (14, 15, 16, 17) for y in (4, 5)] + [(18, 3), (18, 4), (13, 3), (13, 4)], "k", both=False)
    a.dots([(15, 4), (16, 4)], "Y", both=False)
    return a


FIELD2["commonwasp"] = (["....k...", ".....koo", ".....oyy", ".....okk", "......oo", ".....oyk", "....osyk", "...ossok", "...osoky", "..osoooo", "..osoyyy", "..ooykyk",
                         "...okkkk", "....oyyk", "....okkk", "......oy"],
                        ["....k...", ".....koo", ".....oyy", ".....okk", ".ooo..oo", "ossssoyk", ".oossoyk", "..oosook", "...oooky", "....oooo", "....oyyy", "...oykyk",
                         "...okkkk", "....oyyk", "....okkk", "......oy"])
LEGS2["commonwasp"] = ("y", [(11, 3, 12, 2), (12, 8, 14, 9), (12, 14, 13, 15)])

# vapourer, Orgyia antiqua, the male: rust-orange, round-winged, with a white comma near the hind corner of each fore wing;
# broad feathered feelers; he flies in full sun in zigzags after the wingless female's scent (the show pose). Eggs in a
# flat layer on her empty cocoon; the caterpillar with four pale toothbrushes, red warts and black hair pencils at both ends;
# the hairy black pupa inside a thin cocoon.
# https://en.wikipedia.org/wiki/Orgyia_antiqua
PAL2["vapourer"] = dict(o=(52, 26, 34), k=(54, 42, 54), d=(116, 56, 42), r=(166, 82, 48), R=(208, 112, 54), H=(242, 160, 88), w=(255, 252, 240), y=(250, 224, 134),
                        u=(214, 170, 94), g=(118, 110, 122), G=(176, 166, 170), e=(222, 74, 60), L=(158, 200, 104), l=(104, 156, 78), t=(228, 204, 176))


def feather(a, q, key, rib, n=7, L=4.0):
    """A feathered feeler: a stem with teeth on both sides, getting shorter to the tip."""
    c = curve(q, closed=False)
    for i in range(n):
        j = int((i + 0.8) * (len(c) - 1) / (n + 0.4))
        x, y = c[j]
        dx, dy = c[min(j + 2, len(c) - 1)][0] - c[max(j - 2, 0)][0], c[min(j + 2, len(c) - 1)][1] - c[max(j - 2, 0)][1]
        d = math.hypot(dx, dy) or 1
        k = L * (1 - 0.62 * i / n)
        for sg in (-1, 1):
            a.line([(x, y), (x - sg * dy / d * k + dx / d * k * 0.5, y + sg * dx / d * k + dy / d * k * 0.5)], rib, smooth=False)
    a.line(q, key, smooth=True)


def big_vapourer(f):
    a = Art()
    if f == 2:
        hw = [(34, 32, 1), (44, 31), (53, 34), (57, 40), (54.6, 48), (47, 53.6), (39, 53), (34.6, 47, 1)]
        fw = [(34, 21, 1), (43, 14), (53, 9.6), (60.4, 10.4), (62, 16), (60, 24), (55, 31), (46, 35), (35, 35, 1)]
        ls = [[(43, 13), (44.6, 22), (41, 35)], [(52, 9), (54, 19), (50, 33)]]
        com = (55, 26)
    else:
        d = f * 1.6
        hw = [(34, 34), (44, 42), (50, 47), (47, 53), (40, 55), (35, 52)]
        fw = [(34, 21, 1), (43, 22 - d * 0.5), (52, 29 - d), (59, 39 - d * 1.4), (59.6, 47 - d * 1.2), (54, 51.6 - d * 0.6), (45, 52), (37, 48, 1)]
        ls = [[(46, 23 - d * 0.6), (45, 34 - d * 0.5), (37, 42)], [(55, 33 - d), (53, 43 - d), (44, 51)]]
        com = (51.4, 46.4 - d)
    r, l = a.pair(hw, "HRrd", bulge=0.3, cuts=(0.95, 0.4, 0.05))
    if f == 2:
        for q in ([(36, 36), (46, 40), (55, 44)], [(36, 38), (43, 46), (47, 52)], [(36, 35), (47, 35.6), (56, 39)]):
            a.line(q, "r", clip=r | l)
        a.rim(r | l, "d", 1.0, lambda x, y: y > 38)
    r, l = a.pair(fw, "HRrd", bulge=0.3, cuts=(0.96, 0.42, 0.05))
    m = r | l
    for i, q in enumerate(ls):
        a.line(q, "d", r=0.7 if i else 0, clip=m)
    a.line([(x + 1.6, y + 0.8) for x, y in ls[1]], "H", clip=m)
    a.line([(ls[0][1][0] + 4, ls[0][1][1] - 4), (ls[0][1][0] + 5, ls[0][1][1] - 1)], "d", clip=m)
    a.rim(m, "d", 1.4, lambda x, y: (x > 50 and y > 12) if f == 2 else (x > 40 and y > 42 - 2 * f))
    x, y = com                                        # the white comma
    a.mark([(x - 2.4, y - 1.4), (x + 1.4, y - 2.2), (x + 2.2, y + 0.6), (x, y + 2.4), (x + 0.4, y + 0.4), (x - 2, y + 0.6)], "w", m)
    ab = [(32, 30), (36, 31), (36.6, 39), (35, 48), (33.6, 53), (32, 53.6)]
    m = a.body(ab, "HRrd", bulge=1.0, cuts=(0.95, 0.4, 0.12))
    for y in (35, 39, 43, 47):
        a.line([(32, y + 0.8), (37, y - 0.6)], "d", clip=m)
    th = fuzz(a, a.mask(a.half([(32, 15), (36.6, 16), (39, 20.6), (38, 27), (35, 31.6), (32, 32.4)])), 4)
    m = a.part(th, "HRrd", bulge=1.0, cuts=(0.94, 0.42, 0.1))
    a.line([(35.6, 18), (36, 24), (34, 30)], "d", clip=m)
    e = f == 1
    feather(a, [(34, 10.4), (39, 6.4), (43.6, 5 + e), (48, 5.6 + e)] if f < 2 else [(34, 11), (38, 7.6), (42, 5.6), (46.4, 5)], "d", "k", 7, 3.4)
    m = a.body([(32, 8.6), (35, 9.6), (36, 12.6), (34.6, 15.6), (32, 16.4)], "HRrd", bulge=0.9, cuts=(0.9, 0.4, 0.1))
    a.pair(ell(35.6, 12.2, 1.4, 1.7), "k")
    a.dots([(28, 11)], "w", both=False)
    return a


def mid_vapourer(f):
    a = Art(32)
    if f:
        hw = [(17, 15), (23, 15), (27.6, 18.4), (26.4, 23), (22, 26), (17.6, 24)]
        fw = [(17, 10, 1), (22, 6.6), (28, 4.6), (30, 7), (28.6, 13), (23, 17), (17, 17, 1)]
        ls = [[(21.6, 6), (22, 11), (20, 18)], [(26, 4), (27, 9), (25, 17)]]
        c = (26, 13)
    else:
        hw = [(17, 18), (23, 22), (24, 25.6), (18, 27)]
        fw = [(17, 10, 1), (22, 11), (27, 15.6), (29.6, 21.6), (27, 25), (21, 25.6), (17, 23, 1)]
        ls = [[(23, 11), (22, 17), (18, 21)], [(27, 16), (26, 21), (21, 26)]]
        c = (24, 22)
    a.pair(hw, "Rr", bulge=0.3, cuts=(0.4,))
    ms = a.pair(fw, "HRr", bulge=0.3, cuts=(0.95, 0.35))
    m = ms[0] | ms[1]
    for q in ls:
        a.line(q, "d", clip=m)
    a.dots([c, (c[0] + 1, c[1]), (c[0] + 1, c[1] + 1), (c[0], c[1] - 1)], "w")
    m = a.body([(16, 14), (18, 15), (17.8, 22), (16, 27)], "Rrd", cuts=(0.6, 0.1))
    for y in (18, 21, 24):
        a.dots([(15, y), (16, y)], "d", both=False)
    a.body([(16, 7.4), (18.6, 8.2), (19.4, 11), (17.8, 14.8), (16, 15.6)], "HRr", bulge=1.0, cuts=(0.93, 0.35))
    feather(a, [(17, 5.4), (20, 3.8), (24, 3.4)], "d", "k", 4, 2.0)
    a.body([(16, 4), (17.8, 4.8), (17.8, 7), (16, 8)], "Rr", cuts=(0.5,))
    a.dots([(17, 6)], "k")
    return a


FIELD2["vapourer"] = (["", "..n.....", "nnnnn...", ".n.n.noo", ".....oan", "....oaan", "...oanaa", "..oanaaa", ".oaanaan", "onaanaan", "onaaanan", "onwaanan",
                       "oowwanoa", ".ooooaoa", "...oooon", ".......o"],
                      ["", "..n.....", "nnnnn...", ".n.n.noo", "ooo..oan", "oanoooan", "oanaanaa", "onaanaaa", ".owwanan", ".oowanan", "..oooaan", "..oaaaan",
                       "..onaaoa", "...onaoa", "....ooon", ".......o"])


def stage_vapourer(k):
    a = Art(32)
    if k == 0:                                        # the eggs, side by side on her empty cocoon
        a.line([(5, 1), (7, 15), (5, 31)], "d", r=1.4, both=False, smooth=True, out="o")
        a.line([(4.6, 1), (6.4, 15), (4.6, 31)], "r", both=False, smooth=True)
        m = a.part([(9, 5), (17, 2), (25, 4), (29.6, 11), (29, 21), (24, 28), (15, 30), (8.4, 26), (6, 16)], "wtGg", bulge=0.7, cuts=(0.97, 0.5, 0.1))
        for q in ([(8, 8), (18, 5), (28, 10)], [(7, 20), (15, 28), (27, 25)], [(8, 13), (12, 4)], [(20, 3), (29, 17)], [(9, 25), (19, 30)]):
            a.line(q, "w", clip=m, both=False)
        for j, y in enumerate((8.6, 12.4, 16.2, 20.0, 23.8)):
            for i in range((3, 4, 5, 4, 3)[j]):
                x = 18 + (i - ((3, 4, 5, 4, 3)[j] - 1) / 2.0) * 4.1
                a.part(ell(x, y, 1.9, 1.75), "wtu", bulge=1.3, cuts=(0.9, 0.35), out="d")
                a.dots([(int(x), int(y))], "d", both=False)
    elif k == 1:                                      # the brushes
        a.line([(4, 31), (6.4, 16), (4, 1)], "r", r=0.8, both=False, smooth=True, out="o")
        for sg in (-1, 1):                            # the two pencils in front, one behind
            q = [(17 + sg * 1.6, 6), (17 + sg * 5, 3), (17 + sg * 8, 1.4)]
            a.line(q, "k", both=False, smooth=True)
            a.dots([(int(17 + sg * 8), 1), (int(17 + sg * 8), 2), (int(17 + sg * 7), 1)], "k", both=False)
        a.line([(17, 26), (16.4, 31)], "k", both=False, r=0.5)
        ys = [27, 24.4, 21.8, 19.2, 16.6, 14, 11.4, 8.8, 6.4]
        for y in ys[:-1]:
            for sg in (-1, 1):
                for dy in (-1, 0.6):
                    a.line([(17 + sg * 3, y + dy), (17 + sg * 7.4, y + dy * 2 + 0.6)], "t", both=False, smooth=False)
        for i, y in enumerate(ys):
            a.part(ell(17, y, (2.8, 3.4, 3.8, 4, 4, 4, 3.8, 3.4, 2.8)[i], 2.2), "Ggk", bulge=1.0, cuts=(0.94, 0.4))
        for y in ys[1:]:
            a.dots([(13, int(y)), (20, int(y))], "e", both=False)
        for y in (9.6, 12.6, 15.6, 18.6):
            a.part([(14.4, y - 1), (17, y - 1.6), (19.6, y - 1), (19.4, y + 1), (17, y + 1.4), (14.6, y + 1)], "wyu", bulge=0.8, cuts=(0.85, 0.3), out="k")
        for y in (22, 25):
            a.dots([(16, y), (17, y)], "e", both=False)
        a.part(ell(17, 4.6, 2.0, 1.8), "gk")
    else:                                             # the cocoon in the hedge, half open
        a.line([(3, 6), (15, 3), (30, 5)], "d", r=1.0, both=False, smooth=True, out="o")
        a.line([(3, 5.4), (15, 2.4), (30, 4.4)], "r", both=False, smooth=True)
        leaf(a, [(22, 6, 1), (29, 9), (30.4, 17), (27, 23, 1), (22, 18), (20.6, 11)], "Ll", "l", ([(23, 7), (27, 21)],))
        m = a.part([(9, 7), (16, 4.4), (23, 7), (26, 14), (25, 23), (19, 29.4), (12, 29.4), (6.6, 23), (5.6, 14)], "wtGg", bulge=0.7, cuts=(0.96, 0.45, 0.08))
        for q in ([(7, 10), (16, 7), (25, 12)], [(6, 19), (12, 27), (24, 25)], [(9, 8), (7, 22)], [(22, 7), (25, 20)], [(11, 28), (22, 27)]):
            a.line(q, "w", clip=m, both=False)
        q = [(16, 7.4), (19.4, 8.6), (21, 13), (20.4, 18), (18.6, 22.4), (16.6, 26), (15.4, 26), (13.4, 22.4), (11.6, 18), (11, 13), (12.6, 8.6)]
        m = a.part(q, "gkk", bulge=1.1, cuts=(0.93, 0.4))
        for y in (15.6, 18, 20.4, 22.6):
            a.line([(10, y - 0.8), (16, y + 0.6), (22, y - 0.8)], "o", clip=m, both=False)
        a.dots([(13, 10), (13, 11), (14, 9)], "G", both=False)
        for x, y in ((13, 13), (17, 11), (19, 15), (15, 17), (18, 20), (14, 21)):
            a.line([(x, y), (x + 1.6, y - 1.6)], "u", clip=m, both=False, smooth=False)
        for x, y in ((9, 13), (10, 20), (22, 11), (22, 19), (18, 27)):
            a.line([(x, y), (x + 1.6, y + 1.2)], "k", both=False, smooth=False)
    return a


# common earwig, Forficula auricularia, the male: long, flat, chestnut-brown; short wing cases like a waistcoat, with a pale
# tip of the folded wing under each; a yellowish rim round the neck shield; yellow legs; beaded feelers; his pincers
# broad and toothed at the base, then bent like a pair of tongs. The show pose: pincers wide open and the hidden hind
# wings unfolded, round and pleated like an ear.
# https://en.wikipedia.org/wiki/Forficula_auricularia
PAL2["earwig"] = dict(o=(44, 24, 32), k=(70, 38, 40), d=(108, 54, 44), r=(150, 78, 50), R=(192, 110, 62), H=(236, 166, 98), y=(240, 200, 116), Y=(255, 232, 170),
                      u=(196, 146, 80), w=(255, 252, 240), s=(226, 222, 212), S=(164, 150, 150))


def big_earwig(f):
    a = Art()
    st = f == 1
    k, cy = (1.0, 2) if f < 2 else (0.92, 3)
    Q = zoom(k, cy)
    a.legs([Q(q) for q in ([(36, 15), (44, 11), (48, 6), (50, 4)], [(37, 22), (46, 22), (51, 28), (54, 31)], [(37, 26), (45, 34), (49, 43), (53, 47)])],
           "y", 1 if st else 0, 0.8, foot="u")
    q = Q([(33.6, 5), (38, 2), (45, 1.6 + st), (52, 5 + st * 1.4), (56, 11 + st)])
    a.line(q, "r", out="o", smooth=True)
    for i, (x, y) in enumerate(curve(q, closed=False)):
        if i % 4 == 0:
            a.dots([(int(x), int(y))], "H")
    if f == 2:                                       # the ear-shaped wings
        w = [(0, 0), (6, 2), (11, 8), (12.6, 16), (9, 23.6), (2, 26), (-5, 23), (-8.4, 15), (-6, 6)]
        T = lambda p: turn(p, (37, 24), 74, 0.92)
        ms = a.pair(T(w), "s", out="o")
        m = ms[0] | ms[1]
        for x in (-7.6, -4, 0, 4, 8, 11.4):
            a.line(T([(0.6, 4), (x * 0.7, 14), (x, 25 - abs(x - 1) * 0.6)]), "S", clip=m)
        a.line(T([(-8, 15), (-2, 16.6), (5, 16), (12, 13)]), "S", clip=m)
        a.mark(T([(-1, 0), (5, 1.6), (6, 7), (1, 8.4), (-3, 6)]), "u", m)
        a.dots([(int(x), int(y)) for x, y in T([(8, 9), (9, 11), (3, 21)])], "w")
    # the abdomen, then the tongs
    tong = [(33, 49.4), (36.4, 49.4), (37.4, 52), (41, 54.6), (40.6, 59), (35.6, 62.4, 1), (37.6, 58), (37.4, 55.6), (35, 53.6), (34.6, 52, 1), (33, 52.4)] if f < 2 else \
        [(33, 45.6), (36.4, 45.6), (38.6, 48.6), (45, 50), (47.6, 54.6), (45, 60.6, 1), (44.6, 55.6), (42, 53.4), (36.4, 53), (35.4, 50.4, 1), (33, 50)]
    a.pair(tong, "HRrd", bulge=1.0, cuts=(0.95, 0.5, 0.1))
    m = a.body(Q([(32, 26), (37, 27), (40, 33), (40.6, 40), (39, 47), (37, 50.4), (32, 51)]), "HRrd", bulge=0.95, cuts=(0.97, 0.5, 0.12))
    for y in (33, 36.6, 40.2, 43.6, 47):
        a.line(Q([(32, y + 0.6), (37, y), (41, y - 1)]), "k", clip=m)
    a.dots([(int(x), int(y)) for x, y in Q([(38.4, 38.6), (38.6, 42)])], "k")
    if f < 2:
        a.body([(32, 27), (36, 27), (36.4, 31.4), (34, 33), (32, 32)], "Yyu", bulge=0.6, cuts=(0.7, 0.2))
    m = a.body(Q([(32, 18.6), (37, 18.6), (38.6, 22), (38, 28.6), (32, 29.6)]), "HRrd", bulge=0.8, cuts=(0.95, 0.4, 0.06))
    seam(a, 32, int(Q([(32, 20)])[0][1]), int(Q([(32, 29)])[0][1]), "k")
    a.line(Q([(37.6, 21), (37.4, 28)]), "u", clip=m)
    m = a.body(Q([(32, 11.6), (36.6, 11.6), (38, 14), (37.6, 18), (32, 19.4)]), "Yyu", bulge=0.6, cuts=(0.9, 0.2))
    a.mark(Q([(32, 11), (35.6, 11.6), (36, 17), (32, 17.8)]), "d", m)
    a.line(Q([(33.4, 13), (33.6, 16)]), "r", clip=m)
    m = a.body(Q([(32, 3), (35.6, 3.6), (37.6, 6.6), (36.4, 10.6), (32, 12)]), "HRrd", bulge=1.0, cuts=(0.94, 0.45, 0.1))
    a.line(Q([(32, 7), (32, 11)]), "d", clip=m)
    a.line(Q([(32, 7), (35, 5)]), "d", clip=m)
    a.pair(ell(*Q([(36.8, 7)])[0], 1.1, 1.6), "k")
    a.dots([(int(x), int(y)) for x, y in Q([(28.6, 5.4)])], "w", both=False)
    return a


def mid_earwig(f):
    a = Art(32)
    a.legs([[(18, 8), (22, 5), (24, 3)], [(18.4, 11), (23, 12), (26, 15)], [(18.4, 13), (22, 18), (25, 22)]], "u", f, out=None, amp=1)
    a.line([(17, 3), (20, 1.2), (25, 2 + f), (27, 5 + f)], "r", smooth=False)
    a.line([(17, 25), (20.4, 27), (20, 29.6), (17.6, 30.6)] if not f else [(17, 25), (21, 26.6), (22.6, 28.6), (21.6, 30.8)], "R", r=0.5, smooth=False, out="o")
    m = a.body([(16, 13), (18.6, 14), (20.2, 18), (19.8, 23), (18.4, 25.4), (16, 25.8)], "HRr", cuts=(0.95, 0.4))
    for y in (17, 19, 21, 23):
        a.line([(16, y + 0.4), (21, y)], "k", clip=m, smooth=False)
    a.dots([(x, 15) for x in range(14, 18)], "y", both=False)
    m = a.body([(16, 9.4), (18.8, 9.6), (19.2, 13), (16, 14.6)], "HRr", cuts=(0.95, 0.35))
    seam(a, 16, 10, 14, "k")
    a.body([(16, 6), (18.2, 6.2), (18.8, 8.6), (16, 9.6)], "y")
    a.dots([(x, y) for x in range(14, 18) for y in (7, 8)], "d", both=False)
    a.body([(16, 1.8), (18, 2.4), (18.6, 4.4), (16, 6.2)], "HRr", cuts=(0.94, 0.4))
    a.dots([(18, 4)], "k")
    return a


FIELD2["earwig"] = (["...nnn..", "..n...oo", ".....onn", ".....onk", "......oo", "....onkk", "....oyaa", "....onnn", "....onyy", "....onkn", "....onnn", "....okkk",
                     ".....onn", "....oaoo", "....oa..", ".....oa."],
                    ["...nnn..", "..n...oo", ".....onn", ".....onk", "......oo", "....onkk", "....oyaa", "....onnn", "....onyy", "....onkn", "....onnn", "....okkk",
                     ".....onn", "...oaooo", "...oa...", "....oa.."])
LEGS2["earwig"] = ("a", [(11, 5, 13, 3), (12, 8, 14, 9), (12, 10, 13, 12)])


# silverfish, Lepisma saccharinum: a carrot-shaped, wingless body in silver-grey scales, broad in front, thin behind; long
# thread feelers; three tail threads, two to the sides and one straight; tiny eyes, short legs. The show pose: it wriggles
# off like a fish.
# https://en.wikipedia.org/wiki/Silverfish
PAL2["silverfish"] = dict(o=(38, 38, 58), k=(62, 64, 86), d=(96, 102, 126), D=(136, 144, 166), s=(178, 188, 204), S=(214, 222, 232), w=(252, 254, 255), b=(150, 182, 220),
                          t=(196, 172, 146), T=(150, 124, 112))


def big_silverfish(f):
    a = Art()
    wig = (0.0, 1.0, 6.2)[f]
    X = lambda y: 32 + wig * math.sin((y - 6) / 58.0 * 2 * math.pi) * min(1.0, (y - 6) / 14.0 if y > 6 else 0)
    ln = lambda q, key, **kw: a.line(q, "d" if key == "T" else key, both=False, **kw)
    # feelers and tail threads
    for sg in (-1, 1):
        s2 = sg * (1 if f < 2 else 1)
        ln([(32 + sg * 2, 7), (32 + sg * 7, 3.6), (32 + sg * 16, 2 + (f == 1) * (sg > 0) * 2), (32 + sg * 26, 5 + (f == 1) * (sg > 0) * 2 + (f == 2) * sg * 2)], "T", smooth=True)
        x = X(52)
        ln([(x + sg * 1.4, 49), (x + sg * 6, 54), (x + sg * 13 + wig * 0.4, 58.4)], "T", smooth=True)
    ln([(X(48), 48), (X(54), 55), (X(60) + wig * 0.3, 62.6)], "T", smooth=True)
    for y, dx, dy in ((17, 9, -6), (22, 10, 2), (27, 9, 9)):
        for sg in (-1, 1):
            st = (1 if (y == 22) == (sg > 0) else -1) * 1.6 if f else 0
            x = X(y)
            ln([(x + sg * 6, y), (x + sg * (6 + dx * 0.55), y + dy * 0.35), (x + sg * (6 + dx), y + dy + st)], "t", smooth=False, out="o")
    n = 13
    pts = [(9 + i * 3.25, X(9 + i * 3.25)) for i in range(n)]
    ws = [6.0, 7.2, 7.8, 7.8, 7.4, 6.9, 6.3, 5.7, 5.1, 4.5, 3.8, 3.1, 2.3]
    for i in range(n - 1, -1, -1):                     # from the tail to the head, each ring over the next
        y, x = pts[i]
        w = ws[i]
        lean = (X(y + 2) - X(y - 2)) * 0.45
        q = [(x - w, y - 1.4 + lean * w * 0.12), (x - w * 0.5, y - 2.4), (x + w * 0.5, y - 2.4), (x + w, y - 1.4 - lean * w * 0.12), (x + w * 0.96, y + 2.0 - lean * w * 0.12),
             (x + w * 0.4, y + 2.8), (x - w * 0.4, y + 2.8), (x - w * 0.96, y + 2.0 + lean * w * 0.12)]
        m = a.part(q, "Sd", bulge=0.0, cuts=(0.0,))
        yy, xx = np.nonzero(m)
        for py, px in zip(yy, xx):                     # a round back: the light runs down it as one silver line
            t = (px + 0.5 - x) / w
            a.p[py][px] = "w" if -0.52 < t < -0.26 else "S" if t < -0.02 and t > -0.78 else "s" if t < 0.34 and t > -0.9 else "D" if t < 0.72 else "d"
        for j in range(int(-w), int(w) + 1, 3):        # scales
            px, py = int(x + j + (i % 2)), int(y + 0.6)
            if 0 <= px < 64 and a.p[py][px] in ("S", "s", "D") and m[py][px]:
                a.p[py][px] = {"S": "b", "s": "D", "D": "d"}[a.p[py][px]]
    m = a.part([(27, 8), (28, 5.4), (32, 4), (36, 5.4), (37, 8), (35.4, 10.6), (32, 11.2), (28.6, 10.6)], "wSsD", bulge=1.0, cuts=(0.94, 0.72, 0.3))
    a.dots([(27, 8), (36, 8), (27, 7), (36, 7)], "k", both=False)
    a.dots([(31, 5), (32, 5)], "D", both=False)
    return a


def mid_silverfish(f):
    a = Art(32)
    X = lambda y: 16 + (1.5 if f else -1.5) * math.sin((y - 3) / 27.0 * 2 * math.pi)
    for sg in (-1, 1):
        a.line([(16 + sg, 4), (16 + sg * 5, 1.6), (16 + sg * 12, 3 + sg * (1 if f else -1))], "d", both=False, smooth=False)
        a.line([(X(25), 25), (X(27) + sg * 4, 28), (X(28) + sg * 7, 29.6)], "d", both=False, smooth=False)
        for y, dx, dy in ((9, 5, -3), (12, 5, 1), (15, 5, 4)):
            a.line([(X(y) + sg * 3, y), (X(y) + sg * (3 + dx), y + dy)], "t", both=False, smooth=False)
    a.line([(X(25), 25), (X(30), 30.6)], "d", both=False, smooth=False)
    ws = [3.0, 3.8, 4.0, 3.8, 3.4, 3.0, 2.6, 2.1, 1.5]
    body = np.zeros((32, 32), bool)
    for i, w in enumerate(ws):
        y = 5.4 + i * 2.4
        body |= a.mask([(X(y) - w, y - 1.6), (X(y) + w, y - 1.6), (X(y + 2) + w * 0.92, y + 1.6), (X(y + 2) - w * 0.92, y + 1.6)], False)
    a.ring(body)
    for y, x in zip(*np.nonzero(body)):
        i = min(8, max(0, int((y - 4.2) / 2.4)))
        t = (x + 0.5 - X(y)) / ws[i]
        a.p[y][x] = "w" if -0.6 < t < -0.2 else "S" if t < 0.1 else "s" if t < 0.5 else "D"
        if y % 3 == 1:
            a.p[y][x] = {"w": "s", "S": "D", "s": "D", "D": "d"}[a.p[y][x]]
    a.part(ell(X(4), 4, 2.4, 1.9), "wSs", bulge=1.0, cuts=(0.8, 0.3))
    a.dots([(int(X(4) - 2), 4), (int(X(4) + 2), 4)], "k", both=False)
    return a


FIELD2["silverfish"] = (["..kk........kk..", "....kk....kk....", "......oooo......", ".....oswsso.....", "....osswssso....", "....osswssso....", "....oooooooo....",
                         "....osswssso....", ".....osswso.....", ".....oooooo.....", ".....osswso.....", "......osso......", "......oooo......", "......osso......", "....kk.oo.kk....",
                         "...k...kk...k..."],
                        ["....kk......kk..", "..kk..kk..kk....", "......oooo......", "......oswsso....", ".....osswssso...", ".....osswssso...", ".....oooooooo...",
                         "....osswssso....", "....osswso......", "...oooooo.......", "...osswso.......", "....osso........", "....oooo........", ".....osso.......", "...kk.oo.kk.....",
                         "..k...k....k...."])


# oriental cockroach, Blatta orientalis, the male: broad, flat, shining black-brown; wing covers a little lighter, too short to hide
# the last quarter of the abdomen; the head hidden under a wide smooth neck shield; whip-long feelers; spiny legs and two
# short stout tail feelers. The show pose: it washes: draws one long feeler through its mouth.
# https://en.wikipedia.org/wiki/Oriental_cockroach
PAL2["cockroach"] = dict(o=(30, 18, 28), k=(48, 30, 36), d=(74, 42, 42), r=(112, 62, 50), R=(154, 92, 64), H=(206, 146, 104), w=(255, 246, 232), t=(190, 120, 72), T=(134, 78, 54))


def big_cockroach(f):
    a = Art()
    st = f == 1
    L = [[(38, 16), (47, 12), (52, 7), (55, 5)], [(41, 26), (50, 27), (56, 34), (59, 38)], [(40, 33), (50, 42), (54, 52), (58, 57)]]
    if f == 2:
        L[0] = [(38, 16), (45, 11), (43, 5), (37, 3)]
    a.legs(L, "T", 1 if st else 0, 1.0, foot="t")
    for i, q in enumerate(L):                         # the spines
        if f == 1:
            continue
        for t in (0.25, 0.55, 0.85):
            x, y = q[1][0] + (q[2][0] - q[1][0]) * t, q[1][1] + (q[2][1] - q[1][1]) * t
            a.dots([(int(x + 2.4), int(y - 0.4)), (int(x - 2.4), int(y + 1))], "o")
    wh = [(33.4, 6), (37, 2.6), (45, 1.4 + st), (54, 5 + st), (60, 14 + st), (61.6, 26 + st)]
    if f < 2:
        a.line(wh, "t", smooth=True)
    else:
        a.line([(64 - x, y) for x, y in wh], "t", smooth=True, both=False)
        a.line([(34, 6), (42, 2), (47.6, 6), (43, 12.4), (36, 11), (33, 6.4)], "t", smooth=True, both=False)
    a.pair([(35.6, 52), (38.4, 52), (41.6, 57), (41, 60, 1), (37.6, 57.4)], "RT", bulge=1.0, cuts=(0.6,))
    m = a.body([(32, 30), (40, 31), (43.4, 38), (42.6, 47), (39, 54), (34, 58), (32, 58.4)], "Rrdk", bulge=0.9, cuts=(0.97, 0.72, 0.24))
    for y in (47, 50.4, 53.6, 56):
        a.line([(32, y + 1), (37, y + 0.2), (43, y - 1.8)], "o", clip=m)
        a.line([(34, y + 2), (37, y + 1.4)], "r", clip=m)
    # the wing covers, the left one over the right one
    m = a.body([(32, 22), (41, 22.6), (44.6, 29), (44.4, 38), (41.4, 45), (36, 48.6), (32, 47.6)], "HRrd", bulge=0.65, cuts=(0.985, 0.78, 0.16))
    a.line([(35, 23), (30.6, 34), (28, 47)], "o", clip=m, both=False)
    for q in ([(37, 24), (38.6, 34), (36, 46)], [(40, 24), (42, 33), (40.4, 43)], [(34.6, 28), (35, 38), (34, 46)]):
        a.line(q, "d", clip=m)
    a.line([(36, 24), (34, 30), (32.6, 36)], "d", clip=m)
    m = a.body([(32, 7.6), (38, 9), (42.6, 14), (43.4, 20), (41, 23.4), (32, 24.4)], "HRdk", bulge=1.0, cuts=(0.985, 0.86, 0.30))
    a.mark([(24, 13), (27, 10.6), (28, 11.4), (25, 14.4), (23.4, 18), (22.6, 17)], "H", m, both=False)
    a.dots([(24, 13), (25, 12), (23, 15)], "w", both=False)
    a.line([(33, 19), (38, 20)], "r", clip=m)
    a.rim(m, "r", 1.0, lambda x, y: y > 21)
    m = a.body([(32, 4.6), (34.6, 5), (35.8, 7), (34.6, 8.6), (32, 9)], "Rrd", cuts=(0.8, 0.2))
    a.dots([(35, 6)], "H")
    return a


def mid_cockroach(f):
    a = Art(32)
    a.legs([[(19, 8), (23, 6), (26, 3)], [(20.6, 13), (25, 14), (28, 18)], [(20, 16), (25, 21), (28, 28)]], "T", f, r=0.5, out=None, amp=1)
    a.line([(17, 3), (20, 1.2), (26, 2 + f), (30, 7 + f), (30.6, 12 + f)], "t", smooth=False)
    a.line([(18, 26), (20, 29.4)], "T", r=0.5, smooth=False)
    m = a.body([(16, 14), (20, 15), (21.6, 19), (20.6, 25), (17.6, 29), (16, 29.4)], "Rdk", cuts=(0.97, 0.45))
    for y in (24, 26, 28):
        a.line([(16, y + 0.4), (21, y - 0.8)], "o", clip=m, smooth=False)
    m = a.body([(16, 11), (20.4, 11.4), (22.4, 15), (21.6, 20.4), (18.4, 24), (16, 23.8)], "HRrd", bulge=0.7, cuts=(0.98, 0.75, 0.12))
    a.line([(17.6, 12), (14, 24)], "o", clip=m, both=False)
    a.line([(19, 13), (19.4, 18), (18, 23)], "d", clip=m)
    m = a.body([(16, 3.8), (19, 4.6), (21.4, 7.6), (21, 11), (16, 12)], "Rdk", bulge=1.0, cuts=(0.95, 0.35))
    a.dots([(12, 6), (12, 7), (13, 5)], "H", both=False)
    a.body([(16, 2.2), (17.4, 2.6), (17.6, 4), (16, 4.4)], "r")
    return a


FIELD2["cockroach"] = (["..nnnnoo", ".n..oonn", "n..okkkk", "n.okwkkk", "n.okkkkk", "n.oooooo", "..onnnno", "..onknno", "..onknon", "..onknon", "..onnonn", "..okoonn",
                        "...okkoo", "...ookkk", "...n.okk", "......oo"], None)
LEGS2["cockroach"] = ("n", [(12, 2, 14, 1), (14, 8, 15, 9), (13, 12, 15, 14)])


# house cricket, Acheta domesticus, the male: slim, straw-brown; dark bars across the round pale head, a dark pattern on the neck
# shield; the rolled hind wings stand out behind the wing covers like two tails, beyond them the two tail threads; very long
# feelers. The show pose: it sings behind the warm vent, wings up.
# https://en.wikipedia.org/wiki/Acheta_domesticus
PAL2["housecricket"] = dict(o=(56, 36, 34), k=(82, 52, 44), n=(122, 80, 56), T=(172, 122, 76), t=(210, 162, 100), Y=(240, 204, 138), H=(255, 236, 188), w=(255, 254, 242),
                            u=(150, 100, 64))


def big_housecricket(f):
    a = Art()
    st = f == 1
    a.legs([[(37, 17), (45, 13), (49, 7), (51, 5)], [(38, 24), (47, 25), (51, 31), (53, 34)]], "t", 1 if st else 0, 0.8, foot="n")
    hip, knee, foot, toe = (36.6, 31), (50, 41 - st * 2), (53, 54 - st), (57, 57.6 - st)
    a.line([(33.4, 6.4), (38, 2.4), (46, 1.4 + st), (55, 5 + st * 1.4), (60, 14 + st), (61.4, 28 + st)], "u", smooth=True)
    a.line([(35, 50), (39, 56), (42 + st, 61.4)], "u", smooth=True, out="o")
    a.line([knee, foot, toe], "T", r=0.5, smooth=False, out="o")
    for t in (0.35, 0.6, 0.85):
        a.dots([(int(knee[0] + (foot[0] - knee[0]) * t + 2.4), int(knee[1] + (foot[1] - knee[1]) * t))], "o")
    dx, dy = knee[0] - hip[0], knee[1] - hip[1]
    L = math.hypot(dx, dy)
    ux, uy = dx / L, dy / L
    th = [(hip[0] + ux * t * L - uy * q, hip[1] + uy * t * L + ux * q) for t, q in
          ((0, -1.6), (0.2, -3.5), (0.45, -3.3), (0.75, -1.8), (1.02, -1.4), (1.02, 1.4), (0.75, 1.6), (0.45, 2.8), (0.2, 2.8), (0, 1.6))]
    def thigh():
        m = np.logical_or(*a.pair(th, "YtTn", bulge=1.1, cuts=(0.94, 0.5, 0.1)))
        for t in (0.3, 0.45, 0.6, 0.75):
            x, y = hip[0] + ux * t * L, hip[1] + uy * t * L
            a.line([(x + uy * 2.6, y - ux * 2.6), (x, y)], "n", clip=m, smooth=False)
    m = a.body([(32, 27), (36.6, 29), (37.4, 40), (36, 49), (33, 53.4), (32, 53.4)], "YtTn", bulge=0.9, cuts=(0.95, 0.5, 0.12))
    for y in (33, 37, 41, 45, 49):
        a.line([(32, y + 0.8), (38, y - 0.6)], "n", clip=m)
    a.pair([(32.8, 40), (35, 41), (35.4, 52), (34.2, 60.6), (33.2, 60.6), (32.6, 52)], "tTn", bulge=0.8, cuts=(0.6, 0.2))     # the rolled hind wings
    wing = [(-4.4, 0), (1.8, 0), (3.6, 6), (3.8, 14), (2, 20), (-2.4, 21.6), (-4.6, 18)]
    if f == 2:
        thigh()
        T = lambda p: turn(p, (36.4, 26.6), 30, 1.06)
        ms = a.pair(T(wing), "HYtT", bulge=0.5, cuts=(0.96, 0.4, 0.06))
        m = ms[0] | ms[1]
        for q in ([(55, 20), (58, 26), (58.4, 32)], [(51, 24), (53, 28), (53, 31)]):
            a.line(q, "w")
    else:
        m = a.body([(32, 26), (38.6, 26), (40, 32), (39.6, 41), (36.6, 46.6), (32, 47.4)], "HYtT", bulge=0.6, cuts=(0.97, 0.45, 0.06))
        T = lambda p: [(36.4 + q[0], 26.4 + q[1]) for q in p]
    for q in ([(-4, 3), (0, 5), (3.4, 3)], [(-4, 7), (-1, 9), (2, 7), (4, 8)], [(-1, 9), (-2, 13), (1, 16), (3, 12), (2, 7)], [(-4, 12), (-2, 13)], [(1, 16), (-1, 21)],
              [(-4, 17), (0.6, 17)]):
        a.line(T(q), "u", clip=m)
    a.line(T([(2.6, 1), (3.4, 8), (2.4, 19)]), "n", clip=m)
    if f < 2:
        seam(a, 32, 28, 47, "k")
        thigh()
    m = a.body([(32, 16), (38, 16), (39.6, 19), (39.4, 24.6), (37.6, 26.8), (32, 27.4)], "HYtT", bulge=0.8, cuts=(0.96, 0.5, 0.1))
    a.mark([(33, 18), (37, 18.6), (37.6, 21.6), (35.4, 23.4), (33, 22)], "n", m)
    a.line([(32, 25.4), (38, 24.8)], "n", clip=m)
    a.dots([(34, 20), (35, 20)], "T")
    a.dots([(31, y) for y in range(17, 26)], "k", both=False)
    m = a.body([(32, 4), (36.4, 4.8), (39.4, 9), (39, 13.4), (36.4, 16), (32, 16.6)], "HYtT", bulge=1.0, cuts=(0.95, 0.5, 0.1))
    a.mark([(24, 6.6), (32, 5.6), (40, 6.6), (40, 8.6), (32, 7.8), (24, 8.6)], "k", m, both=False, smooth=False)     # the bars
    a.mark([(24, 11.4), (32, 10.4), (40, 11.4), (40, 13.4), (32, 12.4), (24, 13.4)], "n", m, both=False, smooth=False)
    a.mark([(24, 14.8), (32, 14.2), (40, 14.8), (40, 16), (32, 15.6), (24, 16)], "n", m, both=False, smooth=False)     # three in all
    a.pair(ell(38.6, 9.6, 1.4, 2.0, -10), "k")
    a.dots([(25, 9)], "w", both=False)
    return a


def mid_housecricket(f):
    a = Art(32)
    a.legs([[(18.6, 8), (22, 6), (25, 3)], [(19, 12), (24, 12), (26, 16)]], "T", 0, out=None)
    a.line([(17, 25), (20, 30.4)], "u", smooth=False)
    a.line([(17, 3.6), (20, 1.4), (26, 2 + f), (30, 8 + f)], "u", smooth=False)
    a.line([(25, 20 - f), (26.4, 28 - f)], "T", smooth=False)
    m = a.body([(16, 14), (18.4, 15), (18, 24), (16, 26.6)], "tT")
    a.body([(16, 22), (17.4, 23), (17, 30.4), (16, 30.6)], "tT", cuts=(0.5,))
    if f:
        ms = a.pair(turn([(-2, 0), (1, 0), (2.2, 4), (1.8, 9), (-1.2, 11), (-2.2, 8)], (18, 13), 30), "HYt", bulge=0.6, cuts=(0.95, 0.35))
        m = ms[0] | ms[1]
        a.line(turn([(-1, 3), (1, 5), (0, 9)], (18, 13), 30), "u", clip=m)
    else:
        m = a.body([(16, 12.6), (19.4, 12.8), (20, 17), (18.8, 23), (16, 24)], "HYt", bulge=0.6, cuts=(0.97, 0.35))
        for q in ([(16, 16), (19.4, 15)], [(18, 16), (17.4, 20), (19, 18)], [(16, 21), (19, 20)]):
            a.line(q, "u", clip=m, smooth=False)
        seam(a, 16, 14, 23, "k")
    a.pair([(18.8, 15), (21.4, 14.4), (25.8, 19.6 - f), (24.6, 21.6 - f), (21, 20), (18.8, 18)], "Ytn", bulge=1.1, cuts=(0.9, 0.3))
    m = a.body([(16, 7.6), (19.4, 7.8), (19.8, 11), (19, 12.8), (16, 13.4)], "HYt", cuts=(0.95, 0.4))
    a.dots([(17, 9), (18, 9), (18, 10), (17, 10)], "n")
    a.body([(16, 1.8), (18.4, 2.4), (19.8, 5), (19, 7.4), (16, 8)], "HYt", cuts=(0.95, 0.4))
    a.dots([(x, 3) for x in range(13, 19)], "k", both=False)
    a.dots([(x, 6) for x in range(12, 20)], "n", both=False)
    a.dots([(19, 4)], "k")
    return a


FIELD2["housecricket"] = (["..nnnnoo", ".n...ott", "n....onn", "n....ott", "n....onn", "....oott", "....otnt", ".....ooo", "...ootyt", "..otttnt", ".otootyt", ".to.ottn",
                           ".t..otyt", ".t...ott", ".t..n.on", "...n...n"],
                          ["..nnnnoo", ".n...ott", "n....onn", "n....ott", "n....onn", "....oott", "....otnt", "...ooooo", "..otyoto", ".otytton", "ottyo.ot", "to.oo.on",
                           ".t...ott", ".t...oon", "....n.on", "...n...n"])
LEGS2["housecricket"] = ("t", [(12, 5, 14, 3), (12, 7, 14, 8)])

# marsh crane fly, Tipula oleracea: a daddy-long-legs; a slim grey-brown body with a dark line along the abdomen, a high humped
# thorax, a small head with a snout and short feelers; one pair of long narrow wings with a brown front edge, behind them the
# two little clubs; six enormous brittle legs. The show pose: its dance round the lamp.
# https://en.wikipedia.org/wiki/Tipula_oleracea
PAL2["cranefly"] = dict(o=(46, 36, 44), k=(66, 52, 58), n=(104, 82, 76), t=(150, 124, 106), T=(194, 168, 140), H=(226, 208, 182), r=(182, 116, 78), w=(255, 254, 244),
                        s=(222, 220, 212), S=(152, 146, 148), u=(132, 92, 70))


def big_cranefly(f):
    a = Art()
    st = f == 1
    if f == 2:
        L = [[(35, 17), (42, 9), (49, 14), (54, 6), (55, 3)], [(36, 21), (46, 33), (54, 32), (60, 41), (61, 45)], [(35, 24), (42, 40), (49, 46), (50, 57), (52, 61)]]
    else:
        L = [[(35, 16), (45, 7), (53, 5), (59, 2)], [(36, 20), (49, 15), (56, 24), (61, 31)], [(35, 23), (47, 36), (52, 49), (57, 60)]]
        if st:
            L = [[(35, 16), (45, 8), (54, 8), (60, 5)], [(36, 20), (49, 13), (57, 20), (61, 26)], [(35, 23), (48, 34), (53, 47), (59, 58)]]
    for q in L:
        a.line(q, "u", smooth=False)
        a.line(q[:2], "t", smooth=False, out="o")
        a.dots([(int(q[1][0]), int(q[1][1])), (int(q[2][0]), int(q[2][1]))], "k")
    # the little clubs
    a.line([(35, 25), (39.4, 28)], "n", smooth=False)
    a.pair(ell(40, 28.4, 1.4, 1.4), "Hu", bulge=1.0)
    m = a.body([(32, 26), (34, 27), (34.2, 34), (34.8, 39), (35.4, 43), (34.4, 46.6), (32, 48)], "HTtn", bulge=0.9, cuts=(0.94, 0.5, 0.1))
    a.dots([(x, y) for x in (31, 32) for y in range(29, 46)], "n", both=False)
    for y in range(31, 47, 4):
        a.line([(33, y), (35, y - 0.4)], "n", clip=m, smooth=False)
    a.pair([(32.4, 46), (34.4, 46), (34, 50.4), (32.6, 49.6)], "u")
    # the wings: longer than the abdomen (the sister species, paludosa, has them shorter)
    w = [(0, 0), (1.8, 2), (3.2, 9), (4.2, 18), (4, 28), (1.6, 33), (-1.8, 31), (-4, 24), (-3.6, 14), (-1.4, 5)]
    vs = ([(0, 1), (1.4, 12), (1.6, 32)], [(-0.4, 4), (-0.6, 18), (-0.6, 31)], [(-0.6, 16), (-2.6, 28)], [(1.4, 19), (-3.6, 20)], [(1.6, 24), (3.6, 29)])
    glass(a, w, (35, 18.4), (35, 41, 104)[f], (1.16, 1.16, 0.85)[f], veins=vs, lead=("u", [(1.4, 2), (2.8, 9), (3.7, 18), (3.6, 27)]))
    T = lambda p: turn(p, (35, 18.4), (35, 41, 104)[f], (1.16, 1.16, 0.85)[f])
    a.dots([(int(x), int(y)) for x, y in T([(2.6, 23), (2.6, 24.4)])], "u")                       # the mark at the edge
    m = a.body([(32, 10.6), (35, 11.4), (37, 15), (36.6, 21), (34.4, 26), (32, 27.4)], "HTtn", bulge=1.0, cuts=(0.94, 0.5, 0.1))
    for q in ([(33.6, 13), (34, 19)], [(35.6, 14), (35.6, 19)]):
        a.line(q, "n", clip=m, smooth=False)
    a.line([(32, 21.6), (37, 20)], "k", clip=m)
    a.line([(33.4, 5), (36, 2.4), (40, 1.4 + st)], "n", smooth=True)
    a.body([(32, 1.8), (33.2, 2), (33.4, 5), (32, 5.6)], "tn")
    a.body([(32, 4.4), (34.4, 5), (35, 8), (34, 10.4), (32, 11)], "Ttn", bulge=0.9, cuts=(0.8, 0.2))
    a.pair(ell(35, 7, 1.4, 1.8), "k")
    a.dots([(28, 6)], "w", both=False)
    return a


def mid_cranefly(f):
    a = Art(32)
    for q in (([(17.4, 8), (22, 3), (27, 1.6)], [(18, 10), (25, 8), (30, 14)], [(17.4, 12), (24, 19), (28, 30)]),
              ([(17.4, 8), (21, 3), (26, 5), (27, 2)], [(18, 10), (24, 17), (30, 19)], [(17.4, 12), (22, 21), (25, 30)]))[f]:
        a.line(q, "u", smooth=False)
    m = a.body([(16, 12), (17.2, 13), (17.4, 18), (18, 22), (16, 25.6)], "HTt", cuts=(0.7, 0.2))
    a.dots([(x, y) for x in (15, 16) for y in range(14, 24)], "n", both=False)
    a.dots([(19, 14)], "H")
    w = [(0, 0), (1.4, 3), (2.4, 9), (2.2, 15), (0.4, 17), (-1.8, 13), (-1.4, 5)]
    for m in a.pair(turn(w, (17.4, 9.6), (34, 100)[f], (1.18, 0.83)[f]), "s"):
        a.rim(m, "S", 1.0, lambda x, y: x > 19)
    a.line(turn([(1, 3), (1.8, 9), (1.6, 14)], (17.4, 9.6), (34, 100)[f], (1.18, 0.83)[f]), "u")
    a.body([(16, 5.4), (17.8, 6), (18.6, 9), (17.4, 12.6), (16, 13.6)], "HTt", bulge=1.0, cuts=(0.9, 0.35))
    a.dots([(17, 7), (17, 8), (17, 9)], "n")
    a.line([(17, 2.4), (19, 1.2)], "n", smooth=False)
    a.body([(16, 1.8), (17.4, 2.8), (17.2, 5), (16, 5.6)], "t")
    a.dots([(17, 3)], "k")
    return a


FIELD2["cranefly"] = (["n......n", ".n.....t", "..n...ot", "...n.ott", "nn..nott", "..nnnotn", "....ooot", "...osoot", "..ossont", ".osso.nt", ".osso.nn", "ossonoon",
                       "osso.n.o", "ooo..n..", "....n...", "....n..."],
                      ["...n...n", "..n....t", "...n..ot", "....nott", "ooooooot", "osssssot", "oosssoot", "..ooonot", "...nn.ot", ".nn...ot", "n....n.n", "....n..o",
                       "....n...", "...n....", "...n....", "..n....."])
# common green lacewing, Chrysoperla carnea: pale leaf-green with a yellow line down the back; golden shining eyes; thread
# feelers as long as the wings; four big clear wings with a net of green veins, held like a roof. The show pose: its soft
# flutter to the lamp. Eggs on hair-thin stalks; the larva, a small brown and cream alligator with sickle jaws, and a
# greenfly in them; a round white cocoon.
# https://en.wikipedia.org/wiki/Chrysoperla_carnea
PAL2["lacewing"] = dict(o=(38, 66, 58), H=(222, 246, 142), G=(158, 214, 96), g=(100, 168, 78), n=(62, 118, 72), y=(255, 240, 150), a=(246, 186, 64), u=(172, 104, 50), k=(48, 42, 52),
                        s=(222, 242, 224), S=(122, 184, 134), w=(255, 255, 250), c=(234, 210, 164), t=(178, 136, 98), r=(128, 82, 72))


def net_wings(a, at1, d1, at2, d2, s, s2=0.92):
    fw = [(0, 0), (3, 3), (6, 11), (7.4, 21), (6, 31), (2.4, 36), (-1.6, 33), (-4.4, 23), (-4, 9)]
    for at, deg, k in ((at2, d2, s * s2), (at1, d1, s)):
        vs = [[(0, 1), (2.6, 14), (2.4, 34)], [(-0.4, 4), (-1.2, 18), (0.6, 33)]] + [[(6.6, y - 2), (2.6, y)] for y in range(9, 32, 4)] + \
             [[(2.6, y), (-1.2, y + 2)] for y in range(10, 31, 5)] + [[(-1.2, y), (-4.6, y + 2)] for y in range(9, 28, 5)]
        glass(a, fw, at, deg, k, veins=vs, lead=("g", [(2, 3), (4.8, 11), (6.2, 21), (5, 30)]))


def big_lacewing(f):
    a = Art()
    st = f == 1
    a.legs([[(34.6, 16), (42, 12), (47, 6), (49, 4)], [(35, 20), (45, 19), (50, 24), (52, 26)]] + ([[(34.6, 24), (41, 32), (44, 41), (46, 45)]] if f == 2 else []), "g",
           1 if st else 0, 0.4, foot="n", amp=1.4)
    a.line([(33.4, 6), (38, 2.4), (46, 1.4 + st), (54, 5 + st * 1.4), (59.6, 13 + st)], "n", smooth=True)
    def tail():
        m = a.body([(32, 25), (34.4, 26), (34.8, 36), (34.4, 45), (33.6, 50), (32, 51)], "HGgn", bulge=0.9, cuts=(0.94, 0.5, 0.12))
        for y in (30, 34, 38, 42, 46):
            a.line([(33, y + 0.4), (35, y - 0.4)], "n", clip=m, smooth=False)
        a.dots([(x, y) for x in (31, 32) for y in range(27, 49)], "y", both=False)
    if f < 2:
        tail()
        net_wings(a, (34.6, 17), 17 + 6 * f, (34.8, 20), 25 + 6 * f, 1.12, 0.94)
        a.dots([(x, y) for x in (31, 32) for y in range(27, 34)], "y", both=False)
    else:
        net_wings(a, (35, 17), 106, (35, 22), 64, 0.74, 0.96)
        tail()
    m = a.body([(32, 11.4), (35, 12), (36.6, 15.6), (36.4, 20), (34.6, 25), (32, 26.4)], "HGgn", bulge=1.0, cuts=(0.94, 0.5, 0.12))
    a.dots([(x, y) for x in (31, 32) for y in range(12, 26)], "y", both=False)
    a.line([(33, 15.4), (37, 14.4)], "g", clip=m, smooth=False)
    a.line([(33, 20.4), (37, 19.4)], "g", clip=m, smooth=False)
    m = a.body([(32, 4.6), (34.6, 5.2), (35.4, 8.4), (34, 11.4), (32, 12)], "HGg", bulge=0.8, cuts=(0.85, 0.25))
    a.dots([(31, 8), (32, 8), (31, 9), (32, 9)], "y", both=False)
    a.pair(ell(35.8, 7.6, 2.0, 2.3), "yau", bulge=1.1, cuts=(0.86, 0.3))
    a.dots([(27, 6)], "w", both=False)
    return a


def mid_lacewing(f):
    a = Art(32)
    a.legs([[(17.4, 8), (21, 6), (24, 3)], [(17.6, 10), (23, 10), (26, 14)]], "g", 0, out=None)
    a.line([(17, 3), (20, 1.2), (26, 2 + f), (29.6, 6 + f)], "n", smooth=False)
    m = a.body([(16, 12), (17.4, 13), (17.2, 23), (16, 26)], "HGg", cuts=(0.7, 0.2))
    w = [(0, 0), (1.8, 2), (3.4, 9), (3, 15), (1, 18), (-1.4, 15), (-2.2, 7)]
    for at, deg, k in (((17.4, 10.6), (28, 62)[f], (1.02, 0.76)[f]), ((17.4, 9), (18, 104)[f], (1.10, 0.76)[f])):
        T = lambda p: turn(p, at, deg, k, 1.1)
        ms = a.pair(T(w), "s")
        m = ms[0] | ms[1]
        for q in ms:
            a.rim(q, "S", 1.0, lambda x, y: x > 18)
        for q in ([(0, 1), (0.8, 8), (1, 16)], [(3.4, 6), (0.8, 8)], [(3.4, 11), (0.8, 13)], [(0.8, 8), (-2, 10)]):
            a.line(T(q), "S", clip=m, smooth=False)
        a.line(T([(1.2, 2), (2.7, 9), (2.3, 14)]), "g", clip=m)
    a.dots([(x, y) for x in (15, 16) for y in range(13, 24 if f else 18)], "y", both=False)
    a.body([(16, 5.8), (17.8, 6.2), (18.4, 9), (17.4, 12.4), (16, 13.4)], "HGg", cuts=(0.9, 0.35))
    a.dots([(x, y) for x in (15, 16) for y in range(7, 13)], "y", both=False)
    a.body([(16, 2.2), (17.6, 2.8), (17.4, 5.4), (16, 6)], "G")
    a.dots([(18, 3), (18, 4), (17, 3), (17, 4)], "a")
    a.dots([(13, 3)], "y", both=False)
    return a


FIELD2["lacewing"] = ([".gg.....", "g..gg.oG", "g....gya", "......oG", ".....ooG", "....osog", ".....oso", "....osso", "...osGso", "...ossso", "..osGsso", "..osssGo",
                       "..oGssoG", "..ossooo", "...oo...", ""],
                      [".gg.....", "g..gg.oG", "g....gya", "......oG", "ooo..ooG", "osGooooG", "ossGsssG", ".oosGsog", "...ooooG", "..osssoG", ".osGsoog", ".ossso.G",
                       "..ooo..g", "......oG", "......oG", ".......o"])
DOTS2["lacewing"] = [(x, y, "y") for x in (7, 8) for y in (4, 6)]


def stage_lacewing(k):
    a = Art(32)
    if k == 0:                                        # eggs on stalks, over a leaf
        leaf(a, [(1.6, 22, 1), (8, 17.6), (18, 17), (27, 19), (30.6, 23.4, 1), (25, 28), (14, 30), (5.6, 27.4)], "HGg", "n",
             ([(2, 22.4), (16, 23), (30, 23.4)], [(9, 22.6), (12, 18)], [(16, 23), (20, 18)], [(22, 23), (25, 20)], [(9, 22.8), (13, 28)], [(17, 23), (21, 28)]))
        for x0, y0, x1, y1 in ((7, 20, 4.6, 8), (11.4, 19, 10.4, 4.6), (16, 19, 16.4, 7.6), (20.6, 19, 22.4, 3.8), (25, 20, 27.6, 8.4)):
            a.line([(x0, y0), ((x0 + x1) / 2 + 0.3, (y0 + y1) / 2), (x1, y1)], "w", both=False, smooth=True)
            a.part(ell(x1, y1 - 1.0, 1.7, 2.6), "wHG", bulge=1.1, cuts=(0.88, 0.4))
            a.dots([(int(x0), int(y0))], "n", both=False)
    elif k == 1:                                      # the aphid lion with a greenfly
        for y, dx, dy in ((12, 7, -5), (15, 8, 0), (18, 7, 5)):
            for sg in (-1, 1):
                a.line([(16 + sg * 2.6, y), (16 + sg * (2.6 + dx * 0.55), y + dy * 0.3), (16 + sg * (2.6 + dx), y + dy)], "t", both=False, smooth=False, out="o")
        m = a.part([(16, 9.6), (19, 10.4), (20.4, 14), (21, 18), (20, 23), (17.6, 28), (16.6, 30.6), (15.4, 30.6), (14.4, 28), (12, 23), (11, 18), (11.6, 14), (13, 10.4)], "wctr", bulge=0.9,
                   cuts=(0.95, 0.5, 0.1))
        for y in (13, 16, 19, 22, 25, 27.6):
            a.line([(10, y - 0.6), (16, y + 0.6), (22, y - 0.6)], "r", clip=m, both=False, smooth=False)
        for sg in (-1, 1):
            a.line([(16 + sg * 2.8, 11), (16 + sg * 3.4, 18), (16 + sg * 1.4, 27)], "r", clip=m, both=False)
            for y in (14, 17, 20, 23):
                a.dots([(int(16 + sg * (5.2 - (y > 20))), y)], "c", both=False)
        for y in (11, 14, 17, 20, 23):
            a.dots([(15, y), (16, y)], "w", both=False)
        a.part([(10.6, 1.6), (15, 0.9), (20, 1.6), (21, 3.6), (18, 5.4), (13, 5.4), (10.6, 3.8)], "HGg", bulge=1.0, cuts=(0.85, 0.35))                       # the greenfly
        for x in (12, 15, 18):
            a.line([(x, 5), (x - 0.4, 7)], "g", both=False, smooth=False)
        a.dots([(20, 2), (11, 2)], "k", both=False)
        for sg in (-1, 1):
            a.line([(16 + sg * 1.4, 8.4), (16 + sg * 4, 6.6), (16 + sg * 3.6, 4), (16 + sg * 1.6, 3)], "u", both=False, smooth=True, out="o")
        a.part(ell(16, 9, 2.8, 2.2), "ctr", bulge=1.0, cuts=(0.85, 0.3))
        a.dots([(14, 9), (17, 9)], "k", both=False)
    else:                                             # the cocoon in a curled leaf
        leaf(a, [(3, 28, 1), (2.6, 16), (8, 6), (19, 1.8), (29, 3, 1), (30.4, 14), (25, 24.6), (14, 30)], "HGg", "n",
             ([(3.4, 27.6), (15, 17), (28.6, 3.6)], [(8, 23), (6, 12)], [(20, 12), (19, 3)], [(9, 22.4), (17, 28)], [(20, 12), (28, 15)]))
        for q in ([(5, 11), (14, 15), (27, 9)], [(6, 25), (16, 18), (27, 21)], [(12, 5), (16, 15), (14, 28)], [(22, 4), (17, 15), (23, 26)]):
            a.line(q, "w", both=False, smooth=False)
        m = a.part(ell(16.4, 15.6, 7.6, 7.4), "wwsS", bulge=1.0, cuts=(0.9, 0.55, 0.12))
        for q in ([(9, 12), (16, 14), (24, 12)], [(9, 19), (17, 20.6), (24, 18)]):
            a.line(q, "S", clip=m, both=False)
        a.dots([(13, 10), (12, 12), (19, 16), (15, 17), (20, 21)], "S", both=False)
    return a


# red underwing, Catocala nupta: very big; grey fore wings like old bark or brick, with jagged black double lines and a kidney
# mark; under them hind wings in crimson with a bent black band and a broad black border, the fringe white. The show
# pose: disturbed, it slips the grey aside and flashes red.
# https://en.wikipedia.org/wiki/Catocala_nupta
PAL2["redunderwing"] = dict(o=(38, 32, 44), k=(52, 44, 58), d=(92, 86, 100), D=(130, 124, 134), g=(166, 160, 164), G=(200, 194, 190), w=(250, 248, 240), t=(186, 164, 138),
                            R=(238, 76, 72), H=(255, 134, 108), r=(184, 44, 62))


def big_redunderwing(f):
    a = Art()
    if f == 2:
        hw = [(34, 31, 1), (45, 29), (55, 31), (60.6, 37), (60, 43), (58, 48), (53, 53), (46, 56.4), (39, 55), (35, 49, 1)]
        fw = [(34, 18.6, 1), (43, 11), (53, 5), (60.4, 3.4), (62, 6), (61.4, 13), (58, 21), (52, 28), (44, 31.6), (35, 31, 1)]
        ls = [([(42, 11.6), (43.6, 15), (41, 18), (43, 22), (40, 26), (41, 32)], "k"), ([(52, 5), (54, 9), (51.6, 13), (53.4, 17), (49, 20), (49.6, 24), (45.6, 27), (46, 32)], "k"),
              ([(57.6, 3.6), (58, 9), (56, 14), (55.6, 19), (51.6, 24), (49, 30)], "G")]
        kid = (48, 13.6)
    else:
        d = f * 1.8
        hw = [(36, 38), (46, 45), (52, 50), (49, 55.6), (42, 57.6), (36, 55)]
        fw = [(34, 20, 1), (42, 21.6 - d * 0.5), (51, 28 - d), (59, 39 - d * 1.4), (61.4, 47 - d * 1.4), (57, 51.6 - d), (49, 55 - d * 0.4), (41, 55), (34, 49, 1)]
        ls = [([(43, 21 - d * 0.5), (45, 26 - d * 0.5), (42, 29), (43, 33), (38, 35), (38, 39), (33, 40)], "k"),
              ([(54, 31 - d), (56, 36 - d), (52.6, 38 - d), (53, 43 - d), (48, 43 - d * 0.5), (47.6, 48), (42, 47), (41, 52), (35, 51)], "k"),
              ([(58, 38 - d * 1.2), (57.6, 45 - d), (52.6, 48 - d), (48, 52), (42, 53.4)], "G")]
        kid = (48.4, 34.4 - d)
    r, l = a.pair(hw, "HRr", bulge=0.25, cuts=(0.93, 0.35))
    m = r | l
    if f == 2:
        for q in ([(36, 34), (46, 38), (58, 40)], [(36, 36), (44, 44), (51, 53)], [(36, 38), (40, 47), (41, 55)]):
            a.line(q, "r", clip=m)
        a.line([(51.4, 30), (52, 36), (48, 40), (46, 45), (41, 46.4), (38, 45)], "k", r=1.7, clip=m)       # the bent band
        a.rim(m, "k", 4.4, lambda x, y: x > 38 and y > 32 and (x > 54 or y > 41))
        a.rim(m, "w", 1.0, lambda x, y: (x > 54 or y > 44) and x > 38 and y > 33)
    else:
        a.rim(m, "k", 3.0, lambda x, y: y > 46)
        a.rim(m, "w", 1.0, lambda x, y: y > 50)
    r, l = a.pair(fw, "GgDd", bulge=0.3, cuts=(0.96, 0.45, 0.06))
    m = r | l
    for i, (q, c) in enumerate(ls):
        if c == "k":
            a.line([(x + 1.6, y + 0.6) for x, y in q], "G", clip=m, smooth=False)
            a.line([(x - 1.8, y - 0.4) for x, y in q], "d", clip=m, smooth=False)
        a.line(q, c, clip=m, smooth=False)
    a.mark(ell(kid[0], kid[1], 2.6, 2.4), "G", m)
    a.mark(ell(kid[0], kid[1], 1.5, 1.5), "k", m)
    a.rim(m, "d", 1.0, lambda x, y: (x > 54 and int(y) % 3 == 0) if f == 2 else (y > 36 - 2 * f and (int(x) + int(y)) % 3 == 0))
    for x, y in (((38, 22), (45, 19), (46, 24), (56, 16)) if f == 2 else ((39, 26), (37, 31), (42, 40), (45, 39), (38, 45), (52, 33 - f * 2))):
        a.dots([(x, y), (x + 1, y)], "t")
    m = a.body([(32, 30), (36.6, 31), (37.4, 39), (35.6, 49), (33.6, 56), (32, 57)], "GgDd", bulge=1.0, cuts=(0.95, 0.5, 0.1))
    for y in (35, 39.4, 43.8, 48, 52):
        a.line([(32, y + 0.8), (38, y - 0.8)], "d", clip=m)
    th = fuzz(a, a.mask(a.half([(32, 13), (37.4, 14), (40.4, 19.4), (39, 26.6), (35.6, 31.4), (32, 32.4)])), 4)
    m = a.part(th, "GgDd", bulge=1.0, cuts=(0.94, 0.5, 0.1))
    a.line([(33, 17.6), (36, 16), (39.6, 18)], "k", clip=m)
    a.line([(35.6, 19), (36.4, 25), (34, 30)], "d", clip=m)
    a.dots([(33, 21), (33, 22), (33, 23)], "t")
    st = f == 1
    a.line([(33.6, 9), (38, 4.6), (44, 2 + st), (51, 1.6 + st)] if f == 2 else [(33.6, 9), (39, 5.6), (46, 5 + st), (54, 9 + st), (58.6, 16 + st)], "k", smooth=True)
    m = a.body([(32, 6.6), (35, 7.6), (36.2, 11), (34.8, 14), (32, 14.6)], "GgDd", bulge=0.9, cuts=(0.92, 0.45, 0.1))
    a.pair(ell(35.6, 10.2, 1.4, 1.8), "k")
    a.dots([(28, 9)], "w", both=False)
    return a


def mid_redunderwing(f):
    a = Art(32)
    if f:
        hw = [(17, 15), (23, 14.4), (29.4, 17), (29, 22), (25, 26.4), (20, 27.6), (17, 24)]
        fw = [(17, 9, 1), (22, 5.4), (28, 2), (30.4, 3), (29, 9), (25, 14), (17, 15.4, 1)]
        ls = [[(21, 6), (22, 9), (20, 12), (21, 15)], [(26, 3), (27, 6), (25, 9), (25, 13)]]
        kid = (23, 7)
    else:
        hw = [(18, 20), (24, 23), (24.6, 26.6), (18, 28)]
        fw = [(17, 9.6, 1), (22, 11), (27, 15.6), (30.4, 22), (28, 25), (22, 27), (17, 25, 1)]
        ls = [[(23, 11), (22, 15), (19, 17), (17, 20)], [(28, 17), (27, 21), (23, 22), (21, 25)]]
        kid = (24, 17)
    ms = a.pair(hw, "HR", bulge=0.3, cuts=(0.9,))
    m = ms[0] | ms[1]
    if f:
        a.line([(25, 15), (25, 18), (22, 20), (19, 22)], "k", r=0.8, clip=m)
        a.rim(m, "k", 2.2, lambda x, y: x > 27 or y > 22)
        a.rim(m, "w", 1.0, lambda x, y: x > 28 or y > 24.6)
    else:
        a.rim(m, "k", 1.6, lambda x, y: y > 25)
    ms = a.pair(fw, "GgD", bulge=0.3, cuts=(0.95, 0.4))
    m = ms[0] | ms[1]
    for q in ls:
        a.line([(x + 1, y) for x, y in q], "G", clip=m, smooth=False)
        a.line(q, "k", clip=m, smooth=False)
    a.dots([kid, (kid[0], kid[1] + 1)], "k")
    m = a.body([(16, 14), (18.4, 15), (18, 22), (16, 28)], "gD", cuts=(0.4,))
    for y in (18, 21, 24):
        a.dots([(15, y), (16, y)], "d", both=False)
    a.body([(16, 6.4), (18.8, 7.2), (19.8, 10), (18, 14.4), (16, 15.4)], "GgD", bulge=1.0, cuts=(0.93, 0.4))
    a.line([(17, 4.6), (20, 2), (24, 1.2)] if f else [(17, 4.6), (21, 2.6), (26, 4), (28, 7)], "k", smooth=False)
    a.body([(16, 3.4), (17.6, 4), (17.8, 6.4), (16, 7.2)], "gD", cuts=(0.4,))
    a.dots([(17, 5)], "k")
    return a


FIELD2["redunderwing"] = (["", "..kk....", "....kkoo", "......ot", "....ooss", "...ossts", "..oskskt", ".oskssks", ".oksskts", "oskssoks", "ossksnst", "okssksos",
                           ".oksktos", "..oksoot", "...ooros", "......oo"],
                          ["...kk...", ".....koo", "ooo...ot", "osskoost", "oskssoss", ".oskssts", "..osksss", "..ooooos", ".orrkrrs", "orrkrrot", "okkrrrkt", "wokrrkos",
                           ".wkkkrot", "..wwokos", "....ooot", ".......o"])


#@@END
def collect(prefix):
    return {k[len(prefix):]: v for k, v in list(globals().items()) if k.startswith(prefix) and callable(v)}


BIG2, MID2, STAGE2 = collect("big_"), collect("mid_"), collect("stage_")
PLAN = OrderedDict([
    ("wood", ["speckled", "woodant", "nutweevil", "waspbeetle", "snakefly", "horntail", "emperor", "hornet", "dorbeetle", "sexton", "peppered",
              "oakcricket"]),
    ("stream", ["demoiselle", "mayfly", "caddis", "divingbeetle", "waterscorpion", "backswimmer", "stonefly", "whirligig", "goldenring", "muskbeetle",
                "poplarhawk"]),
    ("heath", ["tigerbeetle", "sandwasp", "studdedblue", "potterwasp", "bluewing", "grayling", "velvetant", "mantis", "fieldcricket", "gardentiger",
               "antlion"]),
    ("town", ["firebug", "leafcutter", "hummingmoth", "commonwasp", "vapourer", "earwig", "silverfish", "cockroach", "housecricket", "cranefly",
              "lacewing", "redunderwing"])])
SPECIES2 = OrderedDict((h, [s for s in ids if s in BIG2 and s in MID2 and s in FIELD2]) for h, ids in PLAN.items())
SPECIES2 = OrderedDict((h, ids) for h, ids in SPECIES2.items() if ids)
ALL2 = [s for ids in SPECIES2.values() for s in ids]
REARED2 = [s for s in ALL2 if s in STAGE2]


# ==== the contract ===================================================================================================
def big(sid, frame):
    return BIG2[sid](frame).canvas(PAL2[sid])


def mid(sid, frame):
    return MID2[sid](frame).canvas(PAL2[sid])


def stage(sid, k):
    return STAGE2[sid](k).canvas(PAL2[sid])


def field_up(sid, k):
    """The field picture, head up: rows of 8 keys are the left half (the right one is its mirror), rows of 16 are whole."""
    rows = FIELD2[sid][k] or FIELD2[sid][0]
    a = Art(16)
    if sid in LEGS2:
        key, legs = LEGS2[sid]
        for i, (x, y, fx, fy) in enumerate(legs):
            for side in (0, 1):
                d = 0 if FIELD2[sid][1] else (1 if (i + side + k) % 2 else 0) * (1 if fy > y else -1)
                a.dots([((x, 15 - x)[side], y), ((fx, 15 - fx)[side], fy + d)], key, both=False)
    for y, r in enumerate(rows):
        if len(r) <= 8:
            r = (r + "." * 8)[:8]
            r += r[::-1]
        a.rows([r], 0, y)
        body = [x for x in range(8, 16) if r[x] not in ".o"]
        if body and r.count("s") < 4:                         # the side away from the light
            x = body[-1]
            c = a.p[y][x]
            if c in SHADE and len(body) > 1:
                a.p[y][x] = SHADE[c]
    for x, y, c in DOTS2.get(sid, ()):
        if a.p[y][x] not in (None, "o"):
            a.p[y][x] = c
    return a


def field(sid, frame):
    """0, 1: head up; 2, 3: head right (a quarter turn)."""
    a = field_up(sid, frame & 1)
    if frame >= 2:
        b = Art(16)
        for y in range(16):
            for x in range(16):
                b.p[x][15 - y] = a.p[y][x]
        a = b
    return a.canvas(FIELD_PALETTE)


PALETTES2 = {k: list(v.values()) for k, v in PAL2.items()}


def sheet(sid):
    im = Image.new("RGB", (192, 96), hs.MAGENTA)
    for k in range(3):
        im.paste(big(sid, k).image(), (k * 64, 0))
    for k in range(2):
        im.paste(mid(sid, k).image(), (k * 32, 64))
    if sid in REARED2:
        for k in range(3):
            im.paste(stage(sid, k).image(), (64 + k * 32, 64))
    return im


def field_sheet():
    im = Image.new("RGB", (64, 16 * len(ALL2)), hs.MAGENTA)
    for r, sid in enumerate(ALL2):
        for k in range(4):
            im.paste(field(sid, k).image(), (k * 16, r * 16))
    return im


def borders(sid):
    """Coloured pixels (not outline) on the edge of a big or mid picture: the shape is cut there."""
    bad = []
    for fn, n in ((big, 3), (mid, 2)):
        for k in range(n):
            cv = fn(sid, k)
            e = sum(cv.p[y][x] not in (None, PAL2[sid]["o"]) for y in range(cv.h) for x in range(cv.w) if x in (0, cv.w - 1) or y in (0, cv.h - 1))
            if e:
                bad.append("%s %s %d: %d coloured pixels on the border" % (sid, fn.__name__, k, e))
    return bad


def write_all(out):
    """Write every finished sheet; returns {name: number of colours} and refuses more than 15."""
    os.makedirs(out, exist_ok=True)
    count = {}
    for name, im in [(sid, sheet(sid)) for sid in ALL2] + [("field2", field_sheet())]:
        count[name] = colours(im)
        if count[name] > 15:
            raise ValueError("%s: %d colours (15 at most)" % (name, count[name]))
        im.save(os.path.join(out, name + ".png"))
    return count


def preview(path, scale, only=None, bg=(104, 146, 84)):
    """Every picture of the species, enlarged; an id of art_insects.py may stand among them, to compare."""
    ids = only or ALL2
    W, H, cols = 64 * 3 + 32 * 3 + 16 * 2 + 12, 64 + 12, 1 if len(ids) < 4 else 2
    rows = (len(ids) + cols - 1) // cols
    im = Image.new("RGB", (W * cols * scale, H * rows * scale), bg)
    dr = ImageDraw.Draw(im)
    for i, sid in enumerate(ids):
        ox, oy = (i % cols) * W, (i // cols) * H
        old = sid in kit.SPECIES
        B, M, S, F = (kit.big, kit.mid, kit.stage, kit.field) if old else (big, mid, stage, field)
        items = [(B, k, k * 64, 0) for k in range(3)] + [(M, k, 194 + k * 32, 0) for k in range(2)]
        if sid in (kit.REARED if old else REARED2):
            items += [(S, k, 194 + k * 32, 32) for k in range(3)]
        items += [(F, k, 260 + (k & 1) * 18, (k >> 1) * 16) for k in range(4)]
        for fn, k, x, y in items:
            cv = fn(sid, k)
            for yy in range(cv.h):
                for xx in range(cv.w):
                    c = cv.p[yy][xx]
                    if c is not None:
                        X, Y = (ox + x + xx) * scale, (oy + y + yy) * scale
                        im.paste(c, (X, Y, X + scale, Y + scale))
        if not old:
            for line in borders(sid):
                print(line)
        dr.text((ox * scale + 4, (oy + 65) * scale), sid, fill=(255, 246, 220))
    im.save(path)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(GAME, "art", "insects"))
    ap.add_argument("--preview")
    ap.add_argument("--scale", type=int, default=3)
    ap.add_argument("--only")
    ap.add_argument("--habitat")
    a = ap.parse_args(argv)
    ids = a.only.split(",") if a.only else SPECIES2[a.habitat] if a.habitat else None
    if not a.preview or not ids:
        count = write_all(a.out)
        print("colours: " + ", ".join("%s %d" % kv for kv in count.items()))
        for sid in ALL2:
            for line in borders(sid):
                print(line)
    if a.preview:
        preview(a.preview, a.scale, ids)


if __name__ == "__main__":
    main()
