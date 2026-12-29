/*
 * Tipping Tide's pictures and sounds, all by code: a bay by day and at dusk, the barrel on its rock, the plank,
 * the members of the two crews (wooden toys with an animal's head: sailors in white and blue, pirates in black and
 * red), the cargo, the splashes, the voices.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/lastplank_art.h"
#include "games/pzkit.h"
#include "shell.h"

/* ---- where things are -------------------------------------------------------------------------------------------- */
#define STEEP 0.38f                             /* the sine of the plank's angle at the first sea, on its longer arm */

void lp_view_fit(lp_view *v)
{
    const lp_board *b = lp_board_of(v->variant);
    int l = lp_arm(v->variant, 0), r = lp_arm(v->variant, 1), arm = l > r ? l : r;
    v->pitch = v->w / (b->n + 1.7f);
    float drop = STEEP * arm / 2.0f, need = 2 * drop + 4.95f;   /* in places: up and down, a member, some water */
    if (v->pitch * need > v->h) v->pitch = v->h / need;
    v->thick = 0.92f * v->pitch;                  /* thick enough for numbers one can read on a small phone */
    v->tall = fminf(2.8f * v->pitch, 0.3f * v->h);
    v->slope = STEEP * arm / lp_sea(v->variant, 0);
    float room = v->h - v->pitch * need;
    v->px = v->x0 + v->w / 2 - (b->n - 1 - 2 * b->mid) * v->pitch / 2;
    v->py = v->y0 + (drop + 3.5f) * v->pitch + 0.56f * room;
}

float lp_sea_y(const lp_view *v, float sea) { return v->py + sea * v->slope * v->pitch / 2; }

void lp_on(const lp_view *v, float s, float d, float up, float *x, float *y)
{
    float c = sqrtf(1 - s * s);
    up += v->thick;
    *x = v->px + c * d * v->pitch + s * up;
    *y = v->py + s * d * v->pitch - c * up;
}

/* ---- the bay ----------------------------------------------------------------------------------------------------- */
static void mix(const uint8_t a[3], const uint8_t b[3], float t, uint8_t out[3])
{
    t = clampf(t, 0, 1);
    for (int i = 0; i < 3; i++) out[i] = (uint8_t)(a[i] + (b[i] - a[i]) * t + 0.5f);
}

static void puff(uint8_t *o, int w, int h, float cx, float cy, float r, const uint8_t c[3], float a)   /* a cloud */
{
    static const float P[7][3] = {{-1.5f, 0.10f, 0.55f}, {-0.8f, -0.25f, 0.75f}, {0, -0.5f, 0.95f}, {0.85f, -0.2f, 0.72f},
                                  {1.55f, 0.12f, 0.5f}, {-0.4f, 0.2f, 0.6f}, {0.5f, 0.2f, 0.6f}};
    int x0 = (int)fmaxf(0, cx - 2.3f * r), x1 = (int)fminf(w - 1.0f, cx + 2.3f * r);
    int y0 = (int)fmaxf(0, cy - 1.7f * r), y1 = (int)fminf(h - 1.0f, cy + 0.5f * r);
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float in = 0;
            for (int i = 0; i < 7; i++) {
                float d = P[i][2] * r - hypotf(x + 0.5f - cx - P[i][0] * r, y + 0.5f - cy - P[i][1] * r);
                if (d > in) in = d;
            }
            float flat = clampf(cy + 0.32f * r - y, 0, 1), cov = clampf(in, 0, 1) * flat;
            if (cov <= 0) continue;
            float lit = clampf(0.72f + 0.28f * (cy - y) / r, 0.6f, 1);
            uint8_t k[3] = {(uint8_t)(c[0] * lit), (uint8_t)(c[1] * lit), (uint8_t)fminf(255, c[2] * (0.25f + 0.75f * lit) * 1.02f)};
            pzk_over(o + 4 * (y * w + x), k, a * cov);
        }
}

void lp_sun(int w, int h, float shore, float dusk, float *y, float *r)
{
    *y = 0.15f * h + (0.70f * shore - 0.15f * h) * dusk;
    *r = (0.062f + 0.034f * dusk) * fminf((float)w, (float)h);
}

void lp_paint_sun(int size, uint8_t *o)         /* white, for the colour of the hour; its edge soft */
{
    float c = size / 2.0f;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            uint8_t *p = o + 4 * (y * size + x);
            float d = hypotf(x + 0.5f - c, y + 0.5f - c) / c;
            p[0] = p[1] = p[2] = 255;
            p[3] = (uint8_t)(255 * clampf((0.98f - d) / 0.07f, 0, 1));
        }
}

