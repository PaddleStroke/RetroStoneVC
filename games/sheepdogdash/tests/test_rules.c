/*
 * Sheepdog Dash: the rules alone (src/play.c, src/bot.c), no screen. The promises of DESIGN.md: no sheep is ever stuck,
 * the flock holds together and does not flicker, a bark drives and a second one scatters, the chain, the black sheep, the
 * stray, the fox, the tractor, the bell; then the bots' runs: how long they last, what they score (the medals are set on them).
 *   sheepdogdash_rules [runs]     runs: the seeds of the balance table (24)
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/sheepdogdash/LICENSE.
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
static const input NONE[MAX_PLAYERS];
static int len(int x, int y) { return isqrt32((uint32_t)(x * x + y * y)); }

/* field n with only `flock` sheep in it, no road, no fox, no bell */
static void quiet(world *w, uint32_t seed, int tall, int n, int flock)
{
    world_init(w, 1, seed, tall);
    world_skip(w, n);
    w->f.road = w->f.foxes = 0;
    w->time = 1 << 24;
    for (int i = 0, k = 0; i < MAX_SHEEP; i++)
        if (w->s[i].state == SS_FIELD && (w->s[i].stray || k++ >= flock)) w->s[i].state = SS_OFF, w->in--;
}
static void dog_at(world *w, int x, int y) { w->d[0].x = Q8(x), w->d[0].y = Q8(y), w->d[0].vx = w->d[0].vy = 0; }
static void steps(world *w, int n, const input *in) { while (n-- > 0) world_step(w, in); }
static int spread(const world *w)               /* the farthest sheep from the flock's middle */
{
    int cx, cy, far = 0;
    flock_centre(w, &cx, &cy);
    for (int i = 0; i < MAX_SHEEP; i++) {
        int d = len((int)(w->s[i].x / Q8_ONE) - cx, (int)(w->s[i].y / Q8_ONE) - cy);
        if (w->s[i].state == SS_FIELD && d > far) far = d;
    }
    return far;
}

/* one sheep anywhere in any field, driven without a single bark: it always gets to the gate */
static void test_never_stuck(void)
{
    int stuck = 0, tries = 0, worst = 0;
    for (int tall = 0; tall < 2; tall++)
        for (int black = 0; black < 2; black++)
            for (int n = 0; n < 8; n++)
                for (int at = 0; at < 81; at++) {
                    world w;
                    int f = 0;
                    quiet(&w, 77u + (uint32_t)n * 13u, tall, n, 1);
                    w.s[0].x = Q8(SHEEP_M + at % 9 * (w.w - 2 * SHEEP_M) / 8);
                    w.s[0].y = Q8(SHEEP_M + at / 9 * (w.h - 2 * SHEEP_M) / 8);
                    w.s[0].black = w.s[0].stray = black;
                    for (; w.phase == PH_PLAY && f < 30 * SEC; f++) {
                        input in[MAX_PLAYERS] = {{0}};
                        bot_decide(&w, 0, 1, &in[0]);
                        in[0].bark = 0;
                        world_step(&w, in);
                    }
                    tries++;
                    stuck += f >= 30 * SEC;
                    if (f > worst) worst = f;
                }
    printf("       (%d places, the slowest %d.%d s)\n", tries, worst / SEC, worst % SEC / 6);
    check(!stuck, "a sheep in any corner, at any fence, behind any bale or pond gets out and through the gate, without a bark");
}

/* a dog that stands in front of a cornered sheep: it slips out */
static void test_corner(void)
{
    int ok = 1;
    for (int c = 0; c < 4; c++) {
        world w;
        quiet(&w, 3, 0, 0, 1);
        int x = c & 1 ? w.w - 26 : 26, y = c & 2 ? w.h - 26 : 26, sx = x < 100 ? 1 : -1, sy = y < 90 ? 1 : -1;
        w.s[0].x = Q8(x), w.s[0].y = Q8(y);
        dog_at(&w, x + sx * 22, y + sy * 22);
        int f = 0;
        while (f < 5 * SEC && len((int)(w.s[0].x / Q8_ONE) - x, (int)(w.s[0].y / Q8_ONE) - y) < 40) world_step(&w, NONE), f++;
        ok &= f < 5 * SEC;
    }
    check(ok, "a sheep that a dog holds in a corner slips past it");
}

