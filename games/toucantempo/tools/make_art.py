#!/usr/bin/env python3
"""Toucan Tempo: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and panorama is drawn here with
games/common/tools/house_style.py. The sheet layout (SPRITES) is shared with build_assets.py.

Writes, in the art folder (default games/toucantempo/art):
  sprites.png          the toucan, the jaguar, the band (cricket, frog, sloth, macaw), the logs, the berries, the props
  tiles/jungle.png     the clearing: trunks (they repeat upwards on a phone held upright), bushes, the ground, 512x296
  tiles/canopy.png     the leaves at the top of the screen, a period of 128 px
  tiles/track.png      the vine the berries hang on, the way that leads to it (5 tiles)

    python3 games/toucantempo/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE.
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
SHEET_W, SHEET_H = 320, 224
# name, x, y, w, h, frames, palette group (hero: OBJ 0, players 2-4 = OBJ 1, 4, 5; jag: OBJ 2; band: OBJ 6; props: OBJ 7)
SPRITES = [
    ("hero_idle", 0, 0, 40, 40, 2, "hero"),
    ("hero_strike", 80, 0, 40, 40, 2, "hero"),       # the log on the right (flipped: the left one): down, back up
    ("hero_cheer", 160, 0, 40, 40, 2, "hero"),
    ("hero_oops", 240, 0, 40, 40, 1, "hero"),
    ("hero_sad", 280, 0, 40, 40, 1, "hero"),
    ("hero_icon", 256, 40, 16, 16, 1, "hero"),       # the title's player slots, the track, the score, the results
    ("jag_idle", 0, 40, 40, 40, 2, "jag"),
    ("jag_strike", 80, 40, 40, 40, 2, "jag"),
    ("jag_nod", 160, 40, 40, 40, 1, "jag"),
    ("jag_icon", 240, 40, 16, 16, 1, "jag"),
    ("cricket", 0, 80, 32, 32, 2, "band"),           # at rest, playing
    ("frog", 64, 80, 32, 32, 2, "band"),
    ("sloth", 128, 80, 32, 32, 2, "band"),
    ("macaw", 192, 80, 32, 32, 2, "band"),
    ("armadillo", 0, 176, 32, 32, 4, "band"),        # at rest, playing its marimba, a ball that rolls (2)
    ("log_low", 0, 112, 24, 24, 2, "props"),
    ("log_high", 48, 112, 24, 24, 2, "props"),
    ("berry", 96, 112, 16, 16, 4, "props"),          # low, high, their gold ones
    ("splat", 160, 112, 16, 16, 2, "props"),
    ("turn", 192, 112, 16, 16, 2, "props"),          # an arrow: whose turn it is
    ("crack", 128, 176, 24, 24, 1, "props"),         # over a log: one more mistake breaks the phrase
    ("broken", 152, 176, 24, 24, 2, "props"),        # a log split in two: the low one, the high one
    ("sweat", 200, 176, 8, 8, 1, "props"),
    ("hand", 256, 112, 16, 16, 2, "props"),          # "tap here"
    ("moon", 288, 112, 16, 16, 1, "props"),          # an echo phrase
    ("tune", 304, 112, 16, 16, 1, "props"),          # a music note
    ("stump", 0, 136, 64, 32, 1, "props"),
    ("branch", 64, 136, 64, 16, 1, "props"),
    ("perch", 64, 152, 32, 16, 1, "props"),
    ("cross", 192, 160, 16, 16, 1, "props"),
    ("puff", 104, 152, 8, 8, 3, "props"),
    ("glow", 128, 152, 8, 8, 2, "props"),            # the fireflies of the night
    ("beam", 112, 160, 8, 8, 1, "props"),            # the time's line through both lanes, a piece
    ("dpad", 160, 160, 16, 16, 2, "props"),          # "this one": the D-pad, its left arm lit
    ("num", 144, 144, 8, 16, 12, "props"),           # + 0 .. 9 x, gold: the points
]
JUNGLE = ("tiles/jungle.png", 512, 296)              # a line is a stage line
CANOPY = ("tiles/canopy.png", 128, 40)
TRACK = ("tiles/track.png", 40, 8)

# ---- the colours ---------------------------------------------------------------------------------------------------------
OUT = (28, 18, 50)
INK = [(112, 104, 146), (72, 62, 104), (50, 42, 78)]                            # the toucan's black: a violet navy
BEAK = [(255, 228, 104), (255, 166, 48), (238, 104, 40), (170, 56, 46)]         # the player's hue
BIB = [(255, 252, 236), (244, 230, 200), (206, 190, 184)]
RING = [(96, 208, 240), (44, 132, 206)]
STICK = [(226, 178, 118), (150, 100, 66)]
WHITE = (255, 255, 255)
FUR = [(250, 214, 138), (226, 172, 92), (184, 126, 70), (122, 76, 56)]
SPOT = (92, 54, 54)
MUZ = [(255, 244, 220), (228, 204, 176)]
TIE = [(232, 74, 66), (164, 34, 58)]
NOSE = (238, 130, 134)
GRN = [(178, 230, 98), (98, 182, 74), (46, 116, 70)]
RED = [(246, 92, 66), (176, 42, 60)]
BLU = [(78, 152, 238), (42, 84, 168)]
YEL = (255, 216, 84)
CRM = (255, 246, 224)
TAN = [(210, 174, 130), (156, 114, 86), (100, 68, 66)]
B_OUT = (34, 26, 52)
P_OUT = (24, 24, 56)
R3 = [(255, 140, 120), (232, 60, 62), (156, 28, 62)]
B3 = [(140, 214, 255), (56, 138, 232), (32, 72, 164)]
W3 = [(224, 170, 108), (168, 112, 68), (104, 62, 52)]
GOLD = [(255, 240, 150), (250, 196, 64)]
PANEL = (42, 68, 118)                               # the house panel's navy (house_ui.h HU_FILL)
LEAF = [(136, 206, 84), (52, 128, 72)]


# ---- the toucan --------------------------------------------------------------------------------------------------------------
def beak(cv, x, y, tilt=0.0, gape=0):
    """The big beak, from its root (x, y) to the right; tilt: how far its tip drops (px); gape: open by so much."""
    n = 17
    for i in range(n):
        k = i / float(n - 1)
        mid = y + tilt * k + 3.4 * k * k
        half = 4.9 * math.sqrt(max(0.0, 1 - (k * 0.93) ** 3))
        for part in ((-1, 1) if gape else (0,)):
            for yy in range(int(math.floor(mid - half)), int(math.ceil(mid + half)) + 1):
                d = yy + 0.5 - mid
                if abs(d) > half or (part < 0 and d > -0.2) or (part > 0 and d < 0.2):
                    continue
                c = BEAK[0] if d < -half * 0.35 else BEAK[1] if d < half * 0.35 else BEAK[2]
                if k > 0.80:
                    c = INK[2] if d > -half * 0.3 else INK[1]
                elif abs(d) < 0.6 and not gape and k < 0.7:
                    c = BEAK[3]
                cv.set(int(x + i), int(yy + part * gape * k * 1.5 + (0.5 if part > 0 else 0)), c)


def wing(cv, ax, ay, bx, by, tip=None):
    """A wing and the stick it holds, to `tip`."""
    if tip:
        n = 24
        for i in range(n + 1):
            x, y = bx + (tip[0] - bx) * i / n, by + (tip[1] - by) * i / n
            cv.set(int(x), int(y), STICK[0]), cv.set(int(x), int(y) + 1, STICK[1])
        hs.ellipse(cv, tip[0], tip[1], 2.0, 2.0, BIB + [BIB[2]])
    hs.capsule(cv, ax, ay, bx, by, 2.9, INK + [INK[2]])
    cv.set(int(bx), int(by) - 2, INK[0])


def toucan_head(cv, cx, cy, tilt=0.0, mood="calm", gape=0):
    for k, (dx, dy) in enumerate(((-3, -10), (-6, -8), (0, -10))):             # the tuft
        hs.capsule(cv, cx - 1, cy - 6, cx + dx - 1, cy + dy, 1.2, INK + [INK[2]])
    beak(cv, cx + 5, cy + 0.5, tilt, gape)
    hs.ellipse(cv, cx, cy, 8.6, 8.2, INK + [INK[2]])
    hs.ellipse(cv, cx + 3.6, cy + 1.6, 5.0, 5.8, BIB + [BIB[2]])
    ex, ey = int(cx + 3), int(cy - 1)
    hs.ellipse(cv, ex + 0.5, ey + 0.5, 3.6, 3.6, RING + [RING[1], RING[1]])
    if mood == "happy":
        cv.set(ex - 2, ey + 1, OUT), cv.set(ex - 1, ey, OUT), cv.rect(ex, ey - 1, ex + 1, ey - 1, OUT)
        cv.set(ex + 2, ey, OUT), cv.set(ex + 3, ey + 1, OUT)
    elif mood == "oops":
        for i in range(-2, 3):
            cv.set(ex + i, ey + i, OUT), cv.set(ex + i, ey - i, OUT)
    elif mood == "sad":
        cv.rect(ex - 1, ey, ex + 2, ey + 1, OUT), cv.rect(ex - 2, ey - 2, ex + 3, ey - 1, INK[2])
        cv.set(ex, ey + 4, WHITE), cv.set(ex, ey + 5, RING[0])
    else:
        cv.rect(ex - 1, ey - 1, ex + 1, ey + 2, OUT), cv.set(ex + 2, ey, OUT), cv.set(ex + 2, ey + 1, OUT)
        cv.set(ex, ey - 1, WHITE), cv.set(ex + 1, ey - 1, WHITE), cv.set(ex + 1, ey, WHITE)


def toucan_body(cv, cx, cy, squat=0):
    hs.capsule(cv, cx - 7, cy + 4, cx - 12, cy + 8, 2.6, INK + [INK[2]])       # the tail
    hs.ellipse(cv, cx, cy, 9.6, 9.6 - squat, INK + [INK[2]])
    hs.ellipse(cv, cx + 3, cy - 2, 6.2, 7.0 - squat, BIB + [BIB[2]])
    for x in range(int(cx) - 3, int(cx) + 9):                                   # the scarf, in the beak's colours
        for dy, c in ((-8, BEAK[1]), (-7, BEAK[2]), (-6, BEAK[3])):
            y = int(cy + dy + abs(x - cx - 3) * -0.12)
            if cv.get(x, y) is not None:
                cv.set(x, y, c)


def feet(cv, cx, y):
    for x in (cx - 4, cx + 3):
        cv.rect(x, y - 1, x + 2, y, BEAK[2]), cv.set(x + 3, y, BEAK[1])


def toucan(pose, f=0):
    cv = Canvas(40, 40)
    if pose == "idle":
        b = f
        toucan_body(cv, 17, 28 + b, b)
        wing(cv, 9, 25 + b, 6, 29 + b, (3, 24 + b * 2))
        toucan_head(cv, 16, 13 + b * 2, 0)
        wing(cv, 24, 25 + b, 28, 29 + b, (34, 24 + b * 2))
    elif pose == "strike":                                      # the right wing comes down on the log
        toucan_body(cv, 18, 29, 1)
        if f == 0:
            wing(cv, 10, 25, 5, 24, (3, 16))
            toucan_head(cv, 18, 15, 4)
            wing(cv, 25, 26, 30, 29, (34, 33))
        else:
            wing(cv, 10, 25, 5, 26, (3, 19))
            toucan_head(cv, 17.5, 14, 2)
            wing(cv, 25, 26, 30, 27, (35, 25))
    elif pose == "cheer":
        dy = -f * 2
        feet(cv, 16, 39 + dy)
        toucan_body(cv, 17, 28 + dy)
        wing(cv, 9, 24 + dy, 4, 17 + dy, (3, 9 + dy - f))
        toucan_head(cv, 16, 14 + dy, -5, "happy", 1)
        wing(cv, 25, 25 + dy, 32, 24 + dy, (37, 27 + dy - f * 3))
    elif pose == "oops":
        toucan_body(cv, 17, 28)
        wing(cv, 9, 25, 4, 23, (3, 31))
        toucan_head(cv, 15, 14, -2, "oops", 1)
        wing(cv, 25, 25, 32, 24, (37, 31))
        for x, y in ((3, 6), (33, 5), (8, 2)):                  # feathers fly
            cv.set(x, y, INK[1]), cv.set(x + 1, y - 1, INK[1]), cv.set(x + 2, y - 1, INK[0])
    else:                                                       # sad: it sits, the beak on its chest
        feet(cv, 18, 39)
        toucan_body(cv, 17, 30, 1)
        wing(cv, 9, 28, 7, 35)
        toucan_head(cv, 16, 18, 5, "sad")
        wing(cv, 25, 29, 27, 35)
    cv.outline(OUT)
    return cv


def hero_icon():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 6, 8, 4.8, 5.4, INK + [INK[2]])
    cv.rect(6, 7, 9, 12, BIB[0]), cv.rect(6, 12, 8, 12, BIB[1])
    for i in range(7):
        y0, y1 = 5 + i // 3, 10 - (i > 5) + (i > 3)
        cv.rect(8 + i, y0 + 1, 8 + i, y1, BEAK[1]), cv.set(8 + i, y0 + 1, BEAK[0]), cv.set(8 + i, y1, BEAK[2])
    cv.rect(13, 8, 14, 11, INK[2])
    cv.rect(5, 5, 7, 8, RING[0]), cv.rect(6, 6, 7, 7, OUT), cv.set(6, 6, WHITE)
    cv.rect(3, 2, 4, 3, INK[1])
    cv.outline(OUT)
    return cv


# ---- the jaguar, who calls -----------------------------------------------------------------------------------------------------
def paw(cv, ax, ay, bx, by, tip=None):
    if tip:
        for i in range(21):
            x, y = bx + (tip[0] - bx) * i / 20.0, by + (tip[1] - by) * i / 20.0
            cv.set(int(x), int(y), STICK[0]), cv.set(int(x), int(y) + 1, STICK[1])
        hs.ellipse(cv, tip[0], tip[1], 2.0, 2.0, [MUZ[0], MUZ[0], MUZ[1], MUZ[1]])
    hs.capsule(cv, ax, ay, bx, by, 3.0, FUR)
    hs.ellipse(cv, bx, by, 2.6, 2.6, [MUZ[0], MUZ[0], MUZ[1], MUZ[1]])


def jaguar(pose, f=0):
    cv = Canvas(40, 40)
    b = f if pose == "idle" else 1 if pose == "strike" else 0
    hs.ellipse(cv, 20, 31 + b * 0.5, 11.5, 9.5, FUR)
    hs.ellipse(cv, 20, 33, 6.4, 7.0, [MUZ[0], MUZ[0], MUZ[1], MUZ[1]])
    for x, y in ((11, 28), (12, 33), (28, 28), (27, 33), (14, 25)):
        cv.rect(x, y + b, x + 1, y + 1 + b, SPOT)
    cv.rect(16, 23 + b, 23, 26 + b, TIE[0]), cv.rect(19, 23 + b, 20, 26 + b, TIE[1])                    # the bow tie
    cv.rect(14, 22 + b, 15, 27 + b, TIE[0]), cv.rect(24, 22 + b, 25, 27 + b, TIE[1])
    hy = 12 + b
    if pose == "strike":
        if f == 0:
            paw(cv, 10, 28, 5, 26, (3, 18)), paw(cv, 30, 28, 33, 30, (36, 34))
        else:
            paw(cv, 10, 28, 5, 27, (3, 20)), paw(cv, 30, 28, 34, 28, (37, 25))
    elif pose == "nod":
        paw(cv, 10, 28, 5, 23, (2, 14)), paw(cv, 30, 28, 35, 23, (38, 14))
    else:
        paw(cv, 10, 28 + b, 6, 31 + b, (2, 25 + b * 2)), paw(cv, 30, 28 + b, 34, 31 + b, (38, 25 + b * 2))
    for ex in (-9, 9):                                          # the ears
        hs.ellipse(cv, 20 + ex, hy - 7, 4.0, 4.0, FUR)
        hs.ellipse(cv, 20 + ex, hy - 6.6, 2.0, 2.2, None, flat=SPOT)
    hs.ellipse(cv, 20, hy, 12.4, 10.4, FUR)
    for x, y in ((13, -8), (19, -9), (25, -8), (16, -6), (22, -6), (9, -1), (30, -1), (10, 3), (29, 3)):
        cv.rect(x, hy + y, x + 1, hy + y + (1 if y > -6 else 0), SPOT)
    hs.ellipse(cv, 20, hy + 5, 6.8, 4.8, [MUZ[0], MUZ[0], MUZ[1], MUZ[1]])
    cv.rect(18, hy + 1, 21, hy + 2, NOSE), cv.rect(19, hy + 3, 20, hy + 3, NOSE)
    cv.rect(19, hy + 4, 20, hy + 5, SPOT)
    if pose == "nod":                                           # pleased: the eyes shut, a wide smile
        for s in (12, 24):
            cv.set(s, hy - 1, SPOT), cv.rect(s + 1, hy - 2, s + 2, hy - 2, SPOT), cv.set(s + 3, hy - 1, SPOT)
        cv.rect(16, hy + 6, 23, hy + 6, SPOT), cv.rect(17, hy + 7, 22, hy + 8, TIE[0])
    else:
        look = 1 if pose == "strike" else 0
        for s in (12, 24):
            cv.rect(s, hy - 3, s + 3, hy, WHITE)
            cv.rect(s + 1 + look, hy - 2 + look, s + 2 + look, hy - 1 + look, OUT)
            cv.rect(s, hy - 4, s + 3, hy - 4, SPOT)
        cv.rect(17, hy + 6, 18, hy + 6, SPOT), cv.rect(21, hy + 6, 22, hy + 6, SPOT)
    cv.outline(OUT)
    return cv


def jag_icon():
    cv = Canvas(16, 16)
    for x in (2, 11):
        cv.rect(x, 2, x + 2, 5, FUR[1]), cv.set(x + 1, 4, SPOT)
    hs.ellipse(cv, 8, 8.6, 6.4, 5.4, FUR)
    cv.rect(5, 10, 10, 12, MUZ[0]), cv.rect(7, 9, 8, 10, NOSE), cv.rect(6, 12, 9, 12, SPOT)
    cv.rect(4, 7, 5, 8, OUT), cv.rect(10, 7, 11, 8, OUT), cv.set(4, 7, WHITE), cv.set(10, 7, WHITE)
    cv.set(7, 4, SPOT), cv.set(9, 4, SPOT), cv.set(5, 5, SPOT), cv.set(11, 5, SPOT)
    cv.outline(OUT)
    return cv


# ---- the band ---------------------------------------------------------------------------------------------------------------------
def eyes(cv, xs, y, c=B_OUT, ring=CRM):
    for x in xs:
        cv.rect(x, y, x + 2, y + 2, ring), cv.rect(x + 1, y + 1, x + 1, y + 2, c)


def cricket(f):
    """It rubs a maraca, its feelers wave."""
    cv = Canvas(32, 32)
    lime = [YEL, GRN[0], GRN[1], GRN[2]]
    for s, x in ((-1, 14), (1, 19)):                            # the feelers
        for i in range(9):
            cv.set(int(x + s * (i * 0.5 + (f * i * i) * 0.03)), 9 - i, GRN[2])
    hs.capsule(cv, 9, 25, 5, 15, 1.8, lime), hs.capsule(cv, 5, 15, 3, 29, 1.2, lime)        # the big hind leg
    hs.ellipse(cv, 15, 23, 7.0, 7.4, lime)
    for y in (22, 25, 28):
        cv.rect(12, y, 19, y, GRN[2])
    hs.ellipse(cv, 16.5, 12.5, 6.8, 6.0, lime)
    eyes(cv, (13, 18), 10)
    cv.rect(15, 16, 18, 16, GRN[2])
    mx, my = (26, 13) if f else (25, 18)
    hs.capsule(cv, 20, 22, mx - 1, my + 5, 1.5, lime)
    cv.rect(mx - 1, my + 2, mx, my + 6, TAN[1])
    hs.ellipse(cv, mx, my - 1, 3.8, 4.0, [YEL, RED[0], RED[0], RED[1]])
    cv.set(mx - 2, my - 1, YEL), cv.set(mx + 1, my, YEL)
    cv.outline(B_OUT)
    return cv


def frog(f):
    """Its throat swells with each croak."""
    cv = Canvas(32, 32)
    g = [GRN[0], GRN[1], GRN[1], GRN[2]]
    hs.ellipse(cv, 7, 26, 5.4, 4.6, g), hs.ellipse(cv, 25, 26, 5.4, 4.6, g)
    hs.ellipse(cv, 16, 22, 9.6, 8.6, g)
    for x in (9, 23):
        hs.ellipse(cv, x, 9 - f, 4.4, 4.4, g)
        hs.ellipse(cv, x + 0.5, 8.6 - f, 2.8, 2.8, None, flat=RED[0])
        cv.rect(x, 7 - f, x, 10 - f, B_OUT), cv.set(x - 1, 7 - f, CRM)
    hs.ellipse(cv, 16, 14 - f, 11.6, 6.4, g)
    if f:
        hs.ellipse(cv, 16, 22, 9.4, 7.0, [CRM, CRM, YEL, YEL])
        cv.rect(9, 15, 23, 15, B_OUT), cv.rect(12, 16, 20, 16, RED[1])
    else:
        hs.ellipse(cv, 16, 23, 5.4, 5.6, [CRM, CRM, YEL, YEL])
        cv.rect(8, 15, 24, 15, GRN[2]), cv.set(7, 14, GRN[2]), cv.set(25, 14, GRN[2])
    for x in (4, 9, 20, 25):
        cv.rect(x, 30, x + 2, 30, YEL)
    cv.outline(B_OUT)
    return cv


def sloth(f):
    """It hangs from its branch by one arm and plucks a gourd, slowly."""
    cv = Canvas(32, 32)
    hs.capsule(cv, 9, 1, 10, 13, 2.4, [TAN[0]] + TAN), hs.capsule(cv, 24, 1, 21, 13, 2.0, [TAN[0]] + TAN)
    hs.ellipse(cv, 16, 20 + f, 9.0, 8.6, [TAN[0]] + TAN)
    hs.ellipse(cv, 21, 24 + f, 6.0, 5.4, [YEL, YEL, RED[0], RED[1]])            # the gourd, its neck, its string
    for i in range(9):
        cv.set(18 - i, 20 + f - i // 2, TAN[2]), cv.set(18 - i, 21 + f - i // 2, YEL)
    hs.ellipse(cv, 21, 24 + f, 1.6, 1.6, None, flat=B_OUT)
    hs.capsule(cv, 24, 17 + f, 26 - f * 3, 24 + f, 1.8, [TAN[0]] + TAN)
    hy = 12 + f
    hs.ellipse(cv, 15, hy, 7.6, 6.8, [TAN[0]] + TAN)
    hs.ellipse(cv, 15, hy + 0.8, 5.6, 4.8, None, flat=CRM)
    for s in (-1, 1):
        cv.rect(15 + s * 3 - 1, hy - 1, 15 + s * 3, hy, TAN[2]), cv.set(15 + s * 4, hy + 1, TAN[2])
    cv.rect(14, hy + 1, 15, hy + 1, B_OUT)
    if f:
        cv.rect(13, hy + 3, 16, hy + 4, RED[1])
    else:
        cv.rect(13, hy + 3, 16, hy + 3, TAN[1])
    cv.outline(B_OUT)
    return cv


def macaw(f):
    """The singer."""
    cv = Canvas(32, 32)
    r = [YEL, RED[0], RED[0], RED[1]]
    hs.capsule(cv, 12, 24, 9, 30, 2.0, [BLU[0], BLU[0], BLU[1], BLU[1]])
    hs.ellipse(cv, 15, 20, 7.0, 8.4, [RED[0], RED[0], RED[0], RED[1]])
    if f:
        hs.capsule(cv, 9, 17, 3, 11, 3.0, [YEL, BLU[0], BLU[0], BLU[1]]), hs.capsule(cv, 21, 18, 27, 13, 2.8, [YEL, BLU[0], BLU[0], BLU[1]])
        cv.rect(8, 17, 10, 18, YEL)
    else:
        hs.capsule(cv, 9, 17, 9, 25, 2.8, [BLU[0], BLU[0], BLU[0], BLU[1]]), cv.rect(8, 16, 11, 18, YEL)
    hy = 9 - f
    hs.ellipse(cv, 15.5, hy, 7.0, 6.4, [RED[0], RED[0], RED[0], RED[1]])
    hs.ellipse(cv, 18, hy + 1, 3.6, 3.6, None, flat=CRM)
    cv.rect(17, hy - 1, 18, hy + 1, B_OUT), cv.set(17, hy - 1, CRM)
    cv.rect(21, hy - 2, 24, hy + 1, CRM), cv.rect(24, hy, 26, hy + 3, CRM), cv.set(25, hy + 4, CRM)
    cv.rect(21, hy + 3 + f * 2, 23, hy + 4 + f * 2, B_OUT), cv.rect(20, hy + 3 + f, 21, hy + 4 + f, B_OUT)
    for x in (12, 17):
        cv.rect(x, 28, x + 2, 29, TAN[2])
    cv.outline(B_OUT)
    return cv


def armadillo(f):
    """The guest of the dawn: it rolls in along the branch, unrolls and plays a little marimba."""
    cv = Canvas(32, 32)
    shell = [CRM, TAN[0], TAN[1], TAN[2]]
    if f >= 2:                                                  # the ball, its bands turning
        hs.ellipse(cv, 16, 21, 8.6, 8.6, shell)
        for k in range(3):
            a = k * math.pi / 3 + (f - 2) * math.pi / 6
            for i in range(-7, 8):
                cv.set(int(16 + i * math.cos(a)), int(21 + i * math.sin(a)), TAN[2])
        hs.ellipse(cv, 16, 21, 2.6, 2.6, None, flat=CRM)
        cv.outline(B_OUT)
        return cv
    hs.capsule(cv, 5, 25, 1.5, 28.5, 1.2, [TAN[1]] * 4)                             # the tail
    hs.ellipse(cv, 11, 21, 9.0, 8.4, shell)
    for x in (6, 10, 14):                                       # the shell's bands
        for y in range(13, 28):
            u = x + int((y - 21) ** 2 * -0.03) + 1
            if cv.get(u, y) is not None:
                cv.set(u, y, TAN[2])
    b = f
    hs.capsule(cv, 14, 9 + b, 12, 4 + b, 1.6, [CRM, TAN[0], TAN[0], TAN[1]])        # the ears
    hs.capsule(cv, 18, 8 + b, 18, 3 + b, 1.6, [CRM, TAN[0], TAN[0], TAN[1]])
    hs.ellipse(cv, 17.5, 12.5 + b, 5.6, 4.8, [CRM, CRM, TAN[0], TAN[0]])
    hs.capsule(cv, 20, 14 + b, 25, 15.5 + b, 2.0, [CRM, CRM, TAN[0], TAN[0]])       # the snout
    cv.rect(26, 14 + b, 27, 15 + b, B_OUT)
    if f:
        cv.rect(18, 12 + b, 20, 12 + b, B_OUT)
    else:
        cv.rect(18, 10, 20, 12, CRM), cv.rect(19, 11, 20, 12, B_OUT)
    for x, c in ((17, RED[0]), (20, YEL), (23, GRN[1]), (26, BLU[0])):                 # the marimba
        cv.rect(x, 24, x + 2, 27, c), cv.set(x, 24, CRM)
    cv.rect(17, 28, 28, 28, TAN[2]), cv.rect(18, 29, 18, 30, TAN[2]), cv.rect(27, 29, 27, 30, TAN[2])
    tip = (24, 22) if f else (28, 18)
    hs.capsule(cv, 16, 20, 19, 20 + f, 1.5, [CRM, TAN[0], TAN[0], TAN[1]])
    n = 8
    for i in range(n + 1):
        cv.set(int(20 + (tip[0] - 20) * i / n), int(20 + f + (tip[1] - 20 - f) * i / n), TAN[2])
    cv.rect(tip[0] - 1, tip[1] - 1, tip[0] + 1, tip[1] + 1, RED[0])
    for x in (6, 12):
        cv.rect(x, 28, x + 2, 29, TAN[1])
    cv.outline(B_OUT)
    return cv


# ---- the logs, the berries ------------------------------------------------------------------------------------------------------------
def log(high, f):
    """A hollow log standing on its end, a band in its colour, its berry on it. f: just struck."""
    cv = Canvas(24, 24)
    c = B3 if high else R3
    top = 6 + f
    for x in range(2, 22):
        k = (x - 2) / 19.0
        w = W3[0] if k < 0.18 else W3[1] if k < 0.72 else W3[2]
        bot = 20 + int(round(2.2 * math.sqrt(max(0.0, 1 - ((x - 11.5) / 9.8) ** 2))))
        cv.rect(x, top, x, bot, w)
        band = c[0] if k < 0.18 else c[1] if k < 0.72 else c[2]
        d = int(round(2.0 * math.sqrt(max(0.0, 1 - ((x - 11.5) / 9.8) ** 2))))
        cv.rect(x, top + 3 + d, x, top + 8 + d, band)
        if x % 5 == 0:
            cv.set(x, bot - 2, W3[2]), cv.set(x, bot - 3, W3[2])
    hs.ellipse(cv, 12, top, 10, 3.8, None, flat=W3[0])
    hs.ellipse(cv, 12, top + 0.3, 8, 2.6, None, flat=GOLD[0] if f else W3[2])
    if not f:
        hs.ellipse(cv, 12, top + 0.9, 6.4, 1.7, None, flat=P_OUT)
    if high:
        for i in range(4):
            cv.rect(12 - i, top + 5 + i, 12 + i, top + 5 + i, WHITE), cv.rect(12 - i, top + 11 - i, 12 + i, top + 11 - i, WHITE)
    else:
        hs.ellipse(cv, 12, top + 8.2, 3.2, 3.2, None, flat=WHITE)
    cv.outline(P_OUT)
    return cv


def berry(k):
    """0 the low log's: round and red; 1 the high log's: a blue diamond; 2, 3 the same in gold."""
    cv = Canvas(16, 16)
    c = (R3, B3)[k & 1] if k < 2 else [WHITE, GOLD[0], GOLD[1]]
    if k & 1 == 0:
        hs.ellipse(cv, 8, 9, 5.8, 5.6, [c[0], c[1], c[1], c[2]])
        cv.rect(5, 2, 7, 3, LEAF[0]), cv.rect(3, 2, 4, 2, LEAF[1]), cv.set(8, 3, LEAF[1])
    else:
        for y in range(3, 16):
            h = 6.6 - abs(y - 9) * 0.98
            for x in range(16):
                d = x + 0.5 - 8
                if abs(d) <= h:
                    cv.set(x, y, c[0] if d + (y - 9) < -3 else c[1] if d + (y - 9) < 4 else c[2])
        cv.rect(8, 2, 10, 3, LEAF[0]), cv.rect(11, 2, 12, 2, LEAF[1])
    cv.set(6, 7, WHITE), cv.set(5, 8, WHITE)
    cv.outline(P_OUT)
    return cv


def splat(f):
    cv = Canvas(16, 16)
    for a in range(8):
        t = a * math.pi / 4 + 0.2
        for r in ((3, 4, 5) if f == 0 else (5, 6)):
            cv.set(int(8 + r * math.cos(t)), int(8 + r * math.sin(t)), WHITE if r < 5 else GOLD[a & 1])
    if f == 0:
        hs.ellipse(cv, 8, 8, 2.6, 2.6, None, flat=WHITE)
    return cv


def turn(f):
    """A fat arrow pointing down: this one plays now."""
    cv = Canvas(16, 16)
    cv.rect(6, 2, 9, 7, GOLD[0])
    for i in range(6):
        cv.rect(2 + i, 8 + i, 13 - i, 8 + i, GOLD[1] if i > 2 else GOLD[0])
    if f:
        cv.rect(6, 2, 7, 7, WHITE)
    cv.outline(P_OUT)
    return cv


CRACK = [(8, 7), (9, 8), (8, 9), (9, 10), (10, 11), (9, 12), (8, 13), (9, 14), (10, 15), (10, 16), (9, 17), (7, 14), (6, 15), (6, 16),
         (11, 11), (12, 10), (13, 10), (11, 16), (12, 17)]


def crack():
    """A crack down a log (drawn over it), lit on one side."""
    cv = Canvas(24, 24)
    for x, y in CRACK:
        cv.set(x + 1, y, WHITE)
    for x, y in CRACK:
        cv.set(x, y, P_OUT), cv.set(x, y + 1, P_OUT)
    return cv


def broken(high):
    """The log in two halves that fall apart, splinters between them."""
    src, cv = log(high, 0), Canvas(24, 24)
    edge = [11, 12, 10, 12, 11, 9, 11, 12, 10, 11]
    for y in range(24):
        for x in range(24):
            c = src.get(x, y)
            if not c:
                continue
            cut = edge[y % 10]
            d = (23 - y) // 6                                   # the farther up, the farther apart
            if x < cut - 1:
                nx, ny = x - d, y + (x < 6 and d > 1)
            elif x > cut + 1:
                nx, ny = x + d, y + (x > 17 and d > 1)
            else:
                continue
            if 0 <= nx < 24 and 0 <= ny < 24:
                cv.set(nx, ny, c)
    cv.outline(P_OUT)
    for x, y in ((11, 17), (12, 14), (12, 20)):
        cv.set(x, y, W3[0])
    return cv


def sweat():
    cv = Canvas(8, 8)
    for y, (a, b) in enumerate(((3, 3), (3, 4), (2, 4), (2, 5), (2, 5), (3, 4))):
        cv.rect(a, y + 1, b, y + 1, B3[0])
    cv.set(3, 4, WHITE), cv.set(3, 3, WHITE)
    cv.outline(P_OUT)
    return cv


def hand(f):
    """A white glove, its finger up: tap here."""
    cv = Canvas(16, 16)
    y = 1 if f else 0
    cv.rect(6, 1 + y, 7, 8 + y, WHITE)
    cv.rect(4, 7 + y, 12, 12 + y, WHITE), cv.rect(8, 5 + y, 11, 7 + y, WHITE)
    cv.rect(2, 7 + y, 4, 9 + y, WHITE)
    for x in (8, 10):
        cv.rect(x, 6 + y, x, 8 + y, W3[0])
    cv.rect(11, 8 + y, 12, 12 + y, W3[0]), cv.rect(5, 13 + y, 11, 13 + y, R3[1])
    cv.outline(P_OUT)
    return cv


def moon():
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            if math.hypot(x + 0.5 - 8, y + 0.5 - 8) < 6.4 and math.hypot(x + 0.5 - 11, y + 0.5 - 6.4) > 5.2:
                cv.set(x, y, GOLD[0] if x < 6 else GOLD[1])
    cv.outline(P_OUT)
    return cv


def tune():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 5, 12, 2.8, 2.2, None, flat=GOLD[1])
    cv.rect(7, 3, 8, 12, GOLD[0]), cv.rect(9, 3, 11, 4, GOLD[0]), cv.rect(11, 5, 12, 7, GOLD[1])
    cv.outline(P_OUT)
    return cv


def stump():
    """The jaguar's stand: a wide stump, its rings on top, leaves at its foot."""
    cv = Canvas(64, 32)
    for x in range(4, 60):
        k = (x - 4) / 55.0
        c = W3[0] if k < 0.12 else W3[1] if k < 0.7 else W3[2]
        cv.rect(x, 7, x, 31, c)
        if x % 9 in (0, 1) and 7 < x < 56:
            cv.rect(x, 14 + x % 4, x, 26, W3[2])
    hs.ellipse(cv, 32, 7, 28, 6.0, None, flat=W3[0])
    for r in (0.76, 0.5, 0.22):
        for a in range(200):
            t = a * math.pi / 100
            cv.set(int(32 + 28 * r * math.cos(t)), int(7 + 6.0 * r * math.sin(t)), W3[1])
    for i, x in enumerate(range(1, 64, 6)):
        hs.ellipse(cv, x + 1, 30 - (i % 3), 4.6, 4.0, [LEAF[0], LEAF[1], LEAF[1], LEAF[1]])
    cv.outline(P_OUT)
    return cv