void lp_paint_bay(uint8_t *o, int w, int h, float shore, int dusk, float sun, int disc)
{
    static const uint8_t TOP[2][3] = {{92, 168, 214}, {52, 44, 88}}, LOW[2][3] = {{232, 240, 226}, {244, 142, 84}},
                         CLOUD[2][3] = {{255, 255, 252}, {176, 104, 116}}, FAR[2][3] = {{146, 184, 190}, {112, 72, 104}},
                         NEAR[2][3] = {{104, 156, 132}, {74, 50, 82}}, SUN[2][3] = {{255, 250, 214}, {255, 206, 116}};
    float sx = sun * w, sy, sr;
    lp_sun(w, h, shore, (float)dusk, &sy, &sr);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *p = o + 4 * (y * w + x);
            mix(TOP[dusk], LOW[dusk], powf(clampf(y / shore, 0, 1), dusk ? 1.5f : 0.9f), p);
            float d = hypotf(x - sx, y - sy), g = expf(-d / (3.2f * sr)) * (dusk ? 0.75f : 0.6f);
            mix(p, SUN[dusk], fmaxf(g, disc ? clampf((sr - d) / (0.05f * sr + 0.5f), 0, 1) : 0), p);
            p[3] = 255;
        }
    float u = fminf((float)w, (float)h);
    static const float AT[6][3] = {{0.20f, 0.13f, 0.056f}, {0.47f, 0.25f, 0.044f}, {1.00f, 0.24f, 0.052f}, {0.08f, 0.35f, 0.038f}, {0.57f, 0.08f, 0.032f}, {0.33f, 0.40f, 0.030f}};
    for (int i = 0; i < 6; i++) puff(o, w, h, AT[i][0] * w, AT[i][1] * h, AT[i][2] * u, CLOUD[dusk], dusk ? 0.8f : 0.92f);
    for (int k = 0; k < 2; k++)                 /* the hills over there */
        for (int x = 0; x < w; x++) {
            float t = x / (float)w, r = k ? 0.05f * sinf(4.1f * t + 2.4f) + 0.022f * sinf(11 * t + 1) : 0.045f * sinf(6.3f * t) + 0.02f * sinf(15 * t + 2);
            float top = shore - (0.07f - 0.045f * k + r * (k ? 0.8f : 1)) * h;
            for (int y = (int)fmaxf(0, floorf(top)); y < h; y++) {
                uint8_t c[3];
                mix(k ? NEAR[dusk] : FAR[dusk], LOW[dusk], 0.35f * (1 - clampf((y - top) / (0.1f * h), 0, 1)) * (k ? 0.4f : 1), c);
                pzk_over(o + 4 * (y * w + x), c, clampf(y + 1 - top, 0, 1));
            }
        }
    float lx = 0.09f * w, ly = shore - 0.058f * h, z = 0.05f * u;   /* a lighthouse on its point */
    static const uint8_t WHITE[3] = {246, 240, 226}, RED[3] = {204, 74, 58}, LAMP[3] = {255, 226, 130}, DIM[3] = {60, 40, 70};
    for (int i = 0; i < 6; i++) {
        uint8_t c[3];
        mix(i & 1 ? RED : WHITE, DIM, dusk ? 0.45f : 0, c);
        pzk_stroke(o, w, h, lx, ly - i * 0.42f * z, lx, ly - (i + 1) * 0.42f * z, (0.42f - 0.03f * i) * z, c, 1);
    }
    for (int i = 8; dusk && i > 0; i--) pzk_ball(o, w, h, lx, ly - 2.75f * z, (0.3f + 0.13f * i) * z, LAMP, 0.09f, 0);   /* lit */
    pzk_ball(o, w, h, lx, ly - 2.75f * z, 0.30f * z, LAMP, 1, 0);
    pzk_stroke(o, w, h, lx - 0.26f * z, ly - 3.12f * z, lx + 0.26f * z, ly - 3.12f * z, 0.14f * z, RED, 1);
}

void lp_paint_water(uint8_t *o, int w, int h)
{
    static const uint8_t TOP[3] = {64, 156, 176}, LOW[3] = {14, 58, 92}, LIGHT[3] = {186, 232, 228};
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *p = o + 4 * (y * w + x);
            float t = y / (float)h;
            mix(TOP, LOW, powf(t, 0.7f), p);
            p[3] = 255;
        }
    float u = fmaxf(3, 0.02f * w);              /* glints, lying flat, wider apart below */
    for (int i = 0; i < 70; i++) {
        float t = art_hash(i, 5), y = (0.02f + 0.9f * t * t) * h, l = u * (0.6f + 2.2f * art_hash(i, 7)), x = art_hash(i, 9) * w;
        pzk_stroke(o, w, h, x, y, x + l, y, fmaxf(0.6f, 0.08f * u), LIGHT, 0.34f * (1 - t));
    }
}

/* ---- the wood ---------------------------------------------------------------------------------------------------- */
void lp_paint_barrel(uint8_t *o, int size)
{
    static const uint8_t WOOD[3] = {170, 112, 62}, IRON[3] = {92, 90, 96}, INK[3] = {54, 32, 20}, CORK[3] = {224, 184, 124};
    float c = size / 2.0f, r = 0.485f * size;
    memset(o, 0, (size_t)size * size * 4);
    pzk_ball(o, size, size, c, c, r, INK, 1, 0);
    pzk_ball(o, size, size, c, c, 0.94f * r, IRON, 1, 0.5f);
    pzk_ball(o, size, size, c, c, 0.82f * r, INK, 1, 0);
    pzk_ball(o, size, size, c, c, 0.78f * r, WOOD, 1, 0.35f);
    for (int y = 0; y < size; y++)              /* its end: boards side by side, their grain */
        for (int x = 0; x < size; x++) {
            float dx = x + 0.5f - c, dy = y + 0.5f - c;
            if (hypotf(dx, dy) > 0.77f * r) continue;
            float b = (dx / r + 1) * 3.2f, in = b - floorf(b);
            float k = 0.93f + 0.14f * art_hash((int)b, 3) + 0.05f * sinf(0.9f * dx + 0.05f * dy + 5 * art_hash((int)b, 4));
            if (in < 0.07f) k *= 0.6f;
            uint8_t *p = o + 4 * (y * size + x);
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(p[i] * k, 0, 255);
        }
    pzk_ball(o, size, size, c + 0.22f * r, c + 0.3f * r, 0.12f * r, INK, 1, 0);
    pzk_ball(o, size, size, c + 0.22f * r, c + 0.3f * r, 0.085f * r, CORK, 1, 0.5f);
    for (int i = 0; i < 8; i++) {
        float a = i * ART_PI / 4 + 0.3f;
        pzk_ball(o, size, size, c + 0.88f * r * cosf(a), c + 0.88f * r * sinf(a), 0.035f * r, CORK, 0.7f, 0.5f);
    }
}

