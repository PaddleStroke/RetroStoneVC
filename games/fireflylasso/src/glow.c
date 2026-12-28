/*
 * Firefly Lasso: the light. A trail of 720 px and a lit loop of any shape are too much for sprites, so they are painted
 * pixel by pixel into two BG layers whose colours are ADDED to the night behind them (docs/spec.md "Colour math"):
 *   BG2 the trails (palette 1: player 1, 2: player 2), BG3 the light in the last loop (palette 3).
 * Only the 8x8 cells with something in them get a tile, from a pool; most of the pool is the tiles of the title's logo,
 * which nobody needs in a run, so all of it stays in the console's 64 KiB.
 * The trail is painted once, a segment when it is flown, and wiped once, when it is gone. It fades without being painted
 * again: it is cut into bands of 30 points, each band has its own colours, and glow_palettes gives them their age.
 * The light in a loop is painted in one go; a round window (glow_iris, draw.c's raster) lets it run through the loop from
 * where it was closed, and its palette lets it burn and go out.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/fireflylasso/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include <string.h>

#define LOGO_POOL  (HU_LOGO_TILES - 1)  /* (tile 0 of the layers stays empty: the cells without light) */
#define POOL       (LOGO_POOL + 256)
#define FULL       POOL                 /* four tiles after the pool: the inside of a loop */
#define CELLS      (64 * 32)
#define BANDS      7
#define BAND       30                   /* points of a band; (BANDS - 1) * BAND >= TRAIL_N */
#define HALO       BANDS                /* colour of a band's halo: its core's + HALO */
#define CORE_R     25                   /* Q4 px */
#define HALO_R     58
enum { FC_FILL = 1, FC_TWINK, FC_RIM = FC_TWINK + 3, FC_RIM_HALO };        /* the loop's colours */

static uint8_t px[POOL][64], used[POOL];        /* the tiles' pixels; how many are lit */
static uint16_t cell[2][CELLS];                 /* the map cells' tiles + 1 (BG2, BG3) */
static uint16_t spare[POOL];                    /* the free tiles */
static int spares;
static int16_t row_n[2][64];                    /* cells with light in each row of the maps */
static int map_w;                               /* 64 x 32 cells for a wide glade, 32 x 64 for a tall one */
static uint32_t dr_head[MAX_PLAYERS], dr_tail[MAX_PLAYERS];     /* the points painted */
static int dr_loops, lit;                       /* the loop painted; BG3 has something */
static uint32_t dr_seed;

static int vram(int k) { return k < LOGO_POOL ? k + 1 : k - LOGO_POOL + VR_GLOW2 - VR_GLOW; }

void glow_reset(const world *w)
{
    static const uint8_t blank[RS_TILE_BYTES];
    map_w = w->tall ? 32 : 64;
    rs_bg_setup(RS_BG2, map_w, CELLS / map_w, VR_GLOW);
    rs_bg_setup(RS_BG3, map_w, CELLS / map_w, VR_GLOW);
    rs_bg_enable(RS_BG2, 1);
    rs_bg_enable(RS_BG3, 0);
    rs_tiles_load(VR_GLOW, blank, 1);
    for (int k = 0; k < POOL; k++)
        if (k < LOGO_POOL || used[k]) rs_tiles_load(VR_GLOW + vram(k), blank, 1);
    memset(px, 0, sizeof px);
    memset(used, 0, sizeof used);
    memset(cell, 0, sizeof cell);
    memset(row_n, 0, sizeof row_n);
    for (spares = 0; spares < POOL; spares++) spare[spares] = (uint16_t)(POOL - 1 - spares);
    for (int v = 0; v < 4; v++) {                       /* the inside: light, and three sparks that take turns */
        uint8_t t[64];
        memset(t, FC_FILL, sizeof t);
        if (v) {
            int x = (v * 3 + 1) & 7, y = (v * 5) & 7;
            t[y * 8 + x] = (uint8_t)(FC_TWINK + v - 1);
            if (x < 7) t[y * 8 + x + 1] = t[y * 8 + x];
            if (y < 7) t[y * 8 + 8 + x] = t[y * 8 + x];
        }
        rs_tiles_load8(VR_GLOW + vram(FULL + v), t, 1);
    }
    for (int p = 0; p < MAX_PLAYERS; p++) dr_head[p] = dr_tail[p] = w->p[p].tail;
    dr_loops = w->loops;
    if (w->loops && w->lp.t < 100) dr_loops--;          /* (a state from another screen: its light again) */
    dr_seed = w->seed;
    lit = 0;
}

