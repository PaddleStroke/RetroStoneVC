/*
 * Tortoise Shells: the rules. A walled garden, slow peas, one to four tortoises and their rivals. No drawing, no sound.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tortoiseshells/LICENSE.
 *
 * Integers only, the world's own RNG: a run is the same everywhere (the determinism tests).
 *
 * One button. Down: into the shell, at once. Up again soon: out, and a pea is spat. A pea that meets a shell just closed
 * goes back where it came from, faster; one that meets a shell closed for longer only bounces off and pushes it.
 */
#include "game.h"
#include <string.h>

/* ---- numbers ---------------------------------------------------------------------------------------------------------- */
static const int16_t SIN[65] = {
    0, 6, 13, 19, 25, 31, 38, 44, 50, 56, 62, 68, 74, 80, 86, 92, 98, 104, 109, 115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167,
    172, 177, 181, 185, 190, 194, 198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234, 237, 239, 241, 243, 245, 247, 248, 250,
    251, 252, 253, 254, 255, 255, 256, 256, 256};

int isin(int d)
{
    d &= 255;
    return d <= 64 ? SIN[d] : d <= 128 ? SIN[128 - d] : d <= 192 ? -SIN[d - 128] : -SIN[256 - d];
}
int icos(int d) { return isin(d + 64); }

int isqrt32(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    for (; b; b >>= 2) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
    }
    return (int)r;
}

int dir_to(int dx, int dy)
{
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, hi = ax > ay ? ax : ay, lo = ax > ay ? ay : ax;
    if (!hi) return 0;
    int r = (int)((int64_t)lo * 256 / hi), a = (r * 32 + r * (256 - r) / 256 * 11 + 128) / 256;     /* atan(r), 0..32 */
    if (ay > ax) a = 64 - a;
    if (dx < 0) a = 128 - a;
    if (dy < 0) a = -a;
    return a & 255;
}

int dir_diff(int a, int b) { return (int8_t)(uint8_t)(a - b); }

static int px(int32_t q) { return (int)(q >> 8); }

/* the vector dx, dy made v long */
static void aim(int32_t *vx, int32_t *vy, int32_t dx, int32_t dy, int32_t v)
{
    while (dx > 30000 || dx < -30000 || dy > 30000 || dy < -30000) { dx /= 2; dy /= 2; }
    int len = isqrt32((uint32_t)(dx * dx) + (uint32_t)(dy * dy));
    if (len < 1) { *vx = v; *vy = 0; return; }
    *vx = (int32_t)((int64_t)dx * v / len);
    *vy = (int32_t)((int64_t)dy * v / len);
}

/* ---- the garden --------------------------------------------------------------------------------------------------------- */
int cell_at(const world *w, int x, int y)
{
    if (x < 0 || y < 0 || x >= FIELD_W || y >= FIELD_H) return C_HEDGE;
    return w->cell[y / CELL][x / CELL];
}

int cell_stops(int c, int flying) { return c == C_WALL || c == C_POT || c == C_HEDGE || (!flying && c == C_POND); }

int in_sight(const world *w, int x0, int y0, int x1, int y1)
{
    int dx = x1 - x0, dy = y1 - y0, n = isqrt32((uint32_t)(dx * dx + dy * dy)) / 4 + 1;
    int ox = -dy * 3 / (n * 4), oy = dx * 3 / (n * 4);          /* the pea's own width, on both sides of the line */
    for (int i = 0; i <= n; i++) {
        int x = x0 + dx * i / n, y = y0 + dy * i / n;
        if (cell_stops(cell_at(w, x + ox, y + oy), 1) || cell_stops(cell_at(w, x - ox, y - oy), 1)) return 0;
    }
    return 1;
}

int tort_alive(const tort *t) { return t->state == TS_UP || t->state == TS_HIDE || t->state == TS_DIZZY || t->state == TS_ROLL ||
                                       (t->state == TS_FLIP && t->hp > 0); }

int foes(const world *w, int a, int b) { return a != b && (w->match || w->tr[a].human != w->tr[b].human); }

static void tort_go(tort *t, int state) { t->state = state; t->t = 0; }

static void event(world *w, int ev, int x)
{
    w->events |= ev;
    w->ev_x = x;
}

static void fx_add(world *w, int kind, int x, int y, int n)
{
    int k = 0;
    for (int i = 0; i < FXS; i++) {
        if (w->f[i].kind == FX_NONE) { k = i; break; }
        if (w->f[i].t > w->f[k].t) k = i;
    }
    w->f[k] = (fx){kind, x, y, 0, n};
}

static void item_add(world *w, int kind, int x, int y)
{
    for (int i = 0; i < ITEMS; i++)
        if (w->it[i].kind == IT_NONE) { w->it[i] = (item){kind, x, y, 0}; return; }
}

static void points(world *w, tort *t, int n, int x, int y)
{
    t->score += n;
    fx_add(w, FX_POINTS, x, y - 10, n);
}

/* ---- the way into a garden ---------------------------------------------------------------------------------------------- */
static void phase_go(world *w, int phase) { w->phase = phase; w->t = 0; }

