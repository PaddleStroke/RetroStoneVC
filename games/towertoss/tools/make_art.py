#!/usr/bin/env python3
"""Gibbon Gongs: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation. The building itself is not here: src/canvas.c draws it. The sheet layout
(SPRITES) is shared with build_assets.py. Writes, in the art folder (default games/towertoss/art):
  sprites.png        the gibbon's body (its arms are made of beads, src/draw.c), the fruits at every turn, rings, stars, icons
and for each of the six PLACES
  tiles/near_*.png   the bough it hangs from, the ground (or water, or clouds), 512x512: stage x -96, y -84 on
  tiles/land_*.png   the tiles of what stands up from the ground, 48x56 (src/draw.c lays them)
  tiles/far_*.png    what is far away, at dawn, 256x256: stage y -16 on

    python3 games/towertoss/tools/make_art.py [--out DIR]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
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
SHEET_W, SHEET_H = 256, 192
# name, x, y, w, h, frames, palette group (build_assets.py: OBJ_PAL)
SPRITES = [
    ("body", 0, 0, 32, 40, 6, "hero"),              # hanging, blinking, pulling back, cheering 2, sad
    ("arm", 192, 0, 8, 8, 2, "hero"),               # a bead of an arm: its rim, its fur
    ("paw", 208, 0, 8, 8, 2, "hero"),               # a hand: closed, open
    ("coco", 0, 40, 16, 16, 8, "fruit"),            # turning: 22.5 degrees a frame, the other half mirrored
    ("star_fruit", 128, 40, 16, 16, 4, "fruit"),    # 18 degrees a frame (five points)
    ("durian", 192, 40, 16, 16, 3, "fruit"),
    ("wave", 0, 56, 24, 24, 3, "fx"),               # a quarter of a ring (the others mirrored): the gong's sound, the burst
    ("star", 72, 56, 16, 16, 2, "fx"),              # lost, won
    ("mini", 104, 56, 8, 8, 2, "fx"),               # the same on the map
    ("dot", 120, 56, 8, 8, 2, "fx"),
    ("dust", 136, 56, 8, 8, 3, "fx"),
    ("zed", 160, 56, 8, 8, 1, "fx"),
    ("shard", 168, 56, 8, 8, 2, "fx"),
    ("leaf", 184, 56, 8, 8, 3, "fx"),               # thorn, leaf, spark
    ("hand", 208, 56, 16, 16, 2, "fx"),
    ("medallion", 0, 80, 24, 24, 3, "map"),         # a level on the map: closed, open, won
    ("icon", 72, 80, 24, 24, 3, "map"),             # again, the map, on
    ("dpad", 144, 80, 16, 16, 1, "map"),
    ("sun", 160, 80, 32, 32, 1, "map"),
    ("lock", 192, 80, 8, 8, 1, "map"),
    ("far_star", 200, 80, 8, 8, 1, "map"),          # in the night sky: dim, not to be taken for a dot of the aim
]
# of each place: "tiles/near_jungle.png" ...
NEAR, LAND, FAR = ("near", 512, 512), ("land", 48, 56), ("far", 256, 256)

INK = (30, 18, 48)
WHITE = (255, 252, 240)
FUR = [(255, 232, 178), (240, 190, 112), (206, 142, 78), (150, 92, 64)]       # a golden gibbon ...
FACE = [(110, 74, 84), (70, 44, 64)]                                          # ... with a dark face and hands
PINK = (246, 150, 150)
COCO = [(206, 150, 100), (156, 100, 66), (108, 64, 50)]
CARAM = [(232, 255, 150), (164, 220, 64), (92, 156, 60)]                         # lime green: not to be taken for a star of the score
DURIAN = [(250, 226, 130), (204, 166, 70), (134, 104, 52)]
GOLD = [(255, 244, 170), (252, 208, 74), (214, 146, 40), (148, 88, 36)]
SKY = [(222, 244, 255), (150, 206, 240)]
TERRA = [(240, 160, 110), (206, 104, 70)]
BARK = [(170, 118, 84), (126, 80, 64), (84, 52, 54), (52, 32, 44)]
LEAF = [(196, 232, 110), (112, 190, 84), (56, 138, 80), (28, 90, 76)]
EARTH = [(182, 120, 78), (142, 88, 66), (106, 62, 58), (76, 44, 52)]
ROCK = [(150, 152, 178), (116, 116, 148), (80, 78, 112)]
HILL = [(150, 176, 206), (112, 140, 184), (82, 106, 156)]


def disc(cv, cx, cy, r, c):
    for y in range(cv.h):
        for x in range(cv.w):
            if (x + 0.5 - cx) ** 2 + (y + 0.5 - cy) ** 2 <= r * r:
                cv.set(x, y, c)


def body(f):
    """the gibbon's body and head, 32x40; its shoulders at (16, 16)"""
    cv = Canvas(32, 40)
    pose = ("hang", "blink", "pull", "cheer", "cheer2", "sad")[f]
    lift = {"cheer": -1, "cheer2": 1, "sad": 1}.get(pose, 0)
    # legs: long, folded up under it
    if pose in ("cheer", "cheer2"):
        k = 3 if pose == "cheer" else 0
        hs.capsule(cv, 12, 28, 6 - k / 2, 33 - k, 2.6, FUR); hs.capsule(cv, 20, 28, 26 + k / 2, 33 - k, 2.6, FUR)
        feet = ((5 - k / 2, 34 - k), (27 + k / 2, 34 - k))
    elif pose == "pull":
        hs.capsule(cv, 13, 27, 20, 32, 2.6, FUR); hs.capsule(cv, 19, 27, 26, 30, 2.6, FUR)
        feet = ((22, 33), (28, 30))
    else:
        hs.capsule(cv, 12, 28, 10, 34, 2.6, FUR); hs.capsule(cv, 20, 28, 22, 34, 2.6, FUR)
        feet = ((10, 36), (22, 36))
    for x, y in feet:
        disc(cv, x, y, 2.4, FACE[0])
    hs.ellipse(cv, 16, 22 + lift, 7.6, 9.2, FUR)
    hs.ellipse(cv, 16, 24 + lift, 4.4, 6, [WHITE, FUR[0], FUR[0], FUR[1]])
    # the head: a ruff of light fur round a dark face
    hy = 10 + lift + (2 if pose == "sad" else 0)
    hs.ellipse(cv, 16, hy, 9.4, 8.4, FUR)
    hs.ellipse(cv, 16, hy + 1, 7.4, 6.4, [WHITE, WHITE, FUR[0], FUR[0]])
    hs.ellipse(cv, 16, hy + 1.6, 5.9, 5.0, [FACE[0], FACE[0], FACE[1], FACE[1]])
    cv.outline(INK)
    look = 1 if pose in ("pull", "hang", "blink") else 0
    for sx in (-1, 1):
        ex = 16 + sx * 3 + look - (1 if sx > 0 else 0)
        ey = int(hy)
        if pose in ("blink", "cheer", "cheer2"):
            for i in range(3):
                cv.set(ex - 1 + i, ey + (1 if (i == 1) == (pose == "blink") else 0), WHITE)
        elif pose == "sad":
            for i in range(3):
                cv.set(ex - 1 + i, ey + (1 if i == (0 if sx < 0 else 2) else 0), WHITE)
        else:
            for j in range(3):
                for i in range(3):
                    cv.set(ex - 1 + i, ey - 1 + j, WHITE)
            for j in range(2):
                cv.set(ex + 1, ey + j, INK); cv.set(ex, ey + j, INK)
    my = int(hy) + 4
    if pose in ("cheer", "cheer2"):
        for i in range(-2, 2):
            cv.set(16 + i, my, PINK); cv.set(16 + i, my - 1, WHITE)
    elif pose == "sad":
        cv.set(14, my + 1, PINK); cv.set(15, my, PINK); cv.set(16, my, PINK); cv.set(17, my + 1, PINK)
    elif pose == "pull":
        cv.set(16, my, PINK); cv.set(17, my, PINK)
    else:
        cv.set(15, my, PINK); cv.set(16, my, PINK); cv.set(17, my - 1, PINK)
    return cv


