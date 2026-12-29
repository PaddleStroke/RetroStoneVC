/*
 * Pebble Football (phutball, the game of John Conway and his friends) for two players on one device: the rules (the
 * beach, one ball, pebbles that belong to nobody, the hops, the goals, full time). No engine.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The beach: w x h points (9 x 13, 11 x 17, 15 x 19 in the app; both odd, so there is a middle), (x, y) from the bottom
 * left, player 0's line the bottom row, player 1's the top one. A point's number: (y + 1) * PB_ROW + x + 1: a border of
 * one point runs round it, so a walk along a line needs no other check.
 * The kick-off: the ball in the middle, and PB_THROWN pebbles thrown about it, the same seen from both ends, none
 * beside the ball (our own: from an empty beach the first player wins nine games in ten between good players; so they
 * win about half, no two games start alike and the ball hops from the first turns).
 * The rules: player 0 first, shooting up. A turn: a pebble on any free point, or the ball hops. A hop goes in one of the
 * eight directions over a line of pebbles, one or more without a gap, to the first free point behind them; those
 * pebbles leave at once. The ball may hop on as long as it can and stop when it likes; the turn ends by itself where no
 * hop is left. The ball on or past the other's line is a goal, at once. It may touch its own player's line on the way,
 * but not stop there by choice; with no hop left there, or past that line, it is an own goal. A hop past the sides is
 * not allowed.
 * Full time (our own: the old game may go on for ever): after PB_TIME turns the player with the ball in the other's
 * half wins; on the middle row, a draw.
 * Notation (script, the screenshots, the tests), an action a word: "e8" a pebble (the column's letter, the row from 1);
 * a digit a hop, as the digits lie on a keypad (8 up, 9 up right, 6 right ... 7 up left), several may be run together;
 * "." the ball stops where it could hop on: "e8 d8 82." is a pebble each, then two hops and a stop.
 */
#ifndef PEBBLEFOOTBALL_H
#define PEBBLEFOOTBALL_H

#include <stdint.h>

#define PB_MAX_W 15
#define PB_MAX_H 19
#define PB_ROW (PB_MAX_W + 2)
#define PB_CELLS (PB_ROW * (PB_MAX_H + 2))
#define PB_MAX_TURNS 220
/* actions: a turn is a pebble, or hops and perhaps a stop; a hop takes a pebble that a turn laid */
#define PB_MAX_PLIES (3 * PB_MAX_TURNS)

enum { PB_FREE, PB_PEBBLE, PB_SIDE, PB_PAST };   /* PB_PAST: behind a goal line; PB_SIDE: beside the beach */

typedef struct {
    uint8_t w, h;
    uint8_t side;                               /* who plays */
    uint8_t over;                               /* 0, 1 + the winner, 3 a draw */
    uint8_t hops;                               /* the hops of this turn so far (the ball is on its way) */
    int16_t turns;                              /* played */
    int16_t ball;
    uint8_t at[PB_CELLS];
} pb_pos;

/* the eight directions, clockwise from up (y up) */
extern const int8_t PB_STEP[8], PB_DX[8], PB_DY[8];
#define PB_PT(x, y) (((y) + 1) * PB_ROW + (x) + 1)
#define PB_X(p) ((p) % PB_ROW - 1)
#define PB_Y(p) ((p) / PB_ROW - 1)

#define PB_THROWN 10
void pb_start(pb_pos *p, int w, int h, uint32_t seed);   /* seed: how the pebbles lie; 0: an empty beach (the tests) */
int  pb_time(const pb_pos *p);                  /* the turns of a whole game */
/* where a hop that way lands (0: no pebble to hop over, or out at the side); the ball at `from` */
static inline int pb_lands(const pb_pos *p, int from, int d)
{
    int q = from + PB_STEP[d];
    if (p->at[q] != PB_PEBBLE) return 0;
    while (p->at[q] == PB_PEBBLE) q += PB_STEP[d];
    return p->at[q] == PB_SIDE ? 0 : q;
}
/* the player whose goal a ball lying at pt is: 0 or 1 (that player's line, or past it); -1 */
static inline int pb_line(const pb_pos *p, int pt)
{
    int y = PB_Y(pt);
    return y <= 0 ? 0 : y >= p->h - 1 ? 1 : -1;
}
int  pb_can_hop(const pb_pos *p);               /* any hop from where the ball lies */
int  pb_can_lay(const pb_pos *p, int pt);       /* a pebble on pt, now */
int  pb_can_stop(const pb_pos *p);              /* the ball on its way may stop here */
int  pb_lay(pb_pos *p, int pt);                 /* 0: not allowed */
int  pb_hop(pb_pos *p, int d);
int  pb_stop(pb_pos *p);

/* everywhere the ball can come in one turn, the fewest hops first: at most `max` places. Its run: the hops from the ball
 * (dir, hops of them; other[]: the point before, -1). Places reached in several ways: the shortest one only. */
#define PB_RUN 40                               /* the hops of a run followed, at most */
typedef struct { int16_t pt; uint8_t hops; uint8_t dir[PB_RUN]; } pb_place;
int  pb_reach(const pb_pos *p, pb_place *out, int max);

/* A game: every position since the start, so undo is free. */
enum { PB_STOP = 8, PB_LAID = 16 };             /* an action: a hop's direction, a stop, PB_LAID + a point */
typedef struct {
    pb_pos pos[PB_MAX_PLIES + 1];
    int16_t act[PB_MAX_PLIES];                  /* action i, by pos[i].side */
    int ply;
} pb_game;
#define pb_now(g) (&(g)->pos[(g)->ply])
void pb_new(pb_game *g, int w, int h, uint32_t seed);
int  pb_act(pb_game *g, int act);               /* 0: not allowed */
int  pb_undo(pb_game *g);                       /* 0: nothing to undo */
int  pb_turn_from(const pb_game *g, int ply);   /* the first action of the turn that action ply - 1 is in */
void pb_name(int act, char *out);               /* an action's notation (4 bytes at least) */
int  pb_read(const char **s);                   /* the next action of a notation, s moved on; -1: none, or a bad one */
int  pb_script(pb_game *g, const char *moves);  /* 0: one is bad */

/* the bot (pebblefootball_bot.c, bots.h), and what the screen (pebblefootball.c) gives it; a headless test defines
 * those two */
const pb_game *pebblefootball_live(void);       /* the game on the screen, read-only: the bot copies its position */
int  pebblefootball_show(const char *move);     /* main thread: plays a whole turn, animated; 0: not legal */

#endif
