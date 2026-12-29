/*
 * Container Yard's pictures, painted by code (containeryard_art.h): the containers of ribbed steel, the ships, the
 * harbour, the order cards; and its sounds, synthesised: a crane's motor, a container set down, a ship's horn, a bell.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/containeryard_art.h"
#include "games/pzkit.h"
#include "shell.h"

/* red, blue, yellow, green, white, violet */
const uint8_t CYA_RGB[CY_COLOURS][3] = {{212, 62, 44}, {40, 100, 188}, {244, 188, 40}, {42, 148, 94}, {238, 234, 222},
                                        {128, 66, 152}};
static const uint8_t WHITE[3] = {255, 252, 242}, INK[3] = {40, 34, 34}, STEEL[3] = {60, 66, 78};

static void shade(uint8_t *p, const uint8_t rgb[3], float k, float a)
{
    uint8_t c[3];
    for (int i = 0; i < 3; i++) c[i] = (uint8_t)clampf(rgb[i] * k, 0, 255);
    pzk_over(p, c, a);
}

/* how much of pixel i lies between a and b */
static float cover(int i, float a, float b) { return clampf(fminf(i + 1, b) - fmaxf((float)i, a), 0, 1); }

static void rect(uint8_t *o, int W, int H, float x0, float y0, float x1, float y1, const uint8_t rgb[3], float a)
{
    for (int y = (int)fmaxf(0, floorf(y0)); y < H && y < y1; y++)
        for (int x = (int)fmaxf(0, floorf(x0)); x < W && x < x1; x++)
            pzk_over(o + 4 * ((size_t)y * W + x), rgb, a * cover(x, x0, x1) * cover(y, y0, y1));
}

/* a colour's sign, r its half height, the same turned half round: diamond, ring, cross, bars, disc, hourglass */
static void sign(uint8_t *o, int W, int H, float cx, float cy, float r, int colour)
{
    const uint8_t *k = colour == 2 || colour == 4 ? INK : WHITE;
    for (int y = (int)fmaxf(0, floorf(cy - r - 1)); y < H && y <= cy + r + 1; y++)
        for (int x = (int)fmaxf(0, floorf(cx - 1.4f * r - 1)); x < W && x <= cx + 1.4f * r + 1; x++) {
            float dx = fabsf(x + 0.5f - cx), dy = fabsf(y + 0.5f - cy), d;   /* above 0: inside, in pixels */
            if (colour == 0) d = (r - dx - dy) * 0.71f;
            else if (colour == 1) d = 0.2f * r - fabsf(hypotf(dx, dy) - 0.76f * r);
            else if (colour == 2) d = fminf(0.24f * r - fabsf(dx - dy) * 0.71f, 1.18f * r - hypotf(dx, dy));
            else if (colour == 3) d = fminf(1.05f * r - dx, 0.21f * r - fabsf(dy - 0.42f * r));
            else if (colour == 4) d = 0.84f * r - hypotf(dx, dy);
            else d = fminf(0.92f * r - dy, (dy + 0.1f * r - dx) * 0.71f);
            pzk_over(o + 4 * ((size_t)y * W + x), k, clampf(d + 0.5f, 0, 1));
        }
}

