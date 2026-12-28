/*
 * Stork Softly: the rules. A stork that rises while the button is held, a bundle swinging on a rope, nests to set it
 * down in, and what stands in the way. No drawing, no sound.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/storkexpress/LICENSE.
 *
 * Integers only, the world's own RNG, and a course made leg by leg from the distance alone: a run is the same everywhere
 * and at every width (the determinism tests).
 */
#include "game.h"
#include <string.h>

/* the boxes are a little inside the pictures, the heights too: a graze is no knock */
const prop_def prop_defs[PROPS] = {
    [PR_BUSH] = {5, 3, {{4, 36, 18}}},
    [PR_COTTAGE] = {8, 8, {{6, 58, 34}, {16, 48, 48}, {42, 51, 58}}},
    [PR_TREE] = {6, 9, {{6, 42, 60}, {14, 34, 67}}},
    [PR_MILL] = {7, 13, {{16, 40, 78}, {20, 36, 98}}},
    [PR_STUMP] = {5, 3, {{6, 34, 19}}},
    [PR_PINE_S] = {5, 7, {{8, 32, 30}, {15, 25, 49}}},
    [PR_PINE_M] = {6, 10, {{8, 40, 46}, {18, 30, 73}}},
    [PR_PINE_L] = {7, 13, {{9, 47, 62}, {20, 36, 96}}},
    [PR_CRATES] = {5, 4, {{3, 37, 16}, {8, 24, 29}}},
    [PR_HUT] = {7, 8, {{6, 50, 42}, {14, 42, 57}}},
    [PR_SAIL] = {7, 10, {{4, 52, 14}, {16, 42, 48}, {24, 32, 74}}},
    [PR_LIGHT] = {6, 14, {{6, 42, 18}, {14, 34, 106}}},
    [PR_KIOSK] = {5, 4, {{3, 37, 27}}},
    [PR_YARD] = {12, 8, {{3, 93, 50}, {4, 28, 59}, {68, 92, 59}}},
    [PR_HOUSE] = {7, 11, {{4, 52, 66}, {14, 42, 82}}},
    [PR_CLOCK] = {5, 14, {{5, 35, 88}, {13, 27, 107}}},
};

/* ---- small maths ------------------------------------------------------------------------------------------------ */
int q12_sin(int32_t a)
{
    int32_t x = a >> 4, x2 = x * x >> 12, x3 = x2 * x >> 12, x5 = (x3 * x2 >> 12);
    return x - x3 / 6 + x5 / 120;
}

