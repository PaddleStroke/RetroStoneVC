#!/usr/bin/env python3
"""Magpie Heist: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and tile is drawn here with
games/common/tools/house_style.py. The layouts (SPRITES, TILES) are shared with build_assets.py.

Writes, in the art folder (default games/magpieheist/art):
  sprites.png          the magpie, the watchmen, the loot, the signs
  tiles/room.png       the rooms' 16x16 tiles in the first wing's colours (build_assets.py turns the colours into the
                       places of a palette: every wing of the museum has its own, WINGS)
  tiles/night.png      the night sky round the museum, 64x64
  tiles/city.png       the roofs of the town under it, 128x56

    python3 games/magpieheist/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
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
SHEET_W, SHEET_H = 256, 200
# name, x, y, w, h, frames, palette group (hero: OBJ 0; guard: OBJ 1, the curator OBJ 4; props: OBJ 2)
SPRITES = [
    ("m_side", 0, 0, 24, 24, 4, "hero"),        # to the right: stands, looks round, hops, lands
    ("m_up", 96, 0, 24, 24, 2, "hero"),
    ("m_down", 144, 0, 24, 24, 2, "hero"),
    ("m_caught", 192, 0, 24, 24, 1, "hero"),
    ("m_head", 216, 0, 24, 24, 1, "hero"),      # (the title: only the head round a corner)
    ("m_happy", 0, 24, 24, 24, 2, "hero"),
    ("m_fly", 48, 24, 32, 24, 2, "hero"),       # to the right: the wings up, down
    ("m_flyup", 112, 24, 32, 24, 2, "hero"),
    ("m_flydown", 176, 24, 32, 24, 2, "hero"),
    ("g_side", 0, 48, 24, 24, 3, "guard"),      # stands, two steps
    ("g_up", 72, 48, 24, 24, 2, "guard"),
    ("g_down", 120, 48, 24, 24, 2, "guard"),
    ("g_shock", 168, 48, 24, 24, 1, "guard"),
    ("g_net", 192, 48, 24, 24, 2, "guard"),     # the net over his head, swung
    ("net", 0, 72, 24, 24, 2, "guard"),
    ("torch", 48, 72, 8, 8, 3, "guard"),        # to the side, up, down
    ("lantern", 72, 72, 8, 16, 1, "guard"),
    ("cam", 80, 72, 16, 16, 5, "props"),        # a camera's head: east, south-east, south, north, north-east
    ("jewel", 0, 96, 16, 16, 6, "props"),       # one kind a wing
    ("coin", 96, 96, 16, 16, 4, "props"),
    ("moon", 192, 96, 16, 16, 2, "props"),      # ... low and red
    ("arrow", 224, 96, 16, 16, 1, "props"),
    ("wing", 240, 96, 16, 16, 1, "props"),      # the flap's sign, on the touch button too (house_touch.h)
    ("hand", 0, 112, 16, 16, 2, "props"),
    ("eye", 32, 112, 16, 16, 2, "props"),       # never seen; seen
    ("plus", 64, 112, 8, 8, 1, "props"),
    ("pip", 72, 112, 8, 8, 3, "props"),         # the moon's way: to go, gone; the light's meter
    ("say", 96, 112, 8, 16, 2, "props"),        # ? !
    ("puff", 112, 112, 8, 8, 3, "props"),
    ("ring", 136, 112, 8, 8, 2, "props"),       # a noise spreads; dies
    ("mark", 152, 112, 8, 8, 1, "props"),       # where a lamp that is out will shine
    ("vase", 96, 136, 24, 32, 1, "props"),      # the title's scene
    ("stand", 120, 136, 16, 16, 1, "props"),
    ("plank", 136, 136, 32, 8, 1, "props"),
    ("shade", 216, 136, 16, 8, 1, "props"),      # under whoever is in the air
]
# the rooms' tiles, 16x16 each, in this order: name, palette class (room: BG 1; case: BG 2; win: BG 3)
TILES = [("floor%d%s" % (f, v), "room") for f in range(6) for v in "ab"] + \
        [("face%d%s" % (f, v), "room") for f in range(6) for v in "abc"] + \
        [("top%d" % k, "room") for k in range(16)] + \
        [(n, "room") for n in ("fside", "ftop", "creak", "creaked")] + \
        [(n, "case") for n in ("casea", "caseb", "casec", "cased", "vent", "post")] + \
        [(n, "win") for n in ("shut", "open", "grille", "sill")]

# ---- colours ----------------------------------------------------------------------------------------------------------------
OUT = (18, 14, 40)
BODY = [(112, 122, 190), (62, 68, 132), (42, 44, 98), (28, 26, 66)]
WHITE, SNOW = (255, 255, 255), (196, 208, 236)
TEAL = [(140, 246, 232), (44, 188, 214), (30, 110, 178)]
GOLD = [(255, 224, 110), (226, 146, 44)]
GOUT = (30, 18, 40)
COAT = [(126, 160, 232), (74, 106, 192), (50, 72, 148), (36, 46, 100)]
FUR = [(252, 218, 172), (226, 176, 122), (186, 128, 88), (128, 80, 66)]
JOWL, BADGE, NOSE, TORCH = (255, 244, 226), (255, 214, 80), (240, 130, 130), (150, 158, 180)
# the props' fifteen
P = dict(o=(22, 18, 40), w=(255, 252, 238), y=(255, 236, 130), g=(250, 192, 56), b=(182, 116, 34), r=(240, 76, 82),
         d=(160, 34, 72), l=(110, 220, 130), e=(34, 134, 96), c=(110, 226, 246), n=(44, 128, 214), v=(40, 54, 120),
         s=(188, 196, 222), k=(116, 122, 160), p=(236, 130, 226))

# a wing of the museum: its palette (BG 1): the floor's 4, the tall things' top 3, their face 4, the trim 2, the accent 2
KEYS = ["f0", "f1", "f2", "f3", "t0", "t1", "t2", "w0", "w1", "w2", "w3", "k0", "k1", "m0", "m1"]
WINGS = [
    # the entrance hall: blue marble, pillars of pale stone
    [(112, 124, 170), (98, 110, 156), (86, 96, 142), (64, 72, 114), (232, 226, 222), (196, 188, 198), (92, 84, 120),
     (226, 218, 214), (194, 184, 192), (152, 142, 164), (98, 90, 126), (244, 200, 104), (170, 112, 62), (232, 96, 96), (140, 50, 84)],
    # the picture gallery: a wine-dark parquet, green silk walls
    [(150, 104, 112), (134, 90, 102), (118, 76, 92), (86, 54, 74), (124, 190, 150), (88, 150, 124), (34, 66, 74),
     (112, 178, 140), (84, 144, 118), (60, 110, 98), (38, 72, 78), (248, 208, 110), (182, 118, 56), (250, 170, 130), (90, 120, 200)],
    # the library: oiled boards, walls of books
    [(138, 116, 92), (122, 100, 82), (106, 84, 74), (76, 58, 60), (196, 130, 84), (154, 94, 66), (74, 42, 50),
     (176, 112, 74), (132, 78, 58), (100, 56, 52), (64, 36, 46), (244, 196, 100), (84, 150, 130), (222, 90, 84), (96, 126, 206)],
    # the vault: steel plates
    [(98, 140, 150), (84, 124, 138), (72, 108, 124), (50, 80, 100), (206, 222, 230), (150, 172, 190), (54, 70, 98),
     (186, 206, 218), (142, 164, 184), (104, 124, 150), (62, 78, 108), (250, 210, 90), (168, 118, 50), (240, 96, 86), (120, 236, 220)],
    # the planetarium: violet dark with stars
    [(108, 98, 166), (92, 84, 150), (80, 70, 134), (56, 48, 102), (108, 160, 226), (74, 116, 196), (34, 44, 96),
     (92, 138, 214), (66, 100, 180), (48, 72, 144), (32, 42, 92), (252, 226, 140), (190, 132, 90), (246, 150, 200), (140, 236, 240)],
    # the curator's rooms: a red carpet, dark panels
    [(168, 92, 98), (150, 78, 88), (130, 64, 78), (94, 44, 62), (190, 140, 96), (146, 98, 74), (66, 38, 52),
     (166, 116, 84), (126, 82, 68), (94, 58, 58), (58, 34, 48), (252, 210, 110), (186, 124, 54), (120, 196, 170), (60, 80, 150)],
]
K = dict(zip(KEYS, WINGS[0]))
TOUT = (30, 24, 54)
GLASS = [(226, 246, 252), (150, 200, 226), (92, 136, 180)]
WOOD = [(222, 160, 98), (170, 106, 70), (108, 62, 56)]
SKY = [(40, 48, 112), (74, 92, 168), (255, 246, 190)]
CLASS = {"room": [K[k] for k in KEYS],
         "case": [K[k] for k in KEYS[:4]] + GLASS + WOOD + [(20, 14, 36), TOUT, (250, 200, 80), (238, 98, 100), (110, 210, 160)],
         "win": [K[k] for k in KEYS[:4]] + SKY + [(236, 236, 246), (176, 178, 206), (112, 112, 152), TOUT, (246, 208, 110), (176, 112, 58), (122, 74, 58), (200, 216, 250)]}
# the night sky round the museum, per wing: base, a lighter cloud, a star
NIGHT = [[(26, 28, 66), (32, 36, 80), (92, 104, 170)], [(34, 24, 58), (42, 30, 70), (120, 92, 150)], [(24, 34, 58), (30, 42, 70), (90, 124, 150)],
         [(16, 36, 62), (20, 46, 74), (76, 130, 160)], [(26, 18, 62), (34, 24, 78), (130, 110, 200)], [(40, 20, 50), (50, 26, 60), (150, 96, 130)]]


# ---- the magpie --------------------------------------------------------------------------------------------------------------
def m_head(cv, x, y, look=1, shut=False):
    """the head from the side: a round dark head, a big eye, a gold beak"""
    hs.ellipse(cv, x, y, 5.0, 4.7, BODY)
    ix, iy = int(x), int(y)
    for i, n in ((-1, 5), (0, 6), (1, 4)):                              # the beak
        cv.rect(ix + 4, iy + 1 + i, ix + n + 1, iy + 1 + i, GOLD[0 if i < 1 else 1])
    if shut:
        cv.rect(ix, iy, ix + 2, iy, WHITE)
    else:
        cv.rect(ix, iy - 2, ix + 2, iy + 1, WHITE)
        cv.rect(ix + (1 if look > 0 else 0), iy - 1, ix + (2 if look > 0 else 1), iy, OUT)


def m_legs(cv, xs, y0, y1):
    for x in xs:
        cv.rect(x, y0, x, y1, GOLD[1])
        cv.set(x + 1, y1, GOLD[1])


def m_side(f):
    cv = Canvas(24, 24)
    dy = (0, 0, -3, 1)[f]
    hop = f == 2
    m_legs(cv, (10, 14) if not hop else (8, 12), 18 + dy, 22 if not hop else 21)
    tail = {0: (1.6, 9.5), 1: (1.4, 11), 2: (1.2, 17), 3: (2.4, 7)}[f]
    hs.capsule(cv, 8, 15 + dy, tail[0], tail[1], 1.8, TEAL + [TEAL[2]], flat=TEAL[2])
    hs.capsule(cv, 8, 14.4 + dy, tail[0] + 0.6, tail[1] - 0.5, 0.9, TEAL + [TEAL[2]], flat=TEAL[1])
    hs.ellipse(cv, 11.6, 15.2 + dy, 6.0, 4.6 if f < 3 else 4.2, BODY)
    hs.ellipse(cv, 13.6, 16.8 + dy, 4.2, 3.0, BODY, flat=WHITE)
    cv.rect(11, 19 + dy, 15, 19 + dy, SNOW)
    hs.ellipse(cv, 9.2, 14.2 + dy, 4.2, 2.5, BODY, flat=TEAL[1])
    cv.rect(6, 15 + dy, 10, 16 + dy, TEAL[2])
    hs.ellipse(cv, 11.8, 12.6 + dy, 2.2, 1.4, BODY, flat=WHITE)
    m_head(cv, 16.4, 8.2 + dy, -1 if f == 1 else 1)
    cv.rect(13, 12 + dy, 19, 13 + dy, GOLD[0]), cv.rect(13, 13 + dy, 18, 13 + dy, GOLD[1])
    cv.rect(11, 12 + dy, 12, 13 + dy + (1 if hop else 0), GOLD[0])
    cv.outline(OUT)
    return cv


def m_vert(f, up):
    cv = Canvas(24, 24)
    dy = -2 if f else 0
    if up:
        m_legs(cv, (9, 14), 18 + dy, 22 if not f else 20)
        hs.ellipse(cv, 12, 13.6 + dy, 6.0, 5.4, BODY)
        for s in (-1, 1):
            hs.capsule(cv, 12 + s * 4.6, 11 + dy, 12 + s * (3.6 if not f else 6), 17 + dy, 1.9, BODY, flat=TEAL[1])
            hs.ellipse(cv, 12 + s * 4, 10.6 + dy, 1.8, 1.5, BODY, flat=WHITE)
        hs.capsule(cv, 12, 15 + dy, 12, 20.6 + dy, 1.8, BODY, flat=TEAL[2])
        cv.rect(11, 15 + dy, 12, 20 + dy, TEAL[1])
        hs.ellipse(cv, 12, 6.6 + dy, 5.0, 4.6, BODY)
        cv.rect(8, 10 + dy, 15, 11 + dy, GOLD[0]), cv.rect(9, 11 + dy, 14, 11 + dy, GOLD[1])
    else:
        hs.capsule(cv, 12, 8 + dy, 12, 3 + dy, 1.6, BODY, flat=TEAL[2])
        m_legs(cv, (9, 14), 18 + dy, 22 if not f else 20)
        hs.ellipse(cv, 12, 15 + dy, 6.2, 4.8, BODY)
        hs.ellipse(cv, 12, 16.6 + dy, 3.8, 3.4, BODY, flat=WHITE)
        for s in (-1, 1):
            hs.capsule(cv, 12 + s * 5.0, 13 + dy, 12 + s * (4.6 if not f else 7), 17 + dy, 1.7, BODY, flat=TEAL[1])
        hs.ellipse(cv, 12, 8.4 + dy, 5.4, 4.8, BODY)
        for s in (-1, 1):
            x = 12 + s * 3 - (1 if s > 0 else 0)
            cv.rect(x - 1, 7 + dy, x + 1, 9 + dy, WHITE), cv.rect(x - (1 if s > 0 else 0), 8 + dy, x + (0 if s > 0 else 1), 9 + dy, OUT)
        cv.rect(11, 9 + dy, 12, 11 + dy, GOLD[0]), cv.rect(11, 12 + dy, 12, 12 + dy, GOLD[1])
        cv.rect(8, 13 + dy, 10, 13 + dy, GOLD[0]), cv.rect(13, 13 + dy, 15, 13 + dy, GOLD[0])
    cv.outline(OUT)
    return cv


def m_wing(cv, x, y, tx, ty, n=4):
    """a spread wing from the shoulder x, y to its tip: teal, white fingers, a dark edge"""
    for i in range(n):
        k = i / (n - 1.0)
        hs.capsule(cv, x, y, tx + (x - tx) * k * 0.75, ty + (y - ty) * k * 0.4, 1.7, BODY, flat=TEAL[2 if i == n - 1 else 1])
    for i in range(n - 1):
        k = i / (n - 1.0)
        px, py = tx + (x - tx) * k * 0.75, ty + (y - ty) * k * 0.4
        hs.capsule(cv, px, py, px + (x - px) * 0.3, py + (y - py) * 0.3, 1.0, BODY, flat=WHITE)


def m_fly(f):
    cv = Canvas(32, 24)
    hs.capsule(cv, 11, 13, 2.2, 15 - f * 3, 1.8, BODY, flat=TEAL[2])
    hs.capsule(cv, 11, 12.6, 3, 14.4 - f * 3, 0.9, BODY, flat=TEAL[1])
    if f == 0:
        m_wing(cv, 17, 11, 12, 2.4)
    hs.capsule(cv, 12, 13.4, 19, 12.4, 4.0, BODY)
    hs.capsule(cv, 14, 15.2, 19, 14.6, 2.2, BODY, flat=WHITE)
    m_head(cv, 23, 9.4)
    cv.rect(18, 11, 20, 15, GOLD[0]), cv.rect(18, 14, 19, 16, GOLD[1]), cv.rect(15, 10 + f, 17, 11 + f, GOLD[0])
    if f:
        m_wing(cv, 15, 12, 9, 21.4)
    cv.outline(OUT)
    return cv


def m_flyvert(f, up):
    cv = Canvas(32, 24)
    ty = 4 if f == 0 else 17
    hs.capsule(cv, 16, 14 if up else 9, 16, 21 if up else 2.4, 1.8, BODY, flat=TEAL[2])
    for s in (-1, 1):
        for i in range(4):
            k = i / 3.0
            px, py = 16 + s * (13 - 7 * k), ty + (13 - ty) * k * 0.5
            hs.capsule(cv, 16 + s * 3, 12, px, py, 1.7, BODY, flat=TEAL[1 if i < 3 else 2])
            if i < 3:
                hs.capsule(cv, px, py, px - s * 2.6, py + (12 - py) * 0.25, 1.0, BODY, flat=WHITE)
    hs.ellipse(cv, 16, 13, 4.4, 5.0, BODY)
    if up:
        hs.ellipse(cv, 16, 6.6, 4.7, 4.4, BODY)
        cv.rect(15, 1, 16, 2, GOLD[0])
        cv.rect(12, 10, 19, 11, GOLD[0]), cv.rect(13, 11, 18, 11, GOLD[1])
    else:
        hs.ellipse(cv, 16, 12, 3.0, 3.0, BODY, flat=WHITE)
        hs.ellipse(cv, 16, 16.4, 5.0, 4.6, BODY)
        for s in (-1, 1):
            x = 16 + s * 3 - (1 if s > 0 else 0)
            cv.rect(x - 1, 15, x + 1, 17, WHITE), cv.rect(x, 16, x, 17, OUT)
        cv.rect(15, 17, 16, 20, GOLD[0]), cv.rect(15, 20, 16, 20, GOLD[1])
    cv.outline(OUT)
    return cv


def m_caught(_f):
    """on its back under the net, stars in its eyes"""
    cv = Canvas(24, 24)
    hs.capsule(cv, 6, 18, 1.6, 21, 1.6, BODY, flat=TEAL[2])
    hs.ellipse(cv, 11, 17, 6.2, 4.6, BODY)
    hs.ellipse(cv, 11.6, 15.6, 4.2, 3.0, BODY, flat=WHITE)
    for x in (9, 13):
        cv.rect(x, 9, x, 13, GOLD[1]), cv.set(x + 1, 9, GOLD[1])
    hs.ellipse(cv, 17.6, 16.6, 4.6, 4.3, BODY)
    for dx, dy in ((-1, -1), (0, 0), (1, 1), (1, -1), (-1, 1)):
        cv.set(18 + dx, 15 + dy, WHITE)
    cv.rect(21, 17, 23, 18, GOLD[0])
    cv.outline(OUT)
    return cv


def m_peek(_f):
    cv = Canvas(24, 24)
    m_head(cv, 11, 11)
    cv.rect(7, 15, 14, 16, GOLD[0])
    cv.outline(OUT)
    return cv


def m_happy(f):
    cv = Canvas(24, 24)
    dy = -2 if f else 1
    m_legs(cv, (9, 14), 18 + dy, 21 + dy)
    for s in (-1, 1):
        m_wing(cv, 12 + s * 4, 13 + dy, 12 + s * 10, (4 if f else 9) + dy + 1, 3)
    hs.ellipse(cv, 12, 15 + dy, 5.6, 4.8, BODY)
    hs.ellipse(cv, 12, 16.4 + dy, 3.6, 3.4, BODY, flat=WHITE)
    hs.ellipse(cv, 12, 8.4 + dy, 5.2, 4.7, BODY)
    for x in (9, 14):
        cv.set(x, 7 + dy, WHITE), cv.set(x - 1, 8 + dy, WHITE), cv.set(x + 1, 8 + dy, WHITE)
    cv.rect(11, 9 + dy, 12, 10 + dy, GOLD[0]), cv.rect(11, 11 + dy, 12, 11 + dy, GOLD[1])
    cv.rect(8, 13 + dy, 15, 13 + dy, GOLD[0])
    cv.outline(OUT)
    return cv


# ---- the watchmen: bulldogs in blue ----------------------------------------------------------------------------------------------
def cap(cv, x, y, w=5):
    """a peaked cap on a head whose top is at y"""
    hs.ellipse(cv, x, y + 1.4, w + 0.4, 2.9, COAT)
    cv.rect(int(x - w), int(y + 2), int(x + w - 1), int(y + 3), COAT[3])


def g_side(f, arms="torch"):
    cv = Canvas(24, 24)
    a, b = {0: (0, 0), 1: (3, -3), 2: (-2, 2)}[f]
    for x, d, c in ((13, b, COAT[3]), (9, a, COAT[2])):                 # the legs
        hs.capsule(cv, x + 0.5, 17, x + 0.5 + d, 20.6, 1.5, COAT, flat=c)
        cv.rect(x + d - 1, 21, x + d + 2, 22, GOUT)
    dy = 1 if f else 0
    hs.capsule(cv, 10.6, 12.4 - dy, 11.2, 16 - dy, 4.8, COAT)
    cv.rect(7, 18 - dy, 15, 18 - dy, GOUT), cv.set(12, 18 - dy, BADGE)
    hs.ellipse(cv, 12.6, 8.4 - dy, 5.6, 4.8, FUR)                       # the head: jowls first
    hs.ellipse(cv, 16.0, 10.4 - dy, 3.6, 2.8, FUR, flat=JOWL)
    cv.rect(17, 7 - dy, 19, 8 - dy, GOUT)                               # nose
    cv.rect(14, 6 - dy, 15, 7 - dy, GOUT), cv.set(14, 6 - dy, WHITE)
    cv.rect(15, 12 - dy, 18, 12 - dy, FUR[3])
    hs.capsule(cv, 9, 6.6 - dy, 8, 9.6 - dy, 1.5, FUR, flat=FUR[2])     # the ear
    cap(cv, 12, 1 - dy)
    cv.rect(15, 4 - dy, 19, 4 - dy, COAT[3]), cv.rect(13, 2 - dy, 14, 3 - dy, BADGE)
    if arms == "torch":
        hs.capsule(cv, 11, 13.6 - dy, 16.4, 14.6 - dy, 1.5, COAT, flat=COAT[1])
        cv.rect(17, 13 - dy, 18, 15 - dy, FUR[1])
    elif arms == "up":
        hs.capsule(cv, 10.6, 12.4 - dy, 5.4, 6.6 - dy, 1.5, COAT, flat=COAT[1])
        cv.rect(4, 4 - dy, 5, 6 - dy, FUR[1])
    else:
        hs.capsule(cv, 11, 13 - dy, 18, 13 - dy, 1.5, COAT, flat=COAT[1])
        cv.rect(19, 12 - dy, 20, 14 - dy, FUR[1])
    cv.outline(GOUT)
    return cv


def g_vert(f, up, shock=False):
    cv = Canvas(24, 24)
    s = 1 if f else -1
    for k in (-1, 1):
        x, lift = 12 + k * 3, 1 if k == s and not shock else 0
        cv.rect(x - 1, 17, x + 1, 20 - lift, COAT[2 if k < 0 else 3]), cv.rect(x - 2, 21 - lift, x + 1, 22 - lift, GOUT)
    hs.ellipse(cv, 12, 14.2, 6.2, 5.0, COAT)
    cv.rect(7, 17, 16, 17, GOUT)
    if up:
        hs.ellipse(cv, 12, 8.0, 5.8, 4.8, FUR)
        for k in (-1, 1):
            hs.capsule(cv, 12 + k * 5, 7, 12 + k * 5.6, 9.4, 1.4, FUR, flat=FUR[2])
        cap(cv, 12, 2, 5)
        hs.capsule(cv, 17, 13, 17.4, 11, 1.4, COAT, flat=COAT[1])
        cv.rect(16, 9, 18, 10, FUR[1])
    else:
        cv.set(12, 17, BADGE)
        for y in (13, 15):
            cv.set(12, y, BADGE)
        hs.ellipse(cv, 12, 8.2, 6.0, 5.0, FUR)
        for k in (-1, 1):
            hs.capsule(cv, 12 + k * 5, 6.6, 12 + k * 5.8, 9.4, 1.4, FUR, flat=FUR[2])
            hs.ellipse(cv, 12 + k * 2.2, 10.6, 2.8, 2.5, FUR, flat=JOWL)
            x = 12 + k * 3 - (1 if k > 0 else 0)
            if shock:
                cv.rect(x - 1, 5, x + 1, 7, WHITE), cv.set(x, 6, GOUT)
            else:
                cv.rect(x, 6, x, 7, GOUT)
        cv.rect(11, 8, 12, 9, GOUT)
        if shock:
            cv.rect(10, 11, 13, 13, GOUT), cv.rect(11, 12, 12, 13, NOSE)
        else:
            cv.rect(10, 12, 13, 12, FUR[3])
        cap(cv, 12, 0 if shock else 1, 5)
        cv.rect(8, (3 if shock else 5) - 1, 15, (3 if shock else 5) - 1, COAT[3]), cv.rect(11, 1 if shock else 2, 12, 2 if shock else 3, BADGE)
        if shock:
            for k in (-1, 1):
                hs.capsule(cv, 12 + k * 5, 13, 12 + k * 9, 8, 1.4, COAT, flat=COAT[1])
                cv.rect(12 + k * 9 - 1, 5, 12 + k * 9, 7, FUR[1])
        else:
            hs.capsule(cv, 7, 13, 7, 16, 1.4, COAT, flat=COAT[1])
            cv.rect(6, 16, 8, 17, FUR[1])
    cv.outline(GOUT)
    return cv


def net(f):
    """a butterfly net: held up, and down on the floor"""
    cv = Canvas(24, 24)
    if f == 0:
        hs.capsule(cv, 15, 22, 9, 10, 1.0, FUR, flat=FUR[2])
        cx, cy, rx, ry = 7.5, 6.5, 6.0, 5.0
    else:
        hs.capsule(cv, 1, 8, 8, 12, 1.0, FUR, flat=FUR[2])
        cx, cy, rx, ry = 14.5, 13.0, 8.0, 7.6
    for y in range(24):
        for x in range(24):
            d = math.hypot((x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry)
            if d <= 1:
                if d > 0.80:
                    cv.set(x, y, BADGE)
                elif (x + y) % 4 == 0 or (x - y) % 4 == 0:
                    cv.set(x, y, JOWL)
    if f == 0:
        cv.outline(GOUT)
    return cv


def torch(f):
    cv = Canvas(8, 8)
    if f == 0:
        cv.rect(0, 3, 3, 4, TORCH), cv.rect(4, 2, 5, 5, TORCH), cv.rect(6, 2, 6, 5, WHITE)
    elif f == 1:
        cv.rect(3, 4, 4, 7, TORCH), cv.rect(2, 2, 5, 3, TORCH), cv.rect(2, 1, 5, 1, WHITE)
    else:
        cv.rect(3, 0, 4, 3, TORCH), cv.rect(2, 4, 5, 5, TORCH), cv.rect(2, 6, 5, 6, WHITE)
    cv.outline(GOUT)
    return cv


def lantern(_f):
    cv = Canvas(8, 16)
    cv.rect(3, 1, 4, 1, TORCH), cv.set(2, 2, TORCH), cv.set(5, 2, TORCH)
    cv.rect(1, 4, 6, 4, TORCH), cv.rect(1, 11, 6, 12, TORCH), cv.rect(2, 5, 5, 10, BADGE), cv.rect(3, 6, 4, 9, WHITE)
    cv.outline(GOUT)
    return cv


# ---- the props -------------------------------------------------------------------------------------------------------------------
def from_rows(rows, w=None, out=None):
    cv = Canvas(w or len(rows[0]), len(rows))
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c not in ". ":
                cv.set(x, y, P[c])
    if out:
        cv.outline(P[out])
    return cv


def cam(f):
    """a camera's head on its post, looking e, se, s, n, ne: a white box, a lens"""
    a = [0, 45, 90, 270, 315][f] * math.pi / 180
    dx, dy = math.cos(a), math.sin(a)
    cv = Canvas(16, 16)
    r4 = [P["w"], P["w"], P["s"], P["k"]]
    hs.capsule(cv, 8 - dx * 3, 8 - dy * 2.4, 8 + dx * 2.4, 8 + dy * 2, 3.2, r4)
    lx, ly = 8 + dx * 5, 8 + dy * 4.2
    if dy > -0.5:
        hs.ellipse(cv, lx, ly, 2.4, 2.4, r4, flat=P["v"])
        cv.rect(int(lx - 0.5), int(ly - 0.5), int(lx + 0.5), int(ly + 0.5), P["c"])
    else:
        hs.capsule(cv, lx - 1, ly, lx + 1, ly, 1.4, r4, flat=P["v"])
    cv.set(int(8 - dx * 4), int(7 - dy * 3), P["r"])
    cv.outline(P["o"])
    return cv


