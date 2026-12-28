/*
 * Tortoise Shells: the rules alone (src/play.c, src/gardens.c, src/bot.c), no screen. The promises of DESIGN.md: every
 * garden is sound, a tap spits, a hide in time sends a pea back to who sent it, a late one only bounces it, a slide knocks
 * over, the first garden waits for a beginner, runs and matches end; then the bots' runs: how long they last and what they
 * score (the medals are set on them).
 *   tortoiseshells_rules [runs]      the balance over that many seeds
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tortoiseshells/LICENSE.
 */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the SDK's RNG and the screen are not linked: the same xorshift32 */
void rs_rng_seed(rs_rng *r, uint32_t seed) { r->s = seed ? seed : 0x2545F491u; }
uint32_t rs_rng_next(rs_rng *r) { r->s ^= r->s << 13; r->s ^= r->s >> 17; r->s ^= r->s << 5; return r->s; }
int rs_rng_range(rs_rng *r, int n) { return n > 0 ? (int)(((uint64_t)rs_rng_next(r) * (uint32_t)n) >> 32) : 0; }

static int fails;
static void check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}
static const input NO = {-1, 0, 0, -1};

static void test_gardens(void)
{
    int sound = 1, spawns = 1;
    for (int g = 0; g < GARDENS; g++)
        for (int flip = 0; flip < 2; flip++) {
            world w;
            int at[TORTS][2] = {{0}}, seen[GH][GW] = {{0}}, stack[GW * GH][2], n = 0, soil = 0, reach = 0;
            world_init(&w, 1, 3);
            garden_load(&w, g, flip, at);
            for (int k = 0; k < TORTS; k++) {
                spawns &= at[k][0] > 0 && at[k][1] > 0;
                for (int o = 0; o < k; o++) spawns &= abs(at[k][0] - at[o][0]) + abs(at[k][1] - at[o][1]) >= 8;
            }
            stack[n][0] = at[0][0], stack[n++][1] = at[0][1];
            seen[at[0][1]][at[0][0]] = 1;
            while (n--) {
                int x = stack[n][0], y = stack[n][1];
                static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                reach++;
                for (int k = 0; k < 4; k++) {
                    int a = x + D[k][0], b = y + D[k][1];
                    if (!seen[b][a] && !cell_stops(w.cell[b][a], 0)) { seen[b][a] = 1; stack[n][0] = a; stack[n++][1] = b; }
                }
            }
            for (int y = 0; y < GH; y++)
                for (int x = 0; x < GW; x++) soil += !cell_stops(w.cell[y][x], 0);
            if (reach != soil) { sound = 0; printf("       garden %d: %d cells of %d in reach\n", g, reach, soil); }
        }
    check(sound, "every garden, both ways up: all its soil is in reach");
    check(spawns, "... and its four places are apart");
}

static void test_numbers(void)
{
    int bad = 0;
    for (int d = 0; d < 256; d++) {
        int e = dir_diff(dir_to(icos(d) * 100, isin(d) * 100), d);
        if (e > 1 || e < -1) bad++;
    }
    check(!bad, "directions: there and back within 1/256 of a turn");
}

/* a garden with nothing in it, the player in the middle, one rival (asleep: no brain) far off on the right */
static void field(world *w)
{
    world_init(w, 1, 5);
    for (int y = 1; y < GH - 1; y++)
        for (int x = 1; x < GW - 1; x++) w->cell[y][x] = C_SOIL;
    w->met = 1;                                         /* (the lesson is over) */
    w->phase = PH_PLAY, w->t = 0, w->pod_wait = 1 << 28;
    for (int i = 0; i < 2; i++) w->tr[i].state = TS_UP, w->tr[i].rest = 1000, w->tr[i].held = 0, w->tr[i].reload = i ? 1 << 28 : 0;
    w->tr[0].x = 100 * Q8_ONE, w->tr[0].y = 100 * Q8_ONE, w->tr[0].dir = 0;
    w->tr[1].x = 260 * Q8_ONE, w->tr[1].y = 100 * Q8_ONE;
    w->tr[1].tired = 1 << 28, w->tr[1].b_think = 1 << 28, w->tr[1].b_gx = 260 / CELL, w->tr[1].b_gy = 100 / CELL;
}

