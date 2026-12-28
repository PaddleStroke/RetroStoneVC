#!/usr/bin/env python3
"""Capybara Ferry: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and tile is drawn here with games/common/tools/house_style.py.
The sheet layout (SPRITES) is shared with build_assets.py.

Writes, in the art folder (default games/capybaraferry/art):
  sprites.png          the capybara, the six passengers, the fruit and the props, the pier, the dolphin
  tiles/raft.png       the raft, level (the game turns it: a rotating layer), 256x64
  tiles/banks.png      the two banks, 512 wide (stage x & 511), a 256-line loop
  tiles/water.png      the ripples, a 128x64 loop

    python3 games/capybaraferry/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/capybaraferry/LICENSE.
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
# name, x, y, w, h, frames, palette group (build_assets.py OBJ_PAL)
SPRITES = [
    ("capy_idle", 0, 0, 32, 24, 2, "hero"),          # calm, a blink
    ("capy_walk", 64, 0, 32, 24, 4, "hero"),
    ("capy_reach", 192, 0, 32, 24, 1, "hero"),       # its nose to the water
    ("capy_doze", 224, 0, 32, 24, 1, "hero"),        # the end of a trip: nothing troubles a capybara
    ("capy_icon", 0, 24, 16, 16, 1, "hero"),
    ("duck", 16, 24, 16, 16, 3, "pa"),               # each passenger: sitting, a step, alarmed
    ("frog", 64, 24, 16, 16, 3, "pa"),
    ("goat", 112, 24, 24, 24, 3, "pa"),
    ("pig", 184, 24, 24, 16, 3, "pb"),
    ("sloth", 0, 48, 24, 24, 3, "pb"),
    ("hippo", 72, 48, 32, 32, 3, "pb"),
    ("yuzu", 168, 48, 16, 16, 1, "props"),
    ("buoy", 184, 48, 16, 16, 2, "props"),           # a lifebuoy; a lost one
    ("arrow", 216, 48, 16, 16, 1, "props"),
    ("bang", 232, 48, 8, 16, 2, "props"),            # gold, red
    ("note", 248, 56, 8, 8, 1, "props"),
    ("sweat", 248, 48, 8, 8, 1, "props"),
    ("ring", 168, 64, 32, 8, 2, "props"),            # the water round a swimmer
    ("leaf", 232, 64, 8, 8, 2, "props"),
    ("rain", 248, 64, 8, 8, 1, "props"),
    ("splash", 168, 72, 16, 16, 3, "props"),
    ("hand", 216, 72, 16, 16, 2, "props"),           # "press here"
    ("press", 152, 104, 16, 16, 2, "props"),            # ... and stay: the ring round its tip
    ("num", 0, 80, 8, 16, 11, "props"),              # + 0 .. 9, gold: the points
    ("dpad", 88, 80, 16, 16, 2, "props"),            # its right arm lit
    ("wake", 120, 80, 16, 8, 2, "props"),
    ("pier", 0, 96, 56, 32, 1, "scene"),             # on the left bank (flipped: the right one)
    ("dolphin", 56, 96, 32, 24, 3, "scene"),         # out of the water, over, in
    ("fin", 152, 96, 16, 8, 2, "scene"),
]
RAFT = ("tiles/raft.png", 256, 64)
BANKS = ("tiles/banks.png", 512, 256)
WATER = ("tiles/water.png", 128, 64)
RIVER_L, RIVER_R = 62, 258                           # stage columns, game.h: the lanes are inside
RAFT_CX, RAFT_CY = 128, 24                           # the raft's middle in its picture: the line of the feet

# ---- the colours ---------------------------------------------------------------------------------------------------------
OUT = (44, 22, 40)                                                              # the capybara's outline
FUR = [(238, 172, 104), (204, 126, 66), (162, 90, 50), (112, 58, 42)]           # the hero: warm, the most saturated brown
WHITE = hs.HOUSE["white"][0]
INK = (38, 24, 48)
P_OUT = (30, 24, 58)
YEL = [(255, 244, 150), (252, 214, 64), (226, 152, 34), (160, 92, 28)]
ORA = (240, 120, 40)
GRN = [(186, 236, 96), (112, 196, 70), (56, 140, 66), (30, 88, 66)]
WOO = [(255, 250, 240), (226, 222, 228), (176, 172, 196), (122, 116, 152)]
HORN = (196, 150, 92)
PIG = [(255, 214, 214), (250, 170, 180), (222, 122, 148), (162, 74, 112)]
SLO = [(214, 196, 170), (170, 146, 124), (126, 104, 96), (82, 66, 74)]
HIP = [(186, 180, 220), (142, 132, 188), (104, 94, 152), (70, 60, 112)]
RED = [(255, 120, 96), (224, 58, 60), (150, 30, 60)]
GOLD = [(255, 238, 150), (250, 206, 74), (214, 140, 36)]
BLUE = [(214, 242, 255), (140, 204, 236)]
WOOD = [(232, 184, 118), (196, 140, 80), (146, 96, 58), (94, 58, 48)]
PINK = [(255, 206, 214), (244, 160, 184), (206, 112, 150), (146, 70, 116)]


# ---- the capybara: a barrel, a square nose, an eye that has seen everything ------------------------------------------------
def capybara(pose, f=0):
    cv = Canvas(32, 24)
    b = 1 if pose == "walk" and f in (1, 3) else 0
    legs = {"walk": (((6, 9), (18, 21)), ((8, 8), (20, 20)), ((9, 6), (21, 18)), ((8, 8), (20, 20)))}.get(pose)
    if pose in ("idle", "reach"):
        for x in (6, 10, 17, 21):
            cv.rect(x, 18, x + 2, 22, FUR[3] if x in (10, 21) else FUR[2])
    elif legs:
        for k, (near, far) in enumerate(legs[f]):
            lift = 1 if (f == 0 and k == 0) or (f == 2 and k == 1) else 0
            cv.rect(far, 18, far + 2, 22, FUR[3])
            cv.rect(near, 18, near + 2, 22 - lift, FUR[2])
    y = (13.4 + b) if pose != "doze" else 16.6
    hs.ellipse(cv, 13, y, 11.4, 6.6, FUR)
    hs.ellipse(cv, 5.4, y + 1.2, 4.6, 5.0, FUR, flat=None)
    if pose == "doze":
        cv.rect(4, 21, 24, 22, FUR[2])
    # the head: a block, a little higher than the back, its nose cut square
    hx, hy = 18, 4 + b
    if pose == "reach":
        hx, hy = 19, 9
    if pose == "doze":
        hx, hy = 18, 8
    for yy in range(0, 11):
        w = (8, 10, 11, 12, 12, 12, 12, 12, 12, 11, 8)[yy]
        for xx in range(0, w):
            c = FUR[0] if yy < 2 and xx < 9 else FUR[1] if yy < 6 or xx < 2 else FUR[2]
            cv.set(hx + xx, hy + yy, c)
    for yy in range(4, 10):                                         # the muzzle's darker end
        cv.set(hx + 11, hy + yy, FUR[3]) if yy < 9 else None
    cv.rect(hx + 9, hy + 3, hx + 11, hy + 4, FUR[3])                # the nose
    cv.rect(hx + 7, hy + 8, hx + 10, hy + 8, FUR[3])                # a flat, contented mouth
    cv.rect(hx + 0, hy - 2, hx + 2, hy, FUR[2]), cv.set(hx + 1, hy - 1, FUR[3])     # the ear
    if pose == "doze" or (pose == "idle" and f == 1):
        cv.rect(hx + 4, hy + 4, hx + 6, hy + 4, OUT)
    else:                                                           # half an eyelid, always
        cv.rect(hx + 4, hy + 3, hx + 6, hy + 3, FUR[3])
        cv.rect(hx + 4, hy + 4, hx + 5, hy + 5, OUT), cv.set(hx + 6, hy + 4, WHITE), cv.set(hx + 6, hy + 5, OUT)
    # a red neckerchief: the ferry's uniform (player 2's hue)
    nx = hx - 1
    for yy in range(0, 9):
        cv.set(nx - (yy > 2) - (yy > 6), hy + 1 + yy, RED[0] if yy < 3 else RED[1])
        cv.set(nx + 1 - (yy > 2) - (yy > 6), hy + 1 + yy, RED[1] if yy < 6 else RED[2])
    cv.rect(nx - 1, hy + 9, nx + 1, hy + 11, RED[1]), cv.set(nx, hy + 12, RED[2])
    cv.outline(OUT)
    return cv


def capy_icon():
    """Its head, as the big one's."""
    big, cv = capybara("idle"), Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            c = big.get(16 + x, 1 + y) if 16 + x < 32 else None
            if c is not None and c != OUT and x > 0:
                cv.set(x - 0, y, c)
    for x in range(0, 6):                                           # no body behind the kerchief
        for y in range(0, 16):
            if cv.get(x, y) in FUR and x < 1 + (y < 5):
                cv.set(x, y, None)
    cv.rect(1, 13, 8, 14, RED[1]), cv.rect(9, 12, 12, 13, FUR[2])
    cv.outline(OUT)
    return cv


