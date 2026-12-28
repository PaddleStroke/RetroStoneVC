/*
 * Walrus Volley: the rules alone (src/play.c, src/bot.c), no screen. The promises of DESIGN.md: the landing mark tells the
 * truth, a beginner who stands still returns the first ball, a bumped ball stays on the screen, the third touch goes over,
 * nobody leaves the court whatever the pads do, a match ends at three, the ladder goes on to the endless rally; then the
 * bots' matches: each rival beats the one before it, a first-time player beats the first one.
 *   walrusvolley_rules [matches]      matches > 0: the balance table over that many seeds
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/walrusvolley/LICENSE.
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
static const input NONE[MAX_PLAYERS] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}};
#define LONGEST (30 * 60 * SEC)

static void bots(world *w, input in[MAX_PLAYERS], const skill *player)
{
    for (int p = 0; p < w->n; p++)
        bot_decide(w, p, p < w->players ? player : &rivals[w->h[p].rival], &in[p]);
}

/* a person who never jumps and only runs under the ring, about 0.3 s after each touch, a few pixels off: what the ladder
 * must hold against, for the ring tells everybody where to stand */
#define FOLLOWER BOT_LEVELS
static void follow(const world *w, input *in)
{
    static rs_rng r;
    static int flight, wait, to, go;
    int home = NET_X - 64, d;
    if (w->t == 0) rs_rng_seed(&r, w->rng.s), flight = -1, wait = go = 0, to = home;
    if (w->phase != PH_RALLY) to = home;
    if (w->flight != flight) flight = w->flight, wait = 18 + rs_rng_range(&r, 5);
    if (wait && !--wait) to = w->land_x < NET_X ? w->land_x - 9 + rs_rng_range(&r, 9) : home;
    d = to - PX(w->h[0].x);
    go = abs(d) > (go ? 2 : 4);
    in->dx = go ? d > 0 ? 1 : -1 : 0;
    in->jump = 0;
}

static void plays(world *w, input in[MAX_PLAYERS], int level)
{
    bots(w, in, &bot_players[level % BOT_LEVELS]);
    if (level == FOLLOWER) follow(w, &in[0]);
}

static void test_serve(void)
{
    int ok = 1;
    for (int r = 0; r <= RIVALS; r++) {
        world w;
        world_init(&w, 1, r, 5 + r);
        while (!(w.ev & EV_DROP)) world_step(&w, NONE);
        while (w.phase == PH_RALLY && !w.rally) world_step(&w, NONE);
        ok &= w.rally == 1;
    }
    check(ok, "a beginner who only stands there sends the first ball over the net, on every rung");
}

static void test_mark(void)
{
    int n = 0, far = 0, late = 0;
    for (int s = 0; s < 110; s++) {
        world w;
        input in[MAX_PLAYERS] = {{0, 0}};
        int flight = -1, rally = 0, x = 0, at = 0;
        world_init(&w, 1, s % RIVALS, 100 + s);
        while (w.phase != PH_OVER && w.phase != PH_MATCH && w.t < LONGEST) {
            bots(&w, in, &bot_players[s % BOT_LEVELS]);
            world_step(&w, in);
            if (w.phase == PH_RALLY && (w.flight != flight || w.rally != rally)) {
                flight = w.flight, rally = w.rally;
                x = w.land_x, at = w.t + w.land_t;
            }
            if (w.ev & EV_SAND) {
                n++;
                far += abs(w.ev_x - x) > 1;
                late += abs(w.t - at) > 1;
            }
        }
    }
    check(n > 200 && !far && !late, "the landing mark is where the ball comes down, to the pixel, and when");
}

