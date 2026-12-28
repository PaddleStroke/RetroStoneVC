/*
 * Ibex Ski Jump: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/ibexjump/LICENSE.
 *
 * play.c is the game rules (no drawing, no sound: deterministic, testable alone: tests/test_rules.c), bot.c the test
 * hook's players; draw.c is the video, main.c the flow (the title with players joining, play, game over), input, sound,
 * save RAM, options and save states. The house style kit is games/common (docs/art-direction.md).
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"

#define MAX_PLAYERS 4                   /* in turn, on the same hills */
#define SEC         60                  /* frames */
#define Q8_ONE      256
#define Q12_ONE     4096

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
/* The world is seen from the side: x to the right, y down, in px, Q12 where things move. 4.1 px across are one metre of
 * the jump (measured along a slope of 35 degrees, 5 px to the metre). The lean is the ibex's angle in degrees (Q8):
 * 0 upright, 90 flat on its skis, more: nose down. */
#define HILLS         6
#define METRES(px)    ((px) * 10 / 41)
#define PX_OF(m)      ((m) * 41 / 10)
#define GRAVITY       140       /* px/frame^2, Q12 */
#define LIFT_K        12        /* lift and drag for each px/frame of air speed squared, at a coefficient of 1 (Q12) */
#define DRAG_K        12
#define RUN_G         260       /* the in-run: what the slope gives, */
#define RUN_DRAG      9         /* ... and the snow and the air take, per 4096 of the speed squared */

#define BEAT          30        /* frames between the three flags of the in-run; the lip is the fourth beat */
#define TK_EARLY      24        /* a press earlier than this is no jump */
#define TK_LATE       10        /* ... and this many frames past the lip it still is one (a frame counts twice) */
#define TK_FULL       3         /* a press this near to the lip is a perfect one: a phone's delay and a hand's */
#define TK_EXACT      1         /* ... and this near for a jump without a fault */
#define TK_JUMP       3000      /* px/frame upwards, Q12, for a perfect one */

#define LEAN_BEST     68        /* the sweet spot: the air carries */
#define LEAN_BAND     12        /* ... this far on both sides of it */
#define LEAN_START    14
#define LEAN_CRASH    90        /* touching the snow further forward than this: head over heels */
#define LEAN_MAX      116
#define HOLD_V        300       /* the lean's speed while the button is held, Q8 degrees a frame */
#define FREE_V        250       /* ... let go (backwards), */
#define FREE_ACC      16         /* ... and faster and faster */
#define LEAN_LAG      7         /* frames it takes to turn round */
#define GROOVE        10        /* the easy hills pull the lean to the sweet spot (smaller: harder) */

#define FLARE_H       36        /* this near to the snow, letting go is the landing, not a somersault */
#define FLARE_LEAN    22
#define TELE_MIN      7         /* a telemark: let go this many frames before the snow ... */
#define TELE_MAX      21        /* ... to this many */
#define FLIP_LEAN     5         /* leaning back past this: over it goes */
#define FLIP_T        32        /* frames of a somersault */
#define FLIP_OUT      54        /* the lean it comes out of it with */

#define PTS_TAKEOFF   5
#define PTS_AIR       5
#define PTS_TELE      10
#define PTS_CLEAN     5
#define PTS_FLIP      25        /* the first one; the second 50, the third 75 */
#define PTS_CUP       50        /* the giant's champion beaten */
#define PTS_PERFECT   20        /* the push within a frame, the lean and the telemark without a fault */

/* one player: a match against a rival on each hill, and the first lost one is the end of the tour */
#define LOST_T        96        /* frames from the landing that lost it to the results: the ibex has sat down short of the flag */
#define PAN_T         60        /* the look at the hill, from the flag up to the gate */
#define GATE_MAX      (9 * SEC) /* the starter loses patience */
#define SLIDE_T       84        /* down to the outrun, and the applause */
#define SHOW_T        40
#define FADE_T        14

#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {800, 2000, 4000, 7000}    /* bronze, silver, gold, pearl (DESIGN.md "Balance") */

#define ZOOM_H        500       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md) */

/* ---- play.c: the hills ---------------------------------------------------------------------------------------------- */
#define HILL_W        2816      /* px the longest one takes, with its outrun */
#define HILL_UP       320       /* px of mountain above and behind the gate */
typedef struct hill_def {
    int run;                    /* px of the in-run */
    int k;                      /* metres: where the slope begins to flatten */
    int par;                    /* metres: what a good jump makes there (the rivals' marks) */
    int slope;                  /* the landing slope, Q12 */
    int groove;                 /* 0..256: how much the hill helps to hold the lean */
    int wind, bias;             /* the wind's swing and its middle, Q12 px a frame (+: a head wind) */
    int gust;                   /* how it shakes the lean, Q8 degrees a frame */
    int up_at, up_w, up;        /* rising air: from .. metres on, for .. metres, how strong (Q12) */
    int gap_at, gap_w;          /* a gorge: from .. metres on, .. metres wide */
} hill_def;
extern const hill_def hill_defs[HILLS];
typedef struct hill {
    int id;                     /* the hill in the tables, + 1 (0: none yet) */
    int lip;                    /* world x of its lip; the gate is at x 0 */
    int run_t;                  /* frames from the gate to the lip */
    int mark_x[3];              /* the three flags, a beat apart */
    int gap0, gap1;             /* the gorge, world x (0, 0: none) */
    int lip_y;
    int32_t y[HILL_W];          /* the snow's height at x - HILL_UP, Q8 */
} hill;
const hill *hill_get(int id);   /* the tables of a hill (built when another one is asked for) */
int  hill_y(const hill *h, int x);      /* the snow's height at world x, px */
int  hill_slope(const hill *h, int x);  /* Q8 */

