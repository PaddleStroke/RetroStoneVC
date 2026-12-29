/*
 * Smuggler's Night's bot (bots.h), both sides of it. It never cheats: it reads the game through smg_view(), so as the
 * keeper it has no boat, no rows and no wake that has not risen yet; as the smuggler it knows its own boat, and what
 * the keeper can know.
 * What both sides stand on is the chart: how likely the boat is on each square, from what everybody saw. It follows
 * every way the boat may have rowed since nightfall, round after round, and drops those that don't agree with the dark
 * squares, the lantern, the glimpses, the crates and the wakes (a wake tells of the row before, so that row is worked
 * out again with it).
 * Two quick players stand on it:
 *   the keeper: each beam and each square for the patrol boat, by the chance to catch now, the chance to catch next
 *       round after what the move would show, and how near the patrol boat then is to where the boat may be;
 *   the smuggler: each square it can row to, by the crates and the way to the next cove, less the chance that the
 *       keeper, knowing his chart, comes there.
 *   medium and hard take the best of those moves and play each one on to dawn many times, the quick players rowing and
 *       sailing; the keeper from boats drawn from the chart, never from the real one. Medium plays few nights, and
 *       picks more freely among the good moves.
 *   easy: the keeper goes by the last thing he saw and by the free coves; the smuggler rows for the nearest cove and
 *       looks only at the light and at the patrol boat's nose.
 * Runs on the worker thread: it copies the game at entry and touches nothing else. No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/smugglers.h"

static const int PLAYOUTS[AI_LEVELS] = {0, 50, 250};   /* the nights played on for a move (hard: 0.03 s on a PC, 0.1
                                                 * at most) */
#define ROOT_MOVES 7                            /* the moves it plays on, the others left out */

typedef struct { float p[SM_CELLS]; } chart;

typedef struct {
    smg_bay b;
    uint8_t dest[SM_CELLS][SM_DEST], ndest[SM_CELLS];   /* the squares within 2 by sea, itself first */
    uint8_t sail[SM_CELLS][SM_FAR], nsail[SM_CHASE + 1][SM_CELLS];   /* those within SM_CHASE, the nearest first; how
                                                 * many of them within 0, 1.. squares */
    uint8_t ring[SM_CELLS][5], nring[SM_CELLS];         /* the lantern's */
} table;

static void table_make(table *t, const smg_bay *b)
{
    memset(t, 0, sizeof *t);
    t->b = *b;
    for (int a = 0; a < b->n; a++)
        for (int d = 0; d <= SM_CHASE; d++)
            for (int c = 0; c < b->n; c++) {
                if (b->dist[a][c] != d) continue;
                t->sail[a][t->nsail[SM_CHASE][a]] = (uint8_t)c;
                for (int k = d; k <= SM_CHASE; k++) t->nsail[k][a]++;
                if (d > 2) continue;
                t->dest[a][t->ndest[a]++] = (uint8_t)c;
                if (d < 2) t->ring[a][t->nring[a]++] = (uint8_t)c;
            }
}

static int turned_by(int way, int beam)         /* the eighths of a turn between the beam and a square's way */
{
    int d = (way - beam) & 7;
    return way > 7 ? 9 : d > 4 ? 8 - d : d;
}

/* the way left to the nearest free cove from every square */
static void to_cove(const smg_bay *b, int landed, uint8_t *d)
{
    memset(d, 30, SM_CELLS);
    for (int k = 0; k < b->coves; k++)
        if (!(landed >> k & 1))
            for (int c = 0; c < b->n; c++)
                if (b->dist[b->at[k]][c] < d[c]) d[c] = b->dist[b->at[k]][c];
}

/* ---- the chart --------------------------------------------------------------------------------------------------- */
enum { WAKE_UNKNOWN = -2, WAKE_NONE = -1 };     /* else the square that foams */

enum { CRATE_NONE = -1, CRATE_MAYBE = -2 };     /* what is known of the crate a row landed; else the cove */

/* one row: the chart before it (NULL: coming in) to the chart after it, for what was seen of it; landed: the coves
 * used before it; bias: 0 every row alike, 1 a smuggler who wants to get somewhere and shuns the light */
