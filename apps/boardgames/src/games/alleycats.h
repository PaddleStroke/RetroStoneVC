/*
 * Midnight Mackerel (alleycats), an original duel for two: two tomcats, one fish market, both plan their steps in
 * secret, then the night plays out. The rules. No SDL, no chance.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The market is 5 squares by 7, the cats' doorsteps across from each other. Each round both cats plan three steps:
 *   run     to the next square (up, right, down, left);
 *   jump    two squares straight on, over anything; with a fish in the mouth it is only a run;
 *   shove   the cat on one of the four squares next to him;
 *   hide    under his box.
 * Then both plans are played together, a step at a time; in each step paws come before feet:
 *   1. the shoves. The shoved cat loses his step, drops his fish and is thrown a square back; a wall, a crate or the
 *      other's doorstep behind him: he stays where he is and keeps his fish. A cat in his box feels nothing and the
 *      one who shoved it is dizzy: his next step is lost (the next round's first one, after a third step).
 *   2. the runs and the jumps, at the same time. Two cats after the same square bump: both stay. A cat who runs at one
 *      who stays changes places with him, head on they pass each other: nobody bars the way (but on a doorstep, which
 *      only its own cat enters). A jump needs a free square; so does a run a square without crate or wall: else he
 *      bumps and stays.
 *   3. a cat with nothing in his mouth takes the fish he stands on; a fish carried to the cat's own doorstep is home.
 * A cat keeps to his plan wherever he has been thrown. Three fish home (two in the short game) and more than the other
 * wins at once: both there in the same step, the next one home wins (there are seven fish, or five: never level at the
 * end). At dawn, after so many rounds, the most fish wins, one in the mouth counted as home; level: a draw.
 * Notation (script; the screenshots and the tests): a plan a word, the player's letter and three steps: "aUur": u r d l
 * a run (up is player 0's far side, for both), U R D L a jump, x shove, h hide; - the first step of a dizzy cat.
 */
#ifndef ALLEYCATS_H
#define ALLEYCATS_H

#include <stdint.h>

#define AC_W 5
#define AC_H 7
#define AC_CELLS (AC_W * AC_H)
#define AC_STEPS 3
#define AC_FISH 7
#define AC_ROUNDS 15                            /* the longest night */
#define AC_PLANS 1000                           /* a cat's plans, at most */

enum { AC_MARKET, AC_YARD, AC_SHORT, AC_VARIANTS };
/* a step: a run or a jump + its way (0 up, 1 right, 2 down, 3 left) */
enum { AC_NONE, AC_RUN = 1, AC_JUMP = 5, AC_SHOVE = 9, AC_HIDE = 10, AC_ACTS = 11 };
#define AC_IS_RUN(a) ((a) >= AC_RUN && (a) < AC_JUMP)
#define AC_IS_JUMP(a) ((a) >= AC_JUMP && (a) < AC_SHOVE)
#define AC_WAY(a) (((a) - 1) & 3)
/* where a fish is: a square, or */
enum { AC_AT_HOME0 = 100, AC_AT_HOME1, AC_IN_MOUTH0, AC_IN_MOUTH1, AC_NO_FISH = 127 };

typedef struct {
    uint8_t cat[2];                             /* the cats' squares */
    uint8_t dizzy[2];                           /* 1: the next step is lost */
    uint8_t score[2];
    uint8_t fish[AC_FISH];
} ac_pos;

typedef struct {
    const char *rows[AC_H];                     /* # a crate, f a fish, A and B the doorsteps */
    uint8_t win, rounds;                        /* the fish to bring home; dawn */
} ac_def;

typedef struct {
    uint8_t home[2], start[AC_FISH], nfish, win, rounds;
    uint8_t crate[AC_CELLS];
    int8_t next[2][AC_CELLS][4];                /* the square that way for that cat: -1 he can't go there */
} ac_map;

/* what became of a cat in a step (bits) */
enum { AC_LOST = 1, AC_SHOVED = 2, AC_BRACED = 4, AC_DROPPED = 8, AC_BOXED = 16, AC_HIT = 32, AC_MISSED = 64,
       AC_BUMPED = 128, AC_BLOCKED = 256, AC_HEAVY = 512, AC_TOOK = 1024, AC_HOME = 2048,
       AC_PASSED = 4096 };
typedef struct {
    uint8_t act[2];                             /* as planned */
    uint8_t from[2], to[2];
    int8_t aim[2];                              /* the square a run or a jump was after (-1: off the board) */
    uint16_t what[2];
} ac_step;

typedef struct { uint8_t seat, act[AC_STEPS]; } ac_plan;

typedef struct {
    uint8_t variant;
    ac_map map;
    ac_pos pos;                                 /* before the round being planned */
    uint8_t round;                              /* rounds played */
    uint8_t over;                               /* 0; 1 + the winner; 3 a draw */
    uint8_t first;                              /* who plans first this round (whoever held the device last) */
    uint8_t ready[2];                           /* a plan made: secret until both are */
    uint8_t plan[2][AC_STEPS];
    ac_pos was;                                 /* the last round: before it, its plans, its steps */
    uint8_t did[2][AC_STEPS];
    ac_step log[AC_STEPS];
    uint8_t steps;                              /* (fewer than three: won) */
    ac_plan act[2 * AC_ROUNDS];                 /* every plan made */
    int n;
} ac_game;

void ac_map_make(ac_map *m, int variant);
void ac_new(ac_game *g, int variant);
int  ac_won(const ac_map *m, const ac_pos *p);  /* 1 + the winner; 0 not yet */
int  ac_dawn(const ac_pos *p);                  /* the night over: 1 + the winner, 3 a draw */
/* one step for both cats; log NULL: not told */
void ac_play_step(const ac_map *m, ac_pos *p, int a0, int a1, ac_step *log);
int  ac_mouth(const ac_pos *p, int q);          /* the fish in cat q's mouth, -1 none */
int  ac_fish_on(const ac_pos *p, int cell);     /* a fish lying there, -1 none */
/* planning: cat q alone in the market (the other could be anywhere): one step more; 0: it can't be planned. A dizzy
 * cat's step can only be AC_NONE, any other's never */
int  ac_ghost(const ac_map *m, ac_pos *p, int q, int act);
int  ac_plan_ok(const ac_game *g, int q, const uint8_t *plan);
int  ac_commit(ac_game *g, int q, const uint8_t *plan);     /* both in: the round is played. 0: refused */
int  ac_turn(const ac_game *g, unsigned bots);  /* who plans now: the people first; -1 over */
void ac_view(const ac_game *g, int seat, ac_game *v);       /* without the other's plan */
int  ac_read(const char *s, int len, int *q, uint8_t *plan);
void ac_write(int q, const uint8_t *plan, char *s);         /* 5 bytes */
int  ac_script(ac_game *g, const char *moves);  /* 0: a plan is bad */

/* the bot (alleycats_bot.c, bots.h) and the screen (alleycats.c) */
const ac_game *alleycats_live(void);            /* the game on the screen, read-only */
int  alleycats_show(const char *move);          /* main thread: a plan made; 0: refused */

#endif
