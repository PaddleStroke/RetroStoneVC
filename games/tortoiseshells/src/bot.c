/*
 * Tortoise Shells: the rivals' brain, and the test hook's players (--opt bot=N, botlevel=0..2; tests/test_rules.c).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tortoiseshells/LICENSE.
 *
 * They play with a player's inputs and limits: they see a pea only when it comes at them in sight, some frames late, and
 * make up their mind once about it. A hot pea is harder for them too: that is how a rally ends.
 */
#include "game.h"
#include <string.h>

enum { PLAN_NONE, PLAN_PARRY, PLAN_BLOCK, PLAN_DODGE };

void rival_skill(const world *w, int kind, skill *s)
{
    static const skill base[KINDS] = {
        [K_HERO] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        /*            walk     reload windup react parry dodge bank ram wobble pea      jitter, block */
        [K_DOZY] =   {Q8(45),  150,   40,    26,   0,    0,    0,   0,  7,     Q8(115), 8, 33},
        [K_SNAPPY] = {Q8(80),  96,    26,    16,   12,   40,   35,  0,  5,     Q8(150), 6, 33},
        [K_MIRROR] = {Q8(60),  150,   34,    12,   62,   10,   10,  0,  4,     Q8(135), 3, 33},
        [K_ROLLER] = {Q8(100), 170,   28,    16,   30,   30,   0,   70, 6,     Q8(140), 6, 33},
        [K_KING] =   {Q8(50),  150,   44,    14,   24,   0,    0,   0,  4,     Q8(135), 5, 33}};
    int n = w->match ? 7 : w->garden > 24 ? 24 : w->garden - 1;
    *s = base[kind];
    if (kind == K_HERO) return;
    s->reload = s->reload * (100 - n * 2) / 100;
    s->windup -= n * 2 / 3;
    if (s->windup < 14) s->windup = 14;
    if (kind != K_DOZY) s->parry += n * 3 / 2;
    if (s->parry > 92) s->parry = 92;
    s->pea_v += n * Q8(5);
    if (s->pea_v > Q8(230)) s->pea_v = Q8(230);
}

static int px(int32_t q) { return (int)(q >> 8); }

/* the first tortoise that a pea spat that way meets (as they stand now), -1: none */
static int trace(const world *w, int i, int dir)
{
    int32_t x = w->tr[i].x, y = w->tr[i].y, vx = icos(dir) * 4, vy = isin(dir) * 4;
    int bounces = 0;
    for (int s = 0; s < 150; s++) {
        if (cell_stops(cell_at(w, px(x + vx), px(y)), 1)) { vx = -vx; if (++bounces > PEA_BOUNCES) return -1; continue; }
        if (cell_stops(cell_at(w, px(x), px(y + vy)), 1)) { vy = -vy; if (++bounces > PEA_BOUNCES) return -1; continue; }
        x += vx, y += vy;
        for (int k = 0; k < TORTS; k++) {
            int dx = px(x - w->tr[k].x), dy = px(y - w->tr[k].y);
            if ((k != i || bounces) && tort_alive(&w->tr[k]) && dx * dx + dy * dy < 100) return k;
        }
    }
    return -1;
}

/* the pea that will hit tortoise i first (-1: none), and in how many frames */
static int threat(const world *w, int i, int *when)
{
    const tort *t = &w->tr[i];
    int best = -1;
    *when = 1000;
    for (int k = 0; k < PEAS; k++) {
        const pea *p = &w->p[k];
        if (!p->on || (p->owner == i && !p->bounces && p->age < 30)) continue;
        int rx = px(t->x - p->x), ry = px(t->y - p->y);
        int along = (int)((rx * p->vx + ry * p->vy) / p->v), side = (int)((rx * p->vy - ry * p->vx) / p->v);
        if (along <= 0 || along > 150 || side > 12 || side < -12) continue;
        int f = (along - SHELL_R) * Q8_ONE / p->v;
        if (f < *when && in_sight(w, px(p->x), px(p->y), px(t->x), px(t->y))) { *when = f; best = k; }
    }
    return best;
}

/* the next step from cell x0, y0 to x1, y1 round the walls */
static int next_step(const world *w, int x0, int y0, int x1, int y1, int *sx, int *sy)
{
    uint8_t from[GH][GW];
    uint8_t qx[GW * GH], qy[GW * GH];
    static const int8_t DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
    int head = 0, tail = 0;
    if (cell_stops(w->cell[y1][x1], 0)) return 0;       /* (no goal chosen yet: 0, 0 is the hedge) */
    memset(from, 255, sizeof from);
    qx[tail] = (uint8_t)x1, qy[tail++] = (uint8_t)y1;
    from[y1][x1] = 4;
    while (head < tail) {
        int x = qx[head], y = qy[head++];
        if (x == x0 && y == y0) {
            int k = from[y][x];
            *sx = x, *sy = y;
            if (k < 4) *sx = x - DX[k], *sy = y - DY[k];
            return 1;
        }
        for (int k = 0; k < 4; k++) {
            int nx = x + DX[k], ny = y + DY[k];
            if (from[ny][nx] != 255 || cell_stops(w->cell[ny][nx], 0)) continue;
            from[ny][nx] = (uint8_t)k;
            qx[tail] = (uint8_t)nx, qy[tail++] = (uint8_t)ny;
        }
    }
    return 0;
}

