/*
 * Clear the Arrows' levels: src/games/arrowescape_levels.h. Our own boards: no published or commercial set is used.
 * Each level is a shape of its own: a silhouette drawn by hand (src/games/arrowescape_shapes.h: animals, things,
 * symbols, a few letters), filled with arrows. Each chapter has its idea and its size (short bent arrows in little
 * icons of about 11 squares; long arrows, about 10; spirals and interlocks, about 13; then the long arrows' chapters,
 * each one's arrows longer and its boards bigger: 19 to 21 squares, arrows of 8 on average; 21 to 23, about 9; the
 * largest, 24 to 25, the longest arrows, 9 and a half, dozens a board). Every shape drawn for a chapter is filled many times with the rules'
 * maker (arx_make with its mask, from fixed seeds: winding arrows laid backwards, in mirrored or half-turned pairs when
 * the shape is the same so, else one by one), set at the chapter's size (chapters 1 to 3 as drawn; past them scaled up,
 * each square of the board in the shape when half of it is); the holes the maker leaves are filled (patch(): in the
 * long arrows' chapters by the arrows next to them grown into them first, then) with arrows of two squares (else one)
 * when the board can still be cleared, so the outline stays whole. A board is kept when it can be cleared, when its
 * arrows are not all free at the start, when its depth (the rounds of taking every free arrow at once) is in the
 * chapter's range, when it has the chapter's feature (past chapter 1, at most 15% of its arrows straight or single
 * squares; past chapter 3, the arrows' least mean length).
 * The difficulty is measured (measure()): the depth, the share of arrows blocked at the start, the arrows, and the
 * mistakes of a near-sighted player (tapping arrows whose next square is clear). The chapter's 25 levels follow the
 * difficulty curve of the levels before the shapes (CURVE: their measured scores, easy first levels, then rising to
 * the chapter's showpiece; past chapter 3 scaled down to what the long arrows' boards reach): each level gets a shape and one of its boards, every shape once, the boards as near the
 * curve as can be (an optimal assignment), the hard ones got wrong by the near-sighted player, the shape kept whole
 * (few squares left empty), long winding arrows. Deterministic (fixed seeds).
 *   gcc -O2 -Iapps/boardgames/src -o /tmp/arxgen apps/boardgames/tools/arrowescape_gen.c -lm && \
 *       /tmp/arxgen > apps/boardgames/src/games/arrowescape_levels.h
 * The levels' difficulty table: the same with -DARX_TABLE, run with no output file. The shapes' sheet (each shape
 * at its chapter's size, as text): -DARX_SHEET.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#define ARX_GEN
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/arrowescape_rules.c"
#include "games/arrowescape_shapes.h"

#define PER (ARX_LEVELS / ARX_CHAPTERS)
#define POOL 120                                /* boards kept a shape, at most (48 in chapters 1 to 3) */

typedef struct { int rounds, n, decoys; double free, naive, score; } metric;   /* measure() */

typedef struct {
    char text[ARX_TEXT];
    int rounds, n, w, h, lost, edge;            /* lost: the shape's squares left empty; edge: those on its outline */
    double look;
    metric m;
} cand;

/* a chapter: the shapes' size (the longest side: tlo..thi; 0: as drawn), the arrows' lengths lo..hi, how much they bend
 * and run along each other, how deep the maker digs (deep_lo..deep_hi), the depth's range; need: 0 short bent arrows,
 * 1 long arrows, 2 spirals (an arrow turning the same way three times running), 3 a shape not a rectangle; intro: its
 * first levels, easy ones that show its idea; naive: the least mistakes of the near-sighted player past them; len:
 * the arrows' least mean length (0: any; past it, the long arrows' chapters: holes grown into, the curve scaled);
 * tries: the boards made a shape */
typedef struct {
    int tlo, thi, lo, hi, turn, hug, deep_lo, deep_hi, dlo, dhi, need, intro;
    double naive, len;
    int tries;
} chapter;

