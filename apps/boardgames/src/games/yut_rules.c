/*
 * Yut for two to four players on one device: the rules and the notation (yut.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/yut.h"

void yu_new(ygame *g, int players, int back)
{
    memset(g, 0, sizeof *g);
    g->pos.players = (uint8_t)(players == 3 || players == 4 ? players : 2);
    g->pos.back = back != 0;
    g->pos.winner = -1;
}

int yu_value(int flats, int back)
{
    int n = 0;
    for (int i = 0; i < 4; i++) n += flats >> i & 1;
    return n == 0 ? 5 : back && (flats & 15) == 1 ? YU_BACK : n;
}

int yu_odds(int value, int back)
{
    static const int odds[YU_THROWS] = {24, 96, 216, 216, 81, 16};   /* 3 in 5 for each stick */
    if (value < 0 || value >= YU_THROWS) return 0;
    if (value == YU_BACK) return back ? odds[0] : 0;
    return odds[value] - (value == 1 && back ? odds[0] : 0);
}

int yu_waiting(const ypos *p)
{
    int n = 0;
    for (int v = 0; v < YU_THROWS; v++) n += p->wait[v];
    return n;
}

int yu_home(const ypos *p, int side)
{
    int n = 0;
    for (int i = 0; i < YU_MEN; i++) n += p->at[side][i] == YU_HOME;
    return n;
}

/* one step on from a place: first, the throw starts there (the short cuts); slant: it came to the centre from 5 */
static int on(int at, int first, int slant)
{
    if (first && at == 5) return 21;
    if (first && at == 10) return 26;
    switch (at) {
    case YU_CENTRE: return first || !slant ? 28 : 24;
    case 25: return 15;
    case 27: return YU_CENTRE;
    case 29: return YU_START;
    case YU_START: return YU_HOME;
    default: return at + 1;
    }
}

static int back(int at, int slant)
{
    switch (at) {
    case 0: case YU_HOME: return -1;
    case 1: return YU_START;
    case 15: return slant ? 25 : 14;
    case YU_START: return slant ? 29 : 19;
    case 21: return 5;
    case 26: return 10;
    case YU_CENTRE: return slant ? 22 : 27;
    case 28: return YU_CENTRE;
    default: return at - 1;
    }
}

int yu_walk(int from, int slant, int value, int *to_slant, uint8_t *way, int *n)
{
    int at = from, k = 0, s = slant != 0;
    if (from == YU_HOME || value < 0 || value >= YU_THROWS) return -1;
    if (value == YU_BACK) {
        at = back(from, s);
        if (at < 0) return -1;
        s = from == 24;                         /* back on the centre, from the way to the corner 15 */
        if (way) way[k] = (uint8_t)at;
        k = 1;
    } else {
        for (int i = 0; i < value && at != YU_HOME; i++) {
            int was = at;
            at = on(at, i == 0, s);
            s = (at == YU_CENTRE && was == 22) || (at == 15 && was == 25) || (at == YU_START && was == 29);
            if (way) way[k] = (uint8_t)at;
            k++;
        }
    }
    if (to_slant) *to_slant = s;
    if (n) *n = k;
    return at;
}

int yu_dest(const ypos *p, int man, int value)
{
    if (p->phase != YU_MOVE || man < 0 || man >= YU_MEN || value < 0 || value >= YU_THROWS || !p->wait[value])
        return -1;
    int s = yu_side(p, p->turn);
    return yu_walk(p->at[s][man], p->slant[s] >> man & 1, value, NULL, NULL, NULL);
}

static int on_board(int at) { return at > 0 && at < YU_HOME; }

int yu_takes(const ypos *p, int man, int value)
{
    int to = yu_dest(p, man, value), me = yu_side(p, p->turn), n = 0;
    if (!on_board(to)) return 0;
    for (int e = 0; e < yu_sides(p); e++)
        for (int i = 0; i < YU_MEN; i++) n += e != me && p->at[e][i] == to;
    return n;
}

int yu_first(const ypos *p, int side, int man)
{
    int i = 0;
    while (i < man && p->at[side][i] != p->at[side][man]) i++;
    return i;
}

int yu_movable(const ypos *p, int value)
{
    int m = 0;
    for (int i = 0; i < YU_MEN; i++)
        if (yu_dest(p, i, value) >= 0) m |= 1 << i;
    return m;
}

