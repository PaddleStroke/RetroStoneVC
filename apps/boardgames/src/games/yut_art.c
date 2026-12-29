/*
 * Yut's pictures and sounds (yut_art.h).
 * The board: the house's plank, its 29 points inlaid, the three places where a short cut opens lit in red with red
 * arrows on their way, the centre a swirl of three colours, the start corner with its arrow out. The throws have
 * their old names' animals: the pig (1), the dog (2), the sheep (3), the ox (4), the horse (5).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/chess.h"
#include "games/lines.h"
#include "games/yut.h"
#include "games/yut_art.h"
#include "shell.h"

static const uint8_t RED[3] = {186, 52, 40}, BLUE[3] = {38, 84, 142}, GOLD[3] = {232, 176, 62},
                     BONE[3] = {246, 232, 204}, DARK[3] = {58, 36, 24};

void ya_point(int p, float *x, float *y)
{
    const float a = 2.5f, d = 2.5f / 3;
    if (p == 0 || p == YU_START) *x = a, *y = a;
    else if (p <= 5) *x = a, *y = a - p;
    else if (p <= 10) *x = a - (p - 5), *y = -a;
    else if (p <= 15) *x = -a, *y = -a + (p - 10);
    else if (p < 20) *x = -a + (p - 15), *y = a;
    else if (p <= 25) *x = a - (p - 20) * d, *y = -*x;
    else if (p <= 27) *x = *y = -a + (p - 25) * d;
    else *x = *y = (p - 27) * d;
}

void ya_slot(int seat, int k, float *x, float *y)
{
    float u = (k - 1.5f) * YA_SLOT, v = YA_TRAY;
    switch (seat & 3) {
    case 0: *x = u, *y = v; break;
    case 1: *x = v, *y = -u; break;
    case 2: *x = -u, *y = -v; break;
    default: *x = -v, *y = u; break;
    }
}

/* ---- the board --------------------------------------------------------------------------------------------------- */
int ya_board_size(int step, int fr) { return (int)(YA_SPAN * step) + 2 * fr; }

typedef struct { uint8_t *o; int n; float c, s; } canvas;   /* the board's picture: its centre, a step */

static float cx(const canvas *k, float x) { return k->c + x * k->s; }

static void dot(const canvas *k, float x, float y, float r, const uint8_t c[3])
{
    lines_dot(k->o, k->n, cx(k, x), cx(k, y), r * k->s, c);
}

static void line(const canvas *k, float x0, float y0, float x1, float y1, float w, const uint8_t c[3], float a)
{
    lines_band(k->o, k->n, cx(k, x0), cx(k, y0), cx(k, x1), cx(k, y1), w * k->s, c, a);
}

/* an arrow head, its middle at (x, y), pointing along deg (0 right, 90 down), r long; tail: its shaft behind it */
static void arrow(const canvas *k, float x, float y, float deg, float r, float tail, const uint8_t c[3])
{
    float a = deg * ART_PI / 180, dx = cosf(a), dy = sinf(a);
    int w = (int)(2.4f * r * k->s);
    if (tail > 0) line(k, x - (tail + 0.3f * r) * dx, y - (tail + 0.3f * r) * dy, x - 0.3f * r * dx, y - 0.3f * r * dy, 0.4f * r, c, 1);
    art_fig *f = art_fig_new();
    float t[6] = {0.5f + 0.22f * dx, 0.5f + 0.22f * dy, 0.5f - 0.2f * dx - 0.24f * dy, 0.5f - 0.2f * dy + 0.24f * dx,
                  0.5f - 0.2f * dx + 0.24f * dy, 0.5f - 0.2f * dy - 0.24f * dx};
    art_poly(f, ART_PART, t, 3);
    art_style st = art_flat(c, c, 0, 0);
    art_fig_blend(k->o, k->n, k->n, f, &st, (int)(cx(k, x) - w / 2.0f), (int)(cx(k, y) - w / 2.0f), w, 1);
    art_fig_free(f);
}

