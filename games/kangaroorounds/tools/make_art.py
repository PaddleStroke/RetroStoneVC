#!/usr/bin/env python3
"""Kangaroo Rounds: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and panorama is drawn here and in boxers.py with
games/common/tools/house_style.py. The sheet layouts are shared with build_assets.py.

Writes, in the art folder (default games/kangaroorounds/art):
  boxers.png           the hero and the eight rivals, a row each, frames of 72x64 (boxers.py)
  sprites.png          the signs, the points, the effects, the touch buttons' icons
  tiles/ring.png       the front layer: the ring, its ropes, the red earth, 512x448 (its first line is stage y -96)
  tiles/far.png        the back layer: the table mountains, the gum trees, the lamps, the audience, the same size
  tiles/far-title.png  the same without the lamps and the low clouds, for the title's texts

    python3 games/kangaroorounds/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE.
"""
import argparse
import math
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(HERE)
ROOT = os.path.abspath(os.path.join(GAME, "..", ".."))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, "games", "common", "tools"))
import house_style as hs  # noqa: E402
import boxers  # noqa: E402

Canvas = hs.Canvas
SHEET_W, SHEET_H = 256, 120
# name, x, y, w, h, frames, palette group (props: OBJ 2; fx: OBJ 6; icon: the hero's)
SPRITES = [
    ("hero_icon", 0, 0, 16, 16, 1, "hero"),          # the title's player slots, the results
    ("sign", 0, 16, 32, 48, 3, "props"),             # the joey's: hop, boop, hands off
    ("pip", 128, 16, 8, 8, 2, "props"),              # a point of the bout: won, not yet
    ("tick", 144, 16, 8, 8, 3, "props"),             # the ladder: beaten, now, not yet
    ("lock", 168, 16, 8, 8, 1, "props"),
    ("plus", 176, 16, 16, 16, 1, "props"),           # a free place on this phone
    ("pay", 96, 32, 16, 16, 4, "props"),             # +1 .. +4
    ("bell", 160, 32, 24, 24, 2, "props"),
    ("confetti", 96, 48, 8, 8, 4, "props"),
    ("hand", 128, 48, 16, 16, 2, "props"),
    ("shade", 0, 64, 48, 8, 1, "fx"),
    ("star", 48, 64, 8, 8, 2, "fx"),                 # round a dizzy head
    ("zed", 64, 64, 8, 8, 2, "fx"),
    ("sweat", 80, 64, 8, 8, 1, "fx"),
    ("puff", 0, 72, 16, 16, 3, "fx"),
    ("near", 48, 72, 16, 16, 2, "fx"),               # a close call
    ("glint", 80, 72, 16, 16, 3, "fx"),              # on a glove drawn back
    ("pow", 128, 64, 32, 32, 2, "fx"),
    ("ring", 192, 64, 32, 32, 2, "fx"),              # here, now
    ("icon_hop", 0, 104, 16, 16, 1, "fx"),           # on the touch buttons (house_touch.h)
    ("icon_boop", 16, 104, 16, 16, 1, "fx"),
]
Y0 = -96                                             # the panoramas' first line, stage y
W, H = 512, 448
RING = ("tiles/ring.png", W, H)
FAR = ("tiles/far.png", W, H)
FAR_TITLE = ("tiles/far-title.png", W, H)            # the title's: neither lamps nor low clouds behind its texts

# ---- the colours ---------------------------------------------------------------------------------------------------------
P_OUT = (30, 20, 46)
WHITE = (252, 250, 244)
CREAM = [(255, 240, 206), (232, 204, 156)]
WOOD = [(214, 150, 92), (160, 98, 62)]
RED = boxers.RED
BLUE = [(112, 196, 246), (46, 122, 216), (30, 66, 150)]
GOLD = [(255, 236, 132), (250, 194, 54), (190, 114, 34)]
GREY = [(170, 166, 192), (98, 90, 124)]
F_OUT = (30, 20, 46)
DUST = [(255, 226, 184), (232, 172, 122)]


