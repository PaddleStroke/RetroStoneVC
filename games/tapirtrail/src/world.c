/*
 * Tapir Trail: the rules: the tapir's movement, the seeds and what grows from them, the husks, what lies about.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
 *
 * Positions are 1/256 px; every move goes pixel by pixel, so nothing is ever passed through. No SDK call, no RNG: the same
 * inputs give the same world, on every screen (tests/explore.c plays the levels with these very rules).
 */
#include "game.h"
#include <stdlib.h>
#include <string.h>

#define PX(v) ((int)((v) >> 8))
#define BIT(a, i) ((a)[(i) >> 3] >> ((i) & 7) & 1)
#define SET(a, i) ((a)[(i) >> 3] |= (uint8_t)(1 << ((i) & 7)))

void world_event(world *w, int kind, int x, int y, int arg)
{
    if (w->nev < MAX_EVENTS) w->ev[w->nev++] = (event){(int16_t)x, (int16_t)y, (uint8_t)kind, (uint8_t)arg};
}

/* ---- the ground ----------------------------------------------------------------------------------------------------------- */
/* past the level's sides: rock; above it and below it: air */
int world_cell(const level *l, int cx, int cy)
{
    if (cy < 0 || cy >= l->h) return C_AIR;
    if (cx < 0 || cx >= l->w) return C_GROUND;
    return l->cell[cy][cx];
}

static int fdiv(int v) { return v >= 0 ? v / CELL : -((CELL - 1 - v) / CELL); }

int world_blocks(const world *w, const level *l, int cx, int cy)
{
    if (cx < 0 || cx >= l->w) return 1;
    switch (world_cell(l, cx, cy)) {
    case C_GROUND: return 1;
    case C_DAYDOOR: return !w->night;
    case C_MOONDOOR: return w->night;
    case C_ICE: return w->crumble[l->index[cy][cx]] >= 0;
    default: return 0;
    }
}

int world_walks(const world *w, const level *l, int cx, int cy) { return world_cell(l, cx, cy) == (w->night ? C_MOON : C_DAY); }

int world_solid(const world *w, const level *l, int x, int y, int wd, int ht)
{
    for (int cy = fdiv(y); cy <= fdiv(y + ht - 1); cy++)
        for (int cx = fdiv(x); cx <= fdiv(x + wd - 1); cx++)
            if (world_blocks(w, l, cx, cy)) return 1;
    return 0;
}

int world_wet(const world *w, const level *l, int x, int y)
{
    int cx = fdiv(x), cy = fdiv(y), p = cx < 0 || cy < 0 || cx >= l->w || cy >= l->h ? 0 : l->pool[cy][cx];
    return p && y >= w->water[p - 1] ? p : 0;
}

int leaf_count(const plant *p)
{
    int n = 1;
    if (p->type != SEED_STALK) return p->type ? 1 : 0;
    while (n * LEAF_STEP < p->h - 12) n++;
    return n;
}

void leaf_box(const level *l, const world *w, int i, int k, int *x, int *y, int *wd)
{
    const mound_def *m = &l->mound[i];
    if (w->plants[i].type == SEED_VINE) {                       /* it lies along the ground, out over the gap */
        *wd = w->plants[i].h + 8;
        *x = m->cx * CELL + CELL / 2 - (w->plants[i].dir > 0 ? 8 : w->plants[i].h);
        *y = m->cy * CELL + CELL;
        return;
    }
    int bw = k ? LEAF_W2 : w->plants[i].type == SEED_BLOOM ? LEAF_W2 : LEAF_W;
    *wd = bw;
    *x = m->cx * CELL + CELL / 2 - bw / 2 + (k ? (k & 1 ? 7 : -7) : 0);
    *y = m->cy * CELL + CELL - w->plants[i].h + k * LEAF_STEP;
}

/* what holds the tapir's feet at line `feet`: 0 nothing, else a kind, its number << 4 */
enum { ON_NONE, ON_GROUND, ON_LEDGE, ON_CRUMBLE, ON_PUFF, ON_LEAF, ON_BLOOM, ON_LILY, ON_ICE };
static int support(const world *w, const level *l, int x, int feet)
{
    int cy = fdiv(feet), x1 = x + HERO_W - 1, best = ON_NONE;
    for (int cx = fdiv(x); cx <= fdiv(x1); cx++)
        if (world_blocks(w, l, cx, cy)) {
            if (world_cell(l, cx, cy) != C_ICE) return ON_GROUND;
            best = ON_ICE | l->index[cy][cx] << 4;
        }
    if (best) return best;
    if ((feet & (CELL - 1)) == 0)
        for (int cx = fdiv(x); cx <= fdiv(x1); cx++) {
            int c = world_cell(l, cx, cy);
            if (c == C_LEDGE || world_walks(w, l, cx, cy)) return ON_LEDGE;
            if (c == C_CRUMBLE && w->crumble[l->index[cy][cx]] >= 0) best = ON_CRUMBLE | l->index[cy][cx] << 4;
        }
    if (best) return best;
    for (int i = 0; i < l->npuffs; i++)
        if (feet == w->puff_y[i] && x1 >= w->puff_x[i] && x < w->puff_x[i] + PUFF_W) return ON_PUFF | i << 4;
    for (int i = 0; i < l->nlilies; i++)
        if (feet == w->lily_y[i] && x1 >= l->lily[i].x - LILY_W / 2 && x < l->lily[i].x + LILY_W / 2) return ON_LILY | i << 4;
    for (int i = 0; i < l->nmounds; i++) {
        const plant *p = &w->plants[i];
        for (int k = 0, n = p->type ? leaf_count(p) : 0; k < n; k++) {
            int lx, ly, lw;
            leaf_box(l, w, i, k, &lx, &ly, &lw);
            if (feet == ly && x1 >= lx && x < lx + lw) return (p->type == SEED_BLOOM ? ON_BLOOM : ON_LEAF) | i << 4;
        }
    }
    return ON_NONE;
}
int world_support(const world *w, const level *l, int x, int feet) { return support(w, l, x, feet) & 15; }

int thorn_live(const world *w, const level *l, int cx, int cy) { return !BIT(w->thorn_wet, l->index[cy][cx]); }

/* ---- a start, and a start again from the last checkpoint --------------------------------------------------------------------- */
/* up and down: always on its way. Sideways: it waits at home, sets off with whoever stands on it, waits at the far side, and drifts
 * home when left alone: no moment to guess, whoever comes finds it near */
static void puffs_at(world *w, const level *l)
{
    for (int i = 0; i < l->npuffs; i++) {
        const puff_def *p = &l->puff[i];
        if (p->x1 != p->x0) {
            int on = w->h.ride == i + 1 && !w->h.dead_t;
            if (on != (w->puff_t[i] > 0)) w->puff_t[i] = 0;     /* > 0: ridden so long; < 0: alone so long */
            if (on) {
                if (w->puff_t[i] < PUFF_SET) w->puff_t[i]++;
                else if ((w->puff_d[i] += PUFF_RIDE) > p->dist * SUB) w->puff_d[i] = p->dist * SUB;
            } else if (w->puff_t[i] > -PUFF_HOME) {
                w->puff_t[i]--;
            } else if ((w->puff_d[i] -= PUFF_V) < 0) {
                w->puff_d[i] = 0;
            }
            int dx = (int)(w->puff_d[i] / SUB);
            w->puff_x[i] = (int16_t)(p->x1 > p->x0 ? p->x0 + dx : p->x0 - dx);
            w->puff_y[i] = p->y0;
            continue;
        }
        int go = p->dist * SUB / PUFF_V, per = 2 * (go + PUFF_WAIT), t = w->t % per, d;
        if (t < PUFF_WAIT) d = 0;
        else if (t < PUFF_WAIT + go) d = (t - PUFF_WAIT) * PUFF_V / SUB;
        else if (t < 2 * PUFF_WAIT + go) d = p->dist;
        else d = p->dist - (t - 2 * PUFF_WAIT - go) * PUFF_V / SUB;
        w->puff_x[i] = p->x0;
        w->puff_y[i] = (int16_t)(p->y0 + (p->y1 > p->y0 ? d : p->y1 < p->y0 ? -d : 0));
    }
}

