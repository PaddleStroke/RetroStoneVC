/*
 * Moose Curling: the ice. Stones that slow down, curl, are swept and knock each other, in Q20 fixed point, one step a
 * frame. The players' stones, the preview on the ice and the rivals' plans all go through ice_step(): what is shown is
 * what happens.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moosecurling/LICENSE.
 */
#include "game.h"
#include <string.h>

int32_t isqrt64(uint64_t v)
{
    uint64_t r = 0, b = (uint64_t)1 << 62;
    while (b > v) b >>= 2;
    for (; b; b >>= 2)
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
    return (int32_t)r;
}

static int32_t length(int32_t x, int32_t y)
{
    return isqrt64((uint64_t)((int64_t)x * x) + (uint64_t)((int64_t)y * y));
}

int32_t ice_speed(const ice *k, int dist)
{
    return isqrt64((uint64_t)2 * (uint32_t)k->friction * ((uint64_t)(uint32_t)(dist > 0 ? dist : 1) << 20));
}

int ice_snow_at(const ice *k, int x, int y)
{
    int gx = (x - SNOW_X0 + 4) >> 3, gy = (y - SNOW_Y0 + 4) >> 3;
    return k->has_snow && gx >= 0 && gx < SNOW_W && gy >= 0 && gy < SNOW_H && k->snow[gy][gx];
}

/* the broom clears the snow around a point */
static void clear_snow(ice *k, int x, int y)
{
    for (int gy = (y - SWEEP_R - SNOW_Y0) >> 3; gy <= (y + SWEEP_R - SNOW_Y0) >> 3; gy++)
        for (int gx = (x - SWEEP_R - SNOW_X0) >> 3; gx <= ((x + SWEEP_R - SNOW_X0) >> 3) + 1; gx++) {
            if (gx < 0 || gx >= SNOW_W || gy < 0 || gy >= SNOW_H || !k->snow[gy][gx]) continue;
            int dx = SNOW_X0 + gx * 8 - x, dy = SNOW_Y0 + gy * 8 - y;
            if (dx * dx + dy * dy <= SWEEP_R * SWEEP_R) k->snow[gy][gx] = 0;
        }
}

/* one moving stone slows and bends: its speed after this frame */
static void slide(ice *k, stone *s, int swept)
{
    int32_t v = length(s->vx, s->vy), dec = k->friction, c = s->spin * k->curl;
    if (swept) dec = dec / 100 * SWEEP_FRICTION, c = c / 100 * SWEEP_CURL;
    if (ice_snow_at(k, PX(s->x), PX(s->y))) dec = dec / 100 * SNOW_FRICTION;
    if (v <= dec) {
        s->vx = s->vy = 0;
        s->state = SS_REST;
        return;
    }
    int32_t ux = (int32_t)(((int64_t)s->vx * Q20) / v), uy = (int32_t)(((int64_t)s->vy * Q20) / v);
    s->vx += (int32_t)((-(int64_t)ux * dec - (int64_t)uy * c) >> 20) + k->wind;
    s->vy += (int32_t)((-(int64_t)uy * dec + (int64_t)ux * c) >> 20);
    s->rot += (s->spin ? s->spin : 1) * (6 + (v >> 16));
}

static void note(ice *k, int ev, const stone *s, int32_t v)
{
    k->ev |= ev;
    k->ev_x = PX(s->x), k->ev_y = PX(s->y);
    if (v >> 16 > k->ev_v) k->ev_v = v >> 16;
}

/* the knocks: equal weights, along the line between the centres */
static void knock(ice *k, int i)
{
    stone *a = &k->s[i];
    for (int p = 0; p < k->posts; p++) {
        int32_t dx = a->x - k->post_x[p] * Q20, dy = a->y - k->post_y[p] * Q20, r = (STONE_R + POST_R) * Q20;
        if (dx > r || dx < -r || dy > r || dy < -r) continue;
        int32_t d = length(dx, dy);
        if (d >= r || !d) continue;
        int32_t nx = (int32_t)(((int64_t)dx * Q20) / d), ny = (int32_t)(((int64_t)dy * Q20) / d);
        int32_t vn = (int32_t)(((int64_t)a->vx * nx + (int64_t)a->vy * ny) >> 20);
        a->x = k->post_x[p] * Q20 + (int32_t)(((int64_t)nx * r) >> 20);
        a->y = k->post_y[p] * Q20 + (int32_t)(((int64_t)ny * r) >> 20);
        if (vn >= 0) continue;
        a->vx -= (int32_t)(((int64_t)nx * vn / 10 * 16) >> 20);
        a->vy -= (int32_t)(((int64_t)ny * vn / 10 * 16) >> 20);
        a->spin = 0;
        note(k, EV_POST, a, -vn);
    }
    for (int j = 0; j < k->n; j++) {
        stone *b = &k->s[j];
        if (j == i || (b->state != SS_REST && b->state != SS_MOVE)) continue;
        int32_t dx = b->x - a->x, dy = b->y - a->y, r = 2 * STONE_R * Q20;
        if (dx > r || dx < -r || dy > r || dy < -r) continue;
        int32_t d = length(dx, dy);
        if (d >= r) continue;
        int32_t nx = d ? (int32_t)(((int64_t)dx * Q20) / d) : 0, ny = d ? (int32_t)(((int64_t)dy * Q20) / d) : -Q20;
        int32_t over = (r - d) / 2 + 1;
        a->x -= (int32_t)(((int64_t)nx * over) >> 20), a->y -= (int32_t)(((int64_t)ny * over) >> 20);
        b->x += (int32_t)(((int64_t)nx * over) >> 20), b->y += (int32_t)(((int64_t)ny * over) >> 20);
        int32_t vn = (int32_t)(((int64_t)(a->vx - b->vx) * nx + (int64_t)(a->vy - b->vy) * ny) >> 20);
        if (vn <= 0) continue;
        int32_t jx = (int32_t)(((int64_t)nx * vn / 100 * BOUNCE) >> 20), jy = (int32_t)(((int64_t)ny * vn / 100 * BOUNCE) >> 20);
        a->vx -= jx, a->vy -= jy;
        b->vx += jx, b->vy += jy;
        a->spin = b->spin = 0;
        a->t = b->t = 0;
        b->state = SS_MOVE;
        note(k, EV_KNOCK, b, vn);
    }
}

