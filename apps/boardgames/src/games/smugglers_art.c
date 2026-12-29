/*
 * Smuggler's Night's pictures (smugglers_art.h), drawn by code.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/pzkit.h"
#include "games/smugglers_art.h"

const uint8_t SMA_SAIL[2][3] = {{246, 236, 210}, {214, 66, 52}};

static float ease(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
static float mix(float a, float b, float t) { return a + (b - a) * t; }

/* a smooth noise, 0..1, a hill or a hollow a unit */
static float hills(float x, float y)
{
    float fx = floorf(x), fy = floorf(y), tx = ease(x - fx), ty = ease(y - fy);
    int i = (int)fx + 500, j = (int)fy + 500;
    return mix(mix(art_hash(i, j), art_hash(i + 1, j), tx), mix(art_hash(i, j + 1), art_hash(i + 1, j + 1), tx), ty);
}

/* is (i, j) dry: a rock or land, the coast all round but the top. 1 a rock, 2 land */
static int dry(const smg_bay *b, int i, int j)
{
    if (j < 0) return 0;
    if (j >= b->h) return 2;
    if (i < 0 || i >= b->w) return j >= 2 ? 2 : 0;
    int c = j * b->w + i;
    if (b->kind[c] == SM_LIGHT) return 1;
    if (b->kind[c] != SM_LAND) return 0;
    return i == 0 || i == b->w - 1 || j == b->h - 1 ? 2 : 1;
}

/* how dry a point is (over 0.5: out of the water), its coast wavy; *green: land, not rock */
static float shore(const smg_bay *b, float u, float v, float *green)
{
    float gu = u - 0.5f, gv = v - 0.5f, fu = floorf(gu), fv = floorf(gv), tu = ease(gu - fu), tv = ease(gv - fv);
    int i = (int)fu, j = (int)fv;
    float f = 0, g = 0;
    for (int k = 0; k < 4; k++) {
        int d = dry(b, i + (k & 1), j + (k >> 1));
        float w = (k & 1 ? tu : 1 - tu) * (k >> 1 ? tv : 1 - tv);
        if (d) f += w;
        if (d == 2) g += w;
    }
    if (green) *green = f > 0 ? g / f : 0;
    if (f <= 0) return 0;
    return f + 0.26f * (hills(u * 3.1f, v * 3.1f) - 0.5f) + 0.1f * (hills(u * 8 + 40, v * 8) - 0.5f);
}

static void fir(const sma_sheet *s, float x, float y, float h, int seed)   /* its foot at (x, y) */
{
    static const uint8_t DARK[3] = {18, 42, 40}, LIT[3] = {38, 74, 62};
    h *= 0.8f + 0.5f * art_hash(seed, 9);
    for (int py = (int)(y - h) - 1; py <= (int)y + 1; py++)
        for (int px = (int)(x - h / 2) - 1; px <= (int)(x + h / 2) + 1; px++) {
            if (px < 0 || py < 0 || px >= s->w || py >= s->h) continue;
            float t = (py + 0.5f - (y - h)) / h, half, dx = px + 0.5f - x;
            if (t < 0 || t > 1) continue;
            half = t < 0.55f ? 0.36f * t : 0.42f * (t - 0.2f);   /* two skirts */
            float a = clampf(half * h - fabsf(dx) + 0.5f, 0, 1);
            pzk_over(s->o + 4 * ((size_t)py * s->w + px), dx < -0.05f * h ? LIT : DARK, a);
        }
}

static void house(const sma_sheet *s, float x, float y, float q)   /* its middle; q its width */
{
    static const uint8_t WALL[3] = {150, 144, 146}, ROOF[3] = {92, 48, 46}, LAMP[3] = {255, 214, 110};
    float w = q / 2, h = 0.36f * q;
    art_tint_rect(s->o, s->w, s->h, x - w, y - h, x + w, y + h, WALL, 1);
    for (int i = 0; i < (int)(0.55f * q); i++) {
        float t = i / (0.55f * q);
        art_tint_rect(s->o, s->w, s->h, x - (w * 1.2f) * (1 - 0.75f * t), y - h - i - 1, x + (w * 1.2f) * (1 - 0.75f * t),
                      y - h - i, ROOF, 1);
    }
    pzk_ball(s->o, s->w, s->h, x, y, 0.62f * q, LAMP, 0.16f, 0);
    art_tint_rect(s->o, s->w, s->h, x - 0.17f * q, y - 0.17f * q, x + 0.17f * q, y + 0.17f * q, LAMP, 1);
}

