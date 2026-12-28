/*
 * Badger Junction: the rules (DESIGN.md "Rules"). Four tracks, five crossings between neighbours. A crossing is straight or
 * crossed; crossed, the trains on its two tracks change places. Trains never stop: each goes at its own speed from its tunnel to
 * the sheds, and which track it takes is settled the moment its nose enters a crossing. While a train is on it the crossing
 * is locked. Two trains that touch, or one in a wrong shed, end the run.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
 */
#include "game.h"
#include <string.h>

static const uint8_t sw_col[SWITCHES] = {0, 0, 1, 2, 2}, sw_lane[SWITCHES] = {0, 2, 1, 0, 2};

int bj_switch_col(int s) { return sw_col[s]; }
int bj_switch_lane(int s) { return sw_lane[s]; }
int bj_switch_at(int col, int lane)
{
    if (col == 1) return lane == 1 || lane == 2 ? 2 : -1;
    return (col ? 3 : 0) + (lane >= 2);
}

int bj_pace(const bj_world *w, const int range[2])
{
    int n = w->sent > PACE_TRAINS ? PACE_TRAINS : w->sent;
    n = n * (2 * PACE_TRAINS - n) / PACE_TRAINS;        /* (quicker at first) */
    return range[0] + (range[1] - range[0]) * n / PACE_TRAINS;
}

/* 16 px of bend, a straight slope, 16 px of bend: 48 px across on 64 */
int bj_ease(int x)
{
    if (x <= 0) return 0;
    if (x >= ZONE) return LANE;
    if (x < 16) return x * x / 32;
    if (x > ZONE - 16) return LANE - (ZONE - x) * (ZONE - x) / 32;
    return x - 8;
}

int bj_track_v(const bj_train *t, int u)
{
    int c = 0;
    while (c < t->at && c < COLS && u >= ZONE1(c)) c++;
    int v = LANE_V(t->lane[c]);
    if (c < t->at && c < COLS && u > ZONE0(c)) v += ((int)t->lane[c + 1] - (int)t->lane[c]) * bj_ease(u - ZONE0(c));
    return v;
}
int bj_car_u(const bj_train *t, int car) { return (int)(t->nose >> 8) - CAR_LEN / 2 - car * CAR_GAP; }
int bj_length(const bj_train *t) { return CAR_LEN + (t->cars - 1) * CAR_GAP; }

int bj_out(const bj_world *w, const bj_train *t, uint8_t lane[COLS + 1])
{
    int l = t->lane[0];
    lane[0] = (uint8_t)l;
    for (int c = 0; c < COLS; c++) {
        if (c < t->at) {
            l = t->lane[c + 1];
        } else {
            int s = bj_switch_at(c, l);
            if (s >= 0 && w->sw[s]) l = sw_lane[s] * 2 + 1 - l;
        }
        lane[c + 1] = (uint8_t)l;
    }
    return l;
}

int bj_kind_speed(int kind, int speed)
{
    static const int k[TK_COUNT] = {256, 176, 400, 236};
    return speed * k[kind] / 256;
}
int bj_kind_cars(int kind) { static const uint8_t n[TK_COUNT] = {2, 3, 1, 4}; return n[kind]; }

int bj_active(const bj_world *w)
{
    int n = 0;
    for (int i = 0; i < TRAINS; i++) n += w->tr[i].st == TR_ON;
    return n;
}

int bj_nearest_switch(int u, int v, int reach)
{
    int best = -1, d2 = reach * reach + 1;
    for (int s = 0; s < SWITCHES; s++) {
        int du = u - ZONE0(sw_col[s]) - ZONE / 2, dv = v - LANE_V(sw_lane[s]) - LANE / 2, d = du * du + dv * dv;
        if (d < d2) d2 = d, best = s;
    }
    return best;
}

int bj_medal(int score)
{
    static const int at[4] = MEDAL_SCORES;
    int m = 0;
    while (m < 4 && score >= at[m]) m++;
    return m;
}

void bj_init(bj_world *w, uint32_t seed)
{
    memset(w, 0, sizeof *w);
    rs_rng_seed(&w->rng, seed ^ 0xbadce5u);
    memset(w->shook, 255, sizeof w->shook);
    w->wait = 40;
    w->pop_t = 999;
    w->last_throw = -SEC;
    w->cur = w->last_sw = 2;
    w->cur_col = 2;
    w->honey_wait = HONEY_WAIT / 2;
    w->crash_a = w->crash_b = -1;
}

