/*
 * Crokinole's rules (no SDL): a round board, a sunk hole in its middle (20 points) and three rings round it (15, 10,
 * 5), eight pegs on the line of the 15. The players flick their discs in turn from the outer line, each in their own
 * quarter. With discs of the other side on the board, a shot must touch one of them (its disc, or one of its side's
 * that it drives there); with none there, its disc (or one of its side's that it moved) must end in the hole or in or
 * on the 15's line. Else the disc shot goes into the ditch, and its side's discs that it moved with it. A disc touching
 * the outer line at rest, or off the board, is in the ditch too. All discs shot, the round is counted: the hole 20, a
 * disc wholly inside a ring that ring's points, one on a line the lower ones. The players start a round in turn; the
 * most points after the last round win, then the most twenties; else a draw.
 * Two players (0 ivory, at the bottom, starts; 1 ebony, at the top), or four in two teams (0 and 2, 1 and 3; seats
 * round the board to the right: bottom, right, top, left), who share their side's discs. Prefix crk_.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The board: 0..100 both ways (y down), its middle at 50, 50; seat 0's quarter at the bottom. The discs are a fifth
 * larger than a real board's (a finger, a phone), the hole and the pegs with them. A shot: the disc's place on the
 * line (-1000..1000, the quarter's left to its right as its player sees it), an angle (centi-degrees, the board's:
 * 0 along +x, 9000 down) and a power (1..1000). Notation (script, history, the bots): "pos:angle:power", e.g.
 * "0:27000:420".
 */
#ifndef CROKINOLE_H
#define CROKINOLE_H

#include "games/cuetable.h"

#define CRK_SIZE 100.0f
#define CRK_MID 50.0f
#define CRK_R 2.5f                              /* a disc */
#define CRK_LINE 40.0f                          /* the outer line, where the discs are shot from */
#define CRK_EDGE 43.0f                          /* the playing surface's edge: past it, the ditch */
#define CRK_DITCH 45.8f                         /* where a disc lies in the ditch */
#define CRK_RIM 48.5f                           /* the rim's inner side, its outer side */
#define CRK_OUTER 51.5f
#define CRK_RING15 13.4f                        /* the rings' lines */
#define CRK_RING10 26.7f
#define CRK_HOLE_R 2.85f                        /* the hole as it is seen */
#define CRK_CATCH 2.1f                          /* a slow disc's middle this near to it falls in */
#define CRK_HOLE_V 32.0f                        /* from this speed on it flies over */
#define CRK_PEGS 8
#define CRK_PEG_R 0.85f
#define CRK_VMAX 190.0f                         /* the speed of a shot at full power */
#define CRK_ARC 41.0f                           /* the disc's place: up to so many degrees either side */
#define CRK_VARIANTS 3
#define CRK_HIST 96                             /* the longest game: four rounds of twelve discs each */

enum { CRK_PLAY, CRK_WIN0, CRK_WIN1, CRK_DRAW };
enum { CRK_ON = -1, CRK_TWENTY = 0, CRK_OUT = 1 };   /* a disc's `down`: on the board, in the hole, in the ditch */
enum { CRK_GOOD, CRK_MISSED, CRK_SHORT };       /* the last shot: good, touched no disc of the other side, not near
                                                 * enough to the middle */

typedef struct {
    cue_world w;                                /* 0 the disc to shoot (its place: any), 1.. the round's discs shot */
    int8_t team[CUE_MAX];                       /* whose they are */
    int players;                                /* 2 or 4 */
    int discs, rounds;                          /* a side's discs in a round; the game's rounds */
    int round, shot;                            /* rounds played; shots in this one */
    int turn, status;
    int total[2], twenties[2];                  /* the finished rounds' points, and their discs in the hole */
    int foul;                                   /* the last shot: CRK_GOOD.. */
    uint32_t gone;                              /* the discs it lost by the rules, at rest (bits as in w) */
} crk_pos;

typedef struct {
    crk_pos pos[CRK_HIST + 1];
    int shot[CRK_HIST][3];                      /* pos, angle, power */
    int ply;
    crk_pos end;                                /* the last round finished, as its last shot left it... */
    int end_ply;                                /* ... after so many shots (-1: none) */
} crk_game;

void crk_table(cue_table *t);
void crk_new(crk_pos *p, int variant, int players);
static inline int crk_team(const crk_pos *p, int seat) { return p->players == 4 ? seat & 1 : seat; }
static inline int crk_side(const crk_pos *p, int seat) { return p->players == 4 ? seat : seat * 2; }   /* 0 bottom,
                                                                                * 1 right, 2 top, 3 left */
static inline float crk_dist(const cue_ball *b) { return hypotf(b->x - CRK_MID, b->y - CRK_MID); }
int  crk_worth(const cue_ball *b);              /* a disc's points where it lies */
int  crk_points(const crk_pos *p, int team);    /* this round's points so far */
int  crk_score(const crk_pos *p, int team);     /* the game's, this round's in it */
int  crk_holed(const crk_pos *p, int team);     /* this round's discs in the hole */
int  crk_on(const crk_pos *p, int team);        /* its discs on the board */
int  crk_left(const crk_pos *p, int team);      /* its discs still to shoot in this round */
/* a point of seat 0's frame turned to a side (0..3) of the board, about its middle */
void crk_turn_pt(int side, float x, float y, float *ox, float *oy);
void crk_spot(const crk_pos *p, int seat, int pos, float *x, float *y);    /* a disc's place on the line */
int  crk_spot_free(const crk_pos *p, int seat, int pos);                   /* 1: no disc lies there */
int  crk_free_pos(const crk_pos *p, int seat, int want);                   /* the free place nearest want */
/* the disc set and struck (the world to run): 0 if not legal (the place taken, out of range, the game over) */
int  crk_ready(const crk_pos *p, int pos, int ang, int pow, cue_world *w);
/* the shot run to its end, the rules applied; end (or NULL): when it ends a round, the board as it left it */
int  crk_shot(crk_pos *p, int pos, int ang, int pow, cue_events *ev, crk_pos *end);
/* how far a disc rolls at a power (free of everything), and the power that rolls it so far */
float crk_roll(int pow);
int  crk_power_for(float dist);
/* what a disc from (x, y) along (dx, dy) (a unit) meets first: a disc's index, -1 nothing (the edge), -2 a peg; how
 * far on in *dist */
int  crk_ray(const cue_world *w, float x, float y, float dx, float dy, float *dist);
int  crk_parse(const char *s, int *pos, int *ang, int *pow, int *len);     /* "pos:ang:pow"; 0 bad */

void crk_game_new(crk_game *g, int variant, int players);
int  crk_play(crk_game *g, int pos, int ang, int pow, cue_events *ev);
int  crk_undo(crk_game *g);
static inline const crk_pos *crk_now(const crk_game *g) { return &g->pos[g->ply]; }

/* the bot (crokinole_bot.c, bots.h) and what the screen (crokinole.c) gives it; a headless test defines those two */
const crk_game *crokinole_live(void);
int crokinole_show(const char *move);
int crk_choose(const crk_pos *p, int level, uint64_t seed, char *move, int cap);   /* 0: none */

#endif