# ---- icons: the same on the signs and on the buttons ------------------------------------------------------------------------------
def icon_hop(cv, cx, cy, k, c, dark, thick=0.19):
    """a leap back: an arc from right to left, its arrow head"""
    pts = [(cx + k * 0.95 * math.cos(math.radians(a)), cy + k * 0.35 - k * 0.95 * math.sin(math.radians(a))) for a in range(8, 150, 12)]
    for (ax, ay), (bx, by) in zip(pts, pts[1:]):
        hs.capsule(cv, ax, ay, bx, by, k * thick, None, flat=c)
    ex, ey = cx - k * 0.86, cy + k * 0.50
    n = int(k * 0.62)
    for i in range(n + 1):
        cv.rect(int(ex - (n - i) * 0.95), int(ey - n + i + 1), int(ex + (n - i) * 0.95), int(ey - n + i + 1), c)
    cv.rect(int(cx + k * 0.45), int(cy + k * 0.62), int(cx + k * 1.2), int(cy + k * 0.62) + max(1, int(k * 0.16)), dark)


def icon_glove(cv, cx, cy, k, ramp):
    """a boxing glove, seen from the side, its cuff to the left"""
    r4 = [ramp[0], ramp[1], ramp[1], ramp[2]]
    cv.rect(int(cx - k * 1.05), int(cy - k * 0.42), int(cx - k * 0.6), int(cy + k * 0.62), WHITE)
    hs.ellipse(cv, cx + k * 0.15, cy, k * 0.86, k * 0.76, r4)
    cv.rect(int(cx - k * 0.6), int(cy + k * 0.1), int(cx), int(cy + k * 0.6), ramp[1])
    hs.ellipse(cv, cx - k * 0.05, cy - k * 0.52, k * 0.46, k * 0.34, r4)
    cv.rect(int(cx + k * 0.2), int(cy - k * 0.45), int(cx + k * 0.45), int(cy - k * 0.36), WHITE)


def icon_wait(cv, cx, cy, k):
    """hands off: the boop's glove, crossed out. True of raised gloves and of a ball of spikes"""
    icon_glove(cv, cx, cy, k, RED)
    n = int(k) + 1
    for i in range(-n, n + 1):
        for d in (0, 1):
            cv.set(int(cx + i) + d, int(cy - 1 + i), P_OUT)
            cv.set(int(cx + i) + d, int(cy - 1 - i), P_OUT)


def sign(f):
    """A board on a stick: it comes up out of the pouch."""
    cv = Canvas(32, 48)
    cv.rect(15, 26, 16, 47, WOOD[0]), cv.rect(17, 26, 17, 47, WOOD[1])
    cv.rect(2, 2, 29, 26, CREAM[0]), cv.rect(2, 25, 29, 26, CREAM[1]), cv.rect(28, 3, 29, 26, CREAM[1])
    for x, y in ((2, 2), (29, 2), (2, 26), (29, 26)):
        cv.set(x, y, None)
    for x in (4, 27):
        cv.set(x, 4, WOOD[1])
    if f == 0:
        icon_hop(cv, 16, 12, 9.4, BLUE[1], BLUE[2])
    elif f == 1:
        icon_glove(cv, 16, 14, 9.4, RED)
    else:
        icon_wait(cv, 16, 14, 9.4)
    cv.outline(P_OUT)
    return cv


def dot(c, r):
    cv = Canvas(8, 8)
    hs.ellipse(cv, 4, 4, r, r, c)
    cv.outline(P_OUT)
    return cv


def pip(f):
    return dot([GOLD[0], GOLD[0], GOLD[1], GOLD[2]], 2.9) if f == 0 else dot([GREY[1]] * 4, 2.2)


def tick(f):
    return dot(([GOLD[0], GOLD[0], GOLD[1], GOLD[1]], [WHITE] * 4, [GREY[1]] * 4)[f], 2.9 if f < 2 else 2.0)


def lock():
    cv = Canvas(8, 8)
    cv.rect(1, 3, 6, 6, GOLD[1]), cv.rect(2, 1, 2, 2, CREAM[1]), cv.rect(5, 1, 5, 2, CREAM[1]), cv.rect(3, 0, 4, 0, CREAM[1])
    cv.rect(3, 4, 4, 5, P_OUT)
    return cv


