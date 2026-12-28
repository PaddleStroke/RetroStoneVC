/*
 * Hippo Hose: the rules. A house on fire, one to four hippos with a belly full of water. No drawing, no sound.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hippohose/LICENSE.
 *
 * The fire is fair: only a big fire spreads, only to a window beside it, and that window smokes for SMOKE_T first (one
 * splash there, or the big fire put out, and nothing happens). Only a big fire makes somebody jump, after a wave of
 * WAVE_T, and two people never land so close in time that one hippo could not be under both (jump_ok).
 * Integers only, the world's own RNG: a run is the same everywhere (the determinism tests).
 */
#include "game.h"
#include <string.h>

static int iabs(int v) { return v < 0 ? -v : v; }

/* ---- the house ---------------------------------------------------------------------------------------------------- */
int cell_x(const world *w, int c) { return RS_SCREEN_W / 2 + (2 * (c % COLS_MAX) - (w->cols - 1)) * CELL_W / 2; }
int cell_y(int c) { return FACADE_Y - CELL_H / 2 - c / COLS_MAX * CELL_H; }
int cell_used(const world *w, int c) { return c >= 0 && c % COLS_MAX < w->cols && c / COLS_MAX < w->rows; }

int cell_at(const world *w, int x, int y)
{
    int left = RS_SCREEN_W / 2 - w->cols * CELL_W / 2;
    if (x < left || x >= left + w->cols * CELL_W || y >= FACADE_Y || y < FACADE_Y - w->rows * CELL_H) return -1;
    return (FACADE_Y - 1 - y) / CELL_H * COLS_MAX + (x - left) / CELL_W;
}

int fire_level(const cell *c) { return c->heat <= 0 ? 0 : c->heat < HEAT_2 ? 1 : c->heat < HEAT_3 ? 2 : 3; }
int belly_size(const hippo *h) { return h->water > TANK * 2 / 3 ? 2 : h->water > TANK / 4 ? 1 : 0; }

int world_fires(const world *w)
{
    int n = 0;
    for (int i = 0; i < CELLS; i++) n += w->c[i].heat > 0;
    return n;
}

int hippo_wastes(const world *w, const hippo *h)
{
    const drop *d = &h->drops[(w->t + 1) % FLY_T];              /* (the one that lands next) */
    int i = d->on ? cell_at(w, d->x, d->y) : -1;
    return i >= 0 && !w->c[i].heat && !w->c[i].smoke ? i : -1;
}

int world_trembles(const world *w) { return world_fires(w) >= FALL_FIRES(w->cols * w->rows); }

int hydrant_near(const world *w, int x)
{
    int a = w->hydrant[0], b = w->hydrant[1];
    return !b || (a && iabs(a - x) <= iabs(b - x)) ? a : b;
}

void house_size(int house, int *cols, int *rows)
{
    static const uint8_t size[][2] = {{3, 2}, {3, 3}, {4, 3}, {5, 3}, {4, 4}, {5, 4}};
    int k = house < 6 ? house : 3 + house % 3;
    *cols = size[k][0];
    *rows = size[k][1];
}

/* the hydrants' x (one, now here, now there; two for a crew) */
void house_hydrants(int house, int players, int x[2])
{
    x[0] = players > 1 || (house & 1) ? WALK_X0 : 0;
    x[1] = players > 1 || !(house & 1) ? WALK_X1 : 0;
}

/* the washing lines: each hangs between the windows of cell at[k] and the next column's; returns how many */
int house_wash(uint32_t seed, int house, int at[WASH_MAX])
{
    int cols, rows, n = 0, want = house < 1 ? 1 : house < 4 ? 2 : WASH_MAX;
    rs_rng r;
    house_size(house, &cols, &rows);
    rs_rng_seed(&r, (seed ^ 0x77a5u) + (uint32_t)(house + 1) * 2654435761u);
    for (int k = 0; k < 40 && n < want; k++) {
        int row = rs_rng_range(&r, rows), i = row * COLS_MAX + rs_rng_range(&r, cols - 1), used = 0;
        for (int m = 0; m < n; m++) used |= at[m] == i || at[m] == i + 1 || at[m] == i - 1;
        if (!used) at[n++] = i;
    }
    return n;
}

