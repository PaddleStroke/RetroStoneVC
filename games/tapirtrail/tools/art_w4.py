"""Tapir Trail art: world 4, the frosty pass: snow, ice, pines (what may stand here: art_worlds.py).
MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.

"Dry" ground is glazed with ice (slippery: a glassy rim with a shine and small icicles), "awake" ground is thawed grass.
ground_of() cuts any world's ground into art_land's tiles; art_w5.py uses it too."""
import math

import art_land as land
import house_style as hs
from art_heroes import DRED, INK, RED, WHITE
from art_props import BRN as P_BRN
from art_props import G_OUT, GRN, YEL
from art_props import WHITE as P_WHITE

Canvas = hs.Canvas
pal = land.pal
O, E1, E2, E3, E4, S1, S2, G1, G2, G3, T1, T2, FP, FW, FY = land.LAND[0]        # the places of a ground palette
F, M = land.FAR[0][0], land.MID[0][0]                                           # the places of the hills' palettes
W = land.W

# ---- palettes: the snow, the ice cave, the summit ------------------------------------------------------------------------------
GREENS = (0xc8f47c, 0x62cc5c, 0x2a9060)                         # young grass, just out of the snow
THORN = (0xe088f0, 0x8c3cb0)
FLOW = (0xff84b4, 0xffffff, 0xffdc58)
# 1 outline, 2-5 rock (light to dark), 6-7 the glaze, 8-10 green, 11-12 thorns, 13 pink, 14 white, 15 yellow
LAND = [pal(0x222a54, 0xaabcdc, 0x7f94c0, 0x6278a8, 0x495c8c, 0xc4f2ff, 0x74c8f0, *GREENS, *THORN, *FLOW),
        pal(0x121c48, 0x7cd0e4, 0x4a9cc4, 0x327aa8, 0x245a8a, 0xd0fbff, 0x7ce4f0, *GREENS, *THORN, *FLOW),
        pal(0x201c48, 0xa4acd4, 0x7880b0, 0x5a6294, 0x434a78, 0xd8ecff, 0x8cb0f8, *GREENS, *THORN, *FLOW)]
SKY = [(0x8cb8e0, 0xe0eefa, 0x50b4f4, 0xe0f8f4), (0x4c80b4, 0xa4d4ec, 0x3cacb4, 0xc4f4dc), (0x5c4c94, 0xf4b4a4, 0x5c64c8, 0xffd4a8)]
FAR = [(pal(0xfafdff, 0xd2e2f4, 0xbad0ea, 0xa8c2e2), pal(0xfafffc, 0xbce0ec, 0x9cd0d8, 0x8cccb0)),
       (pal(0xb4e0f0, 0x98cce4, 0x80b8d8, 0x6ca6ca), pal(0xc4f4e0, 0xa0e4d0, 0x84d0c0, 0x6cbcb0)),
       (pal(0xfcd4cc, 0xc89cbc, 0xac84b0, 0x9874a8), pal(0xffecd8, 0xc8b0dc, 0xa89cd0, 0x90a4c4))]
MID = [(pal(0xe4eefa, 0xd0dff2, 0xb8cce8, 0x90aed4, 0x7898c4, 0xfcfeff), pal(0xc0ec98, 0xa0dc88, 0x80c87c, 0x54a878, 0x40906c, 0xf4fff4)),
       (pal(0x8cc8e0, 0x74b4d4, 0x60a0c4, 0x508cb4, 0x427aa2, 0xc4ecf8), pal(0x94e0b0, 0x78cca4, 0x60b898, 0x4ca08c, 0x3c8a80, 0xd4fcdc)),
       (pal(0xb898c0, 0xa484b4, 0x9074a4, 0x745c90, 0x604c80, 0xf0c8d0), pal(0xa0d0a0, 0x84bc98, 0x6ca890, 0x508c84, 0x407878, 0xffecd4))]
# 1 outline, 2 white, 3-6 the ice from light to dark (7-15 are free here)
EXTRA = [pal(0x203068, 0xffffff, 0xd4f8ff, 0x98e0fc, 0x60bcf0, 0x3c8cd0),
         pal(0x142458, 0xffffff, 0xdcfcff, 0xa0f0fc, 0x60d0ec, 0x3498cc),
         pal(0x2c2460, 0xffffff, 0xe8f4ff, 0xb8d4ff, 0x88a8f8, 0x6078d8)]
# the sprites': outline, the cone's brown, white, ink, two reds, ice, the soft pink, green, gold
OUT = (36, 22, 58)
BRN = [(238, 184, 126), (200, 132, 84), (148, 88, 66), (96, 54, 60)]
ICE = [(206, 246, 255), (116, 200, 244), (62, 126, 204)]
SOFT, GREEN, GOLD = (255, 138, 178), (92, 196, 92), (255, 216, 88)
PAL = [OUT] + BRN + [WHITE, INK, RED, DRED] + ICE + [SOFT, GREEN, GOLD]