static void ring_point(const canvas *k, float x, float y, float r, const uint8_t rim[3], const uint8_t in[3])
{
    dot(k, x + 0.02f, y + 0.035f, r + 0.02f, DARK);
    dot(k, x, y, r, rim);
    dot(k, x, y, r - 0.075f, in);
}

/* the centre: three colours swirling */
static void swirl(const canvas *k, float r)
{
    static const uint8_t *const C[3] = {RED, BLUE, GOLD};
    float R = r * k->s;
    for (int y = (int)(k->c - R - 1); y <= (int)(k->c + R + 1); y++)
        for (int x = (int)(k->c - R - 1); x <= (int)(k->c + R + 1); x++) {
            if (x < 0 || y < 0 || x >= k->n || y >= k->n) continue;
            float mix[3] = {0}, cov = 0;
            for (int q = 0; q < 9; q++) {       /* 3 x 3 samples a pixel */
                float dx = x + (q % 3 + 0.5f) / 3 - k->c, dy = y + (q / 3 + 0.5f) / 3 - k->c, d = hypotf(dx, dy) / R;
                if (d > 1) continue;
                float a = atan2f(dy, dx) / (2 * ART_PI) + 0.42f * d + 2;
                const uint8_t *c = C[(int)(3 * (a - floorf(a))) % 3];
                for (int i = 0; i < 3; i++) mix[i] += c[i];
                cov += 1;
            }
            if (cov <= 0) continue;
            uint8_t c[3];
            for (int i = 0; i < 3; i++) c[i] = (uint8_t)(mix[i] / cov);
            lines_mix(k->o + 4 * (y * k->n + x), c, cov / 9);
        }
}

void ya_board(int step, int fr, unsigned trays, uint8_t *o)
{
    int n = ya_board_size(step, fr);
    canvas k = {o, n, n / 2.0f, (float)step};
    static const float SUNK[3] = {0.74f, 0.7f, 0.66f};
    const float a = 2.5f;
    art_plank(n - 2 * fr, n - 2 * fr, fr, o);
    for (int s = 0; s < 4; s++) {               /* the trays of the men waiting */
        if (!(trays >> s & 1)) continue;
        float x0, y0, x1, y1, m = 0.33f;
        ya_slot(s, 0, &x0, &y0);
        ya_slot(s, 3, &x1, &y1);
        float l = cx(&k, fminf(x0, x1) - m), t = cx(&k, fminf(y0, y1) - m);
        art_inlay(o, n, n, l, t, cx(&k, fmaxf(x0, x1) + m) - l, cx(&k, fmaxf(y0, y1) + m) - t, m * step, SUNK,
                  fmaxf(1, 0.03f * step));
    }
    for (int s = 0; s < 4; s++) {               /* the square, its corners rounded by the points on them */
        float x0 = s == 0 || s == 1 ? a : -a, y0 = s == 0 || s == 3 ? a : -a;
        float x1 = s == 0 || s == 3 ? a : -a, y1 = s == 2 || s == 3 ? a : -a;
        line(&k, x0, y0, x1, y1, 0.07f, ART_INK, 1);
    }
    line(&k, a, -a, -a, a, 0.07f, ART_INK, 1);
    line(&k, -a, -a, a, a, 0.07f, ART_INK, 1);
    arrow(&k, a, 0, -90, 0.3f, 0, ART_INK);   /* the way round */
    arrow(&k, 0, -a, 180, 0.3f, 0, ART_INK);
    arrow(&k, -a, 0, 90, 0.3f, 0, ART_INK);
    arrow(&k, 0, a, 0, 0.3f, 0, ART_INK);
    for (int p = 1; p < YU_POINTS; p++) {
        float x, y;
        ya_point(p, &x, &y);
        if (p % 5 == 0 && p <= YU_START) continue;
        if (p != YU_CENTRE) ring_point(&k, x, y, 0.27f, ART_INK, BONE);
    }
    /* the short cuts: red, their arrows on the way they open */
    static const float CUT[3][4] = {{2.5f, -2.5f, 135, 0.75f}, {-2.5f, -2.5f, 45, 0.75f}, {0, 0, 45, 0.72f}};
    for (int i = 0; i < 3; i++) {
        float d = CUT[i][3], dx = cosf(CUT[i][2] * ART_PI / 180), dy = sinf(CUT[i][2] * ART_PI / 180);
        arrow(&k, CUT[i][0] + d * dx, CUT[i][1] + d * dy, CUT[i][2], 0.4f, 0.3f, RED);
    }
    ring_point(&k, a, -a, 0.44f, RED, BONE);
    ring_point(&k, -a, -a, 0.44f, RED, BONE);
    ring_point(&k, -a, a, 0.38f, ART_INK, BONE);
    ring_point(&k, 0, 0, 0.47f, RED, BONE);
    swirl(&k, 0.33f);
    for (int c = 0; c < 2; c++) {               /* the corners' flowers */
        float x = c ? -a : a;
        for (int i = 0; i < 6; i++) dot(&k, x + 0.17f * cosf(i * ART_PI / 3), -a + 0.17f * sinf(i * ART_PI / 3), 0.09f, RED);
        dot(&k, x, -a, 0.09f, GOLD);
    }
    ring_point(&k, a, a, 0.47f, BLUE, BONE);    /* the start, and the way out */
    arrow(&k, a + 0.08f, a + 0.08f, 45, 0.5f, 0.24f, BLUE);
}