static pea *shot(world *w, int owner, int x, int y, int dir, int32_t v)
{
    pea *p = &w->p[0];
    memset(p, 0, sizeof *p);
    p->on = 1, p->owner = owner, p->x = x * Q8_ONE, p->y = y * Q8_ONE, p->v = v, p->serial = ++w->serial;
    p->vx = icos(dir) * v / Q8_ONE, p->vy = isin(dir) * v / Q8_ONE;
    return p;
}

static int step(world *w, int dir, int a) { input in[MAX_PLAYERS] = {{dir, a, 0, -1}, NO, NO, NO}; world_step(w, in); return w->events; }

static void test_button(void)
{
    world w;
    int ev = 0;
    field(&w);
    for (int f = 0; f < 6; f++) ev |= step(&w, -1, 1);
    check(w.tr[0].state == TS_HIDE && !(ev & EV_SPIT), "the button down: into the shell, at once");
    for (int f = 0; f < 3; f++) ev |= step(&w, -1, 0);
    check(w.tr[0].state == TS_UP && (ev & EV_SPIT), "... let go soon: out, and a pea");
    field(&w);
    ev = 0;
    for (int f = 0; f < 40; f++) ev |= step(&w, -1, f < 30);
    check(w.tr[0].state == TS_UP && !(ev & EV_SPIT), "... held longer: no pea");
    field(&w);
    for (int f = 0; f < HIDE_MAX + 5; f++) ev |= step(&w, -1, 1);
    check(w.tr[0].state == TS_UP && w.tr[0].tired > 0, "held too long: out of breath");
    field(&w);
    w.tr[0].dir = 12;                                   /* nearly at the rival */
    for (int f = 0; f < 200 && w.tr[1].state == TS_UP; f++) step(&w, -1, f < 4);
    check(w.tr[1].state == TS_FLIP && w.tr[0].score == PTS_KO + PTS_CLEAR, "a pea spat nearly at a tortoise finds it");
}

static void test_shell(void)
{
    /* the pea touches the shell at frame `at` of the hide */
    int back = 0, block = 0, hurt = 0, first = -1, last = -1;
    for (int lead = 0; lead < 40; lead++) {
        world w;
        field(&w);
        pea *p = shot(&w, 1, 200, 100, 128, Q8(130));
        int ev = 0, f = 0;
        while (f < 120 && !(ev & (EV_BACK | EV_BLOCK | EV_HURT))) {
            int left = (int)((p->x - w.tr[0].x) / Q8_ONE - SHELL_R) * Q8_ONE / Q8(130);
            ev |= step(&w, -1, left <= lead);
            f++;
        }
        if (ev & EV_BACK) { back++; if (first < 0) first = lead; last = lead; }
        block += (ev & EV_BLOCK) != 0;
        hurt += (ev & EV_HURT) != 0;
    }
    printf("       pressed 0 to 39 frames ahead: %d sent back (%d to %d), %d bounced off, %d hurt\n", back, first, last, block, hurt);
    check(back >= PERFECT_T - 1 && first <= 1 && !hurt, "a hide in time sends the pea back, an early one only bounces it");
    world w;
    int ok = 1;
    for (int k = 0; k < 16; k++) {                      /* from all round: it goes to the one that sent it */
        field(&w);
        w.tr[0].x = 152 * Q8_ONE, w.tr[0].y = 104 * Q8_ONE;
        w.tr[1].x = w.tr[0].x + icos(k * 16) * 78, w.tr[1].y = w.tr[0].y + isin(k * 16) * 78;
        w.tr[1].b_gx = w.tr[1].x / Q8_ONE / CELL, w.tr[1].b_gy = w.tr[1].y / Q8_ONE / CELL;
        shot(&w, 1, 152 + icos(k * 16) * 60 / 256, 104 + isin(k * 16) * 60 / 256, k * 16 + 128 + 5, Q8(130));
        for (int f = 0; f < 200 && w.tr[1].state != TS_FLIP; f++) step(&w, -1, f > 28 && f < 50);
        ok &= w.tr[1].state == TS_FLIP && w.tr[0].score == PTS_KO + PTS_HEAT + PTS_CLEAR && w.tr[0].hp == 1;
    }
    check(ok, "from all sides: back to the one that sent it, and it pays more");
    field(&w);
    w.tr[1].y = 180 * Q8_ONE;
    for (int f = 0; f < 60; f++) step(&w, 0, f >= 10);
    int slid = (int)(w.tr[0].x / Q8_ONE) - 100 - 11;
    printf("       a slide: %d px\n", slid);
    check(slid > 28 && slid < 60, "a hide while walking slides");
    field(&w);
    w.tr[1].x = 136 * Q8_ONE, w.tr[1].b_gx = 136 / CELL;
    for (int f = 0; f < 60 && w.tr[1].state == TS_UP; f++) step(&w, 0, f >= 3);
    check(w.tr[1].state == TS_DIZZY && w.tr[0].hp == 1, "... and makes a tortoise it runs into dizzy");
}

