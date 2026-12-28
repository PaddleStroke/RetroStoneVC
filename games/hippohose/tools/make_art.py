#!/usr/bin/env python3
"""Hippo Hose: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite, tile and panorama is drawn here with
games/common/tools/house_style.py. The sheet layouts (SPRITES, BLOCKS) are shared with build_assets.py.

Writes, in the art folder (default games/hippohose/art):
  sprites.png          the hippo (a body in three sizes, a head), the fire, the townspeople, the water, the props
  tiles/house.png      the parts of a house, in the reference paint (SCHEMES has the other paints)
  tiles/street.png     the pavement, the road, the trees, the fence, the lamp
  tiles/town.png       the town far away, 256x512 (a line is stage y & 511), in the reference light (LIGHTS: the others)

    python3 games/hippohose/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hippohose/LICENSE.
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
KINDS = 4                                            # the townspeople: a cat, a rabbit, a duckling, a bear
# name, x, y, w, h, frames, palette group (hero: OBJ 0, players 2-4 = OBJ 1, 4, 5; fire: OBJ 2; props: OBJ 6; folk: OBJ 7)
SPRITES = [
    ("body0", 0, 0, 32, 24, 4, "hero"),              # slim: stand, run 2, bounce
    ("body1", 128, 0, 32, 24, 4, "hero"),
    ("body2", 0, 24, 40, 24, 4, "hero"),             # round, full of water
    ("hero_icon", 160, 24, 16, 16, 1, "hero"),       # the title's player slots, the score, the results
    ("life", 176, 24, 16, 16, 2, "hero"),            # the brigade's helmets: left, lost
    ("head", 0, 48, 40, 24, 6, "hero"),              # calm, jet sideways, jet up, happy, sad, drinking
    ("fire1", 0, 72, 16, 16, 3, "fire"),
    ("fire2", 48, 72, 24, 24, 3, "fire"),
    ("fire3", 120, 72, 32, 32, 3, "fire"),
    ("smoke", 0, 88, 16, 16, 3, "fire"),
    ("ember", 216, 72, 8, 8, 2, "fire"),
    ("wave", 0, 104, 16, 16, 2 * KINDS, "folk"),     # at the window, by kind
    ("sit", 128, 104, 16, 16, KINDS, "folk"),
    ("fall", 0, 120, 16, 24, KINDS, "folk"),
    ("hop", 64, 120, 16, 24, KINDS, "folk"),
    ("umbrella", 128, 120, 24, 16, 1, "folk"),
    ("wash", 152, 120, 24, 16, 3, "folk"),           # three washing lines
    ("rag", 224, 120, 24, 16, 1, "folk"),
    ("drop", 0, 144, 8, 8, 3, "props"),
    ("splash", 24, 144, 16, 16, 2, "props"),
    ("steam", 56, 144, 16, 16, 2, "props"),
    ("hydrant", 88, 144, 16, 24, 1, "props"),
    ("mark", 104, 144, 24, 8, 2, "props"),           # where somebody will land
    ("bang", 152, 144, 8, 16, 2, "props"),
    ("arrow", 168, 144, 16, 16, 1, "props"),
    ("hand", 184, 144, 16, 16, 2, "props"),          # "touch here"
    ("dpad", 216, 144, 16, 16, 2, "props"),
    ("num", 0, 168, 8, 16, 11, "props"),             # + 0 .. 9, gold: the points
    ("gauge", 88, 168, 8, 8, 3, "props"),            # the water left, under the hippo: empty, half, full
    ("dizzy", 112, 168, 8, 8, 2, "props"),
    ("sweat", 128, 168, 8, 8, 1, "props"),
    ("puff", 136, 168, 8, 8, 3, "props"),
]
# the parts of a house (tiles/house.png): name, x, y, w, h. "t": for a phone held upright, the floors twice as tall
HOUSE = ("tiles/house.png", 256, 256)
BLOCKS = [("win", 0, 0, 40, 32, 3), ("edge", 120, 0, 8, 32, 2), ("roof", 136, 0, 40, 24, 2), ("roofe", 216, 0, 8, 24, 2),
          ("twin", 0, 32, 40, 64, 3), ("tedge", 120, 32, 8, 64, 2), ("troof", 136, 32, 40, 40, 2), ("troofe", 216, 32, 8, 40, 2),
          ("shop", 0, 96, 40, 40, 3), ("shope", 120, 96, 8, 40, 2)]
STREET = ("tiles/street.png", 128, 128)
GROUND_BLOCKS = [("road", 0, 0, 64, 88, 1), ("tree", 64, 0, 32, 72, 1), ("fence", 96, 0, 16, 24, 1), ("lamp", 112, 0, 16, 72, 1)]
TOWN = ("tiles/town.png", 256, 512)

# ---- the colours ---------------------------------------------------------------------------------------------------------
OUT = (36, 20, 52)
SKIN = [(206, 196, 232), (166, 150, 206), (126, 108, 174), (86, 70, 132)]         # the hippo: a warm lilac
TUM = [(255, 226, 214), (236, 188, 186)]
RED = [(255, 142, 104), (232, 64, 52), (178, 34, 52)]                           # the helmet and the jacket: the player's hue
GOLD = [(255, 238, 150), (250, 206, 74), (196, 132, 34)]
WHITE = hs.HOUSE["white"][0]
PINK = (255, 150, 160)
P_OUT = (24, 24, 56)
FLAME = [(255, 250, 214), (255, 224, 96), (255, 164, 44), (240, 92, 36), (184, 36, 44)]
ASH = [(232, 226, 232), (190, 180, 198), (118, 106, 136)]
WATER = [(236, 250, 255), (142, 214, 250), (66, 152, 230), (34, 92, 184)]


# ---- the hippo ----------------------------------------------------------------------------------------------------------------
BELLY = [(9.5, 8.0), (12.6, 9.2), (16.4, 10.4)]


def body(size, f):
    """The body, facing right: a jacket open on the belly, two short legs. f: stand, run 1-2, bounce (squashed)."""
    W = 40 if size == 2 else 32
    cv = Canvas(W, 24)
    rx, ry = BELLY[size]
    cx, cy = W / 2.0 - 1, 20.4 - ry
    feet = {0: ((-5, 0), (5, 0)), 1: ((-9, 1), (8, 0)), 2: ((2, 2), (-3, 0)), 3: ((-8, 0), (8, 0))}[f]
    for k, (dx, up) in enumerate(feet):
        c = SKIN if k else [SKIN[1], SKIN[2], SKIN[3], SKIN[3]]
        hs.capsule(cv, cx + dx * 0.8, 18 - up, cx + dx, 20.6 - up, 3.2, c)
        cv.rect(int(cx + dx) + 1, 22 - up, int(cx + dx) + 2, 22 - up, TUM[0])
    if f == 3:
        rx, ry, cy = rx + 1.8, ry - 2.6, cy + 2.4
    elif f:
        cy -= (0, 1)[f - 1]
    hs.ellipse(cv, cx, cy, rx, ry, SKIN)
    for y in range(24):                                             # the belly in front, the jacket behind
        for x in range(W):
            if cv.get(x, y) not in SKIN or y > 20.5 - 0.5 and abs(x - cx) > rx - 1:
                continue
            u, v = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            if u * u + v * v > 1:
                continue
            if ((u - 0.34) / 0.58) ** 2 + ((v - 0.1) / 0.86) ** 2 < 1:
                cv.set(x, y, TUM[0] if u - v * 0.4 < 0.55 and v < 0.5 else TUM[1])
            elif v < 0.62:
                c = RED[0] if u < -0.35 and v < -0.35 else RED[1] if u * 0.6 + v < 0.35 else RED[2]
                if abs(v - 0.30) < 0.13:
                    c = GOLD[0] if u < -0.2 else GOLD[1]
                cv.set(x, y, c)
    ax = cx + rx * 0.12                                              # the arm
    s = {1: 3, 2: -2}.get(f, 0)
    hs.capsule(cv, ax - 3, cy - ry * 0.35, ax - 1 + s, cy + 1.5, 2.3, RED + [RED[2]])
    hs.ellipse(cv, ax - 0.4 + s, cy + 3, 2.2, 2.0, SKIN)
    if size == 2 and f != 3:                                        # the shine of a full belly
        cv.rect(int(cx + 9), int(cy - 6), int(cx + 10), int(cy - 6), WHITE)
        cv.set(int(cx + 11), int(cy - 5), WHITE)
    cv.outline(OUT)
    return cv


def helmet(cv, cx, cy, tilt=0):
    """The fire helmet: a dome with a crest, a brim longer behind, a gold badge."""
    for y in range(int(cy) - 8, int(cy) + 1):
        for x in range(int(cx) - 11, int(cx) + 12):
            u, v = (x + 0.5 - cx) / 8.6, (y + 0.5 - cy) / 7.2
            if u * u + v * v <= 1:
                cv.set(x, y - (x - int(cx)) * tilt // 8, RED[0] if u < -0.1 and v < -0.45 else RED[1] if u < 0.45 else RED[2])
    for x in range(int(cx) - 12, int(cx) + 10):
        y = int(cy) - (x - int(cx)) * tilt // 8 + (1 if x < cx - 9 else 0)
        cv.set(x, y, RED[0] if x < cx - 2 else RED[1])
        cv.set(x, y + 1, RED[2])
    bx, by = int(cx) + 3, int(cy) - 5 - tilt // 3
    cv.rect(bx, by, bx + 2, by + 3, GOLD[1]), cv.set(bx, by, GOLD[0]), cv.set(bx + 1, by + 1, WHITE)


MUZ = [SKIN[0], SKIN[0], SKIN[1], SKIN[2]]                                       # its broad snout, a shade lighter


def big_eye(cv, x, y, look=(1, 0)):
    cv.rect(x, y + 1, x + 4, y + 4, WHITE), cv.rect(x + 1, y, x + 3, y + 5, WHITE)
    px, py = x + (2 if look[0] > 0 else 1), y + (1 if look[1] < 0 else 2)
    cv.rect(px, py, px + 1, py + 2, OUT)


def nozzle(cv, ax, ay, bx, by):
    hs.capsule(cv, ax, ay, bx, by, 1.7, [GOLD[0], GOLD[1], GOLD[1], GOLD[1]])
    hs.ellipse(cv, bx, by, 2.4, 2.4, [WHITE, GOLD[0], GOLD[1], GOLD[1]])


def ear(cv, x, y):
    hs.ellipse(cv, x, y, 2.6, 3.0, SKIN)
    cv.set(int(x), int(y), PINK), cv.set(int(x), int(y) - 1, PINK)


def head(f):
    """calm, jet sideways, jet up, happy, sad; its nozzle is a brass one held in the mouth."""
    cv = Canvas(40, 24)
    if f == 3:                                                      # looking up, the snout high
        hs.ellipse(cv, 17, 15.5, 9.6, 7.8, SKIN)
        nozzle(cv, 24.5, 6, 25.5, 2.6)
        hs.ellipse(cv, 23, 10.6, 7.0, 6.4, MUZ)
        cv.rect(20, 7, 21, 7, SKIN[3]), cv.rect(25, 9, 26, 9, SKIN[3])
        helmet(cv, 11.5, 9.5, -3)
        big_eye(cv, 15, 11, (1, -1))
        return cv
    dy = {4: -1, 5: 2}.get(f, 0)
    ear(cv, 8, 9 + dy)
    hs.ellipse(cv, 16, 14 + dy, 10.0, 7.8, SKIN)
    if f == 2:
        nozzle(cv, 32, 13, 36, 9.6)
    if f == 4:                                                      # a wide laugh, two square teeth
        hs.ellipse(cv, 25, 18.4, 8.4, 4.4, SKIN)
        cv.rect(20, 17, 32, 19, RED[2]), cv.rect(22, 19, 29, 20, PINK), cv.rect(23, 17, 24, 18, WHITE), cv.rect(28, 17, 29, 18, WHITE)
    hs.ellipse(cv, 25, 15.2 + dy + (0 if f != 4 else -1.4), 9.8, 6.4 if f != 4 else 5.0, MUZ)
    ny = int(10 + dy - (1 if f == 4 else 0))
    for x in (25, 30):                                              # the nostrils, two small hills
        cv.rect(x, ny, x + 1, ny + 1, SKIN[3])
        cv.set(x - 1, ny - 1, SKIN[0]), cv.set(x, ny - 1, SKIN[0])
    if f != 4:
        for x in range(19, 32):                                     # the mouth
            cv.set(x, int(18 + dy + (1 if (x < 21) == (f != 5) and f != 5 else 0) - (1 if f == 5 and 22 < x < 29 else 0)), SKIN[3])
    helmet(cv, 14, 7 + dy)
    if f == 4:
        cv.set(14, 11, OUT), cv.set(15, 10, OUT), cv.rect(16, 9, 17, 9, OUT), cv.set(18, 10, OUT), cv.set(19, 11, OUT)
    elif f == 5:
        big_eye(cv, 14, 10, (1, 1))
        cv.rect(14, 10, 18, 11, SKIN[2])
        cv.set(19, 16, WHITE), cv.set(19, 17, WHITE)
    else:
        big_eye(cv, 14, 9 + dy)
    cv.rect(11, 16 + dy, 13, 17 + dy, PINK)
    return cv


def head_frame(f):
    """The sheet's order: calm, jet sideways, jet up, happy, sad, drinking."""
    if f == 5:
        return head_drink(1)
    cv = head((0, 2, 3, 4, 5)[f])
    cv.outline(OUT)
    return cv


