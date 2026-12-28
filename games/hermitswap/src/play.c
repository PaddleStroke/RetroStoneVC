/*
 * Hermit Swap: the rules. A beach that never ends, laid out section by section; a crab that walks by itself, with one shell
 * on its back and one in its claw; the tide behind it.
 * No drawing, no sound, no clock: the same seed and the same buttons give the same run (tests/test_rules.c).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hermitswap/LICENSE.
 */
#include "game.h"
#include <string.h>

static const int RUN[SHELLS] = T_RUN, WET[SHELLS] = T_WET, JUMP[SHELLS] = T_JUMP, GRAV[SHELLS] = T_GRAV, TALL[SHELLS] = T_TALL,
                 LIFT[SHELLS] = T_FLOAT;

static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }
static int iabs(int v) { return v < 0 ? -v : v; }

/* ---- the beach: columns, things, pearls ------------------------------------------------------------------------------- */
static int floor8(int x) { return x >= 0 ? x / 8 : -((7 - x) / 8); }

/* the sand's height at a place, Q8 */
static int32_t sand_q8(const world *w, int32_t x)
{
    int c = floor8((int)(x >> 8)), f = (int)(x - (int32_t)c * 8 * Q8_ONE);      /* 0 .. 2047 */
    int a = w->h[c & (COLS - 1)], b = w->h[(c + 1) & (COLS - 1)];
    return a * Q8_ONE + (b - a) * f / 8;
}
int sand_y(const world *w, int x) { return BASE_Y - (int)(sand_q8(w, x * Q8_ONE) / Q8_ONE); }
int is_water(const world *w, int x) { return w->water[floor8(x) & (COLS - 1)]; }

static void col(world *w, int step, int water)
{
    w->h[w->gen_c & (COLS - 1)] = (int8_t)w->gen_h;
    w->water[w->gen_c & (COLS - 1)] = (uint8_t)water;
    w->gen_h += step;
    w->gen_c++;
    w->h[w->gen_c & (COLS - 1)] = (int8_t)w->gen_h;
}
static int gen_x(const world *w) { return w->gen_c * 8; }

static void level(world *w, int px) { for (int n = (px + 7) / 8; n > 0; n--) col(w, 0, 0); }

/* a slope to a height: it starts and ends gently, at most `steep` px a column (even) */
static void slope(world *w, int to, int steep, int water)
{
    int s = 0;
    while (w->gen_h != to) {
        int d = to - w->gen_h, a = iabs(d);
        s = imin(s + 2, steep);
        int k = imin(s, a > 8 ? steep : a > 3 ? 4 : 2);
        k = imin(k, a);
        col(w, d > 0 ? k : -k, water);
    }
}

static thing *put(world *w, int kind, int x, int y, int ww, int h, int v)
{
    thing *t = &w->th[w->nth % THINGS];
    memset(t, 0, sizeof *t);
    t->kind = kind, t->id = ++w->nth, t->x = x, t->y = y, t->w = ww, t->h = h, t->v = v;
    return t;
}
static void put_pearl(world *w, int x, int up)
{
    pearl *p = &w->pe[w->npe++ % PEARLS];
    p->x = x, p->y = BASE_Y - up, p->got = 0;
}
/* n pearls over a jump: an arc `high` px tall round x */
static void arc(world *w, int x, int n, int dx, int foot, int high)
{
    for (int i = 0; i < n; i++) {
        int k = i * 2 - (n - 1);
        put_pearl(w, x + k * dx / 2, foot + high - high * k * k / (n * n));
    }
}

int thing_x(const thing *t) { return t->kind == TH_GULL ? t->x - t->t * GULL_V / Q8_ONE : t->x; }

/* ---- the sections ---------------------------------------------------------------------------------------------------------- */
/* the shell a section is made for */
static const int fit[SECTIONS] = {SH_NONE, SH_BELL, SH_CORK, SH_WHEEL, SH_BELL, SH_BELL, SH_NONE};

