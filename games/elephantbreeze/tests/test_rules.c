/*
 * Elephant Breeze: the rules alone (play.c, gardens.c, bot.c): the gardens' drawings, the proof that each can be done, the
 * air, the dangers, the balance.
 *   test_rules [--bots N] [--balance N [--level L]] [--garden ID]
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/elephantbreeze/LICENSE.
 */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail;
static void ok(int cond, const char *name)
{
    printf("  %s %s\n", cond ? "ok  " : "FAIL", name);
    if (!cond) fail = 1;
}

void rs_rng_seed(rs_rng *r, uint32_t seed) { r->s = seed ? seed : 1; }
uint32_t rs_rng_next(rs_rng *r)
{
    uint32_t x = r->s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return r->s = x;
}
int rs_rng_range(rs_rng *r, int n) { return n > 0 ? (int)(rs_rng_next(r) % (uint32_t)n) : 0; }

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

/* one try at a garden as the n-th of a run, the bees and the wind at another moment each time: the frames it took, 0 if the
 * bubble popped. all: with every passenger inside at the gate */
static int attempt(int id, int n, int all, int when, int style, int *home, int show)
{
    world w;
    bot b;
    memset(&b, 0, sizeof b);
    b.style = style;
    world_init(&w, 1, 7);
    w.t = when;
    world_start_at(&w, n, id);
    int passes = w.g[n % PLOTS].passes, t = 0;
    while (w.phase == PH_BORN || w.phase == PH_FLY) {
        input in[MAX_PLAYERS] = {{0}};
        bot_decide(&b, &w, 0, 3, 0, &in[0]);
        if (!all) b.skip = 7, b.skip_n = n;
        world_step(&w, in);
        t++;
        if (show && t % 20 == 0) printf("    t %d  x %d y %d  v %d %d  r %d  at %d puff %d goal %d ele %d\n", t, w.bx / Q - w.g[n % PLOTS].x0, w.by / Q, w.vx, w.vy, world_radius(&w), b.at, b.puff, b.goal, (w.e[0].x - w.cam) / Q);
        if (w.gates) { *home = w.homes; return !all || w.homes == passes ? t : -t; }
    }
    if (show) printf("    popped at x %d y %d after %d (ev %x)\n", w.bx / Q - w.g[n % PLOTS].x0, w.by / Q, t, w.events);
    return 0;
}

/* nothing in it goes by the clock */
static int still(int id, int n)
{
    for (int row = 0; row < ROWS; row++)
        if (strpbrk(gardens[id].row[row], n >= GUST_FROM ? "VHF<>vA" : "VHF")) return 0;
    return 1;
}

static void prove(int only)
{
    int bad = 0, longest = 0;
    for (int id = 0; id < GARDENS; id++) {
        if (only >= 0 && id != only) continue;
        int first = gardens[id].tier == 0 ? id : gardens[id].tier == 1 ? 3 : gardens[id].tier == 2 ? 6 : 8, line = 0;
        printf("       garden %2d:", id);
        for (int m = 0; m < 4; m++) {                   /* at its first pace and at the last; alone, with everybody */
            int n = m & 1 ? 40 : first, all = m > 1, done = 0, best = 0, home = 0, tries;
            tries = still(id, n) ? 1 : 4;
            for (int k = 0; k < tries; k++) {
                int t = 0;                              /* the bees and the wind at four moments; four ways to play */
                for (int s = 0; s < 4 && t <= 0; s++) t = attempt(id, n, all, k * 211, s, &home, only >= 0 && !k);
                if (t > 0) { done++; best = !best || t < best ? t : best; }
            }
            printf("  %s%s %d/%d %4.1f s", all ? "all" : "alone", m & 1 ? " fast" : "", done, tries, best / 60.0);
            if (done < tries) line = 1;
            if (best > longest) longest = best;
        }
        printf("%s\n", line ? "  <-- FAIL" : "");
        bad += line;
    }
    printf("       the longest takes %d s\n", longest / SEC);
    ok(!bad, "every garden can be done, at its first pace and at the last, alone and with every passenger");
}

