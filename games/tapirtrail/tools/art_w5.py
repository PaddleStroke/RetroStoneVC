"""Tapir Trail art: world 5, the great tree: roots, boughs, warm wind, dust (what may stand here: art_worlds.py).
MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.

The ground is the tree itself: bark, and on it leaves that lie over each other: dead ones ("dry"), living ones ("awake")."""
import math
import random

import art_land as land
import house_style as hs
from art_heroes import INK, RED, WHITE
from art_w4 import E1, E2, E3, E4, F, FP, FW, FY, G1, G2, G3, KEY, M, O, S1, S2, T1, T2, W, ground_of, oval, tile

Canvas = hs.Canvas
pal, put = land.pal, land.put

# ---- palettes: the roots, the crown, the storm ------------------------------------------------------------------------------------
GREENS = (0xc0f070, 0x58c454, 0x24865c)
THORN = (0xe084ec, 0x8c3cae)
FLOW = (0xff86b0, 0xfffcf0, 0xffdc58)
# 1 outline, 2-5 bark (light to dark), 6-7 dead leaves, 8-10 green, 11-12 thorns, 13 pink, 14 white, 15 yellow
LAND = [pal(0x24182c, 0xb89c84, 0x8a705f, 0x6a5350, 0x4c3a42, 0xf0b45c, 0xb86c40, *GREENS, *THORN, *FLOW),
        pal(0x33242c, 0xdccaa4, 0xb09c7c, 0x8a7862, 0x66564e, 0xf8c464, 0xcc7c40, *GREENS, *THORN, *FLOW),
        pal(0x2a1624, 0xccaa84, 0x9c765a, 0x765444, 0x543a34, 0xf0b058, 0xb4603c, *GREENS, *THORN, *FLOW)]
SKY = [(0x74646c, 0xdcbc98, 0x4c9c8c, 0xe4f4b8), (0xa4bcc4, 0xfcecc8, 0x48a8f4, 0xe0faff), (0x8c5444, 0xecb470, 0x4c94e4, 0xd8f8e8)]
FAR = [(pal(0xd0b096, 0xbc9c88, 0xa88a7e, 0x967a74), pal(0xccecac, 0xacd8a0, 0x90c498, 0x78b08c)),
       (pal(0xfffaea, 0xf4e4c8, 0xe0ccac, 0xd0b898), pal(0xffffff, 0xdcf2fc, 0xb4e4cc, 0x94d4b0)),
       (pal(0xf0c48c, 0xdca874, 0xc89064, 0xb47c5a), pal(0xffffff, 0xd8f0fc, 0xb0e0d0, 0x90d0b4))]
MID = [(pal(0xb49480, 0x9c7e72, 0x886c68, 0x745a5c, 0x624c54, 0xe8c890), pal(0xa4d88c, 0x84c07c, 0x68a874, 0x54906c, 0x447a64, 0xe4f8a0)),
       (pal(0xecd090, 0xdcb878, 0xc89c68, 0xb4a48c, 0x9c8c7c, 0xf8e4b0), pal(0xa8e47c, 0x84d070, 0x64b868, 0xa09880, 0x887e70, 0xd0f498)),
       (pal(0xd89c60, 0xc48450, 0xac6c48, 0x906050, 0x7c5048, 0xecb878), pal(0xa0e080, 0x7ccc74, 0x5cb46c, 0x98907c, 0x80766c, 0xccf49c))]
# 1 outline, 2 white, 3-6 the wind, light to dark
EXTRA = [pal(0x24182c, 0xffffff, 0xfff4cc, 0xf8dca0, 0xe0b484, 0xc09070),
         pal(0x33506c, 0xffffff, 0xe8fcff, 0xa8e4f4, 0x74c4e4, 0x50a4d0),
         pal(0x2a1624, 0xffffff, 0xfff0d0, 0xffdca0, 0xf0b878, 0xcc8c60)]
# the sprites': outline, wood, white, ink, red, ember, dust, soft pink, green, gold, violet
OUT = (40, 20, 40)
BRN = [(226, 190, 148), (176, 130, 100), (128, 88, 78), (82, 54, 62)]
EMBER, SOFT, GREEN, GOLD, VIO = (255, 150, 56), (255, 134, 176), (98, 200, 88), (255, 218, 92), (200, 104, 220)
DUST = [(248, 226, 180), (220, 176, 122)]
PAL = [OUT] + BRN + [WHITE, INK, RED, EMBER] + DUST + [SOFT, GREEN, GOLD, VIO]


