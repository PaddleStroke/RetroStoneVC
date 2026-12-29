/*
 * Pebble Football: the rules (no SDL; tested by tests/pebblefootball_test.c). The beach, the notation and the rules:
 * pebblefootball.h.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "games/pebblefootball.h"

const int8_t PB_DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, PB_DY[8] = {1, 1, 0, -1, -1, -1, 0, 1};
const int8_t PB_STEP[8] = {PB_ROW, PB_ROW + 1, 1, 1 - PB_ROW, -PB_ROW, -PB_ROW - 1, -1, PB_ROW - 1};

static int odd(int v, int most) { return v < 5 ? 5 : v > most ? most : v | 1; }

void pb_start(pb_pos *p, int w, int h, uint32_t seed)
{
    memset(p, 0, sizeof *p);
    p->w = (uint8_t)odd(w, PB_MAX_W);
    p->h = (uint8_t)odd(h, PB_MAX_H);
    memset(p->at, PB_SIDE, sizeof p->at);
    for (int x = 0; x < p->w; x++) {
        p->at[PB_PT(x, -1)] = p->at[PB_PT(x, p->h)] = PB_PAST;
        for (int y = 0; y < p->h; y++) p->at[PB_PT(x, y)] = PB_FREE;
    }
    p->ball = (int16_t)PB_PT(p->w / 2, p->h / 2);
    for (int n = 0, tries = 0; seed && n < PB_THROWN && tries < 1000; tries++) {
        int at[2];                              /* up to three points from the ball each way, never beside it */
        for (int i = 0; i < 2; i++) {
            seed = seed * 1664525u + 1013904223u;
            at[i] = (int)((seed >> 16) % (p->w >= 9 ? 7 : 5)) - (p->w >= 9 ? 3 : 2);
        }
        int d = at[1] * PB_ROW + at[0];
        if ((at[0] >= -1 && at[0] <= 1 && at[1] >= -1 && at[1] <= 1) || p->at[p->ball + d] != PB_FREE) continue;
        p->at[p->ball + d] = p->at[p->ball - d] = PB_PEBBLE;
        n += 2;
    }
}

int pb_time(const pb_pos *p) { return p->h <= 13 ? 100 : p->h <= 17 ? 160 : PB_MAX_TURNS; }

int pb_can_hop(const pb_pos *p)
{
    if (p->over) return 0;
    for (int d = 0; d < 8; d++)
        if (pb_lands(p, p->ball, d)) return 1;
    return 0;
}

int pb_can_lay(const pb_pos *p, int pt)
{
    return !p->over && !p->hops && pt > 0 && pt < PB_CELLS && p->at[pt] == PB_FREE && pt != p->ball;
}

int pb_can_stop(const pb_pos *p) { return !p->over && p->hops && pb_line(p, p->ball) != p->side; }

/* the turn is over: a goal, full time, or the other player's turn */
static void end_turn(pb_pos *p)
{
    int g = pb_line(p, p->ball), y = 2 * PB_Y(p->ball) - (p->h - 1);
    p->turns++;
    p->hops = 0;
    if (g >= 0) p->over = (uint8_t)(1 + !g);
    else if (p->turns >= pb_time(p)) p->over = y > 0 ? 1 : y < 0 ? 2 : 3;
    else p->side ^= 1;
}

int pb_lay(pb_pos *p, int pt)
{
    if (!pb_can_lay(p, pt)) return 0;
    p->at[pt] = PB_PEBBLE;
    end_turn(p);
    return 1;
}

int pb_hop(pb_pos *p, int d)
{
    if (p->over || d < 0 || d > 7) return 0;
    int to = pb_lands(p, p->ball, d);
    if (!to) return 0;
    for (int q = p->ball + PB_STEP[d]; q != to; q += PB_STEP[d]) p->at[q] = PB_FREE;
    p->ball = (int16_t)to;
    if (p->hops < 255) p->hops++;
    if (p->at[to] == PB_PAST || pb_line(p, to) == !p->side || !pb_can_hop(p)) end_turn(p);
    return 1;
}

int pb_stop(pb_pos *p)
{
    if (!pb_can_stop(p)) return 0;
    end_turn(p);
    return 1;
}

