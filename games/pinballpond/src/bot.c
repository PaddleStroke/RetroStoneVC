/*
 * Pinball Pond: the test hook's players (--opt bot=N, botlevel=0..2) and the balance's measure (tests/test_rules.c). They
 * press the two flipper buttons, nothing else, and they are wrong as people are: each flip comes some frames too early or
 * too late (a bell curve as wide as SKILL says), and now and then not at all.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE.
 */
#include "game.h"
#include "table.h"

/* wide: the spread of its timing (standard deviation, tenths of a frame); asleep: flips missed, per cent; both: flips with
 * the two fingers at once, per cent; aims: chooses a shot; holds: catches a slow ball on a raised flipper first */
static const struct { int wide, asleep, both, aims, holds; } SKILL[BOT_LEVELS] = {{45, 14, 45, 0, 0}, {25, 6, 12, 1, 0}, {15, 2, 0, 1, 1}};

/* where the ball is on the flipper (px from its pivot, along it) for each shot: the lane on its own side, what is above
 * the near sling, the middle, the far island, the far lane (measured: tests/test_rules.c, "aim") */
enum { SHOT_NEAR, SHOT_SIDE, SHOT_MIDDLE, SHOT_ACROSS, SHOT_FAR, SHOTS };
static const int AIM_AT[SHOTS] = {21, 28, 34, 37, 39};

void bot_init(bot *b, uint32_t seed)
{
    *b = (bot){.aim = {-1, -1}};
    rs_rng_seed(&b->rng, seed ^ 0x51ed270bu);
}

/* about a bell curve: the sum of 4 dice; the result in tenths of a frame */
static int late(bot *b, int wide)
{
    int s = 0;
    for (int i = 0; i < 4; i++) s += rs_rng_range(&b->rng, 201) - 100;
    return s * wide / 115;
}

static int choose(bot *b, const world *w, int side, int level)
{
    const seat *s = &w->s[w->cur];
    if (!SKILL[level].aims) return 24 + rs_rng_range(&b->rng, 15);
    int k = rs_rng_range(&b->rng, 10), shot;
    if (!(s->guards >> side & 1) && k < 4) return AIM_AT[SHOT_NEAR];    /* its froglet: the loop brings it back */
    switch (s->phase) {
    case Q_LILIES: {                            /* a flower that is still closed */
        static const int left[LILY_COUNT] = {SHOT_NEAR, SHOT_FAR, SHOT_SIDE, SHOT_ACROSS, SHOT_NEAR, SHOT_FAR};
        int i = rs_rng_range(&b->rng, LILY_COUNT);
        while (s->lilies >> i & 1) i = (i + 1) % LILY_COUNT;
        shot = side ? SHOT_FAR - left[i] : left[i];
        break;
    }
    case Q_HERON:
    case Q_POOL: shot = k < 8 ? SHOT_MIDDLE : SHOT_NEAR; break;
    default: shot = k < 4 ? SHOT_NEAR : k < 7 ? (side ? SHOT_ACROSS : SHOT_SIDE) : SHOT_FAR; break;
    }
    return AIM_AT[shot];
}

void bot_decide(bot *b, const world *w, int level, input *in)
{
    in->l = in->r = 0;
    level = level < 0 ? 0 : level >= BOT_LEVELS ? BOT_LEVELS - 1 : level;
    if (w->b[0].state == B_LANE) {              /* the launch: a while after the ball is there, a hold of some length */
        if (w->b[0].t < 40) { b->launch = 5 + rs_rng_range(&b->rng, 22); return; }
        in->l = w->b[0].t < 40 + b->launch;
        return;
    }
    for (int f = 0; f < 2; f++) {
        int *hold = &b->hold[f], *wait = &b->wait[f], near = 0;
        if (*hold > 0) { --*hold; if (!*hold) *wait = 7; }
        else if (*wait > 0) --*wait;
        for (int i = 0; i < BALLS; i++) {
            const ball *a = &w->b[i];
            if (a->state != B_PLAY || a->y < 340 * ONE || a->y > 425 * ONE) continue;
            /* as if it were the left flipper: the place along it (at) and above it (up), in 1/10 px */
            int32_t dx = f ? 2 * TABLE_MID * ONE - a->x : a->x, vx = f ? -a->vx : a->vx;
            dx -= FLIP_X * ONE;
            int32_t dy = a->y - FLIP_Y * ONE;
            const int32_t c = FLIP_DIR[0][0], s = FLIP_DIR[0][1];
            int at = (int)(((int64_t)dx * c + (int64_t)dy * s) * 10 >> 30), up = (int)(((int64_t)dx * s - (int64_t)dy * c) * 10 >> 30) - 100;
            int va = (int)(((int64_t)vx * c + (int64_t)a->vy * s) * 10 >> 30), vu = (int)(((int64_t)vx * s - (int64_t)a->vy * c) * 10 >> 30);
            if (at < -120 || at > 480 || up < -60) continue;
            near = 1;
            if (*hold > 0) {                    /* a ball caught and quiet: let it roll, then aim */
                if (b->aim[f] == -2 && *hold > 30 && a->still > 12) *hold = 20 + rs_rng_range(&b->rng, 10);
                continue;
            }
            if (*wait > 0) continue;
            if (b->aim[f] < 0) {                /* a new ball on its way: a plan, and its mistake */
                b->aim[f] = choose(b, w, f, level) * 10 + (rs_rng_range(&b->rng, 100) < SKILL[level].asleep ? 5000 : 0);
                b->late[f] = late(b, SKILL[level].wide);
                b->hold_it[f] = SKILL[level].holds && rs_rng_range(&b->rng, 100) < 60;
            }
            int go = 0;
            if (b->hold_it[f] && at < 160 && up < 40 && va < 26 && va > -10) {          /* catch it */
                *hold = 160, b->aim[f] = -2, b->hold_it[f] = 0;
                continue;
            }
            if (up < 25) {                      /* it rolls: at the place of the shot */
                go = b->aim[f] < 5000 && at + va * (10 - b->late[f]) / 10 >= b->aim[f];
            } else if (vu < -8) {               /* it falls: as it comes down, if that is on the flipper */
                int land = up * 10 / -vu, there = at + va * land / 10;        /* tenths of a frame */
                go = b->aim[f] < 5000 && land <= 15 - b->late[f] + 10 && there > 60 && there < 440;
            }
            if (go) {
                *hold = 12, b->aim[f] = -1;
                if (rs_rng_range(&b->rng, 100) < SKILL[level].both && !b->hold[!f]) b->hold[!f] = 12;
            }
        }
        if (!near && !*hold) b->aim[f] = -1;
    }
    in->l = b->hold[0] > 0, in->r = b->hold[1] > 0;
}
