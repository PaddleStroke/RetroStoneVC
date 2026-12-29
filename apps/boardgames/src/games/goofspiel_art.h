/*
 * Attic Auction's pictures and sounds, made by code (goofspiel_art.c): the bidding cards (a player's colour, their
 * number big), the thirteen lots found in the attic from an odd sock to a crown, the auctioneer's hammer; its knocks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef GOOFSPIEL_ART_H
#define GOOFSPIEL_ART_H

#include <stdint.h>

#include "cards.h"

#define GFA_BID(player, card) CARD(player, card)    /* a player's card 1..13 */
#define GFA_LOT(value) CARD(4, value)               /* a lot worth 1..13 */

int  gfa_deck(void);                            /* the deck's number for the card kit */
void gfa_face(int card, int w, int h, uint8_t *rgba);
void gfa_thing(int value, int size, uint8_t *rgba);   /* a lot's thing alone, on a clear picture size x size */
void gfa_number(uint8_t *rgba, int w, int h, float cx, float cy, float hgt, int v, const uint8_t rgb[3]);
/* small pictures for ct_picture: the hammer (its handle to the lower right, its head's face at the lower left); a gold
 * coin, blank, for a number; the same struck out of the sale (dark) */
enum { GFA_HAMMER, GFA_COIN, GFA_GONE };
void gfa_paint(int kind, int size, uint8_t *rgba);

enum { GFA_KNOCK, GFA_BANG, GFA_WIN, GFA_TIE, GFA_LOSE, GFA_SOUNDS };
void gfa_sound(int s, float volume, int delay_ms);

#endif
