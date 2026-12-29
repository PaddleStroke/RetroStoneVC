/*
 * Midnight Mackerel: the rules (alleycats.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "games/alleycats.h"

/* the same for both cats: each map turned half round is itself */
static const ac_def MAPS[AC_VARIANTS] = {
    {{"..B..",
      ".....",
      ".f.f.",
      "#fff#",
      ".f.f.",
      ".....",
      "..A.."}, 3, 15},
    {{".B...",
      "..#..",
      "f...f",
      ".fff.",
      "f...f",
      "..#..",
      "...A."}, 3, 15},
    {{"..B..",
      "...#.",
      "f....",
      ".fff.",
      "....f",
      ".#...",
      "..A.."}, 2, 12},
};
static const int8_t DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};

void ac_map_make(ac_map *m, int variant)
{
    const ac_def *d = &MAPS[variant < 0 || variant >= AC_VARIANTS ? 0 : variant];
    memset(m, 0, sizeof *m);
    m->win = d->win;
    m->rounds = d->rounds;
    for (int c = 0; c < AC_CELLS; c++) {
        char k = d->rows[c / AC_W][c % AC_W];
        m->crate[c] = k == '#';
        if (k == 'f' && m->nfish < AC_FISH) m->start[m->nfish++] = (uint8_t)c;
        if (k == 'A' || k == 'B') m->home[k - 'A'] = (uint8_t)c;
    }
    for (int q = 0; q < 2; q++)
        for (int c = 0; c < AC_CELLS; c++)
            for (int w = 0; w < 4; w++) {
                int x = c % AC_W + DX[w], y = c / AC_W + DY[w], to = y * AC_W + x;
                int ok = x >= 0 && y >= 0 && x < AC_W && y < AC_H && !m->crate[to] && to != m->home[!q];
                m->next[q][c][w] = (int8_t)(ok ? to : -1);
            }
}

void ac_new(ac_game *g, int variant)
{
    memset(g, 0, sizeof *g);
    g->variant = (uint8_t)(variant < 0 || variant >= AC_VARIANTS ? 0 : variant);
    ac_map_make(&g->map, g->variant);
    for (int q = 0; q < 2; q++) g->pos.cat[q] = g->map.home[q];
    for (int i = 0; i < AC_FISH; i++) g->pos.fish[i] = i < g->map.nfish ? g->map.start[i] : AC_NO_FISH;
    g->was = g->pos;
}

int ac_mouth(const ac_pos *p, int q)
{
    for (int i = 0; i < AC_FISH; i++)
        if (p->fish[i] == AC_IN_MOUTH0 + q) return i;
    return -1;
}

int ac_fish_on(const ac_pos *p, int cell)
{
    for (int i = 0; i < AC_FISH; i++)
        if (p->fish[i] == cell) return i;
    return -1;
}

/* the square a run or a jump comes down on (-1: none); *aim: the one it was after, if on the board */
static int landing(const ac_map *m, int q, int cell, int act, int heavy, int *aim)
{
    int w = AC_WAY(act), far = AC_IS_JUMP(act) && !heavy ? 2 : 1;
    int x = cell % AC_W + far * DX[w], y = cell / AC_W + far * DY[w], to = y * AC_W + x;
    *aim = -1;
    if (x < 0 || y < 0 || x >= AC_W || y >= AC_H) return -1;
    *aim = to;
    return m->crate[to] || to == m->home[!q] ? -1 : to;
}

/* the fish under a cat with an empty mouth; a fish brought home. The bits of what happened */
static int feed(const ac_map *m, ac_pos *p, int q)
{
    int f = ac_mouth(p, q), what = 0;
    if (f < 0 && (f = ac_fish_on(p, p->cat[q])) >= 0) p->fish[f] = (uint8_t)(AC_IN_MOUTH0 + q), what = AC_TOOK;
    if (f >= 0 && p->cat[q] == m->home[q]) {
        p->fish[f] = (uint8_t)(AC_AT_HOME0 + q);
        p->score[q]++;
        what |= AC_HOME;
    }
    return what;
}

