/*
 * Elephant Breeze: the test hook's elephants (--opt bot=N, botlevel=0..3), the proof that every garden can be done and the
 * balance's measure (tests/test_rules.c). They look for a way through the garden, then blow the bubble along it as a
 * person does: they look only every so often, foresee what a breath will do for less than a second, misjudge its length,
 * their finger lands beside the place they mean, and they start to move late. Level 3 has none of these faults.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/elephantbreeze/LICENSE.
 */
#include "game.h"
#include <string.h>

/* frames between two looks, frames before a decision is carried out, how far beside (px), how wrong a breath's length
 * (per cent), the room it wants to thorns and bees (px), how many passengers it goes for (per cent), how often it does not
 * choose the best place (cost) */
static const struct { int look, late, off, wrong, room, greed, mood; } skill[BOT_LEVELS] = {
    {30, 15, 18, 45, 8, 60, 40}, {22, 11, 11, 30, 9, 90, 18}, {15, 8, 6, 18, 8, 100, 6}, {10, 0, 0, 0, 4, 100, 0}};
#define WANT_ROOM(level) ((level) == 3 ? 4 : 6)      /* (the exact hand dares the narrow ways) */

static int iabs(int v) { return v < 0 ? -v : v; }
static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* ---- the way: how far each place of the garden is from the goal, on an 8-px grid ------------------------------------------- */
#define GW 76
#define GH 22
#define FAR 30000
#define WAYS 4
static struct { int key[7], used; int16_t cost[GW * GH]; } ways[WAYS];     /* a cache, rebuilt the same (state_audit.txt) */
static int16_t *cost = ways[0].cost;
static int uses;

static int node_x(int x0, int k) { return x0 - 16 + (k % GW) * 8 + 4; }
static int node_y(int k) { return TOP_Y + (k / GW) * 8 + 4; }

/* the plot, the goal, the bubble's radius, the room it wants round it */
static void find_way(const world *w, const plot *g, int gx, int gy, int r, int room)
{
    static int16_t queue[GW * GH];
    static uint8_t in[GW * GH], toll[GW * GH];
    int k7[7] = {g->n, g->id, g->x0, gx, gy, r, room}, head = 0, n = 0, old = 0;
    uses++;
    for (int i = 0; i < WAYS; i++) {
        if (ways[i].used && !memcmp(k7, ways[i].key, sizeof k7)) { ways[i].used = uses; cost = ways[i].cost; return; }
        if (ways[i].used < ways[old].used) old = i;
    }
    cost = ways[old].cost;
    ways[old].used = uses;
    memcpy(ways[old].key, k7, sizeof k7);
    for (int k = 0; k < GW * GH; k++) {
        int x = node_x(g->x0, k), y = node_y(k);
        cost[k] = FAR;
        toll[k] = 0;
        in[k] = 0;
        if (y < TOP_Y + r - 3 || y + r > GROUND_Y - 6 || touches(w, x, y, r, '*') || touches(w, x, y, r - 1, '#')) { toll[k] = 255; continue; }
        toll[k] = 4;
        if (touches(w, x, y, r + room, '*')) toll[k] += 24;
        if (touches(w, x, y, r + room + 6, '*')) toll[k] += 10;
        if (touches(w, x, y, r + room + 13, '*')) toll[k] += 5;
        if (y > GROUND_Y - 50) toll[k] += (uint8_t)((y - GROUND_Y + 50) / 4);
        char c = world_cell(w, x / CELL, (y - TOP_Y) / CELL);
        if (c == '<' || c == 'v') toll[k] += 5;
        for (int i = 0; i < g->bees; i++) {
            const bee *b = &g->b[i];
            if (x > b->ax - r - 6 && x < b->bx + r + 6 && y > b->ay - r - 6 && y < b->by + r + 6) toll[k] += 6;
        }
    }
    for (int k = 0; k < GW * GH; k++) {
        int dx = node_x(g->x0, k) - gx, dy = node_y(k) - gy;
        if (toll[k] == 255 || (gy ? iabs(dx) > 8 || iabs(dy) > 8 : dx < 8 || dx > 16)) continue;
        cost[k] = 1;
        queue[n++] = (int16_t)k;
        in[k] = 1;
    }
    while (n) {                                         /* (a ring of the grid's size: every place is in it once) */
        int k = queue[head], cx = k % GW, cy = k / GW;
        head = (head + 1) % (GW * GH);
        n--;
        in[k] = 0;
        for (int d = 0; d < 9; d++) {
            int x = cx + d % 3 - 1, y = cy + d / 3 - 1, j = y * GW + x;
            if (d == 4 || x < 0 || x >= GW || y < 0 || y >= GH || toll[j] == 255) continue;
            int c = cost[k] + toll[j] * (d & 1 ? 2 : 3) * (d == 1 ? 4 : d < 3 ? 3 : 2) / 2;      /* down is slow: it only sinks */
            if (c >= cost[j]) continue;
            cost[j] = (int16_t)c;
            if (in[j]) continue;
            in[j] = 1;
            queue[(head + n++) % (GW * GH)] = (int16_t)j;
        }
    }
}