/* any pads at all: the court holds */
static void test_wild(void)
{
    int inside = 1, high = 0, over = 1, ends = 1, third = 0, back = 0;
    for (int s = 0; s < 160; s++) {
        world w;
        rs_rng r;
        input in[MAX_PLAYERS] = {{0, 0}};
        rs_rng_seed(&r, 900 + s);
        world_init(&w, 1 + s % 4, s % (RIVALS + 1), 300 + s);
        for (int t = 0; t < 4 * 60 * SEC && w.phase != PH_OVER; t++) {
            for (int p = 0; p < MAX_PLAYERS; p++)
                if (rs_rng_range(&r, 12) == 0) { in[p].dx = rs_rng_range(&r, 3) - 1; in[p].jump = rs_rng_range(&r, 2); }
            int before = w.touches;
            world_step(&w, in);
            for (int p = 0; p < w.n; p++) {
                int x = PX(w.h[p].x), out = w.h[p].side ? x < NET_X + 18 || x > COURT_R - 16 : x < COURT_L + 16 || x > NET_X - 18;
                inside &= !(out && w.phase != PH_ENTER) && PX(w.h[p].y) <= GROUND_Y && PX(w.h[p].y) > NET_TOP - 30;
            }
            if (w.phase != PH_RALLY) continue;
            inside &= PX(w.b.x) >= COURT_L + BALL_R - 1 && PX(w.b.x) <= COURT_R - BALL_R + 1 && PX(w.b.y) <= GROUND_Y;
            if (PX(w.b.y) < high) high = PX(w.b.y);
            over &= w.touches <= TOUCHES;
            if (w.touches == TOUCHES && before == TOUCHES - 1) {        /* the third: it comes down on the other side */
                third++;
                if ((w.ev & EV_BUMP) && (w.land_x > NET_X) == w.touch_side) back++;
            }
        }
        ends &= w.score[0] <= WIN_POINTS && w.score[1] <= WIN_POINTS;
    }
    check(inside, "whatever the pads do, the walruses stay on their side and the ball between the pillars");
    check(high >= -40, "the ball is never far off the screen's top");
    if (high < -40) printf("       up to %d\n", high);
    check(over && third > 50 && !back, "never a fourth touch, and a third bump always goes over the net");
    if (!over || back || third <= 50) printf("       %d of %d third touches come back, more than three: %d\n", back, third, !over);
    check(ends, "no score goes over three");
}

static void test_ladder(void)
{
    world w;
    world_init(&w, 1, 6, 3);
    check(w.total == 6 * WIN_POINTS * POINT_PTS && !world_beaten(&w), "a run that starts on rung 7 starts with the points of the six below, and has beaten nobody yet");
    w.score[0] = WIN_POINTS - 1;
    w.phase = PH_RALLY;
    w.b.x = (COURT_R - 40) * Q16;
    w.b.y = 190 * Q16;
    w.h[1].x = (NET_X + 20) * Q16;
    int seen = 0;
    for (int i = 0; i < 600 && w.rung == 6; i++) { world_step(&w, NONE); seen |= w.ev; }
    check((seen & EV_MATCH) && w.rung == 7 && w.score[0] == 0 && w.h[1].rival == 7, "three points beat a rival, the next one comes");
    world_init(&w, 1, RIVALS, 3);
    w.phase = PH_RALLY;
    w.b.x = 60 * Q16;
    w.b.y = 190 * Q16;
    w.h[0].x = 130 * Q16;
    for (int i = 0; i < 200 && w.phase != PH_OVER; i++) world_step(&w, NONE);
    check(w.phase == PH_OVER && w.total == RIVALS * WIN_POINTS * POINT_PTS, "the endless rally ends with the first ball in the player's sand");
    world a, b;
    input in[MAX_PLAYERS] = {{0, 0}};
    world_init(&a, 4, 0, 77);
    world_init(&b, 4, 0, 77);
    for (int i = 0; i < 6000; i++) { bots(&a, in, &bot_players[1]); world_step(&a, in); }
    for (int i = 0; i < 6000; i++) { bots(&b, in, &bot_players[1]); world_step(&b, in); }
    check(!memcmp(&a, &b, sizeof a), "the same seed plays the same match");
}

/* ---- the balance ---------------------------------------------------------------------------------------------------- */
/* the matches won out of n by a player of a level against a rung */
static int beats(int level, int rung, int n, int *secs, double *rally)
{
    int won = 0, points = 0;
    long t = 0, crossed = 0;
    for (int s = 0; s < n; s++) {
        world w;
        input in[MAX_PLAYERS] = {{0, 0}};
        world_init(&w, 1, rung, 1000 + s * 7919 + rung);
        while (w.phase != PH_MATCH && w.phase != PH_OVER && w.t < LONGEST) {
            plays(&w, in, level);
            world_step(&w, in);
            if (w.ev & EV_POINT) crossed += w.rally, points++;
        }
        won += w.phase == PH_MATCH;
        t += w.t;
    }
    if (secs) *secs = (int)(t / n / SEC);
    if (rally) *rally = (double)crossed / (points ? points : 1);
    return won;
}