/* the basins fill and drain; the lily pads ride on them, or lie on the dry bottom */
static void water_step(world *w, const level *l, int now)
{
    for (int i = 0; i < l->npools; i++) {
        int to = w->filled >> i & 1 ? l->pool_hi[i] : l->pool_lo[i];
        if (now) w->water[i] = (int16_t)to;
        else if (w->water[i] != to) w->water[i] = (int16_t)(w->water[i] + (w->water[i] < to ? 1 : -1));
    }
    for (int i = 0; i < l->nlilies; i++) {
        int y = w->water[l->lily_pool[i]] + 2;
        w->lily_y[i] = (int16_t)(y < l->lily_floor[i] ? y : l->lily_floor[i]);
    }
}

static void spawn(world *w, const level *l)
{
    hero *h = &w->h;
    uint8_t can = h->can, held = h->held;
    spot s = w->check ? l->check[w->check - 1] : l->start;
    memset(h, 0, sizeof *h);
    memset(w->puff_d, 0, sizeof w->puff_d);
    memset(w->puff_t, 0, sizeof w->puff_t);
    h->can = can, h->held = held;
    h->petals = PETALS;
    h->face = 1;
    h->x = (s.x - HERO_W / 2) * SUB;
    h->y = (s.y - HERO_H) * SUB;
    h->ground = 1;
    memset(w->plants, 0, sizeof w->plants);
    memset(w->pod_t, 0, sizeof w->pod_t);
    memset(w->power_t, 0, sizeof w->power_t);
    memset(w->crumble, 0, sizeof w->crumble);
    memset(w->thorn_wet, 0, sizeof w->thorn_wet);
    memset(w->shots, 0, sizeof w->shots);
    memset(w->pellets, 0, sizeof w->pellets);
    memset(w->f, 0, sizeof w->f);
    for (int i = 0; i < l->nfoes; i++) {
        foe *f = &w->f[i];
        f->x = l->foe[i].x * SUB, f->y = l->foe[i].y * SUB;
        f->dir = -1;
        if (l->foe[i].type == F_WHIRLY) f->live = 1;
    }
    puffs_at(w, l);
    w->filled = w->spring_on = 0;
    memset(w->spring_t, 0, sizeof w->spring_t);
    water_step(w, l, 1);
    w->night = l->night;
    w->bell_t = 0, w->bell_on = 0;
    memset(w->thaw, 0, sizeof w->thaw);
    w->dust = (l->climb ? s.y + DUST_LEAD - 90 : s.x - DUST_LEAD) * SUB;
    w->dust_t = 0;
    if (l->boss) boss_start(w, l);
}

void world_start(world *w, const level *l, int calves_known)
{
    memset(w, 0, sizeof *w);
    w->calf_got = (uint8_t)calves_known;
    spawn(w, l);
}

/* ---- hurt ----------------------------------------------------------------------------------------------------------------------- */
static void die(world *w, int fell)
{
    hero *h = &w->h;
    if (h->dead_t) return;
    h->dead_t = 1;
    h->petals = 0;
    h->vx = h->vy = 0;
    h->gliding = 0;
    w->deaths++;
    world_event(w, EV_DEATH, PX(h->x) + HERO_W / 2, PX(h->y) + HERO_H / 2, fell);
}

void hero_hurt(world *w, int from_x)
{
    hero *h = &w->h;
    int x = PX(h->x) + HERO_W / 2, y = PX(h->y) + HERO_H / 2;
    if (h->safe_t || h->dead_t || w->goal_t || w->b.st == B_OVER) return;       /* a boss beaten stays beaten: no moth, no icicle takes it back */
    if (h->power) {
        world_event(w, EV_LOSE_POWER, x, y, h->power);
        h->power = POW_NONE;
    } else {
        h->petals--;
        world_event(w, EV_HURT, x, y, h->petals);
        if (!h->petals) { die(w, 0); return; }
    }
    h->safe_t = HURT_SAFE;
    h->lock_t = HURT_LOCK;
    h->vx = from_x > x ? -HURT_V : HURT_V;
    h->vy = -HURT_V - 180;
    h->ground = h->rising = h->gliding = h->ride = 0;
}

/* ---- the tapir's moves ------------------------------------------------------------------------------------------------------------ */
static int toward(int v, int to, int by) { return v < to ? (v + by > to ? to : v + by) : v - by < to ? to : v - by; }

static void move_x(world *w, const level *l, int dx)
{
    hero *h = &w->h;
    int32_t to = h->x + dx;
    int x = PX(h->x), goal = PX(to), d = goal > x ? 1 : -1;
    while (x != goal) {
        int y = PX(h->y);
        if (world_solid(w, l, x + d, y, HERO_W, HERO_H)) {
            int k = 1;                                          /* a lip: up onto it */
            while (k <= STEP_UP && world_solid(w, l, x + d, y - k, HERO_W, HERO_H)) k++;
            if (k > STEP_UP || h->vy < 0) {
                h->x = x * SUB + (d > 0 ? SUB - 1 : 0);
                h->vx = 0;
                return;
            }
            h->y -= k * SUB;
        }
        x += d;
    }
    h->x = to;
}

static void bounce_off(world *w, int i)
{
    hero *h = &w->h;
    h->vy = -BLOOM_V;
    h->ground = h->coyote = h->rising = h->ride = 0;
    h->combo = 0;
    h->air_t = 0;
    world_event(w, EV_BOUNCE, PX(h->x) + HERO_W / 2, PX(h->y) + HERO_H, i);
}

static void land(world *w, int on)
{
    hero *h = &w->h;
    if (!h->ground) {
        world_event(w, EV_LAND, PX(h->x) + HERO_W / 2, PX(h->y) + HERO_H, h->vy > 700 ? 2 : h->vy > 300);
        h->land_t = (uint8_t)(h->vy > 500 ? 8 : 4);
    }
    h->ground = 1;
    h->rising = h->gliding = h->combo = 0;
    h->vy = 0;
    h->y &= ~(SUB - 1);
    h->ride = (uint8_t)((on & 15) == ON_PUFF ? 1 + (on >> 4) : (on & 15) == ON_LILY ? 33 + (on >> 4) : 0);
}

