/*
 * Bud to Bud's rules and pen (src/games/sprouts_rules.c, sprouts_ink.c).
 * The rules, on the topology: the first moves counted by hand, the notation, refusals, random games with every move of
 * every position made and checked (Euler's count, the corners, the lives, the length of a game), two and three buds
 * played out in full (theory: the second player wins the first, the first player the second).
 * The pen, on the drawing: random games drawn from their notes, the drawing checked against the topology after each stem
 * and after its rest (no two lines touch, the ends round each bud in their order, each space what it is), the same twice;
 * then a shaky finger along random legal stems: what it draws is always a move, always drawable (while the finger is still
 * down as after), and the one meant.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/sprouts.h"
#include "games/sprouts_ink.c"                /* the pen, with its insides: its triangles check its drawing */

static int fails;
static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fails += !ok;
}

static uint64_t rs = 88172645463325252ull;
static int rnd(int n)
{
    rs ^= rs << 13;
    rs ^= rs >> 7;
    rs ^= rs << 17;
    return (int)((rs >> 11) % (uint64_t)n);
}

/* the map holds together: rotations closed, faces the same along each contour, Euler's formula */
static int sound(const bud_pos *p)
{
    int nd = 4 * p->moves, up[BUD_SPOTS], comps = 0;
    for (int d = 0; d < nd; d++)
        if (p->prev[p->next[d]] != d || p->from[p->next[d]] != p->from[d] || p->face[bud_on(p, d)] != p->face[d] ||
            p->from[bud_on(p, d)] != p->from[d ^ 1] || p->face[d] >= p->faces) return 0;
    for (int s = 0; s < p->spots; s++) {
        int n = 0, d = p->first[s];
        if (d >= 0) do { n++; d = p->next[d]; } while (d != p->first[s] && n < 9);
        if (n != p->deg[s] || n > 3) return 0;
        up[s] = s;
    }
    for (int d = 0; d < nd; d++) {
        int a = p->from[d], b = p->from[d ^ 1];
        while (up[a] != a) a = up[a];
        while (up[b] != b) b = up[b];
        up[a] = b;
    }
    for (int s = 0; s < p->spots; s++) comps += up[s] == s;
    return p->spots - nd / 2 + p->faces == 1 + comps;
}

/* who wins when both play perfectly: every move tried */
static long tried;
static int mover_wins(const bud_pos *p)
{
    bud_move m[256];
    int n = bud_moves(p, m, 256);
    for (int i = 0; i < n; i++) {
        bud_pos q = *p;
        bud_make(&q, m[i]);
        tried++;
        if (q.over || !mover_wins(&q)) return 1;
    }
    return 0;
}

