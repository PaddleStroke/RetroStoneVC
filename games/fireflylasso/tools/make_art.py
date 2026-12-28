#!/usr/bin/env python3
"""Firefly Lasso: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and tile is drawn here with games/common/tools/house_style.py.
The sheet layout (SPRITES, BLOCKS: packed by layout()) is shared with build_assets.py.

Writes, in the art folder (default games/fireflylasso/art):
  sprites.png          the hero, the fireflies, the pests, the props and the HUD's small pictures
  tiles/glade.png      the night: stars, the moon, the wood far away, the trees round the glade, the grass

The sprites of the group "glow" are light, not paint: the console ADDS their colours to what is behind them (OBJ 4 to 6,
docs/spec.md "Colour math"). Black is nothing there, and a firefly's eyes are holes that show the night.

    python3 games/fireflylasso/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/fireflylasso/LICENSE.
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
SHEET_W = 256
# name, w, h, frames, palette group (hero: OBJ 0, player 2 = OBJ 1; props: OBJ 2; glow: OBJ 4, the rose one 5, player 2's 6)
SPRITES = [
    ("hero_fly", 24, 24, 10, "hero"),        # 5 slopes (up .. down), 2 beats of the wings each
    ("hero_dizzy", 24, 24, 2, "hero"), ("hero_sleep", 24, 24, 2, "hero"), ("hero_cheer", 24, 24, 2, "hero"),
    ("hero_icon", 16, 16, 1, "hero"),        # the title's player slots, the results
    ("wasp", 16, 16, 2, "props"), ("moth", 16, 16, 3, "props"),
    ("toad", 32, 24, 5, "props"),            # sits 2, stares, tongue out, hops
    ("tongue", 8, 8, 2, "props"),            # a piece, the tip
    ("sign", 16, 16, 2, "props"),
    ("hand", 16, 16, 1, "props"), ("dpad", 16, 16, 4, "props"),      # its right, lower, left, upper arm lit
    ("num", 8, 16, 11, "props"),             # + 0 .. 9, gold: the points
    ("lamp", 16, 16, 2, "props"),            # the light's bar: its lantern, lit and nearly out
    ("bar", 16, 8, 9, "props"), ("barend", 8, 8, 1, "props"),       # 0 .. 16 px full
    ("barred", 16, 8, 9, "props"),
    ("star", 8, 8, 2, "props"),
    ("fly", 16, 16, 4, "glow"),              # a firefly: 2 beats, then the same dimmer
    ("aura", 24, 24, 2, "glow"),             # the light round it
    ("halo", 48, 48, 1, "glow"), ("halo_s", 32, 32, 1, "glow"),      # the light round the hero
    ("mote", 8, 8, 4, "glow"),               # a spark, large to small
    ("ring", 8, 8, 1, "glow"),               # the finger's line that is still to fly
]
GLADE = "tiles/glade.png"
# the night: name, w, h, palette group (far: the sky and the wood; near: the trees round the glade, the grass)
BLOCKS = [
    ("stars", 32, 8, "far"),                 # 4 tiles
    ("moon", 40, 40, "far"),
    ("wood", 128, 56, "far"),                # repeats
    ("trunk", 24, 32, "near"), ("root", 32, 16, "near"),
    ("canopy", 72, 40, "near"),              # the top left corner's leaves
    ("bush", 48, 32, "near"),
    ("grass", 64, 24, "near"), ("ground", 32, 8, "near"),      # repeat
    ("shroom", 16, 16, "near"), ("bells", 16, 24, "near"),
]


def layout(items, width):
    """Shelves: [(name, x, y, w, h, frames, group)], the height."""
    out, x, y, shelf = [], 0, 0, 0
    for it in items:
        name, w, h = it[:3]
        n, g = (it[3], it[4]) if len(it) == 5 else (1, it[3])
        for i in range(n):
            if x + w > width:
                x, y, shelf = 0, y + shelf, 0
            out.append((name, i, x, y, w, h, g))
            x, shelf = x + w, max(shelf, h)
    return out, y + shelf


# ---- the colours ---------------------------------------------------------------------------------------------------------
OUT = (26, 14, 44)                                                              # the outline: violet, never black
BODY = [(150, 118, 190), (104, 76, 150), (72, 50, 112), (50, 34, 84)]           # the hero's plum
LAMP = [(255, 255, 214), (255, 232, 104), (246, 172, 44)]                       # its lantern
RED = [(255, 142, 104), (232, 64, 52), (172, 32, 50)]                           # its hat and scarf: the player's hue
WING = [(226, 240, 255), (160, 192, 232)]
WHITE = hs.HOUSE["white"][0]
P_OUT = (22, 18, 40)
GOLD = [(255, 240, 150), (250, 204, 68), (196, 124, 34)]
GREEN = [(164, 206, 98), (104, 158, 74), (58, 102, 66)]
PRED = [(238, 80, 72), (158, 34, 60)]
GREY = [(166, 172, 200), (84, 88, 122)]
PINK = (250, 150, 160)
FUR = [(222, 200, 176), (158, 128, 122)]                                        # the moth
# light, bright to faint (added to the picture)
GLOW = [(255, 255, 224), (255, 236, 132), (236, 188, 64), (168, 122, 34), (112, 78, 20), (72, 50, 12), (40, 28, 8), (24, 16, 4)]
ROSE = [(255, 236, 224), (255, 150, 168), (250, 78, 112), (180, 40, 70), (124, 24, 46), (80, 14, 28), (44, 8, 16), (26, 4, 8)]
AQUA = [(236, 255, 255), (156, 236, 255), (76, 186, 240), (44, 118, 172), (26, 76, 116), (16, 48, 74), (8, 26, 42), (4, 14, 24)]


# ---- the hero: a firefly with a cowboy's hat ----------------------------------------------------------------------------------
def rot(deg, cx=12.0, cy=12.6):
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    return lambda u, v: (cx + u * c - v * s, cy + u * s + v * c)


def wings(cv, P, f, spread=0):
    """Behind the body: two, up and back."""
    for k, (du, dv) in enumerate(((-3.6, -8.6), (0.4, -9.4)) if f == 0 else ((-8.0, -5.2), (-5.6, -7.6))):
        x0, y0 = P(-0.6, -2.0)
        x1, y1 = P(du, dv + spread)
        hs.capsule(cv, x0, y0, x1, y1, 2.0, WING + WING, flat=WING[k])


def hat(cv, P, u=4.4, v=-3.4):
    x0, y0 = P(u - 5.2, v + 0.5)
    x1, y1 = P(u + 5.2, v + 0.1)
    a, b = P(u - 1.4, v - 1.4)
    c, d = P(u + 1.6, v - 1.6)
    hs.capsule(cv, a, b, c, d, 2.3, RED + [RED[2]])
    e, g = P(u + 0.1, v - 3.9)
    cv.set(int(e), int(g), None)                                                # the dent in its crown
    hs.capsule(cv, x0, y0, x1, y1, 0.95, RED, flat=RED[1])
    a, b = P(u - 2.6, v - 0.6)
    c, d = P(u + 2.8, v - 0.8)
    hs.capsule(cv, a, b, c, d, 0.5, RED, flat=RED[2])                           # the band


def eye(cv, x, y, look=1):
    x, y = int(x), int(y)
    cv.rect(x, y, x + 2, y + 3, WHITE)
    cv.rect(x + 1 + (look > 0), y + 1, x + 1 + (look > 0), y + 2, OUT)


def hero_fly(i):
    deg, f = (-52, -26, 0, 26, 52)[i // 2], i % 2
    cv, P = Canvas(24, 24), rot(deg)
    wings(cv, P, f)
    a, b = P(-5.4, 1.6)
    hs.ellipse(cv, a, b, 4.5, 4.2, [LAMP[0], LAMP[1], LAMP[1], LAMP[2]])         # the lantern
    for u in (-6.8, -4.0):                                                      # its rings
        x0, y0 = P(u, -1.4)
        x1, y1 = P(u - 0.4, 4.6)
        hs.capsule(cv, x0, y0, x1, y1, 0.45, LAMP, flat=LAMP[2])
    x0, y0 = P(-1.4, 0.6)
    x1, y1 = P(1.4, 0.6)
    hs.capsule(cv, x0, y0, x1, y1, 2.9, BODY)
    for u in (-0.6, 2.0):                                                       # two little legs, trailing
        x0, y0 = P(u, 3.0)
        x1, y1 = P(u - 2.0, 5.2)
        hs.capsule(cv, x0, y0, x1, y1, 0.6, BODY, flat=BODY[3])
    x0, y0 = P(5.2, 0.4)
    hs.ellipse(cv, x0, y0, 4.4, 4.2, BODY)
    x0, y0 = P(1.0, 1.6)
    x1, y1 = P(2.2, 3.4)
    hs.capsule(cv, x0, y0, x1, y1, 1.2, RED + [RED[2]])                         # the scarf
    x0, y0 = P(-0.6, 4.0)
    cv.set(int(x0), int(y0), RED[1])
    x0, y0 = P(7.2, 3.4)
    cv.set(int(x0), int(y0), OUT)
    hat(cv, P, 4.2, -4.0)
    x0, y0 = P(6.2, 0.6)
    eye(cv, x0 - 1.2, y0 - 1.4)
    cv.outline(OUT)
    return cv


def hero_front(f, mood):
    """Facing us: glad, or asleep in the grass."""
    cv = Canvas(24, 24)
    if mood == "sleep":                                                         # it lies on its side, its hat on its eyes
        hs.ellipse(cv, 6.0, 18.2, 4.0, 3.4, BODY)
        hs.ellipse(cv, 5.4, 18.4, 3.0, 2.6, [GREY[0], GREY[0], BODY[1], BODY[2]])
        hs.capsule(cv, 9, 18.0 - f * 0.4, 12, 18.0, 2.7, BODY)
        hs.ellipse(cv, 15.6, 17.2, 4.4, 4.0, BODY)
        cv.rect(16, 18, 18, 18, OUT)
        hs.capsule(cv, 11.6, 14.6, 20.4, 15.6, 0.95, RED, flat=RED[1])
        hs.capsule(cv, 15.4, 12.6, 18.0, 13.0, 2.1, RED + [RED[2]])
        cv.outline(OUT)
        return cv
    up = f
    for s in (-1, 1):
        hs.capsule(cv, 12 + s * 2, 13 - up, 12 + s * (8.6 - f * 1.4), 8.4 + (3 if f == 0 else -2) - up, 2.0, WING + WING, flat=WING[f])
    hs.ellipse(cv, 12, 18.4 - up, 4.4, 3.9, [LAMP[0], LAMP[1], LAMP[1], LAMP[2]])
    cv.rect(9, 18 - up, 14, 18 - up, LAMP[2])
    hs.capsule(cv, 12, 13.4 - up, 12, 14.6 - up, 3.0, BODY)
    for s in (-1, 1):                                                           # its arms: hurrah
        hs.capsule(cv, 12 + s * 2.4, 13.6 - up, 12 + s * 6, 11.0 - up * 2, 0.8, BODY, flat=BODY[1])
    hs.ellipse(cv, 12, 9.2 - up, 4.9, 4.3, BODY)
    cv.rect(9, 13 - up, 14, 13 - up, RED[1]), cv.rect(11, 14 - up, 12, 15 - up, RED[2])
    if mood == "dizzy":
        for x in (8, 13):
            for k in range(3):
                cv.set(x + k, 7 + k - up, WHITE), cv.set(x + 2 - k, 7 + k - up, WHITE)
        cv.rect(11, 11 - up, 12, 12 - up, OUT)
    else:
        for x in (8, 13):
            cv.rect(x, 7 - up, x + 2, 10 - up, WHITE), cv.rect(x + 1, 8 - up, x + 1, 9 - up, OUT)
        cv.rect(11, 11 - up, 12, 12 - up, PINK if f else OUT)
    hs.capsule(cv, 6.4, 5.4 - up, 17.6, 5.4 - up, 0.95, RED, flat=RED[1])
    hs.capsule(cv, 10.6, 3.4 - up, 13.4, 3.4 - up, 2.2, RED + [RED[2]])
    cv.rect(9, 4 - up, 14, 4 - up, RED[2])
    cv.outline(OUT)
    return cv


def hero_icon(_f):
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 10.6, 5.4, 4.4, BODY)
    for x in (4, 9):
        cv.rect(x, 9, x + 2, 12, WHITE), cv.rect(x + 1, 10, x + 1, 11, OUT)
    hs.capsule(cv, 2.6, 7.2, 13.4, 7.2, 0.95, RED, flat=RED[1])
    hs.capsule(cv, 6.6, 4.4, 9.4, 4.4, 2.4, RED + [RED[2]])
    cv.rect(5, 6, 10, 6, RED[2])
    cv.outline(OUT)
    return cv


# ---- the pests --------------------------------------------------------------------------------------------------------------
def wasp(f):
    cv = Canvas(16, 16)
    for k, (x, y) in enumerate(((5.6, 2.8), (9.4, 2.6)) if f == 0 else ((3.4, 5.4), (6.2, 3.8))):
        hs.capsule(cv, 8, 7, x, y, 1.6, [WHITE] * 4, flat=(WHITE, GREY[0])[k])
    hs.ellipse(cv, 5.4, 9.2, 4.2, 3.1, [GOLD[0], GOLD[1], GOLD[1], GOLD[2]])
    for x in (3, 6):
        cv.rect(x, 6, x, 12, P_OUT) if x == 6 else cv.rect(x, 7, x, 11, P_OUT)
    cv.set(1, 10, P_OUT), cv.set(0, 10, P_OUT)                                  # the sting
    hs.ellipse(cv, 11.2, 8.4, 3.1, 3.0, [GOLD[0], GOLD[1], GOLD[1], GOLD[2]])
    cv.rect(11, 7, 12, 9, WHITE), cv.rect(12, 8, 12, 9, P_OUT)
    cv.set(10, 6, P_OUT), cv.set(11, 6, P_OUT), cv.set(12, 7, P_OUT), cv.set(13, 7, P_OUT)          # a cross look
    cv.outline(P_OUT)
    return cv


def moth(f):
    cv = Canvas(16, 16)
    s = (6.0, 4.4, 2.6)[f]
    for d in (-1, 1):
        hs.ellipse(cv, 8 + d * s * 0.62, 6.2, s * 0.78, 3.5, [FUR[0], FUR[0], FUR[1], FUR[1]])
        hs.ellipse(cv, 8 + d * s * 0.46, 10.6, s * 0.56, 2.7, [FUR[0], FUR[1], FUR[1], FUR[1]])
        if f < 2:
            x = int(8 + d * s * 0.75)
            cv.rect(x - (d > 0), 5, x + (d < 0), 6, PRED[1])
    hs.capsule(cv, 8, 5, 8, 11, 1.4, [FUR[0], WHITE, FUR[0], FUR[1]])
    cv.set(7, 4, P_OUT), cv.set(8, 4, P_OUT)
    cv.set(6, 1, FUR[1]), cv.set(9, 1, FUR[1]), cv.set(7, 2, FUR[1]), cv.set(8, 2, FUR[1])
    cv.outline(P_OUT)
    return cv


def toad(f):
    """Facing right. 0, 1 sits (its throat), 2 stares, 3 the tongue is out, 4 hops."""
    cv = Canvas(32, 24)
    dy = (0, 0, -1, 0, -3)[f]
    hop = f == 4
    if hop:
        hs.capsule(cv, 9, 14, 3, 20, 2.0, GREEN + [GREEN[2]])
        hs.capsule(cv, 20, 15, 25, 18, 1.5, GREEN + [GREEN[2]])
    else:
        hs.ellipse(cv, 8, 18.2, 5.6, 3.8, GREEN + [GREEN[2]])                   # the thigh
        hs.capsule(cv, 5, 21.4, 11, 21.4, 1.2, GREEN, flat=GREEN[2])
        hs.capsule(cv, 20, 16, 21, 21, 1.5, GREEN + [GREEN[2]])
        hs.capsule(cv, 20, 21.6, 24, 21.6, 1.0, GREEN, flat=GREEN[2])
    hs.ellipse(cv, 13, 15 + dy, 8.6, 6.0, GREEN + [GREEN[2]])
    hs.ellipse(cv, 20, 11.4 + dy, 7.4, 5.4, GREEN + [GREEN[2]])
    puff = (1.4, 2.4, 4.4, 1.2, 1.2)[f]
    hs.ellipse(cv, 21.6, 16 + dy, 4.0 + puff * 0.3, 1.2 + puff, [FUR[0], FUR[0], FUR[0], FUR[1]])
    if f == 3:
        hs.ellipse(cv, 24, 13 + dy, 3.6, 2.4, PRED + PRED, flat=PRED[1])
        cv.rect(23, 13, 27, 14, PINK)
    else:
        cv.rect(19, 13 + dy, 26, 13 + dy, P_OUT), cv.set(27, 12 + dy, P_OUT), cv.set(18, 12 + dy, P_OUT)
    for x in (16.4, 23.0):                                                      # the eyes
        r = 2.9 if f == 2 else 2.5
        hs.ellipse(cv, x, 6.6 + dy, r + 0.5, r + 0.4, GREEN + [GREEN[2]])
        hs.ellipse(cv, x + 0.2, 6.6 + dy, r - 0.6, r - 0.6, GOLD + GOLD, flat=WHITE if f == 2 else GOLD[0])
        cv.rect(int(x), int(6 + dy), int(x) + (f != 2), int(7 + dy), P_OUT)
    for x, y in ((8, 11), (12, 10), (10, 14), (15, 13), (6, 15)):               # warts
        cv.set(x, y + dy, GREEN[0]), cv.set(x + 1, y + dy + 1, GREEN[2])
    cv.outline(P_OUT)
    return cv


def tongue(f):
    cv = Canvas(8, 8)
    hs.ellipse(cv, 4, 4, 2.2 + f, 2.2 + f, [PINK] * 4, flat=PINK)
    if f:
        cv.set(2, 2, WHITE), cv.set(3, 2, WHITE)
    cv.outline(PRED[1])
    return cv


# ---- the props and the HUD ------------------------------------------------------------------------------------------------------
def sign(f):
    """Something is coming, from here."""
    cv = Canvas(16, 16)
    for y in range(1, 14):
        h = (y - 1) * 0.53
        for x in range(16):
            if abs(x + 0.5 - 8) <= h + 0.6:
                cv.set(x, y, (GOLD[1] if f else GOLD[0]) if y > 2 and abs(x + 0.5 - 8) < h - 0.9 and y < 12 else PRED[f])
    cv.rect(7, 5, 8, 8, P_OUT), cv.rect(7, 10, 8, 10, P_OUT)
    cv.outline(P_OUT)
    return cv


def hand(_f):
    """A white glove, its finger down on the glass."""
    cv = Canvas(16, 16)
    cv.rect(5, 1, 6, 8, WHITE), cv.rect(3, 7, 11, 12, WHITE), cv.rect(7, 5, 10, 7, WHITE), cv.rect(1, 7, 3, 9, WHITE)
    for x in (7, 9):
        cv.rect(x, 6, x, 8, GREY[0])
    cv.rect(10, 8, 11, 12, GREY[0]), cv.rect(4, 13, 10, 13, PRED[0])
    cv.outline(P_OUT)
    return cv


def dpad(f):
    cv = Canvas(16, 16)
    cv.rect(6, 2, 9, 13, WHITE), cv.rect(2, 6, 13, 9, WHITE)
    cv.rect(6, 12, 9, 13, GREY[0]), cv.rect(2, 9, 5, 9, GREY[0]), cv.rect(10, 9, 13, 9, GREY[0]), cv.rect(7, 7, 8, 8, GREY[1])
    cv.rect(*((10, 6, 13, 9), (6, 10, 9, 13), (2, 6, 5, 9), (6, 2, 9, 5))[f], GOLD[1])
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


def lamp(f):
    """A little lantern: how much light is left."""
    cv = Canvas(16, 16)
    a, b, c = ((WHITE, GOLD[0], GOLD[1]), (GOLD[2], PRED[0], PRED[1]))[f]
    cv.rect(6, 1, 9, 1, GREY[0]), cv.set(5, 2, GREY[0]), cv.set(10, 2, GREY[0])
    cv.rect(4, 3, 11, 4, GREY[0]), cv.rect(4, 4, 11, 4, GREY[1])
    cv.rect(4, 5, 11, 11, c), cv.rect(5, 5, 10, 10, b), cv.rect(6, 7, 8, 9, a)
    cv.rect(4, 5, 4, 11, GREY[1]), cv.rect(11, 5, 11, 11, GREY[1])
    cv.rect(3, 12, 12, 13, GREY[0]), cv.rect(3, 13, 12, 13, GREY[1])
    cv.outline(P_OUT)
    return cv


def bar(f, full=None):
    """16 px of the light's bar, 2 f of them full."""
    full = full or GOLD
    cv = Canvas(16, 8)
    cv.rect(0, 0, 15, 0, P_OUT), cv.rect(0, 7, 15, 7, P_OUT), cv.rect(0, 1, 15, 6, GREY[1])
    f *= 2
    if f:
        cv.rect(0, 1, f - 1, 6, full[1]), cv.rect(0, 1, f - 1, 2, full[0]), cv.rect(0, 6, f - 1, 6, full[2])
    return cv


