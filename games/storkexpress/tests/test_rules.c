/*
 * Stork Softly: the rules alone (src/play.c, src/bot.c), no screen. The promises of DESIGN.md: the bundle hangs, swings
 * and comes to rest, a delivery pays what it is worth, stars make a bravo, a nest missed or bumped costs only its points,
 * a crash ends the round, the opening waits for a beginner; every course can be flown with every nest served (a beam
 * search flies some); then the bots' runs: how long they last, what they score, what ends them (the medals are set on them).
 *   storkexpress_rules [runs]                    runs > 0: the balance table over that many seeds
 *   storkexpress_rules script SEED FRAMES F0 [touch]   the bot's run as an input script (its first frame is F0): the
 *                                                smoke and touch tests play it with a pad and with a finger
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/storkexpress/LICENSE.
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

/* an empty sky: no nest, no obstacle, no wind for a long way */
static void empty(world *w)
{
    world_init(w, 1, 5);
    w->np = w->nn = w->na = w->nw = 0;
    w->gen_x = 1 << 22;
}
/* the button that keeps the beak at height y */
static int hover(const world *w, int y) { return w->h[0].y / Q8 + w->h[0].vy * 7 / Q8 > y; }

static void test_swing(void)
{
    world w;
    int most = 0, left = 0;
    empty(&w);
    for (int f = 0; f < 300; f++) { int h[MAX_PLAYERS] = {hover(&w, 90)}; world_step(&w, h); }
    for (int f = 0; f < 50; f++) { int h[MAX_PLAYERS] = {0}; world_step(&w, h); }
    for (int f = 0; f < 60; f++) { int h[MAX_PLAYERS] = {hover(&w, 120)}; world_step(&w, h); if (abs(w.h[0].ang) > most) most = abs(w.h[0].ang); }
    for (int f = 0; f < 900; f++) { int h[MAX_PLAYERS] = {hover(&w, 120)}; world_step(&w, h); if (f > 840 && abs(w.h[0].ang) > left) left = abs(w.h[0].ang); }
    check(most > 4000, "a dive and a sharp stop make the bundle swing");
    check(left < most, "a steady flight calms it");
    check(!w.over_t && w.h[0].score == 0, "an empty sky hurts nobody");
}

/* a bundle over one nest, set down with this offset and vertical speed: the points */
static int set_down(world *w, int dx, int vy, int kind, int stars)
{
    empty(w);
    hero *h = &w->h[0];
    w->t = GRACE_T + 10;
    h->t = GRACE_T + 10;
    h->kind = kind;
    h->stars = stars;
    w->nn = 1;
    memset(&w->nests[0], 0, sizeof w->nests[0]);
    w->nests[0].y = 150;
    w->nests[0].x = 200;
    h->y = (150 - HANG - 6) * Q8;
    h->vy = vy;
    for (int f = 0; f < 120 && !h->done && w->nests[0].got[0] == 0; f++) {
        if (f == 0) {                                   /* the course slides so that the bundle comes down on dx */
            world probe = *w;
            int none[MAX_PLAYERS] = {0};
            probe.nn = 0;
            while (probe.h[0].by + BUNDLE_R * Q8 < 150 * Q8) world_step(&probe, none);
            w->nests[0].x = probe.h[0].bx / Q8 - dx;
        }
        int none[MAX_PLAYERS] = {0};
        world_step(w, none);
    }
    return h->score;
}

static void test_points(void)
{
    world w;
    check(set_down(&w, 0, 100, KIND_BUNNY, 0) == 3 && w.h[0].stars == 1 && w.h[0].perfect == 1, "right in the middle and softly: 3 points and a star");
    check(set_down(&w, 15, 100, KIND_BUNNY, 0) == 2 && !w.h[0].stars, "softly but aside: 2");
    check(set_down(&w, 0, VY_DOWN, KIND_BUNNY, 1) == 2 && w.h[0].stars == 1, "in the middle but hard: 2, the stars stay");
    check(set_down(&w, 0, 100, KIND_ELEPHANT, 0) == 4, "an elephant is worth one more");
    check(set_down(&w, 0, 100, KIND_BUNNY, STARS - 1) == 3 + BRAVO && !w.h[0].stars, "the third star: bravo, 5 points");
    int s = set_down(&w, NEST_W + 20, 100, KIND_BUNNY, 2);
    check(s == 0 && w.nests[0].got[0] < 0 && !w.h[0].stars && w.h[0].state == HS_FLY, "beside the nest: nothing, the stars are gone, the round goes on");
}

