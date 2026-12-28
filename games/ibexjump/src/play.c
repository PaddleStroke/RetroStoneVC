/*
 * Ibex Ski Jump: the rules. The six hills, the in-run with its three flags, the push at the lip, the flight (lift and drag
 * by the lean, the wind, the somersaults), the landing, the marks of the rivals and the tour. No drawing, no sound, no
 * floating point: the same seed and the same button give the same tour everywhere (tests/test_rules.c).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/ibexjump/LICENSE.
 */
#include "game.h"
#include <string.h>

/* The hills: meadow, forest, village by night, glacier, gorge, the giant */
const hill_def hill_defs[HILLS] = {
    /* run    k  par slope groove wind bias gust   rising air    gorge */
    {  236,  84,  98, 2600, 256,    0,   0,   0,   0,  0,    0,   0,  0},
    {  248,  98, 112, 2700, 150,  420,   0,  26,   0,  0,    0,   0,  0},
    {  258, 108, 124, 2700, 120,  300, 120,  22,  42, 16, 1500,   0,  0},
    {  300, 128, 144, 2800,  80,  620,-120,  44,   0,  0,    0,   0,  0},
    {  290, 138, 156, 2850,  90,  420, 100,  34,  30, 40,  900,  30, 48},
    {  340, 205, 236, 2900, 110,  700,   0,  40, 104, 20, 1100,   0,  0}};

static int iabs(int v) { return v < 0 ? -v : v; }
static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static uint32_t isqrt(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    for (; b; b >>= 2)
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
    return r;
}

/* sine by a parabola and its correction: within 0.1 % */
int32_t isin(int deg_q8)
{
    int a = deg_q8 % (360 * 256), s = 1;
    if (a < 0) a += 360 * 256;
    if (a >= 180 * 256) { a -= 180 * 256; s = -1; }
    int64_t p = (int64_t)a * (180 * 256 - a);           /* 0 .. (90 * 256)^2 */
    int64_t v = 16 * p * 4096 / (5 * (int64_t)(180 * 256) * (180 * 256) - 4 * p);
    return (int32_t)(s * v);
}
int32_t icos(int deg_q8) { return isin(deg_q8 + 90 * 256); }

/* ---- the hills ------------------------------------------------------------------------------------------------------- */
static hill H;          /* the tables of the last hill asked for (state_audit.txt: a cache, by its id) */

int hill_y(const hill *h, int x) { return h->y[clamp(x + HILL_UP, 0, HILL_W - 1)] >> 8; }
int hill_slope(const hill *h, int x)
{
    int i = clamp(x + HILL_UP, 0, HILL_W - 5);
    return (h->y[i + 4] - h->y[i]) / 4;
}

/* the slope of the snow at x px past the gate, Q12 */
static int profile(const hill_def *d, int x)
{
    int lip = d->run, k = lip + PX_OF(d->k), knoll = PX_OF(d->k) / 3, flat = PX_OF(d->k) * 6 / 10;
    if (x < 0) return 3300;                                             /* the mountain behind the gate */
    if (x < lip - 110) return 3000;
    if (x < lip - 24) return 3000 - (3000 - 680) * (x - (lip - 110)) / 86;       /* the bend */
    if (x < lip) return 680;                                            /* the table: 9.5 degrees down */
    if (x < lip + knoll) return 700 + (d->slope - 700) * (x - lip) / knoll;
    if (x < k) return d->slope;
    if (x < k + flat) return d->slope - (d->slope - 200) * (x - k) / flat;
    return 200;
}

/* one frame of the in-run: the speed along the snow (Q12), the place (Q12) */
static void run_frame(const hill *h, int32_t *x, int32_t *v)
{
    int s = hill_slope(h, *x / Q12_ONE) * 16;                           /* Q12 */
    int32_t len = (int32_t)isqrt((uint32_t)(Q12_ONE * Q12_ONE + s * s));
    *v += RUN_G * s / len - (int32_t)((int64_t)*v * *v / Q12_ONE * RUN_DRAG / Q12_ONE);
    *x += (int32_t)((int64_t)*v * Q12_ONE / len);
}

