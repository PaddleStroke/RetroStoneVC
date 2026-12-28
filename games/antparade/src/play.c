/*
 * Crumb Parade: the rules (DESIGN.md "Rules"): the scent that the drum major lays and that fades, the ants that go straight
 * on until they smell one, the puddles, the shoe, the watering can, the robin, and one garden after the other.
 * No drawing, no sound: deterministic, tested alone (tests/test_rules.c). Integer maths only.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
 */
#include "game.h"
#include <string.h>

#define D(i)  (w->d[(i) & (DOT_RING - 1)])

/* ---- maths ------------------------------------------------------------------------------------------------------------ */
int isqrt(int v)
{
    int r = 0, b = 1 << 30;
    if (v <= 0) return 0;
    while (b > v) b >>= 2;
    for (; b; b >>= 2) {
        if (v >= r + b) v -= r + b, r = (r >> 1) + b;
        else r >>= 1;
    }
    return r;
}

int isin(int a)
{
    static const int16_t q[65] = {0, 101, 201, 301, 401, 501, 601, 700, 799, 897, 995, 1092, 1189, 1285, 1380, 1474, 1567, 1660, 1751,
        1842, 1931, 2019, 2106, 2191, 2276, 2359, 2440, 2520, 2598, 2675, 2751, 2824, 2896, 2967, 3035, 3102, 3166, 3229, 3290,
        3349, 3406, 3461, 3513, 3564, 3612, 3659, 3703, 3745, 3784, 3822, 3857, 3889, 3920, 3948, 3973, 3996, 4017, 4036, 4052,
        4065, 4076, 4085, 4091, 4095, 4096};
    a &= 255;
    return a < 64 ? q[a] : a < 128 ? q[128 - a] : a < 192 ? -q[a - 128] : -q[256 - a];
}

int iatan(int dv, int du)
{
    int x = du < 0 ? -du : du, y = dv < 0 ? -dv : dv, a;
    if (!x && !y) return 0;
    if (x >= y) { int k = y * 256 / x; a = (k * 41 + k * (256 - k) / 256 * 11 + 128) >> 8; }     /* 0 .. 41 of 41 to 45 degrees */
    else { int k = x * 256 / y; a = 82 - ((k * 41 + k * (256 - k) / 256 * 11 + 128) >> 8); }
    a = a * 64 / 82;
    if (du < 0) a = 128 - a;
    return (dv < 0 ? -a : a) & 255;
}

static int near2(int du, int dv, int r) { return du * du + dv * dv < r * r; }
static int inside(int32_t u, int32_t v, int m) { return u > m * Q8 && v > m * Q8 && u < (GU - m) * Q8 && v < (GV - m) * Q8; }

int pace(const world *w, const int range[2])
{
    int s = w->stage < PACE_STAGES ? w->stage : PACE_STAGES;
    return range[0] + (range[1] - range[0]) * s / PACE_STAGES;
}

int scent_life(const world *w) { static const int r[2] = SCENT_LIFE; return pace(w, r); }
int scent_left(const world *w, const dot *p)
{
    int life = scent_life(w) * (p->on > 1 ? SCENT_PAD : 256) / 256, age = w->t - p->born;
    return !p->on || age >= life ? 0 : age <= 0 ? 256 : 256 - age * 256 / life;
}

int scent_max(const world *w) { static const int m[NESTS] = DOT_MAX; return m[w->g.nests - 1]; }

/* ---- the garden's ground ------------------------------------------------------------------------------------------------- */
int shape_dist(const shape *s, int u, int v, int *nu, int *nv)
{
    int du = s->u1 - s->u0, dv = s->v1 - s->v0, ll = du * du + dv * dv, au = (u - s->u0) * 8, av = (v - s->v0) * 8;
    if (ll) {
        int t = (u - s->u0) * du + (v - s->v0) * dv;
        t = t < 0 ? 0 : t > ll ? ll : t;
        au -= du * 8 * (t >> 2) / (ll >> 2), av -= dv * 8 * (t >> 2) / (ll >> 2);
    }
    int d = isqrt(au * au + av * av);
    if (nu) *nu = d ? au * Q8 / d : 0, *nv = d ? av * Q8 / d : Q8;
    return d - s->r * 8;
}

static const shape *bridge_at(const garden *g, int u, int v)
{
    for (int i = 0; i < g->shapes; i++)
        if (g->s[i].kind >= SH_RULER && shape_dist(&g->s[i], u, v, NULL, NULL) <= 0) return &g->s[i];
    return NULL;
}

