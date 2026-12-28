"""Kangaroo Rounds: the nine boxers, drawn by code from one skeleton (make_art.py puts them on their sheet).

Everybody faces right in a cell of 72x64, the feet on line 62. A pose says where the shoulder, the head and the two gloves
go; an animal says what hangs on that: its trunk, its head, its tail, what it wears. So the same tell looks like the same
tell on every boxer, and each still has a silhouette of its own.

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_style as hs  # noqa: E402

W, H, FOOT = 72, 64, 62
WHITE = (252, 250, 244)
INK = (26, 14, 34)
RED = [(255, 150, 116), (232, 58, 56), (160, 28, 58)]                           # the player's gloves and scarf: its hue

HERO_FRAMES = ["idle0", "idle1", "crouch", "air", "jab0", "jab1", "tuck", "kick", "bounce", "dizzy0", "dizzy1", "down", "cheer0",
               "cheer1"]
RIVAL_FRAMES = ["guard0", "guard1", "one", "two", "wind0", "wind1", "own0", "own1", "blow", "big", "open0", "open1", "dizzy",
                "down", "gloat0", "gloat1"]


class Look:
    """An animal's colours: at most 15 with the outline, white and ink."""
    def __init__(self, out, fur, belly, glove, extra=(), mouth=(196, 74, 92)):
        self.out, self.fur, self.belly, self.glove, self.extra, self.mouth = out, fur, belly, glove, extra, mouth


LOOKS = {
    "roo": Look((58, 24, 48), [(250, 190, 122), (226, 146, 82), (188, 106, 64), (132, 66, 56)], [(255, 232, 196), (240, 202, 156)], RED),
    "dusty": Look((40, 26, 48), [(188, 160, 146), (152, 122, 112), (118, 90, 92), (82, 60, 74)], [(222, 200, 178), (196, 168, 150)],
                  [(140, 196, 250), (62, 124, 222), (36, 66, 158)], [(236, 196, 92), (182, 126, 52)]),
    "snooze": Look((40, 34, 64), [(206, 214, 228), (170, 180, 202), (132, 142, 172), (92, 98, 134)], [(248, 246, 244), (220, 222, 232)],
                   [(222, 170, 250), (158, 92, 214), (98, 48, 154)], [(110, 178, 226), (64, 112, 184)]),
    "paddle": Look((36, 28, 56), [(176, 138, 118), (138, 98, 88), (104, 70, 74), (70, 46, 62)], [(232, 206, 172), (204, 170, 142)],
                   [(255, 236, 130), (246, 190, 48), (190, 116, 26)], [(250, 160, 84), (212, 104, 56)]),
    "edna": Look((38, 26, 52), [(150, 126, 128), (112, 90, 102), (82, 62, 82), (56, 40, 62)], [(136, 190, 214), (86, 138, 176)],
                 [(255, 182, 206), (240, 104, 152), (170, 50, 108)], [(238, 206, 160), (196, 150, 110)]),
    "duchess": Look((54, 50, 92), [(255, 255, 255), (232, 238, 250), (196, 206, 232), (148, 160, 200)], [(255, 238, 206), (250, 214, 176)],
                    [(140, 236, 224), (42, 184, 180), (20, 112, 134)], [(255, 226, 92), (240, 172, 40)]),
    "bristle": Look((38, 22, 40), [(172, 124, 96), (134, 88, 74), (98, 60, 62), (66, 40, 52)], [(246, 226, 178), (208, 172, 122)],
                    [(180, 232, 120), (92, 180, 76), (42, 112, 72)], []),
    "frillo": Look((30, 40, 52), [(196, 216, 124), (146, 176, 84), (100, 134, 72), (62, 92, 66)], [(246, 240, 190), (218, 206, 146)],
                   [(255, 190, 110), (246, 128, 44), (180, 70, 34)], [(250, 116, 92), (204, 60, 76)]),
    "boomer": Look((34, 24, 50), [(204, 128, 112), (166, 88, 84), (126, 60, 70), (86, 40, 58)], [(226, 190, 178), (192, 148, 146)],
                   [(255, 240, 150), (248, 200, 60), (182, 122, 30)], [(236, 236, 244), (176, 182, 206)]),
}
RIVALS = ["dusty", "snooze", "paddle", "duchess", "edna", "bristle", "frillo", "boomer"]


# ---- the pieces ---------------------------------------------------------------------------------------------------------------
def blob(cv, cx, cy, rx, ry, ramp):
    hs.ellipse(cv, cx, cy, rx, ry, ramp)


def limb(cv, pts, r, ramp, r1=None):
    """a chain of capsules along pts, shaded as one; the radius goes from r to r1"""
    n = len(pts) - 1
    r1 = r if r1 is None else r1
    m = max(r, r1) + 1
    for y in range(max(0, int(min(q[1] for q in pts) - m)), min(cv.h, int(max(q[1] for q in pts) + m) + 1)):
        for x in range(max(0, int(min(q[0] for q in pts) - m)), min(cv.w, int(max(q[0] for q in pts) + m) + 1)):
            best = None
            for i in range(n):
                (ax, ay), (bx, by) = pts[i], pts[i + 1]
                d, t = hs.seg_dist(x + 0.5, y + 0.5, ax, ay, bx, by)
                k = r + (r1 - r) * (i + t) / n
                if d <= k and (best is None or d / k < best[0]):
                    best = (d / k, (x + 0.5 - ax - (bx - ax) * t) / k, (y + 0.5 - ay - (by - ay) * t) / k)
            if best:
                cv.set(x, y, hs.shade_nd(best[1] * hs.LIGHT_DIR[0] + best[2] * hs.LIGHT_DIR[1], ramp))


def curve(a, b, c, n=10):
    return [((1 - t) ** 2 * a[0] + 2 * t * (1 - t) * b[0] + t * t * c[0], (1 - t) ** 2 * a[1] + 2 * t * (1 - t) * b[1] + t * t * c[1])
            for t in [i / float(n) for i in range(n + 1)]]


def ramp4(r3):
    return [r3[0], r3[1], r3[1], r3[2]]


def belly4(b):
    return [b[0], b[0], b[1], b[1]]