/* a number that goes from a (the first house) to b, closer by 1/n of the way left with each house */
static int harder(int house, int a, int b, int n)
{
    int v = a - b;
    for (int i = 0; i < house && i < 60; i++) v -= v / n;
    return b + v;
}
static int crew(const world *w, int frames) { return frames * (10 - 2 * (w->players - 1)) / 10; }   /* more hippos: faster */
static int grow_t(const world *w)       /* nothing to the biggest fire; the first house takes its time */
{
    return crew(w, w->house ? harder(w->house, 860, 260, 13) : FIRST_GROW);
}
static int spread_t(const world *w) { return crew(w, harder(w->house, 420, 120, 14)); }
static int jump_t(const world *w) { return crew(w, harder(w->house, 540, 220, 14)); }
/* between two calls for help, however many fires: time to spray between two catches, less and less of it */
static int call_t(const world *w)
{
    int t = harder(w->house, 210, 80, 14), late = w->pt - PATIENCE_T;       /* a house that burns on and on: no patience left */
    if (late > 0) t -= late / 12;
    return (t < 20 ? 20 : t) / w->players;
}

static void ignite(world *w, int i, int32_t heat)
{
    cell *c = &w->c[i];
    c->heat = heat;
    c->smoke = c->hits = 0;
    c->spread = spread_t(w) / 2;
    c->jump = SEC / 2;
    w->ev[i] |= EV_FIRE;
}

/* a random cell with neither fire, smoke nor water, -1: none */
static int pick_cell(world *w)
{
    int list[CELLS], n = 0;
    for (int i = 0; i < CELLS; i++)
        if (cell_used(w, i) && !w->c[i].heat && !w->c[i].smoke && !w->c[i].wet) list[n++] = i;
    return n ? list[rs_rng_range(&w->rng, n)] : -1;
}

static void house_start(world *w, int house)
{
    memset(w->c, 0, sizeof w->c);
    memset(w->j, 0, sizeof w->j);
    for (int i = 0; i < CELLS; i++) w->c[i].pop_t = 1000;
    w->house = house;
    house_size(house, &w->cols, &w->rows);
    w->phase = PH_FIRE;
    w->pt = 0;
    w->crack = 0;
    house_hydrants(house, w->players, w->hydrant);
    w->washes = house_wash(w->seed, house, w->wash);
    for (int k = 0; k < WASH_MAX; k++) w->wash_ok[k] = 1;
    int cells = w->cols * w->rows;
    int fires = 1 + (house * 2 + 1) / 3 + (w->players - 1), most = cells * (2 + w->players + (w->players > 1)) / 10;
    if (w->players == 1 && most > FIRES_MAX) most = FIRES_MAX;
    if (fires > most) fires = most;
    if (house == 0 && w->players == 1) {                /* the first one, the same every time: over the hippo's head */
        ignite(w, 1, HEAT_START);
    } else {
        for (int k = 0; k < fires; k++) {
            int i = pick_cell(w);
            if (i >= 0) ignite(w, i, HEAT_START + (k ? rs_rng_range(&w->rng, HEAT_FULL / 5) : 0));
        }
    }
    w->later = 2 + house * 3 / 4;
    w->later_wait = 3 * SEC;
    w->call_wait = 0;
}