void world_garden(world *w, int n)
{
    int place[TORTS][2] = {{0}}, kinds[TORTS - 1], flip = n > 1 && rs_rng_range(&w->rng, 2);
    w->garden = n;
    w->last_layout = w->layout;
    if (!w->match && n == 1) w->layout = 0;
    else if (!w->match && n % KING_EVERY == 0) w->layout = KING_GARDEN;
    else
        do w->layout = 1 + rs_rng_range(&w->rng, GARDENS - 1);
        while (w->layout == w->last_layout || w->layout == KING_GARDEN);
    garden_load(w, w->layout, flip, place);
    w->theme = (n - 1) / (w->match ? 2 : KING_EVERY) % 3;
    memset(w->p, 0, sizeof w->p);
    memset(w->it, 0, sizeof w->it);
    for (int i = 0; i < FXS; i++)
        if (w->f[i].kind != FX_POINTS) w->f[i].kind = FX_NONE;
    int rivals = garden_rivals(w, kinds);
    /* a match: the players' places go round; a run: the player's is always A, the rivals B, C, D */
    for (int i = 0; i < TORTS; i++) {
        tort *t = &w->tr[i], old = *t;
        int k = w->match ? (i + n) % TORTS : i, x = place[k][0] * CELL + CELL / 2, y = place[k][1] * CELL + CELL / 2;
        memset(t, 0, sizeof *t);
        if (i >= w->players + rivals) continue;
        t->human = i < w->players;
        t->kind = t->human ? K_HERO : kinds[i - w->players];
        t->score = old.score;
        t->kos = old.kos;
        t->hp = t->kind != K_KING ? 1 : n > KING_EVERY ? 3 : 2;
        t->leaf = old.leaf && t->human;
        t->x = x * Q8_ONE;
        t->y = y * Q8_ONE;
        t->from_x = t->x;
        t->from_y = t->y;
        if (t->human && old.state) { t->from_x = old.x; t->from_y = old.y; }
        else if (x < FIELD_W / 3) t->from_x = -40 * Q8_ONE;
        else if (x > FIELD_W * 2 / 3) t->from_x = (FIELD_W + 40) * Q8_ONE;
        else t->from_y = (y < FIELD_H / 2 ? -40 : FIELD_H + 40) * Q8_ONE;
        t->dir = dir_to(FIELD_W / 2 - x, FIELD_H / 2 - y);
        t->rest = 1000;
        t->reload = t->human ? 0 : 50 + i * 40;
        t->spit_t = 1000;
        t->held = 1;                            /* a button still down does nothing until it is let go */
        t->b_think = i * 9;
        tort_go(t, TS_ROLL);
    }
    /* after the big one: a lettuce to wear, in the middle of things */
    if (!w->match && n > 1 && n % KING_EVERY == 1) {
        int best = -1, bx = 0, by = 0;
        for (int y = 1; y < GH - 1; y++)
            for (int x = 1; x < GW - 1; x++) {
                int d = (x - GW / 2) * (x - GW / 2) + (y - GH / 2) * (y - GH / 2);
                if (w->cell[y][x] == C_SOIL && (best < 0 || d < best)) { best = d; bx = x; by = y; }
            }
        item_add(w, IT_LETTUCE, bx * CELL + CELL / 2, by * CELL + CELL / 2);
    }
    w->pod_t = 0;
    w->pod_wait = !w->match && n < POD_FROM ? LATE_T : POD_EVERY;
    w->winner = -1;
    w->late = 0;
    w->volley = 0;
    phase_go(w, PH_INTRO);
}

void world_init(world *w, int players, uint32_t seed)
{
    memset(w, 0, sizeof *w);
    w->seed = seed;
    rs_rng_seed(&w->rng, seed ? seed : 1);
    w->players = players < 1 ? 1 : players > MAX_PLAYERS ? MAX_PLAYERS : players;
    w->match = w->players > 1;
    w->layout = -1;
    w->seen_min = 1000;
    w->culprit = -1;
    world_garden(w, 1);
}

/* ---- the peas ------------------------------------------------------------------------------------------------------------ */
static void pea_turned(world *w, pea *p) { p->serial = ++w->serial; p->since = 0; }

static pea *pea_new(world *w, int owner, int32_t x, int32_t y, int32_t v)
{
    pea *p = NULL;
    for (int i = 0; i < PEAS && !p; i++)
        if (!w->p[i].on) p = &w->p[i];
    if (!p) return NULL;
    memset(p, 0, sizeof *p);
    p->on = 1;
    p->owner = owner;
    p->x = x, p->y = y, p->v = v;
    pea_turned(w, p);
    for (int k = 0; k < PEA_TRAIL; k++) p->tx[k] = x, p->ty[k] = y;
    return p;
}

static int peas_of(const world *w, int i)
{
    int n = 0;
    for (int k = 0; k < PEAS; k++) n += w->p[k].on && w->p[k].owner == i;
    return n;
}

static void pea_pop(world *w, pea *p)
{
    p->on = 0;
    fx_add(w, FX_PUFF, px(p->x), px(p->y), 0);
    event(w, EV_POP, px(p->x));
}