/* a level flight over a nest, the bundle this many px over its rim: 1 it landed */
static int flown_over(world *w, int over)
{
    set_down(w, 0, 100, KIND_BUNNY, 0);                 /* (a world with one nest) */
    hero *h = &w->h[0];
    memset(h, 0, sizeof *h);
    h->state = HS_FLY, h->t = GRACE_T + 10, h->rope = ROPE, h->y = 90 * Q8;
    w->nn = 1;
    memset(&w->nests[0], 0, sizeof w->nests[0]);
    w->nests[0].x = (int)(w->cam / Q8) + STORK_X + 60;
    w->nests[0].y = 90 + HANG + over;
    for (int f = 0; f < 200 && !w->nests[0].got[0]; f++) {
        int none[MAX_PLAYERS] = {0};
        h->y = 90 * Q8, h->vy = 0, h->ang = h->av = 0;
        world_step(w, none);
    }
    return w->nests[0].got[0] > 0;
}

static void test_reach(void)
{
    world w;
    check(flown_over(&w, NEST_REACH - 2) && !w.h[0].stars, "a little too high over a nest: it hops in, no star");
    check(!flown_over(&w, NEST_REACH + 6) && w.h[0].state == HS_FLY, "... higher: missed, and on it goes");
}

static void test_end(void)
{
    world w;
    int none[MAX_PLAYERS] = {0}, all[MAX_PLAYERS] = {1}, f, bumped = 0;
    for (int i = 0, least = 1 << 20, most = 0; i < 40; i++) {
        world_init(&w, 1, 7u + (uint32_t)i);
        for (f = 0; f < 60 * SEC && !w.over_t; f++) {
            world_step(&w, none);
            bumped |= f < GRACE_T && (w.h[0].ev & EV_BUMP);
        }
        if (f < least) least = f;
        if (f > most) most = f;
        if (i < 39) continue;
        check(least > GRACE_LONG && most < 20 * SEC && w.h[0].score == 0, "doing nothing: no crash before the third nest is behind, the end soon after, no point");
        printf("       (%d.%d to %d.%d s; the crash: %d)\n", least / SEC, least % SEC / 6, most / SEC, most % SEC / 6, w.h[0].why);
    }
    check(bumped, "... the first nest bumped, which is no crash");
    for (int every = 15; every <= 60; every += 15) {    /* a player who only taps has not seen yet what holding does */
        world_init(&w, 1, 11);
        for (f = 0; f < 60 * SEC && !w.over_t; f++) world_step(&w, f % every < 6 ? all : none);
        check(f > GRACE_LONG, "short taps: time to see the hand that holds, as long as with none");
    }
    world_init(&w, 1, 11);                              /* once it has held: on its own after the first nest */
    for (f = 0; f < 60 * SEC && !w.over_t; f++) world_step(&w, f >= 60 && f < 60 + CLIMB_HELD ? all : none);
    check(f > GRACE_T && f < GRACE_LONG, "who has held the button once is caught no longer than the first nest");
    world_init(&w, 1, 46);
    while (!w.over_t) world_step(&w, none);
    int rest = 0;
    for (f = 0; f < 5 * SEC && w.rest_t < REST_T; f++) { world_step(&w, none); rest++; }
    check(rest >= REST_T && rest < 110, "the stork falls and sits before the panel comes");
    printf("       (%d frames from the crash to the panel)\n", rest);
    int s[40];
    for (int i = 0; i < 40; i++) {
        world_init(&w, 1, 7u + (uint32_t)i);
        for (f = 0; f < 600 * SEC && !w.over_t; f++) world_step(&w, all);
        s[i] = f / SEC;
        fails += w.h[0].score != 0;
    }
    int long_one = 0;
    for (int i = 0; i < 40; i++) if (s[i] > long_one) long_one = s[i];
    check(long_one < 300, "holding all the time ends as well, without a point");
    printf("       (%d s at most)\n", long_one);
}

