/*
 * Gibbon Gongs: the solver (phys.h). Every frame: which bodies touch and where (separating axes, then the touching edge
 * cut to size: two points at most a pair); then SUBS small steps, each: gravity, last push again (a stack stands because
 * the pushes of the step before are the first guess), the pushes that stop them going into each other, softly, move, and
 * the pushes again without the softness, so that it adds no speed. Last, bodies that have been slow for a while with all
 * they touch fall asleep: a building at rest costs nothing and cannot creep.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
 */
#include "phys.h"
#include "sine.h"
#include <string.h>

#define SUBS        4
#define SUB_SHIFT   2
#define SLOP        (TT_ONE / 16)       /* this much overlap is left alone, so that touching bodies stay in touch */
#define MARGIN      TT_ONE              /* a gap this small is already a contact (it stops the body in time) */
/* the softness of a contact: it gives back 15 % (29 % on fixed ones) of the overlap a frame, damped (Q16) */
#define SOFT_RATE   9912
#define SOFT_MASS   61740
#define SOFT_KEEP   3781
#define HARD_RATE   19090
#define HARD_MASS   63655
#define HARD_KEEP   1881
#define PUSH_MAX    (TT_VONE * 3 / 2)   /* overlaps are undone no faster than this */
#define SLOW_V      (TT_VONE / 20)
#define SLOW_W      (TT_WONE / 400)
#define SLEEP_T     24
#define TIP_W       (TT_WONE / 200)     /* what stands on one corner is helped to fall */
#define SLIPPERY    40                  /* friction below this wins over the other body's (ice) */
#define SWING_DAMP  96                  /* what hangs or turns on a hinge loses a 96th of its speed a frame */
#define BOUNCE_V    (TT_VONE * 6 / 10)  /* softer knocks do not bounce */

static inline int32_t mul(int32_t a, int32_t b, int s) { return (int32_t)(((int64_t)a * b + ((int64_t)1 << (s - 1))) >> s); }
static inline int32_t mul2(int32_t a, int32_t b, int32_t c, int32_t d, int s)
{
    return (int32_t)(((int64_t)a * b + (int64_t)c * d + ((int64_t)1 << (s - 1))) >> s);
}
static inline int32_t absi(int32_t v) { return v < 0 ? -v : v; }

int32_t tt_sin(uint32_t a)
{
    uint32_t q = a >> 30, r = a & 0x3fffffffu;
    if (q & 1) r = 0x40000000u - r;
    int i = (int)(r >> 22), f = (int)(r >> 14 & 255);
    int32_t v = SINE[i] + (i < 256 ? ((SINE[i + 1] - SINE[i]) * f + 128) / 256 : 0);
    return q & 2 ? -v : v;
}
int32_t tt_cos(uint32_t a) { return tt_sin(a + 0x40000000u); }

/* the contacts, then the ropes */
static inline tt_pair *pair(tt_phys *p, int i) { return i < p->nc ? &p->c[i] : &p->rc[i - p->nc]; }

/* the square root, rounded down; q < 2^48 */
static uint32_t root64(uint64_t q)
{
    uint64_t root = 0, bit = (uint64_t)1 << 46;
    while (bit > q) bit >>= 2;
    for (; bit; bit >>= 2) {
        if (q >= root + bit) q -= root + bit, root = (root >> 1) + bit;
        else root >>= 1;
    }
    return (uint32_t)root;
}

/* ---- the bodies --------------------------------------------------------------------------------------------------------- */
void tt_phys_init(tt_phys *p, int32_t gravity)
{
    memset(p, 0, sizeof *p);
    p->gravity = gravity;
}

static void turn(tt_body *b) { b->cs = tt_cos(b->a), b->sn = tt_sin(b->a); }

static int slot(tt_phys *p)
{
    for (int i = 0; i < p->n; i++)
        if (p->b[i].shape == TT_NONE) return i;
    return p->n < TT_BODIES ? p->n++ : -1;
}

static int add(tt_phys *p, int shape, int32_t x, int32_t y, int hw, int hh)
{
    int i = slot(p);
    if (i < 0) return -1;
    p->b[i] = (tt_body){.shape = (uint8_t)shape, .x = x, .y = y, .hw = (int16_t)hw, .hh = (int16_t)hh, .fric = 154, .knocker = -1};
    turn(&p->b[i]);
    return i;
}

