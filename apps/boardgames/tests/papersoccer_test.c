/*
 * Pencil Football: the rules' test (the pitch's edge and goals, the bounces, a line drawn once, the goals and own
 * goals, a dead end, undo, the notation, whole random games). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/papersoccer.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static psc_game G;

static int ways_out(const psc_pos *p, int x, int y)
{
    int n = 0;
    for (int d = 0; d < 8; d++) n += !(p->used[PS_PT(x, y)] >> d & 1);
    return n;
}

/* the pitch: the ways out of each kind of point, the same line seen from both its ends */
static void test_pitch(void)
{
    for (int k = 0; k < 3; k++) {
        psc_pos p;
        int w = 6 + 2 * k, h = 8 + 2 * k, m = w / 2;
        psc_start(&p, w, h);
        CHECK(p.ball == PS_PT(m, h / 2) && p.side == 0 && !p.over);
        CHECK(ways_out(&p, 1, 1) == 8 && ways_out(&p, 0, 2) == 3 && ways_out(&p, 0, 0) == 1 && ways_out(&p, w, h) == 1);
        CHECK(ways_out(&p, m, h) == 8 && ways_out(&p, m, 0) == 8);   /* a goal's mouth: open */
        CHECK(ways_out(&p, m - 1, h) == 5 && ways_out(&p, m + 1, 0) == 5);   /* a post */
        CHECK(ways_out(&p, m, h + 1) == 0 && ways_out(&p, m, -1) == 0);
        int ok = 1;
        for (int y = 0; y <= h; y++)
            for (int x = 0; x <= w; x++)
                for (int d = 0; d < 8; d++) {
                    int a = PS_PT(x, y), b;
                    if (p.used[a] >> d & 1) continue;
                    b = psc_to(a, d);
                    if (psc_goal(&p, b) >= 0) continue;
                    ok &= PS_X(b) <= w && !(p.used[b] >> ((d + 4) & 7) & 1);
                }
        CHECK(ok);
    }
}

/* the turn passes on a new point; a point touched already bounces; a line is drawn once */
static void test_bounce(void)
{
    psc_new(&G, 8, 10);
    CHECK(psc_play(&G, psc_dir('8')) && psc_now(&G)->side == 1);
    CHECK(!psc_play(&G, psc_dir('2')) && G.ply == 1);          /* back along the same line */
    CHECK(psc_script(&G, "3") && psc_now(&G)->side == 0);
    CHECK(psc_what(psc_now(&G), psc_dir('4')) == PS_BOUNCE);    /* back to the centre: touched at the start */
    CHECK(psc_script(&G, "4") && psc_now(&G)->side == 0 && psc_run(&G) == 1);
    CHECK(psc_script(&G, "1") && psc_now(&G)->side == 1 && psc_run(&G) == 2);
    /* the edge bounces */
    psc_new(&G, 8, 10);
    CHECK(psc_script(&G, "6 6 6") && psc_now(&G)->side == 1);
    CHECK(psc_script(&G, "6") && psc_now(&G)->side == 1 && psc_now(&G)->ball == PS_PT(8, 5));
    CHECK(!psc_play(&G, psc_dir('8')) && !psc_play(&G, psc_dir('9')) && !psc_play(&G, -1));   /* along it, through it */
    CHECK(psc_script(&G, "7") && psc_now(&G)->side == 0);
}

