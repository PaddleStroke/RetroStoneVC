#!/usr/bin/env python3
"""Walrus Volley: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and panorama is drawn here with
games/common/tools/house_style.py. The sheet layout (SPRITES) is shared with build_assets.py.

Writes, in the art folder (default games/walrusvolley/art):
  sprites.png          the walrus (one sheet for everybody: the rivals are its palettes and their hats), the hats, the
                       ball, the net, the gull, the effects, the touch buttons' arrows
  tiles/beach.png      the front layer: the sand, the fence, the ice pillars, 512x640 (its first line is stage y -240)
  tiles/far.png        the back layer: the clouds, the icebergs, the audience, the same size

    python3 games/walrusvolley/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/walrusvolley/LICENSE.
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
SHEET_W, SHEET_H = 288, 272
# name, x, y, w, h, frames, palette group (hero: OBJ 0, players 2-4 = OBJ 1, 4, 5, the rivals = OBJ 7; props: OBJ 2;
# fx: OBJ 6)
SPRITES = [
    ("hero_idle", 0, 0, 48, 40, 2, "hero"),
    ("hero_walk", 96, 0, 48, 40, 4, "hero"),
    ("hero_up", 0, 40, 48, 40, 1, "hero"),           # rising
    ("hero_fall", 48, 40, 48, 40, 1, "hero"),
    ("hero_smash", 96, 40, 48, 40, 1, "hero"),       # the belly thrown forward
    ("hero_bump", 144, 40, 48, 40, 1, "hero"),       # the belly pushed in by the ball
    ("hero_land", 192, 40, 48, 40, 1, "hero"),
    ("hero_cheer", 0, 80, 48, 40, 2, "hero"),
    ("hero_sad", 96, 80, 48, 40, 2, "hero"),
    ("hero_icon", 192, 80, 16, 16, 1, "hero"),       # the title's player slots, the results
    ("hat", 0, 120, 32, 32, 8, "props"),             # the rivals', in the ladder's order
    ("ball", 0, 152, 24, 24, 6, "props"),
    ("net", 144, 152, 16, 64, 1, "props"),
    ("gull", 160, 152, 32, 24, 2, "props"),
    ("pip", 224, 152, 8, 8, 2, "props"),             # a side's touches: free, used
    ("confetti", 240, 152, 8, 8, 4, "props"),
    ("shade", 0, 216, 32, 8, 3, "fx"),               # the ball's shadow: high ... low
    ("shade_big", 128, 216, 48, 8, 1, "fx"),         # a walrus's
    ("mark", 176, 216, 32, 8, 2, "fx"),              # where the ball comes down
    ("puff", 0, 224, 16, 16, 3, "fx"),               # sand
    ("streak", 64, 224, 16, 16, 2, "fx"),            # behind a smash
    ("pow", 96, 224, 32, 32, 2, "fx"),
    ("hand", 160, 224, 16, 16, 2, "fx"),
    ("dpad", 192, 224, 16, 16, 2, "fx"),             # left or right (flipped)
    ("plus", 224, 224, 16, 16, 1, "fx"),             # a free place on this phone
    ("tick", 240, 224, 8, 8, 3, "fx"),               # the ladder: beaten, now, not yet
    ("lock", 264, 224, 8, 8, 1, "fx"),
    ("icon_side", 0, 256, 16, 16, 1, "fx"),          # on the touch buttons (house_touch.h): right (flipped: left), jump
    ("icon_jump", 16, 256, 16, 16, 1, "fx"),
]
Y0 = -240                                            # the panoramas' first line, stage y
BEACH = ("tiles/beach.png", 512, 640)
FAR = ("tiles/far.png", 512, 640)

# ---- the colours ---------------------------------------------------------------------------------------------------------
OUT = (46, 22, 50)                                                              # the walrus's outline
HIDE = [(246, 186, 148), (222, 146, 114), (186, 106, 94), (132, 68, 78)]        # its skin (each rival has its own)
BELLY = [(255, 228, 196), (244, 200, 164)]
TUSK = [(255, 255, 250), (222, 214, 212)]
RED = [(255, 138, 100), (230, 60, 54), (166, 30, 54)]                           # headband and trunks: the player's hue
INK = (24, 10, 32)
MOUTH = (150, 40, 72)

P_OUT = (22, 20, 48)                                                            # props
WHITE = hs.HOUSE["white"][0]
GREY = [(208, 218, 234), (142, 154, 188)]
GOLD = [(255, 234, 130), (250, 196, 56), (190, 118, 30)]
CRIM = [(236, 70, 62), (160, 32, 58)]
BLUE = [(74, 150, 236), (36, 78, 176)]
GREEN = [(108, 200, 96), (46, 130, 84)]
PURP = (132, 84, 190)
DARK = (54, 46, 86)

F_OUT = (30, 24, 56)                                                            # effects
SHADE = (150, 108, 84)
MARK = (222, 52, 60)
SAND_FX = [(255, 240, 204), (232, 204, 150)]


# ---- the walrus: facing right -----------------------------------------------------------------------------------------------
ANCHOR = {}                                          # (pose, frame) -> the brow's centre, for the hats (build_assets.py)


def flipper(cv, ax, ay, bx, by, r=3.0):
    hs.capsule(cv, ax, ay, bx, by, r, HIDE)


def walrus(pose, f=0):
    cv = Canvas(48, 40)
    # the body's centre, radii, the lean of its top; the arms (shoulder -> tip), the feet, the mood
    cx, foot, rx, ry, lean, mood = 22.5, 38.0, 17.0, 17.6, 1.5, "calm"
    feet = [(16, 37), (30, 37)]
    arms = [(9.5, 25, 5.5, 30), (36, 26, 42.5, 31)]
    if pose == "idle":
        ry -= 0.7 * f
        rx += 0.4 * f
        arms = [(9.5, 25 + f, 5.5, 30 + f), (36, 26 + f, 42.5, 31 + f)]
    elif pose == "walk":                                            # a waddle: it tips from one foot to the other
        tip = (-1.2, 0, 1.2, 0)[f]
        lean = 2.5 + tip
        foot = 38.0 - (0, 1, 0, 1)[f]
        feet = [((13, 36), (17, 37), (20, 38), (17, 37))[f], ((33, 38), (29, 37), (27, 36), (29, 37))[f]]
        s = (3, 0, -3, 0)[f]
        arms = [(9.5, 24, 5, 28 + s), (36, 25, 43, 28 - s)]
    elif pose == "up":                                              # stretched
        rx, ry, foot = 15.2, 18.6, 38.0
        feet = [(17, 38), (27, 38)]
        arms = [(10, 22, 7, 29), (34, 22, 42.5, 15)]
        mood = "effort"
    elif pose == "fall":
        rx, ry, foot = 16.6, 17.6, 37.0
        feet = [(15, 37), (31, 37)]
        arms = [(10, 22, 4, 15), (35, 23, 43.5, 17)]
        mood = "open"
    elif pose == "smash":                                           # everything forward
        rx, ry, foot, lean, cx = 17.6, 16.8, 37.0, 4.0, 23.0
        feet = [(12, 36), (20, 38)]
        arms = [(11, 20, 5, 13), (37, 24, 44, 21)]
        mood = "effort"
    elif pose == "bump":                                            # squeezed: the ball just left
        rx, ry, foot = 18.6, 15.8, 38.0
        arms = [(8, 24, 3.5, 21), (37, 25, 44, 22)]
        mood = "open"
    elif pose == "land":
        rx, ry, foot = 19.6, 14.6, 38.0
        arms = [(7, 26, 3.5, 30), (38, 28, 44, 32)]
        mood = "blink"
    elif pose == "cheer":
        rx, ry, foot = 16.6, 17.8, 38.0 - 2 * f
        feet = [(16, 37 - 2 * f), (30, 37 - 2 * f)]
        arms = [(9, 21 - 2 * f, 4, 10 - f), (35, 21 - 2 * f, 43, 9 - f)]
        mood = "happy"
    elif pose == "sad":
        rx, ry, foot, lean = 17.8, 16.0, 38.0, 3.0
        arms = [(9, 27, 7, 35), (37, 28, 41, 35)]
        mood = "sad"
        ry -= 0.6 * f
    cy = foot - ry + 0.3
    for x, y in feet:
        hs.ellipse(cv, x, y - 0.4, 5.4, 2.6, HIDE)
    flipper(cv, *arms[0]), flipper(cv, *arms[1])
    body = Canvas(48, 40)
    for y in range(40):
        for x in range(48):
            v = (y + 0.5 - cy) / ry
            w = rx * (1.0 + 0.10 * v - 0.05 * v * v)                # a pear: wider at the bottom
            u = (x + 0.5 - cx - lean * (0.5 - v * 0.5)) / w
            if u * u + v * v > 1:
                continue
            c = hs.shade_nd(u * hs.LIGHT_DIR[0] + v * hs.LIGHT_DIR[1], HIDE)
            bu, bv = (u - 0.24) / 0.68, (v - 0.20) / 0.62           # the belly, on its front
            if bu * bu + bv * bv <= 1:
                c = BELLY[0] if bu + bv < 0.55 else BELLY[1]
            waist = 0.50 + 0.10 * (1 - u * u)
            if v > waist:                                           # the trunks: red, one white stripe on the side
                c = RED[0] if u < -0.55 and v < 0.75 else RED[1] if u < 0.35 else RED[2]
                if -0.36 < u < -0.18:
                    c = TUSK[0]
                if v < waist + 0.075:
                    c = TUSK[0] if u < 0.4 else TUSK[1]
            body.set(x, y, c)
    cv.paste(body, 0, 0)
    # the head: the body's top; hx, hy: between the eyes
    hx, hy = int(round(cx + lean + 4.5)), int(round(cy - ry * 0.40))
    # the headband, along the brow, its knot behind
    by = hy - 5
    for y in (by - 1, by, by + 1):
        for x in range(48):
            if body.get(x, y) is not None:
                cv.set(x, y, RED[0] if x < cx - 6 else RED[1] if x < cx + 8 else RED[2])
    left = min([x for x in range(48) if body.get(x, by) is not None] or [8])
    for i, (dx, dy) in enumerate(((-1, 0), (-2, 1), (-3, 1), (-2, 2), (-3, 3), (-1, 2))):
        cv.set(left + dx, by + dy + (1 if pose in ("fall", "land") else 0), RED[1] if i < 3 else RED[2])
    # the muzzle: two pads with their whisker dots, the nose on top, the tusks under
    for tx in (hx - 1, hx + 5):                                     # the tusks
        n = 7 if pose != "land" else 5
        for k in range(n):
            cv.set(tx, hy + 7 + k, TUSK[0])
            if k < n - 1:
                cv.set(tx + 1, hy + 7 + k, TUSK[1] if k > 1 else TUSK[0])
        cv.set(tx - 1, hy + 9, HIDE[2]), cv.set(tx + 2, hy + 9, HIDE[2])
    if mood in ("open", "happy", "effort"):
        cv.rect(hx + 1, hy + 7, hx + 4, hy + 9, MOUTH)
        cv.rect(hx + 1, hy + 10, hx + 4, hy + 10, OUT)
    for mx in (hx - 1.0, hx + 6.0):                                 # (their shadow on the belly)
        hs.ellipse(cv, mx, hy + 6.2, 4.3, 3.3, HIDE, flat=HIDE[0])
    for mx in (hx - 1.0, hx + 6.0):
        hs.ellipse(cv, mx, hy + 5.2, 4.3, 3.3, [TUSK[0], BELLY[0], BELLY[0], BELLY[1]])
    for wx, wy in ((-3, 5), (-1, 6), (-3, 7), (6, 5), (8, 6), (6, 7)):
        cv.set(hx + wx, hy + wy, HIDE[3])
    cv.rect(hx + 1, hy + 2, hx + 4, hy + 3, INK), cv.set(hx + 1, hy + 2, HIDE[3])     # the nose
    # the eyes
    for ex in (hx - 3, hx + 6):
        if mood == "happy":
            cv.set(ex - 1, hy + 1, INK), cv.set(ex, hy, INK), cv.set(ex + 1, hy + 1, INK)
        elif mood == "blink":
            cv.rect(ex - 1, hy + 1, ex + 1, hy + 1, INK)
        elif mood == "sad":
            cv.rect(ex - 1, hy, ex + 1, hy, HIDE[3])
            cv.rect(ex - 1, hy + 1, ex + 1, hy + 1, INK), cv.set(ex + (1 if ex > hx else -1), hy + 2, TUSK[0])
        else:                                                       # big and white, the pupil toward the net
            cv.rect(ex - 1, hy - 2, ex + 1, hy + 1, TUSK[0])
            cv.rect(ex, hy - 1, ex + 1, hy + 1, INK)
            cv.set(ex, hy - 1, TUSK[1])
            if mood == "effort":
                cv.rect(ex - 1, hy - 2, ex + 1, hy - 2, HIDE[3])
    cv.outline(OUT)
    ANCHOR[(pose, f)] = (hx + 1, by)
    return cv


def hero_icon():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 8, 6.4, 6.4, HIDE)
    for x in range(16):
        for y in (3, 4):
            if cv.get(x, y):
                cv.set(x, y, RED[1] if x < 10 else RED[2])
    cv.rect(5, 11, 5, 14, TUSK[0]), cv.rect(10, 11, 10, 14, TUSK[0])
    hs.ellipse(cv, 5.6, 10, 2.8, 2.1, BELLY, flat=BELLY[0]), hs.ellipse(cv, 10.4, 10, 2.8, 2.1, BELLY, flat=BELLY[0])
    cv.rect(7, 8, 8, 9, INK)
    for x in (4, 10):
        cv.rect(x, 6, x + 1, 7, INK), cv.set(x, 6, TUSK[0])
    cv.outline(OUT)
    return cv


# ---- the rivals' hats: 32x32, the brow's centre at (16, 24) ----------------------------------------------------------------------
def hat(k):
    cv = Canvas(32, 32)

    def dome(cx, base, rx, ry, a, b, c):
        for y in range(32):
            for x in range(32):
                u, v = (x + 0.5 - cx) / rx, (y + 0.5 - base) / ry
                if u * u + v * v <= 1 and v <= 0:
                    cv.set(x, y, a if u < -0.35 and v < -0.2 else b if u < 0.45 else c)

    if k == 0:                                                      # Pip: a striped cap and its propeller
        dome(14, 25, 12, 10, GOLD[0], GOLD[1], GOLD[2])
        for x in range(32):
            for y in range(32):
                if cv.get(x, y) and abs(x - 14) < 4:
                    cv.set(x, y, BLUE[0] if x < 15 else BLUE[1])
        cv.rect(14, 12, 14, 15, DARK)
        cv.rect(7, 11, 13, 12, CRIM[0]), cv.rect(15, 11, 21, 12, CRIM[1]), cv.rect(7, 11, 13, 11, WHITE)
    elif k == 1:                                                    # Olga: a flowered headscarf, knotted behind
        dome(14, 26, 14, 14, CRIM[0], CRIM[0], CRIM[1])
        for x, y in ((9, 15), (15, 14), (20, 17), (12, 20), (18, 22), (6, 21)):
            cv.rect(x, y, x + 1, y + 1, WHITE), cv.set(x + 1, y + 1, GOLD[1])
        cv.rect(1, 25, 5, 27, CRIM[1]), cv.rect(0, 28, 2, 31, CRIM[0]), cv.rect(4, 28, 5, 30, CRIM[1])
        for x in range(1, 28):
            cv.set(x, 26, GREY[0])
    elif k == 2:                                                    # Bosun: a sailor's cap
        cv.rect(5, 14, 23, 19, WHITE), cv.rect(3, 15, 25, 18, WHITE), cv.rect(18, 15, 25, 19, GREY[0])
        cv.rect(4, 20, 23, 24, BLUE[1]), cv.rect(4, 20, 12, 21, BLUE[0])
        cv.rect(13, 11, 15, 13, CRIM[0]), cv.set(15, 13, CRIM[1])
        cv.rect(15, 21, 18, 23, GOLD[1]), cv.set(15, 21, GOLD[0])
        cv.rect(1, 24, 3, 29, BLUE[1])
    elif k == 3:                                                    # Sunny: a visor and dark glasses
        for y in range(19, 24):
            for x in range(2, 27):
                cv.set(x, y, GREEN[0] if x < 18 else GREEN[1])
        cv.rect(15, 23, 31, 25, GREEN[0]), cv.rect(24, 25, 31, 25, GREEN[1])
        cv.rect(4, 27, 27, 27, P_OUT)
        for x in (10, 19):
            cv.rect(x, 27, x + 6, 31, P_OUT), cv.rect(x + 1, 28, x + 2, 29, BLUE[0]), cv.set(x + 1, 28, WHITE)
    elif k == 4:                                                    # Basil: a cook's hat
        for px, r in ((7, 5.2), (14, 6.6), (21, 5.2)):
            hs.ellipse(cv, px, 11 if r < 6 else 9, r, r, [WHITE, WHITE, GREY[0], GREY[1]])
        cv.rect(5, 13, 23, 24, WHITE), cv.rect(17, 13, 23, 24, GREY[0])
        for x in (9, 14, 19):
            cv.rect(x, 14, x, 19, GREY[1])
        cv.rect(5, 21, 23, 21, GREY[1])
    elif k == 5:                                                    # the Baron: a top hat, a monocle
        cv.rect(6, 4, 21, 21, DARK), cv.rect(6, 4, 8, 21, PURP), cv.rect(19, 4, 21, 21, P_OUT)
        cv.rect(6, 17, 21, 20, CRIM[0]), cv.rect(17, 17, 21, 20, CRIM[1])
        cv.rect(1, 22, 26, 24, DARK), cv.rect(1, 22, 9, 22, PURP)
        for a in range(24):
            cv.set(int(22.5 + 3.4 * math.cos(a * math.pi / 12)), int(29 + 3.2 * math.sin(a * math.pi / 12)), GOLD[1])
    elif k == 6:                                                    # Hilda: a horned helmet
        dome(14, 25, 12.5, 12, GREY[0], GREY[0], GREY[1])
        cv.rect(1, 22, 27, 25, GOLD[1]), cv.rect(1, 22, 12, 22, GOLD[0]), cv.rect(20, 23, 27, 25, GOLD[2])
        cv.rect(13, 13, 15, 22, GOLD[1])
        for s, x0 in ((-1, 3), (1, 25)):                            # the horns
            for i in range(9):
                w = 3 - i // 4
                x = x0 + s * (i * 3 // 5 if i < 4 else 2 + (i < 7))
                cv.rect(x - w // 2, 20 - i * 2, x + w // 2, 21 - i * 2, WHITE if i < 7 else GREY[0])
    else:                                                           # the King: his crown
        cv.rect(4, 17, 24, 24, GOLD[1]), cv.rect(4, 17, 9, 24, GOLD[0]), cv.rect(20, 17, 24, 24, GOLD[2])
        for i, x in enumerate((4, 9, 14, 19, 24)):
            h = 8 if x == 14 else 6
            for y in range(h):
                w = y * 2 // h
                cv.rect(x - w, 17 - h + y, x + w, 17 - h + y, GOLD[0] if i < 2 else GOLD[1] if i < 4 else GOLD[2])
            cv.rect(x - 1, 16 - h, x, 17 - h, CRIM[0] if i % 2 == 0 else BLUE[0])
        cv.rect(4, 22, 24, 23, CRIM[0]), cv.rect(18, 22, 24, 23, CRIM[1])
        for x in range(5, 24, 3):
            cv.set(x, 22, WHITE)
    cv.outline(P_OUT)
    return cv


# ---- the ball and the court ---------------------------------------------------------------------------------------------------
def ball(f):
    """A beach ball: six panels around a cap, turning (60 degrees in 6 frames gives the same colours every 180)."""
    cv = Canvas(24, 24)
    r, a0 = 9.4, f * math.pi / 6
    capx, capy = 2.6 * math.cos(a0 - 1.0), 2.6 * math.sin(a0 - 1.0)
    for y in range(24):
        for x in range(24):
            X, Y = x + 0.5 - 12, y + 0.5 - 12
            d = math.hypot(X, Y)
            if d > r:
                continue
            a = (math.atan2(Y - capy * (1 - d / r), X - capx * (1 - d / r)) - a0) % math.pi
            k = int(a / (math.pi / 3))
            c = (CRIM, [WHITE, GREY[0]], [GOLD[0], GOLD[1]])[k]
            dark = X * 0.62 + Y * 0.78 > 3.6
            cv.set(x, y, c[1] if dark else c[0])
    cv.rect(7, 6, 8, 7, WHITE), cv.set(9, 5, WHITE), cv.set(6, 8, WHITE)
    cv.outline(P_OUT)
    return cv


def net():
    """The post and the net, seen from the side; its top is the drawing's second line."""
    cv = Canvas(16, 64)
    for y in range(1, 64):
        cv.set(7, y, WHITE if y < 12 else GREY[0]), cv.set(8, y, GREY[0] if y < 12 else GREY[1])
        cv.set(6, y, WHITE)
    for y in range(6, 50):                                          # the mesh, a little in perspective
        for x in (4, 5, 9, 10, 11):
            if (x + y) % 4 == 0 or (x - y) % 4 == 0:
                cv.set(x, y, GREY[0])
    cv.rect(4, 2, 11, 5, WHITE), cv.rect(4, 5, 11, 5, CRIM[0]), cv.rect(4, 48, 11, 50, WHITE)
    cv.rect(6, 1, 9, 1, GOLD[1])
    cv.rect(5, 58, 10, 63, BLUE[0]), cv.rect(9, 58, 10, 63, BLUE[1])
    cv.outline(P_OUT)
    return cv