/* ---- the mat ----------------------------------------------------------------------------------------------------- */
void ya_mat(int w, int h, int fr, uint8_t *o)
{
    static const uint8_t straw[3] = {216, 186, 124}, cloth[3] = {44, 74, 112};
    int s = (int)fmaxf(4, 0.028f * (w < h ? w : h) + 0.5f), hem = 2 * s;
    art_plank(w - 2 * fr, h - 2 * fr, fr, o);
    for (int y = fr; y < h - fr; y++)
        for (int x = fr; x < w - fr; x++) {
            uint8_t *p = o + 4 * (y * w + x);
            int u = x - fr, v = y - fr, ur = w - fr - 1 - x, vb = h - fr - 1 - y;
            int e = u < ur ? u : ur, f = v < vb ? v : vb, edge = e < f ? e : f;
            const uint8_t *c = edge < hem ? cloth : straw;
            float lit;
            if (edge < hem) {                   /* the hem: a stitch along its middle */
                int along = e < f ? v : u;
                lit = 1 + 0.10f * art_noise(x, y) + (edge == 0 || edge == hem - 1 ? -0.25f : 0);
                if (abs(edge - hem / 2) <= s / 8 && along / s % 2) c = straw;
            } else {                            /* plaited over and under, two by two */
                int cu = u / (2 * s), cv = v / s, over = (cu + cv) & 1;
                float a = (v % s + 0.5f) / s, b = (u % (2 * s) + 0.5f) / (2 * s);
                lit = 0.86f + 0.2f * sinf(ART_PI * a) + (over ? 0.06f : -0.05f) - 0.16f * powf(fabsf(2 * b - 1), 6);
                lit += 0.10f * art_noise(x / 3, y) + 0.06f * (art_hash(cu, cv) - 0.5f);
                if (edge < hem + s) lit -= 0.14f * (1 - (float)(edge - hem) / s);
            }
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(c[i] * lit, 0, 255);
        }
}

/* ---- the sticks -------------------------------------------------------------------------------------------------- */
/* how far outside a stick (x, y) is, pixels (inside: below 0): a bar with rounded ends, m from the picture's edges */
static float stick_out(float x, float y, float w, float len, float m)
{
    float r = 0.42f * w, dx = fabsf(x - w / 2) - (w / 2 - m - r), dy = fabsf(y - len / 2) - (len / 2 - m - r);
    return hypotf(fmaxf(dx, 0), fmaxf(dy, 0)) + fminf(fmaxf(dx, dy), 0) - r;
}

