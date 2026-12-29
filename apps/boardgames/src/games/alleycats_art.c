/*
 * Midnight Mackerel's pictures and sounds (alleycats_art.h), drawn and played by code.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/alleycats_art.h"
#include "games/pzkit.h"

static const uint8_t INK[3] = {38, 28, 34}, WHITE[3] = {252, 248, 238}, PINK[3] = {236, 140, 134},
                     GOLD[3] = {250, 204, 84}, FISH[3] = {132, 178, 200}, FISH_D[3] = {58, 92, 128},
                     CARDBOARD[3] = {206, 160, 104}, CARDBOARD_D[3] = {160, 114, 68}, RED[3] = {214, 62, 48};

typedef struct {
    uint8_t fur[3], mark[3], bib[3], ink[3], eye[3], ear[3];
    float wide;                                 /* how stout */
} coat;
static const coat COAT[2] = {
    {{246, 214, 164}, {224, 134, 62}, {255, 246, 228}, {84, 48, 34}, {104, 160, 84}, {238, 160, 140}, 1.12f},
    {{62, 58, 74}, {44, 40, 54}, {244, 242, 246}, {20, 16, 26}, {196, 226, 74}, {146, 104, 122}, 0.93f},
};

/* ---- the pen: shapes of a unit square, turned and set where they are wanted --------------------------------------- */
typedef struct {
    uint8_t *o;
    int s;
    float x, y, k, deg;                         /* its own square's middle on the picture, its size, its tilt */
} pen;

static void at(const pen *p, float x, float y, float *q)
{
    float a = p->deg * ART_PI / 180, c = cosf(a), s = sinf(a);
    x = (x - 0.5f) * p->k, y = (y - 0.5f) * p->k;
    q[0] = p->x + x * c - y * s;
    q[1] = p->y + x * s + y * c;
}

static void poly(art_fig *f, const pen *p, const float *xy, int n)
{
    float q[2 * 260];
    if (n > 260) n = 260;
    for (int i = 0; i < n; i++) at(p, xy[2 * i], xy[2 * i + 1], q + 2 * i);
    art_poly(f, ART_PART, q, n);
}

static void oval(art_fig *f, const pen *p, float x, float y, float rx, float ry, float deg)
{
    float q[2 * 40], a = deg * ART_PI / 180;
    for (int i = 0; i < 40; i++) {
        float t = 2 * ART_PI * i / 40, u = rx * cosf(t), v = ry * sinf(t);
        q[2 * i] = x + u * cosf(a) - v * sinf(a);
        q[2 * i + 1] = y + u * sinf(a) + v * cosf(a);
    }
    poly(f, p, q, 40);
}

/* a closed smooth line through n points */
static void blob(art_fig *f, const pen *p, const float *xy, int n)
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
    poly(f, p, q, 8 * n);
}

/* a limb: a curve from a to c bent towards b, w0 wide growing to w1, its ends round */
static void limb(art_fig *f, const pen *p, float ax, float ay, float bx, float by, float cx, float cy, float w0, float w1)
{
    enum { N = 18, R = 7 };
    float q[2 * (2 * (N + 1) + 2 * R)];
    int n = 0;
    float dx0 = bx - ax, dy0 = by - ay, dx1 = cx - bx, dy1 = cy - by;
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i <= N; i++) {
            float t = (side ? N - i : i) / (float)N, u = 1 - t, w = (w0 + (w1 - w0) * t) / 2 * (side ? -1 : 1);
            float x = u * u * ax + 2 * u * t * bx + t * t * cx, y = u * u * ay + 2 * u * t * by + t * t * cy;
            float dx = u * dx0 + t * dx1, dy = u * dy0 + t * dy1, l = hypotf(dx, dy) + 1e-6f;
            q[n++] = x - dy / l * w, q[n++] = y + dx / l * w;
        }
        float x = side ? ax : cx, y = side ? ay : cy, w = (side ? w0 : w1) / 2;
        float a = side ? atan2f(-dy0, -dx0) : atan2f(dy1, dx1);
        for (int i = 1; i <= R; i++) {
            float t = a + ART_PI / 2 - ART_PI * i / (R + 1);
            q[n++] = x + w * cosf(t), q[n++] = y + w * sinf(t);
        }
    }
    poly(f, p, q, n / 2);
}

/* the figure painted in one colour, then freed: its outline in ink, its inner lines nearer its own colour */
static void ink(const pen *p, art_fig *f, const uint8_t c[3], const uint8_t line[3], float wd, float light)
{
    art_style st = art_flat(c, line ? line : c, line ? wd : 0, light);
    for (int i = 0; i < 3; i++) st.inner[i] = c[i] + (st.outer[i] - c[i]) * 0.55f;
    art_fig_blend(p->o, p->s, p->s, f, &st, 0, 0, p->s, 1);
    art_fig_free(f);
}

static void dot(const pen *p, const uint8_t c[3], float x, float y, float rx, float ry, float deg)
{
    art_fig *f = art_fig_new();
    oval(f, p, x, y, rx, ry, deg);
    ink(p, f, c, NULL, 0, 0);
}

static void line(const pen *p, const uint8_t c[3], float ax, float ay, float bx, float by, float cx, float cy, float w)
{
    art_fig *f = art_fig_new();
    limb(f, p, ax, ay, bx, by, cx, cy, w, w);
    ink(p, f, c, NULL, 0, 0);
}

/* ---- the cats ----------------------------------------------------------------------------------------------------- */
enum { EYES_CALM, EYES_KEEN, EYES_SHUT, EYES_DIZZY };
#define LINE 0.02f

