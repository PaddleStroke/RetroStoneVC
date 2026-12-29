/*
 * Petri Duel's bot (bots.h), every dish: alpha-beta (ai.h) over a fast dish of its own.
 *   - The dish: a row a word, a colony a set of rows. The neighbours are counted for a whole row at once, their number's
 *     binary digits in three words (carries saved as in a hardware adder), so a turn and its step cost some forty
 *     operations on eleven words.
 *   - The score of a position: a third the difference in cells now, two thirds the one after a step with nobody
 *     playing (what is about to be born, and to die, is already in the dish).
 *   - The moves in the order of the difference they leave.
 * Easy looks at three or four places and keeps the one that looks best right after its step, as somebody in a hurry
 * does; medium looks at a third of the dish so, and thinks of the answer in one turn of ten; hard always thinks of the
 * answer, a little loosely (four turns ahead and more, no person ever won: tests/people_b.c).
 * Runs on the worker thread: it copies the position at entry and touches nothing else (bots.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * Its moves are the game's notation ("e4"), played by petriduel_show().
 */
#include <stdlib.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/petriduel.h"

#define ROWS 18                                 /* the rules' lines 0..12, then empty ones: loops of sixteen */

typedef struct {
    uint16_t own[2][ROWS];                      /* the two colonies: line r, bit q as in PETRI_LINE */
    uint16_t open[ROWS];                        /* the places a cell can stand on */
    uint8_t side, ply, goal, over;              /* over: 1 + the winner */
} pdb_pos;

static void from_rules(const petri_pos *p, pdb_pos *b)
{
    memset(b, 0, sizeof *b);
    for (int c = 0; c < PETRI_CELLS; c++) {
        uint16_t bit = (uint16_t)(1u << c % PETRI_LINE);
        int v = p->c[c], r = c / PETRI_LINE;
        if (v <= PETRI_P1) b->open[r] |= bit;
        if (v == PETRI_P0 || v == PETRI_P1) b->own[v - PETRI_P0][r] |= bit;
    }
    b->side = p->side;
    b->ply = p->ply;
    b->goal = (uint8_t)petri_goal(p->dish);
    b->over = (uint8_t)(p->won + 1);
}

static inline int pop(const uint16_t *o)
{
    int n = 0;
    for (int i = 0; i < 4; i++) {
        uint64_t w;
        memcpy(&w, o + 4 * i, 8);
        n += __builtin_popcountll(w);
    }
    return n;
}

/* the six neighbours' number at every place, its binary digits in n[0..2] */
static inline void near_of(const uint16_t *o, uint16_t n[3][ROWS])
{
    for (int r = 1; r <= 16; r++) {
        uint16_t a = (uint16_t)(o[r] << 1), b = (uint16_t)(o[r] >> 1), c = o[r + 1], d = (uint16_t)(o[r + 1] << 1),
                 e = o[r - 1], f = (uint16_t)(o[r - 1] >> 1);
        uint16_t s1 = a ^ b ^ c, c1 = (a & b) | (c & (a ^ b)), s2 = d ^ e ^ f, c2 = (d & e) | (f & (d ^ e));
        uint16_t k = s1 & s2;
        n[0][r] = s1 ^ s2;
        n[1][r] = c1 ^ c2 ^ k;
        n[2][r] = (c1 & c2) | (k & (c1 ^ c2));
    }
}

/* one step of the whole dish */
static inline void step(const uint16_t own[2][ROWS], const uint16_t *open, uint16_t out[2][ROWS])
{
    uint16_t all[ROWS], n[3][ROWS], m[3][ROWS];
    for (int r = 0; r < ROWS; r++) all[r] = own[0][r] | own[1][r];
    near_of(all, n);
    near_of(own[0], m);
    for (int r = 1; r <= 16; r++) {
        uint16_t born = open[r] & (uint16_t)~all[r] & n[0][r] & n[1][r] & (uint16_t)~n[2][r];
        out[0][r] = (own[0][r] & (uint16_t)~n[2][r]) | (born & m[1][r]);   /* of three, two or three are its own */
        out[1][r] = (own[1][r] & (uint16_t)~n[2][r]) | (born & (uint16_t)~m[1][r]);
    }
    out[0][0] = out[1][0] = out[0][17] = out[1][17] = 0;
}

static void play(pdb_pos *b, int c)
{
    uint16_t out[2][ROWS];
    b->own[b->side][c / PETRI_LINE] |= (uint16_t)(1u << c % PETRI_LINE);
    step((const uint16_t(*)[ROWS])b->own, b->open, out);
    memcpy(b->own, out, sizeof out);
    b->side ^= 1;
    b->ply++;
    int x = pop(b->own[0]), y = pop(b->own[1]);
    if (!x || !y) b->over = x ? 1 : y ? 2 : (uint8_t)(1 + !b->side);
    else if ((x >= b->goal || y >= b->goal) && x != y) b->over = x > y ? 1 : 2;
    else if (b->ply >= PETRI_LAST) b->over = x > y ? 1 : 2;
}