JEWELS = [
    # a ruby ring
    ["................", "......rr........", ".....rwrr.......", ".....rrrd.......", "......dd........", ".....gyyg.......", "....gy..gg......",
     "...gy....gb.....", "...gg....gb.....", "...gg....gb.....", "....gg..gb......", ".....ggbb.......", "................", "................"],
    # a crown
    ["................", "................", "...r...c...r....", "...g...g...g....", "...gg.ggg.gg....", "...ygyggygyg....", "...yggggggbb....",
     "...yrgcgrgbb....", "...ygggggbbb....", "...bbbbbbbbb....", "................", "................", "................", "................"],
    # a chalice
    ["................", "....yyyyyyy.....", "....gwggggb.....", "....gyggrgb.....", "....gygggbb.....", ".....ggggb......", "......gbb.......",
     ".......b........", ".......g........", "......ygb.......", ".....yggbb......", "....bbbbbbb.....", "................", "................"],
    # a cut diamond
    ["................", "................", "....cwwwccc.....", "...cwwcccccn....", "..cccccccccnn...", "...cwccccnnn....", "....cwccnnn.....",
     ".....cwcnn......", "......cnn.......", ".......n........", "................", "................", "................", "................"],
    # a golden star-taker's sun
    [".......y........", ".......y........", "..y...ggg...g...", "...y.gyyyg.g....", "....gywyygg.....", "...gywyyyygb....", ".yygyyyyyygbbb..",
     "...gyyyyygbb....", "....gyyygbb.....", "...g.ggbb.b.....", "..g...bbb..b....", ".......b........", ".......b........", "................"],
    # an egg set with stones
    ["................", ".......y........", "......ppp.......", ".....pwppp......", "....pwppppd.....", "....gggggggg....", "....prpcprpd....",
     "....ggggggbb....", "....ppppppd.....", ".....ppppd......", "......bbb.......", ".....gg.bb......", "................", "................"],
]


