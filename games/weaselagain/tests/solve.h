/*
 * Weasel, Again: the solver of the rooms (tests/test_rooms.c). N past selves replayed blind are the same thing as N
 * weasels moving at once, so a room's best is a breadth-first search over what N weasels can do together, a beat at a
 * time, through the game's own rules (play.c sim_beat): the first beat at which every sandwich is taken, or the proof
 * that N weasels cannot do it before the loop ends.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/weaselagain/LICENSE.
 */
#ifndef SOLVE_H
#define SOLVE_H
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct node { uint64_t key; uint32_t parent; uint16_t moves; } node;      /* moves: 3 bits a weasel, by sorted place */
typedef struct solution { int beats; char way[SELVES][BEATS_MAX + 1]; uint32_t states; } solution;

static uint8_t biscuit[12];
static int biscuits;

/* a sim as 64 bits: the weasels' cells sorted (they are all alike), the bell, the sandwiches, the biscuits, the dog.
 * order[place] = the weasel there */
static uint64_t pack(const sim *s, int order[SELVES])
{
    uint64_t k = 0;
    for (int i = 0; i < s->n; i++) order[i] = i;
    for (int i = 1; i < s->n; i++)
        for (int j = i; j > 0; j--) {
            int a = order[j - 1], b = order[j], pa = s->pos[a] * 2 + (s->dog_has == a), pb = s->pos[b] * 2 + (s->dog_has == b);
            if (pa <= pb) break;
            order[j - 1] = b, order[j] = a;
        }
    for (int i = 0; i < s->n; i++) k = k << 8 | s->pos[order[i]];
    k = k << 5 | (s->bell & 31);
    k = k << 3 | s->got;
    int held = 0;
    for (int i = 0; i < s->n; i++) if (s->dog_has == order[i]) held = i + 1;
    k = k << 3 | (uint64_t)held;
    for (int i = 0; i < biscuits; i++) k = k << 1 | (uint64_t)sim_broken(s, biscuit[i]);
    return k;
}

static void unpack(const grid *g, uint64_t k, int n, sim *s)
{
    sim_start(g, s, n);
    for (int i = biscuits - 1; i >= 0; i--, k >>= 1)
        if (k & 1) s->broken[biscuit[i] >> 3] |= (uint8_t)(1 << (biscuit[i] & 7));
    int held = k & 7; k >>= 3;
    s->got = k & 7; k >>= 3;
    s->bell = k & 31; k >>= 5;
    for (int i = n - 1; i >= 0; i--, k >>= 8) s->pos[i] = k & 255;
    if (held) { s->dog_has = (uint8_t)(held - 1); s->dog = s->pos[held - 1]; }
}

/* 1: solved in out->beats beats (at most `limit`) by n weasels; 0: proved impossible; -1: more than max states */
static int solve(const grid *g, int n, int limit, uint32_t max, solution *out)
{
    uint32_t cap = 1;
    while (cap < max * 2) cap <<= 1;
    uint32_t *hash = calloc(cap, 4);
    node *q = malloc((size_t)max * sizeof *q);
    int res = 0, ord[SELVES], beat = 0;
    uint32_t head = 0, tail = 0, layer = 1, found = 0;
    sim s0, s, t;
    biscuits = 0;
    for (int i = 0; i < CELLS; i++) if (g->cell[i] == '~' && biscuits < 12) biscuit[biscuits++] = (uint8_t)i;
    sim_start(g, &s0, n);
    q[tail++] = (node){pack(&s0, ord), 0, 0};
    int combos = 1;
    for (int i = 0; i < n; i++) combos *= 5;
    while (head < tail && beat < limit && !res) {
        for (; head < layer && !res; head++) {
            unpack(g, q[head].key, n, &s);
            for (int c = 0; c < combos; c++) {
                uint8_t o[SELVES] = {0};
                int v = c, skip = 0;
                uint16_t mv = 0;
                for (int i = 0; i < n; i++, v /= 5) { o[i] = (uint8_t)(v % 5); mv |= (uint16_t)(o[i] << (3 * i)); }
                t = s;
                sim_beat(g, &t, o);
                for (int i = 0; i < n; i++) skip |= o[i] && t.pos[i] == s.pos[i];     /* a bump is a rest */
                if (skip) continue;
                uint64_t k = pack(&t, ord);
                uint32_t h = (uint32_t)((k * 0x9E3779B97F4A7C15ull) >> 32) & (cap - 1);
                while (hash[h] && q[hash[h] - 1].key != k) h = (h + 1) & (cap - 1);
                if (hash[h]) continue;
                if (tail >= max) { res = -1; break; }
                q[tail] = (node){k, head, mv};
                hash[h] = ++tail;
                if (sim_won(g, &t)) { res = 1; found = tail - 1; break; }
            }
        }
        beat++;
        layer = tail;
    }
    out->states = tail;
    out->beats = beat;
    if (res == 1) {
        static uint16_t mv[BEATS_MAX + 1];
        uint32_t at = found;
        for (int b = beat - 1; b >= 0; b--) { mv[b] = q[at].moves; at = q[at].parent; }
        int who[SELVES], w2[SELVES];                            /* the weasel at each sorted place */
        for (int i = 0; i < n; i++) who[i] = i;
        unpack(g, q[0].key, n, &s);
        for (int b = 0; b < beat; b++) {
            uint8_t o[SELVES] = {0};
            for (int i = 0; i < n; i++) { o[i] = (mv[b] >> (3 * i)) & 7; out->way[who[i]][b] = ".URDL"[o[i]]; }
            sim_beat(g, &s, o);
            uint64_t k = pack(&s, ord);
            for (int i = 0; i < n; i++) w2[i] = who[ord[i]];
            memcpy(who, w2, sizeof who);
            unpack(g, k, n, &s);
        }
        for (int i = 0; i < n; i++) out->way[i][beat] = 0;
    }
    free(hash);
    free(q);
    return res;
}
#endif
