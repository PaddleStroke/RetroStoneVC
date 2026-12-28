/*
 * Panda Plates: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pandaplates/LICENSE.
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

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
#define POLES         8         /* bamboo poles on the stage */
#define POLE_X0       62        /* the first pole's stage x; the last one at 258: inside a phone's columns */
#define POLE_DX       28        /* px between two poles */
#define PANDA_V       (Q8_ONE * 26 / 10)        /* the pandas' speed, px per frame (Q8): the stage in 75 frames */
#define REACH         2         /* px from a pole to shake it */
#define SHAKE_MIN     12        /* a short press of A shakes for at least this long */

#define SPIN_FULL     (1 << 20) /* a plate's spin, full */
#define SPIN_SAFE     (SPIN_FULL * 7 / 10)      /* shaken back up to here: the plate is saved (it pays) */
#define SPIN_ARM      (SPIN_FULL / 2)           /* ... if it had slowed to half its spin or less */
#define SPIN_LAND     (SPIN_FULL * 3 / 4)       /* a new plate lands on its pole with this */
#define SPIN_CAUGHT   (SPIN_FULL * 45 / 100)    /* a plate caught in the fall goes back up with this */
/* the wobble says exactly how long a plate has left: level 1, 2, 3 below 5, 3 and 1.5 seconds (plate_level), at any
 * moment of the run, whatever it carries. A saved plate pays its worst level: 1, 2 or 3 points. */
#define LEFT_1        (5 * SEC)
#define LEFT_2        (3 * SEC)
#define LEFT_3        (3 * SEC / 2)
/* a full plate's life (frames) along the run: seconds, frames (play.c interpolates; the last one stays) */
#define LIFE_TABLE    {{0, 1080}, {30, 1020}, {60, 900}, {100, 800}, {150, 700}, {210, 560}, {300, 420}, {480, 200}}
#define LIFE_PLAYERS  {100, 70, 58, 50}         /* per cent of it with 1..4 pandas in the show ... */
#define PACE_PLAYERS  5         /* ... and each one more makes the run's clock (LIFE_TABLE) go 5/10 faster */
#define FILL_FRAMES   44        /* shaking a plate from nothing to full */
#define SOUP_LIFE     72        /* a bowl of soup: the plate slows faster (per cent of its life) */
#define HEAVY_FILL    55        /* a stack of steamers: the shaking counts less (per cent) */

#define START_PLAYERS 18        /* the opening's plates lack this much less (per cent) for each panda after the first */
#define PLATES_START  3         /* plates at the start (+1 per panda after the first) */
#define PLATE_EVERY   (10 * SEC) /* one more plate every ... until every pole has one */
#define PLATE_WAIT    (3 * SEC / 2)     /* at least this between two new plates */
#define ARRIVE_T      32        /* frames a new plate (or a dish) takes to come down */
#define DISH_FROM     (26 * SEC)        /* the first dish: steamers alone ... */
#define SOUP_FROM     (48 * SEC)        /* ... then soup too */
#define DISH_EVERY    (9 * SEC) /* then one every ..., down to DISH_FAST */
#define DISH_FAST     (4 * SEC)
#define DISH_SAVES    2         /* a dish is served (gone) after this many saves, each worth DISH_BONUS more */
#define DISH_BONUS    1
#define STAR_FROM     (38 * SEC)        /* a star over a plate: its pole shaken to the top (or saved) pays STAR_BONUS ... */
#define STAR_EVERY    (24 * SEC)
#define STAR_LIFE     (16 * SEC)
#define STAR_BONUS    5         /* ... and no plate slows down for STAR_CALM */
#define STAR_CALM     (6 * SEC)
#define BRAVO_MIN     5         /* this many plates, all calm at once: the audience throws flowers, BRAVO_BONUS */
#define BRAVO_BONUS   5
#define BRAVO_WAIT    (12 * SEC)

#define FALL_T        54        /* frames a plate takes to fall off its pole: the last chance, a panda under it */
#define CATCH_R       15        /* a panda this close under it catches it (it goes back up: no points) */
#define TOSS_T        24        /* ... in this many frames */
#define BROKEN_T      40        /* the pieces fly, then they lie there */
#define WRECK_T       110       /* ... 2 to 4 players, the show goes on: swept away after this */
#define CHEER_T       34        /* a panda's joy, or its fright, lasts */

