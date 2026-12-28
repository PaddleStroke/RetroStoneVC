/*
 * Kangaroo Rounds: the test hook's players (--opt bot=N, botlevel=0..3) and the balance's measure (tests/test_rules.c). They
 * press the player's two buttons with a person's limits: they see a tell only after a reaction time that varies, take it for
 * another one now and then, and miss the moment they aim at by some frames. Level 3 looks at nothing and mashes.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE.
 */
#include "game.h"

/* frames to react (react +- vary), the error of the moment (+- err, small ones more often), a tell misread (%), how long
 * before the blow it wants to hop (0: at once), fooled by a feint or the spikes (%), pokes a guard (per 1000 frames) */
static const struct { int react, vary, err, misread, aim, fooled, poke; } skill[BOT_LEVELS] = {
    {26, 9, 9, 30, 0, 50, 9}, {20, 5, 6, 6, 17, 28, 1}, {16, 3, 4, 2, 11, 10, 0}, {0, 0, 0, 0, 0, 0, 0}};

static int around(brain *a, int n) { return (rs_rng_range(&a->rng, 2 * n + 1) + rs_rng_range(&a->rng, 2 * n + 1)) / 2 - n; }
static int roll(brain *a, int percent) { return rs_rng_range(&a->rng, 100) < percent; }

static void plan(brain *a, int press, int in)
{
    a->press = press;
    a->press_in = in < 0 ? 0 : in;
}

static void versus(world *w, int p, int level)
{
    brain *a = &w->ai[p];
    const boxer *me = &w->h[p], *it = &w->h[!p];
    if (a->press_in >= 0 || --a->wait > 0) return;
    a->wait = 8 + rs_rng_range(&a->rng, skill[level].react + 14);
    if (me->act == A_HOP) {
        if (it->act == A_JAB || it->act == A_BOUNCE || roll(a, 30)) plan(a, 2, 0);
    } else if (it->act == A_KICK && it->t < 6) plan(a, 1, 0);
    else if (roll(a, 60)) plan(a, roll(a, 50) ? 1 : 2, 0);
}

/* the more moves a rival has, the longer one looks before choosing */
static int doubt(const world *w)
{
    int n = 0;
    for (int k = 0; k < K_COUNT; k++) n += rivals[w->who].tell[k] > 0;
    return n - 1;
}

static void see(world *w, int p, int level)
{
    brain *a = &w->ai[p];
    const boxer *me = &w->h[p], *b = &w->h[!p];
    int left = b->dur - b->t, err = skill[level].err, aim = skill[level].aim, wrong = skill[level].misread * (2 + doubt(w)) / 3;
    if (!level && !(w->known >> b->kind & 1)) wrong += 20;      /* never seen before */
    switch (b->act) {
    case A_TELL:
        if (b->blow) {                                  /* the second, the third: they know the rhythm */
            if (!roll(a, wrong)) plan(a, 1, left - (aim ? aim : 14) + around(a, err));
            else plan(a, 2, 0);
        } else if (b->kind == K_FEINT) {
            if (roll(a, skill[level].fooled)) plan(a, 1, left - (aim ? aim : left) + around(a, err));
        } else {
            int boop = KIND_OPEN(b->kind);
            if (roll(a, wrong)) { if (!roll(a, 35)) plan(a, boop ? 1 : 2, around(a, err)); return; }
            if (b->kind == K_BIG && level && roll(a, 40)) boop = 0;     /* both answers are good */
            if (boop) plan(a, 2, level == 2 ? left - JAB_HIT - 12 + around(a, err) : around(a, err));
            else plan(a, 1, aim ? left - aim + around(a, err) : around(a, err));
        }
        break;
    case A_CURL:
        if (roll(a, skill[level].fooled)) plan(a, 2, around(a, err));
        break;
    case A_OPEN: case A_LAUGH: case A_NAP: case A_GLOAT:
        if (roll(a, wrong)) return;
        if (me->act == A_DIZZY) plan(a, 2, me->dur - me->t + 4 + around(a, err));
        else plan(a, 2, 0);
        break;
    default:
        break;
    }
}

void bot_decide(world *w, int p, int level, input *in)
{
    brain *a = &w->ai[p];
    const boxer *b = &w->h[!p];
    in->hop = in->boop = 0;
    if (level < 0 || level >= BOT_LEVELS) level = 1;
    if (w->phase != PH_FIGHT || w->stop) return;
    if (level == 3) {
        if (--a->wait <= 0) {
            a->wait = 9 + rs_rng_range(&a->rng, 12);
            in->hop = roll(a, 40), in->boop = !in->hop;
        }
        return;
    }
    if (w->hold) {                                      /* the first lesson waits: so do they, a moment */
        if (w->hold > 40) in->hop = w->sign == SIGN_HOP, in->boop = !in->hop;
        return;
    }
    if (w->players == 2) {
        versus(w, p, level);
    } else {
        if (a->seq != b->seq) {
            a->seq = b->seq;
            /* the blow after a tell is no news, nor is the opening after a blow they saw miss */
            int known = b->act == A_BLOW || (b->act == A_TELL && b->blow);
            a->wait = known ? 1 : skill[level].react + around(a, skill[level].vary) + (b->act == A_TELL ? doubt(w) * 3 / 2 : 0);
            if (b->act == A_OPEN) a->wait = a->wait * 2 / 3;
            if (!known) a->press_in = -1;
        }
        if (a->wait > 0 && --a->wait == 0) see(w, p, level);
        if (b->act == A_GUARD && a->press_in < 0 && rs_rng_range(&a->rng, 1000) < skill[level].poke) plan(a, 2, 0);
    }
    if (a->press_in >= 0 && a->press_in-- == 0) {
        in->hop = a->press == 1;
        in->boop = !in->hop;
    }
}
