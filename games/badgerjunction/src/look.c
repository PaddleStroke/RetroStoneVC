/*
 * Badger Junction: what the picture foretells (DESIGN.md "Rules": no rule is hidden). Two questions about the yard as it is, asked by
 * draw.c, answered from the rules alone and without a memory: where will two trains touch if nobody does anything, and which switch
 * would a kind hand point at. Nothing here changes the run; tests/test_look.c.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
 */
#include "game.h"
#include <string.h>

/* two trains with their tracks known to the end: the frames until they touch as play.c's touch() has it, 0: they do not */
static int pair(const bj_train *a, const bj_train *b, int ahead, int *u, int *v)
{
    int la = bj_length(a) + KILL_U, lb = bj_length(b) + KILL_U, d0 = (int)((a->nose - b->nose) >> 8), d1 = d0 + (int)((a->v - b->v) * ahead >> 8);
    if ((d0 > la && d1 > la) || (d0 < -lb && d1 < -lb)) return 0;       /* one stays behind the other */
    bj_train p = *a, q = *b;
    for (int t = 1; t <= ahead; t++) {
        p.nose = a->nose + a->v * t, q.nose = b->nose + b->v * t;
        if ((q.nose >> 8) - bj_length(&q) > SHED || (p.nose >> 8) - bj_length(&p) > SHED) return 0;
        for (int i = 0; i < p.cars; i++) {
            int ua = bj_car_u(&p, i);
            if (ua < MOUTH - 8 || ua > SHED) continue;
            for (int k = 0; k < q.cars; k++) {
                int ub = bj_car_u(&q, k), du = ua - ub;
                if (ub < MOUTH - 8 || ub > SHED || du >= KILL_U || du <= -KILL_U) continue;
                int va = bj_track_v(&p, ua), vb = bj_track_v(&q, ub);
                if (va - vb >= KILL_V || va - vb <= -KILL_V) continue;
                *u = (ua + ub) / 2, *v = (va + vb) / 2;
                return t;
            }
        }
    }
    return 0;
}

/* the frames until two trains touch if nobody throws a switch, and where; 0: not within `ahead` frames */
int bj_meet(const bj_world *w, int ahead, int *u, int *v)
{
    bj_train t[TRAINS];
    int first = 0;
    for (int i = 0; i < TRAINS; i++) {
        t[i] = w->tr[i];
        if (t[i].st == TR_NONE) continue;
        bj_out(w, &w->tr[i], t[i].lane);
        t[i].at = COLS;
    }
    for (int i = 0; i < TRAINS; i++)
        for (int k = i + 1; k < TRAINS; k++) {
            int pu, pv, n;
            if (t[i].st == TR_NONE || t[k].st == TR_NONE) continue;
            n = pair(&t[i], &t[k], first ? first : ahead, &pu, &pv);
            if (n && (!first || n < first)) first = n, *u = pu, *v = pv;
        }
    return first;
}

/* the switch that brings the foremost train on a wrong way home, with the fewest throws and no other train led astray; -1: none
 * is needed, or it is locked for now. *train: that train */
int bj_help(const bj_world *w, int *train)
{
    bj_world x = *w;
    uint8_t l[COLS + 1];
    int f = -1, best = 0, count = SWITCHES + 1;
    for (int i = 0; i < TRAINS; i++)
        if (w->tr[i].st == TR_ON && bj_out(w, &w->tr[i], l) != w->tr[i].to && (f < 0 || w->tr[i].nose > w->tr[f].nose)) f = i;
    *train = f;
    if (f < 0) return -1;
    for (int m = 1; m < 1 << SWITCHES; m++) {
        int n = 0, ok;
        for (int s = 0; s < SWITCHES; s++) n += m >> s & 1, x.sw[s] = (uint8_t)(w->sw[s] ^ (m >> s & 1));
        ok = n < count && bj_out(&x, &w->tr[f], l) == w->tr[f].to;
        for (int i = 0; ok && i < TRAINS; i++)
            if (w->tr[i].st == TR_ON && bj_out(w, &w->tr[i], l) == w->tr[i].to) ok = bj_out(&x, &w->tr[i], l) == w->tr[i].to;
        if (ok) best = m, count = n;
    }
    for (int s = 0; s < SWITCHES; s++) if ((best >> s & 1) && !w->lock[s]) return s;
    return -1;
}
