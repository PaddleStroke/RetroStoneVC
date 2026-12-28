"""Tapir Trail art: the tapir, its lost calves, the husks, the old burdock.
MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE."""
import math

import house_style as hs

Canvas = hs.Canvas
# the tapir: deep violet blue, a cream blanket; nothing else in its dry land is blue
OUT = (26, 18, 54)
IND = [(134, 128, 206), (92, 84, 168), (62, 54, 126), (42, 34, 92)]
CRM = [(255, 250, 236), (246, 228, 200), (212, 184, 168)]
PNK = [(255, 166, 190), (232, 98, 146)]
WHITE, INK, YEL = (255, 255, 255), (18, 10, 32), (255, 214, 84)
# the calves and the husks: what is brown
B_OUT = (52, 26, 30)
BRN = [(232, 176, 116), (190, 124, 74), (140, 84, 54), (96, 54, 42)]
CAT = (255, 236, 196)
RED, DRED = (240, 84, 60), (160, 40, 50)
STRAW = [(250, 218, 142), (218, 170, 90)]
THI = [(206, 120, 214), (138, 66, 160)]                         # the thistle's thorns: the colour of what no foot may touch
BLUSH = (250, 140, 120)
PALS = {
    "hero": [OUT] + IND + CRM + PNK + [WHITE, INK, YEL],
    "husk": [B_OUT] + BRN + [CAT, WHITE, INK, RED, DRED] + STRAW + THI + [BLUSH],
}


def body(cv, x, y, bob, sq=1.0):
    """the tapir's barrel: dark front and rump, the blanket over its back"""
    y += bob
    hs.ellipse(cv, x, y, 9.5 * sq, 6.8 / sq, IND)
    for py in range(cv.h):
        for px in range(cv.w):
            if cv.p[py][px] in IND:
                u, v = (px + 0.5 - x) / (9.5 * sq), (py + 0.5 - y) / (6.8 / sq)
                if -0.86 < u < 0.30 + v * 0.10 and v < 0.56 - 0.25 * abs(u + 0.25):
                    k = cv.p[py][px]
                    cv.p[py][px] = CRM[0] if k in (IND[0], IND[1]) else CRM[1] if k == IND[2] else CRM[2]


def head(cv, x, y, trunk, eye, ear=0, mouth=0):
    """its head: x, y the middle; trunk: the snout's bend (its two joints, from the head's front)"""
    (ax, ay), (bx, by) = trunk
    hs.capsule(cv, x - 5, y + 2, x, y, 4.0, IND)                # the neck
    hs.ellipse(cv, x, y, 5.6, 5.0, IND)
    hs.capsule(cv, x + 3, y + 1, x + ax, y + ay, 2.6, IND)
    hs.capsule(cv, x + ax, y + ay, x + bx, y + by, 1.7, IND)
    cv.set(int(x + bx + 0.5), int(y + by), PNK[0]), cv.set(int(x + bx - 0.5), int(y + by), PNK[1])
    # ears, white tipped
    for d, c in ((-4, IND[2]), (0, IND[1])):
        ex, ey = x + d - 0.5, y - 5 + ear
        hs.capsule(cv, ex, ey + 1.5, ex - 1.2, ey - 1.6, 1.5, IND, flat=c)
        cv.set(int(ex - 1.5), int(ey - 2.5), CRM[0]), cv.set(int(ex - 0.5), int(ey - 2.5), CRM[0])
    # the eye
    ix, iy = int(x + 1), int(y - 2)
    if eye == "open":
        cv.rect(ix, iy, ix + 2, iy + 3, WHITE)
        cv.set(ix + 2, iy + 1, INK), cv.set(ix + 2, iy + 2, INK), cv.set(ix + 1, iy + 1, INK), cv.set(ix + 1, iy + 2, INK)
    elif eye == "up":
        cv.rect(ix, iy, ix + 2, iy + 3, WHITE)
        cv.set(ix + 2, iy, INK), cv.set(ix + 2, iy + 1, INK), cv.set(ix + 1, iy, INK), cv.set(ix + 1, iy + 1, INK)
    elif eye == "shut":
        cv.set(ix, iy + 2, INK), cv.set(ix + 1, iy + 2, INK), cv.set(ix + 2, iy + 2, INK)
    elif eye == "happy":
        cv.set(ix, iy + 2, WHITE), cv.set(ix + 1, iy + 1, WHITE), cv.set(ix + 2, iy + 2, WHITE)
    elif eye == "x":
        for k in range(3):
            cv.set(ix + k, iy + k, WHITE), cv.set(ix + 2 - k, iy + k, WHITE)
    if mouth:
        cv.set(int(x + 3), int(y + 4), PNK[1]), cv.set(int(x + 4), int(y + 4), PNK[1])
    # the flower behind its ear
    fx, fy = int(x - 3), int(y - 3)
    for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1)):
        cv.set(fx + dx, fy + dy, PNK[0] if dy < 1 else PNK[1])
    cv.set(fx, fy, YEL)


