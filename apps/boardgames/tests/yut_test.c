/*
 * Yut: the rules' test (the sticks and their odds, the board's paths and short cuts, stacks, captures and the throws
 * they earn, going home, the step back, three players, teams, undo, the notation, whole games). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/yut.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static ygame G, H;
static const ypos *P = &G.pos;

/* a position: each side's men, the player to throw */
static void setup(int players, int back, int turn, const int at[3][4])
{
    yu_new(&G, players, back);
    for (int s = 0; s < 3; s++)
        for (int i = 0; i < YU_MEN; i++) G.pos.at[s][i] = (uint8_t)at[s][i];
    G.pos.turn = (uint8_t)turn;
}

static int men(int s, int a, int b, int c, int d)
{
    return P->at[s][0] == a && P->at[s][1] == b && P->at[s][2] == c && P->at[s][3] == d;
}

static void test_sticks(void)
{
    static const int want[16] = {5, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4};
    for (int b = 0; b < 2; b++) {
        int odds[YU_THROWS] = {0}, all = 0;
        for (int m = 0; m < 16; m++) {
            int w = 1, v = yu_value(m, b);
            for (int i = 0; i < 4; i++) w *= m >> i & 1 ? 3 : 2;
            CHECK(v == (b && m == 1 ? YU_BACK : want[m]));
            odds[v] += w;
        }
        for (int v = 0; v < YU_THROWS; v++) {
            CHECK(odds[v] == yu_odds(v, b));
            all += odds[v];
        }
        CHECK(all == YU_ODDS);
    }
}

static int walk(int from, int slant, int v, const char *way)
{
    uint8_t w[8];
    char got[64] = "";
    int n = 0, to = yu_walk(from, slant, v, NULL, w, &n);
    for (int i = 0; i < n; i++) sprintf(got + strlen(got), i ? " %d" : "%d", w[i]);
    if (strcmp(got, way)) printf("from %d with %d: %s, not %s\n", from, v, got, way);
    return to >= 0 && !strcmp(got, way);
}

static void test_paths(void)
{
    CHECK(walk(0, 0, 1, "1") && walk(0, 0, 5, "1 2 3 4 5"));
    CHECK(walk(4, 0, 3, "5 6 7"));              /* passing a corner: straight on */
    CHECK(walk(5, 0, 5, "21 22 23 24 25") && walk(5, 0, 3, "21 22 23"));
    CHECK(walk(22, 0, 4, "23 24 25 15") && walk(21, 0, 5, "22 23 24 25 15"));
    CHECK(walk(10, 0, 5, "26 27 23 28 29") && walk(9, 0, 2, "10 11"));
    CHECK(walk(27, 0, 2, "23 28"));
    CHECK(walk(23, 0, 4, "28 29 20 30") && walk(23, 1, 3, "28 29 20"));   /* from the centre, the short way */
    CHECK(walk(24, 0, 3, "25 15 16") && walk(15, 1, 5, "16 17 18 19 20"));
    CHECK(walk(20, 0, 1, "30") && walk(19, 0, 2, "20 30") && walk(19, 0, 5, "20 30"));
    CHECK(yu_walk(YU_HOME, 0, 1, NULL, NULL, NULL) < 0);
    /* a step back: the way it came */
    int s;
    CHECK(yu_walk(0, 0, YU_BACK, NULL, NULL, NULL) < 0 && walk(1, 0, 0, "20") && walk(20, 0, 0, "19"));
    CHECK(walk(20, 1, 0, "29") && walk(23, 1, 0, "22") && walk(23, 0, 0, "27") && walk(15, 1, 0, "25"));
    CHECK(walk(15, 0, 0, "14") && walk(21, 0, 0, "5") && walk(26, 0, 0, "10") && walk(28, 0, 0, "23"));
    CHECK(yu_walk(24, 0, YU_BACK, &s, NULL, NULL) == 23 && s == 1);
    CHECK(yu_walk(5, 0, 3, &s, NULL, NULL) == 23 && s == 1);
    CHECK(yu_walk(10, 0, 3, &s, NULL, NULL) == 23 && s == 0);
    CHECK(yu_walk(25, 0, 1, &s, NULL, NULL) == 15 && s == 1);
    CHECK(yu_walk(23, 0, 3, &s, NULL, NULL) == 20 && s == 1);
    /* every point is reached, no way ever stalls */
    int seen[31] = {0};
    for (int a = 0; a < YU_HOME; a++)
        for (int k = 0; k < 2; k++)
            for (int v = 0; v < YU_THROWS; v++) {
                int to = yu_walk(a, k, v, NULL, NULL, NULL);
                CHECK(to != a && to <= YU_HOME && to != 0);
                if (to >= 0) seen[to] = 1;
            }
    for (int a = 1; a <= YU_HOME; a++) CHECK(seen[a]);
}

