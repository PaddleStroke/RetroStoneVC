/*
 * Container Yard's bot (bots.h). It never reads the other player's orders: it keeps, for each order there is, how likely
 * the other one holds it, from what their turns have brought nearer (believe()). A position is worth its own orders,
 * by the crane moves each still needs, less what the other side can be expected to need. It looks at every turn of
 * two moves; hard then lets the other side answer the best of them, holding orders drawn by those odds. The levels:
 * easy thinks of its own orders only, with a loose hand; medium minds the other's, a little, loosely.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/containeryard.h"

#define TURNS 2400                              /* two moves in a row, at most (48 x 48) */
#define FAR 9                                   /* crane moves: too many to count, or never */
#define DEALS 6                                 /* the other's hands tried for an answer */
#define BEST 12                                 /* the turns answered */

typedef struct { uint8_t m[2]; double v; } turn;    /* m[1] 255: the turn was one move */
typedef struct {
    double odds[CY_ALL];                        /* the other holds it: they add up to 1 */
    double mind, noise;                         /* how much the other's orders weigh; the loose hand */
    int answer;
    ai_rng rng;
    turn list[TURNS], reply[TURNS];
} mind;

/* the container of this colour nearest the top of a stack: the crane moves to load it (those over it out of the way
 * first), *n then as it leaves the stacks; FAR: none */
static inline int dig(const cy_pos *p, uint8_t n[CY_STACKS], int want)
{
    int least = FAR, at = 0;
    for (int i = 0; i < CY_STACKS; i++)
        for (int j = n[i] - 1, d = 1; j >= 0 && d < least; j--, d++)
            if (p->box[i][j] == want) { least = d; at = i; }
    if (least < FAR) n[at] -= (uint8_t)least;
    return least;
}

/* the crane moves until this order is filled on this ship */
static int cost(const cy_pos *p, int s, int o)
{
    int k = cy_run(p, s, o), c = 0;
    uint8_t n[CY_STACKS];
    if (k >= CY_ROW) k = 0;                     /* (filled there already, by the one before) */
    if (CY_HOLD - p->load[s] < CY_ROW - k) return FAR;
    memcpy(n, p->n, sizeof n);
    for (; k < CY_ROW && c < FAR; k++) c += dig(p, n, cy_colour(o, k));
    return c < FAR ? c : FAR;
}

/* what that is worth, to the player who has just moved, to the one about to: two moves away is as good as filled */
static const double AFTER[FAR + 1] = {0, 62, 50, 40, 30, 22, 16, 11, 7, 0};
static const double BEFORE[FAR + 1] = {0, 100, 96, 58, 44, 30, 21, 14, 8, 0};

static double worth(const cy_pos *p, int o, const double *t)
{
    double a = 0, b = 0;
    for (int s = 0; s < CY_SHIPS; s++) {
        double v = t[cost(p, s, o)];
        if (v > a) { b = a; a = v; }
        else if (v > b) b = v;
    }
    return a + 0.15 * b;
}

/* what the other side's orders are worth to them, by the odds: worth() of every order, the digging shared */
static double expected(const cy_pos *p, const mind *w, const double *t)
{
    int n = cy_shift_of(p->variant)->colours, room = 0, tail[CY_SHIPS][2];
    double e = 0;
    uint8_t one[6], two[6][6];
    for (int s = 0; s < CY_SHIPS; s++) {        /* the ships' last containers; a run of two, of one, a fresh start */
        int l = p->load[s];
        tail[s][0] = l > 1 ? p->ship[s][l - 2] : -1;
        tail[s][1] = l > 0 ? p->ship[s][l - 1] : -1;
        room |= (CY_HOLD - l) << 4 * s;
    }
    for (int a = 0; a < n; a++) {
        uint8_t na[CY_STACKS];
        memcpy(na, p->n, sizeof na);
        one[a] = (uint8_t)dig(p, na, a);
        for (int b = 0; b < n; b++) {
            uint8_t nb[CY_STACKS];
            if (a == b) continue;
            memcpy(nb, na, sizeof nb);
            two[a][b] = (uint8_t)(one[a] < FAR ? one[a] + dig(p, nb, b) : FAR);
        }
    }
    for (int a = 0; a < n; a++) {
        uint8_t na[CY_STACKS];
        memcpy(na, p->n, sizeof na);
        dig(p, na, a);
        for (int b = 0; b < n; b++) {
            uint8_t nb[CY_STACKS];
            if (a == b) continue;
            memcpy(nb, na, sizeof nb);
            if (two[a][b] < FAR) dig(p, nb, b);
            for (int c = 0; c < n; c++) {
                double odds = w->odds[cy_order(a, b, c)], x = 0, y = 0;
                if (odds <= 2e-3 || a == c || b == c) continue;
                int three = -1;
                for (int s = 0; s < CY_SHIPS; s++) {
                    int r = room >> 4 * s & 15, m;
                    if (tail[s][0] == a && tail[s][1] == b) m = one[c];
                    else if (tail[s][1] == a) m = r >= 2 ? two[b][c] : FAR;
                    else if (r < CY_ROW) m = FAR;
                    else {
                        if (three < 0) {
                            uint8_t nc[CY_STACKS];
                            memcpy(nc, nb, sizeof nc);
                            three = two[a][b] < FAR ? two[a][b] + dig(p, nc, c) : FAR;
                        }
                        m = three;
                    }
                    double v = t[m < FAR ? m : FAR];
                    if (v > x) { y = x; x = v; }
                    else if (v > y) y = v;
                }
                e += odds * (x + 0.15 * y);
            }
        }
    }
    return e;
}