# ---- the passengers (they look right): f 0 sitting, 1 a step, 2 alarmed ------------------------------------------------------
def dot_eye(cv, x, y, f, white=WHITE):
    if f == 2:
        cv.rect(x - 1, y - 1, x + 1, y + 1, white), cv.set(x, y, INK)
    else:
        cv.rect(x, y, x, y + 1, INK)


def duck(f):
    cv = Canvas(16, 16)
    b = 1 if f == 1 else 0
    if f == 1:
        cv.rect(4, 14, 5, 14, ORA), cv.rect(8, 13, 10, 13, ORA)
    else:
        cv.rect(5, 14, 6, 14, ORA), cv.rect(8, 14, 9, 14, ORA)
    hs.ellipse(cv, 6.8, 10.5 - b, 5.0, 3.6, YEL)
    cv.rect(1, 7 - b, 2, 9 - b, YEL[1])
    hs.ellipse(cv, 9.8, 5.2 - b, 3.4, 3.5, YEL)
    cv.rect(13, 5 - b, 14, 6 - b, ORA)
    if f == 2:
        cv.rect(12, 7, 14, 7, ORA)
        cv.rect(1, 5, 3, 8, YEL[0]), cv.rect(5, 6, 6, 8, YEL[2])
    else:
        cv.rect(4, 10 - b, 7, 11 - b, YEL[2])
    dot_eye(cv, 11, 4 - b, f)
    cv.outline(P_OUT)
    return cv


