/*
 * Yoté's bot (bots.h): alpha-beta (ai.h) over the rules' own position (yot_legal, yot_make: pure). A jump and the second
 * man it takes are two moves of the same player; the search goes on past its depth while there are jumps to make. The
 * evaluation: the men left, on the ground or in the hand, far above all; the jumps the other player threatens; the last
 * jump, which parts equals; then men at the edge and apart from each other.
 * Easy looks a move ahead with a lot of noise, medium two; and on some turns (SLIP) neither looks at all: it jumps if it
 * can, else sets a man down or steps anywhere. A man left behind another costs two here: without that, a level that sees
 * one jump ahead beats everybody who doesn't always. Hard looks at three moves
 * and all the jumps after them, a little loosely (as deep as it could, a careful person never won: tests/people_b.c).
 * Runs on the worker thread: it copies the position at entry and touches nothing else (bots.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/yote.h"

static int enc(yotmove m) { return m.kind << 10 | m.from << 5 | m.to; }
static yotmove dec(int v) { return (yotmove){(uint8_t)(v >> 10), (uint8_t)(v >> 5 & 31), (uint8_t)(v & 31)}; }

/* ---- the adapter ------------------------------------------------------------------------------------------------- */
static int a_moves(const void *st, int *out)
{
    yotmove m[YOT_MAX_MOVES];
    int n = yot_legal(st, m);
    for (int i = 0; i < n; i++) out[i] = enc(m[i]);
    return n;
}

static void a_make(void *st, int v) { yot_make(st, dec(v)); }
static int a_side(const void *st) { return ((const yotpos *)st)->side; }

static int a_over(const void *st, int *score)
{
    const yotpos *p = st;
    int o = yot_over(p);
    if (o == YOT_PLAY) return 0;
    int d = yot_left(p, p->side) - yot_left(p, !p->side);
    *score = o == YOT_DRAW ? 0 : (o == YOT_WIN0) == !p->side ? ai_win(d) : -ai_win(-d);
    return 1;
}

static uint64_t a_hash(const void *st)
{
    const yotpos *p = st;
    int late = p->quiet > YOT_QUIET - 16 ? p->quiet : 0;   /* the count matters once it can run out in the search */
    return ai_mix((uint64_t)p->men[0] << 32 | p->men[1],
                  (uint64_t)p->side | (uint64_t)p->taking << 1 | (uint64_t)p->hand[0] << 2 | (uint64_t)p->hand[1] << 6 |
                  (uint64_t)late << 10 | (uint64_t)p->last << 15);
}

#define COL(x) (0x1041041u << (x))
#define ENDS (COL(0) | COL(5))                  /* no jump along the row there; along the column: */
#define SIDES (63u | 63u << 24)

/* how a player's men stand: at the edge they can be jumped one way only, in a corner not at all; side by side they
 * leave each other fewer holes to go to, and jump over the same enemies */
static int stand(uint32_t men)
{
    int edge = yot_bits(men & ENDS) + yot_bits(men & SIDES);
    int pairs = yot_bits(men & men >> 1 & ~COL(5)) + yot_bits(men & men >> YOT_W);
    return 6 * (edge - pairs);
}

/* the side to move's view; 100 a man. The nearer the count of quiet steps, the less a lead is worth: the one ahead goes
 * for more men instead of waiting for it */
static int a_eval(const void *st)
{
    const yotpos *p = st;
    int me = p->side, foe = !me;
    int v = 100 * (yot_left(p, me) - yot_left(p, foe)) + stand(p->men[me]) - stand(p->men[foe]);
    if (p->last) v += p->last == 1 + me ? 20 : -20;
    if (p->taking) return v + 100;
    int t = yot_bits(yot_victims(p, foe));      /* a jump waiting for me can be stopped, two hardly */
    v -= t > 1 ? 110 : t ? 45 : 0;
    return v * (80 - p->quiet) / 80;
}