def barred(f):
    return bar(f, [PINK, PRED[0], PRED[1]])


def barend(_f):
    cv = Canvas(8, 8)
    cv.rect(0, 1, 0, 6, P_OUT)
    return cv


def star(f):
    cv = Canvas(8, 8)
    a = (2, 1)[f]
    cv.rect(3, 4 - a - 1, 4, 4 + a, GOLD[0]), cv.rect(4 - a - 1, 3, 4 + a, 4, GOLD[0]), cv.rect(3, 3, 4, 4, WHITE)
    cv.outline(GOLD[2])
    return cv


# ---- light -------------------------------------------------------------------------------------------------------------------------
def glow_at(cv, cx, cy, steps):
    """Rings of light: steps = [(radius, index in GLOW)], the inner ones first; the seams are dithered."""
    for y in range(cv.h):
        for x in range(cv.w):
            d = math.hypot(x + 0.5 - cx, y + 0.5 - cy) + (0.35 if hs.checker(x, y) else -0.35)
            for r, k in steps:
                if d <= r:
                    cv.set(x, y, GLOW[k])
                    break


def fly(i):
    f, dim = i % 2, i // 2
    cv = Canvas(24, 24)
    glow_at(cv, 12, 12.5, [(5.4, 4), (7.0, 5)] if not dim else [(5.0, 5), (6.6, 6)])
    for s in (-1, 1):                                                           # wings of light
        y = 7.0 if f == 0 else 9.4
        hs.capsule(cv, 12 + s * 1.6, 11, 12 + s * (5.0 + f), y, 1.4, GLOW, flat=GLOW[3 + dim])
    b = GLOW[1 + dim]
    hs.ellipse(cv, 12, 13, 4.3, 4.0, [GLOW[0 + dim], GLOW[0 + dim], b, GLOW[2 + dim]])
    for x in (10, 13):
        cv.rect(x, 12, x, 13, None)                                            # the eyes: the night
    out = Canvas(16, 16)
    out.paste(cv, -4, -4)
    return out


