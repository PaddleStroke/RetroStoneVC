/*
 * Pinball Pond: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE.
 *
 * ball.c moves the balls and the flippers (integers only, 16 small steps a frame), play.c is the game's rules (no drawing,
 * no sound: deterministic, testable alone: tests/test_rules.c), table.h the table's shape (made by tools/table.py), bot.c
 * the test hook's players; draw.c is the video, main.c the flow (the title with the players joining, play, game over),
 * input, sound, save RAM, options and save states. The house style kit is games/common (docs/art-direction.md).
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"

#define MAX_PLAYERS 4                   /* the house kit's HU_MAX_PLAYERS; they play in turn */
#define SEC         60                  /* frames */
#define ONE         65536               /* one pixel (Q16) */
#define PX(n)       ((int32_t)((n) * 65536.0))          /* a constant in pixels (worked out by the compiler) */

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
/* the ball. Speeds are px per frame (Q16); a frame is SUB steps, so that a ball never moves more than 3/4 px at once */
#define SUB           16
#define GRAVITY       PX(0.098)
#define SPEED_MAX     PX(11)
#define DRAG_SHIFT    9                 /* a frame takes 1/512 of the speed */
#define BOUNCE_WALL   PX(0.42)          /* the part of the speed a bounce gives back */
#define BOUNCE_POST   PX(0.55)
#define BOUNCE_FLIP   PX(0.38)          /* a flipper that does not move */
#define BOUNCE_REST   PX(0.55)          /* a touch slower than this does not bounce at all: the ball rolls, or rests */
#define RUB           PX(0.02)          /* what a bounce takes from the speed along the wall */
#ifndef GRIP
#define GRIP          PX(0.060)         /* a moving flipper's rubber holds the ball back along it, each step */
#endif
#define KICK_FROG     PX(5.2)           /* the speed a frog, a sling, a berry give at least */
#define KICK_SLING    PX(4.6)
#define SLING_HIT     PX(1.1)           /* a softer touch does not fire the sling */
#define KICK_HERON    PX(3.4)
#ifndef ROLL
#define ROLL          PX(0.080)         /* rolling down to a flipper, and on it, the ball is held back: time to aim */
#endif
/* the flippers: FLIP_STEPS (48) small steps from rest to up, UP_STEPS of them in one step of the ball: 3 frames */
#define FLIP_UP_RATE  1                 /* steps up in a step of the ball */
#define FLIP_DOWN_DIV 2                 /* ... and one step down in this many */
/* a flip takes strength from its flipper, rest gives it back: beaten without a pause it is slow and weak */
#define FORCE_FLIP    100               /* of 256: what a flip takes */
#define FORCE_BACK    4                 /* what a frame of rest gives back: the button up, or held still for FORCE_STILL */
#define FORCE_STILL   20                /* (a ball caught on a raised flipper: careful play, it rests too) */
#define FORCE_LOW     70                /* the weakest flip */
#define FORCE_FULL    (256 - FORCE_FLIP)        /* rested as much as this it is as strong as ever: the second of two quick flips is a whole one */
#define FORCE_TIRED   130               /* less rested than this: it looks tired, and a flip now is a weak one */
#define HELP_R        PX(16)            /* a shot that would pass this close to the middle of a lane's mouth ... */
#ifndef HELP
#define HELP          PX(0.55)          /* ... is bent this part of the way to it */
#endif
#ifndef HELP_GOAL
#define HELP_GOAL_R   PX(26)            /* the heron awake, its whirlpool: the middle is a narrow shot, the help is larger */
#define HELP_GOAL     PX(0.75)
#endif
/* the launch: held longer, it goes farther (it always reaches the top) */
#define LAUNCH_LO     PX(9.35)
#define LAUNCH_HI     PX(10.7)
#define POWER_T       48

/* one ball a run; what gives it back is seen on the table before it is needed: the leaf over the carp's
 * mouth, the froglets in the side lanes */
#define SAVE_T        (20 * SEC)        /* after the launch a leaf lies over the carp's mouth: the ball bounces back up ... */
#define SAVES         3                 /* ... so many times */
#define LEAF_Y        420               /* the ball lands on the leaf here, within LEAF_W of its middle */
#define LEAF_W        34
#define LEAF_FLY      36                /* frames a leaf that was won takes to get there (the picture's) */
/* the lilies (bits: the 3rd, 6th ... that is open) that give one, by the round: fewer later, none from the fourth on */
#define LEAF_LILIES   {1 << 3 | 1 << 6, 1 << 3 | 1 << 6, 1 << 6}
#define LEAF_BLINK    (2 * SEC)         /* ... and blinks before it sinks */
#define KICK_Y        378               /* a froglet in a side lane throws the ball up again, once; a loop on its side brings it back */
#define KICK_V        PX(7.6)
#define SAVE_GRACE    SEC               /* ... and it still does so for this long after the leaf has gone */
#define SAVE_MULTI    (12 * SEC)
#define SAVE_SPIT     (3 * SEC)         /* ... and once more within this, if the ball it spat out comes straight back */
#define SPIT_V        PX(8.6)
#define SPIT_T        26                /* the ball lies this long on the leaf */
#define END_WAIT      64                /* frames between an eaten ball and the results (or the next player) */

