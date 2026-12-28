"""Tapir Trail art: what grows, what lies about, effects, the HUD's pictures, the touch buttons.
MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE."""
import math

import house_style as hs

Canvas = hs.Canvas
G_OUT = (36, 46, 44)
GRN = [(176, 232, 104), (98, 190, 76), (46, 136, 70), (28, 92, 62)]
PNK = [(255, 178, 200), (240, 100, 150), (176, 52, 116)]
YEL = [(255, 236, 130), (250, 184, 56)]
WHITE = (255, 255, 255)
BRN = [(206, 152, 102), (142, 92, 62), G_OUT]
BLU = [(150, 226, 255), (62, 156, 240)]
PALS = {
    "grow": [G_OUT] + GRN + PNK + YEL + [WHITE] + BRN[:2] + BLU,
    # the touch buttons (blended with the picture where they lie over it)
    "btn": [(24, 34, 70), (72, 100, 150), (120, 152, 200), (255, 246, 220), (250, 210, 90), (150, 226, 255)],
}


def four(r):
    return (r + [r[-1]] * 4)[:4]


def oval(cv, x, y, rx, ry, ramp, flat=None):
    hs.ellipse(cv, x, y, rx, ry, four(ramp), flat)


def rod(cv, ax, ay, bx, by, r, ramp, flat=None):
    hs.capsule(cv, ax, ay, bx, by, r, four(ramp), flat)


def new(w, h):
    return Canvas(w, h)


def line(cv, pts, c):
    for x, y in pts:
        cv.set(int(x), int(y), c)


# ---- plants ---------------------------------------------------------------------------------------------------------------------
def stem(f):
    cv = new(8, 16)
    for y in range(16):
        k = int(round(math.sin((y + f * 8) * math.pi / 8) * 0.8))
        cv.set(1 + k, y, G_OUT), cv.set(2 + k, y, GRN[0]), cv.set(3 + k, y, GRN[1]), cv.set(4 + k, y, GRN[2]), cv.set(5 + k, y, GRN[3]), cv.set(6 + k, y, G_OUT)
    return cv


def leaf(w, bend=0):
    """a leaf to stand on: flat on top"""
    cv = new(w, 8)
    for x in range(1, w - 1):
        u = abs(x - (w - 1) / 2.0) / (w / 2.0)
        d = int(round(4.6 * (1 - u ** 2.2)))
        cv.set(x, 1, GRN[0])
        for y in range(2, 2 + d):
            cv.set(x, y, GRN[1] if y < 3 else GRN[2] if y < 5 else GRN[3])
        if u > 0.12 and x % 6 == 3 and d > 2:
            cv.set(x, 3, GRN[3])
    cv.outline(G_OUT)
    return cv


def sprout(f):
    """a stalk's tip as it shoots up; a bud"""
    cv = new(16, 16)
    rod(cv, 8, 15, 8, 9, 1.6, GRN)
    oval(cv, 5, 7 + f, 3.4, 2.0, GRN), oval(cv, 11, 7 + f, 3.4, 2.0, GRN, flat=GRN[2])
    oval(cv, 8, 4 + f, 2.2, 3.0, GRN, flat=GRN[0])
    cv.outline(G_OUT)
    return cv


def bloom(f):
    """the bounce blossom: a broad round flower; 1 pressed down"""
    cv = new(32, 24)
    t = 6 if f == 0 else 11
    rod(cv, 16, 23, 16, t + 5, 2.0, GRN)
    oval(cv, 9, 20, 5, 2.0, GRN), oval(cv, 23, 20, 5, 2.0, GRN, flat=GRN[2])
    for k in range(-3, 4):
        oval(cv, 16 + k * 4, t + 3 + abs(k) * (0.4 if f else 0.0), 3.4, 3.8 - (1.2 if f else 0), PNK, flat=PNK[abs(k) & 1])
    oval(cv, 16, t + 1, 12.5, 2.6, PNK, flat=PNK[0])
    oval(cv, 16, t + 0.6, 7.0, 1.6, YEL, flat=YEL[0])
    cv.outline(G_OUT)
    return cv