static int node_at(const plot *g, int x, int y)
{
    int best = -1, bd = 1 << 30, cx = (x - g->x0 + 16) / 8, cy = (y - TOP_Y) / 8;
    for (int j = cy - 3; j <= cy + 3; j++)
        for (int i = cx - 3; i <= cx + 3; i++) {
            if (i < 0 || i >= GW || j < 0 || j >= GH || cost[j * GW + i] >= FAR) continue;
            int k = j * GW + i, dx = node_x(g->x0, k) - x, dy = node_y(k) - y, d = dx * dx + dy * dy;
            if (d < bd) bd = d, best = k;
        }
    return best;
}

int bot_way(const world *w, int gx, int gy, int r)
{
    const plot *g = &w->g[w->n % PLOTS];
    find_way(w, g, gx, gy, r, WANT_ROOM(3));
    return node_at(g, (int)(w->bx / Q), (int)(w->by / Q)) >= 0;
}

/* the next passenger worth the way there and on to the gate, -1: the gate */
static int choose(bot *b, const world *w, const plot *g, int level)
{
    int r = world_radius(w), best = -1, x = (int)(w->bx / Q);
    if (b->skip_n != g->n) {
        b->skip_n = g->n;
        b->skip = 0;
        for (int i = 0; i < g->passes; i++)
            if (rs_rng_range(&b->rng, 100) >= skill[level].greed) b->skip |= 1 << i;
    }
    if (w->fresh < 9 * SEC) return -1;
    for (int i = 0; i < g->passes; i++) {
        const passenger *p = &g->p[i];
        if (p->state != PS_WAIT || (b->skip >> i & 1)) continue;
        if (best < 0 || iabs(p->x - x) < iabs(g->p[best].x - x)) best = i;
    }
    if (best >= 0 && !bot_way(w, g->p[best].x, g->p[best].y, r)) { b->skip |= 1 << best; best = -1; }
    return best;
}

/* the hand: the finger goes to b->at and stays there until the breath is over */
static void hand(int *puff, int at, const world *w, int player, int pad, input *in)
{
    int d = (int)(w->cam / Q) + at - (int)(w->e[player].x / Q), near = iabs(d) <= ARRIVE;
    memset(in, 0, sizeof *in);
    if (pad) {
        in->dx = d > 7 ? 1 : d < -7 ? -1 : 0;
        in->blow = near && *puff > 0;
    } else {
        in->go = !near || *puff > 0;
        in->at = at;
    }
    if (near && *puff > 0) --*puff;
}

/* what a plan leads to: the hand goes on as it does until the new plan reaches it, then the elephant goes to that column
 * and blows for so long. Smaller is better */