void cya_box(uint8_t *o, int W, int H, float x0, float y0, float c, int colour)
{
    const uint8_t *rgb = CYA_RGB[colour];
    float roof = CYA_ROOF * c, front = CYA_FRONT * c, edge = fmaxf(1, 0.022f * c), post = 0.055f * c;
    float yf = y0 + roof, y1 = yf + front, x1 = x0 + c, white = colour == 4 ? 0.86f : 1;
    for (int y = (int)fmaxf(0, floorf(y0)); y < H && y < y1; y++)
        for (int x = (int)fmaxf(0, floorf(x0)); x < W && x < x1; x++) {
            uint8_t *p = o + 4 * ((size_t)y * W + x);
            float u = x + 0.5f - x0, v = y + 0.5f - y0, k, in = cover(x, x0, x1) * cover(y, y0, y1);
            float side = fminf(u, c - u);
            if (v < roof) {                     /* the roof, in the light: low ribs across it */
                float rib = sinf(2 * ART_PI * u / (0.1f * c));
                k = 1.24f + 0.05f * rib - 0.1f * v / roof;
                if (side < post || v < edge) k = 1.32f;
            } else {                            /* the front: ribs, its frame, darker towards the ground */
                float w = v - roof, rib = sinf(2 * ART_PI * u / (0.1f * c));
                k = 0.93f + 0.1f * rib - 0.1f * w / front;
                if (side < post) k = side < edge ? 0.62f : 0.98f;
                if (w < 1.6f * edge) k = w < 0.7f * edge ? 0.72f : 1.1f;
                if (front - w < 2.2f * edge) k = front - w < edge ? 0.5f : 0.78f;
            }
            shade(p, rgb, k * white, in);
        }
    static const uint8_t DARK[3] = {24, 22, 30};
    for (int i = 0; i < 4; i++) {               /* the corner castings */
        float w = 0.06f * c, h = 0.05f * c, x = i & 1 ? x1 - w : x0, y = i & 2 ? y1 - h : yf;
        rect(o, W, H, x, y, x + w, y + h, DARK, 0.55f);
    }
    float cy = yf + 0.51f * front, r = 0.155f * c, pw = 0.29f * c, ph = 0.185f * c;
    uint8_t plate[3];
    for (int i = 0; i < 3; i++) plate[i] = (uint8_t)(rgb[i] * (colour == 4 ? 0.92f : 0.82f));
    art_roundrect_put(o, W, H, (int)(x0 + c / 2 - pw + 0.5f), (int)(cy - ph + 0.5f), (int)(2 * pw), (int)(2 * ph + 0.5f),
                      0.05f * c, plate, 0.95f);
    sign(o, W, H, x0 + c / 2, cy, r, colour);
}

void cya_ship(uint8_t *o, int W, int H, float x0, float y0, float c)
{
    static const uint8_t HULL[3] = {44, 52, 72}, KEEL[3] = {168, 52, 40}, DECK[3] = {150, 128, 104},
                         HOUSE[3] = {244, 240, 228}, GLASS[3] = {52, 92, 128}, FUNNEL[3] = {226, 150, 40};
    float w = CYA_SHIP_W * c, h = CYA_SHIP_H * c, deck = CYA_DECK * c, bow = 0.58f * c;
    for (int y = (int)fmaxf(0, floorf(y0)); y < H && y < y0 + h; y++)
        for (int x = (int)fmaxf(0, floorf(x0)); x < W && x < x0 + w; x++) {
            uint8_t *p = o + 4 * ((size_t)y * W + x);
            float u = x + 0.5f - x0, v = y + 0.5f - y0, k = 1, line = fmaxf(1, 0.025f * c);
            if (v < deck) {                     /* the deck, seen from above: its bow a point */
                float t = 1 - v / deck, right = w - bow * 0.62f * (0.25f + t * t), left = 0.1f * c * t;
                float in = clampf(right - u + 0.5f, 0, 1) * clampf(u - left + 0.5f, 0, 1) * cover(y, y0, y0 + h);
                k = 0.97f + 0.06f * art_noise(x / 3, y);
                int rim = v < line || right - u < 1.6f * line || u - left < line;
                shade(p, rim ? HOUSE : DECK, k, in);
                continue;
            }
            float t = (v - deck) / (h - deck), right = w - bow * 0.155f - 0.42f * bow * t * t, left = 0.12f * c * t;
            float in = clampf(right - u + 0.5f, 0, 1) * clampf(u - left + 0.5f, 0, 1) * cover(y, y0, y0 + h);
            const uint8_t *rgb = t > 0.76f ? KEEL : HULL;
            k = 1.18f - 0.4f * t;
            if (v - deck < 1.4f * line) { rgb = HOUSE; k = 0.95f; }
            shade(p, rgb, k, in);
        }
    for (int i = 0; i < CY_HOLD; i++) {         /* the places: a dark well for each */
        float x = x0 + (CYA_AFT + i) * c + 0.05f * c;
        rect(o, W, H, x, y0 + 0.06f * c, x + 0.9f * c, y0 + deck - 0.035f * c, STEEL, 0.62f);
        rect(o, W, H, x, y0 + 0.06f * c, x + 0.9f * c, y0 + 0.095f * c, INK, 0.5f);
    }
    /* the wheelhouse stands on the deck: over the picture's top where there is room (the caller leaves CYA_ROOF) */
    float hx = x0 + 0.12f * c, hw = 0.5f * c, hy = y0 + deck - 0.52f * c;
    rect(o, W, H, hx, hy, hx + hw, y0 + deck - 0.02f * c, HOUSE, 1);
    rect(o, W, H, hx, hy, hx + hw, hy + 0.12f * c, WHITE, 1);
    rect(o, W, H, hx, y0 + deck - 0.05f * c, hx + hw, y0 + deck - 0.02f * c, INK, 0.35f);
    rect(o, W, H, hx + 0.06f * c, hy + 0.17f * c, hx + hw - 0.04f * c, hy + 0.29f * c, GLASS, 1);
    for (int i = 1; i < 3; i++)
        rect(o, W, H, hx + 0.06f * c + i * 0.133f * c - 0.012f * c, hy + 0.17f * c, hx + 0.06f * c + i * 0.133f * c + 0.012f * c,
             hy + 0.29f * c, HOUSE, 1);
    rect(o, W, H, hx + 0.04f * c, hy - 0.1f * c, hx + 0.2f * c, hy + 0.06f * c, FUNNEL, 1);
    rect(o, W, H, hx + 0.04f * c, hy - 0.1f * c, hx + 0.2f * c, hy - 0.055f * c, INK, 0.8f);
}

