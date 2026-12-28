"""Tapir Trail art: world 3, two skies: an old wood by day and by night (what may stand here: art_worlds.py).
MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.

The land: dark earth full of roots. Dry it lies under fallen leaves, awake under ivy, ferns and toadstools; its branch is a shelf
of fungus, its thorns are brambles. What holds by day is gold and pointed like the sun, what holds by night is silver and round
like the moon; what does not hold now is a thin dotted line.
In the hills the last colour of the near palette is a light: by day a dull cap or a mote of dust, by night it glows."""
import math
import random

import art_land as land
import house_style as hs

Canvas = hs.Canvas
pal, rgb = land.pal, land.rgb
O, E1, E2, E3, E4, S1, S2, G1, G2, G3, T1, T2, FP, FW, FY = land.LAND[0]

# ---- palettes: the forest, the hollow, the clearing; by day, then by night ------------------------------------------------------------------
THORN = (0xe08ce8, 0x8c3ca4)
GREENS = (0xd8f068, 0x80c040, 0x3c8040)
LAND = [pal(0x2c1c24, 0xc09c74, 0x8a6a50, 0x6a4e42, 0x4c3634, 0xf8b850, 0xcc6c34, *GREENS, *THORN, 0xf4587c, 0xfffaf0, 0xffe060),
        pal(0x28121c, 0xc48c5c, 0x905c42, 0x6c4034, 0x4c2a2a, 0xf8c868, 0xc87838, *GREENS, *THORN, 0xf4587c, 0xfffaf0, 0xffe060),
        pal(0x2c2034, 0xc4a49c, 0x907478, 0x705660, 0x503c4a, 0xffc478, 0xd87c58, 0xc8f080, 0x68bc5c, 0x2c7c54, *THORN, 0xf4608c, 0xfffaf0, 0xffe060)]
SKY = [(0xc4b078, 0xf8ecbc, 0x50b0d0, 0xe8fcc0), (0xf0bc70, 0xfce8b0, 0x8cdcd8, 0xf4fcc8), (0xcc9cac, 0xfce4cc, 0x78b4f4, 0xfcf4d8)]
FAR = [(pal(0xe8d8a4, 0xd8c48e, 0xc4ae7c, 0xf8f0cc), pal(0xc4ec9c, 0xa0d48c, 0x80bc80, 0xf4ffd0)),
       (pal(0xdcb080, 0xc89a6e, 0xb4865e, 0xeccc98), pal(0xd0dc98, 0xb8c884, 0xa0b274, 0xf0f8b8)),
       (pal(0xecc8bc, 0xdcb4b0, 0xc8a0a4, 0xfce8d8), pal(0xc8f0cc, 0xa8dcbc, 0x88c4ac, 0xfcfce0))]
MID = [(pal(0xc8ac70, 0xb49460, 0x9c7c54, 0x86684a, 0x705442, 0xdcb478), pal(0x9cd464, 0x78b854, 0x589c4c, 0x408048, 0x306842, 0xf89878)),
       (pal(0xb48a60, 0xa07652, 0x8c6448, 0x785440, 0x644638, 0xd4a878), pal(0xa4c070, 0x84a860, 0x688f54, 0x50784c, 0x3e6244, 0xf4b070)),
       (pal(0xcc9c94, 0xb88888, 0xa2747c, 0x8c6270, 0x765264, 0xe4b4a0), pal(0x98d890, 0x74bc80, 0x58a074, 0x448468, 0x366c5c, 0xf8a4a8))]
# 1 outline, 2 white, 3-6 the day leaf, 7-10 the moon leaf, 11 the ghosts' line
DAYL, MOONL = (0xfff0a0, 0xffc83c, 0xf09020, 0xb85418), (0xf8fcff, 0xc8d4f4, 0x94a4dc, 0x5c6cb0)
EXTRA = [pal(0x2c1c34, 0xffffff, *DAYL, *MOONL, 0x7c6c70), pal(0x28122c, 0xffffff, *DAYL, *MOONL, 0x705048), pal(0x2c2034, 0xffffff, *DAYL, *MOONL, 0x806c84)]
EXTRA_N = pal(0x100c30, 0xffffff, *DAYL, *MOONL, 0xb0b8f0)
N_THORN = (0xe894f8, 0x8c44c0)
NIGHT = {
    "forest": dict(land=pal(0x100c30, 0x7880cc, 0x484c98, 0x343474, 0x242456, 0xc4d0ff, 0x7480d4, 0x94f4d8, 0x38a8ac, 0x1c607c, *N_THORN, 0xf080c0, 0xf4f8ff, 0xfff0a0),
                   extra=EXTRA_N, sky=[rgb(v) for v in (0x181850, 0x8484d8, 0x141c60, 0x78a8e0)],
                   far=(pal(0x7c80d0, 0x686cc0, 0x585cae, 0x9ca0e4), pal(0x70a0d8, 0x5c8ccc, 0x4c78ba, 0xa0d4f0)),
                   mid=(pal(0x747ccc, 0x6068ba, 0x5056a2, 0x42478c, 0x363a78, 0xffe890), pal(0x64a4c8, 0x508cb4, 0x40769c, 0x326086, 0x284e72, 0xfff0a0))),
    "hollow": dict(land=pal(0x140a2c, 0x9078c0, 0x604c90, 0x46366e, 0x302450, 0xd8ccff, 0x8c78cc, 0x94f4d8, 0x38a8ac, 0x1c607c, *N_THORN, 0xf080c0, 0xf4f8ff, 0xfff0a0),
                   extra=EXTRA_N, sky=[rgb(v) for v in (0x5c78cc, 0xa0c4f0, 0x5c98d8, 0xa8ecf0)],
                   far=(pal(0x7c70b8, 0x6c60a8, 0x5c5296, 0xa49cd8), pal(0x6884bc, 0x5874ac, 0x4a649a, 0xa0d0ec)),
                   mid=(pal(0x7464b0, 0x62549e, 0x52468a, 0x443a78, 0x363064, 0xffdc88), pal(0x5c90b4, 0x4c7ca2, 0x3e6a90, 0x32587e, 0x28486c, 0xfff0a0))),
    "clearing": dict(land=pal(0x0c1030, 0x80a0dc, 0x4c68a8, 0x364c84, 0x243462, 0xd4e8ff, 0x7898dc, 0xa0f8e0, 0x3cacb4, 0x1c6484, *N_THORN, 0xf080c0, 0xf4f8ff, 0xfff0a0),
                     extra=EXTRA_N, sky=[rgb(v) for v in (0x1c1c60, 0x90a4ec, 0x18246c, 0x90ccf4)],
                     far=(pal(0x8098dc, 0x6c84cc, 0x5a72ba, 0xacc4f4), pal(0x74b4e0, 0x60a0d0, 0x508cbe, 0xb4e8f8)),
                     mid=(pal(0x6078c0, 0x4e66ac, 0x425698, 0x364884, 0x2c3a70, 0xffe890), pal(0x5098bc, 0x4084a8, 0x327094, 0x285c80, 0x204a6c, 0xfff0a0))),
}


