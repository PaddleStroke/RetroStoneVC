/*
 * Hippo Hose: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hippohose/LICENSE.
 *
 * play.c is the game rules (no drawing, no sound: deterministic, testable alone: tests/test_rules.c), bot.c the test
 * hook's players; draw.c is the video, main.c the flow (the title with the players joining, play, game over), input,
 * sound, save RAM, options and save states. The house style kit is games/common (docs/art-direction.md).
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"

#define MAX_PLAYERS 4                   /* the house kit's HU_MAX_PLAYERS: 4 pads */
#define SEC         60                  /* frames */
#define Q8_ONE      256

/* ---- the street, in the rules' pixels (the 320x240 stage; a phone draws the floors twice as tall, draw.c) ----------- */
#define COLS_MAX      5
#define ROWS_MAX      4
#define CELLS         (COLS_MAX * ROWS_MAX)     /* a cell: a window and the wall round it; cell = row * COLS_MAX + column */
#define CELL_W        40
#define CELL_H        32
#define FACADE_Y      160       /* the first floor's bottom: a finger above it aims, below it walks */
#define GROUND_Y      208       /* the hippos' feet */
#define BELLY_Y       (GROUND_Y - 22)   /* where a jumper meets a belly */
#define WALK_X0       70        /* the hippos' way; at its ends they drink: snout and hydrant inside a phone's columns */
#define WALK_X1       250

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
#define HIPPO_V       (Q8_ONE * 27 / 10)        /* px per frame (Q8): the street in 76 frames */
#define REACH         60        /* px, sideways: the jet's reach. Farther: the hippo walks there by itself */
#define TANK          300       /* frames of water in a full belly */
#define DRINK_T       72        /* frames to drink a full belly */
#define SIP           90        /* ... and what it finds to drink on the way to the next house, no more: go and drink */
#define SIP_V         3         /* (so much a frame) */
#define DRINK_R       8         /* px from the hydrant */
#define SNAP_R        20        /* px: a finger on the street this close to a landing place, or to the hydrant, means it */
#define FLY_T         16        /* frames a drop flies */
#define AIM_V         12        /* px per frame: the jet's end follows the aim */
#define PUFF_T        10        /* frames the hippo puffs itself up before its jet reaches a window: until then it dribbles on the street */

#define HEAT_FULL     (1 << 16)
#define HEAT_START    (HEAT_FULL / 5)   /* a new fire */
#define HEAT_2        (HEAT_FULL * 2 / 5)       /* the three sizes of a fire: from here it is middling ... */
#define HEAT_3        (HEAT_FULL * 7 / 10)      /* ... and big: it spreads, and somebody jumps */
#define DOUSE_T       52        /* frames of water that put out the biggest fire */
#define WET_T         (5 * SEC) /* a window that got water can't catch fire for this long */
#define SMOKE_T       (5 * SEC / 2)     /* a window smokes this long before it catches fire: a splash saves it */
#define SMOKE_HITS    6         /* frames of water that save it */

#define WAVE_T        100       /* somebody waves at the window this long before the jump */
#define FALL_T(row)   (62 + 18 * (row))         /* frames in the air, under an umbrella */
#define LATE_T        8         /* ... then from the belly's height to the ground: a hippo may still get there */
#define JUMP_GAP      36        /* two landings: at least the hippo's way between them and this (one can always do both) */
#define CATCH_R       {20, 22, 25}      /* px: the belly's reach, by its size (belly_size): wider than the picture */
#define FALL_FIRES(n) (((n) * 3 + 3) / 4)        /* so many windows of n on fire: the house trembles, */
#define CRACK_T       (6 * SEC) /* ... and gives way after this long, unless enough of them are put out: the end */
#define PATIENCE_T    (35 * SEC)        /* a house that burns longer than this: the calls for help come faster and faster */
#define FIRES_MAX     4         /* a house starts with no more fires than a full belly puts out (a crew: play.c) */
#define FIRST_GROW    1300      /* frames from nothing to the biggest fire in the first house (play.c grow_t: the others) */
#define BOUNCE_T      70        /* frames of a bounce off a belly and away */
#define ASIDE         18        /* px: after the mistake, those still in the air sit down this far beside their landing place */
#define JUMPERS       8

