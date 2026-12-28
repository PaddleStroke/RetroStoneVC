#!/usr/bin/env python3
"""Tortoise Shells: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and tile is drawn here with games/common/tools/house_style.py.
The sheet layout (SPRITES) is shared with build_assets.py.

Writes, in the art folder (default games/tortoiseshells/art):
  sprites.png          the tortoise (5 directions, the others are mirrored), the big one, hats, peas, props
  mascot.png           the title's tortoise, 64x64: out of its shell, and in it
  tiles/field.png      the garden's cells, 16x16: soil, pots, walls and ponds (16 joints each), the hedge
  tiles/lawn.png       the lawn round it, a 128-px pattern
  tiles/title.png      the title's kitchen garden, 256x448, a period of 256 px

    python3 games/tortoiseshells/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tortoiseshells/LICENSE.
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
# name, x, y, w, h, frames, palette group (hero: OBJ 0, players 2-4 = OBJ 1, 4, 5, the big one 6, white 7; props: OBJ 2)
# directions: right, down-right, down, up-right, up (left: mirrored)
SPRITES = [
    ("walk", 0, 0, 24, 24, 10, "hero"),              # 5 directions x 3: standing, a step, the other one
    ("walk_b", 0, 24, 24, 24, 5, "hero"),
    ("spit", 120, 24, 24, 24, 5, "hero"),
    ("puff", 0, 48, 24, 24, 5, "hero"),              # cheeks full: a rival about to spit
    ("shell", 120, 48, 24, 24, 5, "hero"),           # eyes in the dark; turning (3); a blink
    ("flip", 0, 72, 24, 24, 4, "hero"),              # on its back
    ("cheer", 96, 72, 24, 24, 2, "hero"),
    ("hero_icon", 144, 72, 16, 16, 1, "hero"),       # the title's player slots, the score, the results
    ("king", 0, 96, 32, 32, 5, "king"),
    ("king_puff", 0, 128, 32, 32, 5, "king"),
    ("king_shell", 160, 96, 32, 32, 2, "king"),
    ("king_flip", 160, 128, 32, 32, 2, "king"),
    ("hat", 0, 160, 16, 16, 5, "props"),             # colander, nightcap, acorn cap, pan, goggles
    ("crown", 80, 160, 16, 16, 1, "props"),
    ("lettuce", 96, 160, 16, 16, 2, "props"),        # a life: there, gone
    ("berry", 128, 160, 16, 16, 1, "props"),
    ("cloud", 144, 160, 16, 16, 3, "props"),         # a puff of dust
    ("star", 192, 160, 8, 8, 2, "props"),            # dizzy
    ("sweat", 208, 160, 8, 8, 1, "props"),
    ("shard", 216, 160, 8, 8, 2, "props"),
    ("clink", 232, 160, 16, 16, 1, "props"),
    ("pea", 0, 176, 8, 8, 6, "props"),               # a colour for each time it was sent back
    ("trail", 48, 176, 8, 8, 6, "props"),
    ("bang", 96, 176, 8, 16, 1, "props"),
    ("num", 104, 176, 8, 16, 11, "props"),           # + 0 .. 9, gold: the points
    ("pod", 192, 176, 16, 16, 2, "props"),           # a ripe pod in the hedge
    ("sign", 224, 176, 24, 16, 1, "props"),          # the garden's number is on it
    ("ring", 0, 192, 32, 32, 3, "props"),            # a pea sent back
    ("shell_icon", 96, 192, 16, 16, 1, "props"),     # on the finger's button (the kit's: house_touch.h)
    ("dot", 144, 192, 8, 8, 2, "props"),             # a round of the match: to come, played
    ("dpad", 160, 192, 16, 16, 2, "props"),
    ("shadow", 232, 192, 24, 8, 1, "props"),
    ("hand", 200, 192, 16, 16, 2, "props"),
]
MASCOT = ("mascot.png", 64, 64, 2)
FIELD = ("tiles/field.png", 256, 96)
LAWN = ("tiles/lawn.png", 128, 128)
TITLE = ("tiles/title.png", 256, 448)

# ---- the colours ---------------------------------------------------------------------------------------------------------
OUT = (42, 20, 48)                                                              # the tortoise's outline
SHELL = [(255, 186, 96), (240, 116, 48), (198, 66, 42), (126, 34, 48)]          # the player's hue
SKIN = [(226, 236, 140), (170, 204, 92), (112, 154, 76), (66, 102, 68)]
RIM = [(255, 238, 190), (222, 184, 128)]
WHITE = hs.HOUSE["white"][0]
INK = OUT
CHEEK = (246, 150, 120)
P_OUT = (30, 24, 52)
GREEN = [(214, 246, 130), (124, 206, 66), (52, 138, 62)]
GOLD = [(255, 240, 150), (250, 204, 70)]
ORANGE = (244, 134, 44)
RED = [(238, 66, 54), (158, 32, 58)]
GREY = [(206, 214, 226), (132, 144, 170)]
WOOD = [(206, 150, 94), (128, 80, 58)]


# ---- the tortoise -----------------------------------------------------------------------------------------------------------
FACE = [SKIN[0], SKIN[0], SKIN[1], SKIN[2]]                                       # (a head in the light: its eyes must read)
DIRS = [(1, 0), (0.72, 0.72), (0, 1), (0.72, -0.72), (0, -1)]
HEAD_AT = [(8.6, -1.2), (6.2, 3.4), (0, 6.2), (6.2, -5.4), (0, -7.6)]           # from the shell's middle
BODY_AT = [(10, 13), (10.5, 12), (12, 11.5), (10.5, 14), (12, 14.5)]


def dome(cv, cx, cy, rx, ry, turn=0.0):
    """The shell from above, a little from the front: the plates round a middle one, a pale rim below."""
    for y in range(cv.h):
        for x in range(cv.w):
            dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            r = math.hypot(dx, dy)
            if r > 1:
                continue
            nd = dx * hs.LIGHT_DIR[0] + dy * hs.LIGHT_DIR[1] + 0.12
            c = 0 if nd > 0.66 else 1 if nd > 0.08 else 2 if nd > -0.62 else 3
            a = math.atan2(dy + 0.08, dx) + turn
            k = (a / (2 * math.pi) * 6) % 1.0
            mid = max(abs(dx * math.cos(turn) - (dy + 0.1) * math.sin(turn)) * 1.1,
                      abs((dy + 0.1) * math.cos(turn) + dx * math.sin(turn)) * 1.25)
            w = 0.62 / (rx * max(r, 0.3))
            if abs(mid - 0.52) < 0.45 / rx * 1.15:
                c = min(3, c + 1) if c < 2 else 3
            elif mid > 0.52 and (k < w or k > 1 - w) and r < 0.9:
                c = min(3, c + 1) if c < 2 else 3
            elif mid < 0.45 and nd > 0.0:
                c = max(0, c - 1) if dx < 0.1 else c
            cv.set(x, y, SHELL[c])
            if dy > 0.42 and r > 1 - 1.5 / ry:
                cv.set(x, y, RIM[0] if dx < 0.2 else RIM[1])


def eyes(cv, x, y, d, mood, s=1.0):
    """The two eyes (one from the side), for a head whose middle is at x, y."""
    x, y = int(round(x)), int(round(y))
    if d == 4:
        return
    spots = {0: [(0, -3)], 1: [(-2, -2), (2, -2)], 2: [(-4, -2), (1, -2)], 3: [(1, -3)]}[d]
    h = 3 if s <= 1 else 4
    for ex, ey in spots:
        X, Y = x + int(ex * s), y + int(ey * s)
        cv.rect(X, Y, X + 2, Y + h - 1, WHITE)
        px = X + (2 if d in (0, 1, 3) and ex >= 0 else 1 if d != 2 else 2 if ex < 0 else 0)
        cv.rect(px, Y + (1 if d != 3 else 0), px, Y + h - (1 if d != 3 else 2), INK)


def head(cv, x, y, d, mood="calm", s=1.0):
    r = 4.0 * s
    hs.ellipse(cv, x, y, r + 0.2, r - 0.2, FACE)
    if mood == "puff":                                                          # cheeks full of pea
        if d in (0, 1, 3):
            hs.ellipse(cv, x + 1.6 * s, y + 1.4 * s, 3.4 * s, 2.8 * s, FACE)
        else:
            for k in (-1, 1):
                hs.ellipse(cv, x + k * 2.8 * s, y + (1.2 if d == 2 else -0.4) * s, 2.8 * s, 2.6 * s, FACE)
        if d != 4:
            cv.rect(int(x + (1 if d != 2 else -4) * s), int(y + 1.6 * s), int(x + (2 if d != 2 else -3) * s), int(y + 1.6 * s), CHEEK)
            if d == 2:
                cv.rect(int(x + 2 * s), int(y + 1.6 * s), int(x + 3 * s), int(y + 1.6 * s), CHEEK)
    eyes(cv, x, y, d, mood, s)
    X, Y = int(round(x)), int(round(y))
    if mood == "spit" and d != 4:
        mx, my = {0: (3, 1), 1: (2, 2), 2: (0, 2), 3: (3, -1)}[d]
        cv.rect(X + mx - 1, Y + my - 1, X + mx, Y + my + 1, RED_MOUTH)
    elif mood == "calm" and d == 2:
        cv.rect(X - 1, Y + int(2 * s), X, Y + int(2 * s), SKIN[3])
    elif mood == "calm" and d in (0, 1):
        cv.set(X + int(2 * s), Y + int(1.6 * s), SKIN[3]), cv.set(X + int(1 * s), Y + int(1.6 * s), SKIN[3])
    elif mood == "glad" and d == 2:
        cv.rect(X - 1, Y + 1, X, Y + 2, RED_MOUTH)


RED_MOUTH = SHELL[3]


def tortoise(size, d, step=0, mood="calm", s=1.0):
    """step: 0 standing, 1 and 2 the two steps"""
    cv = Canvas(size, size)
    k = size / 24.0
    bx, by = BODY_AT[d][0] * k, BODY_AT[d][1] * k
    ux, uy = DIRS[d]
    vx, vy = -uy, ux
    for f, (a, b) in enumerate(((5.4, 5.2), (5.4, -5.2), (-5.0, 5.0), (-5.0, -5.0))):           # the feet
        sw = 0 if not step else (1.7 if (f in (0, 3)) == (step == 1) else -1.4)
        fx, fy = bx + (ux * (a + sw) + vx * b) * s * k * 0.98, by + 1.6 * s + (uy * (a + sw) + vy * b) * s * k * 0.86
        hs.ellipse(cv, fx, fy, 2.6 * s * k, 2.3 * s * k, SKIN)
    hs.capsule(cv, bx - ux * 7 * s, by - uy * 6 * s + 1, bx - ux * 9.4 * s, by - uy * 8 * s + 1, 1.0 * s, SKIN, flat=SKIN[2])
    out = 1.2 if mood == "spit" else -2.2 if mood == "puff" else 0
    hx, hy = bx + (HEAD_AT[d][0] + ux * out) * k * s, by + (HEAD_AT[d][1] + uy * out) * k * s
    if d in (3, 4):
        head(cv, hx, hy, d, mood, s * k)
    b = Canvas(size, size)
    dome(b, bx, by - 0.5, 7.4 * k * s, 6.6 * k * s)
    b.outline(OUT)
    cv.paste(b, 0, 0)
    if d not in (3, 4):
        h = Canvas(size, size)
        head(h, hx, hy, d, mood, s * k)
        h.outline(OUT)
        for y in range(size):                                                   # (its outline only over the shell)
            for x in range(size):
                c = h.get(x, y)
                if c is not None and (c != OUT or cv.get(x, y) is not None):
                    cv.set(x, y, c)
    cv.outline(OUT)
    return cv


def shell(size, f):
    """In: two eyes in the dark; f 1..3: it turns; 4: a blink"""
    cv = Canvas(size, size)
    k = size / 24.0
    c = 12 * k
    dome(cv, c, 12.4 * k, 9.0 * k, 7.8 * k, 0 if f in (0, 4) else f * math.pi / 12 * 1.0)
    w = 5 if size == 24 else 7
    y0 = int(15 * k)
    if f in (0, 4):
        for y in range(5 if size == 24 else 6):                                 # the dark door, a pale edge round it
            half = w if y > 0 else w - 1
            cv.rect(int(c) - half, y0 + y, int(c) + half - 1, y0 + y, RIM[0] if y == 0 else INK)
            if y:
                cv.set(int(c) - half, y0 + y, RIM[0]), cv.set(int(c) + half - 1, y0 + y, RIM[1])
        for ex in (-3, 1):
            if f == 0:
                cv.rect(int(c) + ex, y0 + 1, int(c) + ex + 1, y0 + 3, WHITE)
                cv.set(int(c) + ex + (1 if ex < 0 else 0), y0 + 2, INK)
            else:
                cv.rect(int(c) + ex, y0 + 2, int(c) + ex + 1, y0 + 2, SKIN[1])
    else:
        a = f * math.pi / 2                                                     # the door goes round
        dx, dy = math.cos(a) * 8.2 * k, math.sin(a) * 6.4 * k
        hs.ellipse(cv, c - dx, 12.4 * k + dy * 0.9, 2.6 * k, 2.0 * k, SKIN, flat=INK)
    cv.outline(OUT)
    return cv


def flipped(size, f):
    """On its back: the pale belly, four feet in the air, a silly face."""
    cv = Canvas(size, size)
    k = size / 24.0
    c = 12 * k
    kick = [(0, -1), (1, 0), (0, 1), (-1, 0)][f % 4]
    for j, (x, y) in enumerate(((-6.6, -4.4), (6.6, -4.4), (-6.4, 4.0), (6.4, 4.0))):
        sg = 1 if j in (0, 3) else -1
        hs.ellipse(cv, c + x * k + kick[0] * sg * k, 13 * k + y * k + kick[1] * sg * k, 2.6 * k, 2.6 * k, SKIN)
    hx = c + (0.8 if f % 2 else -0.8) * k
    hs.ellipse(cv, hx, 5.6 * k, 4.0 * k, 3.8 * k, FACE)
    X, Y = int(hx), int(5 * k)
    for ex in (-3, 1):                                                          # X eyes
        for a in range(3):
            cv.set(X + ex + a, Y - 1 + a, INK), cv.set(X + ex + 2 - a, Y - 1 + a, INK)
    b = Canvas(size, size)
    for y in range(size):
        for x in range(size):
            dx, dy = (x + 0.5 - c) / (7.6 * k), (y + 0.5 - 13.6 * k) / (6.8 * k)
            r = math.hypot(dx, dy)
            if r <= 1:
                nd = -dx * 0.6 - dy * 0.8
                col = SHELL[1 if nd > 0.3 else 2] if r > 0.8 else RIM[0] if nd > -0.3 else RIM[1]
                if r <= 0.8 and (abs(dx) < 0.07 or abs(dy + 0.05) < 0.08):
                    col = RIM[1] if nd > -0.3 else SHELL[2]
                b.set(x, y, col)
    b.outline(OUT)
    cv.paste(b, 0, 0)
    cv.outline(OUT)
    return cv


def cheer(f):
    """It stands up on its hind legs."""
    cv = Canvas(24, 24)
    dy = -f * 1
    for x in (8, 16):
        hs.ellipse(cv, x, 21 + 0, 2.8, 1.8, SKIN)
    b = Canvas(24, 24)
    dome(b, 12, 14.5 + dy, 7.6, 6.6)
    for y in range(9, 21):                                                      # the belly
        for x in range(24):
            r = math.hypot((x + 0.5 - 12) / 5.0, (y + 0.5 - 15.2 - dy) / 5.2)
            if r <= 1:
                b.set(x, y, RIM[0] if x < 14 else RIM[1])
                if (y + dy) % 4 == 0 and r < 0.9:
                    b.set(x, y, RIM[1])
    b.outline(OUT)
    cv.paste(b, 0, 0)
    for sx in (-1, 1):
        hs.capsule(cv, 12 + sx * 6.5, 12.5 + dy, 12 + sx * 9.4, 8.5 + dy - f, 1.7, SKIN)
    h = Canvas(24, 24)
    hs.ellipse(h, 12, 6.5 + dy, 4.6, 4.2, FACE)
    Y = 5 + int(dy)
    for ex in (-3, 2):                                                          # ^ ^
        h.set(12 + ex - 1, Y + 1, INK), h.set(12 + ex, Y, INK), h.set(12 + ex + 1, Y + 1, INK)
    h.rect(11, Y + 3, 12, Y + 4, RED_MOUTH)
    h.outline(OUT)
    cv.paste(h, 0, 0)
    cv.outline(OUT)
    return cv


def hero_icon():
    cv = Canvas(16, 16)
    dome(cv, 8, 9.6, 6.6, 5.4)
    cv.rect(4, 9, 11, 12, INK)
    cv.rect(4, 8, 11, 8, RIM[0]), cv.rect(3, 9, 3, 12, RIM[0]), cv.rect(12, 9, 12, 12, RIM[1])
    for ex in (5, 9):
        cv.rect(ex, 9, ex + 1, 11, WHITE)
    cv.set(6, 10, INK), cv.set(9, 10, INK)
    # its colander, a small one
    cv.rect(5, 2, 10, 4, RIM[1]), cv.rect(5, 2, 7, 3, WHITE), cv.rect(4, 4, 11, 4, RIM[0])
    cv.set(6, 3, INK), cv.set(9, 3, INK)
    cv.outline(OUT)
    return cv


# ---- hats: on the head's middle at 8, 11, drawn over the sprite --------------------------------------------------------------
def hat(f):
    cv = Canvas(16, 16)
    if f == 0:                                                                  # the hero's colander
        for y in range(3, 9):
            for x in range(16):
                r = math.hypot((x + 0.5 - 8) / 4.8, (y + 0.5 - 8.4) / 5.4)
                if r <= 1:
                    cv.set(x, y, WHITE if x < 6 and y < 7 else GREY[0] if x < 10 else GREY[1])
        cv.rect(2, 8, 13, 8, GREY[0]), cv.rect(10, 8, 13, 8, GREY[1])
        for x, y in ((6, 5), (9, 5), (5, 7), (8, 7), (11, 7)):
            cv.set(x, y, P_OUT)
    elif f == 1:                                                                # a nightcap, its tassel hangs down
        for y in range(3, 9):
            w = (y - 2) * 0.85
            for x in range(16):
                if abs(x + 0.5 - 8 - (8 - y) * 0.3) <= w:
                    cv.set(x, y, WHITE if (y // 2) % 2 else (RED[0] if x < 10 else RED[1]))
        cv.rect(3, 8, 12, 9, WHITE), cv.rect(9, 8, 12, 9, GREY[0])
        cv.rect(11, 3, 12, 4, RED[0]), cv.rect(12, 5, 13, 6, GOLD[1])
    elif f == 2:                                                                # an acorn cap
        for y in range(4, 9):
            for x in range(16):
                r = math.hypot((x + 0.5 - 8) / 5.2, (y + 0.5 - 8.6) / 4.6)
                if r <= 1:
                    cv.set(x, y, WOOD[1] if (x + y) % 3 == 0 else WOOD[0])
        cv.rect(7, 2, 8, 4, WOOD[1])
    elif f == 3:                                                                # a shining pan, its handle up
        cv.rect(3, 4, 12, 8, GREY[1]), cv.rect(3, 4, 9, 7, GREY[0]), cv.rect(4, 5, 5, 6, WHITE), cv.set(7, 5, WHITE)
        cv.rect(2, 8, 13, 8, GREY[0]), cv.rect(7, 1, 8, 3, WOOD[1]), cv.set(7, 1, WOOD[0])
    else:                                                                       # racing goggles over a red cap
        for y in range(4, 9):
            for x in range(16):
                r = math.hypot((x + 0.5 - 8) / 5.0, (y + 0.5 - 8.8) / 4.8)
                if r <= 1:
                    cv.set(x, y, RED[0] if x < 9 else RED[1])
        cv.rect(3, 7, 12, 8, P_OUT)
        cv.rect(4, 6, 6, 8, GOLD[0]), cv.rect(9, 6, 11, 8, GOLD[1]), cv.set(4, 6, WHITE), cv.set(9, 6, WHITE)
    cv.outline(P_OUT)
    return cv


def crown():
    """Of carrots."""
    cv = Canvas(16, 16)
    for cx in (3, 7, 11):
        for y in range(4, 10):
            w = 1 if y > 5 else 0
            cv.rect(cx - w + 1, y, cx + w + 1, y, ORANGE)
        cv.set(cx + 1, 7, GOLD[1])
        cv.rect(cx, 2, cx + 2, 3, GREEN[1]), cv.set(cx + 1, 1, GREEN[0])
    cv.rect(2, 9, 13, 10, GOLD[1]), cv.rect(2, 9, 8, 9, GOLD[0])
    cv.outline(P_OUT)
    return cv


# ---- the props ---------------------------------------------------------------------------------------------------------------
def lettuce(gone):
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            dx, dy = x + 0.5 - 8, y + 0.5 - 8.4
            a = math.atan2(dy, dx)
            r = math.hypot(dx, dy)
            edge = 6.0 + 0.8 * math.sin(a * 7)
            if r <= edge:
                if gone:
                    if r > edge - 1.4:
                        cv.set(x, y, GREY[1])
                    continue
                c = GREEN[1] if r > 4.4 else GREEN[0] if r > 1.8 else WHITE
                if 4.4 < r and dx + dy > 3:
                    c = GREEN[2]
                if abs((a * 3.5 / math.pi) % 1.0 - 0.5) < 0.12 and r < 5:
                    c = GREEN[1] if r < 4.4 else GREEN[0]
                cv.set(x, y, c)
    if not gone:
        cv.outline(P_OUT)
    return cv


def berry():
    cv = Canvas(16, 16)
    for y in range(5, 14):
        w = (4.6 if y < 8 else 4.6 - (y - 7) * 0.72)
        for x in range(16):
            if abs(x + 0.5 - 8) <= w:
                cv.set(x, y, RED[0] if x < 10 else RED[1])
    for x, y in ((6, 7), (9, 8), (7, 10), (5, 9), (10, 6), (8, 12)):
        cv.set(x, y, GOLD[0])
    cv.rect(5, 3, 10, 4, GREEN[1]), cv.set(4, 5, GREEN[1]), cv.set(11, 5, GREEN[2]), cv.set(7, 5, GREEN[1]), cv.rect(7, 1, 8, 2, GREEN[2])
    cv.outline(P_OUT)
    return cv


def cloud(f):
    cv = Canvas(16, 16)
    rng = random.Random(4)
    for k in range(7):
        a = k * 2 * math.pi / 7 + 0.4
        d, r = (2.2, 4.0, 5.2)[f], (3.0, 2.6, 1.7)[f] + rng.random() * 0.5
        for y in range(16):
            for x in range(16):
                q = math.hypot(x + 0.5 - 8 - math.cos(a) * d, y + 0.5 - 8 - math.sin(a) * d)
                if q < r and (f < 2 or hs.checker(x, y)):
                    cv.set(x, y, WHITE if y < 9 and q < r - 0.8 else GREY[0])
    return cv


def star(f):
    cv = Canvas(8, 8)
    cv.rect(3, 1, 4, 6, GOLD[1]), cv.rect(1, 3, 6, 4, GOLD[1]), cv.rect(3, 3, 4, 4, GOLD[0])
    if f:
        cv.set(2, 2, GOLD[0]), cv.set(5, 5, GOLD[0]), cv.set(5, 2, GOLD[0]), cv.set(2, 5, GOLD[0])
    cv.outline(P_OUT)
    return cv


def sweat():
    cv = Canvas(8, 8)
    cv.set(3, 1, WHITE), cv.rect(3, 2, 4, 3, WHITE), cv.rect(2, 4, 5, 5, WHITE), cv.rect(3, 6, 4, 6, GREY[0])
    cv.outline(P_OUT)
    return cv


def shard(f):
    cv = Canvas(8, 8)
    if f:
        cv.rect(2, 2, 5, 4, ORANGE), cv.set(2, 5, ORANGE), cv.rect(4, 4, 5, 4, WOOD[1])
    else:
        cv.rect(2, 3, 4, 5, WOOD[1]), cv.rect(3, 2, 5, 3, ORANGE)
    cv.outline(P_OUT)
    return cv


def clink():
    cv = Canvas(16, 16)
    for a in range(8):
        r0, r1 = (2, 7) if a % 2 == 0 else (2, 4.5)
        for i in range(12):
            r = r0 + (r1 - r0) * i / 11.0
            x, y = int(8 + math.cos(a * math.pi / 4) * r), int(8 + math.sin(a * math.pi / 4) * r)
            cv.set(x, y, WHITE if r < 4.5 else GOLD[1])
    cv.rect(7, 7, 8, 8, WHITE)
    return cv


HEAT = [(GREEN[0], GREEN[1], GREEN[2]), (GOLD[0], GOLD[1], ORANGE), (GOLD[0], ORANGE, RED[0]), (GOLD[0], RED[0], RED[1]),
        (WHITE, GOLD[0], RED[0]), (WHITE, WHITE, RED[0])]


def pea(f):
    cv = Canvas(8, 8)
    l, m, d = HEAT[f]
    for y in range(8):
        for x in range(8):
            r = math.hypot(x + 0.5 - 4, y + 0.5 - 4)
            if r < 3.0:
                cv.set(x, y, d if (x - 3.5) + (y - 3.5) > 1.9 else m)
    cv.set(3, 2, WHITE), cv.set(2, 3, l), cv.set(2, 2, l), cv.set(3, 3, l)
    cv.outline(P_OUT)
    return cv


def trail(f):
    cv = Canvas(8, 8)
    l, m, _d = HEAT[f]
    for y in range(8):
        for x in range(8):
            r = math.hypot(x + 0.5 - 4, y + 0.5 - 4)
            if r < (1.9 if f < 2 else 2.5):
                cv.set(x, y, l if r < 1.3 else m)
    return cv


def bang():
    cv = Canvas(8, 16)
    cv.rect(2, 2, 5, 6, GOLD[1]), cv.rect(3, 7, 4, 8, GOLD[1]), cv.rect(2, 2, 2, 5, GOLD[0]), cv.rect(3, 11, 4, 12, GOLD[1])
    cv.outline(P_OUT, diag=True)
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


def pod(f):
    """A ripe pea pod among the leaves."""
    cv = Canvas(16, 16)
    r = 2.1 + f * 0.7
    hs.capsule(cv, 3.6, 10.5, 12.4, 5.5, r + 1.0, GREEN + [GREEN[2]], flat=GREEN[1] if not f else GOLD[1])
    for k in range(3):
        x, y = 4.6 + k * 3.4, 9.9 - k * 1.95
        hs.ellipse(cv, x, y, r - 0.2, r - 0.2, GREEN, flat=GREEN[0] if not f else GOLD[0])
        cv.set(int(x) - 1, int(y) - 1, WHITE)
    cv.rect(12, 2, 13, 4, GREEN[2])
    cv.outline(P_OUT)
    return cv


def sign():
    cv = Canvas(24, 16)
    cv.rect(10, 11, 13, 15, WOOD[1])
    cv.rect(1, 1, 22, 11, WOOD[0]), cv.rect(1, 11, 22, 11, WOOD[1]), cv.rect(1, 1, 22, 1, GOLD[0])
    cv.set(2, 6, WOOD[1]), cv.set(21, 6, WOOD[1])
    cv.outline(P_OUT)
    return cv


def ring(f):
    cv = Canvas(32, 32)
    R, w = (10.5, 13.0, 15.2)[f], (3.0, 2.2, 1.2)[f]
    for y in range(32):
        for x in range(32):
            r = math.hypot(x + 0.5 - 16, y + 0.5 - 16)
            if R - w <= r <= R and (f < 2 or hs.checker(x, y)):
                cv.set(x, y, WHITE if r < R - w * 0.5 else GOLD[1])
    return cv


def dot(f):
    cv = Canvas(8, 8)
    hs.ellipse(cv, 4, 4, 2.6, 2.6, [GOLD[0], GOLD[1], GOLD[1], ORANGE] if f else [GREY[1]] * 4)
    cv.outline(P_OUT)
    return cv


def dpad(f):
    cv = Canvas(16, 16)
    cv.rect(6, 2, 9, 13, WHITE), cv.rect(2, 6, 13, 9, WHITE)
    cv.rect(6, 12, 9, 13, GREY[0]), cv.rect(2, 9, 5, 9, GREY[0]), cv.rect(7, 7, 8, 8, GREY[1])
    cv.rect(10, 6, 13, 9, GOLD[1] if not f else RED[0])
    cv.outline(P_OUT)
    return cv


def shadow():
    cv = Canvas(24, 8)
    hs.ellipse(cv, 12, 4, 9.6, 3.4, [WOOD[1]] * 4, flat=(82, 52, 62))
    return cv


def hand(f):
    """A white glove, its finger up: press here."""
    cv = Canvas(16, 16)
    y = 1 if f else 0
    cv.rect(6, 1 + y, 7, 8 + y, WHITE)
    cv.rect(4, 7 + y, 12, 12 + y, WHITE), cv.rect(8, 5 + y, 11, 7 + y, WHITE)
    cv.rect(2, 7 + y, 4, 9 + y, WHITE)
    for x in (8, 10):
        cv.rect(x, 6 + y, x, 8 + y, GREY[0])
    cv.rect(11, 8 + y, 12, 12 + y, GREY[0]), cv.rect(5, 13 + y, 11, 13 + y, RED[0])
    cv.outline(P_OUT)
    return cv


def shell_icon():
    """The shell on the finger's button."""
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            dx, dy = (x + 0.5 - 8) / 6.4, (y + 0.5 - 8.6) / 6.0
            if dx * dx + dy * dy <= 1 and y < 11:
                nd = -dx * 0.62 - dy * 0.78 + 0.1
                cv.set(x, y, GOLD[1] if nd > 0.6 else ORANGE if nd > 0.0 else RED[0])
    for x, y in ((5, 6), (6, 5), (9, 5), (10, 6), (5, 9), (10, 9), (7, 8), (8, 8)):         # the plates
        cv.set(x, y, RED[1])
    cv.rect(1, 11, 14, 12, GOLD[0]), cv.rect(11, 11, 14, 12, WOOD[0])
    cv.outline(P_OUT)
    return cv


