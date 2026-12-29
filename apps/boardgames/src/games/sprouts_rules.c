/*
 * Bud to Bud's rules (sprouts.h): the drawing as a map of darts, corners, contours and faces; the moves; the notation.
 * No engine, no picture.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "games/sprouts.h"

void bud_new(bud_pos *p, int buds)
{
    memset(p, 0, sizeof *p);
    p->spots = (uint8_t)(buds < BUD_MIN ? BUD_MIN : buds > BUD_MAX ? BUD_MAX : buds);
    p->faces = 1;
    memset(p->first, -1, sizeof p->first);
}

int bud_corners(const bud_pos *p, int s, int c[3])
{
    if (p->deg[s] >= 3) return 0;
    c[0] = c[1] = p->first[s];
    if (p->deg[s] < 2) return 1;
    c[1] = p->next[c[0]];
    if (c[1] < c[0]) { int t = c[0]; c[0] = c[1]; c[1] = t; }
    return 2;
}

int bud_face(const bud_pos *p, int s, int corner) { return corner < 0 ? p->lone[s] : p->face[corner]; }

int bud_contour(const bud_pos *p, int s, int corner)
{
    if (corner < 0) return s;
    int low = s, d = corner;
    do {
        if (p->from[d] < low) low = p->from[d];
        d = bud_on(p, d);
    } while (d != corner);
    return low;
}

uint32_t bud_contours(const bud_pos *p, int face)
{
    uint32_t r = 0;
    uint8_t seen[BUD_DARTS] = {0};
    for (int s = 0; s < p->spots; s++)
        if (!p->deg[s] && p->lone[s] == face) r |= 1u << s;
    for (int d = 0; d < 4 * p->moves; d++) {
        if (seen[d] || p->face[d] != face) continue;
        int low = p->from[d], e = d;
        do {
            seen[e] = 1;
            if (p->from[e] < low) low = p->from[e];
            e = bud_on(p, e);
        } while (e != d);
        r |= 1u << low;
    }
    return r;
}

/* the living buds of a face: how many (a bud on both sides of a line of it once), their lives */
static int living(const bud_pos *p, int face, int *lives)
{
    int n = 0;
    *lives = 0;
    for (int s = 0; s < p->spots; s++) {
        int c[3], k = bud_corners(p, s, c);
        if (k && (bud_face(p, s, c[0]) == face || (k == 2 && bud_face(p, s, c[1]) == face))) {
            n++;
            *lives += 3 - p->deg[s];
        }
    }
    return n;
}

int bud_lives(const bud_pos *p, int face)
{
    int l;
    living(p, face, &l);
    return l;
}

int bud_alive(const bud_pos *p, int face) { return bud_lives(p, face) >= 2; }

/* the bits of the contours of m's face but the stem's own */
static uint32_t floating(const bud_pos *p, const bud_move *m)
{
    return bud_contours(p, bud_face(p, m->a, m->ca)) & ~(1u << bud_contour(p, m->a, m->ca));
}

int bud_check(const bud_pos *p, bud_move *m)
{
    if (p->over || m->a < 0 || m->b < 0 || m->a >= p->spots || m->b >= p->spots) return 0;
    if (p->deg[m->a] >= 3 || p->deg[m->b] >= 3 || (m->a == m->b && p->deg[m->a] > 1)) return 0;
    for (int e = 0; e < 2; e++) {
        int s = e ? m->b : m->a, c = e ? m->cb : m->ca;
        if (p->deg[s] ? c < 0 || c >= 4 * p->moves || p->from[c] != s : c != -1) return 0;
    }
    if (bud_face(p, m->a, m->ca) != bud_face(p, m->b, m->cb)) return 0;
    m->same = bud_contour(p, m->a, m->ca) == bud_contour(p, m->b, m->cb);
    return !(m->left & ~(m->same ? floating(p, m) : 0));
}

/* dart d (its bud and both ways set later) put just counterclockwise of dart c round its bud (c -1: alone) */
static void put(bud_pos *p, int d, int s, int c)
{
    p->from[d] = (int8_t)s;
    if (c < 0) {
        p->next[d] = p->prev[d] = (int8_t)d;
        p->first[s] = (int8_t)d;
        return;
    }
    int n = p->next[c];
    p->next[c] = (int8_t)d;
    p->prev[d] = (int8_t)c;
    p->next[d] = (int8_t)n;
    p->prev[n] = (int8_t)d;
}

static void paint(bud_pos *p, int d, int face)  /* a whole contour given to a face */
{
    int e = d;
    do {
        p->face[e] = (uint8_t)face;
        e = bud_on(p, e);
    } while (e != d);
}

