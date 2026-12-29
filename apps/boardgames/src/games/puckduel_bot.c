/*
 * Ember Puck's bot: a hand like a person's. It never knows where the puck is, only where it was: it looks every so
 * often, understands what it saw as long after, and goes on from there in its head (straight lines, the bounces off
 * the sides if it is good enough). Its hand has a top speed and weight; it waits a little beside the right spot,
 * shoots a little beside its aim, and now and then a shot catches it out. The levels are only those numbers.
 *
 * All of it runs inside the match's steps (pd_brain, called by pd_step), from the match's own random numbers: a match
 * kept goes on as it would have. The shell's worker (bots.h) has one thing to say: which level the seat plays ("b1m").
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * In the bot's frame its goal is at the bottom (seat 1 sees the table turned round).
 */
#include <math.h>
#include <stdio.h>

#include "ai.h"
#include "bots.h"
#include "games/puckduel.h"

#define DT (1.0f / PD_HZ)
#define TOUCH (PD_MALLET + PD_PUCK)
#define RAD 0.01745329f

const pd_skill pd_skills[3] = {
    {.see = 0.170f, .move = 900, .strike = 1250, .pull = 7000, .aim = 15, .miss = 130, .daze = 0.28f, .bank = 0.05f,
     .bounces = 0},
    {.see = 0.110f, .move = 1500, .strike = 2000, .pull = 13000, .aim = 8, .miss = 85, .daze = 0.15f, .bank = 0.25f,
     .bounces = 1},
    {.see = 0.065f, .move = 2400, .strike = 3100, .pull = 26000, .aim = 3.5f, .miss = 48, .daze = 0.06f, .bank = 0.45f,
     .bounces = 2},
};

static float clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

/* x folded back between the sides, as the bounces would */
static float fold(float x, int bounces)
{
    float lo = PD_PUCK, w = PD_W - 2 * PD_PUCK;
    if (!bounces) return clamp(x, lo, lo + w);
    float u = fmodf(x - lo, 2 * w);
    if (u < 0) u += 2 * w;
    return lo + (u > w ? 2 * w - u : u);
}

/* a new shot to play: its errors drawn */
static void new_shot(pd_pos *p, pd_mind *b, const pd_skill *s)
{
    b->miss = (pd_rnd(p) + pd_rnd(p) - 1) * s->miss * (1 + (float)p->heat / 5);   /* a hot puck: nerves */
    b->tilt = (pd_rnd(p) + pd_rnd(p) - 1) * s->aim * RAD;
    b->aim = (2 * pd_rnd(p) - 1) * (PD_GOAL - PD_PUCK) * 0.8f;
    b->bank = pd_rnd(p) < s->bank ? (pd_rnd(p) < 0.5f ? -1 : 1) : 0;
}

/* where to send the puck from (x, y): the other goal, straight or off a side, clear of the bumpers if it can */
static void aim_at(const pd_pos *p, const pd_mind *b, const pd_skill *s, int seat, float x, float y, float *dx,
                   float *dy)
{
    const pd_mallet *o = &p->m[!seat];
    float gx = pd_goal_x(p, !seat), mx = seat ? PD_W - o->x : o->x, my = seat ? PD_H - o->y : o->y;
    float best = -1e9f, to = 0, half = PD_H / 2;
    if (seat) gx = PD_W - gx;
    for (int k = -1; k <= 1; k++) {
        float tx = (k < 0 ? 2 * PD_PUCK - gx : k > 0 ? 2 * (PD_W - PD_PUCK) - gx : gx) + b->aim;
        float good = k == b->bank ? 130 : 0, bx, by;
        if (s->bounces > 1)                     /* the way the other mallet is furthest from */
            good += fabsf(fold(x + (tx - x) * (y - my) / fmaxf(y, 1), 1) - mx);
        for (int i = 0; y > half && pd_bumper(p->table, i, &bx, &by); i++) {
            float off = fabsf(fold(x + (tx - x) * (y - half) / y, 1) - bx), need = PD_BUMPER + PD_PUCK + 45;
            if (off < need) good -= 300 + 4 * (need - off);
        }
        if (good > best) best = good, to = tx;
    }
    if (best < -200) to = x + (PD_W / 2 - x) * y / fmaxf(y - half, 60);   /* all shut: between the two */
    float a = atan2f(to - x, y) + b->tilt;      /* from straight ahead */
    *dx = sinf(a);
    *dy = -cosf(a);
}

