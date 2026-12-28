/*
 * Moonlit Squeak: the test hook's bats (--opt bot=1, botlevel=0..7) and the balance's measure (tests/test_rules.c). They play
 * with the rules' own inputs (a height to fly to, as a finger; a squeak) and know only what the light has shown them: the
 * columns of rock and the moths they have seen, remembered a little wrong. What they see they
 * act on only a reaction later, they decide only every so often, hold their height a little wrong, and a squeak comes a reaction
 * after they have decided on it: a person's errors, not a machine's.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moonlitsqueak/LICENSE.
 */
#include "game.h"
#include <string.h>

/* look: frames between two looks (and up to as many more by lot / 2); react: before a squeak it has decided on is out (and up
 * to half as many more); mem, aim: px it is wrong about a rock, about its own height; need: px of cave it wants to know ahead;
 * care: per cent of the looks in which it thinks of who hears it */
static const struct { int look, react, mem, aim, need, care; } skill[BOT_LEVELS] = {
    {24, 26, 10, 10, 40, 40}, {10, 13, 4, 4, 56, 92}, {7, 10, 2, 2, 52, 100},
    {10, 13, 4, 4, 0, 0}, {10, 13, 4, 4, 56, 0}, {10, 13, 4, 4, 18, 0}, {10, 13, 4, 4, 0, 0}, {2, 8, 0, 0, 130, 100}};

static int rnd(bot_mem *m, int n)
{
    m->rng ^= m->rng << 13, m->rng ^= m->rng >> 17, m->rng ^= m->rng << 5;
    return n > 0 ? (int)(m->rng % (uint32_t)n) : 0;
}
static int off(bot_mem *m, int r) { return rnd(m, 2 * r + 1) - r; }
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

void bot_reset(bot_mem *m, uint32_t seed)
{
    memset(m, 0, sizeof *m);
    m->rng = seed * 2654435761u | 1;
    m->goal = 128 * Q8;
}

/* what the light shows it now */
static void see(const world *w, bot_mem *m, int level)
{
    int all = level == 6;
    int32_t cam = w->cam / Q8;
    for (int32_t x = (cam + BAT_X - 12) & ~3; x < cam + BAT_X + RING_R + 60; x += 4) {
        int k = (int)(x >> 2) & (BOT_COLS - 1), a = cave_roof(w, x), b = cave_floor(w, x);
        if (m->col_x[k] != x) m->col_x[k] = x, m->has[k] = 0;
        if (!(m->has[k] & 1) && (all || world_light(w, x, a - 1))) m->since[k] = w->t, m->has[k] |= 1, m->roof[k] = (uint8_t)clampi(a + off(m, skill[level].mem), 24, 235);
        if (!(m->has[k] & 2) && (all || world_light(w, x, b))) m->since[k] = w->t, m->has[k] |= 2, m->floor[k] = (uint8_t)clampi(b + off(m, skill[level].mem), 24, 235);
    }
    for (int i = 0; i < OBJS; i++) {
        const obj *o = &w->o[i];
        if (world_glint(w, o)) {                        /* the point alone: how far that rock comes down, or up */
            int32_t sx = (o->x / Q8) & ~3;
            int c = (int)(sx >> 2) & (BOT_COLS - 1), y = clampi((int)(o->y / Q8) + off(m, skill[level].mem), 24, 235);
            if (m->col_x[c] == sx && !(m->has[c] & (o->flip ? 1 : 2))) {
                m->since[c] = w->t, m->has[c] |= o->flip ? 1 : 2;
                if (o->flip) m->roof[c] = (uint8_t)y;
                else m->floor[c] = (uint8_t)y;
            }
        }
        if ((o->kind != O_MOTH && o->kind != O_GOLD && o->kind != O_FIG) || o->state == S_GO) continue;
        int32_t x = o->x / Q8;
        int k = o->id & 15;
        if (m->moth_id[k] == o->id || x > cam + BAT_X + RING_R + 20 || (o->kind == O_MOTH && !all && !world_light(w, x, o->y / Q8))) continue;
        m->moth_id[k] = o->id, m->moth_x[k] = x, m->moth_y[k] = (int16_t)(o->y / Q8 + off(m, skill[level].mem));
    }
}

/* px of cave it knows ahead */
static int known(const world *w, const bot_mem *m)
{
    int32_t bx = w->cam / Q8 + BAT_X;
    int d = 0;
    for (; d < RING_R + 40; d += 4) {
        int32_t x = (bx + d) & ~3;
        int k = (int)(x >> 2) & (BOT_COLS - 1);
        if (m->col_x[k] != x || m->has[k] != 3) break;
    }
    return d;
}