def plus():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 8, 6.4, 6.4, [BLUE[1]] * 2 + [BLUE[2]] * 2)
    cv.rect(7, 4, 8, 11, WHITE), cv.rect(4, 7, 11, 8, WHITE)
    cv.outline(P_OUT)
    return cv


def pay(f):
    """+N: white, gold from three on"""
    cv = Canvas(16, 16)
    c, d = (WHITE, CREAM[1]) if f < 2 else (GOLD[0], GOLD[1])
    cv.rect(3, 4, 4, 9, c), cv.rect(1, 6, 6, 7, c)
    g = (["..#", ".##", "###", ".##", ".##", ".##", ".##", ".##", ".##", ".##"],
         [".####.", "######", "##..##", "....##", "...##.", "..##..", ".##...", "##....", "######", "######"],
         [".####.", "######", "##..##", "....##", "..###.", "..###.", "....##", "##..##", "######", ".####."],
         ["...##.", "..###.", ".####.", "##.##.", "##.##.", "######", "######", "...##.", "...##.", "...##."])[f]
    for y, row in enumerate(g):
        for x, ch in enumerate(row):
            if ch == "#":
                cv.set(8 + x, 2 + y, c if y < 7 else d)
    cv.outline(P_OUT)
    return cv


def bell(f):
    cv = Canvas(24, 24)
    s = 2 if f else 0
    for y in range(6, 18):
        w = 3 + (y - 6) * 0.42 + (2 if y > 15 else 0)
        for x in range(24):
            if abs(x + 0.5 - 12 - s * (y - 6) / 10.0) <= w:
                u = (x + 0.5 - 12 - s) / w
                cv.set(x, y, GOLD[0] if u < -0.35 else GOLD[1] if u < 0.4 else GOLD[2])
    cv.rect(10, 3, 13, 5, GOLD[1]), cv.rect(11 + s, 18, 13 + s, 20, GOLD[2])
    cv.outline(P_OUT)
    return cv


def confetti(f):
    cv = Canvas(8, 8)
    c = (RED[1], GOLD[0], BLUE[1], WHITE)[f]           # (BLUE[0] would be the props' 16th colour: all of them would be rounded)
    for i in range(3):
        cv.rect(2 + i, 2 + i, 4 + i, 2 + i, c)
    return cv


def hand(f):
    """A white glove, its finger up: press here."""
    cv = Canvas(16, 16)
    y = 1 if f else 0
    cv.rect(6, 1 + y, 7, 8 + y, WHITE)
    cv.rect(4, 7 + y, 12, 12 + y, WHITE), cv.rect(8, 5 + y, 11, 7 + y, WHITE)
    cv.rect(2, 7 + y, 4, 9 + y, WHITE)
    for x in (8, 10):
        cv.rect(x, 6 + y, x, 8 + y, CREAM[1])
    cv.rect(11, 8 + y, 12, 12 + y, CREAM[1]), cv.rect(5, 13 + y, 11, 13 + y, RED[1])
    cv.outline(P_OUT)
    return cv


# ---- effects --------------------------------------------------------------------------------------------------------------------
def shade():
    cv = Canvas(48, 8)
    for y in range(8):
        for x in range(48):
            if ((x + 0.5 - 24) / 20.0) ** 2 + ((y + 0.5 - 4) / 3.4) ** 2 <= 1:
                cv.set(x, y, (150, 112, 104))
    return cv


def star(f):
    cv = Canvas(8, 8)
    for x, y in ((3, 1), (4, 1), (3, 2), (4, 2), (1, 3), (2, 3), (3, 3), (4, 3), (5, 3), (6, 3), (2, 4), (3, 4), (4, 4), (5, 4), (2, 5), (5, 5)):
        cv.set(x, y, GOLD[0] if f == 0 else GOLD[1])
    cv.outline(F_OUT)
    return cv


def zed(f):
    cv = Canvas(8, 8)
    n = 5 if f == 0 else 4
    cv.rect(1, 1, n, 1, WHITE), cv.rect(1, n, n, n, WHITE)
    for i in range(n):
        cv.set(n - i, 1 + i, WHITE)
    cv.outline(F_OUT)
    return cv


