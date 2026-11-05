/*
 * Defuse the Bomb's neon look: a night-blue board, a faint grid of dots, glowing tubes for traces (violet on top,
 * teal under), a white core in a cyan glow at 1, outlined symbols, magenta and blue cables (defuse_look_kit.c draws).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "games/defuse_look.h"

static void surface(const df_scene *s, const dfl_style *st)
{
    box b = s->board;
    static const uint8_t dots[3] = {44, 44, 92}, frame[3] = {110, 80, 200};
    ui_shadow_flat(b.x + b.w / 2 + 0.1f * s->cell, b.y + b.h / 2 + 0.15f * s->cell, b.w, b.h, 0.7f);
    ui_fill(b.x, b.y, b.w, b.h, st->bg[0], st->bg[1], st->bg[2], 255);
    dfl_grid(b, s->cell, 2, dots, 200, 1);
    float f = 0.16f * s->cell;
    box o = {b.x + f, b.y + f, b.w - 2 * f, b.h - 2 * f};
    dfl_frame(o, 1.5f, frame);
    for (int k = 0; k < 4; k++)
        dfl_cross(k & 1 ? b.x + b.w - 3 * f : b.x + 3 * f, k & 2 ? b.y + b.h - 3 * f : b.y + 3 * f, 2.2f * f, 1.2f, frame);
}

static const dfl_style STYLE = {
    .surface = surface, .bg = {14, 14, 34},
    .layer = {{112, 82, 204}, {40, 120, 170}}, .rim = 0.35f, .bottom_a = 0.55f,
    .core = {220, 255, 255}, .glow = {60, 200, 255}, .glow_a = 0.6f,
    .ring = {150, 120, 240}, .ring_a = 1,
    .schematic = 1, .chip = {22, 22, 48}, .chip_hi = {110, 80, 200},
    .gate_fill = {16, 16, 38}, .gate_on = {30, 70, 100}, .gate_ink = {226, 238, 255},
    .panel = {22, 22, 48}, .panel_hi = {110, 80, 200}, .screen = {12, 4, 18},
    .sw_body = {22, 22, 48}, .cap_on = {170, 250, 255}, .cap_off = {60, 50, 110},
    .batt = {22, 22, 48}, .batt_end = {110, 236, 255}, .can = {30, 26, 70},
    .cab = {{240, 60, 170}, {80, 120, 255}, {250, 220, 60}, {170, 110, 255}},
    .ink = {150, 120, 240},
};

static void board(const df_scene *s) { dfl_board(s, &STYLE); }
const df_look df_look_neon = {"neon", board};
