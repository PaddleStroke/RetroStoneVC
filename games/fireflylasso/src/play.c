/*
 * Firefly Lasso: the rules. No drawing, no sound, no floating point: the same inputs give the same run.
 *
 * A hero leaves a trail of points, one every STEP px. Each frame its last step is held against its own trail: a loop
 * closes where the two cross, or where they were nearest when they pass within CLOSE_R, and only if there is something in
 * it: an empty knot is no loop, the trail stays. What is inside is decided by the winding number (loop_inside), so a
 * crooked loop, a figure of eight or a spiral all hold what they seem to hold.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/fireflylasso/LICENSE.
 */
#include "game.h"
#include <stdlib.h>
#include <string.h>

#define PX(v) ((int)((v) / Q8_ONE))
#define TR(p, i) ((p)->tr[(i) & (TRAIL_RING - 1)])

/* ---- small mathematics -------------------------------------------------------------------------------------------- */
static const int16_t QSIN[65] = {
    0, 402, 804, 1205, 1606, 2006, 2404, 2801, 3196, 3590, 3981, 4370, 4756, 5139, 5520, 5897, 6270, 6639, 7005, 7366, 7723, 8076,
    8423, 8765, 9102, 9434, 9760, 10080, 10394, 10702, 11003, 11297, 11585, 11866, 12140, 12406, 12665, 12916, 13160, 13395, 13623,
    13842, 14053, 14256, 14449, 14635, 14811, 14978, 15137, 15286, 15426, 15557, 15679, 15791, 15893, 15986, 16069, 16143, 16207,
    16261, 16305, 16340, 16364, 16379, 16384};
int isin(int a)
{
    a = (a & 65535) >> 8;
    int q = a >> 6, i = a & 63, v = q & 1 ? QSIN[64 - i] : QSIN[i];
    return q & 2 ? -v : v;
}
int icos(int a) { return isin(a + 16384); }
int isqrt32(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    for (; b; b >>= 2) {
        if (v >= r + b) v -= r + b, r = (r >> 1) + b;
        else r >>= 1;
    }
    return (int)r;
}
int iatan2(int y, int x)
{
    int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, a;
    if (!ax && !ay) return 0;
    while (ax > 8000 || ay > 8000) ax >>= 1, ay >>= 1;
    /* atan(z) = z (pi/4 + 0.273 (1 - z)), z <= 1 */
    int z = ax > ay ? ay * 4096 / ax : ax * 4096 / ay;
    a = z * (8192 + 2847 * (4096 - z) / 4096) / 4096;
    if (ay > ax) a = 16384 - a;
    if (x < 0) a = 32768 - a;
    return (y < 0 ? -a : a) & 65535;
}
static int dist(int dx, int dy) { return isqrt32((uint32_t)(dx * dx + dy * dy)); }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* > 0: c is on the left of a -> b */
static int side_of(pt a, pt b, int x, int y) { return (b.x - a.x) * (y - a.y) - (x - a.x) * (b.y - a.y); }
int loop_inside(const pt *p, int n, int x, int y)
{
    int wn = 0;
    for (int i = 0; i < n; i++) {
        pt a = p[i], b = p[i + 1 < n ? i + 1 : 0];
        if (a.y <= y) wn += b.y > y && side_of(a, b, x, y) > 0;
        else wn -= b.y <= y && side_of(a, b, x, y) < 0;
    }
    return wn != 0;
}
/* the distance (Q4) from (x, y) to a -> b */
static int seg_dist(pt a, pt b, int x, int y)
{
    int dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy, t = (x - a.x) * dx + (y - a.y) * dy;
    if (l <= 0 || t <= 0) return dist(x - a.x, y - a.y);
    if (t >= l) return dist(x - b.x, y - b.y);
    int k = (int)((int64_t)t * 256 / l);
    return dist(x - a.x - dx * k / 256, y - a.y - dy * k / 256);
}
static int crosses(pt a, pt b, pt c, pt d)
{
    int s1 = side_of(a, b, c.x, c.y) > 0, s2 = side_of(a, b, d.x, d.y) > 0;
    int s3 = side_of(c, d, a.x, a.y) > 0, s4 = side_of(c, d, b.x, b.y) > 0;
    return s1 != s2 && s3 != s4;
}

/* ---- the run's age ------------------------------------------------------------------------------------------------- */
int light_life(const world *w)
{
    static const int16_t tab[][2] = LIFE_TABLE;
    int n = (int)(sizeof tab / sizeof *tab), s = w->clock;
    for (int i = 1; i < n; i++)
        if (s < tab[i][0] * SEC) {
            int t0 = tab[i - 1][0] * SEC, t1 = tab[i][0] * SEC;
            return tab[i - 1][1] * SEC + (tab[i][1] - tab[i - 1][1]) * SEC * (s - t0) / (t1 - t0);
        }
    return tab[n - 1][1] * SEC;
}
int world_target(const world *w)
{
    int n = FLIES_START + w->clock / FLIES_EVERY + (w->players > 1 ? 3 : 0);
    return n > FLIES_MOST ? FLIES_MOST : n;
}

