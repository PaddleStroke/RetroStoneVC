/*
 * Cutlass and Choose's pictures and sounds (fairshares_art.h), drawn and played by code.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/fairshares_art.h"
#include "shell.h"

static const uint8_t INK[3] = {52, 32, 26}, GOLD[3] = {250, 200, 70}, GOLD_D[3] = {206, 142, 36}, GOLD_L[3] = {255, 236, 160},
                     SILVER[3] = {208, 214, 222}, SILVER_D[3] = {146, 154, 168}, WHITE[3] = {255, 253, 246},
                     PAPER[3] = {240, 218, 168}, PAPER_D[3] = {202, 164, 104}, RED[3] = {206, 48, 42},
                     WOOD[3] = {158, 100, 54}, WOOD_D[3] = {112, 68, 38}, IRON[3] = {92, 94, 106}, SKIN[3] = {246, 200, 160};
#define LINE 0.03f

/* ---- shapes painted one colour at a time ------------------------------------------------------------------------------ */
typedef struct { uint8_t *o; int s; } sheet;

static void done(const sheet *p, art_fig *f, const uint8_t c[3], const uint8_t *ink, float light)
{
    art_fig_paint(p->o, p->s, f, c, ink, ink ? LINE : 0, light);
}

static void oval(const sheet *p, const uint8_t c[3], const uint8_t *ink, float light, float x, float y, float rx, float ry)
{
    art_fig *f = art_fig_new();
    art_ellipse(f, ART_PART, x, y, rx, ry);
    done(p, f, c, ink, light);
}

static void shape(const sheet *p, const uint8_t c[3], const uint8_t *ink, float light, const float *xy, int n)
{
    art_fig *f = art_fig_new();
    art_poly(f, ART_PART, xy, n);
    done(p, f, c, ink, light);
}

/* a closed smooth line through n points */
static void blob(const sheet *p, const uint8_t c[3], const uint8_t *ink, float light, const float *xy, int n)
{
    float q[2 * 8 * 24];
    if (n > 24) n = 24;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 8; k++) {
            float t = k / 8.0f;
            for (int d = 0; d < 2; d++) {
                float a = xy[2 * ((i + n - 1) % n) + d], b = xy[2 * i + d], e = xy[2 * ((i + 1) % n) + d], g = xy[2 * ((i + 2) % n) + d];
                q[2 * (8 * i + k) + d] = 0.5f * (2 * b + (e - a) * t + (2 * a - 5 * b + 4 * e - g) * t * t + (3 * b - a - 3 * e + g) * t * t * t);
            }
        }
    shape(p, c, ink, light, q, 8 * n);
}

static void band(const sheet *p, const uint8_t c[3], float x0, float y0, float x1, float y1, float wd)   /* round ends */
{
    art_fig *f = art_fig_new();
    art_band(f, ART_PART, x0, y0, x1, y1, wd);
    art_ellipse(f, ART_PART, x0, y0, wd / 2, wd / 2);
    art_ellipse(f, ART_PART, x1, y1, wd / 2, wd / 2);
    done(p, f, c, NULL, 0);
}

static void arc(const sheet *p, const uint8_t c[3], float x, float y, float r0, float r1, float a0, float a1)
{
    art_fig *f = art_fig_new();
    art_arc(f, ART_PART, x, y, r0, r1, a0, a1);
    done(p, f, c, NULL, 0);
}

/* ---- the treasures ------------------------------------------------------------------------------------------------------ */
static void coin(const sheet *p)
{
    oval(p, SILVER_D, INK, 0.2f, 0.5f, 0.53f, 0.36f, 0.36f);
    oval(p, SILVER, INK, 0.3f, 0.5f, 0.49f, 0.36f, 0.36f);
    arc(p, SILVER_D, 0.5f, 0.49f, 0.265f, 0.295f, 0, 360);
    arc(p, WHITE, 0.5f, 0.49f, 0.3f, 0.33f, 190, 260);
}

static void bar_of_gold(const sheet *p)
{
    static const float top[] = {0.25f, 0.27f, 0.75f, 0.27f, 0.83f, 0.45f, 0.17f, 0.45f};
    static const float front[] = {0.17f, 0.45f, 0.83f, 0.45f, 0.92f, 0.78f, 0.08f, 0.78f};
    shape(p, GOLD_L, INK, 0.1f, top, 4);
    shape(p, GOLD, INK, 0.3f, front, 4);
    band(p, GOLD_L, 0.2f, 0.5f, 0.36f, 0.5f, 0.03f);
}

