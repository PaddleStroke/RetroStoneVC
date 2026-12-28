/*
 * Pinball Pond: the physics and the rules alone (src/ball.c, src/play.c, src/bot.c), no screen. The promises of
 * DESIGN.md: a ball never leaves the table and never stays stuck, whatever the flippers do; the launch reaches the lanes;
 * a flip some frames later sends the ball farther across, each shot open for so many frames; a caught ball rests; the
 * quest, the carp, the extra balls, the turns; then the bots' runs, whose flips are late or early as a person's are: how
 * long they last and what they score (the medals are set on them).
 *   pinballpond_rules [runs]      runs > 0: the balance over that many games (without: 60, quick; the blind and the first-time players: 300 at least)
 *   pinballpond_rules aim         the whole table of the aim, frame by frame
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE.
 */
#include "game.h"
#include "table.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the SDK's RNG and the screen are not linked: the same xorshift32 */
void rs_rng_seed(rs_rng *r, uint32_t seed) { r->s = seed ? seed : 0x2545F491u; }
uint32_t rs_rng_next(rs_rng *r) { r->s ^= r->s << 13; r->s ^= r->s >> 17; r->s ^= r->s << 5; return r->s; }
int rs_rng_range(rs_rng *r, int n) { return n > 0 ? (int)(((uint64_t)rs_rng_next(r) * (uint32_t)n) >> 32) : 0; }

#define GOLDEN 0x25293aedu           /* test_same: this game, on every machine and compiler (new after a change of tuning) */

static int fails;
static void check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}

/* a world with one ball in play there */
static void one_ball(world *w, int x, int y, int32_t vx, int32_t vy)
{
    static const input none;
    world_init(w, 1, 5);
    world_step(w, &none);
    memset(&w->b[0], 0, sizeof w->b[0]);
    w->b[0] = (ball){.state = B_PLAY, .x = x * ONE, .y = y * ONE, .px = x * ONE, .py = y * ONE, .vx = vx, .vy = vy};
}

/* ---- the physics -------------------------------------------------------------------------------------------------------- */
/* balls thrown from everywhere at every speed, the flippers beaten at random */
static void test_never_out(void)
{
    rs_rng r;
    int out = 0, stuck = 0, waves = 0, games = 400;
    long frames = 0;
    rs_rng_seed(&r, 77);
    for (int g = 0; g < games; g++) {
        world w;
        input in = {0, 0};
        one_ball(&w, 30 + rs_rng_range(&r, 150), 230 + rs_rng_range(&r, 80), rs_rng_range(&r, 2 * SPEED_MAX) - SPEED_MAX,
                 rs_rng_range(&r, 2 * SPEED_MAX) - SPEED_MAX);
        w.s[0].phase = g % 3;
        int beat = 4 + rs_rng_range(&r, 40), quiet = 0;
        for (int t = 0; t < 60 * SEC && !w.over; t++, frames++) {
            if (t % beat == 0) in.l = rs_rng_range(&r, 3) == 0;
            if (t % beat == beat / 2) in.r = rs_rng_range(&r, 3) == 0;
            w.save_t = SAVE_T, w.saves = 3;                     /* the carp always gives it back: a minute of play */
            world_step(&w, &in);
            for (int i = 0; i < BALLS; i++) {
                const ball *b = &w.b[i];
                if (b->state != B_PLAY && b->state != B_SPIT) continue;
                int x = b->x / ONE, y = b->y / ONE;
                if (x < 8 || x > TABLE_W - 4 || y < 8 || y > TABLE_H) out++;
            }
            int32_t v = abs(w.b[0].vx) + abs(w.b[0].vy);
            quiet = w.b[0].state == B_PLAY && v < PX(0.3) && !in.l && !in.r ? quiet + 1 : 0;
            if (quiet > 5 * SEC) { stuck++; quiet = 0; }
        }
        out += w.escapes;
        waves += w.waves;
    }
    char s[160];
    snprintf(s, sizeof s, "%d balls beaten about for %ld minutes: none leaves the table (%d), none stays stuck (%d; %d waves)", games, frames / 3600, out,
             stuck, waves);
    check(!out && !stuck, s);
}

