/*
 * Wingcase: the stories of the areas after the meadow: rules from data/<area>.story (its head explains them), the goals, the shows won,
 * the marked trees, the doors in the sand, the lamps; and what comes after the end: the stump tour and Dot's wishes.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 */
#include "game.h"
#include <string.h>

static int bits(uint32_t v) { int n = 0; for (; v; v &= v - 1) n++; return n; }
#define TALE G.sv.tale[G.sv.area]
#define F_OPEN 1u                                       /* the first two flags of every story */
#define F_DONE 2u

int pages_in(int area)
{
    int n = 0;
    for (int s = wd_areas[area].sp0; s < wd_areas[area].sp0 + wd_areas[area].sp_n; s++) n += G.sv.page[s] != 0;
    return n;
}
static int missing(uint64_t set)
{
    int n = 0;
    for (int s = 0; s < SP_COUNT; s++) n += (set >> s & 1) && !G.sv.page[s];
    return n;
}

/* the cell a story rule's thing can be found at, the nearest to Tansy: those of the group that are not done yet */
static int group_pos(const st_rule *g, int *x, int *y)
{
    int bd = 1 << 30, hx = G.hx >> 8, hy = G.hy >> 8;
    for (int i = 0; i < AREA->things_n; i++) {
        int th = AREA->things[i].talk - TH_STORY;
        if (th < 0) continue;
        for (int r = 0; r < AREA->rules_n; r++) {
            const st_rule *q = &AREA->rules[r];
            uint32_t f = q->set | (q->wflag ? 1u << (q->wflag - 1) : 0);
            if (!q->thing || q->subj != th || !(f & g->tgrp & ~TALE)) continue;
            if (q->after == AF_QUIZ && !G.sv.page[q->quiz[0]]) continue;       /* nobody in the notebook fits yet */
            int dx = AREA->things[i].x * 16 + 8 - hx, dy = AREA->things[i].y * 16 + 14 - hy, d = dx * dx + dy * dy;
            if (d < bd) { bd = d; *x = AREA->things[i].x * 16 + 8; *y = AREA->things[i].y * 16 + 14; }
        }
    }
    return bd < 1 << 30;
}

static int holds(const st_rule *r)
{
    uint32_t t = TALE;
    int n = pages_in(G.sv.area), h = is_night() ? 2 : 1;
    if ((t & r->on) != r->on || (t & r->off) || (t & r->all) != r->all || (r->notall && (t & r->notall) == r->notall)) return 0;
    if (r->count > 0 && bits(t & r->grp) < r->count) return 0;
    if (r->count < 0 && bits(t & r->grp) >= -r->count) return 0;
    if ((G.sv.met & r->met) != r->met || (G.sv.met & r->notmet)) return 0;
    if (missing(r->has) || (r->nothas && !missing(r->nothas))) return 0;
    if (n < r->pmin || n > r->pmax || !(r->hours & h)) return 0;
    if ((G.sv.been & r->been) != r->been || (G.sv.been & r->notbeen)) return 0;
    int x, y;
    return r->tkind != TGT_QUIZ || group_pos(r, &x, &y);
}
static int number(const st_rule *r)                     /* {n} */
{
    if (r->num == 1) return bits(r->notall & ~TALE);
    if (r->num == 2) return missing(r->nothas);
    if (r->num == 3) return r->pmax + 1 - pages_in(G.sv.area);
    return pages_in(G.sv.area);
}

const st_rule *story_goal(void)
{
    for (int i = 0; i < AREA->goals_n; i++) if (holds(&AREA->goals[i])) return &AREA->goals[i];
    return &AREA->goals[AREA->goals_n - 1];
}
int story_goal_number(void) { return number(story_goal()); }
int gate_pos(int area, int *x, int *y)
{
    for (int i = 0; i < AREA->gates_n; i++)
        if (AREA->gates[i].area == area) { *x = AREA->gates[i].x * 16 + 8; *y = AREA->gates[i].y * 16 + 12; return 1; }
    return 0;
}
int story_goal_pos(int *x, int *y)
{
    const st_rule *g = story_goal();
    switch (g->tkind) {
    case TGT_NPC: return npc_pos(g->targ, x, y) || thing_pos(TH_BED, x, y);      /* not here at this hour: to bed first */
    case TGT_THING: return thing_pos(TH_STORY + g->targ, x, y);
    case TGT_GATE: return gate_pos(g->targ, x, y);
    case TGT_QUIZ:
    case TGT_DOOR: return group_pos(g, x, y);
    default: return 0;
    }
}

