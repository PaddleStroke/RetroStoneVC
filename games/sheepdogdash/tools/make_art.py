#!/usr/bin/env python3
"""Sheepdog Dash: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and tile is drawn here with games/common/tools/house_style.py.
The sheet layout (SPRITES, BLOCKS: packed by layout()) is shared with build_assets.py.

Writes, in the art folder (default games/sheepdogdash/art):
  sprites.png          the dog, the sheep, the fox, the tractor, the props and the HUD's small pictures
  tiles/meadow.png     the ground's 8x8 tiles, then the things on it (fences, the gate, trees, the pond, the road)

    python3 games/sheepdogdash/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/sheepdogdash/LICENSE.
"""
import argparse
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
SHEET_W = 256
# name, w, h, frames, palette group (dog: OBJ 0, players 2-4 = OBJ 1, 4, 5; sheep: OBJ 2, the black one 7; props: OBJ 6)
SPRITES = [
    ("dog_side", 24, 24, 4, "dog"), ("dog_up", 24, 24, 4, "dog"), ("dog_down", 24, 24, 4, "dog"),
    ("dog_stand", 24, 24, 6, "dog"),         # side, up, down: 2 frames each, the tail wagging
    ("dog_bark", 24, 24, 3, "dog"),          # side, up, down
    ("dog_cheer", 24, 24, 2, "dog"), ("dog_sad", 24, 24, 2, "dog"),
    ("dog_icon", 16, 16, 1, "dog"),          # the title's player slots, the score, the results
    ("sheep_side", 24, 24, 4, "sheep"), ("sheep_up", 24, 24, 2, "sheep"), ("sheep_down", 24, 24, 2, "sheep"),
    ("sheep_look", 24, 24, 1, "sheep"),      # its head up: it has seen the dog
    ("sheep_graze", 24, 24, 2, "sheep"),
    ("mini", 8, 8, 2, "sheep"),              # the HUD's count: through the gate, still outside
    ("fox", 32, 24, 4, "props"),
    ("tractor", 32, 32, 2, "props"), ("trailer", 32, 24, 1, "props"),
    ("bale", 32, 24, 1, "props"), ("bush", 32, 24, 1, "props"),
    ("hurdle", 32, 24, 1, "props"),          # the title's fence: count the sheep
    ("bunting", 16, 24, 2, "props"),         # the gate's flags
    ("bell", 16, 16, 3, "props"), ("sign", 16, 16, 2, "props"),
    ("arrow", 16, 16, 1, "props"), ("hand", 16, 16, 2, "props"), ("dpad", 16, 16, 2, "props"),
    ("bang", 8, 16, 2, "props"), ("num", 8, 16, 11, "props"),      # num: + 0 .. 9, gold: the points
    ("bar", 16, 8, 9, "props"), ("barend", 8, 8, 1, "props"),       # the time: 0 .. 16 px full
    ("dash", 8, 8, 2, "props"),              # the ring of a bark: gold, red
    ("heart", 8, 8, 1, "props"), ("star", 8, 8, 2, "props"), ("dust", 8, 8, 3, "props"), ("drop", 8, 8, 2, "props"),
    ("leaf", 8, 8, 2, "props"),
]
MEADOW = "tiles/meadow.png"
# the things on the ground: name, w, h, palette group (grass: the ground's own; wood, water)
BLOCKS = [
    ("grass", 128, 8, "grass"),              # 16 tiles: 8 on a light stripe, 8 on a dark one
    ("fence", 16, 16, "wood"), ("fence_v", 8, 16, "wood"), ("post", 8, 16, "wood"), ("gate", 8, 16, "wood"),
    ("tree", 32, 40, "wood"), ("shrub", 16, 16, "wood"), ("mound", 32, 16, "wood"),
    ("path", 32, 24, "water"),
    ("pond", 88, 56, "water"), ("road", 32, 32, "water"),
]


def layout(items, width):
    """Shelves: [(name, x, y, w, h, frames, group)], the height."""
    out, x, y, shelf = [], 0, 0, 0
    for it in items:
        name, w, h = it[:3]
        n, g = (it[3], it[4]) if len(it) == 5 else (1, it[3])
        for i in range(n):
            if x + w > width:
                x, y, shelf = 0, y + shelf, 0
            out.append((name, i, x, y, w, h, g))
            x, shelf = x + w, max(shelf, h)
    return out, y + shelf


# ---- the colours ---------------------------------------------------------------------------------------------------------
OUT = (28, 18, 46)                                                              # the outline: a warm violet, never black
SHADOW = (46, 72, 74)                                                           # on the grass, under everybody
COAT = [(104, 98, 138), (70, 64, 100), (50, 44, 76), (38, 32, 60)]              # the dog's black
FUR = [(255, 252, 244), (228, 230, 240), (178, 186, 212)]
RED = [(255, 142, 104), (232, 64, 52), (172, 32, 50)]                           # its scarf: the player's hue
PINK = (255, 150, 160)
WOOL = [(255, 253, 246), (238, 236, 230), (208, 210, 220), (162, 168, 194)]
FACE = [(96, 80, 100), (66, 54, 74), (46, 36, 56)]
BLUSH = (238, 152, 152)
GRASS_BIT = (126, 184, 72)
# the black sheep: the same tiles
BLACK = dict(zip(WOOL + FACE, [(122, 112, 146), (90, 80, 112), (66, 56, 86), (48, 40, 64)] +
                 [(250, 236, 208), (224, 204, 174), (150, 120, 112)]))
P_OUT = (26, 20, 44)
WHITE = hs.HOUSE["white"][0]
ORANGE = [(255, 188, 100), (238, 128, 46), (182, 78, 42)]
STRAW = [(255, 238, 150), (250, 206, 74), (196, 132, 34)]
GREEN = [(152, 208, 86), (94, 160, 66), (48, 104, 62)]
PRED = [(232, 64, 52), (152, 32, 52)]
GREY = [(152, 160, 182), (86, 92, 120)]


def with_shadow(cv, cx, cy, rx, ry=1.8, colour=SHADOW):
    """The drawing, outlined already, over its shadow."""
    out = Canvas(cv.w, cv.h)
    hs.ellipse(out, cx, cy, rx, ry, [colour] * 4, flat=colour)
    out.paste(cv, 0, 0)
    return out


# ---- the dog ---------------------------------------------------------------------------------------------------------------
def paw(cv, x0, y0, x1, y1, white=True):
    hs.capsule(cv, x0, y0, x1, y1, 1.35, COAT, flat=COAT[2])
    if white:
        cv.rect(int(x1) - 1, int(y1), int(x1), int(y1) + 1, FUR[0])


