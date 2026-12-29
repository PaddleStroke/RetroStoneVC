/*
 * Pencil Grand Prix: the rules' test (the arrow, the edge, the line one way, the grass and its two turns, points taken,
 * the last round, undo, the notation, whole random races) and the circuits' (the same seed the same circuit, the road
 * whole, the perfect lap driven, no place without a way out, crashing on purpose no better than braking,
 * the line crossed on its own road only). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/pencilgp.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static pgp_game G, H;

static uint32_t hash(const void *p, size_t n)
{
    uint32_t h = 2166136261u;
    for (const uint8_t *b = p; n--; b++) h = (h ^ *b) * 16777619u;
    return h;
}

/* a digit that adds (ax, ay) along the start's way (ax) and across it (ay) */
static int push(const pgp_track *t, int along, int across)
{
    int dx = t->axis ? across : along * t->dir, dy = t->axis ? along * t->dir : across;
    return (dy + 1) * 3 + dx + 1;
}

static void test_track(void)
{
    static const int LO[PG_SIZES] = {12, 19, 26}, HI[PG_SIZES] = {20, 27, 36};
    int good = 0, all = 0, same = 1, whole = 1, out = 1, fair = 1, drive = 1, most = 0, own = 1;
    for (int size = 0; size < PG_SIZES; size++)
        for (uint32_t s = 0; s < 40; s++) {
            pgp_new(&G, size, s * 7919 + 5, 1);
            const pgp_track *t = &G.t;
            all++;
            good += t->par >= LO[size] && t->par <= HI[size] && t->tries <= 60;
            if (t->tries > most) most = t->tries;
            for (int p = 0; p < PG_POINTS; p++) {   /* only from the lap's end, not from a road beside it */
                if (!t->on[p]) continue;
                for (int m = 0; m < 81; m++)
                    if (pgp_stroke(t, p % PG_ROW, p / PG_ROW, m % 9 - 4, m / 9 - 4, NULL, NULL, NULL) == PG_LINE)
                        own &= t->prog[p] > 600;
            }
            for (int k = 0; k < t->n; k++) {    /* the middle line lies on the road, well inside the sheet */
                whole &= pgp_room(t, t->mx[k], t->my[k]) > PG_ONE;
                whole &= t->mx[k] > PG_ONE && t->mx[k] < (t->w - 1) * PG_ONE && t->my[k] > PG_ONE &&
                         t->my[k] < (t->h - 1) * PG_ONE;
            }
            for (int p = 0; p < PG_POINTS; p++)
                if (t->on[p] && pgp_best(t, p % PG_ROW, p / PG_ROW, 0, 0) == PG_NEVER) out = 0;
            for (int i = 0; i < PG_CARS; i++)
                fair &= pgp_turns(pgp_best(t, t->slot[i][0], t->slot[i][1], 0, 0)) == t->par || t->tries > 60;
            while (!pgp_now(&G)->over && G.ply < 100) {
                int i = pgp_perfect(t, pgp_now(&G));
                if (i < 0 || !pgp_play(&G, i)) break;
            }
            drive &= pgp_now(&G)->over == 1 && pgp_now(&G)->round == t->par && !pgp_now(&G)->car[0].crashes;
            if (s < 4) {
                pgp_new(&H, size, s * 7919 + 5, 1);
                same &= !memcmp(&G.t, &H.t, sizeof H.t);
            }
        }
    printf("pencilgp: %d of %d circuits meet every wish, %d tries at most\n", good, all, most);
    CHECK(good >= all * 9 / 10);
    CHECK(own);
    CHECK(same);
    CHECK(whole);
    CHECK(out);
    CHECK(fair);
    CHECK(drive);
    pgp_new(&G, PG_MEDIUM, 1234, 1);             /* races kept by the app are played again: this may never change */
    uint32_t h = hash(G.t.field, sizeof G.t.field) ^ hash(G.t.best, sizeof G.t.best) ^ hash(G.t.slot, sizeof G.t.slot);
    printf("pencilgp: circuit 1234: %08x, a perfect lap of %d\n", (unsigned)h, G.t.par);
    CHECK(h == 0xbe1a9fb5u);
}

