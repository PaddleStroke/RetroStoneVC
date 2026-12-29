/*
 * Tipping Tide's bot (bots.h): the AI kit's alpha-beta on the dry moves only (a player without one has lost).
 * A position is worth the points scored, what the heaviest members ashore can still hope for, and the dry moves each
 * side has: as they run out, they decide. The levels: how far it looks, and how loose its hand is (in points); easy
 * sees its own move only, and misjudges the lean now and then.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/lastplank.h"

static int g_moves(const void *st, int *out) { return lp_moves(st, 1, out); }
static void g_make(void *st, int move) { lp_make(st, move); }
static int g_side(const void *st) { return ((const lp_pos *)st)->side; }

static int g_over(const void *st, int *score)
{
    const lp_pos *p = st;
    int r = lp_result(p), m[AI_MAX_MOVES];
    if (r < 0) {
        if (lp_moves(p, 1, m)) return 0;
        *score = -ai_win(0);                    /* whatever it does, it gets wet */
        return 1;
    }
    *score = r == 2 ? 0 : r == p->side ? ai_win(0) : -ai_win(0);
    return 1;
}

static int g_eval(const void *st)
{
    const lp_pos *p = st;
    lp_pos q = *p;
    int m[AI_MAX_MOVES], me = p->side, mine = lp_moves(p, 1, m);
    q.side = !me;
    int theirs = lp_moves(&q, 1, m), left = lp_total(p->variant) - p->ply;
    int v = 100 * (lp_score(p, me) - lp_score(p, !me));
    v += (mine - theirs) * (left < 6 ? 25 : 10);
    if (theirs < 4) v += (4 - theirs) * 300;
    if (mine < 4) v -= (4 - mine) * 300;
    return v;
}

static uint64_t g_hash(const void *st)
{
    const lp_pos *p = st;
    uint64_t a = 0, b = 0;
    for (int i = 0; i < LP_PLACES; i++) {
        uint64_t c = p->who[i] < 0 ? 0 : (uint64_t)(1 + p->who[i] * 10 + p->kind[i]);
        if (i < 8) a = a << 6 | c;
        else b = b << 6 | c;
    }
    return ai_mix(a ^ (uint64_t)p->side << 60, b);
}

static int g_order(const void *st, int move)
{
    const lp_pos *p = st;
    int d = lp_stop(p, move) - lp_board_of(p->variant)->mid, w = lp_weight(lp_kind(move)) * d;
    return w < 0 ? -w : w;
}

static const ai_game GAME = {
    .size = sizeof(lp_pos), .moves = g_moves, .make = g_make, .side = g_side, .over = g_over, .eval = g_eval,
    .hash = g_hash, .order = g_order, .unit = 100,
};

/* no dry move left: it goes with a splash, as far down as it can */
static int plunge(const lp_pos *p)
{
    int m[AI_MAX_MOVES], n = lp_moves(p, 0, m), best = AI_NONE, top = -1;
    for (int i = 0; i < n; i++) {
        int d = lp_dip(p->variant, lp_lean(p, m[i]));
        if (d > top) { top = d; best = m[i]; }
    }
    return best;
}

/* a move that ends just under the sea: the easy level misjudges the lean now and then */
static int slip(const lp_pos *p, ai_rng *rng)
{
    int m[AI_MAX_MOVES], n = lp_moves(p, 0, m), pick = AI_NONE, seen = 0;
    for (int i = 0; i < n; i++) {
        int over = lp_dip(p->variant, lp_lean(p, m[i])) - lp_sea(p->variant, p->ply + 1);
        if (over > 0 && over < 40 && !ai_rand_n(rng, ++seen)) pick = m[i];
    }
    return pick;
}

static int think(int seat, int level, char *move, int cap)
{
    lp_pos p = *lp_now(lastplank_live());       /* the copy, at entry: nothing else is read */
    if (lp_result(&p) >= 0 || p.side != seat || cap < 8 || ai_cancelled()) return 0;
    ai_rng rng;
    ai_seed(&rng, ai_mix(ai_session_seed(), g_hash(&p)));
    int m[AI_MAX_MOVES], best = AI_NONE;
    if (!lp_moves(&p, 1, m)) best = plunge(&p);
    else if (level == AI_EASY && p.ply > 3 && ai_rand_n(&rng, 100) < 9) best = slip(&p, &rng);
    if (best == AI_NONE) {
        ai_opts o = {.budget = ai_level_budget(level), .rng = &rng};
        if (level == AI_EASY) o.budget.depth = 1, o.budget.noise = 1600;
        else if (level == AI_MEDIUM) o.budget.depth = 2, o.budget.noise = 600;
        else o.budget.nodes = 60000, o.budget.noise = 40, o.tt_bits = 16;
        best = ai_ab(&GAME, &p, &o, NULL);
    }
    if (best == AI_NONE || ai_cancelled()) return 0;
    lp_write(best, move);
    return 1;
}

static const bot lastplank_bot = {.think = think, .play = lastplank_show};
REGISTER_BOT(lastplank, &lastplank_bot)
