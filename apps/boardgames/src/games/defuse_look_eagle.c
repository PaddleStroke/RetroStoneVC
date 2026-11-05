/*
 * Defuse the Bomb's Eagle look: a CAD layout on black, a grid of dots, a red frame with its corner marks, the top
 * layer red and the bottom one blue (Eagle's own), green pads, a white-hot core at 1, the parts as outlined symbols
 * (defuse_look_kit.c draws).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "games/defuse_look.h"

static void surface(const df_scene *s, const dfl_style *st)
{
    box b = s->board;
    static const uint8_t dots[3] = {70, 70, 78}, red[3] = {200, 44, 44};
    ui_fill(b.x, b.y, b.w, b.h, st->bg[0], st->bg[1], st->bg[2], 255);
    dfl_grid(b, s->cell / 2, 1.5f, dots, 200, 1);
    float f = 0.16f * s->cell;
    box o = {b.x + f, b.y + f, b.w - 2 * f, b.h - 2 * f}, i = {b.x + 2 * f, b.y + 2 * f, b.w - 4 * f, b.h - 4 * f};
    dfl_frame(o, 1.5f, red);
    dfl_frame(i, 1, red);
    for (int k = 0; k < 4; k++)
        dfl_cross(k & 1 ? b.x + b.w - 4 * f : b.x + 4 * f, k & 2 ? b.y + b.h - 4 * f : b.y + 4 * f, 2.4f * f, 1.2f, red);
}

static const dfl_style STYLE = {
    .surface = surface, .bg = {10, 10, 12},
    .layer = {{200, 44, 44}, {40, 70, 220}}, .rim = 0.15f, .bottom_a = 0.6f,
    .core = {255, 250, 220}, .glow = {255, 240, 120}, .glow_a = 0.35f,
    .ring = {60, 200, 64}, .ring_a = 1,
    .schematic = 1, .chip = {14, 14, 16}, .chip_hi = {200, 44, 44},
    .gate_fill = {14, 14, 16}, .gate_on = {90, 80, 20}, .gate_ink = {236, 236, 236},
    .panel = {16, 16, 18}, .panel_hi = {200, 200, 200}, .screen = {22, 6, 6},
    .sw_body = {18, 18, 20}, .cap_on = {255, 240, 120}, .cap_off = {70, 70, 76},
    .batt = {18, 18, 20}, .batt_end = {236, 236, 236}, .can = {24, 24, 28},
    .cab = {{222, 56, 52}, {60, 110, 240}, {240, 210, 50}, {230, 230, 230}},
    .ink = {236, 236, 236},
};

static void board(const df_scene *s) { dfl_board(s, &STYLE); }
const df_look df_look_eagle = {"eagle", board};
