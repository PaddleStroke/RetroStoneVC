/*
 * Smuggler's Night's pictures (smugglers_art.c): the bay at night, the light's falls, the boats, the lighthouse. Pixels
 * only, no SDL: the menu's card uses them on its own thread.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef SMUGGLERS_ART_H
#define SMUGGLERS_ART_H

#include <stdint.h>

#include "games/smugglers.h"

/* a bay in a picture: w x h pixels, the squares' top left corner at (x, y), c pixels a square; lying: the open sea at
 * the left, the bay's columns running down */
typedef struct { uint8_t *o; int w, h; float x, y, c; int lying; } sma_sheet;

/* the bay's water, coast, rocks and coves over the pixels [x0, x1) x [y0, y1) */
void sma_bay(const sma_sheet *s, const smg_bay *b, int x0, int y0, int x1, int y1);
/* where the light falls when the beam looks that way: how lit a point (u, v) of the bay is, 0..1 (in squares) */
float sma_light(const smg_bay *b, int way, float u, float v);

enum { SMA_BOAT0, SMA_BOAT1, SMA_PATROL, SMA_TOWER, SMA_CRATE, SMA_FOAM, SMA_MIST, SMA_LAMPLIGHT, SMA_KINDS };
void sma_paint(int kind, int size, uint8_t *rgba);      /* size x size, on nothing */
#define SMA_LAMP 0.235f                         /* the tower's lamp, from the top of its picture */

extern const uint8_t SMA_SAIL[2][3];            /* the players' sails: cream, red */

#endif
