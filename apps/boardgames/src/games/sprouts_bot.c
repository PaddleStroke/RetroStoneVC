/*
 * Bud to Bud's bot (bots.h). It never looks at the drawing: only at the map of the rules, where the end of the game can
 * be worked out whole.
 *   - Once no living bud lies on both, two parts of the drawing are two games side by side: each is worth a number (its
 *     nimber: the smallest one that none of its moves leaves), and whoever leaves numbers whose binary sum is 0 wins.
 *   - What is dead is forgotten (full buds, closed spaces), and a position is known by a hash that does not see how the
 *     drawing is turned, mirrored or named: a few thousand different ones are the whole of a game of four buds.
 * Hard works out all it can within its budget and plays to win; lost, it leaves the position with the fewest good answers.
 * Before that it draws at random, as anybody does: nobody can tell who is winning yet. Medium sees the end coming later,
 * and slips now and then. Easy ends the game when it can, but near the end it leaves the last stem to the other player
 * if there is a way: whoever looks for it beats easy more often than not (a level that only sees less far is as good as
 * a person who draws at random, and nobody could tell it from medium).
 * Runs on the worker thread: it copies the position at entry and touches nothing else. No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdlib.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/sprouts.h"

#define LOG 17                                  /* the table of a think: 1 MB */
#define LOG_WIDE 22                             /* the test's, for a whole game of six buds: 32 MB */
#define LIST 768

typedef struct {
    uint64_t *key;                              /* a position's hash (0: free), its nimber in the low byte */
    size_t mask;                                /* its places, less one */
    long made, most;                            /* the moves tried, the budget */
    double t0;
    int ms;
    int out;                                    /* 1: over the budget, or cancelled */
} brain;

static uint64_t mix2(uint64_t a, uint64_t b) { return ai_mix(a, b); }

/* ---- a position's parts ------------------------------------------------------------------------------------------------ */
typedef struct {
    uint8_t alive[BUD_FACES];                   /* a face where one can draw: 1 + the part it belongs to */
    uint64_t hash[BUD_FACES];                   /* a part's */
    int parts;
} land;

/* a living bud's corners in living faces, in the order of their darts */
static int open_corners(const bud_pos *p, const land *l, int s, int c[3])
{
    int k = bud_corners(p, s, c), n = 0;
    for (int i = 0; i < k; i++)
        if (l->alive[bud_face(p, s, c[i])]) c[n++] = c[i];
    return n;
}

