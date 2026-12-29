/*
 * Petri Duel (id petriduel), a game of our own on the mathematics of cell automata, for two players on one device: the
 * rules (a cell a turn, then the whole dish lives one step; the goal). No engine.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The dish: places in rows, each with up to six neighbours (a honeycomb), in one of three dishes: small (61 places),
 * round (85), and the round one with a paper disc of penicillin at its middle, where nothing grows (78). A place's
 * number: PETRI_AT(q, r), r the row (0..10 from player 0's side), q along it, sloping: its neighbours are PETRI_STEP away.
 * Each game starts with one of the ready-made starts (petriduel_starts.h): four cells for player 0, the same turned half
 * round for player 1 and one more, because player 0 moves first.
 * The rules: player 0 first. A turn: a cell of one's own on a free place; then every place at once, by its neighbours
 * (of both colours) as they stand with that cell:
 *   - a cell with four neighbours or more dies (crowded);
 *   - a free place with exactly three neighbours gets a new cell, of the colour that has more of the three;
 *   - all the others stay as they are.
 * After that step, a colony of at least the dish's goal wins (both: the larger one; as large: the game goes on); so
 * does the only colony left. After PETRI_LAST turns the larger colony wins, equal: player 1, who started second.
 * Notation (script, the screenshots and the tests): a place is its row's letter from player 0's side and its number in
 * the row from the left, the places of the paper disc counted ("e4"); spaces between moves.
 */
#ifndef PETRIDUEL_H
#define PETRIDUEL_H

#include <stdint.h>

#define PETRI_DISHES 3
#define PETRI_STARTS 10                            /* the starts of each dish */
#define PETRI_SOWN 4                               /* player 0's cells in one */
#define PETRI_RADIUS 5
#define PETRI_ROWS (2 * PETRI_RADIUS + 1)
#define PETRI_LINE (PETRI_ROWS + 2)                   /* a frame of one place goes all round */
#define PETRI_CELLS (PETRI_LINE * PETRI_LINE)
#define PETRI_AT(q, r) (((r) + 1) * PETRI_LINE + (q) + 1)
#define PETRI_Q(c) ((c) % PETRI_LINE - 1)
#define PETRI_R(c) ((c) / PETRI_LINE - 1)
#define PETRI_LAST 60                              /* turns in a game at most (both players') */
#define PETRI_CROWD 4                              /* this many neighbours: the cell dies */
#define PETRI_BIRTH 3                              /* exactly this many: a cell is born */
extern const int8_t PETRI_STEP[6];                 /* the six neighbours, going round */

enum { PETRI_FREE, PETRI_P0, PETRI_P1, PETRI_DISC, PETRI_OUT };   /* what is in a place (a player's cell: 1 + the player) */

typedef struct {
    uint8_t c[PETRI_CELLS];
    uint8_t side;                               /* who plays */
    uint8_t dish, ply;
    int8_t won;                                 /* -1 playing, else the winner */
} petri_pos;

typedef struct {
    petri_pos pos[PETRI_LAST + 1];
    uint8_t move[PETRI_LAST];
    int ply;
} petri_game;

int  petri_goal(int dish);                         /* the cells that win */
int  petri_places(int dish);                       /* the places a cell can stand on */
void petri_blank(petri_pos *p, int dish);             /* the empty dish */
void petri_lay(petri_pos *p, int dish, const uint8_t s[PETRI_SOWN + 1]);   /* player 0's four cells, player 1's extra one */
void petri_new(petri_game *g, int dish, int start);   /* start 0..PETRI_STARTS-1 */
static inline const petri_pos *petri_now(const petri_game *g) { return &g->pos[g->ply]; }
int  petri_count(const petri_pos *p, int who);
int  petri_near(const petri_pos *p, int c, int who);  /* the cells next to c, who's (-1: both players') */
static inline int petri_can(const petri_pos *p, int c)
{
    return p->won < 0 && c >= 0 && c < PETRI_CELLS && p->c[c] == PETRI_FREE;
}
/* a turn: the cell at c, then the step; sown (optional): the dish with the new cell, before the step. 0: not allowed */
int  petri_make(petri_pos *p, int c, petri_pos *sown);
int  petri_play(petri_game *g, int c);
int  petri_undo(petri_game *g);
/* the notation */
void petri_name(const petri_pos *p, int c, char *s);  /* "e4", 5 bytes at most */
int  petri_place(const petri_pos *p, const char *s, int *len);   /* the place s starts with (len: its letters), -1: none */
int  petri_script(petri_game *g, const char *s);      /* 0: a move is bad (those before it are played) */

/* petriduel.c, for the bot (bots.h) */
const petri_game *petriduel_live(void);
int  petriduel_show(const char *move);

#endif
