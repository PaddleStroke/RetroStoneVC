/*
 * Wingcase: the stump show's rules alone (no drawing, no sound, no clock): two teams of one to three insects, one on the stump each.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 *
 * A round: show_plan() makes the other side choose and show its posture; the player acts; show_round() plays both. Strength beats
 * display, display beats speed, speed beats strength: a beaten move does nothing. Everything else is in data/moves.txt and nature.txt.
 */
#ifndef SHOW_H
#define SHOW_H
#include <stdint.h>
#include "rs.h"

#define SH_TEAM      3
#define SH_WARM_MAX  5
#define SH_ROUNDS    20             /* then the calmer team wins (it hardly ever happens) */
#define SH_WIN_BONUS 1              /* a move that beats the other's scares one more */
#define SH_HEARTS    3

enum { ACT_MOVE0, ACT_MOVE1, ACT_MOVE2, ACT_MOVE3, ACT_REST, ACT_SWAP0, ACT_SWAP1, ACT_SWAP2, ACT_COUNT };
enum { SHOW_ON, SHOW_WON, SHOW_LOST };

typedef struct guest {              /* an insect in a show */
    uint8_t sp, hearts;
    int8_t nerve, nerve_max, warm;
    uint8_t last;                   /* 1 + the move of the round before (twice running is weaker) */
    uint8_t rep;                    /* how often it was repeated: the third time it does nothing */
    uint8_t first_done;             /* its surprise is spent (first: the move; drowsy, springy) */
    uint8_t ward_done;              /* its one-time defence is spent (wasplike, leafgreen) */
} guest;

typedef struct show {
    guest g[2][SH_TEAM];
    uint8_t n[2], cur[2];
    uint8_t moon;                   /* it is dusk or night */
    uint8_t clever;                 /* people.txt */
    uint8_t round, result;
    uint8_t plan;                   /* the other side's action */
    uint8_t shown[2];               /* its posture: one family, or two (one is true); 0: calm */
    uint8_t shown_n;
    uint8_t grip[2];                /* this side is held this round: no change, no speed */
    uint8_t sky;                    /* SKY_*: the weather, every third round */
    rs_rng rng;
} show;

typedef struct sh_side {            /* what happened to one side in a round, for the picture */
    uint8_t act, mv, fam;           /* the action; the move (MV_*) */
    uint8_t beaten, missed, warded; /* its move was beaten; hit nobody (hidden); was stopped by a trait */
    uint8_t power;                  /* what its move did to the other */
    int8_t nerve, warm;             /* the change of its own nerve and warmth */
    uint8_t bitten;                 /* it lost nerve or warmth by touching a bitter one */
    uint8_t copied, tired, out, shielded;   /* shielded: the other held something off */
} sh_side;
typedef struct sh_round { sh_side s[2]; } sh_round;

void show_start(show *s, const uint8_t *mine, const uint8_t *hearts, int n, const uint8_t *theirs, int m, int their_hearts, int clever,
                int moon, int home, uint32_t seed);                     /* home: AREA_*, mine from there start stronger; -1 */
void guest_init(guest *g, int sp, int hearts, int moon);
int  show_sky(const show *s, int ahead);                /* the weather in this round (0), in the next (1): SKY_*, 0 none */
int  guest_moves(const guest *g);                       /* 3, or 4 with a heart */
int  show_cost(const show *s, int side, int slot);      /* the warmth a move slot costs now */
int  show_power(const show *s, int side, int slot);     /* the nerve it takes when it lands (before the other's defences) */
int  show_can(const show *s, int side, int act);
int  show_beats(int fam_a, int fam_b);                  /* 1: a beats b */
void show_plan(show *s);
void show_round(show *s, int act, sh_round *out);
void show_send(show *s, int side, int i);               /* the next one after a fly-off (no round) */
int  show_next(const show *s, int side);                /* the first one with nerve left, -1: none */
int  show_bot(const show *s, int level);                /* an action for the player's side: 0 at random, 1 casual, 2 good, 3 blind (as the other side) */
#endif