int tt_add_box(tt_phys *p, int32_t x, int32_t y, uint32_t angle, int w, int h, int density_q8)
{
    int i = add(p, TT_BOX, x, y, w / 2, h / 2);
    if (i < 0) return i;
    tt_body *b = &p->b[i];
    b->a = angle;
    turn(b);
    if (!density_q8) { b->fixed = 1; return i; }
    int64_t mass = (int64_t)w * h * density_q8;                 /* Q16: / 256 px, Q8 */
    b->im = (int32_t)(((int64_t)1 << 36) / mass);
    b->ii = (int32_t)(((int64_t)12 << 44) / (mass * (w * w + h * h)));
    return i;
}

int tt_add_ball(tt_phys *p, int32_t x, int32_t y, int r, int mass_q8)
{
    int i = add(p, TT_BALL, x, y, r, r);
    if (i < 0) return i;
    int64_t mass = (int64_t)mass_q8 << 8;
    p->b[i].im = (int32_t)(((int64_t)1 << 36) / mass);
    p->b[i].ii = (int32_t)(((int64_t)2 << 44) / (mass * r * r));
    return i;
}

void tt_hinge(tt_phys *p, int i) { p->b[i].hinged = 1, p->b[i].im = 0; }

static int32_t local_x(const tt_body *b, int32_t x, int32_t y) { return mul2((x - b->x) >> 8, b->cs, (y - b->y) >> 8, b->sn, 14); }
static int32_t local_y(const tt_body *b, int32_t x, int32_t y) { return mul2((x - b->x) >> 8, -b->sn, (y - b->y) >> 8, b->cs, 14); }

int tt_add_rope(tt_phys *p, int a, int32_t ax, int32_t ay, int b, int32_t bx, int32_t by)
{
    if (p->nr >= TT_ROPES) return -1;
    int64_t dx = (bx - ax) >> 4, dy = (by - ay) >> 4;           /* Q12 */
    const tt_body *A = &p->b[a], *B = &p->b[b];
    p->r[p->nr] = (tt_rope){(int16_t)a, (int16_t)b, local_x(A, ax, ay), local_y(A, ax, ay), local_x(B, bx, by), local_y(B, bx, by),
                            (int32_t)(root64((uint64_t)(dx * dx + dy * dy)) << 4)};
    memset(&p->rc[p->nr], 0, sizeof p->rc[0]);
    p->b[a].hung++, p->b[b].hung++;
    return p->nr++;
}

void tt_rope_ends(const tt_phys *p, int i, int32_t e[4])
{
    const tt_rope *r = &p->r[i];
    const tt_body *a = &p->b[r->a], *b = &p->b[r->b];
    e[0] = a->x + mul2(r->ax, a->cs, -r->ay, a->sn, 14) * 256, e[1] = a->y + mul2(r->ax, a->sn, r->ay, a->cs, 14) * 256;
    e[2] = b->x + mul2(r->bx, b->cs, -r->by, b->sn, 14) * 256, e[3] = b->y + mul2(r->bx, b->sn, r->by, b->cs, 14) * 256;
}

void tt_wake(tt_phys *p, int i)
{
    int16_t todo[TT_BODIES];
    int n = 0;
    if (p->b[i].shape == TT_NONE) return;
    if (p->b[i].asleep || p->b[i].fixed) p->b[i].asleep = 0;
    p->b[i].quiet = 0;
    todo[n++] = (int16_t)i;
    while (n) {
        int k = todo[--n];
        for (int c = 0; c < p->nc + p->nr; c++) {
            int x = c < p->nc ? p->c[c].a : p->r[c - p->nc].a, y = c < p->nc ? p->c[c].b : p->r[c - p->nc].b;
            int o = x == k ? y : y == k ? x : -1;
            if (o < 0 || p->b[o].fixed || !p->b[o].asleep) continue;
            p->b[o].asleep = 0, p->b[o].quiet = 0;
            todo[n++] = (int16_t)o;
        }
    }
}

void tt_cut(tt_phys *p, int i)
{
    int a = p->r[i].a, b = p->r[i].b;
    tt_wake(p, a), tt_wake(p, b);
    p->b[a].hung--, p->b[b].hung--;
    for (int k = i; k + 1 < p->nr; k++) p->r[k] = p->r[k + 1], p->rc[k] = p->rc[k + 1];
    p->nr--;
}

