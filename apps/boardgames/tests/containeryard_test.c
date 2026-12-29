/*
 * Container Yard: the rules' test (the deal, the turn of two moves and its load, the stacks' height, an order filled by
 * either driver, a ship sailing and its colours coming back, the end of the shift, undo, the notation, whole random
 * games). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/containeryard.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static cy_game G;

static uint32_t x = 2026;
static int any(int n)
{
    x = x * 1103515245u + 12345u;
    return (int)((x >> 12) % (uint32_t)n);
}

static void count(const cy_pos *p, int out[CY_COLOURS])   /* the containers of each colour, in the yard and aboard */
{
    memset(out, 0, CY_COLOURS * sizeof out[0]);
    for (int s = 0; s < CY_STACKS; s++)
        for (int i = 0; i < p->n[s]; i++) out[p->box[s][i]]++;
    for (int s = 0; s < CY_SHIPS; s++)
        for (int i = 0; i < p->load[s]; i++) out[p->ship[s][i]]++;
}

/* a yard by hand: the stacks as digits from the ground, the orders */
static void yard(int variant, const char *const stack[CY_STACKS], int a0, int a1, int b0, int b1)
{
    cy_new(&G, variant, 1);
    cy_pos *p = &G.pos[0];
    for (int s = 0; s < CY_STACKS; s++) {
        p->n[s] = (uint8_t)strlen(stack[s]);
        for (int i = 0; i < p->n[s]; i++) p->box[s][i] = (uint8_t)(stack[s][i] - '0');
    }
    p->order[0][0] = (uint8_t)a0;
    p->order[0][1] = (uint8_t)a1;
    p->order[1][0] = (uint8_t)b0;
    p->order[1][1] = (uint8_t)b1;
}

static void test_deal(void)
{
    for (int v = 0; v < CY_VARIANTS; v++) {
        int other = 0;
        CHECK(cy_shift_of(v)->wins <= CY_WINS && cy_shift_of(v)->colours <= CY_COLOURS);
        for (uint32_t seed = 0; seed < 400; seed++) {
            cy_pos p, q;
            int n[CY_COLOURS], seen[CY_ALL] = {0};
            cy_start(&p, v, seed);
            cy_start(&q, v, seed);
            CHECK(!memcmp(&p, &q, sizeof p) && p.left == 1 && p.side == 0 && cy_result(&p) == -1);
            cy_start(&q, v, seed + 1);
            other += memcmp(p.box, q.box, sizeof p.box) != 0;
            count(&p, n);
            for (int c = 0; c < CY_COLOURS; c++)
                CHECK(c < cy_shift_of(v)->colours ? n[c] == 4 || n[c] == 5 : !n[c]);
            for (int i = 0; i < 2 * CY_DECK; i++) {
                int o = p.deck[i & 1][i / 2], a = cy_colour(o, 0), b = cy_colour(o, 1), c = cy_colour(o, 2);
                CHECK(cy_order(a, b, c) == o && a != b && b != c && a != c && !seen[o]++);
                CHECK(a < cy_shift_of(v)->colours && b < cy_shift_of(v)->colours && c < cy_shift_of(v)->colours);
            }
        }
        CHECK(other > 390);
    }
}

static void test_turn(void)
{
    static const char *const Y[6] = {"0123", "01", "44444", "", "2", "3"};
    yard(1, Y, cy_order(4, 0, 1), cy_order(4, 0, 2), cy_order(4, 1, 0), cy_order(4, 1, 2));
    CHECK(!cy_script(&G, "ab"));                /* the first turn: one move, so a ship */
    CHECK(cy_script(&G, "a1") && cy_now(&G)->side == 1 && cy_now(&G)->left == 2);
    CHECK(!cy_script(&G, "d1") && !cy_script(&G, "ac") && !cy_script(&G, "aa"));   /* empty; five high; nowhere */
    CHECK(cy_script(&G, "ad") && cy_now(&G)->side == 1 && cy_now(&G)->left == 1);
    CHECK(!cy_script(&G, "de") && cy_script(&G, "d2"));   /* nothing loaded yet: the last move must */
    CHECK(cy_now(&G)->side == 0 && cy_now(&G)->ship[1][0] == 2 && cy_now(&G)->by[1][0] == 1);
    CHECK(cy_script(&G, "c3 ca") && cy_now(&G)->side == 1);   /* loaded first: then either */
    CHECK(cy_now(&G)->n[0] == 3 && cy_now(&G)->box[0][2] == 4);
    int m[64];
    CHECK(cy_moves(cy_now(&G), m) == 5 * (3 + 5));   /* five stacks with something, eight places each: none is full */
    CHECK(!cy_script(&G, "g1") && !cy_script(&G, "a4") && !cy_script(&G, "a") && !cy_script(&G, "a12"));
    CHECK(G.ply == 5 && cy_undo(&G) && cy_now(&G)->side == 0 && cy_now(&G)->left == 1 && cy_now(&G)->loaded);
}

