#!/usr/bin/env python3
"""Meerkat Freeze: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and panorama is drawn here with
games/common/tools/house_style.py. The sheet layouts (SPRITES, BIRDS) are shared with build_assets.py.

Writes, in the art folder (default games/meerkatfreeze/art):
  sprites.png          the meerkat, the beetles, the grass, the ants, the melon, the sun, the signs
  birds.png            the four watchers, 9 pictures each
  tiles/ground.png     the savanna, a period of 256 px, from stage line 104 (hills, plain, path, the earth and its burrows)
  tiles/perch.png      the dead tree and the termite mound the birds sit on

    python3 games/meerkatfreeze/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/meerkatfreeze/LICENSE.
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
# name, x, y, w, h, frames, palette group (hero: OBJ 0, players 2-4 = OBJ 1, 4, 5; props: OBJ 2)
SPRITES = [
    ("hero_run", 0, 0, 32, 32, 4, "hero"),
    ("hero_slide", 128, 0, 32, 32, 1, "hero"),
    ("hero_stand", 160, 0, 32, 32, 2, "hero"),
    ("hero_still", 0, 32, 32, 32, 1, "hero"),        # arms down, at ease: nobody moves here
    ("hero_hop", 96, 32, 32, 32, 2, "hero"),
    ("hero_seen", 160, 32, 32, 32, 2, "hero"),
    ("hero_peek", 0, 64, 32, 32, 2, "hero"),
    ("hero_cheer", 64, 64, 32, 32, 2, "hero"),
    ("hero_sleep", 128, 64, 32, 32, 2, "hero"),
    ("hero_icon", 224, 0, 16, 16, 1, "hero"),        # the title's player slots, the score, the results
    ("beetle", 0, 96, 16, 16, 2, "props"),
    ("goldbug", 32, 96, 16, 16, 2, "props"),
    ("melon", 64, 96, 32, 32, 2, "props"),           # whole, eaten
    ("hole", 128, 96, 32, 16, 1, "props"),
    ("tuft", 160, 96, 32, 24, 2, "props"),           # the high grass, two shapes
    ("ants", 0, 128, 40, 16, 2, "props"),
    ("puff", 80, 128, 8, 8, 3, "props"),
    ("sweat", 104, 128, 8, 8, 1, "props"),
    ("zz", 112, 128, 8, 8, 1, "props"),
    ("num", 0, 144, 8, 16, 13, "props"),             # + 0 .. 9 (the points), a red x 2
    ("maybe", 128, 128, 16, 16, 1, "props"),         # the gold "?"
    ("sure", 144, 128, 16, 16, 1, "props"),          # the red "!"
    ("sun", 160, 128, 32, 32, 1, "props"),
    ("hand", 192, 128, 24, 24, 2, "props"),          # up, pressed
    ("bigz", 192, 160, 16, 16, 1, "props"),
    ("sign", 104, 144, 24, 24, 1, "props"),
    ("digger", 0, 160, 16, 16, 2, "props"),          # the molehill that runs home
    ("shadow", 32, 160, 24, 8, 1, "props"),
    ("tick", 64, 160, 8, 8, 1, "props"),             # the hornbill's knocks
    ("gauge", 0, 184, 8, 8, 18, "props"),            # the daylight left: a cell with 0 .. 8 px of gold, then of red
    ("gauge_end", 144, 184, 8, 8, 1, "props"),
    ("knob", 160, 176, 16, 16, 1, "props"),          # the small sun on it, on its way to the moon
    ("moon", 176, 176, 16, 16, 1, "props"),
]
# the watchers: 48x48, one row a bird (game.h WK_*): asleep 2 (it breathes), an eye open, the eyes half open, the look 2 (left,
# right), off it flies; then, only for who was seen: the glare, the screech
BIRDS = ["eagle", "hornbill", "vulture", "owl"]
BIRD_POSES = 9
GROUND = ("tiles/ground.png", 256, 256)              # y 0 = stage line 104
GROUND_TOP = 104
PERCH = ("tiles/perch.png", 160, 240)                # the tree at x 0 .. 95, the mound at 96 .. 159; y 0 = stage line -88
PERCH_TOP = -88

# ---- the colours ---------------------------------------------------------------------------------------------------------
OUT = (44, 22, 40)                                                              # the meerkat's outline
FUR = [(255, 214, 142), (236, 164, 88), (196, 116, 58), (136, 74, 48)]
BELLY = [(255, 244, 214), (246, 222, 176)]
MASK = (70, 38, 50)                                                             # round the eyes, the ears, the tail's tip
RED = [(255, 142, 104), (232, 64, 52), (170, 30, 50)]                           # the scarf: the player's hue
WHITE = hs.HOUSE["white"][0]
P_OUT = (34, 24, 48)
GOLD = [(255, 238, 150), (250, 206, 74), (206, 132, 34)]
GREEN = [(222, 226, 116), (150, 178, 62), (86, 122, 52)]
TEAL = [(96, 226, 204), (24, 140, 156)]
BROWN = [(214, 160, 104), (142, 90, 58), (88, 50, 44)]
INK = hs.HOUSE["ink"][0]


# ---- the meerkat ---------------------------------------------------------------------------------------------------------
def ell(cv, cx, cy, rx, ry, r4=FUR, flat=None):
    hs.ellipse(cv, cx, cy, rx, ry, r4, flat)


def limb(cv, ax, ay, bx, by, r=1.5, r4=FUR, flat=None):
    hs.capsule(cv, ax, ay, bx, by, r, r4, flat)


def tail(cv, pts):
    for (ax, ay), (bx, by) in zip(pts, pts[1:]):
        limb(cv, ax, ay, bx, by, 1.3, FUR, FUR[2])
    x, y = pts[-1]
    cv.rect(int(x) - 1, int(y) - 1, int(x), int(y), MASK)


def head(cv, cx, cy, mood="calm"):
    """The head, three quarters to the right: a round skull, a pointed snout, the bandit's mask. cx, cy: its centre."""
    x, y = int(cx), int(cy)
    ell(cv, cx, cy, 6.4, 5.4)
    ell(cv, cx + 5, cy + 1.8, 3.6, 2.5, FUR, BELLY[1])                          # the snout
    cv.rect(x + 3, y + 3, x + 7, y + 4, BELLY[0])
    cv.rect(x - 6, y - 2, x - 5, y + 1, MASK), cv.set(x - 4, y - 2, MASK)       # the ear
    cv.rect(x + 8, y, x + 9, y + 1, INK)                                        # the nose
    if mood == "sleep":
        cv.rect(x - 1, y, x + 3, y, MASK), cv.rect(x, y + 1, x + 2, y + 1, MASK)
        return
    if mood == "happy":
        cv.set(x - 1, y + 1, MASK), cv.set(x, y, MASK), cv.set(x + 1, y - 1, MASK), cv.set(x + 2, y, MASK), cv.set(x + 3, y + 1, MASK)
        cv.rect(x + 3, y + 4, x + 5, y + 5, RED[2])
        return
    if mood == "blink":
        cv.rect(x - 1, y - 2, x + 3, y + 1, MASK), cv.rect(x, y, x + 2, y, FUR[2])
        return
    if mood in ("wide", "scared"):                                              # both eyes, as big as they go
        cv.rect(x - 2, y - 3, x + 6, y + 1, MASK), cv.set(x + 6, y - 3, FUR[1])
        for ex in (x - 1, x + 3):
            cv.rect(ex, y - 3, ex + 2, y + 1, WHITE)
            cv.rect(ex + 1, y - 1, ex + 1, y, INK)
        if mood == "scared":
            cv.rect(x + 3, y + 4, x + 6, y + 6, RED[2]), cv.rect(x + 4, y + 4, x + 5, y + 4, WHITE)
        return
    cv.rect(x - 1, y - 2, x + 4, y + 1, MASK), cv.set(x - 2, y + 1, MASK), cv.set(x - 1, y - 2, FUR[1])
    cv.rect(x + 1, y - 2, x + 3, y, WHITE), cv.rect(x + 3, y - 1, x + 3, y, INK), cv.set(x + 2, y - 1, INK)


