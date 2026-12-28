/*
 * Hippo Hose: the test hook's hippos (--opt bot=N, botlevel=0..2) and the balance's measure (tests/test_rules.c). They
 * play with the rules' own inputs (a finger on the house or on the street), with a person's limits: they look around only
 * every so often, act on what they saw with a delay, their finger lands beside the point they meant, and now and then
 * they do not see a thing at all. Nothing here is frame-perfect.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hippohose/LICENSE.
 */
#include "game.h"
#include <string.h>

typedef struct skill {
    int look;                   /* frames between two looks */
    int miss;                   /* finger error, px each way */
    int blind;                  /* per cent of the looks that see nothing new */
    int notice;                 /* frames before somebody at a window is noticed */
    int margin;                 /* frames kept in hand when somebody jumps */
    int thirst;                 /* it goes to drink under this much water */
} skill;
static const skill skills[BOT_LEVELS] = {{42, 26, 30, 80, 10, 0}, {25, 14, 12, 40, 30, 40}, {15, 8, 4, 20, 40, 70}};

/* a number that depends on the run, the moment and the player only (the bot keeps no state of its own) */
static uint32_t noise(const world *w, int player, int salt)
{
    uint32_t v = w->seed * 2654435761u ^ (uint32_t)(w->t * 40503 + player * 9176 + salt * 7919);
    v ^= v >> 15; v *= 0x2c1b3c6du; v ^= v >> 12; v *= 0x297a2d39u; v ^= v >> 15;
    return v;
}
static int slip(const world *w, int player, int salt, int px)
{
    uint32_t v = noise(w, player, salt);                /* two dice: small errors more often than big ones */
    return ((int)(v % (uint32_t)(px + 1)) + (int)((v >> 12) % (uint32_t)(px + 1))) - px;
}
static int iabs(int v) { return v < 0 ? -v : v; }

/* another hippo is nearer to x than player is (they share the work) */
static int nearer(const world *w, int player, int x)
{
    int d = iabs((int)(w->h[player].x / Q8_ONE) - x);
    for (int p = 0; p < w->players; p++) {
        int e = iabs((int)(w->h[p].x / Q8_ONE) - x);
        if (p != player && (e < d || (e == d && p < player))) return 1;
    }
    return 0;
}

void bot_decide(world *w, int player, int level, input *in)
{
    const skill *s = &skills[level < 0 ? 0 : level >= BOT_LEVELS ? BOT_LEVELS - 1 : level];
    const hippo *h = &w->h[player];
    input *cmd = &w->bot[player];
    int x = (int)(h->x / Q8_ONE);
    *in = *cmd;
    if (w->phase != PH_FIRE || w->pt < 0) { memset(cmd, 0, sizeof *cmd); cmd->walk = -1; *in = *cmd; return; }
    if ((w->t + player * 11 + (int)(noise(w, player, 0) % 5)) % s->look) return;
    if ((int)(noise(w, player, 1) % 100) < s->blind) return;
    /* somebody in the air or at a window: is it time to go? */
    int who = -1, left = 0;
    for (int k = 0; k < JUMPERS; k++) {
        const jumper *j = &w->j[k];
        int t;
        if (j->state == JS_WAVE && j->t > s->notice) t = (WAVE_T > j->t ? WAVE_T - j->t : 0) + FALL_T(j->cell / COLS_MAX);
        else if (j->state == JS_FALL) t = FALL_T(j->cell / COLS_MAX) - j->t;
        else continue;
        int jx = (int)(j->x / Q8_ONE), way = iabs(jx - x) * Q8_ONE / HIPPO_V;
        if (way > t + 12 || nearer(w, player, jx)) continue;     /* too late, or another's */
        if (who < 0 || t < left) { who = k; left = t; }
    }
    memset(cmd, 0, sizeof *cmd);
    cmd->walk = -1;
    if (who >= 0) {
        int jx = (int)(w->j[who].x / Q8_ONE), way = iabs(jx - x) * Q8_ONE / HIPPO_V;
        if (way + s->margin + s->look * 2 >= left || w->j[who].state == JS_FALL) {
            cmd->walk = iabs(jx - x) > 8 ? jx + slip(w, player, 2, s->miss * 2 / 3) : x;
            *in = *cmd;
            return;
        }
    }
    int hy = hydrant_near(w, x);
    if (h->water <= s->thirst || (iabs(hy - x) < DRINK_R && h->water < TANK * 8 / 10)) {
        cmd->walk = hy;
        *in = *cmd;
        return;
    }
    int best = -1, cost = 0;
    for (int i = 0; i < CELLS; i++) {
        const cell *c = &w->c[i];
        if (!cell_used(w, i) || (!c->heat && !(level > 0 && c->smoke))) continue;
        int taken = 0, k = iabs(cell_x(w, i) - x);
        for (int p = 0; p < w->players; p++)
            taken |= p != player && w->bot[p].aim && iabs(w->bot[p].ax - cell_x(w, i)) < CELL_W / 2 &&
                     iabs(w->bot[p].ay - cell_y(i)) < CELL_H / 2;
        if (taken) k += 200;
        if (level > 0) k -= fire_level(c) == 2 ? 50 : fire_level(c) == 3 ? 40 : 0;    /* the first-time player: the nearest */
        if (h->spray && iabs(h->ax - cell_x(w, i)) < CELL_W / 2 && iabs(h->ay - cell_y(i)) < CELL_H / 2) k -= 70;
        if (best < 0 || k < cost) { best = i; cost = k; }
    }
    if (best >= 0) {
        cmd->aim = 1;
        cmd->ax = cell_x(w, best) + slip(w, player, 3, s->miss);
        cmd->ay = cell_y(best) + slip(w, player, 4, s->miss);
        if (cmd->ay >= FACADE_Y) cmd->ay = FACADE_Y - 1;
    }
    *in = *cmd;
}