static void row_chart(const table *t, const chart *in, const smg_round *r, int landed, int crate, int wake, float bias,
                      chart *out)
{
    static const float LURE[5] = {0.5f, 0.8f, 1.2f, 2.1f, 3.2f};   /* 2 further from a cove .. 2 nearer */
    const smg_bay *b = &t->b;
    uint8_t way[SM_CELLS];
    float sum = 0;
    to_cove(b, landed, way);
    memset(out, 0, sizeof *out);
    if (!in) {
        for (int c = 0; c < b->w; c++)
            if (b->kind[c] == SM_SEA && !smg_near(b, r->patrol, c) && (r->seen < 0 ? !smg_lit(b, r->beam, c) : r->seen == c))
                out->p[c] = 1, sum += 1;
    } else for (int a = 0; a < b->n; a++) {
        if (in->p[a] < 1e-9f || (wake >= 0 && a != wake)) continue;
        for (int i = 0; i < t->ndest[a]; i++) {
            int c = t->dest[a][i], k = b->cove[c], land = k >= 0 && !(landed >> k & 1) ? k : -1, g;
            if ((crate == CRATE_MAYBE ? 0 : land != crate) || (r->seen >= 0 ? c != r->seen : smg_lit(b, r->beam, c))) continue;
            int far = b->dist[a][c] == 2;
            if (wake != WAKE_UNKNOWN && far != (wake >= 0)) continue;
            if (!smg_can_row(b, r->beam, r->patrol, a, c, &g) || g != r->glimpse) continue;
            float w = in->p[a];
            if (bias > 0) {
                int gain = way[a] - way[c];
                w *= LURE[gain < -2 ? 0 : gain > 2 ? 4 : gain + 2];
            }
            out->p[c] += w;
            sum += w;
        }
    }
    if (sum > 0)
        for (int c = 0; c < b->n; c++) out->p[c] /= sum;
}

/* the keeper's move played: the boat is not in the lantern's squares, nor in the light if it did not show it */
static void keep_chart(const table *t, chart *q, int beam, int patrol, int seen)
{
    const smg_bay *b = &t->b;
    float sum = 0;
    for (int c = 0; c < b->n; c++) {
        if (q->p[c] <= 0) continue;
        if (seen >= 0 ? c != seen : smg_lit(b, beam, c) || smg_near(b, patrol, c)) q->p[c] = 0;
        sum += q->p[c];
    }
    if (sum > 0)
        for (int c = 0; c < b->n; c++) q->p[c] /= sum;
}

/* the night followed: `old` just before the last row (its wake not known yet), `now` after all that was seen */
typedef struct { chart old, now; int landed, crates; } track;   /* (landed, crates: as everybody knows them) */

static int row_wake(const smg_round *r) { return r->fast ? r->from : WAKE_NONE; }

/* the round i has begun (its wake and its crate not known yet): the track goes on by a row */
static void track_row(const table *t, track *k, const smg_pos *p, int i, float bias)
{
    const smg_round *log = p->log;
    if (i >= 1) {                               /* the row before, again, with its wake and its crate */
        chart c;
        row_chart(t, i >= 2 ? &k->old : NULL, &log[i - 1], k->landed, log[i - 1].cove, row_wake(&log[i - 1]), bias, &c);
        keep_chart(t, &c, log[i - 1].beam2, log[i - 1].patrol2, log[i - 1].seen2);
        k->old = c;
        if (log[i - 1].cove >= 0) { k->landed |= 1 << log[i - 1].cove; k->crates++; }
    }
    int end = smg_last_crate(&t->b, p, k->landed, k->crates, i + 1);   /* the night goes on: no such crate */
    row_chart(t, i ? &k->old : NULL, &log[i], k->landed, end ? CRATE_NONE : CRATE_MAYBE, WAKE_UNKNOWN, bias, &k->now);
}

static void track_keep(const table *t, track *k, const smg_round *r) { keep_chart(t, &k->now, r->beam2, r->patrol2, r->seen2); }

