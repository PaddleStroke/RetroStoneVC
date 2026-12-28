/*
 * Firefly Lasso: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/fireflylasso/LICENSE.
 *
 * play.c is the game rules (the flyers, their trails, the loops, the fireflies and the pests; no drawing, no sound:
 * deterministic, testable alone: tests/test_rules.c), bot.c the test hook's players; glow.c paints the trails and the
 * light of a catch into two BG layers, draw.c is the rest of the video, main.c the flow (the title with player 2 joining,
 * play, game over), input, sound, save RAM, options and save states. The house style kit is games/common.
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"

#define MAX_PLAYERS 2
#define MAX_FLIES   28
#define MAX_SWARMS  7
#define MAX_WASPS   3
#define SEC         60                  /* frames */
#define Q8_ONE      256
#define Q8(n)       ((int32_t)((n) * 256))      /* px (a constant) -> Q8 */

/* ---- tuning: every gameplay number is here --------------------------------------------------------------------- */
/* the glade's inside, px: wide on a 4:3 or 16:9 screen, tall on a phone held upright */
#define FIELD_W_WIDE  304
#define FIELD_H_WIDE  188
#define FIELD_W_TALL  208
#define FIELD_H_TALL  396

#define FLY_V         Q8(1.9)   /* the hero never stops: px per frame (Q8) */
#define TURN          1240      /* its turn per frame with the D-pad (65536: a whole turn): a circle of 32 px across */
#define FINGER_BOOST  Q8(1.7)   /* it catches up with a finger that is far ahead: this much faster, at most */
#define HERO_M        5         /* px it keeps from the glade's edge */

#define STEP          4         /* px between two points of the trail */
#define TRAIL_N       180       /* the points that glow: 720 px, 6 seconds */
#define TRAIL_GHOST   14        /* ... and the ones just gone out, which still close a loop */
#define TRAIL_RING    256       /* (a power of two, more than both) */
#define BACK_N        14        /* the newest points never close a loop with the hero */
#define CLOSE_R       13        /* px: this near its own trail, a loop closes (where it was nearest, or where it crosses) */
#define CLOSE_WAIT    7         /* ... or after this many frames beside it */
#define SNAP_R        44        /* px: a finger lifted this near its own line: the hero goes and closes the loop */
#define LEAD_R        40        /* px: a finger that goes down farther from the hero starts a new line, there */
#define HOLD_T        50        /* frames the fireflies in a finger's loop hover, spellbound, after the hero should be there */
#define RIM           8         /* px: a firefly this near the inside of the line is in */
#define AREA_MIN      420       /* px2: ... of a loop that is one */

#define LIGHT_MAX     60000
#define LIGHT_FLY     70        /* a firefly gives this much of it (per mille) ... */
#define LIGHT_MORE    17        /* ... and this much more than the one before it in the loop */
#define LIGHT_CHAIN   20        /* ... up to this many times */
/* seconds a full light lasts, by the run's age (s): no run is endless */
#define LIFE_TABLE    {{0, 27}, {25, 21}, {60, 15}, {110, 10}, {170, 7}, {260, 4}, {400, 2}}
#define EMBER_T       110       /* frames a hero without light still glimmers: one last loop saves it */
#define HIT_LIGHT     130       /* what a sting or the toad's tongue costs (per mille) */
#define DIZZY_T       34        /* frames it tumbles */
#define SAFE_T        100       /* ... and nothing touches it again */
#define FREE_T        (9 * SEC) /* the first catch, or this: only then does the light fade */

#define FLIES_START   7         /* fireflies about ... */
#define FLIES_EVERY   (10 * SEC)        /* ... one more this often ... */
#define FLIES_MOST    20        /* ... up to this many */
#define SWARM_WAIT    38        /* frames between two new swarms */
#define FLY_IN        36        /* frames a firefly takes to light up */
#define ROSE_FIRST    (20 * SEC)        /* the rose one: what is in the loop with it counts double */
#define ROSE_EVERY    (13 * SEC)
#define ROSE_STAY     (13 * SEC)
#define ROSE_V        Q8(0.8)

