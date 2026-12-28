/*
 * Gibbon Gongs: the rules. A level is a building of boxes with sleeping gongs in it. A gong wakes when something knocks
 * it: a fruit, a falling beam, the ground, the water. A fruit cuts the ropes it touches. All awake: the sun is up, the level is won; fewer fruits, more stars.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
 */
#include "game.h"
#include "levels.h"
#include <string.h>

/* density and friction Q8, bounce Q8, what breaks it (mass x speed, Q8; 0: nothing) */
static const struct { int16_t density, fric, bounce, breaks; } MAT[M_COUNT] = {
    {130, 150, 60, 0}, {230, 165, 20, 0}, {560, 180, 0, 0}, {250, 160, 0, 560}, {300, 150, 30, 0},
    {220, 14, 0, 0}, {420, 190, 10, 0}, {0, 180, 0, 0}};
static const struct { int16_t r, mass, bounce; } FRUIT[F_COUNT] = {{7, 700, 60}, {7, 480, 110}, {8, 600, 40}};

#define RING_V      (TT_VONE * 6 / 10)  /* a knock that would throw the gong at this speed wakes it */
#define FALL        (10 * TT_ONE)       /* one that falls so deep, or tips over, wakes, however softly */
#define BURST_R     64
#define BURST_J     (TT_VONE * 6)       /* mass x speed next to it */
#define CUT_R       36                  /* a burst cuts the ropes so near */
#define DIVE_V      (TT_VONE * 7)       /* a coconut tapped: down it goes */
#define HOP_V       (TT_VONE * 7 / 2)   /* a star fruit tapped as it falls: up again */
#define OUT_X0      (-90)
#define OUT_X1      420
#define SUNK_Y      (GROUND_Y + 28)     /* where the ground is water or cloud */

int tt_level_count(void) { return LEVELS; }
const tt_level *tt_level_get(int i) { return &LEVEL[i < 0 ? 0 : i >= LEVELS ? LEVELS - 1 : i]; }
int tt_fruit_radius(int f) { return FRUIT[f].r; }
int tt_solid(int place) { return place != PL_HARBOUR && place != PL_SKY; }

static uint32_t rnd(tt_world *w) { uint32_t s = w->rnd; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return w->rnd = s; }

static void fx(tt_world *w, int kind, int look, int life, int32_t x, int32_t y, int32_t vx, int32_t vy)
{
    int k = 0;
    for (int i = 0; i < FX; i++) {
        if (w->fx[i].kind == FX_NONE) { k = i; break; }
        if (w->fx[i].life - w->fx[i].t < w->fx[k].life - w->fx[k].t) k = i;
    }
    w->fx[k] = (tt_fx){(uint8_t)kind, (uint8_t)look, 0, (uint8_t)life, x, y, vx, vy};
}

/* ---- the aim ------------------------------------------------------------------------------------------------------------ */
void tt_launch_speed(int ang, int pow, int32_t *vx, int32_t *vy)
{
    int32_t v = TT_VONE * 2 + (int32_t)((int64_t)(TT_VONE * 5 + TT_VONE / 2) * pow / 100);              /* 2 .. 7.5 px a frame */
    uint32_t a = (uint32_t)((int64_t)ang * 4294967296ll / 1440);
    *vx = (int32_t)(((int64_t)v * tt_cos(a)) >> 14);
    *vy = -(int32_t)(((int64_t)v * tt_sin(a)) >> 14);
}

int tt_aim_of(int dx, int dy, int *ang, int *pow)
{
    int32_t d2 = dx * dx + dy * dy, d = 0;
    while ((d + 1) * (d + 1) <= d2) d++;
    if (d < PULL_DEAD) return 0;
    int p = (d - PULL_DEAD) * 100 / (PULL_FULL - PULL_DEAD), best = ANG_MIN;
    int64_t most = INT64_MIN;
    *pow = p > 100 ? 100 : p < 1 ? 1 : p;
    int last = ANG_MIN;
    for (int a = ANG_MIN; a <= ANG_MAX; a++) {                  /* the throw goes the other way than the pull */
        uint32_t u = (uint32_t)((int64_t)a * 4294967296ll / 1440);
        int64_t v = (int64_t)-dx * tt_cos(u) + (int64_t)dy * tt_sin(u);
        if (v > most) most = v, best = a;
        if (v == most) last = a;
    }
    *ang = (best + last) / 2;
    return 1;
}

