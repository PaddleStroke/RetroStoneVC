/*
 * River Bend's pictures, painted by code: the meadow, the river tiles (lighter turf, two dry beds of gravel, a wooden
 * flume where they cross), the water, the springs, the mills seen from above (a wheel of paddles that the river turns,
 * a red hipped roof or a round one of slate); and its sounds, synthesised: water running, a wheel's knock, a splash,
 * hammer blows.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/pzkit.h"
#include "games/riverbend_art.h"
#include "shell.h"

const uint8_t RIV_INK[2][3] = {{208, 44, 36}, {40, 48, 92}};
const uint8_t RIV_BLUE[3] = {34, 128, 206}, RIV_FOAM[3] = {236, 250, 255};
static const uint8_t DEEP[3] = {18, 88, 164}, SHADE[3] = {26, 34, 16};

/* ---- the ground -------------------------------------------------------------------------------------------------- */
static void put(uint8_t *p, const uint8_t rgb[3], float k)
{
    for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(rgb[i] * k, 0, 255);
    p[3] = 255;
}

/* grass: short blades in clumps, leaning; about 1 */
static float grass(int x, int y)
{
    float k = 1 + 0.07f * art_noise(x, y) + 0.08f * art_noise(x / 2 + 31, (y + x / 3) / 4);
    return k + 0.05f * art_noise(x / 9 + 5, y / 9 + 17);
}

void riv_paint_meadow(uint8_t *o, int W, int H, float x0, float y0, float c, int n)
{
    static const uint8_t FIELD[3] = {92, 122, 62};
    for (int y = (int)fmaxf(0, y0); y < H && y < y0 + n * c; y++)
        for (int x = (int)fmaxf(0, x0); x < W && x < x0 + n * c; x++) {
            float gx = (x + 0.5f - x0) / c, gy = (y + 0.5f - y0) / c;
            int cx = (int)gx, cy = (int)gy;
            float fx = gx - cx, fy = gy - cy, d = fminf(fminf(fx, 1 - fx), fminf(fy, 1 - fy)) * c;
            float k = grass(x, y) * ((cx + cy) & 1 ? 1.045f : 0.965f);
            k -= 0.17f * clampf(fmaxf(0.7f, 0.014f * c) - d + 0.5f, 0, 1);
            put(o + 4 * ((size_t)y * W + x), FIELD, k);
        }
    for (int i = 0; i < n * n * 3; i++) {       /* a few wild flowers */
        static const uint8_t PETAL[3][3] = {{250, 244, 220}, {244, 206, 80}, {226, 150, 190}};
        float x = x0 + c * n * art_hash(i, 3), y = y0 + c * n * art_hash(i, 8), r = fmaxf(0.8f, 0.02f * c);
        if (x < x0 + 2 * r || y < y0 + 2 * r || x > x0 + n * c - 2 * r || y > y0 + n * c - 2 * r) continue;
        pzk_ball(o, W, H, x, y, r, PETAL[i % 3], 0.75f, 0);
    }
}

/* how far a point of the unit square is from the middle of a tile's bed */
static float bed_dist(int tile, int bed, float u, float v)
{
    if (tile == RIV_X) return fabsf((bed ? v : u) - 0.5f);
    float cx = (tile == RIV_NE) != bed ? 1 : 0, cy = bed ? 1 : 0;
    return fabsf(hypotf(u - cx, v - cy) - 0.5f);
}

#define EACH_PIXEL(u, v) \
    for (int y = (int)fmaxf(0, floorf(y0)); y < H && y < y0 + c; y++) \
        for (int x = (int)fmaxf(0, floorf(x0)); x < W && x < x0 + c; x++) \
            for (float u = (x + 0.5f - x0) / c, v = (y + 0.5f - y0) / c, once = 1; once > 0 && u > 0 && v > 0; once = 0)

