/*
 * Yoté's pictures and sounds, made by code (yote_art.h).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/pzkit.h"
#include "games/yote_art.h"
#include "shell.h"

/* ---- the ground -------------------------------------------------------------------------------------------------- */
static float smooth(float x, float y)           /* a slow noise, -0.5..0.5, a bump a unit */
{
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    float a = art_noise(ix, iy), b = art_noise(ix + 1, iy), c = art_noise(ix, iy + 1), d = art_noise(ix + 1, iy + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

/* the light on a hole scooped by hand (dx, dy: cells from its centre; i: which one, each a little its own): 1 on the flat
 * ground; the far wall lit from the upper left, the near one and the bottom in its own shade, the sand heaped round it */
static float scoop(float dx, float dy, int i)
{
    float d = hypotf(dx, dy);
    if (d > 0.52f) return 1;
    float th = d > 0 ? atan2f(dy, dx) : 0, r = 0.335f + 0.012f * cosf(2 * th + 6 * art_hash(i, 1)) +
                                               0.012f * cosf(3 * th + 6 * art_hash(i, 2));
    float ux = d > 0 ? dx / d : 0, uy = d > 0 ? dy / d : 0, slope, k = 1, u = d / r;
    if (u < 1) {
        slope = 1.35f * u * u * (1 - 0.55f * clampf((u - 0.8f) / 0.2f, 0, 1));
        k = 1 - 0.36f * (1 - u * u);
    } else {
        float v = (d - r) / 0.16f;              /* up the heap, then down it */
        slope = v < 1 ? 0.62f * cosf(ART_PI * v) * (1 - v) : 0;
    }
    return k * (1 + slope * (0.36f * ux + 0.42f * uy));
}

/* the shade of a twig of leaves from (x, y), towards deg: pairs of leaflets, their edges soft (into a mask w x h) */
static void twig(float *m, int w, int h, float x, float y, float deg, float l)
{
    float a = deg * ART_PI / 180, ux = cosf(a), uy = sinf(a);
    for (int i = 0; i < 13; i++) {
        float side = i == 12 ? 0 : i & 1 ? 1 : -1, t = 0.16f + 0.14f * (i / 2), b = a + side * 0.95f;
        float r0 = 0.13f * l * (1 - 0.35f * t), r1 = 0.048f * l, cb = cosf(b), sb = sinf(b);
        float cx = x + ux * t * l + cb * r0, cy = y + uy * t * l + sb * r0, soft = 0.028f * l;
        for (int py = (int)fmaxf(0, cy - r0 - 2 * soft); py < h && py < cy + r0 + 2 * soft; py++)
            for (int px = (int)fmaxf(0, cx - r0 - 2 * soft); px < w && px < cx + r0 + 2 * soft; px++) {
                float dx = px - cx, dy = py - cy, p = (dx * cb + dy * sb) / r0, q = (dy * cb - dx * sb) / r1;
                float k = ui_ease(clampf((1 - hypotf(p, q)) * r1 / soft + 0.5f, 0, 1));
                if (k > m[py * w + px]) m[py * w + px] = k;
            }
    }
}

void yta_paint_ground(const yta_ground *g)
{
    static const float SAND[3] = {219, 163, 104}, SHADE[3] = {158, 112, 88};
    float c = g->c, r = fmaxf(1.2f, 0.05f * c);
    int w = g->x1 - g->x0, h = g->y1 - g->y0;
    float *leaf = calloc((size_t)w * h, sizeof(float));   /* from two corners, where the branches are */
    for (int i = 0; leaf && i < g->twigs; i++) {
        float t = art_hash(i, 3), u = art_hash(i, 4), l = (1.0f + 0.5f * art_hash(i, 5)) * c;
        if (i % 3) twig(leaf, w, h, w - (2.9f * t - 0.5f) * c, (2.1f * u * (1.15f - t) - 0.5f) * c, 100 + 90 * art_hash(i, 6), l);
        else twig(leaf, w, h, (1.7f * t - 0.6f) * c, h - (1.5f * u * (1.1f - t) - 0.3f) * c, -80 + 90 * art_hash(i, 6), l);
    }
    for (int py = g->y0; py < g->y1; py++)
        for (int px = g->x0; px < g->x1; px++) {
            float u = (px + 0.5f - g->gx) / c, v = (py + 0.5f - g->gy) / c;
            float k = 1 + 0.10f * art_noise(px, py) + 0.05f * art_noise(px / 2 + 9, py / 2) +
                      0.09f * smooth(1.1f * u + 20, 1.1f * v + 30) + 0.05f * smooth(5 * u + 7, 9 * v + 60);
            int ix = (int)floorf(u), iy = (int)floorf(v);
            if (ix >= 0 && iy >= 0 && ix < g->cols && iy < g->rows)
                k *= scoop(u - ix - 0.5f, v - iy - 0.5f, iy * g->cols + ix);
            float wob = 0.035f * c * smooth(2.2f * (u + v), 90);
            for (int i = 0; i < g->lines; i++) {   /* a finger's line: dark, a lit ridge on its far side */
                const float *l = g->line[i];
                float d = pzk_seg_dist(px + 0.5f, py + 0.5f, l[0] + wob, l[1] + wob, l[2] + wob, l[3] + wob);
                if (d > 3 * r) continue;
                float side = (py + 0.5f - l[1] - wob) * (l[2] - l[0]) + (px + 0.5f - l[0] - wob) * (l[3] - l[1]);
                k *= 1 - 0.24f * clampf(1 - d / r, 0, 1) + (side > 0 ? 0.10f : 0.04f) * clampf(1 - fabsf(d - 1.6f * r) / r, 0, 1);
            }
            float shade = leaf ? 0.5f * leaf[(py - g->y0) * w + px - g->x0] : 0;
            float edge = fminf(fminf(px - g->x0, g->x1 - 1 - px), fminf(py - g->y0, g->y1 - 1 - py)) / c;
            k *= 1 - 0.28f * clampf(1 - edge / 0.16f, 0, 1);
            uint8_t *o = g->o + 4 * ((size_t)py * g->W + px);
            for (int i = 0; i < 3; i++) o[i] = (uint8_t)clampf((SAND[i] + (SHADE[i] - SAND[i]) * shade) * k, 0, 255);
            o[3] = 255;
        }
    free(leaf);
}

/* ---- the men ----------------------------------------------------------------------------------------------------- */
void yta_paint_pebble(int look, int size, uint8_t *o)
{
    static const float TONE[YTA_LOOKS][3] = {{246, 240, 228}, {236, 232, 226}, {250, 244, 232}, {240, 230, 214},
                                             {232, 232, 230}, {248, 238, 222}};
    const float *base = TONE[look % YTA_LOOKS];
    float c = size / 2.0f, R = 0.95f * c, turn = 3.14f * art_hash(look, 31), p = 6.3f * art_hash(look, 32);
    float ct = cosf(turn), st = sinf(turn);
    memset(o, 0, (size_t)size * size * 4);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float dx = (x + 0.5f - c) / R, dy = (y + 0.5f - c) / R;
            float ex = dx * ct + dy * st, ey = (dy * ct - dx * st) / 0.87f;   /* longer than wide */
            float th = atan2f(ey, ex), rim = 0.95f + 0.035f * cosf(3 * th + p), d = hypotf(ex, ey) / rim;
            float a = clampf((1 - d) * 0.87f * R + 0.5f, 0, 1);
            if (a <= 0) continue;
            if (d > 1) d = 1;
            float z = sqrtf(1 - powf(d, 2.6f)), k = 0.50f + 0.58f * clampf(0.74f * z - 0.44f * dx * d - 0.54f * dy * d, 0, 1);
            float hx = dx + 0.3f, hy = dy + 0.36f, shine = 0.5f * expf(-11 * (hx * hx + hy * hy));
            float q = 96.0f / size, vein = fabsf(ex * 0.35f + ey + 0.3f * art_hash(look, 33) + 0.08f * sinf(5 * ex + p));
            k += 0.09f * art_noise((int)(x * q) + 131 * look, (int)(y * q));
            k *= 1 - 0.16f * clampf(1 - vein / 0.07f, 0, 1) * (look & 1);
            uint8_t *t = o + 4 * (y * size + x);
            for (int i = 0; i < 3; i++) {
                float v = base[i] * k * (i == 2 ? 0.93f + 0.07f * z : 1);   /* the sand's light from below */
                t[i] = (uint8_t)clampf(v + (255 - v) * shine, 0, 255);
            }
            t[3] = (uint8_t)(255 * a + 0.5f);
        }
}

/* one round piece of wood from (x0, y0) to (x1, y1), r thick (half), its bark lit across; ring > 0: a band of it peeled
 * there (0..1 along it); its end at (x1, y1) cut, the pale wood showing */
static void limb(uint8_t *o, int n, float x0, float y0, float x1, float y1, float r, int look, float ring)
{
    static const float BARK[3] = {104, 64, 42}, PEEL[3] = {238, 206, 152};
    static const uint8_t CUT[3] = {244, 218, 168}, HEART[3] = {190, 140, 88}, RIND[3] = {58, 34, 24};
    float dx = x1 - x0, dy = y1 - y0, l = hypotf(dx, dy);
    dx /= l;
    dy /= l;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            float qx = x + 0.5f - x0, qy = y + 0.5f - y0, t = (qx * dx + qy * dy) / l, s = (qy * dx - qx * dy);
            float w = r * (1 + 0.07f * sinf(9 * t + 2 * look) + 0.05f * sinf(23 * t + look)) * (1.06f - 0.12f * t);
            float a = clampf(w - fabsf(s) + 0.5f, 0, 1) * clampf(t * l + 0.5f, 0, 1) * clampf((1 - t) * l + 0.5f, 0, 1);
            if (a <= 0) continue;
            float q = s / w, k = 0.50f + 0.80f * clampf(0.72f * sqrtf(fmaxf(0, 1 - q * q)) - 0.55f * q * (dy < 0 ? -1 : 1), 0, 1);
            int peeled = ring > 0 && fabsf(t - ring) < 0.075f + 0.008f * q;
            float grain = peeled ? 0 : 0.30f * art_noise((int)(q * 5) + 40 * look, (int)(t * 46)) +
                                       (fabsf(sinf(17 * t + 3 * q + look)) < 0.13f ? -0.22f : 0);
            uint8_t c[3];
            for (int i = 0; i < 3; i++) c[i] = (uint8_t)clampf((peeled ? PEEL : BARK)[i] * (k + grain), 0, 255);
            pzk_over(o + 4 * (y * n + x), c, a);
        }
    float ex = 1.0f * r, ey = 0.62f * r;        /* the cut: an ellipse across the stick */
    for (int y = (int)fmaxf(0, y1 - 2 * r); y < n && y < y1 + 2 * r + 1; y++)
        for (int x = (int)fmaxf(0, x1 - 2 * r); x < n && x < x1 + 2 * r + 1; x++) {
            float qx = x + 0.5f - x1, qy = y + 0.5f - y1, along = qx * dx + qy * dy, across = qy * dx - qx * dy;
            float d = hypotf(across / ex, along / ey), a = clampf((1.1f - d) * ey + 0.5f, 0, 1);
            if (a <= 0) continue;
            uint8_t *p = o + 4 * (y * n + x);
            pzk_over(p, RIND, a);
            pzk_over(p, CUT, clampf((0.86f - d) * ey + 0.5f, 0, 1));
            pzk_over(p, HEART, 0.7f * clampf((0.3f - d) * ey + 0.5f, 0, 1));
        }
}