/* a head in its own unit square, tilted, k wide; look: where the eyes turn (-1..1); its back: no face */
static void head(uint8_t *o, int s, int cat, float x, float y, float k, float deg, int eyes, float look, int open, int back)
{
    const coat *c = &COAT[cat];
    pen p = {o, s, x, y, k, deg};
    float w = 0.36f * (cat ? 0.97f : 1.08f), lw = LINE;
    static const float EAR[2][6] = {{0.17f, 0.44f, 0.19f, 0.05f, 0.45f, 0.24f}, {0.83f, 0.44f, 0.81f, 0.05f, 0.55f, 0.24f}};
    static const float TORN[] = {0.17f, 0.44f, 0.16f, 0.2f, 0.19f, 0.1f, 0.25f, 0.17f, 0.24f, 0.08f, 0.33f, 0.13f, 0.45f, 0.24f};
    static const float NICK[] = {0.83f, 0.44f, 0.845f, 0.28f, 0.79f, 0.25f, 0.835f, 0.2f, 0.81f, 0.03f, 0.55f, 0.24f};
    art_fig *f = art_fig_new();
    if (cat) poly(f, &p, EAR[0], 3), poly(f, &p, NICK, 6);
    else poly(f, &p, TORN, 7), poly(f, &p, EAR[1], 3);
    ink(&p, f, c->fur, c->ink, lw, 0.2f);
    if (!back)
        for (int i = 0; i < 2; i++) {
            float m = i ? 1 : -1;
            const float in[] = {0.5f + m * 0.285f, 0.36f, 0.5f + m * 0.275f, 0.16f, 0.5f + m * 0.13f, 0.27f};
            f = art_fig_new();
            poly(f, &p, in, 3);
            ink(&p, f, c->ear, NULL, 0, 0);
        }
    const float skull[] = {0.5f, 0.2f, 0.5f + 0.75f * w, 0.29f, 0.5f + w, 0.5f, 0.5f + 1.02f * w, 0.66f, 0.5f + 0.66f * w, 0.82f,
                           0.5f, 0.87f, 0.5f - 0.66f * w, 0.82f, 0.5f - 1.02f * w, 0.66f, 0.5f - w, 0.5f, 0.5f - 0.75f * w, 0.29f};
    f = art_fig_new();
    blob(f, &p, skull, 10);
    ink(&p, f, c->fur, c->ink, lw, 0.32f);
    if (!cat || back)                           /* the tabby's stripes; a sheen on the black */
        for (int i = -1; i <= 1; i++) {
            float x1 = 0.5f + 0.1f * i;
            if (cat && i) continue;
            line(&p, c->mark, x1, 0.235f + 0.02f * abs(i), x1, 0.3f, x1 - 0.015f * i, back ? 0.5f : 0.37f, 0.05f);
        }
    if (back) return;
    if (!cat)
        for (int i = -1; i <= 1; i += 2) {
            line(&p, c->mark, 0.5f + i * 0.385f, 0.55f, 0.5f + i * 0.34f, 0.565f, 0.5f + i * 0.3f, 0.56f, 0.035f);
            line(&p, c->mark, 0.5f + i * 0.38f, 0.64f, 0.5f + i * 0.34f, 0.645f, 0.5f + i * 0.3f, 0.63f, 0.035f);
        }
    if (eyes == EYES_SHUT)
        for (int i = -1; i <= 1; i += 2)
            line(&p, cat ? c->eye : c->ink, 0.5f + i * 0.17f - 0.075f, 0.52f, 0.5f + i * 0.17f, 0.42f, 0.5f + i * 0.17f + 0.075f,
                 0.52f, 0.035f);
    else if (eyes == EYES_DIZZY)
        for (int i = -1; i <= 1; i += 2) {
            float ex = 0.5f + i * 0.17f, px = ex, py = 0.48f;
            dot(&p, WHITE, ex, 0.48f, 0.105f, 0.11f, 0);
            for (int j = 1; j <= 16; j++) {     /* a spiral */
                float a = j * 0.75f * i, r = 0.005f * j, qx = ex + r * cosf(a), qy = 0.48f + r * sinf(a);
                line(&p, INK, px, py, (px + qx) / 2, (py + qy) / 2, qx, qy, 0.022f);
                px = qx, py = qy;
            }
        }
    else
        for (int i = -1; i <= 1; i += 2) {
            float ex = 0.5f + i * 0.17f, h = eyes == EYES_KEEN ? 0.115f : 0.1f, px = ex + 0.03f * look;
            dot(&p, c->ink, ex, 0.48f, 0.105f, h + 0.016f, 0);
            dot(&p, cat ? c->eye : WHITE, ex, 0.48f, 0.09f, h, 0);
            if (!cat) dot(&p, c->eye, px, 0.485f, 0.066f, 0.076f, 0);
            dot(&p, INK, px, 0.485f, eyes == EYES_KEEN ? 0.045f : 0.03f, 0.07f, 0);
            dot(&p, WHITE, px - 0.02f, 0.45f, 0.018f, 0.02f, 0);
            if (!cat && eyes == EYES_CALM) {    /* Biscuit has seen it all: heavy lids */
                float lid[2 * 18];
                for (int j = 0; j < 18; j++) {
                    float a = ART_PI + 0.12f * i + j * ART_PI / 17;
                    lid[2 * j] = ex + 0.112f * cosf(a), lid[2 * j + 1] = 0.455f + 0.105f * sinf(a);
                }
                f = art_fig_new();
                poly(f, &p, lid, 18);
                ink(&p, f, (const uint8_t[3]){236, 192, 138}, NULL, 0, 0);
                line(&p, c->ink, ex - 0.105f, 0.45f + 0.012f * i, ex, 0.445f, ex + 0.105f, 0.45f - 0.012f * i, 0.02f);
            }
            if (eyes == EYES_KEEN)              /* a brow */
                line(&p, cat ? c->mark : c->ink, ex + i * 0.1f, 0.34f, ex, 0.345f, ex - i * 0.09f, 0.395f, 0.028f);
        }
    f = art_fig_new();                          /* the muzzle */
    oval(f, &p, 0.44f, 0.685f, 0.1f, 0.075f, 0);
    oval(f, &p, 0.56f, 0.685f, 0.1f, 0.075f, 0);
    ink(&p, f, c->bib, NULL, 0, 0.1f);
    if (open) {
        dot(&p, INK, 0.5f, 0.755f, 0.062f, 0.065f, 0);
        dot(&p, PINK, 0.5f, 0.785f, 0.04f, 0.032f, 0);
    } else {
        line(&p, INK, 0.5f, 0.68f, 0.49f, 0.745f, 0.42f, 0.725f, 0.018f);
        line(&p, INK, 0.5f, 0.68f, 0.51f, 0.745f, 0.58f, 0.725f, 0.018f);
    }
    const float nose[] = {0.455f, 0.605f, 0.545f, 0.605f, 0.5f, 0.665f};
    f = art_fig_new();
    blob(f, &p, nose, 3);
    ink(&p, f, PINK, NULL, 0, 0);
    for (int i = -1; i <= 1; i += 2)            /* whiskers */
        for (int j = 0; j < 2; j++)
            line(&p, cat ? c->bib : c->ink, 0.5f + i * 0.17f, 0.67f + 0.04f * j, 0.5f + i * 0.32f, 0.655f + 0.05f * j,
                 0.5f + i * 0.47f, 0.63f + 0.1f * j, 0.01f);
}

