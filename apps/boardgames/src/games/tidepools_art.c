/*
 * Ebb and Claw's pictures, painted by code: the beach in terraces (each height its own sand, the rocks slabs of
 * stone), the sea over it at each level with its foam, the pools in their ring of pebbles with their pearls, the
 * crabs, the tide table; and its sounds, synthesised: a wave coming in, one drawing back, a pearl, a splash.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/pzkit.h"
#include "games/tidepools_art.h"
#include "shell.h"

const uint8_t TIDE_INK[2][3] = {{236, 84, 48}, {108, 62, 176}};
const uint8_t TIDE_BLUE[3] = {22, 96, 168};
const uint8_t TIDE_SAND[TIDE_HIGH + 1][3] = {{0}, {158, 112, 72}, {204, 158, 98}, {238, 206, 142}, {252, 236, 196}};
static const uint8_t STONE[3] = {158, 154, 148}, FOAM[3] = {250, 254, 255}, WHITE[3] = {255, 255, 255};

/* ---- the beach --------------------------------------------------------------------------------------------------- */
static int cell_at(float gx, float gy)          /* the square under a point (in squares from a7's corner), clamped */
{
    int x = (int)floorf(gx), y = (int)floorf(gy);
    x = x < 0 ? 0 : x >= TIDE_N ? TIDE_N - 1 : x;
    y = y < 0 ? 0 : y >= TIDE_N ? TIDE_N - 1 : y;
    return TIDE_AT(x, TIDE_N - 1 - y);
}

/* the terraces' edges waver a little: where a point of the picture really is */
static void waver(float *gx, float *gy)
{
    float x = *gx, y = *gy;
    *gx += 0.028f * sinf(5.1f * y + 1.3f) + 0.016f * sinf(12.7f * y + 2.1f * x);
    *gy += 0.028f * sinf(4.7f * x + 0.4f) + 0.016f * sinf(11.9f * x + 2.6f * y);
}

static int rock(const tide_beach *b, int c) { return b->h[c] == TIDE_HIGH && TIDE_Y(c) > 0 && TIDE_Y(c) < TIDE_N - 1; }

void tide_paint_beach(const tide_sheet *s, const tide_beach *b)
{
    float c = s->c;
    for (int y = 0; y < s->H; y++)
        for (int x = 0; x < s->W; x++) {
            float gx = (x + 0.5f - s->x0) / c, gy = (y + 0.5f - s->y0) / c;
            if (gx < 0 || gy < 0 || gx >= TIDE_N || gy >= TIDE_N) continue;
            float rx = gx, ry = gy;             /* the ruled squares: straight */
            waver(&gx, &gy);
            int at = cell_at(gx, gy), h = b->h[at];
            float k = 1 + 0.07f * art_noise(x, y) + 0.05f * art_noise(x / 3 + 11, y / 3 + 5);
            float e = 0.055f;                   /* the light from the top left: a step down lies in the shade */
            int up = b->h[cell_at(gx - e, gy - e)], down = b->h[cell_at(gx + e, gy + e)];
            int far = b->h[cell_at(gx - 2.2f * e, gy - 2.2f * e)];
            if (up > h) k -= 0.17f + 0.05f * (up - h);
            else if (far > h) k -= 0.09f;
            if (up < h) k += 0.07f;
            if (down < h) k -= 0.05f;
            if (h <= 2) k += 0.03f * sinf(19 * gy + 2.5f * sinf(3.1f * gx) + 1.7f * h);   /* the sea's ripples */
            uint8_t *p = s->o + 4 * ((size_t)y * s->W + x);
            const uint8_t *rgb = TIDE_SAND[h];
            if (rock(b, at)) {                  /* a slab of stone, cracked */
                float fx = gx - floorf(gx), fy = gy - floorf(gy);
                float d = fminf(fminf(fx, 1 - fx), fminf(fy, 1 - fy));
                rgb = STONE;
                k += 0.16f * (0.9f - fx - fy) * 0.6f + 0.1f * art_noise(x / 2, y / 2);
                if (d < 0.05f) k -= 0.12f;
                if (fabsf(fy - 0.62f - 0.12f * sinf(7 * fx + at)) < 0.012f && fx > 0.2f && fx < 0.75f) k -= 0.2f;
            } else if (h == TIDE_HIGH && art_hash(x / 2 + 7 * y, y) > 0.994f) k -= 0.16f;   /* bits of shell */
            float g = fminf(fabsf(rx - roundf(rx)), fabsf(ry - roundf(ry))) * c;   /* the squares, ruled faintly */
            k -= 0.13f * clampf(fmaxf(0.8f, 0.012f * c) - g + 0.5f, 0, 1);
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(rgb[i] * k, 0, 255);
            p[3] = 255;
        }
}

