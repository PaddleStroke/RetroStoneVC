/*
 * Ibex Ski Jump: the test hook's jumpers (--opt bot=N, botlevel=0..2) and the balance's measure (tests/test_rules.c).
 * They press one button as a player does, with a player's limits: they see the lean as it was a reaction time ago, change
 * their mind only every few frames, and miss the lip and the moment to let go by a player's errors, not a machine's.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/ibexjump/LICENSE.
 */
#include "game.h"

/* slip: one jump in so many goes wrong in a player's way (the lip slept through, the button forgotten until the snow, or let
 * go in the middle of nowhere); lip: the error's spread (frames); late: the reaction (frames); look: between two looks; near: how far off the lean may
 * be before it does something (degrees); let: when it lets go for the landing (px over the snow), its spread; flip: the
 * height it dares a somersault from (px, 0: never). The good one dares it too early now and then, and loses a hill by it */
static const struct { int slip, lip, late, look, near, let, spread, flip; } skill[BOT_LEVELS] = {
    {3, 7, 15, 8, 9, 22, 16, 0}, {9, 3, 12, 5, 6, 19, 8, 80}, {25, 2, 10, 4, 4, 17, 5, 70}};

/* a number that stays the same for one jump: 0 .. n - 1 */
static int luck(const world *w, int salt, int n)
{
    uint32_t v = w->seed * 2654435761u ^ (uint32_t)(w->stage * 97 + w->who * 31 + salt * 1013 + 7) * 2246822519u;
    v ^= v >> 15; v *= 3266489917u; v ^= v >> 13;
    return (int)(v % (uint32_t)n);
}
/* ... and one round 0, mostly small: -2n .. 2n */
static int error(const world *w, int salt, int n) { return luck(w, salt, 2 * n + 1) + luck(w, salt + 50, 2 * n + 1) - 2 * n; }

int bot_decide(const world *w, int level)
{
    level = level < 0 ? 0 : level >= BOT_LEVELS ? BOT_LEVELS - 1 : level;
    const ibex *j = &w->j;
    const hill *h = hill_get(w->hill);
    if (w->phase == PH_GATE) {                                          /* a good one waits for a fair wind, not for ever */
        if (w->ph_t < 25 + luck(w, 1, 30)) return 0;
        return level == 0 || w->wind > -60 || w->ph_t > 4 * SEC;
    }
    int slip = luck(w, 9, skill[level].slip) ? 0 : 1 + luck(w, 10, 3);
    if (w->phase == PH_RUN) return slip != 1 && w->ph_t > 12 && h->run_t - w->ph_t <= 2 + error(w, 2, skill[level].lip) / 2;
    if (w->phase != PH_AIR) return 0;
    int height = world_height(w), let = skill[level].let + error(w, 3, skill[level].spread) / 2;
    if (!j->jumped && w->ph_t <= 5 && slip != 1) return w->ph_t & 1;
    if (j->flip) return 0;
    if (w->ph_t > 40 && height < let && slip != 2) return 0;
    if (slip == 3 && w->ph_t > 70 + luck(w, 11, 60) && j->flips == 0) return 0;
    /* a somersault, when the hill leaves metres to spare and there is air enough under it */
    int spare = hill_defs[w->hill].par - w->mark, dare = skill[level].flip;
    if (dare && spare > (level == 1 ? 26 : 20) + j->flips * 30 && height > 40 && world_dist(w) > w->mark * (level == 1 ? 45 : 65) / 100 &&
        (height > dare - 12 || (!j->held && j->free_t > 6)))
        return 0;
    if (w->t % skill[level].look) return j->held;
    int seen = (j->lean - j->lean_v * (skill[level].late - 6)) / 256, near = skill[level].near;
    if (level) seen += j->lean_v * 8 / 256;                             /* it knows where the lean is going */
    if (seen > LEAN_BEST + near) return 0;
    if (seen < LEAN_BEST - near) return 1;
    return j->held;
}
