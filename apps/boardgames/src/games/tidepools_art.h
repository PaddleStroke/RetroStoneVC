/*
 * Ebb and Claw's pictures (RGBA, straight alpha; no SDL drawing: the menu's thread paints with them too) and sounds:
 * tidepools_art.c.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef TIDEPOOLS_ART_H
#define TIDEPOOLS_ART_H

#include "games/tidepools.h"

extern const uint8_t TIDE_INK[2][3];            /* the players' colours: coral, violet */
extern const uint8_t TIDE_BLUE[3], TIDE_SAND[TIDE_HIGH + 1][3];

/* a picture of the beach: its squares c pixels, square a7's top left corner at (x0, y0) */
typedef struct { uint8_t *o; int W, H; float x0, y0, c; } tide_sheet;
void tide_paint_beach(const tide_sheet *s, const tide_beach *b);              /* the sand and the rocks, dry */
void tide_paint_water(const tide_sheet *s, const tide_beach *b, int level);   /* the sea over it at a level */
void tide_paint_pool(int size, int pearls, int owner, uint8_t *rgba);         /* owner: 0 none, or 1 + the player */
void tide_paint_crab(int player, int size, uint8_t *rgba);
void tide_paint_pearl(int size, uint8_t *rgba);
/* the tide table: a column for each level of the table along the picture (from the top down when it stands), the
 * sand's bands across it, the water standing in them; tide_chart_at: column i's centre at the water's top */
void tide_paint_chart(uint8_t *o, int W, int H, int x0, int y0, int w, int h, const tide_beach *b);
void tide_chart_at(int w, int h, const tide_beach *b, int i, float *x, float *y);

enum { TIDE_SND_WAVE, TIDE_SND_EBB, TIDE_SND_PEARL, TIDE_SND_SPLASH, TIDE_SNDS };
void tide_sound(int s, float volume, float pitch, int delay_ms);

#endif