def frog(f):
    cv = Canvas(16, 16)
    if f == 1:                                                      # the leap: legs behind
        hs.capsule(cv, 5, 9, 1.8, 13.5, 1.5, GRN), hs.capsule(cv, 11, 9, 13.8, 12, 1.2, GRN)
        cy = 7.5
    else:
        hs.ellipse(cv, 3.6, 12, 2.8, 2.8, GRN), hs.ellipse(cv, 12.4, 12, 2.8, 2.8, GRN)
        cv.rect(1, 14, 5, 14, GRN[2]), cv.rect(10, 14, 14, 14, GRN[2])
        cy = 9.5
    hs.ellipse(cv, 8, cy, 5.2, 4.4, GRN)
    hs.ellipse(cv, 8, cy + 2.0, 3.6, 2.2, GRN, flat=GRN[0])
    for ex in (4, 10):
        top = int(cy) - 6
        cv.rect(ex, top, ex + 2, top + 3, GRN[1])
        cv.rect(ex, top, ex + 2, top + 2, WHITE)
        cv.rect(ex + 1, top + (1 if f != 2 else 1), ex + 1 + (f != 2), top + 2 - (f == 2), INK)
    if f == 2:
        cv.rect(6, int(cy) + 1, 9, int(cy) + 3, GRN[3])
    else:
        cv.rect(5, int(cy) + 1, 10, int(cy) + 1, GRN[3])
    cv.outline(P_OUT)
    return cv


def goat(f):
    cv = Canvas(24, 24)
    L = {0: ((5, 0), (8, 0), (13, 0), (16, 0)), 1: ((4, 0), (9, 1), (12, 1), (17, 0)), 2: ((3, 0), (8, 0), (14, 0), (18, 0))}[f]
    for k, (x, up) in enumerate(L):
        cv.rect(x, 16, x + 1, 22 - up, WOO[2] if k % 2 else WOO[1]), cv.rect(x, 21 - up, x + 1, 22 - up, INK)
    hs.ellipse(cv, 11, 13.4, 7.4, 4.8, WOO)
    cv.rect(2, 9, 4, 11, WOO[1])                                    # the tail
    hs.capsule(cv, 16, 12, 18, 8, 2.4, WOO)
    hs.ellipse(cv, 18.6, 7.6, 3.6, 3.0, WOO)
    cv.rect(20, 7, 22, 9, WOO[1]), cv.rect(21, 7, 22, 7, INK)
    cv.rect(19, 11, 20, 13, WOO[2])                                 # the beard
    for x, y in ((18, 4), (17, 3), (16, 2), (15, 2), (14, 3)):      # the horns, swept back
        cv.set(x, y, HORN), cv.set(x, y + 1, HORN)
    cv.rect(14, 6, 15, 7, WOO[2])                                   # an ear
    dot_eye(cv, 18, 6, f)
    if f == 2:
        cv.rect(21, 10, 22, 11, INK)
    cv.outline(P_OUT)
    return cv