def branch():
    """From the screen's left edge, its end free (flipped for the right one)."""
    cv = Canvas(64, 16)
    for x in range(0, 60):
        y = 7 + 1.5 * math.sin(x * 0.12)
        h = 3.6 - x * 0.035
        for yy in range(int(y - h), int(y + h) + 1):
            cv.set(x, yy, W3[0] if yy < y - h * 0.4 else W3[1] if yy < y + h * 0.4 else W3[2])
    for lx, ly, s in ((14, 3, 1), (24, 12, -1), (50, 3, 1), (58, 9, 1)):
        hs.ellipse(cv, lx, ly, 5.0, 2.6, [LEAF[0], LEAF[0], LEAF[1], LEAF[1]])
    cv.outline(P_OUT)
    return cv


def perch():
    """A big leaf: the frog's and the cricket's seat."""
    cv = Canvas(32, 16)
    hs.ellipse(cv, 16, 6, 14.6, 4.8, [LEAF[0], LEAF[0], LEAF[0], LEAF[1]])
    for x in range(3, 29):
        cv.set(x, 6, LEAF[1])
    for x in range(14, 18):
        cv.rect(x, 11, x, 15, LEAF[1])
    cv.outline(P_OUT)
    return cv


def cross():
    """A note missed."""
    cv = Canvas(16, 16)
    for i in range(9):
        for k in (0, 1, 2):
            cv.set(3 + i + k - 1, 4 + i, R3[1 if k else 0]), cv.set(12 - i + k - 1, 4 + i, R3[1 if k else 0])
    cv.outline(P_OUT)
    return cv