static void track_all(const table *t, const smg_pos *p, float bias, track *k)
{
    memset(k, 0, sizeof *k);
    for (int i = 0; i < p->round; i++) {
        track_row(t, k, p, i, bias);
        if (p->log[i].kept) track_keep(t, k, &p->log[i]);
    }
}

int smg_chart(const smg_bay *b, const smg_pos *p, float *chance)
{
    int n = 0;
    memset(chance, 0, sizeof(float) * SM_CELLS);
    table *t = malloc(sizeof *t);
    track *k = malloc(sizeof *k);
    if (t && k) {
        smg_pos v;
        smg_view(p, !p->night, &v);              /* only what everybody saw */
        table_make(t, b);
        if (!v.round) {
            for (int c = 0; c < b->w; c++)
                if (b->kind[c] == SM_SEA) chance[c] = 1, n++;
            for (int c = 0; c < b->w; c++) chance[c] /= (float)n;
        } else {
            track_all(t, &v, 0, k);
            for (int c = 0; c < b->n; c++) n += (chance[c] = k->now.p[c]) > 0;
        }
    }
    free(t);
    free(k);
    return n;
}

/* ---- the quick players ------------------------------------------------------------------------------------------ */
static float ring_sum(const table *t, const float *q, int c)
{
    float s = 0;
    for (int i = 0; i < t->nring[c]; i++) s += q[t->ring[c][i]];
    return s;
}

static float best_ring(const table *t, const float *q, int patrol, int reach)   /* the best catch a sail away */
{
    float best = 0;
    for (int i = 0; i < t->nsail[reach][patrol]; i++) {
        float s = ring_sum(t, q, t->sail[patrol][i]);
        if (s > best) best = s;
    }
    return best;
}

/* the keeper's moves scored from what he knows (after the smuggler's row) */
static int keeper_scores(const table *t, const smg_pos *p, const track *k, uint8_t *m, float *score)
{
    const smg_bay *b = &t->b;
    int n = smg_moves(b, p, m);
    uint8_t way[SM_CELLS];
    const chart *q = &k->now;
    to_cove(b, k->landed, way);
    /* each square's next row, a share to each square it can go to */
    static const float LURE[5] = {0.5f, 0.8f, 1.2f, 2.1f, 3.2f};
    float share[SM_CELLS][SM_DEST], all[SM_CELLS] = {0};
    for (int a = 0; a < b->n; a++) {
        if (q->p[a] < 1e-6f) continue;
        float s = 0;
        for (int i = 0; i < t->ndest[a]; i++) {
            int g = way[a] - way[t->dest[a][i]];
            s += share[a][i] = LURE[g < -2 ? 0 : g > 2 ? 4 : g + 2];
        }
        for (int i = 0; i < t->ndest[a]; i++) all[t->dest[a][i]] += q->p[a] * (share[a][i] /= s);
    }
    for (int j = 0; j < n; j++) {
        int beam = m[j] >= SM_BEAM ? m[j] - SM_BEAM : p->beam, patrol = m[j] >= SM_BEAM ? p->patrol : m[j];
        float now = 0, seen = 0, next = 0, near = 0, left[SM_CELLS];
        memcpy(left, all, sizeof left);
        for (int a = 0; a < b->n; a++) {
            if (q->p[a] < 1e-6f) continue;
            int in = smg_near(b, patrol, a), lit = !in && smg_lit(b, beam, a);
            if (!in && !lit) continue;
            float one[SM_CELLS] = {0};
            for (int i = 0; i < t->ndest[a]; i++) {
                left[t->dest[a][i]] -= q->p[a] * share[a][i];
                one[t->dest[a][i]] = share[a][i];
            }
            if (in) now += q->p[a];
            else {
                seen += q->p[a];
                next += q->p[a] * best_ring(t, one, patrol, SM_CHASE);
                near += q->p[a] / (1 + b->dist[patrol][a]);
            }
        }
        next += best_ring(t, left, patrol, SM_SAIL);     /* (left: as large as the chance that nothing shows) */
        for (int c = 0; c < b->n; c++)
            if (left[c] > 1e-6f) near += left[c] / (1 + b->dist[patrol][c]);
        score[j] = now + 0.75f * next + 0.45f * near + 0.10f * seen;
    }
    return n;
}

