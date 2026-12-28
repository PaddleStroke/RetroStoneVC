/*
 * Kangaroo Rounds: the rules alone (src/play.c, src/rivals.c, src/bot.c), no screen. The promises of DESIGN.md: a tell is
 * always as long as the last time, a hop in time beats every blow but the sweep, a boop stops every wind-up and bounces off
 * two raised gloves, the later the better, the first lesson waits, a state never ends nowhere whatever the buttons do; then
 * the bots, with a person's reaction time and errors: who reads goes further than who mashes, each rival is harder.
 *   kangaroorounds_rules [runs]      runs > 0: the balance table over that many seeds
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE.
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
static const input NONE[2] = {{0, 0}, {0, 0}};
#define LONGEST (20 * 60 * SEC)

/* the bout at rung r, its rival about to begin move k */
static void at_move(world *w, int r, int k)
{
    for (int s = 1; s < 4000; s++) {
        world_init(w, 1, r, (uint32_t)s);
        w->phase = PH_FIGHT, w->h[1].seq = 5;
        w->last = k == kind_of(rivals[r].book[0]) ? -1 : kind_of(rivals[r].book[0]), w->same = 0;
        w->wait = 1;
        world_step(w, NONE);
        if (w->h[1].kind == k) return;
    }
    printf("  (rival %d never does move %d)\n", r, k);
    fails++;
}

/* presses hop (1) or boop (2) `before` frames before the blow lands; returns the world just after */
static void answer(world *w, int what, int before)
{
    input in[2] = {{what == 1, what == 2}, {0, 0}};
    int land = w->h[1].dur + BLOW_AT, t = w->h[1].t;
    while (t < land - before) world_step(w, NONE), t++;
    world_step(w, in);
    for (int i = 0; i < before + 1; i++) world_step(w, NONE);
}

static void test_moves(void)
{
    int hop = 1, never = 1, stop = 1, bounce = 1, late = 1, tells = 1, moves = 0;
    for (int r = 0; r < RIVALS; r++)
        for (int k = 0; k < K_COUNT; k++) {
            if (!rivals[r].tell[k]) continue;
            world w;
            moves++;
            at_move(&w, r, k);
            tells &= w.h[1].dur >= TELL_MIN && w.h[1].dur == rivals[r].tell[k];
            if (k == K_FEINT || k == K_CURL || k == K_NAP) continue;
            for (int b = HOP_OUT + 1; b < HOP_SAFE - 1; b++) {
                at_move(&w, r, k);
                if (b > w.h[1].dur - 1) break;
                answer(&w, 1, b);
                if (k == K_SWEEP) never &= w.h[1].pts == rivals[r].blow;
                else hop &= !w.h[1].pts;
            }
            for (int b = JAB_HIT + 4; b < w.h[1].dur; b++) {
                at_move(&w, r, k);
                answer(&w, 2, b);
                int got = w.h[0].pts;
                if (KIND_OPEN(k)) stop &= got >= 1 && !w.h[1].pts, late &= (got == 2) == (b - JAB_HIT - BLOW_AT <= LATE_STOP);
                else bounce &= got == 0;
            }
        }
    printf("  (%d moves of %d rivals)\n", moves, RIVALS);
    check(tells, "every tell is always as long, never under the shortest one");
    check(hop, "a hop pressed in the half second before it beats every blow ...");
    check(never, "... but the sweep");
    check(stop, "a boop stops every wind-up, at any moment of it");
    check(late, "... and pays one more in its last moments");
    check(bounce, "a boop at a rival whose gloves are up never counts");
}

static void test_kick(void)
{
    world w;
    int pts[2];
    for (int i = 0; i < 2; i++) {
        at_move(&w, 0, K_PUNCH);
        answer(&w, 1, i ? 8 : 24);
        const input boop[2] = {{0, 1}, {0, 0}};
        world_step(&w, boop);
        for (int k = 0; k < 40; k++) world_step(&w, NONE);
        pts[i] = w.total;
    }
    check(pts[0] == PAY_KICK, "out of the hop, a boop is a kick: two points");
    check(pts[1] == PAY_KICK + 1, "... three when the hop was a close call");
    world_init(&w, 1, 0, 3);                            /* a hop on the spot, before a rival that only stands there open */
    w.phase = PH_FIGHT, w.h[1].act = A_OPEN, w.h[1].t = 0, w.h[1].dur = 200;
    const input hop[2] = {{1, 0}, {0, 0}}, up[2] = {{0, 1}, {0, 0}};
    world_step(&w, hop);
    for (int k = 0; k < 14; k++) world_step(&w, NONE);
    world_step(&w, up);
    for (int k = 0; k < 20; k++) world_step(&w, NONE);
    check(w.total == PAY_JAB, "... one when the hop got away from nothing");
}

