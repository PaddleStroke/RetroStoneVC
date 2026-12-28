/*
 * Badger Junction: the rules alone (src/play.c, plan.c, bot.c), no screen. The promises of DESIGN.md: a switch is locked under
 * a train, a tap a little too early still counts, trains that touch and a wrong shed end the run, the D-pad reaches every
 * switch in two steps; then the proof that every train let in has a way home: a player who follows the solver's plan never
 * loses, whatever the seed; also after a person has played for a while, whatever he left behind. Then the bots' runs.
 *   badgerjunction_rules [--proof RUNS] [--bots RUNS]
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
 */
#define _POSIX_C_SOURCE 200809L
#include <time.h>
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
static const bj_input NONE;

static void bare(bj_world *w)                           /* a yard nobody comes to */
{
    bj_init(w, 5);
    w->wait = 1 << 28;
}
static bj_train *put(bj_world *w, int i, int kind, int lane, int to, int u, int v)
{
    bj_train *t = &w->tr[i];
    memset(t, 0, sizeof *t);
    t->st = TR_ON, t->kind = (uint8_t)kind, t->lane[0] = (uint8_t)lane, t->to = (uint8_t)to, t->cars = (uint8_t)bj_kind_cars(kind);
    t->nose = u * Q8, t->v = v, t->age = 100;
    return t;
}
static void steps(bj_world *w, int n) { while (n-- > 0) bj_step(w, &NONE); }
static void tap(bj_world *w, int s) { bj_input in = NONE; in.tap = 1 << s; bj_step(w, &in); }

static void test_switches(void)
{
    static bj_world w;
    int ok = 1;
    bare(&w);
    put(&w, 0, TK_COACH, 1, 1, 0, 256), steps(&w, 400);
    check(w.home == 1 && w.score == 1, "straight switches: a train stays on its track, home, a point");
    for (int from = 0; from < LANES; from++)
        for (int to = 0; to < LANES; to++) {
            int way = 0;
            for (int m = 0; m < 32; m++) {
                bare(&w);
                for (int s = 0; s < SWITCHES; s++) w.sw[s] = m >> s & 1;
                uint8_t l[COLS + 1];
                int out = (put(&w, 0, TK_COACH, from, to, 0, 256), bj_out(&w, &w.tr[0], l));
                steps(&w, 400);
                ok &= (w.home == 1) == (out == to) && (w.crash == CR_SHED) == (out != to);
                way |= out == to;
            }
            ok &= way;
        }
    check(ok, "every tunnel leads to every shed; the way foretold is the way taken; a wrong shed ends the run");

    bare(&w);
    put(&w, 0, TK_COACH, 0, 0, ZONE0(0) - 2, 256);
    steps(&w, 6);
    ok = w.lock[0] && !w.lock[1];
    tap(&w, 0);
    ok &= !w.sw[0] && (w.events & EV_LOCKED);
    steps(&w, ZONE + 54 + 40);
    ok &= !w.lock[0] && !w.sw[0];
    tap(&w, 0);
    check(ok && w.sw[0] && w.phase == PH_PLAY, "a switch is locked while a train is on it, free after it; a tap in vain is forgotten");
    bare(&w);
    put(&w, 0, TK_COACH, 0, 0, ZONE0(0) - 2, 256);
    steps(&w, 6);
    while (w.lock[0]) {
        static bj_world x;
        x = w;
        steps(&x, LOCK_EARLY - 2);
        if (!x.lock[0]) { tap(&w, 0); break; }
        steps(&w, 1);
    }
    ok = !w.sw[0];
    steps(&w, LOCK_EARLY);
    check(ok && w.sw[0], "... but one a few frames too early is done as soon as the train is off");
    ok = 1;
    for (int gap = 1; gap <= LOCK_EARLY; gap++)         /* tapped twice, the first time while it is still locked */
        for (int early = 1; early <= gap; early++) {
            bare(&w);
            put(&w, 0, TK_COACH, 0, 0, ZONE0(0) - 2, 256), steps(&w, 6);
            for (;;) {
                static bj_world x;
                x = w, steps(&x, early);
                if (!x.lock[0]) break;
                steps(&w, 1);
            }
            tap(&w, 0), steps(&w, gap - 1), tap(&w, 0), steps(&w, LOCK_EARLY + 2);
            ok &= w.sw[0] && w.throws == 1;
            tap(&w, 0), ok &= !w.sw[0];
        }
    check(ok, "... and an impatient second tap does not take it back");

    bare(&w);
    put(&w, 0, TK_FREIGHT, 2, 2, 120, 100), put(&w, 1, TK_RAILCAR, 2, 2, 20, 400);
    steps(&w, 300);
    check(w.crash == CR_TRAINS, "a quick one runs into a slow one on the same track");
    bare(&w);
    put(&w, 0, TK_COACH, 0, 1, 30, 200), put(&w, 1, TK_COACH, 1, 0, 30, 200), w.sw[0] = 1;
    steps(&w, 300);
    check(w.crash == CR_TRAINS && w.crash_u > ZONE0(0) && w.crash_u < ZONE1(0), "two that change places at once meet in the crossing");
    bare(&w);
    for (int i = 0; i < LANES; i++) put(&w, i, TK_LONG, i, i, 30, 200);
    steps(&w, 600);
    check(w.home == 4 && w.phase == PH_PLAY, "four side by side do not touch");
}