/* ---- the level ---------------------------------------------------------------------------------------------------------------- */
int tt_stars_now(const tt_world *w)
{
    int s = 3 - (w->used - tt_level_get(w->level)->par);
    return s > 3 ? 3 : s < 1 ? 1 : s;
}

void tt_world_init(tt_world *w, int level)
{
    const tt_level *l = tt_level_get(level);
    memset(w, 0, sizeof *w);
    w->level = level;
    w->ball = -1, w->tap_dot = -1;
    w->ang = ANG_START, w->pow = POW_START;
    w->rnd = 0x9e3779b9u + (uint32_t)level;
    for (int i = 0; i < GONGS; i++) w->gong[i] = -1, w->ring_t[i] = 9999;
    tt_phys_init(&w->P, GRAVITY);
    int g = tt_add_box(&w->P, 160 * TT_ONE, (GROUND_Y + (tt_solid(l->place) ? 32 : 900)) * TT_ONE, 0, 1200, 64, 0);
    w->P.b[g].kind = M_LAND, w->P.b[g].mark = 1, w->P.b[g].fric = 180;
    for (int i = 0; i < l->nl; i++) {
        const tt_land *d = &l->land[i];
        g = tt_add_box(&w->P, (d->x0 + d->x1) * (TT_ONE / 2), (GROUND_Y - d->top) * TT_ONE + d->h * (TT_ONE / 2), 0, d->x1 - d->x0, d->h, 0);
        w->P.b[g].kind = M_LAND, w->P.b[g].mark = 1, w->P.b[g].fric = 180;
    }
    w->first = w->P.n;
    for (int i = 0; i < l->n; i++) {
        const tt_item *it = &l->it[i];
        int32_t x = it->x * TT_ONE, y = (GROUND_Y - it->y) * TT_ONE - it->h * (TT_ONE / 2);
        int k = it->m == M_BOULDER ? tt_add_ball(&w->P, x, y, it->w / 2, MAT[M_BOULDER].density * it->w * it->w / 326)
                : tt_add_box(&w->P, x, y, (uint32_t)(it->a * (int32_t)(4294967296ll / 360)), it->w, it->h, MAT[it->m].density);
        if (k < 0) break;
        tt_body *b = &w->P.b[k];
        b->kind = it->m, b->fric = MAT[it->m].fric, b->bounce = MAT[it->m].bounce, b->look = (uint8_t)(i * 7);
        if (it->hinge) tt_hinge(&w->P, k);
        if (it->m == M_GONG && w->gongs < GONGS) w->gong[w->gongs++] = (int16_t)k;
    }
    for (int i = 0; i < l->nt; i++) {
        const tt_tie *r = &l->tie[i];
        tt_add_rope(&w->P, r->a == SKY ? 0 : w->first + r->a, r->ax * TT_ONE, r->ay * TT_ONE, w->first + r->b, r->bx * TT_ONE, r->by * TT_ONE);
    }
    for (int i = 0; i < 180 && tt_awake(&w->P); i++) tt_step(&w->P);    /* it settles before anyone sees it */
    for (int i = 0; i < w->gongs; i++) w->gong_y[i] = w->P.b[w->gong[i]].y;
}

/* ---- in flight ------------------------------------------------------------------------------------------------------------------- */
static void ring(tt_world *w, int g)
{
    if (w->rung >> g & 1) return;
    w->rung |= 1 << g;
    w->ring_t[g] = 0;
    w->last_ring = g;
    w->ev |= EV_RING;
    if (w->gong[g] >= 0) {
        const tt_body *b = &w->P.b[w->gong[g]];
        w->ev_x = b->x / TT_ONE;
        fx(w, FX_WAVE, 0, 32, b->x / 256, b->y / 256, 0, 0);
    }
}

static void break_clay(tt_world *w, int i)
{
    const tt_body b = w->P.b[i];
    int n = b.hw * b.hh / 24 + 2;
    for (int k = 0; k < n && k < 7; k++) {
        int32_t u = (int32_t)(rnd(w) % (uint32_t)(2 * b.hw)) - b.hw, v = (int32_t)(rnd(w) % (uint32_t)(2 * b.hh)) - b.hh;
        int32_t px = (b.cs * u - b.sn * v) / 64, py = (b.sn * u + b.cs * v) / 64;
        fx(w, FX_SHARD, k & 3, 50 + k * 3, b.x / 256 + px, b.y / 256 + py, b.vx / 4096 + u * 12, b.vy / 4096 - 260 - (int32_t)(rnd(w) % 200));
    }
    tt_remove(&w->P, i);
    w->broken++;
    w->ev |= EV_BREAK;
    w->ev_x = b.x / TT_ONE;
}

