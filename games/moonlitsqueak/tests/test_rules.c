/*
 * Moonlit Squeak: tests of the rules without a picture (play.c, cave.c, bot.c).
 *   moonlitsqueak_rules              the checks
 *   moonlitsqueak_rules --bots N     N runs of each bot: scores, lengths, what hurt them (DESIGN.md "Balance")
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moonlitsqueak/LICENSE.
 */
#include "game.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the SDK's random numbers, for a test without the SDK */
void rs_rng_seed(rs_rng *r, uint32_t seed) { r->s = seed ? seed : 1; }
uint32_t rs_rng_next(rs_rng *r) { uint32_t x = r->s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return r->s = x; }
int rs_rng_range(rs_rng *r, int n) { return n > 0 ? (int)(rs_rng_next(r) % (uint32_t)n) : 0; }

static int fails;
static void check(int ok, const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    printf(ok ? "  ok   " : "  FAIL ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
    fails += !ok;
}

static world W;
static bot_mem M;

/* how long the spike that ended a run had been in sight: for each spike the first frame its point was lit, or glinted */
static int seen_at[65536], seen_n, seen_short, seen_least = 1000;
static void watch(const input *in)
{
    int best = 99, at = -1;
    for (int i = 0; i < OBJS; i++)
        if (W.o[i].kind == O_SPIKE && !seen_at[W.o[i].id] &&
            (world_glint(&W, &W.o[i]) || world_light(&W, W.o[i].x / Q8, (int)(W.o[i].y / Q8) - (W.o[i].flip ? 2 : -1)))) seen_at[W.o[i].id] = W.t + 1;
    world_step(&W, in);
    if (!(W.events & EV_KNOCK) || !W.knocks[0]) return;
    for (int i = 0; i < OBJS; i++) {
        int dx = abs((int)(W.o[i].x / Q8 - W.cam / Q8) - BAT_X);
        if (W.o[i].kind == O_SPIKE && W.o[i].flip == W.hit_roof && dx < best) best = dx, at = W.o[i].id;
    }
    int n = at >= 0 && seen_at[at] ? W.t + 1 - seen_at[at] : 0;
    seen_n++, seen_short += n < 24;
    if (n < seen_least) seen_least = n;
}

static int by_int(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

typedef struct result { int score[2000], secs[2000], n, knocks[3], squeaks, wakes, golds, moths, first20; double t; } result;

static void bots(int level, int runs, int limit, result *r)
{
    memset(r, 0, sizeof *r);
    for (int s = 0; s < runs; s++) {
        input in;
        world_init(&W, 1000u + (uint32_t)s * 77u);
        bot_reset(&M, 5u + (uint32_t)s);
        memset(seen_at, 0, sizeof seen_at);
        while (!W.over_t && W.t < limit * SEC) {
            bot_decide(&W, &M, level, &in);
            watch(&in);
        }
        r->first20 += W.over_t && W.t < 20 * SEC;
        r->score[r->n] = W.score, r->secs[r->n++] = W.t / SEC;
        for (int k = 0; k < 3; k++) r->knocks[k] += W.knocks[k];
        r->squeaks += W.squeaks, r->wakes += W.wakes, r->golds += W.golds, r->moths += W.moths, r->t += W.t / 60.0;
    }
    qsort(r->score, (size_t)r->n, sizeof(int), by_int);
    qsort(r->secs, (size_t)r->n, sizeof(int), by_int);
}
#define Q(a, k) (r.a[r.n * (k) / 100])

int main(int argc, char **argv)
{
    static const char *const name[BOT_LEVELS] = {"0 first-time", "1 good", "2 very good", "3 always", "4 when needed", "5 too late", "6 sees all", "7 the proof"};
    static result r;
    if (argc > 2 && !strcmp(argv[1], "--bots")) {
        int n = atoi(argv[2]) < 2000 ? atoi(argv[2]) : 2000;
        printf("player          score 10%%  50%%  90%%   seconds 10%%  50%%  90%%   ended by: spike owl stone  a minute: squeaks moths golds wakes  hurt in 20 s\n");
        for (int l = 0; l < BOT_LEVELS; l++) {
            if (l == 7 && n > 20) n = 20;               /* (it goes on and on) */
            bots(l, n, l == 7 ? 600 : 1200, &r);
            printf("%-14s %7d %5d %5d %11d %5d %5d %17.2f %.2f %.2f %21.1f %5.1f %5.1f %5.1f %7d%%\n", name[l], Q(score, 10), Q(score, 50), Q(score, 90), Q(secs, 10), Q(secs, 50), Q(secs, 90),
                   (double)r.knocks[0] / n, (double)r.knocks[1] / n, (double)r.knocks[2] / n, r.squeaks * 60 / r.t, r.moths * 60 / r.t, r.golds * 60 / r.t, r.wakes * 60 / r.t, r.first20 * 100 / n);
        }
        return 0;
    }

    /* the cave: the way through it is free, and never steeper than the pad can fly at that speed */
    int bad = 0, steep = 0, tight = 1000;
    input none = {0}, in7;
    for (uint32_t s = 1; s <= 40; s++) {
        world_init(&W, s);
        int32_t x = W.cam / Q8 + BAT_X;
        for (int f = 0; f < 240 * SEC; f++) {
            W.safe = 5;
            world_step(&W, &none);
            for (int32_t to = W.cam / Q8 + BAT_X; x < to; x++) {
                int y = W.way[x & (RINGW - 1)], y2 = W.way[(x + 32) & (RINGW - 1)], a = cave_roof(&W, x), b = cave_floor(&W, x), room = y - a < b - y ? y - a : b - y;
                if (room < tight) tight = room;
                bad += room < BAT_RY + 8;
                steep += abs(y2 - y) * world_speed(&W) > 32 * PAD_V * 3 / 4;
            }
        }
    }
    check(!bad, "40 caves of 4 minutes: the way is free, %d px over and under the bat at the least", tight);
    check(!steep, "... and never steeper than three quarters of what the d-pad flies");

    /* the ring's two halves */
    static const struct { int kind, d; const char *what; int state; } hear[] = {
        {O_OWL, 70, "an owl 70 px away wakes", S_HEARD}, {O_OWL, 110, "an owl 110 px away sleeps on", S_REST},
        {O_GOLD, 70, "a golden moth 70 px away flees", S_GO}, {O_GOLD, 110, "a golden moth 110 px away stays", S_REST},
        {O_STONE, 70, "a loose stone 70 px away shakes", S_HEARD}, {O_STONE, 110, "a loose stone 110 px away hangs on", S_REST},
        {O_CRYSTAL, 70, "a crystal 70 px away sings", S_HEARD}, {O_CRYSTAL, 110, "a crystal 110 px away is silent", S_REST}};
    for (unsigned i = 0; i < sizeof hear / sizeof hear[0]; i++) {
        world_init(&W, 3);
        for (int k = 0; k < OBJS; k++) W.o[k].kind = O_NONE;
        obj *o = obj_add(&W, hear[i].kind, W.cam / Q8 + BAT_X + 8 + hear[i].d, 128);
        input sq = {.squeak = 1};
        world_step(&W, &sq);
        for (int f = 0; f < 18; f++) world_step(&W, &none);
        check(o->state == hear[i].state, "%s", hear[i].what);
    }

    /* silence pays: what a moth is worth */
    world_init(&W, 3);
    input sq = {.squeak = 1};
    world_step(&W, &sq);
    int first = world_moon(&W), grown = 0;
    for (int f = 0; f < 140; f++) world_step(&W, &none), grown += (W.events & EV_MOON) != 0;
    check(first == 1 && world_moon(&W) == MOON_MAX && grown == 3, "a squeak: a thin moon; %d px of silence: a full one", MOON_STEP * 3);

    /* one knock ends the run: a spike does, the smooth rock does not */
    int first_end = 1 << 30, smooth = 1, thin = 1, spiked = 0;
    for (uint32_t s = 1; s <= 200; s++) {
        input down = {.dir = s & 1 ? 1 : 0};
        world_init(&W, s * 13);
        while (!W.over_t && W.t < 120 * SEC) {
            world_step(&W, &down);
            if (W.scrape && !W.over_t) thin &= W.quiet == 0;
        }
        smooth &= W.over_t && W.scrape == 0 ? 1 : W.knocks[0] + W.knocks[1] + W.knocks[2] == 1;
        spiked += W.knocks[0];
        if (W.t < first_end) first_end = W.t;
    }
    printf("       (doing nothing, or sitting on the floor, ends after %d.%d s at the soonest; %d of 200 by a spike)\n", first_end / SEC, first_end % SEC / 6, spiked);
    check(first_end * 2 > 7 * SEC && smooth, "nothing ends a run in the first 3.5 seconds; one knock always does");
    check(thin, "scraping along the smooth rock costs the moon, no more");

    /* the proof: with what the light shows and no more, there is always a way, for a finger and for the d-pad */
    for (int pad = 0; pad < 2; pad++) {
        int through = 0, dash = 0, soon = 1 << 30, blocked = 0;
        for (uint32_t s = 1; s <= 24; s++) {
            world_init(&W, s * 991), bot_reset(&M, s);
            static int cried[65536];                /* each owl's own cry (two may be awake) */
            memset(cried, 0, sizeof cried);
            while (!W.over_t && W.t < 300 * SEC) {
                bot_decide(&W, &M, 7, &in7);
                if (pad) {
                    int d = (int)(in7.goal - W.y) / Q8;
                    in7.follow = 0, in7.pad = 1, in7.dir = d > 3 ? 1 : d < -3 ? -1 : 0;
                }
                world_step(&W, &in7);
                for (int i = 0; i < OBJS; i++) {
                    const obj *o = &W.o[i];
                    if (o->kind != O_OWL) continue;
                    if (o->state == S_HEARD && !cried[o->id]) cried[o->id] = W.t;
                    if (o->state == S_GO && o->t == 0 && W.t - cried[o->id] < soon) soon = W.t - cried[o->id];
                }
                if (W.events & EV_DASH) {
                    dash++;
                    for (int i = 0; i < OWL_CLEAR - 4; i++) blocked += W.spike[(W.cam / Q8 + BAT_X + i) & (RINGW - 1)] != 0;
                }
            }
            through += !W.over_t;
        }
        check(through == 24, "%s: %d of 24 caves of 5 minutes flown without a knock, by what the light shows alone", pad ? "the d-pad" : "a finger", through);
        check(dash > 20 && soon >= OWL_WAKE_T - 8 && !blocked, "... an owl comes %d frames after its cry at the soonest, never where there is a spike (%d owls)", soon, dash);
    }

    /* a thumb: a short press moves the bat as far up as down, and it stops where it is let go */
    int far[2], after = 0;
    for (int d = 0; d < 2; d++) {
        world_init(&W, 3);
        for (int f = 0; f < 60; f++) W.safe = 5, world_step(&W, &none);
        int32_t y0 = W.y;
        input tap = {.dir = d ? 1 : -1, .pad = 1}, up = {.pad = 1};
        for (int f = 0; f < 4; f++) W.safe = 5, world_step(&W, &tap);
        int32_t y1 = W.y;
        for (int f = 0; f < 30; f++) W.safe = 5, world_step(&W, &up);
        far[d] = (int)(d ? W.y - y0 : y0 - W.y);
        if (abs((int)(W.y - y1)) > after) after = abs((int)(W.y - y1));
    }
    check(far[0] == far[1] && after <= 2 * Q8, "the d-pad: 4 frames move the bat %d px up and %d px down, let go it stops in %d", far[0] / Q8, far[1] / Q8, (after + Q8 - 1) / Q8);

    /* a lifted finger: the bat glides on a little, as it always did, up as well as down */
    int glide[2];
    for (int d = 0; d < 2; d++) {
        world_init(&W, 3);
        input pull = {.follow = 1, .goal = W.y + (d ? 60 : -60) * Q8};
        for (int f = 0; f < 3; f++) W.safe = 5, world_step(&W, &pull);
        int32_t lift = W.y;
        for (int f = 0; f < 30; f++) W.safe = 5, world_step(&W, &none);
        glide[d] = abs((int)(W.y - lift));
    }
    check(glide[0] > 6 * Q8 && glide[0] == glide[1], "a finger lifted at full speed: the bat glides %d px on upwards, %d down", glide[0] / Q8, glide[1] / Q8);

    /* an owl flies where it heard the bat: a bat that moves away in silence is not hurt, one that stays is */
    for (int stay = 0; stay < 2; stay++) {
        world_init(&W, 3);
        for (int k = 0; k < OBJS; k++) W.o[k].kind = O_NONE;
        obj_add(&W, O_OWL, W.cam / Q8 + BAT_X + 60, 170);
        world_step(&W, &sq);
        input go = {.follow = 1, .goal = (stay ? 128 : 92) * Q8};
        for (int f = 0; f < 110; f++) world_step(&W, &go);
        check(W.knocks[1] == stay, stay ? "a bat that stays where it squeaked meets the owl" : "a bat that squeaks and moves away does not");
    }

    /* the light: what the ring touched can be seen, then not any more */
    world_init(&W, 9);
    for (int f = 0; f < 330; f++) W.safe = 5, world_step(&W, &none);
    int32_t x = W.cam / Q8 + BAT_X + 60;
    int before = world_light(&W, x, cave_floor(&W, x));
    world_step(&W, &sq);
    for (int f = 0; f < 24; f++) W.safe = 5, world_step(&W, &none);
    int lit = world_light(&W, x, cave_floor(&W, x));
    for (int f = 0; f < 124; f++) W.safe = 5, world_step(&W, &none);
    check(before == L_DARK && lit >= L_FULL && world_light(&W, x, cave_floor(&W, x)) == L_DARK, "dark, lit by the ring, dark again (%d %d)", before, lit);

    /* a run goes on for a while after the knock (its speed goes down to 0): every bot, and a hand pressing all it has */
    int slow = 0;
    for (int l = 0; l <= BOT_LEVELS; l++)            /* (the proof, 7, has no end; the last is the hand) */
        for (uint32_t s = 1; s <= 12 && l != 7; s++) {
            world_init(&W, s), bot_reset(&M, s);
            W.t = 90 * SEC;
            for (int f = 0; f < 400 * SEC && W.over_t < OVER_T + 60; f++) {
                input in = {.squeak = 1, .dir = f / 9 % 3 - 1, .follow = f / 50 % 2, .goal = f % 2 ? 0x7fffffff : -0x7fffffff};
                if (l < BOT_LEVELS) bot_decide(&W, &M, l, &in);
                world_step(&W, &in);
            }
            slow += W.over_t >= OVER_T && world_speed(&W) == 0;
        }
    check(slow >= 12 * (BOT_LEVELS - 1) - 6, "%d runs of all the bots and a mad hand played on past their end", slow);

    /* the choice is the game: who chooses when to squeak beats who does not, with the same hands and eyes */
    static int med[BOT_LEVELS], sec[BOT_LEVELS];
    static const int medals[4] = MEDAL_SCORES;
    int hurt0 = 0;
    seen_least = 1000, seen_n = seen_short = 0;
    for (int l = 0; l < 7; l++) {
        bots(l, 200, 600, &r);
        med[l] = Q(score, 50), sec[l] = Q(secs, 50);
        if (!l) hurt0 = r.first20;
        printf("       player %-14s median score %4d, %3d s\n", name[l], med[l], sec[l]);
    }
    check(med[1] > med[3] * 5 / 4 && med[1] > med[4] * 21 / 20 && med[1] > med[5] * 5 / 4, "who chooses beats who squeaks always, only by need, or too late");
    check(med[0] < med[1] && med[1] < med[2], "the better, the more points");
    check(hurt0 <= 20, "the first 20 seconds are kind: %d%% of the first-time players end in them", hurt0 / 2);
    check(sec[0] >= 40 && sec[0] <= 75 && med[0] * 10 >= medals[0] * 8 && med[0] < medals[1], "a first-time player lasts 40 to 75 s and gets bronze about every other time");
    check(sec[1] >= 110 && sec[1] <= 240 && med[1] >= medals[1] * 9 / 10 && med[1] < medals[2], "a good one lasts about 2 to 4 minutes, silver every other time");
    /* the good player with a thumb on the d-pad (he looks and chooses again twelve times a second, and knows how far the bat drifts) */
    {
        static int sc[200];
        for (int run = 0; run < 200; run++) {
            int dir = 0;
            world_init(&W, (uint32_t)(run + 1) * 977u), bot_reset(&M, (uint32_t)run + 1);
            while (!W.over_t && W.t < 600 * SEC) {
                input in;
                bot_decide(&W, &M, 1, &in);
                if (in.follow) {
                    int d = (int)((in.goal - W.y - (int64_t)W.vy * abs((int)W.vy) / (2 * PAD_BRAKE)) / Q8);
                    if (W.t % 5 == 0) dir = d > 5 ? 1 : d < -5 ? -1 : 0;
                    in.follow = 0, in.pad = 1, in.dir = dir;
                }
                world_step(&W, &in);
            }
            sc[run] = W.score;
        }
        qsort(sc, 200, sizeof *sc, by_int);
        printf("       player 1 good, on the d-pad: median score %4d\n", sc[100]);
        check(sc[100] * 10 >= med[1] * 7, "on the d-pad the good player earns at least 70%% of a finger's (%d%%)", sc[100] * 100 / med[1]);
    }
    /* ... and who drifts up and down in the dark without a squeak, sits on the floor, or squeaks all the time */
    for (uint32_t s = 1; s <= 300; s++) {
        input in = {0};
        world_init(&W, 5000 + s * 77), bot_reset(&M, s);
        memset(seen_at, 0, sizeof seen_at);
        while (!W.over_t && W.t < 120 * SEC) {
            if (W.t % 20 == 0) in.dir = s % 3 == 1 ? 1 : (int)(((uint32_t)W.t * 7919u + s * 104729u) * 2654435761u >> 30) % 3 - 1;
            in.squeak = s % 3 == 2 && W.t % 8 == 0;
            watch(&in);
        }
    }
    check(seen_least >= 30, "no spike was unseen: of %d that ended a run %d had been in sight for less than 24 frames, the least %d", seen_n, seen_short, seen_least);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