void tt_remove(tt_phys *p, int i)
{
    int k = 0;
    for (int r = p->nr - 1; r >= 0; r--)
        if (p->r[r].a == i || p->r[r].b == i) tt_cut(p, r);
    for (int c = 0; c < p->nc; c++) {
        int o = p->c[c].a == i ? p->c[c].b : p->c[c].b == i ? p->c[c].a : -1;
        if (o >= 0 && !p->b[o].fixed) tt_wake(p, o);
    }
    for (int c = 0; c < p->nc; c++)
        if (p->c[c].a != i && p->c[c].b != i) p->c[k++] = p->c[c];
    p->nc = k;
    p->b[i].shape = TT_NONE;
}

void tt_push(tt_phys *p, int i, int32_t dvx, int32_t dvy, int32_t dw)
{
    tt_body *b = &p->b[i];
    if (b->shape == TT_NONE || b->fixed) return;
    tt_wake(p, i);
    if (!b->hinged) b->vx += dvx, b->vy += dvy;
    b->w += dw;
}

int tt_awake(const tt_phys *p)
{
    int n = 0;
    for (int i = 0; i < p->n; i++) n += p->b[i].shape != TT_NONE && !p->b[i].fixed && !p->b[i].asleep;
    return n;
}

/* ---- who touches whom, and where ------------------------------------------------------------------------------------------- */
typedef struct vec { int32_t x, y; } vec;       /* Q12 px, from the first body's middle */

static inline int32_t dot(vec v, int32_t nx, int32_t ny) { return mul2(v.x, nx, v.y, ny, 14); }

static void corners(const tt_body *b, vec at, vec out[4])
{
    int32_t cx = b->cs * b->hw / 4, cy = b->sn * b->hw / 4, dx = -b->sn * b->hh / 4, dy = b->cs * b->hh / 4;     /* Q12 */
    out[0] = (vec){at.x - cx - dx, at.y - cy - dy};
    out[1] = (vec){at.x + cx - dx, at.y + cy - dy};
    out[2] = (vec){at.x + cx + dx, at.y + cy + dy};
    out[3] = (vec){at.x - cx + dx, at.y - cy + dy};
}

/* the normals of a box's faces: 0 up, 1 right, 2 down, 3 left, as its corners go: face k is from corner k to k + 1 */
static void face(const tt_body *b, int k, int32_t *nx, int32_t *ny, int32_t *h)
{
    static const int8_t sx[4] = {0, 1, 0, -1}, sy[4] = {-1, 0, 1, 0};
    *nx = b->cs * sx[k] - b->sn * sy[k], *ny = b->sn * sx[k] + b->cs * sy[k];
    *h = (k & 1 ? b->hw : b->hh) << 12;
}

/* the face of box b (its middle at `at`) from which the other's corners are farthest */
static int32_t best_face(const tt_body *b, vec at, const vec o[4], int *best)
{
    int32_t most = INT32_MIN;
    for (int k = 0; k < 4; k++) {
        int32_t nx, ny, h, low = INT32_MAX;
        face(b, k, &nx, &ny, &h);
        for (int i = 0; i < 4; i++) {
            int32_t d = dot((vec){o[i].x - at.x, o[i].y - at.y}, nx, ny) - h;
            if (d < low) low = d;
        }
        if (low > most) most = low, *best = k;
    }
    return most;
}

static void put_point(tt_pair *c, int k, vec at, vec b_at, int32_t sep, int id)
{
    tt_point *q = &c->p[k];
    memset(q, 0, sizeof *q);
    q->r1x = at.x >> 4, q->r1y = at.y >> 4;
    q->r2x = (at.x - b_at.x) >> 4, q->r2y = (at.y - b_at.y) >> 4;
    q->sep = sep * 16;
    q->id = (int16_t)id;
}