void world_init(world *w, int players, uint32_t seed)
{
    memset(w, 0, sizeof *w);
    w->seed = seed;
    rs_rng_seed(&w->rng, seed ? seed : 1);
    w->players = players < 1 ? 1 : players > MAX_PLAYERS ? MAX_PLAYERS : players;
    for (int p = 0; p < MAX_PLAYERS; p++) {
        hippo *h = &w->h[p];
        h->state = p < w->players ? HS_IDLE : HS_OFF;
        h->x = (int32_t)(w->players == 1 ? 124 : 90 + p * 140 / (w->players - 1)) * Q8_ONE;
        h->dir = p * 2 < w->players ? 1 : -1;
        h->water = TANK;
        h->target = h->walk = -1;
        h->ax = (int)(h->x / Q8_ONE);
        h->ay = FACADE_Y;
        w->bot[p].walk = -1;
    }
    house_start(w, 0);
}

void world_house(world *w, int house)
{
    for (int k = 0; k < house; k++) (void)rs_rng_next(&w->rng);
    house_start(w, house);
}

/* ---- the fire ------------------------------------------------------------------------------------------------------- */
/* the window a big fire reaches for: up is twice as likely as either side, down only when nothing else is left */
static int neighbour(world *w, int i)
{
    static const int8_t dc[4] = {0, -1, 1, 0}, dr[4] = {1, 0, 0, -1};
    int list[6], n = 0;
    for (int k = 0; k < 4; k++) {
        int c = i % COLS_MAX + dc[k], r = i / COLS_MAX + dr[k], q = r * COLS_MAX + c;
        if (c < 0 || c >= w->cols || r < 0 || r >= w->rows) continue;
        if (w->c[q].heat || w->c[q].smoke || w->c[q].wet || (k == 3 && n)) continue;
        list[n++] = q;
        if (!k) list[n++] = q;
    }
    return n ? list[rs_rng_range(&w->rng, n)] : -1;
}

static void smoke(world *w, int i, int src)
{
    w->c[i].smoke = SMOKE_T;
    w->c[i].src = src;
    w->c[i].hits = 0;
    w->ev[i] |= EV_SMOKE;
}

static int jumper_of(const world *w, int i)
{
    for (int k = 0; k < JUMPERS; k++)
        if (w->j[k].state == JS_WAVE && w->j[k].cell == i) return k;
    return -1;
}

static void cell_step(world *w, int i)
{
    cell *c = &w->c[i];
    if (c->wet > 0) c->wet--;
    if (c->hiss > 0) c->hiss--;
    if (c->smoke > 0) {
        /* the fire it comes from is out or small again: the smoke blows away */
        if (c->src >= 0 && w->c[c->src].heat < HEAT_2) c->smoke = 0;
        else if (--c->smoke == 0) ignite(w, i, HEAT_START);
    }
    if (c->heat <= 0) return;
    if (!c->hiss) {
        int was = fire_level(c);
        c->heat += HEAT_FULL / grow_t(w);
        if (c->heat > HEAT_FULL) c->heat = HEAT_FULL;
        if (was < 3 && fire_level(c) == 3) {
            w->ev[i] |= EV_BIG;
            for (int k = 0; k < w->washes; k++)
                if (w->wash[k] == i || w->wash[k] + 1 == i) w->wash_ok[k] = 0;
        }
    }
    if (fire_level(c) < 3) return;
    /* (while the house trembles the fire does not reach further, and nobody else calls: a last chance to spray) */
    if (!w->crack && --c->spread <= 0) {
        int smokes = 0, q;                      /* never more than a few at once: a fire grows, it does not explode */
        for (int k = 0; k < CELLS; k++) smokes += w->c[k].smoke > 0;
        q = smokes < 1 + (w->house + 1) / 3 + (w->players - 1) ? neighbour(w, i) : -1;
        if (q >= 0) smoke(w, q, i);
        c->spread = q >= 0 ? spread_t(w) : SEC;
    }
    if (c->jump > 0) c->jump--;
    if (!c->jump && !w->call_wait && !w->crack && jumper_of(w, i) < 0) {
        for (int k = 0; k < JUMPERS; k++) {
            jumper *j = &w->j[k];
            if (j->state != JS_NONE) continue;
            memset(j, 0, sizeof *j);
            j->state = JS_WAVE;
            j->cell = i;
            j->kind = rs_rng_range(&w->rng, 4);
            j->x = cell_x(w, i) * Q8_ONE;
            j->y = cell_y(i) * Q8_ONE;
            j->dir = rs_rng_range(&w->rng, 2) ? 1 : -1;
            w->ev[i] |= EV_WAVE;
            break;
        }
        c->jump = jump_t(w);
        w->call_wait = call_t(w);
    }
}

