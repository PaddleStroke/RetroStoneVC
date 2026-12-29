/*
 * Cutlass and Choose's bot (bots.h). It knows what a player at its seat knows (fs_view): the treasures seen so far, so
 * the ones still to come, and the shut one only when it divides.
 *   easy    counts what its hoard would be worth with a pile, never what the other's would; now and then it misjudges
 *           by a lot;
 *   medium  counts both hoards, a little of what may still come, and takes the shut treasure for an average one;
 *   hard    plays the rest of the game out many times over for each way to share the six (sharings): how likely the win
 *           is with each. Then a round is a small game with a secret, and it solves that game (regret matching): how a
 *           divider who knows the box should mix his piles so that they give nothing away, how the other should
 *           answer. Piles that no good divider would make: it asks itself what box would make a person want them.
 * Runs on the worker thread: it copies its own view of the game at entry and touches nothing else.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * Its moves are the game's notation: "a112212", "b2".
 */
#include <math.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/fairshares.h"

#define SPLITS ((1 << (FS_SIX - 1)) - 1)        /* the ways to share: the treasures beside the shut one (all of them: no) */
#define SHUT (1 << (FS_SIX - 1))
#define PLAYS 360                               /* hard: the ends it imagines */
#define GLANCES 5                              /* medium */
#define ITERS 900                               /* the round's solving */

typedef struct {
    fs_game g;                                  /* what the seat knows */
    int who;                                    /* the divider */
    int left;                                   /* the rounds after this one */
    float odds[FS_TYPES];                       /* what the shut one may be, before the piles say anything */
    float v[FS_TYPES][1 << FS_SIX];             /* how the divider stands with those treasures (-1 .. 1), the shut one
                                                 * being that */
} mind;

/* ---- the sharings weighed --------------------------------------------------------------------------------------------- */
static void draw_from(uint8_t *a, int n, int need, ai_rng *r)
{
    for (int i = 0; i < need; i++) {
        int j = i + ai_rand_n(r, n - i);
        uint8_t t = a[i];
        a[i] = a[j], a[j] = t;
    }
}

static int learn(mind *b, int plays, ai_rng *r) /* 0: cancelled */
{
    uint8_t cnt[FS_TYPES], bag[FS_SACK];
    const uint8_t *six = fs_six(&b->g, b->g.round);
    int n = 0, w = b->who;
    fs_unseen(&b->g, cnt);
    if (six[FS_SIX - 1] < FS_TYPES) cnt[six[FS_SIX - 1]]++;   /* (the divider: as the other sees it) */
    for (int t = 0; t < FS_TYPES; t++)
        for (int i = 0; i < cnt[t]; i++) bag[n++] = (uint8_t)t;
    memset(b->v, 0, sizeof b->v);
    for (int t = 0; t < FS_TYPES; t++) b->odds[t] = (float)cnt[t] / (float)n;
    if (!b->left) plays = 1;
    for (int k = 0; k < plays; k++) {
        if (!(k & 15) && ai_cancelled()) return 0;
        uint8_t end[2][FS_TYPES];
        memcpy(end, b->g.has, sizeof end);
        draw_from(bag, n, 1 + b->left * FS_SIX, r);
        for (int j = 0; j < b->left; j++) {     /* three and three, or two and four */
            int z = ai_rand_n(r, 10), half = FS_SIX / 2 - (z < 2) + (z > 7);
            for (int i = 0; i < FS_SIX; i++) end[i < half][bag[1 + j * FS_SIX + i]]++;
        }
        for (int t = 0; t < FS_TYPES; t++) {
            if (!cnt[t]) continue;
            uint8_t e[2][FS_TYPES];
            memcpy(e, end, sizeof e);
            int mine = e[0][t] - b->g.has[0][t], used = mine + e[1][t] - b->g.has[1][t];
            if (bag[0] != t && ai_rand_n(r, cnt[t]) < used) {   /* the shut one came again later: another instead */
                int q = ai_rand_n(r, used) >= mine;
                e[q][t]--, e[q][bag[0]]++;
            }
            uint8_t all[FS_SIX];
            memcpy(all, six, FS_SIX);
            all[FS_SIX - 1] = (uint8_t)t;
            for (int m = 0; m <= FS_ALL; m++) {
                uint8_t h[2][FS_TYPES];
                memcpy(h, e, sizeof h);
                for (int i = 0; i < FS_SIX; i++) h[m >> i & 1 ? w : !w][all[i]]++;
                int d = fs_score(h, w) - fs_score(h, !w);
                b->v[t][m] += b->left ? tanhf(d / 6.0f) : (d > 0 || (d == 0 && w == 0) ? 1.0f : -1.0f) + 0.004f * d;
            }
        }
    }
    for (int t = 0; t < FS_TYPES; t++)
        for (int m = 0; m <= FS_ALL; m++) b->v[t][m] /= (float)plays;
    return 1;
}

