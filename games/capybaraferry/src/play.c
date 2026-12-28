/*
 * Capybara Ferry: the rules. A raft that leans, its passengers and their habits, a river with moods, one or two
 * capybaras. No drawing, no sound.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/capybaraferry/LICENSE.
 *
 * Integers only, the world's own RNG: a run is the same everywhere (the determinism tests).
 */
#include "game.h"
#include <string.h>

const int kind_weight[K_COUNT] = {2, 2, 3, 3, 4, 7};
const int kind_fare[K_COUNT] = {1, 2, 2, 3, 3, HIPPO_FARE};
/* how well each holds on, per cent of SLIDE_TILT: the frog is wet, the goat has hooves, the sloth never lets go */
static const int kind_grip[K_COUNT] = {100, 88, 125, 96, 1000, 112};

static int iabs(int v) { return v < 0 ? -v : v; }
static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* a quarter-exact integer sine: phase 0..255 -> -256..256 */
static int isin(int ph)
{
    int a = ph & 127, s = a * (128 - a) / 16;           /* a parabola, 0..256 */
    return (ph & 128) ? -s : s;
}

int item_y(const world *w, const item *it) { return (int)(w->dist / Q8_ONE) - it->at; }
int world_capy_w(const world *w) { return w->players > 1 ? CAPY_W - 1 : CAPY_W; }

int world_slide_tilt(const world *w) { return w->mood == MOOD_RAIN ? SLIDE_TILT * RAIN_GRIP / 100 : SLIDE_TILT; }

int world_cling_t(const world *w) { return w->t < CLING_SOON * w->players ? 2 * CLING_T : CLING_T; }

static int aboard(const passenger *p) { return p->state == PS_SIT || p->state == PS_SLIDE; }

int world_aboard(const world *w)
{
    int n = 0;
    for (int i = 0; i < PASS_MAX; i++) n += w->p[i].state != PS_NONE;
    return n;
}

int world_load(const world *w)
{
    int32_t s = 0;
    for (int i = 0; i < PASS_MAX; i++)
        if (aboard(&w->p[i])) s += w->p[i].x * kind_weight[w->p[i].kind];
        else if (w->p[i].state == PS_CLING) {
            int kg = kind_weight[w->p[i].kind];
            s += w->p[i].x * (kg > CLING_W ? CLING_W : kg);
        }
    return (int)(s / Q8_ONE) + w->push;
}

static void event(world *w, int ev, int x)
{
    w->events |= ev;
    if (x) w->ev_x = x;
}

static void add_pop(world *w, int n, int x, int y)
{
    int k = 0;
    for (int i = 1; i < POPS; i++)
        if (w->pops[i].t > w->pops[k].t) k = i;
    w->pops[k] = (pop){n, x, y, 0};
}

void world_init(world *w, int players, uint32_t seed)
{
    memset(w, 0, sizeof *w);
    w->seed = seed;
    rs_rng_seed(&w->rng, seed ? seed : 1);
    w->players = players < 1 ? 1 : players > MAX_PLAYERS ? MAX_PLAYERS : players;
    w->gen_at = FIRST_PIER;
    for (int i = 0; i < POPS; i++) w->pops[i].t = 1000;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        capybara *c = &w->c[i];
        c->dir = i ? -1 : 1;
        c->x = w->players > 1 ? (i ? 14 : -14) * Q8_ONE : 0;
        c->spill_t = c->grab_t = 1000;
    }
}

/* ---- the course, laid out a leg at a time ---------------------------------------------------------------------------- */
static item *add_item(world *w, int kind, int side, int at)
{
    for (int i = 0; i < ITEMS; i++) {
        item *it = &w->it[i];
        if (it->kind) continue;
        memset(it, 0, sizeof *it);
        it->kind = kind;
        it->side = side;
        it->at = at;
        it->mood = -1;
        return it;
    }
    return NULL;
}

