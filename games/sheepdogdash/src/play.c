/*
 * Sheepdog Dash: the rules (no drawing, no sound): the flock, the dogs, the fields, the fox and the tractor.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/sheepdogdash/LICENSE.
 *
 * Integer maths only (Q8 px). A field's origin is its top-left corner inside the fence; what is beyond the gate has a
 * negative y; the next field is world_pitch() lines higher.
 *
 * The flock (DESIGN.md "The flock"). Every sheep does the same few things each frame, none of them random:
 *   - it is AFRAID of a dog that is near, more of one that runs; it catches the fear of a sheep that touches it;
 *   - afraid, it runs away from the dog, half its own way, half the way of the sheep around it, and stays with them;
 *   - calm, it stands and grazes, and after a while walks back to the others;
 *   - it slides along fences and round obstacles; cornered, it slips past the dog; driven near the gate, it sees it.
 */
#include "game.h"
#include <string.h>

/* ---- maths --------------------------------------------------------------------------------------------------------- */
int isqrt32(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
        b >>= 2;
    }
    return (int)r;
}
typedef struct vec { int32_t x, y; } vec;
static int iabs(int v) { return v < 0 ? -v : v; }
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int vlen(int32_t x, int32_t y) { return isqrt32((uint32_t)(x * x) + (uint32_t)(y * y)); }     /* |x|, |y| < 32768 */
/* (x, y) with the length len (Q8 at most 1024) */
static vec toward(int32_t x, int32_t y, int len)
{
    int l = vlen(x, y);
    vec v = {0, 0};
    if (l) v.x = x * len / l, v.y = y * len / l;
    return v;
}
static int px(int32_t q) { return q >> 8; }

int world_pitch(const world *w) { return w->h + FENCE_H; }
int world_score(const world *w)
{
    int n = 0;
    for (int p = 0; p < w->players; p++) n += w->d[p].score;
    return n;
}
void flock_centre(const world *w, int *x, int *y)
{
    int n = 0, sx = 0, sy = 0;
    for (int i = 0; i < MAX_SHEEP; i++)
        if (w->s[i].state == SS_FIELD) sx += px(w->s[i].x), sy += px(w->s[i].y), n++;
    *x = n ? sx / n : w->w / 2;
    *y = n ? sy / n : w->h / 2;
}

/* ---- the fields ------------------------------------------------------------------------------------------------------ */
/* free for something of half size (rx, ry)? `gap` px from the other obstacles, clear of the road */
static int place_free(const world *w, const field *f, int x, int y, int rx, int ry, int gap)
{
    (void)w;
    for (int i = 0; i < f->obs; i++) {
        const obstacle *o = &f->ob[i];
        if (iabs(x - o->x) < rx + o->rx + gap && iabs(y - o->y) < ry + o->ry + gap) return 0;
    }
    if (f->road && iabs(y - f->road) < ROAD_H / 2 + ry + 14) return 0;
    if (iabs(x - f->gate_x) < rx + f->gate_half && y - ry < 46) return 0;       /* the gate's mouth */
    return 1;
}
static void add_obs(world *w, field *f, int kind, int rx, int ry, int gap)
{
    int top = 30 + ry, bottom = w->h - (w->tall ? 150 : 98), side = rx + SHEEP_M + 16;
    if (kind == OB_POND) top = 48 + ry, side = rx + SHEEP_M + 24;
    if (bottom < top) bottom = top;
    for (int k = 0; k < 24 && f->obs < MAX_OBS; k++) {
        int x = side + rs_rng_range(&w->rng, w->w - 2 * side + 1), y = top + rs_rng_range(&w->rng, bottom - top + 1);
        if (kind == OB_POND) x = (x & ~7) + 4, y = (y & ~7) + 4;      /* (its picture is made of tiles) */
        if (!place_free(w, f, x, y, rx, ry, gap)) continue;
        f->ob[f->obs++] = (obstacle){kind, x, y, rx, ry};
        return;
    }
}

