/*
 * Elephant Breeze: the rules. A bubble that sinks, elephants that blow, gardens of thorns and hedges, passengers, wind,
 * fountains and bees. No drawing, no sound.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/elephantbreeze/LICENSE.
 *
 * Integers only, the world's own RNG: a run is the same everywhere (the determinism tests).
 */
#include "game.h"
#include <string.h>

const int pass_pts[P_KINDS] = {2, 3, 5};

static int iabs(int v) { return v < 0 ? -v : v; }
static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int px(int32_t v) { return (int)(v >> 12); }

int isqrt(int v)
{
    int r = 0, b = 1 << 30;
    while (b > v) b >>= 2;
    for (; b; b >>= 2) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
    }
    return r;
}

static void event(world *w, int ev, int x, int n)
{
    w->events |= ev;
    w->ev_x = x - px(w->cam);
    if (n) w->ev_n = n;
}

static void add_pop(world *w, int n, int x, int y)
{
    int k = 0;
    for (int i = 1; i < POPS; i++)
        if (w->pops[i].t > w->pops[k].t) k = i;
    w->pops[k] = (pop){n, x, y, 0};
}

/* ---- the course ---------------------------------------------------------------------------------------------------------- */
int world_dry(int n) { return DRY_FIRST - (DRY_FIRST - DRY_LAST) * (n < 8 ? n : 8) / 8; }

static plot *plot_n(world *w, int n) { return &w->g[n % PLOTS]; }

const plot *world_plot(const world *w, int x)
{
    for (int i = 0; i < PLOTS; i++)
        if (w->g[i].n >= 0 && x >= w->g[i].x0 && x < w->g[i].x0 + w->g[i].w) return &w->g[i];
    return NULL;
}

char world_cell(const world *w, int col, int row)
{
    const plot *g = col < 0 ? NULL : world_plot(w, col * CELL);
    return g && row >= 0 && row < ROWS ? gardens[g->id].row[row][col - g->x0 / CELL] : '.';
}

/* the place of a cell that is nearest to x, y; how far away it is, squared */
static int nearest(int x, int y, int col, int row, int in, int *nx, int *ny)
{
    int x0 = col * CELL + in, y0 = TOP_Y + row * CELL + in;
    *nx = clamp(x, x0, x0 + CELL - 2 * in), *ny = clamp(y, y0, y0 + CELL - 2 * in);
    return (x - *nx) * (x - *nx) + (y - *ny) * (y - *ny);
}
static int hits_cell(int x, int y, int r, int col, int row, int in)
{
    int nx, ny;
    return nearest(x, y, col, row, in, &nx, &ny) < r * r;
}

int touches(const world *w, int x, int y, int r, char kind)
{
    int in = kind == '*' ? THORN_IN : 0;
    for (int row = (y - r - TOP_Y) / CELL; row <= (y + r - TOP_Y) / CELL; row++)
        for (int col = (x - r) / CELL; col <= (x + r) / CELL; col++)
            if (row >= 0 && row < ROWS && world_cell(w, col, row) == kind && hits_cell(x, y, r, col, row, in)) return 1;
    return 0;
}

static int tier_of(int n) { return n < 3 ? 0 : n < 6 ? 1 : n < 8 ? 2 : n % 3 == 2 ? 2 : 3; }

/* the next garden: the first three as they come, then one of its tier that has not been seen for the longest time */
static int choose(world *w, int n)
{
    int tier = tier_of(n), k = 0;
    if (n < 3) return n;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < GARDENS; i++) k += gardens[i].tier == tier && !(w->used >> i & 1);
        if (k) break;
        for (int i = 0; i < GARDENS; i++)
            if (gardens[i].tier == tier) w->used &= ~(1u << i);
    }
    k = rs_rng_range(&w->rng, k);
    for (int i = 0; i < GARDENS; i++)
        if (gardens[i].tier == tier && !(w->used >> i & 1) && k-- == 0) return i;
    return 3;
}

