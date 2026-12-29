/*
 * Pencil Grand Prix: the rules, the circuits' generator and the solver (no SDL; tested by tests/pencilgp_test.c). The
 * sheet, the notation and the rules: pencilgp.h.
 *
 * A circuit: a blob of big tiles grown at random on a small grid, one tile beside another; its outline is a loop
 * without a crossing, turning both ways. The loop's corners are nudged and rounded, the road gets a width at each
 * corner, and the start line goes on a straight. Then the solver drives it perfectly, backwards from the finish over
 * every point and every speed, and says whether it is worth racing (good()); if not, another one is drawn.
 * Whole numbers only: the same seed gives the same circuit everywhere.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdlib.h>
#include <string.h>

#include "games/pencilgp.h"

#define TILE 5                                  /* a tile's side, squares */
#define MARGIN 3                                /* from the sheet's edge to the outermost corners */
#define MAX_CORNERS 40
#define GAP (PG_ONE * 5 / 8)                    /* the grass between two parts of the road, at least */
#define EDGE (-2)                               /* a stroke may touch the pencil line itself */
#define TRIES 60
#define SKIP 2                                  /* the turns lost in the grass: fewer, and crashing beats braking */

/* the tiles there are, the tiles grown (and up to `more` - 1 more), the perfect lap's turns, its brakings, its top
 * speed (half squares a turn) */
static const struct { int cols, rows, tiles, more, par0, par1, brakes, top; } SIZE[PG_SIZES] = {
    {3, 3, 3, 2, 12, 20, 2, 6}, {3, 4, 5, 2, 19, 27, 3, 7}, {4, 5, 8, 2, 26, 36, 4, 8},
};

/* ---- whole numbers ----------------------------------------------------------------------------------------------- */
static uint32_t next(uint32_t *s)               /* a small generator (splitmix's 32-bit cousin) */
{
    uint32_t z = *s += 0x9e3779b9u;
    z = (z ^ z >> 16) * 0x21f0aaadu;
    z = (z ^ z >> 15) * 0x735a2d97u;
    return z ^ z >> 15;
}
static int upto(uint32_t *s, int n) { return (int)(next(s) >> 8) % n; }

static int root(int v)                          /* the whole square root */
{
    int r = 0;
    for (int b = 1 << 15; b; b >>= 1)
        if ((r + b) <= 46340 && (r + b) * (r + b) <= v) r += b;
    return r;
}
static int iabs(int v) { return v < 0 ? -v : v; }
static int sign(int v) { return (v > 0) - (v < 0); }

/* ---- the road ---------------------------------------------------------------------------------------------------- */
int pgp_room(const pgp_track *t, int fx, int fy)
{
    enum { N = PG_ONE / PG_SUB };
    if (fx < 0 || fy < 0 || fx >= t->w * PG_ONE || fy >= t->h * PG_ONE) return -4 * PG_ONE;
    int i = fx / N, j = fy / N, u = fx % N, v = fy % N;
    const int16_t *a = &t->field[j][i], *b = &t->field[j + 1][i];
    int s = (a[0] * (N - u) + a[1] * u) * (N - v) + (b[0] * (N - u) + b[1] * u) * v;
    return s >= 0 ? s / (N * N) : -((-s + N * N - 1) / (N * N));
}

/* a place across the start's road (fine units): on that road, not on another one beyond the grass beside it */
static int at_line(const pgp_track *t, int across) { return iabs(across - t->mid) < t->half[0] + PG_ONE / 4; }