/* ---- the adapter: a move is the rules' place --------------------------------------------------------------------- */
static int a_moves(const void *st, int *out)
{
    const pdb_pos *b = st;
    int n = 0;
    if (b->over) return 0;
    for (int r = 1; r <= PETRI_ROWS; r++)
        for (unsigned f = b->open[r] & ~(unsigned)(b->own[0][r] | b->own[1][r]); f; f &= f - 1)
            out[n++] = r * PETRI_LINE + __builtin_ctz(f);
    return n;
}

static void a_make(void *st, int m) { play(st, m); }
static int a_side(const void *st) { return ((const pdb_pos *)st)->side; }

static int a_over(const void *st, int *score)
{
    const pdb_pos *b = st;
    if (!b->over) return 0;
    *score = b->over - 1 == b->side ? ai_win(0) : -ai_win(0);
    return 1;
}

static int a_eval(const void *st)               /* the side to move's view; 100 a cell */
{
    const pdb_pos *b = st;
    uint16_t out[2][ROWS];
    int me = b->side, now = pop(b->own[me]) - pop(b->own[!me]);
    step((const uint16_t(*)[ROWS])b->own, b->open, out);
    return 30 * now + 70 * (pop(out[me]) - pop(out[!me]));
}

static int after(const pdb_pos *b, int m)       /* the mover's lead right after the move */
{
    pdb_pos n = *b;
    play(&n, m);
    if (n.over) return n.over - 1 == b->side ? 1000 : -1000;
    return pop(n.own[b->side]) - pop(n.own[!b->side]);
}

static int a_order(const void *st, int m) { return after(st, m); }

static uint64_t a_hash(const void *st)
{
    const pdb_pos *b = st;
    uint64_t h = (uint64_t)b->side << 8 | b->ply;
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 3; i++) {
            uint64_t w;
            memcpy(&w, &b->own[k][1 + 4 * i], 8);
            h = ai_mix(h, w);
        }
    return h;
}

static const ai_game ADAPTER = {
    .size = sizeof(pdb_pos), .moves = a_moves, .make = a_make, .side = a_side, .over = a_over, .eval = a_eval,
    .hash = a_hash, .order = a_order, .unit = 100,
};

/* the test's check: this dish plays every move of p as the rules do */
int pdb_agrees(const petri_pos *p)
{
    pdb_pos b;
    int mv[AI_MAX_MOVES];
    from_rules(p, &b);
    int n = a_moves(&b, mv), k = 0;
    for (int c = 0; c < PETRI_CELLS; c++) {
        if (!petri_can(p, c)) continue;
        if (k >= n || mv[k++] != c) return 0;
        petri_pos q = *p;
        pdb_pos want, got = b;
        petri_make(&q, c, NULL);
        from_rules(&q, &want);
        play(&got, c);
        if (memcmp(&want, &got, sizeof want)) return 0;
    }
    return k == n;
}

/* the best of some places as they look right after the step: each place looked at with chance `look` in 100 */
static int glance(const pdb_pos *b, int look, ai_rng *r)
{
    int mv[AI_MAX_MOVES], n = a_moves(b, mv), best = -1, bv = 0;
    for (int i = 0; i < n; i++) {
        if (ai_rand_n(r, 100) >= look && (best >= 0 || i < n - 1)) continue;
        int v = 16 * after(b, mv[i]) + ai_rand_n(r, 16);
        if (best < 0 || v > bv) { best = mv[i]; bv = v; }
    }
    return best;
}

/* the move in the position p at a level (-1: none); nodes: hard's (0: as in play); look: a glance at so many places in
 * a hundred instead of a level (0: the level): the test's person */
int pdb_choose(const petri_pos *p, int level, uint64_t seed, long nodes, int look, ai_stats *stats)
{
    pdb_pos b;
    ai_rng rng;
    from_rules(p, &b);
    if (b.over) return -1;
    ai_seed(&rng, ai_mix(seed, a_hash(&b)));
    if (stats) memset(stats, 0, sizeof *stats);
    if (look > 0) return glance(&b, look, &rng);
    if (level <= AI_EASY) return glance(&b, 6, &rng);
    if (level == AI_MEDIUM && ai_rand_n(&rng, 100) >= 10) return glance(&b, 32, &rng);
    ai_opts o = {.budget = ai_level_budget(AI_HARD), .rng = &rng, .tt_bits = 17};
    o.budget.ms = o.budget.ms * 5 / 6;
    o.budget.nodes = nodes > 0 ? nodes : 250000;   /* about 0.2 s on a PC */
    o.budget.depth = 2;
    if (level != AI_MEDIUM) o.budget.noise = 600;   /* six cells: it misses the finest place now and then */
    return ai_ab(&ADAPTER, &b, &o, stats);
}

static int think(int seat, int level, char *move, int cap)
{
    petri_pos p = *petri_now(petriduel_live());       /* the copy, at entry: nothing else is read */
    if (p.won >= 0 || p.side != seat || cap < 5 || ai_cancelled()) return 0;
    int c = pdb_choose(&p, level, ai_session_seed(), 0, 0, NULL);
    if (c < 0 || ai_cancelled()) return 0;
    petri_name(&p, c, move);
    return 1;
}

static const bot petriduel_bot = {.think = think, .play = petriduel_show};
REGISTER_BOT(petriduel, &petriduel_bot)
