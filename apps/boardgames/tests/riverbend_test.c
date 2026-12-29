/*
 * River Bend: the rules' test (the valleys dealt, the tiles' beds, the water running on through old tiles, the bends'
 * points, mills built late, a river let out, two rivers meeting or fed by one tile, undo, the notation, whole random
 * games against a slow count of the points). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/riverbend.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static riv_game G;

static int sq(const char *s) { return (s[1] - '1') * riv_now(&G)->n + s[0] - 'a'; }

/* an empty meadow, no mills, player 0's spring under column `spring` (player 1's across) */
static void bare(int spring)
{
    memset(&G, 0, sizeof G);
    riv_pos *p = &G.pos[0];
    p->n = 6;
    p->spring = (uint8_t)spring;
    p->mouth[0] = (int8_t)spring;
    p->mouth[1] = (int8_t)(35 - spring);
    p->in[0] = RIV_S;
    p->in[1] = RIV_N;
    p->hand[0] = p->hand[1] = RIV_HAND;
    p->flumes[0] = p->flumes[1] = 4;
}

static void test_tiles(void)
{
    for (int t = RIV_NW; t <= RIV_X; t++)
        for (int s = 0; s < 4; s++) {
            int o = riv_out(t, s);
            CHECK(o != s && riv_out(t, o) == s && riv_bed(t, s) == riv_bed(t, o) && riv_tile(s, o) == t);
            int same = 0;
            for (int q = 0; q < 4; q++) same += riv_bed(t, q) == riv_bed(t, s);
            CHECK(same == 2 && riv_bed(t, RIV_N) == 0);
        }
    /* square b2 of six: its four corners */
    CHECK(riv_round(6, 7, RIV_NW, 0) == riv_corner(1, 2) && riv_round(6, 7, RIV_NW, 1) == riv_corner(2, 1));
    CHECK(riv_round(6, 7, RIV_NE, 0) == riv_corner(2, 2) && riv_round(6, 7, RIV_NE, 1) == riv_corner(1, 1));
    CHECK(riv_round(6, 7, RIV_X, 0) < 0 && riv_round(6, 0, RIV_NE, 1) < 0 && riv_round(6, 0, RIV_NW, 0) < 0);
}

static void test_deal(void)
{
    static const int SIZE[RIV_VALLEYS] = {6, 6, 7}, MILLS[RIV_VALLEYS] = {8, 8, 12}, BEDS[RIV_VALLEYS] = {0, 8, 0};
    for (int k = 0; k < RIV_VALLEYS; k++) {
        unsigned springs = 0;
        for (uint32_t seed = 0; seed < 500; seed++) {
            riv_pos p, again;
            riv_deal(&p, k, seed);
            riv_deal(&again, k, seed);
            CHECK(!memcmp(&p, &again, sizeof p));
            int n = p.n, mills = 0, beds = 0, same = 1;
            for (int y = 1; y < n; y++)
                for (int x = 1; x < n; x++) {
                    int a = p.mill[riv_corner(x, y)], b = p.mill[riv_corner(n - x, n - y)];
                    mills += a > 0;
                    same &= a ? a + b == 3 : !b;
                }
            for (int c = 0; c < n * n; c++) {
                beds += p.tile[c] > 0;
                same &= p.tile[c] == p.tile[n * n - 1 - c];
            }
            CHECK(same && n == SIZE[k] && mills == MILLS[k] && beds == BEDS[k]);
            CHECK(p.mouth[0] == p.spring && p.mouth[1] == n * n - 1 - p.spring && !p.tile[p.mouth[0]]);
            springs |= 1u << p.spring;
        }
        CHECK(springs == (k == 2 ? 0x3eu : 0x1eu));
    }
}

static void test_bends(void)                    /* a mill's 1, 2, 3 */
{
    bare(2);
    G.pos[0].mill[riv_corner(2, 1)] = 2;        /* player 1's, between b1, c1, b2 and c2 */
    CHECK(riv_script(&G, "c1n") && riv_now(&G)->points[1] == 0);   /* straight past it */
    CHECK(riv_script(&G, "c2w") && riv_now(&G)->points[1] == 1 && riv_now(&G)->mouth[0] == sq("b2"));
    CHECK(riv_script(&G, "b2s") && riv_now(&G)->points[1] == 3 && riv_now(&G)->points[0] == 0);
    CHECK(riv_script(&G, "b1e") && riv_now(&G)->points[1] == 6);   /* the third bend, then over c1 by its flume */
    CHECK(riv_now(&G)->bends[riv_corner(2, 1)] == 3 && riv_now(&G)->mouth[0] == sq("d1"));
    CHECK(riv_script(&G, "d1n d2w") && riv_now(&G)->bends[riv_corner(3, 1)] == 2 && riv_now(&G)->side == 0);
    CHECK(riv_script(&G, "*c1") && riv_now(&G)->points[0] == 3 && riv_now(&G)->hand[0] == 2);   /* built late */
    CHECK(!riv_script(&G, "*b1"));              /* taken */
    CHECK(riv_undo(&G) && riv_now(&G)->points[0] == 0 && riv_now(&G)->hand[0] == 3);
}

