/*
 * Bunny Bedlam: how the bears find their way. One search at a time runs over the garden's anchors (the top left cell of the
 * two by two a bear stands on), a slice a frame, whatever the number of bears: it starts at the bunnies and spreads
 * backwards, so that every anchor learns how far it is to the nearest one, and each bear just steps to its smallest
 * neighbour. A step costs STEP_COST, a block in the way BLOW_COST for each blow it still takes: round or through is one sum.
 * The other two: from the bears outwards (how long they need to get anywhere: the friends are afraid of that), and to the cot.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE.
 */
#include "rules.h"
#include <string.h>

const int8_t mh_dx[5] = {0, 0, 1, 0, -1}, mh_dy[5] = {0, -1, 0, 1, 0};
#define NIL 0xffff

/* the two cells a bear puts its front on when it steps to anchor a in direction dir */
static void front(int a, int dir, int *c0, int *c1)
{
    *c0 = a + (dir == 2 ? 1 : dir == 3 ? GW : 0);
    *c1 = *c0 + (dir == 1 || dir == 3 ? 1 : GW);
}

int mh_enter_block(const mh_world *w, int a, int dir)
{
    int c0, c1;
    front(a, dir, &c0, &c1);
    return w->block[c0] ? c0 : w->block[c1] ? c1 : -1;
}

static int shut(const mh_world *w, int c) { return c < 0 || c >= CELLS || SOLID(w->ground[c]) || w->block[c]; }

int mh_plugs(const mh_world *w, int c)
{
    for (int s = 1; s <= GW; s += GW - 1)
        if ((shut(w, c - s) || shut(w, c - 2 * s)) && (shut(w, c + s) || shut(w, c + 2 * s))) return 1;
    return 0;
}

int mh_shuts(const mh_world *w, int c)
{
    static const int8_t near[8] = {-1, 1, -2, 2, -GW, GW, -2 * GW, 2 * GW};
    if (w->block[c] || !mh_plugs(w, c)) return 0;
    for (int k = 0; k < 8; k++) {
        int n = c + near[k];
        if (n >= 0 && n < CELLS && w->block[n] && mh_plugs(w, n)) return 0;     /* (it is shut already) */
    }
    return 1;
}

int mh_blows(const mh_world *w, int c) { return !w->block[c] ? 0 : w->hp[c] > LOOSE_HP && !mh_plugs(w, c) ? LOOSE_HP : w->hp[c]; }

static int enter_cost(const mh_world *w, int a, int dir)
{
    int c0, c1, k = STEP_COST;
    front(a, dir, &c0, &c1);
    if (w->block[c0]) k += mh_blows(w, c0) * BLOW_COST;
    if (w->block[c1]) k += mh_blows(w, c1) * BLOW_COST;
    return k + w->crowd[a];
}

static void take(mh_search *s, int a)
{
    uint16_t n = s->next[a], p = s->prev[a];
    if (p == NIL) s->head[s->d[a] & (RING - 1)] = n;
    else s->next[p] = n;
    if (n != NIL) s->prev[n] = p;
    s->left--;
}

static void put(mh_search *s, int a, int d)
{
    if (d >= s->d[a]) return;
    if (s->d[a] != FAR) take(s, a);             /* (it was still queued: a settled one is never beaten) */
    uint16_t h = s->head[d & (RING - 1)];
    s->d[a] = (uint16_t)d;
    s->next[a] = h, s->prev[a] = NIL;
    if (h != NIL) s->prev[h] = (uint16_t)a;
    s->head[d & (RING - 1)] = (uint16_t)a;
    s->left++;
}

/* the anchors that hold a cell */
static void put_cell(mh_world *w, int c, int d)
{
    static const int back[4] = {0, 1, GW, GW + 1};
    for (int k = 0; k < 4; k++) if (c >= back[k] && w->fit[c - back[k]]) put(&w->s, c - back[k], d);
}

