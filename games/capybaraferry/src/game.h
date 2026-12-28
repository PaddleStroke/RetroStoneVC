/*
 * Capybara Ferry: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/capybaraferry/LICENSE.
 *
 * play.c is the game rules (no drawing, no sound: deterministic, testable alone: tests/test_rules.c), bot.c the test
 * hook's players; draw.c is the video, main.c the flow (the title with player 2 joining, play, game over), input,
 * sound, save RAM, options and save states. The house style kit is games/common (docs/art-direction.md).
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"

#define MAX_PLAYERS 2                   /* two capybaras on one raft */
#define SEC         60                  /* frames */
#define Q8_ONE      256

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
/* The raft: x is measured along its deck from the middle, in px (Q8 where it moves); + is right. Its tilt is the sine of
 * its angle in 1/4096 (+: the right side is down). Torque: weight x px, summed over everybody aboard. */
#define DECK_R        54        /* as far from the middle as anybody can stand */
#define FALL_R        63        /* a passenger that slides past this is in the water */
#define EDGE_R        42        /* a capybara this far out reaches the water on its side: fruit, hippos, swimmers */
#define TILT_K        27        /* the raft settles at torque * TILT_K / 10 */
#define TILT_MAX      1400      /* 20 degrees */
#define TILT_LAG      900       /* bigger: a slower raft (the spring), */
#define TILT_DAMP     26        /* ... and how soon it stops rocking */
#define SLIDE_TILT    700       /* 10 degrees: the passengers start to slide */
#define HOLD_TILT     470       /* ... and hold on again below this */
#define RAIN_GRIP     82        /* on a wet deck: per cent of both */
#define SPILL_T       14        /* frames past SLIDE_TILT before a capybara's fruit tumble */

#define CAPY_W        4         /* a capybara's weight (two of them: 3 each) */
#define CAPY_V        (Q8_ONE * 2)      /* its speed, px per frame: across the deck in a second */

#define PASS_MAX      10        /* passengers aboard, in the air or in the water */
#define ABOARD_MAX    7         /* nobody else gets on past this many (+1 with two capybaras) */
#define FROG_EVERY    200       /* a frog hops to the other side every ... */
#define FROG_CROUCH   40        /* ... and crouches that long before */
#define FROG_HOP      26
#define GOAT_V        130       /* a goat climbs to the high side (Q8 px a frame), */
#define GOAT_TILT     150       /* ... when the raft leans at least that much */
#define PIG_V         110       /* a pig wants to sit beside a capybara, this close */
#define PIG_NEAR      17
#define SIGHT_V       95        /* a dolphin! everybody walks over to look (the sloth sleeps) */
#define SIGHT_WARN    50        /* frames of "!" before they walk */
#define SIGHT_T       300
#define SIGHT_LEAN    420       /* ... as long as the raft would not lean that much under them */
#define HOME_V        60        /* ... and back to their seats afterwards */
#define SEATS_MAX     170       /* the torque of all the seats: who jumps aboard sits down where it stays under this, so
                                 * that a capybara (CAPY_W * DECK_R) can always level the raft again */
#define JUMP_T        30        /* frames of a jump aboard, or ashore */
#define JUMP_GAP      16        /* between two passengers jumping */
#define CLING_T       105       /* a passenger that slid to the end clings to the raft that long, then falls in: the trip is over */
#define CLING_X       60        /* ... there; the water carries the heavy ones: they weigh */
#define CLING_W       3         /* ... no more than this, so that one alone can always be saved, a hippo too */
#define CLING_SOON    (30 * SEC) /* so early in a trip they hold on twice as long (two players: twice as early, they learn
                                 * the raft and each other) */
#define DUO_LEG       5         /* two players: one passenger more a pier from this leg on, the new animals alone before */
#define CLIMB_LEAN    70        /* its side is up again: per cent of the sliding tilt */
#define CLIMB_T       8         /* ... and climbs back once its side has been up again for so many frames */
#define BUOY_WAIT     24        /* the lifebuoy worn by a capybara: frames before it brings a swimmer back aboard */

