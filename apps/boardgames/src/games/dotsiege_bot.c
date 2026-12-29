/*
 * Dot Siege's bot (bots.h), every sheet: Monte Carlo tree search with RAVE (games/rave.h) over a fast board of its
 * own, its tree and its playouts led by the game's tactics.
 *   - The board: a row of the sheet a word, so the outside is flooded a row at a time. A dot can close a fence only
 *     where two dots of one chain (joined by steps in eight directions: kept as rings) touch it with a gap between
 *     them; only there is the sheet flooded.
 *   - A shut: a free point where a player would close a fence round enemy dots at once. A shut is taken, or blocked.
 *   - The reading (one dot ahead): a dot that makes two shuts wins one of them, a dot that makes one
 *     forces the answer; net() follows such dots, one forcing the next, to a capture: a ladder or a net seen far ahead.
 *     The bot plays its own net, or looks for the dots that break the other's.
 *   - The playouts: shuts taken and blocked, else a dot near the last one or anywhere, touching both colours rather
 *     than none; cut short after a while (what is taken is taken), won by the dots taken, the more the surer.
 *   - The tree's first guesses: shuts, blocks, nets, then the points that touch the fight.
 * Easy plays few playouts, often misses a shut, and never reads a net; medium plays more, misses every other shut that
 * is not beside the last dot, and sees one in four of the dots that make two shuts; hard misses none and sees three in
 * five of them, but no further, so that a careful person has a chance (tests/ai_people1_test.c). No level puts a dot far
 * from all others: it would look lost.
 * It stops when it leads and the other has stopped, or when nothing on the sheet is in play for either (its playouts
 * take no more dots).
 * Runs on the worker thread: it copies the position at entry and touches nothing else (bots.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * Its moves are the game's notation ("d4", "stop"), played by dotsiege_show().
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/dotsiege.h"
#include "games/rave.h"

#define ROWS (DS_MAX_H + 2)
#define FULL ((1u << DS_ROW) - 1)
#define PLAYOUT 40                              /* a playout's dots, at most */
typedef uint16_t rows[ROWS];

typedef struct {
    rows live[2], dead[2], open;                /* the dots of each, live and taken; the free points */
    rows cuts[2];                               /* the points where a dot of each could close a fence (cut()) */
    uint8_t near[2][DS_PTS];                    /* the live dots round a point, a bit a direction (DS_STEP) */
    uint8_t head[DS_PTS], next[DS_PTS], size[DS_PTS];   /* a live dot's chain: its head, the ring of its dots */
    uint8_t list[DS_PTS], place[DS_PTS];        /* the free points, and where each one is in the list */
    int left, w, h, side, stops, last;
    int traps[2];                               /* 0: surely no trap of that player's on the sheet */
    int took[2], lead;                          /* lead: player 0's dots taken less player 1's, at the root */
    int *stir;                                  /* the root's search: the playouts in which a dot was taken; NULL */
    const uint16_t *save;                       /* at the root: the points that break the other's net; NULL */
} gst;

static inline int has(const uint16_t *r, int p) { return r[p / DS_ROW] >> (p % DS_ROW) & 1; }

/* a gap: a stretch of the ring round a point, free of who's dots, that touches the point by a side. Where there are two
 * at least, a dot of who's can close a fence. CUT: a bit a ring (near[]'s mask), 1: two gaps or more */
static const uint32_t CUT[8] = {0x0e0e0e00u, 0x0e0efffeu, 0x04045f54u, 0x04045f54u,
                                0x5f5f5f54u, 0x5f5fffffu, 0x04045f54u, 0x04045f54u};
static inline int cut(unsigned m) { return CUT[m >> 5] >> (m & 31) & 1; }

/* ---- the floods -------------------------------------------------------------------------------------------------- */
static inline unsigned spread(unsigned x, unsigned open)   /* x along the row, as far as open goes */
{
    for (;;) {
        unsigned y = (x | x << 1 | x >> 1) & open;
        y = (y | y << 1 | y >> 1) & open;
        if (y == x) return x;
        x = y;
    }
}

