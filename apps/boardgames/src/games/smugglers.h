/*
 * Smuggler's Night for two players on one device: the rules (a bay, a boat nobody sees, a lighthouse that looks one
 * way, a patrol boat). No SDL, no chance: a night is its moves.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The bay: w x h squares, y 0 the open sea at the top; rocks and land (nobody sails there, no light passes), the
 * lighthouse on its rock, the coves (sea squares with a beach). A square's number: y * w + x.
 * Two nights, the same bay: player 0 smuggles in the first one, player 1 in the second; the other keeps the light.
 * The smuggler comes in, in secret, on a square of the top row, then once a round rows 0, 1 or 2 squares (along the
 * squares' sides). A row that ends in a cove still free lands a crate there. Two squares in one go leave a wake: the
 * square the boat left foams. The keeper sees both, the crate and the foam, a round later (once the boat has rowed
 * again).
 * The keeper then either turns the beam (up to SM_TURN eighths of a turn, either way) or sails the patrol boat (a
 * square), or lets both be. The beam lights an eighth of the bay as far as the rocks let it: a boat in it, or that
 * can't help crossing it, is seen, and the patrol boat may then sail two squares. It catches the boat on the squares
 * its lantern lights: its own and the four beside it. The boat can't row there.
 * The night ends with the boat caught, every cove used, or at dawn after its rounds. The most crates ashore wins; the
 * same number: whoever landed the last of them in the earlier round; still the same: the first smuggler (the second
 * knew what to beat: the bots' games are nearer even so); no crate at all: a draw. The second night stops as soon as
 * its smuggler is ahead.
 * Notation (script, the screenshots and the tests), a word a move: the smuggler's a square, "c4" (the column from the
 * left, the row 1.. from the top; the boat's own square: it waits); the keeper's a way for the beam, "N" "NE" "E" "SE"
 * "S" "SW" "W" "NW", or a square for the patrol boat (its own: nothing done); "go" after the first night's dawn.
 */
#ifndef SMUGGLERS_H
#define SMUGGLERS_H

#include <stdint.h>

#define SM_MAX_W 9
#define SM_MAX_H 11
#define SM_CELLS (SM_MAX_W * SM_MAX_H)
#define SM_COVES 8
#define SM_ROUNDS 24                            /* a night's rounds, at most */
#define SM_MAX_MOVES (4 * SM_ROUNDS + 4)        /* a game's */
#define SM_VARIANTS 3
#define SM_TURN 2                               /* the beam's eighths of a turn in one go */
#define SM_SAIL 1                               /* the patrol boat's squares in one go, in the dark */
#define SM_CHASE 2                              /* the same with the boat in sight */
#define SM_DEST 13                              /* the squares within 2 of one, itself included */
#define SM_FAR 25                               /* within 3 */

enum { SM_SEA, SM_LAND, SM_LIGHT };             /* a square: water, land or a rock, the lighthouse */
enum { SM_ENTER, SM_ROW, SM_KEEP, SM_DAWN, SM_OVER };

/* a move in a number: a square (the smuggler's, or the patrol boat's), SM_BEAM + a way, SM_GO */
enum { SM_BEAM = 100, SM_GO = 108, SM_MOVES = 109 };

/* the bay: what never changes in a game, worked out once by smg_bay() */
typedef struct {
    uint8_t w, h, n, rounds, coves;
    uint8_t kind[SM_CELLS];
    int8_t cove[SM_CELLS];                      /* the cove there, -1 none */
    uint8_t at[SM_COVES];                       /* each cove's square */
    uint8_t light, patrol, beam;                /* the lighthouse; the patrol boat and the beam at nightfall */
    uint8_t way[SM_CELLS];                      /* the way the beam must look to light it (0 north, then clockwise by
                                                 * eighths), 255: always dark (behind a rock) */
    int8_t next[SM_CELLS][4];                   /* the sea squares beside it (up, right, down, left), -1 none */
    uint8_t dist[SM_CELLS][SM_CELLS];           /* by sea, 99: no way */
} smg_bay;

