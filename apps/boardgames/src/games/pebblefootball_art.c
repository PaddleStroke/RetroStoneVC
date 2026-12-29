/*
 * Pebble Football's pictures and sounds, made by code (pebblefootball_art.h).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/pebblefootball_art.h"
#include "games/pzkit.h"
#include "shell.h"

/* ---- the beach --------------------------------------------------------------------------------------------------- */
void pbf_at(const pbf_sheet *s, float x, float y, float *px, float *py)
{
    *px = s->x0 + s->c * (s->lie ? y : x);
    *py = s->y0 + s->c * (s->lie ? x : s->h - 1 - y);
}

static float smooth(float x, float y)           /* a slow noise, -0.5..0.5, a bump a unit */
{
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    float a = art_noise(ix, iy), b = art_noise(ix + 1, iy), c = art_noise(ix, iy + 1), d = art_noise(ix + 1, iy + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

/* how deep a line traced in the sand is, d pixels from its middle: dark in it, a lit ridge on its far side */
static float groove(float d, float r)
{
    float in = clampf(1 - fabsf(d) / r, 0, 1), ridge = clampf(1 - fabsf(d - 1.7f * r) / r, 0, 1);
    return -0.26f * in + 0.09f * ridge;
}

void pbf_paint_beach(const pbf_sheet *s, int bx0, int by0, int bx1, int by1)
{
    static const float SAND[3] = {229, 200, 150}, SHELL[3] = {250, 243, 228}, WET[3] = {104, 86, 72};
    float c = s->c, r = fmaxf(1.1f, 0.05f * c), mid = (s->h - 1) / 2.0f;
    for (int py = by0; py < by1; py++)
        for (int px = bx0; px < bx1; px++) {
            float u = (px + 0.5f - s->x0) / c, v = (py + 0.5f - s->y0) / c;
            float x = s->lie ? v : u, y = s->lie ? u : s->h - 1 - v;   /* in points */
            /* the two ends, their edge half a row before the line, a little ragged */
            float wob = 0.10f * smooth(3 * x + 50, y > mid ? 7 : 3) + 0.04f * smooth(11 * x, 40);
            float in0 = clampf((0.5f + wob - y) * c * 0.7f + 0.5f, 0, 1);
            float in1 = clampf((y - (s->h - 1.5f) + wob) * c * 0.7f + 0.5f, 0, 1);
            float k = 1 + 0.085f * art_noise(px, py) + 0.05f * art_noise(px / 2 + 9, py / 2) +
                      0.10f * smooth(u * 0.8f + 20, v * 0.8f) + 0.05f * smooth(u * 3, v * 3 + 60);
            float line = 0;                     /* the points' lines, a point past the goal lines too */
            if (x > -r / c && x < s->w - 1 + r / c && y > -0.02f && y < s->h - 0.98f) {
                float dx = (x - roundf(x)) * c, dy = (y - roundf(y)) * c;
                float gx = groove(s->lie ? dy : dx, r), gy = groove(s->lie ? dx : -dy, r);
                float half = fabsf(y - mid) * c < 3 * r ? groove((s->lie ? 1 : -1) * (y - mid) * c, 1.8f * r) * 1.5f : 0;
                line = fabsf(gx) > fabsf(gy) ? gx : gy;
                if (fabsf(half) > fabsf(line)) line = half;
                float hole = hypotf(dx, dy) / c;   /* a dimple on each point */
                if (hole < 0.12f) line = fminf(line, -0.2f * (1 - hole / 0.12f) - 0.2f);
            }
            float edge = fminf(fminf(px - bx0, bx1 - 1 - px), fminf(py - by0, by1 - 1 - py)) / c;
            k *= (1 + line) * (1 - 0.22f * clampf(1 - edge / 0.22f, 0, 1));
            uint8_t *o = s->o + 4 * ((size_t)py * s->W + px);
            for (int i = 0; i < 3; i++) {
                float a = SAND[i] + (SHELL[i] - SAND[i]) * in0;
                a += (WET[i] - a) * in1;
                o[i] = (uint8_t)clampf(a * k, 0, 255);
            }
            o[3] = 255;
        }
    /* bits of shell in the white end, foam bubbles on the dark one */
    static const uint8_t BIT[4][3] = {{255, 255, 252}, {226, 196, 178}, {214, 208, 200}, {244, 214, 206}};
    static const uint8_t FOAM[3] = {214, 214, 206};
    for (int i = 0; i < 9 * s->w; i++)
        for (int e = 0; e < 2; e++) {
            float x = -PBF_SIDE + (s->w - 1 + 2 * PBF_SIDE) * art_hash(i, 5 + e), t = art_hash(i, 15 + e), px, py;
            float y = e ? s->h - 1.45f + t * (PBF_END + 0.4f) : 0.45f - t * (PBF_END + 0.4f);
            float q = c * (e ? 0.022f + 0.03f * art_hash(i, 25) : 0.025f + 0.04f * art_hash(i, 26));
            pbf_at(s, x, y, &px, &py);
            if (px < bx0 + q || py < by0 + q || px >= bx1 - q || py >= by1 - q) continue;
            pzk_ball(s->o, s->W, s->H, px, py, fmaxf(0.6f, q), e ? FOAM : BIT[i & 3], e ? 0.45f : 0.9f, 0);
        }
}

/* ---- the pebbles, the ball, the flags ---------------------------------------------------------------------------- */
void pbf_paint_pebble(int look, int size, uint8_t *o)
{
    static const uint8_t COLOUR[6][3] = {{88, 104, 128}, {238, 234, 224}, {142, 140, 138}, {66, 68, 78}, {166, 92, 74},
                                         {98, 122, 112}};
    static const uint8_t VEIN[3] = {244, 240, 232}, DARK[3] = {120, 112, 106};
    const uint8_t *base = COLOUR[look % 6];
    float c = size / 2.0f, R = 0.94f * c, p1 = 6.3f * art_hash(look, 1), p2 = 6.3f * art_hash(look, 2);
    float vein = 3.14f * art_hash(look, 3), off = 0.5f * art_hash(look, 4) - 0.25f;
    int veined = look % 12 == 0 || look % 12 == 3 || look % 12 == 7 || look % 12 == 10;
    memset(o, 0, (size_t)size * size * 4);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float dx = (x + 0.5f - c) / R, dy = (y + 0.5f - c) / R, th = atan2f(dy, dx);
            float rim = 0.92f + 0.055f * cosf(2 * th + p1) + 0.03f * cosf(3 * th + p2);
            float d = hypotf(dx, dy) / rim, a = clampf((1 - d) * R * rim + 0.5f, 0, 1);
            if (a <= 0) continue;
            if (d > 1) d = 1;
            float z = sqrtf(1 - d * d * d), nx = dx * d, ny = dy * d;   /* a worn dome, lit from the upper left */
            float k = 0.50f + 0.62f * clampf(0.78f * z - 0.42f * nx - 0.52f * ny, 0, 1);
            float hx = dx + 0.32f, hy = dy + 0.38f, shine = expf(-14 * (hx * hx + hy * hy));
            float speck = 0.10f * art_noise(x * 64 / size + 97 * look, y * 64 / size);
            float band = fabsf(dx * sinf(vein) - dy * cosf(vein) + off + 0.05f * sinf(5 * (dx + dy) + p1));
            float white = veined ? clampf((0.075f - band) * R * 0.6f + 0.5f, 0, 1) * 0.8f : 0;
            uint8_t *p = o + 4 * (y * size + x);
            for (int i = 0; i < 3; i++) {
                float v = base[i] + ((look % 6 == 1 ? DARK : VEIN)[i] - base[i]) * white;
                v = v * (k + speck) + (255 - v) * 0.42f * shine;
                p[i] = (uint8_t)clampf(v, 0, 255);
            }
            p[3] = (uint8_t)(255 * a + 0.5f);
        }
}

void pbf_paint_ball(int size, uint8_t *o)
{
    static const uint8_t PANEL[6][3] = {{252, 250, 244}, {226, 48, 44}, {252, 250, 244}, {28, 112, 200},
                                        {252, 250, 244}, {250, 184, 30}};
    static const uint8_t INK[3] = {70, 34, 40};
    float c = size / 2.0f, R = c - 0.5f, px = -0.24f, py = -0.2f;   /* the panels meet a little off the middle */
    memset(o, 0, (size_t)size * size * 4);
    pzk_ball(o, size, size, c, c, R, INK, 1, 0);
    float in = R - fmaxf(1, 0.065f * R);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float dx = (x + 0.5f - c) / in, dy = (y + 0.5f - c) / in, d = hypotf(dx, dy);
            float a = clampf((1 - d) * in + 0.5f, 0, 1);
            if (a <= 0) continue;
            float ex = dx - px, ey = dy - py, l = hypotf(ex, ey);
            float th = (atan2f(ey, ex) + ART_PI) / (2 * ART_PI) * 6 + 0.35f * l;   /* bent as they run round the ball */
            int k = (int)floorf(th) % 6;
            float f = th - floorf(th), seam = fminf(f, 1 - f) * l * in * 1.05f;
            uint8_t *p = o + 4 * (y * size + x);
            const uint8_t *m = PANEL[k], *q = PANEL[(k + (f < 0.5f ? 5 : 1)) % 6];
            uint8_t mix[3];                     /* the seam smoothed: the two panels in equal parts on it */
            float t = 0.5f * clampf(1 - seam, 0, 1);
            for (int i = 0; i < 3; i++) mix[i] = (uint8_t)(m[i] + (q[i] - m[i]) * t);
            pzk_over(p, mix, a);
            float cap = clampf((0.17f - l) * in + 0.5f, 0, 1);
            pzk_over(p, PANEL[0], cap * a);
        }
}