void tide_paint_water(const tide_sheet *s, const tide_beach *b, int level)
{
    static const uint8_t SHOAL[3] = {74, 178, 200}, DEEP[3] = {22, 92, 150};
    float c = s->c;
    for (int y = 0; y < s->H; y++)
        for (int x = 0; x < s->W; x++) {
            float gx = (x + 0.5f - s->x0) / c, gy = (y + 0.5f - s->y0) / c;
            if (gx < 0 || gy < 0 || gx >= TIDE_N || gy >= TIDE_N) continue;
            waver(&gx, &gy);
            int at = cell_at(gx, gy), h = b->h[at];
            if (h > level) continue;
            int cx = (int)floorf(clampf(gx, 0, TIDE_N - 0.01f)), cy = (int)floorf(clampf(gy, 0, TIDE_N - 0.01f));
            float d = 1;                        /* how far the nearest dry square is */
            for (int j = -1; j <= 1; j++)
                for (int i = -1; i <= 1; i++) {
                    int nx = cx + i, ny = cy + j;
                    if (nx < 0 || ny < 0 || nx >= TIDE_N || ny >= TIDE_N) continue;
                    if (b->h[TIDE_AT(nx, TIDE_N - 1 - ny)] <= level) continue;
                    float dx = fmaxf(fmaxf(nx - gx, gx - nx - 1), 0), dy = fmaxf(fmaxf(ny - gy, gy - ny - 1), 0);
                    d = fminf(d, hypotf(dx, dy));
                }
            float deep = clampf((level - h) / 2.0f * 0.75f + 0.35f * clampf(d / 0.6f, 0, 1), 0, 1);
            uint8_t rgb[3];
            for (int i = 0; i < 3; i++) rgb[i] = (uint8_t)(SHOAL[i] + (DEEP[i] - SHOAL[i]) * deep);
            uint8_t *p = s->o + 4 * ((size_t)y * s->W + x);
            pzk_over(p, rgb, 0.7f + 0.1f * deep);
            float w = sinf(7.3f * gx + 2.2f * sinf(3.7f * gy)) + sinf(6.1f * gy + 2.4f * sinf(4.3f * gx + 1));
            pzk_over(p, WHITE, 0.17f * clampf(1 - fabsf(w) * 5, 0, 1));   /* the light's net on the water */
            float n = 0.022f * sinf(23 * gx + 5 * gy) + 0.018f * sinf(27 * gy - 7 * gx);   /* foam along the sand */
            pzk_over(p, FOAM, 0.95f * clampf((0.075f + n - d) * c * 0.6f + 0.5f, 0, 1));
            pzk_over(p, FOAM, 0.4f * clampf((0.016f - fabsf(d - 0.17f - n)) * c * 0.8f + 0.5f, 0, 1));
        }
}

/* ---- the pools, the pearls --------------------------------------------------------------------------------------- */
static void pearl_at(uint8_t *o, int size, float x, float y, float r)
{
    static const uint8_t PEARL[3] = {244, 238, 240}, RIM[3] = {104, 92, 116};
    pzk_ball(o, size, size, x, y, r + fmaxf(0.7f, 0.14f * r), RIM, 0.85f, 0);
    pzk_ball(o, size, size, x, y, r, PEARL, 1, 0.22f);
    pzk_ball(o, size, size, x - 0.32f * r, y - 0.36f * r, 0.26f * r, WHITE, 0.95f, 0);
}