static void test_turns(void)
{
    yu_new(&G, 2, 0);
    CHECK(!yu_move(&G, 0, 1) && !yu_throw(&G, YU_BACK) && !yu_throw(&G, 6));
    CHECK(yu_throw(&G, 2) == YT_MOVE && !yu_throw(&G, 1) && !yu_move(&G, 0, 3));
    CHECK(yu_move(&G, 1, 2) == 1 && men(0, 0, 2, 0, 0) && P->turn == 1 && P->phase == YU_THROW);
    /* a 4 and a 5 throw again first; then the throws in any order */
    CHECK(yu_throw(&G, 5) == YT_AGAIN && P->turn == 1 && yu_throw(&G, 4) == YT_AGAIN && yu_throw(&G, 1) == YT_MOVE);
    CHECK(yu_waiting(P) == 3 && yu_movable(P, 5) == 15 && !yu_movable(P, 2));
    CHECK(yu_move(&G, 0, 5) == 1 && P->at[1][0] == 5 && P->turn == 1 && P->phase == YU_MOVE);
    CHECK(yu_move(&G, 0, 4) == 1 && P->at[1][0] == 24);   /* the short cut, through the centre */
    CHECK(yu_move(&G, 3, 1) == 1 && men(1, 24, 0, 0, 1) && P->turn == 0);
}

static void test_stacks(void)
{
    static const int at[3][4] = {{3, 0, 7, 0}, {9, 9, 0, 0}, {0}};
    setup(2, 0, 0, at);
    CHECK(yu_throw(&G, 4) == YT_AGAIN && yu_throw(&G, 2) == YT_MOVE);
    CHECK(yu_move(&G, 0, 4) == 1 && men(0, 7, 0, 7, 0));   /* they meet: one from now on */
    CHECK(yu_first(P, 0, 2) == 0 && yu_takes(P, 2, 2) == 2);
    CHECK(yu_move(&G, 2, 2) == 3 && men(0, 9, 0, 9, 0) && men(1, 0, 0, 0, 0));
    CHECK(P->turn == 0 && P->phase == YU_THROW);   /* one throw earned, however many were caught */
    CHECK(yu_throw(&G, 1) == YT_MOVE && yu_move(&G, 0, 1) == 1 && men(0, 10, 0, 10, 0) && P->turn == 1);
}

static void test_capture_keeps_throws(void)
{
    static const int at[3][4] = {{0, 0, 0, 0}, {5, 0, 0, 0}, {0}};
    setup(2, 0, 0, at);
    CHECK(yu_throw(&G, 5) == YT_AGAIN && yu_throw(&G, 3) == YT_MOVE);
    CHECK(yu_move(&G, 0, 5) == 2 && P->phase == YU_THROW && P->turn == 0 && P->wait[3] == 1);
    CHECK(yu_throw(&G, 1) == YT_MOVE && P->wait[1] == 1 && P->wait[3] == 1);
    CHECK(yu_move(&G, 0, 3) == 1 && P->at[0][0] == 23 && yu_move(&G, 0, 1) == 1 && P->at[0][0] == 28 && P->turn == 1);
}

static void test_home(void)
{
    static const int at[3][4] = {{19, 19, 18, 30}, {0}, {0}};
    setup(2, 0, 0, at);
    CHECK(yu_throw(&G, 1) == YT_MOVE && yu_move(&G, 1, 1) == 1 && men(0, 20, 20, 18, 30));   /* exactly on it: not yet */
    CHECK(yu_throw(&G, 1) && yu_move(&G, 0, 1) && P->turn == 0);
    CHECK(yu_throw(&G, 1) && yu_move(&G, 0, 1) == 1 && men(0, 30, 30, 18, 30) && yu_home(P, 0) == 3);
    CHECK(yu_dest(P, 0, 1) < 0);
    CHECK(yu_throw(&G, 2) && yu_move(&G, 1, 2) && yu_throw(&G, 5) == YT_AGAIN && yu_throw(&G, 3));
    CHECK(yu_move(&G, 2, 5) == 1 && P->phase == YU_OVER && P->winner == 0 && !yu_waiting(P));   /* the 3 not needed */
    CHECK(!yu_throw(&G, 1) && !yu_move(&G, 0, 3));
    CHECK(yu_undo(&G) && P->winner < 0 && P->wait[3] == 1 && P->at[0][2] == 18);
}

static void test_back(void)
{
    yu_new(&G, 2, 1);
    CHECK(yu_throw(&G, YU_BACK) == YT_LOST && P->turn == 1 && !yu_waiting(P));   /* nobody to step back */
    CHECK(yu_throw(&G, 1) && yu_move(&G, 0, 1) && yu_throw(&G, 3) && yu_move(&G, 0, 3) && P->turn == 1);
    CHECK(yu_throw(&G, YU_BACK) == YT_MOVE && yu_movable(P, YU_BACK) == 1);
    CHECK(yu_move(&G, 0, YU_BACK) == 1 && P->at[1][0] == 20);   /* one throw from home */
    CHECK(yu_throw(&G, 2) && yu_move(&G, 1, 2) && yu_throw(&G, 1) && yu_move(&G, 0, 1) && P->at[1][0] == 30);
    /* with a 4 before it, the man that comes in may take it; a step back captures too */
    static const int at[3][4] = {{0}, {3, 0, 0, 0}, {0}};
    setup(2, 1, 0, at);
    CHECK(yu_throw(&G, 4) == YT_AGAIN && yu_throw(&G, YU_BACK) == YT_MOVE && !yu_movable(P, YU_BACK));
    CHECK(yu_move(&G, 2, 4) == 1 && P->turn == 0 && yu_movable(P, YU_BACK) == 4);
    CHECK(yu_move(&G, 2, YU_BACK) == 2 && P->at[0][2] == 3 && P->at[1][0] == 0 && P->phase == YU_THROW && !P->turn);
}