void cya_harbour(uint8_t *o, int W, int H, float x0, float y0, float c)
{
    static const uint8_t SEA[3] = {30, 104, 138}, FOAM[3] = {190, 228, 232}, STONE[3] = {150, 148, 142},
                         APRON[3] = {112, 114, 116}, LINE[3] = {240, 196, 60};
    float w = CYA_W * c, h = CYA_H * c;
    for (int y = (int)fmaxf(0, floorf(y0)); y < H && y < y0 + h; y++)
        for (int x = (int)fmaxf(0, floorf(x0)); x < W && x < x0 + w; x++) {
            uint8_t *p = o + 4 * ((size_t)y * W + x);
            float u = (x + 0.5f - x0) / c, v = (y + 0.5f - y0) / c, k;
            p[3] = 255;
            if (v < CYA_SEA) {                  /* the water: long low waves, glints */
                float a = sinf(9 * v + 0.9f * sinf(2.1f * u + 3 * v)), b = sinf(23 * v + 1.6f * sinf(3.3f * u - 1.7f * v));
                k = 0.98f + 0.05f * a + 0.035f * b + 0.02f * art_noise(x, y);
                shade(p, SEA, k, 1);
                if (a + b > 1.8f) shade(p, FOAM, 1, 0.55f * (a + b - 1.8f) / 0.2f);
                float edge = CYA_SEA - v;       /* the quay's shadow on it */
                if (edge < 0.1f) shade(p, INK, 1, 0.45f * (1 - edge / 0.1f));
            } else if (v < CYA_SEA + CYA_QUAY) {   /* the quay: kerb stones, its yellow edge */
                float q = v - CYA_SEA;
                k = 1 + 0.05f * art_noise(x, y) + 0.05f * art_noise(x / 6, y / 6);
                float seam = fabsf(fmodf(u * 1.7f + 0.3f, 1) - 0.5f);
                if (seam > 0.485f) k *= 0.8f;
                shade(p, STONE, k * (q < 0.05f ? 1.25f : 1), 1);
                if (q > 0.07f && q < 0.115f) shade(p, LINE, k, 0.9f);
            } else {                            /* the yard: concrete, tyre marks */
                k = 1 + 0.045f * art_noise(x, y) + 0.06f * art_noise(x / 11, y / 7);
                shade(p, APRON, k, 1);
                float q = v - CYA_SEA - CYA_QUAY;
                if (q < 0.07f) shade(p, INK, 1, 0.28f * (1 - q / 0.07f));
            }
        }
    float gx = x0 + (CYA_W - CY_STACKS) / 2 * c, by = y0 + h - 0.12f * c, t = fmaxf(1, 0.022f * c);
    float top = y0 + (CYA_SEA + CYA_QUAY + 0.1f) * c;
    for (int s = 0; s <= CY_STACKS; s++) {      /* the stacks' places, in white paint */
        float x = gx + s * c;
        rect(o, W, H, x - t / 2, top, x + t / 2, by, WHITE, 0.3f);
    }
    rect(o, W, H, gx, by - t, gx + CY_STACKS * c, by, WHITE, 0.45f);
}

