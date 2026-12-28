#!/usr/bin/env python3
"""Weasel, Again: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and tile is drawn here with
games/common/tools/house_style.py. The layouts (SPRITES, TILES) are shared with build_assets.py.

Writes, in the art folder (default games/weaselagain/art):
  sprites.png          the weasel, the dog, the props, the touch buttons
  tiles/room.png       the room's 16x16 tiles in the first floor's colours (build_assets.py turns the colours into the
                       places of a palette: every floor of the house has its own, FLOORS)
  tiles/paper.png      the wallpaper around the room, six patterns of 32x32

    python3 games/weaselagain/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/weaselagain/LICENSE.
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
# name, x, y, w, h, frames, palette group (hero: OBJ 0, past selves OBJ 4..7; dog: OBJ 1; props: OBJ 2)
SPRITES = [
    ("w_side", 0, 0, 24, 24, 4, "hero"),        # the gallop, to the right
    ("w_up", 96, 0, 24, 24, 2, "hero"),
    ("w_down", 144, 0, 24, 24, 2, "hero"),
    ("w_stand", 192, 0, 24, 24, 2, "hero"),     # upright, looking at you: eyes open, a blink
    ("w_push", 0, 24, 24, 24, 2, "hero"),       # upright, paws up: "open!"
    ("w_feast", 48, 24, 24, 24, 2, "hero"),     # jumping for joy
    ("w_held", 96, 24, 24, 16, 2, "hero"),      # flat, under the dog
    ("w_sad", 144, 24, 24, 24, 1, "hero"),
    ("w_head", 168, 24, 16, 16, 1, "hero"),     # the weasels left
    ("dog_sit", 0, 48, 32, 24, 2, "dog"),       # in its basket, looking right
    ("dog_run", 64, 48, 32, 24, 2, "dog"),
    ("dog_hold", 128, 48, 32, 24, 2, "dog"),    # lying on a weasel, very pleased
    ("sandwich", 192, 48, 16, 16, 1, "props"),
    ("star", 208, 48, 16, 16, 2, "props"),      # the par's star: gold, lost
    ("arrow", 240, 48, 16, 16, 1, "props"),
    ("hand", 192, 64, 16, 16, 2, "props"),      # "tap here"
    ("pip", 224, 64, 8, 8, 4, "props"),         # the par's dots: empty, filled, too many; a spark of a plate
    ("crumb", 0, 72, 8, 8, 2, "props"),
    ("puff", 16, 72, 8, 8, 3, "props"),
    ("plus", 40, 72, 8, 8, 1, "props"),
    ("lamp", 48, 72, 8, 8, 2, "props"),         # the clock's bar, a block: full, in a hurry
    ("bang", 64, 72, 8, 16, 1, "props"),
    ("plank", 72, 72, 32, 8, 1, "props"),       # the title's shelf
    ("clock", 104, 72, 16, 16, 1, "props"),
    ("back", 0, 96, 48, 48, 2, "props"),        # the touch buttons: again (the tape goes back)
    ("pad", 96, 96, 32, 32, 2, "props"),        # an arrow up: the d-pad's four are turned from two pictures
    ("padr", 160, 96, 32, 32, 2, "props"),
    ("fresh", 0, 144, 32, 32, 2, "props"),      # everybody home: a clean broom
    ("rew", 64, 144, 32, 24, 1, "props"),       # the rewind's sign over the room
]
# the room's tiles, 16x16 each, in this order: name, palette class (room: BG 1; dev: BG 2, 3, 4 by colour; gold: BG 6)
TILES = [("floor%d%s" % (f, v), "room") for f in range(6) for v in "ab"] + \
        [("face%d%s" % (f, v), "room") for f in range(6) for v in "abcd"] + \
        [("top%d" % k, "room") for k in range(16)] + \
        [("%s%d" % (n, c), "dev") for c in range(3) for n in ("plate", "down", "shut", "half", "open")] + \
        [(n, "gold") for n in ("bell", "rung", "shut3", "half3", "open3", "biscuit", "crumbling", "hole", "basket", "lane", "burrow")]

# ---- colours ----------------------------------------------------------------------------------------------------------------
OUT = (44, 22, 44)
FUR = [(252, 196, 116), (222, 142, 66), (174, 94, 46), (116, 58, 42)]
CREAM = [(255, 244, 218), (230, 200, 164)]
SCARF = [(240, 78, 70), (172, 36, 60)]
INK, WHITE, NOSE = (24, 12, 30), (252, 252, 252), (244, 150, 150)
DOG = [(250, 246, 238), (218, 212, 214), (164, 158, 178), (108, 100, 130)]
PATCH = [(196, 132, 84), (142, 86, 60)]
DOUT = (40, 30, 58)
TONGUE, BRAND = (248, 130, 140), (70, 150, 210)
# the props' fifteen
P = dict(o=(22, 18, 40), w=(255, 250, 232), y=(255, 236, 130), g=(250, 196, 60), b=(188, 124, 34), r=(236, 80, 72),
         d=(164, 40, 60), l=(136, 204, 92), e=(66, 130, 62), c=(244, 208, 146), m=(212, 150, 84), k=(140, 86, 50),
         n=(120, 170, 210), v=(62, 94, 150), u=(34, 48, 96))

# a floor of the house: its palette (BG 1): the floor's 4, the walls' top 3, their face 4, the trim 2, the light 2
KEYS = ["f0", "f1", "f2", "f3", "t0", "t1", "t2", "w0", "w1", "w2", "w3", "k0", "k1", "m0", "m1"]
FLOORS = [
    # the pantry: terracotta, cream plaster, green shelves
    [(238, 190, 142), (226, 170, 122), (208, 148, 104), (178, 118, 86), (120, 88, 96), (92, 64, 80), (58, 38, 60),
     (246, 232, 200), (226, 206, 172), (192, 164, 138), (134, 104, 100), (106, 164, 104), (58, 104, 80), (255, 226, 130), (212, 92, 76)],
    # the dining room: a parquet, a wine-red paper
    [(224, 178, 118), (206, 156, 98), (182, 130, 80), (146, 98, 66), (110, 72, 74), (82, 48, 62), (50, 28, 48),
     (196, 84, 92), (168, 62, 78), (132, 44, 66), (90, 30, 54), (244, 206, 130), (176, 122, 62), (255, 240, 190), (108, 150, 190)],
    # the clock room: pale blue slabs, a slate-blue paper
    [(204, 216, 228), (184, 198, 216), (160, 176, 200), (126, 142, 172), (84, 88, 122), (60, 62, 96), (36, 36, 66),
     (120, 152, 196), (94, 124, 174), (70, 96, 146), (46, 64, 106), (236, 190, 100), (160, 108, 58), (255, 250, 226), (222, 84, 80)],
    # the kennel yard: grass, a wooden fence
    [(170, 212, 122), (150, 196, 106), (128, 174, 92), (98, 142, 78), (116, 84, 66), (86, 58, 54), (52, 34, 44),
     (222, 176, 118), (196, 144, 90), (156, 106, 70), (104, 68, 54), (244, 240, 226), (150, 160, 170), (250, 120, 140), (72, 128, 70)],
    # the bakery: cream and pink tiles, a brick oven
    [(252, 230, 214), (244, 206, 194), (224, 180, 174), (190, 142, 146), (128, 74, 80), (98, 50, 66), (62, 28, 50),
     (228, 130, 96), (204, 102, 78), (164, 74, 66), (112, 46, 54), (255, 236, 200), (190, 140, 110), (255, 196, 84), (90, 36, 50)],
    # the attic: violet boards by moonlight
    [(178, 158, 204), (158, 138, 188), (134, 114, 168), (104, 86, 140), (74, 62, 112), (52, 42, 88), (30, 24, 58),
     (126, 110, 168), (104, 88, 148), (80, 66, 122), (54, 44, 90), (214, 180, 130), (138, 102, 92), (250, 246, 200), (96, 176, 190)],
]
K = dict(zip(KEYS, FLOORS[0]))
IRON = [(214, 220, 232), (150, 156, 178), (88, 92, 120)]
TOUT = (38, 26, 48)
# the plates' and gates' colours: red, blue, green (light, main, dark), each with its own sign (a disc, a triangle, a square)
DEV = [[(255, 172, 156), (232, 74, 74), (150, 34, 62)], [(170, 214, 255), (62, 126, 226), (36, 60, 146)],
       [(196, 240, 150), (74, 176, 84), (30, 104, 74)]]
GOLD = [(255, 240, 150), (250, 200, 66), (196, 130, 36), (122, 74, 34)]
BISC = [(250, 214, 146), (226, 170, 96), (178, 116, 62)]
HOLE = [(64, 40, 58), (34, 20, 40)]
# the palettes' places (build_assets.py): the floor's four first, whatever the class
CLASS = {"room": [K[k] for k in KEYS],
         "dev": [K[k] for k in KEYS[:4]] + IRON + DEV[0] + [TOUT, WHITE],
         "gold": [K[k] for k in KEYS[:4]] + GOLD + BISC + HOLE + [TOUT, WHITE]}
# the wallpaper around the room, per floor: base, pattern, dark
PAPER = [[(58, 74, 66), (66, 86, 74), (48, 60, 58)], [(72, 36, 52), (84, 44, 60), (58, 28, 46)], [(40, 50, 84), (48, 62, 98), (32, 38, 70)],
         [(40, 66, 62), (48, 78, 68), (32, 52, 56)], [(82, 46, 58), (96, 56, 66), (66, 36, 52)], [(36, 32, 68), (46, 42, 84), (26, 24, 54)]]


# ---- the weasel ----------------------------------------------------------------------------------------------------------------
def ears(cv, x, y, gap=3):
    for s in (-1, 1):
        cv.rect(x + s * gap - 1, y, x + s * gap, y + 1, FUR[2])
        cv.set(x + s * gap - (0 if s < 0 else 1), y + 1, NOSE)


def w_side(f):
    """a weasel gallops like a spring: stretched, gathered, stretched, gathered"""
    cv = Canvas(24, 24)
    if f % 2 == 0:                                                      # stretched, long and low
        y = 14 if f == 0 else 13
        hs.capsule(cv, 1.5, y - 2.5, 5, y + 0.5, 1.5, FUR, flat=FUR[2])     # the tail
        cv.rect(0, y - 4, 1, y - 3, FUR[3])
        for a, b in ((3, 0), (5, 2)):                                       # the hind legs, thrown back
            hs.capsule(cv, a + 2, y + 2, b + 1.5, y + 6, 1.1, FUR, flat=FUR[2 if a == 5 else 3])
        for a, b in ((14, 19), (15, 21)):
            hs.capsule(cv, a, y + 2, b, y + 6, 1.1, FUR, flat=FUR[3 if a == 14 else 2])
        hs.capsule(cv, 6, y + 0.8, 16, y, 3.2, FUR)
        for x in range(6, 17):
            cv.set(x, y + 3, CREAM[1])
        hx, hy = 18.4, y - 2.6
    else:                                                               # gathered: the back in an arch
        y = 13
        hs.capsule(cv, 2.2, y - 3.5, 6, y + 1, 1.5, FUR, flat=FUR[2])
        cv.rect(1, y - 5, 2, y - 4, FUR[3])
        for a, b in ((8, 11), (9, 13)):
            hs.capsule(cv, a, y + 3, b, y + 7, 1.1, FUR, flat=FUR[3 if a == 8 else 2])
        for a, b in ((15, 12), (16, 14)):
            hs.capsule(cv, a, y + 2, b + (1 if f == 1 else 0), y + 7, 1.1, FUR, flat=FUR[3 if a == 15 else 2])
        hs.capsule(cv, 7.5, y + 1.6, 11.5, y - 2, 3.2, FUR)
        hs.capsule(cv, 11.5, y - 2, 15.5, y, 3.1, FUR)
        for x in range(9, 15):
            cv.set(x, y + 2, CREAM[1])
        hx, hy = 17.6, y - 3.4
    hs.ellipse(cv, hx, hy, 3.7, 3.1, FUR)                               # the head: a wedge, a cream chin
    hs.ellipse(cv, hx + 2.6, hy + 1.0, 2.4, 1.8, FUR, flat=CREAM[0])
    ix, iy = int(hx), int(hy)
    cv.rect(ix - 2, iy - 4, ix - 1, iy - 3, FUR[2]), cv.set(ix - 1, iy - 3, NOSE)
    cv.set(ix + 1, iy - 1, INK), cv.set(ix + 1, iy, INK), cv.set(ix + 5, iy + 1, INK)
    cv.rect(ix - 4, iy + 2, ix - 2, iy + 4, SCARF[0]), cv.set(ix - 4, iy + 4, SCARF[1])     # the scarf, its ends flying
    cv.rect(ix - 7, iy + (1 if f % 2 else 2), ix - 5, iy + (1 if f % 2 else 2), SCARF[0])
    cv.set(ix - 8, iy + (0 if f % 2 else 2), SCARF[1])
    cv.outline(OUT)
    return cv


def w_vert(f, up):
    cv = Canvas(24, 24)
    s = 1 if f else -1
    for k, y in ((-1, 9), (1, 17)):                                     # the paws, crosswise
        a = s * k
        cv.rect(7, y + (1 if a > 0 else -1), 8, y + 2, FUR[2]), cv.rect(15, y - (1 if a > 0 else -1), 16, y + 2, FUR[2])
    if up:
        hs.capsule(cv, 12, 20, 12 + s * 2.4, 22, 1.4, FUR, flat=FUR[2])
        cv.rect(12 + s * 3 - 1, 22, 12 + s * 3, 23, FUR[3])
        hs.capsule(cv, 12, 9, 12 + s * 0.6, 18, 3.7, FUR)
        hs.ellipse(cv, 12, 6, 4.0, 3.6, FUR)
        ears(cv, 12, 1)
        cv.rect(8, 9, 15, 10, SCARF[0]), cv.rect(8, 11, 15, 11, SCARF[1])
        cv.rect(12 + s, 12, 13 + s, 14, SCARF[0])
    else:
        hs.capsule(cv, 12, 5, 12 - s * 2.4, 3, 1.4, FUR, flat=FUR[2])
        cv.rect(12 - s * 3 - 1, 1, 12 - s * 3, 2, FUR[3])
        hs.capsule(cv, 12 - s * 0.6, 7, 12, 15, 3.7, FUR)
        cv.rect(8, 12, 15, 13, SCARF[0]), cv.rect(8, 14, 15, 14, SCARF[1])
        hs.ellipse(cv, 12, 17, 4.4, 3.8, FUR)
        ears(cv, 12, 12, 4)
        hs.ellipse(cv, 12, 19, 2.6, 2.0, FUR, flat=CREAM[0])
        cv.rect(9, 16, 9, 17, INK), cv.rect(14, 16, 14, 17, INK), cv.rect(11, 19, 12, 19, INK)
    cv.outline(OUT)
    return cv


def w_upright(pose, f):
    """standing like a skittle, as weasels do: stand (f 1 blinks), push, feast, sad"""
    cv = Canvas(24, 24)
    dy = -2 if pose == "feast" and f else 0
    base = 21 + dy
    hs.capsule(cv, 16, base - 1, 20, base - 3 - (2 if f else 0), 1.4, FUR, flat=FUR[2])      # the tail
    cv.rect(20, base - 5 - (2 if f else 0), 21, base - 4 - (2 if f else 0), FUR[3])
    top = 7 + dy + (2 if pose == "sad" else 0)
    hs.capsule(cv, 12, base - 9 + (1 if pose == "sad" else 0), 12, base - 3.4, 4.2, FUR)
    hs.capsule(cv, 12, base - 9, 12, base - 3.6, 2.3, FUR, flat=CREAM[0])
    for x in range(10, 14):
        cv.set(x, base - 2, CREAM[1])
    cv.rect(8, base - 1, 10, base, FUR[2]), cv.rect(13, base - 1, 15, base, FUR[2])
    hs.ellipse(cv, 12, top, 4.7, 3.9, FUR)
    ears(cv, 12, top - 5, 4)
    hs.ellipse(cv, 12, top + 1.9, 2.7, 1.8, FUR, flat=CREAM[0])
    if pose == "stand" and f == 1:
        cv.rect(9, top, 10, top, INK), cv.rect(13, top, 14, top, INK)
    elif pose == "feast":
        for x in (9, 14):
            cv.set(x, top - 1, INK), cv.set(x - 1, top, INK), cv.set(x + 1, top, INK)
    elif pose == "sad":
        cv.rect(9, top, 10, top, INK), cv.rect(13, top, 14, top, INK), cv.set(8, top - 1, INK), cv.set(15, top - 1, INK)
    else:
        cv.rect(9, top - 1, 9, top + 1, INK), cv.rect(14, top - 1, 14, top + 1, INK)
        cv.set(9, top - 1, WHITE), cv.set(14, top - 1, WHITE)
    cv.rect(11, top + 1, 12, top + 1, INK)
    if pose == "feast":
        cv.set(11, top + 3, SCARF[1]), cv.set(12, top + 3, SCARF[1])
    cv.rect(8, top + 4, 15, top + 5, SCARF[0]), cv.rect(9, top + 6, 14, top + 6, SCARF[1])
    cv.rect(14, top + 6, 15, top + 9, SCARF[0]), cv.set(15, top + 9, SCARF[1])
    if pose in ("push", "feast"):                                       # paws in the air
        up = 0 if f else 1
        hs.capsule(cv, 8, top + 8, 5, top + 2 + up, 1.3, FUR, flat=FUR[1])
        hs.capsule(cv, 16, top + 8, 19, top + 3 - up, 1.3, FUR, flat=FUR[2])
    else:
        cv.rect(9, top + 8, 10, top + 10, FUR[1]), cv.rect(13, top + 10, 14, top + 11, FUR[1])
    cv.outline(OUT)
    return cv


def w_held(f):
    cv = Canvas(24, 16)
    hs.capsule(cv, 7, 11, 15, 11, 3, FUR)
    for x in (4, 7):
        cv.rect(x, 12, x + 1, 14 - f, FUR[2])
    hs.ellipse(cv, 17.5, 9.6, 4.2, 3.6, FUR)
    hs.ellipse(cv, 19.4, 11, 2.4, 1.8, FUR, flat=CREAM[0])
    cv.rect(14, 5, 15, 6, FUR[2]), cv.rect(19, 5, 20, 6, FUR[2])
    for x in (16, 19):                                                  # X eyes
        cv.set(x - 1, 8, INK), cv.set(x + 1, 8, INK), cv.set(x, 9, INK), cv.set(x - 1, 10, INK), cv.set(x + 1, 10, INK)
    cv.rect(12, 8, 13, 13, SCARF[0]), cv.set(13, 13, SCARF[1])
    cv.outline(OUT)
    return cv


def w_head(_f):
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 8.4, 5.4, 4.7, FUR)
    for x in (2, 11):
        cv.rect(x, 2, x + 2, 4, FUR[2]), cv.set(x + 1, 3, NOSE)
    hs.ellipse(cv, 8, 10.6, 3.3, 2.2, FUR, flat=CREAM[0])
    for x in (5, 10):
        cv.rect(x, 7, x, 9, INK), cv.set(x, 7, WHITE)
    cv.rect(7, 10, 8, 10, INK)
    cv.rect(4, 13, 11, 14, SCARF[0]), cv.rect(5, 14, 11, 14, SCARF[1])
    cv.outline(OUT)
    return cv


# ---- the dog: big, white, a brown patch, a blue collar ---------------------------------------------------------------------------
def dog_head(cv, x, y, happy, f):
    hs.ellipse(cv, x, y, 6.6, 5.8, DOG)
    hs.ellipse(cv, x + 4.4, y + 2.4, 4.2, 2.9, DOG, flat=DOG[0])
    hs.ellipse(cv, x + 1.2, y - 1.6, 2.9, 2.7, DOG, flat=PATCH[0])
    hs.capsule(cv, x - 5, y - 3.4, x - 6.4, y + 2.6, 2.1, DOG, flat=PATCH[1])
    cv.rect(int(x + 7), int(y), int(x + 8), int(y + 1), INK)
    if happy:
        for dx in (0, 1, 2):
            cv.set(int(x + 1 + dx), int(y - 1 - (dx == 1)), INK)
        cv.rect(int(x + 4), int(y + 4), int(x + 6), int(y + 5 + f), TONGUE)
    else:
        cv.rect(int(x + 1), int(y - 2), int(x + 2), int(y), WHITE), cv.rect(int(x + 2), int(y - 2), int(x + 2), int(y - 1), INK)
        cv.rect(int(x + 3), int(y + 4), int(x + 6), int(y + 4), DOG[3])


def dog(pose, f):
    cv = Canvas(32, 24)
    if pose == "sit":
        hs.capsule(cv, 5, 17, 3, 11 - f * 2, 1.7, DOG)
        hs.ellipse(cv, 12, 15.5, 7.6, 6.4, DOG)
        hs.ellipse(cv, 9, 13, 3.0, 2.6, DOG, flat=PATCH[0])
        cv.rect(17, 18, 19, 21, DOG[1]), cv.rect(13, 19, 15, 21, DOG[1])
        cv.rect(15, 13, 21, 14, BRAND)
        dog_head(cv, 19.5, 8.2 + f * 0.6, False, 0)
    elif pose == "run":
        a = 1 if f else -1
        hs.capsule(cv, 4, 10, 1.6, 7 + f, 1.6, DOG)
        for x, k in ((7, -1), (9, 1), (18, 1), (21, -1)):
            hs.capsule(cv, x, 16, x + a * k * 3.4, 21, 1.5, DOG, flat=DOG[2 if k < 0 else 1])
        hs.capsule(cv, 8, 13.4, 19, 12.6, 5.2, DOG)
        hs.ellipse(cv, 10, 11.4, 3.2, 2.6, DOG, flat=PATCH[0])
        cv.rect(19, 8, 20, 15, BRAND)
        dog_head(cv, 22.4, 8.6, False, 0)
    else:
        hs.capsule(cv, 5, 13, 2.6, 7 + f * 3, 1.7, DOG)
        hs.capsule(cv, 9, 15, 19, 14.4, 5.4, DOG)
        hs.ellipse(cv, 10, 12.6, 3.4, 2.6, DOG, flat=PATCH[0])
        cv.rect(5, 19, 9, 21, DOG[1]), cv.rect(17, 19, 22, 21, DOG[1])
        cv.rect(18, 10, 19, 16, BRAND)
        dog_head(cv, 21.4, 9.4, True, f)
    cv.outline(DOUT)
    return cv


# ---- the props -------------------------------------------------------------------------------------------------------------------
def from_rows(rows, w=None, out=None):
    cv = Canvas(w or len(rows[0]), len(rows))
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c != ".":
                cv.set(x, y, P[c])
    if out:
        cv.outline(P[out])
    return cv


def sandwich():
    cv = Canvas(16, 16)
    for y in range(3, 13):                                              # a triangle of bread, cut side to us
        a = (y - 3) * 0.62
        for x in range(int(7.5 - a - 0.5), int(7.5 + a + 1.5)):
            cv.set(x, y, P["w"] if y < 11 else P["c"])
    for x in range(1, 15):
        cv.set(x, 9, P["c"])
    for x in range(2, 14):
        cv.set(x, 7 if 5 <= x <= 10 else 8, P["l"] if x % 3 else P["e"])
        if 4 <= x <= 11:
            cv.set(x, 8, P["r"] if x % 4 else P["y"])
        cv.set(x, 12, P["m"])
    for x, y in ((7, 3), (8, 3), (6, 4), (5, 5), (5, 6), (4, 7)):
        cv.set(x, y, P["m"])
    cv.set(9, 4, P["m"]), cv.set(10, 5, P["m"]), cv.set(10, 6, P["m"])
    cv.rect(1, 13, 14, 13, P["n"])                                      # on its plate
    cv.outline(P["o"])
    return cv


def star(f):
    cv = Canvas(16, 16)
    pts = []
    for i in range(10):
        r = 6.8 if i % 2 == 0 else 3.0
        a = -math.pi / 2 + i * math.pi / 5
        pts.append((8 + r * math.cos(a), 8.4 + r * math.sin(a)))
    for y in range(16):
        for x in range(16):
            px, py, inside = x + 0.5, y + 0.5, False
            for i in range(10):
                (x1, y1), (x2, y2) = pts[i], pts[i - 1]
                if (y1 > py) != (y2 > py) and px < (x2 - x1) * (py - y1) / (y2 - y1) + x1:
                    inside = not inside
            if inside:
                k = (px - 8) * -0.62 + (py - 8) * -0.78
                cv.set(x, y, (P["y"] if k > 1.4 else P["g"] if k > -2.4 else P["b"]) if f == 0 else (P["v"] if k > 0 else P["u"]))
    cv.outline(P["o"])
    return cv


def button(size, f, col, dark, sign):
    """a round button, its sign (a function that draws it), pressed: a pixel lower"""
    cv = Canvas(size, size)
    r, c = size / 2.0 - 1.5, size / 2.0
    for y in range(size):
        for x in range(size):
            d = math.hypot(x + 0.5 - c, y + 0.5 - c)
            if d <= r:
                rim = d > r - 2
                top = (y - c) < -r * 0.45 and not rim
                cv.set(x, y, P["w"] if rim and f else P["n"] if rim else P[dark] if f else P["v"] if top and col == "u" else P[col])
    s = Canvas(size, size)
    sign(s, f)
    s.outline(P["o"])
    cv.paste(s, 0, 0)
    cv.outline(P["o"])
    return cv


def tri(cv, x, y, h, d, c):
    """a filled arrow head: its tip at x, y, h px long towards d (-1 left, 1 right)"""
    for i in range(h):
        for k in range(-i, i + 1):
            cv.set(x - d * i, y + k, c)


def sign_back(cv, f):
    y = cv.h // 2 + f
    tri(cv, 9, y, 12, -1, P["y"]), tri(cv, 22, y, 12, -1, P["y"])
    for i in range(12):
        for x in (9 + i, 22 + i):
            cv.set(x, y + i, P["g"]), (cv.set(x, y + i - 1, P["g"]) if i > 1 else None)


def sign_up(cv, f):
    for i in range(9):
        cv.rect(15 - i, 9 + i + f, 16 + i, 9 + i + f, P["w"])


def sign_right(cv, f):
    for i in range(9):
        cv.rect(22 - i, 15 - i + f, 22 - i, 16 + i + f, P["w"])


def sign_fresh(cv, f):
    """a broom"""
    for i in range(9):
        cv.rect(20 - i, 7 + i + f, 21 - i, 7 + i + f, P["m"])
    for i in range(7):
        cv.rect(8 - i // 4 + i // 2, 15 + i + f, 13 + i // 2, 15 + i + f, P["y"] if i % 2 else P["g"])
    cv.rect(10, 14 + f, 14, 15 + f, P["r"])


def prop(name, f):
    if name == "sandwich":
        return sandwich()
    if name == "star":
        return star(f)
    if name == "arrow":
        rows = [".....gggggg.....", ".....yggggb.....", ".....yggggb.....", ".....yggggb.....", ".....yggggb.....", "..gggyggggbggg..",
                "...yggggggggb...", "....yggggggb....", ".....yggggb.....", "......yggb......", ".......gb.......", "................"]
        return from_rows(["................"] * 2 + rows + ["................"] * 2, out="o")
    if name == "hand":
        cv = Canvas(16, 16)
        y = f * 2
        cv.rect(6, 1 + y, 7, 8 + y, P["w"])
        cv.rect(5, 7 + y, 12, 13, P["w"]), cv.rect(3, 8 + y, 4, 11, P["w"])
        cv.rect(12, 8 + y, 12, 13, P["c"]), cv.rect(5, 13, 12, 13, P["c"])
        for x in (8, 10):
            cv.rect(x, 7 + y, x, 9 + y, P["c"])
        cv.outline(P["o"])
        if f:
            cv.set(3, 1, P["y"]), cv.set(10, 1, P["y"]), cv.set(2, 4, P["y"]), cv.set(11, 4, P["y"])
        return cv
    if name == "pip":
        cv = Canvas(8, 8)
        a, b = [("u", "v"), ("g", "y"), ("d", "r"), ("y", "w")][f]
        hs.ellipse(cv, 4, 4, 2.6, 2.6, None, flat=P[a])
        cv.set(3, 2, P[b]), cv.set(2, 3, P[b]), cv.set(3, 3, P[b])
        cv.outline(P["o"] if f < 3 else P["g"])
        return cv
    if name == "crumb":
        return from_rows([["........", "........", "..cm....", "..mmk...", "...k.cm.", ".....mk.", "........", "........"],
                          ["........", "...cm...", "...mk...", "........", ".cm.....", ".mk..c..", ".....k..", "........"]][f])
    if name == "puff":
        cv = Canvas(8, 8)
        hs.ellipse(cv, 4, 4, 3.4 - f * 0.3, 3.4 - f * 0.3, None, flat=P["w"])
        for y in range(8):
            for x in range(8):
                if cv.get(x, y) and ((f == 1 and hs.checker(x, y)) or (f == 2 and (x + 2 * y) % 4)):
                    cv.p[y][x] = None
        return cv
    if name == "plus":
        return from_rows(["........", "..ww....", "..ww....", "wwwwww..", "wwwwww..", "..ww....", "..ww....", "........"])
    if name == "lamp":
        c = ("y", "g", "b") if f == 0 else ("w", "r", "d")
        cv = Canvas(8, 8)
        cv.rect(0, 1, 7, 2, P[c[0]]), cv.rect(0, 3, 7, 5, P[c[1]]), cv.rect(0, 6, 7, 6, P[c[2]])
        return cv
    if name == "bang":
        return from_rows(["........"] + ["..rrr..."] * 6 + ["...r....", "........", "..rrr...", "..rrr...", "........"] + ["........"] * 4, out="w")
    if name == "plank":
        cv = Canvas(32, 8)
        cv.rect(0, 0, 31, 0, P["c"]), cv.rect(0, 1, 31, 4, P["m"]), cv.rect(0, 5, 31, 5, P["k"]), cv.rect(0, 6, 31, 6, P["o"])
        for x in (5, 6, 7, 18, 19, 20, 21):
            cv.set(x, 2, P["k"]), cv.set((x + 5) % 32, 3, P["k"])
        return cv
    if name == "clock":
        cv = Canvas(16, 16)
        hs.ellipse(cv, 8, 9, 5.6, 5.6, None, flat=P["r"])
        hs.ellipse(cv, 8, 9, 4.2, 4.2, None, flat=P["w"])
        cv.rect(7, 6, 8, 9, P["o"]), cv.rect(8, 9, 10, 10, P["o"])
        for x in (3, 11):
            cv.rect(x, 2, x + 2, 3, P["g"])
        cv.outline(P["o"])
        return cv
    if name == "back":
        return button(48, f, "u", "v", sign_back)
    if name == "pad":
        return button(32, f, "u", "v", sign_up)
    if name == "padr":
        return button(32, f, "u", "v", sign_right)
    if name == "fresh":
        return button(32, f, "u", "v", sign_fresh)
    if name == "rew":
        cv = Canvas(32, 24)
        tri(cv, 3, 11, 10, -1, P["w"]), tri(cv, 16, 11, 10, -1, P["w"])
        cv.outline(P["o"])
        return cv
    raise KeyError(name)


def sprite_frame(name, f):
    if name == "w_side":
        return w_side(f)
    if name in ("w_up", "w_down"):
        return w_vert(f, name == "w_up")
    if name == "w_held":
        return w_held(f)
    if name == "w_head":
        return w_head(f)
    if name[:2] == "w_":
        return w_upright(name[2:], f)
    if name[:4] == "dog_":
        return dog(name[4:], f)
    return prop(name, f)


# ---- the room's tiles --------------------------------------------------------------------------------------------------------------
def floor_tile(cv, f, v):
    k, odd = K, v == "b"
    cv.rect(0, 0, 15, 15, k["f1"])
    if f == 0:                                                          # four terracotta squares
        for y in range(16):
            for x in range(16):
                cv.set(x, y, k["f3"] if x % 8 == 7 or y % 8 == 7 else k["f0"] if x % 8 == 0 or y % 8 == 0 else k["f1"] if (x // 8 + y // 8) % 2 == 0 else k["f2"])
    elif f == 1:                                                        # a parquet: boards one way, then the other
        for y in range(16):
            for x in range(16):
                a, b = (y, x) if odd else (x, y)
                c = k["f3"] if a % 4 == 3 else k["f0"] if a % 4 == 0 else k["f1"] if (a // 4 + b // 9) % 2 else k["f2"]
                cv.set(x, y, k["f3"] if b == 15 else c)
    elif f == 2:                                                        # slabs, light and dark
        for y in range(16):
            for x in range(16):
                cv.set(x, y, k["f3"] if x == 15 or y == 15 else (k["f0"] if x == 0 or y == 0 else k["f1"]) if odd else k["f2"] if x + y else k["f1"])
    elif f == 3:                                                        # grass
        for i, (x, y) in enumerate(((2, 3), (9, 1), (13, 7), (5, 10), (10, 12), (1, 14)) if odd else ((4, 5), (11, 9), (7, 14), (14, 2))):
            cv.set(x, y, k["f3"]), cv.set(x - 1, y - 1, k["f2"]), cv.set(x + 1, y - 1, k["f0"]), cv.set(x, y - 1, k["f2"])
    elif f == 4:                                                        # pink and cream squares, small
        for y in range(16):
            for x in range(16):
                q = (x // 8 + y // 8) % 2
                cv.set(x, y, (k["f0"] if q else k["f1"]) if x % 8 != 7 and y % 8 != 7 else k["f2"])
    else:                                                               # boards, nails
        for y in range(16):
            for x in range(16):
                cv.set(x, y, k["f3"] if y % 8 == 7 else k["f0"] if y % 8 == 0 else k["f1"] if (y // 8 + odd) % 2 else k["f2"])
        for y in (0, 8):
            x = 4 if (y == 0) != odd else 12
            cv.rect(x, y, x, y + 7, k["f3"]), cv.set(x - 2, y + 3, k["f3"]), cv.set(x + 2, y + 3, k["f3"])


def face_tile(cv, f, v):
    """a wall seen from the front (16 px high), under its top's edge: plain, and three things that hang there"""
    k = K
    cv.rect(0, 0, 15, 15, k["w1"])
    cv.rect(0, 0, 15, 1, k["t2"]), cv.rect(0, 2, 15, 2, k["w3"])
    if f in (0, 1, 2):                                                  # a papered or plastered wall over a skirting
        if f == 1:
            for x in range(1, 16, 4):
                cv.rect(x, 3, x + 1, 11, k["w0"])
        elif f == 2:
            for x, y in ((3, 5), (11, 5), (7, 9), (15, 9)):
                cv.set(x, y, k["w0"]), cv.set(x - 1, y + 1, k["w0"]), cv.set((x + 1) % 16, y + 1, k["w0"]), cv.set(x, y + 2, k["w0"])
        else:
            cv.rect(0, 3, 15, 4, k["w2"])
            for x, y in ((4, 7), (12, 9), (8, 5)):
                cv.rect(x, y, x + 1, y, k["w0"])
        cv.rect(0, 12, 15, 12, k["w0"]), cv.rect(0, 13, 15, 14, k["w2"]), cv.rect(0, 15, 15, 15, k["w3"])
    elif f == 3:                                                        # a fence
        for x in range(16):
            for y in range(3, 16):
                cv.set(x, y, k["w3"] if x % 5 == 4 or y == 15 else k["w0"] if x % 5 == 0 else k["w2"] if y in (6, 11) else k["w1"])
    elif f == 4:                                                        # bricks
        for y in range(3, 16):
            for x in range(16):
                r = (y - 3) // 4
                cv.set(x, y, k["w3"] if (y - 3) % 4 == 3 or (x + r * 4) % 8 == 7 else k["w0"] if (y - 3) % 4 == 0 else k["w1"] if (x // 8 + r) % 2 else k["w2"])
    else:                                                               # planks
        for y in range(3, 16):
            for x in range(16):
                cv.set(x, y, k["w3"] if y % 4 == 3 else k["w0"] if y % 4 == 0 else k["w1"])
    if v == "a":
        return

    def frame(x0, y0, x1, y1, c):
        cv.rect(x0 - 1, y0 - 1, x1 + 1, y1 + 1, k["w3"]), cv.rect(x0, y0, x1, y1, k["k1"]), cv.rect(x0 + 1, y0 + 1, x1 - 1, y1 - 1, c)
        cv.rect(x0, y0, x1, y0, k["k0"]), cv.rect(x0, y0, x0, y1, k["k0"])
    if f == 0:
        if v == "b":                                                    # a shelf of jars
            cv.rect(0, 11, 15, 12, k["k1"]), cv.rect(0, 11, 15, 11, k["k0"])
            for x, c in ((1, "m1"), (6, "m0"), (11, "k0")):
                cv.rect(x, 5, x + 3, 10, k["w3"]), cv.rect(x, 6, x + 2, 10, k[c]), cv.rect(x, 5, x + 3, 5, k["w0"]), cv.set(x, 7, k["w0"])
        elif v == "c":                                                  # onions on a string
            for x in (4, 10):
                cv.rect(x, 3, x, 5, k["w3"])
                for y in (5, 8):
                    cv.rect(x - 1, y, x + 1, y + 2, k["m1"]), cv.set(x - 1, y, k["m0"])
        else:
            frame(3, 4, 12, 11, k["m0"]), cv.rect(7, 5, 8, 10, k["k1"]), cv.rect(4, 7, 11, 8, k["k1"])
    elif f == 1:
        if v == "b":                                                    # a portrait
            frame(4, 4, 11, 11, k["m1"]), cv.rect(7, 6, 8, 7, k["m0"]), cv.rect(6, 8, 9, 10, k["w3"])
        elif v == "c":                                                  # a lamp
            cv.rect(6, 5, 9, 8, k["m0"]), cv.rect(5, 8, 10, 8, k["k0"]), cv.rect(7, 9, 8, 11, k["k1"])
        else:                                                           # plates on a rail
            for x in (3, 11):
                hs.ellipse(cv, x + 0.5, 7.5, 3, 3, None, flat=k["m0"]), hs.ellipse(cv, x + 0.5, 7.5, 1.6, 1.6, None, flat=k["m1"])
    elif f == 2:
        if v == "b":                                                    # a round clock
            hs.ellipse(cv, 8, 7.5, 4.6, 4.6, None, flat=k["k0"]), hs.ellipse(cv, 8, 7.5, 3.4, 3.4, None, flat=k["m0"])
            cv.rect(7, 5, 7, 7, k["w3"]), cv.rect(8, 7, 9, 7, k["m1"])
        elif v == "c":                                                  # a cuckoo clock
            cv.rect(4, 5, 11, 11, k["k1"]), cv.rect(5, 4, 10, 4, k["k0"]), cv.rect(7, 3, 8, 3, k["k0"]), cv.rect(6, 6, 9, 9, k["m0"]), cv.set(7, 7, k["w3"]), cv.set(8, 8, k["m1"])
            cv.rect(7, 12, 7, 14, k["k0"])
        else:                                                           # a grandfather's pendulum
            cv.rect(4, 3, 11, 14, k["k1"]), cv.rect(5, 4, 10, 13, k["w3"]), cv.rect(7, 4, 7, 10, k["k0"]), cv.rect(6, 10, 9, 12, k["m0"])
    elif f == 3:
        if v == "b":                                                    # flowers before the fence
            for x, c in ((2, "m0"), (7, "k0"), (12, "m0")):
                cv.rect(x, 11, x, 15, k["m1"]), cv.rect(x - 1, 9, x + 1, 10, k[c]), cv.set(x, 8, k[c])
        elif v == "c":                                                  # a bone, nailed
            cv.rect(4, 8, 11, 9, k["k0"])
            for x, y in ((3, 7), (3, 10), (12, 7), (12, 10)):
                cv.set(x, y, k["k0"]), cv.set(x + (1 if x < 8 else -1), y, k["k0"])
        else:                                                           # a bush
            hs.ellipse(cv, 8, 12, 7.6, 4.6, None, flat=k["m1"]), cv.rect(5, 9, 7, 9, k["w0"]), cv.set(11, 11, k["m0"]), cv.set(4, 12, k["m0"])
    elif f == 4:
        if v == "b":                                                    # the oven's mouth
            cv.rect(2, 6, 13, 15, k["w3"]), cv.rect(3, 5, 12, 5, k["w3"]), cv.rect(3, 7, 12, 14, k["m1"])
            cv.rect(4, 11, 11, 14, k["m0"]), cv.rect(6, 9, 7, 10, k["m0"]), cv.rect(9, 10, 9, 10, k["m0"]), cv.rect(5, 13, 10, 14, k["k0"])
        elif v == "c":                                                  # a rolling pin
            cv.rect(3, 7, 12, 9, k["k0"]), cv.rect(3, 9, 12, 9, k["k1"]), cv.rect(1, 8, 2, 8, k["k1"]), cv.rect(13, 8, 14, 8, k["k1"])
        else:                                                           # loaves
            cv.rect(0, 11, 15, 12, k["k1"])
            for x in (1, 8):
                cv.rect(x, 8, x + 5, 10, k["k0"]), cv.rect(x + 1, 7, x + 4, 7, k["k0"]), cv.rect(x, 10, x + 5, 10, k["k1"]), cv.set(x + 2, 8, k["k1"])
    else:
        if v == "b":                                                    # a round window, the moon
            hs.ellipse(cv, 8, 8.5, 5.4, 5.4, None, flat=k["k1"]), hs.ellipse(cv, 8, 8.5, 4.2, 4.2, None, flat=k["w3"])
            hs.ellipse(cv, 8.6, 8, 2.4, 2.4, None, flat=k["m0"]), hs.ellipse(cv, 9.8, 7.2, 1.8, 1.8, None, flat=k["w3"])
        elif v == "c":                                                  # a cobweb
            for i in range(9):
                cv.set(i, 3 + i, k["w0"]), cv.set(i, 3, k["w0"]), cv.set(0, 3 + i, k["w0"])
            for i in range(6):
                cv.set(i, 8 - i, k["w0"]) if i else None
        else:                                                           # an old trunk
            cv.rect(2, 8, 13, 15, k["k1"]), cv.rect(2, 7, 13, 8, k["k0"]), cv.rect(4, 7, 4, 15, k["w3"]), cv.rect(11, 7, 11, 15, k["w3"]), cv.rect(7, 10, 8, 11, k["m0"])


def top_tile(cv, m):
    """a wall from above; m: the sides where there is no wall (1 up, 2 right, 4 down, 8 left)"""
    k = K
    cv.rect(0, 0, 15, 15, k["t1"])
    for i in range(0, 16, 8):
        cv.set(i + 3, 5, k["t2"]), cv.set(i + 6, 12, k["t2"])
    if m & 1:
        cv.rect(0, 0, 15, 0, k["t2"]), cv.rect(0, 1, 15, 2, k["t0"])
    if m & 8:
        cv.rect(0, 0, 0, 15, k["t2"]), cv.rect(1, 1 if m & 1 else 0, 2, 15, k["t0"])
    if m & 2:
        cv.rect(15, 0, 15, 15, k["t2"]), cv.rect(14, 1 if m & 1 else 0, 14, 15, k["t0"])
    if m & 4:
        cv.rect(0, 15, 15, 15, k["t2"]), cv.rect(1 if m & 8 else 0, 14, 14 if m & 2 else 15, 14, k["t0"])


def sign(cv, kind, cx, cy, r, c, dark=None):
    """the colours' signs: 0 a disc, 1 a triangle, 2 a square, 3 a bell"""
    for y in range(16):
        for x in range(16):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            if kind == 0:
                on = math.hypot(dx, dy) <= r
            elif kind == 1:
                on = -r <= dy <= r * 0.8 and abs(dx) <= (dy + r) * 0.62
            elif kind == 2:
                on = max(abs(dx), abs(dy)) <= r * 0.86
            else:
                on = (abs(dx) <= r * 0.62 and -r <= dy <= r * 0.3) or (abs(dx) <= r and r * 0.2 < dy <= r * 0.6) or (abs(dx) < 1.1 and r * 0.5 < dy <= r + 0.6)
            if on:
                cv.set(x, y, c)


def device(cv, name, kind):
    """a plate (up, held down) and a gate (shut, half way, open) with its sign; kind 3: the bell's gate, in gold"""
    floor_tile(cv, 0, "a") if False else cv.rect(0, 0, 15, 15, K["f1"])
    c = DEV[0] if kind < 3 else [GOLD[0], GOLD[1], GOLD[2]]
    iron = IRON if kind < 3 else [BISC[0], GOLD[2], GOLD[3]]
    for x in range(16):
        cv.set(x, 15, K["f3"]), cv.set(15, x, K["f3"]), cv.set(x, 0, K["f0"]), cv.set(0, x, K["f0"])
    if name == "plate":
        cv.rect(1, 2, 14, 14, TOUT), cv.rect(2, 3, 13, 11, c[1]), cv.rect(2, 3, 13, 3, c[0]), cv.rect(2, 3, 2, 11, c[0])
        cv.rect(2, 12, 13, 13, c[2])
        sign(cv, kind, 8, 7.6, 3.4, WHITE)
    elif name == "down":
        cv.rect(1, 3, 14, 14, TOUT), cv.rect(2, 4, 13, 13, c[0]), cv.rect(3, 5, 12, 12, c[1])
        sign(cv, kind, 8, 9, 3.4, WHITE)
    elif name == "open":
        for a, b in ((1, 1), (12, 1), (1, 12), (12, 12)):               # four corners, sunk in the floor
            cv.rect(a, b, a + 2, b + 2, iron[2])
        cv.rect(4, 2, 11, 2, c[2]), cv.rect(4, 13, 11, 13, c[2]), cv.rect(2, 4, 2, 11, c[2]), cv.rect(13, 4, 13, 11, c[2])
        sign(cv, kind, 8, 8, 2.4, K["f2"])
    else:
        h = 0 if name == "shut" else 6
        cv.rect(0, h, 15, 15, TOUT), cv.rect(1, h + 1, 14, h + 4, iron[0]), cv.rect(1, h + 4, 14, h + 4, iron[1])
        for x in range(1, 15):
            for y in range(h + 5, 15):
                cv.set(x, y, c[0] if x == 1 else c[2] if x >= 13 or y == 14 else c[1])
        if name == "shut":
            sign(cv, kind, 7.6, 9.8, 3.4, WHITE)


def gold_tile(cv, name):
    if name in ("shut3", "half3", "open3"):
        device(cv, name[:-1], 3)
        return
    cv.rect(0, 0, 15, 15, K["f1"])
    for x in range(16):
        cv.set(x, 15, K["f3"]), cv.set(15, x, K["f3"]), cv.set(x, 0, K["f0"]), cv.set(0, x, K["f0"])
    if name in ("bell", "rung"):                                        # a desk bell to jump on
        d = 0 if name == "bell" else 2
        cv.rect(1, 11, 14, 14, TOUT), cv.rect(2, 12, 13, 13, GOLD[3])
        for y in range(3 + d, 12):
            r = 5.6 * math.sqrt(max(0, 1 - ((11.5 - y) / (8.5 - d)) ** 2))
            for x in range(16):
                dx = x + 0.5 - 8
                if abs(dx) <= r + 1:
                    cv.set(x, y, TOUT if abs(dx) > r else GOLD[0] if dx < -r * 0.3 and dx > -r * 0.75 else GOLD[2] if dx > r * 0.5 else GOLD[1])
        cv.rect(6, 1 + d, 9, 3 + d, TOUT), cv.rect(7, 2 + d, 8, 3 + d, WHITE)
    elif name in ("biscuit", "crumbling"):
        cv.rect(0, 0, 15, 15, HOLE[1])
        cv.rect(1, 1, 14, 13, BISC[1]), cv.rect(1, 1, 14, 1, BISC[0]), cv.rect(1, 1, 1, 13, BISC[0]), cv.rect(1, 13, 14, 14, BISC[2])
        for i in range(0, 16, 3):
            cv.set(i, 0, BISC[1]), cv.set(0, i, BISC[1]), cv.set(15, i, BISC[2])
        for x in (4, 8, 12):
            for y in (4, 7, 10):
                cv.set(x - 1, y, BISC[2])
        if name == "crumbling":
            for x, y in ((8, 1), (7, 2), (7, 3), (6, 4), (7, 5), (8, 6), (9, 7), (8, 8), (7, 9), (7, 10), (8, 11), (8, 12), (8, 13),
                         (5, 5), (4, 6), (3, 6), (2, 7), (10, 7), (11, 6), (12, 5), (13, 5), (10, 9), (11, 10), (12, 11)):
                cv.set(x, y, HOLE[0])
    elif name == "hole":
        cv.rect(0, 0, 15, 15, HOLE[1]), cv.rect(0, 0, 15, 1, HOLE[0]), cv.rect(0, 0, 1, 15, HOLE[0])
        for x, y in ((0, 0), (1, 0), (0, 1), (15, 0), (14, 0), (0, 15), (15, 15), (0, 14), (6, 0), (15, 9), (9, 15)):
            cv.set(x, y, BISC[1])
    elif name == "basket":
        hs.ellipse(cv, 8, 8.6, 7.6, 6.6, None, flat=TOUT), hs.ellipse(cv, 8, 8.6, 6.7, 5.7, None, flat=BISC[2])
        for x in range(2, 14):
            if x % 3 == 0:
                for y in range(16):
                    if cv.get(x, y) == BISC[2]:
                        cv.set(x, y, GOLD[3])
        hs.ellipse(cv, 8, 8, 5.0, 3.8, None, flat=BISC[0]), hs.ellipse(cv, 8, 8.6, 4.4, 3.0, None, flat=BISC[1])
    elif name == "lane":                                                # where the dog looks: a dotted line, paws
        for x in range(2, 15, 4):
            cv.rect(x, 7, x + 1, 8, WHITE), cv.set(x + 1, 9, K["f3"]), cv.set(x + 2, 8, K["f3"])
    elif name == "burrow":
        hs.ellipse(cv, 8, 8.4, 7.4, 6.6, None, flat=BISC[2]), hs.ellipse(cv, 8, 8.0, 6.8, 6.0, None, flat=BISC[1])
        hs.ellipse(cv, 8, 8.8, 5.4, 4.4, None, flat=HOLE[0]), hs.ellipse(cv, 8, 9.6, 4.9, 3.6, None, flat=HOLE[1])
        cv.set(3, 4, BISC[0]), cv.set(5, 3, BISC[0]), cv.set(9, 2, BISC[0])


def tile(name, cls):
    cv = Canvas(16, 16)
    if cls == "gold":
        gold_tile(cv, name)
    elif cls == "dev":
        device(cv, name[:-1], int(name[-1]))
    elif name[:5] == "floor":
        floor_tile(cv, int(name[5]), name[6])
    elif name[:4] == "face":
        face_tile(cv, int(name[4]), name[5])
    else:
        top_tile(cv, int(name[3:]))
    return cv


def paper(f):
    """a floor's wallpaper, 32x32, three quiet tones (in the first floor's)"""
    cv = Canvas(32, 32)
    b, p, d = PAPER[0]
    cv.rect(0, 0, 31, 31, b)
    for y in range(32):
        for x in range(32):
            u, v = x % 16, y % 16
            if f == 0:                                                  # a gingham
                on = (u < 8) + (v < 8)
                cv.set(x, y, d if on == 0 else p if on == 2 else b)
            elif f == 1:                                                # stripes and lilies
                if x % 16 < 8:
                    cv.set(x, y, p)
                if u in (3, 4) and v % 16 in (4, 5, 6, 7, 8) or (u in (2, 5) and v in (6, 7)) or (u in (1, 6) and v == 5):
                    cv.set(x, y, d)
            elif f == 2:                                                # cogs
                q = math.hypot((x + 16 * (y // 16)) % 32 - 15.5, y % 16 - 7.5)
                cv.set(x, y, p if 3 < q < 6 or (q < 7.6 and ((x // 2 + y // 2) % 3 == 0)) else d if q <= 3 else b)
            elif f == 3:                                                # leaves of a hedge
                q = ((x + 8 * (y // 8 % 2)) % 16 - 7.5) / 8.0
                cv.set(x, y, d if y % 8 == 7 or abs(q) > 0.92 else p if (y % 8) < 3 - abs(q) * 2 else b)
            elif f == 4:                                                # checks and cherries
                cv.set(x, y, p if (x // 16 + y // 16) % 2 else b)
                if math.hypot(u - 5, v - 10) < 2.4 or math.hypot(u - 11, v - 9) < 2.4 or (v in (4, 5, 6) and abs(u - 8) == v - 4):
                    cv.set(x, y, d)
            else:                                                       # stars in the dark
                if (x, y) in ((5, 6), (22, 14), (12, 25), (28, 29)):
                    for dx, dy in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)):
                        cv.set(x + dx, y + dy, p)
                elif y % 16 == 15:
                    cv.set(x, y, d)
    return cv


TILE_COLS = 12


def build_tiles():
    im = Image.new("RGB", (TILE_COLS * 16, (len(TILES) + TILE_COLS - 1) // TILE_COLS * 16), hs.MAGENTA)
    for i, (n, c) in enumerate(TILES):
        im.paste(tile(n, c).image(), (i % TILE_COLS * 16, i // TILE_COLS * 16))
    return im


def build_paper():
    im = Image.new("RGB", (32 * 6, 32))
    for f in range(6):
        im.paste(paper(f).image(), (f * 32, 0))
    return im


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            fr = sprite_frame(name, i)
            assert fr.w == w and fr.h == h, name
            im.paste(fr.image(), (x + i * w, y))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), "tiles/room.png": build_tiles(), "tiles/paper.png": build_paper()}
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