static void spit(world *w, int i, int dir, int32_t v, int seen)
{
    tort *t = &w->tr[i];
    int32_t x = t->x + icos(dir) * 10, y = t->y + isin(dir) * 10;
    if (cell_stops(cell_at(w, px(x), px(y)), 1)) { x = t->x; y = t->y; }
    pea *p = pea_new(w, i, x, y, v);
    if (!p) return;
    p->vx = icos(dir) * v / Q8_ONE;
    p->vy = isin(dir) * v / Q8_ONE;
    p->seen = seen;
    t->spit_t = 0;
    event(w, EV_SPIT, px(t->x));
}

/* where a player's pea goes: where the tortoise looks, or to the other one in sight that is nearly there */
static int assisted(const world *w, int i)
{
    const tort *t = &w->tr[i];
    int best = ASSIST + 1, dir = t->dir;
    for (int k = 0; k < TORTS; k++) {
        const tort *o = &w->tr[k];
        if (!foes(w, i, k) || !tort_alive(o) || o->state == TS_FLIP) continue;
        int d = dir_to((int)(o->x - t->x), (int)(o->y - t->y)), off = dir_diff(d, t->dir);
        if (off < 0) off = -off;
        if (off < best && in_sight(w, px(t->x), px(t->y), px(o->x), px(o->y))) { best = off; dir = d; }
    }
    return dir;
}

static void pot_break(world *w, int cx, int cy)
{
    int x = cx * CELL + CELL / 2, y = cy * CELL + CELL / 2;
    w->cell[cy][cx] = C_SHARDS;
    fx_add(w, FX_POT, x, y, 0);
    event(w, EV_POT, x);
    if (rs_rng_range(&w->rng, 100) < BERRY_ODDS) item_add(w, IT_BERRY, x, y);
}

/* the pea meets a wall on this axis: back, 1 if that was one bounce too many */
static int pea_bounce(world *w, pea *p, int32_t nx, int32_t ny)
{
    int cx = px(nx) / CELL, cy = px(ny) / CELL;
    if (cell_at(w, px(nx), px(ny)) == C_POT) pot_break(w, cx, cy);
    if (++p->bounces > PEA_BOUNCES) { pea_pop(w, p); return 1; }
    pea_turned(w, p);
    event(w, EV_BOUNCE, px(p->x));
    return 0;
}

/* the nearest player's distance from a place, px */
static int human_near(const world *w, int32_t x, int32_t y)
{
    int near = 1000;
    for (int k = 0; k < w->players; k++) {
        if (!tort_alive(&w->tr[k])) continue;
        int dx = px(w->tr[k].x - x), dy = px(w->tr[k].y - y), d = isqrt32((uint32_t)(dx * dx + dy * dy));
        if (d < near) near = d;
    }
    return near;
}

/* sent back by tortoise i's shell, just closed: to the one that sent it if a pea gets there, else the way it came */
static void pea_back(world *w, pea *p, int i)
{
    tort *t = &w->tr[i];
    int to = p->owner >= 0 && foes(w, i, p->owner) && tort_alive(&w->tr[p->owner]) ? p->owner : -1, near = 1 << 30;
    int x = px(p->x), y = px(p->y);
    if (to >= 0 && !in_sight(w, x, y, px(w->tr[to].x), px(w->tr[to].y))) to = -2;       /* round a corner: the same way back */
    for (int k = 0; to == -1 && k < TORTS; k++) {
        const tort *o = &w->tr[k];
        int dx = px(o->x) - x, dy = px(o->y) - y, d = dx * dx + dy * dy;
        if (foes(w, i, k) && tort_alive(o) && o->state != TS_FLIP && d < near && in_sight(w, x, y, px(o->x), px(o->y))) near = d;
    }
    for (int k = 0; to == -1 && near < 1 << 30 && k < TORTS; k++) {
        int dx = px(w->tr[k].x) - x, dy = px(w->tr[k].y) - y;
        if (foes(w, i, k) && tort_alive(&w->tr[k]) && dx * dx + dy * dy == near) to = k;
    }
    p->v = p->v * (t->human ? PEA_BACK : PEA_BACK_RIVAL) / 256;
    if (p->v < PEA_BACK_MIN) p->v = PEA_BACK_MIN;
    if (p->v > PEA_MAX) p->v = PEA_MAX;
    if (!t->human) {                            /* a player can always see it and press */
        int32_t most = (human_near(w, p->x, p->y) - SHELL_R) * Q8_ONE / BACK_MIN;
        if (p->v > most && most > 0) p->v = most;
    }
    if (to >= 0) aim(&p->vx, &p->vy, w->tr[to].x - p->x, w->tr[to].y - p->y, p->v);
    else aim(&p->vx, &p->vy, -p->vx, -p->vy, p->v);
    p->owner = i;
    p->bounces = p->age = p->seen = 0;
    if (p->heat < HEAT_MAX) p->heat++;
    if (t->human) {
        w->met++;
        w->returns++;
        if (p->heat > w->best_heat) w->best_heat = p->heat;
    }
    pea_turned(w, p);
    t->back = 1;
    t->puffed = t->puffed > HIDE_WIN ? t->puffed - HIDE_WIN : 0;
    w->ev_heat = p->heat;
    fx_add(w, FX_RING, px(t->x), px(t->y), p->heat);
    event(w, EV_BACK, x);
}