def aura(f):
    cv = Canvas(24, 24)
    glow_at(cv, 12, 12.5, [(7.2, 5), (9.2, 6), (11, 7)] if not f else [(6.8, 6), (8.6, 7)])
    return cv


def halo(_f):
    cv = Canvas(48, 48)
    glow_at(cv, 24, 24, [(9, 5), (15, 6), (22.5, 7)])
    return cv


def halo_s(_f):
    cv = Canvas(32, 32)
    glow_at(cv, 16, 16, [(6, 5), (10, 6), (15, 7)])
    return cv


def mote(f):
    cv = Canvas(8, 8)
    if f == 0:
        cv.rect(3, 0, 4, 7, GLOW[3]), cv.rect(0, 3, 7, 4, GLOW[3]), cv.rect(2, 2, 5, 5, GLOW[2]), cv.rect(3, 1, 4, 6, GLOW[1])
        cv.rect(1, 3, 6, 4, GLOW[1]), cv.rect(3, 3, 4, 4, GLOW[0])
    elif f == 1:
        cv.rect(3, 1, 4, 6, GLOW[4]), cv.rect(1, 3, 6, 4, GLOW[4]), cv.rect(3, 2, 4, 5, GLOW[2]), cv.rect(2, 3, 5, 4, GLOW[2]), cv.rect(3, 3, 4, 4, GLOW[0])
    elif f == 2:
        cv.rect(2, 3, 5, 4, GLOW[4]), cv.rect(3, 2, 4, 5, GLOW[4]), cv.rect(3, 3, 4, 4, GLOW[1])
    else:
        cv.rect(3, 3, 4, 4, GLOW[2])
    return cv


