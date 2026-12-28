/*
 * Capybara Ferry: the rules alone (play.c, bot.c): the invariants, the habits, the balance.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/capybaraferry/LICENSE.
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

/* runs of a bot (level -1: nobody touches anything); medians */
static void measure(int players, int level, int runs, int *score, int *secs)
{
    static int sc[400], tm[400];
    long fruit = 0, fares = 0, resc = 0;
    int medals[5] = {0};
    static const int m[4] = MEDAL_SCORES;
    for (int r = 0; r < runs; r++) {
        world w;
        world_init(&w, players, 1000u + (uint32_t)r * 77u);
        while (!w.over_t && w.t < 900 * SEC) {
            input in[MAX_PLAYERS] = {{0}, {0}};
            for (int p = 0; p < players && level >= 0; p++) bot_decide(&w, p, level, &in[p]);
            world_step(&w, in);
        }
        sc[r] = w.c[0].score;
        tm[r] = w.t / SEC;
        fruit += w.c[0].fruit; fares += w.fares; resc += w.c[0].rescues;
        int k = 0;
        while (k < 4 && sc[r] >= m[k]) k++;
        medals[k]++;
    }
    qsort(sc, (size_t)runs, sizeof sc[0], cmp);
    qsort(tm, (size_t)runs, sizeof tm[0], cmp);
    printf("       %d player%s, level %2d: %3d s (%d..%d), score %3d (%d..%d); fruit %ld, fares %ld, rescues %ld a run; medals %d/%d/%d/%d/%d\n",
           players, players > 1 ? "s" : " ", level, tm[runs / 2], tm[runs / 10], tm[runs * 9 / 10], sc[runs / 2], sc[runs / 10],
           sc[runs * 9 / 10], fruit / runs, fares / runs, resc / runs, medals[0], medals[1], medals[2], medals[3], medals[4]);
    *score = sc[runs / 2];
    *secs = tm[runs / 2];
}

/* a world with one passenger of a kind aboard, and nothing on the river */
static void alone(world *w, int kind, int x)
{
    world_init(w, 1, 5);
    w->gen_at = 1 << 28;
    w->p[0].kind = kind;
    w->p[0].state = PS_SIT;
    w->p[0].x = w->p[0].home = x * Q8_ONE;
    w->p[0].stay = 9;
}

static void steps(world *w, int n, int dx)
{
    input in[MAX_PLAYERS] = {{dx}, {0}};
    while (n-- > 0) world_step(w, in);
}

