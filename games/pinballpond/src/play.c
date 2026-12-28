/*
 * Pinball Pond: the rules (DESIGN.md "Rules"). No drawing, no sound: deterministic, tests/test_rules.c plays it alone.
 * The quest of a round: open the six water lilies, wake and drive away the heron, throw the ball into its whirlpool,
 * and play the three balls that come back; then the next round, a few hours later in the day.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE.
 */
#include "game.h"
#include "table.h"
#include <string.h>

#define ALL_LILIES ((1 << LILY_COUNT) - 1)
#define LONG_AGO 9999

static seat *me(world *w) { return &w->s[w->cur]; }
int heron_awake(const world *w) { return w->s[w->cur].phase == Q_HERON; }

static int open_lilies(const seat *s)
{
    int n = 0;
    for (int i = 0; i < LILY_COUNT; i++) n += s->lilies >> i & 1;
    return n;
}

int balls_out(const world *w)
{
    int n = w->multi_left;
    for (int i = 0; i < BALLS; i++) n += w->b[i].state != B_OFF && w->b[i].state != B_GULP;
    return n;
}

int leaf_left(const world *w)
{
    return w->s[w->cur].leaf ? LONG_AGO : w->saves && w->save_t > SAVE_GRACE ? w->save_t - SAVE_GRACE : 0;
}

int sky_of(const world *w)
{
    const seat *s = &w->s[w->cur];
    int open = open_lilies(s);
    return (s->round - 1) * 12 + (s->phase == Q_LILIES ? open : s->phase == Q_HERON ? 7 : s->phase == Q_POOL ? 9 : 11);
}

/* points, times this ball's multiplier, shown rising from (x, y) when they are worth it */
static void score(world *w, int n, int x, int y, int show)
{
    seat *s = me(w);
    n *= s->mult;
    s->score = s->score > SCORE_MAX - n ? SCORE_MAX : s->score + n;
    w->ev_x = x;
    if (!show) return;
    pop *p = &w->p[w->pop_i];
    w->pop_i = (w->pop_i + 1) % POPS;
    *p = (pop){n, x, y, 0};
}

static void place(ball *b, int state, int32_t x, int32_t y, int32_t vx, int32_t vy)
{
    b->state = state, b->t = 0;
    b->x = b->px = x, b->y = b->py = y;
    b->vx = vx, b->vy = vy;
    b->still = b->tries = 0;
}

static void lane_ball(world *w)
{
    place(&w->b[0], B_LANE, LANE_X_Q16, LANE_Y * ONE, 0, 0);
    w->fresh = w->power = 0;
}

static void new_ball(world *w)
{
    seat *s = me(w);
    memset(w->b, 0, sizeof w->b);
    lane_ball(w);
    s->lanes = 0, s->mult = 1, s->guards = 3;
    w->end_t = w->multi_left = w->save_t = w->gold_t = 0;
    w->berry_t = 0;
    if (s->phase == Q_MULTI) s->phase = Q_POOL;
    w->heron_x = HERON_X * 256;
    w->rested[0] = w->rested[1] = w->force[0] = w->force[1] = 256;
    w->ev |= EV_BALL;
}

void world_init(world *w, int players, uint32_t seed)
{
    memset(w, 0, sizeof *w);
    w->players = players < 1 ? 1 : players > MAX_PLAYERS ? MAX_PLAYERS : players;
    w->seed = seed;
    rs_rng_seed(&w->rng, seed ^ 0x9e3779b9u);
    for (int p = 0; p < w->players; p++) w->s[p] = (seat){.round = 1, .mult = 1, .lilies = FIRST_OPEN};
    for (int i = 0; i < POPS; i++) w->p[i].t = LONG_AGO;
    for (int i = 0; i < 3; i++) w->frog_t[i] = w->lane_t[i] = w->berry_hit_t[i] = LONG_AGO;
    for (int i = 0; i < 2; i++) w->sling_t[i] = w->orbit_t[i] = LONG_AGO;
    for (int i = 0; i < LILY_COUNT; i++) w->lily_t[i] = LONG_AGO;
    w->heron_t = w->log_t = w->leaf_t = w->guard_t[0] = w->guard_t[1] = w->carp_t = w->launched = LONG_AGO;
    w->heron_dir = 1;
    new_ball(w);
    w->ev = 0;
}

/* a leaf over the carp's mouth: the next fall is not the end */
static void leaf(world *w, int x, int y)
{
    seat *s = me(w);
    if (s->leaf) return;                                        /* (one at a time) */
    s->leaf = 1;
    w->leaf_t = 0, w->leaf_x = x, w->leaf_y = y;
    w->ev |= EV_LEAF;
}

