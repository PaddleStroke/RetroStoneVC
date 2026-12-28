#!/usr/bin/env python3
"""Wingcase: the world. Reads data/<area>.map, puts the ground and the objects of the area's art module together, checks that everything
can be reached, and gives the tiles, the maps, the solid cells and the lists of plants, people and things.

    world.py [area] [--png FILE] [--swapped]     draws a whole area (and lists the problems); --swapped: with every swap done

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
"""
import argparse
import collections
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(HERE)
ROOT = os.path.abspath(os.path.join(GAME, "..", ".."))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, "tools"))
import art_world as aw  # noqa: E402
import art_people2 as ap  # noqa: E402
import art_wood  # noqa: E402
import art_stream  # noqa: E402
import art_heath  # noqa: E402
import art_town  # noqa: E402
import rsasset  # noqa: E402

# the plants (and places) insects sit on: the bits of a species' "plants" (nature.txt); where on the picture they sit (px)
_MEADOW = collections.OrderedDict([
    ("nettle_fly", (8, 5)), ("knapweed", (8, 4)), ("buddleia", (16, 8)), ("longgrass", (8, 7)), ("foamgrass", (8, 7)), ("clover", (8, 8)),
    ("hogweed", (8, 5)), ("trefoil", (8, 8)), ("thyme", (8, 8)), ("roses", (16, 10)), ("reeds", (8, 8)), ("lily", (8, 8)),
    ("bramble", (8, 14)), ("honeysuckle", (8, 14)), ("old_oak", (30, 78)), ("stone", (8, 6))])


class Area:
    def __init__(self, name, art, plants, lift, far=(), walk=(), clear=()):
        self.name, self.art, self.plants, self.lift, self.far, self.walk = name, art, plants, lift, set(far), set(walk)
        self.objs = dict(art.OBJECTS)
        self.clear = set(clear)


PHASES = {"all": 3, "day": 1, "night": 2}
DIRS = {"down": 0, "up": 1, "left": 2, "right": 3}


def foamgrass():
    """long grass with the froghopper nymphs' "cuckoo spit" on its stems"""
    cv = aw.longgrass()
    W, S = aw.PA["W"], aw.PA["w"]
    for x, y in ((4, 9), (5, 9), (4, 10), (5, 10), (6, 10), (5, 8), (11, 11), (12, 11), (11, 12), (12, 12)):
        cv.set(x, y, W)
    for x, y in ((6, 11), (4, 11), (5, 11), (12, 13), (11, 13)):
        cv.set(x, y, S)
    return cv


AREAS = collections.OrderedDict()
for _n, _art, _lift, _far in (
        ("meadow", aw, {}, ("lily", "reeds")), ("wood", art_wood, {"leafheap": "leafheap_up"}, ("puddle",)),
        ("stream", art_stream, {"waterweed": ""}, ("waterweed", "eddy", "wetstone", "rushes", "iris")),
        ("heath", art_heath, {"burrow": "burrow_stem"}, ()),
        ("town", art_town, {"flowerpot": "flowerpot_up", "bookcrate": "bookcrate_up"}, ())):
    _pl = _MEADOW if _n == "meadow" else collections.OrderedDict((k, v) for k, v in _art.PERCH.items() if k not in ("sallow", "antpit"))
    AREAS[_n] = Area(_n, _art, _pl, _lift, _far, getattr(_art, "WALK", None) or ("pier_v",))
AREAS["meadow"].objs["foamgrass"] = aw.Obj(1, 1, "a", ["."], ["^"], foamgrass)
# all plants of all areas, in the order of their bits
PLANTS = collections.OrderedDict((k, v) for ar in AREAS.values() for k, v in ar.plants.items())
PLANT_AREA = {k: n for n, ar in AREAS.items() for k in ar.plants}
WATERY = {"reeds", "rushes", "iris", "waterweed", "eddy", "wetstone", "lily", "stepstone"}
FREE = ("grass", "sand", "lawn")


