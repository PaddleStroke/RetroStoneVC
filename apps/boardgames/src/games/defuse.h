/*
 * Defuse the Bomb for one player: the rules. One bomb, one circuit board: the battery and the switches feed logic
 * gates, flip-flops, capacitors and a board timer through traces routed over the board as on a real one (a layer, or
 * two: the bottom one's traces pass under the top one's, and change layer through vias), branching at solder dots,
 * every trace from a pin to pins (no dead ends, no part that matters to nothing); jumper cables reach between far
 * points of it. The countdown module at the top takes POWER (the
 * bomb alive while it carries 1) and A and B (DISARM = A AND B; B optional); DETONATE is a trace running off the board
 * to the detonator in the sticks of explosive. Disarm the bomb before its countdown runs out: A and B both at 1, or
 * POWER at 0. DETONATE at 1 while powered, even for an instant, and it blows. Reading the board is half the puzzle:
 * which switch really reaches which pin. (docs/defuse_rework.md: the design.)
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The parts:
 * - a switch: 0 or 1, flipped by a move; the battery: always 1;
 * - a gate: NOT, AND, OR, XOR, NAND, NOR (2 or 3 inputs; XOR of 3: odd);
 * - a flip-flop: its output turns over each time its input rises from 0 to 1;
 * - a capacitor of n: while its input is 1 it charges a step a tick (a second); full, it fires: its output is 1 for an
 *   instant (a pulse), and it is empty again; its input at 0 empties it;
 * - the board timer of n: counts down a step a tick from the start; at 0 its output becomes 1, for good;
 * - a cable (a jumper wire between two pads): cut by a move, for good (undo or a restart mends it); 0 beyond the cut.
 * After every change (a move, a tick, a pulse and its end): POWER and DETONATE at 1: blown; else POWER at 0, or A and
 * B at 1: disarmed.
 *
 * The level's text (lines; '#' a comment line: the level's name and idea):
 *   T60              the countdown in seconds (optional; 60)
 *   M: P A B         the module (letter M, the top rows): its pins on its lower side, left to right (P, A, optional B)
 *   a: AND ^         a part's letter, its kind (SW, BAT, TIMER n, NOT, AND, OR, XOR, NAND, NOR, FF s, CAP n), its
 *                    number (a switch's or flip-flop's first state, a capacitor's size, the timer's seconds), and for
 *                    a gate, flip-flop or capacitor the side its output leaves (^ v < >)
 *   =                then the top layer, a row a line; another "=" and the bottom layer's rows (a board of two layers)
 *   - | / \  traces;  .  a bend (exactly two ways);  *  a junction (three ways or four: the solder dot);
 *   o  a via (in both layers: the trace changes layer there; no dead ends);  1..9  the two pads of cable n;
 *   !  the detonator's pad, at the board's edge (DETONATE: its wire runs off the board from there);
 *   a letter: a part (a rectangle of that letter, the same in both layers);  space: the bare board.
 * A trace character joins a neighbour only where both point at each other; '.', '*', 'o', '!' and the pads join every
 * trace character pointing at them, and each other side by side (not at a slant). No two traces cross on one layer.
 * A trace pointing straight into a part's side is a pin, and the pins sit as on a real footprint: an output in the
 * middle of its side, the inputs on the opposite side (one: in its middle; two: at its ends; three: at its ends and
 * its middle); a source's one pin in the middle of a side; the module's on its lower side. Every trace is driven and
 * taken (by a part, the module or the detonator), and every part reaches the module or DETONATE through the logic.
 *
 * The notation (script, the screenshots, the tests): "s2" flips switch 2 (switches numbered in reading order: by their
 * top row, then their left column), "c3" cuts cable 3 (its digit), "w" lets a tick pass ("w5": five); "u" undoes, "x"
 * restarts, "h" asks a hint, "=" plays the best way from the start.
 * The solver: the states (switches, cuts, flip-flops, charges, the board timer) searched for the fewest moves, the
 * ticks passing between them; a person is taken to make at most DF_QUICK moves in a tick.
 */
#ifndef DEFUSE_H
#define DEFUSE_H

#include <stdint.h>

#define DF_CHAPTERS 6
#define DF_PER_CHAPTER 10
#define DF_LEVELS (DF_CHAPTERS * DF_PER_CHAPTER)
#define DF_HIST 128
#define DF_SECS 60
#define DF_TICK_MS 1000
#define DF_QUICK 2                              /* the moves a person makes in a tick, at most (the solver's) */
#define DF_FLOOR 4                              /* no bomb blows by itself before that many seconds */
#define DF_W 18                                 /* the board's cells, at most */
#define DF_H 28
#define DF_PARTS 40                             /* the parts and the cables */
#define DF_NETS 120
#define DF_PINS 96
#define DF_MAXSW 8
#define DF_MAXCUT 8
#define DF_MAXFF 4
#define DF_MAXCAP 3
#define DF_NONE 255                             /* no net */

