/*
 * Crumb Parade: the test hook's players (--opt bot=1, botlevel=0..2, botpad=1) and the measure of the balance and of the
 * gardens (tests/test_rules.c). They play with the rules' own inputs, a finger or a D-pad, and with a hand's limits: they
 * see a thing a good while after it happens, forget a line now and then, their hand shakes and lets go too late.
 * The way comes from a search over the garden (a D-pad hand follows the same corners in its eight directions).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
 */
#include "game.h"
#include <string.h>

static const struct { int see, more, early, spread, speed, shake, think, near, berry, forget, brief; } skill[BOT_LEVELS] = {
    {50, 60, 10, 110, 3, 8, 11, 9, 0, 45, 22},      /* sees it after 50 frames and up to 60 more; begins a line again 10 frames before it */
    {26, 26, 50, 80, 6, 5, 8, 7, 45, 12, 4},        /* goes, up to 110 sooner or later; px a frame; px its hand shakes; frames between two */
    {15, 10, 70, 40, 7, 3, 5, 6, 70, 3, 0}};        /* looks at the D-pad; px that are near enough; how often it goes for a berry, it
                                             * forgets that the line fades, it lifts the finger too early (%) */

/* ---- the way ------------------------------------------------------------------------------------------------------------- */
#define SW (GU / 4)
#define SH (GV / 4)
static uint16_t cost[SW * SH];                              /* scratch (state_audit.txt): written before it is read in every search */
static uint16_t queue[SW * SH + 1];
static uint8_t queued[SW * SH], price[SW * SH];

/* 0: no ant should come here; else the dearer the nearer to water */
static int ground_price(const world *w, int u, int v, int avoid)
{
    const garden *g = &w->g;
    int near = 999;
    if (avoid && w->shoe.st && w->shoe.st < HZ_OFF) {
        int du = u - w->shoe.u, dv = v - w->shoe.v;
        if (du * du + dv * dv < (SHOE_R + 9) * (SHOE_R + 9)) return 0;
    }
    if (u < 8 || v < 8 || u > GU - 8 || v > GV - 8) return 0;
    for (int i = 0; i < g->shapes; i++) {
        int d = shape_dist(&g->s[i], u, v, NULL, NULL) / 8;
        if (g->s[i].kind >= SH_RULER) { if (d < -(BRIDGE_HALF - 4)) return 1; }
        else if (d < near) near = d;
    }
    return near < 7 ? 0 : near < 12 ? 4 : near < 17 ? 2 : 1;
}

static int line_ok(const world *w, int u0, int v0, int u1, int v1, int avoid)
{
    int du = u1 - u0, dv = v1 - v0, n = isqrt(du * du + dv * dv) / 3 + 1;
    for (int i = 0; i <= n; i++) if (!ground_price(w, u0 + du * i / n, v0 + dv * i / n, avoid)) return 0;
    return 1;
}

int bot_route(const world *w, int u, int v, int avoid, int16_t way[][2], int max)
{
    int at = w->g.food_v / 4 * SW + w->g.food_u / 4, from = v / 4 * SW + u / 4, qh = 0, qt = 0, n = 0;
    memset(cost, 255, sizeof cost);
    memset(queued, 0, sizeof queued);
    for (int i = 0; i < SW * SH; i++) price[i] = (uint8_t)ground_price(w, i % SW * 4 + 2, i / SW * 4 + 2, avoid);
    price[from] = price[from] ? price[from] : 1;
    cost[at] = 0;
    queue[qt++] = (uint16_t)at;
    while (qh != qt) {
        int c = queue[qh];
        qh = (qh + 1) % (SW * SH + 1);
        queued[c] = 0;
        for (int k = 0; k < 9; k++) {
            int x = c % SW + k % 3 - 1, y = c / SW + k / 3 - 1, q = y * SW + x;
            if (k == 4 || x < 0 || y < 0 || x >= SW || y >= SH || !price[q]) continue;
            int to = cost[c] + (k & 1 ? 10 : 14) * price[q];
            if (to >= cost[q]) continue;
            cost[q] = (uint16_t)to;
            if (queued[q]) continue;
            queued[q] = 1;
            queue[qt] = (uint16_t)q;
            qt = (qt + 1) % (SW * SH + 1);
        }
    }
    if (cost[from] == 65535) return 0;
    way[n][0] = (int16_t)u, way[n++][1] = (int16_t)v;
    int c = from, last = from;                              /* down the hill; a corner where the straight line would get wet */
    for (int s = 0; c != at && s < 2000; s++) {
        int best = c;
        for (int k = 0; k < 9; k++) {
            int x = c % SW + k % 3 - 1, y = c / SW + k / 3 - 1;
            if (x >= 0 && y >= 0 && x < SW && y < SH && cost[y * SW + x] < cost[best]) best = y * SW + x;
        }
        if (best == c) break;
        if (s > 1 && n < max - 1 && last != c && !line_ok(w, way[n - 1][0], way[n - 1][1], best % SW * 4 + 2, best / SW * 4 + 2, avoid)) {
            way[n][0] = (int16_t)(c % SW * 4 + 2), way[n++][1] = (int16_t)(c / SW * 4 + 2);
            last = c;
        }
        c = best;
    }
    way[n][0] = w->g.food_u, way[n++][1] = w->g.food_v;
    return n;
}

