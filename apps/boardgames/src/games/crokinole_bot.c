/*
 * Crokinole's bot (bots.h): it tries shots and keeps the best. The shots: at each disc of the other side it can see
 * from its quarter, full or thin, from soft to hard; at the hole, when it is in sight or the board is open; some at
 * random. Each is run by the rules' own physics (cuetable.h) and weighed: the points of both sides, how many of them
 * the other side can still reach, the open board it would leave. The chosen one is played with the level's own hand (its
 * noise). Hard looks at 25 shots and runs the best few again with its hand, looking at the other side's best answers
 * too; medium takes the best of three likely ones; easy of four, chosen with less care, and has an unsteady hand.
 * Runs on the worker thread: a copy of the position, nothing else (no SDL).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/crokinole.h"

typedef struct { int pos, ang, pow; float prior; } kshot;   /* prior: how promising it looks */

static const float HAND_DEG[AI_LEVELS] = {3.1f, 1.85f, 1.1f}, HAND_POW[AI_LEVELS] = {0.18f, 0.12f, 0.07f};

static float gauss(ai_rng *r)
{
    float u = (float)ai_rand_f(r) + 1e-6f, v = (float)ai_rand_f(r);
    return sqrtf(-2 * logf(u)) * cosf(2 * CUE_PI * v);
}

/* the shot as a hand of that level plays it */
static kshot shaky(kshot s, int level, ai_rng *r)
{
    s.ang = ((s.ang + (int)lroundf(gauss(r) * HAND_DEG[level] * 100)) % 36000 + 36000) % 36000;
    s.pow = (int)lroundf((float)s.pow * (1 + gauss(r) * HAND_POW[level]));
    s.pow = s.pow < 1 ? 1 : s.pow > 1000 ? 1000 : s.pow;
    return s;
}

/* 1: from (x0, y0) a disc rolls to (x1, y1) with nothing in its way (but disc i) */
static int sees(const crk_pos *p, float x0, float y0, float x1, float y1, int i)
{
    float dx = x1 - x0, dy = y1 - y0, l = hypotf(dx, dy), dist;
    if (l < 1e-3f) return 1;
    int hit = crk_ray(&p->w, x0, y0, dx / l, dy / l, &dist);
    return dist >= l - 0.05f || (i > 0 && hit == i);
}

/* how much of disc i the seat to shoot can reach (0..1): from five places, straight at it */
static float reach(const crk_pos *p, int i)
{
    int n = 0;
    const cue_ball *b = &p->w.b[i];
    for (int k = -2; k <= 2; k++) {
        float x, y;
        crk_spot(p, p->turn, k * 450, &x, &y);
        n += sees(p, x, y, b->x, b->y, i);
    }
    return (float)n / 5;
}

/* the position after a shot, for a side: points, those in danger counted less, the board left open */
static float weigh(const crk_pos *q, const crk_pos *end, int team)
{
    if (end->shot) {                            /* the round is over: its points as they are, then the game */
        float v = (float)(crk_points(end, team) - crk_points(end, !team));
        if (q->status == CRK_PLAY) return v;
        return v + (q->status == CRK_DRAW ? 0 : (q->status == CRK_WIN0) == (team == 0) ? 300 : -300);
    }
    float v = 0;
    int next = crk_team(q, q->turn);
    float late = fminf(1, 0.35f + 0.09f * (float)(2 * q->discs - q->shot));   /* the more shots to come, the less sure */
    for (int i = 1; i < q->w.n; i++) {
        const cue_ball *b = &q->w.b[i];
        float w = (float)crk_worth(b);
        if (w <= 0) continue;
        if (b->down == CRK_ON) w = w * (1 - 0.3f * late) + 1.5f;
        if (b->down == CRK_ON && q->team[i] != next) w *= 1 - 0.5f * reach(q, i);
        v += q->team[i] == team ? w : -w;
    }
    if (!crk_on(q, !next)) v += next == team ? 9 : -9;   /* an open board: a free try at the hole */
    return v;
}