/* what is judged is what is seen: a car's picture is 26 px long; two may overlap by 6 px at the most, and a crossing is locked for as
 * long as any of the train is on it */
static int hit_after(int lane, int to, int cross, int behind)      /* a second coach so many px behind the first one's tail: do they hit? */
{
    static bj_world w;
    bare(&w);
    w.sw[0] = w.sw[3] = (uint8_t)cross;
    put(&w, 0, TK_COACH, 1, 1, 100 - ZONE_FIRST, 256), put(&w, 1, TK_COACH, lane, to, 100 - ZONE_FIRST - bj_length(&w.tr[0]) - behind, 256);
    steps(&w, 420);
    return w.crash == CR_TRAINS;
}
static void test_seen(void)
{
    static bj_world w;
    int ok = !hit_after(1, 1, 0, 0) && !hit_after(1, 1, 0, -6) && hit_after(1, 1, 0, -7) && hit_after(1, 1, 0, -30);
    check(ok, "one behind the other: they hit when the pictures overlap by more than 6 px, not before");
    ok = !hit_after(0, 0, 0, -54);
    for (int d = -54; d <= 20; d++) ok &= hit_after(0, 0, 1, d) == (d < -6);
    check(ok, "changing places: side by side they hit, one after the other they do not; on straight tracks never");
    ok = 1;
    for (int kind = 0; kind < TK_COUNT; kind++) {
        bare(&w), w.sw[0] = 1;
        put(&w, 0, kind, 0, 1, 0, 200);
        for (int k = 0; k < 600; k++) {
            steps(&w, 1);
            int nose = (int)(w.tr[0].nose >> 8), on = w.tr[0].st && nose >= ZONE0(0) && nose - bj_length(&w.tr[0]) <= ZONE1(0);
            ok &= w.lock[0] == on;
        }
    }
    check(ok, "a crossing is locked while any of a train is on it, and no longer");
}

/* however the switches lie when a run begins, the first train comes, and soon */
static void test_first(void)
{
    int slow = 0;
    for (int k = 0; k < 32 * 20; k++) {
        bj_world w;
        int f = 0;
        bj_init(&w, (uint32_t)k * 77 + 1);
        for (int s = 0; s < SWITCHES; s++) if (k >> s & 1) tap(&w, s);
        for (; f < 10 * SEC && !w.sent; f++) bj_step(&w, &NONE);
        if (f > slow) slow = f;
    }
    check(slow < 5 * SEC, "however the switches lie, the first train comes within 5 s");
}