def puff(f):
    cv = Canvas(8, 8)
    r = [1.8, 2.8, 3.6][f]
    for y in range(8):
        for x in range(8):
            d = math.hypot(x + 0.5 - 4, y + 0.5 - 4)
            if d < r and (f == 0 or hs.checker(x, y, f)):
                cv.set(x, y, WHITE if d < r - 1 else GOLD[0])
    return cv


def glow(f):
    cv = Canvas(8, 8)
    cv.rect(3, 3, 4, 4, GOLD[0])
    if f:
        for x, y in ((3, 2), (4, 2), (2, 3), (2, 4), (5, 3), (5, 4), (3, 5), (4, 5)):
            cv.set(x, y, GOLD[1])
        cv.rect(3, 3, 4, 4, WHITE)
    return cv


def dpad(f):
    cv = Canvas(16, 16)
    cv.rect(5, 1, 10, 14, P_OUT), cv.rect(1, 5, 14, 10, P_OUT)
    cv.rect(6, 2, 9, 13, WHITE), cv.rect(2, 6, 13, 9, WHITE)
    cv.rect(7, 7, 8, 8, B3[0])
    cv.rect(2, 6, 5, 9, R3[1] if f else R3[0])
    return cv


def beam():
    cv = Canvas(8, 8)
    cv.rect(3, 0, 4, 7, GOLD[0])
    return cv


