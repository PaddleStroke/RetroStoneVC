/*
 * Panda Plates: the rules. Eight bamboo poles, up to eight spinning plates, one to four pandas. No drawing, no sound.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pandaplates/LICENSE.
 *
 * Integers only, the world's own RNG: a run is the same everywhere (the determinism tests).
 */
#include "game.h"
#include <string.h>

int pole_x(int i) { return POLE_X0 + i * POLE_DX; }

int pole_near(int x)
{
    int i = (x - POLE_X0 + POLE_DX / 2) / POLE_DX;
    if (x < POLE_X0) i = 0;
    return i >= POLES ? POLES - 1 : i;
}

/* the pole a panda at x shakes with the button: the nearest; when that one is empty, one beside it whose plate spins */
static int pole_for(const world *w, int x)
{
    int i = pole_near(x), side = x < pole_x(i) ? -1 : 1;
    if (w->pl[i].state != PS_EMPTY && w->pl[i].state != PS_BROKEN) return i;     /* (one that comes or falls too: it waits there, it catches it) */
    if (w->t < SEC) return i;                           /* (the press that left the title: it sends nobody anywhere) */
    for (int k = 0; k < 2; k++, side = -side)
        if (i + side >= 0 && i + side < POLES && w->pl[i + side].state == PS_SPIN) return i + side;
    return i;
}

int world_alive(const world *w)
{
    int n = 0;
    for (int k = 0; k < w->players; k++) n += !w->h[k].out;
    return n ? n : 1;
}

int world_life(const world *w)
{
    static const int tab[][2] = LIFE_TABLE;
    static const int pct[MAX_PLAYERS] = LIFE_PLAYERS;
    int n = (int)(sizeof tab / sizeof tab[0]), life = tab[n - 1][1], more = world_alive(w) - 1;
    int t = w->t * (10 + PACE_PLAYERS * more) / 10;
    for (int i = 0; i + 1 < n; i++) {
        int a = tab[i][0] * SEC, b = tab[i + 1][0] * SEC;
        if (t < b) {
            life = tab[i][1] + (tab[i + 1][1] - tab[i][1]) * (t - a) / (b - a);
            break;
        }
    }
    return life * pct[more] / 100;
}

/* what plate i loses in a frame */
static int32_t drain(const world *w, int i)
{
    const plate *p = &w->pl[i];
    int life = world_life(w);
    if (p->dish == DISH_SOUP && p->dish_t >= ARRIVE_T) life = life * SOUP_LIFE / 100;
    return SPIN_FULL / life;
}

int plate_left(const world *w, int i)
{
    return w->pl[i].state == PS_SPIN ? (int)(w->pl[i].spin / drain(w, i)) : 1 << 20;
}

int plate_level(const world *w, int i)
{
    int left = plate_left(w, i);
    return left < LEFT_3 ? 3 : left < LEFT_2 ? 2 : left < LEFT_1 ? 1 : 0;
}

int world_plates(const world *w)
{
    int n = 0;
    for (int i = 0; i < POLES; i++) n += w->pl[i].state != PS_EMPTY && w->pl[i].state != PS_BROKEN && w->pl[i].state != PS_LEAVE;
    return n;
}

static void plate_go(plate *p, int state) { p->state = state; p->t = 0; }

/* whose plate the next one on pole i is: of the pandas in the show with the fewest, the nearest to it */
static int deal(const world *w, int i)
{
    int who = 0, few = 1 << 20, near = 0;
    for (int k = 0; k < w->players; k++) {
        int n = 0, d = (int)(w->h[k].x / Q8_ONE) - pole_x(i);
        if (w->h[k].out) continue;
        if (d < 0) d = -d;
        for (int j = 0; j < POLES; j++) n += j != i && w->pl[j].state != PS_EMPTY && w->pl[j].owner == k;
        if (n < few || (n == few && d < near)) who = k, few = n, near = d;
    }
    return who;
}

static void plate_new(plate *p, int state, int32_t spin, int owner)
{
    memset(p, 0, sizeof *p);
    p->state = state;
    p->spin = spin;
    p->owner = owner;
    p->pop_t = 1000;
}