static void move_y(world *w, const level *l)
{
    hero *h = &w->h;
    int32_t to = h->y + h->vy;
    int y = PX(h->y), goal = PX(to), x = PX(h->x);
    if (h->vy < 0) {
        while (y != goal) {
            if (world_solid(w, l, x, y - 1, HERO_W, HERO_H)) {
                int k, s = 0;
                for (k = 1; k <= CORNER && !s; k++) {            /* a corner: round it */
                    if (h->vx >= 0 && !world_solid(w, l, x + k, y - 1, HERO_W, HERO_H)) s = k;
                    else if (h->vx <= 0 && !world_solid(w, l, x - k, y - 1, HERO_W, HERO_H)) s = -k;
                }
                if (!s) {
                    if (h->vy < -300) world_event(w, EV_BONK, x + HERO_W / 2, y, 0);
                    h->y = y * SUB;
                    h->vy = 0;
                    h->rising = 0;
                    return;
                }
                x += s;
                h->x = x * SUB;
            }
            y--;
        }
        h->y = to;
        return;
    }
    for (;;) {
        int on = support(w, l, x, y + HERO_H);
        if (on) {
            h->y = y * SUB;
            if ((on & 15) == ON_BLOOM && w->plants[on >> 4].still) { bounce_off(w, on >> 4); return; }
            land(w, on);
            if ((on & 15) == ON_ICE && !w->crumble[on >> 4]) w->crumble[on >> 4] = MELT_T, world_event(w, EV_MELT, x + HERO_W / 2, y + HERO_H, 0);
            if ((on & 15) == ON_CRUMBLE && !w->crumble[on >> 4]) {      /* the leaf and those beside it */
                int cy = l->crumble_cy[on >> 4], cx = l->crumble_cx[on >> 4][0] | l->crumble_cx[on >> 4][1] << 8;
                while (world_cell(l, cx - 1, cy) == C_CRUMBLE) cx--;
                for (; world_cell(l, cx, cy) == C_CRUMBLE; cx++)
                    if (!w->crumble[l->index[cy][cx]]) w->crumble[l->index[cy][cx]] = CRUMBLE_T;
                world_event(w, EV_CRUMBLE, x + HERO_W / 2, y + HERO_H, 0);
            }
            return;
        }
        if (y >= goal) break;
        y++;
    }
    h->y = to;
    if (h->ground) h->coyote = COYOTE;
    h->ground = h->ride = 0;
}

/* in the water: up while the jump is held, slowly down when it is let go; a press at the surface leaps out: 1 */
static int swim_step(world *w, const level *l, int in)
{
    hero *h = &w->h;
    int x = PX(h->x) + HERO_W / 2, y = PX(h->y), top = !world_wet(w, l, x, y - 2);      /* its back is out */
    int dir = in & IN_RIGHT ? 1 : in & IN_LEFT ? -1 : 0, wall = dir && world_solid(w, l, PX(h->x) + dir * 2, y, HERO_W, HERO_H), low, pad = 0;
    low = wall && !world_solid(w, l, PX(h->x) + dir * 2, y - 23, HERO_W, HERO_H);      /* a bank it can climb by itself */
    for (int i = 0; i < l->nlilies; i++) pad |= w->lily_y[i] >= y - 4 && w->lily_y[i] < y + HERO_H && abs(l->lily[i].x - x) < LILY_W / 2;
    /* a press near the surface; or the button simply stays down where there is something to get out on */
    if ((h->buffer && !world_wet(w, l, x, y - 10)) || (top && in & IN_JUMP && h->vy > -200 && (wall || pad) && !world_solid(w, l, PX(h->x), y - 8, HERO_W, HERO_H)) || (top && low)) {
        h->vy = in & IN_JUMP ? -LEAP_V : -900;
        h->ground = h->coyote = h->buffer = h->ride = h->swim = 0;
        h->rising = in & IN_JUMP ? 1 : 0;
        h->air_t = 0;
        world_event(w, EV_LEAP, x, y + HERO_H, 0);
        return 1;
    }
    if (in & IN_JUMP) h->vy = (int16_t)toward(h->vy, top ? (world_wet(w, l, x, y + SWIM_AT - 2) ? -90 : 0) : -SWIM_UP, h->vy > 0 ? 70 : 34);
    else if (in & IN_DOWN) h->vy = (int16_t)toward(h->vy, SWIM_DIVE, 34);
    else h->vy = (int16_t)toward(h->vy, SWIM_DOWN, h->vy > SWIM_DOWN ? 60 : 16);
    if (h->vy < 0) h->ground = 0;
    h->coyote = 0;
    return 0;
}

static void hero_move(world *w, const level *l, int in)
{
    hero *h = &w->h;
    int pressed = in & ~h->held, dir = (in & IN_RIGHT ? 1 : 0) - (in & IN_LEFT ? 1 : 0);
    if (h->lock_t) { h->lock_t--; dir = 0; pressed &= ~IN_JUMP; in &= ~IN_JUMP; }
    /* along */
    int v = h->vx, skid = 0;
    int slip = h->ground && h->slip;
    if (h->swim) {
        if (dir) v = toward(v, dir * SWIM_V, v * dir < 0 ? 2 * SWIM_ACCEL : SWIM_ACCEL), h->face = (int8_t)dir;
        else if (!h->lock_t) v = toward(v, 0, SWIM_STOP);
    } else if (dir) {
        int s = v * dir;                                        /* the speed that way */
        if (s < 0) {
            v = toward(v, 0, slip ? ICE_TURN : h->ground ? TURN_ACCEL : AIR_TURN);
            skid = h->ground && s < -WALK_V + 60;
        } else if (s < WALK_V) {
            v += dir * (slip ? ICE_ACCEL : h->ground ? WALK_ACCEL : AIR_ACCEL);
        } else if (slip && s <= RUN_V) {
            /* on frost no faster than a walk, nor slower: only green ground gives a run-up */
        } else if (s < RUN_V) {
            v += dir * RUN_ACCEL;
            if (v * dir > RUN_V) v = dir * RUN_V;
        } else {
            v = toward(v, dir * RUN_V, 12);
        }
        h->face = (int8_t)dir;
    } else if (!h->lock_t) {
        v = toward(v, 0, slip ? ICE_STOP : h->ground ? GROUND_STOP : AIR_STOP);
    }
    h->vx = (int16_t)v;
    if (skid && !h->skid) world_event(w, EV_SKID, PX(h->x) + HERO_W / 2, PX(h->y) + HERO_H, 0);
    h->skid = (uint8_t)skid;
    /* the jump */
    if (pressed & IN_JUMP) h->buffer = JUMP_BUFFER;
    else if (h->buffer) h->buffer--;
    if (h->swim && swim_step(w, l, in)) {
        /* (out of the water) */
    } else if (h->swim) {
        h->rising = h->gliding = 0;
    } else if (h->buffer && (h->ground || h->coyote)) {
        int s = v < 0 ? -v : v;
        h->vy = (int16_t)-(JUMP_V + JUMP_RUN * (s > RUN_V ? RUN_V : s) / RUN_V);
        h->ground = h->coyote = h->buffer = h->ride = h->land_t = 0;
        h->rising = 1;
        h->air_t = 0;
        world_event(w, EV_JUMP, PX(h->x) + HERO_W / 2, PX(h->y) + HERO_H, 0);
    } else if (h->coyote) {
        h->coyote--;
    }
    int g = h->vy < 0 ? (h->rising && !(in & IN_JUMP) ? GRAV_CUT : GRAV_HELD) : GRAV_FALL;
    if (!h->swim && (!h->ground || h->vy)) h->vy = (int16_t)(h->vy + g);
    int glide = h->power == POW_DANDELION && (in & IN_JUMP) && (h->vy > 0 || h->draft) && !h->ground;
    if (glide && !h->gliding) world_event(w, EV_GLIDE, PX(h->x), PX(h->y), 0);
    h->gliding = (uint8_t)glide;
    if (h->draft) {                                             /* rising air */
        h->vy = (int16_t)(h->vy - (h->vy < 0 && !(h->rising && !(in & IN_JUMP)) ? GRAV_HELD : GRAV_FALL));
        h->vy = (int16_t)toward(h->vy, glide ? -DRAFT_GLIDE : -DRAFT_V, h->vy > 0 ? 90 : 34);
        if (h->rising && h->vy > -600) h->rising = 0;
    } else if (h->swim) {
        h->gliding = 0;
    } else if (glide && h->vy > GLIDE_V) h->vy = (int16_t)toward(h->vy, GLIDE_V, 200);
    if (h->vy > FALL_V) h->vy = FALL_V;
    if (h->swim && h->ground && h->vy > 0 && !(in & IN_JUMP)) h->vy = 0;
    move_x(w, l, h->vx);
    if (h->vy < 0) h->ground = 0;
    move_y(w, l);
    /* for the picture */
    if (h->ground) {
        h->run_d = (uint16_t)(h->run_d + (h->vx < 0 ? -h->vx : h->vx));
        h->still_t = (uint16_t)(h->vx || dir ? 0 : h->still_t < 9999 ? h->still_t + 1 : h->still_t);
        h->air_t = 0;
    } else {
        h->still_t = 0;
        if (h->air_t < 9999) h->air_t++;
    }
    if (h->land_t) h->land_t--;
    if (h->act_t) h->act_t--;
    if (h->plant_t) h->plant_t--;
}

