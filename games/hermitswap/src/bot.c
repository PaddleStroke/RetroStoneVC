/*
 * Hermit Swap: the test hook's crab (--opt bot=1, botlevel=0..3) and the balance's measure (tests/test_rules.c).
 * It has a player's limits: it sees no further than a phone's screen, its thumb is some frames early or late at every jump,
 * it needs a moment to think of a swap, and now and then it does not react at all. Level 3 makes no mistakes: it is there
 * to prove that a beach can be passed.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hermitswap/LICENSE.
 */
#include "game.h"
#include <stddef.h>

#define SIGHT 180               /* px of beach ahead of the crab on a phone held upright */
/* the thumb's error (frames, one standard deviation, x 10); per cent of the things it misses; frames to think of a swap */
static const struct { int err, miss, think; } skill[BOT_LEVELS] = {{85, 12, 38}, {42, 3, 20}, {24, 1, 11}, {0, 0, 1}};
static const int JUMP[SHELLS] = T_JUMP, GRAV[SHELLS] = T_GRAV;
/* how well a shell does in a section: for a careful player, and for one who trusts his thumb and wants to be fast */
static const int8_t worth[2][SECTIONS][SHELLS] = {
    {{3, 3, 3, 1}, {1, 2, 2, 5}, {1, 0, 6, 1}, {2, 6, 2, 0}, {1, 3, 1, 6}, {1, 2, 2, 5}, {6, 2, 2, 1}},
    {{4, 3, 3, 1}, {4, 2, 3, 2}, {1, 0, 6, 1}, {2, 6, 2, 0}, {4, 3, 2, 5}, {4, 2, 3, 2}, {6, 2, 2, 0}}};
static const int8_t pace[SHELLS] = {3, 2, 2, 0};              /* between two sections, the tide near */

static uint32_t mix(uint32_t a, uint32_t b)
{
    uint32_t h = (a ^ 0x9e3779b9u) * 2654435761u ^ (b * 0x85ebca6bu);
    h ^= h >> 15, h *= 0x2c1b3c6du, h ^= h >> 12, h *= 0x297a2d39u;
    return h ^ (h >> 15);
}
/* a bell curve from the sum of six: standard deviation 100 */
static int bell(uint32_t h)
{
    int s = 0;
    for (int i = 0; i < 6; i++) s += (int)(mix(h, (uint32_t)i + 7) % 283);
    return s - 846;
}

static int value(const world *w, int shell, int ahead, int level, int taste)
{
    const section *s = world_section(w, ahead);
    int v = s ? worth[level > 1][s->kind][shell] : 2;
    if (shell == SH_BELL && s) {                        /* is there time for a bell? */
        static const int run[SHELLS] = T_RUN;
        int x = (int)(w->c.x >> 8), len = s->x1 - (s->x0 > x ? s->x0 : x);
        if (tide_gap(w) < (level > 1 ? 200 : 100) || len * (tide_speed(w) - run[shell]) / run[shell] > tide_gap(w) - (level > 1 ? 170 : 80)) v -= 5;
    }
    if (shell == SH_BELL && s && (taste == 1 || (taste == 2 && s->kind != SE_WALLS))) v = -5;
    return v;
}

/* the next thing it has to jump over, or onto; NULL */
static const thing *next_thing(const world *w, int x)
{
    const thing *b = NULL;
    const crab *c = &w->c;
    for (int i = 0; i < THINGS; i++) {
        const thing *t = &w->th[i];
        int tx = thing_x(t);
        if (!t->kind || t->dead || tx < x || tx > x + SIGHT) continue;
        if (c->worn == SH_BELL || t->kind == TH_SHELL) continue;
        if (t->kind == TH_GULL && t->v) continue;
        if (t->kind == TH_PLANK && !c->worn) continue;
        if (t->kind == TH_WALL && c->worn == SH_WHEEL && c->vx >= SMASH_V + 20) continue;
        if (t->kind == TH_URCHIN && !c->worn && t->y < sand_y(w, tx) - 8 && c->y > (t->y + 8) * Q8_ONE) continue;  /* up on the boardwalk */
        if (t->kind == TH_JELLY && (c->worn == SH_WHEEL)) continue;
        if (!b || tx < thing_x(b)) b = t;
    }
    return b;
}

input bot_decide(const world *w, botmind *m, int level)
{
    input in = {0, 0};
    const crab *c = &w->c;
    level = level < 0 ? 0 : level >= BOT_LEVELS ? BOT_LEVELS - 1 : level;
    int x = (int)(c->x >> 8), s = c->worn;

    /* the swap: the better shell for what comes, in time for it */
    const section *se = world_section(w, 0);
    int now = se && se->x0 - x < 60 ? 1 : 0, want = 0;
    if (now && value(w, c->claw, 0, level, m->taste) > value(w, s, 0, level, m->taste)) want = 1;
    if (!now && level && tide_gap(w) < (level > 1 ? 400 : 250) && pace[c->claw] > pace[s]) want = 1;
    if (!s && c->claw && !want && tide_gap(w) < 60) want = 1;
    for (int i = 0; i < THINGS && level; i++) {          /* a shell ahead: the worst of the three goes into the claw */
        const thing *t = &w->th[i];
        if (t->kind != TH_SHELL || t->dead || t->x < x || t->x - x > 70 || !c->claw || !s || t->v == s || t->v == c->claw) continue;
        int a = value(w, s, 0, level, m->taste) + value(w, s, 1, level, m->taste), b = value(w, c->claw, 0, level, m->taste) + value(w, c->claw, 1, level, m->taste);
        want = a < b;
    }
    for (int i = 0; i < THINGS && want && level && s == SH_BELL; i++) {         /* not off with the bell in front of an urchin */
        const thing *t = &w->th[i];
        int d = thing_x(t) - x;
        if ((t->kind == TH_URCHIN || t->kind == TH_GULL || t->kind == TH_WALL) && !t->dead && d > -10 && d < (t->kind == TH_GULL ? 90 : 50)) want = 0;
    }
    if (!want) m->swap_in = 0;
    else if (!m->swap_in) m->swap_in = 1 + skill[level].think + (int)(mix(w->seed, (uint32_t)w->t) % (unsigned)(skill[level].think + 1)) / 2;
    else if (--m->swap_in <= 1 && c->swap_t >= SWAP_WAIT) in.swap = 1, m->swap_in = 0;

    /* the jump */
    if (m->hold > 0) { m->hold--; in.jump = 1; return in; }
    const thing *t = next_thing(w, x);
    if (!t || t->id == m->skip || (c->air && !c->wet)) return in;
    uint32_t h = mix(w->seed, (uint32_t)t->id);
    if ((int)(h % 100) < skill[level].miss) { m->skip = t->id; return in; }
    int up = JUMP[s] / GRAV[s], v = (int)c->vx + (t->kind == TH_GULL ? GULL_V : 0);
    int two = 0;                                        /* a pair of urchins: aim between them */
    for (int i = 0; i < THINGS; i++)
        if (w->th[i].kind == TH_URCHIN && !w->th[i].dead && w->th[i].x - t->x == 14 && t->kind == TH_URCHIN) two = 7;
    int d = thing_x(t) + two - x, lead = up;
    if (c->wet) lead = up * 3 / 4;
    if (t->kind == TH_WALL || t->kind == TH_PLANK) d -= HALF_W, lead = t->h > 40 ? up - 2 : up * 2 / 3;
    int late = bell(h) * skill[level].err / 1000 + m->shift;
    if (d > v * (lead - late) / Q8_ONE) return in;
    m->skip = t->id;
    m->hold = up;
    in.jump = 1;
    return in;
}