def scarf(cv, x, y, w=8, tail_to=None):
    cv.rect(x, y, x + w - 1, y, RED[0]), cv.rect(x, y + 1, x + w - 1, y + 2, RED[1]), cv.rect(x + w - 3, y + 1, x + w - 1, y + 2, RED[2])
    if tail_to:
        tx, ty = tail_to
        limb(cv, x + 1, y + 1, tx, ty, 1.5, RED, RED[1])
        cv.set(int(tx), int(ty) + 1, RED[2]), cv.set(int(tx) - 1, int(ty) - 1, RED[0])


def stripes(cv, pts):
    for x, y in pts:
        if cv.get(x, y) in FUR:
            cv.set(x, y, FUR[2])
        if cv.get(x, y + 1) in FUR:
            cv.set(x, y + 1, FUR[2])


def upright(mood="calm", arms="paws", dy=0, legs="stand", tl=((11, 27), (6, 29), (3, 27)), lean=0):
    cv = Canvas(32, 32)
    tail(cv, tl)
    if legs == "stand":
        for x in (13, 18):
            limb(cv, x, 25 + dy, x, 28.6, 1.9), cv.rect(x - 1, 29, x + 3, 30, FUR[2])
    elif legs == "air":
        limb(cv, 12, 25 + dy, 9, 28 + dy, 1.8), limb(cv, 19, 25 + dy, 22, 28 + dy, 1.8)
    ell(cv, 15.5, 21 + dy, 5.6, 7.6)
    ell(cv, 17.4, 21.5 + dy, 3.4, 6.0, BELLY, BELLY[1]), ell(cv, 17, 20 + dy, 2.6, 4.4, BELLY, BELLY[0])
    stripes(cv, [(10, 18 + dy), (11, 20 + dy), (10, 22 + dy), (11, 24 + dy)])
    limb(cv, 15.5 + lean, 11 + dy, 15.5, 16 + dy, 3.0)
    head(cv, 15 + lean, 8 + dy, mood)
    scarf(cv, 12 + lean // 2, 13 + dy, 8, (8 + lean // 2, 17 + dy))
    if arms == "paws":                                              # held in front, as they do
        limb(cv, 12, 18 + dy, 17, 21 + dy, 1.4, FUR, FUR[1]), limb(cv, 20, 18 + dy, 20, 21 + dy, 1.4, FUR, FUR[2])
        cv.rect(17, 21 + dy, 20, 22 + dy, MASK)
    elif arms == "wings":                                           # a fine balance
        limb(cv, 11, 18 + dy, 4, 15 + dy, 1.5, FUR, FUR[1]), limb(cv, 20, 18 + dy, 27, 15 + dy, 1.5, FUR, FUR[1])
        cv.rect(2, 13 + dy, 3, 14 + dy, MASK), cv.rect(28, 13 + dy, 29, 14 + dy, MASK)
    elif arms == "tight":                                           # down, along the body
        limb(cv, 10.5, 17 + dy, 10.5, 24 + dy, 1.5, FUR, FUR[2]), limb(cv, 21, 17 + dy, 21, 24 + dy, 1.5, FUR, FUR[2])
        cv.rect(10, 25 + dy, 11, 25 + dy, MASK), cv.rect(20, 25 + dy, 21, 25 + dy, MASK)
    elif arms == "up":
        limb(cv, 11, 17 + dy, 6, 10 + dy, 1.5, FUR, FUR[1]), limb(cv, 20, 17 + dy, 25, 10 + dy, 1.5, FUR, FUR[1])
        cv.rect(4, 8 + dy, 5, 9 + dy, MASK), cv.rect(25, 8 + dy, 26, 9 + dy, MASK)
    return cv


def run(f):
    """On all fours, low and long; the tail up."""
    cv = Canvas(32, 32)
    b = (0, -1, 0, 1)[f]
    stretch = (3, 0, -3, 0)[f]
    tail(cv, [(6, 20 + b), (3, 15 + b), (2 + (f & 1), 9 + b)])
    back = ((5, 28), (9, 29), (13, 28), (8, 27))[f]
    front = ((26, 27), (21, 28), (17, 28), (23, 27))[f]
    limb(cv, 8, 23 + b, back[0] + 3, back[1] - 0.4, 1.7, FUR, FUR[3]), limb(cv, 19, 23 + b, front[0] - 3, front[1] - 0.2, 1.6, FUR, FUR[3])
    limb(cv, 8, 21.5 + b, 18, 20.5 + b, 4.6)
    ell(cv, 13, 24 + b, 7, 1.7, BELLY, BELLY[1])
    stripes(cv, [(6, 18 + b), (9, 17 + b), (12, 17 + b), (15, 17 + b)])
    limb(cv, 8, 23 + b, back[0], back[1], 1.9), limb(cv, 19, 23 + b, front[0], front[1], 1.7)
    cv.rect(int(back[0]), int(back[1]) + 1, int(back[0]) + 2, int(back[1]) + 1, FUR[2])
    limb(cv, 18, 20 + b, 21, 16 + b, 3.0)
    head(cv, 21, 12 + b, "calm")
    scarf(cv, 16, 17 + b, 7, (10 - stretch * 0.5, 13 + b + (f & 1) * 2))
    return cv


def slide():
    """The brakes: leaning back, heels in the sand."""
    cv = Canvas(32, 32)
    tail(cv, [(9, 25), (4, 28), (1, 26)])
    limb(cv, 13, 25, 20, 28.5, 2.0), limb(cv, 11, 26, 16, 29, 2.0)
    cv.rect(19, 28, 23, 30, FUR[2]), cv.rect(15, 29, 18, 30, FUR[3])
    limb(cv, 12, 24, 13, 16, 4.8)
    ell(cv, 15.5, 21, 2.8, 5.0, BELLY, BELLY[1])
    stripes(cv, [(8, 17), (8, 20), (8, 23)])
    limb(cv, 15, 18, 22, 19, 1.4, FUR, FUR[1]), cv.rect(22, 18, 23, 19, MASK)
    limb(cv, 11, 18, 5, 14, 1.4, FUR, FUR[2]), cv.rect(3, 12, 4, 13, MASK)
    head(cv, 13, 8, "calm")
    scarf(cv, 9, 13, 8, (19, 11))
    return cv


def peek(f):
    """Out of the burrow: the head and the shoulders."""
    cv = Canvas(32, 32)
    dy = 14 if f == 0 else 9
    ell(cv, 15.5, 22 + dy - 1, 5.6, 7.6), ell(cv, 17.2, 22 + dy, 3.4, 6, BELLY, BELLY[1])
    limb(cv, 15.5, 11 + dy, 15.5, 16 + dy, 3.0)
    head(cv, 15, 8 + dy, "calm" if f else "blink")
    scarf(cv, 12, 13 + dy, 8)
    for y in range(29, 32):
        for x in range(32):
            cv.set(x, y, None)
    return cv


def sleep(f):
    """Curled up for the night."""
    cv = Canvas(32, 32)
    ell(cv, 14, 24.5 - f * 0.5, 10, 5.6 + f * 0.5)
    stripes(cv, [(8, 20), (11, 19), (14, 19), (17, 19)])
    tail(cv, [(5, 26), (8, 29), (15, 29)])
    head(cv, 21, 23, "sleep")
    scarf(cv, 14, 26, 7)
    return cv


def meerkat(name, i):
    if name == "run":
        cv = run(i)
    elif name == "slide":
        cv = slide()
    elif name == "stand":
        cv = upright("calm" if i == 0 else "blink")
    elif name == "still":
        cv = upright("calm", "tight")
    elif name == "hop":
        cv = upright("wide", "wings" if i else "up", -2 - i, "air", ((11, 24), (6, 22), (4, 18)))
    elif name == "seen":
        cv = upright("scared", "up", -i, "air" if i else "stand", ((11, 25), (5, 22), (4, 16)))
    elif name == "peek":
        cv = peek(i)
    elif name == "cheer":
        cv = upright("happy", "up", -i * 2, "air" if i else "stand")
    else:
        cv = sleep(i)
    cv.outline(OUT)
    return cv


def hero_icon():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 7, 7, 5.6, 5.0, FUR)
    hs.ellipse(cv, 11, 8.8, 3.2, 2.2, FUR, flat=BELLY[1])
    cv.rect(1, 4, 2, 6, MASK)
    cv.rect(5, 5, 10, 8, MASK), cv.rect(7, 5, 9, 7, WHITE), cv.rect(9, 6, 9, 7, INK)
    cv.rect(13, 8, 14, 9, INK)
    cv.rect(3, 12, 10, 12, RED[0]), cv.rect(3, 13, 10, 14, RED[1]), cv.rect(1, 13, 3, 14, RED[1])
    cv.outline(OUT)
    return cv


