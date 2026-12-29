/*
 * Cutlass and Choose: the rules' test (the sacks, what each kind is worth, the piles, the choice, the end and the level
 * score, what a seat knows, the notation; whole random games). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/fairshares.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static void test_sacks(void)
{
    for (int v = 0; v < FS_VARIANTS; v++) {
        fs_game g, h;
        int all = 0, n[FS_TYPES] = {0}, same = 1;
        for (int t = 0; t < FS_TYPES; t++) all += fs_counts(v)[t];
        CHECK(all > fs_rounds(v) * FS_SIX && all <= FS_SACK && fs_rounds(v) % 2 == 0 && fs_rounds(v) <= FS_ROUNDS);
        fs_new(&g, v, 11);
        fs_new(&h, v, 11);
        CHECK(!memcmp(&g, &h, sizeof g) && g.n == all && fs_turn(&g) == 0);
        for (int i = 0; i < g.n; i++) n[g.sack[i]]++;
        for (int t = 0; t < FS_TYPES; t++) same &= n[t] == fs_counts(v)[t];
        CHECK(same);
        fs_new(&h, v, 12);
        CHECK(memcmp(g.sack, h.sack, g.n));
    }
}

static void test_worth(void)
{
    uint8_t h[2][FS_TYPES] = {{0}};
    CHECK(fs_score(h, 0) == 0);
    h[0][FS_COIN] = 3, h[0][FS_BAR] = 2, h[0][FS_CROWN] = 1;
    CHECK(fs_worth(h, 0, FK_GOLD) == 23);
    static const int P[] = {0, 1, 4, 9, 16, 25, 36, 49};
    for (int i = 0; i < 8; i++) {
        h[0][FS_PEARL] = (uint8_t)i;
        CHECK(fs_worth(h, 0, FK_PEARLS) == P[i]);
        h[0][FS_SKULL] = (uint8_t)i;
        CHECK(fs_worth(h, 0, FK_SKULLS) == (i % 2 ? -6 : 0));
    }
    h[0][FS_MAPL] = 3;
    CHECK(fs_worth(h, 0, FK_MAPS) == 0);
    h[0][FS_MAPR] = 2;
    CHECK(fs_worth(h, 0, FK_MAPS) == 16);
    static const int M[][4] = {{1, 0, 0, 1}, {2, 0, 0, 2}, {1, 0, 1, 3}, {1, 1, 1, 10}, {2, 1, 1, 11}, {2, 2, 1, 13}, {3, 2, 0, 7}, {4, 4, 4, 40}};
    for (int i = 0; i < 8; i++) {
        h[0][FS_SUN] = (uint8_t)M[i][0], h[0][FS_MOON] = (uint8_t)M[i][1], h[0][FS_STAR] = (uint8_t)M[i][2];
        CHECK(fs_worth(h, 0, FK_MEDALS) == M[i][3]);
    }
    h[0][FS_PARROT] = 1;
    CHECK(fs_worth(h, 0, FK_PARROTS) == 7 && fs_worth(h, 1, FK_PARROTS) == 0);
    h[1][FS_PARROT] = 1;
    CHECK(fs_worth(h, 0, FK_PARROTS) == 0 && fs_worth(h, 1, FK_PARROTS) == 0);
}

static void set_six(fs_game *g, int round, int a, int b, int c, int d, int e, int f)
{
    const int t[FS_SIX] = {a, b, c, d, e, f};
    for (int i = 0; i < FS_SIX; i++) g->sack[round * FS_SIX + i] = (uint8_t)t[i];
}

static void test_round(void)
{
    fs_game g;
    char w[16];
    fs_new(&g, FS_SHORT, 1);
    set_six(&g, 0, FS_COIN, FS_BAR, FS_PEARL, FS_PEARL, FS_SKULL, FS_CROWN);
    CHECK(!fs_cut(&g, 0) && !fs_cut(&g, FS_ALL) && !fs_pick(&g, 0));
    CHECK(!fs_script(&g, "a111111") && !fs_script(&g, "b111112") && !fs_script(&g, "a11112") && !fs_script(&g, "a1"));
    CHECK(fs_script(&g, "a221112") && g.cut && fs_turn(&g) == 1 && fs_divider(&g) == 0);
    CHECK(!fs_script(&g, "a1") && !fs_script(&g, "b3") && !fs_script(&g, "b221112"));
    CHECK(fs_script(&g, "b1") && !g.cut && g.round == 1 && fs_turn(&g) == 1);
    CHECK(g.has[1][FS_PEARL] == 2 && g.has[1][FS_SKULL] == 1 && g.has[0][FS_CROWN] == 1 && g.has[0][FS_BAR] == 1);
    CHECK(fs_score(g.has, 0) == 15 && fs_score(g.has, 1) == -2);
    CHECK(fs_moves(&g) == 2);
    fs_write(&g, 0, w);
    CHECK(!strcmp(w, "a221112"));
    fs_write(&g, 1, w);
    CHECK(!strcmp(w, "b1"));
    /* the last share makes it level: whoever divided first */
    for (int r = 0; r < 4; r++) set_six(&g, r, FS_COIN, FS_COIN, FS_BAR, FS_BAR, FS_PEARL, FS_PEARL);
    memset(g.has, 0, sizeof g.has);
    CHECK(fs_script(&g, "b121212 a1 a121212 b1 b121212 a1") && g.over == 1 && fs_turn(&g) < 0);
    CHECK(fs_score(g.has, 0) == fs_score(g.has, 1) && !fs_script(&g, "a121212"));
}