int pgp_stroke(const pgp_track *t, int x, int y, int dx, int dy, int *past, int *ex, int *ey)
{
    int m = iabs(dx) > iabs(dy) ? iabs(dx) : iabs(dy), px = x * PG_ONE, py = y * PG_ONE;
    int was = (t->axis ? py : px) * t->dir - t->line * t->dir;
    int out = x + dx < 0 || y + dy < 0 || x + dx > t->w || y + dy > t->h;   /* (over the line but off the sheet: no) */
    for (int i = 1; i <= 8 * m; i++) {
        int qx = x * PG_ONE + PG_ONE / 8 * dx * i / m, qy = y * PG_ONE + PG_ONE / 8 * dy * i / m;
        int is = ((t->axis ? qy : qx) - t->line) * t->dir, near = at_line(t, t->axis ? qx : qy);
        if (pgp_room(t, qx, qy) < EDGE || (near && (is >= 0 ? was < 0 && out : was >= 0))) {
            if (ex) *ex = px;
            if (ey) *ey = py;
            return PG_GRASS;
        }
        if (near && was < 0 && is >= 0) {
            int to = ((t->axis ? y + dy : x + dx) * PG_ONE - t->line) * t->dir;
            if (past) *past = (to + PG_ONE / 2) / PG_ONE;
            return PG_LINE;
        }
        was = is;
        px = qx;
        py = qy;
    }
    return PG_OK;
}

/* ---- the generator ----------------------------------------------------------------------------------------------- */
typedef struct { int n, x[MAX_CORNERS], y[MAX_CORNERS]; } loop;

/* the outline of a blob of tiles, as grid corners in order (counterclockwise); 0: not one simple loop */
static int outline(uint32_t *s, int cols, int rows, int tiles, loop *l)
{
    uint8_t in[8][8] = {{0}};                   /* a border of empty tiles round it */
    in[1 + upto(s, rows)][1 + upto(s, cols)] = 1;
    for (int k = 1, miss = 0; k < tiles;) {
        int x = 1 + upto(s, cols), y = 1 + upto(s, rows);
        int by = in[y][x - 1] + in[y][x + 1] + in[y - 1][x] + in[y + 1][x];
        if (in[y][x] || !by || (by > 1 && upto(s, 12))) {   /* long arms rather than a lump */
            if (++miss > 400) return 0;
            continue;
        }
        in[y][x] = 1;
        k++;
    }
    int edges = 0, sx = 0, sy = 0;
    for (int y = 1; y <= rows; y++)
        for (int x = 1; x <= cols; x++) {
            if (!in[y][x]) continue;
            edges += !in[y][x - 1] + !in[y][x + 1] + !in[y - 1][x] + !in[y + 1][x];
            if (!in[y - 1][x]) { sx = x; sy = y; }
        }
    /* along the outline, the blob on the left: from (sx, sy) to the right under that tile */
    int x = sx, y = sy, d = 0;
    static const int8_t DX[4] = {1, 0, -1, 0}, DY[4] = {0, 1, 0, -1};
    l->n = 0;
    do {
        if (l->n >= MAX_CORNERS) return 0;
        for (int i = 0; i < l->n; i++)
            if (l->x[i] == x - 1 && l->y[i] == y - 1) return 0;   /* two tiles touching by a corner */
        l->x[l->n] = x - 1;
        l->y[l->n++] = y - 1;
        x += DX[d];
        y += DY[d];
        /* the tiles ahead of the corner (x, y): left and right of the way d */
        int lx = x - (d == 1 || d == 2), ly = y - (d == 2 || d == 3);
        int rx = x - (d == 2 || d == 3), ry = y - (d == 0 || d == 3);
        if (in[ry][rx]) d = (d + 3) & 3;
        else if (!in[ly][lx]) d = (d + 1) & 3;
    } while (x != sx || y != sy || d != 0);
    return l->n == edges;                       /* else a hole */
}

/* one point more of the middle line; 0: too many */
static int sample(pgp_track *t, int x, int y, int half)
{
    if (t->n >= PG_SAMPLES) return 0;
    if (t->n && t->mx[t->n - 1] == x && t->my[t->n - 1] == y) return 1;
    t->mx[t->n] = (int16_t)x;
    t->my[t->n] = (int16_t)y;
    t->half[t->n++] = (int16_t)half;
    return 1;
}