void lp_paint_rock(uint8_t *o, int w, int h)
{
    static const uint8_t STONE[3] = {128, 122, 120}, DARK[3] = {64, 60, 68}, WEED[3] = {74, 112, 78};
    memset(o, 0, (size_t)w * h * 4);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float t = x / (float)w * 2 - 1, v = y / (float)h;
            float half = 0.44f + 0.5f * powf(v, 0.7f) + 0.035f * sinf(13 * v + (t > 0 ? 1.5f : 0)), dip = 0.055f * expf(-t * t * 14);   /* a hollow for the barrel */
            float top = (0.008f + dip + 0.34f * powf(fabsf(t), 2.4f) + 0.007f * sinf(17 * t)) * w / h;
            float cov = clampf((half - fabsf(t)) * w / 2, 0, 1) * clampf((v - top) * h, 0, 1);
            if (cov <= 0) continue;
            float k = 0.5f + 0.28f * sinf(7 * t + 5 * v) * sinf(9 * v - 3 * t) - 0.35f * t + 0.12f * art_noise(x, y) - 0.4f * v;
            uint8_t c[3];
            mix(DARK, STONE, k + 0.35f, c);
            if (v - top > 0.16f + 0.05f * sinf(21 * t)) mix(c, WEED, 0.3f, c);
            pzk_over(o + 4 * (y * w + x), c, cov);
        }
}

void lp_paint_plank(uint8_t *o, int w, int h, int n)
{
    static const uint8_t WOOD[3] = {206, 152, 92}, PALE[3] = {236, 194, 134}, INK[3] = {66, 40, 24}, BRASS[3] = {226, 178, 82};
    float q = w / (float)n, ln = fmaxf(1, 0.05f * h), r = 0.16f * h;
    memset(o, 0, (size_t)w * h * 4);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float dx = fmaxf(0, fmaxf(r - x - 0.5f, x + 0.5f - w + r)), dy = fmaxf(0, fmaxf(r - y - 0.5f, y + 0.5f - h + r));
            float cov = clampf(r - hypotf(dx, dy) + 0.5f, 0, 1), v = (y + 0.5f) / h;
            if (cov <= 0) continue;
            uint8_t c[3];
            float g = 0.5f + 0.5f * sinf(0.35f * y + 2.4f * sinf(x * 0.021f) + 0.006f * x) * sinf(0.013f * x + 1.7f * v);
            mix(WOOD, PALE, 0.55f * g + 0.10f * art_noise(x / 5, y), c);
            if (v < 0.2f) mix(c, PALE, 0.75f, c);   /* its top, in the light */
            else mix(c, INK, 0.30f * (v - 0.2f), c);
            int end = x < 0.13f * q || x > w - 0.13f * q;
            if (end) mix(BRASS, INK, 0.55f * v, c);     /* an end's shoe: what touches the sea */
            float edge = fminf(fminf((float)x, (float)(w - 1 - x)), fminf((float)y, (float)(h - 1 - y)));
            if (edge < ln) mix(c, INK, 0.85f, c);
            pzk_over(o + 4 * (y * w + x), c, cov);
        }
    for (int i = 1; i < n; i++)                 /* the places */
        pzk_stroke(o, w, h, i * q, 0.24f * h, i * q, h - ln, 0.35f * ln, INK, 0.5f);
}

void lp_paint_crate(int weight, int size, uint8_t *o)
{
    static const uint8_t WOOD[3] = {178, 126, 74}, SLAT[3] = {206, 156, 98}, INK[3] = {60, 38, 24};
    float s = 0.27f + 0.03f * weight, x0 = 0.5f - s / 2, x1 = 0.5f + s / 2, y1 = 0.985f, y0 = y1 - s * 0.98f, b = 0.2f * s;
    memset(o, 0, (size_t)size * size * 4);
    art_fig *f = art_fig_new();
    art_rect(f, ART_PART, x0, y0, x1, y1);
    art_fig_paint(o, size, f, WOOD, INK, 0.016f, 0.15f);
    f = art_fig_new();
    art_rect(f, ART_PART, x0, y0, x1, y0 + b);
    art_rect(f, ART_PART, x0, y1 - b, x1, y1);
    art_rect(f, ART_PART, x0, y0, x0 + b, y1);
    art_rect(f, ART_PART, x1 - b, y0, x1, y1);
    art_fig_paint(o, size, f, SLAT, INK, 0.012f, 0.2f);
}

void lp_paint_ring(int size, uint8_t *o)        /* seen from the side, flat on the water */
{
    static const uint8_t WHITE[3] = {250, 246, 236}, RED[3] = {216, 72, 54}, INK[3] = {70, 34, 30};
    memset(o, 0, (size_t)size * size * 4);
    float c = size / 2.0f, rx = 0.36f * size, ry = 0.12f * size, r = 0.10f * size;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < 72; i++) {          /* the near half: the far one is behind who floats in it */
            float a = ART_PI * i / 71;
            int red = (i / 9) % 3 == 1;
            pzk_ball(o, size, size, c + rx * cosf(a), c + ry * sinf(a), pass ? 0.82f * r : r, pass ? red ? RED : WHITE : INK, 1, 0);
        }
}