void pbf_paint_shine(int size, uint8_t *o)
{
    float c = size / 2.0f, R = c - 0.5f;
    memset(o, 0, (size_t)size * size * 4);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float dx = (x + 0.5f - c) / R, dy = (y + 0.5f - c) / R, d = hypotf(dx, dy), a = clampf((1 - d) * R + 0.5f, 0, 1);
            if (a <= 0) continue;
            float hx = dx + 0.36f, hy = dy + 0.4f, shine = 0.85f * expf(-13 * (hx * hx + hy * hy));
            float shade = 0.42f * clampf(hypotf(dx + 0.3f, dy + 0.34f) - 0.55f, 0, 1);
            uint8_t *p = o + 4 * (y * size + x);
            float v = shine > shade ? 255 : 0;
            p[0] = (uint8_t)v;
            p[1] = (uint8_t)v;
            p[2] = (uint8_t)(v > 0 ? 255 : 30);
            p[3] = (uint8_t)(255 * a * fabsf(shine - shade));
        }
}

void pbf_paint_flag(int player, int size, uint8_t *o)
{
    static const uint8_t CLOTH[2][3] = {{252, 247, 234}, {92, 80, 84}}, TRIM[2][3] = {{206, 164, 74}, {206, 164, 74}};
    static const uint8_t EDGE[2][3] = {{128, 100, 70}, {28, 22, 24}}, POLE[3] = {168, 112, 62}, WOOD[3] = {84, 50, 28};
    static const uint8_t HEAP[3] = {222, 190, 138}, HEAP_INK[3] = {166, 130, 84};
    static const float WAVE[] = {0.32f, 0.10f, 0.50f, 0.075f, 0.66f, 0.13f, 0.80f, 0.15f, 0.95f, 0.11f, 0.84f, 0.31f,
                                 0.93f, 0.53f, 0.78f, 0.56f, 0.64f, 0.53f, 0.49f, 0.48f, 0.32f, 0.51f};
    static const float BAND[] = {0.32f, 0.255f, 0.50f, 0.23f, 0.66f, 0.28f, 0.855f, 0.29f, 0.84f, 0.31f, 0.855f, 0.36f,
                                 0.65f, 0.385f, 0.49f, 0.335f, 0.32f, 0.36f};
    int k = player & 1;
    art_fig *f = art_fig_new();
    art_ellipse(f, ART_PART, 0.3f, 0.93f, 0.19f, 0.055f);
    art_fig_paint(o, size, f, HEAP, HEAP_INK, 0.02f, 0.4f);
    f = art_fig_new();
    art_rect(f, ART_PART, 0.265f, 0.05f, 0.335f, 0.92f);
    art_ellipse(f, ART_PART, 0.3f, 0.055f, 0.055f, 0.05f);
    art_fig_paint(o, size, f, POLE, WOOD, 0.022f, 0.5f);
    f = art_fig_new();
    art_poly(f, ART_PART, WAVE, (int)(sizeof WAVE / sizeof WAVE[0] / 2));
    art_fig_paint(o, size, f, CLOTH[k], EDGE[k], 0.032f, 0.5f);
    f = art_fig_new();
    art_poly(f, ART_PART, BAND, (int)(sizeof BAND / sizeof BAND[0] / 2));
    art_fig_paint(o, size, f, TRIM[k], NULL, 0, 0);
}