#define LILY_COUNT    6
#define FIRST_OPEN    (1 << 4 | 1 << 5)                 /* the first round begins with the two lowest (the hardest to reach) in flower */
#define HERON_HITS(r) ((r) < 4 ? 1 + (r) : 5)           /* to send the heron away, in round r (1, 2 ...) */
#define MULTI_BALLS   3
#define POOL_WAIT     46                /* the whirlpool keeps the ball, then gives three back */
#define POOL_GAP      26                /* frames between two of them */
#define LOG_WAIT      38                /* under water, from the log to the right flipper's lane */
#define LOGS_LEAF     4                 /* this many logs: a leaf for the carp's mouth; again after LOGS_MORE and every LOGS_MORE from there */
#define LOGS_MORE     12
#define FROGS_GOLD    24                /* frogs hit until they turn golden */
#define GOLD_T        (10 * SEC)
#define MULT_MAX      4
#define BERRY_BACK    (6 * SEC)         /* the three berries grow again */
#define STILL_T       100               /* a ball that has not moved for this long: a wave pushes it */

/* points, times the multiplier (the top lanes) */
#define PTS_FROG      5
#define PTS_GOLD      25
#define PTS_SLING     2
#define PTS_LILY      30
#define PTS_LILIES    100
#define PTS_LANE      10
#define PTS_LANES     50
#define PTS_ORBIT     40
#define PTS_LOG       50
#define PTS_BERRY     15
#define PTS_BERRIES   60
#define PTS_SNORE     3
#define PTS_HERON     100
#define PTS_AWAY      200
#define PTS_POOL      200
#define PTS_JACKPOT   100               /* times the round */
#define PTS_SUPER     400               /* times the round */

#define RETRY_LOCK    36                /* frames the results ignore the button (no accidental retry) */
#define BOT_START     20                /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {1500, 5000, 15000, 40000}         /* bronze, silver, gold, pearl (DESIGN.md "Balance") */
#define SCORE_MAX     999999

#define ZOOM_H        544               /* a phone held upright: the lines asked for: the whole table (DESIGN.md) */

/* ---- the world ---------------------------------------------------------------------------------------------------- */
#define BALLS 3
enum ball_state { B_OFF, B_LANE, B_PLAY, B_LOG, B_POOL, B_MOUTH, B_SPIT, B_GULP };
typedef struct ball {
    int state, t;               /* state, frames in it */
    int32_t x, y, vx, vy;       /* Q16: px, px per frame */
    int32_t px, py;             /* where it was at the last look (sensors, STILL_T) */
    int on;                     /* it rolled on a flipper or on the way to one in the last frame (ROLL) */
    int shot;                   /* a flipper has just thrown it (ball.c help_shot) */
    int still, tries;
    int32_t roll_x, roll_y;     /* how far it has rolled (the picture) */
} ball;

enum quest_phase { Q_LILIES, Q_HERON, Q_POOL, Q_MULTI };
/* a player's own game: it waits for him while the others play */
typedef struct seat {
    int score, out;             /* out: its ball is eaten, its run is over */
    int round, phase;           /* 1.., Q_* */
    int lilies;                 /* bits: the flowers open */
    int hits;                   /* the heron's */
    int jackpots;               /* bits: the shots that have paid in this multi-ball */
    int logs, frogs, berries;   /* counts; the berries that are down (bits) */
    int leaf;                   /* won in play: a leaf over the carp's mouth, for one fall */
    int guards;                 /* bits: the froglets in their side lanes (left, right) */
    int lanes, mult;            /* this ball's */
} seat;

typedef struct pop { int n, x, y, t; } pop;     /* the points that rise from where they were won */
#define POPS 6