def gull(f):
    cv = Canvas(32, 24)
    G4 = [WHITE, WHITE, GREY[0], GREY[1]]
    hs.ellipse(cv, 16, 13, 7.5, 4.2, G4)
    hs.ellipse(cv, 22.5, 10, 3.8, 3.6, G4)
    cv.rect(26, 10, 29, 11, GOLD[1]), cv.set(29, 11, GOLD[2]), cv.set(23, 9, P_OUT), cv.set(23, 10, P_OUT)
    cv.rect(6, 12, 9, 13, GREY[1])
    if f == 0:
        hs.capsule(cv, 15, 11, 9, 3, 2.4, G4), cv.rect(7, 2, 9, 3, DARK)
    else:
        hs.capsule(cv, 15, 13, 9, 19, 2.4, G4), cv.rect(7, 19, 9, 20, DARK)
    cv.rect(16, 17, 16, 20, GOLD[1]), cv.rect(19, 17, 19, 20, GOLD[1])
    cv.outline(P_OUT)
    return cv


def pip(f):
    cv = Canvas(8, 8)
    hs.ellipse(cv, 4, 4, 2.8, 2.8, [GOLD[0], GOLD[0], GOLD[1], GOLD[2]] if f else [GREY[1], DARK, DARK, DARK])
    cv.outline(P_OUT)
    return cv