# ---- the ground --------------------------------------------------------------------------------------------------------------------------------
def roots():
    """a 32 x 32 patch: a root that runs down through each second cell and meets itself at the cells' edges; stones, an acorn, rootlets between"""
    cv = Canvas(32, 32)
    cv.rect(0, 0, 31, 31, E3)
    for qy, bend in ((0, -2.6), (16, 3.4)):
        for y in range(16):
            x = int(round(6 + bend * math.sin(y / 16.0 * math.pi) ** 2))
            w = 3 if 5 < y < 11 else 2
            for d in range(w):
                cv.p[qy + y][x + d] = E2
            cv.p[qy + y][x + w] = E4
            if y in (7, 8) and qy:
                cv.p[qy + y][x] = E1
        for i in range(6):                                      # a side root, thinner and thinner
            d = 1 if qy == 0 else -1
            X, Y = (7 + i if d > 0 else 7 - i), qy + 9 + i // 2
            cv.p[Y][X], cv.p[Y + 1][X] = E2, E4
    for x, y, w in ((20, 4, 5), (27, 11, 3), (18, 21, 3), (25, 25, 5), (12, 3, 3), (12, 24, 3)):       # stones
        for dy in range(3):
            for dx in range(w):
                if not (dx in (0, w - 1) and dy != 1):
                    cv.p[y + dy][x + dx] = E2 if dy == 0 else E4 if dy == 2 else E2 if dx < w - 1 else E4
    for i, (x, y) in enumerate(((19, 12), (20, 12), (21, 13), (22, 14), (22, 15), (26, 18), (27, 19), (28, 19), (29, 20))):
        cv.p[y][x] = E4
    for x, y in ((1, 12), (14, 11), (30, 3), (29, 29), (2, 28), (24, 1), (13, 30), (17, 28), (23, 20)):
        cv.p[y][x] = E4
    return cv


def cut(cv, x, y):
    t = Canvas(8, 8)
    for dy in range(8):
        for dx in range(8):
            t.p[dy][dx] = cv.p[y + dy][x + dx]
    return t


# fallen leaves, one over the other (0 light, 1 dark, x the vein); ivy
LITTER = (("aaaabaaaaabbaaab", "aavaabaavaabaava", "aaaaabaaaaabaaab", "bavabbbaavbbbavb", ".bab..bbab..bbb.", "..b....bb....b.."),
          ("abaaaabaaaaabaaa", "aabaavabaavaabaa", "abaaaaabaaaaabaa", "abbavbbbbavbbbba", "b.bbab..bbb..bab", "....b....b....b."))
IVY = (("aaaaaaaaaaaaaaaa", "aabaaaabaaabaaaa", "abbbaabbbabbbaab", "bbcbbbbcbbbcbbbb", "cbbbcbbbbcbbbcbb", ".cbc..cbbc.cbc.c", "..c....bc...c...", ".......c........"),
       ("aaaaaaaaaaaaaaaa", "abaaabaaaabaaaba", "bbbabbbaabbbabbb", "bcbbbcbbbbcbbbcb", "bbbcbbbcbbbbcbbb", "cbc.cbc..cbbc.cb", ".c...c....cb...c", "...........c...."))


def cell(base, top, left, right, bottom, look):
    """a cell of ground with open sides: top (1 dry, 2 awake), left, right, bottom"""
    cv = Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            cv.p[y][x] = base.p[y + 16 * look][x]
    wob = (0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0)       # the sides: bark, a little in and out
    for y in range(16):
        if left:
            w = wob[y]
            cv.p[y][0] = None
            for d, c in ((0, O), (1, E1 if y % 8 not in (1, 2) else E2), (2, E2), (3, E3 if y % 8 != 6 else E4)):
                cv.p[y][w + d] = c
        if right:
            w = wob[(y + 6) % 16]
            cv.p[y][15] = None
            for d, c in ((0, O), (1, E4), (2, E4 if y % 5 else E2)):
                cv.p[y][15 - w - d] = c
    if bottom:
        for x in range(16):
            d = 1 if x % 8 in (2, 3, 4) else 0                   # root ends look out below
            cv.p[15][x] = O if d else None
            cv.p[14][x], cv.p[13][x] = E2 if d and x % 8 != 4 else O if not d else E4, E4
    if top:
        rows, key = (LITTER, {"a": S1, "b": S2, "v": E4}) if top == 1 else (IVY, {"a": G1, "b": G2, "c": G3})
        for x in range(16):
            cv.p[0][x] = O
            low = 0
            for i, r in enumerate(rows[look]):
                if r[x] != ".":
                    cv.p[1 + i][x] = key[r[x]]
                    low = i
            if top == 1 or low < 7:
                cv.p[2 + low][x] = E4
            if top == 2 and x in ((3, 11) if look else (6, 14)):
                cv.p[1][x] = FW if x > 8 else G1
        for side, x in ((left, 0), (right, 15)):
            if side:
                cv.p[0][x] = None
                for y in range(1, 6):
                    cv.p[y][x] = O
    for side, x, d in ((left, 0, 1), (right, 15, -1)):
        if bottom and side:
            cv.p[15][x], cv.p[15][x + d], cv.p[14][x], cv.p[14][x + d], cv.p[14][x + 2 * d] = None, None, None, O, O
            cv.p[13][x + d] = E2 if d > 0 else E4
            cv.p[13][x] = O
    return cv


def art(rows, key, w=8, h=8):
    cv = Canvas(w, h)
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c in key:
                cv.p[h - len(rows) + y][x] = key[c]
    return cv


