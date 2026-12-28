#!/usr/bin/env python3
"""Moose Curling: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and panorama is drawn here with
games/common/tools/house_style.py. The sheet layout (SPRITES) is shared with build_assets.py.

Writes, in the art folder (default games/moosecurling/art):
  sprites.png          the moose (one sheet for everybody: the rivals are its palettes and their hats), the stones, the
                       hats, the audience, the effects, the touch buttons' icons
  tiles/lake.png       the sheet of ice, the house, the snow and the forest, 512x640 (its first line is stage y -64)
  tiles/snow.png       the snowdrifts: the 16 tiles of an 8-px corner grid

    python3 games/moosecurling/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moosecurling/LICENSE.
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
SHEET_W, SHEET_H = 384, 304
# name, x, y, w, h, frames, palette group (hero: OBJ 0, players 2-4 = OBJ 1, 4, 5, the rivals = OBJ 7; props: OBJ 2;
# fx: OBJ 6)
SPRITES = [
    ("hero_idle", 0, 0, 48, 48, 2, "hero"),          # seen from the front
    ("hero_cheer", 96, 0, 48, 48, 2, "hero"),
    ("hero_sad", 192, 0, 48, 48, 2, "hero"),
    ("hero_aim", 0, 48, 48, 48, 2, "hero"),          # from behind, crouching at its stone
    ("hero_wind", 96, 48, 48, 48, 1, "hero"),        # pulled back
    ("hero_push", 144, 48, 48, 48, 1, "hero"),       # the long slide on its belly
    ("hero_glide", 192, 48, 48, 48, 2, "hero"),      # from the side, beside the stone, the broom up
    ("hero_sweep", 0, 96, 48, 48, 4, "hero"),
    ("hero_icon", 192, 96, 16, 16, 1, "hero"),       # the title's player slots, the results
    ("pebble", 208, 96, 8, 8, 1, "hero"),            # a stone still to be thrown
    ("stone", 0, 144, 24, 24, 4, "hero"),            # a quarter of a turn... the handle turns
    ("hat", 0, 168, 32, 24, 8, "props"),             # the rivals', in the ladder's order
    ("fan", 0, 192, 24, 24, 10, "props"),            # the audience: five animals, sitting and hopping
    ("fisher", 240, 192, 24, 32, 2, "props"),        # the beaver at its hole
    ("sock", 288, 192, 24, 16, 3, "props"),          # the wind: none, some, a lot (to the right)
    ("target", 0, 224, 32, 32, 2, "fx"),
    ("mark", 64, 224, 24, 24, 2, "fx"),              # where the stone will stop
    ("glow", 112, 224, 32, 32, 2, "fx"),             # a stone that counts
    ("dot", 176, 224, 8, 8, 2, "fx"),
    ("puff", 192, 224, 16, 16, 3, "fx"),
    ("chip", 240, 224, 8, 8, 2, "fx"),
    ("flake", 256, 224, 8, 8, 2, "fx"),
    ("gust", 272, 224, 16, 8, 1, "fx"),
    ("hand", 320, 224, 16, 16, 2, "fx"),
    ("dpad", 352, 224, 16, 16, 2, "fx"),             # its right arm lit
    ("num", 0, 256, 8, 16, 11, "fx"),                # + 0 .. 9, gold: the points
    ("plus", 96, 256, 16, 16, 1, "fx"),              # a free place on this phone
    ("tick", 112, 256, 8, 8, 3, "fx"),               # the ladder: beaten, now, not yet
    ("lock", 136, 256, 8, 8, 1, "fx"),
    ("pow", 144, 256, 32, 32, 2, "fx"),              # a knock
    ("confetti", 208, 256, 8, 8, 4, "fx"),
    ("shade", 240, 256, 32, 8, 1, "fx"),
    ("icon_curl", 0, 288, 16, 16, 1, "fx"),          # on the touch buttons (house_touch.h): the curl (to the right; flipped),
    ("icon_throw", 16, 288, 16, 16, 1, "fx"),        # the throw,
    ("icon_fast", 32, 288, 16, 16, 1, "fx"),         # held in the rival's turn: faster
]
Y0 = -64                                             # the panorama's first line, stage y
LAKE = ("tiles/lake.png", 512, 640)
SNOW = ("tiles/snow.png", 128, 8)

# ---- the colours ---------------------------------------------------------------------------------------------------------
OUT = (38, 22, 44)                                                              # the moose's outline
FUR = [(192, 136, 92), (156, 102, 70), (116, 72, 58), (82, 50, 52)]
HORN = [(252, 230, 182), (222, 184, 130), (170, 124, 88)]                       # antlers, muzzle
RED = [(255, 138, 100), (230, 60, 54), (160, 28, 52)]                           # scarf, broom, handle: the player's hue
ROCK = [(216, 222, 232), (164, 172, 190), (104, 112, 138)]                      # granite
WHITE = hs.HOUSE["white"][0]

P_OUT = (24, 20, 48)                                                            # props
GREY = (170, 184, 210)
GOLD = [(255, 224, 104), (214, 142, 38)]
CRIM = [(232, 70, 66), (150, 32, 62)]
BLUE = [(82, 150, 232), (40, 76, 168)]
GREEN = [(92, 176, 96), (38, 104, 80)]
BROWN = [(196, 134, 84), (124, 76, 60)]
CREAM = (252, 228, 190)
PURP = (134, 88, 190)

F_OUT = (28, 30, 66)                                                            # effects
ICE_FX = (176, 206, 236)
F_NAVY = [(120, 170, 210), (54, 84, 146)]
F_RED = [(255, 120, 104), (222, 48, 62), (140, 26, 60)]
F_GOLD = [(255, 240, 150), (252, 196, 58), (190, 112, 30)]
F_GREEN = (96, 196, 110)
F_SHADE = (142, 176, 212)


# ---- the moose ---------------------------------------------------------------------------------------------------------------
ANCHOR = {}                                          # (pose, frame) -> the brow's centre, for the hats (build_assets.py)


def limb(cv, ax, ay, bx, by, r=2.6):
    hs.capsule(cv, ax, ay, bx, by, r, FUR)


def hoof(cv, x, y):
    cv.rect(int(x) - 2, int(y), int(x) + 2, int(y) + 2, FUR[3])
    cv.rect(int(x) - 2, int(y), int(x) - 1, int(y), FUR[2])


def antler(cv, bx, by, s, lift=0):
    """One palm and its tines. bx, by: where it leaves the head; s: -1 left, 1 right."""
    cv_h = [HORN[0], HORN[0], HORN[1], HORN[2]]
    px, py = bx + s * 9.0, by - 5.0 - lift
    hs.capsule(cv, bx, by, px - s * 3, py + 2, 1.5, cv_h)
    for k, (tx, ty) in enumerate(((-3.2, -5.2), (1.0, -6.4), (5.0, -5.0), (7.2, -1.2))):
        hs.capsule(cv, px + s * tx * 0.4, py, px + s * tx, py + ty, 1.1, cv_h)
    hs.ellipse(cv, px + s * 0.8, py, 6.2, 3.3, cv_h)


def head_front(cv, cx, cy, mood, lift=0):
    antler(cv, cx - 5, cy - 6, -1, lift), antler(cv, cx + 5, cy - 6, 1, lift)
    for s in (-1, 1):                                               # the ears
        hs.capsule(cv, cx + s * 6, cy - 3, cx + s * 11, cy - 1 + (2 if mood == "sad" else 0), 1.9, FUR)
    hs.ellipse(cv, cx, cy - 1, 7.2, 8.0, FUR)
    hs.ellipse(cv, cx, cy + 7, 8.4, 6.2, [HORN[0], HORN[1], HORN[1], HORN[2]])
    x, y = int(cx), int(cy)
    for s in (-5, 4):                                               # the nostrils
        cv.rect(x + s, y + 5, x + s + 1, y + 6, FUR[3])
    if mood == "happy":
        for s in (-6, 2):
            cv.set(x + s, y - 1, OUT), cv.set(x + s + 1, y - 2, OUT), cv.set(x + s + 2, y - 2, OUT), cv.set(x + s + 3, y - 1, OUT)
        cv.rect(x - 3, y + 9, x + 3, y + 9, FUR[3]), cv.rect(x - 2, y + 10, x + 2, y + 11, RED[1])
    else:
        for s in (-5, 3):
            cv.rect(x + s, y - 3, x + s + 2, y, WHITE)
            cv.rect(x + s + (1 if s < 0 else 0), y - 2, x + s + (2 if s < 0 else 1), y, OUT)
            if mood == "sad":
                cv.rect(x + s, y - 3, x + s + 2, y - 3, FUR[1])
        if mood == "sad":
            cv.rect(x - 2, y + 9, x + 2, y + 9, FUR[3]), cv.set(x - 3, y + 10, FUR[3]), cv.set(x + 3, y + 10, FUR[3])
        else:
            cv.rect(x - 2, y + 10, x + 2, y + 10, FUR[3]), cv.set(x - 3, y + 9, FUR[3]), cv.set(x + 3, y + 9, FUR[3])


def scarf(cv, cx, cy, w, tail=0):
    for y in range(4):
        for x in range(-w, w + 1):
            cv.set(int(cx) + x, int(cy) + y + (1 if abs(x) < w - 2 else 0), RED[0] if y == 0 else RED[1] if y < 3 else RED[2])
    if tail:
        for y in range(7):
            for x in range(4):
                cv.set(int(cx) + tail + x, int(cy) + 4 + y, RED[2] if x == 3 or y % 3 == 2 else RED[1])


def broom_line(cv, ax, ay, bx, by):
    n = int(max(abs(bx - ax), abs(by - ay))) + 1
    for i in range(n + 1):
        x, y = ax + (bx - ax) * i / n, ay + (by - ay) * i / n
        cv.set(int(x), int(y), HORN[0]), cv.set(int(x) + 1, int(y), HORN[2])


def moose(pose, f=0):
    cv = Canvas(48, 48)
    if pose == "idle":
        for x in (19, 29):
            limb(cv, x, 38, x, 43, 2.8), hoof(cv, x, 44)
        hs.ellipse(cv, 24, 35 + f * 0.5, 9.5, 8.5, FUR)
        limb(cv, 15.5, 32 + f, 13.5, 40 + f, 2.4), limb(cv, 32.5, 32 + f, 34.5, 40 + f, 2.4)
        scarf(cv, 24, 29 + f, 7, 3)
        head_front(cv, 24, 18 + f, "calm")
        ANCHOR[(pose, f)] = (24, 12 + f)
    elif pose == "cheer":
        dy = -3 * f
        for x, k in ((18, -1), (30, 1)):
            limb(cv, 24 + k * 5, 38 + dy, x, 43 + dy, 2.8), hoof(cv, x, 44 + dy)
        hs.ellipse(cv, 24, 35 + dy, 9.5, 8.5, FUR)
        limb(cv, 16, 33 + dy, 8, 27 + dy, 2.4), limb(cv, 32, 33 + dy, 40, 27 + dy, 2.4)
        hs.ellipse(cv, 7.5, 25.5 + dy, 2.4, 2.4, FUR, flat=FUR[3]), hs.ellipse(cv, 40.5, 25.5 + dy, 2.4, 2.4, FUR, flat=FUR[3])
        scarf(cv, 24, 29 + dy, 7, 3)
        head_front(cv, 24, 19 + dy, "happy")
        ANCHOR[(pose, f)] = (24, 13 + dy)
    elif pose == "sad":
        for x in (17, 31):
            limb(cv, 24, 40, x, 43, 3.0), hoof(cv, x, 44)
        hs.ellipse(cv, 24, 37, 10.5, 7.5, FUR)
        limb(cv, 15, 35, 14, 43, 2.4), limb(cv, 33, 35, 34, 43, 2.4)
        scarf(cv, 24, 32 + f, 7, 3)
        head_front(cv, 24, 21 + f, "sad", -2)
        ANCHOR[(pose, f)] = (24, 15 + f)
    elif pose in ("aim", "wind", "push"):                           # from behind; the stone lies above, between the antlers
        dy = {"aim": f, "wind": 4, "push": 0}[pose]
        if pose == "push":                                          # on its belly, one leg far behind
            limb(cv, 19, 33, 17, 44, 2.8), limb(cv, 29, 33, 34, 40, 2.8)
            hoof(cv, 17, 44), hoof(cv, 34, 40)
            hs.ellipse(cv, 24, 28, 9.0, 8.5, FUR)
            limb(cv, 17, 22, 13, 13, 2.3), limb(cv, 31, 22, 34, 13, 2.3)
        else:
            for s in (-1, 1):
                limb(cv, 24 + s * 6, 36, 24 + s * 11, 41, 3.2), hoof(cv, 24 + s * 12, 43)
            hs.ellipse(cv, 24, 32 + dy * 0.7, 10.5, 9.0, FUR)
            limb(cv, 15, 26 + dy, 15, 17 + dy, 2.3), limb(cv, 33, 26 + dy, 33, 17 + dy, 2.3)
        hs.ellipse(cv, 24, (37 + dy * 0.5) if pose != "push" else 34, 2.6, 2.4, [HORN[0], HORN[0], HORN[1], HORN[2]])     # its tail
        y = 15 + dy - (2 if pose == "push" else 0)
        scarf(cv, 24, y + 6, 6, -5)
        antler(cv, 19, y - 3, -1), antler(cv, 29, y - 3, 1)
        for s in (-1, 1):
            hs.capsule(cv, 24 + s * 6, y - 1, 24 + s * 10, y, 1.8, FUR)
        hs.ellipse(cv, 24, y + 0.5, 6.8, 6.6, FUR)
        ANCHOR[(pose, f)] = (24, y - 3)
    else:                                                           # from the side, going up the ice beside the stone
        sweep = pose == "sweep"
        b = (0, 1, 0, 1)[f] if sweep else f
        step = ((-4, 4), (0, 1), (4, -4), (1, 0))[f] if sweep else ((-1, 2), (1, 1))[f]
        for k, s in zip((14, 20), step):
            limb(cv, k + 1, 37, k + s, 42, 2.6), hoof(cv, k + s, 44)
        hs.ellipse(cv, 17, 32 + b * 0.5, 8.4, 8.6, FUR)
        hx = 38 + (-5, 0, 5, 0)[f] if sweep else 36
        hy = 41 if sweep else 13
        if sweep:
            broom_line(cv, 21, 27 + b, hx, hy)
            cv.rect(hx - 4, hy, hx + 4, hy + 3, RED[1]), cv.rect(hx - 4, hy, hx + 4, hy, RED[0])
            for x in range(hx - 4, hx + 5):
                cv.set(x, hy + 4, HORN[0] if (x + f) % 2 else HORN[1])
            limb(cv, 19, 29 + b, 27, 32 + b, 2.3)
        else:
            broom_line(cv, 27, 38 + f, 36, 16 + f)
            cv.rect(32, 12 + f, 40, 15 + f, RED[1]), cv.rect(32, 12 + f, 40, 12 + f, RED[0])
            for x in range(32, 41):
                cv.set(x, 11 + f, HORN[0] if x % 2 else HORN[1])
            limb(cv, 19, 30 + b, 29, 31 + b, 2.3)
        scarf(cv, 18, 25 + b, 6, -9)
        x, y = 19, 14 + b                                           # the head, its long nose to the right
        antler(cv, x - 3, y - 4, -1), antler(cv, x + 3, y - 4, 1)
        hs.capsule(cv, x - 5, y, x - 9, y + 2, 1.8, FUR)
        hs.ellipse(cv, x, y + 1, 7.0, 7.4, FUR)
        hs.ellipse(cv, x + 8, y + 5.5, 6.6, 5.0, [HORN[0], HORN[1], HORN[1], HORN[2]])
        cv.rect(x + 11, y + 3, x + 12, y + 4, FUR[3]), cv.rect(x + 5, y + 8, x + 10, y + 8, FUR[3])
        cv.rect(x + 2, y - 2, x + 4, y + 1, WHITE), cv.rect(x + 3, y - 1, x + 4, y + 1, OUT)
        ANCHOR[(pose, f)] = (x, y - 4)
    cv.outline(OUT)
    return cv


def hero_icon():
    cv = Canvas(16, 16)
    for s in (0, 1):
        for x, y, h in ((1, 3, 3), (3, 2, 4), (5, 4, 2)):
            xx = 15 - x if s else x
            cv.rect(xx, y - 1, xx, y + h - 1, HORN[0] if not s else HORN[1])
    hs.ellipse(cv, 8, 8, 4.6, 4.4, FUR)
    hs.ellipse(cv, 8, 11.4, 5.0, 3.2, [HORN[0], HORN[1], HORN[1], HORN[2]])
    cv.rect(5, 6, 6, 7, WHITE), cv.rect(9, 6, 10, 7, WHITE)
    cv.set(6, 7, OUT), cv.set(9, 7, OUT)
    cv.set(5, 11, FUR[3]), cv.set(10, 11, FUR[3])
    cv.rect(4, 14, 11, 14, RED[1])
    cv.outline(OUT)
    return cv


def stone(f):
    """A curling stone from a little above: granite, a coloured cap and its handle, turned by f eighths."""
    cv = Canvas(24, 24)
    for y in range(24):                                             # its side, then its top
        for x in range(24):
            X, Y = x + 0.5 - 12, y + 0.5 - 13.5
            if math.hypot(X, Y / 0.92) <= 9.2:
                cv.set(x, y, ROCK[2])
    for y in range(24):
        for x in range(24):
            X, Y = x + 0.5 - 12, y + 0.5 - 11.2
            r = math.hypot(X, Y / 0.9)
            if r <= 9.2:
                d = (X * hs.LIGHT_DIR[0] + Y * hs.LIGHT_DIR[1]) / 9.2
                cv.set(x, y, ROCK[0] if d > 0.5 else ROCK[1] if d > -0.62 else ROCK[2])
            if r <= 5.7:
                cv.set(x, y, RED[1] if X + Y < 3 else RED[2])
    a = math.pi / 4 * f + 0.2
    for i in range(-14, 15):                                        # the handle: a bar across the cap
        x, y = 12 + math.cos(a) * i * 0.32, 10.2 + math.sin(a) * i * 0.29
        for dx in (0, 1):
            for dy in (0, 1):
                cv.set(int(x - 0.5) + dx, int(y - 0.5) + dy, RED[0])
    x, y = 12 + math.cos(a) * 4.2, 10.2 + math.sin(a) * 3.8
    cv.rect(int(x - 0.5), int(y - 0.5), int(x + 0.5), int(y + 0.5), WHITE)
    cv.outline(OUT)
    return cv


def pebble():
    cv = Canvas(8, 8)
    hs.ellipse(cv, 4, 4.3, 2.9, 2.6, ROCK + [ROCK[2]])
    cv.rect(3, 3, 4, 4, RED[1]), cv.set(3, 3, RED[0])
    cv.outline(OUT)
    return cv


# ---- the hats: 32x24, worn at (16, 20), between the antlers ------------------------------------------------------------------
def hat(k):
    cv = Canvas(32, 24)
    if k == 0:                                                      # Twig: a knitted cap with a bobble
        for y in range(11, 20):
            w = int(6.4 * math.sqrt(max(0, 1 - ((19 - y) / 9.5) ** 2)))
            cv.rect(16 - w, y, 15 + w, y, GREEN[0] if y % 4 < 2 else GREEN[1])
        cv.rect(9, 18, 22, 20, CREAM), hs.ellipse(cv, 16, 9.5, 2.8, 2.8, [WHITE, WHITE, GREY, GREY])
    elif k == 1:                                                    # Flurry: earmuffs
        for x in range(8, 25):
            y = 16 - int(4 * math.sqrt(max(0, 1 - ((x - 16) / 8.5) ** 2)))
            cv.rect(x, y, x, y + 1, PURP)
        hs.ellipse(cv, 7.5, 19, 3.6, 4, [WHITE, WHITE, CREAM, GREY]), hs.ellipse(cv, 24.5, 19, 3.6, 4, [WHITE, WHITE, CREAM, GREY])
    elif k == 2:                                                    # Hook: a fisherman's hat, a fly in it
        cv.rect(11, 12, 21, 18, GOLD[0]), cv.rect(18, 12, 21, 18, GOLD[1]), cv.rect(11, 16, 21, 17, BROWN[1])
        cv.rect(7, 18, 25, 20, GOLD[0]), cv.rect(7, 20, 25, 20, GOLD[1])
        cv.rect(12, 13, 13, 15, CRIM[0]), cv.set(14, 12, WHITE)
    elif k == 3:                                                    # Gusty: a pilot's cap and goggles
        for y in range(11, 21):
            w = int(7.4 * math.sqrt(max(0, 1 - ((20 - y) / 10.5) ** 2)))
            cv.rect(16 - w, y, 15 + w, y, BROWN[0] if y < 15 else BROWN[1])
        for cx in (12, 20):
            hs.ellipse(cv, cx, 17.5, 3.4, 2.9, [WHITE, BLUE[0], BLUE[0], BLUE[1]])
        cv.rect(15, 17, 16, 18, GOLD[1])
    elif k == 4:                                                    # Crystal: a tiara of ice
        cv.rect(9, 17, 22, 20, BLUE[0]), cv.rect(9, 17, 22, 17, WHITE)
        for x, h in ((9, 4), (12, 6), (15, 9), (18, 6), (21, 4)):
            for i in range(h):
                cv.rect(x + (1 if i > h - 3 else 0), 16 - i, x + 1, 16 - i, WHITE if i > h - 4 else GREY)
        cv.rect(15, 18, 16, 19, PURP)
    elif k == 5:                                                    # Timber: a lumberjack's cap, checked, its flaps up
        for y in range(11, 21):
            for x in range(8, 24):
                if abs(x - 15.5) < 7.8 - max(0, 13 - y):
                    cv.set(x, y, CRIM[0] if (x // 3 + y // 3) % 2 else CRIM[1])
        cv.rect(7, 16, 10, 20, CREAM), cv.rect(21, 16, 24, 20, CREAM), cv.rect(11, 19, 20, 20, P_OUT)
    elif k == 6:                                                    # Old Frost: a big fur hat
        hs.ellipse(cv, 16, 14, 10, 6.6, [WHITE, GREY, GREY, BLUE[1]])
        for x in range(7, 26, 3):
            cv.set(x, 10 + (x * 7) % 6, WHITE), cv.set(x + 1, 13 + (x * 5) % 5, WHITE)
        cv.rect(14, 15, 17, 18, GOLD[0]), cv.rect(16, 16, 17, 18, GOLD[1])
    else:                                                           # King Antler: a crown
        cv.rect(9, 15, 22, 20, GOLD[0]), cv.rect(18, 15, 22, 20, GOLD[1]), cv.rect(9, 20, 22, 20, GOLD[1])
        for x in (9, 15, 21):
            cv.rect(x, 10, x + 1, 15, GOLD[0]), cv.set(x, 9, WHITE)
            cv.rect(x - 1 if x > 9 else x, 13, x + 2 if x < 21 else x + 1, 14, GOLD[0])
        cv.rect(11, 17, 12, 18, CRIM[0]), cv.rect(15, 17, 16, 18, BLUE[0]), cv.rect(19, 17, 20, 18, CRIM[0])
    cv.outline(P_OUT)
    return cv


# ---- the audience ---------------------------------------------------------------------------------------------------------------
def fan(i):
    """Five animals in the snow: hare, fox, owl, bear, beaver; sitting, then hopping."""
    kind, f = i // 2, i % 2
    cv = Canvas(24, 24)
    dy = -3 * f
    ramp = [[WHITE, WHITE, GREY, GREY], [GOLD[0], GOLD[1], GOLD[1], BROWN[1]], [CREAM, BROWN[0], BROWN[0], BROWN[1]],
            [CREAM, CREAM, GREY, GREY], [BROWN[0], BROWN[0], BROWN[1], BROWN[1]]][kind]
    knit = (CRIM, BLUE, GREEN, CRIM, BLUE)[kind]
    if kind == 0:
        for s in (-1, 1):
            hs.capsule(cv, 12 + s * 2.4, 8 + dy, 12 + s * (3.4 + f), 3 + dy, 1.5, ramp)
    elif kind == 1:
        for s in (-1, 1):
            for k in range(5):
                cv.rect(12 + s * 5 - (k // 2), 3 + k + dy, 12 + s * 5 + (k // 2), 3 + k + dy, ramp[1])
    elif kind == 2:
        for s in (-1, 1):
            cv.rect(12 + s * 5, 4 + dy, 12 + s * 5 + 1, 7 + dy, ramp[2])
    else:
        for s in (-1, 1):
            hs.ellipse(cv, 12 + s * 5, 6 + dy, 2.3, 2.3, ramp)
    hs.ellipse(cv, 12, 18 + dy * 0.7, 7.0, 5.4, ramp)
    hs.ellipse(cv, 12, 10 + dy, 6.8, 5.8, ramp)
    y = 9 + dy
    if kind == 2:
        for s in (-3, 3):
            hs.ellipse(cv, 12 + s, y + 0.5, 2.6, 2.6, ramp, flat=WHITE), cv.rect(11 + s, y, 12 + s, y + 1, P_OUT)
        cv.rect(11, y + 2, 12, y + 4, GOLD[0])
    else:
        if kind in (1, 3, 4):
            hs.ellipse(cv, 12, y + 3.6, 3.2, 2.2, ramp, flat=WHITE if kind == 1 else CREAM)
        cv.rect(8, y - 1, 8, y + 1, P_OUT), cv.rect(15, y - 1, 15, y + 1, P_OUT)
        cv.rect(11, y + 2, 12, y + 2, P_OUT)
        if kind == 4 or kind == 0:
            cv.rect(11, y + 4, 12, y + 5, WHITE)
    cv.rect(6, 14 + dy, 17, 16 + dy, knit[0]), cv.rect(6, 16 + dy, 17, 16 + dy, knit[1])
    if f:
        for s in (-1, 1):
            hs.capsule(cv, 12 + s * 6, 16 + dy, 12 + s * 9.5, 11 + dy, 1.6, ramp)
    cv.outline(P_OUT)
    return cv


def fisher(f):
    """The beaver fishing at its hole: a stone bounces off its tub. The tub's middle: (12, 22)."""
    cv = Canvas(24, 32)
    hs.ellipse(cv, 12, 22, 11, 9.2, BROWN * 2, flat=BLUE[1])
    for y in range(32):                                             # the wooden tub around the water
        for x in range(24):
            r = math.hypot((x + 0.5 - 12) / 11, (y + 0.5 - 22) / 9.2)
            if 0.72 < r <= 1:
                a = int((math.atan2(y - 22, x - 12) + 3.2) * 4)
                cv.set(x, y, BROWN[1] if a % 3 == 0 or y > 27 else BROWN[0])
    hs.ellipse(cv, 12, 14 - f, 6.2, 6.4, [BROWN[0], BROWN[0], BROWN[1], BROWN[1]])
    cv.rect(7, 5 - f, 16, 8 - f, GOLD[0]), cv.rect(5, 8 - f, 18, 9 - f, GOLD[1])
    cv.rect(9, 11 - f, 9, 12 - f, P_OUT), cv.rect(14, 11 - f, 14, 12 - f, P_OUT)
    cv.rect(10, 14 - f, 13, 14 - f, P_OUT), cv.rect(11, 15 - f, 12, 17 - f, WHITE)
    cv.rect(6, 18 - f, 17, 20 - f, GREEN[0]), cv.rect(6, 20 - f, 17, 20 - f, GREEN[1])
    cv.outline(P_OUT)
    return cv


