/*
 * Smuggler's Night: the rules' test (the bays, the light and its shadows, the rows, the wakes and the crates seen a
 * round late, the patrol boat, the nights' ends and the winner, what the keeper's view hides, the notation,
 * whole random games). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/smugglers.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static smg_game G;
static int at(const char *s) { return smg_read(&G.bay, s, (int)strlen(s)); }
static int play(const char *s) { return smg_script(&G, s); }

/* the bays: one sea, each cove within reach, no rock in the entry row, the light falling on whole eighths */
static void test_bays(void)
{
    for (int v = 0; v < SM_VARIANTS; v++) {
        smg_new(&G, v);
        const smg_bay *b = &G.bay;
        int joined = 1, lit[8] = {0}, dark = 0;
        for (int c = 0; c < b->n; c++) {
            if (b->kind[c] != SM_SEA) { CHECK(b->way[c] == 255); continue; }
            joined &= b->dist[b->patrol][c] < 99;
            if (b->way[c] < 8) lit[b->way[c]]++;
            else dark++;
        }
        CHECK(joined);
        CHECK(b->coves >= 5 && b->coves <= SM_COVES && b->rounds <= SM_ROUNDS && b->n <= SM_BEAM);
        for (int i = 0; i < 8; i++) CHECK(lit[i] >= 3);
        CHECK(dark >= 3 && dark < b->n / 4);
        for (int x = 0; x < b->w; x++) CHECK(b->kind[x] == SM_SEA && !smg_near(b, b->patrol, x));
        CHECK(b->kind[b->light] == SM_LIGHT);
    }
}

/* the light: straight ways, a rock's shadow */
static void test_light(void)
{
    smg_new(&G, 0);                              /* the lighthouse on d5, a rock on d3 */
    CHECK(G.bay.light == 4 * 7 + 3);
    CHECK(G.bay.way[at("d4")] == 0 && G.bay.way[at("d2")] == 255 && G.bay.way[at("d1")] == 255);
    CHECK(G.bay.way[at("c4")] == 7 && G.bay.way[at("e6")] == 3 && G.bay.way[at("b5")] == 6 && G.bay.way[at("d8")] == 4);
}

static void test_rows(void)
{
    smg_new(&G, 0);
    CHECK(!play("a2") && !play("N") && G.n == 0);   /* it comes in on the top row; the smuggler first */
    CHECK(play("b1") && G.pos.phase == SM_KEEP && smg_side(&G.pos) == 1);
    CHECK(!play("N") && !play("SE") && play("NE"));  /* the beam: it must move, two eighths at most */
    CHECK(!play("b4") && !play("d2"));               /* two squares at most */
    CHECK(play("b3") && G.pos.log[1].fast && smg_wake(&G.pos) == -1);   /* a wake, not yet seen */
    CHECK(play("d8") && smg_wake(&G.pos) == -1);
    CHECK(play("a3") && G.pos.log[2].cove == 0 && G.pos.crates[0] == 1);   /* a crate ashore */
    CHECK(smg_wake(&G.pos) == at("b1"));
    smg_pos v;
    smg_view(&G.pos, 1, &v);                          /* the keeper: the foam, but neither the crate nor the boat */
    CHECK(v.boat == -1 && v.crates[0] == 0 && v.landed == 0 && v.last[0] == 0 && v.log[2].cove == -1);
    CHECK(v.log[1].fast && v.log[1].from == at("b1") && v.log[1].to == -1 && v.log[0].to == -1);
    smg_view(&G.pos, 0, &v);
    CHECK(!memcmp(&v, &G.pos, sizeof v));            /* the smuggler: all of it */
    CHECK(play("d8 a3"));
    smg_view(&G.pos, 1, &v);
    CHECK(v.crates[0] == 1 && v.landed == 1 && v.log[2].cove == 0 && smg_wake(&G.pos) == -1);
    CHECK(G.pos.crates[0] == 1);                     /* a cove takes one crate */
}

/* seen at rest, seen on its way, the patrol boat's two squares then; caught */
static void test_seen(void)
{
    smg_new(&G, 0);
    CHECK(play("b1 NW") && G.pos.log[0].seen2 == at("b1"));   /* the light finds it */
    CHECK(play("b2") && G.pos.log[1].seen == at("b2") && smg_reach(&G.pos) == SM_CHASE);
    CHECK(play("d6 b3"));                            /* two squares, the boat in sight */
    CHECK(!play("d7") || G.pos.patrol == at("d7"));
    smg_new(&G, 0);
    play("a1 d8 a2");
    CHECK(smg_reach(&G.pos) == SM_SAIL && !play("d6") && !play("c6"));
    /* the lantern: no row there, a boat in it is caught */
    smg_new(&G, 0);
    CHECK(play("a1 c8 a3 b8 a5 b8") == 0);           /* (a5 is land) */
    smg_new(&G, 0);
    CHECK(play("a1 c8 b2 b8 b4 b7 b6") == 0);        /* b6: beside the patrol boat */
    CHECK(play("b5 b6") && G.pos.caught[0] && G.pos.phase == SM_DAWN && G.pos.log[3].seen2 == at("b5"));
    CHECK(smg_side(&G.pos) == 1 && !play("a1") && play("go") && G.pos.night == 1 && G.pos.phase == SM_ENTER);
    CHECK(smg_side(&G.pos) == 1 && G.pos.round == 0 && G.pos.beam == G.bay.beam && G.pos.patrol == G.bay.patrol);
}