static void survey(const bud_pos *p, land *l)
{
    int lives[BUD_FACES] = {0}, c[3];
    memset(l, 0, sizeof *l);
    for (int s = 0; s < p->spots; s++) {
        int k = bud_corners(p, s, c);
        for (int i = 0; i < k; i++) {
            int f = bud_face(p, s, c[i]);
            if (!i || f != bud_face(p, s, c[0])) lives[f] += 3 - p->deg[s];
        }
    }
    for (int f = 0; f < p->faces; f++)
        if (lives[f] >= 2) l->alive[f] = (uint8_t)(1 + f);
    for (int s = 0; s < p->spots; s++) {        /* a bud between two living faces ties them */
        if (open_corners(p, l, s, c) < 2) continue;
        int a = l->alive[bud_face(p, s, c[0])], b = l->alive[bud_face(p, s, c[1])];
        if (a != b)
            for (int f = 0; f < p->faces; f++)
                if (l->alive[f] == b) l->alive[f] = (uint8_t)a;
    }
    uint64_t mark[BUD_SPOTS], next[BUD_SPOTS], face[BUD_FACES];
    for (int s = 0; s < p->spots; s++) mark[s] = 11 + p->deg[s] + 5u * (unsigned)open_corners(p, l, s, c);
    for (int round = 0; round < 4; round++) {
        uint64_t left[BUD_FACES] = {0}, right[BUD_FACES] = {0}, near[BUD_DARTS + BUD_SPOTS];
        uint8_t seen[BUD_DARTS] = {0};
        for (int s = 0; s < p->spots; s++)
            if (!p->deg[s] && l->alive[p->lone[s]]) {
                left[p->lone[s]] += mix2(mark[s], 1);
                right[p->lone[s]] += mix2(mark[s], 1);
            }
        for (int d = 0; d < 4 * p->moves; d++) {
            if (seen[d] || !l->alive[p->face[d]]) continue;
            int at[BUD_DARTS], n = 0, e = d;
            do {
                seen[e] = 1;
                if (p->deg[p->from[e]] < 3) at[n++] = e;
                e = bud_on(p, e);
            } while (e != d);
            if (!n) continue;                   /* a contour of full buds: nothing */
            uint64_t a = (uint64_t)n, b = (uint64_t)n;
            for (int i = 0; i < n; i++) {
                uint64_t x = mark[p->from[at[i]]], u = mark[p->from[at[(i + 1) % n]]], v = mark[p->from[at[(i + n - 1) % n]]];
                a += mix2(mix2(x, u), mark[p->from[at[(i + 2) % n]]]);
                b += mix2(mix2(x, v), mark[p->from[at[(i + 2 * n - 2) % n]]]);
                near[at[i]] = mix2(u < v ? u : v, u < v ? v : u);
            }
            left[p->face[d]] += mix2(a, 2);
            right[p->face[d]] += mix2(b, 2);
        }
        for (int f = 0; f < p->faces; f++)
            face[f] = left[f] < right[f] ? mix2(left[f], right[f]) : mix2(right[f], left[f]);
        for (int s = 0; s < p->spots; s++) {
            int k = p->deg[s] < 3 ? open_corners(p, l, s, c) : 0;
            next[s] = mix2(mark[s], 3);
            for (int i = 0; i < k; i++)
                next[s] += mix2(face[bud_face(p, s, c[i])], c[i] < 0 ? 4 : near[c[i]]);
        }
        memcpy(mark, next, sizeof mark);
    }
    uint64_t sum[BUD_FACES + 1] = {0};
    int part[BUD_FACES + 1] = {0};
    for (int f = 0; f < p->faces; f++)
        if (l->alive[f]) sum[l->alive[f]] += mix2(face[f], 5);
    for (int f = 0; f < p->faces; f++) {
        if (!l->alive[f]) continue;
        int r = l->alive[f];
        if (!part[r]) {
            l->hash[l->parts] = sum[r];
            part[r] = ++l->parts;
        }
        l->alive[f] = (uint8_t)part[r];
    }
}

/* the moves in one part (1 ..; 0: in all), what is dead left on the right */
static int list(const bud_pos *p, const land *l, int part, bud_move *out, int cap)
{
    struct { int8_t s, c, f, k; } q[2 * BUD_SPOTS];
    int nq = 0, n = 0, c[3];
    uint32_t living[BUD_FACES] = {0};
    for (int s = 0; s < p->spots; s++) {
        int k = open_corners(p, l, s, c);
        for (int i = 0; i < k; i++) {
            int f = bud_face(p, s, c[i]);
            if (part && l->alive[f] != part) continue;
            q[nq].s = (int8_t)s;
            q[nq].c = (int8_t)c[i];
            q[nq].f = (int8_t)f;
            q[nq].k = (int8_t)bud_contour(p, s, c[i]);
            living[f] |= 1u << q[nq++].k;
        }
    }
    for (int i = 0; i < nq; i++)
        for (int j = i; j < nq; j++) {
            if (q[j].f != q[i].f || (q[i].s == q[j].s && p->deg[q[i].s] > 1)) continue;
            bud_move m = {q[i].s, q[j].s, q[i].c, q[j].c, q[i].k == q[j].k, 0};
            uint32_t free = m.same ? living[q[i].f] & ~(1u << q[i].k) : 0;
            if (i == j && !p->deg[m.a]) free &= free - 1;
            for (uint32_t set = free;; set = (set - 1) & free) {
                m.left = set;
                if (n < cap) out[n++] = m;
                if (!set) break;
            }
        }
    return n;
}

/* ---- nimbers ------------------------------------------------------------------------------------------------------------- */
static int part_value(brain *b, const bud_pos *p, const land *l, int part);