#define WASP_FIRST    (24 * SEC)
#define WASP_MORE     {24 * SEC, 80 * SEC, 140 * SEC}
#define WASP_WARN     56        /* frames its sign shows before it comes in */
#define WASP_BACK     (7 * SEC) /* a lassoed one comes back after this */
#define WASP_V        Q8(0.95)
#define WASP_NOSY     22        /* per cent of its ways that go across a trail */
#define WASP_R        10        /* px: it stings */
#define WASP_CUT_R    5         /* px: it cuts the trail */
#define WASP_BLUNT    100       /* frames after a cut before it cuts again */
#define WASP_PAYS     3
#define TOAD_FIRST    (40 * SEC)
#define TOAD_REACH_X  66        /* px: who flies this near ... */
#define TOAD_REACH_Y  88
#define TOAD_PATIENCE 42        /* ... for so many frames, gets the tongue */
#define TOAD_AIM      30        /* frames it stares, its throat swells; it aims at where the hero was ... */
#define TOAD_LATE     14        /* ... this many frames before it snaps */
#define TOAD_OUT      7         /* frames the tongue takes, out and back */
#define TOAD_HUNGRY   (5 * SEC) /* it eats a firefly this often, if one is near */
#define MOTH_FIRST    (58 * SEC)
#define MOTH_EVERY    (15 * SEC)
#define MOTH_V        Q8(1.35)
#define MOTH_BITE     3         /* frames for a point of the trail */
#define MOTH_FULL     70        /* points and it has had enough */
#define MOTH_SHY      15        /* px: a hero this near sends it off */
#define MOTH_PAYS     2
#define RIVAL_PAYS    3         /* the other hero in the loop: it is dizzy, this many points ... */
#define RIVAL_LIGHT   90        /* ... and this much light change sides (per mille) */

#define CATCH_GAP     5         /* frames between two caught fireflies, on their way to the hero */
#define CATCH_FLY     20        /* ... their way */
#define BIG_CATCH     6         /* from this many on, the whole glade lights up */
#define OVER_T        96        /* the last light is out: frames before the panel */
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {90, 240, 420, 650}       /* bronze, silver, gold, pearl (DESIGN.md "Balance") */

#define ZOOM_H        512       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md) */

/* ---- play.c: the rules -------------------------------------------------------------------------------------------- */
typedef struct pt { int16_t x, y; } pt;         /* Q4 px in the glade */
#define PATH_N 240
typedef struct hero {
    int on, out;                /* plays; its light is out */
    int32_t x, y;               /* Q8 px in the glade */
    int a;                      /* where it flies to: 0 right, 16384 down (65536: a whole turn) */
    int side;                   /* the way it turns when both are as near: 1 or -1 */
    int face;                   /* 1 right, -1 left */
    int still;                  /* it waits under the finger */
    int light, ember;           /* 0 .. LIGHT_MAX; frames without any */
    int dizzy, safe;
    int score, caught, loops, most;     /* its points, fireflies, loops, the most in one */
    uint32_t head, tail;        /* the trail: points tail .. head - 1 glow (counted from the run's start, never back) */
    uint32_t ghost;             /* ghost .. tail - 1 are out, but still close a loop */
    pt tr[TRAIL_RING];
    int near_t, near_d;         /* frames beside its own trail; how near it was */
    int lead;                   /* on its way to where a finger went down: no trail yet */
    int go, path_n;             /* a finger: down in the last frame; the line it drew that is still to fly */
    pt path[PATH_N];            /* (y < 0: the first point of another loop, drawn while the hero still flew the last one) */
    int keep, turn;             /* the line drawn last is a loop: it is flown to its end; its end, now: on to the next */
    int glad;                   /* frames of joy left */
} hero;

enum fly_state { FF_OFF, FF_IN, FF_FREE, FF_CAUGHT, FF_EATEN };
typedef struct firefly {
    int state, t;
    int rose, swarm;
    int32_t x, y;               /* Q8 px in the glade */
    int ph, who, k, wait;       /* its own rhythm; the hero that caught it, as its k-th; frames before it goes there */
    int32_t x0, y0;             /* ... from here */
    int worth;                  /* points */
    int held;                   /* frames it stays where it is: a finger's loop is round it, the hero on its way */
} firefly;
typedef struct swarm { int n, r; int32_t x, y, vx, vy; } swarm;

enum wasp_state { WS_OFF, WS_WARN, WS_FLY, WS_SPUN };
typedef struct wasp { int state, t, wait, a, blunt; int32_t x, y; int tx, ty; } wasp;
enum moth_state { MO_OFF, MO_COME, MO_EAT, MO_GO, MO_SPUN };
typedef struct moth { int state, t, wait, who, eaten; int32_t x, y; } moth;
enum toad_state { TD_OFF, TD_SIT, TD_HOP, TD_AIM, TD_SNAP };
typedef struct toad { int state, t, x, x0, x1, dir, near_t, hungry, rest; int tx, ty, prey, hit; } toad;