/* the chimney's sparks: the house is not safe before the last one */
static void sparks(world *w)
{
    if (!w->later || w->crack) return;
    if (!world_fires(w) && w->later_wait > SEC / 2) w->later_wait = SEC / 2;
    if (--w->later_wait > 0) return;
    int i = w->house == 0 && w->players == 1 && w->later == 2 ? COLS_MAX : pick_cell(w);
    if (i >= 0 && !cell_used(w, i)) i = pick_cell(w);
    if (i >= 0 && (w->c[i].heat || w->c[i].smoke || w->c[i].wet)) i = pick_cell(w);
    if (i < 0) { w->later_wait = SEC / 2; return; }
    smoke(w, i, -1);
    w->later--;
    w->later_wait = harder(w->house, 5 * SEC, 3 * SEC / 2, 9);
}

/* a frame of water on the point x, y */
static void water(world *w, hippo *h, int x, int y)
{
    int i = cell_at(w, x, y);
    if (i < 0) return;
    cell *c = &w->c[i];
    if (c->smoke > 0) {
        if (++c->hits >= SMOKE_HITS) { c->smoke = 0; c->wet = WET_T; c->pop = c->pop_t = 0; w->ev[i] |= EV_HISS | EV_SAVED; }
        return;
    }
    if (c->heat <= 0) { c->wet = WET_T; return; }
    c->heat -= HEAT_FULL / DOUSE_T;
    c->hiss = 4;
    w->ev[i] |= EV_HISS;
    if (c->heat > 0) return;
    c->heat = 0;
    c->wet = WET_T;
    c->hiss = 0;
    h->chain = h->chain_t > 0 && h->chain < CHAIN_MAX ? h->chain + 1 : h->chain_t > 0 ? CHAIN_MAX : 1;
    h->chain_t = CHAIN_T;
    h->score += h->chain;
    h->outs++;
    w->outs++;
    c->pop = w->out_pts = h->chain;
    c->pop_t = 0;
    w->ev[i] |= EV_OUT;
    int k = jumper_of(w, i);
    if (k >= 0) { w->j[k].state = JS_NONE; w->ev[i] |= EV_SAVED; }      /* no need to jump any more */
}

/* ---- the people ------------------------------------------------------------------------------------------------------ */
/* may somebody jump from cell i now? Everybody in the air must stay within a hippo's reach, one after the other */
static int jump_ok(const world *w, int i)
{
    int land = FALL_T(i / COLS_MAX), busy = 0;
    for (int k = 0; k < JUMPERS; k++) {
        const jumper *j = &w->j[k];
        if (j->state == JS_NONE || j->state == JS_WAVE) continue;
        /* (the one who has just landed counts too: the hippo is still over there) */
        int other = j->state == JS_FALL ? FALL_T(j->cell / COLS_MAX) - j->t : -j->t, gap = iabs(land - other);
        if (gap < iabs(cell_x(w, i) - cell_x(w, j->cell)) * Q8_ONE / HIPPO_V + JUMP_GAP + 2) busy++;
    }
    return busy < w->players;
}

/* the one mistake that ends the run: somebody nobody caught, or a house that gave way */
static void over(world *w, int ev)
{
    w->events |= ev | EV_OVER;
    w->over_t = 1;
    for (int p = 0; p < w->players; p++) { w->h[p].state = HS_DOWN; w->h[p].t = 0; w->h[p].spray = 0; }
}