static void crown(const sheet *p)
{
    static const float body[] = {0.12f, 0.8f, 0.06f, 0.34f, 0.29f, 0.53f, 0.5f, 0.2f, 0.71f, 0.53f, 0.94f, 0.34f, 0.88f, 0.8f};
    shape(p, GOLD, INK, 0.3f, body, 7);
    static const float X[3] = {0.07f, 0.5f, 0.93f}, Y[3] = {0.31f, 0.17f, 0.31f};
    for (int i = 0; i < 3; i++) oval(p, i == 1 ? RED : (const uint8_t[3]){70, 150, 214}, INK, 0.4f, X[i], Y[i], 0.062f, 0.062f);
    static const float hem[] = {0.115f, 0.85f, 0.125f, 0.7f, 0.875f, 0.7f, 0.885f, 0.85f};
    shape(p, GOLD_D, INK, 0.1f, hem, 4);
}

static void pearl(const sheet *p)               /* in its shell */
{
    static const uint8_t SHELL[3] = {236, 142, 150}, SHELL_D[3] = {206, 100, 116}, PEARL[3] = {248, 246, 250};
    static const float back[] = {0.5f, 0.1f, 0.68f, 0.13f, 0.84f, 0.24f, 0.93f, 0.42f, 0.88f, 0.6f, 0.66f, 0.76f, 0.34f, 0.76f, 0.12f, 0.6f,
                                 0.07f, 0.42f, 0.16f, 0.24f, 0.32f, 0.13f};
    blob(p, SHELL, INK, 0.2f, back, 11);
    for (int i = -2; i <= 2; i++) band(p, SHELL_D, 0.5f + 0.06f * i, 0.62f, 0.5f + 0.155f * i, 0.24f + 0.035f * abs(i), 0.022f);
    static const float lip[] = {0.13f, 0.62f, 0.3f, 0.68f, 0.5f, 0.7f, 0.7f, 0.68f, 0.87f, 0.62f, 0.8f, 0.8f, 0.62f, 0.89f, 0.38f, 0.89f, 0.2f, 0.8f};
    blob(p, SHELL_D, INK, 0.2f, lip, 9);
    int d = (int)(0.56f * p->s);
    uint8_t *t = d > 2 ? malloc((size_t)d * d * 4) : NULL;
    oval(p, INK, NULL, 0, 0.5f, 0.52f, 0.245f, 0.245f);
    if (!t) return;
    art_stone(PEARL, d, t);                     /* (0.45 of its square across) */
    art_blend(p->o, p->s, p->s, t, d, d, (int)(0.5f * p->s - d / 2.0f), (int)(0.515f * p->s - d / 2.0f));
    free(t);
}

static void map_half(const sheet *p, int right) /* torn down its middle: the two halves fit */
{
    static const float TEAR[10] = {0.10f, 0.02f, 0.13f, 0.03f, 0.10f, 0.0f, 0.12f, 0.04f, 0.09f, 0.05f};
    float q[2 * 16];
    int n = 0;
    float in = right ? 0.0f : 0.88f, out = right ? 0.93f : 0.07f;
    q[n++] = out, q[n++] = 0.17f;
    for (int i = 0; i < 10; i++) q[n++] = in + TEAR[i], q[n++] = 0.13f + 0.74f * i / 9;
    q[n++] = out, q[n++] = 0.85f;
    q[n++] = out + (right ? -0.03f : 0.03f), q[n++] = 0.5f;
    shape(p, PAPER, INK, 0.14f, q, n / 2);
    if (right) {
        static const uint8_t SEA[3] = {112, 170, 184};
        for (int i = 0; i < 2; i++) band(p, SEA, 0.24f + 0.1f * i, 0.74f - 0.03f * i, 0.34f + 0.12f * i, 0.74f - 0.03f * i, 0.03f);
        for (int i = 0; i < 2; i++) band(p, PAPER_D, 0.2f + 0.12f * i, 0.42f - 0.02f * i, 0.26f + 0.12f * i, 0.41f - 0.02f * i, 0.045f);
        band(p, RED, 0.5f, 0.27f, 0.76f, 0.53f, 0.085f);
        band(p, RED, 0.76f, 0.27f, 0.5f, 0.53f, 0.085f);
    } else {
        static const uint8_t GREEN[3] = {96, 150, 84};
        static const float isle[] = {0.2f, 0.33f, 0.34f, 0.25f, 0.5f, 0.31f, 0.47f, 0.43f, 0.3f, 0.45f};
        blob(p, GREEN, NULL, 0, isle, 5);
        static const float D[4][4] = {{0.27f, 0.74f, 0.32f, 0.71f}, {0.42f, 0.67f, 0.48f, 0.64f}, {0.58f, 0.58f, 0.64f, 0.54f}, {0.74f, 0.48f, 0.8f, 0.45f}};
        for (int i = 0; i < 4; i++) band(p, PAPER_D, D[i][0], D[i][1], D[i][2], D[i][3], 0.05f);
    }
}