enum { FT_POND = 1, FT_ROAD = 2, FT_FOX = 4, FT_BLACK = 8, FT_STRAY = 16, FT_BALE = 32, FT_BUSH = 64 };
static void field_make(world *w, field *f, int n, const field *before)
{
    static const uint8_t half[8] = GATE_HALF, tpl[4] = TIME_PLAYERS;
    /* one new thing at a time, then two or three of them together */
    static const uint8_t first[8] = {0, FT_STRAY | FT_BALE, FT_STRAY | FT_POND, FT_STRAY | FT_ROAD, FT_BLACK | FT_BALE | FT_BUSH,
                                     FT_STRAY | FT_FOX | FT_BUSH, FT_BLACK | FT_POND | FT_BALE, FT_STRAY | FT_ROAD | FT_FOX};
    memset(f, 0, sizeof *f);
    f->n = n;
    int what = n < 8 ? first[n] : 0, k = n < 8 ? n : 7, more = n < 12 ? 2 : 3;
    if (n >= 8) {
        for (int g = 0; g < 16 && more; g++) {
            int bit = 1 << rs_rng_range(&w->rng, 4);
            if (what & bit) continue;
            what |= bit;
            more--;
        }
        if (!(what & FT_BLACK)) what |= FT_STRAY;
        what |= rs_rng_range(&w->rng, 2) ? FT_BALE : FT_BUSH;
    }
    f->gate_half = half[k];
    int span = (w->w - 104) / 8;                        /* the gate: 8-px steps, clear of the corners */
    int left = 52 + 4 - f->gate_half / 2 + rs_rng_range(&w->rng, span + 1) * 8;
    f->gate_x = n ? ((left - f->gate_half) & ~7) + f->gate_half : w->w / 2;
    if (f->gate_x - f->gate_half < 24) f->gate_x = 24 + f->gate_half;
    if (f->gate_x + f->gate_half > w->w - 24) f->gate_x = ((w->w - 24 - 2 * f->gate_half) & ~7) + f->gate_half;
    f->enter_x = before ? before->gate_x : w->w / 2;
    f->enter_half = before ? before->gate_half : half[0];
    f->foxes = (what & FT_FOX) != 0;
    if (what & FT_ROAD) f->road = w->tall ? 88 + rs_rng_range(&w->rng, 14) * 8 : 72;
    if ((what & FT_POND) && !(f->road && !w->tall)) add_obs(w, f, OB_POND, 38, 22, 34);
    if (what & FT_BALE) add_obs(w, f, OB_BALE, 14, 9, 34);
    if (what & FT_BUSH) add_obs(w, f, OB_BUSH, 14, 9, 34);
    if (w->tall && n > 1 && (what & (FT_BALE | FT_BUSH))) add_obs(w, f, n & 1 ? OB_BALE : OB_BUSH, 14, 9, 34);
    if (what & (FT_STRAY | FT_BLACK)) {                 /* the stray: away from the gate, off the flock's way */
        f->stray = what & FT_BLACK ? 2 : 1;
        for (int g = 0; g < 40; g++) {
            int far = f->gate_x < w->w / 2, x = 34 + rs_rng_range(&w->rng, w->w / 2 - 40), y;
            y = 36 + rs_rng_range(&w->rng, w->h / 2 - 36);
            f->stray_x = far ? w->w - x : x;
            f->stray_y = y;
            if (iabs(f->stray_x - f->gate_x) > 60 && place_free(w, f, f->stray_x, y, 8, 8, 14)) break;
        }
    }
    f->time = (w->tall ? TIME_TALL : TIME_WIDE) * SEC * tpl[w->players - 1] / 100;
    for (int i = 0; i < n && f->time > SEC; i++) f->time = f->time * (w->tall ? FALL_TALL : FALL_WIDE) / 100;
}

/* ---- sheep: placing them ----------------------------------------------------------------------------------------------- */
/* sheep k of n's place at the start of a field: a bunch above the dogs, in front of the gate behind */
static void start_place(const world *w, int k, int n, int *x, int *y)
{
    int cols = n <= 6 ? 3 : n <= 12 ? 4 : 5, row = k / cols, col = k % cols, in_row = n - row * cols;
    if (in_row > cols) in_row = cols;
    int cx = clampi(w->f.enter_x, 62, w->w - 62);
    *x = cx + (2 * col - in_row + 1) * 9 + (row & 1 ? 4 : -2);
    *y = w->h - (w->tall ? 78 : 52) - row * 14 + (col & 1) * 5;
}
static void dog_place(const world *w, int p, int *x, int *y)
{
    int cx = clampi(w->f.enter_x, 62, w->w - 62);
    *x = cx + (w->players > 1 ? (2 * p - w->players + 1) * 14 : 0);
    *y = w->h - 14;
}
static int sheep_add(world *w, int black, int stray)
{
    for (int i = 0; i < MAX_SHEEP; i++) {
        sheep *s = &w->s[i];
        if (s->state != SS_OFF) continue;
        memset(s, 0, sizeof *s);
        s->state = SS_FIELD;
        s->black = black;
        s->stray = stray;
        s->mind = (i * 7 + 3) & 15;
        s->calm = 200;
        s->face = i & 1;
        s->dog = -1;
        return i;
    }
    return -1;
}

/* the field becomes the one to play: its bell, its stray, its fox and tractor */
static void field_open(world *w)
{
    int max = FLOCK_MAX + 2 * (w->players - 1);
    if (max > MAX_SHEEP) max = MAX_SHEEP;
    w->time = w->f.time;
    w->in = w->out = w->gone = 0;
    for (int i = 0; i < MAX_SHEEP; i++) w->in += w->s[i].state == SS_FIELD;
    if (w->f.stray && w->in < max) {
        int i = sheep_add(w, w->f.stray == 2, 1);
        if (i >= 0) {
            w->s[i].x = Q8(w->f.stray_x), w->s[i].y = Q8(w->f.stray_y);
            w->in++;
            w->events |= EV_STRAY;
        }
    } else {
        w->f.stray = 0;
    }
    w->chain = 0;
    w->chain_t = w->gate_t = 1000;
    memset(&w->fx, 0, sizeof w->fx);
    memset(&w->ct, 0, sizeof w->ct);
    w->fx.wait = FOX_FIRST;
    w->ct.wait = 2 * SEC;
    w->ct.dir = rs_rng_range(&w->rng, 2) ? 1 : -1;
}

static void run_start(world *w, int n, int flock)
{
    field_make(w, &w->f, n, NULL);
    field_make(w, &w->next, n + 1, &w->f);
    memset(w->s, 0, sizeof w->s);
    for (int k = 0; k < flock; k++) {
        int x, y, i = sheep_add(w, 0, 0);
        start_place(w, k, flock, &x, &y);
        w->s[i].x = Q8(x), w->s[i].y = Q8(y);
    }
    for (int p = 0; p < w->players; p++) {
        int x, y;
        dog_place(w, p, &x, &y);
        w->d[p] = (dog){.on = 1, .x = Q8(x), .y = Q8(y), .face = 2, .bark_t = 1000};
    }
    w->phase = PH_PLAY;
    w->pt = 0;
    field_open(w);
}