def pod(kind):
    """a bush with a ripe seed: 0 stalk seed, 1 bloom seed, 2 none now"""
    cv = new(24, 24)
    rod(cv, 12, 23, 12, 10, 1.4, GRN)
    for d in (-1, 1):
        rod(cv, 12, 20, 12 + d * 7, 16, 1.6, GRN, flat=GRN[1 if d < 0 else 2])
        rod(cv, 12, 15, 12 + d * 6, 11, 1.4, GRN, flat=GRN[1 if d < 0 else 2])
    if kind == 0:
        oval(cv, 12, 6.5, 4.0, 5.2, GRN), cv.set(10, 4, WHITE), cv.set(10, 5, WHITE)
        cv.set(12, 1, GRN[0]), cv.set(13, 1, GRN[0])
    elif kind == 1:
        oval(cv, 12, 7, 4.6, 4.6, [PNK[0], PNK[1], PNK[1], PNK[2]]), cv.set(10, 5, WHITE), cv.set(11, 4, WHITE)
    else:
        rod(cv, 9, 9, 12, 7.5, 1.0, BRN, flat=BRN[1]), rod(cv, 15, 9, 12, 7.5, 1.0, BRN, flat=BRN[1])
    cv.outline(G_OUT)
    return cv


def seed(kind):
    cv = new(16, 16)
    if kind == 0:
        oval(cv, 8, 8.5, 3.6, 4.8, GRN), cv.set(6, 6, WHITE), cv.set(6, 7, WHITE), cv.set(8, 2, GRN[0]), cv.set(9, 1, GRN[0])
    else:
        oval(cv, 8, 8.5, 4.2, 4.2, [PNK[0], PNK[1], PNK[1], PNK[2]]), cv.set(6, 6, WHITE), cv.set(7, 5, WHITE)
    cv.outline(G_OUT)
    return cv


def mound(f):
    """soft earth, a hollow in it for a seed"""
    cv = new(32, 16)
    oval(cv, 16, 16.5, 12, 6.5, BRN, flat=BRN[1])
    for x in range(6, 26):
        for y in range(8, 16):
            if cv.p[y][x] and (x + y * 3) % 7 == 0:
                cv.p[y][x] = BRN[2]
            elif cv.p[y][x] and y < 12 and x < 15:
                cv.p[y][x] = BRN[0]
    oval(cv, 16, 11, 3.6, 1.4, BRN, flat=G_OUT)
    if f:
        for dx, dy in ((-9, 7), (0, 5), (9, 7)):
            cv.set(16 + dx, dy, YEL[0]), cv.set(16 + dx, dy + 1, YEL[1])
    cv.outline(BRN[2])
    return cv


def sapling(f):
    """the checkpoint: bare; in blossom"""
    cv = new(32, 40)
    rod(cv, 16, 39, 16, 20, 1.8, BRN, flat=BRN[1])
    for x, y in ((8, 12), (24, 11), (13, 6), (20, 6)):
        rod(cv, 16, 22, x, y, 1.0, BRN, flat=BRN[1])
    if f:
        for x, y, r in ((16, 14, 8), (9, 13, 6), (23, 13, 6), (13, 7, 5.5), (20, 7, 5.5)):
            oval(cv, x, y, r, r * 0.86, GRN)
        for x, y in ((8, 11), (14, 6), (21, 8), (25, 14), (16, 14), (11, 17), (20, 18)):
            for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1)):
                cv.set(x + dx, y + dy, PNK[0])
            cv.set(x, y, YEL[1])
    cv.outline(G_OUT if f else BRN[2])
    return cv


