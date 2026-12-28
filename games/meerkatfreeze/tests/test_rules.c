/*
 * Meerkat Freeze: the rules alone (src/play.c, src/bot.c), no screen. The promises of DESIGN.md: the tells are fair (a
 * player who lets go while the red "!" shows is never seen, whatever the field, on a slow phone too), a red "!" always comes
 * before a look, still is safe, the first fields teach one thing at a time, grass and burrows hide, ants tickle, the dash's points; then the bots' runs: how long they last, what
 * they score (the medals are set on them).
 *   meerkatfreeze_rules [runs]     runs: the seeds of the balance table (200)
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/meerkatfreeze/LICENSE.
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
static const input RUN[MAX_PLAYERS] = {{1}, {1}, {1}, {1}};

/* the bird does what we say, from now on (a look: its eyes are open) */
static void bird(world *w, int state, int len)
{
    watcher *a = &w->w[w->act];
    a->state = state, a->t = state == WS_LOOK ? EYES_T : 0, a->len = a->t + len;
}

static void test_fair(void)
{
    int seen = 0, short_red = 0, no_red = 0, looks = 0, fields = 0, far = 0, stuck = 0;
    for (uint32_t s = 1; s <= 60; s++) {
        world w;
        world_init(&w, 1, s * 7919u);
        int was = WS_AWAY, last_red = 0, since = 0, n = 0;
        while (w.f.n < 24 && w.t < 40 * 60 * SEC) {
            input in[MAX_PLAYERS] = {{0}};
            w.sun = SUN_FULL;
            bot_decide(&w, 0, 3, &in[0]);
            world_step(&w, in);
            const watcher *a = &w.w[w.act];
            if (w.phase != PH_PLAY) { was = WS_AWAY; since = 0; continue; }
            if (a->state == WS_RED) last_red = a->len;
            if (a->state == WS_LOOK && was != WS_LOOK) {
                looks++;
                no_red += was != WS_RED;
                short_red += last_red < RED_MIN;
            }
            was = a->state;
            if (w.m[0].ev & EV_SEEN) printf("       (seen: seed %u, field %d, x %d, woke %d)\n", s, w.f.n + 1, (int)(w.m[0].x / Q8_ONE), a->woke);
            if (w.f.n != n) n = w.f.n, since = 0;
            if (++since > 90 * SEC) { stuck++; break; }
        }
        seen += w.m[0].seen;
        fields += w.f.n;
        far += w.f.n >= 24;
    }
    printf("       (%d looks in %d fields)\n", looks, fields);
    check(!no_red && !short_red, "every look comes after a red \"!\" of at least RED_MIN frames");
    check(!seen, "who lets go 18 frames after it, and not on the ants, is never seen");
    check(far == 60 && !stuck, "... and gets through every field");
}

/* the finger goes up on a frame that shows the "!" (0: its first), the game hears of it `lag` frames later: seen? */
static int let_go(int len, int at, int lag)
{
    world w;
    world_init(&w, 1, 5);
    w.f.zones = w.f.beetles = 0;                        /* the open: nowhere to hide */
    w.f.len = 30000;
    bird(&w, WS_AWAY, 200);
    for (int i = 0; i < 120; i++) world_step(&w, RUN);  /* the top speed */
    bird(&w, WS_RED, len);
    for (int i = 0; w.w[0].state != WS_AWAY && w.phase == PH_PLAY; i++) world_step(&w, i < at + lag ? RUN : NONE);
    return w.m[0].seen;
}

static void test_phone(void)
{
    int bad = 0, n = 0, spare = 0;
    for (int len = RED_MIN; len <= 60; len++)
        for (int at = 0; at < len; at++)
            for (int lag = 0; lag <= LAG_T; lag++, n++) bad += let_go(len, at, lag);
    while (!let_go(RED_MIN, RED_MIN - 1, LAG_T + spare + 1)) spare++;
    printf("       (%d stops; on the last frame of the \"!\": %d frames of delay, and %d to spare)\n", n, LAG_T, spare);
    check(!bad, "at top speed, let go on any frame that shows the \"!\", up to LAG_T frames of delay: never seen");
    check(spare >= 5, "... with 5 frames or more to spare");
    check(let_go(RED_MIN, RED_MIN, 60) == 1, "who does not let go is seen");
}

