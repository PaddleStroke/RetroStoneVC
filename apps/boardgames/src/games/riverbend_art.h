/*
 * River Bend's pictures (RGBA, straight alpha; no SDL drawing: the menu's thread paints with them too) and sounds:
 * riverbend_art.c.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef RIVERBEND_ART_H
#define RIVERBEND_ART_H

#include "games/riverbend.h"

extern const uint8_t RIV_INK[2][3];             /* the players' colours: red, slate */
extern const uint8_t RIV_BLUE[3], RIV_FOAM[3];

/* the half widths of a bed, of its water and of a flume's water, in squares */
#define RIV_BED_R 0.155f
#define RIV_WATER_R 0.122f
#define RIV_FLUME_R 0.098f

/* into a picture (W x H): the meadow, n x n squares of c pixels, its top left corner at (x0, y0) */
void riv_paint_meadow(uint8_t *o, int W, int H, float x0, float y0, float c, int n);
/* a square's tile over it: its turf and its beds, dry (a crossing: the bed under the flume only) */
void riv_paint_tile(uint8_t *o, int W, int H, float x0, float y0, float c, int tile);
void riv_paint_flume(uint8_t *o, int W, int H, float x0, float y0, float c);
/* the water in one of a tile's beds (a crossing's bed 0: not where the flume covers it) */
void riv_paint_water(uint8_t *o, int W, int H, float x0, float y0, float c, int tile, int bed);
/* a spring in the frame: a pool in a ring of stones, r its radius */
void riv_paint_spring(uint8_t *o, int W, int H, float x, float y, float r);
void riv_paint_wheel(int size, uint8_t *rgba);  /* a mill's wheel, seen from above: it turns under the roof */
void riv_paint_roof(int player, int size, uint8_t *rgba);
void riv_paint_mill(int player, int size, uint8_t *rgba);   /* both */

/* the way through a square from side in to side out, f 0..1: a point of the unit square (y down) */
void riv_along(int in, int out, float f, float *u, float *v);

enum { RIV_SND_WATER, RIV_SND_WHEEL, RIV_SND_SPLASH, RIV_SND_BUILD, RIV_SNDS };
void riv_sound(int s, float volume, float pitch, int delay_ms);

#endif