void riv_paint_tile(uint8_t *o, int W, int H, float x0, float y0, float c, int tile)
{
    static const uint8_t TURF[3] = {140, 186, 84}, GRAVEL[3] = {214, 184, 132}, BANK[3] = {112, 84, 48};
    float line = fmaxf(1, 0.024f * c) / c;
    EACH_PIXEL(u, v) {
        uint8_t *p = o + 4 * ((size_t)y * W + x);
        float d = fminf(bed_dist(tile, 0, u, v), tile == RIV_X ? 1 : bed_dist(tile, 1, u, v));
        float edge = fminf(fminf(u, 1 - u), fminf(v, 1 - v)), k = grass(x, y);
        if (edge < 0.035f) k += fminf(u, v) < fminf(1 - u, 1 - v) ? 0.09f : -0.13f;   /* the tile's rim */
        put(p, TURF, k - 0.1f * clampf(1 - (d - RIV_BED_R) / 0.06f, 0, 1));
        pzk_over(p, BANK, clampf((RIV_BED_R + line - d) * c + 0.5f, 0, 1));
        float in = clampf((RIV_BED_R - d) * c + 0.5f, 0, 1);
        if (in > 0) {                           /* gravel, lower in its middle, pebbles */
            float g = 0.86f + 0.22f * d / RIV_BED_R + 0.12f * art_noise(x, y) + 0.1f * art_noise(x / 2 + 3, y / 2 + 9);
            uint8_t rgb[3];
            for (int i = 0; i < 3; i++) rgb[i] = (uint8_t)clampf(GRAVEL[i] * g, 0, 255);
            pzk_over(p, rgb, in);
        }
    }
    for (int i = 0; i < 14; i++) {
        static const uint8_t STONE[3] = {166, 152, 132};
        float u = 0.06f + 0.88f * art_hash(i, 40 + tile), v = 0.06f + 0.88f * art_hash(i, 60 + tile);
        float d = fminf(bed_dist(tile, 0, u, v), tile == RIV_X ? 1 : bed_dist(tile, 1, u, v));
        if (d > RIV_BED_R - 0.035f) continue;
        pzk_ball(o, W, H, x0 + u * c, y0 + v * c, 0.024f * c, STONE, 0.9f, 0.5f);
    }
}

void riv_paint_flume(uint8_t *o, int W, int H, float x0, float y0, float c)
{
    static const uint8_t WOOD[3] = {150, 100, 56}, RAIL[3] = {104, 64, 32}, FLOOR[3] = {186, 140, 88};
    const float R = 0.185f, IN = 0.125f;
    EACH_PIXEL(u, v) {
        uint8_t *p = o + 4 * ((size_t)y * W + x);
        float d = v - 0.5f, a = fabsf(d);
        pzk_over(p, SHADE, 0.42f * clampf(1 - (d - R) / 0.075f, 0, 1) * (d > 0) * clampf((a - R) * c + 0.5f, 0, 1));
        if (a > R + 1 / c) continue;
        float seam = fmodf(u * 4 + 0.5f, 1);
        float k = 1 + 0.09f * art_noise(x / 5, y) + (fabsf(seam - 0.5f) * c < 3.2f ? -0.14f : 0);
        const uint8_t *rgb = a > R - 0.03f ? RAIL : a > IN ? WOOD : FLOOR;
        if (a <= IN) k *= d < 0 ? 0.80f + 0.9f * (d + IN) : 0.92f;   /* the far wall's shadow on its floor */
        if (a > IN && a <= R - 0.03f) k *= d < 0 ? 1.18f : 0.96f;
        uint8_t q[3];
        for (int i = 0; i < 3; i++) q[i] = (uint8_t)clampf(rgb[i] * k, 0, 255);
        pzk_over(p, q, clampf((R - a) * c + 0.5f, 0, 1));
    }
}

void riv_paint_water(uint8_t *o, int W, int H, float x0, float y0, float c, int tile, int bed)
{
    int over = tile == RIV_X && bed;            /* in the flume */
    float R = over ? RIV_FLUME_R : RIV_WATER_R;
    EACH_PIXEL(u, v) {
        if (tile == RIV_X && !bed && fabsf(v - 0.5f) < 0.185f) continue;   /* under it */
        float d = bed_dist(tile, bed, u, v);
        if (d > R + 1.5f / c) continue;
        float t = clampf(d / R, 0, 1);
        uint8_t rgb[3];
        for (int i = 0; i < 3; i++)
            rgb[i] = (uint8_t)clampf((RIV_BLUE[i] + 26 * (1 - t) + (DEEP[i] - RIV_BLUE[i]) * t * t) *
                                         (1 + 0.05f * art_noise(x / 2, y / 2)), 0, 255);
        uint8_t *p = o + 4 * ((size_t)y * W + x);
        pzk_over(p, rgb, clampf((R - d) * c + 0.5f, 0, 1));
        float foam = fmaxf(0.9f, 0.022f * c) / c;
        pzk_over(p, RIV_FOAM, 0.62f * clampf((foam - fabsf(d - R + 0.6f * foam)) * c + 0.4f, 0, 1));
    }
}

