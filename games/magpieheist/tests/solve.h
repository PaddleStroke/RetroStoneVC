/*
 * Magpie Heist: the solver of the rooms (tests/test_rooms.c). The watchers go by the clock, so the light of every moment is
 * known beforehand: a search through the room in time, a hop (8 frames) a step, finds the soonest way to have everything
 * and be out of the window, on foot, with never a frame in the light, not even MARGIN frames early or late.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
 */
#ifndef SOLVE_H
#define SOLVE_H
#include "game.h"
#include <stdlib.h>
#include <string.h>

#define MARGIN  5               /* frames: a player's thumb is not a clock */
#define STEPS   150             /* hops looked ahead: 20 s */
typedef struct solution { int hops, waits; char way[STEPS + 1]; } solution;      /* way: . u r d l, a hop's time each */

/* the light over every cell's centre and half way to its right and lower neighbours, frame by frame */
typedef struct lights { uint8_t *at; int frames; } lights;
enum { AT_CELL, AT_RIGHT, AT_DOWN, AT_N };

static void lights_make(lights *l, const grid *g, int rate)
{
    static litmap m[2];
    l->frames = (STEPS + 2) * HOP_T;
    l->at = calloc((size_t)l->frames * CELLS, 1);
    for (int f = 0; f < l->frames; f++) {
        light_clear(m[0]), light_clear(m[1]);
        for (int i = 0; i < g->watchers; i++) {
            int x, y, a;
            if (route_at(g, i, (ENTER_T + f + 1) * rate >> 8, &x, &y, &a)) light_watcher(g, m, g->kind[i], x, y, a);
        }
        light_holes(g, m);
        for (int c = 0; c < CELLS; c++) {       /* 5 bits: the centre, then 4, 8, 12 px to the right (1, 2, 3) and down (4, 5, 6) */
            int x = c % GW * CELL + CELL / 2, y = c / GW * CELL + CELL / 2, b = 0;
            for (int k = 0; k < 7; k++) {
                int px = x + (k > 0 && k < 4 ? k * 4 : 0), py = y + (k > 3 ? (k - 3) * 4 : 0);
                b |= (light_at(m[0], px, py) | light_at(m[1], px, py)) << k;
            }
            l->at[f * CELLS + c] = (uint8_t)b;
        }
    }
}

/* may the bird go from a to b (or stay) in hop number s? */
static int dark(const lights *l, int a, int b, int s)
{
    int c = a < b ? a : b, side = b - a == 1 || a - b == 1;
    for (int k = 0; k <= 4; k++) {              /* 0, 4, 8, 12, 16 px of the way */
        int q = a <= b ? k : 4 - k, bit = q == 0 || q == 4 ? 0 : side ? q : 3 + q, cell = q == 4 && a != b ? (a < b ? b : a) : c;
        if (a == b) cell = a, bit = 0;
        int from = s * HOP_T + k * HOP_T / 4 - MARGIN, to = s * HOP_T + k * HOP_T / 4 + MARGIN;
        for (int f = from < 0 ? 0 : from; f <= to && f < l->frames; f++) if (l->at[f * CELLS + cell] >> bit & 1) return 0;
    }
    return 1;
}

/* the soonest way: want = the loot it must have (bits); 0: there is none in time */
static int solve(const grid *g, const lights *l, int want, int start, solution *out)
{
    int masks = 1 << g->loots;
    size_t n = (size_t)CELLS * (size_t)masks;
    uint8_t *from = calloc(n * (STEPS + 1), 1);         /* the direction that led here + 1, 0: not reached */
    int found = 0;
    from[(size_t)start] = 1;
    for (int s = 0; s < STEPS && !found; s++) {
        uint8_t *now = from + n * (size_t)s, *next = now + n;
        uint8_t may[CELLS][5];
        int need[CELLS];
        for (int c = 0; c < CELLS; c++) need[c] = -1;
        for (size_t i = 0; i < n && !found; i++) {
            if (!now[i]) continue;
            int c = (int)(i % CELLS), m = (int)(i / CELLS);
            if (need[c] < 0) {
                need[c] = 1;
                for (int d = 0; d <= D_LEFT; d++) {
                    int to = d ? dir_step(c, d) : c;
                    may[c][d] = (uint8_t)(to >= 0 && !g->solid[to] && !g->creak[to] && dark(l, c, to, s));
                }
            }
            for (int d = 0; d <= D_LEFT; d++) {
                if (!may[c][d]) continue;
                int to = d ? dir_step(c, d) : c, k = m;
                for (int j = 0; j < g->loots; j++) if (g->loot[j] == to) k |= 1 << j;
                if (to == g->exit && (k & 1) && (k & want) != want) continue;   /* (it would be out) */
                size_t t = (size_t)k * CELLS + (size_t)to;
                if (!next[t]) next[t] = (uint8_t)(d + 1);
                if (to == g->exit && (k & want) == want && (k & 1)) {   /* out: walk the way back */
                    out->hops = s + 1, out->waits = 0;
                    out->way[s + 1] = 0;
                    int cc = to, mm = k;
                    for (int q = s + 1; q > 0; q--) {
                        int dd = from[n * (size_t)q + (size_t)mm * CELLS + (size_t)cc] - 1, pc = cc;
                        out->way[q - 1] = ".urdl"[dd];
                        out->waits += !dd;
                        if (dd) pc = dir_step(cc, dd > 2 ? dd - 2 : dd + 2);
                        /* the mask before: with or without what lies on cc */
                        int bit = 0;
                        for (int j = 0; j < g->loots; j++) if (g->loot[j] == cc) bit = 1 << j;
                        if (bit && dd && from[n * (size_t)(q - 1) + (size_t)(mm & ~bit) * CELLS + (size_t)pc]) mm &= ~bit;
                        cc = pc;
                    }
                    found = 1;
                    break;
                }
            }
        }
    }
    free(from);
    return found;
}
#endif