def head_drink(f):
    """Drinking at the hydrant: the cheeks fill."""
    cv = Canvas(40, 24)
    ear(cv, 8, 9)
    hs.ellipse(cv, 16, 14, 10.0, 7.8, SKIN)
    hs.ellipse(cv, 25, 15.6, 9.6, 6.2 + f * 0.9, MUZ)
    for x in (25, 30):
        cv.rect(x, 10 - f, x + 1, 11 - f, SKIN[3])
    cv.rect(31, 17, 36, 19, RED[1]), cv.rect(31, 17, 36, 17, RED[0]), cv.rect(35, 16, 36, 20, GOLD[1])     # the hose's end
    helmet(cv, 14, 7)
    cv.set(17, 11, OUT), cv.set(18, 12, OUT), cv.set(19, 12, OUT), cv.set(20, 11, OUT)
    cv.rect(13, 15, 15, 16, PINK)
    cv.outline(OUT)
    return cv


def hero_icon():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 7.5, 9, 5.8, 4.4, SKIN)
    hs.ellipse(cv, 9.6, 11, 5.2, 3.2, SKIN)
    cv.set(9, 9, SKIN[3]), cv.set(12, 9, SKIN[3])
    cv.rect(3, 3, 10, 5, RED[1]), cv.rect(4, 2, 9, 2, RED[1]), cv.rect(4, 2, 6, 3, RED[0]), cv.rect(1, 6, 11, 6, RED[2])
    cv.rect(7, 3, 8, 4, GOLD[1])
    cv.rect(6, 7, 7, 9, WHITE), cv.set(7, 8, OUT), cv.set(7, 9, OUT)
    cv.outline(OUT)
    return cv