/* the first fields: one new thing at a time */
static void test_lessons(void)
{
    int ok = 1, bluff = 0;
    for (uint32_t s = 1; s <= 40; s++) {
        world w;
        world_init(&w, 1, s * 77u);
        for (int n = 0; n < 6; n++) {
            world_skip(&w, n);
            int has[3] = {0};
            for (int i = 0; i < w.f.zones; i++) has[w.f.z[i].kind]++;
            ok &= !(n < 1 && has[Z_GRASS]) && !(n < 3 && has[Z_ANTS]) && !(n == 1 && !has[Z_GRASS]) && !(n == 3 && !has[Z_ANTS]);
            ok &= w.f.watchers == 1 && w.f.kind[0] == (n == 2 ? WK_HORNBILL : n == 4 ? WK_VULTURE : n == 5 ? WK_OWL : WK_EAGLE);
        }
        world_init(&w, 1, s * 77u);
        for (int i = 0, was = WS_AWAY; i < 20 * SEC; i++) {
            world_step(&w, NONE);
            int is = w.w[0].state;
            if (is != was) bluff += is == WS_HALF || is != (was == WS_AWAY ? WS_RED : was == WS_RED ? WS_LOOK : WS_AWAY);
            was = is;
        }
    }
    check(ok, "the first field: only beetles; then the grass, the hornbill, the ants, the vulture, the owl, one a field");
    check(!bluff, "its bird: asleep, \"!\", the look, asleep again, nothing else");
}

static void test_still(void)
{
    world w;
    int ok = 1;
    for (int field = 0; field < 6; field++) {
        world_init(&w, 1, 5);
        world_skip(&w, field);
        w.m[0].x = Q8(56);
        w.f.zones = 1;                                  /* (no ants there) */
        for (int i = 0; i < 30 * SEC; i++) { world_step(&w, NONE); ok &= !w.m[0].seen; }
    }
    check(ok, "a meerkat that stands still is never seen");
    int looks = 0, slept = 0;                           /* and each look at it ends in the bird nodding off, in every field */
    for (int field = 0; field < 12; field++) {
        world_init(&w, 1, 11u + (uint32_t)field);
        world_skip(&w, field);
        for (int i = 0, was = WS_AWAY; i < 30 * SEC; i++) {
            world_step(&w, NONE);
            const watcher *a = &w.w[w.act];
            if (was == WS_LOOK && a->state != WS_LOOK) looks++, slept += a->state == WS_AWAY && a->nod && w.phase == PH_PLAY;
            was = a->state;
        }
    }
    check(looks > 40 && looks == slept, "every look that finds nobody moving ends in the bird asleep again");
    world_init(&w, 1, 5);
    w.m[0].x = Q8(56);
    bird(&w, WS_LOOK, 80);
    for (int i = 0; i < 12; i++) world_step(&w, RUN);
    check(w.m[0].seen == 1 && w.phase == PH_CAUGHT && w.m[0].state == MS_SEEN, "one that moves is, in the first field too");
    check(w.m[0].was == MS_RUN, "... and the picture of the mistake is what it did: it ran");
    int n = 0;
    while (!world_over(&w) && n < 1000) { world_step(&w, RUN); n++; }
    printf("       (the panel %d frames later)\n", n);
    check(w.end == END_SEEN && w.m[0].out && n >= 40 && n <= 110, "the bird flies off with it: the run is over");
    /* two players: the other one plays on */
    world_init(&w, 2, 5);
    w.f.beetles = 0;
    w.m[0].x = w.m[1].x = Q8(56);
    bird(&w, WS_LOOK, 80);
    static const input one[MAX_PLAYERS] = {{1}, {0}};
    for (int i = 0; i < 12; i++) world_step(&w, one);
    int left = w.sun;
    for (n = 0; w.phase == PH_CAUGHT && n < 1000; n++) world_step(&w, one);
    ok = w.phase == PH_PLAY && w.m[0].out && !w.m[1].out && w.sun == left && !world_looking(&w);
    for (int i = 0; i < 60; i++) world_step(&w, RUN);
    check(ok && w.m[1].x > Q8(80) && w.m[0].x < Q8(80), "two players: one is caught, all waits, then the other one plays on");
    while (w.phase != PH_OVER) world_step(&w, NONE);
    check(w.end == END_NIGHT && w.m[1].state == MS_SLEEP && w.m[0].out, "... until the night, or until it is caught too");
    /* the slide */
    world_init(&w, 1, 5);
    w.f.beetles = 0;
    bird(&w, WS_AWAY, 1000);
    for (int i = 0; i < 100; i++) world_step(&w, RUN);
    int x = (int)(w.m[0].x / Q8_ONE), want = slide_px(w.m[0].v);
    n = 0;
    while (w.m[0].v) { world_step(&w, NONE); n++; }
    int d = (int)(w.m[0].x / Q8_ONE) - x;
    printf("       (the longest slide: %d frames, %d px)\n", n, d);
    check(n + LAG_T < EYES_T && d >= want && d <= want + 1, "the longest slide and a phone's delay fit in the eyes' opening");
}