void tide_paint_pearl(int size, uint8_t *o)
{
    memset(o, 0, (size_t)size * size * 4);
    pearl_at(o, size, size / 2.0f, size / 2.0f, 0.4f * size);
}

void tide_paint_pool(int size, int pearls, int owner, uint8_t *o)
{
    static const uint8_t SHADE[3] = {60, 42, 30}, PEBBLE[3] = {176, 168, 156}, EDGE[3] = {24, 104, 122},
                         POOL[3] = {64, 190, 196};
    float m = size / 2.0f, big = pearls > 2 ? 1 : 0.9f, R = 0.36f * size * big, r = 0.105f * size * big;
    memset(o, 0, (size_t)size * size * 4);
    pzk_ball(o, size, size, m + 0.015f * size, m + 0.03f * size, R + r + 0.02f * size, SHADE, 0.35f, 0);
    const uint8_t *ring = owner ? TIDE_INK[owner - 1] : PEBBLE;
    uint8_t dark[3];
    for (int i = 0; i < 3; i++) dark[i] = (uint8_t)(ring[i] * 0.5f);
    pzk_ball(o, size, size, m, m, R + 0.6f * r, dark, 1, 0);
    int n = pearls > 2 ? 14 : 12;               /* the pebbles round it, in the colour of the player who holds it */
    for (int i = 0; i < n; i++) {
        float a = 2 * ART_PI * (i + 0.25f * art_hash(i, pearls)) / n, q = r * (0.92f + 0.22f * art_hash(i, 5));
        float x = m + R * cosf(a), y = m + R * sinf(a);
        pzk_ball(o, size, size, x, y, q + fmaxf(0.6f, 0.012f * size), dark, 1, 0);
        pzk_ball(o, size, size, x, y, q, ring, 1, 0.5f);
    }
    pzk_ball(o, size, size, m, m, R - 0.55f * r, EDGE, 1, 0);
    pzk_ball(o, size, size, m, m + 0.02f * size, R - 0.95f * r, POOL, 1, 0.3f);
    float p = (pearls > 2 ? 0.092f : pearls > 1 ? 0.088f : 0.098f) * size, g = 1.14f * p;
    if (pearls == 1) pearl_at(o, size, m, m, p);
    else if (pearls == 2) {
        pearl_at(o, size, m - g, m, p);
        pearl_at(o, size, m + g, m, p);
    } else {
        pearl_at(o, size, m, m - 1.1f * g, p);
        pearl_at(o, size, m - g, m + 0.65f * g, p);
        pearl_at(o, size, m + g, m + 0.65f * g, p);
    }
}