# ---- the ground -------------------------------------------------------------------------------------------------------------------------------
def wood():
    """bark, 32 x 32, seamless: long ridges that part round a knot and meet again"""
    cv = Canvas(32, 32)
    kx, ky = 19.5, 17.0
    for y in range(32):
        for x in range(32):
            c = E3
            dx, dy = (x + 0.5 - kx + 16) % 32 - 16, (y + 0.5 - ky + 16) % 32 - 16
            push = 3.4 * math.exp(-(dx / 7.0) ** 2 - (dy / 7.0) ** 2) * (1 if dx > 0 else -1)      # the knot pushes them aside
            u = (x + 0.5 - push - math.sin(y * math.pi / 16) * 1.1) % 32
            for gx, w, a, n in ((2, 1, 0, 24), (7, 2, 13, 21), (13, 1, 24, 26), (18, 2, 25, 18), (24, 1, 6, 23), (28, 2, 18, 20)):
                if (y + a) % 32 < n:                            # a groove, its right lip lit
                    d = u - gx
                    if 0 <= d < w:
                        c = E4
                    elif w <= d < w + 1:
                        c = E2
            q = math.hypot(dx * 1.3, dy * 0.8)
            if q < 4.2:
                c = E4 if (q > 3.3 and dx + dy > -2) or q < 0.9 else E2 if q > 3.3 else E3
            cv.p[y][x] = c
    return cv


WOOD = wood()
# a leaf's lower edge, 8 px wide: two looks (the leaves of one cell reach differently far)
LEAF = ((3, 4, 5, 7, 6, 5, 4, 3), (4, 5, 6, 6, 5, 4, 3, 2))


def cell(top, left, right, bottom, look):
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            cv.p[y][x] = WOOD.p[y + 16 * look][x + 16 * look]
    if left:
        for y in range(16):
            cv.p[y][0], cv.p[y][1], cv.p[y][2] = O, E1, E1 if (y + look * 4) % 9 < 6 else E2
            if (y + look * 4) % 9 == 7:
                cv.p[y][1] = E3
    if right:
        for y in range(16):
            cv.p[y][15], cv.p[y][14], cv.p[y][13] = O, E4, E4 if (y + look * 4) % 9 < 6 else E3
    if bottom:
        for x in range(16):
            cv.p[15][x], cv.p[14][x], cv.p[13][x] = O, E4, E4 if x % 5 < 3 else cv.p[13][x]
    if top:
        a, b, c = (S1, S2, E2) if top == 1 else (G1, G2, G3)
        for x in range(16):
            u = (x + look * 3) % 16
            n, i = u // 8, u % 8
            h = LEAF[n ^ look][i]
            cv.p[min(7, h + 1)][x] = E4
            for y in range(h + 1):
                cv.p[y][x] = O if y == 0 else a if y == 1 else a if y == 2 and top == 2 else b
            if i == 3:                                          # its rib
                for y in range(2, h):
                    cv.p[y][x] = a
            if i in (1, 5) and h > 3:
                cv.p[3][x] = a
            if i == 7:                                          # the shade between two leaves
                for y in range(2, h + 1):
                    cv.p[y][x] = c
            elif top == 2 and y == h:
                cv.p[h][x] = c
        for x, on in ((0, left), (15, right)):
            if on:
                cv.p[0][x] = None
                for y in range(1, 8):
                    cv.p[y][x] = O
    if bottom and left:
        cv.p[15][0] = None
    if bottom and right:
        cv.p[15][15] = None
    return cv


def back():
    """inside a hollow bough: rings in the dark"""
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            cv.p[y][x] = O if int(math.hypot((x + 0.5 - 8) % 16 - 8, (y + 0.5 - 8) * 0.8 % 16 - 8)) % 4 == 1 else E4
    return cv


TUFTS = [tile(r, KEY) for r in (
    # dry: fallen leaves, bare twigs, a curled leaf
    ("", "", "", "", "", "   ss", " sszzs", "zzzszzz"),
    ("", "", " 1   1", "  1 1", "  21", "   2 1", "   21", "   2"),
    ("", "", "", "", "", "      s", " s   sz", "zsz szzs"),
    ("", "", "", "    ss", "   s  z", "   z", " s zz s", "zzzszzz"),
    # green: ferns, clover, blossoms
    ("   a", "  aa  a", " a b aa", "a ab b a", " a b b", " ab b a", "  bcb b", "  cbcb"),
    ("", " aa  aa", "aabaabaa", "abb bbaa", " c   c", "  c c aa", "  cc bba", "  cc c b"),
    ("  p p", " pppp", "  pyp", "  ppp", "   c", " a  c aa", "aab cbb", " bc cb"),
    ("", " ww ww", " wwyww", "  www", " ww ww", "   c  a", " aa cab", "  bbcb"),
    ("", "  yyy", " yypyy", "  yyy", "   c", " a c  a", " ab c ab", "  bccb"),
    ("", "    p", "   ppp", "   pyp", " p  c", "ppp c aa", "pyp cbb", " c cb"),
    ("", "", "", "", "   aa", "  a b", "   b a", "   cb"),
    ("", "", "", "", "", " aa aa", "  bab", "   c"))]


