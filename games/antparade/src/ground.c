/*
 * Crumb Parade: the painted ground (BG3) and the scent (BG2).
 * The ground: a lawn in tall grass. Whole tiles of grass and water are shared; where the edge of a puddle, a brook, a stone,
 * a bridge or the blanket goes through an 8x8 cell, the cell gets a tile of its own, painted here from the very shapes the
 * rules measure (shape_dist): what looks wet is wet. A few rows a frame, in the dark between two gardens.
 * The scent: a dot of it is a small disc, painted when it is laid, smaller twice as it fades, wiped once; every pixel knows
 * its dot. Its tiles are the ones of the title's logo, which nobody needs in a run, so all stays in the console's 64 KiB.
 * Its four colours take turns: they flow the way the ants will go.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include <string.h>

#define CX          38                  /* the lawn in cells of 8 px, 4 px more than the garden each way */
#define CY          24
#define OX          12                  /* the garden's u = 0, v = 0 on a wide stage */
#define OY          44
#define TX          68                  /* a phone held upright: v = 0 */
#define UNIQUE      (VR_OBJ - VR_BG3 - T_COUNT)
#define PAL_GROUND  1

static garden gd;                       /* the ground's garden */
static uint32_t mark[UNIQUE];           /* what its own tiles look like (a hash): alike, they are one */
static int plain, row, used, theme_now; /* the title's: only lawn; the next row to paint; tiles of its own; the time of day */

/* ---- where things are on the stage ------------------------------------------------------------------------------------- */
int tall(void) { return rs_screen_height() >= 360; }
static int tall_y(void)                 /* the lawn's first line on a phone held upright */
{
    int free = rs_screen_height() - CX * 8;
    return (rs_screen_top() + free * 9 / 16) & ~7;
}
int sx_of(int u, int v) { return tall() ? TX + v : OX + u; }
int sy_of(int u, int v) { return tall() ? tall_y() + GU + 4 - u : OY + v; }
int sang_of(int ang) { return (tall() ? ang - 64 : ang) & 255; }
void stage_to_garden(int x, int y, int *u, int *v)
{
    if (tall()) *u = tall_y() + GU + 4 - y, *v = x - TX;
    else *u = x - OX, *v = y - OY;
}

/* ---- the ground ------------------------------------------------------------------------------------------------------------ */
static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }
static unsigned hash2(int x, int y) { unsigned h = (unsigned)x * 73856093u ^ (unsigned)y * 19349663u; return (h ^ h >> 13) * 1274126177u >> 16; }

static int lawn_tile(int x, int y)
{
    unsigned h = hash2(x, y) % 64;
    return T_LAWN0 + (h < 8 ? 1 : h < 15 ? 2 : h < 22 ? 5 : h < 32 ? 7 : h < 36 ? 3 : h < 38 ? 4 : h < 39 ? 6 : 0);
}

/* the way from a shape, turned with the stage */
static int lit_side(int nu, int nv) { return tall() ? -(nv * 5 - nu * 6) : -(nu * 5 + nv * 6); }       /* > 0: to the light, up on the left */

static int bridge_colour(const shape *s, int u, int v)
{
    int du = s->u1 - s->u0, dv = s->v1 - s->v0, len = isqrt(du * du + dv * dv);
    if (!len) return 0;
    int a = ((u - s->u0) * du + (v - s->v0) * dv) / len + 8, c = ((v - s->v0) * du - (u - s->u0) * dv) / len, all = len + 16;
    int w = c < 0 ? -c : c;
    if (a < 0 || a > all || w > 9) return 0;
    if (s->kind == SH_RULER) {
        if (a == 0 || a == all || w == 9) return GC_S2;
        if (c < 0 && a % 4 == 2 && (a % 20 == 10 ? c < 0 : c < -4)) return GC_Y1;
        return w == 8 || a == all - 1 ? GC_Y1 : GC_Y0;
    }
    int tines = a > all * 5 / 8, half = a < 10 ? 6 + a / 4 : 9;                     /* a fork: a broad handle, four tines */
    if (w > half) return 0;
    if (a == 0 || a == all || w == half) return GC_S2;
    if (tines && a > all * 5 / 8 + 3 && (c + 9) % 5 == 4) return a > all - 2 ? 0 : GC_S2;
    return c < -half + 3 ? GC_WH : c > half - 3 ? GC_S1 : GC_S0;
}

