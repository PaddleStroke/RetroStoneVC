/*
 * Petri Duel's pictures and sounds, all made here (petriduel_art.h).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/petriduel.h"
#include "games/petriduel_art.h"
#include "games/pzkit.h"
#include "shell.h"

const uint8_t PETRIA_INK[2][3] = {{42, 178, 160}, {236, 92, 112}};
const uint8_t PETRIA_DARK[2][3] = {{10, 84, 84}, {136, 26, 58}};
static const uint8_t WHITE[3] = {255, 255, 255}, PALE[3] = {188, 180, 156}, GREY[3] = {112, 104, 88},
                     EYE[3] = {30, 26, 40}, GOLD[3] = {238, 190, 70};
#define JELLY 0.9f                              /* the jelly's radius, in the glass's; the beads lie round it */
#define BEADS 0.948f

void petria_fit(petria_view *v, int dish, float cx, float cy, float R)
{
    v->dish = dish;
    v->cx = cx;
    v->cy = cy;
    v->R = R;
    v->pitch = JELLY * R / (dish ? 5.14f : 4.56f);
    v->flip = 0;
}

void petria_at(const petria_view *v, int c, float *x, float *y)
{
    float q = (float)(PETRI_Q(c) - PETRI_RADIUS), r = (float)(PETRI_R(c) - PETRI_RADIUS), s = v->flip ? -v->pitch : v->pitch;
    *x = v->cx + s * (q + r / 2);
    *y = v->cy - s * r * 0.8660254f;
}

void petria_bead(const petria_view *v, int player, int i, float *x, float *y, float *d)
{
    int goal = petri_goal(v->dish), low = player == v->flip;
    float a = ART_PI * (i + 0.5f) / goal;       /* from their left to their right, along their side */
    float s = low ? 1 : -1;
    *x = v->cx - s * cosf(a) * BEADS * v->R;
    *y = v->cy + s * sinf(a) * BEADS * v->R;
    *d = fminf(0.068f * v->R, 0.72f * ART_PI * BEADS * v->R / goal);
}

static void mix(uint8_t *p, float r, float g, float b, float a)
{
    a = clampf(a, 0, 1);
    p[0] = (uint8_t)(p[0] + (r - p[0]) * a);
    p[1] = (uint8_t)(p[1] + (g - p[1]) * a);
    p[2] = (uint8_t)(p[2] + (b - p[2]) * a);
}

/* the paper disc of penicillin: a mould's little brush printed on it */
static void paper_disc(uint8_t *o, int w, int h, const petria_view *v)
{
    static const uint8_t PAPER_C[3] = {250, 247, 238}, SHADE[3] = {120, 92, 40}, MOULD[3] = {104, 150, 140};
    float P = v->pitch, x = v->cx, y = v->cy, r = 1.36f * P;
    pzk_ball(o, w, h, x + 0.05f * P, y + 0.09f * P, r + 0.04f * P, SHADE, 0.35f, 0);
    pzk_ball(o, w, h, x, y, r, PAPER_C, 1, 0.05f);
    pzk_arc(o, w, h, x, y, r - 0.1f * P, r - 0.06f * P, 0, 360, MOULD, 0.5f);
    float s = 0.86f * P, t = fmaxf(0.7f, 0.055f * P);
    pzk_stroke(o, w, h, x, y + 0.95f * s, x, y + 0.1f * s, t, MOULD, 1);
    for (int i = -1; i <= 1; i++) {
        float bx = x + 0.34f * i * s, by = y - 0.18f * s + 0.08f * abs(i) * s;
        pzk_stroke(o, w, h, x, y + (i ? 0.3f : 0.1f) * s, bx, by, t, MOULD, 1);
        for (int k = 0; k < 4; k++)
            pzk_ball(o, w, h, bx + 0.09f * i * k * s, by - (0.1f + 0.2f * k) * s, (0.105f - 0.008f * k) * s, MOULD, 1,
                     0.3f);
    }
}

