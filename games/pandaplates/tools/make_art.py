#!/usr/bin/env python3
"""Panda Plates: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and panorama is drawn here with
games/common/tools/house_style.py. The sheet layout (SPRITES) is shared with build_assets.py.

Writes, in the art folder (default games/pandaplates/art):
  sprites.png          the panda, the plates (their wobble is computed: a tilted disc, wobble()), the dishes, the props
  tiles/stage.png      the painted backcloth, the floor and the audience, 512x512 (a line is stage y & 511)
  tiles/curtain.png    the curtain: a 64-px period of its body, hem and two pelmets (4:3, a phone held upright)

    python3 games/pandaplates/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pandaplates/LICENSE.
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
SHEET_W, SHEET_H = 256, 256
# name, x, y, w, h, frames, palette group (hero: OBJ 0, players 2-4 = OBJ 1, 4, 5; plate: OBJ 2, 7; props: OBJ 6)
SPRITES = [
    ("hero_idle", 0, 0, 32, 32, 2, "hero"),
    ("hero_run", 64, 0, 32, 32, 4, "hero"),
    ("hero_shake", 192, 0, 32, 32, 2, "hero"),
    ("hero_cheer", 0, 32, 32, 32, 2, "hero"),
    ("hero_worry", 64, 32, 32, 32, 2, "hero"),
    ("hero_down", 128, 32, 32, 32, 2, "hero"),
    ("hero_icon", 192, 32, 16, 16, 1, "hero"),       # the title's player slots, the score, the results
    ("hero_flag", 208, 32, 16, 16, 2, "hero"),       # 2 to 4 players: on the pole of a plate, whose it is
    ("plate0", 0, 64, 32, 24, 4, "plate"),           # calm: it spins flat
    ("plate1", 128, 64, 32, 24, 4, "plate"),         # the wobble, 3 levels of 4 phases
    ("plate2", 0, 88, 32, 24, 4, "plate"),
    ("plate3", 128, 88, 32, 24, 4, "plate"),
    ("tumble", 0, 112, 32, 32, 4, "plate"),          # falling off its pole
    ("shard", 128, 112, 8, 8, 4, "plate"),
    ("wreck", 160, 112, 24, 16, 1, "plate"),         # what is left of the plate that broke
    ("pole", 0, 144, 8, 64, 1, "props"),             # bamboo, a node every 32 px (drawn in pieces)
    ("trim", 8, 144, 8, 64, 1, "props"),             # the curtain's gold edge
    ("steamer", 16, 144, 24, 24, 1, "props"),
    ("soup", 40, 144, 24, 16, 1, "props"),
    ("steam", 64, 144, 8, 16, 2, "props"),
    ("star", 80, 144, 16, 16, 2, "props"),
    ("bang", 112, 144, 8, 16, 2, "props"),           # the warnings over a plate: gold, red
    ("arrow", 128, 144, 16, 16, 1, "props"),
    ("hand", 144, 144, 16, 16, 2, "props"),          # "tap here"
    ("flower", 176, 144, 8, 8, 2, "props"),
    ("sweat", 192, 144, 8, 8, 1, "props"),
    ("puff", 200, 144, 8, 8, 3, "props"),
    ("dpad", 224, 144, 16, 16, 2, "props"),          # "go there": its right arm lit (the kit's glyph has no direction)
    ("num", 16, 176, 8, 16, 11, "props"),            # + 0 .. 9, gold: the points
]
STAGE = ("tiles/stage.png", 512, 512)
CURTAIN = ("tiles/curtain.png", 64, 128)             # 0: the body (8), 8: the hem (24), 32: the pelmet (32), 64: tall (64)

# ---- the colours ---------------------------------------------------------------------------------------------------------
OUT = (30, 18, 48)                                                              # the panda's outline
FUR = [(255, 252, 244), (238, 234, 230), (204, 204, 218), (160, 162, 188)]
INK = [(92, 84, 116), (66, 58, 88), (48, 40, 68), (38, 28, 56)]                 # its black: a warm violet, never black
RED = [(255, 142, 104), (232, 64, 52), (184, 34, 52), (128, 20, 50)]            # the waistcoat and the hat: the player's hue
GOLD = [(255, 238, 150), (250, 206, 74), (196, 132, 34)]
WHITE = hs.HOUSE["white"][0]
CHINA = [(255, 255, 255), (228, 236, 246), (180, 198, 222), (116, 134, 174)]
BLUE = [(92, 140, 226), (44, 78, 172)]
P_OUT = (24, 24, 56)
BAMBOO = [(206, 232, 116), (140, 192, 74), (84, 142, 62), (40, 86, 54)]
TAN = [(248, 220, 160), (216, 168, 100), (150, 100, 56)]
PINK = (255, 150, 160)


# ---- the panda -------------------------------------------------------------------------------------------------------------
def limb(cv, ax, ay, bx, by, r=2.3):
    hs.capsule(cv, ax, ay, bx, by, r, INK)


def head(cv, cx, cy, mood="calm", look=(1, 0)):
    """The head: ears, a little red pillbox hat, the patches, the eyes, the snout. cx, cy: its centre."""
    for ex in (-8, 8):
        hs.ellipse(cv, cx + ex, cy - 6.5, 3.4, 3.4, INK)
    hs.ellipse(cv, cx, cy, 10.2, 8.4, FUR)
    # the hat, tilted a little to one side
    hx = int(cx) - 1
    cv.rect(hx - 3, int(cy) - 11, hx + 4, int(cy) - 8, RED[1])
    cv.rect(hx - 3, int(cy) - 11, hx, int(cy) - 11, RED[0])
    cv.rect(hx + 3, int(cy) - 11, hx + 4, int(cy) - 8, RED[2])
    cv.rect(hx - 3, int(cy) - 8, hx + 4, int(cy) - 8, GOLD[1])
    x0, y0 = int(cx) + look[0], int(cy) + look[1]
    for s in (-1, 1):                                               # the patches
        hs.ellipse(cv, x0 + s * 4.4 + 0.5, y0 + 0.6, 2.9, 3.3, INK, flat=INK[2])
    if mood == "happy":                                             # ^ ^
        for s in (-5, 3):
            cv.set(x0 + s, y0 + 1, WHITE), cv.set(x0 + s + 1, y0, WHITE), cv.set(x0 + s + 2, y0 + 1, WHITE)
    elif mood == "sad":
        for s in (-5, 3):
            cv.rect(x0 + s, y0 + 1, x0 + s + 2, y0 + 1, WHITE)
        cv.set(x0 - 5, y0 + 2, WHITE), cv.set(x0 + 5, y0 + 2, WHITE)
    elif mood == "scared":
        for s in (-5, 4):
            cv.rect(x0 + s, y0 - 1, x0 + s + 1, y0 + 2, WHITE)
        cv.set(x0 - 4, y0 + 1, INK[3]), cv.set(x0 + 4, y0 + 1, INK[3])
    elif mood == "blink":
        for s in (-5, 3):
            cv.rect(x0 + s, y0 + 1, x0 + s + 2, y0 + 1, FUR[3])
    else:
        for s in (-5, 4):
            cv.rect(x0 + s, y0 - 1, x0 + s + 1, y0 + 1, WHITE)
            cv.set(x0 + s + (1 if look[0] >= 0 else 0), y0 + (0 if look[1] >= 0 else -1), INK[3])
    cv.rect(x0 - 1, y0 + 3, x0 + 1, y0 + 3, INK[3])                 # the nose
    cv.set(x0, y0 + 4, INK[3])
    if mood in ("happy", "scared"):
        cv.rect(x0 - 1, y0 + 5, x0 + 1, y0 + 6, RED[2])
    elif mood == "sad":
        cv.set(x0 - 1, y0 + 6, INK[2]), cv.set(x0, y0 + 5, INK[2]), cv.set(x0 + 1, y0 + 6, INK[2])
    else:
        cv.set(x0 - 1, y0 + 5, INK[2]), cv.set(x0 + 1, y0 + 5, INK[2])
    cv.set(x0 - 7, y0 + 4, PINK), cv.set(x0 - 6, y0 + 4, PINK), cv.set(x0 + 6, y0 + 4, PINK), cv.set(x0 + 7, y0 + 4, PINK)


def torso(cv, cx, cy, lean=0):
    hs.ellipse(cv, cx, cy, 7.2, 6.0, FUR)
    for y in range(int(cy) - 5, int(cy) + 5):                       # the open waistcoat, its gold buttons
        for x in range(int(cx) - 8, int(cx) + 8):
            if cv.get(x, y) in FUR and abs(x + 0.5 - cx - lean) > 1.6 + (y - cy + 5) * 0.16:
                cv.set(x, y, RED[0] if x < cx - 5 and y < cy else RED[1] if x < cx + 4 else RED[2])
    cv.set(int(cx) - 3 + lean, int(cy), GOLD[1]), cv.set(int(cx) - 3 + lean, int(cy) + 2, GOLD[1])


def panda(pose, f=0):
    cv = Canvas(32, 32)
    if pose == "idle":
        for x in (11.5, 20.5):
            hs.ellipse(cv, x, 28.8, 3.6, 2.4, INK)
        torso(cv, 16, 23 + f * 0.5)
        limb(cv, 9.5, 20 + f, 8.5, 25 + f), limb(cv, 22.5, 20 + f, 23.5, 25 + f)
        head(cv, 16, 11.5 + f, "calm", (0, -1))
    elif pose == "run":
        b = (0, 1, 0, 1)[f]
        a = ((8, 24, 20), (12, 20, 16), (22, 9, 13), (18, 13, 17))[f]       # the feet, one behind
        limb(cv, 14, 25, a[0], 28.4 - (1 if f == 0 else 0), 2.6), limb(cv, 18, 25, a[1], 28.4 - (1 if f == 2 else 0), 2.6)
        torso(cv, 16, 22 + b, 2)
        s = (-3, 0, 3, 0)[f]
        limb(cv, 11, 20 + b, 8 - s, 23 + b), limb(cv, 21, 20 + b, 24 + s, 22 + b)
        head(cv, 18, 11 + b, "calm", (2, 0))
    elif pose == "shake":                                           # both hands on the pole (x 27), pulling
        k = (-1, 1)[f]
        hs.ellipse(cv, 9.5, 28.8, 3.6, 2.4, INK), hs.ellipse(cv, 18.5, 28.8, 3.6, 2.4, INK)
        torso(cv, 14 + k * 0.5, 23, 2)
        head(cv, 14 + k, 11.5, "calm", (2, -1))
        limb(cv, 18, 20, 26, 18 + k * 2), limb(cv, 17, 23, 26, 23 + k * 2)
    elif pose == "cheer":
        dy = -f * 2
        for x in (11.5, 20.5):
            hs.ellipse(cv, x, 28.8 + dy, 3.4, 2.4, INK)
        torso(cv, 16, 23 + dy)
        limb(cv, 9, 21 + dy, 4.0, 12 + dy - f), limb(cv, 23, 21 + dy, 28.0, 12 + dy - f)
        head(cv, 16, 13.5 + dy, "happy", (0, 0))
    elif pose == "worry":
        for x in (11.5, 20.5):
            hs.ellipse(cv, x, 28.8, 3.6, 2.4, INK)
        torso(cv, 16, 23)
        head(cv, 16 + f, 12, "scared", (0, 0))
        limb(cv, 8, 22, 6.5 + f, 16), limb(cv, 24, 22, 25.5 + f, 16)
    else:                                                           # down: it sits, the ears low, a tear
        limb(cv, 12, 27, 6, 28.6, 2.6), limb(cv, 20, 27, 26, 28.6, 2.6)
        torso(cv, 16, 24.5)
        limb(cv, 10, 23, 10.5, 27), limb(cv, 22, 23, 21.5, 27)
        head(cv, 16, 14.5 + f, "sad", (0, 1))
    cv.outline(OUT)
    return cv


def hero_flag(f):
    """a pennant in the player's hue, tied to a pole at its left"""
    cv = Canvas(16, 16)
    for x in range(12):
        h = 5 - x * 5 // 12
        y = 7 + ((0, 0, 1, 1, 1, 0, 0, 0, -1, -1, 0, 0) if f == 0 else (0, 0, 0, -1, -1, 0, 0, 1, 1, 1, 0, 0))[x]
        cv.rect(1 + x, y - h, 1 + x, y + h, RED[1])
        cv.set(1 + x, y - h, RED[0]), cv.set(1 + x, y + h, RED[2])
    cv.rect(1, 2, 2, 12, GOLD[1])
    cv.outline(OUT)
    return cv