static void snap(tt_world *w, int i, int32_t x, int32_t y)       /* the rope i, there (Q16) */
{
    for (int k = 0; k < 3; k++) fx(w, FX_LEAF, 1, 26, x / 256, y / 256, (k - 1) * 200, -150);
    w->ev |= EV_SNAP;
    w->ev_x = x / TT_ONE;
    tt_cut(&w->P, i);
}

/* does the rope i come nearer than r px to a place? at: where on it (Q16) */
static int rope_near(const tt_world *w, int i, int32_t x, int32_t y, int r, int32_t at[2])
{
    int32_t e[4], far = (r + 1) * TT_ONE;
    tt_rope_ends(&w->P, i, e);
    if ((x < e[0] - far && x < e[2] - far) || (x > e[0] + far && x > e[2] + far) || (y < e[1] - far && y < e[3] - far) ||
        (y > e[1] + far && y > e[3] + far)) return 0;
    int64_t dx = (e[2] - e[0]) / 4096, dy = (e[3] - e[1]) / 4096, px = (x - e[0]) / 4096, py = (y - e[1]) / 4096;       /* Q4 */
    int64_t l2 = dx * dx + dy * dy, on = px * dx + py * dy;
    on = on < 0 || !l2 ? 0 : on > l2 ? l2 : on;
    int64_t qx = l2 ? dx * on / l2 : 0, qy = l2 ? dy * on / l2 : 0;
    at[0] = e[0] + (int32_t)qx * 4096, at[1] = e[1] + (int32_t)qy * 4096;
    return (px - qx) * (px - qx) + (py - qy) * (py - qy) <= (int64_t)r * r * 256;
}

/* every rope that comes nearer than r px to a place */
static void cut_near(tt_world *w, int32_t x, int32_t y, int r)
{
    int32_t at[2];
    for (int i = w->P.nr - 1; i >= 0; i--)
        if (rope_near(w, i, x, y, r, at)) snap(w, i, at[0], at[1]);
}

/* how hard a burst at x, y pushes this body (mass x speed), -1: out of its reach; d: how far it is, px */
static int32_t burst_push(const tt_body *b, int32_t x, int32_t y, int32_t *d)
{
    int32_t dx = (b->x - x) / 4096, dy = (b->y - y) / 4096, d2 = (dx * dx + dy * dy) / 256, n = 1;                /* Q4 */
    while ((n + 1) * (n + 1) <= d2) n++;
    int32_t gap = n - (b->hw < b->hh ? b->hw : b->hh);
    *d = n;
    return gap > BURST_R ? -1 : BURST_J / BURST_R * (BURST_R - (gap < 0 ? 0 : gap));
}

static void burst(tt_world *w)
{
    const tt_body at = w->P.b[w->ball];
    tt_remove(&w->P, w->ball);
    w->ball = -1;
    w->ev |= EV_BURST;
    fx(w, FX_BURST, 0, 24, at.x / 256, at.y / 256, 0, 0);
    for (int i = 0; i < 6; i++) fx(w, FX_LEAF, i & 1, 40, at.x / 256, at.y / 256, (tt_cos(TT_DEG(60) * (uint32_t)i) * 3) / 64, (tt_sin(TT_DEG(60) * (uint32_t)i) * 3) / 64 - 200);
    cut_near(w, at.x, at.y, CUT_R);
    for (int i = 0; i < w->P.n; i++) {
        tt_body *b = &w->P.b[i];
        if (b->shape == TT_NONE || b->fixed) continue;
        int32_t dx = (b->x - at.x) / 4096, dy = (b->y - at.y) / 4096, d, j = burst_push(b, at.x, at.y, &d);      /* Q4 */
        if (b->hinged) {                                        /* the push on the place of it that is nearest */
            int32_t along = -(dx * b->cs + dy * b->sn) / 16384, up = (dx * b->sn - dy * b->cs) / 16384, hw = b->hw * 16;
            along = along < -hw ? -hw : along > hw ? hw : along;
            int32_t far = up < 0 ? -up : up;                    /* Q4 */
            if (far < BURST_R * 16) tt_push(&w->P, i, 0, 0, (int32_t)((int64_t)(up > 0 ? -along : along) * (BURST_R * 16 - far) * b->ii / 1200));
            continue;
        }
        if (j < 0) continue;
        int32_t v = (int32_t)(((int64_t)j * b->im) >> 20);
        if (v > TT_VONE * 5) v = TT_VONE * 5;
        tt_push(&w->P, i, v / (16 * d) * dx, v / (16 * d) * dy - v / 4, dx > 0 ? v * 4 : -v * 4);
        for (int g = 0; g < w->gongs; g++)
            if (w->gong[g] == i && v > RING_V) ring(w, g);
        if (MAT[b->kind].breaks && (j >> 12) > MAT[b->kind].breaks) break_clay(w, i);
    }
}