enum { DF_SW, DF_BATTERY, DF_GATE, DF_FLIP, DF_CAP, DF_TIMER, DF_CABLE, DF_MODULE, DF_DET };   /* a part's role */
enum { DF_NOT, DF_AND, DF_OR, DF_XOR, DF_NAND, DF_NOR };                              /* a gate's kind */
enum { DF_PIN_P, DF_PIN_A, DF_PIN_B, DF_PIN_D };   /* the module's pins (D: the detonator's pad, off the module) */
enum { DF_MFLIP, DF_MCUT, DF_MWAIT };          /* a move's kind (a wait: the hint's, the solver's) */
enum { DF_SAFE, DF_LOST, DF_WON };              /* an outcome */
enum { DFD_N, DFD_NE, DFD_E, DFD_SE, DFD_S, DFD_SW, DFD_W, DFD_NW };   /* the eight ways (bit k of a cell's mask) */

static const int df_dx[8] = {0, 1, 1, 1, 0, -1, -1, -1}, df_dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

static inline int df_chapter(int level) { return level / DF_PER_CHAPTER; }
static inline int df_chapter_start(int c) { return c * DF_PER_CHAPTER; }

typedef struct {
    uint8_t role, kind;                         /* a gate's kind */
    char letter;                                /* (a cable: its digit) */
    int8_t x, y, w, h;                          /* its cells (a cable: none) */
    int8_t idx;                                 /* a switch's, flip-flop's, capacitor's or cable's number */
    uint8_t num;                                /* a switch's or flip-flop's first state, a capacitor's size, the
                                                 * timer's ticks */
    uint8_t side;                               /* the side its output leaves (DFD_N, DFD_E, DFD_S, DFD_W; a source:
                                                 * its pin's) */
    uint8_t nin, in[3];                         /* its input nets */
    uint8_t nout, out[4];                       /* the nets it drives */
} df_part;

typedef struct {
    int8_t x, y;                                /* the trace's cell next to the part */
    uint8_t part, way;                          /* the way from that cell into the part */
    uint8_t net, out;                           /* out: the part drives it */
    uint8_t layer;                              /* the trace's layer (0 the top) */
} df_pin;

typedef struct {
    int8_t ax, ay, bx, by;                      /* its pads: a feeds b */
} df_cablegeo;

typedef struct {
    int w, h, layers;                           /* layers: 1 or 2 */
    char map[2][DF_H][DF_W + 1];                /* the text's grids: the top layer, the bottom one */
    uint8_t mask[DF_H][DF_W][2];                /* a cell's ways on each layer (0 the top) */
    uint8_t net[DF_H][DF_W][2];
    uint8_t via[DF_H][DF_W];                    /* 1 a via joining the layers */
    int nparts;
    df_part p[DF_PARTS];
    int order[DF_PARTS];                        /* the parts in the order their values are found */
    int npins;
    df_pin pin[DF_PINS];
    int nnets;
    uint8_t driver[DF_NETS];                    /* the part driving each net (DF_NONE: nobody, always 0) */
    int module;                                 /* the module's part */
    int det;                                    /* the detonator's (a part of one cell: its pad) */
    uint8_t mpin[4];                            /* its pins' nets (B: DF_NONE when none) */
    int nsw, sw[DF_MAXSW];                      /* the switches' parts, by number */
    int ncut, cut[DF_MAXCUT];                   /* the cables' parts */
    df_cablegeo cg[DF_MAXCUT];
    int nff, ff[DF_MAXFF];
    int ncap, cap[DF_MAXCAP];
    int timer;                                  /* the board timer's part (-1: none) */
    int secs;
} df_level;

typedef struct {
    uint8_t sw, cut, ff;                        /* bits */
    uint8_t ch[DF_MAXCAP];                      /* the capacitors' charges */
    uint8_t tmr;                                /* the board timer's ticks left */
} df_state;

typedef struct { uint8_t kind, idx; } df_move;

/* the values a state shows; fire: the capacitors firing now (bit k) */
typedef struct {
    uint8_t net[DF_NETS];                       /* each net's value */
    uint8_t out[DF_PARTS];                      /* each part's output */
    uint8_t ffin[DF_MAXFF], capin[DF_MAXCAP];   /* the flip-flops' and capacitors' inputs */
    uint8_t pin[4];                             /* the module's pins */
    int powered, det, disarm, win;
} df_values;

/* a change's steps as they happened (a move, or a tick: the pulse, its end): the values after each */
#define DF_STEPS 3
typedef struct { int n; df_values v[DF_STEPS]; int origin[DF_STEPS]; } df_steps;