DIGIT = {"+": "000 010 111 010 000", "0": "111 101 101 101 111", "1": "010 110 010 010 111", "2": "111 001 111 100 111",
         "3": "111 001 111 001 111", "4": "101 101 111 001 001", "5": "111 100 111 001 111", "6": "111 100 111 101 111",
         "7": "111 001 001 010 010", "8": "111 101 111 101 111", "9": "111 101 111 001 111", "x": "000 101 010 101 000"}


def num(f):
    cv = Canvas(8, 16)
    for y, r in enumerate(DIGIT["+0123456789x"[f]].split()):
        for x, c in enumerate(r):
            if c == "1":
                cv.rect(1 + x * 2, 2 + y * 2, 2 + x * 2, 3 + y * 2, GOLD[0] if y < 2 else GOLD[1])
    cv.outline(P_OUT, diag=True)
    return cv


def sprite_frame(name, i):
    if name == "hero_icon":
        return hero_icon()
    if name == "jag_icon":
        return jag_icon()
    if name.startswith("hero_"):
        return toucan(name[5:], i)
    if name.startswith("jag_"):
        return jaguar(name[4:], i)
    if name.startswith("log_"):
        return log(name == "log_high", i)
    f = {"cricket": cricket, "frog": frog, "sloth": sloth, "macaw": macaw, "armadillo": armadillo, "berry": berry, "splat": splat, "turn": turn,
         "broken": broken, "hand": hand, "puff": puff, "glow": glow, "num": num, "dpad": dpad}.get(name)
    if f:
        return f(i)
    return {"crack": crack, "sweat": sweat, "moon": moon, "tune": tune, "stump": stump, "branch": branch, "perch": perch, "cross": cross, "beam": beam}[name]()