static int box_box(const tt_body *a, const tt_body *b, vec d, int32_t margin, tt_pair *c)
{
    vec ca[4], cb[4], zero = {0, 0};
    int fa = 0, fb = 0;
    corners(a, zero, ca), corners(b, d, cb);
    int32_t sa = best_face(a, zero, cb, &fa);
    if (sa > margin) return 0;
    int32_t sb = best_face(b, d, ca, &fb);
    if (sb > margin) return 0;
    int flip = sb > sa + 400;                                   /* (0.1 px: the choice does not flicker) */
    const tt_body *r = flip ? b : a, *o = flip ? a : b;
    const vec *rc = flip ? cb : ca, *oc = flip ? ca : cb;
    vec rm = flip ? d : zero;
    int f = flip ? fb : fa, inc = 0;
    int32_t nx, ny, h, least = INT32_MAX;
    face(r, f, &nx, &ny, &h);
    for (int k = 0; k < 4; k++) {                               /* the other's face that looks back at it most */
        int32_t mx, my, mh;
        face(o, k, &mx, &my, &mh);
        int32_t v = (mx * (nx >> 2) + my * (ny >> 2)) >> 12;
        if (v < least) least = v, inc = k;
    }
    vec p[2] = {oc[inc], oc[(inc + 1) & 3]};
    int id[2] = {inc, (inc + 1) & 3};
    /* cut to the sides of the face */
    int32_t tx = -ny, ty = nx;
    int32_t lo = dot((vec){rc[f].x - rm.x, rc[f].y - rm.y}, tx, ty), hi = dot((vec){rc[(f + 1) & 3].x - rm.x, rc[(f + 1) & 3].y - rm.y}, tx, ty);
    if (lo > hi) { int32_t t = lo; lo = hi, hi = t; }
    for (int s = 0; s < 2; s++) {
        int32_t lim = s ? -lo : hi, sg = s ? -1 : 1;
        int32_t d0 = sg * dot((vec){p[0].x - rm.x, p[0].y - rm.y}, tx, ty) - lim, d1 = sg * dot((vec){p[1].x - rm.x, p[1].y - rm.y}, tx, ty) - lim;
        if (d0 > 0 && d1 > 0) return 0;
        if (d0 > 0 || d1 > 0) {
            int out = d0 > 0 ? 0 : 1;
            int32_t t = (int32_t)(((int64_t)d0 * 65536) / (d0 - d1));             /* Q16 along the edge */
            p[out] = (vec){p[0].x + mul(p[1].x - p[0].x, t, 16), p[0].y + mul(p[1].y - p[0].y, t, 16)};
            id[out] = 4 + s;
        }
    }
    int n = 0;
    c->nx = flip ? -nx : nx, c->ny = flip ? -ny : ny;
    for (int k = 0; k < 2; k++) {
        int32_t s = dot((vec){p[k].x - rm.x, p[k].y - rm.y}, nx, ny) - h;
        if (s > margin) continue;
        vec m = {p[k].x - mul(nx, s / 2, 14), p[k].y - mul(ny, s / 2, 14)};     /* half way between the two */
        put_point(c, n++, m, d, s, id[k] | f << 4 | flip << 6);
    }
    return c->n = (int16_t)n;
}

/* a: the box, b: the ball */
static int box_ball(const tt_body *a, const tt_body *b, vec d, int32_t margin, tt_pair *c)
{
    int32_t lx = mul2(d.x, a->cs, d.y, a->sn, 14), ly = mul2(-d.x, a->sn, d.y, a->cs, 14);
    int32_t hw = a->hw << 12, hh = a->hh << 12, r = b->hw << 12;
    int32_t qx = lx < -hw ? -hw : lx > hw ? hw : lx, qy = ly < -hh ? -hh : ly > hh ? hh : ly, nx, ny, s;
    if (qx == lx && qy == ly) {                                 /* its middle is inside: out by the nearest side */
        int32_t ox = hw - absi(lx), oy = hh - absi(ly);
        nx = ox < oy ? (lx < 0 ? -16384 : 16384) : 0, ny = ox < oy ? 0 : (ly < 0 ? -16384 : 16384);
        s = -(ox < oy ? ox : oy) - r;
    } else {
        int32_t ex = lx - qx, ey = ly - qy;
        if (absi(ex) > r + margin || absi(ey) > r + margin) return 0;
        int32_t root = (int32_t)root64((uint64_t)((int64_t)ex * ex + (int64_t)ey * ey));
        if (!root) return 0;
        s = root - r;
        nx = (int32_t)(((int64_t)ex * 16384) / root), ny = (int32_t)(((int64_t)ey * 16384) / root);
    }
    if (s > margin) return 0;
    c->nx = mul2(nx, a->cs, -ny, a->sn, 14), c->ny = mul2(nx, a->sn, ny, a->cs, 14);
    vec at = {d.x - mul(c->nx, r + s / 2, 14), d.y - mul(c->ny, r + s / 2, 14)};
    put_point(c, 0, at, d, s, 1);
    return c->n = 1;
}

static int ball_ball(const tt_body *a, const tt_body *b, vec d, int32_t margin, tt_pair *c)
{
    int32_t ra = a->hw << 12, r = ra + (b->hw << 12), root;
    if (absi(d.x) > r + margin || absi(d.y) > r + margin) return 0;
    root = (int32_t)root64((uint64_t)((int64_t)d.x * d.x + (int64_t)d.y * d.y));
    if (!root || root - r > margin) return 0;
    c->nx = (int32_t)(((int64_t)d.x * 16384) / root), c->ny = (int32_t)(((int64_t)d.y * 16384) / root);
    int32_t s = root - r;
    put_point(c, 0, (vec){mul(c->nx, ra + s / 2, 14), mul(c->ny, ra + s / 2, 14)}, d, s, 1);
    return c->n = 1;
}

