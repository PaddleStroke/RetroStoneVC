/*
 * Defuse the Bomb's rules: the validator (boards that must be refused, and why: no crossing on a layer, the pins off
 * their footprint's places, the detonator's pad off the edge, a trace to nowhere...), the design rules (DETONATE never
 * a lone switch), the values on hand-drawn boards (a trace passing
 * under another on the bottom layer through two vias, a junction that joins, a cable's direction found, a cut, a
 * flip-flop, a capacitor, the board timer, the module's A AND B), the ticks, undo and restart, a blown bomb that takes
 * no undo; a fair time to look at every level and every random board (none blows by itself before DF_FLOOR seconds,
 * none is lost too soon); the stamps of the games kept; every level read, safe at the start and not won, its par the
 * stored one (the solver's), won by "=" and by following the hint, a trap in each from the fourth of a chapter on (or
 * an order, or time, that matters), one layer for the first fifteen, two after, the chapters' parts; random play: the
 * pool's boards valid, solved, the same for the same seed.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "games/defuse.h"

static int fails;
#define CHECK(c)                                                                                                    \
    do {                                                                                                            \
        if (!(c)) {                                                                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c);                                                \
            fails++;                                                                                                \
        }                                                                                                           \
    } while (0)

static df_game G;
static df_level D;

static int follow_hints(df_game *g, int cap)
{
    df_move m;
    int n = 0;
    for (int k = 0; k < cap && !g->over && df_hint(g, &m); k++) {
        g->hinted = 1;
        if (m.kind == DF_MWAIT) df_pass(g);
        else { df_play(g, m); n++; }
    }
    return n;
}

static int refused(const char *src, const char *why)
{
    char err[160] = "";
    int ok = df_parse(src, &D, err, sizeof err);
    if (ok || !strstr(err, why)) fprintf(stderr, "  wanted \"%s\", got \"%s\"\n", why, ok ? "(accepted)" : err);
    return !ok && strstr(err, why);
}

static void rows7(char *b, size_t n, const char *head, const char *r0, const char *r1, const char *r2, const char *r3,
                  const char *r4, const char *r5, const char *r6)
{
    snprintf(b, n, "%s%s\n%s\n%s\n%s\n%s\n%s\n%s\n", head, r0, r1, r2, r3, r4, r5, r6);
}

/* the validator, from a board that reads: POWER the battery, A switch t, DETONATE switch s (its pad at the edge) */
static void validator(void)
{
    const char *head = "M: P A\nk: BAT\ns: SW 0\nt: SW 0\n=\nMMMMMMMMM\n";
    static const char *rows[7] = {" |    |", " |    |", " |    |", "kkk   ts", "kkk   ts", "       |", "       !"};
    char b[512];
#define BOARD(...) rows7(b, sizeof b, head, __VA_ARGS__)
#define R3 rows[3], rows[4], rows[5], rows[6]
    BOARD(rows[0], rows[1], rows[2], R3);
    CHECK(df_parse(b, &D, NULL, 0) && D.nsw == 2 && D.layers == 1 && D.det >= 0);
    /* a gap, a trace running into nothing, an accidental contact ('-' beside '|') */
    BOARD(rows[0], rows[1], rows[2], rows[3], rows[4], "       .", rows[6]);
    CHECK(refused(b, "a bend of 1 ways"));
    BOARD(" ", rows[1], rows[2], R3);
    CHECK(refused(b, "runs into nothing"));
    BOARD(rows[0], " |   -|", rows[2], R3);
    CHECK(refused(b, "runs into"));
    /* a junction of one way; a net driven twice (the battery's and t's joined) */
    BOARD(" *    |", rows[1], rows[2], R3);
    CHECK(refused(b, "a junction of"));
    BOARD(rows[0], " *----*", rows[2], R3);
    CHECK(refused(b, "driven twice"));
    /* a part not a rectangle; the module's pins not the ones named */
    BOARD(rows[0], rows[1], rows[2], rows[3], "kk    ts", rows[5], rows[6]);
    CHECK(refused(b, "not a rectangle"));
    snprintf(b, sizeof b, "M: P A B\nk: BAT\ns: SW 0\nt: SW 0\n=\nMMMMMMMMM\n%s\n%s\n%s\n%s\n%s\n%s\n%s\n", rows[0],
             rows[1], rows[2], rows[3], rows[4], rows[5], rows[6]);
    CHECK(refused(b, "pins on the board"));
    /* no crossing on a layer: '+' is no more; slants crossing between cells */
    BOARD(rows[0], " +    |", rows[2], R3);
    CHECK(refused(b, "'+'?"));
    BOARD(rows[0], " |\\/  |", rows[2], R3);
    CHECK(!df_parse(b, &D, NULL, 0));
    /* a pin off its side's middle (the battery's at its corner); the detonator's pad inside the board */
    BOARD("|     |", "|     |", "|     |", R3);
    CHECK(refused(b, "off its side's middle"));
    snprintf(b, sizeof b, "%s%s\n%s\n%s\n%s\n%s\n%s\n%s\n\n", head, rows[0], rows[1], rows[2], rows[3], rows[4], rows[5],
             rows[6]);
    CHECK(refused(b, "off the board's edge"));
    /* a loop through the logic: two NOTs feeding each other */
    snprintf(b, sizeof b, "M: P A\nk: BAT\ns: SW 0\nt: SW 0\na: NOT >\nb: NOT <\n=\nMMMMMMMMM\n%s\n%s\n%s\n%s\n%s\n%s\n"
             ".-aa-. |\n|    | |\n.-bb-. |\n       !\n", rows[0], rows[1], rows[2], rows[3], rows[4], rows[5]);
    CHECK(refused(b, "a loop"));
    /* a cable with both ends driven */
    BOARD(rows[0], " 1    1", rows[2], R3);
    CHECK(refused(b, "both ends driven"));
    /* a trace to nowhere: a branch off the battery's trace to a via alone (a dead end); a trace looping back on
     * itself and reaching nothing */
    BOARD(rows[0], " *-o  |", rows[2], R3);
    CHECK(refused(b, "a dead end"));
    snprintf(b, sizeof b, "M: P A\nk: BAT\ns: SW 0\nt: SW 0\nu: SW 0\n=\nMMMMMMMMM\n |.-. |\n || | |\n |.*. |\n"
             " | |  |\nkkku  ts\nkkku  ts\n       |\n       !\n");
    CHECK(refused(b, "feeds nothing"));
    /* the design rules: the board above reads, but its DETONATE is a lone switch */
    BOARD(rows[0], rows[1], rows[2], R3);
    char err[160] = "";
    CHECK(df_parse(b, &D, NULL, 0) && !df_design(&D, err, sizeof err) && strstr(err, "straight from a source"));
#undef R3
#undef BOARD
}