/* ---- the fireflies ------------------------------------------------------------------------------------------------- */
static int free_flies(const world *w)
{
    int n = 0;
    for (int i = 0; i < MAX_FLIES; i++) n += w->f[i].state == FF_IN || w->f[i].state == FF_FREE;
    return n;
}
static void fly_place(const world *w, const firefly *f, int32_t *x, int32_t *y)     /* where it would like to be */
{
    const swarm *s = &w->s[f->swarm];
    int a = f->ph * 4096 + w->t * (150 + f->ph * 9);
    *x = s->x + s->r * icos(a) / 64;
    *y = s->y + s->r * isin(a + a / 3) / 64;
}
static firefly *new_fly(world *w)
{
    for (int i = 0; i < MAX_FLIES; i++)
        if (w->f[i].state == FF_OFF) {
            memset(&w->f[i], 0, sizeof w->f[i]);
            w->f[i].state = FF_IN;
            w->f[i].ph = rs_rng_range(&w->rng, 16);
            return &w->f[i];
        }
    return NULL;
}
static void add_swarm(world *w, int n, int x, int y)
{
    int k = 0;
    while (k < MAX_SWARMS && w->s[k].n) k++;
    if (k == MAX_SWARMS) return;
    swarm *s = &w->s[k];
    int v = 30 + w->clock / 180, a = rs_rng_range(&w->rng, 65536), ph = rs_rng_range(&w->rng, 16);
    if (v > 130) v = 130;
    s->r = 7 + n * 3;
    s->x = Q8(x), s->y = Q8(y);
    s->vx = v * icos(a) / 16384, s->vy = v * isin(a) / 16384;
    for (int i = 0; i < n; i++) {
        firefly *f = new_fly(w);
        if (!f) break;
        f->swarm = k;
        f->ph = (ph + i * 16 / n) & 15;                 /* all round the middle */
        f->t = -i * 5;
        fly_place(w, f, &f->x, &f->y);
        s->n++;
    }
}
static void spawn_swarm(world *w)
{
    int late = w->clock / (22 * SEC), n = 2 + rs_rng_range(&w->rng, 3 + (late > 2 ? 2 : late)), bx = w->w / 2, by = w->h / 2, best = -1;
    int room = world_target(w) - free_flies(w);
    if (n > room) n = room;
    for (int i = 0; i < 8; i++) {                       /* the place with the most room round it */
        int x = 28 + rs_rng_range(&w->rng, w->w - 56), y = 24 + rs_rng_range(&w->rng, w->h - 56), d = 90;
        for (int p = 0; p < w->players; p++) {
            int k = dist(PX(w->p[p].x) - x, PX(w->p[p].y) - y);
            if (k < d) d = k;
        }
        for (int k = 0; k < MAX_SWARMS; k++)
            if (w->s[k].n) {
                int e = dist(PX(w->s[k].x) - x, PX(w->s[k].y) - y);
                if (e < d) d = e;
            }
        if (d > best) best = d, bx = x, by = y;
    }
    add_swarm(w, n, bx, by);
}

static void swarms_step(world *w)
{
    for (int k = 0; k < MAX_SWARMS; k++) {
        swarm *s = &w->s[k];
        if (!s->n || w->hint) continue;
        s->x += s->vx, s->y += s->vy;
        int m = s->r + 10;
        if ((s->x < Q8(m) && s->vx < 0) || (s->x > Q8(w->w - m) && s->vx > 0)) s->vx = -s->vx;
        if ((s->y < Q8(m) && s->vy < 0) || (s->y > Q8(w->h - m - 8) && s->vy > 0)) s->vy = -s->vy;
    }
    int n = free_flies(w), want = world_target(w);
    if (w->swarm_wait) w->swarm_wait--;
    if (!w->hint && !w->swarm_wait && n + 1 < want) {
        spawn_swarm(w);
        w->swarm_wait = SWARM_WAIT;
    }
    if (w->clock >= ROSE_FIRST && w->rose_wait && !--w->rose_wait) {
        firefly *f = new_fly(w);
        if (f) {
            f->rose = 1;
            f->swarm = -1;
            f->x = Q8(24 + rs_rng_range(&w->rng, w->w - 48)), f->y = Q8(24 + rs_rng_range(&w->rng, w->h / 2));
            f->ph = rs_rng_range(&w->rng, 65536);
            w->events |= EV_ROSE;
            w->ev_x = PX(f->x);
        } else w->rose_wait = SEC;
    }
}

static void fly_gone(world *w, firefly *f, int state)
{
    if (f->swarm >= 0 && w->s[f->swarm].n) w->s[f->swarm].n--;
    if (f->rose) w->rose_wait = ROSE_EVERY;
    f->swarm = -1;
    f->state = state;
    f->t = 0;
}