/* the hand shows w.plan's first throw: a newcomer who throws whatever switch first and then does what the hand shows brings the first train home */
static void test_hand(void)
{
    int ok = 1;
    for (int s = 0; s < SWITCHES; s++)
        for (int after = 41; after < 120; after += 10) {
            static bj_world w;
            bj_init(&w, 6);
            while (!w.sent) steps(&w, 1);
            steps(&w, after), tap(&w, s);
            for (int f = 0; f < 700 && !w.home && w.phase == PH_PLAY; f++)
                if (f % 30 == 29 && !w.taught && w.plan.n) tap(&w, w.plan.j[0].sw);
                else steps(&w, 1);
            ok &= w.home == 1 && w.taught;
        }
    check(ok, "who throws the wrong one first and then follows the hand gets the first train home");
}

static void test_cursor(void)
{
    static bj_world w;
    int ok = 1, worst = 0;
    static const int d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int from = 0; from < SWITCHES; from++)
        for (int to = 0; to < SWITCHES; to++) {
            int best = 99;
            for (int m = 0; m < 16; m++) {
                bare(&w), w.cur = from;
                if (w.cur == to) best = 0;
                for (int k = 0; k < 2; k++) {
                    bj_input in = NONE;
                    in.du = d[m >> (2 * k) & 3][0], in.dv = d[m >> (2 * k) & 3][1];
                    bj_step(&w, &in), bj_step(&w, &NONE);
                    if (w.cur == to && k + 1 < best) best = k + 1;
                }
            }
            if (best > worst) worst = best;
        }
    check(worst <= 2, "the D-pad: from any switch to any other in two steps");
    bare(&w), w.cur = 0;
    bj_input in = NONE;
    in.du = 1;
    int f = 0;
    for (; f < 60 && w.cur != 3; f++) bj_step(&w, &in);
    ok = w.cur == 3 && f < 20;
    check(ok, "... held: along the whole row in a third of a second");
}

/* ---- the proof ------------------------------------------------------------------------------------------------------------------ */
static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

static double now_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
    return (double)t.tv_sec * 1e6 + (double)t.tv_nsec / 1e3;
}