static const chapter CH[ARX_CHAPTERS] = {
    {0, 0, 3, 5, 75, 30, 0, 40, 2, 5, 0, 3, 0.8, 0, 1500},
    {0, 0, 4, 9, 70, 40, 30, 90, 4, 12, 1, 1, 2, 0, 800},
    {0, 0, 5, 14, 85, 70, 40, 90, 5, 16, 2, 1, 3, 0, 500},
    {19, 21, 3, 12, 75, 50, 50, 100, 7, 24, 1, 0, 5, 7.5, 400},
    {21, 23, 3, 14, 75, 55, 60, 100, 8, 26, 3, 1, 6, 8.5, 500},
    {24, 25, 3, 16, 80, 60, 70, 100, 9, 32, 1, 0, 8, 9, 500},
};

/* the difficulty curve: the measured scores (measure()) of the levels before the shapes, level by level */
static const double CURVE[ARX_LEVELS] = {
    3.05, 3.30, 3.49, 5.60, 5.82, 6.08, 6.32, 6.53, 6.70, 6.78,
    6.86, 6.94, 7.03, 7.09, 7.19, 7.32, 7.65, 7.84, 7.95, 8.43,
    8.79, 8.95, 9.62, 9.90, 9.99, 5.90, 10.04, 10.19, 10.52, 10.70,
    11.00, 11.24, 11.51, 11.77, 12.11, 12.35, 12.40, 13.13, 13.65, 13.77,
    14.73, 15.12, 15.63, 16.48, 16.97, 17.88, 19.43, 20.56, 25.01, 25.28,
    11.10, 12.25, 12.61, 13.81, 14.12, 14.79, 15.31, 15.94, 16.47, 17.46,
    17.86, 18.76, 19.17, 19.40, 19.92, 20.50, 20.88, 21.93, 22.21, 23.23,
    25.20, 26.79, 28.12, 31.71, 32.04, 18.65, 22.14, 23.95, 26.89, 28.00,
    32.71, 35.38, 35.46, 39.30, 41.43, 47.44, 49.19, 49.88, 52.47, 55.43,
    58.94, 63.57, 66.59, 70.68, 73.23, 80.65, 82.94, 88.64, 101.90, 108.56,
    23.09, 31.27, 35.66, 37.17, 40.76, 44.57, 49.09, 55.79, 59.92, 60.62,
    70.81, 75.27, 79.52, 81.82, 86.99, 90.25, 93.21, 97.03, 102.81, 108.22,
    117.84, 119.59, 133.94, 146.00, 162.15, 65.39, 91.79, 110.66, 125.74, 133.89,
    134.19, 151.18, 155.44, 166.85, 168.76, 181.47, 182.27, 192.68, 197.33, 200.12,
    204.92, 206.75, 215.64, 222.33, 238.07, 251.79, 252.39, 272.18, 301.01, 351.28,
};

/* ---- the shapes ------------------------------------------------------------------------------------------------- */
/* shape s as drawn: its size; mask (ARX_CELLS) */
static void art_mask(int s, int *w, int *h, uint8_t *mask)
{
    const char *r = ARX_ART[s].rows;
    int x = 0, y = 0;
    *w = 0;
    memset(mask, 0, ARX_CELLS);
    for (;; r++) {
        if (*r == '|' || !*r) {
            if (x > *w) *w = x;
            y++;
            x = 0;
            if (!*r) break;
            continue;
        }
        if (x < ARX_MAXW && y < ARX_MAXH) mask[x + y * ARX_MAXW] = *r == '#';
        x++;
    }
    *h = y;
}

/* shape s set with its longest side t (0: as drawn): w x h, mask (w x h, row by row); each square in when half of it
 * is (4 x 4 points of it looked at) */
static void art_at(int s, int t, int *w, int *h, uint8_t *mask)
{
    static uint8_t src[ARX_CELLS];
    int w0, h0;
    art_mask(s, &w0, &h0, src);
    int big = w0 > h0 ? w0 : h0;
    if (t <= 0) t = big;
    *w = (w0 * t + big / 2) / big;
    *h = (h0 * t + big / 2) / big;
    if (*w < 1) *w = 1;
    if (*h < 1) *h = 1;
    for (int y = 0; y < *h; y++)
        for (int x = 0; x < *w; x++) {
            int hit = 0;
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) {
                    int sx = (int)((x + (i + 0.5) / 4) * w0 / *w), sy = (int)((y + (j + 0.5) / 4) * h0 / *h);
                    hit += src[sx + sy * ARX_MAXW];
                }
            mask[x + y * *w] = hit >= 8;
        }
}