/* where to next: a place from where the other one is in sight, neither far nor near */
static void choose_goal(world *w, int i, int foe, const skill *s)
{
    tort *t = &w->tr[i];
    int best = -100000, x0 = px(t->x), y0 = px(t->y), fx = px(w->tr[foe].x), fy = px(w->tr[foe].y);
    t->b_ram = rs_rng_range(&w->rng, 100) < s->ram;
    t->b_think = 50 + rs_rng_range(&w->rng, 60);
    if (t->b_ram) { t->b_gx = fx / CELL; t->b_gy = fy / CELL; return; }
    int sight = w->garden == 1 ? 200 : 60;          /* the first garden's Dozy comes out into the open: the lesson */
    for (int k = 0; k < 7; k++) {
        int cx = 1 + rs_rng_range(&w->rng, GW - 2), cy = 1 + rs_rng_range(&w->rng, GH - 2);
        if (cell_stops(w->cell[cy][cx], 0)) continue;
        int x = cx * CELL + 8, y = cy * CELL + 8, far = isqrt32((uint32_t)((x - fx) * (x - fx) + (y - fy) * (y - fy)));
        int way = (x > x0 ? x - x0 : x0 - x) + (y > y0 ? y - y0 : y0 - y);
        int v = (in_sight(w, x, y, fx, fy) ? sight : 0) - (far > 110 ? far - 110 : 110 - far) - way / 2;
        for (int o = 0; o < TORTS; o++)
            if (o != i && w->tr[o].state != TS_OFF && !foes(w, i, o)) {
                int dx = px(w->tr[o].x) - x, dy = px(w->tr[o].y) - y;
                if (dx * dx + dy * dy < 50 * 50) v -= 50;       /* not all in one corner */
            }
        if (v > best) { best = v; t->b_gx = cx; t->b_gy = cy; }
    }
}

static int nearest_foe(const world *w, int i)
{
    int best = -1, near = 1 << 30;
    for (int k = 0; k < TORTS; k++) {
        if (!foes(w, i, k) || !tort_alive(&w->tr[k])) continue;
        int dx = px(w->tr[k].x - w->tr[i].x), dy = px(w->tr[k].y - w->tr[i].y), d = dx * dx + dy * dy;
        if (d < near) { near = d; best = k; }
    }
    return best;
}