const hill *hill_get(int id)
{
    if (H.id == id + 1) return &H;
    const hill_def *d = &hill_defs[id];
    memset(&H, 0, sizeof H);
    int64_t y = 0;
    for (int x = 0; x < HILL_W - HILL_UP; x++) {
        H.y[x + HILL_UP] = (int32_t)(y >> 4);
        y += profile(d, x);
        if (x == d->run - 1) y += 13 * Q12_ONE;                         /* the lip is a step above the knoll */
    }
    y = 0;
    for (int x = -1; x >= -HILL_UP; x--) {
        y -= profile(d, x);
        H.y[x + HILL_UP] = (int32_t)(y >> 4);
    }
    H.lip = d->run;
    H.lip_y = H.y[d->run - 1 + HILL_UP] >> 8;
    if (d->gap_w) {
        H.gap0 = H.lip + PX_OF(d->gap_at);
        H.gap1 = H.gap0 + PX_OF(d->gap_w);
    }
    int32_t px = 0, v = 0;                                              /* the in-run is the same every time: */
    static int32_t way[512];                                            /* where are its last three beats? */
    int t = 0;
    while (px < H.lip * Q12_ONE && t < 511) { way[t++] = px; run_frame(&H, &px, &v); }
    H.run_t = t;
    for (int i = 0; i < 3; i++) H.mark_x[i] = way[clamp(t - (3 - i) * BEAT, 0, 511)] / Q12_ONE;
    H.id = id + 1;
    return &H;
}

/* ---- the tour ---------------------------------------------------------------------------------------------------------- */
int world_level(const world *w) { return w->stage / HILLS; }

static void phase(world *w, int ph) { w->phase = ph; w->ph_t = 0; }

/* the rival's mark: a share of a good jump, by hill and round. The first round forgives a jump that went wrong somewhere, the
 * first hill any jump at all; the second asks for a clean one, and each round after it for a little more, up to a very good one */
static int rival_mark(world *w)
{
    static const uint8_t share[4][HILLS] = {{46, 64, 72, 70, 62, 54}, {90, 94, 78, 80, 70, 78}, {106, 110, 106, 112, 96, 98}, {120, 124, 116, 126, 114, 120}};
    int lv = world_level(w), pc = share[lv > 3 ? 3 : lv][w->hill] + (lv > 3 ? (lv - 3) * 8 : 0);
    if (pc > 150) pc = 150;
    return hill_defs[w->hill].par * pc / 100 + rs_rng_range(&w->rng, 5) - 2;
}

static void next_jump(world *w)
{
    const hill *h = hill_get(w->hill);
    ibex *j = &w->j;
    memset(j, 0, sizeof *j);
    j->y = hill_y(h, 0) * Q12_ONE;
    w->land = LD_NONE;
    w->metres = w->beat = w->rec = w->perfect = 0;
    w->pts_take = w->pts_air = w->pts_land = w->pts_flip = 0;
    w->lift = w->shake = 0;
    w->events |= EV_HILL;
    phase(w, PH_PAN);
}

static void next_hill(world *w)
{
    w->hill = w->stage % HILLS;
    w->ph1 = rs_rng_range(&w->rng, 360), w->ph2 = rs_rng_range(&w->rng, 360), w->ph3 = rs_rng_range(&w->rng, 360);
    w->mark = w->players == 1 ? rival_mark(w) : 0;
    next_jump(w);
}

void world_init(world *w, int players, uint32_t seed, const uint16_t record[HILLS])
{
    memset(w, 0, sizeof *w);
    w->players = clamp(players, 1, MAX_PLAYERS);
    w->seed = seed;
    rs_rng_seed(&w->rng, seed ? seed : 1);
    for (int i = 0; i < 4; i++) rs_rng_next(&w->rng);
    for (int i = 0; i < HILLS; i++) w->record[i] = record ? record[i] : 0;
    next_hill(w);
}

void world_start(world *w, int stage)
{
    w->stage = stage < 0 ? 0 : stage;
    next_hill(w);
}

int world_height(const world *w)
{
    const hill *h = hill_get(w->hill);
    return hill_y(h, w->j.x / Q12_ONE) - w->j.y / Q12_ONE;
}

int world_dist(const world *w)
{
    int d = w->j.x / Q12_ONE - hill_defs[w->hill].run;
    return d > 0 ? METRES(d) : 0;
}