static int pixel(const int *near, int n, int blanket, int x, int y, int base)
{
    int u, v, wet = -999, stone = -999, lit = 0, col;
    stage_to_garden(x, y, &u, &v);
    for (int i = 0; i < n; i++)
        if (gd.s[near[i]].kind >= SH_RULER && (col = bridge_colour(&gd.s[near[i]], u, v))) return col;
    for (int i = 0; i < n; i++) {
        const shape *s = &gd.s[near[i]];
        int nu, nv, d;
        if (s->kind >= SH_RULER) continue;
        d = -shape_dist(s, u, v, &nu, &nv);
        if (s->kind == SH_WATER) {
            if (d > wet) wet = d;
        } else if (d > stone) {
            stone = d, lit = lit_side(nu, nv) * (s->r * 8 - d) / (s->r * 8);
        }
    }
    if (stone > 0) return stone < 9 ? GC_S2 : lit > 700 ? GC_WH : lit > 0 ? GC_S0 : lit > -900 ? GC_S1 : GC_S2;
    if (stone > -28 && lit < -700) return GC_G3;            /* its shadow */
    if (wet > 26) return base >= T_WATER0 && base < T_WATER0 + 4 ? gm_ground[base][(y & 7) * 8 + (x & 7)] : GC_W1;
    if (wet > 10) return GC_W0;
    if (wet > 0) return GC_W2;
    if (wet > -18 || (wet > -28 && ((x + y) & 1))) return GC_MUD;
    if (blanket) {
        int bu = u - gd.food_u + 21, bv = v - gd.food_v + 21;
        if (bu >= 0 && bv >= 0 && bu < 42 && bv < 42) {
            int e = bu < bv ? bu : bv, f = 41 - (bu > bv ? bu : bv);
            if (f < e) e = f;
            if (e == 0) return ((bu + bv) & 2) ? GC_WH : 0;
            if (e == 1) return GC_S1;
            return ((bu - 1) / 8 + (bv - 1) / 8) & 1 ? GC_WH : GC_RED;
        }
    }
    return 0;
}

static void put(int sx, int sy, int tile) { rs_bg_put(RS_BG3, (sx >> 3) & (map_w() - 1), (sy >> 3) & 63, RS_MAP(tile, PAL_GROUND, 0, 0, 0)); }

static void paint_cell(int cx, int cy)
{
    int x0 = (tall() ? TX : OX) - 4 + cx * 8, y0 = (tall() ? tall_y() : OY - 4) + cy * 8, near[SHAPES], n = 0, u, v, wet = 0, dry = 0;
    stage_to_garden(x0 + 4, y0 + 4, &u, &v);
    for (int i = 0; i < gd.shapes; i++) {
        int d = shape_dist(&gd.s[i], u, v, NULL, NULL), water = gd.s[i].kind == SH_WATER;
        if (d < (gd.s[i].kind >= SH_RULER ? 14 : 11) * 8) {
            near[n++] = i;
            if (!water) dry = 1;
            else if (d < -10 * 8) wet = 1;
            else dry |= !wet;
        }
    }
    int blanket = gd.food_u - u < 27 && u - gd.food_u < 27 && gd.food_v - v < 27 && v - gd.food_v < 27;
    int base = wet ? T_WATER0 + (int)(hash2(cx, cy) % 9 == 0) + 2 * (int)(hash2(cx, cy) % 9 == 4) : lawn_tile(cx, cy);
    for (int i = 0; wet && i < n; i++) dry |= gd.s[near[i]].kind != SH_WATER;
    if ((n && (dry || !wet)) || blanket) {
        uint8_t t[64];
        uint32_t h = 2166136261u;
        int own = 0;
        for (int i = 0; i < 64; i++) {
            int c = pixel(near, n, blanket, x0 + (i & 7), y0 + (i >> 3), base);
            t[i] = (uint8_t)(c ? c : gm_ground[wet ? T_LAWN0 : base][i]);
            h = (h ^ t[i]) * 16777619u;
            own |= c;
        }
        for (int k = 0; own && k < used; k++) if (mark[k] == h) { put(x0, y0, T_COUNT + k); return; }
        if (own && used < UNIQUE) {
            mark[used] = h;
            rs_tiles_load8(VR_BG3 + T_COUNT + used, t, 1);
            put(x0, y0, T_COUNT + used++);
            return;
        }
    }
    put(x0, y0, base);
}

int ground_ready(void) { return row >= (tall() ? CX : CY); }

void ground_step(int all)
{
    int w = tall() ? CY : CX, h = tall() ? CX : CY;
    if (plain) return;
    for (int k = all ? h : 5; k > 0 && row < h; k--, row++)
        for (int x = 0; x < w; x++) paint_cell(x, row);
}