static int value(brain *b, const bud_pos *p)    /* the binary sum of all the parts' */
{
    land l;
    int v = 0;
    survey(p, &l);
    for (int i = 1; i <= l.parts && !b->out; i++) v ^= part_value(b, p, &l, i);
    return v;
}

static int part_value(brain *b, const bud_pos *p, const land *l, int part)
{
    uint64_t h = (mix2(l->hash[part - 1], 77) | 256) & ~255ull;
    size_t i = (size_t)(h >> 20) & b->mask;
    for (int k = 0; k < 8; k++, i = (i + 1) & b->mask)
        if ((b->key[i] & ~255ull) == h) return (int)(b->key[i] & 255);
    bud_move m[LIST];
    int n = list(p, l, part, m, LIST);
    uint64_t tried[LIST], got = 0;
    int nt = 0;
    for (int j = 0; j < n && !b->out; j++) {
        bud_pos q = *p;
        land k;
        if (++b->made > b->most || ((b->made & 255) == 0 && (ai_cancelled() || ai_now_ms() - b->t0 > b->ms))) b->out = 1;
        bud_make(&q, m[j]);
        survey(&q, &k);
        uint64_t sum = 1;                       /* only the parts that come of this one */
        int mine[BUD_FACES] = {0}, v = 0, again = 0;
        for (int f = 0; f < q.faces; f++)
            if (k.alive[f] && (f >= p->faces || l->alive[f] == part)) mine[k.alive[f] - 1] = 1;
        for (int e = 0; e < k.parts; e++)
            if (mine[e]) sum += mix2(k.hash[e], 9);
        for (int e = 0; e < nt && !again; e++) again = tried[e] == sum;
        if (again) continue;
        tried[nt++] = sum;
        for (int e = 0; e < k.parts && !b->out; e++)
            if (mine[e]) v ^= part_value(b, &q, &k, e + 1);
        got |= 1ull << (v & 63);
    }
    if (b->out) return 0;
    int v = 0;
    while (got >> v & 1) v++;
    i = (size_t)(h >> 20) & b->mask;
    for (int k = 0; k < 7 && b->key[i]; k++) i = (i + 1) & b->mask;
    b->key[i] = h | (uint64_t)v;
    return v;
}

static int brain_new(brain *b, long most, int ms, int log)
{
    memset(b, 0, sizeof *b);
    b->key = calloc((size_t)1 << log, sizeof *b->key);
    b->mask = ((size_t)1 << log) - 1;
    b->most = most;
    b->ms = ms;
    b->t0 = ai_now_ms();
    return b->key != NULL;
}

/* the value of a position within a budget, for the test: -1 not found; *made the moves tried */
int sprouts_value(const bud_pos *p, long most, long *made)
{
    brain b;
    if (!brain_new(&b, most, 1 << 30, most > 10000000 ? LOG_WIDE : LOG)) return -1;
    int v = value(&b, p);
    if (made) *made = b.made;
    free(b.key);
    return b.out ? -1 : v;
}

/* ---- a move ---------------------------------------------------------------------------------------------------------------- */
/* the lives left where one can still draw: the game lasts fewer stems than that */
static int lives_left(const bud_pos *p, const land *l)
{
    int n = 0, c[3];
    for (int s = 0; s < p->spots; s++)
        if (open_corners(p, l, s, c)) n += 3 - p->deg[s];
    return n;
}

typedef struct {
    long most;                                  /* the moves tried at a think, at most */
    int sees;                                   /* it works the end out from so many lives on */
    int slips;                                  /* times in a hundred it does not look */
} level_t;
static const level_t LEVEL[AI_LEVELS] = {{0, 5, 20}, {6000, 8, 32}, {110000, 99, 0}};
#define SEES_THREE 6                            /* medium on three buds: 8 of their 9 lives was the whole game, as hard */

/* 1: a stem ends the game now; its number in *win when it is asked for */
static int last_stem(const bud_pos *p, const bud_move *m, int n, int *win)
{
    for (int i = 0; i < n; i++) {
        bud_pos q = *p;
        bud_make(&q, m[i]);
        if (!q.over) continue;
        if (win) *win = i;
        return 1;
    }
    return 0;
}