/* ---- the wind ------------------------------------------------------------------------------------------------------------ */
/* two slow waves and a gust, stronger each round; the rising air stands where the hill has it */
static int turn(int t, int step, int from) { return (int)((int64_t)t * step % (360 * 256)) + from * 256; }
static void wind_step(world *w)
{
    const hill_def *d = &hill_defs[w->hill];
    int lv = world_level(w), more = 100 + (lv > 6 ? 6 : lv) * 25, amp = d->wind * more / 100;
    if (lv && !d->wind) amp = 160 + lv * 60;
    int a = turn(w->t, 200, w->ph1), b = turn(w->t, 530, w->ph2), c = turn(w->t, 1500, w->ph3);
    w->wind = d->bias + (int32_t)((int64_t)amp * (isin(a) * 5 + isin(b) * 3) / 8 / Q12_ONE);
    int gust = d->gust * more / 100 + (lv ? 6 : 0);
    w->shake = (int32_t)((int64_t)gust * (isin(b * 3) + isin(c)) / 2 / Q12_ONE);
    w->lift = 0;
    if (d->up && w->phase == PH_AIR) {
        int m = w->j.x / Q12_ONE - d->run - PX_OF(d->up_at), n = PX_OF(d->up_w);
        if (m >= 0 && m < n) w->lift = d->up;
    }
}

/* ---- the flight ----------------------------------------------------------------------------------------------------------- */
/* what the air does at a lean of 0, 15, 30 ... 120 degrees: lift and drag, Q8 */
static const int16_t C_LIFT[9] = {30, 70, 126, 188, 246, 240, 150, 40, -30};
static const int16_t C_DRAG[9] = {256, 240, 212, 176, 142, 122, 112, 110, 116};
static int coef(const int16_t *t, int lean_q8)
{
    int a = clamp(lean_q8, 0, 119 * 256), i = a / (15 * 256), f = a % (15 * 256);
    return t[i] + (t[i + 1] - t[i]) * f / (15 * 256);
}

static void air_forces(world *w)
{
    ibex *j = &w->j;
    int cl = coef(C_LIFT, j->lean), cd = coef(C_DRAG, j->lean);
    if (j->flip) cl = 170, cd = 110;
    if (j->flare > 3) cl = 110, cd = 210;
    int32_t u = j->vx + w->wind, v = j->vy - w->lift;
    int32_t s = (int32_t)isqrt((uint32_t)((int64_t)u * u / 256 + (int64_t)v * v / 256)) * 16;    /* the air's speed, Q12 */
    int64_t L = (int64_t)s * LIFT_K * cl / 256, D = (int64_t)s * DRAG_K * cd / 256;             /* per px/frame, Q12 * Q12 */
    j->vx += (int32_t)((L * v - D * u) / Q12_ONE / Q12_ONE);
    j->vy += GRAVITY - (int32_t)((L * u + D * v) / Q12_ONE / Q12_ONE);
    if (j->vx < Q12_ONE) j->vx = Q12_ONE;
}

/* the ibex's lean: forward while the button is held, back when it is let go, the wind in between */
static void lean_step(world *w, int height)
{
    ibex *j = &w->j;
    if (j->flip) {
        if (++j->flip > FLIP_T) {
            j->flip = 0;
            j->lean = FLIP_OUT * 256;
            j->lean_v = 0;
            j->free_t = 0;
            j->flips++;
            w->pts_flip += PTS_FLIP * j->flips;
            w->events |= EV_FLIPPED;
        }
        return;
    }
    if (!j->held && height < FLARE_H && j->air_t > 24) {                 /* near the snow: up it comes, arms out */
        if (!j->flare) w->events |= EV_FLARE;
        j->flare++;
        j->lean += (FLARE_LEAN * 256 - j->lean) / 6;
        j->lean_v = 0;
        return;
    }
    j->flare = 0;
    int want = j->held ? HOLD_V : -(FREE_V + FREE_ACC * j->free_t);
    int lv = world_level(w), g = hill_defs[w->hill].groove - lv * 45;
    int off = j->lean - LEAN_BEST * 256;
    want += w->shake;
    want -= w->wind / 24;                                               /* a head wind lifts the tips */
    if (g > 0 && iabs(off) < 30 * 256 && j->free_t < 12) want -= off * g / 256 / GROOVE;
    if (off > 18 * 256 && want > 0) want = want * 3 / 4;
    j->lean_v += (want - j->lean_v) / LEAN_LAG;
    j->lean += j->lean_v;
    if (j->lean > LEAN_MAX * 256) j->lean = LEAN_MAX * 256;
    if (j->lean < FLIP_LEAN * 256) {
        if (height > FLARE_H + 8 && j->air_t > 12) {
            j->flip = 1;
            j->lean = 0;
            w->events |= EV_FLIP;
        } else {
            j->lean = FLIP_LEAN * 256;
            j->lean_v = 0;
        }
    }
}

