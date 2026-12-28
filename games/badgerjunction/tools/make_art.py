#!/usr/bin/env python3
"""Badger Junction: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and tile is drawn here with games/common/tools/house_style.py.
The layouts (SPRITES, PARTS) are shared with build_assets.py.

Writes, in the art folder (default games/badgerjunction/art):
  sprites.png        the badger, the trains' cars at four angles, the four signs, the levers, the honey, the smoke
  tiles/yard.png     the ground: grass, a piece of track, a crossing straight and crossed, a tunnel, a shed, the hill, trees

Everything of the yard is drawn as on a wide screen, the trains to the right. On a phone held upright the game turns it: rows
become columns (src/yard.c, src/draw.c), and the light still comes from the top left.

    python3 games/badgerjunction/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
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
SHEET_W, SHEET_H = 256, 320
ANGLES = [0, 15, 30, 45]
CARS = ["loco", "coach", "diesel", "wagon", "railcar"]
SIGNS = ["sun", "leaf", "fish", "moon"]
# name, x, y, w, h, frames, palette group (build_assets.py OBJ_PAL); the groups "car" and "turn" are turned with the yard
SPRITES = [("c_" + n, 0, 32 * i, 32, 32, 4, "car") for i, n in enumerate(CARS)] + [
    ("b_stand", 160, 0, 24, 32, 2, "hero"),     # the badger, to the right: stands, blinks; pulls a lever; runs; cheers; oh no
    ("b_pull", 208, 0, 24, 32, 2, "hero"),
    ("b_run", 160, 32, 24, 32, 2, "hero"),
    ("b_cheer", 208, 32, 24, 32, 2, "hero"),
    ("b_sad", 160, 64, 24, 32, 1, "hero"),
    ("sign", 160, 96, 16, 16, 4, "sign"),       # on a car's roof
    ("big", 160, 112, 24, 24, 4, "sign"),       # at the tunnel, at the shed
    ("lever", 0, 160, 24, 24, 2, "turn"),       # straight on; crossed
    ("dot", 48, 160, 8, 8, 2, "dot"),           # the way a train will take
    ("shut", 72, 160, 24, 24, 1, "props"),      # locked: a train is on it
    ("mini", 96, 160, 32, 8, 4, "props"),       # what comes: a train, a freight train, a railcar, a long one
    ("honey", 96, 168, 16, 16, 1, "props"),
    ("hand", 112, 168, 16, 16, 1, "props"),
    ("plus", 128, 168, 8, 8, 1, "props"),
    ("cross", 0, 184, 24, 24, 1, "props"),
    ("corner", 24, 184, 16, 16, 1, "props"),    # a quarter of the D-pad's cursor
    ("puff", 40, 184, 8, 8, 3, "props"),
    ("bit", 64, 184, 8, 8, 3, "props"),
    ("ring", 88, 184, 8, 8, 1, "props"),        # the way ends well; it ends in the wrong shed
    ("no", 104, 184, 16, 16, 1, "props"),
    ("bang", 136, 168, 32, 32, 2, "props"),
    ("lamp", 200, 168, 16, 16, 1, "props"),     # a headlight in the tunnel's mouth
    ("arrow", 216, 168, 16, 16, 1, "props"),
]
# the yard: name, x, w, h (one row in yard.png), palette group
PARTS = [("grass", 0, 64, 8, "ground"), ("track", 64, 8, 32, "ground"), ("cross0", 72, 64, 80, "ground"), ("cross1", 136, 64, 80, "ground"),
         ("tunnel", 200, 40, 48, "hill"), ("shed", 240, 40, 48, "shed"), ("hill", 280, 16, 16, "hill"), ("tree", 296, 16, 24, "hill"), ("bush", 312, 16, 16, "hill")]
YARD_W, YARD_H = 328, 80

# ---- colours ------------------------------------------------------------------------------------------------------------------
OUT = (30, 18, 44)
WHITE = (255, 252, 240)
CREAM, CREAM2 = (255, 246, 220), (226, 204, 168)
# the four sheds' colours, light to dark, and the sign's ink
PAINT = [
    [(255, 232, 130), (252, 188, 56), (218, 128, 36), (146, 74, 28), (196, 84, 12)],
    [(178, 238, 128), (92, 196, 88), (44, 142, 78), (24, 92, 62), (20, 112, 52)],
    [(160, 220, 255), (74, 158, 244), (44, 102, 202), (30, 60, 140), (24, 72, 184)],
    [(246, 190, 255), (200, 116, 236), (142, 66, 190), (86, 38, 130), (104, 34, 156)]]
METAL = [(226, 230, 240), (150, 156, 180), (92, 94, 124), (54, 52, 80)]
GLASS = [(206, 244, 255), (92, 168, 214)]
LAMP = (255, 244, 150)
P = dict(o=OUT, w=WHITE, y=(255, 232, 122), g=(246, 184, 52), b=(176, 110, 52), t=(116, 68, 52), r=(240, 70, 78), d=(162, 32, 70),
         l=(158, 222, 92), e=(58, 148, 76), c=(150, 224, 250), n=(66, 134, 220), s=(206, 208, 224), k=(120, 122, 150), p=(246, 144, 200))
FUR = dict(o=OUT, w=(255, 252, 244), s=(208, 208, 222), k=(62, 54, 80), h=(150, 150, 172), m=(108, 106, 132), d=(74, 70, 98), p=(246, 160, 160),
           r=(255, 96, 88), q=(214, 40, 66), u=(148, 24, 62), g=(255, 220, 104), a=(214, 140, 44), n=(74, 150, 236), v=(40, 88, 180))
GR = dict(g0=(158, 200, 104), g1=(134, 182, 90), g2=(114, 162, 80), f0=(255, 250, 224), f1=(250, 206, 92),
          b0=(240, 222, 178), b1=(218, 194, 146), t0=(150, 104, 66), t1=(112, 74, 56), r0=(255, 255, 255), r1=(96, 104, 134),
          k0=(98, 112, 82), k1=(82, 94, 74), kt=(68, 72, 64), kr=(48, 52, 58))
HL = dict(h0=(132, 170, 96), h1=(98, 142, 84), h2=(72, 114, 78), h3=(48, 82, 68), o=(26, 30, 44), s0=(222, 210, 190), s1=(172, 156, 146), s2=(120, 104, 108),
          t0=(120, 190, 92), t1=(76, 150, 78), t2=(44, 106, 70), w0=(136, 92, 60), w1=(96, 60, 52))


def flat(cv, cx, cy, rx, ry, c):
    hs.ellipse(cv, cx, cy, rx, ry, None, flat=c)


def line(cv, ax, ay, bx, by, r, c):
    hs.capsule(cv, ax, ay, bx, by, r, None, flat=c)


# ---- the trains, from above ------------------------------------------------------------------------------------------------------
def box(x, y, x0, x1, half, r):
    """in a rounded box from x0 to x1, half wide?  how far inside (< 0: outside)"""
    cx, hx = (x0 + x1) / 2.0, (x1 - x0) / 2.0
    dx, dy = abs(x - cx) - (hx - r), abs(y) - (half - r)
    return r - (math.hypot(max(dx, 0), max(dy, 0)) + min(max(dx, dy), 0))


def car_pixel(kind, x, y):
    """the colour at x (to the front), y (to its right) of a car's middle; None: nothing. The paint is that of the sun's shed"""
    H, L, M, D = PAINT[0][:4]
    a = abs(y)
    if kind == "loco":
        cab = box(x, y, -12, -5, 9, 2)
        body = box(x, y, -8, 11.5, 7, 4)
        plow = box(x, y, 9, 12.5, 8, 1.5)
        if cab > 0:
            return D if cab < 1.4 else M if a > 6 else L
        if body > 0:
            if x > 8.5 and a < 2:
                return LAMP
            return METAL[3] if body < 1.2 else METAL[2] if a > 4 else METAL[1]
        if plow > 0:
            return M
        return M if 7 <= a < 9 and -5 < x < 9 else None
    if kind == "coach":
        d = box(x, y, -12, 12, 9, 3)
        if d <= 0:
            return None
        if d < 2.2:
            return GLASS[0] if abs(x) < 10 and int(x + 40) % 5 < 3 and a > 6 else D
        return H if a < 2 else L if a < 5 else M
    if kind == "diesel":
        d = box(x, y, -12, 12, 9, 1.5)
        if d <= 0:
            return None
        if x > 8:
            return LAMP if 5 < a < 8 and x > 10 else (WHITE if int(y + 40) % 6 < 3 else D)
        if 5 < x <= 8:
            return GLASS[1] if a < 7 else D
        return D if d < 1.4 else METAL[2] if x < -8 and int(y + 40) % 3 == 0 else M if a > 5 else L
    if kind == "wagon":
        d = box(x, y, -12, 12, 9, 0.6)
        if d <= 0:
            return None
        if d < 2:
            return D
        if d < 3.2:
            return M
        return METAL[3] if (int(x + 40) // 3 + int(y + 40) // 3) % 2 else METAL[2]
    d = box(x, y, -12, 5, 9, 2.5)                                       # the railcar: a long nose, stripes
    nose = 1 - ((x - 1) / 12.0) ** 2 - (y / 9.0) ** 2 if x > 1 else -1
    if d <= 0 and nose <= 0:
        return None
    if x > 4:
        return LAMP if x > 9 else GLASS[1] if 4.5 < x < 8.6 and nose > 0.12 else WHITE
    return D if a > 7.6 else WHITE if 5.4 < a <= 7.6 else L


def car(kind, f):
    cv = Canvas(32, 32)
    t = math.radians(ANGLES[f])
    ca, sa = math.cos(t), math.sin(t)
    for py in range(32):
        for px in range(32):
            sx, sy = px + 0.5 - 16, py + 0.5 - 16
            c = car_pixel(kind, sx * ca + sy * sa, -sx * sa + sy * ca)
            if c is not None:
                cv.set(px, py, c)
    cv.outline(OUT)
    return cv


# ---- the four signs: each its own shape, dark on cream, so that they differ without their colours ------------------------------------------
def shape(name, x, y, small=0):
    """is the point (-1 .. 1 across the shape) ink?  2: a light spot in it"""
    r, a = math.hypot(x, y), math.atan2(y, x)
    if name == "sun":
        if small and r < 1.1:
            return int(r < 0.5 or (r > 0.72 and (abs(x) < 0.2 or abs(y) < 0.2 or abs(abs(x) - abs(y)) < 0.2)))
        if r < 0.46:
            return 1
        k = (a / (2 * math.pi) * 8 + 8.5) % 1 - 0.5
        return int(0.60 < r < 1.02 and abs(k) * r < 0.155)
    if name == "leaf":
        u, v = (x - y) / math.sqrt(2), (x + y) / math.sqrt(2)           # u along it: from the lower left to the upper right
        if abs(v) < 0.09 and -1.12 < u < 0.52:
            return 1 if u < -0.72 else 2
        return int(-0.80 < u < 1.02 and abs(v) < 0.62 * math.cos((u - 0.05) * 1.62) ** 0.8) if abs((u - 0.05) * 1.62) < math.pi / 2 else 0
    if name == "fish":
        if math.hypot(x - 0.56, y + 0.14) < 0.13:
            return 2
        if ((x - 0.24) / 0.74) ** 2 + (y / 0.52) ** 2 < 1:
            return 1
        return int(-1.02 < x < -0.30 and abs(y) < (-0.24 - x) * 0.92)
    return int(r < 0.98 and math.hypot(x - 0.46, y + 0.22) > 0.80)      # the moon


def sign(i, size):
    n, c = (16, 7.6) if size == 16 else (24, 11.4)
    cv = Canvas(n, n)
    for y in range(n):
        for x in range(n):
            dx, dy = x + 0.5 - n / 2.0, y + 0.5 - n / 2.0
            r = math.hypot(dx, dy)
            if r > c + 0.3:
                continue
            k = 5.7 if size == 16 else 8.2
            ink = shape(SIGNS[i], dx / k, dy / k, size == 16)
            cv.set(x, y, OUT if r > c - 0.8 else PAINT[0][4] if ink == 1 else PAINT[0][0] if ink == 2 and size > 16 else CREAM)
            if r <= c - 0.8 and not ink and size > 16 and r > c - 2.2:
                cv.set(x, y, PAINT[0][1])
    return cv


# ---- the badger -------------------------------------------------------------------------------------------------------------------------
def badger(pose, f):
    """a badger in a red signal cap and a blue waistcoat, to the right"""
    cv = Canvas(24, 32)
    F = FUR
    dy = {"stand": 0, "pull": f, "run": -f, "cheer": -2 * f, "sad": 2}[pose]
    legs = {"run": ((-4, 3), (3, -3))[f]}.get(pose, (-2.6, 2.8))
    for k, x in enumerate(legs):
        line(cv, 11 + x * 0.5, 25 + dy, 11 + x, 29, 1.7, F["k"])
        cv.rect(int(11 + x - 2), 29, int(11 + x + 2), 30, F["k"])
    flat(cv, 4.6, 24 + dy, 3.2, 2.4, F["m"])                            # the tail
    hs.ellipse(cv, 11, 22 + dy, 6.4, 6.4, [F["h"], F["h"], F["m"], F["d"]])
    flat(cv, 12.4, 23 + dy, 3.8, 5.0, F["w"])                           # the shirt, the waistcoat
    for y in range(18, 28):
        w = 2 if y < 21 else 3
        cv.rect(6, y + dy, 7 + w, y + dy, F["n"]), cv.rect(15, y + dy, 16, y + dy, F["v"])
    cv.set(10, 22 + dy, F["g"]), cv.set(10, 25 + dy, F["g"])
    # the head: white, two dark stripes over the eyes, a snout
    hx, hy = 12, 12 + dy + (2 if pose == "sad" else 0)
    flat(cv, hx - 6, hy - 3, 2.2, 2.4, F["k"]), flat(cv, hx + 5.6, hy - 3.4, 2.0, 2.2, F["k"])
    cv.set(hx - 7, hy - 3, F["w"])
    hs.ellipse(cv, hx, hy, 7.6, 6.2, [F["w"], F["w"], F["w"], F["s"]])
    for x0, x1 in ((-5, -2), (2, 5)):
        for y in range(-6, 5):
            cv.rect(hx + x0 + (1 if y > 2 else 0), hy + y, hx + x1 - (1 if y > 1 else 0), hy + y, F["k"])
    flat(cv, hx + 1.0, hy + 4.2, 3.4, 2.4, F["w"])
    cv.rect(hx, hy + 2, hx + 2, hy + 3, F["o"])
    # the cap: a red crown, a gold band, a peak to the front
    for y in range(-9, -4):
        w = 6 if y > -8 else 5
        cv.rect(hx - w, hy + y, hx + w, hy + y, F["r"] if y < -7 else F["q"])
        cv.rect(hx + w - 2, hy + y, hx + w, hy + y, F["u"])
    cv.rect(hx - 6, hy - 5, hx + 6, hy - 5, F["g"])
    cv.rect(hx - 1, hy - 8, hx + 1, hy - 6, F["g"]), cv.set(hx, hy - 7, F["a"])
    cv.rect(hx - 4, hy - 4, hx + 9, hy - 4, F["u"]), cv.rect(hx + 1, hy - 3, hx + 9, hy - 3, F["u"])
    arms = {"stand": ((4.5, 24), (17.5, 23.5)), "pull": ((5, 23), (20.5, 17 + 6 * f)), "run": ((4, 21), (18, 20)) if f else ((5, 23), (17, 24)),
            "cheer": ((2.6, 13), (21, 12)), "sad": ((4.6, 11), (19.6, 11))}[pose]
    for (ax, ay), sx in zip(arms, (6.4, 15.6)):
        line(cv, sx, 20 + dy, ax, ay + dy, 1.5, F["m"])
        flat(cv, ax, ay + dy, 1.7, 1.7, F["k"])
    cv.outline(OUT)
    for x in (hx - 3, hx + 3):
        if pose == "stand" and f:
            cv.rect(x - 1, hy, x + 1, hy, F["s"])
        elif pose == "cheer":
            cv.set(x - 1, hy, F["w"]), cv.set(x, hy - 1, F["w"]), cv.set(x + 1, hy, F["w"])
        elif pose == "sad":
            cv.set(x - 1, hy - 1, F["w"]), cv.set(x + 1, hy - 1, F["w"]), cv.set(x, hy, F["w"]), cv.set(x - 1, hy + 1, F["w"]), cv.set(x + 1, hy + 1, F["w"])
        else:
            cv.rect(x - 1, hy - 1, x, hy + 1, F["w"]), cv.rect(x, hy, x, hy + 1, F["o"])
    if pose == "cheer":
        cv.rect(hx, hy + 5, hx + 2, hy + 5, F["r"])
    if pose == "pull":
        line(cv, 20.5, 18 + 6 * f, 21.5, 29, 0.8, F["a"])
        flat(cv, 20.6, 17 + 6 * f, 1.6, 1.6, F["g"])
    return cv


# ---- signs of the game ----------------------------------------------------------------------------------------------------------------------
def disc(n, r, rim, fill, low):
    cv = Canvas(n, n)
    for y in range(n):
        for x in range(n):
            d = math.hypot(x + 0.5 - n / 2.0, y + 0.5 - n / 2.0)
            if d <= r:
                cv.set(x, y, rim if d > r - 2 else low if y > n / 2 + r * 0.45 else fill)
    cv.outline(OUT)
    return cv


def lever(f):
    """a round gold plate with two arrows: side by side, or changing places"""
    cv = disc(24, 10.4, P["g"], P["w"], P["y"])
    ink = P["o"]
    if f == 0:
        for y in (8, 15):
            cv.rect(6, y, 16, y + 1, ink)
            for k in range(4):
                cv.rect(14 + k, y - 3 + k, 14 + k, y + 4 - k, ink)
    else:
        for up in (0, 1):
            def dot(x, y):
                cv.set(x, 23 - y if up else y, ink)
            for i in range(11):
                dot(6 + i, 6 + i), dot(7 + i, 6 + i)
            for k in range(2, 6):
                dot(12 + k, 17), dot(12 + k, 16), dot(17, 12 + k), dot(16, 12 + k)
    return cv


def shut(_f):
    """locked: a grey plate, a padlock"""
    cv = disc(24, 9.4, P["k"], P["s"], P["s"])
    for x in (8, 9, 14, 15):
        cv.rect(x, 8, x, 12, P["o"])
    cv.rect(9, 6, 14, 7, P["o"])
    cv.rect(7, 11, 16, 17, P["r"]), cv.rect(7, 16, 16, 17, P["d"]), cv.rect(11, 13, 12, 15, P["w"])
    return cv


def mini(f):
    """what comes, in small: its cars, its speed"""
    cv = Canvas(32, 8)
    n = (2, 3, 1, 4)[f]
    x = 16 + (n * 7) // 2 - 7
    for i in range(n):
        c = P["w"] if i == 0 or f != 1 else P["b"]
        cv.rect(x, 2, x + 5, 5, c)
        if i == 0:
            cv.rect(x + 5, 3, x + 6, 4, P["y"] if f != 2 else P["w"])
            if f == 2:
                cv.rect(x + 3, 2, x + 4, 5, P["n"])
        elif f == 1:
            cv.rect(x + 1, 3, x + 4, 4, P["t"])
        else:
            cv.rect(x + 1, 3, x + 1, 4, P["n"]), cv.rect(x + 4, 3, x + 4, 4, P["n"])
        x -= 7
    if f == 2:
        cv.rect(4, 2, 9, 2, P["y"]), cv.rect(2, 4, 8, 4, P["y"]), cv.rect(5, 6, 10, 6, P["y"])
    cv.outline(OUT)
    return cv


def honey(_f):
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 9.4, 5.8, 5.0, [P["y"], P["g"], P["g"], P["b"]])
    cv.rect(4, 3, 11, 5, P["w"]), cv.rect(4, 5, 11, 5, P["s"])
    cv.rect(5, 6, 6, 8, P["y"]), cv.rect(8, 6, 8, 9, P["y"])
    cv.rect(6, 9, 10, 11, P["w"]), cv.rect(7, 10, 9, 10, P["r"])
    cv.outline(OUT)
    return cv


def hand(_f):
    """a white glove that points up"""
    cv = Canvas(16, 16)
    line(cv, 6, 3.4, 6, 9, 1.5, P["w"])
    flat(cv, 8.4, 11, 4.8, 3.8, P["w"])
    for x in (9.0, 11.6):
        line(cv, x, 7.6, x, 10, 1.3, P["w"])
    line(cv, 3.4, 9.4, 5, 11.6, 1.4, P["w"])
    cv.rect(5, 14, 11, 14, P["r"])
    cv.outline(OUT)
    for x in (8, 10):
        cv.rect(x, 8, x, 9, P["s"])
    return cv


def cross(_f):
    cv = Canvas(24, 24)
    for r, c in ((4.0, P["o"]), (3.0, P["w"]), (1.9, P["r"])):
        line(cv, 5.5, 5.5, 18.5, 18.5, r, c)
        line(cv, 18.5, 5.5, 5.5, 18.5, r, c)
    return cv


def no(_f):
    cv = Canvas(16, 16)
    for r, c in ((2.4, P["w"]), (1.2, P["r"])):
        line(cv, 4.5, 4.5, 11.5, 11.5, r, c)
        line(cv, 11.5, 4.5, 4.5, 11.5, r, c)
    cv.outline(OUT)
    return cv


def bang(f):
    """a crash: a star of twelve points"""
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            dx, dy = x + 0.5 - 16, y + 0.5 - 16
            r, a = math.hypot(dx, dy), math.atan2(dy, dx) + f * math.pi / 9
            k = abs((a / (2 * math.pi) * 9 + 9) % 1 - 0.5) * 2
            e = 8.5 + 6.5 * k
            if r < e:
                cv.set(x, y, P["w"] if r < e - 6 else P["y"] if r < e - 3 else P["r"])
    cv.outline(OUT)
    return cv


def lamp(_f):
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            r = math.hypot(x + 0.5 - 8, y + 0.5 - 8)
            if r < 3.6 or (r < 7.4 and hs.checker(x, y)):
                cv.set(x, y, P["w"] if r < 2.2 else P["y"])
    return cv


def arrow(_f):
    """down, gold: here"""
    cv = Canvas(16, 16)
    cv.rect(6, 2, 9, 7, P["g"]), cv.rect(6, 2, 7, 7, P["y"])
    for k in range(6):
        cv.rect(2 + k, 8 + k, 13 - k, 8 + k, P["g"] if k else P["y"])
    cv.outline(OUT)
    return cv


def small(name, i):
    cv = Canvas(8, 8)
    if name == "dot":
        flat(cv, 4, 4, (2.6, 1.6)[i], (2.6, 1.6)[i], PAINT[0][0] if i == 0 else PAINT[0][1])
        cv.outline(OUT)
    elif name == "plus":
        cv.rect(3, 1, 4, 6, P["w"]), cv.rect(1, 3, 6, 4, P["w"])
        cv.outline(OUT, diag=True)
    elif name == "puff":
        flat(cv, 4, 4, (3.6, 3.0, 1.8)[i], (3.6, 3.0, 1.8)[i], P["s"])
        flat(cv, 3.4, 3.4, (2.4, 1.8, 0.8)[i], (2.4, 1.8, 0.8)[i], P["w"])
    elif name == "bit":
        cv.rect(2, 3, 5, 4, (P["r"], P["y"], P["c"])[i]), cv.set(2, 4, (P["d"], P["g"], P["n"])[i])
    elif name == "ring":
        cv.rect(2, 2, 5, 5, P["y"]), cv.rect(2, 5, 5, 5, P["g"])
        cv.outline(OUT)
    return cv


def corner(_f):
    cv = Canvas(16, 16)
    cv.rect(2, 2, 10, 4, P["w"]), cv.rect(2, 2, 4, 10, P["w"])
    cv.outline(OUT)
    return cv


# ---- the yard -----------------------------------------------------------------------------------------------------------------------------------
def ease(x):
    """src/play.c bj_ease: the way across"""
    if x <= 0:
        return 0.0
    if x >= 64:
        return 48.0
    if x < 16:
        return x * x / 32.0
    if x > 48:
        return 48 - (64 - x) ** 2 / 32.0
    return x - 8.0


def rail_pixel(d, along, lit):
    """a track's colour d px off its middle; along: px along it (sleepers every 8)"""
    a = abs(d)
    if a > 11.5:
        return None
    if a > 10.5:
        return GR["t0"] if lit else GR["kt"]
    if 5 <= a < 7:
        return (GR["r0"] if a < 6.0 else GR["r1"]) if lit else GR["kr"]
    if a < 9.2 and along % 8 < 3:
        return (GR["t0"] if along % 8 < 2 else GR["t1"]) if lit else GR["kt"]
    if lit:
        return GR["b1"] if (int(d + 64) * 5 + int(along) * 3) % 11 < 3 else GR["b0"]
    return GR["k1"] if (int(d + 64) * 5 + int(along) * 3) % 11 < 3 else GR["k0"]