static void flies_step(world *w)
{
    for (int i = 0; i < MAX_FLIES; i++) {
        firefly *f = &w->f[i];
        if (f->state == FF_OFF) continue;
        f->t++;
        if (f->state == FF_IN && f->t >= FLY_IN) f->state = FF_FREE, f->t = 0;
        if (f->state == FF_IN || f->state == FF_FREE) {
            if (f->held) f->held--, f->t -= f->rose;    /* spellbound (path_snap) */
            if (f->rose && f->held) continue;
            if (f->rose) {                              /* its own way, wide curves, then it is gone */
                f->ph += isin(w->t * 180) / 60;
                f->x += (int32_t)ROSE_V * icos(f->ph) / 16384, f->y += (int32_t)ROSE_V * isin(f->ph) / 16384;
                int out = f->x < Q8(20) || f->y < Q8(16) || f->x > Q8(w->w - 20) || f->y > Q8(w->h - 30);
                if (out) {
                    int d = (int16_t)(iatan2(PX(Q8(w->h / 2) - f->y), PX(Q8(w->w / 2) - f->x)) - f->ph);
                    f->ph += clampi(d, -1400, 1400);
                }
                if (f->state == FF_FREE && f->t > ROSE_STAY) fly_gone(w, f, FF_EATEN);
                continue;
            }
            int32_t tx, ty;
            if (f->held) continue;
            fly_place(w, f, &tx, &ty);
            f->x += (tx - f->x) / 12, f->y += (ty - f->y) / 12;
        } else if (f->state == FF_CAUGHT) {
            if (f->wait > 0) { f->wait--, f->t = 0; continue; }
            hero *h = &w->p[f->who];
            int k = f->t * f->t * 256 / (CATCH_FLY * CATCH_FLY);
            f->x = f->x0 + (int32_t)((int64_t)(h->x - f->x0) * k / 256), f->y = f->y0 + (int32_t)((int64_t)(h->y - f->y0) * k / 256);
            if (f->t < CATCH_FLY) continue;
            f->state = FF_OFF;                          /* it is there: its light, its points */
            if (h->out) continue;
            int more = f->k < LIGHT_CHAIN ? f->k : LIGHT_CHAIN;
            if (!h->light) w->events |= EV_SAVED;
            h->light += (LIGHT_FLY + LIGHT_MORE * more) * (LIGHT_MAX / 1000);
            if (h->light > LIGHT_MAX) h->light = LIGHT_MAX;
            h->ember = 0;
            h->score += f->worth;
            h->caught++;
            h->glad = 20;
            w->events |= EV_FLY;
            w->ev_x = PX(h->x);
            w->ev_k = f->k;
        } else if (f->state == FF_EATEN && f->t > 24) {
            f->state = FF_OFF;
        }
    }
}

/* ---- the loops ------------------------------------------------------------------------------------------------------- */
static void trail_clear(hero *h) { h->tail = h->ghost = h->head; h->near_t = 0; }     /* (the next point starts a new line) */

static void path_drop(hero *h) { h->path_n = h->lead = h->keep = h->turn = 0; }       /* the finger's lines forgotten */

/* the line p[0 .. n-1], closed: is this thing in it? round: a real loop, what is near the line counts */
static int caught(const pt *p, int n, int round, int32_t x, int32_t y)
{
    int qx = (int)(x / 16), qy = (int)(y / 16);
    if (loop_inside(p, n, qx, qy)) return 1;
    if (!round) return 0;
    for (int i = 0; i < n; i++)
        if (seg_dist(p[i], p[i + 1 < n ? i + 1 : 0], qx, qy) < RIM * 16) return 1;
    return 0;
}
static int is_round(const pt *p, int n)
{
    int64_t a = 0;
    for (int i = 0; i < n; i++) {
        pt u = p[i], v = p[i + 1 < n ? i + 1 : 0];
        a += (int64_t)u.x * v.y - (int64_t)v.x * u.y;
    }
    a = a < 0 ? -a : a;
    return a / 512 >= AREA_MIN;
}

/* hero p's trail from point j on closes at the hero; 0: nothing in it, no loop */
static int close_loop(world *w, int p, uint32_t j)
{
    hero *h = &w->p[p];
    loop *l = &w->lp;
    pt line[LOOP_N];
    int n = 0, flies = 0, rose = 0, pests = 0, sx = 0, sy = 0, in[MAX_FLIES], d[MAX_FLIES];
    for (uint32_t i = j; i != h->head && n < LOOP_N - 1; i++) line[n++] = TR(h, i);
    line[n].x = (int16_t)(h->x / 16), line[n++].y = (int16_t)(h->y / 16);
    int round = is_round(line, n);
    for (int i = 0; i < MAX_FLIES; i++) {
        firefly *f = &w->f[i];
        if ((f->state != FF_IN || f->t < FLY_IN / 3) && f->state != FF_FREE) continue;
        if (!caught(line, n, round, f->x, f->y)) continue;
        int at = flies++, k = dist(PX(f->x - h->x), PX(f->y - h->y));
        while (at > 0 && d[at - 1] > k) d[at] = d[at - 1], in[at] = in[at - 1], at--;
        d[at] = k, in[at] = i;                          /* the nearest first */
        rose |= f->rose;
    }
    for (int i = 0; i < MAX_WASPS; i++)
        if (w->ws[i].state == WS_FLY && caught(line, n, 0, w->ws[i].x, w->ws[i].y)) pests |= 1 << i;
    if ((w->mo.state == MO_COME || w->mo.state == MO_EAT || w->mo.state == MO_GO) && caught(line, n, 0, w->mo.x, w->mo.y)) pests |= 8;
    hero *o = &w->p[!p];
    if (w->players > 1 && !o->out && !o->safe && caught(line, n, 0, o->x, o->y)) pests |= 16;
    if (!flies && !pests) return 0;

    int gap = flies * CATCH_GAP > 60 ? 60 * 16 / flies : CATCH_GAP * 16, total = 0;
    for (int i = 0; i < flies; i++) {
        firefly *f = &w->f[in[i]];
        fly_gone(w, f, FF_CAUGHT);
        f->who = p, f->k = i + 1, f->wait = 14 + i * gap / 16;
        f->x0 = f->x, f->y0 = f->y;
        f->worth = (i + 1) * (rose ? 2 : 1);            /* the first is worth 1, the second 2, the third 3 ... */
        total += f->worth;
        sx += PX(f->x), sy += PX(f->y);
    }
    for (int i = 0; i < MAX_WASPS; i++)
        if (pests >> i & 1) {
            w->ws[i].state = WS_SPUN, w->ws[i].t = 0;
            total += WASP_PAYS, h->score += WASP_PAYS, w->lassoed++;
        }
    if (pests & 8) w->mo.state = MO_SPUN, w->mo.t = 0, total += MOTH_PAYS, h->score += MOTH_PAYS, w->lassoed++;
    if (pests & 16) {
        int take = LIGHT_MAX / 1000 * RIVAL_LIGHT;
        if (take > o->light) take = o->light;
        o->light -= take, h->light = clampi(h->light + take, 0, LIGHT_MAX);
        o->dizzy = DIZZY_T, o->safe = SAFE_T, path_drop(o);
        total += RIVAL_PAYS, h->score += RIVAL_PAYS;
        w->events |= EV_RIVAL;
    }
    if (pests) w->events |= EV_SPUN;
    memset(l, 0, sizeof *l);
    l->who = p, l->n = flies, l->rose = rose, l->np = n, l->total = total, l->big = flies >= BIG_CATCH;
    memcpy(l->p, line, (size_t)n * sizeof *line);
    if (!flies)
        for (int i = 0; i < n; i++) sx += line[i].x / 16, sy += line[i].y / 16;
    l->cx = sx / (flies ? flies : n), l->cy = sy / (flies ? flies : n);
    w->loops++;
    h->loops++;
    if (flies > h->most) h->most = flies;
    if (flies) w->hint = 0;
    w->events |= EV_CLOSE | (l->big ? EV_BIG : 0) | (rose ? EV_DOUBLE : 0);
    w->ev_x = l->cx;
    trail_clear(h);
    return 1;
}

