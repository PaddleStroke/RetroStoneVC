/*
 * Cut and Join's bot (bots.h). It plays by the clock as a person does: its goat gets its breath back, it looks at the
 * board for a while (cj_bot_pause: the lower the level, the longer), then it moves by what lies there at that moment.
 * How far a goat is from the meadow is felt from its ropes as wires, planks as thick ones, a current from bank to bank
 * (as Shannon's own machine did it): few ropes left and many ways round, little resistance.
 *   easy    slow; follows a shortest way, cuts a rope of the other's now and then; its mind is often elsewhere, it may
 *           not see the rope that ends the round.
 *   medium  as quick as a person who knows the game; mostly builds, mostly sees that rope.
 *   hard    quick; looks three moves ahead, its own and the other's in turn, and does not always take the very best rope
 *           (quicker, a careful person never won a match; slower, whoever only builds beats it: tests/people_b.c).
 * Bridging alone is no way to win: the other one has laid planks and cut nothing yet (easy: laid two), and easy mostly
 * cuts a rope of its shortest way, medium the one that costs it most.
 * Easy and medium take their time while they are ahead in rounds: the match stays one.
 * The screen says when a seat is due (cutjoin_due), so think() answers in a few milliseconds and never waits; it is a
 * bot of a race (realtime): nobody waits for it.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/cutjoin.h"

#define WIDE 9                                  /* the moves hard looks at in a position */
#define WON 1000.0f

int cj_bot_pause(int level, int lead, uint32_t r)
{
    static const int LEAST[AI_LEVELS] = {1250, 340, 150}, MORE[AI_LEVELS] = {1500, 670, 330}, EASE[AI_LEVELS] = {500, 900, 0};
    level = level < 0 ? 0 : level >= AI_LEVELS ? AI_LEVELS - 1 : level;
    return LEAST[level] + (int)(r % (uint32_t)MORE[level]) + (lead > 0 ? lead * EASE[level] : 0);
}

/* the resistance from the cliff to the meadow, a bare rope 1, planks next to nothing; 50: no way */
static float resistance(const cj_map *m, const uint8_t *rope)
{
    double A[CJ_NODES][CJ_NODES + 1] = {{0}}, v[CJ_NODES], out[CJ_NODES], flow = 0;
    int n = m->nodes;
    for (int r = 0; r < m->ropes; r++) {
        if (rope[r] == CJ_GONE) continue;
        double g = rope[r] == CJ_PLANKS ? 1000 : 1;
        int a = m->a[r], b = m->b[r];
        A[a][a] += g;
        A[b][b] += g;
        A[a][b] -= g;
        A[b][a] -= g;
    }
    for (int j = 0; j < n; j++) out[j] = A[0][j];
    for (int i = 0; i < n; i++) A[i][i] += 1e-9;    /* a pillar cut off: no current */
    for (int c = 0; c < 2; c++) {
        memset(A[c], 0, sizeof A[c]);
        A[c][c] = 1;
        A[c][n] = c;
    }
    for (int i = 0; i < n; i++)                 /* (the diagonal leads: no pivoting needed) */
        for (int k = i + 1; k < n; k++) {
            double f = A[k][i] / A[i][i];
            if (f == 0) continue;
            for (int j = i; j <= n; j++) A[k][j] -= f * A[i][j];
        }
    for (int i = n - 1; i >= 0; i--) {
        double s = A[i][n];
        for (int j = i + 1; j < n; j++) s -= A[i][j] * v[j];
        v[i] = s / A[i][i];
    }
    for (int j = 0; j < n; j++) flow -= out[j] * v[j];
    return flow < 0.02 ? 50 : (float)(1 / flow);
}

static float far_off(const cj_map *m, const uint8_t *rope)   /* about how many moves it still takes, trouble included */
{
    int need = cj_need(m, rope, NULL);
    return need == CJ_FAR ? 60 : need ? 0.5f * need + resistance(m, rope) : 0;
}

/* how the race stands for `who`: ahead above zero */
static float stands(const cj_map *m, const cj_pos *p, int who)
{
    if (p->done) return p->done == 1 + who ? WON : -WON;
    return far_off(m, p->rope[!who]) - far_off(m, p->rope[who]);
}

/* the moves of a side, the best first by how the race stands after each */
static int moves(const cj_map *m, const cj_pos *p, int who, int *out, float *val, int cap)
{
    int n = 0;
    float mine = far_off(m, p->rope[who]), theirs = far_off(m, p->rope[!who]);
    for (int k = 0; k < 2 * m->ropes; k++) {
        int mv = k < m->ropes ? k : (k - m->ropes) | CJ_CUT;
        if (!cj_can(p, m, who, mv)) continue;
        cj_pos t = *p;
        cj_apply(m, &t, who, mv);
        float v = t.done ? WON : mv & CJ_CUT ? far_off(m, t.rope[!who]) - mine : theirs - far_off(m, t.rope[who]);
        int j = n < cap ? n++ : cap;
        for (; j > 0 && val[j - 1] < v; j--)
            if (j < cap) { val[j] = val[j - 1]; out[j] = out[j - 1]; }
        if (j < cap) { val[j] = v; out[j] = mv; }
    }
    return n;
}