/* grows out over ~wall by side steps (n rows; each row of out spread already, none of it on wall) */
static void flow(uint16_t *out, const uint16_t *wall, int n)
{
    for (int moved = 1; moved;) {
        moved = 0;
        for (int r = 1; r < n; r++) {
            unsigned open = ~wall[r] & FULL, x = (out[r] | out[r - 1]) & open;
            if (x != out[r]) { out[r] = (uint16_t)spread(x, open); moved = 1; }
        }
        for (int r = n - 2; r >= 0; r--) {
            unsigned open = ~wall[r] & FULL, x = (out[r] | out[r + 1]) & open;
            if (x != out[r]) { out[r] = (uint16_t)spread(x, open); moved = 1; }
        }
    }
}

static void outside(uint16_t *out, const uint16_t *wall, int n)
{
    memset(out, 0, sizeof(rows));
    out[0] = out[n - 1] = FULL;
    for (int r = 1; r < n - 1; r++) out[r] = (uint16_t)spread(1u | 1u << (DS_ROW - 1), ~wall[r] & FULL);
    flow(out, wall, n);
}

/* ---- the chains -------------------------------------------------------------------------------------------------- */
static void join(gst *s, int a, int b)
{
    a = s->head[a];
    b = s->head[b];
    if (a == b) return;
    if (s->size[a] < s->size[b]) { int t = a; a = b; b = t; }
    int q = b;
    do { s->head[q] = (uint8_t)a; q = s->next[q]; } while (q != b);
    int t = s->next[a];
    s->next[a] = s->next[b];
    s->next[b] = (uint8_t)t;
    s->size[a] = (uint8_t)(s->size[a] + s->size[b]);
}

static void set_down(gst *s, int p, int who)     /* a live dot: the points round it, its chain */
{
    s->live[who][p / DS_ROW] |= (uint16_t)(1u << p % DS_ROW);
    s->head[p] = s->next[p] = (uint8_t)p;
    s->size[p] = 1;
    for (int d = 0; d < 8; d++) {
        int q = p + DS_STEP[d];
        s->near[who][q] |= (uint8_t)(1u << ((d + 4) & 7));
        if (cut(s->near[who][q])) s->cuts[who][q / DS_ROW] |= (uint16_t)(1u << q % DS_ROW);
        else s->cuts[who][q / DS_ROW] &= (uint16_t)~(1u << q % DS_ROW);
        if (has(s->live[who], q)) join(s, p, q);
    }
}

static void unlist(gst *s, int p)
{
    int i = s->place[p], q = s->list[--s->left];
    s->list[i] = (uint8_t)q;
    s->place[q] = (uint8_t)i;
    s->open[p / DS_ROW] &= (uint16_t)~(1u << p % DS_ROW);
}

static void again(gst *s)                        /* after a capture: everything from the live dots */
{
    rows live[2];
    memcpy(live, s->live, sizeof live);
    memset(s->near, 0, sizeof s->near);
    memset(s->live, 0, sizeof s->live);
    memset(s->cuts, 0, sizeof s->cuts);
    s->traps[0] = s->traps[1] = 1;
    for (int who = 0; who < 2; who++)
        for (int r = 1; r <= s->h; r++)
            for (unsigned b = live[who][r]; b; b &= b - 1) set_down(s, r * DS_ROW + __builtin_ctz(b), who);
}

/* ---- playing ----------------------------------------------------------------------------------------------------- */
/* could who close a fence at the free point p? Two dots round it of one chain, a gap on both sides between them */
static int may_shut(const gst *s, int p, int who)
{
    unsigned m = s->near[who][p];
    if (!cut(m)) return 0;
    int g[8], n = 0;
    /* a dot of each stretch between two gaps */
    for (int d = 0; d < 8; d += 2) {
        if (m >> d & 1) continue;
        for (int e = d + 1; e <= d + 2; e++)
            if (m >> (e & 7) & 1) { g[n++] = s->head[p + DS_STEP[e & 7]]; break; }
    }
    for (int i = 1; i < n; i++)
        for (int j = 0; j < i; j++)
            if (g[i] == g[j]) return 1;
    return 0;
}