/* ---- the boards ------------------------------------------------------------------------------------------------- */
static void mirror_text(const arx_map *m, char *out)
{
    static arx_map t;
    t = *m;
    for (int i = 0; i < t.n; i++) t.p[i] = image(m, &m->p[i], 0);
    arx_text(&t, out);
}

/* the arrows' make-up: their mean length, the share straight (no bend: single squares too), single squares, the
 * longest run of turns the same way */
typedef struct { double len, straight, single; int spiral; } makeup;

static makeup makeup_of(const arx_map *m)
{
    makeup u = {0, 0, 0, 0};
    for (int i = 0; i < m->n; i++) {
        const arx_piece *p = &m->p[i];
        u.len += p->len;
        u.straight += arx_bends(m, i) == 0;
        u.single += p->len == 1;
        int run = 0, sense = 0, last = (p->dir + 2) & 3;
        for (int k = 0; k + 1 < p->len; k++) {
            if (p->step[k] != last) {
                int sn = ((p->step[k] - last) & 3) == 1 ? 1 : -1;
                run = sn == sense ? run + 1 : 1;
                sense = sn;
                if (run > u.spiral) u.spiral = run;
            }
            last = p->step[k];
        }
    }
    u.len /= m->n;
    u.straight /= m->n;
    u.single /= m->n;
    return u;
}

static int has(const arx_map *m, int ch, int need)
{
    makeup u = makeup_of(m);
    if (ch > 0 && u.straight > 0.15) return 0;
    if (need == 0) return u.len >= 2.5 && u.len <= 4.5 && u.single <= 0.15 && u.straight <= 0.35;
    if (need == 1) return u.len >= 4.5;
    if (need == 2) return u.spiral >= 3 && u.len >= 5;
    return u.len >= 3.5;
}

/* a board that looks designed: long winding arrows, mirrored when the shape is */
static double look_of(const arx_map *m)
{
    makeup u = makeup_of(m);
    char a[ARX_TEXT], b[ARX_TEXT];
    arx_text(m, a);
    mirror_text(m, b);
    return (strcmp(a, b) ? 0 : 0.3) + 0.08 * u.len - 0.8 * u.straight;
}

/* ---- how hard a board is, measured ------------------------------------------------------------------------------
 * free: the share of the arrows free at the start; decoys: the arrows at the start whose next square is clear but
 * whose way out is not; naive: the mistakes of a near-sighted player, on average over 200 games (40 past 40 arrows:
 * each tap on an arrow whose next square is clear, at random, never twice on an arrow until another has left) */
static void measure(const arx_map *m, metric *mt)
{
    int f0;
    mt->rounds = arx_rounds(m, &f0);
    mt->n = m->n;
    mt->free = (double)f0 / m->n;
    arx_game g;
    g.m = *m;
    arx_begin(&g);
    mt->decoys = 0;
    for (int i = 0; i < m->n; i++) {
        int gap = 0;
        mt->decoys += !arx_free(&g, i) && (arx_blocker(&g, i, &gap) < 0 || gap > 0);
    }
    uint32_t r = pr_seed(77);
    long bumps = 0;
    int games = m->n > 40 ? 40 : 200;          /* (fewer on the big boards: the same measure, sooner) */
    for (int t = 0; t < games; t++) {
        arx_game p = g;
        uint8_t tried[ARX_MAXP] = {0};
        for (int k = 0; k < 6 * m->n && !arx_solved(&p); k++) {
            int look[ARX_MAXP], nl = 0, any[ARX_MAXP], na = 0;
            for (int i = 0; i < m->n; i++) {
                if (p.gone[i] || tried[i]) continue;
                any[na++] = i;
                int gap = 0;
                if (arx_blocker(&p, i, &gap) < 0 || gap > 0) look[nl++] = i;
            }
            if (!na) break;
            int i = nl ? look[pr_below(&r, nl)] : any[pr_below(&r, na)], left = p.left;
            arx_tap(&p, i, NULL);
            if (p.left != left) memset(tried, 0, sizeof tried);
            else tried[i] = 1;
        }
        bumps += p.mistakes;
    }
    mt->naive = (double)bumps / games;
    /* the score: the depth, the near-sighted player's mistakes, the arrows blocked at the start, the arrows */
    mt->score = mt->rounds + 1.5 * mt->naive + 2 * (1 - mt->free) + m->n / 20.0;
}

