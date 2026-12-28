/*
 * Weasel, Again: the test hook's player (--opt bot=1, botlevel=0..2) and the balance's measure (tests/test_rooms.c). It
 * knows each room's best (solutions.h) and plays it with the player's own inputs, one self after the other; the lower
 * levels think longer and waste loops: they wander, let the time run out, and send everybody home when it went wrong.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/weaselagain/LICENSE.
 */
#include "game.h"
#include "solutions.h"
#include <string.h>

/* frames it looks before a loop, wasted loops in a hundred: in the first room, more in each room after */
static const struct { int think, waste, more; } skill[BOT_LEVELS] = {{120, 34, 2}, {60, 14, 1}, {24, 0, 0}};

static uint32_t mix(uint32_t a, uint32_t b)
{
    a ^= b * 2654435761u;
    a ^= a >> 15;
    a *= 2246822519u;
    return a ^ a >> 13;
}

int bot_step(int room, int lap, int part, int beat)
{
    const char *s = solutions[room][part];
    int n = (int)strlen(s), c = beat < n ? s[beat] : '.';
    int d = c == 'U' ? O_UP : c == 'R' ? O_RIGHT : c == 'D' ? O_DOWN : c == 'L' ? O_LEFT : O_NONE;
    return (lap & 1) && (d == O_RIGHT || d == O_LEFT) ? O_RIGHT + O_LEFT - d : d;
}

void bot_decide(const world *w, bot_mem *m, int level, uint32_t seed, input *in)
{
    memset(in, 0, sizeof *in);
    in->target = -1;
    level = level < 0 ? 0 : level >= BOT_LEVELS ? BOT_LEVELS - 1 : level;
    if (w->phase != PH_READY && w->phase != PH_RUN) return;
    if (m->loop != w->loops) {                          /* a new loop: what will this self do? */
        int done = 0;
        m->loop = w->loops;
        for (int i = 0; i < w->self; i++) done += m->part[i] >= 0;
        int waste = (int)(mix(seed, (uint32_t)w->loops) % 100) < skill[level].waste + skill[level].more * w->room;
        m->home = done >= w->g.par;                     /* everybody has played, and no sandwich: again from nothing */
        if (m->home) done = 0;
        m->part[m->home ? 0 : w->self] = waste ? -1 : done;
    }
    if (w->phase == PH_READY && w->t < POP_T + skill[level].think) return;
    if (m->home && w->self) { in->fresh = 1; m->home = 0; return; }
    int part = m->part[w->self], b = w->now.beat;
    if (part < 0) {                                     /* lost: it runs about */
        in->dir = 1 + (int)(mix(seed ^ 77u, (uint32_t)(w->loops * 16 + b / 5)) % 4);
        if (b > 30) in->again = 1;
        return;
    }
    in->dir = bot_step(w->room, w->lap, part, b);
    if (w->phase == PH_READY) in->again = 1;            /* (the clock starts, even if it begins by waiting) */
    else if (part < w->g.par - 1 && b > 1 && b >= (int)strlen(solutions[w->room][part])) in->again = 1;   /* (the last one watches) */
}
