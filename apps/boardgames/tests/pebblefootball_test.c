/*
 * Pebble Football: the rules' test (the beach, the kick-off, a hop over a line of pebbles, runs, stopping, the goals and own goals, the
 * sides, full time, where a turn can bring the ball, undo, the notation, whole random games). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/pebblefootball.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static pb_game G;

static int pt(const char *s) { return pb_read(&s) - PB_LAID; }
static int pebbles(const pb_pos *p)
{
    int n = 0;
    for (int i = 0; i < PB_CELLS; i++) n += p->at[i] == PB_PEBBLE;
    return n;
}

static void test_beach(void)
{
    static const int S[3][2] = {{9, 13}, {11, 17}, {15, 19}};
    for (int k = 0; k < 3; k++) {
        pb_pos p;
        int w = S[k][0], h = S[k][1], count[4] = {0};
        pb_start(&p, w, h, 0);
        CHECK(p.w == w && p.h == h && p.side == 0 && !p.over && !p.hops);
        CHECK(PB_X(p.ball) == w / 2 && PB_Y(p.ball) == h / 2);
        for (int i = 0; i < PB_CELLS; i++) count[p.at[i]]++;
        CHECK(count[PB_FREE] == w * h && count[PB_PAST] == 2 * w && !count[PB_PEBBLE]);
        CHECK(!pb_can_hop(&p) && !pb_can_stop(&p) && !pb_can_lay(&p, p.ball));
        CHECK(!pb_can_lay(&p, PB_PT(0, -1)) && !pb_can_lay(&p, PB_PT(-1, 0)) && pb_can_lay(&p, PB_PT(w - 1, h - 1)));
        CHECK(pb_line(&p, PB_PT(0, 0)) == 0 && pb_line(&p, PB_PT(3, h - 1)) == 1 && pb_line(&p, PB_PT(3, h)) == 1 &&
              pb_line(&p, PB_PT(3, 1)) == -1);
        CHECK(PB_MAX_PLIES >= 3 * pb_time(&p));
    }
}

/* the kick-off: ten pebbles, the same from both ends, none beside the ball; a seed always the same, seeds differ */
static void test_kick_off(void)
{
    static const int S[3][2] = {{9, 13}, {11, 17}, {15, 19}};
    int differ = 0;
    for (int k = 0; k < 3; k++)
        for (uint32_t seed = 1; seed <= 2000; seed++) {
            pb_pos p, q;
            int ok = 1;
            pb_start(&p, S[k][0], S[k][1], seed);
            pb_start(&q, S[k][0], S[k][1], seed);
            ok &= !memcmp(&p, &q, sizeof p) && pebbles(&p) == PB_THROWN && !pb_can_hop(&p) && p.at[p.ball] == PB_FREE;
            for (int y = 0; y < p.h; y++)
                for (int x = 0; x < p.w; x++) ok &= p.at[PB_PT(x, y)] == p.at[PB_PT(p.w - 1 - x, p.h - 1 - y)];
            CHECK(ok);
            pb_start(&q, S[k][0], S[k][1], seed + 1);
            differ += memcmp(&p, &q, sizeof p) != 0;
        }
    CHECK(differ > 5990);
}

/* a pebble passes the turn; a hop goes over the whole line and takes it; it ends by itself where no hop is left */
static void test_hops(void)
{
    pb_new(&G, 9, 13, 0);                          /* the ball on e7 */
    CHECK(pb_now(&G)->ball == pt("e7"));
    CHECK(pb_script(&G, "e8") && pb_now(&G)->side == 1 && !pb_script(&G, "e8") && !pb_script(&G, "e7"));
    CHECK(pb_script(&G, "e9 e10") && pebbles(pb_now(&G)) == 3 && pb_now(&G)->side == 1);
    CHECK(!pb_script(&G, "2") && !pb_script(&G, "."));
    CHECK(pb_script(&G, "8") && pb_now(&G)->ball == pt("e11") && !pebbles(pb_now(&G)) && pb_now(&G)->side == 0);
    /* a run turns a corner; stopping before its end; a pebble may not be laid on the way */
    pb_new(&G, 9, 13, 0);
    CHECK(pb_script(&G, "e8 f10 h11 8") && pb_now(&G)->side == 1 && pb_now(&G)->hops == 1);
    CHECK(pb_now(&G)->ball == pt("e9") && pb_can_stop(pb_now(&G)) && !pb_can_lay(pb_now(&G), pt("a1")));
    CHECK(pb_script(&G, "9") && pb_now(&G)->ball == pt("g11") && pb_now(&G)->hops == 2);
    CHECK(pb_script(&G, ".") && pb_now(&G)->side == 0 && pebbles(pb_now(&G)) == 1 && !pb_now(&G)->hops);
    CHECK(pb_turn_from(&G, G.ply) == 3 && pb_turn_from(&G, 3) == 2);
    CHECK(pb_script(&G, "6") && pb_now(&G)->ball == pt("i11") && pb_now(&G)->side == 1);
    /* over the side: never */
    CHECK(pb_script(&G, "h12 h10") && !pb_script(&G, "3") && !pb_script(&G, "9"));
    CHECK(pb_script(&G, "7") && pb_now(&G)->ball == pt("g13") && pb_now(&G)->over == 1);
    CHECK(!pb_script(&G, "a1") && !pb_can_hop(pb_now(&G)));
    int n = 0;
    while (pb_undo(&G)) n++;
    CHECK(n == 10 && !pb_now(&G)->over && pb_now(&G)->ball == pt("e7") && !pb_undo(&G));
}