static int log_leaf(int logs) { return logs == LOGS_LEAF || (logs && logs % LOGS_MORE == 0); }

/* ---- what a ball does to the table --------------------------------------------------------------------------------- */
static void jackpot(world *w, int bit, int x, int y)
{
    seat *s = me(w);
    if (s->phase != Q_MULTI || (s->jackpots & bit)) return;
    s->jackpots |= bit;
    if (s->jackpots == 7) {
        s->jackpots = 0;
        score(w, PTS_SUPER * s->round, x, y, 1);
        w->ev |= EV_SUPER;
    } else {
        score(w, PTS_JACKPOT * s->round, x, y, 1);
        w->ev |= EV_JACKPOT;
    }
}

void on_hit(world *w, ball *b, int what, int n, int32_t hard)
{
    seat *s = me(w);
    int x = b->x / ONE, y = b->y / ONE;
    switch (what) {
    case HIT_SLING:
        w->sling_t[n] = 0;
        w->ev |= EV_SLING;
        score(w, PTS_SLING, x, y, 0);
        break;
    case HIT_FROG:
        w->frog_t[n] = 0;
        w->ev |= EV_FROG;
        score(w, w->gold_t ? PTS_GOLD : PTS_FROG, x, y - 10, w->gold_t > 0);
        if (!w->gold_t && ++s->frogs % FROGS_GOLD == 0) {
            w->gold_t = GOLD_T;
            w->ev |= EV_GOLD;
        }
        break;
    case HIT_BERRY:
        s->berries |= 1 << n;
        w->berry_hit_t[n] = 0;
        w->ev |= EV_BERRY;
        if (s->berries == 7) {
            w->berry_t = BERRY_BACK;
            score(w, PTS_BERRIES, x, y - 8, 1);
            leaf(w, x, y);
        } else {
            score(w, PTS_BERRY, x, y - 8, 1);
        }
        break;
    case HIT_HERON:
        if (w->heron_t < 12) break;             /* (one blow at a time) */
        w->heron_t = 0;
        if (s->phase == Q_LILIES) {
            w->ev |= EV_SNORE;
            score(w, PTS_SNORE, x, y, 0);
        } else if (++s->hits >= HERON_HITS(s->round)) {
            s->phase = Q_POOL;
            w->ev |= EV_AWAY;
            score(w, PTS_AWAY, w->heron_x / 256, HERON_Y0, 1);
        } else {
            w->ev |= EV_HERON;
            score(w, PTS_HERON, w->heron_x / 256, HERON_Y0, 1);
        }
        break;
    default:
        if (hard > PX(2.2)) { w->ev |= EV_KNOCK; if (!(w->ev & ~(EV_KNOCK | EV_FLIP))) w->ev_x = x; }
        break;
    }
}

static int inside(const ball *b, int32_t x, int32_t y, int r)
{
    int32_t dx = (b->x - x) / 256, dy = (b->y - y) / 256;       /* Q8 */
    if (dx > 100 * 256 || dx < -100 * 256 || dy > 100 * 256 || dy < -100 * 256) return 0;
    return dx * dx + dy * dy < r * r * 65536;
}

