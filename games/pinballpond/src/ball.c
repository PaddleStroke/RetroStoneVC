/*
 * Pinball Pond: the balls and the flippers. Integers only (Q16), SUB small steps a frame: the same game on every machine.
 * A step moves a ball by 3/4 px at most and its radius is 6: it can't go through a wall. Every shape is a line with round
 * ends (a circle is a line of no length): the ball is pushed out along the line from the nearest point to its centre.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE.
 */
#include "game.h"
#include "table.h"

int32_t fx_mul(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 16); }

uint32_t isqrt64(uint64_t v)
{
    uint64_t r = 0, bit = (uint64_t)1 << 46;            /* (enough for a square of 2^47: 180 px in Q16) */
    while (bit > v) bit >>= 2;
    for (; bit; bit >>= 2) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
    }
    return (uint32_t)r;
}

/* a shape the ball may touch */
typedef struct shape {
    int32_t x, y, len, r;
    int32_t ux, uy;                             /* Q14 */
} shape;
/* where it touches: the normal (Q14), how deep, how far along the shape */
typedef struct touch { int32_t nx, ny, deep, at; } touch;

static int touches(const ball *b, const shape *s, touch *o)
{
    int32_t dx = b->x - s->x, dy = b->y - s->y, at = 0;
    if (s->len) {
        at = (int32_t)(((int64_t)dx * s->ux + (int64_t)dy * s->uy) >> 14);
        at = at < 0 ? 0 : at > s->len ? s->len : at;
        dx -= (int32_t)(((int64_t)at * s->ux) >> 14);
        dy -= (int32_t)(((int64_t)at * s->uy) >> 14);
    }
    int32_t rr = BALL_R * ONE + s->r;
    if (dx >= rr || dx <= -rr || dy >= rr || dy <= -rr) return 0;
    uint64_t d2 = (uint64_t)((int64_t)dx * dx + (int64_t)dy * dy);
    if (d2 >= (uint64_t)((int64_t)rr * rr)) return 0;
    int32_t d = (int32_t)isqrt64(d2);
    if (d < ONE / 16) return 0;                 /* (its centre on the line: it can't get there) */
    o->nx = (int32_t)((int64_t)dx * 16384 / d);
    o->ny = (int32_t)((int64_t)dy * 16384 / d);
    o->deep = rr - d;
    o->at = at;
    return 1;
}

static int32_t dot14(int32_t x, int32_t y, int32_t nx, int32_t ny)
{
    return (int32_t)(((int64_t)x * nx + (int64_t)y * ny) >> 14);
}

static void push(ball *b, int32_t nx, int32_t ny, int32_t by)
{
    b->x += (int32_t)(((int64_t)by * nx) >> 14);
    b->y += (int32_t)(((int64_t)by * ny) >> 14);
}

static void cap_speed(ball *b)
{
    int64_t v2 = (int64_t)b->vx * b->vx + (int64_t)b->vy * b->vy;
    if (v2 <= (int64_t)SPEED_MAX * SPEED_MAX) return;
    int32_t v = (int32_t)isqrt64((uint64_t)v2);
    b->vx = (int32_t)((int64_t)b->vx * SPEED_MAX / v);
    b->vy = (int32_t)((int64_t)b->vy * SPEED_MAX / v);
}

/* The bounce off something that moves at (sx, sy) there. Returns the speed the ball came in with (0: it was leaving).
 * bounce: the part given back; kick: the least it leaves with; rub: the part of the speed along it that is lost. */
static int32_t bounce(ball *b, const touch *o, int32_t sx, int32_t sy, int32_t give, int32_t kick, int32_t rub)
{
    push(b, o->nx, o->ny, o->deep);
    int32_t rx = b->vx - sx, ry = b->vy - sy, vn = dot14(rx, ry, o->nx, o->ny);
    if (vn >= 0) return 0;
    int32_t out = -vn > BOUNCE_REST ? fx_mul(-vn, give) : 0;
    if (kick > out) out = kick;
    int32_t dv = out - vn;
    b->vx += (int32_t)(((int64_t)dv * o->nx) >> 14);
    b->vy += (int32_t)(((int64_t)dv * o->ny) >> 14);
    if (rub) {
        int32_t vt = dot14(rx, ry, -o->ny, o->nx), lost = fx_mul(vt, rub);
        b->vx -= (int32_t)(((int64_t)lost * -o->ny) >> 14);
        b->vy -= (int32_t)(((int64_t)lost * o->nx) >> 14);
    }
    cap_speed(b);
    return -vn;
}