static void at(const sma_sheet *s, float u, float v, float *x, float *y)
{
    *x = s->x + s->c * (s->lying ? v : u);
    *y = s->y + s->c * (s->lying ? u : v);
}

void sma_bay(const sma_sheet *s, const smg_bay *b, int x0, int y0, int x1, int y1)
{
    float line = fmaxf(1, 0.022f * s->c);
    for (int y = y0 < 0 ? 0 : y0; y < y1 && y < s->h; y++)
        for (int x = x0 < 0 ? 0 : x0; x < x1 && x < s->w; x++) {
            float px = (x + 0.5f - s->x) / s->c, py = (y + 0.5f - s->y) / s->c;
            float u = s->lying ? py : px, v = s->lying ? px : py, green, f = shore(b, u, v, &green), rgb[3];
            float deep = clampf(v / b->h, 0, 1), swell = hills(px * 1.3f, py * 3.6f), n = art_noise(x, y);
            if (f < 0.5f) {                     /* the water: darker out at sea, paler over the shallows */
                float sh = ease((f - 0.12f) / 0.38f), k = 0.9f + 0.2f * swell;
                rgb[0] = mix(mix(17, 25, deep), 54, 0.7f * sh) * k;
                rgb[1] = mix(mix(42, 62, deep), 112, 0.7f * sh) * k;
                rgb[2] = mix(mix(82, 100, deep), 128, 0.7f * sh) * k;
                float crest = ease((hills(px * 2.2f + 9, py * 7.5f) - 0.8f) / 0.16f);   /* the moon on the waves */
                for (int i = 0; i < 3; i++) rgb[i] += crest * (i == 2 ? 26 : 22);
                if (u > 0 && u < b->w && v > 0 && v < b->h) {   /* the squares */
                    float du = fabsf(u - floorf(u + 0.5f)) * s->c, dv = fabsf(v - floorf(v + 0.5f)) * s->c;
                    float a = 0.2f * clampf(line / 2 - fminf(du, dv) + 0.5f, 0, 1);
                    for (int i = 0; i < 3; i++) rgb[i] = mix(rgb[i], 200, a);
                }
                float surf = clampf(1 - fabsf(f - 0.475f) / 0.03f, 0, 1);
                for (int i = 0; i < 3; i++) rgb[i] = mix(rgb[i], 206 + 8 * i, 0.5f * surf);
            } else {                            /* dry: sand or stone at the water's edge, then grass or rock, lit by the
                                                 * moon from the top left */
                float e = 0.07f, slope = shore(b, u - e, v - e, NULL) - shore(b, u + e, v + e, NULL);
                float k = clampf(1 - 1.5f * slope, 0.5f, 1.7f) * (0.94f + 0.12f * hills(px * 6, py * 6)) + 0.05f * n;
                float in = ease((f - 0.56f) / 0.08f);
                static const float SAND[3] = {128, 116, 92}, STONE[3] = {74, 82, 100}, GRASS[3] = {34, 66, 58},
                                   ROCK[3] = {92, 100, 118};
                for (int i = 0; i < 3; i++)
                    rgb[i] = k * mix(mix(STONE[i], SAND[i], green), mix(ROCK[i], GRASS[i], green), in);
            }
            uint8_t *p = s->o + 4 * ((size_t)y * s->w + x);
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(rgb[i] + 1.5f * n, 0, 255);
            p[3] = 255;
        }
    float c = s->c;
    static const uint8_t PLANK[3] = {150, 108, 70}, POST[3] = {74, 50, 36}, PALE[3] = {214, 226, 236};
    for (int k = 0; k < b->coves; k++) {        /* the coves: a jetty from the shore, a ring of buoys */
        int q = b->at[k], i = q % b->w, j = q / b->w, du = 0, dv = 0;
        if (i == 0) du = -1;
        else if (i == b->w - 1) du = 1;
        else if (dry(b, i, j + 1)) dv = 1;
        else if (dry(b, i - 1, j)) du = -1;
        else if (dry(b, i + 1, j)) du = 1;
        else dv = -1;
        float ax, ay, bx, by, u = i + 0.5f, v = j + 0.5f;
        at(s, u + 0.56f * du, v + 0.56f * dv, &ax, &ay);
        at(s, u + 0.24f * du, v + 0.24f * dv, &bx, &by);
        pzk_stroke(s->o, s->w, s->h, ax, ay + 0.03f * c, bx, by + 0.03f * c, 0.1f * c, POST, 0.8f);
        pzk_stroke(s->o, s->w, s->h, ax, ay, bx, by, 0.085f * c, PLANK, 1);
        for (int r = 0; r < 12; r++) {
            float t = (r + 0.5f) * ART_PI / 6, x, y;
            at(s, u + 0.36f * cosf(t), v + 0.36f * sinf(t), &x, &y);
            pzk_ball(s->o, s->w, s->h, x, y, fmaxf(0.8f, 0.028f * c), PALE, 0.75f, 0);
        }
    }
    int seed = 0;                               /* the firs on the land, a house by each jetty */
    for (int j = 0; j <= 2 * b->h + 1; j++)
        for (int i = -1; i <= 2 * b->w; i++) {
            float u = (i + 0.2f + 0.6f * art_hash(i + 3, j)) / 2, v = (j + 0.2f + 0.6f * art_hash(j, i + 7)) / 2, x, y, g;
            seed++;
            if (shore(b, u, v, &g) < 0.72f || g < 0.7f || art_hash(i + 20, j + 5) < 0.3f) continue;
            int near = 0;
            for (int k = 0; k < b->coves; k++)
                near |= hypotf(u - b->at[k] % b->w - 0.5f, v - b->at[k] / b->w - 0.5f) < 1.05f;
            if (near) continue;
            at(s, u, v, &x, &y);
            if (x < x0 + 0.1f * c || x > x1 - 0.1f * c || y > y1 - 0.02f * c || y < y0 + 0.4f * c) continue;
            fir(s, x, y + 0.12f * c, 0.4f * c, seed);
        }
    for (int k = 0; k < b->coves; k++) {
        int q = b->at[k], i = q % b->w, j = q / b->w;
        float x, y, u = i + 0.5f, v = j + 0.5f;
        if (j == b->h - 1) at(s, u + 0.5f, v + 0.78f, &x, &y);
        else if (i == 0) at(s, u - 0.74f, v + 0.52f, &x, &y);
        else if (i == b->w - 1) at(s, u + 0.74f, v + 0.52f, &x, &y);
        else continue;
        house(s, x, y, 0.26f * c);
    }
}

