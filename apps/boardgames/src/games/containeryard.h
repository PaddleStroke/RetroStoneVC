/*
 * Container Yard (id containeryard; our own rules) for two players on one device: the rules (the stacks, the ships at
 * the quay, the secret orders), the deal. No engine.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The yard is a row of six stacks of containers, five high at most; three ships lie at the quay, each with five places
 * in a row, loaded from the stern to the bow. Everything there belongs to both crane drivers. Each player has two
 * secret orders: three different colours in a row on any one ship, in that order.
 * The rules: a turn is two crane moves (the very first turn: one). A move lifts the top container of a stack onto a
 * ship's next place, for good, or onto another stack. At least one of a turn's moves loads a ship. An order is filled
 * the moment its third container lands right behind the other two, whoever loaded them: it is shown, and its player
 * draws a new one. A ship with five containers sails at once; an empty one takes its place, and five containers of the
 * same colours come into the yard, the stern's first, each onto the lowest stack (of equal ones, the leftmost).
 * The first player to fill three orders wins (the short shift: two). When the last ship of the shift has sailed, more
 * orders win; as many: the player whose last one was filled earlier; none at all: a draw.
 *
 * Notation (script, the screenshots and the tests): from and to, a stack a..f, a ship 1..3: "c2" loads the second
 * ship from the third stack, "ce" moves a container from the third stack to the fifth. Spaces between the moves.
 */
#ifndef CONTAINERYARD_H
#define CONTAINERYARD_H

#include <stdint.h>

#define CY_STACKS 6
#define CY_HIGH 5
#define CY_FILL 4                               /* the stacks' height at the start */
#define CY_SHIPS 3
#define CY_HOLD 5                               /* a ship's places */
#define CY_COLOURS 6                            /* at most */
#define CY_ORDERS 2                             /* in hand */
#define CY_ROW 3                                /* an order's containers */
#define CY_DECK 12                              /* a player's orders in a game, at most */
#define CY_WINS 3                               /* the orders to fill, at most */
#define CY_VARIANTS 3                           /* the short shift, the full one, six colours */
#define CY_MAX 160                              /* a game's moves: under two a load, 12 ships' loads and 12 more */
#define CY_NONE 255                             /* no order; an order not known */

/* an order: three colours in a number, a + 6 b + 36 c */
#define CY_ALL 216
static inline int cy_order(int a, int b, int c) { return a + 6 * b + 36 * c; }
static inline int cy_colour(int order, int i) { return i == 0 ? order % 6 : i == 1 ? order / 6 % 6 : order / 36; }

typedef struct {
    uint8_t n[CY_STACKS], box[CY_STACKS][CY_HIGH];          /* the stacks, from the ground */
    uint8_t load[CY_SHIPS], ship[CY_SHIPS][CY_HOLD];        /* the ships, from the stern */
    uint8_t by[CY_SHIPS][CY_HOLD];                          /* who loaded it */
    uint8_t order[2][CY_ORDERS];                            /* in hand (CY_NONE: not known, a bot's copy) */
    uint8_t deck[2][CY_DECK], drawn[2];
    uint8_t filled[2][CY_WINS], won[2], last[2];            /* the orders filled; the turn the last one was */
    uint8_t side, left, loaded;                             /* the player to move, their moves left; one was a load */
    uint8_t sailed, turn, variant;
} cy_pos;

typedef struct { int8_t colours, wins, ships; } cy_shift;   /* ships: how many sail before it ends */
const cy_shift *cy_shift_of(int variant);

/* a move: the stack from, and where to: 0..5 a stack, CY_SHIP + s a ship */
#define CY_SHIP 8
static inline int cy_move(int from, int to) { return from * 16 + to; }
static inline int cy_from(int move) { return move >> 4; }
static inline int cy_to(int move) { return move & 15; }
static inline int cy_loads(int move) { return cy_to(move) >= CY_SHIP; }

void cy_start(cy_pos *p, int variant, uint32_t seed);
int  cy_can(const cy_pos *p, int move);
int  cy_moves(const cy_pos *p, int *out);       /* the legal ones; how many (at most CY_STACKS * 8) */
int  cy_lowest(const cy_pos *p);                /* the stack the next container coming in lands on */
int  cy_run(const cy_pos *p, int ship, int order);  /* how much of the order the ship's last containers make: 0..3 */
int  cy_result(const cy_pos *p);                /* -1 playing, the winner, 2 a draw */

typedef struct {                                /* what a move did, for the screen */
    int ship, place, player, slot, order;       /* the order filled: the ship, its first place, whose, in hand; -1 */
    int sails;                                  /* the ship that left, -1 */
    uint8_t to[CY_HOLD];                        /* the stacks its colours came back to */
} cy_news;
int  cy_make(cy_pos *p, int move, cy_news *news);   /* 0: not legal; news may be NULL */

/* A game: every position since the start, so undo is free. */
typedef struct {
    cy_pos pos[CY_MAX + 1];
    uint8_t move[CY_MAX];
    int ply;
} cy_game;
#define cy_now(g) (&(g)->pos[(g)->ply])
void cy_new(cy_game *g, int variant, uint32_t seed);
int  cy_play(cy_game *g, int move);             /* 0: not legal */
int  cy_undo(cy_game *g);                       /* one crane move; 0: nothing to undo */
void cy_write(int move, char out[4]);
int  cy_read(const char **s);                   /* a move read, *s moved on; -1: bad */
int  cy_script(cy_game *g, const char *moves);  /* plays moves in the notation above; 0: one is bad */

/* the bot (containeryard_bot.c, bots.h), and what the screen (containeryard.c) gives it; a headless test defines both */
const cy_game *containeryard_live(void);        /* the game on the screen, read-only: the bot copies what its seat sees */
int  containeryard_show(const char *move);      /* main thread: plays a move, animated; 0: not legal */

#endif
