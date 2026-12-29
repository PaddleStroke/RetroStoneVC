/*
 * Attic Auction: the rules' test (the deal, the bids, who takes a lot, ties that carry over or cancel out, the last
 * card, the early end, whose turn, what a seat knows, the notation; whole random games from seeds). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "cards.h"
#include "games/goofspiel.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static gf_game G, H;
static gf_pos *P = &G.pos;

/* a game whose lots come in this order */
static void deal(int variant, int players, const uint8_t *order)
{
    gf_new(&G, variant, players, 1);
    P->left |= (uint16_t)(1u << P->lot);
    memcpy(P->order, order, P->n);
    P->lot = P->order[0];
    P->left &= (uint16_t)~(1u << P->lot);
}

static void test_new(void)
{
    for (int v = 0; v < GF_VARIANTS; v++)
        for (int k = 2; k <= 4; k++) {
            gf_new(&G, v, k, 42);
            gf_new(&H, v, k, 42);
            CHECK(!memcmp(&G, &H, sizeof G));
            CHECK(P->n == (v == GF_SHORT ? 7 : 13) && P->players == k && !P->over && P->round == 0);
            unsigned seen = 0, all = (1u << (P->n + 1)) - 2;
            for (int i = 0; i < P->n; i++) seen |= 1u << P->order[i];
            CHECK(seen == all && P->lot == P->order[0] && P->left == (all & ~(1u << P->lot)));
            for (int q = 0; q < k; q++) CHECK(P->hand[q] == all);
        }
    int first[14] = {0};                        /* every lot comes first about as often */
    for (uint32_t s = 0; s < 13000; s++) gf_new(&H, GF_FULL, 2, s), first[H.pos.lot]++;
    for (int v = 1; v <= 13; v++) CHECK(first[v] > 800 && first[v] < 1200);
}

static void test_taker(void)
{
    unsigned t;
    CHECK(gf_taker(GF_FULL, 2, (uint8_t[]){3, 9}, &t) == 1 && !t);
    CHECK(gf_taker(GF_FULL, 2, (uint8_t[]){9, 9}, &t) == GF_NOBODY && t == 3);
    CHECK(gf_taker(GF_FULL, 3, (uint8_t[]){9, 4, 9}, &t) == GF_NOBODY && t == 5);
    CHECK(gf_taker(GF_FULL, 3, (uint8_t[]){4, 4, 9}, &t) == 2 && !t);
    CHECK(gf_taker(GF_CANCEL, 2, (uint8_t[]){9, 9}, &t) == GF_NOBODY && t == 3);
    CHECK(gf_taker(GF_CANCEL, 3, (uint8_t[]){9, 4, 9}, &t) == 1 && t == 5);
    CHECK(gf_taker(GF_CANCEL, 4, (uint8_t[]){9, 4, 9, 4}, &t) == GF_NOBODY && t == 15);
    CHECK(gf_taker(GF_CANCEL, 4, (uint8_t[]){9, 9, 9, 1}, &t) == 3 && t == 7);
}

static void test_play(void)
{
    static const uint8_t order[13] = {5, 13, 2, 1, 3, 4, 6, 7, 8, 9, 10, 11, 12};
    deal(GF_FULL, 2, order);
    CHECK(gf_turn(P, 0) == 0 && gf_legal(P, 1, 7) && !gf_legal(P, 0, 0) && !gf_legal(P, 0, 14) && !gf_legal(P, 2, 3));
    CHECK(gf_script(&G, "a7") && P->round == 0 && gf_turn(P, 0) == 1 && !gf_legal(P, 0, 8) && !(P->hand[0] >> 7 & 1));
    CHECK(gf_script(&G, "b7") && P->round == 1 && P->carry == 5 && P->carried == 1 && P->log[0].stays);
    CHECK(P->score[0] + P->score[1] == 0 && P->log[0].tied == 3 && P->log[0].winner == GF_NOBODY && P->lot == 13);
    CHECK(gf_turn(P, 0) == 1);                  /* whoever bid last bids first: one pass of the device a lot */
    CHECK(!gf_script(&G, "b7"));                /* spent */
    CHECK(gf_script(&G, "b1 a2") && P->score[0] == 18 && P->carry == 0 && P->log[1].stake == 18 && P->log[1].carried == 1);
    CHECK(gf_turn(P, 0) == 0 && gf_hand_at(P, 0, 1) == (0x3ffe & ~(1u << 7)) && gf_hand_at(P, 0, 2) == P->hand[0]);
    /* cancel: the tied lot is gone */
    deal(GF_CANCEL, 2, order);
    CHECK(gf_script(&G, "a7 b7") && P->carry == 0 && !P->log[0].stays && P->score[0] + P->score[1] == 0);
    /* three players: the order goes round from the last one */
    deal(GF_CANCEL, 3, order);
    CHECK(gf_script(&G, "a13 b13 c1") && P->score[2] == 5 && P->log[0].tied == 3);
    CHECK(gf_turn(P, 0) == 2 && gf_script(&G, "c2") && gf_turn(P, 0) == 0 && gf_script(&G, "a3") && gf_turn(P, 0) == 1);
    CHECK(gf_script(&G, "b4") && gf_turn(P, 0) == 1);
    /* the bots: people first in the turn, a bot when none is left */
    deal(GF_FULL, 3, order);
    CHECK(gf_turn(P, 1) == 1 && gf_bot_turn(P, 1) == 0 && gf_bot_turn(P, 0) == -1);
    CHECK(gf_script(&G, "b3 c4") && gf_turn(P, 1) == 0);
    CHECK(gf_script(&G, "a1") && gf_turn(P, 1) == 2);
}