/* the live enemy dots who takes by a dot on p (0: none) */
static int shut(const gst *s, int p, int who)
{
    if (!may_shut(s, p, who)) return 0;
    rows wall, out;
    memcpy(wall, s->live[who], sizeof wall);
    wall[p / DS_ROW] |= (uint16_t)(1u << p % DS_ROW);
    outside(out, wall, s->h + 2);
    int n = 0;
    for (int r = 1; r <= s->h; r++) n += __builtin_popcount(s->live[!who][r] & ~out[r] & FULL);
    return n;
}

/* is the free point p in a trap of the other's than who? */
static int in_trap(const gst *s, int p, int who)
{
    if ((s->near[!who][p] & 0x55) == 0x55) return 1;
    rows out;
    outside(out, s->live[!who], s->h + 2);
    return !has(out, p);
}

/* who's fences: takes every pocket with live enemy dots in it, as the rules do (dotsiege_rules.c); how many dots */
static int take(gst *s, int who)
{
    int n = s->h + 2, got = 0;
    rows out;
    outside(out, s->live[who], n);
    for (int r = 1; r <= s->h; r++) {
        unsigned in;
        while ((in = s->live[!who][r] & ~out[r] & FULL)) {
            rows pocket = {0}, wall, rest;
            pocket[r] = (uint16_t)spread(in & -in, ~s->live[who][r] & FULL);
            flow(pocket, s->live[who], n);
            for (int i = 1; i <= s->h; i++)
                wall[i] = (uint16_t)((pocket[i] << 1 | pocket[i] >> 1 | pocket[i - 1] | pocket[i + 1]) &
                                     s->live[who][i]);
            wall[0] = wall[n - 1] = 0;
            outside(rest, wall, n);
            for (int i = 1; i <= s->h; i++) {
                unsigned edge = (rest[i] << 1 | rest[i] >> 1 | rest[i - 1] | rest[i + 1]) & wall[i];
                unsigned ins = ~rest[i] & ~edge & FULL;
                if (!ins) continue;
                unsigned dots = s->live[!who][i] & ins, freed = s->dead[who][i] & ins;
                got += __builtin_popcount(dots);
                s->took[who] += __builtin_popcount(dots);
                s->took[!who] -= __builtin_popcount(freed);
                s->dead[!who][i] |= (uint16_t)dots;
                s->dead[who][i] &= (uint16_t)~freed;
                s->live[!who][i] &= (uint16_t)~dots;
                s->live[who][i] |= (uint16_t)freed;
                for (unsigned b = s->open[i] & ins; b; b &= b - 1) unlist(s, i * DS_ROW + __builtin_ctz(b));
            }
        }
    }
    if (got) again(s);
    return got;
}

static void play(gst *s, int p)
{
    int me = s->side;
    s->last = p;
    s->side ^= 1;
    if (p == DS_STOP) { s->stops++; return; }
    s->stops = 0;
    unlist(s, p);
    int mine = may_shut(s, p, me);
    set_down(s, p, me);
    if (mine && take(s, me)) return;
    s->traps[me] |= mine;                       /* a chain closed round nobody */
    if (s->traps[!me] && in_trap(s, p, me)) take(s, !me);
}

static int ended(const gst *s) { return s->stops >= 2 || !s->left; }

