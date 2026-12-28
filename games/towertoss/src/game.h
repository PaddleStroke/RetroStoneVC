/*
 * Gibbon Gongs: what the files share. phys.c the tumbling boxes, play.c the rules, bot.c the test player, levels.h the
 * levels (tools/levels.py), canvas.c the turned boxes' pictures, draw.c the video, main.c the flow. Integers only.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
 */
#ifndef TOWERTOSS_GAME_H
#define TOWERTOSS_GAME_H

#include "rs.h"
#include "phys.h"

#define SEC         60
#define GROUND_Y    204                 /* stage px */
#define HAND_X      70                  /* where the fruit leaves the hand */
#define HAND_Y      92
#define GRAVITY     (TT_VONE / 10)
#define GONGS       5
#define FRUITS      6                   /* the most a level gives */
#define TRAIL       64                  /* dots of the last throw */
#define TRAIL_EACH  3                   /* frames between two */
#define FX          28

/* materials: what a box is made of */
enum { M_BAMBOO, M_WOOD, M_STONE, M_CLAY, M_GONG, M_ICE, M_BOULDER, M_BEAM, M_COUNT };         /* a boulder is round; a beam is fixed */
#define M_LAND      M_COUNT             /* the ground and what grows out of it: drawn with the scene */
#define M_FRUIT     (M_COUNT + 1)
/* the places: each has its own ground, trees, hills and light (draw.c, tools/make_art.py) */
enum { PL_JUNGLE, PL_HARBOUR, PL_SNOW, PL_CANYON, PL_AUTUMN, PL_SKY, PLACES };
#define PER_PLACE   6                   /* levels, one row of the map */
/* fruits: what is thrown, and what a tap in flight does */
enum { F_COCO, F_STAR, F_DURIAN, F_COUNT };     /* drops like a stone; hops once more; bursts */

/* the aim: the angle in quarters of a degree above the horizon, the strength in 1 .. 100 */
#define ANG(d)      ((d) * 4)
#define ANG_MIN     ANG(-40)
#define ANG_MAX     ANG(85)
#define ANG_START   ANG(30)
#define POW_START   60
#define PULL_FULL   96                  /* px of finger for full strength: 2 cm on a phone, a thumb's way */
#define PULL_DEAD   12                  /* ... for none: letting go there throws nothing */

enum { PH_AIM, PH_SWING, PH_FLY, PH_WON, PH_LOST };
#define SWING_T     6                   /* from letting go to the fruit in the air */
#define TAP_AFTER   40                  /* a tap still counts so long after the first touch */
#define NEXT_T      130                 /* the next fruit, so long after it at most */
#define LAST_T      420                 /* the last one gets so long */
#define END_T       70                  /* the last gong rings out before the panel */

/* what happened in this frame (sounds, fx) */
#define EV_THROW    0x0001
#define EV_RING     0x0002
#define EV_BREAK    0x0004
#define EV_KNOCK    0x0008
#define EV_DIVE     0x0010
#define EV_HOP      0x0020
#define EV_BURST    0x0040
#define EV_STAR     0x0080              /* a star is lost */
#define EV_WON      0x0100
#define EV_LOST     0x0200
#define EV_NEXT     0x0400              /* the next fruit is in the hand */
#define EV_SNAP     0x0800              /* a rope is cut */
#define EV_SPLASH   0x1000

enum { FX_NONE, FX_SHARD, FX_DUST, FX_WAVE, FX_BURST, FX_LEAF };
typedef struct tt_fx { uint8_t kind, look, t, life; int32_t x, y, vx, vy; } tt_fx;      /* Q8 px */

/* a box or ball: its middle and its foot (stage px; above the ground), its size; turned by a degrees; hinge: it turns about its
 * middle, on a stand so high (0: it does not) */
typedef struct tt_item { uint8_t m; int16_t x, y; uint8_t w, h; int8_t a; uint8_t hinge; } tt_item;
typedef struct tt_land { int16_t x0, x1, top, h; } tt_land;      /* fixed ground: stage px, its top above the ground, how thick */
typedef struct tt_tie { uint8_t a, b; int16_t ax, ay, bx, by; } tt_tie;        /* a rope from item a (SKY: from a place) to item b: its ends, stage px */
#define SKY         255
typedef struct tt_level {
    const tt_item *it;
    const tt_land *land;
    const tt_tie *tie;
    uint8_t n, nl, nt, place, par, fruits[FRUITS], nf;
} tt_level;

typedef struct tt_input { int16_t ang, pow; uint8_t pulling, let_go, tap; } tt_input;

