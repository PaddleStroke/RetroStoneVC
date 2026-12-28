"""Tapir Trail art: the lands of worlds 2 to 5: their ground, their hills, what lives and stands in them.
MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.

The names, sizes, counts and palettes here are a contract with the code (draw.c): what a picture shows may change, these may not.
THEMES: all of them, world 1's first (art_land.py). SET[t]: the ground a theme uses (one a world). HILL[t]: its pair of hill pictures.
A palette X of a theme colours the tiles of its world that world 1 does not have (water, day and moon leaves, ice, rising air).

Each world is drawn in a file of its own, art_w2.py .. art_w5.py; what one of them does not give yet is a stand-in from here. It may give:
  LAND, SKY, FAR, MID, EXTRA   lists of three, for its three themes, each like art_land's (EXTRA: 15 colours, the places as in X below)
  NIGHT                        {theme name: dict(land, extra, sky (four colours, no hex), far, mid)}
  PAL                          the 15 colours of its sprites ("w2" .. "w5")
  ground()                     its ground's tiles: (names, tiles), the names of art_land.tiles()
  extras()                     its extra tiles: names and sizes as in extras() below
  hills(kind)                  -> (far, mid)
  DRAW                         {sprite name: f(frame) -> Canvas}, the sizes of SPRITES below"""
import art_land as land
import art_w2
import art_w3
import art_w4
import art_w5
import house_style as hs
from art_heroes import PALS as HP
from art_props import PALS as GP

Canvas = hs.Canvas
pal, rgb = land.pal, land.rgb

THEMES = land.THEMES + ["river", "grotto", "lake", "forest", "hollow", "clearing", "snow", "icecave", "summit", "roots", "crown", "storm"]
SET = [0] * 5 + [1] * 3 + [2] * 3 + [3] * 3 + [4] * 3
HILLS = land.THEMES[:4] + ["river", "grotto", "forest", "hollow", "snow", "icecave", "roots", "crown"]
HILL = [0, 1, 2, 3, 0, 4, 5, 4, 6, 7, 6, 8, 9, 8, 10, 11, 11]

# ---- palettes -------------------------------------------------------------------------------------------------------------------------
LAND = land.LAND + [land.LAND[i] for i in (0, 2, 4, 1, 2, 1, 3, 2, 3, 2, 1, 4)]
SKY = land.SKY + [land.SKY[i] for i in (0, 2, 4, 1, 2, 1, 3, 2, 3, 2, 1, 4)]
FAR = land.FAR + [land.FAR[i] for i in (0, 2, 4, 1, 2, 1, 3, 2, 3, 2, 1, 4)]
MID = land.MID + [land.MID[i] for i in (0, 2, 4, 1, 2, 1, 3, 2, 3, 2, 1, 4)]
# the extra tiles of a world, by theme: 15 colours. 1 outline, 2 white, 3-6 (light to dark) water / day leaf / ice / air, 7-10 moon leaf, 11 pale outline
OWN = [None, art_w2, art_w3, art_w4, art_w5]
X = pal(0x182848, 0xffffff, 0xb0f0ff, 0x60c8f0, 0x3090d8, 0x2060a8, 0xe8dcff, 0xa898f0, 0x7060c8, 0x483c90, 0x8890a8)
EXTRA = [X] * len(THEMES)
for k_ in range(1, 5):
    for i_ in range(3):
        for name_, all_ in (("LAND", LAND), ("SKY", SKY), ("FAR", FAR), ("MID", MID), ("EXTRA", EXTRA)):
            if hasattr(OWN[k_], name_):
                all_[2 + 3 * k_ + i_] = getattr(OWN[k_], name_)[i_]


def night(c):
    """a colour by moonlight"""
    r, g, b = c
    return (int(r * 0.34 + 10), int(g * 0.38 + 16), min(255, int(b * 0.50 + (r + g) * 0.08 + 38)))


# by night (world 3's themes are seen so; where nothing better is given, the colours of the day by moonlight)
NIGHT = dict(getattr(art_w3, "NIGHT", {}))                                            # theme name -> dict(land=, extra=, sky=, far=, mid=)


