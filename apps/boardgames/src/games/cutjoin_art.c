/*
 * Cut and Join's pictures, painted by code: the canyon seen from above (the two goats' grassy cliffs, the meadow
 * between them, their walls going down, a river far below on either side of it, the pillars of rock standing up to us),
 * ropes and planks, the two goats, the shears, the cabbage; and its sounds, synthesised: a snip, a plank knocked home,
 * a rope drawn tight, a rope plucked, a bleat, a mouthful of cabbage.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/cutjoin_art.h"
#include "games/pzkit.h"
#include "shell.h"

const uint8_t CJ_SCARF[2][3] = {{222, 58, 46}, {24, 152, 170}};
static const uint8_t ROPE[3] = {236, 206, 146}, ROPE_LOW[3] = {150, 104, 58}, ROPE_INK[3] = {44, 28, 20},
                     WOOD[3] = {226, 164, 88}, WOOD_LOW[3] = {120, 72, 34}, WHITE[3] = {255, 255, 255};

/* ---- where things are -------------------------------------------------------------------------------------------- */
void cj_view_fit(cj_view *v)
{
    v->across = v->w > v->h;
    float a = v->across ? v->h : v->w, b = v->across ? v->w : v->h;
    v->q = fminf(a / CJ_W, b / (2 * CJ_H)) * 100;
}

void cj_at(const cj_view *v, int half, float x, float y, float *sx, float *sy)
{
    float a = x / CJ_W, b = y / (2 * CJ_H);
    if (v->flipped != half) { a = 1 - a; b = 1 - b; }
    *sx = v->x0 + v->w * (v->across ? b : a);
    *sy = v->y0 + v->h * (v->across ? a : 1 - b);
}

cj_curve cj_lie(const cj_view *v, const cj_map *m, int half, int r)
{
    cj_curve c;
    cj_at(v, half, m->px[r][0], m->py[r][0], &c.x[0], &c.y[0]);
    cj_at(v, half, m->px[r][1], m->py[r][1], &c.x[2], &c.y[2]);
    float dx = c.x[2] - c.x[0], dy = c.y[2] - c.y[0], k = (art_hash(r, 7) - 0.5f) * 0.22f;
    c.x[1] = (c.x[0] + c.x[2]) / 2 - k * dy;
    c.y[1] = (c.y[0] + c.y[2]) / 2 + k * dx;
    return c;
}

void cj_on(const cj_curve *c, float t, float *x, float *y)
{
    float u = 1 - t;
    *x = u * u * c->x[0] + 2 * u * t * c->x[1] + t * t * c->x[2];
    *y = u * u * c->y[0] + 2 * u * t * c->y[1] + t * t * c->y[2];
}

/* ---- the canyon -------------------------------------------------------------------------------------------------- */
static void mix(float c[3], const uint8_t to[3], float a)
{
    a = clampf(a, 0, 1);
    for (int i = 0; i < 3; i++) c[i] += (to[i] - c[i]) * a;
}

/* a sine good to a thousandth, five times as fast as sinf(): the canyon takes a dozen a pixel */
static inline float quick_sin(float x)
{
    x *= 0.15915494f;                           /* in turns, -0.5..0.5 */
    x -= (float)(int)(x + (x < 0 ? -0.5f : 0.5f));
    float y = 8 * x - 16 * x * fabsf(x);
    return 0.225f * (y * fabsf(y) - y) + y;
}

/* smooth waves for the edges and the rock, -1..1 */
static float wave(float x, float y)
{
    return (quick_sin(1.7f * x + 0.6f * y) + quick_sin(2.9f * x - 1.3f * y + 1.1f) +
            quick_sin(5.3f * x + 2.2f * y + 4) * 0.6f + quick_sin(0.9f * x - 3.7f * y + 2) * 0.8f) / 3.4f;
}

/* a pillar's outline: how far its rim is from its middle at this angle (1 on average) */
static float rim(int v, float ang)
{
    return 1 + 0.09f * sinf(3 * ang + 5 * art_hash(v, 1)) + 0.07f * sinf(5 * ang + 6 * art_hash(v, 2)) +
           0.04f * sinf(9 * ang + 6 * art_hash(v, 3));
}