static int draw_road(pgp_track *t, uint32_t *s)
{
    int cols = SIZE[t->size].cols, rows = SIZE[t->size].rows;
    loop l;
    if (!outline(s, cols, rows, SIZE[t->size].tiles + upto(s, SIZE[t->size].more), &l)) return 0;
    int n = l.n, x[MAX_CORNERS], y[MAX_CORNERS], half[MAX_CORNERS], cut[MAX_CORNERS], straight[MAX_CORNERS], ns = 0;
    if (upto(s, 2))                             /* the other way round */
        for (int i = 0; i < n / 2; i++) {
            int a = l.x[i], b = l.y[i];
            l.x[i] = l.x[n - 1 - i]; l.y[i] = l.y[n - 1 - i];
            l.x[n - 1 - i] = a; l.y[n - 1 - i] = b;
        }
    for (int i = 0; i < n; i++) {               /* the straights: two sides in a row */
        int b = (i + 1) % n, c = (i + 2) % n;
        if (l.x[b] - l.x[i] == l.x[c] - l.x[b] && l.y[b] - l.y[i] == l.y[c] - l.y[b]) straight[ns++] = i;
    }
    if (!ns) return 0;
    int x0 = MAX_CORNERS, y0 = MAX_CORNERS, x1 = 0, y1 = 0;   /* the sheet is cut to the circuit: bigger squares */
    for (int i = 0; i < n; i++) {
        if (l.x[i] < x0) x0 = l.x[i];
        if (l.y[i] < y0) y0 = l.y[i];
        if (l.x[i] > x1) x1 = l.x[i];
        if (l.y[i] > y1) y1 = l.y[i];
    }
    t->w = 2 * MARGIN + TILE * (x1 - x0);
    t->h = 2 * MARGIN + TILE * (y1 - y0);
    int k = straight[upto(s, ns)];              /* the start's; the loop turned so that it comes first */
    for (int i = 0; i < n; i++) {
        int j = (k + i) % n;
        x[i] = (MARGIN + TILE * (l.x[j] - x0)) * PG_ONE;
        y[i] = (MARGIN + TILE * (l.y[j] - y0)) * PG_ONE;
        half[i] = PG_ONE * 5 / 4 + upto(s, 6) * PG_ONE / 8;
        cut[i] = 20 + upto(s, 12);              /* where the bend begins, in 64ths of the side */
    }
    t->axis = x[0] == x[1];
    t->dir = t->axis ? sign(y[1] - y[0]) : sign(x[1] - x[0]);
    int off = upto(s, 2) ? PG_ONE / 2 : -PG_ONE / 2;
    for (int i = 0; i < n; i++) {               /* the corners nudged; the start's straight stays straight */
        if (i < 3) {
            if (t->axis) x[i] += off;
            else y[i] += off;
            half[i] = PG_ONE * 7 / 4 + PG_ONE / 8 * upto(s, 3);
            cut[i] = 22;
            continue;
        }
        x[i] += (upto(s, 5) - 2) * PG_ONE / 4;
        y[i] += (upto(s, 5) - 2) * PG_ONE / 4;
    }
    t->line = (t->axis ? y[0] : x[0]) + t->dir * (TILE * PG_ONE / 2);
    t->mid = t->axis ? x[0] : y[0];
    t->n = 0;
    int ok = sample(t, t->axis ? t->mid : t->line, t->axis ? t->line : t->mid, half[0]);
    for (int i = 1; i <= n && ok; i++) {        /* a side, then the bend at its end (a parabola) */
        int a = i - 1, b = i % n, c = (i + 1) % n;
        int bx = x[b] + (x[a] - x[b]) * cut[b] / 64, by = y[b] + (y[a] - y[b]) * cut[b] / 64;
        int cx = x[b] + (x[c] - x[b]) * cut[b] / 64, cy = y[b] + (y[c] - y[b]) * cut[b] / 64;
        int px = t->mx[t->n - 1], py = t->my[t->n - 1], ph = t->half[t->n - 1];
        int m = (iabs(bx - px) + iabs(by - py)) / (PG_ONE / 3) + 1;
        for (int j = 1; j <= m && ok; j++)
            ok = sample(t, px + (bx - px) * j / m, py + (by - py) * j / m, ph + (half[b] - ph) * j / m);
        for (int j = 1; j <= 12 && ok; j++) {
            int u = 12 - j;
            ok = sample(t, (bx * u * u + 2 * x[b] * u * j + cx * j * j) / 144,
                        (by * u * u + 2 * y[b] * u * j + cy * j * j) / 144, half[b]);
        }
    }
    int px = t->mx[t->n - 1], py = t->my[t->n - 1], ph = t->half[t->n - 1];   /* back to the line */
    int m = (iabs(t->mx[0] - px) + iabs(t->my[0] - py)) / (PG_ONE / 3) + 1;
    for (int j = 1; j < m && ok; j++)
        ok = sample(t, px + (t->mx[0] - px) * j / m, py + (t->my[0] - py) * j / m, ph + (half[0] - ph) * j / m);
    if (!ok) return 0;
    t->len[0] = 0;
    for (int i = 1; i <= t->n; i++) {
        int j = i % t->n, dx = t->mx[j] - t->mx[i - 1], dy = t->my[j] - t->my[i - 1];
        int at = t->len[i - 1] + root(dx * dx + dy * dy);
        if (i < t->n) t->len[i] = at;
        else t->length = at;
    }
    for (int i = 0; i < t->n; i += 2)           /* two parts of the road too close */
        for (int j = i + 2; j < t->n; j += 2) {
            int along = t->len[j] - t->len[i], dx = t->mx[i] - t->mx[j], dy = t->my[i] - t->my[j];
            if (t->length - along < along) along = t->length - along;
            int need = t->half[i] + t->half[j] + GAP;
            if (along > 9 * PG_ONE && dx * dx + dy * dy < need * need) return 0;
        }
    return 1;
}