void world_init(world *w, int players, uint32_t seed, int tall)
{
    memset(w, 0, sizeof *w);
    w->players = clampi(players, 1, MAX_PLAYERS);
    w->tall = tall != 0;
    w->w = tall ? FIELD_W_TALL : FIELD_W_WIDE;
    w->h = tall ? FIELD_H_TALL : FIELD_H_WIDE;
    w->seed = seed;
    rs_rng_seed(&w->rng, seed);
    w->pop.t = 1000;
    run_start(w, 0, FLOCK_START + 2 * (w->players - 1));
}

void world_skip(world *w, int n)
{
    if (n <= 0) return;
    int flock = FLOCK_START + 2 * (w->players - 1) + n;
    run_start(w, n, flock > FLOCK_MAX ? FLOCK_MAX : flock);
}

/* ---- the ground: fences, round corners, obstacles ------------------------------------------------------------------------- */
static int in_mouth(const world *w, int x, int slack) { return iabs(x - w->f.gate_x) < w->f.gate_half + slack; }

/* The way out of what a body at (x, y) touches or is about to: the unit normal (Q8) of the nearest border within
 * `near` px, and how deep it is past it (px; <= 0: only near). m: the px it keeps from the fence; r: its round
 * corners; body: added to the obstacles. Returns 0 when nothing is near. k: which border (0.. until it returns 0). */
static int border(const world *w, int k, int x, int y, int m, int r, int body, int near, vec *n, int *deep)
{
    const field *f = &w->f;
    if (k < 4) {
        int d = k == 0 ? m - x : k == 1 ? x - (w->w - m) : k == 2 ? m - y : y - (w->h - m);
        if (k == 2 && in_mouth(w, x, -4)) return 0;
        if (d < -near) return 0;
        n->x = k == 0 ? 256 : k == 1 ? -256 : 0;
        n->y = k == 2 ? 256 : k == 3 ? -256 : 0;
        *deep = d;
        return 1;
    }
    if (k == 4) {                                       /* the round corner the body is in */
        if (!r || (y < m + r && in_mouth(w, x, 6))) return 0;
        int cx = x < m + r ? m + r : x > w->w - m - r ? w->w - m - r : x;
        int cy = y < m + r ? m + r : y > w->h - m - r ? w->h - m - r : y;
        if (cx == x || cy == y) return 0;
        int d = vlen(x - cx, y - cy);
        if (d < r - near) return 0;
        *n = toward(cx - x, cy - y, 256);
        *deep = d - r;
        return 1;
    }
    const obstacle *o = &f->ob[k - 5];
    int rx = o->rx + body, ry = o->ry + body, dx = x - o->x, dy = y - o->y;
    if (iabs(dx) > rx + near || iabs(dy) > ry + near) return 0;
    int e = vlen(dx * 256 / rx, dy * 256 / ry);         /* 256: on its edge */
    int d = (256 - e) * (rx < ry ? rx : ry) / 256;
    if (d < -near) return 0;
    *n = toward(dx * 1024 / (rx * rx / 8 + 1), dy * 1024 / (ry * ry / 8 + 1), 256);
    if (!n->x && !n->y) n->y = -256;
    *deep = d;
    return 1;
}
#define BORDERS(w) (5 + (w)->f.obs)

/* a body's hard limits: out of whatever it is in */
static void keep_in(const world *w, int32_t *x, int32_t *y, int m, int r, int body)
{
    for (int k = 0; k < BORDERS(w); k++) {
        vec n;
        int deep;
        if (border(w, k, px(*x), px(*y), m, r, body, 0, &n, &deep) && deep > 0) *x += n.x * deep, *y += n.y * deep;
    }
}

/* ---- a sheep ------------------------------------------------------------------------------------------------------------------ */
typedef struct mind { int32_t vx, vy, fear; } mind;