/* ---- the crabs --------------------------------------------------------------------------------------------------- */
void tide_paint_crab(int player, int size, uint8_t *o)
{
    const uint8_t *rgb = TIDE_INK[player & 1];
    uint8_t ink[3], pale[3], limb[3];
    for (int i = 0; i < 3; i++) {
        ink[i] = (uint8_t)(rgb[i] * 0.33f);
        pale[i] = (uint8_t)(rgb[i] + (255 - rgb[i]) * 0.55f);
        limb[i] = (uint8_t)(rgb[i] * 0.88f);
    }
    memset(o, 0, (size_t)size * size * 4);
    art_fig *f = art_fig_new();
    for (int e = -1; e <= 1; e += 2) {          /* three legs a side, bent, then the arms */
        for (int i = 0; i < 3; i++) {
            float y = 0.56f + 0.085f * i, kx = 0.5f + e * (0.40f - 0.03f * i), ky = y - 0.03f + 0.045f * i;
            art_band(f, ART_PART, 0.5f + e * 0.2f, y, kx, ky, 0.055f);
            art_band(f, ART_PART, kx, ky - 0.01f, 0.5f + e * (0.455f - 0.055f * i), ky + 0.115f, 0.045f);
        }
        art_band(f, ART_PART, 0.5f + e * 0.22f, 0.47f, 0.5f + e * 0.36f, 0.33f, 0.075f);
    }
    art_fig_paint(o, size, f, limb, ink, 0.022f, 0.3f);
    f = art_fig_new();
    for (int e = -1; e <= 1; e += 2) {          /* the claws, open */
        float x = 0.5f + e * 0.355f;
        float claw[] = {x - e * 0.075f, 0.33f, x - e * 0.115f, 0.22f, x - e * 0.07f, 0.09f, x - e * 0.015f, 0.035f,
                        x - e * 0.02f, 0.15f, x + e * 0.01f, 0.185f, x + e * 0.05f, 0.05f, x + e * 0.11f, 0.13f,
                        x + e * 0.115f, 0.24f, x + e * 0.06f, 0.335f};
        art_poly(f, ART_PART, claw, 10);
    }
    art_fig_paint(o, size, f, rgb, ink, 0.024f, 0.55f);
    f = art_fig_new();                          /* the shell */
    static const float SHELL[] = {0.5f, 0.375f, 0.62f, 0.385f, 0.725f, 0.43f, 0.775f, 0.51f, 0.765f, 0.61f, 0.70f, 0.71f,
                                  0.60f, 0.775f, 0.5f, 0.79f, 0.40f, 0.775f, 0.30f, 0.71f, 0.235f, 0.61f, 0.225f, 0.51f,
                                  0.275f, 0.43f, 0.38f, 0.385f};
    art_poly(f, ART_PART, SHELL, (int)(sizeof SHELL / sizeof SHELL[0] / 2));
    art_fig_paint(o, size, f, rgb, ink, 0.026f, 0.75f);
    f = art_fig_new();
    if (player & 1) {                           /* violet: two stripes; coral: three spots (told apart without colours) */
        art_band(f, ART_PART, 0.34f, 0.60f, 0.66f, 0.60f, 0.045f);
        art_band(f, ART_PART, 0.39f, 0.695f, 0.61f, 0.695f, 0.04f);
    } else {
        art_ellipse(f, ART_PART, 0.375f, 0.62f, 0.045f, 0.04f);
        art_ellipse(f, ART_PART, 0.625f, 0.62f, 0.045f, 0.04f);
        art_ellipse(f, ART_PART, 0.5f, 0.69f, 0.05f, 0.042f);
    }
    art_fig_paint(o, size, f, pale, NULL, 0, 0);
    static const uint8_t EYE[3] = {30, 20, 30};
    for (int e = -1; e <= 1; e += 2) {          /* the eyes, big, looking up */
        float x = (0.5f + e * 0.105f) * size, y = 0.405f * size;
        pzk_ball(o, size, size, x, y, 0.078f * size, ink, 1, 0);
        pzk_ball(o, size, size, x, y, 0.06f * size, WHITE, 1, 0);
        pzk_ball(o, size, size, x, y - 0.014f * size, 0.034f * size, EYE, 1, 0);
        pzk_ball(o, size, size, x - 0.012f * size, y - 0.028f * size, 0.012f * size, WHITE, 1, 0);
    }
}

/* ---- the tide table ---------------------------------------------------------------------------------------------- */
#define ROOM 0.17f                              /* over the highest band: the row of dots (whose move) */
static float level_y(float level) { return (1 - ROOM) * (level + 0.45f) / 4.45f; }   /* from the bottom, 0..1 */

static float level_near(const tide_beach *b, float i)   /* the water between two columns: from one to the next */
{
    int k = (int)floorf(i);
    if (k < 0) return b->tide[0];
    if (k >= b->turns) return b->tide[b->turns];
    float t = clampf((i - k - 0.22f) / 0.56f, 0, 1);
    return b->tide[k] + (b->tide[k + 1] - b->tide[k]) * t * t * (3 - 2 * t);
}

void tide_chart_at(int w, int h, const tide_beach *b, int i, float *x, float *y)
{
    int lie = w >= h;
    float along = (i + 0.5f) / (b->turns + 1), up = level_y(b->tide[i]);
    *x = lie ? w * along : w * up;
    *y = lie ? h * (1 - up) : h * along;
}