float sma_light(const smg_bay *b, int way, float u, float v)
{
    float gu = u - 0.5f, gv = v - 0.5f, fu = floorf(gu), fv = floorf(gv);
    float tu = ease((gu - fu - 0.5f) * 1.9f + 0.5f), tv = ease((gv - fv - 0.5f) * 1.9f + 0.5f), on = 0, all = 0;
    for (int k = 0; k < 4; k++) {               /* the squares round it: lit, dark; dry ones as their neighbours */
        int i = (int)fu + (k & 1), j = (int)fv + (k >> 1);
        if (i < 0 || j < 0 || i >= b->w || j >= b->h || b->kind[j * b->w + i] != SM_SEA) continue;
        float w = (k & 1 ? tu : 1 - tu) * (k >> 1 ? tv : 1 - tv);
        all += w;
        if (b->way[j * b->w + i] == way) on += w;
    }
    if (all <= 0) return 0;
    float far = hypotf(u - b->light % b->w - 0.5f, v - b->light / b->w - 0.5f);
    return on / all * fminf(1, 2 * all) * (1 - 0.055f * far);
}

/* ---- the pieces -------------------------------------------------------------------------------------------------- */
static void poly(uint8_t *o, int size, const float *xy, int n, const uint8_t fill[3], const uint8_t ink[3], float line,
                 float light)
{
    art_fig *f = art_fig_new();
    art_poly(f, ART_PART, xy, n);
    art_fig_paint(o, size, f, fill, ink, line, light);
}

static void rect(uint8_t *o, int size, float x0, float y0, float x1, float y1, const uint8_t rgb[3])
{
    art_fig *f = art_fig_new();
    art_rect(f, ART_PART, x0, y0, x1, y1);
    art_fig_paint(o, size, f, rgb, NULL, 0, 0);
}

