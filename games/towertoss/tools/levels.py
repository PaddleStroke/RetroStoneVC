#!/usr/bin/env python3
"""Gibbon Gongs: the levels, our own buildings, drawn with a few words (a gate, a wall, a crane ...) -> src/levels.h.

Places are stage pixels: x of a thing's middle, y of its foot above the ground (or the water: stage y 204). Six places,
each with six levels, one row of the map; each brings one new thing: the jungle (the throw, the fruits), the harbour
(ropes, which a fruit cuts; water), the snow (ice), the canyon (what turns on a hinge), the autumn hills (boulders and
ramps), the sky (islands, and all of it). Their order in a place is the one found by a player with a person's errors
(tests/person.c).

    python3 games/towertoss/tools/levels.py [--check]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "src", "levels.h")
B, W, S, C, G, I, O, F = "M_BAMBOO", "M_WOOD", "M_STONE", "M_CLAY", "M_GONG", "M_ICE", "M_BOULDER", "M_BEAM"
FRUIT = {"c": "F_COCO", "s": "F_STAR", "d": "F_DURIAN"}
PLACES = ("PL_JUNGLE", "PL_HARBOUR", "PL_SNOW", "PL_CANYON", "PL_AUTUMN", "PL_SKY")
JUNGLE, HARBOUR, SNOW, CANYON, AUTUMN, SKY = range(6)
SOLID = (1, 0, 1, 1, 1, 0)
LEFT, RIGHT, TOP = 100, 292, 176         # where things may stand: a phone held upright shows the stage from 20 to 300
LEVELS = []
GONG = 22


class Level:
    def __init__(self, place, name, fruits, par):
        self.place, self.name, self.fruits, self.par = place, name, fruits, par
        self.it, self.lands, self.ties = [], [], []
        LEVELS.append(self)

    # --- things; each gives back the height of its top
    def box(self, m, x, y, w, h, a=0, hinge=0):
        assert not (w | h) & 1 and w < 256 and y >= 0, (self.name, m, x, y, w, h)
        assert m == F or (LEFT <= x - w // 2 and x + w // 2 <= RIGHT and y + h <= TOP), (self.name, m, x, y, w, h)
        assert not (m == B and self.place in (SNOW, SKY)), (self.name, "no bamboo here: its colours are the ice's")
        assert not (m == I and self.place not in (SNOW, SKY)), (self.name, "no ice here")
        self.it.append((m, x, y, w, h, a, hinge))
        return y + h

    def gong(self, x, y): return self.box(G, x, y, GONG, GONG)
    def boulder(self, x, y, d=24): return self.box(O, x, y, d, d)

    def gate(self, posts, beam, x, y, span, h, over=4, pw=8, bh=8):
        """two posts `span` apart (their middles) and a beam on them"""
        self.box(posts, x - span // 2, y, pw, h)
        self.box(posts, x + span // 2, y, pw, h)
        return self.box(beam, x, y + h, span + pw + 2 * over, bh)

    def wall(self, m, x, y, w, h, n):
        for _ in range(n):
            y = self.box(m, x, y, w, h)
        return y

    # --- the land: in steps of 8 px; h: how thick (None: down to the ground, into the water)
    def land(self, x0, x1, top, h=None):
        if h is None: h = top + (0 if SOLID[self.place] else 32)
        if x1 > RIGHT + 8: x1 = 512
        assert x0 % 8 == x1 % 8 == top % 8 == h % 8 == 0 and x1 - x0 >= 16 and h >= 16, (self.name, x0, x1, top, h)
        self.lands.append((x0, x1, top, h))
        return top

    # --- ropes and hinges
    def tie(self, x0, y0, x1, y1, to=None, frm=None):
        """a rope from a place (or the item frm) to the item `to` (the last one), its ends at heights above the ground"""
        self.ties.append((255 if frm is None else frm, len(self.it) - 1 if to is None else to, x0, 204 - y0, x1, 204 - y1))

    def hung(self, m, x, y, w, h, up, inset=6):
        """a plank on two ropes from a height `up`"""
        t = self.box(m, x, y, w, h)
        for s in (-1, 1): self.tie(x + s * (w // 2 - inset), up, x + s * (w // 2 - inset), t)
        return t

    def arm(self, x0, x1, y):
        """a fixed timber, its foot at the height y"""
        self.box(F, (x0 + x1) // 2, y, x1 - x0, 8)
        return y

    def last(self): return len(self.it) - 1


def jungle():
    P = JUNGLE
    l = Level(P, "the first gong", "ccc", 1)
    l.land(296, 512, 96); y = l.box(W, 240, 0, 32, 16); l.gong(240, y)
    l = Level(P, "the gate", "ccc", 1)
    l.land(272, 512, 48); y = l.gate(B, B, 176, 0, 40, 36); l.gong(176, y)
    l = Level(P, "the high tower", "ccc", 1)
    y = l.land(232, 512, 40)
    for _ in range(3): y = l.gate(B, B, 264, y, 32, 24)
    l.gong(264, y)
    l = Level(P, "behind the ridge", "ccc", 1)
    l.land(160, 200, 80); l.land(296, 512, 96); y = l.box(W, 248, 0, 32, 8); l.gong(248, y)
    l = Level(P, "the clay legs", "ccc", 1)
    y = l.land(136, 208, 56); y = l.gate(C, W, 172, y, 36, 28, bh=12); l.gong(172, y); l.land(272, 512, 80)
    l = Level(P, "the hop", "scs", 1)
    l.land(168, 192, 72); l.land(296, 512, 64); y = l.gate(B, B, 240, 0, 36, 32); l.gong(240, y); l.gong(240, 0)


def harbour():
    P = HARBOUR
    l = Level(P, "the lantern", "ccc", 1)
    l.land(264, 512, 88); l.box(F, 276, 88, 12, 64); y = l.arm(190, 282, 152); l.gong(204, 88); l.tie(204, y, 204, 110)
    l = Level(P, "two hammocks", "ccd", 2)
    l.land(272, 512, 40); l.box(F, 284, 40, 12, 120); a = l.arm(136, 290, 160)
    y = l.hung(W, 164, 88, 44, 8, a); l.gong(164, y)
    y = l.hung(W, 232, 48, 44, 8, a); l.gong(232, y)
    l = Level(P, "the load", "cdc", 1)
    l.land(168, 512, 16); l.box(F, 284, 16, 12, 130); a = l.arm(196, 290, 146)
    l.gong(216, 16); y = l.gate(B, W, 216, 16, 40, 28)
    l.box(S, 216, 96, 28, 24); l.tie(216, a, 216, 120)
    l = Level(P, "the rope ladder", "cd", 1)
    l.land(272, 512, 24); l.box(F, 284, 24, 12, 134); a = l.arm(176, 290, 158)
    y = l.hung(W, 212, 112, 60, 8, a); l.gong(212, y); k = l.last() - 1
    t = l.box(W, 212, 56, 60, 8)
    for s in (-24, 24): l.tie(212 + s, 112, 212 + s, t, frm=k)
    l.gong(212, t)
    l = Level(P, "the cargo", "dcd", 2)
    l.land(144, 240, 16, 24); l.land(256, 512, 104); l.box(F, 284, 104, 12, 56); a = l.arm(176, 290, 160)
    y = l.gate(W, W, 192, 16, 56, 30); l.gong(180, 16); l.gong(204, 16)
    y = l.hung(W, 206, 92, 48, 8, a); l.gong(206, y)
    l = Level(P, "raft and quay", "cdd", 2)
    y = l.land(104, 160, 16, 24); y = l.gate(B, W, 132, y, 36, 30); l.gong(132, y); l.gong(132, 16)
    y = l.land(248, 512, 72); y = l.gate(B, B, 272, y, 24, 28); l.gong(272, y)


def snow():
    P = SNOW
    l = Level(P, "the ice table", "cc", 1)
    y = l.land(224, 512, 72); l.gong(256, y); y = l.gate(W, I, 256, y, 40, 28, bh=10); l.gong(256, y)
    l = Level(P, "the frozen pond", "csd", 2)
    l.land(136, 152, 40); l.land(288, 512, 72)
    y = l.box(I, 176, 0, 32, 20); l.gong(176, y); y = l.wall(I, 260, 0, 28, 20, 3); l.gong(260, y); l.gong(218, 0); l.gate(W, I, 218, 0, 36, 28, over=2)
    l = Level(P, "the igloo", "dc", 1)
    y = l.land(176, 280, 24)
    for x in (192, 260): l.wall(I, x, y, 16, 18, 2)
    l.gong(214, y); l.gong(238, y); y = l.box(I, 226, y + 36, 88, 10); l.box(S, 226, y, 44, 14)
    l = Level(P, "the glacier", "cdc", 2)
    l.land(288, 512, 120)
    for x in (152, 208, 264): l.box(S, x, 0, 14, 40)
    l.gong(180, 0); l.gong(236, 0); l.box(I, 180, 40, 54, 8); l.box(I, 236, 40, 54, 8); l.gong(208, 48); l.box(S, 172, 48, 24, 16); l.box(S, 244, 48, 24, 16)
    l = Level(P, "the crevasse", "cdc", 2)
    l.land(152, 192, 72); l.land(264, 512, 72); l.gong(214, 0); l.gong(242, 0); y = l.box(I, 228, 72, 92, 8); l.gong(228, y)
    l = Level(P, "the white pagoda", "dc", 1)
    l.land(152, 168, 104); y = l.land(200, 264, 72); l.gong(232, y); y = l.gate(S, I, 232, y, 42, 28); l.gong(232, y); y = l.gate(W, S, 232, y, 38, 28); l.gong(232, y)


def canyon():
    P = CANYON
    l = Level(P, "the pot and the plank", "cc", 1)
    y = l.box(W, 220, 48, 100, 8, hinge=52); l.box(S, 256, y, 20, 24); l.box(C, 256, 0, 14, 48); l.gong(184, y); l.gong(220, 0); l.land(288, 512, 56)
    l = Level(P, "the seesaw", "ccs", 2)
    l.land(280, 512, 40); y = l.box(W, 216, 48, 96, 8, hinge=52); l.box(S, 180, y, 20, 20); l.box(S, 252, y, 20, 20); l.gong(216, y); l.gong(188, 0); l.gong(244, 0)
    l = Level(P, "the mill", "dcd", 2)
    l.land(208, 288, 24); l.gong(228, 24); l.gong(268, 24); y = l.gate(W, S, 248, 24, 72, 30); l.box(W, 248, 80, 88, 8, hinge=22); l.gong(248, 88)
    l = Level(P, "two mesas", "csc", 2)
    y = l.land(120, 160, 64); y = l.gate(B, B, 140, y, 24, 24); l.gong(140, y)
    y = l.land(232, 512, 24); l.gong(262, y); y = l.gate(S, S, 262, y, 40, 30); l.gong(262, y)
    l = Level(P, "the paddle", "ccd", 1)
    y = l.land(232, 512, 32); l.land(256, 512, 128, 48); l.gong(276, y); l.box(W, 236, 40, 8, 72, hinge=44)
    l = Level(P, "the scales", "cdc", 2)
    l.gong(240, 0)
    l.box(F, 212, 0, 12, 112); y = l.box(W, 212, 124, 116, 8, hinge=16); k = l.last()
    for x in (164, 260):
        t = l.box(B, x, 56, 40, 8)
        for s in (-14, 14): l.tie(x + s // 7, 124, x + s, t, frm=k)
        l.gong(x, t)


def autumn():
    P = AUTUMN
    l = Level(P, "the boulder", "cc", 1)
    y = l.land(136, 176, 72); l.boulder(160, y, 26); l.gong(220, 0); y = l.gate(W, W, 220, 0, 48, 40); l.land(280, 512, 40)
    l = Level(P, "the shelf of stones", "dc", 1)
    l.gong(196, 0); l.gong(232, 0); y = l.gate(C, W, 214, 0, 72, 36, over=6)
    for x in (188, 214, 240): l.boulder(x, y, 22)
    l.land(288, 512, 80)
    l = Level(P, "the ramp", "ccd", 2)
    y = l.land(128, 160, 88); l.box(F, 192, 52, 84, 8, a=28); l.boulder(148, y, 22); l.gong(256, 0); l.land(280, 512, 64); y = l.gate(W, S, 256, 0, 34, 28, over=2)
    l = Level(P, "the wrecker", "ccd", 2)
    l.land(280, 512, 128); l.box(F, 288, 128, 12, 32); a = l.arm(176, 296, 160); l.boulder(188, 84, 28); l.tie(188, a, 188, 112)
    y = 0
    for m in (W, W): l.gong(240, y); y = l.gate(m, m, 240, y, 44, 28)
    l = Level(P, "the landslide", "cdc", 2)
    y = l.land(120, 152, 96); l.boulder(140, y, 22); l.box(F, 182, 60, 80, 8, a=26)
    for x in (236, 272): l.gong(x, 0)
    l.box(S, 218, 0, 10, 32); l.box(W, 254, 0, 10, 32); l.box(S, 288, 0, 8, 32); l.box(W, 252, 32, 80, 8); l.gong(252, 40)
    l = Level(P, "the hill fort", "dcd", 2)
    y = l.land(200, 280, 64); l.gong(240, y); y = l.gate(S, W, 240, y, 44, 30); l.boulder(240, y, 22); l.gong(160, 0); l.gate(B, W, 160, 0, 36, 30)


def sky():
    P = SKY
    l = Level(P, "three islands", "csc", 2)
    for x, t in ((144, 40), (208, 96), (272, 56)): l.land(x - 16, x + 16, t, 24); l.gong(x, t)
    l = Level(P, "the bridge", "cd", 1)
    l.land(136, 160, 80, 16); l.land(264, 288, 80, 16); y = l.box(I, 212, 80, 120, 8); l.gong(172, y)
    l.gong(252, y); l.box(S, 200, y, 14, 28); l.box(S, 224, y, 14, 28); l.gong(212, 14); l.tie(212, 80, 212, 36, frm=0)
    l = Level(P, "the bells", "cscd", 2)
    l.land(160, 288, 152, 24)
    for x, y in ((176, 72), (224, 48), (272, 84)): l.gong(x, y); l.tie(x, 128, x, y + 22)
    l = Level(P, "the marble hall", "cc", 1)
    y = l.land(192, 288, 64, 32); l.gong(228, y); l.gong(252, y); y = l.gate(S, S, 240, y, 68, 34, over=0, pw=12, bh=10); l.gong(240, y); l.box(I, 214, y, 10, 22); l.box(I, 266, y, 10, 22)
    l = Level(P, "the balance", "scdc", 3)
    y = l.land(176, 256, 24, 32); l.box(W, 216, 60, 100, 8, hinge=40); l.gong(180, 68); l.gong(252, 68); l.gong(216, 24); l.box(S, 188, 24, 10, 28); l.box(S, 244, 24, 10, 28); l.land(168, 264, 144, 24)
    l = Level(P, "the palace", "dcc", 2)
    y = l.land(160, 288, 24, 40)
    for x in (176, 224, 272): l.box(S, x, y, 12, 32)
    l.gong(200, y); l.gong(248, y); l.box(W, 200, y + 32, 46, 8); l.box(W, 248, y + 32, 46, 8); y += 40
    l.gong(224, y); y = l.gate(S, S, 224, y, 40, 28); l.gong(224, y)


def main():
    for p in (jungle, harbour, snow, canyon, autumn, sky): p()
    assert [l.place for l in LEVELS] == sorted(l.place for l in LEVELS) and len(LEVELS) == 36
    o = ["/* Generated by games/towertoss/tools/levels.py. Do not edit. */"]
    rows = []
    for k, l in enumerate(LEVELS):
        assert len(l.it) + len(l.lands) <= 40 and l.par + 2 >= len(l.fruits) > l.par and 0 < sum(i[0] == G for i in l.it) <= 5 and len(l.ties) <= 10, l.name
        o.append("/* %d %s */" % (k + 1, l.name))
        for kind, name, rs in (("item", "LV", l.it), ("land", "LD", l.lands), ("tie", "LT", l.ties)):
            if not rs: continue
            o.append("static const tt_%s %s%d[] = {" % (kind, name, k + 1))
            its = ["{%s}" % ", ".join(str(v) for v in t) for t in rs]
            o += ["    " + ", ".join(its[j:j + 4]) + "," for j in range(0, len(its), 4)]
            o[-1] = o[-1][:-1] + "};"
        rows.append("    {LV%d, %s, %s, %d, %d, %d, %s, %d, {%s}, %d}," % (k + 1, "LD%d" % (k + 1) if l.lands else "NULL", "LT%d" % (k + 1) if l.ties else "NULL",
                    len(l.it), len(l.lands), len(l.ties), PLACES[l.place], l.par, ", ".join(FRUIT[f] for f in l.fruits), len(l.fruits)))
    o += ["#define LEVELS %d" % len(LEVELS), "static const tt_level LEVEL[LEVELS] = {"] + rows + ["};"]
    o += ["#ifdef TT_LEVEL_NAMES", "static const char *const LEVEL_NAME[LEVELS] = {"] + ['    "%s",' % l.name for l in LEVELS] + ["};", "#endif", ""]
    text = "\n".join(o)
    if "--check" in sys.argv:
        same = open(OUT).read() == text
        print("  %s src/levels.h is what tools/levels.py makes (%d levels)" % ("ok  " if same else "FAIL", len(LEVELS)))
        sys.exit(0 if same else 1)
    open(OUT, "w").write(text)
    print("levels.h: %d levels" % len(LEVELS))


if __name__ == "__main__":
    main()
