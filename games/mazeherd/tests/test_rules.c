/*
 * Bunny Bedlam: the rules without a screen. The garden (no corner a bear can't reach, every doorway one block shuts); the
 * bears (they reach a bunny anywhere, go round a wall while that is shorter, through it when there is no way round); the
 * blocks (nobody can be walled in for good); the cot; the music box; and nights played by bunnies of three skills.
 *     mazeherd_rules             the checks
 *     mazeherd_rules --bots N [NIGHT]     the balance: N nights a line (DESIGN.md "Balance")
 *     mazeherd_rules --maze N [NIGHT [BUILDER]]     does it matter where one builds?
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE.
 */
#include "rules.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failures;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static mh_world w;
static const mh_input none[RUNNERS];

static void place(int i, int c) { w.r[i].x = (c % GW * CELL + 8) * ONE, w.r[i].y = (c / GW * CELL + 8) * ONE; }
static void block(int c, int kind, int hp) { if (!w.block[c]) w.blocks++; w.block[c] = (uint8_t)kind, w.hp[c] = (uint8_t)hp; w.changed++; }
/* one bunny that stands still on cell c, one bear in its garden */
static void alone(int c, int night)
{
    mh_world_init(&w, 7, night, 4, 0);
    for (int i = 1; i < RUNNERS; i++) w.r[i].state = R_BED;
    w.bears = 1;
    place(0, c);
    for (int k = 0; k < FIELDS; k++) mh_field_now(&w, k);
}
static int until_caught(int most)
{
    for (int t = 0; t < most; t++) {
        mh_world_step(&w, none);
        if (w.r[0].state != R_RUN) return t + 1;
    }
    return 0;
}

static void garden(int night)
{
    mh_world_init(&w, 1, night, 1, 0);
    int seen = 0, open = 0;
    static uint16_t q[CELLS];
    static uint8_t in[CELLS];
    memset(in, 0, sizeof in);
    int head = 0, tail = 0, a = DOOR_Y * GW + DOOR_X;
    CHECK(w.fit[a], "night %d: no room before the bears' door", night);
    in[a] = 1, q[tail++] = (uint16_t)a;
    while (head < tail) {
        a = q[head++];
        for (int d = 1; d <= 4; d++) { int n = a + mh_dy[d] * GW + mh_dx[d]; if (n >= 0 && n < CELLS && w.fit[n] && !in[n]) in[n] = 1, q[tail++] = (uint16_t)n; }
    }
    for (int c = 0; c < CELLS; c++) {
        if (SOLID(w.ground[c])) continue;
        open++;
        int ok = in[c] || (c % GW && in[c - 1]) || (c >= GW && in[c - GW]) || (c > GW && in[c - GW - 1]);
        CHECK(ok, "night %d: a bear can't reach %d,%d", night, c % GW, c / GW);
        seen += ok;
        if (w.ground[c] == G_PATH) {                    /* a doorway: the block in its middle shuts it */
            int plug = 0;
            for (int d = -1; d <= 1; d++) plug |= (w.ground[c + d] == G_PATH && mh_plugs(&w, c + d)) || (w.ground[c + d * GW] == G_PATH && mh_plugs(&w, c + d * GW));
            CHECK(plug, "night %d: no single block shuts the doorway at %d,%d", night, c % GW, c / GW);
        }
    }
    for (int i = 0; i < RUNNERS; i++) CHECK(!SOLID(w.ground[mh_cell(w.r[i].x, w.r[i].y)]), "night %d: bunny %d starts in a hedge", night, i);
    if (!night) printf("the garden: %d open cells, all in the bears' reach: %s\n", open, seen == open ? "yes" : "no");
}