static void begin(mh_world *w, int which)
{
    mh_search *s = &w->s;
    memset(s->d, 0xff, sizeof s->d);
    memset(s->head, 0xff, sizeof s->head);
    s->left = s->at = 0;
    s->which = (uint8_t)which;
    memset(w->crowd, 0, sizeof w->crowd);
    if (which == F_HUNT) {
        for (int i = 0; i < w->bears; i++) {
            const mh_bear *b = &w->b[i];
            if (b->mode == M_HOME) continue;
            for (int y = b->ay - 1; y <= b->ay + 1; y++)
                for (int x = b->ax - 1; x <= b->ax + 1; x++) if (x >= 0 && y >= 0 && x < GW && y < GH) w->crowd[y * GW + x] = CROWD_COST;
        }
        for (int i = 0; i < RUNNERS; i++)
            if (w->r[i].state == R_RUN && w->bear_player != i + 1 && w->r[i].fresh < 30) put_cell(w, mh_cell(w->r[i].x, w->r[i].y), 0);
    } else if (which == F_FEAR) {
        for (int i = 0; i < w->bears; i++) {
            const mh_bear *b = &w->b[i];
            /* one that dozes, sees stars or carries somebody comes later */
            int late = b->mode == M_DOZE ? 24 : b->mode == M_DIZZY || b->mode == M_TUCK ? 10 : b->mode == M_HUH ? 4 : b->mode == M_CARRY || b->mode == M_HUG ? 16 : 0;
            if (b->mode != M_HOME) put(s, b->ay * GW + b->ax, late);
        }
        if (!w->t || w->t < 30 * SEC) put(s, DOOR_Y * GW + DOOR_X, 30);
    } else {
        for (int y = COT_Y - 1; y <= COT_Y + COT_H; y++)
            for (int x = COT_X - 1; x <= COT_X + COT_W; x++) if (!SOLID(w->ground[y * GW + x])) put_cell(w, y * GW + x, 0);
    }
}

static void done(mh_world *w)
{
    memcpy(w->field[w->s.which], w->s.d, sizeof w->s.d);
    w->hunts = (uint16_t)(w->hunts + (w->s.which == F_HUNT));
    static const uint8_t turn[6] = {F_HUNT, F_FEAR, F_HUNT, F_FEAR, F_HUNT, F_HOME};
    w->s.turn = (uint8_t)((w->s.turn + 1) % 6);
    begin(w, turn[w->s.turn]);
}

void mh_field_step(mh_world *w, int budget)
{
    mh_search *s = &w->s;
    int forward = s->which == F_FEAR;
    while (budget > 0 && s->left) {
        int a = s->head[s->at & (RING - 1)];
        if (a == NIL) { s->at++; continue; }
        int d = s->d[a];
        take(s, a);
        budget--;
        for (int k = 1; k <= 4; k++) {
            int b = forward ? a + mh_dy[k] * GW + mh_dx[k] : a - mh_dy[k] * GW - mh_dx[k];
            if (b < 0 || b >= CELLS || !w->fit[b] || s->d[b] <= d) continue;
            put(s, b, d + enter_cost(w, forward ? b : a, k));
        }
    }
    if (!s->left) done(w);
}

void mh_field_now(mh_world *w, int which)
{
    begin(w, which);
    while (w->s.which == which && w->s.left) {
        int t = w->s.turn;
        mh_field_step(w, CELLS);
        if (w->s.turn != t) break;
    }
}

void mh_field_init(mh_world *w)
{
    for (int y = 0; y < GH - 1; y++)
        for (int x = 0; x < GW - 1; x++) {
            const uint8_t *g = &w->ground[y * GW + x];
            w->fit[y * GW + x] = !SOLID(g[0]) && !SOLID(g[1]) && !SOLID(g[GW]) && !SOLID(g[GW + 1]);
        }
    for (int k = 0; k < FIELDS; k++) memset(w->field[k], 0xff, sizeof w->field[k]);
    mh_field_now(w, F_HOME);
    mh_field_now(w, F_FEAR);
    mh_field_now(w, F_HUNT);
}
