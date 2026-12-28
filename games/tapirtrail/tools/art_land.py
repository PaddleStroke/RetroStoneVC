"""Tapir Trail art: the ground (8x8 tiles, dry and green), and the hills behind it.
MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.

The ground's cells are 16 x 16: four tiles, each by what lies beside it (draw.c cell_tiles). One set of tiles; every theme
(meadow, orchard, burrow, ridge, dusk) colours it with its own palette. The hills have two palettes each: dry, and awake
(the level's end fades from one to the other)."""
import math
import random

import house_style as hs

Canvas = hs.Canvas


def rgb(h):
    return (h >> 16 & 255, h >> 8 & 255, h & 255)


def pal(*h):
    return [rgb(v) for v in h]


# 1 outline, 2-5 earth (light to dark), 6-7 straw, 8-10 green, 11-12 thorns, 13 pink, 14 white, 15 yellow
GREENS = (0xb8ec6c, 0x5cbe4c, 0x2a8a48)
THORN = (0xd880e0, 0x8a42a4)
FLOW = (0xf870a8, 0xfffaf0, 0xffd850)
THEMES = ["meadow", "orchard", "burrow", "ridge", "dusk"]
LAND = [pal(0x4a2430, 0xd89a62, 0xb87448, 0x96583c, 0x744034, 0xf4d27c, 0xc89848, *GREENS, *THORN, *FLOW),
        pal(0x46202c, 0xce8a58, 0xaa6442, 0x884a38, 0x683630, 0xf6c870, 0xcc8a40, *GREENS, *THORN, *FLOW),
        pal(0x1c1a34, 0xb4a09c, 0x907a80, 0x705c68, 0x544450, 0xc8b89a, 0x948270, *GREENS, *THORN, *FLOW),
        pal(0x3a2a44, 0xc4a49a, 0xa08280, 0x7c626a, 0x5c4856, 0xf0d890, 0xbe9a5c, *GREENS, *THORN, *FLOW),
        pal(0x34182c, 0xc07458, 0x985048, 0x74383e, 0x542834, 0xf0b460, 0xbc7438, *GREENS, *THORN, *FLOW)]
O, E1, E2, E3, E4, S1, S2, G1, G2, G3, T1, T2, FP, FW, FY = LAND[0]
# sky: top, horizon (dry), then awake; far and mid: dry then awake; a far palette: 1..6 shades, a mid one the same
SKY = [(0xe8b080, 0xfce8c0, 0x58b8f0, 0xd4f4ec), (0xe09a70, 0xfcd8a0, 0x68b0f0, 0xfcecc8), (0x586088, 0x8c94ac, 0x3c7c94, 0x84c4b8),
       (0xb8a0c0, 0xf8dcc8, 0x70a8ec, 0xf4e4ec), (0x70385c, 0xf0905c, 0x6048a0, 0xfca890)]
FAR = [(pal(0xf4d4a0, 0xe8c08c, 0xdcac7c, 0xcc9870), pal(0xc4ecc8, 0xa4dcb0, 0x84cc9c, 0x68b88c)),
       (pal(0xf0c48c, 0xe4ae7c, 0xd49a70, 0xc48866), pal(0xc4e8b0, 0xa8d898, 0x8cc886, 0x70b478)),
       (pal(0x98a0b8, 0x868ea8, 0x747c98, 0x646c88), pal(0x94ccc0, 0x7cb8b0, 0x68a4a0, 0x549090)),
       (pal(0xdcc4cc, 0xccb0c0, 0xbc9eb4, 0xac8ca8), pal(0xbcd8ec, 0xa0c8dc, 0x88b8c8, 0x72a6b2)),
       (pal(0xc06860, 0xa85860, 0x904a5c, 0x7a3e56), pal(0xc890b0, 0xa878a8, 0x88649c, 0x6c5490))]
