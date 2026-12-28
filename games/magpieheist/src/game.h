/*
 * Magpie Heist: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
 *
 * play.c is the game rules and light.c the light (no drawing, no sound: deterministic, testable alone: tests/test_rooms.c),
 * rooms.c the rooms, bot.c the test hook's player; draw.c is the video, main.c the flow (title, play, game over), input,
 * sound, save RAM, options and save states. The house style kit is games/common (docs/art-direction.md).
 *
 * ONE RULE OF SIGHT: who stands in light is seen. Every torch, camera, lantern and lamp paints its light into one picture
 * of the room, a bit a pixel (world.lit), behind which cases and pillars throw their shadows. The rules look the bird's
 * feet up in that picture, and draw.c shows that same picture on the floor: what is seen on the screen is what is seen.
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"
#include "house_touch.h"

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
#define SEC           60        /* frames */
#define HOP_T         8         /* frames a hop takes, one cell of 16 px */
#define REPEAT_T      15        /* frames a direction is held before the bird hops on by itself (a flick is one hop) */
#define FLY_T         7         /* ... during the alarm: the bird is on the wing, over the cases too */
#define FLAP_CELLS    3         /* a flap: so many cells at once, over low cases ... */
#define FLAP_T        5         /* ... in so many frames each */
#define FLAP_WAIT     14        /* frames before the next one */
#define FLAP_NOISE    76        /* px: a flap is heard this far */
#define CREAK_NOISE   60        /* a creaking board */

#define TICK          24        /* frames: a watcher's step of one cell, or a quarter turn */
#define SEEN_T        16        /* frames in the light before the alarm (it fades half as fast): the eye opens, one hops back out */
#define GUARD_R       84        /* a torch's reach, px, and half its angle (1024 to the circle) */
#define GUARD_HALF    66
#define GLOW_R        13        /* the light round a guard's own feet: nobody brushes past unseen */
#define CAMERA_R      124
#define CAMERA_HALF   44
#define LANTERN_R     37
#define SPOT_R        23        /* a lamp's pool: nothing throws a shadow in it */

#define HEAR_T        26        /* a guard that hears something stops, "?", for this long */
#define GO_T          17        /* frames a cell on his way to it */
#define LOOK_T        110       /* he looks round there */
#define TURN_V        13        /* and turns this fast (1024 to the circle) */

#define EASY_ROOMS    {0, 1, 3} /* a run starts in one of these: one watchman, few ways to go wrong */
#define FIRST_NIGHT   {0x3f, 0x2f, 0x17, 0x2d, 0x1b, 0x35}       /* the rooms of each wing (bits) that the first night draws from: a newcomer
                                 * is caught least there (tests/test_rooms.c --hard); the others come from the second on */
#define EASE_ROOMS    4         /* the first rooms of a run are gentler, each a little less than the one before: */
#define EASE_RATE     16        /* ... the watchers slower (1/256 of their pace, for each room still to go) */
#define EASE_SEEN     6         /* ... more frames in the light before the alarm */
#define EASE_FRIGHT   16        /* ... a longer fright, once it has gone off */
#define MOON_T        (45 * SEC)        /* the moon crosses the sky from the first hop on; when it has set: the alarm */
#define MOON_LESS     (6 * SEC)         /* so much less every night, until the fifth */
#define ALARM_T       (10 * SEC)        /* ten seconds to be out of the window */
#define GRILLE_T      (7 * SEC / 2)     /* in the vault and the theatre a grille falls over the window first, for so long */
#define GRILLE_LATE   (2 * SEC)         /* ... and everywhere from the second night on */
#define SURPRISE_T    32        /* the guards' first fright: the fair moment to be gone */
#define CHASE_T       13        /* frames a cell when they run, one less every second wing and every night ... */
#define CHASE_MIN     9
#define BAR_WING      1         /* from this wing on the guard nearest to the window stands before it ... */
#define BAR_NEAR      52        /* ... and leaves it only for a bird this near (px): his net can be baited */
#define NET_R         23        /* px: a guard this near swings his net ... */
#define TOUCH_R       10        /* px: straight into a guard's arms */
#define NET_T         12        /* ... after this long: be gone by then */
#define NET_REST      38        /* and he has to pick it up again: that is the moment to slip past */

#define COIN_POINTS   2
#define JEWEL_POINTS  10
#define ALL_POINTS    5         /* nothing left behind */
#define GHOST_POINTS  5         /* never seen: 5, then 10, 15 ... for each such room in a row */
#define GHOST_MAX     5
#define MOON_POINT    (4 * SEC) /* one point for each 4 seconds the moon still had */