#if defined ARX_TABLE                           /* the shipped levels' table: -DARX_TABLE */
#include "games/arrowescape_levels.h"
int main(void)
{
    (void)CH, (void)CURVE, (void)look_of, (void)has, (void)art_at;
    double sum[ARX_CHAPTERS][8] = {{0}};
    int trivial = 0;
    printf("lvl depth arrows len straight free decoys naive score  board\n");
    for (int lv = 0; lv < ARX_LEVELS; lv++) {
        static arx_map m;
        metric mt;
        arx_parse(&m, arx_levels[lv]);
        measure(&m, &mt);
        makeup u = makeup_of(&m);
        printf("%4d %3d %4d %5.1f %5.2f %5.2f %3d %5.2f %6.2f  %s\n", lv + 1, mt.rounds, mt.n, u.len, u.straight,
               mt.free, mt.decoys, mt.naive, mt.score, arx_levels[lv]);
        int triv = mt.naive < 1 || mt.rounds <= 2;
        double *s = sum[lv / PER];
        s[0] += mt.rounds; s[1] += mt.n; s[2] += mt.naive; s[3] += mt.score; s[4] += triv;
        int cells = 0, single = 0;
        for (int i = 0; i < m.n; i++) { cells += m.p[i].len; single += m.p[i].len == 1; }
        s[5] += cells; s[6] += single; s[7] += u.straight * m.n;
        trivial += lv >= 3 && triv;
    }
    printf("\nchapter depth arrows naive score trivial  mean-length single straight\n");
    for (int c = 0; c < ARX_CHAPTERS; c++)
        printf("%7d %5.1f %6.1f %5.2f %5.1f %4.0f  %8.2f %5.1f%% %5.1f%%\n", c + 1, sum[c][0] / PER, sum[c][1] / PER,
               sum[c][2] / PER, sum[c][3] / PER, sum[c][4], sum[c][5] / sum[c][1], 100 * sum[c][6] / sum[c][1],
               100 * sum[c][7] / sum[c][1]);
    printf("trivial levels from level 4 (near-sighted mistakes < 1 or depth <= 2): %d\n", trivial);
    return 0;
}
#elif defined ARX_SHEET                         /* the shapes at their chapters' sizes: -DARX_SHEET */
int main(void)
{
    (void)CURVE, (void)look_of, (void)has, (void)measure;
    static uint8_t mask[ARX_CELLS];
    for (int s = 0; s < ARX_ARTS; s++) {
        const chapter *C = &CH[ARX_ART[s].chapter - 1];
        int w, h;
        art_at(s, C->thi, &w, &h, mask);
        printf("%d %s %dx%d\n", ARX_ART[s].chapter, ARX_ART[s].name, w, h);
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) putchar(mask[x + y * w] ? '#' : '.');
            putchar('\n');
        }
    }
    return 0;
}
#else
/* the least cost of giving each of n rows a column of its own (n <= m): row i's column in col[i] (the Hungarian
 * method) */
#define BIG 1e6
static void assign(int n, int m, double cost[][ARX_ARTS + 1], int *col)
{
    static double u[PER + 1], v[ARX_ARTS + 1], minv[ARX_ARTS + 1];
    static int p[ARX_ARTS + 1], way[ARX_ARTS + 1];
    static uint8_t used[ARX_ARTS + 1];
    memset(u, 0, sizeof u);
    memset(v, 0, sizeof v);
    memset(p, 0, sizeof p);
    for (int i = 1; i <= n; i++) {
        p[0] = i;
        int j0 = 0;
        for (int j = 0; j <= m; j++) { minv[j] = 1e18; used[j] = 0; }
        do {
            used[j0] = 1;
            int i0 = p[j0], j1 = 0;
            double delta = 1e18;
            for (int j = 1; j <= m; j++)
                if (!used[j]) {
                    double c = cost[i0][j] - u[i0] - v[j];
                    if (c < minv[j]) { minv[j] = c; way[j] = j0; }
                    if (minv[j] < delta) { delta = minv[j]; j1 = j; }
                }
            for (int j = 0; j <= m; j++)
                if (used[j]) { u[p[j]] += delta; v[j] -= delta; }
                else minv[j] -= delta;
            j0 = j1;
        } while (p[j0]);
        do {
            int j1 = way[j0];
            p[j0] = p[j1];
            j0 = j1;
        } while (j0);
    }
    for (int j = 1; j <= m; j++)
        if (p[j]) col[p[j] - 1] = j - 1;
}

