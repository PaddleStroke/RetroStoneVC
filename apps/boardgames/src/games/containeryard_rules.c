/*
 * Container Yard's rules (containeryard.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "games/containeryard.h"

/* tuned bot against bot (tests/ai_containeryard_test.c): the ships are the clock, few games see the last one */
static const cy_shift SHIFT[CY_VARIANTS] = {{5, 2, 8}, {5, 3, 12}, {6, 3, 12}};
const cy_shift *cy_shift_of(int variant) { return &SHIFT[variant < 0 || variant >= CY_VARIANTS ? 1 : variant]; }

static uint32_t next(uint32_t *s)               /* a small generator: the same deal on every machine */
{
    uint32_t z = *s += 0x9e3779b9u;
    z = (z ^ z >> 16) * 0x85ebca6bu;
    z = (z ^ z >> 13) * 0xc2b2ae35u;
    return z ^ z >> 16;
}

int cy_run(const cy_pos *p, int s, int order)
{
    int n = p->load[s];
    for (int k = n < CY_ROW ? n : CY_ROW; k > 0; k--) {
        int same = 1;
        for (int i = 0; i < k; i++) same &= p->ship[s][n - k + i] == cy_colour(order, i);
        if (same) return k;
    }
    return 0;
}

/* a new order; one that lies ready on a ship already goes back (it would be filled by nobody's move) */
static void draw(cy_pos *p, int q, int slot)
{
    p->order[q][slot] = CY_NONE;
    while (p->drawn[q] < CY_DECK) {
        int o = p->deck[q][p->drawn[q]++], ready = 0;
        if (o == CY_NONE) return;               /* a bot's copy: not known */
        for (int s = 0; s < CY_SHIPS; s++)
            for (int i = 0; i + CY_ROW <= p->load[s]; i++)
                ready |= p->ship[s][i] == cy_colour(o, 0) && p->ship[s][i + 1] == cy_colour(o, 1) &&
                         p->ship[s][i + 2] == cy_colour(o, 2);
        if (ready) continue;
        p->order[q][slot] = (uint8_t)o;
        return;
    }
}

void cy_start(cy_pos *p, int variant, uint32_t seed)
{
    const cy_shift *k = cy_shift_of(variant);
    uint32_t r = seed * 2654435761u + 97u * (uint32_t)variant;
    uint8_t bag[CY_STACKS * CY_FILL], all[120];
    int n = 0, first = (int)(next(&r) % (uint32_t)k->colours);
    memset(p, 0, sizeof *p);
    p->variant = (uint8_t)(k - SHIFT);
    for (int i = 0; i < CY_STACKS * CY_FILL; i++) bag[i] = (uint8_t)((i + first) % k->colours);
    for (int i = CY_STACKS * CY_FILL - 1; i > 0; i--) {
        int j = (int)(next(&r) % (uint32_t)(i + 1));
        uint8_t t = bag[i];
        bag[i] = bag[j];
        bag[j] = t;
    }
    for (int i = 0; i < CY_STACKS * CY_FILL; i++) p->box[i % CY_STACKS][i / CY_STACKS] = bag[i];
    memset(p->n, CY_FILL, sizeof p->n);
    for (int a = 0; a < k->colours; a++)
        for (int b = 0; b < k->colours; b++)
            for (int c = 0; c < k->colours; c++)
                if (a != b && b != c && a != c) all[n++] = (uint8_t)cy_order(a, b, c);
    for (int i = 0; i < 2 * CY_DECK; i++) {     /* no order twice in a game: both never want the same */
        int j = i + (int)(next(&r) % (uint32_t)(n - i));
        uint8_t t = all[i];
        all[i] = all[j];
        all[j] = t;
        p->deck[i & 1][i / 2] = all[i];
    }
    memset(p->filled, CY_NONE, sizeof p->filled);
    for (int q = 0; q < 2; q++)
        for (int i = 0; i < CY_ORDERS; i++) draw(p, q, i);
    p->left = 1;                                /* the first turn is one move: going first is worth no more than second */
}

int cy_can(const cy_pos *p, int m)
{
    int f = cy_from(m), t = cy_to(m);
    if (m < 0 || f >= CY_STACKS || !p->n[f] || cy_result(p) >= 0) return 0;
    if (t >= CY_SHIP) return t < CY_SHIP + CY_SHIPS;   /* a full ship is gone: there is always room */
    if (t >= CY_STACKS || t == f || p->n[t] >= CY_HIGH) return 0;
    return p->loaded || p->left > 1;            /* the turn's last move, nothing loaded yet: a ship */
}