/* easy's move among m: the last stem; else one that leaves it to the other player; else the first */
static int kind_move(const bud_pos *p, const bud_move *m, int n)
{
    int win = 0;
    if (last_stem(p, m, n, &win)) return win;
    for (int i = 0; i < n; i++) {
        bud_pos q = *p;
        bud_move a[LIST];
        land k;
        bud_make(&q, m[i]);
        survey(&q, &k);
        if (last_stem(&q, a, list(&q, &k, 0, a, LIST), NULL)) return i;
    }
    return 0;
}

/* the move of `level` in position p; 0: none. All draw their first stem at random, and half the time
 * the one after: whoever looks first at a position nobody has looked at wins it two times in three, and three to five
 * buds are won by the first player from the start. Neither side of the opening is ahead so.
 * On three buds a game is seven stems, and three at random were nearly all of it (hard won three games in four against
 * chance, and the first player five in six between two hards): there hard looks from the second stem on. */
int sprouts_choose(const bud_pos *p, int level, uint64_t seed, int ms, bud_move *out, long *made)
{
    level = level < AI_EASY ? AI_EASY : level > AI_HARD ? AI_HARD : level;
    const level_t *L = &LEVEL[level];
    bud_move m[LIST];
    land l;
    ai_rng r;
    ai_seed(&r, seed);
    survey(p, &l);
    int n = p->over ? 0 : list(p, &l, 0, m, LIST);
    if (made) *made = 0;
    if (!n) return 0;
    for (int i = n - 1; i > 0; i--) {           /* among equals, any */
        int j = ai_rand_n(&r, i + 1);
        bud_move t = m[i];
        m[i] = m[j];
        m[j] = t;
    }
    *out = m[0];
    int three = p->spots - p->moves == 3, sees = three && level == AI_MEDIUM ? SEES_THREE : L->sees;
    int early = three && level == AI_HARD ? p->moves < 1 : p->moves < 2 || (p->moves == 2 && ai_rand_n(&r, 2));
    if (early || lives_left(p, &l) > sees || ai_rand_n(&r, 100) < L->slips) return 1;
    if (level == AI_EASY) {
        *out = m[kind_move(p, m, n)];
        return 1;
    }
    brain b;
    if (!brain_new(&b, L->most, ms, LOG)) return 1;
    int won = 0;
    for (int i = 0; i < n && !won && !b.out; i++) {
        bud_pos q = *p;
        bud_make(&q, m[i]);
        won = !value(&b, &q) && !b.out;
        if (won) *out = m[i];
    }
    if (!won && !b.out && level == AI_HARD) {   /* lost: where the fewest answers win */
        double least = 2;
        for (int i = 0; i < n && !b.out; i++) {
            bud_pos q = *p;
            bud_move a[LIST];
            land k;
            bud_make(&q, m[i]);
            survey(&q, &k);
            int na = list(&q, &k, 0, a, LIST), good = 0;
            for (int j = 0; j < na && !b.out; j++) {
                bud_pos z = q;
                bud_make(&z, a[j]);
                good += !value(&b, &z);
            }
            if (na && !b.out && (double)good / na < least) {
                least = (double)good / na;
                *out = m[i];
            }
        }
    }
    if (made) *made = b.made;
    free(b.key);
    return 1;
}

static int think(int seat, int level, char *move, int cap)
{
    bud_pos p = *bud_now(sprouts_live());
    bud_move m;
    if (p.over || p.side != seat || cap < 24 || ai_cancelled()) return 0;
    if (!sprouts_choose(&p, level, ai_mix(ai_session_seed(), 31u * p.moves + (unsigned)seat), ai_level_budget(level).ms, &m, NULL))
        return 0;
    if (ai_cancelled()) return 0;
    bud_write(&p, m, move);
    return 1;
}

static const bot sprouts_bot = {.think = think, .play = sprouts_show};
REGISTER_BOT(sprouts, &sprouts_bot)