typedef struct {
    df_level D;
    int level;                                  /* 0..DF_LEVELS-1; -1 none */
    int board;                                  /* random play: its place in the pool (difficulty * DF_POOL + ...); -1 */
    int par;
    df_state start, s;
    df_state hist[DF_HIST];                     /* the state before each move */
    int nh;                                     /* the moves made */
    int ticks;                                  /* the ticks gone since the start */
    int hinted;
    int over;                                   /* DF_LOST, DF_WON, else 0 */
    df_values v;                                /* the values now */
} df_game;

/* the levels (defuse_levels.h) */
extern const char *const df_levels[DF_LEVELS];
extern const uint8_t df_pars[DF_LEVELS];

/* the level's text read and checked (the validator); 0 and a reason (with the cell) in err when it is wrong */
int  df_parse(const char *src, df_level *D, char *err, int errsize);
df_state df_start(const df_level *D);
void df_eval(const df_level *D, df_state *s, const uint8_t *ffin_before, unsigned fire, df_values *v);
/* a move or a tick from a state: the outcome (-1: not allowed: a cable cut already); *s changes; the steps shown */
int  df_move_do(const df_level *D, df_state *s, df_move m, df_steps *st);
int  df_tick(const df_level *D, df_state *s, df_steps *st);
int  df_moves(const df_level *D, const df_state *s, df_move *m);
/* the fewest moves to a win from a state (-1: none), the ticks they take in *ticks; the first action in *first (a
 * wait when time must pass first) */
int  df_solve(const df_level *D, const df_state *s, df_move *first, int *ticks);

void df_load(df_game *g, const df_level *D, int level, int par);
int  df_open(df_game *g, int level);            /* 0: none such */
void df_restart(df_game *g);
int  df_play(df_game *g, df_move m);            /* the outcome; -1 not allowed */
int  df_pass(df_game *g);                       /* a tick passes: the outcome */
int  df_undo(df_game *g);                       /* 0: nothing (or blown) */
void df_blow(df_game *g);                       /* the countdown ran out */
int  df_stars(const df_game *g);
int  df_hint(const df_game *g, df_move *m);     /* 0: none from here (undo or restart) */
int  df_script(df_game *g, const char *moves);  /* 0 at the first bad move */

/* ---- the authoring tool's and the test's view of a level ------------------------------------------------------- */
typedef struct {
    int par, ticks;
    int moves_first, lose_first, dead_first;    /* the first moves: blowing, leaving no way */
    int nsol;                                   /* the first actions that start a best way */
    int ways, orders;                           /* the winning orders of the best way's moves, of `orders` */
    int greedy_ok;                              /* the obvious move (lighting most of A and B, or POWER out) works */
    int timing;                                 /* waiting is needed, or a slow player loses */
    int deadline;                               /* the ticks before the bomb blows by itself (0: never) */
    int crossings, junctions, cells;            /* the board's traces (crossings: a trace over another's) */
    int vias;
} df_rating;

int  df_rate(const df_level *D, const df_state *start, df_rating *r);
/* the design rules every level and random board keeps (df_parse checks the reading): DETONATE from logic (never a
 * source alone, cable or not) that shares a switch or the timer with POWER, A or B; 0 and why in err */
int  df_design(const df_level *D, char *err, int errsize);

/* a fair time to look: left alone the bomb blows after *alone seconds (its countdown's, when nothing on the board does
 * it first), DF_FLOOR at least; and a person making a move a second can still win after half of that time (after
 * DF_FLOOR seconds, when only the countdown blows it: a timer may close the way). *last: the last whole second a way is
 * left after (-1: none). 0: not fair */
int  df_fair(const df_level *D, int *alone, int *last);

/* ---- random play (the die tab): boards made by chance, in the levels' own spirit ------------------------------- */
#define DF_RANDOM 3                             /* the difficulties */
#define DF_POOL 60                              /* the boards made beforehand, of each (defuse_pool.h) */
extern const char *const df_pool[DF_RANDOM][DF_POOL];
extern const uint8_t df_pool_pars[DF_RANDOM][DF_POOL];
/* a board's text for a seed and a difficulty (its par in *par); 0: none found (the generator: the tool runs it) */
int  df_make(uint32_t seed, int variant, char *out, int size, int *par);
/* a board of the pool for a seed (0: none) */
int  df_random(df_game *g, int variant, uint32_t seed);
/* the board in play in a number (a hash of its text): another one, and the board has changed */
uint32_t df_stamp(const df_game *g);
/* 1: this board was another one when the games in progress were kept without a stamp */
int  df_was_other(const df_game *g);
/* the authoring tool's draft: a level's logic (a spec: defuse_rules.c) drawn into a board's text from a seed */
int  df_draw(const char *spec, uint32_t seed, char *out, int size, char *err, int errsize);

#endif