int bud_make(bud_pos *p, bud_move m)
{
    if (!bud_check(p, &m)) return 0;
    int f = bud_face(p, m.a, m.ca), n = p->spots, k = 4 * p->moves, an = k, na = k + 1, nb = k + 2, bn = k + 3;
    uint32_t left = m.left;
    int8_t start[BUD_SPOTS];                    /* a dart of each contour that goes left */
    if (left)
        for (int d = 0; d < 4 * p->moves; d++)
            if (p->face[d] == f) start[bud_contour(p, p->from[d], d)] = (int8_t)d;
    put(p, an, m.a, m.ca);
    put(p, bn, m.b, m.a == m.b ? an : m.cb);    /* back to the same corner: its left side has nothing of the bud's */
    put(p, na, n, -1);
    put(p, nb, n, na);
    p->deg[m.a]++;
    p->deg[m.b]++;
    p->deg[n] = 2;
    p->spots++;
    p->moves++;
    p->face[an] = p->face[na] = p->face[nb] = p->face[bn] = (uint8_t)f;
    if (m.same) {
        int g = p->faces++;
        paint(p, an, g);
        for (int s = 0; s < n; s++) {
            if (!(left >> s & 1)) continue;
            if (!p->deg[s]) p->lone[s] = (uint8_t)g;
            else paint(p, start[s], g);
        }
    }
    int mover = p->side, more = 0;
    p->side ^= 1;
    for (int g = 0; g < p->faces && !more; g++) more = bud_alive(p, g);
    if (!more) p->over = (uint8_t)(1 + mover);
    return 1;
}

int bud_moves(const bud_pos *p, bud_move *out, int cap)
{
    int n = 0;
    if (p->over) return 0;
    struct { int8_t s, c, f, k; } q[2 * BUD_SPOTS];   /* the free corners, their faces, their contours */
    int nq = 0;
    for (int s = 0; s < p->spots; s++) {
        int c[3], k = bud_corners(p, s, c);
        for (int i = 0; i < k; i++, nq++) {
            q[nq].s = (int8_t)s;
            q[nq].c = (int8_t)c[i];
            q[nq].f = (int8_t)bud_face(p, s, c[i]);
            q[nq].k = (int8_t)bud_contour(p, s, c[i]);
        }
    }
    for (int f = 0; f < p->faces; f++) {
        if (!bud_alive(p, f)) continue;
        uint32_t all = bud_contours(p, f);
        for (int i = 0; i < nq; i++)
            for (int j = i; q[i].f == f && j < nq; j++) {
                if (q[j].f != f || (q[i].s == q[j].s && p->deg[q[i].s] > 1)) continue;
                bud_move m = {q[i].s, q[j].s, q[i].c, q[j].c, q[i].k == q[j].k, 0};
                uint32_t free = m.same ? all & ~(1u << q[i].k) : 0;
                if (i == j && !p->deg[m.a]) free &= free - 1;   /* a bare bud's ring has no outside: half is enough */
                for (uint32_t set = free;; set = (set - 1) & free) {
                    m.left = set;
                    if (n < cap) out[n] = m;
                    n++;
                    if (!set) break;
                }
            }
    }
    return n < cap ? n : cap;
}

int bud_same(const bud_pos *p, bud_move x, bud_move y)
{
    if (!bud_check(p, &x) || !bud_check(p, &y)) return 0;
    if (x.a == y.a && x.b == y.b && x.ca == y.ca && x.cb == y.cb) {
        if (x.left == y.left) return 1;
        return x.a == x.b && !p->deg[x.a] && y.left == (floating(p, &x) & ~x.left);
    }
    if (x.a != y.b || x.b != y.a || x.ca != y.cb || x.cb != y.ca) return 0;
    return !x.same || y.left == (floating(p, &x) & ~x.left);
}

char *bud_write(const bud_pos *p, bud_move m, char *s)
{
    for (int e = 0; e < 2; e++) {
        int b = e ? m.b : m.a, c[3];
        *s++ = (char)('a' + b);
        if (bud_corners(p, b, c) == 2) *s++ = (e ? m.cb : m.ca) == c[1] ? '1' : '0';
    }
    if (bud_check(p, &m) && m.same) {
        *s++ = '.';
        for (int b = 0; b < p->spots; b++)
            if (m.left >> b & 1) *s++ = (char)('a' + b);
    }
    *s = 0;
    return s;
}

const char *bud_read(const bud_pos *p, const char *s, bud_move *m)
{
    memset(m, 0, sizeof *m);
    for (int e = 0; e < 2; e++) {
        int b = *s - 'a', c[3], k;
        if (b < 0 || b >= p->spots || !(k = bud_corners(p, b, c))) return NULL;
        s++;
        if (k == 2) {
            if (*s != '0' && *s != '1') return NULL;
            c[0] = c[*s++ - '0'];
        }
        if (e) { m->b = (int8_t)b; m->cb = (int8_t)c[0]; }
        else { m->a = (int8_t)b; m->ca = (int8_t)c[0]; }
    }
    int cut = *s == '.';
    if (cut)
        for (s++; *s >= 'a' && *s < 'a' + p->spots; s++) m->left |= 1u << (*s - 'a');
    return bud_check(p, m) && m->same == cut ? s : NULL;
}

int bud_play(bud_game *g, const char *note)
{
    bud_move m;
    const char *end = bud_read(bud_now(g), note, &m);
    if (g->ply >= BUD_MOVES || !end || (*end && *end != '~' && *end != '<' && *end != '>')) return 0;
    if (strlen(note) >= sizeof g->note[0]) return 0;
    g->pos[g->ply + 1] = g->pos[g->ply];
    if (!bud_make(&g->pos[g->ply + 1], m)) return 0;
    strcpy(g->note[g->ply++], note);
    return 1;
}