void ground_begin(const garden *g, int theme)
{
    int w = tall() ? CY : CX, h = tall() ? CX : CY, x0 = (tall() ? TX : OX) - 4, y0 = tall() ? tall_y() : OY - 4;
    plain = !g;
    if (g) gd = *g;
    used = 0;
    row = plain ? 99 : 0;
    theme_now = theme;
    rs_pal_load(RS_PAL_BG(PAL_GROUND), gm_ground_pal[theme], 16);
    rs_pal_set(0, gm_ground_pal[theme][GC_G3]);
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < map_w(); x++)
            rs_bg_put(RS_BG3, x, y, RS_MAP(plain ? lawn_tile(x, y) : T_TALL0 + (x & 1) + (y & 1) * 2, PAL_GROUND, 0, 0, 0));
    if (plain) {                                            /* the title's: tall grass above and below */
        int a0 = rs_screen_top() >> 3, a1 = (rs_screen_bottom() + 7) >> 3, n = tall() ? 6 : 2;
        for (int x = 0; x < map_w(); x++)
            for (int k = 0; k < n; k++) {
                rs_bg_put(RS_BG3, x, (a0 + k) & 63, RS_MAP(k == n - 1 ? T_EDGE_N0 + (x & 1) : T_TALL0 + (x & 1) + (k & 1) * 2, PAL_GROUND, 0, 0, 0));
                if (tall()) rs_bg_put(RS_BG3, x, (a1 - 1 - k) & 63, RS_MAP(k == n - 1 ? T_EDGE_S0 + (x & 1) : T_TALL0 + (x & 1) + (k & 1) * 2, PAL_GROUND, 0, 0, 0));
            }
        return;
    }
    for (int x = 0; x < w; x++) put(x0 + x * 8, y0 - 8, T_EDGE_N0 + (x & 1)), put(x0 + x * 8, y0 + h * 8, T_EDGE_S0 + (x & 1));
    for (int y = 0; y < h; y++) put(x0 - 8, y0 + y * 8, T_EDGE_W0 + (y & 1)), put(x0 + w * 8, y0 + y * 8, T_EDGE_E0 + (y & 1));
    put(x0 - 8, y0 - 8, T_EDGE_NW), put(x0 + w * 8, y0 - 8, T_EDGE_NE), put(x0 - 8, y0 + h * 8, T_EDGE_SW), put(x0 + w * 8, y0 + h * 8, T_EDGE_SE);
}

/* the water's light comes and goes */
static void shimmer(int t)
{
    const rs_color *p = gm_ground_pal[theme_now];
    rs_pal_set(RS_PAL_BG(PAL_GROUND) + GC_W0, hu_lerp_color(p[GC_W0], p[GC_W1], (isin(t * 2) + 4096) * 90 / 8192));
}

/* ---- the scent ----------------------------------------------------------------------------------------------------------------- */
#define POOL        (HU_LOGO_TILES - 1)     /* (tile 0 of the layer stays empty) */
#define PAL_SCENT   4
#define CELLS       (64 * 64)
static uint8_t own[POOL][64], lit_n[POOL];      /* the dot of each pixel (1 + its number % 255); how many have one */
static uint16_t cell[CELLS], spare[POOL];       /* a cell's tile + 1; the free tiles */
static int spares;
static uint8_t shown[DOT_RING];                 /* how big each dot is painted: 3, 2, 1; 0 not */
static int32_t shown_tail, shown_head;

void scent_clear(void)
{
    static const uint8_t blank[RS_TILE_BYTES];
    rs_tiles_load(VR_SCENT, blank, 1);
    for (int k = 0; k < POOL; k++) rs_tiles_load(VR_SCENT + 1 + k, blank, 1);
    memset(own, 0, sizeof own);
    memset(lit_n, 0, sizeof lit_n);
    memset(cell, 0, sizeof cell);
    memset(shown, 0, sizeof shown);
    for (spares = 0; spares < POOL; spares++) spare[spares] = (uint16_t)(POOL - 1 - spares);
    rs_bg_fill(RS_BG2, 0);
    shown_tail = shown_head = 0;
}

static void dot_pixel(int x, int y, int id, int col)        /* col 0: only if it is this dot's */
{
    int c = ((y >> 3) & 63) * 64 + ((x >> 3) & 63), i = (y & 7) * 8 + (x & 7), k = cell[c] - 1;
    if (k < 0) {
        if (!col || !spares) return;
        k = spare[--spares];
        cell[c] = (uint16_t)(k + 1);
        rs_bg_put(RS_BG2, (x >> 3) & 63, (y >> 3) & 63, RS_MAP(k + 1, PAL_SCENT, 0, 0, 0));
    }
    if (!col && own[k][i] != id) return;
    lit_n[k] = (uint8_t)(lit_n[k] + (col && !own[k][i]) - (!col && own[k][i]));
    own[k][i] = (uint8_t)(col ? id : 0);
    rs_tile_pixel(VR_SCENT + 1 + k, x & 7, y & 7, col);
    if (lit_n[k]) return;
    cell[c] = 0;
    spare[spares++] = (uint16_t)k;
    rs_bg_put(RS_BG2, (x >> 3) & 63, (y >> 3) & 63, 0);
}

