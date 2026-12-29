/*
 * Crooked Sky's rules (gravitywells.h): whole numbers only.
 * A step: every body pulls the probe by pull / distance squared (the moon by that less its value at its ring, so that it
 * fades to nothing there), then the probe moves by its speed. Divisions round towards zero, never a shift of a negative
 * number: a flight in a sky turned half round is the same flight turned half round, exactly.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "games/gravitywells.h"

#include <stdio.h>
#include <string.h>

#include "games/gravitywells_skies.h"

#define TENTH (GW_ONE / 10)                     /* (rounded down: a tenth in a position; the same for all) */
#define V_LEAST (GW_ONE / 4)                    /* the speed at no power, and what full power adds: units a step */
#define V_MORE (GW_ONE * 2 / 5)
#define MOON_PULL 420

/* ---- numbers ----------------------------------------------------------------------------------------------------- */
int64_t gw_root(uint64_t v)                     /* the square root, rounded down */
{
    if (v < 4) return v > 0;
    int k = (63 - __builtin_clzll(v)) / 2;
    uint64_t r = ((v >> k) + ((uint64_t)2 << k)) / 3;   /* a sixteenth off at most; each step squares that */
    r = (r + v / r) / 2;
    r = (r + v / r) / 2;
    r = (r + v / r) / 2;
    while (r * r > v) r--;                      /* (Newton's steps end on it or just above) */
    return (int64_t)r;
}

void gw_trig(int ang, int *c, int *s)
{
    ang = (ang % 3600 + 3600) % 3600;
    int quarter = ang / 900, a = ang % 900, swap = a > 450;
    if (swap) a = 900 - a;
    const int64_t one = 1 << 28;
    int64_t x = (int64_t)a * 843314857 / 1800;  /* radians: pi at 1 << 28 is 843314857 */
    int64_t x2 = x * x / one;
    int64_t sn = one - x2 / 72, cs = one - x2 / 56;   /* the two series, from their last terms */
    sn = one - x2 * sn / one / 42;
    sn = one - x2 * sn / one / 20;
    sn = one - x2 * sn / one / 6;
    sn = x * sn / one;
    cs = one - x2 * cs / one / 30;
    cs = one - x2 * cs / one / 12;
    cs = one - x2 * cs / one / 2;
    if (swap) { int64_t t = sn; sn = cs; cs = t; }
    static const int CX[4] = {1, 0, -1, 0}, SX[4] = {0, 1, 0, -1};
    *c = (int)(cs * CX[quarter] - sn * SX[quarter]);
    *s = (int)(cs * SX[quarter] + sn * CX[quarter]);
}

/* ---- the skies --------------------------------------------------------------------------------------------------- */
int gw_skies(int variant) { return (int)SKY_N[variant < 0 || variant >= GW_VARIANTS ? 0 : variant]; }

/* a ready-made sky (its first half; the other half is the same turned round); mirror: left and right changed over */
void gw_sky_make(gw_sky *s, int variant, int i, int mirror)
{
    variant = variant < 0 || variant >= GW_VARIANTS ? 0 : variant;
    const sky_line *k = &SKY[variant][i % (int)SKY_N[variant]];
    memset(s, 0, sizeof *s);
    s->st[0][0] = k->st;
    s->st[0][1] = SKY_STATION_Y;
    for (int j = 0; j < SKY_HALF && k->b[j].r; j++) {
        gw_body b = k->b[j];
        s->b[s->n++] = b;
        if (b.x == GW_W * 5 && b.y == GW_H * 5) continue;   /* the one in the middle is its own other half */
        b.x = (int16_t)(GW_W * 10 - b.x);
        b.y = (int16_t)(GW_H * 10 - b.y);
        b.look = (uint8_t)(b.look + SKY_LOOKS);
        s->b[s->n++] = b;
    }
    s->moon[0] = k->moon[0];
    s->moon[1] = k->moon[1];
    if (mirror) {
        for (int j = 0; j < s->n; j++) s->b[j].x = (int16_t)(GW_W * 10 - s->b[j].x);
        s->st[0][0] = GW_W * 10 - s->st[0][0];
        s->moon[0] = GW_W * 10 - s->moon[0];
    }
    s->st[1][0] = GW_W * 10 - s->st[0][0];
    s->st[1][1] = GW_H * 10 - s->st[0][1];
}

int gw_moon_ok(const gw_sky *s, int x, int y)
{
    if (x < GW_MOON_R || y < GW_MOON_R || x > GW_W * 10 - GW_MOON_R || y > GW_H * 10 - GW_MOON_R) return 0;
    for (int i = 0; i < 2; i++) {
        int dx = x - s->st[i][0], dy = y - s->st[i][1];
        if (dx * dx + dy * dy < GW_CLEAR * GW_CLEAR) return 0;
    }
    for (int i = 0; i < s->n; i++) {
        int dx = x - s->b[i].x, dy = y - s->b[i].y, d = s->b[i].r + GW_MOON_R + 5;
        if (dx * dx + dy * dy < d * d) return 0;
    }
    return 1;
}

