/*
 * Meerkat Freeze: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/meerkatfreeze/LICENSE.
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
#define Q8_ONE      256
#define Q8(px)      ((int32_t)(px) * Q8_ONE)

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
/* the run (Q8 px per frame): quick to start, then faster as long as the button is held; let go and it slides */
#define RUN_ACC       56        /* up to RUN_BASE */
#define RUN_BASE      358       /* 1.4 px */
#define RUN_GAIN      5         /* then this much more each frame ... */
#define RUN_MAX       691       /* ... up to here, after 1.2 s */
#define RUN_SLOW      80        /* what a frame of sliding takes: 9 frames and 10 px from the top speed */
#define STILL_V       24        /* slower than this is still */

/* a watcher's turn: asleep; (the hornbill nods, the vulture opens an eye, a gold "?": perhaps;) a red "!": it wakes, for
 * sure; the look: its eyes open in the first EYES_T frames, only then does it see; asleep again. Letting go while the "!"
 * is on the screen, even on its last frame, is safe on a phone too: LAG_T frames for the touch and the display, 9 of slide,
 * and some to spare (tests/test_rules.c). */
#define RED_MIN       20
#define EYES_T        24        /* frames of the look before its eyes are open */
#define LAG_T         8         /* what a phone adds, at most: frames from the picture to the finger's "up" */
#define AWAY_TABLE    {{0, 130, 170}, {2, 104, 166}, {5, 84, 156}, {9, 70, 140}, {14, 60, 120}} /* field, from, to */
#define HALF_TABLE    {{0, 38, 44}, {2, 36, 42}, {5, 34, 40}, {9, 30, 36}, {14, 28, 34}}
#define RED_TABLE     {{0, 62, 68}, {2, 46, 52}, {5, 34, 40}, {9, 26, 32}, {14, 20, 25}}
#define LOOK_TABLE    {{0, 58, 62}, {2, 56, 68}, {5, 54, 74}, {9, 52, 74}, {14, 52, 74}}        /* EYES_T and all */
#define AWAY_FIRST    100       /* the first turn of a field waits at least this */
#define FEINT_PCT     45        /* the vulture: an eye open, and asleep again (never three times running) */
#define DOUBLE_FIELD  1         /* from this field on a stop under the red "!" pays twice (the first: only run and freeze) */
#define KNOCKS        3         /* the hornbill nods, its bill knocks on the wood three times: that wakes it */
#define KNOCK_BEATS   {20, 27, 36}      /* its beat: quick, even, slow; each turn its own */
#define OWL_AWAY      40        /* the owl looks twice: asleep only this long, then the red "!" again */

#define CHAIN_MAX     9         /* the beetles of one dash pay 1, 2, 3 ... 9, 9 */
#define GOLD_TIMES    3         /* a gold beetle: this many times that */
#define EAT_R         9         /* px from a beetle to eat it */
#define MELON_POINTS  10        /* the first at the melon (+ the field's number) */

#define SUN_FULL      (40 * SEC)        /* the daylight: it only punishes waiting */
#define SUN_LOW       (8 * SEC)         /* it blinks */
#define SUN_BONUS     {15, 15, 14, 14, 13, 13, 12, 12, 11, 11}  /* s, a melon gives back, by field (the last one stays) */

#define ANTS_T        80        /* standing on ants: it cannot help hopping after this */
#define HOP_T         22
#define HOP_SEEN      10        /* ... and the bird sees it this many frames into the hop, once the player has */
#define CAUGHT_T      12        /* seen: that is the end of its run. All stops as it was: the meerkat in mid-stride, the bird's eyes on it; */
#define FRIGHT_T      32        /* then it jumps with fright, the bird screeches, ... (from the mistake on) */
#define SWOOP_T       16        /* ... comes down, ... */
#define LIFT_T        26        /* ... and flies off with it */
#define DIG_V         Q8(7)     /* under the ground (players: up to the others) */
#define PEEK_T        14        /* out of the burrow again */
#define LAG_PX        56        /* players: one this far behind the first tunnels up to the others */

#define FIELD_LEN0    680       /* px from burrow to melon: the first field, ... */
#define FIELD_GROW    64        /* ... each next one ... */
#define FIELD_LEN_MAX 1320
#define FIELD_GAP     448       /* the way under the ground to the next field */
#define CLEAR_T       96        /* the melon's party */
#define TUNNEL_T      58        /* then the way to the next field */

#define SLEEP_T       100       /* the sun is down: the meerkats yawn, then the panel */
#define GONE_T        16        /* the bird is off with the last one: a moment, then the panel */
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {800, 2200, 3800, 5500}      /* bronze, silver, gold, pearl (DESIGN.md "Balance") */

#define ZOOM_H        520       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md "Screen") */
#define CAM_X         88        /* the stage x where the camera holds the first meerkat */