void yta_paint_stick(int look, int planted, int size, uint8_t *o)
{
    static const float LEAN[YTA_LOOKS] = {0.07f, -0.06f, 0.02f, -0.10f, 0.10f, -0.02f};
    static const float HEAP[3] = {222, 166, 108};
    float n = (float)size, x1 = (0.5f + LEAN[look % YTA_LOOKS]) * n, y1 = 0.12f * n, x0 = 0.5f * n, y0 = YTA_FOOT * n;
    float r = 0.085f * n, side = look & 1 ? -1 : 1;
    if (!planted) y0 = 0.9f * n;
    memset(o, 0, (size_t)size * size * 4);
    if (look % 3 != 2) {                        /* the stub of a twig */
        float t = 0.46f + 0.05f * look, bx = x0 + (x1 - x0) * t, by = y0 + (y1 - y0) * t;
        limb(o, size, bx, by, bx + side * 0.17f * n, by - 0.13f * n, 0.045f * n, look + 7, 0);
    }
    limb(o, size, x0, y0, x1, y1, r, look, 0.74f);
    if (!planted) return;
    for (int y = (int)(y0 - 0.1f * n); y < size; y++)   /* the sand pushed up round its foot, in front of it */
        for (int x = 0; x < size; x++) {
            float dx = (x + 0.5f - x0) / (0.19f * n), dy = (y + 0.5f - y0 - 0.035f * n) / (0.085f * n);
            float d = hypotf(dx, dy) - 0.06f * sinf(5 * dx + look), back = clampf((-dy - 0.35f) * 4, 0, 1) * (fabsf(dx) < 0.62f);
            float a = clampf((1 - d) * 0.085f * n + 0.5f, 0, 1) * (1 - back);
            float k = 0.92f - 0.16f * dx - 0.16f * dy + 0.12f * art_noise(x, y);
            uint8_t c[3];
            for (int i = 0; i < 3; i++) c[i] = (uint8_t)clampf(HEAP[i] * k, 0, 255);
            pzk_over(o + 4 * (y * size + x), c, a);
        }
}