/* one pea ends the run: the last moment, the lettuce, who did it */
static void test_one_pea(void)
{
    int saved = 0, last = -1, back = 0;
    for (int late = 0; late < 12; late++) {             /* the button this many frames after the pea has touched */
        world w;
        field(&w);
        shot(&w, 1, 200, 100, 128, Q8(130));
        int ev = 0, since = -1;
        for (int f = 0; f < 200 && !(ev & (EV_BACK | EV_BLOCK | EV_HURT)); f++) {
            if (w.late && since < 0) since = 0;
            ev |= step(&w, -1, since >= late);
            if (since >= 0) since++;
        }
        if (ev & EV_BLOCK) saved++, last = late;
        back += (ev & EV_BACK) != 0;
    }
    printf("       pressed 0 to 11 frames after it touched: %d saved (to %d)\n", saved, last);
    check(saved == GRACE_T && last == GRACE_T - 1 && !back, "a press up to 6 frames late still hides (it saves, it sends nothing back)");
    world w;
    field(&w);
    shot(&w, 1, 200, 100, 128, Q8(130));
    int ev = 0;
    for (int f = 0; f < 120; f++) ev |= step(&w, -1, 0);
    check((ev & EV_HURT) && w.phase == PH_OVER && w.winner == 1 && w.tr[1].state == TS_CHEER, "one pea ends the run; its rival is glad");
    field(&w);
    w.tr[0].leaf = 1;
    shot(&w, 1, 200, 100, 128, Q8(130));
    ev = 0;
    for (int f = 0; f < 120; f++) ev |= step(&w, -1, 0);
    check((ev & EV_LEAF_LOST) && !(ev & EV_HURT) && w.phase == PH_PLAY && !w.tr[0].leaf, "a lettuce on the head takes one pea");
    field(&w);
    shot(&w, 0, 200, 100, 128, Q8(130))->bounces = 1;
    ev = 0;
    for (int f = 0; f < 120; f++) ev |= step(&w, -1, 0);
    check(!(ev & EV_HURT) && w.phase == PH_PLAY, "its own pea makes it dizzy, no more");
    int none = 0;
    for (int n = 1; n <= 6; n++) { world_init(&w, 1, 9); world_garden(&w, n); none += w.tr[0].leaf; }
    check(!none, "no lettuce is given, it lies there to be fetched");
}

static void test_first(void)
{
    int worst = 1 << 28;
    for (uint32_t s = 1; s < 60; s++) {
        world w;
        world_init(&w, 1, s * 77);
        int f = 0;
        while (w.phase != PH_OVER && f < 60 * SEC) { step(&w, -1, 0); f++; }
        if (f < worst) worst = f;
    }
    printf("       (a beginner who does nothing is hit after %d.%d s at the soonest)\n", worst / SEC, worst % SEC / 6);
    check(worst * 2 >= 7 * SEC, "the first garden: nobody is hit in the first 3.5 seconds");
    int longest = 0, shut = 0;
    for (uint32_t s = 1; s < 60; s++) {                 /* who presses when the "!" comes, 28 frames ahead, or 25 later: the lesson */
        for (int late = 0; late < 26; late += 25) {
            world w;
            world_init(&w, 1, s * 77);
            int left = -1;
            while (!w.met && w.phase != PH_OVER && w.total < 60 * SEC) {
                for (int k = 0; k < PEAS && left == -1; k++)
                    if (w.p[k].on && w.p[k].owner != 0 && w.p[k].brush == 0) {
                        int dx = (int)(w.p[k].x - w.tr[0].x) / Q8_ONE, dy = (int)(w.p[k].y - w.tr[0].y) / Q8_ONE;
                        int off = dir_diff(dir_to(-dx, -dy), dir_to((int)w.p[k].vx, (int)w.p[k].vy));       /* (draw_hint's) */
                        if (dx * dx + dy * dy < 44 * 44 && off <= 20 && off >= -20) left = late;
                    }
                step(&w, -1, left <= 0 && left > -80 && left != -1);
                if (left == -80) left = -1;
                else if (left != -1) left = left ? left - 1 : -2;
            }
            shut += w.phase != PH_OVER && w.returns == 1;
        }
    }
    printf("       (%d of 118 first presses sent it back)\n", shut);
    check(shut >= 115, "the first pea slows down near the tortoise: a press 0 or 25 frames after the \"!\" sends it back");
    for (uint32_t s = 1; s < 40; s++) {
        world w;
        world_init(&w, 1, s * 31);
        while (w.phase != PH_OVER && w.total < 600 * SEC) step(&w, -1, 0);
        if (w.total > longest) longest = w.total;
    }
    printf("       (doing nothing lasts %d s at most)\n", longest / SEC);
    check(longest < 120 * SEC, "doing nothing ends a run");
}

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