static void ability(tt_world *w)
{
    tt_body *b = &w->P.b[w->ball];
    w->tapped = 1;
    w->tap_dot = w->nt - 1;
    w->ev_x = b->x / TT_ONE;
    tt_wake(&w->P, w->ball);
    switch (w->fruit) {
    case F_COCO:                                                /* it drops like a stone, twice as heavy */
        b->vx /= 6, b->vy = DIVE_V, b->im = b->im / 2, b->ii = b->ii / 2;
        w->ev |= EV_DIVE;
        break;
    case F_STAR:                                                /* it hops once more */
        b->vy = b->vy < 0 ? b->vy - TT_VONE * 3 : -HOP_V;
        b->vx += b->vx / 4;
        w->ev |= EV_HOP;
        for (int i = 0; i < 4; i++) fx(w, FX_LEAF, 2, 24, b->x / 256, b->y / 256, (i - 2) * 160 + 80, 260);
        break;
    default:
        burst(w);
        break;
    }
}

/* is a fruit at x, y (its edge aside) in this body? */
static int inside(const tt_body *b, int32_t x, int32_t y, int r)
{
    int dx = (x - b->x) / 4096, dy = (y - b->y) / 4096, far = (b->hw + b->hh + r) * 16;                 /* Q4 */
    if (dx > far || dx < -far || dy > far || dy < -far) return 0;
    if (b->shape == TT_BALL) return dx * dx + dy * dy < (b->hw + r) * (b->hw + r) * 256;
    int u = (dx * b->cs + dy * b->sn) / 16384, v = (dy * b->cs - dx * b->sn) / 16384;
    return u < (b->hw + r) * 16 && u > -(b->hw + r) * 16 && v < (b->hh + r) * 16 && v > -(b->hh + r) * 16;
}

/* does a fruit at x, y with this speed come down on a sleeping gong? sure: nothing may be in its way. Not sure: also where a wall may
 * stop it, or if it cuts a rope (who knows what falls then) */
static int comes_down(const tt_world *w, int32_t x, int32_t y, int32_t vx, int32_t vy, int sure)
{
    int r = tt_fruit_radius(w->fruit) + (sure ? -4 : 2);            /* (well on it, not a graze) */
    int32_t at[2];
    for (int i = 0; i < 150 && y < GROUND_Y * TT_ONE; i++) {
        vy += GRAVITY;
        x += vx / 16, y += vy / 16;
        for (int g = 0; g < w->gongs; g++) {
            if (w->gong[g] < 0) continue;
            if (!(w->rung >> g & 1) && inside(&w->P.b[w->gong[g]], x, y, r)) return 1;
            if (w->rung >> g & 1 && sure && inside(&w->P.b[w->gong[g]], x, y, r + 3)) return 0;
        }
        for (int k = 0; k < w->P.nr; k++)
            if (rope_near(w, k, x, y, 12, at)) return !sure;
        for (int k = 0; sure && k < w->P.n; k++)
            if (k != w->ball && w->P.b[k].shape != TT_NONE && w->P.b[k].kind != M_GONG && inside(&w->P.b[k], x, y, r + 3)) return 0;
    }
    return 0;
}

/* The moment to show what a tap does: it wakes a gong now that this throw would miss. Better no hand than a wrong one: nothing
 * may be in the way. */