/* rival k against the one before it, on both sides in turn */
static int climbs(int k, int n)
{
    int won = 0;
    for (int s = 0; s < n; s++) {
        world w;
        input in[MAX_PLAYERS] = {{0, 0}};
        int left = s & 1 ? k : k - 1, right = s & 1 ? k - 1 : k;
        world_init(&w, 2, 0, 77 + s * 7919 + k);
        w.h[0].legs = rivals[left].legs, w.h[0].power = rivals[left].power;
        w.h[1].legs = rivals[right].legs, w.h[1].power = rivals[right].power;
        while (w.phase != PH_OVER && w.t < LONGEST) {
            bot_decide(&w, 0, &rivals[left], &in[0]);
            bot_decide(&w, 1, &rivals[right], &in[1]);
            world_step(&w, in);
        }
        won += w.phase == PH_OVER && w.won == !(s & 1);
    }
    return won;
}

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static const char *who[BOT_LEVELS + 1] = {"first-time", "good", "very good", "ring only"};
static const int medals[4] = MEDAL_SCORES;

/* n runs from the first rung to the first match lost: the seconds and the score in the middle, those with a bronze at least (%) */
typedef struct runs { int secs, score, bronze; } runs;
static runs play_runs(int l, int n, int say)
{
    static int s[1000], t[1000];
    int got[5] = {0};
    if (n > 1000) n = 1000;
    for (int i = 0; i < n; i++) {
        world w;
        input in[MAX_PLAYERS] = {{0, 0}};
        world_init(&w, 1, 0, 40 + i * 104729);
        while (w.phase != PH_OVER && w.t < 4 * LONGEST) { plays(&w, in, l); world_step(&w, in); }
        int m = 0;
        while (m < 4 && world_beaten(&w) && w.total >= medals[m]) m++;
        got[m]++, s[i] = w.total, t[i] = w.t / SEC;
    }
    qsort(s, (size_t)n, sizeof *s, cmp), qsort(t, (size_t)n, sizeof *t, cmp);
    if (say) printf("%-12s %d s (%d .. %d), score %d (%d .. %d); no medal %d, bronze %d, silver %d, gold %d, pearl %d\n", who[l], t[n / 2], t[n / 10],
                    t[n * 9 / 10], s[n / 2], s[n / 10], s[n * 9 / 10], got[0], got[1], got[2], got[3], got[4]);
    return (runs){t[n / 2], s[n / 2], 100 - got[0] * 100 / n};
}

static void test_balance(void)
{
    int ok = 1, a = beats(0, 0, 40, NULL, NULL), b = beats(1, 1, 30, NULL, NULL), c = beats(1, 7, 30, NULL, NULL), d = beats(FOLLOWER, 7, 30, NULL, NULL);
    for (int k = 1; k < RIVALS; k++) {
        int won = climbs(k, 100);
        if (won < 52) { ok = 0; printf("       %s beats the one before in %d of 100\n", rivals[k].name, won); }
    }
    check(ok, "every rival beats the one before it more often than not");
    check(a >= 24, "a first-time player beats the first rival more often than not");
    check(b >= 24 && c <= 8, "a good player beats the second one, seldom the King");
    check(d <= 16, "running under the ring is not enough against the King");
    if (d > 16) printf("       it wins %d of 30\n", d);
    runs first = play_runs(0, 100, 1), good = play_runs(1, 60, 1);
    check(first.secs >= 45 && first.secs <= 150 && first.bronze >= 40 && first.bronze <= 75, "a first-time player's run: one to two minutes, bronze in about half of them");
    check(good.secs >= 150 && good.secs <= 330 && good.score >= medals[1], "a good one's: some four minutes, silver");
}

static void table(int n)
{
    printf("matches won, crossings a rally, seconds a match (%d each)\n%-12s", n, "");
    for (int r = 0; r < RIVALS; r++) printf("%-16s", rivals[r].name);
    for (int l = 0; l <= BOT_LEVELS; l++) {
        printf("\n%-12s", who[l]);
        for (int r = 0; r < RIVALS; r++) {
            int s;
            double x;
            int won = beats(l, r, n, &s, &x);
            printf("%3d%% %4.1f %3ds  ", won * 100 / n, x, s);
        }
        fflush(stdout);
    }
    printf("\n%-12s%-16s", "the one before", "");
    for (int k = 1; k < RIVALS; k++) printf("%3d%%            ", climbs(k, n) * 100 / n);
    printf("\nruns from the first rung, to the first match lost: the middle one (10 %% .. 90 %%)\n");
    for (int l = 0; l <= BOT_LEVELS; l++) play_runs(l, n, 1);
}

int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 0;
    if (n > 0) { table(n); return 0; }
    printf("walrus volley: the rules\n");
    test_serve();
    test_mark();
    test_wild();
    test_ladder();
    test_balance();
    return fails != 0;
}