def jewel(f):
    cv = from_rows(["................"] + JEWELS[f] + ["................"], 16)
    cv.outline(P["o"])
    return cv


def coin(f):
    cv = Canvas(16, 16)
    rx = [4.6, 3.4, 1.4, 3.4][f]
    hs.ellipse(cv, 8, 8, rx, 4.6, [P["y"], P["g"], P["g"], P["b"]])
    if f == 0:
        cv.rect(7, 6, 8, 9, P["b"]), cv.set(6, 5, P["w"])
    elif f != 2:
        cv.rect(7 if f == 1 else 8, 6, 7 if f == 1 else 8, 9, P["b"])
    cv.outline(P["o"])
    return cv


def moon(f):
    cv = Canvas(16, 16)
    hi, lo = (P["w"], P["y"]) if f == 0 else (P["r"], P["d"])
    for y in range(16):
        for x in range(16):
            if math.hypot(x + 0.5 - 8, y + 0.5 - 8) <= 5.6 and math.hypot(x + 0.5 - 11.2, y + 0.5 - 6) > 4.8:
                cv.set(x, y, hi if x < 7 and y < 10 else lo)
    cv.outline(P["o"])
    return cv


def arrow(_f):
    cv = Canvas(16, 16)
    cv.rect(6, 1, 9, 7, P["g"]), cv.rect(6, 1, 7, 7, P["y"])
    for i in range(6):
        cv.rect(2 + i, 8 + i, 13 - i, 8 + i, P["g"]), cv.set(2 + i, 8 + i, P["y"])
    cv.outline(P["o"])
    return cv