#define CHAIN_T       (2 * SEC) /* a fire put out within this after the last one: a chain, 1, 2, 3, 4 points */
#define CHAIN_MAX     4
#define CATCH_PTS     3         /* a catch (1 from a window that somebody left before) */
#define CATCH_PAID    3         /* ... 1 for the next ones from the same window, nothing after this many: put it out! */
#define CLEAR_PTS     5         /* a house saved */
#define WASH_PTS      2         /* each clean washing line at the end of a house */
#define WASH_MAX      3

#define CLEAR_T       110       /* the house is saved: joy, the washing counted */
#define WASH_AT(k)    (30 + 18 * (k))
#define MOVE_T        90        /* then on to the next house */
#define SINK_T        72        /* a house that gives way goes down for this long */
#define HOUSE_DX      256       /* px between two houses */
#define PAN_T         48        /* the first frames of a run: from the title's square to the first house */
#define PANEL_DELAY   70        /* frames between somebody's landing on the street and the results; */
#define FELL_DELAY    (SINK_T + 40)     /* ... between a house's giving way and them */
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {50, 120, 230, 400}       /* bronze, silver, gold, pearl (DESIGN.md "Balance") */
#define HURRY_HOUSE   4         /* the music hurries from this house (0: the first) */

#define ZOOM_H        504       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md "Screen") */

/* ---- play.c: the rules ------------------------------------------------------------------------------------------ */
typedef struct cell {
    int32_t heat;               /* 0: no fire .. HEAT_FULL */
    int smoke;                  /* > 0: it will catch fire in so many frames */
    int src;                    /* ... from this cell; -1: a spark of the chimney's */
    int wet;                    /* > 0: frames it can't catch fire */
    int hits;                   /* frames of water on the smoke */
    int spread;                 /* a big fire: frames before it reaches for a neighbour */
    int jump;                   /* ... before somebody comes to the window */
    int jumps;                  /* people who left by it */
    int hiss;                   /* > 0: water on a fire just now (steam) */
    int pop, pop_t;             /* the last points it paid, frames since (the picture's +N; 0: a smoke splashed in time) */
} cell;

enum jumper_state { JS_NONE, JS_WAVE, JS_FALL, JS_BOUNCE, JS_PLOP };
typedef struct jumper {
    int state, t;               /* state, frames in it */
    int cell, kind;             /* the window, the picture */
    int32_t x, y;               /* Q8 */
    int dir;                    /* the side it bounces to */
    int pop;                    /* the points of the catch */
} jumper;

enum hippo_state { HS_OFF, HS_IDLE, HS_RUN, HS_SPRAY, HS_DRINK, HS_CHEER, HS_DOWN };
typedef struct drop { int16_t x0, x, y; int16_t on; } drop;     /* from the snout at x0 to x, y */
typedef struct hippo {
    int state, t;               /* state, frames in it */
    int32_t x;                  /* Q8 */
    int dir;                    /* 1 right, -1 left */
    int water;                  /* 0 .. TANK */
    int target;                 /* the cell it puts out by itself (A held, a tap), -1 none; A held on: it stays there, fire or not */
    int a_was;                  /* A was held in the last frame */
    int puff;                   /* 0 .. PUFF_T: how far it is puffed up for the jet */
    int tapped;                 /* the target comes from a tap: it stays without a finger */
    int walk;                   /* the x it goes to (a finger on the street), -1 none */
    int aimed;                  /* a finger aimed in the last frame too (a second one may send it for a walk) */
    int ax, ay;                 /* where the jet's end is */
    int spray;                  /* it sprays this frame */
    int dry;                    /* > 0: it wanted to and has no water (frames) */
    int bounce;                 /* > 0: the belly wobbles from a catch */
    drop drops[FLY_T];
    int chain, chain_t;
    int score, outs, catches;
} hippo;