static void from_rules(const ds_pos *p, int last, gst *s)
{
    memset(s, 0, sizeof *s);
    s->w = p->w;
    s->h = p->h;
    s->side = p->side;
    s->stops = p->stops;
    s->last = last;
    for (int i = 0; i < DS_PTS; i++) {
        unsigned bit = 1u << i % DS_ROW;
        for (int who = 0; who < 2; who++) {
            if (ds_live(p, i, who)) s->live[who][i / DS_ROW] |= (uint16_t)bit;
            else if (p->dot[i] == 1 + who) s->dead[who][i / DS_ROW] |= (uint16_t)bit;
        }
        if (!ds_free(p, i)) continue;
        s->open[i / DS_ROW] |= (uint16_t)bit;
        s->place[i] = (uint8_t)s->left;
        s->list[s->left++] = (uint8_t)i;
    }
    again(s);
    for (int who = 0; who < 2; who++) s->took[who] = p->took[who];
    s->lead = s->took[0] - s->took[1];
    for (int who = 0; who < 2; who++) {
        rows out;
        outside(out, s->live[who], s->h + 2);
        s->traps[who] = 0;
        for (int r = 1; r <= s->h; r++) s->traps[who] |= (s->open[r] & ~out[r]) != 0;
    }
}

int dsb_same(const ds_game *g)                  /* the test's: the game played on the fast board ends as the rules' */
{
    gst a, b;
    from_rules(&g->pos[0], 0, &a);
    for (int i = 0; i < g->ply; i++) play(&a, g->move[i]);
    from_rules(ds_now(g), a.last, &b);
    return !memcmp(a.live, b.live, sizeof a.live) && !memcmp(a.dead, b.dead, sizeof a.dead) &&
           !memcmp(a.open, b.open, sizeof a.open) && !memcmp(a.near, b.near, sizeof a.near) &&
           !memcmp(a.cuts, b.cuts, sizeof a.cuts) && a.left == b.left && a.took[0] == b.took[0] &&
           a.took[1] == b.took[1] && a.side == b.side;
}

/* ---- the shuts --------------------------------------------------------------------------------------------------- */
/* who's best shut on the sheet (0: none), the dots it takes in *n; via: only the chain of that dot (0: any) */
static int best_shut(const gst *s, int who, int via, int *n)
{
    int best = 0;
    *n = 0;
    for (int r = 1; r <= s->h; r++)
        for (unsigned b = s->cuts[who][r] & s->open[r]; b; b &= b - 1) {
            int p = r * DS_ROW + __builtin_ctz(b);
            if (via) {                          /* it must touch that chain */
                int on = 0;
                for (unsigned m = s->near[who][p]; m; m &= m - 1)
                    on |= s->head[p + DS_STEP[__builtin_ctz(m)]] == s->head[via];
                if (!on) continue;
            }
            int v = shut(s, p, who);
            if (v > *n) { *n = v; best = p; }
        }
    return best;
}

/* ---- the reading: captures seen some dots ahead ------------------------------------------------------------------ */
typedef struct { long nodes, max; double until; } reader;   /* until: the time it has (ai_now_ms) */

/* who plays: a dot that leads to a capture whatever the other answers (0: none seen), the dots taken in *n. Every dot
 * of who's before the last makes a shut, so the other must block it; two shuts at once can't both be blocked. */
static int net(reader *R, const gst *s, int who, int depth, int *n)
{
    int first = best_shut(s, who, 0, n);
    if (first || !depth) return first;
    for (int i = 0; i < s->left; i++) {
        int p = s->list[i], foe = 0;
        if (!s->near[who][p]) continue;
        for (int d = 0; d < 8 && !foe; d++) foe = s->near[!who][p + DS_STEP[d]] != 0;
        if (!foe) continue;                     /* too far from the other's dots */
        if (++R->nodes > R->max || ((R->nodes & 63) == 0 && (ai_cancelled() || ai_now_ms() > R->until))) break;
        gst a = *s;
        int v, v2, c, z;
        a.side = who;
        play(&a, p);
        if (!has(a.live[who], p)) continue;     /* into a trap */
        z = best_shut(&a, who, p, &v);
        if (!z || best_shut(&a, !who, 0, &c)) continue;   /* nothing forced, or the other takes first */
        play(&a, z);                            /* the answer: the shut blocked */
        if (best_shut(&a, !who, 0, &c)) {       /* which makes a shut of its own: only a capture as good will do */
            if (!best_shut(&a, who, 0, &v2) || v2 < c) continue;
        } else if (!net(R, &a, who, depth - 1, &v2)) continue;
        *n = v2 < v ? v2 : v;
        return p;
    }
    *n = 0;
    return 0;
}

