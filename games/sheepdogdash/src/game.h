/*
 * Sheepdog Dash: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/sheepdogdash/LICENSE.
 *
 * play.c is the game rules (the flock, the dogs, the fields; no drawing, no sound: deterministic, testable alone:
 * tests/test_rules.c), bot.c the test hook's players; draw.c is the video, main.c the flow (the title with the players
 * joining, play, game over), input, sound, save RAM, options and save states. The house style kit is games/common.
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"

#define MAX_PLAYERS 4                   /* the house kit's HU_MAX_PLAYERS: 4 pads */
#define MAX_SHEEP   24
#define MAX_OBS     5
#define SEC         60                  /* frames */
#define Q8_ONE      256
#define Q8(n)       ((int32_t)((n) * 256))      /* px (a constant) -> Q8 */

/* ---- tuning: every gameplay number is here --------------------------------------------------------------------- */
/* a field's inside, px: wide on a 4:3 or 16:9 screen, tall on a phone held upright; the gate is always at its top */
#define FIELD_W_WIDE  288
#define FIELD_H_WIDE  184
#define FIELD_W_TALL  208
#define FIELD_H_TALL  368
#define FENCE_H       16        /* the fence between two fields (the next one starts above it) */

#define DOG_V         Q8(2.3)   /* a dog's top speed, px per frame (Q8) */
#define DOG_ACC       Q8(0.34)  /* ... reached in 7 frames */
#define DOG_SWIM      55        /* per cent of it in a pond */
#define DOG_M         4         /* px a dog keeps from the fence: always less than a sheep, so it can get behind one */
#define DOG_DIZZY     50        /* frames it sits after a tractor bumped it */

#define SEE_R         92        /* a sheep lifts its head and looks at a dog this near ... */
#define FEAR_R_STILL  46        /* ... walks away from one that stands this near ... */
#define FEAR_R_RUN    70        /* ... or runs this near */
#define LOOK_T        9         /* frames a grazing sheep takes to make up its mind (+ up to LOOK_MORE: its character) */
#define LOOK_MORE     9
#define SHEEP_WALK    Q8(0.45)
#define SHEEP_RUN     Q8(1.5)   /* a frightened sheep, the faster the nearer the dog; always slower than a dog */
#define SHEEP_BOLT    Q8(1.8)   /* a barked one */
#define SHEEP_HOME    Q8(0.32)  /* a calm one that walks back to the others */
#define SHEEP_M       15        /* px the sheep keep from the fence */
#define CORNER_R      40        /* the corners of their ground are round: no sheep is ever stuck in one */
#define SEP_R         13        /* px between two sheep's middles */
#define FLOCK_R       60        /* a sheep runs with the others this near */
#define JOIN_R        24        /* a stray this near one of the flock is one of them */
#define JOIN_T        50        /* ... a heart, this long */
#define WILD_MAX      16        /* the flock holds together a little less each field, up to this one */
#define PINNED_T      26        /* a cornered sheep slips past the dog after this many frames within PINNED_R px */
#define PINNED_R      9

#define BARK_R        104       /* a bark reaches this far */
#define BARK_T        42        /* a barked flock runs, together, this long */
#define BARK_WAIT     18        /* frames between two barks */
#define ALERT_T       (5 * SEC / 2)     /* a barked sheep is nervous ("!"): a second bark scatters it */
#define SCATTER_T     58        /* ... in all directions, this long */

