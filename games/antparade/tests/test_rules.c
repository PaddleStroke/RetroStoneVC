/*
 * Crumb Parade: the rules alone (src/play.c, gardens.c, bot.c), no screen. The promises of DESIGN.md: the newest scent wins,
 * an ant goes straight on without one, a shore pushes the line, a bridge holds, an ant without a line waits at the water, the shoe, the can, the robin; then every
 * garden, as it is and turned round, at the slowest and at the fastest pace, fed without losing an ant by a hand no quicker
 * than the D-pad's; then the bots' runs: how long they last and what they score (the medals are set on them).
 *   antparade_rules [--bots RUNS] [--ways]
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
 */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the SDK's RNG is not linked: the same xorshift32 */
void rs_rng_seed(rs_rng *r, uint32_t seed) { r->s = seed ? seed : 0x2545F491u; }
uint32_t rs_rng_next(rs_rng *r) { r->s ^= r->s << 13; r->s ^= r->s >> 17; r->s ^= r->s << 5; return r->s; }
int rs_rng_range(rs_rng *r, int n) { return n > 0 ? (int)(((uint64_t)rs_rng_next(r) * (uint32_t)n) >> 32) : 0; }

static int fails;
static void check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}
static const input NONE;

/* a garden with nothing in it, playing, no ants */
static void bare(world *w)
{
    world_init(w, 5, 0);
    w->g.shapes = 0, w->g.treats = 0;
    w->phase = PH_PLAY, w->t = 0, w->need = 1000;
    w->open[0] = 1, w->spawn[0] = 1 << 30;
}
static void draw(world *w, const int (*p)[2], int n)            /* a finger along these points, 6 px a frame, then up */
{
    input in = NONE;
    in.touch = 1;
    for (int i = 0; i + 1 < n; i++) {
        int du = p[i + 1][0] - p[i][0], dv = p[i + 1][1] - p[i][1], k = isqrt(du * du + dv * dv) / 6 + 1;
        for (int j = 0; j <= k; j++) in.tu = p[i][0] + du * j / k, in.tv = p[i][1] + dv * j / k, world_step(w, &in);
    }
    world_step(w, &NONE);
}
static void put(world *w, int i, int u, int v, int ang)
{
    ant *a = &w->a[i];
    memset(a, 0, sizeof *a);
    a->st = AS_WALK, a->u = u * Q8, a->v = v * Q8, a->ang = (uint8_t)ang, a->on = a->left = -1, a->age = 100;
}
#define U(w, i) ((int)((w).a[i].u / Q8))
#define V(w, i) ((int)((w).a[i].v / Q8))