static int touch(const tt_body *a, const tt_body *b, tt_pair *c)
{
    int32_t dx = b->x - a->x, dy = b->y - a->y, far = a->hw + a->hh + b->hw + b->hh + 12;
    if (absi(dx) / TT_ONE > far || absi(dy) / TT_ONE > far) return 0;
    vec d = {dx >> 4, dy >> 4};
    int32_t margin = MARGIN >> 4;
    if (a->shape == TT_BALL) margin += (absi(a->vx) + absi(a->vy)) >> 8;        /* a fast ball: as far as it goes in this frame */
    if (b->shape == TT_BALL) margin += (absi(b->vx) + absi(b->vy)) >> 8;
    if (a->shape == TT_BOX && b->shape == TT_BOX) return box_box(a, b, d, margin, c);
    if (a->shape == TT_BOX) return box_ball(a, b, d, margin, c);
    if (b->shape == TT_BOX) {
        if (!box_ball(b, a, (vec){-d.x, -d.y}, margin, c)) return 0;
        tt_point *q = &c->p[0];                                 /* the other way round */
        int32_t t;
        t = q->r1x, q->r1x = q->r2x, q->r2x = t, t = q->r1y, q->r1y = q->r2y, q->r2y = t;
        c->nx = -c->nx, c->ny = -c->ny;
        return 1;
    }
    return ball_ball(a, b, d, margin, c);
}

/* boxes around the boxes: most pairs end here */
static int32_t reach_x(const tt_body *b) { return b->shape == TT_BALL ? b->hw : (absi(b->cs) * b->hw + absi(b->sn) * b->hh) / 16384 + 1; }
static int32_t reach_y(const tt_body *b) { return b->shape == TT_BALL ? b->hw : (absi(b->sn) * b->hw + absi(b->cs) * b->hh) / 16384 + 1; }

static inline uint32_t inverse(int32_t k) { return k > 16 ? 0xffffffffu / (uint32_t)(k >> 4) : 0; }     /* Q20 -> Q16 */

static void prepare(tt_pair *c, tt_point *q, const tt_body *a, const tt_body *b)
{
    q->rn1 = mul2(q->r1x, c->ny, -q->r1y, c->nx, 14), q->rn2 = mul2(q->r2x, c->ny, -q->r2y, c->nx, 14);
    q->rt1 = mul2(q->r1x, c->nx, q->r1y, c->ny, 14), q->rt2 = mul2(q->r2x, c->nx, q->r2y, c->ny, 14);           /* t = (-ny, nx) */
    int32_t kn = a->im + b->im, kt = kn;
    kn += (int32_t)(((int64_t)q->rn1 * q->rn1 * a->ii + (int64_t)q->rn2 * q->rn2 * b->ii) >> 24);
    kt += (int32_t)(((int64_t)q->rt1 * q->rt1 * a->ii + (int64_t)q->rt2 * q->rt2 * b->ii) >> 24);
    q->mn = (int32_t)inverse(kn), q->mt = (int32_t)inverse(kt);
}

/* a rope is a contact turned round: its ends may come together, they may not part by more than its length */
static void ropes(tt_phys *p)
{
    for (int i = 0; i < p->nr; i++) {
        const tt_rope *r = &p->r[i];
        const tt_body *a = &p->b[r->a], *b = &p->b[r->b];
        tt_pair *c = &p->rc[i];
        tt_point *q = &c->p[0];
        int32_t e[4], jn = q->jn;
        tt_rope_ends(p, i, e);
        int64_t dx = (e[2] - e[0]) >> 4, dy = (e[3] - e[1]) >> 4;       /* Q12 */
        int32_t d = (int32_t)root64((uint64_t)(dx * dx + dy * dy));
        memset(c, 0, sizeof *c);
        c->a = r->a, c->b = r->b, c->n = 1;
        if (d < 4096) { c->ny = 16384, q->sep = r->len; continue; }     /* (its ends meet: nothing to pull) */
        c->nx = (int32_t)(-dx * 16384 / d), c->ny = (int32_t)(-dy * 16384 / d);
        q->r1x = (e[0] - a->x) >> 8, q->r1y = (e[1] - a->y) >> 8, q->r2x = (e[2] - b->x) >> 8, q->r2y = (e[3] - b->y) >> 8;
        q->sep = r->len - d * 16, q->jn = jn;
        prepare(c, q, a, b);
    }
}