static void paint_boat(int player, int size, uint8_t *o)
{
    static const uint8_t WOOD[3] = {134, 84, 50}, INK[3] = {44, 26, 20}, TRIM[3] = {232, 196, 122}, BLUE[3] = {54, 104, 160},
                         WHITE[3] = {250, 240, 220};
    static const float MAIN[] = {0.50f, 0.07f, 0.66f, 0.22f, 0.78f, 0.42f, 0.84f, 0.62f, 0.50f, 0.62f};
    static const float JIB[] = {0.44f, 0.16f, 0.44f, 0.62f, 0.13f, 0.62f, 0.27f, 0.43f};
    static const float HULL[] = {0.06f, 0.68f, 0.94f, 0.66f, 0.86f, 0.82f, 0.76f, 0.91f, 0.26f, 0.91f, 0.14f, 0.82f};
    static const float BAND0[] = {0.50f, 0.36f, 0.745f, 0.36f, 0.80f, 0.49f, 0.50f, 0.49f};
    const uint8_t *sail = SMA_SAIL[player];
    rect(o, size, 0.455f, 0.05f, 0.49f, 0.70f, INK);
    poly(o, size, MAIN, 5, sail, INK, 0.03f, 0.35f);
    poly(o, size, JIB, 4, sail, INK, 0.03f, 0.35f);
    if (!player) poly(o, size, BAND0, 4, BLUE, NULL, 0, 0.2f);   /* told apart without the colours too: a band, a star */
    else {
        art_fig *f = art_fig_new();
        art_star(f, ART_PART, 0.635f, 0.44f, 0.105f);
        art_fig_paint(o, size, f, WHITE, NULL, 0, 0);
    }
    poly(o, size, HULL, 6, WOOD, INK, 0.035f, 0.4f);
    rect(o, size, 0.115f, 0.725f, 0.885f, 0.76f, TRIM);
}

static void paint_patrol(int size, uint8_t *o)
{
    static const uint8_t NAVY[3] = {66, 92, 158}, INK[3] = {14, 20, 40}, WHITE[3] = {236, 238, 240}, RED[3] = {206, 62, 48},
                         LAMP[3] = {255, 216, 110};
    static const float HULL[] = {0.04f, 0.60f, 0.22f, 0.64f, 0.78f, 0.64f, 0.97f, 0.56f, 0.88f, 0.80f, 0.80f, 0.88f,
                                 0.18f, 0.88f, 0.09f, 0.78f};
    static const float CABIN[] = {0.32f, 0.40f, 0.72f, 0.40f, 0.76f, 0.64f, 0.30f, 0.64f};
    static const float FUNNEL[] = {0.36f, 0.16f, 0.50f, 0.16f, 0.51f, 0.41f, 0.35f, 0.41f};
    poly(o, size, FUNNEL, 4, RED, INK, 0.03f, 0.4f);
    rect(o, size, 0.355f, 0.16f, 0.505f, 0.22f, INK);
    poly(o, size, CABIN, 4, WHITE, INK, 0.03f, 0.2f);
    rect(o, size, 0.40f, 0.47f, 0.50f, 0.56f, INK);
    rect(o, size, 0.56f, 0.47f, 0.66f, 0.56f, INK);
    rect(o, size, 0.80f, 0.28f, 0.825f, 0.60f, INK);
    poly(o, size, HULL, 8, NAVY, INK, 0.035f, 0.4f);
    rect(o, size, 0.12f, 0.70f, 0.88f, 0.735f, WHITE);
    pzk_ball(o, size, size, 0.812f * size, 0.27f * size, 0.17f * size, LAMP, 0.3f, 0);
    pzk_ball(o, size, size, 0.812f * size, 0.27f * size, 0.085f * size, LAMP, 1, 0.3f);
}