int tt_tap_helps(const tt_world *w)
{
    if (w->phase != PH_FLY || w->ball < 0 || w->pt <= 2 || w->tapped || w->touched) return 0;
    const tt_body *b = &w->P.b[w->ball];
    int helps = 0;
    if (w->fruit == F_DURIAN) {
        for (int g = 0; g < w->gongs; g++)
            if (!(w->rung >> g & 1) && w->gong[g] >= 0) {
                int32_t d, j = burst_push(&w->P.b[w->gong[g]], b->x, b->y, &d);
                helps |= j > 0 && !w->P.b[w->gong[g]].hinged && (((int64_t)j * w->P.b[w->gong[g]].im) >> 20) > RING_V;
            }
    } else if (w->fruit == F_STAR) {
        helps = b->vy > 0 && comes_down(w, b->x, b->y, b->vx + b->vx / 4, -HOP_V, 1);
    } else {
        helps = comes_down(w, b->x, b->y, b->vx / 6, DIVE_V, 1);
    }
    return helps && !comes_down(w, b->x, b->y, b->vx, b->vy, 0);
}

static void throw_it(tt_world *w)
{
    const tt_level *l = tt_level_get(w->level);
    int32_t vx, vy;
    w->fruit = l->fruits[w->used];
    w->ball = tt_add_ball(&w->P, HAND_X * TT_ONE, HAND_Y * TT_ONE, FRUIT[w->fruit].r, FRUIT[w->fruit].mass);
    if (w->ball < 0) return;                                    /* (cannot be: the levels leave room, tests) */
    tt_launch_speed(w->ang, w->pow, &vx, &vy);
    tt_body *b = &w->P.b[w->ball];
    b->vx = vx, b->vy = vy, b->w = TT_WONE / 12, b->bounce = FRUIT[w->fruit].bounce, b->kind = M_FRUIT;
    w->used++;
    w->tapped = w->touched = w->touch_t = 0;
    w->nt = 0, w->tap_dot = -1;
    w->ev |= EV_THROW;
    if (w->used > l->par && w->used <= l->par + 2) w->ev |= EV_STAR;
}

static void knocks(tt_world *w)
{
    int32_t hard = 0;
    int at = 0;
    for (int i = 0; i < w->P.n; i++) {
        const tt_body *b = &w->P.b[i];
        if (b->shape == TT_NONE || b->fixed || !b->knock) continue;
        int32_t v = (int32_t)(((int64_t)b->knock * b->im) >> 20);
        if (b->knock > hard && v > TT_VONE / 2) hard = b->knock, at = i;
        if (i == w->ball && !w->touched) {
            w->touched = 1, w->touch_t = 0;
            for (int k = 0; k < 3; k++) fx(w, FX_DUST, 0, 18 + k * 4, b->x / 256, b->y / 256, (k - 1) * 120, -60);
        }
        if (b->kind == M_GONG && v > RING_V)
            for (int g = 0; g < w->gongs; g++) if (w->gong[g] == i) ring(w, g);
    }
    for (int i = 0; i < w->P.n; i++) {
        const tt_body *b = &w->P.b[i];
        if (b->shape == TT_BOX && b->kind < M_COUNT && MAT[b->kind].breaks && (b->knock >> 12) > MAT[b->kind].breaks) break_clay(w, i);
    }
    for (int g = 0; g < w->gongs; g++) {
        const tt_body *b = &w->P.b[w->gong[g] < 0 ? 0 : w->gong[g]];
        if (w->gong[g] >= 0 && (b->y > w->gong_y[g] + FALL || (b->a > TT_DEG(50) && b->a < TT_DEG(310)))) ring(w, g);
    }
    if (w->knock_wait) w->knock_wait--;
    if (hard > TT_VONE * 3 / 4 && !w->knock_wait) {
        w->ev |= EV_KNOCK;
        w->knock = hard >> 12;
        w->knock_wait = 5;
        if (!(w->ev & (EV_RING | EV_BREAK))) w->ev_x = w->P.b[at].x / TT_ONE;
        if (hard > TT_VONE * 3) fx(w, FX_DUST, 0, 22, w->P.b[at].x / 256, w->P.b[at].y / 256 + w->P.b[at].hh * 128, 0, -80);
    }
}

static void effects(tt_world *w)
{
    for (int i = 0; i < FX; i++) {
        tt_fx *f = &w->fx[i];
        if (f->kind == FX_NONE) continue;
        if (++f->t >= f->life) { f->kind = FX_NONE; continue; }
        f->x += f->vx, f->y += f->vy;
        if (f->kind == FX_SHARD || f->kind == FX_LEAF) f->vy += f->kind == FX_SHARD ? 26 : 14;
        if (f->kind == FX_SHARD && f->y > (GROUND_Y - 3) * 256) f->y = (GROUND_Y - 3) * 256, f->vy = -f->vy / 3, f->vx /= 2;
    }
}