/* runs of a bot; medians */
static void measure(int players, int level, int pad, int runs, int *score, int *secs)
{
    static int sc[2000], tm[2000];
    long gates = 0, homes = 0;
    int why[WHYS] = {0}, first = 0, at[GARDENS][2] = {{0}};      /* (the drawing it ended in: thorns and bees, the skin) */
    int medals[5] = {0};
    static const int m[4] = MEDAL_SCORES;
    for (int r = 0; r < runs; r++) {
        world w;
        bot b[MAX_PLAYERS];
        memset(b, 0, sizeof b);
        world_init(&w, players, 1000u + (uint32_t)r * 77u);
        while (!w.over_t && w.t < 900 * SEC) {
            input in[MAX_PLAYERS] = {{0}};
            for (int p = 0; p < players && level >= 0; p++) bot_decide(&b[p], &w, p, level, pad, &in[p]);
            world_step(&w, in);
        }
        why[w.why]++;
        if (w.over_t) at[w.g[w.n % PLOTS].id][w.why == WHY_PATH || w.why == WHY_DRY]++;
        first += !w.gates;
        sc[r] = w.score;
        tm[r] = w.t / SEC;
        gates += w.gates; homes += w.homes;
        int k = 0;
        while (k < 4 && sc[r] >= m[k]) k++;
        medals[k]++;
    }
    qsort(sc, (size_t)runs, sizeof sc[0], cmp);
    qsort(tm, (size_t)runs, sizeof tm[0], cmp);
    printf("       %d player%s, level %2d, %s: %3d s (%d..%d), score %3d (%d..%d); %.1f gates (%d %% not one), %.1f passengers; thorn %d, path %d, bee %d, dry %d; medals %d/%d/%d/%d/%d\n",
           players, players > 1 ? "s" : " ", level, pad ? "pad   " : "finger", tm[runs / 2], tm[runs / 10], tm[runs * 9 / 10], sc[runs / 2],
           sc[runs / 10], sc[runs * 9 / 10], (double)gates / runs, first * 100 / runs, (double)homes / runs, why[1], why[2], why[3], why[4], medals[0], medals[1], medals[2], medals[3], medals[4]);
    if (runs >= 30) {
        printf("         ended in garden (thorns and bees + skin):");
        for (int i = 0; i < GARDENS; i++) if (at[i][0] + at[i][1]) printf(" %d:%d+%d", i, at[i][0], at[i][1]);
        printf("\n");
    }
    *score = sc[runs / 2];
    *secs = tm[runs / 2];
}

/* ---- the air and the rest, one rule at a time ---- */
static const input NONE[MAX_PLAYERS];

/* a world in the air, in garden `id` as the n-th, the bubble at x (from the garden's start), y, the elephant at ex */
static world air(int n, int id, int x, int y, int ex)
{
    world w;
    world_init(&w, 1, 7);
    world_start_at(&w, n, id);
    w.phase = PH_FLY;
    w.blown = 1;
    w.bx = (w.g[n % PLOTS].x0 + x) * Q, w.by = y * Q;
    w.vx = w.vy = 0;
    w.cam = w.bx - BUB_X * Q;
    w.e[0].x = (w.g[n % PLOTS].x0 + ex) * Q;
    return w;
}

/* `hold` frames of breath, `rest` without */
static void blow(world *w, int hold, int rest)
{
    for (int i = 0; i < hold + rest; i++) {
        input in[MAX_PLAYERS] = {{0}};
        in[0].blow = i < hold;
        world_step(w, in);
    }
}