#define FLOCK_START   6         /* sheep in the first field (+2 per dog after the first) */
#define FLOCK_MAX     16        /* no more strays when the flock is this big (+2 per dog) */
#define CHAIN_T       75        /* a sheep through the gate this soon after another is worth one more, ... */
#define CHAIN_MAX     5         /* ... up to this */
#define BLACK_BONUS   5         /* the black sheep */
#define GATE_R        50        /* a driven sheep this near the gate sees it and goes there */
#define GATE_FOLLOW   48        /* ... as do the calm ones this near a sheep that has just gone through */
#define GATE_HALF     {32, 32, 28, 28, 24, 24, 24, 20}  /* the gate's half width, field by field (multiples of 4) */
/* seconds before the first field's bell, and what each next field has of the last one's (per cent): no run is endless */
#define TIME_WIDE     19
#define TIME_TALL     28
#define FALL_WIDE     90
#define FALL_TALL     92
#define FREE_T        (10 * SEC)                /* the first field's clock waits this long: time to look around */
#define TIME_PLAYERS  {100, 88, 80, 74}         /* per cent of it with 1..4 dogs */
#define HURRY_T(f)    ((f)->time / 3 < 8 * SEC ? (f)->time / 3 : 8 * SEC)      /* the bell swings and ticks */

#define ROAD_H        28        /* a road across the field */
#define CART_V        Q8(1.7)   /* the tractor */
#define CART_EVERY    (4 * SEC) /* ... comes this long after the last one left */
#define CART_WARN     70        /* its horn, and a sign at the road's edge, before it comes */
#define CART_LEN      58        /* the tractor and its trailer */
#define FOX_FIRST     (4 * SEC)
#define FOX_EVERY     (7 * SEC)
#define FOX_V         Q8(0.72)
#define FOX_CARRY_V   Q8(0.62)
#define FOX_FLEE_V    Q8(2.4)
#define FOX_SCARE_R   42        /* a dog this near sends it away */

#define CLEAR_T       70        /* frames between the last sheep (or the bell) and the way to the next field */
#define MOVE_T        96        /* the way there */
#define OVER_T        80        /* no sheep came through: frames before the panel */
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
/* bronze, silver, gold, pearl (DESIGN.md "Balance"): the wide fields, the tall ones (a longer way: fewer of them) */
#define MEDAL_SCORES  {{250, 550, 900, 1200}, {150, 350, 525, 700}}

#define ZOOM_H        520       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md) */
#define FIELD_Y       40        /* the field's first line, stage y (its fence and the next field are above) */

/* ---- play.c: the rules -------------------------------------------------------------------------------------------- */
enum obs_kind { OB_NONE, OB_BALE, OB_BUSH, OB_POND };
typedef struct obstacle { int kind, x, y, rx, ry; } obstacle;   /* an ellipse, its middle; px in the field */

typedef struct field {
    int n;                      /* its number, from 0 */
    int gate_x, gate_half;
    int enter_x, enter_half;    /* the gate behind (the last field's), shut */
    int obs;                    /* how many */
    obstacle ob[MAX_OBS];
    int road;                   /* the road's middle (y), 0: none */
    int foxes;                  /* this field has a fox */
    int stray;                  /* 0 none, 1 a white one, 2 a black one */
    int stray_x, stray_y;
    int time;                   /* frames before its bell */
} field;

enum sheep_state { SS_OFF, SS_FIELD, SS_THROUGH, SS_CARRIED, SS_RIDE, SS_LOST };
typedef struct sheep {
    int state;
    int32_t x, y, vx, vy;       /* Q8 px in the field */
    int32_t fear;               /* 0 calm .. 256 */
    int look, seen;             /* frames it has been making up its mind; it sees a dog (its head is up) */
    int calm;                   /* frames since it was last afraid (it grazes after a while) */
    int bolt, bx, by;           /* > 0: frames left of a run it does not steer (a bark), its direction (Q8) */
    int scatter;                /* that run is a panic: no flock */
    int alert;                  /* > 0: nervous, a bark now scatters it */
    int pinned;                 /* frames afraid without getting anywhere */
    int32_t px, py;             /* ... where it was then */
    int black, stray;           /* the black sheep; not of the flock yet */
    int joined;                 /* > 0: a stray that has just found the others */
    int mind;                   /* 0..15: its character */
    int dog;                    /* the dog that drove it last: its points */
    int slot;                   /* its place beyond the gate, or in the trailer */
    int face, face_t;           /* the picture: 0 right, 1 left, 2 up, 3 down; frames it has wanted to turn */
    int step;                   /* the distance it walked (the legs) */
} sheep;

