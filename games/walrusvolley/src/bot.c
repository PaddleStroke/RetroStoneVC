/*
 * Walrus Volley: the computer's walruses. The eight rivals of the ladder, and the test hook's players (--opt bot=N,
 * botlevel=0..2). They play with the rules' own inputs (left, right, jump) and a player's limits: they need time to read
 * the ball, misjudge it by some pixels, run no faster than they can, and tire in a long rally. What makes the ladder: the
 * first only push the ball back, the later ones set it up, smash, look for the empty corner and jump against yours.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/walrusvolley/LICENSE.
 */
#include "game.h"

const skill rivals[RIVALS] = {
    /* name        legs power react err smash first set aim block */
    {"PIP",        165, 160,  40,  36,   0,   0,    0,   0,   0},     /* the pup: happy when it hits it at all */
    {"OLGA",       158, 180,  25,  20,   0,   0,    0,  40,   0},     /* never in a hurry, never jumps, and knows the corners */
    {"BOSUN",      205, 190,  25,  20,  30,  10,   20,  10,   0},     /* everything over at once */
    {"SUNNY",      220, 200,  22,  19,  62,  25,   40,  10,  15},     /* loves to jump, not always in time */
    {"BASIL",      215, 200,  16,  14,  45,  10,   60,  80,  20},     /* a cook: he measures, he places */
    {"BARON",      230, 220,  13,  12,  65,  20,   75,  90,  40},     /* has all the time in the world */
    {"HILDA",      250, 262,  11,  11,  90,  45,   85,  60,  70},     /* the hammer */
    {"KING TUSK",  270, 262,   7,   8,  94,  50,   95,  95,  90},
};
const skill bot_players[BOT_LEVELS] = {
    {"", 256, 256, 24, 22, 10,  5, 10,  0,  0},
    {"", 256, 256, 15, 14, 55, 15, 50, 35, 15},
    {"", 256, 256,  8,  8, 90, 35, 90, 85, 60},
};

enum { AI_HOME, AI_BUMP, AI_SMASH, AI_BLOCK };
#define BUMP_LINE   164         /* the ball's centre when a standing walrus hits it */
#define RISE_T      20          /* frames from the button to 54 px up */
#define BUMP_T      80          /* a bumped ball's flight, at pace 256 */