static void rules(void)
{
    world w = air(0, 0, 80, 130, 30), v = w;
    int x0 = (int)(w.bx / Q);
    blow(&w, 4, 86);
    blow(&v, 40, 50);
    int tap = (int)(w.bx / Q) - x0, hold = (int)(v.bx / Q) - x0;
    printf("       a tap %d px, two thirds of a second %d px\n", tap, hold);
    ok(tap >= 0 && tap < 12 && hold > tap * 3 && hold > 25, "air: a tap is a small puff, a held breath goes far");
    w = air(0, 0, 80, 145, 80), v = air(0, 0, 80, 60, 80);
    x0 = (int)w.by, tap = (int)v.by;
    blow(&w, 40, 0), blow(&v, 40, 0);
    printf("       two thirds of a second from below: near %d px, far %d px\n", (x0 - (int)w.by) / Q, (tap - (int)v.by) / Q);
    ok(w.by - x0 < v.by - tap - 6 * Q, "air: nearer is stronger");
    w = air(0, 0, 80, 120, 80);
    x0 = 0;
    for (int i = 0; i < 1200; i++) {                    /* underneath, blowing whenever it sinks below a line: it hangs there */
        blow(&w, w.by > 120 * Q, w.by <= 120 * Q);
        x0 |= w.by < 90 * Q || w.by > 150 * Q || w.over_t;
    }
    ok(!x0, "air: from underneath the bubble can be held where one wants it for 20 s");
    w = air(0, 0, 60, 120, 60);
    x0 = 0;
    for (int i = 0; i < 240; i++) { world_step(&w, NONE); x0 |= w.events; }
    ok((x0 & EV_HEAD) && !(x0 & EV_POP), "the elephant's head is soft: the bubble bounces on it");

    w = air(3, 3, 11 * CELL - 24, 60, 11 * CELL - 90);  /* garden 3: a hedge at column 11, from the beam down */
    w.vx = Q * 2;
    x0 = 0;
    for (int i = 0; i < 40; i++) { world_step(&w, NONE); x0 |= w.events; }
    ok((x0 & EV_BOUNCE) && !(x0 & EV_POP) && w.vx <= 0, "a hedge is soft");
    w = air(1, 1, 11 * CELL - 24, 50, 11 * CELL - 90);  /* garden 1: thorns there */
    w.vx = Q * 2;
    x0 = 0;
    for (int i = 0; i < 40; i++) { world_step(&w, NONE); x0 |= w.events; }
    ok((x0 & EV_POP) && w.over_t && w.why == WHY_THORN, "thorns pop it, and that is the end of the run");
    ok(w.hit_y > 0 && w.hit_x > w.bx / Q && world_cell(&w, w.hit_x / CELL, (w.hit_y - TOP_Y) / CELL) == '*', "... and it is known which thorn it was");
    w = air(0, 0, 100, 60, 60);                         /* a pad's breath without a direction: the garden scrolls, the place stays */
    int col = 0, off = 0;
    for (int i = 0; i < 150; i++) {
        blow(&w, 1, 0);
        int at = (int)(w.e[0].x / Q) - (int)(w.cam / Q);
        if (i == 30) col = at;
        if (i > 30 && abs(at - col) > off) off = abs(at - col);
    }
    ok(off <= 4, "a pad's breath keeps its place while the garden goes by");

    /* the path: soft, it takes its price once and then not at every hop; a breath never presses a low bubble on it */
    w = air(0, 0, 60, GROUND_Y - 14, 20);
    v = w;
    for (int i = 0; i < 300; i++) world_step(&v, NONE);
    ok(!v.over_t && v.fresh == w.fresh - 300 && v.path_t > 300, "the first stretch: the path costs nothing there");
    w = air(0, 0, PATH_FREE + 6, GROUND_Y - 14, 20);
    int paid = 0, hops = 0, last = -PATH_AGAIN, close = 0;
    for (int i = 0; i < 180 && !w.over_t; i++) {
        int32_t vy = w.vy;
        w.fresh = world_dry(0);
        w.by = w.by < (GROUND_Y - 20) * Q ? (GROUND_Y - 20) * Q : w.by;         /* (held down there) */
        if (w.vy < 0 && i % 4 == 0) w.vy = Q / 2;
        world_step(&w, NONE);
        hops += w.vy == -PATH_KICK && vy != -PATH_KICK;
        if (w.events & EV_PATH) close |= i - last < PATH_AGAIN, last = i, paid++;
    }
    printf("       %d hops on the path in 3 s, %d paid\n", hops, paid);
    ok(!w.over_t && paid >= 1 && paid <= 180 / PATH_AGAIN + 1 && hops > paid && !close, "the path: a bubble that rolls along pays now and then, not at every hop");
    w = air(0, 0, 70, GROUND_Y - 20, 30);
    v = w;
    x0 = (int)w.by;
    for (int i = 0; i < 30; i++) {
        input in[MAX_PLAYERS] = {{0}};
        world_step(&v, NONE);
        in[0].blow = 1;
        world_step(&w, in);
    }
    ok(w.by < x0 && v.by > x0 && w.bx > v.bx, "a breath lifts a bubble that lies low, too");

    /* a passenger: the bubble grows; its skin dries out: the end; at the gate it pays */
    w = air(0, 0, 0, 0, 40);
    passenger *p = &w.g[0].p[0];
    w.bx = (p->x - 12) * Q, w.by = p->y * Q;
    int was;
    blow(&w, 0, 25);
    was = world_radius(&w);
    ok(p->state == PS_IN && w.aboard == 1 && was == BUB_R + BUB_GROW, "a passenger gets in, the bubble grows");
    v = w;
    v.fresh = 1;
    world_step(&v, NONE);
    x0 = v.events;
    was = v.over_t;
    for (int i = 0; i < OVER_WAIT; i++) world_step(&v, NONE);
    ok((x0 & EV_POP) && was && v.why == WHY_DRY && v.hit_y == (int)(v.by / Q) && v.phase == PH_POP && v.over_t > OVER_WAIT, "dried out: it pops, the run is over");
    w.bx = (w.g[0].x0 + w.g[0].w - 1) * Q, w.vx = Q, w.fresh = 100;
    blow(&w, 0, 3);
    ok(w.gates == 1 && w.score == GATE_PTS + pass_pts[P_BUTTERFLY] && w.homes == 1 && w.fresh > 100 && !w.aboard, "the gate: it pays, the skin is new");

    /* the bees and the fountains, in the first garden that has one */
    int bees = 0, jets = 0;
    for (int id = 0; id < GARDENS && !(bees && jets); id++) {
        world_init(&w, 1, 7);
        world_start_at(&w, 9, id);
        plot *g = &w.g[9 % PLOTS];
        if (g->bees && !bees) {
            v = air(9, id, 0, 0, 0);
            const bee *b = &v.g[9 % PLOTS].b[0];
            v.bx = b->x * Q, v.by = 40 * Q, v.e[0].x = (b->x - 30) * Q, v.cam = v.bx - BUB_X * Q;
            for (int i = 0; i < 40 && !bees; i++) {     /* the breath through the bee */
                v.bx = b->x * Q, v.by = (b->y > 70 ? b->y - 40 : b->y + 40) * Q, v.e[0].x = b->x * Q;
                blow(&v, 1, 0);
                bees = b->dizzy;
            }
        }
        if (g->jets && !jets) {
            v = air(9, id, g->jet[0] - g->x0, 130, g->jet[0] - g->x0 - 80);
            v.t = JET_WARN + 5;
            v.fresh = 600;
            blow(&v, 0, 20);
            jets = v.fresh > 700 && v.vy < 0;
        }
    }
    ok(bees, "a bee can be blown away");
    ok(jets, "a fountain lifts the bubble and makes its skin like new");
}

