/*
 * Crumb Parade: the gardens. 296 x 184 px each, the nest(s) at the low end of u, the picnic at the other (DESIGN.md "The
 * gardens"). tests/test_rules.c proves for each, as it is and turned round, at the slowest and at the fastest pace, that a
 * hand no quicker than a D-pad's feeds the whole picnic without losing one ant.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
 */
#include "game.h"

#define PUDDLE(u, v, r)             {SH_WATER, u, v, u, v, r}
#define STREAM(u0, v0, u1, v1, r)   {SH_WATER, u0, v0, u1, v1, r}
#define STONE(u, v, r)              {SH_STONE, u, v, u, v, r}
#define RULER(u0, v0, u1, v1)       {SH_RULER, u0, v0, u1, v1, BRIDGE_HALF}
#define FORK(u0, v0, u1, v1)        {SH_FORK, u0, v0, u1, v1, BRIDGE_HALF}

const garden gardens[GARDENS] = {
    /* 0: one puddle, right in the way */
    {0, 256, 92, 1, 1, 0, {{16, 92, 0}}, {PUDDLE(140, 92, 27)}, {{0, 0}}},
    /* ---- one line, one thought ---- */
    /* 1: the picnic is in the other corner */
    {1, 254, 42, 1, 3, 2, {{16, 144, 0}}, {PUDDLE(112, 142, 20), PUDDLE(186, 104, 24), STONE(80, 50, 9)}, {{150, 40}, {60, 90}}},
    /* 2: a brook, a ruler over it */
    {1, 256, 122, 1, 3, 2, {{16, 122, 0}}, {STREAM(146, -20, 146, 204, 15), RULER(118, 58, 174, 58), STONE(214, 60, 10)},
     {{84, 150}, {210, 150}}},
    /* 3: two puddles that leave a gap */
    {1, 256, 60, 1, 4, 2, {{16, 60, 0}}, {PUDDLE(128, 50, 30), PUDDLE(150, 146, 24), STONE(70, 130, 10), STONE(214, 110, 8)},
     {{104, 150}, {208, 150}}},
    /* 4: stones in the way: the ants go round them, but not together */
    {1, 256, 140, 1, 5, 2, {{16, 46, 0}}, {STONE(84, 46, 13), STONE(132, 100, 14), PUDDLE(190, 52, 28), STONE(180, 128, 10),
     PUDDLE(92, 156, 22)}, {{130, 34}, {146, 158}}},
    /* 5: the nest looks the wrong way */
    {1, 256, 92, 1, 3, 2, {{52, 92, 128}}, {PUDDLE(140, 60, 24), PUDDLE(166, 134, 20), STONE(96, 142, 9)}, {{100, 40}, {210, 40}}},
    /* ---- two things at once ---- */
    /* 6: two brooks, the bridges at opposite ends */
    {2, 260, 92, 1, 4, 2, {{16, 92, 0}}, {STREAM(100, -20, 100, 204, 13), STREAM(190, -20, 190, 204, 13), RULER(76, 44, 124, 44),
     FORK(166, 140, 214, 140)}, {{144, 34}, {146, 156}}},
    /* 7: two nests */
    {2, 256, 92, 2, 2, 2, {{16, 40, 0}, {16, 144, 0}}, {PUDDLE(140, 92, 30), STONE(206, 40, 9)}, {{140, 38}, {140, 148}}},
    /* 8: a lake with a tongue of land, berries on it */
    {2, 256, 40, 1, 5, 2, {{16, 130, 0}}, {STREAM(110, 150, 170, 150, 30), STREAM(180, 100, 196, 120, 24), PUDDLE(120, 44, 22),
     STONE(70, 70, 9), STONE(210, 40, 7)}, {{120, 100}, {40, 50}}},
    /* 9: a brook across the corner */
    {2, 254, 140, 1, 3, 2, {{16, 40, 0}}, {STREAM(210, -20, 70, 204, 14), RULER(120, 72, 160, 98), STONE(200, 96, 10)},
     {{60, 120}, {226, 60}}},
    /* 10: walls of water from both sides: a snake */
    {2, 262, 92, 1, 3, 2, {{16, 92, 0}}, {STREAM(88, -20, 88, 100, 12), STREAM(150, 84, 150, 204, 12), STREAM(212, -20, 212, 100, 12)},
     {{118, 34}, {182, 156}}},
    /* 11: many small puddles */
    {2, 258, 92, 1, 7, 2, {{16, 92, 0}}, {PUDDLE(78, 96, 14), PUDDLE(112, 40, 15), PUDDLE(124, 142, 16), PUDDLE(156, 88, 17),
     PUDDLE(196, 36, 14), PUDDLE(200, 138, 16), STONE(76, 158, 8)}, {{154, 40}, {162, 144}}},
    /* ---- hands full ---- */
    /* 12: two nests, a brook, a bridge for each */
    {3, 260, 92, 2, 4, 2, {{16, 40, 0}, {16, 144, 0}}, {STREAM(142, -20, 142, 204, 15), RULER(114, 92, 170, 92), STONE(80, 92, 10),
     STONE(204, 44, 9)}, {{100, 30}, {210, 150}}},
    /* 13: a nest in the side of the garden */
    {3, 256, 140, 2, 3, 2, {{16, 60, 0}, {150, 16, 64}}, {PUDDLE(150, 92, 26), PUDDLE(86, 136, 18), STONE(214, 80, 9)},
     {{50, 150}, {210, 40}}},
    /* 14: the picnic on an island */
    {3, 236, 92, 1, 6, 2, {{16, 92, 0}}, {STREAM(178, 36, 178, 148, 11), STREAM(178, 34, 306, 34, 11), STREAM(178, 150, 306, 150, 11),
     FORK(158, 124, 198, 124), PUDDLE(100, 92, 20), STONE(130, 150, 9)}, {{120, 36}, {60, 156}}},
    /* 15: there and back again */
    {3, 254, 146, 1, 3, 2, {{240, 36, 128}}, {STREAM(100, 92, 316, 92, 13), PUDDLE(130, 40, 13), PUDDLE(170, 148, 15)},
     {{40, 36}, {60, 150}}},
    /* 16: two nests at the ends of one side */
    {3, 256, 92, 2, 4, 2, {{16, 92, 0}, {118, 168, 192}}, {STREAM(176, 30, 176, 126, 13), PUDDLE(76, 92, 14), STONE(130, 60, 9),
     STONE(214, 146, 9)}, {{60, 34}, {180, 160}}},
    /* 17: two brooks that meet */
    {3, 258, 40, 1, 6, 3, {{16, 140, 0}}, {STREAM(120, 92, 120, 204, 13), STREAM(120, 92, 40, -20, 13), STREAM(120, 92, 316, 92, 13),
     RULER(52, 60, 96, 32), FORK(200, 68, 200, 116), RULER(98, 150, 142, 150)}, {{160, 156}, {140, 40}, {40, 90}}},
};

void garden_get(garden *g, int id, int mirror)
{
    *g = gardens[id];
    if (!mirror) return;
    g->food_v = (int16_t)(GV - g->food_v);
    for (int i = 0; i < g->nests; i++) g->n[i].v = (int16_t)(GV - g->n[i].v), g->n[i].ang = (int16_t)(-g->n[i].ang & 255);
    for (int i = 0; i < g->shapes; i++) g->s[i].v0 = (int16_t)(GV - g->s[i].v0), g->s[i].v1 = (int16_t)(GV - g->s[i].v1);
    for (int i = 0; i < g->treats; i++) g->treat[i][1] = (int16_t)(GV - g->treat[i][1]);
}