static void bears(void)
{
    /* a bunny that stands still is found, wherever it stands */
    int worst = 0;
    for (int c = 0; c < CELLS; c += 7) {
        mh_world_init(&w, 1, 0, 1, 0);
        if (SOLID(w.ground[c])) continue;
        alone(c, 0);
        if (mh_near_cot(&w.r[0])) continue;             /* (it would wake the others) */
        int t = until_caught(70 * SEC);
        CHECK(t, "nobody comes for the bunny on %d,%d", c % GW, c / GW);
        if (t > worst) worst = t;
    }
    printf("a bunny that never moves is caught within %d s\n", worst / SEC);
    /* walled in: they break in, sooner through pillows than through bricks */
    int time[3] = {0};
    for (int kind = 0; kind < 3; kind++) {
        int c = 16 * GW + 4;
        alone(c, 0);
        for (int y = -2; y <= 2; y++)
            for (int x = -2; x <= 2; x++) {
                int n = c + y * GW + x;
                if ((y == -2 || y == 2 || x == -2 || x == 2) && !SOLID(w.ground[n]) && kind) block(n, kind, kind == 1 ? PILLOW_HP : BRICK_HP);
            }
        time[kind] = until_caught(120 * SEC);
        CHECK(time[kind], "a sealed box (%d) is safe for ever", kind);
    }
    CHECK(time[1] > time[0] + 60 && time[2] > time[1] + 120, "walls buy no time: %d, %d, %d frames", time[0], time[1], time[2]);
    printf("in the open caught after %d s, behind pillows %d s, behind bricks %d s\n", time[0] / SEC, time[1] / SEC, time[2] / SEC);
    /* round a short wall, through a long one: a wall right across, with or without a gap */
    for (int gap = 0; gap < 2; gap++) {
        alone(8 * GW + 33, 0);
        int hits = 0;
        for (int c = 0; c < CELLS; c++)                 /* the room top right: every way in, or all but one */
            if (w.ground[c] == G_PATH && c % GW >= 26 && c / GW <= 10 && !(gap && c / GW == 10)) block(c, B_BRICK, BRICK_HP);
        for (int k = 0; k < FIELDS; k++) mh_field_now(&w, k);
        for (int t = 0; t < 90 * SEC && w.r[0].state == R_RUN; t++) { mh_world_step(&w, none); hits += w.events & EV_BLOW ? 1 : 0; }
        CHECK(w.r[0].state != R_RUN, "gap %d: the bear never came", gap);
        CHECK(gap ? !hits : hits > 5, "gap %d: %d blows", gap, hits);
    }
}

/* any heap of blocks: the bear still comes, and a bunny in the middle of it still gets out */
static void heaps(void)
{
    uint32_t rng = 4711;
    int worst = 0, slow = 0;
    for (int k = 0; k < 40; k++) {
        int c, most = 40 + k * 5;
        mh_world_init(&w, (uint32_t)k + 1, k & 1, 4, 0);
        do c = mh_dice(&rng, CELLS); while (SOLID(w.ground[c]) || w.ground[c] == G_DOOR);
        alone(c, k & 1);
        if (mh_near_cot(&w.r[0])) continue;
        for (int i = 0; i < most; i++) {                /* half of them close round it */
            int n = i & 1 ? mh_dice(&rng, CELLS) : c + (mh_dice(&rng, 9) - 4) * GW + mh_dice(&rng, 9) - 4;
            if (n < 0 || n >= CELLS || n == c || SOLID(w.ground[n]) || w.ground[n] == G_DOOR) continue;
            block(n, 1 + mh_dice(&rng, 2), 0);
            w.hp[n] = w.block[n] == B_PILLOW ? PILLOW_HP : BRICK_HP;
        }
        for (int f = 0; f < FIELDS; f++) mh_field_now(&w, f);
        int t = until_caught(120 * SEC);
        CHECK(t, "heap %d: nobody comes for the bunny on %d,%d", k, c % GW, c / GW);
        if (t > worst) worst = t;
        /* out: over the blocks to the first cell four steps away, by the shortest way over open ground */
        static uint16_t q[CELLS], from[CELLS], d[CELLS];
        int head = 0, tail = 0, goal = -1;
        w.quiet = 1, w.bears = 0;
        w.r[0].state = R_RUN, w.phase = P_PLAY, w.r[0].fresh = 0;
        place(0, c);
        memset(d, 255, sizeof d);
        d[c] = 0, q[tail++] = (uint16_t)c;
        while (head < tail && goal < 0) {
            int o = q[head++];
            if (d[o] == 6) goal = o;
            for (int i = 1; i <= 4; i++) { int n = o + mh_dy[i] * GW + mh_dx[i]; if (!SOLID(w.ground[n]) && d[n] == 0xffff) d[n] = (uint16_t)(d[o] + 1), from[n] = (uint16_t)o, q[tail++] = (uint16_t)n; }
        }
        CHECK(goal >= 0, "heap %d: no way out at all", k);
        int way[8], n = 0;
        for (int o = goal; o != c && n < 8; o = from[o]) way[n++] = o;
        for (t = 0; n && t < 20 * SEC; t++) {
            int gx = (way[n - 1] % GW * CELL + 8) * ONE - w.r[0].x, gy = (way[n - 1] / GW * CELL + 8) * ONE - w.r[0].y;
            mh_input in[RUNNERS] = {{(int8_t)(gx > 512 ? 1 : gx < -512 ? -1 : 0), (int8_t)(gy > 512 ? 1 : gy < -512 ? -1 : 0), 0}};
            if (!in[0].dx && !in[0].dy) { n--; continue; }
            mh_world_step(&w, in);
        }
        CHECK(!n, "heap %d: the bunny on %d,%d can't get out", k, c % GW, c / GW);
        if (t > slow) slow = t;
    }
    printf("40 heaps of up to 235 blocks: caught within %d s, six cells out of the heap within %d.%d s\n", worst / SEC, slow / SEC, slow * 10 / SEC % 10);
}

