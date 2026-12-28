/*
 * Kangaroo Rounds: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE.
 *
 * play.c is the game rules (no drawing, no sound: deterministic, testable alone: tests/test_rules.c), rivals.c the eight
 * boxers of the ladder, bot.c the test hook's players; draw.c is the video, main.c the flow (the title with the second
 * player joining, play, game over), input, sound, save RAM, options and save states. The house style kit is games/common.
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"
#include "house_touch.h"

#define MAX_PLAYERS 2
#define SEC         60                  /* frames */

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
/* the two moves of a player. HOP: back out of reach and in again. BOOP: a jab from where you stand, a flying kick with
 * both feet out of a hop. In frames */
#define HOP_OUT     3                   /* out of reach from here ... */
#define HOP_SAFE    33                  /* ... to here */
#define HOP_T       38                  /* back in place */
#define JAB_HIT     6                   /* the glove arrives */
#define JAB_T       22                  /* ready again */
#define KICK_FROM   7                   /* a boop pressed earlier in the hop waits until here */
#define KICK_OUT    4                   /* a kick is still out of reach before this */
#define KICK_HIT    10
#define KICK_T      28
#define BOUNCE_T    24                  /* a blow on two raised gloves: this long to find one's feet again */
#define BUFFER      10                  /* a press this early still counts */
/* the later, the better: a hop pressed in the last LATE_HOP frames before the blow, a jab that stops a wind-up in its last
 * LATE_STOP frames pay one more */
#define LATE_HOP    13
#define LATE_STOP   18
#define PAY_JAB     1
#define PAY_KICK    2                   /* out of a hop that got away from a blow; any other kick is a jab with the feet */

#define GOAL        6                   /* a bout: the first to this many points, whoever boxes */
#define PAY_MARGIN  2                   /* a bout won: this much more for each two points, or one, the rival still needed */
#define BLOW_AT     2                   /* a rival's blow lands on this frame of A_BLOW ... */
#define BLOW_T      11                  /* ... which lasts this long */
#define DIZZY_JAB   26                  /* a rival that was hit */
#define DIZZY_KICK  46
#define DIZZY_YOU   46                  /* a player that was hit; the rival gloats a little longer: that is your chance */
#define GLOAT_T     82
#define POKED       10                  /* boop two raised gloves and the rival starts at once */
#define POKE_AGAIN  60                  /* ... again within this many frames: a shove back, SHOVE points for the rival */
#define SHOVE       1
#define TELL_MIN    22                  /* no tell is ever shorter */
#define FURY_AT     (GOAL - 2)          /* a rival hurries when the player has this many ... */
#define FURY_PACE   276                 /* ... (256 = 1) */

#define VS_ROUNDS   2                   /* two players: the first to this many bouts */
#define VS_WHIFF    12                  /* a blow in the air costs this much more time */
#define VS_DIZZY    34
#define VS_UP       9                   /* on one's feet again: nobody can be kept dizzy by perfect jabs */

#define RIVALS      8                   /* the ladder; then the lap of honour: anybody, faster and faster */
#define DUCHESS     3                   /* the one whose crest lies flat when she only pretends (draw.c) */
#define DEFENCE_PACE 284                /* the first of them ... */
#define PACE_STEP   12                  /* ... and each one more */
#define PACE_TOP    480
#define RUNG_PTS    (GOAL + PAY_MARGIN) /* a run that starts at rung N has the least the rungs below are worth: this each */

#define ENTER_T     92                  /* the rival comes in, its name, the bell */
#define SKIP_FROM   16                  /* a press hurries that */
#define WON_T       128                 /* the rival sits down, the margin is counted */
#define ROUND_T     120                 /* two players: between two rounds */
#define PANEL_DELAY 64                  /* frames between the last blow and the results */
#define RETRY_LOCK  36                  /* frames the panel ignores the button (no accidental retry) */
#define BOT_START   20                  /* frames on the title before the bot starts the run */
#define TEACH_MAX   (5 * SEC)           /* the first lesson waits for the right button at most this long */
#define MEDAL_SCORES {16, 50, 100, 180} /* bronze, silver, gold, pearl (DESIGN.md "Balance") */

#define ZOOM_H      440                 /* a phone held upright: the lines asked for (rs_screen_zoom) */
#define GROUND_Y    190                 /* the feet, stage y */
#define PLACE_L     122                 /* the two places in the ring, stage x: inside a phone's columns */
#define PLACE_R     198

/* ---- rivals.c ------------------------------------------------------------------------------------------------------- */
/* a rival's moves. Its gloves are up in the tell of the first three (a boop bounces off), down in the others' */
enum kind {
    K_PUNCH,                            /* one glove drawn back: hop */
    K_DOUBLE,                           /* two in a row: hop, hop */
    K_TRIPLE,
    K_FEINT,                            /* nearly a punch: it stops half way and laughs, wide open */
    K_CURL,                             /* a ball of spikes: hands off, then it is open */
    K_BIG,                              /* winds up with both arms: boop it, or hop */
    K_SWEEP,                            /* reaches everywhere, hopping does not help: boop it before */
    K_NAP,                              /* falls asleep: boop it before it wakes up */
    K_COUNT
};
#define KIND_OPEN(k) ((k) >= K_BIG)     /* its gloves are down in the tell */
typedef struct rival {
    const char *name;
    int blow;                           /* what its blow is worth */
    int tell[K_COUNT];                  /* the tell's length, frames (K_NAP: the nap's; 0: not one of its moves) */
    int gap;                            /* between the blows of a double or a triple */
    int open;                           /* after a miss */
    int wait, wait_more;                /* on its guard between two moves: this, plus at most that */
    const char *book;                   /* its moves, a letter each (kind_of): the first one opens the bout, the others
                                         * are drawn, the same one three times in a row never */
} rival;
extern const rival rivals[RIVALS];
int kind_of(char c);

