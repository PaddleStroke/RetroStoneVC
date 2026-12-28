#!/usr/bin/env python3
"""Pinball Pond: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and panorama is drawn here with
games/common/tools/house_style.py, the table over the lines of table.py (what one sees is what the ball touches). The
sheet layout (SPRITES) is shared with build_assets.py.

Writes, in the art folder (default games/pinballpond/art):
  sprites.png        the pill bug (rolled up: the ball), the frogs, the heron, the carp, the flippers, the lilies, the props
  tiles/table.png    the pond's banks, islands and bamboo, 232x512: the table's lines 0 .. 447, then the bank under it
  tiles/bank.png     the bank all around it, a 64x64 pattern
  tiles/water.png    the ripples over the water's gradient, a 64x64 pattern, 4 of them (they move)

    python3 games/pinballpond/tools/make_art.py [--out DIR]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE.
"""
import argparse
import math
import os
import random
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(HERE)
ROOT = os.path.abspath(os.path.join(GAME, "..", ".."))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, "games", "common", "tools"))
import house_style as hs  # noqa: E402
import table as T  # noqa: E402

Canvas = hs.Canvas
SHEET_W, SHEET_H = 256, 384
# name, x, y, w, h, frames, palette group (build_assets.py: OBJ_PAL)
SPRITES = [
    ("ball_v", 0, 0, 16, 16, 8, "hero"),             # rolling up or down the table
    ("ball_h", 128, 0, 16, 16, 8, "hero"),           # ... and across
    ("bug", 0, 16, 32, 32, 3, "hero"),               # the title's, on its feet; waving 2
    ("bug_icon", 128, 16, 16, 16, 1, "hero"),        # the player slots, the results, the balls left
    ("frog", 0, 48, 32, 32, 4, "frog"),              # sitting, blinking, squashed, leaping (gold: another palette)
    ("lily", 128, 48, 24, 24, 4, "lily"),            # a bud on its leaf, half open, open, open and shining
    ("heron_sleep", 0, 80, 32, 48, 1, "heron"),
    ("heron_walk", 64, 80, 32, 48, 2, "heron"),
    ("heron_hit", 192, 80, 32, 48, 1, "heron"),
    ("heron_fly", 0, 128, 48, 32, 2, "heron"),
    ("heron_icon", 224, 80, 16, 16, 1, "heron"),    # a blow it still needs (the score panel)
    ("carp", 96, 128, 48, 32, 2, "carp"),            # waiting, its mouth open
    ("carp_full", 96, 160, 48, 32, 2, "carp"),       # fed: its eyes shut; blowing the ball back
    ("flipper", 0, 192, 56, 32, 3, "props"),         # from rest to level; the two above are these, mirrored
    ("whirl", 64, 232, 32, 32, 3, "water"),
    ("splash", 0, 272, 24, 16, 2, "water"),
    ("bubble", 96, 272, 8, 8, 2, "water"),
    ("berry", 112, 272, 16, 16, 1, "props"),
    ("mushroom", 128, 272, 8, 8, 2, "props"),        # the log's lamps: off, on
    ("firefly", 144, 272, 8, 8, 2, "props"),
    ("arrow", 160, 272, 16, 16, 1, "props"),         # this way: down, or up (mirrored)
    ("chevron", 192, 272, 8, 8, 2, "props"),         # the launch's strength: off, on
    ("pip", 208, 272, 8, 8, 2, "lily"),              # a lily in the score panel: closed, open
    ("hand", 0, 288, 16, 16, 2, "props"),            # "press here"
    ("num", 32, 288, 8, 16, 12, "props"),            # + 0 .. 9 x, gold: the points, the multiplier
    ("froglet", 80, 304, 16, 16, 2, "frog"),         # in the side lanes: sitting; throwing the ball up
    ("sling", 144, 288, 24, 56, 1, "props"),         # the kicking band, thrown out (at rest it is the table's)
    ("feather", 176, 288, 8, 8, 1, "heron"),
    ("leaf", 0, 304, 64, 32, 1, "lily"),             # the title's big leaf
    ("dpad", 64, 304, 16, 16, 1, "props"),           # left (its left arm lit)
]
TABLE = ("tiles/table.png", T.W, 512)
BANK = ("tiles/bank.png", 64, 64)
WATER = ("tiles/water.png", 256, 64)

# ---- the colours ---------------------------------------------------------------------------------------------------------
INK = (30, 18, 48)
WHITE = (255, 255, 255)
SHELL = [(255, 196, 150), (244, 92, 58), (196, 46, 56), (132, 24, 58)]           # the bug's plates: the player's hue
CREAM = [(255, 250, 230), (244, 222, 184), (206, 172, 146), (150, 116, 112)]
FROG = [(214, 246, 112), (124, 206, 66), (58, 152, 64), (28, 100, 66)]
F_OUT = (16, 52, 50)
PINK = [(255, 226, 240), (255, 156, 200), (232, 92, 156), (164, 48, 120)]
LEAF = [(156, 226, 120), (84, 178, 92), (44, 128, 84), (24, 84, 72)]
HERON = [(236, 244, 252), (176, 196, 222), (112, 134, 178), (66, 80, 128)]
H_OUT = (32, 30, 66)
BEAK = [(255, 214, 96), (240, 158, 48), (184, 100, 36)]
KOI = [(255, 206, 130), (252, 140, 48), (216, 84, 36), (146, 44, 44)]
GOLD = [(255, 244, 170), (252, 208, 74), (214, 146, 40), (148, 88, 36)]
WOOD = [(242, 196, 124), (204, 142, 78), (150, 94, 56), (96, 56, 46)]
W_OUT = (44, 24, 36)
SLATE = [(172, 190, 206), (78, 104, 128)]
BAMBOO = [(236, 244, 150), (186, 212, 92), (120, 164, 68), (62, 106, 58)]
RED = [(255, 150, 150), (240, 64, 84), (180, 30, 72), (112, 18, 62)]
GRASS = [(150, 206, 92), (104, 172, 76), (74, 140, 70), (48, 106, 64)]
EARTH = [(222, 190, 132), (168, 124, 84), (112, 78, 64)]
SHORE = (30, 46, 50)
SHADE = (24, 86, 116)
FOAM = [(214, 246, 250), (140, 214, 232), (84, 170, 206), (44, 120, 172)]