def life(lost):
    cv = Canvas(16, 16)
    R = [SKIN[2], SKIN[3], SKIN[3]] if lost else RED
    for y in range(3, 11):
        for x in range(2, 14):
            u, v = (x + 0.5 - 8) / 5.8, (y + 0.5 - 10.5) / 7.0
            if u * u + v * v <= 1:
                cv.set(x, y, R[0] if u < 0 and v < -0.5 else R[1] if u < 0.5 else R[2])
    cv.rect(1, 11, 13, 11, R[0]), cv.rect(1, 12, 13, 12, R[2])
    if not lost:
        cv.rect(7, 5, 9, 8, GOLD[1]), cv.set(7, 5, GOLD[0]), cv.set(8, 6, WHITE)
    cv.outline(OUT)
    return cv


# ---- the fire ------------------------------------------------------------------------------------------------------------------
def fire(w, h, f, tongues, eyes=False):
    """Tongues of flame: (centre, half width, height), each swaying on its own; hot in the middle, red at the rim."""
    cv = Canvas(w, h)
    val = [[0.0] * w for _ in range(h)]
    for n, (cx, hw, hh) in enumerate(tongues):
        ph = f * math.pi * 2 / 3 + n * 2.1
        hh = hh * (1 + 0.12 * math.sin(ph))
        for y in range(h):
            k = (h - 1 - y) / float(hh)                             # 0 at the foot, 1 at the tip
            if k > 1:
                continue
            c = cx + math.sin(ph + k * 3.0) * k * hw * 0.55
            r = hw * (1 - k) ** 0.75 * (0.82 + 0.5 * math.sin(min(1.0, k * 2.2) * math.pi) * 0.6)
            for x in range(w):
                d = abs(x + 0.5 - c) / max(r, 0.01)
                if d < 1:
                    val[y][x] = max(val[y][x], (1 - d) * (1.0 - k * 0.72) + 0.02)
    for y in range(h):
        for x in range(w):
            v = val[y][x]
            if v > 0:
                cv.set(x, y, FLAME[0] if v > 0.72 else FLAME[1] if v > 0.46 else FLAME[2] if v > 0.24 else FLAME[3])
    cv.outline(FLAME[4])
    if eyes:                                                        # a big fire is a cheeky one: two eyes, a grin
        ex, ey = w // 2 - 6, h - 13
        for s in (0, 8):
            cv.rect(ex + s, ey, ex + s + 3, ey + 4, WHITE)
            cv.rect(ex + s + 1 + (f & 1), ey + 1, ex + s + 2 + (f & 1), ey + 3, FLAME[4])
        cv.set(ex - 1, ey - 2, FLAME[4]), cv.set(ex, ey - 2, FLAME[4]), cv.rect(ex + 1, ey - 1, ex + 3, ey - 1, FLAME[4])
        cv.rect(ex + 8, ey - 1, ex + 10, ey - 1, FLAME[4]), cv.set(ex + 11, ey - 2, FLAME[4]), cv.set(ex + 12, ey - 2, FLAME[4])
        cv.rect(ex + 3, ey + 7, ex + 8, ey + 7, FLAME[4]), cv.set(ex + 2, ey + 6, FLAME[4]), cv.set(ex + 9, ey + 6, FLAME[4])
    return cv


def fire1(f):
    return fire(16, 16, f, [(8, 4.6, 12.5), (4.6, 2.6, 8), (11.4, 2.6, 7)])


def fire2(f):
    return fire(24, 24, f, [(12, 7.0, 20.5), (6, 4.0, 13.5), (18, 4.0, 12.5)])


def fire3(f):
    return fire(32, 32, f, [(16, 10.0, 28.5), (7, 5.6, 21), (25, 5.6, 19), (16, 13.0, 15)], True)


def smoke(f):
    """A curl of smoke, three ages: small, three puffs, coming apart. Round puffs, lit from above, one outline."""
    cv = Canvas(16, 16)
    puffs = (((8, 11, 3.5),), ((5.5, 10.5, 3.7), (10.5, 10.5, 3.2), (8.5, 6.5, 3.7)),
             ((4, 11, 2.3), (11.5, 9.5, 2.6), (7.5, 4.5, 2.8)))[f]
    for shade, dx, dy, dr in ((1, 0, 0, 0.0), (0, -0.6, -0.8, -1.0)):
        for cx, cy, r in puffs:
            for y in range(16):
                for x in range(16):
                    if (x + 0.5 - cx - dx) ** 2 + (y + 0.5 - cy - dy) ** 2 <= (r + dr) ** 2:
                        cv.set(x, y, ASH[shade])
    cv.outline(ASH[2])
    return cv


def ember(f):
    cv = Canvas(8, 8)
    hs.ellipse(cv, 4, 4, 2.3 - f * 0.5, 2.3 - f * 0.5, FLAME[:4])
    cv.outline(FLAME[4])
    return cv