static void test_scent(void)
{
    world w;
    bare(&w);
    put(&w, 0, 40, 20, 0);
    for (int i = 0; i < 200; i++) world_step(&w, &NONE);
    check(V(w, 0) == 20 && U(w, 0) > 150, "without a scent an ant goes straight on");

    static const int bend[4][2] = {{60, 40}, {110, 40}, {140, 90}, {200, 90}};
    bare(&w);
    w.g.food_u = 290, w.g.food_v = 180;
    draw(&w, bend, 4);
    put(&w, 0, 40, 44, 0);
    for (int i = 0; i < 290; i++) world_step(&w, &NONE);
    check(U(w, 0) > 180 && abs(V(w, 0) - 90) < 5, "it follows a line, round its bends, and goes on the way it ended");

    static const int over[2][2] = {{100, 20}, {100, 160}};
    bare(&w);
    w.g.food_u = 290, w.g.food_v = 180;
    static const int level[2][2] = {{40, 60}, {220, 60}};
    draw(&w, level, 2), draw(&w, over, 2);
    put(&w, 0, 44, 60, 0);
    for (int i = 0; i < 160; i++) world_step(&w, &NONE);
    check(abs(U(w, 0) - 100) < 6 && V(w, 0) > 80, "where two lines cross, the newest wins");
    bare(&w);
    w.g.food_u = 290, w.g.food_v = 180;
    draw(&w, over, 2), draw(&w, level, 2);
    put(&w, 0, 44, 60, 0);
    for (int i = 0; i < 160; i++) world_step(&w, &NONE);
    check(U(w, 0) > 120 && abs(V(w, 0) - 60) < 5, "... and an old one does not");

    bare(&w);
    w.g.food_u = 290, w.g.food_v = 180;
    static const int back[2][2] = {{160, 60}, {40, 60}};
    draw(&w, back, 2);
    put(&w, 0, 100, 60, 0);
    for (int i = 0; i < 60; i++) world_step(&w, &NONE);
    check(U(w, 0) < 90, "a line leads the way it was drawn");

    static const int ring[9][2] = {{150, 50}, {178, 62}, {190, 90}, {178, 118}, {150, 130}, {122, 118}, {110, 90}, {122, 62}, {148, 50}};
    bare(&w);
    w.g.food_u = 290, w.g.food_v = 180;
    draw(&w, ring, 9);
    put(&w, 0, 120, 50, 0);
    int far = 0;
    for (int i = 0; i < 460; i++) {
        world_step(&w, &NONE);
        int d = isqrt((U(w, 0) - 150) * (U(w, 0) - 150) + (V(w, 0) - 90) * (V(w, 0) - 90));
        if (i > 80 && d > far) far = d;
    }
    check(w.a[0].st == AS_WALK && far < 56, "a ring keeps the parade walking round (a way to wait for a shoe)");

    bare(&w);
    draw(&w, level, 2);
    int all = (int)(w.head - w.tail), n = 0;
    while (w.tail < w.head && n < 2000) world_step(&w, &NONE), n++;
    check(all > 40 && n > scent_life(&w) - 40 && n <= scent_life(&w), "the scent fades after its time");
    bare(&w);
    for (int k = 0; k < 6; k++) draw(&w, level, 2);
    check(w.head - w.tail <= scent_max(&w), "never more scent than there is: the oldest goes");
}