def ring(_f):
    cv = Canvas(8, 8)
    cv.rect(3, 2, 4, 5, GLOW[3]), cv.rect(2, 3, 5, 4, GLOW[3]), cv.rect(3, 3, 4, 4, GLOW[1])
    return cv


def sprite_frame(name, i):
    if name in ("hero_dizzy", "hero_sleep", "hero_cheer"):
        return hero_front(i, name[5:])
    return globals()[name](i)


# ---- the glade at night -----------------------------------------------------------------------------------------------------------------
STAR = [(236, 240, 255), (150, 168, 216), (92, 110, 168)]
MOON = [(255, 252, 226), (246, 232, 184), (218, 196, 158)]
AIR = [(58, 78, 128), (40, 58, 106)]                                            # the light round the moon
WOOD = [(30, 58, 92), (22, 46, 78), (16, 34, 64)]                               # the trees far away
BARK = [(74, 66, 92), (54, 46, 74), (36, 30, 56), (24, 20, 42)]
LEAF = [(60, 104, 92), (38, 76, 78), (24, 52, 62), (16, 34, 48)]
SOD = [(82, 138, 96), (46, 96, 80), (28, 64, 66), (18, 42, 52)]
CAP = [(240, 150, 140), (178, 74, 96)]
BELL = (150, 170, 244)