/* one round as it was played */
typedef struct {
    int8_t from, to;                            /* the smuggler's row (from -1: coming in); SECRET */
    uint8_t fast;                               /* two squares: a wake on `from`; SECRET for a round */
    int8_t seen, glimpse;                       /* where the light showed the boat: at rest, on its way (-1: not) */
    int8_t cove;                                /* the crate landed, -1 none; SECRET for a round */
    uint8_t beam, patrol;                       /* the keeper's side while it rowed */
    uint8_t kept;                               /* the keeper has played: the next three hold */
    uint8_t beam2, patrol2;                     /* after the keeper's move */
    int8_t seen2;                               /* where the keeper's light shows the boat, -1 */
} smg_round;

typedef struct {
    uint8_t phase, night, over;                 /* over: 0, 1 + the winner, 3 a draw */
    uint8_t round;                              /* this night's rounds begun: log[0..round - 1] */
    int8_t boat;                                /* SECRET (-1: not come in yet, or not known) */
    uint8_t beam, patrol, landed;               /* landed: a bit a cove */
    uint8_t crates[2], last[2], caught[2];      /* each smuggler's; the round of the last crate; how the night ended */
    smg_round log[SM_ROUNDS];
} smg_pos;

typedef struct {
    smg_bay bay;
    smg_pos pos;
    uint8_t variant;
    int n;
    uint8_t move[SM_MAX_MOVES];
} smg_game;

void smg_bay_make(smg_bay *b, int variant);
void smg_night(const smg_bay *b, smg_pos *p, int night);   /* nightfall (the crates won are kept) */
void smg_start(const smg_bay *b, smg_pos *p);      /* a new game's first night */

static inline int smg_smuggler(const smg_pos *p) { return p->night; }
int  smg_side(const smg_pos *p);                  /* who moves (SM_DAWN: the smuggler to come) */
static inline int smg_lit(const smg_bay *b, int beam, int c) { return b->way[c] == beam; }
/* the lantern's squares: 1 when c is the patrol boat's square or beside it */
static inline int smg_near(const smg_bay *b, int patrol, int c) { return b->dist[patrol][c] <= 1; }
/* the square a row of two squares from a to c crosses: a dark one if it can; -1 none (the patrol boat in the way) */
int  smg_between(const smg_bay *b, int beam, int patrol, int a, int c);
/* a row from a to c with the patrol boat there: 0 not possible, 1 a square at most, 2 two squares (a wake). *glimpse:
 * the lit square it can't help crossing, -1 */
int  smg_can_row(const smg_bay *b, int beam, int patrol, int a, int c, int *glimpse);
int  smg_moves(const smg_bay *b, const smg_pos *p, uint8_t *out);   /* the moves (SM_MOVES at most) */
int  smg_make(const smg_bay *b, smg_pos *p, int move);              /* 0: not allowed */
/* the foam on the water now: the square, -1 none (left by the row before the last one) */
int  smg_wake(const smg_pos *p);
/* how far the patrol boat sails now: SM_CHASE when the boat was seen since the keeper's last move, that move's light
 * included, else SM_SAIL (SM_KEEP) */
int  smg_reach(const smg_pos *p);
/* a crate landed in that round, with those landed and that many ashore, ends the night at once: every cove used, or the
 * second smuggler ahead */
int  smg_last_crate(const smg_bay *b, const smg_pos *p, int landed, int crates, int round);
/* the game as a seat may see it: the keeper's without the boat, its rows and a wake not yet risen */
void smg_view(const smg_pos *p, int seat, smg_pos *out);

void smg_new(smg_game *g, int variant);
int  smg_play(smg_game *g, int move);
void smg_write(const smg_bay *b, int move, char *out);             /* its notation (4 bytes) */
int  smg_read(const smg_bay *b, const char *word, int len);        /* the move, -1 */
int  smg_script(smg_game *g, const char *moves);  /* 0: a word is bad */

/* the bot (smugglers_bot.c, bots.h), and what the screen (smugglers.c) gives it; a headless test defines those two */
const smg_game *smugglers_live(void);
int smugglers_show(const char *move);

/* what the keeper can work out from what everybody saw (smugglers_bot.c): how likely the boat is on each square, 0..1,
 * the smuggler's ways unknown; p may be anybody's view, the secrets are never read. Returns the squares possible. */
int smg_chart(const smg_bay *b, const smg_pos *p, float *chance);

#endif