/* whatever is built round a bunny, it climbs out */
static void walls(void)
{
    static const int8_t to[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    for (int d = 0; d < 4; d++) {
        mh_world_init(&w, 5, 0, 1, 0);
        w.quiet = 1;
        int c = 7 * GW + 8;
        place(0, c);
        for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) if ((x || y) && !SOLID(w.ground[c + y * GW + x])) block(c + y * GW + x, B_BRICK, BRICK_HP);
        mh_input in[RUNNERS] = {{to[d][0], to[d][1], 0}};
        int x0 = w.r[0].x, y0 = w.r[0].y;
        if (d == 0) in[0].dx = -1;
        for (int t = 0; t < 5 * SEC; t++) mh_world_step(&w, in);
        int far = abs(w.r[0].x - x0) + abs(w.r[0].y - y0);
        CHECK(far > 20 * ONE, "walled in for good, direction %d (%d px)", d, far / ONE);
    }
    /* building: behind who runs, before who stands, never on somebody or on the door, only with stars */
    mh_world_init(&w, 5, 0, 1, 0);
    w.quiet = 1;
    for (int i = 0; i < STARS; i++) w.star[i].kind = 0;
    place(0, 7 * GW + 8);
    mh_input in[RUNNERS] = {{1, 0, ACT_PILLOW}};
    mh_world_step(&w, in);
    CHECK(!w.blocks && (w.events & EV_POOR), "a pillow for nothing");
    w.r[0].stars = 3;
    mh_world_step(&w, in);
    CHECK(w.block[7 * GW + 7] == B_PILLOW && w.r[0].stars == 2, "no pillow behind the runner");
    in[0].dx = 0;
    for (int x = 0; x < CELL; x++) {                    /* one thumb: it stops, then taps; wherever in the cell it stands */
        for (int late = 0; late < 2; late++) {
            place(0, 7 * GW + 8);
            w.r[0].x += (x - 8) * ONE, w.r[0].dir = 2, w.r[0].ran = late ? 0 : 5, w.r[0].stars = 1;
            w.block[7 * GW + 7] = w.block[7 * GW + 9] = B_NONE, w.blocks = 0;
            mh_world_step(&w, in);
            CHECK(w.block[7 * GW + (late ? 9 : 7)] == B_PILLOW, "%s, at %d px: no pillow", late ? "it stands" : "it has just stopped", x);
        }
    }
    place(0, 7 * GW + 8);
    w.r[0].ran = 0;
    in[0] = (mh_input){1, 0, 0};
    mh_world_step(&w, in);
    in[0].dx = 0;
    for (int t = 0; t < BEHIND_T - 1; t++) mh_world_step(&w, in);
    CHECK(w.r[0].ran == 1, "it counts as running for %d frames too many or too few", w.r[0].ran - 1);
    in[0] = (mh_input){1, 0, ACT_PILLOW_HELD};
    w.r[0].stars = 20;
    for (int t = 0; t < 120; t++) mh_world_step(&w, in);
    CHECK(w.blocks >= 7, "a held button lays a row: %d", w.blocks);
}