static int wants_squeak(const world *w, bot_mem *m, int level, int ahead)
{
    int32_t bx = w->cam / Q8 + BAT_X;
    int by = (int)(w->y / Q8), need = skill[level].need + skill[level].react * world_speed(w) / Q8, avoid = 0, crystal = 0, soon = 0;
    int loud = LOUD_R + 4 + skill[level].react * world_speed(w) / Q8;   /* who will hear a squeak decided on now */
    if (level == 3) return 1;
    if (level == 6) return 0;
    if (level < 3 || level == 7)
        for (int i = 0; i < OBJS; i++) {
            const obj *o = &w->o[i];
            int dx = (int)(o->x / Q8 - bx), dy = (int)(o->y / Q8) - by, d2 = dx * dx + dy * dy;
            if (!o->kind || o->state == S_GO || o->state == S_DONE || dx < -8) continue;
            if (o->kind == O_OWL && o->state == S_REST) {
                if (d2 < loud * loud) avoid = 1;
                else if (dx < loud + 50 && ahead < dx + 40) soon = 1;
            }
            if (o->kind == O_OWL && o->state == S_HEARD) avoid = 1;
            if (o->kind == O_GOLD && level < 3) {
                if (d2 < loud * loud) avoid = 1;
                else if (dx < loud + 44 && ahead < dx + 24) soon = 1;
            }
            if (o->kind == O_STONE && world_light(w, o->x / Q8, o->y / Q8) && dx > 10 && d2 < loud * loud) avoid = 1;
            if (o->kind == O_CRYSTAL && o->state == S_REST && d2 < loud * loud * 3 / 4) crystal = 1;
        }
    if (rnd(m, 100) >= skill[level].care) avoid = crystal = soon = 0;
    if (ahead < need) return !(avoid && ahead > (level == 7 ? 84 : need * 45 / 100));
    return !avoid && (soon || (crystal && ahead < 130));
}

static void steer(const world *w, bot_mem *m, int level)
{
    int32_t bx = w->cam / Q8 + BAT_X;
    int by = (int)(w->y / Q8), v = world_speed(w), lo = 0, hi = 255, want = -1, best = 1000, near = 130;
    for (int d = 0; d < 110; d += 4) {
        int32_t x = (bx + d) & ~3;
        int k = (int)(x >> 2) & (BOT_COLS - 1), lead = (d - 12) * Q8 / v - 7, reach = lead > 0 ? lead * 3 / 2 : 0;      /* how far it could still go by then */
        if (m->col_x[k] != x || w->t < m->since[k] + skill[level].react) continue;
        int a = m->has[k] & 1 ? m->roof[k] + 11 : 0, b = m->has[k] & 2 ? m->floor[k] - 11 : 255;
        if (a > b) a = b = (a + b) / 2;
        if (a - reach > lo) lo = a - reach;
        if (b + reach < hi) hi = b + reach;
        if (d == 48 && m->has[k] == 3) near = (a + b) / 2;
        else if (d == 48) near = m->has[k] == 1 ? a + 24 : m->has[k] == 2 ? b - 24 : by;
    }
    for (int i = 0; i < 16 && level != 7; i++) {
        int dx = (int)(m->moth_x[i] - bx);
        if (m->moth_id[i] && dx > -4 && dx < 130 && dx < best) best = dx, want = m->moth_y[i];
    }
    if (want < 0) want = near;
    for (int i = 0; i < OBJS; i++) {                    /* an owl on its way: out of its line; a stone falling before it */
        const obj *o = &w->o[i];
        int dx = (int)(o->x / Q8 - bx);
        if (o->kind == O_OWL && (o->state == S_HEARD || o->state == S_GO) && dx > -10) {
            int up = o->lane - 30, down = o->lane + 30;
            if (by <= o->lane ? up > lo - 6 : down > hi + 6) { if (hi > up) hi = up; want = up; }
            else { if (lo < down) lo = down; want = down; }
        }
        if (o->kind == O_STONE && (o->state == S_HEARD || o->state == S_GO) && dx > -6 && dx < 60) {
            int f = dx * Q8 / v, y = (int)(o->y / Q8);
            if (o->state == S_HEARD) f -= STONE_T - o->t;
            if (f > 0) y += f * (o->state == S_GO ? (int)(o->v / 2) : 0) / 128 + STONE_G * f * f / 512;
            if (y > by) { if (hi > y - 22) hi = y - 22; } else if (lo < y + 22) lo = y + 22;
        }
    }
    if (lo > hi) lo = hi = (lo + hi) / 2;
    m->goal += ((clampi(want, lo, hi) + m->aim) * Q8 - m->goal) / 4;    /* (a hand, not a jump) */
}

/* the proof's steering: the best way through all it knows, no steeper than 7/10 of what the d-pad flies, as far from the
 * rock as it gets; what it does not know is free (until the ring comes). A row is 2 px, a step 8 px of cave */