/* two layers: POWER the battery; A switch t; DETONATE switch s, its trace running under t's on the bottom layer
 * (through two vias): crossing is not joining */
static const char *CROSS =
    "M: P A\nk: BAT\nt: SW 0\ns: SW 0\n=\n"
    "MMMMMMMMM\n"
    " |   |\n"
    " | o | o\n"
    " | | | |\n"
    "kkk| t |\n"
    "kkk| t s\n"
    "   !   s\n"
    "=\n"
    "MMMMMMMMM\n"
    "\n"
    "   o---o\n"
    "\n"
    "kkk  t\n"
    "kkk  t s\n"
    "       s\n";

static void values(void)
{
    char err[160] = "";
    CHECK(df_parse(CROSS, &D, err, sizeof err));
    if (err[0]) fprintf(stderr, "  CROSS: %s\n", err);
    CHECK(D.layers == 2 && D.via[2][3] == 1 && D.via[2][7] == 1);
    df_load(&G, &D, -1, 1);
    CHECK(G.v.powered && !G.v.disarm && !G.v.det);
    CHECK(D.nsw == 2 && D.ncut == 0);
    CHECK(df_script(&G, "s1") && G.over == DF_WON && df_stars(&G) == 3);
    df_restart(&G);
    CHECK(df_play(&G, (df_move){DF_MFLIP, 1}) == DF_LOST);   /* s runs under t's trace, to DETONATE */
    CHECK(!df_undo(&G));                                      /* blown: no undo */
    df_restart(&G);
    /* a junction: switch s feeds A and B through the dot; t feeds DETONATE */
    static const char *JUNC =
        "M: P A B\nk: BAT\nt: SW 0\ns: SW 0\n=\n"
        "MMMMMMMMM\n"
        " |   | |\n"
        " |   .*.\n"
        " | t  |\n"
        "kkkt  s\n"
        "kkk|  s\n"
        "   !\n";
    CHECK(df_parse(JUNC, &D, err, sizeof err));
    df_load(&G, &D, -1, 1);
    CHECK(!G.v.win && !G.v.det);
    df_state st = G.start;
    CHECK(df_move_do(&G.D, &st, (df_move){DF_MFLIP, 0}, NULL) == DF_LOST);
    CHECK(df_script(&G, "s2") && G.over == DF_WON);
    /* a cable: the battery's trace feeds POWER through cable 1 (its direction found from the board); cut: POWER out */
    static const char *CAB =
        "M: P A\nk: BAT\ns: SW 0\nt: SW 0\n=\n"
        "MMMMMMMMM\n"
        " |   |\n"
        " 1   |\n"
        "     |\n"
        " 1   |\n"
        " |   | t\n"
        "kkk  s t\n"
        "kkk  s |\n"
        "       !\n";
    CHECK(df_parse(CAB, &D, err, sizeof err));
    CHECK(D.ncut == 1 && D.cg[0].ay > D.cg[0].by);           /* fed from the lower pad */
    df_load(&G, &D, -1, 1);
    CHECK(G.v.powered);
    CHECK(df_script(&G, "c1") && G.over == DF_WON && !G.v.powered);
    df_restart(&G);
    CHECK(df_play(&G, (df_move){DF_MFLIP, 0}) == DF_LOST);   /* (switch 1 feeds DETONATE) */
    df_restart(&G);
    CHECK(df_play(&G, (df_move){DF_MCUT, 0}) == DF_WON);
    CHECK(df_play(&G, (df_move){DF_MCUT, 0}) < 0);
    /* a flip-flop on s1 into A: s1 up turns it to 1 (won); at 1, s1 up turns it back */
    static const char *FF =
        "M: P A\nk: BAT\ns: SW 0\nt: SW 0\nf: FF 0 ^\n=\n"
        "MMMMMMMMM\n"
        " |  |\n"
        " | fff\n"
        " | fff\n"
        " |  |\n"
        "kkk s  t\n"
        "kkk s  t\n"
        "       |\n"
        "       !\n";
    CHECK(df_parse(FF, &D, err, sizeof err));
    if (err[0]) fprintf(stderr, "  FF: %s\n", err);
    CHECK(D.nff == 1);
    df_load(&G, &D, -1, 1);
    CHECK(df_play(&G, (df_move){DF_MFLIP, 0}) == DF_WON);
    st = G.start;
    st.ff = 1;
    CHECK(df_move_do(&G.D, &st, (df_move){DF_MFLIP, 0}, NULL) == DF_SAFE && st.ff == 0);
    CHECK(df_move_do(&G.D, &st, (df_move){DF_MFLIP, 0}, NULL) == DF_SAFE && st.ff == 0);   /* falling: nothing */
    CHECK(df_move_do(&G.D, &st, (df_move){DF_MFLIP, 0}, NULL) == DF_WON && st.ff == 1);
    /* a capacitor of 3 fed by a switch into DETONATE: left charging, it blows on the third tick; off empties it */
    static const char *CAP =
        "M: P A\nk: BAT\ns: SW 0\nt: SW 0\nc: CAP 3 ^\n=\n"
        "MMMMMMMMM\n"
        " |  |  .-!\n"
        " |  |  |\n"
        " |  | ccc\n"
        " |  | ccc\n"
        " |  |  |\n"
        "kkk t  s\n"
        "kkk t  s\n";
    CHECK(df_parse(CAP, &D, err, sizeof err));
    df_load(&G, &D, -1, 1);
    CHECK(G.D.ncap == 1 && G.D.nsw == 2);
    int sc = G.D.p[G.D.sw[0]].x > G.D.p[G.D.sw[1]].x ? 0 : 1;   /* (the capacitor's switch) */
    CHECK(df_play(&G, (df_move){DF_MFLIP, (uint8_t)sc}) == DF_SAFE);
    CHECK(df_pass(&G) == DF_SAFE && G.s.ch[0] == 1 && df_pass(&G) == DF_SAFE && df_pass(&G) == DF_LOST);
    df_restart(&G);
    CHECK(df_play(&G, (df_move){DF_MFLIP, (uint8_t)sc}) == DF_SAFE && df_pass(&G) == DF_SAFE && df_pass(&G) == DF_SAFE);
    CHECK(df_play(&G, (df_move){DF_MFLIP, (uint8_t)sc}) == DF_SAFE && df_pass(&G) == DF_SAFE && G.s.ch[0] == 0);
    df_move m;
    CHECK(df_hint(&G, &m) && m.kind == DF_MFLIP && m.idx == !sc);
    /* the board timer of 2 into A: waiting wins, the hint says wait */
    static const char *TMR =
        "M: P A\nk: BAT\nz: TIMER 2\ns: SW 0\n=\n"
        "MMMMMMMMM\n"
        " |  |\n"
        " |  |\n"
        " | zzz\n"
        " | zzz\n"
        "kkk    s\n"
        "kkk    s\n"
        "       |\n"
        "       !\n";
    CHECK(df_parse(TMR, &D, err, sizeof err));
    df_load(&G, &D, -1, 0);
    CHECK(df_hint(&G, &m) && m.kind == DF_MWAIT);
    CHECK(df_pass(&G) == DF_SAFE && df_pass(&G) == DF_WON);
    if (err[0]) fprintf(stderr, "  %s\n", err);
}

