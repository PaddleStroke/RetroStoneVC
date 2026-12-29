/*
 * Attic Auction's pictures and sounds (goofspiel_art.h).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "art.h"
#include "games/goofspiel_art.h"
#include "shell.h"
#include "text.h"

static const uint8_t INK[3] = {52, 36, 28}, GOLD[3] = {238, 188, 72}, GOLD_D[3] = {150, 100, 26},
                     GOLD_L[3] = {255, 230, 150}, WOOD[3] = {150, 94, 54}, WOOD_D[3] = {104, 62, 36},
                     WHITE[3] = {250, 246, 236}, RED[3] = {198, 62, 50}, BLUE[3] = {62, 108, 176};

/* ---- shapes painted one by one (a unit square, size x size) ------------------------------------------------------ */
typedef struct { uint8_t *o; int s; float line; } pen;

static void done(pen p, art_fig *f, const uint8_t c[3], float light)
{
    art_fig_paint(p.o, p.s, f, c, p.line > 0 ? INK : NULL, p.line, light);
}
static void oval(pen p, const uint8_t c[3], float x, float y, float rx, float ry)
{
    art_fig *f = art_fig_new();
    art_ellipse(f, ART_PART, x, y, rx, ry);
    done(p, f, c, 0.3f);
}
static void poly(pen p, const uint8_t c[3], const float *xy, int n)
{
    art_fig *f = art_fig_new();
    art_poly(f, ART_PART, xy, n);
    done(p, f, c, 0.22f);
}
static void quad(pen p, const uint8_t c[3], float x0, float y0, float x1, float y1)
{
    art_fig *f = art_fig_new();
    art_rect(f, ART_PART, x0, y0, x1, y1);
    done(p, f, c, 0.2f);
}
static void band(pen p, const uint8_t c[3], float x0, float y0, float x1, float y1, float w)
{
    art_fig *f = art_fig_new();
    art_band(f, ART_PART, x0, y0, x1, y1, w);
    done(p, f, c, 0.15f);
}
static void arc(pen p, const uint8_t c[3], float x, float y, float r0, float r1, float a0, float a1)
{
    art_fig *f = art_fig_new();
    art_arc(f, ART_PART, x, y, r0, r1, a0, a1);
    done(p, f, c, 0.25f);
}
/* a closed smooth line through n points */
static void blob(pen p, const uint8_t c[3], const float *xy, int n)
{
    float q[2 * 8 * 24];
    if (n > 24) n = 24;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 8; k++) {
            float t = k / 8.0f;
            for (int d = 0; d < 2; d++) {
                float a = xy[2 * ((i + n - 1) % n) + d], b = xy[2 * i + d], e = xy[2 * ((i + 1) % n) + d],
                      g = xy[2 * ((i + 2) % n) + d];
                q[2 * (8 * i + k) + d] = 0.5f * (2 * b + (e - a) * t + (2 * a - 5 * b + 4 * e - g) * t * t +
                                                 (3 * b - a - 3 * e + g) * t * t * t);
            }
        }
    poly(p, c, q, 8 * n);
}

