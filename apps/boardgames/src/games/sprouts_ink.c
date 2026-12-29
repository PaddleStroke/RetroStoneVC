/*
 * Bud to Bud's pen (sprouts_ink.h). No SDL, nothing static: a menu card may draw on a thread of its own.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * How it never fails: the free paper is cut in triangles, the lines being sides of them (a constrained triangulation, on
 * coordinates rounded to 1/1024 so that every "which side" is exact). A way through the paper is then a row of
 * triangles, and a row of triangles that comes twice through none can always be drawn, however narrow. A move that cuts
 * its face in two must leave the right things on each side: each of them is first tied by a cut to its side of the
 * contour, away from the finger; what is left of the face is one piece without holes, and any way through it is right.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/sprouts_ink.h"

#define MAXV 5000
#define MAXT 10000
#define GRAIN 46.0                              /* the free paper's triangles, about so wide */
#define ROWS ((int)(INK_H / (0.87 * GRAIN)) + 1)
#define COLS ((int)(INK_W / GRAIN) + 1)
enum { FREE = -1, EDGE = 1000, CUT_L, CUT_R, STEM };    /* what a triangle's side is; else a line's number */

typedef struct {
    int nv, nt, last;
    ink_pt v[MAXV];
    int16_t bud[MAXV];                          /* the bud a point is, -1 */
    double ord[MAXV];                           /* a line's point: its place along the line */
    int vt[MAXV];                               /* a triangle that has it */
    int tv[MAXT][3], tn[MAXT][3];               /* corners, counterclockwise; the neighbour facing each corner */
    int16_t tl[MAXT][3];                        /* what the side facing each corner is */
    const bud_pos *p;
    const ink *k;
} mesh;

static double sq(double a) { return a * a; }
static double dist(ink_pt a, ink_pt b) { return sqrt(sq(a.x - b.x) + sq(a.y - b.y)); }
static ink_pt mid(ink_pt a, ink_pt b) { return (ink_pt){(a.x + b.x) / 2, (a.y + b.y) / 2}; }
static double orient(ink_pt a, ink_pt b, ink_pt c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }
static ink_pt grid(ink_pt a) { return (ink_pt){round(a.x * 1024) / 1024, round(a.y * 1024) / 1024}; }
static double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

/* the point of a..b nearest to q, how far along it is in *t */
static ink_pt nearest(ink_pt q, ink_pt a, ink_pt b, double *t)
{
    double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
    double u = l2 > 0 ? clampd(((q.x - a.x) * dx + (q.y - a.y) * dy) / l2, 0, 1) : 0;
    if (t) *t = u;
    return (ink_pt){a.x + u * dx, a.y + u * dy};
}
static double seg_dist(ink_pt q, ink_pt a, ink_pt b) { return dist(q, nearest(q, a, b, NULL)); }

/* ---- a line's points, its buds included: 0 .. n + 1 --------------------------------------------------------------- */
static int from_of(const bud_pos *p, int l) { return p->from[2 * l]; }
static int to_of(const bud_pos *p, int l) { return p->from[2 * l + 1]; }
static ink_pt line_at(const ink *k, const bud_pos *p, int l, int i)
{
    return i <= 0 ? k->bud[from_of(p, l)] : i > k->line[l].n ? k->bud[to_of(p, l)] : k->line[l].p[i - 1];
}

ink_pt ink_at(const ink *k, const bud_pos *p, int line, int i) { return line_at(k, p, line, i); }

/* ---- the triangles ------------------------------------------------------------------------------------------------ */
static int side_of(const mesh *m, int t, int nb)    /* which of t's sides touches triangle nb */
{
    return m->tn[t][0] == nb ? 0 : m->tn[t][1] == nb ? 1 : 2;
}
static int corner_at(const mesh *m, int t, int v)
{
    return m->tv[t][0] == v ? 0 : m->tv[t][1] == v ? 1 : m->tv[t][2] == v ? 2 : -1;
}

static void tri(mesh *m, int t, int a, int b, int c)
{
    m->tv[t][0] = a;
    m->tv[t][1] = b;
    m->tv[t][2] = c;
    m->vt[a] = m->vt[b] = m->vt[c] = t;
}
static void join(mesh *m, int t, int i, int nb, int tag, int was)   /* t's side i: the neighbour that knew `was` */
{
    m->tn[t][i] = nb;
    m->tl[t][i] = (int16_t)tag;
    if (nb >= 0 && was >= 0) m->tn[nb][side_of(m, nb, was)] = t;
}
static void meet(mesh *m, int t, int i, int u, int j, int tag)
{
    m->tn[t][i] = u;
    m->tn[u][j] = t;
    m->tl[t][i] = m->tl[u][j] = (int16_t)tag;
}

static int point(mesh *m, ink_pt q)
{
    int v = m->nv++;
    m->v[v] = q;
    m->bud[v] = -1;
    m->ord[v] = 0;
    return v;
}

static int split_tri(mesh *m, int t, ink_pt q)
{
    int a = m->tv[t][0], b = m->tv[t][1], c = m->tv[t][2], v = point(m, q), t1 = m->nt++, t2 = m->nt++;
    int nb = m->tn[t][1], nc = m->tn[t][2], lb = m->tl[t][1], lc = m->tl[t][2];
    int na = m->tn[t][0], la = m->tl[t][0];
    tri(m, t, v, b, c);
    tri(m, t1, v, c, a);
    tri(m, t2, v, a, b);
    join(m, t1, 0, nb, lb, t);
    join(m, t2, 0, nc, lc, t);
    m->tn[t][0] = na;
    m->tl[t][0] = (int16_t)la;
    meet(m, t, 1, t1, 2, FREE);
    meet(m, t, 2, t2, 1, FREE);
    meet(m, t1, 1, t2, 2, FREE);
    return v;
}

static double place(const mesh *m, int v, int l)    /* a point's place along line l */
{
    int b = m->bud[v];
    if (b < 0) return m->ord[v];
    if (l < EDGE) return b == from_of(m->p, l) ? -1 : 1e6;
    return -1;                                  /* a stem in two parts leaves its bud */
}

/* a new point q on t's side i, both triangles cut; the halves are what the side was */
static int split_side(mesh *m, int t, int i, ink_pt q)
{
    int a = m->tv[t][i], b = m->tv[t][(i + 1) % 3], c = m->tv[t][(i + 2) % 3], tag = m->tl[t][i], u = m->tn[t][i];
    int nb = m->tn[t][(i + 1) % 3], nc = m->tn[t][(i + 2) % 3], lb = m->tl[t][(i + 1) % 3], lc = m->tl[t][(i + 2) % 3];
    int v = point(m, q), t2 = m->nt++;
    if (tag != FREE) m->ord[v] = (place(m, b, tag) + place(m, c, tag)) / 2;
    int d = -1, ub = 0, uc = 0, kb = 0, kc = 0, j = 0;
    if (u >= 0) {
        j = side_of(m, u, t);
        d = m->tv[u][j];                        /* u is d, c, b */
        uc = m->tn[u][(j + 1) % 3];             /* facing c */
        kc = m->tl[u][(j + 1) % 3];
        ub = m->tn[u][(j + 2) % 3];
        kb = m->tl[u][(j + 2) % 3];
    }
    tri(m, t, v, c, a);
    tri(m, t2, v, a, b);
    m->tn[t][0] = nb;
    m->tl[t][0] = (int16_t)lb;
    join(m, t2, 0, nc, lc, t);
    meet(m, t, 1, t2, 2, FREE);
    if (u < 0) {
        m->tn[t][2] = m->tn[t2][1] = -1;
        m->tl[t][2] = m->tl[t2][1] = (int16_t)tag;
        return v;
    }
    int u2 = m->nt++;
    tri(m, u, v, b, d);
    tri(m, u2, v, d, c);
    m->tn[u][0] = uc;
    m->tl[u][0] = (int16_t)kc;
    join(m, u2, 0, ub, kb, u);
    meet(m, u, 1, u2, 2, FREE);
    meet(m, t2, 1, u, 2, tag);
    meet(m, t, 2, u2, 1, tag);
    return v;
}

/* t and its neighbour across side i: the other diagonal. t becomes (a, b, d), the neighbour (a, d, c) */
static void flip(mesh *m, int t, int i)
{
    int u = m->tn[t][i], j = side_of(m, u, t);
    int a = m->tv[t][i], b = m->tv[t][(i + 1) % 3], c = m->tv[t][(i + 2) % 3], d = m->tv[u][j];
    int nb = m->tn[t][(i + 1) % 3], lb = m->tl[t][(i + 1) % 3], nc = m->tn[t][(i + 2) % 3], lc = m->tl[t][(i + 2) % 3];
    int uc = m->tn[u][(j + 1) % 3], kc = m->tl[u][(j + 1) % 3], ub = m->tn[u][(j + 2) % 3], kb = m->tl[u][(j + 2) % 3];
    tri(m, t, a, b, d);
    tri(m, u, a, d, c);
    join(m, t, 0, uc, kc, u);
    m->tn[t][2] = nc;
    m->tl[t][2] = (int16_t)lc;
    m->tn[u][0] = ub;
    m->tl[u][0] = (int16_t)kb;
    join(m, u, 1, nb, lb, t);
    meet(m, t, 1, u, 2, FREE);
}

static int in_circle(ink_pt a, ink_pt b, ink_pt c, ink_pt d)
{
    double ax = a.x - d.x, ay = a.y - d.y, bx = b.x - d.x, by = b.y - d.y, cx = c.x - d.x, cy = c.y - d.y;
    double A = ax * ax + ay * ay, B = bx * bx + by * by, C = cx * cx + cy * cy;
    return ax * (by * C - B * cy) - ay * (bx * C - B * cx) + A * (bx * cy - by * cx) > 1e-3 * (A + B + C);
}