typedef struct plan { int at, puff, frames, room, pad; } plan;
static int try_plan(const bot *b, const world *now, const plot *g, int player, const plan *p)
{
    world w = *now;
    input in[MAX_PLAYERS] = {{0}};
    int n = w.n, near = 0, goal = b->goal, puff = b->puff, puff2 = p->puff;
    for (int f = -b->wait; f < p->frames; f++) {
        if (f < 0) hand(&puff, b->at, &w, player, p->pad, &in[player]);
        else hand(&puff2, p->at, &w, player, p->pad, &in[player]);
        if (w.players > 1) in[!player].blow = now->e[!player].blow > 0;     /* the other one goes on as it does */
        world_step(&w, in);
        if (w.over_t) return 20000 - f * 60;
        if (w.n != n || (goal >= 0 && g->p[goal].state != w.g[n % PLOTS].p[goal].state)) return f * 2 - 400;
        if ((f & 7) == 7) {
            int x = (int)(w.bx / Q), y = (int)(w.by / Q), r = world_radius(&w);
            if (touches(&w, x, y, r + p->room, '*') || y + r > GROUND_Y - 8) near += 16;
            for (int i = 0; i < g->bees; i++) {
                const bee *e = &w.g[n % PLOTS].b[i];
                int dx = e->x - x, dy = e->y - y, k = r + BEE_R + p->room + 3;
                if (dx * dx + dy * dy < k * k) near += 20;
            }
        }
    }
    int x1 = 0, y1 = 0;
    for (int e = 0; e < 40; e++) {                      /* and could it be held there? straight under it, blowing */
        memset(&in[player], 0, sizeof in[player]);
        in[player].go = 1;
        in[player].at = clamp((int)((w.bx - w.cam) / Q), ELE_LEFT, ELE_RIGHT);
        if (e == 12) x1 = (int)(w.bx / Q), y1 = (int)(w.by / Q);
        world_step(&w, in);
        if (w.over_t) return 9000 - e * 60;
        if (w.n != n) return p->frames * 2 - 300;
    }
    int k = node_at(g, x1, y1);
    return near + (k < 0 ? 4000 : cost[k]);
}

static void look(bot *b, const world *w, int player, int level, int pad)
{
    static const int8_t place[] = {-88, -66, -48, -32, -18, -6, 6, 18, 32, 48, 66, 88};
    static const int8_t length[] = {0, 7, 16, 30, 50};
    const plot *g = &w->g[w->n % PLOTS];
    int x = (int)((w->bx - w->cam) / Q), r = world_radius(w), best = 1 << 30;
    plan p = {0, 0, b->style & 1 ? 75 : 50, b->style & 2 ? 1 : skill[level].room, pad};
    b->goal = choose(b, w, g, level);
    b->wait = skill[level].late;
    if (b->goal >= 0) find_way(w, g, g->p[b->goal].x, g->p[b->goal].y, r, WANT_ROOM(level));
    else find_way(w, g, g->x0 + g->w, 0, r, WANT_ROOM(level));
    for (int i = 0; i < (int)sizeof place; i++)
        for (int k = 0; k < (int)sizeof length; k++) {
            p.at = x + place[i], p.puff = length[k];
            if (p.at < ELE_LEFT || p.at > ELE_RIGHT) continue;
            int v = try_plan(b, w, g, player, &p);
            if (skill[level].mood) v += rs_rng_range(&b->rng, skill[level].mood);
            if (v < best) best = v, b->at2 = p.at, b->puff2 = p.puff;
        }
    b->puff2 += b->puff2 * (rs_rng_range(&b->rng, 2 * skill[level].wrong + 1) - skill[level].wrong) / 100;
    b->at2 = clamp(b->at2 + rs_rng_range(&b->rng, 2 * skill[level].off + 1) - skill[level].off, ELE_LEFT, ELE_RIGHT);
    b->next = w->t + skill[level].look + (level < 3 ? rs_rng_range(&b->rng, 5) : 0);
}

void bot_decide(bot *b, const world *w, int player, int level, int pad, input *in)
{
    level = clamp(level, 0, BOT_LEVELS - 1);
    memset(in, 0, sizeof *in);
    if (!b->seeded) {
        int style = b->style;
        memset(b, 0, sizeof *b);
        rs_rng_seed(&b->rng, w->seed * 31 + 77 + (uint32_t)player);
        b->style = style;
        b->seeded = 1;
        b->skip_n = -1;
        b->wait = -1;
    }
    if (w->phase != PH_FLY) {
        b->next = w->t + skill[level].late + 1;
        b->puff = 0, b->wait = -1;
        b->at = clamp((int)((w->e[player].x - w->cam) / Q), ELE_LEFT, ELE_RIGHT);
        return;
    }
    if (w->t >= b->next) look(b, w, player, level, pad);
    if (b->wait == 0) b->at = b->at2, b->puff = b->puff2;
    if (b->wait >= 0) b->wait--;
    hand(&b->puff, b->at, w, player, pad, in);
}
