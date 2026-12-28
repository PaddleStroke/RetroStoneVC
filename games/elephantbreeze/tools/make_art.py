#!/usr/bin/env python3
"""Elephant Breeze: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and tile is drawn here with games/common/tools/house_style.py.
The sheet layouts (SPRITES, GARDEN) are shared with build_assets.py.

Writes, in the art folder (default games/elephantbreeze/art):
  sprites.png          the elephant and its trunk, the bubble, the passengers, the bee, the water, the props
  tiles/garden.png     what the gardens are built of: thorns, hedges, the beam, the gate, the fountain, the path and the lawn
  tiles/far.png        behind them: hills, trees, a glasshouse, the flower beds; 512 wide, a loop

    python3 games/elephantbreeze/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/elephantbreeze/LICENSE.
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
SHEET_W, SHEET_H = 256, 216
# name, x, y, w, h, frames, palette group (build_assets.py OBJ_PAL)
SPRITES = [
    ("ele_walk", 0, 0, 40, 40, 4, "hero"),
    ("ele_idle", 160, 0, 40, 40, 2, "hero"),         # it stands, a blink
    ("trunk", 0, 40, 24, 32, 6, "hero"),             # hanging; then aimed: a little down, along, half up, steep, straight up
    ("ele_icon", 192, 40, 16, 16, 1, "hero"),
    ("ele_sit", 208, 40, 40, 40, 1, "hero"),         # the end of a run
    ("bub0", 0, 80, 32, 32, 2, "bubble"),            # empty: round, wide
    ("bub1", 64, 80, 32, 32, 2, "bubble"),           # one inside, two, three
    ("bub2", 128, 80, 32, 32, 2, "bubble"),
    ("bub3", 0, 112, 40, 40, 2, "bubble"),
    ("born", 216, 80, 16, 16, 2, "bubble"),          # a new one grows
    ("burst", 88, 112, 32, 32, 3, "bubble"),
    ("butterfly", 0, 152, 16, 16, 2, "pass"),
    ("ladybird", 32, 152, 16, 16, 2, "pass"),
    ("snail", 64, 152, 16, 24, 2, "pass"),           # on a dandelion clock's umbrella
    ("snail_in", 96, 152, 16, 16, 1, "pass"),
    ("hand", 112, 152, 16, 16, 1, "pass"),           # "press here"
    ("press", 128, 152, 8, 8, 1, "pass"),            # ... and stay: the ring round its tip, a quarter of it
    ("ahead", 136, 152, 8, 8, 1, "pass"),            # the gate is that way, quick (the skin is nearly dry): the upper half
    ("num", 0, 176, 8, 16, 11, "pass"),              # + 0 .. 9, gold: the points
    ("arrow", 88, 176, 16, 16, 1, "pass"),
    ("bee", 104, 176, 16, 16, 2, "air"),
    ("puff", 136, 176, 8, 8, 4, "air"),
    ("leaf", 136, 184, 8, 8, 2, "air"),
    ("drop", 152, 184, 8, 8, 2, "air"),
    ("gusth", 168, 176, 24, 8, 2, "air"),            # the wind, along
    ("gustv", 216, 168, 8, 24, 2, "air"),            # ... and up or down
    ("star", 168, 184, 8, 8, 2, "air"),              # a dizzy bee's
    ("jet", 0, 192, 16, 16, 2, "air"),               # the water's column
    ("jettop", 32, 192, 24, 16, 2, "air"),
    ("splutter", 80, 192, 16, 16, 2, "air"),
    ("cloud", 112, 192, 48, 16, 1, "air"),
    ("ouch", 144, 40, 16, 16, 2, "pass"),            # where the bubble was hit
    ("bell", 160, 192, 16, 16, 1, "pass"),
    ("sign", 176, 192, 24, 24, 1, "pass"),
    ("plate", 184, 112, 8, 24, 2, "pass"),           # the board behind the score: its left end, its middle
    ("glow", 200, 192, 8, 8, 2, "air"),              # the evening's fireflies
    ("dpad", 216, 192, 16, 16, 2, "pass"),           # its right arm lit
]
GARDEN = ("tiles/garden.png", 256, 264)
FAR = ("tiles/far.png", 512, 176)
# places in garden.png (px)
BLOB_THORN, BLOB_HEDGE = (0, 0), (0, 16)             # 10 cells of 16 px: 5 kinds of corner, 2 looks
G_BASIN, G_POST, G_POSTTOP, G_POSTFOOT = (0, 32), (16, 32), (32, 32), (48, 32)
G_BEAM = (0, 48)                                     # 128 x 32: stage y 8 .. 39
G_GROUND = (0, 88)                                   # 256 x 176: stage y 208 .. 383

# ---- the colours ---------------------------------------------------------------------------------------------------------
OUT = (38, 28, 72)                                                              # the elephant's outline
ELE = [(204, 214, 248), (156, 170, 226), (114, 124, 192), (78, 80, 144)]        # the hero: a clear blue
EAR = [(255, 190, 198), (232, 138, 162)]
STRAW = [(255, 236, 160), (240, 196, 96), (190, 134, 66)]
RED = [(255, 128, 104), (228, 62, 66), (150, 30, 66)]
WHITE = hs.HOUSE["white"][0]
INK = (28, 20, 48)
P_OUT = (40, 26, 60)
GOLD = [(255, 238, 150), (250, 206, 74), (214, 140, 36)]
ORA = [(255, 214, 110), (250, 150, 50), (206, 86, 40)]
SNAIL = [(250, 214, 170), (222, 164, 122), (164, 104, 92)]
BLUE = [(224, 246, 255), (150, 212, 244), (92, 160, 220)]
BEE = [(255, 240, 140), (252, 206, 60), (222, 146, 34)]
# the bubble's rim: eight hues round the circle, the game turns them (draw.c); four paler ones inside
RIM = [(255, 110, 170), (255, 150, 120), (250, 210, 90), (150, 230, 120), (80, 220, 200), (80, 180, 250), (130, 130, 250), (210, 110, 240)]
RIM2 = [(255, 200, 220), (255, 244, 190), (190, 250, 230), (200, 210, 255)]
SHEEN = (236, 250, 255)
BUBBLE_PALETTE = RIM + RIM2 + [WHITE, SHEEN, (52, 52, 110)]


# ---- the elephant: it looks right, its trunk's root is at (TRX, TRY) ---------------------------------------------------------
TRX, TRY = 32, 16


def elephant(pose, f=0):
    cv = Canvas(40, 40)
    b = 1 if pose == "walk" and f in (1, 3) else 0
    if pose == "sit":
        hs.ellipse(cv, 14, 29, 12, 9.5, ELE)
        cv.rect(4, 36, 12, 39, ELE[2]), cv.rect(20, 34, 30, 38, ELE[1]), cv.rect(20, 37, 30, 38, ELE[2])
        cv.rect(29, 34, 31, 38, ELE[0])
        hx, hy = 24, 18
    else:
        far, near = {"walk": (((9, 1), (24, 0)), ((3, 0), (18, 0))), "idle": (((7, 0), (21, 0)), ((3, 0), (17, 0)))}[pose]
        if pose == "walk":
            far = (((6, 0), (23, 1)), ((8, 0), (21, 0)), ((10, 1), (18, 0)), ((8, 0), (21, 0)))[f]
            near = (((6, 1), (16, 0)), ((4, 0), (18, 1)), ((2, 0), (20, 1)), ((4, 1), (18, 0)))[f]
        for x, up in far:
            cv.rect(x, 29, x + 5, 38 - up, ELE[3])
        cv.set(0, 21 + b, ELE[2]), cv.set(1, 22 + b, ELE[2]), cv.set(0, 20 + b, ELE[2]), cv.set(0, 25 + b, ELE[3]), cv.set(1, 23 + b, ELE[2])
        hs.ellipse(cv, 14, 24 + b, 12.4, 9.4, ELE)
        for x, up in near:
            cv.rect(x, 29, x + 6, 39 - up, ELE[2]), cv.rect(x, 29, x + 2, 38 - up, ELE[1])
            cv.rect(x + 1, 39 - up, x + 1, 39 - up, WHITE), cv.rect(x + 3, 39 - up, x + 3, 39 - up, WHITE), cv.rect(x + 5, 39 - up, x + 5, 39 - up, WHITE)
        hx, hy = 25, 15 + b
    hs.ellipse(cv, hx, hy, 8.6, 8.4, ELE)                               # the head
    hs.ellipse(cv, hx + 5, hy + 3, 4.4, 4.4, ELE, flat=ELE[1])          # ... full in the cheeks
    cv.rect(hx + 3, hy + 6, hx + 6, hy + 7, ELE[2])
    # the big ear, a pink lining
    fl = 1 if (pose == "walk" and f in (1, 2)) else 0
    hs.ellipse(cv, hx - 6 - fl, hy + 2, 6.4, 8.0, ELE)
    hs.ellipse(cv, hx - 5.6 - fl, hy + 2.6, 4.2, 5.8, ELE, flat=EAR[1])
    hs.ellipse(cv, hx - 6.4 - fl, hy + 1.6, 3.2, 4.4, ELE, flat=EAR[0])
    # the eye, the cheek
    if pose == "sit" or (pose == "idle" and f == 1):
        cv.rect(hx + 2, hy, hx + 5, hy, OUT)
        if pose == "sit":
            cv.set(hx + 2, hy - 1, OUT)
    else:
        cv.rect(hx + 2, hy - 3, hx + 4, hy + 1, WHITE)
        cv.rect(hx + 3, hy - 2, hx + 4, hy, INK), cv.set(hx + 3, hy - 2, WHITE)
    cv.rect(hx + 1, hy + 4, hx + 3, hy + 5, EAR[0])
    # a straw hat, a red ribbon: it is a gardener
    ty = hy - 8
    cv.rect(hx - 4, ty - 4, hx + 3, ty + 1, STRAW[1]), cv.rect(hx - 4, ty - 4, hx, ty - 2, STRAW[0]), cv.rect(hx - 3, ty - 5, hx + 2, ty - 5, STRAW[0])
    cv.rect(hx - 4, ty, hx + 3, ty + 1, RED[1]), cv.set(hx - 4, ty, RED[0])
    cv.rect(hx - 8, ty + 2, hx + 7, ty + 2, STRAW[1]), cv.rect(hx - 7, ty + 3, hx + 6, ty + 3, STRAW[2]), cv.rect(hx - 7, ty + 2, hx - 2, ty + 2, STRAW[0])
    cv.outline(OUT)
    return cv


TROOT = (6, 20)                                       # the root in the trunk's 24 x 32 cell


def trunk_pts(f):
    x, y = TROOT
    if f == 0:
        return [(x, y), (x + 4, y + 4), (x + 4.5, y + 8), (x + 7, y + 9.6)]
    a = math.radians((0, -12, 14, 40, 65, 90)[f])
    bend = math.radians((0, -34, -30, -26, -20, 4)[f])
    pts = [(x, y)]
    for k, n in enumerate((5, 5, 5)):
        t = a + bend * (1 - k)
        pts.append((pts[-1][0] + math.cos(t) * n, pts[-1][1] - math.sin(t) * n))
    return pts


def trunk(f):
    """The root under the cheek; a bow, a waisted end with a pink mouth."""
    cv = Canvas(24, 32)
    x, y = TROOT
    pts = trunk_pts(f)
    rad = (3.6, 3.1, 2.7, 2.5)
    for k in range(len(pts) - 1):
        for s in range(9):
            t = s / 8.0
            cx, cy = pts[k][0] + (pts[k + 1][0] - pts[k][0]) * t, pts[k][1] + (pts[k + 1][1] - pts[k][1]) * t
            r = rad[k] + (rad[k + 1] - rad[k]) * t
            hs.ellipse(cv, cx, cy, r, r, ELE)
    (px, py), (qx, qy) = pts[-1], pts[-2]                 # the mouth: across the end
    d = math.hypot(px - qx, py - qy)
    ux, uy = (px - qx) / d, (py - qy) / d
    for w in range(-6, 7):
        cx, cy = px + ux * 2.0 - uy * w / 2.0, py + uy * 2.0 + ux * w / 2.0
        cv.set(int(cx), int(cy), EAR[1] if abs(w) < 5 else ELE[1])
    for k in (1, 2):                                      # two rings
        qx, qy = pts[k]
        cv.set(int(qx), int(qy) + 1, ELE[3]), cv.set(int(qx) + 1, int(qy) + 1, ELE[3])
    cv.outline(OUT)
    for yy in range(32):                                  # nothing sticks out behind the root
        for xx in range(0, x - 2):
            cv.set(xx, yy, None)
    return cv


def ele_icon():
    """Its head, small."""
    cv = Canvas(16, 16)
    hs.ellipse(cv, 9, 9, 5.0, 4.8, ELE)
    hs.ellipse(cv, 4.6, 9.4, 3.4, 4.2, ELE), hs.ellipse(cv, 4.8, 9.8, 2.0, 2.8, ELE, flat=EAR[0])
    cv.rect(13, 9, 14, 13, ELE[1]), cv.rect(13, 12, 14, 13, ELE[2]), cv.set(12, 11, ELE[1])
    cv.rect(10, 7, 11, 9, WHITE), cv.rect(11, 8, 11, 9, INK)
    cv.set(9, 11, EAR[0]), cv.set(10, 11, EAR[0])
    cv.rect(4, 4, 13, 4, STRAW[1]), cv.rect(6, 1, 11, 3, STRAW[1]), cv.rect(6, 1, 8, 1, STRAW[0]), cv.rect(6, 3, 11, 3, RED[1])
    cv.outline(OUT)
    return cv


# ---- the bubble ---------------------------------------------------------------------------------------------------------------
def bubble(size, r, f):
    cv = Canvas(size, size)
    c, rx, ry = size / 2.0, r * (1, 1.12)[f], r * (1, 0.9)[f]
    for y in range(size):
        for x in range(size):
            dx, dy = (x + 0.5 - c) / rx, (y + 0.5 - c) / ry
            d = math.hypot(dx, dy) * r
            a = math.atan2(dy, dx) / (2 * math.pi) % 1.0
            if r - 1.15 < d <= r:
                cv.set(x, y, RIM[int(a * 8) % 8])
            elif r - 2.2 < d <= r - 1.15:
                cv.set(x, y, RIM2[int(a * 4 + 0.5) % 4])
            elif d <= r - 2.2:
                if r * 0.62 < d < r * 0.8 and 0.55 < a < 0.7:        # the window's glint, top left
                    cv.set(x, y, WHITE)
                elif r * 0.66 < d < r * 0.8 and 0.08 < a < 0.17:
                    cv.set(x, y, SHEEN)
                elif d > r * 0.72 and hs.checker(x, y) and 0.0 < a < 0.3:
                    cv.set(x, y, RIM2[2])
    return cv


def born(f):
    cv = Canvas(16, 16)
    r = (3.2, 6.2)[f]
    b = bubble(16, r, 0)
    cv.paste(b, 0, 0)
    return cv


def burst(f):
    cv = Canvas(32, 32)
    for k in range(12):
        a = k * math.pi / 6 + f * 0.1
        r = (10, 12.5, 14.5)[f]
        x, y, s = 16 + math.cos(a) * r, 16 + math.sin(a) * r + f, (3.2, 2.2, 1.2)[f] if k % 2 else (2.0, 1.4, 0.8)[f]
        hs.ellipse(cv, x, y, s, s, [WHITE] * 4, flat=RIM[k * 8 // 12])
        cv.set(int(x) - 1, int(y) - 1, WHITE)
    if f == 0:
        for k in range(24):
            a = k * math.pi / 12
            cv.set(int(16 + math.cos(a) * 7.5), int(16 + math.sin(a) * 7.5), WHITE)
    return cv


# ---- the passengers ----------------------------------------------------------------------------------------------------------------
WINGS = (("......K..K......", ".OOO...KK...OOO.", "OYYOO..KK..OOYYO", "OYYYOO.KK.OOYYYO", "OYYYYOOKKOOYYYYO", ".OYYYYOKKOYYYYO.",
          "..OOOOOKKOOOOO..", "...RRROKKORRR...", "..RWRRRKKRRRWR..", "..RRRR.KK.RRRR..", "...RR..KK..RR..."),
         ("......K..K......", "....O..KK..O....", "...OYO.KK.OYO...", "...OYYOKKOYYO...", "...OYYOKKOYYO...", "....OYOKKOYO....",
          "....OOOKKOOO....", ".....RRKKRR.....", "....RWRKKRWR....", "....RR.KK.RR....", "................"))


def butterfly(f):
    cv = Canvas(16, 16)
    col = {"O": ORA[1], "Y": ORA[0], "R": RED[1], "W": WHITE, "K": INK}
    for y, r in enumerate(WINGS[f]):
        for x, c in enumerate(r):
            if c != ".":
                cv.set(x, y + 2, col[c])
    cv.outline(P_OUT)
    return cv


def ladybird(f):
    cv = Canvas(16, 16)
    if f == 0:
        hs.ellipse(cv, 4, 4.4, 3.4, 2.4, BLUE, flat=BLUE[0]), hs.ellipse(cv, 9.4, 3.6, 3.4, 2.4, BLUE, flat=BLUE[0])
    else:
        hs.ellipse(cv, 2.8, 8, 2.4, 2.0, BLUE, flat=BLUE[0]), hs.ellipse(cv, 7, 3.4, 2.4, 2.0, BLUE, flat=BLUE[0])
    hs.ellipse(cv, 7, 9.4, 5.4, 4.6, [RED[0], RED[1], RED[1], RED[2]])
    hs.ellipse(cv, 12, 9.8, 2.6, 2.8, [INK] * 4)
    cv.set(13, 9, WHITE), cv.set(12, 9, WHITE)
    for x, y in ((4, 9), (7, 7), (8, 11), (5, 12)):
        cv.rect(x, y, x + 1, y + 1, INK)
    cv.set(13, 5, INK), cv.set(14, 4, INK)
    cv.outline(P_OUT)
    return cv


def snail_body(cv, y):
    cv.rect(2, y + 6, 13, y + 8, SNAIL[0]), cv.rect(2, y + 8, 13, y + 8, SNAIL[1]), cv.set(1, y + 8, SNAIL[1])
    cv.rect(11, y + 2, 13, y + 6, SNAIL[0]), cv.set(11, y, SNAIL[1]), cv.set(13, y, SNAIL[1]), cv.set(11, y + 1, SNAIL[1]), cv.set(13, y + 1, SNAIL[1])
    cv.set(12, y + 4, INK), cv.set(13, y + 6, EAR[1])
    hs.ellipse(cv, 6.6, y + 3.6, 4.6, 4.4, [ORA[0], EAR[0], EAR[1], RED[2]])
    for dx, dy in ((0, 0), (1, 0), (1, -1), (0, -2), (-1, -2), (-2, -1), (-2, 0), (-2, 1), (-1, 2)):
        cv.set(6 + dx, y + 3 + dy, RED[2])


def snail(f):
    """It hangs on a dandelion seed's umbrella."""
    cv = Canvas(16, 24)
    s = 1 if f else 0
    snail_body(cv, 14)
    cv.outline(P_OUT)
    for y in range(6, 14):
        cv.set(7, y, WHITE)
    for k in range(-6, 7):
        y = 5 - int(round((36 - k * k) ** 0.5 / 2.0))
        cv.set(7 + k, y + 1 + (s if abs(k) > 4 else 0), WHITE)
        if k % 2 == 0:
            for t in range(1, 5):
                cv.set(7 + int(k * (5 - t) / 5.0), y + 1 + t, BLUE[0] if k % 4 else WHITE)
    return cv


