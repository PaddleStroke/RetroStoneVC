/*
 * Yoté, the game of the Sahel's sands (Senegal, Mali, Gambia), for two players on one device: 5 rows of 6 holes scooped
 * in the ground, 12 men each, pebbles against sticks. No SDL; tested by tests/yote_test.c.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The holes start empty, the men in their owners' hands. A turn is one of these, always free to choose:
 * - a man from the hand into any empty hole;
 * - a man of one's own one hole along a row or a column, to an empty hole;
 * - a jump: a man over an enemy man right next to it, along a row or a column, into the empty hole just beyond. It takes
 *   that man, and then a second one, any of the enemy's men on the ground (none there: no second one; the men in the
 *   hand are safe). One jump a turn, never forced.
 * The end: a player with no man left, on the ground or in the hand, loses. Both down to YOT_FEW men or fewer: a draw,
 * unless the player to move can jump right away. A player who cannot move at all, or YOT_QUIET steps in a row (both
 * players' counted; a man set down or taken starts the count again): the player with more men left wins; as many each,
 * the one who jumped last (nobody ever did: a draw).
 * The rules are the ones most books and sites give (one jump, two men; the draw at three men each; the count of the men
 * when nobody can move). Some play on with several jumps a turn: not here. The count of quiet steps is ours, so that
 * every game ends, and so is the last jump that parts equals: without it half of the strong games are drawn, and nobody
 * has to attack.
 * Players: 0 the pebbles (first), 1 the sticks. Holes: x + 6 * y, x the column a..f from player 0's left, y the row 1..5
 * from their side. The notation: "c3" sets a man down, "c3c4" steps, "c3c5" jumps, "xe2" takes the second man.
 */
#ifndef YOTE_H
#define YOTE_H

#include <stdint.h>

#define YOT_W 6
#define YOT_H 5
#define YOT_N (YOT_W * YOT_H)
#define YOT_AT(x, y) ((y) * YOT_W + (x))
#define YOT_MEN 12
#define YOT_FEW 3
#define YOT_QUIET 30                            /* steps without a man set down or taken: the men are counted */
#define YOT_SOON 15                             /* so many steps before it, the screen counts down */
#define YOT_MAX_PLY 1500                        /* more than a game can last: 48 x 30 steps, 24 set down, 24 taken */
#define YOT_MAX_MOVES 80                        /* 30 holes to fill, 12 x 4 steps and jumps at most */

enum { YOT_PLACE, YOT_STEP, YOT_JUMP, YOT_TAKE };   /* a move's kind */
enum { YOT_PLAY, YOT_WIN0, YOT_WIN1, YOT_DRAW };

typedef struct {
    uint32_t men[2];                            /* bit h: a man of the player's in hole h */
    uint8_t hand[2];
    uint8_t side;
    uint8_t taking;                             /* 1: the side to move has jumped, and takes a second man */
    uint8_t quiet;                              /* steps since the last man set down or taken */
    uint8_t last;                               /* 1 + the player who jumped last; 0: nobody yet */
} yotpos;

typedef struct { uint8_t kind, from, to; } yotmove;   /* a man set down, a second man taken: from = to */

typedef struct {
    yotpos pos[YOT_MAX_PLY + 1];
    yotmove move[YOT_MAX_PLY];
    int ply;
} yotgame;
#define yot_pos(g) (&(g)->pos[(g)->ply])

int  yot_bits(uint32_t v);
static inline int yot_left(const yotpos *p, int player) { return yot_bits(p->men[player]) + p->hand[player]; }
uint32_t yot_jumpers(const yotpos *p, int player);   /* the player's men that could jump, were it their turn */
uint32_t yot_victims(const yotpos *p, int player);   /* the enemy men they would jump over */
int  yot_legal(const yotpos *p, yotmove *out);  /* the moves of the side to move, the end not looked at; their count */
void yot_make(yotpos *p, yotmove m);            /* a legal move */
int  yot_ahead(const yotpos *p);                /* who wins if the men are counted now; -1: nobody */
int  yot_over(const yotpos *p);                 /* YOT_* */
int  yot_hole(const char *s);                   /* "c3" -> its hole; -1: not one */
void yot_name(yotmove m, char *s);              /* its notation: 5 bytes with the NUL */

void yot_new(yotgame *g);
int  yot_play(yotgame *g, yotmove m);           /* 0: not legal, or the game is over */
int  yot_undo(yotgame *g);
int  yot_read(const yotpos *p, const char **s, yotmove *m);   /* a move read, *s moved on; 0: not a legal one */
int  yot_script(yotgame *g, const char *s);     /* "c3 d3 c3e3 xb2": 0 at the first that is not legal */

/* the bot (yote_bot.c, bots.h), and what the screen (yote.c) gives it; a headless test defines those two */
const yotgame *yote_live(void);                 /* the game on the screen, read-only: the bot copies its position */
int  yote_show(const char *move);               /* main thread: one move, animated; 0: not legal */
struct ai_stats;
int  yob_choose(const yotpos *p, int level, uint64_t seed, yotmove *m, struct ai_stats *stats);   /* 0: none */

#endif
