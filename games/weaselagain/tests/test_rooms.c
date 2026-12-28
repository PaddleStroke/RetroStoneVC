/*
 * Weasel, Again: the rules, the rooms and the balance alone (no SDK: play.c, rooms.c, bot.c).
 *   weaselagain_rooms            every room's stored solution played through the game, forwards and in the mirror; the
 *                                proof that fewer weasels cannot do it; the rules; the balance (the bots' runs)
 *   weaselagain_rooms --write F  solve the rooms again (a change of rooms.c), write F (src/solutions.h)
 *   weaselagain_rooms --full     the longer proof too (the last room: four weasels, a minute)
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/weaselagain/LICENSE.
 */
#include "solve.h"

static int fails;
static void ok(int good, const char *fmt, int a, int b)
{
    char s[160];
    snprintf(s, sizeof s, fmt, a, b);
    if (!good) fails++;
    if (!good || fmt[0] == '*') printf("  %s %s\n", good ? "ok  " : "FAIL", s + (s[0] == '*'));
}

/* the last room is too big for five weasels at once: by hand (one for the dog, three plates, one runs) */
static const char *const by_hand[SELVES] = {"UUUU", ".UUUULLLLUUU", ".UUUURRRRUUU", "D", ".UUUU......UUUUU", ""};

static int write_solutions(const char *file)
{
    FILE *f = fopen(file, "w");
    if (!f) return 1;
    fprintf(f, "/* Written by tests/test_rooms.c --write (the solver): each room's best, one line of steps a weasel. */\n"
               "#ifndef SOLUTIONS_H\n#define SOLUTIONS_H\n#include \"game.h\"\n"
               "static const char *const solutions[ROOMS][SELVES] = {\n");
    for (int r = 0; r < ROOMS; r++) {
        grid g;
        solution s;
        memset(&s, 0, sizeof s);
        grid_load(&g, r, 0);
        if (g.par <= 3) {
            if (solve(&g, g.par, g.beats, 4000000, &s) != 1) { printf("room %d: no solution\n", r + 1); return 1; }
        } else for (int i = 0; i < SELVES; i++) snprintf(s.way[i], sizeof s.way[i], "%s", by_hand[i]);
        fprintf(f, "    {");
        for (int i = 0; i < SELVES; i++) {
            int n = (int)strlen(s.way[i]);
            while (n && s.way[i][n - 1] == '.') n--;
            fprintf(f, "%s\"%.*s\"", i ? ", " : "", n, s.way[i]);
        }
        fprintf(f, "},%s\n", r % FLOOR_ROOMS == FLOOR_ROOMS - 1 ? "\n" : "");
        printf("room %2d: %d weasels, %d beats of %d\n", r + 1, g.par, s.beats, g.beats);
    }
    fprintf(f, "};\n#endif\n");
    return fclose(f);
}

/* a perfect player through world_step: the room is won, with the star */
static void play_room(int r, int lap)
{
    world w;
    bot_mem m = {0};
    input in;
    world_init(&w, r);
    w.lap = lap;
    grid_load(&w.g, r, lap);
    int par = w.g.par, left = 0;
    for (int f = 0; f < 60 * 120 && w.phase != PH_WON && w.phase != PH_LOST; f++) {
        bot_decide(&w, &m, 2, 1, &in);
        world_step(&w, &in);
        left = world_beats_left(&w);
    }
    ok(w.phase == PH_WON && w.last_star, lap ? "room %d in the mirror: not won by its solution" : "room %d: not won by its solution", r + 1, 0);
    ok(left * 100 >= w.g.beats * (lap ? 15 : 24), "room %d: too little time to spare (%d beats)", r + 1, left);
    ok(w.self + 1 == par, "room %d: par, but %d weasels", r + 1, w.self + 1);
}

static void hold(world *w, input in, int frames) { while (frames-- > 0) { world_step(w, &in); in.press = in.again = in.fresh = 0; in.target = -1; } }

