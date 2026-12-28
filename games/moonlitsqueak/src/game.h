/*
 * Moonlit Squeak: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moonlitsqueak/LICENSE.
 *
 * play.c is the game rules and cave.c the cave, drawn by lot as the bat flies on (no drawing, no sound: deterministic,
 * testable alone: tests/test_rules.c), bot.c the test hook's players; draw.c is the video, main.c the flow (title, play, game
 * over), input, sound, save RAM, options and save states. The house style kit is games/common (docs/art-direction.md).
 *
 * ONE PICTURE OF LIGHT: what the squeak's ring has touched is kept in world.light, a time for each 8x8 px. draw.c shows the
 * cave by it, and the bots know nothing that it does not show: what a test's player passes, a player could have seen.
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"

#define Q8 256
#define SEC           60        /* frames */

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
#define BAT_X         84        /* the bat's place on the stage: it stays there, the cave comes */
#define BAT_RX        6         /* half the bat that rock stops (its wings do not count) */
#define BAT_RY        4
/* one knock ends the run: a spike, an owl, a falling stone. The smooth rock never does: the bat only scrapes along it */
#define SPIKE_RX      4         /* half the bat that a spike hurts: less than what the eye sees */
#define SPIKE_RY      2
#define FEEL_X        14        /* the bat feels the rock round it in the dark: a faint light round this place before it ... */
#define FEEL_R        50        /* ... so far. */
#define GLINT_X       20        /* a spike's point glints in the dark, at any height, from so many px and ... */
#define GLINT_T       32        /* ... so many frames of flight before the bat: time to see it and to go (a phone is 6 to 8 late) */
#define PAD_V         (Q8 * 26 / 10)    /* px a frame up or down with the d-pad ... */
#define PAD_ACC       (Q8 / 2)
#define PAD_BRAKE     (Q8 * 3 / 2)     /* ... let go or turned round, it stops in two frames: a thumb cannot aim at where it would drift to */
#define TOUCH_V       (Q8 * 34 / 10)    /* ... and at most behind a finger */
/* the cave's speed along the run: seconds, px a frame in Q8 (play.c interpolates; the last one stays) */
#define SPEED_TABLE   {{0, 300}, {25, 350}, {60, 415}, {120, 465}, {200, 505}, {320, 545}}
/* how long what the ring touched can be seen, frames */
#define LIGHT_TABLE   {{0, 130}, {30, 116}, {70, 98}, {130, 84}, {240, 70}, {400, 60}}

#define RING_V        7         /* px a frame: the squeak's ring grows */
#define RING_R        176       /* ... up to here, the same on every screen: nobody sees further than a phone held upright */
#define LOUD_R        88        /* the gold part of the ring is loud: owls, stones, crystals and golden moths hear it */
#define EARLY_T       9          /* frames a press before its time is remembered */
#define SQUEAK_WAIT   34        /* frames before the next squeak */
#define MOON_STEP     45        /* px flown in silence for the moon to grow: what a moth is worth, 1 to 4 */
#define MOON_MAX      4

#define EAT_R         14        /* px: a moth this near is eaten */
#define GOLD_WORTH    12        /* a golden moth: twelve times as much */
#define FIG_POINTS    10        /* the fig in the moonlight */
#define BUMP_R        72        /* the knock lights the cave this far */
#define STOP_T        8         /* the house's hit-stop */

#define SING_T        250       /* a crystal sings, and shines ... */
#define SING_R        136       /* ... this far */
#define OWL_WAKE_T    30        /* an owl that heard the bat flies up to where the squeak was, looks ... */
#define OWL_NOTICE    20        /* ... (at least this long if the bat squeaks again: it aims anew) ... */
#define OWL_AHEAD     132       /* ... this far before the bat, and comes */
#define OWL_CLEAR     120       /* ... if the bat will meet it where there is no spike, so many px from here; else it waits, */
#define OWL_TIRED     84        /* ... and so long after the squeak it gives up and flies away */
#define OWL_V         (Q8 * 46 / 10)    /* px a frame on the stage */
#define OWL_RX        11        /* (its picture is 32 by 26) */
#define OWL_RY        11
#define STONE_T       36        /* a loose stone shakes this long, then falls */
#define STONE_G       28        /* Q8 px a frame, each frame */
#define STONE_R       10