/* the smuggler's moves scored; k: the keeper's knowledge up to now (the wake of the last row known: it shows as soon
 * as this one is rowed) */
static int smuggler_scores(const table *t, const smg_pos *p, const track *k, uint8_t *m, float *score)
{
    const smg_bay *b = &t->b;
    int n = smg_moves(b, p, m), i = p->round, left = b->rounds - i;
    track dark = *k;
    smg_pos u = *p;                              /* this row rowed in the dark */
    memset(&u.log[i], 0, sizeof u.log[i]);
    u.log[i].seen = u.log[i].glimpse = u.log[i].cove = u.log[i].seen2 = -1;
    u.log[i].beam = p->beam;
    u.log[i].patrol = p->patrol;
    track_row(t, &dark, &u, i, 1);
    float ring[SM_FAR], sum = 0, go[SM_FAR];
    int reach = i && p->log[i - 1].seen2 >= 0 ? SM_CHASE : SM_SAIL, nd = t->nsail[reach][p->patrol];
    for (int j = 0; j < nd; j++) {              /* where the patrol boat would go, nothing seen */
        ring[j] = ring_sum(t, dark.now.p, t->sail[p->patrol][j]);
        sum += go[j] = expf(14 * ring[j]);
    }
    float future = 0.5f + 0.16f * left;
    for (int j = 0; j < n; j++) {
        int c = m[j], g = -1, cove = b->cove[c], land = cove >= 0 && !(p->landed >> cove & 1);
        if (p->boat >= 0) smg_can_row(b, p->beam, p->patrol, p->boat, c, &g);
        int shown = smg_lit(b, p->beam, c);
        float risk = 0;
        if (shown) risk = b->dist[p->patrol][c] <= SM_CHASE + 1 ? 0.95f : 0.22f / (b->dist[p->patrol][c] - SM_CHASE);
        else {
            for (int d = 0; d < nd; d++)
                if (smg_near(b, t->sail[p->patrol][d], c)) risk += go[d] / sum;
            risk = 0.75f * risk + (g >= 0 ? 0.25f : 0);
            int off = turned_by(b->way[c], p->beam);
            if (off <= SM_TURN) risk += 0.05f;  /* the light may come */
        }
        int landed = p->landed | (land ? 1 << cove : 0);
        float best = 30;
        for (int q = 0; q < b->coves; q++) {    /* the next cove: near, and not under the patrol boat's nose */
            if (landed >> q & 1) continue;
            float guard = 5 - b->dist[p->patrol][b->at[q]], far = b->dist[c][b->at[q]] + (guard > 0 ? 0.8f * guard : 0);
            if (far < best) best = far;
        }
        if (landed == (1 << b->coves) - 1) best = 0;
        score[j] = (land ? 1.0f : 0) - 0.13f * best - risk * future;
    }
    return n;
}

static int softmax(const float *score, int n, float heat, ai_rng *r)
{
    float top = score[0], w[SM_MOVES], sum = 0;
    for (int i = 1; i < n; i++) top = score[i] > top ? score[i] : top;
    for (int i = 0; i < n; i++) sum += w[i] = expf((score[i] - top) / heat);
    float x = (float)ai_rand_f(r) * sum;
    for (int i = 0; i < n; i++)
        if ((x -= w[i]) < 0) return i;
    for (int i = 0; i < n; i++)
        if (score[i] == top) return i;
    return 0;
}

#define KEEPER_HEAT 0.035f
#define ROWER_HEAT 0.06f
static const float HEAT[AI_LEVELS] = {0, 0.15f, 0.08f};   /* how freely a level picks among moves nearly as good */
#define WIDE_SEA 9                              /* a bay so wide: medium, lost there with so few nights, plays on some */
#define WIDE_PLAYOUTS 65                        /* more and picks a little less freely */
#define WIDE_HEAT 0.13f

/* ---- medium and hard: the night played on ----------------------------------------------------------------------------------- */
/* what a night's end is worth to its smuggler */
static float worth(const smg_pos *p, int night)
{
    if (night == 0) return p->crates[0] - 0.004f * p->last[0];
    return (p->over == 2 ? 1 : p->over == 3 ? 0.5f : 0) + 0.05f * p->crates[1];
}

