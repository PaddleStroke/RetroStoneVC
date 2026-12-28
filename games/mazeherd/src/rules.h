/*
 * Bunny Bedlam: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE.
 *
 * rules.c is the game's rules (the bunnies, the bears, the blocks), field.c how the bears find their way, garden.c the map,
 * brain.c the bunnies nobody plays (the friends, and the test hook's player): no drawing, no sound, deterministic, testable
 * alone (tests/test_rules.c). draw.c is the video, main.c the flow, input, sound, save RAM, options and save states. The
 * house style kit is games/common (docs/art-direction.md).
 *
 * THE IDEA: a bear is two cells wide, a bunny one. One pillow in the middle of a way three cells wide stops a bear and not
 * a bunny (who climbs over it, too). The bears weigh "round" against "through" with one sum of time: a longer way round, or
 * so many blows. So a wall is worth what it costs them, never more, and nobody is ever safe behind it for good. A block that
 * shuts no gap (mh_plugs) is worth nothing: it is kicked away.
 */
#ifndef MH_RULES_H
#define MH_RULES_H

#include <stdint.h>

/* ---- tuning: every gameplay number is here -------------------------------------------------------------------- */
#define SEC            60       /* frames */
/* from dusk to dawn: three minutes on the first night, four on the second, then five */
#define NIGHT_T(n)     ((n) >= 2 ? 300 * SEC : (180 + 60 * (n)) * SEC)
#define HOURS          10       /* the night's hours: each gives HOUR_POINTS to who is awake */
#define GW             40       /* the garden, in cells of 16 px */
#define GH             32
#define CELLS          (GW * GH)
#define CELL           16
#define RUNNERS        4
#define BEARS          6
#define STARS          26
#define ONE            256      /* a pixel */

#define RUN_V          330      /* 1/256 px a frame */
#define CLIMB_V        140      /* ... over a block */
#define CLOSE_V        110      /* ... of 256: a friend that runs inside another */
#define BEHIND_T       30       /* frames after it stops that a block still goes behind it: one thumb steers, then builds */
#define BODY           5        /* half a bunny, px, against hedges */
#define CATCH_R        17       /* px between the middles: a bear has a bunny */
#define FREE_T         50       /* frames at the cot to wake the friends in it */
#define WRIGGLE        30       /* presses to wriggle out of the cot alone: slow, and nobody else wakes */
#define FREE_R         13       /* px from the cot */
#define FRESH_T        150      /* frames nobody catches who has just been woken */

#define PILLOW_COST    1        /* stars */
#define BRICK_COST     4
#define MUSIC_COST     10
#define PILLOW_HP      8        /* a bear's blows */
#define BRICK_HP       16
#define MUSIC_HP       3        /* the tunes in a music box */
#define BLOCK_MAX      260      /* blocks in the garden at once */
#define MUSIC_R        60       /* px: bears this near doze off ... */
#define MUSIC_T        (6 * SEC)        /* ... for so long, less MUSIC_LESS a level */
#define MUSIC_LESS     40
#define MUSIC_WAIT     (9 * SEC)        /* and then it has to wind up again */

#define LOOSE_HP       1        /* ... of a block that shuts nothing: it is kicked out of the way */
#define TRAIL          16       /* steps ahead a bear knows its way: who shuts it there has fooled the bear */
#define HUH_T          40       /* ... which stands and wonders for so long */
#define SNAP           0        /* cells further back that a block looks for a gap to shut */
#define KICK_T         4        /* frames it lifts its paw to a loose block, and puts it down again */
#define HIT_T          30       /* frames from blow to blow */
#define BLOW_COST      5        /* a blow in the bears' sums (a step is STEP_COST): dearer than it is, they like to walk */
#define STEP_COST      2
#define CROWD_COST     4        /* ... past another bear, so that they come from two sides */
#define BEAR_V         {214, 270, 314, 342, 356, 364, 370, 376}     /* by level; a bunny runs RUN_V */
#define FIELD_STEPS    190      /* anchors a search settles in a frame (field.c) */
#define LEVELS         8
#define LEVEL_T        (60 * SEC)       /* a level more every minute, and one with every night */
#define WAKE_T         {7 * SEC, 35 * SEC, 70 * SEC, 115 * SEC, 165 * SEC, 220 * SEC}   /* when each bear comes out */
#define NIGHT_BEARS    4        /* the first night has so many, each night after one more, up to BEARS */
#define CHARGE_MIN     40       /* px: it charges at a bunny straight ahead, this far ... */
#define CHARGE_MAX     112      /* ... to this far */
#define WIND_T         26       /* frames it stamps first: the warning; */
#define WIND_SOLO(level) (44 - (level))         /* ... to a player who has one hug only (the house rule: 36 at least; a phone is 6 to 8 late) */
#define CALM_T         (30 * SEC)       /* ... and his first half minute: the bears only walk, and slowly on the first night: */
#define CALM_V(night)  ((night) ? 230 : 170)
#define WAKE_SOLO      {7 * SEC, 32 * SEC, 58 * SEC, 88 * SEC, 125 * SEC, 170 * SEC}    /* then they come sooner */
#define CHARGE_V       860
#define CHARGE_CELLS   7
#define CHARGE_WAIT    200      /* frames until the next, less 20 a level */
#define CRASH_HP       3        /* what a charge takes off a block ... */
#define DIZZY_T        110      /* ... and how long the bear sees stars after it */
#define PANT_T         46
#define HUG_T          50       /* caught: the hug everybody sees */
#define TUCK_T         40       /* into the cot */

