#!/usr/bin/env python3
"""Pinball Pond: the table. The one place where its shape is written down: the rules get it as src/table.h (integers:
the same game on every platform), the art (make_art.py) draws the same lines, so what one sees is what the ball touches.

Table pixels: x 0 .. 231, y 0 (the top) .. 447. The field is symmetrical about x 108; the launch lane is on its right.

    python3 games/pinballpond/tools/table.py            writes games/pinballpond/src/table.h (commit it)
    python3 games/pinballpond/tools/table.py --check    is it up to date?

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
W, H = 232, 448
MID = 108                                       # the field's axis
BALL_R = 6
WALL, POST, SLING_L, SLING_R, GATE, GUIDES = range(6)   # what a segment does to the ball
KINDS = ("WALL", "POST", "SLING_L", "SLING_R", "GATE", "GUIDE")


def mx(p):
    return (2 * MID - p[0], p[1])


def arc(cx, cy, r, a0, a1, step=5.0):
    """Points of a circle from angle a0 to a1 (degrees, 0 = right, 90 = up)."""
    n = max(1, int(math.ceil(abs(a1 - a0) / step)))
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)),
             cy - r * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]


# ---- the outline ---------------------------------------------------------------------------------------------------
LEFT, RIGHT = 6, 210                            # the field's sides
LANE_L, LANE_R = 213, 228                       # the launch lane's
LANE_X, LANE_Y = 220.5, 402                     # the ball waiting in it
ARCH_R = 72
OUTER_R = 78
BUMP = [(LEFT, 222), (20, 250), (20, 262), (LEFT, 300)]         # the banks bulge: a ball coming down a side leaves it
LEFT_SIDE = [(70, 446), (LEFT, 398)] + BUMP[::-1] + [(LEFT, 78)] + arc(LEFT + ARCH_R, 78, ARCH_R, 180, 90)[1:]
TOP = [(78, 6), (150, 6)]
OUTER = arc(LANE_R - OUTER_R, 84, OUTER_R, 90, 0) + [(LANE_R, 408), (LANE_L, 408)]
GATE_FROM = 15                                  # degrees: the arch from here up lets the launched ball in
ARCH_SOLID = arc(RIGHT - ARCH_R, 78, ARCH_R, 0, GATE_FROM)
ARCH_GATE = arc(RIGHT - ARCH_R, 78, ARCH_R, GATE_FROM, 85)
LANE_WALL = arc(RIGHT - ARCH_R, 78, ARCH_R + 3, GATE_FROM, 0) + [(LANE_L, 408)]
RIGHT_SIDE = [(RIGHT, 78)] + [mx(p) for p in BUMP] + [(RIGHT, 398), mx((70, 446))]

# ---- the islands, the rails, the slings ------------------------------------------------------------------------------
LOG = (58, 197)                                 # the hollow log's mouth: a ball in it goes under water
ISLAND_L = [(33, 106), (29, 112), (29, 199), (32, 205), (42, 208), (45, 194), (71, 194), (74, 208), (77, 196), (68, 160),
            (50, 122), (40, 106)]
ISLAND_R = [(183, 106), (187, 112), (187, 205), (184, 212), (146, 199), (143, 194), (150, 160), (166, 122), (176, 106)]
BERRIES = ((152, 201), (164.5, 205.4), (177, 209.7))              # in front of the right island's face
BERRY_R = 5
RAILS = [((x, 44), (x, 64)) for x in (72, 96, 120, 144)]        # the three lanes at the top
LANES = ((84, 56), (108, 56), (132, 56))
RAIL_R = 2
SLING = [(46, 318), (46, 350), (65, 366)]                       # its face, from the last point to the first, kicks
SLING_RAD = 3
GUIDE = [(26, 322), (26, 360), (58, 384)]                       # between the outlane and the inlane, down to the flipper
GUIDE_R = 2

# ---- what lives on it --------------------------------------------------------------------------------------------------
FROGS = ((76, 108), (140, 108), (108, 141))
FROG_R = 12
HERON = (108, 176, 192, 9)                      # x, from y to y, radius
HERON_ROAM = 9                                  # px on each side, awake
POOL = (108, 186, 9)
LILIES = ((16, 160), (200, 160), (58, 232), (158, 232), (30, 292), (186, 292))
LILY_R = 9                                      # the ball's centre this close lights it
LOG_EXIT = (180, 322)                           # the right inlane
DRAIN_Y = 438

# ---- the flippers --------------------------------------------------------------------------------------------------------
FLIP = (62, 391)                                # the left one's pivot
FLIP_L = 40
FLIP_R0, FLIP_R1 = 5, 3                         # its radius at the pivot, at the tip
FLIP_REST, FLIP_UP = 30, -30                    # degrees below the horizontal
FLIP_STEPS = 48


def segments():
    """(ax, ay, bx, by, radius, kind) of everything that never moves."""
    out = []

    def line(pts, r=0, kind=WALL, closed=False):
        q = list(pts) + ([pts[0]] if closed else [])
        for a, b in zip(q, q[1:]):
            out.append((a[0], a[1], b[0], b[1], r, kind))
    line(LEFT_SIDE), line(TOP), line(OUTER), line(ARCH_SOLID), line(LANE_WALL), line(RIGHT_SIDE)
    line(ARCH_GATE, 0, GATE)
    line(ISLAND_L, 0, WALL, True), line(ISLAND_R, 0, WALL, True)
    for a, b in RAILS:
        line((a, b), RAIL_R, POST)
    for side, k in ((lambda p: p, SLING_L), (mx, SLING_R)):
        s = [side(p) for p in SLING]
        line((s[0], s[1]), SLING_RAD, POST), line((s[1], s[2]), SLING_RAD, POST), line((s[2], s[0]), SLING_RAD, k)
        line([side(p) for p in GUIDE], GUIDE_R, GUIDES)
    return out


def header():
    def q16(v):
        return int(round(v * 65536))

    def q14(v):
        return int(round(v * 16384))
    o = ["/* Generated by games/pinballpond/tools/table.py: the table's shape. Do not edit. */",
         "#ifndef PINBALL_TABLE", "#define PINBALL_TABLE", "#include <stdint.h>", "",
         "enum { %s };" % ", ".join("SEG_" + k for k in KINDS),
         "/* a wall: from (x, y), along the unit vector (ux, uy) (Q14) for len, this thick (Q16) */",
         "typedef struct segment { int32_t x, y, len, r; int16_t ux, uy, kind;",
         "                         int16_t x0, y0, x1, y1; /* its box, px */ } segment;"]
    segs = segments()
    o.append("#define SEGMENTS %d" % len(segs))
    o.append("static const segment SEG[SEGMENTS] = {")
    for ax, ay, bx, by, r, k in segs:
        n = math.hypot(bx - ax, by - ay)
        o.append("    {%d, %d, %d, %d, %d, %d, SEG_%s, %d, %d, %d, %d}," %
                 (q16(ax), q16(ay), q16(n), q16(r), q14((bx - ax) / n), q14((by - ay) / n), KINDS[k],
                  math.floor(min(ax, bx) - r), math.floor(min(ay, by) - r), math.ceil(max(ax, bx) + r), math.ceil(max(ay, by) + r)))
    o.append("};")
    o.append("/* the left flipper's direction (Q14), from its rest to its end; the right one is its mirror */")
    o.append("#define FLIP_STEPS %d" % FLIP_STEPS)
    o.append("static const int16_t FLIP_DIR[FLIP_STEPS + 1][2] = {")
    for i in range(FLIP_STEPS + 1):
        a = math.radians(FLIP_REST + (FLIP_UP - FLIP_REST) * i / FLIP_STEPS)
        o.append("    {%d, %d}," % (q14(math.cos(a)), q14(math.sin(a))))
    o.append("};")
    o.append("#define FLIP_TURN %d         /* one step, in radians (Q16) */" % q16(math.radians(FLIP_REST - FLIP_UP) / FLIP_STEPS))
    for n, v in (("TABLE_W", W), ("TABLE_H", H), ("TABLE_MID", MID), ("BALL_R", BALL_R), ("FLIP_X", FLIP[0]), ("FLIP_Y", FLIP[1]),
                 ("FLIP_LEN", FLIP_L), ("FLIP_R0", FLIP_R0), ("FLIP_R1", FLIP_R1), ("FROG_R", FROG_R), ("BERRY_R", BERRY_R),
                 ("LILY_R", LILY_R), ("HERON_X", HERON[0]), ("HERON_Y0", HERON[1]), ("HERON_Y1", HERON[2]), ("HERON_R", HERON[3]),
                 ("HERON_ROAM", HERON_ROAM), ("POOL_X", POOL[0]), ("POOL_Y", POOL[1]), ("POOL_R", POOL[2]), ("LOG_X", LOG[0]),
                 ("LOG_Y", LOG[1]), ("EXIT_X", LOG_EXIT[0]), ("EXIT_Y", LOG_EXIT[1]), ("LANE_WALL_X", LANE_L), ("LANE_Y", LANE_Y),
                 ("DRAIN_Y", DRAIN_Y), ("FIELD_L", LEFT), ("FIELD_R", RIGHT)):
        o.append("#define %s %d" % (n, v))
    o.append("#define LANE_X_Q16 %d" % q16(LANE_X))
    for n, pts in (("FROG", FROGS), ("BERRY", BERRIES), ("LILY", LILIES), ("TOPLANE", LANES)):
        o.append("static const int32_t %s_AT[%d][2] = {%s};         /* Q16 */" %
                 (n, len(pts), ", ".join("{%d, %d}" % (q16(x), q16(y)) for x, y in pts)))
    o.append("#endif")
    return "\n".join(o) + "\n"


if __name__ == "__main__":
    path = os.path.join(HERE, "..", "src", "table.h")
    if "--check" in sys.argv:
        ok = os.path.exists(path) and open(path).read() == header()
        print("table.h is %s" % ("up to date" if ok else "OLD: run tools/table.py"))
        sys.exit(0 if ok else 1)
    open(path, "w").write(header())
    print("wrote src/table.h: %d segments" % len(segments()))
