/*
 * Moose Curling: the rules alone (src/ice.c, src/play.c, src/bot.c), no screen. The promises of DESIGN.md: the mark is
 * where the stone stops, the curl brings it over the target, the broom makes it longer and straighter, the snow, the wind,
 * the knocks, the counting; then the balance: the test hook's players against the eight rivals, how long an end lasts,
 * what a run scores (the medals are set on it).
 *   moosecurling_rules [runs]      the balance table over that many seeds (default 30)
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moosecurling/LICENSE.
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

/* an end just begun, player 1 aiming */
static void ready(world *w, int rung)
{
    world_init(w, 1, rung, 11);
    while (w->phase != PH_AIM || !world_human(w)) {
        input in = NONE;
        if (w->phase != PH_ENTER) bot_decide(w, &rivals[rung], &in);
        world_step(w, &in);
    }
    w->k.wind = 0;
    for (int i = 0; i < w->k.n; i++) w->k.s[i].state = SS_NONE;     /* the rival's first stone */
}

/* throws dist px at the target, sweeping from .. to (frames of the slide); where it rests */
static stone toss(world *w, int tx, int ty, int spin, int dist, int from, int to)
{
    int me = w->turn;
    input in = NONE;
    in.set = 1, in.tx = tx, in.ty = ty, in.flip = w->spin != spin;
    world_step(w, &in);
    int t = 1;
    while (charge_dist(t) < dist) t++;
    in = NONE;
    in.a = 1;
    for (int i = 0; i < t; i++) world_step(w, &in);
    in = NONE;
    while (w->turn == me && w->phase != PH_COUNT) {
        in.stroke = w->phase == PH_SLIDE && w->pt >= from && w->pt < to && w->pt % 14 == 0;
        world_step(w, &in);
    }
    return w->k.s[me];
}

static void test_throw(void)
{
    world w;
    int ok = 1, far = 0;
    for (int spin = -1; spin < 2; spin += 2)
        for (int tx = 110; tx <= 210; tx += 25) {
            ready(&w, 0);
            stone s = toss(&w, tx, TEE_Y, spin, START_Y - TEE_Y, 0, 0);
            int dx = abs(PX(s.x) - tx), dy = abs(PX(s.y) - TEE_Y);
            if (dx > 5 || dy > 6) { ok = 0; printf("       to %d curl %d: %d %d\n", tx, spin, PX(s.x), PX(s.y)); }
        }
    check(ok, "a stone thrown for the target stops on it, whatever its curl");
    ready(&w, 0);
    stone a = toss(&w, TEE_X, TEE_Y, 1, 330, 0, 0);
    ready(&w, 0);
    stone b = toss(&w, TEE_X, TEE_Y, 1, 330, 60, 400);
    int longer = PX(a.y) - PX(b.y);
    printf("       a throw of 330: stops at %d,%d; swept to the end %d,%d\n", PX(a.x), PX(a.y), PX(b.x), PX(b.y));
    check(longer >= 50 && longer <= 130, "swept, it goes 50 to 130 px further");
    ready(&w, 0);
    stone c = toss(&w, TEE_X, TEE_Y, 1, START_Y - TEE_Y - 60, 60, 400);
    far = PX(c.x) - TEE_X;
    printf("       60 px short and swept: %d,%d\n", PX(c.x), PX(c.y));
    check(far < -6, "... and straighter: it stays outside of its curl");
    ready(&w, 0);
    for (int i = 0; i < 60; i++) {                      /* a nervous thumb */
        input in = NONE;
        in.a = i % 10 < CHARGE_MIN - 1;
        world_step(&w, &in);
    }
    check(w.phase == PH_AIM && w.turn == 0, "taps on the button throw nothing");
    ready(&w, 1);
    memset(w.k.snow, 1, sizeof w.k.snow);
    stone d = toss(&w, TEE_X, TEE_Y, 1, 300, 0, 0);     /* deep snow stops it early */
    check(d.state == SS_OUT || d.state == SS_NONE, "a stone short of the line is taken away");
    ready(&w, 0);
    d = toss(&w, TEE_X, TEE_Y, 1, 640, 0, 0);
    check(d.state == SS_OUT || d.state == SS_NONE, "one too long goes past the house, out");
}

static void test_lakes(void)
{
    world w;
    ready(&w, 1);
    memset(w.k.snow, 1, sizeof w.k.snow);
    w.k.n = STONES;
    stone a = toss(&w, TEE_X, TEE_Y, 1, 384, 0, 0);
    ready(&w, 1);
    memset(w.k.snow, 1, sizeof w.k.snow);
    stone b = toss(&w, TEE_X, TEE_Y, 1, 384, 1, 400);
    printf("       through the snow: stops at %d; swept: %d\n", PX(a.y), PX(b.y));
    check(PX(a.y) > TEE_Y + 80 && PX(b.y) < TEE_Y + 45, "the snow stops a stone, the broom clears the way");
    ready(&w, 3);
    w.k.wind = CURL * 6 / 10;
    b = toss(&w, TEE_X, TEE_Y, 1, 384, 0, 0);
    check(PX(b.x) > TEE_X + 12, "the wind carries it off the target");
}