def dog_side(legs, dy=0, tail=0, mouth=0, head=0):
    """Facing right. legs: the four paws' x (hind far, hind near, fore far, fore near) and their lift."""
    cv = Canvas(24, 24)
    b = 13.6 + dy
    hs.capsule(cv, 5, b - 1.6, 2.4, b - 4.4 - tail, 1.5, COAT)                  # the tail, its white tip
    cv.rect(1, int(b - 6 - tail), 2, int(b - 5 - tail), FUR[0])
    for i, (x, up) in enumerate(legs):
        paw(cv, 7 if i < 2 else 14, b + 2, x, 19.6 - up, i % 2 == 1)
    hs.ellipse(cv, 9.8, b, 6.8, 4.0, COAT)
    hs.ellipse(cv, 14.6, b + 0.8, 3.0, 3.4, FUR, flat=FUR[0])                   # the white chest
    cv.rect(13, int(b + 3), 15, int(b + 3), FUR[2])
    h = b - 4.6 - head
    hs.ellipse(cv, 17.6, h, 4.2, 3.7, COAT)
    hs.capsule(cv, 13.6, b - 3.2, 16.0, b + 0.2, 1.3, RED + [RED[2]])           # the scarf
    cv.set(12, int(b), RED[1]), cv.set(11, int(b) + 1, RED[2])
    hs.capsule(cv, 20.0, h + 1.4, 21.2, h + 1.5, 1.5, FUR, flat=FUR[0])         # the muzzle
    cv.rect(18, int(h) - 3, 19, int(h) - 1, FUR[0])                             # the blaze
    cv.rect(21, int(h), 22, int(h), COAT[3])                                    # the nose
    cv.set(17, int(h), FUR[0]), cv.set(17, int(h) + 1, COAT[3]), cv.set(18, int(h), COAT[3])
    if mouth:
        cv.rect(19, int(h) + 3, 21, int(h) + 4, PINK), cv.rect(19, int(h) + 3, 20, int(h) + 3, RED[2])
    cv.rect(14, int(h) - 4, 15, int(h) - 2, COAT[2]), cv.set(14, int(h) - 5, COAT[1])         # the ear, half folded
    cv.set(13, int(h) - 2, COAT[2]), cv.set(15, int(h) - 5, COAT[1])
    cv.outline(OUT)
    return with_shadow(cv, 11, 21, 8.5)


def dog_up(f, stand=False, mouth=0):
    """Running away from us: its back, its ears, its tail."""
    cv = Canvas(24, 24)
    k = 0 if stand else (2, 0, -2, 0)[f % 4]
    b = 1 + mouth if stand else (1, 0, 1, 0)[f % 4]
    for s in (-1, 1):
        paw(cv, 12 + s * 3, 10 + b, 12 + s * 4.2, 9.4 - s * k + b, True)
        paw(cv, 12 + s * 3, 17 + b, 12 + s * 4.0, 19.6 + s * k * 0.7, True)
    hs.ellipse(cv, 12, 13.6 + b, 4.7, 6.2, COAT)
    wag = (-2.4, 2.4)[f % 2] if stand else (-1, 0, 1, 0)[f % 4]
    hs.capsule(cv, 12, 18 + b, 12 + wag, 21.2, 1.4, COAT)
    cv.rect(int(11.4 + wag), 21, int(12.4 + wag), 22, FUR[0])
    hs.ellipse(cv, 12, 6.0 + b - mouth, 4.3, 3.7, COAT)
    for s in (-1, 1):
        x = 12 + s * 3.6
        cv.rect(int(x) - (s < 0), int(1.6 + b - mouth), int(x) + (s > 0), int(4 + b - mouth), COAT[1 if s < 0 else 2])
    cv.rect(11, int(3 + b - mouth), 12, int(4 + b - mouth), FUR[0])
    cv.rect(8, int(9 + b), 15, int(10 + b), RED[1]), cv.rect(8, int(9 + b), 10, int(9 + b), RED[0])
    cv.rect(10, int(11 + b), 13, int(11 + b), RED[1]), cv.rect(11, int(12 + b), 12, int(12 + b), RED[2])
    cv.outline(OUT)
    return with_shadow(cv, 12, 20.5, 6)


def dog_down(f, stand=False, mouth=0, happy=False):
    cv = Canvas(24, 24)
    k = 0 if stand else (2, 0, -2, 0)[f % 4]
    b = 0 if stand else (0, -1, 0, -1)[f % 4]
    wag = (-2.6, 2.6)[f % 2] if stand else (1, 0, -1, 0)[f % 4]
    hs.capsule(cv, 12, 5 + b, 12 + wag, 2.4 + b, 1.4, COAT)
    cv.rect(int(11.4 + wag), int(1 + b), int(12.4 + wag), int(2 + b), FUR[0])
    hs.ellipse(cv, 12, 8.6 + b, 4.9, 5.6, COAT)
    for s in (-1, 1):
        paw(cv, 12 + s * 3, 15 + b, 12 + s * 3.4, 19.8 + s * k * 0.6, True)
    hs.ellipse(cv, 12, 16.4 + b, 3.6, 2.8, FUR, flat=FUR[1])
    cv.rect(8, int(15.6 + b), 15, int(16.6 + b), RED[1]), cv.rect(8, int(15.6 + b), 10, int(15.6 + b), RED[0])
    cv.rect(10, int(17.6 + b), 13, int(17.6 + b), RED[1]), cv.rect(11, int(18.6 + b), 12, int(18.6 + b), RED[2])
    h = 11.4 + b - mouth
    hs.ellipse(cv, 12, h, 5.0, 4.4, COAT)
    for s in (-1, 1):
        x = int(12 + s * 5) - (s > 0)
        cv.rect(x, int(h) - 5, x, int(h) - 2, COAT[1 if s < 0 else 2]), cv.set(x + (1 if s < 0 else -1), int(h) - 4, COAT[1])
    cv.rect(11, int(h) - 4, 12, int(h), FUR[0])
    hs.ellipse(cv, 12, h + 2.4, 2.7, 2.0, FUR, flat=FUR[0])
    cv.rect(11, int(h) + 1, 12, int(h) + 1, COAT[3])
    if happy:
        for x in (8, 14):
            cv.set(x, int(h), FUR[0]), cv.set(x + 1, int(h) - 1, FUR[0])
    else:
        for x in (8, 14):
            cv.rect(x, int(h) - 1, x + 1, int(h), FUR[0]), cv.set(x + (x < 12), int(h), COAT[3])
    if mouth or happy:
        cv.rect(11, int(h) + 3, 12, int(h) + 5, PINK)
    cv.outline(OUT)
    return with_shadow(cv, 12, 20.8, 6)