static void collide(tt_phys *p)
{
    static tt_pair old[TT_PAIRS];                               /* (scratch: rebuilt every frame) */
    int32_t rx[TT_BODIES], ry[TT_BODIES];
    int no = p->nc, o = 0, n = 0;
    memcpy(old, p->c, sizeof old[0] * (size_t)no);
    for (int i = 0; i < p->n; i++) {
        const tt_body *b = &p->b[i];
        if (b->shape == TT_NONE) continue;
        int more = b->shape == TT_BALL ? (absi(b->vx) + absi(b->vy)) >> 20 : 0;
        rx[i] = (reach_x(b) + 2 + more) * TT_ONE, ry[i] = (reach_y(b) + 2 + more) * TT_ONE;
    }
    for (int i = 0; i < p->n; i++) {
        const tt_body *a = &p->b[i];
        if (a->shape == TT_NONE) continue;
        int still = a->fixed || a->asleep;
        for (int j = i + 1; j < p->n; j++) {
            const tt_body *b = &p->b[j];
            if (b->shape == TT_NONE || (a->fixed && b->fixed)) continue;
            while (o < no && (old[o].a < i || (old[o].a == i && old[o].b < j))) o++;            /* (both lists in order) */
            const tt_pair *was = o < no && old[o].a == i && old[o].b == j ? &old[o] : NULL;
            if (still && (b->fixed || b->asleep)) {             /* two at rest: as they were */
                if (was && n < TT_PAIRS) p->c[n++] = *was;
                continue;
            }
            if (absi(a->x - b->x) > rx[i] + rx[j] || absi(a->y - b->y) > ry[i] + ry[j]) continue;
            tt_pair c;
            memset(&c, 0, sizeof c);                            /* (a ball has one point: the other is saved too) */
            if (!touch(a, b, &c)) continue;
            if (n >= TT_PAIRS) { p->lost++; continue; }
            c.a = (int16_t)i, c.b = (int16_t)j;
            c.fric = a->fric < SLIPPERY || b->fric < SLIPPERY ? (a->fric < b->fric ? a->fric : b->fric) : (int16_t)((a->fric + b->fric) / 2), c.bounce = a->bounce > b->bounce ? a->bounce : b->bounce;
            for (int k = 0; k < c.n; k++) {
                tt_point *q = &c.p[k];
                for (int m = 0; was && m < was->n; m++)
                    if (was->p[m].id == q->id) q->jn = was->p[m].jn, q->jt = was->p[m].jt;
                prepare(&c, q, a, b);
            }
            p->c[n++] = c;
        }
    }
    p->nc = n;
}

/* ---- the pushes ------------------------------------------------------------------------------------------------------------------ */
static inline int32_t speed_n(const tt_pair *c, const tt_point *q, const tt_body *a, const tt_body *b)
{
    return mul2(b->vx - a->vx, c->nx, b->vy - a->vy, c->ny, 14) + mul2(b->w, q->rn2, -a->w, q->rn1, 16);
}
static inline int32_t speed_t(const tt_pair *c, const tt_point *q, const tt_body *a, const tt_body *b)
{
    return mul2(b->vx - a->vx, -c->ny, b->vy - a->vy, c->nx, 14) + mul2(b->w, q->rt2, -a->w, q->rt1, 16);
}
static inline int32_t spin(int32_t j, int32_t r, int32_t ii) { return mul((int32_t)(((int64_t)j * r) >> 12), ii, 16); }

static inline void push_n(const tt_pair *c, const tt_point *q, tt_body *a, tt_body *b, int32_t j)
{
    int32_t jx = mul(j, c->nx, 14), jy = mul(j, c->ny, 14);
    a->vx -= mul(jx, a->im, 20), a->vy -= mul(jy, a->im, 20), a->w -= spin(j, q->rn1, a->ii);
    b->vx += mul(jx, b->im, 20), b->vy += mul(jy, b->im, 20), b->w += spin(j, q->rn2, b->ii);
}
static inline void push_t(const tt_pair *c, const tt_point *q, tt_body *a, tt_body *b, int32_t j)
{
    int32_t jx = -mul(j, c->ny, 14), jy = mul(j, c->nx, 14);
    a->vx -= mul(jx, a->im, 20), a->vy -= mul(jy, a->im, 20), a->w -= spin(j, q->rt1, a->ii);
    b->vx += mul(jx, b->im, 20), b->vy += mul(jy, b->im, 20), b->w += spin(j, q->rt2, b->ii);
}