static void add_bee(plot *g, int col, int row, int along)
{
    const garden *d = &gardens[g->id];
    int a = 0, b = 0, dx = along, dy = !along, w = g->w / CELL;
    if (g->bees >= BEES) return;
    while (a < BEE_CELLS && row - dy * (a + 1) >= 0 && col - dx * (a + 1) >= 0 && d->row[row - dy * (a + 1)][col - dx * (a + 1)] == '.') a++;
    while (b < BEE_CELLS && row + dy * (b + 1) < ROWS && col + dx * (b + 1) < w && d->row[row + dy * (b + 1)][col + dx * (b + 1)] == '.') b++;
    bee *e = &g->b[g->bees++];
    memset(e, 0, sizeof *e);
    int cx = g->x0 + col * CELL + CELL / 2, cy = TOP_Y + row * CELL + CELL / 2;
    e->ax = cx - dx * a * CELL, e->ay = cy - dy * a * CELL;
    e->bx = cx + dx * b * CELL, e->by = cy + dy * b * CELL;
    e->x = e->ax, e->y = e->ay;
}

static void lay(world *w, int id)
{
    int n = w->made++, x0 = n ? plot_n(w, n - 1)->x0 + plot_n(w, n - 1)->w : 0;
    plot *g = plot_n(w, n);
    const garden *d = &gardens[id];
    memset(g, 0, sizeof *g);
    g->n = n;
    g->id = id;
    g->x0 = x0;
    g->w = (int)strlen(d->row[0]) * CELL;
    w->used |= 1u << id;
    for (int row = 0; row < ROWS; row++)
        for (int col = 0; col < g->w / CELL; col++) {
            char c = d->row[row][col];
            int k = c == 'b' ? P_BUTTERFLY : c == 'l' ? P_LADYBIRD : c == 's' ? P_SNAIL : -1;
            if (k >= 0 && g->passes < PASS_MAX)
                g->p[g->passes++] = (passenger){k, x0 + col * CELL + CELL / 2, TOP_Y + row * CELL + CELL / 2, PS_WAIT, 0};
            if (c == 'V' || c == 'H') add_bee(g, col, row, c == 'H');
            if (c == 'F' && g->jets < JETS) g->jet[g->jets++] = x0 + col * CELL + CELL / 2;
        }
}

static void lay_ahead(world *w)
{
    while (w->made <= w->n + 2) lay(w, choose(w, w->made));
}

/* ---- the bubble ------------------------------------------------------------------------------------------------------------ */
int world_radius(const world *w) { return w->r10 / 10; }

static void phase(world *w, int p) { w->phase = p; w->pt = 0; }

/* the start, at the gate of its garden: the elephants beside the bubble */
static void at_gate(world *w)
{
    plot *g = plot_n(w, w->n);
    w->r10 = BUB_R * 10;
    w->fresh = world_dry(w->n);
    for (int p = 0; p < w->players; p++) {
        elephant *e = &w->e[p];
        e->x = (g->x0 + (p ? 86 : 30)) * Q;
        e->v = e->walk = e->blow = 0;
        e->dir = p ? -1 : 1;
    }
    w->bx = (g->x0 + 50) * Q;
    w->by = (TRUNK_Y - 30) * Q;
    w->vx = w->vy = 0;
    phase(w, PH_BORN);
}

/* the thorn that did it: the nearest one (the picture shows it) */
static void find_thorn(world *w, int x, int y, int r)
{
    int best = r * r;
    for (int row = (y - r - TOP_Y) / CELL; row <= (y + r - TOP_Y) / CELL; row++)
        for (int col = (x - r) / CELL; col <= (x + r) / CELL; col++) {
            int nx, ny, d;
            if (row < 0 || row >= ROWS || world_cell(w, col, row) != '*' || (d = nearest(x, y, col, row, THORN_IN, &nx, &ny)) >= best) continue;
            best = d, w->hit_x = nx, w->hit_y = ny;
        }
}