static void slab(uint8_t *o, int W, int H, float cx, float cy, float r, int v, const uint8_t rgb[3], float a, int top)
{
    for (int y = (int)fmaxf(0, cy - 1.3f * r - 1); y < H && y <= cy + 1.3f * r + 1; y++)
        for (int x = (int)fmaxf(0, cx - 1.3f * r - 1); x < W && x <= cx + 1.3f * r + 1; x++) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = sqrtf(dx * dx + dy * dy), e = r;
            if (d > 1.2f * r + 0.5f) continue;  /* (the rim is 0.8 to 1.2 of r: worked out near it only) */
            if (top || d > 0.8f * r - 0.5f) e = r * rim(v, atan2f(dy, dx)) - d;
            float cov = clampf(e + 0.5f, 0, 1);
            if (cov <= 0) continue;
            float c[3] = {rgb[0], rgb[1], rgb[2]};
            if (top) {                          /* lit from the top left: a bright edge there, grain, a crack or two */
                static const uint8_t GRASS[3] = {128, 168, 70};
                float lit = -(dx + dy) / (1.41f * r), k = 1 + 0.05f * art_noise(x / 2, y / 2) + 0.1f * lit;
                if (e < 0.16f * r) k += 0.24f * lit;
                float n = wave(5 * dx / r + 9 * art_hash(v, 5), 5 * dy / r + 3 * v);
                if (fabsf(n) < 0.05f) k -= 0.14f;
                if (n > 0.38f && e > 0.12f * r) mix(c, GRASS, 0.8f);
                for (int i = 0; i < 3; i++) c[i] *= k;
            }
            uint8_t p[3];
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(c[i], 0, 255);
            pzk_over(o + 4 * (y * W + x), p, a * cov);
        }
}