static int kind_depth(const garden *g, int kind, int u, int v, int *nu, int *nv)
{
    int best = -4096;
    for (int i = 0; i < g->shapes; i++) {
        int a, b, d;
        if (g->s[i].kind != kind || (d = -shape_dist(&g->s[i], u, v, &a, &b)) <= best) continue;
        best = d;
        if (nu) *nu = a, *nv = b;
    }
    return best;
}

int water_depth(const garden *g, int u, int v) { return bridge_at(g, u, v) ? -4096 : kind_depth(g, SH_WATER, u, v, NULL, NULL); }
int stone_depth(const garden *g, int u, int v, int *nu, int *nv) { return kind_depth(g, SH_STONE, u, v, nu, nv); }

/* ---- the scent ------------------------------------------------------------------------------------------------------------- */
static int dot_ok(const world *w, int32_t i) { return i >= w->tail && i < w->head && D(i).on && scent_left(w, &D(i)); }
static int dot_next(const world *w, int32_t i) { return dot_ok(w, i + 1) && D(i + 1).stroke == D(i).stroke; }

/* a dot where the line is now, or none: deep water, a stone. Over a shore it is laid on the shore */
static void dot_lay(world *w)
{
    int u = w->raw_u / Q8, v = w->raw_v / Q8;
    for (int k = 0; k < 3; k++) {
        int nu = 0, nv = 0, kind = SH_WATER, in = bridge_at(&w->g, u, v) ? -4096 : kind_depth(&w->g, SH_WATER, u, v, &nu, &nv), want = SHORE * 8;
        if (in <= -want) kind = SH_STONE, in = stone_depth(&w->g, u, v, &nu, &nv);
        if (in <= -want) break;
        if (in > SHORE_IN * 8 && kind == SH_WATER) { w->gap = 1; return; }
        u += nu * (in + want + 7) / 8 / Q8, v += nv * (in + want + 7) / 8 / Q8;
        if (k == 2 && water_depth(&w->g, u, v) > 0) { w->gap = 1; return; }
    }
    if (u < 2 || v < 2 || u > GU - 2 || v > GV - 2) { w->gap = 1; return; }
    if (w->gap) w->stroke++, w->gap = 0;
    dot *p = w->head > w->tail ? &D(w->head - 1) : NULL;
    if (p && p->stroke == w->stroke) {
        if (near2(u - p->u, v - p->v, DOT_STEP - 1)) return;
        p->ang = (uint8_t)iatan(v - p->v, u - p->u);
    }
    if (w->head - w->tail >= scent_max(w)) w->tail++;
    dot n = {(int16_t)u, (int16_t)v, w->stroke, p && p->stroke == w->stroke ? p->ang : 0, (uint8_t)(w->pen_pad ? 2 : 1), w->t};
    D(w->head) = n;
    w->head++;
    w->events |= EV_LINE;
}

/* the line goes on to here, a dot each DOT_STEP */
static void line_to(world *w, int32_t u, int32_t v)
{
    for (int k = 0; k < 100; k++) {
        int du = (int)(u - w->raw_u) / 16, dv = (int)(v - w->raw_v) / 16, d = isqrt(du * du + dv * dv);
        if (d < DOT_STEP * 16) return;
        w->raw_u += du * 16 * DOT_STEP * 16 / d, w->raw_v += dv * 16 * DOT_STEP * 16 / d;
        dot_lay(w);
    }
}

static void wipe(world *w, int u, int v, int r)
{
    for (int32_t i = w->tail; i < w->head; i++)
        if (near2(D(i).u - u, D(i).v - v, r)) D(i).on = 0;
}

