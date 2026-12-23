/*
 * Defuse the Bomb's paper look: Trace Route's paper look (pcbroute_look_paper.c) for a bomb. The designer's drawing
 * of the board on cream engineering paper (a faint grid, the cells ruled stronger), in the house frame: the board's
 * outline in ink with its corner marks; each layer a coloured ink (the top vermilion, the bottom deep blue and
 * fainter), its rim a shade darker where the ink pools; pads as neat inked rings round their drills, vias as small
 * double circles; the parts as fine ink footprints with their symbols; a trace carrying 1 a bright core and a yellow
 * highlighter's halo (defuse_look_kit.c draws all but the paper).
 * Cached: the paper, made again when the board's size or place changes.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>

#include "art.h"
#include "games/defuse_look.h"
#include "games/pzkit.h"

static const uint8_t PAPER[3] = {246, 240, 226}, INK[3] = {54, 48, 46}, GRID[3] = {72, 136, 146};

static struct paper { uint32_t key; SDL_Texture *t; int w, h; } base[2];   /* (the board in play, the picker's card) */

static void line(uint8_t *o, int W, int H, float ax, float ay, float bx, float by, float lw, const uint8_t rgb[3], float a)
{
    pzk_stroke(o, W, H, ax, ay, bx, by, lw / 2, rgb, a);
}

/* the paper: the frame, cream paper, the engineering grid, the board's outline and its corner marks (as Trace Route's) */
static void make_base(struct paper *pic, const df_scene *s)
{
    const df_level *D = s->D;
    float c = s->cell;
    box b = s->board;
    int fr = (int)fmaxf(3, fminf(roundf(0.2f * c), floorf(0.27f * c) - 1));
    int pw = (int)ceilf(b.w) - 2 * fr, ph = (int)ceilf(b.h) - 2 * fr, W = pw + 2 * fr, H = ph + 2 * fr;
    if (pw < 4 || ph < 4) return;
    uint8_t *o = malloc((size_t)W * H * 4);
    if (!o) return;
    art_plank(pw, ph, fr, o);
    float edge = fmaxf(3, 0.012f * pw);
    for (int y = fr; y < fr + ph; y++)          /* cream paper, fine fibres, a shade darker by the frame */
        for (int x = fr; x < fr + pw; x++) {
            float d = fminf(fminf(x - fr, fr + pw - 1 - x), fminf(y - fr, fr + ph - 1 - y));
            float sh = 1 + 0.016f * art_noise(x, y) + 0.012f * art_noise(x / 5 + 31, y / 5 + 17) -
                       0.06f * clampf(1 - d / edge, 0, 1);
            uint8_t *p = o + 4 * ((size_t)y * W + x);
            for (int j = 0; j < 3; j++) p[j] = (uint8_t)clampf(PAPER[j] * sh, 0, 255);
            p[3] = 255;
        }
    float gx = s->x0 - floorf(b.x), gy = s->y0 - floorf(b.y);   /* cell (0, 0)'s top left in the picture */
    int sub = c >= 20 ? 4 : c >= 10 ? 2 : 1;
    for (int k = -sub * 2; k <= (D->w + 2) * sub; k++) {   /* the engineering grid, over the whole paper */
        float x = gx + k * c / sub;
        if (x < fr || x > fr + pw - 1) continue;
        art_tint_rect(o, W, H, x - 0.5f, (float)fr, x + 0.5f, (float)(fr + ph), GRID, k % sub ? 0.06f : 0.13f);
    }
    for (int k = -sub * 2; k <= (D->h + 4) * sub; k++) {
        float y = gy + k * c / sub;
        if (y < fr || y > fr + ph - 1) continue;
        art_tint_rect(o, W, H, (float)fr, y - 0.5f, (float)(fr + pw), y + 0.5f, GRID, k % sub ? 0.06f : 0.13f);
    }
    float lw = fmaxf(1.2f, 0.06f * c), bw = D->w * c, bh = D->h * c, m = 0.22f * c;
    float x0 = gx - m, y0 = gy - m, x1 = gx + bw + m, y1 = gy + bh + m;   /* the board's outline, corner marks outside */
    line(o, W, H, x0, y0, x1, y0, lw, INK, 0.85f);
    line(o, W, H, x0, y1, x1, y1, lw, INK, 0.85f);
    line(o, W, H, x0, y0, x0, y1, lw, INK, 0.85f);
    line(o, W, H, x1, y0, x1, y1, lw, INK, 0.85f);
    float t = 0.24f * c, g = 0.1f * c;
    for (int k = 0; k < 4; k++) {
        float cx = k & 1 ? x1 : x0, cy = k & 2 ? y1 : y0, sx = k & 1 ? 1 : -1, sy = k & 2 ? 1 : -1;
        line(o, W, H, cx + sx * g, cy, cx + sx * (g + t), cy, lw * 0.7f, INK, 0.6f);
        line(o, W, H, cx, cy + sy * g, cx, cy + sy * (g + t), lw * 0.7f, INK, 0.6f);
    }
    ui_free(&pic->t);
    pic->t = ui_tex(W, H, o);
    pic->w = W;
    pic->h = H;
    free(o);
}

static void surface(const df_scene *s, const dfl_style *st)
{
    (void)st;
    box b = s->board;
    uint32_t key = 2166136261u;
    float k[6] = {b.w, b.h, s->cell, s->x0 - floorf(b.x), s->y0 - floorf(b.y), (float)art_frame_is_light()};
    const uint8_t *p = (const uint8_t *)k;
    for (size_t i = 0; i < sizeof k; i++) { key ^= p[i]; key *= 16777619u; }
    key ^= (uint32_t)(s->D->w * 31 + s->D->h);
    static int last;                            /* the one drawn last: the other one goes */
    int i = key == base[0].key && base[0].t ? 0 : key == base[1].key && base[1].t ? 1 : -1;
    if (i < 0) {
        i = !last;
        base[i].key = key;
        make_base(&base[i], s);
    }
    last = i;
    ui_shadow_flat(b.x + b.w / 2 + 0.08f * s->cell, b.y + b.h / 2 + 0.12f * s->cell, b.w, b.h, 0.6f);
    if (base[i].t) ui_put(base[i].t, floorf(b.x), floorf(b.y), (float)base[i].w, (float)base[i].h);
}

static const dfl_style STYLE = {
    .surface = surface, .bg = {246, 240, 226},
    .layer = {{210, 74, 42}, {38, 72, 146}}, .rim = 0.28f, .bottom_a = 0.5f,
    .core = {255, 246, 196}, .glow = {255, 222, 60}, .glow_a = 0.55f,
    .ring = {54, 48, 46}, .ring_a = 0.9f,
    .schematic = 1, .chip = {250, 246, 236}, .chip_hi = {54, 48, 46},
    .gate_fill = {248, 243, 230}, .gate_on = {255, 232, 140}, .gate_ink = {54, 48, 46},
    .panel = {58, 60, 66}, .panel_hi = {150, 154, 162}, .screen = {26, 10, 10}, .screws = 1,
    .sw_body = {246, 240, 226}, .cap_on = {255, 214, 70}, .cap_off = {70, 66, 64},
    .batt = {232, 226, 212}, .batt_end = {54, 48, 46}, .can = {236, 228, 210},
    .cab = {{214, 64, 60}, {52, 88, 190}, {232, 170, 40}, {70, 70, 76}},
    .ink = {54, 48, 46},
};

static void board(const df_scene *s) { dfl_board(s, &STYLE); }
const df_look df_look_paper = {"paper", board};