void cj_paint_canyon(uint8_t *o, int W, int H, const cj_view *v, const cj_map *m)
{
    static const uint8_t DEEP[3] = {22, 46, 66}, BANK[3] = {52, 66, 72}, RIVER[3] = {38, 126, 148}, FOAM[3] = {150, 214, 220},
                         WALL[3] = {150, 98, 62}, WALL_LOW[3] = {44, 50, 62}, STRATA[3] = {196, 140, 92},
                         GRASS[3] = {118, 162, 66}, GRASS_LOW[3] = {84, 128, 52}, EARTH[3] = {214, 170, 112},
                         LUSH[3] = {150, 196, 74};
    float q = v->q, L = v->across ? v->w : v->h;
    int x0 = (int)fmaxf(0, v->x0), y0 = (int)fmaxf(0, v->y0);
    int x1 = (int)fminf((float)W, ceilf(v->x0 + v->w)), y1 = (int)fminf((float)H, ceilf(v->y0 + v->h));
    /* what depends on the place along the cliffs only, worked out once */
    int n = (int)ceilf(v->across ? v->h : v->w) + 2;
    typedef struct { float mid[2], half, turn, edge[3], vig; } column;
    column *cols = malloc((size_t)n * sizeof *cols);
    if (!cols) return;
    for (int i = 0; i < n; i++) {
        float side = i + 0.5f + ((v->across ? y0 - v->y0 : x0 - v->x0)), s = side / q;
        for (int e = 0; e < 2; e++)
            cols[i].mid[e] = (0.255f + 0.49f * e) * L / q + 0.42f * sinf(0.55f * s + 0.7f + 2 * e) + 0.2f * sinf(1.4f * s + e);
        cols[i].half = 1.05f + 0.22f * sinf(0.9f * s + 2);
        cols[i].turn = 1.2f * sinf(1.1f * s);
        for (int e = 0; e < 3; e++)             /* the cliffs', from the board's ends; the meadow's, from its middle */
            cols[i].edge[e] = (e < 2 ? CJ_BANK : CJ_H - CJ_LEA) * L / (2 * CJ_H * q) + 0.26f + (e < 2 ? 0.11f : 0.07f) * wave(1.6f * s + 7 * e, 3 * e + 1.0f);
        cols[i].vig = 1 - 0.10f * powf(clampf(fabsf(2 * side / (v->across ? v->h : v->w) - 1), 0, 1), 3);
    }
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            const column *k = &cols[v->across ? y - y0 : x - x0];
            float px = x + 0.5f - v->x0, py = y + 0.5f - v->y0;
            float along = v->across ? px : v->h - py, side = v->across ? py : px;   /* pixels: from a cliff, along it */
            float a = along / q, s = side / q, c[3] = {DEEP[0], DEEP[1], DEEP[2]};
            /* far below: the river winding between its banks, its current drawn along it */
            float off = a - k->mid[2 * along > L], middle = fabsf(along - L / 2) / q;
            int grass = along / q <= k->edge[0] || (L - along) / q <= k->edge[1] || middle <= k->edge[2];   /* (it hides
                                                                                                * all below) */
            if (!grass && fabsf(off) < k->half + 2.15f) {
                float half = k->half + 0.12f * wave(1.3f * s, 0.4f * a);
                mix(c, BANK, clampf(1.5f - fabsf(fabsf(off) - half - 0.5f), 0, 1) * (0.45f + 0.25f * wave(1.1f * s, 1.3f * a)));
                float in = clampf((half - fabsf(off)) * 3, 0, 1);
                mix(c, RIVER, in);
                float flow = in > 0 ? quick_sin(9 * off + k->turn + 2 * wave(0.45f * s, 0.8f * off)) : 0;
                if (3 * flow > 2.2f) mix(c, FOAM, in * 0.34f * clampf(3 * flow - 2.2f, 0, 1) * (0.6f + 0.4f * wave(0.8f * s, off)));
                mix(c, FOAM, 0.4f * clampf(1 - fabsf(fabsf(off) - half + 0.08f) * 9, 0, 1));
            }
            for (int e = 0; e < 3; e++) {       /* the cliffs, the meadow: the wall going down, then the top */
                float d = e == 2 ? middle : (e ? L - along : along) / q;
                float deep = d - k->edge[e];     /* over the edge: 0 at the rim, 1 at the foot */
                if (deep > 1.0f) continue;
                if (deep > 0) {
                    float f = deep, w[3] = {WALL[0], WALL[1], WALL[2]};
                    float band = quick_sin(16 * sqrtf(deep * sqrtf(deep)) + 1.4f * wave(1.2f * s, 2.0f * e) + 0.8f * wave(4 * s, deep));
                    mix(w, STRATA, 0.55f * clampf(band, 0, 1));
                    mix(w, WALL_LOW, 1.25f * f + 0.18f * wave(5 * s, 0.5f * deep));
                    uint8_t t[3] = {(uint8_t)w[0], (uint8_t)w[1], (uint8_t)w[2]};
                    mix(c, t, clampf((1 - f) * 3, 0, 1));
                } else {
                    float n = wave(2.1f * s, 2.3f * d + 5 * e), fine = art_noise(x, y);
                    c[0] = GRASS[0]; c[1] = GRASS[1]; c[2] = GRASS[2];
                    mix(c, GRASS_LOW, 0.5f + 0.8f * n);
                    if (e == 2) mix(c, LUSH, 0.55f + 0.25f * n);
                    for (int i = 0; i < 3; i++) c[i] *= 1 + 0.10f * fine + 0.05f * art_noise(x / 3, y / 3);
                    mix(c, EARTH, clampf(1.15f - (-deep) * 7 + 0.3f * n, 0, 1));     /* the worn rim */
                    if (deep > -0.03f) mix(c, WHITE, 0.25f);
                }
            }
            uint8_t *p = o + 4 * (y * W + x);
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(c[i] * k->vig * (1 + 0.02f * art_noise(x, y)), 0, 255);
            p[3] = 255;
        }
    free(cols);
    /* the pillars: their shafts come up to us out of the mist, leaning away from the middle of the view */
    float mx = v->x0 + v->w / 2, my = v->y0 + v->h / 2;
    static const uint8_t TOP[3] = {206, 188, 160}, LOW[3] = {40, 62, 78}, HIGH[3] = {146, 118, 92}, NIGHT[3] = {8, 20, 34};
    for (int j = 0; j < 2 * (m->nodes - 2); j++) {
        int i = 2 + j / 2;
        float sx, sy, r = 0.40f * q;
        cj_at(v, j & 1, m->x[i], m->y[i], &sx, &sy);
        int steps = (int)clampf(0.6f * q, 14, 44);
        float vx = mx - sx, vy = my - sy, l = hypotf(vx, vy) + 0.001f, reach = 0.35f * q + 0.13f * l;
        slab(o, W, H, sx + vx / l * reach + 0.25f * q, sy + vy / l * reach + 0.3f * q, 0.42f * q, i, NIGHT, 0.35f, 0);
        for (int k = steps; k > 0; k--) {
            float f = k / (float)steps, c[3] = {HIGH[0], HIGH[1], HIGH[2]};
            mix(c, LOW, 1.1f * f);
            float band = 1 + 0.12f * sinf(17 * f + 2 * i);
            uint8_t t[3];
            for (int z = 0; z < 3; z++) t[z] = (uint8_t)clampf(c[z] * band * 0.86f, 0, 255);
            slab(o, W, H, sx + vx / l * reach * f, sy + vy / l * reach * f + 0.06f * q * f, r * (1 - 0.32f * f), i, t, 1, 0);
        }
        slab(o, W, H, sx, sy, r, i, TOP, 1, 1);
    }
    /* the stakes the ropes are tied to, one on each pillar, one a rope on the banks: their heads painted in the colour of
     * the goat whose way it is */
    static const uint8_t STAKE[3] = {128, 82, 46};
    for (int j = 4; j < 2 * (m->nodes + m->ropes); j++) {
        int i = j / 2, half = j & 1;
        float sx, sy;
        if (i < m->nodes) cj_at(v, half, m->x[i], m->y[i], &sx, &sy);
        else if (m->a[i - m->nodes] < 2) cj_at(v, half, m->px[i - m->nodes][0], m->py[i - m->nodes][0], &sx, &sy);
        else continue;
        float r = (i < m->nodes ? 0.155f : 0.125f) * q;
        pzk_ball(o, W, H, sx + 0.25f * r, sy + 0.35f * r, 1.25f * r, ROPE_INK, 0.4f, 0);
        pzk_ball(o, W, H, sx, sy, r + fmaxf(0.7f, 0.02f * q), ROPE_INK, 1, 0);
        pzk_ball(o, W, H, sx, sy, r, STAKE, 1, 0.5f);
        pzk_ball(o, W, H, sx, sy, 0.66f * r, CJ_SCARF[half], 1, 0.4f);
    }
}

