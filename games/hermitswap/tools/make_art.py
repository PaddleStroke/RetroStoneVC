#!/usr/bin/env python3
"""Hermit Swap: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and tile is drawn here with games/common/tools/house_style.py.
The sheet layout (SPRITES) is shared with build_assets.py.

Writes, in the art folder (default games/hermitswap/art):
  sprites.png          the crab (its body, its claw, its bare tail), the shells on its back, the same small, what stands,
                       flies and floats on the beach, the tide, the signs
  tiles/sand.png       the sand's surface: for each slope (px a tile: -6 .. 6) and height in a tile (0, 2, 4, 6), three
                       tiles one under the other; then the fill
  tiles/water.png      a pool's surface (2 frames) and its body
  tiles/far.png        512x256, a loop: the clouds, the islands on the horizon, the far beach

    python3 games/hermitswap/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hermitswap/LICENSE.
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
SHEET_W, SHEET_H = 256, 320
# name, x, y, w, h, frames, palette group (build_assets.py OBJ_PAL)
SPRITES = [
    ("crab_walk", 0, 0, 32, 24, 4, "hero"),
    ("crab_jump", 128, 0, 32, 24, 1, "hero"),
    ("crab_hurt", 160, 0, 32, 24, 1, "hero"),        # shells and all gone: X eyes
    ("crab_squat", 192, 0, 32, 24, 1, "hero"),       # a landing
    ("tail", 224, 0, 16, 16, 2, "hero"),             # its bare, soft, curled behind
    ("claw_up", 0, 24, 16, 16, 1, "hero"),           # it holds a shell up
    ("claw_down", 16, 24, 16, 16, 2, "hero"),        # snip, snip
    ("face", 48, 24, 16, 16, 2, "hero"),             # in the wheel's hub; a blink
    ("wheel", 0, 40, 32, 32, 4, "shell"),            # an eighth of a turn, in four steps
    ("cork", 128, 40, 24, 24, 1, "shell"),
    ("bell", 152, 40, 24, 24, 2, "shell"),           # still; ringing
    ("small", 200, 40, 16, 16, 3, "shell"),          # wheel, cork, bell: on the sand, in the claw, on the HUD
    ("shard", 200, 56, 8, 8, 3, "shell"),            # what is left of one
    ("urchin", 0, 72, 16, 16, 2, "props"),
    ("jelly", 32, 72, 16, 16, 2, "props"),
    ("pearl", 64, 72, 8, 8, 2, "props"),
    ("grain", 64, 80, 8, 8, 2, "props"),             # sand in the air
    ("splash", 80, 72, 16, 16, 3, "props"),
    ("hand", 128, 72, 16, 16, 2, "props"),           # "press here"
    ("swap", 160, 72, 16, 16, 1, "props"),           # two arrows round each other
    ("up", 176, 72, 16, 16, 1, "props"),
    ("sweat", 192, 72, 8, 8, 1, "props"),
    ("bubble", 192, 80, 8, 8, 1, "props"),
    ("ouch", 208, 72, 16, 16, 2, "props"),           # what hit the crab: a star on it
    ("num", 0, 88, 8, 16, 11, "props"),              # + 0 .. 9, gold: the points
    ("ring", 88, 88, 16, 32, 2, "props"),            # the bell's stroke, its right half
    ("wall_top", 0, 128, 32, 16, 1, "scene"),
    ("wall_mid", 0, 144, 32, 16, 1, "scene"),
    ("walk_l", 32, 128, 16, 32, 1, "scene"),         # the boardwalk: its left end, a middle, its right end
    ("walk_m", 48, 128, 16, 32, 1, "scene"),
    ("walk_r", 64, 128, 16, 32, 1, "scene"),
    ("gull", 80, 128, 24, 16, 3, "scene"),
    ("flag", 80, 144, 16, 24, 2, "scene"),           # the best beach so far
    ("boat", 112, 144, 24, 24, 1, "scene"),
    ("sign", 136, 144, 24, 24, 1, "scene"),
    ("icon", 0, 184, 16, 16, 6, "scene"),            # what comes: urchins, a pool, dunes, walls, gulls, a boardwalk
    ("tide_top", 0, 200, 32, 64, 1, "scene"),        # the wave's curl
    ("tide_low", 64, 200, 32, 32, 2, "scene"),       # its foot
    ("tide_sea", 128, 200, 32, 32, 2, "scene"),      # what is behind it: its top, then more of it
    ("wave", 192, 200, 16, 16, 1, "scene"),          # on the HUD's line
]
SAND = ("tiles/sand.png", 256, 40)
WATER = ("tiles/water.png", 32, 24)
FAR = ("tiles/far.png", 512, 256)
SLOPES = (-6, -4, -2, 0, 2, 4, 6)

# ---- the colours ---------------------------------------------------------------------------------------------------------
OUT = (58, 18, 44)                                                              # the crab's outline
COR = [(255, 178, 112), (248, 116, 68), (206, 68, 58), (138, 38, 60)]           # the hero: coral, the most saturated
TAIL = [(255, 214, 206), (250, 170, 172), (212, 116, 138)]
WHITE = hs.HOUSE["white"][0]
INK = (36, 20, 48)
S_OUT = (44, 26, 48)                                                            # the shells
TYRE = [(110, 116, 146), (70, 70, 104), (48, 44, 76)]
HUB = [(255, 226, 96), (240, 166, 40)]
CORK = [(244, 206, 150), (216, 164, 106), (170, 114, 76)]
BRASS = [(255, 246, 170), (250, 204, 66), (208, 136, 34), (140, 80, 36)]
P_OUT = (40, 24, 62)
GOLD = [(255, 238, 150), (250, 206, 74)]
BLUE = [(214, 242, 255), (128, 204, 236)]
URCH = [(170, 120, 220), (112, 70, 172), (72, 42, 124)]
JEL = [(255, 214, 240), (244, 150, 208), (200, 92, 172)]
GRAIN = [(252, 228, 168), (222, 184, 118)]
RED = (232, 72, 74)
C_OUT = (46, 32, 58)                                                            # the scene
CAST = [(255, 236, 184), (238, 200, 134), (204, 154, 98), (152, 104, 78)]       # walls of sand
WOOD = [(224, 178, 124), (182, 130, 84), (128, 86, 66)]
SEA = [(150, 224, 236), (72, 172, 212), (36, 118, 180), (28, 78, 142)]
GREY = (182, 190, 214)
BEAK = (250, 160, 50)


# ---- the crab (it looks right; its feet on the cell's last line but one) ---------------------------------------------------
def crab(pose, f=0):
    cv = Canvas(32, 24)
    b = 1 if pose == "walk" and f in (1, 3) else 0
    y = 15 - b
    if pose == "squat":
        y = 17
    if pose == "jump":
        y = 13
    # the legs: six, thin and quick, in two sets
    steps = {"walk": ((0, 3, 6), (2, 5, 4), (4, 1, 2), (1, 2, 5))[f], "jump": (3, 3, 3), "squat": (7, 6, 7), "hurt": (4, 4, 4)}[pose]
    for k, hx in enumerate((12, 16, 20)):
        d = steps[k] - 3
        for side, c in ((1, COR[3]), (0, COR[2])):
            s = -d if side else d
            if pose == "jump":
                hs.capsule(cv, hx, y + 2, hx - 4 + k + side, y + 7, 0.8, COR, flat=c)
            elif pose == "hurt":
                hs.capsule(cv, hx, y - 1, hx - 4 + k * 4, y - 7 - side, 0.8, COR, flat=c)
            else:
                kx = hx + (k - 1) * 2 + s * 0.6
                hs.capsule(cv, hx, y + 1, kx, y + 3, 0.9, COR, flat=c)
                lift = 1.5 if (s > 1 and pose == "walk") else 0
                hs.capsule(cv, kx, y + 3, kx + (k - 1) * 1.2 + s * 0.5, 21.4 - lift, 0.7, COR, flat=c)
    hs.ellipse(cv, 17, y, 7.6, 4.6, COR)                            # the body, a loaf
    hs.ellipse(cv, 22, y - 1, 5.0, 4.6, COR)                        # the face
    cv.rect(23, y + 2, 25, y + 2, COR[3])                           # a small mouth, always a little pleased
    cv.set(22, y + 1, COR[3])
    # the eyes on their stalks
    for ex, k in ((19, 0), (24, 1)):
        top = y - 10 + (1 if k == 0 else 0)
        cv.rect(ex + 1, y - 6, ex + 1, y - 3, COR[2 - k])
        cv.rect(ex, top, ex + 3, top + 4, WHITE), cv.set(ex, top, None), cv.set(ex + 3, top, None)
        cv.set(ex, top + 4, None), cv.set(ex + 3, top + 4, None)
        if pose == "hurt":
            for q in range(3):
                cv.set(ex + q, top + 1 + q, INK), cv.set(ex + 2 - q, top + 1 + q, INK)
        else:
            cv.rect(ex + 2, top + 1 - (pose == "jump"), ex + 2, top + 3 - (pose == "jump"), INK)
            cv.set(ex + 1, top + 2 - (pose == "jump"), INK)
    if pose == "squat":
        cv.rect(19, y - 9, 22, y - 8, COR[1]), cv.rect(24, y - 10, 27, y - 9, COR[1])
    cv.outline(OUT)
    return cv


def tail(f):
    """What it hides in a shell: pink, soft, curled."""
    cv = Canvas(16, 16)
    pts = [(14, 11), (10.5, 10.4), (7, 9), (4.4, 6.4 + f), (5, 4 + f), (8, 4 + f)]
    for i in range(len(pts) - 1):
        r = (3.9, 3.7, 3.2, 2.4, 1.7)[i]
        hs.capsule(cv, pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1], r, TAIL + [TAIL[2]])
    for x, y in ((11, 7), (7, 6 + f)):
        cv.rect(x, y, x, y + 6, TAIL[2])
    cv.outline(OUT)
    return cv


def claw(cv, x, y, s, open_=2):
    """A fat pincer, its tips to the upper right."""
    hs.ellipse(cv, x, y, 3.8 * s, 3.4 * s, COR)
    hs.capsule(cv, x + 1, y - 2, x + 4 * s, y - 4 * s, 1.5, COR)
    hs.capsule(cv, x + 2, y + 1, x + 5.4 * s, y - 1.2 * s + open_ * 0.3, 1.3, COR)


def claw_down(f):
    cv = Canvas(16, 16)
    hs.capsule(cv, 2, 12, 6, 10, 1.3, COR, flat=COR[2])
    claw(cv, 7.5, 8.5, 1.0, 2 if f == 0 else -2)
    if f:
        cv.rect(11, 4, 12, 5, COR[1])
    cv.outline(OUT)
    return cv


def claw_up():
    cv = Canvas(16, 16)
    hs.capsule(cv, 7, 15, 9, 8, 1.4, COR, flat=COR[2])
    hs.ellipse(cv, 8, 6, 3.6, 3.2, COR)
    hs.capsule(cv, 6, 5, 4, 1.6, 1.4, COR), hs.capsule(cv, 10, 5, 12, 1.6, 1.4, COR)
    cv.outline(OUT)
    return cv


def face(f):
    """In the wheel's hub: two big eyes and a grin; it never turns."""
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 8.4, 5.8, 5.6, COR)
    for ex in (4, 9):
        cv.rect(ex, 4, ex + 3, 8, WHITE), cv.set(ex, 4, COR[1]), cv.set(ex + 3, 4, COR[1])
        if f:
            cv.rect(ex, 4, ex + 3, 6, COR[1]), cv.rect(ex, 7, ex + 3, 7, INK), cv.rect(ex, 8, ex + 3, 8, COR[1])
        else:
            cv.rect(ex + 2, 5, ex + 2, 7, INK), cv.set(ex + 1, 6, INK)
    cv.rect(6, 11, 10, 11, COR[3]), cv.set(5, 10, COR[3]), cv.set(11, 10, COR[3])
    cv.outline(OUT)
    return cv