/* the bubble pops: that is the end of the run */
static void pop_bubble(world *w, int why)
{
    event(w, EV_POP, px(w->bx), 0);
    w->why = why;
    w->over_t = 1;
    phase(w, PH_POP);
}

void world_start_at(world *w, int n, int id)
{
    for (int i = 0; i < PLOTS; i++) w->g[i].n = -1;
    w->used = 0;
    w->n = w->made = n;
    if (n) {                                            /* the garden before it: the place the camera sees behind the gate */
        w->made = n - 1;
        plot *g = plot_n(w, n + PLOTS - 2);
        g->n = -1, g->x0 = 0, g->w = 0;
        lay(w, n - 1 < 3 ? n - 1 : 0);
    }
    lay(w, id >= 0 ? id % GARDENS : choose(w, n));
    lay_ahead(w);
    at_gate(w);
    w->cam = w->bx - BUB_X * Q;
}

void world_init(world *w, int players, uint32_t seed)
{
    memset(w, 0, sizeof *w);
    w->seed = seed;
    rs_rng_seed(&w->rng, seed ? seed : 1);
    w->players = players < 1 ? 1 : players > MAX_PLAYERS ? MAX_PLAYERS : players;
    w->gust = 256;
    w->path_t = 1000;
    for (int i = 0; i < POPS; i++) w->pops[i].t = 1000;
    world_start_at(w, 0, 0);
}

int world_jet(const world *w, int k)
{
    int t = (w->t + k * JET_T / 2) % JET_T;
    return t < JET_WARN ? 1 : t < JET_WARN + JET_UP ? 2 : 0;
}

/* the push of a breath on something dx, dy away from the trunk: Q12 px a frame a frame */
static int breath(int dx, int dy, int blow, int32_t *ax, int32_t *ay)
{
    int d = isqrt(dx * dx + dy * dy), near = d < BLOW_NEAR ? BLOW_NEAR : d;
    if (d >= BLOW_REACH || !blow) return 0;
    int a = (BLOW_REACH - near) * BLOW_K * blow / (10 * BLOW_RAMP);
    if (!d) dy = -1, d = 1;
    *ax += a * dx / d;
    *ay += a * dy / d;
    return a;
}

static void elephant_step(world *w, elephant *e, const input *in)
{
    int blow = in->blow, top = 0, dx = in->dx, bx = px(w->bx) - px(e->x), keep = !in->go && blow && !dx;
    if (!keep) e->keep = 0;
    else if (!e->keep) e->keep = px(e->x + e->v * 3) - px(w->cam);       /* (where it comes to a stop) */
    if (in->go) {                                       /* a finger: there, then blow */
        int d = px(w->cam) + in->at - px(e->x);
        blow = iabs(d) <= ARRIVE;
        dx = d > 1 ? 1 : d < -1 ? -1 : 0;
        top = iabs(d) * Q / 5 + Q / 4;                  /* no farther than the finger */
    }
    if (keep) {                                         /* a pad: beside the bubble as it goes, not left behind */
        int d = px(w->cam) + e->keep - px(e->x);
        dx = d > 1 ? 1 : d < -1 ? -1 : 0;
        top = iabs(d) * Q / 5 + Q / 4;
    }
    int v = e->blow ? BLOW_V : WALK_V;
    if ((in->go || keep) && v > top) v = top;
    e->v += (dx * v - e->v) / 4;
    if (!dx && iabs(e->v) < Q / 8) e->v = 0;
    int32_t x0 = e->x;
    e->x = clamp((int)(e->x + e->v), (int)w->cam + ELE_LEFT * Q, (int)w->cam + ELE_RIGHT * Q);
    if (e->x < x0 && e->v > 0) e->v = 0;
    e->walk = dx && iabs((int)(e->x - x0)) > Q / 4 ? e->walk + 1 : 0;
    if (blow) { if (e->blow < BLOW_RAMP) e->blow++; }
    else e->blow -= e->blow > 1 ? 2 : e->blow;
    /* it looks where it blows, else where it goes */
    if (e->blow || !dx) { if (iabs(bx) > 10) e->dir = bx > 0 ? 1 : -1; }
    else e->dir = dx;
}