int q12_cos(int32_t a)
{
    int32_t x = a >> 4, x2 = x * x >> 12, x4 = x2 * x2 >> 12, x6 = (x4 * x2 >> 12);
    return 4096 - x2 / 2 + x4 / 24 - x6 / 720;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* a wave of period p, -256 .. 256, made of parabolas */
static int wave(int t, int p)
{
    int half = p / 2, u = t % half, v = 1024 * u / half * (half - u) / half;
    return t % p < half ? v : -v;
}

int land_at(int32_t x) { return (int)(x / LAND_LEN) % LANDS; }

int nest_y(const world *w, const nest *n) { return n->bob ? n->y + n->bob * wave(w->t + (int)(n->x & 127), 150) / 256 : n->y; }

int wind_at(const world *w, int32_t x, int *kind)
{
    for (int i = 0; i < w->nw; i++) {
        const wind *d = &w->winds[i];
        if (x < d->x0 || x >= d->x1) continue;
        int f = d->force, in = (int)(x - d->x0), out = (int)(d->x1 - x);
        if (d->gusts) f = f * (320 + wave(w->t, 170)) / 512;            /* from an eighth of it to a little more */
        if (in < WIND_EDGE) f = f * in / WIND_EDGE;                     /* it comes and goes softly */
        if (out < WIND_EDGE) f = f * out / WIND_EDGE;
        *kind = d->kind;
        return f;
    }
    *kind = WIND_BACK;
    return 0;
}

const nest *next_nest(const world *w, int p)
{
    for (int i = 0; i < w->nn; i++)
        if (!w->nests[i].got[p]) return &w->nests[i];
    return NULL;
}

/* ---- the course --------------------------------------------------------------------------------------------------- */
static int32_t speed_at(int32_t x)
{
    int32_t s = SPEED_0 + x / SPEED_PER;
    return s > SPEED_MAX ? SPEED_MAX : s;
}

static int rnd(world *w, int n) { return rs_rng_range(&w->rng, n); }

/* x moved ahead so that x + a .. x + b stays clear of the borders between two lands */
static int32_t off_border(int32_t x, int a, int b)
{
    int32_t k = (x + b + 24) / LAND_LEN * LAND_LEN;
    return k > 0 && x + a - 24 < k ? k + 24 - a : x;
}

static int prop_top(int type)
{
    int h = 0;
    for (int i = 0; i < 3; i++)
        if (prop_defs[type].box[i].h > h) h = prop_defs[type].box[i].h;
    return GROUND_Y - h;
}

static void add_prop(world *w, int32_t x, int type)
{
    if (w->np >= MAX_PROPS) return;
    w->props[w->np].x = x;
    w->props[w->np++].type = type;
}

/* one leg: from the last nest to the next. What may come grows with the legs; where it may stand follows what the stork
 * can do at the speed there: climb over it, then come down to the nest (tests/test_rules.c flies it) */
static void add_leg(world *w)
{
    static const uint8_t of[LANDS][4] = {{PR_BUSH, PR_COTTAGE, PR_TREE, PR_MILL}, {PR_STUMP, PR_PINE_S, PR_PINE_M, PR_PINE_L},
                                         {PR_CRATES, PR_HUT, PR_SAIL, PR_LIGHT}, {PR_KIOSK, PR_YARD, PR_HOUSE, PR_CLOCK}};
    int i = w->legs++, len = LEG_LEN - i * 2, lap = i - 28;
    int32_t from = w->gen_x, x = from + (i ? (len < LEG_MIN ? LEG_MIN : len) : LEG_0), speed = speed_at(from);
    x = off_border(x & ~7, -24, 24);
    x = (x + 7) & ~7;
    int land = land_at(x), top;
    if (i < 3) top = i == 0 ? 152 : i == 1 ? 168 : 136;
    else top = i < 10 ? 128 + rnd(w, 6) * 8 : 104 + rnd(w, 10) * 8;
    if (land == LAND_HARBOUR) top = clampi(top, 120, 168);
    int cloud = i == 8 || (i >= 10 && rnd(w, 100) < 27), crow = !cloud && i >= 15 && rnd(w, 100) < (lap > 0 ? 45 : 30), low = GROUND_Y;

    if (i >= 3) {
        int size = cloud ? 0 : i < 6 ? rnd(w, 2) : i < 14 ? rnd(w, 3) : i < 26 ? rnd(w, 4) : 1 + rnd(w, 3);
        if (crow && size > 1) size = 1;
        int type = of[land_at(from + (x - from) / 2)][size];
        for (;;) {
            int pw = prop_defs[type].w * 8;
            int32_t px = from + (x - from) * 9 / 20 - pw / 2 + rnd(w, 5) * 8 - 16;
            px = (off_border(px, 0, pw) + 7) & ~7;
            int32_t before = px - from - 16, after = x - 24 - (px + pw);
            int up = (int)((before * Q8 / speed - 16)), down = (int)((after * Q8 / speed - 12) * 4 / 5);
            int t = prop_top(type), hop = w->gen_y - (t - 10);
            if ((hop > up || after < 24) && size > 0 && land_at(px) == land_at(from + (x - from) / 2)) {
                type = of[land_at(px)][--size];
                continue;
            }
            if (land_at(px) != land_at(from + (x - from) / 2)) type = of[land_at(px)][size = 0];
            if (after < 16) break;                      /* no room: nothing */
            add_prop(w, px, type);
            low = t;
            if (down < 0) down = 0;
            if (top > t - 10 + down) top = (t - 10 + down) & ~7;
            break;
        }
    }
    if (top < 104) top = 104;
    if (cloud) {
        int bottom = i == 8 ? 46 : 52 + rnd(w, 4) * 6;          /* (the first one high: it is only met) */
        int32_t cx = from + (x - from) * 11 / 20 + rnd(w, 24) - 12;
        if (top < bottom + 72) top = (bottom + 79) & ~7;
        if (w->gen_y < bottom + 40) bottom = w->gen_y - 40;     /* the last nest was high: a cloud that is no trap */
        if (w->na < MAX_AIRS && low >= bottom + 104) w->airs[w->na++] = (air){cx * Q8, bottom - 14, AIR_CLOUD};
    }
    if (crow && w->na < MAX_AIRS)                       /* high over an obstacle, low where there is room above it */
        w->airs[w->na++] = (air){(from + (x - from) * 3 / 2) * Q8, low < 176 ? 34 : rnd(w, 2) ? 44 : 156, AIR_CROW};
    if (i >= 5 && w->nw < MAX_WINDS && (i == 5 || rnd(w, 100) < 50)) {
        int kind = i >= 22 && rnd(w, 4) == 0 ? WIND_UP : rnd(w, 2), force = 7 + (i > 40 ? 40 : i) / 4 + rnd(w, 4);
        w->winds[w->nw++] = (wind){from + 40, x + 80, kind, kind == WIND_UP ? 5 : force, i >= 18 && kind != WIND_UP && rnd(w, 2)};
    }
    if (w->nn < MAX_NESTS) {
        nest *n = &w->nests[w->nn++];
        memset(n, 0, sizeof *n);
        n->x = x;
        n->y = top;
        n->land = land;
        n->bob = land == LAND_HARBOUR ? (i < 20 ? 3 : 6) : 0;
        n->kind = i < 3 ? KIND_BUNNY : i == 3 ? KIND_CHICK : i == 6 ? KIND_ELEPHANT : i < 6 ? rnd(w, 2) : rnd(w, KINDS);
    }
    w->gen_x = x;
    w->gen_y = top;
}

/* forget what is behind the screen */
#define DROP(list, n, gone) do { \
        int k_ = 0; \
        for (int i_ = 0; i_ < (n); i_++) { if (!(gone)) (list)[k_++] = (list)[i_]; } \
        (n) = k_; \
    } while (0)