def dog_sad(f):
    """It lies down, its nose on its paws."""
    cv = Canvas(24, 24)
    hs.capsule(cv, 5, 18, 2.4, 19.6, 1.4, COAT)
    hs.ellipse(cv, 9.4, 16.8 + f * 0.5, 6.6, 3.6, COAT)
    hs.capsule(cv, 14, 19.4, 20.4, 19.4, 1.4, FUR, flat=FUR[0])
    hs.ellipse(cv, 16.6, 15.4 + f, 4.2, 3.3, COAT)
    hs.capsule(cv, 12.6, 15 + f, 13.6, 18, 1.2, RED + [RED[2]])
    hs.capsule(cv, 19, 17 + f, 20.4, 17.2 + f, 1.4, FUR, flat=FUR[0])
    cv.rect(21, 16 + f, 21, 16 + f, COAT[3]), cv.rect(16, 15 + f, 17, 15 + f, FUR[2])
    cv.rect(13, 12 + f, 13, 16 + f, COAT[1]), cv.rect(17, 12 + f, 18, 13 + f, FUR[0])
    cv.outline(OUT)
    return with_shadow(cv, 11, 21, 9)


RUN = [([(2.6, 1), (5, 0), (17, 2), (20.4, 1)], -0.6), ([(6, 1), (8.4, 2), (15, 0), (17.4, 0)], 0),
       ([(9.4, 0), (11.6, 0), (12, 1), (14.4, 2)], 0.4), ([(5, 0), (7.4, 0), (17, 2), (19, 2)], 0)]
STAND = [(5.6, 0), (8, 0), (13.6, 0), (16.2, 0)]


def dog_icon():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 8, 5.8, 5.2, COAT)
    for x in (2, 12):
        cv.rect(x, 2, x + 1, 5, COAT[1 if x < 8 else 2])
    cv.rect(7, 3, 8, 7, FUR[0])
    hs.ellipse(cv, 8, 10, 3.0, 2.2, FUR, flat=FUR[0])
    cv.rect(7, 8, 8, 8, COAT[3])
    for x in (4, 10):
        cv.rect(x, 6, x + 1, 7, FUR[0]), cv.set(x + (x < 8), 7, COAT[3])
    cv.rect(4, 13, 11, 13, RED[1]), cv.rect(4, 13, 6, 13, RED[0]), cv.rect(6, 14, 9, 14, RED[2])
    cv.outline(OUT)
    return cv


# ---- the sheep ---------------------------------------------------------------------------------------------------------------
def puffball(cv, cx, cy, rx, ry, curls):
    """The fleece: an ellipse and its curls, lit as one ball."""
    def blob(x, y):
        if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1:
            return True
        return any((x - a) ** 2 + (y - b) ** 2 <= r * r for a, b, r in curls)
    for y in range(cv.h):
        for x in range(cv.w):
            X, Y = x + 0.5, y + 0.5
            if blob(X, Y):
                nd = -((X - cx) / (rx + 2) * 0.55 + (Y - cy) / (ry + 1.5) * 0.85)
                c = WOOL[0] if nd > 0.12 else WOOL[1] if nd > -0.34 else WOOL[2] if nd > -0.66 else WOOL[3]
                cv.set(x, y, c)
    for a, b, r in curls:                                           # a hint of each curl: its lower edge
        for x in range(-1, 2):
            X, Y = int(a + x), int(b + r - 1.2)
            c = cv.get(X, Y)
            if c in WOOL[:3]:
                cv.set(X, Y, WOOL[min(3, WOOL.index(c) + 1)])


def hoof(cv, x, y0, y1):
    cv.rect(int(x), int(y0), int(x) + 1, int(y1), FACE[1]), cv.rect(int(x), int(y1), int(x) + 1, int(y1), FACE[2])


def sheep_side(legs, dy=0, pose="walk", f=0):
    cv = Canvas(24, 24)
    for x, up in legs:
        hoof(cv, x, 16, 20 - up)
    b = 12.4 + dy
    puffball(cv, 9.6, b, 7.0, 5.0, [(3.6, b - 1.4, 2.7), (6.6, b - 4.2, 2.8), (11, b - 4.4, 3.0), (14.6, b - 1.8, 2.9),
                                    (4.4, b + 2.6, 2.6), (9, b + 3.8, 2.6), (13.6, b + 2.4, 2.8)])
    hx, hy = {"walk": (18.0, b - 2.6), "look": (17.8, b - 4.8), "graze": (18.4, b + 4.6 + f)}[pose]
    hs.ellipse(cv, hx, hy, 3.0, 3.1, FACE + [FACE[2]], flat=None)
    if pose == "graze":
        hs.capsule(cv, 15, b, hx - 1, hy - 1.6, 2.0, WOOL)
        hs.ellipse(cv, hx, hy, 2.9, 2.9, FACE + [FACE[2]])
        cv.rect(int(hx) + 1, 20, int(hx) + 3, 20, GRASS_BIT), cv.set(int(hx) + 2 + f, 19, GRASS_BIT)
    hs.capsule(cv, hx + 1.2, hy + 0.9, hx + 2.2, hy + 1.1, 1.3, FACE + [FACE[2]], flat=FACE[0])     # the muzzle
    x, y = int(hx), int(hy)
    cv.rect(x - 1, y - 4, x + 1, y - 3, WOOL[0]), cv.set(x - 2, y - 3, WOOL[1])                       # the tuft
    if pose == "look":
        cv.rect(x - 4, y - 2, x - 3, y - 2, FACE[0]), cv.set(x - 5, y - 3, FACE[0])
        cv.rect(x, y - 1, x + 1, y, WHITE), cv.set(x + 1, y, OUT)
    else:
        cv.rect(x - 4, y - 1, x - 3, y, FACE[0]), cv.set(x - 5, y + (0 if pose == "walk" else 1), FACE[0])
        cv.set(x, y - 1, WHITE), cv.set(x + 1, y - 1, WHITE if pose == "walk" else FACE[1]), cv.set(x + 1, y, OUT)
    cv.set(x + 3, y + 1, FACE[2])
    cv.set(x, y + 2, BLUSH)
    cv.outline(OUT)
    return with_shadow(cv, 10.6, 21, 8.4)