static void test_curl(void)
{
    world w;
    const input boop[2] = {{0, 1}, {0, 0}};
    at_move(&w, 5, K_CURL);
    for (int i = 0; i < 20; i++) world_step(&w, NONE);
    world_step(&w, boop);
    for (int i = 0; i < 12; i++) world_step(&w, NONE);
    check(w.h[1].pts == rivals[5].blow, "the ball of spikes hurts who boops it");
}

static void test_teach(void)
{
    world w;
    world_init(&w, 1, 0, 3);
    w.teach = 3;
    while (!w.hold && w.t < LONGEST) world_step(&w, NONE);
    int first = w.sign == SIGN_HOP, t = w.h[1].t;
    for (int i = 0; i < 100; i++) world_step(&w, NONE);
    check(first && w.h[1].t == t, "the first lesson: the ring stands still, the sign says hop");
    const input hop[2] = {{1, 0}, {0, 0}}, boop[2] = {{0, 1}, {0, 0}};
    world_step(&w, boop);
    check(w.h[1].t == t, "... the other button does not count");
    world_step(&w, hop);
    while (!w.hold && w.t < LONGEST) world_step(&w, NONE);
    check(w.sign == SIGN_BOOP && out_of_reach(&w.h[0]), "... then, in the air, it says boop");
    world_step(&w, boop);
    for (int i = 0; i < 40; i++) world_step(&w, NONE);
    check(w.total == PAY_KICK && !w.teach && !w.hold, "... and that is the first kick");
}

/* mashing: a poked guard answers with its gloves up, never with a move that a boop wins; and what a run was given is no medal */
static void test_poked(void)
{
    const input boop[2] = {{0, 1}, {0, 0}};
    int up = 1, n = 0;
    for (int r = 0; r < RIVALS; r++)
        for (int s = 1; s < 300; s++) {
            world w;
            world_init(&w, 1, r, (uint32_t)s);
            w.phase = PH_FIGHT, w.last = K_NAP, w.same = 1, w.wait = 40;
            world_step(&w, boop);
            for (int i = 0; i < 60 && w.h[1].act == A_GUARD; i++) world_step(&w, NONE);
            n++, up &= !KIND_OPEN(w.h[1].kind);
        }
    check(up && n, "a poked guard never answers with a move that a boop wins");
    int one = 1, two = 1, shut = 1, later = 1;          /* the first boop on raised gloves is free, a second one right after it is not */
    for (int r = 0; r < RIVALS; r++)
        for (int wait = 0; wait < 2; wait++) {
            world w;
            world_init(&w, 1, r, 5);
            w.phase = PH_FIGHT, w.wait = 400;
            world_step(&w, boop);
            for (int i = 0; i < 30; i++) world_step(&w, NONE), w.wait = 400;
            one &= !w.h[1].pts && w.h[0].act == A_REST;
            for (int i = 0; i < wait * POKE_AGAIN; i++) world_step(&w, NONE), w.wait = 400;
            world_step(&w, boop);
            for (int i = 0; i < 30; i++) {
                world_step(&w, NONE);
                if (w.h[1].act == A_GUARD) w.wait = 400;
                shut &= w.h[1].act == A_GUARD || w.h[1].act == A_BLOW;
            }
            if (wait) later &= !w.h[1].pts;
            else two &= w.h[1].pts == SHOVE && w.h[0].act == A_DIZZY && w.sign == SIGN_WAIT;
        }
    check(one, "the first boop on two raised gloves only bounces off");
    check(two && shut, "... a second one right after it is a point for the rival, who stays on its guard");
    check(later, "... but not one a second later");
    world w;
    world_init(&w, 1, 5, 3);
    int none = world_beaten(&w);
    w.phase = PH_WON, w.pt = WON_T - 1;
    world_step(&w, NONE);
    check(!none && world_beaten(&w) == 1, "a run that starts higher has beaten nobody yet, then one");
}