void riv_paint_spring(uint8_t *o, int W, int H, float x, float y, float r)
{
    static const uint8_t ROCK[3] = {172, 168, 160}, DARK[3] = {58, 52, 48};
    pzk_ball(o, W, H, x + 0.05f * r, y + 0.1f * r, 1.24f * r, DARK, 0.45f, 0);
    for (int i = 0; i < 11; i++) {
        float a = 2 * ART_PI * (i + 0.3f * art_hash(i, 2)) / 11, q = r * (0.27f + 0.07f * art_hash(i, 7));
        pzk_ball(o, W, H, x + 0.93f * r * cosf(a), y + 0.93f * r * sinf(a), q + fmaxf(0.7f, 0.05f * r), DARK, 1, 0);
    }
    for (int i = 0; i < 11; i++) {
        float a = 2 * ART_PI * (i + 0.3f * art_hash(i, 2)) / 11, q = r * (0.27f + 0.07f * art_hash(i, 7));
        pzk_ball(o, W, H, x + 0.93f * r * cosf(a), y + 0.93f * r * sinf(a), q, ROCK, 1, 0.55f);
    }
    pzk_ball(o, W, H, x, y, 0.76f * r, DEEP, 1, 0);
    pzk_ball(o, W, H, x, y, 0.66f * r, RIV_BLUE, 1, 0.35f);
    pzk_ball(o, W, H, x - 0.16f * r, y - 0.2f * r, 0.2f * r, RIV_FOAM, 0.85f, 0);
}

/* ---- the mills --------------------------------------------------------------------------------------------------- */
void riv_paint_wheel(int size, uint8_t *o)
{
    static const uint8_t WOOD[3] = {176, 122, 70}, INK[3] = {66, 40, 22}, HUB[3] = {206, 196, 178};
    memset(o, 0, (size_t)size * size * 4);
    const int PADDLES = 10;
    art_fig *f = art_fig_new();
    for (int i = 0; i < PADDLES; i++) {
        float a = 2 * ART_PI * i / PADDLES, s = sinf(a), q = cosf(a);
        art_band(f, ART_PART, 0.5f + 0.3f * q, 0.5f + 0.3f * s, 0.5f + 0.475f * q, 0.5f + 0.475f * s, 0.085f);
    }
    art_fig_paint(o, size, f, WOOD, INK, 0.03f, 0.25f);
    float m = size / 2.0f;
    pzk_ball(o, size, size, m, m, 0.4f * size, INK, 1, 0);
    pzk_ball(o, size, size, m, m, 0.37f * size, WOOD, 1, 0);
    pzk_ball(o, size, size, m, m, 0.33f * size, INK, 0.8f, 0);
    pzk_ball(o, size, size, m, m, 0.31f * size, HUB, 1, 0.2f);
}

void riv_paint_roof(int player, int size, uint8_t *o)
{
    const uint8_t *rgb = RIV_INK[player & 1];
    static const uint8_t DARK[2][3] = {{92, 14, 14}, {12, 14, 34}}, CREAM[3] = {255, 246, 222};
    memset(o, 0, (size_t)size * size * 4);
    float m = size / 2.0f, R = 0.31f * size, line = fmaxf(1, 0.03f * size);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float dx = x + 0.5f - m, dy = y + 0.5f - m, d, k = 1, rib;
            uint8_t *p = o + 4 * ((size_t)y * size + x), c[3];
            if (player & 1) {                   /* round, of slate: eight panes, two rings of tiles */
                float r = hypotf(dx, dy), a = atan2f(dy, dx);
                d = R * 1.04f - r;
                float pane = fmodf(a / (ART_PI / 4) + 8, 1);
                k = 1.18f - 0.55f * cosf(a - ART_PI / 4);
                rib = fmaxf(fminf(pane, 1 - pane) * (ART_PI / 4) * r, 0);
                rib = fminf(rib, fabsf(r - 0.62f * R));
            } else {                            /* square, hipped: four faces, their courses */
                float ax = fabsf(dx), ay = fabsf(dy), s = 0.95f * R, e = fmaxf(ax, ay);
                d = s - e;
                k = ax > ay ? (dx < 0 ? 1.12f : 0.74f) : (dy < 0 ? 1.24f : 0.86f);
                rib = fminf(fabsf(ax - ay) * 0.7f, fabsf(e - 0.55f * s));
            }
            float cov = clampf(d + line + 0.5f, 0, 1);
            if (cov <= 0) continue;
            pzk_over(p, DARK[player & 1], cov);
            k -= 0.24f * clampf(0.35f * line - rib + 0.6f, 0, 1);
            for (int i = 0; i < 3; i++) c[i] = (uint8_t)clampf(rgb[i] * k + (player & 1 ? 16 : 0), 0, 255);
            pzk_over(p, c, clampf(d + 0.5f, 0, 1));
        }
    if (player & 1) {                           /* a cream ball on top; the red one: its ridges, a square chimney */
        pzk_ball(o, size, size, m, m, 0.105f * size, DARK[1], 1, 0);
        pzk_ball(o, size, size, m, m, 0.075f * size, CREAM, 1, 0.25f);
    } else {
        static const uint8_t RIDGE[3] = {255, 138, 116};
        float q = 0.95f * R, h = 0.085f * size, sq[8] = {m, m - h, m + h, m, m, m + h, m - h, m};
        for (int e = -1; e <= 1; e += 2)
            pzk_stroke(o, size, size, m - q, m - e * q, m + q, m + e * q, 0.012f * size, RIDGE, 0.9f);
        art_fig *f = art_fig_new();
        for (int i = 0; i < 8; i++) sq[i] /= size;
        art_poly(f, ART_PART, sq, 4);
        art_fig_paint(o, size, f, CREAM, DARK[0], 0.03f, 0.1f);
    }
}

