/*
 * Bunny Bedlam: the bunnies nobody plays. Every now and then one looks round (a search from its feet, only over cells where
 * it is before the bears: the field F_FEAR says when they can be there), chooses: a friend to wake, a star, or away; and runs.
 * On the way it drops a block where one is enough to shut the way behind it. The three levels differ as people do: how often
 * they look, how much they trust their luck, how often they forget to build.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE.
 */
#include "rules.h"
#include <string.h>

#define STEP_F  12              /* frames a bunny needs for a cell, and over a block */
#define CLIMB_F 29
#define LOOK    60              /* cells' distances it looks, in units of 4 frames */

#define SHUT_F  400             /* it shuts a gap behind it when a bear can be there this soon, frames */
#define GAP_V   250             /* what a gap on the way is worth to one that flees */
typedef struct skill { uint8_t look, slip, build, margin, brave, near, gaps; } skill;
static const skill skills[THINK_LEVELS] = {
    {46, 30, 20, 0, 20, 1, 40},     /* looks every 46 frames, 30 % of the time not at the best, builds 1 time in 5; near: knows */
    {28, 14, 50, 20, 45, 0, 70},    /*   only the bears close by, as the crow flies: somebody's first night */
    {15, 4, 90, 36, 70, 0, 100},
    {56, 30, 15, 0, 20, 1, 100},     /* a friend: honest, a little slow; the player's cot comes first */
};

/* how long until a bear can stand on this cell, frames */
static int fear(const mh_world *w, int c, int pace, int near)
{
    if (near) {
        int bd = 1 << 20;
        for (int i = 0; i < w->bears; i++) {
            const mh_bear *b = &w->b[i];
            int dx = c % GW * CELL + 8 - (int)(b->x / ONE), dy = c / GW * CELL + 8 - (int)(b->y / ONE);
            if (dx < 0) dx = -dx;
            if (dy < 0) dy = -dy;
            if (b->mode != M_HOME && b->mode != M_DOZE && b->mode != M_HUG && b->mode != M_CARRY && dx + dy < bd) bd = dx + dy;
        }
        return bd > 120 ? 9000 : (bd - 14) * ONE / mh_bear_v(w);
    }
    static const int back[4] = {0, 1, GW, GW + 1};
    int best = FAR;
    for (int k = 0; k < 4; k++) if (c >= back[k] && w->fit[c - back[k]] && w->field[F_FEAR][c - back[k]] < best) best = w->field[F_FEAR][c - back[k]];
    if (best > 400) best = 400;
    return best * pace / STEP_COST;
}

/* somebody else is nearer to it */
static int taken(const mh_world *w, int p, int x, int y, int t)
{
    for (int i = 0; i < RUNNERS; i++) {
        int dx = (int)(w->r[i].x / (CELL * ONE)) - x, dy = (int)(w->r[i].y / (CELL * ONE)) - y;
        if (i != p && w->r[i].state == R_RUN && w->bear_player != i + 1 && ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy)) * STEP_F < t + STEP_F) return 1;
    }
    return 0;
}

