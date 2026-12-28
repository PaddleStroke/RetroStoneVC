/*
 * Meerkat Freeze: the test hook's players (--opt bot=N, botlevel=0..3) and the balance's measure (tests/test_rules.c).
 * They hold and let go of the one button with a person's limits: they see what the bird does some frames late, now and
 * then much too late, and only the better ones think of the ants and of the grass.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/meerkatfreeze/LICENSE.
 */
#include "game.h"

/* late: frames to see a change, from .. to; slip: per cent of the turns seen SLIP_T later still; go: frames after a look
 * before it runs again, from .. to; gold: it already stops at the gold "?" or the knocks, per cent of the turns */
#define SLIP_T 40
static const struct { int late0, late1, slip, go0, go1, gold; } skill[BOT_LEVELS] = {
    {20, 36, 25, 30, 70, 65}, {14, 22, 6, 14, 30, 20}, {12, 17, 2, 8, 16, 0}, {18, 18, 0, 12, 12, 0}};

/* a number for this turn of the bird, the same all through it */
static uint32_t dice(const world *w, int player, int what)
{
    uint32_t h = w->seed ^ (uint32_t)(w->looks * 64 + w->turns) * 73856093u ^ (uint32_t)(player * 16 + what) * 19349663u;
    h ^= h >> 13, h *= 0x5bd1e995u;
    return h ^ h >> 15;
}

void bot_decide(const world *w, int player, int level, input *in)
{
    const meerkat *m = &w->m[player];
    const watcher *a = &w->w[w->act];
    level = level < 0 ? 0 : level >= BOT_LEVELS ? BOT_LEVELS - 1 : level;
    in->run = 0;
    if (w->phase != PH_PLAY || m->out || m->lock || m->state == MS_DIG) return;
    int late = skill[level].late0 + (int)(dice(w, player, 0) % (uint32_t)(skill[level].late1 - skill[level].late0 + 1));
    int go = skill[level].go0 + (int)(dice(w, player, 1) % (uint32_t)(skill[level].go1 - skill[level].go0 + 1));
    int wary = (int)(dice(w, player, 2) % 100u) < skill[level].gold, x = (int)(m->x / Q8_ONE), stop = x + slide_px(m->v);
    if ((int)(dice(w, player, 3) % 100u) < skill[level].slip) late += SLIP_T;
    int awake = (a->state == WS_RED || a->state == WS_LOOK) && a->woke >= late;
    int half = a->state == WS_HALF && a->t >= late;
    if (a->state == WS_RED && (a->kind == WK_VULTURE || a->kind == WK_HORNBILL)) half = a->t + 18 >= late;      /* (told before) */
    if (a->state == WS_AWAY && w->looks && a->t < go && m->v == 0) return;
    in->run = !(awake || (a->state == WS_HALF && half && wary));
    if (level == 0) return;
    /* ants: not a place to stop; if they are just ahead when the bird stirs, rather stop before them */
    if (half || awake) {
        const zone *in_ants = zone_at(&w->f, stop, Z_ANTS);
        if (in_ants) {                                  /* out of them, if there is time */
            int v = m->v < RUN_BASE ? RUN_BASE : m->v;
            in->run = !awake || (in_ants->x + in_ants->w - x) * Q8_ONE < v * (world_waking(w) - 12);
        }
        else
            for (int i = 0; i < w->f.zones; i++) {
                const zone *z = &w->f.z[i];
                if (z->kind == Z_ANTS && z->x > stop && z->x - stop < 64) in->run = 0;
            }
    }
    /* grass: run on inside it, or into it while there is time */
    if (level == 2 && awake) {
        const zone *g = zone_at(&w->f, x, Z_GRASS);
        if (g) in->run = stop + 4 < g->x + g->w;
        else if (world_waking(w) && m->v > 0)
            for (int i = 0; i < w->f.zones; i++) {
                const zone *z = &w->f.z[i];
                if (z->kind == Z_GRASS && z->x > x && (z->x - x) * Q8_ONE < m->v * (world_waking(w) - 4)) in->run = 1;
            }
    }
}
