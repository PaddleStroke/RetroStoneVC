/*
 * Pencil Football (id papersoccer: the pencil game known as paper soccer) for two players on one device: the rules
 * (the pitch, one line at a time, the bounces, the goals, a ball with nowhere to go). No engine.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The pitch: w x h squares of a squared paper (6 x 8, 8 x 10, 10 x 12 in the app; both even, so there is a centre), a
 * goal two squares wide and one deep in the middle of each short side. The ball lies on a point (x, y), x 0..w from
 * the left, y 0..h from the bottom; the goals' far points are at y -1 (player 0's goal, at the bottom) and y h + 1
 * (player 1's). A point's number: (y + 1) * PS_ROW + x.
 * The rules: player 0 first. A turn moves the ball one step along a square's side or its diagonal and draws the line.
 * A line is drawn once only; nothing runs along the edge of the pitch nor through it (the mouth of a goal is open).
 * The ball coming to a point already touched by a line, or on the edge (the posts too), bounces: the same player draws
 * again. The ball in a goal: the player attacking it wins, whoever put it there. A player who must draw and can't
 * loses (it happens only at the end of one's own run: a new point always leaves lines to the next player).
 * Notation (script, the screenshots and the tests): a digit a line, as the digits lie on a keypad: 8 up (towards
 * player 1's goal), 9 up right, 6 right, 3 down right, 2 down, 1 down left, 4 left, 7 up left; spaces are free:
 * "8 97 6" is "8976".
 */
#ifndef PAPERSOCCER_H
#define PAPERSOCCER_H

#include <stdint.h>

#define PS_MAX_W 10
#define PS_MAX_H 12
#define PS_ROW (PS_MAX_W + 1)
#define PS_POINTS (PS_ROW * (PS_MAX_H + 3))
#define PS_MAX_LINES 512                        /* more than the 10 x 12 pitch has */

typedef struct {
    uint8_t w, h;
    uint8_t side;                               /* who draws */
    uint8_t over;                               /* 0, or 1 + the winner */
    int16_t ball;
    uint8_t used[PS_POINTS];                    /* bit d: no line can leave the point that way (drawn, or a wall) */
} psc_pos;

/* the eight directions, clockwise from up (y up) */
extern const int8_t PS_DX[8], PS_DY[8];
#define PS_PT(x, y) (((y) + 1) * PS_ROW + (x))
#define PS_X(p) ((p) % PS_ROW)
#define PS_Y(p) ((p) / PS_ROW - 1)
static inline int psc_to(int p, int d) { return p + PS_DY[d] * PS_ROW + PS_DX[d]; }
static inline int psc_goal(const psc_pos *p, int pt)   /* the player whose goal it is; -1: a point of the pitch */
{
    return pt < PS_ROW ? 0 : PS_Y(pt) > p->h ? 1 : -1;
}

void psc_start(psc_pos *p, int w, int h);
static inline int psc_can(const psc_pos *p, int d) { return !p->over && !(p->used[p->ball] >> d & 1); }
/* what drawing that way would do (it must be allowed) */
enum { PS_NEXT, PS_BOUNCE, PS_WINS, PS_LOSES };  /* the other's turn, draw again, a goal, an own goal or a dead end */
int  psc_what(const psc_pos *p, int d);
int  psc_make(psc_pos *p, int d);                 /* draws a line: 0 not allowed */
int  psc_dir(char c);                            /* a digit's direction, -1 */
char psc_digit(int d);

/* A game: every position since the start, so undo is free. */
typedef struct {
    psc_pos pos[PS_MAX_LINES + 1];
    uint8_t dir[PS_MAX_LINES];                  /* line i, drawn by pos[i].side from pos[i].ball */
    int ply;
} psc_game;
#define psc_now(g) (&(g)->pos[(g)->ply])
void psc_new(psc_game *g, int w, int h);
int  psc_play(psc_game *g, int d);                /* 0: not allowed */
int  psc_undo(psc_game *g);                       /* 0: nothing to undo */
int  psc_run(const psc_game *g);                  /* the lines of the last turn (or of the one being played) so far */
int  psc_script(psc_game *g, const char *moves);  /* plays lines in the notation above; 0: one is bad */

/* the bot (papersoccer_bot.c, bots.h), and what the screen (papersoccer.c) gives it; a headless test defines those
 * two */
const psc_game *papersoccer_live(void);          /* the game on the screen, read-only: the bot copies its position */
int  papersoccer_show(const char *move);        /* main thread: plays a whole turn ("897"), animated; 0: not legal */
/* the shortest run from here into the other's goal (a bounce at every point but the last): its lines in dir, their
 * number (0: none) */
int  psb_shot(const psc_pos *p, uint8_t *dir, int max);

#endif
