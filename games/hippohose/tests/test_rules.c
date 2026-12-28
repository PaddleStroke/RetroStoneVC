/*
 * Hippo Hose: the rules and the balance alone (play.c, bot.c; no console).
 *   hippohose_rules [runs]     default 200 runs a line (more: a finer balance)
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hippohose/LICENSE.
 */
#include "../src/game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c, ...) do { int ok_ = (c); printf("  %s ", ok_ ? "ok  " : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
                           if (!ok_) fails++; } while (0)

/* the console's RNG (sdk/src/rs_core.c), so that the rules link alone */
void rs_rng_seed(rs_rng *r, uint32_t seed) { r->s = seed ? seed : 0x9e3779b9u; }
uint32_t rs_rng_next(rs_rng *r) { uint32_t x = r->s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return r->s = x; }
int rs_rng_range(rs_rng *r, int n) { return n > 0 ? (int)(rs_rng_next(r) % (uint32_t)n) : 0; }

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static int iabs(int v) { return v < 0 ? -v : v; }
static void idle(input in[MAX_PLAYERS])
{
    memset(in, 0, sizeof(input) * MAX_PLAYERS);
    for (int p = 0; p < MAX_PLAYERS; p++) in[p].walk = -1;
}

/* ---- the players who do not look (lines of the balance), and one who does, on the pad ----------------------------------- */
enum { HOLDS = 100, MASHES, MASHES_SLOWLY, PRESSES_LONG, STIRS, FINGER_HELD, FINGER_MASHES, PAD_FIRST };
static rs_rng hand;
static int hand_t, hand_on, pad_wait, pad_was;

/* on and off, in the uneven rhythm of a hand: on frames down, off frames up, each up to half longer or shorter */
static int beat(int on, int off)
{
    if (--hand_t <= 0) {
        int n;
        hand_on = !hand_on;
        n = hand_on ? on : off;
        hand_t = n / 2 + 1 + rs_rng_range(&hand, n);
    }
    return hand_on;
}

static void blind(const world *w, int how, input *in)
{
    static int x, y;
    int was = hand_on;
    if (w->t == 0) hand_t = hand_on = 0;
    switch (how) {
    case HOLDS: in->a = 1; break;                               /* A held for good */
    case MASHES: in->a = beat(4, 4); break;                     /* seven or eight presses a second */
    case MASHES_SLOWLY: in->a = beat(14, 16); break;            /* two */
    case PRESSES_LONG: in->a = beat(40, 14); break;             /* one a second, long */
    case STIRS:                                                 /* A held, the D-pad stirred */
        in->a = 1;
        if (beat(6, 6) && !was) in->px = rs_rng_range(&hand, 3) - 1, in->py = in->px ? 0 : rs_rng_range(&hand, 2) * 2 - 1;
        break;
    case FINGER_HELD:                                           /* a finger left in the middle of the house */
        in->aim = 1, in->ax = RS_SCREEN_W / 2, in->ay = FACADE_Y - w->rows * CELL_H / 2;
        break;
    default:                                                    /* taps all over the house, five a second */
        if (beat(5, 7) && !was) {
            x = RS_SCREEN_W / 2 + rs_rng_range(&hand, w->cols * CELL_W) - w->cols * CELL_W / 2;
            y = FACADE_Y - 1 - rs_rng_range(&hand, w->rows * CELL_H);
        }
        in->aim = hand_on, in->tap = was && !hand_on, in->ax = x, in->ay = y;
        break;
    }
}

/* the first-time player's wishes (bot.c), done with a pad: A held on a fire; when it is out he sees it, late, lets go and presses again */
static void pad_first(world *w, input *in)
{
    input want;
    int x = (int)(w->h[0].x / Q8_ONE);
    if (w->t == 0) pad_wait = 0, pad_was = 0;
    bot_decide(w, 0, 0, &want);
    if (want.walk >= 0) {
        int d = want.walk - x;
        in->dx = d > 6 ? 1 : d < -6 ? -1 : 0;
        return;
    }
    if (w->outs != pad_was) pad_was = w->outs, pad_wait = 24 + rs_rng_range(&hand, 24);
    if (pad_wait > 0) pad_wait--;
    in->a = want.aim && !(pad_wait > 0 && pad_wait <= 8);
}

