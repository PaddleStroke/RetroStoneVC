/*
 * Ember Puck (id puckduel): the rules and the table's physics (no SDL). Table hockey for two on one phone, in real
 * time: each player holds a mallet on their own half and knocks the puck into the other's goal; first to seven. The
 * puck is an ember: each time it changes hands it glows hotter and may go faster (heat), until somebody lets it in.
 * Four tables: plain; two bumpers on the middle line; a hill (the middle is its crest: the puck rolls back to
 * whoever hits it too softly); goals that slide from side to side.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The table: PD_W x PD_H, x to the right, y down, in thousandths of its width; seat 0 keeps the goal at the bottom
 * (y = PD_H), seat 1 the one at the top. pd_step() is one step of 1/PD_HZ second: hands, bots, mallets, puck, always
 * the same from the same position (the whole of it is pd_pos: a match kept is that, word for word, pd_write). Within
 * a step everything moves in parts shorter than PD_PART, far less than any radius: nothing passes through anything.
 *
 * The script (pd_script; the screen's --moves, the tests), words apart:
 *   b1m        seat 1 is the device's, level e, m or h (b1p: a person's)
 *   go         the puck in play at once
 *   k500,800,0,-900   the puck there, at that speed (thousandths a second)
 *   p0:500,1300       seat 0's hand there, down; u0 lifted
 *   s3-5       the score            h7   the heat
 *   r2500      2500 ms go by
 *   =...       a position kept (pd_write)
 */
#ifndef PUCKDUEL_H
#define PUCKDUEL_H

#include <stdint.h>

#define PD_HZ 240
#define PD_W 1000.0f
#define PD_H 1600.0f
#define PD_CORNER 150.0f                        /* the table's rounded corners */
#define PD_PUCK 45.0f                           /* the puck's radius, a mallet's, a bumper's */
#define PD_MALLET 80.0f
#define PD_BUMPER 58.0f
#define PD_GOAL 210.0f                          /* half a goal's mouth */
#define PD_SLIDE 140.0f                         /* a sliding goal: this far either way, there and back in PD_SLIDE_S */
#define PD_SLIDE_S 5.2f
#define PD_WINS 7
#define PD_HEAT 20                              /* the hottest the puck gets: two good players miss it at last */
#define PD_GLOW 10                              /* it glows its brightest from here on */
#define PD_PART 6.0f
#define PD_FOLLOW 0.45f                         /* a mallet goes that part of the way to the hand each step */
#define PD_COUNT_ON 100                         /* the three lamps before the puck is in play: steps a lamp */
#define PD_GOAL_ON 400                          /* a goal's cheer, steps */
#define PD_HOP_ON 110                           /* the puck hopping over */
#define PD_BURN (8 * PD_HZ)                     /* so long on one half, and it does */
#define PD_BURN_SOON (5 * PD_HZ)                /* it starts to warn */

enum { PD_PLAIN, PD_BUMPERS, PD_HILL, PD_SLIDING, PD_TABLES };
enum { PD_READY,                                /* waits for a hand of each person (a new match, one come back to) */
       PD_COUNT, PD_PLAY, PD_SCORED, PD_HOP, PD_OVER };
enum { PD_PERSON = -1 };                        /* a seat's level: a person's; else AI_EASY.. (ai.h) */

typedef struct {                                /* four-byte fields only (pd_write) */
    float x, y, vx, vy;                         /* the mallet; its speed, smoothed: what a hit gives */
    float tx, ty;                               /* where the hand wants it */
    int32_t held;
} pd_mallet;

typedef struct {                                /* a bot's mind (puckduel_bot.c), in its own frame */
    int32_t level, next, age, late;             /* the steps to its next look; the sight in use, how old; dazed */
    float sx, sy, svx, svy;                     /* the puck as it knows it */
    float nx, ny, nvx, nvy;                     /* as just seen, not understood yet */
    float hvx, hvy;                             /* its hand's speed */
    float miss, aim, tilt;                      /* this shot's errors: where it waits, where it aims */
    int32_t bank, stuck, off;                   /* stuck: it leans on the puck, since when; off: it steps back */
} pd_mind;