void world_init(world *w, int players, uint32_t seed)
{
    memset(w, 0, sizeof *w);
    w->seed = seed;
    rs_rng_seed(&w->rng, seed ? seed : 1);
    w->players = players < 1 ? 1 : players > MAX_PLAYERS ? MAX_PLAYERS : players;
    for (int i = 0; i < POLES; i++) plate_new(&w->pl[i], PS_EMPTY, 0, 0);
    w->wait = PLATE_WAIT;
    w->dish_wait = DISH_FROM;
    w->star_wait = STAR_FROM;
    w->bravo_wait = BRAVO_WAIT;
    w->bravo_t = 1000;
    w->broken = -1;
    for (int p = 0; p < MAX_PLAYERS; p++) {
        panda *h = &w->h[p];
        h->state = p < w->players ? HS_IDLE : HS_OFF;
        h->x = (int32_t)(w->players == 1 ? pole_x(3) : pole_x(1) + p * (pole_x(6) - pole_x(1)) / (w->players - 1)) * Q8_ONE;
        h->dir = p * 2 < w->players ? 1 : -1;
        h->target = -1;
    }
    /* the opening, the same every time: the first plate wobbles after three seconds, a step from the panda */
    static const int at[6] = {4, 2, 6, 1, 5, 3}, spin[6] = {45, 74, 100, 60, 84, 92};
    for (int k = 0; k < PLATES_START + w->players - 1; k++) {
        int full = spin[k] + (100 - spin[k]) * START_PLAYERS * (w->players - 1) / 100;
        plate_new(&w->pl[at[k]], PS_SPIN, SPIN_FULL / 100 * full, deal(w, at[k]));
    }
}

/* a random plate that spins, is not about to fall and carries nothing (what: 0 no dish, 1 no star), -1: none */
static int pick_plate(world *w, int what)
{
    int list[POLES], n = 0;
    for (int i = 0; i < POLES; i++) {
        const plate *p = &w->pl[i];
        if (p->state == PS_SPIN && (what ? !p->star : !p->dish) && plate_left(w, i) > LEFT_2) list[n++] = i;
    }
    return n ? list[rs_rng_range(&w->rng, n)] : -1;
}

/* new plates, the dishes, the stars */
static void arrivals(world *w)
{
    int want = PLATES_START + world_alive(w) - 1 + w->t / PLATE_EVERY, have = world_plates(w);
    if (want > POLES) want = POLES;
    if (w->wait > 0) w->wait--;
    if (have < want && !w->wait) {
        int list[POLES], n = 0;
        for (int i = 0; i < POLES; i++)
            if (w->pl[i].state == PS_EMPTY) list[n++] = i;
        if (n) {
            int i = list[rs_rng_range(&w->rng, n)];
            plate_new(&w->pl[i], PS_ARRIVE, SPIN_LAND, deal(w, i));
            w->wait = PLATE_WAIT;
        }
    }
    if (--w->dish_wait <= 0) {
        int i = pick_plate(w, 0), every = DISH_EVERY - w->t / 60;
        if (i >= 0) {
            plate *p = &w->pl[i];
            p->dish = rs_rng_range(&w->rng, 2) && w->t >= SOUP_FROM ? DISH_SOUP : DISH_STEAMER;
            p->dish_t = 0;
            p->saves = DISH_SAVES;
        }
        w->dish_wait = i < 0 ? SEC : every < DISH_FAST ? DISH_FAST : every;
    }
    if (--w->star_wait <= 0) {
        int i = pick_plate(w, 1);
        if (i >= 0) {
            w->pl[i].star = 1;
            w->pl[i].star_t = 0;
            w->ev[i] |= EV_STAR;
        }
        w->star_wait = i < 0 ? SEC : STAR_EVERY;
    }
}

static void panda_go(panda *h, int state)
{
    if (h->state == state && state != HS_CHEER) return;
    h->state = state;
    h->t = 0;
}

/* panda h has the star of plate i: no plate slows down for STAR_CALM (a push to all of them would be no gift: they
 * would all come down together later) */
static void take_star(world *w, int i, panda *h)
{
    plate *p = &w->pl[i];
    p->star = 0;
    h->score += STAR_BONUS;
    p->pop = STAR_BONUS + (p->pop_t ? 0 : p->pop);      /* (with the points of a save in the same frame) */
    p->pop_t = 0;
    w->calm = STAR_CALM;
    w->ev[i] |= EV_CALM;
}