/* what sheep i wants to do next: only reads the others */
static mind sheep_think(world *w, int i)
{
    sheep *s = &w->s[i];
    const field *f = &w->f;
    int own = s->black && s->stray;                     /* the black sheep goes its own way, until it is through a gate */
    int sx = px(s->x), sy = px(s->y), top = 0, near_dog = 1000, scare = 0, dogx = 0, dogy = 0;
    int wild = f->n < WILD_MAX ? f->n : WILD_MAX;       /* the fields far away: a flock that knows the dogs less */
    vec away = {0, 0}, want = {0, 0}, apart = {0, 0};
    s->seen = 0;
    /* 1. the dogs */
    for (int p = 0; p < w->players; p++) {
        const dog *d = &w->d[p];
        int dx = sx - px(d->x), dy = sy - px(d->y);
        if (!d->on || d->dizzy || iabs(dx) > SEE_R || iabs(dy) > SEE_R) continue;
        int dist = vlen(dx, dy), r = FEAR_R_STILL + (FEAR_R_RUN - FEAR_R_STILL) * vlen(d->vx, d->vy) / DOG_V;
        r = (r + wild / 2) * (s->black ? 78 : 93 + s->mind) / 100;
        if (dist < SEE_R) s->seen = 1;
        if (dist < near_dog) near_dog = dist, dogx = px(d->x), dogy = px(d->y);
        if (dist >= r) continue;
        int k = (r - dist) * 256 / r;
        vec a = toward(dx, dy, 64 + k * 3 / 4);
        if (!dx && !dy) a.y = -256;
        away.x += a.x, away.y += a.y;
        if (k > top) { top = k; s->dog = p; }
    }
    if (top) scare = 76 + top * 5 / 4 > 256 ? 256 : 76 + top * 5 / 4;
    /* 2. the sheep around: their middle, their way, their fear */
    int n = 0, cx = 0, cy = 0, vx = 0, vy = 0, mate = 1 << 20, matex = 0, matey = 0, lead = -1;
    for (int j = 0; j < MAX_SHEEP; j++) {
        const sheep *o = &w->s[j];
        if (j == i || o->state != SS_FIELD) continue;
        int dx = px(o->x) - sx, dy = px(o->y) - sy;
        if (iabs(dx) > 170 || iabs(dy) > 170) continue;
        int d2 = dx * dx + dy * dy;
        if (d2 < SEP_R * SEP_R) {                       /* too close: a soft push apart */
            int l = isqrt32((uint32_t)d2), push = (SEP_R - l) * 26;
            vec a = l ? toward(-dx, -dy, push) : (vec){i < j ? -push : push, 0};
            apart.x += a.x, apart.y += a.y;
        }
        if (o->stray && (o->black || o->fear < 40)) continue;
        if (d2 < mate) mate = d2, matex = px(o->x), matey = px(o->y);
        if (d2 >= FLOCK_R * FLOCK_R) continue;
        n++, cx += px(o->x), cy += px(o->y), vx += o->vx, vy += o->vy;
        int catches = o->fear * 7 / 8 - 26;
        if (d2 < 26 * 26 && catches > scare && !own) { scare = catches; if (lead < 0 || catches > 60) lead = o->dog; }
    }
    if (!top && lead >= 0) s->dog = lead;
    if (s->stray && !own && mate < JOIN_R * JOIN_R) s->stray = 0, s->joined = JOIN_T;       /* found */
    if (s->joined) s->joined--;
    if (n) cx /= n, cy /= n;
    /* the gate: a driven sheep near it sees it; the calm ones follow the one that has just gone */
    int gx = f->gate_x - sx, gy = -4 - sy, gate = w->phase == PH_PLAY ? vlen(gx, gy) : 1000;
    int dog_first = near_dog < 1000 && vlen(f->gate_x - dogx, -4 - dogy) < gate;     /* a dog in the way */
    if (w->gate_t < 50 && gate < GATE_FOLLOW && !dog_first && scare < 120 && !own) scare = 120;
    /* 3. grazing: it looks up, makes up its mind, then goes */
    if (scare && !s->bolt && s->calm > 40 && s->fear < 12 && scare < 215 && s->look < LOOK_T + s->mind * LOOK_MORE / 15) {
        s->look++;
        scare = 0;
    } else if (!scare && s->look) {
        s->look--;
    }
    mind m;
    m.fear = s->bolt ? 256 : scare > s->fear ? s->fear + (scare - s->fear) / 5 + 1 : s->fear - (s->fear - scare) / 22 - 1;
    if (m.fear < 0) m.fear = 0;
    if (m.fear > 256) m.fear = 256;
    int speed = 0;
    if (s->bolt) {
        want.x = s->bx, want.y = s->by;
        speed = SHEEP_BOLT;
    } else if (m.fear > 24) {
        speed = SHEEP_WALK + (SHEEP_RUN - SHEEP_WALK) * m.fear / 256;
        speed = speed * (97 + s->mind / 2) / 100;
        if (top) {
            vec a = toward(away.x, away.y, 256);
            if (own) {                                  /* always off to the same side */
                int side = s->mind & 1 ? 150 : -150;
                want.x += a.x - a.y * side / 256, want.y += a.y + a.x * side / 256;
            } else {
                want.x += a.x, want.y += a.y;
            }
        }
        if (n && !own) {
            if (top) {                                  /* the way the flock goes from here: together, not each its own */
                vec a = toward(cx - dogx, cy - dogy, 170 - wild * 5);
                want.x += a.x, want.y += a.y;
            }
            int far = vlen(cx - sx, cy - sy);
            vec c = toward(cx - sx, cy - sy, (far > 40 ? 170 : far * 17 / 4) - (far > 40 ? wild * 5 : 0));
            vec a = toward(vx / n, vy / n, vlen(vx / n, vy / n) > 40 ? 150 : 0);
            want.x += c.x + a.x, want.y += c.y + a.y;
        }
    }
    if (speed && s->scatter == 0 && gate < GATE_R && !dog_first) {
        vec a = toward(gx, gy, 200 + 420 * (GATE_R - gate) / GATE_R);
        want.x += a.x, want.y += a.y;
    }
    if (!speed && s->calm > 110 && !s->stray && mate < 170 * 170 && mate > 30 * 30) {
        want.x = matex - sx, want.y = matey - sy;       /* home to the others, at a walk */
        speed = SHEEP_HOME;
    }
    vec v = toward(want.x, want.y, speed);
    /* 4. fences and obstacles: what goes into them goes along them */
    if (speed)
        for (int k = 0; k < BORDERS(w); k++) {
            vec b;
            int deep;
            if (!border(w, k, sx, sy, SHEEP_M, CORNER_R, 7, 9, &b, &deep)) continue;
            int in = -(v.x * b.x + v.y * b.y) / 256;
            if (in <= 0) continue;
            int tx = -b.y, ty = b.x, along = (v.x * tx + v.y * ty) / 256, hint = along * 3 + (s->vx * tx + s->vy * ty) / 256;
            if (k == 2 && iabs(gx) < 110 && !dog_first) hint = gx * tx;             /* along the top fence: to the gate */
            else if (iabs(hint) < 60) {
                hint = near_dog < 1000 ? ((sx - dogx) * tx + (sy - dogy) * ty) / 256 : 0;
                if (iabs(hint) < 3) hint = s->mind & 1 ? 1 : -1;
            }
            int give = in * 7 / 8 * (hint < 0 ? -1 : 1);
            v.x += (in * b.x + give * tx) / 256, v.y += (in * b.y + give * ty) / 256;
        }
    m.vx = v.x + apart.x / 2;
    m.vy = v.y + apart.y / 2;
    return m;
}

