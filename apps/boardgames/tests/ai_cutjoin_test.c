/*
 * Cut and Join's bot (src/games/cutjoin_bot.c): its registry entry, a move at every level, the cancel, the lesson (its
 * first cut), what each level must see; then whole matches by the clock, as on the screen: both sides rest, look, move.
 * The levels against each other and against people: "casual" (builds two times in three, sees most of the last ropes,
 * looks half a second between two moves; "slow": a second and more, a beginner), "builds" (nothing but its shortest way:
 * bridging may not be trivial; "builds ahead": each rope tapped before the goat is there, no time lost), "cuts" (nothing
 * but the other's way). Medium is a match for casual; easy is for a newcomer who wastes ropes (tests/people_b.c): the slow
 * one, who never does, beats it.
 * Each level against itself: neither seat better. Headless: this file plays the screen's part. --full: five times as
 * many matches; -j n: n cores.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ai.h"
#include "bots.h"
#include "games/cutjoin.h"

static cj_game T;
const cj_game *cutjoin_live(void) { return &T; }
int cutjoin_due(void) { return -1; }
int cutjoin_show(const char *move) { return move[0] != 0; }

static int fails;
static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fails += !ok;
}

enum { CASUAL = AI_LEVELS, BUILDS, CUTS, AHEAD, SLOW, SLOW_BUILDS };
static const char *const NAME[] = {"easy", "medium", "hard", "casual", "builds", "cuts", "builds ahead", "slow casual", "slow builds"};
static uint32_t draws;
static uint32_t rnd(void) { return (uint32_t)ai_mix(draws++, 99); }

static int on_way(int half, int next)           /* a rope of a shortest way, any; next: to be planked now */
{
    uint8_t on[CJ_ROPES];
    int pick = -1, n = 0;
    cj_need(&T.m, T.p.rope[half], on);
    for (int r = 0; r < T.m.ropes; r++)
        if (on[r] && (!next || cj_can(&T.p, &T.m, half, r)) && !(rnd() % (uint32_t)++n)) pick = r;
    return pick;
}

static int choose(int kind, int seat)
{
    if (kind < AI_LEVELS) return cj_bot_move(&T.m, &T.p, seat, kind, rnd());
    int cut = kind == CUTS;
    if ((kind == CASUAL || kind == SLOW) && cj_need(&T.m, T.p.rope[seat], NULL) != 1)
        cut = (cj_need(&T.m, T.p.rope[!seat], NULL) == 1 && rnd() % 100 < 80) || rnd() % 100 < 35;
    return cut ? on_way(!seat, 0) | CJ_CUT : on_way(seat, 1);
}

static int looks(int kind, int seat)
{
    if (kind == AHEAD) return 0;
    if (kind == SLOW || kind == SLOW_BUILDS) return 900 + (int)(rnd() % 900);
    return kind < AI_LEVELS ? cj_bot_pause(kind, T.p.won[seat] - T.p.won[!seat], rnd()) : (int)(rnd() % 900);
}

typedef struct { int won, seat0, rounds, cuts, moves, ms, bad; } tally;

static void match(int size, int a, int b, int k, tally *t)   /* a in seat 0 in the even ones */
{
    enum { STEP = 20 };
    int kind[2] = {k & 1 ? b : a, k & 1 ? a : b}, wait[2];
    cj_new(&T, size, 5000u + (uint32_t)k / 2);
    draws = 1000003u * (uint32_t)k + 7;
    while (cj_result(&T.p) < 0) {
        cj_next(&T);
        for (int s = 0; s < 2; s++) wait[s] = looks(kind[s], s);
        for (int ms = 0; !T.p.done; ms += STEP) {
            cj_time(&T, STEP);
            t->ms += STEP;
            for (int i = 0; i < 2 && !T.p.done; i++) {
                int s = (i + ms / STEP) & 1;
                if (T.p.rest[s] > 0 || (wait[s] -= STEP) > 0) continue;
                int m = choose(kind[s], s);
                if (!cj_play(&T, s, m)) { t->bad++; return; }
                t->cuts += !!(m & CJ_CUT);
                t->moves++;
                wait[s] = looks(kind[s], s);
            }
            if (ms > 300000) { t->bad++; return; }
        }
        t->rounds++;
    }
    t->won += kind[0] == kind[1] ? cj_result(&T.p) == 0 : kind[cj_result(&T.p)] == a;
    t->seat0 += cj_result(&T.p) == 0;
}

static tally matches(int size, int a, int b, int n, int jobs)
{
    tally sum = {0}, t;
    int fd[2];
    if (pipe(fd)) { sum.bad = 1; return sum; }
    fflush(stdout);
    for (int w = 0; w < jobs; w++)
        if (!fork()) {
            memset(&t, 0, sizeof t);
            for (int k = w; k < n; k += jobs) match(size, a, b, k, &t);
            _exit(write(fd[1], &t, sizeof t) != sizeof t);
        }
    close(fd[1]);
    int got = 0;
    while (read(fd[0], &t, sizeof t) == (ssize_t)sizeof t) {
        got++;
        for (size_t i = 0; i < sizeof t / sizeof(int); i++) ((int *)&sum)[i] += ((int *)&t)[i];
    }
    close(fd[0]);
    while (wait(NULL) > 0) {}
    sum.bad += got != jobs;
    return sum;
}