#define OVER_T        104       /* frames from the knock to the panel: 60 to fall, the cave all lit, 44 to look at it */
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {250, 600, 1100, 1600}       /* bronze, silver, gold, pearl (DESIGN.md "Balance") */

#define DEMO_Y        74
#define ZOOM_H        480       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md "Tall screen") */

/* ---- the cave (cave.c) ------------------------------------------------------------------------------------------ */
#define CAVE_TOP      36        /* no roof higher, no floor lower: over it the night outside */
#define CAVE_BOT      230
#define RINGW         1024      /* the world px kept: about 130 behind the screen's left edge to 700 past it */
#define GEN_AHEAD     600       /* px of cave ready past the stage's left edge (the widest screen shows 440) */
#define KEEP_BEHIND   150
#define LCOLS         (RINGW / 8)
#define LROW0         4         /* light: rows of 8 px from y 32 on */
#define LROWS         25

typedef struct beat {           /* the cave is made of beats: a place the bat can always get to from the one before */
    int32_t x;                  /* world px */
    int16_t way, pass;          /* a safe height, the free room over and under it */
    int16_t mid, half;          /* the cave's middle, half its height */
    int16_t up, down;           /* the tip of a stalactite, of a stalagmite; 0: none */
    uint8_t hw_up, hw_down;     /* half their width */
    uint8_t feat, hall;         /* F_*, a moonlit hall */
} beat;
enum { F_NONE, F_GOLD, F_CRYSTAL, F_OWL, F_PAIR, F_STONE, F_FIG, F_KINDS };

enum obj_kind { O_NONE, O_MOTH, O_GOLD, O_OWL, O_CRYSTAL, O_STONE, O_FIG, O_SPIKE };
enum { S_REST, S_HEARD, S_GO, S_DONE };         /* asleep/hanging; woken/shaking/singing; flying/falling; over */
typedef struct obj {
    uint8_t kind, state, flip;  /* flip: a crystal, a spike on the roof */
    uint8_t heard;              /* the last ring that touched it */
    int16_t t;                  /* frames in the state */
    int32_t x, y;               /* Q8 world px */
    int32_t v;                  /* Q8: a stone's fall, a moth's flight */
    int16_t lane;               /* the height an owl heard the bat at */
    uint16_t id;                /* 1, 2, 3 ... (the bot's memory) */
} obj;
#define OBJS 64
#define HALLS 3

typedef struct pop { int32_t x; int16_t y, n, t; } pop;         /* +n, rising (world px) */
#define POPS 4

typedef struct world {
    int32_t cam;                /* Q8: the world x of stage x 0 */
    int32_t y, vy;              /* Q8: the bat */
    int t;
    int score, best_moth;
    int safe, stop, over_t;     /* nothing hurts it (the title's bat, god=1); the hit-stop; frames since the knock */
    int hit_roof;               /* the spike it flew into: 1 one of the roof's, 0 one of the floor's */
    int scrape, scrape_y;       /* frames it has scraped along the rock; that rock's side: -1 the roof, 1 the floor */
    int ring_t, ring_id;        /* the ring: frames + 1 since the squeak (0: none) */
    int32_t ring_x;             /* world px: it stays where the squeak was */
    int ring_y;
    int wait, want;             /* before the next squeak; a press too early is kept for so long */
    int squeaks, since;         /* how many; frames since the last one */
    int32_t quiet;              /* Q8 px flown since */
    int munch;                  /* frames of chewing left */
    int moths, golds, owls, wakes, stones, sings, knocks[3];     /* counters: tests; knocks: spike, owl, stone */
    int in_hall;                /* in moonlight now */
    int stage;                  /* halls reached: which cave this is, 0, 1, 2 ... */
    /* the cave made so far */
    beat b0, b1;
    int32_t gen_x;
    int beats, in_cave, next_feat, last_feat, open, cave_no;
    int32_t hall_x[HALLS];      /* the middle of the halls (world px) */
    uint8_t roof[RINGW], floor[RINGW], way[RINGW];      /* rock over and from these lines on, by world x & 1023 */
    uint8_t spike[RINGW];                               /* ... and which of it is a spike: 1 the roof's, 2 the floor's */
    uint32_t light[LCOLS][LROWS];                       /* seen until this frame */
    obj o[OBJS];
    uint16_t next_id;
    pop pops[POPS];
    rs_rng rng;
    uint32_t seed;
    int demo;                   /* the title's cave: calm, its way between the logo and the texts */
    int events, ate;            /* EV_* of the last step; what the last moth was worth */
} world;
enum { EV_SQUEAK = 1, EV_EAT = 2, EV_GOLD = 4, EV_FLEE = 8, EV_WAKE = 16, EV_DASH = 32, EV_SHAKE = 64, EV_CRUMBLE = 128,
       EV_SING = 256, EV_KNOCK = 512, EV_FIG = 1024, EV_OVER = 2048, EV_MOON = 4096, EV_HALL = 8192, EV_REAIM = 16384, EV_SCRAPE = 32768 };