static void test_orders(void)
{
    static const char *const Y[6] = {"3210", "0", "1", "2", "4433", "44"};
    cy_news w;
    yard(1, Y, cy_order(0, 1, 2), cy_order(3, 4, 0), cy_order(1, 2, 0), cy_order(4, 3, 1));
    CHECK(cy_script(&G, "a1 b2 a1"));           /* 0 1 on the first ship */
    CHECK(cy_run(cy_now(&G), 0, cy_order(0, 1, 2)) == 2 && cy_run(cy_now(&G), 0, cy_order(1, 2, 0)) == 1);
    CHECK(cy_run(cy_now(&G), 0, cy_order(4, 0, 2)) == 0);
    cy_pos p = *cy_now(&G);
    CHECK(p.side == 0 && cy_make(&p, cy_move(0, CY_SHIP), &w));
    CHECK(w.ship == 0 && w.place == 0 && w.player == 0 && w.slot == 0 && w.order == cy_order(0, 1, 2) && w.sails == -1);
    CHECK(p.won[0] == 1 && p.filled[0][0] == cy_order(0, 1, 2) && p.order[0][0] != cy_order(0, 1, 2));
    CHECK(p.order[0][1] == cy_order(3, 4, 0));  /* the other one stays */
    p.order[1][0] = cy_order(1, 2, 0);
    p.box[1][p.n[1]++] = 0;
    CHECK(cy_make(&p, cy_move(1, CY_SHIP), &w) && w.player == 1 && w.place == 1);   /* the other driver filled it */
    CHECK(p.won[1] == 1 && p.side == 1 && p.last[1] == p.last[0]);
    /* a gap breaks it */
    yard(1, Y, cy_order(0, 1, 2), cy_order(3, 4, 0), cy_order(1, 2, 0), cy_order(4, 3, 1));
    CHECK(cy_script(&G, "a1 a1 f1 a1") && !cy_now(&G)->won[0] && !cy_now(&G)->won[1]);
}

static void test_ships(void)
{
    static const char *const Y[6] = {"00000", "111", "2", "", "33", "44"};
    cy_news w;
    int before[CY_COLOURS], after[CY_COLOURS];
    yard(1, Y, cy_order(2, 1, 4), cy_order(3, 4, 0), cy_order(1, 2, 0), cy_order(4, 3, 1));
    CHECK(cy_script(&G, "a1 a1 b1 a1"));        /* 0 0 1 0 */
    cy_pos p = *cy_now(&G);
    count(&p, before);
    CHECK(p.left == 1 && cy_make(&p, cy_move(4, CY_SHIP), &w) && w.sails == 0 && p.sailed == 1 && !p.load[0]);
    count(&p, after);
    CHECK(!memcmp(before, after, sizeof before));
    /* the stacks were 2 2 1 0 1 2: d, then c, d, e at one, then a at two */
    CHECK(w.to[0] == 3 && w.to[1] == 2 && w.to[2] == 3 && w.to[3] == 4 && w.to[4] == 0);
    CHECK(p.box[3][0] == 0 && p.box[2][1] == 0 && p.box[3][1] == 1 && p.box[4][1] == 0 && p.box[0][2] == 3);
}

static void test_end(void)
{
    cy_new(&G, 0, 3);
    cy_pos *p = &G.pos[0];
    p->won[1] = 2;
    CHECK(cy_result(p) == 1 && !cy_can(p, cy_move(0, CY_SHIP)));
    p->won[1] = 1;
    p->sailed = 8;
    CHECK(cy_result(p) == 1);
    p->won[0] = 1;
    p->last[0] = 7;
    p->last[1] = 9;
    CHECK(cy_result(p) == 0);                   /* level: the earlier one */
    p->last[0] = 11;
    CHECK(cy_result(p) == 1);
    p->won[0] = p->won[1] = 0;
    CHECK(cy_result(p) == 2);
    p->sailed = 7;
    CHECK(cy_result(p) == -1);
}

/* whole random games: nothing is lost, each turn loads, each ends in time, the notation plays it again */
static void test_games(void)
{
    int end[3] = {0}, longest = 0, clock = 0;
    for (int k = 0; k < 3000; k++) {
        static cy_game A;
        char text[CY_MAX * 3 + 1] = "", w[4];
        int v = k % CY_VARIANTS, m[64], was[CY_COLOURS], now[CY_COLOURS], loads = 0;
        cy_new(&A, v, (uint32_t)k);
        count(cy_now(&A), was);
        while (cy_result(cy_now(&A)) < 0) {
            int n = cy_moves(cy_now(&A), m), mv = n ? m[any(n)] : -1, side = cy_now(&A)->side;
            if (mv < 0 || !cy_play(&A, mv)) { CHECK(0); return; }
            loads += cy_loads(mv);
            const cy_pos *p = cy_now(&A);
            count(p, now);
            CHECK(!memcmp(was, now, sizeof was));
            if (p->side != side) { CHECK(loads > 0); loads = 0; }
            for (int s = 0; s < CY_SHIPS; s++) CHECK(p->load[s] < CY_HOLD);
            for (int s = 0; s < CY_STACKS; s++) CHECK(p->n[s] <= CY_HIGH);
            cy_write(mv, w);
            strcat(strcat(text, w), " ");
        }
        const cy_pos *p = cy_now(&A);
        end[cy_result(p)]++;
        clock += p->sailed == cy_shift_of(v)->ships;
        if (A.ply > longest) longest = A.ply;
        CHECK(p->drawn[0] < CY_DECK && p->drawn[1] < CY_DECK && !cy_moves(p, m));
        cy_new(&G, v, (uint32_t)k);
        CHECK(cy_script(&G, text) && !memcmp(&A, &G, sizeof A));
        while (cy_undo(&G)) {}
        CHECK(!memcmp(&G.pos[0], &A.pos[0], sizeof G.pos[0]));
    }
    printf("random games: %d, %d, drawn %d; %d to the last ship, %d moves at most\n", end[0], end[1], end[2], clock,
           longest);
    CHECK(longest < CY_MAX - 10);
}

int main(void)
{
    test_deal();
    test_turn();
    test_orders();
    test_ships();
    test_end();
    test_games();
    printf("containeryard: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
