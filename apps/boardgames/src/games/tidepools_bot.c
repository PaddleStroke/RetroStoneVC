/*
 * Ebb and Claw's bot (bots.h), every beach: the kit's alpha-beta (ai.h) over whole moves, the tide's step with each.
 * The tide table is known, so nothing is left to chance: the search sees every flood within its depth. The evaluation
 * past it: the pearls won; the pools held, each worth more the sooner the sea comes for it (there is less time to take
 * it back); the crabs on the beach (one afloat costs a move), less one about to float off, a little for the middle.
 * Hard looks three moves ahead, a little unsure of its scores: a careful person has a chance. Medium does the
 * same with more noise, but three times in five it only takes the most pools it can, as people do. Easy sees its own
 * move and the tide's step after it only, with a lot of noise, and one time in five it doesn't look at the tide at
 * all: it leaves crabs in the way of the water.
 * Runs on the worker thread: it copies the position at entry and touches nothing else (bots.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdlib.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/tidepools.h"

/* the search's own table, made once a think: when the sea comes over each height next */
typedef struct {
    tide_beach b;
    uint8_t soon[TIDE_MAX + 1][TIDE_HIGH + 1];
} look;
typedef struct { tide_pos p; const look *l; } node;   /* the look is the think's own copy, never the live game */

static void look_make(look *l, const tide_beach *b)
{
    l->b = *b;
    for (int t = 0; t <= b->turns; t++)
        for (int h = 0; h <= TIDE_HIGH; h++) {
            l->soon[t][h] = TIDE_NEVER;
            for (int u = t + 1; u <= b->turns; u++)
                if (b->tide[u] >= h && b->tide[u - 1] < h) { l->soon[t][h] = (uint8_t)(u - t); break; }
        }
}

static int g_moves(const void *st, int *out) { const node *n = st; return tide_moves(&n->l->b, &n->p, out); }
static void g_make(void *st, int m) { node *n = st; tide_make(&n->l->b, &n->p, m); }
static int g_side(const void *st) { return ((const node *)st)->p.side; }

static int g_over(const void *st, int *score)
{
    const node *n = st;
    if (!tide_over(&n->l->b, &n->p)) return 0;
    int me = n->p.side, w = tide_lead(&n->p);
    int d = 4 * (n->p.pearls[me] - n->p.pearls[!me]) + n->p.sea[!me] - n->p.sea[me];   /* 3 crabs: under a pearl */
    *score = w > 1 ? 0 : w == me ? ai_win(d) : -ai_win(-d);
    return 1;
}

static int g_eval(const void *st)
{
    const node *n = st;
    const tide_pos *p = &n->p;
    const uint8_t *soon = n->l->soon[p->ply];
    int me = p->side, v = 100 * (p->pearls[me] - p->pearls[!me]);
    for (int c = 0; c < TIDE_CELLS; c++) {
        int s = soon[n->l->b.h[c]];
        if (p->pool[c] && s < TIDE_NEVER) {
            int w = n->l->b.v[c] * (s <= 1 ? 90 : s <= 3 ? 60 : s <= 6 ? 35 : 20);
            v += p->pool[c] - 1 == me ? w : -w;
        }
        if (p->crab[c]) {
            int w = 15 - abs(TIDE_Y(c) - TIDE_N / 2) + (TIDE_N / 2 - abs(TIDE_X(c) - TIDE_N / 2)) / 2;
            if (s <= 1) w -= 14;
            v += p->crab[c] - 1 == me ? w : -w;
        }
    }
    return v;
}

static int g_order(const void *st, int m)
{
    const node *n = st;
    const tide_beach *b = &n->l->b;
    int s = tide_step(m), k = 0;
    if (!s) return 0;
    for (int c = TIDE_FROM(m) + s;; c += s) {
        if (b->v[c] && n->p.pool[c] != n->p.side + 1) k += 50 * b->v[c];
        if (c == TIDE_TO(m)) break;
    }
    int q = tide_shove(b, &n->p, m);
    return k + (q == TIDE_SEA ? 40 : q >= 0 ? 20 : 0);
}

static uint64_t g_hash(const void *st)
{
    const node *n = st;
    uint64_t h = 1469598103934665603ull, w = 0;
    for (int c = 0; c < TIDE_CELLS; c++) {      /* two bits a crab, two a pool: sixteen squares a word */
        w = w << 4 | (uint64_t)(n->p.crab[c] << 2 | n->p.pool[c]);
        if (c % 16 == 15 || c == TIDE_CELLS - 1) { h = ai_mix(h, w); w = 0; }
    }
    return ai_mix(h, (uint64_t)n->p.ply << 32 | (uint64_t)n->p.pearls[0] << 16 | (uint64_t)n->p.pearls[1] << 8 |
                         (uint64_t)(n->p.sea[0] << 4 | n->p.sea[1]));
}

static const ai_game GAME = {
    .size = sizeof(node), .moves = g_moves, .make = g_make, .side = g_side, .over = g_over, .eval = g_eval,
    .hash = g_hash, .order = g_order, .unit = 100,
};

/* easy, its head in the clouds: the move that takes the most pools, wherever the water is */
static int careless(const node *n, ai_rng *r)
{
    int m[TIDE_MOVES], k = tide_moves(&n->l->b, &n->p, m), best = m[0], top = -1;
    for (int i = 0; i < k; i++) {
        int v = g_order(n, m[i]) + ai_rand_n(r, 60);
        if (v > top) { top = v; best = m[i]; }
    }
    return best;
}

static int think(int seat, int level, char *move, int cap)
{
    const tide_game *live = tidepools_live();
    look *l = malloc(sizeof *l);
    if (!l) return 0;
    look_make(l, &live->b);                     /* the copies, at entry: nothing else is read */
    node root;
    memset(&root, 0, sizeof root);
    root.p = *tide_now(live);
    root.l = l;
    if (root.p.side != seat || tide_over(&l->b, &root.p) || cap < 8) { free(l); return 0; }
    ai_rng rng;
    ai_seed(&rng, ai_mix(ai_session_seed(), g_hash(&root)));
    ai_opts o = {.budget = ai_level_budget(level), .rng = &rng};
    int m = AI_NONE;
    if (level == AI_EASY) {
        o.budget.depth = 1;
        o.budget.noise = 700;
        if (!ai_rand_n(&rng, 5)) m = careless(&root, &rng);
    } else if (level == AI_MEDIUM) {
        o.budget.depth = 3;                     /* (three, not two: an even depth favours one side of a tide table) */
        o.budget.noise = 150;
        if (ai_rand_n(&rng, 100) < 62) m = careless(&root, &rng);
    } else {
        o.budget.nodes = 20000;
        o.budget.depth = 3;
        o.budget.noise = 60;                    /* no two games alike */
        o.tt_bits = 17;
    }
    if (m == AI_NONE) m = ai_ab(&GAME, &root, &o, NULL);
    free(l);
    if (m == AI_NONE || ai_cancelled()) return 0;
    tide_write(m, move);
    return 1;
}

static const bot tidepools_bot = {.think = think, .play = tidepools_show};
REGISTER_BOT(tidepools, &tidepools_bot)
