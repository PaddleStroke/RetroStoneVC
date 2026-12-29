/*
 * Petri Duel's pictures and sounds (petriduel_art.c): the glass dish and its jelly, the two colonies (soft bodies grown
 * together, with faces), the beads of the goal round the dish. The colonies are drawn from a few small pictures through
 * a function the caller gives: textures on the screen, pixels in a menu card. No game state here; the pictures touch no
 * SDL (the menu paints on a thread of its own).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef PETRIDUEL_ART_H
#define PETRIDUEL_ART_H

#include <stdint.h>

extern const uint8_t PETRIA_INK[2][3], PETRIA_DARK[2][3];   /* teal, rose; their outlines */

/* where a dish is in a picture (or on the screen) */
typedef struct {
    float cx, cy, R;                            /* its middle, its glass's outer radius */
    float pitch;                                /* from a place to the next */
    int dish, flip;                             /* flip: player 1 at the bottom */
} petria_view;
void petria_fit(petria_view *v, int dish, float cx, float cy, float R);   /* R given: the rest */
void petria_at(const petria_view *v, int c, float *x, float *y);          /* place c's middle */
void petria_bead(const petria_view *v, int player, int i, float *x, float *y, float *d);   /* player's bead i of their goal */
/* the dish with its places and the beads' hollows over a picture (w x h) of wood */
void petria_dish(uint8_t *o, int w, int h, const petria_view *v);

/* ---- the colonies ------------------------------------------------------------------------------------------------ */
enum { PETRIA_DISC, PETRIA_HAIRS, PETRIA_NECK, PETRIA_NECK_OUT, PETRIA_GLOSS, PETRIA_CROSS, PETRIA_SMILE, PETRIA_PICS };
void petria_pic(int kind, int size, uint8_t *rgba);   /* white, to be tinted, size x size */
/* draws picture kind w x h centred on (x, y), turned by deg, tinted rgb, alpha a (0..1) */
typedef void (*petria_put)(void *u, int kind, float x, float y, float w, float h, float deg, const uint8_t rgb[3], float a);
enum { PETRIA_CALM, PETRIA_DOOMED, PETRIA_HAPPY, PETRIA_BUD };   /* bud: a cell that would be born, seen through */
typedef struct {
    float x, y;                                 /* its middle */
    float k, a;                                 /* its size (1: grown), alpha */
    int who, mood, seed;
} petria_cell;
/* all the cells, those next to each other of one colour grown together; t: the time (ms: they breathe and blink); they
 * look towards (lx, ly); turned: bit p, player p's faces turned round (face to face) */
void petria_colonies(const petria_cell *c, int n, float pitch, float t, float lx, float ly, int turned, petria_put put, void *u);
void petria_paint(void *u, int kind, float x, float y, float w, float h, float deg, const uint8_t rgb[3], float a);
typedef struct { uint8_t *o; int w, h; } petria_picture;   /* petria_paint's u: pixels */
void petria_token(int player, int size, uint8_t *rgba);

enum { PETRIA_SND_SOW, PETRIA_SND_POP, PETRIA_SND_FIZZ, PETRIA_SND_LOOK, PETRIA_SNDS };
void petria_sound(int s, float volume, float pitch, int delay_ms);   /* main thread */

#endif
