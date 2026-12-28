/*
 * Moose Curling: the rules. An end: the sides throw their stones in turn; then the side with the nearest one to the middle
 * counts it, and each more of its stones nearer than the others' best. Alone: a ladder of rivals, each on its own lake;
 * the first end lost ends the run. Two to four friends: everyone for himself, a few ends.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moosecurling/LICENSE.
 */
#include "game.h"
#include <string.h>

/* what each lake does, per cent of the plain ice; the draw's light: 0 morning, 1 noon, 2 evening, 3 night */
static const lake lakes[RIVALS] = {
    {"HOME POND", 100, 100, 0, 0, 0, 0},
    {"SNOWY LAKE", 100, 100, 5, 0, 0, 1},
    {"FISHER LAKE", 100, 120, 0, 0, 1, 1},
    {"WINDY LAKE", 100, 90, 0, 60, 0, 2},
    {"GLASS LAKE", 66, 66, 0, 0, 0, 3},
    {"CROOKED LAKE", 100, 190, 3, 0, 0, 0},
    {"BLIZZARD LAKE", 100, 100, 6, 70, 0, 2},
    {"ANTLER LAKE", 85, 130, 0, 60, 1, 3},
};

const lake *world_lake(int rung) { return &lakes[rung < RIVALS ? rung : (rung * 5 + 3) % RIVALS]; }

int charge_dist(int t)
{
    int up = CHARGE_T1 + CHARGE_T2;
    t %= 2 * up;
    if (t > up) t = 2 * up - t;
    if (t <= CHARGE_T1) return CHARGE_D0 + (CHARGE_D1 - CHARGE_D0) * t / CHARGE_T1;
    return CHARGE_D1 + (CHARGE_D2 - CHARGE_D1) * (t - CHARGE_T1) / CHARGE_T2;
}

int world_side(const world *w) { return w->turn < w->turns ? w->order[w->turn] : w->order[w->turns - 1]; }
int world_human(const world *w) { return world_side(w) < w->players; }
int world_beaten(const world *w) { return w->rung - w->from; }

int world_left(const world *w, int side)
{
    int n = 0;
    for (int i = w->turn; i < w->turns; i++) n += w->order[i] == side;
    return n - (w->phase == PH_SLIDE || w->phase == PH_SETTLE ? world_side(w) == side && w->turn < w->turns : 0);
}

static void go(world *w, int phase) { w->phase = phase; w->pt = 0; }

static void new_wind(world *w)
{
    int f = world_lake(w->rung)->wind;
    if (!w->ladder || !f) return;
    int s = 30 + rs_rng_range(&w->rng, 71);     /* 30..100 per cent of it, either way */
    w->k.wind = CURL / 100 * f / 100 * s * (rs_rng_range(&w->rng, 2) ? 1 : -1);
}

static void new_turn(world *w)
{
    int s = world_side(w);
    w->tx = TEE_X, w->ty = TEE_Y;
    w->spin = w->spins[s];
    w->charge = w->dist = w->sweep = w->strokes = w->aim_t = 0;
    memset(&w->ai, 0, sizeof w->ai);
    w->ai.val = -(1 << 30);
    new_wind(w);
    w->ev |= EV_TURN;
    go(w, PH_AIM);
}

/* fresh ice, the stones in their order: the last stone is an advantage. The player always has
 * it; against the first rival the first one too; the last rivals have a stone more */
