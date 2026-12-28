/*
 * Walrus Volley: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/walrusvolley/LICENSE.
 *
 * play.c is the game rules (no drawing, no sound: deterministic, testable alone: tests/test_rules.c), bot.c the computer's
 * walruses (the eight rivals, the test hook's players); draw.c is the video, main.c the flow (the title with the players
 * joining, play, game over), input, sound, save RAM, options and save states. The house style kit is games/common.
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"
#include "house_touch.h"

#define MAX_PLAYERS 4                   /* the house kit's HU_MAX_PLAYERS: 4 pads */
#define SEC         60                  /* frames */
#define Q16         65536               /* positions and speeds: px, px per frame */
#define PX(v)       ((int)((v) / Q16))
#define QF(v)       ((int32_t)((v) * 65536.0 + 0.5))    /* constants only */

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
/* the court, stage px: inside a phone's columns */
#define COURT_L     32
#define COURT_R     288
#define NET_X       160
#define NET_TOP     152
#define NET_HW      3                   /* the net's half width */
#define GROUND_Y    208                 /* the feet, and where the ball touches the sand */
#define BALL_R      9
#define BODY_R      18                  /* a walrus is a circle, its centre BODY_CY above its feet */
#define BODY_CY     19
#define REACH       29                  /* the ball is hit this close to it: a little more than BALL_R + BODY_R (kind) */

#define WALK_V      QF(2.2)
#define WALK_ACC    QF(0.45)
#define AIR_ACC     QF(0.22)
#define JUMP_V      QF(4.4)             /* 58 px high in 27 frames ... */
#define JUMP_CUT    QF(1.8)             /* ... or a hop, when the button is let go early */
#define JUMP_G      QF(0.165)
#define JUMP_BUFFER 8                   /* a jump pressed this many frames before landing counts */
#define AIR_MIN     14                  /* px off the sand: from here the belly smashes instead of bumping */

#define BALL_G      QF(0.12)
#define BUMP_APEX   66                  /* a bumped ball always rises up to this line (stage y): never off the screen */
#define BUMP_LOW    20                  /* ... this much less when the belly's edge hits it */
#define BUMP_VX     QF(2.2)             /* hit with the belly's very edge: this fast; the middle: straight up */
#define BUMP_CARRY  3                   /* + 3/8 of the walrus's own speed */
#define SMASH_VX    QF(4.4)
#define SMASH_SHORT 36                  /* a smash aims this far behind the net with the belly's edge ... */
#define SMASH_DEEP  112                 /* ... and this far with its middle */
#define OVER_MIN    26                  /* the third touch always lands at least this far behind the net */
#define TOUCHES     3
#define TOUCH_WAIT  7                   /* frames between two touches of a side */
/* the pace: the whole flight runs faster (the same curves), 256 = 1. A rung's own, and more with every crossing */
#define PACE_RUNG   {214, 248, 260, 272, 284, 296, 308, 320, 290}
#define PACE_VERSUS 272
#define PACE_STEP   14
#define PACE_LONG   6                   /* ... and twice that from this many on */
#define PACE_MORE   300

#define WIN_POINTS  3                   /* a match: the first to this many (the house's match, as in Seal Shove) */
#define POINT_PTS   10                  /* the run's score: a point won; each ball sent over the net is 1 */
#define RIVALS      8                   /* the ladder; rung RIVALS: the endless rally against the King */
#define ENTER_T     110                 /* the next rival waddles in */
#define ENTER_FAST  40                  /* a match between friends */
#define SERVE_T     48                  /* the gull brings the ball */
#define SERVE_Y     52
#define SERVE_DX    14                  /* it lets go this far in front of the walrus's place */
#define POINT_T     62
#define MATCH_T     120                 /* the winner's dance */
#define STOP_SMASH  4                   /* frames the world holds its breath */

#define PANEL_DELAY 40                  /* frames between the match lost (POINT_T after the ball) and the panel */
#define RETRY_LOCK  36                  /* frames the panel ignores the button (no accidental retry) */
#define BOT_START   20                  /* frames on the title before the bot starts the run */
#define MEDAL_SCORES {70, 160, 280, 400}        /* bronze, silver, gold, pearl (DESIGN.md "The balance") */

#define ZOOM_H      600                 /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md) */