/* the push at the lip: e frames before it (< 0: past it) */
static void push(world *w, int e)
{
    ibex *j = &w->j;
    int off = e < 0 ? -e * 2 : e, q;
    if (off <= TK_FULL) q = 256;
    else q = clamp(256 - (off - TK_FULL) * 256 / (TK_EARLY - TK_FULL + 1), 20, 256);
    w->pts_take = q >= 256 ? PTS_TAKEOFF : q * PTS_TAKEOFF / 256;
    j->jumped = w->pts_take + 1;
    j->exact = off <= TK_EXACT;
    if (e < 0) j->vy -= TK_JUMP * q / 256;
    else j->hold_t = q;                     /* (kept until the lip: lip() takes it) */
    w->events |= EV_JUMP;
}

static void touch_down(world *w, int in_gap)
{
    ibex *j = &w->j;
    player *p = &w->p[w->who];
    const hill *h = hill_get(w->hill);
    int x = j->x / Q12_ONE, lean = j->lean / 256;
    w->metres = world_dist(w);
    if (in_gap) w->land = LD_GAP;
    else if (j->flip || lean > LEAN_CRASH) w->land = LD_CRASH;
    else if (j->held || !j->flare) w->land = LD_BELLY;
    else w->land = j->flare >= TELE_MIN && j->flare <= TELE_MAX ? LD_TELE : LD_CLEAN;
    if (w->land == LD_BELLY && w->stage > 0 && hill_slope(h, x) < 70) w->land = LD_CRASH;    /* on the flat: only on the first hill */
    j->y = (hill_y(h, x)) * Q12_ONE;
    p->jumps++;
    int ok = w->land < LD_CRASH;
    w->pts_land = w->land == LD_TELE ? PTS_TELE : w->land == LD_CLEAN ? PTS_CLEAN : 0;
    w->pts_air = j->air_t ? (j->good_t * (PTS_AIR + 1) + j->air_t / 4) / j->air_t : 0;
    if (w->pts_air > PTS_AIR) w->pts_air = PTS_AIR;
    if (w->land == LD_BELLY) w->pts_air = w->pts_flip = 0;
    if (!ok) w->metres = w->pts_take = w->pts_air = w->pts_flip = 0;
    w->beat = ok && w->metres >= w->mark;
    w->perfect = ok && j->exact && w->pts_land == PTS_TELE && w->pts_air >= PTS_AIR - 1;
    w->rec = ok && w->record[w->hill] && w->metres > w->record[w->hill];
    p->score += w->metres + w->pts_take + w->pts_air + w->pts_land + w->pts_flip;
    if (w->metres > w->record[w->hill]) w->record[w->hill] = w->metres;
    if (w->metres > p->metres[w->hill]) p->metres[w->hill] = w->metres;
    p->teles += w->land == LD_TELE;
    p->flips += ok ? j->flips : 0;
    p->perfects += w->perfect;
    w->events |= ok ? EV_LAND : EV_CRASH;
    if (w->rec) w->events |= EV_RECORD;
    if (w->players == 1) {
        w->events |= w->beat ? EV_WON : EV_LOST;
        if (w->beat && w->hill == HILLS - 1) { p->score += PTS_CUP; w->events |= EV_CUP; }
    } else {
        w->events |= w->beat ? EV_WON : ok ? 0 : EV_LOST;
        if (w->metres > w->mark) w->mark = w->metres;
    }
    if (w->perfect) { p->score += PTS_PERFECT; w->events |= EV_PERFECT; }
    phase(w, ok ? PH_SLIDE : PH_DOWN);
}

static void air_step(world *w)
{
    ibex *j = &w->j;
    const hill *h = hill_get(w->hill);
    int was = j->x / Q12_ONE, height = world_height(w);
    j->air_t++;
    lean_step(w, height);
    air_forces(w);
    j->x += j->vx;
    j->y += j->vy;
    if (iabs(j->lean / 256 - LEAN_BEST) <= LEAN_BAND && !j->flip) j->good_t++;
    else if (j->air_t < 34 || j->flare || j->flip) j->good_t++;          /* the way there and the landing are free */
    int x = j->x / Q12_ONE, y = j->y / Q12_ONE, g = hill_y(h, x), mx = h->lip + PX_OF(w->mark);
    if (w->mark && was < mx && x >= mx) w->events |= EV_MARK;
    if (y >= g && j->air_t > 4) {
        if (x > h->gap0 && x < h->gap1) {
            if (y > g + 90) touch_down(w, 1);                           /* into the gorge */
        } else touch_down(w, x >= h->gap1 && was < h->gap1 && y > g + 12);
    }
}

