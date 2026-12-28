/*
 * Badger Junction: the solver. Before a train is announced it looks for a way home for all trains, that one too, on the real
 * state of the yard: where each train is, what is settled already, how the switches lie and which are locked.
 *
 * Trains never stop, so when each one enters and leaves a crossing is known beforehand, whatever its track: only the choice
 * "straight or across" at each crossing is open, and a train has two ways to its shed at the most. The solver takes the crossings in
 * the order in which the trains get there and tries both choices, depth first. A choice holds if
 *   - the train still can get to its shed from there;
 *   - no train comes near it: for two trains, the stretch of the yard where they are ever side by side (or one in the other) does not
 *     depend on their tracks; on that stretch they must have different tracks and not change places (range(), near());
 *   - the switch is right by then: it lies so already, or there is time to throw it after the last train has left it;
 *   - one hand can do all the throws: `gap` frames apart, each with a window of `window` frames at the least, over `late` frames
 *     before the train is there, and none for a new train within `react` frames of its signal (hands()).
 * What it finds is a proof: following the throws brings every train home (tests/test_rules.c plays thousands of runs with it). What
 * it does not find within PLAN_NODES choices counts as no way. Integers only, no clock, no memory from one call to the next.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
 */
#include "game.h"
#include <string.h>

#define N (TRAINS + 1)                                  /* (the last one: the new train) */
#define NEVER 0x3fffffff
typedef struct step { uint8_t k, c; int32_t in, out; } step;            /* train k enters crossing c, has left it */
typedef struct search {
    const bj_care *care;
    int n, nodes, close, extra;                                /* (the new train's number, -1) */
    const bj_train *t[N];
    uint8_t lane[N][COLS + 1], at[N];
    int16_t lo[N][N], hi[N][N];                         /* where two trains are ever side by side: u from .. to (none: lo > hi) */
    step e[N * COLS];
    int es;
    uint8_t lies[SWITCHES];
    int32_t open[SWITCHES];                             /* the frame from which it can be thrown */
    int32_t rested;                                     /* ... and from which the hand is free, after the last throw there was */
    int jobs;
    bj_throw j[PLAN_MAX];
} search;

/* ---- two trains ---------------------------------------------------------------------------------------------------------------- */
static int32_t down(int32_t a, int32_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }     /* b > 0: rounded down */

/* a's nose less b's nose is D, and changes by dv a frame: they overlap while -(b's length) < D < a's length */
static void range(const bj_train *a, const bj_train *b, int16_t *lo, int16_t *hi)
{
    int32_t la = (bj_length(a) + PLAN_ROOM) * Q8, lb = (bj_length(b) + PLAN_ROOM) * Q8, d = a->nose - b->nose, dv = a->v - b->v, t0, t1;
    *lo = 1, *hi = 0;
    if (dv < 0) {
        range(b, a, lo, hi);
        return;
    }
    if (!dv) {
        if (d <= -lb || d >= la) return;
        t0 = 0, t1 = NEVER;
    } else {
        t0 = down(-lb - d, dv), t1 = down(la - d, dv) + 1;
        if (t1 < 0) return;
        if (t0 < 0) t0 = 0;
    }
    int32_t ua = (a->nose - la) + a->v * t0, ub = (b->nose - lb) + b->v * t0, first = ua > ub ? ua : ub;    /* where it begins */
    int32_t last = GU * Q8;
    if (t1 != NEVER) {
        int32_t sa = (GU * Q8 - a->nose) / a->v + 1, sb = (GU * Q8 - b->nose) / b->v + 1, all = sa > sb ? sa : sb;
        if (t1 > all) t1 = all;                         /* (both beyond the sheds: no matter) */
        ua = a->nose + a->v * t1, ub = b->nose + b->v * t1;
        last = (ua < ub ? ua : ub) + PLAN_ROOM * Q8;
    }
    first >>= 8, last >>= 8;
    if (first < MOUTH - 16) first = MOUTH - 16;
    if (last > SHED + 8) last = SHED + 8;
    if (first > GU) return;
    *lo = (int16_t)first, *hi = (int16_t)last;
}