# ---- the shells on its back -------------------------------------------------------------------------------------------------
def wheel_at(cv, cx, cy, r, f, hub):
    """A toy cart's wheel: a tyre with a tread, a yellow rim, eight spokes."""
    for y in range(cv.h):
        for x in range(cv.w):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            d = math.hypot(dx, dy)
            if d > r:
                continue
            a = math.atan2(dy, dx) - f * math.pi / 16
            q = (a / (math.pi / 4)) % 1.0
            nd = (dx * hs.LIGHT_DIR[0] + dy * hs.LIGHT_DIR[1]) / r
            if d > r - 2.6 and r > 8 and q < 0.42:
                c = TYRE[0] if q < 0.3 else TYRE[2]
            elif d > r * (0.76 if r > 8 else 0.7):
                c = TYRE[0] if nd > 0.72 else TYRE[1] if nd > -0.3 else TYRE[2]
            elif d > r * (0.66 if r > 8 else 0.56):
                c = HUB[0] if nd > 0.1 else HUB[1]
            elif d < hub:
                c = HUB[1] if d > hub - 1.2 else HUB[0]
            else:
                c = HUB[0] if min(q, 1 - q) * d * math.pi / 4 < (1.3 if r > 8 else 0.9) else TYRE[2]
            cv.set(x, y, c)