KEY = {"o": O, "1": E1, "2": E2, "3": E3, "4": E4, "s": S1, "t": S2, "a": G1, "b": G2, "c": G3, "p": FP, "w": FW, "y": FY, "u": T1, "v": T2}
TUFTS = {"dry0": ("..ss....", ".s..s...", ".t.st.s.", ".t.t.t.t"), "dry1": ("......s.", ".s...ss.", "sst..t2.", ".t2..2.."), "dry2": ("...ss...", ".ssst...", "..t2..s."),
         "dry3": ("....2...", ".2..2.2.", "..2.22..", "...22..."),
         # ferns; a fiddlehead; toadstools; bluebells
         "green0": ("a......a", "ba.a..ab", ".ba.aab.", "a.bab.ba", "ba.bcba.", ".babcb..", "..bcc..."), "green1": (".aa.....", "a..a..aa", "..aa.a.a", "..b..b..", ".ab..ba.", "..bb.b..", "...bcb.."),
         "green2": ("..ppp...", ".pwppp..", "ppppwpo.", "..ww....", "..w1.ab.", "a.w1.b.a"), "green3": ("....aa..", "...a..p.", "..b.p.p.", ".pb.p...", ".pb.b.a.", "..bcb.b."),
         "green4": (".....pp.", ".pp.pwpp", "pwpp.w1.", ".w1..w1.", ".w1a.w1b"), "green5": ("...yy...", "..ywwy..", "...yy...", "a..b..a.", "ba.b.ab.", ".bcbcb.."),
         "sprout0": ("..a..a..", "...bb...", "...c...."), "sprout1": (".aa.....", "...b.a..", "...cb...")}