/* ... by one closed for longer: it bounces off as off a stone, and the shell slides away */
static void pea_block(world *w, pea *p, int i)
{
    tort *t = &w->tr[i];
    int32_t nx, ny;
    aim(&nx, &ny, p->x - t->x, p->y - t->y, 256);
    int32_t dot = (p->vx * nx + p->vy * ny) / 256;
    if (dot < 0) {
        t->vx += p->vx * 5 / 4;
        t->vy += p->vy * 5 / 4;
        p->vx -= 2 * dot * nx / 256;
        p->vy -= 2 * dot * ny / 256;
    }
    p->x = t->x + nx * (SHELL_R + 1);
    p->y = t->y + ny * (SHELL_R + 1);
    if (t->human) p->owner = i, w->met++;       /* (off a rival's shell it stays whose it was: one's own makes only dizzy) */
    p->age = 0;
    if (p->bounces) p->bounces--;
    pea_turned(w, p);
    t->back = 1;
    fx_add(w, FX_CLINK, px(p->x), px(p->y), 0);
    event(w, EV_BLOCK, px(p->x));
    if (!t->human && (p->owner < 0 || !w->tr[p->owner].human) && human_near(w, p->x, p->y) < BACK_NEAR) pea_pop(w, p);
}

/* tortoise i is hit by pea p (its own too) */
static void tort_hit(world *w, int i, pea *p)
{
    tort *t = &w->tr[i], *by = p->owner >= 0 ? &w->tr[p->owner] : NULL;
    int x = px(t->x), y = px(t->y);
    t->vx = p->vx * 5 / 4;
    t->vy = p->vy * 5 / 4;
    t->windup = 0;
    p->on = 0;
    fx_add(w, FX_CLINK, px(p->x), px(p->y), 0);
    if (by == t) {                              /* its own pea, off a wall: silly, dizzy, no more */
        tort_go(t, TS_DIZZY);
        t->safe = DIZZY_ME + 30;
        event(w, EV_RAM, x);
        return;
    }
    if (t->leaf) {                              /* the lettuce it wears flies off, the tortoise goes on */
        t->leaf = 0;
        t->safe = SAFE_T;
        fx_add(w, FX_LEAF, x, y, 1);
        event(w, EV_LEAF_LOST, x);
        return;
    }
    t->hp--;
    w->culprit = p->owner;
    if (!t->human) w->freeze = HIT_STOP;        /* (a player's was the last moment, late_step) */
    if (w->match) {
        if (by && by != t && by->human) { by->kos++; points(w, by, PTS_KO, x, y); }
    } else if (!t->human) {
        int n = by && by->human ? PTS_KO + PTS_HEAT * p->heat : PTS_KO;
        if (t->kind == K_KING && t->hp <= 0) n += PTS_KING;
        w->tr[0].kos++;
        points(w, &w->tr[0], n, x, y);
    }
    if (!t->human && t->hp > 0) {               /* the big one: dizzy, then angrier */
        tort_go(t, TS_DIZZY);
        t->safe = DIZZY_T + 40;
        event(w, EV_KO, x);
        return;
    }
    tort_go(t, TS_FLIP);
    t->safe = FLIP_T + SAFE_T;
    event(w, t->human ? EV_HURT : EV_KO, x);
}

static void pea_step(world *w, pea *p)
{
    int n = p->v / (3 * Q8_ONE) + 1, lesson = !w->match && w->garden == 1 && !w->met;
    int slow = lesson && p->owner != 0 && human_near(w, p->x, p->y) < LESSON_NEAR ? 2 : 1;
    if (p->age % 2 == 0) {
        for (int k = PEA_TRAIL - 1; k > 0; k--) p->tx[k] = p->tx[k - 1], p->ty[k] = p->ty[k - 1];
        p->tx[0] = p->x, p->ty[0] = p->y;
    }
    p->age++;
    p->since++;
    p->seen++;
    for (int s = 0; s < n && p->on; s++) {
        int32_t nx = p->x + p->vx / n / slow, ny = p->y + p->vy / n / slow, ex = p->vx > 0 ? 2 * Q8_ONE : -2 * Q8_ONE, ey = p->vy > 0 ? 2 * Q8_ONE : -2 * Q8_ONE;
        if (cell_stops(cell_at(w, px(nx + ex), px(p->y)), 1)) {
            if (pea_bounce(w, p, nx + ex, p->y)) return;
            p->vx = -p->vx;
            nx = p->x;
        }
        if (cell_stops(cell_at(w, px(nx), px(ny + ey)), 1)) {
            if (pea_bounce(w, p, nx, ny + ey)) return;
            p->vy = -p->vy;
            ny = p->y;
        }
        p->x = nx, p->y = ny;
        for (int i = 0; i < TORTS && p->on; i++) {
            tort *t = &w->tr[i];
            if (t->state != TS_UP && t->state != TS_HIDE && t->state != TS_DIZZY) continue;
            if (p->owner == i && !p->bounces && p->age < PEA_SAFE_T) continue;
            if (t->safe > 0 && t->state != TS_HIDE) continue;
            int32_t dx = (p->x - t->x) / 16, dy = (p->y - t->y) / 16;
            int r = (t->state == TS_HIDE ? SHELL_R : t->human ? BODY_R_ME : BODY_R) + (t->kind == K_KING ? 4 : 0);
            if (dx * dx + dy * dy > r * r * 256) continue;
            if (t->state != TS_HIDE && t->human && p->owner != i) {     /* the last moment: late_step */
                if (p->seen < w->seen_min) w->seen_min = p->seen;
                p->brush = i + 1;
                w->late = GRACE_T;
                return;
            }
            if (t->state != TS_HIDE) tort_hit(w, i, p);
            else if (t->fresh && t->hide_t <= (lesson ? LESSON_T : PERFECT_T) && (t->human || human_near(w, t->x, t->y) >= BACK_NEAR)) pea_back(w, p, i);
            else pea_block(w, p, i);
        }
    }
}