def wing_shape(cv, x, y, k):
    """a bird from the front, its two wings spread, 8 * k px to each side of x"""
    r4 = [P["c"], P["c"], P["n"], P["n"]]
    for s in (-1, 1):
        for i in range(4):                                              # four fingers a wing, the first the highest
            tx, ty = x + s * k * (7.6 - 1.5 * i), y - k * (3.6 - 2.4 * i)
            hs.capsule(cv, x + s * k * 1.4, y + k * 0.4, tx, ty, 1.15 * k, r4, flat=P["c" if i < 3 else "n"])
            if i < 3:
                hs.capsule(cv, tx, ty, tx - s * k * 1.6, ty + k * 1.1, 0.7 * k, r4, flat=P["w"])
    hs.ellipse(cv, x, y + 1.6 * k, 2.1 * k, 2.9 * k, r4, flat=P["v"])
    hs.ellipse(cv, x, y + 2.4 * k, 1.2 * k, 1.8 * k, r4, flat=P["w"])
    hs.ellipse(cv, x, y - 1.4 * k, 1.9 * k, 1.8 * k, r4, flat=P["v"])
    hs.ellipse(cv, x, y - 0.8 * k, 0.55 * k, 0.8 * k, r4, flat=P["r"])


def wing(_f):
    cv = Canvas(16, 16)
    wing_shape(cv, 8, 8, 0.86)
    cv.outline(P["o"])
    return cv