static void pen_step(world *w, const input *in)
{
    int down = w->pen_down;
    int32_t u = w->pen_u, v = w->pen_v;
    if (in->touch) {
        u = in->tu * Q8, v = in->tv * Q8;
        down = 1;
        w->fingered = 1;
        w->pen_run = w->pen_pad = 0;
    } else {
        if (in->du || in->dv || in->a || in->home) w->pen_pad = 1;
        if (in->home && !w->pen_down) {
            u = w->g.n[w->pen_nest % w->g.nests].u * Q8, v = w->g.n[w->pen_nest % w->g.nests].v * Q8;
            w->pen_nest++;
        }
        int max = in->a ? PEN_VDRAW : PEN_V1, s;
        w->pen_run = in->du || in->dv ? w->pen_run + 1 : 0;
        s = PEN_V0 + (max - PEN_V0) * (w->pen_run < PEN_ACC ? w->pen_run : PEN_ACC) / PEN_ACC;
        if (in->du && in->dv) s = s * 181 / 256;
        u += in->du * s, v += in->dv * s;
        down = in->a;
    }
    u = u < 0 ? 0 : u > GU * Q8 ? GU * Q8 : u;
    v = v < 0 ? 0 : v > GV * Q8 ? GV * Q8 : v;
    if (down && !w->pen_down) {                             /* a new line; at a nest it begins in the nest */
        w->stroke++, w->gap = 0;
        w->stray = 0;
        w->raw_u = w->soft_u = u, w->raw_v = w->soft_v = v;
        for (int i = 0; i < w->g.nests; i++)
            if (near2(w->g.n[i].u - (int)(u / Q8), w->g.n[i].v - (int)(v / Q8), NEST_PEN)) w->raw_u = w->g.n[i].u * Q8, w->raw_v = w->g.n[i].v * Q8;
        dot_lay(w);
    }
    if (down) {
        w->soft_u += in->touch ? (u - w->soft_u) * 5 / 8 : u - w->soft_u;
        w->soft_v += in->touch ? (v - w->soft_v) * 5 / 8 : v - w->soft_v;
        line_to(w, w->soft_u, w->soft_v);
        if (w->head - w->tail > 2) w->drawn = 1;
    } else if (w->pen_down) {
        line_to(w, w->pen_u, w->pen_v);
    }
    w->pen_u = u, w->pen_v = v;
    w->pen_down = down;
}

/* ---- the ants --------------------------------------------------------------------------------------------------------------- */
static void at(world *w, int32_t u, int32_t v, int ev)
{
    w->events |= ev;
    w->ev_u = (int)(u / Q8), w->ev_v = (int)(v / Q8);
}

static void points(world *w, int n) { w->score += n, w->pop = n, w->pop_t = 0; }

static void ant_lose(world *w, ant *a, int st, int ev)
{
    if (a->carry) {                                         /* the berry lies where it was dropped, on dry ground */
        int k = a->carry - 1, u = (int)(a->u / Q8), v = (int)(a->v / Q8);
        w->treat_st[k] = 0;
        if (inside(a->u, a->v, 8) && water_depth(&w->g, u, v) < -40) w->treat_u[k] = (int16_t)u, w->treat_v[k] = (int16_t)v;
        else w->treat_u[k] = w->g.treat[k][0], w->treat_v[k] = w->g.treat[k][1];
        a->carry = 0;
    }
    a->st = (uint8_t)st, a->t = 0;
    if (w->phase != PH_PLAY) return;
    at(w, a->u, a->v, ev | EV_OVER);
    w->lost++;
    w->phase = PH_LOST, w->t = 0;
}

int edge_left(const world *w, const ant *a)
{
    static const int r[2] = EDGE_WAIT, first[2] = EDGE_FIRST;
    int n = w->stage < 2 ? first[w->stage] : pace(w, r);
    if (w->stage > PACE_STAGES) n -= (w->stage - PACE_STAGES) * EDGE_LESS;
    if (n < EDGE_MIN) n = EDGE_MIN;
    return (w->fingered ? n : n * EDGE_PAD / 256) - a->edge;
}

/* an ant without a line stops here: the water, the tall grass. It dares not go on, for a while */
static void ant_stop(world *w, ant *a, int ev)
{
    if (a->wait != 1 && !a->edge) {
        at(w, a->u, a->v, EV_SCARE);
        w->scares++, w->scares_here++;
        w->stray = 1, w->streak = 0;
    }
    a->wait = 1;
    a->edge++;
    if (edge_left(w, a) <= 0) ant_lose(w, a, ev == EV_WET ? AS_WET : AS_GONE, ev);
}

/* one that has stopped before it, near and in its way */
static int ant_queue(const world *w, const ant *a)
{
    if (a->edge) return 0;
    for (int i = 0; i < ANTS; i++) {
        const ant *b = &w->a[i];
        if (b == a || b->st != AS_WALK || !b->wait || b->age < a->age) continue;       /* (behind an older one only: no ring of them) */
        int du = (int)(b->u - a->u) / Q8, dv = (int)(b->v - a->v) / Q8;
        if (du * du + dv * dv < QUEUE * QUEUE && du * isin(a->ang + 64) + dv * isin(a->ang) > 0) return 1;
    }
    return 0;
}