def glove(cv, x, y, ax, ay, ramp, big=0):
    """A round soft glove at (x, y), its white cuff toward the arm (ax, ay)."""
    d = math.hypot(ax - x, ay - y) or 1
    ux, uy = (ax - x) / d, (ay - y) / d
    r = 7.0 + big
    part = hs.Canvas(W, H)
    hs.capsule(part, x + ux * (r - 1.2), y + uy * (r - 1.2), x + ux * (r + 0.8), y + uy * (r + 0.8), 3.6, None, flat=WHITE)
    blob(part, x, y, r, r * 0.92, ramp4(ramp))
    blob(part, x - uy * 4.2 - ux * 0.5, y - abs(ux) * 4.2 - uy * 0.5, 2.7, 2.5, ramp4(ramp))    # the thumb, on top
    part.rect(int(x - 3), int(y - 4), int(x - 2), int(y - 4), WHITE)
    part.outline(LOOKS_OUT[0])
    cv.paste(part, 0, 0)


LOOKS_OUT = [INK]                                    # the outline colour of the boxer being drawn


def arm(cv, sx, sy, gx, gy, ramp, r=3.0, bend=1):
    """shoulder -> elbow -> glove"""
    mx, my = (sx + gx) / 2.0, (sy + gy) / 2.0
    d = math.hypot(gx - sx, gy - sy) or 1
    k = max(0.0, 15 - d / 2.0) * 0.55 * bend
    ex, ey = mx - (gy - sy) / d * k * (1 if gx >= sx else -1), my + abs(gx - sx) / d * k
    limb(cv, [(sx, sy), (ex, ey), (gx, gy)], r, ramp, r * 0.85)


def spiral(cv, x, y):
    for dx, dy in ((-1, -2), (0, -2), (1, -2), (2, -1), (2, 0), (2, 1), (1, 2), (0, 2), (-1, 2), (-2, 1), (-2, 0), (-2, -1)):
        cv.set(x + dx, y + dy, WHITE)
    cv.rect(x - 1, y - 1, x + 1, y + 1, WHITE)
    for dx, dy in ((-1, -1), (0, -1), (1, 0), (0, 1), (-2, 0), (-1, 2)):
        cv.set(x + dx, y + dy, INK)


def eyes(cv, x, y, mood, gap=7, lid=None, look=1):
    """two eyes, the near one at (x, y) (its middle), looking right"""
    for i, ex in enumerate((x, x + gap)):
        ex, ey = int(round(ex)), int(round(y))
        if mood == "dizzy":
            spiral(cv, ex, ey)
        elif mood == "happy":
            for dx, dy in ((-2, 1), (-1, 0), (0, -1), (1, 0), (2, 1)):
                cv.set(ex + dx, ey + dy, INK), cv.set(ex + dx, ey + dy + 1, INK if dy < 1 and dx == 0 else cv.get(ex + dx, ey + dy + 1))
        elif mood == "closed":
            cv.rect(ex - 2, ey + 1, ex + 1, ey + 1, INK), cv.set(ex - 2, ey, INK if i == 0 else cv.get(ex - 2, ey))
        else:
            tall = 3 if mood == "wide" else 2
            cv.rect(ex - 1, ey - tall, ex + 1, ey + 2, WHITE)
            cv.rect(ex - 2, ey - tall + 1, ex - 2, ey + 1, WHITE)
            cv.rect(ex + (0 if look > 0 else -2), ey - 1, ex + (1 if look > 0 else -1), ey + 1, INK)
            if mood in ("mean", "tired") and lid:
                cv.rect(ex - 2, ey - 2, ex + 1, ey - 2 + (1 if mood == "tired" else 0), lid)
                if mood == "mean":
                    cv.set(ex + (1 if i == 0 else -2), ey - 1, lid)
            if mood == "tired" and lid:
                cv.rect(ex - 2, ey - 1, ex + 1, ey - 1, lid)


# ---- the poses of a rival: the lean of the shoulder and the head, the gloves from the shoulder, the mood ------------------------------
POSES = {
    "guard0": dict(lean=0, dy=0, n=(13, -5), f=(18, -11), mood="mean"),
    "guard1": dict(lean=0, dy=1, n=(13, -4), f=(18, -10), mood="mean"),
    "one": dict(lean=-4, dy=1, n=(-18, -3), f=(17, -9), mood="mean"),
    "two": dict(lean=-3, dy=1, n=(-19, 1), f=(-18, -17), mood="mean"),
    "wind0": dict(lean=-3, dy=2, n=(-13, -17), f=(17, 9), mood="wide"),
    "wind1": dict(lean=-1, dy=2, n=(-13, 11), f=(16, -17), mood="wide"),
    "own0": dict(lean=0, dy=2, n=(3, 16), f=(12, 15), mood="mean"),
    "own1": dict(lean=0, dy=3, n=(3, 17), f=(12, 16), mood="mean"),
    "blow": dict(lean=7, dy=1, n=(29, -1), f=(7, 5), mood="mean", big=1),
    "big": dict(lean=8, dy=1, n=(27, -7), f=(26, 6), mood="mean", big=1),
    "open0": dict(lean=5, dy=3, n=(4, 17), f=(12, 16), mood="tired", tongue=1),
    "open1": dict(lean=5, dy=4, n=(4, 18), f=(12, 17), mood="tired", tongue=1),
    "dizzy": dict(lean=-7, dy=1, n=(-16, 2), f=(17, -4), mood="dizzy", tongue=1),
    "down": dict(lean=-4, dy=11, n=(-13, 13), f=(18, 12), mood="dizzy", tongue=1, sit=1),
    "gloat0": dict(lean=-1, dy=0, n=(-13, -17), f=(15, -18), mood="happy", tongue=0, laugh=1),
    "gloat1": dict(lean=1, dy=2, n=(-14, -13), f=(17, -14), mood="happy", tongue=0, laugh=1),
}


def feet(cv, x0, x1, ramp, sit, w=6.0):
    """two flat feet, or two soles when it sits"""
    if sit:
        for x in (x0 + 14, x1 + 13):
            blob(cv, x, FOOT - 4, 3.6, 5.0, ramp)
        return
    blob(cv, x1 + 1, FOOT - 2.4, w, 2.8, ramp)
    blob(cv, x0 + 1, FOOT - 2.4, w, 2.8, ramp)