void lp_paint_fin(int size, uint8_t *o)
{
    static const uint8_t GREY[3] = {92, 108, 124}, INK[3] = {40, 48, 60};
    memset(o, 0, (size_t)size * size * 4);
    const float fin[] = {0.08f, 1.0f, 0.26f, 0.66f, 0.44f, 0.36f, 0.68f, 0.14f, 0.80f, 0.10f, 0.76f, 0.34f, 0.80f, 0.66f, 0.92f, 1.0f};
    art_fig *f = art_fig_new();
    art_poly(f, ART_PART, fin, 8);
    art_fig_paint(o, size, f, GREY, INK, 0.04f, 0.3f);
}

void lp_paint_stink(int size, uint8_t *o)
{
    static const uint8_t G[3] = {150, 196, 70}, P[3] = {214, 236, 130};
    memset(o, 0, (size_t)size * size * 4);
    float s = (float)size;
    for (int k = 0; k < 3; k++) {
        float x = (0.24f + 0.26f * k) * s;
        for (int i = 0; i < 24; i++) {
            float t = i / 23.0f, y = (0.9f - 0.75f * t) * s, dx = 0.07f * s * sinf(7 * t + k);
            pzk_ball(o, size, size, x + dx, y, 0.06f * s * sinf(ART_PI * (0.1f + 0.85f * t)), i % 8 < 5 ? G : P, 0.55f, 0);
        }
    }
}

/* ---- the crews --------------------------------------------------------------------------------------------------- */
/* a member's shape: the body's half width and height, the head's half sizes; parts of the picture */
typedef struct { float bw, bh, rx, ry; uint8_t fur[3], pale[3]; } shape;
static const shape SHAPE[LP_KINDS] = {
    [LP_MOUSE]   = {0.130f, 0.270f, 0.115f, 0.100f, {172, 164, 164}, {240, 178, 176}},
    [LP_HEN]     = {0.155f, 0.315f, 0.112f, 0.120f, {250, 244, 230}, {244, 176, 54}},
    [LP_CAT]     = {0.172f, 0.355f, 0.140f, 0.120f, {232, 148, 66}, {255, 232, 200}},
    [LP_PIG]     = {0.198f, 0.390f, 0.158f, 0.138f, {244, 168, 166}, {252, 198, 192}},
    [LP_BEAR]    = {0.226f, 0.440f, 0.176f, 0.154f, {142, 94, 58}, {218, 176, 128}},
    [LP_GULL]    = {0.120f, 0.250f, 0.098f, 0.092f, {252, 252, 250}, {246, 178, 52}},
    [LP_SKUNK]   = {0.155f, 0.315f, 0.128f, 0.112f, {52, 48, 56}, {250, 248, 244}},
    [LP_PENGUIN] = {0.172f, 0.355f, 0.128f, 0.124f, {48, 56, 74}, {252, 252, 250}},
};
static const uint8_t COAT[2][3] = {{246, 234, 208}, {66, 54, 54}}, COAT_INK[2][3] = {{70, 46, 34}, {24, 16, 16}},
                     SCARF[2][3] = {{52, 110, 184}, {206, 54, 46}};
#define FOOT LP_FOOT
#define TAG 0.25f                               /* the gull's tag: its middle over the plank */

void lp_belly(int kind, float *up, float *high)
{
    *up = kind == LP_GULL ? TAG - 0.035f : 0.47f * SHAPE[kind].bh;
    *high = kind == LP_GULL ? 0.14f : 0.105f + 0.23f * SHAPE[kind].bh;
}

static void one(uint8_t *o, int size, const uint8_t c[3], const uint8_t ink[3], float line, float light, float cx, float cy, float rx, float ry)
{
    art_fig *f = art_fig_new();
    art_ellipse(f, ART_PART, cx, cy, rx, ry);
    art_fig_paint(o, size, f, c, ink, line, light);
}

static void pair(uint8_t *o, int size, const uint8_t c[3], const uint8_t ink[3], float line, float light, float dx, float cy, float rx, float ry)
{
    art_fig *f = art_fig_new();
    art_ellipse(f, ART_PART, 0.5f - dx, cy, rx, ry);
    art_ellipse(f, ART_PART, 0.5f + dx, cy, rx, ry);
    art_fig_paint(o, size, f, c, ink, line, light);
}

static void tris(uint8_t *o, int size, const uint8_t c[3], const uint8_t ink[3], float line, const float t[6])   /* and its mirror */
{
    float m[6];
    for (int i = 0; i < 6; i++) m[i] = i & 1 ? t[i] : 1 - t[i];
    art_fig *f = art_fig_new();
    art_poly(f, ART_PART, t, 3);
    art_poly(f, ART_PART, m, 3);
    art_fig_paint(o, size, f, c, ink, line, 0.2f);
}