# ---- the clearing (the sky is the raster's gradient) -------------------------------------------------------------------------------------
TRUNK_Y1, GROUND_Y = 104, 160                       # the trunks' lines 40 .. 103 repeat upwards; the ground from here
FAR = [(86, 142, 128), (74, 126, 118)]
MID = [(70, 132, 86), (50, 106, 78), (38, 84, 70)]
SOIL = [(202, 168, 112), (176, 138, 92), (140, 104, 76)]
GRASS = [(112, 170, 82), (80, 138, 72), (54, 104, 66), (38, 78, 60)]


def jungle():
    W, H = JUNGLE[1], JUNGLE[2]
    cv = Canvas(W, H)
    for x in range(W):                                          # far trunks: straight, so that their lines repeat
        for tx, w in ((20, 12), (58, 7), (92, 15), (120, 6)):
            d = (x % 128) - tx
            if 0 <= d < w:
                for y in range(0, GROUND_Y):
                    cv.set(x, y, FAR[0] if d < w * 0.6 else FAR[1])
    for x in range(W):                                          # two rows of bushes
        for step, r, y0, k in ((32, 21, 136, 1), (21.34, 15, 154, 0)):
            u = (x % step) - step / 2.0
            top = y0 - math.sqrt(max(0.0, r * r - u * u))
            for y in range(int(top), GROUND_Y + 8):
                cv.set(x, y, MID[2 - k] if y > top + 2 or k else MID[0])
                if k and y <= top + 1:
                    cv.set(x, y, MID[1])
    rng = random.Random(4)
    for y in range(GROUND_Y, H):                                # the ground: grass, a clearing of beaten earth
        for x in range(W):
            e = math.hypot((x - 160) / 150.0, (y - 206) / 32.0)
            band = GRASS[1] if y < 236 else GRASS[2] if y < 256 else GRASS[3]
            c = SOIL[0] if e < 0.93 else SOIL[1] if e < 1 else band
            cv.set(x, y, c)
    for x in range(W):                                          # the grass' edge against the bushes: blades
        h = (0, 2, 4, 1, 3, 5, 2, 0)[x % 8]
        for y in range(GROUND_Y - h, GROUND_Y + 2):
            cv.set(x, y, GRASS[0])
        for y0, a, b in ((236, 1, 2), (256, 2, 3)):
            for y in range(y0 - (3, 1, 0, 2, 4, 2, 1, 0)[x % 8], y0):
                cv.set(x, y, GRASS[b])
    tuft = [(0, 3), (1, 1), (2, 2), (3, 0), (4, 2), (5, 1)]
    for gx, gy in [(k * 64 + ox, oy) for k in range(8) for ox, oy in ((8, 176), (40, 200), (24, 224))]:
        if math.hypot((gx + 4 - 160) / 150.0, (gy - 206) / 32.0) > 1.08:
            for dx, dy in tuft:
                for y in range(gy + dy, gy + 5):
                    cv.set(gx + dx, y, GRASS[0])
    for px, py in ((72, 200), (248, 208), (104, 224), (216, 184)):              # pebbles
        cv.rect(px, py, px + 3, py + 1, SOIL[1]), cv.rect(px, py + 2, px + 3, py + 2, SOIL[2])
    del rng
    return cv