/* ---- the thirteen things ----------------------------------------------------------------------------------------- */
void gfa_thing(int v, int size, uint8_t *o)
{
    pen p = {o, size, 0.018f}, m = {o, size, 0};    /* with an outline; without */
    memset(o, 0, (size_t)size * size * 4);
    switch (v) {
    case 1: {                                   /* an odd sock, darned */
        static const uint8_t wool[3] = {126, 150, 160}, toe[3] = {188, 84, 66};
        static const float leg[] = {0.44f, 0.16f, 0.6f, 0.14f, 0.76f, 0.16f, 0.76f, 0.4f, 0.75f, 0.62f, 0.68f, 0.74f,
                                    0.5f, 0.82f, 0.3f, 0.87f, 0.17f, 0.8f, 0.17f, 0.68f, 0.3f, 0.62f, 0.42f, 0.55f,
                                    0.45f, 0.4f};
        static const float tip[] = {0.31f, 0.63f, 0.34f, 0.74f, 0.31f, 0.86f, 0.19f, 0.82f, 0.16f, 0.72f, 0.21f, 0.66f};
        blob(p, wool, leg, 13);
        blob(p, toe, tip, 6);
        quad(p, toe, 0.43f, 0.13f, 0.77f, 0.22f);
        band(m, WHITE, 0.455f, 0.3f, 0.75f, 0.3f, 0.045f);
        band(m, WHITE, 0.455f, 0.41f, 0.75f, 0.41f, 0.045f);
        quad(p, GOLD, 0.53f, 0.55f, 0.65f, 0.67f);
        for (int i = 0; i < 3; i++) band(m, INK, 0.55f + 0.04f * i, 0.53f, 0.55f + 0.04f * i, 0.57f, 0.012f);
        for (int i = 0; i < 3; i++) band(m, INK, 0.55f + 0.04f * i, 0.65f, 0.55f + 0.04f * i, 0.69f, 0.012f);
        break;
    }
    case 2: {                                   /* a chipped mug */
        static const uint8_t clay[3] = {92, 156, 146}, in[3] = {58, 98, 96};
        static const float body[] = {0.2f, 0.3f, 0.66f, 0.3f, 0.64f, 0.78f, 0.58f, 0.84f, 0.28f, 0.84f, 0.22f, 0.78f};
        static const float chip[] = {0.29f, 0.36f, 0.37f, 0.36f, 0.345f, 0.45f, 0.31f, 0.43f};
        static const float crack[] = {0.335f, 0.43f, 0.375f, 0.52f, 0.35f, 0.6f, 0.365f, 0.52f, 0.325f, 0.44f};
        arc(p, clay, 0.67f, 0.54f, 0.1f, 0.17f, -100, 110);
        poly(p, clay, body, 6);
        oval(p, in, 0.43f, 0.3f, 0.23f, 0.07f);
        poly(m, in, chip, 4);
        poly(m, INK, crack, 5);
        quad(m, WHITE, 0.218f, 0.68f, 0.642f, 0.74f);
        break;
    }
    case 3: {                                   /* a rubber duck */
        static const uint8_t yel[3] = {250, 206, 62}, wing[3] = {232, 176, 40}, beak[3] = {232, 108, 44};
        static const float body[] = {0.1f, 0.52f, 0.24f, 0.58f, 0.42f, 0.54f, 0.68f, 0.56f, 0.78f, 0.68f, 0.7f, 0.82f,
                                     0.46f, 0.87f, 0.24f, 0.82f, 0.13f, 0.68f};
        static const float w[] = {0.27f, 0.64f, 0.44f, 0.62f, 0.54f, 0.68f, 0.44f, 0.76f, 0.32f, 0.73f};
        static const float b[] = {0.78f, 0.35f, 0.94f, 0.39f, 0.8f, 0.46f};
        poly(p, beak, b, 3);
        blob(p, yel, body, 9);
        oval(p, yel, 0.63f, 0.38f, 0.19f, 0.19f);
        blob(p, wing, w, 5);
        oval(m, WHITE, 0.7f, 0.34f, 0.045f, 0.05f);
        oval(m, INK, 0.712f, 0.345f, 0.024f, 0.028f);
        break;
    }
    case 4: {                                   /* an umbrella */
        float d[2 * 40];
        int n = 0;
        for (int i = 0; i <= 16; i++) {
            float a = ART_PI * (1 + i / 16.0f);
            d[n++] = 0.5f + 0.42f * cosf(a), d[n++] = 0.52f + 0.36f * sinf(a);
        }
        for (int k = 3; k >= 0; k--)            /* its scallops */
            for (int i = 1; i <= 4; i++) {
                float a = ART_PI * i / 4;
                d[n++] = 0.08f + 0.21f * (k + 0.5f) + 0.105f * cosf(a), d[n++] = 0.52f - 0.05f * sinf(a);
            }
        band(p, WOOD, 0.5f, 0.1f, 0.5f, 0.82f, 0.035f);
        arc(p, WOOD, 0.575f, 0.81f, 0.055f, 0.095f, 0, 180);
        poly(p, RED, d, n / 2);
        static const float l[] = {0.5f, 0.165f, 0.4f, 0.24f, 0.33f, 0.36f, 0.293f, 0.5f, 0.38f, 0.468f, 0.46f, 0.478f,
                                  0.5f, 0.51f, 0.54f, 0.478f, 0.62f, 0.468f, 0.707f, 0.5f, 0.67f, 0.36f, 0.6f, 0.24f};
        poly(m, WHITE, l, 12);
        band(m, RED, 0.5f, 0.17f, 0.5f, 0.505f, 0.014f);
        break;
    }
    case 5: {                                   /* a teapot */
        static const float spout[] = {0.24f, 0.62f, 0.12f, 0.5f, 0.04f, 0.36f, 0.13f, 0.34f, 0.2f, 0.42f, 0.3f, 0.48f};
        arc(p, BLUE, 0.76f, 0.54f, 0.1f, 0.155f, -110, 110);
        blob(p, BLUE, spout, 6);
        oval(p, BLUE, 0.5f, 0.57f, 0.3f, 0.25f);
        oval(p, BLUE, 0.5f, 0.345f, 0.15f, 0.05f);
        oval(p, GOLD, 0.5f, 0.275f, 0.04f, 0.04f);
        quad(p, GOLD, 0.36f, 0.8f, 0.64f, 0.85f);
        for (int i = 0; i < 5; i++) {
            float a = i * 2 * ART_PI / 5 - ART_PI / 2;
            oval(m, WHITE, 0.5f + 0.075f * cosf(a), 0.57f + 0.075f * sinf(a), 0.045f, 0.045f);
        }
        oval(m, GOLD, 0.5f, 0.57f, 0.04f, 0.04f);
        break;
    }
    case 6: {                                   /* a table lamp, lit */
        static const uint8_t shade[3] = {252, 206, 120}, glow[3] = {255, 232, 150}, jade[3] = {70, 138, 108};
        static const float s[] = {0.36f, 0.12f, 0.64f, 0.12f, 0.82f, 0.46f, 0.18f, 0.46f};
        static const float b[] = {0.46f, 0.5f, 0.54f, 0.5f, 0.62f, 0.62f, 0.6f, 0.74f, 0.54f, 0.82f, 0.46f, 0.82f,
                                  0.4f, 0.74f, 0.38f, 0.62f};
        static const float cone[] = {0.2f, 0.46f, 0.8f, 0.46f, 0.92f, 0.62f, 0.08f, 0.62f};
        art_fig *f = art_fig_new();
        art_poly(f, ART_PART, cone, 4);
        art_style st = art_flat(glow, glow, 0, 0);
        art_fig_blend(o, size, size, f, &st, 0, 0, size, 0.4f);
        art_fig_free(f);
        blob(p, jade, b, 8);
        quad(p, WOOD, 0.34f, 0.82f, 0.66f, 0.89f);
        poly(p, shade, s, 4);
        band(m, RED, 0.2f, 0.43f, 0.8f, 0.43f, 0.035f);
        band(m, RED, 0.358f, 0.145f, 0.642f, 0.145f, 0.03f);
        break;
    }
    case 7: {                                   /* an alarm clock */
        static const uint8_t steel[3] = {188, 196, 204};
        band(p, steel, 0.3f, 0.76f, 0.2f, 0.9f, 0.06f);
        band(p, steel, 0.7f, 0.76f, 0.8f, 0.9f, 0.06f);
        arc(p, steel, 0.5f, 0.2f, 0.07f, 0.1f, 180, 360);
        oval(p, GOLD, 0.29f, 0.24f, 0.14f, 0.11f);
        oval(p, GOLD, 0.71f, 0.24f, 0.14f, 0.11f);
        oval(p, RED, 0.5f, 0.55f, 0.34f, 0.34f);
        oval(p, WHITE, 0.5f, 0.55f, 0.26f, 0.26f);
        for (int i = 0; i < 12; i++) {
            float a = i * ART_PI / 6, r0 = i % 3 ? 0.21f : 0.18f;
            band(m, INK, 0.5f + r0 * cosf(a), 0.55f + r0 * sinf(a), 0.5f + 0.235f * cosf(a), 0.55f + 0.235f * sinf(a),
                 0.018f);
        }
        band(m, INK, 0.5f, 0.55f, 0.4f, 0.47f, 0.034f);
        band(m, INK, 0.5f, 0.55f, 0.6f, 0.4f, 0.024f);
        oval(m, RED, 0.5f, 0.55f, 0.03f, 0.03f);
        break;
    }
    case 8: {                                   /* a gramophone */
        static const uint8_t disc[3] = {48, 44, 48};
        static const float horn[] = {0.44f, 0.6f, 0.47f, 0.44f, 0.4f, 0.32f, 0.3f, 0.26f, 0.5f, 0.12f, 0.78f, 0.08f,
                                     0.9f, 0.18f, 0.84f, 0.4f, 0.72f, 0.42f, 0.6f, 0.46f, 0.53f, 0.61f};
        oval(p, disc, 0.4f, 0.655f, 0.28f, 0.06f);
        oval(m, RED, 0.4f, 0.65f, 0.08f, 0.02f);
        poly(p, WOOD, (const float[]){0.12f, 0.69f, 0.8f, 0.69f, 0.86f, 0.9f, 0.06f, 0.9f}, 4);
        band(m, WOOD_D, 0.16f, 0.8f, 0.76f, 0.8f, 0.022f);
        band(p, GOLD_D, 0.8f, 0.79f, 0.92f, 0.79f, 0.03f);
        band(p, GOLD_D, 0.92f, 0.8f, 0.92f, 0.68f, 0.03f);
        blob(p, GOLD, horn, 11);
        art_fig *f = art_fig_new();             /* the horn's mouth */
        float e[2 * 24];
        for (int i = 0; i < 24; i++) {
            float a = i * ART_PI / 12, x = 0.31f * cosf(a), y = 0.13f * sinf(a), c = cosf(-0.12f), s = sinf(-0.12f);
            e[2 * i] = 0.6f + x * c - y * s, e[2 * i + 1] = 0.24f + x * s + y * c;
        }
        art_poly(f, ART_PART, e, 24);
        art_fig_paint(o, size, f, GOLD_L, INK, 0.018f, 0.2f);
        for (int i = 0; i < 24; i++) e[2 * i] = 0.6f + (e[2 * i] - 0.6f) * 0.55f,
                                     e[2 * i + 1] = 0.25f + (e[2 * i + 1] - 0.24f) * 0.5f;
        poly(m, GOLD_D, e, 24);
        break;
    }
    case 9: {                                   /* a violin */
        static const uint8_t varnish[3] = {190, 98, 42};
        static const float body[] = {0.5f, 0.4f, 0.62f, 0.42f, 0.68f, 0.5f, 0.64f, 0.58f, 0.6f, 0.63f, 0.65f, 0.7f,
                                     0.73f, 0.79f, 0.68f, 0.91f, 0.5f, 0.95f, 0.32f, 0.91f, 0.27f, 0.79f, 0.35f, 0.7f,
                                     0.4f, 0.63f, 0.36f, 0.58f, 0.32f, 0.5f, 0.38f, 0.42f};
        blob(p, varnish, body, 16);
        quad(p, INK, 0.465f, 0.16f, 0.535f, 0.64f);
        oval(p, WOOD, 0.5f, 0.1f, 0.055f, 0.055f);
        for (int i = 0; i < 2; i++) {
            float y = 0.17f + 0.06f * i;
            band(p, WOOD_D, 0.4f, y, 0.6f, y, 0.03f);
        }
        quad(p, INK, 0.465f, 0.8f, 0.535f, 0.92f);
        band(p, WHITE, 0.42f, 0.735f, 0.58f, 0.735f, 0.022f);
        for (int i = -1; i <= 1; i++) band(m, WHITE, 0.5f + 0.018f * i, 0.15f, 0.5f + 0.02f * i, 0.82f, 0.007f);
        band(m, INK, 0.39f, 0.67f, 0.37f, 0.8f, 0.018f);
        band(m, INK, 0.61f, 0.67f, 0.63f, 0.8f, 0.018f);
        break;
    }
    case 10: {                                  /* a china vase */
        static const float body[] = {0.42f, 0.14f, 0.58f, 0.14f, 0.57f, 0.27f, 0.7f, 0.38f, 0.77f, 0.54f, 0.69f, 0.72f,
                                     0.6f, 0.86f, 0.4f, 0.86f, 0.31f, 0.72f, 0.23f, 0.54f, 0.3f, 0.38f, 0.43f, 0.27f};
        blob(p, WHITE, body, 12);
        oval(p, BLUE, 0.5f, 0.13f, 0.12f, 0.032f);
        quad(p, BLUE, 0.38f, 0.84f, 0.62f, 0.9f);
        band(m, BLUE, 0.425f, 0.25f, 0.575f, 0.25f, 0.025f);
        band(m, BLUE, 0.345f, 0.77f, 0.655f, 0.77f, 0.025f);
        band(m, BLUE, 0.5f, 0.55f, 0.46f, 0.72f, 0.016f);
        for (int i = 0; i < 6; i++) {
            float a = i * ART_PI / 3;
            oval(m, BLUE, 0.5f + 0.09f * cosf(a), 0.5f + 0.09f * sinf(a), 0.05f, 0.05f);
        }
        oval(m, GOLD, 0.5f, 0.5f, 0.05f, 0.05f);
        oval(m, BLUE, 0.35f, 0.62f, 0.05f, 0.025f);
        oval(m, BLUE, 0.65f, 0.62f, 0.05f, 0.025f);
        break;
    }
    case 11: {                                  /* a painting in a gilt frame */
        static const uint8_t sky[3] = {150, 198, 220}, hill[3] = {92, 146, 84}, far_[3] = {120, 140, 170},
                             sea[3] = {66, 120, 160};
        static const float h1[] = {0.2f, 0.56f, 0.34f, 0.38f, 0.44f, 0.5f, 0.54f, 0.42f, 0.7f, 0.58f, 0.2f, 0.58f};
        static const float h2[] = {0.2f, 0.62f, 0.36f, 0.58f, 0.52f, 0.66f, 0.62f, 0.74f, 0.2f, 0.74f};
        quad(p, GOLD, 0.06f, 0.14f, 0.94f, 0.88f);
        quad(p, GOLD_D, 0.14f, 0.22f, 0.86f, 0.8f);
        quad(m, sky, 0.18f, 0.26f, 0.82f, 0.76f);
        oval(m, GOLD_L, 0.7f, 0.37f, 0.055f, 0.055f);
        poly(m, far_, h1, 6);
        quad(m, sea, 0.18f, 0.575f, 0.82f, 0.76f);
        poly(m, hill, h2, 5);
        band(m, WHITE, 0.62f, 0.64f, 0.76f, 0.64f, 0.02f);
        poly(m, WHITE, (const float[]){0.69f, 0.5f, 0.69f, 0.62f, 0.62f, 0.62f}, 3);
        for (int i = 0; i < 4; i++) oval(p, GOLD_L, i & 1 ? 0.9f : 0.1f, i & 2 ? 0.84f : 0.18f, 0.045f, 0.045f);
        break;
    }
    case 12: {                                  /* a diamond ring */
        static const uint8_t ice[3] = {176, 226, 240}, deep[3] = {112, 180, 212};
        arc(p, GOLD, 0.5f, 0.65f, 0.19f, 0.265f, 0, 360);
        poly(p, GOLD_D, (const float[]){0.4f, 0.36f, 0.6f, 0.36f, 0.56f, 0.46f, 0.44f, 0.46f}, 4);
        poly(p, ice, (const float[]){0.34f, 0.08f, 0.66f, 0.08f, 0.8f, 0.2f, 0.5f, 0.45f, 0.2f, 0.2f}, 5);
        poly(m, deep, (const float[]){0.23f, 0.21f, 0.4f, 0.21f, 0.48f, 0.41f}, 3);
        poly(m, deep, (const float[]){0.6f, 0.21f, 0.77f, 0.21f, 0.52f, 0.41f}, 3);
        poly(m, WHITE, (const float[]){0.4f, 0.105f, 0.6f, 0.105f, 0.6f, 0.19f, 0.4f, 0.19f}, 4);
        for (int i = 0; i < 2; i++) {           /* it sparkles */
            float x = i ? 0.13f : 0.89f, y = i ? 0.42f : 0.36f, r = i ? 0.06f : 0.09f, t = 0.22f * r;
            poly(m, WHITE, (const float[]){x, y - r, x + t, y - t, x + r, y, x + t, y + t, x, y + r, x - t, y + t,
                                           x - r, y, x - t, y - t}, 8);
        }
        break;
    }
    default: {                                  /* the crown */
        static const uint8_t velvet[3] = {150, 34, 52}, gem[3] = {56, 150, 104};
        static const float c[] = {0.12f, 0.78f, 0.06f, 0.3f, 0.29f, 0.52f, 0.5f, 0.16f, 0.71f, 0.52f, 0.94f, 0.3f,
                                  0.88f, 0.78f};
        oval(p, velvet, 0.5f, 0.6f, 0.34f, 0.22f);
        poly(p, GOLD, c, 7);
        quad(p, GOLD_D, 0.1f, 0.72f, 0.9f, 0.87f);
        oval(p, GOLD_L, 0.06f, 0.28f, 0.05f, 0.05f);
        oval(p, GOLD_L, 0.94f, 0.28f, 0.05f, 0.05f);
        oval(p, RED, 0.5f, 0.14f, 0.065f, 0.065f);
        oval(p, RED, 0.5f, 0.795f, 0.055f, 0.05f);
        oval(p, gem, 0.3f, 0.795f, 0.045f, 0.04f);
        oval(p, gem, 0.7f, 0.795f, 0.045f, 0.04f);
        oval(p, BLUE, 0.5f, 0.54f, 0.06f, 0.08f);
        break;
    }
    }
}