void on_look(world *w, ball *b)
{
    static const uint8_t LILIES[3] = LEAF_LILIES;
    seat *s = me(w);
    int32_t y0 = b->py, x = b->x;
    b->py = b->y;
    if (b->state == B_SPIT) {
        if (b->y < 372 * ONE || b->vy > 0) b->state = B_PLAY;
        return;
    }
    for (int i = 0; i < LILY_COUNT; i++) {
        if (!inside(b, LILY_AT[i][0], LILY_AT[i][1], LILY_R)) continue;
        if (s->phase == Q_LILIES && !(s->lilies >> i & 1)) {
            s->lilies |= 1 << i;
            w->lily_t[i] = 0;
            score(w, PTS_LILY, LILY_AT[i][0] / ONE, LILY_AT[i][1] / ONE - 8, 1);
            w->ev |= EV_LILY;
            if (s->round <= 3 && LILIES[s->round - 1] >> open_lilies(s) & 1) leaf(w, LILY_AT[i][0] / ONE, LILY_AT[i][1] / ONE);
            if (s->lilies == ALL_LILIES) {
                s->phase = Q_HERON, s->hits = 0;
                w->heron_t = 0;
                w->ev |= EV_WAKE;
                score(w, PTS_LILIES, HERON_X, HERON_Y0 - 14, 1);
            }
        }
    }
    for (int i = 0; i < 3; i++)                                 /* the three lanes at the top */
        if (y0 < TOPLANE_AT[i][1] && b->y >= TOPLANE_AT[i][1] && x > TOPLANE_AT[i][0] - 10 * ONE && x < TOPLANE_AT[i][0] + 10 * ONE) {
            w->lane_t[i] = 0;
            s->lanes |= 1 << i;
            score(w, PTS_LANE, TOPLANE_AT[i][0] / ONE, 40, 0);
            w->ev |= EV_LANE;
            if (s->lanes == 7) {
                s->lanes = 0;
                score(w, s->mult < MULT_MAX ? PTS_LANES : PTS_LANES * 2, TOPLANE_AT[i][0] / ONE, 34, 1);
                if (s->mult < MULT_MAX) s->mult++;
                w->ev |= EV_LANES;
            }
        }
    for (int i = 0; i < 2; i++)                                 /* up a side lane: the loop */
        if (y0 > 132 * ONE && b->y <= 132 * ONE && (i ? x > 187 * ONE && x < LANE_WALL_X * ONE : x < 29 * ONE) && w->orbit_t[i] > 40) {
            w->orbit_t[i] = 0;
            score(w, PTS_ORBIT, i ? 200 : 16, 132, s->phase != Q_MULTI || (s->jackpots >> i & 1));
            w->ev |= EV_ORBIT;
            if (!(s->guards >> i & 1)) s->guards |= 1 << i, w->guard_t[i] = 0, w->ev |= EV_GUARD;       /* its froglet is back */
            jackpot(w, 1 << i, i ? 200 : 16, 132);
        }
    if (b->y < (LOG_Y + 5) * ONE && b->y > (LOG_Y - 6) * ONE && x > (LOG_X - 13) * ONE && x < (LOG_X + 13) * ONE) {
        b->state = B_LOG, b->t = 0;
        w->log_t = 0;
        s->logs++;
        score(w, PTS_LOG, LOG_X, LOG_Y - 4, s->phase != Q_MULTI || (s->jackpots & 4));
        w->ev |= EV_LOG;
        if (log_leaf(s->logs)) leaf(w, LOG_X, LOG_Y);
        jackpot(w, 4, LOG_X, LOG_Y - 4);
        return;
    }
    if (s->phase == Q_POOL && inside(b, POOL_X * ONE, POOL_Y * ONE, 24)) {      /* the whirlpool draws it in */
        if (inside(b, POOL_X * ONE, POOL_Y * ONE, POOL_R)) {
            place(b, B_POOL, POOL_X * ONE, POOL_Y * ONE, 0, 0);
            score(w, PTS_POOL, POOL_X, POOL_Y - 10, 1);
            w->ev |= EV_POOL;
            return;
        }
        b->vx += (POOL_X * ONE - b->x) / 160, b->vy += (POOL_Y * ONE - b->y) / 160;
    }
    for (int i = 0; i < 2; i++)                                 /* down a side lane, onto its froglet */
        if (y0 < KICK_Y * ONE && b->y >= KICK_Y * ONE && (i ? x > 192 * ONE && x < LANE_WALL_X * ONE : x < 24 * ONE) && (s->guards >> i & 1)) {
            s->guards &= ~(1 << i);
            w->guard_t[i] = 0;
            w->kicks++;
            place(b, B_PLAY, (i ? 201 : 15) * ONE, KICK_Y * ONE, 0, -KICK_V);
            w->ev |= EV_KICK;
            w->ev_x = i ? 201 : 15;
            return;
        }
    int safe = (w->save_t && w->saves) || s->leaf, over = x > (TABLE_MID - LEAF_W) * ONE && x < (TABLE_MID + LEAF_W) * ONE;
    if (b->y > (safe && over ? LEAF_Y : DRAIN_Y) * ONE) {
        w->drains++;
        w->carp_t = 0;
        b->t = 0;
        if (safe) {
            b->state = B_MOUTH;
            w->saved++;
            if (w->save_t && w->saves) {
                w->saves--;
                if (s->phase != Q_MULTI && !w->multi_left) w->save_t = SAVE_SPIT;
            } else {                                            /* the leaf that was won: it sinks */
                s->leaf = 0;
                w->save_t = SAVE_SPIT, w->saves = 1;
            }
            w->carp = CARP_SPIT;
            w->ev |= EV_GULP;
        } else {
            b->state = B_GULP;
            w->carp = CARP_GULP;
            w->ev |= EV_GULP;
        }
        w->ev_x = TABLE_MID;
    }
}

