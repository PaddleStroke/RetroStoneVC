/*
 * Magpie Heist: every room is proved, and the rules are played (no picture, no sound).
 *   1  the rooms are well made: a way to every cell, rounds that end where they began
 *   2  the solver (solve.h) finds a way to have ALL of the loot and be out on foot, unseen: as drawn and in the mirror, at
 *      the pace of every night (the mirror: of the first and the last) in both places a run may have it, with 5 frames to spare on either side
 *   3  that way is then walked in the game itself: never seen, everything in the sack
 *   4  after a noise every guard finds back to his round
 *   5  the alarm can be escaped, and the time is up when it is up
 *   6  the test hook's players: how far they come (--bots N [level]: that many runs of each, and the table; --hard N: every room alone)
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
 */
#include "solve.h"
#include <stdio.h>

void rs_rng_seed(rs_rng *r, uint32_t seed) { r->s = seed ? seed : 0x2545F491u; }
uint32_t rs_rng_next(rs_rng *r) { r->s ^= r->s << 13; r->s ^= r->s >> 17; r->s ^= r->s << 5; return r->s; }
int rs_rng_range(rs_rng *r, int n) { return n > 0 ? (int)(((uint64_t)rs_rng_next(r) * (uint32_t)n) >> 32) : 0; }

static int failures, checks;
#define CHECK(ok, ...) do { checks++; if (!(ok)) { failures++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static world w;

/* the room as it is when `stage` rooms are done (that says the night, and how gentle it still is) */
static void begin(int room, int mirror, int stage)
{
    world_init(&w, 7, 0);
    w.stage = stage, w.night = stage / NIGHT_ROOMS, w.wing = room / WING_ROOMS;
    world_room(&w, room, mirror);
    input none = {0, 0, 0};
    while (w.phase == PH_ENTER) world_step(&w, &none);
}

/* 8x8 tiles the light needs of its own: those it fills in part */
static int light_tiles(void)
{
    int n = 0;
    for (int ty = 0; ty < GH * 2; ty++)
        for (int tx = 0; tx < GW * 2; tx++)
            for (int p = 0; p < 2; p++) {
                int on = 0;
                for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) on += light_at(w.lit[p], tx * 8 + x, ty * 8 + y);
                if (on && on < 64) { n++; break; }
            }
    return n;
}

static void solved(int room, int mirror, int stage)
{
    grid g;
    lights l;
    solution s;
    int e = grid_load(&g, room, mirror), all;
    CHECK(!e, "room %d: badly made (%d)", room + 1, e);
    if (e) return;
    all = (1 << g.loots) - 1;
    begin(room, mirror, stage);
    lights_make(&l, &g, world_rate(&w));
    for (int f = 0; f < l.frames; f++) if (l.at[f * CELLS + g.start] & 1) { CHECK(0, "room %d: light in the way in", room + 1); break; }
    int ok = solve(&g, &l, all, g.start, &s);
    free(l.at);
    CHECK(ok, "room %d mirror %d, room %d of a run: no dark way", room + 1, mirror, stage + 1);
    if (!ok) return;
    CHECK(s.hops * HOP_T < (MOON_T - MOON_LESS * (NIGHTS - 1)) * 3 / 4, "room %d: %d hops, too long for the moon", room + 1, s.hops);
    begin(room, mirror, stage);
    int lit = 0;
    for (int f = 0; f < s.hops * HOP_T + 1 && w.phase == PH_PLAY; f++) {
        input in = {0, 0, 0};
        if (f % HOP_T == 0 && f / HOP_T < s.hops) in.press = (int)(strchr(".urdl", s.way[f / HOP_T]) - ".urdl");
        world_step(&w, &in);
        lit |= w.seen;
    }
    CHECK(w.phase == PH_OUT && !lit && !w.last_seen && w.last_all, "room %d mirror %d, room %d of a run: the way does not work in the game (phase %d, lit %d)",
          room + 1, mirror, stage + 1, w.phase, lit);
}