static void measure(pgp_track *t)                /* the field and the points, from the middle line */
{
    enum { N = PG_ONE / PG_SUB, R = 3 * PG_SUB + 2 };
    for (int j = 0; j < PG_NODES_H; j++)
        for (int i = 0; i < PG_NODES_W; i++) t->field[j][i] = -2 * PG_ONE;
    for (int k = 0; k < t->n; k++) {
        int ci = t->mx[k] / N, cj = t->my[k] / N;
        for (int j = cj - R < 0 ? 0 : cj - R; j <= cj + R && j <= t->h * PG_SUB; j++)
            for (int i = ci - R < 0 ? 0 : ci - R; i <= ci + R && i <= t->w * PG_SUB; i++) {
                int dx = i * N - t->mx[k], dy = j * N - t->my[k], far = t->half[k] - t->field[j][i];
                if (far <= 0 || dx * dx + dy * dy >= far * far) continue;
                t->field[j][i] = (int16_t)(t->half[k] - root(dx * dx + dy * dy));
            }
    }
    memset(t->on, 0, sizeof t->on);
    memset(t->prog, 0, sizeof t->prog);
    for (int y = 1; y < t->h; y++)
        for (int x = 1; x < t->w; x++) {
            if (pgp_room(t, x * PG_ONE, y * PG_ONE) < EDGE) continue;
            int bd = 1 << 30, b = 0, p = PG_PT(x, y);
            for (int k = 0; k < t->n; k++) {
                int dx = x * PG_ONE - t->mx[k], dy = y * PG_ONE - t->my[k], d = dx * dx + dy * dy;
                if (d < bd) { bd = d; b = k; }
            }
            t->on[p] = 1;
            t->prog[p] = (int16_t)(t->len[b] * 1000LL / t->length);
            int is = ((t->axis ? y : x) * PG_ONE - t->line) * t->dir;   /* beside the line: before it or after */
            if (at_line(t, (t->axis ? x : y) * PG_ONE) && iabs(is) < 2 * PG_ONE) {
                if (is < 0 && t->prog[p] < 500) t->prog[p] = 999;
                if (is >= 0 && t->prog[p] > 500) t->prog[p] = 0;
            }
        }
}