static void medal(const sheet *p, int which)    /* the sun, the moon, the star: a colour each, a ring to hang it by */
{
    static const uint8_t FACE[3][3] = {{238, 116, 44}, {52, 76, 150}, {92, 156, 88}};
    oval(p, GOLD_D, INK, 0.2f, 0.5f, 0.14f, 0.09f, 0.08f);
    oval(p, GOLD, INK, 0.25f, 0.5f, 0.55f, 0.38f, 0.38f);
    oval(p, FACE[which], NULL, 0.25f, 0.5f, 0.55f, 0.3f, 0.3f);
    if (which == 0) {
        art_fig *f = art_fig_new();
        for (int i = 0; i < 8; i++) {
            float a = i * ART_PI / 4, c = cosf(a), s = sinf(a);
            const float ray[] = {0.5f + 0.26f * c, 0.55f + 0.26f * s, 0.5f + 0.13f * c - 0.055f * s, 0.55f + 0.13f * s + 0.055f * c,
                                 0.5f + 0.13f * c + 0.055f * s, 0.55f + 0.13f * s - 0.055f * c};
            art_poly(f, ART_PART, ray, 3);
        }
        art_ellipse(f, ART_PART, 0.5f, 0.55f, 0.125f, 0.125f);
        done(p, f, GOLD_L, NULL, 0);
    } else if (which == 1) {
        float q[2 * 32];
        for (int i = 0; i < 16; i++) {          /* a crescent: its back, then its hollow */
            float a = (60 + 240 * i / 15.0f) * ART_PI / 180, b = (292 - 224 * i / 15.0f) * ART_PI / 180;
            q[2 * i] = 0.53f + 0.225f * cosf(a), q[2 * i + 1] = 0.55f + 0.225f * sinf(a);
            q[32 + 2 * i] = 0.605f + 0.19f * cosf(b), q[33 + 2 * i] = 0.55f + 0.19f * sinf(b);
        }
        shape(p, GOLD_L, NULL, 0, q, 32);
    } else {
        art_fig *f = art_fig_new();
        art_star(f, ART_PART, 0.5f, 0.565f, 0.25f);
        done(p, f, GOLD_L, NULL, 0);
    }
}

static void parrot(const sheet *p)
{
    static const uint8_t GREEN[3] = {62, 172, 82}, GREEN_D[3] = {30, 122, 70}, YELLOW[3] = {250, 210, 74}, BEAK[3] = {244, 158, 58};
    static const float tail[] = {0.36f, 0.66f, 0.56f, 0.76f, 0.38f, 0.97f, 0.2f, 0.95f};
    static const float body[] = {0.45f, 0.08f, 0.66f, 0.1f, 0.74f, 0.27f, 0.72f, 0.5f, 0.68f, 0.72f, 0.5f, 0.86f, 0.34f, 0.78f, 0.27f, 0.56f, 0.3f, 0.3f};
    static const float wing[] = {0.33f, 0.44f, 0.5f, 0.46f, 0.54f, 0.62f, 0.44f, 0.82f, 0.29f, 0.88f, 0.26f, 0.62f};
    static const float beak[] = {0.68f, 0.18f, 0.84f, 0.2f, 0.92f, 0.34f, 0.84f, 0.47f, 0.81f, 0.36f, 0.68f, 0.35f};
    static const float cheek[] = {0.52f, 0.14f, 0.68f, 0.14f, 0.73f, 0.27f, 0.66f, 0.38f, 0.52f, 0.36f, 0.47f, 0.25f};
    shape(p, RED, INK, 0.2f, tail, 4);
    blob(p, GREEN, INK, 0.34f, body, 9);
    blob(p, YELLOW, NULL, 0, cheek, 6);
    blob(p, BEAK, INK, 0.3f, beak, 6);
    blob(p, GREEN_D, INK, 0.2f, wing, 6);
    band(p, RED, 0.37f, 0.76f, 0.46f, 0.66f, 0.055f);
    oval(p, WHITE, INK, 0, 0.61f, 0.24f, 0.065f, 0.065f);
    oval(p, INK, NULL, 0, 0.625f, 0.245f, 0.032f, 0.036f);
}