/* from p, its boat real, the keeper's knowledge in k, to the night's end */
static float play_on(const table *t, smg_pos *p, track *k, ai_rng *r)
{
    int night = p->night;
    uint8_t m[SM_MOVES];
    float s[SM_MOVES];
    while (p->phase == SM_ENTER || p->phase == SM_ROW || p->phase == SM_KEEP) {
        if (p->phase == SM_KEEP) {
            int n = keeper_scores(t, p, k, m, s);
            smg_make(&t->b, p, m[softmax(s, n, KEEPER_HEAT, r)]);
            track_keep(t, k, &p->log[p->round - 1]);
        } else {
            int n = smuggler_scores(t, p, k, m, s);
            smg_make(&t->b, p, m[softmax(s, n, ROWER_HEAT, r)]);
            track_row(t, k, p, p->round - 1, 1);
        }
    }
    return worth(p, night);
}

/* a boat, and the row that brought it, drawn from the chart (the keeper's guess of the real game) */
static void draw_boat(const table *t, smg_pos *p, const track *k, ai_rng *r)
{
    const smg_bay *b = &t->b;
    float x = (float)ai_rand_f(r);
    int c = -1;
    for (int i = 0; i < b->n; i++) {
        if (k->now.p[i] <= 0) continue;
        c = i;
        if ((x -= k->now.p[i]) < 0) break;
    }
    if (c < 0) return;
    smg_round *l = &p->log[p->round - 1];
    p->boat = l->to = (int8_t)c;
    if (b->cove[c] >= 0 && !(p->landed >> b->cove[c] & 1)) {   /* it has just landed one, then */
        l->cove = b->cove[c];
        p->landed |= (uint8_t)(1 << l->cove);
        p->crates[p->night]++;
        p->last[p->night] = p->round;
    }
    if (p->round < 2) return;
    float w[SM_CELLS], sum = 0;
    for (int a = 0; a < b->n; a++) {            /* where it came from: any square of the chart before that allows it */
        int g;
        w[a] = 0;
        if (k->old.p[a] <= 0 || !smg_can_row(b, l->beam, l->patrol, a, c, &g) || g != l->glimpse) continue;
        sum += w[a] = k->old.p[a];
    }
    x = (float)ai_rand_f(r) * sum;
    for (int a = 0; a < b->n; a++) {
        if (w[a] <= 0) continue;
        l->from = (int8_t)a;
        if ((x -= w[a]) < 0) break;
    }
    l->fast = l->from >= 0 && b->dist[l->from][c] == 2;
}

static int look_ahead(const table *t, const smg_pos *p, const track *k, int level, uint8_t *m, float *s, int n,
                      ai_rng *r)
{
    int keep = p->phase == SM_KEEP, top = n < ROOT_MOVES ? n : ROOT_MOVES;
    int wide = level == AI_MEDIUM && t->b.w >= WIDE_SEA, nights = wide ? WIDE_PLAYOUTS : PLAYOUTS[level];
    float sum[ROOT_MOVES] = {0};
    int cnt[ROOT_MOVES] = {0};
    for (int i = 0; i < top; i++)               /* the best first */
        for (int j = i + 1; j < n; j++)
            if (s[j] > s[i]) {
                float f = s[i]; s[i] = s[j]; s[j] = f;
                uint8_t q = m[i]; m[i] = m[j]; m[j] = q;
            }
    if (top < 2) return m[0];
    for (int g = 0; g < nights / top && !ai_cancelled(); g++) {
        smg_pos deal = *p;
        if (keep) draw_boat(t, &deal, k, r);
        uint64_t seed = ai_mix(ai_rand(r), (uint64_t)g);
        for (int i = 0; i < top; i++) {         /* the same boat, the same luck for each move */
            smg_pos q = deal;
            track kk = *k;
            ai_rng rr;
            ai_seed(&rr, seed);
            smg_make(&t->b, &q, m[i]);
            if (keep) track_keep(t, &kk, &q.log[q.round - 1]);
            else track_row(t, &kk, &q, q.round - 1, 1);
            sum[i] += play_on(t, &q, &kk, &rr);
            cnt[i]++;
        }
    }
    for (int i = 0; i < top; i++) {             /* close moves: one or the other, never the same night twice */
        if (!cnt[i]) return m[0];
        sum[i] = sum[i] / cnt[i] * (keep ? -1 : 1) + 0.02f * s[i];
    }
    return m[softmax(sum, top, wide ? WIDE_HEAT : HEAT[level], r)];
}