/* a block that shuts a gap holds, any other is kicked away; a tap beside the gap's middle finds it; a bear shut out turns away */
static void maze_rules(void)
{
    mh_world_init(&w, 5, 0, 1, 0);
    int door = 3 * GW + 9;                              /* the doorway in the hedge above the room on the left, three wide */
    CHECK(w.ground[door - 1] == G_PATH && w.ground[door + 1] == G_PATH && w.ground[door - 2] == G_HEDGE && w.ground[door + 2] == G_HEDGE, "the doorway has moved");
    CHECK(mh_shuts(&w, door) && !mh_shuts(&w, door - 1) && !mh_shuts(&w, 7 * GW + 8), "what shuts the doorway?");
    block(door, B_PILLOW, PILLOW_HP), block(7 * GW + 8, B_BRICK, BRICK_HP);
    CHECK(mh_blows(&w, door) == PILLOW_HP && mh_blows(&w, 7 * GW + 8) == LOOSE_HP, "what holds: %d, %d", mh_blows(&w, door), mh_blows(&w, 7 * GW + 8));
    CHECK(!mh_shuts(&w, door - 1) && mh_plugs(&w, door - 1), "a gap is shut twice");
    /* a wall of one's own: gaps of one cell in it stop a bear, too */
    for (int x = 4; x <= 12; x += 2) block(5 * GW + x, B_PILLOW, PILLOW_HP);
    for (int x = 4; x <= 12; x += 2) CHECK(mh_blows(&w, 5 * GW + x) == PILLOW_HP, "a wall right across the room does not hold at %d", x);
    for (int side = -1; side <= 1; side++) {            /* down through the doorway, on its left, its middle, its right */
        mh_world_init(&w, 5, 0, 1, 0);
        w.quiet = 1;
        for (int i = 0; i < STARS; i++) w.star[i].kind = 0;
        w.r[0].stars = 1;
        place(0, door + side);
        w.r[0].y += CELL * ONE, w.r[0].dir = 3;
        mh_input in[RUNNERS] = {{0, 1, ACT_PILLOW}};
        mh_world_step(&w, in);
        CHECK(w.block[door] == B_PILLOW && (w.events & EV_HOLD), "through the doorway at %d: it stays open", side);
    }
    alone(7 * GW + 8, 0);                               /* the bear comes by the doorway; it is shut before its nose */
    w.r[0].human = 1, w.r[0].stars = BRICK_COST;
    w.b[0].mode = M_WALK, w.b[0].ax = w.b[0].bx = 9, w.b[0].ay = w.b[0].by = 1, w.b[0].x = 10 * CELL * ONE, w.b[0].y = 2 * CELL * ONE, w.b[0].wait = 9999;
    place(0, door + GW), w.r[0].dir = 3;
    for (int k = 0; k < FIELDS; k++) mh_field_now(&w, k);
    mh_input in[RUNNERS] = {{0, 1, ACT_BRICK}};
    int turned = 0, held = 0, huh = 0;
    for (int t = 0; t < 3 * SEC; t++) {
        mh_world_step(&w, in);
        held |= (w.events & EV_HOLD) != 0, turned |= (w.events & EV_FOOLED) != 0, huh |= w.b[0].mode == M_HUH;
        in[0].act = 0;
    }
    CHECK(held && turned && huh, "shut out before its nose: holds %d, turned %d, wonders %d", held, turned, huh);
}