# ---- the ball: a pill bug rolled up, turning ---------------------------------------------------------------------------------
def ball(f, across):
    cv = Canvas(16, 16)
    turn = 2 * math.pi * f / 8
    for y in range(16):
        for x in range(16):
            u, v = (x + 0.5 - 8) / 6.1, (y + 0.5 - 8) / 6.1
            r = u * u + v * v
            if r > 1:
                continue
            z = math.sqrt(1 - r)
            a, side = (v, u) if not across else (u, v)
            k = (math.atan2(a, z) + turn) / (2 * math.pi) * 8 % 8                # 8 plates around it
            nd = -(u * -0.62 + v * -0.78) * -1
            i = 0 if nd > 0.62 else 1 if nd > -0.1 else 2 if nd > -0.62 else 3
            c = SHELL[i]
            if k % 1 < 0.22:                                                    # the seams
                c = SHELL[min(3, i + 1)]
            if int(k) == 0 and abs(side) < 0.62:                                # its face, once a turn
                c = CREAM[min(3, i)]
                if 0.3 < k < 0.9 and 0.18 < abs(side) < 0.5:
                    c = INK
            elif int(k) == 4 and abs(side) < 0.3:                               # its pale belly line
                c = CREAM[min(3, i + 1)]
            cv.set(x, y, c)
    cv.set(5, 4, WHITE), cv.set(6, 4, WHITE), cv.set(5, 5, WHITE)
    cv.outline(INK)
    return cv


def bug(f):
    """Pip on its feet: a domed back of plates, a round head, two feelers, a wave of the hand (frames 2, 3)."""
    cv = Canvas(32, 32)
    b = f % 2
    for x in (8, 13, 18):                                                       # feet
        hs.capsule(cv, x, 25, x - 1 + (b if x == 13 else 0), 28, 1.4, CREAM)
    hs.ellipse(cv, 14, 19 + b * 0.5, 10.5, 8.8, SHELL)
    for k in range(4):                                                          # the plates' edges
        cx = 7 + k * 4.4
        for y in range(8, 30):
            d = (y - 19) / 9.0
            if abs(d) < 1:
                x = int(cx - 3 * d * d)
                if cv.get(x, y) in SHELL:
                    cv.set(x, y, SHELL[min(3, SHELL.index(cv.get(x, y)) + 1)])
    hs.ellipse(cv, 23, 16 + b, 6, 6.2, CREAM)
    for s, x in ((-1, 21), (1, 26)):
        hs.capsule(cv, x, 11 + b, x + s * 2 + 1, 5 + b, 0.7, CREAM, flat=SHELL[2])
        cv.rect(x + s * 2, 4 + b, x + s * 2 + 1, 5 + b, SHELL[1])
    for x in (21, 25):
        cv.rect(x, 14 + b, x + 1, 17 + b, INK), cv.set(x, 14 + b, WHITE)
    cv.set(22, 19 + b, INK), cv.set(23, 20 + b, INK), cv.set(24, 20 + b, INK), cv.set(25, 19 + b, INK)
    cv.set(20, 18 + b, RED[0]), cv.set(27, 18 + b, RED[0])
    if f >= 2:                                                                  # a wave, in front of it
        hs.capsule(cv, 24, 25, 29, 22 - (f - 2) * 4, 1.4, CREAM, flat=CREAM[1])
    else:
        hs.capsule(cv, 20, 25, 23, 26, 1.4, CREAM)
    cv.outline(INK)
    return cv


def bug_icon():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 9, 6.4, 5.8, SHELL)
    hs.ellipse(cv, 8, 10.4, 4.6, 3.9, CREAM)
    for x in (5, 9):
        cv.rect(x, 9, x + 1, 11, INK), cv.set(x, 9, WHITE)
    cv.set(4, 2, SHELL[1]), cv.set(5, 3, SHELL[2]), cv.set(11, 2, SHELL[1]), cv.set(10, 3, SHELL[2])
    cv.outline(INK)
    return cv


# ---- the frogs -------------------------------------------------------------------------------------------------------------
def frog(f):
    """From above and in front, round as its bumper: radius 12 around (16, 16)."""
    cv = Canvas(32, 32)
    sx, sy, dy = ((1, 1, 0), (1, 1, 0), (1.16, 0.84, 2), (0.96, 1.08, -2))[f]
    for s in (-1, 1):                                                           # the hind legs
        hs.ellipse(cv, 16 + s * 9.5 * sx, 21 + dy, 4.6, 4.6 if f != 3 else 6, FROG)
        hs.ellipse(cv, 16 + s * 6.5 * sx, 26.6 + dy + (2 if f == 3 else 0), 3.2, 1.8, FROG)
    hs.ellipse(cv, 16, 16.8 + dy, 10.6 * sx, 9.6 * sy, FROG)
    hs.ellipse(cv, 16, 21.4 + dy, 7.0 * sx, 4.6 * sy, CREAM, flat=CREAM[0])
    for s in (-1, 1):                                                           # the eyes, on top
        ex, ey = 16 + s * 6.2 * sx, 9.4 + dy + (1.4 if f == 2 else 0)
        hs.ellipse(cv, ex, ey, 4.2, 4.2, FROG)
        x0, y0 = int(ex) - 1, int(ey) - 1
        if f == 1 or f == 2:
            cv.rect(x0 - 1, y0 + 1, x0 + 2, y0 + 1, F_OUT)
            if f == 2:
                cv.set(x0 - 1 if s > 0 else x0 + 2, y0, F_OUT), cv.set(x0 - 1 if s > 0 else x0 + 2, y0 + 2, F_OUT)
        else:
            cv.rect(x0 - 1, y0 - 1, x0 + 2, y0 + 2, WHITE)
            cv.rect(x0, y0, x0 + 1, y0 + 2, F_OUT)
            cv.set(x0, y0, WHITE)
    y0 = int(17 + dy)
    if f in (0, 1):
        for x, y in ((10, 0), (11, 1), (12, 1), (13, 2), (14, 2), (15, 2), (16, 2), (17, 2), (18, 2), (19, 1), (20, 1), (21, 0)):
            cv.set(x, y0 + y, F_OUT)
    else:                                                                       # croak
        hs.ellipse(cv, 16, y0 + 1.6, 5.4, 2.8, RED, flat=RED[2])
        cv.rect(13, y0 + 2, 18, y0 + 3, RED[0])
    cv.set(9, y0 - 1, PINK[1]), cv.set(8, y0 - 1, PINK[1]), cv.set(22, y0 - 1, PINK[1]), cv.set(23, y0 - 1, PINK[1])
    cv.outline(F_OUT)
    return cv