# ---- the props -------------------------------------------------------------------------------------------------------------
def beetle(f, gold=False):
    cv = Canvas(16, 16)
    a, b = (GOLD[1], GOLD[2]) if gold else (TEAL[0], TEAL[1])
    for k, x in enumerate((4, 7, 10)):                              # the legs
        cv.rect(x + (f if k & 1 else -f), 13, x + (f if k & 1 else -f), 14, P_OUT)
    for y in range(6, 13):
        for x in range(2, 13):
            if ((x + 0.5 - 7) / 5.2) ** 2 + ((y + 0.5 - 12.4) / 6.0) ** 2 <= 1:
                cv.set(x, y, a if x + y < 17 else b)
    cv.rect(7, 7, 7, 12, b)
    cv.rect(4, 8, 5, 8, WHITE), cv.set(4, 9, WHITE)
    cv.rect(11, 9, 13, 12, P_OUT), cv.set(12, 10, WHITE)
    cv.set(14, 7 + f, P_OUT), cv.set(13, 8, P_OUT)
    cv.outline(P_OUT)
    return cv


def melon(f):
    cv = Canvas(32, 32)
    if f == 0:
        for y in range(32):
            for x in range(32):
                X, Y = (x + 0.5 - 16) / 13.6, (y + 0.5 - 19) / 11.4
                if X * X + Y * Y <= 1:
                    s = X / math.sqrt(max(0.02, 1 - Y * Y))         # the stripes follow the round
                    c = GREEN[2] if abs((math.asin(max(-1, min(1, s))) / math.pi * 5.0 + 0.12 * math.sin(y * 1.3)) % 1.0 - 0.5) < 0.17 else GREEN[1]
                    if X * -0.6 + Y * -0.8 > 0.55 and c == GREEN[1]:
                        c = GREEN[0]
                    cv.set(x, y, c)
        cv.rect(9, 12, 11, 13, WHITE), cv.set(8, 14, WHITE)
        cv.rect(16, 5, 17, 8, BROWN[1]), cv.rect(18, 4, 20, 5, BROWN[1])
    else:                                                           # what is left: a bitten slice
        for y in range(32):
            for x in range(32):
                X, Y = (x + 0.5 - 16) / 14.0, (y + 0.5 - 17) / 13.0
                r = math.hypot(X, Y)
                bite = min(math.hypot(x - bx, y - 17) for bx in (7, 14, 21, 27)) < 4.2
                if Y >= 0 and r <= 1 and not (bite and r < 0.84):
                    cv.set(x, y, GREEN[2] if r > 0.93 else GREEN[0] if r > 0.84 else RED[1] if X < 0.3 else RED[2])
        for x, y in ((10, 23), (16, 25), (21, 23)):
            cv.rect(x, y, x, y + 1, P_OUT)
    cv.outline(P_OUT)
    return cv


def hole():
    cv = Canvas(32, 16)
    ell(cv, 16, 9, 14.5, 5.6, BROWN, BROWN[0]), ell(cv, 17, 10, 13.5, 4.6, BROWN, BROWN[1])
    ell(cv, 16, 9.5, 10.5, 3.6, BROWN, BROWN[2]), ell(cv, 16, 10.2, 9.6, 2.7, BROWN, P_OUT)
    for x, y in ((3, 7), (6, 5), (26, 6), (28, 11), (9, 14)):
        cv.set(x, y, BROWN[2])
    return cv