static void test_same(void)
{
    uint32_t h[2] = {0, 0};
    for (int k = 0; k < 2; k++) {
        world w;
        bot b;
        input in;
        world_init(&w, 2, 9), bot_init(&b, 9);
        for (int t = 0; t < 6000; t++) {
            bot_decide(&b, &w, 1, &in), world_step(&w, &in);
            for (int i = 0; i < BALLS; i++) h[k] = (h[k] ^ (uint32_t)(w.b[i].x + w.b[i].y * 3)) * 16777619u;
        }
    }
    char s[96];
    snprintf(s, sizeof s, "the same inputs, the same game, on every machine (%08x)", h[0]);
    check(h[0] == h[1] && h[0] == GOLDEN, s);
}

/* what the launch reaches, held for this long: 0 .. 2 a lane, 3 round to the left, -1 it fell back */
static int launch(int hold)
{
    world w;
    input in = {0, 0};
    world_init(&w, 1, 1);
    world_step(&w, &in);
    in.r = 1;
    for (int i = 0; i < hold; i++) world_step(&w, &in);
    in.r = 0;
    for (int i = 0; i < 400; i++) {
        world_step(&w, &in);
        for (int k = 0; k < 3; k++) if (w.lane_t[k] == 0) return k;
        if (w.b[0].state == B_LANE && i > 5) return -1;
        if (w.b[0].y > 160 * ONE && w.b[0].x < 40 * ONE) return 3;
        if (w.b[0].y > 160 * ONE && w.b[0].x < LANE_WALL_X * ONE) return 4;
    }
    return -1;
}

static void test_launch(void)
{
    int n[6] = {0}, back = 0;
    for (int h = 1; h <= POWER_T; h++) {
        int k = launch(h);
        if (k < 0) back++;
        else n[k]++;
    }
    char s[160];
    snprintf(s, sizeof s, "the launch, held 1 .. %d frames: right lane %d, middle %d, left %d, round the left side %d, other %d; %d fall back", POWER_T, n[2], n[1],
             n[0], n[3], n[4], back);
    check(!back && n[0] >= 4 && n[1] >= 4 && n[2] >= 2, s);
}

/* ---- the aim ------------------------------------------------------------------------------------------------------------- */
enum { T_ORBIT_L, T_LOG, T_FROG, T_HERON, T_BERRY, T_ORBIT_R, T_MISS, T_NONE };
static const char *const TARGET[] = {"left loop", "log", "frogs", "heron", "berries", "right loop", "-", "(gone)"};

/* the ball rolls down from the inlane (or is let go by a raised flipper); a flip f frames later: what it hits; *x: where it
 * crosses the middle of the table */
static int shot(int side, int cradle, int f, int *x, double *speed)
{
    world w;
    input in = {0, 0};
    one_ball(&w, side ? 180 : 36, 330, 0, PX(0.8));
    w.save_t = 1 << 28;
    if (cradle) {
        in.l = !side, in.r = side;
        for (int i = 0; i < 200; i++) world_step(&w, &in);
        in.l = in.r = 0;
    }
    for (int i = 0; i < f; i++) world_step(&w, &in);
    *x = -1, *speed = 0;
    if (w.b[0].y > 420 * ONE || w.b[0].state != B_PLAY) return T_NONE;
    in.l = !side, in.r = side;
    for (int i = 0; i < 150; i++) {
        if (i == 12) in.l = in.r = 0;
        world_step(&w, &in);
        const ball *b = &w.b[0];
        if (-b->vy / 65536.0 > *speed) *speed = -b->vy / 65536.0;
        if (*x < 0 && b->y < 250 * ONE) *x = b->x / ONE;
        if (w.ev & EV_ORBIT) return w.ev_x > TABLE_MID ? T_ORBIT_R : T_ORBIT_L;
        if (w.ev & EV_LOG) return T_LOG;
        if (w.ev & EV_SNORE) return T_HERON;
        if (w.ev & EV_BERRY) return T_BERRY;
        if (w.ev & EV_FROG) return T_FROG;
        if (i > 30 && b->vy > 0 && b->y > 300 * ONE) return T_MISS;
    }
    return T_MISS;
}

