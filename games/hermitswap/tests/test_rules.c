/*
 * Hermit Swap: the rules alone (play.c, bot.c): the four ways to move, the swap, the beaches (each one passed without a
 * scratch, also by a thumb that is early or late), the balance.
 *   hermitswap_rules [runs]     runs: how many beaches a measure takes (default 200)
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hermitswap/LICENSE.
 */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail;
static void ok(int cond, const char *name)
{
    printf("  %s %s\n", cond ? "ok  " : "FAIL", name);
    if (!cond) fail = 1;
}

void rs_rng_seed(rs_rng *r, uint32_t seed) { r->s = seed ? seed : 1; }
uint32_t rs_rng_next(rs_rng *r)
{
    uint32_t x = r->s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return r->s = x;
}
int rs_rng_range(rs_rng *r, int n) { return n > 0 ? (int)(rs_rng_next(r) % (uint32_t)n) : 0; }

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static const char *const SHELL[SHELLS] = {"bare", "wheel", "cork", "bell"};
static const char *const SECTION[SECTIONS] = {"start", "urchins", "pool", "dunes", "walls", "gulls", "boards"};

/* a flat, empty beach with one shell on */
static void alone(world *w, int worn, int claw)
{
    world_init(w, 5);
    memset(w->th, 0, sizeof w->th);
    memset(w->h, 0, sizeof w->h);
    memset(w->water, 0, sizeof w->water);
    for (int i = 0; i < PEARLS; i++) w->pe[i].x = -1;
    w->gen_c = 1 << 24;
    w->c.worn = worn, w->c.claw = claw;
    w->tide = -100000 * 256;
}
static int seen;
static void steps(world *w, int n, int jump, int swap)
{
    input in = {jump, swap};
    while (n-- > 0) { world_step(w, in); seen |= w->events; }
}
static thing *add(world *w, int kind, int x, int y, int ww, int h)
{
    thing *t = &w->th[w->nth++ % THINGS];
    memset(t, 0, sizeof *t);
    t->kind = kind, t->id = w->nth, t->x = x, t->y = y, t->w = ww, t->h = h;
    return t;
}
static int apex(int worn, int hold)
{
    world w;
    alone(&w, worn, 0);
    steps(&w, 60, 0, 0);
    int top = 0;
    for (int i = 0; i < 90; i++) {
        steps(&w, 1, i < hold, 0);
        int up = BASE_Y - (int)(w.c.y >> 8);
        if (up > top) top = up;
    }
    return top;
}
static int walked(int worn, int frames)
{
    world w;
    alone(&w, worn, 0);
    steps(&w, 60, 0, 0);
    int x = (int)(w.c.x >> 8);
    steps(&w, frames, 0, 0);
    return (int)(w.c.x >> 8) - x;
}

/* runs of a bot; why they end; medians */
typedef struct result { int score, secs, bronze; } result;
static result measure(int level, int runs, int only)
{
    static int sc[2000], tm[2000];
    long pearls = 0, broken = 0, smashed = 0, swaps = 0, washed = 0;
    int medals[5] = {0}, short20 = 0, end[SECTIONS] = {0};
    static const int m[4] = MEDAL_SCORES;
    if (runs > 2000) runs = 2000;
    for (int r = 0; r < runs; r++) {
        world w;
        botmind b = {0};
        world_init(&w, 1000u + (uint32_t)r * 77u);
        while (!w.over_t && w.t < 900 * SEC) {
            input in = {0, 0};
            if (level >= 0) in = bot_decide(&w, &b, level);
            if (only >= 0) in.swap = w.c.worn != only && w.c.claw == only;   /* one shell and no other */
            world_step(&w, in);
        }
        sc[r] = w.score, tm[r] = w.t / SEC;
        pearls += w.pearls, broken += w.broken, smashed += w.smashed, swaps += w.swaps, washed += w.washed;
        short20 += w.t < 20 * SEC;
        const section *s = world_section(&w, 0);
        end[s ? s->kind : 0]++;
        int k = 0;
        while (k < 4 && sc[r] >= m[k]) k++;
        medals[k]++;
    }
    qsort(sc, (size_t)runs, sizeof sc[0], cmp);
    qsort(tm, (size_t)runs, sizeof tm[0], cmp);
    printf("       level %2d%s%s: %3d s (%d..%d), score %3d (%d..%d); a run: pearls %ld, swaps %ld, smashed %ld, shells lost %ld; "
           "the tide %ld%%; before 20 s %d; medals %d/%d/%d/%d/%d; ends:", level, only >= 0 ? " only " : "", only >= 0 ? SHELL[only] : "",
           tm[runs / 2], tm[runs / 10], tm[runs * 9 / 10], sc[runs / 2], sc[runs / 10], sc[runs * 9 / 10], pearls / runs, swaps / runs,
           smashed / runs, broken / runs, washed * 100 / runs, short20, medals[0], medals[1], medals[2], medals[3], medals[4]);
    for (int k = 0; k < SECTIONS; k++) if (end[k]) printf(" %s %d", SECTION[k], end[k]);
    printf("\n");
    result q = {sc[runs / 2], tm[runs / 2], runs - medals[0]};
    return q;
}