static float run(const crk_pos *p, const kshot *s, int team, crk_pos *q)
{
    crk_pos end;
    end.shot = 0;
    *q = *p;
    if (!crk_shot(q, s->pos, s->ang, s->pow, NULL, &end)) return -1e7f;
    return weigh(q, &end, team);
}

#define CAP 900
typedef struct { kshot *s; int n, cap; } klist;

static void add(klist *c, int pos, float dx, float dy, int pow, float prior)
{
    if (c->n >= c->cap || pow < 1) return;
    c->s[c->n++] = (kshot){pos, cue_angle(dx, dy), pow > 1000 ? 1000 : pow, prior};
}

/* the shots worth a try from `places` places of the quarter */
static void list(const crk_pos *p, klist *c, int places, int fine, ai_rng *r)
{
    int seat = p->turn, team = crk_team(p, seat), open = !crk_on(p, !team);
    for (int a = 0; a < places; a++) {
        int want = places > 1 ? -1000 + 2000 * a / (places - 1) : 0;
        if (a != places / 2) want += ai_rand_n(r, 161) - 80;
        int pos = crk_free_pos(p, seat, want);
        float x, y;
        crk_spot(p, seat, pos, &x, &y);
        float mx = CRK_MID - x, my = CRK_MID - y, ml = hypotf(mx, my);
        int see = sees(p, x, y, CRK_MID, CRK_MID, 0);
        if (open) {                             /* the hole, straight: firm enough to drop in, or to stay near it */
            for (int k = 0; k < 3; k++) add(c, pos, mx / ml, my / ml, crk_power_for(41.5f + 2 * (float)k), see ? 3 : 0.4f);
            if (!see) add(c, pos, mx / ml, my / ml, 620, 0.6f);
        }
        for (int i = 1; i < p->w.n; i++) {
            const cue_ball *b = &p->w.b[i];
            if (b->down != CRK_ON || (open ? see : p->team[i] == team)) continue;
            float dx = b->x - x, dy = b->y - y, l = hypotf(dx, dy);
            if (l < 2 * CRK_R) continue;
            dx /= l;
            dy /= l;
            for (int k = -fine; k <= fine; k++) {   /* its middle, then thinner on either side */
                float off = (float)k / ((float)fine + 0.35f) * 2 * CRK_R, sn = off / l, cs = sqrtf(1 - sn * sn), dist;
                float ux = dx * cs - dy * sn, uy = dy * cs + dx * sn;
                if (crk_ray(&p->w, x, y, ux, uy, &dist) != i) continue;
                int least = crk_power_for(dist + 4);
                static const float MORE[4] = {0.12f, 0.3f, 0.55f, 0.95f};
                for (int m = 0; m < 4; m++)
                    add(c, pos, ux, uy, least + (int)(MORE[m] * (float)(1000 - least)),
                        2 - fabsf(off) * 0.12f - (m == 3 ? 0.3f : 0) + (float)crk_worth(b) * 0.03f);
            }
        }
    }
    int rnd = c->cap / 20 + 4;                  /* off a peg, off one's own: found by luck */
    for (int k = 0; k < rnd; k++) {
        int pos = crk_free_pos(p, seat, ai_rand_n(r, 2001) - 1000);
        float x, y, a = 2 * CUE_PI * (float)ai_rand_f(r), d = 22 * sqrtf((float)ai_rand_f(r));
        crk_spot(p, seat, pos, &x, &y);
        float dx = CRK_MID + d * cosf(a) - x, dy = CRK_MID + d * sinf(a) - y, l = hypotf(dx, dy);
        add(c, pos, dx / l, dy / l, 380 + ai_rand_n(r, 600), 0.2f);
    }
}

/* the most promising first, chance among equals */
static void sort(kshot *s, int n, ai_rng *r)
{
    for (int i = 0; i < n; i++) s[i].prior += 0.8f * (float)ai_rand_f(r);
    for (int i = 1; i < n; i++) {
        kshot t = s[i];
        int j = i;
        while (j > 0 && s[j - 1].prior < t.prior) { s[j] = s[j - 1]; j--; }
        s[j] = t;
    }
}