static void aim_print(int side, int cradle)
{
    printf("%s flipper, %s\n", side ? "right" : "left", cradle ? "from a caught ball" : "the ball rolling in");
    for (int f = 0; f < 140; f++) {
        int x;
        double v;
        int t = shot(side, cradle, f, &x, &v);
        if (t == T_NONE) break;
        printf("  frame %3d: x %3d, %4.1f px a frame: %s\n", f, x, v, TARGET[t]);
    }
}

static void test_aim(void)
{
    for (int side = 0; side < 2; side++) {
        int all[T_NONE + 1] = {0};
        for (int cradle = 0; cradle < 2; cradle++) {
            int n[T_NONE + 1] = {0}, across[140], own = 0, far = 0, frames = 0;
            for (int f = 0; f < 140; f++) {
                int x;
                double v;
                int t = shot(side, cradle, f, &x, &v);
                if (t == T_NONE) break;
                n[t]++, all[t]++;
                across[f] = x < 0 ? -1 : side ? 2 * TABLE_MID - x : x;                /* from the flipper's own side */
                if (t == (side ? T_ORBIT_R : T_ORBIT_L)) own = f;               /* the last flip into the lane on that side */
                frames = f + 1;
            }
            for (far = own; far + 1 < frames && across[far + 1] >= across[far] - 1; far++) { }      /* from there, always farther */
            char s[240];
            snprintf(s, sizeof s, "aim, %s flipper, %s: from its own lane to the far side in %d frames, each farther across than the one before; frames open: left loop %d, log %d, frogs %d, heron %d, "
                     "berries %d, right loop %d, nothing %d", side ? "right" : "left", cradle ? "caught" : "rolling", far - own, n[0], n[1], n[2], n[3],
                     n[4], n[5], n[6]);
            check(across[far] > 170 && far - own >= (cradle ? 18 : 8), s);
        }
        int ok = all[side ? T_ORBIT_R : T_ORBIT_L] >= 5 && all[side ? T_BERRY : T_LOG] >= 5 && all[T_HERON] >= 2;
        check(ok, side ? "the right flipper has its loop, the berries and the heron" : "the left flipper has its loop, the log and the heron");
        check(all[side ? T_ORBIT_L : T_ORBIT_R] >= 1, side ? "... and the far loop" : "... and the far loop ");
    }
}

/* the quest's goal in the middle is a narrow shot: how many frames are right for it, by the way the ball came (ball.c help_shot) */
static int goal_frames(int phase, int side, int cradle)
{
    int n = 0;
    for (int f = 0; f < 140; f++) {
        world w;
        input in = {0, 0};
        one_ball(&w, side ? 180 : 36, 330, 0, PX(0.8));
        w.s[0].phase = phase, w.save_t = 1 << 28;
        in.l = cradle && !side, in.r = cradle && side;
        for (int i = 0; i < 200 && cradle; i++) world_step(&w, &in);
        in.l = in.r = 0;
        for (int i = 0; i < f; i++) world_step(&w, &in);
        if (w.b[0].y > 420 * ONE || w.b[0].state != B_PLAY) break;
        in.l = !side, in.r = side;
        for (int i = 0; i < 70; i++) {
            if (i == 12) in.l = in.r = 0;
            world_step(&w, &in);
            if (w.ev & (EV_HERON | EV_AWAY | EV_POOL)) { n++; break; }
            if (w.ev & (EV_FROG | EV_ORBIT | EV_LOG)) break;
        }
    }
    return n;
}

static void test_goal(void)
{
    for (int phase = Q_HERON; phase <= Q_POOL; phase++) {
        int l = goal_frames(phase, 0, 0), lc = goal_frames(phase, 0, 1), r = goal_frames(phase, 1, 0), rc = goal_frames(phase, 1, 1);
        char s[160];
        snprintf(s, sizeof s, "the goal in the middle, %s: %d and %d frames for a rolling ball, %d and %d for a caught one",
                 phase == Q_HERON ? "the heron awake" : "its whirlpool", l, r, lc, rc);
        check(l >= 3 && r >= 3 && lc >= 8 && rc >= 8, s);
    }
}

