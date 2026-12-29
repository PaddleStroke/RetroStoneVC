/*
 * Container Yard's pictures (RGBA, straight alpha; no SDL drawing: the menu's thread paints with them too) and sounds:
 * containeryard_art.c. Everything is seen from above and a little from the front: a container shows its front and, over
 * it, its roof; in a stack each one's front stays in sight, so the whole stack can be read. Each colour has a sign,
 * the same either way up.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef CONTAINERYARD_ART_H
#define CONTAINERYARD_ART_H

#include "games/containeryard.h"

/* in containers' widths: a container's front, its roof; a ship's picture; the board's inside */
#define CYA_FRONT 0.47f
#define CYA_ROOF 0.24f
#define CYA_SHIP_W 6.32f
#define CYA_SHIP_H 0.62f                        /* the hull and the deck; the containers stand on it */
#define CYA_DECK 0.27f                          /* from its top, where the containers' fronts stand */
#define CYA_AFT 0.72f                           /* the wheelhouse, behind the first place */
#define CYA_W 6.5f                              /* the board inside its frame */
#define CYA_LANE 1.04f                          /* a ship's lane in the water */
#define CYA_SEA (3 * CYA_LANE + 0.08f)
#define CYA_QUAY 0.34f
#define CYA_YARD (5 * CYA_FRONT + CYA_ROOF + 0.27f)
#define CYA_H (CYA_SEA + CYA_QUAY + CYA_YARD)
#define CYA_FRAME 0.16f

extern const uint8_t CYA_RGB[CY_COLOURS][3];

/* into a picture (W x H), the top left corner at (x, y), c a container's width */
void cya_box(uint8_t *o, int W, int H, float x, float y, float c, int colour);
void cya_ship(uint8_t *o, int W, int H, float x, float y, float c);
void cya_harbour(uint8_t *o, int W, int H, float x, float y, float c);   /* the water, the quay, the yard */
void cya_board(uint8_t *o, int W, int H, int fr, float c);               /* the harbour in its walnut frame */
/* a card: a paper with a ship on it and an order's three containers (order CY_NONE: its back, an anchor) */
void cya_card(uint8_t *o, int w, int h, int order);
void cya_hook(uint8_t *o, int size, const uint8_t rgb[3], float a);
void cya_crane(uint8_t *o, int w, int h);       /* the spreader that holds a container, its ropes */
void cya_flag(uint8_t *o, int size);            /* about to sail: a blue flag, a white square in it */
void cya_mini_ship(int size, uint8_t *o);       /* a small ship from the side, cream */
void cya_token(int player, int size, uint8_t *o);

enum { CYA_SND_LIFT, CYA_SND_LAND, CYA_SND_HORN, CYA_SND_BELL, CYA_SND_TOLL, CYA_SNDS };
void cya_sound(int s, float volume, float pitch, int delay_ms);

#endif
