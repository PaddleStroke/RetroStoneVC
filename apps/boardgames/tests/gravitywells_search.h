/*
 * Crooked Sky: what makes a sky worth playing, measured (tests/gravitywells_test.c checks every ready-made sky with it,
 * and --search finds new ones). Every probe there is, a degree and a twentieth of the power apart, is flown at a station;
 * those that hit, side by side, make a way round (a family). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef GRAVITYWELLS_SEARCH_H
#define GRAVITYWELLS_SEARCH_H

#include <stdlib.h>
#include <string.h>

#include "games/gravitywells.h"

#define GS_ANG 360
#define GS_POW 20

typedef struct {
    int hits;                                   /* of GS_ANG * GS_POW probes */
    int ways, wide;                             /* ways round of 3 probes or more; the widest: its probes */
    int degrees;                                /* the longest run of hits at one power, degrees */
    int straight;                               /* hits when aimed within 5 degrees of the other station */
    int left, right;                            /* hits aimed to the left and to the right of it */
    int own;                                    /* probes that come back on their own station */
} gs_sky;

static int gs_grow(uint8_t (*hit)[GS_POW], int a, int p)
{
    if (p < 0 || p >= GS_POW) return 0;
    a = (a + GS_ANG) % GS_ANG;
    if (hit[a][p] != 1) return 0;
    hit[a][p] = 2;
    int n = 1;
    for (int da = -1; da <= 1; da++)
        for (int dp = -1; dp <= 1; dp++) n += gs_grow(hit, a + da, p + dp);
    return n;
}

/* a probe's angle at the other station, tenths of a degree (the tests' own arithmetic: found by trying) */
static int gs_towards(const gw_sky *s, int who)
{
    int64_t best = -(INT64_C(1) << 60);
    int at = 0, dx = s->st[!who][0] - s->st[who][0], dy = s->st[!who][1] - s->st[who][1];
    for (int a = 0; a < 3600; a++) {
        int c, n;
        gw_trig(a, &c, &n);
        int64_t v = (int64_t)c * dx + (int64_t)n * dy;
        if (v > best) { best = v; at = a; }
    }
    return at;
}

static gs_sky gs_measure(const gw_sky *s, int who, int halo)
{
    static uint8_t hit[GS_ANG][GS_POW];
    gs_sky r = {0};
    int to = gs_towards(s, who);
    for (int a = 0; a < GS_ANG; a++)
        for (int p = 0; p < GS_POW; p++) {
            gw_flight f;
            gw_fly(s, who, a * 10, (p + 1) * GW_POW / GS_POW, halo, &f, NULL, 0);
            hit[a][p] = f.end == GW_HIT && f.what != who;
            r.hits += hit[a][p];
            if ((a * 10 - to + 3600) % 3600 < 1800) r.right += hit[a][p];
            else r.left += hit[a][p];
            r.own += f.end == GW_HIT && f.what == who;
            int off = abs(a * 10 - to);
            if (off > 1800) off = 3600 - off;
            r.straight += hit[a][p] && off <= 50;
        }
    for (int p = 0; p < GS_POW; p++)
        for (int a = 0, run = 0; a < 2 * GS_ANG; a++) {
            run = hit[a % GS_ANG][p] ? run + 1 : 0;
            if (run > r.degrees) r.degrees = run;
        }
    for (int a = 0; a < GS_ANG; a++)
        for (int p = 0; p < GS_POW; p++) {
            int n = gs_grow(hit, a, p);
            r.ways += n >= 3;
            if (n > r.wide) r.wide = n;
        }
    return r;
}

/* several ways round, on both sides, none of them easy, none of them the only one worth trying */
static int gs_good(const gs_sky *m)
{
    return m->ways >= 4 && !m->straight && m->degrees <= 6 && m->hits >= 45 && m->hits <= 190 &&
           m->wide * 100 <= 55 * m->hits && m->left * 5 >= m->hits && m->right * 5 >= m->hits;
}

#endif