static void test_ground(void)
{
    world w;
    static const int edge[2][2] = {{60, 80}, {240, 80}};
    bare(&w);
    w.g.shapes = 1, w.g.s[0] = (shape){SH_WATER, 150, 60, 150, 60, 30};
    draw(&w, edge, 2);
    int wet = 0, lines = 0;
    for (int32_t i = w.tail; i < w.head; i++) {
        const dot *p = &w.d[i & (DOT_RING - 1)];
        wet += water_depth(&w.g, p->u, p->v) > -20;
        lines += i > w.tail && p->stroke != w.d[(i - 1) & (DOT_RING - 1)].stroke;
    }
    check(!wet && !lines, "a line drawn over a puddle's edge is laid along its shore, in one piece");
    put(&w, 0, 40, 80, 0);
    w.g.food_u = 290, w.g.food_v = 180;
    for (int i = 0; i < 330; i++) world_step(&w, &NONE);
    check(U(w, 0) > 220 && !w.lost, "... and an ant gets round on it with dry feet");

    int held = 0, tries = 0;
    for (int off = -5; off <= 5; off++)
        for (int ang = -10; ang <= 10; ang += 5) {
            bare(&w);
            w.g.food_u = 290, w.g.food_v = 180;
            w.g.shapes = 2, w.g.s[0] = (shape){SH_WATER, 150, -20, 150, 204, 15}, w.g.s[1] = (shape){SH_RULER, 122, 90, 178, 90, BRIDGE_HALF};
            put(&w, 0, 122, 90 + off, ang);
            for (int i = 0; i < 100; i++) world_step(&w, &NONE);
            tries++, held += !w.lost && U(w, 0) > 166;
        }
    printf("       (%d of %d)\n", held, tries);
    check(held * 10 >= tries * 9, "a bridge holds ants that come a little crooked");

    int through = 0;
    for (int off = -14; off <= 14; off++) {
        bare(&w);
        w.g.food_u = 290, w.g.food_v = 180;
        w.g.shapes = 1, w.g.s[0] = (shape){SH_STONE, 150, 90, 150, 90, 14};
        put(&w, 0, 110, 90 + off, 0);
        for (int i = 0; i < 160; i++) world_step(&w, &NONE);
        through += U(w, 0) > 172 && w.a[0].ang == 0;
    }
    check(through == 29, "round a stone, never stuck, and on the same way");

    /* without a line an ant stops at the water, waits, and falls in; a line that begins beside it fetches it */
    static const int by[4][2] = {{112, 84}, {128, 52}, {168, 52}, {200, 90}};
    int32_t stood = 0;
    for (int help = 0; help < 2; help++) {
        bare(&w);
        w.fingered = 1;
        w.g.food_u = 290, w.g.food_v = 180;
        w.g.shapes = 1, w.g.s[0] = (shape){SH_WATER, 150, 90, 150, 90, 27};
        put(&w, 0, 60, 90, 0), put(&w, 1, 40, 90, 0);
        w.a[0].age = 200;
        int f = 0;
        while (!w.scares && f < 400) world_step(&w, &NONE), f++;
        check(w.scares == 1 && w.a[0].wait == 1 && U(w, 0) < 124 && w.phase == PH_PLAY, help ? "(once more)" : "an ant without a line stops at the water");
        for (f = 0; f < 60; f++) world_step(&w, &NONE);
        if (help) {
            draw(&w, by, 4);
            for (f = 0; f < 300; f++) world_step(&w, &NONE);
            check(!w.lost && U(w, 0) > 170 && U(w, 1) > 150, "... a line that begins beside it fetches it, and the one behind it");
        } else {
            check(w.a[1].wait == 2 && w.scares == 1, "... the next one stops behind it");
            while (w.phase == PH_PLAY && f < 900) world_step(&w, &NONE), f++;
            stood = f;
            check(w.phase == PH_LOST && w.lost == 1 && w.a[0].st == AS_WET, "... after a while it falls in: the run is over");
        }
    }
    static const int first[2] = EDGE_FIRST;
    check(stood >= first[0] - 2 && stood <= first[0] + 2, "... after its time, 5 s in the first garden");
    /* a newcomer's line goes straight into the first puddle; he draws again from the nest, round it: that is enough */
    static const int into[2][2] = {{16, 92}, {140, 92}}, round[7][2] = {{16, 92}, {70, 74}, {110, 50}, {140, 44}, {172, 50}, {210, 74}, {256, 92}};
    world_init(&w, 7, 1);
    w.phase = PH_PLAY, w.t = 0;
    draw(&w, into, 2);
    for (int f = 0; f < 600 && !w.scares; f++) world_step(&w, &NONE);
    int called = w.scares;
    for (int f = 0; f < 180; f++) world_step(&w, &NONE);
    draw(&w, round, 7);
    for (int f = 0; f < 400 && w.phase == PH_PLAY; f++) world_step(&w, &NONE);
    check(called && !w.lost && w.fed > 0, "the first garden: a new line from the nest, 3 s after the \"!\", fetches the ants at the puddle");
    bare(&w);
    put(&w, 0, 40, 20, 192);
    for (int i = 0; i < 900 && w.phase == PH_PLAY; i++) world_step(&w, &NONE);
    check(w.scares == 1 && w.phase == PH_LOST && w.a[0].st == AS_GONE, "the same at the tall grass");

    /* a newcomer's first garden: nobody draws */
    int lasts[2];
    for (int k = 0; k < 2; k++) {
        world_init(&w, 7, k);
        for (lasts[k] = 0; w.phase != PH_LOST && lasts[k] < 9000; lasts[k]++) world_step(&w, &NONE);
    }
    printf("       (%d s, a newcomer %d s)\n", lasts[0] / SEC, lasts[1] / SEC);
    check(lasts[0] > 10 * SEC && lasts[1] > lasts[0] && lasts[1] < 30 * SEC, "doing nothing lasts 10 to 30 seconds");
}