static void course(world *w)
{
    int32_t left = w->cam / Q8;
    DROP(w->props, w->np, w->props[i_].x + prop_defs[w->props[i_].type].w * 8 < left - 8);
    DROP(w->nests, w->nn, w->nests[i_].x < left - 48);
    DROP(w->airs, w->na, w->airs[i_].x / Q8 < left - 48);
    DROP(w->winds, w->nw, w->winds[i_].x1 < left - 16);
    while (w->gen_x < left + RS_SCREEN_W_MAX + 160) add_leg(w);
    for (int i = 0; i < w->na; i++)                     /* the crows come the other way, from the same place at every width */
        if (!w->over_t && w->airs[i].kind == AIR_CROW && w->airs[i].x / Q8 < left + 420) w->airs[i].x -= 160;
}

/* ---- the stork ------------------------------------------------------------------------------------------------------ */
static int32_t hero_x(const world *w, int p, int32_t y)
{
    return w->cam + (STORK_X + (w->players - 1 - p) * P_OFFSET_X) * Q8 + (y - LEAD_Y * Q8) * LEAD_K / Q8;
}

static void bundle_at(hero *h)
{
    int32_t y = h->by;
    h->bx = h->x + h->rope * q12_sin(h->ang) / 16;
    h->by = h->y + h->rope * q12_cos(h->ang) / 16;
    h->bvy = h->by - y;
}