def sheep_up(f):
    cv = Canvas(24, 24)
    k = (1, -1)[f]
    for s in (-1, 1):
        hoof(cv, 11 + s * 4, 16, 20 - (s * k > 0) * 2)
    hs.ellipse(cv, 12, 4.8, 3.1, 3.0, FACE + [FACE[2]])
    for s in (-1, 1):
        cv.rect(12 + s * 5 - (s > 0), 5, 12 + s * 4 - (s > 0) + (s < 0) * 0, 6, FACE[0]) if s < 0 else cv.rect(15, 5, 16, 6, FACE[1])
    cv.rect(10, 1, 13, 3, WOOL[0]), cv.set(9, 2, WOOL[1]), cv.set(14, 2, WOOL[1])
    puffball(cv, 12, 12.2, 5.8, 5.8, [(7.0, 9.2, 2.7), (17, 9.2, 2.7), (6.8, 14.4, 2.7), (17.2, 14.4, 2.7), (9.4, 17.0, 2.4),
                                      (14.6, 17.0, 2.4), (12, 7.4, 2.6)])
    cv.rect(11 + (k > 0), 16, 12 + (k > 0), 19, WOOL[1]), cv.rect(11 + (k > 0), 19, 12 + (k > 0), 19, WOOL[3])     # its tail
    cv.outline(OUT)
    return with_shadow(cv, 12, 21, 6.6)


def sheep_down(f):
    cv = Canvas(24, 24)
    k = (1, -1)[f]
    for s in (-1, 1):
        hoof(cv, 11 + s * 4, 15, 20 - (s * k > 0) * 2)
    puffball(cv, 12, 9.8, 5.9, 5.8, [(6.8, 7.2, 2.7), (17.2, 7.2, 2.7), (6.8, 12.4, 2.7), (17.2, 12.4, 2.7), (9.4, 4.8, 2.5),
                                     (14.6, 4.8, 2.5), (12, 14.4, 3.0)])
    hs.ellipse(cv, 12, 14.4, 3.1, 3.9, FACE + [FACE[2]])
    cv.rect(6, 12, 8, 13, FACE[0]), cv.rect(15, 12, 17, 13, FACE[1])
    cv.rect(10, 9, 13, 10, WOOL[0]), cv.set(9, 10, WOOL[0]), cv.set(14, 10, WOOL[1])
    for x in (10, 13):
        cv.set(x, 13, WHITE), cv.set(x, 14, OUT)
    cv.rect(11, 16, 12, 16, FACE[2]), cv.set(10, 16, BLUSH), cv.set(13, 16, BLUSH)
    cv.outline(OUT)
    return with_shadow(cv, 12, 21, 6.6)


WALK = [([(4, 0), (8, 2), (11, 2), (15, 0)], 0), ([(5, 0), (7, 1), (12, 1), (14, 0)], -1),
        ([(3, 2), (8, 0), (11, 0), (15, 2)], 0), ([(5, 1), (7, 0), (12, 0), (14, 1)], -1)]
FOUR = [(4, 0), (7, 0), (11, 0), (14, 0)]


def mini(f):
    """A tiny sheep: in (white) or still out (its place, dark)."""
    cv = Canvas(8, 8)
    body = WOOL[0] if f == 0 else FACE[1]
    cv.rect(1, 2, 5, 4, body), cv.rect(2, 1, 4, 1, body), cv.rect(1, 4, 5, 4, WOOL[2] if f == 0 else FACE[1])
    cv.rect(5, 2, 6, 3, FACE[1] if f == 0 else FACE[0])
    cv.set(2, 5, FACE[1]), cv.set(4, 5, FACE[1])
    cv.outline(OUT)
    return cv


# ---- the others -----------------------------------------------------------------------------------------------------------------
def fox(f):
    cv = Canvas(32, 24)
    legs = [[(10, 13, 0), (12, 16, 1), (20, 23, 1), (21, 25, 0)], [(11, 12, 1), (12, 14, 0), (20, 21, 0), (21, 23, 1)],
            [(11, 9, 0), (12, 12, 1), (20, 19, 1), (21, 21, 0)], [(10, 11, 0), (12, 14, 1), (20, 21, 1), (21, 23, 0)]][f]
    dy = (0, 1, 0, 1)[f]
    for a, b, up in legs:
        hs.capsule(cv, a, 15 + dy, b, 19.4 - up, 1.2, ORANGE + [P_OUT], flat=ORANGE[2])
        cv.rect(int(b) - 1, 19 - up, int(b), 20 - up, P_OUT)
    hs.capsule(cv, 9.5, 13 + dy, 4.0, 10.6 - dy, 2.7, ORANGE + [ORANGE[2]])                 # the brush
    hs.ellipse(cv, 3.4, 10.4 - dy, 2.2, 2.0, [WHITE] * 4, flat=WHITE)
    hs.ellipse(cv, 15.6, 13.4 + dy, 6.8, 3.3, ORANGE + [ORANGE[2]])
    cv.rect(12, 16 + dy, 19, 16 + dy, WHITE)
    hs.ellipse(cv, 24, 10.6 + dy, 3.7, 3.2, ORANGE + [ORANGE[2]])
    hs.capsule(cv, 26, 12 + dy, 28.4, 12.6 + dy, 1.1, [WHITE] * 4, flat=WHITE)
    cv.set(29, 12 + dy, P_OUT), cv.rect(24, 13 + dy, 26, 13 + dy, WHITE)
    for x in (21, 24):
        cv.rect(x, 6 + dy, x + 1, 8 + dy, ORANGE[1]), cv.set(x, 5 + dy, P_OUT)
    cv.set(25, 10 + dy, STRAW[0]), cv.set(26, 10 + dy, P_OUT)
    cv.outline(P_OUT)
    return with_shadow(cv, 16, 21, 9, colour=P_OUT)


def wheel(cv, cx, cy, r, f):
    hs.ellipse(cv, cx, cy, r, r, [GREY[1]] * 4, flat=P_OUT)
    hs.ellipse(cv, cx, cy, r - 1.4, r - 1.4, GREY + GREY, flat=GREY[1])
    hs.ellipse(cv, cx, cy, r * 0.5, r * 0.5, STRAW + [STRAW[2]], flat=STRAW[1])
    for k in range(4):
        a = k * math.pi / 2 + f * math.pi / 4
        cv.set(int(cx + math.cos(a) * (r - 1.6)), int(cy + math.sin(a) * (r - 1.6)), GREY[0])


