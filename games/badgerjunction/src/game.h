/*
 * Badger Junction: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
 *
 * play.c is the game rules (no drawing, no sound: deterministic, testable alone: tests/test_rules.c), plan.c the solver that
 * lets no train in without a way for it, bot.c the test hook's players; draw.c is the video, yard.c the painted ground, main.c
 * the flow (title, play, game over), input, sound, save RAM, options and save states. The house style kit is games/common.
 *
 * Every place of the rules is in the yard's own coordinates: u along the tracks, from the tunnels to the sheds, v across them.
 * A wide screen shows u to the right and v down; a phone held upright shows the same yard turned: u down, v to the right.
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"

#define SEC          60                 /* frames */
#define Q8           256

/* ---- the yard, px --------------------------------------------------------------------------------------------------- */
#define GU           320
#define GV           192
#define LANES        4
#define LANE         48                 /* from a track to the next; track k lies at v = 24 + 48 k */
#define LANE_V(k)    (LANE / 2 + LANE * (k))
#define COLS         3                  /* three places where one can change over ... */
#define SWITCHES     5                  /* ... 0 and 1 between the outer pairs, 2 in the middle, 3 and 4 the outer pairs again */
#define MOUTH        40                 /* a train comes out of its tunnel here */
#define ZONE_FIRST   48                 /* the first crossing begins here, */
#define ZONE         64                 /* ... so long is each, */
#define PITCH        80                 /* ... and so far apart */
#define ZONE0(c)     (ZONE_FIRST + PITCH * (c))
#define ZONE1(c)     (ZONE0(c) + ZONE)
#define SHED         280                /* the sheds: home */

/* ---- tuning: every gameplay number is here --------------------------------------------------------------------------- */
#define CAR_LEN      26
#define CAR_GAP      28                 /* from a car's middle to the next one's */
#define CARS_MAX     4
#define KILL_U       20                 /* two cars touch: closer than this along and across (a car is 26 x 20) */
#define KILL_V       15
#define TRAINS       8
#define PACE_TRAINS  90                 /* the pace rises until so many trains have come, then only a little more: */
#define SPEED        {160, 256}         /* px a frame, Q8, of an ordinary train */
#define SPEED_MORE   3                  /* ... trains after PACE_TRAINS for each step more, */
#define SPEED_MAX    310                /* ... up to this */
#define NOTICE       {174, 88}          /* frames between a train's signal and its nose: 1.2 s and a phone's delay at the least */
#define EVERY        {225, 62}          /* frames from a signal to the next, at the least */
#define AT_ONCE      {4, 8, 20, 44}    /* the trains come before there may be 2, 3, 4, 5 at once */
#define CLEAR_U      190                /* a train beyond this no longer counts for the first ones: the next is announced */
#define GAP          {46, 26}           /* the solver: frames between two throws, */
#define WINDOW       {70, 24}           /* ... the time there is for each, at the least */
#define REACT        {80, 44}           /* ... and the first one for a new train so long after its signal */
#define PLAN_SOON    16                 /* ... none sooner than this at all */
#define PLAN_LATE    18                 /* ... each so long before the train is there (a phone's delay is in it) */
#define PLAN_ROOM    12                 /* ... px between two trains */
#define PLAN_NODES   320                /* ... its steps at most: one try a frame, so no frame is slow */
#define MIX_FROM     12                 /* from this train on one is sought that has to mind another, */
#define MIX_TRIES    10                 /* ... for so many frames */
#define EASY_1       3                  /* the first trains need one throw, */
#define EASY_2       8                  /* ... these two at the most */
#define FREIGHT_FROM 9                  /* the first freight train, slow; */
#define RAILCAR_FROM 17                 /* ... the first railcar, quick; */
#define LONG_FROM    28                 /* ... the first long one */
#define LOCK_EARLY   12                 /* a tap on a locked switch counts if it is free within so many frames */
#define HONEY_FROM   4                  /* honey on the track, from this train on: the longer way round */
#define HONEY_WAIT   420                /* frames between two pots */
#define HONEY_LIFE   900
#define HONEY_POINTS 3
#define PAD_REPEAT   {14, 8}            /* frames until the cursor goes on when the D-pad is held, then between two steps */
#define CRASH_T      84                 /* frames from the crash to the panel */
#define CRASH_STOP   8                  /* ... the first of them: everything stands still */
#define RETRY_LOCK   36                 /* frames the panel ignores the button (no accidental retry) */
#define BOT_START    20
#define MEDAL_SCORES {15, 40, 80, 150}  /* bronze, silver, gold, pearl (DESIGN.md "Balance") */