void cya_board(uint8_t *o, int W, int H, int fr, float c)
{
    art_plank(W - 2 * fr, H - 2 * fr, fr, o);
    uint8_t *in = malloc((size_t)(W - 2 * fr) * (H - 2 * fr) * 4);
    if (!in) return;
    memset(in, 0, (size_t)(W - 2 * fr) * (H - 2 * fr) * 4);
    cya_harbour(in, W - 2 * fr, H - 2 * fr, 0, 0, c);
    art_blend(o, W, H, in, W - 2 * fr, H - 2 * fr, fr, fr);
    free(in);
}

/* ---- the cards --------------------------------------------------------------------------------------------------- */
void cya_card(uint8_t *o, int w, int h, int order)
{
    static const uint8_t PAPER[3] = {248, 240, 218}, EDGE[3] = {150, 118, 74}, BACK[3] = {34, 62, 96},
                         TRIM[3] = {226, 200, 140}, HULL[3] = {58, 68, 92};
    int up = order != CY_NONE;
    float r = 0.12f * h, line = fmaxf(1, 0.025f * h);
    int l = (int)(line + 0.5f);
    memset(o, 0, (size_t)w * h * 4);
    art_roundrect_put(o, w, h, 0, 0, w, h, r, up ? EDGE : TRIM, 1);
    art_roundrect_put(o, w, h, l, l, w - 2 * l, h - 2 * l, r - line, up ? PAPER : BACK, 1);
    if (!up) {                                  /* an anchor */
        float cx = w / 2.0f, s = 0.34f * h, cy = h / 2.0f, t = 0.075f * h;
        pzk_arc(o, w, h, cx, cy - 0.72f * s, 0.12f * s, 0.32f * s, 0, 360, TRIM, 1);
        pzk_stroke(o, w, h, cx, cy - 0.45f * s, cx, cy + 0.85f * s, t / 2, TRIM, 1);
        pzk_stroke(o, w, h, cx - 0.42f * s, cy - 0.22f * s, cx + 0.42f * s, cy - 0.22f * s, t / 2, TRIM, 1);
        pzk_arc(o, w, h, cx, cy + 0.05f * s, 0.8f * s - t / 2, 0.8f * s + t / 2, 195, 345, TRIM, 1);
        for (int e = -1; e <= 1; e += 2) {      /* the waves beside it */
            for (int i = 0; i < 3; i++) {
                float x = cx + e * 0.62f * h, y = cy + (i - 1) * 0.2f * h;
                pzk_stroke(o, w, h, x - 0.13f * h, y, x + 0.13f * h, y, 0.018f * h, TRIM, 0.45f);
            }
        }
        return;
    }
    /* the ship under the three: its bow says which way the row runs */
    float c = fminf((w - 0.36f * h) / 3.0f, 0.78f * h / (CYA_FRONT + CYA_ROOF)), bx = (w - 3 * c) / 2 - 0.05f * h;
    float top = (h - (CYA_FRONT + CYA_ROOF) * c - 0.17f * h) / 2, y = top + (CYA_FRONT + CYA_ROOF) * c, d = 0.17f * h;
    for (int py = (int)y; py < h && py < y + d; py++)
        for (int px = 0; px < w; px++) {
            float t = (py + 0.5f - y) / d, right = bx + 3 * c + 0.2f * h * (1 - 0.8f * t), left = bx - 0.06f * h * (1 - t);
            pzk_over(o + 4 * ((size_t)py * w + px), HULL,
                     clampf(right - px, 0, 1) * clampf(px + 1 - left, 0, 1) * cover(py, y, y + d));
        }
    for (int i = 0; i < CY_ROW; i++) cya_box(o, w, h, bx + i * c, top, 0.97f * c, cy_colour(order, i));
}