typedef struct {
    int32_t table, phase, timer, score[2];
    int32_t scorer, serve;                      /* the last goal's; who gets the puck next */
    int32_t last_hit, heat, best;               /* who hit it last (-1); the exchanges since the face-off; the longest */
    int32_t side, side_t;                       /* the half the puck is on, since how long */
    int32_t clock;                              /* the steps played (the sliding goals) */
    uint32_t rng;
    float px, py, pvx, pvy;                     /* the puck */
    float fx, fy;                               /* where it hopped from */
    pd_mallet m[2];
    pd_mind b[2];
} pd_pos;

enum { PD_E_HIT, PD_E_WALL, PD_E_BUMP, PD_E_GOAL, PD_E_LAMP, PD_E_GO, PD_E_HOP, PD_E_LAND };
typedef struct {
    int kind, who, at;                          /* a seat, a bumper, a lamp; the tick (pd_game.tick) */
    float x, y, nx, ny, force;                  /* where, the way it sends the puck, how hard (its change of speed) */
} pd_event;
#define PD_EVENTS 32

typedef struct pd_game {
    pd_pos p;
    int tick;                                   /* every step ever: the screen's clock for its lights */
    void (*brain)(struct pd_game *g, int seat); /* the bots' (pd_brain); NULL: nobody there */
    pd_event ev[PD_EVENTS];                     /* what happened, oldest first: the screen takes them (nev = 0) */
    int nev, hit_at[2];                         /* hit_at: each mallet's last hit told */
} pd_game;

void pd_new(pd_game *g, int table, uint32_t seed, unsigned bots);   /* bots: the seats the device plays (bit n) */
void pd_step(pd_game *g);
void pd_hand(pd_game *g, int seat, float x, float y);   /* a person's hand, down there */
void pd_lift(pd_game *g, int seat);
void pd_pause(pd_game *g);                      /* the match left: it waits for the hands again */
static inline int pd_winner(const pd_pos *p) { return p->score[0] >= PD_WINS ? 0 : p->score[1] >= PD_WINS ? 1 : -1; }
float pd_goal_x(const pd_pos *p, int seat);     /* the middle of that seat's goal, now */
int  pd_bumper(int table, int i, float *x, float *y);   /* bumper i of that table; 0: no such one */
float pd_slope(float y);                        /* the hill's pull there, -1..1 */
float pd_vmax(const pd_pos *p);                 /* the puck's top speed, for its heat */
static inline float pd_glow(const pd_pos *p) { return p->heat < PD_GLOW ? (float)p->heat / PD_GLOW : 1; }   /* 0..1 */
uint32_t pd_rand(pd_pos *p);
static inline float pd_rnd(pd_pos *p) { return (float)(pd_rand(p) >> 8) / 16777216.0f; }   /* 0..1 */

int  pd_write(const pd_pos *p, char *out, int cap);   /* the position in letters; its length, 0: no room */
int  pd_read(pd_pos *p, const char *s);         /* 0: not one (p as it was) */
int  pd_script(pd_game *g, const char *s);

/* the bot (puckduel_bot.c): how well a hand plays; the levels', and any other for the tests */
typedef struct {
    float see;                                  /* seconds between two looks, and to understand each */
    float move, strike, pull;                   /* its speeds, its acceleration */
    float aim, miss, daze;                      /* degrees off, how far off it waits, how often it is caught out */
    float bank;                                 /* how often it plays off the side */
    int   bounces;                              /* 1: it foresees them; 2: it looks where the other isn't */
} pd_skill;
extern const pd_skill pd_skills[3];
void pd_think(pd_game *g, int seat, const pd_skill *s);
void pd_brain(pd_game *g, int seat);            /* pd_think at the seat's level */

/* the shell's bot (bots.h): the worker only tells the seat's level ("b1m"), the match itself runs the hand */
int  puckduel_show(const char *move);
int  puckduel_unknown(void);                    /* a seat of the device's whose level the match has not heard; -1 */

#endif