/* a bout: both count from nothing to the same number; the first one lost is the end of the run */
static void test_bout(void)
{
    int even = 1, after = 1;
    for (int r = 0; r <= RIVALS; r++) {
        world w;
        world_init(&w, 1, r, 7);
        even &= !w.h[0].pts && !w.h[1].pts && w.total == rung_base(r);
        while (w.phase != PH_OVER && w.t < LONGEST) world_step(&w, NONE);
        even &= w.phase == PH_OVER && w.h[1].pts >= GOAL && w.total == rung_base(r) && !world_beaten(&w);
        after &= w.t > 7 * SEC / 2;
    }
    check(even, "both start a bout with nothing, six points of the rival end the run");
    check(after, "... who does nothing lasts longer than three seconds and a half");
    world w;
    world_init(&w, 1, 0, 7);
    w.phase = PH_WON, w.pt = 0, w.h[0].pts = GOAL, w.h[1].pts = 3;
    while (w.phase == PH_WON) world_step(&w, NONE);
    check(w.total == 2 * PAY_MARGIN && w.rung == 1 && !w.h[0].pts && !w.h[1].pts, "a bout won pays its margin, the next one starts at nothing each");
}

static int over(const world *w) { return w->phase == PH_OVER; }

static void test_hostile(void)
{
    int ok = 1, ends = 1;
    for (int s = 0; s < 200; s++) {
        world w;
        rs_rng r;
        rs_rng_seed(&r, 900 + (uint32_t)s);
        world_init(&w, 1 + s % 2, s % (RIVALS + 1), (uint32_t)s);
        if (s % 5 == 0) w.teach = 3;
        while (!over(&w) && w.t < LONGEST) {
            input in[2];
            for (int p = 0; p < 2; p++) in[p].hop = rs_rng_range(&r, 100) < s % 40, in[p].boop = rs_rng_range(&r, 100) < s * 7 % 40;
            world_step(&w, in);
            ok &= w.h[0].pts >= 0 && w.h[0].pts < GOAL + 3 && w.h[1].pts >= 0 && w.h[1].pts < GOAL + 3 && w.h[0].buf >= 0 && w.who >= 0 && w.who < RIVALS;
            ok &= w.h[1].blow <= 3 && w.stop < 20;
        }
        ends &= over(&w) || (w.players == 2 && s % 40 == 0);
    }
    check(ok, "whatever the buttons do, the world stays sane");
    check(ends, "... and every run ends");
}

/* ---- the balance ---------------------------------------------------------------------------------------------------------- */
/* two players: whoever was hit and presses hop gets away, however well the other one times the next jab */
static void test_versus(void)
{
    int away = 1;
    for (int early = -2; early <= JAB_HIT + 2; early++) {
        world w;
        world_init(&w, 2, 0, 9);
        while (w.phase != PH_FIGHT) world_step(&w, (input[2]){{0, 0}, {0, 0}});
        world_step(&w, (input[2]){{0, 1}, {0, 0}});
        for (int t = 0; t < 70; t++) {
            boxer *b = &w.h[1];
            input in[2] = {{0, 0}, {0, 0}};
            if (b->act == A_DIZZY) in[1].hop = 1, in[0].boop = b->dur - b->t == early + 2;
            world_step(&w, in);
        }
        if (w.h[0].pts != PAY_JAB) away = 0;
    }
    check(away, "two players: a hop gets away from any second jab");
}

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static const char *who[BOT_LEVELS] = {"first-time", "good", "very good", "masher"};