def leg(cv, x, y, fx, fy, back):
    c = IND[3] if back else IND[2]
    hs.capsule(cv, x, y, fx, fy - 1.5, 1.9, IND, flat=c)
    cv.set(int(fx - 1), int(fy - 1), IND[3] if not back else IND[3])
    cv.set(int(fx), int(fy - 1), IND[1] if not back else IND[2])


REST = ((6.5, 2.5), (8.0, 5.5))


def tapir(pose, f=0):
    cv = Canvas(32, 32)
    g = 31                                                      # the ground line (its feet's last row is 30)
    bx, by, hx, hy = 13.0, 21.5, 21.5, 17.5
    if pose == "idle":
        b = (0, 0.6)[f % 2]
        for x, k in ((8, 1), (18, 1), (6, 0), (16, 0)):
            leg(cv, x, 25, x + k, g, k)
        body(cv, bx, by, b)
        head(cv, hx, hy + b, ((6.5, 2.5), (8.0, 5.5 + (f % 2))), "shut" if f == 2 else "open")
    elif pose == "run":
        ph = f / 6.0 * 2 * math.pi
        b = (0.0, -1.0, -0.6, 0.0, -1.0, -0.6)[f]
        for x, k, o in ((9, 1, math.pi), (18, 1, 0.6), (7, 0, 0.0), (17, 0, math.pi + 0.6)):
            s, c = math.sin(ph + o), math.cos(ph + o)
            leg(cv, x, 25 + b, x + s * 5.0, g - max(0.0, c) * 3.2, k)
        body(cv, bx, by, b, 1.03)
        head(cv, hx + 1, hy + b * 0.6, ((6.5, 1.5 + b * 0.5), (9.0, 3.5 + math.sin(ph) * 1.2)), "open", ear=1 if f in (1, 4) else 0)
    elif pose == "jump":
        for x, y, u, v, k in ((8, 24, 4, 29, 1), (18, 24, 22, 27, 1), (7, 24, 2, 27.5, 0), (17, 24, 20, 28.5, 0)):
            leg(cv, x, y, u, v, k)
        body(cv, bx, 20.5, 0, 0.96)
        head(cv, hx + 0.5, 15.0, ((6.0, -1.0), (8.5, -4.0)), "up", ear=1)
    elif pose == "fall":
        for x, y, u, v, k in ((8, 24, 7, 30, 1), (18, 24, 21, 30, 1), (6, 24, 3, 29, 0), (16, 24, 17, 30.5, 0)):
            leg(cv, x, y, u, v, k)
        body(cv, bx, 20.5, 0, 0.98)
        head(cv, hx + 0.5, 17.5, ((6.5, 1.0), (9.0, -1.0)), "open", ear=-1)
    elif pose == "land":
        for x, k in ((6, 1), (20, 1), (4, 0), (18, 0)):
            leg(cv, x, 27, x + (1 if k else -1), g, k)
        body(cv, bx, 23.5, 0, 1.12)
        head(cv, hx + 0.5, 20.5, ((6.5, 2.5), (9.0, 4.5)), "shut", ear=1)
    elif pose == "skid":
        for x, y, u, k in ((8, 25, 11, 1), (18, 25, 23, 1), (6, 25, 9, 0), (16, 25, 21, 0)):
            leg(cv, x, y, u, g, k)
        body(cv, bx - 1, by + 0.5, 0)
        head(cv, hx - 1.5, hy, ((6.0, 0.0), (8.0, -2.5)), "open", ear=-1)
    elif pose == "hurt":
        for x, y, u, v, k in ((8, 24, 5, 29, 1), (18, 24, 23, 27, 1), (7, 24, 1, 27, 0), (17, 24, 20, 30, 0)):
            leg(cv, x, y, u, v, k)
        body(cv, bx, 20.5, 0)
        head(cv, hx, 16.5, ((6.0, -1.0), (8.0, 1.5)), "x", ear=2, mouth=1)
    elif pose == "glide":
        s = (0, 1)[f]
        for x, y, u, v, k in ((8, 24, 8 + s, 30, 1), (18, 24, 19 + s, 30, 1), (6, 24, 5 - s, 30, 0), (16, 24, 16 - s, 30, 0)):
            leg(cv, x, y, u, v, k)
        body(cv, bx, 21.5, 0, 0.96)
        head(cv, hx, 17.5, ((4.5, -3.5), (3.0, -7.0)), "happy")
    elif pose == "spray":
        for x, k in ((8, 1), (18, 1), (6, 0), (16, 0)):
            leg(cv, x, 25, x + k, g, k)
        body(cv, bx - 0.5, by, 0)
        head(cv, hx, hy, ((6.0, 0.0), (9.5, 0.0)), "shut")
    elif pose == "cheer":
        b = (0, -2)[f]
        for x, y, u, v, k in ((8, 25, 8, g, 1), (18, 24 + b, 23, 22 + b, 1), (6, 25, 6, g, 0), (17, 24 + b, 21, 25 + b, 0)):
            leg(cv, x, y, u, v, k)
        body(cv, bx, 21.0, b * 0.5, 0.98)
        head(cv, hx, 14.5 + b, ((5.0, -2.5), (6.5, -6.0)), "happy", mouth=1)
    cv.outline(OUT)
    return cv


