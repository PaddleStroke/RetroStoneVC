/*
 * Tipping Tide: the rules' test (the planks and their seas, the cargo, the lean against a plain sum, the sea's
 * edge, the scores, the gull, the skunk, the penguin's slide, undo, the notation, whole random games). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/lastplank.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static lp_game G;

static uint32_t x = 2026;
static int any(int n)
{
    x = x * 1103515245u + 12345u;
    return (int)((x >> 12) % (uint32_t)n);
}

/* the lean from nothing but what lies on the plank */
static int summed(const lp_pos *p)
{
    const lp_board *b = lp_board_of(p->variant);
    int s = 0;
    for (int i = 0; i < b->n; i++)
        if (p->who[i] != LP_FREE) s += (p->who[i] == LP_CARGO ? p->kind[i] : lp_weight(p->kind[i])) * (i - b->mid);
    return s;
}

/* an empty plank, no cargo: the positions made by hand */
static void bare(int variant)
{
    lp_new(&G, variant, 1);
    memset(G.pos[0].who, LP_FREE, sizeof G.pos[0].who);
    memset(G.pos[0].kind, 0, sizeof G.pos[0].kind);
    G.pos[0].lean = 0;
}

static void test_planks(void)
{
    for (int v = 0; v < LP_VARIANTS; v++) {
        const lp_board *b = lp_board_of(v);
        CHECK(b->n <= LP_PLACES && b->crew <= LP_CREW && lp_total(v) <= LP_MAX);
        CHECK(b->n == lp_total(v) + 2 + 1);     /* the crews, the cargo, one place to spare */
        CHECK(lp_arm(v, 0) == 2 * b->mid + 1 && lp_arm(v, 0) + lp_arm(v, 1) == 2 * b->n);
        for (int k = 0; k <= lp_total(v); k++) {
            CHECK(lp_sea(v, k) > 40 && (!k || lp_sea(v, k) <= lp_sea(v, k - 1)));
            for (int lean = -60; lean <= 60; lean++)    /* never a doubt on the screen */
                CHECK(abs(lp_dip(v, lean) - lp_sea(v, k)) >= 3);
        }
        int seen = 0, left = 0;
        for (uint32_t seed = 0; seed < 400; seed++) {
            lp_pos p, q;
            lp_start(&p, v, seed);
            lp_start(&q, v, seed);
            CHECK(!memcmp(&p, &q, sizeof p));
            int crates = 0;
            for (int i = 0; i < b->n; i++) crates += p.who[i] == LP_CARGO;
            CHECK(crates == 2 && p.who[b->mid] == LP_FREE);
            CHECK(p.lean && abs(p.lean) <= 4 && p.lean == summed(&p) && p.hand[0] == p.hand[1]);
            CHECK(__builtin_popcount(p.hand[0]) == b->crew && lp_result(&p) == -1 && lp_dip(v, p.lean) < lp_sea(v, 0));
            left += p.lean < 0;
            lp_start(&q, v, seed + 1);
            seen += memcmp(&p, &q, sizeof p) != 0;
        }
        CHECK(seen > 360 && left > 140 && left < 260);
    }
}

static void test_edge(void)
{
    bare(0);                                    /* 13 places, the barrel at g; the sea at 163 after the first move */
    CHECK(lp_script(&G, "3k"));                 /* 3 x 4 = 12: 156 down */
    CHECK(lp_now(&G)->lean == 12 && lp_dip(0, 12) == 156 && lp_result(lp_now(&G)) == -1);
    CHECK(lp_score(lp_now(&G), 0) == 12 && lp_now(&G)->side == 1);
    CHECK(!lp_dry(lp_now(&G), lp_move(1, 7)));  /* 13: 169, the sea at 161 */
    CHECK(lp_script(&G, "5a"));                 /* the other way: 12 - 30 = -18 */
    CHECK(lp_now(&G)->wet == 1 && lp_result(lp_now(&G)) == 0 && !lp_script(&G, "1b"));
    CHECK(lp_undo(&G) && lp_result(lp_now(&G)) == -1);
    CHECK(lp_script(&G, "4a") && lp_now(&G)->lean == -12 && lp_score(lp_now(&G), 1) == 24);
    CHECK(!lp_script(&G, "3b") && !lp_script(&G, "5k") && !lp_script(&G, "5a"));   /* ashore no more; taken */
    CHECK(!lp_script(&G, "x1") && !lp_script(&G, "5") && !lp_script(&G, "5n") && !lp_script(&G, "5bb") && !lp_script(&G, "gc"));
    CHECK(G.ply == 2 && lp_script(&G, " 5g ") && lp_now(&G)->lean == -12 && lp_score(lp_now(&G), 0) == 12);
    bare(2);                                    /* the barrel at f: five places on the left, seven on the right */
    CHECK(lp_arm(2, 0) == 11 && lp_arm(2, 1) == 15);
    int m = lp_move(5, 5 + 2), n = lp_move(5, 5 - 2);
    CHECK(lp_dip(2, lp_lean(lp_now(&G), m)) == 150 && lp_dip(2, lp_lean(lp_now(&G), n)) == 110);   /* the long end is lower */
}