/* ---- ropes and planks -------------------------------------------------------------------------------------------- */
/* the lay of the strands across a rope: its colour at `along` (pixels), up -1..1 of its half width */
static void strand(float along, float up, float wide, uint8_t rgb[3])
{
    float turn = along / (1.15f * wide) + 0.42f * up, f = turn - floorf(turn);
    float round = 1 - 0.45f * (up + 0.35f) * (up + 0.35f), groove = clampf(fabsf(f - 0.5f) * 7 - 2.35f, 0, 1);
    for (int i = 0; i < 3; i++) {
        float c = ROPE[i] + (ROPE_LOW[i] - ROPE[i]) * 0.72f * groove;
        rgb[i] = (uint8_t)clampf(c * round * 1.04f, 0, 255);
    }
}

void cj_paint_strand(int len, int wide, uint8_t *o)
{
    float c = wide / 2.0f, r = c - 1, ink = fmaxf(1, 0.17f * wide);
    for (int y = 0; y < wide; y++)
        for (int x = 0; x < len; x++) {
            uint8_t *p = o + 4 * (y * len + x), rgb[3];
            float d = fabsf(y + 0.5f - c), in = clampf(r - ink - d + 0.5f, 0, 1);
            strand(x + 0.5f, (y + 0.5f - c) / (r - ink), 2 * (r - ink), rgb);
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)(ROPE_INK[i] + (rgb[i] - ROPE_INK[i]) * in);
            p[3] = (uint8_t)(255 * clampf(r - d + 0.5f, 0, 1));
        }
}

static void slat_colour(float u, float v, float rgb[3])   /* u across the plank's width, v along it: -1..1 */
{
    float k = 1.02f - 0.10f * u - 0.05f * v + 0.05f * sinf(9 * u + 2 * v);
    if (fabsf(u) > 0.72f) k += u < 0 ? 0.12f : -0.2f;
    for (int i = 0; i < 3; i++) rgb[i] = WOOD[i] * k;
    if (fabsf(fabsf(v) - 0.7f) < 0.09f && fabsf(u) < 0.32f) mix(rgb, WOOD_LOW, 0.8f);   /* the nail */
}

void cj_paint_slat(int w, int h, uint8_t *o)
{
    float ink = fmaxf(0.8f, 0.14f * w);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *p = o + 4 * (y * w + x);
            float e = fminf(fminf(x + 0.5f, w - x - 0.5f), fminf(y + 0.5f, h - y - 0.5f)), c[3];
            slat_colour(2 * (x + 0.5f) / w - 1, 2 * (y + 0.5f) / h - 1, c);
            float in = clampf(e - ink + 0.3f, 0, 1);
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(WOOD_LOW[i] * 0.6f + (c[i] - WOOD_LOW[i] * 0.6f) * in, 0, 255);
            p[3] = (uint8_t)(255 * clampf(e + 0.4f, 0, 1));
        }
}

static void rope_part(uint8_t *o, int W, int H, const cj_curve *c, float t0, float t1, float wide, float a)
{
    float x, y, px, py, l = 0;
    int n = 26;
    for (int pass = 0; pass < 2; pass++) {
        cj_on(c, t0, &px, &py);
        l = 0;
        for (int i = 1; i <= n; i++) {
            cj_on(c, t0 + (t1 - t0) * i / n, &x, &y);
            if (!pass) pzk_stroke(o, W, H, px, py, x, y, 0.5f * wide + fmaxf(0.8f, 0.17f * wide), ROPE_INK, 0.9f * a);
            else {
                float d = hypotf(x - px, y - py), f = l / (1.6f * wide);
                pzk_stroke(o, W, H, px, py, x, y, 0.5f * wide, ROPE, a);
                if (wide > 2.5f && f - floorf(f) < 0.5f)
                    pzk_stroke(o, W, H, x - 0.3f * wide, y - 0.3f * wide, x + 0.3f * wide, y + 0.3f * wide, 0.12f * wide, ROPE_LOW, 0.7f * a);
                l += d;
            }
            px = x;
            py = y;
        }
    }
}

