/*
 * Badger Junction: the test hook's players (--opt bot=1, botlevel=0..4, botpad=1) and the measure of the balance
 * (tests/test_rules.c). They play with the rules' own inputs. The first two have a person's limits: they notice a signal a
 * good while after it comes, look at a few trains only, need time from one throw to the next, sometimes misjudge or hit the wrong switch.
 * The third follows the solver's plan to the frame: it proves that no train comes in without a way home.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
 */
#include "game.h"
#include <string.h>

/* frames until it notices a train, and up to so many more; between two throws, and more; trains it can keep in mind; of 100
 * throws so many go to the wrong switch; of 100 looks so many forget another train */
static const struct { int see, see_more, hand, hand_more, mind, slip, forget; } skill[2] = {
    {44, 60, 24, 30, 2, 3, 30},
    {18, 26, 13, 14, 4, 1, 3}};

void bj_bot_init(bj_bot *b, uint32_t seed, int pad)
{
    memset(b, 0, sizeof *b);
    rs_rng_seed(&b->rng, seed ^ 0xb07u);
    b->pad = pad;
    b->next = -1;
}

static int rnd(bj_bot *b, int n) { return rs_rng_range(&b->rng, n); }

/* the frames until train t enters crossing c */
static int due(const bj_train *t, int c) { return (int)((ZONE0(c) * Q8 - t->nose) / t->v); }

/* the switch to throw next for train t, -1: none. The way with the fewest throws, whatever the others do */
static int wanted(const bj_world *w, const bj_train *t, int *col)
{
    int best = 99, sw = -1;
    for (int m = 0; m < 8; m++) {
        int l = t->lane[t->at], n = 0, first = -1, fc = 0;
        for (int c = t->at; c < COLS; c++) {
            int s = bj_switch_at(c, l), x = m >> c & 1;
            if (s < 0) { if (x) n = 99; continue; }
            if (x) l = bj_switch_lane(s) * 2 + 1 - l;
            if (x != w->sw[s]) { if (first < 0) first = s, fc = c; n++; }
        }
        if (l == t->to && n < best) best = n, sw = first, *col = fc;
    }
    return best < 99 ? sw : -1;
}

static int seen(const bj_world *w, bj_bot *b, int i, int level)
{
    const bj_train *t = &w->tr[i];
    if (t->st != TR_ON) { b->seen[i] = 0; return 0; }
    if (!b->seen[i]) b->seen[i] = (int)w->frames - t->age + skill[level].see + rnd(b, skill[level].see_more) + 1;
    return (int)w->frames >= b->seen[i];
}

/* a newcomer: the train that needs something soonest, one throw for it */
static int first_time(const bj_world *w, bj_bot *b)
{
    int best = -1, when = 1 << 20;
    for (int i = 0; i < TRAINS; i++) {
        int c = 0, s, ahead = 0;
        if (!seen(w, b, i, BOT_FIRST)) continue;
        for (int k = 0; k < TRAINS; k++) ahead += w->tr[k].st == TR_ON && w->tr[k].nose > w->tr[i].nose;
        if (ahead >= skill[BOT_FIRST].mind) continue;   /* (his eyes are on the ones in front) */
        s = wanted(w, &w->tr[i], &c);
        if (s < 0 || w->lock[s] || due(&w->tr[i], c) >= when) continue;
        int before = 0;                                 /* another one gets there first: later, if he thinks of it */
        for (int k = 0; k < TRAINS; k++) {
            uint8_t l[COLS + 1];
            if (k == i || w->tr[k].st != TR_ON || w->tr[k].at > c) continue;
            bj_out(w, &w->tr[k], l);
            before |= bj_switch_at(c, l[c]) == s && due(&w->tr[k], c) < due(&w->tr[i], c);
        }
        if (before && rnd(b, 100) >= skill[BOT_FIRST].forget) continue;
        best = s, when = due(&w->tr[i], c);
    }
    return best;
}

/* a good one: a plan for the trains he has in mind, made anew when something has changed */
static int good(const bj_world *w, bj_bot *b)
{
    static const bj_care care[2] = {{22, 10, PLAN_SOON, 14, PLAN_MAX}, {10, 2, PLAN_SOON, 8, PLAN_MAX}};
    bj_world v = *w;
    int in[TRAINS], n = 0;
    for (int i = 0; i < TRAINS; i++) if (v.tr[i].st != TR_NONE) {
        if (v.tr[i].st == TR_ON && !seen(w, b, i, BOT_GOOD)) v.tr[i].st = TR_NONE;
        else in[n++] = i;
    }
    while (n > skill[BOT_GOOD].mind || (n > 1 && rnd(b, 100) < skill[BOT_GOOD].forget)) {     /* too many: the last ones go */
        int k = 0;
        for (int i = 1; i < n; i++) if (v.tr[in[i]].nose < v.tr[in[k]].nose) k = i;
        v.tr[in[k]].st = TR_NONE, in[k] = in[--n];
        if (n <= skill[BOT_GOOD].mind) break;
    }
    if (!bj_solve(&v, NULL, &care[0], &b->plan) && !bj_solve(&v, NULL, &care[1], &b->plan)) return first_time(w, b);
    if (!b->plan.n) return -1;
    /* not before it can be done, nor long before it must */
    return b->plan.j[0].from <= (int32_t)w->frames + PLAN_SOON + 3 && !w->lock[b->plan.j[0].sw] ? b->plan.j[0].sw : -1;
}

/* the D-pad's way to a switch, a step now and then */
static void walk(const bj_world *w, bj_bot *b, bj_input *in)
{
    int s = b->next, c = bj_switch_col(w->cur), r = bj_switch_lane(w->cur), tc = bj_switch_col(s), tr = bj_switch_lane(s);
    if (b->late > 0) { b->late--; return; }
    b->late = 5;
    if (w->cur == s) { in->a = 1, b->next = -1; return; }
    if (tc == c) in->dv = tr > r ? 1 : -1;
    else if (w->cur == 2) {
        if ((w->cur_col == 2) == (tc == 2)) in->dv = tr == 2 ? 1 : -1;
        else in->du = tc > c ? 1 : -1;
    } else in->du = tc > c ? 1 : -1;
}

void bj_bot_step(const bj_world *w, bj_bot *b, int level, bj_input *in)
{
    memset(in, 0, sizeof *in);
    if (w->phase != PH_PLAY || level == BOT_NOTHING) return;
    if (level == BOT_SOLVER) {
        for (int i = 0; i < w->plan.n; i++) if (w->plan.j[i].at == (int32_t)w->frames) in->tap |= 1 << w->plan.j[i].sw;
        return;
    }
    if (level == BOT_RANDOM) {
        if (b->think-- <= 0) in->tap = 1 << rnd(b, SWITCHES), b->think = 8 + rnd(b, 40);
        return;
    }
    if (b->pad && b->next >= 0) { walk(w, b, in); return; }
    if (b->think > 0) { b->think--; return; }
    int s = level == BOT_FIRST ? first_time(w, b) : good(w, b);
    b->think = 5;
    if (s < 0) return;
    if (rnd(b, 100) < skill[level].slip) s = rnd(b, SWITCHES);
    b->think = skill[level].hand + rnd(b, skill[level].hand_more);
    if (b->pad) b->next = s, b->late = 0;
    else in->tap = 1 << s;
}