static void ant_fed(world *w, ant *a)
{
    a->st = AS_FED, a->t = 0;
    at(w, a->u, a->v, EV_FED);
    if (w->phase != PH_PLAY) return;
    w->fed++, w->streak++;
    w->stray = 0;
    if (w->streak == STREAK_2 || w->streak == STREAK_3) w->events |= EV_STREAK;
    int n = w->streak >= STREAK_3 ? 3 : w->streak >= STREAK_2 ? 2 : 1;
    if (a->carry) {
        w->treat_st[a->carry - 1] = 2;
        n += TREAT_BONUS;
        w->events |= EV_BERRY;
    }
    points(w, n);
    if (--w->need > 0) return;
    w->phase = PH_WIN, w->t = 0;
    w->events |= EV_WIN;
    w->clean = !w->scares_here;
    if (w->clean) w->score += CLEAN_BONUS;
}

/* the newest line within reach, if it is newer than the one it follows: the newest scent always wins */
static void ant_smell(const world *w, ant *a)
{
    int u = (int)(a->u / Q8), v = (int)(a->v / Q8), r = a->wait ? (w->stage < 2 ? SMELL_EDGE_1 : SMELL_EDGE_R) : a->age < SMELL_NEST_T ? SMELL_NEST_R : a->on < 0 ? SMELL_LOST_R : SMELL_R, best = r * r, line = -1;
    int32_t to = -1;
    for (int32_t i = w->head - 1; i >= w->tail; i--) {
        const dot *p = &D(i);
        if (line >= 0 && p->stroke != line) break;
        if (a->on >= 0 && p->stroke == a->line) break;
        if (!p->on || !dot_next(w, i)) continue;
        if (p->stroke == a->left_line && i <= a->left && i > a->left - 12 - (a->wait ? 200 : 0)) continue;
        int du = p->u - u, dv = p->v - v, d = du * du + dv * dv;
        if (d >= best) continue;
        best = d, to = i, line = p->stroke;
    }
    if (to >= 0) a->on = to, a->line = (uint16_t)line;
}