/* plate i is back up to SPIN_SAFE, by panda h: it pays its worst wobble */
static void save_plate(world *w, int i, panda *h)
{
    plate *p = &w->pl[i];
    int pts = p->worst < 1 ? 1 : p->worst;
    if (p->dish && p->dish_t >= ARRIVE_T) {
        pts += DISH_BONUS;
        if (--p->saves <= 0) p->dish = DISH_NONE;
    }
    h->score += pts;
    h->saves++;
    w->saves++;
    p->armed = 0;
    p->worst = 0;
    p->pop = pts;
    p->pop_t = 0;
    w->ev[i] |= EV_SAVE;
    if (p->star) take_star(w, i, h);
}

static void panda_step(world *w, panda *h, const input *in)
{
    int32_t x0 = h->x;
    int shake = -1;
    h->t++;
    if (h->hold > 0) h->hold--;
    if (in->dx) { h->target = -1; h->hold = 0; }
    else if (in->a) { h->target = -1; h->hold = h->hold > 1 ? h->hold : SHAKE_MIN; }
    if (in->a && !in->dx && h->hold < 2) h->hold = 2;
    if (in->target >= 0 && in->target < POLES) { h->target = in->target; h->hold = 0; }
    int go = h->target >= 0 ? h->target : h->hold > 0 ? pole_for(w, (int)(h->x / Q8_ONE)) : -1;
    if (go >= 0) {                                      /* to the pole, then shake it */
        int32_t d = pole_x(go) * Q8_ONE - h->x;
        if (d > PANDA_V) d = PANDA_V;
        if (d < -PANDA_V) d = -PANDA_V;
        h->x += d;
        d = pole_x(go) * Q8_ONE - h->x;
        if (d <= REACH * Q8_ONE && d >= -REACH * Q8_ONE) { h->x += d; shake = go; }
    } else if (in->dx) {
        h->x += in->dx * PANDA_V;
        if (h->x < pole_x(0) * Q8_ONE) h->x = pole_x(0) * Q8_ONE;
        if (h->x > pole_x(POLES - 1) * Q8_ONE) h->x = pole_x(POLES - 1) * Q8_ONE;
    }
    if (h->x != x0) h->dir = h->x > x0 ? 1 : -1;
    int shaking = 0;
    if (shake >= 0) {
        plate *p = &w->pl[shake];
        if (p->state == PS_SPIN && p->spin < SPIN_FULL) {
            int32_t add = SPIN_FULL / FILL_FRAMES;
            if (p->dish == DISH_STEAMER && p->dish_t >= ARRIVE_T) add = add * HEAVY_FILL / 100;
            p->spin += add;
            p->shake = 6;
            w->ev[shake] |= EV_SHAKE;
            shaking = 1;
            if (p->armed && p->spin >= SPIN_SAFE) save_plate(w, shake, h);
            if (p->spin >= SPIN_FULL) {
                p->spin = SPIN_FULL;
                if (p->star) take_star(w, shake, h);
                h->target = -1;                         /* full: a tap's work is done */
            }
        } else if (p->state != PS_ARRIVE && p->state != PS_FALL) {
            h->target = -1;                             /* (it waits under a plate that comes or falls) */
        }
    }
    if (shaking) panda_go(h, HS_SHAKE);
    else if (h->x != x0) panda_go(h, HS_RUN);
    else if (h->state != HS_CHEER || h->t >= CHEER_T) panda_go(h, HS_IDLE);
}

/* the plate falls to the floor: a panda under it catches it, else it breaks: the end of the show for the panda whose flag it
 * had. Its other plates leave; the others go on, and the last one's end is the end of the run */
static void plate_down(world *w, int i)
{
    plate *p = &w->pl[i];
    int who = -1, dmin = CATCH_R * Q8_ONE + 1;
    for (int k = 0; k < w->players; k++) {
        int d = (int)w->h[k].x - pole_x(i) * Q8_ONE;
        if (w->h[k].out) continue;
        if (d < 0) d = -d;
        if (d < dmin) { dmin = d; who = k; }
    }
    p->dish = DISH_NONE;
    p->star = 0;
    p->armed = p->worst = 0;
    if (who >= 0) {
        plate_go(p, PS_TOSS);
        p->spin = SPIN_CAUGHT;
        w->h[who].catches++;
        panda_go(&w->h[who], HS_CHEER);
        w->ev[i] |= EV_CATCH;
        return;
    }
    plate_go(p, PS_BROKEN);
    w->broken = i;
    w->ev[i] |= EV_BREAK;
    panda *h = &w->h[p->owner];
    h->out = 1;
    h->target = -1;
    h->hold = 0;
    panda_go(h, HS_DOWN);
    for (int k = 0; k < w->players; k++)
        if (!w->h[k].out) {
            for (int j = 0; j < POLES; j++)
                if (w->pl[j].owner == p->owner && w->pl[j].state != PS_EMPTY && w->pl[j].state != PS_BROKEN) {
                    w->pl[j].dish = DISH_NONE;
                    w->pl[j].star = 0;
                    plate_go(&w->pl[j], PS_LEAVE);
                }
            return;
        }
    w->over_t = 1;
    w->events |= EV_OVER;
}