static void test_flipper(void)
{
    world w;
    input in = {1, 0};
    one_ball(&w, 36, 330, 0, PX(0.8));
    int up = 0;
    while (w.flip[0] < FLIP_STEPS && up < 20) world_step(&w, &in), up++;
    char s[96];
    snprintf(s, sizeof s, "a flipper is up %d frames after the press", up);
    check(up <= 4, s);
    for (int i = 0; i < 240; i++) world_step(&w, &in);
    int32_t x = w.b[0].x;
    for (int i = 0; i < 300; i++) world_step(&w, &in);
    check(abs(w.b[0].x - x) < ONE && w.b[0].state == B_PLAY && !w.waves, "a ball caught on a raised flipper rests there");
}

/* one flipper beaten: its strength from flip to flip, and what a ball gets from it */
static void test_tired(void)
{
    world w;
    input in = {0, 0};
    int force[6], up = 0;
    one_ball(&w, 100, 100, 0, 0);
    for (int k = 0; k < 6; k++) {
        w.b[0].state = B_OFF, w.multi_left = 1, w.multi_t = 1;          /* (no ball in the way) */
        in.l = 1;
        for (int i = 0; i < 5; i++) world_step(&w, &in), w.multi_t = 1;
        force[k] = w.force[0];
        in.l = 0;
        for (int i = 0; i < 5; i++) world_step(&w, &in), w.multi_t = 1;
    }
    char s[160];
    snprintf(s, sizeof s, "a flipper beaten six times a second: strength %d, %d, %d, %d, %d, %d of 256", force[0], force[1], force[2], force[3], force[4], force[5]);
    check(force[0] == 256 && force[1] == 256 && force[4] < FORCE_TIRED && force[5] >= FORCE_LOW, s);
    for (int i = 0; i < SEC; i++) world_step(&w, &in), w.multi_t = 1;
    check(w.rested[0] == 256, "... a second's rest and it is as strong as before");
    in.l = 1;
    for (int i = 0; i < SEC; i++) world_step(&w, &in), w.multi_t = 1;
    check(w.rested[0] == 256 && w.flip[0] == FLIP_STEPS, "... held up still, it rests too");
    double best[2] = {0, 0};
    for (int tired = 0; tired < 2; tired++)
        for (int f = 20; f < 60; f++) {
            input none = {0, 0};
            one_ball(&w, 36, 330, 0, PX(0.8));
            for (int i = 0; i < f; i++) world_step(&w, &none);
            if (tired) w.rested[0] = FORCE_LOW;
            in.l = 1;
            for (up = 0; up < 20; up++) {
                world_step(&w, &in);
                double v = -w.b[0].vy / 65536.0;
                if (v > best[tired]) best[tired] = v;
            }
        }
    snprintf(s, sizeof s, "... the hardest shot of a rested one %.1f px a frame, of a tired one %.1f", best[0], best[1]);
    check(best[1] < best[0] * 0.6, s);
}

/* ---- the rules -------------------------------------------------------------------------------------------------------------- */
static void put(world *w, int x, int y, int32_t vx, int32_t vy)
{
    ball *b = &w->b[0];
    *b = (ball){.state = B_PLAY, .x = x * ONE, .y = y * ONE, .px = x * ONE, .py = y * ONE, .vx = vx, .vy = vy};
}