static void test_proof(int runs)
{
    double worst = 0, all = 0;
    long frames = 0, slow = 0;
    static const int notice[2] = NOTICE, react[2] = REACT;
    long trains = 0, tries = 0, throws = 0, late = 0, held = 0;
    int lost = 0, hasty = 0, nodes = 0, soon = 1 << 20, close = 1 << 20, top = 0, dry = 0, one = 0;
    for (int r = 0; r < runs; r++) {
        static bj_world w;
        static bj_bot b, h;
        bj_init(&w, (uint32_t)r * 2654435761u + 99);
        bj_bot_init(&b, 1, 0), bj_bot_init(&h, (uint32_t)r + 5, 0);
        int person = r % 3 == 2 ? (r / 3 % 40) * SEC : 0, took = 0, last = -99, was = 0;    /* every third run a person begins */
        for (int f = 0; f < 4 * 60 * SEC; f++) {
            bj_input in;
            if (person && f < person) bj_bot_step(&w, &h, BOT_GOOD, &in);
            else {
                if (person && !took) {                  /* now the plan: what he left, if there is a way at all */
                    static const bj_care care = {8, 1, 0, 6, PLAN_MAX};
                    took = 1;
                    if (w.phase != PH_PLAY || !bj_solve(&w, NULL, &care, &w.plan)) { held++; break; }
                }
                bj_bot_step(&w, &b, BOT_SOLVER, &in);
            }
            if (in.tap && (!person || took)) {
                if (f - last < close && f - last > 0 && last > 0 && w.sent > EASY_2) close = f - last;
                last = f, throws++;
            }
            static bj_world before, again;
            before = w;
            double a = now_us();
            bj_step(&w, &in);
            a = now_us() - a, all += a, frames++;
            for (int k = 0; k < 5 && a > 20; k++) {     /* (not the machine's own pauses) */
                again = before;
                double c = now_us();
                bj_step(&again, &in);
                c = now_us() - c;
                if (c < a) a = c;
            }
            if (a > worst) worst = a;
            slow += a > 100;
            if (w.events & EV_SIGNAL) {
                int k = 0;
                for (int i = 0; i < TRAINS; i++) if (w.tr[i].st == TR_ON && w.tr[i].age == 0) k = i;
                int n = (int)((MOUTH * Q8 - w.tr[k].nose) / w.tr[k].v);
                if (n < soon) soon = n;
                for (int i = 0; i < w.plan.n; i++)      /* (the pace has gone on by a train since: at most a frame less) */
                    hasty += w.plan.j[i].train == k && w.plan.j[i].at - (int)w.frames < bj_pace(&w, react) - 1;
                if (w.plan.nodes > nodes) nodes = w.plan.nodes;
                trains++, tries += was;
                if (was > dry) dry = was;
            }
            was = w.tries;
            int on = bj_active(&w);
            if (on > top) top = on;
            if (w.sent <= 4 && on > 2) one++;
            if ((w.events & EV_LOCKED) && (!person || took)) late++;
            if (w.phase == PH_CRASH) {
                if (!lost) printf("       run %d lost at %d s: %s, %d trains home\n", r, f / SEC, w.crash == CR_SHED ? "a wrong shed" : "two trains", w.home);
                lost++;
                break;
            }
        }
    }
    printf("  the solver: %d runs of 4 minutes (%ld taken over from a person too late), %ld trains, %ld throws, %ld refused tries (%d at the most for one train),\n"
           "       %d choices at the most in a frame, %d trains at once, a signal %d frames ahead at the least, throws %d frames apart at the least\n",
           runs, held, trains, throws, tries, dry, nodes, top, soon, close);
    printf("       a frame of the rules with the solver: %.2f us on average, %.0f at the worst, %ld of %ld over 100 (this machine)\n", all / (double)frames, worst, slow, frames);
    check(!lost && trains > runs * 10L, "whoever follows the plan brings every train home");
    check(!late, "... and never finds a switch locked");
    check(soon >= notice[1] - 1 && notice[1] >= 72 + 8, "no train without 1.2 s of notice and a phone's delay");
    check(!hasty, "... and no throw for a new train before a person has seen it");
    check(close >= 26 - 1, "... and no two throws closer than 26 frames");
    check(nodes <= PLAN_NODES + 1, "the solver stays within its steps");
    check(!one, "the first trains come one at a time (the next signal when one is almost home)");
}

/* A train is let in for the yard as it is, whoever played before: so from every signal on whoever takes over and follows the plan
 * loses nothing, however bad the player was (newcomer, good one, taps at random; from the first train, in the middle, at the full pace) */
static void test_left(int runs)
{
    static const int from[3] = {0, 40, 120}, level[3] = {BOT_FIRST, BOT_GOOD, BOT_RANDOM};
    long signals = 0, crossed = 0;
    int lost = 0;
    for (int r = 0; r < runs * 9; r++) {
        static bj_world w, x;
        static bj_bot h, b;
        bj_input in;
        bj_init(&w, (uint32_t)r * 7717 + 3), bj_bot_init(&h, (uint32_t)r * 31 + 7, r & 1);
        w.sent = w.home = from[r % 3];
        for (int f = 0; f < 3 * 60 * SEC && w.phase == PH_PLAY; f++) {
            bj_bot_step(&w, &h, level[r / 3 % 3], &in), bj_step(&w, &in);
            if (!(w.events & EV_SIGNAL)) continue;
            signals++;
            for (int s = 0; s < SWITCHES; s++) crossed += w.sw[s];
            x = w, bj_bot_init(&b, 1, 0);
            for (int k = 0; k < 15 * SEC && x.phase == PH_PLAY; k++) bj_bot_step(&x, &b, BOT_SOLVER, &in), bj_step(&x, &in);
            lost += x.phase != PH_PLAY;
        }
    }
    printf("  taken over at each of %ld signals from players of all kinds: %d lost\n", signals, lost);
    check(!lost && signals > runs * 40L && crossed > signals, "a train let in has a way home, whatever the player left behind");
}