static void drop_ball(tt_world *w)
{
    if (w->ball < 0) return;
    const tt_body *b = &w->P.b[w->ball];
    if (b->x > 0 && b->x < 320 * TT_ONE)
        for (int k = 0; k < 3; k++) fx(w, FX_DUST, 0, 20, b->x / 256, b->y / 256, (k - 1) * 90, -90);
    tt_remove(&w->P, w->ball);
    w->ball = -1;
}

void tt_world_step(tt_world *w, const tt_input *in)
{
    const tt_level *l = tt_level_get(w->level);
    w->ev = 0;
    w->t++, w->pt++;
    for (int g = 0; g < w->gongs; g++) if (w->ring_t[g] < 9999) w->ring_t[g]++;
    switch (w->phase) {
    case PH_AIM:
        w->pulling = in->pulling;
        if (in->pow > 0) w->ang = in->ang < ANG_MIN ? ANG_MIN : in->ang > ANG_MAX ? ANG_MAX : in->ang, w->pow = in->pow > 100 ? 100 : in->pow;
        if (in->let_go) w->phase = PH_SWING, w->pt = 0, w->pulling = 0;
        break;
    case PH_SWING:
        if (w->pt >= SWING_T) { throw_it(w); w->phase = PH_FLY, w->pt = 0; }
        break;
    default:
        break;
    }
    tt_step(&w->P);
    knocks(w);
    if (w->ball >= 0) {
        tt_body *b = &w->P.b[w->ball];
        if (w->phase == PH_FLY && w->nt < TRAIL && w->pt % TRAIL_EACH == 1 && (!w->touched || w->touch_t < 4))
            w->tx[w->nt] = (int16_t)(b->x / TT_ONE), w->ty[w->nt++] = (int16_t)(b->y / TT_ONE);
        cut_near(w, b->x, b->y, FRUIT[w->fruit].r + 1);
        if (w->touched) b->w -= b->w / 24, b->vx -= b->vx / 160, w->touch_t++;       /* it rolls, not for ever */
        if (in->tap && w->phase == PH_FLY && w->pt > 2 && !w->tapped && w->touch_t < TAP_AFTER) ability(w);
    }
    for (int i = 0; i < w->P.n; i++) {
        const tt_body *b = &w->P.b[i];
        if (b->shape == TT_NONE || b->fixed) continue;
        if (b->shape == TT_BALL && i != w->ball && !b->asleep) w->P.b[i].w -= b->w / 64, w->P.b[i].vx -= b->vx / 200;       /* a boulder */
        if (b->x > OUT_X0 * TT_ONE && b->x < OUT_X1 * TT_ONE && b->y < SUNK_Y * TT_ONE) continue;
        if (b->y >= SUNK_Y * TT_ONE) {
            for (int k = 0; k < 4; k++) fx(w, FX_DUST, 0, 20 + k * 4, b->x / 256 + (k - 2) * 1500, GROUND_Y * 256, (k * 2 - 3) * 90, -420 + (k & 1) * 160);
            w->ev |= EV_SPLASH, w->ev_x = b->x / TT_ONE;
        }
        for (int g = 0; g < w->gongs; g++)
            if (w->gong[g] == i) ring(w, g), w->gong[g] = -1;   /* (rolled away: that woke it) */
        if (i == w->ball) w->ball = -1;
        tt_remove(&w->P, i);
    }
    effects(w);
    if (w->phase == PH_WON || w->phase == PH_LOST) return;
    if (w->rung == (1 << w->gongs) - 1) {
        w->stars = tt_stars_now(w);
        w->phase = PH_WON, w->pt = 0, w->ev |= EV_WON;
        return;
    }
    if (w->phase != PH_FLY) return;
    int rolling = w->ball >= 0 && w->touch_t > 45 && !w->P.b[w->ball].asleep;         /* (only the fruit still rolls: enough) */
    int calm = tt_awake(&w->P) <= rolling && w->pt > 10, last = w->used >= l->nf;
    int since = w->ball < 0 && !w->touched && !w->tapped ? w->pt : w->touch_t;
    if (w->ball < 0) w->touch_t++;                              /* (it is gone: the clock goes on) */
    if (calm || since > (last ? LAST_T : NEXT_T) || w->pt > LAST_T * 2) {
        drop_ball(w);
        w->pt = 0;
        if (last) w->phase = PH_LOST, w->ev |= EV_LOST;
        else w->phase = PH_AIM, w->ev |= EV_NEXT;
    }
}
