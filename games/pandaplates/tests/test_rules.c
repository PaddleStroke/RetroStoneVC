/*
 * Panda Plates: the rules alone (src/play.c, src/bot.c), no screen. The promises of DESIGN.md: the wobble says exactly
 * how long a plate has left, the opening waits for a beginner, saving pays the risk, the catch, the star, the bravo, one
 * broken plate is the end and can always be prevented; then the bots' runs: how long they last and what they score (the medals are set on them).
 *   pandaplates_rules [runs]      runs > 0: the balance table over that many seeds
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pandaplates/LICENSE.
 */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the SDK's RNG and the screen are not linked: the same xorshift32 */
void rs_rng_seed(rs_rng *r, uint32_t seed) { r->s = seed ? seed : 0x2545F491u; }
uint32_t rs_rng_next(rs_rng *r) { r->s ^= r->s << 13; r->s ^= r->s >> 17; r->s ^= r->s << 5; return r->s; }
int rs_rng_range(rs_rng *r, int n) { return n > 0 ? (int)(((uint64_t)rs_rng_next(r) * (uint32_t)n) >> 32) : 0; }

static int fails;
static void check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}
static const input NONE[MAX_PLAYERS] = {{0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}};

/* a world with one plate on pole i and nothing else to come */
static void one_plate(world *w, int i, int32_t spin, int t)
{
    world_init(w, 1, 5);
    for (int k = 0; k < POLES; k++) { memset(&w->pl[k], 0, sizeof w->pl[k]); w->pl[k].pop_t = 1000; }
    w->pl[i].state = PS_SPIN;
    w->pl[i].spin = spin;
    w->t = t;
    w->wait = w->dish_wait = w->star_wait = w->bravo_wait = 1 << 28;
}

static void test_wobble(void)
{
    int ok = 1;
    static const int secs[4] = {0, 60, 150, 400};
    for (int k = 0; k < 4; k++)
        for (int dish = 0; dish < 3; dish++) {
            world w;
            one_plate(&w, 5, SPIN_FULL, secs[k] * SEC);
            w.pl[5].dish = dish;
            w.pl[5].dish_t = ARRIVE_T;
            int at[4] = {0, -1, -1, -1}, f = 0;
            while (w.pl[5].state == PS_SPIN && f < 5000) {
                int l = plate_level(&w, 5);
                if (at[l] < 0) at[l] = f;
                w.h[0].x = pole_x(0) * Q8_ONE;
                world_step(&w, NONE);
                f++;
            }
            static const int want[4] = {0, LEFT_1, LEFT_2, LEFT_3};
            for (int l = 1; l < 4; l++) {
                int left = f - at[l], full = at[l] == 0;                /* a short life starts at that level already */
                if (!full && (left < want[l] - 12 || left > want[l] + 12)) {
                    ok = 0;
                    printf("       %d s, dish %d: level %d comes %d frames before the fall\n", secs[k], dish, l, left);
                }
            }
        }
    check(ok, "the wobble's levels come 5, 3 and 1.5 s before the fall (+-0.2 s), at any time, whatever the plate carries");
}