typedef struct tt_world {
    tt_phys P;
    int level, phase, pt, t;            /* frames in the phase, in all */
    int used;                           /* fruits thrown */
    int first;                          /* the body of the level's first item */
    int ball, fruit, tapped, touched, touch_t;                  /* the one in flight: its body (-1: none) */
    int ang, pow, pulling;              /* the aim */
    int gongs, rung;                    /* how many, which (bits) */
    int16_t gong[GONGS];                /* their bodies (-1: gone) */
    int32_t gong_y[GONGS];              /* where they slept, Q16 */
    int16_t ring_t[GONGS];              /* frames since each rang */
    int last_ring;
    int broken;                         /* clay, in all */
    int stars;                          /* at the end */
    int16_t tx[TRAIL], ty[TRAIL];       /* the last throw's way, px */
    int nt, tap_dot;                    /* ... its dots; the one where it was tapped (-1: none) */
    tt_fx fx[FX];
    int ev, ev_x, knock;                /* knock: how hard, Q8 */
    int knock_wait;
    uint32_t rnd;
} tt_world;

int  tt_level_count(void);
const tt_level *tt_level_get(int i);
void tt_world_init(tt_world *w, int level);                     /* built, and settled */
void tt_world_step(tt_world *w, const tt_input *in);
void tt_launch_speed(int ang, int pow, int32_t *vx, int32_t *vy);       /* Q20 px a frame */
int  tt_aim_of(int dx, int dy, int *ang, int *pow);              /* a pull of the finger; 0: too short, nothing */
int  tt_stars_now(const tt_world *w);                            /* the stars it would give if it were won now */
int  tt_fruit_radius(int fruit);
int  tt_tap_helps(const tt_world *w);                            /* a tap now wakes a gong that this throw would miss */
int  tt_solid(int place);                                        /* its ground: 1, or 0: water, clouds: things fall through */

/* the test player */
typedef struct tt_bot { int wait, tried, tap_at, best; int16_t ang, pow, tap; uint32_t s; } tt_bot;
typedef struct tt_shot { int16_t ang, pow, tap; } tt_shot;       /* tap: frames after it left the hand, 0: never */
void tt_bot_init(tt_bot *b, uint32_t seed);
void tt_bot_decide(tt_bot *b, const tt_world *w, int skill, tt_input *in);
tt_shot tt_bot_guess(uint32_t *s);
int  tt_bot_try(const tt_world *w, tt_shot s, tt_world *end);    /* plays it out on a copy: how good it is */
tt_shot tt_bot_shake(tt_shot s, uint32_t *rnd);                  /* a hand's errors */

/* canvas.c: the boxes, drawn into tiles */
void tt_canvas_init(int vram, int layer, int pal);
int  tt_canvas_draw(const tt_world *w, int trail);               /* returns the tiles used; what found no tile: tt_canvas_lost */
void tt_canvas_clear(void);
void tt_canvas_state(void);
extern int tt_canvas_lost, tt_canvas_top;

/* draw.c */
enum { ST_TITLE, ST_MAP, ST_PLAY, ST_OVER };
typedef struct tt_view {
    int st, st_t, total, paused, touch, learn, pick, open;       /* total: the stars; learn: bits still to be shown */
    int medal, new_best;
    const uint8_t *stars;                                        /* of each level */
    int part;                                                    /* the world is slowed down: so many LEARN_SLOWths of the next step */
} tt_view;
#define LEARN_PULL  1
#define LEARN_TAP(f) (2 << (f))
#define LEARN_SLOW  8                   /* so much slower goes the world while a hand shows a fruit's trick ... */
#define LEARN_LONG  88                  /* ... for so many frames at most in a throw (a multiple of it) ... */
#define LEARN_TIMES 3                   /* ... and in so many throws of each fruit: who does not want it plays on undisturbed */
void tt_draw_init(void);
void tt_draw_frame(const tt_world *w, const tt_view *v);
int  tt_draw_tap(int st, int x, int y, int won);                 /* what is under a finger: the map: level + 1; the panel and the pause
                                                                  * (ST_PLAY, 1): 1..; play (ST_PLAY, 0): 1 on "again" */
void tt_draw_state(void);
void tt_draw_state_loaded(void);
#define MEDAL_STARS {12, 36, 66, 96}
#define RETRY_LOCK  36
#define BOT_START   90
enum { SFX_THROW, SFX_GONG, SFX_KNOCK, SFX_BREAK, SFX_DIVE, SFX_HOP, SFX_BURST, SFX_STARLOST, SFX_CREAK, SFX_STAR, SFX_SAD, SFX_HOUSE };

#endif