static void test_flock(void)
{
    int worst = 0, far = 0;
    long turns = 0, back = 0, moving = 0;
    for (int k = 0; k < 16; k++) {                      /* driven across the first field: together */
        world w;
        quiet(&w, 5u + (uint32_t)k * 31u, k & 1, 0, 6);
        while (w.phase == PH_PLAY && !w.out && w.t < 40 * SEC) {
            input in[MAX_PLAYERS] = {{0}};
            bot_decide(&w, 0, 1, &in[0]);
            world_step(&w, in);
            int s = spread(&w);
            if (s > worst) worst = s;
        }
    }
    printf("       (at most %d px from its middle)\n", worst);
    check(worst < 64, "a driven flock of 6 stays together");
    for (int k = 0; k < 12; k++) {                      /* the pictures: a sheep that turns means it */
        world w;
        int face[MAX_SHEEP] = {0}, was[MAX_SHEEP] = {0}, at[MAX_SHEEP] = {0};
        world_init(&w, 1, 5u + (uint32_t)k * 31u, k & 1);
        while (w.phase != PH_OVER && w.t < 90 * SEC) {
            input in[MAX_PLAYERS] = {{0}};
            bot_decide(&w, 0, 1, &in[0]);
            world_step(&w, in);
            for (int i = 0; i < MAX_SHEEP; i++) {
                const sheep *s = &w.s[i];
                if (s->state != SS_FIELD || w.phase != PH_PLAY) continue;
                moving += abs(s->vx) + abs(s->vy) > 44;
                if (s->face == face[i]) continue;
                turns++;
                back += s->face == was[i] && w.t - at[i] < 24;
                was[i] = face[i], face[i] = s->face, at[i] = w.t;
            }
        }
    }
    check(back * SEC * 4 < moving, "no flicker: a sheep turns to and fro less than once in 4 s of running");
    /* left alone they stand still, then come home */
    world w;
    quiet(&w, 9, 0, 0, 6);
    w.s[0].x = Q8(40), w.s[0].y = Q8(40);
    dog_at(&w, w.w - 10, w.h - 10);
    steps(&w, 14 * SEC, NONE);
    far = spread(&w);
    check(far < 50, "a sheep left behind walks back to the others by itself");
    int32_t x[6], y[6], still = 1;
    for (int i = 0; i < 6; i++) x[i] = w.s[i].x, y[i] = w.s[i].y;
    steps(&w, 5 * SEC, NONE);
    for (int i = 0; i < 6; i++) still &= labs((long)(x[i] - w.s[i].x)) < Q8(8) && labs((long)(y[i] - w.s[i].y)) < Q8(8);
    check(still, "a calm flock grazes where it is (no drift, no shiver)");
}

static void test_bark(void)
{
    world w;
    input in[MAX_PLAYERS] = {{0}};
    quiet(&w, 4, 1, 0, 6);
    int cx, cy, cx2, cy2, before = spread(&w);
    flock_centre(&w, &cx, &cy);
    dog_at(&w, cx, cy + 60);
    in[0].bark = 1;
    world_step(&w, in);
    steps(&w, BARK_T, NONE);
    flock_centre(&w, &cx2, &cy2);
    check(cy - cy2 > 50 && spread(&w) < before + 18 && !w.scatters, "a bark sends the flock away from the dog, together");
    dog_at(&w, cx2, cy2 + 50);
    world_step(&w, in);
    steps(&w, SCATTER_T, NONE);
    check(w.scatters == 1 && spread(&w) > before + 30, "a second one too soon scatters it");
    quiet(&w, 4, 1, 0, 6);
    world_step(&w, in);
    steps(&w, ALERT_T + 1, NONE);
    flock_centre(&w, &cx, &cy);
    dog_at(&w, cx, cy + 50);
    world_step(&w, in);
    check(w.barks == 2 && !w.scatters, "... not one after the \"!\" has gone");
}