#define STAR_FALL      40       /* frames a star falls */
#define FIRST_T        (20 * SEC)       /* the first stars, before the player's nose: his friends leave them to him */
#define SHOWER_T       (3 * SEC)        /* a shower of 3 to 5 stars this often */
#define BIG_T          (32 * SEC)       /* a big one, worth BIG_WORTH */
#define BIG_WORTH      5
#define HOUR_POINTS    5
#define FREE_POINTS    10
#define DAWN_POINTS    50       /* dawn, for everybody; */
#define AWAKE_POINTS   10       /* ... and for each bunny still up */
#define CATCH_POINTS   10       /* a player who is the bear */
#define BEAR_WINS      100
#define OVER_T         130      /* frames from the last hug (or dawn) to the panel */
#define OVER_SOLO      76       /* ... from a single player's: 8 the picture stands still, then he is lifted, then 40 */
#define HIT_STOP       8
#define NIGHTS         5
#define THINK_LEVELS   4        /* a newcomer, a casual player, a good one; a friend */
#define THINK_FRIEND   3
#define FRIEND_HELPS   3        /* % of the times it looks round that a friend thinks of the others in the cot */
#define PLAYER_HELP    40       /* ... of a player in it, by how often he has been caught */

/* ---- the garden ------------------------------------------------------------------------------------------------------ */
enum { G_GRASS, G_PATH, G_HEDGE, G_POND, G_HOUSE, G_COT, G_DOOR };      /* G_DOOR: before the house, nothing is built there */
#define SOLID(g)       ((g) >= G_HEDGE && (g) <= G_COT)
extern const char *const mh_garden[GH];
#define COT_X          18       /* the cot's cells, in every garden (mirrored it is the same) */
#define COT_Y          14
#define COT_W          4
#define COT_H          3
#define DOOR_X         19       /* the anchor where the bears come out */
#define DOOR_Y         3

/* ---- the world ------------------------------------------------------------------------------------------------------- */
enum { B_NONE, B_PILLOW, B_BRICK, B_MUSIC };
enum { R_RUN, R_CAUGHT, R_BED };
enum { ACT_PILLOW = 1, ACT_PILLOW_HELD = 2, ACT_BRICK = 4, ACT_BRICK_HELD = 8, ACT_MUSIC = 16 };
typedef struct mh_input { int8_t dx, dy; uint8_t act; } mh_input;

typedef struct mh_brain {       /* a bunny nobody plays */
    uint8_t path[32], n, at;    /* directions (1..4: up, right, down, left) */
    uint8_t mode, wait;
    uint16_t cell, back;        /* where this step of the path began; the cell behind it, last time */
    uint32_t rng;
} mh_brain;

typedef struct mh_runner {
    int32_t x, y;               /* the middle of its feet, 1/256 px */
    uint8_t state, dir, moving; /* dir: 1 up, 2 right, 3 down, 4 left */
    uint8_t human, bear;        /* bear: whose arms + 1 */
    uint8_t made;               /* the last thing it could not (1) or could (2) build: for the picture */
    int16_t made_t, fresh, t, walk;
    int16_t glad;               /* frames it is still pleased with itself: a bear turned away */
    int16_t ran;                /* frames left that it still counts as running (BEHIND_T) */
    int16_t stars, picked, freed, caught;
    int16_t free_t;             /* frames at the cot */
    int16_t wriggle;            /* in the cot: how far it has wriggled out by itself */
    int32_t score;
    uint16_t trail;             /* the cell it last put a block in (a held button goes on from there) */
} mh_runner;

enum { M_HOME, M_WALK, M_HIT, M_WIND, M_CHARGE, M_PANT, M_DIZZY, M_DOZE, M_HUG, M_CARRY, M_TUCK, M_HUH };
typedef struct mh_bear {
    int32_t x, y;               /* the middle of its two by two cells, 1/256 px */
    uint8_t mode, dir, ax, ay, bx, by;  /* it goes from anchor a to anchor b (their top left cells) */
    uint8_t human, has, left;   /* has: the bunny in its arms + 1; left: cells of its charge */
    int16_t t, step, wait, walk, idle;  /* step: 1/256 px done of the 16; wait: frames until it may charge again */
    uint16_t hit;               /* the cell it strikes */
    uint16_t shut, shut_at;     /* a block came down on its way (the cell + 1); by which search it knows */
    uint8_t shut_by, huh;       /* whose; it goes another way because of it */
    int32_t score;
} mh_bear;