static float look(const cj_map *m, const cj_pos *p, int who, int deep, float low, float high)   /* `who` to move */
{
    if (p->done || !deep) return stands(m, p, who);
    int mv[WIDE];
    float val[WIDE];
    int n = moves(m, p, who, mv, val, WIDE - 2);
    if (n && val[0] >= WON) return WON + deep;
    for (int i = 0; i < n && low < high; i++) {
        float v = val[i];
        if (deep > 1) {
            if (ai_cancelled()) return 0;
            cj_pos t = *p;
            cj_apply(m, &t, who, mv[i]);
            v = -look(m, &t, !who, deep - 1, -high, -low);
        }
        if (v > low) low = v;
    }
    return low;
}

/* a rope on one of a goat's shortest ways, any of them; next 1: one it can lay planks on now */
static int short_way(const cj_map *m, const uint8_t *rope, int next, ai_rng *rng)
{
    uint32_t in = next ? cj_walk(m, rope) : 0;
    uint8_t on[CJ_ROPES];
    int pick = -1, seen = 0;
    cj_need(m, rope, on);
    for (int r = 0; r < m->ropes; r++)
        if (on[r] && (!next || (in >> m->a[r] & 1) != (in >> m->b[r] & 1)) && !ai_rand_n(rng, ++seen)) pick = r;
    return pick;
}

/* the planks the other one has laid so far, 0 once it has cut a rope: a mere builder */
static int only_builds(const cj_map *m, const cj_pos *p, int seat)
{
    int laid = 0;
    for (int r = 0; r < m->ropes; r++) {
        if (p->rope[seat][r] == CJ_GONE) return 0;
        laid += p->rope[!seat][r] == CJ_PLANKS;
    }
    return laid;
}

int cj_bot_move(const cj_map *m, const cj_pos *p, int seat, int level, uint32_t seed)
{
    enum { ALL = 2 * CJ_ROPES };
    ai_rng rng;
    ai_seed(&rng, ai_mix(seed, 77u + (uint64_t)seat));
    int mv[ALL];
    float val[ALL];
    int own = level < AI_HARD ? short_way(m, p->rope[seat], 1, &rng) : -1;
    int his = level < AI_HARD ? short_way(m, p->rope[!seat], 0, &rng) : -1;
    if (level <= AI_EASY) {
        if (cj_need(m, p->rope[seat], NULL) == 1 && ai_rand_n(&rng, 100) < 70) return own;
        if (cj_need(m, p->rope[!seat], NULL) == 1 && his >= 0 && ai_rand_n(&rng, 100) < 80) return his | CJ_CUT;
        if (only_builds(m, p, seat) >= 2 && his >= 0 && ai_rand_n(&rng, 100) < 80) return his | CJ_CUT;
        int k = ai_rand_n(&rng, 100);
        if (k < 45 && own >= 0) return own;
        if (k < 75 && his >= 0) return his | CJ_CUT;
        int n = moves(m, p, seat, mv, val, ALL);    /* its mind elsewhere */
        return n ? mv[ai_rand_n(&rng, n)] : -1;
    }
    int n = moves(m, p, seat, mv, val, ALL), best = 0;
    if (!n) return -1;
    if (val[0] >= WON) return mv[0];
    float top = -1e9f;
    if (level == AI_MEDIUM) {
        if (cj_need(m, p->rope[!seat], NULL) == 1 && ai_rand_n(&rng, 100) < 75) return his | CJ_CUT;
        for (int i = 0; only_builds(m, p, seat) && i < n; i++) {
            float v = val[i] - 0.1f * (float)ai_rand_f(&rng);
            if (mv[i] & CJ_CUT && v > top) { top = v; best = i; }
        }
        if (top > -1e8f) return mv[best];
        return his >= 0 && (own < 0 || ai_rand_n(&rng, 100) < 20) ? his | CJ_CUT : own >= 0 ? own : mv[0];
    }
    for (int i = 0; i < n && i < WIDE + 3; i++) {
        cj_pos t = *p;
        cj_apply(m, &t, seat, mv[i]);
        float v = -look(m, &t, !seat, 2, -1e9f, 1e9f) + 1.3f * (float)ai_rand_f(&rng);
        if (v > top) { top = v; best = i; }
    }
    return mv[best];
}

static int think(int seat, int level, char *move, int cap)
{
    const cj_game *live = cutjoin_live();
    cj_map m = live->m;                         /* the copies, at entry: nothing else is read */
    cj_pos p = live->p;
    if (cap < 10 || ai_cancelled() || seat < 0 || seat > 1) return 0;
    int lesson = live->lesson;
    if (lesson && !p.done) {                    /* seen once, it is understood: the way on from where the other stands */
        ai_rng rng;
        ai_seed(&rng, ai_session_seed());
        int r = short_way(&m, p.rope[lesson == 1 ? !seat : seat], 1, &rng);
        if (r >= 0) { snprintf(move, (size_t)cap, "%c%d%s/%d", 'a' + seat, r + 1, lesson == 1 ? "x" : "", level); return 1; }
    }
    int mv = p.done ? -1 : cj_bot_move(&m, &p, seat, level, (uint32_t)ai_session_seed());
    if (mv < 0 || ai_cancelled()) return 0;
    snprintf(move, (size_t)cap, "%c%d%s/%d", 'a' + seat, CJ_ROPE(mv) + 1, mv & CJ_CUT ? "x" : "", level);   /* (the screen
                                                 * times its next look at the board by the level) */
    return 1;
}

static const bot cutjoin_bot = {.think = think, .actor = cutjoin_due, .play = cutjoin_show, .realtime = 1};
REGISTER_BOT(cutjoin, &cutjoin_bot)