class World:
    def __init__(self, area):
        self.area = area if isinstance(area, Area) else AREAS[area]
        self.obj = self.area.objs
        path = os.path.join(GAME, "data", self.area.name + ".map")
        self.zones, self.objs, self.npcs, self.young, self.things, self.doors, self.exits = {}, [], [], [], [], [], []
        self.gates, self.swaps = [], []
        self.start = self.camp = self.title = None
        self.keep = set()                                        # nothing grows by chance where people stand or doors open
        for line in open(path):
            t = line.split("#")[0].split()
            if t and t[0] in ("npc", "sign", "thing", "door", "exit", "start", "camp", "gate", "young"):
                q = [int(v) for v in t if v.isdigit()]
                self.keep.update(zip(q[0::2], q[1::2]))
                if t[0] == "npc":
                    self.keep.update({(q[0], q[1] - 1), (q[0], q[1] + 1), (q[0] - 1, q[1]), (q[0] + 1, q[1])})
        lines = [(ln, line) for ln, line in enumerate(open(path), 1)]
        rank = {"trees": 1, "patch": 2}                         # what grows by chance goes round what was placed by hand
        for ln, line in sorted(lines, key=lambda q: rank.get((q[1].split() or [""])[0], 0)):
            t = line.split("#")[0].split()
            if t:
                try:
                    getattr(self, "c_" + t[0])(*t[1:])
                except Exception as e:
                    raise SystemExit("%s:%d: %s (%s)" % (path, ln, line.strip(), e))

    gap = {(48, 2)}

    # ---- orders
    def c_gap(self, *pts):
        """the border leaves these places free (even cells)"""
        self.gap = {tuple(map(int, p.split(","))) for p in pts}

    def c_size(self, w, h):
        self.w, self.h = int(w), int(h)
        self.ground = [["void"] * self.w for _ in range(self.h)]
        self.occ = [[None] * self.w for _ in range(self.h)]

    def c_zone(self, name, x, y, w, h):
        self.zones[name] = tuple(map(int, (x, y, w, h)))
        if name == "outside":
            self.fill("grass", int(x), int(y), int(x) + int(w) - 1, int(y) + int(h) - 1)

    def fill(self, k, x0, y0, x1, y1):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                if 0 <= x < self.w and 0 <= y < self.h:
                    self.ground[y][x] = k

    def c_rect(self, k, x0, y0, x1, y1):
        self.fill(k, int(x0), int(y0), int(x1), int(y1))

    def c_blob(self, k, cx, cy, rx, ry, seed):
        import math
        r = random.Random(int(seed))
        cx, cy, rx, ry = map(float, (cx, cy, rx, ry))
        p = [r.uniform(0, 6.3) for _ in range(3)]
        for y in range(self.h):
            for x in range(self.w):
                dx, dy = (x + .5 - cx) / rx, (y + .5 - cy) / ry
                a = math.atan2(dy, dx)
                if math.hypot(dx, dy) < 0.9 + .1 * math.sin(2 * a + p[0]) + .07 * math.sin(3 * a + p[1]) + .05 * math.sin(5 * a + p[2]):
                    self.ground[y][x] = k

    def c_line(self, k, width, *pts):
        w = int(width)
        pts = [tuple(map(int, p.split(","))) for p in pts]
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            n = max(abs(x1 - x0), abs(y1 - y0)) * 2 or 1
            for i in range(n + 1):
                x, y = x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n
                self.fill(k, int(round(x)), int(round(y)), int(round(x)) + w - 1, int(round(y)) + w - 1)

    def free(self, name, x, y, kinds=FREE):
        o = self.obj[name]
        for j in range(o.h):
            for i in range(o.w):
                X, Y = x + i, y + j
                if not (0 <= X < self.w and 0 <= Y < self.h) or self.occ[Y][X] or self.ground[Y][X] not in kinds:
                    return False
        return True

    def c_obj(self, name, x, y):
        x, y = int(x), int(y)
        o = self.obj[name]
        for j in range(o.h):
            for i in range(o.w):
                if self.occ[y + j][x + i] and not (o.over[j][i] == "^" and o.solid[j][i] == "."):
                    raise ValueError("%s on %s at %d,%d" % (name, self.occ[y + j][x + i], x + i, y + j))
                self.occ[y + j][x + i] = name
        self.objs.append((name, x, y))

    def c_border(self, name, x, y, w, h, n):
        x, y, w, h, n = map(int, (x, y, w, h, n))
        for j in range(0, h, 2):
            for i in range(0, w, 2):
                if i < 2 * n or j < 2 * n or i >= w - 2 * n or j >= h - 2 * n:
                    if (x + i, y + j) in self.gap:                   # a gate's gap
                        continue
                    self.c_obj(name, x + i, y + j)

    def c_run(self, name, x0, x1, y, *other):
        x0, x1, y = int(x0), int(x1), int(y)
        sub = {}
        for o in other:
            k, _c, v = o.partition(":")
            sub.update({int(q): k for q in v.split(",")})
        for x in range(x0, x1 + 1):
            self.c_obj(sub.get(x, name + ("_l" if x == x0 else "_r" if x == x1 else "_m")), x, y)

    def c_row(self, name, x0, x1, y):
        for x in range(int(x0), int(x1) + 1):
            self.c_obj(name, x, int(y))

    def c_col(self, name, x, y0, y1):
        for y in range(int(y0), int(y1) + 1):
            self.c_obj(name, int(x), y)

    def c_patch(self, name, cx, cy, rx, ry, percent, seed):
        r = random.Random(int(seed) * 77 + 5)
        cx, cy, rx, ry = map(int, (cx, cy, rx, ry))
        kinds = FREE + ("water",) if name in WATERY else FREE
        for y in range(cy - ry, cy + ry + 1):
            for x in range(cx - rx, cx + rx + 1):
                d = ((x - cx) / (rx + .5)) ** 2 + ((y - cy) / (ry + .5)) ** 2
                if d <= 1 and r.random() * 100 < int(percent) and (x, y) not in self.keep and self.free(name, x, y, kinds):
                    self.c_obj(name, x, y)

    def c_trees(self, name, x0, y0, x1, y1, count, seed):
        r = random.Random(int(seed) * 31 + 1)
        n = 0
        for _ in range(400):
            x, y = r.randint(int(x0), int(x1)), r.randint(int(y0), int(y1))
            o = self.obj[name]
            if any((x + i, y + j) in self.keep for i in range(-1, o.w + 1) for j in range(-1, o.h + 1)):
                continue
            if n < int(count) and self.free(name, x, y, ("grass",)):
                self.c_obj(name, x, y)
                n += 1

    def c_npc(self, who, phase, x, y, d):
        self.npcs.append((who, PHASES[phase], int(x), int(y), DIRS[d]))

    def c_young(self, sp, x, y):
        self.young.append((sp, int(x), int(y)))

    def c_sign(self, talk, x, y):
        self.things.append((talk, int(x), int(y)))
    c_thing = c_sign

    def c_start(self, x, y):
        self.start = (int(x), int(y))

    def c_door(self, x, y, x2, y2):
        self.doors.append(tuple(map(int, (x, y, x2, y2))))
    c_exit = c_door

    def c_gate(self, area, x, y, x2, y2):
        """walking onto x, y leads to the cell x2, y2 of another area"""
        self.gates.append((list(AREAS).index(area),) + tuple(map(int, (x, y, x2, y2))))

    def c_camp(self, x, y):
        """where one stands after a journey by the map"""
        self.camp = (int(x), int(y))

    def c_title(self, x, y):
        self.title = (int(x), int(y))

    def c_swap(self, flag, old, x, y, new):
        """the object `old` ("-": nothing) becomes `new` when the story's flag is set"""
        if old != "-":
            self.c_obj(old, x, y)
        elif new != "-":                                         # what comes later keeps its place free
            o = self.obj[new]
            for j in range(o.h):
                for i in range(o.w):
                    self.occ[int(y) + j][int(x) + i] = self.occ[int(y) + j][int(x) + i] or "later"
        self.swaps.append((flag, old, int(x), int(y), new))

    # ---- the cells that block
    def objects(self, on=()):
        """the objects with the swaps of these flags done"""
        out = list(self.objs)
        for flag, old, x, y, new in self.swaps:
            if flag in on:
                if old != "-":
                    out[out.index((old, x, y))] = (new, x, y) if new != "-" else None
                elif new != "-":
                    out.append((new, x, y))
                out = [q for q in out if q]
        return out

    def solids(self, on=()):
        s = [[0] * self.w for _ in range(self.h)]
        for y in range(self.h):
            for x in range(self.w):
                k = self.ground[y][x]
                if k in ("water", "wall", "void"):
                    s[y][x] = 1
        for name, x, y in self.objects(on):
            o = self.obj[name]
            for j in range(o.h):
                for i in range(o.w):
                    if o.solid[j][i] == "#":
                        s[y + j][x + i] = 1
                    elif name in self.area.walk:
                        s[y + j][x + i] = 0
        return s

    def plants(self):
        ids = list(PLANTS)
        return [(x, y, ids.index(n)) for n, x, y in self.objs if n in self.area.plants]

    # ---- the checks
    def check(self):
        bad = []
        # every swap may be done at some time: a cell that is open in any state counts
        flags = sorted({q[0] for q in self.swaps})
        s = self.solids()
        for one in [[f] for f in flags] + [flags]:
            t = self.solids(one)
            s = [[a & b for a, b in zip(p, q)] for p, q in zip(s, t)]
        out_h = self.zones["outside"][3]
        seen = {self.start}
        todo = [self.start]
        links = {(a, b): (c, d) for a, b, c, d in self.doors}
        # people stand still: they block too (a person in a way of one cell would shut it)
        for who, ph, x, y, d in self.npcs:
            if s[y][x]:
                bad.append("%s stands in something solid" % who)
            s[y][x] = 1
        while todo:
            x, y = todo.pop()
            nxt = [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
            if (x, y) in links:
                nxt.append(links[(x, y)])
            for p in nxt:
                X, Y = p
                if 0 <= X < self.w and 0 <= Y < self.h and not s[Y][X] and p not in seen:
                    seen.add(p)
                    todo.append(p)
        self.reach = seen

        def near(x, y, r):
            return any((x + i, y + j) in seen for i in range(-r, r + 1) for j in range(-r, r + 1))
        for who, ph, x, y, d in self.npcs:
            if not near(x, y, 1):
                bad.append("%s cannot be reached" % who)
        for sp, x, y in self.young:
            if not near(x, y, 2 if self.occ[y][x] in self.area.far else 1):
                bad.append("the young %s cannot be reached" % sp)
        for t, x, y in self.things:
            if not near(x, y, 1):
                bad.append("%s at %d,%d cannot be reached" % (t, x, y))
        self.good_plants = []
        for x, y, k in self.plants():
            n = list(PLANTS)[k]
            ox, oy = PLANTS[n]
            if near(x + ox // 16, y + oy // 16, 2 if n in self.area.far else 1):
                self.good_plants.append((x, y, k))
        for t, x, y, x2, y2 in self.gates:
            if (x, y) not in seen:
                bad.append("the gate at %d,%d cannot be reached" % (x, y))
        if self.camp and self.camp not in seen:
            bad.append("the camp cannot be reached")
        for k, n in enumerate(PLANTS):
            if n not in self.area.plants:
                continue
            c = sum(1 for p in self.good_plants if p[2] == k)
            if c < (1 if n in ("old_oak", "saptree") else 0 if n == "thyme" else 3):
                bad.append("only %d %s in reach" % (c, n))
        tot = sum(1 for y in range(out_h) for x in range(self.w) if not s[y][x])
        out = sum(1 for (x, y) in seen if y < out_h)
        lost = [(x, y) for y in range(out_h) for x in range(self.w) if not s[y][x] and (x, y) not in seen]
        for x, y in lost:                                                # a pocket nobody can enter is fine, but not a big one
            pass
        if tot - out > 60:
            bad.append("%d cells of ground cannot be reached, e.g. %s" % (tot - out, lost[:5]))
        return bad

    # ---- the pictures: the ground, then the objects as 8x8 tiles in their groups' colours
    def ground_cells(self):
        r = random.Random(4)
        tiles = {}
        out = []
        N = dict(n=(0, -1), e=(1, 0), s=(0, 1), w=(-1, 0), ne=(1, -1), nw=(-1, -1), se=(1, 1), sw=(-1, 1))
        for y in range(self.h):
            row = []
            for x in range(self.w):
                k = self.ground[y][x]
                if k == "void":
                    row.append(None)
                    continue
                same = {}
                for d, (i, j) in N.items():
                    X, Y = x + i, y + j
                    q = self.ground[Y][X] if 0 <= X < self.w and 0 <= Y < self.h else k
                    same[d] = q == k or q == "void"
                v = r.choice([0, 0, 0, 0, 0, 1, 2, 3])
                key = (k, tuple(sorted(same.items())), v)
                if key not in tiles:
                    tiles[key] = self.area.art.ground_tile(k, same, v)
                row.append(tiles[key])
            out.append(row)
        return out


def main():
    ap_ = argparse.ArgumentParser()
    ap_.add_argument("area", nargs="?", default="meadow", choices=list(AREAS))
    ap_.add_argument("--png")
    ap_.add_argument("--swapped", action="store_true")
    a = ap_.parse_args()
    w = World(a.area)
    bad = w.check()
    for b in bad:
        print("PROBLEM", b)
    if a.png:
        from PIL import Image
        im = Image.new("RGB", (w.w * 16, w.h * 16))
        g = w.ground_cells()
        px = im.load()

        def put(cv, x0, y0):
            for y in range(cv.h):
                for x in range(cv.w):
                    c = cv.p[y][x]
                    if c is not None and 0 <= x0 + x < im.width and 0 <= y0 + y < im.height:
                        px[x0 + x, y0 + y] = c
        for y in range(w.h):
            for x in range(w.w):
                if g[y][x]:
                    put(g[y][x], x * 16, y * 16)
        for n, x, y in w.objects({q[0] for q in w.swaps} if a.swapped else ()):
            put(w.obj[n].draw(), x * 16, y * 16)
        for who, ph, x, y, d in w.npcs:
            put(aw.sprite(who, 0) if who in aw.PEOPLE else ap.person2(who, 0), x * 16, y * 16 - 8)
        im.save(a.png)
    print("%d objects, %d plants in reach, %d problems" % (len(w.objs), len(w.good_plants), len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