# ---- the lilies --------------------------------------------------------------------------------------------------------------
def leaf_disc(cv, cx, cy, rx, ry, notch=0.35):
    for y in range(cv.h):
        for x in range(cv.w):
            u, v = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            r = math.hypot(u, v)
            a = math.atan2(v, u) - 1.1
            a = (a + math.pi) % (2 * math.pi) - math.pi
            if r > 1 or (abs(a) < notch and r > 0.15):
                continue
            c = LEAF[1] if r < 0.86 else LEAF[2]
            if (a * 9 / (2 * math.pi)) % 1.0 < 0.14 and r > 0.2:
                c = LEAF[2]
            if r > 0.86 and u + v < -0.4:
                c = LEAF[0]
            cv.set(x, y, c)


def lily(f):
    cv = Canvas(24, 24)
    leaf_disc(cv, 12, 12, 10.6, 10.2)
    if f == 0:
        hs.ellipse(cv, 12, 12, 3.2, 4.2, PINK)
        cv.rect(9, 14, 14, 15, LEAF[2])
    else:
        n, r1, r0 = ((5, 5.4, 2.4), (8, 8.6, 3.0), (8, 9.4, 3.4))[f - 1]
        for ring, (r, shift) in enumerate(((r1, 0), (r1 * 0.62, 0.5))):
            for k in range(n):
                a = 2 * math.pi * (k + shift) / n - math.pi / 2
                hs.capsule(cv, 12 + math.cos(a) * r0 * 0.6, 12 + math.sin(a) * r0 * 0.6, 12 + math.cos(a) * (r - 1.8),
                           12 + math.sin(a) * (r - 1.8), 1.9, PINK, flat=(PINK[2] if ring == 0 and k % 2 else PINK[1]) if ring == 0 else
                           (PINK[0] if f < 3 or k % 2 else WHITE))
        hs.ellipse(cv, 12, 12, 2.4, 2.4, GOLD, flat=GOLD[1])
        cv.set(11, 11, GOLD[0]), cv.set(12, 11, GOLD[0])
    cv.outline((20, 48, 66))
    return cv


def pip(f):
    cv = Canvas(8, 8)
    if f == 0:
        hs.ellipse(cv, 4, 4, 2.4, 2.4, LEAF, flat=LEAF[3])
        cv.set(3, 3, LEAF[2])
    else:
        for x, y in ((3, 1), (4, 1), (1, 3), (1, 4), (6, 3), (6, 4), (3, 6), (4, 6)):
            cv.set(x, y, PINK[1])
        cv.rect(2, 2, 5, 5, PINK[0]), cv.rect(3, 3, 4, 4, GOLD[1])
    cv.outline((20, 48, 66))
    return cv


def big_leaf():
    cv = Canvas(64, 32)
    leaf_disc(cv, 32, 14, 30, 12, 0.18)
    top = [row[:] for row in cv.p]
    for y in range(31, 2, -1):                                                  # its thickness
        for x in range(64):
            if cv.p[y][x] is None and top[y - 3][x] is not None:
                cv.p[y][x] = LEAF[3]
    cv.outline((20, 48, 66))
    return cv


