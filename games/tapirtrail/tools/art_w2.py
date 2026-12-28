"""Tapir Trail art: world 2, the dry river: clay, reeds, water (what may stand here: art_worlds.py).
MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.

The land: a river bed. Dry it is a crust of mud in cracked plates over layers of pale clay with round river stones in them; awake
it is cushions of wet moss, sedge and reed mace. Its branch is a bundle of reeds, its thorns are broad violet stakes.
In the hills the last colour of each palette is the river's: dry it is pale mud, awake it is water."""
import math

import art_heroes as AH
import art_land as land
import house_style as hs

Canvas = hs.Canvas
pal, rgb = land.pal, land.rgb
O, E1, E2, E3, E4, S1, S2, G1, G2, G3, T1, T2, FP, FW, FY = land.LAND[0]

# ---- palettes: the river, the grotto, the lake in the evening ---------------------------------------------------------------------------
GREENS = (0xc0f078, 0x3cc078, 0x168068)
THORN = (0xdc88e8, 0x8a42a4)
LAND = [pal(0x3a2838, 0xecccac, 0xcca286, 0xb08470, 0x8a625c, 0xfff0cc, 0xe0bc92, *GREENS, *THORN, 0xf888b0, 0xfffaf0, 0xffd850),
        pal(0x10203c, 0x9cc4cc, 0x6c9cac, 0x4c7c90, 0x365c74, 0xd4ece0, 0x8cb8bc, 0xa8f8b0, 0x30c49c, 0x127c80, *THORN, 0xf890c0, 0xfffaf0, 0xffe070),
        pal(0x2c1830, 0xe0a890, 0xb87e78, 0x946068, 0x6c4254, 0xffdca4, 0xe09c74, 0xc8ec74, 0x44b470, 0x1c7464, *THORN, 0xf87ca4, 0xfff4e4, 0xffd050)]
SKY = [(0xd8bcb0, 0xfcf0d4, 0x44b8ec, 0xd8fcf0), (0x587c94, 0xb0ccc4, 0x2894b4, 0xb0f4dc), (0xa8648c, 0xfcc89c, 0x5c64c0, 0xffc4b4)]
FAR = [(pal(0xf4e0c4, 0xe8ccb0, 0xdcbc9f, 0xf0d8b8), pal(0xd4f4d0, 0xaee4c4, 0x90d4b0, 0x70d8f0)),
       (pal(0x9cb8bc, 0x88a8b0, 0x7898a4, 0x94b4b8), pal(0xa0e8d8, 0x80d4cc, 0x68c0c0, 0xc4fcf0)),
       (pal(0xe0a090, 0xcc8a8a, 0xb87a84, 0xd89488), pal(0xe0a8c0, 0xb890c0, 0x9c7eb4, 0xffd8c0))]
MID = [(pal(0xe8c8a0, 0xd8b48e, 0xc6a07e, 0xb48c70, 0xa07a64, 0xe0c098), pal(0x98dc84, 0x6cc87c, 0x50b078, 0x3a9870, 0x2c8064, 0x58ccec)),
       (pal(0x84a4ac, 0x7090a0, 0x607e92, 0x527084, 0x466276, 0x7c9ca8), pal(0x88dcc4, 0x64c4b8, 0x4cacac, 0x3c949c, 0x307e8a, 0xa0f4ec)),
       (pal(0xc48480, 0xb0727a, 0x9c6272, 0x885468, 0x74465e, 0xbc7c7c), pal(0x88b080, 0x6c9c84, 0x588684, 0x48707e, 0x3c5c74, 0xf8b4b8))]
# 1 outline, 2 white, 3-6 water, light to dark
EXTRA = [pal(0x1c5c80, 0xffffff, 0xc4fcf4, 0x8cecec, 0x74dee6, 0x38b4d4),
         pal(0x14507c, 0xffffff, 0xb8fce8, 0x74ecdc, 0x5cdcd4, 0x24b0c0),
         pal(0x2c5488, 0xffffff, 0xe0fcf4, 0xa0ecec, 0x88dee8, 0x54acd4)]
_, XW, X1, X2, X3, X4 = EXTRA[0]


# ---- the ground --------------------------------------------------------------------------------------------------------------------------------
LAYER = (0, 0, 1, 1, 1, 0, 0, 0, 0, -1, -1, -1, 0, 0, 0, 0)     # how a layer of clay runs up and down: the same in every cell, so cells join


def clay():
    """a 32 x 32 patch: layers of clay, a joint each eight pixels; in each cell other stones, a shell"""
    cv = Canvas(32, 32)
    cv.rect(0, 0, 31, 31, E3)
    for x in range(32):
        for base, gap in ((4, 5), (12, 12)):
            for q in (0, 16):
                y = base + q + LAYER[(x + base) % 16]
                if (x + gap) % 16 > 4:
                    cv.p[y][x] = E4
                    if (x + gap) % 16 in (8, 9, 10, 11):
                        cv.p[y + 1][x] = E2
    for x, y, w, h in ((3, 7, 6, 4), (27, 13, 4, 3), (5, 24, 4, 3), (24, 23, 7, 4)):
        for dy in range(h):
            for dx in range(w):
                if (dx in (0, w - 1)) and dy in (0, h - 1):
                    continue
                cv.p[y + dy][x + dx] = E1 if dy == 0 or (dy == 1 and dx == 1) else E4 if dy == h - 1 else E2
    for dx, dy, c in ((1, 0, E1), (2, 0, E1), (0, 1, E1), (3, 1, E2), (0, 2, E1), (2, 2, E4), (3, 2, E2), (1, 3, E2), (2, 3, E2), (1, 1, E4), (2, 1, E1), (1, 2, E1)):
        cv.p[27 + dy][10 + dx] = c                      # a snail's shell
    return cv