def tuft(f):
    """High grass, as high as a meerkat on four feet and a little more."""
    cv = Canvas(32, 24)
    rng = random.Random(4 + f * 5)
    blades = []
    for k in range(22):
        blades.append((k * 1.5 + rng.uniform(-0.6, 0.6), rng.uniform(13, 22), rng.uniform(-5, 5)))
    rng.shuffle(blades)
    for x0, h, bend in blades:
        c = rng.choice([GREEN[1], GREEN[1], GREEN[2], GREEN[0]])
        for y in range(int(h)):
            k = y / h
            x = x0 + bend * k * k
            cv.set(int(x) % 32, 23 - y, c if k < 0.8 else GREEN[0])
            if k < 0.55:
                cv.set((int(x) + 1) % 32, 23 - y, c)
            if k < 0.22:
                cv.set(int(x) % 32, 23 - y, GREEN[2])
    for y in range(24):                                             # only its top is outlined: the tufts join
        for x in range(32):
            if cv.get(x, y) is None and (cv.get(x, y + 1) not in (None, P_OUT)):
                cv.set(x, y, GREEN[2])
    return cv


def ants(f):
    cv = Canvas(40, 16)
    for y in range(16):
        for x in range(40):
            d = math.hypot((x + 0.5 - 20) / 19.5, (y + 0.5 - 9) / 6.6) + 0.06 * math.sin(x * 1.7)
            if d <= 1:
                cv.set(x, y, BROWN[1] if d > 0.86 else BROWN[2] if d > 0.35 or (x + y) % 5 else BROWN[1])
    for y in range(3, 8):                                           # their hill
        for x in range(14, 27):
            if abs(x - 20) <= (y - 1) * 1.1:
                cv.set(x, y, BROWN[0] if x < 20 else BROWN[1])
    cv.rect(19, 3, 21, 3, P_OUT)
    rng = random.Random(3)
    for k in range(17):
        a = rng.uniform(0, 6.28)
        r = rng.uniform(0.35, 0.86)
        x, y = int(20 + 18 * r * math.cos(a) + (k % 3 - 1) * f * 2), int(9 + 5.6 * r * math.sin(a) + (k % 2) * f)
        cv.rect(x, y, x + 1, y, RED[1]), cv.set(x + 2, y, RED[0]), cv.set(x + f, y + 1, P_OUT)
    return cv


def puff(f):
    cv = Canvas(8, 8)
    r = [1.8, 2.8, 3.6][f]
    for y in range(8):
        for x in range(8):
            d = math.hypot(x + 0.5 - 4, y + 0.5 - 4)
            if d < r and (f == 0 or hs.checker(x, y, f)):
                cv.set(x, y, WHITE if d < r - 1 else BROWN[0])
    return cv


def sweat():
    cv = Canvas(8, 8)
    cv.set(3, 1, WHITE), cv.rect(3, 2, 4, 3, WHITE), cv.rect(2, 4, 5, 5, TEAL[0]), cv.rect(3, 6, 4, 6, TEAL[0]), cv.set(3, 4, WHITE)
    cv.outline(P_OUT)
    return cv


def bigz():
    cv = Canvas(16, 16)
    cv.rect(3, 3, 12, 4, WHITE), cv.rect(3, 11, 12, 12, WHITE)
    for k in range(6):
        cv.rect(9 - k, 5 + k, 11 - k, 5 + k, WHITE)
    cv.outline(P_OUT)
    return cv


def zz():
    cv = Canvas(8, 8)
    cv.rect(1, 1, 5, 1, WHITE), cv.set(4, 2, WHITE), cv.set(3, 3, WHITE), cv.set(2, 4, WHITE), cv.rect(1, 5, 5, 5, WHITE)
    cv.outline(P_OUT)
    return cv


DIGIT = {"+": "000 010 111 010 000", "0": "111 101 101 101 111", "1": "010 110 010 010 111", "2": "111 001 111 100 111",
         "3": "111 001 111 001 111", "4": "101 101 111 001 001", "5": "111 100 111 001 111", "6": "111 100 111 101 111",
         "7": "111 001 001 010 010", "8": "111 101 111 101 111", "9": "111 101 111 001 111"}


def num(f):
    cv = Canvas(8, 16)
    if f == 11:                                                     # the red x of x2
        for k in range(5):
            cv.rect(1 + k, 5 + k, 2 + k - (k == 4), 5 + k, RED[1]), cv.rect(1 + k, 9 - k, 2 + k - (k == 4), 9 - k, RED[1])
        cv.outline(P_OUT, diag=True)
        return cv
    rows = DIGIT["+0123456789x2"[f]].split()
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c == "1":
                cv.rect(1 + x * 2, 2 + y * 2, 2 + x * 2, 3 + y * 2, (GOLD[0] if y < 2 else GOLD[1]) if f < 11 else RED[1])
    cv.outline(P_OUT, diag=True)
    return cv


def sign_glyph(rows, a, b):
    cv = Canvas(16, 16)
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c == "#":
                cv.rect(3 + x * 2, 1 + y * 2, 4 + x * 2, 2 + y * 2, a if y < 3 else b)
    cv.outline(P_OUT, diag=True)
    return cv


def maybe():
    return sign_glyph([" ### ", "#   #", "   ##", "  ## ", "     ", "  ## ", "     "], GOLD[0], GOLD[1])


def sure():
    return sign_glyph([" ### ", " ### ", " ### ", " ### ", "     ", " ### ", " ### "], RED[1], RED[1])


def sun():
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            X, Y = x + 0.5 - 16, y + 0.5 - 16
            r, a = math.hypot(X, Y), math.atan2(Y, X)
            if r < 10.5:
                cv.set(x, y, WHITE if r < 6 and X + Y < -3 else GOLD[0] if X + Y < 5 else GOLD[1])
            elif 12 < r < 15.6 and abs((a / (2 * math.pi) * 12) % 1.0 - 0.5) < 0.24 - (r - 12) * 0.03:
                cv.set(x, y, GOLD[1])
    return cv