def sock(f):
    cv = Canvas(24, 16)
    cv.rect(2, 1, 3, 15, BROWN[1])
    for i in range(17):
        x, y = 4 + i, 3 + (i * i // (26, 60, 400)[f])
        if f == 0:
            x = 4 + i // 3
            y = 3 + i * 10 // 16
        w = 6 - i // 5
        for k in range(w):
            cv.set(x, min(15, y + k), CRIM[0] if (i // 4) % 2 == 0 else WHITE)
    cv.outline(P_OUT)
    return cv


# ---- the effects -----------------------------------------------------------------------------------------------------------------
def ring(cv, cx, cy, r0, r1, c, gap=None, phase=0.0):
    for y in range(cv.h):
        for x in range(cv.w):
            d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
            if r0 <= d <= r1:
                a = (math.atan2(y + 0.5 - cy, x + 0.5 - cx) / (2 * math.pi) * (gap or 1) + phase) % 1.0
                if not gap or a < 0.62:
                    cv.set(x, y, c)


def target(f):
    cv = Canvas(32, 32)
    r = 11 - f
    ring(cv, 16, 16, r - 1.6, r + 0.4, F_RED[1])
    for dx, dy in ((0, -1), (0, 1), (-1, 0), (1, 0)):
        for k in range(r - 3, r + 4):
            for w in (0, -1):
                cv.set(16 + dx * k + (w if dx == 0 else 0) - (1 if dx < 0 else 0), 16 + dy * k + (w if dy == 0 else 0) - (1 if dy < 0 else 0), WHITE)
    cv.rect(15, 15, 16, 16, F_RED[1])
    cv.outline(F_OUT)
    return cv


def mark(f):
    cv = Canvas(24, 24)
    ring(cv, 12, 12, 7.4, 9.3, F_GOLD[1], 8, f * 0.5)
    ring(cv, 12, 12, 0, 1.6, F_GOLD[0])
    cv.outline(F_OUT)
    return cv


def glow(f):
    cv = Canvas(32, 32)
    ring(cv, 16, 16, 11.4, 13.2 + f, F_GOLD[0 if f else 1])
    return cv


def dot(f):
    cv = Canvas(8, 8)
    hs.ellipse(cv, 4, 4, 1.8 - f * 0.6, 1.8 - f * 0.6, F_NAVY * 2, flat=F_NAVY[1])
    return cv


def puff(f):
    cv = Canvas(16, 16)
    for k in range(5):
        a = k * 1.3 + f
        hs.ellipse(cv, 8 + math.cos(a) * (2 + f * 1.8), 9 + math.sin(a) * (1.5 + f), 3.4 - f * 0.8, 3.0 - f * 0.8,
                   [WHITE, WHITE, WHITE, ICE_FX])
    if f == 2:
        for y in range(16):
            for x in range(16):
                if not hs.checker(x, y):
                    cv.set(x, y, None)
    return cv


def hand(f):
    cv = Canvas(16, 16)
    y = 2 + f * 2
    cv.rect(6, y, 7, y + 7, WHITE)
    cv.rect(4, y + 5, 12, y + 10, WHITE), cv.rect(3, y + 6, 4, y + 9, WHITE)
    for x in (8, 10, 12):
        cv.rect(x, y + 4, x, y + 6, ICE_FX)
    cv.rect(5, y + 10, 11, y + 11, ICE_FX)
    cv.outline(F_OUT)
    return cv


def dpad(f):
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            if (6 <= x <= 9 and 2 <= y <= 13) or (6 <= y <= 9 and 2 <= x <= 13):
                cv.set(x, y, F_GOLD[1] if x >= 10 and f else WHITE if x + y < 15 else ICE_FX)
    cv.outline(F_OUT)
    return cv


def num(k):
    cv = Canvas(8, 16)
    g = hs.FONT["+" if k == 0 else str(k - 1)]
    for y, row in enumerate(g[:7]):
        for x, c in enumerate(row[:5]):
            if c == "#":
                cv.rect(1 + x, 1 + y * 2, 1 + x, 2 + y * 2, F_GOLD[0] if y < 3 else F_GOLD[1])
    cv.outline(F_OUT)
    return cv


def plus():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 8, 6.6, 6.6, [F_NAVY[0], F_NAVY[1], F_NAVY[1], F_NAVY[1]])
    cv.rect(7, 4, 8, 11, WHITE), cv.rect(4, 7, 11, 8, WHITE)
    cv.outline(F_OUT)
    return cv


def tick(k):
    cv = Canvas(8, 8)
    c = (F_GOLD[1], WHITE, F_NAVY[1])[k]
    for y in range(8):
        for x in range(8):
            if abs(x - 3.5) + abs(y - 3.5) <= 3:
                cv.set(x, y, c)
    if k == 0:
        cv.set(3, 2, F_GOLD[0]), cv.set(2, 3, F_GOLD[0])
    cv.outline(F_OUT)
    return cv


def lock():
    cv = Canvas(8, 8)
    cv.rect(1, 3, 6, 6, F_GOLD[1]), cv.rect(2, 1, 5, 1, ICE_FX), cv.rect(2, 1, 2, 2, ICE_FX), cv.rect(5, 1, 5, 2, ICE_FX)
    cv.set(3, 4, F_OUT), cv.set(4, 4, F_OUT)
    return cv


def pow_(f):
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            X, Y = x + 0.5 - 16, y + 0.5 - 16
            r, a = math.hypot(X, Y), math.atan2(Y, X)
            m = abs(((a / (2 * math.pi) * 9) + 0.25 * f) % 1.0 - 0.5) * 2
            R = (11 + 3 * f) * (0.55 + 0.45 * m)
            if (4 + f * 5) * (0.6 + 0.4 * m) <= r <= R:
                cv.set(x, y, WHITE if r < R * 0.72 else F_GOLD[0] if r < R * 0.88 else F_GOLD[1])
    return cv


def confetti(k):
    cv = Canvas(8, 8)
    c = (F_RED[1], F_GOLD[1], F_NAVY[0], F_GREEN)[k]
    if k & 1:
        cv.rect(2, 3, 5, 4, c)
    else:
        cv.rect(3, 2, 4, 5, c)
    return cv


def icon(kind):
    cv = Canvas(16, 16)
    if kind == "curl":                                              # an arrow that bends to the right
        for i in range(20):
            a = math.pi * (1.0 - i / 19.0 * 0.5)
            x, y = 9 + math.cos(a) * 6, 13 - math.sin(a) * 8
            cv.rect(int(x), int(y), int(x) + 1, int(y) + 1, WHITE)
        for k in range(5):
            cv.rect(9 + k, 5 - (4 - k), 9 + k, 6 + (4 - k), WHITE)
    elif kind == "fast":                                            # two arrow heads
        for x in (2, 8):
            for k in range(5):
                cv.rect(x + k, 3 + k, x + k, 12 - k, WHITE)
    else:                                                           # a stone, an arrow over it
        hs.ellipse(cv, 8, 11.5, 5.6, 3.4, [WHITE, ICE_FX, F_SHADE, F_SHADE])
        cv.rect(6, 10, 9, 11, F_RED[1]), cv.rect(6, 10, 8, 10, F_RED[0])
        for k in range(4):
            cv.rect(7 - k, 1 + k, 8 + k, 1 + k, F_GOLD[0] if k < 2 else F_GOLD[1])
        cv.rect(7, 5, 8, 7, F_GOLD[1])
    cv.outline(F_OUT)
    return cv


def shade():
    cv = Canvas(32, 8)
    hs.ellipse(cv, 16, 4, 13, 3.4, F_NAVY * 2, flat=F_SHADE)
    return cv


def small(name, i):
    cv = Canvas(16 if name == "gust" else 8, 8)
    if name == "chip":
        cv.rect(2, 3, 4 + i, 4, WHITE), cv.rect(3, 5, 4, 5, ICE_FX)
    elif name == "flake":
        if i:
            cv.rect(3, 3, 4, 4, WHITE)
        else:
            cv.rect(3, 2, 4, 5, WHITE), cv.rect(2, 3, 5, 4, WHITE)
    else:
        cv.rect(1, 3, 13, 3, WHITE), cv.rect(5, 4, 15, 4, ICE_FX)
    return cv


def sprite_frame(name, i):
    if name.startswith("hero_") and name != "hero_icon":
        return moose(name[5:], i)
    f = {"stone": stone, "hat": hat, "fan": fan, "fisher": fisher, "sock": sock, "target": target, "mark": mark, "glow": glow,
         "dot": dot, "puff": puff, "hand": hand, "dpad": dpad, "num": num, "tick": tick, "pow": pow_,
         "confetti": confetti}
    if name in f:
        return f[name](i)
    if name in ("chip", "flake", "gust"):
        return small(name, i)
    if name.startswith("icon_"):
        return icon(name[5:])
    return {"hero_icon": hero_icon, "pebble": pebble, "plus": plus, "lock": lock, "shade": shade}[name]()


# ---- the lake: 512x640, x is the stage's modulo 512, the first line is stage y Y0 ------------------------------------------------
ICE = [(222, 238, 248), (208, 229, 243), (194, 219, 238)]
LINE = (150, 184, 216)
RING_B, RING_W, RING_R, BUTTON = (146, 190, 226), (232, 243, 250), (238, 164, 162), (250, 214, 130)
HOG = (232, 128, 132)
SNOWC = [(250, 252, 255), (228, 238, 248), (198, 216, 236), (164, 188, 218)]
PINE = [(110, 166, 142), (62, 120, 112), (38, 84, 92), (28, 56, 76)]
TRUNK = (92, 66, 68)
FAR = [(52, 98, 108), (38, 84, 92)]
TEE = (160, 104)
LANE = (70, 250)


def pine(tall, far=False):
    """A snowy pine from the front, 32 x 48 or 40; far: in the wood's shade, so that the score reads over it."""
    cv = Canvas(32, 48)
    base = 44
    cv.rect(14, base - 4, 17, base + 1, TRUNK)
    tiers = 4 if tall else 3
    for k in range(tiers):
        y1 = base - 4 - k * 9
        w1 = 14.5 - k * (2.7 if tall else 3.4)
        for y in range(y1 - 15, y1 + 1):
            w = w1 * (y - y1 + 16) / 16.0
            for x in range(32):
                X = x + 0.5 - 16
                jag = (x * 5 + k * 3) % 4 if y > y1 - 3 else 0
                if abs(X) <= w and y + jag <= y1:
                    e = X / max(1.0, w)
                    if far:
                        cv.set(x, y, PINE[3] if y + jag >= y1 - 1 else FAR[0] if e < -0.35 and y < y1 - 7 else FAR[1])
                        continue
                    c = SNOWC[0] if e < -0.1 and y < y1 - 9 + (x % 3) else SNOWC[1] if e < 0.15 and y < y1 - 8 + (x % 3) else \
                        PINE[0] if e < -0.35 else PINE[1] if e < 0.3 else PINE[2]
                    cv.set(x, y, PINE[3] if y + jag >= y1 - 1 else c)
    cv.outline(PINE[3])
    return cv


def lake():
    W, H = LAKE[1], LAKE[2]
    cv = Canvas(W, H)

    def put(x, y, c):                                               # stage coordinates
        cv.set(x % W, y - Y0, c)

    rng = random.Random(4)
    land = [[SNOWC[0]] * 64 for _ in range(64)]                     # the snow: a 64-px pattern
    for _ in range(14):
        x, y, w = rng.randint(0, 63), rng.randint(0, 63), rng.randint(5, 12)
        for k in range(w):
            land[y][(x + k) % 64] = SNOWC[1]
        for k in range(2, w - 2):
            land[(y + 1) % 64][(x + k) % 64] = SNOWC[1]
    ice = [[ICE[0]] * 32 for _ in range(32)]                        # the ice: pebbled, polished in long strokes
    for _ in range(9):
        ice[rng.randint(0, 31)][rng.randint(0, 31)] = ICE[1]
    for x, y, n in ((5, 3, 11), (21, 14, 9), (12, 25, 6)):
        for k in range(n):
            ice[(y + k) % 32][x] = ICE[1]
    for y in range(Y0, Y0 + H):
        for x in range(-96, 416):
            if LANE[0] <= x < LANE[1] and y >= 33:
                put(x, y, ice[(y - Y0) % 32][x % 32])
            else:
                put(x, y, land[(y - Y0) % 64][x % 64])
    # the house, painted under the ice; the lines
    for y in range(TEE[1] - 60, TEE[1] + 60):
        for x in range(TEE[0] - 60, TEE[0] + 60):
            r = math.hypot(x + 0.5 - TEE[0], y + 0.5 - TEE[1])
            c = BUTTON if r < 7 else RING_W if r < 8 else RING_R if r < 20 else RING_W if r < 40 else RING_B if r < 60 else None
            if c:
                if ice[(y - Y0) % 32][x % 32] == ICE[1]:
                    c = tuple(max(0, v - 8) for v in c)
                put(x, y, c)
    for y in range(44, 576):
        for x in (159, 160):
            if math.hypot(x + 0.5 - TEE[0], y + 0.5 - TEE[1]) > 8:
                put(x, y, LINE)
    for x in range(*LANE):
        if math.hypot(x + 0.5 - TEE[0], 0.5) > 8:
            put(x, 104, LINE)
        put(x, 44, LINE)
        for y in (289, 290, 291):
            put(x, y, HOG)
        put(x, 499, LINE)
    for s in (-1, 1):                                               # the hack: two rubber wedges
        for y in range(504, 512):
            for x in range(6):
                put(160 + s * 10 - 3 + x, y, (96, 104, 140) if y < 506 else (62, 68, 104))
    # the snowbanks along the ice and behind the house
    for y in range(33, 576):
        wob = (0, 1, 1, 2, 2, 1, 1, 0)[(y // 4) % 8]
        for k in range(9):
            c = SNOWC[3] if k == 0 else SNOWC[2] if k < 2 + wob else SNOWC[1] if k < 5 + wob else SNOWC[0]
            put(LANE[0] - 1 - k, y, c)
            c = SNOWC[3] if k == 0 else SNOWC[1] if k < 3 + wob else SNOWC[0]
            put(LANE[1] + k, y, c)
    for x in range(LANE[0] - 6, LANE[1] + 6):
        wob = (0, 1, 1, 2, 2, 1, 1, 0)[(x // 4) % 8]
        for k in range(10):
            y = 33 - k
            put(x, y, SNOWC[3] if k < 2 else SNOWC[2] if k < 4 + wob else SNOWC[1] if k < 7 + wob else SNOWC[0])
    # the forest: rows of pines on both sides, a dense one behind the house (the score is over it)
    big, low, far = pine(True), pine(False), pine(True, True)

    def tree(cv2, x, y):                                            # x, y: its cell's corner
        for yy in range(48):
            for xx in range(32):
                c = cv2.get(xx, yy)
                if c is not None and Y0 <= y + yy < Y0 + H:
                    put(x + xx, y + yy, c)

    for y in range(Y0, 6):                                          # the shade between the trunks
        for x in range(-96, 416):
            put(x, y, PINE[3])
    for row in range(-2, 3):
        y = -72 + (row + 1) * 24
        if y + 46 > 26:
            continue
        for x in range(-96, 416, 32):
            tree(far, x + (16 if row & 1 else 0), y)
    for k, y in enumerate(range(24, 560, 40)):
        for j, x in enumerate((-96, -64, -32, 0)):
            if (k + j) % 4 != 3:
                tree(big if (k + j) % 2 else low, x + (8 if k & 1 else -8), y)
        for j, x in enumerate((296, 328, 360, 384)):
            if (k + j) % 4 != 1:
                tree(low if (k + j) % 2 else big, x + (0 if k & 1 else 8), y)
    return cv


def snow_tiles():
    """Tile k: bit 0 the top left corner is snowy, 1 the top right, 2 the bottom left, 3 the bottom right."""
    cv = Canvas(SNOW[1], SNOW[2])
    for k in range(16):
        v = [(k >> b) & 1 for b in range(4)]
        for y in range(8):
            for x in range(8):
                fx, fy = (x + 0.5) / 8, (y + 0.5) / 8

                def field(ax, ay):
                    return (v[0] * (1 - ax) + v[1] * ax) * (1 - ay) + (v[2] * (1 - ax) + v[3] * ax) * ay
                a = field(fx, fy)
                if a < 0.5:
                    continue
                edge = field(min(1, fx + 0.12), min(1, fy + 0.26)) < 0.5
                cv.set(k * 8 + x, y, SNOWC[3] if edge else SNOWC[1] if a < 0.8 else SNOWC[0] if (x * 3 + y * 5) % 23 else SNOWC[1])
    return cv


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            im.paste(sprite_frame(name, i).image(), (x + i * w, y))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), LAKE[0]: lake().image(), SNOW[0]: snow_tiles().image()}
    for f, im in files.items():
        im.save(os.path.join(out, f))
        if preview:
            os.makedirs(os.path.join(out, "preview"), exist_ok=True)
            im.resize((im.width * 3, im.height * 3), Image.NEAREST).save(
                os.path.join(out, "preview", os.path.basename(f)))
    return sorted(files)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(GAME, "art"))
    ap.add_argument("--preview", action="store_true", help="also write 3x previews in <out>/preview")
    a = ap.parse_args(argv)
    for f in write_all(a.out, a.preview):
        print("wrote %s/%s" % (a.out, f))


if __name__ == "__main__":
    main()