/* ---- the cards --------------------------------------------------------------------------------------------------- */
void gfa_number(uint8_t *rgba, int w, int h, float cx, float cy, float hgt, int v, const uint8_t rgb[3])
{
    int d[2] = {v / 10, v % 10}, n = v >= 10 ? 2 : 1, g = (int)ceilf(hgt * 1.3f) | 1;
    uint8_t *b = malloc((size_t)g * g * 4);
    if (!b) return;
    for (int i = 0; i < n; i++) {
        float x = cx + (n == 2 ? (i ? 0.33f : -0.33f) * hgt : 0);
        memset(b, 0, (size_t)g * g * 4);
        text_glyph('0' + d[n == 2 ? i : 1], hgt * 1.36f, 1, rgb, b, g, g);
        art_blend(rgba, w, h, b, g, g, (int)floorf(x - g / 2.0f + 0.5f), (int)floorf(cy - g / 2.0f + 0.5f));
    }
    free(b);
}

static void body(int w, int h, const uint8_t rim[3], const uint8_t c[3], uint8_t *o)
{
    const uint8_t r4[4] = {rim[0], rim[1], rim[2], 255};
    float r = 0.075f * w;
    int e = (int)fmaxf(1, 0.018f * w + 0.5f);
    art_roundrect(w, h, r, r4, o);
    art_roundrect_put(o, w, h, e, e, w - 2 * e, h - 2 * e, r - e, c, 1);
}