def track():
    cv = Canvas(8, 32)
    for y in range(32):
        for x in range(8):
            c = rail_pixel(y + 0.5 - 16, x, 1)
            if c:
                cv.set(x, y, c)
    return cv


def crossing(crossed):
    """64 px along, the two tracks at 16 and 64; the branch that is set lies bright over the dark one"""
    cv = Canvas(64, 80)

    def straight(lit):
        for y in range(80):
            for x in range(64):
                for m in (16, 64):
                    c = rail_pixel(y + 0.5 - m, x, lit)
                    if c:
                        cv.set(x, y, c)

    def across(lit):
        arc = [0.0]
        for x in range(64):
            arc.append(arc[-1] + math.hypot(1, ease(x + 1) - ease(x)))
        k = round(arc[64] / 8) * 8 / arc[64]                            # whole sleepers from end to end
        for down in (1, 0):
            best = {}
            for i in range(-8, 65 * 4 + 8):                             # the nearest point of the curve for each pixel
                u = i / 4.0
                v = 16 + ease(u) if down else 64 - ease(u)
                s = (ease(u + 0.5) - ease(u - 0.5)) * (1 if down else -1)
                n = math.hypot(1, s)
                along = (arc[min(64, max(0, int(u)))] + (u - int(u)) * n) * k if 0 <= u < 64 else u
                for y in range(max(0, int(v) - 18), min(80, int(v) + 18)):
                    for x in range(max(0, int(u) - 14), min(64, int(u) + 15)):
                        dx, dy = x + 0.5 - u, y + 0.5 - v
                        r = dx * dx + dy * dy
                        if r < best.get((x, y), (999,))[0]:
                            best[(x, y)] = (r, (dy - dx * s) / n, along)
            for (x, y), (_r, d, along) in best.items():
                c = rail_pixel(d, along, lit)
                if c:
                    cv.set(x, y, c)
    if crossed:
        straight(0), across(1)
    else:
        across(0), straight(1)
    return cv


