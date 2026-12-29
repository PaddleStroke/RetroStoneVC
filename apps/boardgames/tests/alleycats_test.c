/*
 * Midnight Mackerel: the rules' test (the markets, the runs, the jumps, the shoves, the box, the bumps, the fish, the
 * end, the dawn, what a seat knows, the notation; whole random games). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/alleycats.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

#define AT(row, col) ((row) * AC_W + (col))
enum { U = AC_RUN, R, D, L, JU = AC_JUMP, JR, JD, JL, X = AC_SHOVE, H = AC_HIDE };

static ac_map M;
static ac_pos P;
static ac_step S;

/* the market, its fish away, the cats there */
static void put(int variant, int a, int b)
{
    ac_map_make(&M, variant);
    memset(&P, 0, sizeof P);
    memset(P.fish, AC_NO_FISH, sizeof P.fish);
    P.cat[0] = (uint8_t)a;
    P.cat[1] = (uint8_t)b;
}
static void go(int a, int b) { ac_play_step(&M, &P, a, b, &S); }
static int cats(int a, int b) { return P.cat[0] == a && P.cat[1] == b; }

static void test_maps(void)
{
    for (int v = 0; v < AC_VARIANTS; v++) {     /* the same for both: turned half round */
        ac_map_make(&M, v);
        int f[AC_CELLS] = {0}, odd = 0;
        CHECK(M.home[0] == AC_CELLS - 1 - M.home[1] && M.nfish == 2 * M.win + 1 && M.rounds <= AC_ROUNDS);
        for (int i = 0; i < M.nfish; i++) f[M.start[i]]++;
        for (int c = 0; c < AC_CELLS; c++) odd += M.crate[c] != M.crate[AC_CELLS - 1 - c] || f[c] != f[AC_CELLS - 1 - c] || f[c] > 1;
        CHECK(!odd);
        ac_game g;
        ac_new(&g, v);
        CHECK(g.pos.cat[0] == M.home[0] && g.pos.cat[1] == M.home[1] && ac_turn(&g, 0) == 0 && !g.over);
    }
}

static void test_moves(void)
{
    put(AC_MARKET, AT(5, 2), AT(1, 1));
    go(U, JR);
    CHECK(cats(AT(4, 2), AT(1, 3)));
    go(JU, JL);
    CHECK(cats(AT(2, 2), AT(1, 1)));
    put(AC_MARKET, AT(5, 0), AT(1, 4));         /* off the board, onto a crate; a jump over it */
    go(L, R);
    CHECK(cats(AT(5, 0), AT(1, 4)) && (S.what[0] & AC_BLOCKED) && (S.what[1] & AC_BLOCKED));
    go(JU, JD);
    CHECK(P.cat[0] == AT(5, 0) && P.cat[1] == AT(1, 4));
    go(U, D);
    go(JU, JD);
    CHECK(cats(AT(2, 0), AT(4, 4)));
    put(AC_MARKET, AT(3, 1), AT(3, 3));         /* the same square: both stay */
    go(R, L);
    CHECK(cats(AT(3, 1), AT(3, 3)) && (S.what[0] & S.what[1] & AC_BUMPED));
    put(AC_MARKET, AT(3, 1), AT(3, 2));         /* at a cat who stays: places changed; head on: past each other */
    go(R, H);
    CHECK(cats(AT(3, 2), AT(3, 1)));
    go(L, R);
    CHECK(cats(AT(3, 1), AT(3, 2)));
    go(R, R);                                   /* behind one who goes on */
    CHECK(cats(AT(3, 2), AT(3, 3)));
    put(AC_MARKET, AT(5, 1), AT(5, 3));         /* a jump at a cat who stays: a bump */
    go(JR, H);
    CHECK(cats(AT(5, 1), AT(5, 3)) && (S.what[0] & AC_BUMPED));
    put(AC_MARKET, AT(1, 2), AT(0, 1));         /* nobody but its cat enters a doorstep */
    go(U, H);
    CHECK(P.cat[0] == AT(1, 2) && (S.what[0] & AC_BLOCKED));
}

static void test_shove(void)
{
    put(AC_MARKET, AT(4, 2), AT(3, 2));
    P.fish[0] = AC_IN_MOUTH1;
    go(X, D);                                   /* thrown back, his step lost, his fish left where he stood */
    CHECK(cats(AT(4, 2), AT(2, 2)) && P.fish[0] == AT(3, 2) && ac_mouth(&P, 1) < 0);
    CHECK((S.what[0] & AC_HIT) && (S.what[1] & AC_SHOVED) && (S.what[1] & AC_DROPPED));
    put(AC_MARKET, AT(3, 2), AT(3, 3));         /* a crate behind him: he keeps both */
    P.fish[0] = AC_IN_MOUTH1;
    go(X, L);
    CHECK(cats(AT(3, 2), AT(3, 3)) && ac_mouth(&P, 1) == 0 && (S.what[1] & AC_BRACED));
    put(AC_MARKET, AT(3, 2), AT(3, 1));         /* both shove: both fly */
    P.cat[0] = AT(4, 2), P.cat[1] = AT(4, 3);
    go(X, X);
    CHECK(cats(AT(4, 1), AT(4, 4)));
    put(AC_MARKET, AT(4, 2), AT(2, 2));         /* nobody next to him */
    go(X, H);
    CHECK((S.what[0] & AC_MISSED) && cats(AT(4, 2), AT(2, 2)) && !P.dizzy[0]);
    put(AC_MARKET, AT(4, 2), AT(3, 2));         /* the box */
    P.fish[0] = AC_IN_MOUTH1;
    go(X, H);
    CHECK(P.dizzy[0] && !P.dizzy[1] && ac_mouth(&P, 1) == 0 && cats(AT(4, 2), AT(3, 2)) && (S.what[0] & AC_BOXED));
    go(L, U);
    CHECK(!P.dizzy[0] && cats(AT(4, 2), AT(2, 2)) && (S.what[0] & AC_LOST));
}

