/*
 * Walrus Volley: the rules (no drawing, no sound: deterministic, testable alone).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/walrusvolley/LICENSE.
 *
 * Where the ball hits a walrus decides where it goes: the belly's front sends it forward, the top of the head straight up,
 * the back behind. On the sand a touch always lifts the ball in a high, slow curve that stays on the screen; in the air it
 * is a smash, aimed over the net by itself. Three touches a side: the third always goes over.
 */
#include "game.h"
#include <string.h>

static const int pace_rung[RIVALS + 1] = PACE_RUNG;

static int64_t root64(int64_t v)
{
    int64_t r = 0;
    for (int64_t b = (int64_t)1 << 30; b; b >>= 1)
        if ((r + b) * (r + b) <= v) r += b;
    return r;
}
static int iabs(int v) { return v < 0 ? -v : v; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

int ball_side(const world *w, int x) { (void)w; return x > NET_X; }

int world_pace(const world *w)
{
    int more = w->rally * PACE_STEP + (w->rally > PACE_LONG ? (w->rally - PACE_LONG) * PACE_STEP : 0);
    return (w->ladder ? pace_rung[w->rung] : PACE_VERSUS) + (more > PACE_MORE ? PACE_MORE : more);
}

int world_beaten(const world *w)
{
    int endless = w->rung == RIVALS && w->total >= RIVALS * WIN_POINTS * POINT_PTS + POINT_PTS;  /* (a rally of some length counts as one) */
    return w->rung - w->from + endless;
}

int walrus_home(const world *w, int p)
{
    int two = 0, x;
    for (int i = 0; i < w->n; i++) two += w->h[i].side == w->h[p].side;
    x = two < 2 ? 64 : p < 2 ? 40 : 98;                 /* from the net: alone in the middle; two: one in front, one behind */
    return w->h[p].side ? NET_X + x : NET_X - x;
}

/* ---- the ball --------------------------------------------------------------------------------------------------------- */
enum { BF_WALL = 1, BF_NET = 2, BF_SAND = 4, BF_CROSS = 8 };

/* half a frame of flight; the walls and the net. The same function flies the ball and foresees its way. */
static int ball_fly(ball *b, int pace)
{
    int ev = 0, side = b->x > NET_X * Q16;
    int32_t top = NET_TOP * Q16, near = (BALL_R + NET_HW) * Q16, d;
    b->x += (int32_t)((int64_t)b->vx * pace / 512);
    b->y += (int32_t)((int64_t)b->vy * pace / 512);
    b->vy += (int32_t)((int64_t)BALL_G * pace / 512);
    if (b->x < (COURT_L + BALL_R) * Q16) { b->x = (COURT_L + BALL_R) * Q16; b->vx = -b->vx * 3 / 4; ev |= BF_WALL; }
    if (b->x > (COURT_R - BALL_R) * Q16) { b->x = (COURT_R - BALL_R) * Q16; b->vx = -b->vx * 3 / 4; ev |= BF_WALL; }
    d = b->x - NET_X * Q16;
    if (b->y > top) {
        if (d < near && d > -near) {
            b->x = NET_X * Q16 + (side ? near : -near);
            if (b->vy < 0) return ev;                   /* a rising ball slides up along the net (kind) */
            if ((b->vx < 0) == side && b->vx) {
                ev |= BF_NET;
                b->vx = -b->vx / 3;
            }
        }
    } else if (d < near && d > -near && b->y + near > top) {
        int dx = d / 256, dy = (b->y - top) / 256;      /* the tape: a round edge */
        int len = (int)root64((int64_t)dx * dx + (int64_t)dy * dy);
        if (len < near / 256 && len > 0) {
            int nx = dx * 256 / len, ny = dy * 256 / len;
            int64_t dot = ((int64_t)b->vx * nx + (int64_t)b->vy * ny) / 256;
            b->x = NET_X * Q16 + nx * (near / 256);
            b->y = top + ny * (near / 256);
            if (dot < 0) {
                int way = b->vx < 0 ? -1 : 1;
                b->vx -= (int32_t)(dot * nx * 13 / 8 / 256);
                b->vy -= (int32_t)(dot * ny * 13 / 8 / 256);
                if (b->vx * way < QF(0.5)) b->vx = way * QF(0.5);       /* it always falls on the far side (kind) */
                ev |= BF_NET;
            }
        }
    }
    if ((b->x > NET_X * Q16) != side) ev |= BF_CROSS;
    if (b->y >= (GROUND_Y - BALL_R) * Q16) { b->y = (GROUND_Y - BALL_R) * Q16; ev |= BF_SAND; }
    return ev;
}

int ball_falls(const world *w, int y, int *x, int *t)
{
    ball b = w->b;
    int pace = world_pace(w), n = 0;
    while (n < 600) {
        int ev = ball_fly(&b, pace);
        ev |= ev & BF_SAND ? 0 : ball_fly(&b, pace);
        n++;
        if ((b.vy > 0 && b.y >= y * Q16) || (ev & BF_SAND)) {
            *x = PX(b.x);
            *t = n;
            return !(ev & BF_SAND) || y >= GROUND_Y - BALL_R;
        }
    }
    *x = PX(b.x);
    *t = n;
    return 0;
}

static void landing(world *w) { ball_falls(w, GROUND_Y - BALL_R, &w->land_x, &w->land_t); }
static void new_flight(world *w) { w->flight++; landing(w); }

/* ---- a touch ------------------------------------------------------------------------------------------------------------ */
/* the ball bumped from the sand: up to BUMP_APEX, forward or back by the place that hit it (o, Q8: -256 the left edge) */
static void bump(world *w, const walrus *h, int o)
{
    ball *b = &w->b;
    int f = h->side ? -1 : 1, rise = b->y / Q16 - (BUMP_APEX + iabs(o) * BUMP_LOW / 256);
    if (rise < 24) rise = 24;
    int64_t vy = root64((int64_t)2 * BALL_G * rise * Q16);
    int t = (int)(2 * vy / BALL_G);                     /* back at this height, in frames of pace 256 */
    b->vy = (int32_t)-vy;
    b->vx = (int32_t)((int64_t)BUMP_VX * o / 256) + h->vx * BUMP_CARRY / 8;
    if (w->touches == TOUCHES) {                        /* the third touch goes over */
        int land = PX(b->x) + PX((int64_t)b->vx * t), past = (land - NET_X) * f;
        if (past < OVER_MIN) b->vx = (int32_t)((int64_t)(NET_X + f * OVER_MIN - PX(b->x)) * Q16 / t);
    }
}

/* ... from the air: a smash. The belly's front: short and steep; its middle: long and flat; behind it: a lob back. It is
 * always aimed over the net, if only just. */
static int smash(world *w, const walrus *h, int o)
{
    ball *b = &w->b;
    int f = h->side ? -1 : 1, of = o * f, bx = PX(b->x), by = PX(b->y);
    if (of < -80 && w->touches < TOUCHES) {
        bump(w, h, o);
        return 0;
    }
    if (of < 0) of = 0;
    int tx = NET_X + f * (SMASH_SHORT + (256 - of) * (SMASH_DEEP - SMASH_SHORT) / 256), dist = iabs(tx - bx);
    int32_t s = (int32_t)((int64_t)SMASH_VX * h->power / 256);
    if (dist < 24) dist = 24;
    int64_t t = (int64_t)dist * Q16 * 16 / s;           /* 1/16 frames */
    int64_t vy = ((int64_t)(GROUND_Y - BALL_R - by) * Q16 - (int64_t)BALL_G * t / 16 * t / 32) * 16 / t;
    int gap = (NET_X - bx) * f;
    if (gap > 0) {                                      /* over the tape */
        int64_t tn = (int64_t)(gap + 4) * Q16 * 16 / s, lim = NET_TOP - BALL_R - 4;
        int64_t most = ((lim - by) * Q16 - (int64_t)BALL_G * tn / 16 * tn / 32) * 16 / (tn > 0 ? tn : 1);
        if (vy > most) vy = most;
    }
    b->vx = f * s;
    b->vy = (int32_t)vy;
    if (b->vy < -QF(4.6)) b->vy = -QF(4.6);
    return 1;
}

static void touch(world *w, int p)
{
    walrus *h = &w->h[p];
    ball *b = &w->b;
    if (w->touch_side != h->side) w->touches = 0;
    w->touch_side = h->side;
    w->touches++;
    w->touch_wait = TOUCH_WAIT;
    int o = clampi((b->x - h->x) / 256 * 256 / (REACH * 256), -256, 256);
    int low = h->air && h->y > (GROUND_Y - AIR_MIN) * Q16;
    h->smash = 0;
    if (h->air && !low) h->smash = smash(w, h, o);
    else bump(w, h, o);
    h->hit_t = 0;
    w->ev |= h->smash ? EV_SMASH : EV_BUMP;
    w->ev_x = PX(b->x);
    w->smash_t = h->smash ? 0 : 1000;
    if (h->smash) w->stop = STOP_SMASH;
    new_flight(w);
}

/* ---- the match ------------------------------------------------------------------------------------------------------------ */
static void set_phase(world *w, int ph) { w->phase = ph; w->pt = 0; }

static void moods(world *w, int winner)
{
    for (int p = 0; p < w->n; p++)
        w->h[p].mood = winner < 0 ? MOOD_PLAY : w->h[p].side == winner ? MOOD_CHEER : MOOD_SAD;
}

static void serve(world *w, int side)
{
    int first = w->score[0] + w->score[1] == 0;
    w->serve = side;
    w->serve_x = NET_X + (side ? 1 : -1) * (64 - SERVE_DX);
    if (!first) w->serve_x += rs_rng_range(&w->rng, 41) - 20;
    w->rally = 0;
    w->touches = 0;
    w->touch_side = side;
    w->smash_t = 1000;
    moods(w, -1);
    w->ev |= EV_GULL;
    set_phase(w, PH_SERVE);
}

/* the walruses of rung w->rung (or of a match between friends) on the court */
static void line_up(world *w, int enter)
{
    for (int p = 0; p < w->n; p++) w->h[p].side = p & 1;        /* (walrus_home counts them) */
    for (int p = 0; p < w->n; p++) {
        walrus *h = &w->h[p];
        int human = p < w->players, keep = !enter && p == 0;
        int32_t x = h->x;
        memset(h, 0, sizeof *h);
        h->side = p & 1;
        h->rival = human ? -1 : w->ladder ? (w->rung < RIVALS ? w->rung : RIVALS - 1) : 2;
        h->legs = human ? 256 : rivals[h->rival].legs;
        h->power = human ? 256 : rivals[h->rival].power;
        h->y = GROUND_Y * Q16;
        h->x = keep ? x : walrus_home(w, p) * Q16;
        if (w->ladder && p == 1) h->x = (COURT_R + 60) * Q16;
        h->hit_t = h->land_t = 1000;
        h->ai.jump_in = -1;
    }
    w->score[0] = w->score[1] = 0;
    w->ev |= EV_ENTER;
    set_phase(w, PH_ENTER);
}

void world_init(world *w, int players, int rung, uint32_t seed)
{
    memset(w, 0, sizeof *w);
    w->players = clampi(players, 1, MAX_PLAYERS);
    w->n = w->players < 3 ? 2 : 4;
    w->ladder = w->players == 1;
    w->rung = clampi(rung, 0, RIVALS);
    w->from = w->rung;
    w->total = w->ladder ? w->rung * WIN_POINTS * POINT_PTS : 0;        /* the least the rivals below are worth */
    w->smash_t = 1000;
    rs_rng_seed(&w->rng, seed ? seed : 1);
    line_up(w, 1);
    w->ev = 0;
}

static void point(world *w, int side)
{
    int endless = w->ladder && w->rung == RIVALS;
    w->won = side;
    w->ev |= EV_POINT;
    if (!endless) w->score[side]++;
    if (w->ladder && !endless && side == 0) w->total += POINT_PTS;
    if (w->ladder && side == 1) w->ev |= EV_LOST;
    moods(w, side);
    set_phase(w, PH_POINT);
}

/* after a point: the next ball, the match's end */
static void next(world *w)
{
    if (w->ladder && w->rung == RIVALS && w->won == 1) {
        w->ev |= EV_OVER;
        set_phase(w, PH_OVER);
    } else if (w->score[0] >= WIN_POINTS || w->score[1] >= WIN_POINTS) {
        w->ev |= w->ladder && w->won == 0 ? EV_MATCH : EV_OVER;
        set_phase(w, w->ladder && w->won == 0 ? PH_MATCH : PH_OVER);
    } else {
        serve(w, !w->won);                              /* the side that lost the point gets the ball */
    }
}

static void walrus_step(world *w, int p, input in)
{
    walrus *h = &w->h[p];
    int side = h->side;
    int32_t lo = (side ? NET_X + 19 : COURT_L + 17) * Q16, hi = (side ? COURT_R - 17 : NET_X - 19) * Q16;
    int32_t to = (int32_t)((int64_t)WALK_V * h->legs / 256) * in.dx, acc = h->air ? AIR_ACC : WALK_ACC, dv = to - h->vx;
    h->vx += dv > acc ? acc : dv < -acc ? -acc : dv;
    h->x += h->vx;
    if (w->phase == PH_ENTER && w->ladder && p == 1) lo = hi = h->x;        /* the rival comes from outside */
    if (h->x < lo) { h->x = lo; h->vx = 0; }
    if (h->x > hi) { h->x = hi; h->vx = 0; }
    h->walk_t = !h->air && in.dx ? h->walk_t + 1 : 0;
    if (h->hit_t < 1000) h->hit_t++;
    if (h->land_t < 1000) h->land_t++;
    if (in.jump && !h->held) h->buffer = JUMP_BUFFER;
    else if (h->buffer) h->buffer--;
    h->held = in.jump;
    if (!h->air && h->buffer) {
        h->air = 1;
        h->air_t = h->buffer = 0;
        h->vy = -JUMP_V;
        w->ev |= EV_JUMP;
        w->ev_x = PX(h->x);
    }
    if (h->air) {
        h->air_t++;
        if (!h->held && h->air_t > 5 && h->vy < -JUMP_CUT) h->vy = -JUMP_CUT;
        h->y += h->vy;
        h->vy += JUMP_G;
        if (h->y >= GROUND_Y * Q16) {
            h->y = GROUND_Y * Q16;
            h->air = h->vy = h->land_t = 0;
            w->ev |= EV_LAND;
        }
    }
}

static void rally_step(world *w)
{
    int pace = world_pace(w);
    if (w->touch_wait) w->touch_wait--;
    if (w->smash_t < 1000) w->smash_t++;
    if (w->land_t) w->land_t--;
    for (int k = 0; k < 2; k++) {
        int ev = ball_fly(&w->b, pace);
        if (ev) w->ev_x = PX(w->b.x);
        if (ev & BF_WALL) w->ev |= EV_WALL;
        if (ev & BF_NET) w->ev |= EV_NET;
        if (ev & BF_CROSS) {
            w->rally++;
            if (w->rally > w->best_rally) w->best_rally = w->rally;
            w->touches = 0;
            w->ev |= EV_CROSS;
            if (w->ladder && w->b.x > NET_X * Q16) w->total++;
            landing(w);                                 /* (the pace has changed) */
            pace = world_pace(w);
        }
        for (int p = 0; p < w->n && !w->touch_wait; p++) {
            walrus *h = &w->h[p];
            int dx = (w->b.x - h->x) / 256, dy = (w->b.y - (h->y - BODY_CY * Q16)) / 256;
            if (iabs(dx) > REACH * 256 || iabs(dy) > REACH * 256 || dx * (int64_t)dx + dy * (int64_t)dy > (int64_t)REACH * REACH * Q16) continue;
            if (ball_side(w, PX(w->b.x)) != h->side && !h->air) continue;       /* not through the net, on the sand */
            if (w->touches >= TOUCHES && w->touch_side == h->side) continue;    /* (the net gave the third one back) */
            touch(w, p);
            break;
        }
        if (w->stop) return;
        if (ev & BF_SAND) {
            int side = ball_side(w, PX(w->b.x));
            w->ev |= EV_SAND;
            w->ev_x = PX(w->b.x);
            w->b.vy = -w->b.vy / 3;
            w->b.vx /= 3;
            point(w, !side);
            return;
        }
    }
}

void world_step(world *w, const input in[MAX_PLAYERS])
{
    static const input none = {0, 0};
    w->ev = 0;
    if (w->stop) { w->stop--; return; }
    w->t++;
    w->pt++;
    for (int p = 0; p < w->n; p++) {
        input i = in[p];
        if (w->phase == PH_POINT || w->phase == PH_MATCH || w->phase == PH_OVER) i = none;
        if (w->ladder && p == 1 && w->phase == PH_ENTER) {              /* the rival waddles in */
            int home = walrus_home(w, 1), at = PX(w->h[1].x);
            i.dx = at > home ? -1 : 0;
            i.jump = 0;
        }
        walrus_step(w, p, i);
    }
    w->b.spin += w->b.vx / 14;
    switch (w->phase) {
    case PH_ENTER:
        if (w->pt >= (w->ladder ? ENTER_T : ENTER_FAST) && (!w->ladder || PX(w->h[1].x) <= COURT_R - 17)) serve(w, 0);
        break;
    case PH_SERVE:
        w->b.x = w->serve_x * Q16;
        w->b.y = SERVE_Y * Q16;
        w->b.vx = w->b.vy = 0;
        if (w->pt >= SERVE_T) {
            w->ev |= EV_DROP;
            w->ev_x = w->serve_x;
            set_phase(w, PH_RALLY);
            new_flight(w);
        }
        break;
    case PH_RALLY:
        rally_step(w);
        break;
    case PH_POINT:                                      /* the ball rolls out */
        if (w->pt < 40 && (ball_fly(&w->b, 256) & BF_SAND) && w->b.vy > 0) { w->b.vy = -w->b.vy / 2; w->b.vx /= 2; }
        if (w->pt >= POINT_T) next(w);
        break;
    case PH_MATCH:
        if (w->pt >= MATCH_T) {
            w->rung++;
            line_up(w, 0);
        }
        break;
    default:
        break;
    }
}