def night_of(i):
    n = NIGHT.get(THEMES[i], {})
    t = lambda p: [night(c) for c in p]
    return dict(land=n.get("land", t(LAND[i])), extra=n.get("extra", EXTRA[i]), sky=n.get("sky", [night(rgb(v)) for v in SKY[i]]),
                far=n.get("far", tuple(t(p) for p in FAR[i])), mid=n.get("mid", tuple(t(p) for p in MID[i])))


# the sprites' own palette of each world (15 colours): its husks, its boss, its things
HUSK = HP["husk"]
PALS = {"w%d" % (k + 1): list(getattr(OWN[k], "PAL", HUSK)) for k in range(1, 5)}
for i in range(len(LAND)):
    PALS["land%d" % i] = LAND[i]
for i in range(1, 5):
    PALS["x%d" % i] = EXTRA[SET.index(i)]


# ---- the ground ------------------------------------------------------------------------------------------------------------------------------
def ground(s):
    """the 86 tiles of world s + 1's ground: the names of art_land.tiles(), drawn with the palette of land.LAND[0]'s places"""
    return OWN[s].ground() if hasattr(OWN[s], "ground") else land.tiles()


def cut(cv):
    out = []
    for y in range(0, cv.h, 8):
        for x in range(0, cv.w, 8):
            t = Canvas(8, 8)
            for dy in range(8):
                for dx in range(8):
                    t.p[dy][dx] = cv.p[y + dy][x + dx]
            out.append(t)
    return out


def named(name, cv):
    """a picture -> its tiles, name0, name1 ... row by row"""
    return [("%s%d" % (name, i), t) for i, t in enumerate(cut(cv))]


