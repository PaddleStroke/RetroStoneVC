/*
 * Midnight Mackerel's bot (bots.h). It plans as a player does: it sees the market (ac_view), never the other's plan,
 * and has to guess it.
 *   easy    thinks of its own fish only: a fair way there and back, now and then a silly one; it shoves or hides on
 *           a whim when the other cat is near;
 *   medium  imagines a few plans the other cat might like and takes the plan that does best against them;
 *   hard    plays all its plans against all of the other's (a thousand by a thousand at most), says of each pair how
 *           the market then stands, and solves that table as the game it is: how often to choose each plan, so that
 *           nobody can read it (regret matching); it draws its plan from that.
 * How the market stands: about how many steps each cat still needs to carry home the fish he lacks, who has the other
 * by the tail, who is dizzy.
 * A bot of a race (bots.h, realtime) though nothing is one: both plan at the same time, so a person never waits for
 * it; its plan is made while they still think.
 * Runs on the worker thread: it copies its own view of the game at entry and touches nothing else.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * Its moves are the game's notation: "bUrx".
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/alleycats.h"

#define ITERS 5000                              /* the table's solving */
#define KEPT 0.012f                             /* a plan chosen less often than that: never */
#define GUESSES 3                               /* medium: the plans it imagines */

typedef struct {
    const ac_map *m;
    int seat, last;                             /* last: the night's last round */
    uint8_t run[2][AC_CELLS][AC_CELLS], leap[2][AC_CELLS][AC_CELLS];   /* the steps from square to square: with a
                                                 * fish, without */
    uint8_t trip[2][AC_CELLS];                  /* from the doorstep to a fish there and back */
} mind;

/* what it all weighs: a step gained; the fish home; a fish carried next to the other cat, dizzy, both */
static const float W_STEP = 0.085f, W_FISH = 0.10f, W_NEAR = 0.10f, W_DIZZY = 0.12f, W_CAUGHT = 0.2f;

typedef struct { uint8_t a[AC_STEPS]; } plan;

/* ---- the market's ways -------------------------------------------------------------------------------------------- */
static void ways(const ac_map *m, int q, int jump, int from, uint8_t *d)
{
    uint8_t line[AC_CELLS];
    int n = 0;
    memset(d, 40, AC_CELLS);
    d[from] = 0;
    line[n++] = (uint8_t)from;
    for (int i = 0; i < n; i++)
        for (int w = 0; w < 4; w++) {
            ac_pos p = {.cat = {0, 0}};
            memset(p.fish, AC_NO_FISH, sizeof p.fish);
            for (int k = 0; k <= jump; k++) {
                p.cat[q] = line[i];
                if (!ac_ghost(m, &p, q, (k ? AC_JUMP : AC_RUN) + w)) continue;
                int c = p.cat[q];
                if (d[c] < 40) continue;
                d[c] = (uint8_t)(d[line[i]] + 1);
                line[n++] = (uint8_t)c;
            }
        }
}

static void learn(mind *b, const ac_game *g, int seat)
{
    b->m = &g->map;
    b->seat = seat;
    b->last = g->round + 1 >= g->map.rounds;
    for (int q = 0; q < 2; q++) {
        for (int c = 0; c < AC_CELLS; c++) ways(b->m, q, 0, c, b->run[q][c]), ways(b->m, q, 1, c, b->leap[q][c]);
        for (int c = 0; c < AC_CELLS; c++) b->trip[q][c] = (uint8_t)(b->leap[q][b->m->home[q]][c] + b->run[q][c][b->m->home[q]]);
    }
}

/* about how many steps cat q still needs to win if he is left alone */
static int steps_left(const mind *b, const ac_pos *p, int q)
{
    int goal = p->score[!q] >= b->m->win ? p->score[!q] + 1 : b->m->win, need = goal - p->score[q], t = 0, best = 99;
    int first = -1, n = 0, c = p->cat[q], home = b->m->home[q];
    int trip[AC_FISH];
    for (int i = 0; i < AC_FISH; i++) {
        int f = p->fish[i];
        if (f == AC_IN_MOUTH0 + q) t = b->run[q][c][home], need--, first = -2;
        else if (f < AC_CELLS) {
            int d = b->leap[q][c][f] + b->run[q][f][home];
            if (first > -2 && d < best) best = d, first = n;
            trip[n++] = b->trip[q][f];
        } else if (f == AC_IN_MOUTH0 + !q) trip[n++] = 13;
    }
    if (need > 0 && first >= 0) t += best, need--, trip[first] = 99;
    for (int k = 0; k < need; k++) {            /* then the nearest ones from the doorstep */
        int j = -1;
        for (int i = 0; i < n; i++)
            if (j < 0 || trip[i] < trip[j]) j = i;
        if (j < 0 || trip[j] >= 99) t += 16;
        else t += trip[j], trip[j] = 99;
    }
    return t;
}