static void test_players(void)
{
    yu_new(&G, 3, 0);
    CHECK(yu_script(&G, "1 a1 1 a1 1") && P->turn == 1 && P->at[1][0] == 1 && !P->at[0][0]);
    yu_new(&G, 3, 0);
    CHECK(yu_script(&G, "2 a2 1 a1 3 a3") && P->turn == 0 && yu_sides(P) == 3 && P->at[2][0] == 3);
    static const int at[3][4] = {{0}, {4, 0, 0, 0}, {4, 4, 0, 0}};
    setup(3, 0, 0, at);
    CHECK(yu_throw(&G, 4) == YT_AGAIN && yu_throw(&G, 1) && yu_takes(P, 0, 4) == 3);   /* (never both there) */
    /* teams: the partners move the same men, the turn goes round the table */
    yu_new(&G, 4, 0);
    CHECK(yu_script(&G, "2 a2 1 a1 3 a3 2 a2") && P->turn == 0 && men(0, 23, 0, 0, 0) == 0 && P->at[0][0] == 5);
    CHECK(P->at[1][0] == 3 && yu_side(P, 2) == 0 && yu_side(P, 3) == 1);
}

static int throw_random(int back)
{
    int m = 0;
    for (int i = 0; i < 4; i++) m |= (rand() / 7 % 5 < 3) << i;
    return yu_value(m, back);
}

/* whole games at random: they end, the men are where they can be, undo and the notation give the same game back */
static void test_games(void)
{
    long total = 0;
    int longest = 0;
    srand(5);
    for (int g = 0; g < 3000; g++) {
        int players = 2 + g % 3, back = g / 3 % 2, ok = 1;
        yu_new(&G, players, back);
        static char text[YU_MAX_EVENTS * 3 + 1];
        while (P->phase != YU_OVER && G.n < YU_MAX_EVENTS - 1 && ok) {
            if (P->phase == YU_THROW) {
                ok &= yu_throw(&G, throw_random(back)) > 0;
            } else {
                int m = rand() % YU_MEN, v = rand() % YU_THROWS;
                ypos before = *P;
                int will = yu_takes(P, m, v), r = yu_move(&G, m, v);
                if (!r) continue;
                ok &= r == 1 + will;
                if (rand() % 9 == 0) {
                    ok &= yu_undo(&G) && !memcmp(&before, P, sizeof before) && yu_move(&G, m, v) == r;
                }
            }
            for (int s = 0; s < yu_sides(P); s++)   /* two sides never share a point */
                for (int i = 0; i < YU_MEN; i++)
                    for (int e = 0; e < s; e++)
                        for (int j = 0; j < YU_MEN; j++)
                            ok &= P->at[s][i] != P->at[e][j] || !P->at[s][i] || P->at[s][i] == YU_HOME;
            ok &= yu_waiting(P) <= YU_WAIT_MAX && (P->phase != YU_MOVE || yu_waiting(P));
        }
        ok &= P->phase == YU_OVER && yu_home(P, yu_side(P, P->winner)) == YU_MEN;
        size_t n = 0;
        for (int i = 0; i < G.n; i++) {
            char e[8];
            yu_event_text(&G, i, e, sizeof e);
            n += (size_t)sprintf(text + n, "%s ", e);
        }
        yu_new(&H, players, back);
        ok &= yu_script(&H, text) && !memcmp(&G.pos, &H.pos, sizeof G.pos) && H.n == G.n;
        CHECK(ok);
        total += G.n;
        if (G.n > longest) longest = G.n;
    }
    printf("yut: 3000 random games: %ld events on average, %d the longest\n", total / 3000, longest);
}

static void test_long(void)                     /* the history full: its oldest events are forgotten */
{
    yu_new(&G, 2, 1);
    for (int i = 0; i < 2 * YU_MAX_EVENTS; i++) yu_throw(&G, YU_BACK);
    char e[8];
    yu_event_text(&G, 0, e, sizeof e);
    CHECK(G.n + G.forgot == 2 * YU_MAX_EVENTS && !e[0] && G.n <= YU_MAX_EVENTS);
    yu_event_text(&G, G.forgot, e, sizeof e);
    CHECK(!strcmp(e, "-"));
    CHECK(yu_script(&G, "4 2 b4") && yu_undo(&G) && P->phase == YU_MOVE);
    CHECK(!yu_script(&G, "x") && !yu_script(&G, "e4") && !yu_script(&G, "a") && !yu_script(&G, "a9"));
}

int main(void)
{
    test_sticks();
    test_paths();
    test_turns();
    test_stacks();
    test_capture_keeps_throws();
    test_home();
    test_back();
    test_players();
    test_games();
    test_long();
    printf("yut: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