/* ---- the solver -------------------------------------------------------------------------------------------------- */
/* a state: a point and the last move. From the finish backwards, a layer a turn; within a layer the farthest past the
 * line is kept, so `best` orders two cars that finish in the same round too */
static int solve(pgp_track *t)
{
    int32_t *q = malloc(sizeof *q * PG_POINTS * PG_VN * PG_VN);
    int head = 0, tail = 0;
    if (!q) return 0;
    memset(t->best, 0xff, sizeof t->best);
    for (int y = 1; y < t->h; y++)              /* the strokes over the line */
        for (int x = 1; x < t->w; x++) {
            if (!t->on[PG_PT(x, y)]) continue;
            int is = ((t->axis ? y : x) * PG_ONE - t->line) * t->dir;
            if (is >= 0 || is < -PG_V * PG_ONE || iabs((t->axis ? x : y) * PG_ONE - t->mid) > 9 * PG_ONE) continue;
            for (int m = 0; m < PG_VN * PG_VN; m++) {
                int dx = m % PG_VN - PG_V, dy = m / PG_VN - PG_V, past = 0;
                if (is + (t->axis ? dy : dx) * t->dir * PG_ONE < 0) continue;
                if (pgp_stroke(t, x, y, dx, dy, &past, NULL, NULL) != PG_LINE) continue;
                for (int i = 0; i < 9; i++) {
                    int vx = dx - PG_DX(i), vy = dy - PG_DY(i);
                    if (iabs(vx) > PG_V || iabs(vy) > PG_V) continue;
                    uint16_t *b = &t->best[PG_PT(x, y)][PG_VEL(vx, vy)], v = (uint16_t)(16 + 15 - past);
                    if (*b == PG_NEVER) q[tail++] = PG_PT(x, y) * PG_VN * PG_VN + PG_VEL(vx, vy);
                    if (v < *b) *b = v;
                }
            }
        }
    while (head < tail) {
        int s = q[head++], p = s / (PG_VN * PG_VN), m = s % (PG_VN * PG_VN);
        int dx = m % PG_VN - PG_V, dy = m / PG_VN - PG_V, x = p % PG_ROW - dx, y = p / PG_ROW - dy;
        if (x < 1 || y < 1 || x >= t->w || y >= t->h || !t->on[PG_PT(x, y)]) continue;
        if (pgp_stroke(t, x, y, dx, dy, NULL, NULL, NULL) != PG_OK) continue;
        uint16_t v = (uint16_t)(t->best[p][m] + 16);
        for (int i = 0; i < 9; i++) {
            int vx = dx - PG_DX(i), vy = dy - PG_DY(i);
            if (iabs(vx) > PG_V || iabs(vy) > PG_V) continue;
            uint16_t *b = &t->best[PG_PT(x, y)][PG_VEL(vx, vy)];
            if (*b == PG_NEVER) q[tail++] = PG_PT(x, y) * PG_VN * PG_VN + PG_VEL(vx, vy);
            if (v < *b) *b = v;
        }
    }
    free(q);
    return 1;
}

