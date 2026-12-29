/*
 * Cutlass and Choose's pictures and sounds, made by code (fairshares_art.c): the treasures, the shut box, the two open
 * chests, the cutlass between them, the two captains (Scarlet: a red scarf, an eye patch, an earring; Barnacle: a blue
 * hat, a big grey beard); wood, coins, a lock, a blade.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef FAIRSHARES_ART_H
#define FAIRSHARES_ART_H

#include <stdint.h>

#include "games/fairshares.h"

/* size x size, on a clear square: the treasures by type (fairshares.h), then the shut box, the box open; the list's
 * scroll, the sack, a small cutlass (lying across), "more than" and "makes" signs in ink, an eye */
enum { FSA_SHUT = FS_BOX, FSA_OPEN, FSA_LIST, FSA_SACK, FSA_BLADE, FSA_MORE, FSA_MAKES, FSA_EYE, FSA_REWIND, FSA_PICS };
void fsa_paint(int kind, int size, uint8_t *o);
void fsa_captain(int player, int size, uint8_t *o);
void fsa_chest(int side, int w, int h, float unit, uint8_t *o);   /* an open chest from above; unit: a treasure's size */
void fsa_cutlass(int w, int h, uint8_t *o);     /* upright, its point down */

enum { FSS_COIN, FSS_WOOD, FSS_CHOP, FSS_LOCK, FSS_PEARL, FSS_SQUAWK, FSS_CURSE, FSS_WHOLE, FSS_N };
void fsa_sound(int s, float volume, float pitch, int delay_ms);

#endif