def pig(f):
    cv = Canvas(24, 16)
    for x in {0: (5, 8, 14, 17), 1: (4, 9, 13, 18), 2: (3, 8, 15, 19)}[f]:
        cv.rect(x, 12, x + 1, 14, PIG[2]), cv.set(x, 14, PIG[3]), cv.set(x + 1, 14, PIG[3])
    hs.ellipse(cv, 10.6, 8.6, 8.0, 5.0, PIG)
    cv.set(2, 6, PIG[2]), cv.set(1, 5, PIG[2]), cv.set(1, 7, PIG[2]), cv.set(2, 8, PIG[2])      # the curl
    hs.ellipse(cv, 17, 7.6, 4.4, 4.2, PIG)
    cv.rect(20, 7, 22, 10, PIG[1]), cv.rect(22, 7, 22, 10, PIG[2]), cv.set(21, 8, PIG[3]), cv.set(21, 9, PIG[3])
    cv.rect(13, 2, 15, 4, PIG[2]), cv.set(13, 1, PIG[2]), cv.rect(17, 2, 18, 3, PIG[2])
    dot_eye(cv, 18, 6, f)
    if f == 2:
        cv.rect(18, 10, 20, 11, PIG[3])
    cv.outline(P_OUT)
    return cv


def sloth(f):
    """It hugs its knees, asleep; f 1 breathes out, 2 opens one eye."""
    cv = Canvas(24, 24)
    b = 1 if f == 1 else 0
    hs.ellipse(cv, 12, 16.4, 8.4, 6.0, SLO)
    hs.capsule(cv, 5, 14, 7, 20, 2.3, SLO), hs.capsule(cv, 19, 14, 17, 20, 2.3, SLO)
    for x in (6, 8, 15, 17):
        cv.set(x, 22, WHITE)
    hs.ellipse(cv, 12.5, 8.4 + b, 7.0, 6.0, SLO)
    hs.ellipse(cv, 13.4, 9.0 + b, 5.0, 4.2, SLO, flat=SLO[0])       # the pale mask
    for x in (9, 15):                                               # the stripes, the eyes
        cv.rect(x, 8 + b, x + 2, 9 + b, SLO[3])
        if f == 2:
            cv.set(x + 1, 8, WHITE)
    cv.rect(12, 10 + b, 14, 11 + b, INK)
    cv.rect(11, 13 + b, 15, 13 + b, SLO[2])
    cv.outline(P_OUT)
    return cv


def hippo(f):
    cv = Canvas(32, 32)
    for x in {0: (5, 11, 17, 22), 1: (4, 12, 16, 23), 2: (3, 10, 18, 24)}[f]:
        cv.rect(x, 25, x + 4, 30, HIP[2]), cv.rect(x, 30, x + 4, 30, HIP[3])
    hs.ellipse(cv, 13.5, 19.4, 12.2, 9.0, HIP)
    hs.ellipse(cv, 22, 14.4, 6.6, 6.2, HIP)
    hs.ellipse(cv, 25.4, 18.8, 5.6, 4.8, HIP)                       # the muzzle
    cv.rect(27, 15, 28, 15, HIP[3]), cv.rect(24, 15, 25, 15, HIP[3])
    if f == 2:
        cv.rect(22, 20, 29, 22, PIG[3]), cv.set(24, 20, WHITE), cv.set(28, 20, WHITE)
    else:
        cv.rect(22, 21, 29, 21, HIP[3]), cv.set(28, 20, WHITE)
    cv.rect(16, 8, 17, 10, HIP[2])                                  # an ear
    dot_eye(cv, 22, 11, f)
    cv.set(19, 17, PIG[1]), cv.set(20, 17, PIG[1])
    # a very small sunhat, a flower on it
    cv.rect(17, 7, 27, 7, SLO[0]), cv.rect(19, 4, 25, 6, SLO[0]), cv.rect(19, 6, 25, 6, PIG[2]), cv.rect(23, 4, 25, 5, SLO[1])
    cv.rect(17, 8, 27, 8, SLO[1]) if f != 2 else None
    cv.outline(P_OUT)
    return cv