static void noises(int room)
{
    for (int k = 0; k < 6; k++) {
        int far = 0, heard = 0;
        begin(room, 0, k % NIGHTS * NIGHT_ROOMS + room / WING_ROOMS * WING_STAY);
        for (int f = 0; f < 70 * k + 13; f++) { input in = {0, 0, 0}; world_step(&w, &in); }
        for (int f = 0; f < 45 * SEC; f++) {
            input in = {0, 0, f == 0 || f == 90};       /* flaps in the vent, facing wherever; then goes back in */
            if (f == 0) in.press = D_UP;
            if (w.b.state == B_IDLE && w.b.from != w.g.start && f > 12) {
                uint8_t d[CELLS];
                flood(&w.g, w.g.start, 0, d);
                for (int i = D_UP; i <= D_LEFT; i++) if (dir_step(w.b.from, i) >= 0 && d[dir_step(w.b.from, i)] < d[w.b.from]) in.press = i;
            }
            w.seen = 0;                                 /* (this is about the guards) */
            w.moon = MOON_T;
            world_step(&w, &in);
            heard |= w.events & EV_HEAR;
            far = 0;
            for (int i = 0; i < w.nw; i++) far += w.w[i].mode != M_ROUTE;
            if (f > 200 && !far) break;
        }
        CHECK(!far, "room %d: a guard does not find back after a noise (%d)", room + 1, heard);
    }
}

static void alarms(int room)
{
    uint8_t d[CELLS];
    int most = 0;
    begin(room, 0, room / WING_ROOMS * WING_STAY);
    flood(&w.g, w.g.exit, 1, d);
    for (int c = 0; c < CELLS; c++) if (w.g.solid[c] < C_TALL && d[c] > most) most = d[c];
    CHECK(most * FLY_T < ALARM_T * 2 / 3, "room %d: %d cells to the window", room + 1, most);
    w.moon = 1, w.moved = 1;
    input none = {0, 0, 0};
    world_step(&w, &none);
    CHECK(w.phase == PH_ALARM, "room %d: no alarm at moonset", room + 1);
    for (int i = 0; i <= ALARM_T && w.phase == PH_ALARM; i++) world_step(&w, &none);
    CHECK(w.phase == PH_CAUGHT, "room %d: not caught when the time is up", room + 1);
    int over = 0;
    for (int i = 0; i < 80; i++) { world_step(&w, &none); over += !!(w.events & EV_OVER); }
    CHECK(over == 1 && w.phase == PH_CAUGHT, "room %d: caught once, and the run goes on (%d)", room + 1, over);
}