def snail_in():
    cv = Canvas(16, 16)
    snail_body(cv, 5)
    cv.outline(P_OUT)
    return cv


# ---- the air, the water, the props ----------------------------------------------------------------------------------------------------
def bee(f):
    cv = Canvas(16, 16)
    if f == 0:
        hs.ellipse(cv, 5, 4, 2.8, 3.2, BLUE, flat=BLUE[0]), hs.ellipse(cv, 9, 4, 2.8, 3.2, BLUE, flat=BLUE[0])
    else:
        hs.ellipse(cv, 3.6, 6, 3.0, 1.8, BLUE, flat=BLUE[0]), hs.ellipse(cv, 8.4, 5, 3.0, 1.8, BLUE, flat=BLUE[0])
    hs.ellipse(cv, 7.6, 9.6, 5.8, 4.6, BEE + [BEE[2]])
    for x in (4, 5, 8, 9):
        for y in range(4, 15):
            if cv.get(x, y) in BEE:
                cv.set(x, y, INK)
    cv.set(1, 10, INK), cv.set(0, 10, INK)
    cv.rect(11, 8, 12, 9, INK), cv.set(11, 8, WHITE)
    cv.rect(10, 6, 12, 6, INK)                                      # it frowns
    cv.outline(P_OUT)
    return cv