# ---- the heron ------------------------------------------------------------------------------------------------------------------
def heron(kind, f=0):
    cv = Canvas(32, 48)
    legs = {"sleep": ((16, 0),), "walk": (((12, 0), (19, 3)), ((19, 0), (12, 3)))[f],
            "hit": ((11, 0), (21, 0))}[kind]
    for x, up in legs:
        hs.capsule(cv, 16 + (x - 16) * 0.4, 33, x, 44 - up, 0.8, BEAK, flat=BEAK[1])
        cv.rect(x - 2, 45 - up, x + 2, 45 - up, BEAK[2])
    if kind == "sleep":                                                         # hunched, its head on its back
        hs.ellipse(cv, 16, 27 + f * 0.6, 9.6, 9.4, HERON)
        hs.ellipse(cv, 19, 29 + f * 0.6, 6.4, 6.4, HERON, flat=HERON[2])
        for k in range(3):
            hs.capsule(cv, 16 + k * 2, 29 + k * 2, 24, 33 + k, 0.8, HERON, flat=HERON[3])
        hs.ellipse(cv, 13, 17 + f, 5.4, 4.8, HERON, flat=HERON[0])
        cv.rect(9, 17 + f, 12, 17 + f, H_OUT)                                    # the shut eye
        hs.capsule(cv, 9, 20 + f, 10, 28 + f, 1.2, BEAK, flat=BEAK[1])            # its beak on its breast
        hs.capsule(cv, 15, 13 + f, 22, 15 + f, 0.9, HERON, flat=HERON[3])
    else:
        b = f % 2 if kind == "walk" else 0
        hs.ellipse(cv, 17, 27 + b, 9.0, 7.6, HERON)
        hs.ellipse(cv, 19.5, 27 + b, 6.6, 5.4, HERON, flat=HERON[2])
        for k in range(3):
            hs.capsule(cv, 17 + k * 2, 28 + k + b, 27, 30 + k + b, 0.8, HERON, flat=HERON[3])
        nx = 10 if kind == "walk" else 13
        hs.capsule(cv, 12, 24 + b, nx, 17 + b, 2.2, HERON, flat=HERON[0])
        hs.capsule(cv, nx, 17 + b, 12, 10 + b, 2.0, HERON, flat=HERON[0])
        hs.ellipse(cv, 12, 8 + b, 4.6, 4.0, HERON, flat=HERON[0])
        hs.capsule(cv, 13, 5 + b, 21, 6 + b, 0.9, HERON, flat=HERON[3])           # its crest
        if kind == "hit":
            hs.capsule(cv, 9, 7, 2, 3, 0.9, BEAK, flat=BEAK[0]), hs.capsule(cv, 9, 10, 3, 13, 0.9, BEAK, flat=BEAK[1])
            for k in range(3):
                cv.set(10 + k, 6 + k, H_OUT), cv.set(12 - k, 6 + k, H_OUT)
            for s in (-1, 1):                                                   # its wings thrown up
                hs.capsule(cv, 17 + s * 6, 24, 17 + s * 13, 15, 2.2, HERON)
        else:
            hs.capsule(cv, 8, 9 + b, 1, 12 + b, 1.0, BEAK, flat=BEAK[1])
            cv.rect(9, 6 + b, 11, 8 + b, GOLD[0]), cv.set(9, 7 + b, H_OUT), cv.set(10, 7 + b, H_OUT)
            cv.rect(8, 5 + b, 11, 5 + b, H_OUT)                                  # an angry brow
    cv.outline(H_OUT)
    return cv


def heron_fly(f):
    cv = Canvas(48, 32)
    hs.capsule(cv, 30, 19, 44, 24, 0.8, BEAK, flat=BEAK[1])
    hs.ellipse(cv, 24, 16, 9, 5.4, HERON)
    hs.capsule(cv, 17, 14, 10, 10, 2.2, HERON, flat=HERON[0])
    hs.ellipse(cv, 9, 8, 4, 3.6, HERON, flat=HERON[0])
    hs.capsule(cv, 6, 9, 1, 11, 1.0, BEAK, flat=BEAK[1])
    cv.rect(7, 7, 8, 8, H_OUT)
    y1 = 3 if f == 0 else 28
    for k in range(5):
        hs.capsule(cv, 22 + k, 15, 20 + k * 5, y1 + (k * 1.6 if f == 0 else -k * 1.6), 2.0, HERON, flat=HERON[1 if k < 2 else 2 if k < 4 else 3])
    cv.outline(H_OUT)
    return cv


def feather():
    cv = Canvas(8, 8)
    for k in range(5):
        cv.set(1 + k, 5 - k, HERON[0]), cv.set(2 + k, 5 - k, HERON[1])
    cv.outline(H_OUT)
    return cv


