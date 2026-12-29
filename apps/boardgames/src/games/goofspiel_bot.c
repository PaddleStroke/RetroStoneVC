/*
 * Attic Auction's bot (bots.h), two to four players. It knows what its seat knows (gf_view): everybody's cards left,
 * the lots left and the scores; never the bids already lying face down, nor which lot comes next.
 *   easy    bids by feel: a card somewhere about the lot's worth, one time in three just any card;
 *   medium  a sensible bidder: the card that ranks in its hand as the lot does among the lots left, a few places up
 *           or down, now and then its worst card to save the good ones (at a table of three or
 *           four that alone is no better than easy: there half its bids come from a glance at hard's search);
 *   hard    a Monte Carlo tree search for games where everybody moves at once: at each node each player keeps a mixed
 *           strategy (regret matching over the payoffs seen for its card against the best of the others' bids), so
 *           what comes out is not one best card but how often to bid each: it draws its bid from that. Nobody can read
 *           it, and nobody gains by knowing how it plays.
 * A bot of a race (bots.h, realtime) though nothing is one: all bid at the same time, so the people never wait for it;
 * its card is on the table while they still think.
 * Runs on the worker thread: it copies its own view of the position at entry and touches nothing else.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * Its moves are the game's notation: "b7", player 1 bids the 7.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/goofspiel.h"

/* ---- the game, small and fast ------------------------------------------------------------------------------------ */
typedef struct {
    uint16_t hand[GF_MAXP], left;
    uint8_t score[GF_MAXP], lot, carry, players, cancel;
} pos;

/* the others' best bid as player q meets it (with three or more and tied bids cancelling it does not tell all: the
 * payoffs seen even that out) */
static int best_other(const pos *p, const uint8_t *bid, int q)
{
    int best = 0;
    for (int r = 0; r < p->players; r++)
        if (r != q && bid[r] > best) best = bid[r];
    return best;
}

/* the round played with these bids; the next lot must then be turned up (turn_up) */
static void play(pos *p, const uint8_t *bid)
{
    unsigned tied;
    int w = gf_taker(p->cancel ? GF_CANCEL : GF_FULL, p->players, bid, &tied), stake = p->lot + p->carry;
    for (int q = 0; q < p->players; q++) p->hand[q] &= (uint16_t)~(1u << bid[q]);
    p->carry = 0;
    if (w != GF_NOBODY) p->score[w] = (uint8_t)(p->score[w] + stake);
    else if (!p->cancel) p->carry = (uint8_t)stake;
    p->lot = 0;
}

static int nth(unsigned set, int k)             /* the k-th member (from 0) */
{
    while (k--) set &= set - 1;
    return __builtin_ctz(set);
}

static void turn_up(pos *p, ai_rng *r)
{
    if (!p->left) return;
    p->lot = (uint8_t)nth(p->left, ai_rand_n(r, __builtin_popcount(p->left)));
    p->left &= (uint16_t)~(1u << p->lot);
}

static int rest_of(const pos *p)                /* the points still to win */
{
    int s = p->lot + p->carry;
    for (unsigned l = p->left; l; l &= l - 1) s += __builtin_ctz(l);
    return s;
}

/* a sensible bid: the card ranking in the hand as the stake does among the lots left, up to `off` places away */
static int sensible(const pos *p, int q, float off, int dump, ai_rng *r)
{
    unsigned h = p->hand[q];
    int k = __builtin_popcount(h), stake = p->lot + p->carry;
    if (k <= 1) return __builtin_ctz(h);
    if (dump && ai_rand_n(r, 100) < dump) return __builtin_ctz(h);
    int worse = __builtin_popcount(p->left & ((1u << (stake > 15 ? 15 : stake)) - 1));
    float at = (float)worse + ((float)ai_rand_f(r) + (float)ai_rand_f(r) - 1) * off + 0.5f;
    int i = (int)floorf(at);
    return nth(h, i < 0 ? 0 : i >= k ? k - 1 : i);
}

/* ---- the search -------------------------------------------------------------------------------------------------- */
#define NODES 12000                             /* nodes, at most */
#define BITS 15
#define ARENA (24u << 20)                       /* their numbers, bytes */
#define EXPLORE 0.12f
#define ITERS 50000                             /* about 0.08 s on a PC at the first lot, less and less after */
#define ITERS_MORE 20000                        /* three or four players: more bring nothing */
#define GLANCE 1000                             /* medium's, three or four players: a millisecond, */
#define GLANCES 50                              /* for so many of its bids (%) */

typedef struct {
    uint64_t key;
    int k, at;                                  /* the cards each; its numbers in the arena (floats) */
} node;
/* a node's numbers: for each player regret[k], strategy[k]; then a table k x k of payoffs seen, their sum and their
 * count (own card, the others' best bid): two players share one (what one wins the other loses) */
typedef struct {
    node *n;
    int32_t *slot;                              /* a hash table of nodes, -1 empty */
    float *f;
    int nn, nf, players, tables;
    ai_rng *r;
} tree;