#define ROWS 104
#define STEPS 20
static void plan(const world *w, bot_mem *m)
{
    int32_t bx = w->cam / Q8 + BAT_X, cost[2][ROWS];
    int v = world_speed(w), by = (int)(w->y / Q8), most = clampi(8 * (PAD_V * 7 / 10) / v / 2, 1, 12), best = 0;
    uint8_t to[STEPS][ROWS];
    const obj *near[OBJS];
    int n = 0;
    memset(cost, 0, sizeof cost);
    for (int i = 0; i < OBJS; i++) {
        int dx = (int)(w->o[i].x / Q8 - bx);
        if ((w->o[i].kind == O_OWL || (w->o[i].kind == O_STONE && w->o[i].state != S_REST)) && w->o[i].state != S_DONE && dx > -30 && dx < 200) near[n++] = &w->o[i];
    }
    for (int s = STEPS - 1; s >= 0; s--) {
        int lo = 0, hi = 255, d = s * 8;
        for (int e = -8; e < 12; e += 4) {              /* the rock over the bat's length */
            int32_t x = (bx + d + e) & ~3;
            int k = (int)(x >> 2) & (BOT_COLS - 1);
            if (m->col_x[k] != x || w->t < m->since[k] + skill[7].react) continue;
            if ((m->has[k] & 1) && m->roof[k] > lo) lo = m->roof[k];
            if ((m->has[k] & 2) && m->floor[k] < hi) hi = m->floor[k];
        }
        for (int r = 0; r < ROWS; r++) {
            int y = 28 + r * 2, room = y - lo < hi - y ? y - lo : hi - y, c = room < 5 ? 20000 : room < 24 ? (24 - room) * (24 - room) : 0;
            for (int i = 0; i < n; i++) {
                const obj *o = near[i];
                int dx = (int)(o->x / Q8 - bx), dy = (int)(o->y / Q8) - y, f = d * Q8 / v;
                if (o->kind == O_OWL && o->state == S_REST && dx - d < 26 && d - dx < 26 && dy < 24) c += 2000;
                if (o->kind == O_OWL && (o->state == S_HEARD || o->state == S_GO) && dx > -20) {
                    int meet = o->state == S_GO ? dx * Q8 / OWL_V : clampi(OWL_WAKE_T - o->t, 0, 30) + OWL_AHEAD * Q8 / OWL_V, off = y - o->lane;
                    if (f - meet < 14 && meet - f < 14 && off < 26 && off > -26) c += (4000 - (off < 0 ? -off : off) * 100) / (o->state == S_GO ? 1 : 8);
                }
                if (o->kind == O_STONE && (o->state == S_HEARD || o->state == S_GO) && dx - d < 24 && d - dx < 24) {
                    int g = o->state == S_GO ? f : f - (STONE_T - o->t), at = (int)(o->y / Q8);
                    if (g > 0) at += (int)((o->state == S_GO ? o->v * g : 0) + STONE_G * g * g / 2) / Q8;
                    if (g > -4 && at - y < 26 && y - at < 34) c += 3000;
                }
            }
            int32_t least = 1 << 30;
            for (int g = -most; g <= most && s < STEPS - 1; g++) {
                int q = r + g;
                if (q < 0 || q >= ROWS || cost[(s + 1) & 1][q] + (g < 0 ? -g : g) >= least) continue;
                least = cost[(s + 1) & 1][q] + (g < 0 ? -g : g), to[s][r] = (uint8_t)q;
            }
            cost[s & 1][r] = c + (s < STEPS - 1 ? least : 0);
        }
    }
    best = clampi((by - 28) / 2, 0, ROWS - 1);
    for (int s = 0; s < 2; s++) best = to[s][best];
    m->goal = (28 + best * 2) * Q8;
}

void bot_decide(const world *w, bot_mem *m, int level, input *in)
{
    *in = (input){0};
    if (w->over_t) return;                              /* (nothing flies any more: its speed is 0) */
    level = clampi(level, 0, BOT_LEVELS - 1);
    see(w, m, level);
    if (m->press > 0 && --m->press == 0) in->squeak = 1;
    if (m->look > 0) m->look--;
    else {
        m->look = skill[level].look + rnd(m, skill[level].look / 2 + 1);
        m->aim = off(m, skill[level].aim);
        if (!m->press && w->wait < skill[level].react && wants_squeak(w, m, level, known(w, m)))
            m->press = skill[level].react + rnd(m, skill[level].react / 2 + 1);
    }
    if (level == 7) { if (w->t % 3 == 0) plan(w, m); }
    else steer(w, m, level);
    in->follow = 1;
    in->goal = m->goal;
}