static void urchin(world *w, int x) { put(w, TH_URCHIN, x, BASE_Y - w->gen_h, 12, 10, 0); }        /* on level sand */

static void sec_urchins(world *w, int d)
{
    int n = 2 + rs_rng_range(&w->rng, 2) + d / 5, gap = imax(200 - d * 5, 130);
    if (n > 6) n = 6;
    for (int i = 0; i < n; i++) {
        int two = d >= 5 && rs_rng_range(&w->rng, 3) == 0;
        level(w, 24);
        int x = gen_x(w) - 8;
        urchin(w, x);
        if (two) urchin(w, x + 14);
        if (rs_rng_range(&w->rng, 2)) arc(w, x + two * 7, 5, 16, 24, 36);
        level(w, gap - 24 + rs_rng_range(&w->rng, 40) + two * 24);
    }
}

static void sec_pool(world *w, int d)
{
    int len = imin(170 + rs_rng_range(&w->rng, 80) + d * 14, 440), a = gen_x(w);
    slope(w, POOL_H, 6, 1);
    level(w, 0);
    int x0 = gen_x(w);
    for (int k = 0; k < len / 8; k++) col(w, 0, 1);
    int x1 = gen_x(w), n = d >= 3 ? 1 + (len > 300) : 0;
    slope(w, 0, 6, 1);
    for (int i = 0; i < n; i++) {                       /* jellyfish at the top: the cork hops over them */
        int x = x0 + (x1 - x0) * (i * 2 + 1) / (n * 2);
        put(w, TH_JELLY, x, WATER_Y + 4, 12, 12, 0);
        arc(w, x, 3, 20, 26, 18);
    }
    for (int x = x0 + 8, k = 0; x < x1; x += 26, k++)   /* a line of pearls on the water, or one on the bottom */
        if (n == 0 && k % 6 < 4) put_pearl(w, x, 6);
        else if (n && k % 5 < 2) put_pearl(w, x, POOL_H + 10);
    w->water[floor8(a) & (COLS - 1)] = 1;
}

static void sec_dunes(world *w, int d)
{
    int n = 2 + rs_rng_range(&w->rng, 2) + (d > 8);
    for (int i = 0; i < n; i++) {
        int high = 28 + rs_rng_range(&w->rng, 4) * 8;
        slope(w, high, i ? 6 : 4, 0);
        int x = gen_x(w);
        slope(w, i == n - 1 ? 0 : rs_rng_range(&w->rng, 2) * 8, 6, 0);
        arc(w, x + 50, 5, 18, high, 26);                /* where a fast wheel flies */
        if (d >= 6 && i < n - 1 && rs_rng_range(&w->rng, 3) == 0) { level(w, 32); urchin(w, gen_x(w) - 16); level(w, 24); }
    }
}

static void sec_walls(world *w, int d)
{
    int n = imin(1 + rs_rng_range(&w->rng, 2) + d / 4, 4);
    for (int i = 0; i < n; i++) {
        int h = 32 + 16 * rs_rng_range(&w->rng, d < 3 ? 2 : 3);
        level(w, 16);
        put(w, TH_WALL, gen_x(w), BASE_Y - w->gen_h, 24, h, rs_rng_range(&w->rng, 2));
        if (h == 32) arc(w, gen_x(w) + 12, 3, 22, 46, 18);
        level(w, 150 + rs_rng_range(&w->rng, 40));
        if (d >= 6 && rs_rng_range(&w->rng, 2)) { urchin(w, gen_x(w) - 40); level(w, 80); }
    }
}

static void sec_gulls(world *w, int d)
{
    int n = imin(2 + rs_rng_range(&w->rng, 2) + d / 5, 5), before = 1;
    for (int i = 0; i < n; i++) {
        int high = !before && rs_rng_range(&w->rng, 5) < 2;
        level(w, 120);
        put(w, TH_GULL, gen_x(w) + 120, BASE_Y - w->gen_h - (high ? 56 : 12), 20, 10, high);
        if (!high && rs_rng_range(&w->rng, 2)) arc(w, gen_x(w), 3, 22, 34, 18);
        else for (int k = 0; k < 3; k++) put_pearl(w, gen_x(w) - 40 + k * 20, 8);
        level(w, 120);
        before = high;
    }
    level(w, 100);
}