void cya_hook(uint8_t *o, int size, const uint8_t rgb[3], float a)
{
    float s = (float)size, r = 0.19f * s, cx = 0.5f * s, cy = 0.62f * s, t = 0.055f * s;
    float *m = calloc((size_t)size * size, sizeof *m);
    if (!m) return;
    pzk_stroke_mask(m, size, size, cx, 0.12f * s, cx, 0.3f * s, 0.085f * s);
    pzk_stroke_mask(m, size, size, cx, 0.3f * s, cx, cy - r, t);
    float x = cx, y = cy - r;
    for (int i = 1; i <= 24; i++) {             /* round to the left tip */
        float g = -ART_PI / 2 + i / 24.0f * 1.42f * ART_PI, x1 = cx + r * cosf(g), y1 = cy + r * sinf(g);
        pzk_stroke_mask(m, size, size, x, y, x1, y1, t * (1.1f + 0.4f * sinf(ART_PI * i / 24.0f)));
        x = x1;
        y = y1;
    }
    pzk_mask_paint(o, size, size, m, rgb, a);
    free(m);
}

void cya_crane(uint8_t *o, int w, int h)        /* w: a container's width; its foot lies on the roof */
{
    static const uint8_t YELLOW[3] = {246, 190, 34}, DARK[3] = {120, 78, 10};
    memset(o, 0, (size_t)w * h * 4);
    float c = (float)w, bar = 0.13f * c, y = h - bar, t = fmaxf(0.7f, 0.014f * c);
    for (int e = -1; e <= 1; e += 2) {          /* the ropes, up to the trolley */
        pzk_stroke(o, w, h, c / 2 + e * 0.38f * c, y, c / 2 + e * 0.16f * c, 0.16f * c, t, INK, 0.9f);
        pzk_stroke(o, w, h, c / 2 + e * 0.12f * c, y, c / 2 + e * 0.1f * c, 0.16f * c, t, INK, 0.9f);
    }
    rect(o, w, h, 0.27f * c, 0.02f * c, 0.73f * c, 0.17f * c, DARK, 1);
    rect(o, w, h, 0.285f * c, 0.035f * c, 0.715f * c, 0.13f * c, YELLOW, 1);
    rect(o, w, h, 0.01f * c, y, 0.99f * c, (float)h, DARK, 1);
    rect(o, w, h, 0.025f * c, y + 0.015f * c, 0.975f * c, h - 0.045f * c, YELLOW, 1);
    for (int e = 0; e < 2; e++) rect(o, w, h, e ? 0.93f * c : 0.0f, y, e ? c : 0.07f * c, (float)h, DARK, 1);
}

void cya_flag(uint8_t *o, int size)
{
    static const uint8_t BLUE[3] = {24, 70, 170};
    float s = (float)size;
    memset(o, 0, (size_t)size * size * 4);
    rect(o, size, size, 0.1f * s, 0.02f * s, 0.18f * s, s, INK, 1);
    rect(o, size, size, 0.18f * s, 0.05f * s, 0.95f * s, 0.66f * s, BLUE, 1);
    rect(o, size, size, 0.4f * s, 0.23f * s, 0.74f * s, 0.48f * s, WHITE, 1);
}

void cya_mini_ship(int size, uint8_t *o)
{
    float s = size / 100.0f;
    memset(o, 0, (size_t)size * size * 4);
    for (int y = (int)(56 * s); y < 80 * s && y < size; y++)
        for (int x = 0; x < size; x++) {
            float t = (y + 0.5f - 56 * s) / (24 * s), l = (4 + 9 * t) * s, r = (97 - 17 * t) * s;
            pzk_over(o + 4 * ((size_t)y * size + x), WHITE, clampf(r - x, 0, 1) * clampf(x + 1 - l, 0, 1));
        }
    rect(o, size, size, 10 * s, 28 * s, 28 * s, 53 * s, WHITE, 1);
    for (int i = 0; i < 3; i++) rect(o, size, size, (33 + 18 * i) * s, 37 * s, (48 + 18 * i) * s, 53 * s, WHITE, 1);
}