/* the same where the pen is */
static void face(const pen *p, int cat, float x, float y, float k, float deg, int eyes, float look, int open, int back)
{
    float q[2];
    at(p, x, y, q);
    head(p->o, p->s, cat, q[0], q[1], k * p->k, deg, eyes, look, open, back);
}

static void tail(const pen *p, int cat, float ax, float ay, float bx, float by, float cx, float cy)
{
    const coat *c = &COAT[cat];
    float w = cat ? 0.06f : 0.085f;
    art_fig *f = art_fig_new();
    limb(f, p, ax, ay, bx, by, cx, cy, w, w * 1.1f);
    ink(p, f, c->fur, c->ink, LINE, 0.2f);
    float q = 0.86f, x = (1 - q) * (1 - q) * ax + 2 * q * (1 - q) * bx + q * q * cx,
          y = (1 - q) * (1 - q) * ay + 2 * q * (1 - q) * by + q * q * cy;
    line(p, cat ? c->bib : c->mark, x, y, (x + cx) / 2, (y + cy) / 2, cx, cy, w * 0.86f);   /* its tip */
}

static void legs(const pen *p, int cat, const float *xy, int n, float w)   /* n legs: hip x, y, knee, foot */
{
    const coat *c = &COAT[cat];
    for (int i = 0; i < n; i++, xy += 6) {
        art_fig *f = art_fig_new();
        limb(f, p, xy[0], xy[1], xy[2], xy[3], xy[4], xy[5], w * 1.25f, w);
        ink(p, f, c->fur, c->ink, LINE, 0.15f);
        dot(p, cat && i % 2 == 0 ? c->fur : c->bib, xy[4], xy[5] + 0.004f, w * 0.42f, w * 0.34f, 0);
    }
}

static void trunk(const pen *p, int cat, float x, float y, float rx, float ry, float deg)
{
    const coat *c = &COAT[cat];
    art_fig *f = art_fig_new();
    oval(f, p, x, y, rx * (cat ? 1 : 1.04f), ry * c->wide, deg);
    ink(p, f, c->fur, c->ink, LINE, 0.34f);
    if (cat) return;
    float a = deg * ART_PI / 180;
    for (int i = -1; i <= 1; i++) {             /* the tabby's back */
        float u = i * 0.42f * rx, v = -0.8f * ry * c->wide, h = 0.75f * ry;
        float x0 = x + u * cosf(a) - v * sinf(a), y0 = y + u * sinf(a) + v * cosf(a);
        line(p, c->mark, x0, y0, x0 + 0.01f, y0 + h / 2, x0 - 0.02f, y0 + h, 0.045f);
    }
}

static void box_over(const pen *p, int cat)     /* the cardboard box, two eyes in its handle */
{
    static const float front[] = {0.12f, 0.36f, 0.84f, 0.36f, 0.88f, 0.94f, 0.07f, 0.94f};
    static const float top[] = {0.2f, 0.2f, 0.77f, 0.2f, 0.84f, 0.36f, 0.12f, 0.36f};
    static const float tape[] = {0.455f, 0.2f, 0.545f, 0.2f, 0.555f, 0.36f, 0.555f, 0.47f, 0.445f, 0.47f, 0.445f, 0.36f};
    const coat *c = &COAT[cat];
    tail(p, cat, 0.86f, 0.88f, 0.99f, 0.92f, 0.95f, 0.7f);
    art_fig *f = art_fig_new();
    poly(f, p, top, 4);
    ink(p, f, CARDBOARD_D, INK, LINE, 0.1f);
    f = art_fig_new();
    poly(f, p, front, 4);
    ink(p, f, CARDBOARD, INK, LINE, 0.16f);
    f = art_fig_new();
    poly(f, p, tape, 6);
    ink(p, f, (const uint8_t[3]){232, 206, 158}, NULL, 0, 0);
    f = art_fig_new();
    limb(f, p, 0.32f, 0.62f, 0.5f, 0.62f, 0.68f, 0.62f, 0.19f, 0.19f);
    ink(p, f, INK, NULL, 0, 0);
    for (int i = -1; i <= 1; i += 2) {
        dot(p, cat ? c->eye : WHITE, 0.5f + 0.1f * i, 0.62f, 0.06f, 0.062f, 0);
        if (!cat) dot(p, c->eye, 0.5f + 0.1f * i, 0.625f, 0.045f, 0.05f, 0);
        dot(p, INK, 0.5f + 0.1f * i, 0.625f, 0.022f, 0.046f, 0);
    }
    line(p, CARDBOARD_D, 0.16f, 0.87f, 0.24f, 0.86f, 0.3f, 0.87f, 0.018f);
    line(p, CARDBOARD_D, 0.66f, 0.83f, 0.72f, 0.82f, 0.8f, 0.83f, 0.018f);
}

void aca_mouth(int pose, float *x, float *y)
{
    static const float AT[ACA_POSES][2] = {{0.5f, 0.5f}, {0.76f, 0.565f}, {0.76f, 0.545f}, {0.5f, 0.55f}, {0.5f, 0.26f},
                                           {0.79f, 0.5f}, {0.62f, 0.53f}, {0.48f, 0.52f}, {0.5f, 0.9f}, {0.5f, 0.5f},
                                           {0.5f, 0.8f}};
    *x = AT[pose][0];
    *y = AT[pose][1];
}

