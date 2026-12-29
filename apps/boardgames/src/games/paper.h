/*
 * The squared paper of the pencil games (Pencil Football, Pencil Grand Prix): its colours, the sheet and its ruling, a
 * crayon's or a pencil's stroke, painted into a picture (RGBA, straight alpha).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * Static inline functions, as in pzkit.h: the build takes a game's own files only.
 */
#ifndef PAPER_H
#define PAPER_H

#include "games/pzkit.h"

static const uint8_t PAPER[3] = {250, 246, 234}, RULE[3] = {120, 160, 196}, GRAPHITE[3] = {66, 64, 70};

/* the grain of a crayon on paper: 0 (the paper shows) .. 1 */
static inline float paper_grain(int x, int y)
{
    return clampf(0.86f + 0.5f * art_noise(x, y) + 0.4f * art_noise(x / 2 + 57, y / 2 + 91), 0, 1);
}

/* a crayon's stroke over a picture, r pixels from its middle: round ends, grain, a slight waver (seed) */
static inline void paper_crayon(uint8_t *o, int W, int H, float ax, float ay, float bx, float by, float r,
                                const uint8_t rgb[3], float a, int seed)
{
    float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, l = sqrtf(l2);
    if (l < 0.01f) return;
    float ph = 6.28f * art_hash(seed, 3), am = 0.16f * r;
    int x0 = (int)floorf(fminf(ax, bx) - r - 2), x1 = (int)ceilf(fmaxf(ax, bx) + r + 2);
    int y0 = (int)floorf(fminf(ay, by) - r - 2), y1 = (int)ceilf(fmaxf(ay, by) + r + 2);
    for (int y = y0 < 0 ? 0 : y0; y < H && y <= y1; y++)
        for (int x = x0 < 0 ? 0 : x0; x < W && x <= x1; x++) {
            float px = x + 0.5f - ax, py = y + 0.5f - ay, t = clampf((px * dx + py * dy) / l2, 0, 1);
            float wob = am * sinf(ph + 5.5f * t) * 4 * t * (1 - t);   /* none at the ends: the lines meet */
            float ex = px - t * dx + wob * dy / l, ey = py - t * dy - wob * dx / l;
            float c = clampf(r - hypotf(ex, ey) + 0.5f, 0, 1);
            if (c > 0) pzk_over(o + 4 * ((size_t)y * W + x), rgb, a * c * paper_grain(x + 13 * seed, y));
        }
}

/* a pixel of the bare sheet: its fibres, a shade darker within `edge` pixels of its border (d: how far it is) */
static inline void paper_pixel(uint8_t *p, int x, int y, float d, float edge)
{
    float sh = 1 + 0.018f * art_noise(x, y) + 0.012f * art_noise(x / 5 + 31, y / 5 + 17) -
               0.07f * clampf(1 - d / edge, 0, 1);
    for (int j = 0; j < 3; j++) p[j] = (uint8_t)clampf(PAPER[j] * sh, 0, 255);
    p[3] = 255;
}

/* the squares ruled over the sheet [px0, px1) x [py0, py1), c pixels each, one crossing at (x0, y0) */
static inline void paper_rule(uint8_t *o, int W, int H, int px0, int py0, int px1, int py1, float x0, float y0, float c)
{
    float rule = fmaxf(0.475f, 0.015f * c + 0.2f);
    for (float x = x0 - c * ceilf((x0 - px0) / c); x < px1; x += c)
        if (x >= px0) art_tint_rect(o, W, H, x - rule, (float)py0, x + rule, (float)py1, RULE, 0.5f);
    for (float y = y0 - c * ceilf((y0 - py0) / c); y < py1; y += c)
        if (y >= py0) art_tint_rect(o, W, H, (float)px0, y - rule, (float)px1, y + rule, RULE, 0.5f);
}

#endif