/* the hippo whose belly is under x, the nearest, -1: none */
static int belly_under(const world *w, int x)
{
    static const int reach[3] = CATCH_R;
    int who = -1, dmin = 1000;
    for (int p = 0; p < w->players; p++) {
        int d = iabs((int)(w->h[p].x / Q8_ONE) - x);
        if (d <= reach[belly_size(&w->h[p])] && d < dmin) { dmin = d; who = p; }
    }
    return who;
}

static void landed(world *w, jumper *j)
{
    int x = (int)(j->x / Q8_ONE), who = belly_under(w, x);
    if (who < 0 && j->t < FALL_T(j->cell / COLS_MAX) + LATE_T) return;      /* not on the ground yet */
    w->ev_x = x;
    j->t = 0;
    if (who >= 0) {
        hippo *h = &w->h[who];
        j->pop = w->c[j->cell].jumps > CATCH_PAID ? 0 : w->c[j->cell].jumps > 1 ? 1 : CATCH_PTS;
        h->score += j->pop;
        h->catches++;
        h->bounce = 24;
        w->catches++;
        j->state = JS_BOUNCE;
        w->events |= EV_CATCH;
        return;
    }
    j->state = JS_PLOP;
    w->missed = 1;
    over(w, EV_MISS);
}

/* where it is on its way down */
static void fall_step(jumper *j)
{
    int n = FALL_T(j->cell / COLS_MAX), y0 = cell_y(j->cell);
    j->y = j->t > n ? (BELLY_Y + (j->t - n)) * Q8_ONE : y0 * Q8_ONE + (BELLY_Y - y0) * Q8_ONE * j->t / n;
}

static void jumper_step(world *w, jumper *j)
{
    if (j->state == JS_NONE) return;
    j->t++;
    switch (j->state) {
    case JS_WAVE:
        if (j->t >= WAVE_T && w->crack < CRACK_T - FALL_T(0) && jump_ok(w, j->cell)) {     /* (nobody sets out from a house that goes down now) */
            j->state = JS_FALL;
            j->t = 0;
            w->c[j->cell].jumps++;
            w->ev[j->cell] |= EV_JUMP;
        }
        break;
    case JS_FALL:
        fall_step(j);
        if (j->t >= FALL_T(j->cell / COLS_MAX)) landed(w, j);
        break;
    default:
        if (j->t >= (j->state == JS_BOUNCE ? BOUNCE_T : 90)) j->state = JS_NONE;
        break;
    }
}

/* ---- the hippos -------------------------------------------------------------------------------------------------------- */
static void hippo_go(hippo *h, int state)
{
    if (h->state == state) return;
    h->state = state;
    h->t = 0;
}

/* where a finger on the street sends it: somebody's landing place or the hydrant when it is near one, the landing first */
static int walk_to(const world *w, int x)
{
    int best = -1, d = SNAP_R, hy = hydrant_near(w, x);
    for (int k = 0; k < JUMPERS; k++) {
        const jumper *j = &w->j[k];
        int jx = (int)(j->x / Q8_ONE);
        if ((j->state == JS_WAVE || j->state == JS_FALL) && iabs(jx - x) < d) { best = jx; d = iabs(jx - x); }
    }
    return best >= 0 ? best : iabs(hy - x) < SNAP_R ? hy : x;
}

/* somebody is about to land there: the hippo waits for them */
static int awaited(const world *w, int x)
{
    for (int k = 0; k < JUMPERS; k++)
        if ((w->j[k].state == JS_WAVE || w->j[k].state == JS_FALL) && w->j[k].x == x * Q8_ONE) return 1;
    return 0;
}

static int alight(const world *w, int i) { return i >= 0 && (w->c[i].heat > 0 || w->c[i].smoke > 0); }

