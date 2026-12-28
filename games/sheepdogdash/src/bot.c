/*
 * Sheepdog Dash: the players of the test hook (--opt bot=N, tests/test_rules.c). They only see what a player sees and only
 * run and bark: gather the sheep that strays, then push the flock from behind toward the gate, going round it.
 * Level 0 is a first-time player (aims badly, runs through the flock, barks too much), 1 a good one, 2 a very good one.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/sheepdogdash/LICENSE.
 */
#include "game.h"
#include <string.h>

static int len(int x, int y) { return isqrt32((uint32_t)(x * x + y * y)); }
static int hash(int a, int b)                   /* a hand that shakes: the same one for the same moment */
{
    uint32_t h = (uint32_t)(a * 7919 + b * 104729);
    h ^= h >> 13, h *= 0x5bd1e995u, h ^= h >> 15;
    return (int)(h & 0xffff);
}

void bot_decide(const world *w, int player, int level, input *in)
{
    const dog *d = &w->d[player];
    int dx = (int)(d->x / Q8_ONE), dy = (int)(d->y / Q8_ONE), n = 0, cx = 0, cy = 0;
    memset(in, 0, sizeof *in);
    if (w->phase != PH_PLAY) return;
    for (int i = 0; i < MAX_SHEEP; i++) {
        const sheep *s = &w->s[i];
        if (s->state != SS_FIELD || s->stray) continue;
        n++, cx += (int)(s->x / Q8_ONE), cy += (int)(s->y / Q8_ONE);
    }
    if (n) cx /= n, cy /= n;
    /* the sheep farthest from the others */
    int far = -1, fd = 0, fx = 0, fy = 0, nervous = 0, late = w->time < w->f.time * 2 / 5;
    for (int i = 0; i < MAX_SHEEP; i++) {
        const sheep *s = &w->s[i];
        if (s->state != SS_FIELD || (n && s->black && s->stray)) continue;         /* (the black one: last, alone) */
        int x = (int)(s->x / Q8_ONE), y = (int)(s->y / Q8_ONE);
        if (s->alert && len(x - dx, y - dy) < BARK_R) nervous++;
        if (!n) { far = i, fx = x, fy = y, cx = x, cy = y; continue; }
        int k = len(x - cx, y - cy);
        if (k > fd && !(late && s->stray)) fd = k, far = i, fx = x, fy = y;
    }
    if (!n && far < 0) return;
    if (!n) n = 1, fd = 0;
    int spread = 20 + 7 * isqrt32((uint32_t)n), gx = w->f.gate_x, gy = -4, tx, ty, ax, ay, back, drive = 0;
    if (level == 0) spread += 14;
    if (fd > spread && !late && !(level == 0 && len(cx - gx, cy - gy) < 70)) {
        int mine = 1, my = len(fx - dx, fy - dy);       /* the nearest dog fetches it, the others wait behind the flock */
        for (int p = 0; p < w->players; p++)
            if (p != player && len(fx - (int)(w->d[p].x / Q8_ONE), fy - (int)(w->d[p].y / Q8_ONE)) < my) mine = 0;
        if (mine) {
            ax = fx - cx, ay = fy - cy, back = 30;      /* behind it: it runs home */
            cx = fx, cy = fy;
            spread = 10;
        } else {
            ax = cx - gx, ay = cy - gy, back = spread + 60;
            fd = spread;
        }
    } else {
        ax = cx - gx, ay = cy - gy;                     /* behind the flock, on the line to the gate */
        back = (fd < spread ? fd : spread) + (level == 2 ? 22 : 26);
        drive = 1;
    }
    int l = len(ax, ay);
    if (!l) l = 1;
    tx = cx + ax * back / l, ty = cy + ay * back / l;
    if (w->players > 1 && drive) {                      /* side by side */
        int side = (2 * player - w->players + 1) * 16;
        tx += -ay * side / l, ty += ax * side / l;
    }
    /* the fox takes one: after it */
    if (level && w->fx.state == FX_CARRY && player == 0) tx = (int)(w->fx.x / Q8_ONE), ty = (int)(w->fx.y / Q8_ONE), drive = 0;
    if (level) {                           /* round the sheep, not through them */
        int ux = dx - cx, uy = dy - cy, vx = tx - cx, vy = ty - cy, lu = len(ux, uy), lv = len(vx, vy);
        int dot = ux * vx + uy * vy, cross = ux * vy - uy * vx;
        if (lu && lv && dot * 10 < lu * lv * 7) {
            int r = (drive ? (fd < spread ? fd : spread) : 10) + 50, c = 181, s = cross < 0 ? -181 : 181;
            tx = cx + (ux * c - uy * s) / 256 * r / lu;
            ty = cy + (ux * s + uy * c) / 256 * r / lu;
        }
    }
    int shake = level == 0 ? 44 : level == 1 ? 16 : 4, tick = w->t / (level == 0 ? 34 : 20);
    tx += hash(tick, player) % (shake + 1) - shake / 2;
    ty += hash(tick, player + 9) % (shake + 1) - shake / 2;
    if (tx < 4) tx = 4;
    if (ty < 4) ty = 4;
    if (tx > w->w - 4) tx = w->w - 4;
    if (ty > w->h - 4) ty = w->h - 4;
    in->go = 1;
    in->tx = tx, in->ty = ty;
    /* a tractor on its way: a good player stops the flock short of the road */
    if (level && w->f.road && drive && (w->ct.on || w->ct.wait < CART_WARN) && cy > w->f.road + 24 && cy < w->f.road + 60 && dy > cy)
        in->go = 0;
    if (level == 0) in->bark = w->t % 40 == 0 && hash(w->t, player) % 7 == 0;
    else if (drive && !nervous && w->t % w->players == player && d->bark_t > 60 && fd <= spread + 6) {
        int bx = cx - dx, by = cy - dy, wx = gx - cx, wy = gy - cy, lb = len(bx, by), lw = len(wx, wy);
        if (lb < 80 && lw < (level == 2 ? 130 : 90) && lb && lw && (bx * wx + by * wy) * 100 > lb * lw * (level == 2 ? 95 : 90))
            in->bark = 1;
    }
    if (level && w->fx.state == FX_CARRY && player == 0 && d->bark_t > 30) in->bark = len(dx - tx, dy - ty) < BARK_R - 8;
}