static void test_save(void)
{
    world w;
    int pts[4];
    static const int left[4] = {LEFT_1 + 60, LEFT_2 + 40, LEFT_3 + 30, 40};
    for (int l = 0; l < 4; l++) {
        one_plate(&w, 3, 0, 0);
        w.pl[3].spin = SPIN_FULL / world_life(&w) * left[l];
        input in[MAX_PLAYERS];
        memcpy(in, NONE, sizeof in);
        in[0].target = 3;
        for (int f = 0; f < 90; f++) { world_step(&w, in); in[0].target = -1; }
        pts[l] = w.h[0].score;
    }
    check(pts[1] == 1 && pts[2] == 2 && pts[3] == 3, "a save pays the wobble: 1, 2, 3 points");
    one_plate(&w, 3, SPIN_FULL * 6 / 10, 0);
    input in[MAX_PLAYERS];
    memcpy(in, NONE, sizeof in);
    in[0].a = 1;
    for (int f = 0; f < 200; f++) world_step(&w, in);
    check(w.h[0].score == 0 && w.pl[3].spin > SPIN_FULL * 95 / 100, "a plate over half its spin pays nothing (no milking)");
    /* the pad and the tap are worth the same */
    world a, b;
    one_plate(&a, 6, SPIN_FULL / 4, 0);
    b = a;
    int fa = 0, fb = 0;
    for (memcpy(in, NONE, sizeof in), in[0].target = 6; !a.h[0].score && fa < 400; fa++) { world_step(&a, in); in[0].target = -1; }
    for (memcpy(in, NONE, sizeof in); !b.h[0].score && fb < 400; fb++) {
        in[0].dx = b.h[0].x < (pole_x(6) - POLE_DX / 2 + 1) * Q8_ONE;
        in[0].a = !in[0].dx;
        world_step(&b, in);
    }
    check(fa < 400 && abs(fa - fb) <= 2, "the pad (run, hold A) saves a plate as fast as a tap");
}

static void test_fall(void)
{
    world w;
    one_plate(&w, 3, 2, 0);
    int f = 0;
    while (w.pl[3].state != PS_TOSS && f < 200) { world_step(&w, NONE); f++; }
    check(f < 200 && !w.over_t && w.h[0].catches == 1, "a panda under a falling plate catches it");
    for (f = 0; f < TOSS_T + 2; f++) world_step(&w, NONE);
    check(w.pl[3].state == PS_SPIN && w.h[0].score == 0, "... and it spins again, for no points");
    one_plate(&w, 7, 2, 0);
    for (f = 0; f < 60; f++) world_step(&w, NONE);
    check(w.over_t && w.broken == 7 && w.pl[7].state == PS_BROKEN, "nobody under it: it breaks, and the show is over");
    /* fair: a plate that has just begun to rattle is saved, or caught, from the other end of the stage */
    input in[MAX_PLAYERS];
    int ok = 1;
    for (int dish = 0; dish < 3; dish++) {
        one_plate(&w, 7, 0, 60 * SEC);
        w.pl[7].dish = dish, w.pl[7].dish_t = ARRIVE_T, w.pl[7].saves = DISH_SAVES;
        w.pl[7].spin = SPIN_FULL / world_life(&w) * LEFT_3;
        w.h[0].x = pole_x(0) * Q8_ONE;
        memcpy(in, NONE, sizeof in);
        in[0].target = 7;
        for (f = 0; f < 240; f++) { world_step(&w, in); in[0].target = -1; }
        ok &= !w.over_t && w.pl[7].state == PS_SPIN;
    }
    check(ok, "a plate that begins to rattle can be reached from the other end of the stage");
    /* the star: taken by a shake to the top, also from a calm plate; it sets every plate spinning */
    for (int calm = 0; calm < 2; calm++) {
        one_plate(&w, 2, calm ? SPIN_FULL * 8 / 10 : SPIN_FULL / 3, 0);
        w.pl[2].star = 1;
        w.pl[6].state = PS_SPIN, w.pl[6].spin = SPIN_FULL / 3;
        memcpy(in, NONE, sizeof in);
        in[0].target = 2;
        int32_t rest = 0;
        for (f = 0; f < 90; f++) {
            world_step(&w, in);
            in[0].target = -1;
            if (w.ev[2] & EV_CALM) rest = w.pl[6].spin;
        }
        check(!w.pl[2].star && w.calm > STAR_CALM - 90 && w.pl[6].spin == rest && w.h[0].score >= STAR_BONUS,
              calm ? "... from a calm plate too" : "a star taken: no plate slows down for a while");
    }
    world_init(&w, 1, 7);
    for (f = 0; f < 60 * SEC && !w.over_t; f++) world_step(&w, NONE);
    check(f > 7 * SEC && f < 20 * SEC, "doing nothing lasts 7 to 20 seconds");
    printf("       (%d.%d s)\n", f / SEC, f % SEC / 6);
}

