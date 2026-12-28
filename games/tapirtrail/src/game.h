/*
 * Tapir Trail: shared declarations and the tuning table (every gameplay number is here).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
 *
 * level.c reads a level's text (levels/README.md), world.c is the rules: the tapir, the seeds and what grows, the husks
 * (the enemies), boss.c the boss. They use no SDK call (no drawing, no sound, no RNG): deterministic, linked alone by the
 * tests and by the level checker (tests/explore.c). view.c is the camera and the touch controls, draw.c the video,
 * main.c the flow, the sound, the save RAM.
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>

/* ---- the levels ------------------------------------------------------------------------------------------------------- */
#define CELL         16
#define LV_W         320            /* cells, at most */
#define LV_H         32
#define WORLDS       5
#define WORLD_LEVELS 6              /* levels in a world, the last one the boss's */
#define LEVELS       (WORLDS * WORLD_LEVELS)
#define CALVES       3              /* hidden in each level */
#define MAX_DROPS    256
#define MAX_FOES     48
#define MAX_PODS     12
#define MAX_MOUNDS   12
#define MAX_PUFFS    12
#define MAX_CRUMBLE  128
#define MAX_THORNS   256
#define MAX_CHECKS   6
#define MAX_GOURDS   16
#define MAX_POWERS   6
#define MAX_SHOTS    3              /* the tapir's own drops of water */
#define MAX_PELLETS  8
#define MAX_POOLS    6
#define MAX_SPRINGS  8
#define MAX_LILIES   12
#define MAX_BELLS    16
#define MAX_TOPS     1024           /* frosted cells one can walk on */
#define MAX_EVENTS   24

/* the cells (the levels' characters: levels/README.md) */
enum { C_AIR, C_GROUND, C_LEDGE, C_CRUMBLE, C_THORN_U, C_THORN_D, C_HOLLOW,
       C_DAY, C_MOON, C_DAYDOOR, C_MOONDOOR, C_ICE, C_DRAFT, C_COUNT };       /* leaves and doors that hold by day or by night; ice; rising air */

/* ---- the tapir (fixed point: 1 px = 256; speeds in 1/256 px per frame, 60 frames a second) --------------------------- */
#define SUB          256
#define HERO_W       12             /* its box: narrower than it looks */
#define HERO_H       15
#define WALK_V       400            /* reached fast: small steps are precise ... */
#define RUN_V        660            /* ... then it gathers speed while the direction is held */
#define WALK_ACCEL   36
#define RUN_ACCEL    8
#define GROUND_STOP  44             /* no direction held */
#define TURN_ACCEL   84             /* the other direction held: a short skid */
#define AIR_ACCEL    32
#define AIR_TURN     48
#define AIR_STOP     10             /* no direction held in the air: it keeps its flight */
#define JUMP_V       1270           /* 5 px a frame; ... */
#define JUMP_RUN     90             /* ... and up to this much more at a full run */
#define GRAV_HELD    49             /* rising, the button held: 4 cells and a bit */
#define GRAV_CUT     160            /* rising, the button let go: a small hop */
#define GRAV_FALL    78
#define FALL_V       1180
#define COYOTE       7              /* frames after a ledge when a jump still works */
#define JUMP_BUFFER  9              /* frames a press waits for the ground */
#define CORNER       5              /* px: a head at a corner slides round it */
#define STEP_UP      4              /* px: a lip is stepped onto */
#define STOMP_V      980            /* off a husk's head ... */
#define STOMP_HIGH   1370           /* ... the button held */
#define STOMP_DEPTH  11             /* px: feet this far into a head still count as a stomp */
#define BLOOM_V      1900           /* off a bounce blossom: 9 cells */
#define GLIDE_V      190            /* with the dandelion, the button held: this slowly down */
#define HURT_V       420            /* thrown back */
#define HURT_LOCK    14
#define HURT_SAFE    100            /* frames blinking, nothing hurts */
#define PETALS       3
#define CAN_FULL     25             /* dewdrops that give a petal back */
#define STILL_HELD   45             /* frames a direction held on through a fall is not taken yet: time to see where one is */
#define DIE_T        46             /* then the last checkpoint again */

/* ---- seeds, plants ------------------------------------------------------------------------------------------------------- */
enum { SEED_NONE, SEED_STALK, SEED_BLOOM, SEED_VINE };
#define GROW_V       4              /* px a frame */
#define STALK_H      5              /* cells, when the level gives no height (a ' in the mound's column) */
#define BLOOM_H      20             /* px */
#define LEAF_W       40             /* px, the stalk's top leaf */
#define LEAF_W2      28             /* ... those under it, one each LEAF_STEP px: the way up again */
#define LEAF_STEP    48
#define POD_BACK     150            /* frames until a pod has its seed again */
#define VINE_V       4              /* a vine grows sideways, the way the tapir looks: px a frame ... */
#define VINE_W       168            /* ... this long, from the mound's middle, if no wall stops it */