def arm(f):
    cv = Canvas(8, 8)
    if f == 0:
        disc(cv, 4, 4, 3.6, INK)
    else:
        for y in range(8):
            for x in range(8):
                d = (x + 0.5 - 4) ** 2 + (y + 0.5 - 4) ** 2
                if d <= 6.6:
                    cv.set(x, y, FUR[0] if x + y < 6 else FUR[1] if x + y < 9 else FUR[2])
    return cv


def paw(f):
    cv = Canvas(8, 8)
    disc(cv, 4, 4, 2.6, FACE[0])
    if f:
        for x, y in ((1, 2), (3, 0), (5, 0), (6, 2)):
            cv.set(x, y, FACE[0]); cv.set(x, y + 1, FACE[0])
    cv.set(3, 3, PINK); cv.set(4, 3, PINK)
    cv.outline(INK)
    return cv


def turned(fn, a, n=16, over=4):
    """a round picture fn(x, y) (from the middle, px) turned by a, taken over 4 x 4 points a pixel, no blending"""
    cv = Canvas(n, n)
    ca, sa = math.cos(a), math.sin(a)
    for y in range(n):
        for x in range(n):
            votes = {}
            for j in range(over):
                for i in range(over):
                    px, py = x + (i + 0.5) / over - n / 2, y + (j + 0.5) / over - n / 2
                    c = fn(px * ca + py * sa, -px * sa + py * ca, px, py)
                    votes[c] = votes.get(c, 0) + 1
            cv.set(x, y, max(votes, key=lambda k: votes[k]))
    return cv


def coco(f):
    def at(u, v, x, y):
        d = math.hypot(u, v)
        if d > 7.6:
            return None
        if d > 6.6:
            return INK
        for ex, ey in ((-2.2, -1.4), (2.2, -1.4), (0, 2)):
            if math.hypot(u - ex, v - ey) < 1.25:
                return INK
        n = -(x + y * 1.2) / 6.6
        return COCO[0] if n > 0.62 else COCO[2] if n < -0.62 or (int(u * 1.3 + v * 3 + 40) % 5 == 0 and d > 4) else COCO[1]
    return turned(at, f * math.pi / 8)