#define ENTER_T       34        /* frames a room takes to open (the iris) */
#define OUT_T         104       /* out of the window: the points, then the next room */
#define CAUGHT_T      60        /* in the net: the run is over; then the panel */
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {200, 500, 1000, 1600}     /* bronze, silver, gold, pearl (DESIGN.md "Balance") */

#define ZOOM_H        496       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md "Tall screen") */

/* ---- the rooms (rooms.c) ----------------------------------------------------------------------------------------- */
#define GW            13        /* cells of 16 px */
#define GH            13
#define CELLS         (GW * GH)
#define CELL          16
#define ROOM_PX       (GW * CELL)
#define WINGS         6         /* of the museum: a new trick in each */
#define WING_ROOMS    6
#define ROOMS         (WINGS * WING_ROOMS)
#define WING_STAY     2         /* a run goes through this many rooms of each wing, drawn by lot */
#define NIGHT_ROOMS   (WINGS * WING_STAY)
#define NIGHTS        5         /* the nights after have the other rooms, all from then on are as fast as the fifth */
#define NIGHT_RATE    {256, 300, 344, 384, 420}         /* the watchers' pace as a night begins (256: 1); it rises to the next one's */
#define WATCH_MAX     5
#define LOOT_MAX      7
/* A cell: '.' floor, '#' a wall or a tall thing, 'o' a low case (the bird may fly over it), 'S' the way in, 'X' the window
 * (top row), 'J' the jewel, '*' a coin, 'h' a vent (like the way in: a dark hole, no light gets there), '~' a creaking board, '1'..'4' where watcher 1..4 starts (a camera's is a post).
 * A route is a loop, a TICK a step: n e s w one cell that way (a number after it: so many), N E S W A B C D a turn to look
 * north, east, south, west, NE, SE, SW, NW, '.' wait, 'x' wait in the dark (a lamp that goes out). The turns it needs on
 * its way put themselves in. */
enum { WK_NONE, WK_GUARD, WK_LANTERN, WK_CAMERA, WK_SPOT };
typedef struct watch_def { uint8_t kind; const char *route; } watch_def;
typedef struct room_def {
    const char *map[GH];
    watch_def watch[4];
} room_def;
extern const room_def rooms[ROOMS];

/* ---- the world ------------------------------------------------------------------------------------------------------- */
enum { D_NONE, D_UP, D_RIGHT, D_DOWN, D_LEFT };
enum { C_FLOOR, C_LOW, C_TALL };                /* grid.solid */
#define NODES 96
typedef struct route { uint8_t n, cell[NODES + 1]; uint16_t ang[NODES + 1]; uint8_t off[NODES + 1]; } route;
typedef struct box { int16_t x0, y0, x1, y1; } box;     /* px, x1 and y1 past the end */
typedef struct grid {           /* a room, ready to play (in the mirror or not) */
    uint8_t solid[CELLS], creak[CELLS];
    uint8_t start, exit;
    uint8_t holes, hole[6];             /* the vents: hole 0 is the way in */
    uint8_t loots, loot[LOOT_MAX];      /* the jewel is loot 0 */
    uint8_t boxes;
    box shade[40];              /* what throws shadows */
    uint8_t watchers, kind[4];
    route way[4];
} grid;

enum { M_ROUTE, M_HEAR, M_GO, M_LOOK, M_BACK, M_WAIT, M_CHASE, M_NET };
typedef struct watcher {
    uint8_t kind, mode, from, to;       /* from .. to: the step it is on */
    uint8_t goal, off, net_hit, bar;    /* bar: he stands before the window in the alarm */
    int16_t x, y, t, step;              /* px in the room, frames in the mode, frames of the step done */
    int16_t ang;                        /* where it looks: 0 east, 256 south, 512 west, 768 north */
    int16_t walk;                       /* frames it has walked (the picture's legs) */
} watcher;

enum { B_IDLE, B_HOP, B_FLAP, B_CAUGHT, B_GONE };
typedef struct bird {
    uint8_t state, from, to, dir, want, run;    /* run: it hops on by itself */
    int16_t x, y, z, t, dur;            /* px in the room, height over it, frames of the move */
    int16_t wait, held;                 /* before the next flap; frames the direction has been held */
} bird;

typedef uint32_t litmap[ROOM_PX][7];    /* a bit a pixel */