static void new_end(world *w)
{
    ice *k = &w->k;
    const lake *l = world_lake(w->ladder ? w->rung : 0);
    memset(k, 0, sizeof *k);
    k->friction = FRICTION * l->friction / 100;
    k->curl = CURL * l->curl / 100;
    if (w->ladder) {
        const skill *r = &rivals[w->rung < RIVALS ? w->rung : RIVALS - 1];
        int left[2] = {r->you, r->them}, s = left[0] > left[1] ? 0 : 1;
        if (w->rung >= RIVALS - 1) s = 0;               /* the King, and he alone, has the last stone */
        w->turns = 0;
        while (left[1] > left[0]) w->order[w->turns++] = 1, left[1]--;      /* a stone more: he opens with two */
        while (left[0] + left[1] > 0) w->order[w->turns++] = s, left[s]--, s ^= 1;
    } else {
        static const int each[MAX_PLAYERS + 1] = {0, 0, 4, 2, 2};
        w->turns = each[w->sides] * w->sides;
        for (int i = 0; i < w->turns; i++) {    /* the first one throws last in the next end; three: they turn round */
            int p = i % w->sides;
            w->order[i] = w->sides == 3 ? (p + w->end) % 3 : w->end & 1 ? w->sides - 1 - p : p;
        }
    }
    k->n = w->turns;
    w->turn = 0;
    if (l->snow) {
        k->has_snow = 1;
        for (int d = 0; d < l->snow; d++) {
            int cx = LANE_L + 34 + rs_rng_range(&w->rng, LANE_R - LANE_L - 68), r = 13 + rs_rng_range(&w->rng, 9);
            int cy = SNOW_Y0 + 24 + (SNOW_H * 8 - 60) * d / l->snow + rs_rng_range(&w->rng, 20);
            for (int y = 0; y < SNOW_H; y++)
                for (int x = 0; x < SNOW_W; x++) {
                    int dx = SNOW_X0 + x * 8 - cx, dy = SNOW_Y0 + y * 8 - cy;
                    if (dx * dx * 2 / 3 + dy * dy <= r * r) k->snow[y][x] = 1;
                }
        }
        for (int y = 0; y < SNOW_H; y++)        /* never on the sheet's edges */
            k->snow[y][0] = k->snow[y][SNOW_W - 1] = k->snow[y][SNOW_W - 2] = 0;
    }
    for (int p = 0; p < l->posts; p++) {
        k->posts = p + 1;
        k->post_x[p] = TEE_X - 22 + rs_rng_range(&w->rng, 45);
        k->post_y[p] = 206 + rs_rng_range(&w->rng, 24);
    }
    w->count_n = w->count_i = 0;
    w->cur = -1;
    w->won = -1;
    go(w, PH_ENTER);
}

void world_init(world *w, int players, int rung, uint32_t seed)
{
    memset(w, 0, sizeof *w);
    rs_rng_seed(&w->rng, seed);
    w->players = players;
    w->ladder = players == 1;
    w->sides = players == 1 ? 2 : players;
    w->rung = w->from = w->ladder ? rung : 0;
    w->total = w->rung * WIN_PTS;               /* a ladder joined higher up: the least the rivals below are worth */
    w->ends = players == 3 ? 3 : 2;
    for (int p = 0; p < MAX_PLAYERS; p++) w->spins[p] = 1;
    new_end(w);
}

static void aim(world *w, const input *in)
{
    int s = world_side(w), idle = !in->dx && !in->dy, step = w->aim_t > 40 ? 2 : w->aim_t > 8 || (w->aim_t & 3) == 0;
    w->aim_t = idle ? 0 : w->aim_t + 1;
    if (!idle) w->tx += in->dx * step, w->ty += in->dy * step;
    if (in->set) w->tx = in->tx, w->ty = in->ty;
    w->tx = w->tx < TX_MIN ? TX_MIN : w->tx > TX_MAX ? TX_MAX : w->tx;
    w->ty = w->ty < TY_MIN ? TY_MIN : w->ty > TY_MAX ? TY_MAX : w->ty;
    if (in->flip) {
        w->spins[s] = w->spin = -w->spin;
        w->ev |= EV_FLIP;
    }
    if (!in->a) w->skip = 0;
    if (in->a && !w->skip) {
        w->charge++;
        w->ev |= EV_CHARGE;
    } else if (w->charge < CHARGE_MIN) {        /* a tap: too short to reach the line, nothing happened */
        w->charge = 0;
    } else {                                    /* let go */
        w->dist = charge_dist(w->charge);
        w->charge = 0;
        go(w, PH_WINDUP);
    }
}