static void mix(const uint8_t a[3], const uint8_t b[3], float t, uint8_t *c)
{
    for (int i = 0; i < 3; i++) c[i] = (uint8_t)(a[i] + (b[i] - a[i]) * t);
}

/* a bid: the player's colour, the number as big as it goes */
static void face_bid(int player, int v, int w, int h, uint8_t *o)
{
    const art_style *st = &art_player[player % ART_PLAYERS];
    uint8_t c[3], rim[3], ink[3], in[3];
    for (int i = 0; i < 3; i++) c[i] = (uint8_t)st->fill[i], rim[i] = (uint8_t)st->inner[i], ink[i] = (uint8_t)st->mark[i];
    if (player == 0) mix(c, INK, 0.45f, rim);
    body(w, h, rim, c, o);
    int b = (int)(0.075f * w + 0.5f), t = (int)fmaxf(1, 0.022f * w + 0.5f);
    float n = (w < 52 ? 0.56f : 0.5f) * w;
    if (w >= 40) {
        mix(c, ink, 0.4f, in);
        art_roundrect_put(o, w, h, b, b, w - 2 * b, h - 2 * b, 0.05f * w, in, 1);
        art_roundrect_put(o, w, h, b + t, b + t, w - 2 * (b + t), h - 2 * (b + t), 0.04f * w, c, 1);
    }
    gfa_number(o, w, h, w / 2.0f, h / 2.0f, n, v, ink);
    if (v == 6 || v == 9) art_tint_rect(o, w, h, 0.36f * w, h / 2.0f + 0.62f * n, 0.64f * w, h / 2.0f + 0.7f * n, ink, 1);
}

