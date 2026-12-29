/*
 * Crooked Sky (id gravitywells: an original game of a kind as old as home computers, the duel in a field of gravity) for
 * two players on one device: the rules (the flight of a probe among planets, the moon, the rounds). No SDL, no floating
 * point: the same probe flies the same way on every device, to the last bit. Prefix gw_.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The sky: 0..100 across, 0..140 down (GW_ONE a unit: positions are fixed point). Player 0's station is near the bottom,
 * player 1's near the top, planets between them. Every sky is the same turned half round, so both players have the same
 * problem; only the moon, and who starts, tell them apart. The skies are ready made (gravitywells_skies.h), each one
 * proved to have several ways round and no easy one (tests/gravitywells_test.c).
 * The rules:
 *   - A turn is a probe: an angle and a power. Every planet pulls at it. It is lost on a planet, on the moon, out of the
 *     picture, or when it has flown for GW_STEPS.
 *   - Every GW_CYCLE-th turn of a round is a moon turn instead: the player moves the one small moon to a free place, or
 *     leaves it. It pulls too, but only within its ring (GW_REACH): a path that keeps out of the ring does not change.
 *     GW_CYCLE is odd, so the players have the moon in turn.
 *   - A probe that touches a station wins the round for the other player, whoever fired it.
 *   - Each time the moon has been moved, both stations' halos (what a probe must touch) grow: no round lasts for ever.
 *     One that does all the same (GW_ROUND_MAX turns) is nobody's.
 *   - The next round has another sky; who lost the last one starts it. First to 2 or 3 rounds.
 * Notation (script, history, the bots), spaces between turns: "angle:power" (tenths of a degree, 0 to the right, 900
 * down; 1..GW_POW), or "mX:Y", the moon's place (tenths of a unit).
 */
#ifndef GRAVITYWELLS_H
#define GRAVITYWELLS_H

#include <stdint.h>

#define GW_W 100                                /* the sky, units */
#define GW_H 140
#define GW_ONE (1 << 20)                        /* a unit in a probe's position and speed */
#define GW_BODIES 6                             /* planets, at most */
#define GW_POW 200
#define GW_HZ 120                               /* the flight's steps in a second, as it is shown */
#define GW_STEPS 1200                           /* a probe's life */
#define GW_CYCLE 5
#define GW_ROUND_MAX 45
#define GW_ROUNDS 7                             /* a game's, at most */
#define GW_VARIANTS 3
#define GW_HIST (GW_ROUNDS * GW_ROUND_MAX)
#define GW_MOON_R 24                            /* the moon: its radius, how far it pulls (tenths) */
#define GW_REACH 140
#define GW_CLEAR 200                            /* the moon keeps so far from a station (tenths) */
#define GW_HALO 45                              /* a station's halo, tenths; what each moon turn adds */
#define GW_GROW 5
#define GW_MUZZLE 60                            /* a probe starts so far from its station's middle (tenths) */

/* a planet: its middle and radius in tenths of a unit, its pull (thousandths of a unit cubed a step squared), its look */
typedef struct { int16_t x, y, r, pull; uint8_t look; } gw_body;
enum { GW_GIANT = 16, GW_HOLE };                /* looks of the one in the middle: a giant, a black hole (the others: 0..15) */

typedef struct {
    gw_body b[GW_BODIES];
    int n;
    int st[2][2];                               /* the stations, tenths */
    int moon[2];
} gw_sky;

enum { GW_PLAY, GW_WIN0, GW_WIN1, GW_DRAW };

typedef struct {
    gw_sky sky;
    uint32_t seed;                              /* the game's: which skies, and which way round */
    int variant, goal;                          /* rounds to win */
    int round, ply;                             /* rounds played; turns in this one */
    int moons;                                  /* moon turns in this one */
    int first, turn, status;
    int won[2];
    int aim[2][2];                              /* each player's last angle and power in this round (power 0: none) */
} gw_pos;

/* what a probe came to */
enum { GW_LOST, GW_BURNT, GW_CRASH, GW_ON_MOON, GW_HIT };
typedef struct {
    int end, what;                              /* GW_*; the planet, or the station hit */
    int steps;
    int near;                                   /* the closest it came to the other station's middle, tenths */
} gw_flight;

/* a probe under way (the screen, the bot and the rules run the same one) */
typedef struct { int64_t x, y, vx, vy; int step, from, away; } gw_probe;

int  gw_skies(int variant);                     /* how many ready-made skies it draws from */
void gw_sky_make(gw_sky *s, int variant, int i, int mirror);
void gw_launch(gw_probe *p, const gw_sky *s, int who, int ang, int pow);
int  gw_step(gw_probe *p, const gw_sky *s, int halo, gw_flight *f);        /* one step; 1: it ended, f filled */
/* the whole flight; path (or NULL): x, y in 1/64 units, one point a step from the start, at most cap points */
void gw_fly(const gw_sky *s, int who, int ang, int pow, int halo, gw_flight *f, int16_t (*path)[2], int cap);
int  gw_moon_ok(const gw_sky *s, int x, int y); /* may the moon stand there (tenths)? */
void gw_trig(int ang, int *c, int *s);          /* cos and sin of tenths of a degree, 1 << 28 */
int64_t gw_root(uint64_t v);                    /* the square root, rounded down */

void gw_new(gw_pos *p, int variant, uint32_t seed);
static inline int gw_halo(const gw_pos *p) { return GW_HALO + GW_GROW * p->moons; }
static inline int gw_moon_turn(const gw_pos *p) { return p->ply % GW_CYCLE == GW_CYCLE - 1; }
int  gw_shoot(gw_pos *p, int ang, int pow, gw_flight *f);                  /* 0: not allowed */
int  gw_place(gw_pos *p, int x, int y);         /* the moon's turn; 0: not allowed */

/* a turn: a probe (moon 0: a angle, b power) or the moon (a, b its place) */
typedef struct { int16_t moon, a, b; } gw_move;
int  gw_parse(const char *s, gw_move *m, int *len);   /* 0: bad */
void gw_name(gw_move m, char *out, int cap);
int  gw_play(gw_pos *p, gw_move m, gw_flight *f);

typedef struct {
    gw_pos p;
    gw_move move[GW_HIST];
    int ply;                                    /* turns since the start */
    int since;                                  /* the turn this round began at, and how it stood then */
    gw_pos begin;
} gw_game;
void gw_game_new(gw_game *g, int variant, uint32_t seed);
int  gw_game_play(gw_game *g, gw_move m, gw_flight *f);

/* the bot (gravitywells_bot.c, bots.h) and what the screen (gravitywells.c) gives it; a headless test defines those two */
const gw_game *gravitywells_live(void);
int  gravitywells_show(const char *move);
int  gwb_choose(const gw_pos *p, int level, uint64_t seed, gw_move *m);    /* 0: cancelled */

#endif