void ya_stick(int face, int w, int len, uint8_t *o)
{
    static const uint8_t pale[3] = {250, 230, 188}, bark[3] = {118, 66, 36};
    for (int y = 0; y < len; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *p = o + 4 * (y * w + x);
            if (face == YA_SHADE) {
                float d = stick_out(x + 0.5f, y + 0.5f, (float)w, (float)len, 0.1f * w) / (0.2f * w);
                p[0] = p[1] = p[2] = 0;
                p[3] = (uint8_t)(110 * ui_ease(clampf(0.5f - d, 0, 1)));
                continue;
            }
            float u = (x + 0.5f) / w * 2 - 1, v = (y + 0.5f) / w, k = (float)len / w;   /* across -1..1; along, in widths */
            float lit, ink = 0;
            const uint8_t *c = face == YA_ROUND ? bark : pale, *mark = face == YA_ROUND ? BONE : RED;
            float grain = sinf(u * 9 + 1.6f * sinf(v * 1.1f) + 3 * art_hash(3, face)) * 0.5f + art_noise(x, y / 6);
            if (face == YA_ROUND) {
                lit = 0.62f + 0.62f * sqrtf(fmaxf(0, 1 - (u + 0.28f) * (u + 0.28f) / 1.75f)) - 0.28f * fmaxf(0, u) + 0.05f * grain;
                for (int i = -1; i <= 1; i++) { /* three crosses cut in the bark */
                    float dv = v - k / 2 - i * 1.25f, a = fmaxf(fabsf(u) * 0.5f, fabsf(dv));
                    float d = fminf(fabsf(u * 0.5f - dv), fabsf(u * 0.5f + dv)) * 0.7071f;
                    if (a < 0.31f) ink = fmaxf(ink, clampf((0.055f - d) * w + 0.5f, 0, 1));
                }
            } else {
                lit = 1 + 0.035f * grain - (fabsf(u) > 0.8f ? 0.3f * (fabsf(u) - 0.8f) / 0.2f : 0);
                if (face == YA_MARKED) {        /* the marked one: a red arrow back at each end, a red band between */
                    for (int i = -1; i <= 1; i++) {
                        float dv = v - k / 2 - i * 0.62f - fabsf(u) * 0.42f + 0.16f;
                        if (fabsf(u) < 0.62f) ink = fmaxf(ink, clampf((0.10f - fabsf(dv)) * w + 0.5f, 0, 1));
                    }
                }
            }
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf((c[i] + (mark[i] - c[i]) * ink) * lit, 0, 255);
            float in = clampf(0.5f - stick_out(x + 0.5f, y + 0.5f, (float)w, (float)len, 0.04f * w), 0, 1);
            if (in < 0.99f)
                for (int i = 0; i < 3; i++) p[i] = (uint8_t)(p[i] * 0.6f);
            p[3] = (uint8_t)(255 * in);
        }
}

/* ---- the men ----------------------------------------------------------------------------------------------------- */
void ya_man(int player, int partner, int size, uint8_t *o)
{
    art_counter(COUNTER_DISC, player, size, o);
    art_style st = art_player[partner >= 0 ? partner : player];
    if (partner < 0) {                          /* its own colour, darker on a pale man, paler on a dark one */
        int dark = art_player_dark(player);
        for (int i = 0; i < 3; i++) {
            float c = st.fill[i];
            st.fill[i] = dark ? c + (244 - c) * 0.72f : c * 0.5f;
        }
    }
    memcpy(st.outer, st.fill, sizeof st.outer);
    for (int i = 0; i < 3; i++) st.inner[i] = st.fill[i] * 0.8f, st.mark[i] = art_player[player].fill[i];
    st.light = 0;
    st.line = 0.012f;
    int s = (int)(0.66f * size);
    uint8_t *h = calloc((size_t)s * s, 4);
    if (!h) return;
    art_piece_style(KNIGHT, &st, s, h);
    art_blend(o, size, size, h, s, s, (size - s) / 2, (size - s) / 2 - size / 50);
    free(h);
}