MID = [(pal(0xdcb074, 0xcc9c64, 0xb88656, 0xa4724c, 0x8c5e44, 0xe8c888), pal(0x8cd06c, 0x70bc60, 0x54a656, 0x40904e, 0x347a48, 0xb4e47c)),
       (pal(0xcc985c, 0xb88250, 0xa46e46, 0x8c5a3e, 0x744838, 0xe4b870), pal(0x84c460, 0x68ae54, 0x50984c, 0x3c8244, 0x306c40, 0xb0dc74)),
       (pal(0x7c84a4, 0x6c7494, 0x5e6686, 0x505878, 0x444c6a, 0x949cb8), pal(0x70ac98, 0x5e988c, 0x508680, 0x447472, 0x386264, 0x90c8a4)),
       (pal(0xb89cac, 0xa88a9e, 0x967890, 0x846880, 0x705872, 0xccb4bc), pal(0x90c090, 0x78ae84, 0x609a78, 0x4e866c, 0x407060, 0xb4d8a4)),
       (pal(0x8c4450, 0x7a3a4c, 0x683046, 0x562840, 0x46203a, 0xa45454), pal(0x5a9468, 0x4c8264, 0x406e5e, 0x345a56, 0x2a484c, 0x80b474))]
PALS = {"land%d" % i: p for i, p in enumerate(LAND)}
PALS["far"], PALS["mid"] = FAR[0][0], MID[0][0]


# ---- the ground ------------------------------------------------------------------------------------------------------------------------
def earth():
    """a 32 x 32 patch of dry earth, seamless: flat, a few stones and cracks"""
    rnd = random.Random(12)
    cv = Canvas(32, 32)
    cv.rect(0, 0, 31, 31, E3)
    for i in range(9):
        x, y, w = rnd.randrange(32), rnd.randrange(32), rnd.randrange(3, 7)
        for k in range(w):
            for d, c in ((0, E2), (1, E2 if 0 < k < w - 1 else E4), (2, E4)):
                if d < 2 or 0 < k < w - 1:
                    cv.p[(y + d) % 32][(x + k) % 32] = c
    for i in range(26):
        x, y = rnd.randrange(32), rnd.randrange(32)
        cv.p[y][x] = E4 if i % 3 else E2
    return cv