def hero_icon():
    cv = Canvas(16, 16)
    for x in (2, 11):                                               # the ears
        cv.rect(x, 3, x + 2, 6, INK[1]), cv.rect(x, 3, x + 1, 3, INK[0])
    hs.ellipse(cv, 8, 9.4, 6.4, 5.2, FUR)
    cv.rect(5, 1, 10, 4, RED[1]), cv.rect(5, 1, 7, 1, RED[0]), cv.rect(9, 2, 10, 3, RED[2]), cv.rect(5, 4, 10, 4, GOLD[1])
    for x in (3, 10):                                               # the patches, an eye in each
        cv.rect(x, 7, x + 2, 11, INK[2])
        cv.set(x + 1, 8, WHITE), cv.set(x + 1, 9, WHITE)
    cv.rect(7, 11, 8, 11, INK[3])
    cv.outline(OUT)
    return cv


# ---- the plates: a disc on its pole, seen from a little above, its axis tilted by `tilt` toward `phase`, turned by `spin` ----
VIEW = math.radians(25)
R = 13.2


def disc(cv, cx, cy, tilt, phase, spin):
    nx, ny, nz = math.sin(tilt) * math.cos(phase), math.cos(tilt), math.sin(tilt) * math.sin(phase)
    ce, se = math.cos(VIEW), math.sin(VIEW)
    den = nz * ce / ny + se
    if abs(den) < 0.10:
        den = 0.10 if den >= 0 else -0.10
    # the tilted plate's own axes, for the pattern
    ux, uy = ny, -nx
    un = math.hypot(ux, uy)
    ux, uy = ux / un, uy / un
    vx, vy, vz = ny * 0 - nz * uy, nz * ux - 0, nx * uy - ny * ux
    top = []
    for y in range(cv.h):
        for x in range(cv.w):
            X, sy = x + 0.5 - cx, y + 0.5 - cy
            Z = (sy - nx * X * ce / ny) / den
            Y = -(nx * X + nz * Z) / ny
            r = math.sqrt(X * X + Y * Y + Z * Z)
            if r <= R:
                a = math.atan2(X * vx + Y * vy + Z * vz, X * ux + Y * uy) + spin
                top.append((x, y, r, a, X))
    for dy in (2, 1):                                               # its thickness, under it
        for x, y, r, a, X in top:
            cv.set(x, y + dy, CHINA[3] if dy == 2 else CHINA[2])
    for x, y, r, a, X in top:
        if den < 0:                                                 # we see its underside
            c = CHINA[2] if r > 5 else CHINA[3]
        elif r > R - 1.5:
            c = CHINA[0] if X < 4 else CHINA[1]
        elif r > R - 5.2:
            k = (a / (2 * math.pi) * 6) % 1.0
            c = BLUE[0] if k < 0.34 else BLUE[1] if k < 0.5 else CHINA[1]
        elif r > R - 6.2:
            c = CHINA[2]
        else:
            c = CHINA[1] if X < 2 else CHINA[2]
        cv.set(x, y, c)