def wheel(f):
    cv = Canvas(32, 32)
    wheel_at(cv, 16, 16, 14.6, f, 5.6)
    cv.outline(S_OUT)
    return cv


def cork_at(cv, x0, y0, w, h):
    for y in range(h):
        for x in range(w):
            e = 1 if y in (0, h - 1) else 0
            if x < e or x >= w - e:
                continue
            c = CORK[0] if y < h * 0.28 else CORK[1] if y < h * 0.74 else CORK[2]
            if (x * 5 + y * 7) % 23 == 0 or (x * 3 + y * 11) % 31 == 0:
                c = CORK[2]
            cv.set(x0 + x, y0 + y, c)
    for y in range(1, h - 1):                                       # its cut end
        cv.set(x0, y0 + y, CORK[0]), cv.set(x0 + 1, y0 + y, CORK[0])


def cork():
    cv = Canvas(24, 24)
    cork_at(cv, 2, 7, 19, 14)
    cv.rect(13, 7, 15, 20, HUB[1]), cv.rect(13, 7, 15, 10, HUB[0])  # a string round it
    cv.outline(S_OUT)
    return cv


def bell_at(cv, cx, top, r, h, swing=0):
    for y in range(h):
        k = y / float(h - 1)
        w = r * (0.42 + 0.34 * math.sin(k * math.pi / 2) + 0.24 * k ** 5)
        for x in range(-int(w + 1), int(w + 2)):
            if abs(x + 0.0) > w:
                continue
            s = x / w
            c = BRASS[0] if -0.62 < s < -0.3 else BRASS[1] if s < 0.32 else BRASS[2] if s < 0.8 else BRASS[3]
            if y >= h - 2:
                c = BRASS[1] if s < 0 else BRASS[2]
            if y == h - 4:
                c = BRASS[3]
            cv.set(int(cx + x + swing * k), top + y, c)


def bell(f):
    cv = Canvas(24, 24)
    hs.ellipse(cv, 12, 3.4, 2.6, 2.4, BRASS)
    cv.set(11, 3, None), cv.set(12, 3, None)
    bell_at(cv, 11, 5, 10.0, 16, f)
    if f:
        cv.rect(4, 7, 5, 12, WHITE)
    cv.outline(S_OUT)
    return cv


def small(k):
    cv = Canvas(16, 16)
    if k == 0:
        wheel_at(cv, 8, 8, 6.8, 0, 1.6)
    elif k == 1:
        cork_at(cv, 2, 4, 12, 9)
        cv.rect(9, 4, 10, 12, HUB[1])
    else:
        cv.rect(7, 1, 8, 2, BRASS[1])
        bell_at(cv, 7, 3, 6.0, 11)
    cv.outline(S_OUT)
    return cv


def shard(k):
    cv = Canvas(8, 8)
    pal = ((TYRE[0], TYRE[1]), (CORK[0], CORK[1]), (BRASS[1], BRASS[2]))[k]
    for x, y in ((2, 2), (3, 2), (4, 3), (3, 3), (2, 3), (3, 4), (4, 4), (5, 4), (4, 5)):
        cv.set(x, y, pal[0] if y < 4 else pal[1])
    cv.outline(S_OUT)
    return cv