static void hat(uint8_t *o, int size, int player, float cy, float r)    /* its brim at cy, r half as wide */
{
    static const uint8_t WHITE[3] = {255, 255, 252}, INK0[3] = {58, 62, 84}, BLACK[3] = {44, 38, 44}, INK1[3] = {16, 12, 14},
                         GOLD[3] = {240, 194, 82};
    if (!player) {                              /* a sailor's cap: a flat crown, a blue band, a pompon */
        one(o, size, WHITE, INK0, 0.012f, 0.25f, 0.5f, cy - 0.52f * r, 1.02f * r, 0.36f * r);
        art_fig *f = art_fig_new();
        const float band[] = {0.5f - 0.80f * r, cy - 0.40f * r, 0.5f + 0.80f * r, cy - 0.40f * r, 0.5f + 0.74f * r, cy + 0.06f * r, 0.5f - 0.74f * r, cy + 0.06f * r};
        art_poly(f, ART_PART, band, 4);
        art_fig_paint(o, size, f, SCARF[0], INK0, 0.012f, 0.1f);
        one(o, size, SCARF[1], INK0, 0.010f, 0.4f, 0.5f, cy - 0.90f * r, 0.17f * r, 0.15f * r);
        return;
    }
    /* a pirate's hat: its brim turned up, gold along it, two crossed bones' worth of white */
    const float up[] = {-1.25f, 0.10f, -1.08f, -0.42f, -0.62f, -0.62f, -0.36f, -1.02f, 0, -1.16f, 0.36f, -1.02f, 0.62f, -0.62f, 1.08f, -0.42f,
                        1.25f, 0.10f, 0.6f, -0.04f, 0, -0.08f, -0.6f, -0.04f};
    float p[24];
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < 24; i++) p[i] = i & 1 ? cy + (up[i] * (pass ? 0.86f : 1) - (pass ? 0.02f : 0)) * r : 0.5f + up[i] * (pass ? 0.88f : 1) * r;
        art_fig *f = art_fig_new();
        art_poly(f, ART_PART, p, 12);
        art_fig_paint(o, size, f, pass ? BLACK : GOLD, INK1, pass ? 0 : 0.012f, pass ? 0.3f : 0);
    }
    one(o, size, WHITE, INK1, 0, 0, 0.5f, cy - 0.60f * r, 0.20f * r, 0.18f * r);
    pair(o, size, BLACK, INK1, 0, 0, 0.08f * r, cy - 0.61f * r, 0.05f * r, 0.055f * r);
}

static void eyes(uint8_t *o, int size, float cy, float dx, float r, int afraid)
{
    static const uint8_t WHITE[3] = {255, 255, 255}, BLACK[3] = {26, 20, 24};
    if (afraid) {
        pair(o, size, WHITE, BLACK, 0.010f, 0, dx, cy, 1.7f * r, 1.95f * r);
        pair(o, size, BLACK, BLACK, 0, 0, dx * 0.92f, cy + 0.2f * r, 0.62f * r, 0.7f * r);
        return;
    }
    pair(o, size, WHITE, BLACK, 0.008f, 0, dx, cy, 1.25f * r, 1.4f * r);
    pair(o, size, BLACK, BLACK, 0, 0, dx * 0.95f, cy + 0.1f * r, 0.85f * r, 0.95f * r);
    pair(o, size, WHITE, WHITE, 0, 0, dx * 0.95f - 0.25f * r, cy - 0.35f * r, 0.28f * r, 0.28f * r);
}