/* the divider's worth when he puts s with the shut one (t) and the other takes that pile (0) or leaves it to him (1) */
static float worth(const mind *b, int t, int s, int leaves) { return b->v[t][leaves ? s | SHUT : FS_ALL & ~(s | SHUT)]; }

/* ---- the round solved ------------------------------------------------------------------------------------------------- */
typedef struct {
    float cut[FS_TYPES][SPLITS];                /* the shut one being t: how often the divider makes the piles s */
    float pick[SPLITS][2];                      /* how often the other takes the pile with it (0), the other one (1) */
} plan;

static int solve(const mind *b, plan *p)        /* 0: cancelled */
{
    float rd[FS_TYPES][SPLITS] = {{0}}, rc[SPLITS][2] = {{0}};
    memset(p, 0, sizeof *p);
    for (int it = 1; it <= ITERS; it++) {
        float pc[SPLITS][2], w[SPLITS][2] = {{0}};
        if (!(it & 63) && ai_cancelled()) return 0;
        for (int s = 0; s < SPLITS; s++) {
            float sum = rc[s][0] + rc[s][1];
            pc[s][0] = sum > 0 ? rc[s][0] / sum : 0.5f;
            pc[s][1] = 1 - pc[s][0];
            for (int k = 0; k < 2; k++) p->pick[s][k] += (float)it * pc[s][k];
        }
        for (int t = 0; t < FS_TYPES; t++) {
            if (b->odds[t] <= 0) continue;
            float sum = 0, mean = 0, e[SPLITS];
            for (int s = 0; s < SPLITS; s++) sum += rd[t][s];
            for (int s = 0; s < SPLITS; s++) {
                float q = sum > 0 ? rd[t][s] / sum : 1.0f / SPLITS, take = worth(b, t, s, 0), leave = worth(b, t, s, 1);
                e[s] = pc[s][0] * take + pc[s][1] * leave;
                mean += q * e[s];
                w[s][0] -= b->odds[t] * q * take, w[s][1] -= b->odds[t] * q * leave;
                p->cut[t][s] += (float)it * q;
            }
            for (int s = 0; s < SPLITS; s++) rd[t][s] = fmaxf(0, rd[t][s] + e[s] - mean);
        }
        for (int s = 0; s < SPLITS; s++) {
            float mean = pc[s][0] * w[s][0] + pc[s][1] * w[s][1];
            for (int k = 0; k < 2; k++) rc[s][k] = fmaxf(0, rc[s][k] + w[s][k] - mean);
        }
    }
    const float total = ITERS * (ITERS + 1) / 2.0f;
    for (int s = 0; s < SPLITS; s++) {
        for (int t = 0; t < FS_TYPES; t++) p->cut[t][s] /= total;
        for (int k = 0; k < 2; k++) p->pick[s][k] /= total;
    }
    return 1;
}

static int drawn(const float *p, int n, ai_rng *r)   /* one of n, by its share; the rare ones never */
{
    float sum = 0;
    for (int i = 0; i < n; i++) sum += p[i] < 0.02f ? 0 : p[i];
    float x = (float)ai_rand_f(r) * sum;
    int k = 0;
    for (int i = 0; i < n; i++) {
        if (p[i] < 0.02f) continue;
        k = i;
        if ((x -= p[i]) < 0) break;
    }
    return k;
}

/* hard, choosing: 0 the pile with the shut one, 1 the other */
static int answer(const mind *b, const plan *p, int s, ai_rng *r)
{
    float seen = 0;
    for (int t = 0; t < FS_TYPES; t++) seen += b->odds[t] * p->cut[t][s];
    if (seen > 0.01f) return drawn(p->pick[s], 2, r);
    float d = 0;                                /* nobody good makes these piles: who would, with what box? */
    for (int t = 0; t < FS_TYPES; t++) {
        if (b->odds[t] <= 0) continue;
        float sum = 0, mine = 0;
        for (int k = 0; k < SPLITS; k++) {
            float e = expf((worth(b, t, k, 0) * p->pick[k][0] + worth(b, t, k, 1) * p->pick[k][1]) / 0.15f);
            sum += e;
            if (k == s) mine = e;
        }
        d += b->odds[t] * mine / sum * (worth(b, t, s, 1) - worth(b, t, s, 0));
    }
    return d < 0;                               /* (his worth is this one's loss) */
}