def tractor(f):
    cv = Canvas(32, 32)
    b = f
    cv.rect(16, 13 + b, 29, 21 + b, PRED[0]), cv.rect(16, 13 + b, 29, 14 + b, ORANGE[0]), cv.rect(16, 20 + b, 29, 22 + b, PRED[1])
    cv.rect(28, 15 + b, 29, 19 + b, STRAW[0])                                                # the grille
    for y in (16, 18):
        cv.rect(19, y + b, 25, y + b, PRED[1])
    cv.rect(24, 6 + b, 25, 12 + b, GREY[1]), cv.rect(24, 6 + b, 24, 12 + b, GREY[0])          # the pipe
    cv.rect(5, 12 + b, 17, 22 + b, PRED[0]), cv.rect(5, 21 + b, 17, 22 + b, PRED[1])
    cv.rect(5, 3 + b, 17, 4 + b, PRED[0]), cv.rect(5, 3 + b, 17, 3 + b, ORANGE[0])            # the cab
    cv.rect(6, 5 + b, 6, 12 + b, PRED[1]), cv.rect(16, 5 + b, 16, 12 + b, PRED[1])
    hs.ellipse(cv, 11, 9.2 + b, 2.6, 2.8, ORANGE, flat=ORANGE[0])                             # the farmer
    cv.rect(8, 6 + b, 14, 6 + b, STRAW[2]), cv.rect(9, 5 + b, 12, 5 + b, STRAW[1])
    cv.set(13, 9 + b, P_OUT)
    cv.rect(8, 12 + b, 14, 13 + b, GREY[1])
    wheel(cv, 9.5, 22.5, 7.0, f), wheel(cv, 25.5, 25.5, 4.2, f)
    cv.outline(P_OUT)
    return with_shadow(cv, 16, 30, 14, 1.8, P_OUT)


def trailer():
    cv = Canvas(32, 24)
    for y in range(8, 15):
        cv.rect(2, y, 28, y, STRAW[2] if y % 3 else ORANGE[2])
    cv.rect(2, 8, 28, 8, STRAW[1])
    for x in (2, 10, 19, 27):
        cv.rect(x, 6, x + 1, 15, ORANGE[2])
    cv.rect(29, 14, 31, 14, GREY[1])
    wheel(cv, 9, 17.5, 4.0, 0), wheel(cv, 21, 17.5, 4.0, 1)
    cv.outline(P_OUT)
    return with_shadow(cv, 15, 22, 13, 1.6, P_OUT)


def bale():
    cv = Canvas(32, 24)
    for y in range(24):
        for x in range(32):
            X, Y = x + 0.5 - 15, y + 0.5 - 12
            if abs(X) <= 8 and abs(Y) <= 8 or math.hypot((abs(X) - 8) / 5.0, Y / 8.0) <= 1 and abs(X) > 8:
                c = STRAW[0] if Y < -4 else STRAW[1] if Y < 4 else STRAW[2]
                if (x * 7 + y * 3) % 11 == 0:
                    c = STRAW[2] if c == STRAW[1] else STRAW[1]
                if x in (10, 19):
                    c = ORANGE[2]
                cv.set(x, y, c)
    for y in range(24):                                                                     # its round end, a spiral
        for x in range(32):
            r = math.hypot((x + 0.5 - 23) / 5.0, (y + 0.5 - 12) / 8.0)
            if r <= 1:
                a = math.atan2(y + 0.5 - 12, x + 0.5 - 23) / (2 * math.pi)
                cv.set(x, y, STRAW[2] if (r * 3.2 + a) % 1.0 < 0.3 else STRAW[1] if r < 0.9 else STRAW[0])
    cv.outline(P_OUT)
    return with_shadow(cv, 16, 20.5, 14.5, 2.4, P_OUT)


def bush():
    cv = Canvas(32, 24)
    for cx, cy, r in ((8, 14, 5.6), (24, 14, 5.6), (12.5, 9, 6.0), (20, 9.4, 5.8), (16, 14, 6.8)):
        hs.ellipse(cv, cx, cy, r, r * 0.92, GREEN + [GREEN[2]])
    for x, y in ((9, 12), (14, 7), (21, 8), (17, 13), (25, 13), (12, 16), (21, 16)):
        cv.rect(x, y, x + 1, y + 1, PRED[0]), cv.set(x, y, ORANGE[0])
    cv.outline(P_OUT)
    return with_shadow(cv, 16, 20, 13.5, 2.2, P_OUT)


def hurdle():
    cv = Canvas(32, 24)
    for y in (8, 14):
        cv.rect(1, y, 30, y + 2, STRAW[1]), cv.rect(1, y, 30, y, STRAW[0]), cv.rect(1, y + 2, 30, y + 2, STRAW[2])
    for x in (4, 24):
        cv.rect(x, 4, x + 3, 21, STRAW[1]), cv.rect(x, 4, x, 21, STRAW[0]), cv.rect(x + 3, 5, x + 3, 21, ORANGE[2])
    cv.outline(P_OUT)
    return with_shadow(cv, 16, 21.4, 14, 1.8, P_OUT)


def bunting(f):
    """A flag on the gate's post."""
    cv = Canvas(16, 24)
    cv.rect(3, 2, 4, 21, STRAW[2]), cv.rect(3, 2, 3, 21, STRAW[1]), cv.rect(3, 1, 4, 1, WHITE)
    for x in range(5, 15):
        w = int(round(1.2 * math.sin(x * 0.75 + f * math.pi)))
        half = 4 - (x - 5) * 0.36
        for y in range(24):
            if abs(y + 0.5 - 6.5 - w) <= half:
                cv.set(x, y, PRED[0] if y < 7 + w else PRED[1])
    cv.outline(P_OUT)
    return cv


def bell(f):
    cv = Canvas(16, 16)
    k = (0, -2, 2)[f]
    for y in range(2, 12):
        half = 2.2 if y < 4 else 3.4 if y < 9 else 4.4 + (y - 9)
        cx = 8 + k * (y - 2) / 10.0
        for x in range(16):
            d = x + 0.5 - cx
            if abs(d) <= half:
                cv.set(x, y, STRAW[0] if d < -half * 0.3 else STRAW[1] if d < half * 0.55 else STRAW[2])
    cv.rect(int(7 + k * 1.3), 12, int(8 + k * 1.3), 13, ORANGE[2])
    cv.rect(7, 1, 8, 1, STRAW[2])
    cv.outline(P_OUT)
    return cv


