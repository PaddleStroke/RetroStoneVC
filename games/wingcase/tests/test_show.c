/*
 * Wingcase: the stump show's rules and balance, alone (src/show.c with the real data). Prints a table; fails when a species or a person is
 * out of its band.
 *   wingcase_show [-v]
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 */
#include "show.h"
#include "assets.h"
#include <stdio.h>
#include <string.h>

static int fail, verbose;
static void check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) fail = 1;
}

/* one who only presses the strongest move and never looks */
#define MASHER 9
static int strongest(const show *s)
{
    int best = ACT_REST, bp = 0;
    for (int a = 0; a < ACT_REST; a++) {
        int p = show_can(s, 0, a) ? mv[sp[s->g[0][s->cur[0]].sp].moves[a]].power : 0;
        if (p > bp) { bp = p; best = a; }
    }
    return best;
}

/* a whole show: the player's side by show_bot(level); returns 1 when it wins */
static int rounds_total, shows_total, longest;
static int used[MV_COUNT];
static int now_sky, home = -1;
static int play(const uint8_t *a, const uint8_t *h, int n, const uint8_t *b, int m, int bh, int clever, int moon, int level, uint32_t seed)
{
    show s;
    sh_round r;
    show_start(&s, a, h, n, b, m, bh, clever, moon, home, seed);
    s.sky = (uint8_t)now_sky;
    while (s.result == SHOW_ON) {
        show_plan(&s);
        int act = level == MASHER ? strongest(&s) : show_bot(&s, level);
        if (!show_can(&s, 0, act)) { printf("FAIL the bot does what it cannot\n"); fail = 1; return 0; }
        show_round(&s, act, &r);
        used[r.s[0].mv]++;
        for (int k = 0; k < 2; k++)
            if (s.result == SHOW_ON && s.g[k][s.cur[k]].nerve <= 0) show_send(&s, k, show_next(&s, k));
    }
    rounds_total += s.round;
    shows_total++;
    if (s.round > longest) longest = s.round;
    return s.result == SHOW_WON;
}