/* ---- play.c: the rules ------------------------------------------------------------------------------------------ */
enum walrus_mood { MOOD_PLAY, MOOD_CHEER, MOOD_SAD };
typedef struct brain {                  /* bot.c: what a computer's walrus has in mind */
    int flight, wait;                   /* the flight it thinks about, frames until it has understood it */
    int mode, tx, jump_in, hold;        /* AI_*, where it runs (px), frames until it jumps (-1: no), it holds the jump */
} brain;
typedef struct walrus {
    int side;                           /* 0 left, 1 right */
    int rival;                          /* -1: a player (or its test bot), else the rival it is (its face, its strength) */
    int32_t x, y, vx, vy;               /* Q16: its feet, stage px */
    int air, buffer, held;              /* off the sand; the jump pressed lately; the button is down */
    int walk_t, hit_t, land_t, air_t;   /* frames: walking; since its last touch, landing (large: long ago); in the air */
    int smash;                          /* its last touch was a smash */
    int mood, legs;                     /* legs: its speed, 256 = 1 */
    int power;                          /* its smash's speed, 256 = 1 */
    brain ai;
} walrus;

typedef struct ball {
    int32_t x, y, vx, vy;               /* Q16: its centre */
    int32_t spin;                       /* its turn, Q16 frames of the drawing */
} ball;

enum phase { PH_ENTER, PH_SERVE, PH_RALLY, PH_POINT, PH_MATCH, PH_OVER };
typedef struct world {
    walrus h[MAX_PLAYERS];
    ball b;
    int players, n;                     /* pads, walruses on the court (P1 and P3 left, P2 and P4 right) */
    int ladder, rung, from;             /* one player: the rival it meets, 0 .. RIVALS; the one the run began with */
    int phase, t, pt;                   /* frames since the start, in the phase */
    int score[2], won;                  /* the match's points; the side that won the last point (or the match) */
    int total;                          /* the run's score */
    int serve, serve_x;                 /* the side that gets the ball, where the gull lets go */
    int touch_side, touches, touch_wait;        /* who touched it last, how often */
    int rally, best_rally;              /* the net crossed, in this rally, at best */
    int flight, land_x, land_t;         /* counts the ball's new flights; where it comes down, in how many frames */
    int smash_t;                        /* frames since the last smash (its streak), large: none in the air */
    int stop;                           /* frames the world stands still */
    rs_rng rng;
    int ev, ev_x;                       /* EV_* of the last step, where */
} world;
enum { EV_BUMP = 1, EV_SMASH = 2, EV_NET = 4, EV_WALL = 8, EV_SAND = 16, EV_POINT = 32, EV_JUMP = 64, EV_LAND = 128,
       EV_DROP = 256, EV_CROSS = 512, EV_MATCH = 1024, EV_ENTER = 2048, EV_OVER = 4096, EV_LOST = 8192, EV_GULL = 16384 };

typedef struct input { int dx, jump; } input;           /* -1, 0, 1; the button held */

void world_init(world *w, int players, int rung, uint32_t seed);
void world_step(world *w, const input in[MAX_PLAYERS]);
int  world_pace(const world *w);
int  world_beaten(const world *w);      /* rivals beaten in this run: none, no medal (its first points are a gift) */
int  walrus_home(const world *w, int p);                /* its place on the court, px */
/* the ball's way from here: where it falls through line y (its centre), in how many frames; 0: it lands before */
int  ball_falls(const world *w, int y, int *x, int *t);
int  ball_side(const world *w, int x);

/* ---- bot.c --------------------------------------------------------------------------------------------------------- */
typedef struct skill {
    const char *name;
    int legs, power;                    /* 256 = a player's */
    int react, err;                     /* frames until it moves; how far it misjudges the ball, px */
    int smash, first, set, aim, block;  /* per cent: jumps at a ball it can smash (at once, on the first touch), sets the
                                           ball up for itself, plays where the other one is not, jumps against a smash */
} skill;
extern const skill rivals[RIVALS];
#define BOT_LEVELS 3                    /* 0: a first-time player, 1: a good one, 2: a very good one */
extern const skill bot_players[BOT_LEVELS];
void bot_decide(world *w, int p, const skill *k, input *in);

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_OVER };    /* no "get ready": the title is the only menu */
typedef struct pads { int on, n; hu_button b[6]; int jump[6], flip[6]; } pads;         /* the touch buttons: the kit's (main.c) */
typedef struct view {                   /* what main.c shows besides the world */
    int state, st_t, best, new_best, paused;
    int rung, reached;                  /* the title's rival, the last one it may choose */
    int touch, couch;                   /* player 1 plays with a finger; player 2 on the same phone */
    int hint;                           /* what the first seconds show: bit 0 how to run, bit 1 how to jump */
    pads pad;
} view;
void draw_init(void);
void draw_frame(const world *w, const view *v);
void draw_state(void);
void draw_state_loaded(void);           /* after a state saved on a screen of another size */
int  draw_title_pick(int x, int y);     /* a tap on the title, stage px: -1 / 1 the rival's arrows, 2 the friend's place, 0 */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_BUMP, SFX_SMASH, SFX_NET, SFX_ICE, SFX_SAND, SFX_JUMP, SFX_CLAP, SFX_GULL, SFX_WHISTLE, SFX_AWW, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