void pd_think(pd_game *g, int seat, const pd_skill *s)
{
    pd_pos *p = &g->p;
    pd_mind *b = &p->b[seat];
    pd_mallet *m = &p->m[seat];
    float f = seat ? -1 : 1, x = seat ? PD_W - m->x : m->x, y = seat ? PD_H - m->y : m->y;
    float home = seat ? PD_W - pd_goal_x(p, seat) : pd_goal_x(p, seat), top = s->move, tx, ty;
    int look = (int)(s->see * PD_HZ);

    if (--b->next <= 0) {                       /* the last look understood, a new one */
        float was = b->svy;
        b->sx = b->nx, b->sy = b->ny, b->svx = b->nvx, b->svy = b->nvy;
        b->age = look;
        b->nx = seat ? PD_W - p->px : p->px;
        b->ny = seat ? PD_H - p->py : p->py;
        b->nvx = f * p->pvx;
        b->nvy = f * p->pvy;
        b->next = look + (int)(pd_rand(p) % (unsigned)(look / 3 + 1));
        if (b->svy > 250 && was <= 250) {       /* it comes back: a new shot */
            new_shot(p, b, s);
            if (pd_rnd(p) < s->daze) b->late = (int)((0.18f + 0.2f * pd_rnd(p)) * PD_HZ);
        }
    }
    b->age++;
    float t = (float)b->age * DT, qx = fold(b->sx + b->svx * t, s->bounces > 0), qy = b->sy + b->svy * t;
    if (p->table == PD_HILL && s->bounces) qy += 0.5f * 500 * pd_slope(b->sy) * t * t;
    float vy = b->svy, v = hypotf(b->svx, b->svy);
    qy = clamp(qy, PD_PUCK, PD_H - PD_PUCK);
    int on = p->phase == PD_PLAY, mine = qy > PD_H / 2 - 25;

    float sway = 34 * sinf((float)p->clock * DT * 1.7f + (float)seat * 2);
    tx = home + clamp((qx - home) * 0.35f, -110, 110) + sway;
    ty = PD_H - 210;
    /* leaning on a puck that has nowhere to go: a step back, so that it comes off the wall */
    float gap = hypotf(p->px - m->x, p->py - m->y) - TOUCH;
    b->stuck = on && gap < 14 ? b->stuck + 1 : 0;
    if (b->stuck > PD_HZ / 3) b->off = PD_HZ / 2, b->stuck = 0;
    if (!on) {                                  /* a goal, the lamps: it goes home */
        top *= 0.6f;
    } else if (b->late > 0) {                   /* caught out: it stays */
        b->late--;
        tx = x, ty = y;
    } else if (b->off > 0) {
        b->off--;
        ty = PD_H - 330;
    } else if (vy > 330 && qy < y - 60 && (!mine || v > 900)) {
        /* it comes: in its way, on the line between */
        float line = PD_H - (s->bounces > 1 ? 240 : 190), in = (line - TOUCH * 0.7f - qy) / vy;
        float at = in > 0 ? fold(qx + b->svx * in, s->bounces > 0) : qx;
        tx = clamp(at, home - PD_GOAL - 60, home + PD_GOAL + 60) + b->miss;
        ty = line;
    } else if (mine) {
        float dx, dy, bx = qx - x, by = qy - y, d = hypotf(bx, by);
        aim_at(p, b, s, seat, qx, qy, &dx, &dy);
        if (qy < y + 25) {                      /* before it: behind the puck, then through it */
            float back = TOUCH + 75, sx = clamp(qx - dx * back, PD_MALLET, PD_W - PD_MALLET);
            float sy = fminf(qy - dy * back, PD_H - PD_MALLET);
            float along = d > 1 ? (bx * dx + by * dy) / d : 1;
            if (along > 0.955f && d < 2.6f * back) {
                tx = qx + dx * 110, ty = qy + dy * 110;
                top = s->strike;
            } else tx = sx, ty = sy;
        } else {                                /* it got past: round it, then between it and the goal */
            float gx = home - qx, gy = PD_H + 40 - qy, l = hypotf(gx, gy), side = x < qx ? -1 : 1;
            tx = qx + gx / l * (TOUCH + 30);
            ty = qy + gy / l * (TOUCH + 30);
            if (fabsf(x - qx) < TOUCH + 15 && y < qy + 60) {
                if (qx + side * (TOUCH + 35) < PD_MALLET || qx + side * (TOUCH + 35) > PD_W - PD_MALLET) side = -side;
                tx = qx + side * (TOUCH + 45);
                ty = y < qy - TOUCH ? y : qy;
            }
        }
    }
    /* the hand: towards there, no faster than it can, nor turning on the spot */
    float ex = tx - x, ey = ty - y, e = hypotf(ex, ey), want = fminf(top, e * 14);
    float wx = e > 1 ? ex / e * want : 0, wy = e > 1 ? ey / e * want : 0;
    float cx = wx - b->hvx, cy = wy - b->hvy, c = hypotf(cx, cy), most = s->pull * DT;
    if (c > most) cx *= most / c, cy *= most / c;
    b->hvx += cx;
    b->hvy += cy;
    m->tx = m->x + f * b->hvx * DT / PD_FOLLOW;
    m->ty = m->y + f * b->hvy * DT / PD_FOLLOW;
}

void pd_brain(pd_game *g, int seat)
{
    int l = g->p.b[seat & 1].level;
    pd_think(g, seat & 1, &pd_skills[l < 0 ? 0 : l > 2 ? 2 : l]);
}

static int think(int seat, int level, char *move, int cap)
{
    if (seat < 0 || seat > 1) return 0;
    snprintf(move, (size_t)cap, "b%d%c", seat, level <= AI_EASY ? 'e' : level >= AI_HARD ? 'h' : 'm');
    return !ai_cancelled();
}

static const bot puckduel_bot = {.think = think, .actor = puckduel_unknown, .play = puckduel_show, .realtime = 1};
REGISTER_BOT(puckduel, &puckduel_bot)
