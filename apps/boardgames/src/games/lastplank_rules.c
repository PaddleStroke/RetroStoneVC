/*
 * Tipping Tide: the rules (lastplank.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "games/lastplank.h"

static const lp_board BOARD[LP_BOARDS] = {{13, 6, 5}, {13, 5, 5}, {11, 5, 4}};
/* how far an end may come down, by variant: before the first move, after each move. Found with bots against bots at
 * all three levels, so that neither side of the opening wins more, no first move wins with every cargo, and many
 * games end wet; and no end can ever stop nearer to the sea than 3: on the screen it is always plainly above it or
 * plainly in it */
static const int16_t SEA[LP_VARIANTS][LP_MAX + 1] = {
    {177, 163, 160, 153, 149, 149, 113, 107, 97, 87, 81},
    {163, 162, 150, 149, 137, 136, 124, 123, 111, 98, 97},
    {247, 215, 213, 205, 192, 192, 184, 138, 129, 102, 96},
    {171, 160, 159, 139, 127, 126, 115, 102, 95, 83, 82},
    {193, 159, 159, 159, 139, 105, 104, 72, 51},
    {105, 104, 94, 83, 82, 71, 61, 50, 49},
};
static const int8_t LEAN[LP_VARIANTS] = {4, 3, 4, 4, 2, 4};   /* the cargo's lean at the start, to either side: 1..this */
#define BIT(k) (1u << (k))
#define PLAIN(from) (BIT(from) | BIT(from + 1) | BIT(from + 2) | BIT(from + 3))
#define ODD (BIT(LP_PIG) | BIT(LP_GULL) | BIT(LP_SKUNK) | BIT(LP_PENGUIN))
static const uint16_t CREW[LP_BOARDS][LP_CREWS] = {
    {PLAIN(LP_MOUSE) | BIT(LP_BEAR), ODD | BIT(LP_BEAR)}, {PLAIN(LP_MOUSE) | BIT(LP_BEAR), ODD | BIT(LP_BEAR)},
    {PLAIN(LP_HEN), ODD},
};
static const int8_t WEIGHT[LP_KINDS] = {0, 1, 2, 3, 4, 5, -2, 2, 3};
static const char NAME[LP_KINDS + 1] = " 12345gsp";

const lp_board *lp_board_of(int variant) { return &BOARD[variant / LP_CREWS]; }
int lp_weight(int kind) { return WEIGHT[kind]; }
int lp_total(int variant) { return 2 * lp_board_of(variant)->crew; }

int lp_arm(int variant, int right)
{
    const lp_board *b = lp_board_of(variant);
    return 2 * (right ? b->n - 1 - b->mid : b->mid) + 1;
}

int lp_sea(int variant, int ply) { return SEA[variant][ply]; }
int lp_dip(int variant, int lean) { return lean > 0 ? lean * lp_arm(variant, 1) : -lean * lp_arm(variant, 0); }

static uint32_t next(uint32_t *r)
{
    *r = *r * 1664525u + 1013904223u;
    return *r >> 12;
}

/* the cargo: a crate on either side, not quite level with each other: a small lean is worth the first move */
void lp_start(lp_pos *p, int variant, uint32_t seed)
{
    const lp_board *b = lp_board_of(variant);
    uint32_t r = seed ^ 0x5bd1e995u;
    int d, e, v, w, lean = 1 + (int)(next(&r) % (uint32_t)LEAN[variant]);
    memset(p, 0, sizeof *p);
    memset(p->who, LP_FREE, sizeof p->who);
    p->variant = (uint8_t)variant;
    p->hand[0] = p->hand[1] = CREW[variant / LP_CREWS][variant % LP_CREWS];
    p->wet = -1;
    if (next(&r) & 1) lean = -lean;
    do {
        d = 1 + (int)(next(&r) % (uint32_t)b->mid);
        e = 1 + (int)(next(&r) % (uint32_t)(b->n - 1 - b->mid));
        v = 1 + (int)(next(&r) % 4);
        w = 1 + (int)(next(&r) % 4);
    } while (w * e - v * d != lean);
    p->who[b->mid - d] = p->who[b->mid + e] = LP_CARGO;
    p->kind[b->mid - d] = (int8_t)v;
    p->kind[b->mid + e] = (int8_t)w;
    p->lean = (int16_t)lean;
}

