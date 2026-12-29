/*
 * A hand that shows, without a word, what a finger can do: a white glove pointing, drawn faint over the board, that
 * comes to a place, presses, drags, and goes. It plays only while nothing is asked of the screen: the player may move
 * and touches nothing. It comes as long as the device's owner has never made that gesture (one byte kept in the save
 * store), and never again after that. A touch sends it away; it changes nothing in the game.
 *
 *     static ghost_hand hint = {.key = "riverbend/lay"};
 *     int ms = gh_ms(&hint, idle);                each frame drawn: ms of the show, -1 none
 *     gh_draw(x, y, size, down, alpha, deg);      its finger tip at (x, y)
 *     gh_learnt(&hint);                           the person made the gesture (from press() or release() only)
 *
 * Static inline functions, as in pzkit.h: a game is built from its own files.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef GHOSTHAND_H
#define GHOSTHAND_H

#include "games/pzkit.h"
#include "shell.h"

#define GH_SOON 900                             /* ms untouched before it comes */

typedef struct {
    const char *key;                            /* in the save store */
    int read, known, idle;
    Uint32 since;                               /* untouched since then */
} ghost_hand;

static inline int gh_known(ghost_hand *h)
{
    if (!h->read) {
        uint8_t b = 0;
        h->read = 1;
        h->known = ui_save_get(h->key, &b, 1) == 1 && b;
    }
    return h->known;
}

static inline void gh_learnt(ghost_hand *h)
{
    uint8_t b = 1;
    if (gh_known(h)) return;
    h->known = 1;
    ui_save_set(h->key, &b, 1);
}

static inline int gh_ms(ghost_hand *h, int idle)
{
    if (!idle || !h->idle) h->since = ui_ms();
    h->idle = idle;
    if (!idle || gh_known(h)) return -1;
    ui_animate();
    return (int)(ui_ms() - h->since) - GH_SOON;
}

/* how far a stretch of the show from t0 to t1 has gone, eased, 0..1 */
static inline float gh_go(int ms, int t0, int t1) { return ui_ease(clampf((ms - t0) / (float)(t1 - t0), 0, 1)); }

/* the glove, its finger tip at (0.30, 0.06) of the picture, leaning a little */
static inline void gh_paint(int size, uint8_t *o)
{
    static const float BONE[8][5] = {           /* from, to, how thick */
        {0.33f, 0.125f, 0.42f, 0.50f, 0.068f},  /* the pointing finger */
        {0.53f, 0.41f, 0.55f, 0.55f, 0.066f},   /* the three folded ones */
        {0.645f, 0.43f, 0.66f, 0.56f, 0.062f}, {0.75f, 0.47f, 0.745f, 0.58f, 0.055f},
        {0.225f, 0.53f, 0.42f, 0.70f, 0.062f},  /* the thumb */
        {0.48f, 0.61f, 0.67f, 0.61f, 0.125f},   /* the palm */
        {0.53f, 0.70f, 0.65f, 0.70f, 0.125f}, {0.50f, 0.87f, 0.70f, 0.85f, 0.060f}};   /* and the cuff */
    static const uint8_t INK[3] = {44, 34, 40}, GLOVE[3] = {255, 252, 244}, SHADE[3] = {206, 204, 214};
    float s = (float)size, line = 0.032f * s;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float px = x + 0.5f, py = y + 0.5f, d = 1e9f, seam = 1e9f;
            for (int i = 0; i < 8; i++) {
                const float *b = BONE[i];
                float e = pzk_seg_dist(px, py, b[0] * s, b[1] * s, b[2] * s, b[3] * s) - b[4] * s;
                d = fminf(d, e);
            }
            for (int i = 0; i < 3; i++) {       /* between the folded fingers */
                static const float CUT[3][4] = {{0.475f, 0.43f, 0.49f, 0.56f}, {0.595f, 0.42f, 0.605f, 0.55f}, {0.705f, 0.45f, 0.705f, 0.56f}};
                seam = fminf(seam, pzk_seg_dist(px, py, CUT[i][0] * s, CUT[i][1] * s, CUT[i][2] * s, CUT[i][3] * s));
            }
            seam = fminf(seam, pzk_seg_dist(px, py, 0.46f * s, 0.80f * s, 0.74f * s, 0.78f * s));   /* the cuff's edge */
            uint8_t *p = o + 4 * ((size_t)y * size + x);
            memset(p, 0, 4);
            pzk_over(p, INK, clampf(line - d + 0.5f, 0, 1));
            pzk_over(p, GLOVE, clampf(-d + 0.5f, 0, 1));
            if (d < 0) pzk_over(p, SHADE, 0.55f * clampf((px + py - 1.18f * s) / (0.25f * s), 0, 1));
            if (d < 0) pzk_over(p, INK, clampf(0.4f * line - seam + 0.5f, 0, 1));
        }
}