static void settle(mesh *m, int v)              /* the triangles round a new point made fat (Delaunay) */
{
    int stack[256], n = 0, t = m->vt[v], s = t;
    do {
        stack[n++] = t;
        t = m->tn[t][(corner_at(m, t, v) + 1) % 3];
    } while (t >= 0 && t != s && n < 200);
    if (t < 0)                                  /* a point of the sheet's edge: the other way round too */
        for (t = m->tn[s][(corner_at(m, s, v) + 2) % 3]; t >= 0 && n < 200; t = m->tn[t][(corner_at(m, t, v) + 2) % 3])
            stack[n++] = t;
    while (n) {
        t = stack[--n];
        int i = corner_at(m, t, v), u = i < 0 ? -1 : m->tn[t][i];
        if (u < 0 || m->tl[t][i] != FREE) continue;
        ink_pt d = m->v[m->tv[u][side_of(m, u, t)]];
        if (!in_circle(m->v[m->tv[t][0]], m->v[m->tv[t][1]], m->v[m->tv[t][2]], d)) continue;
        flip(m, t, i);
        if (n < 250) {
            stack[n++] = t;
            stack[n++] = u;
        }
    }
}

static int add(mesh *m, ink_pt q)               /* a point put in; -1: one is there already, or outside */
{
    int t = m->last;
    q = grid(q);
    if (m->nv >= MAXV - 400 || m->nt >= MAXT - 900) return -1;
    for (int guard = 0; guard < 4 * MAXT; guard++) {
        int on = -1, zeros = 0, go = -1;
        for (int i = 0; i < 3 && go < 0; i++) {
            int e = (i + guard) % 3;
            double o = orient(m->v[m->tv[t][(e + 1) % 3]], m->v[m->tv[t][(e + 2) % 3]], q);
            if (o < 0) go = e;
            if (o == 0) { on = e; zeros++; }
        }
        if (go >= 0) {
            if (m->tn[t][go] < 0) return -1;
            t = m->tn[t][go];
            continue;
        }
        if (zeros > 1) return -1;
        int v = zeros ? split_side(m, t, on, q) : split_tri(m, t, q);
        settle(m, v);
        m->last = m->vt[v];
        return v;
    }
    return -1;
}

/* the triangle with a -> b as its side (a, b counterclockwise in it) and that side; 0: not joined */
static int find_side(const mesh *m, int a, int b, int *t, int *i)
{
    int s = m->vt[a], x = s;
    for (int way = 1; way <= 2; way++) {
        x = s;
        do {
            int c = corner_at(m, x, a);
            if (m->tv[x][(c + 1) % 3] == b) { *t = x; *i = (c + 2) % 3; return 1; }
            if (m->tv[x][(c + 2) % 3] == b) { *t = x; *i = (c + 1) % 3; return 1; }
            x = m->tn[x][(c + way) % 3];
        } while (x >= 0 && x != s);
        if (x == s) return 0;
    }
    return 0;
}

static int tag_side(mesh *m, int a, int b, int tag)
{
    int t, i;
    if (!find_side(m, a, b, &t, &i)) return 0;
    m->tl[t][i] = (int16_t)tag;
    if (m->tn[t][i] >= 0) m->tl[m->tn[t][i]][side_of(m, m->tn[t][i], t)] = (int16_t)tag;
    return 1;
}

static int crosses(ink_pt a, ink_pt b, ink_pt c, ink_pt d)
{
    double o1 = orient(a, b, c), o2 = orient(a, b, d), o3 = orient(c, d, a), o4 = orient(c, d, b);
    return ((o1 > 0 && o2 < 0) || (o1 < 0 && o2 > 0)) && ((o3 > 0 && o4 < 0) || (o3 < 0 && o4 > 0));
}

static int force(mesh *m, int a, int b, int tag)   /* a..b made a side: the diagonals across it flipped away */
{
    if (tag_side(m, a, b, tag)) return 1;
    int q[1024][2], h = 0, n = 0;
    ink_pt A = m->v[a], B = m->v[b];
    int s = m->vt[a], x = s, t = -1, i = 0;     /* the triangle at a that a..b leaves through */
    for (int way = 1; way <= 2 && t < 0; way++) {
        x = s;
        do {
            int c = corner_at(m, x, a);
            if (crosses(A, B, m->v[m->tv[x][(c + 1) % 3]], m->v[m->tv[x][(c + 2) % 3]])) { t = x; i = c; break; }
            x = m->tn[x][(c + way) % 3];
        } while (x >= 0 && x != s);
    }
    while (t >= 0 && n < 1000) {                /* all the sides it crosses */
        if (m->tl[t][i] != FREE) return 0;
        q[n][0] = m->tv[t][(i + 1) % 3];
        q[n++][1] = m->tv[t][(i + 2) % 3];
        int u = m->tn[t][i], j = side_of(m, u, t);
        if (m->tv[u][j] == b) break;
        t = -1;
        for (int e = 1; e <= 2; e++) {
            int f = (j + e) % 3;
            if (crosses(A, B, m->v[m->tv[u][(f + 1) % 3]], m->v[m->tv[u][(f + 2) % 3]])) { t = u; i = f; }
        }
    }
    for (int guard = 0; n && guard < 20000; guard++) {
        int c = q[h][0], d = q[h][1];
        h = (h + 1) % 1024;
        n--;
        if (!find_side(m, c, d, &t, &i)) continue;
        int u = m->tn[t][i], e = m->tv[t][i], f = m->tv[u][side_of(m, u, t)];
        int again = !crosses(m->v[e], m->v[f], m->v[c], m->v[d]);
        if (!again) {
            flip(m, t, i);
            if (e == a || e == b || f == a || f == b || !crosses(A, B, m->v[e], m->v[f])) continue;
            c = e;
            d = f;
        }
        q[(h + n) % 1024][0] = c;
        q[(h + n) % 1024][1] = d;
        n++;
    }
    return tag_side(m, a, b, tag);
}

#define BUD_V 4                                 /* the sheet's corners, then the buds, then the lines' points */
static mesh *mesh_new(const ink *k, const bud_pos *p, int grain)
{
    mesh *m = malloc(sizeof *m);
    if (!m) return NULL;
    m->nv = m->last = 0;
    m->p = p;
    m->k = k;
    static const double C[4][2] = {{0, 0}, {INK_W, 0}, {INK_W, INK_H}, {0, INK_H}};
    for (int i = 0; i < 4; i++) point(m, (ink_pt){C[i][0], C[i][1]});
    m->nt = 2;
    tri(m, 0, 0, 1, 2);
    tri(m, 1, 0, 2, 3);
    m->tn[0][0] = m->tn[0][2] = m->tn[1][0] = m->tn[1][1] = -1;
    m->tl[0][0] = m->tl[0][2] = m->tl[1][0] = m->tl[1][1] = EDGE;
    meet(m, 0, 1, 1, 2, FREE);
    int base[BUD_LINES], nl = 2 * p->moves;
    for (int s = 0; s < p->spots; s++) {
        int v = add(m, k->bud[s]);
        if (v < 0) { free(m); return NULL; }
        m->bud[v] = (int16_t)s;
    }
    for (int l = 0; l < nl; l++) {
        base[l] = m->nv;
        for (int i = 0; i < k->line[l].n; i++) {
            int v = add(m, k->line[l].p[i]);
            if (v < 0) { free(m); return NULL; }
            m->ord[v] = i;
        }
    }
    if (grain) {
        for (double x = GRAIN; x < INK_W - 10; x += GRAIN) {
            add(m, (ink_pt){x, 0});
            add(m, (ink_pt){x, INK_H});
        }
        for (double y = GRAIN; y < INK_H - 10; y += GRAIN) {
            add(m, (ink_pt){0, y});
            add(m, (ink_pt){INK_W, y});
        }
        ink_pt q[ROWS][COLS];
        uint8_t clear[ROWS][COLS];              /* no line near: each line looks at the points round it only */
        for (int r = 0; r < ROWS; r++)
            for (int c = 0; c < COLS; c++) {
                double x = ((r & 1 ? 1.05 : 0.55) + c) * GRAIN, y = (0.7 + 0.87 * r) * GRAIN;
                q[r][c] = (ink_pt){x + 5 * sin(3.1 * x + y), y + 5 * cos(2.3 * y + x)};
                clear[r][c] = x < INK_W - 0.4 * GRAIN && y < INK_H - 0.4 * GRAIN;
                for (int s = 0; s < p->spots && clear[r][c]; s++) clear[r][c] = dist(q[r][c], k->bud[s]) > 0.5 * GRAIN;
            }
        for (int l = 0; l < nl; l++)
            for (int i = 0; i <= k->line[l].n; i++) {
                ink_pt a = line_at(k, p, l, i), b = line_at(k, p, l, i + 1);
                double far = 0.4 * GRAIN + 6;   /* (a point is up to 5 off its place) */
                int r0 = (int)fmax(0, (fmin(a.y, b.y) - far) / (0.87 * GRAIN) - 0.8);
                int r1 = (int)fmin(ROWS - 1, (fmax(a.y, b.y) + far) / (0.87 * GRAIN) - 0.8);
                int c0 = (int)fmax(0, (fmin(a.x, b.x) - far) / GRAIN - 1.05);
                int c1 = (int)fmin(COLS - 1, (fmax(a.x, b.x) + far) / GRAIN - 0.55);
                for (int r = r0; r <= r1; r++)
                    for (int c = c0; c <= c1; c++)
                        if (clear[r][c]) clear[r][c] = seg_dist(q[r][c], a, b) > 0.4 * GRAIN;
            }
        for (int r = 0; r < ROWS; r++)
            for (int c = 0; c < COLS; c++)
                if (clear[r][c]) add(m, q[r][c]);
    }
    for (int l = 0; l < nl; l++)
        for (int i = 0; i <= k->line[l].n; i++)
            if (!force(m, i ? base[l] + i - 1 : BUD_V + from_of(p, l),
                       i < k->line[l].n ? base[l] + i : BUD_V + to_of(p, l), l)) { free(m); return NULL; }
    return m;
}