def confetti(f):
    cv = Canvas(8, 8)
    c = (CRIM[0], GOLD[0], BLUE[0], GREEN[0])[f]
    for i in range(3):
        cv.rect(2 + i, 2 + i, 4 + i, 2 + i, c)
    return cv


# ---- effects --------------------------------------------------------------------------------------------------------------------
def flat_ellipse(w, h, rx, ry, c, ring=None):
    cv = Canvas(w, h)
    for y in range(h):
        for x in range(w):
            d = math.hypot((x + 0.5 - w / 2.0) / rx, (y + 0.5 - h / 2.0) / ry)
            if d <= 1 and (ring is None or d > ring):
                cv.set(x, y, c)
    return cv


def mark(f):
    """Where the ball comes down: a red and white ring on the sand, breathing."""
    cv = Canvas(32, 8)
    r = 15 if f == 0 else 11.5
    for y in range(8):
        for x in range(32):
            d = math.hypot((x + 0.5 - 16) / r, (y + 0.5 - 4) / (3.9 if f == 0 else 3.2))
            if 0.62 < d <= 1:
                cv.set(x, y, WHITE if d < 0.78 else MARK)
    cv.rect(14, 3, 17, 4, MARK)
    return cv


def puff(f):
    cv = Canvas(16, 16)
    for px, py, r in (((8, 11, 4),), ((5, 10, 3.6), (11, 10, 3.6), (8, 7, 3.4)), ((3, 8, 2.8), (12, 8, 2.8), (8, 4, 2.6)))[f]:
        for y in range(16):
            for x in range(16):
                d = math.hypot(x + 0.5 - px, y + 0.5 - py)
                if d < r and (f < 2 or hs.checker(x, y)):
                    cv.set(x, y, SAND_FX[0] if x + y < px + py else SAND_FX[1])
    return cv