# ---- the carp ---------------------------------------------------------------------------------------------------------------------
def carp(kind):
    """Its head, coming up out of the water at the bottom of the table."""
    cv = Canvas(48, 32)
    for s in (-1, 1):                                                           # the fins
        hs.capsule(cv, 24 + s * 15, 22, 24 + s * 21, 17 if kind != "full" else 24, 2.6, KOI, flat=KOI[1])
        hs.capsule(cv, 24 + s * 15, 25, 24 + s * 21, 24, 2.2, KOI, flat=KOI[2])
    ry = 13 if kind != "open" else 14
    hs.ellipse(cv, 24, 20, 16.5, ry, KOI)
    for y in range(4, 32):                                                      # a white blaze, koi patches
        for x in range(48):
            c = cv.get(x, y)
            if c not in KOI:
                continue
            u, v = (x - 24) / 16.0, (y - 20) / 13.0
            if abs(u) < 0.24 + 0.1 * math.sin(v * 5) or v > 0.45 + 0.1 * math.sin(u * 6):
                cv.set(x, y, WHITE if KOI.index(c) < 2 else CREAM[1])
    ey = 13
    for s in (-1, 1):
        x0 = 24 + s * 10
        if kind == "full":
            for k in range(-2, 3):
                cv.set(x0 + k, ey + abs(k) // 2 + (1 if abs(k) == 2 else 0), W_OUT), cv.set(x0 + k, ey + 1 + abs(k) // 2 + (1 if abs(k) == 2 else 0), W_OUT)
            cv.rect(x0 - 1 + s * 2, ey + 6, x0 + 1 + s * 2, ey + 7, RED[0])
        else:
            hs.ellipse(cv, x0 + 0.5, ey + 0.5, 3.6, 3.8, CREAM, flat=WHITE)
            cv.rect(x0 - (1 if s > 0 else 0), ey - 1, x0 + (0 if s > 0 else 1), ey + 2, W_OUT)
            if kind == "open":
                cv.rect(x0 - 3, ey - 4, x0 + 3, ey - 3, KOI[2])
    if kind == "open":
        hs.ellipse(cv, 24, 21, 9.4, 8.2, KOI, flat=RED[1]), hs.ellipse(cv, 24, 21.4, 7.8, 6.6, KOI, flat=RED[3])
        hs.ellipse(cv, 24, 25, 4.4, 2.4, KOI, flat=RED[0])
    elif kind == "blow":
        hs.ellipse(cv, 24, 19, 4.6, 4.6, KOI, flat=KOI[0]), hs.ellipse(cv, 24, 18.6, 2.6, 2.8, KOI, flat=RED[3])
    elif kind == "full":
        for k in range(-4, 5):
            cv.set(24 + k, 23 - abs(k) // 2, W_OUT)
    else:
        for k in range(-5, 6):
            cv.set(24 + k, 22 + (1 if abs(k) > 3 else 0), W_OUT)
    for s in (-1, 1):                                                           # the barbels
        cv.rect(24 + s * 12, 25, 24 + s * 12, 28, KOI[3])
    for y in range(29, 32):                                                     # the water around it
        for x in range(48):
            if cv.get(x, y) is not None:
                cv.p[y][x] = None
    cv.outline(W_OUT)
    return cv


# ---- the flippers: bamboo paddles with a red rubber, 5 of their 49 positions -----------------------------------------------
FLIP_CELL = (56, 32)
FLIP_OY = (7, 10, 16)           # the pivot's line in the cell; its column is 8


def flipper(k):
    cv = Canvas(*FLIP_CELL)
    a = math.radians(T.FLIP_REST + (T.FLIP_UP - T.FLIP_REST) * k / 4)
    ox, oy = 8.0, float(FLIP_OY[k])
    ux, uy = math.cos(a), math.sin(a)
    for y in range(cv.h):
        for x in range(cv.w):
            px, py = x + 0.5 - ox, y + 0.5 - oy
            t = max(0.0, min(T.FLIP_L, px * ux + py * uy))
            r = T.FLIP_R0 + (T.FLIP_R1 - T.FLIP_R0) * t / T.FLIP_L
            d = math.hypot(px - t * ux, py - t * uy)
            up = abs(px * uy - py * ux)
            if d > r:
                continue
            c = GOLD[0] if up < r * 0.3 else GOLD[1]
            if d > r - 1.5:
                c = RED[1] if d < r - 0.7 else RED[2]
            cv.set(x, y, c)
    hs.ellipse(cv, ox, oy, 2.4, 2.4, CREAM, flat=CREAM[0]), cv.set(int(ox), int(oy), GOLD[2])
    cv.outline(W_OUT)
    return cv


def sling():
    """The left one's band as it kicks, from (46, 318) to (65, 366): the cell's (0, 0) is table (42, 314)."""
    cv = Canvas(24, 56)
    ax, ay, bx, by = 4, 4, 23, 52
    nx, ny = 48 / 51.6, -19 / 51.6
    pts = [(ax + nx * 2, ay + ny * 2), (ax + (bx - ax) * 0.5 + nx * 7, ay + (by - ay) * 0.5 + ny * 7), (bx + nx * 2, by + ny * 2)]
    for a, b in zip(pts, pts[1:]):
        hs.capsule(cv, a[0], a[1], b[0], b[1], 1.6, RED, flat=RED[0])
    cv.outline(W_OUT)
    return cv


# ---- the props -----------------------------------------------------------------------------------------------------------------------
def whirl(f):
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            u, v = x + 0.5 - 16, y + 0.5 - 16
            r = math.hypot(u, v)
            if r > 15:
                continue
            k = (math.atan2(v, u) / (2 * math.pi) * 3 + r * 0.16 + f / 3) % 1.0
            c = FOAM[0] if k < 0.16 else FOAM[1] if k < 0.4 else FOAM[3] if k < 0.72 else (24, 72, 132)
            if r < 4.6:
                c = (12, 28, 72)
            elif r > 13 and k >= 0.4:
                continue
            cv.set(x, y, c)
    return cv


def heron_icon():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 9, 8, 4.6, 4.2, HERON, flat=HERON[0])
    hs.capsule(cv, 9, 12, 11, 15, 1.6, HERON, flat=HERON[1])
    hs.capsule(cv, 10, 4, 14, 5, 0.9, HERON, flat=HERON[3])
    hs.capsule(cv, 5, 9, 1, 11, 0.9, BEAK, flat=BEAK[1])
    cv.rect(6, 7, 8, 8, GOLD[0]), cv.set(7, 8, H_OUT), cv.rect(5, 6, 9, 6, H_OUT)
    cv.outline(H_OUT)
    return cv


def splash(f):
    f *= 2
    cv = Canvas(24, 16)
    r = (4, 7, 9.5, 11)[f]
    for y in range(16):
        for x in range(24):
            d = math.hypot((x + 0.5 - 12), (y + 0.5 - 9) * 1.9)
            if abs(d - r) < (1.6, 1.3, 1.0, 0.7)[f] and (f < 3 or hs.checker(x, y)):
                cv.set(x, y, FOAM[0] if f < 2 else FOAM[1])
    for k, (dx, h) in enumerate(((-5, 4), (0, 7), (5, 4))):
        if f in (1, 2):
            y = 8 - h + (f - 1) * 3
            cv.rect(12 + dx, y, 12 + dx, y + 1, FOAM[0])
    return cv


def bubble(f):
    cv = Canvas(8, 8)
    r = (3.2, 2.0)[f]
    for y in range(8):
        for x in range(8):
            d = math.hypot(x + 0.5 - 4, y + 0.5 - 4)
            if d <= r:
                cv.set(x, y, FOAM[1] if d > r - 1.1 else FOAM[2])
    cv.set(3, 3, WHITE)
    return cv


def berry():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 8.6, 5.6, 5.4, RED)
    cv.set(5, 6, WHITE), cv.set(6, 5, WHITE)
    for x, y in ((8, 2), (8, 3), (6, 3), (10, 3), (7, 3), (9, 3)):
        cv.set(x, y, BAMBOO[2])
    cv.outline(W_OUT)
    return cv


def mushroom(f):
    cv = Canvas(8, 8)
    cap = GOLD if f else [SLATE[0], SLATE[0], SLATE[1]]
    cv.rect(3, 4, 4, 6, CREAM[0] if f else SLATE[0])
    cv.rect(1, 3, 6, 4, cap[1 if f else 2]), cv.rect(2, 2, 5, 2, cap[0 if f else 2])
    cv.set(2, 3, WHITE if f else cap[1])
    cv.outline(W_OUT)
    return cv


def firefly(f):
    cv = Canvas(8, 8)
    cv.rect(3, 3, 4, 4, WHITE)
    for x, y in ((3, 2), (4, 2), (3, 5), (4, 5), (2, 3), (2, 4), (5, 3), (5, 4)):
        cv.set(x, y, GOLD[0])
    if f:
        for x, y in ((3, 0), (4, 7), (0, 4), (7, 3), (1, 1), (6, 6), (1, 6), (6, 1)):
            cv.set(x, y, GOLD[1])
    return cv