/* ---- nothing left to play for ------------------------------------------------------------------------------------ */
/* are all who's live dots anchored: joined to the edge of the sheet by sides, or by two free points at once (the other
 * takes one, who the other)? Each free point serves once. */
static int anchored(const gst *s, int who)
{
    rows solid, sea = {0}, used = {0};
    int n = s->h + 2;
    for (int r = 0; r < n; r++) {               /* the frame is open, and wide where the sheet is small */
        sea[r] = (uint16_t)(!r || r == n - 1 ? FULL : ~(((1u << s->w) - 1) << 1) & FULL);
        solid[r] = (uint16_t)(~(s->live[who][r] | sea[r]) & FULL);
    }
    for (int moved = 1; moved;) {
        moved = 0;
        flow(sea, solid, n);
        for (int r = 1; r <= s->h && !moved; r++)
            for (unsigned in = s->live[who][r] & ~sea[r]; in && !moved;) {
                rows g = {0};
                g[r] = (uint16_t)spread(in & -in, ~(unsigned)solid[r] & FULL);
                flow(g, solid, n);
                in &= ~(unsigned)g[r];
                int k = 0, at[2] = {0, 0};
                for (int i = 1; i <= s->h && k < 2; i++) {
                    unsigned a = g[i] << 1 | g[i] >> 1 | g[i - 1] | g[i + 1];
                    unsigned b = sea[i] << 1 | sea[i] >> 1 | sea[i - 1] | sea[i + 1];
                    for (unsigned f = a & b & s->open[i] & ~used[i]; f && k < 2; f &= f - 1)
                        at[k++] = i * DS_ROW + __builtin_ctz(f);
                }
                if (k < 2) continue;
                for (int j = 0; j < 2; j++) used[at[j] / DS_ROW] |= (uint16_t)(1u << at[j] % DS_ROW);
                for (int i = 1; i <= s->h; i++) sea[i] |= g[i];
                moved = 1;
            }
    }
    for (int r = 1; r <= s->h; r++)
        if (s->live[who][r] & ~sea[r]) return 0;
    return 1;
}

/* ---- the playouts ------------------------------------------------------------------------------------------------ */
static int dull(const gst *s, int p)            /* a point not worth a dot: its four sides are one player's */
{
    return (s->near[0][p] & 0x55) == 0x55 || (s->near[1][p] & 0x55) == 0x55;
}

/* nothing within two steps of a point: a dot there looks lost */
static int lonely(const gst *s, int p)
{
    for (int r = p / DS_ROW - 2; r <= p / DS_ROW + 2; r++)
        for (int c = p % DS_ROW - 2; c <= p % DS_ROW + 2; c++)
            if (r > 0 && r <= s->h && c > 0 && c <= s->w && ((s->live[0][r] | s->live[1][r]) >> c & 1)) return 0;
    return 1;
}

/* a point near the last dot, or anywhere */
static int any_point(const gst *s, ai_rng *r)
{
    if (s->last && ai_rand_n(r, 4))
        for (int k = 0; k < 6; k++) {
            int p = s->last + (ai_rand_n(r, 5) - 2) * DS_ROW + ai_rand_n(r, 5) - 2;
            if (p > 0 && p < DS_PTS && has(s->open, p) && !dull(s, p)) return p;
        }
    for (int k = 0; k < 8; k++) {
        int p = s->list[ai_rand_n(r, s->left)];
        if (!dull(s, p)) return p;
    }
    return s->list[ai_rand_n(r, s->left)];
}

/* a dot that reads nothing: of two points at random, the one that touches more colours */
static int somewhere(const gst *s, ai_rng *r)
{
    int a = any_point(s, r), b = any_point(s, r);
    return !!s->near[0][b] + !!s->near[1][b] > !!s->near[0][a] + !!s->near[1][a] ? b : a;
}