static void test_hazards(void)
{
    world w;
    /* the shoe comes down anywhere on the parade's line, at every pace: it hits none that walks on a line */
    static const int walk[2][2] = {{20, 60}, {270, 60}};
    int hit = 0, warn = 0, least = 9999, trod = 0;
    for (int stage = SHOE_FROM; stage <= PACE_STAGES; stage += 3)
        for (int at = 0; at < 24; at++) {
            bare(&w);
            w.stage = stage, w.since = 1;
            w.g.food_u = 290, w.g.food_v = 180;
            draw(&w, walk, 2);
            for (int i = 0; i < 12; i++) put(&w, i, 20 + i * 18, 60, 0);
            w.shoe.st = HZ_WARN, w.shoe.t = 0, w.shoe.u = (int16_t)(120 + at), w.shoe.v = 60;
            w.rain.n = w.bird.n = 30000;
            for (warn = 0; w.shoe.st == HZ_WARN && warn < 999; warn++) world_step(&w, &NONE);
            if (warn < least) least = warn;
            hit += w.lost;
            for (int32_t i = w.tail; i < w.head; i++) trod += !w.d[i & (DOT_RING - 1)].on;
        }
    check(least >= 110 && !hit, "a shoe: its shadow comes 110 frames ahead or more, and no ant on a line is hit");
    check(trod > 0, "... but it treads the line off");
    bare(&w);
    w.stage = SHOE_FROM, w.since = 1, w.fingered = 1;
    w.g.shapes = 1, w.g.s[0] = (shape){SH_WATER, 150, 60, 150, 60, 20};
    put(&w, 0, 125, 60, 0);
    w.shoe.st = HZ_WARN, w.shoe.u = 126, w.shoe.v = 60;
    w.rain.n = w.bird.n = 30000;
    w.a[0].edge = -200;
    for (int i = 0; i < 300 && w.phase == PH_PLAY; i++) world_step(&w, &NONE);
    check(w.phase == PH_LOST && w.a[0].st == AS_FLAT, "... and one that stands under it, without a line, is: the end");
    static const int look[2] = BIRD_LOOK;
    for (int shoo = 0; shoo < 2; shoo++) {
        bare(&w);
        w.stage = BIRD_FROM, w.since = 1;
        w.shoe.n = w.rain.n = 30000;
        w.g.food_u = 290, w.g.food_v = 180;
        draw(&w, walk, 2);
        w.bird.st = HZ_ON, w.bird.t = 0, w.bird.u = 150, w.bird.v = 70;
        int f = 0;
        input in = NONE;
        for (; f < 400 && w.phase == PH_PLAY; f++) {
            if (f % 20 == 0) put(&w, f / 20 % 40, 60, 60, 0);
            in.touch = shoo && f == 100, in.tu = 156, in.tv = 66;
            world_step(&w, &in);
        }
        if (shoo) check(w.phase == PH_PLAY && w.score == SHOO_BONUS, "... a finger sends it off");
        else check(w.phase == PH_LOST && f >= pace(&w, look) - 2, "a robin looks round for 2 to 3.5 s, then it eats an ant: the end");
    }
    static const int level[2][2] = {{40, 60}, {240, 60}};
    bare(&w);
    w.stage = RAIN_FROM;
    draw(&w, level, 2);
    w.since = 1;
    w.shoe.n = w.bird.n = 30000;
    w.rain.st = HZ_ON, w.rain.u = 140, w.rain.pos = -30 * Q8, w.rain.dv = 1;
    put(&w, 0, 120, 60, 0);
    for (int i = 0; i < 90; i++) world_step(&w, &NONE);
    int off = 0;
    for (int32_t i = w.tail; i < w.head; i++) off += !w.d[i & (DOT_RING - 1)].on;
    check(off > 11 && off < 19 && !w.lost, "the watering can washes the line off where it goes, and no ant");
}

