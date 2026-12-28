/*
 * Tapir Trail: the rules on small levels made here: how it jumps (height by how long the button is held, the frames of grace),
 * the seeds, the husks, a hit and its price, the checkpoint, the powers. The levels themselves: tests/explore.c.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
 */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static level L;
static world W;
static int fails, seen[64];

static void ck(int good, const char *what) { printf("  %s %s\n", good ? "ok  " : "FAIL", what); fails += !good; }
static void open_level(const char *t)
{
    char err[160];
    if (level_parse(t, &L, err, sizeof err)) printf("  FAIL %s\n", err), fails++;
    world_start(&W, &L, 0);
    memset(seen, 0, sizeof seen);
}
static void step(int in, int n)
{
    while (n-- > 0) {
        world_step(&W, &L, in);
        for (int i = 0; i < W.nev; i++) seen[W.ev[i].kind]++;
    }
}
static int px(void) { return (int)(W.h.x >> 8); }
static int py(void) { return (int)(W.h.y >> 8); }
static int jump_height(int hold)                                /* px */
{
    int y0 = py(), top = y0;
    for (int i = 0; i < 120 && !(i > 2 && W.h.ground); i++) { step(i < hold ? IN_JUMP : 0, 1); if (py() < top) top = py(); }
    step(0, 5);
    return y0 - top;
}

#define SKY "part\n"
#define ROW8 "........................................\n........................................\n........................................\n" \
             "........................................\n........................................\n........................................\n" \
             "........................................\n........................................\n"
#define EARTH "########################################\n########################################\n"