#define LOOP_N 208
typedef struct loop {                           /* the last loop closed: its line, for the light in it */
    int t, who, n, rose, np;                    /* frames since; whose; how many it caught; points of the line */
    int cx, cy, total;                          /* the middle of what it caught (px), what it is worth */
    int big;
    pt p[LOOP_N];
} loop;

enum phase { PH_PLAY, PH_OVER };
typedef struct world {
    int tall, w, h;                             /* the glade's shape and size, px */
    int players, t, phase, pt;
    int clock;                                  /* frames the light has been fading: the run's age */
    hero p[MAX_PLAYERS];
    firefly f[MAX_FLIES];
    swarm s[MAX_SWARMS];
    wasp ws[MAX_WASPS];
    moth mo;
    toad td;
    loop lp;
    int loops;                                  /* closed so far: a new number is a new light to paint */
    int swarm_wait, rose_wait;
    int cut_x, cut_y, cut_t;                    /* where a trail was cut, frames since */
    int hint;                                   /* nobody has caught anything yet */
    int cuts, stings, snaps, bites, lassoed;    /* counted for the tests */
    rs_rng rng;
    uint32_t seed;
    int events;                                 /* EV_* of the last step */
    int ev_x, ev_k;                             /* where it was (glade px); the caught firefly's number in its loop */
} world;
enum { EV_CLOSE = 1, EV_BIG = 2, EV_FLY = 4, EV_CUT = 8, EV_STING = 16, EV_WARN = 32, EV_AIM = 64, EV_SNAP = 128,
       EV_EAT = 256, EV_MOTH = 512, EV_BITE = 1024, EV_SPUN = 2048, EV_EMBER = 4096, EV_SAVED = 8192, EV_OUT = 16384,
       EV_ROSE = 32768, EV_RIVAL = 65536, EV_HOP = 131072, EV_DOUBLE = 262144 };

typedef struct input {
    int dx, dy;                 /* -1, 0, 1: the D-pad */
    int go, tx, ty;             /* a finger is down at this point of the glade, px: its line is flown */
} input;

void world_init(world *w, int players, uint32_t seed, int tall);
void world_step(world *w, const input in[MAX_PLAYERS]);
void world_age(world *w, int seconds);          /* a run this old (screenshots, tests) */
int  world_target(const world *w);              /* fireflies there should be now */
int  light_life(const world *w);                /* frames a full light lasts now */
int  isqrt32(uint32_t v);
int  isin(int a);                               /* Q14; a: 65536 a turn */
int  icos(int a);
int  iatan2(int y, int x);                      /* 0 .. 65535 */
/* is (x, y) inside the closed line p[0 .. n-1]: any way round, any number of times; Q4 px */
int  loop_inside(const pt *p, int n, int x, int y);

/* ---- bot.c: the test hook ------------------------------------------------------------------------------------------- */
#define BOT_LEVELS 3            /* 0: a first-time player, 1: a good one, 2: a greedy one */
typedef struct bot_mem { int on, rose, cx, cy, r, dir, t, wait; } bot_mem;       /* the loop it is flying */
void bot_decide(const world *w, int player, int level, int finger, bot_mem *m, input *in);

/* ---- glow.c: two BG layers painted pixel by pixel: the trails (BG2), the light in a loop (BG3) ---------------------- */
#define GLOW_M        8         /* px of the layers round the glade */
void glow_reset(const world *w);                /* empty maps for this glade's shape */
void glow_update(const world *w, int show);     /* paints what is new, wipes what is gone; show 0: nothing */
void glow_palettes(const world *w);
int  glow_lit(int layer, int y);                /* is there light (0 a trail, 1 a loop) on the glade's line y or near it */
int  glow_iris(const world *w, int y);          /* half the light's width on the glade's line y so far; -1: not that line */
void glow_state(void);

/* ---- draw.c ---------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_DEAD, ST_OVER };   /* no "get ready": the title is the only menu */
void draw_init(void);
int  draw_tall(void);                           /* a phone held upright: the tall glade */
void draw_view(const world *w, int *x, int *y); /* where the glade's top-left corner is, stage px (the camera) */
void draw_camera(const world *w, int state);    /* once per update */
void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch);
void draw_state(void);
void draw_state_loaded(void);                   /* after a state saved on a screen of another size */

/* ---- sound (main.c) ---------------------------------------------------------------------------------------------------- */
enum { SFX_CLOSE, SFX_NOTE, SFX_BIG, SFX_CUT, SFX_STING, SFX_BUZZ, SFX_CROAK, SFX_SNAP, SFX_MOTH, SFX_BITE, SFX_SPUN,
       SFX_EMBER, SFX_LOW, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                     /* first slot of the house sounds (ha_init) */

#endif