def hand(f):
    """A white glove, its finger up: hold here (it presses: the ring round the finger's tip), let go."""
    cv = Canvas(24, 24)
    if f:                                                           # the ring, its lower part behind the hand
        for y in range(24):
            for x in range(24):
                if 5.2 < math.hypot(x - 9.5, (y - 6.0) * 1.15) < 7.2:
                    cv.set(x, y, GOLD[0] if y < 6 else GOLD[1])
    y = 4 if f else 0
    hs.capsule(cv, 9.5, 3 + y, 9.5, 11 + y, 1.9, [WHITE] * 4, WHITE)
    cv.rect(8, 10 + y, 18, 17 + y, WHITE), cv.rect(9, 18 + y, 17, 18 + y, WHITE)
    for x in (13, 16):
        hs.capsule(cv, x + 0.5, 9 + y, x + 0.5, 12 + y, 1.3, [WHITE] * 4, WHITE)
    hs.capsule(cv, 4.5, 11 + y, 8, 15 + y, 1.6, [WHITE] * 4, WHITE)  # the thumb
    for x in (12, 15):
        cv.rect(x, 9 + y, x, 12 + y, BROWN[0])
    cv.rect(17, 12 + y, 18, 17 + y, BROWN[0]), cv.rect(9, 18 + y, 17, 19 + y, RED[1])
    cv.outline(P_OUT)
    return cv


def sign():
    """A plank on a stick: the field's number goes on it."""
    cv = Canvas(24, 24)
    cv.rect(10, 14, 12, 23, BROWN[1]), cv.rect(12, 14, 12, 23, BROWN[2])
    cv.rect(2, 2, 21, 15, BROWN[0]), cv.rect(2, 14, 21, 15, BROWN[1]), cv.rect(21, 2, 21, 15, BROWN[1])
    for x, y in ((3, 6), (4, 6), (18, 10), (19, 10), (17, 4)):
        cv.set(x, y, BROWN[1])
    cv.outline(P_OUT)
    return cv


def digger(f):
    cv = Canvas(16, 16)
    ell(cv, 8, 14, 7, 5.5 + f, BROWN + [BROWN[2]])
    for y in range(14, 16):
        for x in range(16):
            cv.set(x, y, None)
    for x, y in ((2 + f, 5), (12 - f, 4), (7, 2 + f)):
        cv.rect(x, y, x + 1, y + 1, BROWN[1])
    cv.outline(P_OUT)
    return cv


def shadow():
    cv = Canvas(24, 8)
    for y in range(8):
        for x in range(24):
            if ((x + 0.5 - 12) / 10.5) ** 2 + ((y + 0.5 - 4) / 2.6) ** 2 <= 1:
                cv.set(x, y, BROWN[1])
    return cv


def tick():
    cv = Canvas(8, 8)
    ell(cv, 4, 4, 2.6, 2.6, GOLD, GOLD[1]), cv.set(3, 3, WHITE)
    cv.outline(P_OUT)
    return cv


def gauge(f):
    cv = Canvas(8, 8)
    fill, n = (GOLD, f) if f < 9 else (RED, f - 9)
    cv.rect(0, 1, 7, 6, P_OUT), cv.rect(0, 2, 7, 5, BROWN[2])
    if n:
        cv.rect(0, 2, n - 1, 2, fill[0]), cv.rect(0, 3, n - 1, 5, fill[1])
    return cv


def gauge_end():
    cv = Canvas(8, 8)
    cv.rect(0, 2, 0, 5, P_OUT)
    return cv


def knob():
    cv = Canvas(16, 16)
    for k in range(8):                                              # the rays
        a = k * math.pi / 4
        x, y = 7.5 + 5.9 * math.cos(a), 7.5 + 5.9 * math.sin(a)
        cv.rect(int(x), int(y), int(x) + (k % 4 == 2), int(y) + (k % 4 == 0), GOLD[1])
    for y in range(16):
        for x in range(16):
            if math.hypot(x - 7.5, y - 7.5) < 4.6:
                cv.set(x, y, WHITE if x + y < 12 else GOLD[0] if x + y < 18 else GOLD[1])
    cv.outline(P_OUT)
    return cv


def moon():
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            if math.hypot(x - 7.5, y - 7.5) < 6.2 and math.hypot(x - 10.6, y - 5.6) > 5.0:
                cv.set(x, y, WHITE)
    cv.outline(P_OUT)
    return cv


def sprite_frame(name, i):
    if name == "hero_icon":
        return hero_icon()
    if name.startswith("hero_"):
        return meerkat(name[5:], i)
    f = {"beetle": beetle, "melon": melon, "tuft": tuft, "ants": ants, "puff": puff, "num": num, "hand": hand, "digger": digger, "gauge": gauge}.get(name)
    if f:
        return f(i)
    if name == "goldbug":
        return beetle(i, True)
    return {"hole": hole, "sweat": sweat, "zz": zz, "bigz": bigz, "maybe": maybe, "sure": sure, "sun": sun, "sign": sign, "shadow": shadow,
            "tick": tick, "gauge_end": gauge_end, "knob": knob, "moon": moon}[name]()


# ---- the watchers -----------------------------------------------------------------------------------------------------------
B_OUT = (30, 20, 44)
BIRD = {
    "eagle": dict(body=[(186, 122, 78), (142, 86, 60), (102, 58, 52), (70, 40, 46)], head=[(255, 252, 240), (240, 228, 206), (204, 184, 172), (156, 134, 140)],
                  bill=[(255, 224, 110), (244, 176, 48), (188, 112, 34)], eye=(255, 214, 70), belly=[(142, 86, 60), (102, 58, 52)]),
    "hornbill": dict(body=[(112, 108, 142), (70, 66, 100), (48, 42, 74), (36, 28, 56)], head=[(112, 108, 142), (70, 66, 100), (48, 42, 74), (36, 28, 56)],
                     bill=[(255, 226, 120), (252, 156, 44), (208, 84, 36)], eye=(255, 240, 200), belly=[(250, 246, 240), (206, 204, 220)]),
    "vulture": dict(body=[(136, 116, 122), (96, 78, 92), (66, 52, 70), (46, 34, 54)], head=[(255, 196, 176), (240, 146, 136), (198, 96, 104), (142, 62, 82)],
                    bill=[(238, 230, 214), (190, 176, 172), (122, 106, 118)], eye=(255, 244, 150), belly=[(250, 242, 230), (212, 198, 200)]),
    "owl": dict(body=[(240, 206, 150), (204, 156, 102), (154, 106, 76), (104, 66, 60)], head=[(240, 206, 150), (204, 156, 102), (154, 106, 76), (104, 66, 60)],
                bill=[(238, 230, 214), (130, 112, 124), (90, 72, 90)], eye=(255, 150, 40), belly=[(255, 238, 206), (232, 196, 146)]),
}


def wing(cv, B, side, up=False):
    s = -1 if side < 0 else 1
    if up:                                                          # spread: a screech
        for k in range(5):
            hs.capsule(cv, 24 + s * 9, 24, 24 + s * (21 - k * 1.2), 7 + k * 5.5, 2.4, B["body"], B["body"][1 + (k & 1)])
        hs.capsule(cv, 24 + s * 8, 24, 24 + s * 18, 11, 3.0, B["body"])
        return
    hs.ellipse(cv, 24 + s * 9.5, 31, 5.6, 12.0, B["body"])
    for k in range(3):
        hs.capsule(cv, 24 + s * (8 + k * 2), 30 + k, 24 + s * (6 + k * 2.6), 42 - k * 2, 1.0, B["body"], B["body"][3])