/* ---- the five throws' animals ------------------------------------------------------------------------------------ */
typedef struct { uint8_t *o; int n; } pen;

static void oval(pen p, const uint8_t c[3], float x, float y, float rx, float ry)
{
    art_fig *f = art_fig_new();
    art_ellipse(f, ART_PART, x, y, rx, ry);
    art_fig_paint(p.o, p.n, f, c, DARK, 0, 0.12f);
}

static void inked(pen p, const uint8_t c[3], float x, float y, float rx, float ry)   /* with its outline */
{
    art_fig *f = art_fig_new();
    art_ellipse(f, ART_PART, x, y, rx, ry);
    art_fig_paint(p.o, p.n, f, c, DARK, fmaxf(0.018f, 1.0f / p.n), 0.25f);
}

/* the shape and its mirror image */
static void both(pen p, const uint8_t c[3], const float *xy, int n)
{
    for (int s = 0; s < 2; s++) {
        float q[24];
        for (int i = 0; i < n; i++) q[2 * i] = s ? 1 - xy[2 * i] : xy[2 * i], q[2 * i + 1] = xy[2 * i + 1];
        art_fig *f = art_fig_new();
        art_poly(f, ART_PART, q, n);
        art_fig_paint(p.o, p.n, f, c, DARK, fmaxf(0.018f, 1.0f / p.n), 0.2f);
    }
}

static void pair(pen p, const uint8_t c[3], float x, float y, float rx, float ry)
{
    oval(p, c, x, y, rx, ry);
    oval(p, c, 1 - x, y, rx, ry);
}

static void eyes(pen p, float x, float y, float r)
{
    pair(p, DARK, x, y, r, 1.15f * r);
    oval(p, BONE, x - 0.3f * r, y - 0.4f * r, 0.35f * r, 0.35f * r);
    oval(p, BONE, 1 - x - 0.3f * r, y - 0.4f * r, 0.35f * r, 0.35f * r);
}

