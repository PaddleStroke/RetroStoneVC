/*
 * Gibbon Gongs: the pictures of the turned boxes. No sprite can turn on this console and the pre-drawn turns of every
 * size would not fit its memory, so the building is drawn, pixel by pixel, into tiles of a background layer: a pool of
 * CANVAS_TILES tiles goes to the 8 x 8 cells that have something in them. It costs no sprite at all, a frame in which
 * nothing moves is not drawn again, and what a box is made of is computed (grain, joints, light), at any angle.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include <string.h>

#define COLS    64                      /* 512 px: stage x from CX0 */
#define ROWS    32                      /* 256 px: stage y from CY0 */
#define CX0     (-96)
#define CY0     (-16)

/* the colours of gm_canvas_pal: light, middle, dark of each material */
enum { K_INK = 1, K_BAMBOO = 2, K_WOOD = 5, K_STONE = 8, K_CLAY = 11, K_GOLD = 14 };

static uint8_t pix[CANVAS_TILES + 1][64];       /* the pool (0: what finds no tile), drawn anew */
static uint16_t cell[ROWS * COLS];              /* the pool tile of each cell, 0: none */
static uint16_t shown[ROWS * COLS];             /* what the map has (saved) */
static uint32_t shown_hash;                     /* ... and of which picture (saved) */
static int used, vram0, layer0, pal0;
int tt_canvas_lost;
int tt_canvas_top;                      /* stage y of the first line with something in it (saved) */

void tt_canvas_init(int vram, int layer, int pal)
{
    vram0 = vram, layer0 = layer, pal0 = pal;
    memset(shown, 0, sizeof shown);
    shown_hash = 0;
}

static inline void put(int x, int y, int c)     /* canvas px */
{
    if ((unsigned)x >= COLS * 8 || (unsigned)y >= ROWS * 8) return;
    uint16_t *k = &cell[(y >> 3) * COLS + (x >> 3)];
    if (!*k) {
        if (used >= CANVAS_TILES) { tt_canvas_lost++; return; }
        *k = (uint16_t)++used;
        memset(pix[used], 0, 64);
    }
    pix[*k][(y & 7) * 8 + (x & 7)] = (uint8_t)c;
}

static inline uint32_t speck(int a, int b) { uint32_t h = (uint32_t)(a * 73 + b * 151 + 7) * 2654435761u; return h >> 24; }

/* the light comes from the top left: how much of it a side with this normal gets, in thirds: 0 light, 1 middle, 2 dark */
static int lit(int32_t nx, int32_t ny)
{
    int32_t l = -(nx * 5 + ny * 8);
    return l > 40000 ? 0 : l < -40000 ? 2 : 1;
}

typedef struct side { int left, right, up, down; } side;

/* a sleeping gong in its frame, and one awake: u, v from the middle, px */
static int gong_px(int u, int v, int awake, int t)
{
    int d2 = u * u + v * v, face = u < 0 ? -u : u;
    if (d2 > 90) return (u < -8 || u >= 8) && ((v & 7) == 3) ? K_CLAY + 2 : u + v < -10 ? K_CLAY : K_CLAY + 1;     /* the red frame */
    if (d2 > 68) return K_INK;
    if (awake) {
        int blink = t > 60 && t % 150 < 6;
        if (v >= -3 && v <= 0 && face >= 2 && face <= 4) return blink ? (v == -1 ? K_INK : K_GOLD) : v == -3 && face == 4 ? K_STONE : K_INK;
        if ((v == 3 && face <= 3) || (v == 4 && face <= 2)) return K_INK;                        /* a wide smile */
        if (v == 1 && face >= 5 && face <= 6) return K_CLAY;
        return d2 > 48 && u + v > 0 ? K_GOLD + 1 : u + v < -7 ? K_STONE : K_GOLD;
    }
    if ((v == -1 && (face == 2 || face == 5)) || (v == 0 && face >= 3 && face <= 4)) return K_INK;      /* its eyes shut */
    if (v == 4 && face <= 1) return K_INK;
    return d2 > 48 && u + v > 0 ? K_WOOD + 2 : u + v < -7 ? K_WOOD : K_WOOD + 1;
}