typedef struct world {
    ball b[BALLS];
    int players, cur, t;
    seat s[MAX_PLAYERS];
    int flip[2], up[2];         /* the flippers' step 0 .. FLIP_STEPS, the button */
    int rested[2], force[2];    /* how rested each is (0 .. 256); the strength of its last flip */
    int climb[2];               /* a weak one's way up between two steps (Q8) */
    int held[2];                /* frames the button has been held */
    int fresh;                  /* the buttons were let go since the ball came into the lane */
    int power, launched;        /* the launch: frames held; frames since the last one */
    int save_t, saves;          /* the carp gives balls back for this long (SAVE_GRACE of it hidden), this many */
    int multi_left, multi_t;    /* balls the whirlpool still has to give back, when */
    int end_t, over;            /* frames since the ball was eaten; everybody's is */
    int gold_t, berry_t;
    int leaf_x, leaf_y;         /* where the last leaf was won */
    int heron_x, heron_dir;     /* Q8 */
    int frog_t[3], sling_t[2], lily_t[LILY_COUNT], lane_t[3], heron_t, log_t, leaf_t, guard_t[2], orbit_t[2], berry_hit_t[3], carp_t;
    int carp;                   /* what it does: CARP_* */
    pop p[POPS];
    int pop_i;
    rs_rng rng;
    uint32_t seed;
    int ev;                     /* EV_* of the last frame */
    int ev_x;                   /* the last one's place (the sound's pan) */
    int waves, escapes;         /* a ball that had to be pushed; one that left the table (tests: never) */
    int drains, saved, kicks, multis;          /* counts (tests, the balance) */
} world;
enum { CARP_WAIT, CARP_GULP, CARP_SPIT };
enum { EV_FLIP = 1, EV_FROG = 2, EV_SLING = 4, EV_LILY = 8, EV_WAKE = 16, EV_HERON = 32, EV_AWAY = 64, EV_POOL = 128,
       EV_MULTI = 256, EV_JACKPOT = 512, EV_SUPER = 1024, EV_LOG = 2048, EV_OUT = 4096, EV_BERRY = 8192, EV_LEAF = 1 << 14,
       EV_LANE = 1 << 15, EV_LANES = 1 << 16, EV_ORBIT = 1 << 17, EV_GULP = 1 << 18, EV_SPIT = 1 << 19, EV_LAUNCH = 1 << 20,
       EV_GUARD = 1 << 21, EV_GOLD = 1 << 22, EV_KNOCK = 1 << 23, EV_TURN = 1 << 24, EV_OVER = 1 << 25, EV_WAVE = 1 << 26,
       EV_SNORE = 1 << 27, EV_DAWN = 1 << 28, EV_BALL = 1 << 29, EV_KICK = 1 << 30 };

typedef struct input { int l, r; } input;       /* the two flipper buttons, held */

/* ---- ball.c: what moves -------------------------------------------------------------------------------------------- */
void balls_step(world *w);                      /* one frame: SUB steps of the flippers and the balls */
int32_t fx_mul(int32_t a, int32_t b);           /* Q16 */
uint32_t isqrt64(uint64_t v);
/* what a ball touched, told to play.c (n: which one; hard: the speed it came in with, Q16) */
enum { HIT_WALL, HIT_SLING, HIT_FROG, HIT_BERRY, HIT_HERON };
void on_hit(world *w, ball *b, int what, int n, int32_t hard);
void on_look(world *w, ball *b);                /* four times a frame: the places a ball passes over */

/* ---- play.c: the rules ---------------------------------------------------------------------------------------------- */
void world_init(world *w, int players, uint32_t seed);
void world_step(world *w, const input *in);
int  balls_out(const world *w);                 /* balls that are not eaten */
int  heron_awake(const world *w);
int  leaf_left(const world *w);                 /* frames the leaf still lies over the carp's mouth (0: none, 9999: until a fall) */
int  sky_of(const world *w);                    /* the hour: 0 morning, more with every step of the quest */

/* ---- bot.c: the test hook ----------------------------------------------------------------------------------------- */
#define BOT_LEVELS 3            /* 0: a first-time player, 1: a good one, 2: a very good one */
typedef struct bot { int hold[2], wait[2], aim[2], late[2], hold_it[2], launch; rs_rng rng; } bot;
void bot_init(bot *b, uint32_t seed);
void bot_decide(bot *b, const world *w, int level, input *in);

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_OVER };            /* no "get ready": the title is the only menu */
typedef struct view {
    int st, st_t, best, new_best, paused;
    int touch;                  /* the hints for a finger, not for a pad */
    int learn;                  /* bits: the flippers not used yet (a hand, or the button, shows where) */
    int couch;                  /* players on this phone or this pad: they join on the title without a pad of theirs */
} view;
void draw_init(void);
void draw_frame(const world *w, const view *v);
int  draw_title_tap(int x, int y);              /* a tap on the title (stage px): 1 play, 2 one more player here */
void draw_state(void);
void draw_state_loaded(void);                   /* after a state saved on a screen of another size */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_FLIP, SFX_FROG, SFX_SLING, SFX_LILY, SFX_SQUAWK, SFX_WHIRL, SFX_LOG, SFX_GULP, SFX_SPIT, SFX_LAUNCH, SFX_BERRY,
       SFX_KNOCK, SFX_JACKPOT, SFX_RUSH, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