#define GAMES 40
int main(int argc, char **argv)
{
    char line[160];
    verbose = argc > 1 && !strcmp(argv[1], "-v");
    check(show_beats(FAM_STRENGTH, FAM_DISPLAY) && show_beats(FAM_DISPLAY, FAM_SPEED) && show_beats(FAM_SPEED, FAM_STRENGTH) &&
          !show_beats(FAM_DISPLAY, FAM_STRENGTH) && !show_beats(FAM_SPEED, FAM_SPEED) && !show_beats(FAM_STRENGTH, FAM_CALM), "strength > display > speed > strength");
    /* every species against every other, both ways round (the player's side sees postures, so the two sides are averaged) */
    int N = SP_COUNT, wins[SP_COUNT] = {0}, games[SP_COUNT] = {0};
    static int mu[SP_COUNT][SP_COUNT];
    const uint8_t h1[3] = {1, 1, 1};
    for (int moon = 0; moon < 2; moon++)
        for (int a = 0; a < N; a++)
            for (int b = 0; b < N; b++) {
                if (a == b) continue;
                uint8_t A = (uint8_t)a, B = (uint8_t)b;
                for (int k = 0; k < GAMES; k++) {
                    int w = play(&A, h1, 1, &B, 1, 1, 1, moon, 3, (uint32_t)(k * 7919 + a * 131 + b * 17 + moon + 1));
                    mu[a][b] += w;
                    wins[a] += w; games[a]++;
                    wins[b] += !w; games[b]++;
                }
            }
    int lo = 100, hi = 0;
    printf("  species against species (win %%, both sides, day and night)\n");
    for (int a = 0; a < N; a++) {
        int p = wins[a] * 100 / games[a], best = 0, worst = 100, bi = 0, wi = 0;
        for (int b = 0; b < N; b++) {
            if (a == b) continue;
            int q = (mu[a][b] + 2 * GAMES - mu[b][a]) * 100 / (4 * GAMES);
            if (q > best) { best = q; bi = b; }
            if (q < worst) { worst = q; wi = b; }
        }
        printf("    %-26s %3d   best %3d against %-22s worst %3d against %s\n", sp[a].name, p, best, sp[bi].name, worst, sp[wi].name);
        if (p < lo) lo = p;
        if (p > hi) hi = p;
    }
    snprintf(line, sizeof line, "every species wins between 35 and 65 %% (%d .. %d)", lo, hi);
    check(lo >= 35 && hi <= 65, line);
    /* nobody beats everybody: each species has a match it loses more often than not */
    int kings = 0;
    for (int a = 0; a < N; a++) {
        int loses = 0;
        for (int b = 0; b < N; b++) if (a != b && mu[a][b] + 2 * GAMES - mu[b][a] < 2 * GAMES) loses++;
        if (loses < 3) { kings++; printf("    %s loses to only %d\n", sp[a].name, loses); }
    }
    check(!kings, "every species has at least three it loses to more often than not");
    /* the moves: a good player uses each of them */
    int dead = 0;
    for (int i = 0; i < MV_COUNT; i++) {
        if (verbose) printf("    %-16s %d\n", mv[i].name, used[i]);
        if (i != MV_REST && used[i] < 60) { dead++; printf("    hardly used: %s (%d)\n", mv[i].name, used[i]); }
    }
    check(dead == 0, "no useless move");
    /* the people of the story, with a team a player may have by then: at random, casual, good */
    static const struct { int who, moon, n, lo1, hi1; uint8_t team[2][3]; } P[] = {
        {WHO_FERN, 0, 1, 70, 99, {{SP_LADYBIRD, 0, 0}, {SP_LADYBIRD, 0, 0}}},
        {WHO_REED, 0, 2, 50, 96, {{SP_LADYBIRD, SP_BUMBLEBEE, 0}, {SP_GRASSHOPPER, SP_PEACOCK, 0}}},
        {WHO_CLOVER, 0, 2, 50, 96, {{SP_LADYBIRD, SP_GRASSHOPPER, 0}, {SP_PEACOCK, SP_BURNET, 0}}},
        {WHO_MOSS, 1, 3, 40, 90, {{SP_LADYBIRD, SP_BUMBLEBEE, SP_PEACOCK}, {SP_HAWKMOTH, SP_CRICKET, SP_CHAFER}}},
        {WHO_TEASEL, 0, 3, 35, 92, {{SP_BUMBLEBEE, SP_HOVERFLY, SP_LADYBIRD}, {SP_DRAGONFLY, SP_STAG, SP_GRASSHOPPER}}},
        /* the other places: one team brought along, one of three from here (not a chosen one: it may be a bad one, then another helps) */
        {WHO_BRYONY, 0, 2, 20, 97, {{SP_STAG, SP_BUMBLEBEE, 0}, {SP_WOODANT, SP_SNAKEFLY, 0}}},
        {WHO_BURDOCK, 1, 3, 20, 97, {{SP_HAWKMOTH, SP_CRICKET, SP_STAG}, {SP_PEPPERED, SP_SEXTON, SP_HORNET}}},
        {WHO_LINDEN, 0, 3, 20, 97, {{SP_DRAGONFLY, SP_STAG, SP_BUMBLEBEE}, {SP_HORNET, SP_EMPEROR, SP_SPECKLED}}},
        {WHO_CRESS, 0, 2, 20, 97, {{SP_HORNET, SP_EMPEROR, 0}, {SP_DEMOISELLE, SP_MAYFLY, 0}}},
        {WHO_SEDGE, 0, 3, 20, 97, {{SP_HORNTAIL, SP_DRAGONFLY, SP_LADYBIRD}, {SP_WHIRLIGIG, SP_DEMOISELLE, SP_DIVINGBEETLE}}},
        {WHO_RYE, 0, 3, 20, 97, {{SP_STAG, SP_SPECKLED, SP_SNAKEFLY}, {SP_GOLDENRING, SP_BACKSWIMMER, SP_CADDIS}}},
        {WHO_BROOM, 0, 2, 20, 97, {{SP_GOLDENRING, SP_MUSKBEETLE, 0}, {SP_SANDWASP, SP_FIELDCRICKET, 0}}},
        {WHO_HEATHER, 0, 3, 20, 97, {{SP_BURNET, SP_HORNTAIL, SP_WATERSCORPION}, {SP_GRAYLING, SP_MANTIS, SP_VELVETANT}}},
        {WHO_THRIFT, 0, 3, 20, 97, {{SP_EMPEROR, SP_STAG, SP_BUMBLEBEE}, {SP_TIGERBEETLE, SP_GARDENTIGER, SP_POTTERWASP}}},
        {WHO_IVY, 1, 3, 20, 97, {{SP_GARDENTIGER, SP_CRICKET, SP_GOLDENRING}, {SP_EARWIG, SP_LACEWING, SP_COCKROACH}}},
        {WHO_BASIL, 1, 3, 20, 97, {{SP_HAWKMOTH, SP_ANTLION, SP_HORNET}, {SP_FIREBUG, SP_CRANEFLY, SP_REDUNDERWING}}},
        {WHO_RUE, 1, 3, 20, 97, {{SP_GLOWWORM, SP_PEPPERED, SP_MANTIS}, {SP_COMMONWASP, SP_HOUSECRICKET, SP_LEAFCUTTER}}},
        {WHO_SAFFRON, 1, 3, 20, 97, {{SP_STAG, SP_POPLARHAWK, SP_SANDWASP}, {SP_REDUNDERWING, SP_VAPOURER, SP_COMMONWASP}}}};
    static const uint8_t h0[3] = {0, 0, 0}, h2[3] = {1, 1, 1};
    printf("  the people (win %% of a player at random, casual, good; rounds of a casual show)\n");
    for (unsigned i = 0; i < sizeof P / sizeof P[0]; i++) {
        const foe_def *f = &foes[P[i].who];
        home = P[i].who < WHO_BRYONY ? -1 : P[i].who < WHO_CRESS ? AREA_WOOD : P[i].who < WHO_BROOM ? AREA_STREAM : P[i].who < WHO_IVY ? AREA_HEATH : AREA_TOWN;
        now_sky = P[i].who < WHO_BRYONY ? SKY_NONE : P[i].who < WHO_CRESS ? SKY_RAIN : P[i].who < WHO_BROOM ? SKY_WIND : P[i].who < WHO_IVY ? SKY_SUN : 1 + (int)i % 3;
        for (int t = 0; t < 2; t++) {
            int w[3] = {0};
            for (int lv = 0; lv < 3; lv++) {
                rounds_total = shows_total = longest = 0;
                for (int k = 0; k < 400; k++)
                    w[lv] += play(P[i].team[t], P[i].who > WHO_DOT ? h2 : P[i].who == WHO_TEASEL ? h1 : h0, P[i].n, f->team, f->n, f->hearts, f->clever, P[i].moon, lv, (uint32_t)(k * 104729 + 3));
                if (lv == 1) snprintf(line, sizeof line, "%d.%d rounds, at most %d", rounds_total / shows_total, rounds_total * 10 / shows_total % 10, longest);
            }
            printf("    person %d, team %d: %3d %3d %3d   %s\n", P[i].who, t, w[0] / 4, w[1] / 4, w[2] / 4, line);
            snprintf(line, sizeof line, "person %d team %d: a casual player wins %d %% (%d .. %d), a good one more", P[i].who, t, w[1] / 4, P[i].lo1, P[i].hi1);
            check(w[1] / 4 >= P[i].lo1 && w[1] / 4 <= P[i].hi1 && w[2] >= w[1] && w[0] <= w[1], line);
        }
    }
    /* any three insects against the big shows: no species that every team needs, and none that spoils it */
    static const int big[5] = {WHO_TEASEL, WHO_LINDEN, WHO_RYE, WHO_THRIFT, WHO_SAFFRON};
    enum { TEAMS = 1500, EACH = 4 };
    static int won_with[SP_COUNT], with[SP_COUNT];
    int all_w = 0, all_g = 0, mash = 0, top = 0, low = 0, sl = 100, sh = 0, si = 0, ti = 0;
    rs_rng dice;
    rs_rng_seed(&dice, 77);
    home = -1;
    for (int t = 0; t < TEAMS; t++) {
        uint8_t T[3];
        T[0] = (uint8_t)rs_rng_range(&dice, N);
        do T[1] = (uint8_t)rs_rng_range(&dice, N); while (T[1] == T[0]);
        do T[2] = (uint8_t)rs_rng_range(&dice, N); while (T[2] == T[0] || T[2] == T[1]);
        int w = 0;
        for (int b = 0; b < 5; b++) {
            const foe_def *f = &foes[big[b]];
            now_sky = b ? b - 1 : SKY_NONE;
            for (int k = 0; k < EACH; k++) {
                w += play(T, h2, 3, f->team, f->n, f->hearts, f->clever, b == 4, 1, (uint32_t)(t * 31 + k * 7 + b + 1));
                mash += play(T, h2, 3, f->team, f->n, f->hearts, f->clever, b == 4, MASHER, (uint32_t)(t * 31 + k * 7 + b + 1));
            }
        }
        if (w == 5 * EACH) top++;
        if (w * 4 < 5 * EACH) low++;
        all_w += w;
        all_g += 5 * EACH;
        for (int i = 0; i < 3; i++) { with[T[i]] += 5 * EACH; won_with[T[i]] += w; }
    }
    for (int i = 0; i < N; i++) {
        int p = won_with[i] * 100 / (with[i] ? with[i] : 1);
        if (verbose) printf("    with %-26s %d\n", sp[i].name, p);
        if (p < sl) { sl = p; si = i; }
        if (p > sh) { sh = p; ti = i; }
    }
    printf("  %d random teams of three against the five big shows, casual: %d %% won, %d teams won all 20, %d fewer than 5\n", TEAMS, all_w * 100 / all_g, top, low);
    snprintf(line, sizeof line, "no species a team needs or must not have (with %s %d %%, with %s %d %%)", sp[si].name, sl, sp[ti].name, sh);
    check(sl >= all_w * 100 / all_g - 24 && sh <= all_w * 100 / all_g + 24, line);
    snprintf(line, sizeof line, "who only presses the strongest move wins less (%d %%) than who looks (%d %%)", mash * 100 / all_g, all_w * 100 / all_g);
    check(mash * 100 / all_g + 20 <= all_w * 100 / all_g, line);
    printf(fail ? "wingcase show: FAILED\n" : "wingcase show: all passed\n");
    return fail;
}