/* the arrow: the last move, changed by a square; never back over the line; undo; the notation */
static void test_arrow(void)
{
    pgp_new(&G, PG_MEDIUM, 77, 1);
    const pgp_track *t = &G.t;
    int f = push(t, 1, 0), b = push(t, -1, 0), x = G.pos[0].car[0].x, y = G.pos[0].car[0].y;
    int dx = t->axis ? 0 : t->dir, dy = t->axis ? t->dir : 0;
    CHECK(pgp_dot(t, pgp_now(&G), b) == PG_OFF && !pgp_play(&G, b));   /* the line is a wall backwards */
    CHECK(pgp_play(&G, 4) && pgp_now(&G)->car[0].x == x && pgp_now(&G)->round == 1);   /* at rest, on the spot */
    CHECK(pgp_play(&G, f) && pgp_now(&G)->car[0].x == x + dx && pgp_now(&G)->car[0].y == y + dy);
    CHECK(pgp_play(&G, f) && pgp_now(&G)->car[0].x == x + 3 * dx && pgp_now(&G)->car[0].y == y + 3 * dy);
    CHECK(pgp_play(&G, 4) && pgp_now(&G)->car[0].x == x + 5 * dx && pgp_now(&G)->car[0].y == y + 5 * dy);
    CHECK(pgp_now(&G)->car[0].vx == 2 * dx && pgp_now(&G)->car[0].vy == 2 * dy);
    CHECK(pgp_undo(&G) && pgp_undo(&G) && pgp_now(&G)->car[0].x == x + dx && G.ply == 2);
    while (pgp_undo(&G)) {}
    CHECK(!G.ply && pgp_now(&G)->car[0].x == x && !pgp_now(&G)->round);
    CHECK(!pgp_play(&G, 9) && !pgp_play(&G, -1) && !pgp_script(&G, "0") && !pgp_script(&G, "x") && pgp_script(&G, " 5 5 "));
    CHECK(G.ply == 2);
}

/* foot down until the grass: only when nothing else is left; then at rest on the road, two turns missed */
static void test_grass(void)
{
    int seen = 0, ok = 1;
    for (uint32_t s = 0; s < 30; s++) {
        pgp_new(&G, PG_MEDIUM, 300 + s, 2);
        int f = push(&G.t, 1, 0);
        while (!pgp_must_crash(&G.t, pgp_now(&G)) && G.ply < 60) {
            int side = pgp_now(&G)->side, i = side ? 4 : f;   /* the other one waits */
            if (!pgp_can(&G.t, pgp_now(&G), i))
                for (i = 0; i < 9 && !pgp_can(&G.t, pgp_now(&G), i); i++) {}
            for (int k = 0; k < 9; k++)         /* (no point in the grass while the road has one) */
                if (pgp_dot(&G.t, pgp_now(&G), k) == PG_OFF) ok &= !pgp_can(&G.t, pgp_now(&G), k);
            pgp_play(&G, i);
        }
        if (!pgp_must_crash(&G.t, pgp_now(&G)) || pgp_now(&G)->side) continue;
        seen++;
        int i = 0, round = pgp_now(&G)->round;
        while (!pgp_can(&G.t, pgp_now(&G), i)) i++;
        ok &= pgp_play(&G, i);
        const pgp_car *c = &pgp_now(&G)->car[0];
        ok &= !c->vx && !c->vy && c->crashes == 1 && G.t.on[PG_PT(c->x, c->y)] && c->skip == 2;
        for (int k = 0; k < 3; k++) ok &= pgp_now(&G)->side == 1 && pgp_play(&G, 4);   /* the other plays three times */
        ok &= pgp_now(&G)->side == 0 && pgp_now(&G)->round == round + 3;
    }
    CHECK(seen >= 10);
    CHECK(ok);
}

/* a point under another car; the same number of turns for all; the farthest past the line wins */
static void test_race(void)
{
    pgp_new(&G, PG_SHORT, 11, 2);
    pgp_pos p = *pgp_now(&G);
    p.car[1].x = (int8_t)(p.car[0].x + (G.t.axis ? 0 : G.t.dir));
    p.car[1].y = (int8_t)(p.car[0].y + (G.t.axis ? G.t.dir : 0));
    CHECK(pgp_dot(&G.t, &p, push(&G.t, 1, 0)) == PG_TAKEN && !pgp_make(&G.t, &p, push(&G.t, 1, 0)));
    int ok = 1, last = 0, shared = 0;
    for (uint32_t s = 0; s < 60; s++) {
        int cars = 2 + (int)(s % 3), turns[PG_CARS] = {0}, far = 0;
        pgp_new(&G, PG_SHORT, 500 + s, cars);
        for (int a = 0; a < cars; a++)
            for (int b = 0; b < a; b++)
                ok &= G.pos[0].car[a].x != G.pos[0].car[b].x || G.pos[0].car[a].y != G.pos[0].car[b].y;
        while (!pgp_now(&G)->over && G.ply < 400) {
            turns[pgp_now(&G)->side]++;
            int i = pgp_perfect(&G.t, pgp_now(&G));
            for (int k = 0; i < 0 && k < 9; k++)
                if (pgp_can(&G.t, pgp_now(&G), k)) i = k;
            if (!pgp_play(&G, i)) break;
        }
        const pgp_pos *e = pgp_now(&G);
        ok &= e->over != 0;
        for (int c = 0; c < cars; c++) if (e->car[c].past > far) far = e->car[c].past;
        for (int c = 0; c < cars; c++) {
            ok &= (e->over >> c & 1) == (e->car[c].past == far) && turns[c] <= e->round;
            if (e->car[c].past) ok &= turns[c] + 3 * e->car[c].crashes >= e->round;
        }
        last += e->over != 1;
        shared += (e->over & (e->over - 1)) != 0;
    }
    CHECK(ok);
    CHECK(last > 5);                            /* not always the first to play */
    printf("pencilgp: 60 perfect races, %d not won by the first car alone, %d shared\n", last, shared);
}