def smile(cv, x, y, p, look, w=4):
    """the mouth: a line, a laugh, a tongue"""
    x, y = int(x), int(y)
    if p.get("laugh"):
        cv.rect(x, y, x + w, y + 1, look.mouth), cv.rect(x + 1, y + 2, x + w - 1, y + 2, look.mouth)
        cv.rect(x, y - 1, x + w, y - 1, INK)
    elif p.get("tongue"):
        cv.rect(x, y, x + w, y, INK), cv.rect(x + 1, y + 1, x + 3, y + 3, look.mouth)
    else:
        cv.rect(x, y, x + w, y, INK)


# ---- the animals -------------------------------------------------------------------------------------------------------------------
def dusty(cv, name, p, L, back):
    """A wombat: a barrel, a flat cap."""
    sx, sy = 31 + p["lean"], 38 + p["dy"]
    if back:
        return sx + 6, sy - 1
    F, sit = L.fur, p.get("sit")
    feet(cv, 22, 37, [F[1], F[2], F[2], F[3]], sit, 7)
    base = 43 + p["dy"] * (0.6 if sit else 0.3)
    blob(cv, 30, base, 18.5, 17.5, F)
    blob(cv, 36 + p["lean"] * 0.3, base + 3, 11, 12, belly4(L.belly))
    hx, hy = 33 + p["lean"] * 1.3, 23 + p["dy"]
    for ex in (hx - 9, hx + 7):
        blob(cv, ex, hy - 9, 4, 4, F), blob(cv, ex + 0.5, hy - 8.5, 1.8, 1.8, [F[3]] * 4)
    blob(cv, hx, hy, 14.5, 11.5, F)
    blob(cv, hx + 6, hy + 4.5, 8.5, 6.0, belly4(L.belly))
    blob(cv, hx + 8, hy + 0.5, 4.4, 3.2, [F[3], INK, INK, INK]), cv.rect(int(hx + 6), int(hy - 1), int(hx + 7), int(hy - 1), WHITE)
    smile(cv, hx + 5, hy + 7, p, L)
    eyes(cv, hx - 1, hy - 3, p["mood"], 11, F[2])
    c = L.extra                                                                 # the cap
    for y in range(int(hy - 15), int(hy - 8)):
        for x in range(W):
            if ((x + 0.5 - hx + 1) / 12.0) ** 2 + ((y + 0.5 - hy + 8) / 7.0) ** 2 <= 1:
                cv.set(x, y, c[0] if x + y < hx + hy - 12 else c[1] if (x + y) % 5 == 0 else c[0])
    cv.rect(int(hx + 1), int(hy - 9), int(hx + 15), int(hy - 8), c[1]), cv.rect(int(hx - 11), int(hy - 9), int(hx), int(hy - 9), c[1])
    return sx - 5, sy