/* ---- the hand --------------------------------------------------------------------------------------------------------------- */
enum { BM_LOOK, BM_DRAW, BM_SHOO };

static int rnd(bot_mem *m, int n) { return rs_rng_range(&m->rng, n); }

static int begin(const world *w, bot_mem *m, int level, int n)
{
    int nu = w->g.n[n].u, nv = w->g.n[n].v, a = 0;
    m->ways = 0;
    if (rnd(m, 100) < skill[level].berry && w->shoe.st != HZ_WARN)
        for (int i = 0; i < w->g.treats && !m->ways; i++) { /* by way of a berry, if it is not too far */
            world b;
            int16_t back[WAY_MAX][2];
            if (w->treat_st[i]) continue;
            b.g = w->g, b.shoe = w->shoe;
            b.g.food_u = w->treat_u[i], b.g.food_v = w->treat_v[i];
            a = bot_route(&b, nu, nv, 1, m->way, WAY_MAX / 2);
            int k = a ? bot_route(w, w->treat_u[i], w->treat_v[i], 1, back, WAY_MAX / 2) : 0, len = 0;
            for (int j = 1; j < k; j++) m->way[a][0] = back[j][0], m->way[a++][1] = back[j][1];
            for (int j = 1; j < a; j++) len += isqrt((m->way[j][0] - m->way[j - 1][0]) * (m->way[j][0] - m->way[j - 1][0]) + (m->way[j][1] - m->way[j - 1][1]) * (m->way[j][1] - m->way[j - 1][1]));
            if (k && len < 400) m->ways = a;
        }
    if (!m->ways) m->ways = bot_route(w, nu, nv, level > 0 || rnd(m, 100) < 60, m->way, WAY_MAX);
    if (!m->ways) m->ways = bot_route(w, nu, nv, 0, m->way, WAY_MAX);
    if (!m->ways) return 0;
    m->which = n;
    m->mode = BM_DRAW, m->t = 0, m->patch = 0;
    m->at = 1, m->down = 0;
    m->hu = m->way[0][0] * Q8, m->hv = m->way[0][1] * Q8;
    int sp = skill[level].spread;
    if (rnd(m, 100) < skill[level].brief && m->ways > 2) m->ways--;
    int late = rnd(m, 100) < skill[level].forget ? 240 : 0, soon = rnd(m, sp);
    m->next[n] = late + scent_life(w) * (m->pad ? SCENT_PAD : 256) / 256 - skill[level].early - soon + sp / 3;
    return 1;
}

/* a short line round the shoe's shadow, off the parade's line before it and back on it behind; 0: nothing to go round */
static int go_round(const world *w, bot_mem *m, int level)
{
    int32_t in = -1, first = -1, last = -1;
    for (int32_t i = w->head - 1; i >= w->tail; i--) {      /* the newest line that goes through it */
        const dot *p = &w->d[i & (DOT_RING - 1)];
        int du = p->u - w->shoe.u, dv = p->v - w->shoe.v;
        if (p->on && du * du + dv * dv < (SHOE_R + 5) * (SHOE_R + 5)) { in = i; break; }
    }
    if (in < 0) return 0;
    for (int dir = -1; dir <= 1; dir += 2)
        for (int32_t i = in; i >= w->tail && i < w->head && w->d[i & (DOT_RING - 1)].on && w->d[i & (DOT_RING - 1)].stroke == w->d[in & (DOT_RING - 1)].stroke; i += dir) {
            const dot *p = &w->d[i & (DOT_RING - 1)];
            int du = p->u - w->shoe.u, dv = p->v - w->shoe.v, r = SHOE_R + (dir < 0 ? 26 : 16);
            if (dir < 0) first = i; else last = i;
            if (du * du + dv * dv > r * r && ground_price(w, p->u, p->v, 1)) break;
        }
    world b;
    const dot *p = &w->d[first & (DOT_RING - 1)], *q = &w->d[last & (DOT_RING - 1)];
    b.g = w->g, b.shoe = w->shoe;
    b.g.food_u = q->u, b.g.food_v = q->v;
    m->ways = bot_route(&b, p->u, p->v, 1, m->way, WAY_MAX);
    if (m->ways < 2) return 0;
    (void)level;
    m->mode = BM_DRAW, m->t = 0, m->at = 1, m->down = 0, m->patch = 1;
    m->hu = m->way[0][0] * Q8, m->hv = m->way[0][1] * Q8;
    return 1;
}