def stars(_f=0):
    cv = Canvas(32, 8)
    cv.set(3, 2, STAR[1]), cv.set(6, 6, STAR[2])
    cv.rect(12, 3, 12, 3, STAR[0]), cv.set(11, 3, STAR[2]), cv.set(13, 3, STAR[2]), cv.set(12, 2, STAR[2]), cv.set(12, 4, STAR[2])
    cv.set(21, 5, STAR[2]), cv.set(18, 1, STAR[2])
    cv.set(28, 3, STAR[0])
    return cv


def moon(_f=0):
    cv = Canvas(40, 40)
    for y in range(40):
        for x in range(40):
            d = math.hypot(x + 0.5 - 20, y + 0.5 - 20) + (0.4 if hs.checker(x, y) else -0.4)
            if d < 19.4:
                cv.set(x, y, AIR[0] if d < 16 else AIR[1])
    hs.ellipse(cv, 20, 20, 12.4, 12.4, [MOON[0], MOON[0], MOON[1], MOON[2]])
    for x, y, r in ((15, 16, 2.4), (24, 14, 1.5), (22, 24, 3.0), (14, 25, 1.4), (28, 21, 1.2)):
        hs.ellipse(cv, x, y, r, r * 0.9, [MOON[2]] * 4, flat=MOON[2] if y > 20 else MOON[1])
    return cv


