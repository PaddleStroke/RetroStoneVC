/*
 * Firefly Lasso: the players of the test hook (--opt bot=N, tests/test_rules.c). They only see what a player sees and only
 * steer, with the D-pad's eight ways or with a finger: choose some fireflies, fly round them, look for the next ones.
 * Level 0 is a first-time player (the nearest ones, crooked circles, slow to look up), 1 a good one, 2 a greedy one
 * (up to three swarms in one loop, the rose one with them).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/fireflylasso/LICENSE.
 */
#include "game.h"
#include <string.h>

#define PX(v) ((int)((v) / Q8_ONE))
#define ROSE_BIT (1 << MAX_SWARMS)
static int len(int x, int y) { return isqrt32((uint32_t)(x * x + y * y)); }
static int hash(int a, int b)                   /* a hand that shakes: the same one for the same moment */
{
    uint32_t h = (uint32_t)(a * 7919 + b * 104729);
    h ^= h >> 13, h *= 0x5bd1e995u, h ^= h >> 15;
    return (int)(h & 0xffff);
}

/* the circle round the fireflies of these swarms: how many they are */
static int round_them(const world *w, int set, int *cx, int *cy, int *r)
{
    int n = 0, x0 = 9999, x1 = 0, y0 = 9999, y1 = 0, far = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < MAX_FLIES; i++) {
            const firefly *f = &w->f[i];
            if ((f->state != FF_FREE && f->state != FF_IN) || !(set & (f->rose ? ROSE_BIT : 1 << f->swarm))) continue;
            int x = PX(f->x), y = PX(f->y);
            if (pass) {
                int d = len(x - *cx, y - *cy);
                if (d > far) far = d;
                continue;
            }
            n++;
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
            *cx = (x0 + x1) / 2, *cy = (y0 + y1) / 2;
        }
    *r = far + 13 < 24 ? 24 : far + 13;
    return n;
}

static void choose(const world *w, int player, int level, bot_mem *m)
{
    const hero *h = &w->p[player];
    int hx = PX(h->x), hy = PX(h->y), best = -1, items = MAX_SWARMS + 1;
    m->on = 0;
    for (int a = 0; a < items; a++)
        for (int k = 0; k < (level == 2 ? items * items : 1); k++) {        /* one swarm, or up to three */
            int b = level == 2 ? k % items : a, c = level == 2 ? k / items : a;
            if (level == 2 && (c < b || b < a)) continue;
            int set = 1 << a | 1 << b | 1 << c, cx, cy, r, n = round_them(w, set, &cx, &cy, &r);
            if (!n || r > (level < 2 ? 90 : 50)) continue;
            int d = len(cx - hx, cy - hy) - r, way = (d < 0 ? -d : d) + r * 7 + 60, rose = (set & ROSE_BIT) && n > 1 ? 2 : 1;
            int v = level == 0 ? 100000 / (way + 40) : n * 300000 / way;
            if (level && h->light > LIGHT_MAX / 3) v = n * (n + 1) / 2 * rose * 300000 / way;
            if (level && way * 100 / 190 > h->light / (LIGHT_MAX / light_life(w) + 1) * 3 / 4) v /= 4;    /* too far for the light left */
            if (level && w->td.state != TD_OFF && cy > w->h - 60) v = v * 2 / 3;
            for (int p = 0; p < w->players; p++)        /* the other one is there already */
                if (p != player && len(cx - PX(w->p[p].x), cy - PX(w->p[p].y)) < r + 20) v /= 3;
            if (v > best) best = v, m->on = set, m->cx = cx, m->cy = cy, m->r = r;
        }
    if (!m->on) return;
    int cross = (m->cx - hx) * isin(h->a) / 64 - (m->cy - hy) * icos(h->a) / 64;
    m->dir = cross > 0 ? -1 : 1;                        /* the way it flies already */
    m->t = 0;
    m->rose = hash(w->t, player) % 100;
}

void bot_decide(const world *w, int player, int level, int finger, bot_mem *m, input *in)
{
    const hero *h = &w->p[player];
    int hx = PX(h->x), hy = PX(h->y);
    memset(in, 0, sizeof *in);
    if (h->out || h->dizzy || w->phase != PH_PLAY) { m->on = 0; return; }
    if (m->wait > 0) { m->wait--; return; }
    if (!m->on) choose(w, player, level, m);
    if (!m->on) return;
    int cx, cy, r, n = round_them(w, m->on, &cx, &cy, &r);
    if (!n || ++m->t > (level ? 330 : 420)) {           /* caught, or a bad try */
        m->on = 0;
        m->wait = level == 0 ? 26 + hash(w->t, player) % 50 : level == 1 ? 8 + hash(w->t, player) % 14 : 2;
        return;
    }
    if (level == 0) r = r * (82 + m->rose * 45 / 100) / 100 + 4;
    int a = iatan2(hy - cy, hx - cx), lead = 9000 + (len(hx - cx, hy - cy) > r + 24 ? 3000 : 0);
    int to = a + m->dir * lead, tx = cx + r * icos(to) / 16384, ty = cy + r * isin(to) / 16384;
    int shake = level == 0 ? 24 : level == 1 ? 6 : 0;
    if (shake) tx += hash(w->t / 24, player) % shake - shake / 2, ty += hash(w->t / 24, player + 5) % shake - shake / 2;
    if (level)
        for (int i = 0; i < MAX_WASPS; i++) {           /* round the wasps */
            const wasp *s = &w->ws[i];
            int dx = hx - PX(s->x), dy = hy - PX(s->y), d = len(dx, dy);
            if (s->state != WS_FLY || d > 28 || !d || h->safe) continue;
            tx = hx + dx * 40 / d, ty = hy + dy * 40 / d;
        }
    tx = tx < 8 ? 8 : tx > w->w - 8 ? w->w - 8 : tx, ty = ty < 8 ? 8 : ty > w->h - 8 ? w->h - 8 : ty;
    if (finger) { in->go = 1, in->tx = tx, in->ty = ty; return; }
    int way = (iatan2(ty - hy, tx - hx) + 4096) >> 13 & 7;
    static const int8_t dx[8] = {1, 1, 0, -1, -1, -1, 0, 1}, dy[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    in->dx = dx[way], in->dy = dy[way];
}