static int meets(int lo, int hi, int u0, int u1) { return lo <= hi && lo <= u1 && hi >= u0; }

/* do k and i, whose tracks at crossing c are both settled, come near each other from there to the next crossing? */
static int near(const search *q, int k, int i, int c)
{
    int lo = q->lo[k][i], hi = q->hi[k][i], a = q->lane[k][c], b = q->lane[i][c], a1 = q->lane[k][c + 1], b1 = q->lane[i][c + 1];
    if (!c && a == b && meets(lo, hi, MOUTH - 16, ZONE0(0))) return 1;
    if ((a == b || a1 == b1 || (a == b1 && b == a1)) && meets(lo, hi, ZONE0(c), ZONE1(c))) return 1;
    return a1 == b1 && meets(lo, hi, ZONE1(c), c + 1 < COLS ? ZONE0(c + 1) : SHED + 8);
}

/* ---- one hand -------------------------------------------------------------------------------------------------------------------- */
/* the throws one after the other, the most urgent of those that can be done first, `gap` frames apart: sets their frames, 0 if one
 * comes too late */
static int hands(search *q)
{
    uint32_t left = (1u << q->jobs) - 1;
    int32_t now = q->rested;
    while (left) {
        int best = -1;
        int32_t soon = NEVER;
        for (int i = 0; i < q->jobs; i++) {
            if (!(left >> i & 1)) continue;
            if (q->j[i].from < soon) soon = q->j[i].from;
        }
        if (soon > now) now = soon;
        for (int i = 0; i < q->jobs; i++)
            if ((left >> i & 1) && q->j[i].from <= now && (best < 0 || q->j[i].to < q->j[best].to)) best = i;
        if (now > q->j[best].to) return 0;
        q->j[best].at = now;
        left &= ~(1u << best);
        now += q->care->gap;
    }
    return 1;
}

/* ---- the search --------------------------------------------------------------------------------------------------------------------- */
/* can a train on track l still get to `to` with crossings c .. ? */
static int reach(int c, int l, int to)
{
    if (c >= COLS) return l == to;
    int s = bj_switch_at(c, l);
    return reach(c + 1, l, to) || (s >= 0 && reach(c + 1, bj_switch_lane(s) * 2 + 1 - l, to));
}

static int go(search *q, int i)
{
    if (i == q->es) return 1;
    const step *e = &q->e[i];
    int k = e->k, c = e->c, l = q->lane[k][c], s = bj_switch_at(c, l), lies = s >= 0 ? q->lies[s] : 0;
    int32_t open = s >= 0 ? q->open[s] : 0;
    for (int choice = 0; choice < (s >= 0 ? 2 : 1); choice++) {
        int x = lies ^ choice, to = s >= 0 && x ? bj_switch_lane(s) * 2 + 1 - l : l, ok = 1, jobs = q->jobs;
        if (++q->nodes > PLAN_NODES) return 0;
        if (!reach(c + 1, to, q->t[k]->to)) continue;
        q->lane[k][c + 1] = (uint8_t)to;
        for (int m = 0; ok && m < q->n; m++) ok = m == k || q->at[m] <= c || !near(q, k, m, c);
        if (!ok) { q->close++; continue; }
        if (choice) {
            bj_throw *j = &q->j[q->jobs];
            if (q->jobs >= q->care->most || q->jobs >= PLAN_MAX) continue;
            j->sw = (uint8_t)s, j->train = (uint8_t)k, j->pad_ = 0;
            j->from = k == q->extra ? q->care->react : PLAN_SOON;
            if (open > j->from) j->from = open;
            j->to = e->in - q->care->late;
            if (j->to - j->from < q->care->window) continue;
            q->jobs++;
            if (!hands(q)) { q->jobs = jobs; continue; }
        }
        if (s >= 0) {
            q->lies[s] = (uint8_t)x;
            if (e->out > open) q->open[s] = e->out;
        }
        q->at[k] = (uint8_t)(c + 1);
        if (go(q, i + 1)) return 1;
        q->at[k] = (uint8_t)c;
        q->jobs = jobs;
        if (s >= 0) q->lies[s] = (uint8_t)lies, q->open[s] = open;
        if (q->nodes > PLAN_NODES) return 0;
    }
    return 0;
}

