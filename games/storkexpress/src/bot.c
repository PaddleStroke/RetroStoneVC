/*
 * Stork Softly: the test hook's storks (--opt bot=N, botlevel=0..2) and the balance's measure (tests/test_rules.c). They
 * hold and let go like a player, with a player's limits: they decide only every so often, see only so far, and aim a
 * little beside each nest.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/storkexpress/LICENSE.
 */
#include "game.h"

#define LOOK 7                  /* frames it thinks ahead */

/* frames between two decisions; the aim's error in x and in height, px; how far it sees, px; one nest in so many it
 * misjudges badly (0: never) */
static const struct { int look, ex, ey, sight, slip; } skill[BOT_LEVELS] = {
    {10, 15, 11, 120, 5}, {6, 8, 5, 170, 14}, {3, 4, 2, 230, 60}};

/* a steady random number for nest x of a run, -n .. n */
static int err(const world *w, int32_t x, int salt, int n)
{
    uint32_t h = (w->seed ^ (uint32_t)x * 2654435761u) + (uint32_t)salt * 0x9e3779b9u;
    h ^= h >> 15, h *= 0x2c1b3c6du, h ^= h >> 12;
    return n ? (int)(h % (uint32_t)(2 * n + 1)) - n : 0;
}

static int aim(const world *w, int p, int sight, int ex, int ey, int slip)
{
    const hero *h = &w->h[p];
    const nest *n = next_nest(w, p);
    int px = (int)(h->x / Q8), bx = h->rope ? (int)(h->bx / Q8) : px, want = 90, v = w->speed > Q8 ? (int)w->speed : Q8;
    int salt = p * 16;
    if (n) {
        int d = (int)(n->x - bx) - LOOK * v / Q8 + err(w, n->x, salt, ex), e = err(w, n->x, salt + 1, ey);
        if (slip && (err(w, n->x, salt + 2, slip * 50) + slip * 50) % slip == 0) e = e < 0 ? e * 3 - 6 : e * 3 + 6;
        want = nest_y(w, n) - HANG + e;
        if (d > -LOOK) want -= (d + LOOK * v / Q8 > 0 ? d : 0) * 12 / 20;     /* down a gentle slope to its middle */
        else want += 14;
        if (want < 56) want = 56;                       /* no higher than it needs to be */
    }
    for (int i = 0; i < w->np; i++) {                   /* over what stands in the way, in time */
        const prop *q = &w->props[i];
        const prop_def *def = &prop_defs[q->type];
        if (q->x + def->w * 8 < px - 26 || q->x > px + sight) continue;
        for (int k = 0; k < 3 && def->box[k].h; k++) {
            if (q->x + def->box[k].x1 < px - 24) continue;
            int t = (int)(q->x + def->box[k].x0 - HIT_R - 4 - px) * Q8 / v;
            int cap = GROUND_Y - def->box[k].h - HANG - 8 + err(w, q->x, salt + 3, ey) + (t > 14 ? (t - 14) * 5 / 4 : 0);
            if (cap < want) want = cap;
        }
    }
    for (int i = 0; i < w->na; i++) {                   /* under the clouds, round the crows */
        const air *a = &w->airs[i];
        int d = (int)(a->x / Q8) - px, r = a->kind == AIR_CLOUD ? 24 : 12;
        if (d < -r - 24 || d > sight) continue;
        int t = (d - r) * Q8 / (v + (a->kind == AIR_CROW ? 160 : 0));
        if (t < 0) t = 0;
        int slack = t > 24 ? t - 24 : 0;
        if (a->kind == AIR_CROW && a->y > 100) {
            int cap = a->y - HANG - 14 + slack;
            if (cap < want) want = cap;
        } else {
            int floor = a->y + 34 - slack + err(w, w->airs[i].x / Q8 / 64, salt + 4, ey) / 2;
            if (floor > want) want = floor;
        }
    }
    return want;
}

int bot_height(const world *w, int player) { return aim(w, player, 230, 0, 0, 0); }

int bot_thinks(const world *w, int player, int level) { return (w->t + player * 3) % skill[level].look == 0; }

int bot_decide(const world *w, int player, int level)
{
    const hero *h = &w->h[player];
    level = level < 0 ? 0 : level >= BOT_LEVELS ? BOT_LEVELS - 1 : level;
    if (!bot_thinks(w, player, level)) return h->held;
    int want = aim(w, player, skill[level].sight, skill[level].ex, skill[level].ey, skill[level].slip);
    int stop = (h->vy < 0 ? -h->vy : h->vy) * h->vy / (36 * Q8), glide = h->vy * LOOK / Q8;     /* where it can stop */
    if (h->vy < 0 ? stop > glide : stop < glide) stop = glide;
    return h->y / Q8 + stop > want;
}