/* ---- the switches ---------------------------------------------------------------------------------------------------------- */
static void locks(bj_world *w)
{
    memset(w->lock, 0, sizeof w->lock);
    for (int i = 0; i < TRAINS; i++) {
        const bj_train *t = &w->tr[i];
        if (t->st == TR_NONE) continue;
        int nose = (int)(t->nose >> 8), tail = nose - bj_length(t);
        for (int c = 0; c < t->at; c++) {
            int s = bj_switch_at(c, t->lane[c]);
            if (s >= 0 && tail <= ZONE1(c)) w->lock[s] = 1;
        }
    }
}

static void turn(bj_world *w, int s)
{
    w->sw[s] ^= 1;
    w->late[s] = 0;
    w->last_sw = s;
    w->ev_sw = s;
    w->throws++;
    w->last_throw = (int32_t)w->frames;
    w->events |= EV_THROW;
    if (w->taught) return;                              /* he has done it: a train that went wrong goes right */
    for (int i = 0; i < TRAINS; i++) {
        uint8_t l[COLS + 1];
        if (w->tr[i].st == TR_ON && bj_out(w, &w->tr[i], l) == w->tr[i].to) {
            w->sw[s] ^= 1;
            w->taught |= bj_out(w, &w->tr[i], l) != w->tr[i].to;
            w->sw[s] ^= 1;
        }
    }
}

static void ask(bj_world *w, int s)
{
    if (!w->lock[s]) {
        if (w->shook[s] > LOCK_EARLY) turn(w, s);       /* (else a tap on the locked one has just been done: tapped twice, wanted once) */
        return;
    }
    w->late[s] = LOCK_EARLY;
    w->shook[s] = 0;
    w->ev_sw = s;
    w->events |= EV_LOCKED;
}

/* the D-pad: from a crossing to the one that lies there; in the middle one goes on in the row one came from */
static void cursor(bj_world *w, const bj_input *in)
{
    static const int rep[2] = PAD_REPEAT;
    int dir = in->du ? (in->du > 0 ? 1 : 2) : in->dv ? (in->dv > 0 ? 3 : 4) : 0, was = w->cur;
    if (!dir) { w->held = 0; return; }
    if (dir != w->held) w->held = dir, w->rep = rep[0];
    else if (--w->rep > 0) return;
    else w->rep = rep[1];
    if (w->cur != 2) w->cur_row = sw_lane[w->cur] == 2, w->cur_col = sw_col[w->cur];
    if (dir <= 2) {                                     /* along the tracks */
        int to = sw_col[w->cur] + (dir == 1 ? 1 : -1);
        if (to == 1) w->cur = 2, w->cur_col = dir == 1 ? 2 : 0;         /* (a step aside from here goes on that way) */
        else if (to >= 0 && to < COLS) w->cur = (to ? 3 : 0) + w->cur_row;
    } else {                                            /* across */
        w->cur_row = dir == 3;
        w->cur = (w->cur_col ? 3 : 0) + w->cur_row;
    }
    if (w->cur != was) w->events |= EV_CURSOR;
}

/* ---- the trains ------------------------------------------------------------------------------------------------------------- */
static int slot(const bj_world *w)
{
    for (int i = 0; i < TRAINS; i++) if (w->tr[i].st == TR_NONE) return i;
    return -1;
}

/* honey on the way round that the plan does not take: worth a throw or two more to whom it tempts. Between tracks of the same
 * pair there are two ways, one on each track; over the middle there is one only */
static void lay_honey(bj_world *w, const bj_train *t, const uint8_t way[COLS + 1])
{
    if (w->honey.on || w->honey_wait > 0 || w->sent < HONEY_FROM || (t->lane[0] < 2) != (t->to < 2)) return;
    w->honey.on = 1, w->honey.t = 0;
    w->honey.col = (int16_t)rs_rng_range(&w->rng, 2);
    w->honey.lane = way[1] ^ 1;
}