/* a garden, no shoe or bird, by a steady hand no quicker than the D-pad's: how many ants it loses, frames in *t */
static int feed(int id, int mirror, int stage, int pad, int *t)
{
    static world w;
    bot_mem m;
    memset(&m, 0, sizeof m);
    world_init(&w, 77, 0);
    w.stage = stage;
    world_garden(&w, id, mirror);
    rs_rng_seed(&m.rng, 9);
    int16_t way[NESTS][WAY_MAX][2];
    int ways[NESTS], next[NESTS] = {0, 0}, cur = -1, at = 0, f;
    int32_t hu = 0, hv = 0;
    for (int n = 0; n < w.g.nests; n++) if (!(ways[n] = bot_route(&w, w.g.n[n].u, w.g.n[n].v, 0, way[n], WAY_MAX))) return 999;
    for (f = 0; f < 9000 && w.phase <= PH_PLAY; f++) {
        input in = NONE;
        w.shoe.t = w.rain.t = w.bird.t = 0;
        if (w.phase == PH_PLAY && pad) {
            bot_decide(&w, &m, 2, 1, &in);
        } else if (w.phase == PH_PLAY) {
            for (int n = 0; n < w.g.nests && cur < 0; n++)
                if (w.t >= next[n]) cur = n, at = 1, hu = way[n][0][0] * Q8, hv = way[n][0][1] * Q8, next[n] = w.t + scent_life(&w) - 100;
            if (cur >= 0) {
                int left = 700;
                while (left > 0 && at < ways[cur]) {
                    int du = way[cur][at][0] * Q8 - (int)hu, dv = way[cur][at][1] * Q8 - (int)hv, d = isqrt((du / 16) * (du / 16) + (dv / 16) * (dv / 16)) * 16;
                    if (d <= left) { hu += du, hv += dv, left -= d, at++; continue; }
                    hu += du / 16 * left / (d / 16), hv += dv / 16 * left / (d / 16), left = 0;
                }
                in.touch = 1, in.tu = (int)(hu / Q8), in.tv = (int)(hv / Q8);
                int join = 0;
                for (int32_t i = w.tail; cur && i < w.head; i++) {
                    const dot *p = &w.d[i & (DOT_RING - 1)];
                    int du = p->u - in.tu, dv = p->v - in.tv;
                    join |= p->stroke != w.stroke && du * du + dv * dv < 40 && scent_left(&w, p) > 128;
                }
                if (at >= ways[cur] || join) cur = -1;
            }
        }
        world_step(&w, &in);
    }
    *t = f;
    return w.phase == PH_WIN ? w.scares : 999;
}

static void test_gardens(int show)
{
    int bad = 0, worst = 0, off = 0;
    for (int id = 0; id < GARDENS; id++) {                  /* what lies there lies on dry ground, and there is a way to it */
        const garden *g = &gardens[id];
        static world w;
        int16_t way[WAY_MAX][2];
        world_init(&w, 1, 0);
        world_garden(&w, id, 0);
        for (int i = 0; i < g->treats; i++) {
            w.g.food_u = g->treat[i][0], w.g.food_v = g->treat[i][1];
            if (water_depth(g, g->treat[i][0], g->treat[i][1]) > -48 || !bot_route(&w, g->n[0].u, g->n[0].v, 0, way, WAY_MAX)) off++, printf("       garden %d: berry %d\n", id, i);
        }
        for (int i = 0; i < g->nests; i++) off += water_depth(g, g->n[i].u, g->n[i].v) > -80;
        off += water_depth(g, g->food_u, g->food_v) > -FOOD_R * 8;
    }
    check(!off, "nests, picnics and berries lie on dry ground, with a way to each");
    for (int id = 0; id < GARDENS; id++)
        for (int mirror = 0; mirror < 2; mirror++)
            for (int s = 0; s < 2; s++) {
                int t, lost = feed(id, mirror, s ? PACE_STAGES : 0, 0, &t);
                if (lost) bad++, printf("       garden %d%s, stage %d: %d waited\n", id, mirror ? " turned" : "", s ? PACE_STAGES : 0, lost);
                if (t > worst) worst = t;
                if (show) {
                    int t2, l2 = feed(id, mirror, s ? PACE_STAGES : 0, 1, &t2);
                    printf("       garden %2d%s stage %2d: steady %2d lost %4d frames; the best D-pad bot %3d lost %4d frames\n", id, mirror ? "'" : " ", s ? PACE_STAGES : 0, lost, t, l2, t2);
                }
            }
    printf("       (the longest %d s)\n", worst / SEC);
    check(!bad, "every garden, both ways round, at the slowest and the fastest pace: fed without one ant that has to wait");
}