/* a lot: its thing on a panel (plainer at the bottom of the list, richer at its top), what it is worth on a coin */
static void face_lot(int v, int w, int h, uint8_t *o)
{
    static const uint8_t panel[4][3] = {{196, 200, 190}, {176, 204, 196}, {206, 188, 216}, {236, 206, 150}},
                         paper[3] = {250, 243, 226}, rim[3] = {150, 104, 58};
    int k = v <= 4 ? 0 : v <= 8 ? 1 : v <= 11 ? 2 : 3, b = (int)(0.06f * w + 0.5f), s = (int)(0.8f * w);
    uint8_t *t = malloc((size_t)s * s * 4);
    if (!t) return;
    body(w, h, rim, paper, o);
    art_roundrect_put(o, w, h, b, b, w - 2 * b, (int)(0.76f * h) - b, 0.05f * w, panel[k], 1);
    gfa_thing(v, s, t);
    art_blend(o, w, h, t, s, s, (w - s) / 2, (int)(0.06f * h));
    int d = (int)(0.44f * w) | 1;
    uint8_t *c = realloc(t, (size_t)(d > s ? d : s) * (d > s ? d : s) * 4);
    if (c) t = c;
    if (d <= s || c) {
        gfa_paint(GFA_COIN, d, t);
        art_blend(o, w, h, t, d, d, (w - d) / 2, h - d - (int)(0.035f * w));
        gfa_number(o, w, h, w / 2.0f, h - d / 2.0f - floorf(0.035f * w), 0.5f * d, v, INK);
    }
    free(t);
}