static void test_view(void)
{
    fs_game g, v;
    uint8_t left[FS_TYPES];
    fs_new(&g, FS_USUAL, 3);
    fs_view(&g, 0, &v);
    CHECK(v.sack[5] == g.sack[5] && v.sack[6] == FS_BOX && v.sack[g.n - 1] == FS_BOX);
    fs_view(&g, 1, &v);
    CHECK(v.sack[5] == FS_BOX && v.sack[4] == g.sack[4]);
    fs_unseen(&v, left);
    int n = 0;
    for (int t = 0; t < FS_TYPES; t++) n += left[t];
    CHECK(n == g.n - 5);
    fs_script(&g, "a112212");
    fs_view(&g, 1, &v);
    CHECK(v.sack[5] == FS_BOX && v.piles == g.piles);
    fs_script(&g, "b1");
    fs_view(&g, 0, &v);
    CHECK(v.sack[5] == g.sack[5] && v.sack[11] == FS_BOX);
    fs_view(&g, 1, &v);
    CHECK(v.sack[11] == g.sack[11] && v.sack[12] == FS_BOX);
}

static unsigned seed = 7;
static int rnd(int n) { seed = seed * 1664525u + 1013904223u; return (int)((seed >> 12) % (unsigned)n); }

static void test_random(void)                   /* whole games: nothing lost, the same again from the notation */
{
    int won[3] = {0}, bad = 0;
    for (int k = 0; k < 6000; k++) {
        fs_game g, h;
        char all[FS_ROUNDS * 11 + 1] = "", w[16];
        fs_new(&g, k % FS_VARIANTS, (uint32_t)k);
        while (!g.over) {
            if (g.cut) bad += !fs_pick(&g, rnd(2));
            else bad += !fs_cut(&g, 1 + rnd(FS_ALL - 1));
            int n = 0;
            for (int t = 0; t < FS_TYPES; t++) n += g.has[0][t] + g.has[1][t];
            bad += n != g.round * FS_SIX;
        }
        for (int i = 0; i < fs_moves(&g); i++) fs_write(&g, i, w), strcat(strcat(all, w), " ");
        fs_new(&h, k % FS_VARIANTS, (uint32_t)k);
        bad += !fs_script(&h, all) || memcmp(&h, &g, sizeof g) || g.round != g.rounds;
        bad += (g.over == 1) != (fs_score(g.has, 0) >= fs_score(g.has, 1));
        won[g.over]++;
    }
    CHECK(!bad);
    printf("random games: %d and %d won\n", won[1], won[2]);
}

int main(void)
{
    test_sacks();
    test_worth();
    test_round();
    test_view();
    test_random();
    printf("fairshares: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