/* the slots: the four points across the road just past the line, the best one first; 0: not four */
static int slots(pgp_track *t)
{
    int n = 0, along = (t->line + t->dir * PG_ONE / 2) / PG_ONE, c = t->mid / PG_ONE;
    for (int i = -1; i <= 2; i++) {
        int x = t->axis ? c + i : along, y = t->axis ? along : c + i;
        for (int k = 0; k < 3; k++) {           /* (and the two squares ahead: pgp_restart()'s grid) */
            int u = t->axis ? x : x + k * t->dir, v = t->axis ? y + k * t->dir : y;
            if (!t->on[PG_PT(u, v)] || pgp_best(t, u, v, 0, 0) == PG_NEVER) return 0;
        }
        t->slot[n][0] = (int8_t)x;
        t->slot[n++][1] = (int8_t)y;
    }
    for (int i = 1; i < n; i++)                 /* (equal: the inner two of the four stay before the outer) */
        for (int j = i; j > 0; j--) {
            int8_t *a = t->slot[j - 1], *b = t->slot[j], u;
            if (pgp_best(t, a[0], a[1], 0, 0) <= pgp_best(t, b[0], b[1], 0, 0)) break;
            u = a[0]; a[0] = b[0]; b[0] = u;
            u = a[1]; a[1] = b[1]; b[1] = u;
        }
    t->par = pgp_turns(pgp_best(t, t->slot[0][0], t->slot[0][1], 0, 0));
    return 1;
}

/* worth racing: a way back onto the road from everywhere, a fair grid, a lap of the right length, a straight to go fast
 * on and enough bends to brake for */
static int good(const pgp_track *t)
{
    for (int p = 0; p < PG_POINTS; p++)
        if (t->on[p] && t->best[p][PG_VEL(0, 0)] == PG_NEVER) return 0;
    if (t->par < SIZE[t->size].par0 || t->par > SIZE[t->size].par1) return 0;
    for (int i = 1; i < PG_CARS; i++)
        if (pgp_turns(pgp_best(t, t->slot[i][0], t->slot[i][1], 0, 0)) != t->par) return 0;
    int x = t->slot[0][0], y = t->slot[0][1], vx = 0, vy = 0, top = 0, peak = 0, low = 0, brakes = 0;
    for (int k = 1; k < t->par; k++) {          /* the perfect lap: its speeds */
        int b = PG_NEVER, bi = 4;
        for (int i = 0; i < 9; i++) {
            int ux = vx + PG_DX(i), uy = vy + PG_DY(i), v = pgp_best(t, x + ux, y + uy, ux, uy);
            if (v < b && pgp_stroke(t, x, y, ux, uy, NULL, NULL, NULL) == PG_OK) { b = v; bi = i; }
        }
        vx += PG_DX(bi);
        vy += PG_DY(bi);
        x += vx;
        y += vy;
        int v = root(4 * (vx * vx + vy * vy));  /* in half squares a turn */
        if (v > top) top = v;
        if (v > peak) peak = v;
        if (peak - v >= 3) { brakes++; peak = low = v; }   /* down by a square and a half: a real braking */
        if (v < low) low = peak = v;
    }
    return top >= SIZE[t->size].top && brakes >= SIZE[t->size].brakes;
}

void pgp_track_make(pgp_track *t, int size, uint32_t seed)
{
    uint32_t s = seed, keep = 0;
    int have = 0;
    t->size = size < 0 || size >= PG_SIZES ? PG_MEDIUM : size;
    t->seed = seed;
    for (int k = 1;; k++) {
        uint32_t from = s;
        int last = k > TRIES && have;           /* none was good: the first that can be driven, drawn again */
        if (last) s = keep;
        if (!draw_road(t, &s)) { if (last) return; continue; }
        measure(t);
        if (!solve(t) || !slots(t)) continue;
        t->tries = k;
        if (last || good(t)) return;
        if (!have) { have = 1; keep = from; }
    }
}

/* ---- the race ---------------------------------------------------------------------------------------------------- */
static int taken(const pgp_pos *p, int x, int y, int but)
{
    for (int i = 0; i < p->n; i++)
        if (i != but && !p->car[i].past && p->car[i].x == x && p->car[i].y == y) return 1;
    return 0;
}