void world_init(world *w, int players, uint32_t seed)
{
    memset(w, 0, sizeof *w);
    w->seed = seed;
    rs_rng_seed(&w->rng, seed ? seed : 1);
    w->players = clampi(players, 1, MAX_PLAYERS);
    w->speed = SPEED_0;
    w->gen_x = STORK_X + (w->players - 1) * P_OFFSET_X;
    w->gen_y = 144;
    course(w);
    for (int p = 0; p < MAX_PLAYERS; p++) {
        hero *h = &w->h[p];
        h->state = p < w->players ? HS_FLY : HS_OFF;
        h->y = (80 + p * 4) * Q8;
        h->vy = -VY_UP / 2;
        h->x = hero_x(w, p, h->y);
        h->rope = ROPE;
        h->pop_t = 1000;
        bundle_at(h);
        h->bvy = 0;
    }
}

/* a nest missed: no points and the stars are gone; the baby grumbles, the round goes on */
static void miss(hero *h, int ev)
{
    h->stars = 0;
    h->cry = 70;
    h->joy = 0;
    h->ev |= EV_MISS | ev;
}

/* a crash: the end of this stork's round */
static void crash(world *w, hero *h, int why)
{
    h->state = HS_OUT;
    h->t = 0;
    h->vy = why == WHY_GROUND ? -200 : -260;
    h->cry = 70;
    h->joy = 0;
    h->why = why;
    h->ev |= EV_OUT;
    if (w->players == 1) w->stop = STOP_T;
}

static int touch_at(hero *h, int why, int32_t x, int y)
{
    h->hit_x = x;
    h->hit_y = y;
    return why;
}

/* the bundle or the stork's body against the obstacles and what flies: WHY_*, and where; *stand: the nest it bumped into */
static int touches(const world *w, hero *h, int p, int *stand)
{
    int bx = (int)(h->bx / Q8), by = (int)(h->by / Q8), sx = (int)(h->x / Q8) - 14, sy = (int)(h->y / Q8) - 4;
    int full = h->rope > ROPE / 2;
    *stand = -1;
    for (int i = 0; i < w->np; i++) {
        const prop *q = &w->props[i];
        for (int k = 0; k < 3; k++) {
            const prop_box *b = &prop_defs[q->type].box[k];
            if (!b->h) break;
            int32_t x0 = q->x + b->x0, x1 = q->x + b->x1;
            int top = GROUND_Y - b->h;
            if (full && bx + HIT_R > x0 && bx - HIT_R < x1 && by + HIT_R > top)
                return touch_at(h, WHY_PROP, bx, by + HIT_R);
            if (sx + 6 > x0 && sx - 6 < x1 && sy + 6 > top) return touch_at(h, WHY_PROP, sx + 4, sy + 4);
        }
    }
    for (int i = 0; i < w->na; i++) {
        const air *a = &w->airs[i];
        int rx = a->kind == AIR_CLOUD ? 15 : 6, ry = a->kind == AIR_CLOUD ? 7 : 4, ax = (int)(a->x / Q8);
        int why = a->kind == AIR_CLOUD ? WHY_CLOUD : WHY_CROW;
        if (full && bx + HIT_R > ax - rx && bx - HIT_R < ax + rx && by + HIT_R > a->y - ry && by - HIT_R < a->y + ry)
            return touch_at(h, why, (bx + ax) / 2, (by + a->y) / 2);
        if (sx + 7 > ax - rx && sx - 7 < ax + rx && sy + 6 > a->y - ry && sy - 6 < a->y + ry)
            return touch_at(h, why, (sx + ax) / 2, (sy + a->y) / 2);
    }
    for (int i = 0; i < w->nn; i++) {
        const nest *n = &w->nests[i];
        int top = nest_y(w, n) + NEST_SLOP;
        if (n->got[p]) continue;
        if ((full && bx + HIT_R > n->x - 12 && bx - HIT_R < n->x + 12 && by + HIT_R > top) ||
            (sx + 6 > n->x - 12 && sx - 6 < n->x + 12 && sy + 6 > top)) *stand = i;
    }
    return WHY_NONE;
}