/* ---- the flight -------------------------------------------------------------------------------------------------- */
void gw_launch(gw_probe *p, const gw_sky *s, int who, int ang, int pow)
{
    int c, n;
    gw_trig(ang, &c, &n);
    const int64_t one = 1 << 28, v = V_LEAST + (int64_t)V_MORE * pow / GW_POW;
    /* from the middle of the sky: turned half round, the same numbers with the other sign */
    p->x = (int64_t)(s->st[who][0] - GW_W * 5) * GW_ONE / 10 + (int64_t)GW_MUZZLE * GW_ONE / 10 * c / one;
    p->y = (int64_t)(s->st[who][1] - GW_H * 5) * GW_ONE / 10 + (int64_t)GW_MUZZLE * GW_ONE / 10 * n / one;
    p->vx = v * c / one;
    p->vy = v * n / one;
    p->step = 0;
    p->from = who;
    p->away = 0;
}

/* a body's pull on the probe, and is it in it? reach (tenths, 0: none): the ring where the pull ends */
static inline int pull_by(const gw_probe *p, int bx, int by, int r, int pull, int reach, int64_t *ax, int64_t *ay)
{
    int64_t dx = (int64_t)(bx - GW_W * 5) * GW_ONE / 10 - p->x, dy = (int64_t)(by - GW_H * 5) * GW_ONE / 10 - p->y;
    uint64_t d2 = (uint64_t)(dx * dx) + (uint64_t)(dy * dy);
    int64_t rr = (int64_t)r * TENTH;
    if (d2 <= (uint64_t)(rr * rr)) return 1;
    if (reach && d2 >= (uint64_t)((int64_t)reach * TENTH) * (uint64_t)((int64_t)reach * TENTH)) return 0;
    int64_t d = gw_root(d2), sq = (int64_t)(d2 / GW_ONE);   /* the distance; its square */
    const int64_t m = (int64_t)pull * GW_ONE / 1000 * GW_ONE;
    int64_t a = m / sq;
    if (reach) a -= m / ((int64_t)reach * reach * (GW_ONE / 100));
    *ax += a * dx / d;
    *ay += a * dy / d;
    return 0;
}

int gw_step(gw_probe *p, const gw_sky *s, int halo, gw_flight *f)
{
    int64_t ax = 0, ay = 0;
    int end = -1, what = 0;
    if (!p->step) f->near = 9999;
    for (int i = 0; i < s->n; i++)
        if (pull_by(p, s->b[i].x, s->b[i].y, s->b[i].r, s->b[i].pull, 0, &ax, &ay)) { end = GW_CRASH; what = i; }
    if (pull_by(p, s->moon[0], s->moon[1], GW_MOON_R, MOON_PULL, GW_REACH, &ax, &ay)) end = GW_ON_MOON;
    for (int i = 0; i < 2 && end < 0; i++) {
        int64_t dx = ((int64_t)(s->st[i][0] - GW_W * 5) * GW_ONE / 10 - p->x) / TENTH;
        int64_t dy = ((int64_t)(s->st[i][1] - GW_H * 5) * GW_ONE / 10 - p->y) / TENTH;
        int64_t d2 = dx * dx + dy * dy, h = halo;
        if (i == p->from) {                     /* its own station: once it has been well away from it */
            if (d2 > (h + 40) * (h + 40)) p->away = 1;
            if (!p->away) continue;
        } else if (d2 < (int64_t)f->near * f->near) f->near = (int)gw_root((uint64_t)d2);
        if (d2 <= h * h) { end = GW_HIT; what = i; }
    }
    p->vx += ax;
    p->vy += ay;
    if (end < 0) {
        const int64_t w = (int64_t)GW_W * GW_ONE / 2, h = (int64_t)GW_H * GW_ONE / 2;
        if (p->x < -w || p->x > w || p->y < -h || p->y > h) end = GW_LOST;
        else if (p->step >= GW_STEPS) end = GW_BURNT;
    }
    if (end >= 0) {
        f->end = end;
        f->what = what;
        f->steps = p->step;
        return 1;
    }
    p->x += p->vx;
    p->y += p->vy;
    p->step++;
    return 0;
}

void gw_fly(const gw_sky *s, int who, int ang, int pow, int halo, gw_flight *f, int16_t (*path)[2], int cap)
{
    gw_probe p;
    gw_launch(&p, s, who, ang, pow);
    for (;;) {
        if (path && p.step < cap) {
            path[p.step][0] = (int16_t)((p.x + (int64_t)GW_W * GW_ONE / 2) / (GW_ONE / 64));
            path[p.step][1] = (int16_t)((p.y + (int64_t)GW_H * GW_ONE / 2) / (GW_ONE / 64));
        }
        if (gw_step(&p, s, halo, f)) return;
    }
}

