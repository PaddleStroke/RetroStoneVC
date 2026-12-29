/*
 * Crooked Sky: the rules' test. The numbers (the sine against known values, a flight's checksum: the same on every
 * device), the half turn (both players have exactly the same problem), every ready-made sky measured
 * (gravitywells_search.h: several ways round, none easy), the moon's ring and places, the turns' order, the halos, the
 * rounds, who starts, the ends, the notation, long random games. No SDL.
 *   gravitywells_test --search   makes src/games/gravitywells_skies.h anew (on stdout, some seconds)
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "gravitywells_search.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

#define SUM 0xcb20dabfu                        /* of the flights below: if this changes, saved games change too */

static uint32_t rs = 1;
static int rnd(int n)
{
    rs ^= rs << 13;
    rs ^= rs >> 17;
    rs ^= rs << 5;
    return (int)(rs % (uint32_t)n);
}

/* ---- the search -------------------------------------------------------------------------------------------------- */
/* a clear sky: room between the planets, round the stations, at the edges */
static int clear(const gw_sky *s)
{
    for (int i = 0; i < s->n; i++) {
        const gw_body *b = &s->b[i];
        if (b->x < b->r + 20 || b->x > 980 - b->r || b->y < b->r + 60 || b->y > 1340 - b->r) return 0;
        for (int k = 0; k < 2; k++) {
            int dx = b->x - s->st[k][0], dy = b->y - s->st[k][1], d = b->r + 170;
            if (dx * dx + dy * dy < d * d) return 0;
        }
        for (int j = 0; j < i; j++) {
            int dx = b->x - s->b[j].x, dy = b->y - s->b[j].y, d = b->r + s->b[j].r + 80;
            if (dx * dx + dy * dy < d * d) return 0;
        }
    }
    return gw_moon_ok(s, s->moon[0], s->moon[1]);
}

#define SKIES 32
static void search(void)
{
    printf("/*\n * Crooked Sky's ready-made skies: made by tests/gravitywells_test.c --search, not by hand. A line: player 0's\n"
           " * station (its x), half of the planets (x, y, radius, pull, look; the other half is the same turned half round;\n"
           " * one in the middle is alone), the moon's first place; tenths of a unit (gravitywells.h).\n"
           " * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).\n */\n#ifndef GRAVITYWELLS_SKIES_H\n"
           "#define GRAVITYWELLS_SKIES_H\n\n#include \"games/gravitywells.h\"\n\n#define SKY_HALF 3\n"
           "#define SKY_LOOKS 8                             /* a planet's twin: its look and so many more */\n"
           "#define SKY_STATION_Y 1290\ntypedef struct { int16_t st; gw_body b[SKY_HALF]; int16_t moon[2]; } sky_line;\n\n"
           "static const sky_line SKY[GW_VARIANTS][%d] = {\n", SKIES);
    for (int v = 0; v < GW_VARIANTS; v++) {
        printf("    {\n");
        rs = 4711 + (uint32_t)v;
        for (int made = 0; made < SKIES;) {
            gw_sky s;
            gw_body half[3] = {{0}};
            int n = 0, centre = v != 1 || made % 2 == 0, pairs = v ? 2 : 1, first = rnd(8);
            memset(&s, 0, sizeof s);
            s.st[0][0] = 150 + rnd(701);
            s.st[0][1] = 1290;
            s.st[1][0] = 1000 - s.st[0][0];
            s.st[1][1] = 110;
            if (centre) {
                int r = 60 + rnd(40);
                half[n++] = v == 2 ? (gw_body){500, 700, 30, (int16_t)(1900 + rnd(900)), GW_HOLE}
                                   : (gw_body){500, 700, (int16_t)r, (int16_t)(r * (14 + rnd(10))), GW_GIANT};
            }
            for (int k = 0; k < pairs; k++) {
                int r = 38 + rnd(v ? 38 : 50);
                half[n++] = (gw_body){(int16_t)rnd(1000), (int16_t)rnd(1400), (int16_t)r, (int16_t)(r * (12 + rnd(12))),
                                      (uint8_t)((first + 3 * k) % 8)};
            }
            for (int k = 0; k < n; k++) {
                gw_body b = half[k];
                s.b[s.n++] = b;
                if (centre && !k) continue;
                b.x = (int16_t)(1000 - b.x);
                b.y = (int16_t)(1400 - b.y);
                s.b[s.n++] = b;
            }
            s.moon[0] = centre ? rnd(2) ? 60 : 940 : 500;
            s.moon[1] = 700;
            if (!clear(&s)) continue;
            gs_sky m = gs_measure(&s, 0, GW_HALO);
            if (!gs_good(&m)) continue;
            made++;
            printf("        {%d, {", s.st[0][0]);
            for (int k = 0; k < 3; k++)
                printf("%s{%d, %d, %d, %d, %d}", k ? ", " : "", half[k].x, half[k].y, half[k].r, half[k].pull,
                       half[k].look);
            printf("}, {%d, %d}},\n", s.moon[0], s.moon[1]);
        }
        printf("    },\n");
    }
    printf("};\nstatic const int SKY_N[GW_VARIANTS] = {%d, %d, %d};\n\n#endif\n", SKIES, SKIES, SKIES);
}