def grass():
    cv = Canvas(64, 8)
    cv.rect(0, 0, 63, 7, GR["g1"])
    for i in range(8):
        for k in range((0, 3, 4, 2, 3, 3, 2, 0)[i]):
            x, y = i * 8 + (k * 5 + i * 3) % 7, (k * 3 + i * 2) % 6
            cv.set(x, y, GR["g0"] if k % 2 == 0 else GR["g2"]), cv.set(x, y + 1, GR["g2"])
        if i in (5, 6):
            x = i * 8 + 3
            c = GR["f0"] if i == 5 else GR["f1"]
            cv.set(x, 2, c), cv.set(x - 1, 3, c), cv.set(x + 1, 3, c), cv.set(x, 4, c), cv.set(x, 3, GR["f1"] if i == 5 else GR["f0"])
    return cv


def hill_at(x, y):
    h = ((x * 7 + y * 13) ^ (x * 3 + y * 5)) % 16
    k = (x // 4 + y // 4 * 3) % 4
    return HL["h2"] if h > 3 + k else HL["h1"] if h > 1 else HL["h3"]


def hill():
    cv = Canvas(16, 16)
    cv.rect(0, 0, 15, 15, HL["h2"])
    for i, (x, y) in enumerate(((2, 2), (10, 1), (6, 7), (13, 9), (3, 12), (9, 13))):
        cv.rect(x, y, x + 1, y, HL["h1"]), cv.set(x + (i & 1), y - 1 if y else 0, HL["h1"]), cv.rect(x, y + 1, x + 1, y + 1, HL["h3"])
    return cv


def tunnel():
    """40 px of hill, a stone mouth at its end; what is under it is not seen"""
    cv = Canvas(40, 48)
    t = hill()
    for y in range(48):
        for x in range(40):
            edge = 36 + (1.5 if (y // 3) % 2 else 0) + (1 if y % 7 == 0 else 0)
            a = abs(y + 0.5 - 24)
            if a < 19:                                                  # the mouth: an arch of stones
                if x < 26:
                    cv.set(x, y, t.p[y % 16][x % 16])
                elif x < 34:
                    joint = int(y) % 6 == 0 or x == 26
                    cv.set(x, y, HL["s2"] if joint or a > 17.6 else HL["s0"] if x < 30 else HL["s1"])
                elif x < 38:
                    cv.set(x, y, HL["o"])
                continue
            if x < edge:
                cv.set(x, y, HL["h0"] if x > edge - 3 else t.p[y % 16][x % 16])
            elif x < edge + 1:
                cv.set(x, y, HL["h3"])
    return cv


def shed():
    """a roof in its colour, a ridge along the middle, a white edge where the trains come in"""
    cv = Canvas(40, 48)
    H, L, M, D = PAINT[0][:4]
    for y in range(3, 45):
        for x in range(40):
            a = y + 0.5 - 24
            if x < 1 or y in (3, 44):
                c = OUT
            elif x < 4:
                c = CREAM if (y // 4) % 2 else D
            elif x == 4:
                c = OUT
            elif abs(a) < 1:
                c = D
            else:
                c = (H if x % 6 < 1 else L) if a < 0 else (L if x % 6 < 1 else M)
                if x % 6 == 5:
                    c = M if a < 0 else D
            cv.set(x, y, c)
    for y in range(3, 45):
        cv.set(39, y, OUT)
    return cv


def tree():
    cv = Canvas(16, 24)
    cv.rect(7, 17, 9, 22, HL["w0"]), cv.rect(9, 17, 9, 22, HL["w1"])
    hs.ellipse(cv, 8, 14, 6.6, 5.4, [HL["t0"], HL["t1"], HL["t1"], HL["t2"]])
    hs.ellipse(cv, 8, 8, 5.4, 6.0, [HL["t0"], HL["t0"], HL["t1"], HL["t2"]])
    cv.outline(HL["o"])
    return cv


def bush():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 5.6, 10, 4.4, 3.8, [HL["t0"], HL["t1"], HL["t1"], HL["t2"]])
    hs.ellipse(cv, 10.4, 9, 4.4, 4.6, [HL["t0"], HL["t1"], HL["t1"], HL["t2"]])
    cv.outline(HL["o"])
    return cv


# ---- the sheets -----------------------------------------------------------------------------------------------------------------------------------
def sprite_frame(name, i):
    if name.startswith("c_"):
        return car(name[2:], i)
    if name.startswith("b_"):
        return badger(name[2:], i)
    if name in ("sign", "big"):
        return sign(i, 16 if name == "sign" else 24)
    fn = {"lever": lever, "shut": shut, "mini": mini, "honey": honey, "hand": hand, "cross": cross, "no": no, "corner": corner, "bang": bang, "lamp": lamp, "arrow": arrow}.get(name)
    return fn(i) if fn else small(name, i)


def build_sheet():
    im = Image.new("RGB", (SHEET_W, 208), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            fr = sprite_frame(name, i)
            assert fr.w == w and fr.h == h, (name, fr.w, fr.h)
            im.paste(fr.image(), (x + i * w, y))
    return im


def build_yard():
    im = Image.new("RGB", (YARD_W, YARD_H), hs.MAGENTA)
    draw = {"grass": grass, "track": track, "cross0": lambda: crossing(0), "cross1": lambda: crossing(1), "tunnel": tunnel, "shed": shed, "hill": hill, "tree": tree, "bush": bush}
    for name, x, w, h, _g in PARTS:
        cv = draw[name]()
        assert cv.w == w and cv.h == h, name
        im.paste(cv.image(), (x, 0))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), "tiles/yard.png": build_yard()}
    for f, im in files.items():
        im.save(os.path.join(out, f))
        if preview:
            os.makedirs(os.path.join(ROOT, "build", "preview"), exist_ok=True)
            im.resize((im.width * 4, im.height * 4), Image.NEAREST).save(os.path.join(ROOT, "build", "preview", os.path.basename(f)))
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