static void peas_step(world *w)
{
    for (int i = 0; i < PEAS; i++)
        if (w->p[i].on) pea_step(w, &w->p[i]);
    for (int i = 0; i < PEAS; i++)              /* two peas that meet: both gone */
        for (int k = i + 1; k < PEAS && w->p[i].on; k++) {
            pea *a = &w->p[i], *b = &w->p[k];
            if (!b->on || a->brush || b->brush || (a->owner == b->owner && a->age < PEA_SAFE_T * 3)) continue;
            int32_t dx = (a->x - b->x) / 16, dy = (a->y - b->y) / 16;
            if (dx * dx + dy * dy <= 6 * 6 * 256) { pea_pop(w, a); pea_pop(w, b); }
        }
}

/* ---- the tortoises ------------------------------------------------------------------------------------------------------- */
static int free_at(const world *w, int32_t x, int32_t y)
{
    int x0 = px(x) - BOX, x1 = px(x) + BOX - 1, y0 = px(y) - BOX, y1 = px(y) + BOX - 1;
    return !cell_stops(cell_at(w, x0, y0), 0) && !cell_stops(cell_at(w, x1, y0), 0) && !cell_stops(cell_at(w, x0, y1), 0) &&
           !cell_stops(cell_at(w, x1, y1), 0);
}

/* moves it, an axis at a time; bits: 1 stopped sideways, 2 up or down */
static int tort_move(world *w, tort *t, int32_t dx, int32_t dy)
{
    int stop = 0;
    if (dx) { if (free_at(w, t->x + dx, t->y)) t->x += dx; else stop |= 1; }
    if (dy) { if (free_at(w, t->x, t->y + dy)) t->y += dy; else stop |= 2; }
    return stop;
}

/* a walk: along a wall's corner it slips round, a thumb need not find the gap to the pixel */
static void tort_walk(world *w, tort *t, int dir, int32_t v)
{
    int32_t dx = icos(dir) * v / Q8_ONE, dy = isin(dir) * v / Q8_ONE;
    int stop = tort_move(w, t, dx, dy);
    if ((stop & 1) && dy < v / 3 && dy > -v / 3) {
        int32_t off = (px(t->y) / CELL * CELL + CELL / 2) * Q8_ONE - t->y, go = off > v ? v : off < -v ? -v : off;
        if (!cell_stops(cell_at(w, px(t->x) + (dx > 0 ? CELL : -CELL), px(t->y)), 0)) tort_move(w, t, 0, go);
    }
    if ((stop & 2) && dx < v / 3 && dx > -v / 3) {
        int32_t off = (px(t->x) / CELL * CELL + CELL / 2) * Q8_ONE - t->x, go = off > v ? v : off < -v ? -v : off;
        if (!cell_stops(cell_at(w, px(t->x), px(t->y) + (dy > 0 ? CELL : -CELL)), 0)) tort_move(w, t, go, 0);
    }
    t->walk++;
}

/* what pushes it: a slide, a knock */
static void tort_drift(world *w, tort *t)
{
    if (!t->vx && !t->vy) return;
    int stop = tort_move(w, t, t->vx, t->vy);
    if (stop & 1) t->vx = -t->vx * 3 / 4;
    if (stop & 2) t->vy = -t->vy * 3 / 4;
    if (stop && (t->vx > RAM_V || t->vx < -RAM_V || t->vy > RAM_V || t->vy < -RAM_V)) event(w, EV_BLOCK, px(t->x));
    t->vx = t->vx * SLIDE_KEEP / 256;
    t->vy = t->vy * SLIDE_KEEP / 256;
    if (t->vx < 24 && t->vx > -24 && t->vy < 24 && t->vy > -24) t->vx = t->vy = 0;
}

static void head_in(world *w, tort *t, const input *in)
{
    tort_go(t, TS_HIDE);
    t->hide_t = 0;
    t->fresh = t->rest >= FRESH_REST + (t->human && t->idle > IDLE_FREE ? (t->idle - IDLE_FREE) * IDLE_REST : 0);
    t->puffed += t->fresh ? HIDE_COST : HIDE_COST_HASTY;
    t->dry = in->b && !in->a;
    t->back = 0;
    t->want = 0;
    t->windup = 0;
    if (in->dir >= 0 && t->fresh) {
        t->vx = icos(in->dir) * SLIDE_V / Q8_ONE;
        t->vy = isin(in->dir) * SLIDE_V / Q8_ONE;
    }
    event(w, EV_HIDE, px(t->x));
}

