/*
 * Dot Siege's pictures and sounds, all made here (dotsiege_art.h).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/dotsiege_art.h"
#include "games/paper.h"
#include "shell.h"

const uint8_t DSA_INK[2][3] = {{34, 86, 178}, {206, 50, 44}};
static const uint8_t WHITE[3] = {255, 255, 255};

void dsa_dot(uint8_t *o, int W, int H, float cx, float cy, float d, int player, float a)
{
    float r = d / 2, eye = player ? 0.4f * r : 0;
    const uint8_t *ink = DSA_INK[player & 1];
    for (int y = (int)fmaxf(0, floorf(cy - r - 1)); y < H && y <= cy + r + 1; y++)
        for (int x = (int)fmaxf(0, floorf(cx - r - 1)); x < W && x <= cx + r + 1; x++) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy, l = hypotf(dx, dy), th = atan2f(dy, dx);
            float R = r * (1 - 0.05f * (0.5f + 0.5f * sinf(3 * th + 1.3f)));   /* by hand: not quite round */
            float in = clampf(R - l + 0.5f, 0, 1);
            if (in <= 0) continue;
            uint8_t *p = o + 4 * ((size_t)y * W + x), c[3];
            float rim = clampf((l - 0.72f * R) / (0.28f * R), 0, 1);       /* the crayon pressed harder at the rim */
            for (int i = 0; i < 3; i++) c[i] = (uint8_t)clampf(ink[i] * (1.06f - 0.2f * rim), 0, 255);
            float g = 0.8f + 0.2f * paper_grain(x, y);
            pzk_over(p, c, a * in * g);
            if (eye > 0) pzk_over(p, PAPER, a * 0.95f * clampf(eye - l + 0.5f, 0, 1));
        }
}

void dsa_cross(uint8_t *o, int W, int H, float cx, float cy, float d)
{
    float q = 0.42f * d, r = fmaxf(0.8f, 0.07f * d);
    paper_crayon(o, W, H, cx - q, cy - q, cx + q, cy + q, r, GRAPHITE, 0.9f, 3);
    paper_crayon(o, W, H, cx - q, cy + q, cx + q, cy - q, r, GRAPHITE, 0.9f, 4);
}

void dsa_hatch(uint8_t *o, int W, int H, const float *xy, int n, float c, int player, float a)
{
    const uint8_t *ink = DSA_INK[player & 1];
    float top = 1e9f, end = -1e9f, per = fmaxf(4, 0.3f * c), half = fmaxf(0.7f, 0.055f * c);
    float *cut = malloc(sizeof(float) * (size_t)(n + 1));
    if (!cut) return;
    for (int i = 0; i < n; i++) {
        top = fminf(top, xy[2 * i + 1]);
        end = fmaxf(end, xy[2 * i + 1]);
    }
    for (int y = (int)fmaxf(0, floorf(top)); y < H && y <= end; y++) {
        float fy = y + 0.503f;
        int k = 0;
        for (int i = 0; i < n; i++) {           /* where the row crosses the chain, from left to right */
            const float *p = xy + 2 * i, *q = xy + 2 * ((i + 1) % n);
            if ((p[1] <= fy) == (q[1] <= fy)) continue;
            float x = p[0] + (q[0] - p[0]) * (fy - p[1]) / (q[1] - p[1]);
            int j = k++;
            for (; j > 0 && cut[j - 1] > x; j--) cut[j] = cut[j - 1];
            cut[j] = x;
        }
        for (int i = 0; i + 1 < k; i += 2)
            for (int x = (int)fmaxf(0, floorf(cut[i])); x < W && x < cut[i + 1]; x++) {
                float in = clampf(x + 1 - cut[i], 0, 1) * clampf(cut[i + 1] - x, 0, 1);
                float s = (player ? x - fy : x + fy) + 0.12f * c * sinf((player ? x + fy : x - fy) / (0.9f * c));
                float m = fmodf(s + 64 * per, per), d = fabsf(m - per / 2) * 0.7071f;
                float line = clampf(half - d + 0.5f, 0, 1);
                pzk_over(o + 4 * ((size_t)y * W + x), ink, a * in * (0.15f + 0.36f * line * paper_grain(x, y)));
            }
    }
    free(cut);
}

void dsa_crayon(int player, int size, uint8_t *rgba)
{
    const uint8_t *ink = DSA_INK[player & 1];
    float s = (float)size, x0 = DSA_TIP * s, y0 = s - x0, l = 1.16f * s, k = 0.70710678f;
    uint8_t dark[3], pale[3];
    for (int i = 0; i < 3; i++) {
        dark[i] = (uint8_t)(ink[i] * 0.62f);
        pale[i] = (uint8_t)(ink[i] + (255 - ink[i]) * 0.35f);
    }
    memset(rgba, 0, (size_t)size * size * 4);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float dx = x + 0.5f - x0, dy = y0 - y - 0.5f, u = (dx + dy) * k / l, v = (dx - dy) * k / (0.095f * s);
            if (u < 0 || u > 1) continue;       /* u along it from the tip, v across it (-1..1 the paper sleeve) */
            float w = u < 0.17f ? 0.16f + 0.6f * u / 0.17f : u < 0.235f ? 0.86f : 1;
            if (u > 0.965f) w = 0.8f;
            float in = clampf((w - fabsf(v)) * 0.095f * s + 0.5f, 0, 1) * clampf(u * l + 0.5f, 0, 1) *
                       clampf((1 - u) * l + 0.5f, 0, 1);
            if (in <= 0) continue;
            float lit = 1.1f - 0.36f * fabsf(v + 0.35f);   /* round, lit from the top left */
            int sleeve = u >= 0.235f && u <= 0.965f;
            int band = sleeve && ((u > 0.29f && u < 0.32f) || (u > 0.88f && u < 0.91f));
            const uint8_t *c = band ? dark : sleeve ? pale : ink;
            uint8_t rgb[3];
            for (int i = 0; i < 3; i++) rgb[i] = (uint8_t)clampf(c[i] * lit, 0, 255);
            pzk_over(rgba + 4 * ((size_t)y * size + x), rgb, in);
        }
}