static void cot(void)
{
    mh_world_init(&w, 5, 0, 1, 0);
    for (int i = 1; i < RUNNERS; i++) w.r[i].state = R_BED;
    w.quiet = 1;
    place(0, (COT_Y - 1) * GW + COT_X + 1);
    for (int t = 0; t < FREE_T + 2; t++) mh_world_step(&w, none);
    CHECK(mh_awake(&w) == 4 && w.r[0].freed == 3 && w.r[0].score >= 3 * FREE_POINTS, "the cot: %d awake, %d freed", mh_awake(&w), w.r[0].freed);
    /* two players: out by himself: the last press is a wriggle, not a pillow */
    mh_world_init(&w, 5, 0, 2, 0);
    w.quiet = 1, w.r[0].state = R_BED, w.r[0].stars = 5;
    mh_input tap[RUNNERS] = {{0, 0, ACT_PILLOW}};
    for (int t = 0; t < WRIGGLE; t++) mh_world_step(&w, tap);
    CHECK(w.r[0].state == R_RUN && w.r[0].stars == 5 && !w.blocks, "out of the cot: state %d, %d stars, %d blocks", w.r[0].state, w.r[0].stars, w.blocks);
    /* one player: his first hug is the end, whoever else is up; a friend's is not. Two: the night goes on */
    for (int players = 1; players <= 2; players++) {
        mh_world_init(&w, 7, 0, players, 0);
        w.bears = 1;
        place(0, 16 * GW + 4), place(1, 29 * GW + 4), place(2, 29 * GW + 4), place(3, 29 * GW + 4);
        for (int k = 0; k < FIELDS; k++) mh_field_now(&w, k);
        CHECK(until_caught(170 * SEC) && w.phase == (players < 2 ? P_LOST : P_PLAY) && mh_awake(&w) >= 1, "%d players, the first hugged: phase %d", players, w.phase);
    }
    mh_world_init(&w, 5, 0, 1, 0);
    w.quiet = 1, w.r[1].state = w.r[2].state = w.r[3].state = R_BED;
    mh_world_step(&w, none);
    CHECK(w.phase == P_PLAY, "his friends are in the cot, and the night is lost");
    /* the first half minute: nobody charges, and they walk slower than ever after */
    mh_world_init(&w, 5, 2, 1, 0);
    int slow = mh_bear_v(&w), charged = 0;
    for (; w.t < CALM_T - 1 && w.phase == P_PLAY;) mh_world_step(&w, none), charged |= (w.events & EV_WIND) != 0;
    w.t = CALM_T;
    CHECK(!charged && slow < mh_bear_v(&w), "no calm start: charged %d, pace %d", charged, slow);
    /* after that a charge is announced for 36 frames at least, on every level, one player's bear never sooner */
    for (int level = 0; level < LEVELS; level++) {
        alone(16 * GW + 4, 0);
        w.players = 1, w.level = (uint8_t)level, w.t = CALM_T, w.b[0].mode = M_WIND, w.b[0].t = 0;
        int t = 0;
        while (w.b[0].mode == M_WIND && t < 99) mh_world_step(&w, none), t++;
        CHECK(t >= 36 && w.b[0].mode == M_CHARGE, "level %d: a charge after %d frames", level, t);
    }
    /* everybody in bed: lost; the last one freed by a music box */
    alone(16 * GW + 4, 0);
    CHECK(until_caught(70 * SEC) && w.phase == P_LOST, "all caught, and the night goes on");
    mh_world_init(&w, 5, 0, 1, 0);
    w.quiet = 1;
    w.b[0].mode = M_CARRY, w.b[0].has = 2, w.r[1].state = R_CAUGHT;
    block((DOOR_Y + 3) * GW + DOOR_X, B_MUSIC, MUSIC_HP);
    mh_world_step(&w, none);
    CHECK(w.b[0].mode == M_DOZE && w.r[1].state == R_RUN, "the music does not stop a bear");
    /* a night that is slept through ends at dawn */
    mh_world_init(&w, 5, 0, 1, 0);
    w.quiet = 1;
    for (int t = 0; t < NIGHT_T(w.night); t++) mh_world_step(&w, none);
    CHECK(w.phase == P_DAWN && w.r[0].score >= HOURS * HOUR_POINTS + DAWN_POINTS, "no dawn (%d)", w.phase);
}

/* somebody at a phone: he plays as skill 0 or 2, but his thumb comes late (frames), and now and then he only looks on for a second */
static mh_input person(int late, uint32_t *rng)
{
    static mh_input line[32];
    static int looks;
    mh_input in = {0, 0, 0};
    if (w.t < 2) memset(line, 0, sizeof line), looks = 0;
    if (w.t < 2 * SEC && late > 10) return in;                         /* what is this? */
    mh_think(&w, 0, &in);
    if (looks) looks--, in = (mh_input){0, 0, 0};
    else if (late > 10 && mh_dice(rng, 9 * SEC) == 0) looks = 50;
    memmove(line + 1, line, sizeof line - sizeof line[0]);
    line[0] = in;
    in = line[late];
    if (in.act && line[late + 1].act) in.act = 0;                       /* a press, not a held button */
    return in;
}