def branch(k):
    """a thin bough of the tree: bare with a few dead leaves; in leaf"""
    cv = Canvas(32, 8)
    for x in range(1, 31):
        for y, c in enumerate((O, G1, G2, E2, E4, O) if k else (O, E1, E2, E3, E4, O)):
            cv.p[y][x] = c
        if x % 8 in (2, 3):
            cv.p[3][x] = E4 if not k else E3
        if not k and x % 8 == 6:
            cv.p[2][x] = E3
    a, b, c = (G1, G2, G3) if k else (S1, S2, E4)
    for i, x0 in enumerate((4, 12, 20, 28) if k else (6, 22)):   # leaves that hang from it
        s = 1 if i % 2 else -1
        for dx, y, q in ((0, 4, a), (s, 4, b), (0, 5, b), (s, 5, a), (2 * s, 5, b), (s, 6, b), (2 * s, 6, c), (2 * s, 7, c)):
            if 0 < x0 + dx < 31:
                cv.p[y][x0 + dx] = q
    for y in range(1, 5):
        cv.p[y][0], cv.p[y][31] = O, O
    return cv


def thorn(f):
    """violet briars like claws, bent to both sides; in flower: green curls and great blossoms"""
    cv = Canvas(16, 16)
    for x0, h, bend in ((2.8, 8, -1.6), (13.2, 8, 1.8), (5.6, 12, 2.4), (10.4, 14, -2.2)):
        one = Canvas(16, 16)
        for j in range(h):
            u = j / float(h)
            X, r = x0 + bend * math.sin(u * math.pi * 0.9), max(0.5, (2.7 if not f else 1.2) * (1 - u) ** 0.7)
            for x in range(16):
                d = x + 0.5 - X
                if abs(d) <= r:
                    one.p[15 - j][x] = (G2 if d < 0 else G3) if f else FW if d < -r * 0.3 and 0.35 < u < 0.6 else T1 if d < r * 0.2 else T2
        X = int(x0 + bend * math.sin(math.pi * 0.86))
        if f and h > 9:
            for dx, dy in ((0, -2), (-1, -1), (0, -1), (1, -1), (-2, 0), (-1, 0), (1, 0), (2, 0), (-1, 1), (0, 1), (1, 1), (0, 2)):
                one.set(X + dx, 17 - h + dy, FP if h == 13 else FW)
            one.set(X, 17 - h, FY)
        elif f:
            one.set(X, 16 - h, G1), one.set(X + 1, 16 - h, G1)
        else:
            one.set(X, 16 - h, FW)
            one.outline(O)
        cv.paste(one, 0, 0)
    return cv


def ground():
    return ground_of(WOOD, cell, back(), TUFTS, branch, thorn)


def extras():
    """rising air, 16 x 32, over and over from below: gusts with a bright round head and a long thin tail, that swing as they climb"""
    P = EXTRA[0]
    cv = Canvas(16, 32)
    for x0, y0, n, big in ((2.0, 1, 27, 1), (10.0, 16, 27, 1), (7.4, 4, 9, 0)):
        for k in range(n):
            y = (y0 + k) % 32
            x = int(math.floor(x0 + math.sin((y0 + k) * math.pi / 16 + x0) * 1.4))
            if big:                                             # head, neck, tail
                row = (None, 1) if k == 0 else (1, 1, 3, 4) if k < 9 else (1, 2, 4) if k < 16 else (2, 3) if k < 22 else (3,)
            else:
                row = (1, 3) if k < 6 else (2,)
            for d, c in enumerate(row):
                if c:
                    cv.p[y][(x + d) % 16] = P[c]
    return [("air%d" % i, t) for i, t in enumerate(cut(cv))]


def cut(cv):
    out = []
    for y in range(0, cv.h, 8):
        for x in range(0, cv.w, 8):
            t = Canvas(8, 8)
            for dy in range(8):
                t.p[dy] = cv.p[y + dy][x:x + 8]
            out.append(t)
    return out