# ---- the props -----------------------------------------------------------------------------------------------------------------
def yuzu():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 9.6, 5.2, 4.7, [GOLD[0], GOLD[1], GOLD[1], GOLD[2]])
    cv.set(5, 7, WHITE), cv.set(6, 7, WHITE), cv.set(5, 8, WHITE)
    cv.set(9, 11, GOLD[2]), cv.set(11, 9, GOLD[2]), cv.set(7, 12, GOLD[2])
    cv.rect(8, 3, 8, 4, GRN[2]), cv.rect(9, 2, 12, 3, GRN[1]), cv.set(12, 4, GRN[2]), cv.set(11, 4, GRN[2])
    cv.outline(P_OUT)
    return cv


def buoy(lost):
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            dx, dy = x + 0.5 - 8, y + 0.5 - 8
            r = math.hypot(dx, dy)
            if 2.7 <= r <= 6.4:
                q = int(((math.atan2(dy, dx) + math.pi / 8) / (math.pi / 4)) % 8) % 2
                if lost:
                    cv.set(x, y, BLUE[1] if r > 5.4 or r < 3.6 else P_OUT)
                else:
                    cv.set(x, y, (RED[0] if dx + dy < -3 else RED[1]) if q else WHITE)
    cv.outline(P_OUT)
    return cv


def press(f):
    """The ring round the fingertip as it stays on the glass: small, wide, again and again: hold."""
    cv = Canvas(16, 16)
    r = 6.4 if f else 4
    for y in range(16):
        for x in range(16):
            d = math.hypot(x - 7.5, y - 7.5)
            if abs(d - r) < 0.6:
                cv.set(x, y, GOLD[0] if y < 8 else GOLD[1])
    cv.outline(P_OUT)
    return cv


def arrow():
    cv = Canvas(16, 16)
    cv.rect(6, 2, 9, 7, GOLD[1]), cv.rect(6, 2, 7, 7, GOLD[0])
    for i in range(6):
        cv.rect(2 + i, 8 + i, 13 - i, 8 + i, GOLD[1])
        cv.set(2 + i, 8 + i, GOLD[0])
    cv.outline(P_OUT)
    return cv


def bang(f):
    cv = Canvas(8, 16)
    a, b = (GOLD[0], GOLD[1]) if f == 0 else (RED[0], RED[1])
    for y in range(2, 10):
        w = 1 if y < 7 else 0
        cv.rect(3 - w, y, 4 + w, y, b)
        cv.set(3 - w, y, a)
    cv.rect(3, 12, 4, 13, b), cv.set(3, 12, a)
    cv.outline(P_OUT, diag=True)
    return cv


def note():
    """z, over the sloth."""
    cv = Canvas(8, 8)
    cv.rect(2, 1, 5, 1, WHITE), cv.set(4, 2, WHITE), cv.set(3, 3, WHITE), cv.set(2, 4, WHITE), cv.rect(2, 5, 5, 5, WHITE)
    cv.outline(P_OUT)
    return cv


def sweat():
    cv = Canvas(8, 8)
    cv.set(3, 1, BLUE[0]), cv.rect(3, 2, 4, 3, BLUE[0]), cv.rect(2, 4, 5, 5, BLUE[1]), cv.set(2, 4, WHITE), cv.rect(3, 6, 4, 6, BLUE[1])
    cv.outline(P_OUT)
    return cv


def ring(f):
    """The water in front of a swimmer: it hides the lower half, two ripples open."""
    cv = Canvas(32, 8)
    for x in range(32):
        d = abs(x - 15.5)
        r = 11 + f * 3
        if d < r:
            y = int(round(1 + 4.4 * math.sqrt(1 - (d / r) ** 2)))
            cv.set(x, y, WHITE if (x + f) % 7 else BLUE[0]), cv.set(x, y + 1, BLUE[1])
    return cv


def leaf(f):
    cv = Canvas(8, 8)
    pts = ((1, 4), (2, 3), (3, 3), (4, 2), (5, 2), (6, 1)) if f == 0 else ((1, 3), (2, 4), (3, 4), (4, 4), (5, 4), (6, 3))
    for x, y in pts:
        cv.set(x, y, GOLD[1]), cv.set(x, y + 1, GOLD[2])
    return cv


