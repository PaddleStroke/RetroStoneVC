/*
 * Panda Plates: the test hook's pandas (--opt bot=N, botlevel=0..2) and the balance's measure (tests/test_rules.c). They
 * play with the rules' own inputs (a pole to run to, as a tap), with a player's limits: they look around only every so
 * often, act on the wobble they see, now and then miss it, and now and then touch the pole beside the one they mean.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pandaplates/LICENSE.
 */
#include "game.h"

/* frames between two looks, the wobble level it reacts to, how full it fills before it may leave (per cent), the looks
 * out of 100 in which it sees nothing, those in which it takes the pole beside */
static const struct { int look, level, enough, miss, slip; } skill[BOT_LEVELS] = {{40, 2, 100, 25, 8}, {24, 1, 80, 12, 3},
                                                                                {12, 1, 72, 3, 1}};

void bot_decide(const world *w, int player, int level, input *in)
{
    const panda *h = &w->h[player];
    in->dx = in->a = 0;
    in->target = -1;
    level = level < 0 ? 0 : level >= BOT_LEVELS ? BOT_LEVELS - 1 : level;
    if ((w->t + player * 7) % skill[level].look) return;
    uint32_t luck = (w->seed + (uint32_t)w->t * 2654435761u + (uint32_t)player * 40503u) * 2246822519u >> 16;
    int red = 0;                                        /* (a red plate rattles: missed half as often) */
    for (int i = 0; i < POLES; i++) red |= plate_level(w, i) == 3;
    if ((int)(luck % 100) < skill[level].miss / (1 + red)) return;
    int hx = (int)(h->x / Q8_ONE);
    if (h->target >= 0 && w->pl[h->target].state == PS_SPIN &&
        w->pl[h->target].spin < SPIN_FULL / 100 * skill[level].enough && w->pl[h->target].spin > 0) {
        int d = hx - pole_x(h->target);
        if (level == 0 || (d < 40 && d > -40)) return;  /* it finishes what it does (or nearly reached) */
    }
    int best = -1, cost = 0;
    for (int i = 0; i < POLES; i++) {
        const plate *p = &w->pl[i];
        int taken = 0, d = (hx > pole_x(i) ? hx - pole_x(i) : pole_x(i) - hx) * Q8_ONE / PANDA_V, c;
        for (int k = 0; k < w->players; k++) taken |= k != player && w->h[k].target == i;
        if (taken || (p->owner != player && !level)) continue;    /* (a first-time player minds only its own flags) */
        if (p->state == PS_FALL) {
            if (d > FALL_T - p->t) continue;            /* too late for that one */
            c = level ? -50 : 60;
        } else if (p->state == PS_SPIN && plate_level(w, i) >= skill[level].level && p->spin < SPIN_ARM) {
            int slack = plate_left(w, i) - d;
            if (slack < 0) c = level ? 400 : 0;         /* lost already: the good ones leave it */
            else c = level ? slack + d : d;             /* the first-time player takes the nearest */
            if (p->star) c -= 40;
        } else continue;
        if (p->owner != player) c += 150;
        if (best < 0 || c < cost) { best = i; cost = c; }
    }
    if (best >= 0 && (int)(luck / 128 % 100) < skill[level].slip) best += best ? -1 : 1;
    if (best >= 0) in->target = best;
}