static void test_end(void)
{
    static const uint8_t up[7] = {1, 2, 3, 4, 5, 6, 7}, down[7] = {7, 6, 5, 4, 3, 2, 1};
    /* 21 of 28 can't be caught; the last card goes by itself; what is still tied at the end is gone */
    deal(GF_SHORT, 2, up);
    CHECK(gf_script(&G, "a1 b1 b2 a2 a3 b3 b4 a4 a5 b5") && P->round == 5 && P->carry == 15 && !P->over);
    CHECK(gf_script(&G, "b7 a6") && P->over && P->round == 6 && P->score[0] == 0 && P->score[1] == 21);
    deal(GF_SHORT, 2, up);
    CHECK(gf_script(&G, "a1 b2 b1 a2 a3 b4 b3 a4 a5 b6 a7") && !P->over && gf_script(&G, "b5") && P->over);
    CHECK(P->round == 7 && P->log[6].bid[0] == 6 && P->log[6].bid[1] == 7 && P->score[0] == 12 && P->score[1] == 16);
    CHECK(gf_winners(P) == 2 && gf_turn(P, 0) == -1 && !gf_legal(P, 0, 1));
    deal(GF_SHORT, 2, up);
    CHECK(gf_script(&G, "a1 b1 b2 a2 a3 b3 b4 a4 a5 b5 b6 a6") && P->over && P->score[0] == 0 && !P->log[6].stays);
    CHECK(gf_winners(P) == 3);
    /* 28 points: 15 can't be caught */
    deal(GF_SHORT, 2, down);
    CHECK(gf_script(&G, "a7 b1 b2 a6") && !P->over && gf_script(&G, "a5 b3") && P->over && P->round == 3);
    CHECK(P->score[0] == 18 && gf_winners(P) == 1);
}

static void test_view(void)
{
    gf_pos v, w;
    gf_new(&G, GF_FULL, 3, 9);
    gf_script(&G, "# # # #");
    gf_new(&H, GF_FULL, 3, 9);
    gf_script(&H, "# # #");
    CHECK(P->bid[2] && !P->bid[0]);
    gf_view(P, 1, &v);
    gf_view(&H.pos, 1, &w);
    CHECK(!memcmp(&v, &w, sizeof v));           /* a bid face down tells nothing */
    CHECK(!v.order[5] && !v.bid[2] && v.hand[2] == gf_hand_at(P, 2, 1));
    gf_view(P, 2, &v);
    CHECK(v.bid[2] == P->bid[2] && v.hand[2] == P->hand[2]);
}

static void test_script(void)
{
    gf_new(&G, GF_FULL, 2, 5);
    CHECK(!gf_script(&G, "a0") && !gf_script(&G, "c1") && !gf_script(&G, "a14") && !gf_script(&G, "a") &&
          !gf_script(&G, "a7x") && !gf_script(&G, "7") && G.n == 0);
    CHECK(gf_script(&G, " a10  b3 ") && G.n == 2);
    CHECK(gf_script(&G, "# # # # # # # # # # # # # # # # # # # # # # # # # # # #") && P->over);
}

static void test_games(void)
{
    uint32_t s = 77;
    int ends = 0, early = 0, carried = 0;
    for (int g = 0; g < 6000; g++) {
        int v = g % 3, k = 2 + g / 3 % 3;
        gf_new(&G, v, k, (uint32_t)g);
        while (!P->over) {
            int q = gf_turn(P, 0), c = 1 + (int)(cards_rand(&s) % 13);
            if (gf_legal(P, q, c)) CHECK(gf_play(&G, q, c));
        }
        int total = 0, lost = 0, gone = 0;
        for (int q = 0; q < k; q++) total += P->score[q];
        for (int r = 0; r < P->round; r++) {
            gf_round *l = &P->log[r];
            if (l->winner == GF_NOBODY && !l->stays) lost += l->stake;
            gone += l->lot;
            carried += l->carried > 0;
            CHECK(!l->stays || v != GF_CANCEL);
        }
        CHECK(total + lost + P->carry == gone && gf_winners(P));
        ends += P->round == P->n, early += P->round < P->n;
        /* the bids kept play the same game again */
        gf_new(&H, v, k, (uint32_t)g);
        for (int i = 0; i < G.n; i++) CHECK(gf_play(&H, G.act[i] >> 4, G.act[i] & 15));
        CHECK(!memcmp(&G, &H, sizeof G));
    }
    CHECK(ends > 500 && early > 500 && carried > 500);
}

int main(void)
{
    test_new();
    test_taker();
    test_play();
    test_end();
    test_view();
    test_script();
    test_games();
    printf("goofspiel: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