# ---- what is on the beach ----------------------------------------------------------------------------------------------------
def urchin(f):
    cv = Canvas(16, 16)
    for k in range(9):
        a = math.pi * (k + 0.5) / 9
        r = 7.0 if (k + f) % 2 else 6.0
        hs.capsule(cv, 8, 11, 8 - math.cos(a) * r, 13 - math.sin(a) * r * 1.35, 0.6, URCH, flat=URCH[0] if k < 5 else URCH[1])
    hs.ellipse(cv, 8, 11.4, 4.8, 3.8, [URCH[0], URCH[1], URCH[1], URCH[2]])
    cv.rect(5, 10, 6, 11, WHITE), cv.rect(9, 10, 10, 11, WHITE), cv.set(6, 11, P_OUT), cv.set(10, 11, P_OUT)
    cv.rect(4, 9, 6, 9, URCH[2]), cv.rect(9, 9, 11, 9, URCH[2])     # it is cross
    cv.outline(P_OUT)
    return cv


def jelly(f):
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 6.4 + f * 0.5, 6.0 - f * 0.4, 5.0, [JEL[0], JEL[1], JEL[1], JEL[2]])
    cv.rect(0, 8, 15, 15, None)
    for x in (3, 6, 9, 12):
        for y in range(8, 14 - (x % 2)):
            cv.set(x + ((y // 2 + f + x) % 2) - (x > 9), y, JEL[2] if y > 10 else JEL[1])
    cv.rect(5, 5, 5, 6, P_OUT), cv.rect(9, 5, 9, 6, P_OUT)
    cv.outline(P_OUT)
    return cv


def pearl(f):
    cv = Canvas(8, 8)
    for y, (a, b) in enumerate(((2, 5), (1, 6), (1, 6), (1, 6), (1, 6), (2, 5))):
        cv.rect(a, y + 1, b, y + 1, BLUE[0] if y < 4 else JEL[0])
    cv.rect(2 + f, 2, 3 + f, 3, WHITE), cv.set(6, 5, BLUE[1]), cv.rect(3, 6, 5, 6, BLUE[1])
    cv.outline(P_OUT)
    return cv


def grain(f):
    cv = Canvas(8, 8)
    for x, y in (((2, 3), (3, 2), (4, 3), (3, 4), (3, 3), (4, 4), (5, 3)) if f == 0 else ((2, 4), (4, 2), (5, 5))):
        cv.set(x, y, GRAIN[(x + y) % 2])
    return cv


def splash(f):
    cv = Canvas(16, 16)
    for k in range(7):
        a = math.pi * (k + 0.5) / 7
        r = (3.5, 6.0, 7.2)[f]
        x, y = 8 - math.cos(a) * r, 14 - math.sin(a) * r * (1.5 if f < 2 else 1.3)
        s = (1.9, 1.5, 0.9)[f]
        hs.ellipse(cv, x, max(1.5, y), s, s, [WHITE, WHITE, BLUE[0], BLUE[1]])
    if f < 2:
        cv.rect(3, 14, 12, 14, WHITE), cv.rect(4, 15, 11, 15, BLUE[0])
    return cv


def bubble():
    cv = Canvas(8, 8)
    for x, y in ((3, 1), (4, 1), (2, 2), (5, 2), (1, 3), (6, 3), (1, 4), (6, 4), (2, 5), (5, 5), (3, 6), (4, 6)):
        cv.set(x, y, BLUE[1])
    cv.set(3, 3, WHITE)
    return cv


def ouch(f):
    """a prick: a red star with a white heart"""
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            a, d = math.atan2(y - 7.5, x - 7.5), math.hypot(x - 7.5, y - 7.5)
            if d < (7.2 if f == 0 else 6.2) * (0.74 + 0.26 * math.cos(a * 6 + (0.6 if f == 0 else math.pi))):
                cv.set(x, y, WHITE if d < 2.4 else RED)
    cv.outline(P_OUT)
    return cv


def hand(f):
    """A white glove, its finger up: press here."""
    cv = Canvas(16, 16)
    y = 1 if f else 0
    cv.rect(6, 1 + y, 7, 8 + y, WHITE)
    cv.rect(4, 7 + y, 12, 12 + y, WHITE), cv.rect(8, 5 + y, 11, 7 + y, WHITE), cv.rect(2, 7 + y, 4, 9 + y, WHITE)
    for x in (8, 10):
        cv.rect(x, 6 + y, x, 8 + y, BLUE[1])
    cv.rect(11, 8 + y, 12, 12 + y, BLUE[1]), cv.rect(5, 13 + y, 11, 13 + y, RED)
    cv.outline(P_OUT)
    return cv


def swap():
    """Two arrows chase each other."""
    cv = Canvas(16, 16)
    for x in range(3, 11):
        cv.rect(x, 4, x, 5, GOLD[0])
        cv.rect(15 - x, 10, 15 - x, 11, GOLD[1])
    for i in range(3):
        cv.rect(10 + i, 2 + i, 10 + i, 7 - i, GOLD[0])
        cv.rect(5 - i, 8 + i, 5 - i, 13 - i, GOLD[1])
    cv.outline(P_OUT)
    return cv


def up():
    cv = Canvas(16, 16)
    for i in range(6):
        cv.rect(7 - i, 2 + i, 8 + i, 2 + i, GOLD[0] if i < 3 else GOLD[1])
    cv.rect(6, 8, 9, 13, GOLD[1]), cv.rect(6, 8, 6, 13, GOLD[0])
    cv.outline(P_OUT)
    return cv


def sweat():
    cv = Canvas(8, 8)
    cv.set(3, 1, BLUE[0]), cv.rect(3, 2, 4, 3, BLUE[0]), cv.rect(2, 4, 5, 5, BLUE[1]), cv.set(2, 4, WHITE), cv.rect(3, 6, 4, 6, BLUE[1])
    cv.outline(P_OUT)
    return cv


DIGIT = {"+": "000 010 111 010 000", "0": "111 101 101 101 111", "1": "010 110 010 010 111", "2": "111 001 111 100 111",
         "3": "111 001 111 001 111", "4": "101 101 111 001 001", "5": "111 100 111 001 111", "6": "111 100 111 101 111",
         "7": "111 001 001 010 010", "8": "111 101 111 101 111", "9": "111 101 111 001 111"}


def num(f):
    cv = Canvas(8, 16)
    for y, r in enumerate(DIGIT["+0123456789"[f]].split()):
        for x, c in enumerate(r):
            if c == "1":
                cv.rect(1 + x * 2, 2 + y * 2, 2 + x * 2, 3 + y * 2, GOLD[0] if y < 2 else GOLD[1])
    cv.outline(P_OUT, diag=True)
    return cv


def ring(f):
    """A half of the stroke's circle: it is drawn further out each frame."""
    cv = Canvas(16, 32)
    for y in range(32):
        k = (y - 20) / 20.0 if y < 20 else 0
        x = int(13 * math.sqrt(max(0, 1 - k * k)))
        if y < 31 and (f == 0 or hs.checker(x, y)):
            cv.set(x, y, GOLD[0]), cv.set(x + 1, y, GOLD[1])
            if f == 0:
                cv.set(x + 2, y, GOLD[1])
    return cv


def wall_top():
    """A wall of a sandcastle, 24 px wide in its cell of 32: three merlons."""
    cv = Canvas(32, 16)
    for x in range(4, 28):
        m = (x - 4) % 10
        for y in range(1 if m < 5 else 6, 16):
            cv.set(x, y, CAST[0] if y < 3 or (m >= 5 and y < 8) or x < 6 else CAST[1] if x < 23 else CAST[2])
    for x, y in ((9, 11), (17, 13), (21, 10)):
        cv.set(x, y, CAST[2]), cv.set(x + 1, y, CAST[2])
    cv.outline(C_OUT)
    for x in range(32):                                             # open at the bottom: the next piece goes on
        if cv.get(x, 15) == C_OUT and 4 <= x < 28:
            cv.set(x, 15, CAST[1])
    return cv


def wall_mid():
    cv = Canvas(32, 16)
    for y in range(16):
        for x in range(4, 28):
            c = CAST[0] if x < 6 else CAST[1] if x < 22 else CAST[2]
            if y == 0 or (y == 8 and x > 5):
                c = CAST[2]
            if (y < 8 and x in (12, 21) and y) or (y > 8 and x in (8, 17)):
                c = CAST[2]
            cv.set(x, y, c)
        cv.set(3, y, C_OUT), cv.set(28, y, C_OUT)
    return cv


def walk(part):
    """A low boardwalk: a deck at 26 px, open under it."""
    cv = Canvas(16, 32)
    top = 5
    if part != "m":
        px = 2 if part == "l" else 10
        for y in range(top + 6, 32):
            for x in range(4):
                cv.set(px + x, y, WOOD[0] if x == 0 else WOOD[1] if x < 3 else WOOD[2])
    for y in range(top + 1, top + 9):
        for x in range(16):
            if (part == "l" and x < 1) or (part == "r" and x > 14):
                continue
            c = WOOD[0] if y < top + 4 else WOOD[1] if y < top + 7 else WOOD[2]
            if x % 8 == 7:
                c = WOOD[2]
            cv.set(x, y, c)
    add = Canvas(18, 32)                                            # the outline, open where the next piece goes on
    add.paste(cv, 1, 0)
    if part != "l":
        for y in range(32):
            add.p[y][0] = cv.p[y][0]
    if part != "r":
        for y in range(32):
            add.p[y][17] = cv.p[y][15]
    add.outline(C_OUT)
    out = Canvas(16, 32)
    for y in range(32):
        for x in range(16):
            out.p[y][x] = add.p[y][x + 1]
    return out


def gull(f):
    """It flies to the left."""
    cv = Canvas(24, 16)
    hs.ellipse(cv, 12, 9, 7.6, 3.4, [WHITE, WHITE, WHITE, GREY])
    hs.ellipse(cv, 5.6, 7, 3.4, 3.0, [WHITE, WHITE, WHITE, GREY])
    cv.rect(0, 7, 3, 8, RED), cv.rect(0, 9, 1, 9, RED)
    cv.rect(4, 6, 5, 7, C_OUT), cv.rect(3, 5, 6, 5, C_OUT)          # a frown
    cv.rect(19, 8, 22, 9, GREY)
    tip = ((13, 1), (15, 6), (14, 14))[f]
    hs.capsule(cv, 11, 8, tip[0], tip[1], 2.4, [GREY] * 4, flat=GREY)
    cv.rect(tip[0] - 1, tip[1] - (0 if f < 2 else 1), tip[0] + 2, tip[1] + (1 if f < 2 else 0), C_OUT)     # black wing tips
    cv.outline(C_OUT)
    return cv


def flag(f):
    cv = Canvas(16, 24)
    for y in range(2, 24):
        cv.set(3, y, WOOD[0]), cv.set(4, y, WOOD[2])
    for y in range(3, 11):
        n = 9 - abs(y - 7) // 2
        for x in range(n):
            yy = y + (1 if (x // 3 + f) % 2 else 0)
            cv.set(5 + x, yy, CAST[0] if y < 6 else BEAK)
    cv.outline(C_OUT)
    return cv


def boat():
    cv = Canvas(24, 24)
    for y in range(3, 16):
        for x in range(12 - (y - 3) * 8 // 12, 12):
            cv.set(x, y, WHITE)
        for x in range(13, 13 + (y - 3) * 7 // 12):
            cv.set(x, y, GREY)
    cv.rect(12, 2, 12, 17, WOOD[2])
    for y in range(17, 21):
        cv.rect(3 + (y - 17), y, 21 - (y - 17), y, WOOD[1] if y < 19 else WOOD[2])
    return cv


def sign():
    """A driftwood board: what comes next is painted on it."""
    cv = Canvas(24, 24)
    for y in range(2, 21):
        for x in range(1, 23):
            if (y in (2, 20)) and x in (1, 2, 21, 22):
                continue
            c = WOOD[0] if y in (2, 3, 9, 15) else WOOD[1]
            if y in (8, 14):
                c = WOOD[2]
            cv.set(x, y, c)
    for x, y in ((3, 5), (20, 5), (3, 18), (20, 18)):
        cv.set(x, y, C_OUT)
    cv.outline(C_OUT)
    return cv


def icon(k):
    cv = Canvas(16, 16)
    if k == 0:                                                      # spines
        for a in range(7):
            t = math.pi * (a + 0.5) / 7
            hs.capsule(cv, 8, 11, 8 - math.cos(t) * 5.6, 12 - math.sin(t) * 8, 0.6, WOOD, flat=C_OUT)
        cv.rect(4, 10, 11, 13, C_OUT)
    elif k == 1:                                                    # waves
        for r in range(3):
            for x in range(2, 14):
                y = 4 + r * 4 + int(round(1.2 * math.sin(x * 1.05)))
                cv.set(x, y, SEA[0] if r == 0 else SEA[1]), cv.set(x, y + 1, SEA[2])
    elif k == 2:                                                    # dunes
        for x in range(1, 15):
            y = 9 - int(round(4 * math.sin((x - 1) * 0.72)))
            for q in range(max(3, y), 14):
                cv.set(x, q, CAST[0] if q < y + 2 else CAST[1])
        cv.outline(C_OUT)
    elif k == 3:                                                    # a wall
        cv.rect(3, 6, 12, 13, CAST[1])
        for x in (3, 7, 11):
            cv.rect(x, 3, x + 1, 5, CAST[0])
        cv.rect(3, 6, 12, 6, CAST[0]), cv.rect(3, 9, 12, 9, CAST[2]), cv.rect(7, 10, 7, 13, CAST[2])
        cv.outline(C_OUT)
    elif k == 4:                                                    # a gull, as children draw it
        for x in range(1, 15):
            y = 9 - int(round(4.4 * abs(math.sin((x - 7.5) * 0.42))))
            cv.set(x, y, WHITE), cv.set(x, y + 1, WHITE)
        cv.set(7, 10, BEAK), cv.set(8, 10, BEAK)
        cv.outline(C_OUT)
    else:                                                           # a boardwalk
        cv.rect(1, 4, 14, 7, CAST[0]), cv.rect(1, 7, 14, 7, CAST[2])
        cv.rect(2, 8, 3, 13, CAST[1]), cv.rect(12, 8, 13, 13, CAST[1])
        cv.outline(C_OUT)
    return cv


# ---- the tide: a wave taller than the crab, its front to the right --------------------------------------------------------------
def wave_edge(y, f):
    """The front of the wave, 0 .. 31, for a line 0 (its top) .. 95 (the sand)"""
    k = y / 95.0
    lip = 9 * math.exp(-((y - 16) / 11.0) ** 2)
    return 12 + 15 * k ** 1.4 + lip + 1.2 * math.sin(y * 0.42 + f * math.pi)


def tide(f, y0, h):
    cv = Canvas(32, h)
    for y in range(h):
        Y = y0 + y
        e = wave_edge(Y, f)
        cut = 31 - math.sqrt(max(0.0, 1 - ((14 - Y) / 14.0) ** 2)) * 31 if Y < 14 else -1       # its round back
        for x in range(32):
            if x > e or x < cut:
                continue
            d = e - x
            c = SEA[0] if d < 7 else SEA[1] if d < 14 else SEA[2]
            if d < 3.2 or (d < 6 and (x + Y * 2 + f * 3) % 7 < 3) or (Y < 14 and x < cut + 3):
                c = WHITE
            elif 14 > d > 8 and (Y + x + f * 4) % 13 == 0:
                c = WHITE
            if Y > 86 and (x * 3 + Y + f * 5) % 5 < 3:
                c = WHITE
            if d < 0.9:
                c = SEA[3]
            cv.set(x, y, c)
    return cv


def tide_sea(f):
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            c = SEA[2] if y > 5 or f else SEA[1] if y > 2 else WHITE
            if (y % 16 == 9 and 4 < (x + y) % 32 < 15) or (y % 16 == 1 and y > 6 and 18 < (x + y * 2) % 32 < 26):
                c = SEA[1]
            cv.set(x, y, c)
    return cv


def wave_icon():
    cv = Canvas(16, 16)
    for y in range(3, 14):
        e = 6 + (y - 3) * 0.55 + 5.5 * math.exp(-((y - 5) / 2.2) ** 2)
        for x in range(1 + max(0, 6 - y), int(e) + 1):
            cv.set(x, y, WHITE if x > e - 2.5 or y < 5 else SEA[1] if y < 9 else SEA[2])
    cv.outline(C_OUT)
    return cv


def sprite_frame(name, i):
    if name.startswith("crab_"):
        return crab(name[5:], i)
    f = {"tail": tail, "claw_down": claw_down, "face": face, "wheel": wheel, "bell": bell, "small": small, "shard": shard,
         "urchin": urchin, "jelly": jelly, "pearl": pearl, "grain": grain, "splash": splash, "hand": hand, "ouch": ouch, "num": num, "ring": ring,
         "gull": gull, "flag": flag, "icon": icon, "tide_sea": tide_sea}.get(name)
    if f:
        return f(i)
    if name.startswith("walk_"):
        return walk(name[5:])
    if name == "tide_top":
        return tide(i, 0, 64)
    if name == "tide_low":
        return tide(i, 64, 32)
    return {"claw_up": claw_up, "cork": cork, "swap": swap, "up": up, "sweat": sweat, "bubble": bubble, "wall_top": wall_top, "wall_mid": wall_mid,
            "boat": boat, "sign": sign, "wave": wave_icon}[name]()


# ---- the sand --------------------------------------------------------------------------------------------------------------------
SND = [(255, 240, 196), (246, 218, 158), (232, 194, 130), (214, 170, 110), (186, 140, 96), (176, 126, 92), (156, 108, 84)]


def sand():
    """32 tiles a row. Rows 0..2: the slopes (7) x the heights in a tile (4), three tiles deep; row 3: the fill, 16 tiles."""
    cv = Canvas(SAND[1], SAND[2])
    for si, s in enumerate(SLOPES):
        for oi in range(4):
            tx = (si * 4 + oi) * 8
            for x in range(8):
                # the surface at the tile's left end is oi*2 px under the cell's top when it goes down, and the right end when up
                y0 = oi * 2 + (0 if s <= 0 else s) - s * (x + 0.5) / 8.0
                for y in range(24):
                    d = y - y0
                    if d < 0:
                        continue
                    c = SND[4] if d < 1 else SND[0] if d < 3 else SND[1] if d < 7 else SND[2]
                    if 6 <= d < 8 and hs.checker(x, y):
                        c = SND[2]
                    if s == 0 and 3 <= d < 5 and (x + oi * 3) % 8 in (2, 3):
                        c = SND[0]
                    cv.set(tx + x, y, c)
    rng = random.Random(7)
    for k in range(16):                                             # the fill: ripples, a buried shell, pebbles
        for y in range(8):
            for x in range(8):
                cv.set(k * 8 + x, 24 + y, SND[2])
        if k in (1, 2, 3):
            y = rng.randint(1, 6)
            for x in range(rng.randint(0, 2), rng.randint(5, 8)):
                cv.set(k * 8 + x, 24 + y - (1 if 2 < x < 6 else 0), SND[3])
        elif k in (4, 5):
            for _ in range(3):
                x, y = rng.randint(1, 6), rng.randint(1, 6)
                cv.set(k * 8 + x, 24 + y, SND[1]), cv.set(k * 8 + x, 24 + y + 1, SND[3])
        elif k == 6:                                                # a scallop
            for x, y in ((3, 2), (4, 2), (2, 3), (5, 3), (2, 4), (3, 4), (4, 4), (5, 4), (3, 5), (4, 5)):
                cv.set(k * 8 + x, 24 + y, SND[0])
            cv.set(k * 8 + 3, 24 + 3, SND[4]), cv.set(k * 8 + 4, 24 + 3, SND[4]), cv.rect(k * 8 + 3, 24 + 6, k * 8 + 4, 24 + 6, SND[3])
        elif k == 7:                                                # a starfish
            for x, y in ((3, 1), (3, 2), (1, 3), (2, 3), (3, 3), (4, 3), (5, 3), (3, 4), (2, 5), (4, 5), (1, 6), (5, 6)):
                cv.set(k * 8 + x, 24 + y, SND[4])
        elif k >= 8:                                                # deeper: a darker layer, its edge a wavy line
            for y in range(8):
                for x in range(8):
                    e = 3 + 1.6 * math.sin(((k - 8) % 4 * 8 + x) * math.pi / 16)
                    c = SND[5] if (k >= 12 or y >= e) else SND[2]
                    if k >= 12 and (x * 5 + y * 3 + k * 7) % 29 == 0:
                        c = SND[6]
                    if k == 14 and (x, y) in ((2, 2), (3, 1), (4, 1), (5, 2), (5, 3), (4, 4), (3, 3), (2, 4), (1, 3)):
                        c = SND[3]                              # a shell of long ago
                    if k == 15 and y in (3, 4) and 1 + y - 3 <= x <= 5 + y - 3:
                        c = SND[6] if y == 4 else SND[4]        # a pebble
                    cv.set(k * 8 + x, 24 + y, c)
    return cv


def water():
    """Rows 0, 1: the surface, two frames (its line 7 px down in the tile); row 2: the body. Half the colour is what is under."""
    cv = Canvas(WATER[1], WATER[2])
    W = [(255, 255, 255), (150, 240, 255), (0, 138, 255), (0, 110, 230)]
    for x in range(32):
        for f in range(2):
            y0 = 6 + int(round(0.9 * math.sin(x * math.pi / 8 + f * math.pi)))
            for y in range(y0, 8):
                cv.set(x, f * 8 + y, W[0] if y == y0 else W[1])
        for y in range(8):
            c = W[2]
            if (y == 2 and 3 <= x < 13) or (y == 6 and 18 <= x < 25):
                c = (40, 176, 255)
            cv.set(x, 16 + y, c)
    return cv


# ---- far away ---------------------------------------------------------------------------------------------------------------------
CLOUD = [(255, 255, 255), (228, 240, 250), (196, 218, 238)]
ISLE = [(122, 176, 186), (96, 152, 170), (78, 130, 156)]
SHORE = [(242, 222, 178), (226, 200, 152), (206, 176, 132)]
PALM = [(108, 178, 130), (70, 142, 116), (150, 120, 96)]
CLOTH = [(240, 132, 120), (250, 246, 236)]
SEA_Y, SHORE_Y = 112, 152                                           # the horizon; the far beach's edge (draw.c)


def far():
    W, H = FAR[1], FAR[2]
    cv = Canvas(W, H)

    def put(x, y, c):
        cv.set(int(x) % W, y, c)

    for cx, cy, s in ((60, 30, 1.0), (170, 62, 0.7), (262, 22, 0.8), (350, 54, 1.1), (452, 34, 0.75), (100, 82, 0.5), (300, 86, 0.45), (420, 84, 0.55)):
        lumps = ((-26, 0, 10), (-12, -7, 14), (6, -10, 16), (22, -3, 12), (34, 2, 8))
        for y in range(-30, 8):
            for x in range(-46, 48):
                inside = [r for dx, dy, r in lumps if (x - dx * s) ** 2 + ((y - dy * s) * 1.25) ** 2 <= (r * s) ** 2]
                if not inside or y > 5 * s:
                    continue
                edge = max(0, y + 12 * s)
                put(cx + x, cy + y, CLOUD[0] if edge < 7 * s else CLOUD[1] if edge < 13 * s else CLOUD[2])
    # the islands, on the horizon
    for x0, w, h in ((30, 90, 12), (190, 54, 8), (330, 120, 15)):
        for x in range(w):
            k = math.sin(math.pi * (x + 0.5) / w)
            t = int(h * k ** 0.7 + 1.6 * math.sin(x * 0.5) * k)
            for y in range(t):
                put(x0 + x, SEA_Y - 1 - y, ISLE[0] if y > t - 3 else ISLE[1] if y > 2 else ISLE[2])
    for x, y in ((66, 100), (74, 102), (376, 97), (392, 98), (212, 104)):       # palms on them
        for j in range(8):
            put(x + j // 4, y + 2 - j + 4, ISLE[2])
        for dx, dy in ((-3, 0), (-2, -1), (-1, -2), (0, -2), (1, -2), (2, -2), (3, -1), (4, -1), (5, 0), (-3, 1), (5, 1)):
            put(x + 1 + dx, y - 1 + dy, ISLE[2])
    for y in range(8):                                                          # a lighthouse
        put(356, 96 + y, CLOUD[0]), put(357, 96 + y, CLOUD[0] if y % 4 < 2 else CLOTH[0]), put(358, 96 + y, CLOUD[2])
    # glints on the sea
    for x, y, n in ((20, 118, 14), (90, 124, 20), (160, 120, 10), (230, 128, 24), (300, 119, 12), (370, 126, 18), (440, 121, 14), (490, 130, 16),
                    (50, 134, 26), (200, 138, 30), (330, 136, 28), (430, 140, 22), (130, 143, 24), (270, 146, 26)):
        for i in range(n):
            put(x + i, y, CLOUD[2])
    # the far beach: a pale strip, parasols and towels on it, palms
    for x in range(W):
        e = SHORE_Y + int(round(2.5 * math.sin(x * 2 * math.pi / 256) + 1.5 * math.sin(x * 2 * math.pi / 64)))
        for y in range(e - 2, H):
            put(x, y, CLOUD[0] if y < e else SHORE[0] if y < e + 7 else SHORE[1] if y < e + 20 else SHORE[2])

    def parasol(cx, by, c):
        for y in range(20):
            put(cx, by - y, PALM[2])
        for y in range(9):
            r = int(math.sqrt(1 - ((8 - y) / 9.0) ** 2) * 13)
            for x in range(-r, r + 1):
                put(cx + x, by - 26 + y, c if (x + 14) // 6 % 2 == 0 else CLOTH[1])

    def palm(cx, by, h):
        for j in range(h):
            x = cx + int(5 * math.sin(j / float(h) * 1.6))
            for w in range(3):
                put(x + w, by - j, PALM[2] if j % 4 else SHORE[2])
        tx, ty = cx + 6, by - h
        for a in range(7):
            t = -math.pi * (a + 0.0) / 6
            for r in range(17):
                x, y = tx + math.cos(t) * r, ty + math.sin(t) * r * 0.6 + r * r * 0.035
                for w in range(3 if r < 12 else 1):
                    put(x, int(y) + w, PALM[0] if w == 0 else PALM[1])

    palm(40, 170, 34), palm(58, 174, 26), palm(300, 172, 38), palm(420, 172, 30)
    parasol(130, 172, CLOTH[0]), parasol(226, 170, PALM[0]), parasol(476, 174, CLOTH[0])
    for x0, y0, c in ((142, 171, PALM[0]), (236, 170, CLOTH[0]), (358, 172, CLOTH[0])):
        for x in range(20):
            for y in range(3):
                put(x0 + x - y, y0 + y, c if (x // 3) % 2 else CLOTH[1])
    return cv


def build_sheet():
    used = {}
    for name, x, y, w, h, frames, _g in SPRITES:                    # no two of them on the same place
        for cx in range(x // 8, (x + w * frames) // 8):
            for cy in range(y // 8, (y + h) // 8):
                assert used.setdefault((cx, cy), name) == name and cx < SHEET_W // 8 and cy < SHEET_H // 8, name
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            im.paste(sprite_frame(name, i).image(), (x + i * w, y))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), SAND[0]: sand().image(), WATER[0]: water().image(), FAR[0]: far().image()}
    for f, im in files.items():
        im.save(os.path.join(out, f))
        if preview:
            im.resize((im.width * 4, im.height * 4), Image.NEAREST).save(os.path.join(ROOT, "build", "x", os.path.basename(f)))
    return sorted(files)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(GAME, "art"))
    ap.add_argument("--preview", action="store_true", help="also write 4x previews in build/x")
    a = ap.parse_args(argv)
    for f in write_all(a.out, a.preview):
        print("wrote %s/%s" % (a.out, f))


if __name__ == "__main__":
    main()