/* ---- the numbers ------------------------------------------------------------------------------------------------- */
static uint64_t wide(void) { return (uint64_t)(uint32_t)rnd(1 << 30) << 34 ^ (uint64_t)(uint32_t)rnd(1 << 30) << 12 ^ (uint32_t)rnd(1 << 12); }

static void numbers(void)
{
    int bad = 0;
    for (int i = 0; i < 400000; i++) {
        uint64_t v = i < 100000 ? (uint64_t)i : wide() >> rnd(60) >> 2;
        uint64_t r = (uint64_t)gw_root(v);
        bad += r * r > v || (r + 1) * (r + 1) <= v;
    }
    CHECK(!bad);
    static const int KNOWN[][3] = {              /* the angle; its cosine and sine x 1 << 28 */
        {0, 268435456, 0}, {300, 232471924, 134217728}, {450, 189812531, 189812531}, {600, 134217728, 232471924},
        {900, 0, 268435456}, {1800, -268435456, 0}, {2100, -232471924, -134217728}, {3300, 232471924, -134217728},
    };
    for (unsigned i = 0; i < sizeof KNOWN / sizeof *KNOWN; i++) {
        int c, s;
        gw_trig(KNOWN[i][0], &c, &s);
        CHECK(c - KNOWN[i][1] < 40 && KNOWN[i][1] - c < 40 && s - KNOWN[i][2] < 40 && KNOWN[i][2] - s < 40);
    }
    for (int a = 0; a < 3600; a++) {
        int c, s, d, t;
        gw_trig(a, &c, &s);
        gw_trig(a + 1800, &d, &t);
        bad += c != -d || s != -t;
        int64_t one = ((int64_t)c * c + (int64_t)s * s) >> 28;
        bad += one < (1 << 28) - 90 || one > (1 << 28) + 90;
    }
    CHECK(!bad);
}

/* ---- the flights ------------------------------------------------------------------------------------------------- */
static void flights(void)
{
    static int16_t a[GW_STEPS + 2][2], b[GW_STEPS + 2][2];
    uint32_t sum = 2166136261u;
    int uneven = 0, ring = 0, outside = 0, ends[5] = {0};
    rs = 99;
    for (int i = 0; i < 6000; i++) {
        gw_sky s;
        gw_flight f, g;
        gw_sky_make(&s, i % GW_VARIANTS, rnd(1000), i & 1);
        int ang = rnd(3600), pow = 1 + rnd(GW_POW);
        gw_fly(&s, 0, ang, pow, GW_HALO, &f, a, GW_STEPS + 2);
        ends[f.end]++;
        for (int k = 0; k <= f.steps; k++) sum = ((sum ^ (uint16_t)a[k][0]) * 16777619u ^ (uint16_t)a[k][1]) * 16777619u;
        sum = (sum ^ (uint32_t)(f.end * 10000 + f.steps)) * 16777619u;
        /* turned half round: the other player's probe, the same flight (the moon turned too) */
        gw_sky t = s;
        t.moon[0] = GW_W * 10 - s.moon[0];
        t.moon[1] = GW_H * 10 - s.moon[1];
        gw_fly(&t, 1, (ang + 1800) % 3600, pow, GW_HALO, &g, b, GW_STEPS + 2);
        uneven += f.end != g.end || f.steps != g.steps || f.near != g.near || (f.end == GW_HIT && f.what == g.what);
        for (int k = 0; k <= f.steps; k++) {     /* (a place is rounded down on both sides: one apart at most) */
            int dx = a[k][0] + b[k][0] - GW_W * 64, dy = a[k][1] + b[k][1] - GW_H * 64;
            uneven += dx > 0 || dx < -1 || dy > 0 || dy < -1;
        }
        /* a path that keeps out of the moon's ring does not know where the moon is */
        int mx = rnd(GW_W * 10), my = rnd(GW_H * 10), in = 0;
        if (!gw_moon_ok(&s, mx, my)) continue;
        for (int k = 0; k <= f.steps && !in; k++)
            for (int j = 0; j < 2; j++) {
                int dx = a[k][0] * 10 / 64 - (j ? mx : s.moon[0]), dy = a[k][1] * 10 / 64 - (j ? my : s.moon[1]);
                in |= dx * dx + dy * dy < (GW_REACH + 3) * (GW_REACH + 3);
            }
        if (in) continue;
        outside++;
        s.moon[0] = mx;
        s.moon[1] = my;
        gw_fly(&s, 0, ang, pow, GW_HALO, &g, b, GW_STEPS + 2);
        ring += f.end != g.end || f.steps != g.steps || memcmp(a, b, sizeof *a * (size_t)(f.steps + 1));
    }
    printf("flights: checksum %08x; lost %d, burnt out %d, crashed %d, on the moon %d, hits %d; %d clear of both rings\n",
           (unsigned)sum, ends[0], ends[1], ends[2], ends[3], ends[4], outside);
    CHECK(sum == SUM);
    CHECK(!uneven);
    CHECK(outside > 300 && !ring);
    CHECK(ends[GW_LOST] && ends[GW_CRASH] && ends[GW_ON_MOON] && ends[GW_HIT]);
}

