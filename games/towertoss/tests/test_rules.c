/*
 * Gibbon Gongs: the solver, the rules and the levels, alone (no console): make towertoss-check.
 *   towertoss_rules               the quick checks: stacks stand, nothing jitters or sinks in, bodies fall asleep, the same throw
 *                                 gives the same fall (a golden hash: every platform the same), throws and abilities, and every
 *                                 level: a minute untouched, room in the solver, three stars by its recorded throws (solutions.h)
 *   towertoss_rules --rates G [FROM TO]   the bot plays every level G times, a hand's errors in every throw: how often it wins
 *   towertoss_rules --solve [FROM TO]     finds three-star throws, printed as lines of solutions.h
 *   towertoss_rules --cost                what a frame costs here, everything falling
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
 */
#define TT_LEVEL_NAMES
#include "game.h"
#include "levels.h"
#include "solutions.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int fail;
static tt_world W, V;
static void check(int ok, const char *what) { printf("  %s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fail = 1; }

static uint32_t hash_of(const tt_phys *p, uint32_t h)
{
    for (int i = 0; i < p->n; i++) {
        const int32_t v[4] = {p->b[i].shape, p->b[i].x, p->b[i].y, (int32_t)p->b[i].a};
        for (int k = 0; k < 4; k++) h = (h ^ (uint32_t)v[k]) * 16777619u;
    }
    return h;
}

/* the farthest any body went, in 1/100 px */
static int moved(const tt_phys *a, const tt_phys *b, int from)
{
    int most = 0;
    for (int i = from; i < a->n; i++) {
        int d = (abs(a->b[i].x - b->b[i].x) + abs(a->b[i].y - b->b[i].y)) / 656;
        if (a->b[i].shape != b->b[i].shape) d = 99999;
        if (d > most) most = d;
    }
    return most;
}

static int put(tt_phys *p, int x, int y, int w, int h, int d) { return tt_add_box(p, x * TT_ONE, y * TT_ONE, 0, w, h, d); }
static void ground(tt_phys *p) { tt_phys_init(p, GRAVITY); put(p, 160, 220, 600, 32, 0); }

static void solver(void)
{
    static tt_phys P, Q;
    char s[160];
    ground(&P);
    for (int i = 0; i < 10; i++) put(&P, 160, 196 - i * 16, 16, 16, 256);
    int t = 0;
    for (; t < 600 && tt_awake(&P); t++) tt_step(&P);
    snprintf(s, sizeof s, "ten cubes on each other stand, asleep after %d frames (top %d px over the ground)", t, 204 - P.b[10].y / TT_ONE);
    check(t < 120 && abs(P.b[10].x - 160 * TT_ONE) < TT_ONE && P.b[10].y < 54 * TT_ONE, s);
    ground(&P);
    for (int f = 0; f < 5; f++) put(&P, 144, 192 - f * 32, 8, 24, 130), put(&P, 176, 192 - f * 32, 8, 24, 130), put(&P, 160, 176 - f * 32, 48, 8, 230);
    for (int i = 0; i < 60; i++) tt_step(&P);
    for (int i = 1; i < P.n; i++) P.b[i].asleep = 0;
    Q = P;
    for (int i = 0; i < 3600; i++) {                    /* never allowed to sleep: what does the solver do by itself? */
        tt_step(&P);
        for (int k = 1; k < P.n; k++) P.b[k].quiet = 0;
    }
    snprintf(s, sizeof s, "five storeys kept awake for a minute move by %d/100 px", moved(&P, &Q, 1));
    check(moved(&P, &Q, 1) < 60, s);
    int stood = 0;                                      /* on one corner: it goes over, whichever it is */
    for (int k = 0; k < 4; k++) {
        ground(&P);
        int b = tt_add_box(&P, 160 * TT_ONE, 204 * TT_ONE - 1019500, TT_DEG(45 + 90 * k), 22, 22, 256);
        for (t = 0; t < 600; t++) { tt_step(&P); if (P.b[b].asleep) break; }
        uint32_t q = P.b[b].a % TT_DEG(90);
        stood += !P.b[b].asleep || (q > TT_DEG(2) && q < TT_DEG(88));
    }
    check(!stood, "a box set down on its corner does not stay there");
    ground(&P);                                         /* tunnelling: the fastest fruit against the thinnest plank */
    int through = 0;
    for (int k = 0; k < 64; k++) {
        ground(&P);
        put(&P, 160, 120, 8, 168, 0);
        int b = tt_add_ball(&P, (60 + k) * TT_ONE, 100 * TT_ONE, 7, 700);
        P.b[b].vx = TT_VONE * 9;
        for (int i = 0; i < 60; i++) { tt_step(&P); if (P.b[b].x > 160 * TT_ONE) through++; }
    }
    check(!through, "a fruit at 9 px a frame never goes through a plank of 8 px");
    ground(&P);                                         /* a heap: nothing is left inside anything */
    uint32_t r = 5;
    for (int i = 0; i < 40; i++) r = r * 1103515245u + 12345u, tt_add_box(&P, (100 + (int)(r >> 16) % 120) * TT_ONE, (180 - i * 14) * TT_ONE, r, 8 + 8 * (i % 5), 8 + 8 * (i % 2), 230);
    for (t = 0; t < 1800 && tt_awake(&P); t++) tt_step(&P);
    int deep = 0;
    for (int i = 0; i < P.nc; i++)
        for (int k = 0; k < P.c[i].n; k++) if (P.c[i].p[k].sep < deep) deep = P.c[i].p[k].sep;
    snprintf(s, sizeof s, "forty boxes dropped in a heap lie still after %d frames, at most %d/100 px into each other", t, -deep / 656);
    check(t < 1500 && deep > -TT_ONE && !P.lost, s);
    uint32_t h = hash_of(&P, 2166136261u);
    snprintf(s, sizeof s, "... and the same heap on every machine (%08x)", h);
    check(h == GOLDEN_HEAP, s);
}

/* ropes, hinges, ice, boulders */
static void moving(void)
{
    static tt_phys P;
    char s[160];
    ground(&P);                                         /* a swing with a box on it, pushed */
    int hook = put(&P, 160, 60, 80, 8, 0), plank = put(&P, 160, 120, 60, 8, 230), load = put(&P, 160, 105, 22, 22, 230);
    tt_add_rope(&P, hook, 136 * TT_ONE, 64 * TT_ONE, plank, 136 * TT_ONE, 116 * TT_ONE);
    tt_add_rope(&P, hook, 184 * TT_ONE, 64 * TT_ONE, plank, 184 * TT_ONE, 116 * TT_ONE);
    int32_t len = P.r[0].len, y0 = P.b[plank].y, most = 0, far = 0;
    for (int i = 0; i < 600; i++) tt_step(&P);
    snprintf(s, sizeof s, "a plank with a load hangs still from two ropes (%d/100 px lower)", (P.b[plank].y - y0) / 656);
    check(abs(P.b[plank].y - y0) < TT_ONE && P.b[plank].asleep && P.nr == 2, s);
    P.b[plank].asleep = P.b[load].asleep = 0;
    P.b[plank].vx = TT_VONE * 3;
    int t = 0;
    for (; t < 3000 && (t < 10 || tt_awake(&P)); t++) {
        tt_step(&P);
        for (int i = 0; i < P.nr; i++) if (P.rc[i].p[0].sep < most) most = P.rc[i].p[0].sep;
        if (abs(P.b[plank].x - 160 * TT_ONE) > far) far = abs(P.b[plank].x - 160 * TT_ONE);
    }
    snprintf(s, sizeof s, "pushed, it swings %d px far and comes to rest after %d frames; a rope of %d px never stretches by more than %d/100 px", far / TT_ONE, t, len / TT_ONE, -most / 656);
    check(far > 8 * TT_ONE && t < 1800 && most > -TT_ONE / 2, s);
    tt_cut(&P, 0);
    for (int i = 0; i < 120; i++) tt_step(&P);
    check(P.nr == 1 && P.b[plank].y > y0 + 10 * TT_ONE, "one rope cut: the plank hangs down from the other");
    tt_cut(&P, 0);
    for (int i = 0; i < 300; i++) tt_step(&P);
    check(P.nr == 0 && P.b[plank].y > 190 * TT_ONE, "both cut: it lies on the ground");
    ground(&P);                                         /* a seesaw: level with equal loads, over with one */
    plank = put(&P, 160, 150, 100, 8, 230);
    tt_hinge(&P, plank);
    int l = put(&P, 124, 136, 20, 20, 256), r = put(&P, 196, 136, 20, 20, 256);
    for (int i = 0; i < 1800; i++) tt_step(&P);
    int level = P.b[l].y == P.b[r].y || abs(P.b[l].y - P.b[r].y) < TT_ONE;
    tt_remove(&P, l);
    for (int i = 0; i < 300; i++) tt_step(&P);
    check(level && P.b[r].y > 180 * TT_ONE && P.b[plank].x == 160 * TT_ONE && P.b[plank].y == 150 * TT_ONE, "a seesaw stays level under two equal loads, tips when one goes, and its hinge does not move");
    int way[2];                                         /* the same push on wood and on ice */
    for (int k = 0; k < 2; k++) {
        ground(&P);
        int b = put(&P, 60, 196, 24, 16, 230);
        P.b[b].fric = k ? 14 : 150;
        P.b[b].vx = TT_VONE * 2;
        for (int i = 0; i < 1200; i++) tt_step(&P);
        way[k] = P.b[b].x / TT_ONE - 60;
    }
    snprintf(s, sizeof s, "the same push: wood slides %d px, ice %d px", way[0], way[1]);
    check(way[1] > way[0] * 3, s);
    ground(&P);                                         /* a ball goes down a slope and does not sink into it */
    int slope = tt_add_box(&P, 160 * TT_ONE, 160 * TT_ONE, TT_DEG(25), 100, 8, 0), ball = tt_add_ball(&P, 130 * TT_ONE, 126 * TT_ONE, 11, 500);
    (void)slope;
    for (int i = 0; i < 150; i++) tt_step(&P);
    check(P.b[ball].x > 200 * TT_ONE && !P.lost, "a boulder rolls down a slope");
}

static void throw_one(tt_world *w, tt_shot s, int frames)
{
    tt_input in = {s.ang, s.pow, 0, 1, 0};
    int used = w->used;
    for (int t = 0; t < frames; t++) {
        tt_world_step(w, &in);
        in.let_go = 0;
        in.tap = s.tap && w->phase == PH_FLY && w->pt >= s.tap;
        if (w->phase >= PH_WON || (w->phase == PH_AIM && w->used > used)) return;
    }
}

static void rules(void)
{
    int ang, pow;
    check(!tt_aim_of(5, 5, &ang, &pow), "a finger that hardly moved throws nothing");
    check(tt_aim_of(-60, 0, &ang, &pow) && abs(ang) < 2 && pow == 57, "a pull to the left: level, 57 in a hundred");
    check(tt_aim_of(-70, 70, &ang, &pow) && ang == ANG(45) && pow == 100, "a pull down and left: 45 degrees up, full");
    int same = 1;
    for (int a = -30; a <= 80; a += 5) {                /* the pull and the throw agree to half a degree */
        int dx = -(tt_cos(TT_DEG(a)) * 70 + 8192) / 16384, dy = (tt_sin(TT_DEG(a)) * 70 + 8192) / 16384;
        if (!tt_aim_of(dx, dy, &ang, &pow) || abs(ang - ANG(a)) > 5) same = 0;
    }
    check(same, "every pull aims the other way, to a degree");
    /* the abilities, over an empty field: level 1, thrown high */
    static const char *const what[3] = {"the coconut dives", "the star fruit hops", "the durian bursts"};
    for (int f = 0; f < 3; f++) {
        int lv = 0;
        while (lv < LEVELS && LEVEL[lv].fruits[0] != f) lv++;
        tt_world_init(&W, lv), V = W;
        throw_one(&W, (tt_shot){ANG(60), 40, 20}, 40), throw_one(&V, (tt_shot){ANG(60), 40, 0}, 40);
        int ok = f == F_DURIAN ? W.ball < 0 && V.ball >= 0
                 : W.ball >= 0 && V.ball >= 0 && (f == F_COCO ? W.P.b[W.ball].y > V.P.b[V.ball].y + 20 * TT_ONE : W.P.b[W.ball].y < V.P.b[V.ball].y - 10 * TT_ONE);
        check(ok, what[f]);
    }
    tt_world_init(&W, 0);
    for (int k = 0; k < LEVEL[0].nf; k++) throw_one(&W, (tt_shot){ANG(80), 5, 0}, 2000);
    check(W.phase == PH_LOST && W.rung == 0, "all fruits thrown at nothing: lost, the gong sleeps on");
}

/* the hand that shows a fruit's trick: a tap there and then wakes a gong more (blind throws, every level) */
static void hand(void)
{
    static tt_world a, b;
    int shown = 0, right = 0;
    uint32_t s = 12345;
    char what[100];
    for (int l = 0; l < LEVELS; l++) {
        tt_world_init(&V, l);
        for (int k = 0; k < 12; k++) {
            tt_shot g = tt_bot_guess(&s);
            tt_input in = {g.ang, g.pow, 0, 1, 0};
            W = V;
            for (int t = 0; t < 400 && (t < 10 || W.phase == PH_FLY) && !tt_tap_helps(&W); t++) tt_world_step(&W, &in), in.let_go = 0;
            if (!tt_tap_helps(&W)) continue;
            a = b = W;
            in.tap = 1;
            tt_world_step(&b, &in);
            in.tap = 0;
            tt_world_step(&a, &in);
            for (int t = 0; t < 900 && a.phase == PH_FLY; t++) tt_world_step(&a, &in);
            for (int t = 0; t < 900 && b.phase == PH_FLY; t++) tt_world_step(&b, &in);
            int more = 0;
            for (int i = 0; i < a.gongs; i++) more += (b.rung >> i & 1) - (a.rung >> i & 1);
            shown++, right += more > 0;
        }
    }
    snprintf(what, sizeof what, "the hand on a fruit in flight is right: %d of %d", right, shown);
    check(shown > 50 && right * 10 >= shown * 9, what);
}

static void levels(void)
{
    char s[200];
    int still = 1, worst = 0, room = 0, pairs = 0, out = 0, solved = 0;
    uint32_t h = 2166136261u;
    for (int l = 0; l < LEVELS; l++) {
        const tt_level *L = &LEVEL[l];
        tt_world_init(&W, l);
        int at = 0;                                     /* built as drawn: it hardly settles */
        for (int i = 0; i < L->n; i++) {
            const tt_body *b = &W.P.b[W.first + i];
            int d = (abs(b->x - L->it[i].x * TT_ONE) + abs(b->y - (GROUND_Y - L->it[i].y) * TT_ONE + L->it[i].h * (TT_ONE / 2))) / 656;
            if (d > at) at = d;
        }
        V = W;
        tt_input in = {0, 0, 0, 0, 0};
        for (int i = 0; i < 60 * SEC; i++) tt_world_step(&W, &in);
        int m = moved(&W.P, &V.P, 1);
        if (m || at > 60 || W.rung || W.broken || tt_awake(&W.P)) still = 0, printf("       level %d (%s): settles %d/100, then %d/100 px, rung %d\n", l + 1, LEVEL_NAME[l], at, m, W.rung);
        if (at > worst) worst = at;
        if (W.P.n > room) room = W.P.n;
        /* its solution: three stars */
        tt_world_init(&W, l);
        for (int k = 0; k < 4 && l < (int)(sizeof SOLUTION / sizeof SOLUTION[0]) && SOLUTION[l][k].pow && W.phase == PH_AIM; k++) {
            throw_one(&W, SOLUTION[l][k], 2000);
            if (W.P.nc > pairs) pairs = W.P.nc;
        }
        if (W.phase == PH_WON && W.stars == 3) solved++;
        else printf("       level %d (%s): its throws do not give three stars (rung %d, thrown %d)\n", l + 1, LEVEL_NAME[l], W.rung, W.used);
        out += W.P.lost;
        h = hash_of(&W.P, h);
    }
    snprintf(s, sizeof s, "%d levels: each stands still for a minute untouched (it settles by %d/100 px at most, then 0), asleep, no gong woken", LEVELS, worst);
    check(still, s);
    snprintf(s, sizeof s, "they fit: %d bodies of %d at most, no contact lost", room, TT_BODIES);
    check(room < TT_BODIES && !out, s);
    snprintf(s, sizeof s, "three stars are possible in %d of %d levels (their recorded throws, played again)", solved, LEVELS);
    check(solved == LEVELS, s);
    snprintf(s, sizeof s, "all those falls end the same on every machine (%08x)", h);
    check(h == GOLDEN_LEVELS, s);
}

static int bot_game(int l, int skill, uint32_t seed, int *used)
{
    static const int tries[3] = {4, 30, 90};
    uint32_t s = seed * 2654435761u | 1;
    tt_world_init(&W, l);
    while (W.phase == PH_AIM) {
        tt_shot best = {0, 1, 0};
        int most = -1;
        for (int k = 0; k < tries[skill]; k++) {
            tt_shot g = tt_bot_guess(&s);
            int v = tt_bot_try(&W, g, NULL);
            if (v > most) most = v, best = g;
        }
        throw_one(&W, tt_bot_shake(best, &s), 2000);
    }
    *used = W.used;
    return W.phase == PH_WON ? W.stars : 0;
}

int main(int argc, char **argv)
{
    const char *mode = argc > 1 ? argv[1] : "";
    if (!strcmp(mode, "--rates")) {
        int n = argc > 2 ? atoi(argv[2]) : 10, from = argc > 3 ? atoi(argv[3]) : 0, to = argc > 4 ? atoi(argv[4]) : LEVELS;
        for (int l = from; l < to && l < LEVELS; l++) {
            int won[2] = {0, 0}, st3 = 0, all = 0, u, any = 0;
            for (int k = 0; k < n; k++) {
                int a = bot_game(l, 0, (uint32_t)(l * 1000 + k + 1), &u), b = bot_game(l, 1, (uint32_t)(l * 1000 + k + 501), &u);
                won[0] += a > 0, won[1] += b > 0, st3 += b == 3, all += a + b;
            }
            uint32_t s = 99;
            tt_world_init(&V, l);
            for (int k = 0; k < 100; k++) any += tt_bot_try(&V, tt_bot_guess(&s), NULL) >= 10000;
            printf("%3d %-18s blind throws that wake a gong %3d%%  careless bot wins %3d%%  careful %3d%%, three stars %3d%%  score %d\n", l + 1, LEVEL_NAME[l], any, won[0] * 100 / n, won[1] * 100 / n, st3 * 100 / n, all * 100 / (6 * n));
            fflush(stdout);
        }
        return 0;
    }
    if (!strcmp(mode, "--solve")) {
        int from = argc > 2 ? atoi(argv[2]) : 0, to = argc > 3 ? atoi(argv[3]) : LEVELS;
        for (int l = from; l < to && l < LEVELS; l++) {
            static tt_world X;
            uint32_t s = 4242u + (uint32_t)l;
            int found = 0, par = LEVEL[l].par;
            for (int k = 0; k < 150 && !found; k++) {
                tt_shot sh[4] = {{0, 0, 0}};
                tt_world_init(&X, l);
                for (int j = 0; j < par && X.phase == PH_AIM; j++) {
                    int most = -1;
                    for (int q = 0; q < 24; q++) {
                        tt_shot g = tt_bot_guess(&s);
                        int v = tt_bot_try(&X, g, NULL);
                        if (v > most) most = v, sh[j] = g;
                    }
                    throw_one(&X, sh[j], 2000);
                }
                if (X.phase != PH_WON || X.stars != 3) continue;
                found = 1;
                printf("    {");
                for (int j = 0; j < X.used; j++) printf("%s{%d, %d, %d}", j ? ", " : "", sh[j].ang, sh[j].pow, sh[j].tap);
                printf("},      /* %d %s */\n", l + 1, LEVEL_NAME[l]);
            }
            if (!found) printf("    {{0, 0, 0}},      /* %d %s: NOT FOUND */\n", l + 1, LEVEL_NAME[l]);
            fflush(stdout);
        }
        return 0;
    }
    if (!strcmp(mode, "--cost")) {
        static tt_phys P;
        long frames = 0;
        clock_t c = clock();
        for (int k = 0; k < 100; k++) {
            ground(&P);
            for (int i = 0; i < 40; i++) tt_add_box(&P, (90 + i * 37 % 140) * TT_ONE, (180 - i * 9) * TT_ONE, (uint32_t)i * 123456789u, 8 + 8 * (i % 5), 8 + 8 * (i % 2), 230);
            for (int t = 0; t < 200; t++, frames++) tt_step(&P);
        }
        printf("40 boxes falling in a heap: %.1f us a frame\n", (double)(clock() - c) * 1e6 / CLOCKS_PER_SEC / (double)frames);
        return 0;
    }
    solver();
    moving();
    rules();
    hand();
    levels();
    printf(fail ? "FAILED\n" : "all passed\n");
    return fail;
}