void mh_think(mh_world *w, int p, mh_input *in)
{
    static uint16_t me[CELLS], q[CELLS];        /* scratch: written before they are read, in every search */
    static uint8_t from[CELLS], gap[CELLS];
    mh_runner *r = &w->r[p];
    mh_brain *m = &w->brain[p];
    const skill *k = &skills[w->think[p] < THINK_LEVELS ? w->think[p] : THINK_LEVELS - 1];
    int here = mh_cell(r->x, r->y), pace = CELL * ONE / mh_bear_v(w), now;
    if (r->state != R_RUN) { m->n = m->at = m->wait = 0; return; }
    now = fear(w, here, pace, k->near);
    if (m->wait) m->wait--;
    if (!m->wait || (m->at >= m->n && m->wait > 6 && now < 200)) {
        int asleep = 0, best = -1, bv = 0, second = -1, head = 0, tail = 0, mode = 0;
        m->wait = (uint8_t)(k->look + mh_dice(&m->rng, k->look / 2));
        for (int i = 0; i < RUNNERS; i++) asleep += w->r[i].state == R_BED && w->bear_player != i + 1;
        if (w->think[p] == THINK_FRIEND && asleep) {    /* friends have their own fun: for the player they come soon, less so each time */
            int will = FRIEND_HELPS;
            for (int i = 0; i < (w->players ? w->players : 1); i++) if (w->r[i].state == R_BED && w->r[i].caught && will < PLAYER_HELP / w->r[i].caught) will = PLAYER_HELP / w->r[i].caught;
            if (mh_dice(&m->rng, 100) >= will) asleep = 0;
        }
        /* breadth first, a block counted by hand: near enough */
        memset(me, 0xff, sizeof me);
        me[here] = 0, from[here] = 0, gap[here] = 0, q[tail++] = (uint16_t)here;
        while (head < tail) {
            int c = q[head++], f = fear(w, c, pace, k->near), spare = f - me[c], v = 0;
            if (c != here) {
                int cx = c % GW, cy = c / GW, cot = cx >= COT_X - 1 && cx <= COT_X + COT_W && cy >= COT_Y - 1 && cy <= COT_Y + COT_H;
                if (asleep && cot && spare > FREE_T + 10 + (70 - k->brave)) v = 200000 / (me[c] + 60) * (asleep > 1 ? 2 : 1);
                if (now < 110 + k->margin && spare > 40) { int u = 400 + (spare > 400 ? 400 : spare) + (gap[c] && r->stars && k->gaps == 100 && w->think[p] != THINK_FRIEND ? GAP_V : 0) - (w->think[p] == THINK_FRIEND && taken(w, p, cx, cy, 4 * STEP_F) ? 200 : 0); if (u > v) v = u; }
                for (int i = 0; i < STARS && !v; i++)
                    if (w->star[i].kind && w->star[i].x == cx && w->star[i].y == cy && spare > 40 + k->margin && !(p && w->r[0].human && w->t < FIRST_T && cy >= 25))
                        v = 40000 * (w->star[i].kind == 2 ? 4 : 1) / (me[c] + 50) / (w->think[p] == THINK_FRIEND && taken(w, p, cx, cy, me[c]) ? 6 : 2);
                if (v > bv) bv = v, second = best, best = c, mode = cot && asleep ? 2 : 1;
            }
            if (me[c] >= LOOK * 8) continue;
            for (int d = 1; d <= 4; d++) {
                int n = c + mh_dy[d] * GW + mh_dx[d], t = me[c] + (w->block[n] ? CLIMB_F : STEP_F);
                if (SOLID(w->ground[n]) || me[n] != 0xffff) continue;
                if (fear(w, n, pace, k->near) < t + k->margin && !(now < 60 && t < 60 && fear(w, n, pace, k->near) > now)) continue;
                me[n] = (uint16_t)t, from[n] = (uint8_t)d, gap[n] = gap[c] || (c != here && mh_shuts(w, c)), q[tail++] = (uint16_t)n;
            }
        }
        if (second >= 0 && mh_dice(&m->rng, 100) < k->slip) best = second;
        m->n = m->at = 0, m->mode = (uint8_t)mode, m->cell = (uint16_t)here;
        if (best >= 0) {
            int len = 0;
            for (int c = best; c != here; c -= mh_dy[from[c]] * GW + mh_dx[from[c]]) len++;
            int at = len;
            for (int c = best; c != here; c -= mh_dy[from[c]] * GW + mh_dx[from[c]]) if (--at < 32) m->path[at] = from[c];
            m->n = (uint8_t)(len > 32 ? 32 : len);
        } else if (now < 90) {                          /* cornered: wherever they need longest */
            int bd = 0, bf = now;
            for (int d = 1; d <= 4; d++) {
                int n = here + mh_dy[d] * GW + mh_dx[d];
                if (!SOLID(w->ground[n]) && fear(w, n, pace, k->near) >= bf) bf = fear(w, n, pace, k->near), bd = d;
            }
            if (bd) m->path[0] = (uint8_t)bd, m->n = 1;
        }
    }
    if (m->at < m->n) {                                 /* along the path, from the middle of a cell to the middle of the next */
        int d = m->path[m->at], cx = (int)(r->x / ONE) % CELL - 8, cy = (int)(r->y / ONE) % CELL - 8;
        if (m->cell != here) {
            m->cell = (uint16_t)here;
            d = ++m->at < m->n ? m->path[m->at] : 0;
        }
        if (d) {
            in->dx = mh_dx[d], in->dy = mh_dy[d];
            if (mh_dx[d] && (cy > 1 || cy < -1)) in->dy = cy > 0 ? -1 : 1, in->dx = (int8_t)(cy > 4 || cy < -4 ? 0 : in->dx);
            if (mh_dy[d] && (cx > 1 || cx < -1)) in->dx = cx > 0 ? -1 : 1, in->dy = (int8_t)(cx > 4 || cx < -4 ? 0 : in->dy);
        }
    }
    if (m->at >= m->n && m->mode == 2 && !mh_near_cot(r)) {     /* the last bit to the cot */
        int x = (int)(r->x / ONE), y = (int)(r->y / ONE), tx = (COT_X * 2 + COT_W) * CELL / 2, ty = (COT_Y * 2 + COT_H) * CELL / 2;
        if (x < tx - 32 || x > tx + 32) in->dx = x < tx ? 1 : -1;
        else in->dy = y < ty ? 1 : -1;
    }
    if (!in->dx && !in->dy && now > 60 && mh_inside(w, p)) {     /* it makes room */
        static const int8_t aside[4][2] = {{-1, 0}, {1, 0}, {-1, 1}, {1, 1}};
        in->dx = aside[p][0], in->dy = aside[p][1];
    }
    /* a block behind it */
    int c = mh_build_cell(w, p);
    if (c >= 0 && c != m->back && r->moving) {
        int plug = mh_shuts(w, c), f = fear(w, c, pace, k->near);
        m->back = (uint16_t)c;
        if (f < SHUT_F && (plug || mh_dice(&m->rng, 100) >= k->gaps) && mh_dice(&m->rng, 100) < k->build) {
            if (r->stars >= MUSIC_COST && f < 110 && mh_dice(&m->rng, 2)) in->act = ACT_MUSIC;
            else if (r->stars >= BRICK_COST + 1) in->act = ACT_BRICK;
            else if (r->stars >= PILLOW_COST) in->act = ACT_PILLOW;
        } else if (f < 80 && r->stars >= MUSIC_COST && mh_dice(&m->rng, 100) < k->build) in->act = ACT_MUSIC;
        else if (f < 70 && r->stars >= PILLOW_COST && mh_dice(&m->rng, 100) < k->build && mh_dice(&m->rng, 100) >= k->gaps) in->act = ACT_PILLOW;
    } else if (c < 0) m->back = 0;
}