def puff(f):
    cv = Canvas(8, 8)
    r = (3.4, 2.8, 2.0, 1.1)[f]
    for y in range(8):
        for x in range(8):
            d = math.hypot(x + 0.5 - 4, y + 0.5 - 4)
            if d < r and (f == 3 or d > r - 1.4 or y < 3):
                cv.set(x, y, WHITE if x + y < 7 else BLUE[0])
    return cv


def leaf(f):
    cv = Canvas(8, 8)
    pts = ((1, 4), (2, 3), (3, 3), (4, 2), (5, 2), (6, 1)) if f == 0 else ((1, 3), (2, 4), (3, 4), (4, 4), (5, 4), (6, 3))
    for x, y in pts:
        cv.set(x, y, EAR[0]), cv.set(x, y + 1, EAR[1])
    return cv


def drop(f):
    cv = Canvas(8, 8)
    if f == 0:
        cv.rect(3, 2, 4, 5, BLUE[1]), cv.set(3, 2, WHITE), cv.set(3, 1, BLUE[0])
    else:
        cv.rect(3, 3, 4, 4, BLUE[0])
    return cv


def gusth(f):
    cv = Canvas(24, 8)
    for x in range(22 if f == 0 else 14):               # white, with a blue shade under it: it shows on the sky and on the lawn
        y, i = 3 + int(round(1.3 * math.sin(x * 0.42 + f * 2))), x + (0 if f == 0 else 5)
        cv.set(i, y, WHITE)
        if x > 1:
            cv.set(i, y + 1, WHITE if x > 4 else BLUE[0]), cv.set(i, y + 2, BLUE[2] if x > 4 else None)
    if f == 0:
        for x, y in ((21, 3), (22, 3), (23, 2), (23, 1), (22, 0), (21, 0), (20, 1)):
            cv.set(x, y, WHITE)
        cv.set(23, 3, BLUE[2]), cv.set(22, 4, BLUE[2])
    return cv


