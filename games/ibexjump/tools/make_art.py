#!/usr/bin/env python3
"""Ibex Ski Jump: the code-drawn art, in the 8BCraft house style (docs/art-direction.md).

Code-drawn art only, no image generation: every sprite and tile is drawn here with games/common/tools/house_style.py.
The sheet layout (SPRITES) is shared with build_assets.py.

Writes, in the art folder (default games/ibexjump/art):
  sprites.png          the ibex (one skeleton, turned by the angle), the six rivals, the props
  tiles/snow.png       the hill's snow, by the distance from its edge (draw.c lines it up with the hill, line by line)
  tiles/far.png        the peaks, a 256-px loop
  tiles/mid-N.png      what stands behind each of the six hills, a 256-px loop

    python3 games/ibexjump/tools/make_art.py [--out DIR] [--preview]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/ibexjump/LICENSE.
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
SHEET_W, SHEET_H = 480, 544
# name, x, y, w, h, frames, group (build_assets.py OBJ_PAL). The heroes and the rivals stay in the cartridge (draw.c loads
# the one picture that shows); a strip of frames goes on in the next row of the sheet
SPRITES = [
    ("ibex_fly", 0, 0, 48, 48, 32, "hero"),          # leaning 0, 8, 16 ... 120 degrees, two flutters of the scarf each
    ("ibex_flip", 96, 144, 48, 48, 8, "hero"),       # the somersault, an eighth of a turn each
    ("ibex_run", 0, 192, 48, 48, 6, "hero"),         # crouched, on a slope of 0, 8 ... 40 degrees
    ("ibex_stand", 288, 192, 48, 48, 6, "hero"),     # up again, on a slope of 0, 8 ... 40 degrees
    ("ibex_belly", 96, 240, 48, 48, 3, "hero"),      # ... on its belly: 0, 16, 32 degrees
    ("ibex_tele", 240, 240, 48, 48, 4, "hero"),      # the landing: arms out; 0, 16, 32 degrees of slope, and in the air
    ("ibex_sit", 0, 288, 48, 48, 2, "hero"),         # on the bar; a blink
    ("ibex_cheer", 96, 288, 48, 48, 2, "hero"),
    ("ibex_sad", 192, 288, 48, 48, 1, "hero"),       # sitting in the snow, a horn full of it
    ("ibex_icon", 240, 288, 16, 16, 1, "icon"),
    ("rival", 0, 336, 24, 32, 12, "rival"),          # marmot, hare, fox, badger, lynx, bear: waiting, arms up
    ("fir", 288, 336, 24, 40, 2, "tree"),            # a fir, one under snow
    ("bush", 336, 336, 16, 24, 1, "tree"),           # a young fir
    ("rock", 352, 336, 16, 16, 2, "tree"),
    ("hut", 384, 336, 40, 40, 1, "tree"),            # the gate: a little house, a bar
    ("lip", 424, 336, 24, 24, 1, "tree"),            # the ramp's end: planks
    ("drift", 448, 352, 32, 8, 2, "tree"),           # the snow's waves on the near side of the mountain
    ("sheep", 448, 336, 16, 16, 2, "props"),         # the public
    ("flagoff", 0, 376, 8, 16, 1, "props"),          # the in-run's three flags: waiting, passed
    ("flagon", 8, 376, 8, 16, 1, "props"),
    ("post", 16, 376, 8, 16, 2, "props"),            # every ten metres; every fifty
    ("banner", 32, 376, 16, 32, 2, "props"),         # the rival's mark, waving
    ("gold", 64, 376, 16, 32, 2, "props"),           # the longest jump ever here
    ("cloud", 96, 376, 32, 24, 3, "props"),          # the wind: a breath, a puff, a gale (it blows to the left)
    ("breath", 192, 376, 16, 8, 2, "props"),
    ("streak", 224, 376, 16, 8, 2, "props"),         # the air that carries
    ("flake", 256, 376, 8, 8, 2, "props"),
    ("smoke", 272, 376, 16, 16, 2, "props"),         # rising air
    ("puff", 304, 376, 16, 16, 3, "props"),          # snow thrown up
    ("shadow", 384, 384, 24, 16, 3, "props"),        # on the snow: a gentle slope, a steep one; near: let go now
    ("num", 0, 408, 8, 16, 12, "props"),             # + 0 .. 9 M, gold
    ("bad", 0, 424, 8, 16, 12, "props"),             # - 0 .. 9 M, red: the metres that are missing
    ("hand", 96, 408, 16, 16, 2, "props"),           # "press here": up, down
    ("cup", 128, 400, 24, 24, 1, "props"),
    ("plus", 152, 408, 16, 16, 1, "props"),          # a friend's place on this phone
    ("confetti", 168, 408, 8, 8, 3, "props"),
    ("star", 192, 408, 8, 8, 1, "props"),
    ("bird", 200, 408, 16, 8, 2, "props"),
    ("moon", 240, 424, 48, 48, 1, "props"),
    ("mark", 304, 424, 16, 16, 1, "props"),          # the metres to beat (the HUD)
    ("wall", 288, 424, 8, 32, 2, "tree"),            # the gorge's side
]
SNOW = ("tiles/snow.png", 1024, 256)
FAR = ("tiles/far.png", 256, 96)
MID_W, MID_H, MIDS = 256, 144, 6
SNOW_EDGE = 688                                      # the column of the snow's edge in its picture
SNOW_RIMS = (1, 2, 3, 5, 9, 15, 24)                  # its bands of 32 lines: how long the outline is; the last one: all snow

# ---- the colours ---------------------------------------------------------------------------------------------------------
OUT = (40, 22, 50)                                                              # the ibex's outline
FUR = [(236, 190, 136), (204, 146, 92), (160, 104, 66), (112, 68, 52)]
HORN = [(238, 214, 160), (196, 158, 104), (136, 100, 76)]
SUIT = [(255, 122, 118), (232, 50, 66), (156, 24, 60)]                          # player 1's red: the others turn it
WHITE = hs.HOUSE["white"][0]
GOG = (88, 214, 226)
SKI = (252, 206, 60)
SKI_D = (196, 124, 36)
P_OUT = (24, 24, 58)                                                            # the props'
GOLD = [(255, 238, 150), (250, 206, 74), (206, 130, 36)]
RED = [(255, 116, 100), (222, 52, 62), (146, 28, 66)]
ICE = [(226, 242, 255), (170, 208, 242), (112, 152, 214)]
GREY = [(214, 218, 232), (150, 156, 184), (92, 96, 134)]
PINKF = (244, 170, 168)


def vec(a):
    """The direction of a lean: 0 up, 90 to the right (degrees)."""
    r = math.radians(a)
    return math.sin(r), -math.cos(r)


class Rig:
    """The ibex as a skeleton: points along its body, everything turned by the angle; feet at (fx, fy)."""

    def __init__(self, fx, fy):
        self.cv = Canvas(48, 48)
        self.fx, self.fy = fx, fy

    def skis(self, pitch, back=13, front=19, second=None):
        """pitch: degrees, + the tips down."""
        for k, p in enumerate(([second] if second is not None else []) + [pitch]):
            dx, dy = math.cos(math.radians(p)), math.sin(math.radians(p))
            ox, oy = (0, 0) if k or second is None else (1, -2)
            n = (back + front) * 2
            for i in range(n + 1):
                t = -back + i / 2.0
                lift = max(0.0, t - front + 4) ** 2 * 0.22
                x, y = self.fx + ox + dx * t + dy * lift, self.fy + oy + dy * t - dx * lift
                last = second is not None and k == 0
                self.cv.set(int(round(x)), int(round(y)), SKI_D if last else SKI)
                if abs(dy) < 0.8:
                    self.cv.set(int(round(x)), int(round(y)) + 1, SKI_D)
                else:
                    self.cv.set(int(round(x)) - 1, int(round(y)), SKI_D)

    def limb(self, a, b, r, ramp):
        hs.capsule(self.cv, a[0], a[1], b[0], b[1], r, [ramp[0], ramp[1], ramp[1], ramp[2]] if len(ramp) == 3 else ramp)

    def head(self, x, y, face, look="on", wind=0):
        """face: the direction the nose points to (degrees as vec: 90 right). The horns sweep back from the crown."""
        cv = self.cv
        fx, fy = vec(face)
        ux, uy = fy, -fx                                            # up from the nose's line
        if uy > 0 and abs(face) <= 90:
            ux, uy = -ux, -uy
        # the horns: two arcs, the far one darker
        for far in (1, 0):
            for i in range(26):
                t = i / 25.0
                a = 0.15 + 2.35 * t
                R = 8.6
                bx = -(1 - math.cos(a)) * R * 0.92 - 0.5 + far * 2.2
                by = math.sin(a) * R * 0.98 + 2.0
                px, py = x + fx * bx + ux * by, y + fy * bx + uy * by
                w = 2.0 - 1.1 * t
                c = HORN[2] if far else (HORN[2] if i % 5 == 4 else HORN[0] if i % 5 < 2 else HORN[1])
                hs.ellipse(cv, px, py, w, w, None, flat=c)
        hs.ellipse(cv, x, y, 4.6, 4.2, FUR)
        mx, my = x + fx * 4.6 - ux * 0.9, y + fy * 4.6 - uy * 0.9
        hs.capsule(cv, x + fx * 1.5 - ux * 0.6, y + fy * 1.5 - uy * 0.6, mx, my, 2.7, [FUR[0], FUR[0], FUR[1], FUR[2]])
        cv.set(int(mx + fx * 2.2 + ux * 0.6), int(my + fy * 2.2 + uy * 0.6), OUT)          # the nose
        # the beard, blown back
        for i in range(5):
            bx, by = x + fx * (3.6 - i * (0.3 + 0.35 * wind)) - ux * (3.0 + i * 0.8), y + fy * (3.6 - i * (0.3 + 0.35 * wind)) - uy * (3.0 + i * 0.8)
            cv.set(int(bx), int(by), FUR[3]), cv.set(int(bx - fx), int(by - fy), FUR[2]) if i < 3 else None
        # an ear
        ex, ey = x - fx * 3.4 + ux * 1.2, y - fy * 3.4 + uy * 1.2
        hs.capsule(cv, ex, ey, ex - fx * 2.6 + ux * 0.4, ey - fy * 2.6 + uy * 0.4, 1.0, None, flat=FUR[2])
        if look in ("on", "blink"):                                 # goggles
            for s in range(-3, 5):
                for v in range(0, 3):
                    gx, gy = x + fx * (s * 0.9 + 0.5) + ux * (0.4 + v * 0.9), y + fy * (s * 0.9 + 0.5) + uy * (0.4 + v * 0.9)
                    if s < 0:
                        c = SUIT[2] if v == 1 else None
                    else:
                        c = GOG if look == "on" else FUR[3]
                    if c:
                        cv.set(int(gx), int(gy), c)
            gx, gy = x + fx * 2.2 + ux * 2.2, y + fy * 2.2 + uy * 2.2
            cv.set(int(gx), int(gy), WHITE)
        else:                                                       # its own eyes (after the jump)
            gx, gy = int(x + fx * 1.6 + ux * 0.8), int(y + fy * 1.6 + uy * 0.8)
            if look == "happy":
                cv.set(gx - 1, gy + 1, OUT), cv.set(gx, gy, OUT), cv.set(gx + 1, gy + 1, OUT)
            elif look == "sad":
                cv.rect(gx - 1, gy, gx + 1, gy, OUT), cv.set(gx - 1, gy + 1, GOG), cv.set(gx - 1, gy + 2, GOG)
            else:
                cv.set(gx - 1, gy - 1, OUT), cv.set(gx + 1, gy - 1, OUT), cv.set(gx, gy, OUT), cv.set(gx - 1, gy + 1, OUT), cv.set(gx + 1, gy + 1, OUT)

    def scarf(self, x, y, away, f, n=9):
        """Two tails that fly in the direction `away`."""
        dx, dy = vec(away)
        for k in range(2):
            for i in range(n - k * 2):
                s = math.sin(i * 0.9 + f * math.pi + k) * 1.3
                px, py = x + dx * i + -dy * (s + k * 2 - 1), y + dy * i + dx * (s + k * 2 - 1)
                self.cv.set(int(px), int(py), SUIT[0] if (i // 2) % 2 else WHITE)
                self.cv.set(int(px), int(py) + 1, SUIT[1] if (i // 2) % 2 else ICE_S)

    def done(self):
        self.cv.outline(OUT)
        return self.cv


ICE_S = WHITE


def at(p, a, d, off=0.0):
    """d along the direction a from p, off to its back side."""
    x, y = vec(a)
    return p[0] + x * d + y * off, p[1] + y * d - x * off


def feet(name, i):
    """The boots' place in frame i's picture: where the snow is (build_assets.py hands it to draw.c)."""
    if name == "ibex_fly":
        lean = i // 2 * 8
        return 20 - max(0, min(8, (lean - 30) * 0.16)), 41 if lean <= 72 else 41 - (lean - 72) * 0.36
    if name == "ibex_flip":
        return 24, 34
    if name in ("ibex_run", "ibex_stand"):
        return 20, 42 - (0, 0, 1, 3, 4, 5)[i]
    if name == "ibex_belly":
        return 20, (42, 40, 38)[i]
    if name == "ibex_tele":
        return 20, (42, 41, 38, 40)[i]
    if name == "ibex_sit":
        return 25, 41
    return 21, 43


def fly(lean, f):
    """In the air: the body turns about the boots, the skis follow later."""
    fx, fy = feet("ibex_fly", lean // 8 * 2)
    r = Rig(fx, fy)
    pitch = -12 + max(0, lean - 72) * 0.75 + max(0, 30 - lean) * 0.2
    r.skis(pitch, second=pitch - 5)
    boot = (fx, fy - 2)
    knee = at(boot, lean - 4, 6)
    hip = at(knee, lean + 2, 6, 1.0)
    neck = at(hip, lean + 6, 10)
    r.scarf(neck[0] - 1, neck[1] - 1, 270 + (12 if f else 2) + max(0, lean - 60) * 0.5, f, 14)
    r.limb(boot, knee, 2.4, SUIT), r.limb(knee, hip, 2.7, SUIT)
    r.limb(hip, neck, 3.7, SUIT)
    s = at(hip, lean + 6, 1.5)                                      # a white stripe down its side
    e = at(hip, lean + 6, 8.0)
    hs.capsule(r.cv, s[0], s[1], e[0], e[1], 0.8, None, flat=WHITE)
    sh = at(neck, lean, -2.0, 0.5)                                  # the arm lies along the back
    if lean < 24:
        el = at(sh, lean + 150, 8)
        r.limb(sh, el, 1.6, SUIT), r.limb(el, at(el, lean + 120, 2), 1.5, FUR)
    else:
        el = at(sh, lean + 172, 9, -1.0)
        r.limb(sh, el, 1.6, SUIT), r.limb(el, at(el, lean + 176, 2), 1.4, FUR)
    cv = r.cv
    cv.rect(int(fx) - 2, int(fy) - 3, int(fx) + 2, int(fy) - 1, FUR[3])
    h = at(neck, lean * 0.72 + 14, 5.0)
    r.head(h[0], h[1], min(96, 80 + lean * 0.2), "on" if lean < 104 else "x", 1)
    return r.done()


def flip(k):
    """A ball, the skis crossed under it, an eighth of a turn each (backwards)."""
    big = Rig(24, 24)
    a = -k * 45
    big.fx, big.fy = 24 + vec(a + 180)[0] * 10, 24 + vec(a + 180)[1] * 10
    big.skis(a % 360, 12, 14)
    c = (24, 24)
    hip, neck = at(c, a - 60, 5), at(c, a + 45, 5)
    r = big
    r.scarf(neck[0], neck[1], a + 250, k % 2, 7)
    r.limb(at(c, a + 180, 7), at(c, a + 110, 5), 2.5, SUIT)
    r.limb(hip, neck, 4.6, SUIT)
    r.limb(neck, at(c, a + 140, 7), 1.6, FUR)
    h = at(neck, a + 40, 4)
    r.head(h[0], h[1], a + 90, "on", 0)
    return r.done()


def run(slope):
    """The crouch of the in-run."""
    f = feet("ibex_run", slope // 8)
    r = Rig(*f)
    r.skis(slope, 13, 19 if slope < 20 else 15)
    a = slope
    boot = at(f, a, 2)
    knee = at(boot, a + 38, 7)
    hip = at(knee, a - 58, 8)
    neck = at(hip, a + 76, 11)
    r.scarf(neck[0], neck[1] - 2, a + 276, 0, 12)
    r.limb(hip, neck, 3.8, SUIT)
    r.limb(boot, knee, 2.4, SUIT), r.limb(knee, hip, 2.8, SUIT)
    s, e = at(hip, a + 76, 1, 0), at(hip, a + 76, 8, 0)
    hs.capsule(r.cv, s[0], s[1], e[0], e[1], 0.8, None, flat=WHITE)
    sh = at(neck, a + 76, -2, -1)
    r.limb(sh, at(sh, a + 258, 8, -2), 1.6, SUIT)
    hs.ellipse(r.cv, boot[0], boot[1], 2.4, 2, None, flat=FUR[3])
    h = at(neck, a + 62, 4.6)
    r.head(h[0], h[1], 84 + slope * 0.7, "on", 1)
    return r.done()


def stand(slope):
    f = feet("ibex_stand", slope // 8)
    r = Rig(*f)
    r.skis(slope, 13, 19 if slope < 20 else 14)
    a = slope * 0.35
    boot = (f[0], f[1] - 2)
    knee, hip = at(boot, a + 8, 6), at(at(boot, a + 8, 6), a - 8, 6)
    neck = at(hip, a + 6, 10)
    r.scarf(neck[0], neck[1], 268, 1, 10)
    r.limb(boot, knee, 2.4, SUIT), r.limb(knee, hip, 2.7, SUIT), r.limb(hip, neck, 3.7, SUIT)
    s, e = at(hip, a + 6, 1), at(hip, a + 6, 8)
    hs.capsule(r.cv, s[0], s[1], e[0], e[1], 0.8, None, flat=WHITE)
    sh = at(neck, a, -2)
    el = at(sh, 200, 6)
    r.limb(sh, el, 1.6, SUIT), r.limb(el, at(el, 120, 4), 1.4, FUR)
    r.cv.rect(18, f[1] - 3, 22, f[1] - 1, FUR[3])
    h = at(neck, a + 14, 5)
    r.head(h[0], h[1], 86, "on", 0)
    return r.done()


def tele(slope, air=False):
    """One foot before the other, the arms wide: the landing."""
    f = feet("ibex_tele", 3 if air else slope // 16)
    r = Rig(*f)
    sl, dy = math.radians(slope), f[1] - 41
    r.skis(slope - (8 if air else 0), 13, 19 if slope < 20 else 14, second=slope - (8 if air else 0))
    front = (26, 39 + dy + math.tan(sl) * 6)
    back = (13, 39 + dy - math.tan(sl) * 7)
    hip = (19.5, 28.5 + dy)
    r.limb(back, (15.5, 33.5 + dy - math.tan(sl) * 2), 2.3, SUIT), r.limb((15.5, 33.5 + dy - math.tan(sl) * 2), hip, 2.5, SUIT)
    r.limb(front, (25, 33 + dy), 2.4, SUIT), r.limb((25, 33 + dy), hip, 2.7, SUIT)
    neck = (21, 18.5 + dy)
    r.scarf(20, 18 + dy, 284, 0, 12)
    r.limb(hip, neck, 3.7, SUIT)
    hs.capsule(r.cv, 20, 27 + dy, 21, 21 + dy, 0.8, None, flat=WHITE)
    r.limb((21, 20 + dy), (12, 16 + dy), 1.6, SUIT), r.limb((12, 16 + dy), (8.5, 14 + dy), 1.4, FUR)
    r.limb((21, 20 + dy), (31, 17 + dy), 1.6, SUIT), r.limb((31, 17 + dy), (34, 15 + dy), 1.4, FUR)
    for x, y in (front, back):
        hs.ellipse(r.cv, x, y, 2.4, 1.8, None, flat=FUR[3])
    r.head(23, 13.5 + dy, 88, "on", 0)
    return r.done()


def belly(slope):
    f = feet("ibex_belly", slope // 16)
    r = Rig(*f)
    a = slope + 90
    b = (13, f[1] - 4 - math.tan(math.radians(slope)) * 8)
    r.skis(slope - 14, 12, 14)
    neck = at(b, a, 17)
    r.scarf(neck[0] - 3, neck[1] - 4, 282, 1, 9)
    r.limb(b, at(b, a, 8), 2.6, SUIT), r.limb(at(b, a, 6), neck, 3.8, SUIT)
    r.limb(neck, at(neck, a - 10, 8, -3), 1.6, SUIT)
    h = at(neck, a - 28, 5)
    r.head(h[0], h[1], a - 8, "x", 1)
    return r.done()


def sit(f):
    """On the bar, the skis hanging."""
    r = Rig(25, 41)
    r.skis(32, 9, 15)
    hip, knee = (16, 29), (24, 30)
    r.limb(knee, (25, 38), 2.4, SUIT)
    neck = (18, 19)
    r.limb(hip, knee, 2.8, SUIT), r.limb(hip, neck, 3.8, SUIT)
    hs.capsule(r.cv, 16.5, 28, 17.5, 22, 0.8, None, flat=WHITE)
    r.scarf(17, 20, 262, f, 9)
    r.limb((18, 21), (13, 28), 1.6, SUIT), r.limb((13, 28), (12, 30), 1.4, FUR)
    hs.ellipse(r.cv, 25, 39, 2.4, 1.8, None, flat=FUR[3])
    r.head(20.5, 14, 92, "blink" if f else "on", 0)
    return r.done()


def cheer(f):
    r = Rig(21, 43)
    y = -4 if f else 0
    r.skis(0, 13, 17)
    if f:
        r.cv = Canvas(48, 48)
        r.fy = 39
        r.skis(-6, 13, 17)
    boot, hip, neck = (22, 41 + y), (21, 30 + y), (22, 20 + y)
    r.limb(boot, (23, 35 + y), 2.6, SUIT), r.limb((23, 35 + y), hip, 2.8, SUIT), r.limb(hip, neck, 3.8, SUIT)
    hs.capsule(r.cv, 21, 29 + y, 22, 22 + y, 0.8, None, flat=WHITE)
    r.limb((22, 21 + y), (14, 15 + y), 1.6, SUIT), r.limb((14, 15 + y), (12, 11 + y), 1.5, FUR)
    r.limb((23, 21 + y), (33, 16 + y), 1.6, SUIT), r.limb((33, 16 + y), (36, 12 + y), 1.5, FUR)
    r.scarf(21, 21 + y, 250, f, 10)
    hs.ellipse(r.cv, 22, 41 + y, 3, 1.8, None, flat=FUR[3])
    r.head(24, 15 + y, 84, "happy", 0)
    return r.done()


def sad():
    r = Rig(20, 42)
    r.skis(-64, 2, 24)                                              # a ski stuck in the snow
    hip, neck = (20, 37), (22, 27)
    r.limb(hip, (31, 39), 2.7, SUIT), r.limb((31, 39), (35, 41), 2.2, FUR)
    r.limb(hip, neck, 3.9, SUIT)
    hs.capsule(r.cv, 20, 36, 21.5, 30, 0.8, None, flat=WHITE)
    r.limb((22, 29), (28, 35), 1.6, SUIT)
    r.scarf(21, 28, 236, 0, 10)
    r.head(24, 22, 100, "sad", 0)
    hs.ellipse(r.cv, 21, 13.5, 4.5, 2.2, None, flat=WHITE), hs.ellipse(r.cv, 21, 14.6, 3.5, 1.2, None, flat=ICE_S)
    for x in range(8, 42):
        h = int(2.2 + 1.5 * math.sin(x * 0.7))
        for y in range(h):
            r.cv.set(x, 44 - y, WHITE if y == h - 1 else ICE_S)
    return r.done()


def icon():
    """Its face from the front: the horns first."""
    cv = Canvas(16, 16)
    rows = ["..1.........1...", ".12.........21..", ".13.........31..", ".12.........21..", ".13.........31..", "..12.......21...",
            "..13.4444..31...", "...124444421....", "..5.444444.5....", "..554GGGG455....", "....4GWGG4......", "....444444......",
            ".....5665.......", ".....6NN6.......", "....SSSSSS......", "...SSRRRRRS....."]
    c = {"1": HORN[0], "2": HORN[1], "3": HORN[2], "4": FUR[1], "5": FUR[2], "6": FUR[0], "G": GOG, "W": WHITE, "N": OUT, "S": SUIT[0], "R": SUIT[1]}
    for y, row in enumerate(rows):
        for x, k in enumerate(row):
            if k in c:
                cv.set(x + (0 if k == "." else 0), y, c[k])
    cv.outline(OUT)
    return cv


# ---- the rivals: a face, a woolly hat, a scarf; f 1: arms up, eyes wide -----------------------------------------------------
R_OUT = (34, 24, 56)
R = dict(white=(250, 250, 250), pale=(206, 212, 230), grey=(142, 146, 172), dark=(76, 74, 104), tan=(240, 200, 146), brown=(188, 128, 78),
         deep=(124, 78, 60), orange=(244, 142, 62), rust=(194, 88, 44), pink=(244, 160, 168), blue=(86, 150, 232), navy=(44, 84, 170),
         gold=(252, 208, 74), green=(88, 186, 104))


def rival(kind, f):
    cv = Canvas(24, 32)
    c = R
    ramps = [([c["tan"], c["brown"], c["brown"], c["deep"]], c["tan"], c["blue"], c["navy"]),       # marmot
             ([c["white"], c["white"], c["pale"], c["grey"]], c["white"], c["green"], c["navy"]),   # hare
             ([c["orange"], c["orange"], c["rust"], c["deep"]], c["white"], c["navy"], c["blue"]),  # fox
             ([c["pale"], c["grey"], c["grey"], c["dark"]], c["white"], c["rust"], c["gold"]),      # badger
             ([c["tan"], c["tan"], c["brown"], c["deep"]], c["white"], c["green"], c["gold"]),      # lynx
             ([c["brown"], c["deep"], c["deep"], c["dark"]], c["tan"], c["gold"], c["rust"])]       # bear
    fur, face, hat, hat2 = ramps[kind]
    big = 1 if kind == 5 else 0
    up = 2 if f else 0
    cy = 13 - big - up
    # feet, body
    cv.rect(7, 29, 10, 30, fur[2]), cv.rect(13, 29, 16, 30, fur[2])
    hs.ellipse(cv, 12, 24, 6.4 + big, 6.2, fur)
    hs.ellipse(cv, 12, 25.4, 3.6 + big, 4.0, None, flat=face)
    if f:
        hs.capsule(cv, 6.5, 21, 3.4, 13, 1.7, fur), hs.capsule(cv, 17.5, 21, 20.6, 13, 1.7, fur)
    else:
        hs.capsule(cv, 6.4, 21, 5.4, 26, 1.7, fur), hs.capsule(cv, 17.6, 21, 18.6, 26, 1.7, fur)
    # the ears, behind the hat
    if kind == 1:
        for x in (7.5, 16.5):
            hs.capsule(cv, x, cy - 3, x + (1.5 if x > 12 else -1.5) * (1 if f else 0.4), cy - 10, 1.8, fur)
            cv.rect(int(x), cy - 9, int(x), cy - 5, c["pink"])
    elif kind in (2, 4):
        for s in (-1, 1):
            for i in range(6):
                cv.rect(int(12 + s * 6 - (3 - i // 2)), cy - 9 + i, int(12 + s * 6 + (i // 2)), cy - 9 + i, fur[2] if i > 1 else c["dark"])
        if kind == 4:
            cv.set(5, cy - 10, c["dark"]), cv.set(18, cy - 10, c["dark"])
    else:
        for x in (5.6, 18.4):
            hs.ellipse(cv, x, cy - 3.4, 2.4, 2.4, fur), cv.rect(int(x), cy - 4, int(x), cy - 3, c["pink"] if kind != 3 else c["white"])
    hs.ellipse(cv, 12, cy, 7.2 + big * 0.8, 6.0 + big * 0.6, fur)
    if kind == 3:                                                   # the badger's stripes
        cv.rect(10, cy - 5, 13, cy + 3, c["white"])
        cv.rect(7, cy - 4, 9, cy + 2, c["dark"]), cv.rect(14, cy - 4, 16, cy + 2, c["dark"])
        cv.rect(5, cy - 1, 6, cy + 3, c["white"]), cv.rect(17, cy - 1, 18, cy + 3, c["white"])
    hs.ellipse(cv, 12, cy + 2.8, 4.0, 2.8, None, flat=face)
    if kind in (2, 4):                                              # cheeks
        cv.rect(5, cy + 2, 7, cy + 3, c["white"]), cv.rect(16, cy + 2, 18, cy + 3, c["white"])
        cv.set(4, cy + 4, c["white"]), cv.set(19, cy + 4, c["white"])
    cv.rect(11, cy + 1, 12, cy + 1, R_OUT), cv.set(11, cy + 2, R_OUT) if kind != 5 else cv.rect(10, cy + 1, 13, cy + 2, R_OUT)
    if kind == 0:                                                   # the marmot's teeth
        cv.rect(11, cy + 4, 12, cy + 5, c["white"])
    if f:
        for x in (8, 14):
            cv.rect(x, cy - 2, x + 1, cy, c["white"]), cv.set(x + (x > 11), cy - 1, R_OUT), cv.set(x + (x > 11), cy, R_OUT)
        cv.rect(11, cy + 4, 12, cy + 5, c["deep"] if kind != 0 else c["white"])
    else:
        e = c["white"] if kind == 3 else R_OUT
        for x in (8, 15):
            cv.rect(x, cy - 1, x, cy, e)
        if kind != 0:
            cv.rect(10, cy + 4, 13, cy + 4, c["deep"])
    # the hat: a band, a dome, a bobble
    hy = cy - 6 - big
    if kind != 5:
        cv.rect(7, hy, 16, hy + 1, hat2), cv.rect(8, hy - 1, 15, hy - 1, hat), cv.rect(8, hy - 2, 15, hy - 2, hat), cv.rect(9, hy - 3, 14, hy - 3, hat)
        cv.rect(11, hy - 5, 12, hy - 4, c["white"])
    else:                                                           # the champion wears a crown of straw
        cv.rect(7, hy, 16, hy + 1, c["gold"])
        for x in (7, 11, 12, 16):
            cv.rect(x, hy - 2, x, hy - 1, c["gold"])
        cv.set(9, hy, c["rust"]), cv.set(14, hy, c["rust"])
    cv.rect(7, cy + 6, 16, cy + 7, hat), cv.rect(14, cy + 8, 15, cy + 11, hat)      # the scarf
    cv.outline(R_OUT)
    return cv


# ---- trees, rocks, the gate ------------------------------------------------------------------------------------------------
T_OUT = (14, 26, 52)
FIR = [(110, 176, 130), (58, 126, 110), (34, 88, 98), (22, 58, 80)]
WOOD = [(222, 170, 112), (176, 120, 74), (122, 78, 58), T_OUT]
SN = [(255, 255, 255), (222, 236, 252), (178, 204, 238)]


def fir(f, w=24, h=40):
    cv = Canvas(w, h)
    cx = w // 2
    cv.rect(cx - 1, h - 6, cx, h - 2, WOOD[3]), cv.set(cx - 1, h - 5, WOOD[2])
    tiers = 4 if h > 30 else 3
    top = 2
    step = (h - 8 - top) / float(tiers)
    for t in range(tiers):
        y0 = top + t * step
        hh = step * 1.45
        ww = 3.0 + (w / 2.0 - 4.5) * (t + 1) / tiers
        for i in range(int(hh)):
            half = int(1 + ww * i / hh)
            y = int(y0 + i)
            for x in range(-half, half):
                c = FIR[0] if x < -half * 0.45 and i % 3 == 0 else FIR[1] if x < 0 else FIR[2]
                if i >= hh - 2:
                    c = FIR[3]
                cv.set(cx + x, y, c)
            snowy = (i < hh * (0.75 if f else 0.30))
            if snowy:
                for x in range(-half, half):
                    if x < half * (0.55 if f else 0.1) - (i % 2):
                        cv.set(cx + x, y, SN[0] if x < -half * 0.2 else SN[1])
    cv.outline(T_OUT)
    return cv


def rock(f):
    cv = Canvas(16, 16)
    pts = [(8, 9.5, 6, 5), (6, 11, 5, 3.6)] if f == 0 else [(8, 11, 5, 3.6), (10.5, 9.8, 3.4, 4)]
    for x, y, rx, ry in pts:
        hs.ellipse(cv, x, y, rx, ry, [SN[2], (124, 136, 176), (88, 98, 144), FIR[3]])
    for x in range(16):
        ys = [y for y in range(16) if cv.get(x, y)]
        if ys and 3 < x < 13:
            cv.set(x, ys[0], SN[0]), cv.set(x, ys[0] + 1, SN[0] if x < 9 else SN[1])
    cv.outline(T_OUT)
    return cv


def drift(f):
    cv = Canvas(32, 8)
    for x in range(32):
        t = x / 31.0
        h = math.sin(t * math.pi) * (3.4 if f else 2.2)
        y = 5 - h + (math.sin(t * 9) * 0.6 if f else 0)
        if 0.04 < t < 0.96:
            cv.set(x, int(y), SN[0])
            for k in range(1, int(h) + 1):
                if k < 2 or hs.checker(x, int(y) + k):
                    cv.set(x, int(y) + k, SN[1] if k < 2 else SN[2])
    return cv


def hut():
    """The gate: a hut on stilts, the bar in front of it, snow on the roof."""
    cv = Canvas(40, 40)
    for x in (6, 24):
        cv.rect(x, 24, x + 2, 38, WOOD[2]), cv.rect(x, 24, x, 38, WOOD[1])
    cv.rect(4, 14, 28, 27, WOOD[1])
    for y in (17, 21, 25):
        cv.rect(4, y, 28, y, WOOD[2])
    cv.rect(4, 14, 28, 15, WOOD[3])
    cv.rect(9, 18, 14, 23, (255, 224, 130)), cv.rect(11, 18, 11, 23, WOOD[3]), cv.rect(9, 20, 14, 20, WOOD[3])
    cv.rect(19, 17, 25, 27, WOOD[3])
    for i in range(9):
        cv.rect(2 + i, 13 - i, 31 - i, 13 - i, SN[0] if i > 1 else SN[1])
    cv.rect(1, 14, 32, 14, SN[2])
    cv.rect(24, 32, 37, 33, WOOD[0]), cv.rect(24, 34, 37, 34, WOOD[2])
    cv.outline(T_OUT)
    return cv


def lip():
    """The end of the ramp: its planks, seen from the side."""
    cv = Canvas(24, 24)
    for x in range(24):
        y = 1 + (x * 4) // 24
        for yy in range(y, y + 4):
            cv.set(x, yy, SN[0] if yy == y else (228, 66, 72) if x > 15 else SN[1])
        for yy in range(y + 4, 22):
            if x > 3 and yy < 22 - max(0, (12 - x)):
                cv.set(x, yy, WOOD[1] if (x // 4) % 2 else WOOD[2])
        cv.set(x, y + 4, WOOD[3])
    for i in range(14):
        cv.set(9 + i, 20 - i, WOOD[0]), cv.set(9 + i, 21 - i, WOOD[3])
    cv.outline(T_OUT)
    return cv


# ---- props -------------------------------------------------------------------------------------------------------------------
def sheep(f):
    cv = Canvas(16, 16)
    y = -2 if f else 0
    for x in (4, 10):
        cv.rect(x, 12 + y, x + 1, 14 + (0 if f else 0) + y, P_OUT)
    for x, yy, r in ((5, 8, 3.4), (9, 7.5, 3.6), (7, 9.5, 3.8), (11, 9, 2.8)):
        hs.ellipse(cv, x, yy + y, r, r * 0.9, [WHITE, WHITE, ICE[0], GREY[0]])
    hs.ellipse(cv, 13, 7 + y, 2.2, 2.6, None, flat=GREY[2])
    cv.set(13, 6 + y, WHITE)
    cv.rect(12, 10 + y, 13, 11 + y, GOLD[1])
    cv.outline(P_OUT)
    return cv


def pole(cv, x, y0, y1, c=GREY):
    cv.rect(x, y0, x, y1, c[0]), cv.rect(x + 1, y0, x + 1, y1, c[1])


def runflag(on):
    cv = Canvas(8, 16)
    pole(cv, 2, 2, 14)
    a = GOLD if on else RED
    for i in range(4):
        cv.rect(4, 2 + i, 6 - (i in (0, 3)), 2 + i, a[0] if i == 0 else a[1])
    cv.outline(P_OUT)
    return cv


def post(big):
    cv = Canvas(8, 16)
    a = RED if big else ICE
    cv.rect(3, 4 if big else 7, 4, 14, a[2]), cv.rect(3, 4 if big else 7, 3, 14, a[1])
    cv.rect(2, 3 if big else 7, 5, 5 if big else 8, a[1] if big else a[2])
    cv.outline(P_OUT)
    return cv


def flag(f, ramp, star):
    cv = Canvas(16, 32)
    pole(cv, 2, 2, 30)
    for x in range(10):
        s = int(round(1.2 * math.sin(x * 0.75 + f * math.pi)))
        for y in range(9):
            cv.set(4 + x, 4 + y + s, ramp[0] if y < 2 else ramp[1] if y < 7 else ramp[2])
    if star:
        for x, y in ((8, 6), (7, 7), (8, 7), (9, 7), (8, 8), (7, 9), (9, 9)):
            cv.set(x, y + (1 if f else 0), WHITE)
    else:
        for i in range(5):                                          # a white diagonal
            cv.set(6 + i, 6 + i // 1 if i < 5 else 6, WHITE), cv.set(7 + i, 6 + i, WHITE)
    cv.outline(P_OUT)
    return cv


def cloud(f):
    """The wind, cheeks full: it blows to the left."""
    cv = Canvas(32, 24)
    ramp = [WHITE, WHITE, ICE[0], ICE[1]]
    for x, y, r in ((22, 13, 7.5), (14, 13, 7), (18, 9, 7), (27, 15, 4), (10, 16, 4.5)):
        hs.ellipse(cv, x, y, r, r * 0.82, ramp)
    if f == 0:
        cv.rect(10, 11, 12, 11, P_OUT), cv.rect(16, 11, 18, 11, P_OUT)          # drowsy
        cv.rect(9, 15, 10, 16, P_OUT)
    else:
        for x in (10, 16):
            cv.rect(x, 9, x + 1, 11, P_OUT)
        cv.set(10, 9, WHITE), cv.set(16, 9, WHITE)
        cv.rect(7, 14, 9, 16, P_OUT)
        cv.rect(8, 15, 8, 15, RED[1])
        hs.ellipse(cv, 14, 15, 2.6 + (f == 2) * 0.8, 2.0 + (f == 2) * 0.6, None, flat=PINKF)
    if f == 2:                                                      # brows
        cv.rect(9, 7, 11, 7, P_OUT), cv.set(12, 8, P_OUT), cv.rect(16, 7, 18, 7, P_OUT), cv.set(15, 8, P_OUT)
    cv.outline(P_OUT)
    return cv


def breath(f):
    cv = Canvas(16, 8)
    for i in range(14):
        cv.set(1 + i, 2 + int(round(math.sin(i * 0.5 + f * 2))), WHITE)
        if 3 < i < 12:
            cv.set(1 + i, 5 + int(round(math.sin(i * 0.5 + f * 2 + 1))), ICE[0])
    return cv


def streak(f):
    cv = Canvas(16, 8)
    for i in range(16):
        if (i * 3 + f * 5) % 11 > 1:
            cv.set(i, 2, WHITE if i > 5 else ICE[0])
        if i > 4 + f * 3:
            cv.set(i, 5, ICE[0])
    return cv


def flake(f):
    cv = Canvas(8, 8)
    if f:
        cv.rect(3, 2, 4, 5, WHITE), cv.rect(2, 3, 5, 4, WHITE)
    else:
        cv.rect(3, 3, 4, 4, WHITE)
    return cv


def smoke(f):
    """A round wisp, brighter on its upper left; the second one thinner."""
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            d = min(math.hypot(x - 6.5, y - 8), math.hypot(x - 10, y - 7) + 1.2, math.hypot(x - 8, y - 4.6) + 2.0)
            if d < (5.2 if f == 0 else 4.2):
                c = WHITE if d < 2.6 and x + y < 15 else ICE[0]
                if d < (3.8 if f == 0 else 2.0) or hs.checker(x, y):
                    cv.set(x, y, c)
    return cv


def puff(f):
    cv = Canvas(16, 16)
    n = (5, 7, 8)[f]
    for k in range(n):
        a = math.pi * (k + 0.5) / n
        r = (3.0, 5.4, 6.8)[f]
        s = (2.6, 2.1, 1.2)[f]
        hs.ellipse(cv, 8 - math.cos(a) * r, 13 - math.sin(a) * r * 1.2, s, s, [WHITE, WHITE, ICE[0], ICE[1]])
    return cv


def shadow(f):
    cv = Canvas(24, 16)
    sl = math.tan(math.radians((12, 34, 34)[f]))
    c = GREY[2]
    for x in range(24):
        d = abs(x - 11.5) / 11.0
        if d < 1:
            h = math.sqrt(1 - d * d) * (1.6 if f < 2 else 2.2)
            y = 8 + (x - 11.5) * sl
            for yy in range(int(y - h), int(y + h) + 1):
                if f == 2 or hs.checker(x, yy):
                    cv.set(x, yy, c)
    return cv


def num(n, bad=0):
    """0: + (bad: -), 1..10: the digits, 11: M; gold, or red"""
    hue = (WHITE, RED[0]) if bad else GOLD
    cv = Canvas(8, 16)
    glyphs = {10: ["1...1", "11.11", "1.1.1", "1...1", "1...1"], -1: ["..1..", "..1..", "11111", "..1..", "..1.."]}
    digits = ["111 1.1 1.1 1.1 111", ".1. 11. .1. .1. 111", "111 ..1 111 1.. 111", "111 ..1 .11 ..1 111", "1.1 1.1 111 ..1 ..1",
              "111 1.. 111 ..1 111", "111 1.. 111 1.1 111", "111 ..1 .1. .1. .1.", "111 1.1 111 1.1 111", "111 1.1 111 ..1 111"]
    if n in (0, 11):
        g = glyphs[-1 if n == 0 else 10]
        for y in range(5):
            for x in range(5):
                if g[y][x] == "1" and not (bad and n == 0 and y != 2):
                    yy = 5 + y if n == 0 else 7 + y
                    cv.set(1 + x, yy, hue[0] if y < 2 else hue[1])
    else:
        rows = digits[n - 1].split()
        for y in range(5):
            for x in range(3):
                if rows[y][x] == "1":
                    cv.rect(1 + x * 2, 2 + y * 2, 2 + x * 2, 3 + y * 2, hue[0] if y < 2 else hue[1])
    cv.outline(P_OUT)
    return cv


def hand(f):
    cv = Canvas(16, 16)
    y = 2 if f else 0
    cv.rect(6, 1 + y, 7, 8 + y, WHITE)
    cv.rect(4, 7 + y, 12, 11 + y, WHITE), cv.rect(8, 5 + y, 11, 7 + y, WHITE), cv.rect(2, 7 + y, 4, 9 + y, WHITE)
    for x in (8, 10):
        cv.rect(x, 6 + y, x, 8 + y, ICE[1])
    cv.rect(11, 8 + y, 12, 11 + y, ICE[1]), cv.rect(5, 12 + y, 11, 12 + y, RED[1])
    if f:                                                           # it presses: three rays
        cv.set(3, 1, GOLD[1]), cv.set(4, 2, GOLD[1]), cv.set(10, 1, GOLD[1]), cv.set(9, 2, GOLD[1]), cv.rect(6, 0, 7, 1, GOLD[1])
    cv.outline(P_OUT)
    return cv


def cup():
    cv = Canvas(24, 24)
    for y in range(3, 14):
        w = 7 if y < 8 else 7 - (y - 7)
        for x in range(-w, w):
            cv.set(12 + x, y, GOLD[0] if x < -w * 0.3 else GOLD[1] if x < w * 0.45 else GOLD[2])
    for s in (-1, 1):
        for y in range(4, 10):
            cv.set(12 + s * (10 if y not in (4, 9) else 9) - (s > 0), y, GOLD[2])
        cv.set(12 + s * 8 - (s > 0), 4, GOLD[2]), cv.set(12 + s * 8 - (s > 0), 9, GOLD[2])
    cv.rect(11, 14, 12, 17, GOLD[2]), cv.rect(8, 18, 15, 19, GOLD[1]), cv.rect(7, 20, 16, 21, GREY[2])
    cv.rect(7, 4, 7, 7, WHITE)
    for x, y in ((8, 9), (9, 7), (10, 6), (13, 6), (14, 7), (15, 9)):                # horns on it
        cv.set(x, y, GOLD[2]), cv.set(x, y + 1, GOLD[2])
    cv.outline(P_OUT)
    return cv


def plus():
    cv = Canvas(16, 16)
    cv.rect(6, 3, 9, 12, ICE[1]), cv.rect(3, 6, 12, 9, ICE[1]), cv.rect(6, 3, 7, 11, WHITE), cv.rect(3, 6, 11, 7, WHITE)
    cv.outline(P_OUT)
    return cv


def confetti(f):
    cv = Canvas(8, 8)
    c = (GOLD[1], RED[0], ICE[1])[f]
    cv.rect(2, 3, 4, 4, c) if f != 1 else cv.rect(3, 2, 4, 4, c)
    return cv


def star():
    cv = Canvas(8, 8)
    cv.set(3, 3, WHITE), cv.set(4, 3, ICE[1]), cv.set(3, 4, ICE[1])
    return cv


def bird(f):
    cv = Canvas(16, 8)
    for i in range(6):
        y = (1 + i // 2) if f == 0 else (5 - i // 3)
        cv.set(1 + i, y, P_OUT), cv.set(13 - i, y, P_OUT), cv.set(1 + i, y + 1, P_OUT) if i > 2 else None
        cv.set(13 - i, y + 1, P_OUT) if i > 2 else None
    cv.rect(6, 4, 9, 5, P_OUT), cv.set(10, 4, GOLD[1])
    return cv


def mark():
    cv = Canvas(16, 16)
    pole(cv, 3, 1, 14)
    for i in range(7):
        cv.rect(5, 2 + i, 12 - abs(i - 3), 2 + i, RED[0] if i < 2 else RED[1])
    cv.outline(P_OUT)
    return cv


def moon():
    cv = Canvas(48, 48)
    for y in range(48):
        for x in range(48):
            d = math.hypot(x - 23.5, y - 23.5)
            if d < 22.6:
                e = math.hypot(x - 19, y - 18)
                cv.set(x, y, GOLD[0] if e < 17 or (e < 21 and hs.checker(x, y)) else GOLD[1] if d < 21.6 else GOLD[2])
    for x, y, r in ((15, 16, 4), (28, 11, 2.4), (30, 29, 5), (17, 33, 2.8), (37, 19, 2)):
        hs.ellipse(cv, x, y, r, r * 0.85, None, flat=GOLD[1])
    return cv


def wall(f):
    """Rock, a ledge of snow now and then; its left side is the edge."""
    cv = Canvas(8, 32)
    for y in range(32):
        w = 6 + int(1.6 * math.sin(y * 0.5 + f * 2))
        for x in range(w):
            cv.set(x, y, T_OUT if x == w - 1 else SN[1] if (y + f * 5) % 16 < 2 else (124, 136, 176) if (x + y // 5) % 4 else (88, 98, 144))
    return cv


def sprite_frame(name, i):
    f = {"ibex_fly": lambda: fly(i // 2 * 8, i % 2), "ibex_flip": lambda: flip(i), "ibex_run": lambda: run(i * 8),
         "ibex_stand": lambda: stand(i * 8), "ibex_belly": lambda: belly(i * 16),
         "ibex_tele": lambda: tele(i * 16 if i < 3 else 20, i == 3), "ibex_sit": lambda: sit(i), "ibex_cheer": lambda: cheer(i),
         "ibex_sad": sad, "ibex_icon": icon, "rival": lambda: rival(i // 2, i % 2), "fir": lambda: fir(i), "bush": lambda: fir(0, 16, 24),
         "rock": lambda: rock(i), "hut": hut, "drift": lambda: drift(i), "lip": lip, "sheep": lambda: sheep(i), "flagoff": lambda: runflag(0),
         "flagon": lambda: runflag(1), "post": lambda: post(i), "banner": lambda: flag(i, RED, 0), "gold": lambda: flag(i, GOLD, 1),
         "cloud": lambda: cloud(i), "breath": lambda: breath(i), "streak": lambda: streak(i), "flake": lambda: flake(i),
         "smoke": lambda: smoke(i), "puff": lambda: puff(i), "shadow": lambda: shadow(i), "num": lambda: num(i), "bad": lambda: num(i, 1),
         "hand": lambda: hand(i), "cup": cup, "plus": plus, "confetti": lambda: confetti(i), "star": star, "moon": moon, "mark": mark, "wall": lambda: wall(i), "bird": lambda: bird(i)}
    return f[name]()


def place(x, y, w, h, i):
    """Where frame i of a strip is: it goes on in the next row, from the left."""
    per = (SHEET_W - x) // w
    if i < per:
        return x + i * w, y
    i -= per
    n = SHEET_W // w
    return i % n * w, y + (1 + i // n) * h


def build_sheet():
    im = Image.new("RGB", (SHEET_W, SHEET_H), hs.MAGENTA)
    for name, x, y, w, h, frames, _g in SPRITES:
        for i in range(frames):
            im.paste(sprite_frame(name, i).image(), place(x, y, w, h, i))
    return im


# ---- the hill's snow --------------------------------------------------------------------------------------------------------
HILL = [(255, 255, 255), (238, 246, 255), (214, 230, 250), (188, 210, 242), (162, 188, 230), (70, 92, 156)]


def snow():
    """By the distance from the hill's edge along a line: a bright crust, then bluer; right of SNOW_EDGE the outline, as
    long as the hill is flat there, and nothing."""
    cv = Canvas(SNOW[1], SNOW[2])
    stops = ((0, 0), (5, 0), (16, 1), (44, 2), (80, 3), (126, 4), (2000, 4))
    for y in range(SNOW[2]):
        rim = SNOW_RIMS[y // 32] if y // 32 < len(SNOW_RIMS) else -1
        for x in range(SNOW[1]):
            d = SNOW_EDGE - 1 - x if rim > 0 else 500
            if d < 0:
                if -d <= rim:
                    cv.set(x, y, HILL[5])
                continue
            for (a, ca), (b, cb) in zip(stops, stops[1:]):
                if d < b:
                    cv.set(x, y, HILL[cb] if hs.bayer4(x, y) < 16.0 * (d - a) / (b - a) else HILL[ca])
                    break
    return cv


# ---- what is behind -----------------------------------------------------------------------------------------------------------
def ridge(seed, n, lo, hi, w=256):
    """A jagged line that joins up at its ends: heights for w columns."""
    r = random.Random(seed)
    pts = [r.uniform(lo, hi) if i % 2 else r.uniform(lo, lo + (hi - lo) * 0.45) for i in range(n)]
    xs = [int(w * (i + r.uniform(-0.28, 0.28)) / n) for i in range(n)]
    xs[0] = 0
    out = []
    for x in range(w):
        for i in range(n):
            a, b = xs[i], xs[i + 1] if i + 1 < n else w
            if a <= x < b:
                t = (x - a) / float(b - a)
                q = pts[(i + 1) % n]
                out.append((pts[i] + (q - pts[i]) * t, q > pts[i]))
                break
    return out


def far():
    """The peaks: lit from the left, snow on top; three tones and their shade (the palettes turn with the hill)."""
    cv = Canvas(FAR[1], FAR[2])
    c = [(232, 240, 252), (196, 212, 240), (150, 174, 218), (124, 148, 200)]
    a = ridge(11, 10, 26, 92)
    for x in range(256):
        top, rising = int(96 - a[x][0] - (x * 7 % 5) // 3), a[x][1]
        for y in range(top, 96):
            d = y - top
            snowline = 16 + int(6 * math.sin(x * 0.35)) + (4 if x % 5 < 2 else 0)
            if d < snowline:
                v = c[0] if rising else c[1]
            else:
                v = c[2] if rising else c[3]
            cv.set(x, y, v)
    b = ridge(23, 7, 8, 40)
    for x in range(256):
        for y in range(int(96 - b[x][0]), 96):
            cv.set(x, y, c[2] if y < 98 - b[x][0] or (b[x][1] and y < 108 - b[x][0]) else c[3])
    return cv


def tiny_fir(cv, x, y, h, cols):
    """A fir of a wood far away; y: its foot."""
    for i in range(h):
        w = 1 + (i * 3 // h) + (1 if i % 3 == 2 else 0) + i // 7
        for k in range(-w, w + 1):
            cv.set((x + k) % 256, y - h + i, cols[0] if k < 0 and i % 3 else cols[1])


def hill_line(cv, base, amp, period, phase, c, rim=None, h=MID_H):
    ys = []
    for x in range(256):
        y = int(base - amp * math.sin(2 * math.pi * (x / 256.0 * period + phase)) - amp * 0.35 * math.sin(2 * math.pi * (x / 256.0 * (period + 2) + phase * 3)))
        ys.append(y)
        for yy in range(y, h):
            cv.set(x, yy, c)
        if rim:
            cv.set(x, y, rim), cv.set(x, y + 1, rim)
    return ys


def house(cv, x, y, w, h, wall, dark, roof, lit):
    """x, y: its foot, left."""
    cv.rect(x, y - h, x + w - 1, y - 1, wall), cv.rect(x + w * 2 // 3, y - h, x + w - 1, y - 1, dark)
    for i in range(w // 2 + 2):
        cv.rect(x - 2 + i, y - h - i // 1 - 0, x + w + 1 - i, y - h - i, roof[0] if i else roof[1])
    for wx in range(x + 2, x + w - 3, 5):
        cv.rect(wx, y - h + 2, wx + 1, y - h + 4, lit)


def mid(n):
    """0 meadow, 1 forest, 2 village at night, 3 glacier, 4 gorge, 5 above the clouds"""
    cv = Canvas(MID_W, MID_H)
    r = random.Random(40 + n)
    if n == 0:
        s = [(226, 238, 252), (198, 218, 246), (170, 198, 236), (86, 134, 148), (60, 104, 130)]
        ys = hill_line(cv, 44, 13, 2, 0.1, s[1], s[0])
        for i in range(26):
            x = r.randrange(256)
            tiny_fir(cv, x, ys[x] + 3 + r.randrange(6), r.randrange(8, 13), s[3:5])
        ys = hill_line(cv, 78, 11, 1, 0.55, s[2], s[0])
        for x in (52, 178):
            house(cv, x, ys[x] + 10, 16, 8, (196, 138, 96), (150, 98, 78), ((255, 255, 255), s[2]), (255, 226, 130))
        for i in range(16):
            x = (r.randrange(60) + 90 * (i % 3)) % 256
            tiny_fir(cv, x, ys[x] + 6 + r.randrange(16), r.randrange(12, 18), s[3:5])
    elif n == 1:
        s = [(206, 224, 240), (124, 164, 178), (92, 138, 158), (62, 108, 136), (44, 84, 116), (32, 64, 98)]
        ys = hill_line(cv, 34, 9, 2, 0.3, s[1], s[0])
        for x in range(0, 256, 7):
            tiny_fir(cv, x, ys[x % 256] + 8, 13 + (x * 7) % 6, s[1:3])
        ys = hill_line(cv, 58, 7, 1, 0.8, s[2])
        for x in range(0, 256, 9):
            tiny_fir(cv, x + 3, ys[(x + 3) % 256] + 8, 19 + (x * 5) % 9, s[2:4])
        ys = hill_line(cv, 92, 6, 2, 0.0, s[4])
        for x in range(0, 256, 13):
            tiny_fir(cv, x + 2, ys[(x + 2) % 256] + 10, 28 + (x * 3) % 13, s[3:5])
        for yy in range(108, MID_H):
            for x in range(256):
                cv.set(x, yy, s[4])
    elif n == 2:
        s = [(122, 140, 206), (88, 104, 176), (64, 78, 148), (48, 58, 122), (36, 42, 98)]
        lit = (255, 214, 110)
        ys = hill_line(cv, 40, 12, 2, 0.2, s[2], s[1])
        for i in range(20):
            x = r.randrange(256)
            tiny_fir(cv, x, ys[x] + 5, r.randrange(8, 13), s[3:5])
        ys = hill_line(cv, 88, 6, 1, 0.4, s[1], s[0])
        for x, w, h in ((14, 18, 10), (40, 14, 9), (62, 20, 12), (128, 16, 9), (150, 20, 11), (178, 14, 10), (200, 20, 12), (228, 14, 9)):
            house(cv, x, ys[x] + 8, w, h, s[3], s[4], ((214, 226, 255), s[0]), lit)
        bx, by = 98, ys[100] + 6                                    # the church, an onion on its tower
        cv.rect(bx, by - 34, bx + 9, by, s[3]), cv.rect(bx + 6, by - 34, bx + 9, by, s[4])
        house(cv, bx + 9, by + 1, 18, 13, s[3], s[4], ((214, 226, 255), s[0]), lit)
        for i, w in enumerate((3, 5, 6, 6, 5, 4, 2, 2, 1, 1, 0, 0, 0)):
            cv.rect(bx + 5 - w, by - 35 - i, bx + 4 + w, by - 35 - i, (214, 226, 255) if i < 6 else s[0])
        cv.rect(bx + 4, by - 29, bx + 5, by - 26, lit)
        for x in range(6, 256, 32):                                 # lamps along the street
            y = ys[x] + 16
            cv.rect(x, y - 7, x, y, s[4]), cv.rect(x - 1, y - 9, x + 1, y - 8, lit)
    elif n == 3:
        s = [(240, 252, 255), (190, 232, 246), (140, 202, 232), (96, 164, 212), (66, 126, 186)]
        for base, k, tall in ((74, 13, 58), (112, 9, 52)):          # towers of ice, broken and leaning
            order = list(range(k))
            r.shuffle(order)
            for i in order:
                x0, w, h = int(256 * i / k), r.randrange(20, 36), r.randrange(tall // 2, tall)
                peak, lean = r.uniform(0.2, 0.6), r.uniform(-0.12, 0.2)
                for x in range(w):
                    t = x / float(w)
                    y0 = base - h * (t / peak if t < peak else 1 - (t - peak) / (1 - peak) * 0.8) - (3 if int(t * 7) % 2 else 0)
                    for y in range(int(y0), base + 12):
                        e = peak + (y - y0) / 60.0 + lean * math.sin(y * 0.13)
                        c = s[0] if y < y0 + 2 else s[1] if t < e - 0.14 else s[0] if t < e else s[2] if t < e + 0.26 else s[3]
                        cv.set((x0 + x) % 256, y, c)
            for x in range(256):
                for y in range(base + int(4 * math.sin(x * math.pi / 32) + 3 * math.sin(x * math.pi / 64)), MID_H):
                    cv.set(x, y, s[2] if base < 80 else s[1])
        for i in range(7):
            x, y = r.randrange(256), r.randrange(116, 138)
            for k in range(18):
                cv.set((x + k) % 256, y + k // 6, s[4]), cv.set((x + k) % 256, y + 1 + k // 6, s[3])
    elif n == 4:
        s = [(250, 226, 214), (214, 160, 156), (176, 118, 136), (132, 84, 120), (96, 62, 104), (246, 250, 255), (206, 226, 248)]
        a = ridge(5, 9, 78, 126)

        def cliff(x, y, d, near):
            """Strata: broad, broken sideways, a shadow on the right of each pillar."""
            pillar = (x + int(3 * math.sin(y * 0.07 + x // 21))) % 21
            band = (y + int(4 * math.sin(x * 0.11))) % 31
            if d < 4 or band < 2 and pillar < 15:
                return s[5] if near or d < 2 else s[0]
            c = 1 if pillar < 6 else 2 if pillar < 14 else 3
            return s[c + near]
        for x in range(256):
            for y in range(int(144 - a[x][0]), MID_H):
                cv.set(x, y, cliff(x, y, y - (144 - a[x][0]), 0))
        for x0, w in ((0, 60), (148, 74)):                          # nearer cliffs, ledges with snow
            for x in range(w):
                side = max(0, 9 - x) * 5 + max(0, x - w + 10) * 5
                y0 = 60 + int(4 * math.sin(x * 0.21)) + side
                for y in range(y0, MID_H):
                    cv.set(x0 + x, y, cliff(x0 + x + 9, y + 11, y - y0, 1))
        for y in range(52, MID_H):                                  # the frozen fall between them
            for x in range(84, 112):
                k = (x * 7 + (x // 3) * 5) % 13
                if 84 + (y - 52) // 30 <= x <= 111 - (y - 52) // 40:
                    cv.set(x, y, s[5] if k < 5 else s[6] if k < 10 else (150, 190, 232))
    else:
        s = [(255, 250, 246), (246, 222, 226), (216, 188, 214), (172, 152, 200), (120, 112, 176), (84, 82, 150)]
        a = ridge(31, 8, 56, 132)
        for x in range(256):                                        # peaks out of a sea of clouds
            for y in range(int(144 - a[x][0]), MID_H):
                d, up = y - (144 - a[x][0]), a[x][1]
                cv.set(x, y, (s[1] if up else s[2]) if d < 12 + 4 * math.sin(x * 0.5) else (s[4] if up else s[5]))
        for row, (y0, k, c0, c1) in enumerate(((78, 11, s[2], s[3]), (98, 9, s[1], s[2]), (120, 7, s[0], s[1]))):
            for i in range(k):
                cx, rr = 256.0 * i / k + r.randrange(6), r.randrange(13, 22)
                for y in range(int(y0 - rr * 0.6), MID_H):
                    for x in range(int(cx - rr), int(cx + rr) + 1):
                        dy = (y - y0) / (rr * 0.6)
                        if dy > 0 or ((x - cx) / rr) ** 2 + dy * dy <= 1:
                            edge = dy < 0 and ((x - cx) / rr) ** 2 + (dy - 0.28) ** 2 > 1
                            cv.set(x % 256, y, c0 if edge or dy > -0.2 and row == 2 else c1 if dy < 0.4 else c1)
            for y in range(y0 + 2, MID_H):
                for x in range(256):
                    cv.set(x, y, c1)
    return cv


def write_all(out, preview=False):
    os.makedirs(os.path.join(out, "tiles"), exist_ok=True)
    files = {"sprites.png": build_sheet(), SNOW[0]: snow().image(), FAR[0]: far().image()}
    for n in range(MIDS):
        files["tiles/mid-%d.png" % n] = mid(n).image()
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
