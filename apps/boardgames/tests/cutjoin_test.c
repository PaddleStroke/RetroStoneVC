/*
 * Cut and Join: the rules' test (the maps, the shortest way and the fewest cuts against a plain search, where a goat can
 * walk, planks and cuts and the time they take, a round won both ways, whole random matches, the notation). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "games/cutjoin.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static cj_game G;
static uint32_t dice = 7;
static int roll(int n)
{
    dice = dice * 1664525u + 1013904223u;
    return (int)((dice >> 8) % (uint32_t)n);
}

/* a small map by hand: nodes, then pairs of them */
static void map_of(cj_map *m, int nodes, const char *pairs)
{
    memset(m, 0, sizeof *m);
    m->nodes = (uint8_t)nodes;
    for (; pairs[0] && pairs[1]; pairs += pairs[2] ? 3 : 2) {
        m->a[m->ropes] = (uint8_t)(pairs[0] - '0');
        m->b[m->ropes++] = (uint8_t)(pairs[1] - '0');
    }
}

static int64_t cross(int ax, int ay, int bx, int by, int x, int y) { return (int64_t)(bx - ax) * (y - ay) - (int64_t)(by - ay) * (x - ax); }

static int meet(const cj_map *m, int r, int s)  /* two ropes crossing, not where they are tied together */
{
    int64_t a = cross(m->px[r][0], m->py[r][0], m->px[r][1], m->py[r][1], m->px[s][0], m->py[s][0]);
    int64_t b = cross(m->px[r][0], m->py[r][0], m->px[r][1], m->py[r][1], m->px[s][1], m->py[s][1]);
    int64_t c = cross(m->px[s][0], m->py[s][0], m->px[s][1], m->py[s][1], m->px[r][0], m->py[r][0]);
    int64_t d = cross(m->px[s][0], m->py[s][0], m->px[s][1], m->py[s][1], m->px[r][1], m->py[r][1]);
    return ((a > 0 && b < 0) || (a < 0 && b > 0)) && ((c > 0 && d < 0) || (c < 0 && d > 0));
}

/* every map: the same for the same seed, four ropes to cross, three or four cuts to be stranded, no rope over another */
static void test_maps(void)
{
    for (int size = 0; size < CJ_SIZES; size++) {
        int least = 99, most = 0, n = 200;
        clock_t sum = 0, worst = 0;
        for (int seed = 0; seed < n; seed++) {
            static cj_map m, again;
            uint8_t rope[CJ_ROPES] = {0};
            clock_t t = clock();
            cj_deal(&m, size, (uint32_t)seed);
            t = clock() - t;
            sum += t;
            if (t > worst) worst = t;
            cj_deal(&again, size, (uint32_t)seed);
            CHECK(!memcmp(&m, &again, sizeof m));
            CHECK(m.ropes >= 14 && m.ropes <= CJ_ROPES && m.nodes >= 8 && m.nodes <= CJ_NODES);
            CHECK(cj_need(&m, rope, NULL) == 4);
            CHECK(cj_cuts(&m, rope) >= (size ? 4 : 3) && cj_cuts(&m, rope) < CJ_FAR);
            if (m.ropes < least) least = m.ropes;
            if (m.ropes > most) most = m.ropes;
            for (int r = 0; r < m.ropes; r++) {
                CHECK(m.a[r] < m.nodes && m.b[r] < m.nodes && m.a[r] != m.b[r]);
                for (int i = 0; i < 2; i++)
                    CHECK(m.px[r][i] >= 0 && m.px[r][i] <= CJ_W && m.py[r][i] >= CJ_BANK && m.py[r][i] <= CJ_LEA);
                for (int s = 0; s < r; s++) CHECK(!meet(&m, r, s));
            }
        }
        printf("size %d: %d..%d ropes; made in %.2f ms, %.2f at most\n", size, least, most,
               1000.0 * (double)sum / CLOCKS_PER_SEC / n, 1000.0 * (double)worst / CLOCKS_PER_SEC);
    }
}

/* cj_need and cj_cuts against every choice of ropes, on small maps with planks and cuts at random */
static void test_ways(void)
{
    static const char *const MAP[] = {"02 23 31 04 45 51 24 35", "02 03 23 21 31", "02 24 41 03 35 51 25 34 23"};
    for (int k = 0; k < 600; k++) {
        cj_map m;
        uint8_t rope[CJ_ROPES] = {0};
        map_of(&m, 6, MAP[k % 3]);
        for (int r = 0; r < m.ropes; r++) rope[r] = (uint8_t)(roll(5) ? CJ_BARE : 1 + roll(2));
        int need = CJ_FAR, cuts = CJ_FAR;
        for (int set = 0; set < 1 << m.ropes; set++) {
            uint8_t built[CJ_ROPES], cut[CJ_ROPES];
            int n = 0, bad = 0;
            for (int r = 0; r < m.ropes; r++) {
                int in = set >> r & 1;
                bad |= in && rope[r] != CJ_BARE;
                n += in;
                built[r] = in ? CJ_PLANKS : rope[r];
                cut[r] = in ? CJ_GONE : rope[r] == CJ_BARE ? CJ_PLANKS : rope[r];
            }
            if (bad) continue;
            if (cj_walk(&m, built) >> 1 & 1 && n < need) need = n;
            if (!(cj_walk(&m, cut) >> 1 & 1) && n < cuts) cuts = n;
        }
        CHECK(cj_need(&m, rope, NULL) == need);
        CHECK(cj_cuts(&m, rope) == (need == CJ_FAR ? 0 : cuts));
    }
}

