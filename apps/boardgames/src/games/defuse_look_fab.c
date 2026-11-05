/*
 * Defuse the Bomb's real board look: a green solder-masked board screwed down at its corners, copper traces under the
 * mask (the bottom ones darker, seen through the board), a bright core at 1, black chips with their gates' symbols,
 * gold pads, a black module with its red display (defuse_look_kit.c draws).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "games/defuse_look.h"

static void surface(const df_scene *s, const dfl_style *st)
{
    box b = s->board;
    static const uint8_t edge[3] = {14, 60, 30}, silk[3] = {200, 220, 200};
    ui_shadow_flat(b.x + b.w / 2 + 0.1f * s->cell, b.y + b.h / 2 + 0.15f * s->cell, b.w, b.h, 0.7f);
    ui_fill(b.x, b.y, b.w, b.h, edge[0], edge[1], edge[2], 255);
    ui_fill(b.x + 2, b.y + 2, b.w - 4, b.h - 4, st->bg[0], st->bg[1], st->bg[2], 255);
    float in = 0.18f * s->cell;
    box f = {b.x + in, b.y + in, b.w - 2 * in, b.h - 2 * in};
    dfl_frame(f, 1, silk);
    for (int k = 0; k < 4; k++)
        dfl_screw(k & 1 ? b.x + b.w - 0.3f * s->cell : b.x + 0.3f * s->cell,
                  k & 2 ? b.y + b.h - 0.3f * s->cell : b.y + 0.3f * s->cell, 0.36f * s->cell);
}

static const dfl_style STYLE = {
    .surface = surface, .bg = {26, 108, 52},
    .layer = {{62, 156, 84}, {16, 70, 36}}, .rim = 0.3f, .bottom_a = 0.7f,
    .core = {255, 236, 170}, .glow = {255, 232, 140}, .glow_a = 0.4f,
    .ring = {214, 176, 92}, .ring_a = 1,
    .chip = {34, 34, 38}, .chip_hi = {90, 90, 98},
    .gate_fill = {34, 34, 38}, .gate_on = {120, 100, 40}, .gate_ink = {232, 232, 226},
    .panel = {40, 40, 44}, .panel_hi = {110, 110, 118}, .screen = {22, 8, 8}, .screws = 1,
    .sw_body = {36, 36, 40}, .cap_on = {250, 236, 200}, .cap_off = {80, 82, 88},
    .batt = {40, 40, 44}, .batt_end = {226, 176, 52}, .can = {120, 140, 196},
    .cab = {{218, 50, 40}, {44, 104, 214}, {240, 192, 36}, {236, 236, 228}},
    .ink = {232, 232, 226},
};

static void board(const df_scene *s) { dfl_board(s, &STYLE); }
const df_look df_look_fab = {"fab", board};
