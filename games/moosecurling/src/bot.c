/*
 * Moose Curling: the computer players: the eight rivals, and the test hook's players (--opt bot=N, botlevel=0..2;
 * tests/test_rules.c measures the balance with them). They play by the player's rules and inputs: a target, a curl, the
 * button held for a while, strokes of the broom. An idea is weighed each frame by sliding it on a copy of the ice; then
 * the hand is not as good as the head (err_d, err_x), and the broom mends what it can.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moosecurling/LICENSE.
 */
#include "game.h"

const skill rivals[RIVALS] = {
    /* name     you them  err_d err_x brains broom */
    {"TWIG",     3, 2,    74, 42, 0, 0},
    {"FLURRY",   3, 3,    62, 36, 0, 40},
    {"HOOK",     3, 3,    54, 30, 1, 30},
    {"GUSTY",    3, 3,    50, 26, 1, 26},
    {"CRYSTAL",  4, 4,    13,  6, 2, 10},
    {"TIMBER",   4, 5,    14,  7, 2, 10},
    {"OLD FROST", 4, 5,   11,  5, 2, 7},
    {"KING ANTLER", 4, 4, 10,  5, 2, 6},
};

const skill bot_players[BOT_LEVELS] = {
    {"FIRST TIME", 0, 0,  58, 16, 0, 44},
    {"GOOD",       0, 0,  24,  9, 1, 14},
    {"VERY GOOD",  0, 0,  12,  4, 2, 6},
};

#define HIT_DIST 700

/* what the ice is worth to a side once everything rests */
static int value(const ice *k, int side)
{
    int who = -1, idx[STONES], n = ice_lying(k, &who, idx), v = 0, mine = 1 << 20;
    if (n) v = who == side ? 1000 + 350 * (n - 1) : -1000 - 350 * (n - 1);
    for (int i = 0; i < k->n; i++) {
        const stone *s = &k->s[i];
        if (s->state != SS_REST || s->side != side) continue;
        int d = ice_dist(s) / 16;
        if (d < mine) mine = d;
        if (d < HOUSE_R + STONE_R) v += 60;
        /* a guard: in front of the house, before the middle */
        if (PX(s->y) > TEE_Y + HOUSE_R + STONE_R && PX(s->y) < HOG_Y - 20 && PX(s->x) > TEE_X - 24 && PX(s->x) < TEE_X + 24)
            v += who == side ? 120 : 10;
    }
    return v - (mine < 400 ? mine * 4 : 1600);
}

/* idea number i for this side: 0 when there are no more */
static int idea(const world *w, int side, int brains, int i, plan *p)
{
    static const int8_t at[5][2] = {{0, 2}, {0, 14}, {-17, 6}, {17, 6}, {0, -14}};
    p->spin = i & 1 ? -1 : 1;
    p->hit = 0;
    i >>= 1;
    int draws = brains ? 5 : 1;
    if (i < draws) {
        p->tx = TEE_X + at[i][0], p->ty = TEE_Y + at[i][1];
        p->dist = START_Y - p->ty;
        return 1;
    }
    i -= draws;
    if (!brains) return 0;
    if (brains > 1 && w->turn + 2 < w->turns) {
        if (i < 1) { p->tx = TEE_X, p->ty = TEE_Y + 98, p->dist = START_Y - p->ty; return 1; }
        i--;
    }
    for (int j = 0; j < w->k.n; j++) {          /* take one out: in the middle, or on a side */
        const stone *s = &w->k.s[j];
        if (s->state != SS_REST || s->side == side || ice_dist(s) > (HOUSE_R + 30) * 16) continue;
        if (i < 4) {
            p->tx = PX(s->x) + (i - 1) * 7 * p->spin, p->ty = PX(s->y);
            p->dist = HIT_DIST, p->hit = 1;
            return 1;
        }
        i -= 4;
    }
    return 0;
}

static int weigh(const world *w, int side, const plan *p)
{
    ice k = w->k;
    stone *s = &k.s[w->turn];
    k.has_snow = 0;
    s->state = SS_MOVE, s->side = (int16_t)side, s->spin = (int16_t)p->spin;
    s->x = TEE_X * Q20, s->y = START_Y * Q20;
    ice_throw(&k, p->tx, p->ty, p->spin, p->dist, 1, &s->vx, &s->vy);
    for (int f = 0; f < 900 && ice_step(&k, -1); f++) ;
    return value(&k, side);
}

/* about -e .. e, mostly small */
static int off(world *w, int e)
{
    return e ? (rs_rng_range(&w->rng, 2 * e + 1) + rs_rng_range(&w->rng, 2 * e + 1)) / 2 - e : 0;
}

void bot_decide(world *w, const skill *s, input *in)
{
    plan *a = &w->ai, p = {0};
    int side = world_side(w);
    if (w->phase == PH_AIM && !a->done) {
        if (idea(w, side, s->brains, a->k++, &p)) {
            int v = weigh(w, side, &p) + rs_rng_range(&w->rng, s->brains ? 60 : 900);
            if (v > a->val) a->val = v, a->tx = p.tx, a->ty = p.ty, a->spin = p.spin, a->dist = p.dist, a->hit = p.hit;
            return;
        }
        if (w->pt < 24) return;
        /* the wind: it aims beside the target (a beginner less so) */
        if (w->k.wind) {
            int32_t vx, vy, ex, ey;
            ice_throw(&w->k, a->tx, a->ty, a->spin, a->dist, 0, &vx, &vy);
            ice_path(&w->k, TEE_X * Q20, START_Y * Q20, vx, vy, a->spin, &ex, &ey, 0, 0);
            int by = a->hit ? 0 : PX(ex) - a->tx;
            a->tx -= s->brains ? by : by / 2;
        }
        /* a broom can only make it longer: it throws a little short of what it wants */
        int d = a->dist - (a->hit || !s->broom ? 0 : s->err_d / 3) + off(w, a->hit ? s->err_d / 2 : s->err_d),
            t = CHARGE_MIN;     /* (less is no throw) */
        a->tx += off(w, a->hit ? s->err_x * 2 / 3 : s->err_x);
        while (t < CHARGE_T1 + CHARGE_T2 && charge_dist(t) < d) t++;
        a->hold = t;
        a->done = 1;
        in->set = 1, in->tx = a->tx, in->ty = a->ty;
        in->flip = w->spin != a->spin;
        return;
    }
    if (w->phase == PH_AIM) in->a = w->charge < a->hold;
    if (w->phase == PH_SLIDE && s->broom && !a->hit && w->pt > 30 && w->pt % 12 == 0) {
        const stone *c = &w->k.s[w->cur];
        int32_t ex, ey;
        if (c->state != SS_MOVE || !c->spin) return;
        ice_path(&w->k, c->x, c->y, c->vx, c->vy, c->spin, &ex, &ey, 0, 0);
        in->stroke = PX(ey) - a->ty > s->broom;
    }
}