int ice_step(ice *k, int swept)
{
    int moving = 0;
    k->ev = k->ev_v = 0;
    for (int i = 0; i < k->n; i++) {
        stone *s = &k->s[i];
        if (s->state == SS_NONE) continue;
        if (s->t < 1000) s->t++;
        if (s->state != SS_MOVE) continue;
        if (swept == i && k->has_snow) clear_snow(k, PX(s->x), PX(s->y) - 8);
        slide(k, s, swept == i);
        if (s->state != SS_MOVE) { note(k, EV_REST, s, 0); continue; }
        int32_t ax = s->vx < 0 ? -s->vx : s->vx, ay = s->vy < 0 ? -s->vy : s->vy;
        int parts = 1 + (ax > ay ? ax : ay) / (2 * Q20);        /* at most 2 px at a time */
        for (int p = 0; p < parts && s->state == SS_MOVE; p++) {
            s->x += s->vx / parts, s->y += s->vy / parts;
            knock(k, i);
            int x = PX(s->x), y = PX(s->y);
            if (x < LANE_L + STONE_R - 3 || x > LANE_R - STONE_R + 3 || y < OUT_Y || y > START_Y + 40) {
                note(k, y < OUT_Y ? EV_OUT : EV_BANK, s, ax > ay ? ax : ay);
                s->state = SS_OUT;
                s->t = 0;
            }
        }
        moving = 1;
    }
    return moving;
}

/* a stone alone on this ice; the snow only when asked for */
static void lone(ice *o, const ice *k, int snow)
{
    o->n = 1, o->posts = 0;
    o->friction = k->friction, o->curl = k->curl, o->wind = k->wind;
    o->has_snow = snow && k->has_snow;
    if (o->has_snow) memcpy(o->snow, k->snow, sizeof o->snow);
    memset(o->s, 0, sizeof o->s[0]);
}

static void aim_at(int32_t v, int32_t ax, int ty, int32_t *vx, int32_t *vy)
{
    int32_t dx = ax - TEE_X * Q20, dy = (ty - START_Y) * Q20, d = length(dx, dy);
    *vx = (int32_t)((int64_t)v * dx / d);
    *vy = (int32_t)((int64_t)v * dy / d);
}

void ice_throw(const ice *k, int tx, int ty, int spin, int dist, int wind, int32_t *vx, int32_t *vy)
{
    ice o;
    int need = START_Y - ty + 6;                /* it still moves when it is there */
    int32_t v = ice_speed(k, dist < need ? need : dist > CHARGE_D1 ? CHARGE_D1 : dist), ax = tx * Q20;
    lone(&o, k, 0);
    if (!wind) o.wind = 0;
    for (int n = 0; n < 3; n++) {
        stone *s = &o.s[0];
        s->state = SS_MOVE, s->spin = (int16_t)spin, s->x = TEE_X * Q20, s->y = START_Y * Q20;
        aim_at(v, ax, ty, &s->vx, &s->vy);
        while (s->state == SS_MOVE && s->y > ty * Q20) {
            slide(&o, s, 0);
            s->x += s->vx, s->y += s->vy;
        }
        ax += tx * Q20 - s->x;
    }
    aim_at(ice_speed(k, dist), ax, ty, vx, vy);
}

int ice_path(const ice *k, int32_t x, int32_t y, int32_t vx, int32_t vy, int spin, int32_t *ex, int32_t *ey,
             int16_t (*dots)[2], int max)
{
    ice o;
    int n = 0;
    lone(&o, k, 1);
    stone *s = &o.s[0];
    s->state = SS_MOVE, s->spin = (int16_t)spin, s->x = x, s->y = y, s->vx = vx, s->vy = vy;
    int32_t next = y - 14 * Q20;
    while (s->state == SS_MOVE && s->y > (OUT_Y - 40) * Q20) {
        slide(&o, s, 0);
        s->x += s->vx, s->y += s->vy;
        if (dots && n < max && s->y <= next) {
            dots[n][0] = (int16_t)PX(s->x), dots[n++][1] = (int16_t)PX(s->y);
            next -= 14 * Q20;
        }
    }
    *ex = s->x, *ey = s->y;
    return n;
}

int ice_dist(const stone *s)
{
    return length(s->x - TEE_X * Q20, s->y - TEE_Y * Q20) >> 16;
}

int ice_lying(const ice *k, int *side, int idx[STONES])
{
    int d[STONES], n = 0;
    for (int i = 0; i < k->n; i++) {            /* the stones on the ice, nearest first */
        if (k->s[i].state != SS_REST && k->s[i].state != SS_MOVE) continue;
        if (k->s[i].y > HOG_Y * Q20) continue;
        int di = ice_dist(&k->s[i]), j = n++;
        for (; j > 0 && d[j - 1] > di; j--) d[j] = d[j - 1], idx[j] = idx[j - 1];
        d[j] = di, idx[j] = i;
    }
    if (!n) return 0;
    *side = k->s[idx[0]].side;
    int c = 1;                                  /* the nearest counts anywhere, the next ones in the house */
    while (c < n && k->s[idx[c]].side == *side && d[c] <= (HOUSE_R + STONE_R) * 16) c++;
    return c;
}