void yta_paint_shade(int size, uint8_t *o)
{
    float n = (float)size, dx = 0.921f, dy = 0.39f;   /* towards the lower right, as every shadow */
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float qx = x + 0.5f - n / 2, qy = y + 0.5f - n / 2, t = (qx * dx + qy * dy) / (0.44f * n);
            float s = fabsf(qy * dx - qx * dy) / n, soft = 0.012f + 0.035f * clampf(t, 0, 1);
            float a = clampf((0.075f - s) / soft + 0.5f, 0, 1) * clampf((1 - t) * 6, 0, 1) * clampf(1 + 8 * t, 0, 1);
            uint8_t *p = o + 4 * (y * size + x);
            p[0] = 60, p[1] = 30, p[2] = 18;
            p[3] = (uint8_t)(255 * a * (0.46f - 0.26f * clampf(t, 0, 1)));
        }
}

/* ---- the sounds -------------------------------------------------------------------------------------------------- */
#define RATE 44100
static float *clip[YTA_SNDS];
static int len[YTA_SNDS];

static void synth(int s)
{
    static const float SECONDS[YTA_SNDS] = {0.16f, 0.16f, 0.22f, 0.16f, 0.18f, 0.7f};
    int n = (int)(SECONDS[s] * RATE);
    float *c = malloc(sizeof(float) * (size_t)n), low = 0, low2 = 0;
    if (!c) return;
    uint32_t r = 471u + (uint32_t)s;
    for (int i = 0; i < n; i++) {
        float t = i / (float)RATE, u = i / (float)n, v = 0;
        r = r * 1664525u + 1013904223u;
        float w = (r >> 16) / 32768.0f - 1;
        low += (s == YTA_SND_SWISH ? 0.30f : 0.16f) * (w - low);
        low2 += 0.16f * (low - low2);
        switch (s) {
        case YTA_SND_SAND:                      /* a pebble laid in its hole: a dull thud, grains */
            v = 0.75f * sinf(2 * ART_PI * (190 - 380 * t) * t) * expf(-38 * t) + 1.5f * low2 * expf(-34 * t);
            break;
        case YTA_SND_STAB:                      /* a stick pushed into the ground: a crunch, then the wood */
            v = 1.3f * low * expf(-46 * t) * (0.6f + 0.4f * sinf(2 * ART_PI * 62 * t)) +
                0.42f * sinf(2 * ART_PI * 340 * t) * expf(-52 * t) + 0.3f * sinf(2 * ART_PI * 150 * t) * expf(-36 * t);
            break;
        case YTA_SND_SWISH:                     /* dragged over the sand, or through the air */
            v = 0.9f * (low - low2) * sinf(ART_PI * sqrtf(u));
            break;
        case YTA_SND_STONE:                     /* a pebble knocked away */
            v = 0.42f * sinf(2 * ART_PI * 1420 * t) * expf(-62 * t) + 0.26f * sinf(2 * ART_PI * 2510 * t) * expf(-88 * t) +
                0.3f * w * expf(-400 * t);
            break;
        case YTA_SND_WOOD:                      /* a stick knocked out */
            v = 0.55f * sinf(2 * ART_PI * 620 * t) * expf(-48 * t) + 0.3f * sinf(2 * ART_PI * 1130 * t) * expf(-70 * t) +
                0.35f * w * expf(-260 * t);
            break;
        default:                                /* a balafon's bar over its gourd: a buzz in it */
            v = (0.6f * sinf(2 * ART_PI * 392 * t) + 0.09f * sinf(2 * ART_PI * 784 * t) * (1 + 0.6f * w)) * expf(-7 * t) +
                0.24f * sinf(2 * ART_PI * 392 * 3.93f * t) * expf(-26 * t) + 0.2f * w * expf(-330 * t);
        }
        c[i] = clampf(v, -1, 1) * clampf(i / 40.0f, 0, 1) * clampf((n - i) / 300.0f, 0, 1);
    }
    clip[s] = c;
    len[s] = n;
}

void yta_sound(int s, float volume, float pitch, int delay_ms)
{
    if (!clip[s]) synth(s);
    if (clip[s]) snd_play_own(clip[s], len[s], volume, pitch, delay_ms);
}
