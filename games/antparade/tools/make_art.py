#!/usr/bin/env python3
"""Crumb Parade: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and tile is drawn here with games/common/tools/house_style.py.
The layouts (SPRITES, FOODS, TILES) are shared with build_assets.py.

Writes, in the art folder (default games/antparade/art):
  sprites.png        the drum major, the ants in five directions, the shoe, the robin, the can, the berries, the signs
  food.png           five picnics, each in four states of eaten
  tiles/ground.png   the lawn, the tall grass round it, the water, 8x8 each (what a puddle, a stone or a bridge cuts
                     through is painted by the game: src/ground.c, in the same fifteen colours)

    python3 games/antparade/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
"""
import argparse
import math
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(HERE)
ROOT = os.path.abspath(os.path.join(GAME, "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "games", "common", "tools"))
import house_style as hs  # noqa: E402

Canvas = hs.Canvas
SHEET_W, SHEET_H = 256, 256
# name, x, y, w, h, frames, palette group (build_assets.py OBJ_PAL)
SPRITES = [
    ("m_run", 0, 0, 24, 32, 2, "hero"),         # the drum major, to the right: runs; lays the scent; twirls his baton
    ("m_draw", 48, 0, 24, 32, 2, "hero"),
    ("m_twirl", 96, 0, 24, 32, 4, "hero"),
    ("m_sad", 192, 0, 24, 32, 1, "hero"),
    ("m_happy", 216, 0, 24, 32, 1, "hero"),
    ("ant", 0, 32, 16, 16, 15, "ant"),          # east, south-east, south, north-east, north: three steps each
    ("flat", 240, 32, 16, 16, 1, "ant"),
    ("swim", 16, 48, 16, 16, 2, "ant"),
    ("bang", 144, 96, 16, 16, 2, "props"),      # an ant dares not go on: a cream bubble, then a red one
    ("cross", 144, 112, 16, 16, 1, "props"),    # here an ant was lost; here the line is broken
    ("ping", 176, 96, 8, 8, 2, "props"),        # a dot of the ring that closes in on it, gold, red
    ("berry", 48, 48, 16, 16, 3, "props"),      # strawberry, blueberry, sugar
    ("basket", 96, 48, 16, 16, 1, "props"),
    ("times", 112, 48, 16, 16, 2, "props"),     # x2, x3
    ("hand", 144, 48, 16, 16, 1, "props"),
    ("arrow", 160, 48, 16, 16, 1, "props"),
    ("leaf", 176, 48, 16, 8, 1, "props"),       # an ant's umbrella
    ("lost", 176, 56, 8, 8, 1, "props"),        # a sweat drop
    ("plus", 184, 56, 8, 8, 1, "props"),
    ("note", 192, 48, 8, 8, 2, "props"),
    ("drop", 192, 56, 8, 8, 2, "props"),        # falls, bursts
    ("puff", 208, 48, 8, 8, 3, "props"),
    ("bit", 232, 48, 8, 8, 3, "props"),         # confetti
    ("nest", 0, 64, 32, 32, 1, "props"),
    ("robin", 32, 64, 32, 32, 4, "big"),        # stands, pecks, two of the wings
    ("can", 160, 64, 48, 32, 1, "big"),
    ("shoe", 0, 96, 48, 48, 1, "big"),
    ("dark", 48, 96, 24, 24, 4, "props"),       # a quarter of the shoe's shadow, it grows
]
FOODS = ["cake", "melon", "sandwich", "donut", "pie"]
FOOD_STATES = 4
TILES = ["lawn%d" % i for i in range(8)] + ["water%d" % i for i in range(4)] + ["tall%d" % i for i in range(4)] + \
        ["edge_n0", "edge_n1", "edge_s0", "edge_s1", "edge_w0", "edge_w1", "edge_e0", "edge_e1", "edge_nw", "edge_ne", "edge_sw", "edge_se"]

# ---- colours --------------------------------------------------------------------------------------------------------------------
OUT = (34, 16, 44)
WHITE, EYE = (255, 252, 240), (255, 255, 255)
ANT = [(236, 132, 84), (190, 82, 60), (138, 48, 56), (92, 30, 54)]
ANT2 = [(190, 160, 250), (132, 98, 214), (92, 62, 164), (58, 38, 116)]          # the other nest's
HERO = [(238, 146, 92), (198, 92, 62), (146, 54, 56), (98, 32, 54)]
COAT = [(255, 112, 104), (226, 52, 72), (160, 28, 70)]
GOLD = [(255, 236, 130), (246, 184, 52), (182, 112, 34)]
P = dict(o=(30, 18, 44), w=(255, 252, 238), y=(255, 232, 122), g=(246, 184, 52), b=(176, 110, 52), t=(116, 68, 52),
         r=(240, 70, 78), d=(162, 32, 70), l=(158, 222, 92), e=(58, 148, 76), c=(150, 224, 250), n=(66, 134, 220), v=(64, 56, 140),
         s=(196, 200, 222), p=(246, 144, 200))
BIG = dict(o=(30, 18, 44), w=(255, 252, 240), s=(206, 212, 228), k=(140, 146, 176), r=(236, 88, 60), d=(172, 44, 58), y=(250, 196, 70),
           b=(168, 124, 92), t=(118, 80, 72), u=(80, 54, 64), c=(108, 214, 206), m=(40, 150, 164), e=(28, 98, 128), n=(70, 110, 220), v=(44, 62, 150))
F = dict(o=(40, 20, 46), w=(255, 250, 236), c=(246, 224, 190), a=(228, 176, 112), b=(176, 114, 68), t=(112, 64, 52), r=(242, 78, 84), d=(176, 36, 70),
         p=(255, 164, 196), q=(222, 104, 158), g=(176, 224, 96), e=(76, 160, 80), y=(255, 220, 96), v=(120, 84, 190), s=(206, 196, 214))
# the ground's fifteen (BG 1), the places of ground.c's C_* there; four times of the day
GROUND = [
    ("g0", (168, 214, 96)), ("g1", (136, 192, 78)), ("g2", (112, 170, 70)), ("g3", (66, 122, 66)),
    ("w0", (176, 234, 246)), ("w1", (92, 184, 226)), ("w2", (42, 104, 178)), ("wh", (255, 250, 236)),
    ("mud", (190, 158, 102)), ("s0", (222, 220, 222)), ("s1", (164, 162, 178)), ("s2", (62, 50, 82)),
    ("y0", (252, 212, 92)), ("y1", (206, 146, 56)), ("red", (232, 76, 80))]
G = dict(GROUND)


def flat(cv, cx, cy, rx, ry, c):
    hs.ellipse(cv, cx, cy, rx, ry, None, flat=c)


def line(cv, ax, ay, bx, by, r, c):
    hs.capsule(cv, ax, ay, bx, by, r, None, flat=c)


# ---- the ants --------------------------------------------------------------------------------------------------------------------
def ant(k):
    """from above, on its way to one side: east, south-east, south, north-east, north"""
    d, f = k // 3, k % 3
    a = math.radians((0, 45, 90, -45, -90)[d])
    ca, sa = math.cos(a), math.sin(a)
    cv = Canvas(16, 16)

    def at(x, y):
        return 8 + x * ca - y * sa, 8 + x * sa + y * ca
    for side in (-1, 1):                                                # the legs: three and three, by turns
        for i, x in enumerate((-1.6, 0.2, 2.0)):
            sw = (0, 1.5, -1.5)[f] * (1 if (i + (side > 0)) % 2 else -1)
            ax, ay = at(x, side * 1.2)
            bx, by = at(x + (i - 1) * 1.5 + sw, side * 5.6)
            line(cv, ax, ay, bx, by, 0.55, OUT)
        ax, ay = at(5.2, side * 0.8)
        bx, by = at(7.3, side * (2.6 + (f == 1) * 0.6))
        line(cv, ax, ay, bx, by, 0.5, OUT)
    body = Canvas(16, 16)
    for x, r, s in ((-3.9, 3.0, 0), (0.2, 1.9, 0), (3.9, 2.6, 0)):
        cx, cy = at(x, 0)
        hs.ellipse(body, cx, cy, r, r, ANT)
    body.outline(OUT)
    cv.paste(body, 0, 0)
    for side in (-1, 1):
        ex, ey = at(4.5, side * 1.5)
        cv.set(int(ex), int(ey), EYE)
    return cv


def ant_flat(_f):
    cv = Canvas(16, 16)
    for a in range(0, 360, 45):
        line(cv, 8, 9, 8 + 6.6 * math.cos(math.radians(a + 20)), 9 + 4.6 * math.sin(math.radians(a + 20)), 0.6, OUT)
    flat(cv, 8, 9, 5.4, 3.6, ANT[1])
    flat(cv, 7.4, 8.4, 3.4, 1.9, ANT[0])
    cv.outline(OUT)
    for x in (6, 10):
        cv.set(x - 1, 8, OUT), cv.set(x, 9, OUT), cv.set(x, 7, OUT), cv.set(x - 1, 9, EYE)
    return cv


def bang(f):
    """a "!" in a bubble, its point on whom it calls for: gold rim, then red all over (seen on grass, water and tall grass alike)"""
    cv = Canvas(16, 16)
    paper, ink, rim = (P["w"], P["d"], P["g"]) if f == 0 else (P["r"], P["w"], P["d"])
    cv.rect(3, 1, 12, 11, paper), cv.rect(2, 2, 13, 10, paper)
    cv.rect(3, 11, 12, 11, rim), cv.set(2, 10, rim), cv.set(13, 10, rim)
    cv.rect(6, 12, 9, 12, rim), cv.rect(7, 13, 8, 14, rim)
    cv.rect(7, 2, 8, 7, ink), cv.rect(7, 9, 8, 10, ink)
    cv.outline(P["o"])
    return cv


def cross(_f):
    cv = Canvas(16, 16)
    for r, c in ((3.0, P["o"]), (2.1, P["w"]), (1.2, P["r"])):
        line(cv, 4, 4, 11, 11, r, c)
        line(cv, 11, 4, 4, 11, r, c)
    return cv


def ping(f):
    cv = Canvas(8, 8)
    cv.rect(2, 2, 5, 5, (P["y"], P["r"])[f]), cv.rect(2, 5, 5, 5, (P["g"], P["d"])[f])
    cv.outline(P["o"])
    return cv


def ant_swim(f):
    """in the water: a head, two feelers, rings"""
    cv = Canvas(16, 16)
    W = (214, 246, 255)
    for i in range(40):
        a = i / 40.0 * 2 * math.pi
        r = 5.6 + f * 1.6
        if (i // 5 + f) % 2:
            cv.set(int(8 + r * math.cos(a)), int(10 + r * 0.6 * math.sin(a)), W)
    for s in (-1, 1):
        line(cv, 8 + s, 5 + f, 8 + s * 3, 2.4 + f, 0.55, OUT)
    hd = Canvas(16, 16)
    hs.ellipse(hd, 8, 8 + f, 3.0, 2.8, ANT)
    hd.outline(OUT)
    cv.paste(hd, 0, 0)
    cv.rect(6, 7 + f, 6, 8 + f, EYE), cv.rect(9, 7 + f, 9, 8 + f, EYE)
    return cv


# ---- the drum major -----------------------------------------------------------------------------------------------------------------
def major(legs=0, arm=(19.5, 13), baton=None, dy=0, face="on", hat=0):
    """an ant in a red coat and a tall hat, to the right; arm: his front hand, baton: an angle, in turns / 16"""
    cv = Canvas(24, 32)
    dy += 8
    a, b = {0: (-2.8, 2.8), 1: (0.4, -0.4), 2: (-1.6, 1.6)}[legs]
    for d, c in ((b, HERO[3]), (a, HERO[2])):                           # the legs
        line(cv, 11, 17 + dy, 11 + d, 29, 1.1, c)
        cv.rect(int(11 + d - 1), 30, int(11 + d + 2), 30, HERO[3])
    hs.ellipse(cv, 6.4, 16.4 + dy, 4.0, 3.3, HERO)                      # his behind
    line(cv, 11, 13.2 + dy, 11.2, 16.2 + dy, 3.0, COAT[1])              # the coat
    line(cv, 10.2, 12.6 + dy, 10, 16 + dy, 1.1, COAT[0])
    cv.rect(12, 12 + dy, 12, 17 + dy, GOLD[0])
    cv.rect(8, 18 + dy, 14, 18 + dy, COAT[2])
    hs.ellipse(cv, 13.2, 9.2 + dy, 5.2, 4.4, HERO)                      # the head
    top = dy - 4 + hat                                                  # the hat: tall, a gold band, a plume
    for y in range(top, 6 + dy):
        cv.rect(10, y, 16, y, COAT[1]), cv.rect(10, y, 11, y, COAT[0]), cv.rect(16, y, 16, y, COAT[2])
    cv.rect(10, top, 16, top, GOLD[1])
    cv.rect(9, 5 + dy, 19, 5 + dy, GOLD[1]), cv.rect(9, 6 + dy, 18, 6 + dy, OUT)
    flat(cv, 13.5, 1.6 + dy, 1.6, 1.6, GOLD[0])
    line(cv, 9.6, top + 0.6, 7.6, top + 4.6, 1.4, WHITE)
    ax, ay = arm
    line(cv, 12, 13.6 + dy, ax, ay + dy, 1.0, COAT[1])
    cv.outline(OUT)
    if baton is not None:
        t = baton / 16.0 * 2 * math.pi
        cx, cy = math.cos(t), math.sin(t)
        st = Canvas(24, 32)
        line(st, ax - cx * 4, ay + dy - cy * 4, ax + cx * 4, ay + dy + cy * 4, 0.7, WHITE)
        flat(st, ax + cx * 4.4, ay + dy + cy * 4.4, 1.7, 1.7, GOLD[1])
        st.outline(OUT)
        cv.paste(st, 0, 0)
    flat(cv, ax, ay + dy, 1.2, 1.2, HERO[1])
    ey = 8 + dy
    if face == "on":
        cv.rect(14, ey, 16, ey + 3, EYE), cv.rect(15, ey + 1, 16, ey + 3, OUT), cv.set(15, ey + 1, EYE)
    elif face == "happy":
        cv.set(13, ey + 1, OUT), cv.set(14, ey, OUT), cv.set(15, ey, OUT), cv.set(16, ey + 1, OUT)
        cv.rect(14, ey + 3, 16, ey + 3, HERO[3])
    else:
        cv.rect(14, ey + 1, 16, ey + 3, EYE), cv.rect(14, ey + 2, 15, ey + 3, OUT), cv.set(16, ey, OUT), cv.set(15, ey, OUT)
        cv.rect(14, ey + 5, 16, ey + 5, HERO[3])
    return cv


def m_run(f):
    return major(f, (18, 13), 13.4 if f == 0 else 14.2, dy=-f)


def m_draw(f):
    return major(f, (18, 15), 2.6, dy=-f)


def m_twirl(f):
    return major(1, (18.4, 7.6), (12, 0, 4, 8)[f] + 0.0, dy=0)


def m_sad(_f):
    return major(2, (15, 17), 4.6, dy=1, face="sad", hat=1)


def m_happy(_f):
    return major(2, (18.4, 7), 13.6, dy=-1, face="happy")


# ---- small things ---------------------------------------------------------------------------------------------------------------------
def berry(f):
    cv = Canvas(16, 16)
    if f == 0:
        for y in range(5, 14):
            w = (5, 5.4, 5.2, 4.8, 4.2, 3.4, 2.6, 1.8, 0.8)[y - 5]
            for x in range(int(8 - w), int(8 + w)):
                cv.set(x, y, P["r"] if x < 9 + (12 - y) * 0.3 else P["d"])
        for x, y in ((5, 7), (9, 7), (7, 9), (10, 10), (8, 11)):
            cv.set(x, y, P["y"])
        for a, b in ((4, 4), (7, 3), (11, 4)):
            line(cv, 8, 5, a + 0.5, b + 1, 0.8, P["e"])
        cv.rect(7, 4, 8, 5, P["l"]), cv.rect(8, 2, 8, 3, P["e"])
    elif f == 1:
        flat(cv, 8, 8.6, 5.0, 4.8, P["v"]), flat(cv, 7.2, 7.8, 3.6, 3.4, P["n"])
        cv.rect(5, 6, 6, 6, P["c"]), cv.rect(9, 5, 10, 7, P["v"]), cv.set(8, 6, P["o"]), cv.set(9, 6, P["o"])
    else:
        cv.rect(4, 5, 11, 12, P["w"]), cv.rect(9, 7, 11, 12, P["s"]), cv.rect(4, 5, 11, 6, P["w"]), cv.rect(4, 12, 11, 12, P["s"])
        for x, y in ((5, 9), (7, 10), (10, 9), (6, 7)):
            cv.set(x, y, P["c"])
    cv.outline(P["o"])
    return cv


def basket(_f):
    cv = Canvas(16, 16)
    for i in range(21):
        a = math.pi + i / 20.0 * math.pi
        cv.set(int(8 + 5 * math.cos(a)), int(7.5 + 5.4 * math.sin(a)), P["b"])
    cv.rect(2, 7, 13, 12, P["g"]), cv.rect(3, 13, 12, 13, P["b"])
    for y in range(9, 13):
        for x in range(2, 14):
            if (x // 2 + y) % 2:
                cv.set(x, y, P["b"])
    cv.rect(2, 7, 13, 8, P["w"])
    for x in range(2, 14, 4):
        cv.rect(x, 7, x + 1, 8, P["r"])
    cv.outline(P["o"])
    return cv


def times(f):
    """x2, x3 on a gold star"""
    cv = Canvas(16, 16)
    flat(cv, 8, 8, 7, 6.4, P["g"]), flat(cv, 7.4, 7.4, 5.8, 5.2, P["y"])
    dig = (("111", "001", "111", "100", "111"), ("111", "001", "011", "001", "111"))[f]
    for y, r in enumerate(dig):
        for x, c in enumerate(r):
            if c == "1":
                cv.set(9 + x, 6 + y, P["o"])
    for i in range(3):
        cv.set(4 + i, 7 + i, P["o"]), cv.set(6 - i, 7 + i, P["o"])
    cv.outline(P["o"])
    return cv


def hand(_f):
    cv = Canvas(16, 16)
    cv.rect(5, 1, 6, 8, P["w"]), cv.rect(7, 6, 12, 12, P["w"]), cv.rect(4, 8, 11, 13, P["w"]), cv.rect(2, 8, 4, 10, P["w"])
    cv.rect(11, 8, 12, 12, P["s"]), cv.rect(6, 13, 11, 13, P["s"])
    for x in (8, 10):
        cv.rect(x, 6, x, 8, P["s"])
    cv.outline(P["o"])
    return cv


def arrow(_f):
    cv = Canvas(16, 16)
    cv.rect(6, 1, 9, 7, P["g"])
    for i in range(6):
        cv.rect(3 + i, 7 + i, 12 - i, 7 + i, P["g"])
    cv.rect(6, 1, 7, 9, P["y"])
    cv.outline(P["o"])
    return cv


def leaf(_f):
    cv = Canvas(16, 8)
    for x in range(1, 15):
        h = int(4.4 * math.sqrt(max(0, 1 - ((x - 7.5) / 7.2) ** 2)))
        cv.rect(x, 6 - h, x, 6, P["e"])
        cv.set(x, 6 - h, P["l"]), cv.set(x, 7 - h, P["l"])
    cv.rect(2, 6, 13, 6, P["e"])
    cv.outline(P["o"])
    return cv


def small(name, f):
    cv = Canvas(8, 8)
    if name == "lost":
        cv.rect(3, 1, 3, 2, P["c"]), cv.rect(2, 3, 4, 5, P["c"]), cv.set(4, 5, P["n"]), cv.set(2, 3, P["w"])
        cv.outline(P["o"])
    elif name == "plus":
        cv.rect(3, 1, 4, 6, P["w"]), cv.rect(1, 3, 6, 4, P["w"]), cv.outline(P["o"])
    elif name == "note":
        cv.rect(4, 1, 4, 5, P["w"]), cv.rect(2, 5, 4, 6, P["w"])
        if f:
            cv.rect(5, 1, 6, 2, P["w"])
        cv.outline(P["o"])
    elif name == "drop":
        if f:
            for x, y in ((1, 3), (6, 3), (3, 1), (2, 5), (5, 5)):
                cv.set(x, y, P["w"])
        else:
            cv.rect(3, 0, 4, 3, P["c"]), cv.rect(3, 4, 4, 6, P["w"]), cv.rect(2, 4, 2, 5, P["n"]), cv.rect(5, 4, 5, 5, P["n"])
    elif name == "puff":
        flat(cv, 4, 4, 3.4 - f * 0.8, 3.4 - f * 0.8, P["w"] if f < 2 else P["s"])
        if f == 0:
            cv.rect(4, 5, 5, 6, P["s"])
    else:
        cv.rect(2, 2, 4, 5, (P["r"], P["y"], P["c"])[f]), cv.rect(2, 5, 4, 5, (P["d"], P["g"], P["n"])[f])
    return cv


def nest(_f):
    """an ant hill from above: rings of crumbs of earth, a hole"""
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            dx, dy = x + 0.5 - 16, y + 0.5 - 16
            a = math.atan2(dy, dx)
            r = math.hypot(dx, dy) + 0.8 * math.sin(a * 7) + 0.5 * math.sin(a * 11 + 1)
            if r > 14.4:
                continue
            nd = -(dx * 0.62 + dy * 0.78) / max(1.0, math.hypot(dx, dy))
            c = P["b"] if nd < -0.3 else P["g"] if nd > 0.72 and r > 7 and (x + y) % 2 else P["b"]
            if nd < -0.45 or r > 13.6:
                c = P["t"]
            if r < 8.4 and nd > 0.1:
                c = P["t"]
            if r < 6.6:
                c = P["o"]
            cv.set(x, y, c)
    for x, y in ((6, 11), (24, 9), (9, 23), (22, 23), (13, 5), (26, 17), (5, 17)):
        cv.rect(x, y, x + 1, y, P["g"]), cv.rect(x, y + 1, x + 1, y + 1, P["t"])
    cv.outline(P["o"])
    return cv


def dark(f):
    """a quarter of a round shadow that comes nearer: the upper left one"""
    cv = Canvas(24, 24)
    r = (9, 14, 19, 23.4)[f]
    for y in range(24):
        for x in range(24):
            d = math.hypot(23.5 - x, 23.5 - y)
            if d > r:
                continue
            if d > r - 1.5 or (f == 3 and (x + y) % 2 == 0) or (f < 3 and hs.dither_ok(x, y, 4 + f * 2)):
                cv.set(x, y, P["o"])
    return cv


# ---- the big ones -------------------------------------------------------------------------------------------------------------------------
def shoe(_f):
    """a garden shoe from above, laces and all"""
    cv = Canvas(48, 48)
    B = BIG
    for y in range(48):
        k = (y - 1) / 46.0
        if not 0 <= k <= 1:
            continue
        w = 19.4 * math.sqrt(max(0, 1 - (abs(k - 0.32) / 0.34) ** 2.6)) if k < 0.32 else 19.4 - 5.0 * math.sin(min(1, (k - 0.32) / 0.4) * math.pi / 2) if k < 0.72 else \
            14.4 * math.sqrt(max(0, 1 - ((k - 0.72) / 0.28) ** 2.4))
        for x in range(int(24 - w), int(24 + w)):
            e = min(x - (24 - w), 24 + w - 1 - x)
            c = B["w"] if e < 3 and x < 24 else B["s"] if e < 3 else B["r"]
            if c == B["r"] and x > 24 + w * 0.45:
                c = B["d"]
            cv.set(x, y, c)
    for y in range(2, 13):                                              # the toe cap
        w = 13.6 * math.sqrt(max(0, 1 - ((12 - y) / 10.5) ** 2))
        for x in range(int(24 - w), int(24 + w)):
            if cv.get(x, y) in (B["r"], B["d"]):
                cv.set(x, y, B["w"] if x < 30 else B["s"])
    cv.rect(13, 12, 34, 12, B["k"])
    flat(cv, 24, 35, 8.4, 8.6, B["o"]), flat(cv, 24, 36.5, 6.8, 6.8, B["v"]), flat(cv, 23, 35.5, 5, 5, B["n"])   # where the foot goes in: a blue sock
    cv.rect(20, 14, 27, 27, B["d"])
    for y in (15, 19, 23):                                              # the laces
        line(cv, 17.5, y, 30.5, y + 2, 1.0, B["w"])
        line(cv, 17.5, y + 2, 30.5, y, 1.0, B["s"])
    cv.outline(B["o"])
    return cv


def robin(f):
    cv = Canvas(32, 32)
    B = BIG
    dip = 1 if f == 1 else 0
    if f < 2:
        for x in (13, 18):
            cv.rect(x, 24, x, 28, B["u"]), cv.rect(x - 1, 29, x + 2, 29, B["u"])
        line(cv, 8, 19 - dip * 2, 2.6, 17 - dip * 6, 1.8, B["t"])       # the tail
        hs.ellipse(cv, 14, 18, 8.6, 7.4, [B["b"], B["b"], B["t"], B["u"]])
        flat(cv, 18, 20, 6.0, 5.2, B["r"])
        flat(cv, 14.6, 23, 5.4, 2.6, B["w"])
        line(cv, 7, 16, 14, 19, 3.0, B["t"]), line(cv, 7, 17.6, 13, 20.4, 1.2, B["u"])
        hx, hy = (20.5, 11) if not dip else (23, 19)
    else:
        line(cv, 8, 18, 2.4, 20, 1.8, B["t"])
        hs.ellipse(cv, 14, 18, 8.0, 5.6, [B["b"], B["b"], B["t"], B["u"]])
        flat(cv, 18, 19, 5.6, 4.0, B["r"])
        hx, hy = 21.5, 13
    hs.ellipse(cv, hx, hy, 5.8, 5.4, [B["b"], B["b"], B["t"], B["u"]])
    flat(cv, hx + 1.8, hy + 1.8, 4.0, 3.6, B["r"])
    ix, iy = int(hx), int(hy)
    if dip:
        cv.rect(ix + 1, iy + 5, ix + 3, iy + 7, B["y"]), cv.rect(ix + 2, iy + 8, ix + 2, iy + 9, B["y"])
    else:
        cv.rect(ix + 6, iy, ix + 8, iy + 1, B["y"]), cv.rect(ix + 5, iy + 2, ix + 7, iy + 2, B["y"]), cv.set(ix + 9, iy + 1, B["y"])
    if f >= 2:
        ty = 3 if f == 2 else 27
        for i in range(4):
            line(cv, 13, 17, 5 + i * 3.4, ty + abs(i - 1) * (1.6 if f == 2 else -1.6), 2.0, B["t"] if i % 2 else B["b"])
    cv.outline(B["o"])
    cv.rect(ix + 1, iy - 2, ix + 3, iy, B["w"]), cv.rect(ix + 2, iy - 1, ix + 3, iy, B["o"])
    return cv


def can(_f):
    """a watering can that pours, to the left"""
    cv = Canvas(48, 32)
    B = BIG
    for i in range(30):                                                 # the handle
        a = -1.9 + i / 29.0 * 2.9
        flat(cv, 34 + 9.4 * math.cos(a), 15 + 9.4 * math.sin(a), 1.6, 1.6, B["e"])
    line(cv, 22, 18, 9, 11, 2.0, B["m"]), line(cv, 22, 17, 9, 10.4, 0.9, B["c"])
    line(cv, 9.4, 7, 5.6, 14.6, 1.8, B["y"])
    for y in range(8, 27):
        for x in range(20, 39):
            cx = x + (y - 16) * 0.25
            if 20 <= cx <= 37:
                cv.set(x, y, B["c"] if cx < 24 else B["m"] if cx < 33 else B["e"])
    line(cv, 21.4, 8.6, 38, 8.6, 1.0, B["e"]), cv.rect(19, 25, 35, 26, B["e"])
    flat(cv, 28, 17, 3.4, 3.4, B["y"]), flat(cv, 28, 17, 1.5, 1.5, B["r"])
    cv.outline(B["o"])
    return cv


# ---- the picnics ----------------------------------------------------------------------------------------------------------------------------
def bite(cv, state, pts):
    """what is eaten: round bites, their rims stay outlined"""
    for i, (x, y, r) in enumerate(pts):
        if i >= state * len(pts) // (FOOD_STATES - 1):
            break
        for py in range(cv.h):
            for px in range(cv.w):
                if math.hypot(px + 0.5 - x, py + 0.5 - y) < r:
                    cv.p[py][px] = None


def food(kind, state):
    cv = Canvas(32, 32)
    if kind == "cake":                                                  # from above, a cherry in the middle
        flat(cv, 16, 17.4, 12.6, 12.0, F["b"]), flat(cv, 16, 15.4, 12.6, 12.0, F["q"]), flat(cv, 16, 14.8, 11.8, 11.2, F["p"])
        for i in range(8):
            a = i / 8.0 * 2 * math.pi + 0.3
            flat(cv, 16 + 8.8 * math.cos(a), 14.8 + 8.2 * math.sin(a), 2.0, 2.0, F["w"])
        flat(cv, 16, 14.6, 3.0, 2.9, F["d"]), flat(cv, 15.5, 14.2, 2.0, 1.9, F["r"])
        bite(cv, state, [(27, 25, 7.5), (28, 14, 7.5), (22, 29, 8), (4, 25, 9), (5, 11, 8.5), (18, 24, 7), (17, 2, 7.5), (26, 5, 6.5), (9, 19, 6)])
    elif kind == "melon":
        for y in range(6, 27):
            w = math.sqrt(max(0, 1 - ((y - 6) / 20.0) ** 2)) * 13.6
            for x in range(int(16 - w), int(16 + w)):
                e = math.hypot((x + 0.5 - 16) / 13.6, (y - 6) / 20.0)
                cv.set(x, y, F["e"] if e > 0.92 else F["g"] if e > 0.84 else F["w"] if e > 0.78 else F["r"] if y > 8 else F["p"])
        for x, y in ((9, 10), (14, 12), (20, 10), (23, 13), (12, 16), (18, 17), (15, 21)):
            cv.rect(x, y, x, y + 1, F["t"])
        bite(cv, state, [(7, 5, 5), (15, 4, 5.4), (24, 5, 5.6), (10, 10, 5), (20, 11, 5.6), (5, 11, 4.6), (15, 16, 5.6), (26, 11, 4.4), (13, 20, 4.4)])
    elif kind == "sandwich":
        for y in range(4, 28):
            w = (y - 3) * 0.58
            cv.rect(int(16 - w), y, int(16 + w) - 1, y, F["c"] if y < 26 else F["a"])
            cv.set(int(16 - w), y, F["a"]), cv.set(int(16 + w) - 1, y, F["a"])
        cv.rect(3, 22, 28, 23, F["g"]), cv.rect(3, 24, 28, 24, F["r"]), cv.rect(2, 25, 29, 27, F["a"])
        for x in range(4, 28, 3):
            cv.set(x, 21, F["g"]), cv.set(x + 1, 24, F["y"])
        for x, y in ((14, 12), (18, 15), (12, 18), (20, 19)):
            cv.set(x, y, F["a"])
        bite(cv, state, [(27, 27, 7), (16, 3, 6), (28, 19, 6), (4, 27, 7), (16, 11, 5.6), (21, 26, 6), (6, 18, 6), (22, 16, 5), (12, 17, 4)])
    elif kind == "donut":
        flat(cv, 16, 17.2, 12.8, 11.8, F["b"]), flat(cv, 16, 15.6, 12.8, 11.6, F["a"]), flat(cv, 16, 15, 11.6, 10.4, F["q"]), flat(cv, 15.4, 14.4, 10.6, 9.4, F["p"])
        for i in range(14):
            a, r = i * 2.4, 6.6 + (i % 3) * 1.4
            x, y = int(16 + r * math.cos(a)), int(14.6 + r * 0.9 * math.sin(a))
            cv.rect(x, y, x + 1, y, (F["w"], F["y"], F["v"], F["g"])[i % 4])
        flat(cv, 16, 15.4, 4.2, 3.6, F["b"])
        for y in range(12, 20):
            for x in range(11, 22):
                if math.hypot((x + 0.5 - 16) / 3.4, (y + 0.5 - 16) / 2.8) < 1:
                    cv.p[y][x] = None
        bite(cv, state, [(27, 24, 7), (29, 13, 7), (18, 28, 7), (22, 5, 7), (6, 26, 8), (13, 3, 6.5), (4, 9, 6), (24, 18, 5), (12, 23, 5)])
    else:                                                               # a cherry pie, latticed
        flat(cv, 16, 17, 13, 12, F["b"]), flat(cv, 16, 15.6, 13, 11.8, F["a"]), flat(cv, 16, 15.4, 10.6, 9.4, F["d"]), flat(cv, 15.6, 15, 9.8, 8.6, F["r"])
        for k in (-6, 0, 6):
            for i in range(-11, 12):
                for a, b in ((i, k), (k, i)):
                    x, y = 16 + (a - b) * 0.72, 15.4 + (a + b) * 0.66
                    if math.hypot((x - 16) / 10.8, (y - 15.4) / 9.6) < 1:
                        cv.rect(int(x), int(y), int(x) + 1, int(y) + 1, F["c"] if (i + k) % 5 else F["a"])
        for i in range(16):
            a = i / 16.0 * 2 * math.pi
            cv.rect(int(16 + 11.8 * math.cos(a)), int(15.4 + 10.6 * math.sin(a)), int(16 + 11.8 * math.cos(a)) + 1, int(15.4 + 10.6 * math.sin(a)), F["c"])
        bite(cv, state, [(27, 25, 7.5), (29, 14, 7), (22, 29, 8), (4, 25, 9), (5, 9, 8), (18, 23, 6), (16, 2, 7), (26, 6, 6), (10, 18, 5)])
    cv.outline(F["o"])
    return cv


# ---- the ground --------------------------------------------------------------------------------------------------------------------------------
def tile(name):
    cv = Canvas(8, 8)
    if name.startswith("lawn"):
        k = int(name[4:])
        cv.rect(0, 0, 7, 7, G["g1"])
        if k in (1, 2, 5):                                              # tufts
            for x, y in ({1: ((2, 4), (6, 1)), 2: ((5, 5),), 5: ((1, 1), (4, 6))}[k]):
                cv.set(x, y, G["g2"]), cv.set(x, y - 1, G["g2"]), cv.set(x + 1, y, G["g0"]) if x < 7 else None
        elif k == 3:
            cv.set(3, 3, G["g0"]), cv.set(4, 4, G["g0"]), cv.set(5, 3, G["g0"])
        elif k == 4:                                                    # a daisy
            for x, y in ((3, 2), (2, 3), (4, 3), (3, 4)):
                cv.set(x, y, G["wh"])
            cv.set(3, 3, G["y0"]), cv.set(4, 5, G["g3"])
        elif k == 6:
            cv.rect(2, 2, 3, 3, G["y0"]), cv.set(3, 3, G["y1"]), cv.set(4, 5, G["g3"])
        elif k == 7:
            cv.set(1, 5, G["g2"]), cv.set(5, 2, G["g2"]), cv.set(6, 6, G["g2"])
        return cv
    if name.startswith("water"):
        k = int(name[5:])
        cv.rect(0, 0, 7, 7, G["w1"])
        if k == 1:
            cv.rect(1, 3, 4, 3, G["w0"])
        elif k == 2:
            cv.rect(4, 5, 6, 5, G["w0"]), cv.set(2, 1, G["w0"])
        return cv
    # the tall grass: blades, dark between them
    n = {"tall0": 0, "tall1": 1, "tall2": 2, "tall3": 3}.get(name, 0)

    def blades(ox, oy):
        for y in range(8):
            for x in range(8):
                gx, gy = x + ox, y + oy
                h = (gx * 5 + (gx // 2) * 3) % 16
                d = (gy + h) % 16
                cv.set(x, y, G["g0"] if d == 0 else G["g1"] if d < 4 and gx % 2 == 0 else G["g2"] if d < 9 else G["g3"])
    if name.startswith("tall"):
        blades(n % 2 * 8, n // 2 * 8)
        return cv
    side = name[5:7].rstrip("01")
    v = int(name[-1]) if name[-1] in "01" else 0
    blades(v * 8, v * 8)
    lawn = G["g1"]
    if side == "n":                                                     # over the lawn: it hangs into it
        for x in range(8):
            h = (5, 6, 4, 7, 5, 6, 7, 4)[(x + v * 3) % 8]
            cv.rect(x, h, x, 7, lawn), cv.set(x, h - 1, G["g3"])
    elif side == "s":
        for x in range(8):
            h = (3, 1, 4, 2, 0, 3, 1, 2)[(x + v * 3) % 8]
            cv.rect(x, 0, x, h, lawn), cv.set(x, h, G["g0"] if h else lawn)
    elif side == "w":
        for y in range(8):
            h = (5, 6, 6, 5, 4, 5, 6, 5)[(y + v * 3) % 8]
            cv.rect(h, y, 7, y, lawn), cv.set(h - 1, y, G["g3"])
    elif side == "e":
        for y in range(8):
            h = (2, 1, 1, 2, 3, 2, 1, 2)[(y + v * 3) % 8]
            cv.rect(0, y, h, y, lawn), cv.set(h, y, G["g2"])
    elif side == "nw":
        cv.rect(5, 5, 7, 7, lawn), cv.set(5, 5, G["g3"])
    elif side == "ne":
        cv.rect(0, 5, 2, 7, lawn), cv.set(2, 5, G["g3"])
    elif side == "sw":
        cv.rect(5, 0, 7, 2, lawn)
    else:
        cv.rect(0, 0, 2, 2, lawn)
    return cv


def sprite_frame(name, i):
    fn = {"m_run": m_run, "m_draw": m_draw, "m_twirl": m_twirl, "m_sad": m_sad, "m_happy": m_happy, "ant": ant, "flat": ant_flat, "bang": bang, "cross": cross, "ping": ping,
          "swim": ant_swim, "berry": berry, "basket": basket, "times": times, "hand": hand, "arrow": arrow, "leaf": leaf, "nest": nest, "robin": robin,
          "can": can, "shoe": shoe, "dark": dark}.get(name)
    return fn(i) if fn else small(name, i)


def build_sheet():
    im = Image.new("RGB", (SHEET_W, 144), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            fr = sprite_frame(name, i)
            assert fr.w == w and fr.h == h, (name, fr.w, fr.h)
            im.paste(fr.image(), (x + i * w, y))
    return im


def build_food():
    im = Image.new("RGB", (32 * FOOD_STATES, 32 * len(FOODS)), hs.MAGENTA)
    for i, k in enumerate(FOODS):
        for s in range(FOOD_STATES):
            im.paste(food(k, s).image(), (s * 32, i * 32))
    return im


def build_tiles():
    im = Image.new("RGB", (len(TILES) * 8, 8), hs.MAGENTA)
    for i, n in enumerate(TILES):
        im.paste(tile(n).image(), (i * 8, 0))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), "food.png": build_food(), "tiles/ground.png": build_tiles()}
    for f, im in files.items():
        im.save(os.path.join(out, f))
        if preview:
            os.makedirs(os.path.join(ROOT, "build", "preview"), exist_ok=True)
            im.resize((im.width * 5, im.height * 5), Image.NEAREST).save(os.path.join(ROOT, "build", "preview", os.path.basename(f)))
    return sorted(files)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(GAME, "art"))
    ap.add_argument("--preview", action="store_true", help="also write 5x previews in build/preview")
    a = ap.parse_args(argv)
    for f in write_all(a.out, a.preview):
        print("wrote %s/%s" % (a.out, f))


if __name__ == "__main__":
    main()