static void sheep_through(world *w, sheep *s)
{
    int n;
    w->chain = w->chain_t < CHAIN_T ? w->chain + 1 : 1;
    if (w->chain > CHAIN_MAX) w->chain = CHAIN_MAX;
    n = w->chain + (s->black && s->stray ? BLACK_BONUS : 0);
    w->chain_t = w->gate_t = 0;
    s->state = SS_THROUGH;
    s->slot = w->out++;
    s->stray = s->bolt = s->scatter = s->alert = 0;
    w->in--;
    w->saved++;
    dog *d = &w->d[s->dog >= 0 && s->dog < w->players ? s->dog : 0];
    d->score += n;
    d->sheep++;
    if (w->chain > 1) w->pop.n += n, w->pop.t = 0;      /* one +N for the whole chain: it grows */
    else w->pop = (pop){n, w->f.gate_x, 0};
    w->events |= EV_GATE;
    w->ev_n = n;
    w->ev_x = px(s->x);
}

static void sheep_face(sheep *s, int least)
{
    int ax = iabs(s->vx), ay = iabs(s->vy), to = s->face;
    if (ax + ay < least) { s->face_t = 0; return; }
    if (ax * 2 > ay * 3 || (s->face < 2 && ax * 3 > ay * 2)) to = s->vx < 0;
    else if (ay * 2 > ax * 3 || (s->face > 1 && ay * 3 > ax * 2)) to = s->vy < 0 ? 2 : 3;
    if (to == s->face) s->face_t = 0;
    else if (++s->face_t > 7) s->face = to, s->face_t = 0;     /* it means it: no flicker */
}

/* to a point, at most `most` a frame (Q8), slower as it comes near */
static int walk_to(sheep *s, int x, int y, int most)
{
    int32_t dx = Q8(x) - s->x, dy = Q8(y) - s->y;
    int l = vlen(dx >> 4, dy >> 4) << 4, sp = l / 6 < most ? l / 6 : most;
    vec v = {0, 0};
    if (l > 200) v.x = (dx >> 4) * sp / (l >> 4), v.y = (dy >> 4) * sp / (l >> 4);
    s->vx += (v.x - s->vx) / 3, s->vy += (v.y - s->vy) / 3;
    s->x += s->vx, s->y += s->vy;
    s->step += (iabs(s->vx) + iabs(s->vy)) >> 2;
    sheep_face(s, 90);
    return l <= 400;
}

static void sheep_step_all(world *w)
{
    mind m[MAX_SHEEP];
    for (int i = 0; i < MAX_SHEEP; i++)
        if (w->s[i].state == SS_FIELD) m[i] = sheep_think(w, i);
    for (int i = 0; i < MAX_SHEEP; i++) {
        sheep *s = &w->s[i];
        if (s->alert) s->alert--;
        if (s->state == SS_THROUGH && w->phase != PH_MOVE) {
            int col = s->slot % 5, row = s->slot / 5;
            static const int8_t cols[5] = {0, -1, 1, -2, 2};
            int x = clampi(w->f.gate_x + cols[col] * 17 + (row & 1) * 8, 20, w->w - 20);
            if (px(s->y) > -FENCE_H) x = clampi(x, w->f.gate_x - w->f.gate_half + 8, w->f.gate_x + w->f.gate_half - 8);
            walk_to(s, x, -FENCE_H - (w->tall ? 78 : 52) - row * 13 - (col & 1) * 4, SHEEP_RUN);     /* (off the screen) */
            s->fear = 0, s->calm = 200, s->seen = 0;
            continue;
        }
        if (s->state != SS_FIELD) continue;
        s->fear = m[i].fear;
        s->calm = s->fear > 24 ? 0 : s->calm < 1000 ? s->calm + 1 : 1000;
        s->vx += (m[i].vx - s->vx) / (s->bolt ? 3 : 6);
        s->vy += (m[i].vy - s->vy) / (s->bolt ? 3 : 6);
        if (iabs(s->vx) < 6 && iabs(s->vy) < 6 && !m[i].vx && !m[i].vy) s->vx = s->vy = 0;
        int32_t ox = s->x, oy = s->y;
        s->x += s->vx, s->y += s->vy;
        if (px(s->y) < SHEEP_M && in_mouth(w, px(ox), 0)) {     /* between the posts */
            int32_t a = Q8(w->f.gate_x - w->f.gate_half + 6), b = Q8(w->f.gate_x + w->f.gate_half - 6);
            s->x = s->x < a ? a : s->x > b ? b : s->x;
        }
        keep_in(w, &s->x, &s->y, SHEEP_M, CORNER_R, 6);
        int moved = iabs(s->x - ox) + iabs(s->y - oy);
        s->step += moved >> 2;
        sheep_face(s, 60);
        if (s->bolt && !--s->bolt) s->scatter = 0;
        /* cornered: afraid, going nowhere: it slips past the dog, sideways, toward the middle */
        if (s->fear <= 90 || s->bolt || iabs(s->x - s->px) + iabs(s->y - s->py) > Q8(PINNED_R)) s->pinned = 0, s->px = s->x, s->py = s->y;
        else s->pinned++;
        if (s->pinned > PINNED_T) {
            int p = s->dog >= 0 ? s->dog : 0, dx = px(s->x - w->d[p].x), dy = px(s->y - w->d[p].y);
            vec a = toward(-dy, dx, 230), c = toward(w->w / 2 - px(s->x), w->h / 2 - px(s->y), 150);
            if (a.x * c.x + a.y * c.y < 0) a.x = -a.x, a.y = -a.y;
            vec b = toward(a.x + c.x, a.y + c.y, 256);
            s->bx = b.x, s->by = b.y;
            s->bolt = 26;
            s->scatter = 1;
            s->pinned = 0;
        }
        if (w->phase == PH_PLAY && s->y < Q8(-2)) sheep_through(w, s);
    }
}