def chip(f):
    cv = Canvas(8, 8)
    for i in range(3 - f):
        cv.rect(2 + i, 2 + i, 4, 4 + i, WHITE)
    cv.outline(BLUE[0])
    return cv


def streak(f):
    cv = Canvas(16, 16)
    r = (6.4, 4.2)[f]
    for y in range(16):
        for x in range(16):
            if math.hypot(x + 0.5 - 8, y + 0.5 - 8) < r and hs.checker(x, y, f):
                cv.set(x, y, WHITE if f == 0 else GOLD[0])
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
    cv.outline(CRIM[0])
    return cv


def hand(f):
    """A white glove, its finger up: press here."""
    cv = Canvas(16, 16)
    y = 1 if f else 0
    cv.rect(6, 1 + y, 7, 8 + y, WHITE)
    cv.rect(4, 7 + y, 12, 12 + y, WHITE), cv.rect(8, 5 + y, 11, 7 + y, WHITE)
    cv.rect(2, 7 + y, 4, 9 + y, WHITE)
    for x in (8, 10):
        cv.rect(x, 6 + y, x, 8 + y, SAND_FX[1])
    cv.rect(11, 8 + y, 12, 12 + y, SAND_FX[1]), cv.rect(5, 13 + y, 11, 13 + y, BLUE[0])
    cv.outline(F_OUT)
    return cv


