/*
 * Yoté's pictures, painted by code: the ground under the village tree (ochre sand, the shade of leaves, the holes scooped
 * by hand with the sand heaped round them, the lines drawn with a finger), the pebbles, the sticks (planted in a hole, or
 * lying in the hand); and its sounds, synthesised: sand, stone, wood, a balafon's bars.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef YOTE_ART_H
#define YOTE_ART_H

#include <stdint.h>

#define YTA_LOOKS 6                             /* pebbles and sticks of different looks */
#define YTA_FOOT 0.8f                           /* a planted stick's foot, down its picture */

/* a picture (W x H) with the ground in its rectangle x0..x1, y0..y1: cols x rows holes c pixels apart, the first cell's
 * corner at (gx, gy); lines drawn in the sand (pixels) */
typedef struct {
    uint8_t *o;
    int W, H, x0, y0, x1, y1;
    float gx, gy, c;
    int cols, rows, twigs, lines;                /* twigs: how many throw their shade on it */
    float line[3][4];
} yta_ground;
void yta_paint_ground(const yta_ground *g);

void yta_paint_pebble(int look, int size, uint8_t *rgba);
void yta_paint_stick(int look, int planted, int size, uint8_t *rgba);   /* upright; planted: its foot in the sand */
void yta_paint_shade(int size, uint8_t *rgba);  /* a planted stick's shadow on the sand, from its foot in the middle */

enum { YTA_SND_SAND, YTA_SND_STAB, YTA_SND_SWISH, YTA_SND_STONE, YTA_SND_WOOD, YTA_SND_BAR, YTA_SNDS };
void yta_sound(int s, float volume, float pitch, int delay_ms);

#endif