/* Can every leg be flown? A beam of positions, a decision every 5 frames; one that crashes or misses a nest is dropped. */
#define BEAM 160
static world beam[2 * BEAM + 2], next[2 * BEAM + 2];
static int impossible(uint32_t seed, int legs)
{
    static unsigned char seen[1 << 16];
    int n = 1, bad = 0;
    world_init(&beam[0], 1, seed);
    while (beam[0].legs <= legs) {
        world lost = beam[0];
        int m = 0;
        memset(seen, 0, sizeof seen);
        for (int i = 0; i < n; i++)
            for (int k = 0; k < 2; k++) {
                world w = beam[i];
                int held[MAX_PLAYERS] = {k}, ok = 1;
                for (int f = 0; f < 5; f++) { world_step(&w, held); ok &= !(w.h[0].ev & (EV_OUT | EV_MISS)); }
                const hero *h = &w.h[0];
                if (!ok) { lost = w; continue; }
                uint32_t key = (uint32_t)(((h->y / Q8 / 4) * 16 + (h->vy + VY_UP) / 100) * 64 + (h->ang + SWING_MAX) / 5000 * 2 + (h->rope > 0));
                key = (key * 2654435761u) >> 16;
                if (!seen[key]) { seen[key] = 1; next[m++] = w; }
            }
        if (!m) {                                       /* nobody left: count it, go on */
            bad++;
            n = 1;
            beam[0] = lost;
            beam[0].h[0].state = HS_FLY;
            beam[0].over_t = beam[0].rest_t = 0;
            continue;
        }
        n = m > BEAM ? BEAM : m;
        for (int i = 0; i < n; i++) beam[i] = next[(long)i * m / n];
    }
    return bad;
}

static void test_course(int seeds)
{
    int bad = 0;
    for (int i = 0; i < seeds; i++) bad += impossible(100u + (uint32_t)i * 77u, 70);
    printf("       %d courses of 70 legs (%d s each)\n", seeds, beam[0].t / SEC);
    check(bad == 0, "every leg of them can be flown, every nest served");
}

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

/* The hands: a press and a release reach the game this many frames late, never the same: a thumb on a phone's glass.
 * People reckon with it as far as they can (sure: the frames ahead they act for); what is left is what they miss by. And
 * now and then they look elsewhere: for (away) frames, about every so many (every), the thumb stays as it is */
static const struct { int least, more, sure, away, every; } hand[BOT_LEVELS] = {{5, 7, 6, 30, 5 * SEC}, {5, 5, 7, 18, 14 * SEC}, {5, 3, 6, 14, 30 * SEC}};
typedef struct result { int secs, score, done, perfect, missed, why; } result;
static result bot_run(int players, int level, uint32_t seed, int late)
{
    static int due[MAX_PLAYERS][32];                    /* the button in the frames to come */
    int was[MAX_PLAYERS] = {0}, last[MAX_PLAYERS] = {0}, away[MAX_PLAYERS] = {0};
    rs_rng lapse;
    rs_rng_seed(&lapse, seed * 31u + 7u);
    world w;
    result r = {0, 0, 0, 0, 0, 0};
    memset(due, 0, sizeof due);
    world_init(&w, players, seed);
    while (w.rest_t < REST_T && w.t < 900 * SEC) {
        int held[MAX_PLAYERS] = {0};
        world ahead = w;
        for (int k = 0; late && !w.over_t && k < hand[level].sure; k++) {
            int then[MAX_PLAYERS] = {0};
            for (int p = 0; p < players; p++) then[p] = due[p][(w.t + k) % 32];
            world_step(&ahead, then);
        }
        for (int p = 0; p < players; p++) {
            int want = bot_decide(&ahead, p, level);
            if (!late) { held[p] = want; continue; }
            if (away[p] > 0) away[p]--;
            else if (rs_rng_range(&lapse, hand[level].every) == 0) away[p] = hand[level].away;
            if (!away[p] && bot_thinks(&ahead, p, level) && want != was[p]) {
                uint32_t h = (seed ^ (uint32_t)w.t * 2654435761u) * 0x2c1b3c6du;
                int at = w.t + hand[level].least + (int)((h >> 16) % (uint32_t)(hand[level].more + 1));
                if (at <= last[p]) at = last[p] + 1;    /* (a press before its release) */
                for (int k = at; k < w.t + 32; k++) due[p][k % 32] = want;
                last[p] = at;
                was[p] = want;
            }
            held[p] = due[p][w.t % 32];
            due[p][w.t % 32] = was[p];
        }
        world_step(&w, held);
        if (!w.over_t) r.secs = w.t / SEC;
        for (int p = 0; p < players; p++) r.missed += (w.h[p].ev & EV_MISS) != 0;
    }
    for (int p = 0; p < players; p++) {
        if (w.h[p].score > r.score) r.score = w.h[p].score;
        r.done += w.h[p].done, r.perfect += w.h[p].perfect;
    }
    r.why = w.h[0].why;
    return r;
}