static void test_quest(void)
{
    static const input none;
    world w;
    one_ball(&w, 100, 260, 0, 0);
    int woke = 0;
    for (int i = 0; i < LILY_COUNT; i++) {
        put(&w, LILY_AT[i][0] / ONE, LILY_AT[i][1] / ONE, 0, 0);
        world_step(&w, &none);
        woke |= w.ev & EV_WAKE;
    }
    check(woke && w.s[0].phase == Q_HERON, "the six lilies open: the heron wakes");
    for (int k = 0; k < HERON_HITS(1); k++) {
        for (int i = 0; i < 60; i++) { put(&w, 100, 260, 0, 0); world_step(&w, &none); }
        put(&w, w.heron_x / 256, HERON_Y1 + HERON_R + 14, 0, -PX(6));
        for (int i = 0; i < 6; i++) world_step(&w, &none);
    }
    check(w.s[0].phase == Q_POOL, "a ball drives it away: its whirlpool opens");
    int most = 0, before = w.s[0].round;
    put(&w, POOL_X, POOL_Y + 14, 0, -PX(2));
    for (int i = 0; i < 160; i++) { world_step(&w, &none); if (balls_out(&w) > most) most = balls_out(&w); }
    check(most == 3 && w.s[0].phase == Q_MULTI, "a ball in the whirlpool: three come back");
    int score = w.s[0].score;
    put(&w, LOG_X, LOG_Y + 12, 0, -PX(4));
    for (int i = 0; i < 5; i++) world_step(&w, &none);
    check(w.s[0].score >= score + PTS_LOG + PTS_JACKPOT, "with three balls the log pays its jackpot");
    w.saves = 0;
    for (int t = 0; t < 60 * SEC && w.s[0].phase == Q_MULTI; t++) world_step(&w, &none);
    check(w.s[0].round == before + 1 && w.s[0].phase == Q_LILIES && !w.s[0].lilies, "one ball left: the next round, the lilies closed again");
}

/* the ball falls to the carp: is it given back? */
static int falls(world *w)
{
    static const input none;
    int spat = 0;
    put(w, TABLE_MID, 420, 0, PX(3));
    for (int i = 0; i < 60; i++) { world_step(w, &none); spat |= w->ev & EV_SPIT; }
    return spat && balls_out(w) == 1;
}

static void test_carp(void)
{
    static const input none;
    world w;
    one_ball(&w, 100, 260, 0, 0);
    w.save_t = SAVE_T, w.saves = 1;
    check(falls(&w) && !w.s[0].out, "soon after the launch the leaf over the carp's mouth gives the ball back");
    w.save_t = w.saves = 0, w.s[0].berries = 3;
    put(&w, BERRY_AT[2][0] / ONE, BERRY_AT[2][1] / ONE + 14, 0, -PX(3));
    for (int i = 0; i < 10; i++) world_step(&w, &none);
    check(w.s[0].leaf == 1, "the three berries: a leaf over its mouth");
    check(falls(&w) && !w.s[0].leaf, "... for one fall");
    w.save_t = w.saves = 0;
    put(&w, TABLE_MID, 420, 0, PX(3));
    int over = 0, at = 0;
    for (int i = 0; i < END_WAIT + 60; i++) { world_step(&w, &none); if (w.ev & EV_OVER) over++, at = i; }
    char s[96];
    snprintf(s, sizeof s, "... then it eats the one ball: the run is over, once, %d frames later", at);
    check(over == 1 && w.s[0].out && at >= 30 && at <= 80, s);
}

static void test_lily_leaf(void)
{
    static const input none;
    world w;
    one_ball(&w, 100, 260, 0, 0);
    check(w.s[0].lilies == FIRST_OPEN, "the first round begins with the two lowest lilies in flower");
    w.save_t = w.saves = 0;
    int got[2];
    for (int k = 0; k < 2; k++) {
        put(&w, LILY_AT[k][0] / ONE, LILY_AT[k][1] / ONE, 0, 0);
        world_step(&w, &none);
        got[k] = w.s[0].leaf && leaf_left(&w) > 0;
        w.s[0].leaf = 0;
    }
    check(got[0] && !got[1], "the first one that a ball opens: a leaf over the carp's mouth, the next one none");
}