/* the head, centred on (0.5, hy); z: how large its features are (0.176: the bear's) */
static void head(int kind, int player, int afraid, int size, float hy, uint8_t *o)
{
    static const uint8_t INK[3] = {52, 34, 30}, PINK[3] = {240, 150, 150}, MOUTH[3] = {150, 44, 50}, BLACK[3] = {30, 24, 28}, RED[3] = {216, 56, 48};
    const shape *s = &SHAPE[kind];
    const uint8_t *fur = s->fur, *pale = s->pale;
    float rx = s->rx, ry = s->ry, ln = 0.014f, top = hy - 0.80f * ry;
    switch (kind) {                             /* the ears, behind */
    case LP_MOUSE:
        pair(o, size, fur, INK, ln, 0.3f, 1.05f * rx, hy - 0.75f * ry, 0.62f * rx, 0.68f * rx);
        pair(o, size, PINK, INK, 0, 0, 1.05f * rx, hy - 0.72f * ry, 0.38f * rx, 0.44f * rx);
        break;
    case LP_BEAR:
        pair(o, size, fur, INK, ln, 0.3f, 0.92f * rx, hy - 0.70f * ry, 0.34f * rx, 0.34f * rx);
        pair(o, size, pale, INK, 0, 0, 0.92f * rx, hy - 0.68f * ry, 0.18f * rx, 0.18f * rx);
        break;
    case LP_CAT: {
        const float t[] = {0.5f - 1.02f * rx, hy - 0.10f * ry, 0.5f - 1.06f * rx, hy - 1.55f * ry, 0.5f - 0.18f * rx, hy - 0.80f * ry};
        const float u[] = {0.5f - 0.88f * rx, hy - 0.40f * ry, 0.5f - 0.94f * rx, hy - 1.24f * ry, 0.5f - 0.40f * rx, hy - 0.75f * ry};
        tris(o, size, fur, INK, ln, t);
        tris(o, size, PINK, INK, 0, u);
        break;
    }
    case LP_PIG: {
        const float t[] = {0.5f - 1.18f * rx, hy - 0.10f * ry, 0.5f - 0.98f * rx, hy - 1.15f * ry, 0.5f - 0.25f * rx, hy - 0.80f * ry};
        tris(o, size, fur, INK, ln, t);
        break;
    }
    case LP_SKUNK:
        pair(o, size, fur, INK, ln, 0.3f, 0.88f * rx, hy - 0.62f * ry, 0.30f * rx, 0.32f * rx);
        break;
    default: break;
    }
    one(o, size, fur, INK, ln, 0.35f, 0.5f, hy, rx, ry);
    float ey = hy - 0.02f * ry, dx = 0.42f * rx, er = 0.115f * rx + 0.006f;
    art_fig *f;
    switch (kind) {
    case LP_MOUSE:
        eyes(o, size, ey, dx, 1.2f * er, afraid);
        one(o, size, PINK, INK, 0.008f, 0.3f, 0.5f, hy + 0.42f * ry, 0.17f * rx, 0.15f * rx);
        break;
    case LP_HEN:
    case LP_GULL: {
        eyes(o, size, ey, dx, 1.1f * er, afraid);
        if (kind == LP_HEN) pair(o, size, RED, INK, 0.008f, 0.2f, 0.12f * rx, hy + 0.92f * ry, 0.13f * rx, 0.24f * ry);
        const float b[] = {0.5f - 0.30f * rx, hy + 0.26f * ry, 0.5f, hy + 0.10f * ry, 0.5f + 0.30f * rx, hy + 0.26f * ry, 0.5f, hy + (afraid ? 0.98f : 0.74f) * ry};
        f = art_fig_new();
        art_poly(f, ART_PART, b, 4);
        art_fig_paint(o, size, f, pale, INK, 0.010f, 0.2f);
        break;
    }
    case LP_CAT:
        f = art_fig_new();                      /* stripes on the brow, whiskers */
        for (int i = -1; i <= 1; i++) art_band(f, ART_PART, 0.5f + 0.22f * i * rx, hy - 0.80f * ry, 0.5f + 0.18f * i * rx, hy - 0.42f * ry, 0.09f * rx);
        static const uint8_t DARK[3] = {176, 92, 34};
        art_fig_paint(o, size, f, DARK, DARK, 0, 0);
        pair(o, size, pale, INK, 0, 0.1f, 0.18f * rx, hy + 0.48f * ry, 0.26f * rx, 0.24f * ry);
        eyes(o, size, ey, dx, 1.05f * er, afraid);
        one(o, size, PINK, INK, 0.006f, 0, 0.5f, hy + 0.32f * ry, 0.12f * rx, 0.09f * ry);
        f = art_fig_new();
        for (int m = -1; m <= 1; m += 2)
            for (int i = 0; i < 2; i++) art_band(f, ART_PART, 0.5f + 0.45f * m * rx, hy + (0.42f + 0.12f * i) * ry, 0.5f + 1.25f * m * rx, hy + (0.30f + 0.36f * i) * ry, 0.010f);
        art_fig_paint(o, size, f, INK, INK, 0, 0);
        break;
    case LP_PIG:
        eyes(o, size, ey - 0.06f * ry, 1.15f * dx, er, afraid);
        one(o, size, pale, INK, 0.010f, 0.2f, 0.5f, hy + 0.34f * ry, 0.36f * rx, 0.28f * ry);
        pair(o, size, MOUTH, INK, 0, 0, 0.13f * rx, hy + 0.34f * ry, 0.065f * rx, 0.12f * ry);
        break;
    case LP_BEAR:
        eyes(o, size, ey - 0.08f * ry, dx, 0.9f * er, afraid);
        one(o, size, pale, INK, 0, 0.2f, 0.5f, hy + 0.42f * ry, 0.46f * rx, 0.38f * ry);
        one(o, size, BLACK, INK, 0, 0.5f, 0.5f, hy + 0.22f * ry, 0.18f * rx, 0.13f * ry);
        break;
    case LP_SKUNK:
        one(o, size, pale, INK, 0, 0.1f, 0.5f, hy - 0.42f * ry, 0.17f * rx, 0.56f * ry);
        eyes(o, size, ey + 0.05f * ry, 1.05f * dx, 1.05f * er, afraid);
        one(o, size, PINK, INK, 0.006f, 0.2f, 0.5f, hy + 0.48f * ry, 0.15f * rx, 0.12f * ry);
        break;
    case LP_PENGUIN: {
        pair(o, size, pale, INK, 0, 0, 0.32f * rx, hy + 0.12f * ry, 0.46f * rx, 0.60f * ry);
        eyes(o, size, ey, 0.85f * dx, er, afraid);
        static const uint8_t BEAK[3] = {248, 160, 48};
        const float b[] = {0.5f - 0.26f * rx, hy + 0.30f * ry, 0.5f, hy + 0.16f * ry, 0.5f + 0.26f * rx, hy + 0.30f * ry, 0.5f, hy + (afraid ? 0.90f : 0.64f) * ry};
        f = art_fig_new();
        art_poly(f, ART_PART, b, 4);
        art_fig_paint(o, size, f, BEAK, INK, 0.010f, 0.2f);
        break;
    }
    default: break;
    }
    if (kind != LP_HEN && kind != LP_GULL && kind != LP_PENGUIN) {   /* a mouth: a smile, or an o */
        float my = hy + (kind == LP_PIG ? 0.76f : kind == LP_BEAR ? 0.56f : 0.70f) * ry;
        if (afraid) one(o, size, MOUTH, INK, 0.006f, 0, 0.5f, my, 0.13f * rx, 0.14f * ry);
        else {
            f = art_fig_new();
            art_arc(f, ART_PART, 0.5f, my - 0.10f * ry, 0.13f * rx, 0.13f * rx + 0.010f, 200, 340);
            art_fig_paint(o, size, f, kind == LP_SKUNK ? pale : INK, INK, 0, 0);
        }
    }
    hat(o, size, player, top + 0.02f, 0.80f * rx);
}