static void ant_walk(world *w, ant *a, int k)
{
    static const int speed[2] = ANT_V, warn[2] = SHOE_WARN;
    int u = (int)(a->u / Q8), v = (int)(a->v / Q8), aim = a->ang, s = pace(w, speed);
    int fu = w->g.food_u - u, fv = w->g.food_v - v;
    a->age++;
    if (near2(fu, fv, FOOD_R)) { ant_fed(w, a); return; }
    if (near2(fu, fv, FOOD_SMELL_R)) {
        aim = iatan(fv, fu);
        a->on = -1;
    } else {
        if ((w->t + k) % 2 == 0) ant_smell(w, a);
        if (a->on >= 0 && !dot_ok(w, a->on)) a->on = -1;    /* it has faded: straight on */
        if (a->on >= 0) {
            for (int n = 0; n < 6 && dot_next(w, a->on); n++) {
                const dot *p = &D(a->on), *q = &D(a->on + 1);
                int d0 = (p->u - u) * (p->u - u) + (p->v - v) * (p->v - v), d1 = (q->u - u) * (q->u - u) + (q->v - v) * (q->v - v);
                if (d1 >= d0 && d0 > 6) break;
                a->on++;
            }
            if (!dot_next(w, a->on)) {                      /* its end: on, the way the line's last part went */
                int32_t b = a->on;
                while (b > a->on - 5 && dot_ok(w, b - 1) && D(b - 1).stroke == a->line) b--;
                if (b < a->on) a->ang = (uint8_t)iatan(D(a->on).v - D(b).v, D(a->on).u - D(b).u);
                aim = a->ang;
                a->left = a->on, a->left_line = a->line;
                a->on = -1;
            } else {
                int32_t to = a->on + 1;
                if (dot_next(w, to)) to++;
                aim = iatan(D(to).v * Q8 - (int)a->v, D(to).u * Q8 - (int)a->u);
            }
        }
    }
    int turn = (int8_t)(aim - a->ang);
    a->ang = (uint8_t)(a->ang + (turn > ANT_TURN ? ANT_TURN : turn < -ANT_TURN ? -ANT_TURN : turn));
    if (a->on < 0 && !near2(fu, fv, FOOD_SMELL_R) && (a->wait = ant_queue(w, a) ? 2 : a->wait == 2 ? 0 : a->wait) == 2) return;
    int32_t u0 = a->u, v0 = a->v;
    int dark = w->shoe.st == HZ_WARN && near2(u - w->shoe.u, v - w->shoe.v, SHOE_R);
    if (dark) s = s * 7 / 4;                                /* it runs out of the shadow */
    a->u += isin(a->ang + 64) * s / 4096, a->v += isin(a->ang) * s / 4096;
    u = (int)(a->u / Q8), v = (int)(a->v / Q8);
    if (w->shoe.st == HZ_WARN && !dark && w->shoe.t > pace(w, warn) - SHOE_DODGE && near2(u - w->shoe.u, v - w->shoe.v, SHOE_R)) {
        a->u = u0, a->v = v0;                               /* "not under there!" */
        return;
    }

    /* a stone, a shoe that stands there: round it */
    int nu = 0, nv = 0, in = stone_depth(&w->g, u, v, &nu, &nv) + 4 * 8;
    if (w->shoe.st == HZ_ON) {
        shape shoe = {SH_STONE, w->shoe.u, w->shoe.v, w->shoe.u, w->shoe.v, SHOE_R - 5};
        int a1, b1, d = -shape_dist(&shoe, u, v, &a1, &b1) + 4 * 8;
        if (d > in) in = d, nu = a1, nv = b1;
    }
    if (in > 0) {
        int side = nu * isin(a->ang) - nv * isin(a->ang + 64);              /* the side it is on already; right in front: by turns */
        if (side < 60000 && side > -60000) side = k & 1 ? 1 : -1;
        side = side > 0 ? 1 : -1;
        a->u += nu * in / 8 - side * nv * s / Q8 * 3 / 4, a->v += nv * in / 8 + side * nu * s / Q8 * 3 / 4;
        u = (int)(a->u / Q8), v = (int)(a->v / Q8);
    }
    /* a bridge keeps it in its middle */
    const shape *b = bridge_at(&w->g, u, v);
    if (b && shape_dist(b, u, v, &nu, &nv) > -(BRIDGE_HALF - 3) * 8) a->u -= nu * 2 / 5, a->v -= nv * 2 / 5;
    int wet = b ? -4096 : kind_depth(&w->g, SH_WATER, u, v, &nu, &nv) + SHY * 8, out = !inside(a->u, a->v, EDGE);
    if (wet > 0 && (a->on >= 0 || near2(fu, fv, FOOD_SMELL_R))) {       /* it knows where to go: along the shore */
        int side = nu * isin(a->ang) - nv * isin(a->ang + 64) > 0 ? 1 : -1;
        a->u += nu * wet / 8 - side * nv * s / Q8 / 2, a->v += nv * wet / 8 + side * nu * s / Q8 / 2;
        wet = 0;
    }
    if (out && a->on >= 0) {                                /* a line at the very edge */
        a->u = a->u < EDGE * Q8 ? EDGE * Q8 : a->u > (GU - EDGE) * Q8 ? (GU - EDGE) * Q8 : a->u;
        a->v = a->v < EDGE * Q8 ? EDGE * Q8 : a->v > (GV - EDGE) * Q8 ? (GV - EDGE) * Q8 : a->v;
        out = 0;
    }
    if (wet > 0 || out) {
        a->u = u0, a->v = v0;
        ant_stop(w, a, wet > 0 ? EV_WET : EV_GONE);
        return;
    }
    a->wait = 0;
    if (a->edge > 0) a->edge -= a->edge > 3 ? 3 : a->edge;  /* saved: it takes heart again */
    for (int i = 0; i < w->g.treats && !a->carry; i++)
        if (!w->treat_st[i] && near2(w->treat_u[i] - u, w->treat_v[i] - v, 9)) w->treat_st[i] = 1, a->carry = (uint8_t)(i + 1), at(w, a->u, a->v, EV_PICK);
}

int nest_thirsty(const world *w, int n)
{
    int walk = 0;
    for (int i = 0; i < ANTS; i++) walk += w->a[i].st == AS_WALK && w->a[i].on >= 0;       /* (one off the line is as good as lost) */
    if (!w->open[n] || walk >= w->need) return 0;
    for (int32_t i = w->tail; i < w->head; i++)
        if (scent_left(w, &D(i)) > 64 && near2(D(i).u - w->g.n[n].u, D(i).v - w->g.n[n].v, 30)) return 0;
    return 1;
}

int run_medal(const world *w)
{
    static const int tiers[2][4] = {MEDAL_PAD, MEDAL_SCORES};
    int m = 0;
    while (m < 4 && w->score >= tiers[w->fingered][m]) m++;
    return m;
}