/* the hedges: pushed out of the deepest one, a soft bounce */
static int hedges(world *w, int r)
{
    int hit = 0;
    for (int k = 0; k < 3; k++) {
        int x = px(w->bx), y = px(w->by), best = 0, nx = 0, ny = 0;
        for (int row = (y - r - TOP_Y) / CELL; row <= (y + r - TOP_Y) / CELL; row++)
            for (int col = (x - r) / CELL; col <= (x + r) / CELL; col++) {
                if (row < 0 || row >= ROWS || world_cell(w, col, row) != '#') continue;
                int x0 = col * CELL, y0 = TOP_Y + row * CELL;
                int dx = x - clamp(x, x0, x0 + CELL), dy = y - clamp(y, y0, y0 + CELL), d = isqrt((dx * dx + dy * dy) * 256);
                if (r * 16 - d <= best) continue;
                best = r * 16 - d;
                if (d) nx = dx * 4096 / d, ny = dy * 4096 / d;       /* (Q8 of a unit) */
                else nx = 0, ny = -256;
            }
        if (best <= 0) break;
        w->bx += nx * best;                             /* best: Q4 px, nx: Q8 -> Q12 */
        w->by += ny * best;
        int32_t vn = (w->vx / 16 * nx + w->vy / 16 * ny) / 16;
        if (vn < 0) {
            w->vx -= vn * nx / 256 * 3 / 2;
            w->vy -= vn * ny / 256 * 3 / 2;
            if (vn < -Q / 5) hit = 1;
        }
    }
    return hit;
}

static void bees_step(world *w, plot *g)
{
    int pace = 100 + 4 * (g->n < 20 ? g->n : 20);
    for (int i = 0; i < g->bees; i++) {
        bee *b = &g->b[i];
        int p = (w->t * pace / 100 + i * 97) % BEE_T, half = BEE_T / 2, k = p < half ? p : BEE_T - p;
        int s = k * 256 / half, e = s * s / 256 * (768 - 2 * s) / 256;       /* slower at the two ends */
        for (int q = 0; q < w->players && w->phase == PH_FLY; q++) {        /* it can be blown away, too */
            const elephant *o = &w->e[q];
            int ux = px(w->bx) - px(o->x), uy = px(w->by) - TRUNK_Y, ex = b->x - px(o->x), ey = b->y - TRUNK_Y;
            int d = isqrt(ux * ux + uy * uy) + 1, along = (ux * ex + uy * ey) / d, off = iabs(ux * ey - uy * ex) / d;
            if (o->blow && along > 0 && along < BLOW_REACH && off < 18) {
                int32_t ax = 0, ay = 0;
                breath(ex, ey, o->blow, &ax, &ay);
                b->vx += ax * 3 / 2, b->vy += ay * 3 / 2;
            }
        }
        b->vx -= b->ox / (BEE_SPRING * BEE_SPRING / 2) + b->vx / 14;
        b->vy -= b->oy / (BEE_SPRING * BEE_SPRING / 2) + b->vy / 14;
        b->ox = clamp((int)(b->ox + b->vx), -90 * Q, 90 * Q);
        b->oy = clamp((int)(b->oy + b->vy), -90 * Q, 90 * Q);
        b->dizzy = iabs(px(b->ox)) + iabs(px(b->oy)) > 14;
        b->x = b->ax + (b->bx - b->ax) * e / 256 + px(b->ox);
        b->y = clamp(b->ay + (b->by - b->ay) * e / 256 + px(b->oy), TOP_Y + 4, GROUND_Y - 6);
    }
}