/* after a step from `from` to where the hero is now: does it close a loop? */
static void loop_check(world *w, int p, pt from)
{
    hero *h = &w->p[p];
    pt now = {(int16_t)(h->x / 16), (int16_t)(h->y / 16)};
    uint32_t end = h->head - BACK_N, near = 0;
    int best = 1 << 20;
    if (h->head - h->ghost <= BACK_N) { h->near_t = 0; return; }
    for (uint32_t i = h->ghost; i != end; i++) {
        pt a = TR(h, i), b = TR(h, i + 1);
        if (crosses(a, b, from, now) && close_loop(w, p, i)) return;
        int dx = a.x - now.x, dy = a.y - now.y;
        if (dx > CLOSE_R * 16 || dx < -CLOSE_R * 16 || dy > CLOSE_R * 16 || dy < -CLOSE_R * 16) continue;
        int k = dist(dx, dy);
        if (k < best) best = k, near = i;
    }
    if (best >= CLOSE_R * 16) { h->near_t = 0; return; }
    /* beside its own trail: it closes when it stops getting nearer; if it goes on to cross it, the line above does it */
    if (!h->near_t++) h->near_d = best;
    if (best > h->near_d || h->near_t > CLOSE_WAIT || h->still) close_loop(w, p, near);
    if (best < h->near_d) h->near_d = best;
}

/* ---- the heroes -------------------------------------------------------------------------------------------------------- */
static void trail_add(hero *h)
{
    for (int guard = 0; guard < 8; guard++) {
        pt l = TR(h, h->head - 1);
        int x = (int)(h->x / 16), y = (int)(h->y / 16), dx = x - l.x, dy = y - l.y, d = dist(dx, dy);
        if (h->head != h->ghost && d < STEP * 16) return;
        pt *n = &TR(h, h->head);
        if (h->head == h->ghost) n->x = (int16_t)x, n->y = (int16_t)y;
        else n->x = (int16_t)(l.x + dx * STEP * 16 / d), n->y = (int16_t)(l.y + dy * STEP * 16 / d);
        h->head++;
        if (h->head - h->tail > TRAIL_N) h->tail = h->head - TRAIL_N;
        if (h->head - h->ghost > TRAIL_N + TRAIL_GHOST) h->ghost = h->head - TRAIL_N - TRAIL_GHOST;
    }
}

static void hit(world *w, int p, int ev)
{
    hero *h = &w->p[p];
    h->light -= LIGHT_MAX / 1000 * HIT_LIGHT;
    if (h->light < 0) h->light = 0;
    h->dizzy = DIZZY_T;
    h->safe = SAFE_T;
    path_drop(h);
    trail_clear(h);
    w->events |= ev;
    w->ev_x = PX(h->x);
}

static void path_push(const world *w, hero *h, int x, int y, int another)
{
    if (h->path_n == PATH_N) return;
    x = clampi(x, HERO_M, w->w - HERO_M), y = clampi(y, HERO_M, w->h - HERO_M);
    h->path[h->path_n].x = (int16_t)(x * 16), h->path[h->path_n++].y = (int16_t)(another ? -y * 16 : y * 16);
}

/* where the line drawn last begins in the path (0: it goes on from the trail) */
static int path_last(const hero *h)
{
    int i = h->path_n - 1;
    while (i > 0 && h->path[i].y > 0) i--;
    return i > 0 ? i : 0;
}

/* a finger went up near the line it drew, or near the trail, with something in between: the hero goes on to close it. What
 * is in it stays there until the hero has been round: it was caught when the finger went up, as the player sees it. */