/* the bundle over a nest: does it land? */
static void deliver(world *w, hero *h, int p)
{
    if (h->rope < ROPE) return;
    for (int i = 0; i < w->nn; i++) {
        nest *n = &w->nests[i];
        if (n->got[p]) continue;
        int dx = (int)(h->bx / Q8 - n->x), rim = nest_y(w, n) * Q8, low = h->by + BUNDLE_R * Q8;
        if (dx > NEST_W + 6) {                          /* gone past it */
            n->got[p] = -1;
            miss(h, 0);
            continue;
        }
        int reach = dx > NEST_CENTRE ? NEST_REACH * Q8 : 0;     /* a little too high over the far half: it hops in */
        if (dx < -NEST_W || dx > NEST_W || low < rim - reach || low > rim + (NEST_SLOP + 4) * Q8) continue;
        int centre = dx >= -NEST_CENTRE && dx <= NEST_CENTRE, soft = h->bvy <= SOFT_VY;
        int pts = 1 + centre + soft + (h->kind == KIND_ELEPHANT);
        h->ev |= EV_LAND | (centre ? EV_CENTRE : 0) | (soft ? EV_SOFT : 0);
        h->done++;
        if (centre && soft) {
            h->perfect++;
            if (++h->stars >= STARS) {
                h->stars = 0;
                h->ev |= EV_BRAVO;
                pts += BRAVO;
            }
        }
        h->score += pts;
        h->pop = pts;
        h->pop_t = 0;
        h->joy = 46;
        n->got[p] = pts + h->kind * 256;                /* (who is in the nest: the picture) */
        n->got_t[p] = 0;
        h->kind = n->kind;
        h->rope = 0;
        h->wait = NEXT_WAIT;
        h->vy -= 90;                                    /* lighter: a little jump */
        return;
    }
}

static void hero_step(world *w, int p, int held)
{
    /* Q8 px/frame^2: up while the button is held, down when it is not, the wind on the bundle (percent / 10) */
    static const uint8_t lift[KINDS] = {20, 21, 18}, sink[KINDS] = {15, 14, 17}, blown[KINDS] = {10, 16, 6};
    hero *h = &w->h[p];
    int kind = WIND_BACK, f, load = h->rope ? h->kind : KIND_CHICK;
    h->t++;
    if (h->joy > 0) h->joy--;
    if (h->cry > 0) h->cry--;
    f = wind_at(w, h->x / Q8, &kind);

    /* the flight: up while the button is held, down when it is not */
    int32_t vy = h->vy;
    if (h->climb < CLIMB_HELD) h->climb = held ? h->climb + 1 : 0;
    int self = !held && (h->t < GRACE_T ? h->y > GRACE_Y * Q8       /* too low before the first nest: it beats its wings itself ... */
                                        : h->t < GRACE_LONG && h->climb < CLIMB_HELD && h->y > GRACE_LOW * Q8);
    held |= self;
    h->held = held;
    if (held) {
        if (h->beat++ % 14 == 0) h->ev |= EV_BEAT;
    } else if (h->beat) {
        h->beat = 0;
    }
    vy += held ? -(int)lift[load] : sink[load];
    if (kind == WIND_UP) vy -= f;
    vy = clampi(vy, !self ? -VY_UP : h->vy < -GRACE_VY ? h->vy : -GRACE_VY, VY_DOWN);     /* ... softly: no help into the nest */
    if (h->y + vy < TOP_Y * Q8) vy = TOP_Y * Q8 - h->y;
    int32_t ay = vy - h->vy;
    h->vy = vy;
    h->y += vy;
    h->x = hero_x(w, p, h->y);

    /* the next bundle comes out of the satchel, its rope runs out */
    if (h->wait > 0 && --h->wait == 0) {
        h->rope = 4;
        h->ang = 0;
        h->av = 0;
        h->ev |= EV_NEXT;
    } else if (h->rope && h->rope < ROPE) {
        h->rope += (ROPE + NEXT_T - 1) / NEXT_T;
        if (h->rope > ROPE) h->rope = ROPE;
    }
    if (h->rope) {
        /* a pendulum on a beak that speeds up and slows down (ax, ay), and the wind on it */
        int32_t ax = ay * LEAD_K / Q8, g = SWING_G - ay, push = 0;
        if (kind != WIND_UP) push = (kind == WIND_AHEAD ? f : -f) * blown[h->kind] / 10;
        int32_t acc = (push - ax) * q12_cos(h->ang) - g * q12_sin(h->ang);      /* Q20 px/frame^2 */
        h->av += acc / (ROPE * 16);                                             /* Q16 rad/frame^2 */
        h->av -= h->av / SWING_DAMP;
        h->ang += h->av;
        if (h->ang > SWING_MAX || h->ang < -SWING_MAX) {
            h->ang = clampi(h->ang, -SWING_MAX, SWING_MAX);
            h->av = -h->av / 3;
        }
        bundle_at(h);
        deliver(w, h, p);
    }
    if (h->pop_t < 1000) h->pop_t++;

    /* a nest's straw or its stand is soft: a bump, and the delivery is missed; everything else is a crash */
    int stand, why = touches(w, h, p, &stand), low = h->rope ? (int)(h->by / Q8) + BUNDLE_R - GROUND_SLOP : (int)(h->y / Q8) + 12;
    if (!why && low > GROUND_Y) why = touch_at(h, WHY_GROUND, h->rope ? h->bx / Q8 : h->x / Q8 - 14, GROUND_Y - 2);
    if (why && w->god) {
        if (why == WHY_GROUND) h->vy = -260;
    } else if (why) {
        crash(w, h, why);
    } else if (stand >= 0) {
        w->nests[stand].got[p] = -1;
        h->vy = -330;
        h->av = -h->av / 2;
        miss(h, EV_BUMP);
    }
}

