/*
 * Magpie Heist: the test hook's players (--opt botlevel=0 .. 2).
 *   0, 1  a person: one who plays for the first time, one who has played for some evenings. A person sees the room a
 *         quarter of a second late (and a phone adds to it), does not know the rounds but goes by what each watcher is
 *         doing now ("he walks on that way"), learns a round by watching it. He takes the short way to the next thing round
 *         the light he sees, waits where it is dark, steps aside when light comes his way; now and then he does not look,
 *         presses a wrong side, or has waited long enough. He sees the eye open, and only then runs out of the light.
 *   2     a very good one: knows every round, looks for the soonest dark way (a search in time) and is a little wrong
 *         about the time.
 * In the alarm all of them fly for the window. The balance and the medals are measured with them (tests/test_rooms.c).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
 */
#include "game.h"
#include <string.h>

#define AHEAD 150               /* hops the search looks ahead */

static const struct {
    int lag;                    /* frames from the picture to the press */
    int learn, knows;           /* per cent: a round grasped in a second of watching it; known already on the way in */
    int pace;                   /* frames a hop takes him */
    int careless, slip;         /* per cent of his hops: without a look; to a wrong side */
    int patience;               /* frames he waits in one place, then goes all the same */
    int look, fright;           /* frames he looks at a new room; ... stands there when the alarm goes off */
} SKILL[BOT_LEVELS] = {
    {26, 6, 0, 16, 20, 7, 4 * SEC, 70, 60},
    {18, 35, 45, 10, 3, 1, 9 * SEC, 34, 28},
    {0, 100, 100, HOP_T, 0, 0, 0, 0, 10}};

static int dice(bot_mem *m, int n)
{
    m->rng ^= m->rng << 13, m->rng ^= m->rng >> 17, m->rng ^= m->rng << 5;
    return (int)(((uint64_t)m->rng * (uint32_t)n) >> 32);
}

/* where he thinks watcher i is, `ahead` frames from now; 0: a lamp that is out */
static int foresee(const world *w, const bot_mem *m, int level, int i, int ahead, int *x, int *y, int *a)
{
    int rate = world_rate(w), lag = SKILL[level].lag;
    const route *r = &w->g.way[i];
    if (m->known >> i & 1) return route_at(&w->g, i, (w->clock + ahead * rate) >> 8, x, y, a);
    if (w->w[i].mode != M_ROUTE) { *x = w->w[i].x, *y = w->w[i].y, *a = w->w[i].ang; return 1; }
    /* he goes on as he goes now, up to the wall; a camera turns on for a while */
    int then = w->clock - lag * rate, f = (then < 0 ? 0 : then) >> 8, k = f / TICK % r->n, c = r->cell[k], d = r->cell[k + 1] - c;
    int t = f % TICK + ((ahead + lag) * rate >> 8), dir = d == 1 ? D_RIGHT : d == -1 ? D_LEFT : d == GW ? D_DOWN : d == -GW ? D_UP : D_NONE;
    for (; dir && t >= TICK; t -= TICK) {
        int n = dir_step(c, dir);
        if (n < 0 || (w->g.solid[n] && w->g.kind[i] != WK_SPOT)) dir = D_NONE;
        else c = n;
    }
    int on = dir ? dir_step(c, dir) : c, turn = ((r->ang[k + 1] - r->ang[k] + 512) & 1023) - 512;
    if (on < 0 || (w->g.solid[on] && w->g.kind[i] != WK_SPOT)) on = c;
    *x = c % GW * CELL + CELL / 2 + (on % GW - c % GW) * CELL * t / TICK;
    *y = c / GW * CELL + CELL / 2 + (on / GW - c / GW) * CELL * t / TICK;
    if (d || w->g.kind[i] != WK_CAMERA) *a = (r->ang[k] + turn) & 1023;
    else *a = (r->ang[k] + turn * (t < 3 * TICK ? t : 3 * TICK) / TICK) & 1023;
    return !r->off[k];
}

/* the cells that are dark enough at one moment: those whose middle is, `wide` px round it too */
static void dark_cells(const world *w, const bot_mem *m, int level, int ahead, int wide, uint8_t dark[CELLS])
{
    static litmap lit2[2];
    light_clear(lit2[0]), light_clear(lit2[1]);
    for (int i = 0; i < w->g.watchers; i++) {
        int x, y, a;
        if (foresee(w, m, level, i, ahead, &x, &y, &a)) light_watcher(&w->g, lit2, w->g.kind[i], x, y, a);
    }
    light_holes(&w->g, lit2);
    for (int c = 0; c < CELLS; c++) {
        int x = c % GW * CELL + CELL / 2, y = c / GW * CELL + CELL / 2, lit = 0;
        for (int k = 0; k < 5; k++) {
            int px = x + (k == 1 ? wide : k == 2 ? -wide : 0), py = y + (k == 3 ? wide : k == 4 ? -wide : 0);
            if (!w->g.solid[(py / CELL) * GW + px / CELL]) lit |= light_at(lit2[0], px, py) | light_at(lit2[1], px, py);
        }
        dark[c] = (uint8_t)!lit;
    }
}