/* the hand size across, its finger tip at (x, y); down 0..1: the finger on the glass, a ring round it; deg: the hand
 * turned round its tip, 180 the one of the player at the top, face to face */
static inline void gh_draw(float x, float y, float size, float down, float alpha, float deg)
{
    static SDL_Texture *t;
    static int made;
    int d = (int)size;
    if (alpha <= 0 || d < 8) return;
    if (!t || made != d) {
        uint8_t *o = ui_buf(d, d);
        gh_paint(d, o);
        ui_free(&t);
        t = ui_tex(d, d, o);
        made = d;
    }
    if (down > 0) {                             /* where it presses: a pale spot, a ring going out */
        pzk_dot(x, y, (0.30f + 0.22f * down) * size, 0.10f * size, (pzk_rgba){255, 236, 150, (Uint8)(150 * alpha * down)}, 0);
        pzk_dot(x, y, 0.16f * size, 0, (pzk_rgba){255, 255, 255, (Uint8)(210 * alpha * down)}, 0);
    }
    float k = 1.10f - 0.10f * down, a = deg * ART_PI / 180, w = k * size;   /* lifted: nearer to the eye */
    float ox = (0.5f - 0.30f) * w, oy = (0.5f - 0.06f) * w + (1 - down) * 0.10f * size;
    float cx = x + ox * cosf(a) - oy * sinf(a), cy = y + ox * sinf(a) + oy * cosf(a);
    ui_shadow_flat(cx, cy + (1 - down) * 0.05f * size, 0.5f * w, 0.6f * w, 0.5f * alpha);
    SDL_SetTextureAlphaMod(t, (Uint8)(240 * clampf(alpha, 0, 1)));
    ui_put_rot(t, cx, cy, w, w, deg);
    SDL_SetTextureAlphaMod(t, 255);
}

/* the most used show: it comes from below the place, taps it at GH_TAP, waits, goes; over at GH_TAPPED */
#define GH_TAP 620
#define GH_TAPPED 2000
static inline void gh_tap(float x, float y, float size, int ms, float deg)
{
    if (ms < 0 || ms >= GH_TAPPED) return;
    float in = gh_go(ms, 0, GH_TAP - 120), out = gh_go(ms, 1600, GH_TAPPED), e = deg != 0 ? -1.0f : 1.0f;
    float down = gh_go(ms, GH_TAP - 100, GH_TAP) * (1 - gh_go(ms, 1100, 1250));
    float away = (1 - in + 0.6f * out) * 0.9f * size;
    gh_draw(x + e * 0.5f * away, y + e * away, size, down, in * (1 - out), deg);
}

/* the same where a first tap shows the move and a second one plays it: at GH_TAP and GH_TAP2; over at GH_TWICE */
#define GH_TAP2 2100
#define GH_TWICE 3300
static inline void gh_tap_twice(float x, float y, float size, int ms, float deg)
{
    if (ms < 0 || ms >= GH_TWICE) return;
    float in = gh_go(ms, 0, GH_TAP - 120), out = gh_go(ms, GH_TWICE - 400, GH_TWICE), e = deg != 0 ? -1.0f : 1.0f;
    float down = gh_go(ms, GH_TAP - 100, GH_TAP) * (1 - gh_go(ms, 920, 1070)) +
                 gh_go(ms, GH_TAP2 - 100, GH_TAP2) * (1 - gh_go(ms, GH_TAP2 + 300, GH_TAP2 + 450));
    float away = (1 - in + 0.6f * out) * 0.9f * size;
    gh_draw(x + e * 0.5f * away, y + e * away, size, down, in * (1 - out), deg);
}

#endif