/* the squares of the shape's outline (a square of it next to a square not of it, or the edge) the board left empty:
 * the board (cut down to what it kept) laid where it overlaps the mask the most */
static void align(const uint8_t *mask, int w, int h, const arx_map *b, int *bx, int *by)
{
    int best = -1;
    *bx = *by = 0;
    for (int oy = 0; oy + b->h <= h; oy++)
        for (int ox = 0; ox + b->w <= w; ox++) {
            int s = 0;
            for (int y = 0; y < b->h; y++)
                for (int x = 0; x < b->w; x++) s += b->shape[x + y * b->w] && mask[x + ox + (y + oy) * w];
            if (s > best) { best = s; *bx = ox; *by = oy; }
        }
}

/* hole (x, y) taken by an arrow next to it, no longer than ARX_MAXLEN: its tail grown into it (never on its own way
 * out, a neck behind its head), else its head moved onto it (its old head the neck, its body off its new way out);
 * kept when the board can still be cleared; 1: taken */
static int grow_into(arx_map *b, int x, int y)
{
    for (int i = 0; i < b->n; i++) {
        arx_piece *p = &b->p[i], was = *p;
        int cells[ARX_MAXLEN], n = arx_cells(b, i, cells), tx = cells[n - 1] % b->w, ty = cells[n - 1] / b->w;
        if (n >= ARX_MAXLEN) continue;
        for (int d = 0; d < 4 && !on_way(p->x, p->y, p->dir, x, y); d++) {
            if (tx + ARX_DX[d] != x || ty + ARX_DY[d] != y || (n == 1 && d != ((p->dir + 2) & 3))) continue;
            p->step[n - 1] = (int8_t)d;
            p->len++;
            b->shape[x + y * b->w] = 1;
            if (arx_rounds(b, NULL) > 0) return 1;
            *p = was;
            b->shape[x + y * b->w] = 0;
        }
        for (int d = 0; d < 4; d++) {
            if (p->x + ARX_DX[d] != x || p->y + ARX_DY[d] != y) continue;
            int off = 1;
            for (int k = 0; k < n; k++) off &= !on_way(x, y, d, cells[k] % b->w, cells[k] / b->w);
            if (!off) continue;
            memmove(p->step + 1, p->step, (size_t)(n - 1));
            p->step[0] = (int8_t)((d + 2) & 3);
            p->x = (int8_t)x, p->y = (int8_t)y, p->dir = (int8_t)d, p->len++;
            b->shape[x + y * b->w] = 1;
            if (arx_rounds(b, NULL) > 0) return 1;
            *p = was;
            b->shape[x + y * b->w] = 0;
        }
    }
    return 0;
}

/* the holes the maker left in the shape, filled when it can: (grow: the long arrows' chapters) the arrows next to
 * them grown into them first, then an arrow of two squares (else one) laid on them, kept when the board can still be
 * cleared and keeps the chapter's feature (few straight arrows) */
static void patch(arx_map *b, const uint8_t *mask, int w, int h, int ch, int need, int grow)
{
    int bx, by;
    align(mask, w, h, b, &bx, &by);
    for (int more = grow; more;) {
        more = 0;
        for (int y = 0; y < b->h; y++)
            for (int x = 0; x < b->w; x++)
                if (!b->shape[x + y * b->w] && mask[x + bx + (y + by) * w]) more |= grow_into(b, x, y);
    }
    for (int len = 2; len >= 1; len--)
        for (int y = 0; y < b->h; y++)
            for (int x = 0; x < b->w; x++) {
                if (b->shape[x + y * b->w] || !mask[x + bx + (y + by) * w] || b->n >= ARX_MAXP) continue;
                for (int d = 0; d < 4; d++) {
                    int tx = x - ARX_DX[d], ty = y - ARX_DY[d];   /* its tail behind its head */
                    if (len == 2 && (tx < 0 || ty < 0 || tx >= b->w || ty >= b->h || b->shape[tx + ty * b->w] ||
                                     !mask[tx + bx + (ty + by) * w]))
                        continue;
                    arx_piece *p = &b->p[b->n];
                    memset(p, 0, sizeof *p);
                    p->x = (int8_t)x, p->y = (int8_t)y, p->dir = (int8_t)d, p->len = (int8_t)len;
                    p->step[0] = (int8_t)((d + 2) & 3);
                    b->n++;
                    b->shape[x + y * b->w] = 1;
                    if (len == 2) b->shape[tx + ty * b->w] = 1;
                    if (arx_rounds(b, NULL) > 0 && has(b, ch, need)) break;
                    b->n--;
                    b->shape[x + y * b->w] = 0;
                    if (len == 2) b->shape[tx + ty * b->w] = 0;
                }
            }
}