void petria_dish(uint8_t *o, int w, int h, const petria_view *v)
{
    float R = v->R, J = JELLY * R, P = v->pitch, px = fmaxf(1, R / 220);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *p = o + 4 * ((size_t)y * w + x);
            float dx = x + 0.5f - v->cx, dy = y + 0.5f - v->cy, d = hypotf(dx, dy);
            float sh = hypotf(dx - 0.012f * R, dy - 0.03f * R) - R;   /* its shadow on the bench */
            if (d > R - 1 && sh < 0.05f * R) mix(p, 40, 24, 14, 0.42f * clampf(1 - sh / (0.05f * R), 0, 1));
            float in = clampf(R - d + 0.5f, 0, 1);
            if (in <= 0) continue;
            float lit = (dx + dy) / (1.4142f * (d + 1));   /* -1 towards the light (top left), 1 away */
            if (d > J - 1) {                    /* the glass's wall */
                float t = (d - J) / (R - J);
                mix(p, 206, 226, 226, in * 0.7f);
                mix(p, 70, 110, 116, in * 0.34f * powf(clampf(1 - t, 0, 1), 5));
                mix(p, 255, 255, 255, in * clampf(0.75f - 0.6f * lit, 0, 1) *
                    clampf(1 - fabsf(d - (R - 2 * px)) / (1.5f * px), 0, 1));
                mix(p, 60, 84, 90, in * 0.35f * clampf(1 - fabsf(d - R) / (1.2f * px), 0, 1));
            }
            float j = clampf(J - d + 0.5f, 0, 1);
            if (j <= 0) continue;
            float u = d / J, g = 0.9f * art_noise(x, y);   /* the jelly: thin in the middle, a rim where it climbs */
            float k = 1.0f - 0.10f * u * u - 0.05f * (dx + dy) / (1.4142f * J) - 0.16f * powf(u, 26);
            mix(p, 246 * k + 5 * g, 226 * k + 5 * g, 176 * k + 5 * g, j);
            if (v->dish == 2) mix(p, 252, 242, 212, j * 0.8f * clampf((1.95f * P - d) / (0.35f * P), 0, 1));
            float arc = clampf(1 - fabsf(u - 0.955f) / 0.012f, 0, 1) * clampf(-lit * 3.2f - 2.0f, 0, 1);
            mix(p, 255, 255, 255, j * 0.75f * arc);
        }
    static const uint8_t PIT[3] = {196, 160, 96}, LIP[3] = {255, 246, 218}, DEEP[3] = {92, 122, 126};
    petri_pos e;
    petri_blank(&e, v->dish);
    for (int c = 0; c < PETRI_CELLS; c++) {
        float x, y;
        if (e.c[c] != PETRI_FREE) continue;
        petria_at(v, c, &x, &y);
        float r = fmaxf(1.2f, 0.105f * P);
        pzk_ball(o, w, h, x + 0.3f * r, y + 0.35f * r, r, LIP, 0.9f, 0);
        pzk_ball(o, w, h, x, y, r, PIT, 0.95f, 0);
    }
    if (v->dish == 2) paper_disc(o, w, h, v);
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < petri_goal(v->dish); i++) {
            float x, y, d;
            petria_bead(v, s, i, &x, &y, &d);
            if (i == petri_goal(v->dish) - 1) pzk_ball(o, w, h, x, y, 0.5f * d + fmaxf(1.4f, 0.17f * d), GOLD, 1, 0.3f);
            pzk_ball(o, w, h, x + 0.06f * d, y + 0.08f * d, 0.5f * d, WHITE, 0.8f, 0);
            pzk_ball(o, w, h, x, y, 0.46f * d, DEEP, 0.75f, 0);
        }
}

/* ---- the colonies ------------------------------------------------------------------------------------------------ */
#define FILL_R 0.385f                           /* a body's radius, in pitches */
#define LINE_R 0.45f                            /* its outline's */