static void path_snap(world *w, hero *h)
{
    pt l[TRAIL_RING + PATH_N];
    int n = 0, at = -1, best = SNAP_R * 16, from = path_last(h);
    h->keep = 0;
    if (!from && !h->lead) {
        for (uint32_t i = h->ghost; i != h->head; i++) l[n++] = TR(h, i);
        l[n].x = (int16_t)(h->x / 16), l[n++].y = (int16_t)(h->y / 16);
    }
    for (int i = from; i < h->path_n; i++, n++) l[n].x = h->path[i].x, l[n].y = (int16_t)abs(h->path[i].y);
    if (!n) return;
    pt e = l[n - 1];
    int way = 0;
    for (int i = n - 2; i >= 0; i--) {
        way += dist(l[i].x - l[i + 1].x, l[i].y - l[i + 1].y);
        if (way < 72 * 16) continue;
        int k = dist(l[i].x - e.x, l[i].y - e.y);
        if (k < best) best = k, at = i;
    }
    if (at < 0) return;
    int any = 0;
    for (int i = 0; i < MAX_FLIES; i++)
        any |= (w->f[i].state == FF_FREE || w->f[i].state == FF_IN) && loop_inside(l + at, n - at, (int)(w->f[i].x / 16), (int)(w->f[i].y / 16));
    for (int i = 0; i < MAX_WASPS; i++)
        any |= w->ws[i].state == WS_FLY && loop_inside(l + at, n - at, (int)(w->ws[i].x / 16), (int)(w->ws[i].y / 16));
    if (!any) return;
    path_push(w, h, l[at].x / 16, l[at].y / 16, 0);
    h->keep = 1;
    int x = (int)(h->x / 16), y = (int)(h->y / 16);
    way = 0;
    for (int i = 0; i < h->path_n; i++) {               /* how long the hero needs */
        int py = abs(h->path[i].y);
        way += dist(h->path[i].x - x, py - y);
        x = h->path[i].x, y = py;
    }
    for (int i = 0; i < MAX_FLIES; i++) {
        firefly *f = &w->f[i];
        if ((f->state == FF_FREE || f->state == FF_IN) && caught(l + at, n - at, 1, f->x, f->y)) f->held = HOLD_T + way * 16 / (FLY_V + FINGER_BOOST);
    }
}

static void finger(world *w, hero *h, const input *in)
{
    if (in->go) {
        int another = 0;
        h->still = 0;
        pt l = {(int16_t)(h->x / 16), (int16_t)(h->y / 16)};
        if (h->path_n) l = h->path[h->path_n - 1], l.y = (int16_t)abs(l.y);
        if (!h->go && dist(in->tx - l.x / 16, in->ty - l.y / 16) > LEAD_R) {
            /* what the finger draws is the loop, not the way there. The loops before it are flown first */
            if (!h->keep) h->path_n = path_last(h);
            if (h->path_n > PATH_N - 40) h->path_n = 0;
            another = h->path_n > 0;
            if (!another && h->keep) h->turn = 1;
            else if (!another) h->lead = 1, trail_clear(h);
            h->keep = 0;
        }
        if (dist(in->tx - l.x / 16, in->ty - l.y / 16) >= 5) path_push(w, h, in->tx, in->ty, another);
    } else if (h->go) {
        path_snap(w, h);
    }
    h->go = in->go;
}

/* along the finger's line */
static void fly_path(hero *h)
{
    int boost = (h->path_n - 3) * 22, left, used = 0;
    left = FLY_V + (h->lead ? FINGER_BOOST : clampi(boost, 0, FINGER_BOOST));
    while (left > 0 && used < h->path_n && !h->turn) {
        if (h->path[used].y < 0) {                      /* one loop flown, on to the next */
            h->path[used].y = (int16_t)-h->path[used].y;
            if (!h->lead) { h->turn = 1; break; }
        }
        int32_t dx = h->path[used].x * 16 - h->x, dy = h->path[used].y * 16 - h->y;
        int d = dist((int)dx / 4, (int)dy / 4) * 4;
        if (d <= left) {
            if (h->lead) h->lead = 0, trail_clear(h), left = d;     /* the line starts here */
            h->x += dx, h->y += dy;
            left -= d;
            used++;
        } else {
            h->x += dx * left / d, h->y += dy * left / d;
            left = 0;
        }
        if (d > 64) h->a = iatan2((int)dy, (int)dx);
    }
    h->path_n -= used;
    if (used) memmove(h->path, h->path + used, (size_t)h->path_n * sizeof *h->path);
}

/* the way the hero wants to go: never into the glade's edge, along it */
static int along(const world *w, const hero *h, int a)
{
    int lo = Q8(HERO_M + 1), hx = Q8(w->w - HERO_M - 1), hy = Q8(w->h - HERO_M - 1);
    int c = icos(a), s = isin(a);
    if ((h->x <= lo && c < -300) || (h->x >= hx && c > 300)) {
        int down = s > 300 || (s > -300 && h->y < hy / 2);
        if (h->y <= lo) down = 1;
        if (h->y >= hy) down = 0;
        a = down ? 16384 : 49152;
        c = 0, s = isin(a);
    }
    if ((h->y <= lo && s < -300) || (h->y >= hy && s > 300)) {
        int right = c > 300 || (c > -300 && h->x < hx / 2);
        if (h->x <= lo) right = 1;
        if (h->x >= hx) right = 0;
        a = right ? 0 : 32768;
    }
    return a;
}