static void rules(void)
{
    static const input none = {0, 0, -1, 0, 0}, again = {0, 0, -1, 1, 0}, fresh = {0, 0, -1, 0, 1};
    world w;
    input in = none;
    world_init(&w, 0);
    hold(&w, none, 600);
    ok(w.phase == PH_READY && w.now.beat == 0, "*the clock waits for the first step", 0, 0);
    in.target = 4 * GW + 3;
    hold(&w, in, BEAT * 12);
    ok(w.now.pos[0] == 4 * GW + 3 && sim_signal(&w.g, &w.now, 0), "*a finger's cell: it goes there, the plate is held", 0, 0);
    hold(&w, again, REWIND_T + 2);
    ok(w.phase == PH_READY && w.self == 1 && w.stock == STOCK_START - 2, "*again: the tape goes back, one weasel fewer", 0, 0);
    in = none;
    in.target = 8 * GW + 11;
    hold(&w, in, BEAT * 20);
    ok(w.phase == PH_WON && w.last_star, "*the past self holds the gate, the sandwich is taken", 0, 0);

    /* trust: a self that waits at a shut gate goes on when a later one opens it (room 3) */
    world_init(&w, 2);
    hold(&w, none, ENTER_T + 1);
    in.target = 9 * GW + 9;
    hold(&w, in, BEAT * 20);
    ok(w.now.what[0] == W_PUSH, "*told to go past a shut gate, it waits there", 0, 0);
    int at = w.now.pos[0];
    w.self = 0;
    hold(&w, again, 1);
    int last = w.rec[0][w.g.beats - 1];
    ok(last == O_GOTO + 9 * GW + 9 && at == 9 * GW + 5, "*... and goes on wanting it until the loop ends", 0, 0);

    /* exact: the same orders give the same world, whatever happens later; a self's walk is that of its own loop */
    world_init(&w, 1);
    hold(&w, none, ENTER_T + 1);
    static const uint8_t walk[4] = {O_UP, O_RIGHT, O_UP, O_LEFT};
    uint8_t seen[BEATS_MAX + 1];
    for (int i = 0; w.phase != PH_REWIND; i++) {
        in = none;
        in.dir = walk[i / 37 % 4];
        world_step(&w, &in);
        seen[w.now.beat] = w.now.pos[0];
    }
    int same = 1;
    hold(&w, none, REWIND_T + POP_T + 1);
    hold(&w, again, 1);
    while (w.phase == PH_RUN) { same &= w.now.pos[0] == seen[w.now.beat]; world_step(&w, &none); }
    ok(same, "*a past self walks step by step as it did", 0, 0);

    /* six at most, then afresh; fresh by hand; the end */
    world_init(&w, 1);
    int most = 0;
    for (int f = 0; f < 60 * 200 && w.phase != PH_LOST; f++) {
        world_step(&w, w.phase == PH_READY || w.now.beat > 2 ? &again : &none);
        if (w.self + 1 > most && w.self < SELVES) most = w.self + 1;
    }
    ok(w.phase == PH_LOST && most == SELVES && w.loops == STOCK_START, "*%d weasels at once at most, a run of %d and no sandwich is over", most, w.loops);
    world_init(&w, 1);
    hold(&w, none, ENTER_T + 1);
    hold(&w, again, BEAT * 4);
    hold(&w, again, REWIND_T + POP_T + 2);
    int stock = w.stock;
    hold(&w, fresh, 2);
    ok(w.self == 0 && w.stock == stock && w.phase == PH_READY, "*the past selves sent home before the first step: nothing spent", 0, 0);
    hold(&w, again, BEAT * 4);
    hold(&w, fresh, REWIND_T + 3);
    ok(w.self == 0 && w.stock == stock - 1, "*... during a loop: one weasel", 0, 0);
}

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

static void balance(void)
{
    static const int medals[4] = MEDAL_SCORES;
    printf("  the balance (200 runs a line, from room 1): median [10 %% .. 90 %%]\n");
    for (int level = 0; level < BOT_LEVELS; level++) {
        enum { N = 200 };
        static int score[N], secs[N], won[N];
        int got[5] = {0};
        for (int i = 0; i < N; i++) {
            world w;
            bot_mem m = {0};
            input in;
            world_init(&w, 0);
            while (w.phase != PH_LOST && w.frames < 60 * 900) {
                bot_decide(&w, &m, level, 1000u + (uint32_t)i * 7919u, &in);
                world_step(&w, &in);
            }
            score[i] = w.score;
            secs[i] = w.frames / SEC;
            won[i] = w.rooms_won;
            int k = 0;
            while (k < 4 && w.score >= medals[k]) k++;
            got[k]++;
        }
        qsort(score, N, sizeof(int), cmp);
        qsort(secs, N, sizeof(int), cmp);
        qsort(won, N, sizeof(int), cmp);
        printf("    %s: %d s [%d .. %d], %d points [%d .. %d], %d rooms [%d .. %d]; none %d, bronze %d, silver %d, gold %d, pearl %d\n",
               level == 0 ? "a first-time player" : level == 1 ? "a good one         " : "a perfect one      ", secs[N / 2], secs[N / 10],
               secs[N * 9 / 10], score[N / 2], score[N / 10], score[N * 9 / 10], won[N / 2], won[N / 10], won[N * 9 / 10],
               got[0], got[1], got[2], got[3], got[4]);
    }
}

int main(int argc, char **argv)
{
    if (argc > 2 && !strcmp(argv[1], "--write")) return write_solutions(argv[2]);
    int full = argc > 1 && !strcmp(argv[1], "--full");
    rules();
    int before = fails, proofs = 0;
    for (int r = 0; r < ROOMS; r++) {
        const room_def *d = &rooms[r];
        grid g;
        solution s;
        for (int y = 0; y < GH; y++) ok((int)strlen(d->map[y]) == GW, "room %d: row %d is not 13 wide", r + 1, y);
        grid_load(&g, r, 0);
        ok(g.start && g.goals && d->beats <= BEATS_MAX && g.par >= 2, "room %d: no burrow, no sandwich or a bad par", r + 1, 0);
        play_room(r, 0);
        play_room(r, 1);
        if (g.par > 3 && !full) continue;
        int k = solve(&g, g.par - 1, g.beats, g.par > 3 ? 14000000 : 2000000, &s);
        ok(k == 0, "room %d: %d weasels are enough (or too many states)", r + 1, g.par - 1);
        proofs += k == 0;
    }
    ok(fails == before, "*%d rooms: each won by its solution, forwards and in the mirror; the par proved the least in %d", ROOMS, proofs);
    balance();
    printf(fails ? "%d FAILED\n" : "rooms: all passed\n", fails);
    return fails != 0;
}