/* one pixel inside a box: u, v from its middle (px, rounded down), hw, hh half its size */
static int texture(const tt_body *b, int u, int v, const side *s, int awake, int t)
{
    int hw = b->hw, hh = b->hh, e = -1;
    if (b->kind == M_GONG) {
        if (u == -hw || u == hw - 1 || v == -hh || v == hh - 1) return K_INK;
        return gong_px(u, v, awake, t);
    }
    if (u == -hw || u == hw - 1 || v == -hh || v == hh - 1) return K_INK;
    if (v == -hh + 1) e = s->up;
    else if (v == hh - 2) e = s->down;
    else if (u == -hw + 1) e = s->left;
    else if (u == hw - 2) e = s->right;
    int along = hw >= hh ? u + hw : v + hh, across = hw >= hh ? v : u, half = hw >= hh ? hh : hw;
    switch (b->kind) {
    case M_BAMBOO: {                                            /* a round cane with joints */
        int j = (along + b->look) % 14, low = hw >= hh ? s->up : s->left;
        if (j == 0) return K_BAMBOO + 2;
        if (j == 1) return K_BAMBOO;
        if (low == 2) across = -across;
        return across < -half / 3 ? K_BAMBOO : across < half / 3 ? K_BAMBOO + 1 : K_BAMBOO + 2;
    }
    case M_WOOD:
        if (e >= 0) return K_WOOD + e;
        return speck((along + b->look) / 9, across) < 60 ? K_WOOD + 2 : speck((along + b->look) / 7, across + 40) < 26 ? K_WOOD : K_WOOD + 1;
    case M_ICE:                                                 /* clear, with a streak or two of light */
        if (e >= 0) return K_BAMBOO + e;
        return (u - v * 2 + b->look * 3 + 128) % 23 < 3 ? K_BAMBOO : speck(u >> 2, v >> 1) < 30 ? K_BAMBOO + 2 : K_BAMBOO + 1;
    case M_BEAM:                                                /* old timber, dark, nailed */
        if (e >= 0) return e == 2 ? K_INK : K_WOOD + 1 + e;
        if (half > 2 && across == 0 && (along == 4 || along == 2 * (hw >= hh ? hw : hh) - 5)) return K_STONE;
        return speck((along + b->look) / 9, across) < 90 ? K_INK : K_WOOD + 2;
    case M_CLAY:
        if (e >= 0) return K_CLAY + e;
        if (v >= -2 && v <= 1) return ((u + 64) / 2 + (v < 0 ? 0 : 1)) & 1 ? K_STONE : K_CLAY + 2;       /* a painted band */
        return K_CLAY + 1;
    default:
        if (e >= 0) return K_STONE + e;
        return speck(u >> 1, v >> 1) < 26 ? K_STONE + 2 : speck((u >> 1) + 9, v >> 1) < 16 ? K_STONE : K_STONE + 1;
    }
}

static int fdiv(int64_t a, int64_t b) { int64_t q = a / b; return (int)(a % b && (a < 0) != (b < 0) ? q - 1 : q); }