void tide_paint_chart(uint8_t *o, int W, int H, int x0, int y0, int w, int h, const tide_beach *b)
{
    int lie = w >= h, D = lie ? h : w;
    static const uint8_t SEA[3] = {48, 140, 190}, DARK[3] = {18, 78, 134};
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            if (x + x0 >= W || y + y0 >= H) continue;
            float along = (lie ? (x + 0.5f) / w : (y + 0.5f) / h) * (b->turns + 1) - 0.5f;
            float up = lie ? 1 - (y + 0.5f) / h : (x + 0.5f) / w, k = 1 + 0.05f * art_noise(x, y);
            int band = 1;                       /* each band as high as its sand: level n covers band n */
            while (band < TIDE_HIGH && up > level_y((float)band)) band++;
            uint8_t *p = o + 4 * ((size_t)(y + y0) * W + x + x0);
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(TIDE_SAND[band][i] * k, 0, 255);
            p[3] = 255;
            float top = level_y(level_near(b, along)), d = (top - up) * D;
            uint8_t rgb[3];
            for (int i = 0; i < 3; i++) rgb[i] = (uint8_t)(DARK[i] + (SEA[i] - DARK[i]) * clampf(up / 0.7f, 0, 1));
            pzk_over(p, rgb, 0.88f * clampf(d + 0.5f, 0, 1));
            float foam = fmaxf(1.2f, 0.028f * D);
            pzk_over(p, FOAM, 0.95f * clampf(foam - fabsf(d - foam) + 0.5f, 0, 1));
        }
}

/* ---- the sounds -------------------------------------------------------------------------------------------------- */
#define RATE 44100
static float *clip[TIDE_SNDS];
static int len[TIDE_SNDS];

static void synth(int s)
{
    static const float SECONDS[TIDE_SNDS] = {1.15f, 0.9f, 0.55f, 0.4f};
    int n = (int)(SECONDS[s] * RATE);
    float *c = malloc(sizeof(float) * (size_t)n), low = 0, low2 = 0;
    if (!c) return;
    uint32_t r = 77u + (uint32_t)s;
    for (int i = 0; i < n; i++) {
        float t = i / (float)RATE, u = i / (float)n, v = 0;
        r = r * 1664525u + 1013904223u;
        float w = (r >> 16) / 32768.0f - 1;
        if (s == TIDE_SND_WAVE || s == TIDE_SND_EBB) {   /* hushed noise, swelling then dying; it brightens at its top */
            float env = s == TIDE_SND_WAVE ? powf(sinf(ART_PI * powf(u, 0.62f)), 1.6f) : powf(1 - u, 1.7f) * clampf(u * 9, 0, 1);
            float k = s == TIDE_SND_WAVE ? 0.03f + 0.22f * env : 0.2f - 0.15f * u;
            low += k * (w - low);
            low2 += k * (low - low2);
            v = (low * 0.55f + low2) * env * (s == TIDE_SND_WAVE ? 0.95f : 0.6f);
        } else if (s == TIDE_SND_PEARL)         /* a small glass bell */
            v = 0.32f * (sinf(2 * ART_PI * 1318.5f * t) * expf(-7 * t) + 0.45f * sinf(2 * ART_PI * 3322 * t) * expf(-13 * t)) *
                clampf(t * 400, 0, 1);
        else {                                  /* plop: a bubble going up, a little spray */
            float f = 260 + 900 * u * u;
            low += 0.35f * (w - low);
            v = 0.5f * sinf(2 * ART_PI * f * t) * expf(-13 * t) + 0.35f * low * expf(-9 * t);
        }
        c[i] = clampf(v, -1, 1) * clampf((n - i) / 300.0f, 0, 1);
    }
    clip[s] = c;
    len[s] = n;
}

void tide_sound(int s, float volume, float pitch, int delay_ms)
{
    if (!clip[s]) synth(s);
    if (clip[s]) snd_play_own(clip[s], len[s], volume, pitch, delay_ms);
}