int main(int argc, char **argv)
{
    static const struct { int a, b, n, low, high; } P[] = {   /* a's matches won, percent */
        {AI_EASY, CASUAL, 120, 0, 25}, {AI_MEDIUM, CASUAL, 120, 33, 78}, {AI_HARD, CASUAL, 60, 85, 100},
        {AI_EASY, SLOW, 120, 2, 45}, {AI_EASY, SLOW_BUILDS, 120, 5, 60}, {AI_MEDIUM, SLOW, 120, 85, 100},
        {AI_EASY, BUILDS, 120, 0, 40}, {AI_MEDIUM, AI_EASY, 120, 82, 100}, {AI_HARD, AI_MEDIUM, 60, 75, 100}, {AI_HARD, AI_EASY, 30, 95, 100},
        {AI_MEDIUM, BUILDS, 120, 45, 100}, {AI_HARD, AHEAD, 60, 80, 100}, {AI_HARD, CUTS, 60, 55, 100},
        {AI_MEDIUM, AHEAD, 120, 15, 100}, {AHEAD, CUTS, 120, 25, 75},
        {AI_EASY, AI_EASY, 150, 0, 0}, {AI_MEDIUM, AI_MEDIUM, 150, 0, 0}, {AI_HARD, AI_HARD, 60, 0, 0},
    };
    int full = 0, jobs = 3;
    for (int i = 1; i < argc; i++) {
        full |= !strcmp(argv[i], "--full");
        if (!strcmp(argv[i], "-j") && i + 1 < argc) jobs = atoi(argv[i + 1]);
    }
    if (jobs < 1) jobs = 1;
    const bot *b = bot_find("cutjoin");
    char m[BOT_MOVE_CAP], nm[200];
    check("registered: bot_find(\"cutjoin\"), a race", b && b->think && b->play == cutjoin_show && b->actor == cutjoin_due && b->realtime);
    if (!b) return 1;
    for (int l = AI_EASY; l <= AI_HARD; l++) {
        int ok = 1, lesson = 1, last = 1, tries = 0;
        double worst = 0;
        for (int k = 0; k < 60; k++) {
            int who, lv, n = 0;
            char w[16];
            const char *c = w;
            cj_new(&T, k % CJ_SIZES, (uint32_t)k);
            ai_set_seed((uint64_t)k);
            T.lesson = k % 3;                   /* 1 cut now, 2 only planks */
            double t0 = ai_now_ms();
            ok &= b->think(k / 2 & 1, l, m, sizeof m) && sscanf(m, "%15[^/]/%d%n", w, &lv, &n) == 2 && !m[n] && lv == l;
            if (ai_now_ms() - t0 > worst) worst = ai_now_ms() - t0;
            int mv = cj_read(&c, &who);
            ok &= mv >= 0 && who == (k / 2 & 1) && cj_play(&T, who, mv);
            if (k % 3) lesson &= !!(mv & CJ_CUT) == (k % 3 == 1);
            /* a rope from the meadow: hard always takes it */
            cj_new(&T, k % CJ_SIZES, (uint32_t)k);
            while (cj_need(&T.m, T.p.rope[0], NULL) > 1) cj_apply(&T.m, &T.p, 0, on_way(0, 1));
            if (l == AI_HARD) { tries++; mv = cj_bot_move(&T.m, &T.p, 0, l, 5); cj_apply(&T.m, &T.p, 0, mv); last &= T.p.done == 1; }
        }
        snprintf(nm, sizeof nm, "%s: 60 openings, moves the game takes, %.1f ms at most", NAME[l], worst);
        check(nm, ok && worst < 400);
        snprintf(nm, sizeof nm, "%s: asked for the lesson, it cuts, or lays planks", NAME[l]);
        check(nm, lesson);
        if (tries) check("hard: never misses its last rope", last);
    }
    ai_cancel();
    check("cancelled: no move", !b->think(0, AI_HARD, m, sizeof m));
    ai_cancel_clear();
    for (int size = 0; size < CJ_SIZES; size++)
        for (size_t i = 0; i < sizeof P / sizeof P[0]; i++) {
            int n = P[i].n * (full ? 5 : 1);
            tally t = matches(size, P[i].a, P[i].b, n, jobs);
            int pct = 100 * t.won / n, self = P[i].a == P[i].b, off = full ? 8 : 16;
            snprintf(nm, sizeof nm, "size %d, %s v %s: %s %d%% of %d matches; %.0f s of play in %.1f rounds, %.0f%% cuts", size,
                     NAME[P[i].a], NAME[P[i].b], self ? "seat 0 wins" : "it wins", pct, n, t.ms / 1000.0 / n,
                     (double)t.rounds / n, 100.0 * t.cuts / (t.moves + !t.moves));
            check(nm, !t.bad && (self ? abs(pct - 50) <= off : pct >= P[i].low && pct <= P[i].high));
        }
    printf("%s\n", fails ? "FAILED" : "all well");
    return fails != 0;
}