/* the frames until its nose (its tail) is past u */
static int32_t until(const bj_train *t, int32_t from, int u)
{
    int32_t d = u * Q8 - from;
    return d <= 0 ? 0 : (d + t->v - 1) / t->v;
}

int bj_solve(const bj_world *w, const bj_train *extra, const bj_care *care, bj_plan *p)
{
    static const bj_plan none;
    int8_t who[N];
    search q;
    memset(&q, 0, sizeof q);
    q.care = care;
    *p = none;
    for (int i = 0; i < TRAINS; i++) if (w->tr[i].st != TR_NONE) who[q.n] = (int8_t)i, q.t[q.n++] = &w->tr[i];
    q.extra = extra ? q.n : -1;
    if (extra) who[q.n] = TRAINS, q.t[q.n++] = extra;
    q.rested = w->last_throw + care->gap - (int32_t)w->frames;
    for (int s = 0; s < SWITCHES; s++) q.lies[s] = w->sw[s];
    for (int k = 0; k < q.n; k++) {
        const bj_train *t = q.t[k];
        int32_t tail = t->nose - bj_length(t) * Q8;
        memcpy(q.lane[k], t->lane, sizeof q.lane[k]);
        q.at[k] = t->at;
        if (t->st == TR_ON && t->at == COLS && t->lane[COLS] != t->to) return 0;        /* it is on its way to a wrong shed */
        for (int i = 0; i < k; i++) {
            range(t, q.t[i], &q.lo[k][i], &q.hi[k][i]);
            q.lo[i][k] = q.lo[k][i], q.hi[i][k] = q.hi[k][i];
        }
        for (int c = 0; c < COLS; c++) {
            int32_t out = until(t, tail, ZONE1(c) + 1) + 2;
            if (c < t->at) {                            /* it is past, or on it: that one is locked until its tail is out */
                int s = bj_switch_at(c, t->lane[c]);
                if (s >= 0 && out > 2 && out > q.open[s]) q.open[s] = out;
                continue;
            }
            step e = {(uint8_t)k, (uint8_t)c, until(t, t->nose, ZONE0(c)), out};
            int at = q.es++;
            for (; at > 0 && q.e[at - 1].in > e.in; at--) q.e[at] = q.e[at - 1];
            q.e[at] = e;
        }
    }
    /* the ones that are settled already: do they meet? (then no new train makes it better) */
    for (int k = 0; k < q.n; k++)
        for (int i = 0; i < k; i++)
            for (int c = 0; c < q.at[k] && c < q.at[i]; c++) if (near(&q, k, i, c)) return 0;
    int ok = go(&q, 0);
    p->nodes = q.nodes, p->close = q.close;
    if (!ok || (q.jobs && !hands(&q))) return 0;
    p->n = q.jobs;
    if (extra) memcpy(p->way, q.lane[q.extra], sizeof p->way);
    for (int i = 0; i < q.jobs; i++) {
        p->j[i] = q.j[i];
        p->j[i].train = (uint8_t)who[q.j[i].train];
        p->j[i].from += (int32_t)w->frames + 1, p->j[i].to += (int32_t)w->frames + 1, p->j[i].at += (int32_t)w->frames + 1;
    }
    for (int i = 1; i < p->n; i++)                      /* in the order in which they are done */
        for (int k = i; k > 0 && p->j[k - 1].at > p->j[k].at; k--) {
            bj_throw t = p->j[k];
            p->j[k] = p->j[k - 1], p->j[k - 1] = t;
        }
    return 1;
}