def sprite_frame(name, i):
    if name in ("walk", "walk_b"):
        n = i + (10 if name == "walk_b" else 0)
        return tortoise(24, n // 3, n % 3)
    if name in ("spit", "puff"):
        return tortoise(24, i, 0, name)
    if name == "shell":
        return shell(24, i)
    if name == "flip":
        return flipped(24, i)
    if name in ("king", "king_puff"):
        return tortoise(32, i, 0, "puff" if name == "king_puff" else "calm")
    if name == "king_shell":
        return shell(32, i)
    if name == "king_flip":
        return flipped(32, i)
    f = {"cheer": cheer, "hat": hat, "lettuce": lettuce, "cloud": cloud, "star": star, "shard": shard, "pea": pea, "trail": trail,
         "num": num, "pod": pod, "ring": ring, "dot": dot, "dpad": dpad, "hand": hand}.get(name)
    if f:
        return f(i)
    return {"hero_icon": hero_icon, "crown": crown, "berry": berry, "sweat": sweat, "clink": clink, "bang": bang, "sign": sign,
            "shell_icon": shell_icon, "shadow": shadow}[name]()


# ---- the title's tortoise: from the front, a colander on its head ------------------------------------------------------------
def mascot(f):
    """0: out, proud; 1: in, two eyes in the dark, the colander on the shell"""
    cv = Canvas(64, 64)
    if f == 0:
        for x in (13, 50):                                                      # the feet
            hs.ellipse(cv, x, 54, 8.5, 6.5, SKIN)
            for k in (-4, 0, 4):
                cv.rect(x + k - 1, 58, x + k, 59, RIM[0])
    b = Canvas(64, 64)
    top = 33 if f == 0 else 36
    dome(b, 32, top, 25, 20)
    for y in range(64):                                                         # a wide pale rim, plate by plate
        for x in range(64):
            r = math.hypot((x + 0.5 - 32) / 26.5, (y + 0.5 - top - 3) / 21.5)
            if y > top + 8 and 0.80 < r <= 1:
                a = math.atan2(y - top - 3, x - 32)
                seam = abs((a / math.pi * 9) % 1.0 - 0.5) > 0.44
                b.set(x, y, SHELL[3] if seam else RIM[0] if x < 40 else RIM[1])
            elif y > top + 8 and r <= 0.80:
                b.set(x, y, INK)
    b.outline(OUT)
    cv.paste(b, 0, 0)

    def pan(x0, y0):                                                            # the colander: greys of the tortoise's own colours
        c = Canvas(64, 64)
        for y in range(64):
            for x in range(64):
                r = math.hypot((x + 0.5 - x0) / 12.5, (y + 0.5 - y0) / 11.0)
                if r <= 1 and y < y0:
                    nd = -(x - x0) / 12.5 * 0.7 - (y - y0) / 11.0 * 0.7
                    c.set(x, y, WHITE if nd > 0.62 else RIM[0] if nd > 0.05 else RIM[1])
        for yy, xs in ((-8, (-3, 2)), (-5, (-7, -2, 3, 8)), (-2, (-9, -4, 1, 6))):
            for xx in xs:
                c.rect(x0 + xx, y0 + yy, x0 + xx + 1, y0 + yy, OUT)
        c.rect(x0 - 15, y0, x0 + 14, y0 + 1, RIM[0]), c.rect(x0 + 6, y0, x0 + 14, y0 + 1, RIM[1])
        c.outline(OUT)
        cv.paste(c, 0, 0)

    if f == 0:
        h = Canvas(64, 64)
        hs.ellipse(h, 32, 38, 14.5, 13.0, FACE)
        for sx in (-1, 1):                                                      # the cheeks, one with a pea in it
            hs.ellipse(h, 32 + sx * 9, 43, 6.4 + (0.8 if sx > 0 else 0), 5.4, FACE)
        for ex in (22, 34):
            h.rect(ex, 30, ex + 7, 38, WHITE), h.rect(ex + 1, 29, ex + 6, 39, WHITE)
        for ex in (26, 34):
            h.rect(ex + 1, 32, ex + 3, 37, INK), h.set(ex + 1, 33, WHITE)
        h.rect(21, 27, 29, 28, SKIN[3]), h.rect(34, 26, 42, 27, SKIN[3])        # its brows: ready for anything
        h.rect(20, 28, 22, 28, SKIN[3]), h.rect(41, 27, 43, 28, SKIN[3])
        h.rect(30, 41, 30, 41, SKIN[3]), h.rect(33, 41, 33, 41, SKIN[3])
        h.rect(26, 45, 36, 45, INK), h.rect(36, 44, 38, 44, INK), h.set(25, 44, INK)     # a crooked smile
        h.rect(20, 42, 22, 43, CHEEK), h.rect(42, 42, 44, 43, CHEEK)
        h.outline(OUT)
        cv.paste(h, 0, 0)
        pan(32, 27)
    else:
        for ex in (22, 35):
            cv.rect(ex, 46, ex + 6, 53, WHITE), cv.rect(ex + 1, 45, ex + 5, 54, WHITE)
        for ex in (25, 35):
            cv.rect(ex, 48, ex + 2, 52, INK), cv.set(ex, 49, WHITE)
        pan(32, 20)
    cv.outline(OUT)
    return cv


# ---- the garden's cells: one palette, soil 4, stone 3, hedge 3, water 2, clay 2, a dark line ----------------------------------
SOIL = [(176, 138, 108), (158, 120, 94), (138, 102, 84), (108, 76, 74)]
STONE = [(226, 218, 206), (182, 172, 176), (128, 118, 140)]
LEAF = [(124, 180, 92), (74, 136, 78), (40, 90, 70)]
WATER = [(150, 214, 226), (74, 156, 196)]
CLAY = [(222, 128, 82), (166, 80, 66)]
LINE = (58, 40, 60)


def soil(v, shade=False):
    cv = Canvas(16, 16)
    rng = random.Random(30 + v)
    for y in range(16):                                                         # raked: short crumbly furrows, no line goes on
        for x in range(16):
            q = (y * 2 + (1 if (x + v * 5) % 9 < 4 else 0)) % 16
            c = SOIL[1]
            if q in (14, 15) and (x * 3 + v * 7 + y) % 11 < 6:
                c = SOIL[2]
            if q in (0, 1) and (x * 5 + v * 3 + y) % 13 < 4:
                c = SOIL[0]
            cv.set(x, y, c)
    for _ in range(5):
        x, y = rng.randrange(0, 14), rng.randrange(1, 15)
        cv.set(x, y, SOIL[rng.choice((0, 2, 2))]), cv.set(x + 1, y, SOIL[2])
    if v == 1:                                                                  # a sprout
        cv.rect(7, 9, 7, 12, LEAF[1]), cv.set(6, 9, LEAF[0]), cv.set(5, 8, LEAF[0]), cv.set(8, 8, LEAF[0]), cv.set(9, 7, LEAF[0])
    if v == 2:                                                                  # pebbles
        cv.rect(4, 10, 6, 11, STONE[2]), cv.rect(4, 10, 5, 10, STONE[1]), cv.set(11, 4, STONE[2])
    if shade:
        for y in range(5):
            for x in range(16):
                cv.set(x, y, SOIL[3] if y < 4 else SOIL[2])
    return cv


def wall(m):
    """A dry stone wall; m: the sides where it goes on (1 up, 2 right, 4 down, 8 left)"""
    cv = Canvas(16, 16)
    front = not m & 4
    top = 10 if front else 16
    for y in range(16):
        for x in range(16):
            if y < top:                                                         # the flat stones on top
                j = (y + 1) // 6
                seam = (y + 1) % 6 == 0 or (x + (0 if j % 2 else 5)) % 10 == 0
                cv.set(x, y, STONE[1] if seam else STONE[0])
            else:                                                               # the front, in the shade
                j = (x + (3 if y > 12 else 0)) % 8 == 0 or y == 13
                cv.set(x, y, LINE if j else STONE[2] if y > 10 else STONE[1])
    if front:
        cv.rect(0, 15, 15, 15, LINE)
    if not m & 1:
        cv.rect(0, 0, 15, 0, LINE)
    for bit, x in ((8, 0), (2, 15)):
        if not m & bit:
            cv.rect(x, 0, x, 15, LINE)
            for y, a in ((0, bit), (15, bit)):
                if (y == 0 and not m & 1) or (y == 15 and front):
                    cv.set(x, y, SOIL[1])
    if not m & 8:
        for y in range(1, top):
            cv.set(1, y, STONE[1] if y % 5 == 0 else STONE[0])
    return cv


def pond(m):
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            d = 99
            if not m & 1: d = min(d, y)
            if not m & 4: d = min(d, 15 - y)
            if not m & 8: d = min(d, x)
            if not m & 2: d = min(d, 15 - x)
            for bits, cx, cy in ((9, 6, 6), (3, 9, 6), (12, 6, 9), (6, 9, 9)):  # round corners
                if not m & (bits & 5) and not m & (bits & 10):
                    if (x < 6 if cx == 6 else x > 9) and (y < 6 if cy == 6 else y > 9):
                        d = min(d, 6 - math.hypot(x - cx, y - cy))
            if d < 0:
                c = SOIL[1]
            elif d < 1:
                c = SOIL[3]
            elif d < 2.4:
                c = STONE[1] if (x * 3 + y * 5) % 7 < 5 else STONE[0]
            elif d < 3.4:
                c = LINE if not m & 1 and y < 5 else WATER[0]
            else:
                c = WATER[1]
                if y in (5, 12) and (x + y) % 16 in (3, 4, 5, 6):
                    c = WATER[0]
            cv.set(x, y, c)
    return cv


def pot():
    """A clay pot with a shoot in it; a pea breaks it."""
    cv = soil(0)
    b = Canvas(16, 16)
    for y in range(4, 15):
        w = 5.6 if y < 7 else 4.9 - (y - 7) * 0.18
        for x in range(16):
            if abs(x + 0.5 - 8) <= w:
                b.set(x, y, CLAY[0] if x < 10 else CLAY[1])
    b.rect(3, 6, 12, 6, CLAY[1])
    b.rect(5, 4, 10, 4, SOIL[3])
    b.set(4, 8, SOIL[0]), b.set(4, 9, SOIL[0])
    b.rect(7, 1, 8, 4, LEAF[1]), b.rect(4, 1, 6, 2, LEAF[0]), b.rect(9, 0, 11, 1, LEAF[0]), b.set(9, 2, LEAF[1])
    b.outline(LINE)
    cv.paste(b, 0, 0)
    return cv


def shards():
    cv = soil(0)
    for x, y in ((3, 10), (8, 12), (11, 8), (6, 6)):
        cv.rect(x, y, x + 2, y + 1, CLAY[0]), cv.set(x + 2, y + 1, CLAY[1]), cv.set(x, y + 2, SOIL[3]), cv.set(x + 1, y + 2, SOIL[3])
    return cv


def hedge(v, m):
    """The hedge round it: leaves; m: the sides where it goes on"""
    cv = Canvas(16, 16)
    rng = random.Random(60 + v)
    for y in range(16):
        for x in range(16):
            cv.set(x, y, LEAF[1])
    for _ in range(13):
        x, y = rng.randrange(0, 15), rng.randrange(0, 15)
        cv.set(x, y, LEAF[0]), cv.set((x + 1) % 16, y, LEAF[0]), cv.set(x, (y + 1) % 16, LEAF[0])
        cv.set((x + 2) % 16, (y + 2) % 16, LEAF[2]), cv.set((x + 1) % 16, (y + 2) % 16, LEAF[2])
    if not m & 4:                                                               # towards us: its shaded front
        for x in range(16):
            for y in range(11, 16):
                cv.set(x, y, LINE if y == 15 else LEAF[2] if (x * 5 + y * 3) % 7 else LEAF[1])
    if not m & 1:
        for x in range(16):
            cv.set(x, 0, LINE), cv.set(x, 1, LEAF[0])
    if not m & 8:
        for y in range(16):
            cv.set(0, y, LINE), cv.set(1, y, LEAF[0] if y < 11 or m & 4 else LEAF[1])
    if not m & 2:
        for y in range(16):
            cv.set(15, y, LINE), cv.set(14, y, LEAF[2])
    return cv


def field():
    """row 0: soil x4, soil in a wall's shade x2, pot, shards; hedge x8 (up, right, down, left sides, their joints)
    rows 1-2: walls; rows 3-4: ponds; row 5: the hedge's corners and second leaves"""
    cv = Canvas(FIELD[1], FIELD[2])
    for v in range(4):
        cv.paste(soil(v), v * 16, 0)
    cv.paste(soil(0, True), 64, 0), cv.paste(soil(3, True), 80, 0)
    cv.paste(pot(), 96, 0), cv.paste(shards(), 112, 0)
    for v in range(8):                                                          # top, bottom, left, right: two of each
        cv.paste(hedge(v % 2, (10, 10, 5, 5)[v // 2]), 128 + v * 16, 0)
    for m in range(16):
        cv.paste(wall(m), (m % 16) * 16, 16)
        cv.paste(pond(m), (m % 16) * 16, 32)
    for k, m in enumerate((6, 12, 3, 9)):                                       # top left, top right, bottom left, bottom right
        cv.paste(hedge(2 + k, m), k * 16, 48)
    return cv.image().crop((0, 0, FIELD[1], FIELD[2]))


# ---- the lawn round the garden --------------------------------------------------------------------------------------------------
GRASS = [(112, 168, 92), (92, 150, 84), (78, 134, 78), (56, 106, 70)]


def lawn():
    cv = Canvas(LAWN[1], LAWN[2])
    rng = random.Random(12)
    W = LAWN[1]

    def put(x, y, c):
        cv.set(x % W, y % W, c)

    for y in range(W):
        for x in range(W):
            put(x, y, GRASS[1] if ((x // 32) + (y // 32)) % 2 else GRASS[2])    # mown squares
    for _ in range(90):
        x, y = rng.randrange(W), rng.randrange(W)
        c = GRASS[0] if ((x // 32) + (y // 32)) % 2 else GRASS[1]
        put(x, y, c), put(x + 1, y - 1, c), put(x + 2, y, c)
    for k, (x, y) in enumerate(((22, 52), (86, 44), (48, 76), (110, 92), (14, 104))):
        c = [(248, 240, 220), (244, 206, 96), (236, 160, 170)][k % 3]
        for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1)):
            put(x + dx, y + dy, c)
        put(x, y, (226, 150, 70)), put(x, y + 2, GRASS[3]), put(x + 1, y + 3, GRASS[3])
    return cv


# ---- the title's kitchen garden: hills, a hedge, beds of cabbages (the sky is the raster's gradient) ---------------------------
def title():
    W, H = TITLE[1], TITLE[2]
    cv = Canvas(W, H)
    rng = random.Random(3)

    def put(x, y, c):
        if 0 <= y < H:
            cv.set(x % W, y, c)

    def blob(cx, cy, rx, ry, c):
        for y in range(int(cy - ry), int(cy + ry) + 1):
            for x in range(int(cx - rx), int(cx + rx) + 1):
                if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1:
                    put(x, y, c)

    far, near = (150, 190, 176), (118, 168, 140)
    for x in range(W):
        a = 104 + 9 * math.sin(x * 2 * math.pi / 256 + 0.6) + 4 * math.sin(x * 2 * math.pi / 128)
        b = 118 + 7 * math.sin(x * 2 * math.pi / 256 + 3.4) + 3 * math.sin(x * 2 * math.pi / 64)
        for y in range(int(a), 150):
            put(x, y, far if y < b else near)
    # the hedge
    for x in range(0, W, 16):
        blob(x + 8, 134, 11, 8 + (x // 16) % 3, LEAF[1])
    for x in range(W):
        for y in range(134, 148):
            put(x, y, LEAF[1])
        for y in range(144, 148):
            put(x, y, LEAF[2])
    for _ in range(100):
        x, y = rng.randrange(W), rng.randrange(128, 143)
        if cv.get(x, y) == LEAF[1]:
            put(x, y, LEAF[0]), put(x + 1, y, LEAF[0])
    # the beds
    S = [(142, 104, 84), (122, 86, 74), (100, 68, 66), (78, 52, 60)]
    for y in range(148, H):
        k = (y - 148) % 24
        for x in range(W):
            put(x, y, S[3] if k > 20 else S[2] if k > 17 else S[0] if k < 2 else S[1])
    for x0 in (30, 226):                                                        # peas climb up their poles
        for k in range(44):
            for sx in (-1, 0, 1):
                put(x0 + sx * (k * 14 // 44 + 1), 92 + k, (226, 186, 120) if k % 9 else (142, 104, 84))
        for k in range(30):
            a = k * 2.4
            w = 3 + k * 0.42
            cx, cy = int(x0 + math.sin(a) * w), 98 + k
            put(cx, cy, LEAF[0]), put(cx + 1, cy, LEAF[1]), put(cx, cy + 1, LEAF[1]), put(cx + 1, cy + 1, LEAF[2]), put(cx - 1, cy, LEAF[1])
    for x, y in ((40, 30), (200, 48), (120, 12)):                               # small clouds
        for i in range(4):
            r = 5 + 2 * min(i, 3 - i)
            for yy in range(-r, 1):
                for xx in range(-r - 3, r + 4):
                    if (xx / (r + 3.0)) ** 2 + (yy / float(r)) ** 2 <= 1:
                        put(x + i * 8 + xx, y + yy, (236, 246, 244))
    return cv


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            im.paste(sprite_frame(name, i).image(), (x + i * w, y))
    return im


def mascots():
    im = Image.new("RGB", (MASCOT[1] * MASCOT[3], MASCOT[2]), hs.MAGENTA)
    for f in range(MASCOT[3]):
        im.paste(mascot(f).image(), (f * MASCOT[1], 0))
    return im


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), MASCOT[0]: mascots(), FIELD[0]: field(), LAWN[0]: lawn().image(), TITLE[0]: title().image()}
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
