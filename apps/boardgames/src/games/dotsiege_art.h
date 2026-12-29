/*
 * Dot Siege's pictures and sounds (dotsiege_art.c): the crayons' dots, the crayon itself, a fence's inside coloured in,
 * the players' towers, the scratch of a crayon. No game state here; the pictures touch no SDL (the menu paints on a
 * thread of its own).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef DOTSIEGE_ART_H
#define DOTSIEGE_ART_H

#include <stdint.h>

extern const uint8_t DSA_INK[2][3];             /* blue, red */

/* a player's dot, d x d, over the picture (W x H) centred on (cx, cy): blue's full, red's with an eye (told apart
 * without the colours); a: faded */
void dsa_dot(uint8_t *o, int W, int H, float cx, float cy, float d, int player, float a);
/* a taken dot's pencil cross over it */
void dsa_cross(uint8_t *o, int W, int H, float cx, float cy, float d);
/* the inside of a closed chain of n points (x, y pairs, pixels) coloured in: a light wash and strokes, blue's leaning
 * one way, red's the other; c: a square's side; a: faded */
void dsa_hatch(uint8_t *o, int W, int H, const float *xy, int n, float c, int player, float a);
/* a crayon, size x size, its tip at the bottom left corner (DSA_TIP of the size from it), its end at the top right */
#define DSA_TIP 0.05f
void dsa_crayon(int player, int size, uint8_t *rgba);
/* a tower with the player's flag and dot: the bars, the end card */
void dsa_tower(int player, int size, uint8_t *rgba);

enum { DSA_SND_DOT, DSA_SND_SCRATCH, DSA_SND_CLOSE, DSA_SND_LOST, DSA_SNDS };
void dsa_sound(int s, float volume, float pitch, int delay_ms);   /* main thread */

#endif