def arrow():
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            u, v = x + 0.5 - 8, y + 0.5 - 8
            if (abs(u) <= 2.2 and -6 <= v <= 1) or (0 <= v <= 6 and abs(u) <= 6 - v):
                cv.set(x, y, GOLD[0] if u < -0.5 else GOLD[1])
    cv.outline(W_OUT)
    return cv


def chevron(f):
    cv = Canvas(8, 8)
    r = GOLD if f else [SLATE[0]] * 2
    for k in range(4):
        cv.rect(3 - k, 2 + k, 3 - k, 3 + k, r[0]), cv.rect(4 + k, 2 + k, 4 + k, 3 + k, r[1])
    return cv


def hand(f):
    cv = Canvas(16, 16)
    y = f
    cv.rect(6, 1 + y, 8, 9 + y, CREAM[0]), cv.rect(9, 6 + y, 13, 12, CREAM[0]), cv.rect(4, 8 + y, 12, 13, CREAM[0])
    cv.rect(2, 7 + y, 4, 10 + y, CREAM[0]), cv.rect(5, 14, 11, 14, CREAM[1]), cv.rect(12, 8 + y, 13, 12, CREAM[1])
    for x in (9, 11):
        cv.rect(x, 7 + y, x, 9 + y, CREAM[2])
    if f:
        cv.set(3, 1, GOLD[0]), cv.set(11, 1, GOLD[0]), cv.set(2, 3, GOLD[0]), cv.set(12, 3, GOLD[0])
    cv.outline(W_OUT)
    return cv


NUM = {"+": ["     ", "     ", "  #  ", "  #  ", "#####", "  #  ", "  #  ", "     "],
       "x": ["     ", "     ", "#   #", " # # ", "  #  ", " # # ", "#   #", "     "],
       "0": [" ### ", "#   #", "#   #", "#   #", "#   #", "#   #", "#   #", " ### "], "1": ["  #  ", " ##  ", "  #  ", "  #  ", "  #  ", "  #  ", "  #  ", " ### "],
       "2": [" ### ", "#   #", "    #", "   # ", "  #  ", " #   ", "#    ", "#####"], "3": [" ### ", "#   #", "    #", "  ## ", "    #", "    #", "#   #", " ### "],
       "4": ["   # ", "  ## ", " # # ", "#  # ", "#####", "   # ", "   # ", "   # "], "5": ["#####", "#    ", "#### ", "    #", "    #", "    #", "#   #", " ### "],
       "6": [" ### ", "#   #", "#    ", "#### ", "#   #", "#   #", "#   #", " ### "], "7": ["#####", "    #", "   # ", "   # ", "  #  ", "  #  ", "  #  ", "  #  "],
       "8": [" ### ", "#   #", "#   #", " ### ", "#   #", "#   #", "#   #", " ### "], "9": [" ### ", "#   #", "#   #", "#   #", " ####", "    #", "#   #", " ### "]}


def num(k):
    cv = Canvas(8, 16)
    for y, row in enumerate(NUM["+0123456789x"[k]]):
        for x, ch in enumerate(row):
            if ch == "#":
                cv.set(1 + x, 4 + y, GOLD[0] if y < 4 else GOLD[1])
    cv.outline(W_OUT, True)
    return cv


def froglet(f):
    """A small frog, seen as the big ones are: it fills a side lane."""
    cv = Canvas(16, 16)
    dy = -1 if f else 1
    for s in (-1, 1):
        hs.ellipse(cv, 8 + s * 4.6, 11.4 + dy, 2.6, 2.4 if f == 0 else 3.4, FROG)
    hs.ellipse(cv, 8, 9.2 + dy, 5.4, 4.6, FROG)
    hs.ellipse(cv, 8, 11.6 + dy, 3.6, 2.2, CREAM, flat=CREAM[0])
    for s in (-1, 1):
        hs.ellipse(cv, 8 + s * 3.4, 4.6 + dy, 2.3, 2.3, FROG)
        x0 = 4 if s < 0 else 10
        cv.rect(x0, 4 + dy, x0 + 1, 5 + dy, WHITE)
        cv.set(x0 + (s < 0), 5 + dy, F_OUT), cv.set(x0 + (s < 0), 4 + dy, F_OUT)
    if f:
        cv.rect(6, 9 + dy, 9, 10 + dy, RED[1])
    else:
        cv.rect(6, 9 + dy, 9, 9 + dy, F_OUT)
    cv.outline(F_OUT)
    return cv


def dpad():
    cv = Canvas(16, 16)
    g = [WHITE, SLATE[0]]
    cv.rect(6, 2, 9, 13, g[1]), cv.rect(2, 6, 13, 9, g[1]), cv.rect(6, 2, 9, 2, g[0])
    cv.rect(2, 6, 6, 9, GOLD[1])
    cv.outline(W_OUT)
    return cv