void petria_pic(int kind, int size, uint8_t *o)
{
    float h = size / 2.0f, r = h - 1;
    memset(o, 0, (size_t)size * size * 4);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float dx = (x + 0.5f - h) / r, dy = (y + 0.5f - h) / r, d = hypotf(dx, dy), a = 0;
            if (kind == PETRIA_DISC) a = clampf((1 - d) * r + 0.5f, 0, 1);
            else if (kind == PETRIA_HAIRS) {       /* a round body in fourteen short hairs, bent */
                float th = atan2f(dy, dx) + 0.7f * (d - 0.8f), s = cosf(14 * th);
                float R = 0.86f, w = clampf((d - R) / (1 - R), 0, 1);
                a = clampf((R - d) * r + 0.5f, 0, 1);
                a = fmaxf(a, d < 1 ? clampf((s - 0.35f - 0.55f * w) * 0.12f * r + 0.5f, 0, 1) : 0);
            } else if (kind == PETRIA_NECK || kind == PETRIA_NECK_OUT) {   /* across: thin in the middle */
                float half = kind == PETRIA_NECK ? 0.36f + 0.5f * dx * dx : 0.52f + 0.46f * dx * dx;
                a = clampf((half - fabsf(dy)) * r + 0.5f, 0, 1);
            } else if (kind == PETRIA_GLOSS) {     /* light from the top left */
                float u = hypotf((dx + 0.34f) / 0.5f, (dy + 0.42f) / 0.36f);
                a = 0.62f * clampf(1.15f - u, 0, 1) + 0.16f * clampf(1 - d, 0, 1);
            } else if (kind == PETRIA_CROSS) {
                float u = fabsf(fabsf(dx) - fabsf(dy)) * 0.7071f;
                a = clampf((0.17f - u) * r + 0.5f, 0, 1) * clampf((0.94f - d) * r + 0.5f, 0, 1);
            } else {                            /* an eye shut in a smile: an arch */
                float u = hypotf(dx, dy - 0.35f);
                a = clampf((0.16f - fabsf(u - 0.75f)) * r + 0.5f, 0, 1) * clampf((0.4f - dy) * r + 0.5f, 0, 1);
            }
            uint8_t *p = o + 4 * ((size_t)y * size + x);
            p[0] = p[1] = p[2] = 255;
            p[3] = (uint8_t)(255 * a + 0.5f);
        }
}

static void tint(uint8_t out[3], const uint8_t a[3], const uint8_t b[3], float t)
{
    for (int i = 0; i < 3; i++) out[i] = (uint8_t)(a[i] + (b[i] - a[i]) * t);
}

static void face(const petria_cell *c, float x, float y, float P, float t, float lx, float ly, int up, petria_put put, void *u)
{
    float k = c->k * P, s = up ? -1 : 1, dx = lx - x, dy = ly - y, l = hypotf(dx, dy) + 0.4f * P, deg = up ? 180 : 0;
    float beat = fmodf(t + 5200 * art_hash(c->seed, 17), 2600 + 2600 * art_hash(c->seed, 5));
    int two = c->who, shut = beat < 130;
    for (int e = 0; e <= two; e++) {
        float ex = x + s * k * (two ? (e ? 0.135f : -0.135f) : 0), ey = y - s * 0.03f * k;
        float r = (two ? 0.128f : 0.2f) * k;    /* the eye and its ring */
        if (c->mood == PETRIA_DOOMED) {
            put(u, PETRIA_CROSS, ex, ey, 1.75f * r, 1.75f * r, deg, EYE, 0.9f * c->a);
            continue;
        }
        if (c->mood == PETRIA_HAPPY) {
            put(u, PETRIA_SMILE, ex, ey, 2.1f * r, 2.1f * r, deg, EYE, c->a);
            continue;
        }
        if (shut) {
            put(u, PETRIA_DISC, ex, ey, 2 * r, 0.42f * r, deg, EYE, 0.85f * c->a);
            continue;
        }
        put(u, PETRIA_DISC, ex, ey, 2 * r, 2 * r, 0, PETRIA_DARK[c->who], c->a);
        put(u, PETRIA_DISC, ex, ey, 1.7f * r, 1.7f * r, 0, WHITE, c->a);
        float px = ex + 0.36f * r * dx / l, py = ey + 0.36f * r * dy / l;
        put(u, PETRIA_DISC, px, py, 0.98f * r, 0.98f * r, 0, EYE, c->a);
        put(u, PETRIA_DISC, px - 0.17f * r, py - 0.2f * r, 0.34f * r, 0.34f * r, 0, WHITE, c->a);
    }
}