static void test_fish(void)
{
    put(AC_MARKET, AT(5, 1), AT(0, 2));
    P.fish[0] = AT(4, 1);
    P.fish[1] = AT(3, 1);
    go(U, H);
    CHECK(P.fish[0] == AC_IN_MOUTH0 && (S.what[0] & AC_TOOK));
    go(U, H);                                   /* one at a time */
    CHECK(P.fish[1] == AT(3, 1) && ac_mouth(&P, 0) == 0);
    go(JD, H);                                  /* a jump with a fish is only a run */
    CHECK(P.cat[0] == AT(4, 1) && (S.what[0] & AC_HEAVY));
    go(D, H);
    go(R, H);
    go(D, H);
    CHECK(P.cat[0] == AT(6, 2) && P.score[0] == 1 && P.fish[0] == AC_AT_HOME0 && (S.what[0] & AC_HOME));
    P.score[0] = 3, P.score[1] = 3;
    CHECK(!ac_won(&M, &P));
    P.score[1] = 4;
    CHECK(ac_won(&M, &P) == 2);
    P.score[0] = 2, P.score[1] = 2;
    CHECK(ac_dawn(&P) == 3);
    P.fish[1] = AC_IN_MOUTH0;
    CHECK(ac_dawn(&P) == 1);
}

static void test_game(void)
{
    ac_game g, v;
    int q;
    uint8_t p[AC_STEPS];
    char w[8];
    CHECK(ac_read("bUxh", 4, &q, p) && q == 1 && p[0] == JU && p[1] == X && p[2] == H);
    ac_write(1, p, w);
    CHECK(!strcmp(w, "bUxh"));
    CHECK(!ac_read("cUxh", 4, &q, p) && !ac_read("aUx", 3, &q, p) && !ac_read("aUzh", 4, &q, p) && !ac_read("aUxhh", 5, &q, p));
    ac_new(&g, AC_MARKET);
    CHECK(!ac_script(&g, "addd") && !ac_script(&g, "a-uu") && !g.n);       /* off the board; dizzy he is not */
    CHECK(ac_script(&g, "aUuu") && g.ready[0] && !g.round && ac_turn(&g, 0) == 1);
    CHECK(!ac_script(&g, "aUuu"));              /* given is given */
    ac_view(&g, 1, &v);
    CHECK(v.ready[0] && !v.plan[0][0] && !v.plan[0][1] && !v.plan[0][2] && !v.act[0].act[0]);
    ac_view(&g, 0, &v);
    CHECK(!memcmp(v.plan, g.plan, sizeof g.plan));
    CHECK(ac_script(&g, "bDxh") && g.round == 1 && !g.ready[0] && !g.ready[1]);
    CHECK(ac_turn(&g, 0) == 1);                 /* the one with the device plans first now */
    CHECK(ac_turn(&g, 2) == 0 && ac_turn(&g, 1) == 1);
    CHECK(g.was.cat[0] == g.map.home[0] && g.steps == AC_STEPS && g.did[1][1] == X);
}

static unsigned seed = 7;
static int rnd(int n) { seed = seed * 1664525u + 1013904223u; return (int)((seed >> 12) % (unsigned)n); }

static void test_random(void)                   /* whole games: nothing lost, the same again from the notation */
{
    int won[4] = {0};
    for (int k = 0; k < 3000; k++) {
        static ac_game g, h;
        char all[2 * AC_ROUNDS * 5 + 1] = "";
        ac_new(&g, k % AC_VARIANTS);
        while (!g.over) {
            int q = ac_turn(&g, 0), n = 0;
            uint8_t p[AC_STEPS];
            ac_pos t = g.pos;
            while (n < AC_STEPS) {
                int a = rnd(AC_ACTS);
                if (ac_ghost(&g.map, &t, q, a)) p[n++] = (uint8_t)a;
            }
            if (!ac_plan_ok(&g, q, p) || !ac_commit(&g, q, p)) { CHECK(!"a plan refused"); return; }
            char w[8];
            ac_write(q, p, w);
            strcat(strcat(all, w), " ");
            int in[2] = {0, 0}, home[2] = {0, 0}, bad = g.pos.cat[0] == g.pos.cat[1];
            for (int i = 0; i < g.map.nfish; i++) {
                int f = g.pos.fish[i];
                for (int j = 0; j < 2; j++) in[j] += f == AC_IN_MOUTH0 + j, home[j] += f == AC_AT_HOME0 + j;
                bad |= f < AC_CELLS ? g.map.crate[f] : f < AC_AT_HOME0 || f > AC_IN_MOUTH1;
            }
            for (int j = 0; j < 2; j++) bad |= in[j] > 1 || home[j] != g.pos.score[j] || g.map.crate[g.pos.cat[j]] || g.pos.cat[j] == g.map.home[!j];
            if (bad) { CHECK(!"the market is wrong"); return; }
        }
        CHECK(g.round <= g.map.rounds && ac_turn(&g, 0) < 0);
        won[g.over]++;
        ac_new(&h, k % AC_VARIANTS);
        CHECK(ac_script(&h, all) && !memcmp(&h.pos, &g.pos, sizeof g.pos) && h.over == g.over && h.n == g.n);
    }
    printf("random games: %d and %d won, %d drawn\n", won[1], won[2], won[3]);
}

int main(void)
{
    test_maps();
    test_moves();
    test_shove();
    test_fish();
    test_game();
    test_random();
    printf("alleycats: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