def gustv(f):
    a, cv = gusth(f), Canvas(8, 24)
    for y in range(24):
        for x in range(8):
            cv.set(x, y, a.get(23 - y, x))
    return cv


def star(f):
    cv = Canvas(8, 8)
    cv.rect(3, 1 + f, 3, 5 - f, GOLD[1]), cv.rect(1 + f, 3, 5 - f, 3, GOLD[1]), cv.set(3, 3, WHITE)
    return cv


def ouch(f):
    """a prick: a red star with a white heart"""
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            dx, dy = x - 7.5, y - 7.5
            a, d = math.atan2(dy, dx), math.hypot(dx, dy)
            r = (7.2 if f == 0 else 6.2) * (0.74 + 0.26 * math.cos(a * 6 + (0.6 if f == 0 else math.pi)))
            if d < r:
                cv.set(x, y, WHITE if d < 2.4 else RED[1])
    cv.outline(P_OUT)
    return cv


def jet(f):
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(3, 13):
            k = (y + f * 8 + (x * 5) % 7) % 16
            e = min(x - 3, 12 - x)
            if e == 0 and k > 9:
                continue
            cv.set(x, y, WHITE if k < 3 else BLUE[0] if k < 8 else BLUE[1] if e else BLUE[2])
    return cv


def jettop(f):
    cv = Canvas(24, 16)
    for s in (-1, 1):
        for t in range(12):
            x, y = 12 + s * (t * 0.95), 7 - 5.0 * math.sin(t / 11.0 * math.pi * 0.95) + t * 0.45
            hs.ellipse(cv, x, y + f, 2.2 - t * 0.09, 2.0 - t * 0.09, [WHITE] * 4, flat=BLUE[0] if (t + f) % 3 else WHITE)
    cv.rect(8, 6, 15, 15, BLUE[0]), cv.rect(10, 4, 13, 15, WHITE), cv.rect(8, 9, 8, 15, BLUE[1]), cv.rect(15, 9, 15, 15, BLUE[1])
    return cv