static void test_gate(void)
{
    world w;
    quiet(&w, 6, 0, 0, 6);
    for (int i = 0; i < 6; i++) w.s[i].x = Q8(w.f.gate_x - 15 + i % 3 * 15), w.s[i].y = Q8(30 + i / 3 * 14);
    dog_at(&w, w.f.gate_x, 90);
    input in[MAX_PLAYERS] = {{0}};
    in[0].bark = 1;
    world_step(&w, in);
    in[0].bark = 0, in[0].dy = -1;
    int f = 0;
    for (; w.phase == PH_PLAY && f < 6 * SEC; f++) world_step(&w, in);
    check(w.perfect && w.d[0].score == 1 + 2 + 3 + 4 + 5 + 5, "six through in one go: 1 2 3 4 5 5 = 20 points");
    w.time = 7 * SEC;
    f = 0;
    while (w.phase == PH_CLEAR && f++ < 5 * SEC) world_step(&w, NONE);
    check(w.d[0].score == 27 && w.phase == PH_MOVE, "the whole flock before the bell: a point for each second left");
    while (w.phase == PH_MOVE && f++ < 9 * SEC) world_step(&w, NONE);
    check(w.phase == PH_PLAY && w.f.n == 1 && w.in == 7, "the next field: the same flock, and one stray sheep");
    int n = 0;
    for (int i = 0; i < MAX_SHEEP; i++) n += w.s[i].state == SS_FIELD && w.s[i].y > 0 && w.s[i].y < Q8(w.h);
    check(n == 7, "... all of them inside it");
    /* the bell: the ones outside are lost, the run goes on with the rest; none through: over */
    w.time = 3;
    for (int i = 0; i < MAX_SHEEP; i++) if (w.s[i].state == SS_FIELD) { w.s[i].x = Q8(w.f.gate_x), w.s[i].y = Q8(-3); break; }
    steps(&w, 4, NONE);
    check(w.phase == PH_CLEAR && !w.perfect && w.gone == 6 && w.out == 1, "the bell: one through goes on, six stay behind");
    f = 0;
    while (!(w.phase == PH_PLAY && w.f.n == 2) && f++ < 9 * SEC) world_step(&w, NONE);
    check(w.in == 2, "lost sheep stay lost");
    w.time = 2;
    steps(&w, 3, NONE);
    check(w.phase == PH_OVER, "nobody through before the bell: the run is over");
    world_init(&w, 1, 1, 0);
    steps(&w, FREE_T, NONE);
    check(w.time == w.f.time, "the first field's clock waits ten seconds");
}

static void test_black(void)
{
    int way = 0;
    for (int seed = 1; seed < 9; seed++) {
        world w;
        quiet(&w, (uint32_t)seed, 1, 0, 6);
        sheep *s = &w.s[5];
        s->black = s->stray = 1;
        dog_at(&w, w.w / 2, 330);
        input in[MAX_PLAYERS] = {{0}};
        in[0].dy = -1;
        steps(&w, 40, in);
        int cx, cy;
        flock_centre(&w, &cx, &cy);
        way += len((int)(s->x / Q8_ONE) - cx, (int)(s->y / Q8_ONE) - cy) > 30;
    }
    check(way >= 6, "the black sheep goes its own way");
    world w;
    quiet(&w, 6, 0, 0, 2);
    w.s[1].black = w.s[1].stray = 1;
    w.s[1].y = Q8(-3);
    world_step(&w, NONE);
    check(w.d[0].score == 1 + BLACK_BONUS && !w.s[1].stray, "... it pays 5 more, once: then it is one of the flock");
}

static void test_fox(void)
{
    world w;
    quiet(&w, 8, 0, 0, 6);
    w.f.foxes = 1;
    dog_at(&w, 10, w.h - 10);
    int f = 0, seen = 0, grabbed = 0;
    for (; f < 30 * SEC && !w.gone; f++) {
        world_step(&w, NONE);
        if (w.events & EV_FOX) seen = f;
        if (w.events & EV_GRAB) grabbed = f;
    }
    check(w.gone == 1 && seen && grabbed - seen > SEC, "a fox left alone takes one sheep, seen well before");
    quiet(&w, 8, 0, 0, 6);
    w.f.foxes = 1;
    for (f = 0; f < 30 * SEC && w.fx.state != FX_CARRY; f++) world_step(&w, NONE);
    steps(&w, 5, NONE);
    dog_at(&w, (int)(w.fx.x / Q8_ONE), (int)(w.fx.y / Q8_ONE) + 20);
    world_step(&w, NONE);
    check(w.fx.state == FX_FLEE && w.in == 6 && w.s[w.fx.target].state == SS_FIELD, "a dog near it: it drops the sheep and runs");
}

