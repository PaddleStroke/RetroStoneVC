/*
 * Magpie Heist: the light. Each lamp's light is worked out line by line as one span (a circle, or a slice of one), then
 * the shadow of every case and pillar is cut out of it: the shadow of a box, seen from one point, is one span on each
 * line too. Integers only; the picture is the rule (game.h "ONE RULE OF SIGHT").
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
 */
#include "game.h"
#include <string.h>

#define FAR 1000

/* sin of 0 .. 90 degrees in 64 steps, 4096 = 1 */
static const int16_t QUARTER[65] = {
    0, 101, 201, 301, 401, 501, 601, 700, 799, 897, 995, 1092, 1189, 1285, 1380, 1474, 1567, 1660, 1751, 1842, 1931, 2019,
    2106, 2191, 2276, 2359, 2440, 2520, 2598, 2675, 2751, 2824, 2896, 2967, 3035, 3102, 3166, 3229, 3290, 3349, 3406, 3461,
    3513, 3564, 3612, 3659, 3703, 3745, 3784, 3822, 3857, 3889, 3920, 3948, 3973, 3996, 4017, 4036, 4052, 4065, 4076, 4085,
    4091, 4095, 4096};

int isin(int a)
{
    a &= 1023;
    int neg = a >= 512, k = a & 511;
    if (k > 256) k = 512 - k;
    int i = k >> 2, f = k & 3, v = i == 64 ? 4096 : QUARTER[i] + (QUARTER[i + 1] - QUARTER[i]) * f / 4;
    return neg ? -v : v;
}

int isqrt(int v)
{
    int r = 0;
    for (int b = 1 << 10; b; b >>= 1) if ((r + b) * (r + b) <= v) r += b;
    return r;
}

static int floor_div(int a, int b) { int q = a / b; return q * b > a ? q - 1 : q; }     /* b > 0 */
static int ceil_div(int a, int b) { int q = a / b; return q * b < a ? q + 1 : q; }

/* bits a .. b (both in) of a line */
static uint32_t word_mask(int i, int a, int b)
{
    int lo = a - i * 32, hi = b - i * 32;
    if (hi < 0 || lo > 31) return 0;
    if (lo < 0) lo = 0;
    if (hi > 31) hi = 31;
    return (hi == 31 ? 0xffffffffu : (1u << (hi + 1)) - 1) & ~((1u << lo) - 1);
}

void light_clear(litmap m) { memset(m, 0, sizeof(litmap)); }

int light_at(litmap m, int x, int y)
{
    if (x < 0 || y < 0 || x >= ROOM_PX || y >= ROOM_PX) return 0;
    return (int)(m[y][x >> 5] >> (x & 31) & 1);
}

/* the shadow of box b, seen from cx, cy, on the line dy below: its span (px from cx), 0: none on this line. A point is in
 * the shadow when the straight line to it meets the box: at the share t of the way, tmin <= t <= tmax <= 1 */
static int shadow(const box *b, int cx, int cy, int dy, int *lo, int *hi)
{
    int x0 = b->x0 - cx, x1 = b->x1 - cx, y0 = b->y0 - cy, y1 = b->y1 - cy;
    if (dy < 0) { int s = y0; y0 = -y1, y1 = -s, dy = -dy; }
    if (dy == 0) {
        if (y0 > 0 || y1 < 0) return 0;
        *lo = x0 >= 0 ? x0 : -FAR;
        *hi = x1 >= 0 ? FAR : x1;
        return 1;
    }
    if (y1 <= 0 || y0 > dy) return 0;
    *lo = x0 >= 0 ? (y1 >= dy ? x0 : floor_div(x0 * dy, y1)) : y0 > 0 ? floor_div(x0 * dy, y0) : -FAR;
    *hi = x1 < 0 ? (y1 >= dy ? x1 : ceil_div(x1 * dy, y1)) : y0 > 0 ? ceil_div(x1 * dy, y0) : FAR;
    return 1;
}

/* a light at cx, cy of radius r; half > 0: only the slice of that half angle round ang; shade: things throw shadows */
static void light_add(const grid *g, litmap m, int cx, int cy, int r, int ang, int half, int shade)
{
    const box *near[40];
    int n = 0, ax = isin(ang - half + 256), ay = isin(ang - half), bx = isin(ang + half + 256), by = isin(ang + half);
    for (int i = 0; shade && i < g->boxes; i++) {
        const box *b = &g->shade[i];
        int dx = cx < b->x0 ? b->x0 - cx : cx > b->x1 ? cx - b->x1 : 0, dy = cy < b->y0 ? b->y0 - cy : cy > b->y1 ? cy - b->y1 : 0;
        if ((!dx && !dy) || dx * dx + dy * dy > r * r) continue;        /* (a camera's own post is no shade) */
        near[n++] = b;
    }
    for (int dy = -r; dy <= r; dy++) {
        int y = cy + dy, w, a, b;
        if (y < 0 || y >= ROOM_PX) continue;
        w = isqrt(r * r - dy * dy);
        a = -w, b = w;
        if (half) {                                     /* right of the slice's first edge, left of its second */
            int p = ax * dy, q = bx * dy, v;
            if (ay > 0) { v = floor_div(p, ay); if (v < b) b = v; }
            else if (ay < 0) { v = ceil_div(-p, -ay); if (v > a) a = v; }
            else if (p < 0) continue;
            if (by > 0) { v = ceil_div(q, by); if (v > a) a = v; }
            else if (by < 0) { v = floor_div(-q, -by); if (v < b) b = v; }
            else if (q > 0) continue;
        }
        if (cx + a < 0) a = -cx;
        if (cx + b >= ROOM_PX) b = ROOM_PX - 1 - cx;
        if (a > b) continue;
        uint32_t line[7];
        for (int i = 0; i < 7; i++) line[i] = word_mask(i, cx + a, cx + b);
        for (int k = 0; k < n; k++) {
            int lo, hi;
            if (!shadow(near[k], cx, cy, dy, &lo, &hi) || lo > b || hi < a) continue;
            for (int i = 0; i < 7; i++) line[i] &= ~word_mask(i, cx + lo, cx + hi);
        }
        for (int i = 0; i < 7; i++) m[y][i] |= line[i];
    }
}

void light_watcher(const grid *g, litmap *lit, int kind, int x, int y, int ang)
{
    switch (kind) {
    case WK_GUARD:
        light_add(g, lit[0], x, y, GUARD_R, ang, GUARD_HALF, 1);
        light_add(g, lit[0], x, y, GLOW_R, 0, 0, 1);
        break;
    case WK_LANTERN: light_add(g, lit[0], x, y, LANTERN_R, 0, 0, 1); break;
    case WK_CAMERA: light_add(g, lit[1], x, y, CAMERA_R, ang, CAMERA_HALF, 1); break;
    case WK_SPOT: light_add(g, lit[0], x, y, SPOT_R, 0, 0, 0); break;
    default: break;
    }
}

void light_holes(const grid *g, litmap *lit)
{
    for (int i = 0; i < g->holes; i++) {
        int x = g->hole[i] % GW * CELL, y = g->hole[i] / GW * CELL;
        uint32_t keep = ~(0xffffu << (x & 31));         /* (a cell never lies across two words) */
        for (int k = 0; k < CELL; k++) lit[0][y + k][x >> 5] &= keep, lit[1][y + k][x >> 5] &= keep;
    }
}