static void sec_planks(world *w, int d)
{
    int len = 120 + 8 * rs_rng_range(&w->rng, 9), x = gen_x(w);
    put(w, TH_PLANK, x, BASE_Y - w->gen_h, len, 26, 0);
    for (int k = 14; k < len - 6; k += 20) put_pearl(w, x + k, 8);              /* inside: for a bare crab only */
    if (d >= 4) put(w, TH_URCHIN, x + len / 2 + 10, BASE_Y - w->gen_h - 26, 12, 10, 0);
    level(w, len + 110);
}

/* the six kinds in a shuffled bag: never the same twice, everything comes round */
static int draw_kind(world *w)
{
    if (!w->nbag) {
        for (int k = SE_URCHINS; k < SECTIONS; k++) w->bag[w->nbag++] = k;
        for (int i = w->nbag - 1; i > 0; i--) {
            int j = rs_rng_range(&w->rng, i + 1), s = w->bag[i];
            w->bag[i] = w->bag[j], w->bag[j] = s;
        }
        if (w->bag[w->nbag - 1] == w->last_kind) { int s = w->bag[0]; w->bag[0] = w->last_kind, w->bag[w->nbag - 1] = s; }
    }
    return w->last_kind = w->bag[--w->nbag];
}

static void offer(world *w, int shell)
{
    level(w, 40);
    put(w, TH_SHELL, gen_x(w), BASE_Y - w->gen_h, 16, 16, shell);
    level(w, 90);
}

static void section_of(world *w, int kind, int d)
{
    section *s = &w->se[w->nse++ % SECS];
    s->kind = kind, s->x0 = gen_x(w);
    switch (kind) {
    case SE_URCHINS: sec_urchins(w, d); break;
    case SE_POOL: sec_pool(w, d); break;
    case SE_DUNES: sec_dunes(w, d); break;
    case SE_WALLS: sec_walls(w, d); break;
    case SE_GULLS: sec_gulls(w, d); break;
    case SE_PLANKS: sec_planks(w, d); break;
    default: break;
    }
    s->x1 = gen_x(w);
}

/* The first beach is always the same and shows the two buttons and the shells one by one: a low wall to jump, a cork and its
 * pool, a wheel and its dunes, a bell and its walls. Then it is drawn: before each section lies the shell it is made for, or
 * the one of the section after it, or both. */
static void generate(world *w)
{
    int d = w->nse;
    if (d == 0) {
        for (int k = 0; k < 4; k++) put_pearl(w, 190 + k * 20, 8);
        level(w, 340);
        section *s = &w->se[w->nse++ % SECS];
        s->kind = SE_WALLS, s->x0 = gen_x(w);
        put(w, TH_WALL, gen_x(w), BASE_Y, 24, 32, 0);    /* it only stops the crab: nobody ends here */
        arc(w, gen_x(w) + 12, 5, 16, 40, 24);
        level(w, 130);
        s->x1 = gen_x(w);
        return;
    }
    if (d <= 3) {
        static const int first[4] = {0, SE_POOL, SE_DUNES, SE_WALLS};
        offer(w, fit[first[d]]);
        level(w, 60);
        section_of(w, first[d], 0);
        level(w, 40);
        w->last_kind = first[d];
        return;
    }
    if (!w->next_kind) w->next_kind = draw_kind(w);
    int kind = w->next_kind, r = rs_rng_range(&w->rng, 100);
    w->next_kind = draw_kind(w);
    int a = fit[kind], b = fit[w->next_kind];
    if (!a) a = b;                                      /* the boardwalk is for a bare crab: the next one's shell */
    if (!b) b = a;
    if (!a) a = b = SH_CORK;
    level(w, 24);
    if (r < 35) offer(w, a);
    else if (r < 60) offer(w, b);
    else if (r < 85) { offer(w, a); if (b != a) offer(w, b); }
    else offer(w, 1 + rs_rng_range(&w->rng, 3));
    level(w, imax(64 - d * 2, 32));
    section_of(w, kind, d - 3);
}

