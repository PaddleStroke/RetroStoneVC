/*
 * Moose Curling: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moosecurling/LICENSE.
 *
 * ice.c is the ice (stones, friction, curl, sweeping, knocks: the players, the preview and the rivals' plans all use the
 * same step), play.c the rules of an end and of a run (neither draws or plays a sound: deterministic, testable alone:
 * tests/test_rules.c), bot.c the rivals and the test hook's players; draw.c is the video, main.c the flow (the title with
 * the rival to meet and the players joining, play, game over), input, sound, save RAM, options and save states. The house
 * style kit is games/common (docs/art-direction.md).
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"
#include "house_touch.h"

#define MAX_PLAYERS 4                   /* the house kit's HU_MAX_PLAYERS */
#define SEC         60                  /* frames */
#define Q20         (1 << 20)           /* the ice's fixed point: positions in px, speeds in px a frame */
#define PX(v)       ((int)((v) >> 20))

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
/* the sheet, stage x and y (up is the way the stones go) */
#define LANE_L        70
#define LANE_R        250
#define TEE_X         160
#define TEE_Y         104       /* the middle of the house */
#define START_Y       488       /* where a stone leaves the hoof */
#define HOG_Y         290       /* a stone that stops before this line is taken away */
#define HOUSE_R       60        /* the rings: 60, 40, 20 px; the button 7 */
#define STONE_R       9
#define POST_R        11        /* the fisherman's hole */
#define OUT_Y         (TEE_Y - HOUSE_R - STONE_R - 1)   /* past the house: out */

/* the slide: a stone to the tee takes 4.5 seconds and drifts 50 px on its curl */
#define FRICTION      11047     /* Q20, px a frame a frame */
#define CURL          1440      /* sideways, all along the slide: a slow stone bends most */
#define SWEEP_FRICTION 70       /* per cent of them under the broom: further ... */
#define SWEEP_CURL    10        /* ... and straighter */
#define SNOW_FRICTION 230       /* on a snowdrift */
#define SWEEP_T       17        /* one stroke of the broom works this long: 3.5 strokes a second are a full sweep */
#define SWEEP_R       13        /* the broom clears the snow this far round it */
#define BOUNCE        94        /* per cent of a knock that goes over to the other stone */

/* the throw: held, the mark climbs the ice (where the stone would stop); let go, it goes. Past the house it races */
#define CHARGE_D0     170
#define CHARGE_D1     456       /* the back of the house */
#define CHARGE_D2     820       /* a take-out */
#define CHARGE_MIN    10        /* frames: let go before, no throw */
#define CHARGE_T1     86        /* frames from D0 to D1 */
#define CHARGE_T2     34        /* from D1 to D2; then down again */
#define WINDUP_T      20        /* frames between letting go and the stone leaving */
#define TX_MIN        82        /* the target */
#define TX_MAX        238
#define TY_MIN        48
#define TY_MAX        262

/* an end */
#define SIDE_STONES   5         /* at most, a side */
#define STONES        16
#define POSTS         1
#define SETTLE_T      26        /* frames between the last movement and the next throw */
#define ENTER_T       112       /* who comes (a press skips it) */
#define COUNT_T       34        /* frames a counted stone takes */
#define COUNT_END     84        /* then who won; a lost end is the end of the run */
#define WIN_PTS       10        /* the end won */
#define EXTRA_PTS     5         /* each more of your stones nearer than their best */
#define BULL_PTS      5         /* a counted stone on the button */
#define BULL_R        12        /* its centre this near to the middle */
#define MEDAL_SCORES  {20, 60, 100, 130}        /* bronze, silver, gold, pearl (DESIGN.md "Balance") */

#define PANEL_DELAY   8         /* the panel comes 78 frames after the lost end is told */
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */

#define ZOOM_H        600       /* a phone held upright: the lines asked for (rs_screen_zoom): the whole sheet */
#define WORLD_TOP     (-61)     /* ... from this line ... */
#define WORLD_BOTTOM  539       /* ... to this one */

/* ---- ice.c: the ice ------------------------------------------------------------------------------------------------ */
enum stone_state { SS_NONE, SS_REST, SS_MOVE, SS_OUT };
typedef struct stone {
    int32_t x, y, vx, vy;       /* Q20 */
    int32_t rot;                /* its turn, 1/4096 of a turn */
    int16_t state, side, spin;  /* spin: 1 curls to the right, -1 to the left, 0 once it was hit */
    int16_t t;                  /* frames since it was hit, or went out */
} stone;

#define SNOW_W 24               /* the snow, on the corners of an 8-px grid over the sheet */
#define SNOW_H 32
#define SNOW_X0 LANE_L          /* the first corner */
#define SNOW_Y0 184
typedef struct ice {
    stone s[STONES];
    int n;
    int32_t friction, curl, wind;       /* Q20; the wind pushes to the right (or the left) */
    int posts, post_x[POSTS], post_y[POSTS];
    int has_snow;
    uint8_t snow[SNOW_H][SNOW_W];
    int ev, ev_x, ev_y, ev_v;   /* EV_* of the last step; where, how hard (px a frame x 16) */
} ice;

int32_t isqrt64(uint64_t v);
int32_t ice_speed(const ice *k, int dist);      /* the speed (Q20) that slides dist px, not swept */
int  ice_step(ice *k, int swept);               /* one frame; swept: the stone under the broom, -1: none; 1: something moves */
void ice_throw(const ice *k, int tx, int ty, int spin, int dist, int wind, int32_t *vx, int32_t *vy);
                                                /* the throw of dist px whose curl passes over tx, ty (wind: it allows for it) */