/* runs of bots: nothing leaves its place, and the same run is the same twice */
static void invariants(void)
{
    int bad = 0, same = 1;
    for (int r = 0; r < 6; r++) {
        static world w, v;
        bot b[2][MAX_PLAYERS];
        memset(b, 0, sizeof b);
        world_init(&w, 1 + r % 2, 50u + (uint32_t)r);
        world_init(&v, 1 + r % 2, 50u + (uint32_t)r);
        for (int i = 0; i < 60 * SEC && !w.over_t; i++) {
            input in[2][MAX_PLAYERS] = {{{0}}};
            int score = w.score;
            for (int p = 0; p < w.players; p++) {
                bot_decide(&b[0][p], &w, p, r % 3, r & 1, &in[0][p]);
                bot_decide(&b[1][p], &v, p, r % 3, r & 1, &in[1][p]);
            }
            world_step(&w, in[0]);
            world_step(&v, in[1]);
            same &= !memcmp(&w, &v, sizeof w);
            bad += w.score < score || w.aboard < 0 || w.aboard > PASS_MAX;
            if (w.phase == PH_FLY) {
                bad += w.by < (TOP_Y + BUB_R - 1) * Q || w.by > GROUND_Y * Q || w.bx < w.cam || w.bx > w.cam + RS_SCREEN_W * Q;
                for (int p = 0; p < w.players; p++) bad += w.e[p].x < w.cam + (ELE_LEFT - 8) * Q || w.e[p].x > w.cam + (ELE_RIGHT + 8) * Q;
            }
        }
    }
    ok(!bad, "bots: the bubble and the elephants stay where they belong");
    ok(same, "the same seed and the same hands: the same run");
}