def sign(f):
    """Something is coming along the road."""
    cv = Canvas(16, 16)
    for y in range(1, 14):
        h = (y - 1) * 0.53
        for x in range(16):
            if abs(x + 0.5 - 8) <= h + 0.6:
                cv.set(x, y, (STRAW[1] if f else STRAW[0]) if y > 2 and abs(x + 0.5 - 8) < h - 0.9 and y < 12 else PRED[0 if not f else 1])
    cv.rect(7, 5, 8, 8, P_OUT), cv.rect(7, 10, 8, 10, P_OUT)
    cv.outline(P_OUT)
    return cv


def arrow():
    """Up: that way."""
    cv = Canvas(16, 16)
    cv.rect(6, 8, 9, 13, STRAW[1]), cv.rect(6, 8, 7, 13, STRAW[0])
    for i in range(6):
        cv.rect(7 - i, 2 + i, 8 + i, 2 + i, STRAW[1]), cv.set(7 - i, 2 + i, STRAW[0])
    cv.outline(P_OUT)
    return cv


def hand(f):
    """A white glove, its finger up: touch here."""
    cv = Canvas(16, 16)
    y = 1 if f else 0
    cv.rect(6, 1 + y, 7, 8 + y, WHITE)
    cv.rect(4, 7 + y, 12, 12 + y, WHITE), cv.rect(8, 5 + y, 11, 7 + y, WHITE)
    cv.rect(2, 7 + y, 4, 9 + y, WHITE)
    for x in (8, 10):
        cv.rect(x, 6 + y, x, 8 + y, GREY[0])
    cv.rect(11, 8 + y, 12, 12 + y, GREY[0]), cv.rect(5, 13 + y, 11, 13 + y, PRED[0])
    cv.outline(P_OUT)
    return cv


def dpad(f):
    """Its upper arm lit."""
    cv = Canvas(16, 16)
    cv.rect(6, 2, 9, 13, WHITE), cv.rect(2, 6, 13, 9, WHITE)
    cv.rect(6, 12, 9, 13, GREY[0]), cv.rect(2, 9, 5, 9, GREY[0]), cv.rect(10, 9, 13, 9, GREY[0]), cv.rect(7, 7, 8, 8, GREY[1])
    cv.rect(6, 2, 9, 5, STRAW[1] if not f else PRED[0])
    cv.outline(P_OUT)
    return cv


def bang(f):
    cv = Canvas(8, 16)
    a, b = (STRAW[0], STRAW[1]) if f == 0 else (ORANGE[0], PRED[0])
    for y in range(3, 10):
        w = 1 if y < 7 else 0
        cv.rect(3 - w, y, 4 + w, y, b)
        cv.set(3 - w, y, a)
    cv.rect(3, 11, 4, 12, b), cv.set(3, 11, a)
    cv.outline(P_OUT, diag=True)
    return cv


DIGIT = {"+": "000 010 111 010 000", "0": "111 101 101 101 111", "1": "010 110 010 010 111", "2": "111 001 111 100 111",
         "3": "111 001 111 001 111", "4": "101 101 111 001 001", "5": "111 100 111 001 111", "6": "111 100 111 101 111",
         "7": "111 001 001 010 010", "8": "111 101 111 101 111", "9": "111 101 111 001 111"}


def num(f):
    cv = Canvas(8, 16)
    for y, r in enumerate(DIGIT["+0123456789"[f]].split()):
        for x, c in enumerate(r):
            if c == "1":
                cv.rect(1 + x * 2, 2 + y * 2, 2 + x * 2, 3 + y * 2, STRAW[0] if y < 2 else STRAW[1])
    cv.outline(P_OUT, diag=True)
    return cv


def bar(f):
    """16 px of the time's bar, 2 f of them full."""
    cv = Canvas(16, 8)
    cv.rect(0, 0, 15, 0, P_OUT), cv.rect(0, 7, 15, 7, P_OUT), cv.rect(0, 1, 15, 6, GREY[1])
    f *= 2
    if f:
        cv.rect(0, 1, f - 1, 6, STRAW[1]), cv.rect(0, 1, f - 1, 2, STRAW[0]), cv.rect(0, 6, f - 1, 6, STRAW[2])
    return cv


def barend():
    cv = Canvas(8, 8)
    cv.rect(0, 1, 0, 6, P_OUT)
    return cv


def dash(f):
    cv = Canvas(8, 8)
    c = (STRAW, [ORANGE[0], PRED[0], PRED[1]])[f]
    hs.ellipse(cv, 4, 4, 2.1, 2.1, c + [c[2]], flat=c[0])
    cv.outline(c[2])
    return cv


def heart():
    cv = Canvas(8, 8)
    for y, r in enumerate(["01100110", "12211221", "13222221", "12222221", "01222210", "00122100", "00011000"]):
        for x, c in enumerate(r):
            if c != "0":
                cv.set(x, y, (P_OUT, PRED[0], WHITE)[int(c) - 1])
    return cv


def star(f):
    cv = Canvas(8, 8)
    a = (2, 1)[f]
    cv.rect(3, 4 - a - 1, 4, 4 + a, STRAW[0]), cv.rect(4 - a - 1, 3, 4 + a, 4, STRAW[0]), cv.rect(3, 3, 4, 4, WHITE)
    cv.outline(STRAW[2])
    return cv


def dust(f):
    cv = Canvas(8, 8)
    r = [1.8, 2.8, 3.6][f]
    for y in range(8):
        for x in range(8):
            d = math.hypot(x + 0.5 - 4, y + 0.5 - 4)
            if d < r and (f == 0 or hs.checker(x, y, f)):
                cv.set(x, y, WHITE if d < r - 1 else GREY[0])
    return cv


def drop(f):
    """A splash of the pond."""
    cv = Canvas(8, 8)
    if f == 0:
        cv.rect(3, 2, 4, 5, WHITE), cv.set(2, 4, WHITE), cv.set(5, 4, WHITE), cv.set(3, 5, GREY[0]), cv.set(4, 5, GREY[0])
    else:
        for x, y in ((1, 5), (2, 3), (5, 3), (6, 5), (3, 6), (4, 6)):
            cv.set(x, y, WHITE)
    return cv


def leaf(f):
    """A tuft of wool in the air."""
    cv = Canvas(8, 8)
    hs.ellipse(cv, 4, 4, (2.4, 1.6)[f], (1.6, 2.0)[f], [WHITE] * 4, flat=WHITE)
    cv.set(5, 5, GREY[0])
    return cv