def hand(f):
    cv = Canvas(16, 16)
    y = 1 if f else 0
    hs.capsule(cv, 5.5, 3.5 + y, 5.5, 9 + y, 1.6, [P["w"]] * 4, flat=P["w"])
    hs.capsule(cv, 7, 10.5 + y, 11, 10.5 + y, 3.4, [P["w"]] * 4, flat=P["w"])
    cv.rect(9, 7 + y, 9, 9 + y, P["s"]), cv.rect(12, 8 + y, 12, 10 + y, P["s"])
    hs.capsule(cv, 3, 9 + y, 5, 11 + y, 1.2, [P["w"]] * 4, flat=P["w"])
    cv.rect(6, 14, 12, 15, P["n"])
    cv.outline(P["o"])
    return cv


def eye(f):
    """0: nobody saw it (a shut eye, green), 1: seen (a red one, open)"""
    cv = Canvas(16, 16)
    if f == 0:
        for x in range(2, 14):
            y = 7 + int(round(3.2 * math.sin(math.pi * (x - 1.5) / 12.0)))
            cv.rect(x, y, x, y + 1, P["l"])
        for x, y, dx in ((3, 10, -1), (7, 12, 0), (8, 12, 0), (12, 10, 1)):
            cv.set(x, y, P["l"]), cv.set(x + dx, y + 1, P["e"])
    else:
        hs.ellipse(cv, 8, 8, 6.4, 4.2, [P["w"]] * 4, flat=P["w"])
        hs.ellipse(cv, 8, 8, 2.6, 3.0, [P["r"]] * 4, flat=P["r"])
        cv.rect(7, 7, 8, 9, P["o"])
    cv.outline(P["o"])
    return cv


def say(f):
    rows = [["........", "..yyyy..", ".yy..gg.", ".....gg.", "....gg..", "...gg...", "...gg...", "........", "...gg...", "...bb...", "........"],
            ["........", "...rr...", "..rrrr..", "..rrrr..", "..rrrr..", "...rd...", "...rd...", "........", "...rr...", "...dd...", "........"]][f]
    cv = from_rows(["........"] * 2 + rows + ["........"] * 3, 8)
    cv.outline(P["o"])
    return cv