/* the ants wait in their nest until they smell something, but not for ever */
static int nest_opens(const world *w, int n)
{
    if (w->t >= (w->first && !w->stage ? WAIT_FIRST : WAIT_NEXT) || w->since > WAIT_OTHER) return 1;
    for (int32_t i = w->tail; i + 2 < w->head; i++)
        if (near2(D(i).u - w->g.n[n].u, D(i).v - w->g.n[n].v, SMELL_NEST_R)) return 1;
    return 0;
}

static void ants_step(world *w)
{
    static const int gap[2] = SPAWN_GAP;
    if (w->stray) w->stray++;
    if (w->phase == PH_PLAY && !(w->first && !w->stage && w->stray && w->stray < WAIT_STRAY))
        for (int n = 0; n < w->g.nests; n++) {
            if (w->open[n]) w->spawn[n]--;
            else if (nest_opens(w, n)) w->open[n] = 1;
            if (!w->open[n] || w->spawn[n] > 0) continue;
            w->spawn[n] = pace(w, gap) * (w->g.nests + 1) / 2;
            for (int i = 0; i < ANTS; i++) {
                ant *a = &w->a[i];
                if (a->st) continue;
                memset(a, 0, sizeof *a);
                a->st = AS_WALK, a->nest = (uint8_t)n, a->ang = (uint8_t)w->g.n[n].ang;
                a->u = w->g.n[n].u * Q8, a->v = w->g.n[n].v * Q8;
                a->on = a->left = -1;
                at(w, a->u, a->v, EV_OUT);
                break;
            }
        }
    for (int i = 0; i < ANTS; i++) {
        ant *a = &w->a[i];
        static const uint8_t stay[7] = {0, 0, 40, 70, 80, 50, 40};
        if (!a->st) continue;
        a->t++;
        if (a->st == AS_WALK) {
            if (w->phase == PH_PLAY) ant_walk(w, a, i);
        } else if (a->t > stay[a->st] && w->phase != PH_LOST) {
            a->st = AS_NONE;
        }
    }
}

/* ---- the shoe, the watering can, the robin ------------------------------------------------------------------------------------ */
/* a place where the parade will be in `ahead` frames; 0: none */
static int parade_at(world *w, int ahead, int *pu, int *pv)
{
    static const int speed[2] = ANT_V;
    int from = rs_rng_range(&w->rng, ANTS), way = pace(w, speed) * ahead / Q8;
    for (int k = 0; k < ANTS; k++) {
        const ant *a = &w->a[(from + k) % ANTS];
        if (a->st != AS_WALK) continue;
        int u = (int)(a->u / Q8), v = (int)(a->v / Q8);
        if (a->on >= 0) {
            int32_t i = a->on;
            for (int n = way / DOT_STEP; n > 0 && dot_next(w, i); n--) i++;
            u = D(i).u, v = D(i).v;
        } else {
            u += isin(a->ang + 64) * way / 4096, v += isin(a->ang) * way / 4096;
        }
        *pu = u, *pv = v;
        return 1;
    }
    return 0;
}

static int clear_spot(const world *w, int u, int v, int food, int nests, int bridges)
{
    if (!inside(u * Q8, v * Q8, 18) || near2(u - w->g.food_u, v - w->g.food_v, food) || water_depth(&w->g, u, v) > 0) return 0;
    for (int i = 0; i < w->g.nests; i++) if (near2(u - w->g.n[i].u, v - w->g.n[i].v, nests)) return 0;
    for (int i = 0; i < w->g.shapes; i++)
        if (w->g.s[i].kind >= SH_RULER && shape_dist(&w->g.s[i], u, v, NULL, NULL) < bridges * 8) return 0;
    return 1;
}

static void hazard_go(hazard *h, int st) { h->st = (int16_t)st, h->t = 0; }