/* ---- what grows ------------------------------------------------------------------------------------------------------------------------ */
static void plants_step(world *w, const level *l)
{
    hero *h = &w->h;
    for (int i = 0; i < l->nmounds; i++) {
        plant *p = &w->plants[i];
        if (!p->type || p->still) continue;
        if (p->type == SEED_VINE) {
            const mound_def *m = &l->mound[i];
            int tip = m->cx * CELL + CELL / 2 + p->dir * (p->h + VINE_V);
            if (p->h + VINE_V > VINE_W || world_blocks(w, l, fdiv(tip), m->cy)) {
                p->still = 1;
                world_event(w, EV_GROWN, tip, m->cy * CELL + CELL, p->type);
            } else {
                p->h = (int16_t)(p->h + VINE_V);
            }
            continue;
        }
        int x, y, wd, to = p->type == SEED_BLOOM ? BLOOM_H : l->mound[i].h * CELL, d = p->type == SEED_BLOOM ? 2 : GROW_V;
        leaf_box(l, w, i, 0, &x, &y, &wd);
        int on = h->ground && PX(h->y) + HERO_H == y && PX(h->x) + HERO_W > x && PX(h->x) < x + wd;
        if (p->h + d > to) d = to - p->h;
        p->h = (int16_t)(p->h + d);
        if (on && !world_solid(w, l, PX(h->x), PX(h->y) - d, HERO_W, HERO_H)) h->y -= d * SUB;
        if (p->h >= to) {
            p->still = 1;
            world_event(w, EV_GROWN, x + wd / 2, y - d, p->type);
            if (on && p->type == SEED_BLOOM) bounce_off(w, i);
        }
    }
}

static void plant_here(world *w, const level *l)
{
    hero *h = &w->h;
    int x = PX(h->x) + HERO_W / 2, feet = PX(h->y) + HERO_H;
    if (!h->seed || !h->ground) return;
    for (int i = 0; i < l->nmounds; i++) {
        const mound_def *m = &l->mound[i];
        if (feet != m->cy * CELL + CELL || abs(x - (m->cx * CELL + CELL / 2)) > 10 || (w->plants[i].type == h->seed && (h->seed != SEED_VINE || (w->plants[i].dir == h->face || !w->plants[i].still)))) continue;
        w->plants[i] = (plant){h->seed, 0, 0, h->face};
        if (h->seed == SEED_VINE)                               /* a wall right there: the other way */
            for (int d = 1; d <= 2; d++) if (world_blocks(w, l, m->cx + h->face * d, m->cy)) { w->plants[i].dir = (int8_t)-h->face; break; }
        world_event(w, EV_PLANT, m->cx * CELL + CELL / 2, feet, h->seed);
        h->seed = SEED_NONE;
        h->plant_t = 20;
        return;
    }
}

/* ---- the husks ----------------------------------------------------------------------------------------------------------------------------- */
/* where a tapir comes to life it is left in peace: what walks turns back before the start and the saplings */
static int at_peace(const level *l, int x, int y, int dir)
{
    for (int i = -1; i < l->nchecks; i++) {
        const spot *s = i < 0 ? &l->start : &l->check[i];
        int d = (s->x - x) * dir;
        if (d > 0 && d < PEACE && abs(s->y - y) < 2 * CELL) return 1;
    }
    return 0;
}

static int foe_floor(const level *l, int x, int feet)
{
    int c = world_cell(l, fdiv(x), fdiv(feet)), above = world_cell(l, fdiv(x), fdiv(feet - 1));
    return (c == C_GROUND || c == C_LEDGE) && above != C_THORN_U && above != C_GROUND;
}

void foe_pop(world *w, const level *l, int i, int arg)
{
    foe *f = &w->f[i];
    f->live = 2;
    f->t = SPRITE_POP;
    f->clock = 0;
    world_event(w, EV_POP, PX(f->x), PX(f->y) - 7, arg);
    (void)l;
}

static void spit(world *w, int x, int y, int dir)
{
    for (int k = 0; k < MAX_PELLETS; k++)
        if (!w->pellets[k].t) {
            w->pellets[k] = (shot){x * SUB, y * SUB, (int16_t)(dir * PELLET_VX), -PELLET_VY, 200};
            world_event(w, EV_SPIT, x, y, 0);
            return;
        }
}

/* the first ground under a place (px) */
static int floor_under(const world *w, const level *l, int x, int y)
{
    int cy = fdiv(y);
    while (cy < l->h && !world_blocks(w, l, fdiv(x), cy)) cy++;
    return cy * CELL;
}

/* no ground between the two points */
static int sees(const level *l, int x0, int y0, int x1, int y1)
{
    for (int k = 1; k < 12; k++) if (world_cell(l, fdiv(x0 + (x1 - x0) * k / 12), fdiv(y0 + (y1 - y0) * k / 12)) == C_GROUND) return 0;
    return 1;
}
static int asleep(const world *w, int type) { return w->night && (type == F_BURR || type == F_HOPPER || type == F_WHIRLY || type == F_PITCHER); }