def small(name, f):
    if name == "plus":
        return from_rows(["........", "...ww...", "...ww...", ".wwwwww.", ".wwwwww.", "...ww...", "...ww...", "........"], out="o")
    if name == "pip":
        c = "ykc"[f]
        return from_rows(["........", "........", "...%s%s..." % (c, c), "..%s..." % (c * 3) + "", "..%s.." % (c * 4), "...%s%s..." % (c, c), "........", "........"][0:3] +
                         ["..%s.." % (c * 4)] * 2 + ["...%s%s..." % (c, c), "........", "........"], out="o")
    if name == "puff":
        cv = Canvas(8, 8)
        r = [3.2, 2.4, 1.3][f]
        hs.ellipse(cv, 4, 4, r, r, [P["w"], P["w"], P["s"], P["k"]])
        return cv
    if name == "ring":
        return from_rows([["........", "........", "...ww...", "..wccw..", "..wccw..", "...ww...", "........", "........"],
                          ["........", "........", "........", "...cc...", "...nn...", "........", "........", "........"]][f])
    return from_rows(["ggg.....", "g.......", "g.......", "........", "........", "........", "........", "........"])     # mark


def shade(_f):
    cv = Canvas(16, 8)
    hs.ellipse(cv, 8, 4, 6.0, 2.8, [P["o"]] * 4, flat=P["o"])
    return cv