/* a line from the ant that has stood at the water or the grass the longest, to the picnic; 0: none stands there */
static int fetch(const world *w, bot_mem *m)
{
    const ant *who = NULL;
    for (int i = 0; i < ANTS; i++) if (w->a[i].st == AS_WALK && w->a[i].wait == 1 && (!who || w->a[i].edge > who->edge)) who = &w->a[i];
    if (!who) return 0;
    int au = (int)(who->u / Q8), av = (int)(who->v / Q8), bu = 0, bv = 0, best = 1 << 30;
    for (int v = 2; v < GV; v += 4)                         /* from firm ground beside it */
        for (int u = 2; u < GU; u += 4) {
            int d = (u - au) * (u - au) + (v - av) * (v - av);
            if (d < best && ground_price(w, u, v, 1)) best = d, bu = u, bv = v;
        }
    m->ways = bot_route(w, bu, bv, 1, m->way, WAY_MAX);
    if (!m->ways) m->ways = bot_route(w, bu, bv, 0, m->way, WAY_MAX);
    if (m->ways < 2) return 0;
    m->mode = BM_DRAW, m->t = 0, m->at = 1, m->down = 0, m->patch = 2;
    m->hu = m->way[0][0] * Q8, m->hv = m->way[0][1] * Q8;
    return 1;
}

/* somebody else's line, still fresh: the ants find their way from here on */
static int joins(const world *w, int u, int v)
{
    for (int32_t i = w->tail; i < w->head; i++) {
        const dot *p = &w->d[i & (DOT_RING - 1)];
        int du = p->u - u, dv = p->v - v;
        if (p->on && p->stroke != w->stroke && du * du + dv * dv < 49 && scent_left(w, p) > 85) return 1;
    }
    return 0;
}

static void wobble(bot_mem *m, int level)
{
    int s = skill[level].shake;
    if (m->t % 9 == 0) m->to_u = (rnd(m, 2 * s + 1) - s) * Q8, m->to_v = (rnd(m, 2 * s + 1) - s) * Q8;
    m->wob_u += (m->to_u - m->wob_u) / 7, m->wob_v += (m->to_v - m->wob_v) / 7;
}

static int way_side(int d, int other) { return d > 2 && d * 5 > other * 2 ? 1 : d < -2 && -d * 5 > other * 2 ? -1 : 0; }

/* one frame along the way with a finger; 1: done */
static int draw_finger(const world *w, bot_mem *m, int level, input *in)
{
    int left = skill[level].speed * Q8;
    wobble(m, level);
    while (left > 0 && m->at < m->ways) {
        int du = m->way[m->at][0] * Q8 - (int)m->hu, dv = m->way[m->at][1] * Q8 - (int)m->hv, d = isqrt((du / 16) * (du / 16) + (dv / 16) * (dv / 16)) * 16;
        if (d <= left) { m->hu += du, m->hv += dv, left -= d, m->at++; continue; }
        m->hu += du / 16 * left / (d / 16), m->hv += dv / 16 * left / (d / 16);
        left = 0;
    }
    in->touch = 1;
    in->tu = (int)(m->hu + m->wob_u) / Q8, in->tv = (int)(m->hv + m->wob_v) / Q8;
    return m->at >= m->ways || ((m->patch == 2 || (m->which && !m->patch)) && m->t > 12 && joins(w, in->tu, in->tv));
}