/* ---- play.c: the rules ------------------------------------------------------------------------------------------ */
enum phase { PH_PAN, PH_GATE, PH_RUN, PH_AIR, PH_SLIDE, PH_DOWN, PH_SHOW, PH_FADE };
enum landing { LD_NONE, LD_BELLY, LD_CLEAN, LD_TELE, LD_CRASH, LD_GAP };

typedef struct ibex {
    int32_t x, y, vx, vy;       /* Q12 */
    int32_t lean, lean_v;       /* Q8 degrees */
    int held, hold_t, free_t;   /* the button now, frames since it went down, or up */
    int jumped;                 /* it pushed off: its points + 1 (0: not yet) */
    int exact;                  /* ... right on the beat */
    int flip;                   /* > 0: in a somersault, frames */
    int flips, flare;           /* somersaults done; frames of the landing pose */
    int air_t, good_t;          /* frames flown, frames of them in the sweet spot */
    int turn;                   /* the picture: the angle on the slope, degrees Q8 */
} ibex;

typedef struct player {
    int score;
    int metres[HILLS];          /* the best on each hill in this run */
    int jumps, teles, flips, perfects;
} player;

typedef struct world {
    player p[MAX_PLAYERS];
    ibex j;
    int players, who;           /* whose turn it is */
    int t, phase, ph_t;         /* frames of the run, of the phase */
    int stage, hill;            /* hills jumped so far (one player: the tour goes round and round); stage % HILLS */
    int mark;                   /* metres to beat (the rival's; with friends: the best of this hill so far, 0: none) */
    int record[HILLS];          /* the longest jumps ever, when the run started (the golden flags) */
    int land, metres;           /* the last jump: how it ended, how far */
    int pts_take, pts_air, pts_land, pts_flip;
    int beat, rec, perfect;     /* ... past the mark, past the record, without a fault */
    int over_t;                 /* frames since the end of the tour (0: it goes on) */
    int32_t wind, lift;         /* now, Q12: + a head wind; rising air at the ibex */
    int32_t shake;              /* the wind's push on the lean, Q8 */
    int ph1, ph2, ph3;          /* the wind's phases */
    rs_rng rng;
    uint32_t seed;
    int events;                 /* EV_* of the last step */
} world;
enum { EV_GO = 1, EV_BEAT1 = 2, EV_BEAT2 = 4, EV_BEAT3 = 8, EV_JUMP = 16, EV_AIR = 32, EV_FLIP = 64, EV_FLIPPED = 128,
       EV_LAND = 256, EV_CRASH = 512, EV_WON = 1024, EV_LOST = 2048, EV_RECORD = 4096, EV_PERFECT = 8192, EV_HILL = 16384,
       EV_CUP = 32768, EV_OVER = 65536, EV_FLARE = 1 << 17, EV_MARK = 1 << 18,
       EV_EARLY = 1 << 19 };

void world_init(world *w, int players, uint32_t seed, const uint16_t record[HILLS]);
void world_start(world *w, int stage);              /* a run from this hill on (tests, screenshots) */
void world_step(world *w, int held);                /* the button of the player whose turn it is */
int  world_level(const world *w);                   /* rounds of the six hills done */
int  world_height(const world *w);                  /* px from the skis down to the snow */
int  world_dist(const world *w);                    /* metres from the lip */
int32_t isin(int deg_q8);                           /* Q12 */
int32_t icos(int deg_q8);

/* ---- bot.c: the test hook ----------------------------------------------------------------------------------------- */
#define BOT_LEVELS 3            /* 0: a first-time player, 1: a good one, 2: a very good one */
int bot_decide(const world *w, int level);          /* the button */

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_OVER };                /* no "get ready": the title is the only menu */
void draw_init(void);
void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch, int couch);
int  draw_title_pick(int x, int y);                 /* a finger on the title: the player's place it touched, 1..4; 0: none */
void draw_state(void);
void draw_state_loaded(void);                       /* after a state saved on a screen of another size */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_WIND, SFX_SING, SFX_FLAG, SFX_JUMP, SFX_FLIP, SFX_TADA, SFX_LAND, SFX_CRASH, SFX_CHEER, SFX_AWW, SFX_BELL, SFX_GATE,
       SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