def vase(_f):
    cv = Canvas(24, 32)
    r4 = [P["w"], P["c"], P["n"], P["v"]]
    hs.capsule(cv, 12, 5, 12, 9, 3.6, r4)
    hs.ellipse(cv, 12, 17, 9.6, 9.4, r4)
    cv.rect(7, 26, 16, 29, P["n"]), cv.rect(7, 28, 16, 29, P["v"])
    cv.rect(7, 2, 16, 3, P["c"]), cv.rect(8, 9, 15, 9, P["g"])
    for x in range(4, 21):
        cv.set(x, 14 + (x // 2) % 2, P["w"]), cv.set(x, 20 + (x // 2 + 1) % 2, P["w"])
    for x in (7, 12, 17):
        cv.set(x, 17, P["y"]), cv.set(x - 1, 17, P["g"]), cv.set(x + 1, 17, P["g"])
    cv.outline(P["o"])
    return cv


def stand(_f):
    cv = Canvas(16, 16)
    cv.rect(1, 1, 14, 3, P["r"]), cv.rect(1, 3, 14, 4, P["d"]), cv.rect(3, 5, 12, 12, P["s"]), cv.rect(9, 5, 12, 12, P["k"]), cv.rect(1, 13, 14, 14, P["k"]), cv.rect(1, 13, 8, 13, P["s"])
    cv.outline(P["o"])
    return cv


def plank(_f):
    cv = Canvas(32, 8)
    cv.rect(0, 0, 31, 1, P["g"]), cv.rect(0, 2, 31, 4, P["b"]), cv.rect(0, 5, 31, 5, P["d"]), cv.rect(0, 6, 31, 6, P["o"])
    for x in (7, 23):
        cv.set(x, 3, P["d"]), cv.set(x + 1, 3, P["d"])
    return cv


def sprite_frame(name, f):
    fn = {"m_side": m_side, "m_up": lambda i: m_vert(i, True), "m_down": lambda i: m_vert(i, False), "m_caught": m_caught, "m_head": m_peek,
          "m_happy": m_happy, "m_fly": m_fly, "m_flyup": lambda i: m_flyvert(i, True), "m_flydown": lambda i: m_flyvert(i, False),
          "g_side": g_side, "g_up": lambda i: g_vert(i, True), "g_down": lambda i: g_vert(i, False), "g_shock": lambda i: g_vert(0, False, True),
          "g_net": lambda i: g_side(0, "down" if i else "up"), "net": net, "torch": torch, "lantern": lantern, "cam": cam, "jewel": jewel,
          "coin": coin, "moon": moon, "arrow": arrow, "wing": wing, "hand": hand, "eye": eye, "say": say,
          "shade": shade, "vase": vase, "stand": stand, "plank": plank}.get(name)
    return fn(f) if fn else small(name, f)


# ---- the rooms' tiles ----------------------------------------------------------------------------------------------------------------
def floor_tile(cv, w, v):
    a, b, c, d = (K[k] for k in KEYS[:4])
    odd = v == "b"
    cv.rect(0, 0, 15, 15, b)
    if w == 0:                                                          # marble slabs, light and dark
        cv.rect(0, 0, 15, 15, c if odd else b)
        cv.rect(0, 0, 15, 0, b if odd else a), cv.rect(0, 0, 0, 15, b if odd else a)
        for i in range(5):
            cv.set(4 + i, 11 - i, b if odd else a)
        cv.rect(0, 15, 15, 15, d if odd else c)
    elif w == 1:                                                        # a parquet of little squares, turned
        for y in range(16):
            for x in range(16):
                k = x if odd else y
                cv.set(x, y, c if k % 4 == 3 else a if k % 4 == 0 and (x + y) % 16 < 9 else b)
    elif w == 2:                                                        # long boards
        for y in range(16):
            cv.rect(0, y, 15, y, d if y % 8 == 7 else a if y % 8 == 0 else b if (y // 8 + odd) % 2 else c)
        x = 4 if odd else 11
        cv.rect(x, 0 if odd else 8, x, 6 if odd else 14, d)
    elif w == 3:                                                        # riveted plates
        cv.rect(0, 0, 15, 0, a), cv.rect(0, 0, 0, 15, a), cv.rect(15, 0, 15, 15, d), cv.rect(0, 15, 15, 15, d)
        for x, y in ((2, 2), (12, 2), (2, 12), (12, 12)):
            cv.set(x, y, a), cv.set(x + 1, y + 1, d)
        if odd:
            for i in range(5, 11, 2):
                cv.rect(i, 5, i, 10, c)
    elif w == 4:                                                        # night-blue slabs with a star now and then
        cv.rect(0, 0, 15, 15, c)
        cv.rect(0, 15, 15, 15, d), cv.rect(15, 0, 15, 15, d)
        if odd:
            for i in range(-3, 4):
                cv.set(7 + i, 7, a if abs(i) < 3 else b), cv.set(7, 7 + i, a if abs(i) < 3 else b)
        else:
            cv.set(4, 10, b), cv.set(11, 4, b)
    else:                                                               # a carpet: diamonds
        for y in range(16):
            for x in range(16):
                q = abs(x - 7.5) + abs(y - 7.5)
                cv.set(x, y, a if 6 < q < 7.6 else c if q < 3 else b if q < 8 else c)


def face_tile(cv, w, v):
    """a tall thing seen from the front: its foot on the floor, 16 px of it"""
    a, b, c, d, k0, k1, m0, m1 = (K[k] for k in KEYS[7:])
    f3 = K["f3"]
    cv.rect(0, 0, 15, 13, b)
    cv.rect(0, 14, 15, 15, f3)
    if w == 0:                                                          # fluted stone
        for x in range(16):
            cv.rect(x, 0, x, 11, [a, b, b, c][x % 4])
        cv.rect(0, 0, 15, 1, k0), cv.rect(0, 2, 15, 2, k1)
        cv.rect(0, 11, 15, 12, a), cv.rect(0, 13, 15, 13, c)
    elif w == 1:                                                        # silk, with pictures in gold frames
        for y in range(3, 11):
            for x in range(16):
                cv.set(x, y, c if (x + y) % 8 == 0 or (x - y) % 8 == 0 else b)
        cv.rect(0, 0, 15, 0, a), cv.rect(0, 11, 15, 12, k1), cv.rect(0, 13, 15, 13, d)
        if v != "a":
            cv.rect(2, 2, 13, 10, k0), cv.rect(3, 3, 12, 9, m1 if v == "b" else m0)
            if v == "b":
                cv.rect(3, 7, 12, 9, c), cv.rect(9, 4, 10, 5, k0), hs.ellipse(cv, 6, 7.4, 3, 1.8, [d] * 4, flat=d)
            else:
                hs.ellipse(cv, 8, 6, 2.2, 2.4, [k1] * 4, flat=k1), cv.rect(5, 8, 10, 9, d)
    elif w == 2:                                                        # books
        cv.rect(0, 0, 15, 13, d)
        cols = [m0, k1, m1, k0, a, m0, m1, k1, a, m0]
        for row, y in enumerate((1, 7)):
            x = 1
            i = row * 3 + ord(v) - 97
            while x < 15:
                h = 3 + (i * 7 + row) % 3
                cv.rect(x, y + 4 - min(4, h), x + (i % 3 == 0), y + 4, cols[i % 10])
                x += 2 + (i % 3 == 0)
                i += 1
        cv.rect(0, 0, 15, 0, a), cv.rect(0, 6, 15, 6, b), cv.rect(0, 12, 15, 13, b), cv.rect(0, 13, 15, 13, c)
    elif w == 3:                                                        # safe doors
        cv.rect(0, 0, 15, 0, a), cv.rect(0, 13, 15, 13, d), cv.rect(15, 0, 15, 13, d), cv.rect(0, 0, 0, 13, a)
        if v == "a":
            cv.rect(3, 3, 12, 10, c), cv.rect(4, 4, 11, 9, b), hs.ellipse(cv, 8, 7, 2.4, 2.4, [k0] * 4, flat=k0), cv.rect(7, 6, 8, 7, k1)
        elif v == "b":
            for y in (3, 6, 9):
                cv.rect(2, y, 13, y, c), cv.set(12, y - 1, m1)
        else:
            cv.rect(3, 3, 12, 6, d), cv.rect(4, 4, 6, 5, m0), cv.rect(9, 4, 11, 5, m1), cv.rect(3, 9, 12, 10, c)
    elif w == 4:                                                        # the painted sky
        cv.rect(0, 0, 15, 0, k0), cv.rect(0, 13, 15, 13, d)
        cv.rect(0, 9, 15, 12, c)
        pts = {"a": ((3, 4), (10, 7), (13, 3)), "b": ((6, 3), (12, 8)), "c": ((2, 8), (8, 4))}[v]
        for x, y in pts:
            cv.set(x, y, k0), cv.set(x + 1, y, a), cv.set(x - 1, y, a), cv.set(x, y - 1, a), cv.set(x, y + 1, a)
        if v == "b":
            hs.ellipse(cv, 4, 8, 2.6, 2.6, [m0] * 4, flat=m0), cv.rect(1, 8, 7, 8, k0)
    else:                                                               # carved panels
        cv.rect(0, 0, 15, 1, a), cv.rect(0, 13, 15, 13, d), cv.rect(0, 12, 15, 12, c)
        cv.rect(2, 3, 13, 10, c), cv.rect(3, 4, 13, 10, a), cv.rect(3, 4, 12, 9, b)
        if v == "b":
            cv.rect(6, 5, 9, 8, k0), cv.rect(7, 6, 8, 7, k1)
        elif v == "c":
            cv.rect(5, 5, 10, 8, m0), cv.rect(6, 6, 9, 7, m1)


def top_tile(cv, k):
    """a tall thing from above; bits: an edge at the top, right, bottom, left"""
    a, b, c = (K[x] for x in KEYS[4:7])
    cv.rect(0, 0, 15, 15, b)
    if k & 1:
        cv.rect(0, 0, 15, 0, c), cv.rect(0, 1, 15, 2, a)
    if k & 4:
        cv.rect(0, 14, 15, 15, a)
    if k & 8:
        cv.rect(0, 0, 0, 15, c), cv.rect(1, 1 if k & 1 else 0, 2, 15, a)
    if k & 2:
        cv.rect(15, 0, 15, 15, c), cv.rect(14, 3 if k & 1 else 0, 14, 15, a)


def extra_tile(cv, name):
    a, b, c = (K[x] for x in KEYS[4:7])
    if name == "fside":                                                 # left 8 columns: the wall on the left; right 8: on the right
        cv.rect(0, 0, 7, 15, b), cv.rect(0, 0, 0, 15, c), cv.rect(1, 0, 1, 15, a), cv.rect(6, 0, 6, 15, a), cv.rect(7, 0, 7, 15, c)
        cv.rect(8, 0, 15, 15, b), cv.rect(8, 0, 8, 15, c), cv.rect(9, 0, 9, 15, a), cv.rect(14, 0, 14, 15, a), cv.rect(15, 0, 15, 15, c)
    elif name == "ftop":                                                # upper 8 rows: over the wall's face; lower 8: under the room
        cv.rect(0, 0, 15, 15, b)
        for y in (0, 15, 8):
            cv.rect(0, y, 15, y, c)
        for y in (1, 6, 9, 14):
            cv.rect(0, y, 15, y, a)
        cv.rect(0, 7, 15, 7, c)
    else:                                                               # a loose board: it creaks
        floor_tile(cv, 2, "a")
        f0, d, k0 = K["f0"], K["w3"], K["k0"]
        up = 0 if name == "creak" else 1
        cv.rect(0, 4, 15, 11, d)
        cv.rect(1, 5 - 1 + up, 14, 9 + up, K["f1"]), cv.rect(1, 4 + up, 14, 4 + up, f0)
        for x in (3, 12):
            cv.set(x, 6 + up, k0), cv.set(x, 8 + up, k0)
        for i, y in enumerate((5, 6, 7, 6, 7, 8, 9)):
            cv.set(5 + i, y + up, d)


def case_tile(cv, name):
    f = [K[k] for k in KEYS[:4]]
    pit, out, gold, red, green = CLASS["case"][10:]
    cv.rect(0, 0, 15, 15, f[2])
    if name == "vent":                                                  # the way in: a grating pushed aside, a dark hole
        cv.rect(1, 1, 14, 14, out), cv.rect(2, 2, 13, 13, GLASS[2]), cv.rect(3, 3, 13, 13, pit)
        cv.rect(2, 13, 13, 13, GLASS[1]), cv.rect(13, 3, 13, 13, GLASS[2])
    elif name == "post":
        cv.rect(0, 0, 15, 15, f[1])
        hs.ellipse(cv, 8, 11, 6.4, 4.2, WOOD + [out], flat=out)
        hs.ellipse(cv, 8, 10, 5.4, 3.4, WOOD + [out], flat=GLASS[2]), hs.ellipse(cv, 8, 9.4, 4.4, 2.4, WOOD + [out], flat=GLASS[1])
        cv.rect(7, 2, 8, 9, out), cv.rect(7, 2, 7, 9, GLASS[2])
    else:                                                               # a glass case on a wooden foot; something in it
        cv.rect(0, 0, 15, 15, f[3])
        cv.rect(0, 0, 15, 14, out)
        cv.rect(1, 9, 14, 13, WOOD[1]), cv.rect(1, 9, 14, 9, WOOD[0]), cv.rect(1, 13, 14, 13, WOOD[2])
        cv.rect(1, 1, 14, 8, GLASS[2]), cv.rect(1, 1, 14, 1, GLASS[0]), cv.rect(1, 1, 1, 8, GLASS[1]), cv.rect(14, 1, 14, 8, GLASS[1])
        if name == "casea":                                             # a pot
            hs.ellipse(cv, 7.5, 6, 2.8, 2.4, [red] * 4, flat=red), cv.rect(6, 3, 8, 3, gold)
        elif name == "caseb":                                           # a bone, very old
            cv.rect(5, 5, 10, 6, GLASS[0]), cv.rect(4, 4, 5, 7, GLASS[0]), cv.rect(10, 4, 11, 7, GLASS[0])
        elif name == "casec":                                           # a mask
            cv.rect(5, 3, 10, 7, green), cv.rect(6, 4, 6, 5, pit), cv.rect(9, 4, 9, 5, pit), cv.rect(7, 7, 8, 8, green)
        else:                                                           # butterflies
            for x, c in ((4, gold), (9, red)):
                cv.rect(x, 4, x + 1, 6, c), cv.rect(x + 3, 4, x + 4, 6, c), cv.rect(x + 2, 4, x + 2, 7, pit)
        for i in range(4):
            cv.set(3 + i, 5 - i, GLASS[0])


def win_tile(cv, name):
    n0, n1, star, w0, w1, w2, out, g0, g1, g2, beam = CLASS["win"][4:]
    f = [K[k] for k in KEYS[:4]]
    if name == "sill":                                                  # the floor before the window: moonlight
        cv.rect(0, 0, 15, 15, f[0])
        for y in range(16):
            for x in range(16):
                if 1 < x < 14 and y < 13 and x not in (7, 8) and y % 7 != 6:
                    cv.set(x, y, beam)
        return
    cv.rect(0, 0, 15, 15, w1)
    cv.rect(0, 0, 0, 15, out), cv.rect(15, 0, 15, 15, out), cv.rect(1, 0, 14, 0, w0), cv.rect(0, 15, 15, 15, out)
    cv.rect(1, 13, 14, 14, w0), cv.rect(1, 14, 14, 14, w2)
    if name == "shut":                                                  # wooden shutters, a lock
        cv.rect(2, 1, 13, 12, g1), cv.rect(7, 1, 8, 12, g2)
        for y in (3, 5, 7, 9, 11):
            cv.rect(3, y, 6, y, g2), cv.rect(9, y, 12, y, g2)
        cv.rect(6, 6, 9, 8, g0), cv.set(7, 7, out), cv.set(8, 7, out)
    else:
        cv.rect(2, 1, 13, 12, n0), cv.rect(2, 8, 13, 12, n1)
        for x, y in ((4, 3), (10, 4), (6, 7)):
            cv.set(x, y, star)
        hs.ellipse(cv, 10, 4, 1.8, 1.8, [star] * 4, flat=star)
        if name == "grille":
            for x in (3, 6, 9, 12):
                cv.rect(x, 1, x, 12, w0), cv.rect(x + 1, 1, x + 1, 12, w2)
            for y in (3, 8):
                cv.rect(2, y, 13, y, w0), cv.rect(2, y + 1, 13, y + 1, w2)


def tile(name, cls):
    cv = Canvas(16, 16)
    if cls == "case":
        case_tile(cv, name)
    elif cls == "win":
        win_tile(cv, name)
    elif name[:5] == "floor":
        floor_tile(cv, int(name[5]), name[6])
    elif name[:4] == "face":
        face_tile(cv, int(name[4]), name[5])
    elif name[:3] == "top":
        top_tile(cv, int(name[3:]))
    else:
        extra_tile(cv, name)
    return cv


def night():
    """the sky round the museum: thin clouds, stars"""
    cv = Canvas(64, 64)
    b, p, s = NIGHT[0]
    cv.rect(0, 0, 63, 63, b)
    for x0, y0, n in ((4, 12, 26), (38, 28, 20), (10, 44, 34), (44, 58, 16)):
        for i in range(n):
            cv.set((x0 + i) % 64, y0, p)
            if 3 < i < n - 5:
                cv.set((x0 + i) % 64, y0 - 1, p)
            if 7 < i < n - 3:
                cv.set((x0 + i) % 64, y0 + 1, p)
    for x, y, big in ((9, 5, 1), (30, 20, 0), (52, 9, 0), (20, 33, 0), (57, 41, 1), (35, 52, 0), (3, 59, 0), (44, 37, 0)):
        cv.set(x, y, s)
        if big:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                cv.set(x + dx, y + dy, s)
    return cv


CITY = [(20, 20, 50), (30, 32, 70), (246, 196, 96)]        # the roofs, their lit side, a window


def city():
    """the town asleep: roofs, chimneys, a dome, few windows still lit"""
    cv = Canvas(128, 56)
    wall, side, win = CITY
    cv.rect(0, 0, 127, 55, NIGHT[0][0])
    # x, width, height, roof (0 flat, 1 pointed, 2 dome, 3 a slope), windows
    for x, w, h, roof, wins in ((0, 22, 26, 1, ((6, 14),)), (22, 16, 18, 0, ((5, 8),)), (38, 28, 34, 2, ((8, 12), (18, 12), (8, 22))),
                                (66, 18, 22, 3, ((9, 9),)), (84, 14, 38, 1, ((5, 12), (5, 24))), (98, 30, 20, 0, ((6, 8), (20, 8)))):
        top = 56 - h
        cv.rect(x, top, x + w - 1, 55, wall), cv.rect(x, top, x + 1, 55, side)
        for i in range(w):
            if roof == 1:
                k = min(i, w - 1 - i)
            elif roof == 2:
                q = (i + 0.5 - w / 2.0) / (w / 2.0)
                k = int(11 * math.sqrt(max(0.0, 1 - q * q)))
            elif roof == 3:
                k = i // 2
            else:
                k = 0
            if k:
                cv.rect(x + i, top - k, x + i, top, wall), cv.set(x + i, top - k, side)
            else:
                cv.set(x + i, top, side)
        if roof == 2:
            cv.rect(x + w // 2 - 1, top - 15, x + w // 2, top - 10, wall), cv.set(x + w // 2 - 1, top - 16, side)
        if roof == 0:
            cv.rect(x + w - 7, top - 5, x + w - 4, top, wall), cv.rect(x + w - 8, top - 6, x + w - 3, top - 6, side)
        for a, b in wins:
            cv.rect(x + a, top + b, x + a + 2, top + b + 3, win), cv.set(x + a + 1, top + b, wall), cv.set(x + a + 1, top + b + 1, win)
    return cv


TILE_COLS = 12


def build_tiles():
    im = Image.new("RGB", (TILE_COLS * 16, (len(TILES) + TILE_COLS - 1) // TILE_COLS * 16), hs.MAGENTA)
    for i, (n, c) in enumerate(TILES):
        im.paste(tile(n, c).image(), (i % TILE_COLS * 16, i // TILE_COLS * 16))
    return im


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            fr = sprite_frame(name, i)
            assert fr.w == w and fr.h == h, (name, fr.w, fr.h)
            im.paste(fr.image(), (x + i * w, y))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), "tiles/room.png": build_tiles(), "tiles/night.png": night().image(), "tiles/city.png": city().image()}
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