def extras(s):
    """[(name, 8x8 canvas)] in the colours of EXTRA: at most 42 a world"""
    if s == 0:
        return []
    if hasattr(OWN[s], "extras"):
        return OWN[s].extras()
    out = []
    P = EXTRA[SET.index(s)]
    if s == 1:                                                  # the water's surface (two moments, 16 x 8), the water below it (16 x 16)
        for f in range(2):
            cv = Canvas(16, 8)
            for x in range(16):
                h = 2 + (1 if (x + f * 4) % 8 < 4 else 0)
                for y in range(h, 8):
                    cv.p[y][x] = P[1] if y == h else P[2] if y == h + 1 else P[3]
            out += named("surf%d_" % f, cv)
        cv = Canvas(16, 16)
        cv.rect(0, 0, 15, 15, P[4])
        out += named("water", cv)
    if s == 2:                                                  # what holds by day, by night: a leaf (32 x 8: end, middle, middle, end), a door; and their pale ghosts
        for k, c in (("day", P[2:6]), ("moon", P[6:10])):
            for ghost in (0, 1):
                cv = Canvas(32, 8)
                for x in range(32):
                    for y in range(6):
                        edge = y in (0, 5) or x in (0, 31)
                        cv.p[y][x] = (P[10] if edge and (x + y) % 2 else None) if ghost else P[0] if edge else c[min(3, y - 1)]
                out += named("%sleaf%d_" % (k, ghost), cv)
                cv = Canvas(16, 16)
                for x in range(16):
                    for y in range(16):
                        edge = x in (0, 15)
                        cv.p[y][x] = (P[10] if edge and y % 2 else None) if ghost else P[0] if edge else c[min(3, x // 4)]
                out += named("%sdoor%d_" % (k, ghost), cv)
    if s == 3:                                                  # an ice block, whole and half melted
        for f in range(2):
            cv = Canvas(16, 16)
            cv.rect(0, 0, 15, 15, P[2 + f])
            for i in range(16):
                cv.p[0][i] = P[1]
                cv.p[15][i] = cv.p[i][0] = cv.p[i][15] = P[0]
            out += named("ice%d_" % f, cv)
    if s == 4:                                                  # rising air: streaks, 16 x 32 (drawn two cells high, moving up)
        cv = Canvas(16, 32)
        for x, y, h in ((2, 3, 9), (7, 14, 11), (12, 24, 7), (10, 0, 5)):
            for k in range(h):
                cv.p[(y + k) % 32][x] = P[2] if k < 3 else P[3]
        out += named("air", cv)
    return out


# ---- the hills ---------------------------------------------------------------------------------------------------------------------------------------
def hills(kind, i):
    """-> (far 512 x 160, in the places of FAR[0][0]; mid 512 x 144, in MID[0][0]); at most 440 and 500 different tiles"""
    own = OWN[1 + i // 2]
    if hasattr(own, "hills"):
        return own.hills(kind)
    return land.hills({"river": "meadow", "grotto": "burrow", "forest": "orchard", "hollow": "orchard", "snow": "ridge", "icecave": "burrow",
                       "roots": "burrow", "crown": "ridge"}[kind], 40 + i)


def layers():
    out = []
    for i, k in enumerate(HILLS[4:]):
        far, mid = hills(k, i)
        out += [("far_%s" % k, far, "far"), ("mid_%s" % k, mid, "mid")]
    return out


# ---- sprites ---------------------------------------------------------------------------------------------------------------------------------------------
def todo(w, h, p, f=0):
    """a stand-in: a box with a number of dots"""
    P = PALS[p] if p in PALS else (HP.get(p) or GP.get(p))
    cv = Canvas(w, h)
    cv.rect(2, 2, w - 3, h - 2, P[2])
    cv.outline(P[0])
    for i in range(f + 1):
        cv.set(3 + i * 2 % (w - 5), 3, P[1])
    return cv


SPRITES = [                                                     # name, frames, w, h, palette
    ("hero_swim", 4, 32, 32, "hero"),                           # swims to the right, its snout up like a snorkel
    ("vine", 2, 16, 8, "grow"), ("vinetip", 2, 16, 16, "grow"), ("vinepod", 1, 24, 24, "grow"), ("vineseed", 1, 16, 16, "grow"),
    # world 2: the skipper; the caltrop; the spring (0 its stopper up, 1 pressed down); a lily pad; bubbles; the boss: swims (2), lies on its back (2), hit; in flower
    ("skipper", 4, 24, 24, "w2"), ("caltrop", 2, 24, 24, "w2"), ("spring", 2, 32, 16, "w2"), ("lily", 1, 48, 16, "w2"), ("bubble", 2, 8, 8, "w2"),
    ("boss2", 5, 64, 48, "w2"), ("boss2_flower", 1, 64, 48, "w2"),
    # world 3: the bell (by day: hanging, swung; by night: hanging, swung); the moth (0, 1 a shut pod, 2, 3 its wings); a sleeper's z; the boss: shut, shivers, wings (2), dizzy on the ground, hit
    ("bell", 4, 24, 24, "w3"), ("moth", 4, 24, 24, "w3"), ("zzz", 2, 8, 8, "w3"), ("boss3", 6, 48, 48, "w3"), ("boss3_flower", 1, 48, 48, "w3"),
    # world 4: the cone (stands, tucks in, slides (2), dizzy); an icicle (whole, a shard); the boss: stands, tucks in, slides (2), dizzy, hit
    ("cone", 5, 24, 24, "w4"), ("icicle", 2, 16, 24, "w4"), ("boss4", 6, 48, 48, "w4"), ("boss4_flower", 1, 48, 48, "w4"),
    # world 5: the diver (hangs, shivers, swoops, climbs); the dust's billows; the last boss: asleep, awake, attacks, soft, hit; a root that comes out of the ground (its tip still, whole)
    ("diver", 4, 24, 24, "w5"), ("dust", 3, 64, 64, "w5"), ("boss5", 5, 64, 64, "w5"), ("boss5_flower", 1, 64, 64, "w5"), ("root", 2, 24, 48, "w5"),
]
DRAW = {}                                                       # name -> f(frame) -> Canvas
for k_ in range(1, 5):
    DRAW.update(getattr(OWN[k_], "DRAW", {}))


def sprites():
    return [(n, [DRAW[n](f) if n in DRAW else todo(w, h, p, f) for f in range(k)], p, "level") for n, k, w, h, p in SPRITES]