#define MAX_LINKS 260
void petria_colonies(const petria_cell *cell, int n, float P, float t, float lx, float ly, int turned, petria_put put, void *u)
{
    static const uint8_t SHADOW[3] = {96, 62, 20};
    struct { float x, y, deg, l; int i; float k; } link[MAX_LINKS];
    float at[PETRI_CELLS][2];
    int links = 0;
    if (n > PETRI_CELLS) n = PETRI_CELLS;
    for (int i = 0; i < n; i++) {               /* they drift a little, each its own way */
        const petria_cell *c = &cell[i];
        float s = t / 900 + 6.283f * art_hash(c->seed, 3), w = c->mood == PETRIA_DOOMED ? 0.035f * P : 0.022f * P;
        at[i][0] = c->x + w * (c->mood == PETRIA_DOOMED ? sinf(t / 27 + c->seed) : sinf(s));
        at[i][1] = c->y + w * (c->mood == PETRIA_DOOMED ? 0 : cosf(1.3f * s));
        if (c->mood == PETRIA_HAPPY) at[i][1] -= 0.09f * P * fabsf(sinf(t / 190 + 3 * art_hash(c->seed, 9)));
    }
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n && links < MAX_LINKS; j++) {
            if (cell[i].who != cell[j].who || cell[i].mood == PETRIA_BUD || cell[j].mood == PETRIA_BUD) continue;
            float dx = at[j][0] - at[i][0], dy = at[j][1] - at[i][1], l = hypotf(dx, dy);
            float k = fminf(cell[i].k * cell[i].a, cell[j].k * cell[j].a);
            if (l > 1.25f * P || l < 0.2f * P || k < 0.7f) continue;
            link[links].x = (at[i][0] + at[j][0]) / 2;
            link[links].y = (at[i][1] + at[j][1]) / 2;
            link[links].deg = atan2f(dy, dx) * 180 / ART_PI;
            link[links].l = l;
            link[links].i = cell[j].mood == PETRIA_DOOMED ? j : i;
            link[links++].k = clampf((k - 0.6f) / 0.3f, 0, 1);
        }
    for (int pass = 0; pass < 3; pass++) {      /* the shadows, the outlines, the bodies: each one shape */
        for (int i = 0; i < links; i++) {
            const petria_cell *c = &cell[link[i].i];
            uint8_t rgb[3];
            if (!pass) continue;
            if (pass == 1) tint(rgb, PETRIA_DARK[c->who], GREY, c->mood == PETRIA_DOOMED ? 0.6f : 0);
            else tint(rgb, PETRIA_INK[c->who], PALE, c->mood == PETRIA_DOOMED ? 0.62f : 0);
            put(u, pass == 1 ? PETRIA_NECK_OUT : PETRIA_NECK, link[i].x, link[i].y, link[i].l * 0.92f,
                (pass == 1 ? 0.76f : 0.74f) * P * link[i].k, link[i].deg, rgb, 1);
        }
        for (int i = 0; i < n; i++) {
            const petria_cell *c = &cell[i];
            float x = at[i][0], y = at[i][1], s = t / 700 + 6.283f * art_hash(c->seed, 7), q = 0.03f * sinf(s);
            float d = 2 * P * c->k, dead = c->mood == PETRIA_DOOMED;
            uint8_t rgb[3];
            if (c->mood == PETRIA_BUD) {           /* seen through: a ring and a pale body */
                if (pass == 1) put(u, PETRIA_DISC, x, y, d * LINE_R, d * LINE_R, 0, PETRIA_DARK[c->who], 0.8f * c->a);
                if (pass == 2) {
                    tint(rgb, PETRIA_INK[c->who], WHITE, 0.42f);
                    put(u, PETRIA_DISC, x, y, d * (LINE_R - 0.075f), d * (LINE_R - 0.075f), 0, rgb, c->a);
                }
                continue;
            }
            if (!pass) {
                put(u, PETRIA_DISC, x + 0.05f * P, y + 0.1f * P, d * LINE_R, d * LINE_R, 0, SHADOW, 0.3f * c->a);
            } else if (pass == 1) {
                tint(rgb, PETRIA_DARK[c->who], GREY, 0.6f * dead);
                float r = c->who ? 0.515f : LINE_R;
                put(u, c->who ? PETRIA_HAIRS : PETRIA_DISC, x, y, d * r * (1 + q), d * r * (1 - q),
                    c->who ? t / 90 * (c->seed & 1 ? 1 : -1) : 0, rgb, c->a);
            } else {
                tint(rgb, PETRIA_INK[c->who], PALE, 0.62f * dead);
                put(u, PETRIA_DISC, x, y, d * FILL_R * (1 + q), d * FILL_R * (1 - q), 0, rgb, c->a);
            }
        }
    }
    for (int i = 0; i < n; i++) {
        const petria_cell *c = &cell[i];
        if (c->mood == PETRIA_BUD) {               /* asleep */
            for (int e = 0; e <= c->who; e++)
                put(u, PETRIA_DISC, at[i][0] + (c->who ? 0.15f * P * c->k * (e ? 1 : -1) : 0), at[i][1],
                    (c->who ? 0.17f : 0.3f) * P * c->k, 0.065f * P * c->k, 0, PETRIA_DARK[c->who], c->a);
            continue;
        }
        float d = 2 * P * c->k * FILL_R;
        put(u, PETRIA_GLOSS, at[i][0], at[i][1], d, d, 0, WHITE, (c->mood == PETRIA_DOOMED ? 0.4f : 1) * c->a);
        face(c, at[i][0], at[i][1], P, t, lx, ly, turned >> c->who & 1, put, u);
    }
}