def dpad(f):
    cv = Canvas(16, 16)
    cv.rect(6, 2, 9, 13, WHITE), cv.rect(2, 6, 13, 9, WHITE)
    cv.rect(6, 12, 9, 13, SAND_FX[1]), cv.rect(2, 9, 5, 9, SAND_FX[1]), cv.rect(7, 7, 8, 8, SHADE)
    cv.rect(10, 6, 13, 9, CRIM[0] if f else GOLD[1])
    cv.outline(F_OUT)
    return cv


def plus():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 8, 6.4, 6.4, [BLUE[0]] * 2 + [BLUE[1]] * 2)
    cv.rect(7, 4, 8, 11, WHITE), cv.rect(4, 7, 11, 8, WHITE)
    cv.outline(F_OUT)
    return cv


def tick(f):
    cv = Canvas(8, 8)
    c = ([GOLD[0], GOLD[0], GOLD[1], GOLD[1]], [WHITE, WHITE, WHITE, SAND_FX[0]], [SHADE] * 4)[f]
    hs.ellipse(cv, 4, 4, 2.8 if f < 2 else 2.0, 2.8 if f < 2 else 2.0, c)
    cv.outline(F_OUT)
    return cv


def lock():
    cv = Canvas(8, 8)
    cv.rect(1, 3, 6, 6, GOLD[1]), cv.rect(2, 1, 2, 2, SAND_FX[1]), cv.rect(5, 1, 5, 2, SAND_FX[1]), cv.rect(3, 0, 4, 0, SAND_FX[1])
    cv.rect(3, 4, 4, 5, F_OUT)
    return cv


