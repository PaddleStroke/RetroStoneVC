/*
 * Hermit Swap: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hermitswap/LICENSE.
 *
 * play.c is the game rules (the beach, the crab, the tide: no drawing, no sound; deterministic, testable alone:
 * tests/test_rules.c), bot.c the test hook's player; draw.c is the video, main.c the flow (title, play, game over), input,
 * sound, save RAM, options and save states. The house style kit is games/common (docs/art-direction.md).
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"

#define SEC         60                  /* frames */
#define Q8_ONE      256

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
/* Lengths are px, speeds Q8 px a frame, y grows downwards. The four ways to move, in the order of enum shell:
 *                      no shell  wheel  cork  bell */
#define T_RUN         {    500,    400,   420,  270}    /* on the sand (the wheel: what it settles at) */
#define T_WET         {    270,    250,   560,  260}    /* in a pool (the cork on it, the wheel and the bell under it) */
#define T_JUMP        {   1580,   1360,  1280, 1120}    /* the jump's first speed */
#define T_GRAV        {     80,     80,    64,  110}
#define T_TALL        {     14,     20,    20,   20}    /* px, for what flies into it */
#define T_FLOAT       {      9,      0,    14,    0}    /* how hard the water lifts it (0: it sinks) */
#define CUT_GRAV      120       /* more gravity while it rises with the button up: a tap is a small jump */
#define GLIDE_V       190       /* the cork's fall with the button held */
#define FALL_V        1500
#define BELL_FALL_V   2000
#define COYOTE        6         /* frames: a jump just after an edge ... */
#define BUFFER        8         /* ... and just before a landing still counts */
#define RUN_ACC       22
#define WHEEL_SLOPE   2         /* px of slope per tile x this: what a frame downhill gives a wheel */
#define WHEEL_DRAG    96        /* ... and how slowly it forgets */
#define WHEEL_MIN     230
#define WHEEL_MAX     800
#define SMASH_V       560       /* a wheel this fast goes through a wall */
#define CLIMB_V       190       /* everybody climbs what stops them */
#define WALL_JUMP     1000      /* the button on a wall: a leap up it */
#define SWAP_WAIT     12        /* frames between two swaps */
#define DONG_R        46        /* the bell's stroke: its reach, + the speed of its fall / DONG_DIV */
#define DONG_DIV      50
#define SAFE_T        90        /* frames after a hit when nothing hurts */
#define HALF_W        8         /* half the crab's width */

#define TIDE_MAX      440       /* px: never further behind than that */
#define TIDE_BACK     160       /* a wave that takes a shell draws back that far */
#define TIDE_THROW    900
/* the tide's speed: seconds, Q8 px a frame (play.c interpolates; the last one stays) */
#define TIDE_TABLE    {{0, 180}, {25, 270}, {60, 345}, {100, 400}, {160, 445}, {240, 490}, {420, 580}}

#define METRE         64        /* px of beach for a point */
#define PEARL_BARE    2         /* a pearl for a crab without a shell; 1 with one, */
#define PEARL_FIT     3         /* ... but this with the shell the place is made for: the cork at a pool, the wheel in the dunes */
#define SMASH_PTS     4         /* a wall, a gull, a jellyfish or an urchin the bell or the wheel goes through */

#define LEAD          1300       /* px of beach laid out ahead of the crab (more than any screen shows) */
#define BASE_Y        184       /* the sand's line, stage y */
#define WATER_Y       191       /* a pool's surface */
#define POOL_H        (-44)     /* its bottom, px over the sand's line */
#define CRAB_X        96        /* the crab's place on the stage */

#define GULL_V        300       /* a gull's speed, towards the crab */
#define GULL_SEES     250       /* px: it takes off when the crab is that near */

#define END_WAIT      80        /* frames between the end and the panel */
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {200, 320, 550, 900}       /* bronze, silver, gold, pearl (DESIGN.md "The balance") */
#define HURRY_T       (50 * SEC)        /* the music hurries from here */

#define ZOOM_H        520       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md) */

/* ---- play.c: the rules ------------------------------------------------------------------------------------------ */
enum shell { SH_NONE, SH_WHEEL, SH_CORK, SH_BELL, SHELLS };
enum section_kind { SE_START, SE_URCHINS, SE_POOL, SE_DUNES, SE_WALLS, SE_GULLS, SE_PLANKS, SECTIONS };
enum thing_kind { TH_NONE, TH_SHELL, TH_URCHIN, TH_WALL, TH_PLANK, TH_GULL, TH_JELLY };