/* what comes after a throw or a move: another throw earned, a throw that can be used, or the next player */
static void go_on(ypos *p, int again)
{
    if (again && yu_waiting(p) < YU_WAIT_MAX) {
        p->phase = YU_THROW;
        return;
    }
    p->phase = YU_MOVE;
    for (int v = 0; v < YU_THROWS; v++)
        if (p->wait[v] && yu_movable(p, v)) return;
    memset(p->wait, 0, sizeof p->wait);         /* (a step back with nobody on the board) */
    p->phase = YU_THROW;
    p->turn = (uint8_t)((p->turn + 1) % p->players);
}

int yu_pos_throw(ypos *p, int value)
{
    int who = p->turn, again = value >= 4;
    p->throws++;
    p->wait[value]++;
    go_on(p, again);
    return p->phase == YU_MOVE ? YT_MOVE : again && p->turn == who ? YT_AGAIN : YT_LOST;
}

int yu_pos_move(ypos *p, int man, int value)
{
    int me = yu_side(p, p->turn), from = p->at[me][man], slant, caught = 0;
    int to = yu_walk(from, p->slant[me] >> man & 1, value, &slant, NULL, NULL);
    p->wait[value]--;
    for (int i = 0; i < YU_MEN; i++)            /* the man, and those it stands with */
        if (i == man || (from && p->at[me][i] == from)) p->at[me][i] = (uint8_t)to;
    if (on_board(to))
        for (int e = 0; e < yu_sides(p); e++)
            for (int i = 0; i < YU_MEN; i++)
                if (e != me && p->at[e][i] == to) {
                    p->at[e][i] = 0;
                    p->slant[e] &= (uint8_t)~(1 << i);
                    caught++;
                }
    for (int i = 0; i < YU_MEN; i++)            /* they stand together: they came the same way */
        if (p->at[me][i] == to) p->slant[me] = (uint8_t)((p->slant[me] & ~(1 << i)) | slant << i);
    if (yu_home(p, me) == YU_MEN) {
        p->winner = (int8_t)p->turn;
        p->phase = YU_OVER;
        memset(p->wait, 0, sizeof p->wait);
    } else {
        go_on(p, caught > 0);
    }
    return 1 + caught;
}

/* a new event: the position before it, kept for undo. The history full, its oldest quarter is forgotten (undo goes
 * back that far at most): a game never stops for its length. */
static void record(ygame *g, int ev)
{
    if (g->n >= YU_MAX_EVENTS) {
        int drop = YU_MAX_EVENTS / 4;
        memmove(g->past, g->past + drop, (size_t)(YU_MAX_EVENTS - drop) * sizeof g->past[0]);
        memmove(g->ev, g->ev + drop, (size_t)(YU_MAX_EVENTS - drop) * sizeof g->ev[0]);
        g->n -= drop;
        g->forgot += drop;
    }
    g->past[g->n] = g->pos;
    g->ev[g->n++] = (uint8_t)ev;
}

int yu_throw(ygame *g, int value)
{
    if (g->pos.phase != YU_THROW || !yu_odds(value, g->pos.back)) return 0;
    record(g, value);
    return yu_pos_throw(&g->pos, value);
}

int yu_move(ygame *g, int man, int value)
{
    if (yu_dest(&g->pos, man, value) < 0) return 0;
    record(g, YU_MOVE_EV + man * 8 + value);
    return yu_pos_move(&g->pos, man, value);
}

int yu_undo(ygame *g)
{
    if (!g->n) return 0;
    while (g->n) {                              /* the throws after the last choice, then the choice itself */
        g->pos = g->past[--g->n];
        if (g->ev[g->n] >= YU_MOVE_EV) break;
    }
    return 1;
}

static int throw_of(char c) { return c == '-' ? YU_BACK : c >= '1' && c <= '5' ? c - '0' : -1; }

int yu_script(ygame *g, const char *s)
{
    while (*s) {
        if (*s == ' ') {
            s++;
        } else if (*s >= 'a' && *s < 'a' + YU_MEN) {
            if (!yu_move(g, s[0] - 'a', throw_of(s[1]))) return 0;
            s += 2;
        } else {
            if (!yu_throw(g, throw_of(*s++))) return 0;
        }
    }
    return 1;
}

void yu_event_text(const ygame *g, int i, char *out, int cap)
{
    if (cap <= 0) return;
    out[0] = 0;
    i -= g->forgot;
    if (i < 0 || i >= g->n) return;
    int e = g->ev[i], v = e < YU_MOVE_EV ? e : e % 8;
    char c = (char)(v == YU_BACK ? '-' : '0' + v);
    if (e < YU_MOVE_EV) snprintf(out, (size_t)cap, "%c", c);
    else snprintf(out, (size_t)cap, "%c%c", 'a' + (e - YU_MOVE_EV) / 8, c);
}