/* the husks of worlds 2 to 5 */
static void foe_step2(world *w, const level *l, int i)
{
    foe *f = &w->f[i];
    const foe_def *d = &l->foe[i];
    const hero *h = &w->h;
    int x = PX(f->x), y = PX(f->y), hx = PX(h->x) + HERO_W / 2, hy = PX(h->y) + HERO_H, dx = hx - x;
    switch (d->type) {
    case F_SKIPPER: {                                           /* rides the surface to and fro; the water gone, it lies on the ground */
        int p = l->pool[fdiv(d->y - 4)][fdiv(d->x)], fl = floor_under(w, l, x, y - 8), wy = p ? w->water[p - 1] + 5 : fl;
        f->st = wy < fl;
        f->y = (f->st ? wy : fl) * SUB;
        if (!f->st) break;
        int nx = x + f->dir * 12;
        if (world_blocks(w, l, fdiv(nx), fdiv(wy - 6)) || !world_wet(w, l, nx, wy + 6)) f->dir = (int8_t)-f->dir;
        else f->x += f->dir * SKIPPER_V;
        break;
    }
    case F_CALTROP: {                                           /* to and fro between two places, never out of the water */
        int far = abs(d->x1 - d->x) + abs(d->y1 - d->y), per = 2 * far * SUB / CALTROP_V, t = per ? w->t % per : 0, p, s;
        s = per ? (t < per / 2 ? t : per - t) * CALTROP_V / SUB : 0;
        if (s > far) s = far;
        x = d->x + (d->x1 > d->x ? s : d->x1 < d->x ? -s : 0), y = d->y + (d->y1 > d->y ? s : d->y1 < d->y ? -s : 0);
        f->dir = (int8_t)(d->x1 != d->x ? ((d->x1 > d->x) == (t < per / 2) ? 1 : -1) : hx < x ? -1 : 1);
        p = l->pool[fdiv(d->y - 4)][fdiv(d->x)];
        if (p) {
            int fl = floor_under(w, l, x, d->y - 8);
            if (y < w->water[p - 1] + 20) y = w->water[p - 1] + 20;
            if (y > fl) y = fl;
        }
        f->x = x * SUB, f->y = y * SUB;
        break;
    }
    case F_MOTH:                                                /* by day a pod that hangs there; by night it comes, slowly */
        if (f->st == 0) {
            if (w->night && abs(dx) < MOTH_NEAR && abs(hy - y) < MOTH_NEAR) { f->st = 1, f->t = 30; world_event(w, EV_SWOOP, x, y, 1); }
            break;
        }
        if (f->st == 1) { if (!--f->t) f->st = 2; break; }
        {
            int tx = w->night ? hx : d->x, ty = w->night ? hy - 2 : d->y, vx, vy;
            vx = toward(f->vx, tx > x + 4 ? MOTH_V : tx < x - 4 ? -MOTH_V : 0, 7);
            vy = toward(f->vy, ty > y + 3 ? MOTH_V * 3 / 4 : ty < y - 3 ? -MOTH_V * 3 / 4 : 0, 7);
            if (w->night && world_solid(w, l, PX(f->x + vx) - 5, y - 14, 10, 12)) vx = 0;
            if (w->night && world_solid(w, l, x - 5, PX(f->y + vy) - 14, 10, 12)) vy = 0;
            f->vx = (int16_t)vx, f->vy = (int16_t)vy;
            f->x += vx * (w->night ? 1 : 2), f->y += vy * (w->night ? 1 : 2);
            f->dir = (int8_t)(vx > 0 ? 1 : -1);
            if (!w->night && abs(x - d->x) < 6 && abs(y - d->y) < 6) *f = (foe){d->x * SUB, d->y * SUB, 0, 0, 1, 0, 0, -1, 0};
        }
        break;
    case F_CONE:
        switch (f->st) {
        case 0:
            f->dir = (int8_t)(dx < 0 ? -1 : 1);
            if (h->ground && abs(dx) < CONE_SEES && abs(hy - y) < 20 && !h->dead_t && f->clock > 20) f->st = 1, f->t = 0;
            break;
        case 1:
            if (++f->t >= CONE_TUCK) { f->st = 2, f->t = 0, f->vx = 0; world_event(w, EV_SLIDE, x, y, 0); }
            break;
        case 2: {                                               /* until a wall, an edge or green ground stops it */
            int v = abs(f->vx) + 26, nx = x + f->dir * 9, cx = fdiv(nx), cy = fdiv(y);
            if (v > CONE_V) v = CONE_V;
            f->vx = (int16_t)(f->dir * v);
            int stop = world_solid(w, l, nx - 1, y - 10, 2, 8) || !foe_floor(l, nx, y) || at_peace(l, x, y, f->dir);
            if (l->frost && cy < l->h && cx >= 0 && cx < l->w && l->top[cy][cx] && BIT(w->thaw, l->top[cy][cx] - 1)) stop = 1;
            if (!l->frost && ++f->t > 40) stop = 1;
            if (stop) { f->st = 3, f->t = 0; world_event(w, EV_BONK, x, y - 8, 1); }
            else f->x += f->vx;
            break;
        }
        default: if (++f->t >= CONE_DIZZY) f->st = 0, f->clock = 0; break;
        }
        break;
    case F_ICICLE:                                              /* y: its point's height, 24 px under the ceiling */
        if (f->st == 0) {
            if (f->clock > 24 && abs(dx) < DRIP_NEAR && hy > y && hy < y + 11 * CELL && !h->dead_t) f->st = 1, f->t = 0;
        } else if (f->st == 1) {
            if (++f->t >= DRIP_T) f->st = 2, f->vy = 0;
        } else if (f->st == 2) {
            f->vy = (int16_t)(f->vy + 52 > 1100 ? 1100 : f->vy + 52);
            f->y += f->vy;
            y = PX(f->y);
            if (world_blocks(w, l, fdiv(x), fdiv(y)) || y > l->h * CELL + 30) { f->st = 3, f->clock = 0; world_event(w, EV_SHARD, x, y, 0); }
        } else if (f->clock >= DRIP_BACK) {
            *f = (foe){d->x * SUB, d->y * SUB, 0, 0, 1, 0, 0, -1, 0};
        }
        break;
    case F_DIVER:                                               /* f->vx, f->vy: how far to the side, how deep it swoops */
        switch (f->st) {
        case 0:
            f->x = d->x * SUB, f->y = (d->y + (w->t / 16 & 1)) * SUB;
            f->dir = (int8_t)(dx < 0 ? -1 : 1);
            if (abs(dx) < DIVE_NEAR && hy > d->y + 8 && hy < d->y + 150 && f->clock > 40 && !h->dead_t && sees(l, d->x, d->y, PX(h->x) + HERO_W / 2, hy - 8)) f->st = 1, f->t = 0;
            break;
        case 1:
            if (++f->t >= DIVE_T) {
                f->st = 2, f->t = 0, f->vx = (int16_t)(dx > 90 ? 90 : dx < -90 ? -90 : abs(dx) < 24 ? f->dir * 24 : dx), f->vy = (int16_t)(hy - d->y);
                world_event(w, EV_SWOOP, x, y, 0);
            }
            break;
        case 2: {                                               /* a bow through where the tapir was, up again on the far side */
            int t = ++f->t;
            f->x = (d->x + 2 * f->vx * t / DIVE_LONG) * SUB;
            f->y = (d->y + 4 * f->vy * t / DIVE_LONG * (DIVE_LONG - t) / DIVE_LONG) * SUB;
            f->dir = (int8_t)(f->vx < 0 ? -1 : 1);
            if (t >= DIVE_LONG) f->st = 3, f->t = 0;
            break;
        }
        default:                                                /* ... and back to its place */
            f->t++;
            f->dir = (int8_t)(f->vx < 0 ? 1 : -1);
            f->x = (d->x + 2 * f->vx * (100 - f->t) / 100) * SUB;
            if (f->t >= 100) f->st = 0, f->clock = 0;
            break;
        }
        break;
    default: break;
    }
}