void ya_animal(int v, int size, uint8_t *o)
{
    static const uint8_t ground[YU_THROWS][3] = {{96, 92, 90}, {74, 122, 96}, {58, 104, 156}, {92, 142, 84}, {214, 152, 46}, {182, 54, 44}};
    static const uint8_t pink[3] = {244, 178, 170}, pink2[3] = {226, 134, 132}, tan[3] = {206, 146, 86}, tan2[3] = {140, 88, 50},
                         wool[3] = {250, 246, 236}, face[3] = {92, 76, 70}, ox[3] = {168, 98, 54}, ox2[3] = {236, 206, 170},
                         horn[3] = {246, 236, 212}, horse[3] = {146, 84, 46}, mane[3] = {62, 38, 28};
    pen p = {o, size};
    memset(o, 0, (size_t)size * size * 4);
    oval(p, DARK, 0.5f, 0.5f, 0.495f, 0.495f);
    oval(p, GOLD, 0.5f, 0.5f, 0.475f, 0.475f);
    oval(p, ground[v < 0 || v > 5 ? 0 : v], 0.5f, 0.5f, 0.43f, 0.43f);
    switch (v) {
    case 1: {                                   /* the pig */
        static const float ear[] = {0.24f, 0.16f, 0.46f, 0.26f, 0.27f, 0.44f};
        both(p, pink2, ear, 3);
        inked(p, pink, 0.5f, 0.52f, 0.3f, 0.28f);
        eyes(p, 0.36f, 0.45f, 0.034f);
        inked(p, pink2, 0.5f, 0.6f, 0.13f, 0.095f);
        pair(p, DARK, 0.455f, 0.6f, 0.022f, 0.034f);
        break;
    }
    case 2: {                                   /* the dog, its ears down */
        inked(p, tan, 0.5f, 0.5f, 0.25f, 0.29f);
        static const float ear[] = {0.36f, 0.22f, 0.27f, 0.2f, 0.18f, 0.32f, 0.16f, 0.56f, 0.24f, 0.62f, 0.31f, 0.48f};
        both(p, tan2, ear, 6);
        inked(p, horn, 0.5f, 0.64f, 0.15f, 0.13f);
        eyes(p, 0.4f, 0.45f, 0.034f);
        oval(p, DARK, 0.5f, 0.57f, 0.055f, 0.04f);
        oval(p, pink2, 0.5f, 0.71f, 0.04f, 0.045f);
        break;
    }
    case 3: {                                   /* the sheep in its wool */
        static const float ear[] = {0.34f, 0.44f, 0.17f, 0.42f, 0.13f, 0.5f, 0.22f, 0.55f, 0.34f, 0.52f};
        for (int i = 0; i < 9; i++) {
            float a = i * 2 * ART_PI / 9 - ART_PI / 2;
            inked(p, wool, 0.5f + 0.2f * cosf(a), 0.46f + 0.19f * sinf(a), 0.12f, 0.12f);
        }
        oval(p, wool, 0.5f, 0.46f, 0.23f, 0.22f);
        both(p, face, ear, 5);
        inked(p, face, 0.5f, 0.57f, 0.155f, 0.21f);
        for (int i = -1; i <= 1; i++) oval(p, wool, 0.5f + 0.1f * i, 0.37f - (i ? 0 : 0.02f), 0.085f, 0.075f);
        pair(p, BONE, 0.435f, 0.54f, 0.034f, 0.038f);
        pair(p, DARK, 0.44f, 0.545f, 0.018f, 0.024f);
        pair(p, DARK, 0.475f, 0.7f, 0.013f, 0.018f);
        break;
    }
    case 4: {                                   /* the ox */
        static const float h[] = {0.4f, 0.33f, 0.24f, 0.33f, 0.13f, 0.17f, 0.2f, 0.14f, 0.28f, 0.23f, 0.42f, 0.24f};
        static const float ear[] = {0.32f, 0.36f, 0.16f, 0.37f, 0.13f, 0.45f, 0.3f, 0.46f};
        both(p, horn, h, 6);
        both(p, ox, ear, 4);
        static const float head[] = {0.29f, 0.32f, 0.38f, 0.27f, 0.5f, 0.25f, 0.62f, 0.27f, 0.71f, 0.32f, 0.68f, 0.55f, 0.62f, 0.76f,
                                     0.38f, 0.76f, 0.32f, 0.55f};
        art_fig *f = art_fig_new();
        art_poly(f, ART_PART, head, 9);
        art_fig_paint(o, size, f, ox, DARK, fmaxf(0.018f, 1.0f / size), 0.25f);
        eyes(p, 0.395f, 0.47f, 0.034f);
        inked(p, ox2, 0.5f, 0.69f, 0.18f, 0.115f);
        pair(p, DARK, 0.435f, 0.67f, 0.024f, 0.03f);
        break;
    }
    case 5: {                                   /* the horse, looking left, its mane flying */
        static const float mn[] = {0.5f, 0.15f, 0.68f, 0.17f, 0.8f, 0.3f, 0.86f, 0.5f, 0.84f, 0.72f, 0.68f, 0.6f, 0.52f, 0.34f};
        static const float hd[] = {0.5f, 0.12f, 0.56f, 0.24f, 0.67f, 0.34f, 0.76f, 0.55f, 0.76f, 0.82f, 0.5f, 0.9f, 0.46f, 0.88f, 0.49f, 0.62f,
                                   0.36f, 0.66f, 0.27f, 0.71f, 0.18f, 0.67f, 0.17f, 0.58f, 0.3f, 0.42f, 0.4f, 0.26f, 0.44f, 0.2f};
        art_fig *f = art_fig_new();
        art_poly(f, ART_PART, mn, 7);
        art_fig_paint(o, size, f, mane, DARK, 0, 0.2f);
        f = art_fig_new();
        art_poly(f, ART_PART, hd, 15);
        art_fig_paint(o, size, f, horse, DARK, fmaxf(0.018f, 1.0f / size), 0.3f);
        oval(p, DARK, 0.42f, 0.38f, 0.034f, 0.038f);
        oval(p, BONE, 0.41f, 0.37f, 0.012f, 0.012f);
        oval(p, DARK, 0.225f, 0.6f, 0.017f, 0.02f);
        break;
    }
    default: {                                  /* the step back: an arrow turning round */
        art_fig *f = art_fig_new();
        art_arc(f, ART_PART, 0.52f, 0.52f, 0.15f, 0.24f, -100, 130);
        art_head(f, ART_PART, 0.26f, 0.325f, 180, 0.22f);
        art_rect(f, ART_PART, 0.4f, 0.28f, 0.5f, 0.37f);
        art_fig_paint(o, size, f, BONE, DARK, 0, 0);
        break;
    }
    }
}