static inline int live(const tt_phys *p, const tt_pair *c)
{
    const tt_body *a = &p->b[c->a], *b = &p->b[c->b];
    return !((a->fixed || a->asleep) && (b->fixed || b->asleep));
}

static void solve(tt_phys *p, int soft, int turn)
{
    for (int i = 0; i < p->nc + p->nr; i++) {
        tt_pair *c = pair(p, i);
        if (!live(p, c)) continue;
        tt_body *a = &p->b[c->a], *b = &p->b[c->b];
        int hard = a->fixed || b->fixed;
        for (int k = 0; k < c->n; k++) {                        /* the friction */
            tt_point *q = &c->p[k];
            int32_t most = (int32_t)(((int64_t)q->jn * c->fric) >> 8), j = q->jt - mul(speed_t(c, q, a, b), q->mt, 16);
            j = j > most ? most : j < -most ? -most : j;
            int32_t d = j - q->jt;
            q->jt = j;
            if (d) push_t(c, q, a, b, d);
        }
        for (int e = 0; e < c->n; e++) {                        /* each point first in turn: or a tower leans */
            tt_point *q = &c->p[c->n == 2 ? e ^ turn : e];
            int32_t v = speed_n(c, q, a, b), j;
            if (q->sep > 0) {                                   /* a gap: it may close it, no more */
                j = q->jn - mul(v + q->sep * (16 << SUB_SHIFT), q->mn, 16);
            } else if (soft && q->sep < -SLOP) {
                int32_t back = mul(q->sep + SLOP, hard ? HARD_RATE : SOFT_RATE, 12);
                if (back < -PUSH_MAX) back = -PUSH_MAX;
                j = q->jn - mul(mul(v + back, q->mn, 16), hard ? HARD_MASS : SOFT_MASS, 16) - mul(q->jn, hard ? HARD_KEEP : SOFT_KEEP, 16);
            } else {
                j = q->jn - mul(v, q->mn, 16);
            }
            if (j < 0) j = 0;
            int32_t d = j - q->jn;
            q->jn = j;
            if (j > q->peak) q->peak = j;
            if (d) push_n(c, q, a, b, d);
        }
    }
}

static void fall_asleep(tt_phys *p)
{
    int16_t up[TT_BODIES];
    int16_t least[TT_BODIES];
    int16_t points[TT_BODIES] = {0};
    int32_t lever[TT_BODIES];
    for (int i = 0; i < p->n; i++) {
        tt_body *b = &p->b[i];
        up[i] = (int16_t)i, least[i] = INT16_MAX;
        if (b->shape == TT_NONE || b->fixed || b->asleep) continue;
        if (absi(b->vx) > SLOW_V || absi(b->vy) > SLOW_V || absi(b->w) > SLOW_W) b->quiet = 0;
        else if (b->quiet < 1000) b->quiet++;
    }
    for (int i = 0; i < p->nr; i++) points[p->r[i].a] = (int16_t)(points[p->r[i].a] + 2), points[p->r[i].b] = (int16_t)(points[p->r[i].b] + 2);
    for (int i = 0; i < p->nc + p->nr; i++) {
        const tt_pair *c = pair(p, i);
        int a = c->a, b = c->b;
        if (i < p->nc) points[a] = (int16_t)(points[a] + c->n), points[b] = (int16_t)(points[b] + c->n), lever[a] = c->p[0].r1x, lever[b] = c->p[0].r2x;
        if (p->b[a].fixed || p->b[b].fixed) continue;
        while (up[a] != a) a = up[a] = up[up[a]];
        while (up[b] != b) b = up[b] = up[up[b]];
        if (a != b) up[a > b ? a : b] = (int16_t)(a > b ? b : a);
    }
    for (int i = 0; i < p->n; i++) {
        tt_body *b = &p->b[i];
        if (b->shape == TT_NONE || b->fixed || b->asleep) continue;
        int r = i;
        while (up[r] != r) r = up[r];
        if (b->shape == TT_BOX && !b->hinged && points[i] == 1 && b->quiet >= SLEEP_T)        /* on one corner, by chance: over it goes */
            b->quiet = 0, b->w += lever[i] > 0 ? -TIP_W : TIP_W;
        if (p->b[i].quiet < least[r]) least[r] = p->b[i].quiet;
    }
    for (int i = 0; i < p->n; i++) {
        tt_body *b = &p->b[i];
        if (b->shape == TT_NONE || b->fixed || b->asleep) continue;
        int r = i;
        while (up[r] != r) r = up[r];
        if (least[r] < SLEEP_T) continue;
        b->asleep = 1;
        b->vx = b->vy = b->w = 0;
    }
}