static void foe_step(world *w, const level *l, int i)
{
    foe *f = &w->f[i];
    const foe_def *d = &l->foe[i];
    int hx = PX(w->h.x) + HERO_W / 2;
    if (f->live == 2) {
        if (f->t) f->t--;
        if (d->type == F_WHIRLY && ++f->clock >= WHIRLY_BACK) *f = (foe){d->x * SUB, d->y * SUB, 0, 0, 1, 0, 0, -1, 0};
        if (d->type != F_WHIRLY) return;
    }
    if (!f->live) {
        if (abs(PX(f->x) - hx) > FOE_NEAR) return;
        f->live = 1;
        f->dir = (int8_t)(hx < PX(f->x) ? -1 : 1);
    }
    f->clock++;
    if (d->type > F_PITCHER) { foe_step2(w, l, i); return; }
    if (asleep(w, d->type) && !(d->type == F_HOPPER && f->st)) return;
    int x = PX(f->x), y = PX(f->y);
    switch (d->type) {
    case F_BURR:
    case F_THISTLE:
        if (world_solid(w, l, x + f->dir * 9 - 1, y - 10, 2, 8) || !foe_floor(l, x + f->dir * 7, y) || at_peace(l, x, y, f->dir)) f->dir = (int8_t)-f->dir;
        else f->x += f->dir * (d->type == F_BURR ? BURR_V : THISTLE_V);
        break;
    case F_HOPPER:
        if (!f->st) {
            if (++f->t < HOP_WAIT) break;
            int far = 2 * HOP_VY / GRAV_HELD * HOP_VX / SUB;
            f->t = 0;
            if (world_solid(w, l, x + (f->dir > 0 ? 0 : -far - 8), y - 12, far + 8, 10) || !foe_floor(l, x + f->dir * far, y)) {
                f->dir = (int8_t)-f->dir;
                f->t = HOP_WAIT / 2;
                break;
            }
            f->st = 1;
            f->vx = (int16_t)(f->dir * HOP_VX), f->vy = -HOP_VY;
        } else {
            f->x += f->vx, f->y += f->vy;
            f->vy = (int16_t)(f->vy + GRAV_HELD);
            if (f->vy > 0 && PX(f->y) >= d->y) f->y = d->y * SUB, f->st = 0, f->t = 0;
        }
        break;
    case F_WHIRLY: {
        int t = (w->t + d->x) & 255, u = (w->t + d->x) & 63;
        f->x = (d->x + (t < 128 ? t : 256 - t) / 2 - 32) * SUB;
        f->dir = (int8_t)(t < 128 ? 1 : -1);
        f->y = (d->y - 2 + (u < 32 ? u : 64 - u) / 4 - 4) * SUB;
        break;
    }
    case F_PITCHER:
        f->t = (uint8_t)(f->clock % PITCH_T);
        if (f->t < PITCH_LEAN) f->dir = (int8_t)(hx < x ? -1 : 1);
        if (f->t == PITCH_SPIT && abs(hx - x) < 280) spit(w, x + f->dir * 4, y - 15, f->dir);
        break;
    default: break;
    }
}

static void foe_size(int type, int *wd, int *ht)
{
    static const uint8_t s[F_COUNT][2] = {{14, 13}, {14, 14}, {14, 15}, {18, 12}, {14, 17}, {16, 14}, {16, 16}, {16, 14}, {14, 15}, {8, 20}, {16, 13}};
    *wd = s[type][0], *ht = s[type][1];
}

static void foe_touch(world *w, const level *l, int i, int in)
{
    foe *f = &w->f[i];
    hero *h = &w->h;
    int wd, ht, type = l->foe[i].type;
    if (f->live != 1 || h->dead_t || w->goal_t) return;
    foe_size(type, &wd, &ht);
    int fx = PX(f->x) - wd / 2, fy = PX(f->y) - ht, x = PX(h->x), y = PX(h->y);
    if (type == F_WHIRLY && f->clock < 24 && w->t > 60) return;                 /* it has just flown in */
    if (type == F_ICICLE && f->st != 2) return;                                 /* it hurts only as it falls */
    if (x + HERO_W <= fx || x >= fx + wd || y + HERO_H <= fy || y >= fy + ht) return;
    if (type != F_THISTLE && type != F_CALTROP && type != F_ICICLE && !h->ground && h->vy > 0 && y + HERO_H - fy <= STOMP_DEPTH + (h->vy >> 9)) {
        h->vy = in & IN_JUMP ? -STOMP_HIGH : -STOMP_V;
        h->rising = 0;                                          /* its height is set: letting go changes nothing */
        h->air_t = 0;
        if (h->combo < 9) h->combo++;
        world_event(w, EV_STOMP, x + HERO_W / 2, y + HERO_H, h->combo);
        foe_pop(w, l, i, h->combo);
        return;
    }
    if (y + HERO_H - fy < 3) return;                            /* a graze */
    if (asleep(w, type) || (type == F_MOTH && f->st < 2) || (type == F_CONE && f->st == 3)) return;      /* harmless: asleep, a pod, dizzy */
    hero_hurt(w, PX(f->x));
}

/* ---- drops of water and spat seeds ------------------------------------------------------------------------------------------------------------- */
static void shots_step(world *w, const level *l)
{
    hero *h = &w->h;
    for (int k = 0; k < MAX_SHOTS; k++) {
        shot *s = &w->shots[k];
        if (!s->t) continue;
        s->t--;
        s->x += s->vx, s->y += s->vy, s->vy = (int16_t)(s->vy + SHOT_GRAV);
        int x = PX(s->x), y = PX(s->y), cx = fdiv(x), cy = fdiv(y), c = world_cell(l, cx, cy);
        int end = !s->t;
        if (world_blocks(w, l, cx, cy)) end = 1;
        if ((c == C_THORN_U || c == C_THORN_D) && thorn_live(w, l, cx, cy)) {   /* thorns drink, and flower: the whole bush */
            int a = cx, b = cx;
            while (world_cell(l, a - 1, cy) == c) a--;
            while (world_cell(l, b + 1, cy) == c) b++;
            for (; a <= b; a++) {
                SET(w->thorn_wet, l->index[cy][a]);
                world_event(w, EV_THORN_BLOOM, a * CELL + 8, cy * CELL + 8, 0);
            }
            end = 1;
        }
        for (int i = 0; i < l->nfoes && !end; i++) {
            int wd, ht;
            foe_size(l->foe[i].type, &wd, &ht);
            if (w->f[i].live != 1 || l->foe[i].type == F_ICICLE || abs(x - PX(w->f[i].x)) > wd / 2 + 4 || y < PX(w->f[i].y) - ht - 4 || y > PX(w->f[i].y) + 2) continue;
            foe_pop(w, l, i, 1);
            end = 1;
        }
        if (end) {
            world_event(w, EV_SPLASH, x, y, 0);
            s->t = 0;
        }
    }
    for (int k = 0; k < MAX_PELLETS; k++) {
        shot *s = &w->pellets[k];
        if (!s->t) continue;
        s->t--;
        s->x += s->vx, s->y += s->vy, s->vy = (int16_t)(s->vy + PELLET_GRAV);
        int x = PX(s->x), y = PX(s->y), hx = PX(h->x), hy = PX(h->y);
        if (world_blocks(w, l, fdiv(x), fdiv(y)) || y > l->h * CELL) { s->t = 0; world_event(w, EV_SPLASH, x, y, 1); continue; }
        if (!h->dead_t && x > hx - 3 && x < hx + HERO_W + 3 && y > hy - 2 && y < hy + HERO_H + 2) {
            s->t = 0;
            hero_hurt(w, x - s->vx / 16);
        }
    }
}