static void rules(void)
{
    static bud_move m[BUD_LIST];
    static bud_game g;
    char nm[160];
    bud_pos p;
    for (int n = 2; n <= BUD_MAX; n++) {        /* n (n - 1) / 2 pairs; a ring round any of the others: 2^(n-1) / 2 ways */
        bud_new(&p, n);
        int want = n * (n - 1) / 2 + n * (1 << (n - 2));
        snprintf(nm, sizeof nm, "%d buds: %d first moves", n, want);
        check(nm, bud_moves(&p, m, BUD_LIST) == want);
    }
    memset(&g, 0, sizeof g);
    bud_new(&g.pos[0], 3);
    check("a stem joins two buds, a third grows on it", bud_play(&g, "ab") && bud_now(&g)->spots == 4 &&
          bud_now(&g)->deg[3] == 2 && bud_now(&g)->side == 1 && bud_now(&g)->faces == 1);
    check("back round the tree: two faces, c inside", bud_play(&g, "ab.c") && bud_now(&g)->faces == 2 &&
          bud_now(&g)->lone[2] == 1 && bud_now(&g)->deg[0] == 2);
    check("the drawing's part of a note is not read", bud_play(&g, "ca0~3f5a") || bud_play(&g, "ca1~3f5a"));
    int ply = g.ply;
    check("refused: a full bud, a bud alone twice, no such bud, nonsense", !bud_play(&g, "ab") && !bud_play(&g, "zz") &&
          !bud_play(&g, "") && !bud_play(&g, "d") && !bud_play(&g, "dd") && !bud_play(&g, "a?") && g.ply == ply);
    int ok = 1, legal = 1, notes = 1, once = 1, lens = 1, most = 0, count = 0, longest = 0;
    for (int k = 0; k < 1500; k++) {
        int buds = 2 + k % 5;
        bud_new(&p, buds);
        while (!p.over) {
            int n = bud_moves(&p, m, BUD_LIST);
            if (n > most) most = n;
            legal &= n > 0;
            for (int i = 0; i < n; i++) {
                bud_pos q = p;
                bud_move back;
                char s[64];
                int full = k % 10 == 0 || i == 0;
                if (!full) continue;
                legal &= bud_make(&q, m[i]);
                ok &= sound(&q);
                bud_write(&p, m[i], s);
                if ((int)strlen(s) > longest) longest = (int)strlen(s);
                const char *e = bud_read(&p, s, &back);
                notes &= e && !*e && bud_same(&p, m[i], back);
                for (int j = 0; k % 50 == 0 && j < i; j++) once &= !bud_same(&p, m[i], m[j]);
                count++;
            }
            bud_make(&p, m[rnd(n)]);
        }
        lens &= p.moves >= 2 * buds && p.moves <= 3 * buds - 1 && p.over == 1 + ((p.moves - 1) & 1);
    }
    snprintf(nm, sizeof nm, "1500 random games, %d moves made: the map stays sound (at most %d moves a turn)", count, most);
    check(nm, ok && legal && most < BUD_LIST);
    snprintf(nm, sizeof nm, "the notation says each move, and back (at most %d characters)", longest);
    check(nm, notes && longest <= 16);
    check("no move is listed twice", once);
    check("a game of n buds lasts 2 n to 3 n - 1 stems, the last one wins", lens);
    bud_new(&p, 2);
    check("two buds: the second player wins", !mover_wins(&p));
    tried = 0;
    bud_new(&p, 3);
    int w = mover_wins(&p);
    snprintf(nm, sizeof nm, "three buds: the first player wins (%ld positions)", tried);
    check(nm, w);
}

/* ---- the pen ---- */
/* NULL when the drawing is the position: no two lines touch, the buds' ends in the rules' order, each face what it is */
static const char *ink_sound(const ink *k, const bud_pos *p, double *gap)
{
    double g = 1e9;
    int nl = 2 * p->moves;
    for (int l = 0; l < nl; l++) {
        if (k->line[l].n < 1 || k->line[l].n > INK_POINTS) return "a line without points";
        for (int i = 0; i <= k->line[l].n; i++) {
            ink_pt a = line_at(k, p, l, i), b = line_at(k, p, l, i + 1);
            if (a.x < 0 || a.x > INK_W || a.y < 0 || a.y > INK_H) return "off the sheet";
            for (int s = 0; s < p->spots; s++) {
                if ((i == 0 && s == from_of(p, l)) || (i == k->line[l].n && s == to_of(p, l))) continue;
                double d = seg_dist(k->bud[s], a, b);
                if (d < 1e-3) return "a line over a bud";
                g = fmin(g, d);
            }
            for (int e = l; e < nl; e++)
                for (int j = e == l ? i + 1 : 0; j <= k->line[e].n; j++) {
                    ink_pt c = line_at(k, p, e, j), d = line_at(k, p, e, j + 1);
                    if (crosses(a, b, c, d)) return "two lines cross";
                }
        }
    }
    for (int s = 0; s < p->spots; s++) {        /* the ends round a bud */
        double was = 0, first = 0, turn = 0;
        int d = p->first[s], n = 0;
        if (d < 0) continue;
        do {
            ink_pt q = d & 1 ? line_at(k, p, d >> 1, k->line[d >> 1].n) : line_at(k, p, d >> 1, 1);
            double a = atan2(q.y - k->bud[s].y, q.x - k->bud[s].x);
            if (n++) turn += fmod(a - was + 12.566370614, 6.283185307);
            else first = a;
            was = a;
            d = p->next[d];
        } while (d != p->first[s]);
        turn += fmod(first - was + 12.566370614, 6.283185307);
        if (n > 1 && fabs(turn - 6.283185307) > 1e-3) return "the ends round a bud in another order";
    }
    mesh *m = mesh_new(k, p, 0);                /* the faces, flooded */
    if (!m) return "no triangles";
    const char *e = NULL;
    int f[MAXT], stack[MAXT], n = 0;
    for (int t = 0; t < m->nt; t++) {
        f[t] = -1;
        for (int i = 0; i < 3; i++)
            if (m->tl[t][i] >= 0 && m->tl[t][i] < EDGE) {
                int x = p->face[dart_at(m, t, i)];
                if (f[t] >= 0 && f[t] != x) e = "a triangle in two faces";
                f[t] = x;
            }
        for (int i = 0; i < 3; i++) {
            int s = m->bud[m->tv[t][i]];
            if (s >= 0 && !p->deg[s]) {
                if (f[t] >= 0 && f[t] != p->lone[s]) e = "a bare bud in another face";
                f[t] = p->lone[s];
            }
        }
        if (f[t] >= 0) stack[n++] = t;
    }
    while (n && !e) {
        int t = stack[--n];
        for (int i = 0; i < 3; i++) {
            int u = m->tn[t][i];
            if (m->tl[t][i] != FREE) continue;
            if (f[u] < 0) { f[u] = f[t]; stack[n++] = u; }
            else if (f[u] != f[t]) e = "something in another face";
        }
    }
    free(m);
    if (gap) *gap = g;
    return e;
}

