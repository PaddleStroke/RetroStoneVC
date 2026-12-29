/*
 * River Bend's bot (bots.h), every valley: the kit's alpha-beta (ai.h) over the tiles at the two mouths and the mills
 * to build; nothing is left to chance or hidden. The evaluation: the points; for each mill the bends it may still get
 * (a dry bed that goes round it already is worth more than an empty square beside it, and the more the mill has turned
 * the more its next bend gives); the mills and the crossings in hand.
 * Hard looks four moves ahead, with little noise. Medium looks at its move and the answer, with some noise on its
 * scores. Easy sees what its own move does and little else, with a lot of noise.
 * Runs on the worker thread: it copies the position at entry and touches nothing else (bots.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/riverbend.h"

static int g_moves(const void *st, int *out) { return riv_moves(st, out); }
static void g_make(void *st, int m) { riv_make(st, m); }
static int g_side(const void *st) { return ((const riv_pos *)st)->side; }

static int g_over(const void *st, int *score)
{
    const riv_pos *p = st;
    if (!riv_over(p)) return 0;
    int d = p->points[p->side] - p->points[!p->side];
    *score = d >= 0 ? ai_win(d) : -ai_win(-d);  /* as many each: the one who ended the game loses */
    return 1;
}

static int g_eval(const void *st)
{
    const riv_pos *p = st;
    int me = p->side, n = p->n;
    int v = 100 * (p->points[me] - p->points[!me]) + 60 * (p->hand[me] - p->hand[!me]) +
            8 * (p->flumes[me] - p->flumes[!me]);
    for (int y = 1; y < n; y++)
        for (int x = 1; x < n; x++) {
            int k = riv_corner(x, y), w = 0;
            if (!p->mill[k]) continue;
            /* the four squares round it, and the tile and the bed there that go round it */
            const int c[4] = {(y - 1) * n + x, (y - 1) * n + x - 1, y * n + x - 1, y * n + x};
            static const uint8_t TILE[4] = {RIV_NW, RIV_NE, RIV_NW, RIV_NE}, BED[4] = {0, 0, 1, 1};
            for (int i = 0; i < 4; i++) {
                if (!p->tile[c[i]]) w += 9;
                else if (p->tile[c[i]] == TILE[i] && !(p->wet[c[i]] >> BED[i] & 1)) w += 22;
            }
            w = w * (1 + p->bends[k]) * 3 / 4;
            v += p->mill[k] - 1 == me ? w : -w;
        }
    return v;
}

static int g_order(const void *st, int m)
{
    const riv_pos *p = st;
    int me = p->side;
    if (m >= RIV_BUILD) {
        int b = p->bends[m - RIV_BUILD];
        return 50 * b * (b + 1) - 50;
    }
    riv_pos q = *p;
    riv_make(&q, m);
    return 100 * (q.points[me] - p->points[me] - q.points[!me] + p->points[!me]);
}

static uint64_t g_hash(const void *st)
{
    uint64_t h = 1469598103934665603ull, w;
    const char *b = st;
    for (size_t i = 0; i < sizeof(riv_pos); i += 8) {   /* bytes only, no holes */
        size_t k = sizeof(riv_pos) - i < 8 ? sizeof(riv_pos) - i : 8;
        w = 0;
        memcpy(&w, b + i, k);
        h = ai_mix(h, w);
    }
    return h;
}

static const ai_game GAME = {
    .size = sizeof(riv_pos), .moves = g_moves, .make = g_make, .side = g_side, .over = g_over, .eval = g_eval,
    .hash = g_hash, .order = g_order, .unit = 100,
};

static int think(int seat, int level, char *move, int cap)
{
    const riv_game *live = riverbend_live();
    const riv_pos root = *riv_now(live);        /* the copy, at entry: nothing else is read */
    if (root.side != seat || riv_over(&root) || cap < 4) return 0;
    ai_rng rng;
    ai_seed(&rng, ai_mix(ai_session_seed(), g_hash(&root)));
    ai_opts o = {.budget = ai_level_budget(level), .rng = &rng};
    if (level == AI_EASY) {
        o.budget.depth = 1;
        o.budget.noise = 600;
    } else if (level == AI_MEDIUM) {
        o.budget.depth = 2;
        o.budget.noise = 320;
    } else {
        o.budget.nodes = 20000;
        o.budget.depth = 4;                     /* (deeper, a careful person never won: tests/people_b.c) */
        o.budget.noise = 70;                    /* no two games alike */
        o.tt_bits = 17;
    }
    int m = ai_ab(&GAME, &root, &o, NULL);
    if (m == AI_NONE || ai_cancelled()) return 0;
    riv_write(&root, m, move);
    return 1;
}

static const bot riverbend_bot = {.think = think, .play = riverbend_show};
REGISTER_BOT(riverbend, &riverbend_bot)