def plate(level, f):
    cv = Canvas(32, 24)
    tilt = math.radians((0.5, 10, 18, 28)[level])
    disc(cv, 16, 12, tilt, math.pi * 2 * f / 4 + 0.35, f * math.pi / 12 if level == 0 else -f * math.pi / 6)
    cv.outline(P_OUT)
    return cv


def tumble(f):
    """The plate falling, end over end: an ellipse turning."""
    cv = Canvas(32, 32)
    a = math.pi * f / 4 + 0.4
    for y in range(32):
        for x in range(32):
            X, Y = x + 0.5 - 16, y + 0.5 - 16
            u, v = X * math.cos(a) + Y * math.sin(a), -X * math.sin(a) + Y * math.cos(a)
            r = math.hypot(u / 12.8, v / 6.4)
            if r <= 1:
                k = (math.atan2(v / 6.4, u / 12.8) / (2 * math.pi) * 6 + f * 0.5) % 1.0
                cv.set(x, y, CHINA[0] if r > 0.86 else (BLUE[0] if k < 0.34 else BLUE[1] if k < 0.5 else CHINA[1])
                       if r > 0.6 else CHINA[2])
    cv.outline(P_OUT)
    return cv


def shard(f):
    cv = Canvas(8, 8)
    pts = (((2, 1), (6, 3), (3, 6)), ((1, 3), (5, 1), (6, 5)), ((2, 2), (6, 2), (4, 6)), ((1, 5), (4, 1), (6, 6)))[f]
    for y in range(8):
        for x in range(8):
            s = [(pts[(i + 1) % 3][0] - pts[i][0]) * (y - pts[i][1]) - (pts[(i + 1) % 3][1] - pts[i][1]) * (x - pts[i][0])
                 for i in range(3)]
            if all(v >= 0 for v in s) or all(v <= 0 for v in s):
                cv.set(x, y, BLUE[0] if (x + y + f) % 4 == 0 else CHINA[0] if x + y < 7 else CHINA[1])
    cv.outline(P_OUT)
    return cv