/* ... and a person does not see the plan: one who goes on as he was until the reaction time after each signal is over, and only then thinks
 * again by himself, loses nothing either */
static void test_late(int runs)
{
    static const int react[2] = REACT;
    static const bj_care care[2] = {{22, 6, 2, 8, PLAN_MAX}, {14, 1, 1, 5, PLAN_MAX}};
    int lost = 0, stuck = 0;
    for (int r = 0; r < runs; r++) {
        static bj_world w;
        bj_plan p = {0};
        int32_t when = -1;
        bj_init(&w, (uint32_t)r * 104729 + 11);
        w.sent = w.home = r % 3 * 60;
        for (int f = 0; f < 4 * 60 * SEC && w.phase == PH_PLAY; f++) {
            bj_input in = NONE;
            if ((int32_t)w.frames == when && !bj_solve(&w, NULL, &care[0], &p) && !bj_solve(&w, NULL, &care[1], &p)) stuck++;
            for (int i = 0; i < p.n; i++) if (p.j[i].at == (int32_t)w.frames) in.tap |= 1 << p.j[i].sw;
            bj_step(&w, &in);
            if (w.events & EV_SIGNAL) when = (int32_t)w.frames + bj_pace(&w, react);
        }
        lost += w.phase != PH_PLAY;
    }
    check(!lost && !stuck, "who thinks again only a reaction time after each signal loses nothing either");
}

/* ---- the bots --------------------------------------------------------------------------------------------------------------------- */
static void bots(int runs)
{
    static const char *const name[BOT_LEVELS] = {"first-time", "good", "solver", "random", "nothing"};
    static int sc[5000], sec[5000];
    if (runs > 5000) runs = 5000;
    printf("  player              seconds: median (a tenth, nine tenths)   points: median (a tenth, nine tenths)   trains together   medals of 100: b s g p\n");
    for (int level = 0; level < BOT_LEVELS; level++)
        for (int pad = 0; pad < (level < 2 ? 2 : 1); pad++) {
            int got[4] = {0}, both = 0, honey = 0;
            for (int r = 0; r < runs; r++) {
                static bj_world w;
                static bj_bot b;
                bj_init(&w, (uint32_t)(r * 104729 + 7));
                bj_bot_init(&b, (uint32_t)(r * 7919 + 13), pad);
                int f = 0;
                for (; f < 10 * 60 * SEC && w.phase == PH_PLAY; f++) {
                    bj_input in;
                    bj_bot_step(&w, &b, level, &in);
                    bj_step(&w, &in);
                    honey += !!(w.events & EV_HONEY);
                }
                sc[r] = w.score, sec[r] = f / SEC, both += w.crash == CR_TRAINS;
                for (int m = 0; m < bj_medal(w.score); m++) got[m]++;
            }
            qsort(sc, (size_t)runs, sizeof sc[0], cmp), qsort(sec, (size_t)runs, sizeof sec[0], cmp);
            printf("  %-10s %-6s  %4d s (%d .. %d)  %4d points (%d .. %d)  crashes %d%%, honey %d.%d a run  medals %d %d %d %d\n", name[level], pad ? "D-pad" : "finger",
                   sec[runs / 2], sec[runs / 10], sec[runs * 9 / 10], sc[runs / 2], sc[runs / 10], sc[runs * 9 / 10], both * 100 / runs, honey / runs, honey * 10 / runs % 10,
                   got[0] * 100 / runs, got[1] * 100 / runs, got[2] * 100 / runs, got[3] * 100 / runs);
        }
}

int main(int argc, char **argv)
{
    int runs = 0, proof = 60;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--bots") && i + 1 < argc) runs = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--proof") && i + 1 < argc) proof = atoi(argv[++i]);
    }
    test_switches();
    test_seen();
    test_first();
    test_hand();
    test_cursor();
    if (proof) test_proof(proof), test_left(proof / 10 + 1), test_late(proof / 2 + 1);
    if (runs) bots(runs);
    printf(fails ? "%d FAILED\n" : "all rules hold\n", fails);
    return fails != 0;
}