def cut(cv, x, y):
    t = Canvas(8, 8)
    for dy in range(8):
        for dx in range(8):
            t.p[dy][dx] = cv.p[y + dy][x + dx]
    return t


def cell(base, top, left, right, bottom, look):
    """a cell of ground with open sides: top (1 dry, 2 awake), left, right, bottom"""
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            cv.p[y][x] = base.p[y + 16 * look][x]
    for y in range(16):                                         # the sides: each layer a round shelf, its joint a notch
        notch = y in (4, 12)
        if left:
            cv.p[y][0], cv.p[y][1], cv.p[y][2] = (None, O, E4) if notch else (O, E1, E2 if y % 8 in (6, 7, 0) else E1)
        if right:
            cv.p[y][15], cv.p[y][14], cv.p[y][13] = (None, O, E4) if notch else (O, E4, E3)
    if bottom:
        for x in range(16):
            cv.p[15][x], cv.p[14][x], cv.p[13][x] = O, E4, E4 if x % 5 < 3 else E3
    if top == 1:                                                # plates of dry mud, their corners curled up, cracks between them
        for x in range(16):
            d = min(abs(x - c) for q in (-16, 0, 16) for c in ((4 + q, 12 + q), (1 + q, 9 + q))[look])
            for y in range(7):
                cv.p[y][x] = O if y == 0 or (d == 0 and y < 6) else S1 if y < 3 else S2 if y < 5 else E4 if y == 5 and d > 1 else cv.p[y][x]
            if d == 1:
                cv.p[1][x], cv.p[5][x] = S1, E4
                cv.p[4][x] = E4
    if top == 2:                                                # cushions of moss
        for x in range(16):
            m, w = ((x + 2) % 16, 10) if (x + 2) % 16 < 10 else ((x + 2) % 16 - 10, 6)
            if look:
                m, w = (x % 16, 7) if x % 16 < 7 else (x % 16 - 7, 9)
            u = abs(m + 0.5 - w / 2.0) / (w / 2.0)
            hang = int(round(3.4 + (3.6 if w > 7 else 2.4) * math.sqrt(max(0.0, 1 - u * u))))
            for y in range(hang + 1):
                cv.p[y][x] = O if y == 0 else G3 if y == hang or (u > 0.8 and y > 2) else G1 if y < (4 if u < 0.6 and m < w / 2.0 else 3) - (u > 0.6) else G2
            if hang < 15:
                cv.p[hang + 1][x] = E4
    if top:
        for side, x in ((left, 0), (right, 15)):
            if side:
                cv.p[0][x] = None
                for y in range(1, 6):
                    cv.p[y][x] = O
    for side, x in ((left, 0), (right, 15)):
        if bottom and side:
            cv.p[15][x] = None
            cv.p[14][x], cv.p[14][x + (1 if x == 0 else -1)] = O, O
    return cv