static void brain(world *w, int i, const skill *s, input *in)
{
    tort *t = &w->tr[i];
    int when, k = threat(w, i, &when), foe = nearest_foe(w, i);
    if (w->late) when -= GRACE_T - w->late;              /* it touches already */
    *in = (input){-1, 0, 0, -1};
    if (foe < 0) return;

    /* a pea: what about it (the same answer each time it looks at the same pea) */
    if (k >= 0 && t->b_seen != w->p[k].serial) {
        uint32_t h = ((uint32_t)w->p[k].serial * 8u + (uint32_t)i + w->seed * 64u) * 2654435761u;
        int p = s->parry - w->p[k].heat * 11, r = (int)((h >> 8) % 100), block = s->block, rest;
        if (t->human) {                                 /* two peas at once: one of them is not seen */
            for (int o = 0; o < PEAS; o++) block -= w->p[o].on && o != k && w->p[o].owner != i ? 7 : 0;
            if (p < 0) p = 0;
        }
        rest = (100 - p) * (100 - s->dodge) / 100;
        t->b_seen = w->p[k].serial;
        t->b_lead = 5 + (int)((h >> 16) % (uint32_t)(s->jitter * 2 + 1)) - s->jitter;
        t->b_plan = r < p ? PLAN_PARRY : r < p + (100 - p) * s->dodge / 100 ? PLAN_DODGE : r >= 100 - rest * block / 100 ? PLAN_BLOCK : PLAN_NONE;
        t->b_dir = (int)(h >> 30) & 1;
    }
    if (t->b_hold > 0) {                                /* in the shell until it is over */
        t->b_hold--;
        if (!t->b_hold && k >= 0 && when < 16 && t->puffed < HIDE_WARN + 10 && t->b_plan != PLAN_NONE) t->b_hold = when + 6;
        in->b = 1;
        return;
    }
    if (k >= 0 && w->p[k].since > s->react && t->state == TS_UP) {
        int lead = t->b_plan == PLAN_BLOCK ? 24 : t->b_lead;
        if ((t->b_plan == PLAN_PARRY || t->b_plan == PLAN_BLOCK) && when <= lead) {
            in->b = 1;
            t->b_hold = when + 9;
            t->b_tap = 0;
            return;
        }
        if (t->b_plan == PLAN_DODGE && when < 50) {
            int d = dir_to((int)w->p[k].vx, (int)w->p[k].vy) + (t->b_dir ? 64 : -64);
            int x = px(t->x) + icos(d) * 14 / Q8_ONE, y = px(t->y) + isin(d) * 14 / Q8_ONE;
            if (cell_stops(cell_at(w, x, y), 0)) { t->b_dir = !t->b_dir; d += 128; }
            in->dir = d & 255;
            return;
        }
    }

    if (w->late) return;                                /* the last moment, and nothing noticed */

    /* a player's tap: look there, press, let go */
    if (t->b_tap > 0) {
        t->b_tap--;
        if (t->b_tap == 4) in->dir = t->wdir;
        else if (t->b_tap > 0) in->a = 1;
        return;
    }

    /* a pea of its own */
    int x = px(t->x), y = px(t->y), fx = px(w->tr[foe].x), fy = px(w->tr[foe].y), shoot = -1;
    if (!t->reload && !t->windup && (k < 0 || when > 45 || t->b_plan == PLAN_NONE) && t->rest > 12 && w->tr[foe].state != TS_FLIP && (w->t + i * 3) % 8 == 0) {
        if (in_sight(w, x, y, fx, fy)) {
            shoot = dir_to(fx - x, fy - y) + rs_rng_range(&w->rng, s->wobble * 2 + 1) - s->wobble;
            int hit = trace(w, i, shoot);
            if (hit >= 0 && !foes(w, i, hit) && t->kind != K_DOZY) shoot = -1;          /* a friend in the way */
        } else if (rs_rng_range(&w->rng, 100) < s->bank) {
            int d = rs_rng_range(&w->rng, 256), hit = trace(w, i, d);
            if (hit >= 0 && foes(w, i, hit)) shoot = d;
        }
    }
    if (shoot >= 0) {
        in->spit = shoot & 255;
        if (t->human) { t->b_tap = 5; t->wdir = shoot & 255; in->spit = -1; }
        return;
    }

    /* the walk */
    if (--t->b_think <= 0) choose_goal(w, i, foe, s);
    if (t->b_ram) {
        int dx = fx - x, dy = fy - y;
        t->b_gx = fx / CELL, t->b_gy = fy / CELL;
        if (dx * dx + dy * dy < 62 * 62 && in_sight(w, x, y, fx, fy) && t->rest >= FRESH_REST && !t->tired) {
            in->dir = dir_to(dx, dy);
            in->b = 1;
            t->b_hold = 26;
            t->b_ram = 0;
            t->b_think = 30;
            return;
        }
    }
    int cx = x / CELL, cy = y / CELL, sx, sy;
    if (cx == t->b_gx && cy == t->b_gy && !t->b_ram) return;                            /* there: it waits */
    if (!next_step(w, cx, cy, t->b_gx, t->b_gy, &sx, &sy)) { t->b_think = 0; return; }
    in->dir = dir_to(sx * CELL + 8 - x, sy * CELL + 8 - y);
}

void rival_decide(world *w, int i, input *in)
{
    skill s;
    rival_skill(w, w->tr[i].kind, &s);
    brain(w, i, &s, in);
}

/* the test hook's players: a first-time one, a good one, a very good one */
void bot_decide(world *w, int i, int level, input *in)
{
    /* (block: a newcomer who sees a pea come presses, mostly much too early; the good ones seldom overlook one) */
    static const skill s[BOT_LEVELS] = {{0, 0, 0, 26, 34, 15, 0, 0, 9, 0, 9, 80},
                                        {0, 0, 0, 16, 72, 40, 8, 5, 5, 0, 5, 88},
                                        {0, 0, 0, 11, 90, 60, 20, 5, 3, 0, 3, 94}};
    level = level < 0 ? 0 : level >= BOT_LEVELS ? BOT_LEVELS - 1 : level;
    *in = (input){-1, 0, 0, -1};
    if (w->phase != PH_PLAY || w->freeze) return;
    /* a lettuce or a strawberry near: that first */
    tort *t = &w->tr[i];
    for (int k = 0; k < ITEMS && t->b_think < 40; k++) {
        const item *it = &w->it[k];
        int dx = it->x - px(t->x), dy = it->y - px(t->y);
        if (it->kind != IT_NONE && dx * dx + dy * dy < 100 * 100) {
            t->b_gx = it->x / CELL, t->b_gy = it->y / CELL, t->b_ram = 0, t->b_think = 60;
        }
    }
    brain(w, i, &s[level], in);
}