def sprite_frame(name, i):
    if name == "dog_side":
        return dog_side(RUN[i][0], RUN[i][1], (0, 1, 0, -1)[i])
    if name == "dog_stand":
        return dog_side(STAND, 0, (1, -1)[i]) if i < 2 else dog_up(i, True) if i < 4 else dog_down(i, True)
    if name == "dog_bark":
        return (dog_side(STAND, 0, 1, 1, 1), dog_up(0, True, 1), dog_down(0, True, 1))[i]
    if name == "dog_cheer":
        return dog_down(i, True, 0, True) if i == 0 else lift(dog_down(i, True, 1, True))
    if name == "sheep_side":
        return sheep_side(WALK[i][0], WALK[i][1])
    if name == "sheep_look":
        return sheep_side(FOUR, 0, "look")
    if name == "sheep_graze":
        return sheep_side(FOUR, 0, "graze", i)
    return globals()[name](i) if name in ("dog_up", "dog_down", "dog_sad", "sheep_up", "sheep_down", "mini", "fox", "tractor",
                                          "bunting", "bell", "sign", "hand", "dpad", "bang", "num", "bar", "dash", "star",
                                          "dust", "drop", "leaf") else globals()[name]()


def lift(cv):
    """Two lines up, off its shadow."""
    out = Canvas(cv.w, cv.h)
    for y in range(cv.h):
        for x in range(cv.w):
            c = cv.get(x, y)
            if c == SHADOW:
                out.set(x, y, c)
    for y in range(cv.h):
        for x in range(cv.w):
            c = cv.get(x, y)
            if c is not None and c != SHADOW:
                out.set(x, y - 2, c)
    return out


# ---- the meadow: its colours in spring (build_assets.py THEMES turns them into the other seasons) ---------------------------------
G = [(140, 194, 88), (128, 182, 80)]                                # the mown stripes: light, dark
TUFT = [(166, 212, 104), (98, 152, 70)]
PETAL = [(252, 246, 232), (252, 216, 92), (240, 146, 160)]
WOOD = [(236, 200, 148), (206, 156, 100), (152, 102, 68), (92, 58, 56)]
TREE = [(132, 184, 72), (88, 148, 64), (54, 108, 64), (36, 74, 60)]
TRUNK = [(140, 96, 70), (96, 62, 56)]
SHADE = (104, 156, 72)
WATER = [(150, 220, 236), (96, 184, 222), (70, 152, 204)]
GLINT = [(214, 244, 250), (126, 206, 232)]                           # two colours that take turns: the ripples
BANK = [(214, 190, 128), (166, 134, 90)]
REED = [(104, 156, 72), (62, 112, 66)]
EARTH = [(222, 190, 140), (206, 170, 120), (180, 140, 98)]


