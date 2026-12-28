/*
 * Stork Softly: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/storkexpress/LICENSE.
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
#define Q8          256

/* ---- tuning: every gameplay number is here (y down, stage pixels; Q8: 1/256 px) ----------------------------------- */
#define GROUND_Y      208       /* the ground, stage y */
#define STORK_X       80        /* the beak (it holds the rope) on the screen, at the height LEAD_Y */
#define P_OFFSET_X    26        /* px between two players: P1 in front */
#define LEAD_Y        100       /* lower, the stork is further ahead (a dive runs, a climb brakes) ... */
#define LEAD_K        88        /* ... by this much, Q8 of the height: that is what makes the bundle swing */
#define VY_UP         400       /* the fastest climb and dive, Q8 px/frame (how fast they come, a baby each: play.c hero_step) */
#define VY_DOWN       384
#define TOP_Y         24        /* the beak never goes higher */

#define SPEED_0       300       /* the scroll at the start, Q8 px/frame ... */
#define SPEED_MAX     520
#define SPEED_PER     135       /* ... one more every so many px */

#define ROPE          40        /* px from the beak to the bundle's middle */
#define BUNDLE_R      8         /* the bundle's half height */
#define HANG          (ROPE + BUNDLE_R)
#define HIT_R         6         /* the bundle's radius for the knocks (kinder than the picture) */
#define SWING_G       48        /* the bundle's gravity, Q8 px/frame^2: a swing back and forth in about 1.5 s */
#define SWING_DAMP    118       /* 1/118 of the swing's speed lost each frame */
#define SWING_MAX     78000     /* Q16 rad */

#define WIND_EDGE     90        /* px: a wind comes and goes this softly (a sudden one would only be a slap) */

#define NEST_W        22        /* half width: the bundle's middle this close lands in the nest */
#define NEST_CENTRE   7         /* ... this close: right in the middle, +1 */
#define NEST_SLOP     9         /* a bundle this much under the rim still tumbles in */
#define NEST_REACH    10        /* px over the rim: past the middle a bundle this near still hops in (never a star) */
#define SOFT_VY       290       /* set down slower than this (Q8 px/frame): softly, +1 */
#define STARS         3         /* perfect deliveries (both) in a row, no nest missed, for a bravo: BRAVO points */
#define BRAVO         5
#define GRACE_T       380       /* in these first frames, until the first nest is behind, the stork catches itself ... */
#define GRACE_Y       126       /* ... when it sinks under this height: no crash yet */
#define GRACE_VY      100       /* ... and climbs no faster than this by itself, Q8 px/frame */
#define CLIMB_HELD    18        /* the button held this long in one go: the player knows that holding climbs. Until then (it taps, or
                                 * nothing) the stork goes on catching itself, a little lower: over the grass, under the rims ... */
#define GRACE_LONG    900       /* ... until the third nest is behind, before the first obstacle */
#define GRACE_LOW     140
#define GROUND_SLOP   4         /* px the bundle may brush through the grass */
#define STOP_T        8         /* the hit-stop, one player */
#define NEXT_WAIT     26        /* frames between a delivery and the next bundle out of the satchel ... */
#define NEXT_T        24        /* ... and until its rope is out */

#define LAND_LEN      2400      /* px of each land: the village, the woods, the harbour, the town, and again */
#define LANDS         4
#define LEG_0         392       /* the first nest's x, from the stork */
#define LEG_LEN       344       /* from nest to nest: 344 px, 2 less each time, 272 at least */
#define LEG_MIN       272

#define REST_T        40        /* frames between the last stork come to rest and the panel */
#define BRAKE_T       30        /* the scroll stops in this many */
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {10, 40, 100, 200}       /* bronze, silver, gold, pearl (DESIGN.md "The balance") */

#define ZOOM_H        540       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md "Screen") */

/* ---- play.c: the rules ------------------------------------------------------------------------------------------ */
enum { LAND_VILLAGE, LAND_WOODS, LAND_HARBOUR, LAND_TOWN };
enum { KIND_BUNNY, KIND_CHICK, KIND_ELEPHANT, KINDS };         /* the middle one; light: the wind plays with it; heavy: +1 */

/* the obstacles standing on the ground, tile pictures of the front layer (tools/make_art.py draws them this size) */
enum { PR_BUSH, PR_COTTAGE, PR_TREE, PR_MILL, PR_STUMP, PR_PINE_S, PR_PINE_M, PR_PINE_L,
       PR_CRATES, PR_HUT, PR_SAIL, PR_LIGHT, PR_KIOSK, PR_YARD, PR_HOUSE, PR_CLOCK, PROPS };
typedef struct prop_box { int8_t x0, x1; uint8_t h; } prop_box;         /* px from the picture's left edge; its height */
typedef struct prop_def { uint8_t w, h; prop_box box[3]; } prop_def;    /* w, h in tiles; the boxes that knock */
extern const prop_def prop_defs[PROPS];