/* a dot that reads nothing, but in the fight (an oversight) */
static int in_fight(const gst *s, ai_rng *r)
{
    int p = somewhere(s, r);
    for (int k = 0; k < 40 && lonely(s, p); k++) p = somewhere(s, r);
    return p;
}

static int playout_move(const gst *s, ai_rng *r)
{
    int me = s->side, v = 0, w = 0, mine = best_shut(s, me, 0, &v);
    int theirs = best_shut(s, !me, s->last && has(s->live[!me], s->last) ? s->last : 0, &w);
    if (mine && v >= w) return mine;
    return theirs ? theirs : somewhere(s, r);
}

/* who wins from here, 0 or 1: the dots taken, and the dots taken since the root, each making it surer */
static int judge(const gst *s, ai_rng *r)
{
    int d = s->took[0] - s->took[1];            /* as many each: player 1 wins */
    float a = 1 / (1 + expf(-1.1f * (d - 0.5f))), b = 1 / (1 + expf(-0.8f * (d - s->lead)));
    return ai_rand_f(r) < 0.4f * a + 0.6f * b ? 0 : 1;
}

static int r_playout(void *st, ai_rng *r, int *mv, uint8_t *pl, int cap, int *len)
{
    gst *s = st;
    *len = 0;
    for (int k = 0; k < PLAYOUT && !ended(s); k++) {
        int m = playout_move(s, r);
        if (*len < cap) { mv[*len] = m; pl[*len] = (uint8_t)s->side; (*len)++; }
        play(s, m);
    }
    if (s->stir) *s->stir += s->took[0] - s->took[1] != s->lead;
    return judge(s, r);
}

/* ---- the tree ---------------------------------------------------------------------------------------------------- */
static int r_expand(const void *st, int *mv, float *prior, float *weight)
{
    const gst *s = st;
    int me = s->side, k = 0;
    if (ended(s)) return 0;
    for (int i = 0; i < s->left; i++) {
        int p = s->list[i], v, w;
        float pr = 0.45f, wt = 4;
        if (dull(s, p) || lonely(s, p)) { pr = 0.05f; wt = 20; }
        else if ((v = shut(s, p, me))) { pr = 0.85f + 0.02f * (v < 6 ? v : 6); wt = 25; }
        else if ((w = shut(s, p, !me))) { pr = 0.8f + 0.02f * (w < 6 ? w : 6); wt = 25; }
        else {
            unsigned a = s->near[me][p], b = s->near[!me][p];
            int dx = s->last ? abs(DS_X(p) - DS_X(s->last)) : 9, dy = s->last ? abs(DS_Y(p) - DS_Y(s->last)) : 9;
            if (a && b) { pr = 0.55f; wt = 6; }
            else if (a || b) pr = 0.5f;
            if (dx <= 2 && dy <= 2) { pr += 0.05f; wt = 8; }
        }
        if (s->save) { pr = has(s->save, p) ? 0.8f : 0.3f; wt = 40; }
        mv[k] = p;
        prior[k] = pr;
        weight[k++] = wt;
    }
    return k;
}

static void r_make(void *st, int m) { ((gst *)st)->save = NULL; play(st, m); }
static int r_side(const void *st) { return ((const gst *)st)->side; }
static int r_over(const void *st, int *winner)
{
    const gst *s = st;
    if (!ended(s)) return 0;
    *winner = s->took[0] <= s->took[1];
    return 1;
}

static const rave_game RG = {
    .size = sizeof(gst), .moves_max = DS_PTS, .expand = r_expand, .make = r_make, .side = r_side,
    .over = r_over, .playout = r_playout, .rave_k = 800, .explore = 0, .expand_at = 3,
};