def grass():
    """16 tiles: plain, two tufts, a speck, blades, three flowers; on the light stripe, then on the dark one."""
    cv = Canvas(128, 8)
    for i in range(16):
        x0, g, k = i * 8, G[i // 8], i % 8
        cv.rect(x0, 0, x0 + 7, 7, g)

        def p(x, y, c):
            cv.set(x0 + x, y, c)
        if k in (1, 2):
            for a, b in ((2, 5), (4, 4), (6, 5)) if k == 1 else ((1, 2), (3, 1)):
                p(a, b, TUFT[0]), p(a, b + 1, TUFT[1])
            p(3 if k == 1 else 2, 6 if k == 1 else 3, TUFT[1])
        elif k == 3:
            p(5, 2, TUFT[0]), p(1, 6, TUFT[1])
        elif k == 4:
            p(2, 3, TUFT[1]), p(3, 2, TUFT[1]), p(5, 5, TUFT[0]), p(6, 4, TUFT[0])
        elif k > 4:
            c, d = PETAL[k - 5], PETAL[1] if k != 6 else PETAL[0]
            x, y = (3, 3) if k != 6 else (4, 2)
            p(x, y - 1, c), p(x - 1, y, c), p(x + 1, y, c), p(x, y + 1, c), p(x, y, d), p(x, y + 2, TUFT[1]), p(x + 1, y + 3, TUFT[1])
    return cv


def fence():
    """Two rails and a post every 16 px, seen from the front."""
    cv = Canvas(16, 16)
    cv.rect(0, 14, 15, 15, SHADE)
    for y in (4, 9):
        cv.rect(0, y, 15, y, WOOD[0]), cv.rect(0, y + 1, 15, y + 1, WOOD[1]), cv.rect(0, y + 2, 15, y + 2, WOOD[3])
    cv.rect(6, 1, 9, 14, WOOD[1]), cv.rect(6, 1, 7, 14, WOOD[0]), cv.rect(9, 2, 9, 14, WOOD[2])
    cv.rect(5, 1, 5, 14, WOOD[3]), cv.rect(10, 1, 10, 14, WOOD[3]), cv.rect(6, 0, 9, 0, WOOD[3]), cv.rect(6, 15, 9, 15, WOOD[3])
    return cv


def fence_v():
    """The side fence: a post, the rails going up."""
    cv = Canvas(8, 16)
    cv.rect(3, 0, 4, 15, WOOD[1]), cv.rect(2, 0, 2, 15, WOOD[3]), cv.rect(5, 0, 5, 15, WOOD[3]), cv.rect(3, 0, 3, 15, WOOD[0])
    cv.rect(2, 3, 5, 12, WOOD[1]), cv.rect(2, 3, 3, 12, WOOD[0]), cv.rect(5, 4, 5, 12, WOOD[2])
    cv.rect(1, 3, 1, 12, WOOD[3]), cv.rect(6, 3, 6, 12, WOOD[3]), cv.rect(2, 2, 5, 2, WOOD[3]), cv.rect(2, 13, 5, 13, WOOD[3])
    return cv


def post():
    """The gate's posts: taller, white-capped."""
    cv = Canvas(8, 16)
    cv.rect(1, 0, 6, 15, WOOD[1]), cv.rect(1, 0, 2, 15, WOOD[0]), cv.rect(6, 0, 6, 15, WOOD[2])
    cv.rect(0, 0, 0, 15, WOOD[3]), cv.rect(7, 0, 7, 15, WOOD[3])
    cv.rect(1, 0, 6, 2, PETAL[0]), cv.rect(1, 3, 6, 3, WOOD[3])
    return cv


def gate():
    """8 px of the shut gate: planks."""
    cv = Canvas(8, 16)
    cv.rect(0, 14, 7, 15, SHADE)
    for y in (3, 10):
        cv.rect(0, y, 7, y, WOOD[1]), cv.rect(0, y + 1, 7, y + 1, WOOD[2]), cv.rect(0, y + 2, 7, y + 2, WOOD[3])
    for x in (0, 4):
        cv.rect(x + 1, 2, x + 2, 13, WOOD[0]), cv.rect(x + 2, 3, x + 2, 13, WOOD[1]), cv.rect(x, 2, x, 13, WOOD[3])
        cv.rect(x + 1, 1, x + 2, 1, WOOD[3])
    return cv


def tree():
    cv = Canvas(32, 40)
    hs.ellipse(cv, 17, 36.4, 11, 3, [SHADE] * 4, flat=SHADE)
    cv.rect(13, 26, 18, 36, TRUNK[0]), cv.rect(17, 26, 18, 36, TRUNK[1]), cv.rect(12, 36, 19, 36, TRUNK[1])
    for cx, cy, r in ((8.5, 20, 7.0), (23.5, 20, 7.0), (11, 11, 7.8), (21, 11.5, 7.8), (16, 18, 9.4), (16, 8.4, 7.0)):
        hs.ellipse(cv, cx, cy, r, r * 0.94, TREE)
    for x, y in ((8, 9), (15, 5), (20, 10), (11, 17), (22, 18), (15, 22), (6, 20)):
        cv.rect(x, y, x + 2, y, TREE[0]), cv.set(x + 1, y - 1, TREE[0])
    edge(cv, TREE[3], TREE + TRUNK)
    return cv


def edge(cv, c, of):
    """An outline inside the drawing: what touches the outside turns dark."""
    add = [(x, y) for y in range(cv.h) for x in range(cv.w) if cv.get(x, y) in of and
           any(cv.get(x + a, y + b) in (None, SHADE) for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
    for x, y in add:
        cv.set(x, y, c)


def shrub():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 14, 7, 1.8, [SHADE] * 4, flat=SHADE)
    for cx, cy, r in ((5, 10, 4), (11, 10, 4), (8, 7, 4.4)):
        hs.ellipse(cv, cx, cy, r, r, TREE)
    edge(cv, TREE[3], TREE)
    return cv


def mound():
    """A rock in the grass."""
    cv = Canvas(32, 16)
    hs.ellipse(cv, 16, 13, 13, 2.6, [SHADE] * 4, flat=SHADE)
    hs.ellipse(cv, 12, 9.5, 8, 5.4, [WOOD[0], WOOD[1], WOOD[2], WOOD[2]])
    hs.ellipse(cv, 22, 11, 5.4, 3.4, [WOOD[0], WOOD[1], WOOD[2], WOOD[2]])
    edge(cv, WOOD[3], WOOD)
    return cv


def path():
    """The trodden earth before a gate."""
    cv = Canvas(32, 24)
    rng = random.Random(4)
    for y in range(24):
        for x in range(32):
            r = math.hypot((x + 0.5 - 16) / 15.5, (y + 0.5) / 22.0) + rng.uniform(-0.04, 0.04)
            if r < 0.8 or (r < 1 and hs.dither_ok(x, y, int((1 - r) * 80))):
                cv.set(x, y, EARTH[1] if (x * 5 + y * 3) % 17 else EARTH[2])
    return cv


def pond():
    cv = Canvas(88, 56)
    rng = random.Random(12)

    def d(x, y):
        a = math.atan2(y - 28, x - 44)
        k = 1 + 0.045 * math.sin(a * 3 + 0.6) + 0.035 * math.sin(a * 5)
        return math.hypot((x - 44) / (39.0 * k), (y - 28) / (23.5 * k))
    for y in range(56):
        for x in range(88):
            r, up = d(x + 0.5, y + 0.5), d(x + 0.5, y - 3.5)
            if r > 1.07:
                continue
            c = BANK[0] if r > 0.985 else BANK[1] if up > 0.985 else WATER[0] if up > 0.93 else WATER[1] if r > 0.6 else WATER[2]
            if r > 1.045:
                c = REED[1] if y > 28 else REED[0]
            cv.set(x, y, c)
    for i in range(15):                                             # ripples: they take turns
        x, y, n = rng.randint(14, 68), rng.randint(12, 44), rng.randint(3, 7)
        if d(x, y) < 0.78 and d(x + n, y) < 0.78:
            cv.rect(x, y, x + n, y, GLINT[i % 2])
    for x, y in ((58, 34), (52, 38), (28, 22)):                     # lily pads
        hs.ellipse(cv, x, y, 3.6, 2.0, [REED[0]] * 4, flat=REED[0])
        cv.rect(x, y, x + 3, y, WATER[1]), cv.rect(x - 2, y + 1, x + 1, y + 1, REED[1])
    cv.rect(57, 32, 58, 32, GLINT[0])
    for x0, y0, n in ((10, 18, 3), (76, 40, 4), (66, 8, 3)):         # reeds
        for i in range(n):
            x, h = x0 + i * 2, 8 + (i * 5) % 4
            cv.rect(x, y0 - h, x, y0, REED[i % 2]), cv.rect(x, y0 - h, x, y0 - h + 2, BANK[1])
    return cv


def road():
    """32 px of a farm road, two wheel tracks."""
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            e = 1.4 * math.sin(x * math.pi / 8) + 0.8 * math.sin(x * math.pi / 4 + 1)
            if 2 + e <= y < 30 + e * 0.6:
                c = EARTH[0]
                if 8 <= y <= 12 or 20 <= y <= 24:
                    c = EARTH[1] if y not in (8, 20) else EARTH[2]
                    if (x + (y % 3) * 3) % 8 == 0:
                        c = EARTH[2]
                elif y < 3.2 + e or y >= 28.6 + e * 0.6:
                    c = EARTH[2]
                elif 14 <= y <= 18 and (x * 3 + y * 5) % 13 == 0:
                    c = REED[0]
                cv.set(x, y, c)
    return cv


def build_sheet(items, width, draw):
    cells, h = layout(items, width)
    im = Image.new("RGB", (width, h), hs.MAGENTA)
    for name, i, x, y, _w, _h, _g in cells:
        im.paste(draw(name, i).image(), (x, y))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(SPRITES, SHEET_W, sprite_frame),
             MEADOW: build_sheet(BLOCKS, 256, lambda name, i: globals()[name]())}
    for f, im in files.items():
        im.save(os.path.join(out, f))
        if preview:
            os.makedirs(os.path.join(ROOT, "build", "preview"), exist_ok=True)
            im.resize((im.width * 4, im.height * 4), Image.NEAREST).save(
                os.path.join(ROOT, "build", "preview", os.path.basename(f)))
    return sorted(files)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(GAME, "art"))
    ap.add_argument("--preview", action="store_true", help="also write 4x previews in build/preview")
    a = ap.parse_args(argv)
    for f in write_all(a.out, a.preview):
        print("wrote %s/%s" % (a.out, f))


if __name__ == "__main__":
    main()