int pgp_dot(const pgp_track *t, const pgp_pos *p, int i)
{
    const pgp_car *c = &p->car[p->side];
    int vx = c->vx + PG_DX(i), vy = c->vy + PG_DY(i);
    if (iabs(vx) > PG_V || iabs(vy) > PG_V) return PG_TAKEN;
    int k = pgp_stroke(t, c->x, c->y, vx, vy, NULL, NULL, NULL);
    if (k != PG_OK) return k == PG_LINE ? PG_FINISH : PG_OFF;
    return taken(p, c->x + vx, c->y + vy, p->side) ? PG_TAKEN : PG_FREE;
}

int pgp_must_crash(const pgp_track *t, const pgp_pos *p)
{
    int off = 0;
    for (int i = 0; i < 9; i++) {
        int k = pgp_dot(t, p, i);
        if (k == PG_FREE || k == PG_FINISH) return 0;
        off += k == PG_OFF;
    }
    return off > 0;
}

int pgp_can(const pgp_track *t, const pgp_pos *p, int i)
{
    if (p->over || i < 0 || i > 8) return 0;
    int k = pgp_dot(t, p, i);
    return k == PG_FREE || k == PG_FINISH || (k == PG_OFF && pgp_must_crash(t, p));
}

int pgp_place(const pgp_track *t, const pgp_pos *p, int car)
{
    const pgp_car *c = &p->car[car];
    return c->past ? 1000 + c->past : t->prog[PG_PT(c->x, c->y)];
}

/* out of the grass: the road's free point nearest to where the car left it, on the same side of the line */
static void back_on_road(const pgp_track *t, const pgp_pos *p, pgp_car *c, int fx, int fy)
{
    int bd = 1 << 30, bx = c->x, by = c->y, me = (int)(c - p->car);
    int side = ((t->axis ? fy : fx) - t->line) * t->dir >= 0;
    for (int y = fy / PG_ONE - 3; y <= fy / PG_ONE + 4; y++)
        for (int x = fx / PG_ONE - 3; x <= fx / PG_ONE + 4; x++) {
            if (x < 1 || y < 1 || x >= t->w || y >= t->h || !t->on[PG_PT(x, y)] || taken(p, x, y, me)) continue;
            int dx = x * PG_ONE - fx, dy = y * PG_ONE - fy, d = dx * dx + dy * dy;
            int near = at_line(t, (t->axis ? x : y) * PG_ONE);
            if (near && iabs((t->axis ? y : x) * PG_ONE - t->line) < 5 * PG_ONE &&
                (((t->axis ? y : x) * PG_ONE - t->line) * t->dir >= 0) != side) continue;
            if (d < bd) { bd = d; bx = x; by = y; }
        }
    c->x = (int8_t)bx;
    c->y = (int8_t)by;
}

static void the_end(const pgp_track *t, pgp_pos *p)
{
    int far = -1;
    for (int i = 0; i < p->n; i++)
        if (pgp_place(t, p, i) > far) far = pgp_place(t, p, i);
    for (int i = 0; i < p->n; i++) {
        if (pgp_place(t, p, i) == far) p->over |= (uint8_t)(1u << i);
        if (!p->car[i].past) p->left |= (uint8_t)(1u << i);
    }
}

int pgp_make(const pgp_track *t, pgp_pos *p, int i)
{
    if (!pgp_can(t, p, i)) return 0;
    pgp_car *c = &p->car[p->side];
    int vx = c->vx + PG_DX(i), vy = c->vy + PG_DY(i), past = 0, ex = 0, ey = 0;
    int k = pgp_stroke(t, c->x, c->y, vx, vy, &past, &ex, &ey);
    if (k == PG_GRASS) {
        back_on_road(t, p, c, ex, ey);
        c->vx = c->vy = 0;
        c->skip = SKIP;
        if (c->crashes < 255) c->crashes++;
    } else {
        c->x = (int8_t)(c->x + vx);
        c->y = (int8_t)(c->y + vy);
        c->vx = (int8_t)vx;
        c->vy = (int8_t)vy;
        if (k == PG_LINE) c->past = (uint8_t)past;
    }
    for (;;) {                                  /* the next to play */
        int far = 0;
        for (int j = 0; j < p->n; j++)
            if (p->car[j].past > far) far = p->car[j].past;
        if (++p->side >= p->n) {
            p->side = 0;
            p->round++;
            if (far || p->round >= PG_ROUNDS) { the_end(t, p); return 1; }
        }
        c = &p->car[p->side];
        if (c->skip) { c->skip--; continue; }
        if (far) {                              /* the last round: only who can still go as far */
            int b = pgp_best(t, c->x, c->y, c->vx, c->vy);
            if (pgp_turns(b) != 1 || 15 - (b & 15) < far) continue;
        }
        return 1;
    }
}