/* ---- what the tapir touches ------------------------------------------------------------------------------------------------------------------------ */
static void gather(world *w, int n)
{
    hero *h = &w->h;
    w->drops = (uint16_t)(w->drops + n);
    h->can = (uint8_t)(h->can + n > CAN_FULL ? CAN_FULL : h->can + n);
}

static int near(const hero *h, spot s, int wd, int ht)          /* a thing's box: wd wide in the middle, ht up from its feet */
{
    int x = PX(h->x), y = PX(h->y);
    return x + HERO_W > s.x - wd / 2 && x < s.x + wd / 2 && y + HERO_H > s.y - ht && y < s.y;
}

static void touch_things(world *w, const level *l)
{
    hero *h = &w->h;
    int hx = PX(h->x) + HERO_W / 2;
    for (int i = 0; i < l->ndrops; i++) {
        if (BIT(w->drop_got, i) || abs(l->drop[i].x - hx) > 16 || !near(h, l->drop[i], 18, 17)) continue;
        SET(w->drop_got, i);
        gather(w, 1);
        world_event(w, EV_DROP, l->drop[i].x, l->drop[i].y - 8, 0);
    }
    for (int i = 0; i < l->ngourds; i++)
        if (!(w->gourd_got >> i & 1) && near(h, l->gourd[i], 16, 16)) {
            w->gourd_got = (uint16_t)(w->gourd_got | 1 << i);
            gather(w, 5);
            world_event(w, EV_GOURD, l->gourd[i].x, l->gourd[i].y - 8, 0);
        }
    for (int i = 0; i < CALVES; i++)
        if (l->calf_set[i] && !(w->calf_got >> i & 1) && near(h, l->calf[i], 16, 14)) {
            w->calf_got = (uint8_t)(w->calf_got | 1 << i);
            world_event(w, EV_CALF, l->calf[i].x, l->calf[i].y - 8, i);
        }
    for (int i = 0; i < l->npods; i++) {
        if (w->pod_t[i]) { w->pod_t[i]--; continue; }
        /* it jumps up to a tapir without a seed, even one that leaps over it */
        if (h->seed == l->pod_type[i] || !near(h, l->pod[i], h->seed ? 16 : 20, h->seed ? 24 : 84)) continue;
        h->seed = l->pod_type[i];
        w->pod_t[i] = POD_BACK;
        world_event(w, EV_SEED, l->pod[i].x, l->pod[i].y - 16, h->seed);
    }
    for (int i = 0; i < l->nsprings; i++) {                     /* the stopper: stepped on, the basin fills; stepped on again, it drains */
        int on = h->ground && near(h, l->spring[i], 22, 12);
        if (w->spring_t[i]) w->spring_t[i]--;
        if (on && !(w->spring_on >> i & 1) && !w->spring_t[i] && (!l->boss || boss_spring(w, l, i))) {
            w->filled ^= (uint8_t)(1 << l->spring_pool[i]);
            w->spring_t[i] = SPRING_T;
            world_event(w, EV_SPRING, l->spring[i].x, l->spring[i].y, w->filled >> l->spring_pool[i] & 1);
        }
        w->spring_on = (uint8_t)((w->spring_on & ~(1 << i)) | on << i);
    }
    if (w->bell_t) w->bell_t--;
    for (int i = 0; i < l->nbells; i++) {                       /* a bell: day turns into night, night into day */
        int on = near(h, l->bell[i], 20, 18);
        if (on && !(w->bell_on >> i & 1) && !w->bell_t && !(l->boss == 3 && w->b.st == B_HIT)) {      /* (old Moonseed, hit, holds the day) */
            w->night ^= 1;
            w->bell_t = BELL_T;
            world_event(w, EV_BELL, l->bell[i].x, l->bell[i].y - 10, w->night);
        }
        w->bell_on = (uint16_t)((w->bell_on & ~(1 << i)) | on << i);
    }
    for (int i = 0; i < l->npowers; i++) {
        if (w->power_t[i]) { w->power_t[i]--; continue; }
        if (h->power == l->power_type[i] || !near(h, l->power[i], 16, 22)) continue;
        h->power = l->power_type[i];
        w->power_t[i] = POWER_BACK;
        world_event(w, EV_POWER, l->power[i].x, l->power[i].y - 12, h->power);
    }
    for (int i = 0; i < l->nchecks; i++)
        if (!(w->check_seen >> i & 1) && hx > l->check[i].x - 6 && near(h, l->check[i], 24, LV_H * CELL) && sees(l, hx, PX(h->y) + 4, hx, l->check[i].y - 12)) {     /* leapt over, however high, it counts too */
            w->check_seen = (uint8_t)(w->check_seen | 1 << i);
            if (i + 1 > w->check) w->check = (uint8_t)(i + 1);
            world_event(w, EV_CHECK, l->check[i].x, l->check[i].y, i);
        }
    /* thorns */
    int x = PX(h->x), y = PX(h->y);
    for (int cy = fdiv(y); cy <= fdiv(y + HERO_H - 1); cy++)
        for (int cx = fdiv(x); cx <= fdiv(x + HERO_W - 1); cx++) {
            int c = world_cell(l, cx, cy);
            if ((c != C_THORN_U && c != C_THORN_D) || !thorn_live(w, l, cx, cy)) continue;
            int ty = cy * CELL + (c == C_THORN_U ? 6 : 0);
            if (x + HERO_W > cx * CELL + 3 && x < cx * CELL + 13 && y + HERO_H > ty && y < ty + 10) hero_hurt(w, h->face > 0 ? x + 99 : x - 99);
        }
    if (l->has_goal && h->ground && !w->goal_t && hx > l->goal.x - 14 && near(h, l->goal, 400, 40)) {
        w->goal_t = 1;
        world_event(w, EV_GOAL, l->goal.x, l->goal.y, 0);
    }
}

/* frost: the cell the tapir has passed is green, and holds; the one it stands on after a while */
static void thaw_step(world *w, const level *l)
{
    hero *h = &w->h;
    int cy = fdiv(PX(h->y) + HERO_H), mid = PX(h->x) + HERO_W / 2, cx = fdiv(mid), slip = 0, on = h->ground && !h->swim && cy >= 0 && cy < l->h;
    if (on && world_cell(l, cx, cy) == C_ICE) slip = 1;
    if (on && l->frost && cx >= 0 && cx < l->w && l->top[cy][cx] && !BIT(w->thaw, l->top[cy][cx] - 1)) {
        slip = 1;
        if (++h->on_t >= THAW_T) { SET(w->thaw, l->top[cy][cx] - 1); h->on_t = 0; world_event(w, EV_THAW, cx * CELL + 8, cy * CELL, 0); }
        int back = cx - h->face;                                /* what lies behind it */
        if (back >= 0 && back < l->w && l->top[cy][back] && !BIT(w->thaw, l->top[cy][back] - 1) && (h->vx > 60 || h->vx < -60) && (h->vx > 0) == (h->face > 0)) {
            SET(w->thaw, l->top[cy][back] - 1);
            h->on_t = 0;
            world_event(w, EV_THAW, back * CELL + 8, cy * CELL, 0);
        }
    }
    h->slip = (uint8_t)slip;
}