void aca_cat(int cat, int pose, int s, uint8_t *o)
{
    const coat *c = &COAT[cat];
    pen p = {o, s, 0.5f, 0.5f, 1, 0};
    float k = c->wide;
    memset(o, 0, (size_t)s * s * 4);
    if (pose == ACA_SIDE || pose == ACA_SIDE2 || pose == ACA_LEAP || pose == ACA_SHOVE)   /* (long: his tail too) */
        p.k = 0.92f, p.x = 0.53f, p.y = 0.53f;
    switch (pose) {
    case ACA_HEAD: head(o, s, cat, 0.5f, 0.52f, 0.98f, 0, EYES_CALM, 0, 0, 0); return;
    case ACA_BOX: box_over(&p, cat); return;
    case ACA_SIT:
    case ACA_HAPPY:
    case ACA_DAZED: {
        int dizzy = pose == ACA_DAZED;
        const float body[] = {0.5f, 0.42f, 0.5f + 0.17f * k, 0.52f, 0.5f + 0.25f * k, 0.74f, 0.5f + 0.23f * k, 0.89f, 0.5f, 0.93f,
                              0.5f - 0.23f * k, 0.89f, 0.5f - 0.25f * k, 0.74f, 0.5f - 0.17f * k, 0.52f};
        if (dizzy) tail(&p, cat, 0.3f, 0.86f, 0.04f, 0.95f, 0.08f, 0.76f);
        else if (pose == ACA_HAPPY) tail(&p, cat, 0.7f, 0.86f, 1.0f, 0.72f, 0.84f, 0.42f);
        else tail(&p, cat, 0.7f, 0.86f, 1.0f, 0.9f, 0.92f, 0.62f);
        art_fig *f = art_fig_new();
        blob(f, &p, body, 8);
        ink(&p, f, c->fur, c->ink, LINE, 0.34f);
        f = art_fig_new();
        oval(f, &p, 0.5f, 0.67f, 0.1f * k, 0.15f, 0);
        ink(&p, f, c->bib, NULL, 0, 0.1f);
        if (!cat)
            for (int i = -1; i <= 1; i += 2)
                for (int j = 0; j < 2; j++)
                    line(&p, c->mark, 0.5f + i * (0.225f + 0.03f * j), 0.65f + 0.09f * j, 0.5f + i * 0.2f, 0.67f + 0.09f * j,
                         0.5f + i * (0.15f + 0.02f * j), 0.665f + 0.09f * j, 0.04f);
        if (dizzy) {                            /* sat down hard, his legs out */
            const float l[] = {0.38f, 0.82f, 0.28f, 0.9f, 0.2f, 0.9f, 0.62f, 0.82f, 0.72f, 0.9f, 0.8f, 0.9f};
            legs(&p, cat, l, 2, 0.105f);
        } else {
            const float l[] = {0.43f, 0.74f, 0.425f, 0.84f, 0.42f, 0.9f, 0.57f, 0.74f, 0.575f, 0.84f, 0.58f, 0.9f};
            legs(&p, cat, l, 2, 0.092f);
        }
        face(&p, cat, 0.5f, dizzy ? 0.37f : 0.345f, 0.62f, dizzy ? 13 : 0,
             dizzy ? EYES_DIZZY : pose == ACA_HAPPY ? EYES_SHUT : EYES_CALM, 0, dizzy || pose == ACA_HAPPY, 0);
        return;
    }
    case ACA_SIDE:
    case ACA_SIDE2: {
        static const float out[] = {0.28f, 0.66f, 0.2f, 0.74f, 0.1f, 0.84f, 0.62f, 0.68f, 0.72f, 0.76f, 0.84f, 0.84f,
                                    0.34f, 0.68f, 0.3f, 0.8f, 0.2f, 0.9f, 0.56f, 0.7f, 0.64f, 0.82f, 0.74f, 0.9f},
                           in[] = {0.28f, 0.66f, 0.3f, 0.8f, 0.42f, 0.86f, 0.62f, 0.68f, 0.6f, 0.8f, 0.5f, 0.86f,
                                   0.32f, 0.68f, 0.3f, 0.82f, 0.36f, 0.91f, 0.6f, 0.7f, 0.62f, 0.8f, 0.58f, 0.91f};
        int two = pose == ACA_SIDE2;
        if (two) tail(&p, cat, 0.22f, 0.56f, 0.02f, 0.5f, 0.1f, 0.22f);
        else tail(&p, cat, 0.22f, 0.58f, 0.0f, 0.6f, 0.03f, 0.36f);
        legs(&p, cat, two ? in : out, 2, 0.085f);
        trunk(&p, cat, 0.44f, two ? 0.6f : 0.63f, two ? 0.25f : 0.29f, two ? 0.155f : 0.135f, -4);
        legs(&p, cat, (two ? in : out) + 12, 2, 0.085f);
        face(&p, cat, 0.72f, two ? 0.42f : 0.44f, 0.5f, 4, EYES_KEEN, 1, 0, 0);
        return;
    }
    case ACA_LEAP: {
        static const float l[] = {0.26f, 0.68f, 0.14f, 0.78f, 0.03f, 0.83f, 0.66f, 0.56f, 0.82f, 0.6f, 0.94f, 0.55f,
                                  0.32f, 0.72f, 0.24f, 0.86f, 0.12f, 0.92f, 0.62f, 0.62f, 0.78f, 0.72f, 0.92f, 0.7f};
        tail(&p, cat, 0.2f, 0.62f, 0.04f, 0.56f, 0.02f, 0.36f);
        legs(&p, cat, l, 2, 0.08f);
        trunk(&p, cat, 0.44f, 0.6f, 0.3f, 0.128f, -16);
        legs(&p, cat, l + 12, 2, 0.08f);
        face(&p, cat, 0.75f, 0.36f, 0.5f, -8, EYES_KEEN, 1, 1, 0);
        return;
    }
    case ACA_SHOVE: {
        static const float back[] = {0.26f, 0.7f, 0.2f, 0.82f, 0.24f, 0.91f, 0.36f, 0.72f, 0.38f, 0.84f, 0.42f, 0.91f};
        tail(&p, cat, 0.2f, 0.64f, 0.0f, 0.62f, 0.05f, 0.34f);
        legs(&p, cat, back, 2, 0.095f);
        trunk(&p, cat, 0.38f, 0.62f, 0.25f, 0.15f, -22);
        art_fig *f = art_fig_new();
        limb(f, &p, 0.48f, 0.64f, 0.66f, 0.74f, 0.84f, 0.6f, 0.1f, 0.125f);
        ink(&p, f, c->fur, c->ink, LINE, 0.15f);
        dot(&p, c->bib, 0.875f, 0.585f, 0.066f, 0.07f, 0);
        for (int i = 0; i < 3; i++)             /* claws */
            line(&p, WHITE, 0.915f, 0.545f + 0.04f * i, 0.94f, 0.54f + 0.045f * i, 0.965f, 0.55f + 0.05f * i, 0.018f);
        face(&p, cat, 0.58f, 0.38f, 0.54f, 6, EYES_KEEN, 1, 1, 0);
        return;
    }
    case ACA_FRONT: {
        static const float l[] = {0.38f, 0.66f, 0.35f, 0.72f, 0.36f, 0.78f, 0.62f, 0.66f, 0.66f, 0.76f, 0.65f, 0.84f,
                                  0.43f, 0.68f, 0.4f, 0.82f, 0.41f, 0.92f, 0.57f, 0.68f, 0.6f, 0.76f, 0.58f, 0.82f};
        tail(&p, cat, 0.6f, 0.46f, 0.86f, 0.36f, 0.78f, 0.08f);
        legs(&p, cat, l, 2, 0.095f);
        art_fig *f = art_fig_new();
        oval(f, &p, 0.5f, 0.58f, 0.19f * k, 0.18f, 0);
        ink(&p, f, c->fur, c->ink, LINE, 0.34f);
        legs(&p, cat, l + 12, 2, 0.1f);
        face(&p, cat, 0.5f, 0.41f, 0.58f, -3, EYES_KEEN, 0, 0, 0);
        return;
    }
    default: {                                  /* ACA_BACK: running away */
        static const float l[] = {0.38f, 0.58f, 0.34f, 0.66f, 0.36f, 0.72f, 0.62f, 0.58f, 0.66f, 0.66f, 0.64f, 0.7f,
                                  0.42f, 0.7f, 0.36f, 0.82f, 0.39f, 0.92f, 0.58f, 0.7f, 0.64f, 0.78f, 0.62f, 0.84f};
        legs(&p, cat, l, 2, 0.09f);
        art_fig *f = art_fig_new();
        oval(f, &p, 0.5f, 0.62f, 0.2f * k, 0.2f, 0);
        ink(&p, f, c->fur, c->ink, LINE, 0.34f);
        if (!cat)
            for (int i = 0; i < 2; i++)
                line(&p, c->mark, 0.41f, 0.66f + 0.07f * i, 0.5f, 0.635f + 0.07f * i, 0.59f, 0.66f + 0.07f * i, 0.035f);
        legs(&p, cat, l + 12, 2, 0.105f);
        tail(&p, cat, 0.54f, 0.74f, 0.9f, 0.7f, 0.84f, 0.3f);
        face(&p, cat, 0.48f, 0.37f, 0.58f, -3, EYES_KEEN, 0, 0, 1);
        return;
    }
    }
}