/* ---- easy -------------------------------------------------------------------------------------------------------- */
static int easy(const table *t, const smg_pos *p, uint8_t *m, ai_rng *r)
{
    const smg_bay *b = &t->b;
    int n = smg_moves(b, p, m);
    float s[SM_MOVES];
    if (p->phase == SM_KEEP) {                  /* to the last thing seen, older by the round; else about the coves */
        int c = -1, i = p->round - 1;
        const smg_round *l = &p->log[i];
        if (l->seen >= 0) c = l->seen;
        else if (l->cove >= 0) c = b->at[l->cove];
        else if (l->glimpse >= 0) c = l->glimpse;
        else if (smg_wake(p) >= 0) c = smg_wake(p);
        for (int j = 0; j < n; j++) {
            s[j] = 0.92f * (float)ai_rand_f(r);
            if (m[j] >= SM_BEAM) { s[j] += c >= 0 && b->way[c] == m[j] - SM_BEAM ? 0.9f : 0; continue; }
            if (c >= 0) s[j] += 0.35f * (b->dist[p->patrol][c] - b->dist[m[j]][c]);
        }
    } else {
        uint8_t way[SM_CELLS];
        to_cove(b, p->landed, way);
        for (int j = 0; j < n; j++) {
            int c = m[j];
            s[j] = 1.5f * (float)ai_rand_f(r) - 0.45f * way[c];
            if (smg_lit(b, p->beam, c)) s[j] -= 0.5f;
            if (b->dist[p->patrol][c] <= 2) s[j] -= 0.8f;
        }
    }
    int best = 0;
    for (int j = 1; j < n; j++)
        if (s[j] > s[best]) best = j;
    return m[best];
}

/* ---- the move ---------------------------------------------------------------------------------------------------- */
static int choose(const smg_bay *b, const smg_pos *v, int level, uint64_t seed)
{
    ai_rng r;
    uint8_t m[SM_MOVES];
    float s[SM_MOVES];
    int best = -1;
    ai_seed(&r, ai_mix(seed, (uint64_t)v->round * 8 + v->phase));
    table *t = malloc(sizeof *t);
    track *k = malloc(sizeof *k);
    if (t && k) {
        table_make(t, b);
        if (level <= AI_EASY) best = easy(t, v, m, &r);
        else {
            smg_pos all;
            smg_view(v, !v->night, &all);        /* what the keeper knows: the smuggler reckons with it too */
            track_all(t, &all, 1, k);
            int keep = v->phase == SM_KEEP, n;
            n = keep ? keeper_scores(t, v, k, m, s) : smuggler_scores(t, v, k, m, s);
            if (level > AI_HARD) level = AI_HARD;
            best = look_ahead(t, v, k, level, m, s, n, &r);
        }
    }
    free(t);
    free(k);
    return best;
}

static int think(int seat, int level, char *move, int cap)
{
    const smg_game *g = smugglers_live();
    smg_pos v;
    smg_view(&g->pos, seat, &v);                 /* the copy, at entry: only what the seat may see */
    if (cap < 4 || v.phase >= SM_DAWN || smg_side(&v) != seat) return 0;
    smg_bay b = g->bay;
    int m = choose(&b, &v, level, ai_session_seed());
    if (m < 0 || ai_cancelled()) return 0;
    smg_write(&b, m, move);
    return 1;
}

static int actor(void)                          /* the dawn between the nights waits for a tap: nobody's move */
{
    const smg_pos *p = &smugglers_live()->pos;
    return p->phase >= SM_DAWN ? -1 : smg_side(p);
}

static const bot smugglers_bot = {.think = think, .actor = actor, .play = smugglers_show};
REGISTER_BOT(smugglers, &smugglers_bot)