/* ---- the rounds -------------------------------------------------------------------------------------------------- */
static uint32_t mix(uint32_t a)
{
    a ^= a >> 16; a *= 0x7feb352du;
    a ^= a >> 15; a *= 0x846ca68bu;
    return a ^ a >> 16;
}

static void next_sky(gw_pos *p)                 /* the round's sky: never one twice in a game */
{
    int n = gw_skies(p->variant);               /* (a power of two: every odd stride goes through them all) */
    int at = (int)(mix(p->seed) % (uint32_t)n), by = (int)(mix(p->seed + 7) % 16) * 2 + 1;
    gw_sky_make(&p->sky, p->variant, (at + by * p->round) % n, (int)(mix(p->seed + 100 + (uint32_t)p->round) & 1));
    p->ply = p->moons = 0;
    memset(p->aim, 0, sizeof p->aim);
}

void gw_new(gw_pos *p, int variant, uint32_t seed)
{
    memset(p, 0, sizeof *p);
    p->variant = variant < 0 || variant >= GW_VARIANTS ? 0 : variant;
    p->goal = p->variant ? 3 : 2;
    p->seed = seed;
    next_sky(p);
}

static void round_over(gw_pos *p, int winner)   /* -1: nobody's */
{
    p->round++;
    if (winner >= 0) {
        p->won[winner]++;
        p->first = !winner;
    } else p->first = !p->first;
    if (winner >= 0 && p->won[winner] >= p->goal) p->status = winner ? GW_WIN1 : GW_WIN0;
    else if (p->round >= GW_ROUNDS) p->status = p->won[0] > p->won[1] ? GW_WIN0 : p->won[1] > p->won[0] ? GW_WIN1 : GW_DRAW;
    if (p->status != GW_PLAY) return;
    next_sky(p);
    p->turn = p->first;
}

static void turn_over(gw_pos *p)
{
    p->turn ^= 1;
    if (++p->ply >= GW_ROUND_MAX) round_over(p, -1);
}

int gw_shoot(gw_pos *p, int ang, int pow, gw_flight *f)
{
    gw_flight o;
    if (p->status != GW_PLAY || gw_moon_turn(p) || ang < 0 || ang >= 3600 || pow < 1 || pow > GW_POW) return 0;
    if (!f) f = &o;
    gw_fly(&p->sky, p->turn, ang, pow, gw_halo(p), f, NULL, 0);
    p->aim[p->turn][0] = ang;
    p->aim[p->turn][1] = pow;
    if (f->end == GW_HIT) round_over(p, !f->what);
    else turn_over(p);
    return 1;
}

int gw_place(gw_pos *p, int x, int y)
{
    if (p->status != GW_PLAY || !gw_moon_turn(p)) return 0;
    if ((x != p->sky.moon[0] || y != p->sky.moon[1]) && !gw_moon_ok(&p->sky, x, y)) return 0;
    p->sky.moon[0] = x;
    p->sky.moon[1] = y;
    p->moons++;
    turn_over(p);
    return 1;
}

/* ---- the notation ------------------------------------------------------------------------------------------------ */
static int number(const char **s)               /* -1: none, or too long */
{
    int v = 0, n = 0;
    for (; **s >= '0' && **s <= '9' && n < 5; (*s)++, n++) v = v * 10 + **s - '0';
    return n && n < 5 ? v : -1;
}

int gw_parse(const char *s, gw_move *m, int *len)
{
    const char *at = s;
    int moon = *at == 'm';
    at += moon;
    int a = number(&at);
    if (a < 0 || *at != ':') return 0;
    at++;
    int b = number(&at);
    if (b < 0 || (*at && *at != ' ')) return 0;
    *m = (gw_move){(int16_t)moon, (int16_t)a, (int16_t)b};
    if (len) *len = (int)(at - s);
    return 1;
}

void gw_name(gw_move m, char *out, int cap)
{
    if (cap > 0) snprintf(out, (size_t)cap, "%s%d:%d", m.moon ? "m" : "", m.a, m.b);
}

int gw_play(gw_pos *p, gw_move m, gw_flight *f)
{
    return m.moon ? gw_place(p, m.a, m.b) : gw_shoot(p, m.a, m.b, f);
}

void gw_game_new(gw_game *g, int variant, uint32_t seed)
{
    memset(g, 0, sizeof *g);
    gw_new(&g->p, variant, seed);
    g->begin = g->p;
}

int gw_game_play(gw_game *g, gw_move m, gw_flight *f)
{
    int round = g->p.round;
    if (g->ply >= GW_HIST || !gw_play(&g->p, m, f)) return 0;
    g->move[g->ply++] = m;
    if (g->p.round != round && g->p.status == GW_PLAY) {   /* (the last round's trails stay to be seen) */
        g->since = g->ply;
        g->begin = g->p;
    }
    return 1;
}