def splutter(f):
    cv = Canvas(16, 16)
    for x, y, r in (((8, 13, 2.4), (5, 11, 1.2), (11, 10, 1.4)), ((8, 11, 2.6), (4, 9, 1.4), (12, 12, 1.2), (9, 6, 1.0)))[f]:
        hs.ellipse(cv, x, y, r, r, [WHITE] * 4, flat=BLUE[0])
    cv.rect(6, 14, 9, 15, WHITE)
    return cv


def cloud(f):
    cv = Canvas(48, 16)
    blobs = ((10, 11, 7, 4), (20, 8, 9, 7), (32, 10, 9, 5.4), (40, 12, 6, 3)) if f == 0 else ((14, 12, 7, 3), (24, 9, 8, 5.5), (33, 12, 7, 3))
    for x, y, rx, ry in blobs:
        hs.ellipse(cv, x, y, rx, ry, [WHITE] * 4, flat=WHITE)
    for y in range(16):
        for x in range(48):
            if cv.get(x, y) and (cv.get(x, y + 1) is None or cv.get(x, y + 2) is None or y > 12):
                cv.set(x, y, BLUE[0])
    for x in range(48):
        cv.set(x, 15, None)
    return cv


def bell(f):
    """It swings to the right (the game turns it round for the left)."""
    cv = Canvas(16, 16)
    dx = 2
    for y, w in ((3, 1), (4, 2), (5, 3), (6, 3), (7, 3), (8, 4), (9, 4), (10, 5), (11, 6)):
        x = 8 + (dx * (y - 2)) // 8
        cv.rect(x - w, y, x + w - 1, y, GOLD[1]), cv.rect(x - w, y, x - w + 1, y, GOLD[0]), cv.set(x + w - 1, y, GOLD[2])
    cv.rect(7 + dx, 12, 8 + dx, 13, GOLD[2]), cv.rect(7, 1, 8, 2, RED[1])
    cv.outline(P_OUT)
    return cv


def sign():
    cv = Canvas(24, 24)
    cv.rect(10, 15, 13, 23, SNAIL[2]), cv.rect(10, 15, 10, 23, SNAIL[1])
    cv.rect(1, 1, 22, 15, SNAIL[1]), cv.rect(1, 1, 22, 2, SNAIL[0]), cv.rect(1, 14, 22, 15, SNAIL[2])
    cv.set(3, 4, SNAIL[2]), cv.set(20, 4, SNAIL[2])
    cv.outline(P_OUT)
    return cv


def plate(f):
    """the score's board on the pergola's beam: the left end (its mirror is the right one), then the middle"""
    cv = Canvas(8, 24)
    a = 1 if f == 0 else 0
    cv.rect(a, 1, 7, 22, SNAIL[2]), cv.rect(a, 1, 7, 2, SNAIL[1])
    cv.rect(a, 0, 7, 0, P_OUT), cv.rect(a, 23, 7, 23, P_OUT)
    if f == 0:
        cv.rect(0, 1, 0, 22, P_OUT), cv.set(3, 5, SNAIL[1]), cv.set(3, 19, SNAIL[1])
    return cv


def glow(f):
    cv = Canvas(8, 8)
    cv.rect(3, 3, 4, 4, GOLD[0])
    if f == 0:
        for x, y in ((3, 1), (4, 6), (1, 4), (6, 3)):
            cv.set(x, y, GOLD[1])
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


def quarter(big):
    cv = Canvas(8, 8)
    for y in range(8):
        for x in range(8):
            cv.set(x, y, big.get(x, y))
    return cv


def press():
    """The ring round the fingertip as it stays on the glass: hold. The upper left quarter, mirrored by draw.c."""
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            if abs(math.hypot(x - 7.5, y - 7.5) - 6.4) < 0.6:
                cv.set(x, y, GOLD[0])
    cv.outline(P_OUT)
    return quarter(cv)


def arrow():
    cv = Canvas(16, 16)
    cv.rect(6, 2, 9, 7, GOLD[1]), cv.rect(6, 2, 7, 7, GOLD[0])
    for i in range(6):
        cv.rect(2 + i, 8 + i, 13 - i, 8 + i, GOLD[1])
        cv.set(2 + i, 8 + i, GOLD[0])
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


BUB = {"bub0": (32, 10), "bub1": (32, 12), "bub2": (32, 14), "bub3": (40, 16)}


def ahead():
    """A chevron to the right; draw.c puts its lower half under it."""
    cv = Canvas(16, 16)
    for y in range(2, 14):
        x = 1 + (y - 2 if y < 8 else 13 - y) * 3 // 4
        cv.rect(x, y, x + 2, y, GOLD[1])
        cv.set(x, y, GOLD[0])
    cv.outline(P_OUT)
    return quarter(cv)