static int any_side(world *w) { return rs_rng_range(&w->rng, 2) ? 1 : -1; }

static int leg_mood(world *w, int leg)
{
    static const int first[7] = {MOOD_CALM, MOOD_CALM, MOOD_SWELL, MOOD_CALM, MOOD_WIND, MOOD_SWELL, MOOD_RAIN};
    int m = leg < 7 ? first[leg] : 0;
    if (leg >= 7) {
        do m = rs_rng_range(&w->rng, 10) < 1 ? MOOD_CALM : 1 + rs_rng_range(&w->rng, MOODS - 1);
        while (m == w->last_mood);
    }
    w->last_mood = m;
    return m;
}

static void add_leg(world *w)
{
    static const int8_t first[5][2] = {{K_DUCK, K_DUCK}, {K_FROG, -1}, {K_GOAT, K_DUCK}, {K_PIG, -1}, {K_SLOTH, K_FROG}};
    int leg = w->gen_leg++, at = w->gen_at, side = leg == 0 ? -1 : leg == 1 ? 1 : any_side(w);
    w->gen_at += LEG_LEN;
    item *pier = add_item(w, IT_PIER, side, at);
    if (pier) {
        pier->mood = leg_mood(w, leg);
        if (leg < 5) {                                  /* one new animal a pier, so that each habit is seen alone */
            for (int k = 0; k < 2; k++)
                if (first[leg][k] >= 0) pier->who[pier->n++] = first[leg][k];
        } else {
            pier->n = 1 + rs_rng_range(&w->rng, leg < 9 ? 2 : 3);
            for (int k = 0; k < pier->n; k++) pier->who[k] = rs_rng_range(&w->rng, K_HIPPO);
        }
        if (w->players > 1 && leg >= DUO_LEG && pier->n < 3) pier->who[pier->n++] = rs_rng_range(&w->rng, K_HIPPO);
    }
    if (leg >= 6 && rs_rng_range(&w->rng, 100) < 45) {  /* a pier on the other bank too */
        item *q = add_item(w, IT_PIER, -side, at);
        if (q) {
            q->n = 1 + rs_rng_range(&w->rng, 2);
            for (int k = 0; k < q->n; k++) q->who[k] = rs_rng_range(&w->rng, K_HIPPO);
        }
    }
    /* four places between two piers: the hippo and the lifebuoy take one each, the fruit the others */
    int slot[4] = {130, 252, 374, 496}, kind[4] = {IT_YUZU, IT_YUZU, IT_YUZU, IT_YUZU};
    if (leg < 2) kind[3] = IT_NONE;
    if (leg >= HIPPO_LEG && (leg == HIPPO_LEG || rs_rng_range(&w->rng, 100) < 60)) kind[1 + rs_rng_range(&w->rng, 2)] = IT_HIPPO;
    int worn = 0;
    for (int k = 0; k < w->players; k++) worn |= w->c[k].buoy;
    if (leg >= BUOY_LEG && !worn && (leg == BUOY_LEG || rs_rng_range(&w->rng, 100) < BUOY_ODDS)) kind[3] = IT_BUOY;
    for (int k = 0; k < 4; k++) {
        int s = leg == 0 ? (k == 1 ? -1 : 1) : any_side(w), j = kind[k] == IT_HIPPO ? 0 : rs_rng_range(&w->rng, 40) - 20;
        if (!kind[k]) continue;
        add_item(w, kind[k], s, at + slot[k] + j);
        if (kind[k] == IT_YUZU && leg >= 3 && rs_rng_range(&w->rng, 100) < 30) add_item(w, IT_YUZU, s, at + slot[k] + j + 26);
    }
    if (leg >= SIGHT_LEG && w->sight_at == 0 && (leg == SIGHT_LEG || rs_rng_range(&w->rng, 100) < 55)) {
        w->sight_at = at + 170 + rs_rng_range(&w->rng, 150);
        w->sight_side = any_side(w);
    }
}