# ---- the calves: striped as young tapirs are ----------------------------------------------------------------------------------
def calf(f):
    cv = Canvas(24, 16)
    b = (0, 0, -1, -2)[f]
    for x, k in ((8, 1), (14, 1), (6, 0), (13, 0)):
        hs.capsule(cv, x, 11 + b, x + (0 if f < 2 else (-1 if x < 10 else 1)), 13.2 + (0 if f < 2 else b * 0.5), 1.3, BRN, flat=BRN[3 - (k == 0)])
    hs.ellipse(cv, 10.0, 9.0 + b, 6.6, 4.4, BRN)
    for i, sx in enumerate((5, 8, 11, 14)):
        cv.set(sx, 7 + b, CAT), cv.set(sx + 1, 7 + b, CAT)
        cv.set(sx - 1, 10 + b, CAT), cv.set(sx, 10 + b, CAT)
    hs.ellipse(cv, 16.0, 6.6 + b, 3.7, 3.4, BRN)
    hs.capsule(cv, 18, 7.4 + b, 20.4, 9.0 + b - (2 if f == 3 else 0), 1.2, BRN, flat=BRN[1])
    cv.set(14, 2 + b, BRN[2]), cv.set(14, 3 + b, BRN[2]), cv.set(13, 2 + b, CAT)
    if f == 1:
        cv.set(17, 7 + b, INK), cv.set(16, 7 + b, INK)
    elif f == 3:
        cv.set(16, 6 + b, INK), cv.set(17, 5 + b, INK), cv.set(18, 6 + b, INK)
    else:
        cv.rect(16, 5 + b, 17, 7 + b, WHITE), cv.set(17, 6 + b, INK), cv.set(17, 7 + b, INK)
    cv.outline(B_OUT)
    return cv