static int same_ink(const ink *a, const ink *b, const bud_pos *p)
{
    for (int s = 0; s < p->spots; s++)
        if (a->bud[s].x != b->bud[s].x || a->bud[s].y != b->bud[s].y) return 0;
    for (int l = 0; l < 2 * p->moves; l++)
        if (a->line[l].n != b->line[l].n || memcmp(a->line[l].p, b->line[l].p, sizeof(ink_pt) * (size_t)a->line[l].n)) return 0;
    return 1;
}

/* the least room round a bud that can still be drawn from: to the nearest other one */
static double apart(const ink *k, const bud_pos *p)
{
    double g = 1e9;
    for (int a = 0; a < p->spots; a++)
        for (int b = 0; b < a; b++)
            if (p->deg[a] < 3 && p->deg[b] < 3) g = fmin(g, dist(k->bud[a], k->bud[b]));
    return g;
}

/* `games` random games drawn; every one of `each` other moves of each position too */
static void drawn(int games, int each)
{
    static bud_move m[BUD_LIST];
    static bud_game g;
    int moves = 0, tried = 0;
    double gap = 1e9, near = 1e9;
    const char *bad = NULL;
    char nm[160];
    for (int i = 0; i < games && !bad; i++) {
        ink k, k2;
        memset(&g, 0, sizeof g);
        bud_new(&g.pos[0], 2 + i % 5);
        ink_new(&k, 2 + i % 5);
        k2 = k;
        while (!bud_now(&g)->over && !bad) {
            const bud_pos *p = bud_now(&g);
            int n = bud_moves(p, m, BUD_LIST);
            char s[64];
            for (int j = 0; j < each && !bad; j++) {
                bud_move x = m[rnd(n)];
                bud_pos q = *p;
                ink z = k;
                bud_write(p, x, s);
                bud_make(&q, x);
                bad = ink_draw(&z, p, s) ? ink_sound(&z, &q, NULL) : "a legal move that can't be drawn";
                tried++;
            }
            bud_write(p, m[rnd(n)], s);
            if (bad) break;
            if (!ink_draw(&k, p, s) || !ink_draw(&k2, p, s) || !bud_play(&g, s)) { bad = "a legal move that can't be drawn"; break; }
            bad = ink_sound(&k, bud_now(&g), NULL);
            if (bad) break;
            ink_relax(&k, bud_now(&g), 0, INK_STEPS);
            for (int a = 0; a < INK_STEPS; a += 37) ink_relax(&k2, bud_now(&g), a, a + 37 < INK_STEPS ? a + 37 : INK_STEPS);
            double r;
            bad = ink_sound(&k, bud_now(&g), &r);
            if (!bad && !same_ink(&k, &k2, bud_now(&g))) bad = "the rest in pieces is another drawing";
            gap = fmin(gap, r);
            near = fmin(near, apart(&k, bud_now(&g)));
            moves++;
        }
    }
    if (bad) {
        printf("  after");
        for (int i = 0; i < g.ply; i++) printf(" %s", g.note[i]);
        printf(": %s\n", bad);
    }
    snprintf(nm, sizeof nm, "%d random games drawn, %d stems and %d more tried: every legal move, never a line on another", games, moves, tried);
    check(nm, !bad);
    snprintf(nm, sizeof nm, "at rest, lines and buds at least %.0f units apart (10 wanted: 3 pixels at 360 x 640)", gap);
    check(nm, gap >= 10);
    snprintf(nm, sizeof nm, "at rest, two buds with petals at least %.0f units apart (55 wanted)", near);
    check(nm, near >= 55);
}