# ---- the table -------------------------------------------------------------------------------------------------------------------------
def grass_at(x, y):
    """The bank's pattern: it comes again every 32 px across, 64 down."""
    r = random.Random((x // 4 % 8) * 131 + (y // 4 % 16) * 7919)
    k, gx, gy = r.random(), x % 4, y % 4
    if k < 0.20 and gx in (1, 2) and gy < 3:
        return GRASS[1]
    if 0.3 < k < 0.36 and ((gx == 0 and gy < 2) or (gx == 2 and gy < 2) or (gx == 1 and gy == 2)):
        return GRASS[0]
    if k > 0.90 and gy == 2:
        return GRASS[3]
    return GRASS[2]


def shape_mask():
    """What is water: the field, the lane, the carp's pool; True = land."""
    im = Image.new("L", (T.W * 4, 512 * 4), 255)
    d = ImageDraw.Draw(im)

    def poly(pts, v):
        d.polygon([(x * 4, y * 4) for x, y in pts], fill=v)
    poly(T.LEFT_SIDE + [(138, 6)] + T.ARCH_GATE[::-1] + T.ARCH_SOLID[::-1] + T.RIGHT_SIDE, 0)
    poly(T.OUTER + T.LANE_WALL[::-1] + T.ARCH_GATE + [(138, 6)], 0)
    poly([(66, 440), (150, 440), (146, 452), (134, 460), (82, 460), (70, 452)], 0)
    poly(T.ISLAND_L, 255), poly(T.ISLAND_R, 255)
    im = im.resize((T.W, 512), Image.BOX)
    px = im.load()
    return [[px[x, y] >= 128 for x in range(T.W)] for y in range(512)]


def table():
    cv = Canvas(T.W, 512)
    land = shape_mask()

    def is_land(x, y):
        return land[y][x] if 0 <= x < T.W and 0 <= y < 512 else True

    def depth(x, y):                                                            # how far inland, up to 7
        for r in range(1, 7):
            for dx in range(-r, r + 1):
                for dy in range(-r, r + 1):
                    if dx * dx + dy * dy <= r * r and not is_land(x + dx, y + dy):
                        return r
        return 7
    for y in range(512):
        for x in range(T.W):
            if is_land(x, y):
                k = depth(x, y)
                lit = not is_land(x + 2, y + 2) or not is_land(x, y + 2)        # the bank's face, seen from below
                if k == 1:
                    c = SHORE
                elif k == 2:
                    c = EARTH[1] if lit else EARTH[0]
                elif k == 3:
                    c = EARTH[2] if lit else GRASS[0]
                elif k == 4:
                    c = GRASS[1]
                else:
                    c = grass_at(x, y)
                cv.set(x, y, c)
            elif is_land(x - 2, y - 2) or is_land(x, y - 3) or is_land(x - 1, y - 1):
                cv.set(x, y, SHADE)                                             # its shadow on the water
    # a few flowers on the islands
    r = random.Random(4)
    for x0, y0 in ((46, 150), (36, 130), (168, 150), (178, 130)):
        c = r.choice((PINK[1], GOLD[1], WHITE))
        for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1)):
            cv.set(x0 + dx, y0 + dy, c)
        cv.set(x0, y0, GOLD[2] if c != GOLD[1] else WHITE)
    # the hollow log: its end, a dark hole, on the left island
    for y in range(178, 210):
        for x in range(38, 80):
            u = (x + 0.5 - 58) / 17.5
            if abs(u) <= 1 and is_land(x, y):
                cv.set(x, y, WOOD[1] if u < -0.3 else WOOD[2] if u < 0.6 else WOOD[3])
                if (x * 3 + y // 5) % 7 == 0:
                    cv.set(x, y, WOOD[3])
    for y in range(184, 212):
        for x in range(38, 80):
            d = math.hypot((x + 0.5 - 58) / 13.8, (y + 0.5 - 197) / 8.6)
            if d <= 0.82 or (y > 197 and not is_land(x, y) and abs(x + 0.5 - 58) < 13 and y < 201):
                cv.set(x, y, (34, 20, 40) if y < 199 else (28, 40, 70))
            elif d <= 1 and y < 199:
                cv.set(x, y, WOOD[0])
    # the berry bush on the right island: round tufts of leaves, light at their top left
    tufts = [(151, 189), (168, 183), (159, 184), (177, 189), (181, 198), (152, 196), (162, 191), (171, 194), (180, 206), (161, 199), (171, 202)]
    for bx, by in tufts:
        for y in range(by - 7, by + 8):
            for x in range(bx - 7, bx + 8):
                r2 = math.hypot(x - bx, y - by)
                if r2 > 6.4 or not is_land(x, y) or cv.get(x, y) == SHORE:
                    continue
                k = (x - bx) + (y - by)
                cv.set(x, y, LEAF[3] if r2 > 5.6 and k > -2 else LEAF[0] if k < -5 and (x + y) % 2 else LEAF[1] if k < 0 else LEAF[2])
    # bamboo: the rails, the guides; the slings' rafts
    for a, b in T.RAILS:
        cane(cv, a, b, 2.0)
    for m in (lambda p: p, T.mx):
        g = [m(p) for p in T.GUIDE]
        cane(cv, g[1], g[2], 2.0), cane(cv, g[0], g[1], 2.0)
        s = [m(p) for p in T.SLING]
        raft(cv, s, (m((46, 318)), m((65, 366))), 1 if m((0, 0))[0] == 0 else -1)
    # the way in from the launch lane: a curtain of reeds the ball brushes aside
    n = len(T.ARCH_GATE)
    for i, (x, y) in enumerate(T.ARCH_GATE[:n - 3]):
        for k in range(3):
            cv.set(int(x + k * 0.6), int(y) - k, BAMBOO[1 if i % 2 else 2])
    # pale arrows painted under the water, into the lanes and the log
    for x, y in ((17, 214), (199, 214), (58, 222)):
        for k in range(4):
            cv.set(x - k, y + k, FOAM[2]), cv.set(x + k, y + k, FOAM[2]), cv.set(x - k, y + 1 + k, FOAM[2]), cv.set(x + k, y + 1 + k, FOAM[2])
    return cv


def cane(cv, a, b, r):
    t = Canvas(cv.w, cv.h)
    x0, x1 = int(min(a[0], b[0]) - 5), int(max(a[0], b[0]) + 6)
    y0, y1 = int(min(a[1], b[1]) - 5), int(max(a[1], b[1]) + 6)
    for y in range(y0, y1):
        for x in range(x0, x1):
            d, k = hs.seg_dist(x + 0.5, y + 0.5, a[0], a[1], b[0], b[1])
            if d <= r + 0.35:
                side = (x + 0.5 - a[0] - (b[0] - a[0]) * k) + (y + 0.5 - a[1] - (b[1] - a[1]) * k)
                L = math.hypot(b[0] - a[0], b[1] - a[1]) * k
                t.set(x, y, BAMBOO[3] if L % 11 < 1 else BAMBOO[0] if side < -0.8 else BAMBOO[1] if side < 1.2 else BAMBOO[2])
    for y in range(y0 - 1, y1 + 1):
        for x in range(x0 - 1, x1 + 1):
            if t.get(x, y) is None and any(t.get(x + i, y + j) for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1))) and 0 <= y < cv.h:
                cv.set(x, y, W_OUT)
    for y in range(y0, y1):
        for x in range(x0, x1):
            if t.get(x, y):
                cv.set(x, y, t.get(x, y))