/* a bark: the flock runs from it, together; the sheep still nervous from the last one scatter */
static void bark(world *w, int p)
{
    dog *d = &w->d[p];
    int dx = px(d->x), dy = px(d->y), n = 0, cx = 0, cy = 0, panic = 0;
    d->bark_t = 0;
    d->bad_bark = 0;
    w->barks++;
    w->events |= EV_BARK;
    for (int i = 0; i < MAX_SHEEP; i++) {
        const sheep *s = &w->s[i];
        if (s->state == SS_FIELD && vlen(px(s->x) - dx, px(s->y) - dy) < BARK_R) n++, cx += px(s->x), cy += px(s->y);
    }
    if (n) cx /= n, cy /= n;
    for (int i = 0; i < MAX_SHEEP; i++) {
        sheep *s = &w->s[i];
        int x = px(s->x), y = px(s->y);
        if (s->state != SS_FIELD || vlen(x - dx, y - dy) >= BARK_R) continue;
        s->dog = p;
        if (s->alert) {
            static const int16_t ring[8][2] = {{256, 0}, {181, 181}, {0, 256}, {-181, 181}, {-256, 0}, {-181, -181}, {0, -256}, {181, -181}};
            vec a = toward(x - cx, y - cy, 200);
            s->bx = a.x + ring[i & 7][0] / 2, s->by = a.y + ring[i & 7][1] / 2;
            s->bolt = SCATTER_T;
            s->scatter = 1;
            s->alert = ALERT_T / 2;
            panic++;
        } else {
            vec a = toward(x - dx, y - dy, 130), c = toward(cx - dx, cy - dy, 126);
            s->bx = a.x + c.x, s->by = a.y + c.y;
            s->bolt = BARK_T;
            s->scatter = 0;
            s->alert = ALERT_T;
        }
    }
    if (panic > 1) {
        d->bad_bark = 1;
        w->scatters++;
        w->events |= EV_SCATTER;
    }
    if (w->fx.state != FX_OFF && vlen(px(w->fx.x) - dx, px(w->fx.y) - dy) < BARK_R && w->fx.state != FX_FLEE) w->fx.t = -1;
}

/* ---- the dogs ------------------------------------------------------------------------------------------------------------------- */
static int in_pond(const world *w, int x, int y)
{
    for (int i = 0; i < w->f.obs; i++) {
        const obstacle *o = &w->f.ob[i];
        if (o->kind == OB_POND && vlen((x - o->x) * 256 / o->rx, (y - o->y) * 256 / o->ry) < 246) return 1;
    }
    return 0;
}

static void dog_step(world *w, int p, const input *in)
{
    dog *d = &w->d[p];
    int32_t tx = 0, ty = 0;
    int top = DOG_V, wet = in_pond(w, px(d->x), px(d->y));
    if (d->bark_t < 1000) d->bark_t++;
    if (wet) top = top * DOG_SWIM / 100;
    if (d->dizzy) {
        d->dizzy--;
    } else {
        if (in->go) {                                   /* to a point: at full speed, slowing down as it comes there */
            int dx = in->tx * 16 - (d->x >> 4), dy = in->ty * 16 - (d->y >> 4), l = vlen(dx, dy);     /* 1/16 px */
            int sp = l * 16 / 5 < top ? l * 16 / 5 : top;
            if (l > 24) { vec v = toward(dx, dy, sp); tx = v.x, ty = v.y; }
        } else if (in->dx || in->dy) {
            vec v = toward(in->dx, in->dy, top);
            tx = v.x, ty = v.y;
        }
        if (in->bark && d->bark_t >= BARK_WAIT && w->phase == PH_PLAY) bark(w, p);
    }
    for (int i = 0; i < w->f.obs; i++) {                /* a bale in its way: it runs round it */
        vec n;
        int deep;
        if (w->f.ob[i].kind == OB_POND || !border(w, 5 + i, px(d->x), px(d->y), 0, 0, 3, 3, &n, &deep)) continue;
        int into = -(tx * n.x + ty * n.y) / 256, along = (ty * n.x - tx * n.y) / 256, speed = vlen(tx, ty);
        if (into < speed / 4) continue;
        vec v = toward(along < 0 ? n.y : -n.y, along < 0 ? -n.x : n.x, speed);
        tx = v.x, ty = v.y;
    }
    int ax = tx - d->vx, ay = ty - d->vy, l = vlen(ax, ay);
    if (l > DOG_ACC) ax = ax * DOG_ACC / l, ay = ay * DOG_ACC / l;
    d->vx += ax, d->vy += ay;
    d->x += d->vx, d->y += d->vy;
    /* the fence, the bales and the bushes; the pond only makes it slow */
    int32_t a = Q8(DOG_M), bx = Q8(w->w - DOG_M), by = Q8(w->h - DOG_M);
    d->x = d->x < a ? a : d->x > bx ? bx : d->x;
    d->y = d->y < a ? a : d->y > by ? by : d->y;
    for (int i = 0; i < w->f.obs; i++) {
        vec n;
        int deep;
        if (w->f.ob[i].kind != OB_POND && border(w, 5 + i, px(d->x), px(d->y), 0, 0, 3, 0, &n, &deep) && deep > 0)
            d->x += n.x * deep, d->y += n.y * deep;
    }
    if (!wet && in_pond(w, px(d->x), px(d->y))) w->events |= EV_SPLASH;
    int sx = iabs(d->vx), sy = iabs(d->vy);
    d->moving = sx + sy > 60;
    d->still = d->moving ? 0 : d->still + 1;
    if (d->moving) {
        d->step += (sx + sy) >> 3;
        if (sx * 5 > sy * 4) d->face = d->vx < 0;
        else d->face = d->vy < 0 ? 2 : 3;
    }
}