def sweat():
    cv = Canvas(8, 8)
    cv.set(3, 1, BLUE[0]), cv.rect(3, 2, 4, 3, BLUE[0]), cv.rect(2, 4, 5, 5, BLUE[0]), cv.set(3, 4, WHITE), cv.rect(3, 6, 4, 6, BLUE[1])
    cv.outline(F_OUT)
    return cv


def puff(f):
    cv = Canvas(16, 16)
    for px, py, r in (((8, 11, 4),), ((5, 10, 3.6), (11, 10, 3.6), (8, 7, 3.4)), ((3, 8, 2.8), (12, 8, 2.8), (8, 4, 2.6)))[f]:
        for y in range(16):
            for x in range(16):
                d = math.hypot(x + 0.5 - px, y + 0.5 - py)
                if d < r and (f < 2 or hs.checker(x, y)):
                    cv.set(x, y, DUST[0] if x + y < px + py else DUST[1])
    return cv


def near(f):
    """a close call: a small burst of lines"""
    cv = Canvas(16, 16)
    for i in range(8):
        a = i * math.pi / 4 + f * math.pi / 8
        r0, r1 = (2.5, 5.5) if f == 0 else (5, 7.4)
        hs.capsule(cv, 8 + r0 * math.cos(a), 8 + r0 * math.sin(a), 8 + r1 * math.cos(a), 8 + r1 * math.sin(a), 0.8, None,
                   flat=GOLD[0] if i % 2 else WHITE)
    return cv