void lp_paint_member(int kind, int player, int afraid, int size, uint8_t *o)
{
    static const uint8_t INK[3] = {52, 34, 30}, ORANGE[3] = {244, 160, 52}, ROPE[3] = {206, 170, 112}, GREY[3] = {158, 172, 186};
    const shape *s = &SHAPE[kind];
    const uint8_t *coat = COAT[player], *ink = COAT_INK[player];
    float bw = s->bw, bh = s->bh, base = FOOT, ln = 0.016f;
    memset(o, 0, (size_t)size * size * 4);
    art_fig *f;
    if (kind == LP_GULL) {                      /* on the wing, pulling at a rope, its tag at the foot */
        float cy = 0.40f;
        pzk_stroke(o, size, size, 0.5f * size, cy * size, 0.5f * size, FOOT * size, 0.018f * size, INK, 1);
        pzk_stroke(o, size, size, 0.5f * size, cy * size, 0.5f * size, FOOT * size, 0.010f * size, ROPE, 1);
        const float wing[] = {0.44f, cy - 0.06f, 0.30f, cy - 0.20f, 0.13f, cy - 0.22f, 0.02f, cy - 0.10f, 0.14f, cy - 0.09f, 0.26f, cy + 0.0f, 0.44f, cy + 0.10f};
        float m[14];
        for (int i = 0; i < 14; i++) m[i] = i & 1 ? wing[i] : 1 - wing[i];
        f = art_fig_new();
        art_poly(f, ART_PART, wing, 7);
        art_poly(f, ART_PART, m, 7);
        art_fig_paint(o, size, f, GREY, INK, 0.014f, 0.3f);
        one(o, size, s->fur, INK, 0.014f, 0.3f, 0.5f, cy, 0.115f, 0.13f);
        pair(o, size, ORANGE, INK, 0.008f, 0, 0.04f, cy + 0.145f, 0.028f, 0.022f);
        one(o, size, SCARF[player], INK, 0.010f, 0.2f, 0.5f, cy - 0.09f, 0.085f, 0.035f);
        head(kind, player, afraid, size, cy - 0.17f, o);
        one(o, size, coat, ink, ln, 0.3f, 0.5f, FOOT - TAG, 0.125f, 0.150f);
        const float up[] = {0.5f - 0.055f, FOOT - TAG - 0.060f, 0.5f, FOOT - TAG - 0.120f, 0.5f + 0.055f, FOOT - TAG - 0.060f};
        f = art_fig_new();
        art_poly(f, ART_PART, up, 3);
        art_fig_paint(o, size, f, SCARF[player], ink, 0, 0);
        return;
    }
    if (kind == LP_SKUNK) {                     /* its tail, high behind it */
        one(o, size, s->fur, INK, ln, 0.3f, 0.735f, 0.56f, 0.115f, 0.25f);
        one(o, size, s->pale, INK, 0, 0.1f, 0.745f, 0.55f, 0.042f, 0.19f);
    }
    if (kind == LP_CAT || kind == LP_MOUSE) {   /* a tail */
        f = art_fig_new();
        art_arc(f, ART_PART, 0.5f + bw + 0.01f, base - 0.13f, 0.075f, kind == LP_CAT ? 0.115f : 0.095f, -60, 100);
        art_fig_paint(o, size, f, kind == LP_CAT ? s->fur : s->pale, INK, 0.010f, 0.2f);
    }
    pair(o, size, kind == LP_HEN || kind == LP_PENGUIN ? ORANGE : s->fur, INK, 0.012f, 0.2f, 0.52f * bw, base - 0.026f, 0.44f * bw, 0.034f);
    float py[2] = {base - (afraid ? 1.12f : 0.60f) * bh, base - (afraid ? 0.72f : 0.42f) * bh};   /* the arms: up when it is afraid */
    f = art_fig_new();
    for (int m = -1; m <= 1; m += 2) art_ellipse(f, ART_PART, 0.5f + m * (bw + 0.022f), (py[0] + py[1]) / 2, 0.042f, 0.62f * fabsf(py[0] - py[1]) + 0.035f);
    art_fig_paint(o, size, f, s->fur, INK, 0.012f, 0.3f);
    float t = 0.72f * bw, w1 = bw, y0 = base - bh, y1 = base - 0.035f;      /* the coat: a skittle's body */
    const float body[] = {0.5f - t, y0, 0.5f + t, y0, 0.5f + 0.93f * w1, y0 + 0.35f * bh, 0.5f + w1, y0 + 0.62f * bh, 0.5f + 0.95f * w1, y1 - 0.05f * bh,
                          0.5f + 0.80f * w1, y1, 0.5f - 0.80f * w1, y1, 0.5f - 0.95f * w1, y1 - 0.05f * bh, 0.5f - w1, y0 + 0.62f * bh, 0.5f - 0.93f * w1, y0 + 0.35f * bh};
    f = art_fig_new();
    art_poly(f, ART_PART, body, 10);
    art_fig_paint(o, size, f, coat, ink, ln, 0.35f);
    float hy = y0 - 0.62f * s->ry;
    one(o, size, SCARF[player], INK, 0.012f, 0.25f, 0.5f, y0 + 0.012f, 0.86f * bw, 0.036f + 0.05f * bw);
    head(kind, player, afraid, size, hy, o);
}

void lp_paint_token(int player, int size, uint8_t *rgba)    /* the crew's captain, its head and shoulders */
{
    int S = (int)(1.95f * size), dy = (int)(0.075f * S), dx = (S - size) / 2;
    uint8_t *b = malloc((size_t)S * S * 4);
    memset(rgba, 0, (size_t)size * size * 4);
    if (!b) return;
    lp_paint_member(player ? LP_CAT : LP_BEAR, player, 0, S, b);
    if (player) dy = (int)(0.21f * S);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            uint8_t *p = rgba + 4 * (y * size + x);
            memcpy(p, b + 4 * ((size_t)(y + dy) * S + x + dx), 4);
            float r = 0.5f * size, d = hypotf(x + 0.5f - r, y + 0.5f - r);   /* cut round at the bottom */
            if (y > size / 2) p[3] = (uint8_t)(p[3] * clampf(r - d + 0.5f, 0, 1));
        }
    free(b);
}

/* ---- the sounds -------------------------------------------------------------------------------------------------- */
#define RATE 44100
static float *clip[LP_SNDS];
static int len[LP_SNDS];