int ac_won(const ac_map *m, const ac_pos *p)
{
    int a = p->score[0], b = p->score[1];
    return a == b || (a < m->win && b < m->win) ? 0 : a > b ? 1 : 2;
}

int ac_dawn(const ac_pos *p)
{
    int a = p->score[0] + (ac_mouth(p, 0) >= 0), b = p->score[1] + (ac_mouth(p, 1) >= 0);
    return a == b ? 3 : a > b ? 1 : 2;
}

void ac_play_step(const ac_map *m, ac_pos *p, int a0, int a1, ac_step *log)
{
    int act[2] = {a0, a1}, what[2] = {0, 0}, to[2], aim[2] = {-1, -1}, from[2] = {p->cat[0], p->cat[1]};
    if (log)
        for (int q = 0; q < 2; q++) log->act[q] = (uint8_t)act[q], log->from[q] = (uint8_t)from[q];
    for (int q = 0; q < 2; q++) {
        if (p->dizzy[q]) act[q] = AC_NONE;
        if (act[q] == AC_NONE) what[q] = AC_LOST;
        p->dizzy[q] = 0;
    }
    if (act[0] == AC_SHOVE || act[1] == AC_SHOVE) {   /* paws first, both at once */
        int side = -1;                          /* the way from cat 0 to cat 1, next to him */
        for (int w = 0; w < 4; w++) {
            int x = from[0] % AC_W + DX[w], y = from[0] / AC_W + DY[w];
            if (x >= 0 && x < AC_W && y >= 0 && y < AC_H && y * AC_W + x == from[1]) side = w;
        }
        for (int q = 0; q < 2; q++) {
            if (act[q] != AC_SHOVE) continue;
            if (side < 0) { what[q] |= AC_MISSED; continue; }
            if (act[!q] == AC_HIDE) {
                what[q] |= AC_BOXED;
                p->dizzy[q] = 1;
                continue;
            }
            what[q] |= AC_HIT;
            what[!q] |= AC_SHOVED;
            int back = m->next[!q][from[!q]][q ? side ^ 2 : side], f = ac_mouth(p, !q);
            if (back < 0) { what[!q] |= AC_BRACED; continue; }
            if (f >= 0) p->fish[f] = (uint8_t)from[!q], what[!q] |= AC_DROPPED;
            p->cat[!q] = (uint8_t)back;
        }
    }
    int moves = 0;                              /* then feet */
    for (int q = 0; q < 2; q++) {
        to[q] = p->cat[q];
        if ((what[q] & AC_SHOVED) || act[q] < AC_RUN || act[q] >= AC_SHOVE) continue;
        int heavy = AC_IS_JUMP(act[q]) && ac_mouth(p, q) >= 0, t = landing(m, q, p->cat[q], act[q], heavy, &aim[q]);
        if (heavy) what[q] |= AC_HEAVY;
        if (t < 0) what[q] |= AC_BLOCKED;
        else to[q] = t, moves |= 1 << q;
    }
    int bump = 0;
    if (moves == 3) bump = to[0] == to[1] ? 3 : 0;
    else if (moves && to[0] == to[1]) {         /* one runs at the other, who stays: they change places */
        int q = moves - 1;
        if (AC_IS_JUMP(act[q]) && !(what[q] & AC_HEAVY)) bump = moves;
        else if (from[q] == m->home[q]) bump = moves;
        else to[!q] = from[q], what[!q] |= AC_PASSED;
    }
    for (int q = 0; q < 2; q++) {
        if (bump >> q & 1) what[q] |= AC_BUMPED;
        else p->cat[q] = (uint8_t)to[q];
    }
    for (int q = 0; q < 2; q++) what[q] |= feed(m, p, q);
    if (log)
        for (int q = 0; q < 2; q++) {
            log->to[q] = p->cat[q];
            log->aim[q] = (int8_t)aim[q];
            log->what[q] = (uint16_t)what[q];
        }
}