/* ---- the skies --------------------------------------------------------------------------------------------------- */
static void skies(void)
{
    for (int v = 0; v < GW_VARIANTS; v++) {
        CHECK(gw_skies(v) == SKIES);             /* a power of two: gravitywells_rules.c, next_sky() */
        int ways = 0;
        for (int i = 0; i < gw_skies(v); i++) {
            gw_sky s;
            gw_sky_make(&s, v, i, 0);
            CHECK(clear(&s));
            gs_sky m = gs_measure(&s, 0, GW_HALO);
            CHECK(gs_good(&m));
            ways += m.ways;
        }
        printf("skies of variant %d: %d, %.1f ways each\n", v, gw_skies(v), ways / (double)gw_skies(v));
        for (uint32_t seed = 0; seed < 200; seed++) {   /* never one twice in a game */
            gw_pos p;
            uint32_t seen[GW_ROUNDS] = {0};
            gw_new(&p, v, seed);
            for (int r = 0; r < GW_ROUNDS && p.status == GW_PLAY; r++) {
                gw_sky s = p.sky;
                if (s.st[0][0] > GW_W * 5) for (int j = 0; j < s.n; j++) s.b[j].x = (int16_t)(GW_W * 10 - s.b[j].x);
                seen[r] = (uint32_t)(s.b[s.n - 1].x * 7919 + s.b[s.n - 1].y * 31 + s.b[s.n - 1].pull);
                for (int j = 0; j < r; j++) CHECK(seen[j] != seen[r]);
                while (p.round == r && p.status == GW_PLAY) {   /* to the round's end */
                    if (gw_moon_turn(&p)) gw_place(&p, p.sky.moon[0], p.sky.moon[1]);
                    else gw_shoot(&p, p.turn ? 2700 : 900, GW_POW, NULL);
                }
            }
        }
    }
}

/* ---- the turns, the rounds --------------------------------------------------------------------------------------- */
static int find(const gw_pos *p, int target)     /* a probe of the player to move that hits this station; -1: none */
{
    for (int pow = 200; pow > 0; pow -= 5)
        for (int a = 0; a < 3600; a += 5) {
            gw_flight f;
            gw_fly(&p->sky, p->turn, a, pow, gw_halo(p), &f, NULL, 0);
            if (f.end == GW_HIT && f.what == target) return a * 1000 + pow;
        }
    return -1;
}

static void miss(gw_pos *p)                      /* a turn that ends nothing: straight out of the picture, or the moon left */
{
    if (gw_moon_turn(p)) CHECK(gw_place(p, p->sky.moon[0], p->sky.moon[1]));
    else CHECK(gw_shoot(p, p->turn ? 2700 : 900, GW_POW, NULL));
}