#define CURTAIN_WAIT  46        /* frames between the broken plate and the curtain closing */
#define CURTAIN_T     30        /* the curtain's way, both directions */
#define PANEL_DELAY   (CURTAIN_WAIT + CURTAIN_T + 6)
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {50, 120, 200, 300}       /* bronze, silver, gold, pearl (DESIGN.md "Balance") */
#define HURRY_T       (55 * SEC)        /* the music hurries from here */

#define ZOOM_H        560       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md "Tall screen") */
#define GROUND_Y      196       /* the stage's floor (feet), stage y */
#define PELMET_H      32        /* the curtain's top, over the play: the score's place */
#define PELMET_TALL   64

#define Q8_ONE 256

/* ---- play.c: the rules ------------------------------------------------------------------------------------------ */
enum plate_state { PS_EMPTY, PS_ARRIVE, PS_SPIN, PS_FALL, PS_TOSS, PS_BROKEN, PS_LEAVE };     /* (LEAVE: its panda is out) */
enum dish_kind { DISH_NONE, DISH_STEAMER, DISH_SOUP };
typedef struct plate {
    int state, t;               /* state, frames in it */
    int owner;                  /* the panda whose flag is on its pole: out of the show if it breaks */
    int32_t spin;               /* 0 .. SPIN_FULL */
    int armed, worst;           /* it slowed to SPIN_ARM since it was last saved; the worst wobble level since */
    int dish, dish_t, saves;    /* what it carries, frames since it was dropped (it lands at ARRIVE_T), its saves left */
    int star, star_t;
    int shake;                  /* > 0: a panda shakes the pole (counts down) */
    int pop, pop_t;             /* the last points it paid, frames since (the picture's +N) */
} plate;

enum panda_state { HS_OFF, HS_IDLE, HS_RUN, HS_SHAKE, HS_CHEER, HS_DOWN };
typedef struct panda {
    int state, t;               /* state, frames in it */
    int32_t x;                  /* Q8: the stage x of its centre */
    int dir;                    /* 1 right, -1 left */
    int target;                 /* the pole it runs to and shakes by itself until the plate is full (touch), -1 none */
    int hold;                   /* frames of shaking left from the last press */
    int score, saves, catches;
    int out;                    /* a plate of its own broke */
} panda;

typedef struct world {
    plate pl[POLES];
    panda h[MAX_PLAYERS];
    int players, t;
    int broken, over_t;         /* the pole of the last plate that broke (-1: none); frames since the last panda is out (0: the show goes on) */
    int wait, dish_wait, star_wait, bravo_wait;
    int bravo_t;                /* frames since the last bravo (large: long ago) */
    int calm;                   /* > 0: the star's gift, no plate slows down (counts down) */
    int saves, bravos;          /* everybody's */
    rs_rng rng;
    uint32_t seed;
    int ev[POLES];              /* EV_* of the last step, at each pole */
    int events;                 /* EV_* of the last step that belong to no pole */
} world;
enum { EV_LAND = 1, EV_SAVE = 2, EV_FALL = 4, EV_CATCH = 8, EV_BREAK = 16, EV_SHAKE = 32, EV_DISH = 64, EV_STAR = 128,
       EV_CALM = 256, EV_BRAVO = 512, EV_OVER = 1024 };

typedef struct input {
    int dx;                     /* -1, 0, 1 */
    int a;                      /* A held */
    int target;                 /* a pole to run to (a new tap), -1: none */
} input;

void world_init(world *w, int players, uint32_t seed);
void world_step(world *w, const input in[MAX_PLAYERS]);
int  pole_x(int i);
int  pole_near(int x);                  /* the pole nearest to stage x */
int  world_life(const world *w);        /* a full plate's life now, in frames */
int  plate_left(const world *w, int i); /* the frames plate i has left before it falls (large: it does not spin) */
int  plate_level(const world *w, int i);        /* its wobble: 0 calm .. 3 about to fall */
int  world_plates(const world *w);      /* plates spinning or on their way up */
int  world_alive(const world *w);       /* the pandas still in the show (1 at least) */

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
enum { SFX_SHAKE, SFX_SAVE, SFX_CRASH, SFX_LAND, SFX_RATTLE, SFX_CLAP, SFX_WHISTLE, SFX_CATCH, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
