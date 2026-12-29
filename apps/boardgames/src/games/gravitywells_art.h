/*
 * Crooked Sky's pictures and sounds, made by code: the sky (stars, a faint mist, the wells drawn as contour lines round
 * the planets), the planets, the black hole, the moon, the stations, the probe, the trails' light, the buttons' pictures,
 * the sounds. The thumbnails and the screen (gravitywells.c) paint with the same.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef GRAVITYWELLS_ART_H
#define GRAVITYWELLS_ART_H

#include <stdint.h>

#include "games/gravitywells.h"

extern const uint8_t gwa_ink[2][3];             /* the players' colours: amber, sky blue */

/* the sky's place in a picture: its middle at (cx, cy), s pixels a unit, turned rot quarters clockwise */
typedef struct { float cx, cy, s; int rot; } gwa_view;
void gwa_to(const gwa_view *v, float x, float y, float *px, float *py);
void gwa_from(const gwa_view *v, float px, float py, float *x, float *y);

/* a whole picture, w x h, of the sky */
void gwa_sky(uint8_t *o, int w, int h, const gwa_view *v, const gw_sky *s, uint32_t seed);
void gwa_planet(uint8_t *o, int w, int h, float cx, float cy, float r, int look);
void gwa_moon(int size, uint8_t *o);            /* sprites on a clear picture; the moon fills it */
void gwa_station(int who, int size, uint8_t *o);    /* its halo of GW_HALO would be 0.36 of size */
void gwa_probe(int size, uint8_t *o);           /* flying to the right */
void gwa_halo(int size, uint8_t *o);            /* a thin shield, white */
enum { GWA_FIRE, GWA_MOON };
void gwa_button(int kind, int size, uint8_t *o);

/* A trail's light: painted a stretch at a time into a layer (its light to add to the sky), the brighter light kept where
 * a trail crosses itself, added where it crosses another. */
typedef struct {
    int w, h;                                   /* pixels, the whole sky */
    uint8_t *under, *out;                       /* RGBA, A 255: the trails before this one; with it */
    uint16_t *mask;                             /* this one: how bright (high byte), how fast */
    int x0, y0, x1, y1;                         /* what the last gwa_trail changed */
} gwa_layer;
int  gwa_layer_new(gwa_layer *l, int w, int h); /* 0: no memory */
void gwa_layer_free(gwa_layer *l);
void gwa_layer_next(gwa_layer *l, float fade);  /* another trail begins: the ones there dimmed to fade */
#define GWA_EACH 3                              /* a trail is painted in stretches of so many steps: a is a multiple of it, and
                                                 * b too, or the path's end */
/* the path's points a..b (gw_fly's, 1/64 units) in rgb; v: the view in the layer's own pixels */
void gwa_trail(gwa_layer *l, const gwa_view *v, int16_t (*path)[2], int a, int b, const uint8_t rgb[3], float bright);

enum { GWA_LAUNCH, GWA_CRASH, GWA_BOOM, GWA_PING, GWA_FIZZ, GWA_SLIDE, GWA_SNDS };
void gwa_sound(int s, float volume, float pitch, int delay_ms);

#endif