static void test_places(void)
{
    world w;
    world_init(&w, 1, 5);
    world_skip(&w, 1);
    const zone *g = NULL;
    for (int i = 0; i < w.f.zones; i++) if (w.f.z[i].kind == Z_GRASS) g = &w.f.z[i];
    w.m[0].x = Q8(g->x + 2);
    bird(&w, WS_LOOK, 80);
    int ate = 0;
    while ((int)(w.m[0].x / Q8_ONE) < g->x + g->w - 6) { world_step(&w, RUN); ate = w.m[0].chain; }
    check(!w.m[0].seen && ate >= 2, "in the high grass it runs on while the bird looks, the dash goes on");
    while (!w.m[0].seen && w.m[0].x < Q8(g->x + g->w + 30)) world_step(&w, RUN);
    check(w.m[0].seen && w.m[0].pot == 0 && w.m[0].score == 0, "out of the grass it is seen, and the dash's points are lost");
    world_init(&w, 1, 5);
    w.f.zones = 1;
    w.f.z[0] = (zone){Z_ANTS, 40, 40};
    w.m[0].x = Q8(56);
    bird(&w, WS_AWAY, 30);
    int hop = 0;
    for (int i = 0; i < 2 * ANTS_T && !hop; i++) { world_step(&w, NONE); hop = w.m[0].ev & EV_HOP; }
    check(hop != 0, "on the ants nobody stands still for long");
    bird(&w, WS_LOOK, 80);
    for (int i = 0; i < 6; i++) world_step(&w, NONE);
    int early = w.m[0].seen;
    for (int i = 0; i < 6; i++) world_step(&w, NONE);
    check(!early && w.m[0].seen == 1, "... and a hop is seen, once it has been one");
}

static void test_points(void)
{
    for (int red = 0; red < 2; red++) {
        world w;
        world_init(&w, 1, 5);
        w.f.n = red;                                    /* (the first field's beetles; no double in the first field) */
        bird(&w, WS_AWAY, 1000);
        while (w.m[0].chain < 5) world_step(&w, RUN);
        int safe = w.m[0].score;
        bird(&w, WS_RED, 1);                            /* the finger was a little late: the eyes are opening */
        while (w.m[0].v) world_step(&w, NONE);
        check(safe == 0 && w.m[0].score == (red ? 30 : 15), red ? "from the second field on, stopped while the bird wakes: twice"
                                                                : "five beetles in one dash: 1 + 2 + 3 + 4 + 5, safe when it stops");
    }
    world w;
    world_init(&w, 3, 5);
    w.m[1].x = Q8(w.f.len - 4);
    w.sun = 600;
    bird(&w, WS_AWAY, 1000);
    for (int i = 0; i < 8; i++) world_step(&w, RUN);
    check(w.phase == PH_CLEAR && w.winner == 1 && w.m[1].score >= MELON_POINTS && w.sun > 1000, "the first at the melon: points, and the sun climbs");
    for (int i = 0; i < CLEAR_T + TUNNEL_T + 4; i++) world_step(&w, NONE);
    int home = w.f.n == 1 && w.phase == PH_PLAY;
    for (int p = 0; p < 3; p++) home &= w.m[p].x == 0;
    check(home, "then all of them come out in the next field");
    for (int early = 0; early < 2; early++) {
        world_init(&w, 1, 5);
        w.m[0].x = Q8(w.f.len - 4);
        bird(&w, WS_AWAY, 1000);
        while (w.phase == PH_PLAY) world_step(&w, RUN);
        for (int i = 0; i < CLEAR_T + TUNNEL_T + 40; i++) world_step(&w, early && i == 60 ? NONE : RUN);
        check(w.f.n == 1 && (w.m[0].x > 0) == early, early ? "let go and pressed again before it comes out: it runs at once"
                                                           : "a button never let go since the melon does not run into the next field");
    }
}

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