def sprite_frame(name, i):
    if name in BUB:
        return bubble(BUB[name][0], BUB[name][1], i)
    if name in ("ele_walk", "ele_idle", "ele_sit"):
        return elephant(name[4:], i)
    f = {"trunk": trunk, "born": born, "burst": burst, "butterfly": butterfly, "ladybird": ladybird, "snail": snail,
         "hand": hand, "num": num, "bee": bee, "puff": puff, "leaf": leaf, "drop": drop, "gusth": gusth, "gustv": gustv, "star": star, "ouch": ouch,
         "jet": jet, "jettop": jettop, "splutter": splutter, "cloud": cloud, "bell": bell, "plate": plate, "glow": glow, "dpad": dpad}.get(name)
    if f:
        return f(i)
    return {"ele_icon": ele_icon, "snail_in": snail_in, "arrow": arrow, "ahead": ahead, "press": press, "sign": sign}[name]()


# ---- what the gardens are built of --------------------------------------------------------------------------------------------------------
BRIAR = [(188, 110, 122), (132, 62, 96), (88, 38, 80), (54, 22, 60)]
SPIKE = [(255, 240, 214), (236, 170, 158)]
ROSE = [(255, 158, 168), (240, 66, 92), (168, 24, 66)]
HEDGE = [(186, 226, 110), (124, 190, 84), (74, 150, 78), (40, 102, 74)]
STONE = [(236, 232, 224), (200, 194, 196), (152, 144, 160), (104, 96, 124)]
WOOD = [(240, 200, 140), (204, 152, 96), (156, 106, 72), (98, 62, 58)]
SANDY = [(250, 232, 188), (236, 208, 154), (208, 172, 120), (150, 112, 84)]
LAWN = [(168, 214, 104), (132, 192, 92), (98, 164, 86), (62, 126, 78)]