static void paint_tower(int size, uint8_t *o)
{
    static const uint8_t WHITE[3] = {238, 236, 230}, RED[3] = {204, 58, 46}, INK[3] = {32, 30, 44}, LAMP[3] = {255, 230, 140},
                         STONE[3] = {104, 110, 128};
    static const float ROCK[] = {0.14f, 0.99f, 0.20f, 0.88f, 0.34f, 0.84f, 0.68f, 0.84f, 0.82f, 0.89f, 0.88f, 0.99f};
    static const float ROOF[] = {0.50f, 0.03f, 0.67f, 0.16f, 0.33f, 0.16f};
    static const float TOWER[] = {0.385f, 0.34f, 0.615f, 0.34f, 0.68f, 0.93f, 0.32f, 0.93f};
    static const float B1[] = {0.371f, 0.46f, 0.629f, 0.46f, 0.644f, 0.60f, 0.356f, 0.60f};
    static const float B2[] = {0.341f, 0.74f, 0.659f, 0.74f, 0.672f, 0.86f, 0.328f, 0.86f};
    poly(o, size, ROCK, 6, STONE, INK, 0.02f, 0.4f);
    poly(o, size, TOWER, 4, WHITE, INK, 0.028f, 0.35f);
    poly(o, size, B1, 4, RED, NULL, 0, 0.35f);
    poly(o, size, B2, 4, RED, NULL, 0, 0.35f);
    rect(o, size, 0.39f, 0.155f, 0.61f, 0.31f, LAMP);
    rect(o, size, 0.485f, 0.155f, 0.515f, 0.31f, INK);
    rect(o, size, 0.33f, 0.305f, 0.67f, 0.35f, INK);
    poly(o, size, ROOF, 3, RED, INK, 0.025f, 0.35f);
}

static void paint_crate(int size, uint8_t *o)
{
    static const uint8_t WOOD[3] = {196, 142, 82}, DARK[3] = {92, 58, 34}, INK[3] = {40, 24, 18};
    static const float BOX[] = {0.10f, 0.18f, 0.90f, 0.18f, 0.90f, 0.90f, 0.10f, 0.90f};
    poly(o, size, BOX, 4, WOOD, INK, 0.05f, 0.3f);
    art_fig *f = art_fig_new();
    art_band(f, ART_PART, 0.20f, 0.80f, 0.80f, 0.28f, 0.10f);
    art_rect(f, ART_PART, 0.13f, 0.21f, 0.87f, 0.31f);
    art_rect(f, ART_PART, 0.13f, 0.77f, 0.87f, 0.87f);
    art_rect(f, ART_PART, 0.13f, 0.21f, 0.23f, 0.87f);
    art_rect(f, ART_PART, 0.77f, 0.21f, 0.87f, 0.87f);
    art_fig_paint(o, size, f, DARK, NULL, 0, 0);
}

static void paint_foam(int size, uint8_t *o)    /* the wake of oars pulled hard: two curls and bubbles */
{
    static const uint8_t FOAM[3] = {226, 242, 250};
    float c = size;
    for (int k = 0; k < 2; k++) {
        float y = (0.40f + 0.22f * k) * c;
        for (int i = 0; i < 24; i++) {
            float t = i / 23.0f, x = (0.18f + 0.64f * t) * c, r = (0.018f + 0.042f * sinf(ART_PI * t)) * c;
            pzk_ball(o, size, size, x, y + 0.055f * c * sinf(t * 11 + 2.4f * k), r, FOAM, 0.55f, 0);
        }
    }
    for (int i = 0; i < 9; i++)
        pzk_ball(o, size, size, (0.2f + 0.6f * art_hash(i, 61)) * c, (0.28f + 0.46f * art_hash(i, 62)) * c,
                 (0.015f + 0.025f * art_hash(i, 63)) * c, FOAM, 0.7f, 0);
}

static void paint_soft(int size, float round, uint8_t *o)   /* a white square, its edge soft (tinted when drawn) */
{
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float dx = fabsf((x + 0.5f) / size - 0.5f) * 2, dy = fabsf((y + 0.5f) / size - 0.5f) * 2;
            float d = powf(powf(dx, round) + powf(dy, round), 1 / round);
            uint8_t *p = o + 4 * (y * size + x);
            p[0] = p[1] = p[2] = 255;
            p[3] = (uint8_t)(255 * ease((1 - d) / 0.3f));
        }
}

void sma_paint(int kind, int size, uint8_t *o)
{
    memset(o, 0, (size_t)size * size * 4);
    if (kind == SMA_BOAT0 || kind == SMA_BOAT1) paint_boat(kind - SMA_BOAT0, size, o);
    else if (kind == SMA_PATROL) paint_patrol(size, o);
    else if (kind == SMA_TOWER) paint_tower(size, o);
    else if (kind == SMA_CRATE) paint_crate(size, o);
    else if (kind == SMA_FOAM) paint_foam(size, o);
    else paint_soft(size, kind == SMA_MIST ? 2.6f : 7, o);
}