int main(void)
{
    char t[160];
    open_level("flat\nrows=11\n\npart\n" ROW8 "..S...................................G.\n" EARTH);
    step(0, 10);
    int low = jump_height(1), mid = jump_height(8), high = jump_height(40);
    snprintf(t, sizeof t, "a tap jumps low, held it jumps higher: %d, %d, %d px", low, mid, high);
    ck(low >= 10 && low <= 30 && mid > low + 8 && high > mid + 8 && high >= 60 && high <= 72, t);
    int f = 0;
    while (W.h.vx < WALK_V && f < 60) step(IN_RIGHT, 1), f++;
    snprintf(t, sizeof t, "walking speed after %d frames", f), ck(f <= 14, t);
    while (W.h.vx < RUN_V && f < 90) step(IN_RIGHT, 1), f++;
    snprintf(t, sizeof t, "... a full run after %d", f), ck(f <= 55, t);
    int x0 = px();
    step(0, 30);
    snprintf(t, sizeof t, "let go it stops within %d px", px() - x0), ck(px() - x0 <= 24 && !W.h.vx, t);

    /* the frames of grace */
    const char *ledge = "a ledge\nrows=11\n\npart\n" ROW8 "..S...................................G.\n##########..............################\n##########..............################\n";
    for (int late = 1; late <= COYOTE + 3; late += COYOTE + 1) {
        open_level(ledge);
        while (W.h.ground || W.t < 5) step(IN_RIGHT, 1);
        step(IN_RIGHT, late - 1);
        step(IN_RIGHT | IN_JUMP, 2);
        snprintf(t, sizeof t, "a jump %d frames after the ledge %s", late, late <= COYOTE ? "still works" : "is too late");
        ck((seen[EV_JUMP] == 1) == (late <= COYOTE), t);
    }
    open_level("flat\nrows=11\n\npart\n" ROW8 "..S...................................G.\n" EARTH);
    step(0, 5), step(IN_JUMP, 3);
    int y0 = (L.start.y - HERO_H);
    while (!(W.h.vy > 0 && py() > y0 - 20)) step(0, 1);
    step(IN_JUMP, 12);
    ck(seen[EV_JUMP] == 2, "a press just before landing jumps as it lands");

    /* a husk: from above it pops, from the side it costs a petal; then nothing hurts for a while; three petals */
    const char *husk = "a husk\nrows=11\n\npart\n" ROW8 "..S.......r...........................G.\n" EARTH;
    open_level(husk);
    step(IN_RIGHT, 60);
    ck(seen[EV_HURT] == 1 && W.h.petals == PETALS - 1 && W.h.safe_t > 40, "running into a husk costs one petal, then the tapir blinks, safe");
    open_level(husk);
    W.h.x = 7 * CELL * SUB;                                     /* out of the start's peace: the husk comes to it */
    for (int i = 0; i < 400 && !seen[EV_POP]; i++) {
        int d = (int)(W.f[0].x >> 8) - px() - HERO_W / 2;
        step(W.h.ground ? (d < 40 && d > 0 ? IN_JUMP : 0) : 0, 1);
    }
    ck(seen[EV_POP] == 1 && !seen[EV_HURT] && W.h.petals == PETALS && W.h.vy < 0, "landing on it pops it, and bounces");
    open_level(husk);
    step(0, 1200);
    ck(!seen[EV_HURT] && W.f[0].live, "it turns back before the start: who stands there is left in peace");
    open_level("a thistle\nrows=11\n\npart\n" ROW8 "..S.......t...........................G.\n" EARTH);
    W.h.x = 7 * CELL * SUB;
    for (int i = 0; i < 400 && !seen[EV_HURT]; i++) {
        int d = (int)(W.f[0].x >> 8) - px() - HERO_W / 2;
        step(W.h.ground ? (d < 40 && d > 0 ? IN_JUMP : 0) : 0, 1);
    }
    ck(!seen[EV_POP] && W.h.petals == PETALS - 1, "a thistle hurts from above too");
    open_level(husk);
    W.h.power = POW_DANDELION;
    step(IN_RIGHT, 60);
    ck(seen[EV_LOSE_POWER] == 1 && !W.h.power && W.h.petals == PETALS, "with a power, a hit takes the power and no petal");
    open_level(husk);
    W.h.petals = 1;
    step(IN_RIGHT, 60);
    ck(seen[EV_DEATH] == 1, "the last petal: a fall");

    /* a pit: back at the checkpoint, whole again */
    open_level("a pit\nrows=11\n\npart\n" ROW8 "..S...C..............................G..\n############......######################\n############......######################\n");
    for (int i = 0; i < 200 && !seen[EV_DEATH]; i++) step(IN_RIGHT, 1);
    ck(seen[EV_CHECK] == 1 && seen[EV_DEATH] == 1, "a sapling is passed, a pit is a fall");
    step(0, DIE_T + 5);
    ck(!W.h.dead_t && W.h.petals == PETALS && px() > 90 && px() < 120 && W.deaths == 1, "... and the tapir stands at the sapling, less than a second later");

    /* a puff that carries sideways: it waits, takes its rider over, waits there, and drifts home when left alone */
    open_level("a puff\nrows=11\n\npart\n" ROW8 "..S....H.......x....................G.\n#####...............##################\n#####...............##################\n");
    int home = W.puff_x[0];
    step(0, 300);
    ck(W.puff_x[0] == home, "a puff nobody rides stays where it is");
    W.h.x = (home + 14) * SUB, W.h.y = (W.puff_y[0] - HERO_H) * SUB, W.h.vx = W.h.vy = 0;
    step(0, 200);
    ck(W.puff_x[0] == L.puff[0].x1 && W.h.ground && abs(px() - W.puff_x[0] - 14) <= 1, "it carries its rider to the far side");
    step(0, 300);
    ck(W.puff_x[0] == L.puff[0].x1, "... and waits there as long as it is stood on");
    W.h.x = 30 * CELL * SUB, W.h.y = (9 * CELL - HERO_H) * SUB;
    step(0, 400);
    ck(W.puff_x[0] == home, "left alone, it drifts home");
    /* a sapling leapt over, far above its crown, counts */
    open_level("high\nrows=16\n\npart\n........................................\n........................................\n........................................\n........................................\n........................................\n" ROW8 "..S.......C.........................G..\n" EARTH);
    W.h.x = 8 * CELL * SUB, W.h.y = 2 * CELL * SUB, W.h.vx = 660, W.h.ground = 0;
    step(IN_RIGHT, 40);
    ck(seen[EV_CHECK] == 1 && W.check == 1, "a sapling leapt over counts, however high");
    /* a direction held on through a fall: not taken at once, so that nobody runs over the same edge again unseeing */
    open_level("a pit\nrows=11\n\npart\n" ROW8 "..S...C..............................G..\n############......######################\n############......######################\n");
    for (int i = 0; i < 300 && !seen[EV_RESPAWN]; i++) step(IN_RIGHT, 1);
    int back = px();
    step(IN_RIGHT, STILL_HELD);
    ck(seen[EV_RESPAWN] == 1 && px() == back, "back at the sapling, the thumb still down: it waits");
    step(IN_RIGHT, 20);
    ck(px() > back, "... then it runs");
    for (int i = 0; i < 300 && seen[EV_RESPAWN] < 2; i++) step(IN_RIGHT, 1);
    step(0, 1), back = px(), step(IN_RIGHT, 20);
    ck(seen[EV_RESPAWN] == 2 && px() > back, "... and a new press runs at once");
    char err[120];
    static level bad;
    ck(level_parse("x\nrows=11\n\npart\n" ROW8 "..S......C.........................G..\n#######......#########################\n#######......#########################\n", &bad, err, sizeof err) < 0, "a sapling over a pit is no level");

    /* the seed: from the pod, over the first mound, into the second */
    open_level("seeds\nrows=11\n\npart\n" ROW8 "..S..a.....m............m.............G.\n" EARTH);
    step(IN_RIGHT, 40);
    ck(seen[EV_SEED] == 1 && W.h.seed == SEED_STALK, "the pod's seed hops onto its back");
    while (px() < 11 * CELL - 40) step(IN_RIGHT, 1);
    step(IN_RIGHT | IN_JUMP, 30), step(IN_RIGHT, 12);
    ck(!seen[EV_PLANT] && px() > 12 * CELL && W.h.seed == SEED_STALK, "jumping over a mound keeps it");
    for (int i = 0; i < 120 && !seen[EV_PLANT]; i++) step(IN_RIGHT, 1);
    y0 = py();
    step(0, 60);
    ck(seen[EV_PLANT] == 1 && !W.h.seed && W.plants[1].type == SEED_STALK, "running onto one plants it");
    ck(py() <= y0 - (STALK_H - 1) * CELL && W.h.ground, "... and the stalk lifts the tapir up");

    /* the dandelion: slow down, only while the button is held */
    open_level("flat\nrows=11\n\npart\n" ROW8 "..S...................................G.\n" EARTH);
    step(0, 5), step(IN_JUMP, 30);
    int t0 = W.t; while (!W.h.ground) step(IN_JUMP, 1);
    int plain = W.t - t0;
    W.h.power = POW_DANDELION;
    step(0, 5), step(IN_JUMP, 30);
    t0 = W.t; while (!W.h.ground && W.t - t0 < 400) step(IN_JUMP, 1);
    snprintf(t, sizeof t, "with the dandelion it sinks slowly: %d frames instead of %d", W.t - t0, plain), ck(W.t - t0 > plain * 2, t);

    /* the water pops what the feet cannot */
    open_level("a thistle\nrows=11\n\npart\n" ROW8 "..S.......t...........................G.\n" EARTH);
    W.h.power = POW_WATER;
    for (int i = 0; i < 200 && !seen[EV_POP]; i++) step(i % 20 == 5 ? IN_ACT : 0, 1);
    ck(seen[EV_SHOT] && seen[EV_POP] == 1 && !seen[EV_HURT], "the water pops a thistle");

    /* the end: the old tree */
    open_level("flat\nrows=11\n\npart\n" ROW8 "..S.......G.............................\n" EARTH);
    step(IN_RIGHT, 60), step(0, GOAL_T + 5);
    ck(seen[EV_GOAL] == 1 && W.done, "touching the old tree ends the level");

    /* the water: a spring fills the basin, one swims, the button held against the wall leaps out */
    const char *lake = "a basin\nrows=11\ntheme=5\n\npart\n"
        "........................................\n........................................\n........................................\n"
        "..S...................................G.\n#####*..............####################\n#####...............####################\n"
        "#####...............####################\n#####...............####################\n#####........s......####################\n" EARTH;
    open_level(lake);
    step(0, 5);
    int dry = W.water[0];
    for (int i = 0; i < 400 && !seen[EV_SPRING]; i++) step(IN_RIGHT, 1);
    ck(seen[EV_SPRING] == 1 && (W.filled & 1), "running over the spring lets the water in");
    step(IN_RIGHT, 260);
    ck(W.water[0] < dry - 40 && W.h.swim, "... it rises, and the tapir swims");
    int petals = W.h.petals;
    for (int i = 0; i < 400 && !(W.h.ground && px() > 20 * CELL - 4); i++) step(IN_RIGHT | IN_JUMP, 1);
    ck(seen[EV_LEAP] >= 1 && W.h.ground && px() > 20 * CELL - 4, "the button held against the wall: up, and out on the bank");
    ck(W.h.petals == petals, "... water hurts nobody");

    /* the bell: day and night change what holds */
    open_level("a bell\nrows=11\ntheme=8\n\npart\n" ROW8 "..S.....n...........j.................G.\n" EARTH);
    int by_day = world_walks(&W, &L, 20, 8);
    for (int i = 0; i < 200 && !seen[EV_BELL]; i++) step(IN_RIGHT, 1);
    ck(seen[EV_BELL] == 1 && W.night, "a bell turns the day into night");
    ck(!by_day && world_walks(&W, &L, 20, 8), "... and the moon's leaves hold");

    /* the frost: no run on it; green ground gives the run-up back */
    open_level("frost\nrows=11\ntheme=11\nfrost=1\n\npart\n" ROW8 "..S...................................G.\n" EARTH);
    int fast = 0;
    step(0, 40);
    for (int i = 0; i < 70; i++) { step(IN_RIGHT, 1); if (W.h.vx > fast) fast = W.h.vx; }
    snprintf(t, sizeof t, "on frost no faster than a walk: %d", fast), ck(fast >= WALK_V - 40 && fast <= WALK_V + 40, t);
    for (int i = 0; i < 90; i++) step(IN_LEFT, 1);
    step(0, 20), fast = 0;
    for (int i = 0; i < 60; i++) { step(IN_RIGHT, 1); if (W.h.vx > fast) fast = W.h.vx; }
    ck(seen[EV_THAW] > 5 && fast > WALK_V + 80, "... walked green, it carries a run");

    /* rising air */
    open_level("air\nrows=11\ntheme=14\n\npart\n"
        "...........||...........................\n...........||...........................\n...........||...........................\n...........||...........................\n"
        "...........||...........................\n...........||...........................\n...........||...........................\n...........||...........................\n"
        "..S........||.........................G.\n" EARTH);
    int start = py(), least = start;
    for (int i = 0; i < 60; i++) step(px() < 11 * CELL ? IN_RIGHT : 0, 1);
    for (int i = 0; i < 160; i++) { step(IN_JUMP, 1); if (py() < least) least = py(); }
    snprintf(t, sizeof t, "rising air lifts the tapir: %d px", start - least), ck(start - least > 80, t);

    /* a boss beaten stays beaten: a moth of the night that reaches the tapir afterwards takes nothing back */
    open_level("a moth\nrows=11\ntheme=10\nboss=3\nnight=1\n\npart\n"
        "........................................\n........................................\n........................................\n"
        "...............................B........\n........................................\n........................................\n"
        "...................................e....\n........................................\n..S...................................#.\n" EARTH);
    W.b.st = B_DIZZY, W.b.hp = 1, W.b.y = 9 * CELL * SUB, W.h.petals = 1, W.h.ground = 0, W.h.vy = 300;
    W.h.x = W.b.x - 6 * SUB, W.h.y = W.b.y - 60 * SUB;
    step(0, 60);
    ck(seen[EV_BOSS_OVER] == 1, "the third stomp: the boss is beaten");
    step(0, 600);
    ck(!seen[EV_DEATH] && !seen[EV_HURT] && W.done, "... and nothing hurts any more on the way to the end");
    printf(fails ? "test_rules: FAILED (%d)\n" : "test_rules: all passed\n", fails);
    return fails != 0;
}