static void test_run(void)                      /* through old tiles, out, met */
{
    bare(1);
    riv_step s[RIV_STEPS];
    CHECK(riv_script(&G, "b1n b2n b3e"));       /* c3 next; b2 was a crossing: its flume waits, west to east */
    CHECK(riv_now(&G)->flumes[0] == 3 && riv_now(&G)->flumes[1] == 3 && riv_now(&G)->mouth[0] == sq("c3"));
    CHECK(riv_script(&G, "c3s c2w"));           /* round, back over b2 by its flume, on to a2 */
    CHECK(riv_now(&G)->mouth[0] == sq("a2") && riv_now(&G)->in[0] == RIV_E && riv_now(&G)->wet[sq("b2")] == 3);
    CHECK(riv_course(riv_now(&G), 0, s) == 6 && s[5].cell == sq("b2") && s[5].in == RIV_E);
    int was = riv_now(&G)->points[0], side = riv_now(&G)->side;
    riv_pos p = *riv_now(&G);
    const char *m = "a2w";
    CHECK(side == 1 && riv_run(&p, riv_read(&p, &m), s) == 1 && s[0].out == 1);
    CHECK(p.points[0] == was + RIV_LOST && p.mouth[0] == -1 && !riv_over(&p) && !p.met);
    CHECK(!riv_script(&G, "a2e"));              /* back where it comes from: no */
    m = "a3n";
    CHECK(riv_read(riv_now(&G), &m) < 0);       /* no mouth there */

    bare(2);                                    /* c1 and d6: both to c3 and c4, then one into the other */
    CHECK(riv_script(&G, "d6s d5w c5s c1n c2n c3n"));
    CHECK(riv_now(&G)->mouth[0] == sq("c4") && riv_now(&G)->mouth[1] == sq("c4"));
    int mv[RIV_MOVES], n = riv_moves(riv_now(&G), mv), lay = 0;
    for (int i = 0; i < n; i++) lay += mv[i] < RIV_BUILD;
    CHECK(lay == 3);                            /* one square: three tiles, not six */
    p = *riv_now(&G);
    m = "c4w";                                  /* one tile, two rivers: round two corners, both run on */
    CHECK(riv_run(&p, riv_read(&p, &m), s) == 2 && s[0].river == 0 && s[1].river == 1);
    CHECK(p.mouth[0] == sq("b4") && p.mouth[1] == sq("d4") && !p.met);
    m = "c4n";
    CHECK(riv_script(&G, m) && riv_now(&G)->met && riv_over(riv_now(&G)) && !riv_moves(riv_now(&G), mv));
}

/* the points of a position counted anew: the mills' bends, what was let out (told by the caller) */
static int slow(const riv_pos *p, int player)
{
    int v = 0;
    for (int y = 1; y < p->n; y++)
        for (int x = 1; x < p->n; x++) {
            int k = riv_corner(x, y), b = 0;
            if (p->mill[k] != player + 1) continue;
            for (int c = 0; c < p->n * p->n; c++)
                for (int bed = 0; bed < 2; bed++)
                    b += p->tile[c] && (p->wet[c] >> bed & 1) && riv_round(p->n, c, p->tile[c], bed) == k;
            v += b * (b + 1) / 2;
        }
    return v;
}

static void test_random(void)
{
    uint32_t r = 12345;
    int over = 0, met = 0, longest = 0;
    for (int k = 0; k < 3000; k++) {
        riv_new(&G, k % RIV_VALLEYS, (uint32_t)k);
        char all[RIV_PLIES * 4 + 1] = "";
        int lost[2] = {0, 0}, ok = 1;
        for (;;) {
            const riv_pos *p = riv_now(&G);
            int mv[RIV_MOVES], n = riv_moves(p, mv);
            if (!n) break;
            r = r * 1103515245u + 12345u;
            int m = mv[(r >> 16) % (uint32_t)n];
            char s[8];
            const char *q = s;
            riv_write(p, m, s);
            ok &= riv_read(p, &q) == m && !*q;
            strcat(all, s);
            strcat(all, " ");
            riv_pos t = *p;
            riv_step st[RIV_STEPS];
            int steps = riv_run(&t, m, st), me = p->side;
            for (int i = 0; i < steps; i++) lost[!me] += st[i].out == 1 ? RIV_LOST : 0;
            ok &= riv_play(&G, m) && !memcmp(&t, riv_now(&G), sizeof t);
            if (!ok) break;
        }
        const riv_pos *p = riv_now(&G);
        for (int i = 0; i < 2; i++) ok &= p->points[i] == slow(p, i) + lost[i];
        for (int i = 0; i < RIV_CORNERS; i++) ok &= p->bends[i] <= 3;
        riv_step st[RIV_STEPS];                 /* every wet bed is on one river or the other */
        int wet = 0, a = riv_course(p, 0, st), b = riv_course(p, 1, st);
        for (int c = 0; c < RIV_CELLS; c++) wet += (p->wet[c] & 1) + (p->wet[c] >> 1);
        ok &= p->met ? a == wet && b == wet : a + b == wet;
        CHECK(ok && riv_over(p) && G.ply <= RIV_PLIES);
        over++;
        met += p->met;
        if (G.ply > longest) longest = G.ply;
        riv_pos end = *p;
        riv_new(&G, k % RIV_VALLEYS, (uint32_t)k);
        CHECK(riv_script(&G, all) && !memcmp(&end, riv_now(&G), sizeof end));
        riv_pos first;
        riv_deal(&first, k % RIV_VALLEYS, (uint32_t)k);
        while (riv_undo(&G)) {}
        CHECK(!memcmp(&first, riv_now(&G), sizeof first));
    }
    printf("%d random games: the rivers met in %d, the longest %d moves\n", over, met, longest);
}

int main(void)
{
    test_tiles();
    test_deal();
    test_bends();
    test_run();
    test_random();
    printf("riverbend: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