int main(void)
{
    world w, v;
    alone(&w, K_DUCK, -40);
    w.p[0].state = PS_NONE;
    steps(&w, 300, 0);
    ok(w.tilt / Q8_ONE == 0, "an empty raft with the capybara in the middle is level");
    steps(&w, 40, 1);
    ok(w.tilt > 0 && w.c[0].x > 0, "the capybara walks right, the raft leans right");
    steps(&w, 600, 1);
    ok(w.c[0].x == DECK_R * Q8_ONE && w.tilt / Q8_ONE < SLIDE_TILT, "alone at the edge it never tips the raft too far");

    alone(&w, K_DUCK, -40);
    steps(&w, 200, 0);
    ok(w.p[0].x == -40 * Q8_ONE && w.tilt < 0, "a duck stays where it sits, and its side goes down");
    alone(&w, K_FROG, -30);
    int hops = 0;
    for (int i = 0; i < FROG_EVERY * 3 + 90; i++) { steps(&w, 1, 0); hops += (w.events & EV_HOP) != 0; }
    ok(hops == 3 && w.p[0].x == 30 * Q8_ONE, "a frog hops to the other side, and back, and over again");
    alone(&w, K_GOAT, -40);
    steps(&w, 60, -1);
    steps(&w, 300, 0);
    ok(w.p[0].x > -20 * Q8_ONE, "a goat climbs away from the low side");
    alone(&w, K_PIG, -40);
    steps(&w, 190, 1);
    ok(w.p[0].x > 25 * Q8_ONE, "a pig follows the capybara");
    alone(&w, K_SLOTH, 40);
    w.sight_at = 60, w.sight_side = -1;
    v = w;
    v.p[0].kind = K_DUCK;
    steps(&w, 280, 0);
    steps(&v, 280, 0);
    ok(w.p[0].x == 40 * Q8_ONE && v.p[0].x < 0, "a dolphin: the duck goes over to look, the sloth sleeps on");

    /* the whole raft goes over to look at the dolphin: that alone never tips it */
    alone(&w, K_DUCK, 0);
    for (int i = 0; i < 7; i++) {
        w.p[i] = w.p[0];
        w.p[i].x = w.p[i].home = (i * 12 - 36) * Q8_ONE;
    }
    w.sight_at = 30, w.sight_side = 1;
    int most = 0;
    for (int i = 0; i < 500; i++) { steps(&w, 1, 0); if (w.tilt / Q8_ONE > most) most = (int)(w.tilt / Q8_ONE); }
    ok(most > SIGHT_LEAN / 2 && most < SLIDE_TILT, "a full raft runs to look at the dolphin: it leans, nobody slides");
    if (most >= SLIDE_TILT) printf("       (it leans %d)\n", most);

    /* a steep raft: they slide, cling to its end, and climb back when it is level again, or fall in: over */
    alone(&w, K_HIPPO, 48);
    w.t = CLING_SOON;
    int seen = 0, t = 0;
    for (; t < 600 && !(seen & EV_CLING); t++) { steps(&w, 1, 1); seen |= w.events; }
    ok((seen & EV_SLIDE) && w.p[0].state == PS_CLING && !w.over_t, "a hippo and the capybara on one side: it slides and clings to the raft");
    int saved = 0;
    for (int kind = 0; kind < K_COUNT; kind++) {        /* a phone and a thumb are 15 frames late, the capybara is at the wrong end */
        alone(&v, kind, 0);
        v.t = CLING_SOON;
        v.p[0] = (passenger){.state = PS_CLING, .kind = kind, .side = 1, .x = CLING_X * Q8_ONE};
        v.c[0].x = DECK_R * Q8_ONE;
        v.tilt = 900 * Q8_ONE;
        steps(&v, 15, 1);
        for (t = 0; t < CLING_T && v.p[0].state == PS_CLING; t++) steps(&v, 1, -1);
        saved += v.p[0].state == PS_SIT && !v.over_t;
    }
    ok(saved == K_COUNT, "whoever it is, 15 frames late and from the wrong end: the capybara can still save it");
    v = w;
    steps(&v, CLING_T - 1, 1);
    ok(!v.over_t, "nothing is done: still there one frame before its time is up");
    steps(&v, 1, 1);
    ok(v.over_t && (v.events & EV_OVER) && v.p[0].state == PS_SWIM, "... then it is in the water, and the trip is over: one mistake");
    w.c[0].buoy = 1;
    steps(&w, CLING_T, 1);
    ok(!w.over_t && !w.c[0].buoy && w.c[0].rescues == 1, "a lifebuoy worn by the capybara takes that one fall");
    steps(&w, BUOY_WAIT + JUMP_T, -1);
    ok(w.p[0].state == PS_SIT, "... and brings the hippo back aboard");
    alone(&w, K_DUCK, -10);
    w.it[0] = (item){.kind = IT_BUOY, .side = 1, .at = 60};
    steps(&w, 90, 1);
    ok(w.c[0].buoy == 1, "a lifebuoy is taken from the edge, and worn");

    /* who jumps aboard never makes a raft that the capybara cannot level */
    int heavy = 0, boarded = 0;
    for (int run = 0; run < 40; run++) {
        world_init(&w, 1, (uint32_t)run * 13 + 3);
        while (!w.over_t && w.t < 200 * SEC) {
            int was[PASS_MAX];
            for (int i = 0; i < PASS_MAX; i++) was[i] = w.p[i].state;
            input in[MAX_PLAYERS] = {{0}, {0}};
            bot_decide(&w, 0, 1, &in[0]);
            world_step(&w, in);
            int fresh = 0, sum = 0, old = 0;
            for (int i = 0; i < PASS_MAX; i++) {
                if (!w.p[i].state || w.p[i].state == PS_LEAVE || w.p[i].state == PS_SWIM) continue;
                int kg = (int)(w.p[i].home / Q8_ONE) * kind_weight[w.p[i].kind], in_now = w.p[i].state == PS_BOARD && was[i] == PS_NONE;
                sum += kg;
                if (in_now) fresh++;
                else old += kg;
            }
            boarded += fresh;
            heavy += fresh && !(w.events & EV_HOP) && abs(sum) > CAPY_W * DECK_R && abs(sum) > abs(old);
        }
    }
    ok(boarded > 300 && !heavy, "whoever jumps aboard sits where the capybara can still level the raft");

    /* nobody at the oars: the trip ends, not too soon; nor does a finger held down from the start end it at once */
    int first = 1 << 20, held = 1 << 20;
    for (int run = 0; run < 100; run++) {
        world_init(&w, 1, (uint32_t)run * 7 + 9);
        while (!w.over_t && w.t < 300 * SEC) steps(&w, 1, 0);
        if (w.t < first) first = w.t;
        world_init(&w, 1, (uint32_t)run * 7 + 9);
        while (!w.over_t && w.t < 300 * SEC) steps(&w, 1, run & 1 ? 1 : -1);
        if (w.t < held) held = w.t;
    }
    printf("       nobody moves: the soonest end of 100 trips after %d s; held to one edge: %d s\n", first / SEC, held / SEC);
    ok(first > 15 * SEC, "a capybara that never moves loses a passenger, but not in the first 15 seconds");
    ok(held > 7 * SEC / 2, "held to one edge from the first frame: not in the first 3.5 seconds");

    /* a capybara that sits at one edge and pulls everybody out again and again: no way to last */
    int lazy = 0;
    for (int run = 0; run < 20; run++) {
        world_init(&w, 1, (uint32_t)run * 31 + 2);
        while (!w.over_t && w.t < 900 * SEC) steps(&w, 1, 1);
        lazy += w.t;
    }
    printf("       held to one edge: the trip ends after %d s\n", lazy / 20 / SEC);
    ok(lazy / 20 < 90 * SEC, "sitting at one edge is no way to last");

    /* the invariants, over random play */
    int bad = 0;
    uint32_t r = 12345;
    for (int run = 0; run < 60; run++) {
        world_init(&w, 1 + run % 2, (uint32_t)run + 1);
        input in[MAX_PLAYERS] = {{0}, {0}};
        while (!w.over_t && w.t < 200 * SEC) {
            r = r * 1103515245u + 12345u;
            if ((r >> 16) % 30 == 0) in[(r >> 8) & 1].dx = (int)((r >> 20) % 3) - 1;
            world_step(&w, in);
            for (int k = 0; k < w.players; k++) bad |= abs((int)w.c[k].x) > DECK_R * Q8_ONE || w.c[k].stack > STACK_MAX;
            bad |= abs((int)w.tilt) > TILT_MAX * Q8_ONE;
            for (int i = 0; i < PASS_MAX; i++)
                bad |= (w.p[i].state == PS_SIT || w.p[i].state == PS_SLIDE || w.p[i].state == PS_CLING) && abs((int)w.p[i].x) > FALL_R * Q8_ONE;
        }
    }
    ok(!bad, "random play: everybody stays on the deck or in the water, never elsewhere");
    world_init(&w, 1, 42), world_init(&v, 1, 42);
    for (int i = 0; i < 4000; i++) {
        input a[MAX_PLAYERS] = {{0}, {0}}, b[MAX_PLAYERS] = {{0}, {0}};
        bot_decide(&w, 0, 1, &a[0]), bot_decide(&v, 0, 1, &b[0]);
        world_step(&w, a), world_step(&v, b);
    }
    ok(!memcmp(&w, &v, sizeof w), "the same seed and the same play: the same world");

    int s0, s1, s2, t0, t1, t2, s, tt;
    measure(1, -1, 200, &s, &tt);
    measure(1, 0, 200, &s0, &t0);
    measure(1, 1, 200, &s1, &t1);
    measure(1, 2, 200, &s2, &t2);
    measure(2, 0, 200, &s, &tt);
    ok(tt >= 45 && s >= 35, "two first-time players on one raft last about as long as one");
    measure(2, 1, 100, &s, &tt);
    ok(tt >= 120, "two good ones longer");
    ok(s0 < s1 && s1 < s2, "a better player scores more");
    ok(t0 >= 40 && t0 <= 75, "a first trip lasts about a minute");
    ok(t1 >= 120 && t1 <= 240, "a good one two to four");
    static const int m[4] = MEDAL_SCORES;
    ok(s0 >= m[0] * 4 / 5 && s0 < m[1] && s1 >= m[1] && s1 < m[3], "bronze on every second first trip, silver for a good player, gold and pearl to come back for");
    return fail;
}