/* out: the baby floats down under its umbrella, the stork flutters to the ground */
static void hero_out(world *w, hero *h)
{
    h->t++;
    if (h->pop_t < 1000) h->pop_t++;
    h->vy = h->vy + 26 > 900 ? 900 : h->vy + 26;
    h->y += h->vy;
    if (h->y > (GROUND_Y - 10) * Q8) h->y = (GROUND_Y - 10) * Q8;
    if (w->over_t) h->x += w->speed;                    /* (with the screen as it brakes: a phone would cut it off) */
    if (h->rope) {
        int32_t v = h->t < 16 ? 40 : 190;
        h->by += v;
        h->bx += w->speed * 2 / 3;
        if (h->by > (GROUND_Y - BUNDLE_R) * Q8) h->by = (GROUND_Y - BUNDLE_R) * Q8;
    }
}

void world_step(world *w, const int held[MAX_PLAYERS])
{
    int land = land_at(w->cam / Q8 + STORK_X), alive = 0, falling = 0;
    w->land_ev = 0;
    for (int p = 0; p < w->players; p++) w->h[p].ev = 0;
    if (w->stop > 0) { w->stop--; return; }
    w->t++;
    w->speed = speed_at(w->cam / Q8);
    if (w->over_t) w->speed = w->over_t < BRAKE_T ? w->speed * (BRAKE_T - w->over_t) / BRAKE_T : 0;
    w->cam += w->speed;
    course(w);
    w->land_ev = !w->over_t && land_at(w->cam / Q8 + STORK_X) != land;
    for (int i = 0; i < w->nn; i++)
        for (int p = 0; p < w->players; p++)
            if (w->nests[i].got[p] && w->nests[i].got_t[p] < 1000) w->nests[i].got_t[p]++;
    for (int p = 0; p < w->players; p++) {
        hero *h = &w->h[p];
        if (h->state == HS_FLY) hero_step(w, p, held[p]);
        else if (h->state == HS_OUT) hero_out(w, h);
        alive += h->state == HS_FLY;
        falling += h->state == HS_OUT && h->y < (GROUND_Y - 10) * Q8;
    }
    if (w->over_t) w->over_t++;
    else if (!alive) w->over_t = 1;
    if (w->over_t && !falling) w->rest_t++;
}