# ---- the hills --------------------------------------------------------------------------------------------------------------------------------------
def curve(p, n=60):
    """a Bezier curve through its four points' hull"""
    out = []
    for i in range(n + 1):
        t = i / float(n)
        a, b, c, d = (1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3
        out.append((a * p[0][0] + b * p[1][0] + c * p[2][0] + d * p[3][0], a * p[0][1] + b * p[1][1] + c * p[2][1] + d * p[3][1]))
    return out


def tube(at, pts, r0, r1, cols, rim=None):
    """a root along a line: at(x, y, colour) draws; cols: lit, body, shade; r0 to r1 its thickness"""
    n = len(pts) - 1

    def disc(x, y, r, c):
        for dy in range(-int(r) - 1, int(r) + 2):
            for dx in range(-int(r) - 1, int(r) + 2):
                X, Y = int(x) + dx, int(y) + dy
                if math.hypot(X + 0.5 - x, Y + 0.5 - y) <= r:
                    at(X, Y, c)
    layers = ([(0.9, 0, rim)] if rim else []) + [(0, 0, cols[2]), (-0.30, -0.16, cols[1]), (-0.62, -0.34, cols[0])]
    for grow, off, c in layers:
        for i, (x, y) in enumerate(pts):
            r = r0 + (r1 - r0) * i / float(n)
            q = r + grow if grow > 0 else r * (1 + grow)
            if q > 0.35:
                disc(x + off * r, y + off * r, q, c)


def leaves(cv, x, y, w, h, cols, rnd, n):
    """a mass of leaves: one crown, dark below, light tufts on its upper left"""
    lit, body, dark = cols
    tufts = []
    for i in range(n):
        a, q = i * 2.4, math.sqrt((i + 0.5) / n)
        tufts.append((int(x + math.cos(a) * q * w), int(y + math.sin(a) * q * h), 7 + i * 5 % 4))
    for px, py, r in tufts:
        land.blob(cv, px, py, r + 1, r, dark)
    for px, py, r in tufts:
        land.blob(cv, px - 2, py - 3, r - 1, r - 2, body)
    for i, (px, py, r) in enumerate(tufts):
        if (px - x) / w + (py - y) / h < 0.35:
            land.blob(cv, px - 3, py - 5, r * 0.55, r * 0.35, lit)


def cloud(cv, x, y, s, lit, body):
    for dx, dy, r in ((-26, 2, 9), (-12, -5, 13), (6, -10, 16), (22, -2, 12), (34, 4, 7)):
        land.blob(cv, x + int(dx * s), y + int(dy * s), r * s, r * s * 0.9, body)
    for dx, dy, r in ((-26, 1, 8), (-13, -7, 11), (5, -13, 14), (21, -4, 10)):
        land.blob(cv, x + int(dx * s) - 1, y + int(dy * s) - 1, r * s, r * s * 0.8, lit)


def hills(kind):
    rnd = random.Random(9)
    far, mid = Canvas(W, 160), Canvas(W, 144)
    afar, amid = (lambda x, y, c: put(far, x, y, c)), (lambda x, y, c: put(mid, x, y, c))
    if kind == "roots":                                         # arches of roots, one behind the other, light between them
        for x0, r in ((92, 17), (306, 21), (452, 13)):          # great trunks that stand on their roots; above they fade into the gloom
            for s_, reach, y1, r1 in ((-1, 1.5, 60, 0.30), (1, 1.4, 58, 0.30), (-1, 2.9, 52, 0.38), (1, 3.2, 50, 0.40), (1, 0.1, 62, 0.30)):      # roots like buttresses
                X = lambda k: x0 + s_ * r * k
                tube(afar, curve(((X(0.55), y1 - 14), (X(0.75), 84), (X(reach * 0.72), 74), (X(reach), 134)), 70), r * r1 * 1.1, r * r1 * 0.8, (F[1], F[2], F[3]))
            for y in range(84):
                q = r * (1 - 0.10 * math.sin(y * 0.055)) + (max(0, y - 34) / 50.0) ** 2 * r * 0.25
                for d in range(-int(q), int(q) + 1):
                    if hs.dither_ok(d & 3, y, min(16, y // 2)) and y < 84 - 16 * abs(math.sin(d * math.pi / r * 1.5)):
                        bark = (d + int(2 * math.sin(y * 0.12))) % 11 == 0 and y % 24 < 17 and y > 30
                        put(far, x0 + d, y, F[3] if bark else F[1] if d < -q * 0.35 else F[2] if d < q * 0.5 else F[3])
        for x in range(W):
            land.fill(far, x, 112 + land.wave(x, ((8, 3, 1), (4, 7, 0))), F[2], F[1])
        for q, r in ((((-10, 120), (20, 20), (74, 26), (150, 126)), 13), (((250, 124), (306, 22), (352, 12), (420, 128)), 15), (((178, 124), (196, 62), (226, 58), (252, 124)), 8),
                     (((60, 130), (84, 50), (118, 52), (176, 128)), 7), (((330, 130), (352, 48), (398, 44), (470, 128)), 8)):
            pts = curve(q, 80)                                  # roots that come up and go down again, a thin one beside each thick one
            tube(amid, pts, r, r * 0.5, (M[0], M[1], M[3]))
            for i in range(9, 72, 9):                           # their bark
                x, y = pts[i]
                for k in range(6):
                    put(mid, x + k - 2, y - k * 0.5 + 1, M[2])
        for x in range(W):
            land.fill(mid, x, 90 + land.wave(x, ((8, 3, 0), (4, 5, 2))), M[2], M[0])
        for i, x in enumerate((40, 56, 136, 216, 232, 328, 400, 416, 488)):      # glowing mushrooms
            y = next(y for y in range(70, 144) if mid.p[y][x % W] == M[2] and mid.p[y + 3][x % W] == M[2]) + 2
            h = (14, 9, 12)[i % 3]
            for k in range(h):
                put(mid, x, y - k, M[0]), put(mid, x + 1, y - k, M[1])
            for j in range(5):
                q = 2 + j * 1.3
                for d in range(-int(q), int(q) + 2):
                    put(mid, x + d, y - h - 4 + j, M[5] if j < 4 else M[0])
        for x in range(W):
            land.fill(mid, x, 118 + land.wave(x, ((5, 4, 1), (3, 9, 0))), M[3], M[1])
        return far, mid
    # the crown: clouds, far crowns of leaves, great boughs that rise out of them
    for x, y, s in ((40, 44, 0.9), (300, 38, 1.1), (440, 52, 0.7), (176, 58, 0.7)):
        cloud(far, x, y, s, F[0], F[1])
    for x, y, w, h in ((112, 94, 40, 17), (248, 98, 44, 15), (384, 92, 40, 18), (0, 100, 42, 14)):
        leaves(far, x, y, w, h, (F[2], F[2], F[3]), rnd, 20)
    for x in range(W):
        land.fill(far, x, 108 + land.wave(x, ((6, 4, 0), (3, 9, 1))), F[2], F[2])
    for x, y, s in ((80, 126, 1.2), (216, 130, 1.0), (340, 124, 1.3), (470, 130, 1.1)):
        cloud(far, x, y, s, F[0], F[1])
    for x in range(W):
        land.fill(far, x, 132 + land.wave(x, ((3, 4, 0), (2, 11, 1))), F[0], F[0])
    for p, r in (((( -30, 150), (20, 90), (40, 70), (92, 26)), 11), (((200, 150), (190, 100), (160, 80), (150, 44)), 9),
                 (((250, 150), (290, 90), (330, 90), (352, 34)), 12), (((470, 150), (460, 110), (430, 90), (424, 54)), 9)):
        tube(amid, curve(p, 70), r, r * 0.35, (M[3], M[3], M[4]))
    for p, r in ((((40, 72), (60, 66), (70, 74), (120, 60)), 5), (((316, 84), (300, 70), (290, 66), (272, 58)), 5)):
        tube(amid, curve(p, 40), r, 1.5, (M[3], M[3], M[4]))
    for x, y, w, h in ((96, 34, 30, 13), (136, 56, 20, 10), (356, 40, 32, 14), (268, 60, 20, 9), (424, 58, 24, 11), (16, 78, 22, 9), (208, 84, 24, 9)):
        leaves(mid, x, y, w, h, (M[0], M[1], M[2]), rnd, 10)
    for x in range(W):
        land.fill(mid, x, 104 + land.wave(x, ((7, 3, 0), (4, 5, 2))), M[2], M[2])
    for i in range(16):
        x = i * 32
        y = next(y for y in range(144) if mid.p[y][x % W] == M[2] and mid.p[min(143, y + 8)][x % W] == M[2])
        leaves(mid, x + 8, max(104, y + 4), 14, 5, (M[0], M[1], M[2]), rnd, 4)
    for x in range(W):
        land.fill(mid, x, 126 + land.wave(x, ((4, 4, 1), (2, 9, 0))), M[2], M[1])
    return far, mid


# ---- the diver: a winged seed ----------------------------------------------------------------------------------------------------------------------------
def wing(cv, x, y, a, l, w):
    """a papery wing from x, y in the direction a: a lit edge, a rib"""
    ca, sa = math.cos(a), math.sin(a)
    for py in range(cv.h):
        for px in range(cv.w):
            u, v = (px + 0.5 - x) * ca + (py + 0.5 - y) * sa, (py + 0.5 - y) * ca - (px + 0.5 - x) * sa
            if 0 <= u <= l:
                q = w * math.sin(math.pi * min(1.0, 0.12 + 0.80 * u / l)) ** 0.7
                if abs(v) <= q:
                    s = v if ca >= 0 else -v
                    cv.p[py][px] = BRN[1] if abs(v) < 0.5 and u < l * 0.75 else DUST[0] if s < q * 0.3 else DUST[1]


def big_eyes(cv, x, y, gap=6, wide=0, up=0):
    """3 x 4 each, looking left"""
    for i in (0, 1):
        ex = x + i * gap
        cv.rect(ex, y - wide, ex + 2, y + 3, WHITE)
        cv.rect(ex, y + 1 - up, ex + 1, y + 2 - up, INK)
        for k in range(3):
            cv.set(ex + (k if i == 0 else 2 - k), y - 2 - wide + (k + 1) // 2, RED)


def diver(f):
    """hangs, shivers, swoops (to the left, down), climbs"""
    cv = Canvas(24, 24)
    if f < 2:
        s = 0.17 if f == 0 else -0.24
        hs.capsule(cv, 12, 1, 12, 8, 1.0, BRN, flat=BRN[2])
        wing(cv, 8.6 - f * 0.4, 14, -math.pi / 2 + s, 12.5, 3.5), wing(cv, 15.4 + f * 0.4, 14, -math.pi / 2 - s, 12.5, 3.5)
        hs.ellipse(cv, 12, 16.5, 6.4, 5.8, BRN)
        hs.capsule(cv, 12, 21, 12, 22.2, 1.0, BRN, flat=BRN[2])
        big_eyes(cv, 7, 15, 6, wide=f)
        if f:
            for x, y in ((2, 13), (1, 17), (21, 13), (22, 17)):
                cv.set(x, y, RED), cv.set(x, y + 1, RED)
    elif f == 2:
        wing(cv, 11, 12, -0.95, 13.5, 3.4), wing(cv, 13, 15, -0.25, 11.5, 3.2)
        hs.capsule(cv, 9, 15, 3.4, 20.6, 1.6, BRN, flat=BRN[2])
        hs.ellipse(cv, 9.5, 14.8, 6.0, 5.6, BRN)
        big_eyes(cv, 4, 13, 6)
    else:
        wing(cv, 9, 13, math.pi + 0.50, 10.5, 3.2), wing(cv, 15, 13, -0.50, 10.5, 3.2)
        hs.ellipse(cv, 12, 15.0, 6.0, 5.6, BRN)
        hs.capsule(cv, 12, 20, 13, 22, 1.1, BRN, flat=BRN[2])
        big_eyes(cv, 7, 13, 6, up=1)
    cv.outline(OUT)
    return cv


# ---- the dust ---------------------------------------------------------------------------------------------------------------------------------------------------
def dust(f):
    """a billow of the wall: many soft puffs that roll, three moments of one round; its rim frays"""
    cv = Canvas(64, 64)
    t = f * 2 * math.pi / 3
    puffs = []
    for n, R, r in ((12, 21.0, 7.6), (8, 12.5, 8.4), (3, 4.0, 9.0)):      # rings, the outer ones first
        for i in range(n):
            a = i * 2 * math.pi / n + n
            q = R + 1.6 * math.sin(t + i * 2.1)
            puffs.append((32 + math.cos(a) * q, 32 + math.sin(a) * q, r + 1.3 * math.sin(t + i * 1.3 + n)))
    for x, y, r in puffs[:12]:                                  # what frays at the rim
        for py in range(int(y - r - 4), int(y + r + 5)):
            for px in range(int(x - r - 4), int(x + r + 5)):
                d = math.hypot(px + 0.5 - x, py + 0.5 - y) - r
                if d < 1 or (d < 2.8 and (px + py + f) % 2 == 0):
                    cv.set(px, py, BRN[1] if d < 1 else DUST[1])
    for x, y, r in puffs:
        hs.ellipse(cv, x + 0.8, y + 0.9, r, r, BRN, flat=BRN[1])      # each throws a soft shade on the next
        hs.ellipse(cv, x, y, r - 0.4, r - 0.4, BRN, flat=DUST[1])
        hs.ellipse(cv, x - r * 0.20, y - r * 0.26, r * 0.62, r * 0.56, BRN, flat=DUST[0])
        hs.ellipse(cv, x + r * 0.05, y + r * 0.02, r * 0.52, r * 0.46, BRN, flat=DUST[1])
    return cv


# ---- THE DROUGHT: an old heart of roots -------------------------------------------------------------------------------------------------------------------
def swirl(cv, x, y, r):
    hs.ellipse(cv, x, y, r, r, BRN, flat=WHITE)
    for i in range(120):
        a, q = i / 120.0 * 3.6 * math.pi, r * 0.80 * i / 120.0
        cv.set(int(x + math.cos(a) * q), int(y + math.sin(a) * q), INK)


def heart(cv, sq, tones, glow=None):
    """the knot itself: roots wound to a heart, broad above, narrow at its foot; sq: how flat; glow: the colour in its cracks"""
    at = cv.set
    Y = lambda y: 62 - (62 - y) / sq
    for y, w in ((30, 17), (38, 17), (46, 14), (54, 9)):
        hs.ellipse(cv, 32, Y(y), w, 9 / sq, BRN, flat=glow or BRN[3])
    for s in (-1, 1):
        for p, r0, r1 in ((((1, 61), (18, 54), (38, 12), (4, 22)), 5.2, 4.4), (((3, 58), (12, 54), (20, 44), (17, 40)), 3.6, 2.4)):
            tube(at, curve([(32 + s * a, Y(b)) for a, b in p], 70), r0, r1, tones, OUT)
    for p, r in ((((20, 48), (28, 46), (36, 54), (45, 47)), 3.2), (((15, 34), (26, 40), (38, 28), (49, 35)), 3.4), (((16, 41), (28, 48), (36, 36), (48, 42)), 3.4)):
        tube(at, curve([(a, Y(b)) for a, b in p], 50), r, r * 0.85, tones, OUT if not glow else glow)


def twigs(cv, dy, narrow=1.0, green=0):
    """its crown of dead boughs; green: in leaf"""
    ends = []
    for p, r in ((((26, 26), (22, 16), (14, 14), (11, 3)), 2.6), (((38, 26), (42, 16), (50, 14), (53, 3)), 2.6), (((31, 24), (28, 14), (33, 10), (31, 1)), 2.4),
                 (((17, 13), (12, 12), (8, 12), (4, 9)), 1.4), (((47, 13), (52, 12), (56, 12), (60, 9)), 1.4), (((30, 12), (34, 10), (37, 8), (40, 3)), 1.3)):
        pts = curve([(32 + (a - 32) * narrow, b + dy) for a, b in p], 30)
        tube(cv.set, pts, r, 0.7, (BRN[1], BRN[2], BRN[3]), OUT)
        ends.append(pts[-4])
    if green:
        for x, y in ends:                                       # a round tuft at each end, blossoms in it
            hs.ellipse(cv, x, y + 1, 6.6, 5.4, BRN, flat=OUT)
        for i, (x, y) in enumerate(ends):
            hs.ellipse(cv, x, y + 1, 5.6, 4.4, BRN, flat=GREEN)
            for k in range(4):
                cv.set(int(x - 3 + k), int(y - 2 + (k == 0)), GOLD)
            cv.set(int(x + 1), int(y + 1), SOFT if i % 2 else WHITE), cv.set(int(x + 2), int(y + 1), SOFT if i % 2 else WHITE), cv.set(int(x - 2), int(y + 2), WHITE)


def arms(cv, pose):
    """two roots for arms: 0 at rest on the ground, 1 raised like claws, their thorns out"""
    for s in (-1, 1):
        for p, r in (((((9, 56), (18, 50), (22, 61), (30, 61)), 4.2),) if pose == 0 else
                     ((((8, 58), (15, 54), (18, 61), (25, 61)), 3.4), (((17, 48), (34, 52), (27, 30), (25, 13)), 4.2))):
            pts = curve([(32 + s * a, b) for a, b in p], 40)
            tube(cv.set, pts, r, 1.5, (BRN[0], BRN[1], BRN[3]), OUT)
        if pose:
            x, y = 32 + s * 25, 13
            for dx, dy in ((-3, -5), (1, -7), (4, -4)):         # its claws
                hs.capsule(cv, x, y, x + s * dx, y + dy, 1.7, BRN, flat=OUT)
            for dx, dy in ((-3, -5), (1, -7), (4, -4)):
                hs.capsule(cv, x, y, x + s * dx, y + dy, 0.8, BRN, flat=VIO)
                cv.set(int(x + s * dx), int(y + dy), WHITE)


def boss5(f):
    """asleep, awake, attacks, soft (its core open: stomp), hit"""
    cv = Canvas(64, 64)
    tones = (BRN[0], BRN[1], BRN[2])
    if f == 0:                                                  # asleep: grey and shut
        twigs(cv, 4), arms(cv, 0)
        heart(cv, 1.05, (BRN[1], BRN[2], BRN[3]))
        for x in (24, 40):
            for k in range(-5, 6):
                y = 41 + (0 if abs(k) == 5 else 1 if abs(k) > 2 else 2)
                cv.set(x + k, y, INK), cv.set(x + k, y + 1, INK)
        for k in range(-3, 4):
            cv.set(32 + k, 52 - (abs(k) < 2), INK)
    elif f in (1, 2):
        twigs(cv, 1 if f == 1 else 0, 1.0 if f == 1 else 0.62), arms(cv, f - 1)
        heart(cv, 1.0, tones, RED if f == 1 else EMBER)
        for s in (-1, 1):                                       # its eyes: great, an ember in each
            x = 32 + s * 8.8
            hs.ellipse(cv, x, 37, 7.2, 7.6, BRN, flat=INK), hs.ellipse(cv, x, 37, 6.0, 6.4, BRN, flat=WHITE)
            hs.ellipse(cv, x - 1.4, 38, 3.6, 4.2, BRN, flat=RED if f == 1 else EMBER), hs.ellipse(cv, x - 1.4, 38, 1.8, 2.6, BRN, flat=INK)
            hs.capsule(cv, x - s * 8, 33, x + s * 8, 27.0, 2.8, BRN, flat=INK), hs.capsule(cv, x - s * 7.4, 32.6, x + s * 7.4, 27.1, 1.8, BRN, flat=RED)
        if f == 1:
            for k in range(-7, 8):
                y = 50 + (abs(k) > 4) + (k & 1)
                cv.rect(32 + k, y, 32 + k, y + 1, INK)
        else:                                                   # it roars
            hs.ellipse(cv, 32, 52.0, 8.6, 6.6, BRN, flat=INK), hs.ellipse(cv, 32, 54.0, 6.0, 3.6, BRN, flat=RED), hs.ellipse(cv, 32, 55.4, 3.4, 1.8, BRN, flat=EMBER)
            for k in (-6, -3, 1, 4):
                for j in range(3):
                    cv.rect(32 + k + j // 2, 46 + j + abs(k) // 4, 34 + k - (j + 1) // 2, 46 + j + abs(k) // 4, DUST[0])
    else:
        hit = f == 4
        arms(cv, 0)
        heart(cv, 1.16 if not hit else 1.42, (DUST[0], BRN[0], BRN[1]), SOFT)
        top = 29 if not hit else 36                             # its core, open and pink, a green shoot in it
        hs.ellipse(cv, 32, top, 17, 8.4, BRN, flat=OUT)
        for k in range(-5, 6):
            hs.capsule(cv, 32 + k * 2.0, top + 3, 32 + k * 3.2, top - 7 + abs(k) * 1.1, 2.1, BRN, flat=SOFT if k % 2 == 0 else WHITE)
        hs.ellipse(cv, 32, top + 1.5, 11, 3.6, BRN, flat=SOFT), hs.ellipse(cv, 32, top + 1, 6, 1.8, BRN, flat=GOLD)
        if not hit:
            hs.capsule(cv, 32, top, 32, top - 14, 1.0, BRN, flat=GREEN)
            for s in (-1, 1):
                hs.ellipse(cv, 32 + s * 4, top - 15, 4.2, 2.2, BRN, flat=GREEN)
            swirl(cv, 23.5, 43, 6.2), swirl(cv, 40.5, 43, 6.2)
            hs.ellipse(cv, 32, 54, 4.2, 2.8, BRN, flat=INK), hs.ellipse(cv, 32, 55, 2.6, 1.4, BRN, flat=RED)
        else:
            for x in (23, 40):
                for k in range(-4, 5):
                    for t in (0, 1):
                        cv.set(x + k + t, 47 + k, INK), cv.set(x + k + t, 47 - k, INK)
            hs.ellipse(cv, 32, 55, 5.0, 3.4, BRN, flat=INK), hs.ellipse(cv, 32, 56, 3.2, 1.8, BRN, flat=RED)
    cv.outline(OUT)
    return cv


def boss5_flower():
    """healed: the tree's heart, its boughs in leaf, itself a great blossom"""
    cv = Canvas(64, 64)
    twigs(cv, 5, 0.86, 1), arms(cv, 0)
    for r, n, l, w, o, c in ((16.5, 12, 7.4, 5.0, 0.5, WHITE), (12.5, 10, 6.0, 4.4, 0.0, SOFT)):
        for k in range(n):
            a = (k + o) * 2 * math.pi / n - math.pi / 2
            x, y = 32 + math.cos(a) * r, 38 + math.sin(a) * r * 0.97
            oval(cv, x, y, l + 1, w, a, BRN[3]), oval(cv, x, y, l, w - 1.1, a, c)
            oval(cv, x + math.cos(a) * 2.5, y + math.sin(a) * 2.5, l * 0.45, 1.1, a, SOFT if c == WHITE else GOLD)
    hs.ellipse(cv, 32, 38.5, 13.2, 12.4, BRN, flat=BRN[3])
    hs.ellipse(cv, 32, 38.5, 12.2, 11.4, [DUST[0], BRN[0], BRN[0], BRN[1]])
    for x in (26, 38):                                          # large happy eyes
        hs.ellipse(cv, x, 36.5, 3.0, 4.2, BRN, flat=INK), cv.rect(x - 2, 34, x - 1, 35, WHITE), cv.set(x + 1, 39, WHITE)
    for k in range(-5, 6):
        cv.set(32 + k, 43 + (0 if abs(k) > 3 else 1 if abs(k) > 1 else 2), INK)
    cv.rect(30, 44, 34, 44, RED)
    for x in (20, 41):
        cv.rect(x, 41, x + 2, 42, SOFT)
    cv.outline(OUT)
    return cv


def root(f):
    """a root of its: only the tip (it is about to come), whole. Violet thorns: not to be touched"""
    cv = Canvas(24, 48)
    if f == 0:
        tube(cv.set, curve(((12, 48), (12, 44), (10, 40), (12, 35)), 20), 3.6, 0.8, (BRN[0], BRN[1], BRN[3]))
        cv.set(12, 34, VIO), cv.set(12, 35, VIO), cv.set(11, 35, VIO), cv.set(12, 33, WHITE)
    else:
        pts = curve(((12, 50), (4, 34), (20, 22), (11, 3)), 60)
        tube(cv.set, pts, 5.4, 1.0, (BRN[0], BRN[1], BRN[3]))
        for i, s in ((14, 1), (22, -1), (31, 1), (39, -1), (47, 1)):
            x, y = pts[i]
            r = 5.4 - 4.4 * i / 60.0
            for k in range(5):
                for w in range(-(4 - k) // 2 - 1, (4 - k) // 2 + 2):
                    cv.set(int(x + s * (r + k - 0.6)), int(y - k * 0.7 + w * 0.7), VIO if k < 4 else WHITE)
        for y in range(2, 8):
            for x in range(24):
                if cv.p[y][x]:
                    cv.p[y][x] = VIO
        cv.set(int(pts[-1][0]), 1, WHITE)
        for i in range(8, 40, 7):                               # wrinkles
            x, y = pts[i]
            for k in range(-2, 2):
                cv.set(int(x + k), int(y), BRN[2])
    cv.outline(OUT)
    for x, y, c in ((5, 46, 1), (7, 44, 0), (17, 45, 0), (19, 46, 1), (4, 47, 1), (6, 47, 0), (8, 47, 1), (16, 47, 1), (18, 47, 0), (20, 47, 1), (7, 46, 1), (17, 46, 1)):      # earth thrown up
        cv.set(x, y, DUST[c])
    if f == 0:
        for x, y in ((6, 39), (18, 38), (4, 42), (20, 42)):
            cv.set(x, y, DUST[0]), cv.set(x, y + 1, DUST[1])
    return cv


DRAW = {"diver": diver, "dust": dust, "boss5": boss5, "boss5_flower": lambda f: boss5_flower(), "root": root}