/* a crab without mistakes on a beach: how near the tide came (px), 0: it was scratched, or got stuck */
static int passes(uint32_t seed, int secs, int tide, int shift, int taste, int tell)
{
    world w;
    botmind b = {0, 0, 0, shift, taste};
    int close = TIDE_MAX, last = 0, stuck = 0;
    world_init(&w, seed);
    while (!w.over_t && !w.broken && !stuck && w.t < secs * SEC) {
        if (!tide) w.tide = w.c.x - TIDE_MAX * Q8_ONE;
        world_step(&w, bot_decide(&w, &b, 3));
        if (tide_gap(&w) < close) close = tide_gap(&w);
        if (w.t % 300) continue;
        stuck = (int)(w.c.x >> 8) < last + 100;
        last = (int)(w.c.x >> 8);
    }
    if (!w.over_t && !w.broken && !stuck) return close;
    const section *s = world_section(&w, 0);
    if (tell) printf("       beach %u: %s, wears %s at %d s, %s\n", (unsigned)seed, s ? SECTION[s->kind] : "-", SHELL[w.broken ? w.c.lost : w.c.worn], w.t / SEC,
                     stuck ? "stuck" : w.washed || (w.events & EV_TIDE) ? "the tide" : "a hit");
    return 0;
}

int main(int argc, char **argv)
{
    int runs = argc > 1 ? atoi(argv[1]) : 200;
    world w, v;

    /* four shells, four ways to move */
    int a[SHELLS], f[SHELLS], tap = apex(SH_NONE, 2);
    for (int s = 0; s < SHELLS; s++) a[s] = apex(s, 60), f[s] = walked(s, 120);
    printf("       jumps %d %d %d %d px (a tap, bare: %d), 2 s of walking %d %d %d %d px\n", a[0], a[1], a[2], a[3], tap, f[0], f[1], f[2], f[3]);
    ok(a[0] > a[1] && a[1] > a[3] && tap < a[0] * 2 / 3, "a bare crab jumps highest, a bell lowest; a tap is a small jump");
    ok(f[0] > f[2] && f[2] > f[3], "a bare crab is the fastest on the sand, a bell the slowest");
    alone(&w, SH_WHEEL, 0);
    for (int c = 40; c < 60; c++) w.h[c] = (int8_t)(w.h[c - 1] - 4);
    for (int c = 60; c < COLS; c++) w.h[c] = w.h[59];
    int top = 0;
    for (int i = 0; i < 400; i++) { steps(&w, 1, 0, 0); if (w.c.vx > top) top = (int)w.c.vx; }
    ok(top >= SMASH_V && w.c.vx < top, "a slope makes the wheel fast, and it slows down again");
    alone(&w, SH_CORK, 0);
    steps(&w, 30, 0, 0);
    int t0 = 0, t1 = 0;
    steps(&w, 1, 1, 0);
    while (w.c.air && t0 < 300) { steps(&w, 1, 1, 0); t0++; }
    steps(&w, 5, 0, 0), steps(&w, 1, 1, 0);
    while (w.c.air && t1 < 300) { steps(&w, 1, t1 < 20, 0); t1++; }
    ok(t0 > t1 + 15, "a cork glides while the button is held");

    /* the pools: the cork on top, the bell on the bottom, nobody stuck */
    for (int s = 0; s < SHELLS; s++) {
        alone(&w, s, 0);
        for (int c = 40; c < 90; c++) w.water[c] = 1, w.h[c] = (int8_t)(c < 47 ? -(c - 40) * 6 : c > 82 ? -(89 - c) * 6 : POOL_H);
        int deep = 0, t = 0;
        for (; t < 1200 && w.c.x < 760 * 256; t++) {
            steps(&w, 1, 0, 0);
            if (w.c.x > 450 * 256 && w.c.x < 550 * 256) deep = (int)(w.c.y >> 8) - WATER_Y;
        }
        printf("       a pool, %s: %d frames, %d px deep\n", SHELL[s], t, deep);
        ok(t < 1200 && (s == SH_CORK || s == SH_NONE ? deep < 16 : deep > 30), s == SH_CORK ? "the cork floats across" : s == SH_NONE ?
           "a bare crab swims" : "it walks along the bottom");
    }

    /* what stands in the way */
    for (int s = 0; s < SHELLS; s++) {
        alone(&w, s, 0);
        thing *t = add(&w, TH_WALL, 300, BASE_Y, 24, 64);
        seen = 0;
        steps(&w, 420, 0, 0);
        ok(w.c.x > 400 * 256 && (t->dead != 0) == (s == SH_BELL) && !!(seen & EV_CLIMB) == (s != SH_BELL),
           s == SH_BELL ? "the bell goes through a wall" : "the others climb it");
        alone(&w, s, 0);
        add(&w, TH_PLANK, 300, BASE_Y, 120, 26);
        seen = 0;
        steps(&w, 420, 0, 0);
        ok(w.c.x > 430 * 256 && !!(seen & EV_CLIMB) == (s != SH_NONE), s ? "a shell does not fit under the boardwalk" : "a bare crab goes under the boardwalk");
        alone(&w, s, 0);
        t = add(&w, TH_URCHIN, 300, BASE_Y, 12, 10);
        steps(&w, 300, 0, 0);
        ok(s == SH_NONE ? w.over_t > 0 : s == SH_BELL ? t->dead && w.c.worn == s : w.broken == 1 && w.c.worn == SH_NONE && !w.over_t,
           s == SH_NONE ? "an urchin: the end of a bare crab" : s == SH_BELL ? "... the bell crushes it" : "... it costs the shell");
    }
    alone(&w, SH_WHEEL, 0);
    thing *wall = add(&w, TH_WALL, 200, BASE_Y, 24, 32);
    w.c.vx = 780;
    steps(&w, 60, 0, 0);
    ok(wall->dead, "a fast wheel goes through a wall");
    alone(&w, SH_BELL, 0);
    add(&w, TH_URCHIN, 190, BASE_Y, 12, 10)->v = 0;
    steps(&w, 20, 0, 0), steps(&w, 1, 1, 0), steps(&w, 40, 0, 0);
    ok(w.smashed == 1 && w.broken == 0, "the bell's stroke clears the ground round it");

    /* the claw and the swap */
    alone(&w, SH_CORK, SH_BELL);
    add(&w, TH_SHELL, 300, BASE_Y, 16, 16)->v = SH_WHEEL;
    steps(&w, 200, 0, 0);
    ok(w.c.worn == SH_CORK && w.c.claw == SH_WHEEL, "the claw takes the shell it passes and drops the one it had");
    steps(&w, 1, 0, 1);
    ok(w.c.worn == SH_WHEEL && w.c.claw == SH_CORK, "a swap: the one on the back for the one in the claw");
    alone(&w, SH_BELL, SH_CORK);
    add(&w, TH_SHELL, 300, BASE_Y, 16, 16)->v = SH_BELL;
    steps(&w, 260, 0, 0);
    ok(w.c.worn == SH_BELL && w.c.claw == SH_CORK, "never two of a kind");
    alone(&w, SH_CORK, SH_NONE);
    steps(&w, 20, 0, 0), steps(&w, 1, 0, 1);
    ok(w.c.worn == SH_NONE && w.c.claw == SH_CORK, "with an empty claw: the crab is bare");
    alone(&w, SH_CORK, SH_BELL);
    add(&w, TH_SHELL, 300, BASE_Y, 16, 16)->v = SH_WHEEL;
    while (w.c.x < 262 * 256) steps(&w, 1, 0, 0);
    steps(&w, 40, 1, 0), steps(&w, 60, 0, 0);
    ok(w.c.claw == SH_BELL && w.c.x > 330 * 256, "a shell jumped over stays where it is");

    /* the right shell for a place makes its pearls dear; what hit the crab is known, and it lies clear of it */
    world_init(&w, 3);
    const section *pl = NULL, *du = NULL;
    for (int i = 0; i < w.nse; i++) if (w.se[i].kind == SE_POOL) pl = &w.se[i]; else if (w.se[i].kind == SE_DUNES) du = &w.se[i];
    for (int k = 0; k < 40 * SEC && !(pl && du); k++) {
        steps(&w, 1, 0, 0);
        for (int i = 0; i < w.nse && i < SECS; i++) if (w.se[i].kind == SE_POOL) pl = &w.se[i]; else if (w.se[i].kind == SE_DUNES) du = &w.se[i];
    }
    int dear = pl && du;
    if (dear) {
        int a = (pl->x0 + pl->x1) / 2, b = (du->x0 + du->x1) / 2;
        w.c.worn = SH_CORK, dear &= pearl_worth(&w, a) == PEARL_FIT && pearl_worth(&w, b) == 1;
        w.c.worn = SH_WHEEL, dear &= pearl_worth(&w, a) == 1 && pearl_worth(&w, b) == PEARL_FIT;
        w.c.worn = SH_BELL, dear &= pearl_worth(&w, a) == 1 && pearl_worth(&w, b) == 1;
        w.c.worn = SH_NONE, dear &= pearl_worth(&w, a) == PEARL_BARE;
    }
    ok(dear, "a pearl pays most with the shell the place is made for");
    alone(&w, SH_NONE, 0);
    add(&w, TH_URCHIN, 300, BASE_Y, 12, 10);
    for (int i = 0; i < 300 && w.over_t < 60; i++) steps(&w, 1, 0, 0);
    int32_t wave = w.tide;
    steps(&w, 200, 0, 0);
    ok(w.over_t && w.c.hit_x == 300 && 300 - (int)(w.c.x >> 8) > 20 && w.tide == wave, "the end: thrown clear of what did it, the tide stands still");

    /* the tide */
    alone(&w, SH_BELL, 0);
    w.tide = w.c.x - 30 * 256, w.t = 200 * SEC;
    steps(&w, 200, 0, 0);
    ok(w.broken >= 1 && !w.over_t && tide_gap(&w) > 60, "the tide takes even the bell, throws the crab ahead and draws back");
    alone(&w, SH_NONE, 0);
    w.tide = w.c.x - 11 * 256, w.t = 400 * SEC;
    w.c.vx = 0;
    steps(&w, 3, 0, 0);
    ok(w.over_t && w.washed, "it takes a bare crab out to sea");

    /* the beaches can be passed: a crab without mistakes walks each of them for two minutes, never scratched, never wet by
     * the tide, with the shells that lie there (it may try three tastes in shells); without the tide five minutes, also with
     * a thumb always 3 frames early or late */
    static const int shifts[4] = {0, 0, -3, 3};
    static const char *const says[4] = {"every beach can be passed for two minutes, without a scratch, ahead of the tide", "... and its hurdles for five",
                                        "... with a thumb 3 frames early", "... or 3 frames late"};
    for (int k = 0; k < 4; k++) {
        int hurt = 0, close = 9999, second = 0;
        for (int r = 0; r < runs; r++) {
            int passed = 0;
            for (int taste = 0; taste < (k ? 1 : 3) && !passed; taste++) {
                int near = passes(1u + (uint32_t)r * 131u, k ? 300 : 120, !k, shifts[k], taste, taste == (k ? 0 : 2));
                passed = near > 0;
                if (passed && near < close) close = near;
                second += taste == 1;
            }
            hurt += !passed;
        }
        printf("       %+d frames%s: %d beaches, not passed %d", shifts[k], k ? ", no tide" : "", runs, hurt);
        if (!k) printf(" (a second plan needed: %d); the tide never nearer than %d px", second, close);
        printf("\n");
        ok(!hurt, says[k]);
    }

    /* the invariants, over random buttons */
    int bad = 0;
    uint32_t r = 12345;
    for (int run = 0; run < 100; run++) {
        input in = {0, 0};
        world_init(&w, (uint32_t)run + 1);
        while (!w.over_t && w.t < 120 * SEC) {
            r = r * 1103515245u + 12345u;
            if ((r >> 16) % 12 == 0) in.jump = !in.jump;
            in.swap = (r >> 20) % 40 == 0;
            int x = (int)w.c.x;
            world_step(&w, in);
            int y = (int)(w.c.y >> 8);
            if (!bad && ((int)w.c.x < x || w.c.vx > TIDE_THROW || y > sand_y(&w, (int)(w.c.x >> 8)) + 1 || y < -200 || tide_gap(&w) > TIDE_MAX + 8))
                printf("       run %d, t %d: x %d->%d vx %d y %d sand %d gap %d worn %d\n", run, w.t, x, (int)w.c.x, (int)w.c.vx, y, sand_y(&w, (int)(w.c.x >> 8)), tide_gap(&w), w.c.worn);
            bad |= (int)w.c.x < x || w.c.vx > TIDE_THROW || y > sand_y(&w, (int)(w.c.x >> 8)) + 1 || y < -200;
            bad |= w.c.worn < 0 || w.c.worn >= SHELLS || w.c.claw < 0 || w.c.claw >= SHELLS || tide_gap(&w) > TIDE_MAX + 8;
        }
    }
    ok(!bad, "random buttons: the crab stays on the beach and never walks back");
    /* the rings hold what a screen shows: nothing on it is ever overwritten */
    int lost = 0;
    for (int run = 0; run < 40; run++) {
        botmind b = {0};
        world_init(&w, (uint32_t)run * 7 + 3);
        while (w.t < 200 * SEC && !w.over_t) {
            world_step(&w, bot_decide(&w, &b, 3));
            int x = (int)(w.c.x >> 8);
            lost |= w.nth > THINGS && w.th[w.nth % THINGS].x + w.th[w.nth % THINGS].w > x - 220;
            lost |= (w.npe > PEARLS && w.pe[w.npe % PEARLS].x > x - 220) * 2;
            lost |= (w.gen_c - COLS >= (x - 240) / 8) * 4;
        }
    }
    if (lost) printf("       lost: %d\n", lost);
    ok(!lost, "the beach behind the crab is only given up out of sight");
    world_init(&w, 42), world_init(&v, 42);
    botmind ba = {0}, bb = {0};
    for (int i = 0; i < 6000; i++) world_step(&w, bot_decide(&w, &ba, 1)), world_step(&v, bot_decide(&v, &bb, 1));
    ok(!memcmp(&w, &v, sizeof w), "the same seed and the same buttons: the same run");

    result none = measure(-1, runs, -1), q[3];
    for (int k = 0; k < 3; k++) q[k] = measure(k, runs, -1);
    result only[SHELLS];
    for (int s = 0; s < SHELLS; s++) only[s] = measure(1, runs, s);
    static const int m[4] = MEDAL_SCORES;
    ok(!none.bronze, "no buttons, no medal, on any beach");
    ok(q[0].score < q[1].score && q[1].score < q[2].score, "a better player scores more");
    ok(q[0].secs >= 50 && q[0].secs <= 110, "a first run lasts one to two minutes");
    ok(q[1].secs >= 90 && q[1].secs <= 200, "a good one two or three minutes");
    ok(q[0].bronze * 100 >= runs * 45 && q[0].bronze * 100 <= runs * 80, "a first run: bronze now and then, not always");
    ok(q[1].score >= m[1] && q[2].score >= m[2], "bronze within a few tries, silver for a good player, gold for a very good one");
    int best = 0;
    for (int s = 0; s < SHELLS; s++) if (only[s].score > best) best = only[s].score;
    ok(best < q[1].score * 85 / 100, "no single shell does as well as swapping");
    return fail;
}