/* a run with the bots; checks the fire's fairness on the way */
static int unfair;
static world play(int players, int level, uint32_t seed, int max)
{
    static world w;
    static int smoking[CELLS];
    input in[MAX_PLAYERS];
    int land_t = -1000, land_x = 0;
    world_init(&w, players, seed);
    rs_rng_seed(&hand, seed * 31 + 7);
    memset(smoking, 0, sizeof smoking);
    while (!w.over_t && w.t < max) {
        int wet[CELLS];
        for (int i = 0; i < CELLS; i++) wet[i] = w.c[i].wet;
        idle(in);
        if (level == PAD_FIRST) pad_first(&w, &in[0]);
        else if (level >= HOLDS) blind(&w, level, &in[0]);
        else for (int p = 0; p < players && level >= 0; p++) bot_decide(&w, p, level, &in[p]);
        world_step(&w, in);
        if (w.events & EV_HOUSE) { memset(smoking, 0, sizeof smoking); continue; }
        for (int i = 0; i < CELLS; i++) {
            if ((w.ev[i] & EV_FIRE) && smoking[i] < SMOKE_T - 1) unfair |= 1;           /* a fire without its smoke */
            if ((w.ev[i] & EV_FIRE) && wet[i] > 1) unfair |= 2;                         /* on a wet window */
            smoking[i] = w.c[i].smoke > 0 ? smoking[i] + 1 : 0;
        }
        if (players == 1 && (w.events & (EV_CATCH | EV_MISS))) {                        /* two landings one can't do */
            if (w.t - land_t < iabs(w.ev_x - land_x) * Q8_ONE / HIPPO_V + JUMP_GAP - LATE_T) unfair |= 4;
            land_t = w.t;
            land_x = w.ev_x;
        }
    }
    return w;
}

static int bronzes;                             /* the last line's runs with a medal */
static int balance(int players, int level, int runs, const char *name)
{
    int *t = calloc((size_t)runs, sizeof *t), *s = calloc((size_t)runs, sizeof *s), medal[5] = {0};
    static const int tiers[4] = MEDAL_SCORES;
    int houses = 0, outs = 0, catches = 0, end = 0;
    for (int k = 0; k < runs; k++) {
        world w = play(players, level, 1000 + (uint32_t)k * 7, 20 * 60 * SEC);
        t[k] = w.t / SEC;
        s[k] = w.h[0].score;
        houses += w.house, outs += w.outs, catches += w.catches, end += !w.over_t;
        int m = 0;
        while (m < 4 && s[k] >= tiers[m]) m++;
        medal[m]++;
    }
    qsort(t, (size_t)runs, sizeof *t, cmp);
    qsort(s, (size_t)runs, sizeof *s, cmp);
    printf("  %-26s time %3d/%3d/%3d s  score %3d/%3d/%3d  houses %.1f  out %.0f  caught %.1f  medals -%d b%d s%d g%d p%d%s\n", name,
           t[runs / 10], t[runs / 2], t[runs * 9 / 10], s[runs / 10], s[runs / 2], s[runs * 9 / 10], (double)houses / runs,
           (double)outs / runs, (double)catches / runs, medal[0], medal[1], medal[2], medal[3], medal[4], end ? "  ENDLESS" : "");
    int med = s[runs / 2];
    bronzes = runs - medal[0];
    free(t);
    free(s);
    return med;
}