static void put(world *w, int i, int side, int x, int y)
{
    memset(&w->k.s[i], 0, sizeof w->k.s[i]);
    w->k.s[i].state = SS_REST, w->k.s[i].side = (int16_t)side, w->k.s[i].x = x * Q20, w->k.s[i].y = y * Q20;
}

static void test_knock(void)
{
    world w;
    int side, idx[STONES];
    ready(&w, 0);
    put(&w, 4, 1, TEE_X, TEE_Y);
    stone s = toss(&w, TEE_X, TEE_Y, 1, 700, 0, 0);
    check(w.k.s[4].state == SS_OUT, "a hard throw takes a stone out");
    printf("       (it rests %d px from the middle)\n", ice_dist(&s) / 16);
    check(s.state == SS_REST && ice_dist(&s) < (HOUSE_R + STONE_R) * 16, "... and stays in its place");
    ready(&w, 0);
    for (int i = 0; i < w.k.n; i++) w.k.s[i].state = SS_NONE;
    put(&w, 0, 0, 160, 110), put(&w, 1, 0, 160, 140), put(&w, 2, 1, 200, 104), put(&w, 3, 0, 110, 104);
    check(ice_lying(&w.k, &side, idx) == 2 && side == 0 && idx[0] == 0 && idx[1] == 1, "two stones nearer than their best count");
    put(&w, 2, 1, 160, 88);
    check(ice_lying(&w.k, &side, idx) == 1 && side == 0, "... one when they are second");
}

/* no stone ever leaves the picture without being out, whatever is thrown */
static void test_wild(void)
{
    int ok = 1;
    for (int n = 0; n < 6; n++) {                       /* a hand that is wrong by half the sheet: it throws all the same */
        static const skill numb = {"NUMB", 0, 0, 400, 90, 1, 9};
        world w;
        world_init(&w, 2 + n % 3, 0, 70u + (uint32_t)n);
        int f = 0;
        for (; f < 60000 && w.phase != PH_OVER; f++) {
            input in = NONE;
            bot_decide(&w, &numb, &in);
            world_step(&w, &in);
        }
        if (w.phase != PH_OVER) ok = 0;
    }
    check(ok, "a computer player with a hopeless hand never stalls the game");
    ok = 1;
    for (int n = 0; n < 40; n++) {
        world w;
        world_init(&w, 1 + n % 4, n % RIVALS, 900u + (uint32_t)n);
        rs_rng r;
        rs_rng_seed(&r, 5u + (uint32_t)n);
        int f = 0;
        for (; f < 60000 && w.phase != PH_OVER; f++) {
            input in = NONE;
            if (rs_rng_range(&r, 30) == 0) in.set = 1, in.tx = rs_rng_range(&r, 320), in.ty = rs_rng_range(&r, 500);
            in.a = (f / 97) & 1, in.stroke = rs_rng_range(&r, 5) == 0, in.flip = rs_rng_range(&r, 50) == 0;
            world_step(&w, &in);
            for (int i = 0; i < w.k.n; i++) {
                const stone *s = &w.k.s[i];
                if (s->state != SS_REST && s->state != SS_MOVE) continue;
                if (PX(s->x) < LANE_L || PX(s->x) > LANE_R || PX(s->y) < OUT_Y - 1) ok = 0;
            }
        }
        if (w.phase != PH_OVER) { ok = 0; printf("       game %d does not end\n", n); }
    }
    check(ok, "forty games of nonsense: every stone on the sheet or out, every game ends");
}

static void play_input(world *w, const skill *me, input *in)
{
    *in = NONE;
    if (w->phase == PH_ENTER || w->phase == PH_COUNT) return;
    bot_decide(w, world_human(w) ? me : &rivals[w->rung < RIVALS ? w->rung : RIVALS - 1], in);
}

/* one end on a rung: 1 won; frames */
static int one_end(const skill *me, int rung, uint32_t seed, int *frames)
{
    world w;
    input in;
    world_init(&w, 1, rung, seed);
    while (w.phase != PH_COUNT) {
        play_input(&w, me, &in);
        world_step(&w, &in);
    }
    *frames += w.t;
    return w.won == 0;
}

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