/* the best the other side does next (of a few likely shots, played truly), as this side's loss */
static float answer(const crk_pos *q, int team, int tries, ai_rng *r)
{
    kshot s[160];
    klist c = {s, 0, 160};
    float best = -1e9f;
    if (q->status != CRK_PLAY || !q->shot) return 0;
    list(q, &c, 3, 1, r);
    sort(s, c.n, r);
    crk_pos z;
    for (int i = 0; i < c.n && i < tries; i++) {
        float v = -run(q, &s[i], team, &z);
        if (v > best) best = v;
    }
    return best > -1e8f ? -best : 0;
}

int crk_choose(const crk_pos *p, int level, uint64_t seed, char *move, int cap)
{
    if (p->status != CRK_PLAY) return 0;
    level = level < AI_EASY ? AI_EASY : level > AI_HARD ? AI_HARD : level;
    ai_rng r;
    ai_seed(&r, ai_mix(seed, (uint64_t)(p->round * 64 + p->shot)));
    static const int TRIES[AI_LEVELS] = {4, 3, 25}, PLACES[AI_LEVELS] = {3, 5, 9};
    double t0 = ai_now_ms(), limit = ai_level_budget(level).ms * 0.4;
    kshot s[CAP];
    klist c = {s, 0, CAP};
    int team = crk_team(p, p->turn);
    list(p, &c, PLACES[level], level == AI_EASY ? 0 : level == AI_MEDIUM ? 1 : 2, &r);
    if (!c.n) return 0;
    sort(s, c.n, &r);
    int n = c.n < TRIES[level] ? c.n : TRIES[level];
    enum { KEEP = 3 };
    int top[KEEP] = {0}, keep = level == AI_HARD ? KEEP : 1;
    float topv[KEEP];
    crk_pos q;
    for (int k = 0; k < KEEP; k++) topv[k] = -1e9f;
    for (int i = 0; i < n; i++) {
        if (ai_cancelled()) return 0;
        if (i > 4 && ai_now_ms() - t0 > limit) break;
        float v = run(p, &s[i], team, &q);
        for (int k = 0; k < keep; k++)
            if (v > topv[k]) {
                for (int j = keep - 1; j > k; j--) { topv[j] = topv[j - 1]; top[j] = top[j - 1]; }
                topv[k] = v;
                top[k] = i;
                break;
            }
    }
    int pick = top[0];
    if (level == AI_HARD) {                     /* the best few as its own hand plays them: the shot that holds */
        float best = -1e9f;
        for (int k = 0; k < keep && topv[k] > -1e8f; k++) {
            float sum = 0;
            int m = 0;
            for (int t = 0; t < 7; t++) {
                if (ai_cancelled()) return 0;
                if (ai_now_ms() - t0 > 2 * limit) break;
                kshot h = shaky(s[top[k]], level, &r);
                float v = run(p, &h, team, &q);
                v = 0.5f * v + 0.5f * (q.shot ? answer(&q, team, 8, &r) : v);
                sum += v;
                m++;
            }
            if (!m) break;
            if (sum / (float)m > best) { best = sum / (float)m; pick = top[k]; }
        }
    }
    kshot x = shaky(s[pick], level, &r);
    snprintf(move, (size_t)cap, "%d:%d:%d", x.pos, x.ang, x.pow);
    return 1;
}

static int think(int seat, int level, char *move, int cap)
{
    crk_pos p = *crk_now(crokinole_live());     /* the copy, at entry: nothing else is read */
    if (p.status != CRK_PLAY || p.turn != seat) return 0;
    if (!crk_choose(&p, level, ai_session_seed(), move, cap) || ai_cancelled()) return 0;
    return 1;
}

static const bot crokinole_bot = {.think = think, .play = crokinole_show};
REGISTER_BOT(crokinole, &crokinole_bot)