void cj_paint_rope(uint8_t *o, int W, int H, const cj_view *v, const cj_map *m, int half, int r, int state)
{
    cj_curve c = cj_lie(v, m, half, r);
    float q = v->q, len = hypotf(c.x[2] - c.x[0], c.y[2] - c.y[0]);
    if (state == CJ_BARE) { rope_part(o, W, H, &c, 0, 1, 0.105f * q, 1); return; }
    if (state == CJ_GONE) {
        float t = clampf(0.42f * q / len, 0, 0.3f);
        rope_part(o, W, H, &c, 0, t, 0.085f * q, 0.8f);
        rope_part(o, W, H, &c, 1, 1 - t, 0.085f * q, 0.8f);
        return;
    }
    int n = (int)(len / (0.17f * q));
    for (int s = -1; s <= 1; s += 2) {          /* the two hand ropes */
        cj_curve e = c;
        float dx = (c.x[2] - c.x[0]) / len, dy = (c.y[2] - c.y[0]) / len;
        for (int i = 0; i < 3; i++) { e.x[i] -= s * 0.17f * q * dy; e.y[i] += s * 0.17f * q * dx; }
        rope_part(o, W, H, &e, 0, 1, 0.06f * q, 1);
    }
    for (int i = 1; i < n; i++) {
        float x, y, x2, y2, t = i / (float)n;
        cj_on(&c, t - 0.01f, &x, &y);
        cj_on(&c, t + 0.01f, &x2, &y2);
        float l = hypotf(x2 - x, y2 - y), nx = -(y2 - y) / l, ny = (x2 - x) / l, h = 0.2f * q, wd = 0.062f * q;
        x = (x + x2) / 2;
        y = (y + y2) / 2;
        pzk_stroke(o, W, H, x - nx * h, y - ny * h, x + nx * h, y + ny * h, wd + fmaxf(0.7f, 0.016f * q), ROPE_INK, 0.95f);
        pzk_stroke(o, W, H, x - nx * h, y - ny * h, x + nx * h, y + ny * h, wd, WOOD, 1);
    }
    for (int e = 0; e < 3; e += 2) {            /* the knots, in its goat's colour */
        pzk_ball(o, W, H, c.x[e], c.y[e], 0.15f * q, ROPE_INK, 1, 0);
        pzk_ball(o, W, H, c.x[e], c.y[e], 0.12f * q, CJ_SCARF[half], 1, 0.6f);
    }
}

/* ---- the goats, the signs ---------------------------------------------------------------------------------------- */
/* a horn: a tapering crescent up from the brow, curling out; s its side */
static void horn(float s, float grow, float p[24])
{
    int k = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i <= 5; i++) {
            float t = (pass ? 5 - i : i) / 5.0f, w = (0.062f * (1 - t) + 0.006f) * (pass ? -1 : 1) * grow;
            float x = 0.085f + 0.05f * t + 0.27f * t * t * t, y = 0.30f - 0.34f * t + 0.13f * t * t * t;
            float a = atan2f(-0.34f + 0.39f * t * t, 0.05f + 0.81f * t * t);   /* its way there */
            p[k++] = 0.5f + s * (x + w * sinf(a) * -1);
            p[k++] = y + w * cosf(a);
        }
}