/* another one like it, to cut up: m, or a new one when m is NULL */
static mesh *mesh_like(const mesh *m, const ink *k, const bud_pos *p)
{
    if (!m) return mesh_new(k, p, 1);
    mesh *c = malloc(sizeof *c);
    if (!c) return NULL;
    size_t v = (size_t)m->nv, t = (size_t)m->nt;
    c->nv = m->nv;
    c->nt = m->nt;
    c->last = m->last;
    c->p = p;
    c->k = k;
    memcpy(c->v, m->v, v * sizeof m->v[0]);
    memcpy(c->bud, m->bud, v * sizeof m->bud[0]);
    memcpy(c->ord, m->ord, v * sizeof m->ord[0]);
    memcpy(c->vt, m->vt, v * sizeof m->vt[0]);
    memcpy(c->tv, m->tv, t * sizeof m->tv[0]);
    memcpy(c->tn, m->tn, t * sizeof m->tn[0]);
    memcpy(c->tl, m->tl, t * sizeof m->tl[0]);
    return c;
}

static ink_pt centre(const mesh *m, int t)
{
    ink_pt a = m->v[m->tv[t][0]], b = m->v[m->tv[t][1]], c = m->v[m->tv[t][2]];
    return (ink_pt){(a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3};
}
static ink_pt side_mid(const mesh *m, int t, int i) { return mid(m->v[m->tv[t][(i + 1) % 3]], m->v[m->tv[t][(i + 2) % 3]]); }

/* the dart whose left t lies on, along its side i (a line's) */
static int dart_at(const mesh *m, int t, int i)
{
    int l = m->tl[t][i];
    return 2 * l + (place(m, m->tv[t][(i + 1) % 3], l) > place(m, m->tv[t][(i + 2) % 3], l));
}

/* the triangles of a corner of point v: after its side `tag` counterclockwise to its next line (tag FREE: all) */
static int fan(const mesh *m, int v, int tag, int *out, int cap)
{
    int s = m->vt[v], t = s, n = 0;
    if (tag != FREE)
        for (int g = 0; g < 400 && m->tl[t][(corner_at(m, t, v) + 2) % 3] != tag; g++)
            t = m->tn[t][(corner_at(m, t, v) + 1) % 3];
    s = t;
    do {
        if (n < cap) out[n++] = t;
        int i = (corner_at(m, t, v) + 1) % 3;
        if (m->tl[t][i] != FREE) break;
        t = m->tn[t][i];
    } while (t != s);
    return n;
}
static int corner_fan(const mesh *m, int s, int corner, int *out, int cap)
{
    return fan(m, BUD_V + s, corner < 0 ? FREE : corner >> 1, out, cap);
}
/* the corner of bud s that triangle t lies in */
static int corner_of(const mesh *m, int t, int s)
{
    for (int g = 0, x = t; g < 400; g++) {
        int i = (corner_at(m, x, BUD_V + s) + 2) % 3;
        if (m->tl[x][i] != FREE) return 2 * m->tl[x][i] + (from_of(m->p, m->tl[x][i]) != s);
        x = m->tn[x][i];
        if (x == t) break;
    }
    return -1;
}

/* ---- the cheapest way ---------------------------------------------------------------------------------------------- */
typedef struct { double d; int t; } hitem;
typedef struct { hitem *a; int n, cap; } heap;
static void hpush(heap *h, double d, int t)
{
    if (h->n >= h->cap) return;
    int i = h->n++;
    for (; i && h->a[(i - 1) / 2].d > d; i = (i - 1) / 2) h->a[i] = h->a[(i - 1) / 2];
    h->a[i] = (hitem){d, t};
}
static hitem hpop(heap *h)
{
    hitem r = h->a[0], x = h->a[--h->n];
    int i = 0;
    for (;;) {
        int c = 2 * i + 1;
        if (c >= h->n) break;
        if (c + 1 < h->n && h->a[c + 1].d < h->a[c].d) c++;
        if (h->a[c].d >= x.d) break;
        h->a[i] = h->a[c];
        i = c;
    }
    if (h->n) h->a[i] = x;
    return r;
}

typedef struct { ink_pt p[INK_WAY + 2]; int n; } guide;     /* the way a finger went: a few points, its buds included */
static double guide_dist(const guide *g, ink_pt q)
{
    double d = 1e9;
    for (int i = 0; i + 1 < g->n; i++) d = fmin(d, seg_dist(q, g->p[i], g->p[i + 1]));
    return d;
}

/* from the triangles src to one marked in goal: the row of triangles in path, how many (0: none). near: drawn to the
 * guide (1) or away from it (-1). field: the cost to each triangle (goal NULL: all of them). */
static int route(const mesh *m, const int *src, int ns, const uint8_t *goal, const guide *g, int near, int *path,
                 double *cost, double *field)
{
    double *d = malloc(sizeof(double) * (size_t)m->nt);
    int *up = malloc(sizeof(int) * (size_t)m->nt), n = 0, end = -1;
    heap h = {malloc(sizeof(hitem) * (size_t)(4 * m->nt + 8)), 0, 4 * m->nt + 8};
    if (d && up && h.a) {
        for (int t = 0; t < m->nt; t++) d[t] = 1e18;
        for (int i = 0; i < ns; i++) { d[src[i]] = 0; up[src[i]] = -1; hpush(&h, 0, src[i]); }
        while (h.n && end < 0) {
            hitem x = hpop(&h);
            if (x.d > d[x.t]) continue;
            if (goal && goal[x.t]) { end = x.t; break; }
            for (int i = 0; i < 3; i++) {
                if (m->tl[x.t][i] != FREE) continue;
                int u = m->tn[x.t][i];
                ink_pt q = side_mid(m, x.t, i);
                double wide = dist(m->v[m->tv[x.t][(i + 1) % 3]], m->v[m->tv[x.t][(i + 2) % 3]]);
                double w = 1 + 30 / (wide + 3);
                if (g) w *= near > 0 ? 1 + sq(guide_dist(g, q) / 30) : 1 + 12 * exp(-sq(guide_dist(g, q) / 60));
                double e = x.d + w * (dist(centre(m, x.t), q) + dist(q, centre(m, u))) + 0.01;
                if (e < d[u]) { d[u] = e; up[u] = x.t; hpush(&h, e, u); }
            }
        }
        if (end >= 0) {
            if (cost) *cost = d[end];
            for (int t = end; t >= 0; t = up[t]) n++;
            for (int t = end, i = n; t >= 0; t = up[t]) path[--i] = t;
        }
        if (field) memcpy(field, d, sizeof(double) * (size_t)m->nt);
    }
    free(d);
    free(up);
    free(h.a);
    return n;
}

/* ---- a stem laid through a row of triangles ------------------------------------------------------------------------ */
typedef struct { int v, a, b; } tip;            /* an end: a point, or (v -1) the middle of the side a..b */

static int shared(const mesh *m, int t, int u, int *a, int *b)
{
    int i = side_of(m, t, u);
    *a = m->tv[t][(i + 1) % 3];
    *b = m->tv[t][(i + 2) % 3];
    return i;
}

/* an end at a point: the triangles that only turn round it are left out */
static int trim(const mesh *m, int *path, int n, int v0, int v1)
{
    int a, b, k = 0;
    while (k + 1 < n && (shared(m, path[k], path[k + 1], &a, &b), a == v0 || b == v0)) k++;
    n -= k;
    memmove(path, path + k, sizeof(int) * (size_t)n);
    while (n > 1 && (shared(m, path[n - 2], path[n - 1], &a, &b), a == v1 || b == v1)) n--;
    return n;
}

static int lay(mesh *m, int *path, int n, tip from, tip to, int tag, ink_pt *way, int cap)
{
    int count = 0, prev, t, i;
    if (from.v >= 0 || to.v >= 0) n = trim(m, path, n, from.v, to.v);
    int (*q)[2] = malloc(sizeof(int[2]) * (size_t)(n + 1));
    if (!q) return 0;
    for (int j = 0; j + 1 < n; j++) shared(m, path[j], path[j + 1], &q[j][0], &q[j][1]);
    if (from.v >= 0) prev = from.v;
    else {
        find_side(m, from.a, from.b, &t, &i);
        prev = split_side(m, t, i, side_mid(m, t, i));
    }
    int alone = n == 1 && from.v >= 0 && to.v >= 0;     /* both ends in one triangle: through its middle */
    for (int j = 0; j < n - 1 + alone; j++) {
        int v;
        if (alone) v = split_tri(m, path[0], centre(m, path[0]));
        else {
            find_side(m, q[j][0], q[j][1], &t, &i);
            v = split_side(m, t, i, side_mid(m, t, i));
        }
        m->ord[v] = count + 1;
        tag_side(m, prev, v, tag);
        prev = v;
        if (way && count < cap) way[count] = m->v[v];
        count++;
    }
    if (to.v >= 0) tag_side(m, prev, to.v, tag);
    else {
        find_side(m, to.a, to.b, &t, &i);
        tag_side(m, prev, split_side(m, t, i, side_mid(m, t, i)), tag);
    }
    free(q);
    return count < cap ? count : cap;
}

/* ---- a stem that cuts its face, each thing on its side ------------------------------------------------------------- */
typedef struct {
    int8_t dart[BUD_DARTS], lone[BUD_SPOTS], edge;      /* 1: tied to the left, 2: to the right; 0: not yet */
} sides;

static int side_side(const mesh *m, const sides *s, int t, int i)
{
    int l = m->tl[t][i];
    if (l == FREE) return 0;
    if (l == CUT_L) return 1;
    if (l == CUT_R) return 2;
    if (l == EDGE) return s->edge;
    if (l == STEM) {                            /* its own two sides: from the bud on */
        double a = m->ord[m->tv[t][(i + 1) % 3]], b = m->ord[m->tv[t][(i + 2) % 3]];
        if (m->bud[m->tv[t][(i + 1) % 3]] >= 0) a = -1;
        if (m->bud[m->tv[t][(i + 2) % 3]] >= 0) b = -1;
        return a < b ? 1 : 2;
    }
    return s->dart[dart_at(m, t, i)];
}

/* one contour of a face (its name; -1: the sheet's edge) tied to a side */
static int tie(mesh *m, sides *s, int face, int contour, int side, const guide *g, double *cost)
{
    const bud_pos *p = m->p;
    int *src = malloc(sizeof(int) * 2 * (size_t)m->nt), *path = src ? src + m->nt : NULL, ns = 0, n = 0;
    uint8_t *goal = calloc((size_t)m->nt, 1);
    int lone = contour >= 0 && !p->deg[contour];
    uint8_t mine[BUD_DARTS] = {0};
    if (contour >= 0 && !lone)
        for (int d = 0; d < 4 * p->moves; d++) mine[d] = p->face[d] == face && bud_contour(p, p->from[d], d) == contour;
    if (src && goal) {
        if (lone) ns = fan(m, BUD_V + contour, FREE, src, m->nt);
        for (int t = 0; t < m->nt; t++)
            for (int i = 0; i < 3; i++) {
                int l = m->tl[t][i];
                if (l == FREE) continue;
                if (side_side(m, s, t, i) == side) goal[t] = 1;
                if (!lone && (contour < 0 ? l == EDGE : l < EDGE && mine[dart_at(m, t, i)]) && (!ns || src[ns - 1] != t))
                    src[ns++] = t;
            }
        double c = 0;
        n = route(m, src, ns, goal, g, -1, path, &c, NULL);
        if (cost) *cost += 0.2 * c;
    }
    if (n) {
        tip a = {-1, 0, 0}, b = {-1, 0, 0};
        for (int i = 0; i < 3; i++) {
            int l = m->tl[path[0]][i], t = path[n - 1];
            if (!lone && (contour < 0 ? l == EDGE : l < EDGE && l >= 0 && mine[dart_at(m, path[0], i)])) {
                a.a = m->tv[path[0]][(i + 1) % 3];
                a.b = m->tv[path[0]][(i + 2) % 3];
            }
            if (m->tl[t][i] != FREE && side_side(m, s, t, i) == side) {
                b.a = m->tv[t][(i + 1) % 3];
                b.b = m->tv[t][(i + 2) % 3];
            }
        }
        if (lone) a.v = BUD_V + contour;
        lay(m, path, n, a, b, side == 1 ? CUT_L : CUT_R, NULL, 0);
        if (contour < 0) s->edge = (int8_t)side;
        else if (lone) s->lone[contour] = (int8_t)side;
        for (int d = 0; d < BUD_DARTS; d++)
            if (mine[d]) s->dart[d] = (int8_t)side;
    }
    free(src);
    free(goal);
    return n > 0;
}

/* the ring's far point: by the guide's middle, or in the free, not far from the bud */
static int far_triangle(const mesh *m, const int *f, int nf, const guide *g)
{
    double *d = malloc(sizeof(double) * (size_t)m->nt), best = -1e18;
    int r = f[0];
    if (!d) return r;
    route(m, f, nf, NULL, NULL, 0, NULL, NULL, d);
    ink_pt aim = {0, 0};
    if (g) {
        double len = 0, run = 0;
        for (int i = 0; i + 1 < g->n; i++) len += dist(g->p[i], g->p[i + 1]);
        for (int i = 0; i + 1 < g->n; i++) {
            double l = dist(g->p[i], g->p[i + 1]);
            if (l > 0 && run <= len / 2 && run + l >= len / 2) {
                double u = (len / 2 - run) / l;
                aim = (ink_pt){g->p[i].x + u * (g->p[i + 1].x - g->p[i].x), g->p[i].y + u * (g->p[i + 1].y - g->p[i].y)};
            }
            run += l;
        }
    }
    for (int t = 0; t < m->nt; t++) {
        if (d[t] > 1e17) continue;
        ink_pt c = centre(m, t);
        double v;
        if (g) v = -dist(c, aim);
        else {
            double clear = 90;
            for (int b = 0; b < m->p->spots; b++) clear = fmin(clear, dist(c, m->k->bud[b]));
            for (int i = BUD_V + m->p->spots; i < m->nv && clear > 5; i++)
                if (m->ord[i] > 0) clear = fmin(clear, dist(c, m->v[i]));
            v = fmin(d[t], 220) + clear - 0.1 * fmax(0, d[t] - 220);
        }
        if (v > best) { best = v; r = t; }
    }
    free(d);
    return r;
}

/* the move mv through m (which is used up): the stem's points between its buds */
static int cut_way(mesh *m, bud_move mv, int edge_left, const guide *g, ink_pt *way, int cap, double *cost)
{
    const bud_pos *p = m->p;
    sides s;
    memset(&s, 0, sizeof s);
    *cost = 0;
    int f[400], nf, n = 0, start = BUD_V + mv.a, *path = NULL;
    uint32_t others = bud_contours(p, bud_face(p, mv.a, mv.ca)) & ~(1u << bud_contour(p, mv.a, mv.ca));
    if (mv.a == mv.b) {                         /* a ring: first a shoot, then from its tip back round what it holds */
        nf = corner_fan(m, mv.a, mv.ca, f, 400);
        int far = far_triangle(m, f, nf, g);
        int tipv = split_tri(m, far, centre(m, far));
        m->ord[tipv] = 1e6;
        if (mv.ca >= 0)
            for (int d = mv.ca, first = 1; first || d != mv.ca; d = bud_on(p, d), first = 0) s.dart[d] = 2;
        uint8_t *goal = calloc((size_t)m->nt, 1);
        path = malloc(sizeof(int) * (size_t)m->nt);
        if (!goal || !path) { free(goal); free(path); return 0; }
        int e[400], ne = fan(m, tipv, FREE, e, 400);
        for (int i = 0; i < ne; i++) goal[e[i]] = 1;
        nf = corner_fan(m, mv.a, mv.ca, f, 400);
        int k = route(m, f, nf, goal, g, g ? 1 : 0, path, NULL, NULL);
        free(goal);
        if (!k) { free(path); return 0; }
        n = lay(m, path, k, (tip){start, 0, 0}, (tip){tipv, 0, 0}, STEM, way, cap - 4);
        free(path);
        m->ord[tipv] = 1e6;
        way[n++] = m->v[tipv];
        start = tipv;
    } else {
        for (int d = mv.cb; d != mv.ca; d = bud_on(p, d)) s.dart[d] = 1;
        for (int d = mv.ca; d != mv.cb; d = bud_on(p, d)) s.dart[d] = 2;
    }
    int face = bud_face(p, mv.a, mv.ca);
    tie(m, &s, face, -1, edge_left ? 1 : 2, g, cost);     /* (nothing to tie in a face the sheet's edge is not in) */
    for (int c = 0; c < p->spots; c++)
        if (others >> c & 1 && !tie(m, &s, face, c, mv.left >> c & 1 ? 1 : 2, g, cost)) return 0;
    uint8_t *goal = calloc((size_t)m->nt, 1);
    path = malloc(sizeof(int) * (size_t)m->nt);
    int k = 0, e[400], ne;
    if (goal && path) {
        double c = 0;
        ne = mv.a == mv.b ? fan(m, BUD_V + mv.a, STEM, e, 400) : corner_fan(m, mv.b, mv.cb, e, 400);
        for (int i = 0; i < ne; i++) goal[e[i]] = 1;
        nf = mv.a == mv.b ? fan(m, start, STEM, f, 400) : corner_fan(m, mv.a, mv.ca, f, 400);
        k = route(m, f, nf, goal, g, g ? 1 : 0, path, &c, NULL);
        *cost += c;
        if (k) n += lay(m, path, k, (tip){start, 0, 0}, (tip){BUD_V + mv.b, 0, 0}, CUT_L, way + n, cap - n);
    }
    free(goal);
    free(path);
    return k ? n : 0;
}

/* ---- what a way means ---------------------------------------------------------------------------------------------- */
static int inside(const ink_pt *q, int n, ink_pt a)     /* even or odd */
{
    int in = 0;
    for (int i = 0, j = n - 1; i < n; j = i++)
        if ((q[i].y > a.y) != (q[j].y > a.y)) {
            double o = orient(q[j], q[i], a);
            if ((o > 0) == (q[i].y > q[j].y)) in ^= 1;
        }
    return in;
}

/* the move that a row of triangles from bud a to bud b draws, and the side the sheet's edge falls on; crossing itself
 * is all right (each thing is on the side it is on after an even or an odd number of turns) */
static int meaning(const mesh *m, const int *path, int n, int a, int b, bud_move *mv, int *edge_left)
{
    const bud_pos *p = m->p;
    const ink *k = m->k;
    memset(mv, 0, sizeof *mv);
    mv->a = (int8_t)a;
    mv->b = (int8_t)b;
    mv->ca = (int8_t)corner_of(m, path[0], a);
    mv->cb = (int8_t)corner_of(m, path[n - 1], b);
    *edge_left = 0;
    if (!bud_check(p, mv)) return 0;
    if (!mv->same) return 1;
    int cap = n + 2 + BUD_LINES * (INK_POINTS + 1), c = 0;
    ink_pt *q = malloc(sizeof(ink_pt) * (size_t)cap), ref = {-1, -1};
    if (!q) return 0;
    q[c++] = k->bud[a];
    for (int i = 0; i + 1 < n; i++) q[c++] = side_mid(m, path[i], side_of(m, path[i], path[i + 1]));
    if (a != b) {
        q[c++] = k->bud[b];
        for (int d = mv->cb; d != mv->ca; d = bud_on(p, d))
            for (int i = 1, l = d >> 1, e = k->line[l].n + 1; i <= e; i++) q[c++] = line_at(k, p, l, d & 1 ? e - i : i);
        int l = mv->ca >> 1, e = k->line[l].n + 1;
        ink_pt u = line_at(k, p, l, mv->ca & 1 ? e : 0), w = line_at(k, p, l, mv->ca & 1 ? e - 1 : 1);
        double h = dist(u, w);
        ref = mid(u, w);                        /* just left of the right side's first line */
        ref.x -= 0.004 * (w.y - u.y) / h;
        ref.y += 0.004 * (w.x - u.x) / h;
    } else if (mv->ca >= 0) ref = k->bud[p->from[mv->ca ^ 1]];
    int right = inside(q, c, ref);
    uint32_t others = bud_contours(p, bud_face(p, a, mv->ca)) & ~(1u << bud_contour(p, a, mv->ca));
    for (int s = 0; s < p->spots; s++)
        if (others >> s & 1 && inside(q, c, k->bud[s]) != right) mv->left |= 1u << s;
    *edge_left = right;
    free(q);
    return 1;
}

/* ---- a finger's trace: the cheapest legal way beside it ------------------------------------------------------------- */
#define STRIDE 26.0                             /* a sample every so far */
#define LAYERS 420
struct ink_trace {
    ink k;
    bud_pos p;
    mesh *m;
    int from, n, nt;
    ink_pt at[LAYERS + 1];
    ink_pt tip;                                 /* where the finger is, between two samples */
    double *d, *e;                              /* the cost to each triangle, now; the trial's */
    ink_pt *c;                                  /* the triangles' centres */
    uint8_t *up;                                /* a sample's row: how each triangle was reached: from its neighbour i,
                                                 * or 3, from the sample before, on the spot */
    hitem *h;
    struct { int u; double w; } (*near)[3];     /* the triangles beside each (-1: a line between), how far: STRIDEs */
    double *q2;                                 /* from the sample to each centre, squared */
};

/* the cost of going on from triangle x to the one beside it, i; -1: no way there */
static double onward(const ink_trace *t, int x, int i, double d)
{
    int u = t->near[x][i].u;
    return u < 0 ? -1 : d + t->near[x][i].w * (0.45 + t->q2[u] / sq(90)) + 0.001;
}

static void layer(ink_trace *t, ink_pt q, uint8_t *up, const double *from, double *d)
{
    heap h = {t->h, 0, 6 * t->nt};
    double low = 1e18, e;
    for (int i = 0; i < t->nt; i++) {
        up[i] = 3;
        t->q2[i] = sq(t->c[i].x - q.x) + sq(t->c[i].y - q.y);
        d[i] = from[i] > 1e17 ? 1e18 : from[i] + t->q2[i] / sq(34);
        if (d[i] < low) low = d[i];
    }
    for (int x = 0; x < t->nt; x++)             /* the hopeless ones walk no further, nor those that help no neighbour */
        if (d[x] < low + 90)
            for (int i = 0; i < 3; i++)
                if ((e = onward(t, x, i, d[x])) >= 0 && e < d[t->near[x][i].u]) { hpush(&h, d[x], x); break; }
    while (h.n) {
        hitem x = hpop(&h);
        if (x.d > d[x.t]) continue;
        for (int i = 0; i < 3; i++) {
            int u = t->near[x.t][i].u;
            if ((e = onward(t, x.t, i, x.d)) < 0 || e >= d[u]) continue;
            d[u] = e;
            up[u] = (uint8_t)side_of(t->m, u, x.t);
            hpush(&h, e, u);
        }
    }
}

/* corner -2: any; like: the drawing's triangles when they are known, or NULL */
static ink_trace *trace_new(const ink *k, const bud_pos *p, int from, int corner, const mesh *like)
{
    ink_trace *t = calloc(1, sizeof *t);
    if (!t) return NULL;
    t->k = *k;
    t->p = *p;
    t->from = from;
    t->m = mesh_like(like, &t->k, &t->p);
    if (!t->m) { free(t); return NULL; }
    t->nt = t->m->nt;
    size_t n = (size_t)t->nt;
    t->d = malloc(n * sizeof(double));
    t->e = malloc(n * sizeof(double));
    t->c = malloc(n * sizeof(ink_pt));
    t->up = malloc(n * (LAYERS + 1));
    t->h = malloc(6 * n * sizeof(hitem));
    t->near = malloc(n * sizeof *t->near);
    t->q2 = malloc(n * sizeof(double));
    if (!t->d || !t->e || !t->c || !t->up || !t->h || !t->near || !t->q2) { ink_trace_free(t); return NULL; }
    for (int i = 0; i < t->nt; i++) { t->e[i] = 1e18; t->c[i] = centre(t->m, i); }
    for (int i = 0; i < t->nt; i++)
        for (int j = 0; j < 3; j++) {
            int u = t->near[i][j].u = t->m->tl[i][j] == FREE ? t->m->tn[i][j] : -1;
            t->near[i][j].w = u < 0 ? 0 : dist(t->c[i], t->c[u]) / STRIDE;
        }
    int f[400], c[3], nc = bud_corners(p, from, c);
    if (corner > -2) { c[0] = corner; nc = 1; }
    for (int i = 0; i < nc; i++)
        for (int j = corner_fan(t->m, from, c[i], f, 400); j--;) t->e[f[j]] = 0;
    t->at[0] = t->tip = k->bud[from];
    layer(t, t->at[0], t->up, t->e, t->d);
    t->n = 1;
    return t;
}
ink_trace *ink_trace_new(const ink *k, const bud_pos *p, int from) { return trace_new(k, p, from, -2, NULL); }

void ink_trace_free(ink_trace *t)
{
    if (!t) return;
    free(t->m);
    free(t->d);
    free(t->e);
    free(t->c);
    free(t->up);
    free(t->h);
    free(t->near);
    free(t->q2);
    free(t);
}

void ink_trace_to(ink_trace *t, double x, double y)
{
    t->tip = (ink_pt){clampd(x, 5, INK_W - 5), clampd(y, 5, INK_H - 5)};
    for (;;) {
        ink_pt a = t->at[t->n - 1];
        double l = dist(a, t->tip);
        if (l < STRIDE || t->n >= LAYERS) return;
        ink_pt q = {a.x + (t->tip.x - a.x) * STRIDE / l, a.y + (t->tip.y - a.y) * STRIDE / l};
        layer(t, q, t->up + (size_t)t->n * (size_t)t->nt, t->d, t->e);
        double *s = t->d;
        t->d = t->e;
        t->e = s;
        t->at[t->n++] = q;
    }
}

/* back from triangle `end` of sample `last`: the row of triangles, without its there-and-backs; *off the farthest a
 * sample is from its triangle */
static int walk_back(const ink_trace *t, int end, int last, int **out, double *off)
{
    int cap = 256, n = 0, x = end, *r = malloc(sizeof(int) * (size_t)cap);
    *off = 0;
    for (int s = last; r && s >= 0;) {
        if (!n || r[n - 1] != x) {
            if (n > 1 && r[n - 2] == x) n--;
            else {
                if (n == cap) {
                    int *b = realloc(r, sizeof(int) * (size_t)(cap *= 2));
                    if (!b) { free(r); return 0; }
                    r = b;
                }
                r[n++] = x;
            }
        }
        int u = t->up[(size_t)s * (size_t)t->nt + (size_t)x];
        if (u == 3) {
            *off = fmax(*off, dist(t->c[x], t->at[s]));
            s--;
        } else x = t->m->tn[x][u];
    }
    if (!r) return 0;
    for (int i = 0; i < n / 2; i++) { int s = r[i]; r[i] = r[n - 1 - i]; r[n - 1 - i] = s; }
    *out = r;
    return n;
}

/* the way if it ended at bud `to` (corner -2: any) now */
static int ends_at(ink_trace *t, int to, int corner, int **path, double *off)
{
    int f[400], c[3], nc = bud_corners(&t->p, to, c), best = -1;
    if (corner > -2) { c[0] = corner; nc = 1; }
    t->at[t->n] = t->k.bud[to];
    layer(t, t->at[t->n], t->up + (size_t)t->n * (size_t)t->nt, t->d, t->e);
    for (int i = 0; i < nc; i++)
        for (int j = corner_fan(t->m, to, c[i], f, 400); j--;)
            if (t->e[f[j]] < 1e17 && (best < 0 || t->e[f[j]] < t->e[best])) best = f[j];
    if (best < 0) return 0;
    int n = walk_back(t, best, t->n, path, off);
    return n ? trim(t->m, *path, n, BUD_V + t->from, BUD_V + to) : 0;
}

int ink_trace_way(ink_trace *t, ink_pt *out, int cap, double *off)
{
    int best = 0, *path = NULL;
    double far, low = 1e18;
    for (int i = 0; i < t->nt; i++) {
        double v = t->d[i] + (sq(t->c[i].x - t->tip.x) + sq(t->c[i].y - t->tip.y)) / sq(12);
        if (t->d[i] < 1e17 && v < low) { low = v; best = i; }
    }
    int n = walk_back(t, best, t->n - 1, &path, &far), c = 0;
    if (!n) return 0;
    n = trim(t->m, path, n, BUD_V + t->from, -1);
    out[c++] = t->k.bud[t->from];
    for (int i = 0; i + 1 < n && c < cap - 1; i++)
        out[c++] = side_mid(t->m, path[i], side_of(t->m, path[i], path[i + 1]));
    /* the finger itself when nothing is between */
    ink_pt end = out[c - 1];
    int clear = 1;
    for (int l = 0; l < 2 * t->p.moves && clear; l++)
        for (int i = 0; i <= t->k.line[l].n && clear; i++)
            clear = !crosses(end, t->tip, line_at(&t->k, &t->p, l, i), line_at(&t->k, &t->p, l, i + 1));
    out[c++] = clear && (n < 2 || dist(end, t->tip) < 3 * GRAIN) ? t->tip : t->c[best];
    *off = dist(out[c - 1], t->tip);
    free(path);
    double room[512];                           /* smoothed: each point may move within the free paper round it */
    ink_pt was[512];
    if (c > 512) c = 512;
    for (int i = 0; i < c; i++) {
        double r = 60;
        for (int l = 0; l < 2 * t->p.moves; l++)
            for (int j = 0; j <= t->k.line[l].n; j++)
                r = fmin(r, seg_dist(out[i], line_at(&t->k, &t->p, l, j), line_at(&t->k, &t->p, l, j + 1)));
        room[i] = 0.6 * r;
        was[i] = out[i];
    }
    for (int pass = 0; pass < 14; pass++)
        for (int i = 1; i + 1 < c; i++) {
            ink_pt q = {(out[i - 1].x + 2 * out[i].x + out[i + 1].x) / 4, (out[i - 1].y + 2 * out[i].y + out[i + 1].y) / 4};
            double d = dist(q, was[i]);
            if (d > room[i]) q = (ink_pt){was[i].x + (q.x - was[i].x) * room[i] / d, was[i].y + (q.y - was[i].y) * room[i] / d};
            out[i] = q;
        }
    return c;
}

/* ---- the note's drawing part ----------------------------------------------------------------------------------------- */
static const char CODE[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

static void thin(const ink_pt *q, int a, int b, double tol, uint8_t *keep)      /* Douglas and Peucker's */
{
    double d = tol;
    int w = -1;
    for (int i = a + 1; i < b; i++) {
        double e = seg_dist(q[i], q[a], q[b]);
        if (e > d) { d = e; w = i; }
    }
    if (w < 0) return;
    keep[w] = 1;
    thin(q, a, w, tol, keep);
    thin(q, w, b, tol, keep);
}

int ink_trace_note(ink_trace *t, int to, char *note, double *off)
{
    int *path = NULL, edge, n;
    bud_move mv;
    if (t->from == to ? t->p.deg[to] > 1 : t->p.deg[to] > 2) return 0;
    n = ends_at(t, to, -2, &path, off);
    if (!n || !meaning(t->m, path, n, t->from, to, &mv, &edge)) { free(path); return 0; }
    ink_pt *q = malloc(sizeof(ink_pt) * (size_t)(n + 1));
    uint8_t *keep = calloc((size_t)n + 1, 1);
    if (!q || !keep) { free(q); free(keep); free(path); return 0; }
    q[0] = t->k.bud[t->from];
    for (int i = 0; i + 1 < n; i++) q[i + 1] = side_mid(t->m, path[i], side_of(t->m, path[i], path[i + 1]));
    q[n] = t->k.bud[to];
    char *s = bud_write(&t->p, mv, note);
    *s++ = !mv.same ? '~' : edge ? '<' : '>';
    int kept = INK_WAY + 1;
    for (double tol = 12; kept > INK_WAY; tol *= 1.3) {
        memset(keep, 0, (size_t)n + 1);
        if (t->from == to && n > 2) {           /* a ring has no chord: from its farthest point */
            int w = 1;
            for (int i = 1; i < n; i++)
                if (dist(q[i], q[0]) > dist(q[w], q[0])) w = i;
            keep[w] = 1;
            thin(q, 0, w, tol, keep);
            thin(q, w, n, tol, keep);
        } else thin(q, 0, n, tol, keep);
        kept = 0;
        for (int i = 1; i < n; i++) kept += keep[i];
    }
    for (int i = 1; i < n; i++)
        if (keep[i]) {
            *s++ = CODE[(int)clampd(round(q[i].x * 61 / INK_W), 0, 61)];
            *s++ = CODE[(int)clampd(round(q[i].y * 61 / INK_H), 0, 61)];
        }
    *s = 0;
    free(q);
    free(keep);
    free(path);
    return 1;
}

/* ---- the drawing comes to rest ---------------------------------------------------------------------------------------
 * Every point is pulled between its neighbours (short, smooth stems), pushed off the lines near it, and by the spaces
 * on its two sides, each blown up or drawn in towards the room it needs. A step moves no point by half of what lies
 * between it and the nearest line: nothing can cross. */
#define ALONE 30                                /* the steps a new stem makes by itself, the rest of the drawing still */
#define NODES (BUD_SPOTS + BUD_LINES * INK_POINTS)
#define CELL 50.0
#define CX 20
#define CY 26
typedef struct {
    int n, ns;
    ink_pt x[NODES], f[NODES];
    double lim[NODES];
    int16_t line[NODES], idx[NODES];            /* a point's line and place in it (1..n); a bud's -1 */
    struct { int16_t u, v, l, i; } seg[NODES + BUD_LINES];    /* segment i (0..n) of line l */
    int head[CX * CY + 1], item[NODES];
    int fhead[CX * CY + 1], free[NODES];        /* the same of the points that move, when only a stem does */
    ink_pt lo, hi;                              /* the box round them */
} rest;

static int cell_of(double v, int n) { int c = (int)(v / CELL); return c < 0 ? 0 : c >= n ? n - 1 : c; }

/* how many steps along the lines from point a to segment (l, i): 0 and 1 are neighbours; 99: another part */
static int steps_to(const ink *k, const bud_pos *p, const rest *r, int a, int l, int i)
{
    int best = 99, nl = k->line[l].n;
    if (r->line[a] == l) {
        int d = r->idx[a] <= i ? i - r->idx[a] : r->idx[a] - i - 1;
        best = d;
    }
    for (int e = 0; e < 2; e++) {               /* round a bud both touch */
        int b = e ? to_of(p, l) : from_of(p, l), ds = e ? nl - i : i;
        if (r->line[a] < 0) { if (a == b && ds < best) best = ds; continue; }
        if (r->line[a] == l) continue;
        int la = r->line[a];
        if (from_of(p, la) == b && ds + r->idx[a] < best) best = ds + r->idx[a];
        if (to_of(p, la) == b && ds + k->line[la].n + 1 - r->idx[a] < best) best = ds + k->line[la].n + 1 - r->idx[a];
    }
    return best;
}

static void gather(rest *r, const ink *k, const bud_pos *p)
{
    int c[CX * CY + 1] = {0};
    r->n = r->ns = 0;
    for (int s = 0; s < p->spots; s++) {
        r->x[r->n] = k->bud[s];
        r->line[r->n] = -1;
        r->idx[r->n++] = 0;
    }
    for (int l = 0; l < 2 * p->moves; l++) {
        int last = from_of(p, l);
        for (int i = 0; i <= k->line[l].n; i++) {
            int v = to_of(p, l);
            if (i < k->line[l].n) {
                v = r->n++;
                r->x[v] = k->line[l].p[i];
                r->line[v] = (int16_t)l;
                r->idx[v] = (int16_t)(i + 1);
            }
            r->seg[r->ns].u = (int16_t)last;
            r->seg[r->ns].v = (int16_t)v;
            r->seg[r->ns].l = (int16_t)l;
            r->seg[r->ns++].i = (int16_t)i;
            last = v;
        }
    }
    for (int i = 0; i < r->n; i++) c[cell_of(r->x[i].y, CY) * CX + cell_of(r->x[i].x, CX)]++;
    r->head[0] = 0;
    for (int i = 0; i < CX * CY; i++) r->head[i + 1] = r->head[i] + c[i];
    memset(c, 0, sizeof c);
    for (int i = 0; i < r->n; i++) {
        int g = cell_of(r->x[i].y, CY) * CX + cell_of(r->x[i].x, CX);
        r->item[r->head[g] + c[g]++] = i;
    }
}

static void push(rest *r, int i, double x, double y) { r->f[i].x += x; r->f[i].y += y; }

/* 1: q keeps a, b, c from becoming a, c (it is in the triangle, or all but on its new side) */
static int in_the_way(ink_pt q, ink_pt a, ink_pt b, ink_pt c)
{
    double o = orient(a, b, c) > 0 ? 1 : -1;
    return (o * orient(a, b, q) >= -1e-6 && o * orient(b, c, q) >= -1e-6 && o * orient(c, a, q) >= -1e-6) ||
           seg_dist(q, a, c) < 2;
}

/* points put where a line is long between two, taken out where they crowd */
static void respace(ink *k, const bud_pos *p, int first)
{
    for (int l = first; l < 2 * p->moves; l++) {
        ink_line *L = &k->line[l];
        for (int i = 0; i <= L->n; i++) {
            ink_pt a = line_at(k, p, l, i), b = line_at(k, p, l, i + 1);
            if (dist(a, b) < 44 || L->n >= INK_POINTS) continue;
            memmove(L->p + i + 1, L->p + i, sizeof(ink_pt) * (size_t)(L->n - i));
            L->p[i] = mid(a, b);
            L->n++;
            i++;
        }
        for (int i = 1; i <= L->n && L->n > 2; i++) {
            ink_pt a = line_at(k, p, l, i - 1), b = L->p[i - 1], c = line_at(k, p, l, i + 1);
            if (dist(a, b) + dist(b, c) > (L->n > INK_POINTS - 8 ? 44 : 30)) continue;
            int free = 1;
            for (int s = 0; s < p->spots && free; s++)
                if (!(i == 1 && s == from_of(p, l)) && !(i == L->n && s == to_of(p, l)))
                    free = !in_the_way(k->bud[s], a, b, c);
            for (int e = 0; e < 2 * p->moves && free; e++)
                for (int j = 1; j <= k->line[e].n && free; j++)
                    if (e != l || j < i - 1 || j > i + 1) free = !in_the_way(k->line[e].p[j - 1], a, b, c);
            if (!free) continue;
            memmove(L->p + i - 1, L->p + i, sizeof(ink_pt) * (size_t)(L->n - i));
            L->n--;
        }
    }
}

/* one step. first: the lines from this one on move, and the last bud (0: everything). heat 1 .. 0: how far at most. */
static void step(rest *r, ink *k, const bud_pos *p, int first, double heat)
{
    int nf = p->faces;
    double area[BUD_FACES] = {0}, want[BUD_FACES], sum = 0, press[BUD_FACES];
    int alive[BUD_FACES], lives[BUD_FACES];
    gather(r, k, p);
    r->lo = (ink_pt){INK_W, INK_H};
    r->hi = (ink_pt){0, 0};
    for (int c = 0, i = 0, n = 0; first && c < CX * CY; c++) {
        r->fhead[c] = n;
        for (; i < r->head[c + 1]; i++) {
            int q = r->item[i];
            if (r->line[q] < first && q != p->spots - 1) continue;
            r->free[n++] = q;
            r->lo = (ink_pt){fmin(r->lo.x, r->x[q].x), fmin(r->lo.y, r->x[q].y)};
            r->hi = (ink_pt){fmax(r->hi.x, r->x[q].x), fmax(r->hi.y, r->x[q].y)};
        }
        r->fhead[c + 1] = n;
    }
    double cap = first ? 8 : 0.6 + 7 * heat;
    for (int i = 0; i < r->n; i++) { r->f[i] = (ink_pt){0, 0}; r->lim[i] = cap; }
    double gap = clampd(340 / sqrt(p->spots + 2.0), 62, 100);     /* the room beside a line where one can still draw */
    for (int f = 0; f < nf; f++) lives[f] = bud_lives(p, f), alive[f] = lives[f] >= 2;
    for (int i = 0; i < r->ns; i++) {
        int u = r->seg[i].u, v = r->seg[i].v, l = r->seg[i].l;
        ink_pt a = r->x[u], b = r->x[v];
        double far = alive[p->face[2 * l]] || alive[p->face[2 * l + 1]] ? 1.25 * gap : 48;    /* no push from farther */
        double x0 = fmin(a.x, b.x) - far, x1 = fmax(a.x, b.x) + far, y0 = fmin(a.y, b.y) - far, y1 = fmax(a.y, b.y) + far;
        area[p->face[2 * l]] += (a.x * b.y - a.y * b.x) / 2;
        area[p->face[2 * l + 1]] -= (a.x * b.y - a.y * b.x) / 2;
        int still = l < first;                  /* a line that stays: only what moves can come near it */
        if (still && (x1 < r->lo.x || x0 > r->hi.x || y1 < r->lo.y || y0 > r->hi.y)) continue;
        const int *head = still ? r->fhead : r->head, *item = still ? r->free : r->item;
        int cx0 = cell_of(x0, CX), cx1 = cell_of(x1, CX);
        for (int cy = cell_of(y0, CY), cy1 = cell_of(y1, CY); cy <= cy1; cy++)
            for (int g = head[cy * CX + cx0]; g < head[cy * CX + cx1 + 1]; g++) {
                int q = item[g];
                if (q == u || q == v) continue;
                if (r->x[q].x < x0 || r->x[q].x > x1 || r->x[q].y < y0 || r->x[q].y > y1) continue;
                double t;
                ink_pt c = nearest(r->x[q], a, b, &t);
                double dx = r->x[q].x - c.x, dy = r->x[q].y - c.y, d = sqrt(dx * dx + dy * dy);
                if (d > far) continue;
                double lim = 0.45 * d;
                r->lim[q] = fmin(r->lim[q], lim);
                r->lim[u] = fmin(r->lim[u], lim);
                r->lim[v] = fmin(r->lim[v], lim);
                int f = p->face[2 * l + (orient(a, b, r->x[q]) <= 0)], bud = r->line[q] < 0;
                double w = alive[f] ? (bud && p->deg[q] < 3 ? 1.15 * gap : gap) : !bud ? 30 : p->deg[q] < 3 ? 46 : 38;
                if (bud && !p->deg[q] && alive[f]) w = 1.25 * gap;
                int s = steps_to(k, p, r, q, l, r->seg[i].i);
                if (s < 5) w = fmin(w, 22.0 * s);    /* along the same line, or round a bud: only that they spread */
                if (d >= w || d < 1e-9) continue;
                double e = 2.2 * fmin(w / d - 1, d < 8 ? 40 : 4);     /* squeezed: nothing else counts */
                dx *= e / d;
                dy *= e / d;
                push(r, q, dx, dy);
                push(r, u, -dx * (1 - t), -dy * (1 - t));
                push(r, v, -dx * t, -dy * t);
            }
    }
    int sheet = 0;                              /* the face the sheet's edge lies in: the one its lines leave negative */
    for (int f = 1; f < nf; f++)
        if (area[f] < area[sheet]) sheet = f;
    area[sheet] += (INK_W - 60) * (INK_H - 60);
    for (int f = 0; f < nf; f++) sum += want[f] = alive[f] ? 0.5 + 0.22 * lives[f] : 0.16;
    for (int f = 0; f < nf; f++) {
        want[f] *= INK_W * INK_H * 0.9 / sum;
        press[f] = clampd((want[f] - area[f]) / (0.35 * want[f] + 0.65 * fmax(area[f], 100)), -1, 1.6);
        if (!alive[f] && area[f] > want[f]) press[f] = fmax(press[f], -0.6);
    }
    for (int i = 0; i < r->ns; i++) {
        int u = r->seg[i].u, v = r->seg[i].v, l = r->seg[i].l;
        ink_pt a = r->x[u], b = r->x[v];
        double h = dist(a, b), e = 2.6 * (press[p->face[2 * l + 1]] - press[p->face[2 * l]]);
        if (h < 1e-9) continue;                 /* towards the left when the right pushes harder */
        double nx = -(b.y - a.y) / h * e / 2, ny = (b.x - a.x) / h * e / 2;
        push(r, u, nx, ny);
        push(r, v, nx, ny);
        if (r->line[u] >= 0) push(r, u, 0.32 * (b.x - a.x), 0.32 * (b.y - a.y));
        else push(r, u, 0.10 * (b.x - a.x), 0.10 * (b.y - a.y));
        if (r->line[v] >= 0) push(r, v, 0.32 * (a.x - b.x), 0.32 * (a.y - b.y));
        else push(r, v, 0.10 * (a.x - b.x), 0.10 * (a.y - b.y));
    }
    for (int a = 0; a < p->spots; a++)          /* living buds keep a finger apart */
        for (int b = a + 1; b < p->spots; b++) {
            double w = p->deg[a] < 3 && p->deg[b] < 3 ? 2.3 * gap : 60, d = dist(r->x[a], r->x[b]);
            if (d >= w || d < 1e-9) continue;
            double e = 1.6 * fmin(w / d - 1, 2) / d, dx = (r->x[a].x - r->x[b].x) * e, dy = (r->x[a].y - r->x[b].y) * e;
            push(r, a, dx, dy);
            push(r, b, -dx, -dy);
        }
    ink_pt was = {0, 0};                        /* neighbours on a line pushed alike: no zigzags on the way */
    for (int i = p->spots; i < r->n; i++) {
        ink_pt f = r->f[i], a = r->idx[i] > 1 ? was : f, b = i + 1 < r->n && r->idx[i + 1] > 1 ? r->f[i + 1] : f;
        r->f[i] = (ink_pt){0.6 * f.x + 0.2 * (a.x + b.x), 0.6 * f.y + 0.2 * (a.y + b.y)};
        was = f;
    }
    int from = r->n;                            /* the nodes of the lines that may move */
    for (int i = p->spots; i < r->n; i++)
        if (r->line[i] >= first) { from = i; break; }
    for (int i = 0; i < r->n; i++) {
        if (first && i != p->spots - 1 && i < from) continue;
        double m = r->line[i] < 0 && p->deg[i] < 3 ? 92 : 58;     /* the sheet's edge */
        ink_pt q = r->x[i];
        if (q.x < m) push(r, i, 0.25 * (m - q.x), 0);
        if (q.y < m) push(r, i, 0, 0.25 * (m - q.y));
        if (q.x > INK_W - m) push(r, i, -0.25 * (q.x - INK_W + m), 0);
        if (q.y > INK_H - m) push(r, i, 0, -0.25 * (q.y - INK_H + m));
        double h = hypot(r->f[i].x, r->f[i].y), g = h > r->lim[i] ? r->lim[i] / h : 1;
        ink_pt z = {clampd(q.x + g * r->f[i].x, fmin(24, q.x), fmax(INK_W - 24, q.x)),
                    clampd(q.y + g * r->f[i].y, fmin(24, q.y), fmax(INK_H - 24, q.y))};
        if (r->line[i] < 0) k->bud[i] = z;
        else k->line[r->line[i]].p[r->idx[i] - 1] = z;
    }
}

void ink_relax(ink *k, const bud_pos *p, int from, int to)
{
    rest *r = malloc(sizeof *r);
    if (!r) return;
    for (int i = from; i < to; i++) {
        if (i % 8 == 0) respace(k, p, 0);
        step(r, k, p, 0, i < INK_STEPS / 2 ? 1 : fmax(0, 1 - (i - INK_STEPS / 2) / (INK_STEPS / 2.0)));
    }
    free(r);
}

/* ---- a move drawn ------------------------------------------------------------------------------------------------------ */
void ink_new(ink *k, int buds)
{
    memset(k, 0, sizeof *k);
    int ring = buds == 6 ? 5 : buds;            /* six: one in the middle */
    for (int i = 0; i < buds; i++) {
        double a = 6.283185307 * i / ring + (buds == 2 ? 1.25 : buds == 4 ? 0.62 : -1.35), r = buds == 2 ? 210 : 290;
        k->bud[i] = i < ring ? (ink_pt){INK_W / 2 + r * cos(a), INK_H / 2 + 1.25 * r * sin(a)}
                             : (ink_pt){INK_W / 2 + 12, INK_H / 2 + 8};
    }
}

/* a stem not yet in the drawing, from bud a to bud b: the points it can do without left out, the crowded ones first,
 * until no more than `most` are left */
static int slim(const ink *k, const bud_pos *p, int a, int b, ink_pt *w, int n, int most)
{
    for (double tight = 24; n > 3 && tight < 4000; tight *= 1.5) {
        for (int i = 0; i < n && n > 3; i++) {
            ink_pt x = i ? w[i - 1] : k->bud[a], y = w[i], z = i + 1 < n ? w[i + 1] : k->bud[b];
            if (dist(x, y) + dist(y, z) > tight) continue;
            int free = 1;
            for (int s = 0; s < p->spots && free; s++)
                if (!(!i && s == a) && !(i + 1 == n && s == b)) free = !in_the_way(k->bud[s], x, y, z);
            for (int l = 0; l < 2 * p->moves && free; l++)
                for (int j = 0; j < k->line[l].n && free; j++) free = !in_the_way(k->line[l].p[j], x, y, z);
            for (int j = 0; j < n && free; j++)
                if (j < i - 1 || j > i + 1) free = !in_the_way(w[j], x, y, z);
            if (!free) continue;
            memmove(w + i, w + i + 1, sizeof(ink_pt) * (size_t)(n - 1 - i));
            n--;
        }
        if (n <= most) break;
    }
    return n;
}

static int draw_like(ink *k, const bud_pos *p, const char *note, const mesh *like)
{
    bud_move mv;
    const char *s = bud_read(p, note, &mv);
    if (!s) return 0;
    guide g = {.n = 0};
    char how = *s;
    if (how) {
        g.p[g.n++] = k->bud[mv.a];
        for (s++; s[0] && s[1] && g.n <= INK_WAY; s += 2) {
            const char *x = strchr(CODE, s[0]), *y = strchr(CODE, s[1]);
            if (!x || !y) return 0;
            g.p[g.n++] = (ink_pt){(double)(x - CODE) * INK_W / 61, (double)(y - CODE) * INK_H / 61};
        }
        g.p[g.n++] = k->bud[mv.b];
    }
    ink_pt way[MAXT / 8];
    int cap = MAXT / 8, n = 0;
    if (how) {                                  /* as the finger went, when that way comes nowhere twice */
        ink_trace *t = trace_new(k, p, mv.a, mv.ca, like);
        if (!t) return 0;
        for (int i = 1; i < g.n; i++) ink_trace_to(t, g.p[i].x, g.p[i].y);
        int *path = NULL, edge, c = 0;
        double off;
        bud_move got;
        c = ends_at(t, mv.b, mv.cb, &path, &off);
        int ok = c > 0 && (mv.a != mv.b || c > 2) && meaning(t->m, path, c, mv.a, mv.b, &got, &edge) &&
                 bud_same(p, got, mv) && got.ca == mv.ca && got.left == mv.left && (!mv.same || edge == (how == '<'));
        uint8_t *seen = calloc((size_t)t->m->nt + 1, 1);
        for (int i = 0; ok && seen && i < c; i++) ok = !seen[path[i]]++;
        if (ok && mv.a == mv.b) {               /* a ring goes round so that `left` is on its left */
            double area = 0;
            for (int i = 0; i + 1 < c; i++) {
                ink_pt u = i ? side_mid(t->m, path[i - 1], side_of(t->m, path[i - 1], path[i])) : k->bud[mv.a];
                ink_pt w = side_mid(t->m, path[i], side_of(t->m, path[i], path[i + 1]));
                area += orient(k->bud[mv.a], u, w);
            }
            if ((area > 0) == edge)
                for (int i = 0; i < c / 2; i++) { int x = path[i]; path[i] = path[c - 1 - i]; path[c - 1 - i] = x; }
        }
        if (ok && seen) n = lay(t->m, path, c, (tip){BUD_V + mv.a, 0, 0}, (tip){BUD_V + mv.b, 0, 0}, STEM, way, cap);
        free(seen);
        free(path);
        ink_trace_free(t);
    }
    if (!n && !mv.same) {                       /* joining two parts: straight there */
        mesh *m = mesh_like(like, k, p);
        if (!m) return 0;
        int f[400], nf = corner_fan(m, mv.b, mv.cb, f, 400), *path = malloc(sizeof(int) * (size_t)m->nt);
        uint8_t *goal = calloc((size_t)m->nt, 1);
        if (path && goal) {
            for (int i = 0; i < nf; i++) goal[f[i]] = 1;
            nf = corner_fan(m, mv.a, mv.ca, f, 400);
            int c = route(m, f, nf, goal, how ? &g : NULL, how ? 1 : 0, path, NULL, NULL);
            if (c) n = lay(m, path, c, (tip){BUD_V + mv.a, 0, 0}, (tip){BUD_V + mv.b, 0, 0}, STEM, way, cap);
        }
        free(path);
        free(goal);
        free(m);
    }
    if (!n) {                                   /* cutting its face: the sheet's edge on the side given, or the shorter */
        double best = 1e18;
        ink_pt *w = malloc(sizeof way);
        for (int e = 0; e < 2 && w; e++) {
            if (how && (how == '<') != e) continue;
            mesh *m = mesh_like(like, k, p);
            double cost;
            int c = m ? cut_way(m, mv, e, how ? &g : NULL, w, cap, &cost) : 0;
            if (c && cost < best) {
                best = cost;
                n = c;
                memcpy(way, w, sizeof(ink_pt) * (size_t)c);
            }
            free(m);
        }
        free(w);
    }
    if (!n) return 0;
    n = slim(k, p, mv.a, mv.b, way, n, INK_POINTS);
    /* its points, the bud at its middle; two points at least on each side of it */
    bud_pos q = *p;
    int la = 2 * p->moves, nb = p->spots;
    ink_pt a = k->bud[mv.a], b = k->bud[mv.b];
    if (!bud_make(&q, mv)) return 0;
    while (n < 5) {                             /* the longest gap halved */
        int w = 0;
        double l = -1;
        for (int i = 0; i <= n; i++) {
            double d = dist(i ? way[i - 1] : a, i < n ? way[i] : b);
            if (d > l) { l = d; w = i; }
        }
        ink_pt c = mid(w ? way[w - 1] : a, w < n ? way[w] : b);
        memmove(way + w + 1, way + w, sizeof(ink_pt) * (size_t)(n - w));
        way[w] = c;
        n++;
    }
    double len = 0, run = 0;
    for (int i = 0; i <= n; i++) len += dist(i ? way[i - 1] : a, i < n ? way[i] : b);
    int h = 2;
    for (int i = 0; i < n - 2; i++) {
        run += dist(i ? way[i - 1] : a, way[i]);
        h = i < 2 ? 2 : i;
        if (run >= len / 2) break;
    }
    if (h > INK_POINTS) h = INK_POINTS;
    if (n - 1 - h > INK_POINTS) return 0;       /* (never seen) */
    k->bud[nb] = way[h];
    k->line[la].n = h;
    memcpy(k->line[la].p, way, sizeof(ink_pt) * (size_t)h);
    k->line[la + 1].n = n - 1 - h;
    memcpy(k->line[la + 1].p, way + h + 1, sizeof(ink_pt) * (size_t)(n - 1 - h));
    rest *r = malloc(sizeof *r);
    for (int i = 0; r && i < ALONE; i++) {         /* the stem alone smoothed, off the lines beside it */
        if (i % 6 == 0) respace(k, &q, la);
        step(r, k, &q, la, 1);
    }
    free(r);
    return 1;
}

int ink_draw(ink *k, const bud_pos *p, const char *note)
{
    mesh *m = mesh_new(k, p, 1);
    int ok = m && draw_like(k, p, note, m);
    free(m);
    return ok;
}

int ink_trace_draw(const ink_trace *t, const char *note, ink *out)
{
    *out = t->k;
    return draw_like(out, &t->p, note, t->m);
}

/* ---- a face filled ----------------------------------------------------------------------------------------------------- */
int ink_fill(const ink *k, const bud_pos *p, uint32_t faces, double *xy, uint8_t *face, int cap)
{
    mesh *m = mesh_new(k, p, 0);
    if (!m) return 0;
    int *stack = malloc(sizeof(int) * (size_t)m->nt), n = 0, out = 0;
    int8_t *f = malloc((size_t)m->nt);
    if (stack && f) {
        memset(f, -1, (size_t)m->nt);
        for (int t = 0; t < m->nt; t++)
            for (int i = 0; i < 3; i++)
                if (f[t] < 0 && m->tl[t][i] != FREE && m->tl[t][i] < EDGE) {
                    f[t] = (int8_t)p->face[dart_at(m, t, i)];
                    stack[n++] = t;
                }
        while (n) {
            int t = stack[--n];
            for (int i = 0; i < 3; i++)
                if (m->tl[t][i] == FREE && f[m->tn[t][i]] < 0) {
                    f[m->tn[t][i]] = f[t];
                    stack[n++] = m->tn[t][i];
                }
        }
        for (int t = 0; t < m->nt; t++) {
            if (f[t] < 0 || !(faces >> f[t] & 1) || out >= cap) continue;
            for (int i = 0; i < 3; i++) {
                xy[6 * out + 2 * i] = m->v[m->tv[t][i]].x;
                xy[6 * out + 2 * i + 1] = m->v[m->tv[t][i]].y;
            }
            face[out++] = (uint8_t)f[t];
        }
    }
    free(stack);
    free(f);
    free(m);
    return out;
}
