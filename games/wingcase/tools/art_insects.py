#!/usr/bin/env python3
"""Wingcase: the insects, drawn by code (docs/art-direction.md, DESIGN.md "Art contract").

Every insect is seen from above like a plate in a field guide: head up, light from the top-left, a dark
1-px outline that is never black. Shapes are curves for the right half, mirrored; a light model picks one
of the 3 or 4 flat shades of the material; the markings are painted on top, pixel by pixel where it counts.
The three sizes are three drawings (nothing is scaled down).

  SPECIES           the 15 ids
  big(id, frame)    64x64: 0 rest, 1 a step, 2 the show pose
  mid(id, frame)    32x32: 0, 1 the two beats
  field(id, frame)  16x16: 0, 1 head up; 2, 3 head right
  stage(id, k)      32x32 for REARED: 0 eggs, 1 larva or nymph, 2 pupa (dragonfly: the skin and the adult)
  PALETTES          id -> the 15 colours (at most) of big, mid and stages; FIELD_PALETTE: of all field frames
  write_all(dir)    <id>.png (3 big; below: 2 mid, 3 stages) and field.png (a row per species)

    python3 games/wingcase/tools/art_insects.py [--out DIR] [--preview FILE] [--scale 3] [--only ID,ID]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
"""
import argparse
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(HERE)
ROOT = os.path.abspath(os.path.join(GAME, "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "games", "common", "tools"))
import house_style as hs  # noqa: E402

SPECIES = ["ladybird", "peacock", "grasshopper", "bumblebee", "hoverfly", "burnet", "froghopper", "chafer",
           "dragonfly", "skater", "cricket", "glowworm", "hawkmoth", "stag", "bombardier"]
REARED = ["ladybird", "peacock", "dragonfly", "hawkmoth", "stag"]


# ==== the drawing kit =================================================================================================
def curve(pts, closed=True, n=10):
    """A smooth curve through the points; a point (x, y, 1) is a sharp corner."""
    P = [(p[0], p[1]) for p in pts]
    sharp = [len(p) > 2 and bool(p[2]) for p in pts]
    N, out = len(P), []

    def tan(i):
        if sharp[i]:
            return 0.0, 0.0
        a, b = (P[(i - 1) % N], P[(i + 1) % N]) if closed else (P[max(0, i - 1)], P[min(N - 1, i + 1)])
        return (b[0] - a[0]) / 2.0, (b[1] - a[1]) / 2.0
    for i in range(N if closed else N - 1):
        j = (i + 1) % N
        (x0, y0), (x1, y1), (tx0, ty0), (tx1, ty1) = P[i], P[j], tan(i), tan(j)
        for k in range(n):
            t = k / float(n)
            a, b, c, d = 2*t**3 - 3*t*t + 1, t**3 - 2*t*t + t, -2*t**3 + 3*t*t, t**3 - t*t
            out.append((a*x0 + b*tx0 + c*x1 + d*tx1, a*y0 + b*ty0 + c*y1 + d*ty1))
    if not closed:
        out.append(P[-1])
    return out


def ell(cx, cy, rx, ry=None, deg=0):
    ry, a, out = rx if ry is None else ry, math.radians(deg), []
    for k in range(24):
        t = k * math.pi / 12
        x, y = rx * math.cos(t), ry * math.sin(t)
        out.append((cx + x * math.cos(a) - y * math.sin(a), cy + x * math.sin(a) + y * math.cos(a)))
    return out


def turn(pts, at, deg, s=1.0, sx=None):
    """Local points (the base at 0,0, the tip downwards, the outer side at +x) placed at `at`, swung outwards by deg."""
    a, sx = math.radians(deg), s if sx is None else sx
    ca, sa = math.cos(a), math.sin(a)
    return [(at[0] + p[0]*sx*ca + p[1]*s*sa, at[1] - p[0]*sx*sa + p[1]*s*ca) + tuple(p[2:]) for p in pts]


def inflate(mask):
    """A soft dome over the mask (the solution of a membrane under pressure): the height for the light."""
    h, w = mask.shape
    m = mask.astype(float)
    u = np.zeros((h + 2, w + 2))
    for _ in range(max(60, int(m.sum() / 3))):
        u[1:-1, 1:-1] = m * (0.25 * (u[:-2, 1:-1] + u[2:, 1:-1] + u[1:-1, :-2] + u[1:-1, 2:]) + 0.25)
    return np.sqrt(np.maximum(u, 0))


LIGHT = np.array([-0.50, -0.62, 0.60])
LIGHT = LIGHT / np.linalg.norm(LIGHT)


class Art:
    """A grid of colour keys (one letter each; None is transparent), symmetrical about its middle."""

    def __init__(self, w=64, h=None):
        self.w, self.h = w, h or w
        self.p = [[None] * self.w for _ in range(self.h)]

    # -- masks
    def mask(self, pts, smooth=True):
        q = np.array(curve(pts) if smooth else [p[:2] for p in pts], dtype=float)
        yy, xx = np.mgrid[0:self.h, 0:self.w] + 0.5
        inside = np.zeros((self.h, self.w), bool)
        x0, y0 = q[:, 0], q[:, 1]
        x1, y1 = np.roll(x0, -1), np.roll(y0, -1)
        for a, b, c, d in zip(x0, y0, x1, y1):
            if b == d:
                continue
            cross = (b > yy) != (d > yy)
            inside ^= cross & (xx < (c - a) * (yy - b) / (d - b) + a)
        return inside

    def half(self, pts):
        """The full outline from the right half's points (from the top to the bottom)."""
        W = self.w
        left = [(W - p[0], p[1]) + tuple(p[2:]) for p in reversed(pts) if abs(p[0] - W / 2.0) > 0.01]
        return list(pts) + left

    def mir(self, pts):
        return [(self.w - p[0], p[1]) + tuple(p[2:]) for p in pts]

    def stroke(self, pts, r=0.0, smooth=False):
        """The mask of a line: r = 0 is a clean 1-px line, else the radius (0.75 gives 2 px)."""
        m = np.zeros((self.h, self.w), bool)
        q = curve(pts, closed=False) if smooth else [p[:2] for p in pts]
        if r <= 0:
            path = []
            for (ax, ay), (bx, by) in zip(q, q[1:]):
                n = int(max(abs(bx - ax), abs(by - ay)) * 4) + 1
                for k in range(n + 1):
                    c = (int(math.floor(ax + (bx - ax) * k / n)), int(math.floor(ay + (by - ay) * k / n)))
                    if not path or path[-1] != c:
                        path.append(c)
            i = 1                                     # no double corners: a pixel-perfect line
            while i < len(path) - 1:
                (ax, ay), (bx, by), (cx, cy) = path[i - 1], path[i], path[i + 1]
                if abs(ax - cx) == 1 and abs(ay - cy) == 1 and (bx, by) in ((ax, cy), (cx, ay)):
                    del path[i]
                else:
                    i += 1
            for x, y in path:
                if 0 <= x < self.w and 0 <= y < self.h:
                    m[y, x] = True
            return m
        yy, xx = np.mgrid[0:self.h, 0:self.w] + 0.5
        for (ax, ay), (bx, by) in zip(q, q[1:]):
            vx, vy = bx - ax, by - ay
            L = vx * vx + vy * vy or 1e-9
            t = np.clip(((xx - ax) * vx + (yy - ay) * vy) / L, 0, 1)
            m |= np.hypot(xx - ax - t * vx, yy - ay - t * vy) <= r
        return m

    # -- painting
    def fill(self, m, key, clip=None):
        if clip is not None:
            m = m & clip
        for y, x in zip(*np.nonzero(m)):
            self.p[y][x] = key
        return m

    def shade(self, m, ramp, bulge=1.0, cuts=None):
        """Paint the mask with a ramp (light to dark keys) by the light on its dome."""
        if len(ramp) == 1:
            return self.fill(m, ramp)
        ys, xs = np.nonzero(m)
        if not len(ys):
            return m
        y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        u = inflate(m[y0:y1, x0:x1]) * bulge
        gy = (u[2:, 1:-1] - u[:-2, 1:-1]) / 2.0
        gx = (u[1:-1, 2:] - u[1:-1, :-2]) / 2.0
        nd = (-gx * LIGHT[0] - gy * LIGHT[1] + LIGHT[2]) / np.sqrt(gx * gx + gy * gy + 1)
        cuts = cuts or {2: (0.45,), 3: (0.84, 0.36), 4: (0.93, 0.72, 0.30), 5: (0.95, 0.82, 0.55, 0.2)}[len(ramp)]
        for y, x in zip(ys, xs):
            v, i = nd[y - y0, x - x0], 0
            while i < len(cuts) and v <= cuts[i]:
                i += 1
            self.p[y][x] = ramp[i]
        return m

    def ring(self, m, key="o", inner=None):
        """The 1-px outline round a mask; `inner` where it crosses parts drawn before."""
        r = np.zeros_like(m)
        r[1:] |= m[:-1]
        r[:-1] |= m[1:]
        r[:, 1:] |= m[:, :-1]
        r[:, :-1] |= m[:, 1:]
        r &= ~m
        for y, x in zip(*np.nonzero(r)):
            self.p[y][x] = inner if (inner and self.p[y][x] not in (None, key)) else key

    def part(self, pts, ramp, bulge=1.0, out="o", inner=None, cuts=None, smooth=True):
        m = pts if isinstance(pts, np.ndarray) else self.mask(pts, smooth)
        if out:
            self.ring(m, out, inner)
        return self.shade(m, ramp, bulge, cuts)

    def body(self, half, ramp, **k):
        return self.part(self.half(half), ramp, **k)

    def pair(self, pts, ramp, **k):
        """A part on the right and its mirror on the left: (right mask, left mask)."""
        a = self.part(self.mir(pts), ramp, **k)
        return self.part(pts, ramp, **k), a

    def mark(self, pts, key, clip=None, smooth=True, both=True):
        m = self.mask(pts, smooth)
        if both:
            m |= m[:, ::-1]
        return self.fill(m, key, clip)

    def line(self, pts, key, r=0.0, clip=None, both=True, smooth=True, out=None):
        m = self.stroke(pts, r, smooth)
        if both:
            m |= m[:, ::-1]
        if out:
            self.ring(m, out)
        return self.fill(m, key, clip)

    def rim(self, m, key, width=1.0, where=None):
        """Recolour the edge of a mask, `width` px deep, where where(x, y) holds (x on the right half)."""
        ys, xs = np.nonzero(m)
        pad = np.pad(m, 1)
        oy, ox = np.nonzero(~pad)
        for y, x in zip(ys, xs):
            rx = x + 0.5 if x >= self.w / 2 else self.w - x - 0.5
            if where and not where(rx, y + 0.5):
                continue
            if np.min((oy - 1 - y) ** 2 + (ox - 1 - x) ** 2) <= width * width + 0.01:
                self.p[y][x] = key

    def dots(self, pts, key, both=True):
        for x, y in pts:
            for q in ((x, self.w - 1 - x) if both else (x,)):
                if 0 <= q < self.w and 0 <= y < self.h:
                    self.p[y][q] = key

    def legs(self, legs, core, step=0, r=None, out="o", foot=None, amp=2.0):
        """Three (or more) right legs as polylines from the body to the foot, mirrored; step 1 moves them like a
        walking insect (three feet forward, three back). r: the radius of the first segment (the femur)."""
        both = []
        for i, leg in enumerate(legs):
            for side in (0, 1):
                d = 0.0 if not step else (amp if (i + side) % 2 else -amp)
                q = [(p[0], p[1] + d * min(1.0, k / 2.0 if len(leg) > 3 else k / float(len(leg) - 1)))
                     for k, p in enumerate(leg)]
                if side:
                    q = self.mir(q)
                    q = [(x - 0.02, y) for x, y in q]
                m = self.stroke(q)
                if r:
                    m |= self.stroke(q[:2], r)
                both.append((m, q))
        for m, _ in both:
            if out:
                self.ring(m, out)
        for m, q in both:
            self.fill(m, core)
            if foot:
                self.fill(self.stroke(q[-2:]), foot)

    def paste(self, other, ox=0, oy=0):
        for y in range(other.h):
            for x in range(other.w):
                if other.p[y][x] is not None and 0 <= x + ox < self.w and 0 <= y + oy < self.h:
                    self.p[y + oy][x + ox] = other.p[y][x]

    def rows(self, rows, ox=0, oy=0):
        """Hand-placed pixels: strings of keys; '.' leaves the pixel, '_' clears it."""
        for y, row in enumerate(rows):
            for x, c in enumerate(row):
                if c != "." and 0 <= x + ox < self.w and 0 <= y + oy < self.h:
                    self.p[y + oy][x + ox] = None if c == "_" else c

    def canvas(self, pal):
        cv = hs.Canvas(self.w, self.h)
        cv.p = [[None if c is None else pal[c] for c in row] for row in self.p]
        return cv


# ==== the palettes (big, mid and stages of a species) ================================================================
PAL = {
    "ladybird": dict(o=(48, 18, 40), k=(44, 34, 54), K=(92, 84, 116), H=(255, 164, 116), R=(238, 74, 44),
                     r=(202, 42, 40), d=(142, 26, 46), w=(252, 248, 234), s=(206, 204, 206), S=(154, 142, 152),
                     L=(158, 202, 88), l=(100, 152, 62), n=(54, 98, 52), y=(252, 188, 64), Y=(222, 128, 36)),
    "peacock": dict(o=(46, 20, 34), k=(66, 38, 42), R=(226, 100, 56), r=(186, 62, 42), d=(140, 42, 40),
                    g=(116, 86, 80), G=(178, 148, 122), y=(250, 214, 122), w=(252, 248, 236), b=(140, 180, 242),
                    B=(82, 96, 194), L=(172, 208, 96), l=(104, 152, 66), n=(54, 96, 56), v=(130, 76, 140)),
    "grasshopper": dict(o=(30, 44, 36), H=(216, 236, 124), G=(150, 198, 72), g=(98, 152, 56), d=(58, 104, 52),
                        T=(218, 184, 122), t=(172, 128, 76), b=(120, 82, 54), k=(62, 46, 44), w=(250, 246, 214),
                        s=(222, 226, 200), S=(164, 172, 140)),
    "bumblebee": dict(o=(34, 22, 38), k=(48, 38, 52), K=(82, 70, 86), h=(122, 110, 122), Y=(250, 208, 84),
                      y=(218, 164, 48), u=(158, 108, 42), W=(252, 242, 214), w=(226, 198, 154), v=(180, 144, 110),
                      s=(214, 212, 206), S=(166, 158, 160), p=(246, 150, 44), t=(120, 84, 66)),
    "hoverfly": dict(o=(46, 28, 36), k=(54, 40, 46), Y=(255, 218, 92), y=(246, 164, 44), u=(200, 110, 36),
                     R=(208, 92, 62), r=(154, 50, 46), d=(104, 34, 42), G=(168, 158, 104), g=(112, 106, 76),
                     n=(72, 70, 60), w=(255, 250, 226), s=(220, 226, 226), S=(158, 170, 176)),
    "burnet": dict(o=(26, 20, 50), k=(34, 42, 78), K=(46, 78, 108), H=(126, 170, 184), g=(38, 104, 100),
                   P=(255, 158, 130), R=(244, 62, 62), r=(206, 34, 56), d=(140, 22, 54), w=(236, 244, 240)),
    "froghopper": dict(o=(44, 28, 32), k=(78, 52, 44), d=(116, 80, 56), t=(162, 118, 76), T=(204, 164, 108),
                       c=(246, 224, 172), e=(150, 60, 46), s=(214, 214, 202), S=(164, 158, 148), w=(255, 250, 232)),
    "chafer": dict(o=(18, 42, 50), d=(28, 88, 76), g=(42, 138, 84), G=(98, 192, 90), H=(214, 240, 128), c=(214, 136, 72),
                   C=(144, 82, 54), w=(250, 250, 230), s=(222, 212, 188), S=(166, 150, 134), k=(38, 58, 56)),
    "dragonfly": dict(o=(24, 28, 52), G=(166, 220, 98), g=(88, 168, 74), d=(44, 108, 74), B=(158, 222, 255), b=(70, 162, 238),
                      u=(40, 102, 190), k=(30, 40, 72), s=(220, 236, 234), S=(152, 180, 192), y=(236, 202, 98),
                      t=(184, 154, 96), T=(130, 102, 66), n=(86, 66, 54), w=(252, 254, 246)),
    "skater": dict(o=(32, 26, 36), k=(58, 48, 54), K=(96, 80, 74), t=(150, 124, 94), c=(218, 202, 168), s=(196, 212, 216),
                   S=(134, 150, 160), e=(132, 58, 46), w=(250, 252, 244)),
    "cricket": dict(o=(20, 50, 38), H=(220, 246, 128), G=(146, 212, 78), g=(88, 168, 62), d=(48, 118, 58), t=(212, 162, 96),
                    b=(156, 100, 56), B=(104, 64, 46), k=(42, 36, 44), s=(216, 234, 192), S=(150, 188, 134), w=(252, 252, 232)),
    "glowworm": dict(o=(38, 24, 34), k=(66, 44, 44), d=(100, 66, 52), t=(142, 96, 66), T=(184, 134, 94), p=(232, 164, 140),
                     W=(252, 255, 216), y=(230, 255, 112), Y=(176, 232, 70), u=(110, 168, 64), e=(24, 18, 30)),
    "hawkmoth": dict(o=(50, 32, 46), G=(206, 194, 112), g=(158, 148, 76), d=(110, 106, 60), P=(255, 176, 196), p=(236, 108, 150),
                     r=(178, 58, 112), w=(255, 246, 238), k=(58, 44, 54), L=(170, 214, 104), l=(94, 150, 72), n=(50, 96, 62),
                     t=(150, 112, 84), T=(100, 72, 62), b=(196, 164, 214)),
    "stag": dict(o=(30, 20, 32), k=(52, 38, 48), K=(86, 68, 78), h=(136, 116, 126), H=(248, 176, 108), C=(190, 96, 54),
                 c=(140, 62, 46), d=(96, 40, 42), W=(255, 246, 218), w=(234, 210, 164), u=(192, 154, 110), N=(140, 98, 64),
                 n=(90, 62, 50), s=(212, 194, 168), S=(154, 130, 114)),
    "bombardier": dict(o=(34, 22, 38), H=(255, 190, 124), R=(240, 132, 70), r=(204, 84, 48), d=(144, 50, 44), K=(150, 204, 196),
                       B=(66, 128, 138), b=(38, 90, 112), n=(28, 56, 84), k=(66, 44, 52), y=(255, 250, 214), Y=(248, 216, 116),
                       s=(232, 224, 214), S=(178, 164, 168)),
}


def rgb555(c):
    return tuple(int(round(v / 255.0 * 31)) for v in c)


# ==== big: 64x64 =====================================================================================================
def ladybird_marks(a, spots, white=True):
    for pts in spots:
        a.mark(pts, "k")


def big_ladybird(f):
    a = Art()
    if f < 2:
        a.legs([[(43, 24), (51, 18), (54, 13), (56, 11)], [(50, 38), (57, 37), (60, 41), (60, 43)],
                [(47, 48), (54, 54), (55, 59), (57, 60)]], "K", f, 0.8)
        lift = f
        a.line([(36, 8), (41, 4), (45, 4 + lift)], "K", out="o")
        a.dots([(45, 4 + lift), (46, 5 + lift), (45, 5 + lift)], "Y")
        a.body([(32, 4), (37, 5), (40, 9), (39, 14), (32, 15)], "Kkk")
        a.body([(32, 10), (40, 10.5), (46.5, 15), (48, 22), (40, 25), (32, 25)], "Kkk", bulge=0.7)
        a.mark([(41, 11), (46, 14), (48, 21), (44, 19), (41, 15)], "w")
        a.dots([(35, 7), (36, 7), (35, 8), (36, 8)], "w")
        a.body([(32, 20), (42, 20), (50, 26), (54, 37), (51, 49), (43, 58), (32, 61)], "HRrd", bulge=1.15,
               cuts=(0.985, 0.70, 0.22))
        # the spots: one shared at the scutellum, three on each wing case
        a.mark(ell(32, 22.8, 4.2, 4.0), "k")
        a.dots([(36, 20), (37, 20), (38, 20), (36, 21), (37, 21), (36, 22)], "w")
        for c in ((45.5, 30, 3.2, 3.8), (39.6, 40.5, 4.2, 4.8), (45, 51, 3.4, 3.5)):
            a.mark(ell(*c), "k")
        for x, y in ((16, 28), (17, 28), (22, 37), (23, 37), (22, 38), (17, 49), (44, 28), (38, 37), (39, 37), (43, 49)):
            a.dots([(x, y)], "K", both=False)
        for y in range(27, 61):
            a.dots([(31, y)], "d", both=False)
            if a.p[y][32] != "k":
                a.dots([(32, y)], "R" if y < 50 else "r", both=False)
        a.dots([(19, 24), (20, 23), (21, 23), (18, 25)], "w", both=False)
        return a
    # the show pose: the wing cases up, the hind wings spread
    a.legs([[(40, 18), (47, 12), (48, 7), (50, 5)], [(42, 36), (50, 46), (50, 52), (52, 54)],
            [(39, 44), (45, 54), (44, 59), (46, 61)]], "K", 0, 0.8)
    wing = [(0, 0), (7, 5), (10, 16), (8, 27), (1, 33), (-6, 29), (-7, 16)]
    at, deg, s = (37, 25), 43, 0.98
    ws = a.pair(turn(wing, at, deg, s), "s", bulge=0.4)
    for m in ws:
        a.rim(m, "S", 1.0, lambda x, y: y > 38)
    for q in ([(0, 0), (4, 10), (4, 22)], [(0, 0), (0, 14), (-1, 28)], [(-1, 6), (-4, 18)], [(4, 12), (0, 18)]):
        a.line(turn(q, at, deg, s), "S")
    a.line([(36, 8), (41, 3), (45, 2)], "K", out="o")
    a.dots([(45, 2), (46, 3), (45, 3)], "Y")
    a.body([(32, 5), (37, 6), (40, 10), (39, 14), (32, 15)], "Kkk")
    ab = a.body([(32, 18), (39, 19), (43, 28), (43, 40), (38, 50), (32, 53)], "Kkk", bulge=0.8)
    for y in (30, 35, 40, 45):
        a.line([(32, y + 1), (37, y), (42, y - 1)], "K", clip=ab)
    case = [(-1, 0), (8, 1), (14, 8), (15, 17), (11, 26), (4, 32), (-1, 34)]
    at, deg, s = (39, 23), 108, 0.70
    a.pair(turn(case, at, deg, s), "HRrd", bulge=1.1, cuts=(0.985, 0.66, 0.2))
    for c in ((8.5, 9, 3.4, 3.4), (4.2, 18.5, 4.2, 4.2), (8.2, 26, 3, 3)):
        cx, cy = turn([(c[0], c[1])], at, deg, s)[0]
        a.mark(ell(cx, cy, c[2] * 0.85, c[3] * 0.85), "k")
    a.body([(32, 10), (39, 10.5), (44, 14), (45, 19), (39, 22), (32, 22)], "Kkk", bulge=0.7)
    a.mark([(39, 11), (43.5, 13.5), (45, 18.5), (41.5, 17), (39.5, 14)], "w")
    a.dots([(35, 8), (36, 8), (35, 9)], "w")
    return a


def big_peacock(f):
    a = Art()
    s = (0.70, 0.62, 1.0)[f]

    def X(pts):
        return [(32 + (p[0] - 32) * s, p[1]) + tuple(p[2:]) for p in pts]
    hind = X([(33, 30, 1), (46, 29), (54, 31.4), (60, 37), (60, 43), (58.6, 47), (61, 52, 1), (54.6, 52.6), (48, 57.6), (40, 58), (34, 51, 1)])
    fore = X([(33, 24, 1), (41, 17), (50, 11), (57, 8.5), (61.8, 11), (62, 16.6), (58.6, 21.6), (57, 27), (57.6, 34.6), (47, 36.4),
              (33, 34, 1)])
    r, l = a.pair(hind, "Rrd", bulge=0.25, cuts=(0.9, 0.42))
    m = r | l
    a.rim(m, "g", 3.2, lambda x, y: y > 37)
    a.mark(X([(33, 28), (40, 31), (42, 41), (40, 51), (34, 51)]), "g", m)
    a.line(X([(41, 36), (44, 46), (47, 52)]), "R", clip=m)
    a.rim(m, "k", 1.0, lambda x, y: y > 34)
    a.mark(X(ell(51.5, 41, 7.0, 6.8)), "G", m)
    a.mark(X(ell(51.5, 41, 5.4, 5.4)), "k", m)
    a.mark(X(ell(51.8, 40.8, 3.8, 3.6)), "B", m)
    a.mark(X(ell(51.2, 39.6, 2.2, 1.6)), "b", m)
    r, l = a.pair(fore, "Rrd", bulge=0.22, cuts=(0.9, 0.42))
    m = r | l
    for q, c in (([(37, 27), (46, 24), (57, 24)], "d"), ([(37, 29), (46, 29.5), (57, 31)], "d"), ([(37, 31), (47, 34)], "d"),
                 ([(40, 24.5), (47, 22)], "R"), ([(43, 27), (52, 26.4)], "R"), ([(43, 31), (52, 32.4)], "R")):
        a.line(X(q), c, clip=m)
    a.rim(m, "g", 2.7, lambda x, y: x > 32 + 25 * s and y > 21)
    a.rim(m, "k", 1.0, lambda x, y: x > 32 + 22 * s)
    # the front edge: dark with yellow strokes, a black patch, then the eyespot
    a.rim(m, "k", 2.3, lambda x, y: y < 25 and x < 32 + 18 * s)
    a.mark(X([(42, 15), (48, 11), (50, 14), (49, 20), (45, 21)]), "k", m)
    a.mark(X([(49, 10), (53, 8), (53, 14), (54, 20), (50, 23), (49.5, 17)]), "y", m)
    a.mark(X(ell(56.4, 15.4, 4.9, 6.2)), "k", m)
    a.mark(X(ell(57.0, 14.8, 3.8, 4.8)), "B", m)
    a.mark(X(ell(56.0, 16.0, 2.3, 3.0)), "d", m)
    a.mark(X([(56, 9), (60, 11), (59, 13.6), (56.4, 12)]), "b", m)
    a.mark(X([(59.4, 15), (61, 14), (60.6, 19), (58.4, 20)]), "y", m)
    for x, y in ((38, 20), (40, 18), (41, 17)):
        a.dots([(int(32 + (x - 32) * s), y)], "y")
    for x, y in ((55, 24), (54, 28), (54, 32)):
        q = int(32 + (x - 32) * s)
        a.dots([(q, y), (q, y + 1)], "w")
    # body and clubbed antennae
    dx = (0, 1, 2)[f]
    a.line([(33, 17), (36 + dx, 10), (41 + dx, 3)], "k", smooth=True)
    a.dots([(41 + dx, 3), (42 + dx, 2), (41 + dx, 2), (42 + dx, 3)], "k")
    a.dots([(42 + dx, 2)], "y")
    a.body([(32, 32), (34.5, 34), (34.6, 42), (33.6, 50), (32, 52)], "gk")
    for y in (38, 42, 46):
        a.line([(32, y), (34, y - 1)], "k")
    a.body([(32, 20), (34.8, 21.5), (35.6, 27), (34.6, 32), (32, 34)], "Ggk", bulge=0.9, cuts=(0.95, 0.62))
    a.body([(32, 16), (34.6, 17), (34.6, 20), (32, 21)], "gk")
    a.dots([(34, 17)], "o")
    return a


def big_grasshopper(f):
    a = Art()
    leap = f == 2
    if leap:
        fl = [[(37, 20), (44, 12), (49, 6), (51, 3)], [(37, 26), (47, 23), (53, 17), (55, 15)]]
        hip, knee, foot, toe = (37, 30), (50, 42), (45, 57), (47, 61)
    else:
        fl = [[(37, 19), (45, 15), (49, 9), (51, 7)], [(37, 26), (47, 27), (52, 32), (54, 34)]]
        hip, knee, foot, toe = (37, 31), (52, 44 - f * 2), (57, 58 - f), (60, 60 - f)
    a.legs(fl, "g", 1 if f == 1 else 0, None)
    a.line([(33.6, 8), (38, 3), (42 + (f == 1), 1.5 + (f == 1))], "t", smooth=True, out="o")
    a.line([knee, foot, toe], "t", smooth=False, out="o")
    if leap:                                                     # the short front wings lift (the hind wings are stubs)
        w = [(0, 0), (4, 4), (5, 12), (3, 20), (0, 21), (-2, 10)]
        a.pair(turn(w, (36, 26), 70, 0.8), "Ttb", bulge=0.6)
    # the abdomen
    a.body([(32, 30), (37, 32), (37.6, 42), (35.4, 53), (32, 58)], "HGgd", bulge=1.1)
    for y in range(35, 56, 4):
        a.line([(32, y + 1), (35, y), (38, y - 1)], "d", clip=a.mask(a.half([(32, 31), (36, 32), (36.6, 42), (34.6, 53), (32, 57)])))
    if not leap:
        m = a.body([(32, 27), (36.5, 28), (38, 36), (36.5, 45), (33.5, 50), (32, 47)], "Ttb", bulge=0.8)
        a.line([(32, 28), (32, 47)], "b", both=False)
        a.line([(35, 30), (36, 38), (34, 47)], "b", clip=m)
        a.dots([(33, 34), (33, 35), (34, 41), (33, 42)], "k")
    # the jumping legs: a thick thigh with a herring-bone pattern and a dark knee
    dx, dy = knee[0] - hip[0], knee[1] - hip[1]
    L = math.hypot(dx, dy)
    ux, uy = dx / L, dy / L
    th = [(hip[0] + ux * t * L - uy * q, hip[1] + uy * t * L + ux * q) for t, q in
          ((0, -1.4), (0.2, -3.4), (0.45, -3.2), (0.75, -1.7), (1.02, -1.5), (1.02, 1.4), (0.75, 1.4), (0.45, 2.6), (0.2, 2.4), (0, 1.4))]
    a.pair(th, "HGgd", bulge=1.2)
    for t in (0.2, 0.34, 0.48, 0.62):
        x, y = hip[0] + ux * t * L, hip[1] + uy * t * L
        a.dots([(int(x), int(y)), (int(x + 1), int(y))], "d")
    a.mark(ell(knee[0], knee[1], 2.0), "k", a.mask(th) | a.mask(th)[:, ::-1])
    # saddle (pronotum) with its two pale keels, head, eyes
    m = a.body([(32, 15), (37, 16), (37, 21), (39, 29), (35, 31), (32, 32)], "HGgd", bulge=0.8)
    a.mark([(32, 15), (34, 16), (33.6, 22), (35, 31), (29, 31), (30.4, 22), (30, 16)], "t", m)
    a.line([(34.6, 16), (34, 22), (35.6, 30)], "w", clip=m)
    a.dots([(31, y) for y in range(17, 31)], "b", both=False)
    m = a.body([(32, 5), (35, 7), (37.6, 12), (37, 16), (32, 17)], "HGgd")
    a.mark([(32, 6), (33.4, 8), (34, 16), (30, 16), (30.6, 8)], "t", m)
    a.pair(ell(36.6, 11.4, 1.6, 2.3, -20), "k")
    a.dots([(36, 10)], "T")
    return a


def fuzz(a, m, every=5, phase=0):
    """Hair tufts: a pixel out of the outline of a furry part here and there (even, not random)."""
    ys, xs = np.nonzero(m)
    cy, cx = ys.mean(), xs.mean()
    edge = [(math.atan2(y - cy, x - cx), x, y) for y, x in zip(ys, xs)
            if not (m[max(0, y-1)][x] and m[min(a.h-1, y+1)][x] and m[y][max(0, x-1)] and m[y][min(a.w-1, x+1)])]
    edge.sort()
    add = np.zeros_like(m)
    for i, (t, x, y) in enumerate(edge):
        if i % every == phase:
            nx, ny = x + int(round(math.cos(t) * 1.1)), y + int(round(math.sin(t) * 1.1))
            if 0 < nx < a.w - 1 and 0 < ny < a.h - 1:
                add[ny, nx] = True
    return m | add


def big_bumblebee(f):
    a = Art()
    a.legs([[(40, 17), (48, 12), (51, 7), (53, 5)], [(43, 25), (52, 27), (56, 33), (58, 35)],
            [(42, 34), (51, 42), (53, 51), (55, 56)]], "K", 1 if f == 1 else 0, 0.8)
    if f < 2:                                     # the pollen basket on the hind shin
        dy = f * 2
        a.part(ell(52.4, 47 - dy, 2.2, 3.6, -8), "p")
        a.part(a.mir(ell(52.4, 47 + dy, 2.2, 3.6, -8)), "p")
    a.line([(34, 7), (40, 6), (44, 2 + (f == 1))], "K", smooth=False, out="o")
    a.body([(32, 4), (36, 5), (38, 9), (36, 13), (32, 14)], "Kkk")
    a.pair(ell(36.8, 8.6, 1.5, 2.8, -12), "k")
    ab = a.half([(32, 29), (41, 30), (47.5, 37), (47.5, 47), (42, 56), (32, 61)])
    m = fuzz(a, a.mask(ab))
    a.part(m, "hKkk", bulge=1.0, cuts=(0.97, 0.8, 0.3))
    def band(y0, y1, ramp, sag):
        q = a.mask([(12, y0 - sag), (32, y0 + sag), (52, y0 - sag), (52, y1 - sag), (32, y1 + sag), (12, y1 - sag)])
        t = Art()
        t.shade(m, ramp, 1.0)
        for y, x in zip(*np.nonzero(q & m)):
            a.p[y][x] = t.p[y][x]
    band(35.5, 41, "Yyu", 1.2)
    band(51, 64, "Wwv", 1.2)
    th = fuzz(a, a.mask(a.half([(32, 11), (40, 13), (45, 20), (44, 28), (38, 33), (32, 34)])))
    m = a.part(th, "hKkk", bulge=1.0, cuts=(0.97, 0.8, 0.3))
    band(9, 17.6, "Yyu", -0.6)
    a.mark(ell(32, 25, 4.4, 4.0), "k", m)
    # wings: smoky, over the back at rest, out to the sides in the show pose
    fw = [(0, 0), (5, 6), (8, 17), (6, 28), (1, 31), (-4, 24), (-3, 10)]
    hw = [(0, 0), (4, 5), (5, 14), (2, 21), (-2, 18), (-2, 7)]
    for shape, at, deg in (((hw, (41, 27), 34), (fw, (42, 22), 44)) if f == 0 else ((hw, (41, 27), 38), (fw, (42, 22), 49)) if f == 1
                           else ((hw, (43, 27), 74), (fw, (43, 21), 102))):
        s = 0.78 if f < 2 else 0.62
        for w in a.pair(turn(shape, at, deg, s, 0.78), "s", bulge=0.3):
            a.rim(w, "S", 1.0, lambda x, y: True)
        for q in ([(0, 0), (3, 10), (3, 20)], [(0, 0), (-1, 12), (0, 24)], [(3, 13), (0, 17)]):
            if shape is fw:
                a.line(turn(q, at, deg, s), "S")
    return a


def big_hoverfly(f):
    a = Art()
    a.legs([[(38, 20), (45, 14), (48, 9), (50, 7)], [(40, 26), (49, 38), (54, 44), (56, 45)],
            [(38, 32), (45, 45), (49, 55), (51, 59)]], "y", 1 if f == 1 else 0, None, foot="u")
    fw = [(0, 0), (5, 5), (8, 14), (7, 25), (2, 30), (-3, 24), (-4, 12), (-2, 3)]
    deg = (62, 70, 112)[f]
    s = (0.80, 0.74, 0.76)[f]
    for w in a.pair(turn(fw, (40, 23), deg, s, 1.0), "s", bulge=0.3):
        a.rim(w, "S", 1.0, lambda x, y: True)
    for q in ([(0, 0), (4, 12), (4, 26)], [(0, 0), (0, 13), (1, 27)]):
        a.line(turn(q, (40, 23), deg, s), "S")
    for q in ([(5.6, 14), (6, 19)],):
        a.line(turn(q, (40, 23), deg, s), "u")
    a.dots([(41, 31), (42, 32), (42, 31)], "Y")                       # the halteres
    m = a.body([(32, 32), (38, 33), (41.6, 40), (41, 50), (37, 58), (32, 61)], "Yyyu", bulge=0.7, cuts=(0.88, 0.6, 0.35))
    # each segment: a thin "moustache" and a thick band
    for y0, y1, thin in ((33, 35, None), (40.2, 43.0, 38), (48.2, 50.8, 46), (55, 57, 53.4)):
        a.mark([(18, y0), (32, y0 + 1), (46, y0), (46, y1), (32, y1 + 1.4), (18, y1)], "k", m, smooth=False)
        if thin:
            a.line([(32.5, thin + 0.6), (36, thin + 0.2), (40, thin - 0.8)], "k", clip=m, smooth=False)
    m = a.body([(32, 14.5), (37, 15), (41.6, 19), (42.6, 24), (39.6, 29.6), (32, 32)], "Ggn", bulge=1.1, cuts=(0.86, 0.4))
    a.line([(34, 17), (34, 28)], "n", clip=m)
    a.line([(37, 17), (38, 28)], "n", clip=m)
    a.dots([(31, y) for y in range(18, 27)], "n", both=False)
    a.body([(32, 28.6), (37.6, 29), (36, 32.6), (32, 33.6)], "Yyu", bulge=0.9)
    a.body([(32, 6), (36, 6.6), (37, 14), (32, 16)], "Yyu")
    a.line([(33, 6), (34, 3), (36, 2)], "u", out="o", smooth=False)
    a.pair([(33, 7), (37, 4.6), (42, 7.4), (43, 12), (39, 15.6), (34.6, 14)], "Rrrd", bulge=1.2)
    a.dots([(24, 7), (25, 7), (24, 8), (37, 7), (38, 7)], "w", both=False)
    a.dots([(31, 10), (32, 10), (31, 11), (32, 11)], "y", both=False)
    return a


def big_burnet(f):
    a = Art()
    a.legs([[(36, 19), (44, 15), (48, 11), (50, 9)], [(38, 24), (49, 24), (54, 28), (56, 30)]] +
           ([[(37, 28), (46, 40), (48, 50), (50, 53)]] if f == 2 else []), "K", 1 if f == 1 else 0)
    dx = f == 1
    q = [(34, 12), (37, 7), (42, 3.4), (47 + dx, 3), (50 + dx, 5)]
    m = a.stroke(q, 0, True) | a.stroke(q[2:], 1.0, True)
    a.part(m | m[:, ::-1], "k")
    a.line(q[1:4], "H", smooth=True)
    fw = [(0, 0), (5, 3), (8.4, 12), (10.4, 26), (8.6, 36), (3, 39), (-3.6, 34), (-5, 20), (-3.4, 6)]
    spots = [(0.6, 9.4, 1.5, 2.6), (4.6, 7.6, 1.5, 3.0), (-1.0, 18.8, 2.1, 2.5), (5.8, 16.6, 1.9, 2.4), (0.2, 27.4, 2.3, 2.7),
             (6.4, 26.4, 2.1, 2.9)]
    if f == 2:
        hw = [(0, 0), (6, 4), (9, 14), (7, 24), (1, 28), (-5, 23), (-6, 11)]
        at, deg, s = (36, 27), 47, 0.98
        for m in a.pair(turn(hw, at, deg, s), "PRrd", bulge=0.5, cuts=(0.985, 0.8, 0.45)):
            a.rim(m, "k", 1.5, lambda x, y: x > 42 and y > 33)
        for q in ([(1, 4), (3, 22)], [(-1, 6), (-2, 20)]):
            a.line(turn(q, at, deg, s), "d")
        a.body([(32, 26), (37, 28), (38, 38), (36, 49), (32, 55)], "HKkk", bulge=0.9, cuts=(0.97, 0.75, 0.3))
        for y in (34, 38.5, 43, 47.5):
            a.line([(32, y + 1), (35, y + 0.4), (38, y - 1)], "o", clip=a.mask(a.half([(32, 26), (37, 28), (38, 38), (36, 49), (32, 55)])))
        at, deg, s = (36, 21), 87, 0.66
    else:
        at, deg, s = (37.0, 20), (4, 9)[f], 1.0
    for m in a.pair(turn(fw, at, deg, s), "gKkk", bulge=0.55, cuts=(0.92, 0.66, 0.2)):
        pass
    if f < 2:
        for x, y in ((21, 26), (20, 28), (19, 31), (44, 26), (45, 29)):
            a.dots([(x, y), (x, y + 1)], "H", both=False)
    for x, y, rx, ry in spots:
        c = turn([(x, y)], at, deg, s)[0]
        k = 1.0 if f < 2 else 0.66
        a.mark(ell(c[0], c[1], rx * k, ry * k, -deg), "r")
        for side in (0, 1):
            X, Y = int(c[0] if not side else 64 - c[0]), int(c[1])
            for dx_, dy_ in ((-1, -1), (0, -1), (-1, 0), (0, 0)):
                if a.p[Y + dy_][X + dx_] == "r":
                    a.p[Y + dy_][X + dx_] = "R"
            if a.p[Y - 1][X - 1] == "R":
                a.p[Y - 1][X - 1] = "P"
    a.body([(32, 14), (37, 15.5), (38.4, 21), (36, 27), (32, 29)], "HKkk", bulge=1.1, cuts=(0.96, 0.7, 0.3))
    a.line([(33, 17), (33.6, 22), (33, 27)], "K")
    a.body([(32, 9.4), (35.4, 10.4), (36, 13.6), (32, 15.4)], "Kkk")
    a.dots([(35, 11), (35, 12)], "H")
    return a


def big_froghopper(f):
    a = Art()
    jump = f == 2
    hind = [(40, 42), (51, 45), (53, 54), (56, 58)] if not jump else [(38, 40), (46, 46), (50, 56), (53, 61)]
    a.legs([[(43, 16), (51, 11), (54, 7), (56, 5)], [(47, 27), (55, 26), (58, 31), (60, 33)], hind], "T", 1 if f == 1 else 0, 0.8)
    a.line([(36, 6), (37, 4), (38, 3 + (f == 1))], "o", smooth=False)
    if jump:
        w = [(0, 0), (6, 4), (9, 14), (8, 25), (2, 30), (-5, 26), (-6, 12)]
        for m in a.pair(turn(w, (38, 27), 50, 0.92), "s", bulge=0.3):
            a.rim(m, "S", 1.0, lambda x, y: x > 40)
        for q in ([(0, 0), (4, 12), (5, 26)], [(0, 0), (0, 14), (0, 28)], [(-1, 8), (-3, 22)]):
            a.line(turn(q, (38, 27), 50, 0.92), "S")
        ab = [(32, 24), (39, 26), (41, 34), (38, 45), (32, 52)]
        m = a.body(ab, "Ttdk", bulge=0.8)
        for y in (34, 38, 42, 46):
            a.line([(32, y + 1), (37, y), (42, y - 1.4)], "k", clip=m)
        wing = [(-2, 0), (6, 0), (11, 7), (12, 17), (8, 27), (2, 34), (-1, 34)]
        at, deg, s = (38, 24), 84, 0.68
        masks = a.pair(turn(wing, at, deg, s), "Ttd", bulge=0.7)
        loc = lambda q: turn(q, at, deg, s)
    else:
        m = a.body([(32, 21), (44, 21), (49.6, 27), (50, 35), (45.6, 46), (38.6, 56), (34.6, 61.6), (32, 60)], "Ttdd", bulge=0.95,
                   cuts=(0.86, 0.5, 0.1))
        masks = (m,)
        loc = lambda q: [(32 + p[0], 23 + p[1]) for p in q]
    m = masks[0] if len(masks) == 1 else masks[0] | masks[1]
    # the pattern: pale patches on the outer edge, dark bands between them
    a.mark(loc([(20, 9), (13, 8.6), (4, 5), (0, 9), (2, 14), (10, 17.4), (20, 17)]), "d", m)
    a.mark(loc([(20, 11.4), (13, 11), (5, 7), (3, 10.4), (9, 14.6), (20, 14.4)]), "k", m)
    a.mark(loc([(20, 1), (15.4, 3), (13, 6.4), (15, 9), (20, 9.4)]), "c", m)
    a.mark(loc([(20, 16), (13.6, 17), (10, 20.6), (11, 24), (18, 24)]), "c", m)
    a.mark(loc([(16, 25), (8, 24), (2, 20), (0, 25), (4, 31), (12, 32)]), "d", m)
    a.mark(loc([(16, 26.4), (8, 25.6), (4, 23.6), (4, 27), (8, 30)]), "k", m)
    if not jump:
        for x, y in ((35, 42), (36, 42), (36, 43), (41, 26), (42, 26), (40, 41), (41, 41), (43, 25)):
            a.dots([(x, y)], "d")
        for x, y in ((17, 27), (16, 28), (18, 42)):
            a.dots([(x, y)], "w", both=False)
        a.dots([(31, y) for y in range(34, 60)], "o", both=False)
        a.dots([(32, y) for y in range(36, 58)], "T", both=False)
    a.body([(32, 23), (38, 24), (35, 31), (32, 35.6, 1)], "Ttd", bulge=0.8, inner="k")
    a.dots([(33, 26), (33, 27)], "d")
    pm = a.body([(32, 12), (42, 13), (47.4, 19), (45.6, 23.4), (38, 24.6), (32, 26.4)], "cTtd", bulge=0.75, inner="k", cuts=(0.97, 0.74, 0.36))
    for x, y in ((35, 18), (36, 18), (36, 19), (40, 16), (41, 16), (43, 20), (44, 20), (39, 21), (40, 21), (34, 22)):
        a.dots([(x, y)], "d")
    a.body([(32, 6), (37, 7), (41.6, 10.6), (43.4, 14), (37, 14), (32, 15.4)], "cTtd", bulge=0.8, inner="k", cuts=(0.97, 0.74, 0.36))
    a.dots([(34, 9), (35, 9), (34, 10), (37, 12), (38, 12)], "d")
    a.pair(ell(42.6, 12.4, 2.0, 2.4, 20), "ek")
    a.dots([(20, 11), (42, 11)], "w", both=False)
    a.dots([(33, 12)], "e")
    return a


def big_chafer(f):
    a = Art()
    k, cy = (1.0, 32) if f < 2 else (0.80, 28)

    def Q(pts):
        return [(32 + (p[0] - 32) * k, cy + (p[1] - cy) * k) + tuple(p[2:]) for p in pts]
    a.legs([Q(q) for q in ([(43, 20), (52, 15), (54, 8), (56, 5)], [(48, 34), (56, 35), (59, 42), (60, 45)],
                           [(44, 46), (53, 50), (54, 57), (56, 59)])], "g", 1 if f == 1 else 0, 1.0, foot="C")
    for x, y in Q([(54.6, 11.5), (59, 39), (54.8, 54)]) if f < 1 else ():
        a.dots([(int(x), int(y))], "C")
    if f == 2:                                     # chafers fly with the cases shut: the wings come out below them
        w = [(0, 0), (6, 5), (9, 15), (8, 26), (3, 32), (-5, 28), (-7, 14)]
        at, deg, s = (43, 31), 33, 0.94
        for m in a.pair(turn(w, at, deg, s), "s", bulge=0.3):
            a.rim(m, "S", 1.0, lambda x, y: True)
        for q in ([(0, 0), (5, 12), (6, 25)], [(0, 0), (1, 14), (2, 29)], [(-1, 8), (-3, 24)]):
            a.line(turn(q, at, deg, s), "S")
        a.line(turn([(0, 0), (6, 6), (9, 15), (9, 20)], at, deg, s), "c")
    ant = Q([(36, 9), (40, 7 + (f == 1)), (43, 5 + (f == 1))])
    a.line(ant, "C", out="o", smooth=False)
    a.pair(ell(ant[2][0] + 0.4, ant[2][1], 2.4, 1.7, -35), "cC")
    a.body(Q([(32, 4.6), (36.6, 5), (37.6, 11), (36, 14), (32, 14)]), "Ggd")
    a.pair(ell(*Q([(37.6, 10.6)])[0], 1.3, 1.7), "k")
    a.body(Q([(32, 54), (39, 55), (36, 61), (32, 62.4)]), "Ggd")
    m = a.body(Q([(32, 29), (45, 28.6), (50.4, 31.4), (51, 37), (49.4, 43), (49.6, 50), (46, 56.6), (39, 59), (32, 59)]), "HGgd",
               bulge=0.95, cuts=(0.975, 0.72, 0.26))
    a.line(Q([(45, 32), (45, 44), (42, 55)]), "d", clip=m)
    a.line(Q([(38, 42), (37.4, 50), (37, 56)]), "d", clip=m)
    x0, x1 = 31, 32
    for y in range(int(cy + (40 - cy) * k), int(cy + (59.6 - cy) * k)):
        a.dots([(x0, y)], "o", both=False), a.dots([(x1, y)], "G", both=False)
    for q in ([(47, 41), (49, 40.4)], [(43, 45), (46, 44.4), (48, 45.4)], [(45, 50), (48, 49.4)], [(39.6, 47), (41, 46.6)],
              [(41, 53), (44, 52.6)], [(35, 52), (36, 51.4)], [(34.4, 46), (35.4, 45.6)]):
        a.line(Q(q), "w", clip=m, smooth=False)
    a.body(Q([(32, 29), (37, 30), (34.4, 38), (32, 43, 1)]), "HGgd", bulge=0.8, cuts=(0.97, 0.7, 0.3))
    m = a.body(Q([(32, 11), (37, 11.6), (43, 16), (47, 23), (47.6, 28.4), (40, 29.6), (36, 31.4), (32, 31.4)]), "HGgd",
               bulge=0.95, cuts=(0.97, 0.70, 0.26))
    a.line(Q([(38, 13.4), (43.4, 18), (46.4, 26)]), "d", clip=m)
    if f < 2:
        a.dots([(21, 33), (20, 34), (19, 35), (19, 36), (24, 18), (23, 19), (22, 20)], "w", both=False)
    else:
        a.dots([(22, 30), (21, 31), (26, 18), (25, 19)], "w", both=False)
    return a


def big_dragonfly(f):
    a = Art()
    fd, hd = ((98, 77), (92, 84), (121, 58))[f]
    a.legs([[(35, 14), (40, 9), (42, 4), (43, 2)], [(36, 16), (43, 12), (47, 8), (49, 6)]], "k", 1 if f == 1 else 0, amp=1)
    fw = [(0, 0), (3, 3), (4.6, 13), (4.4, 24), (1.4, 28.4), (-3.8, 25), (-5.6, 14), (-3, 3)]
    hw = [(0, 0), (2.6, 3), (3.8, 13), (3.6, 24), (0.4, 27.6), (-5.6, 23), (-9.4, 12), (-8, 3), (-3, -1)]
    for shape, at, deg, s in ((hw, (35, 27), hd, 0.94), (fw, (35, 18), fd, 0.92)):
        for m in a.pair(turn(shape, at, deg, s), "ws", bulge=0.25, cuts=(0.80,)):
            a.rim(m, "S", 1.0, lambda x, y: True)
        if shape is hw:
            vs = ([(0, 1), (1.4, 12), (1.6, 23)], [(-1, 2), (-2.2, 12), (-1.4, 23)], [(-3, 2), (-5.6, 10), (-4.6, 18)])
        else:
            vs = ([(0, 1), (1.6, 12), (2, 24)], [(-0.6, 3), (-1.4, 14), (-0.6, 24)])
        for q in vs:
            a.line(turn(q, at, deg, s), "S")
        a.line(turn([(2, 2), (3.4, 12), (3.4, 22)], at, deg, s), "y")
        a.line(turn([(3.3, 17), (3.2, 21)], at, deg, s), "n")
    a.pair([(32.6, 57), (34.6, 58), (35, 62), (33.6, 62)], "k", smooth=False)
    m = a.body([(32, 28), (37, 30), (35.4, 35), (35.4, 42), (36.4, 50), (35.8, 57), (32, 59)], "Bbbu", bulge=0.9,
               cuts=(0.90, 0.6, 0.38))
    for y in range(32, 59):                        # the dark line down the back, wider at every joint
        seg = (y - 32) % 5
        a.dots([(32, y)] + ([(33, y)] if seg == 4 else []), "k")
        if seg == 4 and y < 57:
            a.dots([(34, y)], "u")
    m = a.body([(32, 12.6), (36, 13.4), (38.4, 18), (38.2, 24), (36, 29), (32, 31)], "Gggd", bulge=1.0, cuts=(0.88, 0.5, 0.32))
    a.dots([(31, y) for y in range(15, 31)], "d", both=False)
    a.body([(32, 4), (35, 4.4), (36, 8), (32, 10)], "Gg")
    a.pair([(32.6, 8), (35, 4.8), (39.4, 5.6), (41, 9), (38.6, 12.4), (34, 12.8)], "Bbdd", bulge=1.1, cuts=(0.93, 0.6, 0.2))
    a.dots([(25, 6), (26, 6), (25, 7), (37, 6)], "w", both=False)
    return a


def big_skater(f):
    a = Art()
    if f == 2:
        L = [[(34, 20), (42, 13), (39, 6), (40, 3)], [(35, 30), (47, 33), (58, 45), (61, 51)], [(35, 34), (41, 46), (50, 58), (52, 62)]]
    else:
        L = [[(34, 20), (42, 18), (41, 11), (42, 8)], [(35, 30), (47, 26), (58, 13), (61, 9)], [(35, 34), (45, 43), (56, 56), (61, 59)]]
    a.legs(L, "K", 1 if f == 1 else 0, 0.75, foot="t")
    a.line([(33, 11), (36, 6), (40, 3), (45 + (f == 1), 3 + (f == 1))] if f < 2 else [(33, 11), (35, 5), (37, 2), (45, 1.5)], "t",
           out="o", smooth=False)
    if f == 2:
        w = [(0, 0), (4, 4), (5.4, 13), (4, 23), (0, 26), (-3, 20), (-3, 8)]
        at, deg, s = (34, 26), 30, 1.0
        for m in a.pair(turn(w, at, deg, s), "s", bulge=0.3):
            a.rim(m, "S", 1.0, lambda x, y: True)
        a.line(turn([(0, 0), (1.4, 12), (1, 23)], at, deg, s), "S")
    m = a.body([(32, 14), (35.4, 17), (37.2, 24), (37, 34), (35.6, 46), (34.4, 55), (32, 57)], "tKkk", bulge=1.0, cuts=(0.9, 0.62, 0.2))
    a.rim(m, "s", 1.0, lambda x, y: 26 < y < 52)
    for y in range(30, 52, 4):
        a.dots([(35, y), (36, y)], "k")
    if f < 2:
        w = a.body([(32, 30), (35, 32), (34.6, 44), (32.6, 52), (32, 52)], "Kkk", bulge=0.8, out=None)
        a.line([(33, 34), (34, 42), (32.6, 50)], "t", clip=w)
    else:
        for y in (37, 41, 45, 49):
            a.line([(32, y + 1), (34, y)], "o", smooth=False)
    m = a.body([(32, 15), (35, 17.4), (36, 25), (34, 31), (32, 33)], "tKkk", bulge=1.0, cuts=(0.86, 0.6, 0.2))
    a.dots([(31, y) for y in range(18, 31)], "c", both=False)
    a.body([(32, 8.6), (34, 9.4), (34.6, 14), (32, 16)], "tKk")
    a.pair(ell(35.6, 12.6, 1.8, 2.1), "e")
    a.dots([(28, 12), (35, 12)], "w", both=False)
    return a


def big_cricket(f):
    a = Art()
    st = 1 if f == 1 else 0
    a.legs([[(37, 16), (45, 13), (49, 7), (50, 5)], [(38, 22), (48, 22), (53, 29), (54, 32)]], "g", st)
    hip, knee, foot, toe = (37, 31), (51, 43 - f % 2), (54, 57 - f % 2), (56, 60 - f % 2)
    if f == 2:
        knee, foot, toe = (54, 38), (57, 52), (59, 55)
    a.line([knee, foot, toe], "g", smooth=False, out="o")
    def thigh():
        th = [(0, -1.2), (0.16, -2.9), (0.4, -2.5), (0.7, -1.2), (1.03, -1.1), (1.03, 1.1), (0.7, 1.1), (0.4, 1.9), (0.16, 2.1), (0, 1.2)]
        dx, dy = knee[0] - hip[0], knee[1] - hip[1]
        L = math.hypot(dx, dy)
        a.pair([(hip[0] + dx * t - dy / L * q, hip[1] + dy * t + dx / L * q) for t, q in th], "HGgd", bulge=1.2)
        a.dots([(int(knee[0]), int(knee[1]))], "b")

    ab = [(32, 26), (37, 28), (37, 40), (35, 50), (32, 55)]
    wing = [(-3.4, 0), (3, 1), (6, 8), (6.6, 20), (4, 32), (-1, 39.6), (-4, 34), (-4, 14)]
    if f == 2:                                      # the song: the thighs under the wings
        thigh()
        # the song: the wings lifted apart, one rubbing on the other
        m = a.body(ab, "HGgd", bulge=0.9)
        a.mark([(32, 26), (34.4, 30), (34, 44), (32, 54), (30, 44), (29.6, 30)], "b", m)
        for y in (34, 38, 42, 46, 50):
            a.line([(32, y + 1), (35, y), (38, y - 1)], "d", clip=m)
        a.pair([(32.6, 53), (34, 53), (35, 58), (33.6, 58)], "t", smooth=False)
        at, deg = (36, 23), 26
        hw = turn([(-2, 0), (2, 4), (4, 14), (3, 26), (-1, 32), (-6, 26), (-6, 12)], (35, 25), 15, 0.95)
        for m in a.pair(hw, "s", bulge=0.3):
            a.rim(m, "S", 1.0, lambda x, y: True)
    else:
        at, deg = (35.4, 22), 0
    ms = a.pair(turn(wing, at, deg), "HGgd", bulge=0.7, cuts=(0.985, 0.74, 0.24)) if f == 2 else \
        (a.body([(32, 21), (37.6, 22), (41, 29), (41.4, 41), (38.6, 53), (34, 61), (32, 61.6)], "HGgd", bulge=0.8, cuts=(0.985, 0.74, 0.22)),)
    m = ms[0] if len(ms) == 1 else ms[0] | ms[1]
    for q in ([(1, 3), (2, 16), (0, 34)], [(3, 4), (4.6, 16), (3, 28)]):
        a.line(turn(q, at, deg), "d", clip=m)
    for y0 in (10, 15, 20, 25):
        a.line(turn([(2.4, y0), (4.4, y0 + 2)], at, deg), "d", clip=m)
    if f < 2:
        a.mark([(32, 21), (35.6, 22), (35.4, 30), (33.6, 42), (32, 54), (30.4, 42), (28.6, 30), (28.4, 22)], "b", m)
        a.dots([(31, y) for y in range(26, 61)], "B", both=False)
        a.dots([(33, 27), (34, 27), (33, 31)], "t")
    else:
        a.mark(turn([(-3, 0), (1.6, 1), (1.4, 8), (-1.6, 12), (-4, 6)], at, deg), "b", m)
        a.line(turn([(-2, 6), (1, 5)], at, deg), "t", clip=m)
    if f < 2:
        thigh()
    m = a.body([(32, 13), (37, 14), (39, 19), (37.6, 24.6), (32, 27)], "HGgd", bulge=0.9)
    a.mark([(32, 12), (33.8, 13), (34.4, 20), (35.4, 26), (28.6, 26), (29.6, 20), (30.2, 13)], "b", m)
    a.dots([(31, y) for y in range(15, 26)], "B", both=False)
    m = a.body([(32, 5), (35.6, 6.4), (37.4, 11), (36, 14.4), (32, 15)], "HGgd")
    a.mark([(32, 5), (33, 7), (33.8, 14), (30.2, 14), (31, 7)], "b", m)
    a.pair(ell(36.6, 9.6, 1.4, 1.9), "B")
    a.dots([(36, 8)], "t")
    # the threads: longer than the whole insect
    d = (0, 1.4, 0)[f]
    q = [(34, 5.6), (38, 2.4), (46, 1.4 + d / 2), (54, 5 + d), (59 + d, 14), (61.4, 28), (60.6, 42), (58 + d, 52)] if f < 2 else \
        [(34, 5.6), (38, 2.4), (46, 1.4), (54, 3.4), (59, 9), (61.4, 18), (62.4, 28), (61, 38)]
    a.line(q, "B", smooth=True)
    return a


def big_glowworm(f):
    a = Art()
    amp = (0.0, 1.8, 3.4)[f]
    n = 9
    ys = [17.4 + i * 4.75 for i in range(n + 1)]
    ws = [9.4, 10.2, 10.6, 10.6, 10.2, 9.6, 8.8, 7.8, 5.8]

    def cx(i):
        if f == 2:
            return 32 + (0, 0, 0, 0.4, 1.0, 2.2, 4.0, 6.2, 8.6)[i]
        return 32 + amp * math.sin(i * 1.1) * (i / 4.0 if i < 4 else 1)
    a.legs([[(39, 18), (47, 14), (49, 9)], [(41, 23), (50, 22), (54, 26)], [(41, 28), (49, 32), (52, 38)]], "d", 1 if f == 1 else 0)
    if f == 2:
        halo = np.zeros((64, 64), bool)
        for i in (7, 8):
            halo |= a.mask(ell(cx(i), ys[i] + 1.6, ws[i] + 4.6, 6.2))
        a.fill(halo, "u")
    for i in range(n - 1, -1, -1):
        c, w, y0, y1 = cx(i), ws[i], ys[i], ys[i + 1]
        y1 += 0.8 * (i == n - 1) - 0.6
        sl = (cx(min(n - 1, i + 1)) - cx(max(0, i - 1))) * 0.10 if f == 2 else 0
        q = [(c - w + 1, y0 + sl), (c, y0 - 0.6), (c + w - 1, y0 - sl), (c + w, y1 - 0.4 - sl, 1), (c, y1 + 0.8), (c - w, y1 - 0.4 + sl, 1)]
        glow = i >= n - 2
        ramp = ("WyyY" if f == 2 else "yYYu") if glow else "Ttdk"
        m = a.part(q, ramp, bulge=0.7, cuts=(0.90, 0.6, 0.34))
        if not glow:
            a.fill(a.mask([(c - w, y0 + 2), (c - w + 2, y1), (c - w, y1)], False) | a.mask([(c + w, y0 + 2), (c + w - 2, y1), (c + w, y1)], False), "d", m)
            x = int(c)
            a.dots([(x, y) for y in range(int(y0), int(y1) + 1)], "p", both=False)
            for x in (int(c - w * 0.45), int(c + w * 0.45)):
                a.dots([(x, int(y0 + 2)), (x, int(y0 + 3))], "k", both=False)
        elif i == n - 2:
            a.fill(a.mask(ell(c, (y0 + y1) / 2, w * 0.36, 1.2)), "Y" if f == 2 else "u", m)
    a.line([(34, 5), (37, 2), (39 + (f == 1), 1.4)], "d", out="o", smooth=False)
    a.body([(32, 2.6), (35, 3.6), (35, 8), (32, 9)], "dk")
    m = a.body([(32, 4.4), (37, 6), (40.6, 11), (42, 17), (38, 18), (32, 17.2)], "Ttdk", bulge=0.8, cuts=(0.95, 0.66, 0.26))
    a.rim(m, "p", 1.0, lambda x, y: x > 37)
    a.dots([(31, y) for y in range(7, 17)], "k", both=False)
    a.mark(ell(36, 13, 1.4, 2.0), "d", m)
    return a


def big_hawkmoth(f):
    a = Art()
    if f == 2:
        fw = [(34, 20, 1), (43, 15), (53, 10.4), (62.4, 9, 1), (59, 17), (53, 25), (47, 31), (35, 31, 1)]
        hw = [(34, 28, 1), (45, 28), (55, 30), (59, 35.4), (55.6, 42), (46, 47.4), (35, 43, 1)]
        line_ = [(62, 9), (50, 20), (36, 28)]
        band = [(63, 8), (60, 13), (50, 25), (43, 32), (62, 34)]
        spot = (45, 18)
        dark = [(34, 27), (47, 28), (49, 33), (43, 39), (34, 43)]
    else:
        o = f * 1.6
        fw = [(34, 19, 1), (43, 19.6 - o), (53, 30 - o * 1.4), (61.4, 47 - o * 1.6, 1), (53, 46 - o * 0.6), (45, 47), (36.6, 45, 1)]
        hw = [(35, 34), (46, 41), (53, 47 - o), (50, 51 - o / 2), (42, 53), (35, 49)]
        line_ = [(61, 47 - o * 1.6), (50, 39 - o * 0.6), (37, 33)]
        band = [(63, 45 - o * 1.6), (54, 42.4 - o), (46, 42.6), (35, 41), (35, 50), (60, 50)]
        spot = (46, 27 - o)
        dark = None
    for m in a.pair(hw, "Ppr", bulge=0.3, cuts=(0.93, 0.4)):
        if dark:
            a.mark(dark, "k", m)
            a.rim(m, "w", 1.0, lambda x, y: y > 33 and x > 38)
    r, l = a.pair(fw, "Ggd", bulge=0.3, cuts=(0.86, 0.3))
    m = r | l
    a.mark(band, "p", m)
    if f == 2:
        a.line([(61, 11), (52, 23), (44, 31)], "P", clip=m)
    else:
        a.line([(61, 47 - o * 1.6), (53, 43.4 - o), (45, 43.6), (37, 42)], "P", clip=m)
    a.line(line_, "p", r=0.75, clip=m)
    a.rim(m, "p", 1.0, lambda x, y: (y < 47 and x > 38 and y < (24 if f == 2 else 45)))
    a.mark([(34, 20), (39, 22), (38, 27), (35, 30)], "k", m)
    a.dots([(spot[0], int(spot[1])), (spot[0] + 1, int(spot[1]))], "w")
    # body: olive with pink lines, the tail a point
    m = a.body([(32, 28), (37, 30), (37.4, 38), (35.4, 50), (32, 60.6, 1)], "Ggd", bulge=0.9)
    a.rim(m, "p", 1.7, lambda x, y: x > 33.6 and y < 56)
    a.line([(32, 30), (32, 58)], "p")
    for y in (35, 40, 45, 50):
        a.dots([(35, y), (36, y)], "w")
        a.dots([(33, y), (34, y)], "d")
    m = a.body([(32, 14), (37, 15.6), (39.4, 22), (37.6, 28), (32, 31)], "Ggd", bulge=1.1)
    a.line([(32, 16), (32, 30)], "p")
    a.line([(35.4, 16), (36, 22), (34.6, 29)], "p", clip=m)
    a.rim(m, "w", 1.0, lambda x, y: x > 37)
    d = (f == 1)
    q = [(34, 11), (39, 8), (45, 5.6 + d), (50, 5 + d)] if f < 2 else [(34, 11), (37, 6), (42, 3), (48, 2.4)]
    a.line(q, "P", out="o", smooth=True)
    a.body([(32, 6.4), (35.4, 7.6), (36.8, 11.6), (35, 15), (32, 16)], "Ggd")
    a.line([(32, 7), (32, 15)], "p")
    a.pair(ell(36, 11, 1.5, 2.0), "k")
    a.dots([(27, 10), (36, 10)], "w", both=False)
    return a


JAW = [(-2, 2.4), (5, 0), (11, -5), (13.4, -11.4), (12.2, -16), (9, -19.4, 1), (8.4, -15.4), (5.0, -17.8, 1), (7.4, -12.4), (7.6, -9.6),
       (3.4, -10.6, 1), (5.4, -6.4), (2.4, -2.6), (-3, -1.4)]


def big_stag(f):
    a = Art()
    st = 1 if f == 1 else 0
    if f < 2:
        a.legs([[(43, 32), (51, 29), (57, 22), (59, 19)], [(44, 40), (53, 41), (57, 48), (59, 50)], [(42, 48), (50, 52), (53, 57), (55, 59)]],
               "K", st, 0.9)
    else:
        a.legs([[(43, 31), (51, 29), (57, 24), (60, 23)], [(38, 48), (45, 53), (47, 59), (49, 61)]], "K", 0, 0.9)
    ant = [(42, 23), (51, 20 - st), (54, 15 - st)] if f < 2 else [(42, 23), (52, 21), (57, 16)]
    a.line(ant, "K", out="o", smooth=False)
    ax, ay = ant[2]
    a.pair([(ax - 0.6, ay - 4), (ax + 1.6, ay - 4), (ax + 1.6, ay + 2), (ax - 0.6, ay + 2)], "K", smooth=False)
    a.dots([(ax - 1, ay - 4), (ax - 2, ay - 4), (ax - 1, ay - 2), (ax - 2, ay - 2), (ax - 1, ay), (ax - 2, ay)], "K")
    if f == 2:
        w = [(0, 0), (6, 5), (9, 15), (8, 26), (2, 31), (-5, 26), (-6, 12)]
        at, deg, s = (39, 39), 44, 0.88
        for m in a.pair(turn(w, at, deg, s), "s", bulge=0.3):
            a.rim(m, "S", 1.0, lambda x, y: True)
        for q in ([(0, 0), (4, 12), (5, 25)], [(0, 0), (0, 14), (1, 28)], [(-1, 8), (-3, 22)]):
            a.line(turn(q, at, deg, s), "S")
        m = a.body([(32, 34), (39, 36), (41, 44), (38, 54), (32, 60)], "hKkk", bulge=0.9, cuts=(0.97, 0.76, 0.3))
        for y in (42, 46, 50, 54):
            a.line([(32, y + 1), (36, y), (41, y - 1.6)], "o", clip=m)
    # the jaws of the male, like antlers
    k, dg = 1.0, math.radians((0, 5, 22)[f])
    q = [(36 + p[0] * math.cos(dg) - p[1] * math.sin(dg), 21 + p[0] * math.sin(dg) + p[1] * math.cos(dg)) + tuple(p[2:]) for p in JAW]
    a.pair(q, "HCcd", bulge=1.5, cuts=(0.94, 0.66, 0.2))
    if f < 2:
        m = a.body([(32, 36), (40.6, 36.2), (45, 40), (45.6, 48), (43, 55), (37, 60.6), (32, 62)], "HCcd", bulge=1.05,
                   cuts=(0.985, 0.76, 0.24))
        a.dots([(31, y) for y in range(37, 62)], "d", both=False)
        a.dots([(32, y) for y in range(42, 60)], "C", both=False)
        a.dots([(23, 40), (22, 41), (21, 42), (21, 43)], "H", both=False)
    else:
        case = [(-1, 0), (7, 1), (11, 7), (11, 15), (7, 22), (1, 26), (-2, 25)]
        a.pair(turn(case, (40, 36), 86, 0.80), "HCcd", bulge=1.0, cuts=(0.985, 0.72, 0.24))
    a.body([(32, 27.6), (40.6, 27.6), (44.6, 30.6), (43.4, 35), (39.6, 37.6), (32, 37.6)], "hKkk", bulge=0.8, cuts=(0.96, 0.70, 0.26))
    a.dots([(24, 29), (25, 29), (26, 29), (23, 30)], "h", both=False)
    m = a.body([(32, 19.4), (38, 18.6), (42.4, 20), (43.6, 23.6), (42, 27.6), (37, 28.8), (32, 28.6)], "hKkk", bulge=0.8, cuts=(0.96, 0.70, 0.26))
    a.line([(34, 20.6), (39, 21.4), (40.6, 26)], "K", clip=m)
    a.dots([(42, 23), (42, 24)], "h")
    a.body([(32, 17.6), (34, 18), (34, 20), (32, 20.8)], "K")
    return a


def big_bombardier(f):
    a = Art()
    k, cy = (1.0, 0) if f < 2 else (0.80, 2)

    def Q(pts):
        return [(32 + (p[0] - 32) * k, cy + p[1] * k) + tuple(p[2:]) for p in pts]
    if f == 2:                                       # the puff: a hot spray with a pop
        for x, y, r in ((32, 53, 4.2), (25, 57, 4.4), (39, 57, 4.6), (32, 58, 4.0), (19, 53.6, 2.6), (46, 54, 2.8)):
            a.part(ell(x, y, r, r * 0.95), "yssS", bulge=1.1, out="S", cuts=(0.86, 0.5, 0.2))
        for x, y in ((31, 52), (32, 53), (30, 54), (33, 55), (32, 56), (29, 56), (35, 56)):
            a.dots([(x, y)], "Y", both=False)
        for x, y in ((14, 58), (50, 59), (13, 51), (52, 51)):
            a.dots([(x, y), (x + 1, y)], "y", both=False)
    a.legs([Q(q) for q in ([(36, 23), (46, 20), (50, 13), (52, 10)], [(40, 33), (51, 33), (56, 41), (58, 44)],
                           [(42, 40), (52, 47), (55, 56), (57, 59)])], "R", 1 if f == 1 else 0, 0.8, foot="r")
    d = (f == 1) * 1.6
    a.line(Q([(35, 9), (41, 5), (48, 4.4 + d), (55, 8 + d), (59, 14 + d)]), "r", out="o", smooth=True)
    a.body(Q([(32, 2.4), (34.6, 3.4), (35, 8), (32, 9)]), "rd")
    m = a.body(Q([(32, 52), (43, 53), (41, 58.4), (36, 61.6), (32, 62)]), "rdk", bulge=0.8)
    a.line(Q([(32, 59.6), (38, 59), (43, 57)]), "o", clip=m)
    m = a.body(Q([(32, 29), (38.6, 29.6), (43, 33), (46.4, 41), (47.8, 50), (46.6, 55.4, 1), (39, 57), (32, 57.4)]), "KBbn", bulge=0.85,
               cuts=(0.985, 0.78, 0.30))
    for q in ([(35.4, 32), (35.8, 56)], [(39, 32), (40, 56)], [(42.4, 36), (44, 54)]):
        a.line(Q(q), "n", clip=m)
    y0, y1 = int(Q([(0, 32)])[0][1]), int(Q([(0, 57)])[0][1])
    a.dots([(31, y) for y in range(y0, y1)], "o", both=False)
    a.dots([(32, y) for y in range(y0 + 4, y1)], "B", both=False)
    a.dots([(int(x), int(y)) for x, y in Q([(21.4, 38), (20.4, 40), (20, 42)])], "K", both=False)
    a.body(Q([(32, 16), (37.6, 17), (39.8, 20.6), (38, 25.6), (36, 28.4), (36.8, 31), (32, 31.4)]), "HRrd", bulge=1.1)
    a.dots([(31, y) for y in range(int(Q([(0, 19)])[0][1]), int(Q([(0, 30)])[0][1]))], "d", both=False)
    a.body(Q([(32, 5), (35.4, 6), (37.4, 11), (35.6, 16), (32, 17.4)]), "HRrd", bulge=1.1)
    a.pair(ell(*Q([(36.8, 10.6)])[0], 1.4, 1.9), "k")
    a.dots([(int(Q([(36.4, 0)])[0][0]), int(Q([(0, 9.6)])[0][1]))], "y")
    return a


BIG = {"ladybird": big_ladybird, "peacock": big_peacock, "grasshopper": big_grasshopper, "bumblebee": big_bumblebee,
       "hoverfly": big_hoverfly, "burnet": big_burnet, "froghopper": big_froghopper, "chafer": big_chafer,
       "dragonfly": big_dragonfly, "skater": big_skater, "cricket": big_cricket, "glowworm": big_glowworm,
       "hawkmoth": big_hawkmoth, "stag": big_stag, "bombardier": big_bombardier}
# ==== mid: 32x32, drawn again with fewer and bolder shapes ============================================================
def mid_ladybird(f):
    a = Art(32)
    a.legs([[(22, 11), (26, 8), (27, 6)], [(26, 18), (29, 18), (30, 20)], [(23, 25), (26, 27), (27, 29)]], "o", f, out=None, amp=1)
    a.line([(18, 4), (21, 2 + f)], "o", smooth=False)
    a.body([(16, 2), (18.6, 3), (19.4, 6), (16, 8)], "Kk")
    a.body([(16, 5), (20.4, 5.4), (23.6, 8), (24, 12), (16, 13)], "Kkk", bulge=0.8)
    a.dots([(21, 6), (21, 7), (22, 7), (22, 8), (23, 9), (22, 9), (23, 10)], "w")
    a.dots([(17, 4)], "w")
    a.body([(16, 10.6), (21, 10.6), (25.6, 14), (27, 19), (24.6, 26), (20, 30), (16, 30.6)], "HRrd", cuts=(0.985, 0.70, 0.22))
    for c in ((16, 12.4, 2.3, 2.0), (22.6, 16, 1.7, 1.9), (19.8, 21, 2.1, 2.2), (22, 26.4, 1.6, 1.5)):
        a.mark(ell(*c), "k")
    a.dots([(18, 11)], "w")
    a.dots([(15, y) for y in range(15, 30)], "d", both=False)
    a.dots([(9, 13), (8, 14)], "w", both=False)
    return a


def mid_peacock(f):
    a = Art(32)
    s = (1.0, 0.66)[f]

    def X(p):
        return [(16 + (q[0] - 16) * s, q[1]) + tuple(q[2:]) for q in p]
    r, l = a.pair(X([(17, 16, 1), (24, 15), (29, 17.4), (30, 21), (29.6, 25.4, 1), (25, 28.4), (20, 28.6), (17, 25, 1)]), "rd", bulge=0.2, cuts=(0.4,))
    m = r | l
    a.rim(m, "g", 1.5, lambda x, y: y > 21)
    a.mark(X([(16, 16), (20, 17), (20, 26), (16, 26)]), "g", m)
    a.mark(X(ell(25.6, 21, 3.4, 3.2)), "G", m)
    a.mark(X(ell(25.6, 21, 2.4, 2.4)), "k", m)
    a.mark(X(ell(25.6, 21, 1.5, 1.5)), "B", m)
    r, l = a.pair(X([(17, 13, 1), (21, 9), (26, 5.6), (30, 5.6), (30.6, 9), (29.4, 13), (28.8, 18), (22, 18.4), (17, 17.4, 1)]), "rd", bulge=0.2, cuts=(0.4,))
    m = r | l
    a.rim(m, "k", 1.0, lambda x, y: y < 14 and x < 16 + 9 * s)
    a.mark(X([(21, 8), (24, 6), (24.6, 10), (22, 11)]), "k", m)
    a.mark(X([(24, 5), (26, 5), (26.4, 11), (24.4, 11.6)]), "y", m)
    a.mark(X(ell(28.2, 8.6, 2.5, 3.2)), "k", m)
    a.mark(X(ell(28.4, 8.2, 1.7, 2.2)), "B", m)
    a.dots([(int(16 + 12 * s), 7)], "b")
    a.dots([(int(16 + 11.8 * s), 14), (int(16 + 11.2 * s), 16)], "w")
    a.line([(17, 9), (19, 5), (21, 1.4)], "k", smooth=False)
    a.dots([(21, 1), (20, 1)], "k")
    a.body([(16, 10.4), (17.6, 12), (17.6, 17), (17, 25), (16, 26)], "gk")
    a.body([(16, 8.6), (17.4, 9.4), (17.2, 11), (16, 11.4)], "k")
    return a


def mid_grasshopper(f):
    a = Art(32)
    a.legs([[(18, 9), (23, 6), (25, 4)], [(19, 13), (24, 14), (26, 17)]], "o", f, out=None, amp=1)
    knee, foot = (26, 22 - f), (28.4, 29 - f)
    a.line([knee, foot], "k", smooth=False)
    a.line([(17, 4), (19, 1.6), (21 + f, 1)], "b", smooth=False)
    a.body([(16, 14), (18.6, 15), (18.8, 21), (17.6, 27), (16, 29.6)], "Ggd")
    a.dots([(15, 25), (16, 25), (15, 27), (16, 27)], "d", both=False)
    a.body([(16, 13), (18.4, 14), (18.6, 20), (16.6, 24.4), (16, 24)], "tb", bulge=0.8)
    a.pair([(18.6, 15), (20.4, 14.6), (23.4, 17.2), (26.6, 21.2 - f), (26, 23 - f), (22.4, 20.4), (19, 17.6)], "Ggd", bulge=1.2)
    a.dots([(26, 21 - f), (26, 22 - f), (25, 22 - f)], "k")
    m = a.body([(16, 7.6), (18.6, 8), (19.4, 14), (17, 15.4), (16, 15.4)], "Ggd", bulge=0.8)
    m2 = a.body([(16, 2.6), (17.8, 3.4), (18.8, 6.4), (18, 8), (16, 8)], "Ggd")
    a.fill(a.mask([(15, 3), (17, 3), (17, 15), (15, 15)], smooth=False), "t", m | m2)
    a.dots([(18, 5), (18, 6)], "k")
    return a


def mid_bumblebee(f):
    a = Art(32)
    a.legs([[(20, 8), (24, 6), (25, 3)], [(23, 22), (27, 25), (27, 28)]], "o", 0, out=None)
    a.line([(17, 4), (20, 3), (22, 1)], "o", smooth=False)
    a.body([(16, 2.4), (18.4, 3.4), (18.6, 6), (16, 7.6)], "Kk")
    m = a.body([(16, 14), (21, 14.6), (24.4, 19), (23.8, 25), (20, 29.6), (16, 30.6)], "k")
    t = Art(32)
    t.shade(m, "Yyu")
    t2 = Art(32)
    t2.shade(m, "Wwv")
    for y, x in zip(*np.nonzero(m)):
        if 17 <= y <= 19:
            a.p[y][x] = t.p[y][x]
        elif y >= 25:
            a.p[y][x] = t2.p[y][x]
    m = a.body([(16, 5.6), (20.4, 6.6), (23, 10.4), (21.6, 15), (16, 16.8)], "k")
    t.shade(m, "Yyu")
    for y, x in zip(*np.nonzero(m)):
        if y <= 8:
            a.p[y][x] = t.p[y][x]
    a.dots([(9, 11), (10, 10), (8, 21), (8, 22)], "K", both=False)
    fw = [(0, 0), (2.6, 3), (4, 8.4), (2.6, 13.6), (-1, 13), (-2.4, 6)]
    hw = [(0, 0), (2, 3), (2.4, 7), (0.4, 9.6), (-1.6, 7)]
    for sh, at, deg in ((hw, (21, 13), (52, 84)[f]), (fw, (21, 11), (64, 112)[f])):
        for w in a.pair(turn(sh, at, deg, (0.77, 0.78)[f]), "s"):
            a.rim(w, "S", 1.0, lambda x, y: y > (13, 9)[f])
    return a


def mid_hoverfly(f):
    a = Art(32)
    a.legs([[(19, 10), (22, 6), (23, 4)], [(20, 14), (25, 20), (27, 22)], [(19, 17), (22, 24), (24, 28)]], "u", 0, out=None)
    fw = [(0, 0), (2.4, 3), (3.6, 8), (2.6, 14), (-0.6, 14.6), (-2.6, 8), (-1.4, 2)]
    for w in a.pair(turn(fw, (19.6, 11.6), (66, 106)[f], 0.76, 1.0), "s"):
        a.rim(w, "S", 1.0, lambda x, y: y > (13, 9)[f])
    m = a.body([(16, 16), (19.4, 16.6), (21, 20), (20.4, 26), (18, 29.6), (16, 30.6)], "Yyu", bulge=0.8, cuts=(0.9, 0.42))
    for y in (17, 20, 21, 24, 25, 28):
        a.fill(a.mask([(8, y), (24, y), (24, y + 1), (8, y + 1)], smooth=False), "k", m)
    m = a.body([(16, 7.6), (19.4, 8.4), (21, 12), (19.6, 15.6), (16, 16.6)], "Ggn", bulge=1.1)
    a.dots([(17, y) for y in range(9, 14)], "n")
    a.body([(16, 14.6), (18.6, 14.8), (17.6, 16.6), (16, 17)], "Yyu")
    a.body([(16, 3.4), (17.6, 4), (17.6, 7.6), (16, 8.4)], "y")
    a.dots([(17, 2)], "u")
    a.pair([(16.8, 4), (19, 2.6), (21.4, 4.2), (21, 7), (18.6, 8), (17, 6.8)], "Rrd", bulge=1.2)
    a.dots([(12, 4), (19, 4)], "w", both=False)
    return a


def mid_burnet(f):
    a = Art(32)
    a.legs([[(18, 10), (22, 7), (24, 5)], [(20, 12), (25, 13), (27, 15)]], "o", 0, out=None)
    a.line([(17, 6), (19, 3), (22, 1.6), (25, 3)], "k", smooth=False)
    a.dots([(23, 1), (24, 1), (24, 2), (25, 2)], "k")
    if f:
        for m in a.pair([(17, 14), (23, 13.6), (27, 17), (26.4, 22), (22, 23.4), (17, 20)], "Rrd", bulge=0.5):
            a.rim(m, "k", 1.0, lambda x, y: x > 24 or y > 21)
        a.body([(16, 13), (18.4, 14), (18, 23), (16, 28)], "Kk", bulge=0.8)
        fw = [(17.6, 10, 1), (23, 6.4), (29, 5.4), (30.6, 8), (29, 11.4), (23, 13.6), (17.6, 15, 1)]
        sp = [(20, 10), (20, 12), (24, 8), (24, 11), (28, 7), (28, 9)]
    else:
        fw = [(17.6, 10, 1), (21, 11), (23.6, 17), (24.4, 24), (22.4, 29.6), (18.6, 30), (16.8, 24), (16.6, 15)]
        sp = [(18, 14), (20, 13), (18, 19), (21, 18), (19, 24), (22, 23)]
    a.pair(fw, "gKkk", bulge=0.6, cuts=(0.94, 0.74, 0.2))
    for x, y in sp:
        a.dots([(x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1)], "r")
        a.dots([(x, y), (31 - x - 1, y)], "R", both=False)
    a.body([(16, 7.4), (18.6, 8.4), (19, 12), (16, 14.4)], "HKk", bulge=1.1, cuts=(0.95, 0.5))
    a.body([(16, 5), (17.6, 5.6), (17.4, 7.6), (16, 8)], "k")
    return a


def mid_froghopper(f):
    a = Art(32)
    a.legs([[(21, 8), (25, 5), (26, 3)], [(24, 14), (28, 13), (29, 16)], [(21, 22), (25, 23), (27, 28)]], "k", f, out=None, amp=1)
    a.line([(18, 3), (19, 1 + f)], "k", smooth=False)
    m = a.body([(16, 11), (22, 11), (24.6, 14), (24.4, 18), (21.6, 24), (17.6, 30.6), (16, 30)], "Ttd", cuts=(0.86, 0.3))
    a.mark([(26, 17), (22, 16.4), (17, 14), (16, 16.4), (18, 18.6), (22, 20), (26, 20)], "k", m)
    a.mark([(24, 24), (20, 23.6), (17, 21.6), (16, 24), (18, 27), (22, 27)], "k", m)
    a.dots([(23, 13), (23, 14), (24, 14), (24, 15), (23, 15), (22, 20), (23, 20), (22, 21), (21, 21)], "c")
    a.dots([(15, y) for y in range(18, 30)], "o", both=False)
    a.body([(16, 12), (18.6, 12.4), (16, 17.4)], "td", inner="k")
    a.body([(16, 6), (21, 6.6), (23.6, 9.6), (21.6, 12), (16, 13.4)], "Ttd", bulge=0.8, inner="k")
    a.dots([(18, 9), (21, 9), (19, 11)], "d")
    a.body([(16, 3), (19, 3.6), (21.6, 6), (21, 7.4), (16, 8)], "Ttd", bulge=0.8, inner="k")
    a.dots([(21, 5), (21, 6), (22, 6)], "e")
    a.dots([(17, 5)], "d")
    return a


def mid_chafer(f):
    a = Art(32)
    a.legs([[(22, 10), (26, 7), (27, 4)], [(25, 17), (28, 18), (29, 21)], [(22, 25), (26, 26), (27, 29)]], "o", f, out=None, amp=1)
    a.line([(18, 5), (21, 3 + f)], "o", smooth=False)
    a.dots([(21, 2 + f), (22, 2 + f), (22, 3 + f)], "c")
    a.body([(16, 2.4), (18.4, 2.8), (18.8, 6), (16, 7)], "Ggd")
    m = a.body([(16, 14), (23, 14), (25.4, 16), (25, 21), (24.8, 25), (22, 29), (16, 30.4)], "HGgd", cuts=(0.985, 0.72, 0.26))
    a.line([(22, 16), (22, 24)], "d", clip=m)
    a.dots([(15, y) for y in range(20, 30)], "o", both=False)
    a.dots([(23, 21), (24, 21), (21, 23), (23, 25), (22, 25), (18, 24), (20, 27), (18, 27)], "w")
    a.body([(16, 14), (18.6, 14.4), (16, 20.4, 1)], "Ggd")
    a.body([(16, 5.6), (19, 6), (22.6, 9), (23.6, 13.6), (18, 15), (16, 15.4)], "HGgd", cuts=(0.97, 0.70, 0.26))
    a.dots([(11, 9), (10, 10), (9, 17), (9, 18)], "w", both=False)
    return a


def mid_dragonfly(f):
    a = Art(32)
    fw = [(0, 0), (1.6, 3), (2.2, 8), (1.4, 14), (-1.6, 13), (-2.4, 7), (-1.2, 1)]
    hw = [(0, 0), (1.4, 3), (1.8, 8), (1, 13.6), (-2.6, 12), (-4.4, 6), (-3, 0.6)]
    for sh, at, deg in ((hw, (17.4, 13), (76, 62)[f]), (fw, (17.4, 9), (98, 114)[f])):
        for w in a.pair(turn(sh, at, deg, 0.95), "s"):
            a.rim(w, "S", 1.0, lambda x, y: y > at[1] + (3 if sh is hw else 0))
        a.line(turn([(1.2, 3), (1.4, 8)], at, deg, 0.95), "y")
        a.line(turn([(1.3, 9.4), (1.2, 11)], at, deg, 0.95), "n")
    a.dots([(16, 30), (17, 30), (17, 29)], "k")
    m = a.body([(16, 14), (17.8, 15), (17.4, 18), (18, 25), (17.6, 29), (16, 29.6)], "Bbu", bulge=0.9, cuts=(0.9, 0.5))
    a.dots([(16, y) for y in range(16, 29)], "k", both=False)
    a.dots([(15, y) for y in (19, 23, 27)] + [(17, y) for y in (19, 23, 27)], "k", both=False)
    a.body([(16, 6.6), (18.4, 7.4), (19.4, 11), (18, 15), (16, 16)], "Ggd", cuts=(0.86, 0.4))
    a.dots([(15, y) for y in range(8, 15)], "d", both=False)
    a.pair([(16.4, 4), (17.8, 2), (20, 2.8), (20.4, 5), (18.6, 6.8), (16.8, 6.6)], "Bbd", bulge=1.1, cuts=(0.95, 0.3))
    a.dots([(12, 3), (18, 3)], "w", both=False)
    a.dots([(15, 2), (16, 2)], "G", both=False)
    return a


def mid_skater(f):
    a = Art(32)
    far = ([(18, 15), (23, 13), (28, 6), (30, 4)], [(18, 17), (23, 22), (28, 28), (30, 30)]) if not f else \
        ([(18, 15), (24, 15), (28, 21), (30, 24)], [(18, 17), (22, 23), (26, 29), (27, 30)])
    a.legs([[(17, 10), (21, 9), (20, 5), (21, 4)]] + list(far), "o", 0, out=None)
    for leg in far:
        a.line([leg[0], leg[1]], "K", smooth=False, out="o")
    a.line([(17, 5), (19, 2), (23, 1.4)], "o", smooth=False)
    m = a.body([(16, 7), (17.8, 9), (18.6, 13), (18.2, 20), (17.2, 27), (16, 28.4)], "Kkk", cuts=(0.7, 0.2))
    a.rim(m, "s", 1.0, lambda x, y: 14 < y < 25)
    a.dots([(15, y) for y in range(9, 16)], "c", both=False)
    a.dots([(15, 18), (15, 19), (16, 21), (16, 22)], "t", both=False)
    a.body([(16, 4), (17.4, 5), (17.4, 7), (16, 8)], "K")
    a.dots([(17, 6), (18, 6)], "e")
    return a


def mid_cricket(f):
    a = Art(32)
    a.legs([[(18, 8), (22, 5), (24, 2)], [(19, 11), (24, 11), (26, 15)]], "o", f, out=None, amp=1)
    knee, foot = (25, 21 - f), (27, 29 - f)
    a.line([knee, foot], "o", smooth=False)
    if f:
        a.body([(16, 13), (18.4, 14), (17.6, 25), (16, 27)], "Ggd")
        ms = a.pair(turn([(-1.6, 0), (1.6, 0.6), (3.2, 8), (2, 16), (-0.6, 19), (-2, 12)], (18, 12), 20), "Ggd", bulge=0.8)
        m = ms[0] | ms[1]
        a.dots([(17, 13), (18, 13), (18, 14)], "b")
    else:
        m = a.body([(16, 10.6), (19, 11), (20.6, 15), (20.4, 22), (18, 28), (16, 30.6)], "HGgd", bulge=0.8, cuts=(0.985, 0.72, 0.22))
        a.mark([(16, 10), (18, 11), (17, 21), (16, 28), (15, 21), (14, 11)], "b", m)
        a.dots([(15, y) for y in range(13, 30)], "B", both=False)
    a.pair([(18.6, 14.6), (20.4, 14.4), (23, 17.4 - f / 2.0), (25.8, 21 - f), (25, 22 - f), (22, 19.4), (19, 17.4)], "HGgd", bulge=1.2)
    m = a.body([(16, 6.6), (18.6, 7), (19.6, 10), (18.6, 12.6), (16, 13.6)], "HGgd", bulge=0.9)
    m2 = a.body([(16, 2.6), (17.8, 3.4), (18.6, 5.6), (17.8, 7.4), (16, 7.6)], "Ggd")
    a.fill(a.mask([(15, 3), (17, 3), (17, 14), (15, 14)], smooth=False), "b", m | m2)
    a.dots([(18, 4), (18, 5)], "B")
    a.line([(17, 3), (20, 1.4), (26, 2), (29.4 + f, 8), (30.4, 16), (29.4, 25)], "B")
    return a


def mid_glowworm(f):
    a = Art(32)
    a.legs([[(19, 9), (23, 7), (24, 5)], [(20, 12), (25, 12), (26, 14)], [(20, 15), (24, 17), (25, 20)]], "o", f, out=None, amp=1)
    ws = (4.6, 5.0, 5.0, 4.8, 4.4, 4.0, 3.2)
    for i in range(6, -1, -1):
        c, w, y = 16 + (0, 0, 0, 0, 0.7, 1.6, 3.0)[i] * f, ws[i], 9.4 + i * 3
        glow = i > 4
        m = a.part([(c - w + 0.6, y), (c, y - 0.4), (c + w - 0.6, y), (c + w, y + 2.8, 1), (c, y + 3.2), (c - w, y + 2.8, 1)],
                   ("WyY" if f else "yYu") if glow else "Ttd", bulge=0.8, cuts=(0.9, 0.5))
        if not glow:
            a.dots([(int(c - w + 0.4), int(y + 1.6)), (int(c + w - 0.6), int(y + 1.6))], "d", both=False)
            a.dots([(int(c), int(y + 1)), (int(c), int(y + 2))], "p", both=False)
    a.line([(17, 3), (19, 1)], "o", smooth=False)
    m = a.body([(16, 2.4), (18.6, 3.4), (20.6, 6.4), (20.8, 9), (16, 9.6)], "Ttd", bulge=0.8)
    a.rim(m, "p", 1.0, lambda x, y: x > 18.4 and y > 5)
    a.dots([(15, y) for y in range(4, 9)], "k", both=False)
    return a


def mid_hawkmoth(f):
    a = Art(32)
    if f:
        fw = [(17, 10, 1), (22, 7.4), (30.6, 5, 1), (28, 10), (23, 15), (17, 16, 1)]
        hw = [(17, 14), (24, 14.6), (27.6, 17.4), (25, 21), (21, 22.4), (17, 20)]
        band, ln = [(31, 4), (30, 7), (25, 12), (20, 15), (20, 18), (31, 14)], [(29, 6), (22, 11), (17, 14)]
    else:
        fw = [(17, 9, 1), (22, 10), (27, 15.4), (30.6, 23.4, 1), (25, 23), (18, 22.4, 1)]
        hw = [(17, 17), (24, 21), (26, 24), (22, 26.4), (17, 25)]
        band, ln = [(32, 21), (27, 21), (20, 20.4), (16, 20.4), (16, 25), (32, 25)], [(29, 22), (24, 18), (18, 15.4)]
    for m in a.pair(hw, "pr", bulge=0.4, cuts=(0.3,)):
        if f:
            a.mark([(16, 14), (22, 14), (21, 19), (16, 21)], "k", m)
    r, l = a.pair(fw, "Ggd", bulge=0.3, cuts=(0.88, 0.2))
    m = r | l
    a.mark(band, "p", m)
    a.line(ln, "p", clip=m, smooth=False)
    a.rim(m, "p", 1.0, lambda x, y: y < (10 if f else 18) and x > 21)
    a.dots([(22, 9 if f else 13)], "w")
    m = a.body([(16, 14), (18.6, 15), (18, 23), (16, 30.4, 1)], "Ggd")
    a.rim(m, "p", 1.0, lambda x, y: True)
    m = a.body([(16, 6.6), (18.6, 7.4), (19.4, 11), (18, 15), (16, 16)], "Ggd", bulge=1.1)
    a.rim(m, "w", 1.0, lambda x, y: x > 18.4)
    a.line([(17, 5), (20, 3), (24, 1.6 if f else 3.4)], "P", smooth=False, out="o")
    a.body([(16, 3), (17.8, 4), (18, 6.6), (16, 7.6)], "Gg")
    a.dots([(17, 5)], "k")
    a.dots([(15, y) for y in range(3, 29)], "p", both=False)
    return a


def mid_stag(f):
    a = Art(32)
    a.legs([[(21, 15), (26, 14), (29, 11)], [(22, 20), (27, 20), (29, 24)], [(21, 24), (25, 26), (27, 30)]], "o", f, out=None, amp=1)
    a.line([(21, 11), (26, 9), (28, 7)], "o", smooth=False)
    a.dots([(27, 6), (28, 6), (27, 5), (28, 5)], "K")
    d = f * 1.4
    a.pair([(17, 10.4), (20.4, 10), (23.4 + d, 7), (24 + d, 3.6), (22.4 + d, 1, 1), (21.4 + d, 3), (19.4 + d, 2, 1), (21 + d, 4.6), (21 + d, 6),
            (18.6 + d / 2, 5.4, 1), (19.4, 7.6), (16.6, 8.6)], "HCcd", bulge=1.5, cuts=(0.94, 0.66, 0.1))
    a.body([(16, 17.6), (20.6, 18), (22.8, 20.6), (22.8, 25), (20.4, 29), (16, 30.8)], "HCcd", cuts=(0.985, 0.74, 0.24))
    a.dots([(15, y) for y in range(19, 30)], "d", both=False)
    a.dots([(11, 20), (11, 21)], "H", both=False)
    a.body([(16, 13), (20.6, 13), (22.8, 15), (21.4, 18), (16, 18.6)], "hKk", bulge=0.8, cuts=(0.95, 0.66))
    a.body([(16, 9.4), (19.6, 9.2), (21.6, 11), (21, 13.6), (16, 14.2)], "hKk", bulge=0.8, cuts=(0.95, 0.66))
    return a


def mid_bombardier(f):
    a = Art(32)
    a.legs([[(18, 12), (23, 10), (25, 6)], [(20, 17), (25, 17), (28, 21)], [(21, 21), (26, 24), (27, 29)]], "r", f, out=None, amp=1)
    a.line([(17, 5), (20, 2.4), (25, 3 + f), (28, 6 + f)], "r", smooth=False)
    a.body([(16, 26), (21, 27), (19, 30.4), (16, 30.8)], "dk")
    m = a.body([(16, 15), (19.6, 15.4), (22.6, 19), (24, 25), (23, 28, 1), (16, 29)], "KBbn", bulge=0.9, cuts=(0.985, 0.76, 0.3))
    a.line([(18, 17), (18, 28)], "n", clip=m)
    a.line([(21, 18), (21, 28)], "n", clip=m)
    a.dots([(15, y) for y in range(16, 29)], "o", both=False)
    a.dots([(10, 19), (9, 21)], "K", both=False)
    a.body([(16, 8), (18.6, 8.6), (19.6, 11), (18, 14), (18, 15.6), (16, 16)], "HRrd", bulge=1.1)
    a.body([(16, 2), (17.6, 3), (18.4, 6), (17.4, 8.4), (16, 9)], "HRrd", bulge=1.1)
    a.dots([(18, 5), (18, 6)], "k")
    return a


MID = {k[4:]: v for k, v in list(globals().items()) if k.startswith("mid_")}


# ==== field: 16x16, placed pixel by pixel (the left half; the right half is its mirror) ===============================
FIELD_PALETTE = dict(o=(38, 26, 46), k=(62, 52, 78), r=(226, 62, 48), h=(166, 154, 80), a=(242, 148, 54), y=(252, 216, 92),
                     w=(252, 250, 234), G=(156, 214, 82), g=(62, 138, 74), b=(98, 182, 244), B=(44, 88, 156),
                     t=(200, 152, 98), n=(122, 74, 58), p=(240, 120, 160), s=(200, 210, 216))
# the last coloured pixel of a row on the right is in the shade
SHADE = dict(r="n", a="n", y="a", G="g", b="B", t="n", k="o")

FIELD = {
    "ladybird": (["", "", ".....okk", "....okkk", "...owkkk", "...owkkk", "..orrrkk", ".orkrrrk", ".orkrrrr", ".orrrkkr", ".orrrkkr",
                  ".orrrrrr", "..okkrrr", "...orrrr", "....oooo"], None),
    "peacock": (["", ".....o..", ".oo...o.", "obkyo..o", "obBykoon", "okkyrron", "orrrrrrn", "owrrrrrn", "orrrrrnn", ".orrrrnn",
                 "otttrrnn", "otbktrnn", "otkktrrn", ".ottrrro", "..ooooo."],
                ["", ".....o..", "..o...o.", "..obo..o", "..obykon", "..okyrrn", "..orrrrn", "..owrrrn", "..orrrnn", "...orrnn",
                 "..ottrrn", "..obktrn", "..okktrn", "...otrro", "....ooo."]),
    "grasshopper": (["", ".....o..", "......oG", ".....oGt", ".....okt", ".....oGt", "....oGGt", "....oGGt", "....oGGt", "...oGgtt",
                     "..oGGott", ".oGgootn", ".onoogtn", ".o..oggt", "o....ogg", "......oo"],
                    ["", "....o...", "......oG", ".....oGt", ".....okt", ".....oGt", "....oGGt", "....oGGt", "...ooGGt", "..oGGgtt",
                     ".oGGoott", "ono.ootn", "o..oogtn", "o...oggt", ".....ogg", "......oo"]),
    "bumblebee": (["", ".....ook", ".....okk", "....oyyy", "...oyyyy", "...okkkk", ".ookkkkk", "osskkkkk", "ossskoyy", ".ossoyyy",
                   "..ookkkk", "...okkkk", "...owwww", "...owwww", "....owww", ".....ooo"],
                  ["", ".....ook", ".....okk", ".oo.oyyy", "osssoyyy", ".ossskkk", "..ookkkk", "..osokkk", "...ooyyy", "...oyyyy",
                   "...okkkk", "...okkkk", "...owwww", "...owwww", "....owww", ".....ooo"]),
    "hoverfly": (["", ".....oo.", "....orro", "....orra", ".....oao", ".....onn", ".ooo.onn", "osssonnt", ".osssont", "..oooaaa",
                  "....oaaa", "....okkk", "....oaaa", "....okkk", ".....oaa", "......oo"],
                 ["", ".....oo.", "....orro", ".oo.orra", "osssooao", ".osssonn", "..ooonnn", "....onnt", "....onnt", "....oaaa",
                  "....oaaa", "....okkk", "....oaaa", "....okkk", ".....oaa", "......oo"]),
    "burnet": (["..oo....", "..o.o...", ".....o..", "......ok", ".....okB", ".....okB", "....okkB", "...orBkk", "...orkrk", "..okkkrk",
                "..orkkkk", "..orkrko", "..okkrko", "..okkkko", "...okko.", "....oo.."],
               ["..oo....", "..o.o...", ".....o..", ".oo...ok", "okroo.oB", "orkrkooB", "okrkkrkB", ".ookrkkB", "..orrrrB", "..orrrrk",
                "..orrrok", "...ooook", "......ok", "......ok", ".......o"]),
    "froghopper": (["", ".....ooo", "....ottt", "...ottnt", "..ornttt", "..ottttt", "..otnttt", "..owwttn", "..owtnnn", "..onnnnn",
                    "..ottntt", "...owttt", "...onntt", "....onnn", ".....onn", "......oo"], None),
    "chafer": (["", "...a..oo", "...ao.og", "....oogG", "....oGGG", "...oGGGG", "...oGGGG", "..oooooo", "..oGGGog", "..oGGGGo",
                "..oGGGGo", "..owGwGo", "..oGwGwo", "...owGGo", "....oooo"], None),
    "dragonfly": (["", ".....obb", ".....obb", "ooooooGG", "osssssGg", ".ooosoGg", "oooossGg", "ossssoGg", ".oooo.ob", "......ob", "......ob",
                   "......ob", "......ob", "......ob", "......ob", ".......o"],
                  ["", "oo...obb", "osso.obb", ".osssoGG", "..oossGg", "....ooGg", "...oosGg", ".osssoGg", "osso..ob", "oo....ob", "......ob",
                   "......ob", "......ob", "......ob", "......ob", ".......o"]),
    "skater": (["....oo..", "......o.", "....o.ok", "o...o.rk", ".o...ook", "..o...ok", "...ooook", "......ok", "......sk", ".....osk", "....o.sk",
                "...o..ok", "..o...ok", ".o.....o", "o......."],
               ["....oo..", "......o.", "....o.ok", "....o.rk", ".....ook", "......ok", ".ooooook", "o.....ok", "......sk", ".....osk", "....o.sk",
                "....o.ok", "...o..ok", "...o...o", "..o....."]),
    "cricket": (["..nnnn..", ".n....oG", "n....oGn", "n....okn", "n...oGGn", "n...oGGn", "n...oGnn", "n..oGGnn", "n.oGGoGn", "noGooGGn",
                 ".o.oGGGn", ".o.oGGGn", "o...oGGn", "o...oGGn", ".....oGn", "......oo"],
                ["..nnnn..", ".n....oG", "n....oGn", "n....okn", "n...oGGn", "n...oGGn", "n...oGnn", "n..oGGnn", "n.oGGooG", "noGoGGoG",
                 ".ooGGooG", ".ooGGo.o", "o.oGo...", "o.oo....", "", ""]),
    "glowworm": (["", ".....oon", "....onnn", "....onnn", "....opnn", "....okkk", "....opnn", "....okkk", "....opnn", "....okkk", "....opnn",
                  "....okkk", "....oGGG", "....oGGG", ".....oGG", "......oo"],
                 ["", ".....oon", "....onnn", "....onnn", "....opnn", "....okkk", "....opnn", "....okkk", "....opnn", "....okkk", "....opnn",
                  "....okkk", "....oyyy", "....oywy", ".....oyy", "......oo"]),
    "hawkmoth": (["", "...pp...", ".....poo", "......oh", ".....owh", "....ohwh", "...ohhwh", "..ohhhwp", "..ohhpop", ".ohppohp", ".oppppop",
                  "opppppoh", ".ooooooh", "..oppoop", "...oo.op", ".......o"],
                 ["", "..pp....", "oo..ppoo", "ophoo.oh", ".ophhowh", "..ophhwh", "...ophwp", "...ookwp", "..oppkop", "..opppoh", "...ooooh",
                  "......op", "......op", "......oh", ".......o"]),
    "stag": (["...oo...", "..oao.o.", "..oaoao.", "...oano.", "....oook", "...okkkk", "...okkkk", "..okkkkk", "...ooooo", "...onnnn",
              "...onnnn", "...onnnn", "...onnnn", "....onnn", ".....ooo"], None),
    "bombardier": (["...rr...", "..r..roo", ".....oaa", ".....oar", "......or", ".....oaa", ".....orr", "......oo", "....oBBB", "...oBBBB",
                    "...oBBBB", "...oBBBB", "...oBBBB", "...ooooo", "....okkk", ".....ooo"], None),
}
# the walkers' legs: near pixel, then the foot, which steps by one; on the right half
FIELD_LEGS = {
    "ladybird": ("o", [(13, 5, 14, 4), (15, 9, 15, 10), (14, 13, 15, 14)]), "grasshopper": ("o", [(11, 5, 12, 4), (12, 7, 13, 8)]),
    "froghopper": ("o", [(13, 3, 14, 2), (14, 7, 15, 8), (13, 11, 14, 12)]), "chafer": ("o", [(13, 5, 14, 4), (14, 9, 15, 10), (14, 12, 15, 13)]),
    "cricket": ("o", [(12, 4, 13, 3)]), "glowworm": ("o", [(12, 3, 13, 2), (12, 6, 13, 6), (12, 8, 13, 9)]),
    "stag": ("o", [(13, 6, 14, 5), (13, 9, 14, 10), (13, 12, 14, 13)]), "bombardier": ("r", [(11, 5, 12, 5), (12, 8, 13, 9), (13, 11, 14, 13)]),
    "bumblebee": ("o", [(12, 3, 13, 2), (13, 13, 14, 14)]),
}
# single pixels that are not symmetrical: glints on the left, seams
FIELD_DOTS = {
    "ladybird": [(4, 7, "a"), (4, 8, "a")], "chafer": [(5, 5, "w"), (4, 9, "w")], "stag": [(4, 9, "a"), (4, 10, "a")],
    "bombardier": [(5, 9, "b"), (4, 10, "b"), (6, 2, "y")], "hoverfly": [(5, 2, "w")], "froghopper": [(5, 2, "w")] + [(7, y, "o") for y in range(10, 15)],
    "bumblebee": [(4, 5, "k")], "dragonfly": [(6, 1, "w")] + [(8, y, "B") for y in range(8, 15)], "grasshopper": [(5, 6, "y")],
    "cricket": [(5, 4, "y")], "glowworm": [(5, 2, "t"), (6, 2, "t"), (5, 3, "t")], "burnet": [(7, 4, "b")],
}


def field_up(sid, k):
    rows = FIELD[sid][k] or FIELD[sid][0]
    a = Art(16)
    if sid in FIELD_LEGS:
        key, legs = FIELD_LEGS[sid]
        for i, (x, y, fx, fy) in enumerate(legs):
            for side in (0, 1):
                d = 0 if FIELD[sid][1] and sid == "bumblebee" else (1 if (i + side + k) % 2 else 0) * (1 if fy > y else -1)
                a.dots([((x, 15 - x)[side], y), ((fx, 15 - fx)[side], fy + d)], key, both=False)
    for y, r in enumerate(rows):
        r = (r + "." * 8)[:8]
        a.rows([r + r[::-1]], 0, y)
        body = [x for x in range(8, 16) if (r + r[::-1])[x] not in ".o"]
        if body and r.count("s") < 2:                         # the side away from the light
            x = body[-1]
            c = a.p[y][x]
            if c in SHADE and len(body) > 1:
                a.p[y][x] = SHADE[c]
        if sid == "chafer":
            for x in range(9, 16):
                if a.p[y][x] == "G":
                    a.p[y][x] = "g"
    if sid == "chafer":
        for y in range(16):
            for x in range(7 - y % 1, 9):
                if a.p[y][x] == "G" and y > 4:
                    a.p[y][x] = "g"
    for x, y, c in FIELD_DOTS.get(sid, ()):
        if a.p[y][x] not in (None, "o"):
            a.p[y][x] = c
    return a


# ==== the young: 32x32 (eggs, larva or nymph, pupa) ==================================================================
def leaf(a, pts, ramp, vein, veins=()):
    m = a.part(pts, ramp, bulge=0.25, cuts=(0.86, 0.3) if len(ramp) == 3 else None)
    for q in veins:
        a.line(q, vein, clip=m, both=False)
    return m


def stage_ladybird(k):
    a = Art(32)
    if k in (0, 2):                                   # under a leaf
        a.line([(16, 27), (15, 31)], "l", r=0.8, both=False, out="o")
        leaf(a, [(16, 1, 1), (23, 5), (29, 12), (29, 21), (23, 27), (16, 29), (9, 27), (3, 21), (3, 12), (9, 5)], "Lln", "n",
             ([(16, 3), (16, 28)], [(16, 11), (22, 9), (26, 10)], [(16, 11), (10, 9), (6, 10)], [(16, 19), (23, 17), (28, 18)],
              [(16, 19), (9, 17), (4, 18)], [(16, 25), (22, 24)], [(16, 25), (10, 24)]))
    if k == 0:
        for x, y in ((13, 9), (18, 8.6), (10.6, 13), (15.6, 12.6), (20.6, 12.6), (12.6, 17), (17.8, 17), (22.6, 17), (15.2, 21.4), (20, 21.4)):
            m = a.part(ell(x, y, 1.7, 2.9, 6), "yYY", bulge=1.2, cuts=(0.62, 0.2))
            a.dots([(int(x - 0.8), int(y - 1.6))], "w", both=False)
    elif k == 1:
        a.legs([[(19, 9), (24, 6), (26, 3)], [(20, 12), (26, 12), (28, 15)], [(20, 15), (25, 18), (26, 22)]], "k", 0)
        a.body([(16, 2.4), (18.6, 3), (19, 5.6), (16, 6.6)], "Kk")
        m = a.body([(16, 5.6), (20, 6.4), (21.6, 10), (22.4, 15), (21.4, 21), (18.6, 27), (16, 30)], "KKko", bulge=0.8, cuts=(0.9, 0.5, 0.1))
        for y in (9, 12, 15, 18, 21, 24, 27):
            a.line([(16, y + 0.6), (19, y + 0.4), (23, y - 0.6)], "o", clip=m)
        a.dots([(17, 13), (17, 16), (17, 19), (17, 22), (20, 11), (20, 17), (20, 23)], "k")
        for y in (10, 19):                            # the orange marks: first and fourth ring of the abdomen
            a.dots([(20, y), (21, y), (20, y + 1), (21, y + 1)], "Y")
            a.dots([(20, y)], "y")
        a.dots([(19, 7), (20, 7), (19, 8)], "Y")
        a.dots([(17, 4)], "w")
    else:
        a.body([(16, 23), (19, 23.6), (19.6, 26.6), (16, 28)], "Kk")
        m = a.body([(16, 5), (20.6, 6), (23.6, 11), (23.4, 17), (20.6, 22), (16, 25)], "yyYR", bulge=1.0, cuts=(0.95, 0.66, 0.2))
        for y in (13, 16, 19, 22):
            a.line([(16, y + 0.6), (20, y + 0.2), (24, y - 1)], "Y", clip=m)
        a.mark([(17, 7), (20, 7.4), (21, 11), (18, 11.6)], "k", m)
        for y in (13, 16, 19):
            a.dots([(18, y), (19, y), (18, y + 1), (19, y + 1), (22, y)], "k")
        a.dots([(12, 6), (11, 7)], "w", both=False)
    return a


def stage_peacock(k):
    a = Art(32)
    if k == 0:                                        # a green heap under a nettle leaf
        q = []
        for i in range(8):
            y, w = 3 + i * 3.1, (3.4, 6.6, 9.4, 11.4, 12.2, 11.8, 10, 7)[i]
            q += [(16 + w - 0.8, y, 1), (16 + w + 1.2, y + 2, 1)]
        a.line([(16, 27), (17, 31)], "l", r=0.8, both=False, out="o")
        leaf(a, a.half([(16, 1, 1)] + q + [(16, 29, 1)]), "lln", "n",
             ([(16, 3), (16, 28)], [(16, 10), (24, 6)], [(16, 10), (8, 6)], [(16, 18), (27, 13)], [(16, 18), (5, 13)], [(16, 25), (25, 21)],
              [(16, 25), (7, 21)]))
        for x, y in ((12, 13), (16, 12), (20, 13), (10, 16.4), (14, 16), (18, 16), (22, 16.6), (12, 20), (16, 20), (20, 20), (14, 9.4), (18, 9.4)):
            a.part(ell(x, y, 1.9, 1.9), "wLl", bulge=1.4, cuts=(0.95, 0.3), out="n")
            a.dots([(int(x), int(y + 0.6))], "l", both=False)
    elif k == 1:                                      # black, spiny, white dots
        cx = lambda i: 16 + 1.5 * math.sin(i * 0.95 + 0.5)
        ys = [7.4 + i * 3.4 for i in range(7)]
        for i, y in enumerate(ys):                    # branched spines
            c, up = cx(i), -2.6 + i * 0.75
            for sg in (-1, 1):
                a.line([(c + sg * 3, y), (c + sg * 8, y + up)], "o", smooth=False, both=False)
                a.dots([(int(c + sg * 6), int(y + up * 0.6 - 1)), (int(c + sg * 7), int(y + up * 0.8 + 1))], "k", both=False)
        a.legs([[(18, 5), (21, 3)], [(19, 8), (22, 7)]], "g", 0, out=None)
        a.part(ell(cx(0), 3.6, 2.9, 2.5), "gk", cuts=(0.7,))
        for i in range(6, -1, -1):
            c, w = cx(i), (3.7, 4.3, 4.7, 4.8, 4.6, 4.0, 3.0)[i]
            a.part(ell(c, ys[i] + 0.3, w, 2.5), "gkk", bulge=1.0, cuts=(0.82, 0.2))
            a.dots([(int(c - 3), int(ys[i])), (int(c + 2), int(ys[i])), (int(c - 1), int(ys[i] + 1)), (int(c), int(ys[i] - 1))], "w", both=False)
        a.dots([(int(cx(0) - 2), 3), (int(cx(0) + 1), 3)], "w", both=False)
    else:                                             # hanging head down by its tail
        a.line([(2, 4), (12, 3), (30, 4.4)], "l", r=1.0, both=False, out="o")
        a.dots([(5, 3), (6, 3), (7, 3), (14, 2), (15, 2), (22, 3), (23, 3)], "L", both=False)
        a.part([(15, 5), (18, 5), (17.4, 8), (15.4, 8)], "g", smooth=False)
        a.dots([(15, 5), (16, 5), (17, 5)], "w", both=False)
        q = [(16.4, 7), (19.6, 9.4), (21.6, 13), (21.4, 17), (24, 20, 1), (21.8, 23), (21.4, 26), (21, 30, 1), (17.6, 27.4), (14, 30, 1), (13, 26),
             (11, 22, 1), (12, 17), (11.6, 12), (13.4, 9)]
        m = a.part(q, "wLLl", bulge=1.0, cuts=(0.99, 0.7, 0.42))
        for y in (11, 14, 17):
            a.line([(11, y - 0.6), (16, y + 0.8), (22, y - 0.6)], "l", clip=m, both=False)
        a.line([(17, 19), (19, 23), (20, 28)], "l", clip=m, both=False)
        a.line([(13, 19), (14, 23), (15, 27)], "l", clip=m, both=False)
        a.dots([(13, 12), (19, 12), (13, 15), (19, 15), (23, 20), (12, 22), (20, 28), (14, 28)], "y", both=False)
        a.dots([(16, 9), (16, 20), (17, 22)], "G", both=False)
    return a


def stage_dragonfly(k):
    a = Art(32)
    if k == 0:                                        # slits in a water plant
        for y, x0, x1 in ((6, 2, 9), (7, 23, 30), (25, 1, 8), (26, 22, 30), (17, 24, 29), (16, 3, 7)):
            a.dots([(x, y) for x in range(x0, x1)], "B", both=False)
        a.line([(16, 31), (14, 26), (16, 22)], "d", out="o")                   # the stalk goes down
        m = a.part([(3, 15), (8, 9), (17, 7), (26, 10), (30, 15), (25, 21), (16, 23.6), (7, 21)], "Ggd", bulge=0.8, cuts=(0.84, 0.36))
        a.line([(4, 15), (16, 15.4), (29, 15)], "d", clip=m, both=False)
        a.line([(6, 12), (16, 11), (27, 12)], "d", clip=m, both=False)
        a.line([(6, 18.4), (16, 19.6), (27, 18.4)], "d", clip=m, both=False)
        for i in range(6):
            x = 7 + i * 3
            a.dots([(x, 13), (x + 1, 13), (x + 1, 17), (x + 2, 17)], "n", both=False)
            a.dots([(x, 12), (x + 1, 16)], "w", both=False)
    elif k == 1:                                      # the nymph
        a.legs([[(19, 10), (24, 7), (26, 3)], [(20, 13), (27, 13), (29, 17)], [(20, 16), (26, 20), (28, 26)]], "T", 0)
        a.line([(17, 3), (19, 1)], "n", smooth=False)
        m = a.body([(16, 14), (18.8, 15), (20, 20), (19, 26), (17.4, 30), (16, 30)], "tTTn", bulge=0.9, cuts=(0.84, 0.5, 0.36))
        a.pair([(16.6, 27.6), (18, 27.6), (17.6, 31), (16.8, 31)], "n", smooth=False)
        for y in (19, 21.4, 24, 26.4):
            a.line([(16, y + 0.6), (19, y), (22, y - 1)], "n", clip=m)
        a.dots([(16, 20), (15, 20), (16, 23), (15, 23), (16, 25), (15, 25)], "t", both=False)
        a.body([(16, 8), (19.6, 9), (20.4, 13), (18.6, 16), (16, 17)], "tTn", bulge=0.9)
        a.pair([(16.6, 13), (18.6, 12.6), (19.6, 17), (18.4, 21), (17, 20)], "tn", bulge=0.8)
        a.body([(16, 3), (19, 3.6), (20, 6.4), (18.6, 9), (16, 9.6)], "tTn")
        a.pair(ell(19.8, 5.4, 1.7, 2.1), "gd")
        a.dots([(11, 4), (19, 4)], "w", both=False)
    else:                                             # the empty skin on a reed, the adult just out above it
        a.part([(24, 31.6), (25, 14), (29, 3, 1), (29.6, 14), (28, 31.6)], "gd", bulge=0.6)
        a.part([(2.4, 31.6), (1.6, 20), (3, 9, 1), (6, 20), (7, 31.6)], "gd", bulge=0.6)
        a.part([(14, 31.6), (14, 1), (18, 1), (18, 31.6)], "Ggd", smooth=False, bulge=0.8)
        a.legs([[(18, 21), (21, 19), (21, 17)], [(18, 23), (22, 23), (23, 21)], [(18, 25), (22, 27), (22, 30)]], "T", 0, out=None)
        m = a.body([(16, 19), (18.4, 19.4), (19, 21.4), (20, 24.4), (19.4, 28), (17.4, 31), (16, 31.4)], "yttT", bulge=0.9, cuts=(0.9, 0.5, 0.2))
        a.dots([(16, 21), (15, 21), (16, 22), (15, 22), (15, 23)], "o", both=False)
        for y in (25.4, 27.4, 29.4):
            a.line([(16, y + 0.4), (20, y - 0.4)], "T", clip=m)
        # wings still soft, hanging along the body
        a.legs([[(18, 6), (21, 5), (21, 3)], [(18, 8), (22, 8), (22, 10)]], "k", 0, out=None)
        a.pair([(17, 7), (20, 7.6), (23.4, 12), (24.4, 17), (22.6, 19.6), (19.8, 16), (17.2, 11.6)], "wsS", bulge=0.6, cuts=(0.86, 0.4))
        a.line([(18, 9), (21, 13), (22.4, 18)], "S")
        a.body([(16, 9), (17.8, 10), (17.4, 16), (17.4, 18.4), (16, 19.4)], "Bbu", bulge=0.9)
        a.dots([(16, y) for y in range(12, 19)], "u", both=False)
        a.body([(16, 4), (18.6, 5), (18.6, 9), (16, 11.4)], "Ggd", cuts=(0.8, 0.3))
        a.pair(ell(17.8, 3.4, 1.7, 1.9), "Bb")
        a.dots([(13, 2)], "w", both=False)
    return a


def stage_hawkmoth(k):
    a = Art(32)
    if k == 0:                                        # one glossy egg on willowherb
        a.line([(17, 31), (16, 18), (17, 1)], "r", r=1.0, both=False, out="o")
        for q, v in (([(16, 25, 1), (8, 21), (3, 12), (2, 7, 1), (9, 12), (15, 20)], [(16, 24), (9, 17), (3, 8)]),
                     ([(18, 13, 1), (24, 10), (28, 5), (29, 1.6, 1), (23, 4), (18, 9)], [(18, 12), (24, 7), (28, 3)])):
            leaf(a, q, "Lln", "n", (v,))
        leaf(a, [(17, 28, 1), (21, 19), (26.6, 14.4), (31, 13, 1), (30, 20), (25, 26.6)], "Lln", "n", ([(17, 28), (23, 22), (30, 14)],))
        a.part(ell(23.4, 20, 3.4, 3.2), "wLLl", bulge=1.2, cuts=(0.985, 0.6, 0.3))
        a.dots([(22, 18), (21, 19), (22, 19)], "w", both=False)
        for x, y in ((14, 3), (19, 4), (15, 7)):
            a.part(ell(x + 0.5, y + 0.5, 1.4, 1.4), "Pp", bulge=1.2)
    elif k == 1:                                      # the caterpillar that looks like a small snake
        for i in range(5):
            a.line([(18, 15 + i * 3), (21, 15.6 + i * 3)], "T", smooth=False, out="o")
        a.line([(16, 27), (17, 29), (18, 31)], "k", r=0.7, both=False, out="o")
        ys = [28, 25.4, 22.8, 20.2, 17.4]
        for i, y in enumerate(ys):
            m = a.part(ell(16, y, 3.8 + i * 0.4, 2.6), "tTTk", bulge=0.8, cuts=(0.66, 0.5, 0.1))
            a.dots([(16, int(y)), (13, int(y + 0.6)), (18, int(y - 0.6))], "k", both=False)
            a.dots([(13 - (i > 2), int(y - 1)), (18 + (i > 2), int(y + 1))], "g", both=False)
        a.body([(16, 1.4), (18, 2), (18.6, 5), (16, 6)], "tT")
        m = a.body([(16, 3.6), (19.4, 4.6), (22.6, 9), (22.4, 14), (19.4, 17), (16, 17.6)], "ttTk", bulge=0.9, cuts=(0.9, 0.62, 0.26))
        for q in ((13, 5), (15, 6), (18, 6), (16, 15), (14, 14), (18, 14)):
            a.dots([q], "T", both=False)
        a.pair(ell(19.6, 10.4, 2.7, 2.9), "k", out="g")
        a.dots([(18, 9), (18, 10), (19, 8), (20, 8)], "b")
        a.dots([(19, 9)], "w")
        a.dots([(18, 12), (19, 12)], "b")
    else:                                             # the pupa in the leaf litter
        for q, r_ in (([(2, 22, 1), (8, 16), (16, 17), (20, 22), (12, 27), (5, 26)], "gd"), ([(14, 8, 1), (22, 3), (29, 5), (30, 11, 1), (24, 13), (18, 12)], "gd"),
                      ([(17, 26, 1), (23, 21), (30, 23, 1), (28, 29), (21, 30)], "Gg")):
            a.part(q, r_, bulge=0.3)
        a.line([(3, 22), (10, 21), (18, 22)], "k", both=False)
        a.line([(16, 9), (23, 7), (29, 9)], "k", both=False)
        a.line([(18, 26), (24, 25), (29, 24)], "d", both=False)
        q = turn([(0, -13.6), (3.2, -12), (5.4, -6.4), (5.6, -1), (4.4, 4.4), (2.4, 9), (0.7, 11.6), (0.5, 15), (-0.5, 15), (-0.7, 11.6), (-2.4, 9), (-4.4, 4.4),
                  (-5.6, -1), (-5.4, -6.4), (-3.2, -12)], (16.4, 15.4), -36)
        m = a.part(q, "ttTk", bulge=1.0, cuts=(0.985, 0.62, 0.16))
        for y in (1, 4, 7, 10):
            a.line(turn([(-6, y - 1), (0, y + 0.6), (6, y - 1)], (16.4, 15.4), -36), "k", clip=m, both=False)
        for sg in (-1, 1):                            # the wing sheaths
            a.line(turn([(sg * 1.2, -12), (sg * 3.4, -6), (sg * 0.6, 0)], (16.4, 15.4), -36), "k", clip=m, both=False)
        a.dots([(16, 7), (15, 8), (14, 10)], "P", both=False)
    return a


def stage_stag(k):
    a = Art(32)
    if k in (0, 2):                                   # in rotting oak, in the earth
        m = a.part([(3, 5), (10, 2), (20, 1.6), (29, 4), (30.6, 14), (29.6, 26), (22, 30.4), (10, 30), (2, 27), (1.4, 14)], "uNNn" if k == 0 else "NnnK",
                   bulge=0.5, cuts=(0.90, 0.6, 0.3) if k == 0 else (0.93, 0.5, 0.2))
    if k == 0:
        for q in ([(3, 9), (12, 7), (22, 8), (30, 7)], [(2, 15), (8, 13), (14, 14)], [(20, 15), (26, 13), (30, 14)], [(3, 22), (12, 23), (20, 21), (29, 23)],
                  [(6, 27), (15, 27), (25, 27)], [(8, 4), (16, 5), (24, 4)]):
            a.line(q, "n", clip=m, both=False)
        for x, y in ((9.5, 10.5), (21.5, 12.5), (14.5, 19.5), (23.5, 21.5), (7.5, 22.5)):
            a.part(ell(x, y + 0.4, 4.2, 3.7), "o", out=None)
            a.part(ell(x, y, 2.75, 2.75), "WWwu", bulge=1.2, cuts=(0.97, 0.6, 0.3), out="o")
            a.dots([(int(x - 1), int(y - 1))], "W", both=False)
    elif k == 1:                                      # the grub: a cream C with an orange head
        path = curve([(20, 7.6), (13, 6), (7.4, 10.4), (6, 17), (9.6, 23.6), (17, 26.2), (24, 24)], closed=False, n=8)
        body = np.zeros((32, 32), bool)
        for i, (x, y) in enumerate(path):
            body |= a.mask(ell(x, y, *(2 * (4.0 + 0.9 * math.sin(i / 48.0 * 3.4),))))
        for (x, y), (u, v) in (((18, 10), (20, 15)), ((15, 10), (17, 16)), ((12.6, 11), (14, 17))):
            a.line([(x, y), (u, v), (u + 2, v + 1)], "C", smooth=False, both=False, out="o")
        a.ring(body)
        a.shade(body, "WwwuN", bulge=1.0, cuts=(0.86, 0.5, 0.26, -0.2))
        for i in range(5, 45, 5):
            (x, y), (x2, y2) = path[i], path[i + 1]
            L = math.hypot(x2 - x, y2 - y)
            nx, ny = (y2 - y) / L, -(x2 - x) / L
            a.line([(x + nx * 5, y + ny * 5), (x + nx * 0.4, y + ny * 0.4)], "u", clip=body, both=False, smooth=False)
        a.fill(a.mask(ell(23, 24.4, 3.4, 2.8)), "u", body)      # the dark gut shows through the end
        a.fill(a.mask(ell(23.8, 24.6, 2.0, 1.6)), "N", body)
        a.part(ell(23.2, 8.6, 4.3, 4.6), "HHCc", bulge=1.0, cuts=(0.9, 0.55, 0.25))
        a.part([(25, 11.6), (28.4, 12.4), (28.6, 15), (25.6, 15.6), (24, 13.6)], "dk", bulge=0.8)
        a.dots([(22, 6), (21, 7)], "W", both=False)
        a.dots([(26, 9)], "k", both=False)
    else:                                             # the pupa in its cell, the jaws already there
        a.part(ell(16, 16, 11.4, 13.4), "ko", bulge=0.2, cuts=(0.1,), out="o")
        m = a.body([(16, 15), (20.4, 16), (21.4, 20), (20.4, 24), (18, 27.4), (16, 28.6)], "WwuN", bulge=0.8, cuts=(0.93, 0.45, 0.1))
        for y in (20.4, 22.6, 24.8, 26.6):
            a.line([(16, y + 0.6), (22, y - 0.8)], "u", clip=m)
        a.pair([(19, 15.6), (22.4, 16.4), (23.4, 19.6), (21.6, 23.4), (19.6, 21)], "Hwu", bulge=0.8, cuts=(0.9, 0.3))
        a.body([(16, 11.6), (20.6, 12), (22, 14.4), (20, 16.8), (16, 17.2)], "WwuN", bulge=0.8, cuts=(0.93, 0.45, 0.1))
        a.body([(16, 8), (19.4, 7.8), (21, 9.6), (20, 12), (16, 12.4)], "HCc", bulge=0.8, cuts=(0.9, 0.3))
        a.pair([(17.2, 9), (20.4, 8.6), (22.6, 6), (22, 2.8, 1), (20.6, 4.6), (19, 3.8, 1), (19.6, 6), (17, 7.6)], "HCc", bulge=1.2, cuts=(0.86, 0.3))
    return a


STAGE = {k[6:]: v for k, v in list(globals().items()) if k.startswith("stage_")}


# ==== the contract ===================================================================================================
def big(sid, frame):
    return BIG[sid](frame).canvas(PAL[sid])


def mid(sid, frame):
    return MID[sid](frame).canvas(PAL[sid])


def stage(sid, k):
    return STAGE[sid](k).canvas(PAL[sid])


def field(sid, frame):
    """0, 1: head up; 2, 3: head right (a quarter turn: the light stays at the top-left)."""
    a = field_up(sid, frame & 1)
    if frame >= 2:
        b = Art(16)
        for y in range(16):
            for x in range(16):
                b.p[x][15 - y] = a.p[y][x]
        a = b
    return a.canvas(FIELD_PALETTE)


PALETTES = {k: list(v.values()) for k, v in PAL.items()}


def sheet(sid):
    im = Image.new("RGB", (192, 96), hs.MAGENTA)
    for k in range(3):
        im.paste(big(sid, k).image(), (k * 64, 0))
    for k in range(2):
        im.paste(mid(sid, k).image(), (k * 32, 64))
    if sid in REARED:
        for k in range(3):
            im.paste(stage(sid, k).image(), (64 + k * 32, 64))
    return im


def field_sheet():
    im = Image.new("RGB", (64, 16 * len(SPECIES)), hs.MAGENTA)
    for r, sid in enumerate(SPECIES):
        for k in range(4):
            im.paste(field(sid, k).image(), (k * 16, r * 16))
    return im


def colours(im):
    """The colours of a sheet as the console sees them (15 bits), without the transparent one."""
    return len({rgb555(c) for n, c in im.getcolors(4096) if c != hs.MAGENTA})


def write_all(out):
    """Write every sheet; returns {name: number of colours} and refuses more than 15."""
    os.makedirs(out, exist_ok=True)
    count = {}
    for name, im in [(sid, sheet(sid)) for sid in SPECIES] + [("field", field_sheet())]:
        count[name] = colours(im)
        if count[name] > 15:
            raise ValueError("%s: %d colours (15 at most)" % (name, count[name]))
        im.save(os.path.join(out, name + ".png"))
    return count


def preview(path, scale, only=None, bg=(104, 146, 84)):
    ids = only or SPECIES
    W, H, cols = 64 * 3 + 32 * 3 + 16 * 2 + 12, 64 + 12, 1 if len(ids) < 4 else 2
    rows = (len(ids) + cols - 1) // cols
    im = Image.new("RGB", (W * cols * scale, H * rows * scale), bg)
    dr = ImageDraw.Draw(im)
    for i, sid in enumerate(ids):
        ox, oy = (i % cols) * W, (i // cols) * H
        items = [(big, k, k * 64, 0) for k in range(3)]
        if sid in MID:
            items += [(mid, k, 194 + k * 32, 0) for k in range(2)]
        if sid in STAGE:
            items += [(stage, k, 194 + k * 32, 32) for k in range(3)]
        items += [(field, k, 260 + (k & 1) * 18 + 0, (k >> 1) * 16) for k in range(4)] if sid in SPECIES else []
        for fn, k, x, y in items:
            cv = fn(sid, k)
            edge = 0 if fn in (field, stage) else sum(cv.p[y][x] not in (None, PAL[sid]["o"]) for y in range(cv.h) for x in range(cv.w)
                       if x in (0, cv.w - 1) or y in (0, cv.h - 1))
            if edge:
                print("%s %s %d: %d coloured pixels on the border" % (sid, fn.__name__, k, edge))
            for yy in range(cv.h):
                for xx in range(cv.w):
                    c = cv.p[yy][xx]
                    if c is not None:
                        X, Y = (ox + x + xx) * scale, (oy + y + yy) * scale
                        im.paste(c, (X, Y, X + scale, Y + scale))
        dr.text((ox * scale + 4, (oy + 65) * scale), sid, fill=(255, 246, 220))
    im.save(path)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(GAME, "art", "insects"))
    ap.add_argument("--preview")
    ap.add_argument("--scale", type=int, default=3)
    ap.add_argument("--only")
    a = ap.parse_args(argv)
    if not a.only:
        count = write_all(a.out)
        print("colours: " + ", ".join("%s %d" % kv for kv in count.items()))
    if a.preview:
        preview(a.preview, a.scale, a.only.split(",") if a.only else None)


if __name__ == "__main__":
    main()