/* the dust: it waits until the tapir sets out, gathers speed, never falls far behind, ends at the haven */
static void dust_step(world *w, const level *l)
{
    hero *h = &w->h;
    spot s = w->check ? l->check[w->check - 1] : l->start;
    int v = l->climb ? l->climb : l->chase, up = l->climb > 0;
    int32_t at = up ? -(h->y + HERO_H * SUB) : h->x + HERO_W * SUB, d = up ? -w->dust : w->dust, end = up ? -l->haven * CELL * SUB : l->haven * CELL * SUB;
    if (!w->dust_t) {
        if (up ? PX(h->y) + HERO_H < s.y - 24 : PX(h->x) > s.x + 40) w->dust_t = 1, world_event(w, EV_DUST, PX(h->x), PX(h->y), 0);
        return;
    }
    if (w->dust_t < 59999) w->dust_t++;
    d += w->dust_t < 240 ? v * (60 + w->dust_t) / 300 : v;
    if (at - d > (up ? DUST_LEAD - 60 : DUST_LEAD) * SUB) d = at - (up ? DUST_LEAD - 60 : DUST_LEAD) * SUB;
    if (w->dust_t >= 60000) {                                   /* spent: it sinks back, and hurts no more */
        w->dust += (up ? 3 : -3) * SUB;
        return;
    }
    if (d >= end) d = end, w->dust_t = 60000;
    w->dust = up ? -d : d;
    if (at - 6 * SUB < d && !w->goal_t) die(w, 2);
}

/* ---- one frame ---------------------------------------------------------------------------------------------------------------------------------------- */
void world_step(world *w, const level *l, int in)
{
    hero *h = &w->h;
    w->nev = 0;
    if (w->done) return;
    w->t++;
    if (h->dead_t) {
        if (++h->dead_t > DIE_T) {
            h->held = (uint8_t)in;
            spawn(w, l);
            w->h.safe_t = 50;
            if (in & (IN_LEFT | IN_RIGHT)) w->h.wait_t = STILL_HELD;
            world_event(w, EV_RESPAWN, PX(h->x) + HERO_W / 2, PX(h->y) + HERO_H, 0);
        }
        return;
    }
    if (w->goal_t) {
        in = 0;
        if (++w->goal_t >= GOAL_T) w->done = 1;
    }
    if (h->safe_t) h->safe_t--;
    if (h->cool_t) h->cool_t--;
    /* the puffs, with whoever stands on one */
    int16_t ox = 0, oy = 0;
    int r = h->ride - 1;
    int lily = r >= 32;                                         /* ... or on a lily pad */
    if (lily) r -= 32, oy = w->lily_y[r];
    else if (r >= 0) ox = w->puff_x[r], oy = w->puff_y[r];
    puffs_at(w, l);
    water_step(w, l, 0);
    if (r >= 0) {
        int dx = lily ? 0 : w->puff_x[r] - ox, dy = (lily ? w->lily_y[r] : w->puff_y[r]) - oy;
        if (!world_solid(w, l, PX(h->x) + dx, PX(h->y) + dy, HERO_W, HERO_H)) h->x += dx * SUB, h->y += dy * SUB;
    }
    plants_step(w, l);
    for (int i = 0; i < l->ncrumble; i++) {
        int16_t *c = &w->crumble[i];
        if (*c > 0 && --*c == 0) *c = -CRUMBLE_BACK;
        else if (*c < -1) ++*c;
        else if (*c == -1) {                                    /* back; ice not while the tapir is where it stood */
            int bx = (l->crumble_cx[i][0] | l->crumble_cx[i][1] << 8) * CELL, by = l->crumble_cy[i] * CELL;
            if (world_cell(l, bx / CELL, by / CELL) != C_ICE || PX(h->x) + HERO_W <= bx || PX(h->x) >= bx + CELL || PX(h->y) + HERO_H <= by || PX(h->y) >= by + CELL) *c = 0;
        }
    }
    int raw = in, dirs = IN_LEFT | IN_RIGHT;
    if (h->wait_t) {                                            /* until it is lifted, turned, or a jump is pressed */
        if ((in & dirs) != (h->held & dirs) || (in & ~h->held & IN_JUMP)) h->wait_t = 0;
        else h->wait_t--, in &= ~dirs;
    }
    if (l->npools) {
        int wet = world_wet(w, l, PX(h->x) + HERO_W / 2, PX(h->y) + SWIM_AT) != 0;
        if (wet != h->swim && (wet || h->vy >= 0) && (h->vy > 300 || h->vy < -300)) world_event(w, EV_DIVE, PX(h->x) + HERO_W / 2, PX(h->y) + SWIM_AT, wet);
        h->swim = (uint8_t)wet;
    }
    {
        int cx = fdiv(PX(h->x) + HERO_W / 2);
        h->draft = world_cell(l, cx, fdiv(PX(h->y) + HERO_H - 2)) == C_DRAFT || world_cell(l, cx, fdiv(PX(h->y) + 2)) == C_DRAFT;
    }
    hero_move(w, l, in);
    thaw_step(w, l);
    if (l->boss && w->b.st != B_SLEEP) {                        /* the arena is shut behind the tapir */
        int32_t left = (l->w - ARENA_W + 1) * CELL * SUB;
        if (h->x < left) h->x = left, h->vx = h->vx < 0 ? 0 : h->vx;
    }
    if (h->power == POW_WATER && (in & ~h->held & IN_ACT) && !h->cool_t) {
        for (int k = 0; k < MAX_SHOTS; k++)
            if (!w->shots[k].t) {
                w->shots[k] = (shot){h->x + (h->face > 0 ? HERO_W + 2 : -2) * SUB, h->y + 5 * SUB, (int16_t)(h->face * SHOT_V + h->vx / 2), -60, SHOT_T};
                h->cool_t = SHOT_COOL;
                h->act_t = 12;
                world_event(w, EV_SHOT, PX(w->shots[k].x), PX(w->shots[k].y), 0);
                break;
            }
    }
    h->held = (uint8_t)raw;
    for (int i = 0; i < l->nfoes; i++) foe_step(w, l, i);
    if (l->boss) boss_step(w, l, in);
    for (int i = 0; i < l->nfoes; i++) foe_touch(w, l, i, in);
    shots_step(w, l);
    if (h->dead_t) return;
    touch_things(w, l);
    plant_here(w, l);
    if (h->can >= CAN_FULL && h->petals && h->petals < PETALS) {        /* the can waters the flower: a petal is back */
        if (++h->heal_t >= 40) {
            h->heal_t = h->can = 0;
            h->petals++;
            world_event(w, EV_HEAL, PX(h->x) + HERO_W / 2, PX(h->y), h->petals);
        }
    } else {
        h->heal_t = 0;
    }
    if (PX(h->y) > l->h * CELL + 8) die(w, 1);
    if (l->chase || l->climb) dust_step(w, l);
}

uint32_t world_hash(const world *w)
{
    uint32_t k = 2166136261u;
    const int32_t v[] = {w->h.x, w->h.y, w->h.vx, w->h.vy, w->h.petals | w->h.power << 4 | w->h.seed << 8 | w->h.can << 12, w->drops, w->deaths,
                         w->calf_got | w->check << 4, w->b.x, w->b.y, w->b.hp};
    for (unsigned i = 0; i < sizeof v / sizeof *v; i++) k = (k ^ (uint32_t)v[i]) * 16777619u;
    for (int i = 0; i < MAX_FOES; i++) k = (k ^ (uint32_t)(w->f[i].x + w->f[i].live)) * 16777619u;
    return k;
}
