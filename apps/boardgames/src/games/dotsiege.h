/*
 * Dot Siege (id dotsiege: the pencil game of Polish and Russian schools known as Kropki, Tochki or Dots) for two
 * players on one device: the rules (a dot a turn, the fences found, nested or several at once, the dots they take, a
 * trap one steps into, stopping). No engine.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The sheet: w x h points of a squared paper (9 x 12, 10 x 14, 12 x 16 in the app). The game starts with a small cross
 * in the middle, two dots each, so that the fight begins at once. A point's number: (y + 1) * DS_ROW + x + 1, x 0..w-1
 * from the left, y 0..h-1 from the bottom: a frame of one point (outside the sheet) goes all round.
 * The rules: player 0 first, a dot a turn on a free point.
 *   - A fence is a closed chain of one's own dots, each next to the one before along a side or a diagonal of a square.
 *     The edge of the sheet is no fence. Seen from inside: a dot is fenced in when no path of side steps leads from it
 *     to the outside without crossing a live dot of the other player's.
 *   - A dot that closes a fence round a live enemy dot takes everything inside: the enemy dots count as taken, the free
 *     points inside are lost to both, one's own dots taken there before are live again. The fence is the tightest one
 *     round the pocket the enemy dots stand in; a smaller fence of one's own wholly inside it is swallowed.
 *   - A fence with no enemy dot in it takes nothing yet: it is a trap. An enemy dot played in it is taken at once,
 *     unless it closes a fence itself (that one is found first).
 *   - A dot taken is dead: no fence goes through it.
 *   - Instead of a dot a player may stop; two stops in a row end the game. It ends too when the sheet is full, and when
 *     no dot on it can be taken any more, however the free points were filled. Most dots taken wins; as many each:
 *     player 1 wins, who started second (starting is worth about that much: see tests/ai_dotsiege_test.c). No draws.
 * Notation (script, the screenshots and the tests): a point is its column's letter and its row's number from the bottom
 * ("d4"), "stop"; spaces between moves.
 */
#ifndef DOTSIEGE_H
#define DOTSIEGE_H

#include <stdint.h>

#define DS_MAX_W 12
#define DS_MAX_H 16
#define DS_ROW (DS_MAX_W + 2)
#define DS_PTS (DS_ROW * (DS_MAX_H + 2))        /* 252: a point fits a byte */
#define DS_MAX_DOTS (DS_MAX_W * DS_MAX_H)
#define DS_MAX_PLY (2 * DS_MAX_DOTS + 4)        /* every dot, a stop before each */
#define DS_STOP 0                               /* the stop, as a move (point 0 is in the frame) */
#define DS_OFF 3                                /* dot[] outside the sheet */

typedef struct {
    uint8_t w, h, side;                         /* side: who plays */
    uint8_t stops;                              /* the stops in a row */
    uint8_t over;                               /* 1: the game is over (ds_winner) */
    uint8_t dot[DS_PTS];                        /* 0 nobody's, 1 + the player, DS_OFF */
    uint8_t land[DS_PTS];                       /* 1 + the player whose fence it lies in; 0 none */
    int16_t took[2];                            /* the enemy dots each has taken */
    int16_t left;                               /* the free points */
} ds_pos;

#define DS_PT(x, y) (((y) + 1) * DS_ROW + (x) + 1)
#define DS_X(p) ((p) % DS_ROW - 1)
#define DS_Y(p) ((p) / DS_ROW - 1)
extern const int8_t DS_STEP[8];                 /* the eight neighbours, clockwise from up; the even ones: sides */

/* a live dot of player who: it can be in a fence */
static inline int ds_live(const ds_pos *p, int pt, int who)
{
    return p->dot[pt] == 1 + who && p->land[pt] != 2 - who;
}
static inline int ds_free(const ds_pos *p, int pt) { return !p->dot[pt] && !p->land[pt]; }

/* a fence closed: its dots in order (each next to the one before, the last to the first; a dot may come twice where
 * the fence pinches), the points it took (land and dots inside) */
typedef struct {
    uint8_t who, n, chain[DS_MAX_DOTS];
    uint8_t in[DS_PTS];                         /* 1: inside */
    int16_t took;                               /* the enemy dots newly taken in it */
} ds_fence;
#define DS_FENCES 4                             /* one dot closes four at most: it has four sides */
typedef struct { int n; ds_fence f[DS_FENCES]; } ds_fences;

void ds_start(ds_pos *p, int w, int h);         /* with the cross in the middle */
void ds_blank(ds_pos *p, int w, int h);         /* a bare sheet (the tests) */
/* plays a point, or DS_STOP: 0 not allowed; the fences it closed in f (NULL: not wanted) */
int  ds_make(ds_pos *p, int pt, ds_fences *f);
int  ds_open(const ds_pos *p, int who);         /* 1: who could still take a dot if every free point were theirs */
static inline int ds_winner(const ds_pos *p)    /* who wins as it stands */
{
    return p->took[0] > p->took[1] ? 0 : 1;
}
int  ds_point(const ds_pos *p, const char *s, int *len);   /* a move read in the notation, -1: none; its length */
void ds_name(int pt, char out[8]);

/* A game: every position since the start, so undo is free. */
typedef struct {
    ds_pos pos[DS_MAX_PLY + 1];
    uint8_t move[DS_MAX_PLY];
    int ply;
} ds_game;
#define ds_now(g) (&(g)->pos[(g)->ply])
void ds_new(ds_game *g, int w, int h);
int  ds_play(ds_game *g, int pt, ds_fences *f); /* 0: not allowed */
int  ds_undo(ds_game *g);                       /* 0: nothing to undo */
int  ds_script(ds_game *g, const char *moves);  /* plays moves in the notation above; 0: one is bad */

/* the bot (dotsiege_bot.c, bots.h), and what the screen (dotsiege.c) gives it; a headless test defines those two */
const ds_game *dotsiege_live(void);             /* the game on the screen, read-only: the bot copies its position */
int  dotsiege_show(const char *move);           /* main thread: plays a move, animated; 0: not legal */
int  dsb_same(const ds_game *g);                /* the test's: the bot's own fast board agrees on the whole game */

#endif