def icon(jump):
    """The arrow on a touch button."""
    cv = Canvas(16, 16)
    for i in range(6):
        if jump:
            cv.rect(7 - i, 2 + i, 8 + i, 2 + i, WHITE)
        else:
            cv.rect(13 - i, 7 - i, 13 - i, 8 + i, WHITE)
    if jump:
        cv.rect(5, 8, 10, 13, WHITE), cv.rect(5, 13, 10, 13, SAND_FX[0])
    else:
        cv.rect(2, 5, 7, 10, WHITE), cv.rect(2, 10, 7, 10, SAND_FX[0])
    cv.outline(F_OUT)
    return cv


def sprite_frame(name, i):
    if name == "hero_icon":
        return hero_icon()
    if name.startswith("hero_"):
        return walrus(name[5:], i)
    if name == "shade":
        return flat_ellipse(32, 8, (6, 9, 12)[i], (1.6, 2.4, 3.3)[i], SHADE)
    if name == "shade_big":
        return flat_ellipse(48, 8, 19, 3.6, SHADE)
    if name.startswith("icon_"):
        return icon(name == "icon_jump")
    f = {"hat": hat, "ball": ball, "gull": gull, "pip": pip, "confetti": confetti, "mark": mark, "puff": puff,
         "chip": chip, "streak": streak, "pow": pow_, "hand": hand, "dpad": dpad, "tick": tick}.get(name)
    return f(i) if f else {"net": net, "plus": plus, "lock": lock}[name]()


# ---- the beach: two panoramas, 512 x 640, their first line is stage y -240 ---------------------------------------------------------
W, H = 512, 640
FENCE_Y, SAND_Y = 176, 192                                          # stage lines
WALL_L, WALL_R = 32, 288                                            # game.h COURT_L, COURT_R
SAND = [(250, 230, 182), (240, 212, 156), (228, 194, 136), (206, 166, 114), (170, 126, 92)]
ROPE = [(255, 250, 236), (96, 150, 206)]
PEN = [(218, 96, 92), (238, 190, 92), (96, 150, 206), (120, 176, 130)]
WOOD = [(196, 146, 98), (140, 94, 72)]
ICE = [(246, 254, 255), (206, 236, 248), (160, 208, 234), (112, 166, 212), (74, 118, 178)]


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