/* a finger along random legal stems, `w` units off them */
static void finger(int games, double w, double want)
{
    static bud_move m[BUD_LIST];
    int n = 0, right = 0, none = 0, bad = 0;
    char nm[160];
    for (int i = 0; i < games; i++) {
        bud_pos p;
        ink k;
        bud_new(&p, 2 + i % 5);
        ink_new(&k, 2 + i % 5);
        while (!p.over) {
            int c = bud_moves(&p, m, BUD_LIST), la = 2 * p.moves, from = 1;
            char s[64], note[64];
            bud_move x = m[rnd(c)], got;
            bud_pos q = p;
            ink z = k;
            bud_write(&p, x, s);
            bud_make(&q, x);
            if (!ink_draw(&z, &p, s)) { bad++; break; }
            ink_trace *t = ink_trace_new(&k, &p, x.a);
            double a = rnd(628) / 100.0, b = rnd(628) / 100.0, f = 30 + rnd(70), g = 30 + rnd(70), run = 0, off;
            for (int l = la; l < la + 2; l++, from = 1)
                for (int j = from; j <= z.line[l].n + 1; j++) {
                    ink_pt e = line_at(&z, &q, l, j);
                    run += dist(e, line_at(&z, &q, l, j - 1));
                    ink_trace_to(t, e.x + w * sin(run / f + a), e.y + w * sin(run / g + b));
                }
            n++;
            if (!ink_trace_note(t, x.b, note, &off)) none++;
            else {
                const char *e = bud_read(&p, note, &got);
                ink y;
                z = k;
                q = p;
                if (!e || strlen(note) > 63 || !ink_draw(&z, &p, note) || !bud_make(&q, got) || ink_sound(&z, &q, NULL) ||
                    !ink_trace_draw(t, note, &y) || !same_ink(&z, &y, &q)) bad++;
                else right += bud_same(&p, x, got);
            }
            ink_trace_free(t);
            x = m[rnd(c)];
            bud_write(&p, x, s);
            if (!ink_draw(&k, &p, s)) { bad++; break; }
            bud_make(&p, x);
            ink_relax(&k, &p, 0, INK_STEPS);
        }
    }
    snprintf(nm, sizeof nm, "a finger up to %.0f units off (%.0f pixels at 360 x 640), %d stems: always one, always drawable", w, w * 0.32, n);
    check(nm, !none && !bad);
    snprintf(nm, sizeof nm, "  and the stem meant %.1f%% (%.0f%% wanted)", 100.0 * right / n, want);
    check(nm, 100.0 * right / n >= want);
}

int main(void)
{
    rules();
    drawn(12, 2);
    finger(10, 0, 100);
    finger(25, 25, 97);
    finger(25, 50, 94);
    printf("%s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