/* the same with a D-pad: to the next corner in eight directions, looked at only every few frames */
static int draw_pad(const world *w, bot_mem *m, int level, input *in)
{
    int pu = (int)(w->pen_u / Q8), pv = (int)(w->pen_v / Q8), first = !m->down, near = skill[level].near + (first ? 5 : 0);
    int k = first ? 0 : m->at, du = m->way[k][0] + (int)(m->wob_u / Q8) / 2 - pu, dv = m->way[k][1] + (int)(m->wob_v / Q8) / 2 - pv;
    wobble(m, level);
    if (du * du + dv * dv < near * near) {
        if (first) m->down = 1;
        else m->at++;
        m->hold = 0;
    } else if (m->hold-- <= 0) {
        int au = du < 0 ? -du : du, av = dv < 0 ? -dv : dv;
        m->du = way_side(du, av), m->dv = way_side(dv, au);
        m->hold = skill[level].think / 2 + rnd(m, skill[level].think);
    }
    if (first && !m->patch && level && m->t == 8 && !m->which) in->home = 1;   /* back to the nest at once */
    in->a = m->down, in->du = m->du, in->dv = m->dv;
    return m->at >= m->ways || m->t > 420 || ((m->patch == 2 || (m->which && !m->patch)) && m->down && m->at > 1 && joins(w, pu, pv));
}

void bot_decide(const world *w, bot_mem *m, int level, int pad, input *in)
{
    int see = skill[level].see + rnd(m, skill[level].more + 1);
    memset(in, 0, sizeof *in);
    if (w->phase != PH_PLAY) { m->garden = -1; return; }
    if (m->garden != w->stage) {
        rs_rng r = m->rng;
        memset(m, 0, sizeof *m);
        m->rng = r;
        m->garden = w->stage;
        m->think = 20 + see * (level ? 1 : 2);              /* a look at the garden */
        m->bird_t = m->shoe_t = m->hole_t = m->lost_t = -1;
    }
    m->t++, m->pad = pad;
    for (int i = 0; i < w->g.nests; i++) m->next[i]--;
    /* what it sees, and how long it takes to see it */
    if (w->shoe.st == HZ_WARN && w->shoe.t == 1) m->shoe_t = see;
    if (w->bird.st == HZ_WARN && w->bird.t == 1) m->bird_t = BIRD_WARN / 2 + see;
    if (m->hole_t < 0 && w->shoe.st != HZ_WARN && w->t % 8 == 0)
        for (int32_t i = w->tail; i < w->head && m->hole_t < 0; i++) {
            const dot *p = &w->d[i & (DOT_RING - 1)];
            if (!p->on && w->stroke - p->stroke < w->g.nests && (w->rain.st != HZ_ON || (w->rain.v - p->v) * w->rain.dv > RAIN_R + 6)) m->hole_t = see;
        }
    if (m->shoe_t >= 0 && m->shoe_t-- == 0 && w->shoe.st == HZ_WARN) {
        if (!go_round(w, m, level)) m->redo = (1 << w->g.nests) - 1, m->mode = BM_LOOK;
        return;
    }
    if (m->hole_t >= 0 && m->hole_t-- == 0) m->redo = (1 << w->g.nests) - 1;
    int stuck = 0;                                          /* an ant stands at the water: it needs a line of its own */
    for (int i = 0; i < ANTS; i++) stuck |= w->a[i].st == AS_WALK && w->a[i].wait == 1;
    if (!stuck) m->lost_t = -1, m->fetch = 0;
    else if (m->lost_t < 0 && !m->fetch) m->lost_t = see;
    if (m->lost_t >= 0 && m->lost_t-- == 0) m->fetch = 1;
    if (m->bird_t >= 0 && m->bird_t-- == 0 && w->bird.st && w->bird.st < HZ_OFF) m->mode = BM_SHOO, m->t = 0;
    if (m->mode == BM_SHOO) {
        int u = w->bird.u, v = w->bird.v, au, av;
        if (!w->bird.st || w->bird.st == HZ_OFF || m->t > 150) { m->mode = BM_LOOK, m->redo |= 1, m->think = 6; return; }
        au = u - (int)(w->pen_u / Q8), av = v - (int)(w->pen_v / Q8);
        if (pad) in->du = way_side(au, av < 0 ? -av : av), in->dv = way_side(av, au < 0 ? -au : au);
        else in->touch = 1, in->tu = u, in->tv = v;
        return;
    }
    if (m->mode == BM_DRAW) {
        if (!(pad ? draw_pad(w, m, level, in) : draw_finger(w, m, level, in))) return;
        m->mode = BM_LOOK;
        m->think = 3 + rnd(m, skill[level].think);
        return;
    }
    if (m->think-- > 0) return;
    if (m->fetch) {
        int got = fetch(w, m);
        m->fetch = 0;
        if (got) return;
    }
    for (int i = 0; i < w->g.nests; i++) {
        if (m->next[i] > 0 && !(m->redo >> i & 1)) continue;
        m->redo &= ~(1 << i);
        begin(w, m, level, i);
        return;
    }
}
