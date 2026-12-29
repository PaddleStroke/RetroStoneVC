/*
 * Cut and Join's rules: the moves, the time, the rounds; the shortest way across, the fewest cuts; the maps. All in whole
 * numbers: a seed gives the same maps on every device.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/cutjoin.h"

/* ---- the ways across --------------------------------------------------------------------------------------------- */
int cj_need(const cj_map *m, const uint8_t *rope, uint8_t *on)
{
    uint8_t d[2][CJ_NODES];                     /* from each bank: the bare ropes on the way */
    for (int c = 0; c < (on ? 2 : 1); c++) {
        memset(d[c], CJ_FAR, sizeof d[c]);
        d[c][c] = 0;
        for (int again = 1; again;) {
            again = 0;
            for (int r = 0; r < m->ropes; r++) {
                if (rope[r] == CJ_GONE) continue;
                int a = m->a[r], b = m->b[r], w = rope[r] == CJ_BARE;
                if (d[c][a] + w < d[c][b]) { d[c][b] = (uint8_t)(d[c][a] + w); again = 1; }
                if (d[c][b] + w < d[c][a]) { d[c][a] = (uint8_t)(d[c][b] + w); again = 1; }
            }
        }
    }
    int need = d[0][1];
    if (on)
        for (int r = 0; r < m->ropes; r++) {
            int a = m->a[r], b = m->b[r];
            on[r] = need < CJ_FAR && rope[r] == CJ_BARE &&
                    (d[0][a] + d[1][b] + 1 == need || d[0][b] + d[1][a] + 1 == need);
        }
    return need;
}

/* the most ways across with no bare rope in common: as many as the fewest cuts */
int cj_cuts(const cj_map *m, const uint8_t *rope)
{
    int8_t flow[CJ_ROPES] = {0};                /* 1: used from a to b, -1: from b to a; planks carry any number */
    for (int ways = 0;; ways++) {
        int8_t from[CJ_NODES];
        uint8_t q[CJ_NODES];
        int head = 0, tail = 0;
        memset(from, -1, sizeof from);
        q[tail++] = 0;
        from[0] = CJ_ROPES;
        while (head < tail && from[1] < 0) {
            int v = q[head++];
            for (int r = 0; r < m->ropes; r++) {
                int a = m->a[r], b = m->b[r];
                if (rope[r] == CJ_GONE || (a != v && b != v)) continue;
                int w = a == v ? b : a;
                if (from[w] >= 0 || (rope[r] == CJ_BARE && flow[r] == (a == v ? 1 : -1))) continue;
                from[w] = (int8_t)r;
                q[tail++] = (uint8_t)w;
            }
        }
        if (from[1] < 0) return ways;
        int bare = 0;
        for (int v = 1; v != 0;) {
            int r = from[v], fwd = m->b[r] == v;
            if (rope[r] == CJ_BARE) { flow[r] = (int8_t)(flow[r] + (fwd ? 1 : -1)); bare = 1; }
            v = fwd ? m->a[r] : m->b[r];
        }
        if (!bare) return CJ_FAR;
    }
}

/* ---- the maps ---------------------------------------------------------------------------------------------------- */
static uint32_t rnd(uint32_t *r)                /* splitmix, 32 bits */
{
    uint32_t z = *r += 0x9e3779b9u;
    z = (z ^ (z >> 16)) * 0x85ebca6bu;
    z = (z ^ (z >> 13)) * 0xc2b2ae35u;
    return z ^ (z >> 16);
}
static int below(uint32_t *r, int n) { return (int)(rnd(r) % (uint32_t)n); }

static int64_t cross(int ax, int ay, int bx, int by, int cx, int cy)
{
    return (int64_t)(bx - ax) * (cy - ay) - (int64_t)(by - ay) * (cx - ax);
}

static int root_of(int64_t v)                   /* the whole part of its square root */
{
    int64_t x = 0;
    for (int64_t b = 1 << 14; b; b >>= 1)
        if ((x + b) * (x + b) <= v) x += b;
    return (int)x;
}

/* how far (px, py) is from the rope between (ax, ay) and (bx, by) */
static int off_rope(int px, int py, int ax, int ay, int bx, int by)
{
    int64_t dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, t = (px - ax) * dx + (py - ay) * dy;
    if (t < 0) t = 0;
    if (t > l2) t = l2;
    int64_t ex = px - ax - (l2 ? dx * t / l2 : 0), ey = py - ay - (l2 ? dy * t / l2 : 0);
    return root_of(ex * ex + ey * ey);
}

typedef struct { int len; uint8_t a, b; int16_t px[2], py[2]; } span;

