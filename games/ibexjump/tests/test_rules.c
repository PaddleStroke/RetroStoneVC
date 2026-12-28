/*
 * Ibex Ski Jump: the rules alone (play.c, bot.c): the hills, the push, the flight, the landings, the tour, the balance.
 *   ibexjump_rules [runs]
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/ibexjump/LICENSE.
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

/* the SDK's (sdk/src/rs_core.c) */
void rs_rng_seed(rs_rng *r, uint32_t seed) { r->s = seed ? seed : 0x2545F491u; }
uint32_t rs_rng_next(rs_rng *r)
{
    uint32_t x = r->s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return r->s = x;
}
int rs_rng_range(rs_rng *r, int n) { return n > 0 ? (int)(((uint64_t)rs_rng_next(r) * (uint32_t)n) >> 32) : 0; }

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

/* a pilot with no nerves, in still air: how: 0 all the way, 1 never lets go, 2 one somersault, 3 never touches the button,
 * 4 lets go too early, 5 no push at the lip */
static void fly(world *w, int stage, int how)
{
    world_init(w, 1, 5, NULL);
    world_start(w, stage);
    w->phase = PH_GATE;
    world_step(w, 1);
    int run_t = hill_get(w->hill)->run_t;
    while (w->phase == PH_RUN) world_step(w, how != 3 && how != 5 && run_t - w->ph_t <= 1);
    while (w->phase == PH_AIR) {
        const ibex *j = &w->j;
        int hold = (j->lean + j->lean_v * 8) / 256 < LEAN_BEST, high = world_height(w);
        if (how != 1 && high < 18 && j->air_t > 40) hold = 0;
        if (how == 1) hold = 1;
        if (how == 2 && !j->flips && j->air_t > 40) hold = 0;
        if (how == 3) hold = 0;
        if (how == 4 && j->air_t > 40 && high < 60) hold = 0;
        if (how == 5 && j->air_t < 9) hold = 0;
        w->ph1 = w->ph2 = w->ph3 = 0;
        world_step(w, hold);
    }
}
static int length(const world *w) { return METRES(w->j.x / Q12_ONE - hill_defs[w->hill].run); }

/* whole tours of a bot; medians. wall: the hill, up to the second gorge, where the most of those who get there end, in 100 */
static int wall;
static void measure(int level, int runs, int *score, int *secs)
{
    static int sc[1000], tm[1000], hl[1000];
    static world w;
    static const int m[4] = MEDAL_SCORES;
    long flips = 0, teles = 0, jumps = 0, perfect = 0;
    int medals[5] = {0}, lost_on[HILLS] = {0}, end_at[2 * HILLS] = {0};
    for (int r = 0; r < runs; r++) {
        world_init(&w, 1, 1000u + (uint32_t)r * 77u, NULL);
        while (!w.over_t && w.t < 1800 * SEC) {
            world_step(&w, bot_decide(&w, level));
            if (w.events & EV_LOST) { lost_on[w.hill]++; if (w.stage < 2 * HILLS) end_at[w.stage]++; }
        }
        sc[r] = w.p[0].score, tm[r] = w.t / SEC, hl[r] = w.stage;
        flips += w.p[0].flips, teles += w.p[0].teles, jumps += w.p[0].jumps, perfect += w.p[0].perfects;
        int k = 0;
        while (k < 4 && sc[r] >= m[k]) k++;
        medals[k]++;
    }
    qsort(sc, (size_t)runs, sizeof sc[0], cmp);
    qsort(tm, (size_t)runs, sizeof tm[0], cmp);
    qsort(hl, (size_t)runs, sizeof hl[0], cmp);
    printf("       level %d: %3d s (%d..%d), score %4d (%d..%d), hills %d (%d..%d); telemarks %ld%%, somersaults %ld%%, perfect %ld%% of the "
           "jumps; lost per hill %d %d %d %d %d %d; medals %d/%d/%d/%d/%d\n",
           level, tm[runs / 2], tm[runs / 10], tm[runs * 9 / 10], sc[runs / 2], sc[runs / 10], sc[runs * 9 / 10], hl[runs / 2],
           hl[runs / 10], hl[runs * 9 / 10], teles * 100 / jumps, flips * 100 / jumps, perfect * 100 / jumps, lost_on[0], lost_on[1],
           lost_on[2], lost_on[3], lost_on[4], lost_on[5], medals[0], medals[1], medals[2], medals[3], medals[4]);
    printf("       ... ends on the hills of the first two rounds:");
    wall = 0;
    for (int i = 0, left = runs; i < 2 * HILLS; left -= end_at[i++]) {
        printf("%s %d", i == HILLS ? " |" : "", end_at[i]);
        if (i < 2 * HILLS - 2 && left >= runs / 10 && end_at[i] * 100 / left > wall) wall = end_at[i] * 100 / left;
    }
    printf("\n");
    *score = sc[runs / 2];
    *secs = tm[runs / 2];
}