def wreck():
    cv = Canvas(24, 16)
    for y in range(16):
        for x in range(24):
            r = math.hypot((x + 0.5 - 12) / 9.0, (y + 0.5 - 8) / 5.6)
            if r > 1:
                continue
            crack = abs((x - 12) - (1, -1, 2, 0)[(y // 2) % 4]) <= 1
            if crack:
                continue
            cv.set(x, y, CHINA[0] if r > 0.82 else BLUE[0] if r > 0.52 else CHINA[1])
    cv.outline(P_OUT)
    return cv


# ---- the props ---------------------------------------------------------------------------------------------------------------
def pole():
    cv = Canvas(8, 64)
    for y in range(64):
        for x in range(2, 6):
            cv.set(x, y, BAMBOO[x - 2])
        cv.set(1, y, BAMBOO[3]), cv.set(6, y, P_OUT)
        n = y % 32
        if n == 0:
            for x in range(1, 7):
                cv.set(x, y, BAMBOO[3])
        elif n in (1, 31):
            for x in range(1, 7):
                cv.set(x, y, BAMBOO[0] if x < 4 else BAMBOO[1])
    return cv


def trim():
    """The curtain's gold cord, along its edge."""
    cv = Canvas(8, 64)
    for y in range(64):
        for x in range(1, 6):
            k = (x + y) % 6
            cv.set(x, y, GOLD[0] if k == 0 else GOLD[1] if k < 4 else TAN[2])
        cv.set(0, y, P_OUT), cv.set(6, y, P_OUT)
    return cv


def steamer():
    """Two bamboo steamers and their buns: a heavy load."""
    cv = Canvas(24, 24)
    for bx in (6.5, 12, 17.5):                                      # the buns
        hs.ellipse(cv, bx, 5.6, 3.6, 3.2, [WHITE, WHITE, TAN[0], TAN[0]])
        cv.set(int(bx), 3, TAN[1])
    for y0 in (7, 14):
        cv.rect(2, y0, 21, y0 + 6, TAN[1])
        cv.rect(2, y0, 21, y0, TAN[0]), cv.rect(2, y0 + 6, 21, y0 + 6, TAN[2])
        for x in range(4, 21, 4):
            cv.rect(x, y0 + 2, x, y0 + 4, TAN[2])
        cv.rect(18, y0 + 1, 21, y0 + 5, TAN[2])
        cv.rect(2, y0 + 1, 3, y0 + 5, TAN[0])
    cv.outline(P_OUT)
    return cv


def soup():
    cv = Canvas(24, 16)
    for y in range(5, 14):
        w = 9.4 - max(0, y - 8) * 1.1
        for x in range(24):
            if abs(x + 0.5 - 12) <= w:
                cv.set(x, y, RED[1] if x < 16 else RED[2])
    for x in range(24):                                             # the rim's band and the broth
        if abs(x + 0.5 - 12) <= 9.4:
            cv.set(x, 7, GOLD[1] if x % 4 < 2 else RED[1])
    hs.ellipse(cv, 12, 5, 9.6, 2.6, GOLD, flat=WHITE)
    hs.ellipse(cv, 12, 5.2, 8.0, 1.8, GOLD, flat=GOLD[2])
    cv.rect(8, 4, 10, 5, BAMBOO[1]), cv.rect(14, 5, 15, 5, WHITE), cv.set(6, 5, GOLD[1]), cv.set(12, 6, GOLD[1])
    cv.outline(P_OUT)
    return cv


def steam(f):
    cv = Canvas(8, 16)
    for y in range(16):
        x = 3 + int(round(1.7 * math.sin(y * 0.62 + f * math.pi)))
        if hs.checker(x, y, f) or 4 < y < 12:
            cv.set(x, y, WHITE)
            if 5 < y < 11:
                cv.set(x + 1, y, TAN[0])
    return cv


def star(f):
    cv = Canvas(16, 16)
    k = (1.0, 0.72)[f]
    for y in range(16):
        for x in range(16):
            X, Y = (x + 0.5 - 8) / k, y + 0.5 - 8.4
            r, a = math.hypot(X, Y), math.atan2(X, -Y)
            m = abs(((a / (2 * math.pi) * 5) + 0.5) % 1.0 - 0.5) * 2
            if r <= 7.0 - 3.9 * m:
                cv.set(x, y, WHITE if X < -1 and Y < -1 and r < 3.4 else GOLD[0] if X + Y < 1 else GOLD[1])
    cv.outline(TAN[2])
    cv.outline(P_OUT)
    return cv


def bang(f):
    cv = Canvas(8, 16)
    a, b = (GOLD[0], GOLD[1]) if f == 0 else (RED[0], RED[1])
    for y in range(2, 9):
        w = 1 if y < 6 else 0
        cv.rect(3 - w, y, 4 + w, y, b)
        cv.set(3 - w, y, a)
    cv.rect(3, 11, 4, 12, b), cv.set(3, 11, a)
    cv.outline(P_OUT, diag=True)
    return cv


def arrow():
    cv = Canvas(16, 16)
    cv.rect(6, 2, 9, 7, GOLD[1]), cv.rect(6, 2, 7, 7, GOLD[0])
    for i in range(6):
        cv.rect(2 + i, 8 + i, 13 - i, 8 + i, GOLD[1])
        cv.set(2 + i, 8 + i, GOLD[0])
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
        cv.rect(x, 6 + y, x, 8 + y, TAN[0])
    cv.rect(11, 8 + y, 12, 12 + y, TAN[0]), cv.rect(5, 13 + y, 11, 13 + y, RED[1])
    cv.outline(P_OUT)
    return cv


def dpad(f):
    cv = Canvas(16, 16)
    cv.rect(6, 2, 9, 13, WHITE), cv.rect(2, 6, 13, 9, WHITE)
    cv.rect(6, 12, 9, 13, TAN[0]), cv.rect(2, 9, 5, 9, TAN[0]), cv.rect(7, 7, 8, 8, TAN[2])
    for i in range(3):
        cv.rect(10 + i, 6, 10 + i, 9, GOLD[1] if not f else RED[1])
    cv.rect(13, 6, 13, 9, GOLD[1] if not f else RED[1])
    cv.outline(P_OUT)
    return cv


def flower(f):
    cv = Canvas(8, 8)
    for x, y in ((3, 1), (1, 3), (5, 3), (3, 5)):
        cv.rect(x, y, x + 1, y + 1, RED[0] if f == 0 else WHITE)
    cv.rect(3, 3, 4, 4, GOLD[1])
    cv.outline(RED[2] if f == 0 else TAN[1])
    return cv


def sweat():
    cv = Canvas(8, 8)
    cv.set(3, 1, WHITE), cv.rect(3, 2, 4, 3, WHITE), cv.rect(2, 4, 5, 5, WHITE), cv.rect(3, 6, 4, 6, WHITE)
    cv.outline(P_OUT)
    return cv


def puff(f):
    cv = Canvas(8, 8)
    r = [1.8, 2.8, 3.6][f]
    for y in range(8):
        for x in range(8):
            d = math.hypot(x + 0.5 - 4, y + 0.5 - 4)
            if d < r and (f == 0 or hs.checker(x, y, f)):
                cv.set(x, y, WHITE if d < r - 1 else TAN[0])
    return cv


DIGIT = {"+": "000 010 111 010 000", "0": "111 101 101 101 111", "1": "010 110 010 010 111", "2": "111 001 111 100 111",
         "3": "111 001 111 001 111", "4": "101 101 111 001 001", "5": "111 100 111 001 111", "6": "111 100 111 101 111",
         "7": "111 001 001 010 010", "8": "111 101 111 101 111", "9": "111 101 111 001 111"}


def num(f):
    cv = Canvas(8, 16)
    rows = DIGIT["+0123456789"[f]].split()
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c == "1":
                cv.rect(1 + x * 2, 2 + y * 2, 2 + x * 2, 3 + y * 2, GOLD[0] if y < 2 else GOLD[1])
    cv.outline(P_OUT, diag=True)
    return cv


def sprite_frame(name, i):
    if name == "hero_icon":
        return hero_icon()
    if name == "hero_flag":
        return hero_flag(i)
    if name.startswith("hero_"):
        return panda(name[5:], i)
    if name[:-1] == "plate":
        return plate(int(name[-1]), i)
    f = {"tumble": tumble, "shard": shard, "steam": steam, "star": star, "bang": bang, "hand": hand, "dpad": dpad,
         "flower": flower, "puff": puff, "num": num}.get(name)
    if f:
        return f(i)
    return {"pole": pole, "trim": trim, "steamer": steamer, "soup": soup, "arrow": arrow, "sweat": sweat, "wreck": wreck}[name]()


# ---- the stage: the backcloth (its sky is the raster's gradient), the floor, the lip, the audience -----------------------------
FLOOR_Y, LIP_Y, AUD_Y = 184, 204, 218                               # stage lines
POLES = [62 + 28 * i for i in range(8)]                             # game.h POLE_X0, POLE_DX


def stage():
    W, H = STAGE[1], STAGE[2]
    cv = Canvas(W, H)
    rng = random.Random(8)

    def put(x, y, c):                                               # stage coordinates: -200 .. 311
        cv.set(x % W, y % H, c)

    def rect(x0, y0, x1, y1, c):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                put(x, y, c)

    # the moon, a painted disc: two low tones (the plates in front of it stay the brightest thing)
    moon = [(120, 150, 164), (108, 138, 156)]
    for y in range(-60, 60):
        for x in range(-60, 60):
            d = math.hypot(x, y)
            if d < 46:
                put(160 + x, 70 + y, moon[0] if d < 40 else moon[1])
    for mx, my, r in ((146, 56, 7), (174, 82, 10), (164, 44, 4), (140, 86, 5)):
        for y in range(-r, r + 1):
            for x in range(-r, r + 1):
                if x * x + y * y <= r * r:
                    put(mx + x, my + y, moon[1])
    # painted clouds (the upper ones only a phone held upright shows)
    cl = [(98, 128, 150), (84, 114, 140)]
    for cx, cy, n in ((64, 40, 4), (246, 104, 5), (250, 18, 3), (90, -60, 5), (226, -104, 5), (120, -140, 4), (420, 60, 5),
                      (430, -80, 4), (30, -110, 3), (350, 20, 4)):
        for i in range(n):                                          # puffs, the middle ones higher, a flat base
            r = 5 + 3 * min(i, n - 1 - i) + (i * 3 + n) % 3
            for y in range(-r, 1):
                for x in range(-r - 4, r + 5):
                    if (x / (r + 4.0)) ** 2 + (y / float(r)) ** 2 <= 1:
                        put(cx + i * 9 - n * 5 + x, cy + y, cl[0])
        rect(cx - n * 5 - 7, cy + 1, cx + n * 4 + 1, cy + 2, cl[1])
    # the peaks of a river country, two ranges, mist at their feet
    far, near = [(110, 128, 142), (100, 118, 136)], [(78, 104, 118), (68, 92, 110)]
    for (c, peaks) in ((far, ((20, 34, 118), (92, 26, 104), (138, 20, 128), (196, 30, 112), (268, 36, 100), (330, 30, 120),
                              (396, 34, 106), (462, 28, 122))),
                       (near, ((54, 24, 140), (112, 30, 148), (176, 22, 152), (232, 28, 140), (300, 26, 146), (364, 30, 142),
                               (430, 26, 150), (500, 28, 144)))):
        for px, w, top in peaks:
            for y in range(top, FLOOR_Y):
                k = (y - top) / float(FLOOR_Y - top)
                half = w * (0.30 + 0.70 * k ** 0.6) * min(1.0, 0.35 + (y - top) / 12.0)
                half += 1.5 * math.sin(y * 0.5 + px)
                for x in range(int(-half), int(half) + 1):
                    put(px + x, y, c[0] if x < half * 0.2 else c[1])
    mist = (146, 150, 150)
    for x in range(W):
        h = 168 + int(3 * math.sin(x * 2 * math.pi / 128) + 2 * math.sin(x * 2 * math.pi / 64 + 1))
        for y in range(h, FLOOR_Y):
            put(x, y, mist)
        for y in range(h - 6, h):
            if hs.dither_ok(x, y, 16 - (h - y) * 2 - 2):
                put(x, y, mist)
    # the lanterns' strings, high over the stage (a phone held upright)
    lan = [(214, 128, 84), (178, 84, 72), (120, 52, 66), (232, 176, 110)]
    for lx, y1 in ((78, -122), (122, -146), (198, -150), (242, -118), (400, -130), (480, -146)):
        rect(lx, -200, lx, y1 - 11, (60, 66, 92))
        for y in range(-10, 11):
            for x in range(-11, 12):
                if (x / 11.0) ** 2 + (y / 9.5) ** 2 <= 1:
                    put(lx + x, y1 + y, lan[2] if abs(y) > 8 or x > 7 else lan[3] if (x + 11) % 5 == 0 else
                        lan[0] if x < 1 else lan[1])
        rect(lx - 4, y1 - 11, lx + 4, y1 - 10, lan[2]), rect(lx - 4, y1 + 10, lx + 4, y1 + 11, lan[2])
        rect(lx, y1 + 12, lx, y1 + 18, lan[0])
    # the floor: boards in perspective
    wood = [(206, 150, 98), (184, 126, 80), (160, 104, 68), (112, 68, 54)]
    for y in range(FLOOR_Y, LIP_Y):
        for x in range(W):
            c = wood[1] if ((x + 512) // 32) % 2 == 0 else wood[2]
            if y == FLOOR_Y:
                c = wood[3]
            elif y == FLOOR_Y + 1:
                c = wood[0]
            elif x % 32 == 0:
                c = wood[3]
            elif x % 32 == 1:
                c = wood[0]
            put(x, y, c)
    for px in POLES:                                                # the poles' stands, their shadows
        for y in range(-3, 4):
            for x in range(-9, 10):
                if (x / 9.0) ** 2 + (y / 3.2) ** 2 <= 1:
                    put(px + x + 2, 196 + y, wood[3])
        for y in range(-3, 3):
            for x in range(-7, 8):
                if (x / 7.0) ** 2 + (y / 2.6) ** 2 <= 1:
                    put(px + x, 194 + y, (92, 40, 60) if y > 0 else (178, 60, 66) if x < 3 else (140, 44, 62))
    # the lip: red lacquer, gold lines
    lac = [(178, 60, 66), (140, 44, 62), (92, 40, 60)]
    for x in range(W):
        for y in range(LIP_Y, AUD_Y):
            put(x, y, (232, 176, 110) if y in (LIP_Y, AUD_Y - 2) else lac[2] if y == AUD_Y - 1 else
                lac[0] if y < LIP_Y + 3 else lac[1])           # (plain: the title's join line is on it)
    # the audience: rows of heads and ears in the dark, each row darker and bigger
    rows = [((52, 48, 84), 224, 22), ((40, 36, 68), 246, 28), ((30, 26, 54), 272, 34), ((22, 18, 42), 300, 40)]
    rect(0, AUD_Y, W - 1, 311, rows[0][0])
    for x in range(W):
        for y in range(AUD_Y, 224):
            put(x, y, (58, 52, 90))
    for k, (c, y0, step) in enumerate(rows):
        n = W // step
        for i in range(n):
            cx, r, kind = i * W // n + rng.randint(-2, 2), step * 0.36, rng.randint(0, 4)
            for y in range(int(y0 - r), 312):
                for x in range(int(-step * 0.62), int(step * 0.62) + 1):
                    d = math.hypot(x, y - y0)
                    body = y > y0 + r * 0.5 and abs(x) <= step * 0.36 + (y - y0 - r * 0.5) * 0.9
                    if d <= r or body:
                        put(cx + x, y, c)
            for s in (-1, 1):                                       # the ears: bears, bunnies, cats, a crest
                for y in range(-int(r * 1.9), 1):
                    for x in range(-int(r), int(r) + 1):
                        e = False
                        if kind in (0, 3):
                            e = math.hypot(x, y + r * 0.75) < r * 0.42
                        elif kind == 1:
                            e = (x / (r * 0.24)) ** 2 + ((y + r * 1.1) / (r * 0.8)) ** 2 < 1
                        elif kind == 2:
                            e = y < -r * 0.3 and abs(x) < (y + r * 1.35) * 0.55
                        elif kind == 4:
                            e = s > 0 and abs(x + r * 0.7) < 2 and y > -r * 1.4
                        if e:
                            put(cx + int(s * r * 0.62) + x, y0 + y, c)
    return cv


# ---- the curtain: a period of 64 px -------------------------------------------------------------------------------------------
def curtain():
    cv = Canvas(CURTAIN[1], CURTAIN[2])
    C = [(196, 52, 64), (168, 38, 58), (138, 28, 52), (106, 20, 46), (80, 16, 42)]
    prof = [2, 2, 1, 1, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 4, 3, 2, 1, 1, 1, 0, 1, 1, 2, 2, 2, 2, 3, 3, 3, 4, 3]

    def fold(x, dx=0):
        return prof[(x + dx) % 32]

    for x in range(64):
        for y in range(0, 8):
            cv.set(x, y, C[fold(x)])
        for y in range(8, 32):                                      # the hem: a gold band, a fringe
            c = C[min(4, fold(x) + (1 if y > 26 else 0))]
            if 17 <= y <= 19:
                c = GOLD[1] if fold(x) < 3 else GOLD[2]
            elif y == 20:
                c = TAN[2]
            elif y >= 25:
                c = (GOLD[1] if fold(x) < 2 else GOLD[2]) if x % 2 == 0 else TAN[2]
            cv.set(x, y, c)
    for y0, h in ((32, 32), (64, 64)):                              # the pelmets: swags, a gold band, a fringe
        for y in range(h):
            for x in range(64):
                sag = (1 - ((x - 31.5) / 32.0) ** 2) * h * 0.32
                k = (y - sag) / (h / 5.0)
                b = int(math.floor(k * 1.0)) % 2
                s = 1 if b == 0 else 2
                f = (k % 1.0)
                s = s + (1 if f > 0.8 else 0) - (1 if f < 0.2 else 0)
                if min(x, 63 - x) < 2:
                    s = 3
                c = C[max(0, min(4, s + 1))]
                if y >= h - 5:
                    c = (GOLD[1] if (x // 4) % 2 else GOLD[2]) if x % 2 == 0 else TAN[2]
                elif y >= h - 8:
                    c = GOLD[0] if y == h - 8 else GOLD[1] if y == h - 7 else GOLD[2]
                elif y == h - 9:
                    c = C[4]
                cv.set(x, y0 + y, c)
    return cv


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            im.paste(sprite_frame(name, i).image(), (x + i * w, y))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), STAGE[0]: stage().image(), CURTAIN[0]: curtain().image()}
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