/* ---- a frame ---------------------------------------------------------------------------------------------------------- */
static void spit(world *w, ball *b)
{
    int32_t vx = PX(0.9) + rs_rng_range(&w->rng, 100) * (PX(0.9) / 100);
    if (rs_rng_range(&w->rng, 2)) vx = -vx;
    place(b, B_SPIT, TABLE_MID * ONE, LEAF_Y * ONE, vx, -SPIT_V);
    w->ev |= EV_SPIT;
}

static void ball_update(world *w, ball *b)
{
    b->t++;
    switch (b->state) {
    case B_LANE: {
        int held = w->up[0] || w->up[1];
        if (!held && !w->fresh) w->fresh = 1;
        if (w->fresh && held && w->power < POWER_T) w->power++;
        if (w->fresh && !held && w->power) {
            int32_t v = LAUNCH_LO + (LAUNCH_HI - LAUNCH_LO) / POWER_T * w->power;
            place(b, B_PLAY, LANE_X_Q16, LANE_Y * ONE, 0, -v);
            w->power = w->launched = 0;
            w->save_t = SAVE_T + SAVE_GRACE, w->saves = SAVES;
            w->ev |= EV_LAUNCH;
        }
        break;
    }
    case B_LOG:
        if (b->t >= LOG_WAIT) {
            place(b, B_PLAY, EXIT_X * ONE, EXIT_Y * ONE, 0, PX(0.8));
            w->ev |= EV_OUT;
        }
        break;
    case B_POOL:
        if (b->t >= POOL_WAIT) {
            seat *s = me(w);
            s->phase = Q_MULTI, s->jackpots = 0;
            b->state = B_OFF;
            w->multi_left = MULTI_BALLS, w->multi_t = 0;
            w->multis++;
            w->save_t = SAVE_MULTI + SAVE_GRACE, w->saves = MULTI_BALLS;
            w->ev |= EV_MULTI;
        }
        break;
    case B_MOUTH:
        if (b->t >= SPIT_T) spit(w, b);
        break;
    case B_GULP:
        if (b->t >= 30) b->state = B_OFF;
        break;
    case B_PLAY: {
        if (b->x > LANE_WALL_X * ONE && b->y > (LANE_Y - 1) * ONE) {                    /* not far enough: once more */
            lane_ball(w);
            break;
        }
        if (b->x < 0 || b->x > TABLE_W * ONE || b->y < 0 || b->y > TABLE_H * ONE) {     /* (never: tests/test_rules.c) */
            w->escapes++;
            lane_ball(w);
            break;
        }
        break;
    }
    default:
        break;
    }
}

/* a ball that stays where it is, though no flipper holds it: a wave pushes it, harder each time */
static void waves(world *w)
{
    for (int i = 0; i < BALLS; i++) {
        ball *b = &w->b[i];
        int32_t v = (b->vx < 0 ? -b->vx : b->vx) + (b->vy < 0 ? -b->vy : b->vy);
        int held = b->y > 340 * ONE && w->up[b->x > TABLE_MID * ONE];
        if (b->state != B_PLAY || v > PX(0.30) || held) {
            if (b->still > 0) b->still -= b->state == B_PLAY && !held ? 2 : b->still;
            if (b->still < 0) b->still = 0;
            continue;
        }
        if (++b->still < STILL_T) continue;
        b->still = 0;
        b->tries++;
        int32_t k = PX(0.8) * (b->tries > 4 ? 4 : b->tries);
        b->vx += rs_rng_range(&w->rng, 2) ? k : -k;
        b->vy -= k;
        w->waves++;
        w->ev |= EV_WAVE;
        w->ev_x = b->x / ONE;
    }
}

static void heron_walk(world *w)
{
    seat *s = me(w);
    if (s->phase != Q_HERON) {
        w->heron_x += w->heron_x < HERON_X * 256 ? 32 : w->heron_x > HERON_X * 256 ? -32 : 0;
        return;
    }
    if (w->heron_t < 50) return;                                /* it wakes up; a blow stops it for a while */
    int v = 60 + 20 * (s->round > 4 ? 4 : s->round);            /* Q8 px a frame */
    w->heron_x += w->heron_dir * v;
    if (w->heron_x > (HERON_X + HERON_ROAM) * 256) w->heron_dir = -1;
    if (w->heron_x < (HERON_X - HERON_ROAM) * 256) w->heron_dir = 1;
}