void cj_paint_goat(int player, int size, uint8_t *o)
{
    static const uint8_t FUR[2][3] = {{252, 246, 232}, {112, 78, 62}}, MUZZLE[2][3] = {{250, 220, 200}, {236, 214, 190}},
                         HORN[2][3] = {{176, 134, 86}, {236, 212, 168}}, INK[2][3] = {{74, 50, 38}, {34, 22, 18}},
                         EAR[2][3] = {{246, 190, 176}, {186, 130, 112}}, BEARD[2][3] = {{255, 255, 250}, {246, 232, 212}},
                         EYE[3] = {255, 216, 92}, DARK[3] = {30, 20, 16};
    int who = player & 1;
    const uint8_t *ink = INK[who], *fur = FUR[who];
    float ln = 0.026f, h[24];
    memset(o, 0, (size_t)size * size * 4);
    art_fig *f = art_fig_new();
    for (int s = -1; s <= 1; s += 2) { horn((float)s, 1, h); art_poly(f, ART_PART, h, 12); }
    art_fig_paint(o, size, f, HORN[who], ink, ln, 0.4f);
    f = art_fig_new();                          /* their rings */
    for (int s = -1; s <= 1; s += 2) {
        horn((float)s, 0.8f, h);
        for (int i = 1; i <= 3; i++) art_band(f, ART_PART, h[2 * i], h[2 * i + 1], h[2 * (11 - i)], h[2 * (11 - i) + 1], 0.018f);
    }
    art_fig_paint(o, size, f, ink, ink, 0, 0);
    f = art_fig_new();                          /* the scarf */
    art_ellipse(f, ART_PART, 0.5f, 0.845f, 0.25f, 0.085f);
    const float tail[] = {0.62f, 0.85f, 0.75f, 0.83f, 0.83f, 0.965f, 0.69f, 0.985f};
    art_poly(f, ART_PART, tail, 4);
    art_fig_paint(o, size, f, CJ_SCARF[who], ink, ln, 0.4f);
    f = art_fig_new();                          /* the ears, long and hanging out sideways */
    const float le[] = {0.35f, 0.355f, 0.22f, 0.335f, 0.09f, 0.40f, 0.025f, 0.52f, 0.11f, 0.535f, 0.24f, 0.49f, 0.35f, 0.45f};
    const float li[] = {0.29f, 0.395f, 0.20f, 0.39f, 0.115f, 0.44f, 0.075f, 0.50f, 0.14f, 0.495f, 0.25f, 0.45f};
    float re[14], ri[12];
    for (int i = 0; i < 7; i++) { re[2 * i] = 1 - le[2 * i]; re[2 * i + 1] = le[2 * i + 1]; }
    for (int i = 0; i < 6; i++) { ri[2 * i] = 1 - li[2 * i]; ri[2 * i + 1] = li[2 * i + 1]; }
    art_poly(f, ART_PART, le, 7);
    art_poly(f, ART_PART, re, 7);
    art_fig_paint(o, size, f, fur, ink, ln, 0.3f);
    f = art_fig_new();
    art_poly(f, ART_PART, li, 6);
    art_poly(f, ART_PART, ri, 6);
    art_fig_paint(o, size, f, EAR[who], EAR[who], 0, 0);
    f = art_fig_new();                          /* the beard, then the long face */
    const float beard[] = {0.405f, 0.74f, 0.595f, 0.74f, 0.585f, 0.86f, 0.545f, 0.925f, 0.525f, 0.995f, 0.475f, 0.94f, 0.43f, 0.87f};
    art_poly(f, ART_PART, beard, 7);
    art_fig_paint(o, size, f, BEARD[who], ink, 0.02f, 0.2f);
    f = art_fig_new();
    const float head[] = {0.50f, 0.215f, 0.60f, 0.235f, 0.68f, 0.31f, 0.70f, 0.42f, 0.665f, 0.55f, 0.625f, 0.68f, 0.605f, 0.77f, 0.55f, 0.815f,
                          0.45f, 0.815f, 0.395f, 0.77f, 0.375f, 0.68f, 0.335f, 0.55f, 0.30f, 0.42f, 0.32f, 0.31f, 0.40f, 0.235f};
    art_poly(f, ART_PART, head, 15);
    art_fig_paint(o, size, f, fur, ink, ln, 0.35f);
    f = art_fig_new();                          /* a pale blaze down the dark one's nose, a tuft on the brow */
    const float blaze[] = {0.50f, 0.36f, 0.535f, 0.50f, 0.565f, 0.66f, 0.435f, 0.66f, 0.465f, 0.50f};
    art_poly(f, ART_PART, blaze, 5);
    art_fig_paint(o, size, f, who ? MUZZLE[1] : BEARD[0], MUZZLE[who], 0, 0);
    f = art_fig_new();
    art_ellipse(f, ART_PART, 0.5f, 0.725f, 0.105f, 0.082f);
    art_fig_paint(o, size, f, MUZZLE[who], MUZZLE[who], 0, 0.15f);
    f = art_fig_new();
    const float tuft[] = {0.40f, 0.235f, 0.50f, 0.17f, 0.60f, 0.235f, 0.585f, 0.33f, 0.54f, 0.29f, 0.50f, 0.385f, 0.46f, 0.29f, 0.415f, 0.33f};
    static const uint8_t TUFT[2][3] = {{236, 214, 178}, {66, 44, 36}};
    art_poly(f, ART_PART, tuft, 8);
    art_fig_paint(o, size, f, TUFT[who], ink, 0.014f, 0.2f);
    f = art_fig_new();                          /* the eyes, far apart, their pupils lying flat as goats' do */
    art_ellipse(f, ART_PART, 0.385f, 0.465f, 0.068f, 0.076f);
    art_ellipse(f, ART_PART, 0.615f, 0.465f, 0.068f, 0.076f);
    art_fig_paint(o, size, f, EYE, ink, 0.018f, 0);
    f = art_fig_new();
    art_ellipse(f, ART_PART, 0.39f, 0.47f, 0.046f, 0.032f);
    art_ellipse(f, ART_PART, 0.61f, 0.47f, 0.046f, 0.032f);
    art_ellipse(f, ART_PART, 0.462f, 0.695f, 0.022f, 0.013f);
    art_ellipse(f, ART_PART, 0.538f, 0.695f, 0.022f, 0.013f);
    art_arc(f, ART_PART, 0.5f, 0.725f, 0.042f, 0.060f, 200, 340);
    art_fig_paint(o, size, f, DARK, DARK, 0, 0);
}

static void turn_pt(float *x, float *y, float cx, float cy, float deg)
{
    float a = deg * ART_PI / 180, dx = *x - cx, dy = *y - cy;
    *x = cx + dx * cosf(a) - dy * sinf(a);
    *y = cy + dx * sinf(a) + dy * cosf(a);
}