/* ---- the fish, the marks, the signs --------------------------------------------------------------------------------- */
static void arrow(const pen *p, const uint8_t c[3], float x0, float y0, float x1, float y1, float w)   /* straight */
{
    float dx = x1 - x0, dy = y1 - y0, l = hypotf(dx, dy);
    dx /= l, dy /= l;
    float bx = x1 - dx * 1.7f * w, by = y1 - dy * 1.7f * w, h = 1.6f * w;
    const float q[] = {x0 - dy * w / 2, y0 + dx * w / 2, bx - dy * w / 2, by + dx * w / 2, bx - dy * h, by + dx * h, x1, y1,
                       bx + dy * h, by - dx * h, bx + dy * w / 2, by - dx * w / 2, x0 + dy * w / 2, y0 - dx * w / 2};
    art_fig *f = art_fig_new();
    poly(f, p, q, 7);
    ink(p, f, c, INK, 0.022f, 0.15f);
}

static void fish(const pen *p, int outline)
{
    static const float b[] = {0.95f, 0.5f, 0.82f, 0.37f, 0.6f, 0.31f, 0.36f, 0.38f, 0.21f, 0.48f, 0.21f, 0.53f, 0.36f, 0.62f,
                              0.6f, 0.69f, 0.82f, 0.63f};
    static const float t[] = {0.25f, 0.5f, 0.1f, 0.3f, 0.03f, 0.27f, 0.09f, 0.5f, 0.03f, 0.74f, 0.1f, 0.7f};
    static const float fin[] = {0.66f, 0.34f, 0.52f, 0.2f, 0.4f, 0.24f, 0.42f, 0.37f};
    if (outline) {
        art_fig *f = art_fig_new();
        poly(f, p, t, 6);
        blob(f, p, b, 9);
        ink(p, f, (const uint8_t[3]){104, 116, 128}, NULL, 0, 0);
        pen q = *p;
        q.k *= 0.84f;
        f = art_fig_new();
        blob(f, &q, b, 9);
        ink(p, f, (const uint8_t[3]){62, 70, 80}, NULL, 0, 0);
        return;
    }
    art_fig *f = art_fig_new();
    poly(f, p, t, 6);
    poly(f, p, fin, 4);
    ink(p, f, FISH_D, INK, 0.026f, 0.1f);
    f = art_fig_new();
    blob(f, p, b, 9);
    ink(p, f, FISH, INK, 0.026f, 0.4f);
    static const float belly[] = {0.88f, 0.55f, 0.6f, 0.56f, 0.32f, 0.54f, 0.4f, 0.615f, 0.6f, 0.665f, 0.8f, 0.625f};
    f = art_fig_new();
    blob(f, p, belly, 6);
    ink(p, f, (const uint8_t[3]){232, 242, 244}, NULL, 0, 0);
    for (int i = 0; i < 4; i++)                 /* a mackerel's waves */
        line(p, FISH_D, 0.36f + 0.09f * i, 0.385f - 0.012f * i, 0.4f + 0.09f * i, 0.44f, 0.35f + 0.09f * i, 0.5f, 0.026f);
    line(p, FISH_D, 0.755f, 0.4f, 0.715f, 0.5f, 0.755f, 0.6f, 0.018f);
    dot(p, WHITE, 0.835f, 0.465f, 0.04f, 0.04f, 0);
    dot(p, INK, 0.842f, 0.465f, 0.02f, 0.022f, 0);
}

static void paw(const pen *p, const uint8_t c[3])
{
    dot(p, c, 0.5f, 0.64f, 0.2f, 0.165f, 0);
    dot(p, c, 0.23f, 0.46f, 0.08f, 0.105f, -24);
    dot(p, c, 0.4f, 0.3f, 0.085f, 0.115f, -8);
    dot(p, c, 0.6f, 0.3f, 0.085f, 0.115f, 8);
    dot(p, c, 0.77f, 0.46f, 0.08f, 0.105f, 24);
}

static void burst(const pen *p)                 /* a comic knock */
{
    float q[2 * 20], r[2 * 20];
    for (int i = 0; i < 20; i++) {
        float a = i * ART_PI / 10 + 0.1f, k = i & 1 ? 0.27f : 0.4f + 0.09f * art_hash(i, 3);
        q[2 * i] = 0.5f + k * cosf(a), q[2 * i + 1] = 0.5f + k * sinf(a);
        r[2 * i] = 0.5f + 0.58f * k * cosf(a), r[2 * i + 1] = 0.5f + 0.58f * k * sinf(a);
    }
    art_fig *f = art_fig_new();
    poly(f, p, q, 20);
    ink(p, f, GOLD, INK, 0.026f, 0);
    f = art_fig_new();
    poly(f, p, r, 20);
    ink(p, f, WHITE, NULL, 0, 0);
}