# ---- the townspeople, in their night clothes -----------------------------------------------------------------------------------------
F_OR, F_ORD, F_YE, F_BR, F_BRD = (246, 158, 74), (196, 104, 52), (255, 222, 92), (176, 122, 84), (124, 80, 62)
F_BL, F_BLD, F_GR, F_GRD, F_RD = (112, 170, 236), (62, 104, 186), (120, 200, 124), (62, 134, 92), (232, 80, 92)
F_WH, F_SH = (255, 255, 255), (206, 214, 232)
FOLK = [dict(fur=F_OR, dark=F_ORD, cloth=F_BL, trim=F_BLD), dict(fur=F_WH, dark=F_SH, cloth=PINK, trim=F_RD),
        dict(fur=F_YE, dark=F_OR, cloth=F_GR, trim=F_GRD), dict(fur=F_BR, dark=F_BRD, cloth=F_WH, trim=F_RD)]


def folk_head(cv, k, cx, cy, mood):
    p = FOLK[k]
    if k == 0:
        for s in (-1, 1):
            cv.rect(cx + s * 4 - (1 if s > 0 else 0), cy - 5, cx + s * 4 + (0 if s > 0 else 1), cy - 3, p["fur"])
    elif k == 1:
        cv.rect(cx - 4, cy - 8, cx - 3, cy - 3, p["fur"]), cv.rect(cx + 2, cy - 8, cx + 3, cy - 3, p["fur"])
        cv.rect(cx - 3, cy - 7, cx - 3, cy - 4, PINK), cv.rect(cx + 2, cy - 7, cx + 2, cy - 4, PINK)
    elif k == 3:
        cv.rect(cx - 5, cy - 4, cx - 4, cy - 3, p["fur"]), cv.rect(cx + 3, cy - 4, cx + 4, cy - 3, p["fur"])
    hs.ellipse(cv, cx, cy, 5.2, 4.4, None, flat=p["fur"])
    cv.rect(cx + 2, cy + 2, cx + 3, cy + 3, p["dark"]), cv.rect(cx - 1, cy + 3, cx + 2, cy + 3, p["dark"])
    if k == 2:                                                      # a nightcap
        cv.rect(cx - 4, cy - 4, cx + 3, cy - 3, p["cloth"]), cv.rect(cx - 2, cy - 6, cx + 3, cy - 5, p["cloth"])
        cv.rect(cx + 3, cy - 6, cx + 5, cy - 4, p["trim"]), cv.set(cx + 5, cy - 3, F_WH)
    e = P_OUT
    if mood == "glad":
        for s in (-3, 1):
            cv.set(cx + s, cy, e), cv.set(cx + s + 1, cy - 1, e), cv.set(cx + s + 2, cy, e)
    elif mood == "dizzy":
        for s in (-3, 1):
            cv.set(cx + s, cy - 1, e), cv.set(cx + s + 1, cy, e), cv.set(cx + s + 2, cy - 1, e), cv.set(cx + s, cy + 1, e), cv.set(cx + s + 2, cy + 1, e)
    else:
        cv.rect(cx - 3, cy - 1, cx - 2, cy, e), cv.rect(cx + 1, cy - 1, cx + 2, cy, e)
    if k == 2:
        cv.rect(cx - 1, cy + 1, cx + 1, cy + 2, F_OR)
    elif mood == "oh":
        cv.rect(cx - 1, cy + 2, cx, cy + 3, F_RD)
    else:
        cv.set(cx - 1, cy + 1, F_RD), cv.set(cx, cy + 1, F_RD)


