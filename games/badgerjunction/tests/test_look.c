/*
 * Badger Junction: what the picture foretells (src/look.c), against the rules: when nobody touches a switch any more, two trains touch
 * where and when bj_meet said, and none do where it said nothing; who follows the hand (bj_help) brings the first trains home, also
 * after he has thrown switches as he liked.
 *   badgerjunction_look [RUNS]
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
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

static void test_meet(int runs)
{
    static bj_world w;
    static bj_bot b;
    int said = 0, unsaid = 0, false_alarm = 0, off = 0;
    for (int r = 0; r < runs; r++) {
        bj_init(&w, (uint32_t)r + 1);
        bj_bot_init(&b, (uint32_t)r + 1, 0);
        w.sent = r % 60;
        int stop = 600 + r % 7 * 211, from = stop + rs_rng_range(&b.rng, 200), u = 0, v = 0, n = 0;
        for (int t = 0; t < from && w.phase == PH_PLAY; t++) {
            bj_input in = {0};
            bj_bot_step(&w, &b, BOT_SOLVER, &in);
            if (t > stop && rs_rng_range(&b.rng, 9) == 0) in.tap = 1 << rs_rng_range(&b.rng, SWITCHES);    /* he makes a mess of it */
            bj_step(&w, &in);
        }
        if (w.phase != PH_PLAY) continue;
        w.wait = 1 << 28;                               /* nobody else comes, */
        memset(w.late, 0, sizeof w.late);               /* ... no tap is left over */
        n = bj_meet(&w, 900, &u, &v);
        int t = 0;
        for (; t < 900 && w.phase == PH_PLAY; t++) { bj_input in = {0}; bj_step(&w, &in); }
        if (w.phase == PH_CRASH && w.crash == CR_TRAINS) {
            if (!n) unsaid++;
            else said++, off += abs(n - t) > 3 || abs(u - w.crash_u) > 8 || abs(v - w.crash_v) > 8;
        } else if (n && (w.phase == PH_PLAY || n + 3 < t)) false_alarm++;       /* (a wrong shed may end it first) */
    }
    printf("       %d crashes foretold, %d not, %d false alarms, %d at another place or time\n", said, unsaid, false_alarm, off);
    check(said > runs / 50 && !unsaid && !false_alarm && !off, "two trains touch where and when the red cross says, and nowhere else");
}

static void test_help(int runs)
{
    static bj_world w;
    int home = 0;
    for (int r = 0; r < runs; r++) {
        rs_rng g;
        rs_rng_seed(&g, (uint32_t)r * 7919 + 3);
        bj_init(&w, (uint32_t)r + 1);
        int mess = r % 2 ? rs_rng_range(&g, 8) : 0;
        for (int t = 0; t < 5000 && w.phase == PH_PLAY && w.home < 3; t++) {
            bj_input in = {0};
            int k, s = bj_help(&w, &k);
            if (t < 200 && mess && t % 11 == 0) in.tap = 1 << rs_rng_range(&g, SWITCHES), mess--;
            else if (t > 200 && s >= 0 && w.tr[k].age >= 130 && t % 20 == 0) in.tap = 1 << s;     /* half a second after the hand */
            bj_step(&w, &in);
        }
        home += w.home >= 3;
    }
    printf("       %d of %d runs\n", home, runs);
    check(home == runs, "who follows the hand brings the first three trains home");
}

int main(int argc, char **argv)
{
    int runs = argc > 1 ? atoi(argv[1]) : 3000;
    printf("badgerjunction: what the picture foretells\n");
    test_meet(runs);
    test_help(runs);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