static void test_froglets(void)
{
    static const input none;
    int ok = 1, up = 0;
    for (int side = 0; side < 2; side++) {
        world w;
        one_ball(&w, 100, 260, 0, 0);
        put(&w, side ? 201 : 15, 340, 0, PX(2));
        int kicked = 0, top = 999;
        for (int i = 0; i < 90; i++) {
            world_step(&w, &none);
            kicked |= w.ev & EV_KICK;
            if (kicked && w.b[0].y / ONE < top) top = w.b[0].y / ONE;
        }
        ok = ok && kicked && !(w.s[0].guards >> side & 1) && (w.s[0].guards >> !side & 1);
        if (top > up) up = top;
        put(&w, side ? 199 : 17, 134, 0, -PX(5));
        for (int i = 0; i < 10; i++) world_step(&w, &none);
        ok = ok && w.s[0].guards == 3;
    }
    char s[128];
    snprintf(s, sizeof s, "a froglet in each side lane throws the ball up again (to line %d), once; a loop on its side brings it back", up);
    check(ok && up < 320, s);
}

static void test_log(void)
{
    static const input none;
    world w;
    one_ball(&w, 100, 260, 0, 0);
    for (int k = 0; k < LOGS_LEAF; k++) {
        put(&w, LOG_X, LOG_Y + 12, 0, -PX(4));
        for (int i = 0; i < LOG_WAIT + 10; i++) world_step(&w, &none);
    }
    check(w.s[0].leaf == 1 && w.s[0].logs == LOGS_LEAF, "four times through the log: a leaf over the carp's mouth");
    w.s[0].lanes = 3, w.s[0].mult = 1;
    put(&w, TOPLANE_AT[2][0] / ONE, TOPLANE_AT[2][1] / ONE - 3, 0, PX(2));
    for (int i = 0; i < 4; i++) world_step(&w, &none);
    check(w.s[0].mult == 2, "the three lanes at the top: twice the points");
}

static void test_turns(void)
{
    world w;
    int order[16], n = 0, last = -1, done = 0;
    world_init(&w, 4, 3);
    for (int t = 0; t < 30 * 60 * SEC && !done; t++) {
        input in = {w.b[0].state == B_LANE && w.b[0].t % 30 > 10, 0};
        if (w.cur != last && n < 16) order[n++] = last = w.cur;
        world_step(&w, &in);
        if (w.ev & EV_OVER) done = 1;
    }
    int ok = done && n >= 4;
    for (int i = 0; i < 4 && ok; i++) ok = order[i] == i;
    for (int p = 0; p < 4; p++) ok = ok && w.s[p].out && w.s[p].score > 0;
    check(ok, "four players: each his turn, his ball and his score, then the results");
}

