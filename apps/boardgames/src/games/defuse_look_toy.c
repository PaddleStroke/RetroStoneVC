/*
 * Defuse the Bomb's toy look: an orange board in a dark frame, screwed down; fat cream
 * traces on the top layer, rust-brown ones under them, a white-hot core and a halo at 1; grey chips, chunky slide
 * switches (the knob up and bright: on), a steel module with its red display, bright cables (defuse_look_kit.c draws).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "games/defuse_look.h"

static void surface(const df_scene *s, const dfl_style *st)
{
    box b = s->board;
    static const uint8_t frame[3] = {40, 40, 46}, rim[3] = {200, 90, 22};
    float f = 0.28f * s->cell;
    ui_shadow_flat(b.x + b.w / 2 + 0.1f * s->cell, b.y + b.h / 2 + 0.15f * s->cell, b.w, b.h, 0.8f);
    ui_fill(b.x, b.y, b.w, b.h, frame[0], frame[1], frame[2], 255);
    ui_fill(b.x + f, b.y + f, b.w - 2 * f, b.h - 2 * f, st->bg[0], st->bg[1], st->bg[2], 255);
    box in = {b.x + f, b.y + f, b.w - 2 * f, b.h - 2 * f};
    dfl_frame(in, 2, rim);
    for (int k = 0; k < 4; k++)
        dfl_screw(k & 1 ? b.x + b.w - 0.55f * s->cell : b.x + 0.55f * s->cell,
                  k & 2 ? b.y + b.h - 0.55f * s->cell : b.y + 0.55f * s->cell, 0.4f * s->cell);
}

static const dfl_style STYLE = {
    .surface = surface, .bg = {232, 112, 32},
    .layer = {{250, 232, 190}, {120, 50, 14}}, .rim = 0.22f, .bottom_a = 0.55f,
    .core = {255, 255, 236}, .glow = {255, 250, 190}, .glow_a = 0.55f,
    .ring = {120, 56, 16}, .ring_a = 0.8f,
    .chip = {62, 64, 72}, .chip_hi = {130, 134, 144},
    .gate_fill = {62, 64, 72}, .gate_on = {130, 116, 60}, .gate_ink = {242, 242, 238},
    .panel = {184, 190, 200}, .panel_hi = {236, 240, 246}, .screen = {26, 10, 10}, .screws = 1,
    .sw_body = {42, 44, 50}, .cap_on = {255, 230, 90}, .cap_off = {96, 98, 106},
    .batt = {52, 172, 82}, .batt_end = {250, 250, 240}, .can = {150, 102, 204},
    .cab = {{226, 48, 44}, {40, 110, 230}, {250, 200, 30}, {242, 242, 236}},
    .ink = {250, 236, 200},
};

static void board(const df_scene *s) { dfl_board(s, &STYLE); }
const df_look df_look_toy = {"toy", board};
