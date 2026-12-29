/*
 * Petri Duel: the rules' test (the dishes and their neighbours, the ready-made starts, births and deaths by the numbers
 * of neighbours, the colour of the majority, everything at once, the goal, the last colony, the last turn, the
 * notation, undo; whole random games against a slow count of the rules). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/petriduel.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static petri_game G;

static int at(const petri_pos *p, const char *s)
{
    int len, c = petri_place(p, s, &len);
    return c < 0 ? -1 : p->c[c];
}

/* a position on a dish: player 0's cells, then player 1's ("e4 e5"); side to move */
static void setup(int dish, const char *p0, const char *p1, int side)
{
    petri_new(&G, dish, 0);
    petri_pos *p = &G.pos[0];
    petri_blank(p, dish);
    for (int k = 0; k < 2; k++)
        for (const char *s = k ? p1 : p0; *s;) {
            if (*s == ' ') { s++; continue; }
            int len, c = petri_place(p, s, &len);
            CHECK(c >= 0 && p->c[c] == PETRI_FREE);
            if (c < 0) return;
            p->c[c] = (uint8_t)(PETRI_P0 + k);
            s += len;
        }
    p->side = (uint8_t)side;
}

static void test_dishes(void)
{
    static const int PLACES[PETRI_DISHES] = {61, 85, 78};
    for (int d = 0; d < PETRI_DISHES; d++) {
        petri_pos p;
        petri_blank(&p, d);
        CHECK(petri_places(d) == PLACES[d]);
        for (int c = 0; c < PETRI_CELLS; c++) {
            if (p.c[c] == PETRI_OUT) continue;
            CHECK(p.c[PETRI_CELLS - 1 - c] == p.c[c]);     /* the same turned half round */
            for (int i = 0; i < 6; i++) {               /* a neighbour's neighbour, and never off the array */
                int n = c + PETRI_STEP[i];
                CHECK(n >= 0 && n < PETRI_CELLS && n + PETRI_STEP[(i + 3) % 6] == c);
            }
            char s[8];
            int len;
            petri_name(&p, c, s);
            CHECK(petri_place(&p, s, &len) == c && !s[len]);
        }
        for (int k = 0; k < PETRI_STARTS; k++) {
            petri_new(&G, d, k);
            const petri_pos *q = petri_now(&G);
            CHECK(petri_count(q, 0) == PETRI_SOWN && petri_count(q, 1) == PETRI_SOWN + 1 && q->won < 0 && !q->side);
            for (int c = 0; c < PETRI_CELLS; c++) {
                CHECK((q->c[c] == PETRI_OUT) == (p.c[c] == PETRI_OUT) && (q->c[c] == PETRI_DISC) == (p.c[c] == PETRI_DISC));
                if (q->c[c] == PETRI_P0) CHECK(PETRI_R(c) <= PETRI_RADIUS && q->c[PETRI_CELLS - 1 - c] == PETRI_P1);
            }
        }
    }
    petri_blank(&G.pos[0], 1);
    CHECK(at(&G.pos[0], "a4") == PETRI_FREE && at(&G.pos[0], "a5") == -1 && at(&G.pos[0], "a0") == -1);
    CHECK(at(&G.pos[0], "f11") == -1 && at(&G.pos[0], "f9") == PETRI_FREE && at(&G.pos[0], "l1") == -1 && at(&G.pos[0], "") == -1);
    petri_blank(&G.pos[0], 2);
    CHECK(at(&G.pos[0], "f5") == PETRI_DISC);
}

static void test_step(void)
{
    /* row f of the round dish: f1 .. f9; row g above it: g1 .. g10 (g5 and g6 touch f5) */
    setup(1, "f4 f5", "b2 b3", 0);
    CHECK(petri_script(&G, "f6"));                 /* three in a line: no place touches three of them */
    CHECK(petri_count(petri_now(&G), 0) == 3 && petri_count(petri_now(&G), 1) == 2 && petri_now(&G)->side == 1);
    setup(1, "f4 f5", "b2 b3", 0);
    CHECK(petri_script(&G, "g5"));                 /* a triangle: the places round it touch two at most */
    CHECK(petri_count(petri_now(&G), 0) == 3);
    /* a birth: g5's neighbours f4 and f5 and h4: two teal, one rose */
    setup(1, "f4", "h4", 0);
    CHECK(petri_script(&G, "f5") && at(petri_now(&G), "g5") == PETRI_P0);
    setup(1, "f4", "h4", 1);
    CHECK(petri_script(&G, "f5") && at(petri_now(&G), "g5") == PETRI_P1);
    setup(1, "f4 f5", "", 1);
    CHECK(petri_script(&G, "h4") && at(petri_now(&G), "g5") == PETRI_P0);   /* two of three are teal, whoever plays */
    /* crowded: g5 with three neighbours lives, with a fourth it dies; of either colour */
    setup(1, "g5 f4 f5", "b2", 0);
    CHECK(petri_script(&G, "h4") && at(petri_now(&G), "g5") == PETRI_P0);
    setup(1, "g5 f4 f5 h4", "b2", 1);
    CHECK(petri_script(&G, "h5") && at(petri_now(&G), "g5") == PETRI_FREE);
    /* the cell just put down dies too */
    setup(1, "f4 f5 h4 h5", "b2", 1);
    CHECK(petri_script(&G, "g5") && at(petri_now(&G), "g5") == PETRI_FREE && G.ply == 1);
    /* not allowed: on a cell, on the paper disc, off the dish */
    setup(2, "a1", "k1", 0);
    CHECK(!petri_script(&G, "a1") && !petri_script(&G, "k1") && !petri_script(&G, "f5") && !petri_script(&G, "z1") && !G.ply);
    CHECK(!petri_script(&G, "a2x") && !G.ply);
}