void riv_paint_mill(int player, int size, uint8_t *o)
{
    uint8_t *roof = malloc((size_t)size * size * 4);
    riv_paint_wheel(size, o);
    if (roof) {
        riv_paint_roof(player, size, roof);
        art_blend(o, size, size, roof, size, size, 0, 0);
    }
    free(roof);
}

/* ---- the way ----------------------------------------------------------------------------------------------------- */
void riv_along(int in, int out, float f, float *u, float *v)
{
    static const float MU[4] = {0.5f, 1, 0.5f, 0}, MV[4] = {0, 0.5f, 1, 0.5f};
    if ((in ^ out) == 2) {                      /* straight across */
        *u = MU[in] + (MU[out] - MU[in]) * f;
        *v = MV[in] + (MV[out] - MV[in]) * f;
        return;
    }
    float cx = in == RIV_E || out == RIV_E ? 1 : 0, cy = in == RIV_S || out == RIV_S ? 1 : 0;
    float a = f * ART_PI / 2, p = cosf(a), q = sinf(a);   /* a quarter round the corner */
    *u = cx + (MU[in] - cx) * p + (MU[out] - cx) * q;
    *v = cy + (MV[in] - cy) * p + (MV[out] - cy) * q;
}

/* ---- the sounds -------------------------------------------------------------------------------------------------- */
#define RATE 44100
static float *clip[RIV_SNDS];
static int len[RIV_SNDS];

static void synth(int s)
{
    static const float SECONDS[RIV_SNDS] = {0.5f, 0.28f, 0.8f, 0.42f};
    int n = (int)(SECONDS[s] * RATE);
    float *c = malloc(sizeof(float) * (size_t)n), low = 0, low2 = 0;
    if (!c) return;
    uint32_t r = 91u + (uint32_t)s;
    for (int i = 0; i < n; i++) {
        float t = i / (float)RATE, u = i / (float)n, v = 0;
        r = r * 1664525u + 1013904223u;
        float w = (r >> 16) / 32768.0f - 1;
        if (s == RIV_SND_WATER) {               /* a stream: soft hiss, bubbles going up in it */
            low += 0.16f * (w - low);
            low2 += 0.16f * (low - low2);
            float env = sinf(ART_PI * powf(u, 0.7f)), bub = 0;
            for (int b = 0; b < 5; b++) {
                float q = t - 0.075f * b - 0.03f * art_hash(b, 1);
                if (q > 0) bub += sinf(2 * ART_PI * (420 + 170 * art_hash(b, 2) + 2600 * q) * q) * expf(-42 * q);
            }
            v = env * (0.55f * low2 + 0.2f * low) + 0.17f * bub * (1 - u);
        } else if (s == RIV_SND_WHEEL) {        /* a wooden knock with a warm ring */
            v = 0.5f * sinf(2 * ART_PI * 523.3f * t) * expf(-19 * t) +
                0.3f * sinf(2 * ART_PI * 1318 * t) * expf(-34 * t) +
                0.4f * w * expf(-240 * t);
        } else if (s == RIV_SND_SPLASH) {       /* the river gone: a wash falling away */
            low += (0.05f + 0.25f * (1 - u)) * (w - low);
            v = 1.0f * low * powf(1 - u, 1.6f) * clampf(u * 14, 0, 1) +
                0.25f * sinf(2 * ART_PI * (330 - 190 * u) * t) * expf(-7 * t);
        } else                                  /* two blows of a hammer */
            for (int b = 0; b < 2; b++) {
                float q = t - 0.17f * b;
                if (q > 0) v += expf(-24 * q) *
                                (0.5f * sinf(2 * ART_PI * (240 - 300 * q) * q) + 0.35f * w * expf(-70 * q));
            }
        c[i] = clampf(v, -1, 1) * clampf((n - i) / 300.0f, 0, 1);
    }
    clip[s] = c;
    len[s] = n;
}

void riv_sound(int s, float volume, float pitch, int delay_ms)
{
    if (!clip[s]) synth(s);
    if (clip[s]) snd_play_own(clip[s], len[s], volume, pitch, delay_ms);
}