def tree(f):
    """the old tree at a level's end"""
    cv = new(64, 64)
    rod(cv, 32, 60, 31, 34, 5.0, BRN)
    for dx in (-8, 7):
        rod(cv, 32, 58, 32 + dx, 63, 2.6, BRN, flat=BRN[1])
    for x, y, r in ((12, 20, 2.4), (52, 18, 2.4), (24, 10, 2.0), (41, 9, 2.0), (6, 28, 1.4), (58, 27, 1.4)):
        rod(cv, 31, 38, x, y, r, BRN, flat=BRN[1])
    if f:
        for x, y, r in ((32, 24, 15), (15, 25, 11), (49, 24, 11), (24, 12, 11), (41, 12, 11)):
            oval(cv, x, y, r, r * 0.88, GRN)
        for i in range(17):
            x, y = 8 + (i * 29) % 50, 6 + (i * i * 7 + i * 3) % 28
            if cv.p[y][x] in GRN:
                for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1)):
                    cv.set(x + dx, y + dy, PNK[0] if i % 3 else WHITE)
                cv.set(x, y, YEL[1])
    # its sleeping face, then awake
    y = 46
    if f:
        cv.set(28, y - 1, G_OUT), cv.set(28, y, G_OUT), cv.set(34, y - 1, G_OUT), cv.set(34, y, G_OUT)
        for k in range(-2, 3):
            cv.set(31 + k, y + 4 - abs(k) // 2, G_OUT)
    else:
        for k in range(3):
            cv.set(27 + k, y, G_OUT), cv.set(33 + k, y, G_OUT)
    cv.outline(G_OUT if f else BRN[2])
    return cv


def dandelion():
    cv = new(24, 24)
    rod(cv, 12, 23, 12, 12, 1.2, GRN)
    rod(cv, 12, 21, 6, 18, 1.4, GRN, flat=GRN[1]), rod(cv, 12, 21, 18, 18, 1.4, GRN, flat=GRN[2])
    clock(cv, 12, 8, 7)
    cv.outline(G_OUT)
    return cv


def clock(cv, x, y, r):
    """a dandelion's white head"""
    oval(cv, x, y, r, r, [WHITE, WHITE, BLU[0], BLU[0]])
    for k in range(10):
        a = k * math.pi / 5
        cv.set(int(x + math.cos(a) * r * 0.6), int(y + math.sin(a) * r * 0.6), BLU[0] if k & 1 else BRN[0])
    cv.set(int(x), int(y), BRN[1])


def parasol():
    """the dandelion the tapir hangs from as it glides"""
    cv = new(24, 24)
    rod(cv, 12, 23, 12, 10, 0.8, GRN, flat=GRN[1])
    oval(cv, 12, 8, 10, 6.5, [WHITE, WHITE, BLU[0], BLU[0]])
    for k in range(-4, 5):
        cv.set(12 + k * 2, 11 + (k & 1), BLU[1]), cv.set(12 + k * 2, 3 + abs(k), BRN[0])
    cv.outline(G_OUT)
    return cv


def waterlily():
    """a bellflower full of water: the water power"""
    cv = new(24, 24)
    rod(cv, 12, 23, 12, 14, 1.2, GRN)
    rod(cv, 12, 21, 6, 18, 1.4, GRN, flat=GRN[1]), rod(cv, 12, 21, 18, 18, 1.4, GRN, flat=GRN[2])
    oval(cv, 12, 11, 7.0, 6.0, [BLU[0], BLU[1], BLU[1], BLU[1]])
    oval(cv, 12, 6.5, 7.4, 2.4, BLU, flat=WHITE), oval(cv, 12, 6.5, 5.4, 1.2, BLU, flat=BLU[0])
    cv.set(8, 11, WHITE), cv.set(8, 12, WHITE), cv.set(12, 2, BLU[0]), cv.set(12, 3, BLU[1])
    cv.outline(G_OUT)
    return cv


# ---- what lies about ----------------------------------------------------------------------------------------------------------------
def drop(f):
    cv = new(16, 16)
    w = (3.4, 2.6, 1.2, 2.6)[f]
    oval(cv, 8, 9.5, w, 3.6, [BLU[0], BLU[1], BLU[1], BLU[1]])
    rod(cv, 8, 7, 8, 4, 0.9, BLU, flat=BLU[1]), cv.set(8, 3, BLU[0])
    if f != 2:
        cv.set(7, 8, WHITE), cv.set(7, 9, WHITE)
    cv.outline(G_OUT)
    return cv


def gourd():
    cv = new(16, 16)
    oval(cv, 8, 11, 5.4, 4.2, [YEL[0], YEL[1], YEL[1], BRN[0]]), oval(cv, 8, 5.6, 3.0, 2.8, [YEL[0], YEL[1], YEL[1], BRN[0]])
    rod(cv, 8, 3, 10, 1.5, 0.8, GRN, flat=GRN[1])
    cv.set(5, 10, WHITE), cv.set(5, 11, WHITE), cv.set(7, 5, WHITE)
    cv.outline(BRN[2])
    return cv


def dryleaf(f):
    """a dry leaf that breaks off: a step for a moment"""
    cv = new(16, 8)
    for x in range(16):
        d = 3 if 2 < x < 13 else 2
        cv.set(x, 1, BRN[0])
        for y in range(2, 2 + d):
            cv.set(x, y, BRN[1] if y < 4 else BRN[2])
        if x % 5 == 2 + f:
            cv.set(x, 2, BRN[2]), cv.set(x, 1, BRN[1])
        cv.set(x, 0, BRN[2])
        cv.set(x, 2 + d, BRN[2])
    return cv


def puff():
    """a drifting dandelion head: soft, flat on top"""
    cv = new(64, 24)
    for x, y, r in ((8, 11, 6), (20, 11, 9), (32, 12, 10), (44, 11, 9), (55, 11, 6), (14, 9, 6), (26, 9, 6), (38, 9, 6), (50, 9, 6)):
        oval(cv, x, y, r, r * 0.8, [WHITE, WHITE, BLU[0], BLU[0]])
    for y in range(0, 4):
        for x in range(64):
            cv.p[y][x] = None
    for x in range(2, 62):
        if cv.p[4][x] is None and cv.p[7][x] is not None:
            for y in range(4, 7):
                cv.p[y][x] = WHITE
    for k in range(10):
        cv.set(5 + k * 6, 12 + (k & 1) * 2, BRN[0]), cv.set(5 + k * 6, 13 + (k & 1) * 2, BLU[1])
    rod(cv, 32, 19, 32, 22, 0.9, GRN, flat=GRN[1])
    cv.outline(G_OUT)
    return cv


# ---- bits that fly ---------------------------------------------------------------------------------------------------------------------
def bits():
    out = []
    for k, (a, b) in enumerate(((PNK[0], PNK[1]), (PNK[0], PNK[1]), (GRN[0], GRN[2]), (YEL[0], YEL[1]))):       # 0 1 petal, 2 leaf, 3 gold
        cv = new(8, 8)
        if k == 1:
            line(cv, ((2, 3), (3, 3), (4, 4), (5, 4)), a), line(cv, ((3, 4), (4, 5)), b)
        else:
            line(cv, ((3, 2), (4, 2), (2, 3), (3, 3), (4, 3), (3, 4)), a), line(cv, ((5, 3), (4, 4), (5, 4), (4, 5)), b)
        out.append(cv)
    for r in (3, 2, 1):                                         # 4 5 6 dust
        cv = new(8, 8)
        oval(cv, 4, 4, r, r * 0.9, [WHITE, BRN[0], BRN[0], BRN[0]])
        out.append(cv)
    cv = new(8, 8)                                              # 7 water
    line(cv, ((3, 2), (3, 3), (4, 3), (2, 4), (3, 4), (4, 4), (5, 4), (3, 5), (4, 5)), BLU[1]), line(cv, ((3, 3), (3, 4)), WHITE)
    out.append(cv)
    for f in range(2):                                          # 8 9 a sparkle
        cv = new(8, 8)
        n = 3 - f * 2
        for k in range(-n, n + 1):
            cv.set(3 + k, 3, WHITE if abs(k) < 2 else YEL[0]), cv.set(3, 3 + k, WHITE if abs(k) < 2 else YEL[0])
        out.append(cv)
    cv = new(8, 8)                                              # 10 a bit of straw
    line(cv, ((1, 5), (2, 4), (3, 4), (4, 3), (5, 3)), BRN[0]), line(cv, ((2, 5), (4, 4)), BRN[1])
    out.append(cv)
    return out


def shotball(f):
    cv = new(16, 16)
    oval(cv, 8, 8, 4.2 - f * 0.4, 3.6 + f * 0.4, [BLU[0], BLU[1], BLU[1], BLU[1]])
    cv.set(6, 6, WHITE), cv.set(7, 6, WHITE), cv.set(6, 7, WHITE)
    cv.outline(G_OUT)
    return cv


# ---- the HUD ---------------------------------------------------------------------------------------------------------------------------------
def life(n):
    """the tapir's flower: three petals; those lost are only a dark shape"""
    cv = new(24, 24)
    for k in range(3):
        a = -math.pi / 2 + k * 2 * math.pi / 3
        x, y = 12 + math.cos(a) * 5.4, 12.5 + math.sin(a) * 5.4
        oval(cv, x, y, 4.6, 4.6, PNK, flat=None if k < n else G_OUT)
        if k < n:
            cv.set(int(x - 2), int(y - 2), WHITE)
    oval(cv, 12, 12.5, 3.0, 3.0, YEL, flat=YEL[0] if n else BRN[1])
    cv.outline(G_OUT)
    return cv


def arrow():
    cv = new(8, 8)
    for x in range(1, 6):
        for y in range(x, 8 - x):
            cv.set(x, y, WHITE)
    cv.outline(G_OUT)
    return cv


def calficon(f):
    """a calf's head: found, or only its shape"""
    cv = new(16, 16)
    c = [BRN[0], BRN[0], BRN[1], BRN[2]]
    oval(cv, 7, 8.5, 4.6, 4.2, c, flat=None if f else G_OUT)
    rod(cv, 10, 9.5, 13, 11.5, 1.6, c, flat=BRN[0] if f else G_OUT)
    rod(cv, 5, 4, 4.4, 2.6, 1.2, c, flat=BRN[1] if f else G_OUT)
    if f:
        cv.set(8, 7, G_OUT), cv.set(8, 8, G_OUT)
        for x, y in ((4, 7), (4, 10), (6, 11), (6, 5)):
            cv.set(x, y, WHITE)
    cv.outline(G_OUT if f else GRN[3])
    return cv


def powericon(k):
    cv = new(16, 16)
    if k == 0:
        clock(cv, 8, 7, 5)
        rod(cv, 8, 12, 8, 15, 0.8, GRN, flat=GRN[1])
    else:
        oval(cv, 8, 9, 4.6, 4.8, [BLU[0], BLU[1], BLU[1], BLU[1]])
        rod(cv, 8, 6, 8, 2, 1.0, BLU, flat=BLU[1]), cv.set(6, 8, WHITE), cv.set(6, 9, WHITE)
    cv.outline(G_OUT)
    return cv


def node(f):
    """a level on the map: 0 shut, 1 open, 2 done"""
    cv = new(16, 16)
    if f == 0:
        oval(cv, 8, 10, 4.0, 3.4, BRN, flat=BRN[2]), cv.set(7, 9, BRN[1])
    elif f == 1:
        rod(cv, 8, 15, 8, 10, 1.0, GRN, flat=GRN[1]), oval(cv, 8, 7, 3.4, 4.2, GRN)
        cv.set(8, 2, PNK[1]), cv.set(7, 3, PNK[1]), cv.set(8, 3, PNK[0]), cv.set(9, 3, PNK[1])
    else:
        for k in range(5):
            a = -math.pi / 2 + k * 2 * math.pi / 5
            oval(cv, 8 + math.cos(a) * 4, 8 + math.sin(a) * 4, 2.6, 2.6, PNK, flat=PNK[k & 1])
        oval(cv, 8, 8, 2.0, 2.0, YEL, flat=YEL[0])
    cv.outline(G_OUT)
    return cv


# ---- the touch buttons ----------------------------------------------------------------------------------------------------------------------------
def button(kind):
    """a round 48-px button: 0 an arrow (right), 1 a jump, 2 water"""
    D, M, L, C, Y, W = PALS["btn"]
    cv = new(48, 48)
    for y in range(48):
        for x in range(48):
            r = math.hypot(x + 0.5 - 24, y + 0.5 - 24)
            if r < 23.5:
                cv.p[y][x] = D if r > 21.8 else L if r > 20.4 else M
    if kind == 0:
        for k in range(12):
            for y in range(24 - k, 24 + k):
                cv.p[y][31 - k] = C
        for y in range(20, 28):
            for x in range(12, 20):
                cv.p[y][x] = C
    elif kind == 1:                                             # an arch: up and over
        for k in range(11):
            for x in range(24 - k, 24 + k):
                cv.p[12 + k][x] = C
        for y in range(23, 35):
            for x in range(20, 28):
                cv.p[y][x] = C
    else:
        for y in range(48):
            for x in range(48):
                u, v = x + 0.5 - 24, y + 0.5 - 28
                if u * u + v * v < 64 or (-18 < v < 0 and abs(u) < 7.6 * (1 + v / 18.0)):
                    cv.p[y][x] = W
        for y in range(26, 31):

            cv.p[y][19] = C
            cv.p[y][20] = C
    return cv


def finger(f):
    """a hand that shows a press (only when nobody has moved for a while)"""
    cv = new(16, 24)
    y = 2 if f else 0
    for x0, y0, x1, y1, r in ((6, 10 + y, 6, 3 + y, 1.9), (9, 11 + y, 9, 8 + y, 1.8), (12, 12 + y, 12, 10 + y, 1.6)):
        rod(cv, x0, y0, x1, y1, r, YEL, flat=WHITE)
    oval(cv, 8.5, 14 + y, 5.0, 4.6, YEL, flat=WHITE)
    cv.outline(G_OUT)
    return cv


def sprites():
    g = "grow"
    return [("stem", [stem(0), stem(1)], g, "base"), ("leaf40", [leaf(40)], g, "base"), ("leaf32", [leaf(32)], g, "base"),
            ("sprout", [sprout(0), sprout(1)], g, "base"), ("bloom", [bloom(0), bloom(1)], g, "base"),
            ("pod", [pod(0), pod(1), pod(2)], g, "base"), ("seed", [seed(0), seed(1)], g, "base"), ("mound", [mound(0), mound(1)], g, "base"),
            ("sapling", [sapling(0), sapling(1)], g, "base"), ("tree", [tree(0), tree(1)], g, "level"),
            ("dandelion", [dandelion()], g, "base"), ("waterlily", [waterlily()], g, "base"), ("parasol", [parasol()], g, "base"),
            ("drop", [drop(f) for f in range(4)], g, "base"), ("gourd", [gourd()], g, "base"), ("dryleaf", [dryleaf(0), dryleaf(1)], g, "base"),
            ("puff", [puff()], g, "level"), ("bit", bits(), g, "base"), ("shot", [shotball(0), shotball(1)], g, "base"),
            ("life", [life(n) for n in range(4)], g, "base"), ("calficon", [calficon(0), calficon(1)], g, "base"),
            ("powericon", [powericon(0), powericon(1)], g, "base"), ("node", [node(f) for f in range(3)], g, "base"),
            ("finger", [finger(0), finger(1)], g, "base"), ("arrow", [arrow()], g, "base"), ("button", [button(k) for k in range(3)], "btn", "base")]