static void levels(void)
{
    int seen[DF_CHAPTERS][4] = {{0}}, n = 0;
    for (int i = 0; i < DF_LEVELS; i++) {
        char err[160];
        if (!df_levels[i]) { fprintf(stderr, "level %d: missing\n", i + 1); fails++; continue; }
        n++;
        if (!df_parse(df_levels[i], &D, err, sizeof err)) { fprintf(stderr, "level %d: %s\n", i + 1, err); fails++; continue; }
        if (!df_design(&D, err, sizeof err)) { fprintf(stderr, "level %d: %s\n", i + 1, err); fails++; }
        CHECK(df_open(&G, i));
        CHECK(!G.v.det && !G.v.win);
        int par = df_solve(&G.D, &G.s, NULL, NULL);
        if (par != df_pars[i] || par <= 0) { fprintf(stderr, "level %d: par %d, stored %d\n", i + 1, par, df_pars[i]); fails++; }
        df_rating r;
        CHECK(df_rate(&G.D, &G.s, &r) == 1);
        /* never obvious from the fourth level of a chapter on: a first move that blows or leads nowhere, an order
         * of the best moves that loses, or time that matters */
        if (i % DF_PER_CHAPTER >= 3 && r.lose_first + r.dead_first == 0 && !(r.orders >= 2 && r.ways < r.orders) &&
            !r.timing) {
            fprintf(stderr, "level %d: obvious\n", i + 1);
            fails++;
        }
        CHECK(df_pars[i] >= 1 && df_pars[i] <= 8);
        CHECK(r.lose_first + r.dead_first < r.moves_first);
        int k = follow_hints(&G, 200);
        if (!(G.over == DF_WON && k == par && df_stars(&G) == 2)) { fprintf(stderr, "level %d: hints\n", i + 1); fails++; }
        CHECK(df_open(&G, i) && df_script(&G, "=") && G.over == DF_WON && G.nh == par && df_stars(&G) == 3);
        CHECK(G.D.layers == (i < 15 ? 1 : 2));  /* (one layer for the first fifteen, then two) */
        int c = df_chapter(i);
        if (G.D.ncut) seen[c][0] = 1;
        if (G.D.nff) seen[c][1] = 1;
        if (G.D.ncap) seen[c][2] = 1;
        if (G.D.timer >= 0) seen[c][3] = 1;
    }
    CHECK(!seen[0][0] && !seen[0][1] && !seen[0][2] && !seen[0][3]);   /* chapter 1: switches and gates only */
    CHECK(seen[1][0]);                                                  /* 2: cables */
    CHECK(seen[2][1]);                                                  /* 3: flip-flops */
    CHECK(seen[3][2]);                                                  /* 4: capacitors */
    CHECK(seen[4][3]);                                                  /* 5: the board timer */
    fprintf(stderr, "defuse: %d levels checked\n", n);
}