/* ---- world 2: water ---------------------------------------------------------------------------------------------------------- */
#define WATER_DY     3              /* px: the surface below the top of its row */
#define SPRING_T     24             /* frames before a spring can be pressed again */
#define SWIM_V       440
#define SWIM_ACCEL   26
#define SWIM_STOP    9
#define SWIM_UP      430            /* the jump held: up; ... */
#define SWIM_DOWN    190            /* ... let go: slowly down */
#define SWIM_DIVE    470            /* the pad's down: quickly down */
#define LEAP_V       1300           /* out of the water, a press at the surface */
#define SWIM_AT      9              /* px under the box's top: wet there, it swims */
#define LILY_W       44
/* ---- world 3: day and night ------------------------------------------------------------------------------------------------- */
#define BELL_T       20
/* ---- world 4: frost ---------------------------------------------------------------------------------------------------------- */
#define ICE_ACCEL    11             /* on frosted ground: slow to start, to turn, to stop */
#define ICE_TURN     17
#define ICE_STOP     5
#define THAW_T       34             /* frames on one cell and it is green (at once when the tapir has passed) */
#define MELT_T       46             /* an ice block under the tapir */
/* ---- world 5: rising air, the dust ------------------------------------------------------------------------------------------- */
#define DRAFT_V      340
#define DRAFT_GLIDE  640            /* with the dandelion open */
#define DUST_LEAD    250            /* px behind the tapir where the dust waits, and the farthest it falls back */

/* ---- powers --------------------------------------------------------------------------------------------------------------- */
enum { POW_NONE, POW_DANDELION, POW_WATER };
#define POWER_BACK   600
#define SHOT_V       1000
#define SHOT_GRAV    16
#define SHOT_T       34
#define SHOT_COOL    14

/* ---- husks ------------------------------------------------------------------------------------------------------------------ */
enum { F_BURR, F_HOPPER, F_THISTLE, F_WHIRLY, F_PITCHER, F_SKIPPER, F_CALTROP, F_MOTH, F_CONE, F_ICICLE, F_DIVER, F_COUNT };
#define FOE_NEAR     360            /* px: a husk sleeps until the tapir is this near */
#define BURR_V       130
#define THISTLE_V    84
#define HOP_WAIT     46
#define HOP_VX       300
#define HOP_VY       780
#define WHIRLY_BACK  200            /* frames until another one flies there */
#define PITCH_T      150            /* the pitcher's round: it leans back at PITCH_LEAN, spits at PITCH_SPIT */
#define PITCH_LEAN   84
#define PITCH_SPIT   120
#define PELLET_VX    330
#define PELLET_VY    760
#define PELLET_GRAV  30
#define SPRITE_POP   20
#define SKIPPER_V    150
#define CALTROP_V    190
#define MOTH_NEAR    170            /* px: by night it wakes */
#define MOTH_V       200
#define CONE_SEES    136            /* px, at its own height */
#define CONE_TUCK    34
#define CONE_V       640
#define CONE_DIZZY   110
#define DRIP_NEAR    22             /* px beside an icicle: it trembles, falls */
#define DRIP_T       28
#define DRIP_BACK    260
#define DIVE_NEAR    104
#define DIVE_T       30             /* it shivers ... */
#define DIVE_LONG    76             /* ... and swoops in a bow */

/* ---- the scenery that moves -------------------------------------------------------------------------------------------------- */
#define CRUMBLE_T    34             /* a dry leaf shakes, falls ... */
#define CRUMBLE_BACK 150            /* ... and is back */
#define PEACE        44             /* px round the start and a sapling where no husk walks */
#define PUFF_V       208            /* a drifting dandelion clock: 0.8 px a frame */
#define PUFF_WAIT    36
#define PUFF_RIDE    400            /* ... one that carries sideways: 1.6 px */
#define PUFF_SET     6              /* frames on it before it sets off */
#define PUFF_HOME    50             /* ... and left alone before it drifts home */
#define PUFF_W       60             /* catches a jump from a tap to the full hold (74 .. 132 px) */
#define GOAL_T       170            /* the old tree wakes */

/* ---- input: the bits world_step() reads ---------------------------------------------------------------------------------------- */
enum { IN_LEFT = 1, IN_RIGHT = 2, IN_JUMP = 4, IN_ACT = 8, IN_DOWN = 16 };