def glint(f):
    cv = Canvas(16, 16)
    n = (3, 7, 5)[f]
    for i in range(-n, n + 1):
        cv.set(8 + i, 8, WHITE if abs(i) < n - 1 else GOLD[0]), cv.set(8, 8 + i, WHITE if abs(i) < n - 1 else GOLD[0])
    for i in range(-(n // 2), n // 2 + 1):
        cv.set(8 + i, 8 + i, GOLD[0]), cv.set(8 + i, 8 - i, GOLD[0])
    cv.rect(7, 7, 9, 9, WHITE)
    return cv


def pow_(f):
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            X, Y = x + 0.5 - 16, y + 0.5 - 16
            r, a = math.hypot(X, Y), math.atan2(Y, X)
            m = abs(((a / (2 * math.pi) * 8 + f * 0.5) % 1.0) - 0.5) * 2
            R = (12, 15)[f] - (6, 7)[f] * m
            if (f == 0 or r > 7) and r < R:
                cv.set(x, y, WHITE if r < R - 4 else GOLD[0] if r < R - 2 else GOLD[1])
    cv.outline(RED[1])
    return cv


def ring_(f):
    cv = Canvas(32, 32)
    R = 14.5 if f == 0 else 11.5
    for y in range(32):
        for x in range(32):
            d = math.hypot(x + 0.5 - 16, y + 0.5 - 16)
            if R - 2 < d <= R:
                cv.set(x, y, GOLD[0])
            elif R - 3 < d <= R + 1:
                cv.set(x, y, GOLD[2])
    return cv


def button_icon(boop):
    """The sign's picture on a touch button: a leap back, a glove."""
    cv = Canvas(16, 16)
    if boop:
        icon_glove(cv, 8, 8, 6.4, RED)
    else:
        icon_hop(cv, 8.6, 6.8, 6.8, WHITE, BLUE[0], 0.26)
    cv.outline(F_OUT)
    return cv


def hero_icon():
    L = boxers.LOOKS["roo"]
    F = L.fur
    cv = Canvas(16, 16)
    for x0, x1 in ((4, 3), (8, 10)):
        boxers.limb(cv, [(x0 + 0.5, 7), (x1 + 0.5, 2.5)], 1.9, F, 1.4)
    hs.ellipse(cv, 6.5, 8.5, 4.6, 4.2, F)
    boxers.limb(cv, [(8, 10), (12, 10.4)], 2.4, [F[0], F[0], F[1], F[2]], 1.9)
    cv.rect(13, 9, 14, 10, boxers.INK)
    for x in (6, 9):
        cv.rect(x, 7, x + 1, 8, boxers.INK), cv.set(x, 7, boxers.WHITE)
    cv.rect(2, 13, 9, 14, RED[1]), cv.rect(2, 13, 5, 13, RED[0]), cv.rect(1, 14, 2, 14, RED[2])
    cv.outline(L.out)
    return cv


def sprite_frame(name, i):
    f = {"sign": sign, "pip": pip, "tick": tick, "pay": pay, "bell": bell, "confetti": confetti, "hand": hand,
         "star": star, "zed": zed, "puff": puff, "near": near, "glint": glint, "pow": pow_, "ring": ring_}.get(name)
    if f:
        return f(i)
    return {"hero_icon": hero_icon, "lock": lock, "plus": plus, "shade": shade, "sweat": sweat,
            "icon_hop": lambda: button_icon(0),
            "icon_boop": lambda: button_icon(1)}[name]()


# ---- the fair: two panoramas, 512 x 448, their first line is stage y -96 -----------------------------------------------------------
FLOOR_BACK, FLOOR_Y, APRON_Y, EARTH_Y = 170, 210, 215, 238          # stage lines: the ring's back edge, front edge, apron, the ground
BACK_L, BACK_R, FRONT_L, FRONT_R = 84, 236, 30, 290
CANVAS = [(250, 236, 206), (236, 214, 178), (214, 184, 152), (166, 126, 122)]
ROPES = [[(255, 246, 236), (214, 190, 196)], [(238, 96, 84), (172, 52, 72)], [(96, 158, 226), (54, 96, 176)]]
APRON = [(76, 72, 136), (54, 48, 104), (38, 32, 78)]
EARTH = [(214, 116, 78), (190, 94, 70), (164, 76, 66), (128, 56, 60)]
TUFT = [(150, 158, 92), (104, 122, 82)]
BULB = [(255, 252, 214), (255, 214, 104)]                            # never tinted by the hour (build_assets.py)


def layer():
    cv = Canvas(W, H)

    def put(x, y, c):                                               # stage coordinates
        if Y0 <= y < Y0 + H:
            cv.set(x % W, y - Y0, c)

    def rect(x0, y0, x1, y1, c):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                put(x, y, c)

    def disc(cx, cy, rx, ry, c, cond=None):
        for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
            for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
                if ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2 <= 1 and (cond is None or cond(x, y)):
                    put(x, y, c)
    return cv, put, rect, disc


def ring():
    cv, put, rect, disc = layer()
    # the red earth, its period 64 px: tiles are dear
    for x in range(W):
        for y in range(FLOOR_BACK + 26, Y0 + H):
            c = EARTH[0] if y < 246 else EARTH[1] if y < 288 else EARTH[2]
            if (242 <= y < 246 and hs.checker(x, y)) or (284 <= y < 288 and hs.checker(x, y)):
                c = EARTH[1] if y < 250 else EARTH[2]
            put(x, y, c)
    for i, (x, y) in enumerate(((6, 252), (30, 262), (50, 274), (14, 300), (42, 312), (24, 330), (58, 296), (8, 206), (40, 222))):
        for k in range(0, W, 64):
            if i % 3 == 0:
                for d, hh in ((0, 3), (2, 5), (4, 4), (6, 2)):
                    rect(x + k + d, y - hh, x + k + d, y, TUFT[d // 2 % 2])
            else:
                rect(x + k, y, x + k + 4, y, EARTH[3]), rect(x + k + 1, y - 1, x + k + 3, y - 1, EARTH[1])
    # the canvas, in perspective, its rim; the apron and its pennants
    for y in range(FLOOR_BACK, FLOOR_Y + 1):
        k = (y - FLOOR_BACK) / float(FLOOR_Y - FLOOR_BACK)
        x0, x1 = int(BACK_L + (FRONT_L - BACK_L) * k), int(BACK_R + (FRONT_R - BACK_R) * k)
        for x in range(x0, x1 + 1):
            c = CANVAS[1] if y < 178 else CANVAS[0]
            if 176 <= y < 180 and hs.checker(x, y):
                c = CANVAS[1]
            if y == FLOOR_BACK or x < x0 + 2 or x > x1 - 2:
                c = CANVAS[2]
            put(x, y, c)
    for y in range(180, 206):                                       # a kangaroo's paw print in the middle
        for x in range(120, 201):
            u, v = (x + 0.5 - 160) / 34.0, (y + 0.5 - 193) / 10.0
            if u * u + v * v <= 1 and u * u + v * v > 0.72:
                put(x, y, CANVAS[1])
    rect(FRONT_L, FLOOR_Y + 1, FRONT_R, FLOOR_Y + 2, CANVAS[2]), rect(FRONT_L, FLOOR_Y + 3, FRONT_R, APRON_Y - 1, CANVAS[3])
    for x in range(FRONT_L, FRONT_R + 1):
        for y in range(APRON_Y, EARTH_Y + 1):
            c = APRON[1] if (x - 32) % 16 < 13 else APRON[2]
            s = (x - 32) % 16
            depth = 11 - abs(s * 2 - 15) * 11 // 15
            if y < APRON_Y + depth:
                c = (ROPES[1][0], GOLD[1], ROPES[2][0], ROPES[0][0])[((x - 32) // 16) % 4]
            if y == APRON_Y:
                c = ROPES[0][0]
            if y == EARTH_Y:
                c = EARTH[3]
            put(x, y, c)
    # the ropes: three at the back, two sides
    for i, dy in enumerate((40, 27, 14)):
        col = ROPES[i]
        for x in range(BACK_L, BACK_R + 1):
            put(x, FLOOR_BACK - dy, col[0]), put(x, FLOOR_BACK - dy + 1, col[1])
        for s in (-1, 1):
            xa, xb = (BACK_L, FRONT_L) if s < 0 else (BACK_R, FRONT_R)
            n = abs(xb - xa)
            for k in range(n + 1):
                x = xa + s * k
                y = int(round(FLOOR_BACK - dy + (FLOOR_Y - FLOOR_BACK - dy * 0.45) * k / n))
                put(x, y, col[0]), put(x, y + 1, col[0]), put(x, y + 2, col[1])
    # the posts and their cushions
    for x, y0, y1, w in ((BACK_L, 122, FLOOR_BACK + 1, 3), (BACK_R, 122, FLOOR_BACK + 1, 3), (FRONT_L, 146, EARTH_Y, 4), (FRONT_R, 146, EARTH_Y, 4)):
        c = ROPES[1] if x < 160 else ROPES[2]
        rect(x - w, y0, x + w - 1, y1, ROPES[0][0]), rect(x + 1, y0, x + w - 1, y1, ROPES[0][1])
        rect(x - w - 1, y0 + 4, x + w, y0 + 38 + w * 2, c[0]), rect(x + 1, y0 + 4, x + w, y0 + 38 + w * 2, c[1])
        rect(x - w, y0 - 2, x + w - 1, y0 - 1, GOLD[1]), rect(x - w, y1, x + w - 1, y1, CANVAS[3])
    # the front row, from behind (only a phone held upright shows it whole)
    N = [(78, 40, 62), (58, 30, 54)]

    def head(cx, y, k):
        disc(cx, y + 12, 13, 12, N[0]), rect(cx - 17, y + 22, cx + 16, y + 38, N[0]), disc(cx, y + 24, 17, 6, N[0])
        rect(cx + 6, y + 24, cx + 16, y + 38, N[1])
        for s in (-1, 1):
            if k == 0:                                              # long ears
                for i in range(16):
                    rect(cx + s * (6 + i // 5) - 2, y + 4 - i, cx + s * (6 + i // 5) + 2, y + 4 - i, N[0])
            elif k == 1:                                            # round ones
                disc(cx + s * 12, y + 3, 7, 7, N[0]), disc(cx + s * 12, y + 3, 4, 4, N[1])
            elif k == 2:                                            # a crest
                for i in range(4):
                    rect(cx - 5 + i * 3, y - 6 + abs(i * 2 - 3) * 2, cx - 3 + i * 3, y + 4, N[0])
        for yy in range(y + 38, y + 44):
            for x in range(cx - 17, cx + 17):
                if hs.checker(x, yy) and yy < y + 42:
                    put(x, yy, N[1])
    for i in range(4):
        head(16 + i * 128, 250, 0), head(58 + i * 128, 254, 1), head(100 + i * 128, 252, 2)
    return cv


def far(title=False):
    cv, put, rect, disc = layer()
    # flat-bottomed clouds
    cl = [(255, 240, 226), (240, 214, 208)]
    for cx, cy, n in ((90, 26, 4), (214, 50, 5), (150, -30, 5), (330, 10, 4), (430, 40, 5), (268, -56, 4), (60, -62, 3), (480, -30, 3)):
        if title and cy > -20:
            continue
        for i in range(n):
            r = 4 + 3 * min(i, n - 1 - i) + (i * 3 + n) % 3
            disc(cx + i * 9 - n * 5, cy, r + 4, r, cl[0], lambda x, y, b=cy: y <= b)
        rect(cx - n * 5 - 7, cy + 1, cx + n * 4 + 1, cy + 2, cl[1])
    # the table mountains
    M = [(222, 142, 116), (198, 112, 104), (166, 90, 100)]
    for x0, x1, top in ((-30, 74, 92), (110, 168, 104), (200, 330, 86), (380, 452, 100)):
        for y in range(top, 150):
            k = min(1.0, (y - top) / 34.0)
            a, b = int(x0 - 16 * k * k), int(x1 + 16 * k * k)
            for x in range(a, b + 1):
                c = M[0] if x < x0 + (x1 - x0) * 0.35 else M[1] if x < x0 + (x1 - x0) * 0.8 else M[2]
                if y in (top + 9, top + 10, top + 22) or ((x * 7 + (y // 8) * 5) % 23 == 0 and y > top + 6):
                    c = M[1] if c == M[0] else M[2]
                put(x, y, c)
    # gum trees: pale trunks, loose crowns
    LF = [(150, 176, 118), (112, 146, 108), (78, 112, 98)]
    TR = [(248, 228, 208), (198, 168, 168)]

    def gum(x, top, s):
        for y in range(top + 10, 152):
            d = int(3 * math.sin((y - top) / 17.0) * s)
            rect(x + d - 2, y, x + d, y, TR[0]), rect(x + d + 1, y, x + d + 2, y, TR[1])
        for i in range(16):
            rect(x + s * i - 1, top + 34 - i, x + s * i + 1, top + 35 - i, TR[1])
        for bx, by, r in ((0, 4, 15), (-17, 11, 11), (17 * s, 16, 12), (6, -7, 11), (-8, -3, 11)):
            disc(x + bx, top + by, r + 4, r * 0.72, LF[2])
        for bx, by, r in ((0, 2, 14), (-17, 9, 10), (17 * s, 14, 11), (6, -9, 10), (-8, -5, 10)):
            disc(x + bx, top + by, r + 3, r * 0.62, LF[1])
        for bx, by, r in ((-4, -1, 8), (-20, 7, 6), (17 * s - 3, 12, 6), (3, -11, 6)):
            disc(x + bx, top + by, r + 3, r * 0.42, LF[0])
    for x, top, s in ((36, 62, 1), (96, 84, -1), (262, 58, -1), (300, 88, 1), (352, 66, 1), (470, 74, -1)):
        gum(x, top, s)
    # the lamps of the fair, from pole to pole
    for x in range(0 if title else W):
        s = x % 128
        y = 24 + int(round(24 * (1 - ((s - 64) / 64.0) ** 2)))
        put(x, y, (92, 66, 92))
        if s % 16 == 8:
            rect(x - 1, y + 1, x, y + 1, (92, 66, 92)), disc(x, y + 4, 3, 3, BULB[1]), rect(x - 1, y + 3, x, y + 4, BULB[0])
    for x in range(0, 0 if title else W, 128):
        rect(x - 1, 14, x + 1, 150, (92, 66, 92)), rect(x - 1, 14, x - 1, 150, (126, 94, 116))
        disc(x, 14, 3, 3, BULB[1]), rect(x - 1, 13, x, 14, BULB[0])
    # the audience, dusky, behind the ropes: it hops as one
    A = [(196, 132, 112), (150, 92, 98)]                            # warm
    B = [(158, 150, 178), (112, 104, 146)]                          # grey
    C = [(246, 224, 210), (206, 176, 184)]                          # pale
    Y, G, Bk = (238, 186, 92), (132, 160, 116), (58, 36, 66)
    y1 = 199

    def eyes(cx, y, d=4):
        rect(cx - d, y, cx - d + 1, y + 1, Bk), rect(cx + d - 1, y, cx + d, y + 1, Bk)

    def trunk(cx, y, w, c):
        rect(cx - w, y, cx + w - 1, y1, c[0]), rect(cx + w // 2, y, cx + w - 1, y1, c[1])

    def koala(cx, y):
        trunk(cx, y + 14, 11, B)
        for s in (-11, 11):
            disc(cx + s, y + 3, 6, 6, B[0]), disc(cx + s, y + 4, 3, 3, C[0])
        disc(cx, y + 9, 11, 9, B[0]), eyes(cx, y + 6, 6), disc(cx, y + 10, 3, 4, Bk)

    def roo(cx, y):
        trunk(cx, y + 14, 9, A)
        for s in (-5, 5):
            rect(cx + s - 2, y - 12, cx + s + 1, y + 4, A[0]), rect(cx + s - 1, y - 10, cx + s, y + 1, C[1])
        disc(cx, y + 8, 9, 8, A[0]), disc(cx, y + 12, 6, 4, C[0]), eyes(cx, y + 6, 5), rect(cx - 2, y + 10, cx + 1, y + 11, Bk)

    def cocky(cx, y):
        trunk(cx, y + 14, 9, C)
        for i in range(4):
            rect(cx - 6 + i * 4, y - 9 + abs(i * 2 - 3) * 2, cx - 4 + i * 4, y + 3, Y)
        disc(cx, y + 9, 9, 9, C[0]), eyes(cx, y + 7, 5), rect(cx - 2, y + 9, cx + 1, y + 13, B[1])

    def lizard(cx, y):
        disc(cx, y + 10, 15, 13, Y), disc(cx, y + 10, 12, 10, A[0]), trunk(cx, y + 18, 6, [G, B[1]])
        disc(cx, y + 9, 8, 8, G), eyes(cx, y + 6, 5), rect(cx - 5, y + 13, cx + 4, y + 13, Bk)

    def emu(cx, y):
        trunk(cx, y + 24, 11, B), rect(cx - 3, y + 2, cx + 2, y + 26, B[0]), disc(cx, y + 2, 6, 6, B[1])
        for d in (-4, 0, 4):
            rect(cx + d - 1, y - 9 + abs(d) // 2, cx + d, y - 2, B[1])
        eyes(cx, y, 4), rect(cx - 2, y + 3, cx + 1, y + 6, Y)

    def wombat(cx, y):
        trunk(cx, y + 14, 13, A)
        for s in (-8, 8):
            disc(cx + s, y + 1, 4, 4, A[1])
        disc(cx, y + 9, 13, 10, A[0]), disc(cx, y + 13, 7, 5, C[1]), eyes(cx, y + 6, 6), rect(cx - 3, y + 9, cx + 2, y + 11, Bk)
    kinds = [roo, koala, cocky, wombat, emu, roo, lizard, koala]
    rows = [142, 147, 144, 149, 138, 145, 143, 148]
    for i in range(16):                                             # twice the same eight
        kinds[i % 8](18 + i * 32, rows[i % 8])
    return cv


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            im.paste(sprite_frame(name, i).image(), (x + i * w, y))
    return im


def build_boxers():
    bw, bh = boxers.W, boxers.H
    im = Image.new("RGB", (len(boxers.RIVAL_FRAMES) * bw, (1 + len(boxers.RIVALS)) * bh), hs.MAGENTA)
    for c, n in enumerate(boxers.HERO_FRAMES):
        im.paste(boxers.hero(n).image(), (c * bw, 0))
    for r, kind in enumerate(boxers.RIVALS):
        for c, n in enumerate(boxers.RIVAL_FRAMES):
            im.paste(boxers.rival(kind, n).image(), (c * bw, (r + 1) * bh))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"boxers.png": build_boxers(), "sprites.png": build_sheet(), RING[0]: ring().image(), FAR[0]: far().image(),
             FAR_TITLE[0]: far(True).image()}
    for f, im in files.items():
        im.save(os.path.join(out, f))
        if preview:
            os.makedirs(os.path.join(out, "preview"), exist_ok=True)
            im.resize((im.width * 4, im.height * 4), Image.NEAREST).save(os.path.join(out, "preview", os.path.basename(f)))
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