static void test_cart(void)
{
    world w;
    quiet(&w, 8, 0, 0, 6);
    w.f.road = 72;
    for (int i = 0; i < 6; i++) w.s[i].x = Q8(100 + i * 14), w.s[i].y = Q8(72);
    dog_at(&w, 10, w.h - 10);
    int horn = -1, came = -1;
    for (int f = 0; f < 10 * SEC && w.gone < 3; f++) {
        world_step(&w, NONE);
        if (w.events & EV_HORN) horn = f;
        if (w.ct.on && came < 0) came = f;
    }
    check(horn >= 0 && came - horn >= CART_WARN - 1, "the tractor hoots more than a second before it comes");
    check(w.gone == 3 && w.in == 3, "it takes the sheep on the road, three at most");
    quiet(&w, 8, 0, 0, 1);
    w.f.road = 72;
    dog_at(&w, 144, 72);
    int bump = 0;
    for (int f = 0; f < 8 * SEC; f++) { world_step(&w, NONE); bump |= w.d[0].dizzy; }
    check(bump && !w.d[0].dizzy, "a dog on the road is bumped, dizzy a moment, and up again");
}

typedef struct result { int secs, score, fields; } result;
static result bot_run(int players, int level, uint32_t seed, int tall)
{
    world w;
    world_init(&w, players, seed, tall);
    while (w.phase != PH_OVER && w.t < 1200 * SEC) {
        input in[MAX_PLAYERS] = {{0}};
        for (int p = 0; p < players; p++) bot_decide(&w, p, level, &in[p]);
        world_step(&w, in);
    }
    return (result){w.t / SEC, world_score(&w), w.fields};
}
static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

/* n seeds: the medians (and the 10th and 90th per cent) */
static result table(int players, int level, int n, int tall)
{
    int *v[3];
    for (int k = 0; k < 3; k++) v[k] = malloc(sizeof(int) * (size_t)n);
    for (int i = 0; i < n; i++) {
        result r = bot_run(players, level, 100u + (uint32_t)i * 77u, tall);
        v[0][i] = r.secs, v[1][i] = r.score, v[2][i] = r.fields;
    }
    for (int k = 0; k < 3; k++) qsort(v[k], (size_t)n, sizeof(int), cmp);
    printf("       %s, %d dog%s, level %d: %3d s (%d..%d), score %4d (%d..%d), %d fields\n", tall ? "tall" : "wide", players,
           players > 1 ? "s" : " ", level, v[0][n / 2], v[0][n / 10], v[0][n * 9 / 10], v[1][n / 2], v[1][n / 10], v[1][n * 9 / 10],
           v[2][n / 2]);
    result r = {v[0][n / 2], v[1][n / 2], v[2][n / 2]};
    for (int k = 0; k < 3; k++) free(v[k]);
    return r;
}

int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 24;
    static const int all_medals[2][4] = MEDAL_SCORES;
    test_never_stuck();
    test_corner();
    test_flock();
    test_bark();
    test_gate();
    test_black();
    test_fox();
    test_cart();
    for (int tall = 0; tall < 2; tall++) {
        result r[4][BOT_LEVELS];
        const int *medals = all_medals[tall];
        for (int p = 0; p < 4; p++)
            for (int l = 0; l < BOT_LEVELS; l++) r[p][l] = table(p + 1, l, n, tall);
        check(r[0][0].secs >= 60 && r[0][0].secs <= 210 && r[0][0].score >= medals[0] && r[0][0].score < medals[1],
              "a first-time player: 1 to 3.5 minutes, bronze");
        check(r[0][1].score >= medals[1] && r[0][1].score < medals[3], "a good player: silver or gold");
        check(r[0][2].secs >= 120 && r[0][2].secs <= 300, "a very good player's run ends too (2 to 5 minutes)");
        for (int p = 1; p < 4; p++) check(r[p][1].secs >= 90 && r[p][1].secs <= 300, "a run together: 1.5 to 5 minutes");
    }
    result a = bot_run(2, 1, 9, 0), b = bot_run(2, 1, 9, 0);
    check(!memcmp(&a, &b, sizeof a), "the same seed, the same run");
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