/* ---- the balance --------------------------------------------------------------------------------------------------------------- */
static int by_int(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

/* ---- the players who do not look: both flippers beaten, in the uneven rhythm of a hand */
enum { MASHES = 100, MASHES_LESS, MASHES_SLOWLY, MASHES_ONCE, MASHES_IN_TURN, HOLDS, BLIND_END };
static const struct { const char *name; int on, off, turns; } BLIND[BLIND_END - MASHES] = {
    {"both mashed, seven a second", 4, 4, 0}, {"both mashed, four a second", 7, 8, 0}, {"both mashed slowly, two a second", 10, 20, 0},
    {"both, one a second", 12, 48, 0}, {"mashed in turn, three a second each", 8, 12, 1}, {"both held up", 0, 0, 0}};

static void blind(rs_rng *r, const world *w, int how, input *in)
{
    static int left[2], down[2];
    how -= MASHES;
    if (w->t == 0) left[0] = left[1] = down[0] = down[1] = 0;
    if (!BLIND[how].on) { in->l = in->r = w->b[0].state != B_LANE || w->b[0].t % 60 > 30; return; }
    for (int f = 0; f < (BLIND[how].turns ? 2 : 1); f++)
        if (--left[f] <= 0) {
            int n = (down[f] = !down[f]) ? BLIND[how].on : BLIND[how].off;
            left[f] = n / 2 + 1 + rs_rng_range(r, n);
        }
    in->l = down[0], in->r = down[BLIND[how].turns];
}

/* level -1: launches and never flips; from MASHES: blind() */
static int balance(int level, int n, int *score_mid, int *bronze)
{
    static int sc[4000], tm[4000];
    static const int medal[4] = MEDAL_SCORES;
    int waves = 0, out = 0, multis = 0, leaves = 0, kicks = 0, got[4] = {0};
    if (n > 4000) n = 4000;
    for (int g = 0; g < n; g++) {
        world w;
        bot b;
        rs_rng hand;
        input in = {0, 0};
        int t = 0;
        rs_rng_seed(&hand, (uint32_t)(g * 31 + 7));
        world_init(&w, 1, (uint32_t)(g * 7919 + 100)), bot_init(&b, (uint32_t)(g + 1));
        for (; t < (level == HOLDS ? 3 : 60) * 60 * SEC && !(w.ev & EV_OVER); t++) {
            if (level >= MASHES) blind(&hand, &w, level, &in);
            else if (level >= 0) bot_decide(&b, &w, level, &in);
            else in.l = w.b[0].state == B_LANE && w.b[0].t % 20 > 10;
            world_step(&w, &in);
            leaves += (w.ev & EV_LEAF) != 0;
        }
        sc[g] = w.s[0].score, tm[g] = t / SEC;
        waves += w.waves, out += w.escapes, multis += w.multis, kicks += w.kicks;
        for (int m = 0; m < 4; m++) got[m] += sc[g] >= medal[m];
    }
    qsort(sc, (size_t)n, sizeof sc[0], by_int), qsort(tm, (size_t)n, sizeof tm[0], by_int);
    printf("       %s: %d games of %d / %d / %d s (10%% / half / 90%%), scores %d / %d / %d (best %d); a game: %.2f multi-balls, %.2f leaves, %.2f froglets, %.2f waves; "
           "medals %d%% %d%% %d%% %d%%\n", level >= MASHES ? BLIND[level - MASHES].name : level < 0 ? "never flips" : level == 0 ? "level 0, a first-time player" : level == 1 ? "level 1, a good one" : "level 2, a very good one",
           n, tm[n / 10], tm[n / 2], tm[n * 9 / 10], sc[n / 10], sc[n / 2], sc[n * 9 / 10], sc[n - 1], multis / (double)n, leaves / (double)n, kicks / (double)n, waves / (double)n,
           got[0] * 100 / n, got[1] * 100 / n, got[2] * 100 / n, got[3] * 100 / n);
    *score_mid = sc[n / 2], *bronze = got[0] * 100 / n;
    if (out) check(0, "a ball left the table");
    return tm[n / 2];
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "aim")) {
        for (int k = 0; k < 4; k++) aim_print(k >> 1, k & 1);
        return 0;
    }
    int runs = argc > 1 ? atoi(argv[1]) : 60, s[4], t[4], br[4];
    test_never_out(), test_same(), test_launch(), test_flipper(), test_tired(), test_aim(), test_goal();
    test_quest(), test_carp(), test_lily_leaf(), test_froglets(), test_log(), test_turns();
    /* (blind play is compared with a first-time player's: enough games of both, however short the test) */
    int many = runs < 300 ? 300 : runs;
    for (int l = -1; l < BOT_LEVELS; l++) t[l + 1] = balance(l, l ? runs : many, &s[l + 1], &br[l + 1]);
    for (int l = MASHES; l < BLIND_END; l++) {
        int sm, bm;
        balance(l, l == HOLDS ? 10 : many, &sm, &bm);
        check(sm * 2 <= s[1] && (l == MASHES_ONCE || bm * 5 <= br[1]), l == MASHES_ONCE ? "... at most half of a first-time player's points"
              : "... at most half of a first-time player's points, and hardly ever a medal");
    }
    check(s[0] * 2 < s[1] && s[1] < s[2] && s[2] < s[3], "each better player scores more, and doing nothing is worth little");
    check(t[0] >= 8 && t[1] >= 40 && t[1] <= 80 && t[2] >= 80 && t[2] <= 240, "one ball: a first run lasts about a minute, a good one two, and a ball let go ten seconds or more");
    printf(fails ? "pinballpond_rules: %d FAILED\n" : "pinballpond_rules: all passed\n", fails);
    return fails != 0;
}