static void crate(const pen *p)
{
    static const uint8_t WOOD[3] = {178, 126, 74}, SLAT[3] = {150, 100, 56}, TOP[3] = {120, 78, 44};
    art_fig *f = art_fig_new();
    static const float top[] = {0.1f, 0.12f, 0.9f, 0.12f, 0.95f, 0.36f, 0.05f, 0.36f};
    poly(f, p, top, 4);
    ink(p, f, TOP, INK, 0.018f, 0.1f);
    for (int i = 0; i < 3; i++) {
        float y = 0.36f + 0.19f * i;
        const float s[] = {0.05f, y, 0.95f, y, 0.95f, y + 0.19f, 0.05f, y + 0.19f};
        f = art_fig_new();
        poly(f, p, s, 4);
        ink(p, f, i & 1 ? SLAT : WOOD, INK, 0.016f, 0.12f);
    }
    for (int i = 0; i < 2; i++) {               /* the corner posts */
        float x = i ? 0.83f : 0.05f;
        const float s[] = {x, 0.36f, x + 0.12f, 0.36f, x + 0.12f, 0.93f, x, 0.93f};
        f = art_fig_new();
        poly(f, p, s, 4);
        ink(p, f, SLAT, INK, 0.016f, 0.12f);
        for (int k = 0; k < 3; k++) dot(p, INK, x + 0.06f, 0.455f + 0.19f * k, 0.014f, 0.014f, 0);
    }
    for (int i = 0; i < 3; i++) line(p, WOOD, 0.24f + 0.26f * i, 0.17f, 0.24f + 0.26f * i, 0.25f, 0.235f + 0.265f * i, 0.32f, 0.05f);
}

void aca_paint(int kind, int s, uint8_t *o)
{
    pen p = {o, s, 0.5f, 0.5f, 1, 0};
    memset(o, 0, (size_t)s * s * 4);
    switch (kind) {
    case ACA_FISH: fish(&p, 0); return;
    case ACA_NOFISH: fish(&p, 1); return;
    case ACA_BURST: burst(&p); return;
    case ACA_CRATE: crate(&p); return;
    case ACA_PAW: paw(&p, WHITE); return;
    case ACA_STAR: {
        art_fig *f = art_fig_new();
        art_star(f, ART_PART, 0.5f, 0.52f, 0.42f);
        ink(&p, f, GOLD, INK, 0.05f, 0.2f);
        return;
    }
    case ACA_SWIPE:                             /* three claws through the air, to the right */
        for (int i = -1; i <= 1; i++) {
            art_fig *f = art_fig_new();
            limb(f, &p, 0.3f - 0.04f * abs(i), 0.16f + 0.05f * i, 0.86f + 0.13f * i, 0.4f, 0.42f + 0.1f * i, 0.88f, 0.02f, 0.075f);
            ink(&p, f, WHITE, INK, 0.016f, 0);
        }
        return;
    case ACA_DISC: dot(&p, WHITE, 0.5f, 0.5f, 0.48f, 0.48f, 0); return;
    case ACA_CROSS: {
        art_fig *f = art_fig_new();
        limb(f, &p, 0.16f, 0.16f, 0.5f, 0.5f, 0.84f, 0.84f, 0.15f, 0.15f);
        limb(f, &p, 0.84f, 0.16f, 0.5f, 0.5f, 0.16f, 0.84f, 0.15f, 0.15f);
        ink(&p, f, RED, WHITE, 0.03f, 0);
        return;
    }
    case ACA_REWIND:
        for (int i = 0; i < 2; i++) {
            const float t[] = {0.1f + 0.37f * i, 0.5f, 0.5f + 0.37f * i, 0.2f, 0.5f + 0.37f * i, 0.8f};
            art_fig *f = art_fig_new();
            poly(f, &p, t, 3);
            ink(&p, f, WHITE, NULL, 0, 0);
        }
        return;
    case ACA_SIGN + AC_NONE:
        for (int i = 0; i < 3; i++) {
            pen q = {o, s, 0.5f + 0.26f * (i - 1), 0.5f + (i == 1 ? -0.14f : 0.1f), 0.42f, 12.0f * (i - 1)};
            float r[2 * 10];
            for (int j = 0; j < 10; j++) {
                float a = -ART_PI / 2 + j * ART_PI / 5, k = j & 1 ? 0.19f : 0.45f;
                r[2 * j] = 0.5f + k * cosf(a), r[2 * j + 1] = 0.5f + k * sinf(a);
            }
            art_fig *f = art_fig_new();
            poly(f, &q, r, 10);
            ink(&q, f, GOLD, INK, 0.02f, 0.2f);
        }
        return;
    case ACA_SIGN + AC_SHOVE: {
        pen q = {o, s, 0.4f, 0.52f, 0.76f, 90};
        art_fig *f = art_fig_new();
        oval(f, &p, 0.4f, 0.52f, 0.31f, 0.3f, 0);
        ink(&p, f, (const uint8_t[3]){246, 176, 96}, INK, 0.022f, 0.25f);
        paw(&q, (const uint8_t[3]){96, 46, 40});
        for (int i = -1; i <= 1; i++)
            line(&p, RED, 0.77f, 0.52f + 0.2f * i, 0.84f, 0.52f + 0.215f * i, 0.93f, 0.52f + 0.24f * i, 0.065f);
        return;
    }
    case ACA_SIGN + AC_HIDE: {
        pen q = {o, s, 0.5f, 0.47f, 0.9f, 0};
        box_over(&q, 1);
        return;
    }
    default:
        if (AC_IS_RUN(kind - ACA_SIGN)) arrow(&p, (const uint8_t[3]){88, 178, 104}, 0.5f, 0.82f, 0.5f, 0.17f, 0.17f);
        else                                    /* a jump: two squares, two arrowheads */
            for (int i = 0; i < 2; i++) {
                float y = 0.13f + 0.36f * i;
                const float h[] = {0.5f, y, 0.86f, y + 0.34f, 0.7f, y + 0.42f, 0.5f, y + 0.23f, 0.3f, y + 0.42f, 0.14f, y + 0.34f};
                art_fig *f = art_fig_new();
                poly(f, &p, h, 6);
                ink(&p, f, (const uint8_t[3]){74, 142, 222}, INK, 0.022f, 0.15f);
            }
        return;
    }
}

