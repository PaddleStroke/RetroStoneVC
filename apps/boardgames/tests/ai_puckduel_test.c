/*
 * Ember Puck's bot (src/games/puckduel_bot.c): its registry entry, then whole matches on the four tables: hard beats
 * medium beats easy, a casual person's hand (a made-up skill: a quick hand that aims badly) beats easy and has a match
 * with medium; neither end of the table wins much more than the other; every match ends, and lasts what a match should.
 * A real-time match has no moves, so not tests/ai_selfplay.h: pd_step() with a skill at each end.
 *   ai_puckduel_test [--full] [-j 3]      40 matches a pairing and table (--full: 400), 3 at once
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#define _DEFAULT_SOURCE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ai.h"
#include "bots.h"
#include "games/puckduel.h"

static const pd_skill CASUAL = {.see = 0.125f, .move = 1500, .strike = 1900, .pull = 15000, .aim = 14, .miss = 75,
                                .daze = 0.15f, .bank = 0.1f, .bounces = 0};
static const pd_skill ASLEEP = {.see = 9, .move = 0, .strike = 0, .pull = 0};

static int fails;
static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fails += !ok;
}

/* the screen's part, which the bot's file calls */
static char said[BOT_MOVE_CAP];
int puckduel_show(const char *move) { snprintf(said, sizeof said, "%s", move); return 1; }
int puckduel_unknown(void) { return 1; }

static const pd_skill *hand[2];
static void brain(pd_game *g, int seat) { pd_think(g, seat, hand[seat]); }

typedef struct { int winner, secs, best, hops, goals, own; float sum; } outcome;

static outcome match(int table, uint32_t seed, const pd_skill *a, const pd_skill *b)
{
    static pd_game g;
    outcome o = {-1, 0, 0, 0, 0, 0, 0};
    hand[0] = a, hand[1] = b;
    g.brain = brain;
    pd_new(&g, table, seed, 3);
    g.p.b[0].level = g.p.b[1].level = 1;
    int i = 0;
    for (; i < 1200 * PD_HZ && g.p.phase != PD_OVER; i++) {
        g.nev = 0;
        pd_step(&g);
        for (int k = 0; k < g.nev; k++) {
            o.hops += g.ev[k].kind == PD_E_HOP;
            if (g.ev[k].kind == PD_E_GOAL) o.goals++, o.own += g.p.last_hit != g.ev[k].who, o.sum += (float)g.p.heat;
        }
    }
    o.winner = pd_winner(&g.p);
    o.secs = i / PD_HZ;
    o.best = g.p.best;
    return o;
}

static int long_table;                          /* the longest average of a pairing on a table, seconds */

/* n matches of a against b on a table, a at each end in turn: a's wins in percent; the rest printed */
static int pairing(const char *name, int table, const pd_skill *a, const pd_skill *b, int n, int jobs, int *bottom)
{
    int fd[2];
    if (pipe(fd)) return -1;
    fflush(stdout);
    for (int w = 0; w < jobs; w++)
        if (!fork()) {
            for (int k = w; k < n; k += jobs) {
                outcome o = match(table, 1000u + (uint32_t)k * 7919u, k & 1 ? b : a, k & 1 ? a : b);
                int out[8] = {o.winner < 0 ? -1 : o.winner == (k & 1), o.secs, o.best, o.hops, o.goals, o.own,
                              (int)o.sum, o.winner == 0};
                if (write(fd[1], out, sizeof out) < 0) _exit(1);
            }
            _exit(0);
        }
    close(fd[1]);
    int in[8], wins = 0, seen = 0, secs = 0, most = 0, hops = 0, goals = 0, own = 0, sum = 0, low = 0, never = 0;
    while (read(fd[0], in, sizeof in) == (ssize_t)sizeof in) {
        seen++;
        never += in[0] < 0;
        wins += in[0] > 0;
        secs += in[1];
        if (in[1] > most) most = in[1];
        hops += in[3], goals += in[4], own += in[5], sum += in[6];
        low += in[7];
    }
    close(fd[0]);
    while (wait(NULL) > 0) {}
    if (!seen || !goals) return -1;
    printf("  %-18s table %d: %3d%% (%d.%d goals, %d s a match, the longest %d s; %d%% own goals, heat %d.%d, %d hops)\n",
           name, table, 100 * wins / seen, goals / seen, 10 * goals / seen % 10, secs / seen, most, 100 * own / goals,
           sum / goals, 10 * sum / goals % 10, hops);
    if (bottom) *bottom += low;
    if (secs / seen > long_table) long_table = secs / seen;
    if (never || seen < n) check("every match ends", 0);
    return 100 * wins / seen;
}

int main(int argc, char **argv)
{
    int full = 0, jobs = 3;
    for (int i = 1; i < argc; i++) {
        full |= !strcmp(argv[i], "--full");
        if (!strcmp(argv[i], "-j") && i + 1 < argc) jobs = atoi(argv[i + 1]);
    }
    if (jobs < 1) jobs = 1;
    const bot *b = bot_find("puckduel");
    check("registered: bot_find(\"puckduel\")", b && b->think && b->realtime && b->play == puckduel_show);
    char m[BOT_MOVE_CAP];
    check("its only move: its level", b && b->think(1, AI_HARD, m, sizeof m) && !strcmp(m, "b1h") &&
                                          b->think(0, AI_EASY, m, sizeof m) && !strcmp(m, "b0e"));
    int n = full ? 400 : 40, bottom = 0, played = 0;
    static const struct { const char *name; const pd_skill *a, *b; int least, most; } P[] = {
        {"medium - easy", &pd_skills[1], &pd_skills[0], 80, 100},
        {"hard - medium", &pd_skills[2], &pd_skills[1], 80, 100},
        {"casual - easy", &CASUAL, &pd_skills[0], 70, 100},
        {"casual - medium", &CASUAL, &pd_skills[1], 10, 65},
        {"easy - nobody", &pd_skills[0], &ASLEEP, 95, 100},
    };
    for (unsigned k = 0; k < sizeof P / sizeof P[0]; k++) {
        int all = 0;
        for (int t = 0; t < PD_TABLES; t++) all += pairing(P[k].name, t, P[k].a, P[k].b, n, jobs, NULL);
        char s[120];
        snprintf(s, sizeof s, "%s: %d%% of the matches (%d to %d)", P[k].name, all / PD_TABLES, P[k].least, P[k].most);
        check(s, all / PD_TABLES >= P[k].least && all / PD_TABLES <= P[k].most);
    }
    for (int l = 0; l < 3; l++)
        for (int t = 0; t < PD_TABLES; t++, played += n)
            pairing(l == 0 ? "easy - easy" : l == 1 ? "medium - medium" : "hard - hard", t, &pd_skills[l], &pd_skills[l],
                    n, jobs, &bottom);
    char s[120];
    snprintf(s, sizeof s, "a match lasts minutes, not longer: %d s on average at the most (300)", long_table);
    check(s, long_table <= 300);
    snprintf(s, sizeof s, "equals: the bottom end wins %d of %d", bottom, played);
    check(s, bottom > played * 42 / 100 && bottom < played * 58 / 100);
    return fails != 0;
}
