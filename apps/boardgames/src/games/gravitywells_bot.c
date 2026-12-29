/*
 * Crooked Sky's bot (bots.h). It flies every probe there is (a degree and a twentieth of the power apart; the lower
 * levels some of them) by the rules' own flight, and so knows all the ways round; what it lacks is a steady hand. Its
 * levels are how far from its aim it shoots, and how fast that shrinks: like a person it begins a sky wide of the mark
 * and corrects, shot after shot, and it stays with a way it has begun. A steadier hand goes for narrower ways.
 * The moon: hard tries it along the ways the other one may take, those near their last probe first, and keeps its own
 * ways open; medium stands it in the way of the likeliest; easy puts it somewhere along their last trail, or anywhere.
 * Runs on the worker thread: a copy of the position, nothing else (no SDL).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/gravitywells.h"

#define ANG 360
#define POW 20
#define FAN 110                                 /* no probe is tried further than that from the straight way, degrees */
typedef struct { uint8_t hit[ANG][POW]; } ways; /* 1 hits the other station, 2 its own */

/* how far off a level aims: degrees at a sky's first shot, how much of it is left after each shot, the least; the power
 * goes wrong with it (a part of the whole for each degree) */
static const float OFF[AI_LEVELS] = {17, 9.5f, 4.5f}, LEARN[AI_LEVELS] = {0.9f, 0.82f, 0.7f},
                   STEADY[AI_LEVELS] = {9, 4, 1.1f};
#define POW_OFF 0.011f
/* how closely a level looks at the sky: a flight every so many degrees, and at each every so many powers, in turns (a
 * hand that goes wrong by 4 degrees or 9 does not miss the narrowest ways; a phone has a third or less of the work) */
static const struct { int ang, pow; } LOOK[AI_LEVELS] = {{3, 2}, {2, 2}, {1, 1}};

static float gauss(ai_rng *r)
{
    float u = (float)ai_rand_f(r) + 1e-6f, v = (float)ai_rand_f(r);
    return sqrtf(-2 * logf(u)) * cosf(6.2831853f * v);
}

static int power_of(int k) { return (k + 1) * GW_POW / POW; }

static uint8_t probe(const gw_sky *s, int who, int a, int k, int halo)   /* ways' */
{
    gw_flight f;
    gw_fly(s, who, a * 10, power_of(k), halo, &f, NULL, 0);
    return f.end != GW_HIT ? 0 : f.what != who ? 1 : 2;
}

/* every so many degrees and powers (LOOK); then, where powers were left out, the ways found are flown whole, from each
 * hit to its neighbours. 0: cancelled */
static int scan(const gw_sky *s, int who, int halo, int da, int dk, ways *w)
{
    enum { WIDE = 2 * FAN + 1 };
    int dx = s->st[!who][0] - s->st[who][0], dy = s->st[!who][1] - s->st[who][1], n = 0;
    int from = (int)lroundf(atan2f((float)dy, (float)dx) * 57.29578f) - FAN + 2 * ANG;
    uint8_t flown[WIDE][POW] = {{0}};
    int16_t hits[WIDE * POW];                   /* those whose neighbours are still to fly */
    memset(w, 0, sizeof *w);
    for (int i = 0; i < WIDE; i += da) {
        if (ai_cancelled()) return 0;
        for (int k = i / da % dk; k < POW; k += dk) {
            flown[i][k] = 1;
            if ((w->hit[(from + i) % ANG][k] = probe(s, who, (from + i) % ANG, k, halo)) && dk > 1)
                hits[n++] = (int16_t)(i * POW + k);
        }
    }
    while (n) {
        int at = hits[--n];
        if (ai_cancelled()) return 0;
        for (int d = 0; d < 9; d++) {
            int i = at / POW + d / 3 - 1, k = at % POW + d % 3 - 1;
            if (i < 0 || i >= WIDE || k < 0 || k >= POW || flown[i][k]) continue;
            flown[i][k] = 1;
            if ((w->hit[(from + i) % ANG][k] = probe(s, who, (from + i) % ANG, k, halo))) hits[n++] = (int16_t)(i * POW + k);
        }
    }
    return 1;
}