def feet(cv, B):
    for x in (18, 27):
        cv.rect(x, 43, x + 3, 46, B["bill"][1]), cv.rect(x, 46, x + 3, 46, B["bill"][2]), cv.rect(x + 1, 44, x + 1, 46, B["bill"][2])


def front_body(cv, B, name, up):
    for k in range(-1, 2):
        cv.rect(24 + k * 3 - 1, 40, 24 + k * 3 + 1, 47, B["body"][3])
    if up:
        wing(cv, B, -1, True), wing(cv, B, 1, True)
    feet(cv, B)
    hs.ellipse(cv, 24, 30, 11.5, 13.5, B["body"])
    be = B["belly"]
    hs.ellipse(cv, 24, 32, 8.0, 10.5, be * 2, be[0])
    for y in range(24, 42, 4):                                      # the breast's marks
        for k in range(-1, 2):
            x = 24 + k * 5 + (2 if y % 8 else 0)
            if cv.get(x, y) == be[0]:
                cv.set(x, y, be[1]), cv.set(x + 1, y, be[1]), cv.set(x, y + 1, be[1])
    if not up:
        wing(cv, B, -1), wing(cv, B, 1)


def eye(cv, B, x, y, r, look=-0.6):
    """One big round eye. x, y: its centre; look: px the pupil is off it."""
    hs.ellipse(cv, x, y, r + 1.0, r + 1.0, [B_OUT] * 4, B_OUT)
    hs.ellipse(cv, x, y, r, r, [WHITE] * 4, B["eye"])
    hs.ellipse(cv, x + look, y + 0.8, r * 0.48, r * 0.55, [INK] * 4, INK)
    cv.set(int(x - r * 0.4), int(y - r * 0.4), WHITE)


def shut(cv, B, x, y, r):
    """An eye that sleeps: the lid, the lashes under it."""
    H = B["head"]
    hs.ellipse(cv, x, y, r + 0.6, r + 0.4, [H[0]] * 4, H[0])
    for k in range(-int(r) - 1, int(r) + 2):
        cv.rect(int(x) + k, int(y) + (1 if abs(k) > r - 1 else 2), int(x) + k, int(y) + (2 if abs(k) > r - 1 else 3), INK)


ASLEEP, STIR, OPENING, LOOK, FLY, GLARE, SCREECH = (0, 1), 2, 3, (4, 5), 6, 7, 8


def bird(name, pose):
    B = BIRD[name]
    cv = Canvas(48, 48)
    H, W = B["head"], B["bill"] + B["bill"][2:]
    asleep, up = pose in ASLEEP, pose in (FLY, SCREECH)
    hy = {"vulture": 15}.get(name, 13) + (5 + pose if asleep else 0)
    hx = 25 if asleep else 24
    front_body(cv, B, name, up)
    if name == "vulture":                                           # the ruff, the neck that hangs
        hs.ellipse(cv, 24, 21, 10.5, 4.6, B["belly"] * 2, B["belly"][0])
        for x in range(14, 35, 3):
            cv.rect(x, 22, x, 24, B["belly"][1])
    r = {"eagle": 8.6, "hornbill": 7.6, "vulture": 7.4, "owl": 11.0}[name]
    if name == "eagle":                                             # ruffled at the neck
        for k in range(-3, 4):
            cv.rect(24 + k * 3 - 1, 19, 24 + k * 3 + 1, 22 + (k & 1), H[1 if k < 1 else 2])
    if name == "owl":
        for s in (-1, 1):                                           # the ears
            hs.capsule(cv, hx + s * 7, hy - 7, hx + s * (12 if asleep else 10), hy - (9 if asleep else 11.5), 1.8, H, H[2])
    hs.ellipse(cv, hx, hy, r + (1.5 if name == "owl" else 0), r, H)
    if name == "hornbill":
        for k in range(4):                                          # a crest
            s = -1 if asleep else 1
            hs.capsule(cv, hx + s * (1 + k * 2), hy - 5, hx + s * (4 + k * 3), hy - 10 + k * 2, 0.9, H, H[1])
    if asleep:                                                      # its head on its breast, turned away from the path
        if name == "hornbill":
            hs.capsule(cv, 32, hy + 2, 42, hy + 9, 2.8, W), hs.capsule(cv, 31, hy - 3, 37, hy - 1, 2.2, W, W[0])
        else:
            bx = hx + r - 1 + (1 if name == "owl" else 0)
            hs.capsule(cv, bx, hy + 2, bx + 4, hy + 4, 2.6, W), hs.capsule(cv, bx + 4, hy + 4, bx + 4, hy + 7, 1.3, W, W[2])
        shut(cv, B, hx + r * 0.36, hy - 1, 3.4 if name != "owl" else 4.4)
        cv.outline(B_OUT)
        return cv
    if pose == STIR:                                                # the profile, to the path: an eye half open
        if name == "hornbill":
            hs.capsule(cv, 17, hy + 2, 5, hy + 6, 2.8, W), hs.capsule(cv, 18, hy - 3, 11, hy - 2, 2.2, W, W[0])
            cv.rect(6, hy + 5, 17, hy + 5, W[2])
        else:
            hs.capsule(cv, 24 - r + 1, hy + 2, 24 - r - 3, hy + 3, 2.6, W), hs.capsule(cv, 24 - r - 3, hy + 3, 24 - r - 4, hy + 6, 1.3, W, W[2])
        ex = 24 - r * 0.38
        eye(cv, B, ex, hy - 1, 2.9 if name != "owl" else 4.2)
        cv.rect(int(ex) - 4, hy - 5, int(ex) + 4, hy - 3, H[2])     # a heavy lid
        cv.outline(B_OUT)
        return cv
    # from the front
    er = {"eagle": 3.6, "hornbill": 3.3, "vulture": 3.4, "owl": 5.0}[name]
    dx = {"eagle": 4.6, "hornbill": 4.6, "vulture": 4.4, "owl": 6.0}[name]
    if name == "owl":
        for s in (-1, 1):
            hs.ellipse(cv, 24 + s * 5.6, hy + 0.5, 6.4, 7.0, B["belly"] * 2, B["belly"][0])
    angry = pose in (GLARE, SCREECH)
    for s in (-1, 1):
        eye(cv, B, 24 + s * dx, hy - 1, er, -0.6 if angry else 1.6 if pose == LOOK[1] else -1.6 if pose in (OPENING, LOOK[0]) else 0)
    for s in (-1, 1):
        for k in range(int(er * 2 + 2)):
            x = 24 + s * (dx - er + k - 0.5)
            if angry:                                               # the brows: down to the middle
                y = hy - 1 - er - 0.6 + (er * 2 + 1 - k) * 0.45
                cv.rect(int(x), int(y) - 1, int(x), int(y), B_OUT)
        if pose == OPENING:                                         # the lids, still heavy
            ex, ey = 24 + s * dx, hy - 1
            for y in range(int(ey - er) - 1, int(ey)):
                for x in range(int(ex - er) - 1, int(ex + er) + 2):
                    if math.hypot(x + 0.5 - ex, y + 0.5 - ey) <= er + 0.2:
                        cv.set(x, y, INK if y == int(ey) - 1 else H[1])
    by = hy + (4 if name != "owl" else 5)
    if name == "hornbill":                                          # the bill, seen from the front, and its casque
        hs.ellipse(cv, 24, hy - 4, 2.6, 4.4, W, W[0])
        hs.capsule(cv, 24, by - 2, 23, by + 9, 2.9, W)
        cv.rect(23, by, 23, by + 10, W[2])
    else:
        hs.capsule(cv, 24, by - 1, 23.5, by + 3, 2.6, W)
        cv.rect(23, by + 5, 24, by + 6, W[2])
    if pose == SCREECH:                                             # the beak wide open
        cv.rect(22, by + 3, 26, by + 6, (196, 40, 56)), cv.rect(22, by + 7, 26, by + 8, W[1])
    cv.outline(B_OUT)
    return cv