/* pixel (x, y) of layer l (0 the trails, 1 the loop) in colour v; pal: its cell's palette from now on */
static void put(int l, int x, int y, int v, int pal)
{
    int c = (y >> 3) * map_w + (x >> 3), i = (y & 7) * 8 + (x & 7);
    if (x < 0 || y < 0 || c >= CELLS || x >= map_w * 8) return;
    int k = cell[l][c] - 1;
    if (k < 0) {
        if (!v || !spares) return;
        k = spare[--spares];
        cell[l][c] = (uint16_t)(k + 1);
        row_n[l][y >> 3]++;
    }
    if (px[k][i] == v) return;
    used[k] = (uint8_t)(used[k] + (v && !px[k][i]) - (!v && px[k][i]));
    px[k][i] = (uint8_t)v;
    rs_tile_pixel(VR_GLOW + vram(k), i & 7, i >> 3, v);
    if (used[k]) {
        if (v) rs_bg_put(l ? RS_BG3 : RS_BG2, x >> 3, y >> 3, RS_MAP(vram(k), pal, 0, 0, 0));
    } else {
        cell[l][c] = 0;
        row_n[l][y >> 3]--;
        spare[spares++] = (uint16_t)k;
        rs_bg_put(l ? RS_BG3 : RS_BG2, x >> 3, y >> 3, 0);
    }
}
static int get(int l, int x, int y)
{
    int c = (y >> 3) * map_w + (x >> 3);
    if (x < 0 || y < 0 || c >= CELLS || x >= map_w * 8 || !cell[l][c]) return 0;
    return px[cell[l][c] - 1][(y & 7) * 8 + (x & 7)];
}

/* a -> b (glade, Q4) as a line of light: its core and its halo; wipe: only what is still of these colours goes */
static void stroke(int l, pt a, pt b, int core, int halo, int pal, int wipe)
{
    int ax = a.x + GLOW_M * 16, ay = a.y + GLOW_M * 16, bx = b.x + GLOW_M * 16, by = b.y + GLOW_M * 16;
    int dx = bx - ax, dy = by - ay, ll = dx * dx + dy * dy;
    int x0 = ((ax < bx ? ax : bx) - HALO_R) >> 4, x1 = ((ax > bx ? ax : bx) + HALO_R) >> 4;
    int y0 = ((ay < by ? ay : by) - HALO_R) >> 4, y1 = ((ay > by ? ay : by) + HALO_R) >> 4;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            int u = x * 16 + 8 - ax, v = y * 16 + 8 - ay, t = u * dx + v * dy;
            if (t > 0 && ll) {
                if (t >= ll) u -= dx, v -= dy;
                else u -= dx * (t >> 4) / ((ll >> 4) + 1), v -= dy * (t >> 4) / ((ll >> 4) + 1);
            }
            int d = u * u + v * v;
            if (d > HALO_R * HALO_R) continue;
            int was = get(l, x, y);
            if (wipe) {
                if (was == core || was == halo) put(l, x, y, 0, pal);
            } else if (d <= CORE_R * CORE_R) {
                put(l, x, y, core, pal);
            } else if (!was || was >= (l ? FC_RIM_HALO : 1 + HALO)) {
                put(l, x, y, halo, pal);
            }
        }
}

static int band(uint32_t i) { return (int)(i / BAND % BANDS); }