void tt_step(tt_phys *p)
{
    for (int i = 0; i < p->n; i++) p->b[i].knock = 0, p->b[i].knocker = -1;
    if (!tt_awake(p)) return;
    collide(p);
    ropes(p);
    for (int i = 0; i < p->nc + p->nr; i++) {                   /* what moves wakes what it touches */
        const tt_pair *c = pair(p, i);
        const tt_body *a = &p->b[c->a], *b = &p->b[c->b];
        if (a->fixed || b->fixed || a->asleep == b->asleep) continue;
        int near = i >= p->nc;
        for (int k = 0; k < c->n; k++) near |= c->p[k].sep < MARGIN;
        if (near) tt_wake(p, a->asleep ? c->a : c->b);
    }
    for (int i = 0; i < p->nc; i++) {
        tt_pair *c = &p->c[i];
        if (!live(p, c)) continue;
        for (int k = 0; k < c->n; k++) c->p[k].vn0 = speed_n(c, &c->p[k], &p->b[c->a], &p->b[c->b]), c->p[k].peak = 0;
    }
    for (int s = 0; s < SUBS; s++) {
        for (int i = 0; i < p->n; i++) {
            tt_body *b = &p->b[i];
            if (b->shape != TT_NONE && !b->fixed && !b->asleep && !b->hinged) b->vy += p->gravity >> SUB_SHIFT;
        }
        for (int i = 0; i < p->nc + p->nr; i++) {               /* the last step's pushes */
            tt_pair *c = pair(p, i);
            if (!live(p, c)) continue;
            for (int k = 0; k < c->n; k++) {
                push_n(c, &c->p[k], &p->b[c->a], &p->b[c->b], c->p[k].jn);
                push_t(c, &c->p[k], &p->b[c->a], &p->b[c->b], c->p[k].jt);
            }
        }
        solve(p, 1, s & 1);
        for (int i = 0; i < p->n; i++) {
            tt_body *b = &p->b[i];
            if (b->shape == TT_NONE || b->fixed || b->asleep) continue;
            b->x += (b->vx + (1 << 5)) >> (4 + SUB_SHIFT), b->y += (b->vy + (1 << 5)) >> (4 + SUB_SHIFT);
            b->a += (uint32_t)(int32_t)(((int64_t)b->w * 41722) >> 16);         /* rad Q28 / 4 -> 2^32 to a turn */
        }
        for (int i = 0; i < p->nc + p->nr; i++) {
            tt_pair *c = pair(p, i);
            if (!live(p, c)) continue;
            for (int k = 0; k < c->n; k++) c->p[k].sep += (speed_n(c, &c->p[k], &p->b[c->a], &p->b[c->b]) + (1 << 5)) >> (4 + SUB_SHIFT);
        }
        solve(p, 0, ~s & 1);
    }
    for (int i = 0; i < p->nc; i++) {                           /* the bounce, and who was knocked how hard */
        tt_pair *c = &p->c[i];
        if (!live(p, c)) continue;
        tt_body *a = &p->b[c->a], *b = &p->b[c->b];
        for (int k = 0; k < c->n; k++) {
            tt_point *q = &c->p[k];
            if (c->bounce && q->vn0 < -BOUNCE_V && q->peak > 0) {
                int32_t j = -mul(speed_n(c, q, a, b) + (int32_t)(((int64_t)q->vn0 * c->bounce) >> 8), q->mn, 16);
                if (j > 0) push_n(c, q, a, b, j);
            }
            if (q->peak > a->knock) a->knock = q->peak, a->knocker = c->b;
            if (q->peak > b->knock) b->knock = q->peak, b->knocker = c->a;
        }
    }
    for (int i = 0; i < p->n; i++) {
        tt_body *b = &p->b[i];
        if (b->shape == TT_NONE || b->fixed || b->asleep) continue;
        turn(b);
        if (b->hinged) b->w -= b->w / SWING_DAMP;
        else if (b->hung) b->vx -= b->vx / SWING_DAMP, b->vy -= b->vy / SWING_DAMP, b->w -= b->w / (SWING_DAMP / 4);
    }
    fall_asleep(p);
}