/* a voice: its pitch from f0 to f1, a buzz through a mouth opening from m0 to m1 (hertz), trembling, breath, n calls */
typedef struct { float f0, f1, m0, m1, tremble, breath, secs; int calls; } voice;
static const voice VOICE[LP_KINDS] = {
    [LP_MOUSE]   = {1500, 2100, 3200, 3600, 0, 0.05f, 0.10f, 2},
    [LP_HEN]     = {430, 620, 1300, 2100, 0, 0.12f, 0.09f, 3},
    [LP_CAT]     = {520, 400, 900, 1700, 5, 0.04f, 0.42f, 1},
    [LP_PIG]     = {150, 120, 700, 1100, 0, 0.55f, 0.17f, 2},
    [LP_BEAR]    = {82, 62, 320, 520, 23, 0.30f, 0.55f, 1},
    [LP_GULL]    = {1050, 760, 2000, 2600, 0, 0.08f, 0.22f, 2},
    [LP_SKUNK]   = {300, 210, 500, 380, 34, 0.8f, 0.45f, 1},
    [LP_PENGUIN] = {260, 330, 900, 1200, 17, 0.10f, 0.20f, 2},
};

static void synth(int s)
{
    static const float SECONDS[LP_SND_VOICE] = {0.30f, 0.75f, 1.0f, 1.5f, 0.55f, 0.5f};
    int kind = s - LP_SND_VOICE;
    if (kind == 0) return;
    const voice *q = kind > 0 ? &VOICE[kind] : NULL;
    int n = (int)((q ? q->calls * (q->secs + 0.05f) : SECONDS[s]) * RATE);
    float *c = calloc((size_t)n, sizeof(float)), low = 0, low2 = 0, ph = 0, last = 0, b1 = 0, b2 = 0;
    if (!c) return;
    uint32_t r = 77u + (uint32_t)s;
    for (int i = 0; i < n; i++) {
        float t = i / (float)RATE, u = i / (float)n, v = 0;
        r = r * 1664525u + 1013904223u;
        float w = (r >> 16) / 32768.0f - 1;
        if (q) {
            float one_s = q->secs + 0.05f, k = fmodf(t, one_s) / q->secs;
            if (k < 1) {
                float f = (q->f0 + (q->f1 - q->f0) * k) * (1 + (q->tremble ? 0.05f * sinf(2 * ART_PI * q->tremble * t) : 0));
                ph += f / RATE;
                ph -= floorf(ph);
                float m = q->m0 + (q->m1 - q->m0) * sinf(ART_PI * k), x = (2 * ph - 1) * (1 - 0.5f * q->breath) + q->breath * w;
                b1 += 2 * sinf(ART_PI * m / RATE) * (x - 0.22f * b1 - b2);
                b2 += 2 * sinf(ART_PI * m / RATE) * b1;
                v = 0.24f * b1 * clampf(k * 12, 0, 1) * clampf((1 - k) * 6, 0, 1);
            }
        } else switch (s) {
        case LP_SND_KNOCK:                      /* feet on the plank */
            low += 0.3f * (w - low);
            v = 0.75f * sinf(2 * ART_PI * (190 - 130 * t) * t) * expf(-22 * t) + 0.25f * sinf(2 * ART_PI * 510 * t) * expf(-48 * t) + 0.5f * low * expf(-120 * t);
            break;
        case LP_SND_CREAK: {                    /* wood rubbing on wood: it sticks and slips */
            float rate = 38 + 46 * sinf(ART_PI * u) + 9 * sinf(23 * t);
            ph += rate / RATE;
            if (ph >= 1) { ph -= 1; last = 0.6f + 0.4f * w; }
            low += 0.2f * (w - low);
            v = (last * expf(-7 * ph) * (sinf(2 * ART_PI * 620 * ph / rate) + 0.5f * sinf(2 * ART_PI * 1130 * ph / rate)) + 0.15f * low) * sinf(ART_PI * u) * 0.5f;
            break;
        }
        case LP_SND_SPLASH: {
            float k = 0.5f * expf(-3 * t) + 0.02f;
            low += k * (w - low);
            low2 += 0.03f * (w - low2);
            v = 1.0f * low * clampf(t * 90, 0, 1) * expf(-4.5f * t) + 1.8f * low2 * expf(-9 * t);
            float d = t - 0.16f;                /* bubbles */
            if (d > 0) v += 0.13f * sinf(2 * ART_PI * (340 + 900 * fmodf(d, 0.11f) * 6) * d) * expf(-6 * d) * (fmodf(d, 0.11f) < 0.05f);
            break;
        }
        case LP_SND_WAVE:                       /* the sea coming up */
            low += (0.02f + 0.10f * sinf(ART_PI * u)) * (w - low);
            v = 0.95f * low * powf(sinf(ART_PI * u), 1.5f);
            break;
        case LP_SND_SNAP:                       /* the plank lets go */
            low += 0.5f * (w - low);
            v = 1.0f * low * expf(-55 * t) + 0.8f * sinf(2 * ART_PI * (120 - 60 * t) * t) * expf(-9 * t) + 0.4f * w * expf(-90 * fmaxf(0, t - 0.07f)) * (t > 0.07f);
            break;
        case LP_SND_WHOOSH:
            low += (0.04f + 0.3f * u) * (w - low);
            v = 0.7f * low * sinf(ART_PI * u);
            break;
        }
        c[i] = clampf(v, -1, 1) * clampf((n - i) / 300.0f, 0, 1);
    }
    clip[s] = c;
    len[s] = n;
}

void lp_sound(int s, float volume, float pitch, int delay_ms)
{
    if (s < 0 || s >= LP_SNDS) return;
    if (!clip[s]) synth(s);
    if (clip[s]) snd_play_own(clip[s], len[s], volume, pitch, delay_ms);
}
