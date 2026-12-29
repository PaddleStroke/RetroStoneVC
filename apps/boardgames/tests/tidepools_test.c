/*
 * Ebb and Claw: the rules' test (the beaches dealt, the tide tables, slides over pools, shoves, shoves into the water,
 * the flood: pearls, pools washed clean, crabs afloat and back, undo, the notation, whole random games). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/tidepools.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static tide_game G;

static int sq(const char *s) { return TIDE_AT(s[0] - 'a', s[1] - '1'); }

/* a flat dry beach for the rules' cases: every square 3 high, the edges 4, no pools; the table given */
static void flat(const char *tide)
{
    memset(&G, 0, sizeof G);
    for (int c = 0; c < TIDE_CELLS; c++) G.b.h[c] = TIDE_Y(c) == 0 || TIDE_Y(c) == TIDE_N - 1 ? TIDE_HIGH : 3;
    for (int i = 0; tide[i]; i++) { G.b.tide[i] = (uint8_t)(tide[i] - '0'); G.b.turns = (uint8_t)i; }
    tide_start(&G.b, &G.pos[0]);
}

/* every beach dealt: the same from both ends, 15 pools worth 21 pearls, steps of one level at most, more than one
 * table and both ways round seen */
static void test_deal(void)
{
    for (int k = 0; k < TIDE_BEACHES; k++) {
        unsigned ways = 0;
        uint8_t table[TIDE_TABLES + 1][TIDE_MAX + 1];
        int tables = 0;
        for (uint32_t seed = 0; seed < 600; seed++) {
            tide_beach b, again;
            tide_deal(&b, k, seed);
            tide_deal(&again, k, seed);
            int same = 1, pools = 0, pearls = 0, steps = 1;
            for (int c = 0; c < TIDE_CELLS; c++) {
                same &= b.h[c] == b.h[TIDE_CELLS - 1 - c] && b.v[c] == b.v[TIDE_CELLS - 1 - c];
                same &= b.h[c] >= 1 && b.h[c] <= TIDE_HIGH && (!b.v[c] || b.h[c] < TIDE_HIGH);
                pools += b.v[c] > 0;
                pearls += b.v[c];
            }
            for (int i = 0; i < b.turns; i++) steps &= b.tide[i + 1] - b.tide[i] <= 1 && b.tide[i] - b.tide[i + 1] <= 1;
            CHECK(!memcmp(&b, &again, sizeof b));
            CHECK(same && pools == 15 && pearls == 21);
            CHECK(steps && b.turns >= 20 && b.turns < TIDE_MAX && b.tide[b.turns] == 3 && b.tide[b.turns - 1] == 2);
            int t = 0;
            while (t < tables && memcmp(table[t], b.tide, sizeof b.tide)) t++;
            if (t == tables && tables <= TIDE_TABLES) memcpy(table[tables++], b.tide, sizeof b.tide);
            ways |= 1u << (5 * b.h[TIDE_AT(0, 2)] + b.h[TIDE_AT(1, 2)]);
        }
        CHECK(tables == TIDE_TABLES);           /* every table is dealt, the beach turned or not */
        CHECK((ways & (ways - 1)) != 0);
    }
}

static void test_slide(void)
{
    flat("0000000000");
    G.b.v[sq("b3")] = 1;
    G.b.v[sq("b5")] = 2;
    CHECK(!tide_script(&G, "b1c2") && !tide_script(&G, "b1b1") && !tide_script(&G, "a1a2") && !tide_script(&G, "b7b6"));
    CHECK(!tide_script(&G, "b1d1") && !tide_script(&G, "b1e1") && !tide_script(&G, "@a1") && !tide_script(&G, "-"));
    CHECK(!tide_script(&G, "b1b7"));            /* an enemy with the edge behind it */
    CHECK(!G.ply && tide_script(&G, "b1b4"));
    CHECK(tide_now(&G)->pool[sq("b3")] == 1 && !tide_now(&G)->pool[sq("b5")] && tide_now(&G)->side == 1);
    CHECK(tide_script(&G, "b7b5") && tide_now(&G)->pool[sq("b5")] == 2);
    CHECK(tide_script(&G, "d1d2") && tide_script(&G, "b5b4"));   /* shoved down, into the pool: its own colour */
    CHECK(tide_now(&G)->crab[sq("b4")] == 2 && tide_now(&G)->crab[sq("b3")] == 1 && tide_now(&G)->pool[sq("b3")] == 1);
    CHECK(tide_undo(&G) && tide_now(&G)->crab[sq("b4")] == 1 && tide_now(&G)->crab[sq("b5")] == 2);
    CHECK(tide_shove(&G.b, tide_now(&G), TIDE_MOVE(sq("b5"), sq("b4"))) == sq("b3"));
    /* two crabs in a row can't be shoved */
    CHECK(tide_script(&G, "d7d6 d2b2 f7f6 b2b3") && !tide_script(&G, "b5b4"));
}