static void throw_stone(world *w)
{
    stone *s = &w->k.s[w->turn];
    w->cur = w->turn;
    s->state = SS_MOVE;
    s->side = (int16_t)world_side(w);
    s->spin = (int16_t)w->spin;
    s->x = TEE_X * Q20, s->y = START_Y * Q20;
    s->t = 1000;
    ice_throw(&w->k, w->tx, w->ty, w->spin, w->dist, 0, &s->vx, &s->vy);
    w->ev |= EV_THROW;
    go(w, PH_SLIDE);
}

/* the end is over: whose stones count, what they are worth */
static void count(world *w)
{
    w->count_n = ice_lying(&w->k, &w->count_side, w->count_idx);
    w->won = w->count_n ? w->count_side : w->ladder ? 1 : -1;
    for (int i = 0; i < w->count_n; i++) {
        int bull = ice_dist(&w->k.s[w->count_idx[i]]) <= BULL_R * 16;
        if (w->ladder) w->gain[i] = (i ? EXTRA_PTS : WIN_PTS) + bull * BULL_PTS;
        else w->gain[i] = 1 + bull;
    }
    w->count_i = 0;
    go(w, PH_COUNT);
}

static void count_step(world *w)
{
    if (w->count_i < w->count_n && w->pt >= (w->count_i + 1) * COUNT_T) {
        int i = w->count_i++;
        if (!w->ladder) w->pts[w->count_side] += w->gain[i];
        else if (!w->count_side) w->total += w->gain[i];
        w->ev |= EV_COUNT;
        if (w->gain[i] == (w->ladder ? (i ? EXTRA_PTS : WIN_PTS) + BULL_PTS : 2)) w->ev |= EV_BULL;
    }
    if (w->pt == w->count_n * COUNT_T + 14) w->ev |= EV_END | (w->ladder && w->won ? EV_LOSE : EV_WIN);
    if (w->pt < w->count_n * COUNT_T + COUNT_END) return;
    if (w->ladder) {
        if (w->won) { go(w, PH_OVER); return; }
        w->rung++;
    } else if (++w->end >= w->ends) {
        go(w, PH_OVER);
        return;
    }
    new_end(w);
}

void world_step(world *w, const input *in)
{
    w->t++;
    w->pt++;
    w->ev = 0;
    if (w->sweep) w->sweep--;
    switch (w->phase) {
    case PH_ENTER:
        if (w->pt >= ENTER_T || (w->pt > 16 && (in->a || in->set))) {
            w->skip = in->a;
            new_turn(w);
        }
        break;
    case PH_AIM:
        aim(w, in);
        break;
    case PH_WINDUP:
        if (w->pt >= WINDUP_T) throw_stone(w);
        break;
    case PH_SLIDE: {
        stone *s = &w->k.s[w->cur];
        if (in->stroke && s->state == SS_MOVE && s->spin && w->sweep < SWEEP_T - 6) {   /* a broom needs its time */
            w->sweep = SWEEP_T;
            w->strokes++;
            w->ev |= EV_STROKE;
        }
        int moving = ice_step(&w->k, w->sweep && s->state == SS_MOVE ? w->cur : -1);
        w->ev |= w->k.ev;
        if (moving) break;
        for (int i = 0; i < w->k.n; i++) {      /* it never came past the line: taken away */
            stone *q = &w->k.s[i];
            if (q->state == SS_REST && q->y > HOG_Y * Q20) q->state = SS_OUT, q->t = 0, w->ev |= EV_BANK;
        }
        go(w, PH_SETTLE);
        break;
    }
    case PH_SETTLE:
        for (int i = 0; i < w->k.n; i++)
            if (w->k.s[i].t < 1000) w->k.s[i].t++;
        if (w->pt < SETTLE_T) break;
        w->turn++;
        w->cur = -1;
        if (w->turn < w->turns) new_turn(w);
        else count(w);
        break;
    case PH_COUNT:
        count_step(w);
        break;
    default:
        break;
    }
}