/* 2 to 4 players: a plate has one panda's flag, and only that one is out when it breaks */
static void test_together(void)
{
    world w;
    int fair = 1, alone = 1, on = 1, left = 1, last = 1, slow = 1;
    for (int n = 2; n <= MAX_PLAYERS; n++) {
        int own[MAX_PLAYERS] = {0}, lo = 99, hi = 0, f = 0, who = -1;
        world_init(&w, n, 11);
        for (int i = 0; i < POLES; i++) if (w.pl[i].state != PS_EMPTY) own[w.pl[i].owner]++;
        for (int k = 0; k < n; k++) lo = own[k] < lo ? own[k] : lo, hi = own[k] > hi ? own[k] : hi;
        fair &= lo >= 1 && hi - lo <= 1;
        while (w.broken < 0 && f < 60 * SEC) world_step(&w, NONE), f++;
        slow &= f > 6 * SEC;
        for (int k = 0; k < n; k++) if (w.h[k].out) who = who < 0 ? k : 99;
        alone &= who >= 0 && who < n && w.pl[w.broken].owner == who && w.h[who].state == HS_DOWN;
        on &= !w.over_t && world_alive(&w) == n - 1;
        input in[MAX_PLAYERS];
        memcpy(in, NONE, sizeof in);
        int32_t x = w.h[who].x;
        in[who].dx = 1, in[who].a = 1;
        for (f = 0; f < WRECK_T + 20 && !w.over_t; f++) world_step(&w, in);
        left &= w.h[who].x == x && w.h[who].score == 0;
        for (int i = 0; i < POLES; i++)
            left &= w.pl[i].state == PS_EMPTY || w.pl[i].state == PS_BROKEN || !w.h[w.pl[i].owner].out;
        for (f = 0; f < 200 * SEC && !w.over_t; f++) world_step(&w, NONE);
        for (int k = 0; k < n; k++) last &= w.h[k].out;
        last &= w.over_t > 0;
    }
    check(fair, "2 to 4 players: the opening's plates are dealt evenly, each with a flag");
    check(slow, "... nobody is out in the first 6 seconds");
    check(alone, "... a broken plate puts out the one whose flag it had, nobody else");
    check(on, "... the others go on");
    check(left, "... its plates leave, new ones come for the others only, and its buttons do nothing");
    check(last, "... the run is over when the last one is out");
}

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

typedef struct result { int secs, score, bravos, catches; } result;
static result bot_run(int players, int level, uint32_t seed)
{
    world w;
    world_init(&w, players, seed);
    while (!w.over_t && w.t < 900 * SEC) {
        input in[MAX_PLAYERS];
        memcpy(in, NONE, sizeof in);
        for (int p = 0; p < players; p++) bot_decide(&w, p, level, &in[p]);
        world_step(&w, in);
    }
    result r = {w.t / SEC, 0, w.bravos, 0};
    for (int p = 0; p < players; p++) { r.score += w.h[p].score; r.catches += w.h[p].catches; }
    return r;
}

/* the runs of n seeds: medians (and the 10th and 90th per cent) */
static void table(int players, int level, int n, int *secs, int *score)
{
    int *s = malloc(sizeof(int) * (size_t)n), *p = malloc(sizeof(int) * (size_t)n), br = 0, ca = 0;
    for (int i = 0; i < n; i++) {
        result r = bot_run(players, level, 100u + (uint32_t)i * 77u);
        s[i] = r.secs, p[i] = r.score, br += r.bravos, ca += r.catches;
    }
    static const int medals[4] = MEDAL_SCORES;
    int got[4] = {0};
    for (int i = 0; i < n; i++)
        for (int m = 0; m < 4; m++) got[m] += p[i] >= medals[m];
    qsort(s, (size_t)n, sizeof(int), cmp);
    qsort(p, (size_t)n, sizeof(int), cmp);
    printf("       %d panda%s, level %d: %3d s (%d..%d), score %3d (%d..%d), %d.%d bravos, %d.%d catches; medals %d %d %d %d of 100\n", players,
           players > 1 ? "s" : " ", level, s[n / 2], s[n / 10], s[n * 9 / 10], p[n / 2], p[n / 10], p[n * 9 / 10], br / n,
           br * 10 / n % 10, ca / n, ca * 10 / n % 10, got[0] * 100 / n, got[1] * 100 / n, got[2] * 100 / n, got[3] * 100 / n);
    *secs = s[n / 2], *score = p[n / 2];
    free(s), free(p);
}