# ---- the husks: seeds the drought has dried out, cross and prickly -----------------------------------------------------------------
def eyes(cv, x, y, gap=4, angry=1):
    for i in (0, 1):
        ex = x + i * gap
        cv.rect(ex, y, ex + 1, y + 2, WHITE)
        cv.set(ex, y + 1, INK), cv.set(ex, y + 2, INK)
        if angry:
            cv.set(ex + (1 if i == 0 else 0), y, RED), cv.set(ex + (0 if i == 0 else 1), y - 1, RED)


def burr(f):
    """a walking burr: round, hooked thorns all round (short: a foot may), two feet"""
    cv = Canvas(24, 24)
    b = (0, 1, 0, 1)[f]
    s = (2, 0, -2, 0)[f]
    hs.capsule(cv, 9 + s, 20, 9 + s, 21.6, 1.6, BRN, flat=BRN[3])
    hs.capsule(cv, 15 - s, 20, 15 - s, 21.6, 1.6, BRN, flat=BRN[3])
    for k in range(12):
        a = k * math.pi / 6 + 0.26
        if math.sin(a) > 0.8:
            continue
        hs.capsule(cv, 12 + math.cos(a) * 6, 13 + b + math.sin(a) * 6, 12 + math.cos(a) * 8.6, 13 + b + math.sin(a) * 8.0, 0.7, BRN, flat=BRN[2])
    hs.ellipse(cv, 12, 13.5 + b, 6.8, 6.4, BRN)
    for px, py in ((8, 16), (12, 18), (16, 16), (14, 9), (9, 9)):
        cv.set(px, py + b, BRN[3])
    eyes(cv, 7, 12 + b)
    cv.outline(B_OUT)
    return cv


def hopper(f):
    """a dry pod on two springy legs: crouched, up, falling"""
    cv = Canvas(24, 24)
    y = (12, 14, 9, 10)[f]
    for d in (-1, 1):
        kx = 12 + d * (6 if f == 1 else 5 if f == 0 else 3)
        ky = (17, 18, 16, 14)[f]
        fy = (21.5, 21.5, 21.8, 18)[f]
        hs.capsule(cv, 12 + d * 3, y + 3, kx, ky, 0.9, BRN, flat=BRN[3])
        hs.capsule(cv, kx, ky, 12 + d * (4 if f < 2 else 2), fy, 0.9, BRN, flat=BRN[3])
    hs.ellipse(cv, 12, y, 5.4, 6.6 if f != 1 else 5.4, [STRAW[0], STRAW[1], BRN[1], BRN[2]])
    for k in range(-1, 2):
        cv.set(12 + k * 3, y + 4, BRN[2]), cv.set(12 + k * 3, y + 5, BRN[2])
    hs.capsule(cv, 12, y - 6, 14, y - 9, 0.8, BRN, flat=BRN[3])
    eyes(cv, 8, y - 2)
    cv.outline(B_OUT)
    return cv


def thistle(f):
    """long violet thorns on its head: no foot may"""
    cv = Canvas(24, 24)
    b = (0, 1)[f]
    hs.capsule(cv, 9 + f * 2 - 1, 20, 9 + f * 2 - 1, 21.6, 1.5, BRN, flat=BRN[3])
    hs.capsule(cv, 15 - f * 2 + 1, 20, 15 - f * 2 + 1, 21.6, 1.5, BRN, flat=BRN[3])
    for k, (dx, hy) in enumerate(((-8, 6), (-5, 2), (0, 0), (5, 2), (8, 6))):
        hs.capsule(cv, 12 + dx * 0.55, 11 + b, 12 + dx, hy + 1 + b, 1.2, BRN, flat=THI[1] if k % 2 else THI[0])
        cv.set(int(12 + dx), hy + b, WHITE)
    hs.ellipse(cv, 12, 15 + b, 7.0, 5.6, BRN)
    for px in range(6, 19, 3):
        cv.set(px, 12 + b, THI[1]), cv.set(px + 1, 11 + b, THI[0])
    eyes(cv, 7, 14 + b)
    cv.outline(B_OUT)
    return cv