static void test_goals(void)
{
    pb_new(&G, 9, 13, 0);                          /* past the line, over a pebble lying on it */
    CHECK(pb_script(&G, "e8 e9 e10 e11 e12 e13 8") && pb_now(&G)->over == 1 && PB_Y(pb_now(&G)->ball) == 13);
    pb_new(&G, 9, 13, 0);                          /* the second player's goal */
    CHECK(pb_script(&G, "a1 e6 e5 e4 e3 e2 b1 2") && pb_now(&G)->ball == pt("e1") && pb_now(&G)->over == 2);
    pb_new(&G, 9, 13, 0);                          /* an own goal: no hop left on one's own line */
    CHECK(pb_script(&G, "e6 e5 e4 e3 e2 a5 2") && pb_now(&G)->over == 2 && G.pos[G.ply - 1].side == 0);
    pb_new(&G, 9, 13, 0);                          /* one's own line on the way: on it no stop, off it again */
    CHECK(pb_script(&G, "e6 e5 e4 e3 e2 f2 2") && !pb_now(&G)->over && pb_now(&G)->hops == 1);
    CHECK(!pb_can_stop(pb_now(&G)) && !pb_script(&G, "."));
    CHECK(pb_script(&G, "9") && pb_now(&G)->ball == pt("g3") && !pb_now(&G)->over && pb_now(&G)->side == 1);
    pb_new(&G, 9, 13, 0);                          /* the other's line: a goal at once, though the ball could hop on */
    CHECK(pb_script(&G, "e8 e9 e10 e11 e12 f12 8") && pb_now(&G)->over == 1 && pb_now(&G)->ball == pt("e13"));
}

/* full time: whose half the ball lies in */
static void test_time(void)
{
    for (int k = 0; k < 3; k++) {
        pb_new(&G, 9, 13, 0);
        CHECK(pb_script(&G, k == 0 ? "e8 8" : k == 1 ? "e6 2" : "a1 b1"));
        while (!pb_now(&G)->over) {             /* pebbles far from the ball: the columns a, b, h, i */
            int laid = 0;
            for (int y = 0; y < 13 && !laid; y++)
                for (int i = 0; i < 9 && !laid; i++)
                    if (abs(i - 4) > 1 && pb_act(&G, PB_LAID + PB_PT(i, y))) laid = 1;
            if (!laid) break;
            if (pb_now(&G)->turns > 70) break;
        }
        pb_pos *p = pb_now(&G);
        CHECK(!p->over);
        p->turns = (int16_t)(pb_time(p) - 1);
        for (int i = PB_CELLS - 1; i > 0; i--)
            if (pb_can_lay(p, i)) { pb_lay(p, i); break; }
        CHECK(p->over == k + 1);
    }
}

static unsigned seed = 7;
static int rnd(int n) { seed = seed * 1103515245u + 12345u; return (int)(seed >> 16) % n; }

/* every run a place is reached by, legal and ending there; the places of a slow search by hand are the same */
static uint8_t slow[PB_CELLS];
static int budget;
static void walk(const pb_pos *p)
{
    for (int d = 0; d < 8 && budget > 0; d++) {
        int to = pb_lands(p, p->ball, d);
        if (!to) continue;
        budget--;
        pb_pos q = *p;
        slow[to] = 1;
        for (int c = p->ball + PB_STEP[d]; c != to; c += PB_STEP[d]) q.at[c] = PB_FREE;
        q.ball = (int16_t)to;
        if (q.at[to] != PB_PAST && pb_line(&q, to) != !q.side) walk(&q);
    }
}