static void box(const tt_body *b, int awake, int t)
{
    int32_t c = b->cs, s = b->sn, x0 = b->x - CX0 * TT_ONE, y0 = b->y - CY0 * TT_ONE;
    int32_t ry = ((s < 0 ? -s : s) * b->hw + (c < 0 ? -c : c) * b->hh) / 16384 + 1;
    side sd = {lit(-c, -s), lit(c, s), lit(s, -c), lit(-s, c)};
    int ya = y0 / TT_ONE - ry, yb = y0 / TT_ONE + ry;
    int32_t hu = b->hw * 16384, hv = b->hh * 16384;             /* Q14 px */
    for (int y = ya < 0 ? 0 : ya; y <= yb && y < ROWS * 8; y++) {
        /* the pixels whose middles are inside: u = dx c + dy s, v = dy c - dx s, each between -half and half */
        int32_t dy = (y * TT_ONE + TT_ONE / 2 - y0) / 64;       /* Q10 */
        int64_t us = (int64_t)dy * s / 1024, vc = (int64_t)dy * c / 1024;       /* Q14 */
        int lo = -4096, hi = 4096;                              /* dx in 1/16 px */
        int32_t k[2] = {c, -s};
        int64_t o[2] = {us, vc}, h[2] = {hu, hv};
        int none = 0;
        for (int i = 0; i < 2; i++) {
            if (k[i] > -40 && k[i] < 40) { none |= o[i] < -h[i] || o[i] >= h[i]; continue; }
            int p = fdiv((-h[i] - o[i]) * 16, k[i]), q = fdiv((h[i] - o[i]) * 16, k[i]);
            if (p > q) { int e = p; p = q, q = e; }
            if (p > lo) lo = p;
            if (q < hi) hi = q;
        }
        if (none || lo > hi) continue;
        int xa = (int)fdiv((int64_t)x0 + lo * (TT_ONE / 16) + TT_ONE / 2, TT_ONE), xb = (int)fdiv((int64_t)x0 + hi * (TT_ONE / 16) + TT_ONE / 2, TT_ONE);
        if (xa < 0) xa = 0;
        for (int x = xa; x < xb && x < COLS * 8; x++) {
            int32_t dx = (x * TT_ONE + TT_ONE / 2 - x0) / 64;
            int u = (int)(((int64_t)dx * c + (int64_t)dy * s) >> 24), v = (int)(((int64_t)dy * c - (int64_t)dx * s) >> 24);
            u = u < -b->hw ? -b->hw : u >= b->hw ? b->hw - 1 : u, v = v < -b->hh ? -b->hh : v >= b->hh ? b->hh - 1 : v;
            put(x, y, texture(b, u, v, &sd, awake, t));
        }
    }
}

/* a boulder: a round stone, a crack in it shows how it turns */
static void ball(const tt_body *b)
{
    int r = b->hw, cx = (b->x - CX0 * TT_ONE) / 4096, cy = (b->y - CY0 * TT_ONE) / 4096;        /* Q4 */
    for (int y = cy / 16 - r - 1; y <= cy / 16 + r + 1; y++)
        for (int x = cx / 16 - r - 1; x <= cx / 16 + r + 1; x++) {
            int dx = x * 16 + 8 - cx, dy = y * 16 + 8 - cy, d2 = dx * dx + dy * dy, in = r * 16 - 18;
            if (d2 > r * r * 256) continue;
            int u = (dx * b->cs + dy * b->sn) >> 18, v = (dy * b->cs - dx * b->sn) >> 18, l = -(dx * 5 + dy * 8);
            int c = d2 > in * in ? K_INK : l > r * 90 ? K_STONE : l < -r * 70 ? K_STONE + 2 : K_STONE + 1;
            if (c != K_INK && ((u + v == 1 && v < r / 2 && v > -r) || (u - v == r / 2 && u > 0 && v > -r / 3) || (c != K_STONE + 2 && speck(u >> 1, v >> 1) < 22))) c = K_STONE + 2;
            put(x, y, c);
        }
}

/* a line w px wide, its colours along it and at its sides */
static void line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int w, int c0, int c1, int side)       /* Q16 */
{
    int32_t dx = x1 - x0, dy = y1 - y0, l = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
    int n = l / TT_ONE + 1, flat = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy);
    for (int i = 0; i <= n; i++) {
        int x = (x0 + (int32_t)((int64_t)dx * i / n)) / TT_ONE - CX0, y = (y0 + (int32_t)((int64_t)dy * i / n)) / TT_ONE - CY0;
        for (int k = -w; k <= w; k++) put(flat ? x : x + k, flat ? y + k : y, k == -w || k == w ? side : i / 3 & 1 ? c0 : c1);
    }
}

static void rope(const tt_phys *p, int i)
{
    int32_t e[4];
    tt_rope_ends(p, i, e);
    int32_t slack = p->rc[i].p[0].sep / 2, mx = e[0] / 2 + e[2] / 2, my = e[1] / 2 + e[3] / 2;
    if (slack < 2 * TT_ONE) { line(e[0], e[1], e[2], e[3], 1, K_WOOD, K_WOOD + 1, K_INK); return; }
    my += slack > 20 * TT_ONE ? 20 * TT_ONE : slack;
    line(e[0], e[1], mx, my, 1, K_WOOD, K_WOOD + 1, K_INK), line(mx, my, e[2], e[3], 1, K_WOOD, K_WOOD + 1, K_INK);
}