def rain():
    cv = Canvas(8, 8)
    for i in range(7):
        cv.set(5 - i // 2, i, BLUE[0] if i > 3 else BLUE[1])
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


def wake(f):
    cv = Canvas(16, 8)
    for x in range(16):
        y = 2 + int(round(1.4 * math.sin(x * 0.8 + f * math.pi)))
        if (x * 5 + f * 3) % 11 > 1:
            cv.set(x, y, WHITE), cv.set(x, y + 1, BLUE[0])
    return cv


def hand(f):
    """A white glove, its finger up: press here."""
    cv = Canvas(16, 16)
    y = 1 if f else 0
    cv.rect(6, 1 + y, 7, 8 + y, WHITE)
    cv.rect(4, 7 + y, 12, 12 + y, WHITE), cv.rect(8, 5 + y, 11, 7 + y, WHITE), cv.rect(2, 7 + y, 4, 9 + y, WHITE)
    for x in (8, 10):
        cv.rect(x, 6 + y, x, 8 + y, BLUE[1])
    cv.rect(11, 8 + y, 12, 12 + y, BLUE[1]), cv.rect(5, 13 + y, 11, 13 + y, RED[1])
    cv.outline(P_OUT)
    return cv


def dpad(f):
    cv = Canvas(16, 16)
    cv.rect(6, 2, 9, 13, WHITE), cv.rect(2, 6, 13, 9, WHITE)
    cv.rect(6, 12, 9, 13, BLUE[1]), cv.rect(2, 9, 5, 9, BLUE[1]), cv.rect(7, 7, 8, 8, BLUE[1])
    cv.rect(10, 6, 13, 9, GOLD[1] if not f else RED[1])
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


def pier():
    """A landing stage from the left bank: planks over the water, two posts, a rope."""
    cv = Canvas(56, 32)
    for y in range(8, 24):
        for x in range(1, 53):
            p = x % 8
            c = WOOD[0] if y < 10 else WOOD[1]
            if p == 0:
                c = WOOD[3]
            elif p == 1 and y > 9:
                c = WOOD[0]
            elif p == 7:
                c = WOOD[2]
            cv.set(x, y, c)
    for y in range(24, 28):
        for x in range(1, 53):
            cv.set(x, y, WOOD[2] if y < 26 else WOOD[3])
    for px in (30, 47):
        for y in range(2, 31):
            for x in range(4):
                cv.set(px + x, y, (WOOD[0], WOOD[1], WOOD[2], WOOD[3])[x] if y > 3 else WOOD[0])
    for x in range(34, 47):
        cv.set(x, 6 + int(3 * math.sin((x - 34) / 13.0 * math.pi)), PINK[0])
    cv.outline(P_OUT)
    return cv


def dolphin(f):
    cv = Canvas(32, 24)
    if f == 0:                                                      # up
        a, b, c, d = (8, 20), (17, 9), (23, 5), (28, 4)
    elif f == 1:                                                    # over
        a, b, c, d = (3, 15), (13, 8), (21, 9), (28, 14)
    else:                                                           # down
        a, b, c, d = (3, 4), (12, 6), (20, 13), (24, 20)
    hs.capsule(cv, a[0], a[1], b[0], b[1], 2.6, PINK), hs.capsule(cv, b[0], b[1], c[0], c[1], 4.8, PINK)
    hs.capsule(cv, c[0], c[1], d[0], d[1], 1.6, PINK)
    hs.ellipse(cv, (b[0] + c[0]) / 2.0 + 2, (b[1] + c[1]) / 2.0, 4.6, 4.2, PINK)
    hs.capsule(cv, b[0] - 1, b[1] - 4, b[0] - 4, b[1] - 6, 1.6, PINK)     # the fin
    if f:
        hs.capsule(cv, a[0], a[1], a[0] - 1, a[1] + (4 if f == 1 else -2), 1.7, PINK)
        hs.capsule(cv, a[0], a[1], a[0] + 3, a[1] - (1 if f == 1 else 3), 1.4, PINK)
    cv.rect(int(c[0]), int(c[1]) - 1, int(c[0]) + 1, int(c[1]), INK)
    cv.outline(P_OUT)
    return cv


def fin(f):
    cv = Canvas(16, 8)
    for y in range(1, 6):
        cv.rect(6 + f - (5 - y) // 2, y, 6 + f + y, y, PINK[1] if y < 4 else PINK[2])
    cv.outline(P_OUT)
    for x in range(1, 15):
        cv.set(x, 6 + (x + f) % 2, WHITE)
    return cv


def sprite_frame(name, i):
    if name == "capy_icon":
        return capy_icon()
    if name.startswith("capy_"):
        return capybara(name[5:], i)
    f = {"duck": duck, "frog": frog, "goat": goat, "pig": pig, "sloth": sloth, "hippo": hippo, "buoy": buoy, "bang": bang,
         "ring": ring, "leaf": leaf, "splash": splash, "hand": hand, "press": press, "num": num, "dpad": dpad, "wake": wake,
         "dolphin": dolphin, "fin": fin}.get(name)
    if f:
        return f(i)
    return {"yuzu": yuzu, "arrow": arrow, "note": note, "sweat": sweat, "rain": rain, "pier": pier}[name]()


# ---- the raft, level: the deck seen a little from above, six fat logs under it ---------------------------------------------------
def raft():
    cv = Canvas(RAFT[1], RAFT[2])
    hw = 65
    x0, x1 = RAFT_CX - hw, RAFT_CX + hw
    top, front = RAFT_CY - 10, RAFT_CY + 9
    for y in range(top, front):
        inset = max(0, (RAFT_CY - 4 - y)) // 2                     # the far edge is a little shorter
        for x in range(x0 + inset, x1 - inset):
            k = (x - RAFT_CX + 130) % 13
            c = WOOD[0] if k in (1, 2) else WOOD[1]
            if k == 0:
                c = WOOD[3]
            elif k > 10:
                c = WOOD[2]
            if y == top:
                c = WOOD[0]
            elif (x * 7 + y * 13 + (x // 13) * 5) % 41 == 0 and 3 < k < 10:
                c = WOOD[2]
            cv.set(x, y, c)
    for bx in (-44, 44):                                            # two cross-beams under the feet
        for y in range(top + 2, front):
            cv.set(RAFT_CX + bx - 3, y, WOOD[3]), cv.set(RAFT_CX + bx + 3, y, WOOD[3])
            for x in range(-2, 3):
                cv.set(RAFT_CX + bx + x, y, WOOD[0] if x < 0 else WOOD[1])
    for y in range(front, front + 12):                              # the long log in front, tied with rope
        v = y - front
        for x in range(x0 - 3, x1 + 3):
            e = min(x - (x0 - 3), x1 + 2 - x)
            if e < (3, 2, 1, 0, 0, 0, 0, 0, 0, 1, 2, 3)[v]:
                continue
            c = WOOD[0] if v in (1, 2) else WOOD[1] if v < 7 else WOOD[2] if v < 11 else WOOD[3]
            if v == 0:
                c = WOOD[2]
            if v == 5 and (x // 9) % 3 == 0:
                c = WOOD[2]
            cv.set(x, y, c)
        for rx in (-44, 0, 44):
            for x in range(-4, 5):
                cv.set(RAFT_CX + rx + x, y, (255, 240, 200) if (x + 4) % 3 == 0 else (214, 190, 146) if (x + 4) % 3 == 1 else WOOD[3])
    for ex, s in ((x0 - 1, -1), (x1, 1)):                           # the log's cut ends
        hs.ellipse(cv, ex + 0.5, front + 5.8, 3.4, 5.4, WOOD, flat=WOOD[0])
        hs.ellipse(cv, ex + 0.5, front + 5.8, 1.8, 3.2, WOOD, flat=WOOD[1])
    cv.outline((52, 34, 52))
    return cv


# ---- the banks -------------------------------------------------------------------------------------------------------------------
GRASS = [(150, 200, 96), (124, 180, 84), (98, 156, 78), (66, 122, 74)]
SAND = [(244, 224, 170), (220, 190, 132), (176, 138, 98)]
TREE = [(112, 172, 82), (76, 140, 76), (48, 106, 72), (34, 76, 66)]
FLOWER = [(255, 246, 226), (248, 160, 150), (252, 214, 100)]


def banks():
    W, H = BANKS[1], BANKS[2]
    cv = Canvas(W, H)
    rng = random.Random(31)

    def put(x, y, c):
        cv.set(x % W, y % H, c)

    def edge(y, side):                                              # a 64-line loop
        a = y * 2 * math.pi / 64
        return 2.6 * math.sin(a + side) + 1.4 * math.sin(2 * a + 2 * side)

    for y in range(H):
        for x in range(-200, 312):
            left = x < 160
            d = (RIVER_L + edge(y, 0) - x) if left else (x - RIVER_R - edge(y, 2))
            if d < -3:
                continue
            if d < 0:
                if d > -2 or hs.checker(x, y):
                    put(x, y, FLOWER[0])                            # the foam (in white)
                continue
            c = SAND[2] if d < 2 else SAND[1] if d < 5 else SAND[0] if d < 9 else GRASS[3] if d < 10 else GRASS[1]
            put(x, y, c)
    # tufts and flowers on the 8-px grid: the same few tiles
    cells = [(cx, cy) for cy in range(0, H, 8) for cx in range(-200, 312, 8)
             if (cx + 8 < RIVER_L - 15 or cx > RIVER_R + 15)]
    for cx, cy in cells:
        k = rng.randint(0, 13)
        if k == 0:
            for x, h in ((1, 3), (3, 5), (5, 4)):
                for j in range(h):
                    put(cx + x, cy + 6 - j, GRASS[3] if j < 2 else GRASS[2])
        elif k == 1:
            for x, h in ((2, 4), (4, 6), (6, 3)):
                for j in range(h):
                    put(cx + x, cy + 7 - j, GRASS[2] if j < 3 else GRASS[0])
        elif k in (2, 3):
            f = FLOWER[k - 1]
            for x, y in ((3, 2), (2, 3), (4, 3), (3, 4)):
                put(cx + x, cy + y, f)
            put(cx + 3, cy + 3, FLOWER[0]), put(cx + 3, cy + 5, GRASS[3]), put(cx + 3, cy + 6, GRASS[3])

    def tree(cx, cy, kind):                                         # its foot at cx, cy (multiples of 8)
        tw, th = (24, 26) if kind == 0 else (17, 17)
        for y in range(-3, 4):                                      # the shade
            for x in range(-tw // 2 - 2, tw // 2 + 5):
                if (x / (tw / 2.0 + 3)) ** 2 + (y / 4.0) ** 2 <= 1:
                    put(cx + x + 2, cy + y, GRASS[3])
        if kind == 0:
            for y in range(-12, 2):
                for x in range(-2, 3):
                    put(cx + x, cy + y, WOOD[2] if x < 1 else WOOD[3])
        blobs = ((0, -26, 10), (-7, -19, 8), (7, -19, 8), (0, -15, 9)) if kind == 0 else ((-4, -6, 6), (4, -6, 6), (0, -9, 6))
        body = {}
        for bx, by, r in blobs:
            for y in range(-r, r + 1):
                for x in range(-r, r + 1):
                    if x * x + y * y <= r * r:
                        nd = (x * hs.LIGHT_DIR[0] + y * hs.LIGHT_DIR[1]) / float(r)
                        body[(bx + x, by + y)] = TREE[0] if nd > 0.62 else TREE[1] if nd > 0.05 else TREE[2]
        for (x, y) in body:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                if (x + dx, y + dy) not in body:
                    put(cx + x + dx, cy + y + dy, TREE[3])
        for (x, y), c in body.items():
            put(cx + x, cy + y, c)
        if kind == 2:                                               # a bush with berries
            for x, y in ((-5, -8), (2, -11), (5, -5), (-1, -4)):
                put(cx + x, cy + y, FLOWER[1]), put(cx + x + 1, cy + y, FLOWER[1])

    trees = [(24, 56, 0), (8, 176, 0), (32, 232, 2), (40, 128, 1), (304, 104, 0), (288, 184, 2), (304, 240, 0), (280, 32, 1),
             (-16, 112, 0), (-40, 40, 0), (-32, 200, 1), (-80, 88, 0), (-72, 160, 2), (-104, 224, 0), (-120, 48, 1), (-144, 136, 0),
             (-176, 208, 0), (-168, 72, 2)]
    for t in sorted(trees, key=lambda t: t[1]):
        tree(*t)
    return cv


def water():
    """Ripples only (the river's colour is the backdrop): short dashes in three tones, a 128x64 loop."""
    cv = Canvas(WATER[1], WATER[2])
    tones = [(210, 244, 246), (150, 214, 226), (96, 176, 204)]
    for x, y, n, t in ((8, 6, 14, 1), (44, 14, 8, 0), (84, 4, 18, 2), (110, 20, 10, 1), (20, 28, 20, 2), (62, 34, 14, 1),
                       (96, 40, 8, 0), (4, 46, 10, 1), (36, 52, 16, 2), (78, 56, 12, 1), (112, 54, 12, 2)):
        for i in range(n):
            yy = y + (1 if i in (0, 1, n - 2, n - 1) else 0)
            cv.set((x + i) % WATER[1], yy % WATER[2], tones[t])
            if n > 12 and 3 < i < n - 4:
                cv.set((x + i) % WATER[1], (yy + 1) % WATER[2], tones[2])
    return cv


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            im.paste(sprite_frame(name, i).image(), (x + i * w, y))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), RAFT[0]: raft().image(), BANKS[0]: banks().image(), WATER[0]: water().image()}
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
