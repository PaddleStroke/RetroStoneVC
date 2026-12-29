/*
 * Cutlass and Choose (fairshares), an original game for two on the old idea "I cut, you choose": two pirates, one
 * loot. One makes the two piles, the other picks. The rules. No SDL; the only chance is the sack's order.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The sack holds a few treasures more than will come out of it: nobody ever knows quite all. Each round six come
 * out, the last one shut in a box: only the divider looks inside. The divider makes two piles, a treasure at least in each;
 * the other takes one pile, the divider keeps the other, the box is opened. Then they change parts; player 0 divides
 * first, and an even number of rounds makes both divide as often. The most points wins; level, whoever divided first
 * (the last to divide knows a little more: this evens it out, and nothing is ever drawn).
 *
 * What a pirate's hoard is worth (the bench that found these numbers: bot against bot, tests/ai_fairshares_test.c):
 *   gold       a coin 2, a bar 4, the crown 9
 *   pearls     as many points each as there are pearls: 1, 4, 9, 16...
 *   maps       a left half with a right half: 8; a half alone nothing
 *   medals     the sun, the moon and the star together 10; two of them 3; one 1
 *   parrots    whoever has more of them: 7; as many each: nobody
 *   skulls     an odd skull is a curse, -6; skulls in pairs keep each other company: nothing
 * Six in all come round, few enough that a pile is never plainly the better one.
 *
 * Notation (script; the screenshots and the tests): the piles, the divider's letter and a digit a treasure, its pile:
 * "a112212" (the last digit is the box's); the choice, the other's letter and the pile: "b2".
 */
#ifndef FAIRSHARES_H
#define FAIRSHARES_H

#include <stdint.h>

enum { FS_SHORT, FS_USUAL, FS_LONG, FS_VARIANTS };
enum { FS_COIN, FS_BAR, FS_CROWN, FS_PEARL, FS_MAPL, FS_MAPR, FS_SUN, FS_MOON, FS_STAR, FS_PARROT, FS_SKULL, FS_TYPES,
       FS_BOX = FS_TYPES };                     /* FS_BOX: the shut one, to whoever may not look */
enum { FK_GOLD, FK_PEARLS, FK_MAPS, FK_MEDALS, FK_PARROTS, FK_SKULLS, FK_KINDS };
#define FS_SIX 6                                /* treasures a round; the last one is the shut one */
#define FS_ALL ((1 << FS_SIX) - 1)
#define FS_ROUNDS 8
#define FS_SACK (FS_ROUNDS * FS_SIX + 3)

#define FS_MAP 8
#define FS_PARROTS 7
#define FS_CURSE (-6)

typedef struct {
    uint8_t variant, rounds, sack[FS_SACK], n;  /* the sack in its order: six a round */
    uint8_t round;                              /* the rounds shared out */
    uint8_t cut;                                /* 1: the piles are made, the other chooses */
    uint8_t piles;                              /* bit i: treasure i lies in pile 2 */
    uint8_t over;                               /* 0; 1 + the winner */
    uint8_t has[2][FS_TYPES];
    uint8_t cuts[FS_ROUNDS], picks[FS_ROUNDS];  /* the rounds before: the piles; the pile taken, 0 or 1 */
} fs_game;

void fs_new(fs_game *g, int variant, uint32_t seed);
const uint8_t *fs_counts(int variant);          /* how many of each the sack holds */
int  fs_kind(int type);
int  fs_rounds(int variant);
static inline int fs_divider(const fs_game *g) { return g->round & 1; }
int  fs_turn(const fs_game *g);                 /* who acts now; -1 over */
static inline const uint8_t *fs_six(const fs_game *g, int round) { return g->sack + round * FS_SIX; }

/* points: one kind of player q's hoard, and all of it */
int  fs_worth(const uint8_t has[2][FS_TYPES], int q, int kind);
int  fs_score(const uint8_t has[2][FS_TYPES], int q);
/* the hoards if `taker` took pile `pick` of that round (the shut one not counted when known is 0) */
void fs_share(uint8_t has[2][FS_TYPES], const uint8_t *six, int piles, int taker, int pick, int known);

int  fs_cut(fs_game *g, int piles);             /* 0: refused (a pile empty) */
int  fs_pick(fs_game *g, int pile);             /* pile 0 or 1 */

/* what a seat knows: the sack to come is FS_BOX, the shut treasure too unless that seat divides */
void fs_view(const fs_game *g, int seat, fs_game *v);
void fs_unseen(const fs_game *view, uint8_t *count);   /* of each, how many that view has not seen yet */

int  fs_script(fs_game *g, const char *moves);  /* 0: a move is bad */
int  fs_moves(const fs_game *g);                /* how many so far */
void fs_write(const fs_game *g, int i, char *s);       /* move i, 9 bytes */

/* the bot (fairshares_bot.c, bots.h) and the screen (fairshares.c) */
const fs_game *fairshares_live(void);           /* the game on the screen, read-only */
int  fairshares_show(const char *move);         /* main thread: a move played; 0: refused */

#endif