/* how the market stands for the bot: -1 (lost) .. 1 (won) */
static float stands(const mind *b, const ac_pos *p)
{
    int me = b->seat, it = !me;
    int won = ac_won(b->m, p);
    if (!won && b->last) won = ac_dawn(p);
    if (won) return won == 3 ? 0 : won - 1 == me ? 1 : -1;
    float v = W_STEP * (float)(steps_left(b, p, it) - steps_left(b, p, me)) + W_FISH * (float)(p->score[me] - p->score[it]);
    int near = abs(p->cat[0] % AC_W - p->cat[1] % AC_W) + abs(p->cat[0] / AC_W - p->cat[1] / AC_W) == 1;
    int mine = ac_mouth(p, me) >= 0, its = ac_mouth(p, it) >= 0;
    if (near) {
        v += W_NEAR * (float)(its - mine);
        if (p->dizzy[me]) v -= mine ? W_CAUGHT : 0;
        if (p->dizzy[it]) v += its ? W_CAUGHT : 0;
    }
    v += W_DIZZY * (float)(p->dizzy[it] - p->dizzy[me]);
    return 0.96f * tanhf(v);
}

/* ---- plans --------------------------------------------------------------------------------------------------------- */
static int plans_of(const ac_map *m, const ac_pos *p, int q, int at, plan *now, plan *out, int n)
{
    if (at == AC_STEPS) { out[n] = *now; return n + 1; }
    for (int a = 0; a < AC_ACTS; a++) {
        ac_pos t = *p;
        if (!ac_ghost(m, &t, q, a)) continue;
        now->a[at] = (uint8_t)a;
        n = plans_of(m, &t, q, at + 1, now, out, n);
    }
    return n;
}

static float outcome(const mind *b, const ac_pos *p, const plan *mine, const plan *its)
{
    ac_pos t = *p;
    for (int i = 0; i < AC_STEPS; i++) {
        const plan *s[2] = {b->seat ? its : mine, b->seat ? mine : its};
        ac_play_step(b->m, &t, s[0]->a[i], s[1]->a[i], NULL);
        if (ac_won(b->m, &t)) break;
    }
    return stands(b, &t);
}

/* all of the bot's plans [i0, i1) against the other's [j0, j1), alike before step `at`, played on from p */
typedef struct { const mind *b; const plan *A, *B; float *v, *turned; int na, nb; } table;

static void fill(table *t, const ac_pos *p, int at, int i0, int i1, int j0, int j1)
{
    if (at == AC_STEPS || ac_won(t->b->m, p)) {
        float v = stands(t->b, p);
        for (int i = i0; i < i1; i++)
            for (int j = j0; j < j1; j++) t->v[i * t->nb + j] = t->turned[j * t->na + i] = v;
        return;
    }
    for (int i = i0, e; i < i1; i = e) {
        int a = t->A[i].a[at];
        for (e = i + 1; e < i1 && t->A[e].a[at] == a; e++) {}
        for (int j = j0, f; j < j1; j = f) {
            int c = t->B[j].a[at];
            for (f = j + 1; f < j1 && t->B[f].a[at] == c; f++) {}
            ac_pos q = *p;
            ac_play_step(t->b->m, &q, t->b->seat ? c : a, t->b->seat ? a : c, NULL);
            fill(t, &q, at + 1, i, e, j, f);
        }
    }
}

static int drawn(const float *s, int n, float sum, ai_rng *r)
{
    float x = (float)ai_rand_f(r) * sum;
    int k = -1;
    for (int i = 0; i < n; i++) {
        if (s[i] <= 0) continue;
        k = i;
        if ((x -= s[i]) < 0) break;
    }
    return k < 0 ? ai_rand_n(r, n) : k;
}

/* one side's turn at learning: its regrets, the other having played column c (a row of the table turned) */
static void regret(float *reg, float *avg, int n, const float *got, float sign, float weight)
{
    float sum = 0, v = 0;
    for (int i = 0; i < n; i++) sum += reg[i];
    if (sum > 0) {
        for (int i = 0; i < n; i++) v += reg[i] * got[i];
        v /= sum;
        for (int i = 0; i < n; i++) avg[i] += weight * reg[i] / sum;
    } else
        for (int i = 0; i < n; i++) v += got[i] / (float)n, avg[i] += weight / (float)n;
    for (int i = 0; i < n; i++) {
        float x = reg[i] + sign * (got[i] - v);
        reg[i] = x > 0 ? x : 0;
    }
}

static float total(const float *s, int n)
{
    float t = 0;
    for (int i = 0; i < n; i++) t += s[i];
    return t;
}