#define ZOOM_H       440                /* a phone held upright: the lines asked for (rs_screen_zoom) */

/* ---- play.c: the rules ------------------------------------------------------------------------------------------------- */
enum { TK_COACH, TK_FREIGHT, TK_RAILCAR, TK_LONG, TK_COUNT };
enum { TR_NONE, TR_ON, TR_HOME };       /* on its way, from its signal on; in its shed, the tail still outside */
typedef struct bj_train {
    uint8_t st, kind, to, cars;         /* to: the track it wants */
    uint8_t lane[COLS + 1];             /* its track before crossing c, lane[COLS] at the shed; known up to `at` */
    uint8_t at;                         /* the crossings it has entered */
    uint8_t seen, pad_;                 /* its nose is out */
    int16_t age;
    int32_t nose, v;                    /* Q8: straight on at one speed from its signal on; in the tunnel before MOUTH */
} bj_train;

typedef struct bj_throw { uint8_t sw, train; int16_t pad_; int32_t from, to, at; } bj_throw;    /* frames of w->frames */
#define PLAN_MAX 16
typedef struct bj_plan { int n, nodes, close; uint8_t way[COLS + 1]; bj_throw j[PLAN_MAX]; } bj_plan;       /* close: ways refused because two trains would meet; way: the new train's tracks */

typedef struct bj_honey { int16_t on, col, lane, t; } bj_honey;     /* on the straight track after crossing col */

enum { PH_PLAY, PH_CRASH };
enum { CR_NONE, CR_TRAINS, CR_SHED };
typedef struct bj_world {
    int phase, t;
    int score, sent, home;              /* trains announced, trains home */
    uint8_t sw[SWITCHES], lock[SWITCHES], late[SWITCHES];       /* crossed; a train is on it; frames a tap on a locked one still counts */
    uint8_t shook[SWITCHES], pad_;      /* frames since a tap on a locked one (255: long ago) */
    bj_train tr[TRAINS];
    int wait;                           /* frames until the next signal may come */
    int tries;                          /* trains refused since */
    bj_plan plan;                       /* a way home for all trains, as found with the last signal */
    bj_honey honey;
    int honey_wait;
    int cur, cur_row, cur_col, rep, held;       /* the D-pad's cursor */
    int taught;                         /* the player has thrown a switch that sent a train home-bound */
    int throws;
    int32_t last_throw;                 /* its frame */
    int crash, crash_a, crash_b, crash_u, crash_v;      /* CR_*, the two trains (a train and the wrong shed), where */
    int last_sw;                        /* the switch thrown last: the badger runs there */
    int pop, pop_t, pop_lane;           /* the last points, frames since */
    int events, ev_v, ev_sw;            /* EV_* of the last step */
    uint32_t frames;
    rs_rng rng;
} bj_world;
enum { EV_THROW = 1, EV_LOCKED = 2, EV_SIGNAL = 4, EV_OUT = 8, EV_HOME = 16, EV_HONEY = 32, EV_CRASH = 64, EV_WRONG = 128, EV_CURSOR = 256,
       EV_NEW = 512 };