def wood(_f=0):
    """Two rows of round tree tops; 128 px, then again."""
    cv = Canvas(128, 56)
    rng = random.Random(8)
    rows = [(1, 12, [(x, 14 + rng.randint(-5, 6), 13 + rng.randint(-2, 3)) for x in range(6, 128, 18)]),
            (2, 30, [(x, 32 + rng.randint(-5, 4), 12 + rng.randint(-2, 3)) for x in range(0, 128, 16)])]
    for c, base, trees in rows:
        for x in range(128):
            for y in range(56):
                top = min([ty - math.sqrt(max(0, r * r - d * d)) if d < r else 99 for tx, ty, r in trees
                           for d in (min(abs(x + 0.5 - tx), 128 - abs(x + 0.5 - tx)),)] + [base + 10])
                if y >= top:
                    cv.set(x, y, WOOD[c])
                if c == 1 and top <= y < top + 1.2 and top < base + 9:
                    cv.set(x, y, WOOD[0])
    return cv


def trunk(_f=0):
    """The left tree; it repeats upward."""
    cv = Canvas(24, 32)
    for y in range(32):
        w = math.sin(y * math.pi / 16) * 0.9
        for x in range(24):
            cv.set(x, y, BARK[3])                                               # (no holes: the wood is behind it)
            if 2 + w <= x < 22 - w * 0.5:
                k = (x - 2) / 20.0
                c = BARK[3] if x < 3.2 + w or x >= 20.8 - w * 0.5 else BARK[2] if k < 0.4 else BARK[1] if k < 0.72 else BARK[0]
                if (x * 5 + (y // 5) * 7) % 13 == 0 and 3 < y % 11 < 9:
                    c = BARK[3] if k < 0.72 else BARK[1]
                cv.set(x, y, c)
    hs.ellipse(cv, 12, 14, 3.4, 4.4, [BARK[3]] * 4, flat=BARK[3])
    hs.ellipse(cv, 12.4, 14.6, 2.0, 3.0, [BARK[2]] * 4, flat=BARK[2])
    return cv


def root(_f=0):
    cv = Canvas(32, 16)
    for y in range(16):
        a = 4 - (y * y) / 40.0
        for x in range(32):
            if a <= x < 28 - a + (y * y) / 60.0:
                cv.set(x, y, BARK[3] if x < a + 1.2 or x >= 26.8 - a + (y * y) / 60.0 else BARK[2] if x < 13 else BARK[1])
    return cv


def leaves(cv, blobs, seed):
    rng = random.Random(seed)
    for x, y, r in blobs:
        hs.ellipse(cv, x, y, r, r * 0.86, [LEAF[1], LEAF[1], LEAF[2], LEAF[3]])
    for x, y, r in blobs:
        for _k in range(int(r * 0.9)):
            a, d = rng.uniform(0, 6.28), rng.uniform(0, r * 0.8)
            u, v = int(x + math.cos(a) * d), int(y + math.sin(a) * d * 0.86)
            c = LEAF[0] if v < y - r * 0.1 else LEAF[1] if v < y + r * 0.3 else LEAF[2]
            if cv.get(u, v) is not None and cv.get(u + 2, v) is not None:
                cv.rect(u, v, u + 2, v, c), cv.set(u + 1, v + 1, c)


def canopy(_f=0):
    cv = Canvas(72, 40)
    leaves(cv, [(4, 8, 13), (20, 4, 13), (38, 2, 12), (54, -1, 10), (12, 20, 11), (28, 15, 9), (2, 28, 9)], 3)
    return cv


def bush(_f=0):
    cv = Canvas(48, 32)
    leaves(cv, [(10, 22, 10), (24, 16, 13), (38, 22, 10), (17, 27, 10), (31, 27, 10)], 5)
    cv.rect(2, 30, 45, 31, LEAF[3])
    return cv


def grass(_f=0):
    """The glade's edge at the bottom: blades over the dark; 64 px, then again."""
    cv = Canvas(64, 24)
    rng = random.Random(21)
    cv.rect(0, 11, 63, 23, SOD[2])
    for x in range(64):
        cv.rect(x, (x * 7 // 5 + x * x // 9) % 3, x, 10, SOD[3])                # the dark behind the blades: the trees stand in it
    for k, c in ((3, SOD[3]), (2, SOD[1]), (1, SOD[0])):
        for i in range((22, 26, 15)[3 - k]):
            x, h = rng.randint(0, 63), rng.randint(5, 10) - (k == 1) * 2
            lean, y0 = rng.choice((-1, 0, 0, 1)), 13 + (3 - k) * 2
            for j in range(h):
                cv.set((x + (lean if j > h * 0.6 else 0)) % 64, y0 - j, c)
                if j < h * 0.5:
                    cv.set((x + 1) % 64, y0 - j, c)
    for y in range(18, 24):
        for x in range(64):
            if cv.get(x, y) == SOD[2] and hs.dither_ok(x, y, (y - 17) * 3):
                cv.set(x, y, SOD[3])
    return cv


def ground(_f=0):
    cv = Canvas(32, 8)
    cv.rect(0, 0, 31, 7, SOD[3])
    for x, y in ((3, 4), (4, 3), (13, 6), (19, 2), (20, 3), (21, 2), (28, 5)):
        cv.set(x, y, SOD[2])
    return cv


def shroom(_f=0):
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 8, 6.6, 5.0, [CAP[0], CAP[0], CAP[1], CAP[1]])
    cv.rect(1, 10, 14, 13, None), cv.rect(6, 10, 9, 15, CAP[1]), cv.rect(6, 10, 7, 15, CAP[0])
    for x, y in ((5, 6), (9, 5), (11, 8)):
        cv.rect(x, y, x + 1, y, BELL)
    return cv


def bells(_f=0):
    """Bluebells."""
    cv = Canvas(16, 24)
    for x0, h, s in ((5, 18, 1), (11, 13, -1)):
        for j in range(h):
            cv.set(x0 + (s if j > h - 4 else 0), 23 - j, SOD[1])
        for k in range(3):
            x, y = x0 + s * (2 if k < 2 else 1), 23 - h + 2 + k * 4
            cv.rect(x - 1, y, x + 1, y + 2, BELL), cv.set(x, y + 3, BELL), cv.set(x - 1, y, LEAF[0])
    return cv


def build_sheet(items, width, draw):
    cells, h = layout(items, width)
    im = Image.new("RGB", (width, h), hs.MAGENTA)
    for name, i, x, y, _w, _h, _g in cells:
        im.paste(draw(name, i).image(), (x, y))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(SPRITES, SHEET_W, sprite_frame),
             GLADE: build_sheet(BLOCKS, 256, lambda name, i: globals()[name](i))}
    for f, im in files.items():
        im.save(os.path.join(out, f))
        if preview:
            os.makedirs(os.path.join(ROOT, "build", "preview"), exist_ok=True)
            px = im.load()
            for y in range(im.height):
                for x in range(im.width):
                    if px[x, y] == hs.MAGENTA:
                        px[x, y] = (26, 40, 84)
            im.resize((im.width * 4, im.height * 4), Image.NEAREST).save(
                os.path.join(ROOT, "build", "preview", os.path.basename(f)))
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