/* a pea touches a player: the world holds its breath, a press now still counts (a phone is late) */
static void late_step(world *w, const input in[MAX_PLAYERS])
{
    int left = 0;
    w->late--;
    for (int k = 0; k < PEAS; k++) {
        pea *p = &w->p[k];
        if (!p->on || !p->brush) continue;
        int i = p->brush - 1;
        tort *t = &w->tr[i];
        int held = in[i].a || in[i].b;
        if (t->state == TS_UP && held && (!t->held || t->want) && !t->tired) {
            head_in(w, t, &in[i]);
            t->vx = t->vy = 0;
            t->fresh = 0;                       /* saved, no more: the pea only bounces off */
            t->held = 1;
        }
        if (t->state == TS_HIDE) { p->brush = 0; pea_block(w, p, i); }
        else if (!w->late) {
            p->brush = 0;
            if (t->state == TS_UP && !t->safe) tort_hit(w, i, p);
        } else left++;
    }
    if (!left) w->late = 0;
}

static void head_out(world *w, int i, int held)
{
    tort *t = &w->tr[i];
    tort_go(t, TS_UP);
    t->rest = 0;
    t->idle = t->back ? 0 : t->idle < IDLE_MOST ? t->idle + 1 : IDLE_MOST;
    t->vx /= 3, t->vy /= 3;
    if (t->puffed >= HIDE_MAX) {
        t->tired = TIRED_T;
        event(w, EV_TIRED, px(t->x));
    } else if (!held && t->human && t->hide_t <= TAP_T && !t->back && !t->dry && !t->reload && peas_of(w, i) < PEAS_EACH) {
        t->dir = assisted(w, i);
        spit(w, i, t->dir, PEA_V, 0);
        t->reload = RELOAD;
    }
}

static void rival_spit(world *w, int i, const input *in)
{
    tort *t = &w->tr[i];
    skill s;
    rival_skill(w, t->kind, &s);
    if (!t->windup && in->spit >= 0 && !t->reload && !w->volley && peas_of(w, i) < PEAS_EACH) {
        int way = (human_near(w, t->x, t->y) - 10 - BODY_R_ME) * Q8_ONE / s.pea_v;
        t->windup = s.windup + rs_rng_range(&w->rng, 11);  /* (nobody hides in time with it by rhythm) */
        if (t->windup + way < ACT_MIN) t->windup = ACT_MIN - (way > 0 ? way : 0);      /* near: a longer breath */
        t->breath = t->windup;
        w->volley = w->match ? VOLLEY_MIN : VOLLEY - w->garden * 4;
        if (w->volley < VOLLEY_MIN) w->volley = VOLLEY_MIN;
        t->wdir = t->dir = in->spit;
        event(w, EV_WINDUP, px(t->x));
    } else if (t->windup && !--t->windup) {
        int way = (human_near(w, t->x, t->y) - 10 - BODY_R_ME) * Q8_ONE / s.pea_v;
        if (t->breath + way < ACT_MIN) {                /* a player came nearer meanwhile: longer still */
            t->windup = 1;
            t->breath++;
            return;
        }
        t->dir = t->wdir;
        spit(w, i, t->dir, s.pea_v, t->breath);
        if (t->kind == K_KING)                  /* a fan of three */
            for (int k = -1; k < 2; k += 2) spit(w, i, (t->dir + k * 14) & 255, s.pea_v, t->breath);
        t->reload = s.reload + rs_rng_range(&w->rng, s.reload / 3 + 1);
    }
}

static void tort_step(world *w, int i, const input *in)
{
    tort *t = &w->tr[i];
    int held = in->a || in->b, press = held && !t->held;
    t->held = held;
    t->t++;
    if (t->reload > 0) t->reload--;
    if (t->tired > 0) t->tired--;
    if (t->safe > 0) t->safe--;
    if (t->want > 0) t->want--;
    if (t->spit_t < 1000) t->spit_t++;
    if (press) t->want = REST + 2;
    tort_drift(w, t);
    switch (t->state) {
    case TS_UP: {
        int32_t v = WALK_V;
        if (t->rest < 1000) t->rest++;
        if (t->puffed > 0) t->puffed--;
        if (t->rest >= IDLE_OVER) t->idle = 0;
        if (!t->human) {
            skill s;
            rival_skill(w, t->kind, &s);
            v = s.walk;
        }
        if (t->want && held && t->rest >= REST && !t->tired) { head_in(w, t, in); break; }
        if (!t->human) rival_spit(w, i, in);
        if (in->dir >= 0 && !t->windup) {
            t->dir = in->dir;
            tort_walk(w, t, in->dir, v);
        } else if (in->dir < 0) t->walk = 0;
        break;
    }
    case TS_HIDE:
        t->hide_t++;
        t->puffed++;
        if (in->dir >= 0) t->dir = in->dir;     /* it turns in its shell: out it comes looking there */
        if ((!held && t->hide_t >= HIDE_MIN) || t->puffed >= HIDE_MAX) head_out(w, i, held);
        break;
    case TS_DIZZY:
        if (t->t >= (t->human ? DIZZY_ME : DIZZY_T)) { tort_go(t, TS_UP); t->rest = REST; }
        break;
    case TS_FLIP:
        if (t->t < FLIP_T) break;
        if (t->hp > 0) { tort_go(t, TS_UP); t->rest = 1000; }
        else if (!t->human || w->match) {
            fx_add(w, FX_PUFF, px(t->x), px(t->y), 1);
            tort_go(t, TS_OFF);
        }
        break;
    default:
        break;
    }
}