static int edge_lost(const uint8_t *mask, int w, int h, const arx_map *b)
{
    int bx, by;
    align(mask, w, h, b, &bx, &by);
    int lost = 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            if (!mask[x + y * w]) continue;
            int rim = 0;
            for (int d = 0; d < 4; d++) {
                int nx = x + ARX_DX[d], ny = y + ARX_DY[d];
                rim |= nx < 0 || ny < 0 || nx >= w || ny >= h || !mask[nx + ny * w];
            }
            int kx = x - bx, ky = y - by;
            int kept = kx >= 0 && ky >= 0 && kx < b->w && ky < b->h && b->shape[kx + ky * b->w];
            lost += rim && !kept;
        }
    return lost;
}

/* what board b costs at level lv (its place k in its chapter): far from the curve (scaled by aim), a shape not kept
 * whole, plain arrows; BIG: not for this level */
static double cost_of(const cand *b, int lv, int k, const chapter *C, int cells, double aim)
{
    if (b->rounds < (lv < 3 ? 2 : 3)) return BIG;
    double c = 4 * fabs(log(b->m.score / (aim * CURVE[lv]))) + 8.0 * b->lost / cells +
               (lv / PER >= 3 ? 60.0 : 20.0) * b->edge / cells - 0.5 * b->look;   /* (a ragged outline: big shapes) */
    if (k >= C->intro && (b->m.naive < C->naive || b->rounds < 3)) c += 3;
    return c;
}