/* a dot's disc, 3 big, 2, 1 small; what it had more of before goes */
static void dot_paint(const dot *p, int32_t i, int size)
{
    static const uint8_t r2[4] = {0, 3, 6, 11};             /* (px * 2 + 1) squared, a quarter of it */
    int x = sx_of(p->u, p->v), y = sy_of(p->u, p->v), id = 1 + (int)(i % 255), was = shown[i & (DOT_RING - 1)];
    for (int dy = -3; dy <= 3; dy++)
        for (int dx = -3; dx <= 3; dx++) {
            int d = dx * dx + dy * dy, in = d < r2[size] - (size > 1), before = d < r2[was] - (was > 1);
            if (in) {
                if (size == 3 || !was) dot_pixel(x + dx, y + dy, id, (3 - size) * 4 + 1 + (int)(i & 3));
                else {                                      /* it is there already: only its colour */
                    int c = ((y + dy) >> 3 & 63) * 64 + ((x + dx) >> 3 & 63), k = cell[c] - 1;
                    if (k >= 0 && own[k][((y + dy) & 7) * 8 + ((x + dx) & 7)] == id) dot_pixel(x + dx, y + dy, id, (3 - size) * 4 + 1 + (int)(i & 3));
                }
            } else if (before) {
                dot_pixel(x + dx, y + dy, id, 0);
            }
        }
    shown[i & (DOT_RING - 1)] = (uint8_t)size;
}

void scent_draw(const world *w)
{
    static const rs_color flow[4] = {RS_RGB8(255, 252, 255), RS_RGB8(255, 190, 240), RS_RGB8(244, 120, 216), RS_RGB8(255, 160, 232)};
    int still = w->phase == PH_WIN || w->phase == PH_LOST;      /* (its clock begins again there: the line would look new) */
    for (int32_t i = shown_tail; i < shown_head && !still; i++) {
        const dot *p = &w->d[i & (DOT_RING - 1)];
        int left = i < w->tail ? 0 : scent_left(w, p), size = left > 128 ? 3 : left > 52 ? 2 : left ? 1 : 0;
        if (shown[i & (DOT_RING - 1)] && size != shown[i & (DOT_RING - 1)]) dot_paint(p, i, size);
    }
    if (!still) shown_tail = w->tail;
    for (; shown_head < w->head; shown_head++)
        if (shown_head >= w->tail) shown[shown_head & (DOT_RING - 1)] = 0, dot_paint(&w->d[shown_head & (DOT_RING - 1)], shown_head, 3);
    for (int k = 0; k < 12; k++) {
        int fade[3] = {0, 70, (w->frames >> 3) & 1 ? 130 : 0};         /* (the last fifth of its life: it blinks) */
        rs_color c = flow[((k & 3) - (int)(w->frames / 5)) & 3];
        rs_pal_set(RS_PAL_BG(PAL_SCENT) + 1 + k, hu_lerp_color(c, gm_ground_pal[theme_now][GC_G1], fade[k / 4]));
    }
    shimmer((int)w->frames);
}

/* ---- start-up, states ------------------------------------------------------------------------------------------------------------- */
void ground_init(void)
{
    rs_bg_setup(RS_BG2, 64, 64, VR_SCENT);
    rs_bg_setup(RS_BG3, map_w(), 64, VR_BG3);
    for (int i = 0; i < T_COUNT; i++) rs_tiles_load8(VR_BG3 + i, gm_ground[i], 1);
}

/* a state from a screen of another shape: the same garden, painted for this one; its scent too */
void ground_shape_changed(void)
{
    garden g = gd;
    int was = plain;
    ground_init();
    ground_begin(was ? NULL : &g, theme_now);
    ground_step(1);
}
void scent_repaint(const world *w)
{
    scent_clear();
    shown_tail = shown_head = w->tail;
}

#define S(v) rs_state_var("ground." #v, &(v), sizeof(v))
void ground_state(void)
{
    S(gd); S(plain); S(row); S(used); S(mark); S(theme_now); S(own); S(lit_n); S(cell); S(spare); S(spares); S(shown); S(shown_tail); S(shown_head);
}
#undef S