def star_fruit(f):
    def at(u, v, x, y):
        a = math.atan2(v, u) + math.pi / 2
        k = abs(((a / (2 * math.pi / 5) + 0.5) % 1) - 0.5) * 2          # 0 on a point, 1 between two
        r = 7.9 - 3.6 * k
        d = math.hypot(u, v)
        if d > r:
            return None
        if d > r - 1.1:
            return INK
        if d < 1.2:
            return CARAM[2]
        return CARAM[2] if k > 0.8 else CARAM[0] if k < 0.22 or -(x + y) > 5 else CARAM[1]
    return turned(at, f * math.pi / 10)


def durian(f):
    def at(u, v, x, y):
        a = math.atan2(v, u)
        k = abs(((a / (2 * math.pi / 9)) % 1) - 0.5) * 2
        r = 8.0 - 2.0 * k
        d = math.hypot(u, v)
        if d > r:
            return None
        if d > r - 1.1:
            return INK
        g = (int(u * 0.8 + 20) + int(v * 0.8 + 20)) % 3
        n = -(x + y * 1.2) / 7
        return DURIAN[0] if g == 0 and n > -0.5 else DURIAN[2] if g == 1 or n < -0.7 else DURIAN[1]
    return turned(at, f * 2 * math.pi / 27)


def wave(f):
    """the top left quarter of a ring: radius 10, 16, 23"""
    r, w = ((10, 3), (16, 2.6), (23, 2))[f]
    cv = Canvas(24, 24)
    for y in range(24):
        for x in range(24):
            d = math.hypot(24 - x - 0.5, 24 - y - 0.5)
            if abs(d - r + w / 2) <= w / 2:
                cv.set(x, y, GOLD[0] if d > r - w / 2 else GOLD[1])
    return cv


def star(f, n=16):
    cv = Canvas(n, n)
    for y in range(n):
        for x in range(n):
            u, v = x + 0.5 - n / 2, y + 0.5 - n / 2 - n / 32
            a = math.atan2(v, u) + math.pi / 2
            k = abs(((a / (2 * math.pi / 5) + 0.5) % 1) - 0.5) * 2
            r = n / 2 - 0.8
            r = r * 0.5 / (0.5 + 0.55 * k) if k < 1 else 0
            if math.hypot(u, v) <= r * 1.02:
                cv.set(x, y, (GOLD[0] if u + v < -n / 8 else GOLD[1] if u + v < n / 6 else GOLD[2]) if f else (HILL[2] if n == 16 else HILL[1]))
    if n == 16:
        cv.outline(INK)
    return cv


def small(name, f):
    cv = Canvas(8, 8)
    if name == "dot":
        disc(cv, 4, 4, (2.2, 1.5)[f], WHITE); cv.outline(INK)
    elif name == "dust":
        disc(cv, 4, 4, (3.4, 2.6, 1.5)[f], (WHITE, SKY[0], SKY[0])[f])
        if f == 0: disc(cv, 5, 5, 2, SKY[0])
    elif name == "zed":
        for i in range(5):
            cv.set(1 + i, 1, WHITE); cv.set(1 + i, 6, WHITE); cv.set(5 - i, 1 + i, WHITE)
        cv.outline(INK)
    elif name == "shard":
        for x, y in (((1, 2), (2, 2), (3, 2), (4, 2), (2, 3), (3, 3), (4, 3), (5, 3), (3, 4), (4, 4)), ((2, 1), (2, 2), (3, 2), (2, 3), (3, 3), (4, 3), (3, 4), (4, 4), (4, 5)))[f]:
            cv.set(x, y, TERRA[0] if y < 3 else TERRA[1])
        cv.outline(INK)
    elif name == "leaf":
        if f == 0:
            for x, y in ((3, 0), (3, 1), (2, 2), (3, 2), (4, 2), (2, 3), (3, 3), (4, 3), (3, 4)): cv.set(x, y, DURIAN[1])
        elif f == 1:
            for x, y in ((1, 4), (2, 3), (3, 2), (4, 2), (5, 1), (2, 4), (3, 3), (4, 3), (5, 2)): cv.set(x, y, DURIAN[0])
        else:
            for x, y in ((3, 0), (3, 1), (3, 2), (0, 3), (1, 3), (2, 3), (3, 3), (4, 3), (5, 3), (6, 3), (3, 4), (3, 5), (3, 6)): cv.set(x, y, GOLD[0])
    elif name == "far_star":
        cv.set(3, 3, HILL[0]); cv.set(4, 3, HILL[1]); cv.set(3, 4, HILL[1])
    elif name == "lock":
        for y in range(3, 8):
            for x in range(1, 7): cv.set(x, y, GOLD[2] if y < 6 else GOLD[3])
        for x, y in ((2, 2), (2, 1), (3, 0), (4, 0), (5, 1), (5, 2)): cv.set(x, y, GOLD[1])
        cv.set(3, 5, INK); cv.set(4, 5, INK)
    return cv