static void test_random(void)
{
    static pb_place place[PB_CELLS];
    int goals = 0, runs = 0, compared = 0, longest = 0;
    for (int g = 0; g < 400; g++) {
        int k = g % 3;
        uint32_t start = g & 1 ? (uint32_t)g : 0;
        pb_new(&G, k == 0 ? 9 : k == 1 ? 11 : 15, k == 0 ? 13 : k == 1 ? 17 : 19, start);
        while (!pb_now(&G)->over && G.ply < PB_MAX_PLIES) {
            const pb_pos *p = pb_now(&G);
            if (!p->hops) {
                int n = pb_reach(p, place, PB_CELLS), ok = 1, seen = 0;
                for (int i = 0; i < n; i++) {
                    pb_pos q = *p;
                    for (int j = 0; j < place[i].hops; j++) ok &= pb_hop(&q, place[i].dir[j]);
                    ok &= q.ball == place[i].pt;
                    if (i) ok &= place[i].hops >= place[i - 1].hops;
                    if (place[i].hops > longest) longest = place[i].hops;
                }
                CHECK(ok);
                memset(slow, 0, sizeof slow);
                budget = 500;
                walk(p);
                if (budget > 0) {
                    compared++;
                    for (int i = 0; i < PB_CELLS; i++) seen += slow[i] && i != p->ball;
                    CHECK(seen == n);
                }
            }
            int act[8], n = 0;
            for (int d = 0; d < 8; d++)
                if (pb_lands(p, p->ball, d)) act[n++] = d;
            if (n && (p->hops || rnd(3) == 0)) {
                if (pb_can_stop(p) && rnd(3) == 0) CHECK(pb_act(&G, PB_STOP));
                else CHECK(pb_act(&G, act[rnd(n)]));
                runs++;
                continue;
            }
            for (int tries = 0; tries < 1000; tries++) {   /* near the ball: hops come up */
                int x = PB_X(p->ball) + rnd(7) - 3, y = PB_Y(p->ball) + rnd(7) - 3;
                if (x < 0 || y < 0 || x >= p->w || y >= p->h) continue;
                if (pb_act(&G, PB_LAID + PB_PT(x, y))) break;
            }
        }
        CHECK(pb_now(&G)->over && G.ply <= PB_MAX_PLIES);
        goals += pb_line(pb_now(&G), pb_now(&G)->ball) >= 0;
        /* the notation, read back: the same game */
        static pb_game H;
        static char text[8 * PB_MAX_PLIES];
        text[0] = 0;
        size_t used = 0;
        for (int i = 0; i < G.ply; i++) {
            char m[8];
            pb_name(G.act[i], m);
            used += (size_t)snprintf(text + used, sizeof text - used, i ? " %s" : "%s", m);
        }
        pb_new(&H, pb_now(&G)->w, pb_now(&G)->h, start);
        CHECK(pb_script(&H, text) && H.ply == G.ply && !memcmp(pb_now(&H), pb_now(&G), sizeof(pb_pos)));
    }
    printf("     400 random games: %d end with a goal, %d hops, %d positions compared, the longest run %d hops\n", goals,
           runs, compared, longest);
    CHECK(goals > 100 && compared > 1000);
}

static void test_notation(void)
{
    pb_new(&G, 15, 19, 0);
    CHECK(pb_script(&G, "  o19 a1 h11 8 ") && pebbles(pb_now(&G)) == 2 && G.ply == 4);
    static const char *const BAD[] = {"p1", "a0", "a20", "a", "h", "x", "5", "0", "A1", "a100", "a1", "-", "8"};
    for (unsigned i = 0; i < sizeof BAD / sizeof BAD[0]; i++) CHECK(!pb_script(&G, BAD[i]) && G.ply == 4);
    CHECK(!pb_act(&G, -1) && !pb_act(&G, PB_LAID) && !pb_act(&G, PB_LAID + PB_CELLS) && !pb_act(&G, 32000));
    CHECK(!pb_act(&G, 9) && !pb_act(&G, 15));
    pb_new(&G, 9, 13, 0);
    CHECK(!pb_script(&G, "j1") && !pb_script(&G, "a14") && !G.ply);
}

int main(void)
{
    test_beach();
    test_kick_off();
    test_hops();
    test_goals();
    test_time();
    test_notation();
    test_random();
    printf("pebblefootball: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