def blob(kind, state, look):
    """The middle cell of a 3x3 field whose neighbours are there or not: 0 alone, 1 in a row, 2 in a column, 3 at a cross,
    4 all round. The game takes a quarter of it for each corner of a cell."""
    there = {0: ((1, 1),), 1: ((0, 1), (1, 1), (2, 1)), 2: ((1, 0), (1, 1), (1, 2)), 3: ((0, 1), (1, 1), (2, 1), (1, 0), (1, 2)),
             4: [(i, j) for i in range(3) for j in range(3)]}[state]

    def filled(x, y):
        return (x // 16, y // 16) in there

    def depth(x, y):                                    # px to the open air, and which way it is
        best = (9, 0, 0)
        for k in range(8, 0, -1):                       # straight ones first: the edge's pattern follows it
            for dx, dy in ((k, 0), (-k, 0), (0, k), (0, -k)):
                if not filled(x + dx, y + dy):
                    best = (k, dx, dy)
        for dy in range(-8, 9):
            for dx in range(-8, 9):
                if not filled(x + dx, y + dy):
                    d = max(abs(dx), abs(dy)) if dx and dy else abs(dx) + abs(dy)
                    if d < best[0]:
                        best = (d, dx, dy)
        return best

    cv = Canvas(16, 16)
    for yy in range(16):
        for xx in range(16):
            x, y = 16 + xx, 16 + yy
            d, dx, dy = depth(x, y)
            t = xx if abs(dy) >= abs(dx) else yy
            if kind == "thorn":
                if d <= 3:                              # the spikes: 3 px, outside what counts as a touch
                    h = (0, 1, 3, 1, 0, 0, 2, 0)[(t + (3 if dy > 0 or dx > 0 else 0)) % 8]
                    if h > 3 - d:
                        cv.set(xx, yy, SPIKE[0] if d <= 2 else SPIKE[1])
                    continue
                if d == 4:
                    cv.set(xx, yy, BRIAR[3])
                    continue
                c = BRIAR[2]
                for s in range(2):                      # the stems, twisted: a 16-px loop
                    v = (yy - (4 + 8 * s + 2.6 * math.sin((xx + 5 * s) * math.pi / 8))) % 16
                    if v < 2.4:
                        c = BRIAR[0] if v < 1 else BRIAR[1]
                    elif v < 3.4:
                        c = BRIAR[3]
                u = (xx - (6 + 3 * math.cos(yy * math.pi / 8))) % 16
                if u < 1.8:
                    c = BRIAR[1] if u > 0.9 else BRIAR[0]
                if (xx + yy * 3) % 13 == 0 and c == BRIAR[2]:
                    c = HEDGE[3]
                cv.set(xx, yy, c)
            else:
                cut = (2, 1, 1, 0, 0, 1, 1, 2)[t % 8]
                if d <= cut:
                    continue
                if d == cut + 1:
                    cv.set(xx, yy, HEDGE[3])
                    continue
                k = (xx * 7 + yy * 11 + (xx // 4) * (yy // 4) * 5) % 16
                c = HEDGE[1] if k < 7 else HEDGE[2] if k < 13 else HEDGE[3]
                if d < 6 and (dy < 0 or dx < 0):
                    c = HEDGE[0] if k < 9 else HEDGE[1]
                elif d < 6:
                    c = HEDGE[2] if k < 9 else HEDGE[3]
                cv.set(xx, yy, c)
    if look:
        if kind == "thorn":                             # a rose
            for cx, cy, r in ((8, 8, 4.2),):
                hs.ellipse(cv, cx, cy, r + 0.9, r + 0.9, ROSE + [ROSE[2]], flat=BRIAR[3])
                hs.ellipse(cv, cx, cy, r, r, ROSE + [ROSE[2]], flat=ROSE[1])
                for px, py, c in ((6, 5, 0), (7, 5, 0), (8, 5, 0), (5, 6, 0), (5, 7, 0), (7, 7, 0), (8, 7, 2), (9, 8, 2), (9, 7, 2), (8, 9, 2),
                                  (7, 9, 2), (10, 10, 2), (9, 11, 2), (11, 8, 2), (11, 9, 2), (6, 8, 2), (7, 8, 0)):
                    cv.set(px, py, ROSE[c])
        else:                                           # blossom
            for px, py in ((4, 5), (11, 10)):
                for ox, oy in ((0, -1), (-1, 0), (1, 0), (0, 1)):
                    cv.set(px + ox, py + oy, STONE[0])
                cv.set(px, py, SANDY[1])
    return cv


def basin():
    """The fountain's bowl, on the path."""
    cv = Canvas(16, 16)
    cv.rect(5, 11, 10, 14, STONE[2]), cv.rect(5, 11, 6, 14, STONE[1])
    cv.rect(3, 15, 12, 15, STONE[2])
    for y, x0 in ((7, 0), (8, 0), (9, 1), (10, 3)):
        cv.rect(x0, y, 15 - x0, y, STONE[1] if y < 9 else STONE[2]), cv.rect(x0, y, x0 + 4, y, STONE[0])
    cv.rect(2, 6, 13, 6, (150, 212, 244)), cv.rect(5, 6, 8, 6, STONE[0])
    cv.outline(STONE[3])
    return cv


def post(part):
    """The gate between two gardens: a post from the path to the beam, white flowers climbing on it."""
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(5, 11):
            cv.set(x, y, WOOD[3] if x in (5, 10) else WOOD[0] if x == 6 else WOOD[2] if x == 9 else WOOD[1])
    if part == "foot":
        cv.rect(3, 11, 12, 15, STONE[1]), cv.rect(3, 11, 12, 11, STONE[0]), cv.rect(3, 15, 12, 15, STONE[3]), cv.rect(12, 12, 12, 15, STONE[2])
    for y in range(16):                                 # the climber: a wave of 16 px
        x = 8 + 4.2 * math.sin(y * math.pi / 8)
        cv.set(int(x), y, HEDGE[3]), cv.set(int(x) + 1, y, HEDGE[2])
    for x, y in ((3, 3), (12, 6), (4, 12), (11, 14)):
        if part == "foot" and y > 8:
            continue
        cv.rect(x - 1, y, x + 1, y, HEDGE[2]), cv.set(x, y - 1, HEDGE[1])
    for x, y in ((12, 2), (3, 8)):
        for ox, oy in ((0, -1), (-1, 0), (1, 0), (0, 1)):
            cv.set(x + ox, y + oy, STONE[0])
        cv.set(x, y, (252, 206, 84))
    if part == "top":
        cv.rect(2, 0, 13, 3, WOOD[1]), cv.rect(2, 0, 13, 0, WOOD[0]), cv.rect(2, 4, 13, 4, WOOD[3])
    return cv


def beam():
    """The pergola over the path, 128 px of it; stage y 8 .. 39: leaves on it, the beam (24 .. 31), a few leaves under it."""
    cv = Canvas(128, 32)
    rng = random.Random(12)
    for x in range(128):
        for y in range(16, 24):
            c = WOOD[0] if y == 17 else WOOD[1] if y < 21 else WOOD[2]
            if (x * 3 + y * 17) % 23 == 0 and 17 < y < 22:
                c = WOOD[2]
            cv.set(x, y, WOOD[3] if y in (16, 23) else c)
    for rx in range(8, 128, 32):                        # the rafters' ends
        cv.rect(rx, 13, rx + 7, 22, WOOD[1]), cv.rect(rx, 13, rx + 7, 13, WOOD[0]), cv.rect(rx, 13, rx, 22, WOOD[0]), cv.rect(rx + 7, 13, rx + 7, 22, WOOD[2])
        for x in range(rx - 1, rx + 9):
            cv.set(x, 12, WOOD[3]), cv.set(x, 23, WOOD[3])
        for y in range(12, 24):
            cv.set(rx - 1, y, WOOD[3]), cv.set(rx + 8, y, WOOD[3])
    for k in range(20):                                 # the vine lies on it
        cx, cy, r = k * 6.4 + rng.randint(-2, 2), 13 + rng.randint(-3, 2), rng.choice((3, 4, 5))
        for y in range(int(cy) - r - 1, int(cy) + r + 2):
            for x in range(int(cx) - r - 1, int(cx) + r + 2):
                d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
                if y < 0 or y > 21:
                    continue
                if d < r:
                    n = ((x - cx) * hs.LIGHT_DIR[0] + (y - cy) * hs.LIGHT_DIR[1]) / r
                    cv.set(x % 128, y, HEDGE[0] if n > 0.55 else HEDGE[1] if n > 0 else HEDGE[2])
                elif d < r + 1 and cv.get(x % 128, y) not in HEDGE[:3]:
                    cv.set(x % 128, y, HEDGE[3])
    for x, y in ((14, 9), (37, 12), (61, 8), (83, 12), (105, 9), (121, 13)):       # white flowers
        for ox, oy in ((0, -1), (-1, 0), (1, 0), (0, 1), (0, 0)):
            cv.set(x + ox, y + oy, STONE[0] if ox or oy else (252, 206, 84))
    for x in (4, 27, 50, 72, 95, 118):                  # leaves that hang down: soft to a bubble
        n = 3 + x % 3
        for y in range(24, 24 + n):
            cv.set(x, y, HEDGE[3]), cv.set(x + 1, y, HEDGE[2])
        cv.set(x - 1, 23 + n, HEDGE[2]), cv.set(x + 2, 22 + n, HEDGE[1]), cv.set(x, 24 + n, HEDGE[1])
    return cv


def ground():
    """Stage y 208 .. 383, a 256-px loop: the path, its edging, the lawn with its flowers (a phone held upright sees them)."""
    cv = Canvas(256, 176)
    rng = random.Random(4)
    for y in range(176):
        for x in range(256):
            if y < 18:
                c = SANDY[3] if y == 0 else SANDY[0] if y < 3 else SANDY[1] if y < 13 else SANDY[2]
            elif y < 24:
                c = STONE[3] if y in (18, 23) or x % 16 == 0 else STONE[0] if y == 19 or x % 16 == 1 else STONE[1] if y < 22 else STONE[2]
            else:
                c = LAWN[3] if y == 24 else LAWN[1] if ((x // 32) + 0) % 2 else LAWN[2]
                if y > 24 and (x * 5 + y * 3) % 32 == 7:
                    c = LAWN[0] if (x // 32) % 2 else LAWN[1]
            cv.set(x, y, c)
    for k in range(26):                                 # pebbles
        x, y = (k % 13) * 20 + (k // 13) * 9, (6, 10, 14, 8)[k % 4]
        cv.set(x, y, SANDY[3]), cv.set(x + 1, y, SANDY[2]), cv.set(x, y - 1, SANDY[0])
    petals = [(ROSE[1], ROSE[0]), (STONE[0], STONE[1]), ((252, 206, 84), SANDY[0]), ((150, 130, 230), (200, 190, 255))]
    for row in range(2, 10):                            # (16 px of plain lawn first: a title's texts are on it) tufts and flowers on a 16-px grid
        for col in range(16):
            k = rng.randint(0, 9)
            x, y = col * 16, 16 + row * 16
            if k < 3:
                for ox, h in ((4, 3), (6, 5), (8, 4)):
                    for j in range(h):
                        cv.set(x + ox, y + 14 - j, LAWN[3] if j < 2 else LAWN[0])
            elif k < 7 and row > 0:
                a, b = petals[(k + row) % 4]
                cv.rect(x + 8, y + 9, x + 8, y + 14, LAWN[3]), cv.set(x + 6, y + 12, LAWN[3]), cv.set(x + 7, y + 13, LAWN[3]), cv.set(x + 10, y + 11, LAWN[3])
                for ox in range(-3, 4):
                    for oy in range(-3, 4):
                        if abs(ox) + abs(oy) < 4 and not (ox == 0 and oy == 0):
                            cv.set(x + 8 + ox, y + 6 + oy, b if ox + oy < -1 else a)
                cv.rect(x + 7, y + 5, x + 8, y + 6, SANDY[1] if a != petals[2][0] else ROSE[1])
    return cv


def garden():
    cv = Canvas(GARDEN[1], GARDEN[2])
    for look in range(2):
        for s in range(5):
            cv.paste(blob("thorn", s, look), BLOB_THORN[0] + (look * 5 + s) * 16, BLOB_THORN[1])
            cv.paste(blob("hedge", s, look), BLOB_HEDGE[0] + (look * 5 + s) * 16, BLOB_HEDGE[1])
    cv.paste(basin(), *G_BASIN), cv.paste(post(""), *G_POST), cv.paste(post("top"), *G_POSTTOP), cv.paste(post("foot"), *G_POSTFOOT)
    cv.paste(beam(), *G_BEAM), cv.paste(ground(), *G_GROUND)
    return cv


# ---- behind the garden ------------------------------------------------------------------------------------------------------------------------
HILL = [(178, 214, 214), (156, 200, 196)]
FTREE = [(158, 206, 160), (130, 186, 148), (108, 166, 142)]
FLAWN = [(190, 224, 150), (170, 210, 140), (146, 192, 134)]
FGLASS = [(222, 242, 240), (190, 222, 226), (150, 190, 204)]
FBED = [(240, 180, 184), (246, 224, 164), (206, 190, 230)]


def far():
    """512 x 176, stage y 32 .. 207; the upper part goes at 1/4 of the garden's speed, from FAR_CUT down at 1/2."""
    W, H = FAR[1], FAR[2]
    cv = Canvas(W, H)
    rng = random.Random(9)
    for x in range(W):
        a = x * 2 * math.pi / W
        h1 = int(66 + 10 * math.sin(2 * a + 1) + 5 * math.sin(5 * a))
        h2 = int(84 + 6 * math.sin(3 * a) + 4 * math.sin(7 * a + 2))
        for y in range(h1, 128):
            cv.set(x, y, HILL[0] if y < h2 else HILL[1])

    def tree(cx, foot, r, tall):
        for y in range(foot - r * (3 if tall else 2) - 2, foot + 1):
            for x in range(cx - r - 1, cx + r + 2):
                cy = foot - r * (1.5 if tall else 1.1)
                ry = r * (1.55 if tall else 1.0)
                d = ((x - cx) / float(r)) ** 2 + ((y - cy) / ry) ** 2
                if d <= 1:
                    n = -(x - cx) / float(r) * 0.6 - (y - cy) / ry * 0.8
                    cv.set(x % W, y, FTREE[0] if n > 0.5 else FTREE[1] if n > -0.2 else FTREE[2])
    for k in range(26):
        tree(k * 20 + rng.randint(-5, 5), 116 + rng.randint(-3, 3), rng.choice((9, 11, 13, 7)), rng.random() < 0.35)
    # the glasshouse
    gx, gy = 300, 116
    for y in range(-34, 1):
        w = 30 if y > -20 else int(30 - (-20 - y) * 1.9)
        for x in range(-w, w + 1):
            edge = abs(x) >= w - 1 or y in (0, -20, -34) or x % 10 == 0 or (y == -10)
            cv.set(gx + x, gy + y, FGLASS[2] if edge else FGLASS[0] if (x + y) % 20 < 6 else FGLASS[1])
    for y in range(112, H):                             # the lawn, its beds in rows
        for x in range(W):
            if y >= 116 or (cv.get(x, y) in (None, HILL[0], HILL[1])):
                cv.set(x, y, FLAWN[0] if y < 118 else FLAWN[1] if y < 150 else FLAWN[2])
    for y0, step, c in ((126, 16, 0), (140, 16, 1), (158, 32, 2)):
        for x in range(W):
            q = x % step
            if (x // 64) % 2 == (y0 // 14) % 2:
                continue
            for j in range(5):
                if j == 0 and q % 4 in (0, 3):
                    continue
                cv.set(x, y0 + j, FTREE[2] if j > 2 else FBED[c] if (q % 4) in (1, 2) else FTREE[1])
    return cv


FAR_CUT = 152 - 32


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        assert x + w * frames <= SHEET_W and y + h <= SHEET_H, name
        for i in range(frames):
            im.paste(sprite_frame(name, i).image(), (x + i * w, y))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), GARDEN[0]: garden().image(), FAR[0]: far().image()}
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