typedef struct thing {
    int kind, id;
    int x, y;                   /* its left end (a wall, a boardwalk) or its middle; the ground (or the height) it is at */
    int w, h;
    int v;                      /* a shell's kind; a gull: 1 a high one */
    int t;                      /* a gull: frames in the air */
    int dead;                   /* frames since it was taken or smashed (0: it is there) */
} thing;
#define THINGS 64
typedef struct pearl { int x, y, got; } pearl;          /* got: frames since (0: there; x -1: none) */
#define PEARLS 128
typedef struct section { int kind, x0, x1; } section;
#define SECS 8

typedef struct crab {
    int32_t x, y, vx, vy;       /* Q8; y: its feet */
    int worn, claw;             /* enum shell: on its back; held up in its claw */
    int air;                    /* frames since it left the ground, 0: on it */
    int jumped;                 /* that was a jump */
    int buffer;                 /* frames a press still counts */
    int held;                   /* the jump's button is down */
    int glide, climb, wet;      /* the cork's fall; on a wall; in the water */
    int safe;                   /* frames left when nothing hurts */
    int swap_t, hit_t, land_t, dong_t;  /* frames since (large: long ago) */
    int lost;                   /* the shell it lost at hit_t */
    int hit_x, hit_y;           /* what did it was there, px (hit_y 0: the tide) */
    int roll;                   /* Q8 px rolled, or walked: the picture */
} crab;

typedef struct pop { int n, x, y, t; } pop;     /* "+n" at a place of the beach, frames since (t large: over) */
#define POPS 6
#define COLS 512                /* columns of 8 px, a ring: the beach behind and ahead */

typedef struct world {
    crab c;
    int t, over_t;              /* over_t: frames since the end (0: it runs) */
    int washed;                 /* the tide took it (else: a hit) */
    int32_t tide;               /* Q8: where the tide's front is */
    int score, bonus, pearls, smashed, swaps, broken;
    int run_p;                  /* pearls in a row (the note) */
    int run_t;
    thing th[THINGS];
    int nth;                    /* the next slot, and id */
    pearl pe[PEARLS];
    int npe;
    section se[SECS];
    int nse;
    pop pops[POPS];
    int8_t h[COLS];             /* the sand's height at a column's left end, px over BASE_Y */
    uint8_t water[COLS];
    int gen_c, gen_h;           /* the next column to lay out */
    int bag[SECTIONS], nbag, next_kind, last_kind;
    rs_rng rng;
    uint32_t seed;
    int events;                 /* EV_* of the last step */
    int ev_x;                   /* the px of the last one that has a place */
} world;
enum { EV_JUMP = 1, EV_SWAP = 2, EV_PICK = 4, EV_PEARL = 8, EV_SMASH = 16, EV_BREAK = 32, EV_DONG = 64, EV_SPLASH = 128,
       EV_OVER = 256, EV_GULL = 512, EV_CLIMB = 1024, EV_TIDE = 2048, EV_LAND = 4096 };

typedef struct input { int jump, swap; } input;         /* the two buttons, held or not */

void world_init(world *w, uint32_t seed);
void world_step(world *w, input in);
int  sand_y(const world *w, int x);             /* the sand's stage y at x (px) */
int  is_water(const world *w, int x);
int  thing_x(const thing *t);                   /* where it is now (a gull flies) */
const section *world_section(const world *w, int ahead);    /* the one the crab is in or comes to, or the next; NULL */
int  pearl_worth(const world *w, int x);        /* points for a pearl at x, with the shell the crab wears now */
int  tide_gap(const world *w);                  /* px between the tide and the crab */
int  tide_speed(const world *w);                /* Q8 px a frame, now */

/* ---- bot.c: the test hook ----------------------------------------------------------------------------------------- */
#define BOT_LEVELS 4            /* 0: a first-time player, 1: a good one, 2: a very good one; 3: no mistakes (the tests) */
typedef struct botmind {
    int hold;                   /* frames it keeps the button down */
    int swap_in;                /* frames until its thumb gets to the swap (0: no plan) */
    int skip;                   /* the last thing it dealt with */
    int shift;                  /* the tests: every jump that many frames late */
    int taste;                  /* ... 1: it never wears a bell; 2: only for walls */
} botmind;
input bot_decide(const world *w, botmind *m, int level);

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_DEAD, ST_OVER };      /* no "get ready": the title is the only menu */
void draw_init(void);
void draw_frame(const world *w, int state, int st_t, int best, int new_best, int flag, int paused, int touch);
void draw_state(void);
void draw_state_loaded(void);       /* after a state saved on a screen of another size */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_HOP, SFX_BOING, SFX_POP, SFX_DONG, SFX_SWAP, SFX_PICK, SFX_PEARL, SFX_SMASH, SFX_CRACK, SFX_SPLASH, SFX_GULL, SFX_SURF,
       SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