static void test_odd(void)
{
    char w[4];
    bare(1);
    CHECK(lp_script(&G, "gm") && lp_now(&G)->lean == -12 && lp_score(lp_now(&G), 0) == 12);   /* it lifts */
    CHECK(lp_script(&G, "si") && lp_now(&G)->lean == -8 && lp_score(lp_now(&G), 1) == 4);
    CHECK(lp_script(&G, "4j") && lp_now(&G)->lean == 4 && lp_score(lp_now(&G), 0) == 12);     /* next to the skunk */
    CHECK(lp_worth(lp_now(&G), 9) == 0 && lp_worth(lp_now(&G), 12) == 12);
    CHECK(lp_script(&G, "4h") && lp_score(lp_now(&G), 1) == 8);  /* its own crew minds it not */
    /* the penguin: the lean 8, it slides from b towards the right: its pull -15, the lean -7: to the left */
    CHECK(lp_stop(lp_now(&G), lp_move(LP_PENGUIN, 1)) == 0);
    CHECK(lp_stop(lp_now(&G), lp_move(LP_PENGUIN, 5)) == 6);     /* right, up to the pig at h */
    CHECK(lp_script(&G, "pf") && lp_now(&G)->who[6] == 0 && lp_now(&G)->who[5] == LP_FREE && lp_now(&G)->lean == 8);
    lp_write(G.move[G.ply - 1], w);
    CHECK(!strcmp(w, "pf"));                    /* the notation keeps where it was put */
    CHECK(lp_now(&G)->lean == summed(lp_now(&G)));
    bare(1);                                    /* level with its own pull: it stays */
    G.pos[0].who[9] = LP_CARGO;
    G.pos[0].kind[9] = 1;
    G.pos[0].lean = 3;
    CHECK(lp_stop(lp_now(&G), lp_move(LP_PENGUIN, 5)) == 5 && lp_stop(lp_now(&G), lp_move(LP_PENGUIN, 6)) == 8);
    CHECK(lp_stop(lp_now(&G), lp_move(LP_PENGUIN, 10)) == 12);
}

/* whole random games: the lean and the scores add up, each ends as the rules say, the notation plays it again */
static void test_games(void)
{
    int end[3] = {0}, wet = 0, full = 0;
    for (int k = 0; k < 6000; k++) {
        static lp_game A;
        char text[LP_MAX * 3 + 1] = "", w[4];
        int v = k % LP_VARIANTS, m[128], worst = k % 7 == 0;
        lp_new(&A, v, (uint32_t)k);
        while (lp_result(lp_now(&A)) < 0) {
            const lp_pos *p = lp_now(&A);
            int n = worst ? 0 : lp_moves(p, 1, m), dry = n > 0;
            if (!n) n = lp_moves(p, 0, m);
            int side = p->side, mv = m[any(n)], lean = lp_lean(p, mv), was = lp_dry(p, mv);
            CHECK(n > 0 && n <= 128 && (!dry || was));
            if (!lp_play(&A, mv)) { CHECK(0); return; }
            p = lp_now(&A);
            CHECK(p->lean == lean && lean == summed(p) && p->side == !side);
            CHECK((p->wet == side) == !was && (p->wet < 0) == (lp_dip(v, lean) <= lp_sea(v, p->ply)));
            lp_write(mv, w);
            strcat(strcat(text, w), " ");
        }
        const lp_pos *p = lp_now(&A);
        int r = lp_result(p);
        end[r]++;
        if (p->wet >= 0) { wet++; CHECK(r == !p->wet); }
        else {
            int a = lp_score(p, 0), b = lp_score(p, 1);
            full++;
            CHECK(A.ply == lp_total(v) && r == (a > b ? 0 : a < b ? 1 : 2));
        }
        lp_new(&G, v, (uint32_t)k);
        CHECK(lp_script(&G, text) && !memcmp(&A, &G, sizeof A));
        while (lp_undo(&G)) {}
        CHECK(!memcmp(&G.pos[0], &A.pos[0], sizeof G.pos[0]) && G.ply == 0);
    }
    printf("random games: %d, %d, drawn %d; %d wet, %d to the end\n", end[0], end[1], end[2], wet, full);
    CHECK(full > 200 && wet > 300);
}

int main(void)
{
    test_planks();
    test_edge();
    test_odd();
    test_games();
    printf("lastplank: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
