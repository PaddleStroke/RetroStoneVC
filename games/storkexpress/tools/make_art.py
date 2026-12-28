#!/usr/bin/env python3
"""Stork Softly: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and panorama is drawn here with
games/common/tools/house_style.py. The sheet layouts (SPRITES, PROPS) are shared with build_assets.py.

Writes, in the art folder (default games/storkexpress/art):
  sprites.png          the stork, the bundles and their babies, the nest, what flies, the props
  tiles/props.png      the obstacles of the four lands (src/play.c prop_defs: the same order and sizes), the nests' stands
  tiles/ground.png     the four grounds, 128 px each: 8 lines of tufts, 32 of ground, 64 that repeat below (a phone)
  tiles/far.png        the far hills and the clouds, 512x512 (a line is stage y & 511), in key colours (FAR): each land
                       gives them its own (build_assets.py)

    python3 games/storkexpress/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/storkexpress/LICENSE.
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
SHEET_W, SHEET_H = 256, 320
# name, x, y, w, h, frames, palette group (hero: OBJ 0, players 2-4 = OBJ 1, 4, 5; baby: OBJ 2; props: OBJ 6; air: OBJ 7)
SPRITES = [
    ("hero_flap", 0, 0, 48, 40, 4, "hero"),          # wings up, half, down, half
    ("hero_glide", 0, 40, 48, 40, 2, "hero"),
    ("hero_hurt", 96, 40, 48, 40, 1, "hero"),
    ("hero_down", 144, 40, 48, 40, 2, "hero"),       # sitting on the ground, dizzy
    ("hero_icon", 192, 0, 16, 16, 1, "hero"),        # the title's player slots, the score, the results
    ("bunny", 0, 80, 24, 24, 3, "baby"),             # calm, uneasy (a big swing), crying
    ("chick", 72, 80, 24, 24, 3, "baby"),
    ("elephant", 144, 80, 24, 24, 3, "baby"),
    ("baby", 0, 104, 24, 24, 6, "baby"),             # home: two frames each
    ("brolly", 144, 104, 24, 24, 1, "baby"),
    ("ouch", 208, 0, 16, 16, 2, "props"),            # where it crashed
    ("star", 240, 0, 8, 8, 2, "props"),
    ("nest", 0, 128, 48, 16, 2, "props"),            # the straw, its rim alight (the bundle is right over it)
    ("flag", 96, 128, 16, 16, 2, "props"),
    ("hull", 128, 128, 48, 24, 1, "props"),          # the harbour's nest is on a boat
    ("mast", 176, 128, 8, 32, 1, "props"),
    ("arrow", 184, 128, 16, 16, 1, "props"),
    ("ahead", 216, 144, 16, 16, 1, "props"),         # the next nest is off the screen, at this height
    ("hand", 200, 128, 16, 16, 2, "props"),          # "hold here": up, down
    ("press", 128, 208, 16, 16, 2, "props"),        # ... and stay: the ring round its tip
    ("rope", 232, 128, 8, 8, 1, "props"),
    ("dot", 240, 128, 8, 8, 2, "props"),             # the plumb line under the bundle; the hint's gold path
    ("shadow", 184, 144, 24, 8, 1, "props"),
    ("num", 0, 160, 8, 16, 11, "props"),             # + 0 .. 9, gold: the points
    ("puff", 88, 160, 8, 8, 3, "props"),
    ("blow", 0, 176, 40, 24, 2, "air"),              # the cloud that blows (to the right)
    ("storm", 80, 176, 48, 32, 2, "air"),            # the grumpy one, a knock
    ("crow", 176, 176, 24, 16, 3, "air"),            # to the left
    ("sun", 0, 208, 32, 32, 1, "air"),
    ("moon", 32, 208, 32, 32, 1, "air"),
    ("streak", 64, 208, 16, 8, 2, "air"),            # the wind: across, a leaf in it
    ("rise", 176, 192, 8, 16, 1, "air"),             # ... and warm air going up
    ("feather", 96, 208, 8, 8, 2, "air"),
    ("twinkle", 112, 208, 8, 8, 2, "air"),
]
# name, tiles wide, tiles high, land: src/play.c prop_defs
PROPS = [("bush", 5, 3, 0), ("cottage", 8, 8, 0), ("tree", 6, 9, 0), ("mill", 7, 13, 0),
         ("stump", 5, 3, 1), ("pine_s", 5, 7, 1), ("pine_m", 6, 10, 1), ("pine_l", 7, 13, 1),
         ("crates", 5, 4, 2), ("hut", 7, 8, 2), ("sail", 7, 10, 2), ("light", 6, 14, 2),
         ("kiosk", 5, 4, 3), ("yard", 12, 8, 3), ("house", 7, 11, 3), ("clock", 5, 14, 3),
         ("stand_village", 4, 4, 0), ("stand_woods", 4, 4, 1), ("stand_harbour", 4, 4, 2), ("stand_town", 4, 4, 3)]
PROPS_SHEET = ("tiles/props.png", 960, 112)          # side by side, standing on the bottom line
GROUND = ("tiles/ground.png", 128 * 4 + 16, 104)    # and 16 px of wall: the border between two lands
FAR_SHEET = ("tiles/far.png", 512, 512)

# ---- the colours ---------------------------------------------------------------------------------------------------------
OUT = (34, 24, 58)                                                              # the stork's outline
PLUME = [(255, 255, 252), (232, 236, 246), (188, 198, 222), (138, 148, 184)]
BLACK = [(84, 82, 116), (54, 50, 82)]
BLUE = [(120, 176, 255), (58, 112, 232), (38, 70, 178), (28, 46, 128)]          # the cap and the satchel: the player's hue
GOLD = [(255, 238, 150), (250, 206, 74), (196, 132, 34)]
BEAK = [(255, 160, 74), (232, 100, 48)]
PINK = (255, 160, 170)
WHITE = (255, 255, 255)
P_OUT = (34, 24, 56)

STRAW = [(255, 234, 146), (240, 192, 84), (196, 138, 52), (134, 86, 44)]
RED = [(255, 128, 112), (226, 62, 70), (152, 34, 64)]
WOOD = [(214, 160, 104), (164, 110, 72)]


def poly(cv, pts, c):
    """A filled polygon (even-odd, pixel centres)."""
    ys = [p[1] for p in pts]
    for y in range(int(min(ys)) - 1, int(max(ys)) + 2):
        xs, Y = [], y + 0.5
        for i in range(len(pts)):
            (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % len(pts)]
            if (y0 <= Y) != (y1 <= Y):
                xs.append(x0 + (Y - y0) * (x1 - x0) / (y1 - y0))
        xs.sort()
        for a, b in zip(xs[::2], xs[1::2]):
            for x in range(int(math.ceil(a - 0.5)), int(math.ceil(b - 0.5))):
                cv.set(x, y, c(x, y) if callable(c) else c)


def line(cv, x0, y0, x1, y1, c):
    n = int(max(abs(x1 - x0), abs(y1 - y0), 1))
    for i in range(n + 1):
        cv.set(int(round(x0 + (x1 - x0) * i / n)), int(round(y0 + (y1 - y0) * i / n)), c)


# ---- the stork: the end of its beak is at (46, 18), the rope hangs there --------------------------------------------------
def wing(cv, sx, sy, ex, ey, tx, ty, ramp, tip):
    """shoulder, elbow, tip: a white arm, dark flight feathers fanned behind it."""
    dx, dy = tx - ex, ty - ey
    n = math.hypot(dx, dy) or 1
    # the side the feathers are on: behind (left) when the wing is up or down
    px, py = (dy / n, -dx / n) if dy < 0 else (-dy / n, dx / n)
    if px > 0:
        px, py = -px, -py
    for k in range(5):                                              # the primaries, the outer ones longest
        f = k / 4.0
        ax, ay = ex + dx * f * 0.8, ey + dy * f * 0.8
        lx, ly = ax + px * (7 - 2 * f) + dx / n * (2 + 5 * f), ay + py * (7 - 2 * f) + dy / n * (2 + 5 * f)
        hs.capsule(cv, ax, ay, lx, ly, 1.5, None, flat=tip[0] if k % 2 else tip[1])
    poly(cv, [(sx - 5, sy + 1), (ex + px * 5, ey + py * 5), (tx, ty), (ex + 1.5, ey), (sx + 4, sy)], ramp[1])
    hs.capsule(cv, sx, sy, ex, ey, 3.0, ramp)
    hs.capsule(cv, ex, ey, tx, ty, 1.8, ramp)


def stork(pose, f=0):
    cv = Canvas(48, 40)
    up = {"flap": (0, 1, 2, 1)[f], "glide": 3, "hurt": 0}.get(pose, 4)
    dy = (1, 0, -1, 0)[f] if pose == "flap" else 0                  # the body goes against the wings
    by = 21 + dy
    if pose == "down":
        by = 27
    shade = [PLUME[2], PLUME[2], PLUME[3], PLUME[3]]
    W = {0: ((17, 9), (11, 3)), 1: ((12, 14), (4, 9)), 2: ((14, 29), (9, 35)), 3: ((11, 15), (2, 16))}
    if up in W:                                                     # the far wing, in the shade
        (ex, ey), (tx, ty) = W[up]
        wing(cv, 24, by - 3, ex + 6, ey + dy, tx + 8, ty + dy + (1 if up else 0), shade, [BLACK[1], BLACK[1]])
    # the legs, trailing behind; on the ground: stretched out in front
    if pose == "down":
        for k in (0, 3):
            line(cv, 24, 33 + k // 3, 34, 35 + k // 2, BEAK[1])
            line(cv, 34, 35 + k // 2, 36, 33 + k // 2, BEAK[1])
    else:
        a = (0, 1, 2, 1)[f] if pose == "flap" else (1 + f if pose == "glide" else 4)
        for k in (0, 2):
            line(cv, 14, by + 4 + k // 2, 3, by + 5 + a + k, BEAK[1])
            cv.set(2, by + 4 + a + k, BEAK[0])
    # the tail, the body
    for k, (x, y) in enumerate(((6, by - 1), (5, by + 1), (7, by + 3))):
        hs.capsule(cv, 13, by + 1, x, y, 1.6, None, flat=BLACK[k % 2])
    hs.ellipse(cv, 19.5, by, 10.5, 6.6, PLUME)
    # the neck and the head
    hx, hy = (34, 13 + dy) if pose != "down" else (31, 14 + f)
    if pose == "down":
        hs.capsule(cv, 24, by - 3, hx - 2, hy + 3, 2.6, PLUME)
    else:
        hs.capsule(cv, 26, by - 2, 30.5, hy + 4, 3.0, PLUME)
        hs.capsule(cv, 30.5, hy + 4, hx - 1, hy + 1, 2.6, PLUME)
    # the beak: its tip never moves in flight (the rope)
    bx, bt = (46, 18) if pose != "down" else (hx + 11, hy + 6)
    poly(cv, [(hx + 2, hy - 1.5), (bx + 0.5, bt - 0.5), (bx + 0.5, bt + 1.2), (hx + 1, hy + 4)], BEAK[0])
    line(cv, hx + 3, hy + 3, bx - 1, bt, BEAK[1])
    hs.ellipse(cv, hx, hy, 4.6, 4.3, PLUME)
    # the eye
    if pose == "hurt" or (pose == "down"):
        for k in range(3):
            cv.set(hx + k, hy - 1 + k, OUT), cv.set(hx + 2 - k, hy - 1 + k, OUT)
    elif pose == "glide" and f:
        cv.rect(hx + 1, hy, hx + 2, hy, OUT)
    else:
        cv.rect(hx + 1, hy - 1, hx + 2, hy + 1, OUT)
        cv.set(hx + 1, hy - 1, WHITE)
    cv.set(hx, hy + 2, PINK), cv.set(hx - 1, hy + 2, PINK)
    # the postman's cap
    cy = hy - 4
    cv.rect(hx - 4, cy - 2, hx + 2, cy, BLUE[1]), cv.rect(hx - 3, cy - 3, hx + 1, cy - 3, BLUE[0])
    cv.rect(hx - 4, cy - 2, hx - 3, cy - 1, BLUE[2]), cv.rect(hx - 4, cy, hx + 2, cy, BLUE[2])
    cv.rect(hx + 1, cy + 1, hx + 5, cy + 1, BLUE[3])
    cv.set(hx, cy - 1, GOLD[1]), cv.set(hx + 1, cy - 1, GOLD[1])
    # the satchel and its strap
    line(cv, 25, by - 5, 17, by + 3, BLUE[2])
    cv.rect(13, by + 1, 21, by + 7, BLUE[1]), cv.rect(13, by + 1, 21, by + 1, BLUE[0]), cv.rect(20, by + 2, 21, by + 7, BLUE[2])
    cv.rect(13, by + 4, 21, by + 4, BLUE[2]), cv.rect(16, by + 4, 17, by + 5, GOLD[1])
    if up in W:                                                     # the near wing
        (ex, ey), (tx, ty) = W[up]
        wing(cv, 20, by - 3, ex, ey + dy, tx, ty + dy, PLUME, BLACK)
    else:                                                           # folded
        hs.ellipse(cv, 16, by - 1, 7.5, 3.8, PLUME)
        hs.capsule(cv, 12, by + 1, 6, by + 4, 1.5, None, flat=BLACK[1])
    cv.outline(OUT)
    if pose == "down":                                              # stars round its head
        for k in range(3):
            a = 2 * math.pi * (k / 3.0 + f / 6.0)
            x, y = int(hx + 9 * math.cos(a)), int(hy - 8 + 2.5 * math.sin(a))
            cv.set(x, y, GOLD[0]), cv.set(x - 1, y, GOLD[1]), cv.set(x + 1, y, GOLD[1]), cv.set(x, y - 1, GOLD[1]), cv.set(x, y + 1, GOLD[1])
    return cv


def hero_icon():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 6.5, 9, 5.0, 4.6, PLUME)
    poly(cv, [(9, 7), (15, 11), (15, 12.2), (8, 12)], BEAK[0])
    line(cv, 9, 11, 13, 12, BEAK[1])
    cv.rect(7, 8, 8, 10, OUT), cv.set(7, 8, WHITE)
    cv.rect(2, 2, 9, 5, BLUE[1]), cv.rect(3, 1, 8, 1, BLUE[0]), cv.rect(2, 5, 9, 5, BLUE[2]), cv.rect(8, 6, 12, 6, BLUE[3])
    cv.rect(7, 3, 8, 4, GOLD[1])
    cv.outline(OUT)
    return cv


# ---- the babies in their bundles ----------------------------------------------------------------------------------------------
SKY = [(170, 220, 255), (96, 164, 236)]
LEAF = [(170, 230, 150), (92, 176, 110)]
ROSE = [(255, 176, 176), (226, 96, 122)]
YEL = [(255, 236, 110), (246, 194, 54)]
GREY = [(182, 196, 222), (128, 144, 184)]
TEAR = SKY[1]


def baby_head(cv, kind, cx, cy, mood):
    """cx, cy: the middle of the head, 11 px wide."""
    fur = {"bunny": [WHITE, WHITE, PLUME[1], PLUME[1]], "chick": [YEL[0], YEL[0], YEL[1], YEL[1]],
           "elephant": [GREY[0], GREY[0], GREY[1], GREY[1]]}[kind]
    if kind == "bunny":
        d = {"calm": 0, "uneasy": 1, "cry": 2}.get(mood, 0)
        for s in (-1, 1):
            hs.capsule(cv, cx + s * 2.5, cy - 4, cx + s * (3 + d), cy - 9 + d, 1.7, fur)
            line(cv, cx + s * 2.5, cy - 5, cx + s * (3 + d) - (1 if s > 0 else 0), cy - 8 + d, PINK)
    elif kind == "chick":
        cv.rect(cx - 1, cy - 7, cx, cy - 5, YEL[1]), cv.set(cx + 1, cy - 7, YEL[1])
    else:
        for s in (-1, 1):
            hs.ellipse(cv, cx + s * 6.2, cy - 1, 3.0, 4.2, fur)
            hs.ellipse(cv, cx + s * 6.2, cy - 0.5, 1.5, 2.4, fur, flat=PINK)
    hs.ellipse(cv, cx, cy, 5.4, 4.9, fur)
    e = P_OUT
    if mood == "cry":
        for s in (-1, 1):
            x = cx - 4 if s < 0 else cx + 2
            cv.set(x if s < 0 else x + 1, cy - 1, e), cv.set(x + (1 if s < 0 else 0), cy, e), cv.set(x if s < 0 else x + 1, cy + 1, e)
            cv.rect(cx + (-5 if s < 0 else 4), cy + 2, cx + (-5 if s < 0 else 4), cy + 4, TEAR)
    elif mood == "happy":
        for x in (cx - 4, cx + 1):
            cv.set(x, cy, e), cv.set(x + 1, cy - 1, e), cv.set(x + 2, cy, e)
    elif mood == "uneasy":
        for x in (cx - 4, cx + 2):
            cv.rect(x, cy - 2, x + 1, cy, WHITE if kind != "bunny" else e), cv.set(x, cy - 1, e)
    else:
        for x in (cx - 3, cx + 2):
            cv.rect(x, cy - 1, x, cy, e)
    if kind == "chick":
        cv.rect(cx - 1, cy + 1, cx, cy + 2 + (mood in ("cry", "uneasy")), BEAK[0])
    elif kind == "elephant":
        hs.capsule(cv, cx - 0.5, cy + 1.5, cx - 0.5 - (mood != "calm"), cy + 5, 1.2, None, flat=GREY[1])
        cv.rect(cx - 1, cy + 1, cx - 1, cy + 3, GREY[0])
    else:
        cv.rect(cx - 1, cy + 1, cx, cy + 1, PINK)
        if mood in ("cry", "uneasy"):
            cv.rect(cx - 1, cy + 3, cx, cy + 4, ROSE[1])
        else:
            cv.set(cx - 2, cy + 2, e), cv.set(cx + 1, cy + 2, e)
    if mood != "cry":
        cv.set(cx - 5, cy + 2, PINK), cv.set(cx + 4, cy + 2, PINK)


def bundle(kind, i):
    mood = ("calm", "uneasy", "cry")[i]
    cloth = {"bunny": SKY, "chick": LEAF, "elephant": ROSE}[kind]
    cv = Canvas(24, 24)
    for s in (-1, 1):                                               # the sling, from the knot
        x = 12 + s * 8
        poly(cv, [(11, 1), (13, 1), (x + 1.5 + (s > 0), 14), (x - 1.5 - (s < 0), 14)], cloth[1] if s > 0 else cloth[0])
    baby_head(cv, kind, 12, 11, mood)
    for y in range(12, 24):                                         # the cloth
        w = 9.4 * math.sqrt(max(0, 1 - ((y + 0.5 - 12) / 10.4) ** 2)) if y > 13 else 9.4
        for x in range(24):
            X = x + 0.5 - 12
            if abs(X) <= w and y >= 15 - (X / 9.4) ** 2 * 3.4:
                dot = (x + (y // 4 % 2) * 3) % 6 in (2, 3) and y % 4 in (1, 2)
                cv.set(x, y, WHITE if dot and X < 5 else cloth[0] if X + (y - 16) * 0.6 < 2 else cloth[1])
    cv.rect(10, 0, 13, 2, cloth[0]), cv.rect(12, 1, 13, 2, cloth[1])
    cv.outline(P_OUT)
    return cv


def baby_home(i):
    kind, f = ("bunny", "chick", "elephant")[i // 2], i % 2
    cv = Canvas(24, 24)
    baby_head(cv, kind, 12, 15 - f, "happy")
    cv.rect(8, 20 - f, 15, 23, {"bunny": WHITE, "chick": YEL[0], "elephant": GREY[0]}[kind])     # (the nest hides the rest)
    cv.outline(P_OUT)
    return cv


def brolly():
    """The baby's own umbrella: every bundle has one."""
    cv = Canvas(24, 24)
    for y in range(1, 13):
        for x in range(24):
            X, Y = (x + 0.5 - 12) / 11.0, (y + 0.5 - 12) / 10.6
            if X * X + Y * Y <= 1 and not (y > 10 and (x - 1) % 7 in (2, 3, 4)):
                k = int((X + 1) * 2.5)
                cv.set(x, y, (ROSE[0], WHITE, ROSE[1], PLUME[1], ROSE[1])[max(0, min(4, k))])
    cv.rect(11, 12, 12, 23, YEL[1])
    cv.outline(P_OUT)
    return cv