/* ---- the passengers ---------------------------------------------------------------------------------------------------- */
static void pass_go(passenger *p, int state) { p->state = state; p->t = 0; }

static passenger *new_pass(world *w, int kind)
{
    for (int i = 0; i < PASS_MAX; i++) {
        passenger *p = &w->p[i];
        if (p->state) continue;
        memset(p, 0, sizeof *p);
        p->kind = kind;
        return p;
    }
    return NULL;
}

/* the torque of the raft when everybody has sat down */
static int seats(const world *w)
{
    int32_t s = 0;
    for (int i = 0; i < PASS_MAX; i++) {
        const passenger *p = &w->p[i];
        if (p->state && p->state != PS_LEAVE && p->state != PS_SWIM) s += p->home / Q8_ONE * kind_weight[p->kind];
    }
    return (int)s;
}

/* from the shore or the water to a seat on that side, after a wait; nearer the middle, or past it, when the raft would
 * be too heavy there (SEATS_MAX) */
static int board(world *w, int kind, int side, int from, int fy, int wait, int stay)
{
    passenger *p = new_pass(w, kind);
    if (!p) return 0;
    pass_go(p, PS_BOARD);
    p->t = -wait;
    p->side = side;
    p->fy = fy;
    p->from = side * from * Q8_ONE;
    int x = kind == K_HIPPO ? 32 : 16 + rs_rng_range(&w->rng, 32), load = seats(w) * side;
    while (x > -40 && load + x * kind_weight[kind] > SEATS_MAX) x -= 2;
    p->home = p->x = side * x * Q8_ONE;
    p->stay = stay;
    p->clock = FROG_EVERY / 2 + rs_rng_range(&w->rng, FROG_EVERY / 2);
    return 1;
}

static void pay(world *w, int k, int n, int x, int y)
{
    w->c[k].score += n;
    w->ev_n = n;
    add_pop(w, n, x, y);
}

/* beside a pier: those who are home get off and pay, the fruit are sold, the new ones jump aboard */
static void dock(world *w, item *pier)
{
    int gap = 0, y = item_y(w, pier);
    pier->done = 1;
    if (pier->mood >= 0) {                              /* (the second pier of a pair only brings passengers) */
        w->piers++;
        w->mood_leg = w->piers - 1;
        if (pier->mood != w->mood) event(w, EV_MOOD, 0);
        w->mood = pier->mood;
        w->mood_t = 0;
        for (int i = 0; i < PASS_MAX; i++) {
            passenger *p = &w->p[i];
            if ((!aboard(p) && p->state != PS_CLING) || --p->stay > 0) continue;
            pass_go(p, PS_LEAVE);
            p->t = -gap;
            gap += JUMP_GAP;
            p->side = pier->side;
            p->from = p->x;
            p->fy = y;
            p->pier = (int)(pier - w->it);
        }
        for (int k = 0; k < w->players; k++) {
            capybara *c = &w->c[k];
            if (!c->stack) continue;
            pay(w, k, c->stack * (c->stack + 1) / 2, RAFT_X + (int)(c->x / Q8_ONE), RAFT_Y - 44 - c->stack * 7);
            c->stack = 0;
            event(w, EV_CASH, RAFT_X + (int)(c->x / Q8_ONE));
        }
    }
    int room = ABOARD_MAX + w->players - 1, left = 0;
    for (int k = 0; k < pier->n; k++) {
        int in = 0;
        for (int i = 0; i < PASS_MAX; i++) in += w->p[i].state && w->p[i].state != PS_LEAVE;
        int stay = w->piers <= 5 ? 2 : 2 + rs_rng_range(&w->rng, 2);
        if (in < room && board(w, pier->who[k], pier->side, PIER_X + k * PIER_DX, y, gap + 8, stay)) gap += JUMP_GAP;
        else pier->who[left++] = pier->who[k];          /* full: it waits for the next raft */
    }
    pier->n = left;
}

