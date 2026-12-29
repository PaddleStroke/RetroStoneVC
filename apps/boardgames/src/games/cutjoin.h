/*
 * Cut and Join (id cutjoin) for two on one device, in real time: two goats, one canyon, a meadow with a cabbage in the
 * middle of it. The rules (the ropes, planks and cuts, a goat's breath, the rounds of a match), the maps made for each
 * round. No engine. An original game; its board is of the family of the switching game Claude Shannon described in the
 * 1950s, which two people play in turns, one linking, one cutting: here both do both, on two maps, at the same time.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The map: a cliff, a canyon with pillars of rock standing in it, the meadow, ropes from pillar to pillar and to both
 * banks, none crossing another. A place is (x, y), x 0..CJ_W from the left, y 0..CJ_H from behind the cliff to the
 * middle of the meadow. Node 0 is the cliff, node 1 the meadow, then the pillars; a rope tied to a bank has its own
 * place on its edge. Both goats have the same map, each on its own half of the board, the one the other's turned half
 * round: neither has it better.
 * The rules: no turns. A goat lays planks on a bare rope of its own half, one tied where it can walk to (its cliff, a
 * pillar its planks reach) and that leads on; it walks out over them, and they can't be cut any more. Or it cuts a bare
 * rope of the other's half, any one: it is gone. Each takes its time (CJ_WALK, CJ_SNIP ms) before it does the next
 * thing. Planks from its cliff to the meadow: it wins the round. A goat no rope can take there any more has lost it. A new map for
 * each round; the first with CJ_ROUNDS rounds wins the match.
 * Notation (script, the kept match, the screenshots and the tests): a move a word, the player's letter and the rope's
 * number from 1: "a7" player 0 lays planks on the rope 7 of its half, "a7x" it cuts the rope 7 of player 1's. "s123":
 * a match on the maps of the seed 123 begins (first of all, if at all). The rounds follow by themselves. Times are not
 * kept: a match taken up again finds both goats rested.
 */
#ifndef CUTJOIN_H
#define CUTJOIN_H

#include <stdint.h>

#define CJ_W 1000
#define CJ_H 750                                /* half the board */
#define CJ_BANK 84                              /* the cliff's edge */
#define CJ_LEA 678                              /* the meadow's */
#define CJ_NODES 16
#define CJ_ROPES 36
#define CJ_SIZES 3                              /* the picker's: the brook, the ravine, the canyon */
#define CJ_ROUNDS 3                             /* won: the match */
#define CJ_WALK 2000                            /* planks laid and walked over, ms; */
#define CJ_SNIP 2200                            /* a rope cut */
#define CJ_MAX (2 * CJ_ROPES * (2 * CJ_ROUNDS - 1))   /* a match's moves, at most */
#define CJ_FAR 99

enum { CJ_BARE, CJ_PLANKS, CJ_GONE };           /* a rope */

typedef struct {
    uint8_t nodes, ropes;
    int16_t x[CJ_NODES], y[CJ_NODES];           /* the pillars' (nodes 0 and 1: the middle of the banks' edges) */
    uint8_t a[CJ_ROPES], b[CJ_ROPES];           /* a rope's two nodes */
    int16_t px[CJ_ROPES][2], py[CJ_ROPES][2];   /* where its ends are tied */
} cj_map;

/* a move: a rope, | CJ_CUT: the other's, to be cut (else one's own, for planks); -1 none */
#define CJ_CUT 64
#define CJ_ROPE(m) ((m) & 63)

typedef struct {
    uint8_t rope[2][CJ_ROPES];                  /* each goat's half */
    int16_t rest[2];                            /* ms until it can move again */
    uint8_t won[2];                             /* the rounds */
    uint8_t round;                              /* 0.. */
    uint8_t done;                               /* the round is over: 1 + its winner (cj_next() begins the next one) */
    uint8_t stuck;                              /* ... because the other has no way left */
} cj_pos;

void cj_deal(cj_map *m, int size, uint32_t seed);   /* a map: the same for the same seed on every device */

/* how many bare ropes a goat still needs at the least (0: it is across, CJ_FAR: no way left); on: the ropes on one of
 * the shortest ways are marked (NULL: not asked) */
int  cj_need(const cj_map *m, const uint8_t *rope, uint8_t *on);
/* how many cuts leave it without a way at the least (CJ_FAR: none can) */
int  cj_cuts(const cj_map *m, const uint8_t *rope);

/* a match, and all its moves */
typedef struct {
    cj_map m;                                   /* this round's */
    cj_pos p;
    uint32_t seed;
    int size;
    int lesson;                                 /* the screen's word to the bot in a person's very first round: 1 cut
                                                 * now, 2 no more cuts, only planks (until the person has cut) */
    struct { uint8_t who, move; } log[CJ_MAX];
    int n;
} cj_game;
void cj_new(cj_game *g, int size, uint32_t seed);
uint32_t cj_walk(const cj_map *m, const uint8_t *rope);   /* the nodes a goat can walk to, a bit each */
int  cj_can(const cj_pos *p, const cj_map *m, int who, int move);   /* a rope there for it, rested or not */
void cj_apply(const cj_map *m, cj_pos *p, int who, int move);   /* on a position alone: the rope, the breath, done */
int  cj_play(cj_game *g, int who, int move);    /* 0: not allowed (no such rope, out of breath, the round over) */
void cj_time(cj_game *g, int ms);               /* so much time goes by */
int  cj_next(cj_game *g);                       /* the next round; 0: this one is not over, or the match is */
int  cj_result(const cj_pos *p);                /* the match: -1 playing, else its winner */
int  cj_read(const char **s, int *who);         /* a move read, *s moved on; -1: bad */
int  cj_script(cj_game *g, const char *moves);  /* plays words in the notation above, as many ms apart as it takes; 0: bad */
int  cj_write(const cj_game *g, char *out, int cap);   /* the match in that notation; its length, 0: no room */

/* the bot (cutjoin_bot.c, bots.h), and what the screen (cutjoin.c) gives it; a headless test defines those two */
const cj_game *cutjoin_live(void);              /* the match on the screen, read-only: the bot copies it */
int  cutjoin_show(const char *move);            /* main thread: plays a move, animated; 1 also for one come too late */
int  cj_bot_move(const cj_map *m, const cj_pos *p, int seat, int level, uint32_t seed);   /* what it would do now; -1 */
/* how long it looks at the board once rested, ms; lead: the rounds it is ahead (r: any number) */
int  cj_bot_pause(int level, int lead, uint32_t r);
int  cutjoin_due(void);                         /* main thread: a bot's seat that has looked long enough, -1 none */

#endif
