/*
 * Cut and Join's pictures and sounds (cutjoin_art.c), for its screen (cutjoin.c).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef CUTJOIN_ART_H
#define CUTJOIN_ART_H

#include <stdint.h>

#include "games/cutjoin.h"

/* where the map lies in a picture or on the screen */
typedef struct {
    float x0, y0, w, h;                         /* the whole board, both halves, pixels */
    float q;                                    /* 100 of the map's units: the size of all that stands on it */
    int across;                                 /* 1: player 0's cliff at the left, the other's right (a wide screen); 0: below, above */
    int flipped;                                /* turned half round */
} cj_view;
void cj_view_fit(cj_view *v);                   /* q and across, from w and h */
void cj_at(const cj_view *v, int half, float x, float y, float *sx, float *sy);
/* (half: whose, 0 or 1; x, y: a place of its map) */
/* a rope's curve: its two ends and the point it leans to (a quadratic Bezier), from the slack it was tied with */
typedef struct { float x[3], y[3]; } cj_curve;
cj_curve cj_lie(const cj_view *v, const cj_map *m, int half, int rope);
void cj_on(const cj_curve *c, float t, float *x, float *y);

extern const uint8_t CJ_SCARF[2][3];            /* the two goats' colours */

void cj_paint_canyon(uint8_t *o, int W, int H, const cj_view *v, const cj_map *m);   /* W x H, the view inside */
/* a rope drawn into a picture: bare, planked, or its two ends hanging */
void cj_paint_rope(uint8_t *o, int W, int H, const cj_view *v, const cj_map *m, int half, int rope, int state);
void cj_paint_goat(int player, int size, uint8_t *rgba);   /* its face: the player's token */
void cj_paint_shears(int player, int shut, int size, uint8_t *rgba);   /* with its colour's handles; shut 1: closed */
void cj_paint_cabbage(int bites, int size, uint8_t *rgba);   /* the prize; 0..3 mouthfuls gone */
void cj_paint_strand(int len, int wide, uint8_t *rgba);    /* a rope stretched: len x wide */
void cj_paint_slat(int w, int h, uint8_t *rgba);           /* a plank, its long side down */

enum { CJ_SND_SNIP, CJ_SND_KNOCK, CJ_SND_TIE, CJ_SND_PLUCK, CJ_SND_BLEAT, CJ_SND_MUNCH, CJ_SNDS };
void cj_sound(int s, float volume, float pitch, int delay_ms);

#endif