/* a jump lands: the weight arrives with a bump */
static void bump(world *w, const passenger *p) { w->tilt_v += p->x * kind_weight[p->kind] / 40; }

static void walk(passenger *p, int dir, int v, int lim)
{
    p->x += dir * v;
    p->x = clamp((int)p->x, -lim * Q8_ONE, lim * Q8_ONE);
    p->walk = dir;
}

static void sit_step(world *w, passenger *p, int tilt)
{
    int slide = world_slide_tilt(w) * kind_grip[p->kind] / 100;
    if (iabs(tilt) > slide) {
        pass_go(p, PS_SLIDE);
        p->v = 0;
        event(w, EV_SLIDE, RAFT_X + (int)(p->x / Q8_ONE));
        return;
    }
    int looking = w->sight_t > SIGHT_WARN && w->sight_t < SIGHT_T && p->kind != K_SLOTH;
    if (looking) {                                      /* a dolphin! */
        int32_t to = w->sight_side * (DECK_R - 4 - p->kind * 3) * Q8_ONE;
        if (iabs((int)(to - p->x)) > SIGHT_V && world_load(w) * w->sight_side * TILT_K / 10 < SIGHT_LEAN) walk(p, to > p->x ? 1 : -1, SIGHT_V, DECK_R);
        return;
    }
    switch (p->kind) {
    case K_FROG:
        if (++p->clock < FROG_EVERY) break;
        p->clock = 0;
        p->from = p->x;
        p->home = -p->x;
        pass_go(p, PS_HOP);
        event(w, EV_HOP, RAFT_X + (int)(p->x / Q8_ONE));
        return;
    case K_GOAT:
        if (iabs(tilt) > GOAT_TILT) walk(p, tilt > 0 ? -1 : 1, GOAT_V, DECK_R - 6);
        p->home = p->x;
        return;
    case K_PIG: {
        int best = 1 << 20, d;
        for (int k = 0; k < w->players; k++) {
            d = (int)(w->c[k].x - p->x);
            if (iabs(d) < iabs(best)) best = d;
        }
        if (iabs(best) > PIG_NEAR * Q8_ONE) walk(p, best > 0 ? 1 : -1, PIG_V, DECK_R);
        p->home = p->x;
        return;
    }
    default:
        break;
    }
    if (iabs((int)(p->home - p->x)) > HOME_V) walk(p, p->home > p->x ? 1 : -1, HOME_V, DECK_R);
}

/* aboard, two that sit on the same spot make room for each other */
static void elbow(world *w)
{
    for (int i = 0; i < PASS_MAX; i++)
        for (int j = i + 1; j < PASS_MAX; j++) {
            passenger *a = &w->p[i], *b = &w->p[j];
            if (a->state != PS_SIT || b->state != PS_SIT) continue;
            int d = (int)(b->x - a->x), near = 12 * Q8_ONE, s = d >= 0 ? 1 : -1;
            if (iabs(d) >= near) continue;
            int32_t lim = DECK_R * Q8_ONE;
            a->x = clamp((int)a->x - s * 40, -lim, lim);
            b->x = clamp((int)b->x + s * 40, -lim, lim);
            if (a->kind == K_DUCK || a->kind == K_SLOTH || a->kind == K_HIPPO) a->home = a->x;
            if (b->kind == K_DUCK || b->kind == K_SLOTH || b->kind == K_HIPPO) b->home = b->x;
        }
}

/* one is in the water: a lifebuoy worn by a capybara brings it back, once; without it the trip is over */
static void fall(world *w, passenger *p)
{
    pass_go(p, PS_SWIM);
    event(w, EV_FALL, RAFT_X + p->side * LANE_X);
    for (int k = 0; k < w->players; k++) {
        if (!w->c[k].buoy) continue;
        w->c[k].buoy = 0;
        w->c[k].rescues++;
        p->owner = k;
        for (int i = 0; i < PASS_MAX; i++)              /* (it takes one fall: the others get their time again) */
            if (w->p[i].state == PS_CLING) w->p[i].t = 0;
        return;
    }
    w->over_t = 1;
    event(w, EV_OVER, 0);
}