/* hard: the plan drawn from the table's solution; -1: cancelled, or no memory */
static int solve(const mind *b, const ac_pos *p, const plan *A, int na, const plan *B, int nb, double ms, ai_rng *r)
{
    table t = {.b = b, .A = A, .B = B, .na = na, .nb = nb};
    size_t size = (size_t)na * (size_t)nb;
    float *all = malloc(sizeof(float) * (2 * size + 2 * (size_t)(na + nb)));
    if (!all) return -1;
    double t0 = ai_now_ms();
    t.v = all;
    t.turned = all + size;
    float *ra = all + 2 * size, *sa = ra + na, *rb = sa + na, *sb = rb + nb;
    memset(ra, 0, sizeof(float) * 2 * (size_t)(na + nb));
    fill(&t, p, 0, 0, na, 0, nb);
    int pick = -1;
    for (int k = 1; k <= ITERS; k++) {
        if (!(k & 31) && (ai_cancelled() || ai_now_ms() - t0 > ms)) break;
        int i = drawn(ra, na, total(ra, na), r), j = drawn(rb, nb, total(rb, nb), r);
        regret(ra, sa, na, t.turned + (size_t)j * na, 1, (float)k);
        regret(rb, sb, nb, t.v + (size_t)i * nb, -1, (float)k);
    }
    if (!ai_cancelled()) {
        float sum = total(sa, na), kept = 0;
        for (int i = 0; i < na; i++) kept += sa[i] = sa[i] < KEPT * sum ? 0 : sa[i];
        if (kept <= 0) {                        /* (all of them small: the likeliest) */
            pick = 0;
            for (int i = 1; i < na; i++)
                if (ra[i] > ra[pick]) pick = i;
        } else pick = drawn(sa, na, kept, r);
    }
    free(all);
    return pick;
}

/* a plan cat `who` would like if he were alone: the best of `looks` plans taken blindly */
static int fancied(const mind *b, const ac_pos *p, int who, const plan *P, int n, int looks, ai_rng *r)
{
    static const plan still = {{AC_HIDE, AC_HIDE, AC_HIDE}};
    int best = 0;
    float most = -9;
    for (int k = 0; k < looks; k++) {
        int i = ai_rand_n(r, n);
        plan wait = still;
        if (p->dizzy[!who]) wait.a[0] = AC_NONE;
        float v = who == b->seat ? outcome(b, p, &P[i], &wait) : -outcome(b, p, &wait, &P[i]);
        v += 0.05f * (float)ai_rand_f(r);
        if (v > most) most = v, best = i;
    }
    return best;
}

static int think(int seat, int level, char *move, int cap)
{
    ac_game g;
    ac_view(alleycats_live(), seat, &g);        /* at entry: what the seat knows */
    if (cap < AC_STEPS + 2 || g.over || seat < 0 || seat > 1 || g.ready[seat] || ai_cancelled()) return 0;
    ai_rng r;
    ai_seed(&r, ai_mix(ai_session_seed(), (uint64_t)g.round * 2 + (uint64_t)seat));
    mind b;
    learn(&b, &g, seat);
    plan *A = malloc(sizeof *A * 2 * AC_PLANS), *B = A + AC_PLANS, now;
    if (!A) return 0;
    int na = plans_of(&g.map, &g.pos, seat, 0, &now, A, 0), nb = plans_of(&g.map, &g.pos, !seat, 0, &now, B, 0), k;
    if (level >= AI_HARD) k = solve(&b, &g.pos, A, na, B, nb, ai_level_budget(AI_HARD).ms, &r);
    else if (level == AI_MEDIUM) {
        int guess[GUESSES];
        float most = -99;
        for (int i = 0; i < GUESSES; i++) guess[i] = fancied(&b, &g.pos, !seat, B, nb, 60, &r);
        k = 0;
        for (int i = 0; i < na; i++) {
            float v = 0.5f * (float)ai_rand_f(&r);
            for (int j = 0; j < GUESSES; j++) v += outcome(&b, &g.pos, &A[i], &B[guess[j]]) / GUESSES;
            if (v > most) most = v, k = i;
        }
    } else k = fancied(&b, &g.pos, seat, A, na, ai_rand_n(&r, 3) ? 35 : 6, &r);
    if (k >= 0) ac_write(seat, A[k].a, move);
    free(A);
    return k >= 0 && !ai_cancelled();
}

static int actor(void)                          /* a bot whose plan is not made; else whoever is next */
{
    const ac_game *g = alleycats_live();
    for (int q = 0; q < 2; q++)
        if (!g->over && !g->ready[q] && (bot_seats() >> q & 1)) return q;
    return ac_turn(g, bot_seats());
}

static const bot alleycats_bot = {.think = think, .actor = actor, .play = alleycats_show, .realtime = 1};
REGISTER_BOT(alleycats, &alleycats_bot)