const section *world_section(const world *w, int ahead)
{
    int x = (int)(w->c.x >> 8);
    for (int i = imax(w->nse - SECS, 0); i < w->nse; i++)
        if (w->se[i % SECS].x1 > x && !ahead--) return &w->se[i % SECS];
    return NULL;
}

int tide_gap(const world *w) { return (int)((w->c.x - w->tide) >> 8); }

/* ---- the crab ---------------------------------------------------------------------------------------------------------------- */
static void add_pop(world *w, int n, int x, int y)
{
    int k = 0;
    for (int i = 1; i < POPS; i++) if (w->pops[i].t > w->pops[k].t) k = i;
    w->pops[k].n = n, w->pops[k].x = x, w->pops[k].y = y, w->pops[k].t = 0;
}

static void smash(world *w, thing *t)
{
    t->dead = 1;
    w->bonus += SMASH_PTS;
    w->smashed++;
    w->events |= EV_SMASH;
    w->ev_x = thing_x(t);
    add_pop(w, SMASH_PTS, thing_x(t) + (t->kind == TH_WALL ? t->w / 2 : 0), t->y - t->h - 8);
}

static void finish(world *w, int washed)
{
    w->over_t = 1;
    w->washed = washed;
    w->c.hit_t = 0;
    w->c.lost = SH_NONE;                                /* (no shell broke this time: it had none on) */
    w->c.vy = washed ? 0 : -900;
    w->events |= EV_OVER;
}

/* whatever hits the crab takes the shell off its back; without one it is the end */
static void hit(world *w)
{
    crab *c = &w->c;
    if (!c->worn) { finish(w, 0); return; }
    c->lost = c->worn;
    c->worn = SH_NONE;
    c->hit_t = 0;
    c->safe = SAFE_T;
    c->vx = c->vx / 2;
    c->vy = -700;
    c->air = 1, c->jumped = 0, c->climb = 0;
    w->broken++;
    w->events |= EV_BREAK;
}

/* the ground under a crab with its feet at y (Q8): the sand, or the top of a wall or a boardwalk */
static int32_t ground(const world *w, int32_t x, int32_t y)
{
    int32_t g = BASE_Y * Q8_ONE - sand_q8(w, x);
    int px = (int)(x >> 8);
    for (int i = 0; i < THINGS; i++) {
        const thing *t = &w->th[i];
        if ((t->kind != TH_WALL && t->kind != TH_PLANK) || t->dead) continue;
        int32_t top = (t->y - t->h) * Q8_ONE;
        if (px > t->x - HALF_W && px < t->x + t->w + HALF_W && y <= top + 5 * Q8_ONE && top < g) g = top;
    }
    return g;
}

/* the wall or the boardwalk that stops a crab at x going right, or NULL */
static thing *blocker(world *w, int32_t x, int32_t y, int worn)
{
    int front = (int)(x >> 8) + HALF_W;
    for (int i = 0; i < THINGS; i++) {
        thing *t = &w->th[i];
        if ((t->kind != TH_WALL && t->kind != TH_PLANK) || t->dead) continue;
        if (t->kind == TH_PLANK && !worn) continue;       /* a bare crab fits under it */
        if (front >= t->x && front < t->x + 16 && y > (t->y - t->h + 5) * Q8_ONE) return t;
    }
    return NULL;
}

static void dong(world *w, int fall)
{
    crab *c = &w->c;
    int x = (int)(c->x >> 8), y = (int)(c->y >> 8), r = DONG_R + fall / DONG_DIV;
    c->dong_t = 0;
    w->events |= EV_DONG;
    for (int i = 0; i < THINGS; i++) {
        thing *t = &w->th[i];
        if (t->kind < TH_URCHIN || t->kind == TH_PLANK || t->dead) continue;
        int tx = thing_x(t) + (t->kind == TH_WALL ? t->w / 2 : 0);
        if (iabs(tx - x) <= r + t->w / 2 && iabs(t->y - y) < 60) smash(w, t);
    }
}