typedef struct input {
    int dir;                    /* -1 up, 1 down */
    int pad;                    /* a D-pad plays: let go, the bat stops at once (a lifted finger lets it glide) */
    int follow;                 /* a finger: fly to the height goal (Q8) */
    int32_t goal;
    int squeak;                 /* pressed this frame */
} input;

void world_init(world *w, uint32_t seed);
void world_demo(world *w, uint32_t seed);          /* the title's */
void world_step(world *w, const input *in);
int  world_speed(const world *w);               /* Q8 px a frame */
int  world_light_time(const world *w);
int  world_moon(const world *w);                /* what a moth is worth now, 1 .. MOON_MAX */
enum { L_DARK, L_LOW, L_MID, L_FULL, L_FLASH, L_MOON };
int  world_glint(const world *w, const obj *o);         /* a spike's point that shines by itself: the bat is near */
int  world_light(const world *w, int32_t x, int y);     /* how well the 8x8 px round world x, y can be seen: L_* */
int  cave_roof(const world *w, int32_t x);      /* the first free line under the roof at world x */
int  cave_floor(const world *w, int32_t x);     /* the floor's first line */
int  table_at(const int16_t (*tab)[2], int n, int t);
int  isqrt32(int v);

/* cave.c */
void cave_init(world *w);
void cave_gen(world *w);                        /* makes the cave up to GEN_AHEAD */
obj *obj_add(world *w, int kind, int32_t x, int y);

/* ---- bot.c: the test hook ----------------------------------------------------------------------------------------- */
/* 0: a first-time player, 1: a good one, 2: a very good one; and three that do not choose: 3 squeaks as often as it can,
 * 4 whenever it sees too little, whatever is near, 5 only in need, too late; 6 sees all the cave without a squeak;
 * 7 the proof that there is always a way: it knows what the light shows, no more, but makes no slip and is after no moth */
#define BOT_LEVELS 8
#define BOT_COLS 256            /* what it remembers of the cave: columns of 4 px */
typedef struct bot_mem {
    int32_t col_x[BOT_COLS];    /* which column is kept there */
    uint8_t roof[BOT_COLS], floor[BOT_COLS], has[BOT_COLS];     /* has: 1 the roof, 2 the floor */
    int32_t since[BOT_COLS];    /* ... from this frame on */
    uint16_t moth_id[16];       /* moths it has seen (or remembers), with its error */
    int32_t moth_x[16];
    int16_t moth_y[16];
    int look, press;            /* frames to the next decision; to the squeak it has decided on (0: none) */
    int aim;                    /* how wrong it holds its height now */
    int32_t goal;
    uint32_t rng;
} bot_mem;
void bot_reset(bot_mem *m, uint32_t seed);
void bot_decide(const world *w, bot_mem *m, int level, input *in);

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_DEAD, ST_OVER };      /* no "get ready": the title is the only menu */
typedef struct view {           /* what main.c tells the picture */
    int state, st_t, best, new_best, paused, touch;
    int steered, taught;        /* the player has steered; knows how to squeak */
} view;
void draw_init(void);
void draw_frame(const world *w, const view *v);
void draw_state(void);
void draw_state_loaded(void);       /* after a state saved on a screen of another size */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_SQUEAK, SFX_EAT, SFX_GOLD, SFX_FLEE, SFX_WAKE, SFX_DASH, SFX_SHAKE, SFX_CRUMBLE, SFX_SING, SFX_KNOCK, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