typedef struct spot { int16_t x, y; } spot;                     /* px */
typedef struct mound_def { uint8_t cx, cy, h; } mound_def;      /* the cell it lies in; how high a stalk grows (cells) */
typedef struct puff_def { int16_t x0, y0, x1, y1, dist; } puff_def;
typedef struct foe_def { int16_t x, y; uint8_t type; int16_t x1, y1; } foe_def; /* its box's middle, its feet; how far it goes (the caltrop) */
typedef struct level {
    uint8_t cell[LV_H][LV_W];
    uint8_t index[LV_H][LV_W];                                  /* a crumbling or a thorny cell's number; a hollow's (1 ..) */
    uint8_t pit[LV_W];                                          /* a column over a pit: the row of its rim, dark from there; else 255 */
    int16_t w, h;                                               /* cells */
    spot start, goal;                                           /* feet, in the middle of the cell */
    uint8_t has_goal, theme, boss, music;
    int16_t ndrops, nthorns;
    uint8_t nfoes, npods, nmounds, npuffs, ncrumble, nchecks, ngourds, npowers, ncalves, nhollows;
    spot drop[MAX_DROPS], calf[CALVES], check[MAX_CHECKS], gourd[MAX_GOURDS];
    spot pod[MAX_PODS], power[MAX_POWERS];
    uint8_t pod_type[MAX_PODS], power_type[MAX_POWERS], calf_set[CALVES];
    mound_def mound[MAX_MOUNDS];
    puff_def puff[MAX_PUFFS];
    foe_def foe[MAX_FOES];
    uint8_t crumble_cx[MAX_CRUMBLE][2];                         /* cx (two bytes), low first */
    uint8_t crumble_cy[MAX_CRUMBLE];
    spot boss_at;
    /* worlds 2 to 5 */
    uint8_t npools, nsprings, nlilies, nbells, night, frost;    /* night: it begins so; frost: all ground is slippery until walked on */
    uint8_t pool[LV_H][LV_W];                                   /* 1 + the basin a cell can be flooded from; 0 */
    int16_t pool_lo[MAX_POOLS], pool_hi[MAX_POOLS];             /* the surface (px): shut (or empty), and filled */
    spot spring[MAX_SPRINGS], lily[MAX_LILIES], bell[MAX_BELLS];
    uint8_t spring_pool[MAX_SPRINGS], lily_pool[MAX_LILIES];
    int16_t lily_floor[MAX_LILIES];
    uint16_t top[LV_H][LV_W];                                   /* 1 + the number of a frosted cell with air above it */
    int16_t chase, climb, haven;                                /* the dust's speed, from the left or from below; the column (row) where it ends, 0: none */
} level;