static void swap(world *w)
{
    crab *c = &w->c;
    if (c->swap_t < SWAP_WAIT || (!c->worn && !c->claw)) return;
    int s = c->worn;
    c->worn = c->claw, c->claw = s;
    c->swap_t = 0;
    w->swaps++;
    w->events |= EV_SWAP;
}

static void move_crab(world *w, int press)
{
    crab *c = &w->c;
    int s = c->worn, px = (int)(c->x >> 8), wet = is_water(w, px) && c->y > WATER_Y * Q8_ONE;
    if (wet && !c->wet && c->vy > 300) w->events |= EV_SPLASH;
    c->wet = wet;

    /* along the beach: it never stops of its own will */
    int c8 = floor8(px), sl = w->h[(c8 + 1) & (COLS - 1)] - w->h[c8 & (COLS - 1)];      /* > 0: uphill */
    int32_t want = wet ? WET[s] : RUN[s];
    if (s == SH_WHEEL && !wet) {
        if (!c->air && !c->climb) {
            c->vx -= sl * WHEEL_SLOPE;
            c->vx += (want - c->vx) / WHEEL_DRAG + (c->vx < want ? 5 : 0);
        }
        if (c->vx < WHEEL_MIN) c->vx = WHEEL_MIN;
        if (c->vx > WHEEL_MAX) c->vx = WHEEL_MAX;
    } else {
        if (!c->air && !wet) want -= sl > 0 ? want * sl / 14 : want * sl / 40;
        int acc = c->air && !wet ? RUN_ACC / 3 : RUN_ACC;
        if (c->vx < want) c->vx = imin(c->vx + acc, want);
        else c->vx = imax(c->vx - acc / 2, want);
    }

    /* the button */
    int floats = wet && LIFT[s] && (c->y >> 8) - WATER_Y < 18, can = c->air <= COYOTE && !c->jumped;
    if (press) c->buffer = BUFFER;
    if (c->buffer && (can || floats || c->climb)) {
        c->vy = c->climb ? -WALL_JUMP : -JUMP[s];
        c->air = imax(c->air, 1), c->jumped = 1, c->buffer = 0, c->climb = 0;
        w->events |= EV_JUMP;
    } else if (c->buffer) c->buffer--;

    /* what stands in its way */
    int32_t nx = c->x + c->vx;
    thing *t = blocker(w, nx, c->y, s);
    if (t && t->kind == TH_WALL && (s == SH_BELL || (s == SH_WHEEL && c->vx >= SMASH_V))) {
        smash(w, t);
        if (s == SH_BELL) c->dong_t = 0, w->events |= EV_DONG;
        t = NULL;
    }
    if (t) {
        nx = c->x;                                      /* it climbs: slow, but nothing ever stops it for good */
        c->vx = s == SH_WHEEL ? WHEEL_MIN : 0;
        if (!c->climb && c->vy > -CLIMB_V) c->climb = 1, w->events |= EV_CLIMB;
        if (c->climb) c->vy = -CLIMB_V, c->air = 1, c->jumped = 0;
    } else if (c->climb) {
        c->climb = 0;
        c->vx = RUN[s] / 2;
        c->vy = -200;
    }
    c->roll += (int)(nx - c->x) + (c->climb ? CLIMB_V : 0);
    c->x = nx;

    /* up and down */
    int32_t g = ground(w, c->x, c->y);
    c->glide = 0;
    if (!c->air) {
        int32_t v = g - c->y;
        if (wet && LIFT[s] && g > (WATER_Y + 8) * Q8_ONE) c->air = 1, c->jumped = 1, c->vy = 0;
        else if ((s == SH_WHEEL && c->vy < -160 && c->vy + GRAV[s] < v - 40) || v > 6 * Q8_ONE) c->air = 1, c->jumped = 0;   /* over a crest */
        else { c->vy = v; c->y = g; }
    } else if (!c->climb) {
        if (wet) {
            if (LIFT[s]) {
                int depth = (int)((c->y >> 8) - WATER_Y);
                c->vy += 60 - depth * LIFT[s];
                c->vy -= c->vy / 14;
            } else {
                c->vy += 36;
                if (c->vy > 420) c->vy -= (c->vy - 420) / 4 + 1;
            }
        } else {
            c->vy += s == SH_BELL && c->vy > 0 ? GRAV[s] + 50 : GRAV[s];
            if (c->vy < 0 && c->jumped && !c->held && s != SH_BELL) c->vy += CUT_GRAV;
            if (s == SH_CORK && c->held && c->vy > GLIDE_V) c->vy = GLIDE_V, c->glide = 1;
            int cap = s == SH_BELL ? BELL_FALL_V : FALL_V;
            if (c->vy > cap) c->vy = cap;
        }
        c->air++;
    }
    if (c->air) {
        c->y += c->vy;
        g = ground(w, c->x, c->y - (c->vy > 0 ? c->vy : 0));
        if (c->y >= g && c->vy >= (c->climb ? 1 << 20 : 0)) {
            int fall = (int)c->vy, jumped = c->jumped;
            c->y = g;
            if (fall > 260) c->land_t = 0, w->events |= EV_LAND;
            c->air = 0, c->jumped = 0;
            c->vy = 0;
            if (s == SH_BELL && !wet && (jumped || fall > 700)) dong(w, fall);
        } else if (c->y > BASE_Y * Q8_ONE - sand_q8(w, c->x)) {
            c->y = BASE_Y * Q8_ONE - sand_q8(w, c->x);          /* a slope steeper than its jump */
            if (c->vy > 0) c->air = 0, c->jumped = 0;
        }
    }
}