static void skull(const sheet *p)               /* a curse: a sickly green light round it */
{
    static const uint8_t BONE[3] = {238, 234, 214}, GLOW[3] = {136, 226, 120}, SOCKET[3] = {40, 60, 38};
    static const float head[] = {0.5f, 0.12f, 0.72f, 0.18f, 0.83f, 0.38f, 0.78f, 0.58f, 0.68f, 0.66f, 0.66f, 0.82f, 0.5f, 0.85f, 0.34f, 0.82f,
                                 0.32f, 0.66f, 0.22f, 0.58f, 0.17f, 0.38f, 0.28f, 0.18f};
    uint8_t *t = malloc((size_t)p->s * p->s * 4);
    if (t) {
        art_disc(p->s, GLOW, 0.85f, 1.3f, t);
        art_blend(p->o, p->s, p->s, t, p->s, p->s, 0, 0);
        free(t);
    }
    blob(p, BONE, INK, 0.3f, head, 12);
    for (int i = -1; i <= 1; i += 2) {
        oval(p, SOCKET, NULL, 0, 0.5f + 0.15f * i, 0.45f, 0.105f, 0.115f);
        oval(p, GLOW, NULL, 0, 0.5f + 0.14f * i, 0.46f, 0.036f, 0.044f);
        band(p, SOCKET, 0.5f + 0.055f * i, 0.72f, 0.5f + 0.055f * i, 0.8f, 0.024f);
    }
    static const float nose[] = {0.5f, 0.55f, 0.55f, 0.64f, 0.45f, 0.64f};
    shape(p, SOCKET, NULL, 0, nose, 3);
}

static void box_pic(const sheet *p, int open)
{
    static const float front[] = {0.1f, 0.44f, 0.9f, 0.44f, 0.88f, 0.88f, 0.12f, 0.88f};
    static const float lid[] = {0.1f, 0.47f, 0.11f, 0.29f, 0.2f, 0.18f, 0.8f, 0.18f, 0.89f, 0.29f, 0.9f, 0.47f};
    static const float up[] = {0.1f, 0.44f, 0.05f, 0.12f, 0.95f, 0.12f, 0.9f, 0.44f};
    static const float in[] = {0.15f, 0.44f, 0.12f, 0.18f, 0.88f, 0.18f, 0.85f, 0.44f};
    if (open) shape(p, WOOD_D, INK, 0.2f, up, 4), shape(p, (const uint8_t[3]){70, 38, 30}, NULL, 0, in, 4);
    shape(p, WOOD, INK, 0.25f, front, 4);
    if (!open) shape(p, WOOD, INK, 0.3f, lid, 6);
    for (int i = -1; i <= 1; i += 2) {          /* the irons */
        const float x = 0.5f + 0.27f * i;
        art_fig *f = art_fig_new();
        art_rect(f, ART_PART, x - 0.05f, open ? 0.44f : 0.19f, x + 0.05f, 0.875f);
        done(p, f, IRON, INK, 0.3f);
    }
    if (open) return;
    band(p, INK, 0.12f, 0.465f, 0.88f, 0.465f, 0.022f);
    arc(p, INK, 0.5f, 0.47f, 0.06f, 0.125f, 180, 360);
    arc(p, SILVER, 0.5f, 0.47f, 0.078f, 0.108f, 180, 360);
    art_fig *f = art_fig_new();
    art_rect(f, ART_PART, 0.36f, 0.46f, 0.64f, 0.7f);
    done(p, f, GOLD, INK, 0.3f);
    oval(p, INK, NULL, 0, 0.5f, 0.55f, 0.038f, 0.038f);
    band(p, INK, 0.5f, 0.56f, 0.5f, 0.63f, 0.03f);
}

/* ---- the signs -------------------------------------------------------------------------------------------------------------- */
static void list_pic(const sheet *p)            /* a price list, in white (tinted) */
{
    band(p, WHITE, 0.24f, 0.13f, 0.76f, 0.13f, 0.13f);
    band(p, WHITE, 0.24f, 0.87f, 0.76f, 0.87f, 0.13f);
    for (int i = -1; i <= 1; i += 2) band(p, WHITE, 0.5f + 0.27f * i, 0.13f, 0.5f + 0.27f * i, 0.87f, 0.05f);
    for (int i = 0; i < 3; i++) {
        oval(p, WHITE, NULL, 0, 0.36f, 0.33f + 0.17f * i, 0.05f, 0.05f);
        band(p, WHITE, 0.49f, 0.33f + 0.17f * i, 0.64f, 0.33f + 0.17f * i, 0.055f);
    }
}

static void sack_pic(const sheet *p)
{
    static const uint8_t SACK[3] = {198, 160, 106}, ROPE[3] = {112, 74, 42};
    static const float body[] = {0.42f, 0.3f, 0.58f, 0.3f, 0.78f, 0.5f, 0.86f, 0.74f, 0.74f, 0.91f, 0.26f, 0.91f, 0.14f, 0.74f, 0.22f, 0.5f};
    static const float neck[] = {0.42f, 0.32f, 0.29f, 0.13f, 0.42f, 0.17f, 0.5f, 0.09f, 0.58f, 0.17f, 0.71f, 0.13f, 0.58f, 0.32f};
    shape(p, SACK, INK, 0.2f, neck, 7);
    blob(p, SACK, INK, 0.3f, body, 8);
    band(p, ROPE, 0.4f, 0.31f, 0.6f, 0.31f, 0.06f);
}