def hand(f):
    """a pointing hand: over the glass, and pressing"""
    cv = Canvas(16, 16)
    y = f
    cv.rect(6, 1 + y, 8, 9 + y, WHITE), cv.rect(9, 6 + y, 13, 12, WHITE), cv.rect(4, 8 + y, 12, 13, WHITE)
    cv.rect(2, 7 + y, 4, 10 + y, WHITE), cv.rect(5, 14, 11, 14, SKY[0]), cv.rect(12, 8 + y, 13, 12, SKY[0])
    for x in (9, 11):
        cv.rect(x, 7 + y, x, 9 + y, SKY[1])
    if f:
        cv.set(3, 1, GOLD[0]), cv.set(11, 1, GOLD[0]), cv.set(2, 3, GOLD[0]), cv.set(12, 3, GOLD[0])
    cv.outline(INK)
    return cv


def medallion(f):
    """a level on the map: a gong, locked, asleep or awake"""
    cv = Canvas(24, 24)
    disc(cv, 12, 12, 10.5, (HILL[1], BARK[1], GOLD[2])[f])
    disc(cv, 12, 12, 8.6, (HILL[2], COCO[0], GOLD[1])[f])
    for y in range(24):
        for x in range(24):
            if f and (x - 11.5) ** 2 + (y - 11.5) ** 2 < 74 and x + y < 14:
                cv.set(x, y, (None, TERRA[0], GOLD[0])[f])
    for sx in (-1, 1):
        m = lambda d: 12 + d if sx > 0 else 11 - d
        if f == 1:                                  # eyes shut
            for d, y in ((2, 11), (3, 12), (4, 12), (5, 11)): cv.set(m(d), y, INK)
        elif f == 2:
            for y in (9, 10, 11): cv.set(m(3), y, INK), cv.set(m(4), y, INK)
            cv.set(m(4), 9, WHITE)
            for d, y in ((0, 16), (1, 16), (2, 16), (3, 15), (4, 14)): cv.set(m(d), y, INK)
    if f == 1:
        cv.set(11, 16, INK); cv.set(12, 16, INK)
    cv.outline(INK)
    return cv


