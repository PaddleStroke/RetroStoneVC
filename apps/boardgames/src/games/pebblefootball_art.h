/*
 * Pebble Football's pictures, painted by code: the beach (raked sand, the lines traced in it, each player's end: white
 * shell sand, dark wet sand), the pebbles, the beach ball, the flags; and its sounds, synthesised: pebbles knocking, the
 * ball's hops, a goal.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef PEBBLEFOOTBALL_ART_H
#define PEBBLEFOOTBALL_ART_H

#include <stdint.h>

#define PBF_SIDE 0.72f                          /* sand beside the outer points, in cells; past the goal lines: */
#define PBF_END 1.42f
#define PBF_PEBBLES 12                          /* pebbles of different looks */

/* a picture (W x H) with the beach in it: w x h points c pixels apart, the top left one at (x0, y0); lie: the beach on
 * its side, player 0's end at the left */
typedef struct { uint8_t *o; int W, H; float x0, y0, c; int w, h, lie; } pbf_sheet;
void pbf_at(const pbf_sheet *s, float x, float y, float *px, float *py);   /* point (x, y), y up as in the rules */
void pbf_paint_beach(const pbf_sheet *s, int px0, int py0, int px1, int py1);   /* the sand's rectangle */

void pbf_paint_pebble(int look, int size, uint8_t *rgba);
void pbf_paint_ball(int size, uint8_t *rgba);   /* its panels, flat: it turns as it rolls */
void pbf_paint_shine(int size, uint8_t *rgba);  /* the light on it: it does not turn */
void pbf_paint_flag(int player, int size, uint8_t *rgba);   /* its foot at (0.3, 0.92) of the picture */

enum { PBF_SND_KNOCK, PBF_SND_HOP, PBF_SND_LAND, PBF_SND_GOAL, PBF_SNDS };
void pbf_sound(int s, float volume, float pitch, int delay_ms);

#endif
