/*
 * Yut, the Korean race of the four sticks, on one device: two players, three each for themselves, or four in two
 * teams (partners opposite, sharing their side's four men, as it is played in Korea at the New Year): the rules. No
 * SDL, no sticks: the caller throws them and gives the rules the throw.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The board: 29 points, a square of 20 with its two diagonals. A man's place: 0 waiting beside the board; 1..19 round
 * the square anticlockwise from the start (the bottom right corner), the corners 5 (top right), 10 (top left), 15
 * (bottom left); 20 the start corner again; 21, 22 from the corner 5 to the centre 23, then 24, 25 to the corner 15;
 * 26, 27 from the corner 10 to the centre, then 28, 29 to the start corner; 30 home.
 * The throw: four sticks, each flat on one side and round on the other; the flat sides up count 1, 2, 3, 4 (do, gae,
 * geol, yut), and none is 5 (mo). A stick falls flat side up three times in five, about as a real one does, so that the
 * five is the rarest. With the back step (a variant), one stick is marked: alone flat side up it is a step back.
 * The rules:
 * - A 4 or a 5 earns another throw, before anything moves; the throws wait, and are then used one by one, in any order,
 *   each by any man of the side.
 * - A man that ends a throw on the corner 5 or 10, or on the centre, leaves it by the short cut; one that only passes
 *   goes straight on.
 * - Landing on one's own man: they go on together, as one, from there on.
 * - Landing on the enemy's men sends them all back beside the board, and earns another throw.
 * - A man goes home by passing the start corner (any throw that goes beyond it; exactly on it, it is still there).
 * - The step back: a man goes back the way it came; from the first point to the start corner, one throw from home. A
 *   waiting man cannot take it: with nobody on the board it is lost.
 * - The first side with its four men home wins.
 * Notation (script, the screenshots and the tests): a digit 1..5 is a throw, '-' the step back; a letter a..d a man of
 * the side to move (or any of the men it stands with), then the throw it uses: "5 2 a5 b2 3 a3".
 */
#ifndef YUT_H
#define YUT_H

#include <stdint.h>

#define YU_SIDES 3
#define YU_MEN 4
#define YU_CENTRE 23
#define YU_START 20                             /* the start corner, reached again */
#define YU_POINTS 30                            /* the points are 1..29 */
#define YU_HOME 30
#define YU_THROWS 6                             /* a throw: 1..5, YU_BACK the step back */
#define YU_BACK 0
#define YU_WAIT_MAX 12                          /* throws waiting: with so many, no other is earned */
#define YU_MAX_EVENTS 4096                      /* events kept for undo: longer, the first go */
#define YU_MOVE_EV 16                           /* an event: a throw 0..5, or YU_MOVE_EV + man * 8 + throw */

enum { YU_THROW, YU_MOVE, YU_OVER };            /* what comes next: a throw, a man to move, nothing */
enum { YT_MOVE = 1, YT_AGAIN, YT_LOST };        /* a throw made: choose a man; throw again; it is lost */

typedef struct {
    uint8_t at[YU_SIDES][YU_MEN];               /* each man's place */
    uint8_t slant[YU_SIDES];                    /* bit i: man i came to the centre from the corner 5, or to the corner
                                                 * 15 or 20 by a diagonal (the way it would step back) */
    uint8_t wait[YU_THROWS];                    /* the throws waiting to be used, how many of each */
    uint8_t turn, phase;                        /* the player to move, YU_THROW / MOVE / OVER */
    uint8_t players, back;                      /* 2..4; 1: with the step back */
    int8_t winner;                              /* the player who brought the last man home; -1 */
    uint16_t throws;                            /* throws since the start */
} ypos;

/* A game: the position before every event, so undo is free. */
typedef struct {
    ypos pos, past[YU_MAX_EVENTS];
    uint8_t ev[YU_MAX_EVENTS];
    int n, forgot;                              /* the events kept; the older ones, forgotten */
} ygame;

void yu_new(ygame *g, int players, int back);
static inline int yu_sides(const ypos *p) { return p->players == 3 ? 3 : 2; }
static inline int yu_side(const ypos *p, int player) { return p->players == 4 ? player & 1 : player; }
int  yu_value(int flats, int back);             /* the throw of four sticks (bit i: stick i flat side up; stick 0 the
                                                 * marked one) */
int  yu_odds(int value, int back);              /* a throw's chances in YU_ODDS */
#define YU_ODDS 625
int  yu_waiting(const ypos *p);                 /* how many throws wait */
int  yu_home(const ypos *p, int side);          /* a side's men home */
/* where a man goes from a place with a throw (slant: its bit; the new one in *to_slant), and the points on its way
 * (way: 5 at most, the last one where it ends; NULL), their number in *n; -1: it cannot */
int  yu_walk(int from, int slant, int value, int *to_slant, uint8_t *way, int *n);
int  yu_dest(const ypos *p, int man, int value);   /* where the mover's man ends with a waiting throw; -1: not now */
int  yu_takes(const ypos *p, int man, int value);  /* how many men that sends back */
int  yu_first(const ypos *p, int side, int man);   /* the first man of the side on the same place (they move alike) */
int  yu_movable(const ypos *p, int value);      /* the mover's men that can use the throw (bit i: man i) */
int  yu_throw(ygame *g, int value);             /* YT_*; 0: not now */
int  yu_move(ygame *g, int man, int value);     /* 0: not allowed; else 1 + the men it sent back */
/* the same on a position alone (the bot): value or man known to be allowed */
int  yu_pos_throw(ypos *p, int value);
int  yu_pos_move(ypos *p, int man, int value);
int  yu_undo(ygame *g);                         /* back to the last move's choice (with the throws after it) */
int  yu_script(ygame *g, const char *moves);    /* plays throws and moves in the notation above; 0: one is bad */
void yu_event_text(const ygame *g, int i, char *out, int cap);   /* event i since the start in that notation ("": forgotten) */

/* the bot (yut_bot.c, bots.h) */
const ygame *yut_live(void);                    /* the game on the screen, read-only: the bot copies its position */
/* main thread: plays a move as a tap does (animated): "roll" throws the sticks (the game's own), "a5" moves a man; 0:
 * not now, or not legal */
int  yut_show(const char *move);

#endif