void cj_paint_shears(int player, int shut, int size, uint8_t *o)
{
    static const uint8_t INK[3] = {40, 26, 20}, STEEL[3] = {226, 232, 238};
    const uint8_t *col = CJ_SCARF[player & 1];
    memset(o, 0, (size_t)size * size * 4);
    float S = (float)size;
    float open = shut ? 3 : 24;                 /* the shears, their blades up, turned a little */
    for (int pass = 0; pass < 2; pass++) {
        art_fig *f = art_fig_new();
        for (int s = -1; s <= 1; s += 2) {
            if (!pass) {
                float b[] = {0.445f, 0.60f, 0.45f, 0.16f, 0.50f, 0.03f, 0.555f, 0.30f, 0.555f, 0.62f};
                for (int i = 0; i < 5; i++) {
                    if (s > 0) b[2 * i] = 1 - b[2 * i];
                    turn_pt(&b[2 * i], &b[2 * i + 1], 0.5f, 0.54f, s * open);
                    turn_pt(&b[2 * i], &b[2 * i + 1], 0.5f, 0.5f, 20);
                }
                art_poly(f, ART_PART, b, 5);
            } else {
                float x = 0.5f - s * 0.15f, y = 0.79f, bx = 0.5f - s * 0.02f, by = 0.55f;
                turn_pt(&x, &y, 0.5f, 0.54f, s * open * 0.55f);
                turn_pt(&x, &y, 0.5f, 0.5f, 20);
                turn_pt(&bx, &by, 0.5f, 0.5f, 20);
                art_band(f, ART_PART, bx, by, bx + (x - bx) * 0.6f, by + (y - by) * 0.6f, 0.085f);
                art_arc(f, ART_PART, x, y, 0.075f, 0.145f, 0, 360);
            }
        }
        art_fig_paint(o, size, f, pass ? col : STEEL, INK, 0.026f, pass ? 0.3f : 0.4f);
    }
    pzk_ball(o, size, size, 0.5f * S, 0.545f * S, 0.045f * S, INK, 1, 0);
    pzk_ball(o, size, size, 0.5f * S, 0.545f * S, 0.026f * S, STEEL, 1, 0.5f);
}

/* a head of cabbage from above: wide leaves folded over each other, their ribs, the pale heart; bites 0..3 out of it */
void cj_paint_cabbage(int bites, int size, uint8_t *o)
{
    static const uint8_t INK[3] = {28, 62, 30}, RIB[3] = {226, 244, 188};
    static const uint8_t LEAF[4][3] = {{62, 132, 52}, {98, 172, 66}, {146, 206, 92}, {206, 236, 146}};
    static const float FAR[4] = {0.27f, 0.19f, 0.10f, 0}, WIDE[4] = {0.21f, 0.19f, 0.17f, 0.12f};
    float S = (float)size;
    memset(o, 0, (size_t)size * size * 4);
    for (int ring = 0; ring < 4; ring++) {
        int n = ring == 3 ? 1 : 7 - ring;
        for (int i = 0; i < n; i++) {
            float a = 2 * ART_PI * i / n + 0.7f * ring + 0.2f, dx = cosf(a), dy = sinf(a), w = WIDE[ring] * S;
            float x = S / 2 + FAR[ring] * S * dx, y = S / 2 + FAR[ring] * S * dy;
            pzk_ball(o, size, size, x, y, w + 0.022f * S, INK, 1, 0);
            pzk_ball(o, size, size, x, y, w, LEAF[ring], 1, 0.35f);
            if (ring == 3) continue;
            float x1 = x + 0.8f * w * dx, y1 = y + 0.8f * w * dy;
            pzk_stroke(o, size, size, x - 0.3f * w * dx, y - 0.3f * w * dy, x1, y1, 0.012f * S, RIB, 0.85f);
            for (int e = -1; e <= 1; e += 2)
                pzk_stroke(o, size, size, x + 0.2f * w * dx, y + 0.2f * w * dy, x + 0.6f * w * dx - 0.45f * e * w * dy,
                           y + 0.6f * w * dy + 0.45f * e * w * dx, 0.008f * S, RIB, 0.7f);
        }
    }
    static const float BITE[3][3] = {{0.86f, 0.26f, 0.30f}, {0.20f, 0.20f, 0.33f}, {0.72f, 0.80f, 0.36f}};
    for (int y = 0; bites && y < size; y++)
        for (int x = 0; x < size; x++)
            for (int b = 0; b < bites && b < 3; b++) {
                float dx = x + 0.5f - BITE[b][0] * S, dy = y + 0.5f - BITE[b][1] * S, d = hypotf(dx, dy);
                d -= (BITE[b][2] + 0.018f * sinf(9 * atan2f(dy, dx))) * S;   /* the teeth */
                uint8_t *p = o + 4 * (y * size + x);
                p[3] = (uint8_t)(p[3] * clampf(d + 0.5f, 0, 1));
            }
}

/* ---- the sounds -------------------------------------------------------------------------------------------------- */
#define RATE 44100
static float *clip[CJ_SNDS];
static int len[CJ_SNDS];