/* a cutlass in its own square (its point down) laid on the sheet: x' = along, y' = across, when lying */
static void cutlass(const sheet *p, float k, int lying)
{
    static const uint8_t STEEL[3] = {214, 222, 232}, EDGE[3] = {250, 252, 255};
    float blade[2 * 14], shine[2 * 14];
    int n = 0;
    for (int i = 0; i < 7; i++) {               /* the edge, then its back */
        float t = i / 6.0f;
        blade[2 * n] = 0.5f + k * (0.17f + 0.3f * sinf(t * 1.9f) - 0.42f * t * t * t), blade[2 * n + 1] = 0.27f + 0.7f * t;
        n++;
    }
    for (int i = 6; i >= 0; i--) {
        float t = i / 6.0f;
        blade[2 * n] = 0.5f + k * (-0.2f + 0.26f * sinf(t * 1.7f) - 0.02f * t), blade[2 * n + 1] = 0.27f + 0.7f * t;
        n++;
    }
    memcpy(shine, blade, sizeof shine);
    for (int i = 7; i < 14; i++) shine[2 * i] = blade[2 * (13 - i)] - 0.13f * k;
    float guard[] = {0.5f - 0.62f * k, 0.24f, 0.5f + 0.62f * k, 0.24f, 0.5f + 0.5f * k, 0.295f, 0.5f - 0.5f * k, 0.295f};
    float grip[] = {0.5f - 0.16f * k, 0.07f, 0.5f + 0.16f * k, 0.07f, 0.5f + 0.19f * k, 0.245f, 0.5f - 0.19f * k, 0.245f};
    float *all[] = {blade, shine, guard, grip};
    int len[] = {14, 14, 4, 4};
    if (lying)
        for (int j = 0; j < 4; j++)
            for (int i = 0; i < len[j]; i++) {
                float x = all[j][2 * i];
                all[j][2 * i] = all[j][2 * i + 1], all[j][2 * i + 1] = x;
            }
    shape(p, STEEL, INK, 0.1f, blade, 14);
    shape(p, EDGE, NULL, 0, shine, 14);
    shape(p, WOOD_D, INK, 0.2f, grip, 4);
    shape(p, GOLD, INK, 0.25f, guard, 4);
    oval(p, GOLD, INK, 0.3f, lying ? 0.06f : 0.5f, lying ? 0.5f : 0.06f, lying ? 0.045f : fmaxf(0.2f * k, 0.045f), lying ? fmaxf(0.2f * k, 0.045f) : 0.045f);
}

void fsa_cutlass(int w, int h, uint8_t *o)      /* painted square, its middle kept */
{
    uint8_t *t = calloc((size_t)h * h, 4);
    memset(o, 0, (size_t)w * h * 4);
    if (!t) return;
    sheet p = {t, h};
    cutlass(&p, 0.8f * w / h, 0);
    art_blend(o, w, h, t, h, h, (w - h) / 2, 0);
    free(t);
}

void fsa_paint(int kind, int s, uint8_t *o)
{
    sheet p = {o, s};
    memset(o, 0, (size_t)s * s * 4);
    switch (kind) {
    case FS_COIN: coin(&p); break;
    case FS_BAR: bar_of_gold(&p); break;
    case FS_CROWN: crown(&p); break;
    case FS_PEARL: pearl(&p); break;
    case FS_MAPL:
    case FS_MAPR: map_half(&p, kind == FS_MAPR); break;
    case FS_SUN:
    case FS_MOON:
    case FS_STAR: medal(&p, kind - FS_SUN); break;
    case FS_PARROT: parrot(&p); break;
    case FS_SKULL: skull(&p); break;
    case FSA_SHUT:
    case FSA_OPEN: box_pic(&p, kind == FSA_OPEN); break;
    case FSA_LIST: list_pic(&p); break;
    case FSA_SACK: sack_pic(&p); break;
    case FSA_BLADE: cutlass(&p, 0.22f, 1); break;
    case FSA_MORE:
        band(&p, INK, 0.3f, 0.22f, 0.72f, 0.5f, 0.12f);
        band(&p, INK, 0.72f, 0.5f, 0.3f, 0.78f, 0.12f);
        break;
    case FSA_MAKES:
        band(&p, INK, 0.24f, 0.38f, 0.76f, 0.38f, 0.11f);
        band(&p, INK, 0.24f, 0.62f, 0.76f, 0.62f, 0.11f);
        break;
    case FSA_EYE: {
        static const float lid[] = {0.04f, 0.5f, 0.26f, 0.29f, 0.5f, 0.21f, 0.74f, 0.29f, 0.96f, 0.5f, 0.74f, 0.71f, 0.5f, 0.79f, 0.26f, 0.71f};
        blob(&p, WHITE, INK, 0, lid, 8);
        oval(&p, (const uint8_t[3]){60, 130, 160}, INK, 0, 0.5f, 0.5f, 0.2f, 0.2f);
        oval(&p, INK, NULL, 0, 0.5f, 0.5f, 0.09f, 0.09f);
        break;
    }
    case FSA_REWIND:                            /* "show again", as in alleycats (the circular arrow plays again) */
        for (int i = 0; i < 2; i++) {
            const float t[] = {0.1f + 0.37f * i, 0.5f, 0.5f + 0.37f * i, 0.2f, 0.5f + 0.37f * i, 0.8f};
            shape(&p, WHITE, NULL, 0, t, 3);
        }
        break;
    }
}

