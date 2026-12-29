/*
 * Yut's pictures and sounds, drawn and made by code (yut_art.c): the board, the straw mat, the sticks, the men, the
 * five throws' animals.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef YUT_ART_H
#define YUT_ART_H

#include <stdint.h>

#define YA_FRAME 0.2f                           /* the board: its frame and the wood round its points, in steps */
#define YA_EDGE 0.78f
#define YA_SPAN (5 + 2 * YA_EDGE)               /* the wood across, in steps */
#define YA_STICK 0.2f                           /* a stick's width, in its length */
#define YA_SLOT 0.5f                            /* the men waiting in their tray: from one to the next, in steps */
#define YA_TRAY 1.72f                           /* the tray's middle, from the board's */

enum { YA_ROUND, YA_FLAT, YA_MARKED, YA_SHADE, YA_FACES };   /* (its shadow on the mat last) */
enum { YA_CLACK, YA_RATTLE, YA_CHEER, YA_JOIN, YA_SOUNDS };

void ya_point(int point, float *x, float *y);   /* a point, in steps from the centre (0: the start corner) */
void ya_slot(int seat, int k, float *x, float *y);   /* slot k of a tray: at the bottom, right, top, left (seat 0..3) */
/* the board, step pixels from a point to the next, fr its frame's: n squared (ya_board_size); trays: bit s, seat s's */
int  ya_board_size(int step, int fr);
void ya_board(int step, int fr, unsigned trays, uint8_t *o);
void ya_mat(int w, int h, int fr, uint8_t *o);  /* the straw mat in its frame, w x h in all */
void ya_stick(int face, int w, int len, uint8_t *o);   /* standing, w x len */
void ya_man(int player, int partner, int size, uint8_t *o);   /* a man: its horse in the partner's colour (-1: none) */
void ya_animal(int value, int size, uint8_t *o);   /* a throw's medallion: 1 pig, 2 dog, 3 sheep, 4 ox, 5 horse; 0 back */
void ya_sound(int s, float volume, float pitch, int delay_ms);

#endif