static double eval(const cy_pos *p, int me, const mind *w)
{
    int r = cy_result(p), wins = cy_shift_of(p->variant)->wins;
    if (r >= 0) return r == me ? 1e6 : r == 2 ? 0 : -1e6;
    const double *t = p->side == me ? BEFORE : AFTER;
    double a = 0, b = 18, mind_ = w ? w->mind : 0;
    int known = 0;
    for (int i = 0; i < CY_ORDERS; i++) {
        if (p->order[me][i] == CY_NONE) continue;   /* just filled: an average new one, the 18 */
        double v = worth(p, p->order[me][i], t);
        if (!known++) a = v;
        else if (v > a) { b = a; a = v; }
        else b = v;
    }
    double v = 110 * (p->won[me] - mind_ * p->won[!me]) + (p->won[me] == wins - 1 ? 1.6 : 1) * (a + 0.45 * b);
    if (mind_ > 0) {
        t = p->side == me ? AFTER : BEFORE;
        v -= mind_ * 1.4 * (p->won[!me] == wins - 1 ? 1.6 : 1) * expected(p, w, t);
    }
    return v;
}

/* two moves that touch nothing in common, neither the turn's only load, no ship sailing: their order does not matter */
static int apart(const cy_pos *p, int a, int b)
{
    int f = cy_from(a), t = cy_to(a), g = cy_from(b), u = cy_to(b);
    if (f == g || t == u || f == u || t == g) return 0;
    if ((t >= CY_SHIP && p->load[t - CY_SHIP] == CY_HOLD - 1) || (u >= CY_SHIP && p->load[u - CY_SHIP] == CY_HOLD - 1))
        return 0;
    return cy_can(p, b);
}

/* every turn from here, each worth what it leaves */
static int turns(const cy_pos *p, int me, const mind *w, turn *out)
{
    int a[CY_STACKS * 9], b[CY_STACKS * 9], n = 0, na = cy_moves(p, a);
    for (int i = 0; i < na; i++) {
        cy_pos q = *p;
        cy_make(&q, a[i], NULL);
        if (cy_result(&q) >= 0 || q.side != me) {
            out[n++] = (turn){{(uint8_t)a[i], 255}, eval(&q, me, w)};
            continue;
        }
        int nb = cy_moves(&q, b);
        for (int j = 0; j < nb && n < TURNS; j++) {
            if (b[j] < a[i] && apart(p, a[i], b[j])) continue;   /* the same two the other way round */
            cy_pos z = q;
            cy_make(&z, b[j], NULL);
            out[n++] = (turn){{(uint8_t)a[i], (uint8_t)b[j]}, eval(&z, me, w)};
        }
    }
    return n;
}

static void take(cy_pos *p, const turn *t)
{
    cy_make(p, t->m[0], NULL);
    if (t->m[1] != 255) cy_make(p, t->m[1], NULL);
}

static int better(const void *a, const void *b)
{
    const turn *x = a, *y = b;
    if (x->v != y->v) return x->v < y->v ? 1 : -1;
    return x->m[0] != y->m[0] ? x->m[0] - y->m[0] : x->m[1] - y->m[1];
}

static int drawn_by_odds(mind *w)
{
    double x = ai_rand_f(&w->rng);
    int last = 0;
    for (int o = 0; o < CY_ALL; o++) {
        if (w->odds[o] <= 0) continue;
        last = o;
        if ((x -= w->odds[o]) <= 0) break;
    }
    return last;
}