static int tiles_most;
static int by_num(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

static void bots(int runs, int table, int only)          /* only: this level alone, -1: all */
{
    static int score[1000], secs[1000];
    static const int medal[4] = MEDAL_SCORES;
    for (int level = only < 0 ? 0 : only; level < (only < 0 ? BOT_LEVELS : only + 1); level++) {
        int wa[WINGS] = {0}, we[WINGS] = {0}, wr[WINGS] = {0}, rooms_n = 0, alarm = 0, escaped = 0, first = 0;
        int got[4] = {0};
        for (int r = 0; r < runs; r++) {
            bot_mem m = {0};
            input in;
            world_init(&w, (uint32_t)(r * 977 + 5), level == 0 && r < runs / 3);
            for (int f = 0; f < 20 * 60 * SEC && !(w.events & EV_OVER); f++) {
                bot_decide(&w, &m, level, (uint32_t)(r + 1), &in);
                int g = w.wing;
                world_step(&w, &in);
                wa[g] += !!(w.events & EV_ALARM), we[g] += w.events & EV_OUT && w.last_seen, wr[g] += !!(w.events & EV_OUT);
                if (f % 29 == 0) { int n = light_tiles(); if (n > tiles_most) tiles_most = n; }
            }
            score[r] = w.score, secs[r] = w.frames / SEC;
            for (int k = 0; k < 4; k++) got[k] += w.score >= medal[k];
            rooms_n += w.rooms_won, alarm += w.alarms, escaped += w.escapes;
            first += w.rooms_won > 0;
        }
        qsort(score, (size_t)runs, sizeof score[0], by_num);
        qsort(secs, (size_t)runs, sizeof secs[0], by_num);
        if (table) printf("bot %d: score %d / %d / %d (tenth, half, nine tenths), %d / %d / %d s, %d.%d rooms, %d%% of the alarms escaped, medals %d%% %d%% %d%% %d%%\n", level,
                          score[runs / 10], score[runs / 2], score[runs * 9 / 10], secs[runs / 10], secs[runs / 2], secs[runs * 9 / 10], rooms_n / runs, rooms_n * 10 / runs % 10,
                          alarm ? escaped * 100 / alarm : 0, got[0] * 100 / runs, got[1] * 100 / runs, got[2] * 100 / runs, got[3] * 100 / runs);
        for (int g = 0; table && g < WINGS; g++) printf("   wing %d: %d%% of the visits with an alarm, %d%% of these escaped\n", g + 1, wa[g] * 100 / (wr[g] + wa[g] - we[g] + 1), we[g] * 100 / (wa[g] + 1));
        CHECK(first * 10 >= runs * 8, "bot %d: only %d of %d runs left the first room", level, first, runs);
    }
}

/* how hard each room is for a first-time player, in its place in a first night: runs that end there, alarms, seconds */
static void hard(int runs)
{
    for (int room = 0; room < ROOMS; room++) {
        int lost = 0, alarm = 0, secs = 0;
        for (int r = 0; r < runs; r++) {
            bot_mem m = {0};
            input in;
            begin(room, r & 1, room / WING_ROOMS * WING_STAY);
            world_room(&w, room, r & 1);                /* (from before it opens: he looks at it first) */
            while (w.phase != PH_OUT && w.phase != PH_CAUGHT) bot_decide(&w, &m, 0, (uint32_t)(r + 1), &in), world_step(&w, &in);
            lost += w.phase == PH_CAUGHT, alarm += w.alarms, secs += w.frames / SEC;
        }
        printf("wing %d room %2d: %2d%% alarms, %2d%% caught, %d s\n", room / WING_ROOMS + 1, room + 1, alarm * 100 / runs, lost * 100 / runs, secs / runs);
    }
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc > 2 && !strcmp(argv[1], "--bots")) { bots(atoi(argv[2]) > 1000 ? 1000 : atoi(argv[2]), 1, argc > 3 ? atoi(argv[3]) : -1); printf("light tiles at most: %d\n", tiles_most); return 0; }
    if (argc > 1 && !strcmp(argv[1], "--way"))          /* the first room's, for tests/way.sh */
        for (int jewel = 0; jewel < 2; jewel++) {
            lights l;
            solution s;
            begin(0, 0, 0);
            lights_make(&l, &w.g, world_rate(&w));
            printf("%s=%s\n", jewel ? "JEWEL" : "ALL", solve(&w.g, &l, jewel ? 1 : (1 << w.g.loots) - 1, w.g.start, &s) ? s.way : "(none)");
            free(l.at);
        }
    if (argc > 1 && !strcmp(argv[1], "--way")) return 0;
    if (argc > 2 && !strcmp(argv[1], "--hard")) { hard(atoi(argv[2])); return 0; }
    for (int r = 0; r < ROOMS; r++) {
        int at = r / WING_ROOMS * WING_STAY;
        for (int k = 0; k < 2 * NIGHTS; k++) if (!(k & 1) || k == 1 || k == 2 * NIGHTS - 1) solved(r, k & 1, k / 2 * NIGHT_ROOMS + at);
        for (int k = 0; k < NIGHTS - 1; k++) solved(r, k & 1, k * NIGHT_ROOMS + at + 1);
        noises(r);
        alarms(r);
    }
    bots(12, 0, -1);
    CHECK(tiles_most <= 230, "the light needs %d tiles", tiles_most);
    printf("%d checks, %d failures (light: %d tiles at most)\n", checks, failures, tiles_most);
    return failures != 0;
}