typedef struct input {
    int dx, dy;                 /* the D-pad: -1, 0, 1 */
    int px, py;                 /* ... pressed on this frame */
    int a;                      /* A pressed: put out the nearest fire, that one only; the D-pad chooses another */
    int aim, ax, ay;            /* a finger on the house: spray there */
    int tap;                    /* a short tap ended there: put that window out */
    int walk;                   /* a finger on the street: go to this x; -1 none */
} input;

enum phase { PH_FIRE, PH_CLEAR, PH_MOVE, PH_DOWN };
typedef struct world {
    cell c[CELLS];
    jumper j[JUMPERS];
    hippo h[MAX_PLAYERS];
    input bot[MAX_PLAYERS];     /* the bot's hands between two looks (bot.c) */
    int players, t;
    int house, cols, rows;      /* the house's number from 0, its size */
    int phase, pt;              /* its phase, frames in it */
    int later, later_wait;      /* sparks still to come from the chimney */
    int call_wait;              /* frames before somebody else may come to a window */
    int washes, wash[WASH_MAX], wash_ok[WASH_MAX];      /* the washing between cell wash[k] and the next column's */
    int hydrant[2];             /* the hydrants' x, 0: none */
    int crack;                  /* frames the house has trembled (CRACK_T: it gives way), 0: it stands */
    int drank;                  /* somebody has been at a hydrant in this run (the hint) */
    int missed;                 /* 1: somebody landed on the street */
    int over_t;                 /* frames since the mistake (0: the run goes on) */
    int outs, catches;          /* everybody's */
    rs_rng rng;
    uint32_t seed;
    int ev[CELLS];              /* EV_* of the last step, at each cell */
    int events, ev_x;           /* EV_* of the last step elsewhere; where the last catch or miss was */
    int out_pts;                /* the points of the last fire put out */
} world;
enum { EV_FIRE = 1, EV_SMOKE = 2, EV_BIG = 4, EV_OUT = 8, EV_HISS = 16, EV_WAVE = 32, EV_JUMP = 64, EV_SAVED = 128,
       EV_CATCH = 256, EV_MISS = 512, EV_DRINK = 1024, EV_FULL = 2048, EV_DRY = 4096, EV_CLEAR = 8192, EV_WASH = 16384,
       EV_OVER = 65536, EV_HOUSE = 131072, EV_SPRAY = 262144, EV_FELL = 524288 };

void world_init(world *w, int players, uint32_t seed);
void world_house(world *w, int house);          /* starts at that house (tests, pictures) */
void world_step(world *w, const input in[MAX_PLAYERS]);
void house_size(int house, int *cols, int *rows);
void house_hydrants(int house, int players, int x[2]);
int  house_wash(uint32_t seed, int house, int at[WASH_MAX]);
int  cell_x(const world *w, int c);             /* a window's centre */
int  cell_y(int c);
int  cell_at(const world *w, int x, int y);     /* the cell under a point, -1: none */
int  cell_used(const world *w, int c);          /* the house has it */
int  fire_level(const cell *c);                 /* 0 none, 1 small, 2 middling, 3 big */
int  belly_size(const hippo *h);                /* 0 slim, 1, 2 round */
int  world_fires(const world *w);
int  hippo_wastes(const world *w, const hippo *h);      /* the cell where its jet lands though nothing burns there, -1 none */
int  world_trembles(const world *w);            /* so many windows burn that the house is about to give way */
int  hydrant_near(const world *w, int x);       /* the x of the nearest hydrant */

/* ---- bot.c: the test hook ----------------------------------------------------------------------------------------- */
#define BOT_LEVELS 3            /* 0: a first-time player, 1: a good one, 2: a very good one */
void bot_decide(world *w, int player, int level, input *in);

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_DEAD, ST_OVER };      /* no "get ready": the title is the only menu */
void draw_init(void);
void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch);
void draw_state(void);
void draw_state_loaded(void);       /* after a state saved on a screen of another size */
int  draw_rules_y(int y);           /* a stage line of this screen -> the rules' y (a phone's floors are taller) */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_SPRAY, SFX_OUT, SFX_FIRE, SFX_BIG, SFX_WHEE, SFX_BOING, SFX_PLOP, SFX_GLUG, SFX_WASH, SFX_DRY, SFX_HELP,
       SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