/* room for a rope: it crosses no other, leaves the pillars it passes and its neighbours' knots clear, and makes no
 * thin wedge with a rope tied to the same pillar */
static int fits(const cj_map *m, const span *s)
{
    int x0 = s->px[0], y0 = s->py[0], x1 = s->px[1], y1 = s->py[1];
    for (int v = 2; v < m->nodes; v++)
        if (v != s->a && v != s->b && off_rope(m->x[v], m->y[v], x0, y0, x1, y1) < 66) return 0;
    for (int r = 0; r < m->ropes; r++) {
        const int16_t *px = m->px[r], *py = m->py[r];
        for (int i = 0; i < 2; i++)
            for (int j = 0; j < 2; j++) {
                int v = i ? s->b : s->a, w = j ? m->b[r] : m->a[r];
                if (v != w) continue;
                if (v < 2) {                    /* two knots on a bank's edge */
                    int d = s->px[i] - px[j];
                    if (d > -80 && d < 80) return 0;
                    continue;
                }
                int64_t ux = s->px[!i] - s->px[i], uy = s->py[!i] - s->py[i], wx = px[!j] - px[j], wy = py[!j] - py[j];
                int64_t dot = ux * wx + uy * wy;
                if (dot > 0 && dot * dot * 100 > 74 * (ux * ux + uy * uy) * (wx * wx + wy * wy)) return 0;   /* 31 degrees */
            }
        if (m->a[r] == s->a || m->a[r] == s->b || m->b[r] == s->a || m->b[r] == s->b) {
            int shared = m->a[r] == s->a || m->a[r] == s->b ? m->a[r] : m->b[r];
            if (shared > 1) continue;
        }
        if ((cross(x0, y0, x1, y1, px[0], py[0]) > 0) != (cross(x0, y0, x1, y1, px[1], py[1]) > 0) &&
            (cross(px[0], py[0], px[1], py[1], x0, y0) > 0) != (cross(px[0], py[0], px[1], py[1], x1, y1) > 0)) return 0;
    }
    return 1;
}

static void tie(cj_map *m, const span *s)
{
    int r = m->ropes++;
    m->a[r] = s->a;
    m->b[r] = s->b;
    for (int i = 0; i < 2; i++) { m->px[r][i] = s->px[i]; m->py[r][i] = s->py[i]; }
}

static void untie(cj_map *m, int r)
{
    int n = --m->ropes - r;
    memmove(m->a + r, m->a + r + 1, (size_t)n);
    memmove(m->b + r, m->b + r + 1, (size_t)n);
    memmove(m->px + r, m->px + r + 1, (size_t)n * sizeof m->px[0]);
    memmove(m->py + r, m->py + r + 1, (size_t)n * sizeof m->py[0]);
}

/* every rope of use: whichever pillar falls, the others still reach a bank; each pillar holds three ropes or more
 * (`two`: that many may hold two), each bank four */
static int sound(const cj_map *m, int two)
{
    int deg[CJ_NODES] = {0};
    for (int r = 0; r < m->ropes; r++) { deg[m->a[r]]++; deg[m->b[r]]++; }
    for (int v = 0; v < m->nodes; v++) {
        if (v < 2 ? deg[v] < 4 : deg[v] < 2) return 0;
        two -= deg[v] == 2;
    }
    if (two < 0) return 0;
    for (int out = 0; out < m->nodes; out++) {
        uint32_t in = 3u & ~(1u << out);
        for (int again = 1; again;) {
            again = 0;
            for (int r = 0; r < m->ropes; r++) {
                uint32_t a = 1u << m->a[r], b = 1u << m->b[r];
                if ((a | b) & 1u << out || !(in & a) == !(in & b)) continue;
                in |= a | b;
                again = 1;
            }
        }
        if ((in | 1u << out) != (1u << m->nodes) - 1) return 0;
    }
    return 1;
}