void dsa_tower(int player, int size, uint8_t *rgba)
{
    const uint8_t *ink = DSA_INK[player & 1];
    uint8_t dark[3], pale[3];
    static const uint8_t DOOR[3] = {252, 246, 232};
    for (int i = 0; i < 3; i++) {
        dark[i] = (uint8_t)(ink[i] * 0.45f);
        pale[i] = (uint8_t)(ink[i] + (255 - ink[i]) * 0.82f);
    }
    art_fig *f = art_fig_new();                 /* the flag on its pole */
    art_rect(f, ART_PART, 0.48f, 0.05f, 0.52f, 0.36f);
    art_fig_paint(rgba, size, f, dark, NULL, 0, 0);
    static const float FLAG[] = {0.52f, 0.05f, 0.80f, 0.12f, 0.52f, 0.20f};
    f = art_fig_new();
    art_poly(f, ART_PART, FLAG, 3);
    art_fig_paint(rgba, size, f, ink, dark, 0.02f, 0);
    static const float WALL[] = {0.20f, 0.30f, 0.34f, 0.30f, 0.34f, 0.38f, 0.43f, 0.38f, 0.43f, 0.30f, 0.57f, 0.30f,
                                 0.57f, 0.38f, 0.66f, 0.38f, 0.66f, 0.30f, 0.80f, 0.30f, 0.80f, 0.52f, 0.74f, 0.57f,
                                 0.78f, 0.95f, 0.22f, 0.95f, 0.26f, 0.57f, 0.20f, 0.52f};
    f = art_fig_new();
    art_poly(f, ART_PART, WALL, (int)(sizeof WALL / sizeof WALL[0] / 2));
    art_fig_paint(rgba, size, f, pale, dark, 0.035f, 0.35f);
    f = art_fig_new();
    art_rect(f, ART_PART, 0.255f, 0.535f, 0.745f, 0.565f);
    art_fig_paint(rgba, size, f, dark, NULL, 0, 0);
    pzk_ball(rgba, size, size, 0.5f * size, 0.75f * size, 0.17f * size, dark, 1, 0);
    pzk_ball(rgba, size, size, 0.5f * size, 0.75f * size, 0.145f * size, ink, 1, 0.12f);
    if (player & 1) pzk_ball(rgba, size, size, 0.5f * size, 0.75f * size, 0.062f * size, DOOR, 1, 0);
    else pzk_ball(rgba, size, size, 0.455f * size, 0.7f * size, 0.03f * size, WHITE, 0.6f, 0);
}

/* ---- the sounds -------------------------------------------------------------------------------------------------- */
#define RATE 44100
static float *clip[DSA_SNDS];
static int len[DSA_SNDS];

static void synth(int s)
{
    static const float SECONDS[DSA_SNDS] = {0.11f, 0.62f, 0.95f, 0.95f};
    int n = (int)(SECONDS[s] * RATE);
    float *c = malloc(sizeof(float) * (size_t)n), low = 0, high = 0;
    if (!c) return;
    uint32_t r = 1234u + (uint32_t)s;
    for (int i = 0; i < n; i++) {
        float t = i / (float)RATE, u = i / (float)n, v = 0;
        r = r * 1664525u + 1013904223u;
        float w = (r >> 16) / 32768.0f - 1;
        if (s == DSA_SND_DOT) {                 /* a crayon set down on a pad: a tap, a dab of wax */
            low += 0.3f * (w - low);
            v = 0.75f * sinf(2 * ART_PI * (190 - 500 * t) * t) * expf(-55 * t) + 0.5f * low * expf(-70 * t);
        } else if (s == DSA_SND_SCRATCH) {      /* strokes to and fro: noise in a narrow band, a swell each */
            low += 0.42f * (w - low);
            high += 0.12f * (low - high);
            float ph = t * 7.5f - floorf(t * 7.5f), up = powf(sinf(ART_PI * ph), 0.7f);
            v = 0.62f * (low - high) * up * clampf(u * 30, 0, 1) * (1 - 0.35f * u);
        } else {                                /* the fence shut: three wooden bells going up; round one's own dots: down */
            static const float UP[3] = {523.25f, 783.99f, 1046.5f}, DOWN[3] = {392.0f, 311.13f, 220.0f};
            const float *F = s == DSA_SND_LOST ? DOWN : UP;
            for (int k = 0; k < 3; k++) {
                float q = t - (s == DSA_SND_LOST ? 0.13f : 0.085f) * k;
                if (q > 0) v += 0.24f * (sinf(2 * ART_PI * F[k] * q) + 0.3f * sinf(2 * ART_PI * 3.93f * F[k] * q) *
                                         expf(-22 * q)) * expf(-6.5f * q) * clampf(q * 500, 0, 1);
            }
        }
        c[i] = clampf(v, -1, 1) * clampf((n - i) / 400.0f, 0, 1);
    }
    clip[s] = c;
    len[s] = n;
}

void dsa_sound(int s, float volume, float pitch, int delay_ms)
{
    if (ui_replaying()) return;
    if (!clip[s]) synth(s);
    if (clip[s]) snd_play_own(clip[s], len[s], volume, pitch, delay_ms);
}