typedef struct dog {
    int on;
    int32_t x, y, vx, vy;       /* Q8 px in the field */
    int face, moving, step;
    int still;                  /* frames since it last ran (the hint waits for a dog that stands) */
    int bark_t;                 /* frames since its last bark */
    int bad_bark;               /* ... which scattered sheep */
    int dizzy;
    int score, sheep;
} dog;

enum fox_state { FX_OFF, FX_SNEAK, FX_CARRY, FX_FLEE };
typedef struct fox { int state, t, wait; int32_t x, y; int dir, target; } fox;
typedef struct cart { int on, dir, wait, load; int32_t x; } cart;

enum phase { PH_PLAY, PH_CLEAR, PH_MOVE, PH_OVER };
typedef struct pop { int n, x, t; } pop;                /* the picture's +N over the gate: what a chain is worth so far */

typedef struct world {
    int tall, w, h;             /* the fields' shape and size */
    field f, next;              /* this one, and the one beyond the gate */
    sheep s[MAX_SHEEP];
    dog d[MAX_PLAYERS];
    fox fx;
    cart ct;
    pop pop;
    int players, t;
    int phase, pt;              /* the phase, frames in it */
    int time;                   /* frames left before the bell */
    int in, out, gone;          /* sheep still in the field, through the gate, lost in this field */
    int chain, chain_t;         /* the last sheep's worth, frames since */
    int gate_t;                 /* frames since the last sheep went through (large: long ago) */
    int perfect;                /* the field was cleared before the bell; the seconds left are being paid */
    int fields, barks, scatters, lost, saved;
    rs_rng rng;
    uint32_t seed;
    int events;                 /* EV_* of the last step */
    int ev_x, ev_n;             /* where the sheep's event was (field px), what it was worth */
} world;
enum { EV_GATE = 1, EV_BARK = 2, EV_SCATTER = 4, EV_BELL = 8, EV_CLEAR = 16, EV_LOST = 32, EV_HORN = 64, EV_FOX = 128,
       EV_FOX_FLEES = 256, EV_GRAB = 512, EV_SPLASH = 1024, EV_BUMP = 2048, EV_STRAY = 4096, EV_PAY = 8192, EV_NEXT = 16384,
       EV_BAA = 32768 };

typedef struct input {
    int dx, dy;                 /* -1, 0, 1: the D-pad */
    int bark;                   /* pressed */
    int go, tx, ty;             /* run to this point of the field (a finger, the bot) */
} input;

void world_init(world *w, int players, uint32_t seed, int tall);
void world_skip(world *w, int n);               /* start at field n (screenshots, tests) */
void world_step(world *w, const input in[MAX_PLAYERS]);
int  world_pitch(const world *w);               /* lines from one field to the next */
int  world_score(const world *w);               /* everybody's */
void flock_centre(const world *w, int *x, int *y);      /* of the sheep still in the field, px */
int  isqrt32(uint32_t v);

/* ---- bot.c: the test hook ------------------------------------------------------------------------------------------- */
#define BOT_LEVELS 3            /* 0: a first-time player, 1: a good one, 2: a very good one */
void bot_decide(const world *w, int player, int level, input *in);

/* ---- draw.c ---------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_DEAD, ST_OVER };   /* no "get ready": the title is the only menu */
void draw_init(void);
int  draw_tall(void);                           /* a phone held upright: tall fields */
void draw_view(const world *w, int *x, int *y); /* where the field's top-left corner is, stage px (the camera) */
void draw_camera(const world *w, int state);    /* once per update */
void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch);
void draw_state(void);
void draw_state_loaded(void);                   /* after a state saved on a screen of another size */

/* ---- sound (main.c) ---------------------------------------------------------------------------------------------------- */
enum { SFX_BARK, SFX_BAA, SFX_BAA2, SFX_IN, SFX_BELL, SFX_TICK, SFX_HORN, SFX_FOX, SFX_SPLASH, SFX_CHEER, SFX_PAY, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                     /* first slot of the house sounds (ha_init) */

#endif