/* a hint late in the countdown: what it leads to fits in the time left */
static void late_hints(void)
{
    int asked = 0;
    for (int i = 0; i < DF_LEVELS; i++)
        for (int left = 1; left <= 8; left++) {
            df_move m;
            CHECK(df_open(&G, i));
            while (!G.over && G.D.secs - G.ticks > left) df_pass(&G);
            if (G.over || !df_hint(&G, &m)) continue;
            asked++;
            follow_hints(&G, 200);
            CHECK(G.over == DF_WON && G.ticks <= G.D.secs);
        }
    CHECK(asked > 0);
}

static void random_play(void)
{
    for (int z = 0; z < DF_RANDOM; z++) {
        double worst = 0, sum = 0;
        int n = 10, made = 0, pmin = 99, pmax = 0;
        for (int s = 1; s <= n; s++) {
            clock_t t = clock();
            int ok = df_random(&G, z, (uint32_t)s * 7777u);
            double ms = (clock() - t) * 1000.0 / CLOCKS_PER_SEC;
            sum += ms;
            if (ms > worst) worst = ms;
            if (!ok) continue;
            made++;
            CHECK(!G.v.det && !G.v.win && G.par > 0);
            char err[160];                      /* (no trace to nowhere, no spare part: df_parse; DETONATE from logic) */
            if (!df_design(&G.D, err, sizeof err)) { fprintf(stderr, "random %d seed %d: %s\n", z, s, err); fails++; }
            CHECK(df_solve(&G.D, &G.s, NULL, NULL) == G.par);
            if (G.par < pmin) pmin = G.par;
            if (G.par > pmax) pmax = G.par;
            CHECK(df_script(&G, "=") && G.over == DF_WON);
            static df_game H;
            CHECK(df_random(&H, z, (uint32_t)s * 7777u) && H.start.sw == G.start.sw && H.D.nnets == G.D.nnets &&
                  !memcmp(H.D.map, G.D.map, sizeof H.D.map));
        }
        CHECK(made == n);
        fprintf(stderr, "defuse: random %d: pars %d..%d, %.1f ms on average, %.1f at most\n", z, pmin, pmax, sum / n,
                worst);
        CHECK(worst < 3000);
    }
}