def icon(f):
    cv = Canvas(24, 24)
    hs.ellipse(cv, 12, 12, 10.6, 10.6, (([(150, 206, 240)] + HILL), ([(150, 206, 240)] + HILL), GOLD)[f])
    if f == 0:                                      # again: a turning arrow
        for y in range(24):
            for x in range(24):
                u, v = x + 0.5 - 12, y + 0.5 - 12
                if 3.6 <= math.hypot(u, v) <= 6.2 and not (u > 0 and -3.5 < v < 1.5):
                    cv.set(x, y, WHITE)
        for i in range(5):
            for j in range(5 - i): cv.set(14 + i + j // 2 * 0 + (j if j < 5 - i else 0) - 0, 6 + i, WHITE)
    elif f == 1:                                    # the map: four squares
        for x, y in ((7, 7), (13, 7), (7, 13), (13, 13)): cv.rect(x, y, x + 3, y + 3, WHITE)
    else:                                           # on
        for i in range(11):
            k = 5 - abs(i - 5)
            cv.rect(9, 7 + i, 9 + int(k * 1.6), 7 + i, WHITE)
    cv.outline(INK)
    return cv


def dpad():
    cv = Canvas(16, 16)
    cv.rect(5, 1, 10, 14, HILL[0]); cv.rect(1, 5, 14, 10, HILL[0]); cv.rect(6, 6, 9, 9, HILL[2])
    for k in range(3):
        cv.rect(7 - k, 2 + k, 8 + k, 2 + k, WHITE); cv.rect(7 - k, 13 - k, 8 + k, 13 - k, WHITE)
    cv.outline(INK)
    return cv


def sun():
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            u, v = x + 0.5 - 16, y + 0.5 - 16
            d, a = math.hypot(u, v), math.atan2(v, u)
            if d <= 10.5:
                cv.set(x, y, GOLD[0] if d < 9 else GOLD[1])
            elif d <= 15.5 and (a * 12 / (2 * math.pi)) % 1 < 0.42 and d > 12:
                cv.set(x, y, GOLD[1])
    for sx in (-1, 1):
        for j in range(3): cv.set(16 + sx * 4 - (1 if sx > 0 else 0), 13 + j, INK)
    for x, y in ((12, 18), (13, 19), (14, 20), (15, 20), (16, 20), (17, 20), (18, 19), (19, 18)): cv.set(x, y, INK)
    return cv


# ---- the scene -------------------------------------------------------------------------------------------------------------
def leaf_clump(cv, cx, cy, rx, ry, seed, LEAF=LEAF):
    """a cushion of foliage: round tufts, light on the top left"""
    rng = random.Random(seed)
    tufts = []
    for _ in range(int(rx * ry / 14)):
        a, r = rng.random() * 6.283, math.sqrt(rng.random())
        tufts.append((cx + math.cos(a) * rx * r, cy + math.sin(a) * ry * r))
    tufts.sort(key=lambda t: t[1] + t[0] * 0.3, reverse=False)
    for x, y in tufts:
        k = ((x - cx) / rx + (y - cy) / ry * 1.6)
        c = LEAF[0] if k < -1.1 else LEAF[1] if k < 0.05 else LEAF[2] if k < 1.0 else LEAF[3]
        for j in range(-4, 5):
            for i in range(-6, 7):
                if (i / 6.0) ** 2 + (j / 4.0) ** 2 <= 1:
                    cv.set(int(x) + i, int(y) + j, c if j < 2 else LEAF[min(3, LEAF.index(c) + 1)])


# ---- the six places: the same tree, but its leaves, the ground, what stands on it and the hills are the place's own --------------
SNOW = [(255, 255, 255), (226, 238, 252), (176, 200, 232), (124, 148, 196)]
PLACES = [
    dict(name="jungle", leaf=LEAF, top=LEAF, earth=EARTH, rock=ROCK, base="ground", land="brick", far="hills", hill=HILL),
    dict(name="harbour", leaf=[(226, 236, 120), (150, 196, 84), (76, 142, 92), (36, 92, 88)], top=[(236, 196, 130), (190, 140, 88), (140, 94, 70), (78, 50, 56)],
         earth=[(190, 236, 236), (84, 176, 204), (48, 122, 172), (34, 86, 138)], rock=[(176, 176, 176), (134, 132, 144), (92, 90, 112)],
         base="water", land="quay", far="sea", hill=[(150, 196, 216), (104, 158, 196), (64, 116, 168)]),
    dict(name="snow", leaf=SNOW, top=SNOW, earth=[(236, 244, 255), (200, 216, 242), (164, 184, 224), (128, 148, 198)],
         rock=[(158, 180, 214), (116, 138, 184), (80, 98, 150)], base="ground", land="brick", far="peaks", hill=[(214, 228, 246), (140, 164, 206), (92, 116, 170)]),
    dict(name="canyon", leaf=[(222, 206, 110), (170, 160, 76), (118, 118, 66), (74, 76, 60)], top=[(255, 216, 150), (240, 178, 108), (204, 130, 80), (140, 74, 62)],
         earth=[(250, 190, 126), (222, 144, 92), (186, 106, 76), (142, 76, 66)], rock=[(232, 142, 98), (196, 100, 76), (146, 68, 66)],
         base="ground", land="strata", far="mesas", hill=[(240, 176, 140), (206, 130, 116), (160, 92, 100)]),
    dict(name="autumn", leaf=[(255, 206, 96), (240, 140, 62), (196, 78, 58), (120, 44, 58)], top=[(236, 206, 104), (196, 156, 72), (146, 110, 66), (90, 66, 60)],
         earth=[(170, 130, 104), (128, 94, 88), (94, 68, 74), (66, 48, 62)], rock=[(182, 170, 172), (138, 126, 140), (96, 86, 108)],
         base="ground", land="boulders", far="pillars", hill=[(190, 186, 200), (146, 142, 172), (104, 100, 138)]),
    dict(name="sky", leaf=[(255, 236, 240), (252, 188, 206), (226, 128, 164), (150, 76, 126)], top=[(255, 255, 255), (244, 226, 190), (212, 178, 128), (150, 116, 110)],
         earth=[(255, 255, 255), (232, 238, 255), (196, 208, 244), (160, 172, 222)], rock=[(230, 226, 240), (190, 184, 212), (142, 134, 176)],
         base="cloud", land="marble", far="palace", hill=[(226, 226, 250), (178, 184, 228), (134, 142, 200)]),
]
LAND_W, LAND_H = 48, 56                             # one tile a cell: left, 4 middles, right; top, second, 4 rows, foot


def ground_tiles(P):
    """the ground's first 48 lines and what goes on below, 64 px each, one after the other for ever"""
    TOP, EA, rng = P["top"], P["earth"], random.Random(4)
    tile, deep = Canvas(64, 64), Canvas(64, 64)
    if P["base"] == "ground":
        for y in range(64):
            for x in range(64):
                edge = 7 + int(2 * math.sin(x * math.pi / 16) + (1 if (x * 7) % 5 < 2 else 0))
                if y < edge:
                    c = TOP[0] if y < 2 else TOP[1] if y < edge - 3 else TOP[2]
                elif y < edge + 2:
                    c = TOP[3]
                else:
                    c = EA[1] if y < 38 + 2 * math.sin(x * math.pi / 8) else EA[2]
                tile.set(x, y, c)
        for _ in range(9):
            x, y = rng.randrange(4, 58), rng.randrange(17, 34)
            for i in range(4):
                tile.set(x + i, y, EA[0]); tile.set(x + i, y + 1, EA[2])
        blobs = ((12, 12, 5), (44, 26, 7), (22, 46, 4), (56, 54, 5))
    elif P["base"] == "water":
        for y in range(64):
            for x in range(64):
                w = 2 * math.sin(x * math.pi / 16)
                c = EA[0] if y < 2 + w * 0.6 else EA[1] if y < 15 + w else EA[2] if y < 36 + w * 2 else EA[3]
                if y > 6 and int(y + 1.5 * math.sin((x + y * 5) * math.pi / 16)) % 9 == 0 and (x + y * 7) % 32 < 13:
                    c = EA[max(0, EA.index(c) - 1)]
                tile.set(x, y, c)
        blobs = ()
    else:                                           # clouds: heaps of white, bluer below
        for y in range(64):
            for x in range(64):
                tile.set(x, y, EA[1] if y < 24 else EA[2] if y < 40 else EA[3])
        for cy, r0, k in ((6, 9, 0), (22, 10, 1), (37, 9, 2)):
            for i in range(4):
                cx, r = i * 16 + (k * 7) % 16, r0 + (i * 5 + k) % 4 - 1
                for y in range(64):
                    for x in range(64):
                        u = (x - cx + 32) % 64 - 32
                        if u * u + (y - cy) ** 2 <= r * r and y >= max(0, cy - r + 1):
                            tile.set(x, y, EA[k] if u + (y - cy) * 1.4 < r * 0.5 else EA[k + 1])
        for y in range(3):
            for x in range(64):
                if tile.get(x, y) == EA[1] and y < 2: tile.set(x, y, EA[0])
        blobs = ()
    for y in range(64):
        for x in range(64):
            deep.set(x, y, EA[2] if P["base"] == "ground" else EA[3])
    for x, y, r in blobs:
        for j in range(-r, r + 1):
            for i in range(-r, r + 1):
                if (i / r) ** 2 + (j / (r * 0.7)) ** 2 <= 1:
                    deep.set((x + i) % 64, (y + j) % 64, EA[1] if i + j * 2 < -r * 0.6 else EA[3])
    return tile, deep


def near(P):
    """the bough at the top left; the ground (row 288 = stage 204) and what is under it"""
    cv = Canvas(512, 512)
    ox, oy, leaf = 96, 84, P["leaf"]                # stage (0, 0)
    tile, deep = ground_tiles(P)
    for y in range(oy + 204, 512):
        for x in range(512):
            k = y - oy - 204
            cv.set(x, y, (tile if k < 48 else deep).get(x % 64, k if k < 48 else (k - 48) % 64))
    # the trunk far left, the bough to stage x 124, at y 44
    for x in range(0, ox + 126):
        sx = x - ox
        mid = 42 + 3 * math.sin(sx / 26.0) + max(0, (-10 - sx)) * 0.10
        half = 6.5 - max(0, sx - 20) * 0.045
        for y in range(int(mid - half) - 2, int(mid + half) + 3):
            d = (y + 0.5 - mid) / half
            if abs(d) <= 1:
                cv.set(x, y + oy, BARK[0] if d < -0.5 else BARK[1] if d < 0.3 else BARK[2])
            elif abs(d) <= 1 + 1.2 / half:
                cv.set(x, y + oy, BARK[3])
    for x in range(0, 43):                          # (at 427 columns the screen begins at 43: nothing of it shows there)
        for y in range(0, oy + 204 + (12 if P["base"] != "ground" else 0)):
            r = 40 + 2 * math.sin(y / 19.0) + (max(0, y - oy - 170) ** 1.4) * 0.12
            r = min(r, 43)
            if x < r:
                cv.set(x, y, BARK[3] if x > r - 1.5 else BARK[2] if x > r - 14 else BARK[0] if (x + int(3 * math.sin(y / 9.0))) % 13 < 2 else BARK[1])
    for cx, cy, rx, ry, sd in ((-70, 6, 60, 30, 1), (-14, 14, 46, 22, 2), (30, 24, 36, 14, 3), (100, 30, 26, 9, 5)):
        leaf_clump(cv, ox + cx, oy + cy, rx, ry, sd, leaf)
    return cv


def land(P):
    """what stands up from the ground, and floats: its edges and a filling of 32 x 32 px"""
    cv = Canvas(LAND_W, LAND_H)
    TOP, RO, kind = P["top"], P["rock"], P["land"]
    for y in range(LAND_H):
        for x in range(LAND_W):
            u = x - 8                               # the middles from 0 to 31
            left, right, foot = x, LAND_W - 1 - x, LAND_H - 1 - y
            if kind == "strata":                    # layers of red stone
                k = (y + int(1.5 * math.sin(u * math.pi / 16))) % 16
                c = RO[0] if k in (0, 1) else RO[2] if k in (7, 13) else RO[1]
            elif kind == "boulders":                # rough stones of two sizes
                bw, row = 16, y // 8
                k = (u + (row % 2) * 8) % bw
                c = RO[2] if y % 8 == 7 or k == 0 or (k in (1, 15) and y % 8 in (0, 6)) else RO[0] if y % 8 == 0 or k == 1 else RO[1]
            elif kind == "marble":                  # slabs, and thin veins of gold
                c = RO[2] if y % 16 == 15 or (u + (y // 16 % 2) * 16) % 32 == 0 else RO[0] if y % 16 == 0 or (u * 3 + y * 2) % 37 < 3 else RO[1]
            else:                                   # brick (the temple's, the snow's), quay stones
                h, w = (8, 16) if kind == "brick" else (16, 16)
                k = (u + (y // h % 2) * (w // 2)) % w
                c = RO[2] if y % h == h - 1 or k == 0 else RO[0] if y % h == 0 or k == 1 else RO[1]
            deep = 5 + (1 if u % 8 < 3 else 0) if kind != "quay" and kind != "marble" else 6
            if kind == "quay" and y < 6:            # planks on it
                c = TOP[0] if y < 1 else TOP[3] if y == 5 or u % 16 == 0 else TOP[1] if y < 4 else TOP[2]
            elif kind == "marble" and y < 6:
                c = TOP[0] if y < 2 else TOP[1] if y < 4 else TOP[2]
            elif y < deep:
                c = TOP[0] if y < 1 else TOP[1] if y < deep - 2 else TOP[2]
            if y == deep: c = TOP[3]
            elif min(left, right) < 1 or foot < 1: c = BARK[3]
            elif left == 1 and y > deep: c = RO[0]
            elif foot == 1 or (right == 1 and y > deep): c = RO[2]
            cv.set(x, y, c)
    for x, y in ((0, 0), (LAND_W - 1, 0), (0, LAND_H - 1), (LAND_W - 1, LAND_H - 1), (1, 0), (LAND_W - 2, 0), (0, 1), (LAND_W - 1, 1)):
        cv.set(x, y, None)
    return cv


def far(P):
    """what is far away: 256 px, one after the other for ever; stage y -16 on. Three shades, the front one at the bottom"""
    cv = Canvas(256, 256)
    A, B, C = P["hill"]
    pi2 = 2 * math.pi / 256

    def put(x, y, c): cv.set(x % 256, y, c)

    def box(x0, y0, x1, y1, c):
        for y in range(int(y0), int(y1) + 1):
            for x in range(int(x0), int(x1) + 1): put(x, y, c)

    def ridge(fn, c, edge):
        for x in range(256):
            h = fn(x)
            for y in range(max(0, int(h)), 256): cv.set(x, y, c if y > h + 1 else edge)

    def pagoda(bx, base, B=B):
        for k, w in enumerate((13, 10, 7)):
            y = base - k * 12
            for i in range(-w, w + 1):
                for j in range(3):
                    if abs(i) <= w + 2 * j - 2: put(bx + i, y - 9 + j, C)
            box(bx - w + 4, y - 7, bx + w - 4, y + 12, B); box(bx - 1, y - 4, bx + 1, y, C)
        box(bx, base - 40, bx, base - 33, C)

    kind = P["far"]
    if kind == "hills":
        ridge(lambda x: 150 + 12 * math.sin(x * pi2) + 7 * math.sin(2 * x * pi2 + 1), B, A)
        ridge(lambda x: 178 + 9 * math.sin(x * pi2 + 2.4) + 5 * math.sin(3 * x * pi2), C, B)
        pagoda(72, 142)
    elif kind == "sea":                             # islands, a lighthouse, sails
        for x in range(256):
            h = min(168, 168 - 20 * max(0, 1 - ((x - 60) / 46.0) ** 2) ** 0.5 if abs(x - 60) < 46 else 168, 168 - 13 * max(0, 1 - ((x - 172) / 60.0) ** 2) ** 0.5 if abs(x - 172) < 60 else 168)
            for y in range(int(h), 170): cv.set(x, y, B if y > h + 1 else A)
        for y in range(28):                         # the lighthouse on the island
            box(67 - 2 - y // 9, 122 + y, 67 + 2 + y // 9, 122 + y, C if y // 7 % 2 else A)
        box(64, 118, 70, 121, C); box(65, 114, 69, 117, A); box(66, 112, 68, 113, C)
        ridge(lambda x: 168, B, A)
        for sx, sy, n in ((120, 170, 16), (214, 172, 22)):
            for i in range(n):
                box(sx + 1, sy - n + i - 3, sx + 1 + i * 2 // 3, sy - n + i - 3, A); box(sx - i // 2, sy - n + i - 3, sx - 1, sy - n + i - 3, A)
            for i in range(4): box(sx - n // 2 + i, sy + i - 2, sx + n * 2 // 3 - i, sy + i - 2, C)
        for y in range(172, 186, 4):
            for x in range(0, 256, 32): box(x + y % 7 * 4, y, x + y % 7 * 4 + 11, y, A)
        ridge(lambda x: 188 + 2 * math.sin(x * pi2 * 8), C, B)
    elif kind == "peaks":                           # mountains with snow on them, a wood, a pagoda
        def peak(x):
            return min(96 + abs((x - px + 128) % 256 - 128) * k + 40 * (1 - z) + 2 * math.sin(x * 0.9) for px, k, z in ((50, 1.1, 1), (132, 1.25, 0.55), (206, 1.05, 0.85)))
        for x in range(256):
            h = peak(x)
            snow = h + 20 + 5 * math.sin(x * pi2 * 24) - (h - 96) * 0.25
            for y in range(int(h), 256): cv.set(x, y, A if y < snow else B)
        ridge(lambda x: 160 + ((x - 92) / 9.0) ** 2, C, A)
        pagoda(92, 154, A)
        ridge(lambda x: 186 + 4 * math.sin(x * pi2 * 2), C, C)
        for i in range(16):
            tx, th = i * 16 + (i * 7) % 6, 16 + (i * 5) % 9
            for y in range(th): box(tx - y % 6 // 2 - y // 5, 190 - th + y, tx + y % 6 // 2 + y // 5, 190 - th + y, A if y % 6 < 2 and y < th - 4 else C)
    elif kind == "mesas":                           # table mountains, a mill
        def table(tops, x):
            h = 200
            for x0, x1, t in tops:
                d = max(x0 - x, x - x1, 0)
                h = min(h, t + (d // 3) * 7 + (4 if d % 3 else 0) if d < 24 else 200)
            return h
        for tops, c, e in ((((14, 70, 116), (126, 156, 132), (196, 236, 124)), B, A), (((-6, 18, 172), (84, 118, 160), (170, 188, 176), (250, 274, 172)), C, B)):
            for x in range(256):
                h = min(table(tops, x), 186 if c == C else 178)
                for y in range(int(h), 256): cv.set(x, y, e if y < h + 2 or (y - 100) % 18 == 0 and y < 172 else c)
        for y in range(26): box(101 - 3 - y // 8, 134 + y, 101 + 3 + y // 8, 134 + y, C)
        for a in range(4):
            t = a * math.pi / 2 + 0.5
            for r in range(3, 24):
                for w in range(0, 5 if r > 7 else 1): put(101 + round(math.cos(t) * r - math.sin(t) * w), 134 + round(math.sin(t) * r + math.cos(t) * w), A if w in (0, 4) or r % 5 == 0 else B)
    elif kind == "pillars":                         # rocks like pillars out of the mist
        for px, w, t, c, e in ((30, 15, 92, B, A), (64, 11, 122, B, A), (150, 18, 100, B, A), (186, 12, 134, B, A), (232, 14, 112, B, A), (96, 14, 142, C, B), (212, 16, 150, C, B)):
            for y in range(t, 256):
                r = w * min(1, ((y - t + 1) / 14.0) ** 0.5) + 1.5 * math.sin(y / 7.0 + px)
                for x in range(int(px - r), int(px + r) + 1):
                    put(x, y, e if x < px - r + 3 or y < t + 4 else c)
        for y, d in ((158, 5), (166, 3), (174, 1)):
            for x in range(256):
                if (x * 3 + y * 11) % (d * 9 + 7) > d * 3: put(x, y, A); put(x, y + 1, A)
        ridge(lambda x: 184 + 5 * math.sin(x * pi2 * 2 + 1), C, B)
        for i in range(10):
            tx, r = i * 26 + i * 7 % 9, 8 + i * 5 % 5
            for y in range(-r, r + 1):
                for x in range(-r - 2, r + 3):
                    if (x / (r + 2.0)) ** 2 + (y / (r * 1.0)) ** 2 <= 1: put(tx + x, 186 + y, B if x + y * 2 < -r else C)
    else:                                           # a palace on a cloud, clouds to the horizon
        for cx, w, h in ((128, 9, 62), (104, 7, 42), (152, 7, 42), (84, 6, 26), (172, 6, 26)):
            box(cx - w, 160 - h, cx + w, 170, B); box(cx - w, 160 - h, cx - w + 1, 170, A)
            for y in range(w + 3):                  # an onion dome
                r = w * (1 - (y / (w + 3.0)) ** 2) ** 0.5 * (1.12 if 1 < y < 5 else 1)
                box(cx - r, 160 - h - y, cx + r, 160 - h - y, C if y < w else C)
            box(cx, 160 - h - w - 8, cx, 160 - h - w - 3, C); box(cx - 1, 160 - h + 6, cx + 1, 160 - h + 11, C)
        for row, (cy, c, e) in enumerate(((168, B, A), (188, C, B))):
            for y in range(cy, 256): box(0, y, 255, y, c)
            for i in range(8):
                cx, r = i * 32 + row * 13, 13 + (i * 5 + row * 3) % 7
                for y in range(-r, 1):
                    for x in range(-r, r + 1):
                        if x * x + y * y <= r * r: put(cx + x, cy + 4 + y, e if x * x + y * y > (r - 2) ** 2 or x + y * 1.5 < -r else c)
    return cv


def sprite(name, f):
    fn = {"body": lambda: body(f), "arm": lambda: arm(f), "paw": lambda: paw(f), "coco": lambda: coco(f), "star_fruit": lambda: star_fruit(f),
          "durian": lambda: durian(f), "wave": lambda: wave(f), "star": lambda: star(f), "mini": lambda: star(f, 8), "hand": lambda: hand(f),
          "medallion": lambda: medallion(f), "icon": lambda: icon(f), "dpad": dpad, "sun": sun}.get(name, lambda: small(name, f))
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
    for P in PLACES:
        for (kind, w, h), fn in ((NEAR, near), (LAND, land), (FAR, far)):
            im = fn(P).image()
            assert im.size == (w, h), kind
            im.save(os.path.join(out, "tiles", "%s_%s.png" % (kind, P["name"])))
    print("wrote sprites.png and tiles/ in %s" % out)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(GAME, "art"))
    write_all(ap.parse_args().out)