/* ---- planning ---------------------------------------------------------------------------------------------------- */
int ac_ghost(const ac_map *m, ac_pos *p, int q, int act)
{
    int aim, to = p->cat[q];
    if (p->dizzy[q] ? act != AC_NONE : act <= AC_NONE || act >= AC_ACTS) return 0;
    if (AC_IS_RUN(act) || AC_IS_JUMP(act)) {
        if (AC_IS_JUMP(act) && ac_mouth(p, q) >= 0) return 0;
        to = landing(m, q, p->cat[q], act, 0, &aim);
        if (to < 0) return 0;
    }
    p->dizzy[q] = 0;
    p->cat[q] = (uint8_t)to;
    feed(m, p, q);
    return 1;
}

int ac_plan_ok(const ac_game *g, int q, const uint8_t *plan)
{
    ac_pos p = g->pos;
    if (q < 0 || q > 1 || g->over || g->ready[q]) return 0;
    for (int i = 0; i < AC_STEPS; i++)
        if (!ac_ghost(&g->map, &p, q, plan[i])) return 0;
    return 1;
}

int ac_commit(ac_game *g, int q, const uint8_t *plan)
{
    if (!ac_plan_ok(g, q, plan)) return 0;
    memcpy(g->plan[q], plan, AC_STEPS);
    g->ready[q] = 1;
    g->act[g->n].seat = (uint8_t)q;
    memcpy(g->act[g->n++].act, plan, AC_STEPS);
    if (!g->ready[!q]) return 1;
    int won = 0;
    g->was = g->pos;
    memcpy(g->did, g->plan, sizeof g->did);
    for (g->steps = 0; g->steps < AC_STEPS && !won; g->steps++) {
        ac_play_step(&g->map, &g->pos, g->plan[0][g->steps], g->plan[1][g->steps], &g->log[g->steps]);
        won = ac_won(&g->map, &g->pos);
    }
    memset(g->plan, 0, sizeof g->plan);
    g->ready[0] = g->ready[1] = 0;
    g->first = (uint8_t)q;
    g->round++;
    g->over = (uint8_t)(won ? won : g->round >= g->map.rounds ? ac_dawn(&g->pos) : 0);
    return 1;
}

int ac_turn(const ac_game *g, unsigned bots)
{
    if (g->over) return -1;
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 2; i++) {
            int q = g->first ^ i;
            if (!g->ready[q] && (int)(bots >> q & 1) == k) return q;
        }
    return -1;
}

void ac_view(const ac_game *g, int seat, ac_game *v)
{
    *v = *g;
    if (!g->ready[!seat]) return;
    memset(v->plan[!seat], 0, AC_STEPS);
    for (int i = v->n; i-- > 0;)                /* (one of the last two) */
        if (v->act[i].seat == !seat) { memset(v->act[i].act, 0, AC_STEPS); break; }
}

/* ---- the notation ------------------------------------------------------------------------------------------------ */
static const char SIGN[AC_ACTS + 1] = "-urdlURDLxh";

int ac_read(const char *s, int len, int *q, uint8_t *plan)
{
    if (len != 1 + AC_STEPS || s[0] < 'a' || s[0] > 'b') return 0;
    *q = s[0] - 'a';
    for (int i = 0; i < AC_STEPS; i++) {
        const char *k = s[i + 1] ? strchr(SIGN, s[i + 1]) : NULL;
        if (!k) return 0;
        plan[i] = (uint8_t)(k - SIGN);
    }
    return 1;
}

void ac_write(int q, const uint8_t *plan, char *s)
{
    s[0] = (char)('a' + q);
    for (int i = 0; i < AC_STEPS; i++) s[i + 1] = SIGN[plan[i] < AC_ACTS ? plan[i] : 0];
    s[AC_STEPS + 1] = 0;
}

int ac_script(ac_game *g, const char *s)
{
    while (*s) {
        int len = 0, q;
        uint8_t plan[AC_STEPS];
        while (*s == ' ') s++;
        while (s[len] && s[len] != ' ') len++;
        if (!len) break;
        if (!ac_read(s, len, &q, plan) || !ac_commit(g, q, plan)) return 0;
        s += len;
    }
    return 1;
}