static void trail_update(const world *w, int p)
{
    const hero *h = &w->p[p];
#define PT(i) h->tr[(i) & (TRAIL_RING - 1)]
    int x0 = 1 << 20, y0 = 1 << 20, x1 = -1, y1 = -1;
    for (uint32_t i = dr_tail[p]; i < h->tail && i + 1 < dr_head[p]; i++) {
        stroke(0, PT(i), PT(i + 1), 1 + band(i), 1 + band(i) + HALO, 1 + p, 1);
        if (PT(i).x < x0) x0 = PT(i).x;
        if (PT(i).x > x1) x1 = PT(i).x;
        if (PT(i).y < y0) y0 = PT(i).y;
        if (PT(i).y > y1) y1 = PT(i).y;
    }
    if (w->players > 1 && x1 >= 0) {                    /* where it lay across the other one: that one again */
        const hero *o = &w->p[!p];
        for (uint32_t i = dr_tail[!p] > o->tail ? dr_tail[!p] : o->tail; i + 1 < dr_head[!p] && i + 1 < o->head; i++) {
            pt a = o->tr[i & (TRAIL_RING - 1)], b = o->tr[(i + 1) & (TRAIL_RING - 1)];
            if (a.x > x0 - 192 && a.x < x1 + 192 && a.y > y0 - 192 && a.y < y1 + 192)
                stroke(0, a, b, 1 + band(i), 1 + band(i) + HALO, 1 + !p, 0);
        }
    }
    uint32_t from = dr_head[p] ? dr_head[p] - 1 : 0;
    if (from < h->tail) from = h->tail;
    for (uint32_t i = from; i + 1 < h->head; i++) stroke(0, PT(i), PT(i + 1), 1 + band(i), 1 + band(i) + HALO, 1 + p, 0);
#undef PT
    dr_head[p] = h->head;
    dr_tail[p] = h->tail;
}

/* ---- the light in a loop ----------------------------------------------------------------------------------------------- */
static void loop_wipe(void)
{
    static const uint8_t blank[RS_TILE_BYTES];
    for (int c = 0; c < CELLS; c++) {
        int k = cell[1][c] - 1;
        if (k < 0) continue;
        memset(px[k], 0, sizeof px[k]);
        used[k] = 0;
        rs_tiles_load(VR_GLOW + vram(k), blank, 1);
        spare[spares++] = (uint16_t)k;
        cell[1][c] = 0;
    }
    memset(row_n[1], 0, sizeof row_n[1]);
    rs_bg_fill(RS_BG3, 0);
    lit = 0;
}

#define SPANS 12
/* the line y (layer px) of the loop: from[], to[] (layer px); by the winding number, as loop_inside */
static int loop_spans(const loop *l, int y, int16_t *from, int16_t *to)
{
    int q = (y - GLOW_M) * 16 + 8, n = 0, m = 0, wn = 0;
    int x[SPANS * 2], d[SPANS * 2];
    for (int i = 0; i < l->np; i++) {
        pt a = l->p[i], b = l->p[i + 1 < l->np ? i + 1 : 0];
        if ((a.y <= q) == (b.y <= q) || n == SPANS * 2) continue;
        int at = n++, u = a.x + (b.x - a.x) * (q - a.y) / (b.y - a.y);
        while (at > 0 && x[at - 1] > u) x[at] = x[at - 1], d[at] = d[at - 1], at--;
        x[at] = u, d[at] = b.y > a.y ? 1 : -1;
    }
    for (int i = 0; i < n; i++) {
        if (!wn) from[m] = (int16_t)(((x[i] + 7) >> 4) + GLOW_M);
        wn += d[i];
        if (!wn) {
            to[m] = (int16_t)(((x[i] + 7) >> 4) + GLOW_M);
            m += to[m] > from[m];
        }
    }
    return m;
}

