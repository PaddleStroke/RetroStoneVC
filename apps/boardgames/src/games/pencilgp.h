/*
 * Pencil Grand Prix (id pencilgp: the pencil game known as Racetrack) for one to four players on one device: the rules
 * (the car's arrow, the road's edge, the grass, the finish), the circuits' generator and its solver. No engine.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The sheet: w x h squares of a squared paper; a car stands on a point (x, y), x 0..w from the left, y 0..h from the
 * bottom. The road is a closed band about four squares wide round a smooth middle line. How far inside the road a place
 * is (pgp_room) is kept on a fine grid (PG_SUB nodes a square) and read between the nodes in whole numbers: the rules
 * and the picture use the same edge, and every machine makes the same circuit from the same seed.
 * The rules: a car goes on by its last move, changed by at most one square each way: nine points, the middle one its
 * last move again. All the cars start at rest just past the start line and go once round; the line is a wall
 * backwards. A stroke that leaves the road ends in the grass: allowed only when no other point is left (each is in the
 * grass or under another car); the car comes back to rest on the road's nearest point and misses two turns. A
 * point under another car can't be taken, but cars pass through each other. Everybody has the same number of turns: the
 * round in which a car crosses the line is the last, and the car farthest past the line wins (as far: a win shared).
 * Notation (script, the screenshots and the tests): a digit a turn, as the nine points lie on a keypad: 5 the last move
 * again, 8 a square more upwards, 1 a square more down and left...; spaces are free.
 */
#ifndef PENCILGP_H
#define PENCILGP_H

#include <stdint.h>

#define PG_CARS 4
#define PG_MAX_W 26
#define PG_MAX_H 31
#define PG_ROW (PG_MAX_W + 1)
#define PG_POINTS (PG_ROW * (PG_MAX_H + 1))
#define PG_PT(x, y) ((y) * PG_ROW + (x))
#define PG_V 7                                  /* the fastest: squares a turn, each way */
#define PG_VN (2 * PG_V + 1)
#define PG_ONE 64                               /* a square in the fine units of lengths and places */
#define PG_SUB 4                                /* the road's nodes a square */
#define PG_NODES_W (PG_MAX_W * PG_SUB + 1)
#define PG_NODES_H (PG_MAX_H * PG_SUB + 1)
#define PG_SAMPLES 640                          /* the middle line's points, at most */
#define PG_ROUNDS 200                           /* a race ends there at the latest: the farthest car wins */
#define PG_MAX_PLY (PG_ROUNDS * PG_CARS)
#define PG_NEVER 0xffff

enum { PG_SHORT, PG_MEDIUM, PG_LONG, PG_SIZES };

typedef struct {
    uint32_t seed;
    int size, w, h;
    int n;                                      /* the middle line: n points (fine units), half the road's width, */
    int16_t mx[PG_SAMPLES], my[PG_SAMPLES], half[PG_SAMPLES];
    int32_t len[PG_SAMPLES], length;            /* how far along each one is, from the start line; the whole lap */
    int16_t field[PG_NODES_H][PG_NODES_W];      /* how far inside the road each node is; below 0: in the grass */
    uint8_t on[PG_POINTS];                      /* 1: a point of the road */
    int16_t prog[PG_POINTS];                    /* a road point's place along the lap, 0..1000 */
    int axis, dir;                              /* the start line's way: along x (0) or y (1), up (1) or down (-1) */
    int line, mid;                              /* its place that way, the road's middle across it (fine units) */
    int8_t slot[PG_CARS][2];                    /* where the cars start, the best place first */
    /* the solver: from a point at a speed, the turns to the finish with perfect driving * 16, less the squares past the
     * line (15 - them); PG_NEVER: a crash can't be avoided any more (or no road there) */
    uint16_t best[PG_POINTS][PG_VN * PG_VN];
    int par;                                    /* the fewest turns from the first slot */
    int tries;                                  /* the circuits drawn before this one was good */
} pgp_track;