/* ---- the fox and the tractor -------------------------------------------------------------------------------------------------------- */
static void sheep_lost(world *w, sheep *s)
{
    s->state = SS_OFF;
    w->gone++;
    w->lost++;
    w->events |= EV_LOST;
}

static void fox_step(world *w)
{
    fox *x = &w->fx;
    if (!w->f.foxes) return;
    if (x->state == FX_OFF) {
        if (w->phase != PH_PLAY || --x->wait > 0) return;
        /* it comes for the sheep farthest from the dogs, from the nearest side */
        int best = -1, far = 0;
        for (int i = 0; i < MAX_SHEEP; i++) {
            int near = 10000;
            if (w->s[i].state != SS_FIELD) continue;
            for (int p = 0; p < w->players; p++) {
                int d = vlen(px(w->s[i].x - w->d[p].x), px(w->s[i].y - w->d[p].y));
                if (d < near) near = d;
            }
            if (near > far) far = near, best = i;
        }
        if (best < 0) return;
        x->target = best;
        x->dir = px(w->s[best].x) < w->w / 2 ? 1 : -1;
        x->x = x->dir > 0 ? Q8(-14) : Q8(w->w + 14);
        x->y = w->s[best].y;
        x->state = FX_SNEAK;
        x->t = 0;
        w->events |= EV_FOX;
        return;
    }
    if (x->state != FX_FLEE) {
        int scared = x->t < 0;                          /* a bark */
        for (int p = 0; p < w->players; p++)
            if (vlen(px(x->x - w->d[p].x), px(x->y - w->d[p].y)) < FOX_SCARE_R) scared = 1;
        if (scared) {
            sheep *s = &w->s[x->target];
            if (x->state == FX_CARRY) s->state = SS_FIELD, s->fear = 200, s->calm = 0;
            x->state = FX_FLEE;
            x->dir = px(x->x) < w->w / 2 ? -1 : 1;
            x->t = 0;
            w->events |= EV_FOX_FLEES;
        }
    }
    x->t++;
    sheep *s = &w->s[x->target];
    if (x->state == FX_SNEAK) {
        if (s->state != SS_FIELD || w->phase != PH_PLAY) { x->state = FX_FLEE; x->dir = px(x->x) < w->w / 2 ? -1 : 1; return; }
        int dx = px(s->x - x->x), dy = px(s->y - x->y);
        vec v = toward(dx, dy, FOX_V);
        x->x += v.x, x->y += v.y;
        if (iabs(dx) > 3) x->dir = dx < 0 ? -1 : 1;
        if (vlen(dx, dy) < 9) {
            x->state = FX_CARRY;
            x->dir = px(x->x) < w->w / 2 ? -1 : 1;
            s->state = SS_CARRIED;
            s->bolt = s->scatter = 0;
            w->events |= EV_GRAB;
        }
        return;
    }
    x->x += x->dir * (x->state == FX_CARRY ? FOX_CARRY_V : FOX_FLEE_V);
    if (x->state == FX_CARRY) {
        s->x = x->x + x->dir * Q8(11), s->y = x->y + Q8(1), s->vx = s->vy = 0;
        s->face = x->dir < 0;
    }
    if (x->x < Q8(-24) || x->x > Q8(w->w + 24)) {
        if (x->state == FX_CARRY) { sheep_lost(w, s); w->in--; }
        x->state = FX_OFF;
        x->wait = FOX_EVERY;
    }
}

static void cart_step(world *w)
{
    cart *c = &w->ct;
    if (!w->f.road) return;
    if (!c->on) {
        if (w->phase != PH_PLAY) return;
        c->wait--;
        if (c->wait == CART_WARN) w->events |= EV_HORN;
        if (c->wait > 0) return;
        c->on = 1;
        c->load = 0;
        c->x = c->dir > 0 ? Q8(-CART_LEN) : Q8(w->w + CART_LEN);
    }
    c->x += c->dir * CART_V;
    int cx = px(c->x), y = w->f.road;
    for (int i = 0; i < MAX_SHEEP; i++) {
        sheep *s = &w->s[i];
        if (s->state == SS_RIDE) {                      /* up on the trailer, behind the tractor */
            int32_t x = c->x - c->dir * Q8(9 + s->slot * 8), to = Q8(y - 9);
            s->x += (x - s->x) / 3 + c->dir * CART_V * 2 / 3;
            s->y += (to - s->y) / 4;
            s->vx = s->vy = 0;
            s->face = c->dir < 0;
        } else if (s->state == SS_FIELD && c->load < 3 && iabs(px(s->x) - cx) < CART_LEN / 2 - 2 && iabs(px(s->y) - y) < 12) {
            s->state = SS_RIDE;
            s->slot = c->load++;
            s->bolt = s->scatter = 0;
            w->in--;
            w->events |= EV_GRAB;
        }
    }
    for (int p = 0; p < w->players; p++) {
        dog *d = &w->d[p];
        int dy = px(d->y) - y;
        if (d->dizzy || iabs(px(d->x) - cx) > CART_LEN / 2 || iabs(dy) > 12) continue;
        d->dizzy = DOG_DIZZY;
        d->vx = c->dir * Q8(1), d->vy = dy < 0 ? Q8(-2.6) : Q8(2.6);
        w->events |= EV_BUMP;
    }
    if (cx < -CART_LEN - 8 || cx > w->w + CART_LEN + 8) {
        for (int i = 0; i < MAX_SHEEP; i++)
            if (w->s[i].state == SS_RIDE) sheep_lost(w, &w->s[i]);
        c->on = 0;
        c->wait = CART_EVERY;
        c->dir = -c->dir;
    }
}