/* ---- play.c: the rules ------------------------------------------------------------------------------------------ */
enum act {
    A_REST,                             /* a player, ready */
    A_HOP, A_JAB, A_KICK, A_BOUNCE,
    A_DIZZY, A_DOWN, A_CHEER,           /* everybody */
    A_GUARD,                            /* a rival, gloves up */
    A_TELL, A_BLOW, A_OPEN, A_GLOAT, A_LAUGH, A_NAP, A_CURL,
};
enum sign { SIGN_NONE, SIGN_HOP, SIGN_BOOP, SIGN_WAIT };        /* what the joey in the pouch holds up */

typedef struct boxer {
    int act, t, dur;                    /* what it does, frames in it, how long it takes */
    int seq;                            /* counts the acts: a new one began */
    int kind, blow, blows;              /* a rival's move, which of its blows this is, how many it has */
    int buf, buf_t;                     /* a press that waits: 1 hop, 2 boop; frames left */
    int pts, got;                       /* its points in this bout; those of its last blow */
    int dodged;                         /* the last hop got away from a blow: its kick pays two, not one */
    int late;                           /* ... and it was a close call: one more */
    int done;                           /* this blow has landed, or missed */
    int up;                             /* two players: frames it cannot be hit after a dizzy spell */
    int hits, rounds;
} boxer;

typedef struct brain {                  /* bot.c */
    int seq, wait, press, press_in, again;
    rs_rng rng;
} brain;

enum phase { PH_ENTER, PH_FIGHT, PH_WON, PH_ROUND, PH_OVER };
typedef struct world {
    boxer h[2];                         /* the player, the rival (or player 2) */
    brain ai[2];
    int players, rung, who;             /* who: the rival's number */
    int from;                           /* the rung the run started at */
    int defence;                        /* the lap of honour: rivals beaten in it */
    int phase, pt, t, stop;             /* stop: frames of a blow's freeze */
    int total;                          /* the score */
    int pace;                           /* the rival's, 256 = 1 */
    int wait;                           /* a rival on its guard: frames until its next move */
    int last, same;                     /* its last move, how often in a row */
    int poked;                          /* a boop bounced off its guard: the next move is one with the gloves up */
    int again;                          /* frames in which another boop on its gloves is a mistake that costs a point */
    int teach;                          /* the first lesson: bit 0 to hop, bit 1 to boop still to be learnt */
    int hold;                           /* ... the world waits for the button: frames so far */
    int known;                          /* bit k: move k has been answered well: no sign needed */
    int sign, sign_t;                   /* SIGN_*, frames left */
    int round, won;                     /* two players: the round, who won it (-1: nobody) */
    int pop, pop_t, pop_side;           /* the last points paid, frames since, at whom */
    int blow_t;                         /* frames since the last blow that landed (large: long ago) */
    int ev, ev_side;                    /* EV_* of the last step; the side that did it */
    rs_rng rng;
} world;
enum { EV_HOP = 1, EV_JAB = 2, EV_KICK = 4, EV_TELL = 8, EV_SWING = 16, EV_MISS = 32, EV_CLOSE = 64, EV_HIT = 128, EV_HURT = 256,
       EV_BLOCK = 512, EV_CLINK = 1024, EV_BELL = 2048, EV_WON = 4096, EV_LOST = 8192, EV_LAUGH = 16384, EV_SPIKE = 32768,
       EV_ENTER = 65536, EV_MARGIN = 131072, EV_NAP = 262144, EV_LATE = 524288 };

typedef struct input { int hop, boop; } input;          /* pressed this frame */

void world_init(world *w, int players, int rung, uint32_t seed);
void world_step(world *w, const input in[2]);
int  world_beaten(const world *w);      /* rivals beaten in this run: none, no medal (its first points are a gift) */
int  rung_base(int rung);               /* the points a run that starts at this rung begins with */
int  out_of_reach(const boxer *b);
int  answer_to(int kind);               /* SIGN_*: what to do against it */

/* ---- bot.c: the test hook ----------------------------------------------------------------------------------------- */
#define BOT_LEVELS 4            /* 0: a first-time player, 1: a good one, 2: a very good one, 3: one that only mashes */
void bot_decide(world *w, int p, int level, input *in);

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_OVER };    /* no "get ready": the title is the only menu */
typedef struct pads {                   /* the touch buttons: the kit's (main.c lays them out) */
    int on, n;
    hu_button b[4];
    int boop[4];
} pads;
typedef struct view {
    int state, st_t, best, new_best, paused;
    int rung, reached;                  /* the title's rival, the last one it offers */
    int touch, couch;
    pads pad;
} view;
void draw_init(void);
void draw_frame(const world *w, const view *v);
int  draw_title_pick(int x, int y);     /* a tap on the title, stage px: -1, 1 another rival, 2 the second place, 0 no */
void draw_state(void);
void draw_state_loaded(void);           /* after a state saved on a screen of another size */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_BOOP, SFX_KICK, SFX_BLOCK, SFX_HOP, SFX_TELL_UP, SFX_TELL_BIG, SFX_TELL_SWEEP, SFX_HURT, SFX_LAUGH, SFX_CLAP,
       SFX_NAP, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
