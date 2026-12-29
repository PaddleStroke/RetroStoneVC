/*
 * River Bend (id riverbend) for two players on one device: the rules (the valley, its two springs, the river tiles,
 * the mills in the bends). Our own game. No engine.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The valley: n x n squares (6 or 7), the same seen from both ends (turned half round, the players swapped). A square
 * (x, y), x from the left, y from the bottom (player 0's edge), is number y * n + x. Mills stand on the inner corners
 * between four squares: corner (x, y), 1 <= x, y < n, the bottom left one of square (x, y), is number y * 8 + x.
 * A tile covers a square and joins its four sides two by two: two bends (NW and SE, or NE and SW), or two straight
 * beds that cross, the west-east one on a flume over the other. So two beds a tile, one of them often left dry for
 * later.
 * The rules: a spring in each player's edge, its river's mouth in the first square. Player 0 moves first. A move is
 * - a tile (any of the three; each player has RIV_FLUMES crossings only) on a mouth's square: the water runs on at
 *   once, through every tile already there, to the next empty square: the new mouth; or
 * - one of the player's RIV_HAND mills built on a free corner.
 * A bend goes round one corner. The water running through it turns the mill there: the first bend gives its owner a
 * point, the second two, the third three (a fourth would close the ring: water never runs in a ring). A mill built
 * where the water bends already gets the points of those bends at once.
 * A river that runs out of the valley is lost: it gives RIV_LOST points to the other player than the one who let it
 * out. When the two rivers meet, both stop. With no mouth left the game is over: the most points win; the same: the
 * player who ended the game loses, so there is no draw. (A river starts at the edge, so it can never run into itself:
 * it ends at an empty square, at the edge, or in the other river.)
 * Notation (script, the screenshots and the tests): a square is a letter (a.. from the left) and a digit (1.. from the
 * bottom); "c1n" a tile on c1 that sends its river out by the north (n e s w; both mouths there: player 0's river),
 * "*c2" a mill on the top right corner of c2; spaces are free.
 */
#ifndef RIVERBEND_H
#define RIVERBEND_H

#include <stdint.h>

#define RIV_MAX_N 7
#define RIV_CELLS (RIV_MAX_N * RIV_MAX_N)
#define RIV_CORNERS 64
#define RIV_VALLEYS 3                           /* the picker's: the meadow, the old beds, the wide valley */
#define RIV_HAND 3                              /* mills to build */
#define RIV_FLUMES 2                            /* crossings a player has */
#define RIV_LOST 3                              /* what a river let out gives the other player */

enum { RIV_NONE, RIV_NW, RIV_NE, RIV_X };       /* a square's tile: empty, bends NW and SE, bends NE and SW, crossing */
enum { RIV_N, RIV_E, RIV_S, RIV_W };            /* its sides */

typedef struct {
    uint8_t tile[RIV_CELLS];
    uint8_t wet[RIV_CELLS];                     /* bit b: water in bed b (riv_bed) */
    uint8_t mill[RIV_CORNERS];                  /* 0, or 1 + the player */
    uint8_t bends[RIV_CORNERS];                 /* the wet bends round a corner, a mill there or not */
    int8_t mouth[2];                            /* river r's mouth: its empty square; -1 it is over */
    uint8_t in[2];                              /* the side it comes in by */
    uint8_t n;
    uint8_t spring;                             /* player 0's spring: its column (player 1's: n - 1 - it) */
    uint8_t points[2], hand[2], flumes[2];
    uint8_t side;                               /* who moves */
    uint8_t met;                                /* the rivers met */
} riv_pos;

/* a move as a number >= 0: a tile: the river * 4 + the tile; a mill: RIV_BUILD + the corner */
#define RIV_BUILD 8
#define RIV_LAY(r, t) ((r) * 4 + (t))
#define RIV_MOVES 48                            /* more than a position has */

static inline int riv_corner(int x, int y) { return y * 8 + x; }
/* a tile's bed at a side (0: the one at the north side, 1: the other), the side the water leaves by */
static inline int riv_bed(int tile, int side)
{
    return side == RIV_N ? 0 : side == RIV_S ? tile != RIV_X : side == RIV_E ? tile != RIV_NE : tile != RIV_NW;
}
static inline int riv_out(int tile, int side)
{
    return tile == RIV_NW ? 3 - side : tile == RIV_NE ? side ^ 1 : side ^ 2;
}
static inline int riv_tile(int in, int out)     /* the tile that joins two sides */
{
    return in + out == 3 ? RIV_NW : (in ^ out) == 1 ? RIV_NE : RIV_X;
}
int riv_next(int n, int c, int side);           /* the square past a side; -1 out of the valley */
int riv_round(int n, int c, int tile, int bed); /* the inner corner a bed bends round; -1: none */

void riv_deal(riv_pos *p, int valley, uint32_t seed);
int  riv_moves(const riv_pos *p, int *out);     /* all of them; 0: over */
int  riv_legal(const riv_pos *p, int m);
void riv_make(riv_pos *p, int m);               /* a legal move */
static inline int riv_over(const riv_pos *p) { return p->mouth[0] < 0 && p->mouth[1] < 0; }
/* who wins a game that is over: as many points each, the one who did not make the last move (it is their turn) */
static inline int riv_winner(const riv_pos *p)
{
    return p->points[0] == p->points[1] ? p->side : p->points[1] > p->points[0];
}

/* a move's water, bed by bed, for the screen: the first river to run is the one the tile was laid for */
typedef struct {
    int8_t river, cell, in;                     /* through this square, from this side */
    int8_t corner;                              /* the corner it bends round, -1 */
    int8_t player, points;                      /* the mill's owner there and what it gives him (0: no mill) */
    int8_t out;                                 /* 1: then out of the valley; 2: then into the other river */
} riv_step;
#define RIV_STEPS (2 * RIV_CELLS)
int riv_run(riv_pos *p, int m, riv_step *steps);   /* riv_make, telling its steps (NULL: not); how many */
/* the whole of a river from its spring, as steps (points 0): how many (the rivers met: as far as the other spring) */
int riv_course(const riv_pos *p, int r, riv_step *steps);

int riv_write(const riv_pos *p, int m, char *s);   /* its notation (3 bytes and the NUL); the length */
int riv_read(const riv_pos *p, const char **s);    /* a move read, *s moved on; -1: bad */

/* A game: every position since the start, so undo is free. */
#define RIV_PLIES (RIV_CELLS + 2 * RIV_HAND)
typedef struct {
    riv_pos pos[RIV_PLIES + 1];
    int16_t move[RIV_PLIES];
    int ply;
} riv_game;
#define riv_now(g) (&(g)->pos[(g)->ply])
void riv_new(riv_game *g, int valley, uint32_t seed);
int  riv_play(riv_game *g, int m);              /* 0: not legal */
int  riv_undo(riv_game *g);                     /* 0: nothing to undo */
int  riv_script(riv_game *g, const char *moves);   /* plays moves in the notation above; 0: one is bad */

/* the bot (riverbend_bot.c, bots.h), and what the screen (riverbend.c) gives it; a headless test defines those two */
const riv_game *riverbend_live(void);           /* the game on the screen, read-only: the bot copies it */
int  riverbend_show(const char *move);          /* main thread: plays a move, animated; 0: not legal */

#endif