/* ---- the run ---------------------------------------------------------------------------------------------------------------------------- */
static void phase_to(world *w, int ph) { w->phase = ph; w->pt = 0; }

/* the bell, or no sheep left in the field */
static void field_end(world *w, int bell)
{
    for (int i = 0; i < MAX_SHEEP; i++) {
        sheep *s = &w->s[i];
        if (s->state != SS_FIELD && s->state != SS_CARRIED) continue;
        s->state = SS_LOST;                             /* the gate is shut: they stay here */
        s->vx = s->vy = 0;
        w->gone++, w->lost++;
    }
    w->in = 0;
    w->perfect = !bell && !w->gone;
    if (bell) w->events |= EV_BELL;
    if (w->perfect) w->events |= EV_CLEAR;
    w->fields += w->out > 0;
    phase_to(w, w->out ? PH_CLEAR : PH_OVER);
}

/* on to the next field: the sheep that came through are the flock now */
static void field_next(world *w)
{
    int pitch = world_pitch(w), n = 0;
    w->f = w->next;
    field_make(w, &w->next, w->f.n + 1, &w->f);
    for (int i = 0; i < MAX_SHEEP; i++) {
        sheep *s = &w->s[i];
        if (s->state == SS_RIDE || s->state == SS_CARRIED) s->state = SS_OFF;
        s->y += Q8(pitch);
        if (s->state == SS_THROUGH) s->slot = n++;
    }
    for (int p = 0; p < w->players; p++) w->d[p].y += Q8(pitch), w->d[p].dizzy = 0;
    w->pop.t = 1000;
    w->fx.state = FX_OFF;
    w->ct.on = 0;
    w->events |= EV_NEXT;
    phase_to(w, PH_MOVE);
}

static void move_step(world *w)
{
    int left = MOVE_T - w->pt + 1, n = w->out;
    for (int i = 0; i < MAX_SHEEP; i++) {
        sheep *s = &w->s[i];
        int x, y;
        if (s->state != SS_THROUGH) continue;
        start_place(w, s->slot, n, &x, &y);
        walk_to(s, x, y, SHEEP_RUN);
    }
    for (int p = 0; p < w->players; p++) {              /* the dogs run through the gate behind them */
        dog *d = &w->d[p];
        int x, y, gx = w->f.enter_x + (w->players > 1 ? (2 * p - w->players + 1) * 5 : 0), gy = w->h + 4;
        dog_place(w, p, &x, &y);
        int go = px(d->y) > gy + 3, dx = (go ? gx : x) - px(d->x), dy = (go ? gy : y) - px(d->y);
        int way = vlen(dx, dy) + (go ? vlen(x - gx, y - gy) : 0), sp = Q8(1) * way / (left > 8 ? left - 6 : 2);
        if (sp > Q8(9)) sp = Q8(9);
        if (sp < Q8(1.2)) sp = Q8(1.2);
        if (way < 2) sp = 0;
        vec v = toward(dx, dy, sp);
        d->vx = v.x, d->vy = v.y;
        d->x += v.x, d->y += v.y;
        d->moving = sp > 0;
        d->still = 0;
        d->step += sp >> 3;
        if (sp) d->face = iabs(v.x) > iabs(v.y) ? v.x < 0 : v.y < 0 ? 2 : 3;
        else d->face = 2;
        if (d->bark_t < 1000) d->bark_t++;
    }
    if (w->pt < MOVE_T) return;
    for (int i = 0; i < MAX_SHEEP; i++) {
        sheep *s = &w->s[i];
        if (s->state == SS_LOST) s->state = SS_OFF;
        if (s->state == SS_THROUGH) s->state = SS_FIELD, s->calm = 60, s->fear = 0, s->look = 0, s->dog = -1;
    }
    for (int p = 0; p < w->players; p++) {
        int x, y;
        dog_place(w, p, &x, &y);
        w->d[p].x = Q8(x), w->d[p].y = Q8(y), w->d[p].vx = w->d[p].vy = 0;
    }
    phase_to(w, PH_PLAY);
    field_open(w);
}

void world_step(world *w, const input in[MAX_PLAYERS])
{
    w->events = 0;
    w->t++;
    w->pt++;
    if (w->chain_t < 1000) w->chain_t++;
    if (w->gate_t < 1000) w->gate_t++;
    if (w->pop.t < 1000) w->pop.t++;
    if (w->phase == PH_MOVE) { move_step(w); return; }
    for (int p = 0; p < w->players; p++) dog_step(w, p, &in[p]);
    sheep_step_all(w);
    fox_step(w);
    cart_step(w);
    if (w->phase == PH_PLAY) {
        if (w->f.n || w->t > FREE_T) w->time--;
        if (!w->in && !(w->ct.on && w->ct.load)) field_end(w, 0);
        else if (w->time <= 0) field_end(w, 1);
        return;
    }
    if (w->phase != PH_CLEAR) return;
    if (w->perfect && w->time >= SEC) {                 /* the seconds left are paid, one by one */
        if (w->pt > 24 && w->pt % 2 == 0) {
            w->time -= SEC;
            w->d[(w->time / SEC) % w->players].score++;
            w->events |= EV_PAY;
            if (w->time < SEC) w->pt = CLEAR_T - 34;
        }
        return;
    }
    if (w->pt >= CLEAR_T) field_next(w);
}