/* the gate: everybody gets out and pays, the bubble is like new */
static void gate(world *w)
{
    plot *g = plot_n(w, w->n);
    int k = 0, sum = GATE_PTS, x = g->x0 + g->w;
    for (int i = 0; i < g->passes; i++) {
        passenger *p = &g->p[i];
        if (p->state != PS_IN) continue;
        sum += pass_pts[p->kind] + k++;                 /* each one more pays one more */
        p->state = PS_HOME;
        p->t = 0;
        p->x = px(w->bx), p->y = px(w->by);
        w->homes++;
    }
    w->score += sum;
    w->gates++;
    w->aboard = 0;
    add_pop(w, sum, x, px(w->by) - 22);
    event(w, k ? EV_GATE | EV_HOME : EV_GATE, x, sum);
    w->n++;
    w->fresh = world_dry(w->n);
    lay_ahead(w);
}

static void fly(world *w)
{
    int r = world_radius(w), x, y, cx = px(w->bx), cy = px(w->by);
    int32_t ax = 0, ay = 0;
    for (int p = 0; p < w->players; p++) {              /* (a low one: the trunk bends down and blows from under it) */
        int up = cy - TRUNK_Y;
        breath(cx - px(w->e[p].x), up > -LOW_LIFT ? -LOW_LIFT : up, w->e[p].blow, &ax, &ay);
    }
    int k = (100 - BLOW_LOAD * w->aboard) * (w->players > 1 ? BLOW_TWO : 100);
    ax = ax * k / 10000, ay = ay * k / 10000 * BLOW_LIFT / 100;
    for (int p = 0; p < w->players; p++) w->blown |= w->e[p].blow == BLOW_RAMP;
    ay += (w->blown ? SINK + SINK_MORE * (w->n < SINK_LAST ? w->n : SINK_LAST) : SINK_FIRST) + LOAD_SINK * w->aboard;
    /* the wind of this place */
    char c = world_cell(w, cx / CELL, (cy - TOP_Y) / CELL);
    int a = WIND_A * (100 + 2 * (w->n < 20 ? w->n : 20)) / 100 * w->gust / 256;
    if (c == '>') ax += a;
    if (c == '<') ax -= a;
    if (c == 'v') ay += a;
    if (c == 'A') ay -= a;
    plot *g = plot_n(w, w->n);
    for (int j = 0; j < g->jets; j++)
        if (world_jet(w, j) == 2 && iabs(cx - g->jet[j]) < JET_HALF + r / 2 && cy > GROUND_Y - JET_H - r) {
            ay -= JET_A;
            w->fresh += JET_FRESH;
            if (w->fresh > world_dry(w->n)) w->fresh = world_dry(w->n);
            if (!w->wobble) event(w, EV_JET, cx, 0);
            w->wobble = 14;
        }
    w->vx = clamp((int)(w->vx + ax - w->vx / DRAG), -V_MAX, V_MAX);
    w->vy = clamp((int)(w->vy + ay - w->vy / DRAG), -V_MAX, V_MAX);
    w->bx += w->vx;
    w->by += w->vy;
    /* what is soft: the beam, the gate behind it, the hedges, the elephants' heads */
    int soft = 0;
    if (w->by < (TOP_Y + r) * Q) { soft |= w->vy < -Q / 5; w->by = (TOP_Y + r) * Q; if (w->vy < 0) w->vy = -w->vy / 2; }
    if (w->bx < (g->x0 - 4) * Q) { soft |= w->vx < -Q / 5; w->bx = (g->x0 - 4) * Q; if (w->vx < 0) w->vx = -w->vx / 2; }
    soft |= hedges(w, r);
    for (int p = 0; p < w->players; p++) {
        const elephant *e = &w->e[p];
        int dx = px(w->bx) - px(e->x), dy = px(w->by) - HEAD_Y, in = HEAD_R + r - BUB_SKIN, d = isqrt(dx * dx + dy * dy);
        if (d >= in) continue;
        if (!d) dy = -1, d = 1;
        w->bx += (in - d) * dx * Q / d;
        w->by += (in - d) * dy * Q / d;
        if (dy * 2 < -d && w->vy > -HEAD_KICK) {
            if (w->vy > 0) event(w, EV_HEAD, cx, 0);
            w->vy = -HEAD_KICK;
        }
    }
    if (soft) { event(w, EV_BOUNCE, cx, 0); w->wobble = 14; }
    /* what is not */
    x = px(w->bx), y = px(w->by), r -= BUB_SKIN;
    int dead = --w->fresh <= 0 ? WHY_DRY : 0;
    w->hit_x = x, w->hit_y = y;
    if (y + r >= GROUND_Y && !dead) {                   /* the path drinks from its skin; one too dry for that bursts */
        if (cx < PATH_FREE) {                           /* (before the first bush: to see what a breath does, for nothing) */
            if (w->vy > Q / 5) event(w, EV_BOUNCE, x, 0);
        } else if (w->path_t >= PATH_AGAIN) {           /* (it rolls along: it pays now and then, not at every hop) */
            w->fresh -= PATH_DRY;
            if (w->fresh <= 0) dead = WHY_PATH, w->hit_y = GROUND_Y;
            w->path_x = x, w->path_t = 0;
            event(w, EV_PATH, x, 0);
        }
        w->by = (GROUND_Y - r) * Q;
        w->vy = -PATH_KICK;
        w->wobble = 20;
    }
    if (touches(w, x, y, r, '*')) dead = WHY_THORN, find_thorn(w, x, y, r);
    for (int i = 0; i < g->bees; i++) {
        int dx = g->b[i].x - x, dy = g->b[i].y - y, near = r + BEE_R;
        if (dx * dx + dy * dy < near * near) dead = WHY_BEE, w->hit_x = x - dx * r / near, w->hit_y = y - dy * r / near, event(w, EV_BEE, x, 0);
    }
    if (dead) { pop_bubble(w, dead); return; }
    for (int i = 0; i < g->passes; i++) {
        passenger *p = &g->p[i];
        int dx = p->x - x, dy = p->y - y, near = r + PASS_R;
        if (p->state != PS_WAIT || dx * dx + dy * dy >= near * near) continue;
        p->state = PS_IN;
        p->t = 0;
        w->aboard++;
        w->wobble = 20;
        event(w, EV_IN, x, w->aboard);
    }
    if (x >= g->x0 + g->w) gate(w);
}