static void pass_step(world *w, passenger *p)
{
    int tilt = (int)(w->tilt / Q8_ONE), sx;
    if (!p->state) return;
    p->t++;
    p->walk = 0;
    sx = RAFT_X + (int)(p->x / Q8_ONE);
    switch (p->state) {
    case PS_BOARD:
        if (p->t <= 0) p->fy += w->moved;               /* still on its pier */
        if (p->t < JUMP_T) break;
        bump(w, p);
        pass_go(p, PS_SIT);
        event(w, p->kind == K_HIPPO ? EV_BUMP : EV_LAND, sx);
        break;
    case PS_SIT:
        sit_step(w, p, tilt);
        break;
    case PS_HOP: {
        int k = p->t > FROG_HOP ? FROG_HOP : p->t;
        p->x = p->from + (p->home - p->from) * k / FROG_HOP;
        if (p->t >= FROG_HOP) { bump(w, p); pass_go(p, PS_SIT); event(w, EV_LAND, sx); }
        break;
    }
    case PS_SLIDE: {
        int hold = HOLD_TILT * (w->mood == MOOD_RAIN ? RAIN_GRIP : 100) / 100 * kind_grip[p->kind] / 100;
        int dir = tilt > 0 ? 1 : -1;
        if (iabs(tilt) > hold) p->v += dir * (iabs(tilt) - hold) / 60;
        else p->v -= p->v / 6 + (p->v > 0) - (p->v < 0);
        p->x += p->v;
        if (iabs((int)p->x) > FALL_R * Q8_ONE) {
            p->side = p->x > 0 ? 1 : -1;
            pass_go(p, PS_CLING);
            p->x = p->side * CLING_X * Q8_ONE;
            p->climb = 0;
            event(w, EV_CLING, sx);
        } else if (iabs(tilt) <= hold && iabs((int)p->v) < 20) {
            p->x = clamp((int)p->x, -DECK_R * Q8_ONE, DECK_R * Q8_ONE);
            p->home = p->x;
            pass_go(p, PS_SIT);
        }
        break;
    }
    case PS_LEAVE:
        p->fy += w->moved;
        if (p->t < JUMP_T) break;
        if (w->it[p->pier].nout < 4) w->it[p->pier].out[w->it[p->pier].nout++] = p->kind;
        event(w, EV_FARE, RAFT_X + p->side * 100);
        w->fares++;
        for (int k = 0; k < w->players; k++)            /* the crew's fares; a hippo's is its host's */
            if (p->kind != K_HIPPO || p->owner == k) {
                w->c[k].score += kind_fare[p->kind];
                w->ev_n = kind_fare[p->kind];
            }
        add_pop(w, kind_fare[p->kind], RAFT_X + p->side * 98, RAFT_Y + p->fy - 26);
        p->state = PS_NONE;
        break;
    case PS_CLING:                                      /* at the very end of the deck: up again, or into the water */
        p->climb = tilt * p->side < world_slide_tilt(w) * CLIMB_LEAN / 100 ? p->climb + 1 : 0;
        if (p->climb >= CLIMB_T) {
            p->x = p->side * (DECK_R - 6) * Q8_ONE;
            p->home = p->side * 24 * Q8_ONE;
            pass_go(p, PS_SIT);
            w->climbs++;
            event(w, EV_CLIMB, sx);
        } else if (p->t >= world_cling_t(w) && !p->climb) fall(w, p);
        break;
    case PS_SWIM:
        if (p->t < BUOY_WAIT) break;
        pass_go(p, PS_BOARD);
        p->from = p->side * LANE_X * Q8_ONE;
        p->fy = 14;
        p->x = p->home = p->side * 10 * Q8_ONE;
        event(w, EV_RESCUE, RAFT_X + p->side * LANE_X);
        break;
    default:
        break;
    }
}