static const int medals[4] = MEDAL_SCORES;
typedef struct tally { int score, secs, rung, medal[5], won[RIVALS], met[RIVALS]; } tally;
static tally runs(int level, int from, int n, int say)
{
    static int sc[4096], ti[4096], ru[4096];
    tally r;
    memset(&r, 0, sizeof r);
    if (n > 4096) n = 4096;
    for (int s = 0; s < n; s++) {
        world w;
        world_init(&w, 1, from, 1000 + (uint32_t)s * 7);
        while (!over(&w) && w.t < LONGEST) {
            input in[2] = {{0, 0}, {0, 0}};
            bot_decide(&w, 0, level, &in[0]);
            world_step(&w, in);
        }
        int m = 0;
        while (m < 4 && world_beaten(&w) && w.total >= medals[m]) m++;
        r.medal[m]++;
        sc[s] = w.total, ti[s] = w.t / SEC, ru[s] = w.rung + w.defence;
        for (int k = from; k < RIVALS; k++) r.met[k] += w.rung >= k, r.won[k] += w.rung > k;
    }
    qsort(sc, (size_t)n, sizeof(int), cmp), qsort(ti, (size_t)n, sizeof(int), cmp), qsort(ru, (size_t)n, sizeof(int), cmp);
    r.score = sc[n / 2], r.secs = ti[n / 2], r.rung = ru[n / 2];
    if (say) printf("  %-11s score %3d %3d %3d (10%%, median, 90%%)  %3d s (90%%: %d s)  rung %d (90%%: %d)  no medal %d, bronze %d, silver %d, gold %d, pearl %d\n", who[level], sc[n / 10],
                          r.score, sc[n * 9 / 10], r.secs, ti[n * 9 / 10], r.rung + 1, ru[n * 9 / 10] + 1, r.medal[0], r.medal[1], r.medal[2], r.medal[3], r.medal[4]);
    return r;
}

static void balance(int n)
{
    tally t[BOT_LEVELS];
    int solo[BOT_LEVELS][RIVALS];
    printf("runs from the first rung, %d a line:\n", n);
    for (int l = 0; l < BOT_LEVELS; l++) t[l] = runs(l, 0, n, 1);
    printf("bouts won, %% (");
    for (int k = 0; k < RIVALS; k++) printf("%s%s", rivals[k].name, k < RIVALS - 1 ? ", " : ")\n");
    for (int l = 0; l < BOT_LEVELS; l++) {
        printf("  %-11s", who[l]);
        for (int k = 0; k < RIVALS; k++) {
            tally u = runs(l, k, n, 0);
            solo[l][k] = u.won[k] * 100 / (u.met[k] ? u.met[k] : 1);
        }
        printf(" ->");
        for (int k = 0; k < RIVALS; k++) printf(" %3d", solo[l][k]);
        printf("\n");
    }
    check(solo[0][0] >= 70, "a first-time player beats the first rival more often than not");
    check(t[1].score > t[0].score && t[2].score > t[1].score, "who reads better goes further");
    check(solo[3][0] * 2 < solo[0][0] && t[3].score * 2 < t[0].score && t[3].medal[0] > t[0].medal[0], "mashing is worse than a first try: against the first rival, in points and in medals");
    check(solo[2][7] < solo[2][0] && solo[1][6] < solo[1][1], "the ladder climbs");
    check(t[0].secs >= 35 && t[0].secs <= 75 && t[0].medal[0] * 10 >= n * 3 && t[0].medal[0] * 10 <= n * 7, "a first-time player's run: about a minute, a medal in half of them");
    check(t[1].secs >= 90 && t[1].secs <= 240 && t[1].score >= medals[1], "a good one's: two to four minutes, silver at least");
    int first = 0, len = 0;
    for (int s = 0; s < 40; s++) {
        world w;
        world_init(&w, 2, 0, 50 + (uint32_t)s);
        while (!over(&w) && w.t < LONGEST) {
            input in[2];
            for (int p = 0; p < 2; p++) bot_decide(&w, p, 1, &in[p]);
            world_step(&w, in);
        }
        first += w.won == 0, len += w.t / SEC;
    }
    printf("two equal players: the left one wins %d of 40, a match lasts %d s\n", first, len / 40);
    check(first > 8 && first < 32, "two players: no side is better");
}

int main(int argc, char **argv)
{
    test_moves();
    test_kick();
    test_curl();
    test_teach();
    test_versus();
    test_poked();
    test_bout();
    test_hostile();
    balance(argc > 1 && atoi(argv[1]) > 0 ? atoi(argv[1]) : 100);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