static void plate_step(world *w, int i)
{
    plate *p = &w->pl[i];
    p->t++;
    if (p->pop_t < 1000) p->pop_t++;
    if (p->shake > 0) p->shake--;
    if (p->star && ++p->star_t >= STAR_LIFE) p->star = 0;
    switch (p->state) {
    case PS_ARRIVE:
        if (p->t >= ARRIVE_T) { plate_go(p, PS_SPIN); w->ev[i] |= EV_LAND; }
        break;
    case PS_TOSS:
        if (p->t >= TOSS_T) { plate_go(p, PS_SPIN); w->ev[i] |= EV_LAND; }
        break;
    case PS_SPIN:
        if (p->dish && ++p->dish_t == ARRIVE_T) w->ev[i] |= EV_DISH;
        if (!w->calm) p->spin -= drain(w, i);
        if (p->spin <= 0) {
            p->spin = 0;
            plate_go(p, PS_FALL);
            w->ev[i] |= EV_FALL;
            break;
        }
        if (p->spin <= SPIN_ARM) p->armed = 1;
        if (p->armed && plate_level(w, i) > p->worst) p->worst = plate_level(w, i);
        break;
    case PS_FALL:
        if (p->t >= FALL_T) plate_down(w, i);
        break;
    case PS_BROKEN:
        if (p->t >= WRECK_T) p->state = PS_EMPTY;
        break;
    case PS_LEAVE:
        if (p->t >= ARRIVE_T) p->state = PS_EMPTY;
        break;
    default:
        break;
    }
}

/* every plate calm at once: flowers for whoever saved the last one */
static void bravo(world *w)
{
    if (w->bravo_wait > 0) w->bravo_wait--;
    if (w->bravo_t < 1000) w->bravo_t++;
    if (w->bravo_wait || world_plates(w) < BRAVO_MIN) return;
    int last = -1;
    for (int i = 0; i < POLES; i++) {
        const plate *p = &w->pl[i];
        if (p->state == PS_EMPTY) continue;
        if (p->state != PS_SPIN || plate_level(w, i) > 0) return;
        if (w->ev[i] & EV_SAVE) last = i;
    }
    if (last < 0) return;                               /* only a save brings it */
    panda *h = NULL;
    for (int k = 0; k < w->players; k++)
        if (w->h[k].state == HS_SHAKE && pole_near((int)(w->h[k].x / Q8_ONE)) == last) h = &w->h[k];
    if (!h) return;
    h->score += BRAVO_BONUS;
    w->pl[last].pop += BRAVO_BONUS;
    w->bravo_wait = BRAVO_WAIT;
    w->bravo_t = 0;
    w->bravos++;
    w->events |= EV_BRAVO;
}

void world_step(world *w, const input in[MAX_PLAYERS])
{
    memset(w->ev, 0, sizeof w->ev);
    w->events = 0;
    if (w->over_t) {                                    /* the show is over: the pieces, the pandas, the curtain */
        w->over_t++;
        for (int k = 0; k < w->players; k++) w->h[k].t++;
        for (int i = 0; i < POLES; i++) {
            w->pl[i].t++;
            if (w->pl[i].pop_t < 1000) w->pl[i].pop_t++;
        }
        return;
    }
    w->t++;
    arrivals(w);
    if (w->calm > 0) w->calm--;
    for (int i = 0; i < POLES && !w->over_t; i++) plate_step(w, i);
    if (w->over_t) return;
    for (int k = 0; k < w->players; k++) {
        if (w->h[k].out) w->h[k].t++;
        else panda_step(w, &w->h[k], &in[k]);
    }
    bravo(w);
}