static int32_t speed(const tort *t)
{
    int32_t a = t->vx < 0 ? -t->vx : t->vx, b = t->vy < 0 ? -t->vy : t->vy;
    return a > b ? a + b / 2 : b + a / 2;
}

/* two tortoises that touch: a sliding shell knocks the other one away, dizzy if its head is out; else they only push */
static void torts_touch(world *w)
{
    for (int i = 0; i < TORTS; i++)
        for (int k = i + 1; k < TORTS; k++) {
            tort *a = &w->tr[i], *b = &w->tr[k];
            if (!tort_alive(a) || !tort_alive(b) || a->state == TS_ROLL || b->state == TS_ROLL) continue;
            int32_t dx = b->x - a->x, dy = b->y - a->y;
            int d = isqrt32((uint32_t)((dx / 16) * (dx / 16) + (dy / 16) * (dy / 16))), r = TOUCH_R * 16;
            if (a->kind == K_KING || b->kind == K_KING) r += 4 * 16;
            if (d >= r) continue;
            int32_t nx, ny;
            aim(&nx, &ny, dx, dy, 256);
            if (speed(b) > speed(a)) { tort *s = a; a = b; b = s; nx = -nx; ny = -ny; }
            int32_t into = (a->vx * nx + a->vy * ny) / 256;
            if (a->state == TS_HIDE && into > RAM_V) {
                int32_t give = b->kind == K_KING ? into / 2 : into;
                b->vx += nx * give / 256, b->vy += ny * give / 256;
                a->vx -= nx * into / 256, a->vy -= ny * into / 256;
                if (b->state == TS_UP && !b->safe) {
                    tort_go(b, TS_DIZZY);
                    b->windup = 0;
                    if (b->human) b->safe = DIZZY_ME + 30;     /* dizzy it can't hide: no pea hurts it */
                }
                fx_add(w, FX_CLINK, px((a->x + b->x) / 2), px((a->y + b->y) / 2), 0);
                event(w, EV_RAM, px(b->x));
            }
            int32_t push = (r - d) * 8;                         /* half each */
            tort_move(w, a, -nx * push / 256, -ny * push / 256);
            tort_move(w, b, nx * push / 256, ny * push / 256);
        }
}

/* ---- the rest of the garden -------------------------------------------------------------------------------------------- */
static void items_step(world *w)
{
    for (int i = 0; i < ITEMS; i++) {
        item *it = &w->it[i];
        if (it->kind == IT_NONE) continue;
        if (++it->t >= ITEM_T && it->kind == IT_BERRY) { it->kind = IT_NONE; continue; }
        for (int k = 0; k < w->players; k++) {
            tort *t = &w->tr[k];
            int dx = px(t->x) - it->x, dy = px(t->y) - it->y;
            if ((t->state != TS_UP && t->state != TS_HIDE) || dx * dx + dy * dy > 13 * 13) continue;
            if (it->kind == IT_LETTUCE && !t->leaf) {
                t->leaf = 1;
                fx_add(w, FX_LEAF, it->x, it->y, 0);
                event(w, EV_LEAF, it->x);
            } else {
                points(w, t, w->match ? 1 : it->kind == IT_LETTUCE ? PTS_LEAF : PTS_BERRY, it->x, it->y);
                event(w, EV_ITEM, it->x);
            }
            it->kind = IT_NONE;
            break;
        }
    }
}