/* a cells of player 0's, then b of player 1's, along the rows a, d, g and j: lines that neither die nor breed */
static void many(int a, int b, int side, int ply)
{
    petri_new(&G, 1, 0);
    petri_pos *p = &G.pos[0];
    petri_blank(p, 1);
    for (int r = 0; r < PETRI_ROWS && a + b; r += 3)
        for (int q = 0; q < PETRI_ROWS && a + b; q++) {
            int c = PETRI_AT(q, r);
            if (p->c[c] != PETRI_FREE) continue;
            if (a) { p->c[c] = PETRI_P0; a--; }
            else { p->c[c] = PETRI_P1; b--; }
        }
    p->side = (uint8_t)side;
    p->ply = (uint8_t)ply;
}

static void test_end(void)
{
    int goal = petri_goal(1);
    many(goal - 1, 4, 0, 0);
    petri_pos p = *petri_now(&G);
    int best = -1;
    for (int c = 0; c < PETRI_CELLS; c++) {
        petri_pos q = p;
        if (!petri_make(&q, c, NULL)) continue;
        int a = petri_count(&q, 0), b = petri_count(&q, 1);
        CHECK(q.won == (!a ? 1 : !b ? 0 : (a >= goal || b >= goal) && a != b ? a < b : -1));
        if (a >= goal) best = c;
    }
    CHECK(best >= 0 && petri_play(&G, best) && petri_now(&G)->won == 0);
    CHECK(!petri_play(&G, PETRI_AT(5, 5)));           /* it is over */
    CHECK(petri_undo(&G) && petri_now(&G)->won < 0 && !petri_undo(&G));
    /* the last colony: rose's only cell crowded out */
    setup(1, "f4 f5 h4", "g5", 0);
    CHECK(petri_script(&G, "h5") && petri_now(&G)->won == 0 && petri_count(petri_now(&G), 1) == 0);
    /* the last turn: the larger colony, or player 1 when they are equal */
    static const int LAST[3][3] = {{7, 5, 0}, {5, 7, 1}, {5, 6, 1}};
    for (int k = 0; k < 3; k++) {
        many(LAST[k][0], LAST[k][1], 0, PETRI_LAST - 1);
        int found = 0;
        for (int c = 0; c < PETRI_CELLS && !found; c++) {  /* one that only adds itself */
            petri_pos q = *petri_now(&G);
            if (!petri_make(&q, c, NULL) || petri_count(&q, 0) != LAST[k][0] + 1 || petri_count(&q, 1) != LAST[k][1]) continue;
            found = 1;
            CHECK(q.won == LAST[k][2]);
        }
        CHECK(found);
    }
}

static uint32_t rnd = 5;
static int next(int n)
{
    rnd = rnd * 1103515245u + 12345u;
    return (int)((rnd >> 16) % (uint32_t)n);
}

/* the step counted the slow way: the neighbours by their distance on the plane */
static int slow(const petri_pos *p, int c, int who)
{
    int n = 0;
    for (int i = 0; i < PETRI_CELLS; i++) {
        int dq = PETRI_Q(i) - PETRI_Q(c), dr = PETRI_R(i) - PETRI_R(c);
        n += dq * dq + dq * dr + dr * dr == 1 && p->c[i] == PETRI_P0 + who;
    }
    return n;
}

static void test_random(void)
{
    int won[2] = {0}, plies = 0, last = 0;
    for (int k = 0; k < 300; k++) {
        petri_new(&G, k % PETRI_DISHES, next(PETRI_STARTS));
        static petri_game was;
        was = G;
        char all[PETRI_LAST * 5 + 1] = "";
        while (petri_now(&G)->won < 0) {
            int c = next(PETRI_CELLS);
            petri_pos sown = *petri_now(&G), saw, q = sown;
            if (!petri_can(&sown, c)) { CHECK(!petri_play(&G, c)); continue; }
            sown.c[c] = (uint8_t)(PETRI_P0 + sown.side);
            char s[8];
            petri_name(&sown, c, s);
            strcat(strcat(all, s), " ");
            CHECK(petri_make(&q, c, &saw) && !memcmp(saw.c, sown.c, sizeof saw.c));
            CHECK(petri_play(&G, c) && !memcmp(&q, petri_now(&G), sizeof q));
            for (int i = 0; i < PETRI_CELLS; i++) {
                int v = sown.c[i], a, b, want = v;
                if (v > PETRI_P1) { CHECK(q.c[i] == v); continue; }
                a = slow(&sown, i, 0);
                b = slow(&sown, i, 1);
                if (v != PETRI_FREE) want = a + b >= 4 ? PETRI_FREE : v;
                else if (a + b == 3) want = a > b ? PETRI_P0 : PETRI_P1;
                CHECK(q.c[i] == want);
            }
        }
        won[petri_now(&G)->won]++;
        plies += G.ply;
        last += G.ply == PETRI_LAST;
        static petri_game again;
        again = was;
        CHECK(petri_script(&again, all) && !memcmp(petri_now(&again), petri_now(&G), sizeof(petri_pos)));
        while (petri_undo(&G)) {}
        CHECK(!memcmp(petri_now(&G), &was.pos[0], sizeof(petri_pos)));
    }
    CHECK(won[0] > 60 && won[1] > 60);
    printf("random games: %d / %d, %d turns a game, %d to the last turn\n", won[0], won[1], plies / 300, last);
}

int main(void)
{
    test_dishes();
    test_step();
    test_end();
    test_random();
    printf("petriduel: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