/* the button beside a plate: the panda goes to the plate, not to the empty pole it stands at */
static void test_beside(void)
{
    int good = 0;
    for (int side = -1; side <= 1; side += 2) {
        world w;
        input in[MAX_PLAYERS];
        memset(in, 0, sizeof in);
        for (int k = 0; k < MAX_PLAYERS; k++) in[k].target = -1;
        world_init(&w, 1, 7);
        for (int f = 0, i = -1; f < 20 * SEC; f++) {
            for (int k = 0; k < POLES && i < 0; k++)
                if (w.pl[k].state == PS_SPIN && k + side >= 0 && k + side < POLES && w.pl[k + side].state == PS_EMPTY) i = k;
            int beside = i + side;
            if (i >= 0 && !in[0].a) w.h[0].x = pole_x(beside) * Q8_ONE, in[0].a = 1;
            world_step(&w, in);
            if (i >= 0 && w.h[0].state == HS_SHAKE) { good += w.pl[pole_near((int)(w.h[0].x / Q8_ONE))].state == PS_SPIN; break; }
        }
    }
    check(good == 2, "the button at an empty pole beside a plate shakes the plate's pole");

    /* ... but under a plate that falls it stays, and catches it */
    world w;
    input in[MAX_PLAYERS];
    memset(in, 0, sizeof in);
    for (int k = 0; k < MAX_PLAYERS; k++) in[k].target = -1;
    world_init(&w, 1, 7);
    int fell = -1, f = 0;
    for (; f < 60 * SEC && fell < 0; f++) {
        world_step(&w, in);
        for (int k = 0; k < POLES; k++) if (w.pl[k].state == PS_FALL) fell = k;
    }
    if (fell >= 0) w.h[0].x = pole_x(fell) * Q8_ONE, in[0].a = 1, world_step(&w, in);
    check(fell >= 0 && pole_near((int)(w.h[0].x / Q8_ONE)) == fell && w.h[0].x == pole_x(fell) * Q8_ONE, "... under a plate that falls it stays");
}

int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 40, secs[4][BOT_LEVELS], score[4][BOT_LEVELS];
    static const int medals[4] = MEDAL_SCORES;
    test_wobble();
    test_save();
    test_fall();
    test_together();
    test_beside();
    for (int p = 1; p <= 4; p++)
        for (int l = 0; l < BOT_LEVELS; l++) table(p, l, n, &secs[p - 1][l], &score[p - 1][l]);
    check(secs[0][0] >= 40 && secs[0][0] <= 65, "a first-time player's run lasts 40 to 65 s");
    check(score[0][0] >= medals[0] * 8 / 10 && score[0][0] < medals[1], "... and comes close to the first medal or gets it");
    check(secs[0][1] >= 110 && secs[0][1] <= 240, "a good player's lasts 2 to 4 minutes");
    check(score[0][1] >= medals[1] && score[0][1] < medals[3], "... and gets silver or gold");
    check(secs[0][2] > secs[0][1] && secs[0][2] <= 420, "a very good player's is longer and ends too");
    for (int p = 1; p < 4; p++)
        check(secs[p][1] >= 45 && secs[p][1] <= 300, "a run together lasts 45 s to 5 minutes");
    result a = bot_run(2, 1, 9), b = bot_run(2, 1, 9);
    check(!memcmp(&a, &b, sizeof a), "the same seed, the same run");
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