static void test_moves(void)
{
    cj_new(&G, 0, 1);
    map_of(&G.m, 4, "02 23 31 03 21");           /* the ropes 0..4 */
    CHECK(cj_can(&G.p, &G.m, 0, 0) && cj_can(&G.p, &G.m, 0, 3) && !cj_can(&G.p, &G.m, 0, 1));   /* planks: from the cliff on */
    CHECK(cj_can(&G.p, &G.m, 0, 1 | CJ_CUT) && !cj_can(&G.p, &G.m, 0, 5) && !cj_can(&G.p, &G.m, 0, -1));
    CHECK(cj_play(&G, 0, 0) && G.p.rope[0][0] == CJ_PLANKS && G.p.rope[1][0] == CJ_BARE);
    CHECK(G.p.rest[0] == CJ_WALK && !G.p.rest[1]);
    CHECK(!cj_play(&G, 0, 4));                  /* out of breath; the other is not */
    CHECK(!cj_play(&G, 1, 0 | CJ_CUT));         /* planks can't be cut */
    CHECK(cj_play(&G, 1, 4 | CJ_CUT) && G.p.rope[0][4] == CJ_GONE && G.p.rest[1] == CJ_SNIP);
    cj_time(&G, CJ_WALK - 1);
    CHECK(!cj_play(&G, 0, 1));
    cj_time(&G, 1);
    CHECK(!cj_can(&G.p, &G.m, 0, 4) && cj_can(&G.p, &G.m, 0, 1));
    CHECK(cj_play(&G, 0, 1) && !cj_can(&G.p, &G.m, 0, 3));   /* (it leads nowhere new) */
    cj_time(&G, CJ_WALK);
    CHECK(!cj_next(&G) && cj_play(&G, 0, 2));
    CHECK(G.p.done == 1 && !G.p.stuck && G.p.won[0] == 1 && cj_result(&G.p) < 0);
    CHECK(!cj_can(&G.p, &G.m, 1, 0) && cj_next(&G) && G.p.round == 1 && !G.p.done && !G.p.rest[0] && !cj_next(&G));
    map_of(&G.m, 3, "02 21");                    /* and stranded */
    CHECK(cj_play(&G, 1, 1 | CJ_CUT) && G.p.done == 2 && G.p.stuck && G.p.won[1] == 1);
}

/* whole matches at random: every round is won by one of the two, the notation gives them back */
static void test_matches(void)
{
    int won[2] = {0}, stuck = 0, rounds = 0, most = 0;
    for (int k = 0; k < 300; k++) {
        cj_new(&G, k % CJ_SIZES, (uint32_t)k);
        while (cj_result(&G.p) < 0) {
            int list[4 * CJ_ROPES], n = 0, who = roll(2);
            cj_next(&G);
            for (int m = 0; m < 2 * CJ_CUT; m++)
                if (cj_can(&G.p, &G.m, who, m)) list[n++] = m;
            CHECK(n > 0);                       /* never a goat with nothing to do */
            if (!n) return;
            cj_time(&G, G.p.rest[who]);
            CHECK(cj_play(&G, who, list[roll(n)]));
            CHECK(!G.p.done == (cj_need(&G.m, G.p.rope[0], NULL) % CJ_FAR && cj_need(&G.m, G.p.rope[1], NULL) % CJ_FAR));
            stuck += G.p.done && G.p.stuck;
        }
        CHECK(G.p.won[cj_result(&G.p)] == CJ_ROUNDS && G.p.won[!cj_result(&G.p)] < CJ_ROUNDS);
        won[cj_result(&G.p)]++;
        rounds += G.p.round + 1;
        if (G.n > most) most = G.n;
        static cj_game again;
        static char s[8192], t[8192];
        int l = cj_write(&G, s, sizeof s);
        CHECK(l > 0 && l == (int)strlen(s) && l < 4096);
        cj_new(&again, k % CJ_SIZES, 999);
        CHECK(cj_script(&again, s) && cj_write(&again, t, sizeof t) == l && !strcmp(s, t));
        CHECK(!memcmp(again.p.rope, G.p.rope, sizeof G.p.rope) && !memcmp(again.p.won, G.p.won, 2));
    }
    CHECK(most <= CJ_MAX);
    printf("300 random matches: %d and %d won, %d of %d rounds by cutting, %d moves at most\n", won[0], won[1], stuck, rounds, most);
}

static void test_words(void)
{
    static const char *const BAD[] = {"a", "a0", "c1", "a99", "a1y", "1", "a1 b1x b1x", "s", "a1 s5", "a-1", "x"};
    int who;
    const char *s = " b12x a3";
    CHECK(cj_read(&s, &who) == (11 | CJ_CUT) && who == 1 && cj_read(&s, &who) == 2 && who == 0 && !*s);
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        cj_new(&G, 0, 3);
        CHECK(!cj_script(&G, BAD[i]));
    }
    cj_new(&G, 0, 3);
    CHECK(cj_script(&G, "") && cj_script(&G, "s4 ") && G.seed == 4 && !G.n);
    char few[4];
    CHECK(!cj_write(&(cj_game){.seed = 123456}, few, sizeof few));
}

int main(void)
{
    test_maps();
    test_ways();
    test_moves();
    test_matches();
    test_words();
    printf("%d checks, %d failed\n", checks, failed);
    return failed != 0;
}