def beach():
    cv, put, rect, disc = layer()
    rng = random.Random(4)
    # the sand, a little lighter at the back; the sea comes back at the bottom of a phone held upright
    for x in range(W):
        top = SAND_Y - 1 + (1 if (x // 16) % 3 == 0 else 0)
        surf = 356 + int(round(3 * math.sin(x * 2 * math.pi / 128) + 1.5 * math.sin(x * 2 * math.pi / 64 + 2)))
        for y in range(top, 400):
            c = SAND[0] if y < 200 else SAND[1] if y < 236 else SAND[2]
            if y == top:
                c = SAND[3]
            if 196 <= y < 200 and hs.checker(x, y):
                c = SAND[1]
            if 232 <= y < 236 and hs.checker(x, y):
                c = SAND[2]
            if y > surf - 14:
                c = SAND[3]
            if y > surf - 3:
                c = ROPE[0]
            if y > surf:
                c = ROPE[1]
            put(x, y, c)
    for i in range(90):                                             # ripples and grains, on the tile grid's period
        x, y = rng.randint(0, 63) * 8, rng.randint(26, 41) * 8 + 3
        if y < 236 and not (y > 224 or y < 196):
            continue
        k = i % 3
        if k == 0:
            rect(x + 1, y, x + 5, y, SAND[3])
        elif k == 1:
            put(x + 3, y + 1, SAND[3])
        else:
            rect(x, y + 2, x + 3, y + 2, SAND[1] if y > 236 else SAND[0])
    # the court's tape: a rectangle in perspective
    for x in range(WALL_L, WALL_R):
        for y, c in ((199, ROPE[1]), (198, ROPE[0]), (222, ROPE[0]), (223, ROPE[0]), (224, ROPE[1])):
            put(x, y, c)
    # shells and a starfish on the low beach
    for sx, sy, k in ((70, 262, 0), (246, 330, 1), (160, 344, 0), (40, 336, 1), (284, 256, 0), (398, 280, 1), (450, 240, 0)):
        if k == 0:
            for a in range(5):
                an = -math.pi / 2 + a * 2 * math.pi / 5
                for r in range(6):
                    rect(int(sx + r * math.cos(an)), int(sy + r * math.sin(an)), int(sx + r * math.cos(an)) + (r < 4),
                         int(sy + r * math.sin(an)) + (r < 4), PEN[0])
            put(sx, sy, PEN[1])
        else:
            disc(sx, sy, 5, 4, ROPE[0])
            for d in (-3, 0, 3):
                rect(sx + d, sy - 1, sx + d, sy + 2, SAND[3])
            rect(sx - 2, sy + 4, sx + 1, sy + 4, SAND[4])
    # the fence: driftwood posts, two ropes, pennants
    for x in range(W):
        s = (x + 16) % 32
        y = FENCE_Y + 2 + int(round(3.0 * (1 - ((s - 16) / 16.0) ** 2)))
        put(x, y, ROPE[0]), put(x, y + 1, SAND[4])
        k = s % 8
        if s > 2 and 1 <= k <= 6:
            depth = 7 - 2 * abs(k * 2 - 7) // 2
            for d in range(max(0, depth)):
                put(x, y + 2 + d, PEN[((x + 16) // 8) % 4])
    for px in range(0, W, 32):
        rect(px - 18, FENCE_Y - 1, px - 15, SAND_Y + 2, WOOD[0])
        rect(px - 15, FENCE_Y - 1, px - 15, SAND_Y + 2, WOOD[1]), rect(px - 18, FENCE_Y - 2, px - 15, FENCE_Y - 2, ROPE[0])
        rect(px - 18, SAND_Y + 3, px - 14, SAND_Y + 3, SAND[4])
    # the ice pillars, the court's two ends: the ball bounces off them, up to the top of the screen
    for side in (-1, 1):
        edge = WALL_L if side < 0 else WALL_R - 1
        for y in range(-240, 226):
            seg = (y + 240) % 40
            w = 12 + (2 if seg < 34 else 0) + ((y + 240) // 40 % 2) * 2
            if y > 214:
                w += (y - 214) // 2
            for i in range(w):
                x = edge - i if side < 0 else edge + i
                lit = i / float(w) if side > 0 else 1 - i / float(w)
                c = ICE[1] if lit < 0.42 else ICE[2] if lit < 0.8 else ICE[3]
                if seg == 0:
                    c = ICE[0]
                elif seg == 39:
                    c = ICE[4]
                elif (i * 3 + seg) % 40 in (17, 18) and 3 < i < w - 3:
                    c = ICE[0]
                if i == 0:
                    c = ICE[0]
                if i == w - 1:
                    c = ICE[4]
                put(x, y, c)
        for i in range(-1, 20):
            x = edge - i if side < 0 else edge + i
            rect(x, 226, x, 227, SAND[4])
    return cv


def far():
    cv, put, rect, disc = layer()
    # soft clouds (the upper ones only a phone held upright shows)
    cl = [(250, 238, 232), (228, 216, 226)]
    for cx, cy, n in ((86, 46, 4), (222, 70, 3), (150, -22, 5), (264, -84, 4), (60, -104, 4), (190, -168, 5), (390, 40, 5),
                      (470, 84, 3), (430, -60, 4), (330, 26, 3)):
        for i in range(n):                                          # puffs, the middle ones higher, a flat base
            r = 5 + 3 * min(i, n - 1 - i) + (i * 3 + n) % 3
            disc(cx + i * 9 - n * 5, cy, r + 4, r, cl[0], lambda x, y, b=cy: y <= b)
        rect(cx - n * 5 - 7, cy + 1, cx + n * 4 + 1, cy + 2, cl[1])
    # the snowy mountains, then the icebergs on the horizon
    sea = 150
    mt = [(232, 234, 246), (186, 194, 222), (152, 166, 204)]
    for px, top, w in ((30, 104, 60), (104, 88, 74), (186, 108, 56), (258, 92, 70), (346, 100, 64), (420, 86, 80), (492, 110, 50)):
        for y in range(top, sea):
            k = (y - top) / float(sea - top)
            half = w * 0.62 * k + 1.5
            for x in range(int(-half), int(half) + 1):
                snow = k < 0.38 + 0.10 * math.sin(x * 0.7 + px)
                put(px + x, y, (mt[0] if x < half * 0.12 else mt[1]) if snow else (mt[1] if x < half * 0.12 else mt[2]))
    for px, top, w in ((68, 132, 26), (146, 126, 34), (224, 134, 24), (300, 130, 30), (384, 128, 34), (462, 134, 26)):
        for y in range(top, sea + 3):
            k = (y - top) / float(sea + 3 - top)
            half = w * (0.42 + 0.5 * k)
            for x in range(int(-half), int(half) + 1):
                put(px + x, y, ICE[1] if x < -half * 0.1 else ICE[2] if x < half * 0.55 else ICE[3])
            put(px + int(-half), y, ICE[0])
        rect(int(px - w * 0.42), top, int(px + w * 0.42), top + 1, ICE[0])
    # the audience on its floes, behind the fence: seals, penguins, a bear, puffins, a fox; it hops as one
    N = [(70, 78, 124), (48, 52, 96)]                               # navy
    S = [(168, 178, 204), (126, 136, 172)]                          # seal grey
    C = [(248, 244, 238), (214, 212, 226)]                          # cream
    Oo, Pk, Bk = (236, 158, 84), (232, 150, 152), (40, 36, 74)
    y1 = 192

    def eyes(cx, y, d=3):
        rect(cx - d, y, cx - d + 1, y + 1, Bk), rect(cx + d - 1, y, cx + d, y + 1, Bk)

    def seal(cx, y, c=S):
        disc(cx, y + 8, 9, 9, c[0]), rect(cx - 9, y + 8, cx + 8, y1, c[0]), rect(cx + 4, y + 9, cx + 8, y1, c[1])
        eyes(cx, y + 6, 4), rect(cx - 1, y + 9, cx, y + 10, Bk), disc(cx - 2, y + 12, 3, 2, C[0]), disc(cx + 2, y + 12, 3, 2, C[0])
        rect(cx - 1, y + 9, cx, y + 10, Bk)

    def penguin(cx, y):
        disc(cx, y + 8, 8, 8, N[0]), rect(cx - 8, y + 8, cx + 7, y1, N[0]), rect(cx + 5, y + 8, cx + 7, y1, N[1])
        disc(cx, y + 9, 5, 5, C[0]), disc(cx, y + 24, 5, 10, C[0], lambda x, yy: yy <= y1)
        eyes(cx, y + 7, 3), rect(cx - 1, y + 10, cx, y + 11, Oo)

    def bear(cx, y):
        for s in (-9, 8):
            disc(cx + s, y + 4, 4, 4, C[1])
        disc(cx, y + 11, 13, 11, C[0]), rect(cx - 14, y + 16, cx + 13, y1, C[0]), rect(cx + 8, y + 16, cx + 13, y1, C[1])
        eyes(cx, y + 9, 5), disc(cx, y + 14, 5, 4, C[1]), rect(cx - 2, y + 12, cx + 1, y + 13, Bk)

    def puffin(cx, y):
        disc(cx, y + 7, 7, 7, N[1]), rect(cx - 7, y + 7, cx + 6, y1, N[1]), disc(cx, y + 7, 5, 4, C[0]), disc(cx, y + 24, 4, 9, C[0], lambda x, yy: yy <= y1)
        eyes(cx, y + 6, 3), rect(cx - 2, y + 8, cx + 1, y + 11, Oo), rect(cx - 2, y + 8, cx + 1, y + 8, Pk)

    def fox(cx, y):
        for s in (-1, 1):
            for i in range(7):
                rect(cx + s * 6 - i // 2, y + i, cx + s * 6 + i // 2, y + i, Oo)
        disc(cx, y + 10, 9, 7, Oo), rect(cx - 7, y + 12, cx + 6, y1, Oo), disc(cx, y + 13, 5, 4, C[0]), disc(cx, y + 24, 4, 9, C[0], lambda x, yy: yy <= y1)
        eyes(cx, y + 8, 4), rect(cx - 1, y + 11, cx, y + 12, Bk)
    kinds = [penguin, seal, bear, puffin, penguin, seal, fox, penguin]
    rows = [160, 163, 156, 165, 161, 162, 161, 162]
    for i in range(16):                                             # twice the same eight: tiles are dear
        kinds[i % 8](31 + i * 32, rows[i % 8])
    return cv


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            im.paste(sprite_frame(name, i).image(), (x + i * w, y))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), BEACH[0]: beach().image(), FAR[0]: far().image()}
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