/* the whirlpool gives the balls back, one by one */
static void multi_update(world *w)
{
    static const int32_t vx[3] = {-PX(3.0), PX(3.0), -PX(2.2)}, vy[3] = {-PX(3.6), -PX(3.6), PX(0.5)};
    if (!w->multi_left || w->multi_t++ % POOL_GAP) return;
    for (int i = 0; i < BALLS; i++)
        if (w->b[i].state == B_OFF) {
            int k = MULTI_BALLS - w->multi_left--;
            place(&w->b[i], B_PLAY, POOL_X * ONE, POOL_Y * ONE, vx[k], vy[k]);
            w->ev |= EV_SPIT;
            w->ev_x = POOL_X;
            break;
        }
}

/* a flip's strength, by how rested the flipper is: whole down to FORCE_FULL, then it drops, and from FORCE_TIRED on one sees it */
static int strength(int rested)
{
    if (rested >= FORCE_FULL) return 256;
    if (rested > FORCE_TIRED) return rested + (256 - rested) * (rested - FORCE_TIRED) / (FORCE_FULL - FORCE_TIRED);
    return rested > FORCE_LOW ? rested : FORCE_LOW;
}

static void age(int *t) { if (*t < LONG_AGO) ++*t; }

void world_step(world *w, const input *in)
{
    seat *s = me(w);
    int in_[2] = {in->l, in->r};
    w->ev = 0;
    w->t++;
    for (int i = 0; i < 3; i++) age(&w->frog_t[i]), age(&w->lane_t[i]), age(&w->berry_hit_t[i]);
    for (int i = 0; i < 2; i++) age(&w->sling_t[i]), age(&w->orbit_t[i]);
    for (int i = 0; i < LILY_COUNT; i++) age(&w->lily_t[i]);
    for (int i = 0; i < POPS; i++) age(&w->p[i].t);
    age(&w->heron_t), age(&w->log_t), age(&w->leaf_t), age(&w->guard_t[0]), age(&w->guard_t[1]), age(&w->carp_t), age(&w->launched);
    if (w->over) return;
    for (int i = 0; i < 2; i++) {
        if (in_[i] && !w->up[i]) {
            w->ev |= EV_FLIP;
            w->ev_x = i ? 154 : 62;
            /* a flip also moves the lit lanes at the top, its way */
            if (w->b[0].state != B_LANE)
                s->lanes = i ? ((s->lanes << 1) | (s->lanes >> 2)) & 7 : ((s->lanes >> 1) | (s->lanes << 2)) & 7;
        }
        if (in_[i] && !w->up[i]) {                              /* its strength for this flip (the launch costs none) */
            w->force[i] = strength(w->rested[i]);
            w->climb[i] = w->held[i] = 0;
            if (w->b[0].state != B_LANE) w->rested[i] = w->rested[i] > FORCE_FLIP ? w->rested[i] - FORCE_FLIP : 0;
        } else if ((!in_[i] || ++w->held[i] > FORCE_STILL) && w->rested[i] < 256) {
            w->rested[i] = w->rested[i] + FORCE_BACK > 256 ? 256 : w->rested[i] + FORCE_BACK;
        }
        w->up[i] = in_[i] != 0;
    }
    heron_walk(w);
    multi_update(w);
    balls_step(w);
    for (int i = 0; i < BALLS; i++)
        if (w->b[i].state != B_OFF) ball_update(w, &w->b[i]);
    waves(w);
    if (w->save_t && w->b[0].state != B_LANE) w->save_t--;
    if (w->gold_t) w->gold_t--;
    if (w->berry_t && --w->berry_t == 0) s->berries = 0;
    int out = balls_out(w);
    if (s->phase == Q_MULTI && out <= 1) {                      /* the end of a round: the next one, later in the day */
        s->phase = Q_LILIES, s->lilies = 0;
        s->round++;
        s->guards = 3;
        w->heron_t = LONG_AGO;
        w->ev |= EV_DAWN;
    }
    if (out) return;
    if (++w->end_t < END_WAIT) return;
    s->out = 1;                                                 /* one ball, one run */
    if (s->phase == Q_POOL || s->phase == Q_HERON) w->heron_t = LONG_AGO;
    int next = w->cur;
    for (int k = 0; k < w->players; k++) {
        next = (next + 1) % w->players;
        if (!w->s[next].out) break;
    }
    if (w->s[next].out) {
        w->over = 1;
        w->ev |= EV_OVER;
        return;
    }
    w->ev |= EV_TURN;
    w->cur = next;
    new_ball(w);
}