/* ---- the capybaras ------------------------------------------------------------------------------------------------------ */
static void capy_step(world *w, capybara *c, const input *in)
{
    int tilt = (int)(w->tilt / Q8_ONE), want = in->dx * CAPY_V;
    if (in->dx * tilt < 0) want -= want * iabs(tilt) / 3600;    /* uphill */
    c->v += (want - c->v) / 4;
    if (!in->dx && iabs((int)c->v) < 24) c->v = 0;
    int32_t x0 = c->x, lim = DECK_R * Q8_ONE;
    c->x = clamp((int)(c->x + c->v), -lim, lim);
    if (c->x == x0) c->v = 0;
    if (in->dx) c->dir = in->dx;
    c->walk = in->dx && c->x != x0 ? c->walk + 1 : 0;
    if (c->reach > 0) c->reach--;
    if (c->spill_t < 1000) c->spill_t++;
    if (c->grab_t < 1000) c->grab_t++;
    if (c->stack && w->steep >= SPILL_T) {              /* too steep: the fruit roll away */
        c->spilled = c->stack;
        c->spill_t = 0;
        c->stack = 0;
        event(w, EV_SPILL, RAFT_X + (int)(c->x / Q8_ONE));
    }
}

/* what floats by, and the capybaras at the edges */
static void items_step(world *w)
{
    for (int i = 0; i < ITEMS; i++) {
        item *it = &w->it[i];
        if (!it->kind) continue;
        int y = item_y(w, it);
        if (it->done) it->done++;
        if (y > LEAD) { it->kind = IT_NONE; continue; }
        if (it->kind == IT_PIER) {
            if (!it->done && y >= -8) dock(w, it);
            continue;
        }
        if (it->done || iabs(y) > (it->kind == IT_HIPPO ? HIPPO_REACH : YUZU_REACH)) continue;
        for (int k = 0; k < w->players && !it->done; k++) {
            capybara *c = &w->c[k];
            if (c->x * it->side < EDGE_R * Q8_ONE) continue;
            int x = RAFT_X + it->side * LANE_X;
            if (it->kind == IT_YUZU) {
                c->fruit++;
                c->grab_t = 0;
                if (c->stack < STACK_MAX) c->stack++;
                else pay(w, k, 2, x, RAFT_Y - 40);
                event(w, EV_YUZU, x);
            } else if (it->kind == IT_BUOY) {
                if (!c->buoy) c->buoy = 1;              /* it wears it */
                else pay(w, k, 2, x, RAFT_Y - 40);
                event(w, EV_BUOY, x);
            } else {
                int was = world_aboard(w);
                if (was >= PASS_MAX || !board(w, K_HIPPO, it->side, LANE_X, y, 0, 1)) continue;
                for (int j = 0; j < PASS_MAX; j++)
                    if (w->p[j].kind == K_HIPPO && w->p[j].state == PS_BOARD) w->p[j].owner = k;
                event(w, EV_HIPPO, x);
            }
            c->reach = 16;
            it->done = 1;
        }
    }
}

/* the river's push (a torque) in this mood, eased in after a pier */
static void river(world *w)
{
    int k = w->mood_t < 120 ? w->mood_t : 120, a = 0, t = w->mood_t++;
    w->gust = 0;
    if (w->mood == MOOD_SWELL) a = SWELL_A(w->mood_leg) * isin(t * 256 / SWELL_PERIOD) / 256;
    if (w->mood == MOOD_WIND) {                         /* a gust, a lull, a gust the other way */
        int ph = t % WIND_PERIOD, half = WIND_PERIOD / 2, q = ph % half, up = q < 25 ? q : q > half - 45 ? half - 20 - q : 25;
        if (up < 0) up = 0;
        w->gust = ((ph < half) == (w->mood_leg % 2 == 0) ? 1 : -1) * up * 256 / 25 * k / 120;
        a = WIND_A(w->mood_leg) * w->gust / 256;
        k = 120;
    }
    if (w->mood == MOOD_RAIN) a = SWELL_A(w->mood_leg) * isin(t * 256 / (SWELL_PERIOD + 60)) / 512;
    w->push = a * k / 120;
}