/* the pillars in loose rows, then every rope that finds room, short ones first */
static void raise_pillars(cj_map *m, int size, uint32_t *r)
{
    static const uint8_t ROWS[CJ_SIZES][4][4] = {
        {{3, 3, 3}, {3, 2, 3}, {2, 3, 3}, {3, 3, 2}},
        {{3, 4, 3}, {4, 3, 4}, {3, 4, 4}, {4, 4, 3}},
        {{4, 4, 4}, {4, 5, 4}, {5, 4, 4}, {4, 4, 5}},
    };
    const uint8_t *rows = ROWS[size][below(r, 4)];
    int n = 0;
    while (n < 4 && rows[n]) n++;
    memset(m, 0, sizeof *m);
    m->nodes = 2;
    m->x[0] = m->x[1] = CJ_W / 2;
    m->y[0] = CJ_BANK;
    m->y[1] = CJ_LEA;
    int lean = below(r, 2), deep = CJ_LEA - CJ_BANK;
    for (int i = 0; i < n; i++) {
        int k = rows[i], step = (CJ_W - 100) / k, y = CJ_BANK + (i + 1) * deep / (n + 1);
        /* a row as wide as the one before stands half a step aside of it */
        int aside = i && rows[i - 1] == k ? ((i + lean) & 1 ? step / 4 : -step / 4) : 0;
        for (int j = 0; j < k; j++) {
            int jx = step / 7, jy = deep / (n + 1) / 7, v = m->nodes++;
            int x = 50 + step / 2 + j * step + aside + below(r, 2 * jx + 1) - jx;
            m->x[v] = (int16_t)(x < 65 ? 65 : x > CJ_W - 65 ? CJ_W - 65 : x);
            m->y[v] = (int16_t)(y + below(r, 2 * jy + 1) - jy);
        }
    }
    span s[256];
    int ns = 0;
    for (int a = 2; a < m->nodes; a++) {
        for (int b = a + 1; b < m->nodes && ns < 250; b++) {
            span t = {0, (uint8_t)a, (uint8_t)b, {m->x[a], m->x[b]}, {m->y[a], m->y[b]}};
            int64_t dx = t.px[0] - t.px[1], dy = t.py[0] - t.py[1];
            t.len = root_of(dx * dx + dy * dy);
            if (t.len < 400) s[ns++] = t;
        }
        for (int c = 0; c < 2; c++) {           /* to the banks: straight on, or a little aside */
            int far = m->y[a] > m->y[c] ? m->y[a] - m->y[c] : m->y[c] - m->y[a];
            for (int k = -1; k <= 1 && far < (n > 2 ? 200 : 260) && ns < 250; k++) {
                int x = m->x[a] + k * (90 + below(r, 50)) + below(r, 41) - 20;
                if (x < 60 || x > CJ_W - 60) continue;
                span t = {far + (k ? 70 : 0), (uint8_t)c, (uint8_t)a, {(int16_t)x, m->x[a]}, {m->y[c], m->y[a]}};
                s[ns++] = t;
            }
        }
    }
    for (int i = 1; i < ns; i++) {              /* the short ones first */
        span t = s[i];
        int j = i;
        for (; j && s[j - 1].len > t.len; j--) s[j] = s[j - 1];
        s[j] = t;
    }
    for (int i = 0; i < ns && m->ropes < CJ_ROPES; i++) {
        int same = 0;                           /* two ropes at most from a pillar to a bank, apart */
        for (int k = 0; k < m->ropes; k++) same += s[i].a < 2 && m->a[k] == s[i].a && m->b[k] == s[i].b;
        if (same < 2 && fits(m, &s[i])) tie(m, &s[i]);
    }
}

static const uint8_t BARE[CJ_ROPES];            /* every rope bare */

/* ropes taken away at random down to about as many as wanted: room for a finger, and every cut felt */
static int thin_out(cj_map *m, int size, uint32_t *r)
{
    static const uint8_t WANT[CJ_SIZES] = {17, 21, 25};
    int want = WANT[size] + below(r, 3), two = m->nodes / 5, least = size ? 4 : 3;
    if (!sound(m, two)) return 0;
    for (int tries = 0; tries < 120 && m->ropes > want; tries++) {
        cj_map was = *m;
        untie(m, below(r, m->ropes));
        if (!sound(m, two) || cj_cuts(m, BARE) < least) *m = was;
    }
    return m->ropes <= want + 1 && cj_need(m, BARE, NULL) == 4 && cj_cuts(m, BARE) >= least;
}

void cj_deal(cj_map *m, int size, uint32_t seed)
{
    uint32_t r = seed * 2654435761u + 77u * (uint32_t)size + 5u;
    if (size < 0 || size >= CJ_SIZES) size = 0;
    for (int tries = 0; tries < 4000; tries++) {
        raise_pillars(m, size, &r);
        if (thin_out(m, size, &r)) return;
    }
}

/* ---- the moves --------------------------------------------------------------------------------------------------- */
uint32_t cj_walk(const cj_map *m, const uint8_t *rope)
{
    uint32_t in = 1;
    for (int again = 1; again;) {
        again = 0;
        for (int r = 0; r < m->ropes; r++) {
            uint32_t a = 1u << m->a[r], b = 1u << m->b[r];
            if (rope[r] != CJ_PLANKS || !(in & a) == !(in & b)) continue;
            in |= a | b;
            again = 1;
        }
    }
    return in;
}