int main(void)
{
    static cand pool[ARX_ARTS][POOL];
    static int npool[ARX_ARTS], cells_of[ARX_ARTS];
    static cand out[ARX_LEVELS];
    static int shape_of[ARX_LEVELS];
    printf("/* Clear the Arrows' levels: made by tools/arrowescape_gen.c (our own boards; do not edit), each level a "
           "shape of\n * its own (arrowescape_shapes.h). Each level: its board, rows from the top split by '|' "
           "(arrowescape.h). */\n");
    for (int ch = 0; ch < ARX_CHAPTERS; ch++) {
        const chapter *C = &CH[ch];
        int cols[ARX_ARTS], m = 0;
        for (int s = 0; s < ARX_ARTS; s++) {
            if (ARX_ART[s].chapter != ch + 1) continue;
            uint32_t r = pr_seed(9300u + (uint32_t)s * 7919u);
            static uint8_t mask[ARX_CELLS];
            int n = 0, why[4] = {0};
            for (int k = 0; k < C->tries && n < (C->len > 0 ? POOL : 48); k++) {
                int t = C->tlo ? C->tlo + (int)pr_below(&r, (uint32_t)(C->thi - C->tlo + 1)) : 0, w, h;
                art_at(s, t, &w, &h, mask);
                int cells = 0;
                for (int c = 0; c < w * h; c++) cells += mask[c];
                arx_spec sp = {w, h, -1, ch >= 3 ? (int)pr_below(&r, 3) : pr_below(&r, 4) == 0, C->lo, C->hi,
                               C->turn, C->hug, C->deep_lo + (int)pr_below(&r, (uint32_t)(C->deep_hi - C->deep_lo + 1)),
                               mask};
                static arx_map mp;
                if (!arx_make(&mp, &sp, pr_next(&r))) { why[0]++; continue; }
                patch(&mp, mask, w, h, ch, C->need, C->len > 0);
                int f0, rounds = arx_rounds(&mp, &f0);
                if (rounds < C->dlo || rounds > C->dhi || f0 * 10 > mp.n * 6 || mp.n < 3) { why[1]++; continue; }
                if (ch == ARX_CHAPTERS - 1 && (mp.w * mp.h < 380 || mp.n < 30)) { why[2]++; continue; }
                if (!has(&mp, ch, C->need) || makeup_of(&mp).len < C->len) { why[3]++; continue; }
                cand *b = &pool[s][n];
                arx_text(&mp, b->text);
                b->rounds = rounds;
                b->n = mp.n;
                b->w = mp.w;
                b->h = mp.h;
                int kept = 0;
                for (int c = 0; c < mp.w * mp.h; c++) kept += mp.shape[c];
                b->lost = cells - kept;
                b->edge = edge_lost(mask, w, h, &mp);
                b->look = look_of(&mp);
                static arx_map back;            /* measured as the level will read it (its arrows in board order) */
                arx_parse(&back, b->text);
                measure(&back, &b->m);
                cells_of[s] = cells;
                n++;
            }
            npool[s] = n;
            if (n) cols[m++] = s;
            else fprintf(stderr, "  chapter %d: %s: no board (unfilled %d, depth %d, size %d, arrows %d)\n", ch + 1,
                         ARX_ART[s].name, why[0], why[1], why[2], why[3]);
        }
        if (m < PER) { fprintf(stderr, "chapter %d: only %d shapes filled\n", ch + 1, m); return 1; }
        /* the long arrows' chapters: fewer arrows, fewer mistakes for the near-sighted player, so lower scores than the
         * curve's (the levels before the shapes); the curve scaled down to what their boards reach (the third shape's
         * hardest board at the chapter's last level), so that the hardest boards still go last */
        double aim = 1;
        if (C->len > 0) {
            double top[ARX_ARTS];
            for (int j = 0; j < m; j++) {
                top[j] = 0;
                for (int b = 0; b < npool[cols[j]]; b++)
                    if (pool[cols[j]][b].m.score > top[j]) top[j] = pool[cols[j]][b].m.score;
            }
            for (int i = 0; i < 3; i++)         /* (the three highest first) */
                for (int j = i + 1; j < m; j++)
                    if (top[j] > top[i]) { double t = top[i]; top[i] = top[j]; top[j] = t; }
            aim = top[2] / CURVE[ch * PER + PER - 1];
            if (aim > 1) aim = 1;
        }
        static double cost[PER + 1][ARX_ARTS + 1];
        static int best[PER][ARX_ARTS];
        for (int k = 0; k < PER; k++)
            for (int j = 0; j < m; j++) {
                int s = cols[j], lv = ch * PER + k;
                double bc = BIG * 10;
                for (int b = 0; b < npool[s]; b++) {
                    double c = cost_of(&pool[s][b], lv, k, C, cells_of[s], aim);
                    if (c < bc) { bc = c; best[k][j] = b; }
                }
                if (lv == 0 && strcmp(ARX_ART[s].name, "heart")) bc += BIG;   /* the first shape seen: the heart */
                cost[k + 1][j + 1] = bc;
            }
        int col[PER];
        assign(PER, m, cost, col);
        for (int k = 0; k < PER; k++) {
            int s = cols[col[k]], lv = ch * PER + k;
            out[lv] = pool[s][best[k][col[k]]];
            shape_of[lv] = s;
            fprintf(stderr, "%4d %-18s %2dx%-2d depth %2d arrows %3d naive %6.2f score %6.2f (curve %6.2f) lost %d (edge %d)\n",
                    lv + 1, ARX_ART[s].name, out[lv].w, out[lv].h, out[lv].rounds, out[lv].n, out[lv].m.naive,
                    out[lv].m.score, aim * CURVE[lv], out[lv].lost, out[lv].edge);
        }
        fprintf(stderr, "chapter %d: %d shapes filled\n", ch + 1, m);
    }
    printf("const char *const arx_levels[ARX_LEVELS] = {\n");
    for (int l = 0; l < ARX_LEVELS; l++)
        printf("    \"%s\",   /* %d: %s, depth %d */\n", out[l].text, l + 1, ARX_ART[shape_of[l]].name, out[l].rounds);
    printf("};\n");
    return 0;
}
#endif