/* ---- where a turn can bring the ball ----------------------------------------------------------------------------- */
int pb_reach(const pb_pos *p, pb_place *out, int max)
{
    enum { STEPS = 600 };
    /* the runs followed, breadth first; a run's pebbles are gone for its later hops: found again by walking back */
    struct { int16_t pt, from; uint8_t dir, hops; } s[STEPS];
    int n = 1, found = 0;
    uint8_t seen[PB_CELLS] = {0};
    if (p->over) return 0;
    s[0].pt = p->ball;
    s[0].from = -1;
    s[0].dir = s[0].hops = 0;
    seen[p->ball] = 1;
    for (int i = 0; i < n; i++) {
        if (p->at[s[i].pt] == PB_PAST || pb_line(p, s[i].pt) == !p->side || s[i].hops >= PB_RUN) continue;
        pb_pos q = *p;
        for (int k = i; s[k].from >= 0; k = s[k].from)
            for (int c = s[s[k].from].pt + PB_STEP[s[k].dir]; c != s[k].pt; c += PB_STEP[s[k].dir]) q.at[c] = PB_FREE;
        for (int d = 0; d < 8 && n < STEPS; d++) {
            int to = pb_lands(&q, s[i].pt, d);
            if (!to) continue;
            s[n].pt = (int16_t)to;
            s[n].from = (int16_t)i;
            s[n].dir = (uint8_t)d;
            s[n].hops = (uint8_t)(s[i].hops + 1);
            if (!seen[to] && found < max) {
                pb_place *o = &out[found++];
                seen[to] = 1;
                o->pt = (int16_t)to;
                o->hops = s[n].hops;
                for (int k = n, j = o->hops; s[k].from >= 0; k = s[k].from) o->dir[--j] = s[k].dir;
            }
            n++;
        }
    }
    return found;
}

/* ---- a game ------------------------------------------------------------------------------------------------------ */
void pb_new(pb_game *g, int w, int h, uint32_t seed)
{
    g->ply = 0;
    pb_start(&g->pos[0], w, h, seed);
}

int pb_act(pb_game *g, int act)
{
    if (g->ply >= PB_MAX_PLIES || act < 0) return 0;
    pb_pos *next = &g->pos[g->ply + 1];
    *next = *pb_now(g);
    if (!(act >= PB_LAID ? pb_lay(next, act - PB_LAID) : act == PB_STOP ? pb_stop(next) : pb_hop(next, act))) return 0;
    g->act[g->ply++] = (int16_t)act;
    return 1;
}

int pb_undo(pb_game *g)
{
    if (!g->ply) return 0;
    g->ply--;
    return 1;
}

int pb_turn_from(const pb_game *g, int ply)
{
    int i = ply - 1;
    while (i > 0 && g->pos[i].hops) i--;        /* the ball was on its way before that action */
    return i < 0 ? 0 : i;
}

static const char DIGIT[9] = "89632147";

void pb_name(int act, char *out)
{
    if (act < PB_LAID) {
        out[0] = act == PB_STOP ? '.' : DIGIT[act & 7];
        out[1] = 0;
        return;
    }
    int x = PB_X(act - PB_LAID), y = PB_Y(act - PB_LAID) + 1;
    *out++ = (char)('a' + x);
    if (y > 9) *out++ = (char)('0' + y / 10);
    *out++ = (char)('0' + y % 10);
    *out = 0;
}

int pb_read(const char **s)
{
    const char *c = *s, *d;
    while (*c == ' ') c++;
    int act = -1;
    if (*c == '.') { act = PB_STOP; c++; }
    else if (*c && (d = strchr(DIGIT, *c)) != NULL) { act = (int)(d - DIGIT); c++; }
    else if (*c >= 'a' && *c < 'a' + PB_MAX_W) {
        int x = *c++ - 'a', y = 0;
        for (int i = 0; i < 2 && *c >= '0' && *c <= '9'; i++) y = 10 * y + *c++ - '0';
        if (y >= 1 && y <= PB_MAX_H && (*c < '0' || *c > '9')) act = PB_LAID + PB_PT(x, y - 1);
    }
    while (*c == ' ') c++;
    *s = c;
    return act;
}

int pb_script(pb_game *g, const char *s)
{
    while (*s == ' ') s++;
    while (*s)
        if (!pb_act(g, pb_read(&s))) return 0;
    return 1;
}