/* the next train: any track, any shed, any kind that has come so far; the solver has the last word. One try a frame. */
static void send(bj_world *w)
{
    static const int most[4] = AT_ONCE, every[2] = EVERY, notice[2] = NOTICE, speed[2] = SPEED, gap[2] = GAP, window[2] = WINDOW, react[2] = REACT;
    int allowed = 1, on = 0, free = slot(w), n = w->sent;
    for (int k = 0; k < 4; k++) allowed += n >= most[k];
    for (int i = 0; i < TRAINS; i++) on += w->tr[i].st == TR_ON && (allowed > 1 || (w->tr[i].nose >> 8) < CLEAR_U);
    if (w->wait > 0) w->wait--;
    if (w->wait > 0 || on >= allowed || free < 0) return;
    for (int s = 0; s < SWITCHES; s++) if (w->late[s]) return;                  /* a tap waits for its switch: the solver sees what comes of it */

    bj_train t;
    uint8_t l[COLS + 1];
    memset(&t, 0, sizeof t);
    t.st = TR_ON;
    t.lane[0] = (uint8_t)rs_rng_range(&w->rng, LANES);
    t.to = (uint8_t)rs_rng_range(&w->rng, LANES);
    int kinds = n < FREIGHT_FROM ? 1 : n < RAILCAR_FROM ? 2 : n < LONG_FROM ? 3 : 4;
    t.kind = (uint8_t)(rs_rng_range(&w->rng, 5) < 2 ? TK_COACH : rs_rng_range(&w->rng, kinds));
    if (n == FREIGHT_FROM) t.kind = TK_FREIGHT;         /* each new kind is seen at once */
    if (n == RAILCAR_FROM) t.kind = TK_RAILCAR;
    if (n == LONG_FROM) t.kind = TK_LONG;
    if (n == 0 && !w->throws) t.lane[0] = 1, t.to = 2;  /* the first one: one throw, in the middle (unless he has played with them) */
    t.cars = (uint8_t)bj_kind_cars(t.kind);
    int v = bj_pace(w, speed) + (n > PACE_TRAINS ? (n - PACE_TRAINS) / SPEED_MORE : 0);
    if (v > SPEED_MAX) v = SPEED_MAX;
    t.v = bj_kind_speed(t.kind, v);
    t.nose = MOUTH * Q8 - t.v * bj_pace(w, notice);
    for (int i = 0; i < TRAINS; i++)                    /* one signal at a time at a tunnel, and nobody in it */
        if (w->tr[i].st != TR_NONE && w->tr[i].lane[0] == t.lane[0] && (w->tr[i].nose >> 8) - bj_length(&w->tr[i]) < MOUTH + 4) return;
    if (bj_out(w, &t, l) == t.to && (n < EASY_2 || rs_rng_range(&w->rng, 5))) return;   /* one that needs nothing: seldom */
    bj_care care = {bj_pace(w, gap), bj_pace(w, window), bj_pace(w, react), PLAN_LATE, n < EASY_1 ? 1 : n < EASY_2 ? 2 : PLAN_MAX};
    bj_plan p;
    if (!bj_solve(w, &t, &care, &p)) { w->tries++; return; }
    if (n >= MIX_FROM && !p.close && w->tries < MIX_TRIES) { w->tries++; return; }
    w->tr[free] = t;
    for (int k = 0; k < p.n; k++) if (p.j[k].train == TRAINS) p.j[k].train = (uint8_t)free;
    w->plan = p;
    w->tries = 0;
    w->sent++;
    w->wait = bj_pace(w, every);
    w->events |= EV_SIGNAL;
    if (n == FREIGHT_FROM || n == RAILCAR_FROM || n == LONG_FROM) w->events |= EV_NEW, w->wait += SEC;
    w->ev_v = LANE_V(t.lane[0]);
    lay_honey(w, &t, p.way);
}

/* a newcomer has thrown one that does not help: the hand shows what is to be done now (nothing: there is no way any more) */
static void think_again(bj_world *w)
{
    static const bj_care care = {8, 0, 0, 2, PLAN_MAX};
    bj_plan p;
    if (!bj_solve(w, NULL, &care, &p)) p.n = 0;
    w->plan = p;
}

static void points(bj_world *w, int n, int lane)
{
    w->score += n;
    w->pop = n, w->pop_t = 0, w->pop_lane = lane;
}