static void flags_changed(uint32_t was)
{
    if (TALE == was) return;
    G.map_x = -999;
    G.goal_shown = -1;
    save_store();
}
/* one who would help with this goal: a name for the trees, a friend of clean water; else anybody of the place (world.c) */
int story_goal_sp(void)
{
    const st_rule *g = story_goal();
    for (int s = 0; s < SP_COUNT; s++) if ((g->nothas >> s & 1) && !G.sv.page[s]) return s;
    if (g->word == W_GOAL_TREEPAGES)
        for (int r = 0; r < AREA->rules_n; r++) {
            const st_rule *q = &AREA->rules[r];
            if (q->after == AF_QUIZ && !(TALE >> (q->wflag - 1) & 1) && !G.sv.page[q->quiz[0]]) return q->quiz[0];
        }
    return -1;
}
uint32_t story_toggles(int th)
{
    for (int i = 0; i < AREA->rules_n; i++) {
        const st_rule *r = &AREA->rules[i];
        if (r->thing && r->subj == th && holds(r)) return r->whole ? r->toggle : 0;
    }
    return 0;
}
int place_progress(uint64_t *set, int *n, int *all)
{
    *set = 0;
    for (int i = 0; i < AREA->rules_n; i++) {
        const st_rule *r = &AREA->rules[i];
        if (r->thing || r->subj != AREA->boss) continue;
        if (r->notall) { *all = bits(r->notall); *n = bits(r->notall & TALE); return 1; }
        if (r->nothas) { *set = r->nothas; *all = bits((uint32_t)r->nothas) + bits((uint32_t)(r->nothas >> 32)); *n = *all - missing(r->nothas); return 1; }
    }
    return 0;
}
/* what a line changes, once it was said */
static void apply(const st_rule *r)
{
    uint32_t was = TALE;
    TALE = (was | r->set) ^ r->toggle;
    if (r->toggle) {
        int lamps = r->whole != 0;
        sound_play(lamps ? SND_CONFIRM : SND_STONE, -1);
        if (!lamps) { sound_play(SND_SPLASH, -1); toast(W_SLUICE, -1); }
    } else if (r->set) sound_play(SND_SIGN, -1);
    if (r->whole && (TALE & r->whole) == r->whole && r->wflag) {
        TALE |= 1u << (r->wflag - 1);
        sound_play(SND_NEWPAGE, -1);
        toast(is_night() ? W_STREET_DARK : W_STREET_DARK_DAY, -1);
    }
    flags_changed(was);
}

static void say(const st_rule *r)
{
    G.number = (int16_t)number(r);
    G.rule = (int16_t)(1 + (r - AREA->rules));
    if (r->talk == 0xffff) { G.rule = 0; apply(r); return; }
    talk_start(r->talk, r->after, r->thing ? 0 : r->subj);
}
void story_npc(int who)
{
    for (int i = 0; i < AREA->rules_n; i++) {
        const st_rule *r = &AREA->rules[i];
        if (r->thing || r->subj != who || !holds(r)) continue;
        say(r);
        G.sv.met |= 1u << who;
        return;
    }
}
void story_thing(int th)
{
    for (int i = 0; i < AREA->rules_n; i++) {
        const st_rule *r = &AREA->rules[i];
        if (r->thing && r->subj == th && holds(r)) { say(r); return; }
    }
}
/* a talk of the story is over */
void story_after(void)
{
    if (!G.rule) return;
    const st_rule *r = &AREA->rules[G.rule - 1];
    if (r->after != AF_QUIZ) G.rule = 0;                /* (once) */
    if (r->set || r->toggle) apply(r);
}