static void meet_things(world *w)
{
    crab *c = &w->c;
    int x = (int)(c->x >> 8), y = (int)(c->y >> 8), top = y - TALL[c->worn];
    for (int i = 0; i < THINGS && !w->over_t; i++) {
        thing *t = &w->th[i];
        if (!t->kind) continue;
        if (t->dead) { t->dead++; continue; }
        if (t->kind == TH_GULL) {
            if (t->t || t->x - x < GULL_SEES) {
                if (!t->t) w->events |= EV_GULL, w->ev_x = t->x;
                t->t++;
            }
        }
        int tx = thing_x(t), near = iabs(tx - x);
        if (near > 40) continue;
        switch (t->kind) {
        case TH_SHELL:                                  /* the claw takes what it passes: jump over it to leave it. Never two */
            if (near < 12 && y > t->y - 14 && t->v != c->worn && t->v != c->claw) {      /* of a kind: two bells are a trap */
                c->claw = t->v;
                t->dead = 1;
                w->events |= EV_PICK;
            }
            break;
        case TH_URCHIN: case TH_JELLY: case TH_GULL: {
            int a = t->kind == TH_GULL ? t->y - 5 : t->y - t->h, b = t->kind == TH_GULL ? t->y + 5 : t->y;
            if (near >= t->w / 2 + 5 || y <= a || top >= b) break;
            if (c->worn == SH_BELL) { smash(w, t); c->dong_t = 0; w->events |= EV_DONG; }
            else if (!c->safe) { c->hit_x = tx, c->hit_y = (a + b) / 2; hit(w); }
            break;
        }
        default: break;
        }
    }
}

int pearl_worth(const world *w, int x)
{
    int s = w->c.worn;
    for (int i = 0; i < SECS && (s == SH_CORK || s == SH_WHEEL); i++) {
        const section *e = &w->se[i];
        if (e->kind == (s == SH_CORK ? SE_POOL : SE_DUNES) && x >= e->x0 && x < e->x1) return PEARL_FIT;
    }
    return s ? 1 : PEARL_BARE;
}