static void shoe_step(world *w)
{
    static const int wait[2] = SHOE_WAIT, warn[2] = SHOE_WARN;
    hazard *h = &w->shoe;
    int u, v;
    h->t++;
    switch (h->st) {
    case HZ_WAIT:
        if (h->t < h->n || !parade_at(w, pace(w, warn) - 20, &u, &v) || !clear_spot(w, u, v, 62, 50, 30)) break;
        h->u = (int16_t)u, h->v = (int16_t)v;
        hazard_go(h, HZ_WARN);
        at(w, u * Q8, v * Q8, EV_SHADOW);
        break;
    case HZ_WARN:
        if (h->t < pace(w, warn)) break;
        hazard_go(h, HZ_ON);
        at(w, h->u * Q8, h->v * Q8, EV_STOMP);
        for (int i = 0; i < ANTS; i++)
            if (w->a[i].st == AS_WALK && near2((int)(w->a[i].u / Q8) - h->u, (int)(w->a[i].v / Q8) - h->v, SHOE_KILL)) ant_lose(w, &w->a[i], AS_FLAT, EV_FLAT);
        wipe(w, h->u, h->v, SHOE_R);
        break;
    case HZ_ON:
        if (h->t >= SHOE_STAY) hazard_go(h, HZ_OFF);
        break;
    default:
        if (h->t < SHOE_LIFT) break;
        hazard_go(h, HZ_WAIT);
        h->n = (int16_t)(pace(w, wait) * (75 + rs_rng_range(&w->rng, 50)) / 100);
    }
}

static void rain_step(world *w)
{
    static const int wait[2] = RAIN_WAIT;
    hazard *h = &w->rain;
    int u, v;
    h->t++;
    switch (h->st) {
    case HZ_WAIT:
        if (h->t < h->n || !parade_at(w, 60, &u, &v)) break;
        h->dv = rs_rng_range(&w->rng, 2) ? 1 : -1;
        h->u = (int16_t)(u < 60 ? 60 : u > w->g.food_u - 30 ? w->g.food_u - 30 : u);
        h->v = (int16_t)(h->dv > 0 ? -RAIN_R : GV + RAIN_R);
        h->pos = h->v * Q8;
        hazard_go(h, HZ_WARN);
        at(w, h->u * Q8, GV / 2 * Q8, EV_RAIN);
        break;
    case HZ_WARN:
        if (h->t >= RAIN_WARN) hazard_go(h, HZ_ON);
        break;
    case HZ_ON:
        h->pos += h->dv * RAIN_V;
        h->v = (int16_t)(h->pos / Q8);
        wipe(w, h->u, h->v, RAIN_R);
        if (h->v > -RAIN_R && h->v < GV + RAIN_R) break;
        hazard_go(h, HZ_OFF);
        break;
    default:
        hazard_go(h, HZ_WAIT);
        h->n = (int16_t)(pace(w, wait) * (75 + rs_rng_range(&w->rng, 50)) / 100);
    }
}

static void bird_step(world *w, const input *in)
{
    static const int wait[2] = BIRD_WAIT, look[2] = BIRD_LOOK;
    hazard *h = &w->bird;
    int u, v;
    h->t++;
    if ((h->st == HZ_ON || (h->st == HZ_WARN && h->t > BIRD_WARN / 2)) && (in->touch || !w->pen_down || in->a) &&
        near2((int)(w->pen_u / Q8) - h->u, (int)(w->pen_v / Q8) - h->v, BIRD_SHOO_R)) {
        hazard_go(h, HZ_OFF);
        points(w, SHOO_BONUS);
        at(w, h->u * Q8, h->v * Q8, EV_SHOO);
        return;
    }
    switch (h->st) {
    case HZ_WAIT:
        if (h->t < h->n || !parade_at(w, 80, &u, &v)) break;
        v += rs_rng_range(&w->rng, 2) ? 14 : -14;
        if (!clear_spot(w, u, v, 56, 46, 0) || near2(u - (int)(w->pen_u / Q8), v - (int)(w->pen_v / Q8), BIRD_SHOO_R + 16)) break;
        h->u = (int16_t)u, h->v = (int16_t)v;
        hazard_go(h, HZ_WARN);
        at(w, u * Q8, v * Q8, EV_BIRD);
        break;
    case HZ_WARN:
        if (h->t >= BIRD_WARN) hazard_go(h, HZ_ON);
        break;
    case HZ_ON: {
        int best = BIRD_REACH * BIRD_REACH, who = -1;
        if (h->t < pace(w, look)) break;
        for (int i = 0; i < ANTS; i++) {
            int du = (int)(w->a[i].u / Q8) - h->u, dv = (int)(w->a[i].v / Q8) - h->v, d = du * du + dv * dv;
            if (w->a[i].st == AS_WALK && d < best) best = d, who = i;
        }
        if (who >= 0) {
            w->bird_dir = iatan((int)(w->a[who].v / Q8) - h->v, (int)(w->a[who].u / Q8) - h->u);
            ant_lose(w, &w->a[who], AS_EATEN, EV_EATEN);
        } else if (h->t > pace(w, look) + BIRD_BORED) {
            hazard_go(h, HZ_OFF);                           /* nobody comes by here */
        }
        break;
    }
    default:
        if (h->t < 40) break;
        hazard_go(h, HZ_WAIT);
        h->n = (int16_t)(pace(w, wait) * (75 + rs_rng_range(&w->rng, 50)) / 100);
    }
}