/* the fire (or the smoke) nearest to the hippo; dx, dy: only on that side of cell `from` */
static int nearest(const world *w, const hippo *h, int from, int dx, int dy)
{
    int best = -1, cost = 0, x = from >= 0 ? cell_x(w, from) : (int)(h->x / Q8_ONE), y = from >= 0 ? cell_y(from) : FACADE_Y;
    for (int i = 0; i < CELLS; i++) {
        if (!cell_used(w, i) || !alight(w, i) || i == from) continue;
        int ex = cell_x(w, i) - x, ey = cell_y(i) - y;
        if ((dx && ex * dx <= 0) || (dy && ey * dy <= 0)) continue;
        int c = dx ? iabs(ex) + 2 * iabs(ey) : dy ? 2 * iabs(ex) + iabs(ey) : iabs(ex) + iabs(ey) / 3;
        if (!w->c[i].heat) c += 24;                             /* a fire before a smoke */
        if (best < 0 || c < cost) { best = i; cost = c; }
    }
    return best;
}

static void hippo_step(world *w, hippo *h, const input *in)
{
    int x = (int)(h->x / Q8_ONE), aim = 0, gx = h->ax, gy = h->ay, go = -1;
    int32_t x0 = h->x;
    h->t++;
    if (h->bounce > 0) h->bounce--;
    if (h->chain_t > 0 && --h->chain_t == 0) h->chain = 0;
    if (h->dry > 0) h->dry--;
    /* what the hands want */
    if (in->tap) {
        int c = cell_at(w, in->ax, in->ay);
        h->target = alight(w, c) ? c : -1;
        h->tapped = h->target >= 0;
        h->walk = -1;
    }
    if (in->aim) {
        if (!h->aimed) h->walk = -1;                            /* (one that was there already: another finger's walk goes on) */
        h->target = -1;
        h->tapped = 0;
        aim = 1;
        gx = in->ax;
        gy = in->ay;
    }
    h->aimed = in->aim;
    if (in->walk >= 0) {
        h->target = -1;
        h->tapped = 0;
        h->walk = walk_to(w, in->walk);
    }
    if (in->a) {
        h->walk = -1;
        h->tapped = 0;
        if (in->px || in->py) {
            int c = nearest(w, h, h->target, in->px, in->py);
            if (c >= 0) h->target = c, h->puff = 0;             /* (it turns its snout: up with the pressure again) */
        }
        /* (one press, one fire: held on, the jet stays on the wet window and the water runs down the wall) */
        if (h->target < 0 || (!h->a_was && !alight(w, h->target))) h->target = nearest(w, h, -1, 0, 0);
    } else if (!h->tapped) {
        h->target = -1;
    }
    h->a_was = in->a;
    if (h->tapped && !alight(w, h->target)) h->target = -1, h->tapped = 0;
    if (h->target >= 0) { aim = 1; gx = cell_x(w, h->target); gy = cell_y(h->target); }
    /* the way */
    int dx = in->a ? 0 : in->dx;
    if (dx) { h->walk = -1; h->target = -1; h->tapped = 0; aim = 0; }
    if (h->walk >= 0) go = h->walk;
    else if (aim && iabs(gx - x) > REACH) go = gx > x ? gx - REACH + 12 : gx + REACH - 12;
    if (go >= 0) {
        if (go < WALK_X0) go = WALK_X0;
        if (go > WALK_X1) go = WALK_X1;
        int32_t d = go * Q8_ONE - h->x;
        h->x += d > HIPPO_V ? HIPPO_V : d < -HIPPO_V ? -HIPPO_V : d;
        if (h->x == go * Q8_ONE && !awaited(w, go)) h->walk = -1;
    } else if (dx) {
        h->x += dx * HIPPO_V;
    }
    if (h->x < WALK_X0 * Q8_ONE) h->x = WALK_X0 * Q8_ONE;
    if (h->x > WALK_X1 * Q8_ONE) h->x = WALK_X1 * Q8_ONE;
    x = (int)(h->x / Q8_ONE);
    int moved = h->x != x0;
    if (moved) h->dir = h->x > x0 ? 1 : -1;
    /* the jet: the drop that lands now, then the one that leaves */
    drop *d = &h->drops[w->t % FLY_T];
    if (d->on) water(w, h, d->x, d->y);
    d->on = 0;
    h->spray = 0;
    /* it puffs itself up for the jet, on its way there too; without a wish to spray the air goes out again */
    h->puff += aim && h->water > 0 ? h->puff < PUFF_T : -(h->puff > 0);
    if (aim && iabs(gx - x) <= REACH + 4) {
        if (h->water > 0) {
            if (h->state != HS_SPRAY && !h->spray && !moved) { h->ax += (gx - h->ax) / 2; h->ay += (gy - h->ay) / 2; }
            int ex = gx - h->ax, ey = gy - h->ay;
            h->ax += ex > AIM_V ? AIM_V : ex < -AIM_V ? -AIM_V : ex;
            h->ay += ey > AIM_V ? AIM_V : ey < -AIM_V ? -AIM_V : ey;
            h->spray = 1;
            h->water--;
            if (iabs(h->ax - x) > 4) h->dir = h->ax > x ? 1 : -1;
            d->on = 1;
            d->x0 = (int16_t)x;
            d->x = (int16_t)h->ax;
            d->y = (int16_t)h->ay;
            if (h->puff < PUFF_T) {                             /* no pressure yet: it falls on the street, a little farther each frame */
                d->x = (int16_t)(x + h->dir * (22 + h->puff * 2));
                d->y = GROUND_Y - 4;
            }
            w->events |= EV_SPRAY;
        } else {
            if (!h->dry) { h->dry = 40; w->events |= EV_DRY; }
            if (h->tapped) h->target = -1, h->tapped = 0;
        }
    }
    int drink = 0;
    if (!h->spray && h->water < TANK && iabs(hydrant_near(w, x) - x) <= DRINK_R) {
        h->water += (TANK + DRINK_T - 1) / DRINK_T;
        h->dry = 0;
        drink = !moved;
        w->events |= EV_DRINK;
        w->drank = 1;
        if (h->water >= TANK) { h->water = TANK; w->events |= EV_FULL; }
    }
    hippo_go(h, moved ? HS_RUN : h->spray ? HS_SPRAY : drink ? HS_DRINK : HS_IDLE);
}