#define LANE_X        76        /* the fruit's lanes, px from the raft's middle */
#define YUZU_REACH    15        /* px along the river: a capybara at the edge takes it */
#define HIPPO_REACH   26
#define PIER_X        92        /* where a pier's first passenger stands, the next ones PIER_DX further */
#define PIER_DX       14
#define STACK_MAX     6         /* fruit on a capybara's head: n of them pay 1+2+...+n at the next pier */
#define HIPPO_FARE    10

/* what is new comes one at a time: the first leg with ... */
#define HIPPO_LEG     3         /* a hippo (then three legs of five), */
#define BUOY_LEG      6         /* a lifebuoy (then in BUOY_ODDS legs of 100, while nobody wears one), */
#define BUOY_ODDS     40
#define SIGHT_LEG     5         /* a dolphin; the moods: play.c leg_mood, the animals: add_leg */

#define LEAD          470       /* px of river laid out ahead of the raft (more than any screen shows) */
#define LEG_LEN       640       /* px between two piers */
#define FIRST_PIER    190
#define DOCK_BEFORE   46        /* the raft slows down beside a pier, from .. px before to .. px after */
#define DOCK_AFTER    26
#define DOCK_V        40        /* per cent of its speed */
/* the river's speed along the run: seconds, Q8 px a frame (play.c interpolates; the last one stays) */
#define SPEED_TABLE   {{0, 290}, {20, 340}, {60, 430}, {120, 520}, {180, 620}, {300, 760}}
/* the moods' strength (torque) by leg: the swell's height, the wind's push */
#define SWELL_A(leg)  (44 + (leg) * SWELL_UP < SWELL_MAX ? 44 + (leg) * SWELL_UP : SWELL_MAX)
#define WIND_A(leg)   (40 + (leg) * SWELL_UP < WIND_MAX ? 40 + (leg) * SWELL_UP : WIND_MAX)
#define SWELL_UP      12        /* ... stronger with each leg, up to these: more than a capybara weighs at the edge */
#define SWELL_MAX     400
#define WIND_MAX      400
#define SWELL_PERIOD  210
#define WIND_PERIOD   330       /* a gust one way, a pause, the other way */

#define SINK_WAIT     70        /* frames between the fall and the panel */
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {50, 120, 250, 400}       /* bronze, silver, gold, pearl (DESIGN.md "Balance") */
#define HURRY_T       (60 * SEC)        /* the music hurries from here */

#define ZOOM_H        500       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md) */
#define RAFT_X        160       /* the raft's middle, stage x, and its deck's line, stage y */
#define RAFT_Y        172

/* ---- play.c: the rules ------------------------------------------------------------------------------------------ */
enum kind { K_DUCK, K_FROG, K_GOAT, K_PIG, K_SLOTH, K_HIPPO, K_COUNT };
enum pass_state { PS_NONE, PS_BOARD, PS_SIT, PS_SLIDE, PS_CLING, PS_HOP, PS_LEAVE, PS_SWIM };
typedef struct passenger {
    int state, t, kind;
    int32_t x, v;               /* Q8: along the deck */
    int32_t home;               /* the seat it goes back to */
    int32_t from;               /* a hop's or a jump's start (Q8) */
    int fy;                     /* a jump from or to the shore: how far down the river that is, px (0: the raft's line) */
    int side;                   /* -1, 1: the side it came from, leaves by, or swims on */
    int stay;                   /* piers left before its own */
    int clock;                  /* the frog's */
    int climb;                  /* clinging: frames its side has been up */
    int pier;                   /* the pier it jumps ashore to (an item) */
    int owner;                  /* the capybara that invited it (a hippo) */
    int walk;                   /* it moved of its own will in this frame (the picture) */
} passenger;

enum item_kind { IT_NONE, IT_PIER, IT_YUZU, IT_HIPPO, IT_BUOY };
typedef struct item {
    int kind, side;
    int at;                     /* where along the river, px from the start */
    int done;                   /* taken, or the pier served: frames since (0: not yet) */
    int n, who[3];              /* a pier's passengers, waiting */
    int nout, out[4];           /* ... and those who have just got off there */
    int mood;                   /* the river's after this pier, -1: no change (the second pier of a pair) */
} item;
#define ITEMS 24