static void hero_step(world *w, int p, const input *in)
{
    hero *h = &w->p[p];
    if (h->glad) h->glad--;
    if (h->out) {                                       /* asleep, down into the grass */
        h->out++;
        if (h->y < Q8(w->h - 2)) h->y += Q8(0.7) + h->out * 2, h->x += isin(h->out * 900) / 110;
        if (h->y > Q8(w->h - 2)) h->y = Q8(w->h - 2);
        return;
    }
    if (h->safe) h->safe--;
    if (w->phase == PH_PLAY && w->clock) {
        int was = h->light;
        h->light -= LIGHT_MAX / light_life(w);
        if (h->light <= 0) {
            int coming = 0;
            h->light = 0;
            if (was) w->events |= EV_EMBER;
            for (int i = 0; i < MAX_FLIES; i++) coming |= w->f[i].state == FF_CAUGHT && w->f[i].who == p;
            if (!coming && ++h->ember > EMBER_T) {
                h->out = 1;
                path_drop(h);
                trail_clear(h);
                w->events |= EV_OUT;
                w->ev_x = PX(h->x);
                return;
            }
        }
    }
    pt from = {(int16_t)(h->x / 16), (int16_t)(h->y / 16)};
    int lo = Q8(HERO_M), hx = Q8(w->w - HERO_M), hy = Q8(w->h - HERO_M);
    h->still = 0;
    if (h->dizzy) {                                     /* it tumbles on, no trail */
        h->dizzy--;
        h->go = 0;
        h->x += (int32_t)FLY_V / 3 * icos(h->a) / 16384, h->y += (int32_t)FLY_V / 3 * isin(h->a) / 16384 + 60;
        h->x = clampi(h->x, lo, hx), h->y = clampi(h->y, lo, hy);
        return;
    }
    if (in->dx || in->dy) path_drop(h), h->go = 0;
    else finger(w, h, in);
    if (h->path_n) fly_path(h);
    else if (in->go && !in->dx && !in->dy) h->still = 1;                /* under the finger: it waits */
    else {
        int to = in->dx || in->dy ? iatan2(in->dy, in->dx) : h->a, safe = along(w, h, to), d = (int16_t)(safe - h->a);
        if (d > 32000 || d < -32000) d = h->side > 0 ? 32000 : -32000;
        else if (d > 2000 || d < -2000) h->side = d > 0 ? 1 : -1;
        int turn = safe != to ? TURN * 4 : TURN;         /* (at the edge: at once) */
        h->a = (h->a + clampi(d, -turn, turn)) & 65535;
        h->x += (int32_t)FLY_V * icos(h->a) / 16384, h->y += (int32_t)FLY_V * isin(h->a) / 16384;
    }
    h->x = clampi(h->x, lo, hx), h->y = clampi(h->y, lo, hy);
    if (icos(h->a) > 2600) h->face = 1;
    if (icos(h->a) < -2600) h->face = -1;
    if (h->lead) return;
    trail_add(h);
    h->still |= h->turn;                                /* (the loop's last chance: it closes now) */
    loop_check(w, p, from);
    if (h->turn) h->turn = h->still = 0, h->lead = 1, trail_clear(h);
}

/* ---- the pests ------------------------------------------------------------------------------------------------------------ */
static void wasp_way(world *w, wasp *s)
{
    int p = rs_rng_range(&w->rng, w->players);
    hero *h = &w->p[p];
    int n = (int)(h->head - h->tail);
    s->t = 0;
    s->tx = 20 + rs_rng_range(&w->rng, w->w - 40), s->ty = 16 + rs_rng_range(&w->rng, w->h - 40);
    if (n > 40 && rs_rng_range(&w->rng, 100) < WASP_NOSY) {    /* across the trail */
        pt a = TR(h, h->tail + (uint32_t)rs_rng_range(&w->rng, n - 30));
        s->tx = clampi(a.x / 16 + (a.x * 16 > s->x ? 24 : -24), 12, w->w - 12), s->ty = clampi(a.y / 16, 12, w->h - 20);
    }
}
static void wasps_step(world *w)
{
    static const int from[MAX_WASPS] = WASP_MORE;
    for (int i = 0; i < MAX_WASPS; i++) {
        wasp *s = &w->ws[i];
        s->t++;
        if (s->blunt) s->blunt--;
        if (s->state == WS_OFF) {
            if (w->clock < from[i] || --s->wait > 0) continue;
            int right = rs_rng_range(&w->rng, 2);
            s->state = WS_WARN, s->t = 0;
            s->x = right ? Q8(w->w + 10) : Q8(-10), s->y = Q8(20 + rs_rng_range(&w->rng, w->h * 2 / 3));
            s->a = right ? 32768 : 0;
            w->events |= EV_WARN;
            w->ev_x = right ? w->w : 0;
        } else if (s->state == WS_WARN) {
            if (s->t > WASP_WARN) s->state = WS_FLY, wasp_way(w, s);
        } else if (s->state == WS_SPUN) {
            s->y += Q8(0.4) + s->t * 6;
            if (s->t > 80) s->state = WS_OFF, s->wait = WASP_BACK;
        } else {
            int dx = s->tx - PX(s->x), dy = s->ty - PX(s->y), v = WASP_V + clampi(w->clock / 80, 0, 90);
            if ((dx * dx + dy * dy < 200) || s->t > 5 * SEC) wasp_way(w, s);
            int d = (int16_t)(iatan2(dy, dx) - s->a);
            s->a = (s->a + clampi(d, -520, 520)) & 65535;
            s->x += v * icos(s->a) / 16384, s->y += v * isin(s->a + isin(w->t * 1500) / 3) / 16384;
            for (int p = 0; p < w->players; p++) {
                hero *h = &w->p[p];
                if (h->out) continue;
                if (!h->safe && dist(PX(h->x - s->x), PX(h->y - s->y)) < WASP_R) {
                    hit(w, p, EV_STING);
                    w->stings++;
                    s->a = (iatan2(PX(s->y - h->y), PX(s->x - h->x))) & 65535;
                    s->tx = w->w - s->tx, s->ty = w->h - s->ty, s->t = 0;
                    continue;
                }
                if (h->head - h->tail < 12 || s->blunt) continue;
                for (uint32_t k = h->tail; k != h->head - 7; k++) {
                    int ax = TR(h, k).x / 16 - PX(s->x), ay = TR(h, k).y / 16 - PX(s->y);
                    if (ax * ax + ay * ay > WASP_CUT_R * WASP_CUT_R) continue;
                    w->cut_x = TR(h, k).x / 16, w->cut_y = TR(h, k).y / 16, w->cut_t = 0;
                    h->tail = h->ghost = k + 2;
                    w->events |= EV_CUT;
                    w->ev_x = w->cut_x;
                    w->cuts++;
                    s->blunt = WASP_BLUNT;
                    break;
                }
            }
        }
    }
}