/* the pods in the hedge: a ripe one swells, then a wild pea flies out of it */
static void pods_step(world *w)
{
    int late = w->t - (w->match ? LATE_T_MATCH : LATE_T);
    if (w->pod_t > 0) {
        if (++w->pod_t < POD_T) return;
        int32_t x = (w->pod_x * CELL + CELL / 2) * Q8_ONE, y = (w->pod_y * CELL + CELL / 2) * Q8_ONE;
        int dir = (w->pod_dir + rs_rng_range(&w->rng, 57) - 28) & 255, v = Q8(130) + w->garden * 5;
        if (late > 0 && !w->match) {            /* nobody sits a garden out: now they look for the player */
            int d = dir_diff(dir_to(px(w->tr[0].x - x), px(w->tr[0].y - y)), w->pod_dir);
            dir = (w->pod_dir + (d > 44 ? 44 : d < -44 ? -44 : d)) & 255;
        }
        pea *p = pea_new(w, -1, x + icos(w->pod_dir) * 11, y + isin(w->pod_dir) * 11, v > Q8(200) ? Q8(200) : v);
        if (p) p->seen = POD_T, p->vx = icos(dir) * p->v / Q8_ONE, p->vy = isin(dir) * p->v / Q8_ONE;
        event(w, EV_SPIT, px(x));
        w->pod_t = 0;
        w->pod_wait = POD_EVERY - w->garden * 8;
        if (late > 0) w->pod_wait = POD_LATE - late / 6;
        if (w->pod_wait < POD_FAST) w->pod_wait = POD_FAST;
        return;
    }
    if (late > 0 && w->pod_wait > POD_LATE) w->pod_wait = POD_LATE;
    if (--w->pod_wait > 0 && late != 0) return;
    int side = rs_rng_range(&w->rng, 4), x, y;
    if (side < 2) x = 2 + rs_rng_range(&w->rng, GW - 4), y = side ? GH - 1 : 0;
    else y = 2 + rs_rng_range(&w->rng, GH - 4), x = side == 3 ? GW - 1 : 0;
    int dir = side == 0 ? 64 : side == 1 ? 192 : side == 2 ? 0 : 128;
    if (cell_stops(cell_at(w, x * CELL + 8 + icos(dir) / 16, y * CELL + 8 + isin(dir) / 16), 1)) return;        /* a wall there: again */
    w->pod_x = x, w->pod_y = y, w->pod_dir = dir, w->pod_t = 1;
    event(w, EV_POD, x * CELL);
}

static void garden_over(world *w)
{
    int up = 0, humans = 0, rivals = 0, last = -1;
    for (int i = 0; i < TORTS; i++) {
        if (!tort_alive(&w->tr[i])) continue;
        up++, last = i;
        if (w->tr[i].human) humans++; else rivals++;
    }
    if (w->match) {
        if (up > 1 && humans) return;
        w->winner = up == 1 ? last : -1;
        if (w->winner >= 0 && w->tr[last].human) points(w, &w->tr[last], PTS_ROUND, px(w->tr[last].x), px(w->tr[last].y));
        phase_go(w, w->garden >= ROUNDS ? PH_OVER : PH_CLEAR);
        event(w, w->garden >= ROUNDS ? EV_OVER | EV_CLEAR : EV_CLEAR, FIELD_W / 2);
    } else if (!humans) {                       /* the one that did it is glad: one sees who it was */
        w->winner = w->culprit > 0 && w->tr[w->culprit].state != TS_OFF ? w->culprit : -1;
        phase_go(w, PH_OVER);
        event(w, EV_OVER, FIELD_W / 2);
    } else if (!rivals) {
        points(w, &w->tr[0], PTS_CLEAR, px(w->tr[0].x), px(w->tr[0].y) - 8);
        w->winner = 0;
        phase_go(w, PH_CLEAR);
        event(w, EV_CLEAR, FIELD_W / 2);
    } else return;
    for (int k = 0; k < PEAS; k++)
        if (w->p[k].on) { w->p[k].on = 0; fx_add(w, FX_PUFF, px(w->p[k].x), px(w->p[k].y), 0); }
    w->pod_t = 0;
    if (w->winner >= 0 && w->tr[w->winner].state != TS_FLIP) tort_go(&w->tr[w->winner], TS_CHEER);
}

void world_step(world *w, const input in[MAX_PLAYERS])
{
    w->events = 0;
    if (w->freeze > 0) { w->freeze--; return; }
    if (w->late > 0) { late_step(w, in); return; }
    if (w->volley > 0) w->volley--;
    w->t++;
    w->total++;
    for (int i = 0; i < FXS; i++)
        if (w->f[i].kind != FX_NONE && ++w->f[i].t >= (w->f[i].kind == FX_POINTS ? 50 : 24)) w->f[i].kind = FX_NONE;
    if (w->phase == PH_INTRO) {
        for (int i = 0; i < TORTS; i++) {
            tort *t = &w->tr[i];
            t->t++;
            if (i < w->players) t->held = in[i].a || in[i].b;
            if (w->t == INTRO_T && t->state == TS_ROLL) tort_go(t, TS_UP);
        }
        if (w->t >= INTRO_T) { phase_go(w, PH_PLAY); event(w, EV_START, FIELD_W / 2); }
        return;
    }
    if (w->phase != PH_PLAY) {                  /* the flipped ones slide on, the winner is glad */
        static const input none = {-1, 0, 0, -1};
        for (int i = 0; i < TORTS; i++) {
            int state = w->tr[i].state;
            if (state == TS_FLIP || state == TS_CHEER) tort_step(w, i, &none);
            if (i < w->players) w->tr[i].held = in[i].a || in[i].b;
        }
        if (w->phase == PH_CLEAR && w->t >= (w->match ? ROUND_T : CLEAR_T)) world_garden(w, w->garden + 1);
        return;
    }
    pods_step(w);
    for (int i = 0; i < TORTS; i++) {
        if (w->tr[i].state == TS_OFF) continue;
        input b = {-1, 0, 0, -1};
        if (i < w->players) b = in[i];
        else rival_decide(w, i, &b);
        tort_step(w, i, &b);
    }
    torts_touch(w);
    peas_step(w);
    items_step(w);
    garden_over(w);
}