int  ice_path(const ice *k, int32_t x, int32_t y, int32_t vx, int32_t vy, int spin, int32_t *ex, int32_t *ey,
              int16_t (*dots)[2], int max);     /* a stone alone, not swept: where it stops; the way, a dot every 14 px */
int  ice_snow_at(const ice *k, int x, int y);
int  ice_dist(const stone *s);                  /* from the middle of the house, 1/16 px */
int  ice_lying(const ice *k, int *side, int idx[STONES]);       /* the stones that count, nearest first; whose */

/* ---- play.c: the rules ------------------------------------------------------------------------------------------ */
enum phase { PH_ENTER, PH_AIM, PH_WINDUP, PH_SLIDE, PH_SETTLE, PH_COUNT, PH_OVER };
typedef struct plan {           /* what a computer player has in mind */
    int k, val;                 /* the idea being weighed, the best one's value */
    int tx, ty, spin, dist;     /* the best one */
    int hit, done, hold;        /* a take-out; it is decided; frames it holds the button */
} plan;

typedef struct world {
    ice k;
    int players, sides, ladder; /* ladder: one player against the rivals */
    int rung, from, total;      /* the rival, the one the run began with; the run's points */
    int end, ends, pts[MAX_PLAYERS];    /* friends: the end being played, their points */
    int order[STONES], turns, turn;     /* who throws, stone by stone */
    int phase, pt;              /* the phase, frames in it */
    int tx, ty, spin;           /* the target, the curl chosen */
    int charge, dist;           /* frames the button is held (0: not); the throw it gave */
    int cur, sweep, strokes;    /* the stone thrown; frames of sweeping left; strokes for it */
    int aim_t;
    int spins[MAX_PLAYERS];     /* the curl each side chose last */
    int count_n, count_i, count_side, count_idx[STONES], gain[STONES], won;     /* the counting of an end */
    int skip;                   /* the press that skipped a banner does not throw */
    plan ai;
    int t;
    rs_rng rng;
    int ev;
} world;
enum { EV_KNOCK = 1, EV_BANK = 2, EV_OUT = 4, EV_POST = 8, EV_STROKE = 16, EV_THROW = 32, EV_REST = 64, EV_FLIP = 128,
       EV_COUNT = 256, EV_BULL = 512, EV_WIN = 1024, EV_LOSE = 2048, EV_END = 4096, EV_TURN = 8192, EV_CHARGE = 16384 };

typedef struct input {
    int dx, dy;                 /* the pad: the target */
    int a;                      /* the button held: the throw */
    int flip, stroke;           /* the other curl; one stroke of the broom */
    int set, tx, ty;            /* the target put there (a finger, a computer player) */
} input;

typedef struct lake { const char *name; int friction, curl, snow, wind, posts, light; } lake;   /* per cent; drifts; ... */

void world_init(world *w, int players, int rung, uint32_t seed);
void world_step(world *w, const input *in);     /* the input of the side whose turn it is (world_side) */
int  world_side(const world *w);                /* whose turn it is */
int  world_left(const world *w, int side);      /* the stones it still has to throw, the one in hand too */
int  world_human(const world *w);               /* a player's turn, not the rival's */
int  world_beaten(const world *w);              /* rivals beaten in this run: none, no medal (its first points are a gift) */
const lake *world_lake(int rung);
int  charge_dist(int t);                        /* the throw after t frames */

/* ---- bot.c: the rivals, the test hook's players ------------------------------------------------------------------------ */
#define RIVALS 8                /* the ladder; after it the champion again, on any lake */
typedef struct skill {
    const char *name;
    int you, them;              /* the stones of an end */
    int err_d, err_x;           /* how far off its throws are, px: along the ice, across it */
    int brains;                 /* 0: always at the middle; 1: takes stones out; 2: guards too */
    int broom;                  /* it sweeps when the stone would stop this many px short (0: never) */
} skill;
extern const skill rivals[RIVALS];
#define BOT_LEVELS 3            /* 0: a first-time player, 1: a good one, 2: a very good one */
extern const skill bot_players[BOT_LEVELS];
void bot_decide(world *w, const skill *s, input *in);

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_OVER };    /* no "get ready": the title is the only menu */
enum { HINT_AIM = 1, HINT_THROW = 2, HINT_SWEEP = 4, HINT_FAST = 8 };
typedef struct view {
    int state, st_t, best, new_best, paused;
    int rung, reached;          /* the title: the rival chosen, the last one it offers */
    int touch, couch;           /* a finger plays; the friends share this phone */
    int hint;                   /* HINT_* still to be shown */
    int curl;                   /* the curl's button is there: not for the very first throw */
    int fast;                   /* the rival's stone runs faster */
    int rival;                  /* ... a finger would do that: its button is there */
    hu_button turn, push;       /* the touch buttons, the kit's: the curl, the throw */
    int stroke_t;               /* frames since the last stroke */
} view;
void draw_init(void);
void draw_frame(const world *w, const view *v);
void draw_events(const world *w);       /* after each step of the world: the puffs, the knocks, the audience */
int  draw_title_pick(int x, int y);     /* what a tap at stage x, y touches: -1, 1 the rival, 2..4 a place, 0 play */
int  draw_cam(void);                    /* world y - stage y */
void draw_state(void);
void draw_state_loaded(void);           /* after a state saved on a screen of another size */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_RUMBLE, SFX_BROOM, SFX_KNOCK, SFX_BANK, SFX_BELL, SFX_CLAP, SFX_MOOSE, SFX_TICK, SFX_WOOD, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