/* ---- a frame ------------------------------------------------------------------------------------------------------------ */
/* three windows of four burn: the house trembles for CRACK_T; put enough of them out and it calms down, or it gives way:
 * the end. Whoever is in the air lands first; whoever waves comes down with it, no harm done */
static int gives_way(world *w)
{
    w->crack = world_trembles(w) ? w->crack + 1 : w->crack > 3 ? w->crack - 3 : 0;
    if (w->crack < CRACK_T) return 0;
    for (int k = 0; k < JUMPERS; k++) if (w->j[k].state == JS_FALL) return 0;
    for (int k = 0; k < JUMPERS; k++)
        if (w->j[k].state == JS_WAVE) w->j[k].state = JS_PLOP, w->j[k].t = 0;
    w->phase = PH_DOWN;
    w->pt = 0;
    over(w, EV_FELL);
    return 1;
}

static void clear_step(world *w)
{
    w->pt++;
    if (w->phase == PH_CLEAR) {
        for (int k = 0; k < w->washes; k++)
            if (w->pt == WASH_AT(k) && w->wash_ok[k]) {
                for (int p = 0; p < w->players; p++) w->h[p].score += WASH_PTS;
                w->events |= EV_WASH;
                w->out_pts = k + 1;
            }
    }
    if (w->phase != PH_MOVE) {
        if (w->pt < CLEAR_T) return;
        w->phase = PH_MOVE;
        w->pt = 0;
        for (int p = 0; p < w->players; p++) { hippo_go(&w->h[p], HS_RUN); w->h[p].dir = 1; }
        return;
    }
    for (int p = 0; p < w->players; p++) {                      /* on to the next house, a sip on the way */
        hippo *h = &w->h[p];
        int32_t to = (w->players == 1 ? 124 : 90 + p * 140 / (w->players - 1)) * Q8_ONE;
        h->x += (to - h->x) / (MOVE_T + 1 - w->pt);
        if (w->pt <= SIP / SIP_V && h->water < TANK) h->water = h->water + SIP_V > TANK ? TANK : h->water + SIP_V;
    }
    if (w->pt >= MOVE_T) {
        for (int p = 0; p < w->players; p++) { hippo_go(&w->h[p], HS_IDLE); w->h[p].walk = -1; }
        house_start(w, w->house + 1);
        w->events |= EV_HOUSE;
    }
}