static int seen_min = 1000;                              /* the shortest a pea had been seen when it touched a player */

typedef struct result { int secs, score, garden, returns, heat, wins[MAX_PLAYERS]; } result;
static result bot_run(int players, int level, uint32_t seed)
{
    world w;
    world_init(&w, players, seed);
    while (w.phase != PH_OVER && w.total < 1200 * SEC) {
        input in[MAX_PLAYERS] = {NO, NO, NO, NO};
        for (int p = 0; p < players; p++) bot_decide(&w, p, level, &in[p]);
        world_step(&w, in);
    }
    if (players == 1 && w.seen_min < seen_min) seen_min = w.seen_min;
    result r = {w.total / SEC, w.tr[0].score, w.garden, w.returns, w.best_heat, {0}};
    for (int p = 0; p < players; p++) r.wins[p] = w.tr[p].score;
    return r;
}

static void table(int players, int level, int n, int *secs, int *score)
{
    int *s = malloc(sizeof(int) * (size_t)n), *p = malloc(sizeof(int) * (size_t)n), g = 0, ret = 0, heat = 0, pts[MAX_PLAYERS] = {0};
    for (int i = 0; i < n; i++) {
        result r = bot_run(players, level, 100u + (uint32_t)i * 77u);
        s[i] = r.secs, p[i] = r.score, g += r.garden, ret += r.returns, heat += r.heat;
        for (int k = 0; k < players; k++) pts[k] += r.wins[k];
    }
    qsort(s, (size_t)n, sizeof(int), cmp);
    qsort(p, (size_t)n, sizeof(int), cmp);
    printf("       %d player%s, level %d: %3d s (%d..%d), score %3d (%d..%d), garden %d.%d, %d peas sent back, best rally %d.%d", players,
           players > 1 ? "s" : " ", level, s[n / 2], s[n / 10], s[n * 9 / 10], p[n / 2], p[n / 10], p[n * 9 / 10], g / n, g * 10 / n % 10,
           ret / n, heat / n, heat * 10 / n % 10);
    for (int k = 0; k < players && players > 1; k++) printf("%s%d.%d", k ? ", " : "; points ", pts[k] / n, pts[k] * 10 / n % 10);
    printf("\n");
    *secs = s[n / 2], *score = p[n / 2];
    free(s), free(p);
}

/* who hides again and again and meets nothing has to wait longer for a hide that sends a pea back; a pause mends it */
static void test_idle(void)
{
    int back[3] = {0};
    for (int k = 0; k < 3; k++) {                       /* 1 hide before, 6 quick ones, 6 and a pause */
        world w;
        field(&w);
        int ev = 0, n = k ? 6 : 1;
        for (int f = 0; f < n * 30; f++) {
            input in[MAX_PLAYERS] = {{-1, 0, f % 30 < 5, -1}, NO, NO, NO};      /* (B: it hides and spits nothing) */
            world_step(&w, in);
        }
        for (int f = 0; f < (k == 2 ? IDLE_OVER : 0); f++) step(&w, -1, 0);
        shot(&w, 1, 122, 100, 128, Q8(130));
        for (int f = 0; f < 30; f++) ev |= step(&w, -1, f < 20);
        back[k] = (ev & EV_BACK) != 0;
    }
    check(back[0] && !back[1] && back[2], "pressing in rhythm only bounces a pea; after a pause it goes back again");
}