/* the runs of n seeds: medians (and the 10th and 90th per cent, and the best); how many of 100 reach each medal */
typedef struct row { int secs, score, best, medal[4]; } row;
static row table(int players, int level, int n, int late)
{
    static const int medals[4] = MEDAL_SCORES;
    int *s = malloc(sizeof(int) * (size_t)n), *p = malloc(sizeof(int) * (size_t)n), d = 0, f = 0, m = 0, why[WHYS] = {0};
    row o;
    memset(&o, 0, sizeof o);
    for (int i = 0; i < n; i++) {
        result r = bot_run(players, level, 100u + (uint32_t)i * 77u, late);
        s[i] = r.secs, p[i] = r.score, d += r.done, f += r.perfect, m += r.missed;
        why[r.why]++;
        for (int k = 0; k < 4; k++) o.medal[k] += r.score >= medals[k];
    }
    qsort(s, (size_t)n, sizeof(int), cmp);
    qsort(p, (size_t)n, sizeof(int), cmp);
    for (int k = 0; k < 4; k++) o.medal[k] = o.medal[k] * 100 / n;
    o.secs = s[n / 2], o.score = p[n / 2], o.best = p[n - 1];
    printf("       %d %s level %d%s: %3d s (%d..%d), score %3d (%d..%d, top %d), %d served, %d perfect, %d missed; ground %d, obstacle %d, "
           "cloud %d, crow %d; medals %d %d %d %d %%\n", players, players > 1 ? "storks," : "stork, ", level, late ? ", a phone" : "         ",
           o.secs, s[n / 10], s[n * 9 / 10], o.score, p[n / 10], p[n * 9 / 10], o.best, d / n, f / n, m / n, why[1], why[2], why[3], why[4],
           o.medal[0], o.medal[1], o.medal[2], o.medal[3]);
    free(s), free(p);
    return o;
}

static int script(uint32_t seed, int frames, int f0, int touch)
{
    world w;
    int was = 0;
    world_init(&w, 1, seed);
    for (int f = 0; f < frames; f++) {
        int held[MAX_PLAYERS] = {bot_decide(&w, 0, 1)};
        if (held[0] != was) printf("%d %s\n", f0 + f, held[0] ? touch ? "touch 50% 50%" : "A" : touch ? "up" : "-");
        was = held[0];
        world_step(&w, held);
    }
    fprintf(stderr, "score=%d done=%d\n", w.h[0].score, w.h[0].done);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 4 && !strcmp(argv[1], "script")) return script((uint32_t)atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), argc > 5);
    int n = argc > 1 ? atoi(argv[1]) : 100;
    row one[BOT_LEVELS];
    test_swing();
    test_points();
    test_reach();
    test_end();
    test_course(4);
    for (int l = 0; l < BOT_LEVELS; l++) table(1, l, n, 0);
    for (int p = 1; p <= 4; p++)
        for (int l = 0; l < BOT_LEVELS; l++) {
            row o = table(p, l, n, 1);
            if (p == 1) one[l] = o;
        }
    check(one[0].secs >= 40 && one[0].secs <= 60, "a first-time player's run lasts 40 to 60 s");
    check(one[0].medal[0] >= 40 && one[0].medal[0] <= 65, "... and gets the first medal every other time");
    check(one[1].secs >= 110 && one[1].secs <= 240, "a good player's 2 to 4 minutes");
    result a = bot_run(2, 1, 9, 1), b = bot_run(2, 1, 9, 1);
    check(!memcmp(&a, &b, sizeof a), "the same seed, the same run");
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
