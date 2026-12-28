#!/usr/bin/env python3
"""Bunny Bedlam: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and tile is drawn here with
games/common/tools/house_style.py. The layouts (SPRITES, TILES) are shared with build_assets.py.

Writes, in the art folder (default games/mazeherd/art):
  sprites.png          the bunnies in their pyjamas, the nanny bears, the stars, the signs, the touch buttons' icons
  tiles/garden.png     the garden's 16x16 tiles by day (draw.c turns them to dusk, night and dawn)

    python3 games/mazeherd/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE.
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
SHEET_W, SHEET_H = 256, 120
# name, x, y, w, h, frames, palette group (bunny: OBJ 0, 1, 4, 5 by player; bear: OBJ 6; props: OBJ 2)
SPRITES = [
    ("r_side", 0, 0, 16, 24, 3, "bunny"),       # to the right: stands, two steps
    ("r_down", 48, 0, 16, 24, 3, "bunny"),
    ("r_up", 96, 0, 16, 24, 3, "bunny"),
    ("r_held", 144, 0, 16, 24, 2, "bunny"),     # in a bear's arms, kicking
    ("r_joy", 176, 0, 16, 24, 2, "bunny"),
    ("r_nap", 208, 0, 16, 16, 2, "bunny"),      # only the head: on the cot's pillow
    ("r_face", 0, 24, 16, 16, 2, "bunny"),      # the HUD: awake, asleep
    ("b_side", 0, 40, 32, 32, 3, "bear"),       # to the right: stands, two steps
    ("b_down", 96, 40, 32, 32, 2, "bear"),
    ("b_up", 160, 40, 32, 32, 2, "bear"),
    ("b_blow", 0, 72, 32, 32, 2, "bear"),       # to the right: both arms up, down
    ("b_stamp", 64, 72, 32, 32, 1, "bear"),     # to the camera, arms up: it has seen you
    ("b_run", 96, 72, 32, 32, 2, "bear"),       # the charge, to the right
    ("b_sit", 160, 72, 32, 32, 2, "bear"),      # asleep; dizzy
    ("b_face", 224, 40, 16, 16, 1, "bear"),     # the marker at the screen's edge
    ("star", 32, 24, 16, 16, 2, "props"),
    ("big", 64, 24, 16, 16, 2, "props"),
    ("moon", 96, 24, 16, 16, 1, "props"),
    ("sun", 112, 24, 16, 16, 1, "props"),
    ("hand", 128, 24, 16, 16, 1, "props"),
    ("bed", 144, 24, 16, 16, 1, "props"),
    ("say", 160, 24, 8, 16, 1, "props"),
    ("zed", 168, 24, 8, 8, 1, "props"),
    ("note", 176, 24, 8, 8, 1, "props"),
    ("tip", 184, 24, 8, 8, 2, "props"),         # the marker's point: right, down
    ("fluff", 200, 24, 8, 8, 2, "props"),       # feathers
    ("bit", 176, 32, 8, 8, 1, "props"),         # a splinter
    ("dot", 184, 32, 8, 8, 2, "props"),         # the night's hours: gone, to come
    ("ring", 168, 32, 8, 8, 1, "props"),        # who may be woken: a piece of the ring round the cot
    ("shade", 240, 24, 16, 8, 1, "props"),
    ("shadeb", 208, 24, 32, 8, 1, "props"),
    ("toy", 0, 104, 16, 16, 3, "props"),        # on the kit's touch buttons: pillow, brick, music box
    ("cost", 48, 104, 16, 8, 3, "props"),       # ... and what each costs, in stars
    ("ask", 96, 104, 8, 16, 1, "props"),        # a bear that has lost its way
    ("paw", 104, 104, 8, 8, 2, "props"),         # where the next one is going; red: where one is about to charge
    ("ghost", 120, 104, 16, 16, 1, "props"),     # here a block shuts a gap
]
# the garden's tiles, 16x16 each, in this order: name, palette class
TILES = [("grass%s" % v, "green") for v in "abcd"] + [("pave%s" % v, "green") for v in "ab"] + \
        [("hedge%d" % k, "green") for k in range(16)] + [("rose", "green")] + \
        [("pond%d" % k, "house") for k in range(16)] + [("lily", "house")] + \
        [("home%d" % k, "house") for k in range(18)] + [("cot%d" % k, "house") for k in range(12)] + [("step", "house")] + \
        [("%s%s" % (n, g), "toy") for g in "gp" for n in ("pilla", "pillb", "bricka", "brickb", "brickc", "boxa", "boxb")] + \
        [("%s%s" % (n, g), "toy") for g in "gp" for n in ("pillo", "bricko")]        # they shut nothing: they only lie there

# ---- colours ----------------------------------------------------------------------------------------------------------------
OUT = (34, 22, 56)
WHITE, PINK = (255, 255, 255), (250, 150, 170)
SKIN = [(255, 255, 255), (240, 234, 246), (204, 194, 226), (158, 146, 192)]
PYJ = [(255, 156, 120), (240, 84, 84), (188, 44, 80), (126, 26, 68)]
# players 2 to 4 (build_assets.py)
PLAYERS = [[(160, 214, 255), (80, 156, 242), (44, 96, 200), (30, 54, 136)], [(255, 240, 140), (246, 200, 60), (206, 140, 34), (140, 84, 30)],
           [(190, 244, 160), (104, 204, 104), (44, 146, 92), (22, 88, 74)]]
FUR = [(238, 178, 122), (200, 130, 84), (154, 92, 66), (104, 58, 56)]
SNOUT, GOUT = (255, 230, 194), (48, 24, 40)
CAP = [(188, 170, 255), (132, 112, 232), (92, 72, 184), (60, 44, 130)]       # draw.c: another colour for each level
APRON = [(255, 255, 255), (216, 222, 244)]
P = dict(o=(30, 22, 58), w=(255, 252, 240), y=(255, 236, 124), g=(250, 188, 52), b=(190, 112, 40), r=(242, 82, 88),
         d=(164, 36, 76), l=(120, 214, 120), c=(120, 222, 250), n=(56, 130, 220), v=(48, 58, 130),
         s=(190, 198, 226), k=(118, 122, 164), p=(255, 176, 200), t=(222, 160, 104))
CLASS = {
    # grass 4, hedge 4, paving 3, flowers 3, the line
    "green": [(132, 196, 108), (118, 182, 100), (104, 168, 94), (80, 140, 88), (108, 178, 92), (64, 138, 84), (40, 104, 78), (26, 66, 62),
              (232, 214, 184), (206, 184, 158), (160, 138, 132), (255, 250, 240), (255, 220, 100), (250, 140, 168), (22, 40, 52)],
    # water 3, wood 3, roof 3, a lit window 2, linen 2, the line, grass
    "house": [(150, 224, 246), (92, 180, 228), (58, 132, 198), (226, 164, 106), (182, 114, 78), (120, 68, 64), (240, 122, 104), (204, 76, 86),
              (142, 46, 74), (255, 236, 140), (250, 176, 80), (255, 252, 246), (206, 210, 236), (40, 28, 54), (118, 182, 100)],
    # a pillow 4, three bricks 6, gold, the line, grass, paving, a crack
    "toy": [(255, 255, 255), (226, 230, 250), (172, 180, 222), (130, 176, 250), (255, 128, 120), (206, 58, 82), (255, 226, 110), (236, 162, 50),
            (110, 190, 250), (50, 116, 206), (255, 240, 170), (40, 28, 60), (118, 182, 100), (206, 184, 158), (92, 34, 66)],
}
G, H, T = CLASS["green"], CLASS["house"], CLASS["toy"]


def disc(cv, cx, cy, r, c):
    for y in range(cv.h):
        for x in range(cv.w):
            if math.hypot(x + 0.5 - cx, y + 0.5 - cy) <= r:
                cv.set(x, y, c)


def from_rows(rows, w, out=None):
    cv = Canvas(w, len(rows))
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch != ".":
                cv.set(x, y, P[ch])
    if out:
        cv.outline(P[out])
    return cv


# ---- the bunnies: pyjamas, bare feet, long ears --------------------------------------------------------------------------------------
def ears_side(cv, x, y, back):
    for i, c in ((1, SKIN[2]), (0, SKIN[1])):
        hs.capsule(cv, x - i * 2, y, x - 2 - back - i * 2, y - 6.5 + back * 0.8, 1.5, SKIN, flat=c)
    hs.capsule(cv, x - 0.4, y - 1, x - 2 - back, y - 5 + back * 0.8, 0.6, SKIN, flat=PINK)


def r_side(f):
    cv = Canvas(16, 24)
    dy = (0, -1, 0)[f]
    a, b = ((0, 0), (3, -3), (-2, 2))[f]
    for x, d, c in ((9, b, PYJ[2]), (7, a, PYJ[1])):                    # the legs, the feet
        hs.capsule(cv, x, 18 + dy, x + d * 0.8, 20.4, 1.4, PYJ, flat=c)
        cv.rect(int(x + d * 0.8) - 1, 21, int(x + d * 0.8) + 1, 22, SKIN[1])
    disc(cv, 3.4, 17.6 + dy, 1.8, SKIN[0])                              # the tail
    hs.ellipse(cv, 7.6, 16 + dy, 3.9, 3.9, PYJ)
    ears_side(cv, 8, 7 + dy, 0 if f == 0 else 2.4)
    hs.ellipse(cv, 8.6, 9.6 + dy, 5.2, 4.5, SKIN)
    cv.rect(10, 8 + dy, 11, 10 + dy, OUT), cv.set(10, 8 + dy, WHITE)
    cv.set(13, 10 + dy, PINK), cv.set(12, 12 + dy, PINK), cv.set(8, 11 + dy, PINK), cv.set(9, 11 + dy, PINK)
    hs.capsule(cv, 8, 15 + dy, 10.6 + (a > 0), 16.4 + dy - (f == 1), 1.1, PYJ, flat=PYJ[0])
    cv.outline(OUT)
    return cv


def r_vert(f, up, joy=False):
    cv = Canvas(16, 24)
    s = (0, 1, -1)[f] if not joy else 0
    dy = -1 if s or (joy and f) else 0
    for k in (-1, 1):
        lift = 2 if k == s else 0
        cv.rect(8 + k * 2 - (1 if k < 0 else 1), 18 + dy, 8 + k * 2, 20 - lift, PYJ[2])
        cv.rect(8 + k * 2 - (2 if k < 0 else 1), 21 - lift, 8 + k * 2 + (0 if k < 0 else 1), 22 - lift, SKIN[1])
    hs.ellipse(cv, 8, 16.2 + dy, 4.3, 3.9, PYJ)
    if up:
        disc(cv, 8, 18.4 + dy, 2.0, SKIN[0])
    else:
        for y in (14, 16, 18):
            cv.set(8, y + dy, WHITE)
    for k in (-1, 1):                                                   # the arms
        if joy:
            hs.capsule(cv, 8 + k * 4, 15 + dy, 8 + k * 6.2, 11 + dy + f, 1.1, PYJ, flat=PYJ[0]), cv.set(8 + (6 if k > 0 else -7), 9 + dy + f, SKIN[0])
        else:
            hs.capsule(cv, 8 + k * 4.2, 15 + dy, 8 + k * 4.8, 17.4 + dy - (k == s), 1.0, PYJ, flat=PYJ[0])
    for k in (-1, 1):
        hs.capsule(cv, 8 + k * 2.6, 6 + dy, 8 + k * 3.4, 2.4 + dy, 1.5, SKIN, flat=SKIN[1])
        if not up:
            cv.rect(8 + (2 if k > 0 else -3) + (0 if k < 0 else 0), 3 + dy, 8 + (2 if k > 0 else -3), 5 + dy, PINK)
    hs.ellipse(cv, 8, 9.6 + dy, 5.4, 4.5, SKIN)
    if not up:
        for k in (-1, 1):
            x = 8 + (2 if k > 0 else -4)
            if joy:
                cv.set(x, 9 + dy, OUT), cv.set(x + 1, 9 + dy, OUT), cv.set(x + (1 if k < 0 else 0), 8 + dy, OUT)
            else:
                cv.rect(x, 8 + dy, x + 1, 10 + dy, OUT), cv.set(x, 8 + dy, WHITE)
            cv.set(8 + (4 if k > 0 else -5), 11 + dy, PINK)
        cv.rect(7, 11 + dy, 8, 11 + dy, PINK)
        if joy:
            cv.rect(7, 12 + dy, 8, 13 + dy, PYJ[2])
    cv.outline(OUT)
    return cv


def r_held(f):
    cv = r_vert(1 + f, False)
    for x in (4, 5, 10, 11):                                            # "let me go": eyes shut tight
        for y in (7, 8, 9):
            if cv.get(x, y) in (OUT, WHITE):
                cv.set(x, y, SKIN[1])
    for x, d in ((4, 1), (11, -1)):
        cv.set(x, 7, OUT), cv.set(x + d, 8, OUT), cv.set(x, 9, OUT)
    return cv


def r_nap(f):
    cv = Canvas(16, 16)
    for k in (-1, 1):
        hs.capsule(cv, 8 + k * 2.6, 5, 8 + k * 4.4, 2.6, 1.5, SKIN, flat=SKIN[1])
    hs.ellipse(cv, 8, 9 + f * 0.6, 5.6, 4.6, SKIN)
    for x in (4, 10):
        cv.rect(x, 9, x + 1, 9, OUT)
    cv.rect(7, 10, 8, 10, PINK)
    if f:
        cv.rect(7, 11, 8, 12, OUT)
    cv.outline(OUT)
    return cv


def r_face(f):
    cv = Canvas(16, 16)
    for k in (-1, 1):
        if f:
            hs.capsule(cv, 8 + k * 3, 5, 8 + k * 6, 7, 1.4, SKIN, flat=SKIN[2])
        else:
            hs.capsule(cv, 8 + k * 2.6, 5, 8 + k * 3.2, 2.4, 1.4, SKIN, flat=SKIN[1])
    hs.ellipse(cv, 8, 9, 5.4, 4.5, SKIN if not f else [SKIN[1], SKIN[2], SKIN[2], SKIN[3]])
    for x in (4, 10):
        if f:
            cv.rect(x, 9, x + 1, 9, OUT)
        else:
            cv.rect(x, 7, x + 1, 9, OUT), cv.set(x, 7, WHITE)
    cv.rect(7, 10, 8, 10, PINK)
    cv.rect(4, 13, 11, 14, PYJ[1])
    cv.outline(OUT)
    return cv


# ---- the nanny bears: twice as wide, a nightcap, an apron ------------------------------------------------------------------------------
def cap(cv, x, y, side, droop=0):
    """a nightcap on a head whose top is at y; its tip hangs to one side"""
    hs.ellipse(cv, x, y + 1, 5.6, 3.4, CAP)
    hs.capsule(cv, x, y - 0.6, x + side * 5.6, y - 1.4 + droop, 2.3, CAP)
    hs.capsule(cv, x + side * 5.4, y - 1.2 + droop, x + side * 8.2, y + 2.4 + droop, 1.5, CAP, flat=CAP[1])
    disc(cv, x + side * 8.6, y + 4.6 + droop, 1.9, APRON[0])
    cv.rect(int(x - 6), int(y + 3), int(x + 5), int(y + 4), APRON[0]), cv.rect(int(x - 6), int(y + 5), int(x + 5), int(y + 5), APRON[1])


def bear_head_side(cv, x, y, mouth=0, eye="o"):
    disc(cv, x - 4.4, y - 5.0, 2.7, FUR[1]), disc(cv, x - 4.4, y - 4.8, 1.2, FUR[3])
    hs.ellipse(cv, x, y, 7.2, 6.4, FUR)
    hs.ellipse(cv, x + 5.2, y + 2, 3.9, 3.0, FUR, flat=SNOUT)
    cv.rect(int(x + 7), int(y), int(x + 9), int(y + 1), GOUT)
    if mouth:
        cv.rect(int(x + 4), int(y + 4), int(x + 7), int(y + 5), GOUT)
    else:
        cv.rect(int(x + 4), int(y + 4), int(x + 7), int(y + 4), FUR[3])
    if eye == "o":
        cv.rect(int(x + 2), int(y - 2), int(x + 3), int(y), GOUT), cv.set(int(x + 2), int(y - 2), WHITE)
    cap(cv, x - 1.6, y - 8.4, -1)


def b_side(f, arms=None, run=False):
    cv = Canvas(32, 32)
    dy = 0 if f == 0 else -1
    a = (0, 4, -3)[f]
    for x, d, c in ((18, -a, FUR[2]), (12, a, FUR[1])):                 # the legs
        hs.capsule(cv, x, 24 + dy, x + d, 28, 2.7, FUR, flat=c)
        cv.rect(int(x + d) - 2, 29, int(x + d) + 3, 30, FUR[3])
    lean = 2 if run else 0
    hs.ellipse(cv, 14 + lean * 0.5, 20.4 + dy, 8.6, 7.6, FUR)
    hs.ellipse(cv, 18 + lean, 21.6 + dy, 5.0, 5.8, APRON + APRON, flat=APRON[0])
    cv.rect(14, 26 + dy, 21, 26 + dy, APRON[1]), cv.rect(7, 19 + dy, 13, 19 + dy, APRON[1])
    disc(cv, 5.4, 22 + dy, 2.0, FUR[2])
    bear_head_side(cv, 17 + lean, 12.6 + dy + (2 if run else 0), mouth=run or arms == "up")
    if arms == "up":
        hs.capsule(cv, 14, 18 + dy, 23.4, 8, 2.6, FUR, flat=FUR[1]), disc(cv, 24, 7, 2.8, FUR[0])
    elif arms == "down":
        hs.capsule(cv, 14, 18 + dy, 25.6, 20, 2.6, FUR, flat=FUR[1]), disc(cv, 26.6, 20.4, 2.8, FUR[0])
    elif run:
        hs.capsule(cv, 14, 19 + dy, 25, 19 + dy + (2 if f == 1 else -1), 2.5, FUR, flat=FUR[1]), disc(cv, 26, 19 + dy + (2 if f == 1 else -1), 2.6, FUR[0])
    else:
        hs.capsule(cv, 13, 18 + dy, 15 - a * 0.5, 23 + dy, 2.4, FUR, flat=FUR[1]), disc(cv, 15.4 - a * 0.5, 23.8 + dy, 2.2, FUR[0])
    cv.outline(GOUT)
    return cv


def b_vert(f, up, stamp=False):
    cv = Canvas(32, 32)
    s = 1 if f else -1
    for k in (-1, 1):                                                   # the legs
        lift = 2 if k == s else 0
        hs.capsule(cv, 16 + k * 4.6, 24, 16 + k * 4.8, 27.4 - lift, 2.8, FUR, flat=FUR[1 if k < 0 else 2])
        cv.rect(16 + k * 5 - 3, 29 - lift, 16 + k * 5 + 2, 30 - lift, FUR[3])
    hs.ellipse(cv, 16, 20.6, 9.8, 7.6, FUR)
    if up:
        cv.rect(8, 19, 23, 20, APRON[1]), cv.rect(14, 18, 17, 21, APRON[0]), cv.rect(12, 21, 13, 24, APRON[0]), cv.rect(18, 21, 19, 24, APRON[0])
        disc(cv, 16, 26, 2.0, FUR[2])
    else:
        hs.ellipse(cv, 16, 21.8, 6.6, 6.0, APRON + APRON, flat=APRON[0])
        cv.rect(12, 26, 19, 26, APRON[1]), cv.rect(13, 21, 18, 21, APRON[1])
    for k in (-1, 1):                                                   # the arms
        if stamp:
            hs.capsule(cv, 16 + k * 8.6, 18, 16 + k * 12.4, 10, 2.5, FUR, flat=FUR[1]), disc(cv, 16 + k * 12.6, 8.4, 2.6, FUR[0])
        else:
            y = 23 + (1 if k == s else -1)
            hs.capsule(cv, 16 + k * 9, 18, 16 + k * 10.8, y, 2.4, FUR, flat=FUR[1]), disc(cv, 16 + k * 10.8, y + 1, 2.2, FUR[0])
    for k in (-1, 1):
        disc(cv, 16 + k * 6.6, 8, 2.8, FUR[1])
        if not up:
            disc(cv, 16 + k * 6.6, 8.2, 1.3, FUR[3])
    hs.ellipse(cv, 16, 12.6, 7.9, 6.5, FUR)
    if not up:
        hs.ellipse(cv, 16, 15, 4.2, 3.2, FUR, flat=SNOUT)
        cv.rect(14, 13, 17, 14, GOUT)
        for k in (-1, 1):
            x = 16 + (3 if k > 0 else -5)
            cv.rect(x, 10, x + 1, 12, GOUT), cv.set(x, 10, WHITE)
            if stamp:
                cv.set(x + (0 if k > 0 else 1), 9, GOUT), cv.set(x + (1 if k > 0 else 0), 8, GOUT)
        if stamp:
            cv.rect(14, 16, 17, 17, GOUT)
        else:
            cv.rect(15, 16, 16, 16, FUR[3])
    cap(cv, 16, 4, 1 if not up else -1)
    cv.outline(GOUT)
    return cv


def b_sit(f):
    """asleep on its behind; dizzy (its eyes two crosses)"""
    cv = Canvas(32, 32)
    for k in (-1, 1):
        hs.capsule(cv, 16 + k * 5, 26, 16 + k * 10, 27.6, 2.8, FUR, flat=FUR[1]), disc(cv, 16 + k * 11.4, 27, 2.8, FUR[0])
        disc(cv, 16 + k * 11.4, 27, 1.3, FUR[3])
    hs.ellipse(cv, 16, 22, 9.6, 7.4, FUR)
    hs.ellipse(cv, 16, 23.4, 6.4, 5.4, APRON + APRON, flat=APRON[0])
    for k in (-1, 1):
        hs.capsule(cv, 16 + k * 8.4, 20, 16 + k * 9.4, 25, 2.3, FUR, flat=FUR[1])
        disc(cv, 16 + k * 6.6, 10, 2.8, FUR[1]), disc(cv, 16 + k * 6.6, 10.2, 1.3, FUR[3])
    hs.ellipse(cv, 16, 14.6, 7.9, 6.5, FUR)
    hs.ellipse(cv, 16, 17.2, 4.2, 3.0, FUR, flat=SNOUT)
    cv.rect(14, 15, 17, 16, GOUT)
    for x in (11, 19):
        if f:
            for d in (0, 1, 2):
                cv.set(x - (0 if x < 16 else 1) + d, 12 + d, GOUT), cv.set(x - (0 if x < 16 else 1) + 2 - d, 12 + d, GOUT)
        else:
            cv.rect(x, 14, x + 2 - (x > 16), 14, GOUT)
    if f:
        cv.rect(15, 18, 16, 19, GOUT)
    cap(cv, 16, 6, 1, 1)
    cv.outline(GOUT)
    return cv


def b_face(_f):
    cv = Canvas(16, 16)
    for k in (-1, 1):
        disc(cv, 8 + k * 4.8, 4.6, 2.2, FUR[1])
    hs.ellipse(cv, 8, 9, 6.4, 5.4, FUR)
    hs.ellipse(cv, 8, 11.2, 3.4, 2.4, FUR, flat=SNOUT)
    cv.rect(7, 9, 8, 10, GOUT), cv.rect(4, 7, 5, 8, GOUT), cv.rect(10, 7, 11, 8, GOUT)
    cv.rect(4, 2, 11, 3, CAP[1]), cv.rect(5, 1, 10, 1, CAP[0]), cv.rect(3, 4, 12, 4, APRON[0])
    cv.outline(GOUT)
    return cv


# ---- the props ----------------------------------------------------------------------------------------------------------------
def star_shape(cv, cx, cy, r, c, hi, squeeze=1.0):
    pts = []
    for i in range(10):
        a, q = -math.pi / 2 + i * math.pi / 5, r if i % 2 == 0 else r * 0.52
        pts.append((cx + math.cos(a) * q * squeeze, cy + math.sin(a) * q))
    for y in range(cv.h):
        for x in range(cv.w):
            inside, px, py = False, x + 0.5, y + 0.5
            for i in range(10):
                (ax, ay), (bx, by) = pts[i], pts[i - 1]
                if (ay > py) != (by > py) and px < (bx - ax) * (py - ay) / (by - ay) + ax:
                    inside = not inside
            if inside:
                cv.set(x, y, hi if px + py < cx + cy - 1 else c)


def star(f):
    cv = Canvas(16, 16)
    star_shape(cv, 8, 8.4, 6.2, P["g"], P["y"], 1.0 if f == 0 else 0.72)
    cv.outline(P["o"])
    return cv


def big(f):
    cv = Canvas(16, 16)
    star_shape(cv, 8, 8.6, 7.6, P["c"] if f else P["y"], P["w"])
    cv.outline(P["o"])
    return cv


def moon(_f):
    cv = Canvas(16, 16)
    disc(cv, 8, 8, 6.4, P["y"])
    for y in range(16):
        for x in range(16):
            if math.hypot(x + 0.5 - 11, y + 0.5 - 6.4) <= 5.2:
                cv.p[y][x] = None
    cv.outline(P["o"])
    return cv


def sun(_f):
    cv = Canvas(16, 16)
    for i in range(8):
        a = i * math.pi / 4
        hs.capsule(cv, 8, 8, 8 + math.cos(a) * 6.4, 8 + math.sin(a) * 6.4, 0.8, FUR, flat=P["g"])
    disc(cv, 8, 8, 4.4, P["y"]), disc(cv, 7, 7, 1.8, P["w"])
    cv.outline(P["o"])
    return cv


def hand(_f):
    return from_rows(["................", "....ww..........", "...wwww.........", "...wwww.........", "...wwww.........", "...wwwwww.......", "...wwwwwwwww....",
                      ".wwwwwwwwwwww...", "wwwwwwwwwwwwww..", "wwwwwwwwwwwwww..", ".wwwwwwwwwwwww..", "..wwwwwwwwwwww..", "...wwwwwwwwww...", "....ssssssss....", "....nnnnnnnn....",
                      "................"], 16, "o")


def bed(_f):
    cv = Canvas(16, 16)
    cv.rect(1, 3, 2, 13, P["t"]), cv.rect(13, 6, 14, 13, P["t"]), cv.rect(1, 10, 14, 11, P["b"])
    cv.rect(3, 6, 6, 9, P["w"]), cv.rect(6, 7, 13, 10, P["r"]), cv.rect(6, 7, 13, 7, P["p"])
    cv.outline(P["o"])
    return cv


def say(_f):
    return from_rows(["........", "..rrr...", ".rrrrr..", ".rrrrr..", ".rrrrr..", "..rrr...", "..rrr...", "..rrr...", "...r....", "........", "..ddd...", "..ddd...", "........", "........", "........",
                      "........"], 8, "w")


def ask(_f):
    return from_rows(["........", "..yyyy..", ".yyyyyy.", ".yy..yy.", ".....yy.", "....yyy.", "...yyy..", "...yy...", "...gg...", "........", "...yy...", "...gg...", "........", "........", "........",
                      "........"], 8, "o")


def ghost(_f):
    cv = Canvas(16, 16)
    for k in range(3, 13):
        if k not in (7, 8):
            for x, y in ((k, 2), (k, 13), (2, k), (13, k)):
                cv.set(x, y, P["w"])
    for x, y in ((8, 6), (7, 7), (8, 7), (9, 7), (8, 8)):
        cv.set(x - 1, y, P["y"])
    return cv


def small(name, f):
    if name == "paw":
        rows = ["........", "...ss...", ".s.ss.s.", ".s....s.", "...ss...", "..ssss..", "..ssss..", "........"]
        return from_rows([r.replace("s", "r") for r in rows] if f else rows, 8, "d" if f else None)
    if name == "zed":
        return from_rows(["........", ".wwwww..", "....ww..", "...ww...", "..ww....", ".wwwww..", "........", "........"], 8, "v")
    if name == "note":
        return from_rows(["........", "...yy...", "...yyy..", "...y.y..", "...y....", ".yyy....", ".yyy....", "........"], 8, "o")
    if name == "tip":
        return from_rows([["w.......", "www.....", "wwwww...", "wwwwww..", "wwwww...", "www.....", "w.......", "........"],
                          ["wwwwwww.", ".wwwww..", ".wwwww..", "..www...", "..www...", "...w....", "........", "........"]][f], 8)
    if name == "fluff":
        return from_rows([["........", "....ww..", "...www..", "..wws...", ".wws....", ".ws.....", "s.......", "........"],
                          ["........", ".ww.....", ".www....", "..sww...", "...sw...", "....s...", "........", "........"]][f], 8)
    if name == "bit":
        return from_rows(["........", "..rr....", ".rrrg...", ".ggnn...", "..nnn...", "...n....", "........", "........"], 8)
    if name == "dot":
        return from_rows([["........", "........", "...yy...", "..yyyy..", "..yggy..", "...gg...", "........", "........"],
                          ["........", "........", "...kk...", "..kkkk..", "..kkkk..", "...kk...", "........", "........"]][f], 8, "o")
    return from_rows(["........", "...yy...", "..yyyy..", ".yywwyy.", ".yywwyy.", "..yyyy..", "...yy...", "........"], 8)          # ring


def shadeb(_f):
    cv = Canvas(32, 8)
    hs.ellipse(cv, 16, 4, 12.6, 3.4, [P["o"]] * 4, flat=P["o"])
    return cv


def shade(_f):
    cv = Canvas(16, 8)
    hs.ellipse(cv, 8, 4, 6.0, 2.8, [P["o"]] * 4, flat=P["o"])
    return cv


def cost(f):
    """a star and a number"""
    digits = {"1": ["ww", ".w", ".w", ".w", ".w"], "4": ["w.w", "w.w", "www", "..w", "..w"], "0": ["www", "w.w", "w.w", "w.w", "www"]}
    cv, n = Canvas(16, 8), ("1", "4", "10")[f]
    at = (4, 3, 2)[f]
    for j, row in enumerate(["..y..", "yyyyy", ".yyy.", ".ggg.", ".g.g."]):
        for i, c in enumerate(row):
            if c != ".":
                cv.set(at + i, 1 + j, P[c])
    at += 6
    for ch in n:
        for j, row in enumerate(digits[ch]):
            for i, c in enumerate(row):
                if c == "w":
                    cv.set(at + i, 1 + j, P["w"])
        at += len(digits[ch][0]) + 1
    cv.outline(P["o"])
    return cv


def cushion(cv, cx, cy, a, b, ramp3, line):
    """a pillow: its sides drawn in a little, a seam all round"""
    for y in range(cv.h):
        for x in range(cv.w):
            u, v = (x + 0.5 - cx) / a, (y + 0.5 - cy) / b
            ex, ey = abs(u) / (0.84 + 0.16 * v * v), abs(v) / (0.80 + 0.20 * u * u)
            if ex <= 1 and ey <= 1 and abs(u) + abs(v) < 1.86:
                k = u * 0.55 + v * 0.85
                cv.set(x, y, line if 0.74 < max(ex, ey) < 0.74 + 1.35 / b else ramp3[0 if k < 0.25 else 1 if k < 0.95 else 2])


def toy(f):
    """what a button builds: a pillow, three bricks, a music box with its crank"""
    q = Canvas(16, 16)
    if f == 0:
        cushion(q, 8, 8.5, 6.9, 5.4, [P["w"], P["w"], P["s"]], P["p"])
    elif f == 1:
        q.rect(5, 3, 10, 7, P["y"]), q.rect(5, 7, 10, 7, P["g"])
        q.rect(1, 8, 7, 13, P["r"]), q.rect(1, 12, 7, 13, P["d"]), q.rect(8, 8, 14, 13, P["n"]), q.rect(8, 12, 14, 13, P["v"])
    else:
        q.rect(2, 8, 12, 14, P["t"]), q.rect(2, 13, 12, 14, P["b"]), q.rect(1, 6, 13, 8, P["b"]), q.rect(6, 9, 8, 11, P["y"])
        q.rect(7, 2, 7, 5, P["s"]), q.rect(7, 2, 11, 2, P["s"]), q.rect(11, 1, 12, 3, P["r"])
    q.outline(P["o"])
    return q


def sprite_frame(name, f):
    fn = {"r_side": r_side, "r_down": lambda i: r_vert(i, False), "r_up": lambda i: r_vert(i, True), "r_held": r_held, "r_joy": lambda i: r_vert(i, False, True),
          "r_nap": r_nap, "r_face": r_face, "b_side": b_side, "b_down": lambda i: b_vert(i, False), "b_up": lambda i: b_vert(i, True),
          "b_blow": lambda i: b_side(0, "down" if i else "up"), "b_stamp": lambda i: b_vert(0, False, True), "b_run": lambda i: b_side(1 + i, None, True),
          "b_sit": b_sit, "b_face": b_face, "star": star, "big": big, "moon": moon, "sun": sun, "hand": hand, "bed": bed, "say": say, "ask": ask, "ghost": ghost, "shade": shade, "shadeb": shadeb,
          "toy": toy, "cost": cost}.get(name)
    return fn(f) if fn else small(name, f)


# ---- the garden's tiles ------------------------------------------------------------------------------------------------------------------
def grass(cv, v):
    cv.rect(0, 0, 15, 15, G[1])
    tufts = {"a": (), "b": ((3, 4), (11, 11)), "c": ((9, 3), (4, 12)), "d": ((12, 5),)}[v]
    for x, y in tufts:
        cv.set(x, y, G[0]), cv.set(x + 2, y, G[0]), cv.set(x + 1, y + 1, G[2]), cv.set(x, y + 1, G[2]), cv.set(x + 2, y + 1, G[2])
    if v == "d":                                                        # a daisy
        cv.set(5, 9, G[11]), cv.set(4, 10, G[11]), cv.set(6, 10, G[11]), cv.set(5, 11, G[11]), cv.set(5, 10, G[12])


def pave(cv, v):
    cv.rect(0, 0, 15, 15, G[9])
    odd = v == "b"
    for y0 in (0, 8):
        cv.rect(0, y0 + 7, 15, y0 + 7, G[10])
        x = (4 if (y0 == 0) != odd else 12)
        cv.rect(x, y0, x, y0 + 6, G[10]), cv.rect(0, y0, 15, y0, G[8]), cv.set(x, y0, G[10])
        cv.rect((x + 1) % 16, y0 + 1, (x + 1) % 16, y0 + 5, G[8])


def hedge(cv, k):
    """clipped, seen from above and a little from the front; bits: an open side at the top, right, bottom, left"""
    cv.rect(0, 0, 15, 15, G[5])
    for y in range(16):
        for x in range(16):
            q = (x * 7 + y * 5 + x * y) % 11
            if q in (0, 5):
                cv.set(x, y, G[4])
            elif q in (3,):
                cv.set(x, y, G[6])
    if k & 4:                                                           # its front
        cv.rect(0, 8, 15, 15, G[6])
        for x in range(0, 16):
            if (x * 5) % 7 < 3:
                cv.set(x, 8 + (x * 3) % 4, G[5])
            if (x * 3) % 5 == 0:
                cv.rect(x, 11, x, 14, G[7])
        cv.rect(0, 14, 15, 14, G[7]), cv.rect(0, 15, 15, 15, G[3])
        for x in range(16):
            if x % 4 != 3:
                cv.set(x, 7, G[4])
    if k & 1:
        cv.rect(0, 0, 15, 0, G[14]), cv.rect(0, 1, 15, 1, G[4])
    if k & 8:
        cv.rect(0, 0, 0, 14, G[14]), cv.rect(1, 1 if k & 1 else 0, 1, 7 if k & 4 else 15, G[4])
    if k & 2:
        cv.rect(15, 0, 15, 14, G[14]), cv.rect(14, 1 if k & 1 else 0, 14, 13 if k & 4 else 15, G[6])
    grass_c = G[1]
    for bit, x, y in ((1 | 8, 0, 0), (1 | 2, 15, 0)):
        if k & bit == bit:
            cv.set(x, y, grass_c)


def pond(cv, k):
    cv.rect(0, 0, 15, 15, H[1])
    for x, y, n in ((3, 4, 4), (9, 11, 4)):
        cv.rect(x, y, x + n, y, H[0])
    if k & 1:
        cv.rect(0, 0, 15, 1, H[14]), cv.rect(0, 2, 15, 3, H[4]), cv.rect(0, 4, 15, 5, H[2])
    if k & 8:
        cv.rect(0, 0, 1, 15, H[14]), cv.rect(2, 2 if k & 1 else 0, 3, 15, H[4])
    if k & 2:
        cv.rect(14, 0, 15, 15, H[14]), cv.rect(12, 2 if k & 1 else 0, 13, 15, H[4])
    if k & 4:
        cv.rect(0, 14, 15, 15, H[14]), cv.rect(2 if k & 8 else 0, 12, 13 if k & 2 else 15, 13, H[3])
    for bit, xs, ys in ((9, (2, 3), (2, 3)), (3, (12, 13), (2, 3)), (12, (2, 3), (12, 13)), (6, (12, 13), (12, 13))):
        if k & bit == bit:
            cv.set(xs[0 if xs[0] == 2 else 1], ys[0 if ys[0] == 2 else 1], H[14])


def home():
    """the bears' house, 96 x 48: a big roof, two lit windows, a wide door"""
    cv = Canvas(96, 48)
    cv.rect(0, 0, 95, 47, H[14])
    for y in range(0, 26):
        w = 47 if y > 3 else 43 + y
        cv.rect(48 - w, y, 47 + w, y, H[7])
    for y in range(4, 26, 5):
        cv.rect(1, y, 94, y, H[8]), cv.rect(1, y + 1, 94, y + 1, H[6])
        for x in range(4 + (y // 5 % 2) * 4, 94, 8):
            cv.rect(x, y + 1, x, y + 4, H[8])
    cv.rect(0, 25, 95, 26, H[13])
    cv.rect(3, 27, 92, 47, H[11]), cv.rect(3, 27, 92, 29, H[12]), cv.rect(3, 45, 92, 47, H[12])
    for x in (3, 91):
        cv.rect(x, 27, x + 1, 47, H[4])
    for x in (12, 68):                                                  # the windows
        cv.rect(x - 1, 31, x + 16, 42, H[5]), cv.rect(x, 32, x + 15, 41, H[9]), cv.rect(x, 38, x + 15, 41, H[10]), cv.rect(x + 7, 32, x + 8, 41, H[5]), cv.rect(x, 36, x + 15, 36, H[5])
    cv.rect(32, 28, 63, 47, H[13]), cv.rect(34, 30, 61, 47, H[4]), cv.rect(47, 30, 48, 47, H[5]), cv.rect(34, 30, 61, 31, H[3])
    for x in (37, 51):
        cv.rect(x, 33, x + 7, 38, H[9]), cv.rect(x, 37, x + 7, 38, H[10])
    cv.rect(44, 40, 45, 41, H[9]), cv.rect(50, 40, 51, 41, H[9])
    cv.rect(70, 0, 79, 3, H[5]), cv.rect(71, 0, 78, 4, H[4])
    return cv


def cot():
    """the big cot, 64 x 48: a wooden frame, one long pillow, a quilt"""
    cv = Canvas(64, 48)
    cv.rect(0, 0, 63, 47, H[14])
    cv.rect(1, 1, 62, 46, H[13])
    cv.rect(2, 2, 61, 45, H[4]), cv.rect(2, 2, 61, 3, H[3])
    cv.rect(2, 9, 61, 10, H[5])
    for x in range(8, 58, 8):
        cv.rect(x, 4, x + 1, 9, H[5])
    cv.rect(4, 11, 59, 40, H[11])
    cv.rect(5, 12, 58, 22, H[11]), cv.rect(5, 22, 58, 23, H[12])
    for x in (18, 32, 46):
        cv.rect(x, 13, x, 21, H[12])
    for y in range(26, 41):                                             # the quilt
        for x in range(4, 60):
            q = ((x - 4) // 8 + (y - 26) // 8) % 3
            cv.set(x, y, [H[6], H[0], H[9]][q])
    cv.rect(4, 25, 59, 26, H[11]), cv.rect(4, 27, 59, 27, H[12])
    cv.rect(2, 40, 61, 45, H[4]), cv.rect(2, 40, 61, 41, H[3]), cv.rect(2, 45, 61, 45, H[5])
    for x in (0, 60):                                                   # the posts
        cv.rect(x, 0, x + 3, 47, H[13]), cv.rect(x + 1, 1, x + 2, 45, H[3])
    return cv


def pill(cv, hurt):
    q = Canvas(16, 16)
    cushion(q, 8, 8, 7, 6.4, [T[0], T[1], T[2]], T[3])
    if hurt:                                                            # torn, feathers out
        for x, y in ((6, 6), (7, 7), (8, 6), (9, 8), (10, 7), (7, 9), (8, 10)):
            q.set(x, y, T[11])
        for x, y in ((5, 5), (10, 5), (11, 9), (6, 11)):
            q.set(x, y, T[10])
    q.outline(T[11])
    cv.paste(q, 0, 0)


def pill_loose(cv):
    """thrown down: flat, on one corner"""
    q = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            u, v = x + 0.5 - 8, y + 0.5 - 8.5
            a, b = (u * 0.88 + v * 0.48) / 6.4, (v * 0.88 - u * 0.48) / 4.0
            if abs(a) ** 3 + abs(b) ** 3 <= 1:
                q.set(x, y, T[1] if b < 0.3 else T[2])
    q.outline(T[11])
    cv.paste(q, 0, 0)


def brick_loose(cv):
    """three bricks that nobody put together"""
    for x, y, a, b in ((1, 2, 4, 5), (9, 4, 8, 9), (4, 10, 6, 7)):
        cv.rect(x, y - 1, x + 5, y + 4, T[11]), cv.rect(x - 1, y, x + 6, y + 3, T[11])
        cv.rect(x, y, x + 5, y + 2, T[a]), cv.rect(x, y + 3, x + 5, y + 3, T[b])


def toy_brick(cv, hurt):
    cv.rect(0, 1, 15, 15, T[11])
    cv.rect(1, 8, 7, 12, T[4]), cv.rect(1, 13, 7, 14, T[5]), cv.rect(8, 8, 14, 12, T[8]), cv.rect(8, 13, 14, 14, T[9])
    cv.rect(4, 1, 11, 5, T[6]), cv.rect(4, 6, 11, 7, T[7]), cv.rect(1, 3, 3, 7, T[4]), cv.rect(12, 3, 14, 7, T[8])
    cv.rect(3, 1, 3, 7, T[11]), cv.rect(12, 1, 12, 7, T[11]), cv.rect(1, 7, 14, 7, T[11]), cv.rect(7, 8, 8, 14, T[11])
    cv.set(1, 8, T[0]), cv.set(9, 8, T[0]), cv.set(4, 1, T[0]), cv.set(5, 1, T[0])
    if hurt:
        for x, y in ((3, 9), (4, 10), (3, 11), (4, 12), (10, 2), (9, 3), (9, 4), (8, 5)):
            cv.set(x, y, T[14])
    if hurt > 1:
        for x, y in ((11, 8), (12, 9), (11, 10), (12, 11), (11, 12), (5, 2), (6, 3), (5, 4), (13, 13), (13, 12), (14, 11), (1, 13), (2, 12)):
            cv.set(x, y, T[14])
        cv.rect(12, 1, 14, 4, T[12]), cv.rect(1, 13, 2, 14, T[12])


def music_box(cv, up):
    cv.rect(1, 5, 14, 15, T[11]), cv.rect(2, 8, 13, 14, T[7]), cv.rect(2, 13, 13, 14, T[5]), cv.rect(2, 6, 13, 7, T[6])
    cv.rect(6, 9, 9, 12, T[10]), cv.rect(7, 10, 8, 11, T[5])
    y = 0 if up else 1
    cv.rect(5, y, 10, y + 5, T[11]), cv.rect(6, y + 1, 9, y + 4, T[8]), cv.rect(6, y + 1, 7, y + 2, T[0])        # a little dancer
    cv.rect(14, 9, 15, 10, T[10])


HOME, COT = None, None


def tile(name, _cls):
    global HOME, COT
    cv = Canvas(16, 16)
    if name[:5] == "grass":
        grass(cv, name[5])
    elif name[:4] == "pave":
        pave(cv, name[4])
    elif name[:5] == "hedge":
        hedge(cv, int(name[5:]))
    elif name == "rose":
        hedge(cv, 0)
        for x, y in ((4, 5), (11, 10)):
            cv.rect(x - 1, y, x + 1, y, G[13]), cv.rect(x, y - 1, x, y + 1, G[13]), cv.set(x, y, G[12])
    elif name[:4] == "pond":
        pond(cv, int(name[4:]))
    elif name == "lily":
        pond(cv, 0)
        hs.ellipse(cv, 7.6, 8.6, 5, 3.6, [H[14]] * 4, flat=H[14]), cv.rect(8, 6, 11, 8, H[1]), cv.rect(5, 7, 6, 8, H[11]), cv.set(5, 6, H[6]), cv.set(4, 8, H[6])
    elif name == "step":
        cv.rect(0, 0, 15, 15, H[12])
        cv.rect(0, 15, 15, 15, H[3]), cv.rect(15, 0, 15, 15, H[3]), cv.rect(0, 0, 14, 0, H[11])
    elif name[:4] == "home" or name[:3] == "cot":
        HOME, COT = HOME or home(), COT or cot()
        big_, n, cols = (HOME, int(name[4:]), 6) if name[0] == "h" else (COT, int(name[3:]), 4)
        for y in range(16):
            for x in range(16):
                cv.set(x, y, big_.get(n % cols * 16 + x, n // cols * 16 + y))
    else:
        cv.rect(0, 0, 15, 15, T[13] if name[-1] == "p" else T[12])
        n = name[:-1]
        if n == "pillo":
            pill_loose(cv)
        elif n == "bricko":
            brick_loose(cv)
        elif n[:4] == "pill":
            pill(cv, n[4] == "b")
        elif n[:5] == "brick":
            toy_brick(cv, "abc".index(n[5]))
        else:
            music_box(cv, n[3] == "b")
    return cv


TILE_COLS = 12


def build_tiles():
    im = Image.new("RGB", (TILE_COLS * 16, (len(TILES) + TILE_COLS - 1) // TILE_COLS * 16), hs.MAGENTA)
    for i, (n, c) in enumerate(TILES):
        im.paste(tile(n, c).image(), (i % TILE_COLS * 16, i // TILE_COLS * 16))
    return im


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            fr = sprite_frame(name, i)
            assert fr.w == w and fr.h == h, (name, fr.w, fr.h)
            im.paste(fr.image(), (x + i * w, y))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), "tiles/garden.png": build_tiles()}
    for f, im in files.items():
        im.save(os.path.join(out, f))
        if preview:
            os.makedirs(os.path.join(ROOT, "build", "preview"), exist_ok=True)
            im.resize((im.width * 5, im.height * 5), Image.NEAREST).save(os.path.join(ROOT, "build", "preview", os.path.basename(f)))
    return sorted(files)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(GAME, "art"))
    ap.add_argument("--preview", action="store_true", help="also write 5x previews in build/preview")
    a = ap.parse_args(argv)
    for f in write_all(a.out, a.preview):
        print("wrote %s/%s" % (a.out, f))


if __name__ == "__main__":
    main()