void cya_token(int player, int size, uint8_t *o)   /* a counter of the player's colour, a crane's hook on it */
{
    static const uint8_t GOLD[3] = {244, 196, 84}, BROWN[3] = {96, 58, 30};
    art_counter(0, player, size, o);
    int d = (int)(0.62f * size);
    uint8_t *hook = calloc((size_t)d * d, 4);
    if (hook) {
        cya_hook(hook, d, art_player_dark(player) ? GOLD : BROWN, 1);
        art_blend(o, size, size, hook, d, d, (size - d) / 2, (size - d) / 2);
    }
    free(hook);
}

/* ---- the sounds -------------------------------------------------------------------------------------------------- */
#define RATE 44100
static float *clip[CYA_SNDS];
static int len[CYA_SNDS];

static void synth(int s)
{
    static const float SECONDS[CYA_SNDS] = {0.34f, 0.42f, 1.15f, 0.9f, 1.1f};
    int n = (int)(SECONDS[s] * RATE);
    float *c = malloc(sizeof(float) * (size_t)n), low = 0, low2 = 0, ph = 0;
    if (!c) return;
    uint32_t r = 417u + (uint32_t)s;
    for (int i = 0; i < n; i++) {
        float t = i / (float)RATE, u = i / (float)n, v = 0;
        r = r * 1664525u + 1013904223u;
        float w = (r >> 16) / 32768.0f - 1;
        if (s == CYA_SND_LIFT) {                /* a latch, then an electric motor going up */
            ph += (150 + 190 * u) / RATE;
            low += 0.2f * ((fmodf(ph, 1) < 0.5f ? 1 : -1) - low);
            v = 0.22f * low * sinf(ART_PI * u) + 0.45f * w * expf(-190 * t) + 0.25f * sinf(2 * ART_PI * 1240 * t) * expf(-60 * t);
        } else if (s == CYA_SND_LAND) {         /* steel on steel: a thud, a dull ring */
            low += 0.12f * (w - low);
            v = 0.75f * sinf(2 * ART_PI * (92 - 60 * t) * t) * expf(-15 * t) + 0.9f * low * expf(-38 * t) +
                0.16f * sinf(2 * ART_PI * 431 * t) * expf(-17 * t) + 0.1f * sinf(2 * ART_PI * 1013 * t) * expf(-26 * t);
        } else if (s == CYA_SND_HORN) {         /* two low reeds, a little apart */
            float a = fmodf(t * 116.5f, 1), b = fmodf(t * 155.6f, 1), env = clampf(u * 14, 0, 1) * clampf((1 - u) * 5, 0, 1);
            low += 0.09f * ((a - 0.5f) + 0.8f * (b - 0.5f) - low);
            low2 += 0.12f * (low - low2);
            v = 1.5f * env * low2;
        } else                                  /* a brass bell, twice, the second higher; a toll: lower, sinking */
            for (int b = 0; b < 2; b++) {
                float q = t - (s == CYA_SND_TOLL ? 0.24f : 0.15f) * b, f = s == CYA_SND_TOLL ? (b ? 311.1f : 440) : b ? 1046.5f : 784;
                if (q > 0) v += 0.3f * expf(-5.5f * q) * (sinf(2 * ART_PI * f * q) + 0.45f * sinf(2 * ART_PI * 2.76f * f * q) *
                                                          expf(-9 * q) + 0.25f * sinf(ART_PI * f * q));
            }
        c[i] = clampf(v, -1, 1) * clampf((n - i) / 400.0f, 0, 1);
    }
    clip[s] = c;
    len[s] = n;
}

void cya_sound(int s, float volume, float pitch, int delay_ms)
{
    if (!clip[s]) synth(s);
    if (clip[s]) snd_play_own(clip[s], len[s], volume, pitch, delay_ms);
}