static int iabs(int v) { return v < 0 ? -v : v; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int roll(world *w, int percent) { return rs_rng_range(&w->rng, 100) < percent; }

/* how far off it is this time: small errors more often than large ones, larger in a long rally */
static int misjudge(world *w, const skill *k)
{
    int still = w->b.vx == 0 && w->rally == 0;          /* the gull's ball comes straight down: easy */
    int e = (still ? k->err / 2 : k->err) * (16 + (w->rally > 48 ? 48 : w->rally)) / 16;
    return (rs_rng_range(&w->rng, 2 * e + 1) - e + rs_rng_range(&w->rng, 2 * e + 1) - e) * 5 / 8;
}

/* the opponent the nearest to x */
static int opponent(const world *w, int side, int x)
{
    int best = side ? NET_X - 64 : NET_X + 64, d = 1000;
    for (int i = 0; i < w->n; i++) {
        int ox = PX(w->h[i].x);
        if (w->h[i].side != side && iabs(ox - x) < d) { d = iabs(ox - x); best = ox; }
    }
    return best;
}

/* mine to play? two on a side: the nearest, but not twice in a row while the other one can */
static int mine(const world *w, int p, int x)
{
    for (int i = 0; i < w->n; i++) {
        if (i == p || w->h[i].side != w->h[p].side) continue;
        int me = iabs(PX(w->h[p].x) - x), it = iabs(PX(w->h[i].x) - x);
        if (w->h[p].hit_t < 90) me += 70;
        if (w->h[i].hit_t < 90) it += 70;
        if (it < me || (it == me && i < p)) return 0;
    }
    return 1;
}

static void plan(world *w, int p, const skill *k)
{
    walrus *h = &w->h[p];
    brain *a = &h->ai;
    int f = h->side ? -1 : 1, x, t, px = PX(h->x), v = 22 * h->legs / 256;      /* px per 10 frames */
    a->mode = AI_HOME;
    a->jump_in = -1;
    a->tx = walrus_home(w, p);
    if (ball_side(w, w->land_x) != h->side) {
        if (roll(w, k->block)) a->mode = AI_BLOCK;
        else if (k->aim >= 50) a->tx += (w->land_x - (h->side ? NET_X - 64 : NET_X + 64)) / 5;  /* it covers the angle */
        return;
    }
    if (!mine(w, p, w->land_x)) return;
    int n = (w->touch_side == h->side ? w->touches : 0) + 1, err = misjudge(w, k);
    if (roll(w, n == 1 ? k->first : k->smash)) {
        /* the belly's edge (steep) or its middle (long): 54 px up, the ball is that high when they meet */
        int opp = opponent(w, h->side, NET_X + f * 64), far = iabs(opp - NET_X) > 62;
        int of = roll(w, k->aim) ? (far ? 176 : 24) : 20 + rs_rng_range(&w->rng, 156), dx = of * REACH / 256, dy = REACH;
        while (dy * dy + dx * dx > REACH * REACH) dy--;
        if (ball_falls(w, GROUND_Y - 54 - BODY_CY - dy, &x, &t) && ball_side(w, x) == h->side && t > RISE_T) {
            int tx = x - f * dx;
            if (iabs(tx - px) * 10 / v < t - 2 && iabs(x - NET_X) < 100) {
                a->mode = AI_SMASH;
                a->tx = tx + err / 3;
                a->jump_in = t - RISE_T + (err > 0 ? err / 6 : -(-err / 6));
                if (a->jump_in < 1) a->jump_in = 1;
                return;
            }
        }
    }
    if (!ball_falls(w, BUMP_LINE, &x, &t) || ball_side(w, x) != h->side) x = w->land_x;
    int dest;
    if (n < TOUCHES && roll(w, k->set)) {
        dest = NET_X - f * 36;                          /* up, near the net: for the smash */
    } else {
        int opp = opponent(w, h->side, NET_X + f * 64), far = iabs(opp - NET_X) > 64;
        dest = NET_X + f * (roll(w, k->aim) ? (far ? 34 : 112) : 40 + rs_rng_range(&w->rng, 70));
    }
    int o = clampi((dest - x) * 256 / (BUMP_T * 22 / 10), -225, 225);
    a->mode = AI_BUMP;
    a->tx = x - o * REACH / 256 + err;
}

void bot_decide(world *w, int p, const skill *k, input *in)
{
    walrus *h = &w->h[p];
    brain *a = &h->ai;
    int px = PX(h->x), tx = walrus_home(w, p);
    in->dx = in->jump = 0;
    if (w->stop) { in->jump = h->held; return; }
    if (w->phase == PH_RALLY) {
        if (a->flight != w->flight) {
            a->flight = w->flight;
            a->wait = 1 + k->react * 3 / 4 + rs_rng_range(&w->rng, k->react / 2 + 1);
            a->mode = a->mode == AI_BUMP && ball_side(w, w->land_x) == h->side ? AI_BUMP : AI_HOME;
            a->jump_in = -1;
            if (a->mode == AI_HOME) a->tx = tx;
        }
        if (a->wait && --a->wait == 0) plan(w, p, k);
        tx = a->tx;
        if (a->jump_in > 0 && --a->jump_in == 0) { a->hold = 26; a->jump_in = -1; }
        if (a->mode == AI_BLOCK) {
            tx = NET_X + (h->side ? 22 : -22);
            for (int i = 0; i < w->n; i++) {
                const walrus *o = &w->h[i];
                if (o->side == h->side || !o->air || o->air_t != 1 + k->react / 2 || iabs(PX(o->x) - NET_X) > 60) continue;
                if (iabs(PX(w->b.x) - PX(o->x)) < 45) a->hold = 26;
            }
        }
    } else {
        a->mode = AI_HOME;
        a->jump_in = -1;
        a->hold = 0;
    }
    if (a->hold) { a->hold--; in->jump = 1; }
    int d = tx - px, slack = h->vx ? 1 : 3;
    if (d > slack) in->dx = 1;
    else if (d < -slack) in->dx = -1;
}
