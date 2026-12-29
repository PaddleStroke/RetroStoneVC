/*
 * Tipping Tide's pictures and sounds (lastplank_art.c), for its screen (lastplank.c).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef LASTPLANK_ART_H
#define LASTPLANK_ART_H

#include <stdint.h>

#include "games/lastplank.h"

/* where the bay lies in a picture or on the screen; the plank's lower edge turns about the pivot, the barrel's top */
typedef struct {
    float x0, y0, w, h;                         /* the bay, pixels */
    float px, py;                               /* the pivot */
    float pitch, thick;                         /* a place's width, the plank's thickness */
    float slope;                                /* the sine of the plank's angle for a lean of 1 */
    float tall;                                 /* a member's picture (square, its feet at the bottom's middle) */
    int variant;
} lp_view;
void  lp_view_fit(lp_view *v);                  /* px... from x0, y0, w, h and the variant */
float lp_sea_y(const lp_view *v, float sea);    /* where the sea stands (lp_sea()'s measure): exact */
/* the point `up` pixels over the plank's top at d places from the barrel, the plank's sine s */
void  lp_on(const lp_view *v, float s, float d, float up, float *x, float *y);

#define LP_FOOT 0.985f                          /* a member's feet: this far down its picture */
/* the number on a member's belly (the gull's: on the tag of its rope): how far over its feet, how high; parts of the
 * picture */
void  lp_belly(int kind, float *up, float *high);

/* the sky and the far shore, down to y shore, at noon or at dusk: the same clouds. The light comes from sun * w; the
 * sun itself is lp_paint_sun()'s, at lp_sun() (dusk 0..1), or painted in (disc) */
void lp_paint_bay(uint8_t *o, int w, int h, float shore, int dusk, float sun, int disc);
void lp_sun(int w, int h, float shore, float dusk, float *y, float *r);
void lp_paint_sun(int size, uint8_t *o);
void lp_paint_water(uint8_t *o, int w, int h);              /* from the surface down */
void lp_paint_barrel(uint8_t *o, int size);                 /* seen from its end */
void lp_paint_rock(uint8_t *o, int w, int h);               /* what the barrel lies on */
void lp_paint_plank(uint8_t *o, int w, int h, int n);      /* its n places */
/* a member of a player's crew; afraid 1: its eyes wide */
void lp_paint_member(int kind, int player, int afraid, int size, uint8_t *rgba);
void lp_paint_crate(int weight, int size, uint8_t *rgba);
void lp_paint_ring(int size, uint8_t *rgba);                /* a lifebuoy lying on the water */
void lp_paint_fin(int size, uint8_t *rgba);
void lp_paint_stink(int size, uint8_t *rgba);
void lp_paint_token(int player, int size, uint8_t *rgba);

enum { LP_SND_KNOCK, LP_SND_CREAK, LP_SND_SPLASH, LP_SND_WAVE, LP_SND_SNAP, LP_SND_WHOOSH, LP_SND_VOICE,
       LP_SNDS = LP_SND_VOICE + LP_KINDS };    /* LP_SND_VOICE + kind: a member's voice */
void lp_sound(int s, float volume, float pitch, int delay_ms);

#endif