static uint32_t mix(uint32_t h, int32_t v) { return (h ^ (uint32_t)v) * 16777619u; }

static void show(uint32_t hash)
{
    for (int k = 1; k <= used; k++) rs_tiles_load8(vram0 + k, pix[k], 1);
    tt_canvas_top = CY0 + ROWS * 8;
    for (int i = 0; i < ROWS * COLS; i++) {
        if (cell[i] && CY0 + i / COLS * 8 < tt_canvas_top) tt_canvas_top = CY0 + i / COLS * 8;
        if (cell[i] == shown[i]) continue;
        rs_bg_put(layer0, i % COLS, i / COLS, (uint16_t)(cell[i] ? cell[i] | pal0 << 10 : 0));
        shown[i] = cell[i];
    }
    shown_hash = hash;
}

void tt_canvas_clear(void)
{
    if (shown_hash == 1) return;
    memset(cell, 0, sizeof cell);
    used = 0;
    show(1);
}

int tt_canvas_draw(const tt_world *w, int trail)
{
    uint32_t h = 2166136261u;
    int face[TT_BODIES];
    if (trail) h = mix(h, w->nt * 1000 + w->tap_dot + w->used * 77);
    for (int i = 0; i < w->P.n; i++) {
        const tt_body *b = &w->P.b[i];
        face[i] = -1;
        if (b->shape == TT_NONE || b->mark || b->kind >= M_COUNT) continue;
        h = mix(mix(mix(h, b->x / 4096), b->y / 4096), (int32_t)(b->a >> 20) + b->kind * 5000);
    }
    for (int g = 0; g < w->gongs; g++) {
        if (w->gong[g] < 0) continue;
        int t = w->ring_t[g];
        face[w->gong[g]] = w->rung >> g & 1 ? t : -1;
        h = mix(h, (w->rung >> g & 1) * 2 + (t > 60 && t < 9999 && t % 150 < 6));
    }
    for (int i = 0; i < w->P.nr; i++) h = mix(h, w->P.rc[i].p[0].sep / 8192 + w->P.r[i].len);
    h |= 2;
    if (h == shown_hash) return 0;
    memset(cell, 0, sizeof cell);
    used = 0;
    if (trail)                                                  /* the last throw's way, under everything */
        for (int i = 0; i < w->nt; i++) {
            int x = w->tx[i] - CX0, y = w->ty[i] - CY0, big = i == w->tap_dot;
            for (int dy = -1 - big; dy <= big; dy++)
                for (int dx = -1 - big; dx <= big; dx++) put(x + dx, y + dy, big ? K_CLAY : K_GOLD + 1);
        }
    const tt_level *l = tt_level_get(w->level);
    for (int i = 0; i < l->n; i++) {                            /* the stands of what turns */
        const tt_item *it = &l->it[i];
        if (!it->hinge) continue;
        int32_t x = it->x * TT_ONE, y = (GROUND_Y - it->y) * TT_ONE - it->h * (TT_ONE / 2);
        for (int s = -1; s <= 1; s += 2) line(x, y, x + s * (it->hinge / 4 + 3) * TT_ONE, y + it->hinge * TT_ONE, 2, K_WOOD + 2, K_WOOD + 2, K_INK);
    }
    for (int i = 0; i < w->P.nr; i++) rope(&w->P, i);
    for (int i = 0; i < w->P.n; i++) {
        const tt_body *b = &w->P.b[i];
        if (b->shape == TT_NONE || b->mark || b->kind >= M_COUNT) continue;
        if (b->shape == TT_BALL) { ball(b); continue; }
        box(b, face[i] >= 0, face[i]);
        if (!b->hinged) continue;
        for (int y = -2; y <= 1; y++)                           /* its bolt */
            for (int x = -2; x <= 1; x++) put(b->x / TT_ONE - CX0 + x, b->y / TT_ONE - CY0 + y, x == -2 || y == -2 || x == 1 || y == 1 ? K_INK : K_STONE);
    }
    show(h);
    return used;
}

#define S(v) rs_state_var("canvas." #v, &(v), sizeof(v))
void tt_canvas_state(void) { S(shown); S(shown_hash); S(vram0); S(layer0); S(pal0); S(tt_canvas_lost); S(tt_canvas_top); }
#undef S