static void moth_step(world *w)
{
    moth *m = &w->mo;
    m->t++;
    if (m->state == MO_OFF) {
        if (w->clock < MOTH_FIRST || --m->wait > 0) return;
        m->state = MO_COME, m->t = m->eaten = 0;
        m->who = w->players > 1 && (w->p[0].out || (!w->p[1].out && rs_rng_range(&w->rng, 2)));
        m->x = rs_rng_range(&w->rng, 2) ? Q8(-12) : Q8(w->w + 12), m->y = Q8(20 + rs_rng_range(&w->rng, w->h / 2));
        w->events |= EV_MOTH;
        w->ev_x = m->x < 0 ? 0 : w->w;
        return;
    }
    if (m->state == MO_SPUN) {
        m->y += Q8(0.4) + m->t * 5;
        if (m->t > 80) m->state = MO_OFF, m->wait = MOTH_EVERY;
        return;
    }
    hero *h = &w->p[m->who];
    int tx = PX(m->x) < w->w / 2 ? -30 : w->w + 30, ty = PX(m->y) - 20;
    if (m->state != MO_GO) {
        int n = (int)(h->head - h->tail);
        if (n > 8) tx = TR(h, h->tail).x / 16, ty = TR(h, h->tail).y / 16;
        else tx = w->w / 2, ty = w->h / 3;
        if (h->out || m->eaten > MOTH_FULL || m->t > 20 * SEC) m->state = MO_GO;
        for (int p = 0; p < w->players; p++)
            if (!w->p[p].out && dist(PX(w->p[p].x - m->x), PX(w->p[p].y - m->y)) < MOTH_SHY) m->state = MO_GO;
        int d = dist(tx - PX(m->x), ty - PX(m->y));
        if (m->state != MO_GO) m->state = n > 8 && d < 7 ? MO_EAT : MO_COME;
        if (m->state == MO_EAT && m->t % MOTH_BITE == 0 && n > 24) {
            h->tail++, m->eaten++, w->bites++;
            if (h->ghost < h->tail) h->ghost = h->tail;
            if (m->eaten % 6 == 1) w->events |= EV_BITE, w->ev_x = PX(m->x);
        }
    }
    int dx = tx - PX(m->x), dy = ty - PX(m->y), d = dist(dx, dy), v = MOTH_V;
    if (d > 1) {
        if (d < 8) v = v * d / 8;
        m->x += v * dx / d, m->y += v * dy / d;
    }
    if (m->state != MO_EAT) m->x += isin(w->t * 2600) / 90, m->y += isin(w->t * 3700) / 60;     /* it flutters */
    if (m->state == MO_GO && (m->x < Q8(-20) || m->x > Q8(w->w + 20))) m->state = MO_OFF, m->wait = MOTH_EVERY;
}

