#!/usr/bin/env python3
"""Moonlit Squeak: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and tile is drawn here with
games/common/tools/house_style.py. The layouts (SPRITES, BITS) are shared with build_assets.py. The cave's rock is not here:
src/draw.c draws it from the very heights the rules use.

Writes, in the art folder (default games/moonlitsqueak/art):
  sprites.png          the bat, the owls, the moths, what hangs and stands in the cave, the moon, the signs
  tiles/outside.png    the night over the cave: hills and trees, 128x48
  tiles/bits.png       8x8 tiles: grass, dust in the air, the moon's beam, rock
  tiles/deep.png       the ground under the cave (a phone held upright), 64x64

    python3 games/moonlitsqueak/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moonlitsqueak/LICENSE.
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
SHEET_W, SHEET_H = 256, 160
# name, x, y, w, h, frames, palette group (hero: OBJ 0; owl: OBJ 1, in the dark OBJ 5; props: OBJ 2, fading OBJ 4)
SPRITES = [
    ("b_fly", 0, 0, 32, 24, 4, "hero"),         # the wings up, half, down, half
    ("b_squeak", 128, 0, 32, 24, 2, "hero"),
    ("b_munch", 192, 0, 32, 24, 2, "hero"),
    ("b_hurt", 0, 24, 32, 24, 1, "hero"),
    ("b_hang", 32, 24, 16, 24, 2, "hero"),      # asleep on the roof, wrapped in its wings; one eye open
    ("b_cheer", 64, 24, 32, 24, 2, "hero"),
    ("o_sleep", 0, 48, 24, 24, 2, "owl"),
    ("o_wake", 48, 48, 24, 24, 1, "owl"),
    ("o_fly", 72, 48, 32, 24, 2, "owl"),        # to the left, its eyes on you
    ("z", 136, 48, 8, 8, 2, "owl"),
    ("bang", 152, 48, 8, 16, 1, "owl"),
    ("eyes", 160, 48, 8, 8, 1, "owl"),          # a dot of the line an owl is about to fly
    ("moth", 0, 72, 16, 16, 2, "props"),
    ("gold", 32, 72, 16, 16, 2, "props"),
    ("crystal", 64, 72, 16, 16, 2, "props"),
    ("stone", 96, 72, 16, 16, 1, "props"),
    ("bit", 112, 72, 8, 8, 2, "props"),
    ("fig", 128, 72, 16, 16, 1, "props"),
    ("tip", 144, 72, 16, 16, 2, "props"),       # the point of a stalactite; the one it flew into
    ("hand", 176, 72, 16, 16, 2, "props"),
    ("arrow", 208, 72, 16, 16, 1, "props"),
    ("puff", 224, 72, 8, 8, 3, "props"),
    ("moon", 0, 88, 32, 32, 4, "props"),        # thin, half, nearly full, full
    ("num", 0, 120, 8, 8, 11, "props"),         # + 0 1 2 ... 9
]

# ---- colours --------------------------------------------------------------------------------------------------------
OUT = (30, 14, 52)
FUR = [(255, 226, 164), (255, 172, 96), (232, 112, 78), (158, 62, 78)]
WING = [(255, 178, 208), (228, 108, 170), (156, 60, 140)]
FACE, WHITE, INK, MOUTH = (255, 244, 222), (255, 255, 255), (24, 10, 34), (196, 40, 84)
SCARF = [(120, 246, 230), (40, 176, 206)]
OWL = [(232, 220, 240), (176, 158, 204), (124, 104, 160), (78, 60, 112)]
OOUT, BELLY, BEAK = (32, 20, 56), (246, 232, 214), (250, 160, 60)
EYE = [(255, 240, 120), (250, 190, 50)]
# the props' fifteen
P = dict(o=(28, 18, 52), w=(255, 255, 250), y=(255, 240, 150), g=(252, 200, 60), b=(196, 118, 44), r=(244, 84, 104),
         d=(160, 36, 88), c=(150, 252, 236), n=(48, 180, 206), e=(30, 98, 150), s=(206, 210, 232), k=(130, 132, 172),
         v=(58, 58, 118), m=(255, 214, 230), p=(214, 130, 206))
# the scene's (BG 7): 1 far hills, 2 near hills, 3 a star, 4 the grass, 5 the earth's crust, 6 dust, 7, 8 the beam, 9..11 the deep
SCENE = [(34, 46, 104), (22, 28, 70), (232, 236, 255), (18, 60, 72), (26, 18, 52), (70, 68, 126), (50, 54, 116), (76, 84, 156),
         (36, 34, 82), (50, 48, 104), (70, 66, 130)]


# ---- the bat ------------------------------------------------------------------------------------------------------------
def wing(cv, x, y, s, up):
    """a wing from the shoulder: three fingers and the skin between them; up: 1 high, 0 flat, -1 low"""
    tips = {1: ((14, -10), (11, -3), (6, 1)), 0: ((15, -3), (12, 4), (6, 5)), -1: ((12, 8), (8, 10), (4, 7))}[up]
    pts = [(x, y)] + [(x + s * a, y + b) for a, b in tips]
    for i in range(1, 3):                                   # the skin
        a, b = pts[i], pts[i + 1]
        for k in range(25):
            t = k / 24.0
            sag = math.sin(t * math.pi) * 2.0
            ex, ey = a[0] + (b[0] - a[0]) * t - s * sag, a[1] + (b[1] - a[1]) * t - sag * 0.6
            for j in range(25):
                q = j / 24.0
                cv.set(int(x + (ex - x) * q), int(y + (ey - y) * q), WING[1] if i == 1 else WING[2])
    for a, b in tips:
        hs.capsule(cv, x, y, x + s * a, y + b, 0.7, WING + [WING[2]], flat=WING[0] if (a, b) == tips[0] else WING[1])


def head(cv, x, y, eyes="open", mouth=None):
    """a round face with big ears, turned a little to the right"""
    for s in (-1, 1):
        hs.capsule(cv, x + s * 3.2, y - 3, x + s * 4.6, y - 8.0, 1.7, FUR, flat=FUR[2])
        hs.capsule(cv, x + s * 3.4, y - 4, x + s * 4.4, y - 6.8, 0.8, FUR, flat=WING[0])
    hs.ellipse(cv, x, y, 5.6, 5.0, FUR)
    hs.ellipse(cv, x + 1.2, y + 1.4, 3.9, 3.0, FUR, flat=FACE)
    ix, iy = int(x), int(y)
    for ex in (ix - 2, ix + 2):
        if eyes == "open":
            cv.rect(ex, iy - 2, ex + 1, iy + 1, INK), cv.set(ex, iy - 2, WHITE)
        elif eyes == "x":
            for dx, dy in ((0, -1), (1, 0), (0, 1), (1, -1), (0, 0)):
                cv.set(ex + dx, iy + dy, INK)
        else:
            cv.rect(ex, iy, ex + 1, iy, INK), cv.set(ex - 1, iy + 1 if eyes == "shut" else iy - 1, INK)
    cv.set(ix + 1, iy + 1, MOUTH)
    if mouth == "open":
        hs.ellipse(cv, x + 1.6, y + 3.0, 1.9, 1.7, FUR, flat=MOUTH), cv.set(ix, iy + 2, WHITE), cv.set(ix + 2, iy + 2, WHITE)
    elif mouth == "full":
        hs.ellipse(cv, x + 4.2, y + 2.2, 2.4, 2.0, FUR, flat=FACE), cv.set(ix + 1, iy + 3, INK), cv.set(ix + 2, iy + 3, INK)
    else:
        cv.set(ix, iy + 3, INK), cv.set(ix + 1, iy + 3, INK), cv.set(ix + 2, iy + 2, INK)


def bat(up, eyes="open", mouth=None, dy=0):
    cv = Canvas(32, 24)
    cy = 13 + dy
    flap = {1: 0, 0: 1, -1: -1}[up]
    wing(cv, 13, cy, -1, up), wing(cv, 19, cy, 1, up)
    hs.capsule(cv, 13, cy + 2.6, 5, cy + 3 + flap, 1.3, FUR, flat=SCARF[1])                 # the scarf flies behind it
    hs.capsule(cv, 13, cy + 2.0, 5.6, cy + 2.4 + flap, 0.7, FUR, flat=SCARF[0])
    hs.ellipse(cv, 15.6, cy + 3.0, 4.2, 4.4, FUR)
    for fx in (14, 17):
        cv.set(fx, int(cy + 7.4), FUR[3]), cv.set(fx, int(cy + 8), FUR[3])
    head(cv, 17, cy - 1.6, eyes, mouth)
    cv.rect(12, int(cy + 3), 20, int(cy + 3), SCARF[0]), cv.rect(13, int(cy + 4), 19, int(cy + 4), SCARF[1])
    cv.outline(OUT)
    return cv


def b_hang(f):
    """head down, wrapped in its wings"""
    cv = Canvas(16, 24)
    cv.rect(6, 1, 6, 3, FUR[3]), cv.rect(9, 1, 9, 3, FUR[3])
    hs.ellipse(cv, 8, 7.6, 4.6, 5.0, WING + [WING[2]])
    cv.rect(8, 4, 8, 11, WING[2])
    up = Canvas(16, 24)
    head(up, 7, 8.6, "open" if f else "shut")
    lo = hs.flip_v(up)
    for y in range(24):
        for x in range(16):
            if lo.p[y][x] is not None:
                cv.set(x + 1, y - 1, lo.p[y][x])
    cv.rect(5, 10, 11, 10, SCARF[0]), cv.rect(5, 9, 11, 9, SCARF[1])
    cv.outline(OUT)
    return cv


# ---- the owls ---------------------------------------------------------------------------------------------------------
def o_face(cv, x, y, wide):
    for s in (-1, 1):
        ex = x + s * 3.6
        hs.ellipse(cv, ex, y, 3.6, 3.6, OWL, flat=OWL[0])
        if wide:
            hs.ellipse(cv, ex, y, 2.9, 2.9, OWL, flat=EYE[0]), cv.rect(int(ex - 0.6), int(y - 1), int(ex + 0.4), int(y), OOUT)
        else:
            cv.rect(int(ex - 2), int(y + 1), int(ex + 1), int(y + 1), OOUT), cv.set(int(ex - 3), int(y), OOUT), cv.set(int(ex + 2), int(y), OOUT)
        hs.capsule(cv, x + s * 5.0, y - 4.0, x + s * 7.0, y - 7.0, 1.0, OWL, flat=OWL[2])
    cv.rect(int(x - 1), int(y + 1), int(x), int(y + 3), BEAK)


def owl(f, wide=False):
    cv = Canvas(24, 24)
    hs.ellipse(cv, 12, 14.4 - f * 0.4, 8.2, 7.6 + f * 0.4, OWL)
    hs.ellipse(cv, 12, 17, 5.2, 4.8, OWL, flat=BELLY)
    for x, y in ((9, 16), (12, 15), (14, 17), (11, 18), (8, 19), (13, 20)):
        cv.rect(x, y, x + 1, y, OWL[2])
    for s in (-1, 1):
        hs.capsule(cv, 12 + s * 7.0, 12, 12 + s * 6.6, 18, 1.8, OWL, flat=OWL[2])
    o_face(cv, 12, 9 - f, wide)
    cv.rect(8, 22, 9, 22, BEAK), cv.rect(14, 22, 15, 22, BEAK)
    cv.outline(OOUT)
    return cv


def o_fly(f):
    cv = Canvas(32, 24)
    for s in (-1, 1):
        for i in range(4):
            ty = 3 + i * 2.4 if f == 0 else 20 - i * 1.6
            hs.capsule(cv, 16 + s * 4, 12, 16 + s * (14 - i * 2.2), ty, 1.6, OWL, flat=OWL[1 if i < 2 else 2])
    hs.ellipse(cv, 16, 14, 6.4, 6.2, OWL)
    hs.ellipse(cv, 16, 16.6, 4.0, 3.2, OWL, flat=BELLY)
    o_face(cv, 16, 10, True)
    for x in (12, 18):
        cv.rect(x, 20, x + 1, 22, BEAK)
    cv.outline(OOUT)
    return cv


# ---- the props ----------------------------------------------------------------------------------------------------------
def moth(f, gold):
    cv = Canvas(16, 16)
    a, b, c = (P["y"], P["g"], P["b"]) if gold else (P["w"], P["m"], P["p"])
    for s in (-1, 1):
        x = 8 + s * (4.0 if f == 0 else 2.6)
        hs.ellipse(cv, x, 6.6, 3.6 if f == 0 else 2.4, 4.0, FUR, flat=a)
        hs.ellipse(cv, 8 + s * (3.0 if f == 0 else 2.2), 11, 2.4, 2.4, FUR, flat=b)
        cv.rect(int(x - 0.6), 6, int(x + 0.4), 7, c)
        cv.set(8 + s * 2 - (s > 0), 2, a), cv.set(8 + s * 3 - (s > 0), 1, a)
    cv.rect(7, 4, 8, 12, c)
    cv.outline(P["o"])
    return cv


def crystal(f):
    cv = Canvas(16, 16)
    r = (P["w"], P["c"], P["n"]) if f else (P["c"], P["n"], P["e"])
    for cx, top, w in ((4, 7, 2), (12, 6, 2), (8, 1, 3)):
        for y in range(top, 16):
            q = min(w, (y - top) // 2 + 1)
            for x in range(cx - q, cx + q):
                cv.set(x, y, r[0] if x < cx - q // 2 else r[1] if x < cx + q // 2 + 1 else r[2])
    cv.outline(P["o"])
    return cv


def stone():
    cv = Canvas(16, 16)
    for y in range(1, 15):
        q = (6.4 - y * 0.42) if y > 3 else 6.0
        for x in range(16):
            if abs(x + 0.5 - 8) < q:
                cv.set(x, y, P["w"] if x < 8 - q * 0.4 and y > 2 else P["s"] if x < 9 else P["k"])
    for x, y in ((8, 2), (7, 3), (8, 4), (9, 5), (8, 6), (7, 7), (7, 8)):       # the crack: this one is loose
        cv.set(x, y, P["r"])
    cv.outline(P["o"])
    return cv


def bit(f):
    cv = Canvas(8, 8)
    hs.ellipse(cv, 4, 4, 2.6 - f * 0.8, 2.2 - f * 0.6, FUR, flat=P["s"])
    cv.set(4, 5, P["k"]), cv.set(5, 4, P["k"])
    cv.outline(P["o"])
    return cv


def fig():
    cv = Canvas(16, 16)
    hs.ellipse(cv, 8, 9.4, 5.4, 5.0, [P["m"], P["p"], P["d"], P["d"]])
    hs.capsule(cv, 8, 6, 8, 3, 1.6, FUR, flat=P["d"])
    cv.rect(7, 1, 8, 3, P["b"]), cv.rect(9, 1, 11, 2, P["n"]), cv.set(12, 1, P["n"])
    cv.rect(5, 7, 6, 8, P["w"])
    cv.outline(P["o"])
    return cv


def tip(f):
    """the point of a stalactite (the game turns it round for the floor's): warm in all that blue, it is what ends a run"""
    cv = Canvas(16, 16)
    for y in range(3, 16):
        w = (15 - y) * 0.34 + 0.6
        for x in range(16):
            u = x + 0.5 - 8
            if abs(u) > w or (y < 7 and not hs.dither_ok(x, y, (y - 2) * 3)):
                continue
            cv.set(x, y, P["w"] if f else P["m"] if u < -w * 0.35 else P["r"] if u < w * 0.4 else P["d"])
    return cv


def hand(f):
    cv = Canvas(16, 16)
    y = 1 if f == 0 else 2
    cv.rect(6, y, 8, 10, P["w"]), cv.rect(9, 6 + y - 1, 12, 13, P["w"]), cv.rect(4, 8, 6, 12, P["w"]), cv.rect(3, 7, 4, 10, P["w"])
    cv.rect(5, 11, 12, 14, P["s"]), cv.rect(9, 6 + y, 9, 9, P["s"]), cv.rect(11, 7 + y, 11, 10, P["s"])
    cv.outline(P["o"])
    return cv


def arrow():
    cv = Canvas(16, 16)
    for y in range(3, 9):
        cv.rect(8 - (y - 2), y, 7 + (y - 2), y, P["y"] if y < 6 else P["g"])
    cv.rect(6, 9, 9, 13, P["g"])
    cv.outline(P["o"])
    return cv


def puff(f):
    cv = Canvas(8, 8)
    hs.ellipse(cv, 4, 4, 3.2 - f * 0.4, 3.0 - f * 0.4, FUR, flat=P["s"])
    if f:
        for y in range(8):
            for x in range(8):
                if not hs.dither_ok(x, y, 14 - f * 5):
                    cv.p[y][x] = None
    return cv


def moon(f):
    """its light grows from the right; the dark part can be seen: that much more is to be had"""
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            dx, dy = (x + 0.5 - 16) / 13.0, (y + 0.5 - 16) / 13.0
            if dx * dx + dy * dy > 1:
                continue
            edge = math.sqrt(max(0.0, 1 - dy * dy)) * (0.52, 0.0, -0.52, -2)[f]
            lit = dx >= edge
            crater = any((x - a) ** 2 + (y - b) ** 2 <= r * r for a, b, r in ((21, 11, 2.3), (17, 20, 3.0), (24, 20, 1.6), (10, 12, 2.6), (9, 21, 1.6)))
            cv.set(x, y, (P["g"] if crater else P["w"] if f == 3 and dx * dx + dy * dy > 0.72 and dx + dy < -0.5 else P["y"]) if lit else P["v"])
    cv.outline(P["o"])
    return cv


NUM = {"+": ("...", ".#.", "###", ".#.", "..."), "0": ("###", "#.#", "#.#", "#.#", "###"), "1": (".#.", "##.", ".#.", ".#.", "###"),
       "2": ("###", "..#", "###", "#..", "###"), "3": ("###", "..#", ".##", "..#", "###"), "4": ("#.#", "#.#", "###", "..#", "..#"),
       "5": ("###", "#..", "###", "..#", "###"), "6": ("###", "#..", "###", "#.#", "###"), "7": ("###", "..#", ".#.", ".#.", ".#."),
       "8": ("###", "#.#", "###", "#.#", "###"), "9": ("###", "#.#", "###", "..#", "###")}


def num(f):
    """a small gold digit, 2 px wide strokes across"""
    cv = Canvas(8, 8)
    for y, row in enumerate(NUM["+0123456789"[f]]):
        for x, c in enumerate(row):
            if c == "#":
                cv.rect(1 + x * 2, 1 + y, 2 + x * 2, 1 + y, P["w"] if y < 2 else P["y"])
    cv.outline(P["o"], diag=True)
    return cv


def sprite_frame(name, i):
    if name == "b_fly":
        return bat((1, 0, -1, 0)[i], dy=(1, 0, -1, 0)[i])
    if name == "b_squeak":
        return bat((1, -1)[i], "happy" if i else "open", "open", dy=(1, -1)[i])
    if name == "b_munch":
        return bat((1, -1)[i], "happy", "full", dy=(1, -1)[i])
    if name == "b_hurt":
        return bat(0, "x", "open")
    if name == "b_cheer":
        return bat((1, -1)[i], "happy", "open" if i == 0 else None, dy=(1, -1)[i])
    if name == "z":
        cv = Canvas(8, 8)
        n = 4 - i
        cv.rect(1, 1, 1 + n, 1, OWL[0]), cv.rect(1, 1 + n, 1 + n, 1 + n, OWL[0])
        for k in range(n + 1):
            cv.set(1 + n - k, 1 + k, OWL[0])
        cv.outline(OOUT)
        return cv
    if name == "bang":
        cv = Canvas(8, 16)
        cv.rect(2, 1, 5, 9, EYE[0]), cv.rect(2, 7, 5, 9, EYE[1]), cv.rect(2, 12, 5, 14, EYE[1])
        cv.outline(OOUT)
        return cv
    if name == "eyes":
        cv = Canvas(8, 8)
        cv.rect(1, 3, 6, 4, EYE[0])
        return cv
    return {"b_hang": lambda: b_hang(i), "o_sleep": lambda: owl(i), "o_wake": lambda: owl(0, True), "o_fly": lambda: o_fly(i),
            "moth": lambda: moth(i, False), "gold": lambda: moth(i, True), "crystal": lambda: crystal(i), "stone": stone,
            "bit": lambda: bit(i), "fig": fig, "tip": lambda: tip(i), "hand": lambda: hand(i), "arrow": arrow, "puff": lambda: puff(i),
            "moon": lambda: moon(i), "num": lambda: num(i)}[name]()


# ---- the scene ------------------------------------------------------------------------------------------------------------
BITS = ["none", "dust0", "dust1", "dust2", "beaml", "beam", "beamr", "crust"] + ["grass%d" % i for i in range(6)] + ["star0", "star1"]


def outside():
    """hills with trees on them, two rows deep, before the night sky"""
    cv = Canvas(128, 48)
    far, near = SCENE[0], SCENE[1]
    for x in range(128):
        a = 2 * math.pi * x / 128
        y1 = int(24 + 5 * math.sin(a + 0.6) + 2.4 * math.sin(3 * a))
        y2 = int(35 + 3.4 * math.sin(a * 2 + 2.0) + 1.6 * math.sin(5 * a + 1))
        cv.rect(x, y1, x, 47, far), cv.rect(x, y2, x, 47, near)
    for x, r, h in ((14, 5.5, 13), (27, 4.0, 10), (70, 6.4, 15), (82, 4.4, 10), (112, 5.0, 12)):    # round trees
        y = next(k for k in range(48) if cv.get(x, k) == near)
        cv.rect(x - 1, y - h + 4, x, y + 2, near)
        for dx, dy, q in ((0, 0, 1.0), (-0.7, 0.45, 0.7), (0.75, 0.4, 0.66)):
            hs.ellipse(cv, x + dx * r, y - h + 4 + dy * r, r * q, r * q * 0.9, FUR, flat=near)
    for x, h in ((44, 18), (52, 13), (96, 16)):                                                   # firs
        y = next(k for k in range(48) if cv.get(x, k) == near) + 2
        for k in range(h):
            q = (k % 6) / 6.0 * 2.4 + k * 0.22
            cv.rect(int(x - q), y - h + k, int(x + q), y - h + k, near)
    return cv


def bit_tile(name):
    cv = Canvas(8, 8)
    grass, crust, dust, b0, b1, star = SCENE[3], SCENE[4], SCENE[5], SCENE[6], SCENE[7], SCENE[2]
    if name.startswith("dust"):
        for x, y in (((2, 5),), ((6, 1),), ((4, 3), (5, 3)))[int(name[4])]:
            cv.set(x, y, dust)
    elif name.startswith("beam"):
        for y in range(8):
            for x in range(8):
                k = {"beaml": x * 2 + 1, "beam": 16, "beamr": 16 - x * 2}[name]
                if hs.dither_ok(x, y, k):
                    cv.set(x, y, b1 if name == "beam" and (x + 2) // 4 == 1 else b0)
    elif name == "crust":
        cv.rect(0, 0, 7, 7, crust)
    elif name.startswith("grass"):
        k = int(name[5])
        cv.rect(0, 5, 7, 7, grass)
        for x in range(8):
            h = ((x * 5 + k * 3) % 7 + (x * 3 + k) % 4) // 3
            cv.rect(x, 5 - h, x, 5, grass)
        if k == 2:                                                               # a mushroom
            cv.rect(3, 1, 6, 2, grass), cv.rect(4, 2, 5, 5, grass)
        if k == 4:                                                               # a tall blade
            cv.rect(5, 0, 5, 5, grass), cv.set(6, 1, grass)
    elif name == "star0":
        cv.set(3, 4, star)
    elif name == "star1":
        cv.set(5, 2, star), cv.set(4, 2, dust), cv.set(6, 2, dust), cv.set(5, 1, dust), cv.set(5, 3, dust)
    return cv


def bits():
    im = Image.new("RGB", (len(BITS) * 8, 8), hs.MAGENTA)
    for i, n in enumerate(BITS):
        im.paste(bit_tile(n).image(), (i * 8, 0))
    return im


def deep():
    """what sleeps in the ground: pebbles, a shell, bones, roots of a colour hardly lighter than the dark"""
    cv = Canvas(64, 64)
    a, b, c = SCENE[8], SCENE[9], SCENE[10]
    for x, y, r in ((6, 9, 3.2), (52, 5, 2.4), (34, 30, 3.6), (12, 46, 2.6), (56, 40, 3.4), (28, 58, 2.6), (44, 54, 2.0)):
        hs.ellipse(cv, x, y, r * 1.3, r, FUR, flat=a), hs.ellipse(cv, x - 0.6, y - 0.8, r * 0.8, r * 0.45, FUR, flat=b)
    for k in range(60):                                                          # a snail's shell
        q = k / 60.0
        g = q * 4.4 * math.pi
        cv.set(int(24 + math.cos(g) * q * 7), int(14 + math.sin(g) * q * 6), c)
    hs.capsule(cv, 44, 18, 54, 24, 1.0, FUR, flat=b)                               # a bone
    for x, y in ((43, 16), (42, 19), (55, 23), (54, 26)):
        hs.ellipse(cv, x + 0.5, y + 0.5, 1.6, 1.6, FUR, flat=b)
    return cv


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    sheet = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            fr = sprite_frame(name, i)
            assert fr.w == w and fr.h == h, (name, fr.w, fr.h)
            sheet.paste(fr.image(), (x + i * w, y))
    files = {"sprites.png": sheet, "tiles/outside.png": outside().image(), "tiles/bits.png": bits(), "tiles/deep.png": deep().image()}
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
