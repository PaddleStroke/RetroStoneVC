/*
 * Bud to Bud (id sprouts: Sprouts, the pencil game of Conway and Paterson, 1967) for two players on one device: the
 * rules, on the drawing's topology alone (who touches whom, on which side, in which space): no picture, no pixels.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The rules: a few buds on a sheet. A turn draws one stem from a bud to another, or back to the same one, and a new bud
 * grows on it. A stem never crosses a stem, nor passes over a bud; no bud carries more than three stem ends. Who draws
 * the last stem wins.
 * The drawing: a stem, once its bud has grown, is two lines; a line is two darts, one from each end (dart d's other way:
 * d ^ 1). next[d]: the dart after d round their bud, counterclockwise; prev[d] clockwise. A corner is the space between
 * a dart and the next one: it bears the dart's name (a bare bud has one corner, all round it: -1). The space a corner
 * opens on is its face. Going from corner to corner with the face on the left goes round one of its contours; a face
 * has several when things float in it. A contour's name: its first bud (the lowest number).
 * A move: two corners of one face. On two contours, the stem joins them, and the way it takes means nothing. On one
 * contour, it cuts the face in two, and what floats there falls on one side or the other: `left`, the contours on the
 * left of the stem going from a to b, one bit each (their names). A stem from a corner back to itself: `left` is the side
 * without the bud's own contour.
 * Notation: a, b ... the buds in the order they grew; after a bud with two stem ends 0 or 1, its corner; on one contour
 * a point, then the contours on the left: "ab", "ac0", "aa.bd", "b1c.". What may follow (from ~, < or > on) is how the
 * stem was drawn (sprouts_ink.h), nothing the rules read.
 */
#ifndef SPROUTS_H
#define SPROUTS_H

#include <stdint.h>

#define BUD_MIN 2
#define BUD_MAX 6                               /* buds on the sheet at the start */
#define BUD_MOVES (3 * BUD_MAX - 1)             /* a stem costs a life of the 3 n: never more */
#define BUD_SPOTS (BUD_MAX + BUD_MOVES)
#define BUD_LINES (2 * BUD_MOVES)
#define BUD_DARTS (2 * BUD_LINES)
#define BUD_FACES (BUD_MOVES + 1)
#define BUD_LIST 2048                           /* bud_moves(): more than any game has shown */

typedef struct {
    uint8_t spots, moves, faces;
    uint8_t side;                               /* who draws */
    uint8_t over;                               /* 0, or 1 + the winner */
    uint8_t deg[BUD_SPOTS];                     /* the stem ends a bud carries, 0..3 */
    int8_t first[BUD_SPOTS];                    /* one of its darts, -1: bare */
    uint8_t lone[BUD_SPOTS];                    /* a bare bud's face */
    int8_t from[BUD_DARTS], next[BUD_DARTS], prev[BUD_DARTS];
    uint8_t face[BUD_DARTS];                    /* the face on a dart's left: its corner's */
} bud_pos;

typedef struct {
    int8_t a, b, ca, cb;                        /* the buds, their corners */
    int8_t same;                                /* 1: on one contour, the face is cut in two */
    uint32_t left;
} bud_move;

void bud_new(bud_pos *p, int buds);
/* the dart after d round its contour, the face on the left */
static inline int bud_on(const bud_pos *p, int d) { return p->prev[d ^ 1]; }
int  bud_corners(const bud_pos *p, int s, int c[3]);    /* bud s's corners, in the order of their darts (0: dead) */
int  bud_face(const bud_pos *p, int s, int corner);
int  bud_contour(const bud_pos *p, int s, int corner);  /* the name of the contour a corner lies on */
uint32_t bud_contours(const bud_pos *p, int face);      /* the names of a face's contours */
int  bud_alive(const bud_pos *p, int face);             /* 1: a stem can still be drawn there */
int  bud_lives(const bud_pos *p, int face);             /* the stem ends its buds can still take, a bud counted once */
/* fills same; 0: not a move */
int  bud_check(const bud_pos *p, bud_move *m);
int  bud_make(bud_pos *p, bud_move m);
/* every move, each way of drawing it once (a stem and the same one from its other end are one): how many */
int  bud_moves(const bud_pos *p, bud_move *out, int cap);
int  bud_same(const bud_pos *p, bud_move a, bud_move b); /* 1: the same move, maybe drawn from the other end */
char *bud_write(const bud_pos *p, bud_move m, char *s); /* at most 16 characters; returns the end */
const char *bud_read(const bud_pos *p, const char *s, bud_move *m);  /* where it stopped; NULL: not a move */

/* the game */
typedef struct {
    int ply;
    bud_pos pos[BUD_MOVES + 1];
    char note[BUD_MOVES][64];                   /* each move as it was given, its drawing included */
} bud_game;
static inline const bud_pos *bud_now(const bud_game *g) { return &g->pos[g->ply]; }
int bud_play(bud_game *g, const char *note);    /* one move; 0: refused */

/* the bot's side (bots.h) */
const bud_game *sprouts_live(void);
int sprouts_show(const char *move);

#endif