void world_step(world *w, const input in[MAX_PLAYERS])
{
    w->events = 0;
    for (int i = 0; i < POPS; i++)
        if (w->pops[i].t < 1000) w->pops[i].t++;
    w->t++;
    w->pt++;
    if (w->path_t < 1000) w->path_t++;
    for (int i = 0; i < PLOTS; i++) {
        plot *g = &w->g[i];
        if (g->n < 0) continue;
        for (int k = 0; k < g->passes; k++) g->p[k].t++;
        bees_step(w, g);
    }
    if (w->over_t) { w->over_t++; return; }
    if (w->n >= GUST_FROM) {
        int t = w->t % GUST_T, up = t < 50 ? t : t < 170 ? 50 : t < 220 ? 220 - t : 0;
        w->gust = up * 256 / 50;
    } else w->gust = 256;
    int want = (BUB_R + BUB_GROW * w->aboard) * 10;     /* it grows, and shrinks, by the tenth */
    w->r10 += w->r10 < want ? 1 : w->r10 > want ? -2 : 0;
    if (w->r10 < BUB_R * 10) w->r10 = BUB_R * 10;
    if (w->wobble) w->wobble--;
    int32_t to = w->bx - BUB_X * Q;
    switch (w->phase) {
    case PH_BORN:                                       /* a new one grows at the first elephant's trunk */
        if (w->pt < BORN_T) break;
        w->vx = Q / 3;
        w->vy = -Q;
        phase(w, PH_FLY);
        event(w, EV_BORN, px(w->bx), 0);
        break;
    case PH_FLY:
        for (int p = 0; p < w->players; p++) elephant_step(w, &w->e[p], &in[p]);
        fly(w);
        break;
    default:
        break;
    }
    if (w->phase == PH_FLY || w->phase == PH_BORN) {
        if (w->phase == PH_FLY) to = w->bx - BUB_X * Q;
        w->cam += (to - w->cam) / 12;
    }
}
