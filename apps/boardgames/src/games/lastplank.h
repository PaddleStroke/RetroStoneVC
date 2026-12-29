/*
 * Tipping Tide (id lastplank; our own rules, a cousin of the mathematicians' No Tipping game) for two players
 * on one device: the rules (the plank and its places, the crews, the lean, the rising sea), the cargo of each new
 * plank. No engine.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The plank lies across a barrel. Its places are a row, 0..n-1 from the left; the one over the barrel is `mid`. A place
 * is worth its distance from the barrel: 0 over it, 1 beside it, and so on out to the ends. Two crates of cargo lie
 * on it from the start, one on each side, and belong to nobody.
 * The rules: a turn puts one of your crew on a free place, for good. A crew member scores its weight times its place's
 * worth. The same number is its pull on the plank: the lean is the pulls on the right less the pulls on the left. After
 * most turns the sea rises. The plank's end may not touch it, the rise included: whoever makes it touch loses at once. Everybody aboard and dry: the higher score wins; as many points: a draw.
 * The odd crew has three members with ways of their own:
 *   gull     pulls its side up: a weight below zero (its score counts as any other's)
 *   skunk    the other crew's members next to it score nothing (they pull as before)
 *   penguin  slides from the place it is given down the lean (its own pull counted) over the free places, as far as it
 *            can; it scores where it stops
 *
 * The lean is exact, in whole numbers, and so is what the screen shows: an end is (lean x its arm) lower than on a level
 * plank, an arm being 2 x the places on that side + 1 (from the barrel to the end, in half places); the sea stands at
 * lp_sea() in the same measure. An end touches when it is lower than the sea: no rounding anywhere.
 *
 * Notation (script, the screenshots and the tests): the member and the place, "6a": a member 1..5 by its weight, g the
 * gull, s the skunk, p the penguin; the places a, b, c... from the left. Spaces between the moves.
 */
#ifndef LASTPLANK_H
#define LASTPLANK_H

#include <stdint.h>

#define LP_PLACES 13                            /* at most */
#define LP_CREW 5                               /* at most */
#define LP_BOARDS 3                             /* the picker's: the long plank, the barrel to one side, the short one */
#define LP_CREWS 2                              /* the plain crew, the odd one */
#define LP_VARIANTS (LP_BOARDS * LP_CREWS)      /* variant = board * LP_CREWS + crew */
#define LP_MAX (2 * LP_CREW)                    /* a game's moves, at most */

/* the members: 1..5 the plain ones, by weight; then the odd ones */
enum { LP_MOUSE = 1, LP_HEN, LP_CAT, LP_PIG, LP_BEAR, LP_GULL, LP_SKUNK, LP_PENGUIN, LP_KINDS };
enum { LP_FREE = -1, LP_CARGO = 2 };            /* who[]: nobody, a crate (kind[]: its weight); else the player */

typedef struct {
    int8_t who[LP_PLACES], kind[LP_PLACES];
    uint16_t hand[2];                           /* bit k: member k still ashore */
    int16_t lean;                               /* below 0: to the left */
    int8_t ply, side;                           /* side: the player to move */
    int8_t wet;                                 /* the player who tipped the plank, -1: nobody */
    uint8_t variant;
} lp_pos;

typedef struct { int8_t n, mid, crew; } lp_board;   /* the places, the one over the barrel, how many each player has */
const lp_board *lp_board_of(int variant);
int  lp_weight(int kind);
static inline int lp_move(int kind, int place) { return kind * 16 + place; }
static inline int lp_kind(int move) { return move / 16; }
static inline int lp_place(int move) { return move % 16; }

void lp_start(lp_pos *p, int variant, uint32_t seed);   /* the crews ashore, the cargo by the seed */
int  lp_arm(int variant, int right);            /* that end's arm, in half places */
int  lp_sea(int variant, int ply);              /* how far an end may come down after `ply` moves (0: before the first) */
int  lp_dip(int variant, int lean);             /* how far the lower end comes down */
int  lp_total(int variant);                     /* the moves of a whole game */
int  lp_can(const lp_pos *p, int move);         /* 1: the member is ashore, the place free */
int  lp_stop(const lp_pos *p, int move);        /* where the member ends up (the penguin slides) */
int  lp_lean(const lp_pos *p, int move);        /* the lean this move would give */
int  lp_dry(const lp_pos *p, int move);         /* 1: the ends stay above the sea */
int  lp_make(lp_pos *p, int move);              /* played; 0: not legal */
int  lp_moves(const lp_pos *p, int dry, int *out);  /* the moves (dry 1: those that stay dry only); how many */
int  lp_worth(const lp_pos *p, int place);      /* what the member there scores now */
int  lp_score(const lp_pos *p, int player);
int  lp_result(const lp_pos *p);                /* -1 playing, the winner, 2 a draw */

/* A game: every position since the start, so undo is free. */
typedef struct {
    lp_pos pos[LP_MAX + 1];
    int16_t move[LP_MAX];
    int ply;
} lp_game;
#define lp_now(g) (&(g)->pos[(g)->ply])
void lp_new(lp_game *g, int variant, uint32_t seed);
int  lp_play(lp_game *g, int move);             /* 0: not legal */
int  lp_undo(lp_game *g);                       /* 0: nothing to undo */
void lp_write(int move, char out[4]);
int  lp_read(const char **s);                   /* a move read, *s moved on; -1: bad */
int  lp_script(lp_game *g, const char *moves);  /* plays moves in the notation above; 0: one is bad */

/* the bot (lastplank_bot.c, bots.h), and what the screen (lastplank.c) gives it; a headless test defines those two */
const lp_game *lastplank_live(void);            /* the game on the screen, read-only: the bot copies it */
int  lastplank_show(const char *move);          /* main thread: plays a move, animated; 0: not legal */

#endif