static void test_glimpse(void)
{
    smg_new(&G, 0);                              /* the light on NW: b3, c4, a2... ; from c2 to c... */
    const smg_bay *b = &G.bay;
    int found = 0, hidden = 0;
    for (int beam = 0; beam < 8; beam++)
        for (int a = 0; a < b->n; a++)
            for (int c = 0; c < b->n; c++) {
                int g;
                if (b->kind[a] != SM_SEA || b->kind[c] != SM_SEA || b->dist[a][c] != 2) continue;
                if (smg_can_row(b, beam, b->patrol, a, c, &g) != 2) continue;
                if (g >= 0) { found++; CHECK(smg_lit(b, beam, g) && b->dist[a][g] == 1 && b->dist[g][c] == 1); }
                else hidden++;
            }
    CHECK(found > 50 && hidden > 500);
}

/* the ends: dawn after the rounds, the second smuggler ahead, the earlier crate, the same round, a draw */
static void test_ends(void)
{
    smg_new(&G, 0);
    play("a1");
    while (G.pos.phase != SM_DAWN) if (!play(G.pos.phase == SM_KEEP ? "d8" : "a1")) break;
    CHECK(G.pos.round == G.bay.rounds && !G.pos.caught[0] && G.pos.crates[0] == 0);
    smg_game none = G;
    CHECK(play("go a1 d8 a3") && G.pos.phase == SM_OVER && G.pos.over == 2);   /* one crate is enough */
    G = none;
    play("go a1");
    while (G.pos.phase != SM_OVER) if (!play(G.pos.phase == SM_KEEP ? "d8" : "a1")) break;
    CHECK(G.pos.over == 3);                     /* nothing ashore: a draw */
    smg_new(&G, 0);
    play("a1 d8 a1 d8 a3 d8");                  /* one crate in round 3 */
    while (G.pos.phase != SM_DAWN) if (!play(G.pos.phase == SM_KEEP ? "d8" : "a3")) break;
    CHECK(G.pos.crates[0] == 1 && G.pos.last[0] == 3);
    smg_game one = G;
    CHECK(play("go a1 d8 a3") && G.pos.over == 2);   /* as many, sooner */
    G = one;
    play("go a1 d8 a1 d8 a3 d8");
    CHECK(G.pos.phase == SM_ROW);               /* as many, as soon: not ahead yet */
    while (G.pos.phase != SM_OVER) if (!play(G.pos.phase == SM_KEEP ? "d8" : "a3")) break;
    CHECK(G.pos.over == 1);                     /* the second had to do better */
    G = one;
    play("go a1 d8 a1 d8 a1 d8 a3 d8");
    while (G.pos.phase != SM_OVER) if (!play(G.pos.phase == SM_KEEP ? "d8" : "a3")) break;
    CHECK(G.pos.over == 1);                     /* later */
}

/* random games: they end, each move in the notation and back, the script of the moves */
static void test_games(void)
{
    unsigned seed = 7;
    int ends[4] = {0};
    for (int k = 0; k < 600; k++) {
        char text[SM_MAX_MOVES * 4 + 1] = "";
        smg_new(&G, k % SM_VARIANTS);
        while (G.pos.phase != SM_OVER) {
            uint8_t m[SM_MOVES];
            int n = smg_moves(&G.bay, &G.pos, m);
            if (!n) { CHECK(!"no move"); return; }
            seed = seed * 1103515245u + 12345;
            int mv = m[(seed >> 16) % (unsigned)n];
            char w[4];
            smg_write(&G.bay, mv, w);
            if (smg_read(&G.bay, w, (int)strlen(w)) != mv) { CHECK(!"notation"); return; }
            CHECK(smg_play(&G, mv));
            strcat(strcat(text, w), " ");
            if (G.pos.phase == SM_KEEP && smg_near(&G.bay, G.pos.patrol, G.pos.boat)) CHECK(!"in the lantern");
        }
        ends[G.pos.over]++;
        smg_game end = G;
        smg_new(&G, k % SM_VARIANTS);
        CHECK(smg_script(&G, text) && !memcmp(&G.pos, &end.pos, sizeof G.pos));
        CHECK(!play("a1") && !play("go"));
    }
    CHECK(ends[1] > 100 && ends[2] > 100);
    smg_new(&G, 2);                              /* two figures */
    CHECK(at("a10") == 9 * 9 && at("i11") == 10 * 9 + 8 && at("j1") < 0 && at("a12") < 0 && at("") < 0 && at("NN") < 0);
}

int main(void)
{
    test_bays();
    test_light();
    test_rows();
    test_seen();
    test_glimpse();
    test_ends();
    test_games();
    printf("smugglers: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