def tiles():
    base = earth()
    names, out = [], []

    def cut(cv, x, y):
        t = Canvas(8, 8)
        for dy in range(8):
            for dx in range(8):
                t.p[dy][dx] = cv.p[y + dy][x + dx]
        return t

    def add(n, t):
        names.append(n), out.append(t)

    add("clear", Canvas(8, 8))
    for y in range(4):
        for x in range(4):
            add("earth%d" % (y * 4 + x), cut(base, x * 8, y * 8))
    # a cell with open sides: top (dry, green; two looks), left, right, bottom
    def cell(top, left, right, bottom, look):
        cv = Canvas(16, 16)
        for y in range(16):
            for x in range(16):
                cv.p[y][x] = base.p[y + 16 * (look & 1)][x + 16 * (look >> 1 & 1)]
        if left:
            for y in range(16):
                cv.p[y][0], cv.p[y][1], cv.p[y][2] = O, E1, E2
                if y % 5 == look:
                    cv.p[y][2] = E1
        if right:
            for y in range(16):
                cv.p[y][15], cv.p[y][14], cv.p[y][13] = O, E4, E4 if y % 5 else E3
        if bottom:
            for x in range(16):
                cv.p[15][x], cv.p[14][x] = O, E4
        if top:
            a, b, c = (S1, S2, E4) if top == 1 else (G1, G2, G3)
            for x in range(16):
                hang = (4, 5, 6, 5, 4, 4, 5, 7, 6, 4, 4, 5, 6, 6, 5, 4)[(x + look * 5) % 16]
                for y in range(hang + 1):
                    cv.p[y][x] = O if y == 0 else a if y < 3 else b if y < hang else c
                if top == 2 and hang > 5:
                    cv.p[3][x] = a
            if left:
                cv.p[0][0] = None
                cv.p[1][0] = cv.p[1][0] and O
                for y in range(1, 6):
                    cv.p[y][0] = O
            if right:
                cv.p[0][15] = None
                for y in range(1, 6):
                    cv.p[y][15] = O
        if bottom and left:
            cv.p[15][0] = None
        if bottom and right:
            cv.p[15][15] = None
        return cv
    for look in (0, 1):
        for top in (0, 1, 2):
            for side in (0, 1):
                if not top and not side:
                    continue
                cv = cell(top, side, side, 0, look)
                add("t%d%d%dl" % (look, top, side), cut(cv, 0, 0)), add("t%d%d%dr" % (look, top, side), cut(cv, 8, 0))
        for bottom, side in ((0, 1), (1, 0), (1, 1)):
            cv = cell(0, side, side, bottom, look)
            add("b%d%d%dl" % (look, bottom, side), cut(cv, 0, 8)), add("b%d%d%dr" % (look, bottom, side), cut(cv, 8, 8))
    # the open inside of the ground (a hollow found): dark earth
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            cv.p[y][x] = O if (x * 3 + y * 5) % 11 in (0, 1) and (x + y) % 4 else E4
    for q in range(4):
        add("back%d" % q, cut(cv, q % 2 * 8, q // 2 * 8))
    # what stands on the ground: tufts, dry (4), green (8: two of them still sprouting)
    def tuft(k, blades, flower=None, short=0):
        cv = Canvas(8, 8)
        for i, (x, h, lean) in enumerate(blades):
            for j in range(max(1, h - short)):
                X = x + (lean if j > h // 2 else 0)
                if 0 <= X < 8:
                    cv.p[7 - j][X] = (S1 if j > h // 2 else S2) if k == 0 else (G1 if j > h // 2 else G2 if i & 1 else G3)
        if flower and not short:
            fx, fy, c = flower
            for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1)):
                cv.set(fx + dx, fy + dy, c)
            cv.set(fx, fy, FY if c != FY else FW)
        return cv
    add("dry0", tuft(0, [(1, 3, -1), (3, 5, 0), (5, 3, 1)])), add("dry1", tuft(0, [(2, 2, 0), (6, 4, 1)]))
    add("dry2", tuft(0, [(1, 2, 0), (4, 2, 1)])), add("dry3", tuft(0, [(5, 3, 1), (3, 4, -1), (6, 2, 0)]))
    green = [([(1, 4, -1), (3, 6, 0), (5, 5, 1), (7, 3, 0)], None), ([(0, 3, 0), (2, 5, -1), (4, 4, 0), (6, 6, 1)], None),
             ([(1, 3, 0), (4, 5, 0), (6, 3, 1)], (4, 2, FP)), ([(0, 3, 0), (3, 5, 0), (5, 3, 0)], (3, 2, FW)),
             ([(2, 4, -1), (5, 5, 0), (7, 3, 0)], (5, 2, FY)), ([(1, 5, 0), (3, 3, 0), (6, 4, 1)], (1, 2, FP))]
    for i, (b, f) in enumerate(green):
        add("green%d" % i, tuft(1, b, f))
    add("sprout0", tuft(1, green[0][0], None, 2)), add("sprout1", tuft(1, green[1][0], None, 3))
    # a branch to stand on (dry, green): left end, middle (2), right end
    for k in (0, 1):
        cv = Canvas(32, 8)
        for x in range(32):
            if 0 < x < 31:
                cv.p[0][x] = O if not k else G3
                cv.p[1][x] = E1 if not k else G1
                cv.p[2][x] = E2 if not k else G2
                cv.p[3][x] = E3
                cv.p[4][x] = E4
                cv.p[5][x] = O
        for y in range(1, 5):
            cv.p[y][0], cv.p[y][31] = O, O
        for x in (6, 13, 21, 27):
            cv.p[3][x], cv.p[2][x] = E4, E3 if not k else G3
        if k:
            for x in (3, 10, 18, 26):
                cv.p[3][x], cv.p[4][x], cv.p[3][x + 1], cv.p[5][x], cv.p[6][x] = G2, G2, G1, G3, G3
        for q in range(4):
            add("branch%d%d" % (k, q), cut(cv, q * 8, 0))
    # thorns up, and in flower
    for f in (0, 1):
        cv = Canvas(16, 16)
        for x0, h, lean in ((2, 9, -1), (5, 13, 0), (8, 10, 1), (11, 13, 0), (14, 9, 1)):
            for j in range(h):
                w = 1 if j > h - 4 else 2
                for d in range(w):
                    X = x0 + d - 1 + (lean if j > h // 2 else 0)
                    if 0 <= X < 16:
                        cv.p[15 - j][X] = ((FW if j == h - 1 else T1) if d == 0 else T2) if not f else (G2 if d == 0 else G3)
            if f:
                X, Y = min(14, max(1, x0 + lean)), 16 - h
                for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1)):
                    cv.set(X + dx, Y + dy, FP if x0 % 2 else FW)
                cv.set(X, Y, FY)
        if not f:
            cv.outline(O)
        for q in range(4):
            add("thorn%d%d" % (f, q), cut(cv, q % 2 * 8, q // 2 * 8))
    # the touch controls' board on a tall screen: earth in the shade; and the ground far below
    t = Canvas(8, 8)
    t.rect(0, 0, 7, 7, E4)
    for k, bits in enumerate(((0x88, 0x00, 0x22, 0x00), (0xaa, 0x55, 0xee, 0x55), (0xff, 0xdd, 0xff, 0x77), (0xff,) * 4)):       # a pit gets dark from its rim down
        cv = Canvas(8, 8)
        for y in range(8):
            for x in range(8):
                if bits[y % 4] >> (7 - x) & 1:
                    cv.p[y][x] = O
        add("pit%d" % k, cv)
    add("deep", t)
    return names, out


# ---- the hills behind: loops of 512 px -----------------------------------------------------------------------------------------------------
W = 512


def wave(x, parts, seed=0):
    return sum(a * math.sin(2 * math.pi * (n * x / W) + p + seed) for a, n, p in parts)


def fill(cv, x, top, c, rim=None):
    for y in range(max(0, int(top)), cv.h):
        cv.p[y][x % W] = c
    if rim:
        for y in range(max(0, int(top)), min(cv.h, int(top) + 2)):
            cv.p[y][x % W] = rim


def put(cv, x, y, c):
    if 0 <= y < cv.h:
        cv.p[int(y)][int(x) % W] = c


def blob(cv, x, y, rx, ry, c, lit=None):
    for dy in range(-int(ry), int(ry) + 1):
        for dx in range(-int(rx), int(rx) + 1):
            if (dx / rx) ** 2 + (dy / ry) ** 2 <= 1:
                put(cv, x + dx, y + dy, lit if lit and dx + dy * 1.4 < -ry * 0.8 else c)


def tree_far(cv, x, y, h, c, lit):
    for k in range(int(h)):
        put(cv, x, y - k, c), put(cv, x + 1, y - k, c)
    blob(cv, x, y - h, h * 0.8, h * 0.32, c, lit)


def hills(kind, seed):
    rnd = random.Random(seed)
    F, M = FAR[0][0], MID[0][0]
    far, mid = Canvas(W, 160), Canvas(W, 144)
    if kind == "burrow":                                        # rock: columns and arches
        for x in range(W):
            t = 50 + wave(x, ((14, 2, 0), (9, 5, 1), (5, 11, 2)))
            fill(far, x, t, F[1], F[0])
            fill(far, x, t + 34 + wave(x, ((8, 3, 1), (4, 9, 0))), F[2], F[1])
            t = 62 + wave(x, ((16, 3, 2), (8, 7, 0), (3, 17, 1)))
            fill(mid, x, t, M[1], M[0])
            fill(mid, x, t + 30 + wave(x, ((7, 5, 1), (4, 12, 0))), M[3], M[2])
        for i in range(9):                                      # drops of stone standing up
            x, h, w = rnd.randrange(W), rnd.randrange(26, 56), rnd.randrange(6, 11)
            for k in range(h):
                r = w * (1 - k / float(h)) ** 0.8
                for dx in range(-int(r), int(r) + 1):
                    put(mid, x + dx, 84 - k, M[0] if dx < -r * 0.4 else M[1] if dx < r * 0.4 else M[2])
        return far, mid
    for x in range(W):
        if kind == "ridge":
            saw = lambda q, n, a: a * (1 - 2 * abs(((q * n / W) % 1) - 0.5))
            t = 74 - saw(x, 3, 52) - saw(x + 60, 7, 18) + wave(x, ((3, 13, 0),))
            fill(far, x, t, F[1], F[0]), fill(far, x, t + 40 + wave(x, ((8, 4, 0), (3, 11, 0))), F[2], F[1])
            t = 66 - saw(x + 90, 4, 26) + wave(x, ((5, 5, 0), (2, 17, 0)))
            fill(mid, x, t, M[1], M[5]), fill(mid, x, t + 32 + wave(x, ((6, 7, 1),)), M[3], M[2])
        else:
            t = 52 + wave(x, ((16, 2, 0.3), (7, 5, 1)))
            fill(far, x, t, F[1], F[0])
            fill(far, x, 80 + wave(x, ((12, 3, 2.0), (5, 7, 0))), F[2], F[1])
            t = 60 + wave(x, ((13, 2, 4), (6, 5, 2)))
            fill(mid, x, t, M[1], M[5])
            fill(mid, x, 88 + wave(x, ((8, 3, 1), (4, 8, 0))), M[2], M[0])
            fill(mid, x, 116 + wave(x, ((5, 4, 0), (3, 9, 0))), M[3], M[2])
    top = lambda cv, x, c: next(y for y in range(cv.h) if cv.p[y][x % W] is not None)
    if kind == "meadow" or kind == "dusk":
        for i in range(11):
            x = rnd.randrange(W)
            tree_far(far, x, top(far, x, 0) + 4, rnd.randrange(9, 17), F[3], F[2])
        for i in range(8):
            x = i * 64 + rnd.randrange(40)
            tree_far(mid, x, top(mid, x, 0) + 6, rnd.randrange(20, 33), M[4], M[3])
    if kind == "orchard":                                       # trunks one behind the other, their crowns above
        for i in range(20):
            x, y = i * 26 + rnd.randrange(12), 40 + rnd.randrange(16)
            blob(far, x, y, 15, 12, F[2], F[1])
            for k in range(60):
                put(far, x, y + k, F[3]), put(far, x + 1, y + k, F[3]), put(far, x + 2, y + k, F[2])
        for i in range(10):
            x, y = i * 51 + rnd.randrange(20), 34 + rnd.randrange(14)
            for k in range(80):
                for d in range(6):
                    put(mid, x + d, y + k, M[3] if d < 2 else M[4])
            blob(mid, x + 2, y, 25, 17, M[2], M[1]), blob(mid, x - 14, y + 8, 14, 10, M[2], M[1]), blob(mid, x + 18, y + 7, 14, 10, M[3], M[2])
    for i in range(46):                                         # grass on the near hills
        x, y = rnd.randrange(W), rnd.randrange(66, 136)
        if mid.p[y][x] in (M[1], M[2], M[3]):
            c = M[min(4, M.index(mid.p[y][x]) + 1)]
            for d in range(-2, 3):
                put(mid, x + d, y - (abs(d) != 1), c)
    return far, mid


def layers():
    out = []
    for i, k in enumerate(THEMES[:4]):                          # (the dusk's hills are the meadow's)
        far, mid = hills(k, 5 + i)
        out += [("far_%s" % k, far, "far"), ("mid_%s" % k, mid, "mid")]
    return out