void gfa_face(int card, int w, int h, uint8_t *o)
{
    if (CARD_SUIT(card) < 4) face_bid(CARD_SUIT(card), CARD_RANK(card), w, h, o);
    else face_lot(CARD_RANK(card), w, h, o);
}

int gfa_deck(void)
{
    static const cards_deck_def def = {.aspect = 1.36f, .face = gfa_face};
    static int d = -1;
    if (d < 0) d = cards_deck_add(&def);
    return d < 0 ? DECK_FRENCH : d;
}

void gfa_paint(int kind, int size, uint8_t *o)
{
    pen p = {o, size, 0.03f}, m = {o, size, 0};
    memset(o, 0, (size_t)size * size * 4);
    switch (kind) {
    case GFA_HAMMER: {
        const float d = 0.7071f;                /* the head across the handle's end, at 45 degrees */
        band(p, WOOD, 0.36f, 0.36f, 0.94f, 0.94f, 0.085f);
        band(p, WOOD_D, 0.34f - 0.24f * d, 0.34f + 0.24f * d, 0.34f + 0.24f * d, 0.34f - 0.24f * d, 0.24f);
        for (int i = -1; i <= 1; i += 2) {
            float x = 0.34f + 0.2f * i * d, y = 0.34f - 0.2f * i * d;
            band(p, GOLD, x - 0.03f * d, y + 0.03f * d, x + 0.03f * d, y - 0.03f * d, 0.28f);
        }
        break;
    }
    case GFA_COIN:
        oval(p, GOLD, 0.49f, 0.49f, 0.465f, 0.465f);
        oval(m, GOLD_L, 0.49f, 0.49f, 0.38f, 0.38f);
        break;
    default: {
        static const uint8_t grey[3] = {110, 104, 98};
        oval(m, grey, 0.5f, 0.5f, 0.47f, 0.47f);
        break;
    }
    }
}