/* the jumps first, then what threatens the enemy's men and leaves one's own safe */
static int a_order(const void *st, int c)
{
    const yotpos *p = st;
    yotmove m = dec(c);
    int me = p->side;
    if (m.kind == YOT_JUMP) return 1000;
    yotpos q = *p;
    yot_make(&q, m);
    return 20 * (yot_bits(yot_victims(&q, me)) - 2 * yot_bits(yot_victims(&q, !me)));
}

/* past the horizon: the jumps, and of the second men the four that look best to take */
static int a_noisy(const void *st, int *out)
{
    const yotpos *p = st;
    int n = 0, c[YOT_MAX_MOVES];
    if (!p->taking && !yot_jumpers(p, p->side)) return 0;
    int all = a_moves(p, c);
    if (!p->taking) {
        for (int i = 0; i < all; i++)
            if (dec(c[i]).kind == YOT_JUMP) out[n++] = c[i];
        return n;
    }
    int s[4];
    for (int i = 0; i < all; i++) {
        int k = a_order(p, c[i]), j;
        if (n == 4 && k <= s[3]) continue;
        for (j = n < 4 ? n++ : 3; j > 0 && s[j - 1] < k; j--) s[j] = s[j - 1], out[j] = out[j - 1];
        s[j] = k;
        out[j] = c[i];
    }
    return n;
}

static const ai_game ADAPTER = {
    .size = sizeof(yotpos), .moves = a_moves, .make = a_make, .side = a_side, .over = a_over, .eval = a_eval,
    .hash = a_hash, .order = a_order, .noisy = a_noisy, .unit = 100,
};

static const int SLIP[AI_LEVELS] = {78, 38, 0};  /* turns in a hundred it doesn't look */

static int careless(const yotpos *p, ai_rng *r, yotmove *m)
{
    yotmove l[YOT_MAX_MOVES];
    int n = yot_legal(p, l), seen = 0, jump = yot_jumpers(p, p->side) != 0;
    for (int i = 0; i < n; i++)
        if ((l[i].kind == YOT_JUMP) == jump && !ai_rand_n(r, ++seen)) *m = l[i];
    return seen > 0;
}

int yob_choose(const yotpos *p, int level, uint64_t seed, yotmove *m, ai_stats *stats)
{
    ai_rng rng;
    ai_seed(&rng, ai_mix(seed, a_hash(p)));
    ai_opts o = {.budget = ai_level_budget(level), .rng = &rng, .tt_bits = 18};
    o.budget.ms = o.budget.ms * 85 / 100;       /* a margin under the level's time (a slow or busy machine) */
    level = level <= AI_EASY ? AI_EASY : level >= AI_HARD ? AI_HARD : AI_MEDIUM;
    if (!p->taking && ai_rand_n(&rng, 100) < SLIP[level]) return careless(p, &rng, m);
    switch (level) {
    case AI_EASY:   o.budget.depth = 1; o.budget.nodes = 3000; o.budget.noise = 190; break;
    case AI_MEDIUM: o.budget.depth = 2; o.budget.nodes = 9000; o.budget.noise = 60; break;
    default:        o.budget.nodes = 500000; o.budget.depth = 3; o.budget.noise = 150; break;
    }
    int v = ai_ab(&ADAPTER, p, &o, stats);
    if (v < 0) return 0;
    *m = dec(v);
    return 1;
}

static int think(int seat, int level, char *move, int cap)
{
    yotpos p = *yot_pos(yote_live());           /* the copy, at entry: nothing else is read */
    yotmove m;
    if (p.side != seat || cap < 5 || yot_over(&p) != YOT_PLAY) return 0;
    if (!yob_choose(&p, level, ai_session_seed(), &m, NULL) || ai_cancelled()) return 0;
    yot_name(m, move);
    return 1;
}

static const bot yote_bot = {.think = think, .play = yote_show};
REGISTER_BOT(yote, &yote_bot)