/* ---- easy and medium --------------------------------------------------------------------------------------------------- */
/* how seat q likes to get the treasures `mine` (a mask), in points; the shut one as what it may be */
static float liked(const mind *b, int q, int level, int mine)
{
    uint8_t all[FS_SIX];
    float sum = 0;
    memcpy(all, fs_six(&b->g, b->g.round), FS_SIX);
    int known = all[FS_SIX - 1] < FS_TYPES;
    if (level == AI_MEDIUM) {                   /* (learn()'s table, the shut one an average one) */
        for (int t = 0; t < FS_TYPES; t++) {
            float p = known ? (float)(all[FS_SIX - 1] == t) : b->odds[t];
            if (p > 0) sum += p * (q == b->who ? b->v[t][mine] : -b->v[t][FS_ALL & ~mine]);
        }
        return 9 * sum;
    }
    for (int t = 0; t < FS_TYPES; t++) {
        float p = known ? (float)(all[FS_SIX - 1] == t) : b->odds[t];
        if (p <= 0) continue;
        uint8_t h[2][FS_TYPES];
        memcpy(h, b->g.has, sizeof h);
        all[FS_SIX - 1] = (uint8_t)t;
        for (int i = 0; i < FS_SIX; i++)
            if (mine >> i & 1) h[q][all[i]]++;
        sum += p * (float)fs_score(h, q);
    }
    return sum;
}

/* a misjudgement, in points (medium's a little less in the long game, where easy's luck lasts) */
static float slip(const mind *b, int level, ai_rng *r)
{
    int most = level == AI_EASY ? 17 : b->g.rounds == FS_ROUNDS ? 16 : 18;
    return (float)most * (float)(ai_rand_f(r) + ai_rand_f(r) - 1);
}

/* the piles that leave this divider most whichever the other prefers, as he imagines it */
static int even(const mind *b, int level, ai_rng *r)
{
    int best = 7;
    float most = -1e9f;
    for (int s = 0; s < SPLITS; s++) {
        int a = s | SHUT, c = FS_ALL & ~a;
        float me = fminf(liked(b, b->who, level, a), liked(b, b->who, level, c));
        me += slip(b, level, r) * 0.7f;
        if (me > most) most = me, best = a;
    }
    return best;
}

static int think(int seat, int level, char *move, int cap)
{
    mind b;
    fs_view(fairshares_live(), seat, &b.g);     /* at entry: what the seat knows */
    if (cap < FS_SIX + 2 || fs_turn(&b.g) != seat || ai_cancelled()) return 0;
    ai_rng r;
    ai_seed(&r, ai_mix(ai_session_seed(), (uint64_t)fs_moves(&b.g)));
    b.who = fs_divider(&b.g);
    b.left = b.g.rounds - 1 - b.g.round;
    if (!learn(&b, level >= AI_HARD ? PLAYS : level == AI_MEDIUM ? GLANCES : 1, &r)) return 0;
    int cuts = !b.g.cut, m = 0;                 /* m: the treasures of the pile with the shut one, or the pile taken */
    int s = b.g.piles & SHUT ? b.g.piles & ~SHUT : FS_ALL & ~b.g.piles & ~SHUT;
    if (level >= AI_HARD) {
        plan p;
        if (!solve(&b, &p)) return 0;
        if (cuts) m = drawn(p.cut[fs_six(&b.g, b.g.round)[FS_SIX - 1]], SPLITS, &r) | SHUT;
        else m = answer(&b, &p, s, &r);
    } else if (cuts) m = even(&b, level, &r);
    else m = liked(&b, seat, level, s | SHUT) + slip(&b, level, &r) < liked(&b, seat, level, FS_ALL & ~(s | SHUT));
    *move++ = (char)('a' + seat);
    if (cuts) {
        if (ai_rand_n(&r, 2)) m = FS_ALL & ~m;
        for (int i = 0; i < FS_SIX; i++) *move++ = (char)('1' + (m >> i & 1));
    } else *move++ = (char)('1' + (m ? !(b.g.piles & SHUT) : !!(b.g.piles & SHUT)));
    *move = 0;
    return !ai_cancelled();
}

static const bot fairshares_bot = {.think = think, .play = fairshares_show};
REGISTER_BOT(fairshares, &fairshares_bot)