def cloth(cv, k, x0, y0, x1, y1):
    p = FOLK[k]
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            t = (y - y0) % 3 == 1 if k in (0, 2) else (x + (y // 2)) % 4 == 0 and y % 2 == 0
            cv.set(x, y, p["trim"] if t else p["cloth"])


def arm(cv, k, ax, ay, bx, by):
    hs.capsule(cv, ax, ay, bx, by, 1.2, None, flat=FOLK[k]["cloth"])
    cv.rect(int(bx) - 1, int(by) - 1, int(bx), int(by), FOLK[k]["fur"])


def folk(k, pose, f=0):
    cv = Canvas(16, 24 if pose in ("fall", "hop") else 16)
    if pose == "wave":                                              # at the window: one arm waves
        cloth(cv, k, 5, 12, 10, 15)
        if f:
            arm(cv, k, 11, 12, 13.6, 6)
        else:
            arm(cv, k, 11, 12, 14, 9)
        arm(cv, k, 4, 13, 3, 14)
        folk_head(cv, k, 7, 9, "oh")
    elif pose == "fall":                                            # both arms up to the umbrella's handle
        cloth(cv, k, 5, 13, 10, 18)
        cv.rect(5, 19, 6, 21, FOLK[k]["fur"]), cv.rect(9, 19, 10, 20, FOLK[k]["fur"])
        arm(cv, k, 11, 14, 12, 4), arm(cv, k, 4, 14, 3, 17)
        folk_head(cv, k, 7, 10, "oh")
        cv.rect(12, 0, 12, 3, F_BRD)
    elif pose == "hop":
        cloth(cv, k, 5, 12, 10, 17)
        cv.rect(3, 18, 4, 20, FOLK[k]["fur"]), cv.rect(10, 17, 12, 18, FOLK[k]["fur"])
        arm(cv, k, 11, 13, 13.6, 7), arm(cv, k, 4, 13, 2, 7)
        folk_head(cv, k, 7, 10, "glad")
    else:                                                           # sitting on the ground, seeing stars, a flower on the head
        cloth(cv, k, 4, 10, 10, 14)
        cv.rect(11, 13, 13, 14, FOLK[k]["fur"]), cv.rect(2, 13, 4, 14, FOLK[k]["fur"])
        folk_head(cv, k, 7, 8, "dizzy")
    cv.outline(P_OUT)
    return cv


def umbrella():
    cv = Canvas(24, 16)
    for y in range(12):
        for x in range(24):
            u, v = (x + 0.5 - 12) / 10.6, (y + 0.5 - 11.5) / 9.6
            if u * u + v * v <= 1:
                k = int((u * (1.15 - 0.25 * v) + 1) * 2.5)
                cv.set(x, y, (F_RD, F_WH, F_RD, F_WH, F_RD)[max(0, min(4, k))])
    for x in range(1, 23, 4):
        cv.set(x + 1, 11, None), cv.set(x + 2, 11, None)
    cv.rect(12, 12, 12, 15, F_BRD), cv.rect(11, 0, 12, 1, F_BRD)
    cv.outline(P_OUT)
    return cv


def wash(f):
    """The washing between two windows: a shirt and a sock, long pants, a checked towel."""
    cv = Canvas(24, 16)
    kind, s = f, 0
    if kind == 0:
        cv.rect(4 + s, 3, 11 + s, 11, F_BL), cv.rect(2 + s, 3, 13 + s, 6, F_BL), cv.rect(7 + s, 3, 8 + s, 4, F_WH), cv.rect(9 + s, 7, 11 + s, 11, F_BLD)
        cv.rect(17, 3, 18, 9 + s, F_RD), cv.rect(18, 8 + s, 20, 9 + s, F_RD)
    elif kind == 1:
        cv.rect(3, 3, 9, 6, F_YE), cv.rect(3 + s, 7, 5 + s, 13, F_YE), cv.rect(8 + s, 7, 9 + s, 13, F_YE), cv.rect(9, 4, 9, 6, F_OR)
        cv.rect(14, 3, 20, 5, PINK), cv.rect(13 + s, 6, 21 + s, 10, PINK), cv.rect(19 + s, 6, 21 + s, 10, F_RD)
    else:
        for y in range(3, 13):
            for x in range(4, 19):
                cv.set(x + (s if y > 8 else 0), y, F_RD if (x // 3 + (y // 3)) % 2 == 0 else F_WH)
    cv.outline(P_OUT)
    for x in range(24):
        cv.set(x, 2 if 5 < x < 18 else 1, F_WH if x % 6 else F_SH)
    return cv


def rag():
    cv = Canvas(24, 16)
    for x in range(4, 19):
        for y in range(3, 7 + (x * 7) % 5):
            cv.set(x, y, F_BRD if (x + y) % 5 else P_OUT)
    cv.outline(P_OUT)
    for x in range(24):
        cv.set(x, 2 if 5 < x < 18 else 1, F_SH)
    return cv


# ---- the water, the props --------------------------------------------------------------------------------------------------------------
def drop(f):
    cv = Canvas(8, 8)
    r = (3.4, 2.9, 2.2)[f]
    hs.ellipse(cv, 4, 4, r, r, [WATER[0], WATER[1], WATER[1], WATER[2]])
    for y in range(8):                                              # a darker lower rim: it shows on a pale wall
        for x in range(8):
            if cv.get(x, y) and not cv.get(x, y + 1):
                cv.set(x, y, WATER[2])
    return cv


def splash(f):
    cv = Canvas(16, 16)
    n, r = ((6, 3.6), (8, 6.0))[f]
    for i in range(n):
        a = i * 2 * math.pi / n + f * 0.4
        x, y = 8 + r * math.cos(a), 8 + r * 0.8 * math.sin(a)
        hs.ellipse(cv, x, y, 2.0 - f * 0.4, 2.0 - f * 0.4, None, flat=WATER[0] if i % 2 else WATER[1])
    if f == 0:
        hs.ellipse(cv, 8, 8, 3, 3, None, flat=WATER[0])
    return cv


def steam(f):
    cv = Canvas(16, 16)
    for cx, cy, r in (((8, 10, 4.0),), ((6, 9, 4.2), (10.5, 7, 3.6)))[f]:
        for y in range(16):
            for x in range(16):
                d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
                if d < r and (f < 1 or hs.checker(x, y, f)):
                    cv.set(x, y, WHITE if d < r - 1.2 else WATER[0])
    return cv


def hydrant():
    cv = Canvas(16, 24)
    cv.rect(4, 7, 11, 19, RED[1]), cv.rect(4, 7, 5, 19, RED[0]), cv.rect(10, 7, 11, 19, RED[2])
    cv.rect(3, 6, 12, 7, RED[0]), cv.rect(5, 3, 10, 5, RED[1]), cv.rect(5, 3, 6, 5, RED[0]), cv.rect(7, 1, 8, 2, GOLD[1])
    cv.rect(2, 10, 3, 14, GOLD[1]), cv.rect(12, 10, 13, 14, GOLD[1]), cv.rect(2, 10, 3, 10, GOLD[0])
    hs.ellipse(cv, 8, 12.5, 2.4, 2.4, [WHITE, GOLD[0], GOLD[1], GOLD[1]])
    cv.rect(3, 20, 12, 21, RED[2])
    cv.outline(P_OUT)
    return cv


def mark(f):
    cv = Canvas(24, 8)
    for y in range(8):
        for x in range(24):
            d = math.hypot((x + 0.5 - 12) / 11.0, (y + 0.5 - 4) / 3.4)
            if d <= 1 and (d > 0.72 or (f and d < 0.4)):
                cv.set(x, y, GOLD[0] if f else GOLD[1])
    return cv


def bang(f):
    cv = Canvas(8, 16)
    a, b = (GOLD[0], GOLD[1]) if f == 0 else (RED[0], RED[1])
    cv.rect(2, 2, 5, 5, b), cv.rect(3, 6, 4, 8, b), cv.rect(2, 2, 2, 5, a)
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
    """A white glove, its finger up: touch here."""
    cv = Canvas(16, 16)
    y = 1 if f else 0
    cv.rect(6, 1 + y, 7, 8 + y, WHITE)
    cv.rect(4, 7 + y, 12, 12 + y, WHITE), cv.rect(8, 5 + y, 11, 7 + y, WHITE)
    cv.rect(2, 7 + y, 4, 9 + y, WHITE)
    for x in (8, 10):
        cv.rect(x, 6 + y, x, 8 + y, WATER[1])
    cv.rect(11, 8 + y, 12, 12 + y, WATER[1]), cv.rect(5, 13 + y, 11, 13 + y, RED[1])
    cv.outline(P_OUT)
    return cv


def dpad(f):
    cv = Canvas(16, 16)
    cv.rect(6, 2, 9, 13, WHITE), cv.rect(2, 6, 13, 9, WHITE)
    cv.rect(6, 12, 9, 13, WATER[1]), cv.rect(2, 9, 5, 9, WATER[1]), cv.rect(7, 7, 8, 8, WATER[3])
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


def gauge(f):
    cv = Canvas(8, 8)
    cv.rect(0, 1, 7, 6, P_OUT)
    n = (0, 4, 8)[f]
    if n:
        cv.rect(0, 2, n - 1, 5, WATER[2]), cv.rect(0, 2, n - 1, 3, WATER[1])
    if n < 8:
        cv.rect(n, 2, 7, 5, WATER[3])
        cv.rect(n, 3, 7, 5, P_OUT)
    return cv


def dizzy(f):
    cv = Canvas(8, 8)
    if f:
        cv.rect(3, 1, 4, 6, GOLD[1]), cv.rect(1, 3, 6, 4, GOLD[1])
    else:
        cv.rect(2, 2, 5, 5, GOLD[1]), cv.set(3, 1, GOLD[1]), cv.set(4, 6, GOLD[1]), cv.set(1, 4, GOLD[1]), cv.set(6, 3, GOLD[1])
    cv.rect(3, 3, 4, 4, WHITE)
    cv.outline(P_OUT)
    return cv


def sweat():
    cv = Canvas(8, 8)
    cv.set(3, 1, WATER[1]), cv.rect(3, 2, 4, 3, WATER[1]), cv.rect(2, 4, 5, 5, WATER[1]), cv.rect(3, 6, 4, 6, WATER[2]), cv.set(3, 4, WHITE)
    cv.outline(P_OUT)
    return cv


def puff(f):
    cv = Canvas(8, 8)
    r = [1.8, 2.8, 3.6][f]
    for y in range(8):
        for x in range(8):
            d = math.hypot(x + 0.5 - 4, y + 0.5 - 4)
            if d < r and (f == 0 or hs.checker(x, y, f)):
                cv.set(x, y, WHITE if d < r - 1 else WATER[0])
    return cv


def sprite_frame(name, i):
    if name[:-1] == "body":
        return body(int(name[-1]), i)
    if name == "wave":
        return folk(i // 2, name, i % 2)
    if name in ("fall", "sit", "hop"):
        return folk(i, name)
    f = {"head": head_frame, "life": life, "fire1": fire1, "fire2": fire2, "fire3": fire3, "smoke": smoke,
         "ember": ember, "wash": wash, "drop": drop, "splash": splash, "steam": steam, "mark": mark, "bang": bang, "hand": hand,
         "dpad": dpad, "num": num, "gauge": gauge, "dizzy": dizzy, "puff": puff}.get(name)
    if f:
        return f(i)
    return {"hero_icon": hero_icon, "umbrella": umbrella, "rag": rag, "hydrant": hydrant, "arrow": arrow, "sweat": sweat}[name]()


# ---- the houses ------------------------------------------------------------------------------------------------------------------------
# the roles of a house's colours, in the reference paint; SCHEMES: the same roles in the other paints
PAINT = dict(w0=(226, 190, 160), w1=(204, 162, 136), w2=(168, 126, 116), t0=(246, 232, 208), t1=(196, 176, 168),
             a0=(104, 160, 150), a1=(68, 122, 124), a2=(44, 84, 100), g0=(108, 120, 168), g1=(62, 66, 116), ink=(48, 34, 66),
             f0=(236, 120, 130), f1=(96, 150, 92), s0=(150, 136, 156), s1=(112, 98, 126))
SCHEMES = [
    {},
    dict(w0=(238, 208, 142), w1=(218, 176, 112), w2=(178, 134, 92), a0=(196, 104, 92), a1=(156, 70, 76), a2=(108, 46, 66)),
    dict(w0=(178, 198, 212), w1=(146, 166, 190), w2=(110, 126, 158), a0=(222, 168, 96), a1=(178, 120, 76), a2=(120, 78, 70)),
    dict(w0=(226, 172, 178), w1=(200, 138, 152), w2=(156, 102, 126), a0=(112, 128, 184), a1=(80, 92, 150), a2=(54, 60, 112)),
    dict(w0=(190, 206, 168), w1=(158, 178, 144), w2=(118, 138, 120), a0=(170, 110, 138), a1=(128, 76, 112), a2=(88, 52, 88)),
    dict(w0=(212, 194, 222), w1=(180, 160, 198), w2=(138, 118, 162), a0=(92, 152, 128), a1=(62, 114, 106), a2=(42, 78, 86)),
]
P = PAINT


def window(cv, x, y, w, h, v):
    """A window w x h with its top left at x, y: a frame, panes, curtains or a blind, a sill."""
    cv.rect(x - 1, y - 1, x + w, y + h, P["ink"])
    cv.rect(x, y, x + w - 1, y + h - 1, P["t0"])
    cv.rect(x + w - 1, y, x + w - 1, y + h - 1, P["t1"])
    cv.rect(x + 2, y + 2, x + w - 3, y + h - 3, P["g1"])
    for yy in range(y + 2, y + h - 2):
        for xx in range(x + 2, x + w - 2):
            if (xx - x + yy - y) % 14 < 4:
                cv.set(xx, yy, P["g0"])
    if v == 0:                                                      # curtains
        for yy in range(y + 2, y + h - 2):
            k = 4 - min(3, (yy - y) * 4 // h)
            cv.rect(x + 2, yy, x + 1 + k, yy, P["t0"]), cv.rect(x + w - 2 - k, yy, x + w - 3, yy, P["t1"])
    elif v == 1:                                                    # a blind
        for yy in range(y + 2, y + 2 + h // 3):
            cv.rect(x + 2, yy, x + w - 3, yy, P["t1"] if yy % 2 else P["t0"])
    cv.rect(x + w // 2 - 1, y + 2, x + w // 2, y + h - 3, P["t1"])
    cv.rect(x + 2, y + h // 2, x + w - 3, y + h // 2, P["t1"])
    cv.rect(x - 3, y + h, x + w + 2, y + h + 1, P["t0"]), cv.rect(x - 3, y + h + 2, x + w + 2, y + h + 2, P["w2"])


def wall(cv, x0, y0, w, h, band=True):
    for y in range(h):
        for x in range(w):
            c = P["w0"]
            if y % 8 == 7 and (x + (4 if (y // 8) % 2 else 0)) % 16 < 5:
                c = P["w1"]
            cv.set(x0 + x, y0 + y, c)
    if band:
        cv.rect(x0, y0 + h - 1, x0 + w - 1, y0 + h - 1, P["w1"])


def shutters(cv, x, y, w, h):
    for sx in (x - 7, x + w + 2):
        cv.rect(sx, y, sx + 4, y + h - 1, P["a1"]), cv.rect(sx, y, sx, y + h - 1, P["a0"]), cv.rect(sx + 4, y, sx + 4, y + h - 1, P["a2"])
        for yy in range(y + 2, y + h - 1, 3):
            cv.rect(sx + 1, yy, sx + 3, yy, P["a2"])


def flowers(cv, x, y, w):
    cv.rect(x, y, x + w - 1, y + 3, P["a1"]), cv.rect(x, y, x + w - 1, y, P["a0"]), cv.rect(x, y + 3, x + w - 1, y + 3, P["a2"])
    for i in range(0, w - 1, 2):
        cv.rect(x + i, y - 2 + (i // 2) % 2, x + i + 1, y - 1, P["f1"])
        if i % 4 == 0:
            cv.set(x + i, y - 2, P["f0"]), cv.set(x + i + 1, y - 3, P["f0"])


def houses():
    cv = Canvas(HOUSE[1], HOUSE[2])
    for v in range(3):
        for tall in (0, 1):
            x0, y0, h = v * 40, 32 * tall, 64 if tall else 32
            wall(cv, x0, y0, 40, h)
            wx, wy, ww, wh = (x0 + 11, y0 + 10, 18, 38) if tall else (x0 + 11, y0 + 5, 18, 20)
            if tall:                                                # a lintel, a ledge between the floors
                cv.rect(wx - 3, wy - 5, wx + ww + 2, wy - 3, P["t1"]), cv.rect(wx - 3, wy - 5, wx + ww + 2, wy - 5, P["t0"])
                cv.rect(x0, y0 + 62, x0 + 39, y0 + 63, P["w1"])
            window(cv, wx, wy, ww, wh, v)
            if v != 1:
                shutters(cv, wx, wy, ww, wh)
            if v == 2:
                flowers(cv, wx - 1, wy + wh, ww + 2)
    for tall in (0, 1):                                             # the corners: dressed stones
        y0, h = 32 * tall, 64 if tall else 32
        for s in (0, 1):
            x0 = 120 + 8 * s
            wall(cv, x0, y0, 8, h, False)
            for y in range(h):
                long = (y // 8) % 2
                n = 6 if long else 4
                for x in range(n):
                    cv.set(x0 + (7 - x if s else x), y0 + y, P["w2"] if y % 8 == 7 else P["t1"] if s or y % 8 > 4 else P["t0"])
            cv.rect(x0 + 7 * s, y0, x0 + 7 * s, y0 + h - 1, P["ink"])
        rh, ry = (40, 32) if tall else (24, 0)
        for v in range(2):                                          # the roof: tiles, a gutter; the second has a chimney
            x0 = 136 + 40 * v
            top = 12 if tall else 7
            for y in range(top, rh):
                for x in range(40):
                    k = (x + (4 if ((y - top) // 5) % 2 else 0)) % 8
                    c = P["a2"] if (y - top) % 5 == 4 or k == 7 else P["a0"] if (y - top) % 5 == 0 and k < 5 else P["a1"]
                    if y >= rh - 4:
                        c = P["t0"] if y == rh - 4 else P["t1"] if y < rh - 1 else P["w2"]
                    cv.set(x0 + x, ry + y, P["ink"] if y == top else c)
            if v:
                cv.rect(x0 + 13, ry + 1, x0 + 26, ry + top + 6, P["ink"])
                cv.rect(x0 + 14, ry + 3, x0 + 25, ry + top + 5, P["w1"]), cv.rect(x0 + 14, ry + 3, x0 + 16, ry + top + 5, P["w0"])
                cv.rect(x0 + 23, ry + 3, x0 + 25, ry + top + 5, P["w2"]), cv.rect(x0 + 13, ry + 1, x0 + 26, ry + 2, P["s1"])
        for s in (0, 1):                                            # the roof's sloping ends
            x0 = 216 + 8 * s
            top = 12 if tall else 7
            for y in range(top, rh):
                for x in range(8):
                    xx = 7 - x if s else x
                    edge = 7 - (y - top) * 8 // (rh - 4 - top)
                    if y >= rh - 4:
                        cv.set(x0 + xx, ry + y, P["ink"] if x == 0 else P["t0"] if y == rh - 4 else P["t1"] if y < rh - 1 else P["w2"])
                    elif x >= edge:
                        cv.set(x0 + xx, ry + y, P["ink"] if x == edge or y == top else P["a0"] if not s and x == edge + 1 else P["a1"] if (y - top) % 5 != 4 else P["a2"])
    for v in range(3):                                              # the ground floor: a shop, a door, a wide window
        x0, y0 = v * 40, 96
        for y in range(40):
            for x in range(40):
                cv.set(x0 + x, y0 + y, P["s1"] if y % 10 == 9 or (x + (10 if (y // 10) % 2 else 0)) % 20 == 19 else P["s0"])
        cv.rect(x0, y0, x0 + 39, y0 + 1, P["t0"]), cv.rect(x0, y0 + 2, x0 + 39, y0 + 2, P["w2"])
        if v == 1:
            cv.rect(x0 + 10, y0 + 7, x0 + 29, y0 + 39, P["ink"]), cv.rect(x0 + 11, y0 + 8, x0 + 28, y0 + 39, P["t0"])
            cv.rect(x0 + 13, y0 + 10, x0 + 26, y0 + 39, P["a1"]), cv.rect(x0 + 13, y0 + 10, x0 + 14, y0 + 39, P["a0"]), cv.rect(x0 + 25, y0 + 10, x0 + 26, y0 + 39, P["a2"])
            cv.rect(x0 + 16, y0 + 13, x0 + 23, y0 + 21, P["g1"]), cv.rect(x0 + 16, y0 + 13, x0 + 18, y0 + 16, P["g0"])
            cv.rect(x0 + 23, y0 + 27, x0 + 24, y0 + 28, P["t0"])
            cv.rect(x0 + 8, y0 + 37, x0 + 31, y0 + 39, P["s1"]), cv.rect(x0 + 8, y0 + 37, x0 + 31, y0 + 37, P["t1"])
        else:
            cv.rect(x0 + 3, y0 + 9, x0 + 36, y0 + 33, P["ink"]), cv.rect(x0 + 4, y0 + 10, x0 + 35, y0 + 32, P["g1"])
            for y in range(10, 33):
                for x in range(4, 36):
                    if (x + y) % 20 < 5:
                        cv.set(x0 + x, y0 + y, P["g0"])
            cv.rect(x0 + 19, y0 + 10, x0 + 20, y0 + 32, P["t1"]), cv.rect(x0 + 2, y0 + 33, x0 + 37, y0 + 34, P["t0"])
            if v == 0:                                              # its awning, bread and pots behind the glass
                for y in range(5, 15):
                    for x in range(0, 40):
                        if y < 13 or (x % 8) in (2, 3, 4, 5):
                            cv.set(x0 + x, y0 + y, (P["a1"] if (x // 8) % 2 else P["t0"]) if y < 12 else (P["a2"] if (x // 8) % 2 else P["t1"]))
                cv.rect(x0, y0 + 4, x0 + 39, y0 + 4, P["ink"])
                for x in (7, 24, 30):
                    cv.rect(x0 + x, y0 + 27, x0 + x + 3, y0 + 32, P["f0"] if x != 24 else P["f1"]), cv.rect(x0 + x, y0 + 26, x0 + x + 3, y0 + 26, P["t0"])
            else:
                flowers(cv, x0 + 6, y0 + 32, 28)
    for s in (0, 1):
        x0, y0 = 120 + 8 * s, 96
        for y in range(40):
            for x in range(8):
                cv.set(x0 + x, y0 + y, P["s1"] if y % 10 == 9 else P["s0"])
        cv.rect(x0, y0, x0 + 7, y0 + 1, P["t0"]), cv.rect(x0, y0 + 2, x0 + 7, y0 + 2, P["w2"])
        cv.rect(x0 + 7 * s, y0, x0 + 7 * s, y0 + 39, P["ink"])
    return cv


# ---- the street ------------------------------------------------------------------------------------------------------------------------------
PAVE = [(176, 168, 186), (148, 138, 162), (112, 102, 132)]
ROAD = [(84, 78, 108), (70, 64, 94), (56, 50, 78)]
LEAF = [(122, 168, 108), (82, 130, 96), (54, 92, 84)]
TRUNK = [(128, 92, 92), (88, 60, 76)]
LAMP = (255, 232, 150)
S_INK = (40, 30, 60)


def street():
    cv = Canvas(STREET[1], STREET[2])
    rng = random.Random(4)
    for y in range(88):                                             # from stage y 200: the pavement, the kerb, the cobbles
        for x in range(64):
            if y < 14:
                c = PAVE[2] if y == 0 else PAVE[1] if y % 7 == 6 or (x + (8 if y // 7 else 0)) % 16 == 15 else PAVE[0]
            elif y < 18:
                c = PAVE[1] if y < 17 else PAVE[2]
            elif y < 20:
                c = ROAD[2]
            else:
                row = (y - 20) // 6
                k, m = (x + (5 if row % 2 else 0)) % 10, (y - 20) % 6
                c = ROAD[2] if m == 5 or k == 9 else ROAD[0] if m == 0 and 1 < k < 6 and (x // 10 + row * 3) % 4 == 0 else ROAD[1]
            cv.set(x, y, c)
    # a round tree, 72 px, its foot at the bottom of the cell (stage y 200)
    cv.rect(78, 44, 82, 71, TRUNK[0]), cv.rect(82, 44, 83, 71, TRUNK[1])
    for cx, cy, r in ((80, 24, 14.5), (73, 34, 8), (87, 34, 8), (80, 13, 9)):
        for y in range(72):
            for x in range(64, 96):
                d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
                if d < r:
                    n = ((x - 80) * -0.62 + (y - 26) * -0.78) / 16 + rng.uniform(-0.12, 0.12)
                    cv.set(x, y, LEAF[0] if n > 0.45 else LEAF[1] if n > -0.3 else LEAF[2])
    for x in range(96, 112):                                        # the fence
        for y in range(24):
            slat = (x - 96) % 8
            if slat in (1, 2, 3, 4) and y >= 4 + (1 if slat in (1, 4) else 0):
                cv.set(x, y, PAVE[0] if slat < 3 else PAVE[1])
            elif y in (9, 10, 18, 19):
                cv.set(x, y, PAVE[2])
    # the lamp
    cv.rect(119, 16, 120, 71, S_INK), cv.rect(117, 66, 122, 71, S_INK), cv.rect(116, 14, 123, 15, S_INK)
    cv.rect(116, 5, 123, 13, LAMP), cv.rect(115, 3, 124, 4, S_INK), cv.rect(118, 1, 121, 2, S_INK)
    cv.rect(115, 5, 115, 13, S_INK), cv.rect(124, 5, 124, 13, S_INK), cv.rect(118, 7, 119, 10, WHITE)
    return cv


# ---- the town far away ---------------------------------------------------------------------------------------------------------------------------
# its colours in the reference light (evening) and the others (LIGHTS): far roofs, near roofs, clouds (2), stars and moon, windows
LIGHT0 = dict(far=(176, 118, 134), near=(128, 84, 122), c0=(250, 190, 160), c1=(230, 158, 146), star=(255, 240, 200), lit=(255, 214, 120))
LIGHTS = [
    {},
    dict(far=(98, 84, 138), near=(68, 58, 108), c0=(150, 124, 172), c1=(126, 104, 156)),
    dict(far=(50, 60, 112), near=(34, 40, 84), c0=(70, 84, 140), c1=(58, 70, 124)),
    dict(far=(132, 126, 170), near=(96, 92, 142), c0=(248, 208, 206), c1=(220, 176, 190)),
]


def town():
    W, H = TOWN[1], TOWN[2]
    cv = Canvas(W, H)
    rng = random.Random(12)
    L = LIGHT0

    def put(x, y, c):
        cv.set(x % W, y % H, c)

    for i in range(40):                                             # stars, a crescent moon
        put(rng.randint(0, 31) * 8 + 3, rng.randint(-30, 8) * 8 + 4, L["star"])
    for y in range(-14, 15):
        for x in range(-14, 15):
            if math.hypot(x, y) < 13 and math.hypot(x - 6, y - 3) > 11:
                put(104 + x, 24 + y, L["star"]), put(176 + x, -152 + y, L["star"])
    for cx, cy, n in ((40, 62, 4), (190, 30, 5), (60, -40, 5), (200, -84, 4), (100, -152, 5)):
        for i in range(n):
            r = 5 + 3 * min(i, n - 1 - i) + (i * 3 + n) % 3
            for y in range(-r, 1):
                for x in range(-r - 4, r + 5):
                    if (x / (r + 4.0)) ** 2 + (y / float(r)) ** 2 <= 1:
                        put(cx + i * 9 - n * 5 + x, cy + y, L["c0"])
        for x in range(cx - n * 5 - 7, cx + n * 4 + 2):
            put(x, cy + 1, L["c1"]), put(x, cy + 2, L["c1"])
    for c, base, lo, hi, step in ((L["far"], 200, 64, 100, 26), (L["near"], 200, 38, 68, 34)):
        x = 0
        while x < W:                                                # gables, flat roofs, a tower now and then
            w = min(W - x, step + rng.randint(-6, 8))
            if W - x - w < 14:
                w = W - x
            h, kind = rng.randint(lo, hi), rng.randint(0, 3)
            for xx in range(w):
                t = h
                if kind == 0:
                    t += 12 - abs(xx - w // 2) * 12 // max(1, w // 2)
                elif kind == 1:
                    t += 22 - abs(xx - w // 2) * 3 if abs(xx - w // 2) < 7 else 0
                elif kind == 2 and 4 <= xx < 9:
                    t += 7
                for y in range(base - t, base + 8):
                    put(x + xx, y, c)
            if c == L["near"]:
                for wy in range((base - h) // 8 * 8 + 10, base - 14, 8):
                    for wx in range(4 - x % 8 + 4, w - 6, 8):
                        if rng.random() < 0.24:
                            for yy in range(4):
                                put(x + wx, wy + yy, L["lit"]), put(x + wx + 1, wy + yy, L["lit"]), put(x + wx + 2, wy + yy, L["lit"])
            x += w
    return cv


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        assert x + w * frames <= SHEET_W or name == "x", name
        for i in range(frames):
            im.paste(sprite_frame(name, i).image(), (x + i * w, y))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), HOUSE[0]: houses().image(), STREET[0]: street().image(), TOWN[0]: town().image()}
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