typedef struct mh_star { uint8_t x, y, kind; int16_t t; } mh_star;      /* kind 0 none, 1, 2 big; t < 0: it falls */

enum { F_HUNT, F_FEAR, F_HOME, FIELDS };        /* to the nearest bunny; from the bears (backwards: how long they need); to the cot */
#define FAR            0xffff
#define RING           512      /* the search queue: more than any one step costs (two bricks: 2 x BRICK_HP x BLOW_COST) */
typedef struct mh_search {      /* one search at a time, a slice a frame (field.c) */
    uint16_t d[CELLS], next[CELLS], prev[CELLS], head[RING];
    uint16_t left, at;          /* nodes queued; the distance it is at */
    uint8_t which, turn;
} mh_search;

enum { P_PLAY, P_LOST, P_DAWN };
typedef struct mh_world {
    uint8_t ground[CELLS], fit[CELLS];  /* fit: a bear fits here (its top left cell), blocks aside */
    uint8_t block[CELLS], hp[CELLS];
    uint8_t crowd[CELLS];
    uint16_t field[FIELDS][CELLS];
    mh_search s;
    mh_runner r[RUNNERS];
    mh_bear b[BEARS];
    mh_star star[STARS];
    mh_brain brain[RUNNERS];
    uint8_t think[RUNNERS];             /* how well a bunny nobody plays thinks (brain.c) */
    uint8_t phase, night, bears, level, hour, awake, players, bear_player;     /* bear_player: the player who is a bear + 1 */
    int16_t blocks, over_t, shower, big;
    int32_t t;
    uint32_t rng, events, changed;      /* changed: counts the changes of blocks (the picture, the way to the cot) */
    struct { uint16_t c; uint8_t kind; int16_t t; } puff[8];    /* what the picture shows: a block hit (1), gone (2), a tune (3), it holds (4), it turned a bear away (5) */
    uint8_t puff_at;
    int16_t catches;
    uint16_t hunts;                     /* searches for the bunnies so far */
    uint8_t quiet;                      /* tests: no bear comes out */
} mh_world;

enum {
    EV_STAR = 1, EV_BIG = 2, EV_PILLOW = 4, EV_BRICK = 8, EV_MUSIC = 16, EV_POOR = 32, EV_BLOW = 64, EV_BREAK = 128, EV_WIND = 256,
    EV_CRASH = 512, EV_CAUGHT = 1024, EV_BED = 2048, EV_FREED = 4096, EV_WAKE = 8192, EV_LEVEL = 16384, EV_DAWN = 32768,
    EV_LOST = 65536, EV_HOUR = 1 << 17, EV_DOZE = 1 << 18, EV_FALL = 1 << 19, EV_STEP = 1 << 20, EV_HOLD = 1 << 21, EV_FOOLED = 1 << 22
};

static inline uint32_t mh_rnd(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }
static inline int mh_dice(uint32_t *s, int n) { return (int)((mh_rnd(s) >> 8) % (uint32_t)n); }
/* one player: his first hug ends the night (the house rule); two and more: all of them have to be in bed */
#define mh_solo(w)     ((w)->players < 2)
static inline int mh_cell(int32_t x, int32_t y) { return (int)(y / (CELL * ONE)) * GW + (int)(x / (CELL * ONE)); }

/* rules.c */
void mh_world_init(mh_world *w, uint32_t seed, int night, int players, int bear_player);
void mh_world_step(mh_world *w, const mh_input in[RUNNERS]);
int  mh_bear_v(const mh_world *w);                      /* the bears' pace now, 1/256 px a frame */
int  mh_build_cell(const mh_world *w, int p);           /* where a block would go now, -1: nowhere */
int  mh_gap_now(const mh_world *w, int p);              /* the cell where a pillow of his would shut a gap now, -1 */
int  mh_near_cot(const mh_runner *r);
int  mh_inside(const mh_world *w, int p);               /* a friend stands in somebody: 1 who runs the same way, 2 who does not */
int  mh_awake(const mh_world *w);
int  mh_trail(const mh_world *w, const mh_bear *b, uint16_t *to, int most);     /* the anchors a bear is about to walk to */
/* field.c */
extern const int8_t mh_dx[5], mh_dy[5];
void mh_field_init(mh_world *w);
void mh_field_step(mh_world *w, int budget);
void mh_field_now(mh_world *w, int which);              /* the whole search at once (the start, tests) */
int  mh_plugs(const mh_world *w, int c);                /* a block on this cell shuts a gap to the bears: it holds */
int  mh_shuts(const mh_world *w, int c);                /* one here would shut a gap that is open */
int  mh_blows(const mh_world *w, int c);                /* how many it takes */
int  mh_enter_block(const mh_world *w, int a, int dir); /* a bear that steps to anchor a in direction dir: a cell with a block in the way, -1: none */
/* brain.c */
void mh_think(mh_world *w, int p, mh_input *in);

#endif