enum { PH_ENTER, PH_PLAY, PH_ALARM, PH_OUT, PH_CAUGHT };
typedef struct world {
    grid g;
    watcher w[WATCH_MAX];
    int nw;
    bird b;
    litmap lit[2];              /* 0: torches, lanterns, lamps; 1: cameras */
    int phase, t;               /* frames in the phase */
    int clock;                  /* the watchers' time, 1/256 frame */
    int moon, moon_all;         /* frames left, of how many */
    int moved;                  /* the moon waits for the first hop */
    int seen;                   /* frames in the light, 0 .. world_seen_most() */
    int got, coins;             /* loot taken in this room (bits), its points */
    int grille;                 /* frames it is still down */
    int noise_x, noise_y, noise_r, noise_t;     /* the last noise: its ring; frames since */
    int room, mirror, stage, wing, night;       /* the room's number, rooms done, where that is */
    uint32_t used[2];           /* rooms seen this night and the last */
    int score, ghost, rooms_won, alarms, escapes;
    int late;                   /* caught because the ten seconds were over */
    int last_loot, last_all, last_ghost, last_moon, last_seen;  /* what the last room gave */
    int frames;
    rs_rng rng;
    int events;                 /* EV_* of the last frame */
} world;
enum { EV_HOP = 1, EV_FLAP = 2, EV_CREAK = 4, EV_COIN = 8, EV_JEWEL = 16, EV_OPEN = 32, EV_HEAR = 64, EV_LIT = 128,
       EV_ALARM = 256, EV_NET = 512, EV_MISS = 1024, EV_CAUGHT = 2048, EV_OUT = 4096, EV_ROOM = 8192, EV_OVER = 16384,
       EV_TICK = 32768, EV_STEP = 65536, EV_LIFT = 131072 };

typedef struct input {
    int dir, press;             /* D_* held now, D_* pressed this frame */
    int flap;                   /* pressed this frame */
} input;

void world_init(world *w, uint32_t seed, int first);    /* first: the first room is the first of all (it teaches) */
void world_room(world *w, int room, int mirror);        /* start this room now (tests, --opt room=N) */
void world_step(world *w, const input *in);
int  world_open(const world *w);        /* the window is open */
int  world_rate(const world *w);        /* the watchers' pace here (256: 1) */
int  world_seen_most(const world *w);   /* frames in the light before the alarm, here */
int  grid_load(grid *g, int room, int mirror);          /* 0, or what is wrong with the room (tests) */
int  route_at(const grid *g, int i, int frame, int *x, int *y, int *ang);       /* a watcher on its rounds; 0: dark */
void flood(const grid *g, int from, int fly, uint8_t dist[CELLS]);              /* steps to every cell, 255: no way */
int  flap_to(const grid *g, int cell, int dir);         /* where a flap lands (the cell itself: nowhere to go) */
int  dir_step(int cell, int dir);       /* the next cell that way, -1: the wall */

/* ---- light.c ------------------------------------------------------------------------------------------------------------ */
void light_clear(litmap m);
void light_watcher(const grid *g, litmap *lit, int kind, int x, int y, int ang);
void light_holes(const grid *g, litmap *lit);         /* ... and last: no light in the vents */
int  light_at(litmap m, int x, int y);
int  isin(int a);                       /* 1024 to the circle, 4096 = 1 */
int  isqrt(int v);

/* ---- bot.c: the test hook ----------------------------------------------------------------------------------------- */
#define BOT_LEVELS 3            /* 0: a first-time player, 1: one who has played for some evenings, 2: a very good one */
typedef struct bot_mem {
    uint8_t plan[160];          /* a D_* a hop's time */
    int n, at;                  /* its length, the next one */
    int sleep;                  /* frames it does nothing */
    int known, greedy, wait;    /* the watchers whose rounds it knows (bits); it wants the coins too; frames it has waited */
    uint32_t rng;
} bot_mem;
void bot_decide(const world *w, bot_mem *m, int level, uint32_t seed, input *in);

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_OVER };    /* no "get ready": the title is the only menu */
typedef struct view {           /* what main.c tells the picture */
    int state, st_t, best, new_best, paused, touch;
    uint32_t nest[2];           /* the jewels ever brought home (bits) */
    hu_button flap;             /* the fingers' button and stick: the kit's */
    hu_stick stick;
    int flapped;                /* the player has found the flap */
} view;
void draw_init(void);
void draw_frame(const world *w, const view *v);
void draw_state(void);
void draw_state_loaded(void);           /* after a state saved on a screen of another size */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_HOP, SFX_FLAP, SFX_CREAK, SFX_COIN, SFX_JEWEL, SFX_OPEN, SFX_HEAR, SFX_LIT, SFX_ALARM, SFX_NET, SFX_MISS,
       SFX_CAUGHT, SFX_OUT, SFX_TICK, SFX_STEP, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