def raft(cv, s, band, side):
    """A sling: a three-cornered raft of planks between three posts."""
    im = Image.new("L", (T.W * 4, 512 * 4), 0)
    d = ImageDraw.Draw(im)
    d.polygon([(x * 4, y * 4) for x, y in s], fill=255)
    for i in range(3):
        a, b = s[i], s[(i + 1) % 3]
        d.line((a[0] * 4, a[1] * 4, b[0] * 4, b[1] * 4), fill=255, width=int(T.SLING_RAD * 8))
        d.ellipse(((a[0] - 3) * 4, (a[1] - 3) * 4, (a[0] + 3) * 4, (a[1] + 3) * 4), fill=255)
    box = (int(min(p[0] for p in s)) - 5, int(min(p[1] for p in s)) - 5, int(max(p[0] for p in s)) + 6, int(max(p[1] for p in s)) + 6)
    px = im.resize((T.W, 512), Image.BOX).load()
    for y in range(box[1], box[3]):
        for x in range(box[0], box[2]):
            if px[x, y] < 128:
                continue
            edge = min(px[x - 1, y], px[x + 1, y], px[x, y - 1], px[x, y + 1]) < 128
            c = WOOD[2] if (y - 314) % 8 == 0 else WOOD[0] if (y - 314) % 8 == 1 else WOOD[1]
            cv.set(x, y, W_OUT if edge else c)
    (ax, ay), (bx, by) = band
    for y in range(box[1], box[3]):
        for x in range(box[0], box[2]):
            d, _k = hs.seg_dist(x + 0.5, y + 0.5, ax, ay, bx, by)
            if px[x, y] >= 128 and cv.get(x, y) != W_OUT and d > 0.6 and (x + 0.5 - ax) * (by - ay) * side > (y + 0.5 - ay) * (bx - ax) * side:
                cv.set(x, y, RED[1])
    for x, y in s:
        for dy in range(-2, 2):
            for dx in range(-2, 2):
                if (dx + 0.5) ** 2 + (dy + 0.5) ** 2 < 4.6:
                    cv.set(int(x) + dx, int(y) + dy, GOLD[0] if dx + dy < -1 else GOLD[1] if dx + dy < 1 else GOLD[2])


def bank():
    cv = Canvas(64, 64)
    for y in range(64):
        for x in range(64):
            cv.set(x, y, grass_at(x, y))
    for x0, y0, c in ((11, 14, PINK[1]), (43, 14, PINK[1]), (19, 46, GOLD[1]), (51, 46, GOLD[1])):
        for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1)):
            cv.set(x0 + dx, y0 + dy, c)
        cv.set(x0, y0, GOLD[2])
    return cv


def water():
    """Four phases of slow ripples: short light arcs, one darker weed under them."""
    cv = Canvas(256, 64)
    marks = ((6, 9, 11), (38, 4, 8), (24, 24, 13), (52, 33, 9), (9, 44, 9), (36, 52, 12))
    for f in range(4):
        for k, (x, y, w) in enumerate(marks):
            p = (f + k) % 4
            ww = w - (0, 2, 5, 2)[p]
            for i in range(ww):
                xx = (x + i + (0, 1, 2, 1)[p]) % 64
                yy = (y + (1 if i < 2 or i >= ww - 2 else 0)) % 64
                cv.set(f * 64 + xx, yy, FOAM[2] if p != 2 else FOAM[3])
    return cv


def sprite(name, f):
    fn = {"ball_v": lambda: ball(f, 0), "ball_h": lambda: ball(f, 1), "bug": lambda: bug((0, 2, 3)[f]), "bug_icon": bug_icon, "frog": lambda: frog(f),
          "lily": lambda: lily(f), "heron_sleep": lambda: heron("sleep", f), "heron_walk": lambda: heron("walk", f),
          "heron_hit": lambda: heron("hit"), "heron_fly": lambda: heron_fly(f), "carp": lambda: carp(("wait", "open")[f]),
          "carp_full": lambda: carp(("full", "blow")[f]), "flipper": lambda: flipper(f), "heron_icon": heron_icon,
          "whirl": lambda: whirl(f), "splash": lambda: splash(f), "bubble": lambda: bubble(f), "berry": berry,
          "mushroom": lambda: mushroom(f), "firefly": lambda: firefly(f), "arrow": arrow, "chevron": lambda: chevron(f),
          "pip": lambda: pip(f), "hand": lambda: hand(f), "num": lambda: num(f), "froglet": lambda: froglet(f), "sling": sling,
          "feather": feather, "leaf": big_leaf, "dpad": dpad}[name]
    return fn()


def write_all(out):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    sheet = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAG)
    for name, x, y, w, h, n, _g in SPRITES:
        for f in range(n):
            cv = sprite(name, f)
            assert (cv.w, cv.h) == (w, h), name
            sheet.paste(cv.image(), (x + f * w, y))
    sheet.save(os.path.join(out, "sprites.png"))
    for (path, w, h), fn in ((TABLE, table), (BANK, bank), (WATER, water)):
        im = fn().image()
        assert im.size == (w, h), path
        im.save(os.path.join(out, path))
    print("wrote sprites.png and tiles/ in %s" % out)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(GAME, "art"))
    write_all(ap.parse_args().out)