enum mood { MOOD_CALM, MOOD_SWELL, MOOD_WIND, MOOD_RAIN, MOODS };

typedef struct capybara {
    int32_t x, v;               /* Q8, along the deck */
    int dir, walk;              /* looks right 1, left -1; frames it has been walking, 0: it sits */
    int stack;                  /* fruit on its head */
    int reach;                  /* > 0: it takes something from the water (counts down) */
    int spill_t, spilled;       /* frames since its fruit tumbled (large: long ago), how many */
    int grab_t;                 /* frames since the last fruit (large: long ago) */
    int buoy;                   /* it wears a lifebuoy: the next one that falls in is brought back (once) */
    int score, fruit, rescues;
} capybara;

typedef struct pop { int n, x, y, t; } pop;     /* "+n" at a stage place, frames since (t large: over) */
#define POPS 6

typedef struct world {
    capybara c[MAX_PLAYERS];
    passenger p[PASS_MAX];
    item it[ITEMS];
    pop pops[POPS];
    int players, t, over_t;     /* over_t: frames since a passenger fell in (0: the trip goes on) */
    int32_t tilt, tilt_v;       /* the sine of the angle: Q12, with 8 bits more */
    int32_t dist, speed;        /* Q8 px */
    int moved;                  /* px in this frame */
    int push;                   /* the river's torque in this frame */
    int gen_leg, gen_at;        /* the next leg to lay out, its pier's place */
    int mood, mood_t, mood_leg, last_mood;
    int gust;                   /* the wind's direction and strength, -256 .. 256 (the picture) */
    int sight_at, sight_side, sight_t;  /* a dolphin: where, which side, frames since it showed up (0: none) */
    int steep;                  /* frames past the sliding tilt */
    int climbs;                 /* passengers that climbed back (the hint stops) */
    int fares, piers;
    rs_rng rng;
    uint32_t seed;
    int events;                 /* EV_* of the last step */
    int ev_x;                   /* the stage x of the last one that has a place */
    int ev_n;                   /* the points of the last fare or stack */
} world;
enum { EV_LAND = 1, EV_FARE = 2, EV_YUZU = 4, EV_CASH = 8, EV_SPILL = 16, EV_SLIDE = 32, EV_FALL = 64, EV_RESCUE = 128,
       EV_CLING = 256, EV_HIPPO = 512, EV_BUOY = 1024, EV_SIGHT = 2048, EV_MOOD = 4096, EV_HOP = 8192, EV_BUMP = 16384,
       EV_OVER = 32768, EV_CLIMB = 65536 };

typedef struct input { int dx; } input;         /* -1, 0, 1 */

extern const int kind_weight[K_COUNT], kind_fare[K_COUNT];
void world_init(world *w, int players, uint32_t seed);
void world_step(world *w, const input in[MAX_PLAYERS]);
int  world_load(const world *w);        /* the torque of everything but the capybaras */
int  world_capy_w(const world *w);      /* a capybara's weight */
int  world_aboard(const world *w);
int  world_cling_t(const world *w);      /* frames a passenger clings to the raft, now */
int  world_slide_tilt(const world *w);  /* the tilt the passengers slide from, now */
int  item_y(const world *w, const item *it);    /* px down the river from the raft's line (< 0: still ahead) */

/* ---- bot.c: the test hook ----------------------------------------------------------------------------------------- */
#define BOT_LEVELS 3            /* 0: a first-time player, 1: a good one, 2: a very good one */
void bot_decide(const world *w, int player, int level, input *in);

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_DEAD, ST_OVER };      /* no "get ready": the title is the only menu */
void draw_init(void);
void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch);
void draw_state(void);
void draw_state_loaded(void);       /* after a state saved on a screen of another size */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_PLOP, SFX_FARE, SFX_YUZU, SFX_SPLASH, SFX_CREAK, SFX_HOP, SFX_RESCUE, SFX_BUMP, SFX_SQUEAK, SFX_SPILL, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