/* ---- the captains ---------------------------------------------------------------------------------------------------------- */
void fsa_captain(int player, int s, uint8_t *o)
{
    sheet p = {o, s};
    static const uint8_t BLUE[3] = {48, 88, 158}, BLUE_D[3] = {30, 56, 112}, GREY[3] = {206, 204, 200}, HAIR[3] = {92, 48, 32},
                         ROSE[3] = {232, 150, 122}, TAN[3] = {226, 164, 118};
    memset(o, 0, (size_t)s * s * 4);
    if (!player) {                              /* Scarlet */
        static const float hair[] = {0.16f, 0.4f, 0.5f, 0.2f, 0.84f, 0.4f, 0.88f, 0.7f, 0.8f, 0.92f, 0.5f, 0.8f, 0.2f, 0.92f, 0.12f, 0.7f};
        static const float face[] = {0.5f, 0.24f, 0.74f, 0.32f, 0.78f, 0.56f, 0.67f, 0.8f, 0.5f, 0.89f, 0.33f, 0.8f, 0.22f, 0.56f, 0.26f, 0.32f};
        static const float scarf[] = {0.17f, 0.46f, 0.2f, 0.24f, 0.36f, 0.1f, 0.5f, 0.07f, 0.64f, 0.1f, 0.8f, 0.24f, 0.83f, 0.46f, 0.5f, 0.36f};
        static const float knot[] = {0.8f, 0.4f, 0.97f, 0.42f, 0.94f, 0.56f, 0.87f, 0.51f, 0.88f, 0.66f, 0.78f, 0.56f};
        blob(&p, HAIR, INK, 0.2f, hair, 8);
        blob(&p, SKIN, INK, 0.2f, face, 8);
        shape(&p, RED, INK, 0.2f, knot, 6);
        blob(&p, RED, INK, 0.3f, scarf, 8);
        static const float D[4][2] = {{0.34f, 0.24f}, {0.5f, 0.17f}, {0.5f, 0.3f}, {0.66f, 0.24f}};
        for (int i = 0; i < 4; i++) oval(&p, WHITE, NULL, 0, D[i][0], D[i][1], 0.032f, 0.032f);
        band(&p, INK, 0.24f, 0.42f, 0.76f, 0.56f, 0.03f);
        oval(&p, INK, NULL, 0, 0.62f, 0.53f, 0.105f, 0.095f);
        oval(&p, WHITE, INK, 0, 0.38f, 0.545f, 0.085f, 0.08f);
        oval(&p, INK, NULL, 0, 0.395f, 0.55f, 0.04f, 0.048f);
        oval(&p, ROSE, NULL, 0, 0.32f, 0.67f, 0.05f, 0.035f);
        oval(&p, ROSE, NULL, 0, 0.68f, 0.67f, 0.05f, 0.035f);
        arc(&p, INK, 0.52f, 0.65f, 0.085f, 0.115f, 20, 160);
        arc(&p, GOLD, 0.215f, 0.72f, 0.045f, 0.075f, 0, 360);
    } else {                                    /* Barnacle */
        static const float beard[] = {0.18f, 0.5f, 0.34f, 0.62f, 0.5f, 0.6f, 0.66f, 0.62f, 0.82f, 0.5f, 0.86f, 0.72f, 0.72f, 0.92f, 0.5f, 0.98f, 0.28f, 0.92f, 0.14f, 0.72f};
        static const float face[] = {0.5f, 0.26f, 0.74f, 0.34f, 0.78f, 0.56f, 0.66f, 0.76f, 0.5f, 0.82f, 0.34f, 0.76f, 0.22f, 0.56f, 0.26f, 0.34f};
        static const float hat[] = {0.02f, 0.3f, 0.14f, 0.34f, 0.28f, 0.14f, 0.5f, 0.04f, 0.72f, 0.14f, 0.86f, 0.34f, 0.98f, 0.3f, 0.86f, 0.46f, 0.5f, 0.39f, 0.14f, 0.46f};
        blob(&p, TAN, INK, 0.2f, face, 8);
        blob(&p, GREY, INK, 0.3f, beard, 10);
        for (int i = -1; i <= 1; i++) band(&p, (const uint8_t[3]){164, 162, 162}, 0.5f + 0.15f * i, 0.8f, 0.5f + 0.12f * i, 0.89f, 0.022f);
        blob(&p, BLUE, INK, 0.3f, hat, 10);
        band(&p, GOLD, 0.15f, 0.4f, 0.5f, 0.335f, 0.032f);
        band(&p, GOLD, 0.5f, 0.335f, 0.85f, 0.4f, 0.032f);
        oval(&p, GOLD, BLUE_D, 0.2f, 0.5f, 0.21f, 0.085f, 0.085f);
        for (int i = -1; i <= 1; i += 2) {
            oval(&p, WHITE, INK, 0, 0.5f + 0.13f * i, 0.515f, 0.075f, 0.068f);
            oval(&p, INK, NULL, 0, 0.5f + 0.115f * i, 0.52f, 0.036f, 0.042f);
            band(&p, GREY, 0.5f + 0.2f * i, 0.44f, 0.5f + 0.07f * i, 0.452f, 0.042f);
        }
        static const float tash[] = {0.5f, 0.655f, 0.62f, 0.63f, 0.77f, 0.7f, 0.64f, 0.76f, 0.5f, 0.71f, 0.36f, 0.76f, 0.23f, 0.7f, 0.38f, 0.63f};
        blob(&p, WHITE, INK, 0.1f, tash, 8);
        oval(&p, ROSE, INK, 0.3f, 0.5f, 0.615f, 0.07f, 0.055f);
    }
}

