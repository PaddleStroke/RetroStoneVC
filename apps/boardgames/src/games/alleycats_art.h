/*
 * Midnight Mackerel's pictures and sounds, made by code (alleycats_art.c): the two tomcats (Biscuit, stout, cream and
 * ginger, a torn ear; Soot, lean, black, a white bib, green eyes) in every pose, the market at night, the fish, the
 * steps' signs; paws, bumps, boxes and voices.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef ALLEYCATS_ART_H
#define ALLEYCATS_ART_H

#include <stdint.h>

#include "games/alleycats.h"

/* a cat's poses, on a clear square a little wider than a board's square; his feet at ACA_FOOT. SIDE, LEAP and SHOVE
 * face right */
enum { ACA_SIT, ACA_SIDE, ACA_SIDE2, ACA_FRONT, ACA_BACK, ACA_LEAP, ACA_SHOVE, ACA_DAZED, ACA_BOX, ACA_HAPPY, ACA_HEAD,
       ACA_POSES };
#define ACA_FOOT 0.93f
void aca_cat(int cat, int pose, int size, uint8_t *o);
void aca_mouth(int pose, float *x, float *y);   /* where he holds a fish (its middle) */

/* the pictures: a fish (its head to the right), its bare outline, a burst, a dizzy star, a paw's swipe, the crate, a
 * white paw print, two arrows back, a white disc, a red cross, the steps' signs for the cards (ACA_SIGN + an act; a run and a jump: upwards, turn it) */
enum { ACA_FISH, ACA_NOFISH, ACA_BURST, ACA_STAR, ACA_SWIPE, ACA_CRATE, ACA_PAW, ACA_REWIND, ACA_DISC, ACA_CROSS,
       ACA_SIGN };
void aca_paint(int kind, int size, uint8_t *o);
void aca_card(int cat, int down, int w, int h, uint8_t *o);   /* a step's card in a cat's colours; down: its back */

/* the market: the squares c pixels wide from (x, y) of a picture w x h, seen by cat `viewer` (his doorstep below);
 * painted from x0, y0 to x1, y1 */
void aca_market(const ac_map *m, int viewer, float x, float y, float c, int x0, int y0, int x1, int y1, int w, int h,
                uint8_t *o);

enum { ACS_CARD, ACS_PATTER, ACS_LEAP, ACS_LAND, ACS_SWIPE, ACS_THWACK, ACS_BOX, ACS_BUMP, ACS_FISH, ACS_HOME, ACS_MEOW,
       ACS_YOWL, ACS_N };
void aca_sound(int s, float volume, float pitch, int delay_ms);

#endif