static void loop_paint(const world *w)
{
    const loop *l = &w->lp;
    int x0 = 1 << 20, y0 = 1 << 20, x1 = 0, y1 = 0;
    if (lit) loop_wipe();
    for (int i = 0; i < l->np; i++) {
        pt a = l->p[i], b = l->p[i + 1 < l->np ? i + 1 : 0];
        if (i + 1 == l->np && (b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y) > 64 * 64 * 16) {      /* the gap it closed over */
            pt m = {(int16_t)((a.x + b.x) / 2), (int16_t)((a.y + b.y) / 2)};
            stroke(1, a, m, FC_RIM, FC_RIM_HALO, 3, 0);
            a = m;
        }
        stroke(1, a, b, FC_RIM, FC_RIM_HALO, 3, 0);
        if (a.x < x0) x0 = a.x;
        if (a.x > x1) x1 = a.x;
        if (a.y < y0) y0 = a.y;
        if (a.y > y1) y1 = a.y;
    }
    int cx0 = (x0 / 16 + GLOW_M) >> 3, cx1 = (x1 / 16 + GLOW_M) >> 3, cy0 = (y0 / 16 + GLOW_M) >> 3, cy1 = (y1 / 16 + GLOW_M) >> 3;
    for (int cy = cy0; cy <= cy1; cy++) {
        int16_t from[8][SPANS], to[8][SPANS];
        int n[8];
        for (int j = 0; j < 8; j++) n[j] = loop_spans(l, cy * 8 + j, from[j], to[j]);
        for (int cx = cx0; cx <= cx1; cx++) {
            int full = !cell[1][cy * map_w + cx];
            for (int j = 0; j < 8 && full; j++) {
                int in = 0;
                for (int k = 0; k < n[j]; k++) in |= from[j][k] <= cx * 8 && to[j][k] >= cx * 8 + 8;
                full = in;
            }
            if (full) {                                 /* most of a loop costs no tile at all */
                row_n[1][cy]++;
                int v = (cx * 7 + cy * 11 + cx * cy) % 9;
                rs_bg_put(RS_BG3, cx, cy, RS_MAP(vram(FULL + (v < 4 ? v : 0)), 3, 0, v & 1, v >> 1 & 1));
                continue;
            }
            for (int j = 0; j < 8; j++)
                for (int k = 0; k < n[j]; k++)
                    for (int x = from[j][k] > cx * 8 ? from[j][k] : cx * 8; x < to[j][k] && x < cx * 8 + 8; x++) {
                        int was = get(1, x, cy * 8 + j);
                        if (!was || was == FC_RIM_HALO) put(1, x, cy * 8 + j, FC_FILL, 3);
                    }
        }
    }
    lit = 1;
}

/* frames the light in this loop burns */
static int burn(const loop *l) { return 40 + (l->n > 10 ? 50 : l->n * 5); }

void glow_update(const world *w, int show)
{
    int m = w->tall ? 32 : 64;
    if (m != map_w || dr_seed != w->seed || rs_bg_map_w(RS_BG2) != m || w->p[0].head < dr_head[0]) glow_reset(w);
    if (!show) { rs_bg_enable(RS_BG2, 0), rs_bg_enable(RS_BG3, 0); return; }
    if (w->loops != dr_loops) {
        loop_paint(w);
        dr_loops = w->loops;
    } else if (lit && w->lp.t > burn(&w->lp)) {
        loop_wipe();
    }
    for (int p = 0; p < w->players; p++) trail_update(w, p);
    rs_bg_enable(RS_BG2, 1);
    rs_bg_enable(RS_BG3, lit);
}

int glow_lit(int layer, int y)
{
    y += GLOW_M;
    return y >= 0 && y < CELLS / map_w * 8 && row_n[layer][y >> 3] > 0 && (!layer || lit);
}

int glow_iris(const world *w, int y)
{
    int t = w->lp.t, r = 14 + t * 9 + t * t * 2 / 3, dy = y - w->lp.p[w->lp.np > 0 ? w->lp.np - 1 : 0].y / 16;
    if (!lit) return -1;
    if (t > 20) return 1000;
    dy = r * r - dy * dy;
    return dy < 0 ? -1 : isqrt32((uint32_t)dy);
}