/* goals at both ends, by either player; the posts; undo through the goal */
static void test_goals(void)
{
    psc_new(&G, 6, 8);
    CHECK(psc_script(&G, "8888") && !psc_now(&G)->over && psc_now(&G)->side == 0);   /* the mouth is not the edge */
    CHECK(psc_what(psc_now(&G), psc_dir('8')) == PS_WINS && psc_script(&G, "9") && psc_now(&G)->over == 1);
    CHECK(!psc_play(&G, psc_dir('2')));
    CHECK(psc_undo(&G) && !psc_now(&G)->over && psc_now(&G)->ball == PS_PT(3, 8));
    CHECK(psc_script(&G, "4") && psc_now(&G)->ball == PS_PT(2, 8) && psc_now(&G)->side == 0);   /* a post bounces */
    CHECK(!psc_play(&G, psc_dir('8')) && !psc_play(&G, psc_dir('7')) && psc_script(&G, "9") && psc_now(&G)->over == 1);
    psc_new(&G, 6, 8);                           /* an own goal: the other wins */
    CHECK(psc_script(&G, "2222") && psc_what(psc_now(&G), psc_dir('2')) == PS_LOSES);
    CHECK(psc_script(&G, "2") && psc_now(&G)->over == 2);
    psc_new(&G, 6, 8);                           /* player 1 scores */
    CHECK(psc_script(&G, "6 1 2 4 2") && psc_now(&G)->side == 1);
    while (psc_undo(&G)) {}
    CHECK(G.ply == 0 && psc_now(&G)->side == 0 && psc_now(&G)->ball == PS_PT(3, 4));
}

/* a corner has one way in: the ball is stuck there, its player loses */
static void test_dead_end(void)
{
    psc_new(&G, 6, 8);
    CHECK(psc_script(&G, "3 3") && psc_now(&G)->side == 0 && psc_now(&G)->ball == PS_PT(5, 2));
    CHECK(psc_script(&G, "2") && psc_now(&G)->side == 1 && psc_now(&G)->ball == PS_PT(5, 1));
    CHECK(psc_what(psc_now(&G), psc_dir('3')) == PS_LOSES);
    CHECK(psc_script(&G, "3") && psc_now(&G)->over == 1);
}

/* the shot: the shortest run into the goal, or none */
static void test_notation(void)
{
    for (int d = 0; d < 8; d++) CHECK(psc_dir(psc_digit(d)) == d);
    CHECK(psc_dir('5') < 0 && psc_dir('x') < 0 && psc_dir(0) < 0);
    CHECK(PS_DX[psc_dir('9')] == 1 && PS_DY[psc_dir('9')] == 1 && PS_DX[psc_dir('4')] == -1 && PS_DY[psc_dir('2')] == -1);
    psc_new(&G, 8, 10);
    CHECK(!psc_script(&G, "8 5") && psc_script(&G, " 9  7 ") && G.ply == 3);
}

/* random games: all end, within the lines there are; undo comes back to the same positions */
static void test_random(void)
{
    unsigned s = 7;
    int ok = 1, longest = 0;
    for (int k = 0; k < 3000; k++) {
        psc_new(&G, 6 + 2 * (k % 3), 8 + 2 * (k % 3));
        while (!psc_now(&G)->over && G.ply < PS_MAX_LINES) {
            const psc_pos *p = psc_now(&G);
            int can = 0, d;
            for (d = 0; d < 8; d++) can += psc_can(p, d);
            if (!can) { ok = 0; break; }        /* a player to move always has a line: a dead end is over */
            do { s = s * 1103515245u + 12345u; d = s >> 16 & 7; } while (!psc_can(p, d));
            int what = psc_what(p, d), side = p->side;
            ok &= psc_play(&G, d);
            p = psc_now(&G);
            ok &= what == PS_WINS ? p->over == 1 + side : what == PS_LOSES ? p->over == 2 - side :
                  !p->over && p->side == (what == PS_NEXT ? !side : side);
        }
        ok &= psc_now(&G)->over != 0;
        if (G.ply > longest) longest = G.ply;
        psc_pos end = *psc_now(&G);
        int n = G.ply;
        while (psc_undo(&G)) {}
        for (int i = 0; i < n; i++) ok &= psc_play(&G, G.dir[i]);
        ok &= !memcmp(&end, psc_now(&G), sizeof end);
    }
    CHECK(ok);
    printf("papersoccer: the longest of 3000 random games: %d lines\n", longest);
}

int main(void)
{
    test_pitch();
    test_bounce();
    test_goals();
    test_dead_end();
    test_notation();
    test_random();
    printf("papersoccer: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