static uint64_t key_of(const pos *p)
{
    uint64_t a = 0, b = (uint64_t)p->lot << 8 | p->carry | (uint64_t)p->left << 16;
    for (int q = 0; q < p->players; q++) a |= (uint64_t)p->hand[q] << (16 * q);
    for (int q = 0; q < p->players; q++) b = ai_mix(b, p->score[q]);
    return ai_mix(a, b) | 1;
}

static node *find(tree *t, const pos *p, int *fresh)
{
    uint64_t key = key_of(p);
    unsigned h = (unsigned)(key >> 20) & ((1u << BITS) - 1);
    *fresh = 0;
    for (; t->slot[h] >= 0; h = (h + 1) & ((1u << BITS) - 1))
        if (t->n[t->slot[h]].key == key) return &t->n[t->slot[h]];
    int k = __builtin_popcount(p->hand[0]), size = t->players * 2 * k + t->tables * 2 * k * k;
    if (t->nn >= NODES || t->nf + size > (int)(ARENA / sizeof(float))) return NULL;
    node *n = &t->n[t->nn];
    t->slot[h] = t->nn++;
    n->key = key;
    n->k = k;
    n->at = t->nf;
    memset(t->f + n->at, 0, sizeof(float) * (size_t)size);
    t->nf += size;
    *fresh = 1;
    return n;
}

/* what the players make of the end (0..1): the win for the most part, a little of the points */
static void payoff(const pos *p, float *u)
{
    int best = 0, k = 0, sum = 0;
    for (int q = 0; q < p->players; q++) {
        sum += p->score[q];
        if (p->score[q] > best) best = p->score[q], k = 0;
        k += p->score[q] == best;
    }
    for (int q = 0; q < p->players; q++) {
        float win = p->score[q] == best ? 1.0f / (float)k : 0;
        float part = sum ? (float)p->score[q] / (float)sum : 1.0f / (float)p->players;
        u[q] = 0.8f * win + 0.2f * part;
    }
}

static int settled(const pos *p)                /* over, or nobody can catch the leader */
{
    if (!p->hand[0]) return 1;
    int lead = 0, second = 0;
    for (int q = 0; q < p->players; q++) {
        if (p->score[q] > lead) second = lead, lead = p->score[q];
        else if (p->score[q] > second) second = p->score[q];
    }
    return lead - second > rest_of(p);
}

static void playout(pos *p, float *u, ai_rng *r)
{
    while (!settled(p)) {
        uint8_t bid[GF_MAXP];
        for (int q = 0; q < p->players; q++) bid[q] = (uint8_t)sensible(p, q, 2.6f, 9, r);
        play(p, bid);
        turn_up(p, r);
    }
    payoff(p, u);
}

static void mixed(const float *regret, int k, float *s)   /* regret matching */
{
    float sum = 0;
    for (int i = 0; i < k; i++) sum += s[i] = regret[i] > 0 ? regret[i] : 0;
    for (int i = 0; i < k; i++) s[i] = sum > 0 ? s[i] / sum : 1.0f / (float)k;
}

static int drawn(const float *s, int k, ai_rng *r)
{
    float x = (float)ai_rand_f(r);
    for (int i = 0; i < k; i++)
        if ((x -= s[i]) < 0) return i;
    for (int i = k - 1; i > 0; i--)
        if (s[i] > 0) return i;
    return 0;
}

static void iterate(tree *t, pos *p, float *u)
{
    int fresh = 1;
    if (settled(p)) { payoff(p, u); return; }
    node *n = find(t, p, &fresh);
    if (!n) { playout(p, u, t->r); return; }
    int k = n->k, np = t->players, at = n->at, a[GF_MAXP], m[GF_MAXP];
    float s[GF_MAXP][GF_CARDS];
    uint8_t bid[GF_MAXP];
    for (int q = 0; q < np; q++) {
        mixed(t->f + at + 2 * k * q, k, s[q]);
        a[q] = ai_rand_f(t->r) < EXPLORE ? ai_rand_n(t->r, k) : drawn(s[q], k, t->r);
        bid[q] = (uint8_t)nth(p->hand[q], a[q]);
    }
    for (int q = 0; q < np; q++) {              /* the others' best bid, as its place among the cards they hold */
        int b = best_other(p, bid, q);
        if (np == 2) { m[q] = a[1 - q]; continue; }
        m[q] = __builtin_popcount(0xffffu & ((1u << b) - 1) & ((1u << (GF_CARDS + 1)) - 2));
        m[q] = m[q] * k / GF_CARDS;             /* (more than two: about how good it is) */
    }
    play(p, bid);
    turn_up(p, t->r);
    if (fresh) playout(p, u, t->r);
    else iterate(t, p, u);

    float *f = t->f + at, *tab = f + 2 * k * np;
    if (np == 2) {
        float *x = tab + 2 * (a[0] * k + a[1]);
        x[0] += u[0], x[1] += 1;
    } else {
        for (int q = 0; q < np; q++) {
            float *x = tab + 2 * k * k * q + 2 * (a[q] * k + m[q]);
            x[0] += u[q], x[1] += 1;
        }
    }
    for (int q = 0; q < np; q++) {
        float *reg = f + 2 * k * q, *avg = reg + k;
        for (int i = 0; i < k; i++) {
            avg[i] += s[q][i];
            if (i == a[q]) continue;
            const float *x = np != 2 ? tab + 2 * k * k * q + 2 * (i * k + m[q]) :
                             q ? tab + 2 * (m[q] * k + i) : tab + 2 * (i * k + m[q]);
            if (x[1] > 0) reg[i] += (np == 2 && q ? 1 - x[0] / x[1] : x[0] / x[1]) - u[q];
        }
    }
}