def canopy():
    """The leaves over it all: three rows of big leaves, dark at the top."""
    W, H = CANOPY[1], CANOPY[2]
    cv = Canvas(W, H)
    cols = [(38, 84, 70), (50, 106, 78), (70, 132, 86)]
    for k, (y0, step, r) in ((2, (18, 16, 15)), (1, (10, 21.34, 15)), (0, (0, 32, 17))):
        for i in range(int(round(W / step)) + 1):
            cx = i * step + k * 5
            for y in range(H):
                for x in range(int(cx - r), int(cx + r) + 1):
                    d = ((x - cx) / (r * 0.72)) ** 2 + ((y - y0) / (r * 1.25)) ** 2
                    if d <= 1:
                        vein = abs(x - cx) < 0.6 and y > y0
                        cv.set(x % W, y, cols[max(0, k - 1)] if vein or d > 0.86 else cols[k])
    return cv


def track():
    """0 the vine, 1 a knot (a beat), 2 the bar's first knot; the run-up: 3 dots, 4 dots with a beat's stone."""
    cv = Canvas(TRACK[1], TRACK[2])
    cv.rect(0, 0, TRACK[1] - 1, TRACK[2] - 1, PANEL)
    for t in range(3):
        for x in range(8):
            cv.set(t * 8 + x, 0 + (x // 4) % 2, (120, 190, 96)), cv.set(t * 8 + x, 1 + (x // 4) % 2, (62, 128, 84))
        if t:
            cv.rect(t * 8, 0, t * 8 + 1, 3 + t, (255, 246, 220) if t == 2 else (168, 200, 232))
    for t in (3, 4):
        cv.rect(t * 8 + 4, 0, t * 8 + 5, 1, (120, 150, 200))
        cv.rect(t * 8, 0, t * 8 + 1, 1, (120, 150, 200))
    cv.rect(4 * 8, 0, 4 * 8 + 2, 2, (168, 200, 232))
    return cv


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            im.paste(sprite_frame(name, i).image(), (x + i * w, y))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), JUNGLE[0]: jungle().image(), CANOPY[0]: canopy().image(), TRACK[0]: track().image()}
    for f, im in files.items():
        im.save(os.path.join(out, f))
        if preview:
            os.makedirs(os.path.join(out, "preview"), exist_ok=True)
            im.resize((im.width * 4, im.height * 4), Image.NEAREST).save(
                os.path.join(out, "preview", os.path.basename(f)))
    return sorted(files)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(GAME, "art"))
    ap.add_argument("--preview", action="store_true", help="also write 4x previews in <out>/preview")
    a = ap.parse_args(argv)
    for f in write_all(a.out, a.preview):
        print("wrote %s/%s" % (a.out, f))


if __name__ == "__main__":
    main()