/* ---- the sounds -------------------------------------------------------------------------------------------------- */
#define RATE 44100
static float *clip[PBF_SNDS];
static int len[PBF_SNDS];

static void synth(int s)
{
    static const float SECONDS[PBF_SNDS] = {0.14f, 0.2f, 0.16f, 1.5f};
    int n = (int)(SECONDS[s] * RATE);
    float *c = malloc(sizeof(float) * (size_t)n), low = 0, low2 = 0, ph = 0;
    if (!c) return;
    uint32_t r = 171u + (uint32_t)s;
    for (int i = 0; i < n; i++) {
        float t = i / (float)RATE, u = i / (float)n, v;
        r = r * 1664525u + 1013904223u;
        float w = (r >> 16) / 32768.0f - 1;
        if (s == PBF_SND_KNOCK) {               /* stone on stone: short, dry, two high rings */
            v = 0.45f * sinf(2 * ART_PI * 1730 * t) * expf(-70 * t) + 0.28f * sinf(2 * ART_PI * 2890 * t) * expf(-95 * t) +
                0.22f * sinf(2 * ART_PI * 610 * t) * expf(-55 * t) + 0.35f * w * expf(-420 * t);
        } else if (s == PBF_SND_HOP) {          /* an air-filled ball going up: a round, rising note */
            ph += 2 * ART_PI * (330 + 260 * u) / RATE;
            v = (0.62f * sinf(ph) + 0.14f * sinf(2 * ph)) * clampf(t * 400, 0, 1) * expf(-15 * t);
        } else if (s == PBF_SND_LAND) {         /* down on the sand */
            low += 0.12f * (w - low);
            low2 += 0.12f * (low - low2);
            v = 2.0f * low2 * expf(-30 * t) + 0.55f * sinf(2 * ART_PI * (150 - 260 * t) * t) * expf(-32 * t);
        } else {                                /* a goal: a wave of voices, a run of four bells over it */
            static const float BELL[4] = {523.25f, 659.26f, 783.99f, 1046.5f};
            low += 0.10f * (w - low);
            low2 += 0.10f * (low - low2);
            v = 1.1f * low2 * sinf(ART_PI * powf(u, 0.45f)) * (1 + 0.25f * sinf(2 * ART_PI * 11 * t));
            for (int b = 0; b < 4; b++) {
                float q = t - 0.1f * b;
                if (q > 0) v += (0.24f * sinf(2 * ART_PI * BELL[b] * q) + 0.07f * sinf(2 * ART_PI * 3 * BELL[b] * q)) *
                                expf(-(b == 3 ? 3.4f : 7) * q);
            }
        }
        c[i] = clampf(v, -1, 1) * clampf((n - i) / 300.0f, 0, 1);
    }
    clip[s] = c;
    len[s] = n;
}

void pbf_sound(int s, float volume, float pitch, int delay_ms)
{
    if (!clip[s]) synth(s);
    if (clip[s]) snd_play_own(clip[s], len[s], volume, pitch, delay_ms);
}