/* ---- the choice -------------------------------------------------------------------------------------------------- */
/* the move for this position, at a level: a point or DS_STOP */
int dsb_choose(const ds_pos *p, int last, int level, uint64_t seed, ai_stats *stats)
{
    gst s;
    ai_rng rng;
    if (stats) memset(stats, 0, sizeof *stats);
    from_rules(p, last, &s);
    if (!s.left) return DS_STOP;
    int me = s.side, v, w, n;
    ai_seed(&rng, ai_mix(seed, (uint64_t)s.left << 32 | (uint64_t)last));
    int mine = best_shut(&s, me, 0, &v), theirs = best_shut(&s, !me, 0, &w);
    if (!mine && !theirs && anchored(&s, 0) && anchored(&s, 1)) return DS_STOP;
    if (s.stops && !mine && s.took[me] - s.took[!me] >= !me) return DS_STOP;   /* the other gives in */
    if (level < AI_HARD && theirs && (!mine || w > v)) {   /* it does not always see what is far from the last dot */
        int far = !last || abs(DS_X(theirs) - DS_X(last)) > 1 || abs(DS_Y(theirs) - DS_Y(last)) > 1;
        int miss = level == AI_EASY ? far ? 75 : 45 : far ? 50 : 15;
        if (ai_rand_n(&rng, 100) < miss) return in_fight(&s, &rng);
    }
    long area = s.w * s.h;                      /* medium: as strong on every sheet; hard: the same number for all */
    long iters = level == AI_EASY ? 15 : level == AI_HARD ? 250 : 75 * area * area / (108 * 108);
    static const int DEPTH[AI_LEVELS] = {0, 1, 1};
    double t0 = ai_now_ms(), ms = ai_level_budget(level).ms * 0.9;
    reader R = {0, 5000, t0 + 0.3 * ms};
    rows save = {0};
    if (!mine && !theirs && level > AI_EASY && ai_rand_n(&rng, 100) < (level == AI_HARD ? 60 : 25)) {
        int m = net(&R, &s, me, DEPTH[level], &n);
        if (m) return m;
        if (level == AI_HARD) {
            R.nodes = 0;
            int at = net(&R, &s, !me, DEPTH[level], &n), any = 0;
            R.max = 1500;
            for (int i = 0; at && i < s.left && ai_now_ms() < R.until; i++) {
                int q = s.list[i];
                if (abs(DS_X(q) - DS_X(at)) > 3 || abs(DS_Y(q) - DS_Y(at)) > 3 || dull(&s, q)) continue;
                gst a = s;
                play(&a, q);
                R.nodes = 0;
                if (!has(a.live[me], q) || net(&R, &a, !me, DEPTH[level], &n)) continue;
                save[q / DS_ROW] |= (uint16_t)(1u << q % DS_ROW);
                any = 1;
            }
            if (any) s.save = save;
        }
    }
    float rate;
    int stir = 0;
    s.stir = &stir;
    int m = rave_search(&RG, &s, iters, (int)(ms - (ai_now_ms() - t0)), &rng, &rate, NULL, stats);
    if (stats) stats->nodes = stir;
    if (level > AI_EASY && 100 * stir <= iters) return DS_STOP;   /* nothing happens any more */
    if (m < 0) return s.list[0];
    return lonely(&s, m) ? in_fight(&s, &rng) : m;
}

static int think(int seat, int level, char *move, int cap)
{
    const ds_game *g = dotsiege_live();
    ds_pos p = *ds_now(g);                      /* the copy, at entry: nothing else is read */
    int last = g->ply ? g->move[g->ply - 1] : 0;
    if (p.over || p.side != seat || cap < 8) return 0;
    level = level <= AI_EASY ? AI_EASY : level >= AI_HARD ? AI_HARD : AI_MEDIUM;
    int m = dsb_choose(&p, last, level, ai_session_seed(), NULL);
    if (ai_cancelled()) return 0;
    ds_name(m, move);
    return 1;
}

static const bot dotsiege_bot = {.think = think, .play = dotsiege_show};
REGISTER_BOT(dotsiege, &dotsiege_bot)