/* ---- the flippers -------------------------------------------------------------------------------------------------- */
/* side 0 the left one, 1 the right one; turn: the steps it has just turned (up: positive) */
static void hit_flipper(world *w, ball *b, int side, int turn)
{
    int m = side ? -1 : 1, i = w->flip[side];
    shape s = {(side ? 2 * TABLE_MID - FLIP_X : FLIP_X) * ONE, FLIP_Y * ONE, FLIP_LEN * ONE, FLIP_R0 * ONE,
               m * FLIP_DIR[i][0], FLIP_DIR[i][1]};
    if (b->y < (FLIP_Y - 40) * ONE || b->y > (FLIP_Y + 40) * ONE) return;
    /* it gets thinner towards its tip: its radius where the ball is */
    int32_t at = dot14(b->x - s.x, b->y - s.y, s.ux, s.uy);
    at = at < 0 ? 0 : at > s.len ? s.len : at;
    s.r = FLIP_R0 * ONE - (FLIP_R0 - FLIP_R1) * (at / FLIP_LEN);
    touch o;
    if (!touches(b, &s, &o)) return;
    int32_t sx = 0, sy = 0;
    if (turn) {         /* the speed of its surface there: across the arm, px per frame */
        int32_t v = m * (int32_t)(((int64_t)o.at * FLIP_TURN * turn * SUB) >> 16);
        if (turn > 0) v = (int32_t)((int64_t)v * w->force[side] / 256);
        sx = (int32_t)(((int64_t)v * s.uy) >> 14);
        sy = -(int32_t)(((int64_t)v * s.ux) >> 14);
    }
    int32_t hard = bounce(b, &o, sx, sy, turn > 0 ? 0 : BOUNCE_FLIP, 0, turn > 0 ? GRIP : 0);
    if (!turn) b->on = 1;
    else if (turn > 0) b->shot = 2;
    if (!turn && hard > PX(1.5)) on_hit(w, b, HIT_WALL, 0, hard);
}

static int turn_flipper(world *w, int side, int step)
{
    int was = w->flip[side];
    if (w->up[side]) {                          /* a tired one takes its time */
        w->climb[side] += w->force[side];
        if (w->climb[side] >= 256) w->climb[side] -= 256, w->flip[side] += was < FLIP_STEPS ? FLIP_UP_RATE : 0;
    }
    else if (was > 0 && step % FLIP_DOWN_DIV == 0) w->flip[side]--;
    return w->flip[side] - was;
}

/* ---- the rest of the table ------------------------------------------------------------------------------------------- */
static void hit_segment(world *w, ball *b, const segment *g)
{
    shape s = {g->x, g->y, g->len, g->r, g->ux, g->uy};
    touch o;
    if (!touches(b, &s, &o)) return;
    int32_t give = BOUNCE_WALL, kick = 0;
    if (g->kind == SEG_GATE) {
        /* one way: a wall only for a ball that is in the field already (its centre under the arch) and comes back */
        if (o.at <= 0 || o.at >= g->len) return;
        if (((int64_t)o.nx * g->uy - (int64_t)o.ny * g->ux) < 0) return;
        if (dot14(b->vx, b->vy, o.nx, o.ny) >= 0) return;
        if (o.deep > ONE / 2) o.deep = ONE / 2;         /* (gently: it may be halfway through) */
    }
    if (g->kind == SEG_POST) give = BOUNCE_POST;
    if (g->kind == SEG_SLING_L || g->kind == SEG_SLING_R) {
        give = BOUNCE_POST;
        if (o.at > ONE * 3 && o.at < g->len - ONE * 3 && dot14(b->vx, b->vy, o.nx, o.ny) < -SLING_HIT &&
            (g->kind == SEG_SLING_L) == (o.nx > 0)) kick = KICK_SLING;
    }
    int32_t hard = bounce(b, &o, 0, 0, give, kick, 0);
    if (g->kind == SEG_GUIDE) b->on = 1;
    if (hard <= BOUNCE_REST) return;
    b->vx -= fx_mul(b->vx, RUB) / 2, b->vy -= fx_mul(b->vy, RUB) / 2;
    on_hit(w, b, kick ? HIT_SLING : HIT_WALL, g->kind == SEG_SLING_R, hard);
}

static void hit_round(world *w, ball *b, int32_t x, int32_t y, int r, int32_t give, int32_t kick, int what, int n)
{
    shape s = {x, y, 0, r * ONE, 0, 0};
    touch o;
    if (!touches(b, &s, &o)) return;
    int32_t hard = bounce(b, &o, 0, 0, give, kick, 0);
    if (hard) on_hit(w, b, what, n, hard);
}