/* med_t, med_s: the medians; won: runs with at least that medal (bronze, silver, gold, pearl) */
static void balance(int players, int level, int runs, int *med_t, int *med_s, int won[4])
{
    static const int medals[4] = MEDAL_SCORES;
    int *t = malloc(sizeof(int) * (size_t)runs), *s = malloc(sizeof(int) * (size_t)runs), *f = malloc(sizeof(int) * (size_t)runs);
    int night = 0, ants = 0, first = 0;
    long dbl = 0;
    memset(won, 0, 4 * sizeof *won);
    for (int k = 0; k < runs; k++) {
        world w;
        world_init(&w, players, 1000u + (uint32_t)k * 7919u);
        while (w.phase != PH_OVER && w.t < 20 * 60 * SEC) {
            input in[MAX_PLAYERS] = {{0}};
            for (int p = 0; p < players; p++) bot_decide(&w, p, level, &in[p]);
            world_step(&w, in);
            for (int p = 0; p < players; p++) ants += (w.m[p].ev & EV_SEEN) && w.m[p].ants >= ANTS_T;
        }
        night += w.end == END_NIGHT, first += w.t < 20 * SEC;
        for (int i = 0; i < 4; i++) won[i] += w.m[0].score >= medals[i];
        t[k] = w.t / SEC, s[k] = w.m[0].score, f[k] = w.f.n + 1;
        for (int p = 0; p < players; p++) dbl += w.m[p].doubles;
    }
    qsort(t, (size_t)runs, sizeof(int), cmp), qsort(s, (size_t)runs, sizeof(int), cmp), qsort(f, (size_t)runs, sizeof(int), cmp);
    printf("       %d player%s, level %d: %3d s (%d..%d), score %4d (%d..%d), field %d (%d..%d), doubled %.1f; %% night %d, the ants %d, "
           "under 20 s %d; medals %d %d %d %d\n", players, players > 1 ? "s" : " ", level, t[runs / 2], t[runs / 10], t[runs * 9 / 10],
           s[runs / 2], s[runs / 10], s[runs * 9 / 10], f[runs / 2], f[runs / 10], f[runs * 9 / 10], (double)dbl / runs / players,
           night * 100 / runs, ants * 100 / runs / players, first * 100 / runs, won[0] * 100 / runs, won[1] * 100 / runs,
           won[2] * 100 / runs, won[3] * 100 / runs);
    *med_t = t[runs / 2], *med_s = s[runs / 2];
    free(t), free(s), free(f);
}

int main(int argc, char **argv)
{
    int runs = argc > 1 ? atoi(argv[1]) : 200, t[4], s[4], m[4][4], t4, s4, m4[4];
    printf("the rules:\n");
    test_fair();
    test_phone();
    test_lessons();
    test_still();
    test_places();
    test_points();
    printf("the balance (%d runs a line: medians, the middle 80 %%):\n", runs);
    for (int l = 0; l < 4; l++) balance(1, l, runs, &t[l], &s[l], m[l]);
    balance(4, 1, runs, &t4, &s4, m4);
    check(t[0] >= 40 && t[0] <= 65, "a first-time player's run: 40 to 60 seconds or so");
    check(m[0][0] * 100 >= runs * 40 && m[0][0] * 100 <= runs * 65, "... the bronze medal in about half of them");
    check(t[1] >= 110 && t[1] <= 240 && m[1][1] * 2 >= runs, "a good player: two to four minutes, silver in half of them");
    check(m[2][2] * 100 >= runs * 35 && m[2][3] * 2 < runs, "a very good one: gold, now and then the pearl");
    check(t[2] < 6 * 60 && t[3] < 8 * 60, "nobody runs for ever");
    check(t4 >= 60 && t4 < 6 * 60, "four players: a match of a few minutes");
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