/* ---- the world: what changes (saved in states) ------------------------------------------------------------------------------------ */
typedef struct hero {
    int32_t x, y;                   /* its box's top left */
    int16_t vx, vy;
    int8_t face;
    uint8_t ground, coyote, buffer, rising, gliding, held;
    uint8_t petals, power, seed, can;                           /* can: the dewdrops gathered, 0 .. CAN_FULL */
    uint8_t safe_t, lock_t, dead_t, cool_t, heal_t;
    uint8_t wait_t;                 /* back again, the thumb still down from before: no step yet */
    uint8_t ride;                   /* 1 + a puff, or 64 + a plant that grows under it; 0 */
    uint8_t combo;                  /* husks popped without touching the ground */
    uint8_t swim, draft, on_t;      /* in the water; in rising air; frames on one frosted cell */
    uint8_t slip;                   /* on frost, on ice */
    /* for the picture only */
    uint8_t land_t, skid, act_t, plant_t;
    uint16_t run_d, still_t, air_t;
} hero;
typedef struct foe {
    int32_t x, y;
    int16_t vx, vy;
    uint8_t live, t, st;            /* live: 0 asleep, 1 up, 2 popped */
    int8_t dir;
    uint16_t clock;
} foe;
typedef struct plant { uint8_t type, still; int16_t h; int8_t dir; } plant;     /* h: px so far; dir: a vine's way */
typedef struct shot { int32_t x, y; int16_t vx, vy; uint8_t t; } shot;
typedef struct boss {
    int32_t x, y;                   /* its box's middle, its feet */
    int16_t vx, vy, turn;           /* turn: how far it rolled (px), the picture */
    uint8_t st, hp, rolls, flash;
    int8_t dir;
    uint16_t t;
    int16_t a, b;                   /* its own use */
} boss;
enum {
    EV_JUMP = 1, EV_LAND, EV_SKID, EV_STOMP, EV_POP, EV_HURT, EV_LOSE_POWER, EV_DEATH, EV_RESPAWN, EV_DROP, EV_HEAL, EV_CALF,
    EV_SEED, EV_PLANT, EV_GROWN, EV_BOUNCE, EV_CHECK, EV_GOAL, EV_POWER, EV_SHOT, EV_SPLASH, EV_CRUMBLE, EV_GOURD, EV_SPIT,
    EV_THORN_BLOOM, EV_GLIDE, EV_BONK, EV_BOSS_WAKE, EV_BOSS_ROLL, EV_BOSS_TURN, EV_BOSS_CRASH, EV_BOSS_HIT, EV_BOSS_OVER,
    EV_SPRING, EV_DIVE, EV_LEAP, EV_BELL, EV_MELT, EV_SHARD, EV_SLIDE, EV_SWOOP, EV_THAW, EV_DUST
};
typedef struct event { int16_t x, y; uint8_t kind, arg; } event;
typedef struct world {
    hero h;
    int32_t t;
    foe f[MAX_FOES];
    plant plants[MAX_MOUNDS];
    uint8_t pod_t[MAX_PODS];
    uint16_t power_t[MAX_POWERS];
    int16_t crumble[MAX_CRUMBLE];   /* 0 there, > 0 shaking, < 0 gone */
    uint8_t drop_got[MAX_DROPS / 8], thorn_wet[MAX_THORNS / 8];
    uint16_t gourd_got;
    uint8_t calf_got, check, check_seen;                        /* check: 1 + the checkpoint to go back to (0: the start) */
    uint16_t goal_t;
    uint8_t done;
    shot shots[MAX_SHOTS], pellets[MAX_PELLETS];
    int16_t puff_x[MAX_PUFFS], puff_y[MAX_PUFFS];
    int32_t puff_d[MAX_PUFFS];                                  /* a sideways one: how far from home, 1/256 px */
    int16_t puff_t[MAX_PUFFS];                                  /* ... frames ridden, or left alone */
    int16_t water[MAX_POOLS];       /* each basin's surface now */
    uint8_t filled, spring_on, spring_t[MAX_SPRINGS];           /* a bit a basin; a bit a spring stood on */
    int16_t lily_y[MAX_LILIES];
    uint8_t night, bell_t;
    uint16_t bell_on;
    uint8_t thaw[MAX_TOPS / 8];
    int32_t dust;                   /* its front (1/256 px) */
    uint16_t dust_t;                /* frames since it set off; 0: it waits */
    boss b;
    uint16_t drops, deaths;
    uint8_t nev;
    event ev[MAX_EVENTS];
} world;

/* level.c */
int  level_parse(const char *text, level *l, char *err, int errlen);         /* 0: ok */
/* world.c */
void world_start(world *w, const level *l, int calves_known);                /* the level from its start */
void world_step(world *w, const level *l, int input);
int  world_solid(const world *w, const level *l, int x, int y, int wd, int ht);     /* a box in the ground, in a shut door, in ice? */
int  world_blocks(const world *w, const level *l, int cx, int cy);            /* this cell, now */
int  world_wet(const world *w, const level *l, int x, int y);                 /* 1 + the basin whose water is here, 0 */
int  world_walks(const world *w, const level *l, int cx, int cy);             /* a leaf of the day (of the night) that holds now */
int  world_cell(const level *l, int cx, int cy);
int  world_support(const world *w, const level *l, int x, int feet);         /* the tapir's feet at this line: held up? */
uint32_t world_hash(const world *w);
void world_event(world *w, int kind, int x, int y, int arg);
void hero_hurt(world *w, int from_x);
void foe_pop(world *w, const level *l, int i, int arg);
int  thorn_live(const world *w, const level *l, int cx, int cy);
int  leaf_count(const plant *p);                                              /* a stalk's leaves; k = 0 the top one */
void leaf_box(const level *l, const world *w, int i, int k, int *x, int *y, int *wd);
/* boss.c: five of them (level.boss 1 .. 5). The first, the old burdock, a burr as big as a boulder. It rolls from wall to wall; only a stalk that has grown stops it: it runs
 * into it, breaks it and sits dizzy, its soft crown up. */
enum { B_SLEEP, B_WAKE, B_READY, B_ROLL, B_DIZZY, B_HIT, B_OVER };
#define BOSS_R       21             /* px */
#define BOSS_TOUCH   17             /* ... its thorns, when it hurts */
#define BOSS_HP      3
#define ARENA_W      20             /* cells: the arena, the level's last ones, walls included */
#define BOSS_WAKE_T  100
#define BOSS_DIZZY_T 170
#define BOSS_HIT_T   70
#define BOSS_OVER_T  150
void boss_start(world *w, const level *l);
void boss_step(world *w, const level *l, int in);
int  boss_spring(const world *w, const level *l, int i);                      /* does this spring work now? */

