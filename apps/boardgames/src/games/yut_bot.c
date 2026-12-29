/*
 * Yut's bot (bots.h), two or three players, or four in two teams. The throw is a move: "roll", played by yut_show()
 * with the game's own sticks, as a tap throws them; then the bot chooses which man takes which waiting throw.
 *   easy    a quick player's sense, and an absent mind: a capture, a short cut, the furthest man home, often enough
 *           something merely good;
 *   medium  the position after each choice weighed: the turns each man (or stack) still needs, by the sticks' odds,
 *           and what the next player's throw may send back;
 *   hard    the same weighing a few throws ahead: expectiminimax (ai_expecti) over the sticks' odds, the throws
 *           earned, the enemy answering with its best (three players: both others against it).
 * Runs on the worker thread: it copies the position at entry and touches nothing else (bots.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/yut.h"

#define TURN 100                                /* the unit: a turn, in hundredths */

/* the turns a man alone still needs from each place to get home, in hundredths (the odds of yu_odds(), a 4 or a 5
 * being a turn for nothing; tests/ai_yut_test.c works them out again) */
static const int16_t NEED[YU_POINTS + 1] = {
    620, 588, 543, 523, 522, 358, 482, 439, 417, 412, 266, 366, 333, 299, 266, 232, 199, 167, 129, 97,
    84, 338, 341, 167, 299, 266, 232, 199, 129, 97, 0
};

typedef struct { ypos p; int me; } state;       /* me: the side the search plays for */

/* a side's turns to go: each man, or stack, once */
static int turns(const ypos *p, int s)
{
    int v = 0;
    for (int i = 0; i < YU_MEN; i++)
        if (!p->at[s][i] || yu_first(p, s, i) == i) v += NEED[p->at[s][i]];
    return v;
}

/* what side s, about to throw, may expect of its best capture (hundredths of a turn) */
static int hunt(const ypos *p, int s)
{
    int sum = 0;
    for (int v = 0; v < YU_THROWS; v++) {
        int odds = yu_odds(v, p->back), best = 0;
        if (!odds) continue;
        for (int i = 0; i < YU_MEN; i++) {
            if (yu_first(p, s, i) != i) continue;
            int to = yu_walk(p->at[s][i], p->slant[s] >> i & 1, v, NULL, NULL, NULL);
            if (to <= 0 || to >= YU_HOME) continue;
            for (int e = 0, g; e < yu_sides(p); e++) {
                if (e == s) continue;
                g = 0;
                for (int j = 0; j < YU_MEN; j++) g += p->at[e][j] == to;
                if (g) g = g * NEED[0] - NEED[to] + TURN;
                if (g > best) best = g;
            }
        }
        sum += odds * best;
    }
    return sum / YU_ODDS;
}

/* the position for side me (hundredths of a turn) */
static int judge(const ypos *p, int me)
{
    int n = yu_sides(p), mover = yu_side(p, p->turn), near = 1 << 20, all = 0;
    if (p->winner >= 0) return yu_side(p, p->winner) == me ? 100000 : -100000;
    for (int s = 0; s < n; s++) {
        if (s == me) continue;
        int t = turns(p, s) - (s == mover ? TURN / 2 + TURN * yu_waiting(p) : 0);
        all += t;
        if (t < near) near = t;
    }
    int v = (n == 2 ? near : (2 * near + all / (n - 1)) / 3) - turns(p, me);
    if (me == mover) v += TURN / 2 + TURN * yu_waiting(p);
    int h = hunt(p, mover);
    return mover == me ? v + h : v - (n == 2 ? h : 2 * h / 3);
}

/* ---- the choices ------------------------------------------------------------------------------------------------- */
#define CHOICES (YU_MEN * YU_THROWS)

/* the mover's choices, man * 8 + throw: one for each place and each different throw waiting */
static int choices(const ypos *p, int *out)
{
    int n = 0, s = yu_side(p, p->turn);
    if (p->phase != YU_MOVE) return 0;
    for (int v = YU_THROWS - 1; v >= 0; v--) {
        if (!p->wait[v]) continue;
        for (int i = 0; i < YU_MEN; i++)
            if (yu_first(p, s, i) == i && yu_dest(p, i, v) >= 0) out[n++] = i * 8 + v;
    }
    return n;
}

/* a choice by rule of thumb: men sent back, turns saved, two men made one */
static int quick(const ypos *p, int c)
{
    ypos q = *p;
    int s = yu_side(p, p->turn), man = c / 8, was = p->at[s][man], v = 90 * (yu_takes(p, man, c % 8) > 0);
    v += 150 * yu_takes(p, man, c % 8);
    yu_pos_move(&q, man, c % 8);
    v += turns(p, s) - turns(&q, s);
    if (q.at[s][man] == YU_HOME && was) v += 30;
    return v;
}