static int apart(int a, int b)                  /* between two angles, tenths: 0..1800 */
{
    int d = abs(a - b) % 3600;
    return d > 1800 ? 3600 - d : d;
}

/* how near an aim is to the last one of that player in this sky, 0..1 */
static float habit(const gw_pos *p, int who, int ang, int pow)
{
    if (!p->aim[who][1]) return 0;
    float a = (float)apart(ang, p->aim[who][0]) / 10, b = (float)(pow - p->aim[who][1]) / 10;
    return expf(-(a * a + b * b) / 200);
}

static int shots_before(const gw_pos *p)        /* of the player to move, in this sky */
{
    int n = 0;
    for (int i = p->ply - 2; i >= 0; i -= 2) n += i % GW_CYCLE != GW_CYCLE - 1;
    return n;
}

static int aim(const gw_pos *p, int level, ai_rng *r, gw_move *m)
{
    static const float KEEP[AI_LEVELS] = {0.5f, 0.6f, 0.4f};
    int who = p->turn;
    ways w;
    if (!scan(&p->sky, who, gw_halo(p), LOOK[level].ang, LOOK[level].pow, &w)) return 0;
    float off = fmaxf(STEADY[level], OFF[level] * powf(LEARN[level], (float)shots_before(p)));
    /* the aim that hits most often with that hand: the hits round it, the near ones more */
    int R = (int)(1.6f * off) + 1, Q = (int)(1.6f * off * POW_OFF * POW) + 1;
    if (R > 12) R = 12;
    float best = -1, sp = fmaxf(0.7f, off * POW_OFF * POW), sa = fmaxf(0.7f, off);
    int ba = (int)ai_rand_n(r, ANG), bk = POW / 2;
    for (int a = 0; a < ANG; a++)
        for (int k = 0; k < POW; k++) {
            if (w.hit[a][k] != 1) continue;
            float v = 0;
            for (int i = -R; i <= R; i++)
                for (int j = -Q; j <= Q; j++) {
                    if (k + j < 0 || k + j >= POW) continue;
                    int h = w.hit[(a + i + ANG) % ANG][k + j];
                    if (h) v += (h == 1 ? 1.0f : -1.0f) * expf(-0.5f * ((float)(i * i) / (sa * sa) + (float)(j * j) / (sp * sp)));
                }
            v *= 1 + KEEP[level] * habit(p, who, a * 10, power_of(k)) + 0.25f * (float)ai_rand_f(r);
            if (v > best) { best = v; ba = a; bk = k; }
        }
    int ang = ba * 10 + (int)lroundf(10 * off * gauss(r));
    int pow = power_of(bk) + (int)lroundf(GW_POW * POW_OFF * off * gauss(r));
    *m = (gw_move){0, (int16_t)((ang % 3600 + 3600) % 3600), (int16_t)(pow < 1 ? 1 : pow > GW_POW ? GW_POW : pow)};
    return 1;
}

typedef struct { int16_t ang, pow; float w; } way;

static int list(const gw_pos *p, int who, const ways *w, way *out, int cap)   /* a player's hits, the likelier heavier */
{
    int n = 0;
    for (int a = 0; a < ANG; a++)
        for (int k = 0; k < POW && n < cap; k++)
            if (w->hit[a][k] == 1)
                out[n++] = (way){(int16_t)(a * 10), (int16_t)power_of(k), 0.25f + 3 * habit(p, who, a * 10, power_of(k))};
    return n;
}

static float open_ways(const gw_sky *s, int who, int halo, const way *l, int n, float stop)   /* no further than stop */
{
    float sum = 0;
    for (int i = 0; i < n && sum < stop; i++) {
        gw_flight f;
        gw_fly(s, who, l[i].ang, l[i].pow, halo, &f, NULL, 0);
        if (f.end == GW_HIT && f.what != who) sum += l[i].w;
    }
    return sum;
}