/* ---- the colours of light -------------------------------------------------------------------------------------------------- */
static rs_color dim(const uint8_t c[3], int k)          /* k: 256 = all of it */
{
    int r = c[0] * k / 256, g = c[1] * k / 256, b = c[2] * k / 256;
    return RS_RGB(r > 31 ? 31 : r, g > 31 ? 31 : g, b > 31 ? 31 : b);
}
/* the points lo .. hi - 1 of this trail are band b; 0: none */
static int band_span(const hero *h, int b, uint32_t *lo, uint32_t *hi)
{
    uint32_t last = h->head - 1, s = last - (last - (uint32_t)(b * BAND)) % (BANDS * BAND);
    *lo = s > h->tail ? s : h->tail, *hi = s + BAND < h->head ? s + BAND : h->head;
    return *lo < *hi;
}
static int band_on(const hero *h, int b)
{
    uint32_t lo, hi;
    return band_span(h, b, &lo, &hi);
}
void glow_palettes(const world *w)
{
    static const uint8_t ramp[MAX_PLAYERS][5][3] = {{{31, 31, 22}, {31, 27, 10}, {29, 19, 4}, {21, 10, 2}, {10, 4, 1}},
                                                    {{24, 31, 31}, {11, 28, 31}, {5, 20, 30}, {4, 11, 24}, {2, 5, 13}}};
    static const uint8_t gold[3] = {31, 20, 0}, rose[3] = {31, 8, 18}, aqua[3] = {4, 23, 27}, white[3] = {31, 31, 26};
    for (int i = 0; i < w->players * BANDS; i++) {
        int p = i / BANDS, b = i % BANDS, q = p;
        /* (where the two trails share a tile, it has the palette of the last one: a band that one does not use shows the other's) */
        if (w->players > 1 && !band_on(&w->p[p], b) && band_on(&w->p[!p], b)) q = !p;
        const hero *h = &w->p[q];
        int all = h->light ? 170 + h->light / (LIGHT_MAX / 86) : (w->t & 4 ? 90 : 150);
        uint32_t lo, hi;
        int age = band_span(h, b, &lo, &hi) ? (int)(h->head - (lo + hi) / 2) * 1024 / TRAIL_N : 1023;
        if (age > 1023) age = 1023;
        uint8_t c[3];
        const uint8_t *u = ramp[q][age >> 8], *v = ramp[q][(age >> 8) + 1];
        for (int k = 0; k < 3; k++) c[k] = (uint8_t)(u[k] + (v[k] - u[k]) * (age & 255) / 256);
        rs_pal_set(RS_PAL_BG(1 + p) + 1 + b, dim(c, all));
        rs_pal_set(RS_PAL_BG(1 + p) + 1 + HALO + b, dim(c, all * 5 / 16));
    }
    if (!lit) return;
    const loop *l = &w->lp;
    int n = burn(l), t = l->t > n ? n : l->t, left = 256 - t * 256 / n, k = 256 - t * t * 256 / (n * n);
    int peak = 144 + (l->n > 9 ? 9 : l->n) * 10;        /* the more in it, the brighter */
    const uint8_t *c = l->rose && !(l->t / 6 & 1) ? rose : l->who ? aqua : gold;
    int flash = t < 5 ? 256 - t * 40 : 0;               /* the first frames are nearly white */
    rs_pal_set(RS_PAL_BG(3) + FC_FILL, hu_lerp_color(dim(c, k * peak / 256), dim(white, peak), flash));
    for (int i = 0; i < 3; i++) {
        int s = (l->t + i * 7) % 21;
        rs_pal_set(RS_PAL_BG(3) + FC_TWINK + i, dim(s < 8 ? white : c, s < 8 ? (left > 128 ? 256 : left * 2) : k * peak / 256));
    }
    rs_pal_set(RS_PAL_BG(3) + FC_RIM, hu_lerp_color(dim(c, left * 5 / 4), dim(white, 256), flash > 60 ? flash : k / 3));
    rs_pal_set(RS_PAL_BG(3) + FC_RIM_HALO, dim(c, left * 7 / 16));
}

#define S(v) rs_state_var("glow." #v, &(v), sizeof(v))
void glow_state(void)
{
    S(px); S(used); S(cell); S(spare); S(spares); S(row_n); S(map_w); S(dr_head); S(dr_tail); S(dr_loops); S(lit); S(dr_seed);
}
#undef S