static int best_of(const ypos *p, ai_rng *r, int noise, int careful)
{
    int c[CHOICES], n = choices(p, c), best = c[0], bs = 0, me = yu_side(p, p->turn);
    for (int i = 0; i < n; i++) {
        int s;
        if (careful) {
            ypos q = *p;
            yu_pos_move(&q, c[i] / 8, c[i] % 8);
            s = judge(&q, me);
        } else {
            s = quick(p, c[i]);
        }
        if (noise) s += ai_rand_n(r, noise);
        if (i == 0 || s > bs) best = c[i], bs = s;
    }
    return best;
}

/* ---- hard: expectiminimax (ai_expecti), the sticks a chance node ---------------------------------------------- */

static int a_moves(const void *st, int *out)
{
    return choices(&((const state *)st)->p, out);
}

static int a_chance(const void *st, int *out, int *w)
{
    const state *s = st;
    int n = 0;
    if (s->p.phase != YU_THROW) return 0;
    for (int v = 0; v < YU_THROWS; v++)
        if (yu_odds(v, s->p.back)) out[n] = v, w[n++] = yu_odds(v, s->p.back);
    return n;
}

static void a_make(void *st, int m)
{
    state *s = st;
    if (s->p.phase == YU_THROW) yu_pos_throw(&s->p, m);
    else yu_pos_move(&s->p, m / 8, m % 8);
}

static int a_side(const void *st) { const state *s = st; return yu_side(&s->p, s->p.turn) != s->me; }

static int a_over(const void *st, int *score)
{
    const state *s = st;
    if (s->p.winner < 0) return 0;              /* (the mover has just won: turn stays on the winner) */
    int left = 0;
    for (int e = 0; e < yu_sides(&s->p); e++) left += YU_MEN - yu_home(&s->p, e);
    *score = ai_win(left);
    return 1;
}

static int a_eval(const void *st)
{
    const state *s = st;
    int v = judge(&s->p, s->me);
    return a_side(st) ? -v : v;
}

static uint64_t a_hash(const void *st)
{
    const state *s = st;
    const ypos *p = &s->p;
    uint64_t h = 0;
    for (int e = 0; e < yu_sides(p); e++) {
        uint64_t k = 0;
        for (int i = 0; i < YU_MEN; i++) k = k << 8 | p->at[e][i];
        h = ai_mix(h, k << 8 | p->slant[e]);
    }
    uint64_t w = 0;
    for (int v = 0; v < YU_THROWS; v++) w = w << 4 | p->wait[v];
    return ai_mix(h, w << 8 | (uint64_t)p->turn << 4 | p->phase);
}

static int a_order(const void *st, int m) { return quick(&((const state *)st)->p, m); }

static const ai_game ADAPTER = {
    .size = sizeof(state), .moves = a_moves, .make = a_make, .side = a_side, .over = a_over, .eval = a_eval,
    .hash = a_hash, .order = a_order, .chance = a_chance, .unit = TURN,
};

/* the choice (man * 8 + throw) for the position p, at a level; -1: none */
int yub_choose(const ypos *p, int level, uint64_t seed, ai_stats *stats)
{
    int c[CHOICES], n = choices(p, c);
    if (stats) memset(stats, 0, sizeof *stats);
    if (n <= 1) return n ? c[0] : -1;
    state s = {.p = *p, .me = yu_side(p, p->turn)};
    ai_rng r;
    ai_seed(&r, ai_mix(seed, a_hash(&s)));
    if (level <= AI_EASY) return best_of(p, &r, ai_rand_n(&r, 2) ? 500 : 1200, 0);
    if (level == AI_MEDIUM) return best_of(p, &r, 300, 1);
    ai_opts o = {.budget = ai_level_budget(AI_HARD), .rng = &r, .tt_bits = 16};
    o.budget.depth = 0;
    o.budget.nodes = 120000;
    return ai_expecti(&ADAPTER, &s, &o, stats);
}

static int think(int seat, int level, char *move, int cap)
{
    ypos p = yut_live()->pos;                   /* the copy, at entry: nothing else is read */
    if (p.phase == YU_OVER || p.turn != seat || cap < 5) return 0;
    if (p.phase == YU_THROW) {                  /* the sticks are the game's: the bot only throws them */
        strcpy(move, "roll");
        return 1;
    }
    int c = yub_choose(&p, level, ai_session_seed(), NULL);
    if (c < 0 || ai_cancelled()) return 0;
    move[0] = (char)('a' + c / 8);
    move[1] = (char)(c % 8 == YU_BACK ? '-' : '0' + c % 8);
    move[2] = 0;
    return 1;
}

static const bot yut_bot = {.think = think, .play = yut_show};
REGISTER_BOT(yut, &yut_bot)