int lp_can(const lp_pos *p, int move)
{
    int k = lp_kind(move), at = lp_place(move);
    return move >= 0 && k > 0 && k < LP_KINDS && at < lp_board_of(p->variant)->n && p->wet < 0 && p->hand[p->side] >> k & 1 &&
           p->who[at] == LP_FREE;
}

int lp_stop(const lp_pos *p, int move)
{
    int at = lp_place(move);
    if (lp_kind(move) != LP_PENGUIN) return at;
    const lp_board *b = lp_board_of(p->variant);
    int lean = p->lean + WEIGHT[LP_PENGUIN] * (at - b->mid), d = lean > 0 ? 1 : -1;
    if (lean)
        while (at + d >= 0 && at + d < b->n && p->who[at + d] == LP_FREE) at += d;
    return at;
}

int lp_lean(const lp_pos *p, int move)
{
    return p->lean + WEIGHT[lp_kind(move)] * (lp_stop(p, move) - lp_board_of(p->variant)->mid);
}

int lp_dry(const lp_pos *p, int move)
{
    return lp_dip(p->variant, lp_lean(p, move)) <= lp_sea(p->variant, p->ply + 1);
}

int lp_make(lp_pos *p, int move)
{
    if (!lp_can(p, move)) return 0;
    int at = lp_stop(p, move), dry = lp_dry(p, move);
    p->lean = (int16_t)lp_lean(p, move);
    p->who[at] = p->side;
    p->kind[at] = (int8_t)lp_kind(move);
    p->hand[p->side] &= (uint16_t)~(1u << lp_kind(move));
    if (!dry) p->wet = p->side;
    p->ply++;
    p->side = !p->side;
    return 1;
}

int lp_moves(const lp_pos *p, int dry, int *out)
{
    int n = 0, places = lp_board_of(p->variant)->n;
    for (int k = LP_KINDS - 1; k > 0; k--) {
        if (!(p->hand[p->side] >> k & 1)) continue;
        for (int at = 0; at < places; at++) {
            int m = lp_move(k, at);
            if (lp_can(p, m) && (!dry || lp_dry(p, m))) out[n++] = m;
        }
    }
    return n;
}

int lp_worth(const lp_pos *p, int at)
{
    const lp_board *b = lp_board_of(p->variant);
    int who = p->who[at], w = WEIGHT[p->kind[at]] * (at - b->mid);
    if (who != 0 && who != 1) return 0;
    for (int i = at - 1; i <= at + 1; i += 2)
        if (i >= 0 && i < b->n && p->who[i] == !who && p->kind[i] == LP_SKUNK) return 0;
    return w < 0 ? -w : w;
}

int lp_score(const lp_pos *p, int player)
{
    int s = 0;
    for (int i = 0; i < lp_board_of(p->variant)->n; i++)
        if (p->who[i] == player) s += lp_worth(p, i);
    return s;
}

int lp_result(const lp_pos *p)
{
    if (p->wet >= 0) return !p->wet;
    if (p->hand[0] || p->hand[1]) return -1;
    int a = lp_score(p, 0), b = lp_score(p, 1);
    return a > b ? 0 : a < b ? 1 : 2;
}

/* ---- a game ------------------------------------------------------------------------------------------------------ */
void lp_new(lp_game *g, int variant, uint32_t seed)
{
    memset(g, 0, sizeof *g);
    lp_start(&g->pos[0], variant, seed);
}

int lp_play(lp_game *g, int move)
{
    lp_pos p = *lp_now(g);
    if (lp_result(&p) >= 0 || !lp_make(&p, move)) return 0;
    g->move[g->ply++] = (int16_t)move;
    g->pos[g->ply] = p;
    return 1;
}

int lp_undo(lp_game *g)
{
    if (!g->ply) return 0;
    g->ply--;
    return 1;
}

void lp_write(int move, char out[4])
{
    out[0] = NAME[lp_kind(move)];
    out[1] = (char)('a' + lp_place(move));
    out[2] = 0;
}

int lp_read(const char **s)
{
    const char *k = **s && **s != ' ' ? strchr(NAME, **s) : NULL;
    if (!k || (*s)[1] < 'a' || (*s)[1] >= 'a' + LP_PLACES) return -1;
    int m = lp_move((int)(k - NAME), (*s)[1] - 'a');
    *s += 2;
    return m;
}

int lp_script(lp_game *g, const char *s)
{
    for (;;) {
        while (*s == ' ') s++;
        if (!*s) return 1;
        int m = lp_read(&s);
        if (m < 0 || (*s && *s != ' ') || !lp_play(g, m)) return 0;
    }
}