#define PG_VEL(vx, vy) (((vy) + PG_V) * PG_VN + (vx) + PG_V)

void pgp_track_make(pgp_track *t, int size, uint32_t seed);
/* how far inside the road a place is, fine units (0 its edge; below: the grass) */
int  pgp_room(const pgp_track *t, int fx, int fy);
/* the stroke from (x, y) by (dx, dy): PG_OK it stays on the road, PG_LINE it crosses the finish (*past: the squares
 * past the line), PG_GRASS it leaves the road (*ex, *ey: the last place on it, fine units). past, ex, ey: or NULL */
enum { PG_OK, PG_LINE, PG_GRASS };
int  pgp_stroke(const pgp_track *t, int x, int y, int dx, int dy, int *past, int *ex, int *ey);
/* the solver's answer at a point and a speed (PG_NEVER outside) */
static inline int pgp_best(const pgp_track *t, int x, int y, int vx, int vy)
{
    if (x < 0 || y < 0 || x > t->w || y > t->h || vx < -PG_V || vx > PG_V || vy < -PG_V || vy > PG_V) return PG_NEVER;
    return t->best[PG_PT(x, y)][PG_VEL(vx, vy)];
}
static inline int pgp_turns(int best) { return best == PG_NEVER ? 999 : best >> 4; }

typedef struct {
    int8_t x, y, vx, vy;
    uint8_t skip;                               /* the turns it still misses */
    uint8_t past;                               /* finished: the squares past the line (0: still racing) */
    uint8_t crashes;
} pgp_car;

typedef struct {
    pgp_car car[PG_CARS];
    uint8_t n, side;                            /* the cars, who plays */
    uint8_t over;                               /* bit p: car p wins (0: racing) */
    uint8_t left;                               /* bit p: car p has not finished when the race ended (its end) */
    int16_t round;                              /* the rounds played whole: a car's turns */
} pgp_pos;

/* the nine points, 0..8, as on a keypad (digit - 1): from the left, from the bottom */
#define PG_DX(i) ((i) % 3 - 1)
#define PG_DY(i) ((i) / 3 - 1)
enum { PG_FREE, PG_FINISH, PG_TAKEN, PG_OFF };  /* the road, past the line, another car (or too fast), the grass */
int  pgp_dot(const pgp_track *t, const pgp_pos *p, int i);
int  pgp_must_crash(const pgp_track *t, const pgp_pos *p);   /* 1: no point left but in the grass */
int  pgp_can(const pgp_track *t, const pgp_pos *p, int i);
int  pgp_make(const pgp_track *t, pgp_pos *p, int i);        /* a turn: 0 not allowed */
int  pgp_perfect(const pgp_track *t, const pgp_pos *p);      /* the solver's point for the car to play (-1: only grass) */
int  pgp_place(const pgp_track *t, const pgp_pos *p, int car);   /* how far along the lap, 0..1000 (1000 +: finished) */

/* A game: every position since the start, so undo is free. */
typedef struct {
    pgp_track t;
    pgp_pos pos[PG_MAX_PLY + 1];
    uint8_t dir[PG_MAX_PLY];                    /* turn i: the point taken by pos[i].side */
    int ply;
} pgp_game;
#define pgp_now(g) (&(g)->pos[(g)->ply])
void pgp_new(pgp_game *g, int size, uint32_t seed, int cars);
void pgp_restart(pgp_game *g, int cars);          /* the same circuit again */
int  pgp_play(pgp_game *g, int i);
int  pgp_undo(pgp_game *g);
int  pgp_script(pgp_game *g, const char *moves);  /* plays turns in the notation above; 0: one is bad */

/* the bot (pencilgp_bot.c, bots.h), and what the screen (pencilgp.c) gives it; a headless test defines those two */
const pgp_game *pencilgp_live(void);             /* the game on the screen, read-only (its circuit never changes) */
int  pencilgp_show(const char *move);           /* main thread: plays a turn ("5"), animated; 0: not legal */

#endif