def ground():
    base = roots()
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
    cv = Canvas(16, 16)                                         # the open inside of the ground: roots in the dark
    for y in range(16):
        for x in range(16):
            v = (x + int(round(1.6 * math.sin(y * math.pi / 8)))) % 8
            cv.p[y][x] = O if v in (2, 3) or (v == 6 and y % 8 < 3) else E4
    for q in range(4):
        add("back%d" % q, cut(cv, q % 2 * 8, q // 2 * 8))
    for n in ("dry0", "dry1", "dry2", "dry3", "green0", "green1", "green2", "green3", "green4", "green5", "sprout0", "sprout1"):
        add(n, art(TUFTS[n], KEY))
    for k in (0, 1):                                            # a shelf of fungus: a lit cap, the gills below; awake moss and spots on it
        a, b, c = (S1, S2, E2) if not k else (G1, G2, G3)
        cv = Canvas(32, 8)
        for x in range(32):
            end = min(x, 31 - x)
            low = 6 if end > 5 else 5 if end > 2 else 4 if end > 0 else 3
            for y in range(low + 1):
                col = O if y in (0, low) else a if y == 1 else b if y == 2 else (E1 if x % 3 else E4) if y > 3 else c if k else E2
                cv.p[y][x] = col
            if end == 0:
                cv.p[0][x] = None
                cv.p[1][x] = cv.p[2][x] = cv.p[3][x] = O
        for x in (5, 12, 20, 27):
            cv.p[1][x], cv.p[1][x + 1], cv.p[2][x] = (b, b, E3) if not k else (FW, FW, FP)
        if k:
            for x in (9, 17, 25):
                cv.p[3][x], cv.p[4][x], cv.p[4][x + 1] = G2, G2, G3
        for q in range(4):
            add("branch%d%d" % (k, q), cut(cv, q * 8, 0))
    for f in (0, 1):                                            # brambles: bows that cross, hooked; in flower: wild roses
        cv = Canvas(16, 16)
        for r, cx, c0, c1 in ((6.5, 5, T1, T2), (6.5, 11, T1, T2)):
            for i in range(60):
                a = math.pi * (i / 59.0)
                x, y = cx - math.cos(a) * r, 15.5 - math.sin(a) * 9.5
                for d in (0, 1):
                    X, Y = int(x + d), int(y + d * 0.6)
                    if 0 <= X < 16 and 0 <= Y < 16:
                        cv.p[Y][X] = (c0 if d == 0 else c1) if not f else (G2 if d == 0 else G3)
        if not f:
            for x, y, dx in ((5, 5, 0), (11, 5, 0), (8, 8, 0), (1, 8, -1), (14, 8, 1), (3, 11, 1), (12, 11, -1), (8, 13, 0)):
                for i, c in enumerate((T2, T1, FW, FW)):
                    X, Y = x + (dx if i > 1 else 0), y - i
                    if 0 <= X < 16:
                        cv.p[Y][X] = c
                        if i < 2 and X < 15:
                            cv.p[Y][X + 1] = T2
            cv.outline(O)
        else:
            for x, y, c in ((5, 6, FW), (11, 5, FP), (2, 11, FP), (13, 11, FW), (8, 10, FP)):
                for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1), (-1, -1), (1, -1), (1, 1), (-1, 1)):
                    cv.set(x + dx, y + dy, c if dx == 0 or dy == 0 else G1)
                cv.set(x, y, FY)
        for q in range(4):
            add("thorn%d%d" % (f, q), cut(cv, q % 2 * 8, q // 2 * 8))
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


# ---- what holds by day, what holds by night ------------------------------------------------------------------------------------------------------------
def named(name, cv):
    return [("%s%d" % (name, y * (cv.w // 8) + x), cut(cv, x * 8, y * 8)) for y in range(cv.h // 8) for x in range(cv.w // 8)]


def shaped(day, door):
    """the shape of a leaf (32 x 8) or a door (16 x 16), full: 1; the sun's has points, the moon's is round"""
    w, h = (16, 16) if door else (32, 8)
    m = [[0] * w for _ in range(h)]
    for y in range(h):
        for x in range(w):
            if door:
                u, v = x + 0.5 - 8, y + 0.5 - 8
                r, a = math.hypot(u, v), math.atan2(v, u)
                if day:
                    t = (a / (math.pi / 4)) % 1.0
                    m[y][x] = r < 8.6 - 2.8 * min(1, 2.0 * min(t, 1 - t) * 1.05)
                else:
                    m[y][x] = r < 7.9
            elif day:                                           # its lower edge: a saw of rays, one each eight pixels
                m[y][x] = y <= 2 + 5.5 - 1.3 * abs((x % 8) - 3.5) and (0 < x < 31 or y in (1, 2))
            else:                                               # smooth, its ends round
                end = min(x, 31 - x)
                m[y][x] = (2, 1, 0, 0)[min(end, 3)] <= y <= (4, 5, 6, 6)[min(end, 3)]
    return m


def holds(day, door, ghost):
    P = EXTRA[0]
    m = shaped(day, door)
    h, w = len(m), len(m[0])
    A, B, C, D = P[2:6] if day else P[6:10]
    cv = Canvas(w, h)
    for y in range(h):
        for x in range(w):
            if not m[y][x]:
                continue
            open_ = lambda X, Y: (Y < 0 or Y >= h or (door and not 0 <= X < w)) or (0 <= X < w and not m[Y][X]) or (not door and not 0 <= X < w)
            edge = open_(x - 1, y) or open_(x + 1, y) or open_(x, y - 1) or open_(x, y + 1)
            if ghost:
                if door:                                        # dots at even steps round it
                    dot = int((math.atan2(y + 0.5 - 8, x + 0.5 - 8) / math.pi + 2 + 1 / 32.0) * 16) % 2 == 0
                else:
                    dot = x % 4 in (1, 2) if y == 0 or not day else x % 8 in (1, 3, 4, 6)
                if edge and (dot or (not door and x in (0, 31) and y == 2)):
                    cv.p[y][x] = P[10]
            else:
                cv.p[y][x] = P[0] if edge else A if y == 1 else B if y < 4 else C
    if ghost:
        for k in range(8 if door and day else 0):               # the notches between the sun's points
            a = (k + 0.5) * math.pi / 4
            cv.set(int(8 + math.cos(a) * 5.4), int(8 + math.sin(a) * 5.4), P[10])
        return cv
    if door:
        for y in range(16):
            for x in range(16):
                if cv.p[y][x] is None or cv.p[y][x] == P[0]:
                    continue
                u, v = x + 0.5 - 8, y + 0.5 - 8
                r = math.hypot(u, v)
                if day:
                    cv.p[y][x] = (A if u + v * 1.3 < -1.5 else B) if r < 3.6 else D if r < 4.6 else C if u + v > 2 else B
                else:                                           # a crescent
                    cv.p[y][x] = A if r < 6 and math.hypot(u - 2.6, v + 1.2) > 4.6 else C if r < 6 else B if u + v < 2 else D
    else:
        for x0 in (0, 8, 16, 24):
            if day:                                             # a ray's rib
                for y in (3, 4, 5):
                    cv.p[y][x0 + 3], cv.p[y][x0 + 4] = B, D
            else:                                               # a crescent in each part
                for y in (2, 3, 4, 5):
                    for x in range(8):
                        cv.p[y][x0 + x] = cv.p[y][x0 + x] if cv.p[y][x0 + x] in (None, P[0]) else B
                for dx, dy, c in ((3, 2, A), (4, 2, A), (2, 3, A), (3, 3, A), (2, 4, A), (3, 4, A), (3, 5, A), (4, 5, A), (4, 3, D), (5, 3, D), (4, 4, D), (5, 4, D), (5, 2, D), (5, 5, D)):
                    cv.p[dy][x0 + dx] = c
    return cv


def extras():
    out = []
    for day, k in ((1, "day"), (0, "moon")):
        for ghost in (0, 1):
            out += named("%sleaf%d_" % (k, ghost), holds(day, 0, ghost))
            out += named("%sdoor%d_" % (k, ghost), holds(day, 1, ghost))
    return out


# ---- the hills behind -------------------------------------------------------------------------------------------------------------------------------------
W, F, M = land.W, land.FAR[0][0], land.MID[0][0]
wave, put, blob = land.wave, land.put, land.blob


def cap(cv, x, y, rx, ry, c, lit, spots=None):
    """a toadstool's cap: half a ball"""
    for dy in range(-int(ry), 1):
        for dx in range(-int(rx), int(rx) + 1):
            if (dx / float(rx)) ** 2 + (dy / float(ry)) ** 2 <= 1:
                put(cv, x + dx, y + dy, lit if dx + dy * 1.2 < -ry * 0.75 else c)
    for dx, dy in spots or ():
        for d in (0, 1):
            put(cv, x + dx + d, y + dy, M[5]), put(cv, x + dx + d, y + dy + 1, M[5])


def fern(cv, x, y, n, h, c0, c1):
    """fronds that rise from one foot and bow outward, their leaflets shorter and shorter"""
    for i in sorted(range(n), key=lambda k: -abs(k - (n - 1) / 2.0)):
        lean = (i - (n - 1) / 2.0) / ((n - 1) / 2.0)
        tall = h * (1.0 - 0.35 * abs(lean))
        for j in range(int(tall)):
            u = j / tall
            X, Y = x + lean * (3 * u + 12 * u ** 2.2), y - tall * (u - 0.22 * abs(lean) * u ** 4)
            put(cv, X, Y, c1)
            if j % 2 and u > 0.15:
                for d in range(1, int(4.6 * (1 - u) + 1.2)):
                    put(cv, X - d, Y - d * 0.5, c0), put(cv, X + d, Y - d * 0.5, c1)


def forest():
    """far: giants one behind the other, light between them; mid: the floor: roots, ferns, toadstools, a fallen log"""
    rnd = random.Random(8)
    far, mid = Canvas(W, 160), Canvas(W, 144)
    for x in range(W):                                          # the farthest crowns, one wall of round tops
        t = 40 + wave(x, ((5, 2, 0), (3, 5, 1))) - 7 * abs(math.sin(math.pi * x / 32.0))
        for y in range(int(t), 160):
            far.p[y][x] = F[0]
    for i, (x, lean) in enumerate(((36, 34), (150, 30), (236, 34), (330, 30), (420, 34))):        # beams of light
        for k in range(96):
            for d in range(12 + k // 8):
                y = 14 + k
                if far.p[y][(x + d - k // 3) % W] is not None:
                    far.p[y][(x + d - k // 3) % W] = F[3]
    for x0, r, top in ((16, 5, 26), (88, 7, 16), (192, 6, 24), (280, 8, 12), (376, 6, 22), (464, 7, 16)):
        for y in range(top + 10, 100):                          # a trunk: wider at its foot
            w = r + max(0, y - 74) ** 1.5 / 14.0
            for dx in range(-int(w), int(w) + 1):
                put(far, x0 + dx, y, F[1] if dx < -w * 0.3 else F[2])
        for dx, dy, rx, ry in ((0, 0, 26, 13), (-20, 9, 17, 10), (21, 10, 18, 10), (4, -6, 16, 9)):
            blob(far, x0 + dx, top + 8 + dy, rx, ry, F[1], None)
        for dx, dy in ((-24, 4), (-8, -6), (10, 0), (22, 6), (-12, 10), (4, 12)):                  # tufts of leaves in the crown
            blob(far, x0 + dx, top + 8 + dy + 2, 7, 3, F[2]), blob(far, x0 + dx, top + 8 + dy, 7, 3, F[1])
            for d in range(-3, 2):
                put(far, x0 + dx + d, top + 6 + dy, F[0])
    for x in range(W):
        for y in range(int(86 + wave(x, ((4, 3, 1), (2, 7, 0)))), 160):
            far.p[y][x] = F[2]
    for x in range(W):
        t = 26 + wave(x, ((5, 2, 1), (3, 5, 0)))
        land.fill(mid, x, t, M[1], M[0])
        land.fill(mid, x, 60 + wave(x, ((5, 3, 2), (3, 7, 0))), M[2], M[1])
        land.fill(mid, x, 102 + wave(x, ((4, 4, 0), (2, 9, 0))), M[3], M[2])
    floor = lambda x: int(26 + wave(x, ((5, 2, 1), (3, 5, 0))))
    for x0, w, h in ((60, 34, 26), (236, 40, 30), (420, 36, 27)):       # roots of a giant, high as a gate
        for r, c in ((0, M[2]), (1, M[2]), (2, M[3]), (3, M[3]), (4, M[3])):
            for i in range(200):
                a = math.pi * i / 199.0
                put(mid, x0 - math.cos(a) * (w - r), floor(x0) + 12 - math.sin(a) * (h - r), c if a > 0.5 or r else M[1])
        for i in range(120):
            a = math.pi * 0.5 * i / 119.0
            for r in (0, 1, 2):
                put(mid, x0 + w * 0.3 + math.sin(a) * (w * 0.95 - r), floor(x0) + 12 - math.cos(a) * (h * 0.62 - r), M[2] if r == 0 else M[3])
    for x in (12, 108, 176, 300, 356, 480):
        fern(mid, x, floor(x) + 7, 5, 25, M[2], M[3])
    for x, h, r in ((136, 17, 11), (152, 10, 7), (276, 13, 8), (330, 19, 12), (460, 11, 8), (30, 11, 7), (500, 16, 9)):
        y = floor(x) + 8                                        # toadstools
        for k in range(h):
            for d in range(-2, 2):
                put(mid, x + d, y - k, M[0] if d < 0 else M[1])
        cap(mid, x, y - h, r, r * 0.9, M[2], M[1], ((-r // 2, -3), (0, -r // 2 - 1), (r // 2, -3)))
        for d in range(-r + 1, r):
            put(mid, x + d, y - h + 1, M[3])
    for x, y in ((90, 6), (118, 15), (200, 4), (212, 13), (262, 2), (306, 10), (388, 6), (372, 14), (444, 3), (490, 9), (48, 10), (166, 9)):     # motes; by night fireflies
        put(mid, x, y, M[5]), put(mid, x + 1, y, M[5]), put(mid, x, y + 1, M[5]), put(mid, x + 1, y + 1, M[5])
    for _ in range(26):
        x, y = rnd.randrange(W), rnd.randrange(48, 130)
        if mid.p[y][x] in (M[1], M[2], M[3]):
            c = M[M.index(mid.p[y][x]) + 1]
            for d in range(-3, 4):
                put(mid, x + d, y - (2 - abs(d) if abs(d) < 3 else 0), c)
    return far, mid


def hollow():
    """far: the inside of a trunk as wide as a hall, knot-holes with the sky in them; mid: roots, toadstools"""
    far, mid = Canvas(W, 160), Canvas(W, 144)
    holes = ((52, 50, 24, 30), (178, 34, 15, 18), (262, 56, 28, 32), (372, 40, 17, 22), (456, 58, 20, 24))
    for x in range(W):
        t = 8 + wave(x, ((5, 2, 0), (3, 3, 1)))
        for y in range(int(t), 160):
            v = (x + int(round(2.2 * math.sin(math.pi * y / 32)))) % 32       # the grain
            far.p[y][x] = F[0] if y < t + 3 else F[2] if v in (3, 4, 13, 22, 23, 24) else F[0] if v in (5, 14) else F[1]
    for cx, cy, rx, ry in holes:
        for dy in range(-ry - 9, ry + 10):
            for dx in range(-rx - 9, rx + 10):
                r = math.hypot(dx / float(rx), dy / float(ry))
                e = 1.0 / min(rx, ry)
                if r < 1:
                    if 0 <= cy + dy < 160:
                        far.p[cy + dy][(cx + dx) % W] = None
                elif r < 1 + 3 * e:
                    put(far, cx + dx, cy + dy, F[3] if dy > 0 or dx > rx * 0.6 else F[2])
                elif r < 1 + 6 * e:
                    put(far, cx + dx, cy + dy, F[1])
                elif r < 1 + 7.5 * e:
                    put(far, cx + dx, cy + dy, F[2])
    for i, (cx, cy, rx, ry) in enumerate(holes):                # light that falls in
        for k in range(56):
            y = cy + int(ry * 0.72) + k
            for d in range(int(rx * 1.1)):
                X = (cx - int(rx * 0.55) + d + k // 2) % W
                if y < 160 and far.p[y][X] == F[1] and k < 50:
                    far.p[y][X] = F[0]
    for x in range(W):
        t = 32 + wave(x, ((6, 3, 1), (3, 5, 0)))
        land.fill(mid, x, t, M[1], M[0])
        land.fill(mid, x, 72 + wave(x, ((5, 3, 2), (3, 7, 0))), M[3], M[2])
    floor = lambda x: int(32 + wave(x, ((6, 3, 1), (3, 5, 0))))
    for x0, h, d in ((24, 40, 1), (120, 30, -1), (226, 42, 1), (322, 34, -1), (420, 40, 1)):    # roots that curl up like snails
        for i in range(260):
            u = i / 259.0
            if u < 0.55:
                x, y, r = x0 + d * 10 * u, floor(x0) + 10 - (h - 12) * u / 0.55, 5.0 - 3.6 * u
            else:
                a = (u - 0.55) / 0.45 * 4.6
                q = 9.0 * (1 - (u - 0.55) / 0.45 * 0.72)
                x, y, r = x0 + d * (5.5 + 9 - math.cos(a) * q), floor(x0) + 10 - (h - 12) - math.sin(a) * q, 3.0 - 1.8 * (u - 0.55) / 0.45
            blob(mid, x, y, max(1.0, r), max(1.0, r), M[3], None)
            put(mid, x - r * 0.5, y - r * 0.5, M[1])
    for x, h, r in ((62, 15, 9), (76, 9, 6), (168, 18, 11), (184, 10, 7), (276, 12, 8), (366, 17, 10), (382, 9, 6), (470, 14, 9), (486, 20, 8)):
        y = floor(x) + 8
        for k in range(h):
            for dx in range(-2, 2):
                put(mid, x + dx, y - k, M[0] if dx < 0 else M[2])
        cap(mid, x, y - h, r, r, M[2], M[1], ((-r // 2, -3), (0, -r // 2 - 1), (r // 2, -3)))
        for dx in range(-r + 1, r):
            put(mid, x + dx, y - h + 1, M[4])
    for x, y in ((98, 8), (146, 14), (206, 3), (300, 10), (346, 4), (402, 13), (444, 6), (10, 12), (508, 5)):
        put(mid, x, y, M[5]), put(mid, x + 1, y, M[5]), put(mid, x, y + 1, M[5]), put(mid, x + 1, y + 1, M[5])
    return far, mid


def hills(kind):
    return forest() if kind == "forest" else hollow()


# ---- sprites ----------------------------------------------------------------------------------------------------------------------------------------------------
K = (24, 16, 44)                                                # outline and ink
N1, N2, N3 = (228, 184, 132), (164, 112, 82), (102, 64, 64)      # a dry pod
D1, D2, D3 = (146, 180, 212), (86, 120, 166), (48, 68, 112)      # the moonseed's shell, blue as slate
Y1, Y2 = (255, 228, 124), (242, 162, 48)                        # by day
B1, B2 = (222, 230, 255), (142, 158, 234)                       # by night
RD, WH, GR, PK = (242, 84, 92), (255, 255, 255), (96, 186, 92), (255, 160, 186)
PAL = [K, N1, N2, N3, D1, D2, D3, Y1, Y2, B1, B2, RD, WH, GR, PK]
NUT, SLATE = [N1, N2, N2, N3], [D1, D2, D2, D3]


def dots(cv, pts, c):
    for x, y in pts:
        cv.set(int(x), int(y), c)


def big_eye(cv, x, y, rx, ry, iris, look=(-1, 0), lid=0.0, shell=SLATE):
    """one large eye with a coloured iris; lid: how far its lid is down, 0 .. 1"""
    hs.ellipse(cv, x, y, rx + 1.2, ry + 1.2, NUT, flat=K)
    hs.ellipse(cv, x, y, rx, ry, NUT, flat=WH)
    px, py = x + look[0] * rx * 0.34, y + look[1] * ry * 0.34
    hs.ellipse(cv, px, py, rx * 0.62, ry * 0.66, NUT, flat=iris[1])
    hs.ellipse(cv, px - 0.4, py - 0.6, rx * 0.46, ry * 0.48, NUT, flat=iris[0])
    hs.ellipse(cv, px, py, rx * 0.30, ry * 0.42, NUT, flat=K)
    dots(cv, ((px - rx * 0.32, py - ry * 0.4), (px - rx * 0.32 + 1, py - ry * 0.4), (px - rx * 0.32, py - ry * 0.4 + 1)), WH)
    if lid:
        low = y - ry + 2 * ry * lid
        for Y in range(int(y - ry - 1), int(low) + 1):
            for X in range(int(x - rx - 1), int(x + rx + 2)):
                if ((X + 0.5 - x) / (rx + 0.4)) ** 2 + ((Y + 0.5 - y) / (ry + 0.4)) ** 2 <= 1:
                    cv.set(X, Y, K if Y == int(low) else shell[0] if Y < y - ry + 3 else shell[1])


def bell(f):
    """a bellflower that hangs from its stalk (the top row); 0 1 gold by day, 2 3 silver by night; 1 and 3 swung"""
    cv = Canvas(24, 24)
    a, b = ((Y1, Y2), (B1, B2))[f // 2]
    s = f % 2
    lean = (0.0, 3.4)[s]
    for i in range(12):                                         # the stalk, two small leaves
        u = i / 11.0
        x, y = 12 + math.sin(u * 2.2) * 1.5 + lean * 0.25 * u, u * 6
        cv.set(int(x), int(y), GR), cv.set(int(x) - 1, int(y), GR)
    hs.capsule(cv, 11, 2, 6, 4, 1.3, NUT, flat=GR), hs.capsule(cv, 12, 2.5, 17, 5, 1.3, NUT, flat=GR)
    rows = ((6, 2.0), (7, 3.2), (8, 4.0), (9, 4.6), (10, 5.0), (11, 5.2), (12, 5.4), (13, 5.6), (14, 6.0), (15, 6.6), (16, 7.4), (17, 8.4), (18, 9.2))
    for y, w in rows:
        c = 12 + lean * (y - 6) / 13.0
        for x in range(24):
            d = (x + 0.5 - c) / w
            if abs(d) <= 1:
                cv.p[y][x] = WH if -0.62 < d < -0.36 and y < 16 else a if d < 0.22 else b
    c = 12 + lean
    for k in range(-2, 3):                                      # five tips turned out
        hs.ellipse(cv, c + k * 4.0, 18.6 + (0.6 if k % 2 else 0), 2.3, 1.8, NUT, flat=a if k < 1 else b)
    hs.ellipse(cv, c, 18.4, 5.6, 1.1, NUT, flat=N3 if f < 2 else D3)
    hs.ellipse(cv, c + (2.0 if s else 0), 20.6, 1.9, 1.9, NUT, flat=(Y2 if f < 2 else WH))       # its clapper
    for y in (9, 11, 13):                                       # the ribs
        cv.set(int(12 + lean * (y - 6) / 13.0) + 1, y, b)
    cv.outline(K)
    return cv


def eyes(cv, x, y, gap=5):
    """two large cross eyes that look left"""
    for i in (0, 1):
        ex = x + i * gap
        cv.rect(ex, y, ex + 2, y + 3, WH)
        cv.set(ex, y + 1, K), cv.set(ex, y + 2, K), cv.set(ex + 1, y + 2, K), cv.set(ex + 1, y + 1, K)
    dots(cv, ((x + 1, y - 1), (x + 2, y), (x + gap, y), (x + gap + 1, y - 1), (x, y - 1), (x + gap + 2, y - 1)), RD)


def moth(f):
    """0 1 by day: a shut pod on a thread, asleep (1: it stirs); 2 3 by night: a woolly moth, wings up, wings down"""
    cv = Canvas(24, 24)
    if f < 2:
        lean = (0, 1.4)[f]
        for y in range(6):
            cv.set(12, y, N3)
        for d in (-1, 1):                                       # two wings folded round it like a coat
            hs.capsule(cv, 12 + d * 1.6 + lean * 0.4, 9, 12 + d * 2.2 + lean, 17, 4.4, NUT, flat=None if d < 0 else N2)
        hs.capsule(cv, 12 + lean, 18, 12 + lean * 1.4, 21.4, 1.4, NUT, flat=N3)
        for y in range(6, 21):
            cv.set(int(12 + lean * y / 16.0), y, N3)
        for d in (-3, 3):                                       # shut eyes
            x = int(11.5 + lean + d)
            dots(cv, ((x - 1, 13), (x, 14), (x + 1, 13)), K)
        dots(cv, ((9, 8), (8, 9), (8, 10)), WH)
        for x, y in ((8, 18), (15, 17), (16, 10)):
            cv.set(x, y, N3)
        cv.outline(K)
        return cv
    up = f == 2
    for d in (-1, 1):                                           # broad wings, a moon on each
        low, high = (((12, 16), (18, 19), (19, 18.5)), ((14, 13), (17, 9), (19.4, 5.4))) if up else (((12, 18), (16, 21), (17.6, 20.6)), ((14, 12), (18.4, 13), (18.8, 17)))
        for pts, r0, r1, c in ((low, 2.4, 2.4, N3), (high, 2.2, 3.4 if up else 3.6, N2)):       # wide at the tip, narrow at the shoulder
            for i in range(16):
                u = i / 15.0
                x, y = [(1 - u) ** 2 * pts[0][q] + 2 * u * (1 - u) * pts[1][q] + u * u * pts[2][q] for q in (0, 1)]
                hs.ellipse(cv, 12 + d * (x - 12), y, r0 + (r1 - r0) * u, r0 + (r1 - r0) * u, NUT, flat=c)
        x, y = 12 + d * (high[2][0] - 12), high[2][1]
        hs.ellipse(cv, x, y, 2.1, 2.1, NUT, flat=Y1), hs.ellipse(cv, x + 0.8, y - 0.4, 1.4, 1.4, NUT, flat=N2)       # a crescent
        dots(cv, ((x + d * 2.2 - 0.5, y - 2.4), (x + d * 1.2 - 0.5, y - 2.9), (x - 0.5, y - 3.0)), N1)
    hs.ellipse(cv, 12, 16.5, 3.8, 5.6, [WH, B1, B1, B2])         # the woolly body
    for y in (17, 20):
        for x in range(9, 16):
            if cv.p[y][x] is not None and (x + y) % 3:
                cv.p[y][x] = B2
    hs.ellipse(cv, 11.5, 11, 5.4, 4.6, [WH, WH, B1, B2])
    for d in (-1, 1):                                           # feathered feelers
        for i in range(5):
            cv.set(int(11.5 + d * (1.6 + i * 0.5)), 6 - i, N3)
        dots(cv, ((11.5 + d * 4.2, 1), (11.5 + d * 4.6, 2), (11.5 + d * 3.6, 4)), N3)
    eyes(cv, 7, 10)
    dots(cv, ((6, 8), (7, 8), (8, 9), (9, 10), (17, 8), (16, 8), (15, 9), (14, 10)), K)         # cross: it means harm
    cv.outline(K)
    return cv


def zzz(f):
    cv = Canvas(8, 8)
    for y, row in enumerate(((), (), (".www", "...w", "..w.", ".w..", ".www"))[2] if f == 0 else ("wwwww", "...ww", "..ww.", ".ww..", "ww...", "wwwww")):
        for x, c in enumerate(row):
            if c == "w":
                cv.set(x + 1, y + (2 if f == 0 else 1), WH)
    cv.outline(K)
    return cv


def boss3(f):
    """old Moonseed: 0 shut, 1 it shivers (the lid lifts: about to act), 2 3 open: wings beat, 4 dizzy on the ground, soft inside, 5 hit"""
    cv = Canvas(48, 48)
    if f < 2:
        x0 = 24
        hs.capsule(cv, x0, 0, x0, 8, 1.6, NUT, flat=GR)
        for d in (-1, 1):
            hs.capsule(cv, x0, 6, x0 + d * 8, 9, 2.0, NUT, flat=GR)
        w = 14.5 if f == 0 else 16.0
        for y in range(7, 47):                                  # a pointed pod, ribbed
            u = (y - 7) / 39.0
            r = w * math.sin(math.pi * min(1.0, 0.10 + 0.90 * u ** 0.92)) ** 0.62 if u < 0.985 else 1
            for x in range(48):
                v = (x + 0.5 - x0) / max(1.0, r)
                if abs(v) <= 1:
                    c = D1 if v < -0.45 and 0.08 < u < 0.7 else D3 if v > 0.42 or u > 0.86 else D2
                    if abs(abs(v) - 0.72) < 0.07:
                        c = D3 if v > 0 else D2
                    cv.p[y][x] = c
        for d in (-1, 1):                                       # pale spots, like a night sky
            dots(cv, ((x0 + d * 9, 15), (x0 + d * 6, 38), (x0 + d * 11, 33), (x0 + d * 4, 12)), B2)
        if f == 0:                                              # a shut lid, a crease of sleep
            for k in range(-8, 9):
                y = 26 + int(round(3.4 * (1 - (k / 8.5) ** 2)))
                cv.set(x0 + k, y, K), cv.set(x0 + k, y + 1, K)
                if k in (-7, -3, 1, 5):
                    cv.set(x0 + k, y + 2, K)
            for k in range(-9, 10):
                cv.set(x0 + k, 21 - int(3.0 * (1 - (k / 9.5) ** 2)), D3)
        else:
            big_eye(cv, x0, 26, 9.2, 8.0, (Y1, Y2), (-0.4, 0.5), 0.52)
            for x, y in ((14, 44), (24, 47), (33, 44)):         # seeds rattle loose
                hs.ellipse(cv, x, y - 1, 1.6, 1.9, NUT, flat=N1)
        cv.outline(K)
        if f == 1:                                              # it shakes
            for d in (-1, 1):
                for y in (18, 24, 30):
                    dots(cv, ((x0 + d * 20, y), (x0 + d * 21, y + 1), (x0 + d * 20, y + 2)), Y1)
        return cv
    if f < 4:
        up = f == 2
        for d in (-1, 1):                                       # its shell is two wings now, ribs in them
            tip = (24 + d * 22, 5) if up else (24 + d * 21.5, 40)
            mid = (24 + d * 17, 12) if up else (24 + d * 19, 26)
            for i in range(30):
                u = i / 29.0
                x = (1 - u) ** 2 * (24 + d * 8) + 2 * u * (1 - u) * mid[0] + u * u * tip[0]
                y = (1 - u) ** 2 * 21 + 2 * u * (1 - u) * mid[1] + u * u * tip[1]
                r = 7.6 * (1 - u) ** 0.55 + 0.8
                hs.ellipse(cv, x, y, r, r, SLATE if d < 0 else [D2, D2, D3, D3])
            for i in range(14):
                u = 0.15 + i / 18.0
                x = (1 - u) ** 2 * (24 + d * 8) + 2 * u * (1 - u) * mid[0] + u * u * tip[0]
                y = (1 - u) ** 2 * 21 + 2 * u * (1 - u) * mid[1] + u * u * tip[1]
                cv.set(int(x), int(y), B2 if i % 4 else B1)
        for k in range(-2, 3):                                  # a ragged tail of down
            hs.capsule(cv, 24 + k * 3, 33, 24 + k * 4, 43 - abs(k) * 2 + (2 if up else 0), 1.7, [B1, B1, B2, B2])
        hs.ellipse(cv, 24, 24, 13, 13, SLATE)
        for k in (-1, 1):                                       # a crest
            hs.capsule(cv, 24 + k * 4, 12, 24 + k * 8, 5 + (2 if not up else 0), 1.6, NUT, flat=GR)
        big_eye(cv, 23, 22, 9.0, 8.4, (RD, RD), (-0.7, 0.35))
        hs.capsule(cv, 12, 13, 22, 16.5, 1.7, NUT, flat=D3), hs.capsule(cv, 34, 12, 24, 16.5, 1.7, NUT, flat=D3)
        for i in range(17):                                     # a mouth of seeds
            x, y = 15 + i, 33 + (1 if 3 < i < 13 else 0)
            dots(cv, ((x, y - 1), (x, y + 2)), K), dots(cv, ((x, y), (x, y + 1)), K if i % 4 == 0 else N1)
        cv.outline(K)
        return cv
    hit = f == 5
    for d in (-1, 1):                                           # the halves of the shell lie open on the ground
        for i in range(24):
            u = i / 23.0
            hs.ellipse(cv, 24 + d * (9 + 11 * u), 38 + 3.5 * u, 5.4 * (1 - u) + 1.4, (7.4 - (2 if hit else 0)) * (1 - u) ** 0.6 + 1.6, SLATE if d < 0 else [D2, D2, D3, D3])
        dots(cv, ((24 + d * 15, 40), (24 + d * 18, 42), (24 + d * 12, 43)), B2)
    top = 17 if not hit else 25                                 # the soft inside, a tuft of down on it: here!
    for k in range(-4, 5):
        hs.capsule(cv, 24 + k * 2, top + 6, 24 + k * 3.6, top - 5 + abs(k) * 1.3 + (3 if hit else 0), 1.6, NUT, flat=(WH, PK)[k & 1])
    ry = (47 - top) / 2.0
    hs.ellipse(cv, 24, top + ry, 14 if not hit else 16, ry, [WH, PK, PK, PK])
    for x in range(12, 37):                                     # a deeper fold below
        for y in range(40, 47):
            if cv.p[y][x] == PK and (x - 24) ** 2 / 190.0 + (y - 36.0) ** 2 / 64.0 > 1:
                cv.p[y][x] = RD
    cy = top + ry + (1 if not hit else 2)
    hs.ellipse(cv, 24, cy, 8.4, 7.4 if not hit else 5.4, NUT, flat=K), hs.ellipse(cv, 24, cy, 7.4, 6.4 if not hit else 4.4, NUT, flat=WH)
    if hit:                                                     # screwed up: a cross
        for k in range(-3, 4):
            for t in (0, 1):
                dots(cv, ((24 + k + t, cy + k), (24 + k + t, cy - k)), K)
    else:                                                       # the eye turns: a snail's line
        for i in range(90):
            a = i / 89.0 * 4.4 * math.pi
            r = 0.6 + a / (4.4 * math.pi) * 4.8
            cv.set(int(24 + math.cos(a) * r), int(cy + math.sin(a) * r * 0.9), K)
    if hit:
        hs.ellipse(cv, 24, 45, 2.6, 1.4, NUT, flat=K)
    cv.outline(K)
    return cv


def petal(cv, x, y, a, h, w, inner, tip, rim):
    """a broad round petal from x, y in the direction a: h long, w half its width"""
    ca, sa = math.cos(a), math.sin(a)
    for py in range(cv.h):
        for px in range(cv.w):
            u = ((px + 0.5 - x) * ca + (py + 0.5 - y) * sa) / h
            v = (px + 0.5 - x) * -sa + (py + 0.5 - y) * ca
            if 0 <= u <= 1:
                wide = w * min(1.0, 0.25 + 1.5 * u) * (math.sqrt(max(0.0, 1 - ((u - 0.6) / 0.4) ** 2)) if u > 0.6 else 1)
                if abs(v) <= wide:
                    cv.p[py][px] = rim if abs(v) > wide - 1.0 or u > 0.95 else tip if v > wide * 0.3 or u > 0.82 else inner


def boss3_flower(_f=0):
    """what it was once: a moonflower, wide open, its one eye happy"""
    cv = Canvas(48, 48)
    for d in (-1, 1):                                           # its leaves
        hs.ellipse(cv, 24 + d * 12, 44, 10, 3.2, [GR, GR, GR, D2])
        dots(cv, ((24 + d * 10, 44), (24 + d * 13, 44), (24 + d * 16, 44)), D2)
    hs.capsule(cv, 24, 36, 24, 46, 2.0, NUT, flat=GR)
    for k in range(5):
        petal(cv, 24, 21, -math.pi / 2 + (k + 0.5) * 2 * math.pi / 5, 21, 7.4, B1, B2, D2)
    for k in range(5):
        petal(cv, 24, 21, -math.pi / 2 + k * 2 * math.pi / 5, 21, 7.6, WH, B1, B2)
    for k in range(10):                                         # a star of gold in its throat
        a = -math.pi / 2 + k * math.pi / 5
        hs.capsule(cv, 24, 21, 24 + math.cos(a) * (13 if k % 2 == 0 else 10.5), 21 + math.sin(a) * (13 if k % 2 == 0 else 10.5), 1.0, NUT, flat=Y1)
    hs.ellipse(cv, 24, 21, 9.4, 9.0, [WH, Y1, Y1, Y2])
    for k in range(-5, 6):                                      # its eye, shut for joy; lashes
        y = 20 - int(round(3.0 * (1 - (k / 5.5) ** 2)))
        cv.set(24 + k, y, K), cv.set(24 + k, y + 1, K)
    dots(cv, ((18, 18), (17, 17), (30, 18), (31, 17)), K)
    for k in range(-3, 4):
        cv.set(24 + k, 26 - (abs(k) > 1) - (abs(k) > 2), K)
    dots(cv, ((23, 27), (24, 27), (25, 27)), RD)
    dots(cv, ((17, 23), (18, 23), (17, 24), (18, 24), (30, 23), (31, 23), (30, 24), (31, 24)), PK)
    cv.outline(K)
    return cv


DRAW = {"bell": bell, "moth": moth, "zzz": zzz, "boss3": boss3, "boss3_flower": boss3_flower}