/* ---- one garden after the other -------------------------------------------------------------------------------------------------- */
void world_garden(world *w, int id, int mirror)
{
    garden_get(&w->g, id, mirror);
    w->id = id, w->mirror = mirror;
    w->phase = PH_ENTER, w->t = 0;
    w->quota = w->need = QUOTA_FIRST + QUOTA_MORE * w->stage < QUOTA_MAX ? QUOTA_FIRST + QUOTA_MORE * w->stage : QUOTA_MAX;
    w->scares_here = 0;
    w->drawn = w->since = w->stray = 0;
    for (int i = 0; i < NESTS; i++) w->spawn[i] = w->open[i] = 0;
    w->head = w->tail = 0;
    w->stroke = 0;
    memset(w->a, 0, sizeof w->a);
    /* the drum major stands beside the nest, near enough (NEST_PEN) that the first line on a pad begins in it */
    w->pen_u = (w->g.n[0].u + 17) * Q8, w->pen_v = (w->g.n[0].v < GV / 2 ? w->g.n[0].v + 16 : w->g.n[0].v - 16) * Q8;
    w->pen_down = w->pen_run = w->pen_nest = 0;
    for (int i = 0; i < w->g.treats; i++) w->treat_st[i] = 0, w->treat_u[i] = w->g.treat[i][0], w->treat_v[i] = w->g.treat[i][1];
    memset(&w->shoe, 0, sizeof w->shoe), memset(&w->rain, 0, sizeof w->rain), memset(&w->bird, 0, sizeof w->bird);
    w->shoe.n = (int16_t)(230 + rs_rng_range(&w->rng, 120));
    w->rain.n = (int16_t)(330 + rs_rng_range(&w->rng, 240));
    w->bird.n = (int16_t)(300 + rs_rng_range(&w->rng, 300));
    w->pop_t = 1000;
}

static void next_garden(world *w)
{
    int tier = w->stage < 4 ? 1 : w->stage < 9 ? 2 : 2 + (rs_rng_range(&w->rng, 3) > 0), n = 0, id = 0;
    for (int pass = 0; pass < 2 && !n; pass++) {
        for (int i = 0; i < GARDENS; i++)
            if (gardens[i].tier == tier && !(w->bagged >> i & 1) && i != w->id && !rs_rng_range(&w->rng, ++n)) id = i;
        if (!n)
            for (int i = 0; i < GARDENS; i++) if (gardens[i].tier == tier) w->bagged &= ~(1u << i);
    }
    w->bagged |= 1u << id;
    world_garden(w, id, rs_rng_range(&w->rng, 2));
}

void world_init(world *w, uint32_t seed, int first)
{
    memset(w, 0, sizeof *w);
    rs_rng_seed(&w->rng, seed ^ 0xA17Fu);
    for (int i = 0; i < 4; i++) rs_rng_next(&w->rng);
    w->first = first;
    world_garden(w, 0, 0);
}

void world_step(world *w, const input *in)
{
    w->events = 0;
    w->frames++;
    w->t++;
    w->pop_t++;
    if (w->phase == PH_ENTER) {
        if (w->t >= ENTER_T) w->phase = PH_PLAY, w->t = 0;
        return;
    }
    if (w->phase == PH_PLAY) {
        while (w->tail < w->head && !scent_left(w, &D(w->tail))) w->tail++;
        pen_step(w, in);
        if (w->since || w->open[0] || w->open[1]) w->since++;
    }
    ants_step(w);
    if (w->phase == PH_PLAY && w->since > 0) {
        if (w->stage >= SHOE_FROM) shoe_step(w);
        if (w->stage >= RAIN_FROM && w->phase == PH_PLAY) rain_step(w);
        if (w->stage >= BIRD_FROM && w->phase == PH_PLAY) bird_step(w, in);
    } else {
        w->shoe.t++, w->rain.t++, w->bird.t++;
    }
    if (w->phase == PH_WIN) {
        if (w->t == 1)
            for (int i = 0; i < ANTS; i++) if (w->a[i].st == AS_WALK) w->a[i].t = 0;
        if (w->t >= WIN_T) {
            w->stage++;
            next_garden(w);
            w->events |= EV_NEXT;
        }
    }
}