int cy_moves(const cy_pos *p, int *out)
{
    int n = 0;
    for (int f = 0; f < CY_STACKS; f++)
        for (int t = 0; t < CY_SHIP + CY_SHIPS; t++)
            if (cy_can(p, cy_move(f, t))) out[n++] = cy_move(f, t);
    return n;
}

int cy_lowest(const cy_pos *p)
{
    int b = 0;
    for (int i = 1; i < CY_STACKS; i++)
        if (p->n[i] < p->n[b]) b = i;
    return b;
}

int cy_result(const cy_pos *p)
{
    const cy_shift *k = cy_shift_of(p->variant);
    for (int q = 0; q < 2; q++)
        if (p->won[q] >= k->wins) return q;
    if (p->sailed < k->ships) return -1;
    if (p->won[0] != p->won[1]) return p->won[0] < p->won[1];
    return p->won[0] ? p->last[0] > p->last[1] : 2;
}

int cy_make(cy_pos *p, int m, cy_news *news)
{
    cy_news none;
    if (!cy_can(p, m)) return 0;
    if (!news) news = &none;
    news->ship = news->player = news->sails = -1;
    int f = cy_from(m), t = cy_to(m), c = p->box[f][--p->n[f]];
    if (t < CY_STACKS) p->box[t][p->n[t]++] = (uint8_t)c;
    else {
        int s = t - CY_SHIP;
        p->ship[s][p->load[s]] = (uint8_t)c;
        p->by[s][p->load[s]++] = p->side;
        p->loaded = 1;
        for (int e = 0; e < 2 * CY_ORDERS; e++) {   /* all orders differ: one at most */
            int q = e / CY_ORDERS, i = e % CY_ORDERS, o = p->order[q][i];
            if (o == CY_NONE || cy_run(p, s, o) < CY_ROW) continue;
            news->ship = s;
            news->place = p->load[s] - CY_ROW;
            news->player = q;
            news->slot = i;
            news->order = o;
            p->filled[q][p->won[q]++] = (uint8_t)o;
            p->last[q] = p->turn;
            draw(p, q, i);
            break;
        }
        if (p->load[s] == CY_HOLD) {
            news->sails = s;
            p->sailed++;
            for (int i = 0; i < CY_HOLD; i++) {
                int b = news->to[i] = (uint8_t)cy_lowest(p);
                p->box[b][p->n[b]++] = p->ship[s][i];
            }
            p->load[s] = 0;
        }
    }
    if (!--p->left) {
        p->side = !p->side;
        p->left = 2;
        p->loaded = 0;
        p->turn++;
    }
    return 1;
}

/* ---- a game ------------------------------------------------------------------------------------------------------ */
void cy_new(cy_game *g, int variant, uint32_t seed)
{
    memset(g, 0, sizeof *g);
    cy_start(&g->pos[0], variant, seed);
}

int cy_play(cy_game *g, int move)
{
    if (g->ply >= CY_MAX) return 0;
    g->pos[g->ply + 1] = g->pos[g->ply];
    if (!cy_make(&g->pos[g->ply + 1], move, NULL)) return 0;
    g->move[g->ply++] = (uint8_t)move;
    return 1;
}

int cy_undo(cy_game *g)
{
    if (!g->ply) return 0;
    g->ply--;
    return 1;
}

void cy_write(int m, char out[4])
{
    out[0] = (char)('a' + cy_from(m));
    out[1] = (char)(cy_loads(m) ? '1' + cy_to(m) - CY_SHIP : 'a' + cy_to(m));
    out[2] = 0;
}

int cy_read(const char **s)
{
    const char *c = *s;
    while (*c == ' ') c++;
    int f = c[0] - 'a', t;
    if (f < 0 || f >= CY_STACKS) return -1;
    if (c[1] >= '1' && c[1] < '1' + CY_SHIPS) t = CY_SHIP + c[1] - '1';
    else if (c[1] >= 'a' && c[1] < 'a' + CY_STACKS) t = c[1] - 'a';
    else return -1;
    if (c[2] && c[2] != ' ') return -1;
    *s = c + 2;
    return cy_move(f, t);
}

int cy_script(cy_game *g, const char *s)
{
    for (;;) {
        while (*s == ' ') s++;
        if (!*s) return 1;
        int m = cy_read(&s);
        if (m < 0 || !cy_play(g, m)) return 0;
    }
}