int main(int argc, char **argv)
{
    int runs = 12, only = -1, quick = 0, level = -1, s[3], t[3], ps[3], pt[3], a, b;
    for (int i = 1; i + 1 < argc; i += 2) {
        if (!strcmp(argv[i], "--bots")) runs = atoi(argv[i + 1]);
        if (!strcmp(argv[i], "--balance")) runs = atoi(argv[i + 1]), quick = 1;        /* only the bots */
        if (!strcmp(argv[i], "--level")) level = atoi(argv[i + 1]);
        if (!strcmp(argv[i], "--garden")) only = atoi(argv[i + 1]);
    }
    if (runs > 500) runs = 500;
    for (int id = 0; id < GARDENS; id++)
        for (int row = 0; row < ROWS; row++)
            if (strlen(gardens[id].row[row]) != strlen(gardens[id].row[0])) { printf("  FAIL garden %d row %d: its length\n", id, row); fail = 1; }
    if (fail) return 1;
    if (!quick) {
        if (only < 0) rules(), invariants();
        prove(only);
    }
    if (only >= 0) return fail;
    if (level >= 0) {                                   /* (one kind of player alone, with a finger and with a pad) */
        for (int pad = 0; pad < 2; pad++) measure(1, level, pad, runs, &a, &b);
        return fail;
    }
    measure(1, -1, 0, 1, &a, &b);
    ok(b >= 20 && b <= 45 && !a, "nobody plays: over soon, without a point");
    int more = runs * 4;                                /* (one life: runs of very different lengths; the shortest are cheap) */
    for (int l = 0; l < 3; l++) measure(1, l, 0, l ? runs : more, &s[l], &t[l]);
    for (int l = 0; l < 3; l++) measure(1, l, 1, l ? runs : more, &ps[l], &pt[l]);
    measure(2, 1, 1, runs, &a, &b);
    ok(t[0] >= 38 && pt[0] >= 38 && t[0] <= 100 && pt[0] <= 100, "a first-time player lasts about a minute, finger or pad");
    ok(s[0] >= 15 && ps[0] >= 12, "... and is near the bronze medal");
    ok(s[2] > ps[0] && s[2] < 140, "a very good one gets farther, but not to the pearl every time");
    return fail;
}