void aca_card(int cat, int down, int w, int h, uint8_t *o)
{
    static const uint8_t FACE[2][3] = {{250, 238, 212}, {214, 212, 226}}, BACK[2][3] = {{224, 140, 70}, {70, 66, 88}},
                         EDGE[2][3] = {{188, 108, 48}, {42, 38, 56}};
    float r = 0.14f * w;
    int b = (int)fmaxf(1, 0.05f * w + 0.5f);
    memset(o, 0, (size_t)w * h * 4);
    art_roundrect_put(o, w, h, 0, 0, w, h, r, EDGE[cat], 1);
    art_roundrect_put(o, w, h, b, b, w - 2 * b, h - 2 * b, r - b, down ? BACK[cat] : FACE[cat], 1);
    if (!down) return;
    int d = (int)(0.62f * w);
    uint8_t *t = calloc((size_t)d * d, 4);
    if (!t) return;
    pen p = {t, d, 0.5f, 0.5f, 1, 0};
    paw(&p, cat ? (const uint8_t[3]){112, 106, 134} : (const uint8_t[3]){250, 196, 130});
    art_blend(o, w, h, t, d, d, (w - d) / 2, (h - d) / 2);
    free(t);
}

/* ---- the market at night -------------------------------------------------------------------------------------------- */
static float soft(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }

void aca_market(const ac_map *m, int viewer, float x, float y, float c, int x0, int y0, int x1, int y1, int w, int h,
                uint8_t *o)
{
    float home[2][2];
    for (int q = 0; q < 2; q++) {
        int cell = viewer == 1 ? AC_CELLS - 1 - m->home[q] : m->home[q];
        home[q][0] = cell % AC_W + 0.5f, home[q][1] = cell / AC_W + 0.5f;
    }
    for (int py = y0 < 0 ? 0 : y0; py < y1 && py < h; py++)
        for (int px = x0 < 0 ? 0 : x0; px < x1 && px < w; px++) {
            float u = (px + 0.5f - x) / c, v = (py + 0.5f - y) / c;
            /* cobbles: three rows a square, every other one shifted half a stone */
            float row = floorf(v * 3), sh = ((int)row & 1) ? 0.5f : 0, col = floorf(u * 3 + sh);
            float fu = u * 3 + sh - col - 0.5f, fv = v * 3 - row - 0.5f;
            float wob = 0.05f * (art_hash((int)col + 60, (int)row + 90) - 0.5f);
            float d = powf(powf(fabsf(fu + wob), 4) + powf(fabsf(fv - wob), 4), 0.25f);   /* a rounded square */
            float stone = soft((0.475f - d) / 0.07f), tone = 0.93f + 0.14f * art_hash((int)col + 30, (int)row + 17);
            float lit = 1 + 0.28f * clampf(-(fu + fv), -0.5f, 0.5f) * (d / 0.5f);
            int cu = (int)floorf(u), cv = (int)floorf(v), odd = (cu + cv) & 1;
            float k = (odd ? 0.83f : 1.1f) * tone * lit + 0.02f * art_noise(px, py);
            float rgb[3] = {120 * k, 134 * k, 162 * k};
            for (int i = 0; i < 3; i++) rgb[i] = rgb[i] * stone + (1 - stone) * (i == 2 ? 78 : i ? 62 : 56) * (odd ? 0.8f : 1);
            for (int q = 0; q < 2; q++) {       /* the lamps over the doors */
                float r = hypotf(u - home[q][0], v - home[q][1]) / 2.3f, a = 0.55f * soft(1 - r);
                rgb[0] += a * 116, rgb[1] += a * 74, rgb[2] += a * 6;
            }
            float ed = fminf(fminf(px + 0.5f - x0, x1 - px - 0.5f), fminf(py + 0.5f - y0, y1 - py - 0.5f)) / c;
            float in = 0.72f + 0.28f * soft(ed / 0.3f);   /* the frame's shade */
            uint8_t *p = o + 4 * ((size_t)py * w + px);
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(rgb[i] * in, 0, 255);
            p[3] = 255;
        }
    for (int q = 0; q < 2; q++) {               /* the doorsteps: a stone, a mat, a paw on it */
        static const uint8_t STONE[3] = {206, 198, 186}, EDGE[3] = {116, 106, 104};
        static const uint8_t MAT[2][3] = {{226, 132, 60}, {74, 66, 100}}, HEM[2][3] = {{250, 212, 150}, {164, 156, 200}};
        float hx = x + (home[q][0] - 0.5f) * c, hy = y + (home[q][1] - 0.5f) * c;
        art_roundrect_put(o, w, h, (int)(hx + 0.03f * c), (int)(hy + 0.05f * c), (int)(0.94f * c), (int)(0.92f * c), 0.1f * c, EDGE, 1);
        art_roundrect_put(o, w, h, (int)(hx + 0.03f * c), (int)(hy + 0.03f * c), (int)(0.94f * c), (int)(0.88f * c), 0.1f * c, STONE, 1);
        art_roundrect_put(o, w, h, (int)(hx + 0.1f * c), (int)(hy + 0.12f * c), (int)(0.8f * c), (int)(0.7f * c), 0.08f * c, HEM[q], 1);
        art_roundrect_put(o, w, h, (int)(hx + 0.14f * c), (int)(hy + 0.16f * c), (int)(0.72f * c), (int)(0.62f * c), 0.06f * c, MAT[q], 1);
        int d = (int)(0.5f * c);
        uint8_t *t = d > 3 ? calloc((size_t)d * d, 4) : NULL;
        if (!t) continue;
        pen p = {t, d, 0.5f, 0.5f, 1, 0};
        paw(&p, HEM[q]);
        art_blend(o, w, h, t, d, d, (int)(hx + 0.25f * c), (int)(hy + 0.22f * c));
        free(t);
    }
    for (int i = 0; i < m->nfish; i++) {        /* the fishmonger's trays of ice */
        static const uint8_t RIM[3] = {84, 122, 156}, ICE[3] = {196, 220, 234}, SNOW[3] = {238, 248, 252};
        int cell = viewer == 1 ? AC_CELLS - 1 - m->start[i] : m->start[i];
        float hx = x + (cell % AC_W) * c, hy = y + (cell / AC_W) * c;
        art_roundrect_put(o, w, h, (int)(hx + 0.08f * c), (int)(hy + 0.2f * c), (int)(0.84f * c), (int)(0.64f * c), 0.09f * c, RIM, 1);
        art_roundrect_put(o, w, h, (int)(hx + 0.13f * c), (int)(hy + 0.25f * c), (int)(0.74f * c), (int)(0.54f * c), 0.06f * c, ICE, 1);
        for (int j = 0; j < 14; j++)
            pzk_ball(o, w, h, hx + (0.19f + 0.62f * art_hash(i * 31 + j, 5)) * c, hy + (0.3f + 0.44f * art_hash(j, i + 8)) * c,
                     (0.025f + 0.025f * art_hash(j, 77)) * c, SNOW, 0.9f, 0);
    }
    int s = (int)(1.0f * c);
    uint8_t *t = malloc((size_t)s * s * 4);
    if (!t) return;
    aca_paint(ACA_CRATE, s, t);
    for (int i = 0; i < AC_CELLS; i++) {
        int cell = viewer == 1 ? AC_CELLS - 1 - i : i;
        if (!m->crate[i]) continue;
        float hx = x + (cell % AC_W) * c, hy = y + (cell / AC_W) * c;
        art_tint_rect(o, w, h, hx + 0.1f * c, hy + 0.84f * c, hx + 1.06f * c, hy + 0.99f * c, INK, 0.35f);
        art_blend(o, w, h, t, s, s, (int)hx, (int)(hy + 0.01f * c));
    }
    free(t);
}