/* a string plucked (Karplus and Strong's): f its pitch, damp how long it rings */
static void pluck(float *c, int n, int at, float f, float damp, float vol, uint32_t r)
{
    static float ring[1024];
    int period = (int)(RATE / f);
    if (period > 1024) period = 1024;
    float low = 0;
    for (int i = 0; i < period; i++) {
        r = r * 1664525u + 1013904223u;
        low += 0.45f * ((r >> 16) / 32768.0f - 1 - low);
        ring[i] = low;
    }
    for (int i = 0; at + i < n; i++) {
        int k = i % period;
        c[at + i] += vol * ring[k];
        ring[k] = damp * 0.5f * (ring[k] + ring[(k + 1) % period]);
    }
}

static void synth(int s)
{
    static const float SECONDS[CJ_SNDS] = {0.55f, 0.16f, 0.42f, 0.7f, 0.62f, 0.22f};
    int n = (int)(SECONDS[s] * RATE);
    float *c = calloc((size_t)n, sizeof(float)), low = 0, last = 0, ph = 0, b1 = 0, b2 = 0, d1 = 0, d2 = 0;
    if (!c) return;
    uint32_t r = 77u + (uint32_t)s;
    if (s == CJ_SND_SNIP) pluck(c, n, (int)(0.07f * RATE), 92, 0.985f, 1.1f, 5);   /* the rope lets go */
    if (s == CJ_SND_PLUCK) pluck(c, n, 0, 147, 0.992f, 1.0f, 9);
    for (int i = 0; i < n; i++) {
        float t = i / (float)RATE, u = i / (float)n, v = 0;
        r = r * 1664525u + 1013904223u;
        float w = (r >> 16) / 32768.0f - 1;
        if (s == CJ_SND_SNIP) {                 /* the two blades sliding, then meeting */
            float hi = w - last, t2 = t - 0.065f;
            last = w;
            v = 0.16f * hi * clampf(t * 60, 0, 1) * (t < 0.065f ? 0.35f + 6 * t : 0);
            if (t2 >= 0)
                v += 0.34f * hi * expf(-55 * t2) + 0.30f * (sinf(2 * ART_PI * 3150 * t2) + 0.6f * sinf(2 * ART_PI * 4730 * t2)) * expf(-34 * t2);
        } else if (s == CJ_SND_KNOCK) {         /* a plank on its rope */
            low += 0.4f * (w - low);
            v = 0.55f * sinf(2 * ART_PI * (430 - 500 * t) * t) * expf(-42 * t) + 0.28f * sinf(2 * ART_PI * 1040 * t) * expf(-70 * t) +
                0.4f * low * expf(-160 * t);
        } else if (s == CJ_SND_TIE) {           /* fibres creaking as it is drawn tight */
            float rate = 70 + 150 * u;
            ph += rate / RATE;
            if (ph >= 1) { ph -= 1; last = 0.6f + 0.4f * w; }
            low += 0.22f * (w - low);
            v = (0.55f * last * expf(-9 * ph) * sinf(2 * ART_PI * 900 * ph / rate) + 0.25f * low) * sinf(ART_PI * u) * 0.7f;
        } else if (s == CJ_SND_MUNCH) {         /* crisp leaves between teeth: a crackle, twice */
            float at = t < 0.10f ? t : t - 0.10f;
            low += 0.5f * (w - low);
            if ((i & 63) == 0) last = (r >> 20 & 7) < 3 ? 1 : 0.15f;
            v = (0.75f * (w - low) + 0.3f * low) * last * clampf(at * 400, 0, 1) * expf(-30 * at) * (t < 0.10f ? 1 : 0.7f);
        } else if (s == CJ_SND_BLEAT) {         /* a buzz in the throat, trembling, through two formants */
            float f = 330 - 60 * u + 14 * sinf(2 * ART_PI * 8.5f * t);
            ph += f / RATE;
            ph -= floorf(ph);
            float x = (2 * ph - 1) * (0.66f + 0.34f * sinf(2 * ART_PI * 8.5f * t)) + 0.08f * w;
            float fa = 700 + 260 * clampf(u * 5, 0, 1), fb = 1750;
            b1 += 2 * sinf(ART_PI * fa / RATE) * (x - b1 * 0.16f - b2);
            b2 += 2 * sinf(ART_PI * fa / RATE) * b1;
            d1 += 2 * sinf(ART_PI * fb / RATE) * (x - d1 * 0.14f - d2);
            d2 += 2 * sinf(ART_PI * fb / RATE) * d1;
            v = (0.13f * b1 + 0.09f * d1) * clampf(t * 40, 0, 1) * powf(1 - u, 0.8f);
        }
        c[i] = clampf(c[i] * 0.7f + v, -1, 1) * clampf((n - i) / 400.0f, 0, 1);
    }
    clip[s] = c;
    len[s] = n;
}

void cj_sound(int s, float volume, float pitch, int delay_ms)
{
    if (!clip[s]) synth(s);
    if (clip[s]) snd_play_own(clip[s], len[s], volume, pitch, delay_ms);
}