static void crash(bj_world *w, int what, int a, int b, int u, int v)
{
    w->phase = PH_CRASH;
    w->t = 0;
    w->crash = what, w->crash_a = a, w->crash_b = b, w->crash_u = u, w->crash_v = v;
    w->ev_v = v;
    w->events |= EV_CRASH | (what == CR_SHED ? EV_WRONG : 0);
}

static void touch(bj_world *w)
{
    for (int i = 0; i < TRAINS; i++)
        for (int j = i + 1; j < TRAINS; j++) {
            const bj_train *a = &w->tr[i], *b = &w->tr[j];
            if (a->st == TR_NONE || b->st == TR_NONE) continue;
            for (int p = 0; p < a->cars; p++) {
                int ua = bj_car_u(a, p), va = bj_track_v(a, ua);
                if (ua < MOUTH - 8 || ua > SHED) continue;
                for (int q = 0; q < b->cars; q++) {
                    int ub = bj_car_u(b, q), du = ua - ub;
                    if (ub < MOUTH - 8 || ub > SHED || du >= KILL_U || du <= -KILL_U) continue;
                    int vb = bj_track_v(b, ub), dv = va - vb;
                    if (dv >= KILL_V || dv <= -KILL_V) continue;
                    crash(w, CR_TRAINS, i, j, (ua + ub) / 2, (va + vb) / 2);
                    return;
                }
            }
        }
}

static void roll(bj_world *w)
{
    for (int i = 0; i < TRAINS; i++) {
        bj_train *t = &w->tr[i];
        if (t->st == TR_NONE) continue;
        if (t->age < 30000) t->age++;
        t->nose += t->v;
        int u = (int)(t->nose >> 8);
        if (!t->seen && u >= MOUTH) t->seen = 1, w->events |= EV_OUT, w->ev_v = LANE_V(t->lane[0]);
        while (t->at < COLS && u >= ZONE0(t->at)) {     /* its nose is in: settled */
            int s = bj_switch_at(t->at, t->lane[t->at]), l = t->lane[t->at];
            t->lane[t->at + 1] = (uint8_t)(s >= 0 && w->sw[s] ? sw_lane[s] * 2 + 1 - l : l);
            t->at++;
        }
        if (w->honey.on && t->st == TR_ON && t->at > w->honey.col && u >= ZONE1(w->honey.col) + 8 && u < ZONE1(w->honey.col) + 20
            && t->lane[w->honey.col + 1] == w->honey.lane) {
            w->honey.on = 0, w->honey_wait = HONEY_WAIT;
            points(w, HONEY_POINTS, w->honey.lane);
            w->events |= EV_HONEY;
            w->ev_v = LANE_V(w->honey.lane);
        }
        if (t->st == TR_ON && u >= SHED) {
            if (t->lane[COLS] != t->to) {
                crash(w, CR_SHED, i, -1, SHED, LANE_V(t->lane[COLS]));
                return;
            }
            t->st = TR_HOME;
            w->home++;
            points(w, 1, t->to);
            w->events |= EV_HOME;
            w->ev_v = LANE_V(t->to);
        }
        if (u - bj_length(t) > SHED + 6) t->st = TR_NONE;
    }
}

void bj_step(bj_world *w, const bj_input *in)
{
    w->events = 0;
    w->t++;
    if (w->pop_t < 999) w->pop_t++;
    if (w->phase == PH_CRASH) return;
    for (int s = 0; s < SWITCHES; s++) {
        if (w->shook[s] < 255) w->shook[s]++;
        if (w->late[s] && !w->lock[s]) turn(w, s);      /* it was a little early */
        else if (w->late[s]) w->late[s]--;
        if (in->tap >> s & 1) ask(w, s), w->cur = s;
    }
    cursor(w, in);
    if (in->a) ask(w, w->cur);
    roll(w);
    if (w->phase == PH_PLAY) {
        locks(w);
        touch(w);
    }
    if (w->honey_wait > 0) w->honey_wait--;
    if (w->honey.on && ++w->honey.t > HONEY_LIFE) w->honey.on = 0, w->honey_wait = HONEY_WAIT;
    if (w->phase == PH_PLAY && w->sent && !w->taught && (w->events & EV_THROW)) think_again(w);
    if (w->phase == PH_PLAY) send(w);
    w->frames++;
}