int main(int argc, char **argv)
{
    static world w, v;
    int runs = argc > 1 ? atoi(argv[1]) : 300, bad = 0;
    if (runs < 10) runs = 10;
    if (runs > 1000) runs = 1000;

    /* the hills: always down, three flags a beat apart, the table long enough */
    for (int i = 0; i < HILLS; i++) {
        const hill *h = hill_get(i);
        for (int x = 1; x < HILL_W; x++) bad |= h->y[x] <= h->y[x - 1];
        bad |= h->run_t < 4 * BEAT || h->run_t > 200 || h->mark_x[0] <= 0 || h->mark_x[1] <= h->mark_x[0] || h->mark_x[2] <= h->mark_x[1] || h->mark_x[2] >= h->lip;
        bad |= h->lip + PX_OF(hill_defs[i].par * 13 / 10) > HILL_W - HILL_UP - 300;
    }
    ok(!bad, "six hills: always down, three flags before each lip, room beyond a very long jump");

    /* the flight */
    int far[HILLS];
    bad = 0;
    for (int i = 0; i < HILLS; i++) {
        fly(&w, i, 0);
        far[i] = w.metres;
        bad |= w.land != LD_TELE || !w.perfect || w.metres < hill_defs[i].par;
    }
    printf("       a flight without a fault: %d %d %d %d %d %d m\n", far[0], far[1], far[2], far[3], far[4], far[5]);
    ok(!bad, "a flight without a fault goes past the hill's par, ends in a telemark and is perfect");
    int cost = 0;
    bad = 0;
    for (int i = 0; i < HILLS; i++) { fly(&w, i, 5); bad |= length(&w) >= far[i]; cost += far[i] - length(&w); }
    printf("       no push at the lip: %d m shorter\n", cost / HILLS);
    ok(!bad && cost / HILLS >= 5, "without the push at the lip every hill is shorter");
    fly(&w, 0, 1);
    printf("       held all the way in the meadow: %d m, landing %d, lean %d\n", length(&w), w.land, w.j.lean / 256);
    ok(w.land == LD_BELLY && w.beat && w.pts_land == 0, "the meadow forgives: held all the way, on its belly past the mark");
    bad = 0;
    for (int i = 1; i < HILLS; i++) { fly(&w, i, 1); bad |= length(&w) > far[i] * 9 / 10; }
    ok(!bad, "... on the others the nose goes down");
    fly(&w, 1, 2);
    ok(w.j.flips == 1 && w.pts_flip == PTS_FLIP && w.land < LD_CRASH && w.metres < far[1], "a somersault pays, and costs metres");
    fly(&w, 1, 3);
    ok(w.j.jumped == 0 && !w.beat && w.events & EV_LOST && !w.over_t, "a button never touched in the air: short of the flag");
    int stop = METRES(w.j.x / Q12_ONE - hill_defs[1].run);
    int still = 0, was = -1;                            /* frames it has sat there when the results come */
    while (!w.over_t && w.t < 60 * SEC) {
        world_step(&w, 0), stop = METRES(w.j.x / Q12_ONE - hill_defs[1].run);
        still = w.j.x / Q12_ONE == was ? still + 1 : 0, was = w.j.x / Q12_ONE;
    }
    printf("       the results %d frames after the landing, %d after it came to rest\n", w.ph_t, still);
    ok(stop < w.mark && w.over_t && still >= 30 && still <= 80, "... it comes to a stop short of the flag, and that is the end of the tour");
    world_init(&w, 1, 5, NULL);                         /* on its belly on the flat, past the flag: no metres, and it tumbles on */
    world_start(&w, 1);
    w.phase = PH_AIR, w.j.held = 1, w.j.air_t = 60, w.j.lean = LEAN_BEST * 256, w.j.vx = 4 * Q12_ONE, w.j.vy = 2 * Q12_ONE;
    int past = hill_get(1)->lip + PX_OF(hill_defs[1].k * 18 / 10);
    w.j.x = past * Q12_ONE, w.j.y = (hill_y(hill_get(1), past) - 2) * Q12_ONE;
    while (w.phase == PH_AIR) world_step(&w, 1);
    int fell = w.j.x / Q12_ONE;
    while (!w.over_t && w.t < 60 * SEC) world_step(&w, 0);
    ok(w.land == LD_CRASH && !w.metres && w.over_t && w.j.x / Q12_ONE > fell + 40, "a fall past the flag has no metres, tumbles on, and is the end too");
    fly(&w, 1, 0);
    int before = w.p[0].score - w.metres - PTS_TAKEOFF - w.pts_air - PTS_TELE - PTS_PERFECT;
    while (w.phase != PH_PAN && w.t < 60 * SEC) world_step(&w, 0);
    ok(!before && !w.over_t && w.stage == 2, "past the flag: the next hill; without a fault: 20 points more");
    int first = -1, last = 0, early = 0;                /* the push: how many frames are a full one, and one too early */
    for (int at = 40; at >= -12; at--) {
        world_init(&w, 1, 5, NULL);
        w.phase = PH_GATE;
        world_step(&w, 1);
        int run_t = hill_get(0)->run_t, t = 0;
        while (!w.j.jumped && t < run_t + 12) {
            t++;
            world_step(&w, t == run_t - at);
            if (w.events & EV_EARLY) early = at;
        }
        if (w.pts_take == PTS_TAKEOFF) { if (first < 0) first = at; last = at; }
    }
    printf("       the push is full from %d frames before the lip to %d\n", first, last);
    ok(first - last >= 3 && first - last <= 6 && early > TK_EARLY, "the push has room for a phone's delay; one far too early is heard and does nothing");
    fly(&w, 1, 4);
    ok(w.land == LD_CLEAN && w.pts_land == PTS_CLEAN && w.metres < far[1], "let go too early: a clean landing, no telemark, shorter");

    /* the tour: nobody at the button: the first hill forgives even that, the second does not */
    world_init(&w, 1, 9, NULL);
    while (!w.over_t && w.t < 400 * SEC) world_step(&w, 0);
    printf("       nobody plays: the tour ends after %d s\n", w.t / SEC);
    ok(w.over_t && w.stage == 1 && w.t > 25 * SEC, "nobody plays: a hop past the first flag, the second hill is lost: the end");

    /* friends: each one jumps on each hill, one tour, the best of the hill is the mark */
    world_init(&w, 3, 21, NULL);
    int seen[MAX_PLAYERS] = {0}, order = 1;
    while (!w.over_t && w.t < 1200 * SEC) {
        world_step(&w, bot_decide(&w, w.who));
        if (w.events & (EV_LAND | EV_CRASH)) {
            seen[w.who]++;
            int top = 0;
            for (int p = 0; p < 3; p++) if (w.p[p].jumps == seen[w.who] && w.p[p].metres[w.hill] > top) top = w.p[p].metres[w.hill];
            order &= w.mark == top;
        }
    }
    ok(w.over_t && seen[0] == HILLS && seen[1] == HILLS && seen[2] == HILLS && order, "three friends: six hills each, in turn, the best jump is the mark");
    printf("       three friends: %d s, %d %d %d\n", w.t / SEC, w.p[0].score, w.p[1].score, w.p[2].score);

    /* random hands */
    bad = 0;
    uint32_t r = 12345;
    for (int run = 0; run < 40; run++) {
        world_init(&w, 1 + run % 4, (uint32_t)run + 1, NULL);
        world_start(&w, run % 20);
        int held = 0;
        while (!w.over_t && w.t < 200 * SEC) {
            r = r * 1103515245u + 12345u;
            if ((r >> 16) % 25 == 0) held = !held;
            world_step(&w, held);
            int x = w.j.x / Q12_ONE;
            bad |= x < 0 || x > HILL_W - HILL_UP - 290 || w.j.vx < 0 || w.j.lean < 0 || w.j.lean > LEAN_MAX * 256;
            bad |= w.phase == PH_AIR && w.j.air_t > 1200;
            bad |= w.p[w.who].score < 0;
        }
    }
    ok(!bad, "random hands: the ibex stays on the hill, every jump ends");
    world_init(&w, 1, 42, NULL), world_init(&v, 1, 42, NULL);
    for (int i = 0; i < 6000; i++) world_step(&w, bot_decide(&w, 1)), world_step(&v, bot_decide(&v, 1));
    ok(!memcmp(&w, &v, sizeof w), "the same seed and the same button: the same tour");

    int s[3], t[3];
    static const int m[4] = MEDAL_SCORES;
    for (int i = 0; i < 3; i++) {
        measure(i, runs, &s[i], &t[i]);
        if (!i) ok(wall <= 50, "no hill before the second gorge is a wall: a beginner gets past each one every other time");
    }
    ok(s[0] < s[1] && s[1] < s[2], "a better player scores more");
    ok(t[0] >= 40 && t[0] <= 65, "a first tour lasts 40 to 65 s");
    ok(t[1] >= 120 && t[1] <= 240, "a good one two to four minutes");
    ok(s[0] >= m[0] && s[1] >= m[1] && s[2] >= m[2], "bronze on a first tour or the next, silver for a good player, gold for a very good one");
    return fail;
}