static int pct(const int *v, int n, int limit) { int k = 0; for (int i = 0; i < n; i++) k += v[i] >= limit; return k * 100 / n; }
static int by_num(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

static void bots(int runs, int table, int only, int thumb)
{
    static int score[1000], secs_of[1000];
    for (int night = only ? only - 1 : 0; night < (only ? only : table ? NIGHTS : 1); night++)
        for (int level = -1; level < THINK_FRIEND; level++) {
            int won = 0, caught = 0, freed = 0, built = 0, first = 0;
            long secs = 0;
            for (int r = 0; r < runs; r++) {
                mh_world_init(&w, (uint32_t)(r * 977 + 5), night, 0, 0);
                static const uint8_t late[THINK_FRIEND] = {16, 11, 3};
                uint32_t rng = (uint32_t)r * 31 + 7;
                if (thumb || level < 0) w.r[0].human = 1;               /* (level -1: nobody touches it) */
                w.think[0] = (uint8_t)(level < 0 ? 0 : level);          /* the player; his friends are always the same */
                int f = 0;
                while (w.phase == P_PLAY) {
                    int b = w.blocks;
                    mh_input in[RUNNERS] = {{0, 0, 0}};
                    if (thumb && level >= 0) in[0] = person(late[level], &rng);
                    mh_world_step(&w, in);
                    built += w.blocks > b;
                    if (!f && w.catches) f = w.t;
                }
                won += w.phase == P_DAWN, secs += w.t / SEC, caught += w.r[0].caught, freed += w.r[0].freed, first += f / SEC;
                score[r] = w.r[0].score, secs_of[r] = w.t / SEC;
            }
            qsort(score, (size_t)runs, sizeof score[0], by_num);
            qsort(secs_of, (size_t)runs, sizeof score[0], by_num);
            if (table) printf("night %d, skill %d: dawn %d%%, %ld s, score %d / %d / %d, caught %d.%d, freed %d.%d, first catch after %d s, %d blocks\n", night + 1, level,
                              won * 100 / runs, secs / runs, score[runs / 10], score[runs / 2], score[runs * 9 / 10], caught / runs, caught * 10 / runs % 10,
                              freed / runs, freed * 10 / runs % 10, first / runs, built / runs);
            if (table) printf("    seconds %d / %d / %d; points >= 20 40 60 80 100 150 200 300 400 500: %d %d %d %d %d %d %d %d %d %d %%\n", secs_of[runs / 10], secs_of[runs / 2], secs_of[runs * 9 / 10],
                              pct(score, runs, 20), pct(score, runs, 40), pct(score, runs, 60), pct(score, runs, 80), pct(score, runs, 100), pct(score, runs, 150), pct(score, runs, 200), pct(score, runs, 300), pct(score, runs, 400), pct(score, runs, 500));
            int mid = secs_of[runs / 2];                    /* the aims for a newcomer's first night */
            if (level < 0) CHECK(secs_of[0] >= 12, "nobody plays: hugged after %d s already", secs_of[0]);
            if (!level && !night && thumb) CHECK(mid >= 38 && mid <= 100, "a first-timer lasts %d s", mid);
            if (level == 2 && !night) CHECK(mid >= 100, "a good player lasts %d s only", mid);
        }
}

/* does it matter where one builds? The same good runner with four ways to spend its stars: not at all; anywhere, whenever it has some;
   in every gap it runs through; its own way; and its own way, but it leaves its friends in the cot */
static const char *const builder[5] = {"only runs", "anywhere", "every gap", "well", "well, frees nobody"};
static long ticks, overlaps, fools;
static int maze_night(int style, int night, uint32_t seed, int *built)
{
    uint32_t rng = seed * 31 + 7;
    int last = -1;
    mh_world_init(&w, seed, night, 1, 0);
    w.think[0] = 2;
    while (w.phase == P_PLAY) {
        mh_input in[RUNNERS] = {{0, 0, 0}};
        mh_runner *r = &w.r[0];
        int s = r->stars;
        for (int i = 1; style == 4 && i < RUNNERS; i++) if (w.r[i].state == R_BED) w.r[i].state = R_CAUGHT;
        mh_think(&w, 0, &in[0]);
        for (int i = 1; style == 4 && i < RUNNERS; i++) if (w.r[i].state == R_CAUGHT && !w.r[i].bear) w.r[i].state = R_BED;
        if (r->state == R_BED) in[0].act = w.t % 15 ? 0 : ACT_PILLOW;
        else if (style < 3) {
            int c = r->moving ? mh_build_cell(&w, 0) : -1;
            in[0].act = 0;
            if (c >= 0 && c != last && style && (style == 1 ? mh_dice(&rng, 100) < 40 : mh_shuts(&w, c)))
                in[0].act = s >= MUSIC_COST && mh_dice(&rng, 2) ? ACT_MUSIC : s >= BRICK_COST + 1 && !(style == 1 && mh_dice(&rng, 2)) ? ACT_BRICK : ACT_PILLOW;
            if (c >= 0) last = c;
        }
        mh_world_step(&w, in);
        ticks++, fools += w.events & EV_FOOLED ? 1 : 0;
        for (int i = 0, in_one = 0; i < RUNNERS && !in_one; i++)
            for (int k = 0; k < i; k++)
                if (w.r[i].state == R_RUN && w.r[k].state == R_RUN && abs(w.r[i].x - w.r[k].x) < 8 * ONE && abs(w.r[i].y - w.r[k].y) < 8 * ONE) { overlaps++, in_one = 1; break; }
        *built += r->made == 2 && !r->made_t;
    }
    return w.phase == P_DAWN;
}

static void maze(int runs, int night0, int night1, int only)
{
    for (int night = night0; night <= night1; night++)
        for (int style = only < 0 ? 0 : only; style < (only < 0 ? 5 : only + 1); style++) {
            int won = 0, built = 0, freed = 0;
            long secs = 0;
            ticks = overlaps = fools = 0;
            static int len[1000];
            for (int r = 0; r < runs; r++) won += maze_night(style, night, (uint32_t)(r * 977 + 5), &built), secs += len[r] = w.t / SEC, freed += w.r[0].freed;
            qsort(len, (size_t)runs, sizeof len[0], by_num);
            printf("night %d, %-18s: dawn %3d%%, %ld s (half of them %d), %d blocks, freed %d.%d, %ld bears turned, friends in one place %ld.%ld%%\n", night + 1, builder[style], won * 100 / runs, secs / runs, len[runs / 2], built / runs, freed / runs, freed * 10 / runs % 10, fools / runs, overlaps * 100 / ticks, overlaps * 1000 / ticks % 10);
        }
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc > 2 && !strcmp(argv[1], "--bots")) { bots(atoi(argv[2]) > 1000 ? 1000 : atoi(argv[2]), 1, argc > 3 ? atoi(argv[3]) : 0, argc > 4); return 0; }
    if (argc > 2 && !strcmp(argv[1], "--maze")) { maze(atoi(argv[2]), argc > 3 ? atoi(argv[3]) - 1 : 2, argc > 3 ? atoi(argv[3]) - 1 : 4, argc > 4 ? atoi(argv[4]) : -1); return 0; }
    garden(0), garden(1);
    bears();
    heaps();
    walls();
    maze_rules();
    cot();
    bots(20, 0, 0, 1);
    int up[3] = {0}, built[3] = {0};                    /* where one builds matters: the seconds he stays up */
    for (int k = 0; k < 3; k++)
        for (uint32_t r = 0; r < 60; r++) maze_night(k == 2 ? 3 : k, 4, r * 977 + 5, &built[k]), up[k] += w.t / SEC;
    printf("night 5, up for: only runs %d s, builds anywhere %d s (%d blocks), well %d s (%d blocks)\n", up[0] / 60, up[1] / 60, built[1] / 60, up[2] / 60, built[2] / 60);
    CHECK(up[2] * 4 >= up[1] * 5 && up[2] * 4 >= up[0] * 5, "a good maze is no better than blocks anywhere, or none");
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