/* ---- the sounds ----------------------------------------------------------------------------------------------------- */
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
        float t = (float)j / RATE, e = t < rise ? t / rise : expf(-(t - rise) / decay), v = 2 * art_noise(j, 11);
        l1 += k1 * (v - l1);
        l0 += k0 * (v - l0);
        b[i] += amp * e * (l1 - l0);
    }
}

/* a cat's voice: a throat's buzz through two mouths' resonances that open and close (m, ee, ow) */
static void voice(float *b, int n, float len, const float f0[3], const float f1[3], const float f2[3], float amp)
{
    float ph = 0, y1[2] = {0}, y2[2] = {0};
    for (int i = 0; i < n; i++) {
        float t = (float)i / RATE / len;
        if (t >= 1) break;
        int k = t < 0.4f ? 0 : 1;
        float u = soft(k ? (t - 0.4f) / 0.6f : t / 0.4f);
        float f = f0[k] + (f0[k + 1] - f0[k]) * u, a = f1[k] + (f1[k + 1] - f1[k]) * u, c = f2[k] + (f2[k + 1] - f2[k]) * u;
        ph += f * (1 + 0.012f * sinf(t * len * 2 * ART_PI * 6.5f)) / RATE;
        ph -= floorf(ph);
        float x = 0;
        for (int h = 1; h <= 8; h++) x += sinf(2 * ART_PI * h * ph) / h;
        float in = x * soft(t / 0.12f) * soft((1 - t) / 0.35f), sum = 0.12f * in;
        const float q[2] = {a, c};
        for (int j = 0; j < 2; j++) {           /* a two-pole resonator each */
            float r = expf(-ART_PI * (j ? 160.0f : 110.0f) / RATE), co = 2 * r * cosf(2 * ART_PI * q[j] / RATE);
            float y = (1 - r) * 2.4f * in + co * y1[j] - r * r * y2[j];
            y2[j] = y1[j], y1[j] = y;
            sum += y * (j ? 0.5f : 0.8f);
        }
        b[i] += amp * sum;
    }
}

void aca_sound(int s, float volume, float pitch, int delay_ms)
{
    static const float LEN[ACS_N] = {0.09f, 0.32f, 0.3f, 0.16f, 0.22f, 0.3f, 0.34f, 0.3f, 0.2f, 0.9f, 0.6f, 0.5f};
    static float *clip[ACS_N];
    if (s < 0 || s >= ACS_N || snd_muted || !snd_ready()) return;
    int n = (int)(LEN[s] * RATE);
    if (!clip[s]) {
        float *b = clip[s] = calloc((size_t)n, sizeof *b);
        if (!b) return;
        switch (s) {
        case ACS_CARD:                          /* a card turned over */
            hiss(b, n, 0, 0.7f, 0.004f, 0.014f, 0.6f, 0.15f);
            hiss(b, n, 0.03f, 0.5f, 0.002f, 0.01f, 0.8f, 0.3f);
            break;
        case ACS_PATTER:                        /* four soft paws */
            for (int i = 0; i < 4; i++) {
                tone(b, n, 0.075f * i, 300 + 30 * (i & 1), 170, 0.22f, 0.014f);
                hiss(b, n, 0.075f * i, 0.4f, 0.001f, 0.008f, 0.4f, 0.1f);
            }
            break;
        case ACS_LEAP: hiss(b, n, 0, 0.75f, 0.11f, 0.06f, 0.4f, 0.12f); break;
        case ACS_LAND:
            tone(b, n, 0, 210, 110, 0.42f, 0.03f);
            hiss(b, n, 0, 0.5f, 0.001f, 0.012f, 0.3f, 0.06f);
            break;
        case ACS_SWIPE: hiss(b, n, 0, 1.0f, 0.05f, 0.035f, 0.7f, 0.25f); break;
        case ACS_THWACK:
            hiss(b, n, 0, 1.3f, 0.001f, 0.02f, 0.55f, 0.08f);
            tone(b, n, 0, 340, 95, 0.7f, 0.06f);
            tone(b, n, 0.02f, 900, 420, 0.2f, 0.03f);
            break;
        case ACS_BOX:                           /* cardboard */
            tone(b, n, 0, 190, 128, 0.7f, 0.07f);
            tone(b, n, 0, 420, 300, 0.25f, 0.035f);
            hiss(b, n, 0, 0.8f, 0.001f, 0.03f, 0.2f, 0.05f);
            tone(b, n, 0.13f, 180, 122, 0.35f, 0.05f);
            break;
        case ACS_BUMP:                          /* two heads, hollow */
            tone(b, n, 0, 520, 430, 0.5f, 0.045f);
            tone(b, n, 0, 1180, 1000, 0.18f, 0.02f);
            tone(b, n, 0.1f, 620, 540, 0.24f, 0.04f);
            break;
        case ACS_FISH:                          /* a wet slap, a small bell */
            hiss(b, n, 0, 0.7f, 0.001f, 0.012f, 0.35f, 0.08f);
            tone(b, n, 0.02f, 1175, 1175, 0.2f, 0.07f);
            break;
        case ACS_HOME:
            for (int i = 0; i < 3; i++)
                for (int h = 1; h <= 2; h++) {
                    static const float F[3] = {659.3f, 830.6f, 987.8f};
                    tone(b, n, 0.09f * i, F[i] * h, F[i] * h, 0.24f / (h * h), 0.2f);
                }
            break;
        case ACS_MEOW: voice(b, n, LEN[s], (const float[]){470, 640, 400}, (const float[]){380, 900, 520},
                             (const float[]){1900, 1750, 950}, 0.42f); break;
        default: voice(b, n, LEN[s], (const float[]){620, 980, 520}, (const float[]){700, 1150, 600},
                       (const float[]){1700, 2300, 1200}, 0.42f); break;
        }
    }
    snd_play_own(clip[s], n, volume, pitch, delay_ms);
}