int main(int argc, char **argv)
{
    int runs = argc > 1 ? atoi(argv[1]) : 200;
    world w;
    input in[MAX_PLAYERS];

    /* the water */
    world_init(&w, 1, 3);
    idle(in);
    in[0].aim = 1; in[0].ax = cell_x(&w, 1); in[0].ay = cell_y(1);
    int t0 = -1;
    for (int k = 0; k < 120 && t0 < 0; k++) { world_step(&w, in); if (w.ev[1] & EV_OUT) t0 = k; }
    CHECK(t0 > 0 && t0 < 60 && w.h[0].score == 1, "a finger held on the first fire puts it out (%d frames, 1 point)", t0);
    CHECK(w.c[1].wet > 0, "... and the window is wet");
    world_init(&w, 1, 3);
    idle(in);
    in[0].tap = 1; in[0].ax = cell_x(&w, 1); in[0].ay = cell_y(1);
    world_step(&w, in);
    idle(in);
    for (int k = 0; k < 120; k++) world_step(&w, in);
    CHECK(w.outs == 1, "one tap on it does the same");
    world_init(&w, 1, 3);
    idle(in);
    in[0].a = 1;
    for (int k = 0; k < 120; k++) world_step(&w, in);
    CHECK(w.outs == 1, "A held does the same");
    int dry = 0;
    w.c[0].heat = HEAT_START;
    for (int k = 0; k < TANK; k++) { world_step(&w, in); dry |= w.events & EV_DRY; }
    CHECK(w.outs == 1 && w.c[0].heat && dry, "... held on, it stays on the wet window until the belly is empty");
    world_init(&w, 1, 3);
    idle(in);
    for (int k = 0; k < 120; k++) { in[0].a = k < 80 || k > 84; if (k == 80) w.c[0].heat = HEAT_START; world_step(&w, in); }
    for (int k = 0; k < 40; k++) world_step(&w, in);
    CHECK(w.outs == 2, "... pressed again, it puts out the next one");
    world_init(&w, 1, 3);
    idle(in);
    for (int k = 0; k < 160; k++) { in[0].a = k % 8 < 4; world_step(&w, in); }
    CHECK(!w.outs && w.h[0].water < TANK * 3 / 4, "... beaten quickly it only dribbles on the street");
    world_init(&w, 1, 3);
    idle(in);
    in[0].aim = 1; in[0].ax = 160; in[0].ay = 20;               /* over the roof: water for nothing */
    for (int k = 0; k < TANK + 10; k++) world_step(&w, in);
    CHECK(w.h[0].water == 0 && belly_size(&w.h[0]) == 0 && w.h[0].dry, "a belly lasts %d frames", TANK);
    idle(in);
    in[0].walk = 250;
    world_step(&w, in);
    in[0].walk = -1;
    for (int k = 0; k < 160; k++) world_step(&w, in);
    CHECK(w.h[0].water == TANK && w.h[0].x == WALK_X1 * Q8_ONE, "a tap near the hydrant: it goes there and drinks its fill");

    /* the smoke: a splash saves the window */
    world_init(&w, 1, 3);
    w.c[1].heat = HEAT_FULL;
    w.c[1].spread = 1;
    idle(in);
    world_step(&w, in);
    int q = -1;
    for (int i = 0; i < CELLS; i++) if (w.c[i].smoke) q = i;
    CHECK(q == 0 || q == 2 || q == 6, "a big fire reaches for a window beside it (%d)", q);
    in[0].aim = 1; in[0].ax = cell_x(&w, q); in[0].ay = cell_y(q);
    for (int k = 0; k < 60; k++) world_step(&w, in);
    CHECK(!w.c[q].smoke && !w.c[q].heat && w.c[q].wet, "a splash there and it does not burn");
    world_init(&w, 1, 3);
    w.c[1].heat = HEAT_FULL; w.c[1].spread = 1;
    idle(in);
    world_step(&w, in);
    in[0].aim = 1; in[0].ax = cell_x(&w, 1); in[0].ay = cell_y(1);
    for (int k = 0; k < 110; k++) world_step(&w, in);
    CHECK(!w.c[q].smoke && !w.c[q].heat, "the big fire put out: the same");

    /* the people */
    for (int side = 0; side < 2; side++) {
        world_init(&w, 1, 3);
        w.c[1].heat = HEAT_FULL; w.c[1].jump = 1;
        idle(in);
        in[0].walk = side ? 58 : cell_x(&w, 1);
        for (int k = 0; k < WAVE_T + FALL_T(0) + LATE_T + 4; k++) world_step(&w, in);
        if (!side) CHECK(w.catches == 1 && w.h[0].score == CATCH_PTS, "a belly under the window: caught, %d points", w.h[0].score);
        else CHECK(w.missed && w.over_t && w.h[0].state == HS_DOWN, "nobody there: the run is over");
    }

    /* the mistake with another one still in the air: that one comes down too, beside the first, and nothing is paid */
    world_init(&w, 2, 3);
    world_house(&w, 1);
    memset(w.c, 0, sizeof w.c);
    memset(w.j, 0, sizeof w.j);
    w.h[0].x = w.h[1].x = WALK_X0 * Q8_ONE;
    for (int k = 0; k < 2; k++) w.j[k] = (jumper){.state = JS_FALL, .t = k ? 20 : 60, .cell = 2, .x = cell_x(&w, 2) * Q8_ONE, .dir = 1};
    idle(in);
    while (!w.over_t) world_step(&w, in);
    CHECK(w.j[0].state == JS_PLOP && w.j[1].state == JS_FALL, "one of two on the street ends the run, the other is in the air");
    for (int k = 0; k < PANEL_DELAY; k++) world_step(&w, in);
    CHECK(w.j[1].state == JS_PLOP && w.j[1].x > w.j[0].x && !w.h[0].score && w.over_t == PANEL_DELAY + 1, "... and comes down too, beside it");

    /* a finger between the hydrant and a landing place means the landing, and the hippo waits there while another finger aims */
    world_init(&w, 1, 3);
    world_house(&w, 2);
    memset(w.c, 0, sizeof w.c);
    w.c[3].heat = HEAT_FULL; w.c[3].jump = 1;
    idle(in);
    in[0].aim = 1; in[0].ax = cell_x(&w, 0); in[0].ay = cell_y(1);
    for (int k = 0; k < 20; k++) world_step(&w, in);
    in[0].walk = (cell_x(&w, 3) + WALK_X1) / 2 + 2;
    for (int k = 0; k < 4; k++) world_step(&w, in);
    in[0].walk = -1;
    int at = 1;
    for (int k = 0; k < WAVE_T + FALL_T(0) + LATE_T && !w.catches; k++) {
        world_step(&w, in);
        at &= k < 80 || w.h[0].x == cell_x(&w, 3) * Q8_ONE;
    }
    CHECK(at && w.catches == 1 && !w.over_t, "a tap beside a landing place while another finger aims: it goes there, waits and catches");

    /* three windows of four burn: the house gives way */
    world_init(&w, 1, 3);
    idle(in);
    int n = 0, need = FALL_FIRES(w.cols * w.rows), t = 0;
    for (int i = 0; i < CELLS && n < need; i++) if (cell_used(&w, i)) w.c[i].heat = HEAT_START, w.c[i].spread = w.c[i].jump = 9999, n++;
    w.later = 1, w.later_wait = 9999;
    for (int k = 0; k < CRACK_T / 2; k++) world_step(&w, in);
    CHECK(w.crack == CRACK_T / 2 && w.phase == PH_FIRE, "%d windows of %d burn: the house trembles", need, w.cols * w.rows);
    world calm = w;
    calm.c[0].heat = 0;
    for (int k = 0; k < CRACK_T; k++) world_step(&calm, in);
    CHECK(!calm.crack && calm.phase == PH_FIRE && !calm.over_t, "one put out in time: it calms down");
    while (w.phase == PH_FIRE && t < CRACK_T) world_step(&w, in), t++;
    CHECK(w.phase == PH_DOWN && w.over_t && !w.missed && t <= CRACK_T / 2 + 1, "or it gives way after %d frames: the run is over", CRACK_T);
    for (int k = 0; k <= FELL_DELAY + MOVE_T; k++) world_step(&w, in);
    CHECK(w.phase == PH_DOWN && !w.house, "... and the street stays there");

    /* a trembling house: nothing new catches fire, nobody else calls */
    world_init(&w, 1, 3);
    world_house(&w, 5);
    memset(w.c, 0, sizeof w.c);
    n = 0, need = FALL_FIRES(w.cols * w.rows);
    for (int i = 0; i < CELLS && n < need; i++) if (cell_used(&w, i)) w.c[i].heat = HEAT_FULL, w.c[i].spread = w.c[i].jump = 3, n++;
    int smoked = 0, waved = 0;
    for (int k = 0; k < CRACK_T - 2; k++) {
        world_step(&w, in);
        for (int i = 0; i < CELLS; i++) smoked += w.c[i].smoke > 0;
        for (int i = 0; i < JUMPERS; i++) waved += w.j[i].state == JS_WAVE;
    }
    CHECK(!smoked && !waved && w.crack && !w.over_t, "while it trembles nothing else catches fire and nobody else calls");

    /* the runs */
    w = play(1, -1, 5, 5 * 60 * SEC);
    CHECK(w.over_t && w.t > 10 * SEC && w.t < 30 * SEC, "nobody plays: over after %d s", w.t / SEC);
    world a = play(1, 1, 77, 60 * SEC), b = play(1, 1, 77, 60 * SEC);
    CHECK(!memcmp(&a, &b, sizeof a), "the same seed, the same run");
    printf("the balance, %d runs a line (10 %%, median, 90 %%):\n", runs);
    int s0 = balance(1, 0, runs, "a first-time player"), s1 = balance(1, 1, runs, "a good one"), s2 = balance(1, 2, runs, "a very good one");
    int pad = balance(1, PAD_FIRST, runs, "a first-time one, pad"), most_a = 0, most_f = 0, medals = 0;
    static const char *const how[] = {"A held for good", "A mashed", "A mashed slowly", "A in long presses", "A held, D-pad stirred",
                                      "a finger left there", "taps all over the house"};
    for (int k = HOLDS; k <= FINGER_MASHES; k++) {
        int v = balance(1, k, runs, how[k - HOLDS]), *most = k < FINGER_HELD ? &most_a : &most_f;
        if (v > *most) *most = v;
        if (bronzes > medals) medals = bronzes;
    }
    balance(2, 1, runs, "two good ones (P1's)");
    balance(4, 1, runs, "four good ones (P1's)");
    CHECK(s0 < s1 && s1 < s2, "better players score more (%d < %d < %d)", s0, s1, s2);
    CHECK(most_a * 2 <= pad && most_f * 2 <= s0, "whoever does not look has at most half of a first-time player's points (A %d of %d, a finger %d of %d)",
          most_a, pad, most_f, s0);
    CHECK(medals * 20 <= runs, "... and hardly ever a medal (%d runs of %d)", medals, runs);
    CHECK(!unfair, "every fire smoked first, no wet window burned, no two landings out of reach (%d)", unfair);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