/* ---- the chests ------------------------------------------------------------------------------------------------------------- */
void fsa_chest(int side, int w, int h, float u, uint8_t *o)
{
    static const uint8_t VELVET[2][3] = {{122, 30, 44}, {22, 82, 96}};
    static const uint8_t RIM[3] = {150, 94, 50}, RIM_L[3] = {196, 136, 78}, DARK[3] = {44, 24, 16};
    float b = 0.13f * u, r = 0.14f * u;
    memset(o, 0, (size_t)w * h * 4);
    art_roundrect_put(o, w, h, 0, 0, w, h, r, DARK, 1);
    art_roundrect_put(o, w, h, 1, 1, w - 2, h - 2, r, RIM, 1);
    art_roundrect_put(o, w, h, (int)(0.03f * u) + 1, (int)(0.03f * u) + 1, w - 2 * (int)(0.03f * u) - 2, h - 2 * (int)(0.03f * u) - 2, r * 0.9f, RIM_L, 0.45f);
    art_roundrect_put(o, w, h, (int)b, (int)b, w - 2 * (int)b, h - 2 * (int)b, 0.08f * u, DARK, 1);
    int e = (int)(b + 0.02f * u), W = w - 2 * e, H = h - 2 * e;
    for (int y = 0; y < H; y++)                 /* the velvet: a soft weave, darker under the walls, buttoned */
        for (int x = 0; x < W; x++) {
            float d = fminf(fminf((float)x, (float)(W - x)), fminf(1.4f * y, (float)(H - y))) / (0.4f * u);
            float s = 0.62f + 0.38f * clampf(d, 0, 1), px = x / (0.5f * u), py = y / (0.5f * u);
            s *= 1 + 0.09f * sinf(ART_PI * (px + py)) * sinf(ART_PI * (px - py)) + 0.1f * art_noise(x, y);
            uint8_t *p = o + 4 * ((size_t)(y + e) * w + x + e);
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(VELVET[side][i] * s * 1.12f, 0, 255);
            p[3] = 255;
        }
    float c = 0.36f * u;                        /* the corners' irons, a nail in each */
    for (int i = 0; i < 4; i++) {
        int x = i & 1 ? (int)(w - c) : 0, y = i & 2 ? (int)(h - b) : 0;
        art_roundrect_put(o, w, h, x, y, (int)c, (int)b, 0.05f * u, IRON, 1);
        y = i & 2 ? (int)(h - c) : 0, x = i & 1 ? (int)(w - b) : 0;
        art_roundrect_put(o, w, h, x, y, (int)b, (int)c, 0.05f * u, IRON, 1);
        int n = (int)(0.07f * u);
        art_roundrect_put(o, w, h, (i & 1 ? w - (int)(0.65f * b) : (int)(0.65f * b)) - n / 2, (i & 2 ? h - (int)(0.65f * b) : (int)(0.65f * b)) - n / 2,
                          n, n, n / 2.0f, SILVER, 0.9f);
    }
}