int cj_can(const cj_pos *p, const cj_map *m, int who, int move)
{
    int r = CJ_ROPE(move), half = move & CJ_CUT ? !who : who;
    if (p->done || move < 0 || move >= 2 * CJ_CUT || r >= m->ropes || p->rope[half][r] != CJ_BARE) return 0;
    if (move & CJ_CUT) return 1;
    uint32_t in = cj_walk(m, p->rope[who]);
    return (in >> m->a[r] & 1) != (in >> m->b[r] & 1);
}

void cj_apply(const cj_map *m, cj_pos *p, int who, int move)
{
    int cut = !!(move & CJ_CUT), half = cut ? !who : who;
    p->rope[half][CJ_ROPE(move)] = cut ? CJ_GONE : CJ_PLANKS;
    p->rest[who] = (int16_t)(cut ? CJ_SNIP : CJ_WALK);
    int need = cj_need(m, p->rope[half], NULL);
    if (cut ? need != CJ_FAR : need) return;
    p->done = (uint8_t)(1 + who);
    p->stuck = (uint8_t)cut;
    p->won[who]++;
}

int cj_play(cj_game *g, int who, int move)
{
    if (who < 0 || who > 1 || !cj_can(&g->p, &g->m, who, move) || g->p.rest[who] > 0 || g->n >= CJ_MAX) return 0;
    cj_apply(&g->m, &g->p, who, move);
    g->log[g->n].who = (uint8_t)who;
    g->log[g->n++].move = (uint8_t)move;
    return 1;
}

void cj_time(cj_game *g, int ms)
{
    for (int i = 0; i < 2; i++) g->p.rest[i] = (int16_t)(g->p.rest[i] > ms ? g->p.rest[i] - ms : 0);
}

/* ---- the match --------------------------------------------------------------------------------------------------- */
static void round_map(cj_game *g) { cj_deal(&g->m, g->size, g->seed + 7919u * g->p.round); }

void cj_new(cj_game *g, int size, uint32_t seed)
{
    memset(g, 0, sizeof *g);
    g->size = size;
    g->seed = seed;
    round_map(g);
}

int cj_result(const cj_pos *p) { return p->won[0] >= CJ_ROUNDS ? 0 : p->won[1] >= CJ_ROUNDS ? 1 : -1; }

int cj_next(cj_game *g)
{
    cj_pos *p = &g->p;
    if (!p->done || cj_result(p) >= 0) return 0;
    memset(p->rope, 0, sizeof p->rope);
    p->rest[0] = p->rest[1] = 0;
    p->done = p->stuck = 0;
    p->round++;
    round_map(g);
    return 1;
}

int cj_read(const char **s, int *who)
{
    const char *c = *s;
    int v = 0;
    while (*c == ' ') c++;
    if (*c != 'a' && *c != 'b') return -1;
    *who = *c++ - 'a';
    if (*c < '1' || *c > '9') return -1;
    while (*c >= '0' && *c <= '9' && v < 1000) v = 10 * v + *c++ - '0';
    if (v > CJ_ROPES) return -1;
    v--;
    if (*c == 'x') { v |= CJ_CUT; c++; }
    if (*c && *c != ' ') return -1;
    *s = c;
    return v;
}

int cj_script(cj_game *g, const char *s)
{
    for (;;) {
        while (*s == ' ') s++;
        if (!*s) return 1;
        if (*s == 's') {
            uint32_t v = 0;
            int k = 0;
            for (s++; *s >= '0' && *s <= '9' && k < 10; s++, k++) v = 10 * v + (uint32_t)(*s - '0');
            if (!k || (*s && *s != ' ') || g->n) return 0;
            cj_new(g, g->size, v);
            continue;
        }
        int who, m = cj_read(&s, &who);
        if (m < 0) return 0;
        cj_next(g);
        cj_time(g, g->p.rest[who]);
        if (!cj_play(g, who, m)) return 0;
    }
}

int cj_write(const cj_game *g, char *out, int cap)
{
    int k = snprintf(out, (size_t)cap, "s%u", (unsigned)g->seed);
    for (int i = 0; i < g->n && k < cap; i++)
        k += snprintf(out + k, (size_t)(cap - k), " %c%d%s", 'a' + g->log[i].who, CJ_ROPE(g->log[i].move) + 1,
                      g->log[i].move & CJ_CUT ? "x" : "");
    return k < cap ? k : 0;
}