static void rounds(void)
{
    gw_pos p;
    gw_new(&p, 1, 5);
    CHECK(p.goal == 3 && p.turn == 0 && p.status == GW_PLAY && gw_halo(&p) == GW_HALO);
    CHECK(!gw_shoot(&p, -1, 50, NULL) && !gw_shoot(&p, 3600, 50, NULL) && !gw_shoot(&p, 0, 0, NULL));
    CHECK(!gw_shoot(&p, 0, GW_POW + 1, NULL) && !gw_place(&p, p.sky.moon[0], p.sky.moon[1]));
    int movers = 0;
    for (int i = 0; i < GW_ROUND_MAX; i++) {     /* a round nobody wins: the moon in turn, the halos grow */
        CHECK(p.ply == i && p.turn == (i & 1) && gw_moon_turn(&p) == (i % 5 == 4));
        CHECK(p.moons == i / 5 && gw_halo(&p) == GW_HALO + GW_GROW * (i / 5));
        if (gw_moon_turn(&p)) {
            movers |= 1 << p.turn;
            CHECK(!gw_shoot(&p, 900, 100, NULL));
            CHECK(!gw_place(&p, p.sky.st[0][0], p.sky.st[0][1]) && !gw_place(&p, p.sky.b[0].x, p.sky.b[0].y));
            CHECK(!gw_place(&p, 0, 700) && !gw_place(&p, 990, 700));
        }
        miss(&p);
    }
    CHECK(movers == 3 && p.round == 1 && !p.won[0] && !p.won[1] && p.turn == 1 && !p.ply && !p.moons && !p.aim[0][1]);
    for (int r = 1; r < GW_ROUNDS; r++)          /* seven such rounds: a draw */
        for (int i = 0; i < GW_ROUND_MAX; i++) miss(&p);
    CHECK(p.status == GW_DRAW && !gw_shoot(&p, 900, 100, NULL));

    for (int v = 0; v < GW_VARIANTS; v++) {      /* one player hits every time: the other starts each new round */
        gw_new(&p, v, 77);
        for (int r = 0; r < p.goal; r++) {
            CHECK(p.status == GW_PLAY && p.round == r && p.turn == (r > 0));
            if (r) miss(&p);
            int m = find(&p, 1);
            gw_flight f;
            CHECK(m >= 0 && gw_shoot(&p, m / 1000, m % 1000, &f) && f.end == GW_HIT && f.what == 1 && p.won[0] == r + 1);
        }
        CHECK(p.status == GW_WIN0 && p.round == p.goal && !p.won[1]);
    }
    int own = 0;                                 /* a probe that comes home: the other player's round */
    for (uint32_t seed = 0; seed < 40 && !own; seed++) {
        gw_new(&p, 2, seed);
        int m = find(&p, 0);
        if (m < 0) continue;
        own = 1;
        CHECK(gw_shoot(&p, m / 1000, m % 1000, NULL) && p.won[1] == 1 && !p.won[0] && p.turn == 0);
    }
    CHECK(own);
}

/* ---- the notation, whole games ----------------------------------------------------------------------------------- */
static void notation(void)
{
    gw_move m;
    int n = 0;
    char s[16];
    CHECK(gw_parse("2700:100 900:3", &m, &n) && !m.moon && m.a == 2700 && m.b == 100 && n == 8);
    CHECK(gw_parse("m300:612", &m, &n) && m.moon && m.a == 300 && m.b == 612 && n == 8);
    gw_name(m, s, sizeof s);
    CHECK(!strcmp(s, "m300:612"));
    static const char *BAD[] = {"", "m", "12", "12:", ":4", "12:4x", "99999:1", "-1:4", "m3:4:5", "x3:4"};
    for (unsigned i = 0; i < sizeof BAD / sizeof *BAD; i++) CHECK(!gw_parse(BAD[i], &m, NULL));
}

static void games(void)
{
    static gw_game g, h;
    int longest = 0, bad = 0, ends[4] = {0};
    rs = 2026;
    for (int i = 0; i < 600; i++) {
        uint32_t seed = (uint32_t)rnd(1 << 30);
        gw_game_new(&g, i % GW_VARIANTS, seed);
        gw_game_new(&h, i % GW_VARIANTS, seed);
        while (g.p.status == GW_PLAY) {
            gw_move m = {0, (int16_t)((g.p.turn ? 900 : 2700) + rnd(1400) - 700), (int16_t)(1 + rnd(GW_POW))};
            if (m.a < 0) m.a = (int16_t)(m.a + 3600);
            if (gw_moon_turn(&g.p)) m = (gw_move){1, (int16_t)rnd(GW_W * 10), (int16_t)rnd(GW_H * 10)};
            char s[16];
            gw_move k;
            if (!gw_game_play(&g, m, NULL)) continue;   /* (the moon on a planet) */
            gw_name(m, s, sizeof s);
            bad += !gw_parse(s, &k, NULL) || !gw_game_play(&h, k, NULL);
        }
        bad += memcmp(&g, &h, sizeof g) != 0;    /* played again from its notation: the same to the last bit */
        gw_pos p = g.begin;                      /* the last round again from its start */
        for (int k = g.since; k < g.ply; k++) bad += !gw_play(&p, g.move[k], NULL);
        bad += memcmp(&p, &g.p, sizeof p) != 0;
        ends[g.p.status]++;
        if (g.ply > longest) longest = g.ply;
    }
    printf("random games: %d and %d won, %d drawn; the longest %d turns of %d\n", ends[GW_WIN0], ends[GW_WIN1], ends[GW_DRAW],
           longest, GW_HIST);
    CHECK(!bad && longest <= GW_HIST);
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--search")) { search(); return 0; }
    numbers();
    flights();
    skies();
    rounds();
    notation();
    games();
    printf("gravitywells: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