#define MOON_MS 500                             /* a slow phone: the best place so far, after MOON_LEAST of them */
#define MOON_LEAST 8
static int moon(const gw_pos *p, int level, ai_rng *r, gw_move *m)
{
    enum { CAP = 160, COARSE = 2 };             /* COARSE: its own ways, looked at less closely (half the flights) */
    const double from = ai_now_ms();
    static const int TRIES[AI_LEVELS] = {1, 10, 60};
    int me = p->turn, foe = !me, halo = gw_halo(p) + GW_GROW, n = 0, k = 0;
    int16_t path[GW_STEPS + 1][2];
    way theirs[CAP], mine[CAP];
    *m = (gw_move){1, (int16_t)p->sky.moon[0], (int16_t)p->sky.moon[1]};
    gw_sky s = p->sky;
    if (level > AI_EASY) {
        ways w;
        if (!scan(&s, foe, halo, LOOK[level].ang, LOOK[level].pow, &w)) return 0;
        n = list(p, foe, &w, theirs, CAP);
        if (level == AI_HARD) {
            if (!scan(&s, me, halo, COARSE, 1, &w)) return 0;
            k = list(p, me, &w, mine, CAP);
        }
    }
    float total = 0, own = 0, best = 1e9f;
    for (int i = 0; i < n; i++) total += theirs[i].w;
    for (int i = 0; i < k; i++) own += 0.6f * COARSE * mine[i].w;
    for (int t = 0; t <= TRIES[level]; t++) {
        if (ai_cancelled()) return 0;
        if (t > MOON_LEAST && ai_now_ms() - from > MOON_MS) break;
        int x = p->sky.moon[0], y = p->sky.moon[1];
        if (t || level == AI_EASY) {            /* a place on a way of theirs (easy: on their last trail) */
            int ang = p->aim[foe][0], pow = p->aim[foe][1];
            if (n) {
                float at = (float)ai_rand_f(r) * total;
                int i = 0;
                while (i < n - 1 && (at -= theirs[i].w) > 0) i++;
                ang = theirs[i].ang;
                pow = theirs[i].pow;
            }
            if (!pow) continue;
            gw_flight f;
            gw_fly(&s, foe, ang, pow, halo, &f, path, GW_STEPS + 1);
            int ok = 0;
            for (int g = 0; g < 12 && !ok; g++) {
                int i = ai_rand_n(r, f.steps + 1), wild = level == AI_EASY ? 160 : 21;
                x = path[i][0] * 10 / 64 + ai_rand_n(r, wild) - wild / 2;
                y = path[i][1] * 10 / 64 + ai_rand_n(r, wild) - wild / 2;
                ok = gw_moon_ok(&s, x, y);
            }
            if (!ok) continue;
        }
        gw_sky q = s;
        q.moon[0] = x;
        q.moon[1] = y;
        /* (theirs left open: once so many that even all its own could not make up for them, no better place) */
        float v = open_ways(&q, foe, halo, theirs, n, best + own);
        if (v < best + own) v -= 0.6f * COARSE * open_ways(&q, me, halo, mine, k, 1e9f);
        if (level == AI_EASY || v < best) {
            best = v;
            m->a = (int16_t)x;
            m->b = (int16_t)y;
        }
    }
    return 1;
}

int gwb_choose(const gw_pos *p, int level, uint64_t seed, gw_move *m)
{
    ai_rng r;
    level = level <= AI_EASY ? AI_EASY : level >= AI_HARD ? AI_HARD : AI_MEDIUM;
    ai_seed(&r, ai_mix(seed, (uint64_t)(p->round * 64 + p->ply)));
    if (p->status != GW_PLAY) return 0;
    return gw_moon_turn(p) ? moon(p, level, &r, m) : aim(p, level, &r, m);
}

static int think(int seat, int level, char *move, int cap)
{
    gw_pos p = gravitywells_live()->p;          /* the copy, at entry: nothing else is read */
    gw_move m;
    if (p.turn != seat || !gwb_choose(&p, level, ai_session_seed(), &m) || ai_cancelled()) return 0;
    gw_name(m, move, cap);
    return 1;
}

static const bot gravitywells_bot = {.think = think, .play = gravitywells_show};
REGISTER_BOT(gravitywells, &gravitywells_bot)