/* ---- the sounds -------------------------------------------------------------------------------------------------- */
#define RATE 44100
/* a decaying tone falling (or not) from f0 to f1, from t0 s on */
static void tone(float *b, int n, float t0, float f0, float f1, float amp, float decay)
{
    float ph = 0;
    for (int i = (int)(t0 * RATE), j = 0; i < n; i++, j++) {
        float t = (float)j / RATE, k = expf(-t / decay);
        ph += 2 * ART_PI * (f1 + (f0 - f1) * expf(-t / 0.02f)) / RATE;
        b[i] += amp * k * sinf(ph) * fminf(1, j / 40.0f);
    }
}

static void click(float *b, int n, float t0, float amp, float decay)
{
    float low = 0;
    for (int i = (int)(t0 * RATE), j = 0; i < n; i++, j++) {
        low += 0.35f * (art_noise(j, 7) * 2 - low);
        b[i] += amp * expf(-(float)j / RATE / decay) * low;
    }
}

void gfa_sound(int s, float volume, int delay_ms)
{
    static float *clip[GFA_SOUNDS];
    static const float len[GFA_SOUNDS] = {0.16f, 0.4f, 0.75f, 0.45f, 0.6f};
    if (s < 0 || s >= GFA_SOUNDS || ui_replaying()) return;
    int n = (int)(len[s] * RATE);
    if (!clip[s]) {
        float *b = clip[s] = calloc((size_t)n, sizeof *b);
        if (!b) return;
        switch (s) {
        case GFA_KNOCK:                         /* wood on wood */
            tone(b, n, 0, 620, 410, 0.5f, 0.022f);
            tone(b, n, 0, 1240, 1010, 0.2f, 0.012f);
            click(b, n, 0, 0.8f, 0.006f);
            break;
        case GFA_BANG:                          /* gone! */
            tone(b, n, 0, 420, 150, 0.7f, 0.07f);
            tone(b, n, 0, 900, 560, 0.35f, 0.03f);
            click(b, n, 0, 1.1f, 0.014f);
            break;
        case GFA_WIN:                           /* two bells, up */
            for (int h = 1; h <= 3; h++) {
                tone(b, n, 0, 784.0f * h, 784.0f * h, 0.2f / (h * h), 0.16f);
                tone(b, n, 0.11f, 1046.5f * h, 1046.5f * h, 0.24f / (h * h), 0.22f);
            }
            break;
        case GFA_LOSE:                          /* the lot goes to the rival: two dull notes, down */
            for (int h = 1; h <= 2; h++) {
                tone(b, n, 0, 330.0f * h, 330.0f * h, 0.3f / (h * h), 0.09f);
                tone(b, n, 0.15f, 247.0f * h, 233.0f * h, 0.34f / (h * h), 0.13f);
            }
            break;
        default:                                /* a tie: the same low note twice */
            for (int h = 1; h <= 3; h++) {
                tone(b, n, 0, 233.0f * h, 233.0f * h, 0.3f / h, 0.07f);
                tone(b, n, 0.15f, 233.0f * h, 233.0f * h, 0.3f / h, 0.1f);
            }
            break;
        }
    }
    snd_play_own(clip[s], n, volume, 1, delay_ms);
}