/* ---- the sounds ------------------------------------------------------------------------------------------------------------- */
#define RATE 44100
static void tone(float *b, int n, float t0, float f, float f1, float amp, float decay)   /* f sliding to f1 */
{
    float ph = 0;
    for (int i = (int)(t0 * RATE), j = 0; i < n; i++, j++) {
        float t = (float)j / RATE;
        ph += 2 * ART_PI * (f1 + (f - f1) * expf(-t / 0.03f)) / RATE;
        b[i] += amp * expf(-t / decay) * sinf(ph) * fminf(1, j / 40.0f);
    }
}

static void hiss(float *b, int n, float t0, float amp, float rise, float decay, float k1, float k0)   /* a band of noise */
{
    float l1 = 0, l0 = 0;
    for (int i = (int)(t0 * RATE), j = 0; i < n; i++, j++) {
        float t = (float)j / RATE, e = t < rise ? t / rise : expf(-(t - rise) / decay), v = 2 * art_noise(j, 23);
        l1 += k1 * (v - l1);
        l0 += k0 * (v - l0);
        b[i] += amp * e * (l1 - l0);
    }
}

void fsa_sound(int s, float volume, float pitch, int delay_ms)
{
    static const float LEN[FSS_N] = {0.4f, 0.16f, 0.4f, 0.45f, 0.4f, 0.3f, 0.7f, 0.7f};
    static float *clip[FSS_N];
    if (s < 0 || s >= FSS_N || snd_muted || !snd_ready()) return;
    int n = (int)(LEN[s] * RATE);
    if (!clip[s]) {
        float *b = clip[s] = calloc((size_t)n, sizeof *b);
        if (!b) return;
        switch (s) {
        case FSS_COIN:                          /* two edges of metal */
            for (int i = 0; i < 2; i++) {
                tone(b, n, 0.055f * i, 2637, 2637, 0.2f, 0.09f);
                tone(b, n, 0.055f * i, 4310, 4310, 0.13f, 0.06f);
                tone(b, n, 0.055f * i, 6120, 6120, 0.07f, 0.04f);
            }
            break;
        case FSS_WOOD:
            tone(b, n, 0, 260, 170, 0.5f, 0.03f);
            hiss(b, n, 0, 0.6f, 0.001f, 0.012f, 0.3f, 0.06f);
            break;
        case FSS_CHOP:                          /* the blade through the air, then into the plank */
            hiss(b, n, 0, 0.7f, 0.08f, 0.03f, 0.8f, 0.35f);
            hiss(b, n, 0.11f, 1.1f, 0.001f, 0.02f, 0.5f, 0.06f);
            tone(b, n, 0.11f, 230, 105, 0.7f, 0.05f);
            tone(b, n, 0.115f, 1480, 1460, 0.12f, 0.12f);
            break;
        case FSS_LOCK:                          /* a click, a creak */
            hiss(b, n, 0, 0.8f, 0.001f, 0.006f, 0.8f, 0.3f);
            tone(b, n, 0.05f, 900, 640, 0.25f, 0.02f);
            for (int i = 0; i < 9; i++) tone(b, n, 0.12f + 0.026f * i - 0.0007f * i * i, 330 + 22 * i, 300 + 22 * i, 0.16f, 0.012f);
            break;
        case FSS_PEARL:
            tone(b, n, 0, 1318.5f, 1318.5f, 0.26f, 0.12f);
            tone(b, n, 0, 2637, 2637, 0.1f, 0.06f);
            break;
        case FSS_SQUAWK:
            for (int i = 0; i < 2; i++)
                for (int h = 1; h <= 5; h++) tone(b, n, 0.12f * i, (1250 + 160 * i) * h * 0.6f, (820 + 60 * i) * h * 0.6f, 0.17f / h, 0.045f);
            break;
        case FSS_CURSE:                         /* two low notes that don't agree */
            for (int h = 1; h <= 3; h++) {
                tone(b, n, 0, 146.8f * h, 138.6f * h, 0.34f / h, 0.24f);
                tone(b, n, 0.06f, 155.6f * h, 146.8f * h, 0.26f / h, 0.22f);
            }
            break;
        default:                                /* a map whole, three medals together */
            for (int i = 0; i < 3; i++) {
                static const float F[3] = {784, 987.8f, 1318.5f};
                tone(b, n, 0.08f * i, F[i], F[i], 0.24f, 0.2f);
                tone(b, n, 0.08f * i, 2 * F[i], 2 * F[i], 0.07f, 0.12f);
            }
            break;
        }
    }
    snd_play_own(clip[s], n, volume, pitch, delay_ms);
}