typedef struct prop { int32_t x; int type; } prop;                      /* the left edge, world px, a multiple of 8 */
typedef struct nest {
    int32_t x;                  /* its middle, world px (a multiple of 8) */
    int y, land, bob;           /* the rim's stage y; bob: a boat's, px */
    int kind;                   /* who comes after it: the bundle taken out of the satchel once this one is done */
    int got[MAX_PLAYERS];       /* 0 waiting, > 0 the points, -1 missed or bumped */
    int got_t[MAX_PLAYERS];     /* frames since */
} nest;
enum { AIR_CLOUD, AIR_CROW };
typedef struct air { int32_t x; int y, kind; } air;                     /* its middle, Q8 world px; stage y */
enum { WIND_BACK, WIND_AHEAD, WIND_UP };
typedef struct wind { int32_t x0, x1; int kind, force, gusts; } wind;   /* force: Q8 px/frame^2 on the bundle */

enum hero_state { HS_OFF, HS_FLY, HS_OUT };
typedef struct hero {
    int state, t;               /* state, frames in it */
    int32_t x, y, vy;           /* the beak: world x, stage y, Q8 */
    int32_t ang, av;            /* the rope from the vertical, Q16 rad, > 0 ahead; its speed */
    int32_t bx, by, bvy;        /* the bundle's middle, Q8; its vertical speed */
    int kind;                   /* the baby it carries */
    int rope;                   /* px of rope out: 0 no bundle, ROPE in flight */
    int wait;                   /* frames until the next bundle, 0: it has one */
    int held, beat;             /* the button; frames of wing beats */
    int climb;                  /* frames the player has held it in one go, CLIMB_HELD at most and then for good: the lesson learnt */
    int stars;                  /* perfect deliveries in a row, towards a bravo */
    int score, done, perfect;   /* points, deliveries, perfect ones */
    int joy, cry;               /* frames left of the faces */
    int ev;                     /* EV_* of the last step */
    int pop, pop_t;             /* the last points, frames since */
    int why;                    /* what it crashed into: WHY_* */
    int32_t hit_x;              /* ... where, world px ... */
    int hit_y;                  /* ... and stage y (the picture's red star) */
} hero;
enum { EV_BEAT = 1, EV_LAND = 2, EV_CENTRE = 4, EV_SOFT = 8, EV_BRAVO = 16, EV_BUMP = 32, EV_MISS = 64, EV_NEXT = 128, EV_OUT = 256 };
enum { WHY_NONE, WHY_GROUND, WHY_PROP, WHY_CLOUD, WHY_CROW, WHYS };

#define MAX_PROPS 40
#define MAX_NESTS 12
#define MAX_AIRS  12
#define MAX_WINDS 12
typedef struct world {
    hero h[MAX_PLAYERS];
    int players, t;
    int32_t cam, speed;         /* the screen's left edge, Q8 world px; Q8 px/frame */
    int over_t;                 /* frames since the last stork crashed (0: the shift goes on) */
    int rest_t;                 /* frames since they all came to rest */
    int stop;                   /* the hit-stop */
    int land_ev;                /* a new land just reached the stork */
    int god;                    /* nothing is a crash (tests, screenshots) */
    prop props[MAX_PROPS];
    nest nests[MAX_NESTS];
    air airs[MAX_AIRS];
    wind winds[MAX_WINDS];
    int np, nn, na, nw;
    int legs;                   /* legs made so far */
    int32_t gen_x;              /* the last nest made: world px ... */
    int gen_y;                  /* ... and its rim */
    rs_rng rng;
    uint32_t seed;
} world;

void world_init(world *w, int players, uint32_t seed);
void world_step(world *w, const int held[MAX_PLAYERS]);
int  land_at(int32_t x);                                /* the land of world x */
int  nest_y(const world *w, const nest *n);             /* its rim now (a boat bobs) */
int  wind_at(const world *w, int32_t x, int *kind);     /* the wind's force at world x now, 0: none */
int  q12_sin(int32_t a);                                /* a: Q16 rad, |a| < 1.6 */
int  q12_cos(int32_t a);
const nest *next_nest(const world *w, int p);           /* the one player p flies to, NULL: none on the way */

/* ---- bot.c: the test hook ----------------------------------------------------------------------------------------- */
#define BOT_LEVELS 3            /* 0: a first-time player, 1: a good one, 2: a very good one */
int  bot_decide(const world *w, int player, int level);         /* 1: hold */
int  bot_thinks(const world *w, int player, int level);         /* 1: a frame it decides in; between them it goes on */
int  bot_height(const world *w, int player);                    /* the beak's height that a perfect player wants (the hint) */

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_DEAD, ST_OVER };      /* no "get ready": the title is the only menu */
void draw_init(void);
void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch);
void draw_state(void);
void draw_state_loaded(void);       /* after a state saved on a screen of another size */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_BEAT, SFX_LAND, SFX_SOFT, SFX_KNOCK, SFX_CRY, SFX_NEXT, SFX_BRAVO, SFX_WIND, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