def whirly(f):
    """a winged seed, spinning: a step in the air"""
    cv = Canvas(24, 16)
    w = (10, 6, 2, 7)[f]
    for d in (-1, 1):
        hs.ellipse(cv, 12 + d * (w / 2.0 + 1), 4.0 + (d if f in (1, 3) else 0), max(1.4, w / 2.0), 2.0, [CAT, STRAW[0], STRAW[1], STRAW[1]])
    hs.ellipse(cv, 12, 9.5, 4.6, 4.2, BRN)
    eyes(cv, 8, 9)
    cv.outline(B_OUT)
    return cv


def pitcher(f):
    """a dry pitcher plant: it leans back, then spits"""
    cv = Canvas(24, 24)
    lean = (0, 3, -3)[f]
    hs.capsule(cv, 12, 21, 12, 17, 2.0, BRN, flat=BRN[3])
    for d in (-1, 1):
        hs.capsule(cv, 12, 21, 12 + d * 6, 20, 1.1, BRN, flat=STRAW[1])
    hs.ellipse(cv, 12 + lean * 0.4, 13.5, 5.2 + (1 if f == 1 else 0), 5.6, BRN)
    mx, my = 12 + lean, 7
    hs.capsule(cv, 12 + lean * 0.5, 11, mx, my, 3.4, BRN)
    hs.ellipse(cv, mx, my - 1, 4.8, 2.2, BRN, flat=STRAW[0] if f != 1 else BLUSH)
    hs.ellipse(cv, mx, my - 1, 2.8, 1.0, BRN, flat=DRED)
    if f == 0:
        hs.capsule(cv, mx + 4, my - 2, mx - 2, my - 5, 1.2, BRN, flat=BRN[2])
    eyes(cv, 7 + lean // 2, 12)
    cv.outline(B_OUT)
    return cv


def pellet(f):
    cv = Canvas(8, 8)
    hs.ellipse(cv, 4, 4, 2.6, 2.6, [BLUSH, RED, RED, DRED])
    cv.set(3 + f, 3, WHITE)
    cv.outline(B_OUT)
    return cv


# ---- the old burdock ----------------------------------------------------------------------------------------------------------------------
def boss_ball(f):
    """rolling: a quarter of a turn in two steps (it is flipped for the others)"""
    cv = Canvas(48, 48)
    for k in range(16):
        a = (k + f * 0.5) * math.pi / 8
        hs.capsule(cv, 24 + math.cos(a) * 16, 24 + math.sin(a) * 16, 24 + math.cos(a) * 21.5, 24 + math.sin(a) * 21.5, 1.3, BRN, flat=STRAW[1] if k % 2 else BRN[2])
    hs.ellipse(cv, 24, 24, 18, 18, BRN)
    for k in range(10):
        a = k * math.pi / 5 + f * math.pi / 8
        for r in (7, 13):
            x, y = 24 + math.cos(a + r * 0.1) * r, 24 + math.sin(a + r * 0.1) * r
            hs.capsule(cv, x, y, x + math.cos(a) * 3, y + math.sin(a) * 3, 0.8, BRN, flat=BRN[3])
    cv.outline(B_OUT)
    return cv


def boss_sit(f):
    """0 asleep, 1 awake (angry), 2 dizzy: its crown open, soft and pink, 3 hit"""
    cv = Canvas(48, 48)
    cy = 27 if f != 3 else 29
    for k in range(16):
        a = k * math.pi / 8 + 0.2
        if f in (2, 3) and math.sin(a) < -0.55:
            continue                                            # no thorns on the crown
        hs.capsule(cv, 24 + math.cos(a) * 16, cy + math.sin(a) * 15, 24 + math.cos(a) * 21.5, cy + math.sin(a) * 19.5, 1.3, BRN, flat=STRAW[1] if k % 2 else BRN[2])
    hs.ellipse(cv, 24, cy, 18, 17, BRN)
    for px, py in ((10, 34), (16, 39), (24, 41), (32, 39), (38, 34), (12, 22), (36, 22)):
        hs.capsule(cv, px, py, px + 1, py + 2, 0.8, BRN, flat=BRN[3])
    if f in (2, 3):                                             # the crown: a tuft of soft pink
        for k in range(-4, 5):
            hs.capsule(cv, 24 + k * 2, cy - 14, 24 + k * 3.4, cy - 21 + abs(k) * 1.2, 1.4, BRN, flat=THI[0] if k % 2 else BLUSH)
    if f == 0:
        for d in (-7, 4):
            for k in range(5):
                cv.set(24 + d + k, cy + (1 if k in (0, 4) else 2), INK)
    elif f == 1:
        for d in (-1, 1):
            hs.ellipse(cv, 24 + d * 6.5, cy - 1, 4.2, 4.6, BRN, flat=WHITE)
            hs.ellipse(cv, 24 + d * 6.5 - 1.5, cy, 1.8, 2.2, BRN, flat=INK)
            hs.capsule(cv, 24 + d * 2, cy - 4, 24 + d * 11, cy - 8, 1.4, BRN, flat=RED)
        for k in range(-5, 6):
            cv.set(24 + k, cy + 9 + (k & 1), INK), cv.set(24 + k, cy + 10, INK)
    else:
        for d in (-7, 7):
            for k in range(-3, 4):
                for t in (0, 1):
                    cv.set(24 + d + k + t, cy + k, INK), cv.set(24 + d + k + t, cy - k, INK)
        hs.ellipse(cv, 24, cy + 10, 3.4, 2.4, BRN, flat=DRED)
    cv.outline(B_OUT)
    return cv


def boss_flower():
    """what it was once: a great burdock flower, awake again"""
    cv = Canvas(48, 48)
    hs.ellipse(cv, 24, 32, 14, 12, [STRAW[0], STRAW[1], BRN[1], BRN[2]])
    for k in range(-7, 8):
        hs.capsule(cv, 24 + k * 1.4, 24, 24 + k * 2.6, 7 + abs(k) * 1.3, 1.6, BRN, flat=(THI[0], BLUSH, THI[1])[(k + 9) % 3])
    for d in (-6, 6):
        for k in range(-2, 3):
            cv.set(24 + d + k, 32 - (2 - abs(k)) + 1, INK), cv.set(24 + d + k, 32 - (2 - abs(k)), INK)
    for k in range(-3, 4):
        cv.set(24 + k, 37 + (1 if abs(k) < 2 else 0), INK)
    cv.set(14, 35, BLUSH), cv.set(15, 35, BLUSH), cv.set(33, 35, BLUSH), cv.set(34, 35, BLUSH)
    cv.outline(B_OUT)
    return cv


def sprites():
    h = "hero"
    return [("hero_idle", [tapir("idle", 0), tapir("idle", 1), tapir("idle", 2)], h, "base"),
            ("hero_run", [tapir("run", f) for f in range(6)], h, "base"),
            ("hero_jump", [tapir("jump")], h, "base"), ("hero_fall", [tapir("fall")], h, "base"),
            ("hero_land", [tapir("land")], h, "base"), ("hero_skid", [tapir("skid")], h, "base"),
            ("hero_hurt", [tapir("hurt")], h, "base"), ("hero_glide", [tapir("glide", 0), tapir("glide", 1)], h, "base"),
            ("hero_spray", [tapir("spray")], h, "base"), ("hero_cheer", [tapir("cheer", 0), tapir("cheer", 1)], h, "base"),
            ("calf", [calf(f) for f in range(4)], "husk", "base"),
            ("burr", [burr(f) for f in range(4)], "husk", "level"),
            ("hopper", [hopper(f) for f in range(4)], "husk", "level"),
            ("thistle", [thistle(f) for f in range(2)], "husk", "level"),
            ("whirly", [whirly(f) for f in range(4)], "husk", "level"),
            ("pitcher", [pitcher(f) for f in range(3)], "husk", "level"),
            ("pellet", [pellet(f) for f in range(2)], "husk", "level"),
            ("boss_ball", [boss_ball(f) for f in range(2)], "husk", "boss"),
            ("boss_sit", [boss_sit(f) for f in range(4)], "husk", "boss"),
            ("boss_flower", [boss_flower()], "husk", "boss")]