/* the hard level's mix over seat q's cards (lowest first): the average strategy, its crumbs swept off; 0: cancelled */
static int solve(const pos *root, int q, long iters, double ms, ai_rng *r, float *s)
{
    int k = __builtin_popcount(root->hand[q]), ok = 0;
    long i = 0;
    tree t = {.players = root->players, .tables = root->players == 2 ? 1 : root->players, .r = r};
    t.n = malloc(sizeof *t.n * NODES);
    t.slot = malloc(sizeof *t.slot << BITS);
    t.f = malloc(ARENA);
    for (int c = 0; c < k; c++) s[c] = 1.0f / (float)k;
    if (t.n && t.slot && t.f) {
        memset(t.slot, 0xff, sizeof *t.slot << BITS);
        double t0 = ai_now_ms();
        ok = 1;
        for (; i < iters; i++) {
            if (!(i & 255)) {
                if (ai_cancelled()) { ok = 0; break; }
                if (ai_now_ms() - t0 > ms) break;
            }
            pos p = *root;
            float u[GF_MAXP];
            iterate(&t, &p, u);
            if (i == iters / 5) {               /* the first tries were blind: their strategies forgotten */
                int fresh;
                node *n = find(&t, root, &fresh);
                if (n) for (int c = 0; c < root->players; c++)
                    memset(t.f + n->at + 2 * k * c + k, 0, sizeof(float) * (size_t)k);
            }
        }
        int fresh;
        node *n = find(&t, root, &fresh);
        if (n && !fresh) {
            const float *avg = t.f + n->at + 2 * k * q + k;
            float sum = 0, kept = 0;
            for (int c = 0; c < k; c++) sum += avg[c];
            if (sum > 0) {
                for (int c = 0; c < k; c++) {
                    s[c] = avg[c] / sum;
                    if (s[c] < 0.04f) s[c] = 0;
                    kept += s[c];
                }
                for (int c = 0; c < k; c++) s[c] = kept > 0 ? s[c] / kept : 1.0f / (float)k;
            }
        }
    }
    free(t.n);
    free(t.slot);
    free(t.f);
    return ok;
}

static int think(int seat, int level, char *move, int cap)
{
    gf_pos v;
    gf_view(&goofspiel_live()->pos, seat, &v);  /* at entry: what the seat knows */
    if (cap < 8 || v.over || seat < 0 || seat >= v.players || v.bid[seat] || !v.hand[seat] || ai_cancelled()) return 0;
    level = level <= AI_EASY ? AI_EASY : level >= AI_HARD ? AI_HARD : AI_MEDIUM;
    pos p = {.left = v.left, .lot = v.lot, .carry = v.carry, .players = v.players, .cancel = v.variant == GF_CANCEL};
    for (int q = 0; q < v.players; q++) p.hand[q] = v.hand[q], p.score[q] = v.score[q];
    ai_rng r;
    ai_seed(&r, ai_mix(ai_session_seed(), (uint64_t)v.round * 8 + (uint64_t)seat));
    int card;
    if (level == AI_EASY) card = ai_rand_n(&r, 3) ? sensible(&p, seat, 6, 0, &r)
                                                  : nth(p.hand[seat], ai_rand_n(&r, __builtin_popcount(p.hand[seat])));
    else if (level == AI_MEDIUM && (p.players == 2 || ai_rand_n(&r, 100) >= GLANCES)) card = sensible(&p, seat, 3.2f, 12, &r);
    else {
        ai_budget b = ai_level_budget(level);
        float s[GF_CARDS];
        if (!solve(&p, seat, level != AI_HARD ? GLANCE : p.players == 2 ? ITERS : ITERS_MORE, 0.7 * b.ms, &r, s)) return 0;
        card = nth(p.hand[seat], drawn(s, __builtin_popcount(p.hand[seat]), &r));
    }
    snprintf(move, (size_t)cap, "%c%d", 'a' + seat, card);
    return !ai_cancelled();
}

static int actor(void)                          /* a bot still to bid; else whoever is next */
{
    const gf_pos *p = &goofspiel_live()->pos;
    int q = gf_bot_turn(p, bot_seats());
    return q >= 0 ? q : gf_turn(p, bot_seats());
}

static const bot goofspiel_bot = {.think = think, .actor = actor, .play = goofspiel_show, .realtime = 1};
REGISTER_BOT(goofspiel, &goofspiel_bot)