def snooze(cv, name, p, L, back):
    """A koala: big ears, a night cap. Its own move: it falls asleep on its feet."""
    nap = name.startswith("own")
    sx, sy = 31 + p["lean"], 38 + p["dy"]
    if back:
        return sx + 6, sy - 1
    F, sit = L.fur, p.get("sit")
    feet(cv, 23, 36, [F[1], F[2], F[2], F[3]], sit)
    base = 45 + p["dy"] * (0.5 if sit else 0.3)
    blob(cv, 30, base, 15, 15.5, F)
    blob(cv, 34 + p["lean"] * 0.3, base + 1, 9, 11, belly4(L.belly))
    hx, hy = 33 + p["lean"] * 1.3 + (3 if nap else 0), 23 + p["dy"] + (4 if nap else 0) + (1 if name == "own1" else 0)
    for ex, k in ((hx - 14, 1), (hx + 12, 0)):
        blob(cv, ex, hy - 6, 7.4, 7.0, F), blob(cv, ex + 0.5, hy - 5, 4.4, 4.2, belly4(L.belly))
    blob(cv, hx, hy, 13.5, 11.5, F)
    blob(cv, hx + 5, hy + 6, 6.5, 4.0, belly4(L.belly))
    blob(cv, hx + 5.5, hy + 1.0, 3.8, 5.2, [F[3], INK, INK, INK]), cv.rect(int(hx + 4), int(hy - 2), int(hx + 5), int(hy - 1), WHITE)
    smile(cv, hx + 4, hy + 8, p, L)
    eyes(cv, hx - 3, hy - 1, "closed" if nap else p["mood"], 14, F[2])
    c = L.extra                                                                 # the night cap, its tip hanging behind
    pts = curve((hx + 2, hy - 11), (hx - 8, hy - 23), (hx - 19, hy - 8 + (3 if nap else 0)), 12)
    for i, (x, y) in enumerate(pts):
        blob(cv, x, y, 7.6 - i * 0.48, 4.6 - i * 0.2, [c[0]] * 2 + [c[1]] * 2 if (i // 2) % 2 == 0 else [WHITE] * 2 + [F[0]] * 2)
    for x in range(int(hx - 8), int(hx + 9)):
        cv.rect(x, int(hy - 10 + abs(x - hx) * 0.12), x, int(hy - 8 + abs(x - hx) * 0.12), WHITE)
    blob(cv, pts[-1][0], pts[-1][1] + 2, 3.4, 3.4, [WHITE, WHITE, F[0], F[1]])
    return sx - 5, sy


def paddle(cv, name, p, L, back):
    """A platypus: a bill, a swimming cap; its own move: the flat tail goes up, and comes down everywhere."""
    sx, sy = 31 + p["lean"], 37 + p["dy"]
    if back:
        return sx + 6, sy - 1
    F, sit, o = L.fur, p.get("sit"), L.extra
    T = [F[1], F[2], F[2], F[3]]

    def tail(pts, r0, r1):
        limb(cv, pts, r0, T, r1)
        for i in range(2, len(pts) - 1, 2):                                      # its quilted pattern
            cv.set(int(pts[i][0]), int(pts[i][1]), F[0]), cv.set(int(pts[i][0]) - 1, int(pts[i][1]) + 2, F[3])
    if name in ("own0", "own1"):                                                # up behind, high over the head
        k = 3 if name == "own1" else 0
        tail(curve((20, 52), (-4, 42 - k), (13, 9 - k)), 4.4, 8.2)
    elif name == "big":
        tail(curve((26, 52), (42, 64), (64, 55)), 4.4, 7.0)
    else:
        tail(curve((20, 52), (10, 58), (5, 54 - (2 if name == "guard1" else 0))), 4.2, 6.0)
    feet(cv, 22, 36, [o[0], o[0], o[1], o[1]], sit, 7)
    base = 45 + p["dy"] * (0.5 if sit else 0.3)
    blob(cv, 30, base, 14.5, 15.5, F)
    blob(cv, 34 + p["lean"] * 0.3, base + 1, 8.6, 12, belly4(L.belly))
    hx, hy = 32 + p["lean"] * 1.3, 23 + p["dy"]
    blob(cv, hx, hy, 12.5, 11.5, F)
    yb = hy + 4
    if p.get("laugh") or p.get("tongue"):                                       # the bill
        blob(cv, hx + 11, yb + 4.2, 8.5, 2.8, [o[1]] * 4), blob(cv, hx + 11, yb + 2, 7.5, 1.6, [L.mouth] * 4)
    blob(cv, hx + 12, yb, 11.5, 3.6, [o[0], o[0], o[0], o[1]])
    cv.set(int(hx + 16), int(yb - 2), o[1]), cv.set(int(hx + 19), int(yb - 1), o[1])
    eyes(cv, hx + 1, hy - 3, p["mood"], 8, F[2])
    for y in range(int(hy - 13), int(hy - 5)):                                  # the cap
        for x in range(W):
            if ((x + 0.5 - hx) / 12.6) ** 2 + ((y + 0.5 - hy) / 12.4) ** 2 <= 1 and y < hy - 6 - (x - hx) * 0.12:
                k = L.glove
                cv.set(x, y, WHITE if abs(x - hx - 2) < 2 else k[0] if x < hx - 4 else k[1] if x < hx + 7 else k[2])
    return sx - 5, sy


def edna(cv, name, p, L, back):
    """An emu: legs, a feather duster, a neck. She pecks; for two, both wings go up."""
    sx, sy = 29 + p["lean"] * 0.6, 37 + p["dy"]
    if back:
        return sx + 6, sy - 1
    F, sit, o = L.fur, p.get("sit"), L.extra
    lg = [o[0], o[0], o[1], o[1]]
    if sit:
        limb(cv, [(30, 56), (45, 58)], 2, lg), limb(cv, [(26, 57), (41, 60)], 2, lg)
        blob(cv, 47, 56, 2.6, 5, lg), blob(cv, 43, 57, 2.6, 5, lg)
    else:
        limb(cv, [(33, 48), (36, 54), (34, 60)], 1.8, lg), blob(cv, 37, 60.4, 5, 1.8, lg)
        limb(cv, [(25, 48), (28, 54), (26, 60)], 1.8, lg), blob(cv, 29, 60.4, 5, 1.8, lg)
    base = 41 + p["dy"] * (0.9 if sit else 0.5)
    for i in range(9):                                                          # shaggy feathers, hanging
        a = i / 8.0
        limb(cv, [(14 + a * 26, base + 2), (10 + a * 28, base + 11 + (i % 2) * 2)], 3.4, F, 1.6)
    blob(cv, 27, base, 17, 11, F)
    for i in range(6):
        x = 14 + i * 5
        cv.rect(x, int(base - 2 + i % 2 * 5), x + 1, int(base + 1 + i % 2 * 5), F[3]), cv.set(x + 2, int(base + 2 + i % 2 * 5), F[0])
    hx, hy = 41 + p["lean"] * 1.5, 13 + p["dy"] * 1.2
    if name in ("blow", "big"):
        hx, hy = 45, 20
    neck = curve((35, base - 4), (30 + p["lean"], (base + hy) / 2), (hx - 2, hy + 1))
    nx, ny = neck[3]
    limb(cv, neck, 5.0, belly4(L.belly), 3.6)
    for i, (dx, dy) in enumerate(((-7, -5), (-5, -8), (-2, -10), (1, -9))):      # her hair
        limb(cv, [(hx - 1, hy - 3), (hx + dx, hy + dy)], 1.6, F, 1.2)
    blob(cv, hx, hy, 7.4, 6.6, [F[0], F[1], F[1], F[2]])
    lo = 3 if p.get("laugh") or p.get("tongue") else 1
    limb(cv, [(hx + 5, hy + 2), (hx + 12, hy + 2 + lo)], 1.8, [o[1]] * 4, 1.0)
    limb(cv, [(hx + 5, hy + 0.5), (hx + 14, hy + 1.5)], 2.6, [o[0], o[0], o[0], o[1]], 1.2)
    eyes(cv, hx, hy - 2, p["mood"], 5, F[2])
    for i in range(6):                                                          # pearls
        x, y = nx - 5 + i * 2.0, ny - 1 + math.sin(i / 5.0 * math.pi) * 3
        cv.rect(int(x), int(y), int(x) + 1, int(y) + 1, WHITE)
    return sx - 6, sy


def duchess(cv, name, p, L, back):
    """A cockatoo, and her crest: up means it, flat does not."""
    sx, sy = 30 + p["lean"], 37 + p["dy"]
    if back:
        return sx + 7, sy - 1
    F, sit, o = L.fur, p.get("sit"), L.extra
    lie = name in ("own0", "own1")
    limb(cv, [(20, 48), (9, 60 if not sit else 58)], 6, [F[1], F[2], F[2], F[3]], 3)
    feet(cv, 25, 37, [F[2], F[3], F[3], F[3]], sit, 5)
    base = 44 + p["dy"] * (0.6 if sit else 0.3)
    blob(cv, 30, base, 14, 16.5, F)
    blob(cv, 35 + p["lean"] * 0.3, base - 1, 8, 12, [F[0], F[0], F[0], F[1]])
    for i in range(3):
        cv.rect(32 + i * 3, int(base + 3 + i % 2 * 3), 33 + i * 3, int(base + 3 + i % 2 * 3), F[2])
    hx, hy = 33 + p["lean"] * 1.3, 23 + p["dy"]
    up = name in ("one", "blow", "big", "gloat0", "gloat1", "wind0", "wind1")
    droop = p["mood"] in ("dizzy", "tired")
    for i in range(5):                                                          # the crest
        if up:
            a = math.radians(68 + i * 22)
            bx, by, ln = hx - 2 - i * 1.4, hy - 8 + i * 0.8, 15 - i * 0.8
        elif lie or droop:
            a = math.radians(188 + i * 9)
            bx, by, ln = hx + 1 - i * 2.4, hy - 10.5 + i * 1.5, 12
        else:
            a = math.radians(112 + i * 17)
            bx, by, ln = hx - 2 - i * 1.5, hy - 8 + i * 1.0, 11
        limb(cv, curve((bx, by), (bx + math.cos(a) * ln * 0.6, by - math.sin(a) * ln * 0.6),
                       (bx + math.cos(a - 0.35) * ln, by - math.sin(a - 0.35) * ln), 5), 2.4, [o[0], o[0], o[0], o[1]], 1.5)
    blob(cv, hx, hy, 12, 11.5, F)
    blob(cv, hx - 1, hy + 4.5, 3.2, 2.2, [L.belly[1]] * 4)                      # a blush
    B = [F[3], F[3], L.out, L.out]
    if p.get("laugh") or p.get("tongue"):
        blob(cv, hx + 11, hy + 7.5, 4, 2.6, B), cv.rect(int(hx + 9), int(hy + 5), int(hx + 13), int(hy + 6), L.mouth)
    limb(cv, curve((hx + 9, hy + 1), (hx + 19, hy + 0), (hx + 15.5, hy + 8), 6), 3.8, [F[2], F[3], F[3], L.out], 1.4)
    eyes(cv, hx + 1, hy - 3, p["mood"] if not lie else "mean", 7, F[2])
    return sx - 6, sy


def bristle(cv, name, p, L, back):
    """An echidna: quills. Its own move: a ball of them."""
    sx, sy = 32 + p["lean"], 39 + p["dy"]
    F, sit, q = L.fur, p.get("sit"), L.belly
    curl = name in ("own0", "own1")
    if back:
        return None if curl else (sx + 6, sy - 1)

    def quills(cx, cy, rx, ry, a0, a1, n, ln):
        for ring in range(2):
            for i in range(n + ring):
                a = math.radians(a0 + (a1 - a0) * (i + 0.5 * ring) / (n - 1.0 + ring))
                c, s = math.cos(a), -math.sin(a)
                l2 = ln * (1 - ring * 0.45)
                x0, y0 = cx + c * rx * 0.55, cy + s * ry * 0.55
                x1, y1 = cx + c * (rx + l2), cy + s * (ry + l2)
                for t in range(26):
                    k = t / 25.0
                    x, y, w = x0 + (x1 - x0) * k, y0 + (y1 - y0) * k, 2.3 * (1 - k) + 0.5
                    col = q[0] if k > 0.72 else q[1] if k > 0.5 else F[3]
                    for d in (-1, 0, 1):
                        if abs(d) <= w:
                            cv.set(int(round(x - s * d)), int(round(y + c * d)), col)
    if curl:
        k = 1 if name == "own1" else 0
        blob(cv, 34, 44, 16, 15.5, F)
        quills(34, 44, 14, 13.5, 0 + k * 9, 360 + k * 9, 17, 8)
        blob(cv, 35, 45, 8, 7.6, F)
        quills(34, 44, 5, 5, 20 + k * 12, 380 + k * 12, 9, 5)
        eyes(cv, 34, 44, "mean", 7, F[2])
        return None
    feet(cv, 23, 37, [F[1], F[2], F[2], F[3]], sit)
    base = 45 + p["dy"] * (0.5 if sit else 0.3)
    up = 4 if name in ("one", "two", "blow", "wind0", "wind1") else 0
    quills(27 + p["lean"] * 0.4, base - 5, 14, 17, 78, 232, 10, 8 + up)
    blob(cv, 31, base, 14.5, 15, F)
    blob(cv, 36 + p["lean"] * 0.3, base + 2, 8, 11, belly4(q))
    hx, hy = 34 + p["lean"] * 1.3, 25 + p["dy"]
    quills(hx - 2, hy, 8, 8, 70, 190, 6, 7 + up)
    blob(cv, hx, hy, 11, 10, F)
    limb(cv, [(hx + 6, hy + 3), (hx + 14, hy + 4), (hx + 20, hy + (2 if p.get("laugh") else 5))], 4.0, [F[0], F[0], F[1], F[2]], 2.2)
    blob(cv, hx + 21, hy + (1 if p.get("laugh") else 4), 2.2, 2.0, [F[3], INK, INK, INK])
    if p.get("tongue"):
        limb(cv, curve((hx + 18, hy + 8), (hx + 22, hy + 10), (hx + 20, hy + 15), 5), 1.2, [L.mouth] * 4)
    eyes(cv, hx + 1, hy - 3, p["mood"], 8, F[2])
    return sx - 5, sy


def frillo(cv, name, p, L, back):
    """A frilled lizard: thin, on its toes; the frill opens for three."""
    sx, sy = 31 + p["lean"], 36 + p["dy"]
    if back:
        return sx + 5, sy - 1
    F, sit, o = L.fur, p.get("sit"), L.extra
    if name in ("own0", "own1"):                                                # its own move: the tail, a whip
        limb(cv, curve((24, 52), (0, 56), (7 if name == "own0" else 11, 14)), 5, F, 2.2)
    elif name == "big":
        limb(cv, curve((26, 54), (44, 66), (69, 50)), 5, F, 2.4)
    else:
        limb(cv, curve((24, 52), (12, 62), (2, 52 + (2 if name == "guard1" else 0))), 5, F, 1.8)
    if sit:
        feet(cv, 24, 35, F, 1)
    else:
        limb(cv, [(33, 50), (39, 55), (37, 60)], 3, [F[1], F[2], F[2], F[3]]), blob(cv, 41, 60.2, 6, 2.0, [F[2]] * 4)
        limb(cv, [(26, 50), (31, 55), (29, 60)], 3.4, F), blob(cv, 33, 60.2, 6, 2.0, F)
    base = 45 + p["dy"] * (0.6 if sit else 0.3)
    hx, hy = 34 + p["lean"] * 1.4, 21 + p["dy"]
    r = {"two": 20, "gloat0": 19, "gloat1": 18, "own0": 11, "own1": 12, "wind0": 14, "wind1": 14}.get(name, 9)
    if r > 10:                                                                  # the frill, open
        for y in range(H):
            for x in range(W):
                X, Y = x + 0.5 - (hx - 3), y + 0.5 - (hy + 3)
                d, a = math.hypot(X, Y), math.degrees(math.atan2(-Y, X)) % 360
                R = r * (0.93 + 0.07 * math.cos(math.radians(a * 10)))
                if d < R and not (r > 16 and 262 < a < 300):
                    ray = int(a / 18) % 2
                    cv.set(x, y, o[1] if d > R - 2 or (ray and d > r * 0.55) else o[0] if d > r * 0.4 else L.belly[1])
    else:
        blob(cv, hx - 5, hy + 9, 8, 7, [o[0], o[0], o[1], o[1]])
    limb(cv, [(29, base + 1), (31 + p["lean"] * 0.8, base - 11)], 10, F, 8.5)
    limb(cv, [(34, base + 2), (36 + p["lean"] * 0.8, base - 9)], 5.5, belly4(L.belly), 4.5)
    limb(cv, [(31 + p["lean"] * 0.8, base - 10), (hx - 1, hy + 3)], 5.5, F, 5)
    blob(cv, hx, hy, 10.5, 9, F)
    if p.get("laugh") or p.get("tongue"):
        limb(cv, [(hx + 5, hy + 6), (hx + 15, hy + 8)], 2.6, F, 2.0), limb(cv, [(hx + 6, hy + 4), (hx + 15, hy + 5)], 1.4, [L.mouth] * 4)
    limb(cv, [(hx + 4, hy + 2), (hx + 16, hy + 2.5)], 4.4, F, 3.4)
    cv.set(int(hx + 17), int(hy), INK)
    if not (p.get("laugh") or p.get("tongue")):
        cv.rect(int(hx + 7), int(hy + 5), int(hx + 18), int(hy + 5), F[3])
    eyes(cv, hx + 1, hy - 4, p["mood"], 7, F[2])
    return sx - 4, sy


def roo_body(cv, L, base, lean, tail_to, big, sit, foot_x=0, lift=0):
    """what the hero and the champion share: the tail, the thighs, the long feet, the trunk"""
    F = L.fur
    D = [F[1], F[2], F[2], F[3]]
    limb(cv, curve((22, base + 5), tail_to[0], tail_to[1]), 6.2 + big, F, 2.6)
    if sit:
        limb(cv, [(30, 56), (47, 58)], 3.6, D), blob(cv, 50, 53, 3.4, 7.5, D)
        limb(cv, [(26, 57), (42, 60)], 3.8, F), blob(cv, 45, 54, 3.6, 7.8, F)
    else:
        limb(cv, [(33 + foot_x, base + 7), (31 + foot_x, FOOT - 4 - lift)], 4, D)
        limb(cv, [(30 + foot_x, FOOT - 2.6 - lift), (46 + foot_x, FOOT - 2.2 - lift)], 2.7, D, 2.2)
    limb(cv, [(28, base + 2), (32 + lean, base - 13)], 12.0 + big, F, 9.0 + big)
    if not sit:
        limb(cv, [(26 + foot_x, base + 6), (24 + foot_x, FOOT - 4 - lift)], 4.4, F)
        limb(cv, [(23 + foot_x, FOOT - 2.6 - lift), (40 + foot_x, FOOT - 2.2 - lift)], 2.8, F, 2.3)
        blob(cv, 26 + foot_x * 0.5, base + 5, 9.4 + big, 9.2, F)


def roo_head(cv, L, hx, hy, mood, p, ears=0):
    F = L.fur
    for ex, dx in ((hx + 3, 4), (hx - 4, -3)):                                  # the ears
        x1, y1 = ex + dx - ears, hy - 18.5 + abs(ears) * 0.8
        limb(cv, [(ex, hy - 6), ((ex + x1) / 2 + (1 if dx > 0 else -1), (hy - 6 + y1) / 2), (x1, y1)], 4.0, F, 2.6)
        limb(cv, [(ex + 1, hy - 9), (x1 + 0.6, y1 + 2)], 1.6, [L.belly[1]] * 4, 1.0)
    blob(cv, hx, hy, 10.5, 9.5, F)
    limb(cv, [(hx + 3, hy + 3.5), (hx + 13, hy + 4.5)], 5.6, [F[0], F[0], F[1], F[2]], 4.4)
    limb(cv, [(hx + 5, hy + 6.8), (hx + 12, hy + 7.0)], 2.6, belly4(L.belly))
    blob(cv, hx + 16, hy + 2, 3.0, 2.4, [F[3], INK, INK, INK]), cv.set(int(hx + 15), int(hy + 1), WHITE)
    smile(cv, hx + 9, hy + 8, p, L)
    eyes(cv, hx + 1, hy - 3, mood, 7, F[2])


def boomer(cv, name, p, L, back):
    """The champion: an old red kangaroo with a moustache and a belt."""
    sx, sy = 33 + p["lean"], 36 + p["dy"]
    if back:
        return sx + 7, sy - 1
    F, sit, o = L.fur, p.get("sit"), L.extra
    if name in ("own0", "own1"):
        tail = ((-2, 50), (9 if name == "own0" else 13, 12))
    elif name == "big":
        tail = ((44, 72), (69, 50))
    else:
        tail = ((8, 60), (3, 58))
    base = 45 + p["dy"] * (0.7 if sit else 0.3)
    roo_body(cv, L, base, p["lean"], tail, 1.6, sit)
    limb(cv, [(35, base + 1), (38 + p["lean"], base - 11)], 6.5, belly4(L.belly), 6)
    for x in range(17, 46):                                                     # the belt
        y = int(base + 4 + (x - 31) ** 2 * -0.012)
        for d in range(4):
            if cv.get(x, y + d) is not None:
                cv.set(x, y + d, L.glove[1] if 31 <= x <= 40 else o[1])
    blob(cv, 36, base + 5, 4.6, 4.2, ramp4(L.glove))
    hx, hy = 36 + p["lean"] * 1.3, 21 + p["dy"]
    roo_head(cv, L, hx, hy, p["mood"], p, 3)
    for s in (0, 1):                                                            # eyebrows, the moustache
        cv.rect(int(hx - 2 + s * 7), int(hy - 7), int(hx + 2 + s * 7), int(hy - 6), o[0])
    limb(cv, curve((hx + 14, hy + 5), (hx + 8, hy + 5), (hx + 4, hy + 11), 6), 2.4, [o[0], o[0], o[0], o[1]], 1.4)
    limb(cv, curve((hx + 14, hy + 5), (hx + 18, hy + 6), (hx + 18, hy + 11), 5), 2.0, [o[0], o[0], o[1], o[1]], 1.2)
    return sx - 6, sy


ANIMALS = {"dusty": dusty, "snooze": snooze, "paddle": paddle, "edna": edna, "duchess": duchess, "bristle": bristle, "frillo": frillo,
           "boomer": boomer}


def rival(kind, name):
    L, p = LOOKS[kind], dict(POSES[name])
    LOOKS_OUT[0] = L.out
    if kind == "duchess" and name.startswith("own"):                            # the feint: the pose of "one", the crest flat
        p = dict(POSES["one"], lean=-4 + (name == "own1"))
    if kind in ("paddle", "frillo", "boomer") and name == "big":                # the sweep: turned away, gloves off the ground
        p.update(lean=-6, n=(-14, -4), f=(8, -14))
    cv = hs.Canvas(W, H)
    draw = ANIMALS[kind]
    far, body = hs.Canvas(W, H), hs.Canvas(W, H)
    ramp = [L.fur[1], L.fur[2], L.fur[2], L.fur[3]]
    s = draw(None, name, p, L, 1)
    big = p.get("big", 0)
    if s:
        gx, gy = 31 + p["lean"] + p["f"][0], 38 + p["dy"] + p["f"][1]
        gx, gy = min(gx, W - 9), max(8, min(gy, FOOT - 6))
        arm(far, s[0], s[1], gx, gy, ramp)
    draw_far_first = name in ("one", "two", "gloat0", "gloat1", "dizzy", "wind0", "wind1", "down", "blow") or (kind == "duchess" and p["mood"] == "mean" and name.startswith("own"))
    s2 = draw(body, name, p, L, 0)
    body.outline(L.out), far.outline(L.out)
    if s and draw_far_first:
        cv.paste(far, 0, 0), glove(cv, gx, gy, s[0], s[1], L.glove)
    cv.paste(body, 0, 0)
    if s and not draw_far_first:
        cv.paste(far, 0, 0), glove(cv, gx, gy, s[0], s[1], L.glove, big if name == "big" else 0)
    if s2:
        gx, gy = 31 + p["lean"] + p["n"][0], 38 + p["dy"] + p["n"][1]
        gx, gy = max(9, min(gx, W - 10)), max(8, min(gy, FOOT - 6))
        near = hs.Canvas(W, H)
        arm(near, s2[0], s2[1], gx, gy, L.fur, 3.4)
        near.outline(L.out)
        cv.paste(near, 0, 0)
        # the shoulder melts into the body: no outline across it
        hs.ellipse(cv, s2[0], s2[1], 3.2, 3.2, L.fur)
        glove(cv, gx, gy, s2[0], s2[1], L.glove, big)
    return cv


# ---- the hero: a kangaroo, her joey in the pouch ---------------------------------------------------------------------------------------
HERO = {
    "idle0": dict(),
    "idle1": dict(dy=1),
    "crouch": dict(lean=2, dy=6, n=(9, 4), f=(17, -2), mood="mean"),
    "air": dict(lean=-2, dy=-1, lift=6, n=(10, 5), f=(17, -2), mood="wide", tail=((6, 42), (3, 34)), ears=4),
    "jab0": dict(lean=-2, dy=1, n=(-10, 0), f=(17, -6), mood="mean"),
    "jab1": dict(lean=6, dy=1, n=(29, -5), f=(8, 3), mood="mean", big=1, ears=3),
    "tuck": dict(lean=3, dy=-1, lift=7, n=(6, 8), f=(15, 3), mood="mean", tail=((4, 42), (2, 30)), ears=5, fx=3),
    "kick": dict(kick=1, mood="mean"),
    "bounce": dict(lean=-6, dy=0, n=(-11, -14), f=(14, -17), mood="wide", tongue=0, laugh=1, ears=-3),
    "dizzy0": dict(lean=-5, dy=3, n=(-12, 8), f=(16, 5), mood="dizzy", tongue=1, ears=6, joey=0),
    "dizzy1": dict(lean=1, dy=3, n=(-9, 10), f=(18, 7), mood="dizzy", tongue=1, ears=2, joey=0),
    "down": dict(lean=-4, dy=11, sit=1, n=(-12, 12), f=(16, 9), mood="dizzy", tongue=1, ears=7, joey=0),
    "cheer0": dict(lean=0, dy=0, n=(-10, -18), f=(14, -19), mood="happy", laugh=1),
    "cheer1": dict(lean=0, dy=-1, lift=3, n=(-11, -20), f=(15, -21), mood="happy", laugh=1),
}


def joey(dst, L, x, y, happy):
    """the coach, with an outline of its own: it sits before a coat of its colour"""
    F = [L.fur[0], L.fur[0], L.fur[1], L.fur[2]]
    cv = hs.Canvas(W, H)
    for dx in (-3, 2):
        limb(cv, [(x + dx, y - 3), (x + dx + (-1 if dx < 0 else 1.5), y - 9)], 1.7, F, 1.2)
    blob(cv, x, y, 5.2, 4.6, F)
    blob(cv, x + 4, y + 1.4, 2.6, 2.0, [F[0], F[0], F[0], F[1]]), cv.rect(int(x + 6), int(y), int(x + 6), int(y + 1), INK)
    for ex in (int(x), int(x + 3)):
        cv.rect(ex, int(y - 2), ex, int(y - 1 if not happy else y - 2), INK)
    cv.outline(L.fur[3])
    dst.paste(cv, 0, 0)


def hero(name):
    L = LOOKS["roo"]
    LOOKS_OUT[0] = L.out
    p = dict(lean=0, dy=0, lift=0, n=(15, -5), f=(21, -10), mood="calm", tail=((8, 60), (3, 59)), ears=0, joey=1, fx=0)
    p.update(HERO[name])
    F = L.fur
    cv, body, far = hs.Canvas(W, H), hs.Canvas(W, H), hs.Canvas(W, H)
    if p.get("kick"):                                                           # lying in the air, two big soles first
        limb(body, curve((22, 42), (10, 48), (3, 60)), 6, F, 2.6)
        D = [F[1], F[2], F[2], F[3]]
        limb(body, curve((30, 38), (42, 26), (52, 27), 6), 4.6, D, 3.0), limb(body, [(55, 20), (54, 33)], 3.4, D, 3.0)
        blob(body, 56.5, 20, 2.2, 3, belly4(L.belly)), blob(body, 56, 31, 1.8, 3.4, belly4(L.belly))
        limb(body, [(27, 42), (20, 28)], 11, F, 9)
        blob(body, 31, 43, 9.4, 7.6, F), limb(body, curve((34, 43), (46, 38), (58, 42), 6), 5.4, F, 3.6)
        limb(body, [(62, 34), (61, 49)], 4.2, F, 3.6)
        blob(body, 64, 34.5, 2.6, 3.4, belly4(L.belly)), blob(body, 63.4, 46.5, 2.2, 4.4, belly4(L.belly))
        blob(body, 28, 34, 6.5, 7, belly4(L.belly))
        roo_head(body, L, 21, 18, "mean", {"laugh": 1}, 8)
        scarf(body, 21, 28, L, 6)
        joey(body, L, 33, 32, 1)
        body.outline(L.out)
        arm(far, 24, 27, 36, 19, F), far.outline(L.out)
        cv.paste(far, 0, 0), glove(cv, 38, 17, 24, 27, L.glove), cv.paste(body, 0, 0)
        near = hs.Canvas(W, H)
        arm(near, 17, 29, 10, 38, F, 3.4), near.outline(L.out)
        cv.paste(near, 0, 0), hs.ellipse(cv, 17, 29, 3.2, 3.2, F), glove(cv, 9, 38, 17, 29, L.glove)
        return cv
    base = 46 + (p["dy"] * (0.7 if p.get("sit") else 0.5) if p["dy"] > 0 else p["dy"] - p["lift"] * 0.3)
    roo_body(body, L, base, p["lean"], p["tail"], 0, p.get("sit"), p["fx"], p["lift"])
    limb(body, [(35, base + 1), (37 + p["lean"], base - 12)], 5.5, belly4(L.belly), 5)
    px, py = 37 + p["lean"] * 0.3, base + 3
    if p["joey"]:
        joey(body, L, px + 1, py - 6, p["mood"] == "happy")
    else:
        for dx in (-2, 3):                                                      # hidden: only its ears
            limb(body, [(px + dx, py - 3), (px + dx + (1 if dx > 0 else -1), py - 8)], 1.7, F, 1.2)
    blob(body, px, py + 1, 7.4, 6.4, belly4(L.belly))                           # the pouch, its hem
    for x in range(int(px - 7), int(px + 8)):
        y = int(py - 3 + ((x - px) / 7.0) ** 2 * -1.5 + 1)
        if body.get(x, y) is not None:
            body.set(x, y, F[2]), body.set(x, y + 1, L.belly[0])
    hx, hy = 35 + p["lean"] * 1.3, base - 25 + (2 if p["dy"] > 0 else 0)
    roo_head(body, L, hx, hy, p["mood"], p, p["ears"])
    scarf(body, 33 + p["lean"], base - 14, L, p["ears"])
    body.outline(L.out)
    sx, sy = 33 + p["lean"], base - 9
    s, s2 = (sx + 7, sy - 1), (sx - 5, sy + 1)
    fx, fy = min(sx + p["f"][0], W - 9), max(8, min(sy + p["f"][1], FOOT - 6))
    nx, ny = max(9, min(sx + p["n"][0], W - 10)), max(8, min(sy + p["n"][1], FOOT - 6))
    arm(far, s[0], s[1], fx, fy, [F[1], F[2], F[2], F[3]]), far.outline(L.out)
    cv.paste(far, 0, 0), glove(cv, fx, fy, s[0], s[1], L.glove)
    cv.paste(body, 0, 0)
    near = hs.Canvas(W, H)
    arm(near, s2[0], s2[1], nx, ny, F, 3.4), near.outline(L.out)
    cv.paste(near, 0, 0), hs.ellipse(cv, s2[0], s2[1], 3.2, 3.2, F)
    glove(cv, nx, ny, s2[0], s2[1], L.glove, p.get("big", 0))
    return cv


def scarf(cv, x, y, L, fly):
    """a red neckerchief, its two ends behind"""
    R = ramp4(RED)
    limb(cv, [(x - 8, y + 1), (x + 8, y + 1)], 2.6, R)
    limb(cv, [(x - 8, y + 1), (x - 14, y + 3 - fly * 0.6)], 2.2, R, 1.6), limb(cv, [(x - 8, y + 1), (x - 12, y + 7 - fly * 0.8)], 1.9, R, 1.4)


def sheet(k=3):
    """every frame, for the eyes (make_art.py --preview)"""
    from PIL import Image
    cols = max(len(HERO_FRAMES), len(RIVAL_FRAMES))
    im = Image.new("RGB", (cols * W, (len(RIVALS) + 1) * H), (120, 150, 176))
    for r, kind in enumerate(["roo"] + RIVALS):
        for c, n in enumerate(HERO_FRAMES if kind == "roo" else RIVAL_FRAMES):
            f = (hero(n) if kind == "roo" else rival(kind, n)).image()
            m = f.convert("RGB").point(lambda v: v)
            mask = Image.new("1", f.size)
            mp, fp = mask.load(), f.load()
            for y in range(H):
                for x in range(W):
                    mp[x, y] = fp[x, y] != hs.MAGENTA
            im.paste(m, (c * W, r * H), mask)
    return im.resize((im.width * k, im.height * k), Image.NEAREST)


if __name__ == "__main__":
    sheet(int(sys.argv[2]) if len(sys.argv) > 2 else 3).save(sys.argv[1])