/* random races: every one ends, a player to move always can, and the same turns give the same race */
static void test_random(void)
{
    unsigned s = 7;
    int ok = 1, longest = 0;
    for (int k = 0; k < 300; k++) {
        if (k % 10 == 0) pgp_new(&G, k / 10 % 3, (uint32_t)k, 1 + k / 10 % 4);
        else pgp_restart(&G, 1 + k % 4);
        while (!pgp_now(&G)->over) {
            const pgp_pos *p = pgp_now(&G);
            int d[9], n = 0;
            for (int i = 0; i < 9; i++)
                if (pgp_can(&G.t, p, i)) d[n++] = i;
            if (!n || G.ply >= PG_MAX_PLY) { ok = 0; break; }
            s = s * 1103515245u + 12345u;
            ok &= pgp_play(&G, d[(s >> 16) % (unsigned)n]);
            p = pgp_now(&G);
            for (int c = 0; c < p->n; c++)
                ok &= p->car[c].past || G.t.on[PG_PT(p->car[c].x, p->car[c].y)];
        }
        if (G.ply > longest) longest = G.ply;
        pgp_pos end = *pgp_now(&G);
        int n = G.ply;
        while (pgp_undo(&G)) {}
        for (int i = 0; i < n; i++) ok &= pgp_play(&G, G.dir[i]);
        ok &= !memcmp(&end, pgp_now(&G), sizeof end);
    }
    CHECK(ok);
    printf("pencilgp: the longest of 300 random races: %d turns\n", longest);
}

/* the least rounds from the first slot when one may also crash on purpose: every state, a round at a time */
static int with_crashes(const pgp_track *t)
{
    enum { ROUNDS = 45, MOST = 60000 };
    static uint8_t seen[PG_POINTS][PG_VN * PG_VN];
    int32_t *q = malloc(sizeof *q * ROUNDS * MOST);
    int n[ROUNDS] = {1}, best = 0;
    if (!q) return 0;
    memset(seen, 0, sizeof seen);
    q[0] = PG_PT(t->slot[0][0], t->slot[0][1]) * PG_VN * PG_VN + PG_VEL(0, 0);
    for (int r = 0; r < ROUNDS && !best; r++)
        for (int k = 0; k < n[r] && !best; k++) {
            int s = q[r * MOST + k], p = s / (PG_VN * PG_VN), m = s % (PG_VN * PG_VN);
            if (seen[p][m]) continue;
            seen[p][m] = 1;
            pgp_pos a = {.n = 1, .car = {{(int8_t)(p % PG_ROW), (int8_t)(p / PG_ROW), (int8_t)(m % PG_VN - PG_V),
                                         (int8_t)(m / PG_VN - PG_V), 0, 0, 0}}};
            for (int i = 0; i < 9; i++) {
                pgp_pos b = a;
                if (!pgp_make(t, &b, i)) continue;
                if (b.over) { best = r + 1; break; }
                const pgp_car *c = &b.car[0];
                int to = r + b.round;
                if (to < ROUNDS && n[to] < MOST && !seen[PG_PT(c->x, c->y)][PG_VEL(c->vx, c->vy)])
                    q[to * MOST + n[to]++] = PG_PT(c->x, c->y) * PG_VN * PG_VN + PG_VEL(c->vx, c->vy);
            }
        }
    free(q);
    return best;
}

static void test_crash_pays(void)
{
    int pays = 0, worst = 0;
    for (int k = 0; k < 45; k++) {
        pgp_new(&G, k % 3, 9000 + (uint32_t)k, 1);
        int gain = G.t.par - with_crashes(&G.t);
        pays += gain > 0;
        if (gain > worst) worst = gain;
    }
    printf("pencilgp: crashing on purpose beats a perfect lap on %d circuits of 45, by %d at most\n", pays, worst);
    CHECK(pays <= 4 && worst <= 1);
}

int main(void)
{
    test_track();
    test_arrow();
    test_grass();
    test_race();
    test_random();
    test_crash_pays();
    printf("pencilgp: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