static const int medals[4] = MEDAL_SCORES;
typedef struct result { int secs, score, rung, medal; } result;
static result one_run(int players, const skill *me, uint32_t seed)
{
    world w;
    input in;
    world_init(&w, players, 0, seed);
    while (w.phase != PH_OVER && w.t < 3600 * SEC) {
        play_input(&w, me, &in);
        world_step(&w, &in);
    }
    result r = {w.t / SEC, w.total, w.rung, 0};
    while (r.medal < 4 && world_beaten(&w) && w.total >= medals[r.medal]) r.medal++;
    if (players > 1) for (int p = r.score = 0; p < players; p++) r.score += w.pts[p];
    return r;
}

int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 30, win[BOT_LEVELS][RIVALS], secs[BOT_LEVELS], score[BOT_LEVELS], none[BOT_LEVELS];
    test_throw();
    test_lakes();
    test_knock();
    test_wild();
    printf("       ends won, %%   ");
    for (int r = 0; r < RIVALS; r++) printf("%12s", rivals[r].name);
    printf("\n");
    for (int l = 0; l < BOT_LEVELS; l++) {
        int fr = 0;
        printf("       %-12s", bot_players[l].name);
        for (int r = 0; r < RIVALS; r++) {
            win[l][r] = 0;
            for (int i = 0; i < n * 2; i++) win[l][r] += one_end(&bot_players[l], r, 100u + (uint32_t)i * 77u, &fr);
            win[l][r] = win[l][r] * 100 / (n * 2);
            printf("%12d", win[l][r]);
        }
        printf("   (%d s an end)\n", fr / (n * 2 * RIVALS * SEC));
    }
    for (int l = 0; l < BOT_LEVELS; l++) {
        int *s = malloc(sizeof(int) * (size_t)n), *p = malloc(sizeof(int) * (size_t)n), top = 0, got[5] = {0};
        for (int i = 0; i < n; i++) {
            result r = one_run(1, &bot_players[l], 300u + (uint32_t)i * 91u);
            s[i] = r.secs, p[i] = r.score;
            if (r.rung > top) top = r.rung;
            got[r.medal]++;
        }
        qsort(s, (size_t)n, sizeof(int), cmp), qsort(p, (size_t)n, sizeof(int), cmp);
        printf("       %-12s a run: %3d s (%d..%d), score %3d (%d..%d), at most rung %d; no medal %d, bronze %d, silver %d, gold %d, pearl %d\n", bot_players[l].name, s[n / 2], s[n / 10],
               s[n * 9 / 10], p[n / 2], p[n / 10], p[n * 9 / 10], top, got[0], got[1], got[2], got[3], got[4]);
        secs[l] = s[n / 2], score[l] = p[n / 2], none[l] = got[0] * 100 / n;
        free(s), free(p);
    }
    for (int p = 2; p <= 4; p++) {
        result r = one_run(p, &bot_players[1], 7);
        printf("       %d friends: %d s, %d points\n", p, r.secs, r.score);
        check(r.secs >= 60 && r.secs <= 360, "a game between friends lasts 1 to 6 minutes");
    }
    check(win[0][0] >= 60, "a first-time player beats the first rival more often than not");
    check(win[0][RIVALS - 1] <= 25 && win[1][RIVALS - 1] <= 60, "the King is a wall");
    check(win[2][RIVALS - 1] >= 30, "... that a very good player climbs");
    check(none[0] >= 30 && none[0] <= 65, "about half of a first-time player's runs win a medal");
    check(score[1] >= medals[1] && score[1] < medals[3], "a good one's win silver or gold");
    check(secs[0] >= 45 && secs[0] <= 130, "a first run lasts one or two minutes");
    check(secs[1] >= 120 && secs[1] <= 360, "a good one's two to six");
    world w;
    world_init(&w, 1, 4, 5);
    while (w.phase != PH_COUNT) {                       /* the player does not reach the house, the rival does */
        input in = NONE;
        if (world_human(&w)) in.a = w.phase == PH_AIM && w.charge <= CHARGE_MIN;
        else bot_decide(&w, &rivals[4], &in);
        world_step(&w, &in);
    }
    int at = w.t, told = 0;
    while (w.phase != PH_OVER && w.t < at + 60 * SEC) {
        world_step(&w, &NONE);
        if (w.ev & EV_LOSE) told = w.t;
    }
    check(w.phase == PH_OVER && told && !world_beaten(&w) && w.total == 4 * WIN_PTS, "the first end lost ends the run, with no rival beaten and no medal");
    check(w.t - told + PANEL_DELAY >= 40 && w.t - told + PANEL_DELAY <= 90, "... and the panel comes a moment after it is told");
    result a = one_run(1, &bot_players[1], 9), b = one_run(1, &bot_players[1], 9);
    check(!memcmp(&a, &b, sizeof a), "the same seed, the same run");
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