/* every board of random play: it reads, it is not over as it begins, its par is right */
static void pool(void)
{
    for (int z = 0; z < DF_RANDOM; z++)
        for (int k = 0; k < DF_POOL; k++) {
            char err[160] = "";
            if (!df_parse(df_pool[z][k], &D, err, sizeof err) || !df_design(&D, err, sizeof err)) {
                fprintf(stderr, "pool %d board %d: %s\n", z, k, err);
                fails++;
                continue;
            }
            df_load(&G, &D, -1, df_pool_pars[z][k]);
            CHECK(!G.v.det && !G.v.win && G.par > 0 && df_solve(&G.D, &G.s, NULL, NULL) == G.par);
        }
}

/* left alone, no bomb blows before DF_FLOOR seconds, and after that long, or half of its time, each can still be won at
 * a move a second (df_fair); a level till half of its time whatever blows it; the hint knows the way at the last
 * second too, and it wins */
static void fair_one(const char *what, int n)
{
    int alone, last;
    if (!df_fair(&G.D, &alone, &last)) {
        fprintf(stderr, "%s %d: it blows by itself after %d s, lost after %d s\n", what, n, alone, last);
        fails++;
    }
    CHECK(alone >= DF_FLOOR && alone <= G.D.secs);
    CHECK(last >= (G.level >= 0 || alone < G.D.secs ? (alone + 1) / 2 : DF_FLOOR));
    for (int t = 0; t < last && !G.over; t++) df_pass(&G);
    if (!G.over) follow_hints(&G, 200);
    CHECK(G.over == DF_WON);
}

static void fair(void)
{
    clock_t t = clock();
    for (int i = 0; i < DF_LEVELS; i++)
        if (df_open(&G, i)) fair_one("level", i + 1);
    for (int z = 0; z < DF_RANDOM; z++)
        for (int k = 0; k < DF_POOL; k++) {
            CHECK(df_parse(df_pool[z][k], &D, NULL, 0));
            df_load(&G, &D, -1, df_pool_pars[z][k]);
            fair_one("random board", z * DF_POOL + k);
        }
    fprintf(stderr, "defuse: a fair time on every board, %.0f ms\n", (clock() - t) * 1000.0 / CLOCKS_PER_SEC);
}

/* the stamps a game is kept with: each board its own, the same each time */
static void stamps(void)
{
    static uint32_t h[DF_LEVELS + DF_RANDOM * DF_POOL];
    int n = 0;
    for (int i = 0; i < DF_LEVELS; i++) { CHECK(df_open(&G, i) && G.board == -1); h[n++] = df_stamp(&G); }
    for (int b = 0; b < DF_RANDOM * DF_POOL; b++) { G.level = -1, G.board = b; h[n++] = df_stamp(&G); }
    for (int i = 0; i < n; i++)
        for (int j = 0; j < i; j++) CHECK(h[i] != h[j]);
    CHECK(df_random(&G, 2, 12345) && G.board >= 2 * DF_POOL && G.board < 3 * DF_POOL);
    CHECK(df_stamp(&G) == h[DF_LEVELS + G.board]);
    CHECK(df_open(&G, 30) && df_was_other(&G) && df_open(&G, 31) && !df_was_other(&G));
}

int main(void)
{
    validator();
    values();
    levels();
    late_hints();
    pool();
    fair();
    stamps();
    random_play();
    if (fails) {
        fprintf(stderr, "defuse: %d failures\n", fails);
        return 1;
    }
    fprintf(stderr, "defuse: ok\n");
    return 0;
}