/* somebody who never looks at a pea: walks to the nearest rival (or not), and presses about every 36 frames.
 * The per cent of the runs that get medal m */
static int rhythm(int walks, int m, int n)
{
    static const int medals[4] = MEDAL_SCORES;
    int got = 0;
    for (int k = 0; k < n; k++) {
        world w;
        rs_rng r;
        int dir = -1, next = 0, down = 0;
        world_init(&w, 1, 9000 + (uint32_t)k * 131);
        rs_rng_seed(&r, (uint32_t)k * 31 + 7);
        for (int f = 0; f < 900 * SEC && w.phase != PH_OVER; f++) {
            if (walks && f % 25 == 0) {
                int near = 1 << 30;
                dir = -1;
                for (int i = 1; i < TORTS; i++) {
                    int dx = (int)(w.tr[i].x - w.tr[0].x) / Q8_ONE, dy = (int)(w.tr[i].y - w.tr[0].y) / Q8_ONE, d = dx * dx + dy * dy;
                    if (!tort_alive(&w.tr[i]) || d >= near) continue;
                    near = d, dir = (((dir_to(dx, dy) + 16) / 32) * 32 + (d < 50 * 50 ? 64 : 0)) & 255;
                }
            }
            if (down > 0) down--;
            if (--next <= 0) next = 31 + rs_rng_range(&r, 11), down = 6 + rs_rng_range(&r, 8);
            step(&w, dir, down > 0);
        }
        got += w.tr[0].score >= medals[m];
    }
    return got * 100 / n;
}

/* somebody who stands there and presses A again and again: the median score */
static int masher(int every, int n)
{
    int score[400];
    for (int k = 0; k < n; k++) {
        world w;
        world_init(&w, 1, 500 + (uint32_t)k * 77);
        for (int f = 0; f < 600 * SEC && w.phase != PH_OVER; f++) step(&w, -1, f % every > 0 && f % every < 13);
        score[k] = w.tr[0].score;
    }
    qsort(score, (size_t)n, sizeof(int), cmp);
    return score[n / 2];
}

int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 60, secs[4][BOT_LEVELS], score[4][BOT_LEVELS];
    static const int medals[4] = MEDAL_SCORES;
    test_gardens();
    test_numbers();
    test_button();
    test_shell();
    test_one_pea();
    test_idle();
    test_first();
    for (int p = 1; p <= 4; p++)
        for (int l = 0; l < BOT_LEVELS; l++) table(p, l, n, &secs[p - 1][l], &score[p - 1][l]);
    check(secs[0][0] >= 40 && secs[0][0] <= 75, "a first-time player's run lasts 40 to 75 s");
    check(score[0][0] >= medals[0] * 4 / 5 && score[0][0] < medals[1], "... and gets the first medal about every other time");
    check(score[0][1] >= medals[1] && score[0][1] < medals[3], "a good player gets silver or gold");
    check(secs[0][1] >= 100 && secs[0][1] <= 240, "... and lasts 1 minute 40 to 4 minutes");
    check(secs[0][2] >= 120 && secs[0][2] <= 420, "a very good player's run ends too (2 to 7 minutes)");
    printf("       (a pea that touched a player had been seen coming for %d frames at least)\n", seen_min);
    check(seen_min >= 22, "... every one had been seen coming, long enough to press");
    for (int e = 16; e <= 40; e += 12) {
        int m = masher(e, 60);
        printf("       the button every %d frames, standing still: score %d\n", e, m);
        check(m * 4 <= score[0][1] * 3, "pressing without looking is worth much less than playing");
    }
    int silver = rhythm(1, 1, 150), gold = rhythm(1, 2, 150), still = rhythm(0, 1, 150);
    printf("       pressing in rhythm, never looking at a pea: silver %d%%, gold %d%% walking at the rivals, silver %d%% standing\n", silver, gold, still);
    check(silver <= 34 && gold <= 4 && still <= 3, "... and no way to gold, seldom to silver");
    for (int p = 1; p < 4; p++)
        check(secs[p][1] >= 40 && secs[p][1] <= 240, "a match of five rounds lasts 40 s to 4 minutes");
    result a = bot_run(2, 1, 9), b = bot_run(2, 1, 9);
    check(!memcmp(&a, &b, sizeof a), "the same seed, the same run");
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