/* the best turns again, each after the other side's answer: their best for themselves, with orders they may hold */
static void answered(const cy_pos *p, int me, mind *w, int n)
{
    double sum[BEST] = {0};
    int done = 0;
    if (n > BEST) n = BEST;
    for (int k = 0; k < DEALS && !ai_cancelled(); k++, done++) {
        int o0 = drawn_by_odds(w), o1 = drawn_by_odds(w);
        for (int i = 0; i < n; i++) {
            cy_pos q = *p;
            take(&q, &w->list[i]);
            if (cy_result(&q) < 0) {
                uint8_t mine[CY_ORDERS];
                memcpy(mine, q.order[me], sizeof mine);
                memset(q.order[me], CY_NONE, sizeof mine);   /* they do not know them */
                q.order[!me][0] = (uint8_t)o0;
                q.order[!me][1] = (uint8_t)o1;
                int m = turns(&q, !me, NULL, w->reply), b = 0;
                for (int j = 1; j < m; j++)
                    if (w->reply[j].v > w->reply[b].v) b = j;
                memcpy(q.order[me], mine, sizeof mine);
                take(&q, &w->reply[b]);
            }
            sum[i] += eval(&q, me, w);
        }
    }
    if (!done) return;
    for (int i = 0; i < n; i++) w->list[i].v = 0.3 * w->list[i].v + 0.7 * sum[i] / done;
    qsort(w->list, (size_t)n, sizeof w->list[0], better);
}

static int nearest(const cy_pos *p, int o)
{
    int b = FAR;
    for (int s = 0; s < CY_SHIPS; s++) {
        int c = cost(p, s, o);
        if (c < b) b = c;
    }
    return b;
}

/* the odds from the game so far: an order that a turn of theirs brought nearer is likelier, one it left worse is not */
static void believe(mind *w, const cy_game *g, int me)
{
    const cy_pos *p = cy_now(g);
    int n = cy_shift_of(p->variant)->colours, count = 0;
    uint8_t may[CY_ALL] = {0};
    for (int o = 0; o < CY_ALL; o++) {
        int a = cy_colour(o, 0), b = cy_colour(o, 1), c = cy_colour(o, 2);
        may[o] = a < n && b < n && c < n && a != b && b != c && a != c;
    }
    for (int i = 0; i < CY_ORDERS; i++)         /* no order comes twice: not mine, none of those shown */
        if (p->order[me][i] != CY_NONE) may[p->order[me][i]] = 0;
    for (int q = 0; q < 2; q++)
        for (int i = 0; i < p->won[q]; i++) may[p->filled[q][i]] = 0;
    for (int o = 0; o < CY_ALL; o++) count += may[o];
    for (int o = 0; o < CY_ALL; o++) w->odds[o] = may[o] ? 1.0 / count : 0;
    for (int from = 0, to; from < g->ply; from = to) {
        const cy_pos *a = &g->pos[from];
        for (to = from + 1; to < g->ply && g->pos[to].side == a->side; to++) {}
        const cy_pos *b = &g->pos[to];
        if (a->side == me || (to == g->ply && b->side == a->side)) continue;
        double sum = 0, fresh = b->won[!me] > a->won[!me] ? 0.5 : 0.03;   /* one of the two is new */
        for (int o = 0; o < CY_ALL; o++) {
            if (!may[o]) continue;
            w->odds[o] *= exp(0.45 * (nearest(a, o) - nearest(b, o)));
            sum += w->odds[o];
        }
        for (int o = 0; o < CY_ALL; o++)
            if (may[o]) w->odds[o] = w->odds[o] / sum * (1 - fresh) + fresh / count;
    }
}

static int think(int seat, int level, char *move, int cap)
{
    const cy_game *live = containeryard_live();
    cy_game *g = malloc(sizeof *g);
    mind *w = malloc(sizeof *w);
    int ok = 0;
    if (g && w && cap >= 4 && !ai_cancelled()) {
        *g = *live;                             /* the copy, at entry; what the seat may not see is wiped from it */
        for (int i = 0; i <= g->ply; i++) {
            memset(g->pos[i].order[!seat], CY_NONE, CY_ORDERS);
            memset(g->pos[i].deck, CY_NONE, sizeof g->pos[i].deck);
        }
        const cy_pos *p = cy_now(g);
        if (cy_result(p) < 0 && p->side == seat) {
            /* the same seed for both moves of a turn: the second goes on with what the first was for */
            ai_seed(&w->rng, ai_mix(ai_session_seed(), (uint64_t)p->turn));
            w->mind = level == AI_EASY ? 0 : level == AI_MEDIUM ? 0.25 : 0.8;
            w->noise = level == AI_EASY ? 120 : level == AI_MEDIUM ? 40 : 0;
            w->answer = level == AI_HARD;
            if (w->mind > 0) believe(w, g, seat);
            int n = turns(p, seat, w, w->list);
            for (int i = 0; i < n; i++) w->list[i].v += (w->noise + 1e-3) * ai_rand_f(&w->rng);
            qsort(w->list, (size_t)n, sizeof w->list[0], better);
            if (w->answer && w->list[0].v < 1e5) answered(p, seat, w, n);
            if (n && !ai_cancelled()) {
                cy_write(w->list[0].m[0], move);
                ok = 1;
            }
        }
    }
    free(g);
    free(w);
    return ok;
}

static const bot containeryard_bot = {.think = think, .play = containeryard_show};
REGISTER_BOT(containeryard, &containeryard_bot)