/* the hint for a faded line, and the medals of the two hands */
static void test_help(void)
{
    /* on a pad the first line begins in the nest, whichever way the drum major is sent */
    int from = 0, all = 0;
    for (int id = 0; id < GARDENS; id++)
        for (int k = 0; k < 18; k++) {
            static world g;
            input in = {.a = 1, .du = k % 9 % 3 - 1, .dv = k % 9 / 3 - 1};
            world_init(&g, 1, 0);
            world_garden(&g, id, k / 9);
            for (int f = 0; f < 200 && g.phase != PH_PLAY; f++) world_step(&g, &NONE);
            world_step(&g, &in);
            int u = (int)(g.d[g.tail & (DOT_RING - 1)].u) - g.g.n[0].u, v = (int)(g.d[g.tail & (DOT_RING - 1)].v) - g.g.n[0].v;
            all++, from += g.head > g.tail && u * u + v * v <= 4;
        }
    check(from == all, "the first line on a pad begins in the nest, in every garden, every way");
    static const int line[2][2] = {{24, 92}, {200, 92}};
    world w;
    bare(&w);
    w.g.n[0].u = 16, w.g.n[0].v = 92, w.g.food_u = 290, w.g.food_v = 180;
    draw(&w, line, 2);
    int fresh = nest_thirsty(&w, 0);
    for (int i = 0; i < 9 * SEC; i++) world_step(&w, &NONE);
    int faded = nest_thirsty(&w, 0);
    w.need = 1;
    put(&w, 0, 40, 92, 0);
    int astray = nest_thirsty(&w, 0);
    w.a[0].on = 0;
    check(!fresh && faded && astray && !nest_thirsty(&w, 0), "a nest asks for a new line when its own has faded, not when enough ants still follow one");

    bare(&w);
    w.score = 200;
    int pad = run_medal(&w);
    draw(&w, line, 2);
    check(pad == 2 && run_medal(&w) == 1, "200 points: silver with the D-pad, bronze once a finger has drawn");
}

/* ---- the bots' runs ------------------------------------------------------------------------------------------------------------ */
static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static void bots(int runs)
{
    static const char *const name[BOT_LEVELS] = {"first-time", "good", "very good"};
    static int sc[2000], sec[2000], st[2000];
    if (runs > 2000) runs = 2000;
    for (int pad = 0; pad < 2; pad++)
        for (int level = 0; level < BOT_LEVELS; level++) {
            long why[4] = {0}, fed = 0, scares = 0;
            int got[4] = {0};
            for (int r = 0; r < runs; r++) {
                static world w;
                bot_mem m;
                memset(&m, 0, sizeof m);
                m.garden = -1;
                rs_rng_seed(&m.rng, (uint32_t)(r * 7919 + 13));
                world_init(&w, (uint32_t)(r * 104729 + 7), r & 1);
                int f = 0;
                for (; f < 60 * 60 * 30 && !(w.phase == PH_LOST && w.t > 2); f++) {
                    input in;
                    bot_decide(&w, &m, level, pad, &in);
                    world_step(&w, &in);
                    why[0] += !!(w.events & EV_WET), why[1] += !!(w.events & EV_FLAT), why[2] += !!(w.events & EV_GONE), why[3] += !!(w.events & EV_EATEN);
                }
                sc[r] = w.score, sec[r] = f / SEC, st[r] = w.stage;
                fed += w.fed, scares += w.scares;
                for (int m = 0; m < run_medal(&w); m++) got[m]++;
            }
            qsort(sc, (size_t)runs, sizeof sc[0], cmp), qsort(sec, (size_t)runs, sizeof sec[0], cmp), qsort(st, (size_t)runs, sizeof st[0], cmp);
            printf("  %-6s %-10s  score %4d (%d .. %d)  %3d s (%d .. %d)  gardens %d (%d .. %d)  fed %ld, %ld \"!\"  end: water %ld shoe %ld grass %ld robin %ld  medals %d %d %d %d of 100\n",
                   pad ? "D-pad" : "finger", name[level], sc[runs / 2], sc[runs / 10], sc[runs * 9 / 10], sec[runs / 2], sec[runs / 10], sec[runs * 9 / 10],
                   st[runs / 2], st[runs / 10], st[runs * 9 / 10], fed / runs, scares / runs, why[0] * 100 / runs, why[1] * 100 / runs, why[2] * 100 / runs,
                   why[3] * 100 / runs, got[0] * 100 / runs, got[1] * 100 / runs, got[2] * 100 / runs, got[3] * 100 / runs);
        }
}

int main(int argc, char **argv)
{
    int runs = 0, ways = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--bots") && i + 1 < argc) runs = atoi(argv[++i]);
        if (!strcmp(argv[i], "--ways")) ways = 1;
    }
    test_scent();
    test_ground();
    test_hazards();
    test_help();
    test_gardens(ways);
    if (runs) bots(runs);
    printf(fails ? "%d FAILED\n" : "all rules hold\n", fails);
    return fails != 0;
}
