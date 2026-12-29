/*
 * Ember Puck's pictures and sounds, made by code (puckduel_art.c); the screen (puckduel.c) shows them.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef PUCKDUEL_ART_H
#define PUCKDUEL_ART_H

#include <stdint.h>

#define PDA_FRAME 48.0f                         /* the walnut frame, in the table's units */

extern const uint8_t PDA_LIGHT[2][3];           /* each player's light: gold, moonlight */

/* a table on the screen: k pixels a unit; its top left corner; lying: seat 0's end at the left */
typedef struct { float ox, oy, k; int lying; } pda_view;
void pda_at(const pda_view *v, float x, float y, float *px, float *py);

/* the table in its frame into a w x h picture; the view: where its surface lies in it. What runs over the edges is
 * cut (a card shows a part of a table). The goals are apart: they slide. */
void pda_table(int table, const pda_view *v, int w, int h, uint8_t *o);
void pda_mouth(float k, int w, int h, uint8_t *o);   /* a goal cut in the frame, upright, the table below it */
void pda_mallet(int player, int size, uint8_t *o);
void pda_puck(float heat, int size, uint8_t *o);     /* heat 0..1 */
void pda_bumper(int size, uint8_t *o);
void pda_glow(int size, uint8_t *o);            /* a soft white light */
void pda_ring(int size, uint8_t *o);            /* a soft white ring */
void pda_streak(int w, int h, uint8_t *o);      /* a spark's: white, thin, fading to its tail at the left */
/* light added to a picture: a round glow at (cx, cy), r wide, in rgb */
void pda_shine(uint8_t *o, int w, int h, float cx, float cy, float r, const uint8_t rgb[3], float a);

enum { PDS_HIT, PDS_WALL, PDS_BUMP, PDS_GOAL, PDS_CHEER, PDS_LAMP, PDS_GO, PDS_HOP, PDS_LAND, PDS_N };
void pda_sound(int s, float volume, float pitch, int delay_ms);   /* (made the first time, when there is a device) */

#endif