static void hit_things(world *w, ball *b)
{
    const seat *s = &w->s[w->cur];
    if (b->y < 170 * ONE && b->y > 80 * ONE)
        for (int i = 0; i < 3; i++) hit_round(w, b, FROG_AT[i][0], FROG_AT[i][1], FROG_R, BOUNCE_POST, KICK_FROG, HIT_FROG, i);
    if (b->y > 185 * ONE && b->y < 230 * ONE && b->x > 140 * ONE)
        for (int i = 0; i < 3; i++)
            if (!(s->berries >> i & 1)) hit_round(w, b, BERRY_AT[i][0], BERRY_AT[i][1], BERRY_R, BOUNCE_POST, 0, HIT_BERRY, i);
    if (s->phase <= Q_HERON && b->y > 155 * ONE && b->y < 215 * ONE) {
        shape h = {w->heron_x * 256, HERON_Y0 * ONE, (HERON_Y1 - HERON_Y0) * ONE, HERON_R * ONE, 0, 16384};
        touch o;
        if (touches(b, &h, &o)) {
            int32_t hard = bounce(b, &o, 0, 0, BOUNCE_POST, heron_awake(w) ? KICK_HERON : 0, 0);
            if (hard > BOUNCE_REST) on_hit(w, b, HIT_HERON, 0, hard);
        }
    }
}

/* two balls: the speeds along the line between them change hands */
static void hit_ball(ball *a, ball *b)
{
    shape s = {a->x, a->y, 0, BALL_R * ONE, 0, 0};
    touch o;
    if (!touches(b, &s, &o)) return;
    push(b, o.nx, o.ny, o.deep / 2);
    push(a, o.nx, o.ny, -o.deep / 2);
    int32_t v = dot14(b->vx - a->vx, b->vy - a->vy, o.nx, o.ny);
    if (v >= 0) return;
    v = v * 15 / 16;
    int32_t ix = (int32_t)(((int64_t)v * o.nx) >> 14), iy = (int32_t)(((int64_t)v * o.ny) >> 14);
    b->vx -= ix, b->vy -= iy;
    a->vx += ix, a->vy += iy;
}

/* A shot that leaves a flipper towards a lane's mouth, a little beside it, is bent halfway to its middle: the fingers are
 * right within a frame or two, the screen shows no more. The same for the middle while the quest's goal is there: the heron
 * that walks, its whirlpool. Never towards anything else, never from far. */
static void help_shot(const world *w, ball *b)
{
    int phase = w->s[w->cur].phase, goal = phase == Q_HERON ? w->heron_x / 256 : POOL_X;
    int mouth[4] = {17, LOG_X, 199, goal}, mouths = phase == Q_HERON || phase == Q_POOL ? 4 : 3;
    if (!b->shot || --b->shot) return;
    if (b->vy > -PX(6) || b->y > 410 * ONE || b->y < 300 * ONE) return;
    int32_t t = (b->y - 206 * ONE) / (-b->vy / 256);            /* Q8 frames */
    t += t / 12;                                                /* (gravity slows it on the way) */
    int32_t x = b->x + (int32_t)(((int64_t)b->vx * t) >> 8);
    for (int i = 0; i < mouths; i++) {
        int32_t e = mouth[i] * ONE - x;
        int32_t r = i < 3 ? HELP_R : HELP_GOAL_R;
        if (e > r || e < -r) continue;
        b->vx += (int32_t)((int64_t)fx_mul(e, i < 3 ? HELP : HELP_GOAL) * 256 / t);
        return;
    }
}

static int rolling(const ball *b) { return b->state == B_PLAY || b->state == B_SPIT; }

void balls_step(world *w)
{
    uint8_t near[BALLS][SEGMENTS];
    int n[BALLS] = {0};
    for (int k = 0; k < BALLS; k++) {           /* the walls it can reach in this frame */
        ball *b = &w->b[k];
        int x = b->x / ONE, y = b->y / ONE, m = BALL_R + SPEED_MAX / ONE + 3;
        if (!rolling(b)) continue;
        for (int i = 0; i < SEGMENTS; i++)
            if (x + m >= SEG[i].x0 && x - m <= SEG[i].x1 && y + m >= SEG[i].y0 && y - m <= SEG[i].y1) near[k][n[k]++] = (uint8_t)i;
        b->vx -= b->vx >> DRAG_SHIFT, b->vy -= b->vy >> DRAG_SHIFT;
        if (b->on) b->vx -= fx_mul(b->vx, ROLL), b->vy -= fx_mul(b->vy, ROLL);
        b->on = 0;
        help_shot(w, b);
        b->roll_x += b->vx, b->roll_y += b->vy;
    }
    for (int step = 0; step < SUB; step++) {
        int turn[2] = {turn_flipper(w, 0, step), turn_flipper(w, 1, step)};
        for (int k = 0; k < BALLS; k++) {
            ball *b = &w->b[k];
            if (!rolling(b)) continue;
            b->vy += GRAVITY / SUB;
            b->x += b->vx / SUB, b->y += b->vy / SUB;
            for (int j = 0; j < k; j++)
                if (rolling(&w->b[j])) hit_ball(&w->b[j], b);
            hit_things(w, b);
            if (b->state == B_PLAY)
                for (int f = 0; f < 2; f++) hit_flipper(w, b, f, turn[f]);
            for (int i = 0; i < n[k]; i++) hit_segment(w, b, &SEG[near[k][i]]);
            if (step % 4 == 3) on_look(w, b);
        }
    }
}