/* ---- the flow (main.c) ----------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_MAP, ST_PLAY, ST_CLEAR, ST_END };
#define FADE_T       14             /* frames: a change of scene, out; then in */
#define CLEAR_LOCK   40             /* the level's end panel takes a press from here */
#define MAP_STEP     3              /* cells between two levels on the map */
/* what the player has done (save RAM; levels numbered 0 .. LEVELS - 1) */
typedef struct progress {
    uint32_t best[LEVELS];          /* frames, 0: never finished */
    uint8_t calves[LEVELS];         /* found so far, a bit each */
    uint8_t done[LEVELS];
    uint8_t in, in_check;           /* a level under way: 1 + it, and the last sapling passed (1 ..); 0: none */
    uint32_t in_t;                  /* ... and its clock there */
    uint8_t last, ended;            /* where the tapir stands on the map; the game is done (its end was seen) */
} progress;
typedef struct map_state {
    int32_t x, y;                   /* the tapir on the map (feet), 1/256 px */
    uint8_t world, more;            /* the world seen (0 ..); the way on to the next one is open */
    uint8_t at, to, opened;         /* its level it stands at, walks to; the last one open to it */
    uint8_t spread;                 /* frames of the way to a level just opened turning green */
} map_state;

/* ---- the view: the camera, the touch controls (view.c) ------------------------------------------------------------------------------ */
#define DECK_H       196            /* a tall screen: lines for the thumbs, under the world */
#define TALL_LINES   620            /* ... the lines asked for: 257 to 320 columns on today's phones */
#define PAD_LEAD     18             /* px: the thumb's turning point follows it this far behind */
#define BTN_R        24
typedef struct view {
    int32_t x, y;                   /* the level's px (1/256) at the window's top left */
    int32_t off, mark, ty;          /* how far right of the window's left edge the tapir is; where it last pushed on; the height wanted */
    int8_t side;
} view;
typedef struct touchpad { int16_t pivot; int8_t slot, jslot, dir; uint8_t seen, jump, act; } touchpad;
int  view_x0(void);                 /* the world's window: the screen's columns x0 .. x1 - 1 seen, its lines */
int  view_x1(void);
int  view_h(int play);
void view_start(view *v, const level *l, const world *w);
void view_step(view *v, const level *l, const world *w);
void view_at(view *v, const level *l, int x, int feet, int snap, int play);  /* (the map, the title) */
int  touch_step(touchpad *t, int water);                                      /* the thumbs -> IN_ bits */
void touch_places(int *pad_x, int *pad_y, int *jump_x, int *jump_y, int *act_x, int *act_y);

/* ---- the picture (draw.c) --------------------------------------------------------------------------------------------------------------- */
typedef struct scene {
    int st, st_t, paused, lv;
    int fade;                       /* 0 clear .. FADE_T black */
    int new_best, idle, stuck;      /* idle, stuck: frames without a move, frames pushing against a wall (the hints) */
    int stop;                       /* the picture stands still (a hit) */
    const touchpad *touch;
    const progress *pg;
    const map_state *map;
    int calves;                     /* the end: how many walk behind it */
} scene;
void draw_init(void);
void draw_level(const level *l, const world *w, int keep);                    /* a level begins (keep: on a state's load) */
void draw_step(const level *l, const world *w, int st);                       /* one frame of what only the picture knows */
void draw_green(const level *l, int cx, int cy);                              /* this ground is awake */
void draw_frame(const level *l, const world *w, const view *v, const scene *s);
void draw_state(void);
int  draw_state_loaded(void);

/* sounds: their sample slots (main.c makes them) */
enum { SFX_JUMP, SFX_LAND, SFX_SKID, SFX_POP, SFX_HURT, SFX_LOSE, SFX_DEATH, SFX_DROP, SFX_HEAL, SFX_CALF, SFX_SEED, SFX_PLANT, SFX_BOUNCE,
       SFX_CHECK, SFX_POWER, SFX_SHOT, SFX_SPLASH, SFX_CRUMBLE, SFX_SPIT, SFX_THORN, SFX_BONK, SFX_CRASH, SFX_ROLL, SFX_GOAL, SFX_STEP,
       SFX_SPRING, SFX_BELL, SFX_SWOOP, SFX_COUNT, SFX_HOUSE = 32 };

#endif