/* the grid: one place each across the road, some a square or two ahead. Playing first is worth about a square (the
 * others find their points taken), so who plays later starts ahead. No single grid is quite fair: each number of cars
 * has two that make up for each other, and the circuits (their seed) share them out. Measured with the bots, hard and
 * medium, over every order of the places */
void pgp_restart(pgp_game *g, int cars)
{
    static const struct { uint8_t slot[PG_CARS], ahead[PG_CARS]; } GRID[PG_CARS][2] = {
        {{{0}, {0}}, {{0}, {0}}},
        {{{1, 0}, {0, 1}}, {{0, 1}, {0, 1}}},
        {{{3, 0, 2}, {0, 0, 1}}, {{1, 0, 3}, {0, 1, 2}}},
        {{{3, 1, 2, 0}, {0, 0, 1, 1}}, {{3, 1, 2, 0}, {0, 1, 1, 2}}},
    };
    pgp_pos *p = &g->pos[0];
    memset(p, 0, sizeof *p);
    p->n = (uint8_t)(cars < 1 ? 1 : cars > PG_CARS ? PG_CARS : cars);
    for (int i = 0; i < p->n; i++) {
        const int8_t *s = g->t.slot[GRID[p->n - 1][g->t.seed & 1].slot[i]];
        int ahead = g->t.dir * GRID[p->n - 1][g->t.seed & 1].ahead[i];
        p->car[i].x = (int8_t)(s[0] + (g->t.axis ? 0 : ahead));
        p->car[i].y = (int8_t)(s[1] + (g->t.axis ? ahead : 0));
    }
    g->ply = 0;
}

int pgp_perfect(const pgp_track *t, const pgp_pos *p)
{
    const pgp_car *c = &p->car[p->side];
    int best = -1, bv = PG_NEVER;
    for (int i = 0; i < 9; i++) {
        int vx = c->vx + PG_DX(i), vy = c->vy + PG_DY(i), past = 0, k = pgp_dot(t, p, i), v = PG_NEVER;
        if (k == PG_FREE) v = pgp_best(t, c->x + vx, c->y + vy, vx, vy);
        if (k == PG_FINISH && pgp_stroke(t, c->x, c->y, vx, vy, &past, NULL, NULL) == PG_LINE) v = 15 - past;
        if (v < bv) { bv = v; best = i; }
    }
    return best;
}

void pgp_new(pgp_game *g, int size, uint32_t seed, int cars)
{
    pgp_track_make(&g->t, size, seed);
    pgp_restart(g, cars);
}

int pgp_play(pgp_game *g, int i)
{
    if (g->ply >= PG_MAX_PLY) return 0;
    pgp_pos *next_pos = &g->pos[g->ply + 1];
    *next_pos = *pgp_now(g);
    if (!pgp_make(&g->t, next_pos, i)) return 0;
    g->dir[g->ply++] = (uint8_t)i;
    return 1;
}

int pgp_undo(pgp_game *g)
{
    if (!g->ply) return 0;
    g->ply--;
    return 1;
}

int pgp_script(pgp_game *g, const char *s)
{
    for (; *s; s++)
        if (*s != ' ' && (*s < '1' || *s > '9' || !pgp_play(g, *s - '1'))) return 0;
    return 1;
}
