/*
 * Ebb and Claw (id tidepools) for two players on one device: the rules (the beach, the tide table, the crabs' slides
 * and shoves, the pools and their pearls). Our own game. No engine.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The beach: 7 x 7 squares, the same seen from both ends (turned half round). A square (x, y), x 0..6 from the left,
 * y 0..6 from the bottom (player 0's edge), is number y * 7 + x and has a height: 1 low sand, 2, 3 high sand, 4 never
 * under water (the two edges, the rocks). 15 of them are pools: 2 pearls in a low one, 1 in the others, 3 in the big
 * one in the middle.
 * The tide table: the water's level (0..3) at the start and after each move; a square is under water while its height
 * is no more than the level. The table is the game's length: it ends at its last high tide, everything covered.
 * The three beaches keep their shape; each game deals new pools, one of the beach's tide tables, and may turn the
 * beach left to right (the seed).
 * The rules: player 0 first, three crabs each on their own edge. A move slides one crab straight (along a row or a
 * column) over dry, empty squares, as far as wanted: every pool it crosses or stops in takes its colour. The slide
 * may end on an enemy crab with a free square just behind it: that crab is shoved there (a pool it lands in takes its
 * own colour), or into the water: it floats off. Then the tide makes one step. The squares it covers: a pool gives its
 * pearls to the player whose colour it has, and is washed clean; a crab there floats off. A crab that floated off
 * comes back on any free square of its own edge: that is a move. A player who can do nothing passes. The most pearls
 * when the table ends win; the same: the player with fewer crabs afloat then; still the same: a draw.
 * Notation (script, the screenshots and the tests): a square is a letter (a..g from the left) and a digit (1..7 from
 * the bottom); "b1b4" a slide or a shove (onto the enemy's square), "@c1" a crab back from the sea, "-" a pass;
 * spaces are free.
 */
#ifndef TIDEPOOLS_H
#define TIDEPOOLS_H

#include <stdint.h>

#define TIDE_N 7
#define TIDE_CELLS (TIDE_N * TIDE_N)
#define TIDE_CRABS 3
#define TIDE_BEACHES 3                          /* the picker's: the cove, the sandbars, the rocks */
#define TIDE_TABLES 3                           /* tide tables a beach */
#define TIDE_MAX 32                             /* more moves than any table has */
#define TIDE_HIGH 4                             /* the height that stays dry */
#define TIDE_NEVER 99

#define TIDE_X(c) ((c) % TIDE_N)
#define TIDE_Y(c) ((c) / TIDE_N)
#define TIDE_AT(x, y) ((y) * TIDE_N + (x))

typedef struct {
    uint8_t h[TIDE_CELLS];                      /* heights 1..4 */
    uint8_t v[TIDE_CELLS];                      /* a pool's pearls, 0: no pool */
    uint8_t tide[TIDE_MAX + 1];                 /* the level after n moves */
    uint8_t turns;                              /* the moves in the game: the last level is tide[turns] */
} tide_beach;

typedef struct {
    uint8_t crab[TIDE_CELLS];                   /* 0, or 1 + the player */
    uint8_t pool[TIDE_CELLS];                   /* a pool's colour: 0 none, or 1 + the player */
    uint8_t sea[2];                             /* crabs that floated off */
    uint8_t pearls[2];
    uint8_t side;                               /* who moves */
    uint8_t ply;                                /* moves played: the step of the tide table */
} tide_pos;

/* a move as a number >= 0: from * 64 + to; from TIDE_SEA: back from the sea; TIDE_PASS */
#define TIDE_SEA TIDE_CELLS
#define TIDE_MOVE(from, to) ((from) * 64 + (to))
#define TIDE_FROM(m) ((m) / 64)
#define TIDE_TO(m) ((m) % 64)
#define TIDE_PASS TIDE_MOVE(TIDE_SEA, TIDE_SEA)
#define TIDE_MOVES 64                           /* more than a position has */

void tide_deal(tide_beach *b, int beach, uint32_t seed);   /* a beach: its shape, its pools, its table */
void tide_start(const tide_beach *b, tide_pos *p);
static inline int tide_level(const tide_beach *b, int ply) { return b->tide[ply < b->turns ? ply : b->turns]; }
static inline int tide_dry(const tide_beach *b, int ply, int c) { return b->h[c] > tide_level(b, ply); }
/* in how many moves the water comes over a dry square (1: with the move about to be played), or leaves a covered one:
 * 1.., TIDE_NEVER */
int  tide_change(const tide_beach *b, int ply, int c);
static inline int tide_home(int player, int c) { return TIDE_Y(c) == (player ? TIDE_N - 1 : 0); }
int  tide_step(int m);                          /* a slide's step from square to square: 1, -1, 7, -7 (0: no slide) */

int  tide_moves(const tide_beach *b, const tide_pos *p, int *out);   /* all of them (a pass when there is nothing) */
int  tide_legal(const tide_beach *b, const tide_pos *p, int m);
/* where a legal move's shove sends the enemy crab: its square, TIDE_SEA into the water, -1: no shove */
int  tide_shove(const tide_beach *b, const tide_pos *p, int m);
/* a legal move, in its two halves: the crabs, then the tide's step (tide_make: both) */
void tide_walk(const tide_beach *b, tide_pos *p, int m);
void tide_flow(const tide_beach *b, tide_pos *p);
void tide_make(const tide_beach *b, tide_pos *p, int m);
static inline int tide_over(const tide_beach *b, const tide_pos *p) { return p->ply >= b->turns; }
int  tide_lead(const tide_pos *p);              /* who would win if the table ended here: 0, 1, or 2 a draw */
int  tide_write(int m, char *s);                /* its notation (5 bytes at most); the length */
int  tide_read(const char **s);                 /* a move read, *s moved on; -1: bad */

/* A game: every position since the start, so undo is free. */
typedef struct {
    tide_beach b;
    tide_pos pos[TIDE_MAX + 1];
    int16_t move[TIDE_MAX];
    int ply;
} tide_game;
#define tide_now(g) (&(g)->pos[(g)->ply])
void tide_new(tide_game *g, int beach, uint32_t seed);
int  tide_play(tide_game *g, int m);            /* 0: not legal */
int  tide_undo(tide_game *g);                   /* 0: nothing to undo */
int  tide_script(tide_game *g, const char *moves);   /* plays moves in the notation above; 0: one is bad */

/* the bot (tidepools_bot.c, bots.h), and what the screen (tidepools.c) gives it; a headless test defines those two */
const tide_game *tidepools_live(void);          /* the game on the screen, read-only: the bot copies it */
int  tidepools_show(const char *move);          /* main thread: plays a move, animated; 0: not legal */

#endif