static void take_pearls(world *w)
{
    int x = (int)(w->c.x >> 8), y = (int)(w->c.y >> 8);
    if (++w->run_t > 50) w->run_p = 0;
    for (int i = 0; i < PEARLS; i++) {
        pearl *p = &w->pe[i];
        if (p->x < 0) continue;
        if (p->got) { p->got++; continue; }
        if (iabs(p->x - x) > 14 || p->y < y - 28 || p->y > y + 5) continue;
        int n = pearl_worth(w, p->x);
        p->got = 1;
        w->bonus += n;
        w->pearls++;
        w->run_p++, w->run_t = 0;
        w->events |= EV_PEARL;
        if (n > 1) add_pop(w, n, p->x, p->y - 10);
    }
}

int tide_speed(const world *w)
{
    int t = w->t;
    static const int16_t k[][2] = TIDE_TABLE;
    int n = (int)(sizeof k / sizeof k[0]);
    for (int i = 1; i < n; i++)
        if (t < k[i][0] * SEC) return k[i - 1][1] + (k[i][1] - k[i - 1][1]) * (t - k[i - 1][0] * SEC) / ((k[i][0] - k[i - 1][0]) * SEC);
    return k[n - 1][1];
}

static void move_tide(world *w)
{
    crab *c = &w->c;
    w->tide += tide_speed(w);
    if (w->tide < c->x - TIDE_MAX * Q8_ONE) w->tide = c->x - TIDE_MAX * Q8_ONE;
    if (w->tide < c->x - 10 * Q8_ONE || w->over_t) return;
    c->hit_y = 0;
    if (!c->worn) { finish(w, 1); return; }             /* it takes the shell, whichever, and throws the crab ahead */
    hit(w);
    c->vx = TIDE_THROW, c->vy = -1100;
    w->tide = c->x - TIDE_BACK * Q8_ONE;
    w->events |= EV_TIDE;
}

void world_step(world *w, input in)
{
    crab *c = &w->c;
    w->events = 0;
    w->t++;
    for (int i = 0; i < POPS; i++) if (w->pops[i].t < 1000) w->pops[i].t++;
    int *clocks[5] = {&c->swap_t, &c->hit_t, &c->land_t, &c->dong_t, NULL};
    for (int i = 0; clocks[i]; i++) if (*clocks[i] < 1000) (*clocks[i])++;
    if (w->over_t) {                                    /* the end: a tumble, or the tide takes it out to sea */
        w->over_t++;
        if (w->washed) w->tide += w->over_t < 40 ? 500 : -160;
        else {                                          /* thrown back, off what hit it: that stays to be seen */
            if (w->over_t < 24) c->x -= (24 - w->over_t) * 28;
            int32_t g = BASE_Y * Q8_ONE - sand_q8(w, c->x);
            c->vy += 70, c->y += c->vy;
            if (c->y > g) c->y = g, c->vy = c->vy > 400 ? -c->vy / 3 : 0;
        }
        return;
    }
    if (in.swap == 1) swap(w);
    int press = in.jump && !c->held;
    c->held = in.jump;
    if (c->safe) c->safe--;
    move_crab(w, press);
    meet_things(w);
    if (!w->over_t) take_pearls(w);
    if (!w->over_t) move_tide(w);
    while (gen_x(w) < (int)(c->x >> 8) + LEAD) generate(w);
    w->score = ((int)(c->x >> 8) - 100) / METRE + w->bonus;
}

void world_init(world *w, uint32_t seed)
{
    memset(w, 0, sizeof *w);
    w->seed = seed;
    rs_rng_seed(&w->rng, seed ? seed : 1);
    for (int i = 0; i < PEARLS; i++) w->pe[i].x = -1;
    for (int i = 0; i < POPS; i++) w->pops[i].t = 1000;
    crab *c = &w->c;
    c->x = 100 * Q8_ONE, c->y = BASE_Y * Q8_ONE;
    c->vx = RUN[SH_NONE] / 2;
    c->swap_t = c->hit_t = c->land_t = c->dong_t = 1000;
    w->tide = c->x - 320 * Q8_ONE;
    while (gen_x(w) < LEAD) generate(w);
}
