/*
 * Attic Auction, the traditional bidding game Goofspiel (known since the 1930s), for 2 to 4 players: the rules. No
 * SDL; the lots' order comes from the game's seed (the tests and a game kept replay it).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * Every player holds the same cards, 1 to 13. Thirteen lots worth 1 to 13 come up one at a time, in a shuffled order.
 * For each lot every player bids one card in secret; once all have, the bids are turned over together: the highest
 * takes the lot, and every card bid is gone. The most points in lots wins.
 * Tied for the highest: the lot stays on the table and goes with the next one (GF_FULL, GF_SHORT); or the tied bids
 * cancel out and the next highest takes the lot, nobody left: the lot is gone (GF_CANCEL). Still on the table after the
 * last bids: gone. GF_SHORT: cards and lots 1 to 7.
 * The last card has no choice in it: it is bid by itself for everyone. The game ends as soon as nobody can catch up.
 * Everything is open but the bids of the round (a player's cards left are known from what they bid) and the order of
 * the lots to come: gf_view() is the game as a seat knows it.
 * Bids may come in any order (gf_turn: a fair and quick one for people passing one device).
 * Notation (script; the screenshots and the tests): the player's letter and the card, "a7" "b13", a word a bid; "#" a
 * plain bid by whoever is next (a card about as good as the lot).
 */
#ifndef GOOFSPIEL_H
#define GOOFSPIEL_H

#include <stdint.h>

#define GF_MAXP 4
#define GF_CARDS 13
#define GF_NOBODY 255
#define GF_MAX_BIDS (GF_MAXP * GF_CARDS)

enum { GF_FULL, GF_CANCEL, GF_SHORT, GF_VARIANTS };

typedef struct {                                /* a round played */
    uint8_t lot, winner;                        /* its lot's value; who took it (GF_NOBODY: nobody) */
    uint8_t bid[GF_MAXP];
    uint8_t tied;                               /* the players whose bids tied for the highest (bit n: player n) */
    uint8_t stake;                              /* all that was at stake: the lot and those carried over */
    uint8_t carried;                            /* the lots carried into it */
    uint8_t stays;                              /* 1: nobody took it, it goes with the next lot */
} gf_round;

typedef struct {
    uint8_t variant, players, n;                /* n: the cards each, and the lots */
    uint8_t round, over;                        /* the rounds played */
    uint8_t lot, carry, carried;                /* the lot up for bids; the points and the lots carried over */
    uint8_t bid[GF_MAXP];                       /* this round's bids, secret until all are in (0: none yet) */
    uint8_t recent[GF_MAXP];                    /* the players, whoever bid last first (gf_turn) */
    uint8_t score[GF_MAXP];
    uint16_t hand[GF_MAXP];                     /* the cards held (bit c: card c), a bid made already gone from it */
    uint16_t left;                              /* the lots still to come (bit v: worth v) */
    uint8_t order[GF_CARDS];                    /* their order: secret */
    gf_round log[GF_CARDS];
} gf_pos;

typedef struct {
    gf_pos pos;
    uint8_t act[GF_MAX_BIDS];                   /* the bids made: player << 4 | card */
    int n;
} gf_game;

void gf_new(gf_game *g, int variant, int players, uint32_t seed);
int  gf_legal(const gf_pos *p, int player, int card);
int  gf_play(gf_game *g, int player, int card);     /* 0: not allowed */
/* who bids next: the people (not in `bots`) in turn, a round starting with the one who bid last (the device is in their
 * hands: with two people it changes hands once a lot); no person left to bid: the first bot; -1: over */
int  gf_turn(const gf_pos *p, unsigned bots);
int  gf_bot_turn(const gf_pos *p, unsigned bots);    /* the first bot still to bid, -1: none */
unsigned gf_winners(const gf_pos *p);           /* once over: the best score (bit n: player n) */
/* the cards a player held before round r (everyone knows them) */
uint16_t gf_hand_at(const gf_pos *p, int player, int r);
void gf_view(const gf_pos *p, int seat, gf_pos *v);  /* without the others' bids and the lots' order */
int  gf_plain(const gf_pos *p, int player);     /* a plain bid ("#") */
/* who takes a round's stake with these bids: a player, or GF_NOBODY; *tied: tied for the highest */
int  gf_taker(int variant, int players, const uint8_t *bid, unsigned *tied);
int  gf_script(gf_game *g, const char *moves);  /* 0: a bid is bad */

/* the bot (goofspiel_bot.c, bots.h) and the screen (goofspiel.c) */
const gf_game *goofspiel_live(void);            /* the game on the screen, read-only */
int  goofspiel_show(const char *move);          /* main thread: a bid, as a tap makes it; 0: refused */

#endif