/* ---- the sounds -------------------------------------------------------------------------------------------------- */
#define RATE 44100

static void tone(float *b, int n, float t0, float f0, float amp, float decay)
{
    float ph = 0;
    for (int i = (int)(t0 * RATE), j = 0; i < n; i++, j++) {
        ph += 2 * ART_PI * f0 / RATE;
        b[i] += amp * expf(-(float)j / RATE / decay) * sinf(ph) * fminf(1, j / 30.0f);
    }
}

static void tick(float *b, int n, float amp, float decay)
{
    float low = 0;
    for (int j = 0; j < n; j++) {
        low += 0.45f * (art_noise(j, 11) * 2 - low);
        b[j] += amp * expf(-(float)j / RATE / decay) * low;
    }
}

/* a string plucked (a zither's): a burst going round a loop as long as its period, softened at each turn */
static void pluck(float *b, int n, float t0, float f, float amp)
{
    static float loop[512];
    int len = (int)(RATE / f), at = 0;
    if (len > 511) len = 511;
    for (int i = 0; i < len; i++) loop[i] = art_noise(i, 29) * 2;
    for (int i = (int)(t0 * RATE); i < n; i++) {
        int next = at + 1 < len ? at + 1 : 0;
        b[i] += amp * loop[at];
        loop[at] = 0.4975f * (loop[at] + loop[next]);
        at = next;
    }
}

void ya_sound(int s, float volume, float pitch, int delay_ms)
{
    static float *clip[YA_SOUNDS];
    static const float len[YA_SOUNDS] = {0.18f, 0.06f, 1.5f, 0.6f};
    if (s < 0 || s >= YA_SOUNDS || ui_replaying()) return;
    int n = (int)(len[s] * RATE);
    if (!clip[s]) {
        float *b = calloc((size_t)n, sizeof *b);
        if (!b) return;
        switch (s) {
        case YA_CLACK:                          /* a stick of birch on the mat, on another stick */
            tone(b, n, 0, 905, 0.42f, 0.028f);
            tone(b, n, 0, 1490, 0.24f, 0.016f);
            tone(b, n, 0, 2380, 0.10f, 0.009f);
            tick(b, n, 0.9f, 0.007f);
            break;
        case YA_RATTLE:
            tone(b, n, 0, 1180, 0.3f, 0.012f);
            tick(b, n, 0.5f, 0.004f);
            break;
        case YA_CHEER: {                        /* five strings, up: a throw to remember */
            static const float f[5] = {293.7f, 329.6f, 440.0f, 493.9f, 587.3f};
            for (int i = 0; i < 5; i++) pluck(b, n, 0.085f * i, f[i], 0.42f);
            break;
        }
        default:                                /* two men meet: two strings together */
            pluck(b, n, 0, 440.0f, 0.4f);
            pluck(b, n, 0.07f, 659.3f, 0.4f);
            break;
        }
        for (int i = 0; i < 400 && i < n; i++) b[n - 1 - i] *= i / 400.0f;
        clip[s] = b;
    }
    snd_play_own(clip[s], n, volume, pitch, delay_ms);
}