# ---- the nest and the props -------------------------------------------------------------------------------------------------------
def nest(lit):
    """The rim's top is line 3 (the rules' height)."""
    cv = Canvas(48, 16)
    rng = random.Random(5)
    for y in range(3, 15):
        w = 22.4 - max(0, y - 6) ** 1.5 * 0.55
        for x in range(48):
            X = x + 0.5 - 24
            if abs(X) > w:
                continue
            if y < 6:                                               # the rim
                c = STRAW[0] if y == 3 or (lit and y < 5) else STRAW[1]
                if (x + y * 2) % 7 == 0 and not lit:
                    c = STRAW[2]
                if lit and y < 5:
                    c = WHITE
            else:                                                   # woven
                k = (x + (y // 3) * 4) % 8
                c = STRAW[1] if k < 4 else STRAW[2]
                if y % 3 == 2:
                    c = STRAW[2] if k < 4 else STRAW[3]
                if X > w - 5:
                    c = STRAW[2] if c == STRAW[1] else STRAW[3]
            cv.set(x, y, c)
    for _ in range(9):                                              # stray straws
        x, y = rng.randint(4, 43), rng.randint(6, 9)
        line(cv, x, y, x + rng.choice((-3, 3)), y + rng.choice((-1, 1, 2)), STRAW[0])
    cv.outline(P_OUT)
    return cv


def flag(f):
    cv = Canvas(16, 16)
    cv.rect(1, 1, 2, 15, WOOD[0])
    for x in range(3, 14):
        d = int(round(1.4 * math.sin(x * 0.7 + f * math.pi)))
        h = 4 - (x - 3) * 4 // 12
        cv.rect(x, 5 + d - h, x, 5 + d + h, RED[1] if d >= 0 else RED[0])
    cv.outline(P_OUT)
    return cv


def hull():
    cv = Canvas(48, 24)
    for y in range(7, 22):
        k = (y - 7) / 14.0
        for x in range(48):
            if 2 + k * 7 <= x + 0.5 <= 46 - k * 9:
                cv.set(x, y, WHITE if y < 10 else RED[1] if y < 13 else WOOD[0] if (y % 4) else WOOD[1])
                if x > 38 - k * 9 and y >= 10:
                    cv.set(x, y, RED[2] if y < 13 else WOOD[1])
    cv.outline(P_OUT)
    for x in range(1, 47):                                          # the water it sits in
        if (x // 3) % 3:
            cv.set(x, 22, SHADE_W[0])
        cv.set(x, 23, SHADE_W[1])
    return cv


SHADE_W = [(200, 236, 246), (96, 164, 206)]


def mast():
    cv = Canvas(8, 32)
    for y in range(32):
        cv.set(1, y, P_OUT), cv.set(6, y, P_OUT)
        for x in range(2, 6):
            cv.set(x, y, STRAW[0] if x == 2 and (y // 8) % 2 else WHITE if (y // 8) % 2 else RED[0] if x == 2 else RED[1])
        if (y // 8) % 2 == 0:
            cv.set(5, y, RED[2])
        else:
            cv.set(5, y, STRAW[1])
    return cv


def press(f):
    """The ring round the fingertip as it stays on the glass: small, wide, again and again: hold."""
    cv = Canvas(16, 16)
    r = 6.4 if f else 4
    for y in range(16):
        for x in range(16):
            d = math.hypot(x - 7.5, y - 7.5)
            if abs(d - r) < 0.6:
                cv.set(x, y, GOLD[0] if y < 8 else GOLD[1])
    cv.outline(P_OUT)
    return cv


def arrow():
    cv = Canvas(16, 16)
    cv.rect(6, 2, 9, 7, GOLD[1]), cv.rect(6, 2, 7, 7, GOLD[0])
    for i in range(6):
        cv.rect(2 + i, 8 + i, 13 - i, 8 + i, GOLD[1])
        cv.set(2 + i, 8 + i, GOLD[0])
    cv.outline(P_OUT)
    return cv


def ahead():
    a, cv = arrow(), Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            cv.set(y, x, a.get(x, y))
    return cv


def hand(f):
    """A white glove, its finger on the glass: hold here, let go."""
    cv = Canvas(16, 16)
    y = 1 if f else 0
    cv.rect(6, 1 + y, 7, 8 + y, WHITE)
    cv.rect(4, 7 + y, 12, 12 + y, WHITE), cv.rect(8, 5 + y, 11, 7 + y, WHITE), cv.rect(2, 7 + y, 4, 9 + y, WHITE)
    for x in (8, 10):
        cv.rect(x, 6 + y, x, 8 + y, SHADE_W[1])
    cv.rect(11, 8 + y, 12, 12 + y, SHADE_W[0]), cv.rect(5, 13 + y, 11, 13 + y, RED[1])
    cv.outline(P_OUT)
    if f:
        cv.set(3, 1, GOLD[1]), cv.set(10, 1, GOLD[1]), cv.set(2, 3, GOLD[1]), cv.set(11, 3, GOLD[1])
    return cv


def ouch(f):
    """what the stork crashed into: a red star with a white heart"""
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            dx, dy = x - 7.5, y - 7.5
            a, d = math.atan2(dy, dx), math.hypot(dx, dy)
            if d < (7.2 if f == 0 else 6.2) * (0.74 + 0.26 * math.cos(a * 6 + (0.6 if f == 0 else math.pi))):
                cv.set(x, y, WHITE if d < 2.4 else RED[1])
    cv.outline(P_OUT)
    return cv


def star8(empty):
    cv = Canvas(8, 8)
    rows = ("00011000", "00011000", "11111111", "01111110", "00111100", "01111110", "01100110", "00000000")
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c == "1":
                cv.set(x, y, (92, 84, 128) if empty else GOLD[0] if x + y < 6 else GOLD[1])
    return cv


def dot(i):
    cv = Canvas(8, 8)
    if i == 0:
        cv.rect(3, 2, 4, 4, WHITE)
        cv.rect(3, 5, 4, 5, SHADE_W[1])
    else:
        cv.rect(2, 2, 5, 5, GOLD[1]), cv.rect(2, 2, 4, 3, GOLD[0])
        cv.outline(P_OUT)
    return cv


def rope():
    cv = Canvas(8, 8)
    cv.rect(3, 3, 4, 4, STRAW[0]), cv.set(4, 4, STRAW[1])
    cv.outline(P_OUT)
    return cv


def shadow():
    cv = Canvas(24, 8)
    for y in range(8):
        for x in range(24):
            if ((x + 0.5 - 12) / 11.0) ** 2 + ((y + 0.5 - 4) / 3.0) ** 2 <= 1 and hs.checker(x, y):
                cv.set(x, y, P_OUT)
    return cv


def puff(f):
    cv = Canvas(8, 8)
    r = [1.8, 2.8, 3.6][f]
    for y in range(8):
        for x in range(8):
            d = math.hypot(x + 0.5 - 4, y + 0.5 - 4)
            if d < r and (f == 0 or hs.checker(x, y, f)):
                cv.set(x, y, WHITE if d < r - 1 else SHADE_W[0])
    return cv


DIGIT = {"+": "000 010 111 010 000", "0": "111 101 101 101 111", "1": "010 110 010 010 111", "2": "111 001 111 100 111",
         "3": "111 001 111 001 111", "4": "101 101 111 001 001", "5": "111 100 111 001 111", "6": "111 100 111 101 111",
         "7": "111 001 001 010 010", "8": "111 101 111 101 111", "9": "111 101 111 001 111"}


def num(f):
    cv = Canvas(8, 16)
    for y, r in enumerate(DIGIT["+0123456789"[f]].split()):
        for x, c in enumerate(r):
            if c == "1":
                cv.rect(1 + x * 2, (2, 4, 7, 9, 12)[y], 2 + x * 2, (3, 6, 8, 11, 13)[y], GOLD[0] if y < 2 else GOLD[1])
    cv.outline(P_OUT, diag=True)
    return cv


# ---- what flies --------------------------------------------------------------------------------------------------------------------
CLOUD = [(255, 255, 255), (226, 236, 250), (176, 194, 228)]
STORM = [(150, 128, 184), (108, 88, 148), (74, 58, 112)]
A_OUT = (44, 34, 78)
A_GOLD = [(255, 240, 150), (252, 200, 70)]


def puffs(cv, balls, ramp):
    for x, y, r in balls:
        hs.ellipse(cv, x, y, r, r * 0.92, [ramp[0], ramp[0], ramp[1], ramp[1]])
    for y in range(cv.h):                                           # a flat, darker belly
        for x in range(cv.w):
            if cv.get(x, y) and cv.get(x, y + 3) is None:
                cv.set(x, y, ramp[2])


def blow(f):
    """The cloud that blows, cheeks full: to the right."""
    cv = Canvas(40, 24)
    puffs(cv, ((9, 14, 7), (17, 10, 8.4), (25, 13, 7.6)), CLOUD)
    cv.rect(18, 8, 19, 10, A_OUT), cv.rect(24, 8, 25, 10, A_OUT)
    cv.rect(17, 6, 19, 6, A_OUT), cv.rect(24, 6, 26, 6, A_OUT)
    hs.ellipse(cv, 27.5 + f, 14, 3.0 + f * 0.5, 2.6 + f * 0.4, CLOUD, flat=(255, 170, 178))
    hs.ellipse(cv, 32 + f, 14.5, 2.0, 1.8, CLOUD, flat=A_OUT)
    cv.outline(A_OUT)
    for k in range(3):                                              # its breath
        x = 36 + f
        cv.rect(x, 12 + k * 3, min(39, x + 2), 12 + k * 3, CLOUD[0])
    return cv


def storm(f):
    cv = Canvas(48, 32)
    puffs(cv, ((10, 14, 8), (20, 10, 9), (31, 11, 9), (39, 15, 7)), STORM)
    for x, s in ((16, 1), (28, -1)):                                # the eyes, the brows
        cv.rect(x, 10, x + 4, 14, CLOUD[0]), cv.rect(x + (2 if s > 0 else 1), 12, x + (3 if s > 0 else 2), 14, A_OUT)
        for k in range(7):
            y = 7 + k // 2 if s > 0 else 10 - k // 2
            cv.rect(x - 1 + k, y, x - 1 + k, y + 1, A_OUT)
    cv.rect(21, 18, 27, 19, A_OUT), cv.set(20, 20, A_OUT), cv.set(28, 20, A_OUT)
    cv.outline(A_OUT)
    if f:
        for x in (13, 33):                                          # a small bolt
            poly(cv, [(x, 22), (x + 4, 22), (x + 2, 25), (x + 5, 25), (x, 31), (x + 1, 27), (x - 2, 27)], A_GOLD[1])
            line(cv, x + 1, 22, x, 26, A_GOLD[0])
    return cv


CROW = [(96, 104, 160), (62, 64, 112)]


def crow(f):
    cv = Canvas(24, 16)
    hs.ellipse(cv, 12, 8.5, 6.4, 3.6, [CROW[0], CROW[0], CROW[1], CROW[1]])
    hs.ellipse(cv, 6, 7, 3.2, 3.0, [CROW[0], CROW[0], CROW[1], CROW[1]])
    poly(cv, [(4, 6), (0, 8), (4, 9)], A_GOLD[1])
    poly(cv, [(17, 7), (23, 5), (23, 9), (17, 10)], CROW[1])
    cv.rect(5, 5, 6, 6, CLOUD[0]), cv.set(5, 6, A_OUT)
    if f == 0:
        poly(cv, [(9, 7), (13, 0), (18, 1), (15, 8)], CROW[0])
    elif f == 1:
        poly(cv, [(9, 6), (18, 4), (20, 7), (13, 9)], CROW[0])
    else:
        poly(cv, [(9, 8), (13, 15), (18, 14), (15, 8)], CROW[0])
    cv.outline(A_OUT)
    return cv


def sun():
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            d = math.hypot(x + 0.5 - 16, y + 0.5 - 16)
            if d < 11:
                cv.set(x, y, A_GOLD[0] if d < 9.4 else A_GOLD[1])
            elif d < 15.5 and hs.checker(x, y) and d < 13.5:
                cv.set(x, y, A_GOLD[1])
    return cv


def moon():
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            d = math.hypot(x + 0.5 - 16, y + 0.5 - 16)
            if d < 12:
                cv.set(x, y, CLOUD[0] if d < 10.6 else CLOUD[1])
    for mx, my, r in ((12, 12, 2.6), (20, 18, 3.4), (12, 21, 1.8), (19, 9, 1.5)):
        hs.ellipse(cv, mx, my, r, r, CLOUD, flat=CLOUD[1])
    return cv


def streak(f):
    cv = Canvas(16, 8)
    if f == 0:
        cv.rect(1, 3, 14, 3, CLOUD[0]), cv.rect(5, 4, 12, 4, CLOUD[1])
    else:
        hs.ellipse(cv, 8, 4, 3.4, 2.0, None, flat=(150, 206, 104))
        cv.rect(5, 4, 11, 4, (92, 150, 84))
        cv.outline(A_OUT)
    return cv


def rise():
    cv = Canvas(8, 16)
    for y in range(16):
        x = 3 + int(round(1.5 * math.sin(y * 0.6)))
        cv.set(x, y, CLOUD[0]), cv.set(x + 1, y, A_GOLD[0])
    return cv


def feather(f):
    cv = Canvas(8, 8)
    hs.capsule(cv, 2, 6, 6, 2 + f * 2, 1.2, None, flat=CLOUD[0])
    line(cv, 1, 7, 5, 3 + f * 2, CLOUD[2])
    return cv


def twinkle(f):
    cv = Canvas(8, 8)
    cv.set(3, 3, CLOUD[0])
    if f:
        for x, y in ((2, 3), (4, 3), (3, 2), (3, 4)):
            cv.set(x, y, CLOUD[2])
    return cv


def sprite_frame(name, i):
    if name == "hero_icon":
        return hero_icon()
    if name.startswith("hero_"):
        return stork(name[5:], i)
    if name in ("bunny", "chick", "elephant"):
        return bundle(name, i)
    f = {"baby": baby_home, "ouch": ouch, "star": star8, "nest": nest, "flag": flag, "hand": hand, "press": press, "dot": dot, "num": num, "puff": puff,
         "blow": blow, "storm": storm, "crow": crow, "streak": streak, "feather": feather, "twinkle": twinkle}.get(name)
    if f:
        return f(i)
    return {"brolly": brolly, "hull": hull, "mast": mast, "arrow": arrow, "ahead": ahead, "rope": rope, "shadow": shadow, "sun": sun, "moon": moon,
            "rise": rise}[name]()


# ---- the four lands: one palette of 15 colours each ---------------------------------------------------------------------------------
VIL = dict(g=[(190, 226, 104), (134, 196, 78), (84, 150, 66)], e=[(204, 150, 94), (170, 116, 72), (124, 80, 60)],
           w=[(255, 246, 218), (236, 212, 172), (192, 158, 130)], r=[(244, 140, 98), (212, 88, 68), (154, 54, 60)],
           b=(112, 172, 216), o=(58, 34, 50))
FOR = dict(l=[(160, 212, 112), (92, 166, 88), (50, 120, 84), (30, 80, 72)], t=[(206, 150, 98), (156, 102, 68), (106, 66, 56)],
           g=[(168, 214, 100), (112, 170, 80)], e=[(150, 104, 74), (110, 72, 60)], m=(228, 84, 72), c=(255, 242, 214), o=(32, 30, 50))
HAR = dict(w=[(196, 238, 240), (110, 194, 218), (64, 146, 194), (42, 102, 158), (32, 76, 130)], t=[(228, 176, 118), (180, 124, 82), (122, 78, 66)],
           c=[(255, 250, 236), (206, 206, 222)], r=[(230, 88, 74), (166, 54, 64)], y=(255, 224, 112), k=(122, 122, 148), o=(30, 32, 62))
TOW = dict(a=[(136, 118, 180), (104, 88, 154), (74, 62, 122)], b=[(90, 104, 172), (60, 70, 130), (40, 46, 96)], y=[(255, 228, 134), (244, 170, 86)],
           s=[(118, 122, 162), (84, 86, 128), (58, 58, 98)], c=(238, 238, 250), r=(222, 96, 114), t=(94, 188, 194), o=(24, 20, 48))


def bush(cv):
    P = VIL
    g = [P["g"][0], P["g"][1], P["g"][1], P["g"][2]]
    for x, y, r in ((10, 16, 7.5), (30, 17, 7), (20, 13, 8.5)):
        hs.ellipse(cv, x, y, r, r, g)
    cv.rect(5, 18, 34, 23, P["g"][2])
    for x, y in ((9, 13), (17, 9), (25, 14), (31, 15), (14, 18), (22, 19)):
        cv.set(x, y, P["r"][0]), cv.set(x + 1, y, P["w"][0]), cv.set(x, y + 1, P["r"][1])
    cv.outline(P["o"])


def cottage(cv):
    P = VIL
    cv.rect(43, 7, 50, 26, P["r"][1]), cv.rect(43, 7, 44, 26, P["r"][0]), cv.rect(49, 9, 50, 26, P["r"][2])
    cv.rect(42, 6, 51, 8, P["w"][2]), cv.rect(42, 6, 51, 6, P["w"][1])
    cv.rect(9, 32, 54, 63, P["w"][0]), cv.rect(46, 32, 54, 63, P["w"][1]), cv.rect(9, 32, 54, 38, P["w"][1])
    poly(cv, [(4, 38), (22, 15), (42, 15), (60, 38)], lambda x, y: P["r"][2] if y > 35 else P["r"][0] if (y % 5 == 0) else P["r"][1])
    for y in range(17, 36, 5):
        for x in range(4 + (y // 5 % 2) * 3, 60, 6):
            if cv.get(x, y) == P["r"][1]:
                cv.set(x, y, P["r"][2]), cv.set(x, y + 1, P["r"][2])
    cv.rect(26, 45, 36, 63, P["r"][2]), cv.rect(27, 46, 35, 63, P["b"]), cv.rect(33, 54, 34, 55, P["w"][0])
    for x in (13, 41):
        cv.rect(x, 45, x + 9, 54, P["w"][2]), cv.rect(x + 1, 46, x + 8, 53, P["b"]), cv.rect(x + 4, 46, x + 5, 53, P["w"][0])
        cv.rect(x + 1, 49, x + 8, 49, P["w"][0]), cv.rect(x - 1, 55, x + 10, 57, P["e"][1])
        for k in range(0, 10, 2):
            cv.set(x + k, 54, P["r"][0]), cv.set(x + k + 1, 54, P["g"][1])
    cv.rect(9, 61, 25, 63, P["g"][2]), cv.rect(38, 61, 54, 63, P["g"][2])
    cv.outline(P["o"])


def tree(cv):
    P = VIL
    cv.rect(20, 40, 27, 71, P["e"][1]), cv.rect(20, 40, 21, 71, P["e"][0]), cv.rect(26, 40, 27, 71, P["e"][2])
    cv.rect(18, 69, 29, 71, P["e"][2])
    g = [P["g"][0], P["g"][1], P["g"][1], P["g"][2]]
    for x, y, r in ((14, 34, 9.5), (34, 34, 9.5), (24, 40, 10), (15, 22, 10), (33, 21, 10), (24, 15, 11)):
        hs.ellipse(cv, x, y, r, r, g)
    for x, y in ((14, 18), (30, 14), (36, 28), (22, 30), (12, 34), (28, 42), (22, 8)):
        cv.rect(x, y, x + 2, y + 2, P["r"][1]), cv.set(x, y, P["r"][0])
    cv.outline(P["o"])


def mill(cv):
    P = VIL
    poly(cv, [(19, 26), (37, 26), (42, 104), (14, 104)], lambda x, y: P["w"][0] if x < 27 else P["w"][1] if x < 36 else P["w"][2])
    for y in range(32, 104, 9):
        for x in range(16 + (y // 9 % 2) * 6, 40, 12):
            if cv.get(x, y):
                cv.rect(x, y, x + 3, y, P["w"][2])
    poly(cv, [(16, 28), (22, 12), (34, 12), (40, 28)], P["r"][1])
    line(cv, 22, 13, 17, 26, P["r"][0]), line(cv, 34, 13, 39, 26, P["r"][2]), cv.rect(24, 9, 32, 12, P["r"][1])
    cv.rect(23, 86, 33, 103, P["r"][2]), cv.rect(24, 88, 32, 103, P["e"][1])
    for y in (46, 66):
        cv.rect(24, y, 31, y + 9, P["w"][2]), cv.rect(25, y + 1, 30, y + 8, P["b"])
    cv.outline(P["o"])
    for k in range(4):                                              # the sails
        a = math.pi / 4 + k * math.pi / 2 + 0.12
        ca, sa = math.cos(a), math.sin(a)
        for d in range(4, 27):
            for e in range(0, 6):
                x, y = 28 + ca * d - sa * e, 27 + sa * d + ca * e
                edge = e in (0, 5) or d == 26 or d % 5 == 0
                if d > 7 or e == 0:
                    cv.set(int(round(x)), int(round(y)), P["e"][2] if edge else P["w"][0])
    cv.rect(26, 25, 30, 29, P["e"][2]), cv.rect(27, 26, 28, 27, P["e"][0])


def stump(cv):
    P = FOR
    cv.rect(11, 7, 28, 23, P["t"][1]), cv.rect(11, 7, 14, 23, P["t"][0]), cv.rect(25, 7, 28, 23, P["t"][2])
    poly(cv, [(6, 24), (11, 16), (28, 16), (34, 24)], P["t"][1])
    hs.ellipse(cv, 20, 8, 9.4, 3.0, None, flat=P["t"][0])
    hs.ellipse(cv, 20, 8, 5.4, 1.7, None, flat=P["t"][1]), cv.rect(18, 8, 21, 8, P["t"][0])
    for x, y, r in ((6, 16, 4.4), (33, 14, 5)):                     # the mushrooms
        cv.rect(int(x) - 1, y, int(x) + 1, 23, P["c"])
        for yy in range(int(y - r), y + 2):
            for xx in range(int(x - r) - 1, int(x + r) + 2):
                if math.hypot(xx + 0.5 - x, (yy + 0.5 - y) * 1.1) <= r:
                    cv.set(xx, yy, P["m"])
        cv.set(int(x) - 2, y - 2, P["c"]), cv.set(int(x) + 1, y - 3, P["c"]), cv.set(int(x) + 2, y, P["c"])
    cv.outline(P["o"])


def pine(cv, w, h, tiers):
    P = FOR
    cx = w * 4
    top, bot = 5, h * 8 - 10
    cv.rect(cx - 3, bot - 4, cx + 3, h * 8 - 1, P["t"][1]), cv.rect(cx - 3, bot - 4, cx - 2, h * 8 - 1, P["t"][0])
    cv.rect(cx + 2, bot - 4, cx + 3, h * 8 - 1, P["t"][2]), cv.rect(cx - 5, h * 8 - 2, cx + 5, h * 8 - 1, P["t"][2])
    span = (bot - top) / float(tiers)
    for k in range(tiers - 1, -1, -1):
        y0, y1 = top + span * k - (4 if k else 0), top + span * (k + 1) + 3
        w0 = (cx - 5) * (k + 1.0) / tiers
        for y in range(int(y0), int(y1) + 1):
            f = (y - y0) / (y1 - y0)
            half = 1 + w0 * f
            for x in range(int(cx - half), int(cx + half) + 1):
                zig = (x % 6) in (0, 1) and y > y1 - 2
                if zig:
                    continue
                u = (x - cx) / half
                c = P["l"][1] if u < -0.05 else P["l"][2] if u < 0.6 else P["l"][3]
                if u < -0.4 and f > 0.35 and (x + y) % 7 < 3:
                    c = P["l"][0]
                if y > y1 - 4 and u > -0.5:
                    c = P["l"][3]
                cv.set(x, y, c)
    cv.outline(P["o"])


def crates(cv):
    P = HAR

    def box(x, y, s):
        cv.rect(x, y, x + s, y + s, P["t"][1]), cv.rect(x, y, x + s, y + 1, P["t"][0]), cv.rect(x, y, x + 1, y + s, P["t"][0])
        cv.rect(x, y + s - 1, x + s, y + s, P["t"][2]), cv.rect(x + s - 1, y, x + s, y + s, P["t"][2])
        line(cv, x + 2, y + s - 2, x + s - 2, y + 2, P["t"][0])
    cv.rect(2, 18, 37, 21, P["t"][0]), cv.rect(2, 21, 37, 22, P["t"][2])
    for x in (5, 19, 32):
        cv.rect(x, 22, x + 3, 31, P["t"][1]), cv.rect(x + 3, 22, x + 3, 31, P["t"][2])
    box(9, 3, 14)
    hs.ellipse(cv, 30, 11, 5.0, 7.0, [P["r"][0], P["r"][0], P["r"][1], P["r"][1]])
    cv.rect(26, 9, 33, 9, P["y"]), cv.rect(26, 14, 33, 14, P["y"])
    cv.outline(P["o"])


def hut(cv):
    P = HAR
    for x in (9, 26, 43):
        cv.rect(x, 48, x + 3, 63, P["t"][1]), cv.rect(x + 3, 48, x + 3, 63, P["t"][2])
    cv.rect(5, 45, 50, 48, P["t"][0]), cv.rect(5, 48, 50, 49, P["t"][2])
    for x in range(9, 47):
        c = P["w"][1] if (x // 4) % 2 else P["c"][0]
        cv.rect(x, 24, x, 44, c if x < 41 else P["w"][2] if (x // 4) % 2 else P["c"][1])
    poly(cv, [(5, 27), (18, 7), (38, 7), (51, 27)], lambda x, y: P["r"][1] if y > 23 or x > 42 else P["r"][0])
    line(cv, 18, 8, 7, 25, P["c"][1])
    cv.rect(24, 30, 32, 44, P["t"][2]), cv.rect(25, 31, 31, 44, P["t"][1]), cv.rect(13, 31, 19, 37, P["o"]), cv.rect(14, 32, 18, 36, P["y"])
    hs.ellipse(cv, 38.5, 35, 4.2, 4.2, None, flat=P["r"][0]), hs.ellipse(cv, 38.5, 35, 2.0, 2.0, None, flat=P["w"][2])
    cv.outline(P["o"])


def sail(cv):
    P = HAR
    cv.rect(27, 5, 29, 66, P["t"][1]), cv.rect(27, 5, 27, 66, P["t"][0])
    poly(cv, [(26, 8), (26, 58), (8, 58)], lambda x, y: P["r"][0] if (y // 8) % 2 else P["c"][0])
    poly(cv, [(31, 14), (31, 58), (50, 58)], lambda x, y: P["c"][0] if x < 38 else P["c"][1])
    poly(cv, [(3, 63), (53, 63), (45, 78), (11, 78)], lambda x, y: P["c"][0] if y < 66 else P["t"][0] if x < 34 else P["t"][1])
    cv.rect(8, 74, 47, 77, P["t"][2])
    poly(cv, [(30, 3), (38, 6), (30, 9)], P["y"])
    cv.outline(P["o"])
    for x in range(2, 54):
        cv.set(x, 79, P["w"][0] if (x // 3) % 3 else P["w"][1])


def light(cv):
    P = HAR
    poly(cv, [(4, 112), (8, 98), (18, 94), (34, 94), (42, 100), (45, 112)], lambda x, y: P["k"] if (x + y) % 11 else P["c"][1])
    poly(cv, [(17, 24), (31, 24), (35, 98), (13, 98)],
         lambda x, y: (P["r"][0] if x < 27 else P["r"][1]) if (y // 14) % 2 else (P["c"][0] if x < 27 else P["c"][1]))
    cv.rect(13, 22, 35, 25, P["k"]), cv.rect(13, 22, 35, 22, P["c"][1])
    cv.rect(17, 11, 31, 21, P["y"]), cv.rect(23, 11, 24, 21, P["c"][0]), cv.rect(29, 11, 31, 21, P["t"][0])
    poly(cv, [(14, 12), (24, 3), (34, 12)], P["r"][1]), line(cv, 23, 4, 16, 10, P["r"][0])
    cv.rect(21, 84, 27, 97, P["o"]), cv.rect(22, 85, 26, 97, P["t"][1])
    for y in (44, 66):
        cv.rect(22, y, 25, y + 5, P["o"])
    cv.outline(P["o"])


def lit_windows(cv, x0, x1, y0, y1, dx, dy, w, h, rng, P):
    for y in range(y0, y1, dy):
        for x in range(x0, x1, dx):
            on = rng.random() < 0.6
            cv.rect(x - 1, y - 1, x + w, y + h, P["b"][2])
            cv.rect(x, y, x + w - 1, y + h - 1, (P["y"][0] if on else P["b"][1]))
            if on:
                cv.rect(x, y + h - 2, x + w - 1, y + h - 1, P["y"][1])
            cv.rect(x + w // 2, y, x + w // 2, y + h - 1, P["b"][2])


def kiosk(cv):
    P = TOW
    cv.rect(6, 12, 33, 31, P["a"][2]), cv.rect(8, 13, 31, 21, P["y"][1]), cv.rect(8, 13, 31, 15, P["y"][0])
    cv.rect(4, 22, 35, 31, P["a"][1]), cv.rect(4, 22, 35, 23, P["a"][0])
    for x, c in ((10, P["r"]), (15, P["t"]), (20, P["c"]), (25, P["r"])):
        hs.ellipse(cv, x + 1, 20, 2.6, 2.6, None, flat=c)
    for x in range(3, 37):
        c = P["r"] if (x // 5) % 2 else P["c"]
        cv.rect(x, 5, x, 11 + (1 if x % 5 in (1, 2, 3) else 0), c)
    cv.outline(P["o"])


def town_house(cv, x0, x1, top, bot, body, rng, P, roof="gable"):
    a = P["a"] if body == "a" else P["s"]
    cv.rect(x0, top, x1, bot, a[1]), cv.rect(x0, top, x0 + 2, bot, a[0]), cv.rect(x1 - 4, top, x1, bot, a[2])


def yard(cv):
    P = TOW
    rng = random.Random(4)
    for x0, x1 in ((4, 27), (68, 91)):
        town_house(cv, x0, x1, 18, 63, "a", rng, P)
        poly(cv, [(x0 - 2, 19), (x0 + 5, 6), (x1 - 5, 6), (x1 + 3, 19)], lambda x, y: P["b"][0] if y < 8 else P["b"][2] if y > 17 else P["b"][1])
        lit_windows(cv, x0 + 5, x1 - 5, 25, 58, 9, 13, 5, 7, rng, P)
    cv.rect(28, 30, 67, 63, P["s"][2]), cv.rect(28, 30, 67, 31, P["s"][1])      # the yard's wall
    for y in range(36, 63, 6):
        for x in range(30 + (y // 6 % 2) * 5, 66, 10):
            cv.rect(x, y, x + 5, y, P["s"][1])
    cv.outline(P["o"])
    for x in range(28, 68):                                         # the line and what dries on it
        y = 15 + int(round(3 * (1 - ((x - 47.5) / 20.0) ** 2)))
        cv.set(x, y, P["c"])
    for x, w, h, c in ((31, 7, 9, P["c"]), (40, 6, 12, P["r"]), (48, 8, 8, P["t"]), (58, 6, 11, P["c"])):
        y = 16 + int(round(3 * (1 - ((x + w / 2.0 - 47.5) / 20.0) ** 2)))
        cv.rect(x, y, x + w - 1, y + h - 1, c), cv.rect(x + w - 1, y, x + w - 1, y + h - 1, P["a"][0])
        cv.rect(x, y + h, x + w - 1, y + h, P["o"])


def house(cv):
    P = TOW
    rng = random.Random(9)
    town_house(cv, 5, 50, 24, 87, "s", rng, P)
    poly(cv, [(2, 26), (14, 7), (41, 7), (54, 26)], lambda x, y: P["b"][0] if y < 9 or (y % 6 == 0 and x < 40) else P["b"][2] if y > 23 or x > 45 else P["b"][1])
    cv.rect(22, 13, 32, 23, P["s"][0]), cv.rect(24, 15, 30, 22, P["y"][0]), cv.rect(27, 15, 27, 22, P["b"][2])
    lit_windows(cv, 10, 46, 31, 70, 13, 15, 7, 9, rng, P)
    cv.rect(23, 73, 32, 87, P["b"][2]), cv.rect(24, 75, 31, 87, P["r"]), cv.rect(24, 75, 31, 77, P["y"][0])
    cv.outline(P["o"])


def clock(cv):
    P = TOW
    cv.rect(6, 25, 33, 111, P["a"][1]), cv.rect(6, 25, 8, 111, P["a"][0]), cv.rect(29, 25, 33, 111, P["a"][2])
    cv.rect(4, 23, 35, 26, P["a"][0]), cv.rect(4, 52, 35, 54, P["a"][0]), cv.rect(4, 55, 35, 55, P["a"][2])
    poly(cv, [(3, 24), (20, 3), (37, 24)], lambda x, y: P["b"][0] if x < 18 else P["b"][1] if x < 26 else P["b"][2])
    hs.ellipse(cv, 20, 39.5, 10.4, 10.4, None, flat=P["b"][2]), hs.ellipse(cv, 20, 39.5, 9.0, 9.0, None, flat=P["y"][0])
    line(cv, 20, 39, 20, 33, P["o"]), line(cv, 20, 39, 25, 42, P["o"])
    for x, y in ((20, 32), (27, 39), (20, 46), (12, 39)):
        cv.set(x, y, P["y"][1])
    for y in (62, 80):
        cv.rect(16, y, 23, y + 12, P["b"][2]), cv.rect(17, y + 1, 22, y + 11, P["y"][1] if y == 62 else P["b"][1])
    cv.rect(14, 98, 25, 111, P["b"][2]), cv.rect(16, 100, 23, 111, P["s"][2])
    cv.outline(P["o"])


def stand(cv, land):
    """32x32: the cap (8 lines), what repeats (16), the foot (8)."""
    if land == 0:
        P = VIL
        cv.rect(12, 0, 19, 31, P["e"][1]), cv.rect(12, 0, 13, 31, P["e"][0]), cv.rect(18, 0, 19, 31, P["e"][2])
        for y in (11, 19):
            cv.rect(14, y, 17, y, P["e"][2])
        for y in range(8, 24):                                      # a creeper
            x = 15 + int(round(3.5 * math.sin((y - 8) * math.pi / 8)))
            cv.rect(x, y, x + 1, y, P["g"][1])
        cv.rect(10, 11, 12, 13, P["g"][0]), cv.rect(19, 19, 21, 21, P["g"][0]), cv.set(11, 12, P["r"][0]), cv.set(20, 20, P["r"][0])
        poly(cv, [(8, 0), (24, 0), (19, 6), (13, 6)], P["e"][1])
        poly(cv, [(7, 32), (11, 26), (21, 26), (25, 32)], P["g"][2])
    elif land == 1:
        P = FOR
        cv.rect(9, 0, 22, 31, P["t"][1]), cv.rect(9, 0, 11, 31, P["t"][0]), cv.rect(20, 0, 22, 31, P["t"][2])
        for x, y in ((13, 9), (16, 13), (13, 18), (17, 20)):
            cv.rect(x, y, x, y + 3, P["t"][2])
        cv.rect(17, 10, 18, 11, P["t"][0])
        poly(cv, [(5, 0), (27, 0), (23, 6), (9, 6)], P["t"][1])
        poly(cv, [(4, 32), (9, 25), (22, 25), (28, 32)], P["t"][1]), cv.rect(20, 28, 25, 31, P["t"][2])
        cv.rect(4, 30, 12, 31, P["g"][1])
    elif land == 2:                                                 # (the harbour's nests are on boats: sprites)
        return
    else:
        P = TOW
        for y in range(32):
            for x in range(7, 25):
                j = y % 8 in (3, 7) or (x + (y // 4 % 2) * 4) % 8 == 0
                cv.set(x, y, P["b"][2] if j else P["a"][0] if x < 11 else P["a"][1] if x < 20 else P["a"][2])
        cv.rect(4, 0, 27, 4, P["s"][0]), cv.rect(4, 4, 27, 5, P["s"][2])
        cv.rect(5, 28, 26, 31, P["s"][1]), cv.rect(5, 28, 26, 28, P["s"][0])
    # the outline at the sides only: the rows repeat
    o = (VIL, FOR, HAR, TOW)[land]["o"]
    add = [(x, y) for y in range(32) for x in range(32) if cv.get(x, y) is None and (cv.get(x - 1, y) or cv.get(x + 1, y))]
    for x, y in add:
        cv.set(x, y, o)


def prop_picture(name):
    w, h = next((p[1], p[2]) for p in PROPS if p[0] == name)
    cv = Canvas(w * 8, h * 8)
    if name.startswith("pine"):
        pine(cv, w, h, {"pine_s": 3, "pine_m": 4, "pine_l": 5}[name])
    elif name.startswith("stand"):
        stand(cv, ("village", "woods", "harbour", "town").index(name[6:]))
    else:
        {"bush": bush, "cottage": cottage, "tree": tree, "mill": mill, "stump": stump, "crates": crates, "hut": hut, "sail": sail,
         "light": light, "kiosk": kiosk, "yard": yard, "house": house, "clock": clock}[name](cv)
    return cv


# ---- the grounds: 128 px each; line 0 is stage y 200 ---------------------------------------------------------------------------------------
def grounds():
    cv = Canvas(GROUND[1], GROUND[2])
    rng = random.Random(11)

    def tufts(x0, c, n, flowers=()):
        for _ in range(n):
            x, h = rng.randint(1, 125), rng.randint(2, 5)
            for k in range(3):
                cv.rect(x0 + x + k, 8 - h + abs(k - 1) * 2, x0 + x + k, 7, c[k % len(c)])
        for i, f in enumerate(flowers):
            x = 9 + i * (118 // len(flowers))
            cv.rect(x0 + x + 1, 5, x0 + x + 1, 7, c[-1])
            cv.set(x0 + x, 3, f), cv.set(x0 + x + 2, 3, f), cv.set(x0 + x + 1, 2, f), cv.set(x0 + x + 1, 4, f), cv.set(x0 + x + 1, 3, VIL["w"][0])

    # the village and the woods: grass, then earth with stones
    for land, x0, P in ((0, 0, VIL), (1, 128, FOR)):
        g, e = P["g"], P["e"]
        for x in range(128):
            edge = 18 + int(round(2 * math.sin(x * math.pi / 16) + 1.5 * math.sin(x * math.pi / 8 + 1)))
            for y in range(8, 104):
                c = P["o"] if y == 8 else g[0] if y < 11 else g[1] if y < edge else (g[2] if land == 0 else P["l"][2]) if y < edge + 2 else \
                    e[0] if y < 32 else e[1] if y < 40 or land == 0 else e[1]
                cv.set(x0 + x, y, c)
        for x, y in ((9, 27), (37, 33), (62, 26), (90, 35), (113, 28)):
            hs.ellipse(cv, x0 + x, y, 3.4, 2.2, None, flat=P["w"][2] if land == 0 else P["t"][1])
            cv.rect(x0 + x - 2, y - 2, x0 + x, y - 2, P["w"][1] if land == 0 else P["t"][0])
        for bx in (0, 64):                                          # below: a 64-px pattern
            for x, y in ((8, 48), (30, 56), (52, 46), (18, 70), (44, 76), (60, 90), (6, 92), (30, 98)):
                hs.ellipse(cv, x0 + bx + x, y, 3.6, 2.0, None, flat=e[2] if land == 0 else P["t"][2])
        tufts(x0, [g[1], g[0], g[2] if land == 0 else P["l"][2]], 16 if land == 0 else 12,
              (VIL["r"][0], VIL["b"], VIL["w"][1], VIL["r"][1]) if land == 0 else ())
        if land == 1:
            for x in (22, 84):                                      # small mushrooms
                cv.rect(x0 + x + 1, 4, x0 + x + 2, 7, P["c"]), cv.rect(x0 + x - 1, 2, x0 + x + 4, 3, P["m"]), cv.set(x0 + x + 1, 2, P["c"])
    # the harbour: water
    x0, w = 256, HAR["w"]
    for x in range(128):
        crest = int(round(1.4 * math.sin(x * math.pi / 8)))
        for y in range(6 + crest, 104):
            c = w[0] if y < 8 + crest else w[1] if y < 14 + crest else w[2] if y < 26 else w[3] if y < 40 else w[4]
            cv.set(x0 + x, y, c)
    for x, y, n, c in ((6, 18, 9, 0), (44, 16, 12, 0), (90, 20, 10, 0), (24, 30, 14, 1), (70, 32, 12, 1), (108, 29, 11, 1)):
        for k in range(n):
            cv.set(x0 + (x + k) % 128, y + (1 if 2 < k < n - 3 else 0), w[c])
    for bx in (0, 64):
        for x, y, n in ((6, 50, 12), (38, 62, 16), (12, 78, 14), (44, 92, 12)):
            for k in range(n):
                cv.set(x0 + bx + x + k, y + (1 if 3 < k < n - 4 else 0), w[3])
    # the town: a kerb, cobbles
    x0, s = 384, TOW["s"]
    for x in range(128):
        for y in range(8, 104):
            c = TOW["o"] if y == 8 else s[0] if y < 11 else s[1] if y < 15 else TOW["b"][2] if y == 15 else None
            if c is None:
                r = (y - 16) // 6
                j = (y - 16) % 6 == 5 or (x + (r % 2) * 5 + (r % 2 == 0) * 0) % 10 == 9 if x < 120 else (y - 16) % 6 == 5
                c = TOW["b"][2] if j else (s[1] if (y - 16) % 6 == 0 else s[2]) if y < 40 else s[2]
                if y >= 40:
                    k = (y - 40) // 8
                    j = (y - 40) % 8 == 7 or (x + (k % 2) * 8) % 16 == 15
                    c = TOW["b"][2] if j else s[2]
            cv.set(x0 + x, y, c)
    for x in range(3, 128, 16):                                     # railings
        cv.rect(x0 + x, 1, x0 + x + 1, 7, TOW["b"][1]), cv.set(x0 + x, 0, TOW["b"][0]), cv.set(x0 + x + 1, 0, TOW["b"][0])
    cv.rect(x0, 3, x0 + 127, 3, TOW["b"][1])
    P, x0 = VIL, 512                                                # the border: a stone pillar down the bank
    for y in range(0, 104):
        for x in range(16):
            j = y % 8 == 7 or (x + (y // 8 % 2) * 4) % 8 == 7
            cv.set(x0 + x, y, P["o"] if x in (0, 15) or y == 3 else P["w"][0] if y < 3 else P["e"][2] if j else P["w"][2] if x > 9 else P["w"][1])
    return cv


# ---- far away: two ranges of hills, clouds; key colours, one set a land (LANDS_FAR) ------------------------------------------------------------
FAR = dict(cloud1=(250, 250, 250), cloud2=(210, 210, 210), hill1=(160, 160, 250), hill1d=(140, 140, 230), hill2=(90, 170, 90),
           hill2d=(70, 150, 70), tree=(50, 120, 50))
#              cloud1           cloud2           hill1            hill1d           hill2            hill2d           tree
LANDS_FAR = [((255, 252, 244), (236, 238, 244), (170, 206, 214), (156, 194, 206), (150, 200, 150), (134, 186, 138), (114, 170, 126)),
             ((238, 246, 228), (212, 230, 216), (140, 190, 178), (126, 176, 168), (104, 160, 132), (90, 146, 122), (74, 128, 110)),
             ((255, 214, 182), (246, 176, 158), (214, 142, 150), (198, 126, 144), (166, 104, 140), (148, 92, 132), (126, 78, 122)),
             ((92, 88, 146), (76, 74, 130), (58, 60, 114), (52, 54, 106), (46, 44, 94), (42, 38, 86), (36, 32, 76))]
#              the phone's top, the 4:3 top, the horizon
LANDS_SKY = [((70, 150, 218), (110, 186, 236), (238, 244, 224)), ((64, 156, 190), (114, 196, 208), (228, 240, 188)),
             ((86, 84, 160), (166, 116, 172), (255, 206, 140)), ((14, 14, 44), (28, 28, 74), (92, 74, 136))]


def far():
    W, H = FAR_SHEET[1], FAR_SHEET[2]
    cv = Canvas(W, H)
    F = FAR

    def put(x, y, c):
        cv.set(x % W, y % H, c)

    # two clouds, at whole tiles: their tiles are shared (docs/spec.md: 64 KiB of tiles and maps)
    for cx, cy, n in ((56, 58, 4), (184, 34, 5), (304, 66, 4), (416, 42, 5), (40, -30, 5), (152, -86, 4), (248, -46, 5), (368, -94, 4),
                      (472, -38, 4), (88, -142, 5), (320, -158, 4)):
        for i in range(n):
            r = 7 + 5 * min(i, n - 1 - i) + (i * 5 + n) % 4
            for y in range(-r, 1):
                for x in range(-r - 2, r + 3):
                    if (x / (r + 1.5)) ** 2 + (y / float(r)) ** 2 <= 1:
                        put(cx + i * 11 - n * 5 + x, cy + y, F["cloud1"])
        for x in range(cx - n * 5 - 8, cx + n * 6 + 2):
            put(x, cy + 1, F["cloud2"]), put(x, cy + 2, F["cloud2"])
    tau = 2 * math.pi / W
    for x in range(W // 2):                                         # (the right half is the left one mirrored: half the tiles)
        h1 = 134 + 13 * math.cos(x * tau * 3) - 7 * math.cos(x * tau * 5)
        h2 = 164 + 5 * math.cos(x * tau * 8) - 9 * math.cos(x * tau * 5)
        for y in range(int(h1), 216):
            put(x, y, F["hill1"] if y < h1 + 14 else F["hill1d"])
        for y in range(int(h2), 216):
            put(x, y, F["hill2"] if y < h2 + 12 else F["hill2d"])
    rng = random.Random(3)
    for k in range(22):                                             # small round trees on the near range
        x = 6 + k * (W // 2 - 12) // 22 + rng.randint(-3, 3)
        h2 = 164 + 5 * math.cos(x * tau * 8) - 9 * math.cos(x * tau * 5)
        r = rng.choice((3, 4, 5))
        cy = int(h2 + rng.choice((0, 0, 10, 20)))
        for y in range(-r - 1, r + 2):
            for xx in range(-r, r + 1):
                if xx * xx + y * y <= r * r + 1:
                    put(x + xx, cy + y - 2, F["tree"])
        put(x, cy + r - 1, F["tree"]), put(x, cy + r, F["tree"])
    for y in range(120, 220):
        for x in range(W // 2):
            cv.set(W - 1 - x, y, cv.get(x, y))
    return cv


def props_sheet():
    cv = Canvas(PROPS_SHEET[1], PROPS_SHEET[2])
    for name, x, w, h in prop_places():
        cv.paste(prop_picture(name), x, PROPS_SHEET[2] - h * 8)
    return cv


def prop_places():
    out, x = [], 0
    for name, w, h, _land in PROPS:
        out.append((name, x, w, h))
        x += w * 8
    assert x <= PROPS_SHEET[1]
    return out


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            im.paste(sprite_frame(name, i).image(), (x + i * w, y))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), PROPS_SHEET[0]: props_sheet().image(), GROUND[0]: grounds().image(), FAR_SHEET[0]: far().image()}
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