/* ---- play.c: the rules ------------------------------------------------------------------------------------------ */
enum watcher_kind { WK_EAGLE, WK_HORNBILL, WK_VULTURE, WK_OWL, WATCHER_KINDS };
enum watcher_state { WS_AWAY, WS_HALF, WS_RED, WS_LOOK };
typedef struct watcher {
    int kind, state, t, len;    /* state, frames in it, frames it lasts */
    int woke;                   /* frames since the red "!" (until it sleeps again) */
    int nod;                    /* asleep again after a look, or an eye open: its head goes down first (the picture) */
} watcher;

enum zone_kind { Z_BURROW, Z_GRASS, Z_ANTS };
#define MAX_ZONES   22
#define MAX_BEETLES 72
typedef struct zone { int16_t kind, x, w; } zone;               /* px from the field's start */
typedef struct beetle { int16_t x; uint8_t gold, gone; } beetle;
typedef struct field {
    int n, len;                 /* its number (0 ..), px to the melon */
    int zones, beetles, watchers;
    zone z[MAX_ZONES];
    beetle b[MAX_BEETLES];
    int kind[2];                /* its watchers */
} field;

enum meerkat_state { MS_OFF, MS_STAND, MS_RUN, MS_SLIDE, MS_HOP, MS_SEEN, MS_DIG, MS_PEEK, MS_CHEER, MS_SLEEP };
typedef struct meerkat {
    int state, t;               /* state, frames in it */
    int was;                    /* seen: what it was doing (the picture of the mistake) */
    int32_t x, v, dig_to;       /* Q8: from the field's start; its speed; where it comes out of the ground */
    int out;                    /* a bird has it */
    int lock;                   /* the button counts again once it has been let go */
    int ants;                   /* frames it has stood on ants */
    int chain, pot;             /* this dash: beetles, points not yet safe */
    int score, eaten, seen, doubles;
    int pop, pop2, pop_t;       /* the last points made safe, doubled?, frames since (the picture's +N) */
    int ev;                     /* EV_* of the last step */
} meerkat;

enum phase { PH_PLAY, PH_CLEAR, PH_TUNNEL, PH_CAUGHT, PH_OVER };        /* PH_CAUGHT: the bird takes who moved, all else waits */
enum ending { END_NOT, END_SEEN, END_NIGHT };
typedef struct world {
    int phase, pt;              /* frames in it */
    int players, t;             /* t: all frames */
    int sun;                    /* frames of daylight left */
    int32_t base;               /* px: the field's start, since the run's start (the scenery's scroll) */
    int32_t cam;                /* Q8: what the camera holds at CAM_X, from the field's start */
    field f, old;               /* this field, the one before (still on the screen during the tunnel) */
    watcher w[2];
    int act;                    /* whose turn it is */
    int turns, looks, feints, again;            /* turns begun, looks, feints running, the owl's second look to come */
    meerkat m[MAX_PLAYERS];
    int winner;                 /* the first at the melon */
    int32_t catch_x;            /* Q8: where the bird comes down */
    int end;                    /* what ended the run (enum ending) */
    rs_rng rng;
    uint32_t seed;
    int events;                 /* EV_* of the last step that belong to nobody */
} world;
enum { EV_EAT = 1, EV_GOLD = 2, EV_BANK = 4, EV_DOUBLE = 8, EV_SEEN = 16, EV_DIG = 32, EV_POP = 64, EV_HOP = 128,  /* a meerkat's */
       EV_HALF = 1, EV_KNOCK = 2, EV_RED = 4, EV_LOOK = 8, EV_AWAY = 16, EV_MELON = 32, EV_TUNNEL = 64, EV_FIELD = 128,
       EV_OVER = 256 };                                                                                    /* the world's */

typedef struct input { int run; } input;        /* the one button */

void world_init(world *w, int players, uint32_t seed);
void world_skip(world *w, int n);               /* to the start of field n (tests, screenshots) */
void world_step(world *w, const input in[MAX_PLAYERS]);
int  world_looking(const world *w);             /* a watcher's eyes are open: it sees who moves */
int  world_waking(const world *w);              /* the red "!", the eyes opening: frames left to stop in, else 0 */
int  world_alarm(const world *w);               /* a watcher has seen somebody */
int  world_over(const world *w);                /* the run is over, and it has been shown: the panel */
const zone *zone_at(const field *f, int x, int kind);   /* the zone of that kind at x (px), NULL: none */
int  slide_px(int32_t v);                       /* how far it slides from speed v */

/* ---- bot.c: the test hook ----------------------------------------------------------------------------------------- */
#define BOT_LEVELS 4            /* 0: a first-time player, 1: a good one, 2: a very good one; 3: never wrong, 18 frames late */
void bot_decide(const world *w, int player, int level, input *in);

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_DEAD, ST_OVER };      /* no "get ready": the title is the only menu */
void draw_init(void);
void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch);
void draw_state(void);
void draw_state_loaded(void);       /* after a state saved on a screen of another size */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_CRUNCH, SFX_BANK, SFX_RUSTLE, SFX_KNOCK, SFX_WARN, SFX_LOOK, SFX_DOZE, SFX_SCREECH, SFX_DIG, SFX_POP, SFX_STEP, SFX_HOP,
       SFX_TICK, SFX_MUNCH, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
