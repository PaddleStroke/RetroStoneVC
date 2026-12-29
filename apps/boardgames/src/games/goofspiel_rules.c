/*
 * Attic Auction: the rules (goofspiel.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "cards.h"
#include "games/goofspiel.h"

static void turn_up(gf_pos *p)                  /* the next lot */
{
    p->lot = p->order[p->round];
    p->left &= (uint16_t)~(1u << p->lot);
    memset(p->bid, 0, sizeof p->bid);
}

void gf_new(gf_game *g, int variant, int players, uint32_t seed)
{
    memset(g, 0, sizeof *g);
    gf_pos *p = &g->pos;
    p->variant = (uint8_t)(variant < 0 || variant >= GF_VARIANTS ? GF_FULL : variant);
    p->players = (uint8_t)(players < 2 ? 2 : players > GF_MAXP ? GF_MAXP : players);
    p->n = p->variant == GF_SHORT ? 7 : GF_CARDS;
    for (int i = 0; i < p->n; i++) p->order[i] = (uint8_t)(i + 1);
    cards_shuffle(p->order, p->n, seed);
    p->left = (uint16_t)((1u << (p->n + 1)) - 2);
    for (int q = 0; q < p->players; q++) p->hand[q] = p->left, p->recent[q] = (uint8_t)q;
    turn_up(p);
}

int gf_legal(const gf_pos *p, int q, int card)
{
    return !p->over && q >= 0 && q < p->players && !p->bid[q] && card >= 1 && card <= p->n && (p->hand[q] >> card & 1);
}

int gf_taker(int variant, int players, const uint8_t *bid, unsigned *tied)
{
    unsigned out = 0;
    *tied = 0;
    for (;;) {
        int best = 0;
        unsigned who = 0;
        for (int q = 0; q < players; q++) {
            if (out >> q & 1) continue;
            if (bid[q] > best) best = bid[q], who = 0;
            if (bid[q] == best) who |= 1u << q;
        }
        if (!who) return GF_NOBODY;             /* every bid cancelled */
        if (!(who & (who - 1))) return __builtin_ctz(who);
        *tied |= who;
        if (variant != GF_CANCEL) return GF_NOBODY;
        out |= who;
    }
}

/* nobody can catch the leader any more, even with all that is still to win */
static int decided(const gf_pos *p)
{
    int rest = p->carry, best = 0, lead = 0;
    for (int v = 1; v <= p->n; v++)
        if (p->left >> v & 1) rest += v;
    for (int q = 1; q < p->players; q++)
        if (p->score[q] > p->score[lead]) lead = q;
    for (int q = 0; q < p->players; q++)
        if (q != lead && p->score[q] > best) best = p->score[q];
    return p->score[lead] > best + rest;
}

static void bid(gf_pos *p, int q, int card)
{
    p->hand[q] &= (uint16_t)~(1u << card);
    p->bid[q] = (uint8_t)card;
    for (int k = 0, t = q; k < p->players; k++) {   /* q to the front */
        int was = p->recent[k];
        p->recent[k] = (uint8_t)t;
        if (was == q) break;
        t = was;
    }
    for (int r = 0; r < p->players; r++)
        if (!p->bid[r]) return;
    unsigned tied;
    gf_round *l = &p->log[p->round];
    l->lot = p->lot;
    l->winner = (uint8_t)gf_taker(p->variant, p->players, p->bid, &tied);
    memcpy(l->bid, p->bid, sizeof l->bid);
    l->tied = (uint8_t)tied;
    l->stake = (uint8_t)(p->lot + p->carry);
    l->carried = p->carried;
    l->stays = l->winner == GF_NOBODY && p->variant != GF_CANCEL && p->round + 1 < p->n;
    if (l->stays) p->carry = l->stake, p->carried++;
    else p->carry = p->carried = 0;
    if (l->winner != GF_NOBODY) p->score[l->winner] = (uint8_t)(p->score[l->winner] + l->stake);
    p->round++;
    p->lot = 0;
    memset(p->bid, 0, sizeof p->bid);
    if (p->round == p->n || decided(p)) { p->over = 1; return; }
    turn_up(p);
    if (p->round < p->n - 1) return;
    for (int r = 0; r < p->players; r++) bid(p, r, __builtin_ctz(p->hand[r]));   /* the last card: no choice */
}

int gf_play(gf_game *g, int q, int card)
{
    if (!gf_legal(&g->pos, q, card) || g->n >= GF_MAX_BIDS) return 0;
    g->act[g->n++] = (uint8_t)(q << 4 | card);
    bid(&g->pos, q, card);
    return 1;
}

int gf_bot_turn(const gf_pos *p, unsigned bots)
{
    if (p->over) return -1;
    for (int q = 0; q < p->players; q++)
        if ((bots >> q & 1) && !p->bid[q]) return q;
    return -1;
}

int gf_turn(const gf_pos *p, unsigned bots)
{
    if (p->over) return -1;
    int q = 0;
    for (int k = p->players - 1; k >= 0; k--)   /* the person who bid last */
        if (!(bots >> p->recent[k] & 1)) q = p->recent[k];
    for (int k = 0; k < p->players; k++, q = (q + 1) % p->players)
        if (!(bots >> q & 1) && !p->bid[q]) return q;
    return gf_bot_turn(p, bots);
}

unsigned gf_winners(const gf_pos *p)
{
    unsigned w = 0;
    int best = -1;
    if (!p->over) return 0;
    for (int q = 0; q < p->players; q++) {
        if (p->score[q] > best) best = p->score[q], w = 0;
        if (p->score[q] == best) w |= 1u << q;
    }
    return w;
}

uint16_t gf_hand_at(const gf_pos *p, int q, int r)
{
    uint16_t h = (uint16_t)((1u << (p->n + 1)) - 2);
    for (int i = 0; i < r && i < p->round; i++) h &= (uint16_t)~(1u << p->log[i].bid[q]);
    return h;
}

void gf_view(const gf_pos *p, int seat, gf_pos *v)
{
    *v = *p;
    memset(v->order, 0, sizeof v->order);
    memset(v->recent, 0, sizeof v->recent);
    for (int q = 0; q < p->players; q++)
        if (q != seat) {
            v->hand[q] = gf_hand_at(p, q, p->round);
            v->bid[q] = 0;
        }
}

int gf_plain(const gf_pos *p, int q)
{
    int worse = 0, k = 0;
    for (int v = 1; v < p->lot; v++) worse += p->left >> v & 1;
    for (int c = 1; c <= p->n; c++)
        if ((p->hand[q] >> c & 1) && k++ == worse) return c;
    return p->hand[q] ? 31 - __builtin_clz(p->hand[q]) : 0;
}

int gf_script(gf_game *g, const char *s)
{
    while (*s) {
        if (*s == ' ') { s++; continue; }
        int q, card = 0;
        if (*s == '#') {
            s++;
            q = gf_turn(&g->pos, 0);
            if (q < 0) continue;                /* over */
            card = gf_plain(&g->pos, q);
        } else {
            q = *s++ - 'a';
            for (int k = 0; k < 2 && *s >= '0' && *s <= '9'; k++) card = 10 * card + *s++ - '0';
        }
        if ((*s && *s != ' ' && *s != '#') || !gf_play(g, q, card)) return 0;
    }
    return 1;
}