/* ---- the marked trees: three names, the traces fit one ---- */
const st_rule *quiz_rule(void) { return G.rule && G.after == AF_QUIZ ? &AREA->rules[G.rule - 1] : NULL; }
int quiz_ready(void) { const st_rule *r = quiz_rule(); return r && G.sv.page[r->quiz[0]]; }
int quiz_at(int i) { return (i + G.rule / 3) % 3; }         /* the right one is not always first */
void quiz_answer(int id)                                /* 1..3: a name, else: not sure */
{
    const st_rule *r = quiz_rule();
    if (!r) return;
    if (!quiz_ready()) { talk_start(TK_TREE_NOPAGE, AF_NONE, 0); return; }
    if (id < 1 || id > 3) return;
    if (quiz_at(id - 1)) { sound_play(SND_NO, -1); talk_start(TK_TREE_NO, AF_NONE, 0); return; }
    uint32_t was = TALE;
    TALE |= 1u << (r->wflag - 1);
    flags_changed(was);
    sound_play(SND_NEWPAGE, -1);
    talk_start(r->targ, AF_NONE, 0);
}

/* ---- back from a show ---- */
void story_show(int who, int won)
{
    int first = 0, boss = who == AREA->boss;
    uint32_t was = TALE, f = 1u << (AREA->beat[who - AREA->who0] - 1);
    G.rule = 0;
    if (won && boss && G.sv.area == AREA_TOWN && !(was & F_DONE) && !is_night()) G.sv.clock = 22 * 60;      /* the stars wait for no sun */
    if (won) {
        first = !(was & f);
        TALE |= f | (boss ? F_OPEN | F_DONE | AREA->wins : 0);
        flags_changed(was);
    }
    save_store();
    if (won && !first) return;                          /* a show for fun */
    if (first) sound_play(SND_SIGN, -1);
    G.goal_t = 0;
    talk_start(won ? foes[who].won : foes[who].lost, !won ? AF_SHOW : boss ? AF_SCENE : AF_NONE, who);
}

/* ---- after the end ---- */
int all_done(void) { return (G.sv.tale[AREA_TOWN] & F_DONE) != 0; }
void tour_talk(void)
{
    G.rule = 0;
    if (!all_done()) { talk_start(TK_TOUR_EARLY, AF_NONE, 0); return; }
    G.number = G.sv.tour_best;
    talk_start(G.sv.tour_best ? TK_TOUR_ASK : TK_TOUR_FIRST, AF_TOUR, 0);
}
void tour_over(int won)
{
    if (won) {
        if (G.tour > G.sv.tour_best) G.sv.tour_best = (uint8_t)(G.tour > 250 ? 250 : G.tour);
        save_store();
        G.tour++;
        pick_start(WHO_NOBODY, 3);
        return;
    }
    G.number = (int16_t)(G.tour - 1);
    G.tour = 0;
    G.rule = 0;
    save_store();
    talk_start(TK_TOUR_OVER, AF_NONE, 0);
}
void wish_talk(void)
{
    G.rule = 0;
    if (!G.sv.wish) {
        G.sv.wish = (uint8_t)(1 + rs_rng_range(&G.rng, SP_COUNT));
        G.sv.wish_got = 0;
        talk_start(TK_WISH_ASK, AF_NONE, 0);
    } else if (!G.sv.wish_got) talk_start(TK_WISH_WAIT, AF_NONE, 0);
    else {
        if (G.sv.wishes < 250) G.sv.wishes++;
        add_half(G.sv.wish - 1, 2);
        G.number = G.sv.wishes;
        G.sv.wish = G.sv.wish_got = 0;
        sound_play(SND_NEWPAGE, -1);
        talk_start(TK_WISH_DONE, AF_NONE, 0);
    }
    save_store();
}
void wish_caught(int s)
{
    if (G.sv.wish != s + 1 || G.sv.wish_got) return;
    G.sv.wish_got = 1;
    toast(W_WISH_GOT, -1);
}