typedef struct bj_input {
    int tap;                            /* bit s: a finger came down on switch s */
    int du, dv, a;                      /* the D-pad in the yard's sides, held; the button, pressed this frame */
} bj_input;

void bj_init(bj_world *w, uint32_t seed);
void bj_step(bj_world *w, const bj_input *in);
int  bj_pace(const bj_world *w, const int range[2]);    /* between range[0] and range[1], by the trains sent */
int  bj_switch_at(int col, int lane);                   /* -1: none, straight on */
int  bj_switch_col(int s);
int  bj_switch_lane(int s);                             /* the upper one of its two tracks */
int  bj_ease(int x);                                    /* the way across, 0 .. LANE, x px into a crossing */
int  bj_track_v(const bj_train *t, int u);              /* v of its track at u, as far as it is known; then its last track's */
int  bj_car_u(const bj_train *t, int car);              /* a car's middle */
int  bj_length(const bj_train *t);
int  bj_out(const bj_world *w, const bj_train *t, uint8_t lane[COLS + 1]);  /* its tracks if nobody touches a switch; returns the last */
int  bj_kind_speed(int kind, int speed);
int  bj_kind_cars(int kind);
int  bj_active(const bj_world *w);
int  bj_nearest_switch(int u, int v, int reach);        /* -1: none within reach px */
int  bj_medal(int score);                               /* 0 none .. 4 */

/* ---- plan.c: the solver --------------------------------------------------------------------------------------------------- */
typedef struct bj_care { int gap, window, react, late, most; } bj_care;     /* how kind a plan has to be; most: throws */
/* a way home for every train on its way, and for extra (NULL: none) from this frame on: 1, and the throws in p */
int  bj_solve(const bj_world *w, const bj_train *extra, const bj_care *care, bj_plan *p);

/* ---- look.c: what the picture foretells ------------------------------------------------------------------------------------- */
int  bj_meet(const bj_world *w, int ahead, int *u, int *v);     /* frames until two trains touch if nobody throws a switch, and where; 0: no */
int  bj_help(const bj_world *w, int *train);            /* the switch to point at for the foremost train on a wrong way; -1: none */

/* ---- bot.c: the test hook --------------------------------------------------------------------------------------------------- */
enum { BOT_FIRST, BOT_GOOD, BOT_SOLVER, BOT_RANDOM, BOT_NOTHING, BOT_LEVELS };
typedef struct bj_bot {
    int think, late, s, blind, next, redo;
    int seen[TRAINS];                                   /* the frame it has noticed each train */
    int pad;
    bj_plan plan;
    rs_rng rng;
} bj_bot;
void bj_bot_init(bj_bot *b, uint32_t seed, int pad);
void bj_bot_step(const bj_world *w, bj_bot *b, int level, bj_input *in);

/* ---- yard.c: the ground, the rails ------------------------------------------------------------------------------------------ */
int  bj_tall(void);                                     /* a phone held upright */
int  bj_sx(int u, int v);                               /* the yard's places on the stage */
int  bj_sy(int u, int v);
void bj_stage_to_yard(int x, int y, int *u, int *v);
void bj_yard_init(void);
void bj_yard_draw(const bj_world *w, int title);
void bj_yard_reset(void);
void bj_yard_state(void);

/* ---- draw.c ------------------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_OVER };
typedef struct bj_view { int state, st_t, best, new_best, paused, touch, hand; } bj_view;       /* hand: a newcomer's first runs */
void bj_draw_init(void);
void bj_draw_frame(const bj_world *w, const bj_view *v);
void bj_draw_state(void);
void bj_draw_state_loaded(void);

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------------------ */
enum { SFX_THROW, SFX_LOCKED, SFX_BELL, SFX_WHISTLE, SFX_HOME, SFX_HONEY, SFX_CRUNCH, SFX_WRONG, SFX_PUFF, SFX_HORN, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                             /* first slot of the house sounds (ha_init) */

#endif