/* after the landing: down the slope and out on the flat, or head over heels */
static void slide_step(world *w)
{
    ibex *j = &w->j;
    const hill *h = hill_get(w->hill);
    int brake = w->phase == PH_DOWN ? 46 : w->ph_t > 40 ? 90 : 24;
    if (w->land == LD_GAP) { j->vx = 0; return; }
    j->vx -= j->vx * brake / Q12_ONE + brake / 8;
    int32_t flag = (h->lip + PX_OF(w->mark)) * Q12_ONE;
    if (w->players == 1 && !w->beat && j->x < flag) {                   /* short of the flag: it stops short of it, for all to see */
        int32_t room = (flag - 26 * Q12_ONE - j->x) / 10;               /* (head over heels past it: it tumbles on) */
        if (j->vx > room) j->vx = room;
    }
    if (j->vx < 0) j->vx = 0;
    j->x += j->vx;
    if (j->x / Q12_ONE > HILL_W - HILL_UP - 300) j->x = (HILL_W - HILL_UP - 300) * Q12_ONE;
    j->y = hill_y(h, j->x / Q12_ONE) * Q12_ONE;
}

void world_step(world *w, int held)
{
    ibex *j = &w->j;
    const hill *h = hill_get(w->hill);
    int pressed = held && !j->held;
    w->events = 0;
    w->t++;
    if (w->over_t) { w->over_t++; return; }
    if (held) { j->free_t = 0; if (w->phase != PH_RUN) j->hold_t++; }
    else { j->free_t++; if (w->phase != PH_RUN) j->hold_t = 0; }
    j->held = held;
    w->ph_t++;
    wind_step(w);
    switch (w->phase) {
    case PH_PAN:
        if (pressed && w->ph_t < PAN_T - 8) w->ph_t = PAN_T - 8;
        if (w->ph_t >= PAN_T) phase(w, PH_GATE);
        break;
    case PH_GATE:
        if (pressed || w->ph_t >= GATE_MAX) { phase(w, PH_RUN); w->events |= EV_GO; j->hold_t = 0; }
        break;
    case PH_RUN: {
        int left = h->run_t - w->ph_t;
        run_frame(h, &j->x, &j->vx);
        j->y = hill_y(h, j->x / Q12_ONE) * Q12_ONE;
        for (int i = 0; i < 3; i++) if (left == (3 - i) * BEAT) w->events |= EV_BEAT1 << i;
        if (pressed && !j->jumped) {
            if (left <= TK_EARLY) push(w, left);
            else w->events |= EV_EARLY;                                 /* too soon: it is heard, and there is time for another */
        }
        if (left <= 0) {                                                /* the lip: along the table, and up */
            int32_t v = j->vx;
            j->vy = v * 680 / Q12_ONE - (j->jumped ? TK_JUMP * j->hold_t / 256 : 0);
            j->x = h->lip * Q12_ONE;
            j->y = h->lip_y * Q12_ONE;
            j->lean = LEAN_START * 256;
            j->lean_v = 0;
            w->events |= EV_AIR;
            phase(w, PH_AIR);
        }
        break;
    }
    case PH_AIR:
        if (pressed && !j->jumped && w->ph_t <= TK_LATE) push(w, -w->ph_t);
        air_step(w);
        break;
    case PH_SLIDE:
    case PH_DOWN:
        slide_step(w);
        if (w->players == 1 && !w->beat) {                              /* beaten by the rival: the end */
            if (w->ph_t >= LOST_T) { w->over_t = 1; w->events |= EV_OVER; }
        } else if (w->ph_t >= SLIDE_T) phase(w, PH_SHOW);
        break;
    case PH_SHOW:
        slide_step(w);
        if (w->ph_t >= SHOW_T || (pressed && w->ph_t > 6)) phase(w, PH_FADE);
        break;
    default:                                                            /* the next one: a friend, or the next hill */
        if (w->ph_t < FADE_T) break;
        if (++w->who < w->players) { next_jump(w); break; }
        w->who = 0;
        if (w->players > 1 && w->stage == HILLS - 1) { w->over_t = 1; w->events |= EV_OVER; break; }
        w->stage++;
        next_hill(w);
        break;
    }
}