void petria_paint(void *u, int kind, float x, float y, float w, float h, float deg, const uint8_t rgb[3], float a)
{
    petria_picture *q = u;
    int s = (int)ceilf(fmaxf(w, h)) + 2, W = (int)ceilf(w) + 2, H = (int)ceilf(h) + 2;
    if (s < 3 || a <= 0 || x + s < 0 || y + s < 0 || x - s > q->w || y - s > q->h) return;
    uint8_t *b = malloc((size_t)s * s * 4), *c = malloc((size_t)W * H * 4);
    if (b && c) {
        petria_pic(kind, s, b);
        for (int j = 0; j < H; j++)             /* set to w x h: the nearest pixel of a picture as large */
            for (int i = 0; i < W; i++) {
                const uint8_t *p = b + 4 * ((size_t)(j * s / H) * s + i * s / W);
                uint8_t *o = c + 4 * ((size_t)j * W + i);
                for (int k = 0; k < 3; k++) o[k] = rgb[k];
                o[3] = (uint8_t)(p[3] * clampf(a, 0, 1));
            }
        art_blend_rot(q->o, q->w, q->h, c, W, H, x, y, deg);
    }
    free(b);
    free(c);
}

void petria_token(int player, int size, uint8_t *rgba)
{
    petria_picture q = {rgba, size, size};
    petria_cell c = {size * 0.5f, size * 0.5f, 1, 1, player & 1, PETRIA_CALM, 4 + (player & 1)};
    float P = size * 0.97f;
    /* (looking a little up and to the right) */
    petria_colonies(&c, 1, P, 1000, size * 1.4f, size * 0.1f, 0, petria_paint, &q);
}

/* ---- the sounds -------------------------------------------------------------------------------------------------- */
#define RATE 44100
static float *clip[PETRIA_SNDS];
static int len[PETRIA_SNDS];

static void synth(int s)
{
    static const float SECONDS[PETRIA_SNDS] = {0.26f, 0.13f, 0.24f, 0.07f};
    int n = (int)(SECONDS[s] * RATE);
    float *c = malloc(sizeof(float) * (size_t)n), low = 0, ph = 0;
    if (!c) return;
    uint32_t r = 77u + (uint32_t)s;
    for (int i = 0; i < n; i++) {
        float t = i / (float)RATE, v;
        r = r * 1664525u + 1013904223u;
        float w = (r >> 16) / 32768.0f - 1;
        if (s == PETRIA_SND_SOW) {                 /* a drop falls in: a plop that rises, a little splash */
            ph += 2 * ART_PI * (170 + 620 * powf(clampf(t / 0.12f, 0, 1), 2)) / RATE;
            low += 0.25f * (w - low);
            v = 0.8f * sinf(ph) * expf(-15 * t) + 0.3f * low * expf(-45 * t);
        } else if (s == PETRIA_SND_POP) {          /* a bubble */
            ph += 2 * ART_PI * (420 + 2600 * t) / RATE;
            v = 0.7f * sinf(ph) * expf(-34 * t);
        } else if (s == PETRIA_SND_FIZZ) {         /* a cell bursts: a soft hiss, a sinking hum */
            low += 0.5f * (w - low);
            ph += 2 * ART_PI * (300 - 700 * t) / RATE;
            v = 0.34f * (w - low) * expf(-16 * t) + 0.42f * sinf(ph) * expf(-20 * t);
        } else {                                /* a place looked at */
            ph += 2 * ART_PI * 880 / RATE;
            v = 0.4f * sinf(ph) * expf(-60 * t);
        }
        c[i] = clampf(v, -1, 1) * clampf(i / 60.0f, 0, 1) * clampf((n - i) / 300.0f, 0, 1);
    }
    clip[s] = c;
    len[s] = n;
}

void petria_sound(int s, float volume, float pitch, int delay_ms)
{
    if (ui_replaying()) return;
    if (!clip[s]) synth(s);
    if (clip[s]) snd_play_own(clip[s], len[s], volume, pitch, delay_ms);
}