static void toad_step(world *w)
{
    toad *d = &w->td;
    d->t++;
    if (d->state == TD_OFF) {
        if (w->clock < TOAD_FIRST) return;
        int right = PX(w->p[0].x) < w->w / 2;
        d->state = TD_HOP, d->t = 0;
        d->x0 = d->x = right ? w->w + 20 : -20, d->x1 = right ? w->w - 50 : 50, d->dir = right ? -1 : 1;
        d->hungry = TOAD_HUNGRY;
        w->events |= EV_HOP;
        w->ev_x = right ? w->w : 0;
        return;
    }
    int my = w->h - 8;                                  /* its mouth */
    if (d->hungry) d->hungry--;
    if (d->state == TD_HOP) {
        d->x = d->x0 + (d->x1 - d->x0) * d->t / 30;
        if (d->t >= 30) d->state = TD_SIT, d->t = 0, d->rest = 3 * SEC + rs_rng_range(&w->rng, 3 * SEC);
    } else if (d->state == TD_SIT) {
        int who = -1, best = 1 << 20;
        for (int p = 0; p < w->players; p++) {
            hero *h = &w->p[p];
            int dx = PX(h->x) - d->x, dy = my - PX(h->y), k = dx * dx + dy * dy;
            if (h->out || h->safe || dx > TOAD_REACH_X || dx < -TOAD_REACH_X || dy > TOAD_REACH_Y) continue;
            if (k < best) best = k, who = p;
        }
        d->near_t = who < 0 ? (d->near_t > 2 ? d->near_t - 2 : 0) : d->near_t + 1;
        d->prey = -1;
        if (d->near_t > TOAD_PATIENCE) {
            d->state = TD_AIM, d->t = d->near_t = 0, d->hit = 0;
            d->tx = PX(w->p[who].x), d->ty = PX(w->p[who].y);
            d->dir = d->tx < d->x ? -1 : 1;
            w->events |= EV_AIM;
            w->ev_x = d->x;
            d->prey = MAX_FLIES + who;                  /* (whom it follows with its eyes) */
        } else if (!d->hungry && !w->hint) {
            for (int i = 0; i < MAX_FLIES; i++) {
                firefly *f = &w->f[i];
                int dx = PX(f->x) - d->x, dy = my - PX(f->y);
                if (f->state != FF_FREE || f->rose || dx > TOAD_REACH_X || dx < -TOAD_REACH_X || dy > TOAD_REACH_Y) continue;
                d->state = TD_AIM, d->t = 0, d->prey = i, d->hit = 0;
                d->tx = PX(f->x), d->ty = PX(f->y);
                d->dir = dx < 0 ? -1 : 1;
                d->hungry = TOAD_HUNGRY;
                w->events |= EV_AIM;
                w->ev_x = d->x;
                break;
            }
            if (d->state == TD_SIT) d->hungry = SEC / 2;
        }
        if (d->state == TD_SIT && d->t > d->rest) {     /* on to another place */
            d->state = TD_HOP, d->t = 0, d->x0 = d->x;
            d->x1 = 30 + rs_rng_range(&w->rng, w->w - 60);
            if (d->x1 - d->x0 > 70) d->x1 = d->x0 + 70;
            if (d->x0 - d->x1 > 70) d->x1 = d->x0 - 70;
            d->dir = d->x1 < d->x0 ? -1 : 1;
        }
    } else if (d->state == TD_AIM) {
        if (d->prey >= MAX_FLIES && d->t <= TOAD_AIM - TOAD_LATE) {
            hero *h = &w->p[d->prey - MAX_FLIES];
            d->tx = PX(h->x), d->ty = PX(h->y);
        } else if (d->prey >= 0 && d->prey < MAX_FLIES) {
            firefly *f = &w->f[d->prey];
            if (f->state == FF_FREE) d->tx = PX(f->x), d->ty = PX(f->y);
            else d->state = TD_SIT, d->t = 0;           /* somebody was quicker */
        }
        if (d->state == TD_AIM && d->t >= TOAD_AIM) {
            int dx = d->tx - d->x, dy = d->ty - my, l = dist(dx, dy);
            if (l > 100) d->tx = d->x + dx * 100 / l, d->ty = my + dy * 100 / l;
            d->state = TD_SNAP, d->t = 0;
            w->events |= EV_SNAP;
            w->ev_x = d->x;
            w->snaps++;
        }
    } else if (d->state == TD_SNAP) {
        int k = d->t <= TOAD_OUT ? d->t : 2 * TOAD_OUT - d->t;
        pt a = {(int16_t)(d->x * 16), (int16_t)(my * 16)}, b;
        b.x = (int16_t)(a.x + (d->tx - d->x) * 16 * k / TOAD_OUT), b.y = (int16_t)(a.y + (d->ty - my) * 16 * k / TOAD_OUT);
        for (int p = 0; p < w->players && d->prey >= MAX_FLIES; p++) {
            hero *h = &w->p[p];
            if (h->out || h->safe || seg_dist(a, b, (int)(h->x / 16), (int)(h->y / 16)) > 9 * 16) continue;
            hit(w, p, EV_STING);
            d->hit = 1;
        }
        if (d->t == TOAD_OUT && d->prey >= 0 && d->prey < MAX_FLIES) {
            firefly *f = &w->f[d->prey];
            if (f->state == FF_FREE) {
                fly_gone(w, f, FF_EATEN);
                w->events |= EV_EAT;
                w->ev_x = d->x;
                d->hit = 1;
            }
        }
        if (d->t >= 2 * TOAD_OUT) d->state = TD_SIT, d->t = 0, d->near_t = 0, d->rest = 2 * SEC;
    }
}

/* ---- the world ---------------------------------------------------------------------------------------------------------------- */
void world_init(world *w, int players, uint32_t seed, int tall)
{
    memset(w, 0, sizeof *w);
    w->seed = seed;
    w->tall = tall;
    w->w = tall ? FIELD_W_TALL : FIELD_W_WIDE;
    w->h = tall ? FIELD_H_TALL : FIELD_H_WIDE;
    w->players = players < 1 ? 1 : players > MAX_PLAYERS ? MAX_PLAYERS : players;
    rs_rng_seed(&w->rng, seed * 2654435761u + 77u);
    for (int i = 0; i < 4; i++) rs_rng_next(&w->rng);
    int cx = w->w / 2, cy = tall ? w->h * 5 / 9 : w->h / 2;
    for (int p = 0; p < w->players; p++) {
        hero *h = &w->p[p];
        h->on = 1;
        h->light = LIGHT_MAX;
        h->x = p ? Q8(cx + 62) : Q8(w->players > 1 ? cx - 62 : cx - 54), h->y = Q8(cy + 42);
        h->a = p ? 32768 : 0;
        h->side = p ? 1 : -1;
        h->face = p ? -1 : 1;
        h->head = h->tail = h->ghost = TRAIL_RING;
    }
    w->hint = 1;
    w->cut_t = 1000;
    w->lp.t = 1000;
    w->rose_wait = 1;
    add_swarm(w, 3, cx, cy);                            /* the first ones wait in the middle: any circle does it */
    w->td.prey = -1;
}

void world_age(world *w, int seconds)
{
    w->clock = seconds * SEC;
    if (seconds > 0) w->hint = 0;
}

void world_step(world *w, const input in[MAX_PLAYERS])
{
    w->events = 0;
    w->t++;
    w->pt++;
    w->lp.t++;
    w->cut_t++;
    if (w->phase == PH_PLAY && (w->clock || !w->hint || w->t > FREE_T)) w->clock++;
    if (w->clock > SEC * 2) w->hint = 0;
    swarms_step(w);
    for (int p = 0; p < w->players; p++) hero_step(w, p, &in[p]);
    flies_step(w);
    wasps_step(w);
    moth_step(w);
    toad_step(w);
    int alive = 0;
    for (int p = 0; p < w->players; p++) alive += !w->p[p].out;
    if (w->phase == PH_PLAY && !alive) w->phase = PH_OVER, w->pt = 0;
}
