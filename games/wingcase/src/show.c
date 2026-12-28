/*
 * Wingcase: the stump show's rules (show.h).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 */
#include "show.h"
#include "assets.h"
#include <string.h>

static guest *cur(show *s, int side) { return &s->g[side][s->cur[side]]; }
static const guest *ccur(const show *s, int side) { return &s->g[side][s->cur[side]]; }
static int clamp(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

int show_beats(int a, int b)
{
    return (a == FAM_STRENGTH && b == FAM_DISPLAY) || (a == FAM_DISPLAY && b == FAM_SPEED) || (a == FAM_SPEED && b == FAM_STRENGTH);
}

static int trait(const guest *g) { return tr[sp[g->sp].trait].fx; }        /* TX_* */
int show_sky(const show *s, int ahead) { return (s->round + ahead) % 3 == 2 ? s->sky : SKY_NONE; }

int guest_moves(const guest *g) { return g->hearts >= 1 ? 4 : 3; }

void guest_init(guest *g, int id, int hearts, int moon)
{
    memset(g, 0, sizeof *g);
    g->sp = (uint8_t)id;
    g->hearts = (uint8_t)hearts;
    g->nerve = g->nerve_max = (int8_t)(sp[id].nerve + (hearts >= 2) + (hearts >= 3));
    g->warm = (int8_t)(trait(g) == TX_FURRY ? 4 : sp[id].moon == !!moon ? 3 : 2);
    if (hearts >= 3) g->warm++;
    if (g->warm > SH_WARM_MAX) g->warm = SH_WARM_MAX;
}

void show_start(show *s, const uint8_t *mine, const uint8_t *hearts, int n, const uint8_t *theirs, int m, int their_hearts, int clever,
                int moon, int home, uint32_t seed)
{
    memset(s, 0, sizeof *s);
    s->n[0] = (uint8_t)n;
    s->n[1] = (uint8_t)m;
    s->moon = (uint8_t)!!moon;
    s->clever = (uint8_t)clever;
    for (int i = 0; i < n; i++) guest_init(&s->g[0][i], mine[i], hearts[i], moon);
    for (int i = 0; i < n; i++)                         /* at home here: a leaf more */
        if (sp[mine[i]].area == home) s->g[0][i].nerve = ++s->g[0][i].nerve_max;
    for (int i = 0; i < m; i++) guest_init(&s->g[1][i], theirs[i], their_hearts, moon);
    for (int k = 0; k < 2; k++) if (trait(&s->g[1 - k][0]) == TX_MUSK && s->g[k][0].warm > 1) s->g[k][0].warm--;
    rs_rng_seed(&s->rng, seed ? seed : 1);
}

int show_next(const show *s, int side)
{
    for (int i = 0; i < s->n[side]; i++)
        if (s->g[side][i].nerve > 0) return i;
    return -1;
}

void show_send(show *s, int side, int i)
{
    s->cur[side] = (uint8_t)i;
    s->g[side][i].last = 0;
    s->grip[side] = 0;
    if (trait(ccur(s, 1 - side)) == TX_MUSK && s->g[side][i].warm > 1) s->g[side][i].warm--;
}

int show_cost(const show *s, int side, int slot)
{
    const guest *g = ccur(s, side);
    const mv_def *m = &mv[sp[g->sp].moves[slot]];
    if (trait(g) == TX_SPRINGY && m->fam == FAM_SPEED && !g->ward_done) return 0;
    return m->cost;
}

int show_power(const show *s, int side, int slot)
{
    const guest *g = ccur(s, side);
    int id = sp[g->sp].moves[slot], p = mv[id].power, t = trait(g);
    const mv_def *m = &mv[id];
    if (!p) return 0;
    if ((m->fx == FX_FIRST || m->fx2 == FX_FIRST) && !(g->first_done & 1)) p += 1;
    if (t == TX_DROWSY && m->fam == FAM_DISPLAY && !(g->first_done & 2)) p += 1;
    if (s->moon && ((t == TX_COLDLIGHT && m->fam == FAM_DISPLAY) || (t == TX_WARMUP && m->fam == FAM_SPEED))) p += 1;
    int sky = show_sky(s, 0);                           /* the drops slow a dash, the wind spoils a display */
    if (p > 1 && ((sky == SKY_RAIN && m->fam == FAM_SPEED) || (sky == SKY_WIND && m->fam == FAM_DISPLAY))) p--;
    if (g->last == id + 1) p = g->rep ? 0 : p - (p + 1) / 2;            /* seen that: habituation */
    return p;
}

int show_can(const show *s, int side, int act)
{
    const guest *g = ccur(s, side);
    if (g->nerve <= 0) return 0;
    if (act == ACT_REST) return 1;
    if (act >= ACT_SWAP0) {
        int i = act - ACT_SWAP0;
        return i < s->n[side] && i != s->cur[side] && s->g[side][i].nerve > 0 && !s->grip[side];
    }
    if (act >= guest_moves(g)) return 0;
    if (s->grip[side] && mv[sp[g->sp].moves[act]].fam == FAM_SPEED) return 0;
    return show_cost(s, side, act) <= g->warm;
}

/* ---- one round ---------------------------------------------------------------------------------------------------------------------- */
static void apply_self(guest *g, sh_side *r, int fx, int arg)
{
    if (fx == FX_WARM) r->warm = (int8_t)(r->warm + arg);
    if (fx == FX_CALM) {
        int up = clamp(arg, 0, g->nerve_max - g->nerve);
        g->nerve = (int8_t)(g->nerve + up);
        r->nerve = (int8_t)(r->nerve + up);
    }
}
static int has(const mv_def *m, int fx) { return m->fx == fx ? m->arg ? m->arg : 1 : m->fx2 == fx ? m->arg2 ? m->arg2 : 1 : 0; }

void show_round(show *s, int act, sh_round *out)
{
    int a[2] = {act, s->plan}, pw[2] = {0, 0}, held[2] = {0, 0}, stale[2] = {0, 0};
    const mv_def *m[2];
    memset(out, 0, sizeof *out);
    if (a[0] >= ACT_SWAP0) {                                    /* a change: the newcomer meets the other's move */
        s->cur[0] = (uint8_t)(a[0] - ACT_SWAP0);
        cur(s, 0)->last = 0;
    }
    for (int i = 0; i < 2; i++) {
        sh_side *r = &out->s[i];
        guest *g = cur(s, i);
        r->act = (uint8_t)a[i];
        r->mv = (uint8_t)(a[i] < ACT_REST ? sp[g->sp].moves[a[i]] : MV_REST);
        m[i] = &mv[r->mv];
        r->fam = m[i]->fam;
        if (a[i] < ACT_REST) {
            pw[i] = show_power(s, i, a[i]);
            stale[i] = g->last == r->mv + 1;                    /* twice running: weaker, and no trick works twice */
            r->tired = (uint8_t)stale[i];
            r->warm = (int8_t)-show_cost(s, i, a[i]);
        }
    }
    for (int i = 0; i < 2; i++)                                 /* the best wasp act: the other's move, one stronger */
        if (a[i] < ACT_REST && has(m[i], FX_COPY) && !has(m[1 - i], FX_COPY) && out->s[1 - i].fam != FAM_CALM) {
            out->s[i].fam = out->s[1 - i].fam;
            out->s[i].copied = 1;
            pw[i] = pw[1 - i] + 1;
        }
    for (int i = 0; i < 2; i++)
        if (show_beats(out->s[1 - i].fam, out->s[i].fam) && !has(m[i], FX_SURE)) out->s[i].beaten = 1;
    for (int i = 0; i < 2; i++) {
        sh_side *r = &out->s[i], *q = &out->s[1 - i];
        guest *g = cur(s, i), *o = cur(s, 1 - i);
        if (a[i] >= ACT_SWAP0) continue;
        if (a[i] == ACT_REST || (!r->beaten && !(stale[i] && m[i]->fam == FAM_CALM && !has(m[i], FX_WARM)))) {
            apply_self(g, r, m[i]->fx, m[i]->arg);
            apply_self(g, r, m[i]->fx2, m[i]->arg2);
        }
        if (!pw[i] || r->beaten) continue;
        int p = pw[i] + (show_beats(r->fam, q->fam) || a[1 - i] == ACT_REST ? SH_WIN_BONUS : 0), t = trait(o);  /* who rests is startled more */
        int hides = a[1 - i] < ACT_REST && !stale[1 - i] && has(m[1 - i], FX_HIDE) && r->fam != FAM_SPEED && !has(m[i], FX_SURE);
        if (hides) { r->missed = 1; continue; }
        if ((t == TX_WASPLIKE && r->fam == FAM_STRENGTH && !(o->ward_done & 1)) ||
            (t == TX_LEAFGREEN && r->fam == FAM_DISPLAY && !(o->ward_done & 1))) {
            o->ward_done |= 1;
            r->warded = 1;
            continue;
        }
        if (r->fam == FAM_STRENGTH && (t == TX_ARMOUR || t == TX_TINY) && p > 1) p--;
        if (a[1 - i] < ACT_REST && !stale[1 - i] && has(m[1 - i], FX_GUARD)) { r->shielded = p > 0; p -= has(m[1 - i], FX_GUARD); }
        if (p < 0) p = 0;
        r->power = (uint8_t)p;
        if (r->fam == FAM_STRENGTH && t == TX_BITTER) { r->bitten = 1; }
        if (r->fam == FAM_STRENGTH && t == TX_CAREFUL) { r->bitten = 2; }
        if (has(m[i], FX_CHILL)) q->warm = (int8_t)(q->warm - has(m[i], FX_CHILL));
        if (has(m[i], FX_GRIP)) held[1 - i] = 1;
    }
    for (int i = 0; i < 2; i++) {
        sh_side *r = &out->s[i], *q = &out->s[1 - i];
        guest *g = cur(s, i);
        int lost = q->power + (r->bitten == 1);
        if (r->bitten == 2) r->warm--;
        if (trait(g) == TX_STURDY && lost > 3) lost = 3;
        if (lost > g->nerve) lost = g->nerve;
        g->nerve = (int8_t)(g->nerve - lost);
        r->nerve = (int8_t)(r->nerve - lost);
        if (trait(g) == TX_NEST && s->round % 3 == 2 && g->nerve > 0 && g->nerve < g->nerve_max) { g->nerve++; r->nerve++; }
        if (show_sky(s, 0) == SKY_SUN) r->warm++;
        if (trait(g) == TX_SUNNY && !s->moon && a[i] == ACT_REST) r->warm++;
        int w = clamp(g->warm + r->warm + 1, 0, SH_WARM_MAX);   /* every round warms a little */
        r->warm = (int8_t)(w - g->warm);
        g->warm = (int8_t)w;
        if (a[i] < ACT_REST) {
            if (has(m[i], FX_FIRST)) g->first_done |= 1;
            if (m[i]->fam == FAM_DISPLAY) g->first_done |= 2;
            if (trait(g) == TX_SPRINGY && m[i]->fam == FAM_SPEED) g->ward_done = 1;
        }
        g->rep = (uint8_t)(a[i] < ACT_REST && g->last == r->mv + 1 ? g->rep + 1 : 0);
        g->last = (uint8_t)(a[i] < ACT_REST ? r->mv + 1 : 0);
        s->grip[i] = (uint8_t)held[i];
        r->out = g->nerve <= 0;
    }
    s->round++;
    int left0 = show_next(s, 0), left1 = show_next(s, 1);
    if (left1 < 0) s->result = SHOW_WON;                        /* both gone at once: the player's evening */
    else if (left0 < 0) s->result = SHOW_LOST;
    else if (s->round >= SH_ROUNDS) {
        int sum[2] = {0, 0};
        for (int k = 0; k < 2; k++)
            for (int i = 0; i < s->n[k]; i++) sum[k] += s->g[k][i].nerve;
        s->result = sum[0] >= sum[1] ? SHOW_WON : SHOW_LOST;
    }
}

/* ---- how good an action is for `side` against a known action of the other: nerve taken minus nerve lost, in quarters ------------------ */
static int value(const show *s, int side, int mine, int theirs)
{
    show t = *s;
    sh_round r;
    int act = side ? theirs : mine;
    t.plan = (uint8_t)(side ? mine : theirs);
    show_round(&t, act, &r);
    const guest *me = ccur(&t, side), *it = ccur(&t, 1 - side);
    int v = 4 * (r.s[side].power - r.s[1 - side].power) + 4 * (r.s[side].bitten == 1 ? -1 : 0) + 4 * (r.s[1 - side].bitten == 1);
    v += 2 * (r.s[side].warm - r.s[1 - side].warm);
    if (r.s[side].nerve > 0) v += 3 * r.s[side].nerve;
    if (me->nerve <= 0) v -= 12;
    if (it->nerve <= 0) v += 12;
    if (me->warm <= 1) v -= 2;
    return v;
}

/* a choice made without seeing the other's posture: one of the two best against whatever the other could do */
static int blind(const show *s, int side, rs_rng *rng)
{
    int bv[2] = {-9999, -9999}, best[2] = {-1, -1}, n = 0;
    for (int a = 0; a <= ACT_REST; a++) {
        if (!show_can(s, side, a)) continue;
        int sum = 0, k = 0;
        for (int p = 0; p <= ACT_REST; p++)
            if (show_can(s, 1 - side, p)) { sum += value(s, side, a, p); k++; }
        int v = sum * 4 / (k ? k : 1) + rs_rng_range(rng, 14);
        n++;
        if (v > bv[0]) { bv[1] = bv[0]; best[1] = best[0]; bv[0] = v; best[0] = a; }
        else if (v > bv[1]) { bv[1] = v; best[1] = a; }
    }
    return n > 1 && rs_rng_range(rng, 100) < 35 ? best[1] : best[0];
}

void show_plan(show *s)
{
    int n = 0, acts[ACT_COUNT], pick;
    for (int a = 0; a <= ACT_REST; a++)
        if (show_can(s, 1, a)) acts[n++] = a;
    if (s->clever == 0) pick = acts[rs_rng_range(&s->rng, n > 1 ? n - 1 : n)];      /* rests only when nothing else goes */
    else pick = blind(s, 1, &s->rng);
    s->plan = (uint8_t)pick;
    int f = pick < ACT_REST ? mv[sp[ccur(s, 1)->sp].moves[pick]].fam : FAM_CALM;
    s->shown[0] = (uint8_t)f;
    s->shown[1] = 0;
    s->shown_n = 1;
    /* a bluff: two postures, one of them true */
    int t = trait(ccur(s, 0)), dice = rs_rng_range(&s->rng, 100), side = rs_rng_range(&s->rng, 2), step = rs_rng_range(&s->rng, 2);
    if (f && dice < s->clever * 25 && t != TX_KEENEYES && t != TX_RIPPLES) {
        s->shown[side] = (uint8_t)f;
        s->shown[1 - side] = (uint8_t)(1 + (f + step) % 3);
        s->shown_n = 2;
    }
}

/* ---- players of all kinds, for the tests ------------------------------------------------------------------------------------------- */
int show_bot(const show *s, int level)
{
    show t = *s;                                                /* a dice of its own, from the same place */
    t.rng.s ^= 0x9e3779b9u + s->round * 7919u;
    int acts[ACT_COUNT], n = 0;
    for (int a = 0; a < (level >= 2 ? ACT_COUNT : ACT_REST); a++)
        if (show_can(s, 0, a)) acts[n++] = a;
    if (!n) return ACT_REST;
    if (level == 3) return blind(s, 0, &t.rng);
    if (level <= 0) return acts[rs_rng_range(&t.rng, n)];
    if (level == 1) {                                           /* looks at the arrows on the buttons, not at the numbers */
        for (int k = 0; k < 6; k++) {
            int a = acts[rs_rng_range(&t.rng, n)];
            if (show_beats(mv[sp[ccur(s, 0)->sp].moves[a]].fam, s->shown[0])) return a;
        }
        return acts[rs_rng_range(&t.rng, n)];
    }
    int best = -9999, pick = ACT_REST;
    for (int i = 0; i <= n; i++) {
        int a = i < n ? acts[i] : ACT_REST, v = 0, k = 0;
        for (int j = 0; j < s->shown_n; j++)                    /* the moves of the other that fit what it shows */
            for (int p = 0; p <= ACT_REST; p++) {
                int f = p < ACT_REST ? mv[sp[ccur(s, 1)->sp].moves[p]].fam : FAM_CALM;
                if (show_can(s, 1, p) && f == s->shown[j]) { v += value(s, 0, a, p); k++; }
            }
        v = v * 8 / (k ? k : 1) - (a >= ACT_SWAP0 ? 18 : 0);
        if (v > best) { best = v; pick = a; }
    }
    return pick;
}
