/*
 * Capybara Ferry: the test hook's capybaras (--opt bot=N, botlevel=0..2) and the balance's measure
 * (tests/test_rules.c). They walk left and right as a player does, with a player's limits: they look at the raft only
 * every so often, and see how it leans, not the numbers of what is to come.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/capybaraferry/LICENSE.
 */
#include "game.h"

/* frames between two looks; how far from the right spot is good enough (px); the tilt it accepts at the edge for a
 * fruit; ... for a hippo */
static const struct { int look, near, fruit, hippo; } skill[BOT_LEVELS] = {
    {24, 13, 680, 900}, {13, 10, 640, 470}, {5, 5, 600, 440}};

static int iabs(int v) { return v < 0 ? -v : v; }

void bot_decide(const world *w, int player, int level, input *in)
{
    level = level < 0 ? 0 : level >= BOT_LEVELS ? BOT_LEVELS - 1 : level;
    const capybara *c = &w->c[player];
    int x = (int)(c->x / Q8_ONE), cw = world_capy_w(w), look = skill[level].look;
    /* the raft as it was at the last look: the load does not change much in between */
    int load = world_load(w), want, others = 0;
    for (int k = 0; k < w->players; k++)
        if (k != player) others += (int)(w->c[k].x / Q8_ONE) * cw;
    want = -(load + others) / cw;
    int near = skill[level].near;
    if (level == 0) want = x - (int)(w->tilt / Q8_ONE) / 14;     /* it only sees the raft lean, not who weighs what */
    if (level == 2) want -= (int)((w->tilt + w->tilt_v * 30) / Q8_ONE) / 24;     /* it leans against the swing */
    int best = 1 << 20;
    for (int s = -1; s <= 1; s += 2) {
        int at_edge = iabs((load + others + s * (EDGE_R + 4) * cw) * TILT_K / 10);
        int away = iabs(s * (EDGE_R + 3) - x) * Q8_ONE / CAPY_V;
        for (int i = 0; i < ITEMS; i++) {
            const item *it = &w->it[i];
            if (it->kind < IT_YUZU || it->done || it->side != s) continue;
            int y = item_y(w, it), reach = it->kind == IT_HIPPO ? HIPPO_REACH : YUZU_REACH;
            int eta = (-y - reach / 2) * Q8_ONE / (w->speed > 0 ? (int)w->speed : 1);
            int limit = it->kind == IT_HIPPO ? skill[level].hippo : skill[level].fruit;
            int walk = level ? away : away * 2 + 20;
            if (y > reach || eta > walk + look + 10 || at_edge > limit || (it->kind == IT_HIPPO && (load * s > 90))) continue;
            if (eta < best && best) { best = eta; want = s * (EDGE_R + 7); near = 5; }
        }
    }
    if (want > DECK_R) want = DECK_R;
    if (want < -DECK_R) want = -DECK_R;
    in->dx = 0;
    if ((w->t + player * 7) % look > look / 2 && level == 0) return;      /* it hesitates */
    if (want - x > near) in->dx = 1;
    if (x - want > near) in->dx = -1;
}