void world_step(world *w, const input in[MAX_PLAYERS])
{
    memset(w->ev, 0, sizeof w->ev);
    w->events = 0;
    for (int i = 0; i < CELLS; i++)
        if (w->c[i].pop_t < 1000) w->c[i].pop_t++;
    if (w->over_t) {                                            /* the end: only the pictures go on */
        w->over_t++;
        if (w->phase == PH_DOWN) w->pt++;
        for (int p = 0; p < w->players; p++) {                  /* (the jet runs dry, the last drop first) */
            w->h[p].t++;
            w->h[p].drops[(w->t + w->over_t) % FLY_T].on = 0;
        }
        for (int k = 0; k < JUMPERS; k++) {
            jumper *j = &w->j[k];
            if (j->state == JS_NONE || j->state == JS_WAVE) continue;
            j->t++;
            if (j->state == JS_BOUNCE && j->t >= BOUNCE_T) j->state = JS_NONE;
            if (j->state != JS_FALL) continue;                  /* the others in the air come down too, for no points: */
            fall_step(j);
            int n = FALL_T(j->cell / COLS_MAX);
            if (j->t >= n && belly_under(w, (int)(j->x / Q8_ONE)) >= 0) {       /* on a belly that happens to be there, */
                j->state = JS_BOUNCE;
                j->t = j->pop = 0;
                continue;
            }
            if (j->t < n + LATE_T) continue;                    /* ... or on the street */
            j->state = JS_PLOP;
            j->t = 0;
            j->x += j->dir * ASIDE * Q8_ONE;                    /* (not on top of the first one) */
            w->events |= EV_MISS;
            w->ev_x = (int)(j->x / Q8_ONE);
        }
        return;
    }
    w->t++;
    for (int k = 0; k < JUMPERS && !w->over_t; k++) jumper_step(w, &w->j[k]);
    if (w->over_t) return;
    if (w->phase != PH_FIRE) {
        for (int p = 0; p < w->players; p++) {
            hippo *h = &w->h[p];
            h->t++;
            h->spray = 0;
            h->drops[w->t % FLY_T].on = 0;
            if (h->bounce > 0) h->bounce--;
        }
        clear_step(w);
        return;
    }
    if (w->call_wait > 0) w->call_wait--;
    for (int i = 0; i < CELLS; i++)
        if (cell_used(w, i)) cell_step(w, i);
    sparks(w);
    for (int p = 0; p < w->players; p++) hippo_step(w, &w->h[p], &in[p]);
    w->pt++;
    if (gives_way(w)) return;
    /* safe: no fire, no smoke, no spark to come, nobody at a window or in the air */
    if (w->later) return;
    for (int i = 0; i < CELLS; i++)
        if (w->c[i].heat || w->c[i].smoke) return;
    for (int k = 0; k < JUMPERS; k++)
        if (w->j[k].state == JS_WAVE || w->j[k].state == JS_FALL) return;
    w->phase = PH_CLEAR;
    w->pt = 0;
    w->events |= EV_CLEAR;
    for (int p = 0; p < w->players; p++) {
        hippo *h = &w->h[p];
        h->score += CLEAR_PTS;
        h->target = h->walk = -1;
        h->tapped = h->spray = h->dry = h->chain = h->chain_t = h->puff = 0;
        hippo_go(h, HS_CHEER);
    }
}