# ---- the savanna: a period of 256 px, y 0 = stage line 104 -----------------------------------------------------------------------
HORIZON = 148
PATH0, PATH1, LIP = 174, 208, 216                                   # stage lines: the path, the grass in front, the earth


def ground():
    W, H = GROUND[1], GROUND[2]
    cv = Canvas(W, H)
    rng = random.Random(12)

    def put(x, y, c):                                               # stage lines
        if 0 <= y - GROUND_TOP < H:
            cv.set(x % W, y - GROUND_TOP, c)

    # far hills, and small acacias on them: two tones, no outline
    far, near = (196, 142, 116), (170, 118, 96)
    for x in range(W):
        a = 2 * math.pi * x / W
        h1 = 126 + 7 * math.sin(a + 0.6) + 4 * math.sin(3 * a + 2) + 2 * math.sin(5 * a)
        h2 = 139 + 3 * math.sin(2 * a + 1) + 2 * math.sin(4 * a + 0.3)
        for y in range(int(h1), HORIZON):
            put(x, y, far)
        for y in range(int(h2), HORIZON):
            put(x, y, near)
    for tx, s in ((24, 1.0), (92, 0.7), (150, 1.2), (214, 0.8)):
        base = 142
        for y in range(int(base - 13 * s), base + 1):
            put(tx, y, near), put(tx + (1 if y < base - 6 * s else 0), y, near)
        for y in range(5):
            w = int((9 - abs(y - 1.5) * 2.4) * s)
            for x in range(-w, w + 1):
                put(tx + x, int(base - 15 * s) + y - 1, near)
    # the plain: dry grass, lighter near the path
    G = [(238, 206, 116), (222, 184, 94), (198, 156, 78), (166, 124, 66)]
    for y in range(HORIZON, PATH0):
        for x in range(W):
            put(x, y, G[2] if y < HORIZON + 5 else G[1])
            if y == HORIZON:
                put(x, y, G[3])
            if y == HORIZON + 5 and x % 4 < 2:
                put(x, y, G[2])
    cell = [((2, 12), (5, 9)), ((9, 17), (12, 14)), ((20, 11), (22, 8)), ((26, 20), (29, 17))]
    for k in range(8):                                              # small tufts, a pattern of 32 px, now and then a stone
        for (a, b), (c, d) in cell:
            if (k * 3 + a) % 4 == 0:
                continue
            for i in range(3):
                put(k * 32 + a + i * 2, HORIZON + b - i % 2, G[3]), put(k * 32 + a + i * 2, HORIZON + b - 1 - i % 2, G[0])
    # the path: pale sand, small steps in it
    P = [(255, 236, 190), (248, 222, 166), (230, 196, 136)]
    for y in range(PATH0, PATH1):
        for x in range(W):
            e = PATH0 + 2 + (1 if (x // 4) % 5 in (1, 2) else 0) + (1 if (x // 8) % 3 == 0 else 0)
            c = P[1]
            if y < e:
                c = G[2] if y >= e - 1 else G[1]
            elif y == e:
                c = P[2]
            elif y < e + 2:
                c = P[0]
            put(x, y, c)
    for k in range(4):
        for a, b in ((6, 14), (22, 24), (40, 18), (51, 28)):
            put(k * 64 + a, PATH0 + b, P[2]), put(k * 64 + a + 1, PATH0 + b, P[2]), put(k * 64 + a + 2, PATH0 + b - 1, P[0])
    # the grass in front of it, then the earth
    for x in range(W):
        for y in range(PATH1, LIP + 1):
            put(x, y, G[2])
        h = (3, 5, 2, 6, 4, 1, 5, 3)[x % 8]
        for y in range(PATH1 - h + 2, PATH1 + 3):
            put(x, y, G[1] if (x % 3) else G[0])
        put(x, PATH1 + 3, G[3] if x % 2 else G[2])
        for y in range(LIP - 3, LIP + (2, 4, 1, 3)[x % 4]):
            put(x, y, G[3])
    E = [(176, 108, 72), (150, 86, 62), (122, 66, 54), (88, 46, 46)]
    bottom = GROUND_TOP + H
    for y in range(LIP - 1, bottom):
        for x in range(W):
            if cv.get(x, y - GROUND_TOP) is None or y >= LIP + 4:
                c = E[0] if y < 236 else E[1] if y < 300 else E[2]
                if y in (236, 237, 300, 301) and (x + y) % 2:
                    c = E[0] if y < 240 else E[1]
                put(x, y, c)
    for k in range(4):                                              # stones, a pattern of 64 px
        for a, y0, r in ((10, 226, 3), (43, 232, 2), (26, 312, 4), (54, 330, 3)):
            for y in range(-r, r + 1):
                for x in range(-r - 1, r + 2):
                    if (x / (r + 1.0)) ** 2 + (y / float(r)) ** 2 <= 1:
                        put(k * 64 + a + x, y0 + y, E[3] if x + y > r - 1 else (E[1] if y0 < 236 else E[0] if x + y < 0 and y0 < 300 else E[1]))

    # under the ground: rooms and the family asleep in them (a phone held upright shows them)
    def room(cx, cy, rx, ry):
        for y in range(-ry - 2, ry + 3):
            for x in range(-rx - 2, rx + 3):
                d = (x / float(rx)) ** 2 + (y / float(ry)) ** 2
                if d <= 1:
                    put(cx + x, cy + y, E[3])
                elif d <= 1.25 and y < 0:
                    put(cx + x, cy + y, E[2])

    def tunnel(pts):
        for (ax, ay), (bx, by) in zip(pts, pts[1:]):
            n = int(max(abs(bx - ax), abs(by - ay)))
            for i in range(n + 1):
                x, y = ax + (bx - ax) * i // n, ay + (by - ay) * i // n
                for dy in range(-6, 7):
                    for dx in range(-6, 7):
                        if dx * dx + dy * dy <= 36:
                            put(x + dx, y + dy, E[3])
    room(64, 268, 30, 15), room(190, 280, 34, 16)
    tunnel([(64, 266), (128, 292), (190, 282)])
    tunnel([(214, 278), (256, 256), (320, 266)])
    fur = [FUR[1], FUR[2], BELLY[1]]
    for cx, cy, w in ((52, 277, 9), (72, 278, 7), (176, 290, 9), (194, 291, 8), (208, 290, 6)):       # sleepers
        for y in range(-7, 5):
            for x in range(-w, w + 1):
                if (x / float(w)) ** 2 + (y / 7.0) ** 2 <= 1 and y < 4:
                    put(cx + x, cy + y, fur[0] if y < 0 else fur[1])
        for x in range(4):
            put(cx + w - 5 + x, cy, E[3])
        put(cx + w + 1, cy + 1, E[3]), put(cx + w, cy + 1, fur[2]), put(cx + w - 1, cy + 2, fur[2])
    return cv


# ---- what the birds sit on ---------------------------------------------------------------------------------------------------------
def perch():
    cv = Canvas(PERCH[1], PERCH[2])
    B = [(178, 134, 104), (138, 96, 82), (102, 66, 66), (66, 40, 52)]
    seat = 100 - PERCH_TOP                                          # the stage line under the bird's feet

    def wood(ax, ay, bx, by, r0, r1):
        n = int(max(abs(bx - ax), abs(by - ay))) + 1
        for i in range(n + 1):
            t = i / float(n)
            x, y, r = ax + (bx - ax) * t, ay + (by - ay) * t, r0 + (r1 - r0) * t
            hs.ellipse(cv, x, y, r, r, B)
    # a dead acacia: the trunk on the right of the bird (its feet at x 40), the crown over it
    foot = HORIZON + 5 - PERCH_TOP
    wood(76, foot, 72, seat - 10, 7.5, 6.0), wood(72, seat - 10, 74, 70, 6.0, 4.2), wood(74, 72, 62, 34, 4.2, 2.4)
    wood(74, 78, 86, 40, 3.4, 2.0), wood(64, 44, 44, 26, 2.2, 1.6), wood(72, seat + 4, 46, seat + 1, 4.0, 3.2), wood(46, seat + 1, 14, seat + 3, 3.2, 2.0)
    wood(20, seat + 2, 12, seat - 7, 1.4, 1.0), wood(76, foot, 86, foot + 1, 4.5, 2.0), wood(76, foot, 64, foot + 1, 4.5, 2.0)
    for y in range(foot + 1, PERCH[2]):
        for x in range(96):
            cv.set(x, y, None)
    for y in range(60, foot - 4, 9):                                # the bark
        for x in range(60, 84):
            if cv.get(x, y) == B[1] and cv.get(x - 1, y) is not None:
                cv.rect(x, y, x, y + 4, B[2])
                break
    L = [(206, 178, 84), (160, 138, 66), (116, 100, 60)]            # flat crowns, dry leaves
    for cx, cy, rx, ry in ((46, 26, 34, 9), (74, 16, 22, 8), (22, 34, 18, 6), (84, 38, 11, 6)):
        for y in range(-ry, ry + 1):
            for x in range(-rx, rx + 1):
                d = (x / float(rx)) ** 2 + (y / float(ry)) ** 2 + 0.10 * math.sin(x * 1.1) + 0.08 * math.sin(x * 0.5 + y)
                if d <= 0.95:
                    cv.set(cx + x, cy + y, L[0] if y < -ry * 0.35 else L[1] if y < ry * 0.45 else L[2])
    # the termites' tower: its flat top is the seat
    T = [(226, 146, 100), (194, 108, 76), (152, 78, 64), (104, 50, 56)]
    for y in range(seat, foot + 1):
        k = (y - seat) / float(foot - seat)
        w = 12 + 15 * k ** 1.3 + 1.6 * math.sin(y * 0.6)
        for x in range(-34, 34):
            if abs(x + 0.5) <= w:
                f = (x + w) / (2 * w)
                c = T[0] if f < 0.16 else T[1] if f < 0.55 else T[2] if f < 0.86 else T[3]
                if (int(x + 40 + 3 * math.sin(y * 0.35)) % 11 == 0) and y > seat + 4:
                    c = T[2] if f < 0.55 else T[3]
                cv.set(128 + x, y, c)
    for x in range(-11, 12):
        cv.set(128 + x, seat, T[0])
    for x, y in ((122, 16), (133, 26), (126, 38), (139, 40)):       # their doors
        cv.rect(x, seat + y, x + 1, seat + y + 2, T[3])
    cv.outline(B_OUT)
    for y in range(foot + 1, PERCH[2]):
        for x in range(PERCH[1]):
            cv.set(x, y, None)
    for y in range(100):
        for x in range(96, PERCH[1]):
            cv.set(x, y, None)
    # a cloud, no outline (over the mound's empty part of the sheet: x 96 .. 159, y 8 .. 31)
    for px, py, r in ((108, 24, 6), (118, 20, 9), (131, 18, 10), (142, 22, 7), (150, 25, 4)):
        for y in range(-r, r + 1):
            for x in range(-r - 2, r + 3):
                if (x / (r + 2.0)) ** 2 + (y / float(r)) ** 2 <= 1 and py + y < 30:
                    cv.set(px + x, py + y, (255, 240, 220) if py + y < 25 else (240, 206, 190))
    return cv


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            im.paste(sprite_frame(name, i).image(), (x + i * w, y))
    return im


def build_birds():
    im = Image.new("RGB", (48 * BIRD_POSES, 48 * len(BIRDS)), hs.MAGENTA)
    for k, name in enumerate(BIRDS):
        for p in range(BIRD_POSES):
            im.paste(bird(name, p).image(), (48 * p, 48 * k))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), "birds.png": build_birds(), GROUND[0]: ground().image(), PERCH[0]: perch().image()}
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