def blades(k, parts, mace=None, flower=None, short=0):
    """what stands on the ground: k 0 dry, 1 awake; parts (x, height, lean); a reed mace's head; a flower"""
    cv = Canvas(8, 8)
    for i, (x, h, lean) in enumerate(parts):
        for j in range(max(1, h - short)):
            X = x + (lean if j > h // 2 else 0)
            if 0 <= X < 8:
                cv.p[7 - j][X] = (S1 if j > h // 2 else S2) if k == 0 else (G1 if j > h // 2 else G2 if i & 1 else G3)
    if short:
        return cv
    if mace:
        x, y = mace
        cv.rect(x, y, x + 1, y + 2, E4 if k else E3)
        cv.set(x, y, E2 if k else E1), cv.set(x, y - 1, G1 if k else S2)
    if flower:                                                  # an iris: three petals, a light heart
        x, y, c = flower
        for dx, dy in ((-1, -1), (1, -1), (-1, 0), (1, 0), (0, 1), (0, 0)):
            cv.set(x + dx, y + dy, c)
        cv.set(x, y, FY if c != FY else FW)
    return cv


def ground():
    base = clay()
    names, out = [], []

    def add(n, t):
        names.append(n), out.append(t)

    add("clear", Canvas(8, 8))
    for y in range(4):
        for x in range(4):
            add("earth%d" % (y * 4 + x), cut(base, x * 8, y * 8))
    for look in (0, 1):
        for top in (0, 1, 2):
            for side in (0, 1):
                if top or side:
                    cv = cell(base, top, side, side, 0, look)
                    add("t%d%d%dl" % (look, top, side), cut(cv, 0, 0)), add("t%d%d%dr" % (look, top, side), cut(cv, 8, 0))
        for bottom, side in ((0, 1), (1, 0), (1, 1)):
            cv = cell(base, 0, side, side, bottom, look)
            add("b%d%d%dl" % (look, bottom, side), cut(cv, 0, 8)), add("b%d%d%dr" % (look, bottom, side), cut(cv, 8, 8))
    cv = Canvas(16, 16)                                         # the open inside of the ground: the layers in the dark
    for y in range(16):
        for x in range(16):
            v = y - LAYER[x]
            cv.p[y][x] = O if v in (3, 11) and x % 8 != 5 or (v + x // 4) % 8 == 6 and x % 4 == 1 else E4
    for q in range(4):
        add("back%d" % q, cut(cv, q % 2 * 8, q // 2 * 8))
    add("dry0", blades(0, [(1, 3, -1), (3, 6, 0), (6, 3, 1)])), add("dry1", blades(0, [(2, 7, 0), (5, 3, 1)], (2, 1)))
    add("dry2", blades(0, [(1, 2, 0), (4, 2, 1)])), add("dry3", blades(0, [(5, 4, 1), (3, 5, -1), (6, 2, 0)]))
    green = [([(1, 5, -1), (3, 7, 0), (5, 6, 1), (7, 3, 0)], None, None), ([(0, 3, 0), (3, 7, 0), (6, 5, 1), (1, 5, -1)], (3, 1), None),
             ([(1, 3, 0), (4, 5, 0), (6, 4, 1)], None, (4, 2, FP)), ([(0, 4, 0), (5, 7, 0), (3, 4, -1), (7, 3, 0)], (5, 1), None),
             ([(2, 5, -1), (5, 5, 0), (7, 3, 0)], None, (5, 2, FW)), ([(1, 5, 0), (3, 3, 0), (6, 5, 1)], None, (2, 2, FY))]
    for i, (b, m, f) in enumerate(green):
        add("green%d" % i, blades(1, b, m, f))
    add("sprout0", blades(1, green[0][0], short=3)), add("sprout1", blades(1, green[1][0], short=3))
    for k in (0, 1):                                            # a bundle of reeds, tied twice; awake it shoots again
        cv = Canvas(32, 8)
        for x in range(32):
            a, b, c = (S1, S2, E3) if not k else (G1, G2, G3)
            node, node2 = x in (11, 21), x in (4, 16, 28)
            for y, col in enumerate((O, a, b, c, b if not k else G2, c)):
                cv.p[y][x] = col
            cv.p[5][x], cv.p[6][x] = E4 if not k else G3, O
            if node:
                cv.p[1][x], cv.p[2][x] = b, c
            if node2:
                cv.p[4][x], cv.p[5][x] = c, O
        for x in (7, 24):                                       # the ties
            for y in range(1, 6):
                cv.p[y][x], cv.p[y][x + 1] = E2 if not k else E1, E4
        for x, s in ((0, 1), (31, -1)):                         # the ends: cut, one reed longer than the other
            for y in range(7):
                cv.p[y][x] = O if y in (1, 2) else None
            cv.p[0][x + s] = O
            for y in (3, 4, 5, 6):
                cv.p[y][x + s] = O if y < 6 else None
            cv.p[6][x + 2 * s] = O
        if k:
            for x, d in ((13, 1), (19, -1), (28, 1)):
                for i, y in enumerate((6, 7, 7)):
                    cv.set(x + i * d, y, G2 if i else G3)
        for q in range(4):
            add("branch%d%d" % (k, q), cut(cv, q * 8, 0))
    cv = Canvas(16, 16)                                         # broad stakes, like a water nut's horns
    for x0, h, w, lean in ((2, 9, 4, -1.5), (13, 9, 4, 1.5), (5, 13, 5, -1), (11, 14, 5, 1)):
        for j in range(h):
            half = w * (1 - j / float(h)) / 2.0
            mid = x0 + 0.5 + lean * j / h
            for x in range(16):
                if abs(x + 0.5 - mid) <= half + 0.25:
                    cv.p[15 - j][x] = FW if j >= h - 3 else T1 if x + 0.5 < mid else T2
        for j in range(h):                                      # its dark edge, so that it stands before the next
            X = int(math.floor(x0 + 0.5 + lean * j / h + w * (1 - j / float(h)) / 2.0 + 0.25))
            if 0 <= X < 16 and cv.p[15 - j][X] is not None and j < h - 3:
                cv.p[15 - j][X] = O
    cv.outline(O)
    for q in range(4):
        add("thorn0%d" % q, cut(cv, q % 2 * 8, q // 2 * 8))
    cv = Canvas(16, 16)                                         # and in flower: two lotus blossoms on their leaves
    for x, y in ((4, 7), (12, 10)):
        for j in range(y, 16):
            cv.set(x, j, G2)
        for dx, dy, c in ((0, -4, FW), (0, -3, FP), (-1, -3, FP), (1, -3, FP), (-1, -2, FW), (0, -2, FY), (1, -2, FW), (-2, -2, FP), (2, -2, FP), (-3, -2, FP), (3, -2, FP),
                          (-2, -1, FW), (-1, -1, FP), (0, -1, FW), (1, -1, FP), (2, -1, FW), (-3, -1, FP), (3, -1, FP), (-1, 0, FP), (0, 0, FP), (1, 0, FP), (-2, 0, FP), (2, 0, FP)):
            cv.set(x + dx, y + dy, c)
    for x in range(16):
        if x % 9 < 7:
            cv.set(x, 14, G1), cv.set(x, 15, G2)
    for q in range(4):
        add("thorn1%d" % q, cut(cv, q % 2 * 8, q // 2 * 8))
    for k, bits in enumerate(((0x88, 0x00, 0x22, 0x00), (0xaa, 0x55, 0xee, 0x55), (0xff, 0xdd, 0xff, 0x77), (0xff,) * 4)):
        cv = Canvas(8, 8)
        for y in range(8):
            for x in range(8):
                if bits[y % 4] >> (7 - x) & 1:
                    cv.p[y][x] = O
        add("pit%d" % k, cv)
    t = Canvas(8, 8)
    t.rect(0, 0, 7, 7, E4)
    add("deep", t)
    return names, out


# ---- water ------------------------------------------------------------------------------------------------------------------------------------------
def named(name, cv):
    return [("%s%d" % (name, y * (cv.w // 8) + x), cut(cv, x * 8, y * 8)) for y in range(cv.h // 8) for x in range(cv.w // 8)]


def extras():
    out = []
    crest = (2, 1, 1, 1, 2, 3, 3, 3)
    for f in range(2):
        cv = Canvas(16, 8)
        for x in range(16):
            h = crest[(x + f * 4) % 8]
            for y in range(h, 8):
                cv.p[y][x] = X4 if y == h else XW if y == h + 1 else X1 if y < h + 3 else X2
            if (x + f * 8) % 16 in (3, 4, 5, 6):
                cv.p[6][x] = X1
        out += named("surf%d_" % f, cv)
    cv = Canvas(16, 16)
    cv.rect(0, 0, 15, 15, X2)
    for x, y, n, c in ((2, 3, 5, X1), (7, 4, 3, X1), (9, 11, 5, X3), (14, 12, 4, X3), (1, 10, 3, X3)):
        for i in range(n):
            cv.p[y][(x + i) % 16] = c
    return out + named("water", cv)


# ---- the hills behind -------------------------------------------------------------------------------------------------------------------------------------
W, F, M = land.W, land.FAR[0][0], land.MID[0][0]
wave, put, blob = land.wave, land.put, land.blob


def river():
    """far: terraces the river has cut, falls down them, the river itself; mid: its bank, pools, boulders, reed mace"""
    far, mid = Canvas(W, 160), Canvas(W, 144)
    steps = [(0, 40), (40, 24), (112, 32), (144, 48), (208, 56), (256, 40), (288, 24), (320, 8), (392, 24), (424, 48), (472, 48)]
    tops = [next(h for a, h in reversed(steps) if a <= x) for x in range(W)]
    for x in range(W):
        near = min(((x - a) % W, h) for a, h in steps)[0]
        ahead = min((a - x) % W for a, _h in steps if (a - x) % W)
        t = tops[x]
        up = tops[(x - 8) % W] > t                              # a step up to the right: its corner is round
        dn = tops[(x + 8) % W] > t
        t += (3, 1, 0, 0)[near] if up and near < 4 else (0, 3, 1, 0, 0)[ahead] if dn and ahead < 4 else 0
        for y in range(t, 160):
            v = (y - 24) % 16
            far.p[y][x] = F[0] if y < t + 3 else F[2] if v == 15 or (v == 7 and x % 16 < 9) else F[1]
        if up and near in (0, 1):
            for y in range(t + 3, tops[(x - 8) % W]):
                far.p[y][x] = F[0]
        if dn and ahead in (1, 2):
            for y in range(t + 3, tops[(x + 8) % W]):
                far.p[y][x] = F[2]
    for x0, w in ((72, 10), (348, 14), (304, 6), (124, 6)):     # the falls
        for dx in range(w):
            for y in range(tops[x0] + 1, 72):
                put(far, x0 + dx, y, F[3] if dx % 5 != 3 or y % 8 > 5 else F[0])
    for x in range(W):                                          # the river and the plain before it
        a, b = 64 + wave(x, ((3, 2, 0), (2, 5, 1))), 78 + wave(x, ((4, 3, 2), (2, 4, 0)))
        for y in range(int(a), 160):
            far.p[y][x] = F[0] if y < a + 1 else F[3] if y < b else F[0] if y < b + 2 else F[2] if y < b + 26 else F[1]
        if (x // 12) % 3 == 0:
            far.p[int(a) + 5][x] = F[0]
    for x in range(W):
        t = 26 + wave(x, ((6, 2, 4), (3, 3, 2)))
        land.fill(mid, x, t, M[1], M[0])
        land.fill(mid, x, 62 + wave(x, ((6, 3, 1), (3, 7, 0))), M[2], M[1])
        land.fill(mid, x, 104 + wave(x, ((4, 4, 0), (2, 8, 0))), M[3], M[2])
    for x, y, rx, ry in ((58, 44, 34, 6), (208, 44, 40, 7), (330, 45, 30, 5), (450, 42, 36, 6), (140, 84, 40, 6), (392, 86, 44, 7)):
        blob(mid, x, y - 1, rx + 3, ry + 2, M[3]), blob(mid, x, y + 1, rx + 2, ry + 1, M[0]), blob(mid, x, y, rx, ry, M[5])
        for d in range(-rx // 2, rx // 3):
            put(mid, x + d, y - 2, M[0])
    for x, y, r in ((104, 32, 11), (120, 36, 7), (284, 30, 13), (268, 36, 7), (404, 34, 10), (506, 32, 8), (24, 78, 10), (260, 76, 12)):
        blob(mid, x, y, r + 1, r * 0.75 + 1, M[4]), blob(mid, x, y, r, r * 0.75, M[2], M[0]), blob(mid, x + r * 0.2, y + r * 0.25, r * 0.7, r * 0.4, M[3])
    for i, x0 in enumerate((8, 92, 164, 244, 300, 372, 428, 484)):       # reed mace
        foot = int(26 + wave(x0, ((6, 2, 4), (3, 3, 2)))) + 6
        for k in range((6, 5, 7, 5, 6, 5, 7, 4)[i]):
            x, h, lean = x0 + k * 5 - 12, (31, 21, 34, 27, 18, 32, 24)[(i * 2 + k) % 7], (k - 2.5) * 1.5
            for j in range(h):
                X = x + lean * (j / float(h)) ** 2
                put(mid, X, foot - j, M[3]), put(mid, X + 1, foot - j, M[4])
            if k % 2 == 0:
                X = x + lean * 0.86
                blob(mid, X + 0.5, foot - h + 3, 2, 5, M[4], M[3])
                put(mid, x + lean, foot - h - 3, M[3])
            else:                                               # a leaf that bends over
                for j in range(11):
                    d = 1 if lean > 0 else -1
                    X, Y = x + lean + d * j, foot - h + (j * j) / 11.0
                    put(mid, X, Y, M[3]), put(mid, X, Y + 1, M[3] if j < 7 else M[4])
    return far, mid


def grotto():
    """far: great arches, falls and a lake behind them; mid: pillars grown from drops, still pools"""
    far, mid = Canvas(W, 160), Canvas(W, 144)
    for x in range(W):
        t = 12 + wave(x, ((7, 2, 0), (4, 5, 1)))
        for y in range(max(0, int(t)), 160):
            far.p[y][x] = F[0] if y < t + 3 else F[1]
    for i, (x0, w, h) in enumerate(((58, 38, 62), (160, 26, 44), (262, 44, 66), (376, 30, 50), (462, 24, 40))):
        for dx in range(-w - 4, w + 5):
            for y in range(4, 86):
                u = dx / float(w)
                r = math.hypot(u, max(0.0, (84 - h * 0.45 - y) / (h * 0.55)))
                if r < 1:
                    far.p[y][(x0 + dx) % W] = None
                elif r < 1 + 5.0 / w:
                    far.p[y][(x0 + dx) % W] = F[0] if dx > 0 else F[2]
        fx = x0 + (8 if i % 2 else -10)                         # a fall in each second arch
        if i % 2 == 0:
            for dx in range(9):
                for y in range(84 - h + 2, 84):
                    if far.p[y][(fx + dx) % W] is None:
                        far.p[y][(fx + dx) % W] = F[3] if dx % 4 != 2 or y % 8 < 5 else F[0]
    for x in range(W):
        a = 74 + wave(x, ((2, 4, 0), (1, 9, 1)))
        b = 88 + wave(x, ((3, 3, 2),))
        for y in range(int(a), 160):
            far.p[y][x] = F[0] if y < a + 1 else F[3] if y < b else F[2]
        if (x // 10) % 4 == 1:
            far.p[int(a) + 6][x] = F[0]
        t = 36 + wave(x, ((6, 3, 2), (3, 7, 0)))
        land.fill(mid, x, t, M[1], M[0])
        land.fill(mid, x, t + 40 + wave(x, ((5, 5, 1),)), M[3], M[2])
    for x, h, w in ((30, 50, 12), (50, 28, 8), (126, 34, 9), (146, 56, 13), (222, 26, 8), (292, 46, 11), (310, 30, 8), (386, 54, 13), (408, 34, 9), (470, 26, 9)):
        for k in range(h):                                      # rings of stone, one on the other, thinner and thinner
            r = max(1.0, w * (1 - k / float(h)) ** 0.75 + (1.2 if k % 9 > 5 else 0))
            for dx in range(-int(r), int(r) + 1):
                put(mid, x + dx, 56 - k, M[4] if k % 9 == 5 else M[0] if dx < -r * 0.35 else M[2] if dx < r * 0.45 else M[3])
    for x, y, rx in ((88, 58, 28), (186, 60, 26), (256, 56, 20), (348, 60, 26), (438, 58, 24)):
        blob(mid, x, y, rx + 2, 7, M[3]), blob(mid, x, y + 1, rx, 5, M[5])
        for d in range(-rx // 2, rx // 4):
            put(mid, x + d, y - 1, M[0])
    return far, mid


def hills(kind):
    return river() if kind == "river" else grotto()


# ---- sprites ----------------------------------------------------------------------------------------------------------------------------------------------------
K = (36, 20, 52)                                                # outline and ink
N1, N2, N3 = (242, 194, 134), (188, 122, 82), (116, 68, 66)      # a dry nut's shell
V1, V2, V3 = (226, 146, 236), (150, 76, 182), (90, 46, 124)      # violet: what no foot may touch
CR, WH, RD, PK = (255, 238, 206), (255, 255, 255), (244, 84, 84), (255, 158, 180)
L1, L2, L3 = (180, 234, 108), (74, 184, 104), (28, 114, 94)
BL = (140, 230, 250)
PAL = [K, N1, N2, N3, V1, V2, V3, CR, WH, RD, PK, L1, L2, L3, BL]
NUT, VIO, LEAF, SOFT = [N1, N2, N2, N3], [V1, V2, V2, V3], [L1, L2, L2, L3], [CR, PK, PK, PK]


def dots(cv, pts, c):
    for x, y in pts:
        cv.set(int(x), int(y), c)


def horn(cv, pts, r0, r1, ramp, tip=None, part=0.72):
    """a curved horn through three points, thinner and thinner; its tip light"""
    (ax, ay), (bx, by), (cx, cy) = pts
    n = 40
    for i in range(n + 1):
        t = i / float(n)
        x = (1 - t) ** 2 * ax + 2 * t * (1 - t) * bx + t * t * cx
        y = (1 - t) ** 2 * ay + 2 * t * (1 - t) * by + t * t * cy
        r = r0 + (r1 - r0) * t
        hs.ellipse(cv, x, y, r, r, ramp, flat=tip if tip and t > part else None)


def big_eye(cv, x, y, rx, ry, look=(-1, 0), brow=0):
    """a large eye; brow: -1 its brow falls to the right, 1 to the left (cross, both towards the nose), 0 none"""
    hs.ellipse(cv, x, y, rx + 1, ry + 1, NUT, flat=K)
    hs.ellipse(cv, x, y, rx, ry, NUT, flat=WH)
    px, py = x + look[0] * rx * 0.4, y + look[1] * ry * 0.4
    hs.ellipse(cv, px, py, rx * 0.52, ry * 0.58, NUT, flat=K)
    cv.set(int(px - rx * 0.2), int(py - ry * 0.35), WH)
    if brow:
        hs.capsule(cv, x - rx - 1, y - ry - 0.5 + (1.8 if brow > 0 else -1.8), x + rx + 1, y - ry - 0.5 + (-1.8 if brow > 0 else 1.8), 1.3, NUT, flat=RD)


def dizzy(cv, x, y, r=3):
    for k in range(-r, r + 1):
        dots(cv, ((x + k, y + k), (x + k + 1, y + k), (x + k, y - k), (x + k + 1, y - k)), K)


def hero_swim(f):
    """it paddles, its snout up out of the water"""
    cv = Canvas(32, 32)
    ph = f * math.pi / 2
    b = (0.0, -0.7, 0.0, 0.7)[f]
    for x, k, o in ((8, 1, math.pi), (18, 1, 0.5), (6, 0, 0.0), (17, 0, math.pi + 0.5)):
        s, c = math.sin(ph + o), math.cos(ph + o)
        AH.leg(cv, x, 24 + b, x - 0.8 + s * 4.0, 28.6 + b - max(0.0, c) * 2.6, k)
    AH.body(cv, 12.5, 21.0, b, 1.05)
    AH.head(cv, 21.0, 16.5 + b, ((5.0, -4.0), (5.6, -10.0 - b)), "open", ear=(0, 1, 0, 0)[f])
    cv.outline(AH.OUT)
    return cv


def eyes(cv, x, y, gap=5):
    """two large cross eyes that look left"""
    for i in (0, 1):
        ex = x + i * gap
        cv.rect(ex, y, ex + 2, y + 3, WH)
        cv.set(ex, y + 1, K), cv.set(ex, y + 2, K), cv.set(ex + 1, y + 2, K), cv.set(ex + 1, y + 1, K)
    dots(cv, ((x + 1, y - 1), (x + 2, y), (x + gap, y), (x + gap + 1, y - 1), (x, y - 1), (x + gap + 2, y - 1)), RD)


def skipper(f):
    """a dry nut that skates on the water, four long legs spread wide"""
    cv = Canvas(24, 24)
    b = (0, 1, 1, 0)[f]
    s = (2, 1, -1, 0)[f]
    for d, x, reach in ((-1, 9, 8 - s), (1, 15, 8 + s), (-1, 10, 4 + s * 0.5), (1, 14, 4 - s * 0.5)):
        kx, ky = x + d * reach * 0.62, 12.5 + b + (0 if reach > 6 else 2)
        hs.capsule(cv, x, 14 + b, kx, ky, 0.9, NUT, flat=N3)
        hs.capsule(cv, kx, ky, x + d * reach, 21, 0.9, NUT, flat=N3)
    hs.ellipse(cv, 12, 11.5 + b, 7.0, 6.2, NUT)
    hs.ellipse(cv, 12, 6.4 + b, 5.0, 2.2, NUT, flat=N3)          # its cap, a dry stalk on it
    hs.ellipse(cv, 11.6, 5.8 + b, 4.0, 1.4, NUT, flat=N1)
    hs.capsule(cv, 12, 5 + b, 14, 2 + b, 0.8, NUT, flat=N2)
    dots(cv, ((17, 14 + b), (16, 16 + b), (13, 16 + b), (17, 10 + b)), N3)
    eyes(cv, 6, 10 + b)
    cv.outline(K)
    for x in (12 - 3 - 8 + s, 12 + 3 + 8 + s):                    # a ring on the water at its feet
        dots(cv, ((x - 1, 23), (x, 23), (x + 1, 23)), BL)
    return cv


def caltrop(f):
    """four violet horns and a cross eye pair: never to be touched"""
    cv = Canvas(24, 24)
    a0 = 0.16 if f else -0.10
    for k in range(4):
        a = math.pi / 4 + k * math.pi / 2 + a0
        x, y = 12 + math.cos(a) * 12.6, 12 + math.sin(a) * 12.6
        m = a + 0.34
        horn(cv, ((12 + math.cos(a) * 4, 12 + math.sin(a) * 4), (12 + math.cos(m) * 9, 12 + math.sin(m) * 9), (x, y)), 3.0, 0.7, VIO, WH, 0.74)
    for k in range(4):
        a = k * math.pi / 2 + a0
        hs.capsule(cv, 12 + math.cos(a) * 5, 12 + math.sin(a) * 5, 12 + math.cos(a) * 8.4, 12 + math.sin(a) * 8.4, 0.9, VIO, flat=V1)
    hs.ellipse(cv, 12, 12, 6.6, 6.2, VIO)
    dots(cv, ((9, 17), (13, 17), (16, 15), (15, 8)), V3)
    eyes(cv, 7, 10)
    cv.outline(K)
    return cv


def spring(f):
    """a spring shut by a stopper of clay, a drop on it: up; pressed down, the water comes"""
    cv = Canvas(32, 16)
    t = 3 if f == 0 else 8
    if f:
        for d in (-1, 1):
            for r, c, up in ((1.7, BL, 0), (0.7, WH, 0.6)):
                for i in range(31):
                    u = i / 30.0
                    x, y = 16 + d * (6 + u * 8), 10 - math.sin(u * math.pi * 0.80) * 8.0 - up
                    if c == BL or i % 11 < 8:
                        hs.ellipse(cv, x, y, r, r, NUT, flat=c)
        dots(cv, ((3, 10), (28, 10), (6, 0), (25, 0)), WH)
    cv.rect(8, t + 3, 23, 12, N2)
    for y in range(t + 3, 13):
        for x in (21, 22, 23):
            cv.set(x, y, N3)
    hs.ellipse(cv, 16, t + 2.5, 8.5, 2.8, NUT, flat=N1)
    hs.ellipse(cv, 15.5, t + 2.2, 6.0, 1.6, NUT, flat=CR)
    if not f:
        dots(cv, ((15, 6), (15, 7), (16, 7), (14, 8), (15, 8), (16, 8), (17, 8), (14, 9), (15, 9), (16, 9), (17, 9), (15, 10), (16, 10)), BL)
        dots(cv, ((14, 8), (14, 9)), WH)
    for x, y, rx, ry in ((4.5, 13, 4, 2.8), (27.5, 13, 4, 2.8), (10.5, 13.6, 3.6, 2.4), (21.5, 13.6, 3.6, 2.4), (16, 13.8, 3.6, 2.2)):
        hs.ellipse(cv, x, y, rx, ry, [CR, N1, N2, N3])
        hs.capsule(cv, x - rx + 1, 15.4, x + rx - 1, 15.4, 0.6, NUT, flat=N3)
    cv.outline(K)
    for x in range(1, 31):
        if cv.p[15][x] is None:
            cv.p[15][x] = K
    return cv


def lily(_f=0):
    """a pad to stand on: flat from row 4 on, a bud at its side, its stalk below"""
    cv = Canvas(48, 16)
    for i in range(11):
        cv.set(23 + int(round(math.sin(i * 0.7))), 9 + min(6, i), L3), cv.set(24 + int(round(math.sin(i * 0.7))), 9 + min(6, i), L2)
    for x in range(1, 47):
        u = abs(x - 23.5) / 23.5
        d = int(round(4.4 * (1 - u ** 3)))
        cv.set(x, 5, L1), cv.set(x, 6, L1 if x < 30 and u < 0.8 else L2)
        for y in range(7, 6 + d):
            cv.set(x, y, L2 if y < 8 else L3)
    for x in range(5, 44, 6):
        dots(cv, ((x, 7), (x + 1, 6)), L3)
    for x in (1, 2, 45, 46):
        cv.set(x, 4, L1)
    hs.ellipse(cv, 40, 2.8, 2.6, 2.6, [WH, PK, PK, RD])
    dots(cv, ((40, 0), (40, 1)), PK), dots(cv, ((38, 4), (42, 4)), L2)
    cv.outline(K)
    return cv


def bubble(f):
    cv = Canvas(8, 8)
    for y, row in enumerate(((".wwww...", "w.bbbw..", "wbwbbbw.", "wbbbbbw.", "wbbbbbw.", "wbbbbw..", ".wwww..."), ("", "", "..www...", ".wbbbw..", ".wbwbw..", ".wbbbw..", "..www..."))[f]):
        for x, c in enumerate(row):
            if c != ".":
                cv.set(x, y, WH if c == "w" else BL)
    return cv


def boss2(f):
    """the old caltrop. 0 1 it swims, horns first; 2 3 stranded on its back, the belly soft; 4 hit"""
    cv = Canvas(64, 48)
    if f < 2:
        b = (0, 1)[f]
        for k in range(5):                                      # its roots beat behind it
            y = 20 + k * 4.5 + b
            horn(cv, ((50, 26 + b + (k - 2) * 2), (57, y + (3 if (k + f) % 2 else -3)), (62, y + (-3 if (k + f) % 2 else 3))), 1.9, 0.9, LEAF)
        for k, (x, y) in enumerate(((27, 13), (36, 10), (45, 12), (30, 42), (40, 43))):          # spines on its back and under it
            d = -1 if y < 30 else 1
            horn(cv, ((x + 1, y + b - d * 3), (x + 2, y + b + d * 2), (x + 5, y + b + d * (6 if d < 0 else 4))), 2.8, 0.6, VIO, WH, 0.6)
        horn(cv, ((30, 38 + b), (15, 46 + b), (4, 35 + b)), 5.4, 0.9, VIO, WH, 0.72)
        horn(cv, ((31, 16 + b), (14, 11 + b), (3, 3 + b * 2)), 5.8, 0.9, VIO, WH, 0.72)
        hs.ellipse(cv, 36, 26.5 + b, 18.5, 15, VIO)
        for x, y in ((47, 20), (50, 27), (46, 34), (39, 38), (42, 15)):
            hs.capsule(cv, x, y + b, x + 2, y + 2 + b, 1.0, VIO, flat=V3)
        big_eye(cv, 24, 24 + b, 3.6, 4.6, (-1, 0.2), -1)
        big_eye(cv, 36, 24 + b, 4.4, 5.2, (-1, 0.2), 1)
        for i in range(17):                                     # a row of teeth
            x = 20 + i
            y = 34 + b + (1 if 3 < i < 13 else 0)
            dots(cv, ((x, y - 1), (x, y + 3)), K), dots(cv, ((x, y), (x, y + 1), (x, y + 2)), K if i % 4 == 0 else WH)
    else:
        hit = f == 4
        w = (0, 1.6, 0)[f - 2]
        for d in (-1, 1):                                       # the horns lie flat on the ground
            horn(cv, ((32 + d * 16, 38), (32 + d * 27, 34 + (2 if hit else 0)), (32 + d * 30, 45)), 5.0, 0.9, VIO, WH, 0.72)
        for d, o in ((-1, 1), (1, -1)):                         # its roots wave in the air
            for k in (0, 1):
                x = 32 + d * (13 + k * 5)
                y0 = 29 + k * 3
                horn(cv, ((x, y0), (x + d * 3, y0 - 7), (x + d * (2 + o * w * d) + d * k * 2, y0 - 14 + (5 if hit else 0) + k * 2 + w * (k * 2 - 1))), 2.2, 1.2, LEAF, L1, 0.8)
        hs.ellipse(cv, 32, 36, 20, 11, VIO)
        top = 21 if not hit else 26                             # the belly: round, soft, with a flower's mark: here!
        hs.ellipse(cv, 32, top + 8, 16.5 if not hit else 18.5, 11 if not hit else 7, SOFT)
        for k in range(5):
            a = -math.pi / 2 + k * 2 * math.pi / 5
            hs.ellipse(cv, 32 + math.cos(a) * 3.6, top + 4 + math.sin(a) * (2.6 if not hit else 1.6), 2.1, 1.8 if not hit else 1.2, NUT, flat=RD)
        hs.ellipse(cv, 32, top + 4, 1.6, 1.3, NUT, flat=CR)
        for i in range(5):
            cv.set(21 + i, top + (6 if hit else 5) - i // 2, WH), cv.set(20 + i, top + (6 if hit else 6) - i // 2, WH)
        for x in range(12, 53):                                 # the shell's rim
            y = 34 + int(3.2 * (1 - ((x - 32) / 21.0) ** 2))
            if cv.p[y][x] is not None:
                cv.p[y][x] = V1 if x % 5 else V3
        for d in (-8, 7):
            hs.ellipse(cv, 32.5 + d, 41, 4.6, 4.0, NUT, flat=WH)
            if hit:
                for k in range(4):
                    s = 1 if d < 0 else -1
                    dots(cv, ((32 + d + s * (k - 1), 38 + k), (32 + d + s * (k - 1), 44 - k)), K)
            else:                                               # its eyes turn: a ring with a gap that goes round, a dot
                ring = ((-1, -2), (0, -2), (1, -2), (2, -1), (2, 0), (2, 1), (1, 2), (0, 2), (-1, 2), (-2, 1), (-2, 0), (-2, -1))
                for i, (dx, dy) in enumerate(ring):
                    if (i + (f - 2) * 6) % 12 not in (0, 1, 2):
                        cv.set(int(32 + d) + dx, 41 + dy, K)
                cv.set(int(32 + d), 41, K)
        hs.ellipse(cv, 32, 44, 2.6, 1.9 if hit else 1.4, NUT, flat=K)
        if hit:
            hs.ellipse(cv, 32, 45, 1.6, 1.0, NUT, flat=RD)
    cv.outline(K)
    return cv


def petal(cv, x, y, a, h, w, inner, tip, rim):
    """a broad pointed petal from x, y in the direction a: h long, w half its width; light inside, its tip and its rim darker"""
    ca, sa = math.cos(a), math.sin(a)
    for py in range(cv.h):
        for px in range(cv.w):
            u = ((px + 0.5 - x) * ca + (py + 0.5 - y) * sa) / h
            v = (px + 0.5 - x) * -sa + (py + 0.5 - y) * ca
            if 0 <= u <= 1:
                half = w * math.sin(math.pi * u ** 1.25) ** 0.75 if u > 0.05 else w * 0.2
                if abs(v) <= half:
                    cv.p[py][px] = rim if abs(v) > half - 1.0 or u > 0.96 else tip if u > 0.74 or (v > half * 0.45 and u > 0.45) else inner


def boss2_flower(_f=0):
    """what it was once: a great white lotus on its pad, a smile in it"""
    cv = Canvas(64, 48)
    hs.ellipse(cv, 32, 43, 30, 4.4, LEAF)
    for x in range(7, 60, 7):
        dots(cv, ((x, 43), (x + 1, 42), (x + 2, 42)), L3)
    for k in (0, 8, 1, 7, 2, 6, 3, 5, 4):                       # the petals behind: rose; before them the white ones
        petal(cv, 32, 40, math.pi + (0.35 + k * 0.9125) * math.pi / 8, 37 if k not in (0, 8) else 31, 6.6, PK, PK, V1)
    for k in (0, 7, 1, 6, 2, 5, 3, 4):
        petal(cv, 32, 41, math.pi + (0.62 + k * 0.965) * math.pi / 8, 28, 5.6, WH, CR, PK)
    hs.ellipse(cv, 32, 34.5, 12, 9, [CR, N1, N1, N2])
    for x in range(22, 43, 3):                                  # a crown of threads
        y = int(26 + ((x - 32) / 11.0) ** 2 * 5)
        dots(cv, ((x, y), (x, y - 1)), N2), cv.set(x, y - 2, N1)
    for d in (-5, 5):                                           # happy eyes
        for k in range(-2, 3):
            cv.set(32 + d + k, 32 + abs(k), K), cv.set(32 + d + k, 33 + abs(k) - (abs(k) == 2), K)
    for k in range(-3, 4):
        cv.set(32 + k, 39 - (abs(k) > 1) - (abs(k) > 2), K)
    dots(cv, ((31, 40), (32, 40), (33, 40)), RD)
    for x in (22, 23, 24, 40, 41, 42):
        cv.set(x, 36, PK), cv.set(x, 37, PK)
    cv.outline(K)
    return cv


DRAW = {"hero_swim": hero_swim, "skipper": skipper, "caltrop": caltrop, "spring": spring, "lily": lily, "bubble": bubble, "boss2": boss2,
        "boss2_flower": boss2_flower}