static void test_flood(void)
{
    /* the level: 0 0 1 2 3 2 1 0 0 0 0; a low row across the middle, a pool in it */
    flat("0001232100000");
    for (int x = 0; x < TIDE_N; x++) G.b.h[TIDE_AT(x, 3)] = 1;
    G.b.v[sq("b4")] = 2;
    G.b.v[sq("f4")] = 2;
    CHECK(tide_change(&G.b, 0, sq("b4")) == 3 && tide_change(&G.b, 0, sq("b3")) == 5 &&
          tide_change(&G.b, 0, sq("b1")) == TIDE_NEVER);
    CHECK(tide_script(&G, "b1b4 f7f4") && tide_now(&G)->pearls[0] == 0);
    CHECK(tide_script(&G, "d1d3"));             /* the water comes over the row */
    const tide_pos *p = tide_now(&G);
    CHECK(p->pearls[0] == 2 && p->pearls[1] == 2 && p->sea[0] == 1 && p->sea[1] == 1);
    CHECK(!p->crab[sq("b4")] && !p->pool[sq("b4")] && !p->pool[sq("f4")]);
    CHECK(tide_change(&G.b, p->ply, sq("b4")) == 5);
    CHECK(!tide_script(&G, "d7d3") && !tide_script(&G, "d7d4"));   /* no way over the water */
    CHECK(!tide_script(&G, "@a1") && tide_script(&G, "@a7") && tide_now(&G)->sea[1] == 0);
    CHECK(tide_script(&G, "@g1"));              /* level 3: only the edges are dry */
    p = tide_now(&G);
    CHECK(p->crab[sq("g1")] == 1 && p->sea[0] == 1 && !p->crab[sq("d3")] && tide_level(&G.b, p->ply) == 3);
    /* a shove into the water */
    flat("1111111111");
    G.b.h[sq("d4")] = 1;
    CHECK(tide_script(&G, "b1b4 d7d6 b4c4 f7f4 f1f2"));
    CHECK(tide_shove(&G.b, &(tide_pos){.crab = {[24 - 1] = 1, [24 - 2] = 2}, .side = 1}, TIDE_MOVE(22, 23)) == TIDE_SEA);
    CHECK(tide_script(&G, "b7b4 f2f3 b4c4"));   /* shoved east into the water */
    CHECK(tide_now(&G)->sea[0] == 1 && tide_now(&G)->crab[sq("c4")] == 2 && !tide_now(&G)->crab[sq("d4")]);
}

/* who wins: the pearls, then the fewer crabs afloat */
static void test_lead(void)
{
    CHECK(tide_lead(&(tide_pos){.pearls = {5, 4}, .sea = {3, 0}}) == 0);
    CHECK(tide_lead(&(tide_pos){.pearls = {4, 5}, .sea = {0, 3}}) == 1);
    CHECK(tide_lead(&(tide_pos){.pearls = {5, 5}, .sea = {1, 2}}) == 0);
    CHECK(tide_lead(&(tide_pos){.pearls = {5, 5}, .sea = {2, 1}}) == 1);
    CHECK(tide_lead(&(tide_pos){.pearls = {5, 5}, .sea = {2, 2}}) == 2);
}

/* nothing to do: a pass */
static void test_pass(void)
{
    flat("3333");
    tide_pos *p = &G.pos[0];
    memset(p->crab, 0, sizeof p->crab);
    G.b.h[sq("d4")] = TIDE_HIGH;                /* the only crab, on a rock with the sea all round */
    p->crab[sq("d4")] = 1;
    p->crab[sq("a7")] = 2;
    int m[TIDE_MOVES];
    CHECK(tide_moves(&G.b, p, m) == 1 && m[0] == TIDE_PASS && tide_script(&G, "-") && G.ply == 1);
    CHECK(!tide_script(&G, "-") && tide_script(&G, "a7b7"));
}

/* whole random games: six crabs always, the pearls only grow, the notation gives the same game again */
static void test_games(void)
{
    uint32_t r = 12345;
    int longest = 0;
    for (int k = 0; k < 3000; k++) {
        static tide_game A;
        char text[TIDE_MAX * 6 + 1] = "", w[8];
        tide_new(&A, k % TIDE_BEACHES, (uint32_t)k);
        while (A.ply < A.b.turns) {
            int m[TIDE_MOVES], n = tide_moves(&A.b, tide_now(&A), m);
            if (n > longest) longest = n;
            r = r * 1103515245u + 12345u;
            int c = m[(r >> 8) % (uint32_t)n];
            tide_write(c, w);
            const char *s = w;
            if (n < 1 || n > TIDE_MOVES || tide_read(&s) != c || *s || !tide_play(&A, c)) { CHECK(0); return; }
            strcat(strcat(text, w), k & 1 ? " " : "");
            const tide_pos *p = tide_now(&A), *q = p - 1;
            int crabs[2] = {p->sea[0], p->sea[1]}, wet = 0;
            for (int i = 0; i < TIDE_CELLS; i++) {
                if (p->crab[i]) crabs[p->crab[i] - 1]++;
                wet += (p->crab[i] || p->pool[i]) && !tide_dry(&A.b, p->ply, i);
                wet += p->pool[i] && !A.b.v[i];
            }
            if (crabs[0] != TIDE_CRABS || crabs[1] != TIDE_CRABS || wet || p->pearls[0] < q->pearls[0] ||
                p->pearls[1] < q->pearls[1]) { CHECK(0); return; }
        }
        int m[TIDE_MOVES];
        CHECK(!tide_moves(&A.b, tide_now(&A), m) && !tide_play(&A, TIDE_PASS));
        tide_new(&G, k % TIDE_BEACHES, (uint32_t)k);
        CHECK(tide_script(&G, text) && !memcmp(&A, &G, sizeof A));
        while (tide_undo(&G)) {}
        CHECK(!tide_undo(&G) && tide_now(&G)->pearls[0] == 0);
    }
    printf("random games: %d moves to choose from at most\n", longest);
    CHECK(longest <= TIDE_MOVES);
    CHECK(!tide_script(&G, "z9") && !tide_script(&G, "a") && !tide_script(&G, "@") && !tide_script(&G, "a1h1"));
}

int main(void)
{
    test_deal();
    test_slide();
    test_flood();
    test_lead();
    test_pass();
    test_games();
    printf("tidepools: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