# ---- the ground: any world's, in art_land's tiles ---------------------------------------------------------------------------------
def ground_of(base, cell, back, tufts, branch, thorn):
    """base: 32 x 32, seamless. cell(top, left, right, bottom, look) -> 16 x 16; back() -> 16 x 16; tufts: 12 canvases of 8 x 8 (4 dry, 6 green,
    2 sprouting); branch(green) -> 32 x 8; thorn(in flower) -> 16 x 16"""
    names, out = [], []

    def cut(cv, x, y):
        t = Canvas(8, 8)
        for dy in range(8):
            t.p[dy] = list(cv.p[y + dy][x:x + 8])
        return t

    def add(n, t):
        names.append(n), out.append(t)
    add("clear", Canvas(8, 8))
    for i in range(16):
        add("earth%d" % i, cut(base, i % 4 * 8, i // 4 * 8))
    for look in (0, 1):
        for top in (0, 1, 2):
            for side in (0, 1):
                if top or side:
                    cv = cell(top, side, side, 0, look)
                    add("t%d%d%dl" % (look, top, side), cut(cv, 0, 0)), add("t%d%d%dr" % (look, top, side), cut(cv, 8, 0))
        for bottom, side in ((0, 1), (1, 0), (1, 1)):
            cv = cell(0, side, side, bottom, look)
            add("b%d%d%dl" % (look, bottom, side), cut(cv, 0, 8)), add("b%d%d%dr" % (look, bottom, side), cut(cv, 8, 8))
    for q in range(4):
        add("back%d" % q, cut(back, q % 2 * 8, q // 2 * 8))
    for n, t in zip(["dry%d" % i for i in range(4)] + ["green%d" % i for i in range(6)] + ["sprout0", "sprout1"], tufts):
        add(n, t)
    for k in (0, 1):
        for q in range(4):
            add("branch%d%d" % (k, q), cut(branch(k), q * 8, 0))
    for f in (0, 1):
        for q in range(4):
            add("thorn%d%d" % (f, q), cut(thorn(f), q % 2 * 8, q // 2 * 8))
    old = dict(zip(*land.tiles()))                              # the dark of a pit is the same everywhere
    for n in ("pit0", "pit1", "pit2", "pit3", "deep"):
        add(n, old[n])
    return names, out


def tile(rows, key):
    """an 8 x 8 tile from eight strings"""
    cv = Canvas(8, 8)
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            cv.p[y][x] = key.get(ch)
    return cv


KEY = {"o": O, "1": E1, "2": E2, "3": E3, "4": E4, "s": S1, "z": S2, "a": G1, "b": G2, "c": G3, "p": FP, "w": FW, "y": FY, "t": T1, "v": T2}


def rock():
    """broken rock: flat slabs with a lit upper left edge"""
    seeds = ((5, 3), (18, 5), (29, 1), (10, 13), (25, 13), (1, 21), (15, 24), (28, 24))

    def near(x, y):
        d = []
        for i, (sx, sy) in enumerate(seeds):
            dx, dy = (x - sx + 16) % 32 - 16, (y - sy + 16) % 32 - 16
            d.append((math.hypot(dx * 0.8, dy * 1.1) + abs(dx + dy) * 0.25, i))
        return min(d)[1]
    cv = Canvas(32, 32)
    for y in range(32):
        for x in range(32):
            n = near(x, y)
            c = E3
            if near((x + 1) % 32, y) != n or near(x, (y + 1) % 32) != n:
                c = E4
            elif near(x, (y - 1) % 32) != n or (near((x - 1) % 32, y) != n and near(x, (y - 3) % 32) != n):
                c = E2
            cv.p[y][x] = c
    for x, y in ((6, 7), (19, 4), (28, 14), (9, 20), (22, 24), (14, 13), (3, 29)):      # a glint of ice in the rock
        cv.p[y][x], cv.p[(y + 1) % 32][(x - 1) % 32] = E2, E2
    return cv


ICICLES = ((4, 5, 7, 5, 4, 4, 5, 6, 5, 4, 4, 6, 7, 6, 5, 4), (4, 5, 6, 7, 6, 5, 4, 4, 5, 7, 5, 4, 5, 6, 5, 4))      # how far the glaze hangs down
GRASS = ((4, 6, 4, 5, 7, 5, 4, 6, 5, 4, 6, 4, 5, 7, 4, 5), (5, 4, 6, 5, 4, 7, 5, 4, 5, 6, 4, 5, 7, 4, 6, 4))


def cell(top, left, right, bottom, look):
    base = rock_()
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            cv.p[y][x] = base.p[y + 16 * (look & 1)][x + 16 * (look & 1)]
    if left:                                                    # ice in the cracks of the wall
        for y in range(16):
            cv.p[y][0], cv.p[y][1] = O, E1
            if (y + look * 3) % 8 < 5:
                cv.p[y][2] = E1 if (y + look * 3) % 8 < 3 else E2
    if right:
        for y in range(16):
            cv.p[y][15], cv.p[y][14] = O, E4
            if (y + look * 5) % 8 < 5:
                cv.p[y][13] = E4
    if bottom:
        for x in range(16):
            cv.p[15][x], cv.p[14][x] = O, E4
    if top == 1:                                                # the glaze: a white rim, glass, icicles; a shine across it
        for x in range(16):
            h = ICICLES[look][x]
            for y in range(h + 1):
                cv.p[y][x] = O if y == 0 else FW if y == 1 else S1 if y == 2 else S2 if y < h or h < 6 else S1
            cv.p[min(7, h + 1)][x] = E4 if h < 7 else S1
        for x0, n in (((4, 3), (13, 1)), ((7, 2), (11, 1)))[look]:      # the shine: slanting streaks, as on a pane
            for k in range(2, 6):
                for d in range(n):
                    cv.p[k][(x0 - k + d) % 16] = FW if k < 4 else S1
    elif top == 2:                                              # grass: blades over the edge
        for x in range(16):
            h = GRASS[look][x]
            for y in range(h + 1):
                cv.p[y][x] = O if y == 0 else G1 if y < 3 else G2 if y < h else G3
            if h > 5:
                cv.p[3][x] = G1
    if top:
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


_rock = []


def rock_():
    if not _rock:
        _rock.append(rock())
    return _rock[0]


def back():
    """the open inside of a hollow: dark ice"""
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            cv.p[y][x] = O if (x + y * 2) % 16 in (0, 1, 2) or (x * 2 - y) % 16 == 7 else E4
    return cv


TUFTS = [tile(r, KEY) for r in (
    # dry: ice needles, frozen grass, a heap of snow
    ("", "", "   w", "   s", " w sz", " s sz w", " szsz s", "osszzsz"),
    ("", "", "", "      w", "  w  s", "  s ws", " sz ssz", " szoszz"),
    ("", "", "", "", "", "  www", " wwwss", "wwwsssz"),
    ("", "", "  w", "  s", "w s   w", " ssz s", " zsz s", " szszz"),
    # green: grass, snowdrops, crocuses
    ("", "", "   a", " a a  a", " b ab b", " bab ab", " bcb bb", "cbcbcbc"),
    ("", "      a", "  a  ab", "  a  b", "a b ab", "b bb b a", "bcbb bcb", "cbcbcbcb"),
    ("  ww", " c ww", " c ww", " b  w", " b b  a", " bab ab", " bcb cb", "cbcbcbc"),
    ("", "  p p", "  ppp", "  pyp", "   p", "a  b  a", "ba b ab", "cbcbbcb"),
    ("", " y y", " yyy", " ypy", "  y  a", "a b ab", "bab bb a", "cbcbcbcb"),
    ("    ww", "    ww c", "    ww c", "    w  b", " a  b b", " ab bab", " bb bcb", "cbcbcbc"),
    ("", "", "", "", "", "  a  a", " ab ab", " bc bc"),
    ("", "", "", "", "", "", " a  a a", " b cb b"))]


def branch(k):
    """a frosted bough: ice on it and icicles below; thawed: moss, fresh needles"""
    cv = Canvas(32, 8)
    drip = (0, 0, 1, 2, 1, 0, 0, 0, 0, 1, 2, 1, 0, 0, 0, 0, 0, 1, 2, 1, 0, 0, 0, 0, 0, 0, 1, 2, 1, 0, 0, 0)
    for x in range(1, 31):
        col = (O, G1, G2, E3, E4, O) if k else (O, FW, S1, S2, E4, O)
        for y, c in enumerate(col):
            cv.p[y][x] = c
        if k:
            cv.p[3][x] = E2 if x % 7 < 4 else E3
            if x % 8 in (2, 5):
                cv.p[3][x], cv.p[4][x], cv.p[5][x] = G2, G2, G3
            if x % 8 == 3:
                cv.p[4][x], cv.p[5][x], cv.p[6][x] = G2, G3, G3
        else:
            if x % 8 in (4, 5):
                cv.p[2][x] = FW
            if x % 8 in (3, 4):
                cv.p[3][x] = S1
            if drip[x]:
                cv.p[4][x], cv.p[5][x] = S2, S1
                if drip[x] == 2:
                    cv.p[6][x], cv.p[7][x] = S1, S2
    for y in range(1, 5):
        cv.p[y][0], cv.p[y][31] = O, O
    return cv


def thorn(f):
    """violet ice spikes; in flower: snowdrops and grass"""
    cv = Canvas(16, 16)
    for x0, h, lean in ((5.0, 9, -1.5), (11.5, 10, 2.0), (8.0, 14, -0.5), (2.5, 6, -1.0), (13.5, 6, 0.5)):
        one = Canvas(16, 16)
        for j in range(h):
            u = j / float(h)
            X, r = x0 + lean * u, max(0.5, 2.7 * (1 - u) ** 0.8)
            for x in range(16):
                d = x + 0.5 - X
                if f:
                    if abs(d) < 1.2 - u * 0.4:
                        one.p[15 - j][x] = G2 if d < 0 else G3
                elif abs(d) <= r:
                    one.p[15 - j][x] = FW if -r * 0.75 < d < -r * 0.2 and 0.3 < u < 0.6 else T1 if d < r * 0.15 else T2
        if f and h > 8:
            x, y = int(x0 + lean), 16 - h
            for dx, dy in ((-1, 0), (0, 0), (1, 0), (-1, 1), (0, 1), (1, 1), (-1, 2), (1, 2)):
                one.set(x + dx, y + dy, FW if h != 14 else FP)
            one.set(x, y + 2, FY), one.set(x, y - 1, G2)
        elif not f:
            one.set(int(x0 + lean), 16 - h, FW)
            one.outline(O)
        cv.paste(one, 0, 0)
    return cv


def ground():
    return ground_of(rock_(), cell, back(), TUFTS, branch, thorn)


def extras():
    """an ice block to stand on: whole; half melted (it runs, it is round and thin)"""
    P = EXTRA[0]
    out = []
    for f in (0, 1):
        cv = Canvas(16, 16)
        for y in range(16):
            for x in range(16):
                if f == 0:
                    if x in (0, 15) or y in (0, 15):
                        c = None if (x in (0, 15) and y in (0, 15)) else P[0]
                    elif x == 1 or y == 1:
                        c = P[1]
                    elif x == 14 or y == 14:
                        c = P[5]
                    elif x in (2, 13) or y in (2, 13):
                        c = P[3]
                    else:
                        s = x + y
                        c = P[1] if s in (11, 12, 15) else P[2] if s in (10, 13, 14, 16) else P[3] if s < 21 else P[4]
                    cv.p[y][x] = c
                else:
                    lo, hi = (3, 12) if y in (3, 4) else (2, 13) if y < 12 else (1, 14) if y < 14 else (0, 15)
                    if y < 3 or not lo <= x <= hi or (y == 3 and x in (3, 4, 11, 12)):
                        continue
                    s = x + y
                    c = P[4] if y > 13 or x > 11 else P[1] if s in (12, 13) else P[2] if s < 12 else P[3]
                    cv.p[y][x] = c
        if f:
            for x0, y0, n in ((10, 6, 6),):           # drops that run down it
                for k in range(n):
                    cv.p[y0 + k][x0] = P[5] if k < n - 1 else P[1]
            for x in range(16):
                cv.p[15][x] = P[0] if 1 < x < 14 else None
            for y in range(2, 15):                              # an outline inside the cell
                row = [x for x in range(16) if cv.p[y][x]]
                if row:
                    cv.p[y][row[0]], cv.p[y][row[-1]] = P[0], P[0]
            for x in range(16):
                col = [y for y in range(16) if cv.p[y][x]]
                if col and col[0] < 14:
                    cv.p[col[0]][x] = P[0]
        for q in range(4):
            t = Canvas(8, 8)
            for dy in range(8):
                t.p[dy] = cv.p[q // 2 * 8 + dy][q % 2 * 8:q % 2 * 8 + 8]
            out.append(("ice%d_%d" % (f, q), t))
    return out


# ---- the hills ----------------------------------------------------------------------------------------------------------------------
def peak(cv, x, y, h, lit, dark, cap, capdark, snow, slope=1.0):
    """a mountain: a lit and a shaded face, a cap of snow with a ragged hem"""
    for j in range(h):
        r = int((j + 1) * slope)
        for d in range(-r, r + 1):
            ridge = (j // 8 % 2) * 2 - 1 if j > 6 else 0          # the ridge between the faces bends
            left = d < ridge + j * 0.12
            hem = snow - 5 + abs((d + 64) % 14 - 7) * 1.5 + (3 if left else -1)
            c = (cap if left else capdark) if j < hem else (lit if left else dark)
            land.put(cv, x + d, y + j, c)
    return cv


def pine(cv, x, y, h, c, dark, snow):
    """a fir with snow on its boughs; its foot at y"""
    for j in range(3):
        land.put(cv, x, y - j, dark), land.put(cv, x - 1, y - j, dark)
    n = max(2, h // 8)
    for t in range(n):
        top = y - 3 - (t + 1) * (h - 3) // n
        d0 = 2 + (n - t) * 2.0
        for j in range((h - 3) // n + 3):
            r = int(d0 * (j + 1) / ((h - 3) // n + 3) + 0.5)
            for d in range(-r - 1, r + 1):
                land.put(cv, x + d, top + j, snow if j < 2 + (d % 3 == 0) and d <= 0 or d == -r - 1 else c if d < r * 0.4 else dark)


def crystal(cv, x, y, h, w, lean, cols):
    """a tall ice crystal: three faces, a slanted tip; its foot at y"""
    lit, mid, dark, rim = cols
    for j in range(h):
        sx = x + lean * j / float(h)
        r = w if j < h - w * 1.6 else max(0, int((h - j) / 1.6))
        for d in range(-r, r + 1):
            land.put(cv, int(sx) + d, y - j, rim if d == -r else lit if d < -w * 0.25 else mid if d < w * 0.45 else dark)


def hills(kind):
    far, mid = Canvas(W, 160), Canvas(W, 144)
    if kind == "snow":
        for x, y, h in ((64, 34, 126), (208, 48, 112), (312, 26, 134), (448, 42, 118)):
            peak(far, x, y, h, F[2], F[3], F[1], F[2], 18)
        for x, y, h in ((0, 60, 100), (136, 52, 108), (256, 64, 96), (384, 56, 104)):
            peak(far, x, y, h, F[1], F[2], F[0], F[1], 20)
        for x in range(W):
            land.fill(far, x, 116 + land.wave(x, ((6, 3, 0), (3, 7, 1))), F[1], F[0])
        for x in range(W):                                      # snow slopes, one behind the other
            land.fill(mid, x, 46 + land.wave(x, ((14, 2, 1), (6, 5, 0))), M[0], M[5])
        top = lambda x: next(y for y in range(144) if mid.p[y][x % W] is not None)
        for i in range(17):
            x = i * 32 + (0, 8, 16, 4)[i % 4]
            if i % 5 != 3:
                pine(mid, x, top(x) + 4, (22, 30, 18, 26)[i % 4], M[3], M[4], M[5])
        for x in range(W):
            land.fill(mid, x, 76 + land.wave(x, ((9, 3, 3), (4, 7, 0))), M[1], M[5])
        for i in range(9):
            x = i * 56 + (0, 24, 8)[i % 3]
            y = next(y for y in range(60, 144) if mid.p[y][x % W] == M[1])
            pine(mid, x, y + 5, (38, 30, 44)[i % 3], M[3], M[4], M[5])
        for x in range(W):
            land.fill(mid, x, 108 + land.wave(x, ((5, 4, 0), (3, 9, 2))), M[2], M[0])
        return far, mid
    # the ice cave: a wall with light in it, great crystals
    for x in range(W):
        land.fill(far, x, 44 + land.wave(x, ((10, 2, 0), (6, 5, 2), (3, 12, 1))), F[2], F[1])
    for i, (x, y, r) in enumerate(((48, 96, 26), (150, 88, 34), (262, 98, 24), (356, 86, 34), (460, 96, 28))):      # arches the light falls through
        land.blob(far, x, y, r, r * 1.1, F[1]), land.blob(far, x, y + 4, r - 7, r, F[0])
    for x, h, w, l in ((8, 74, 7, 10), (100, 96, 9, -8), (118, 60, 6, 12), (206, 90, 9, 8), (306, 100, 9, -10), (320, 64, 6, 8), (410, 92, 9, 10), (424, 58, 6, 16), (498, 60, 6, -10)):
        crystal(far, x, 140, h, w, l, (F[1], F[2], F[3], F[0]))
    for x in range(W):
        land.fill(far, x, 122 + land.wave(x, ((7, 3, 1), (4, 7, 0))), F[2], F[1])
    for x in range(W):
        land.fill(mid, x, 74 + land.wave(x, ((12, 2, 2), (6, 5, 0), (3, 11, 1))), M[1], M[0])
    for x, h, w, l in ((40, 64, 8, -14), (56, 86, 10, 4), (74, 52, 7, 16), (176, 58, 7, -14), (190, 74, 9, 6), (290, 50, 7, -12), (304, 90, 11, 2), (324, 60, 8, 16),
                       (420, 78, 10, -6), (438, 54, 7, 14)):
        crystal(mid, x, 116, h, w, l, (M[1], M[2], M[3], M[5]))
    for x in range(W):
        land.fill(mid, x, 100 + land.wave(x, ((8, 3, 0), (4, 7, 2))), M[2], M[0])
        land.fill(mid, x, 126 + land.wave(x, ((4, 4, 1), (3, 9, 0))), M[3], M[2])
    return far, mid


# ---- the pine cone, and the old one ------------------------------------------------------------------------------------------------
def oval(cv, x, y, a, b, turn, c):
    """a turned ellipse, one colour"""
    ca, sa, r = math.cos(turn), math.sin(turn), max(a, b) + 1
    for py in range(int(y - r), int(y + r) + 1):
        for px in range(int(x - r), int(x + r) + 1):
            u, v = px + 0.5 - x, py + 0.5 - y
            if ((u * ca + v * sa) / a) ** 2 + ((v * ca - u * sa) / b) ** 2 <= 1:
                cv.set(px, py, c)


def cone_body(cv, tip, base, r, rows, across, phase=0.0, frosty=1, gape=1.0):
    """a pine cone from its tip to its foot: pointed scales in crossing spirals, their lips light (frosted where the light falls), a dark line under each"""
    (tx, ty), (bx, by) = tip, base
    L = math.hypot(bx - tx, by - ty)
    dx, dy = (bx - tx) / L, (by - ty) / L
    e = rows / L * gape
    for y in range(cv.h):
        for x in range(cv.w):
            ux, uy = x + 0.5 - tx, y + 0.5 - ty
            t, v = (ux * dx + uy * dy) / L, uy * dx - ux * dy
            if not 0 <= t <= 1:
                continue
            w = r * math.sin(math.pi * min(1.0, 0.04 + t * 0.74)) ** 0.8 * (1.05 - 0.16 * ((t * rows) % 1))      # the scales stand out at the sides
            if t > 0.86:
                w *= math.sqrt(max(0.0, 1 - ((t - 0.86) / 0.15) ** 2)) * 0.45 + 0.55
            if abs(v) > w:
                continue
            q = v / w
            th = math.asin(q) / (math.pi / 2) + phase
            a, b = t * rows + th * across, t * rows - th * across
            fa, fb = a % 1, b % 1
            nx, ny = -dy * q + dx * (t - 0.5) * 0.8, dx * q + dy * (t - 0.5) * 0.8
            n = nx * hs.LIGHT_DIR[0] + ny * hs.LIGHT_DIR[1]
            k = 0 if n > 0.60 else 1 if n > 0.02 else 2
            low = min(fa, fb)
            if low < e:
                c = BRN[3]
            elif low < e * 2.1:
                c = ICE[0] if frosty and n > 0.30 else BRN[max(0, k - 1)]
            else:
                c = BRN[k]
            cv.p[y][x] = c


def eye(cv, x, y, w, h, look=(0, 0), brow=0):
    """a white eye with a big pupil, its brow a red slant (1 left eye, -1 right eye)"""
    hs.ellipse(cv, x, y, w, h, BRN, flat=WHITE)
    hs.ellipse(cv, x + look[0], y + look[1], w * 0.52, h * 0.56, BRN, flat=INK)
    if brow:
        hs.capsule(cv, x - brow * w * 1.1, y - h * 1.25, x + brow * w * 1.0, y - h * 0.65, max(0.8, w * 0.32), BRN, flat=RED)


def swirl(cv, x, y, r):
    """a dizzy eye"""
    hs.ellipse(cv, x, y, r, r, BRN, flat=WHITE)
    for i in range(90):
        a, q = i / 90.0 * 3.4 * math.pi, r * 0.80 * i / 90.0
        cv.set(int(x + math.cos(a) * q), int(y + math.sin(a) * q), INK)


def small_eyes(cv, x, y, gap=6, mode=0):
    """3 x 4 each: 0 cross, 1 slits, 2 dizzy"""
    for i in (0, 1):
        ex = x + i * gap
        if mode == 2:
            for k in range(3):
                cv.set(ex + k, y + k, INK), cv.set(ex + 2 - k, y + k, INK)
            continue
        cv.rect(ex, y + mode * 2, ex + 2, y + 3, WHITE)
        cv.rect(ex, y + 1 + mode, ex + 1, y + 3 - (mode == 0), INK)
        for k in range(3):                                      # the brow, falling to the middle
            cv.set(ex + (k if i == 0 else 2 - k), y - 2 + k // 2 + mode * 2 + (k > 0), RED)


def cone(f):
    """the cone: stands, tucks in, slides (2), sits dizzy"""
    cv = Canvas(24, 24)
    if f == 0:
        for x in (8.0, 15.4):
            hs.capsule(cv, x, 19.5, x - 0.8, 21.4, 1.7, BRN, flat=BRN[3])
        cone_body(cv, (12, 0.6), (12, 21.0), 8.6, 4, 1.5)
        small_eyes(cv, 7, 11)
    elif f == 1:
        cone_body(cv, (13, 7.0), (12, 22.8), 10.6, 3, 1.5)
        small_eyes(cv, 6, 14, mode=1)
        for x, y in ((1, 11), (3, 7), (22, 10), (20, 6)):       # it shivers
            cv.set(x, y, ICE[0]), cv.set(x, y + 1, ICE[1])
    elif f < 4:
        cone_body(cv, (0.8, 15.6), (20.8, 15.6), 7.4, 4, 1.5, phase=(f - 2) * 0.33)
        cv.rect(7, 13, 9, 16, WHITE), cv.rect(7, 14, 8, 15, INK)
        cv.set(5, 11, RED), cv.set(6, 11, RED), cv.set(7, 11, RED), cv.set(8, 12, RED), cv.set(9, 12, RED)
    else:
        for x in (6.0, 17.5):
            hs.capsule(cv, x, 21, x + (-1.4 if x < 12 else 1.4), 21.6, 1.5, BRN, flat=BRN[3])
        cone_body(cv, (14.0, 4.6), (11.6, 22.4), 9.2, 3, 1.5, frosty=0)
        small_eyes(cv, 7, 12, 7, mode=2)
        cv.rect(11, 17, 13, 18, DRED)
        for x, y in ((4, 6), (9, 2), (21, 5)):
            for dx, dy in ((0, -1), (-1, 0), (0, 0), (1, 0), (0, 1)):
                cv.set(x + dx, y + dy, GOLD if dx or dy else WHITE)
    cv.outline(OUT)
    if f in (2, 3):
        for i, (x, y) in enumerate(((21, 21), (23, 18), (22, 9), (20, 22), (23, 21)) if f == 2 else ((22, 20), (23, 14), (21, 8), (21, 22), (23, 19))):
            cv.set(x, y, WHITE if i % 2 else ICE[0])
        for x in range(4, 20):
            cv.set(x, 23, ICE[1] if (x + f * 2) % 4 else WHITE)
    return cv


def icicle(f):
    """0 the icicle: it hangs from the sprite's top row; 1 a shard, at the bottom"""
    cv = Canvas(16, 24)
    if f == 0:
        for x0, h, r in ((3.5, 11, 2.6), (12.5, 13, 2.6), (8.0, 22, 4.6)):
            for y in range(h):
                q = r * (1 - y / float(h)) ** 0.75 + (0.5 if y % 6 < 2 else 0)
                for x in range(16):
                    d = x + 0.5 - x0
                    if abs(d) <= q:
                        cv.p[y][x] = WHITE if -q * 0.72 < d < -q * 0.28 and y < h * 0.8 else ICE[0] if d < q * 0.1 else ICE[1] if d < q * 0.62 else ICE[2]
        cv.outline(OUT)
        for x in range(2, 15):
            if cv.p[0][x]:
                cv.p[0][x] = ICE[1]
    else:
        for y in range(11):
            q = 0.6 + y * 0.42 if y < 8 else 3.8 - (y - 7) * 1.2
            for x in range(16):
                d = x + 0.5 - (8 + (5 - y) * 0.35)
                if abs(d) <= q:
                    cv.p[12 + y][x] = WHITE if d < -q * 0.3 and y > 2 else ICE[0] if d < q * 0.2 else ICE[1] if d < q * 0.6 else ICE[2]
        cv.outline(OUT)
    return cv


def snowcap(cv, x, y, w, n):
    """snow on its head, running down between the scales"""
    for k in range(-w, w + 1):
        d = int(n * (1 - (abs(k) / (w + 0.5)) ** 2) ** 0.5) + (k * k + k) % 3
        for j in range(d):
            cv.set(x + k, y + abs(k) * abs(k) // (w * 2) + j, WHITE if j < d - 2 or k < 0 else ICE[0] if j < d - 1 else ICE[1])


def beard(cv, x, y, droop=0):
    """an old one: a moustache of frost"""
    for d in (-1, 1):
        hs.capsule(cv, x + d * 1.5, y, x + d * 6.5, y + 1.5 + droop, 1.9, BRN, flat=WHITE)
        hs.capsule(cv, x + d * 6.5, y + 1.5 + droop, x + d * 10, y + 4.5 + droop * 1.5, 1.2, BRN, flat=ICE[0])
        for k in range(3):
            cv.set(int(x + d * (4 + k * 2)), int(y + 3 + k * 0.7 + droop), ICE[1])


def boss4(f):
    """OLD CONE: stands, tucks in, slides (2), dizzy (its crown open, soft and pink), hit"""
    cv = Canvas(48, 48)
    if f == 0:
        for d in (-1, 1):
            hs.capsule(cv, 24 + d * 7, 42, 24 + d * 8 - 1, 44.6, 2.8, BRN, flat=BRN[3])
        cone_body(cv, (24, 1.5), (24, 44), 18.6, 5, 2.4)
        snowcap(cv, 24, 1, 6, 8)
        eye(cv, 16.5, 23, 4.6, 5.2, (-1.3, 0.8), 1), eye(cv, 29.0, 23, 4.6, 5.2, (-1.3, 0.8), -1)
        beard(cv, 23, 32)
    elif f == 1:
        cone_body(cv, (26, 10), (24, 46.4), 21.6, 4, 2.4)
        snowcap(cv, 26, 10, 7, 7)
        for d, x in ((1, 15.5), (-1, 28.5)):                    # two slits under red brows
            hs.ellipse(cv, x, 31, 4.6, 2.6, BRN, flat=WHITE), hs.ellipse(cv, x - 1.4, 31.4, 2.0, 2.0, BRN, flat=INK)
            hs.capsule(cv, x - d * 5.4, 26.4, x + d * 4.6, 29.6, 1.5, BRN, flat=RED)
        beard(cv, 22, 38)
    elif f < 4:
        cone_body(cv, (1, 30), (43, 30), 16.2, 5, 2.4, phase=(f - 2) * 0.21)
        eye(cv, 16.5, 27, 4.2, 4.6, (-1.5, 0.4), 0)
        hs.capsule(cv, 11.0, 20.5, 22.0, 22.0, 1.5, BRN, flat=RED)
        for k in range(4):                                      # its moustache blown back
            hs.capsule(cv, 11 + k * 3, 36, 17 + k * 4, 38 + (k + f) % 2 * 2, 1.5, BRN, flat=WHITE if k < 2 else ICE[0])
    else:
        sq = f == 5
        cy = 6 if sq else 0
        for d in (-1, 1):
            hs.capsule(cv, 24 + d * 11, 44, 24 + d * 15, 44.4, 2.6, BRN, flat=BRN[3])
        cone_body(cv, (24, 9 + cy), (24, 44.6), 20.0 if sq else 18.4, 4, 2.4, frosty=0, gape=1.3)
        for k in range(-4, 5):                                  # the crown, open: here a foot does it good
            hs.capsule(cv, 24 + k * 2.2, 15 + cy + abs(k) * 0.5, 24 + k * 3.6, 6 + cy + abs(k) * 1.3, 1.7, BRN, flat=SOFT if k % 2 == 0 else WHITE)
        if sq:
            for x in (15, 32):
                for k in range(-4, 5):
                    for t in (0, 1):
                        cv.set(x + k + t, 29 + k // 1, INK), cv.set(x + k + t, 29 - k, INK)
            hs.ellipse(cv, 24, 37, 4.6, 3.6, BRN, flat=DRED)
        else:
            swirl(cv, 15.5, 25, 5.2), swirl(cv, 32.5, 25, 5.2)
            beard(cv, 24, 34, 2)
            hs.ellipse(cv, 24, 38, 2.6, 2.2, BRN, flat=DRED)
    cv.outline(OUT)
    if f in (2, 3):
        for i in range(12):
            x, y = 40 + (i * 5 + f * 3) % 8, 44 - (i * 7 + f * 4) % 22
            if cv.get(x, y) is None:
                cv.set(x, y, WHITE if i % 3 else ICE[1])
                cv.set(x - 1, y, ICE[0]) if cv.get(x - 1, y) is None and i % 2 else None
        for x in range(8, 42):
            cv.set(x, 47, WHITE if (x + f * 3) % 7 < 2 else ICE[1])
    if f == 1:
        for x, y in ((2, 24), (4, 18), (45, 22), (43, 16)):
            for j in range(4):
                cv.set(x, y + j, ICE[1] if j else WHITE)
    return cv


def boss4_flower():
    """healed: a larch cone in blossom, a great rosy flower with a ruff of fresh needles"""
    cv = Canvas(48, 48)
    for k in range(-7, 8):                                      # the needles
        a = k * 0.21
        hs.capsule(cv, 24 + math.sin(a) * 12, 27 + math.cos(a) * 10, 24 + math.sin(a) * 21, 26 + math.cos(a) * 19, 1.3, BRN, flat=GREEN)
    for r, n, l, w, o in ((15.5, 14, 6.6, 4.0, 0.0), (12.0, 11, 5.6, 3.6, 0.5)):      # two rings of petals
        for k in range(n):
            a = (k + o) * 2 * math.pi / n - math.pi / 2
            x, y = 24 + math.cos(a) * r, 23 + math.sin(a) * r * 0.96
            oval(cv, x, y, l + 0.9, w, a, DRED), oval(cv, x, y, l, w - 1.0, a, SOFT if r > 13 else WHITE)
            oval(cv, x + math.cos(a) * 2, y + math.sin(a) * 2, l * 0.4, 0.9, a, WHITE if r > 13 else SOFT)
    hs.ellipse(cv, 24, 23.5, 12.2, 11.4, BRN, flat=BRN[3])
    hs.ellipse(cv, 24, 23.5, 11.4, 10.6, [BRN[0], BRN[0], BRN[1], BRN[2]])
    for x in (19, 29):                                          # large happy eyes
        hs.ellipse(cv, x, 22, 2.6, 3.6, BRN, flat=INK), cv.rect(x - 2, 20, x - 1, 21, WHITE), cv.set(x + 1, 24, WHITE)
    for k in range(-4, 5):
        cv.set(24 + k, 28 + (0 if abs(k) > 3 else 1 if abs(k) > 1 else 2), INK)
    cv.rect(22, 29, 26, 29, DRED)
    for x in (14, 32):
        cv.rect(x, 26, x + 2, 27, SOFT)
    cv.outline(OUT)
    return cv


# ---- the vine that grows sideways (palette "grow") ------------------------------------------------------------------------------------------------
BEAN = [YEL[0], YEL[0], YEL[1], P_BRN[0]]


def vine(f):
    """16 x 8, side by side: flat and lit on top, a tendril or a yellow flower below"""
    cv = Canvas(16, 8)
    for x in range(16):
        d = (4, 4, 5, 5, 5, 5, 4, 4, 4, 4, 5, 5, 5, 5, 4, 4)[x]
        for y in range(d + 2):
            cv.p[y][x] = G_OUT if y in (0, d + 1) else GRN[0] if y == 1 else GRN[1] if y == 2 else GRN[2] if y < d else GRN[3]
        if x % 8 == 5:                                          # a joint in the stem
            cv.p[2][x], cv.p[3][x] = GRN[2], GRN[3]
    if f == 0:
        for x, y in ((9, 4), (10, 4), (9, 5), (10, 5), (11, 5), (10, 6)):
            cv.p[y][x] = YEL[0] if y < 5 or x == 9 else YEL[1]
        for x, y in ((8, 6), (9, 6), (11, 6), (12, 6), (12, 5), (10, 7), (9, 7)):
            cv.p[y][x] = G_OUT
        cv.p[5][10] = P_WHITE
    else:
        for x, y in ((3, 6), (4, 6), (5, 6), (4, 7)):
            cv.p[y][x] = GRN[1] if y == 6 else G_OUT
        for x, y in ((2, 6), (6, 6), (3, 7), (5, 7)):
            cv.p[y][x] = G_OUT
    return cv


def vinetip(f):
    """the growing end (it grows to the right), curled up like a young fern: the stem comes in at the left, rows 4 to 10 (the vine's rows, 4 px lower)"""
    cv = Canvas(16, 16)
    for x in range(0, 9):
        for y, c in ((5, GRN[0]), (6, GRN[1]), (7, GRN[2]), (8, GRN[3])):
            cv.set(x, y, c)
    cx, cy = 9.5 - f * 0.5, 7.0
    hs.ellipse(cv, cx, cy, 5.2, 5.2, GRN)
    for i in range(70):                                         # the curl's own line
        a, q = math.pi * 0.55 - i / 70.0 * 2.9 * math.pi - f * 0.4, 4.0 * (1 - i / 78.0)
        cv.set(int(cx + math.cos(a) * q), int(cy + math.sin(a) * q), G_OUT if i < 62 else YEL[0])
    cv.set(int(cx), int(cy), YEL[0]), cv.set(int(cx) - 1, int(cy), YEL[1])
    hs.capsule(cv, 3.0, 9.5, 4.0 + f, 12.0, 1.3, GRN, flat=GRN[1])
    cv.outline(G_OUT)
    return cv


def bean(cv, x, y, s):
    """a plump golden bean on its side, speckled brown: a seed that grows sideways"""
    for i in range(-10, 11):
        u = i / 10.0
        r = s * (2.9 - 0.5 * (1 - abs(u)))
        hs.ellipse(cv, x + u * 3.8 * s, y - u * u * 1.1 * s, r, r, BEAN)
    lit = [(X, Y) for Y in range(cv.h) for X in range(cv.w) if cv.p[Y][X] in BEAN]
    x0 = min(p[0] for p in lit)
    for X, Y in lit:
        if (X - x0) in ((4, 8, 12) if s > 1.2 else (3, 6, 9)) and cv.get(X, Y + 1) in BEAN + [P_BRN[1]]:
            cv.p[Y][X] = P_BRN[1]
    cv.set(int(x0 + 1), int(y - 1), P_WHITE), cv.set(int(x0 + 2), int(y - 2), P_WHITE)


def vineseed():
    cv = Canvas(16, 16)
    bean(cv, 7.5, 10, 1.0)
    for x, y in ((14, 8), (14, 7), (13, 6), (12, 5), (12, 4), (13, 3)):
        cv.set(x, y, GRN[0])
    cv.outline(G_OUT)
    return cv


def vinepod():
    """as the other pods: a bush, its ripe seed on top"""
    cv = Canvas(24, 24)
    hs.capsule(cv, 12, 23, 12, 10, 1.4, GRN)
    for d in (-1, 1):
        hs.capsule(cv, 12, 20, 12 + d * 7, 16, 1.6, GRN, flat=GRN[1 if d < 0 else 2])
        hs.capsule(cv, 12, 15, 12 + d * 6, 11, 1.4, GRN, flat=GRN[1 if d < 0 else 2])
    bean(cv, 12, 7.0, 1.35)
    cv.outline(G_OUT)
    return cv


DRAW = {"vine": vine, "vinetip": vinetip, "vinepod": lambda f: vinepod(), "vineseed": lambda f: vineseed(),
        "cone": cone, "icicle": icicle, "boss4": boss4, "boss4_flower": lambda f: boss4_flower()}