/* the soonest dark way to a cell of `goals`: into the plan. late: how many frames it is wrong about the time (nobody has a
 * clock in the head) */
static int look(const world *w, bot_mem *m, const uint8_t goals[CELLS], int wide, int late)
{
    static uint8_t from[AHEAD + 1][CELLS], dark[AHEAD + 2][CELLS];
    memset(from, 0, sizeof from);
    from[0][w->b.from] = 1;
    dark_cells(w, m, 2, 0, wide, dark[0]);
    dark[0][w->b.from] = 1;
    for (int s = 0; s < AHEAD; s++) {
        dark_cells(w, m, 2, (s + 1) * HOP_T + late * (s < 4 ? s : 4) / 4, wide, dark[s + 1]);
        for (int c = 0; c < CELLS; c++) {
            if (!from[s][c]) continue;
            for (int d = 0; d <= D_LEFT; d++) {
                int to = d ? dir_step(c, d) : c;
                if (to < 0 || w->g.solid[to] || w->g.creak[to] || from[s + 1][to] || !dark[s + 1][to] || !dark[s][to]) continue;
                from[s + 1][to] = (uint8_t)(d + 1);
            }
        }
        for (int c = 0; c < CELLS; c++) {
            if (!goals[c] || !from[s + 1][c]) continue;
            for (int q = s + 1, at = c; q > 0; q--) {
                int d = from[q][at] - 1;
                m->plan[q - 1] = (uint8_t)d;
                if (d) at = dir_step(at, d > 2 ? d - 2 : d + 2);
            }
            m->n = s + 1, m->at = 0;
            return 1;
        }
    }
    return 0;
}

/* in the alarm: the way to the window, round the guards if there is one */
static void flee(const world *w, bot_mem *m, int level, input *in)
{
    uint8_t dist[CELLS];
    int c = w->b.from, best = 0, most = 1 << 20, near = 44;
    if (w->t < SKILL[level].fright) return;
    if (w->b.state != B_IDLE) return;
    if (!dice(m, level ? 30 : 6)) { m->sleep = 4 + dice(m, 12); return; }
    if (!level && dice(m, 3)) near = 24;
    flood(&w->g, w->g.exit, 1, dist);
    dist[w->g.exit] = w->grille ? 9 : 0;
    for (int d = D_UP; d <= D_LEFT; d++) {
        int to = dir_step(c, d), cost;
        if (to < 0 || w->g.solid[to] > C_LOW) continue;
        cost = dist[to] * 10;
        for (int i = 0; i < w->nw; i++) {
            const watcher *v = &w->w[i];
            int dx = v->x - (to % GW * CELL + CELL / 2), dy = v->y - (to / GW * CELL + CELL / 2), far = isqrt(dx * dx + dy * dy);
            if (v->kind != WK_GUARD && v->kind != WK_LANTERN) continue;
            if (v->mode == M_NET && v->t >= NET_T && v->t < NET_T + NET_REST - 10) continue;
            if (far < near) cost += (near - far) * (w->t < ALARM_T * 3 / 4 ? 3 + level : 1);
        }
        if (cost < most) most = cost, best = d;
    }
    in->dir = in->press = best;
    if (best && !w->b.wait && level) {
        int to = flap_to(&w->g, c, best);
        if (dist[to] + 3 <= dist[c]) in->press = best, in->flap = 1;
    }
}

/* the eye is open over him: to the nearest dark cell */
static int dodge(const world *w, const bot_mem *m, int level)
{
    uint8_t dark[CELLS], dist[CELLS];
    int best = 0, most = 255;
    dark_cells(w, m, level, 12, 2, dark);
    for (int d = D_UP; d <= D_LEFT; d++) {
        int to = dir_step(w->b.from, d);
        if (to < 0 || w->g.solid[to]) continue;
        flood(&w->g, to, 0, dist);
        for (int c = 0; c < CELLS; c++) if (dark[c] && c != w->b.from && dist[c] < most) most = dist[c], best = d;
    }
    return best;
}