static void raft_step(world *w)
{
    int torque = world_load(w), cw = world_capy_w(w), tilt = (int)(w->tilt / Q8_ONE);
    for (int k = 0; k < w->players; k++) torque += (int)(w->c[k].x / Q8_ONE) * cw;
    int to = clamp(torque * TILT_K / 10, -TILT_MAX, TILT_MAX);
    w->tilt_v += (to - tilt) * Q8_ONE / TILT_LAG;
    w->tilt_v -= w->tilt_v / TILT_DAMP;
    w->tilt = clamp((int)(w->tilt + w->tilt_v), -TILT_MAX * Q8_ONE, TILT_MAX * Q8_ONE);
    if (iabs((int)w->tilt) == TILT_MAX * Q8_ONE) w->tilt_v = 0;
    w->steep = iabs((int)(w->tilt / Q8_ONE)) > world_slide_tilt(w) ? w->steep + 1 : 0;
}

static int river_speed(const world *w)
{
    static const int tab[][2] = SPEED_TABLE;
    int n = (int)(sizeof tab / sizeof tab[0]), v = tab[n - 1][1];
    for (int i = 0; i + 1 < n; i++) {
        int a = tab[i][0] * SEC, b = tab[i + 1][0] * SEC;
        if (w->t < b) { v = tab[i][1] + (tab[i + 1][1] - tab[i][1]) * (w->t - a) / (b - a); break; }
    }
    for (int i = 0; i < ITEMS; i++) {
        int y = item_y(w, &w->it[i]);
        if (w->it[i].kind == IT_PIER && y > -DOCK_BEFORE && y < DOCK_AFTER) return v * DOCK_V / 100;
    }
    return v;
}

void world_step(world *w, const input in[MAX_PLAYERS])
{
    w->events = 0;
    for (int i = 0; i < POPS; i++)
        if (w->pops[i].t < 1000) w->pops[i].t++;
    if (w->over_t) {                                    /* the trip is over: the raft levels out and drifts to a stop */
        w->over_t++;
        w->push = 0;
        w->speed -= w->speed / 40;
        w->dist += w->speed;
        w->tilt -= w->tilt / 30;
        for (int i = 0; i < PASS_MAX; i++) w->p[i].t++;
        for (int k = 0; k < w->players; k++) { w->c[k].walk = 0; w->c[k].spill_t++; }
        return;
    }
    w->t++;
    if (w->t == 1) w->speed = river_speed(w);
    w->speed += (river_speed(w) - w->speed) / 14;
    w->moved = (int)((w->dist + w->speed) / Q8_ONE - w->dist / Q8_ONE);
    w->dist += w->speed;
    while (w->gen_at < w->dist / Q8_ONE + LEAD) add_leg(w);
    if (w->sight_t) {
        if (++w->sight_t > SIGHT_T + 60) w->sight_t = 0;
    } else if (w->sight_at && w->dist / Q8_ONE >= w->sight_at) {
        w->sight_t = 1;
        w->sight_at = 0;
        event(w, EV_SIGHT, RAFT_X + w->sight_side * LANE_X);
    }
    river(w);
    items_step(w);
    raft_step(w);
    for (int i = 0; i < PASS_MAX && !w->over_t; i++) pass_step(w, &w->p[i]);
    elbow(w);
    if (w->over_t) return;
    for (int k = 0; k < w->players; k++) capy_step(w, &w->c[k], &in[k]);
}