/* a person's next hop: D_NONE to wait */
static int person(const world *w, bot_mem *m, int level)
{
    uint8_t dark[3][CELLS], dist[CELLS], flat[CELLS];
    int c = w->b.from, pace = SKILL[level].pace, goal = w->g.exit, most = 1000, best = D_NONE, all = m->greedy && w->moon > w->moon_all / 3;
    if (dice(m, 100) < SKILL[level].slip) return D_UP + dice(m, 4);
    for (int k = 0; k < 3; k++) dark_cells(w, m, level, k * pace, 3, dark[k]);
    grid g = w->g;                                      /* what he walks round: light, and boards that creak once he knows them */
    for (int i = 0; i < CELLS; i++) if (!dark[0][i] || (level && g.creak[i])) g.solid[i] = C_TALL;
    flood(&w->g, c, 0, flat);
    flood(&g, c, 0, dist);
    for (int i = 0; i < w->g.loots; i++) {
        int to = w->g.loot[i], far = dist[to] < 255 ? dist[to] : flat[to] + 20;
        if (!(w->got >> i & 1) && (all || !i) && far < most) most = far, goal = to;
    }
    flood(&g, goal, 0, dist);
    if (dist[c] == 255) flood(&w->g, goal, 0, dist);
    for (int d = D_UP; d <= D_LEFT; d++) {
        int to = dir_step(c, d);
        if (to >= 0 && !w->g.solid[to] && dist[to] < dist[c]) best = d;
    }
    if (dice(m, 100) < SKILL[level].careless) return best;
    int to = best ? dir_step(c, best) : c;
    if (best && dark[1][to] && dark[2][to]) { m->wait = 0; return best; }
    m->wait += pace;
    if (dark[1][c] && dark[2][c]) {                     /* it is dark here: there is time */
        if (m->wait < SKILL[level].patience) return D_NONE;
        m->wait = 0;
        return best;
    }
    for (int d = D_UP; d <= D_LEFT; d++) {              /* light comes this way: aside */
        int n = dir_step(c, d);
        if (n >= 0 && !w->g.solid[n] && dark[0][n] && dark[1][n] && dark[2][n]) return d;
    }
    return D_NONE;
}

void bot_decide(const world *w, bot_mem *m, int level, uint32_t seed, input *in)
{
    enum { WIDE = 6, WRONG = 11, SLIP = 70, BLIND = 40 };       /* the very good one: px of light it keeps clear of, frames it is wrong, slips: 1 in ... */
    memset(in, 0, sizeof *in);
    if (!m->rng) m->rng = seed * 2654435761u | 1;
    if (w->phase != PH_PLAY && w->phase != PH_ALARM) {
        m->n = m->at = m->wait = 0;
        m->sleep = level == 2 ? 6 : SKILL[level].look + dice(m, 60);
        m->known = 0, m->greedy = level || dice(m, 2);
        for (int i = 0; i < 4; i++) if (dice(m, 100) < SKILL[level].knows) m->known |= 1 << i;
        return;
    }
    if (w->phase == PH_PLAY && level < 2) {
        if (w->t % SEC == 0) for (int i = 0; i < 4; i++) if (dice(m, 100) < SKILL[level].learn) m->known |= 1 << i;
        if (w->seen > SKILL[level].lag) {
            if (w->b.state == B_IDLE) in->dir = in->press = dodge(w, m, level), m->sleep = 0;
            return;
        }
    }
    if (m->sleep > 0) { m->sleep--; return; }
    if (w->phase == PH_ALARM) { m->n = 0; flee(w, m, level, in); return; }
    if (w->b.state != B_IDLE) return;                   /* (it presses anew at each landing: a frame a hop is lost) */
    if (level < 2) {
        in->dir = in->press = person(w, m, level);
        m->sleep = SKILL[level].pace - (in->dir ? HOP_T : 1) + dice(m, 5);
        return;
    }
    if (m->at >= m->n) {
        uint8_t goals[CELLS] = {0}, dist[CELLS];
        int left = 0;
        for (int i = 0; i < w->g.loots; i++) if (!(w->got >> i & 1)) goals[w->g.loot[i]] = 1, left++;
        if (!left) goals[w->g.exit] = 1;
        m->n = m->at = 0;
        int late = dice(m, 2 * WRONG + 1) - WRONG;
        if (!dice(m, BLIND)) {                          /* does not look: straight at the nearest */
            int c = w->b.from, goal = w->g.exit, most = 255;
            flood(&w->g, c, 0, dist);
            for (int i = 0; i < CELLS; i++) if (goals[i] && dist[i] < most) most = dist[i], goal = i;
            flood(&w->g, goal, 0, dist);
            while (c != goal && m->n < 7) {
                int d = D_UP;
                while (d < D_LEFT && (dir_step(c, d) < 0 || dist[dir_step(c, d)] >= dist[c])) d++;
                m->plan[m->n++] = (uint8_t)d;
                c = dir_step(c, d);
            }
        } else if (!look(w, m, goals, WIDE, late) && !look(w, m, goals, 1, late)) {
            goals[w->g.exit] |= (uint8_t)world_open(w);
            if (!look(w, m, goals, 1, late)) { m->sleep = 30; return; }
        }
    }
    if (!dice(m, SLIP)) { m->sleep = 3 + dice(m, 8); if (dice(m, 5) > 1) m->n = 0; return; }
    in->dir = in->press = m->plan[m->at++];
    if (!in->dir) m->sleep = HOP_T - 1;
}
