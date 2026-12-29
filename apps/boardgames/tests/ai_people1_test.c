/*
 * People against the bots: how a person fares against easy, medium and hard, in ten games (crokinole, papersoccer,
 * smugglers, pencilgp, puckduel, goofspiel, yut, alleycats, tidepools, dotsiege). The self-play tests
 * (tests/ai_<id>_test.c) tell whether a level beats the one below; this one tells whether a person has a game. The
 * people are stand-ins, made without a look into the bots:
 *   newcomer   legal, half at random; takes a win or a capture that stares at him three times in four, seldom sees a
 *              threat (one in four)
 *   casual     looks one move ahead, misses what he looks at one time in four
 *   careful    looks at the answer too, or knows the odds; slips one time in ten or twenty
 * In crokinole and puckduel they also have a hand: errors of aim and strength, a delay.
 *   ai_people1_test                      a few games each: legal, ended (make test)
 *   ai_people1_test --full [id...]       200 games a pairing (-n N: so many; half of them against hard), the table,
 *                                        held to its bands
 *     -j 3 jobs at once   -v 1 another variant than the game's first   -r 4 the fifth pairing only
 *      --levels the levels against each other too
 *     --first the bots' first moves in the game's notation, and how many of 24 games start alike
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#define _DEFAULT_SOURCE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "ai.h"
#include "bots.h"
#include "games/alleycats.h"
#include "games/crokinole.h"
#include "games/dotsiege.h"
#include "games/goofspiel.h"
#include "games/papersoccer.h"
#include "games/pencilgp.h"
#include "games/puckduel.h"
#include "games/smugglers.h"
#include "games/tidepools.h"
#include "games/yut.h"

enum { NEW, CASUAL, CAREFUL, PEOPLE, LEVEL = PEOPLE };   /* a player: a person, or LEVEL + a bot's level */
static const char *const WHO[] = {"newcomer", "casual", "careful", "easy", "medium", "hard"};

static int chance(ai_rng *r, int pct) { return ai_rand_n(r, 100) < pct; }
static int sees(ai_rng *r, int who, int a, int b, int c) { return chance(r, who == NEW ? a : who == CASUAL ? b : c); }
static float gauss(ai_rng *r)
{
    return sqrtf(-2 * logf((float)ai_rand_f(r) + 1e-6f)) * cosf(6.2831853f * (float)ai_rand_f(r));
}

/* the best of n by its worth; -1: none */
static int best_of(const float *v, int n)
{
    int b = n ? 0 : -1;
    for (int i = 1; i < n; i++) if (v[i] > v[b]) b = i;
    return b;
}

/* ---- crokinole: a target, a hand ----------------------------------------------------------------------------------- */
static crk_game Ck;
const crk_game *crokinole_live(void) { return &Ck; }
int crokinole_show(const char *s)
{
    int a, b, c, n;
    return crk_parse(s, &a, &b, &c, &n) && !s[n] && crk_play(&Ck, a, b, c, NULL);
}
static void ck_reset(int v, uint32_t seed) { (void)seed; crk_game_new(&Ck, v, 2); }
static int ck_actor(void) { return crk_now(&Ck)->turn; }
static int ck_result(void) { int s = crk_now(&Ck)->status; return s == CRK_PLAY ? -1 : s - CRK_WIN0; }
static void ck_score(int *s) { for (int i = 0; i < 2; i++) s[i] = crk_score(crk_now(&Ck), i); }
static int ck_person(int who, ai_rng *r, char *m)
{
    /* the hand: the screen's sway (sway() in crokinole.c: 1.7 degrees and 5 % of the power for who lets go blindly, a
     * third of it for who waits for the moment), and his own pull */
    static const float DEG[] = {1.9f, 1.3f, 0.7f}, POW[] = {0.12f, 0.08f, 0.055f};
    static const int TRIES[] = {1, 6, 14};      /* the shots he thinks of */
    const crk_pos *p = crk_now(&Ck);
    int me = p->turn, open = !crk_on(p, !me), best[3] = {0};
    float bv = -1e9f;
    for (int k = 0, tries = 0; tries < 60 && k < TRIES[who]; tries++) {
        int pos = crk_free_pos(p, me, tries ? ai_rand_n(r, 1601) - 800 : 0), t = 0, pow;
        float x, y, d, tx = CRK_MID, ty = CRK_MID;
        crk_spot(p, me, pos, &x, &y);
        if (!open) {                            /* a disc of the other side: the first one there that he sees */
            t = 1 + ai_rand_n(r, p->w.n - 1);
            if (p->w.b[t].down != CRK_ON || p->team[t] == me) continue;
            tx = p->w.b[t].x, ty = p->w.b[t].y;
            float l = hypotf(tx - x, ty - y);
            if (tries < 50 && crk_ray(&p->w, x, y, (tx - x) / l, (ty - y) / l, &d) != t) continue;
            if (who > NEW) tx += (float)ai_rand_n(r, 5) - 2, ty += (float)ai_rand_n(r, 5) - 2;   /* full or thin */
        }
        pow = open ? crk_power_for(42) : 400 + ai_rand_n(r, 450);
        int ang = cue_angle(tx - x, ty - y);
        float v = 0;
        if (who > NEW) {                        /* about what it would do */
            crk_pos q = *p, end;
            end.shot = 0;
            if (!crk_shot(&q, pos, ang, pow, NULL, &end)) continue;
            const crk_pos *z = end.shot ? &end : &q;
            v = (float)(crk_points(z, me) - crk_points(z, !me)) + (who == CASUAL ? 6 : 3) * gauss(r);
        }
        k++;
        if (v > bv) bv = v, best[0] = pos, best[1] = ang, best[2] = pow;
    }
    if (bv < -1e8f) {                           /* nothing in sight: the middle, hard */
        float x, y;
        best[0] = crk_free_pos(p, me, 0);
        crk_spot(p, me, best[0], &x, &y);
        best[1] = cue_angle(CRK_MID - x, CRK_MID - y), best[2] = 700;
    }
    best[1] = (best[1] + 36000 + (int)(gauss(r) * DEG[who] * 100)) % 36000;
    best[2] = (int)((float)best[2] * (1 + gauss(r) * POW[who]));
    best[2] = best[2] < 1 ? 1 : best[2] > 1000 ? 1000 : best[2];
    sprintf(m, "%d:%d:%d", best[0], best[1], best[2]);
    return 1;
}

/* ---- papersoccer: runs of a few lines; the goal it leaves ----------------------------------------------------------- */
static psc_game Ps;
const psc_game *papersoccer_live(void) { return &Ps; }
int papersoccer_show(const char *move)
{
    int ply = Ps.ply;
    if (!psc_script(&Ps, move)) { Ps.ply = ply; return 0; }
    return Ps.ply > ply;
}
static void psc_reset(int v, uint32_t seed) { (void)seed; psc_new(&Ps, 6 + 2 * v, 8 + 2 * v); }
static int psc_actor(void) { return psc_now(&Ps)->side; }
static int psc_result(void) { return psc_now(&Ps)->over - 1; }
static float psc_far(const psc_pos *p, int goal)  /* the steps from the ball to a goal's mouth, as the crow flies */
{
    int x = abs(PS_X(p->ball) - p->w / 2) - 1, y = goal ? p->h + 1 - PS_Y(p->ball) : PS_Y(p->ball) + 1;
    return (float)(x > y ? x : y) + 0.2f * (float)(x > 0 ? x : 0);
}
typedef struct { int who, me, max, seen, n; ai_rng *r; float best; char now[12], out[12]; } psc_look;
static void psc_runs(psc_look *l, const psc_pos *p, int n)
{
    for (int d = 0; d < 8; d++) {
        if (!psc_can(p, d) || psc_what(p, d) == PS_LOSES) continue;
        int what = psc_what(p, d);
        psc_pos q = *p;
        uint8_t shot[PS_POINTS];
        psc_make(&q, d);
        l->now[n] = psc_digit(d);
        l->now[n + 1] = 0;
        if (what == PS_BOUNCE && n + 1 < l->max && l->seen < 3000) { psc_runs(l, &q, n + 1); continue; }
        l->seen++;
        if (what == PS_BOUNCE) continue;
        float v = 1000;
        if (what == PS_NEXT) {
            v = 0.6f * (float)ai_rand_f(l->r) + psc_far(&q, l->me) * 0.5f - psc_far(&q, !l->me);
            int k = psb_shot(&q, shot, PS_POINTS);   /* the run he leaves */
            if (k && sees(l->r, l->who, 25, k <= 3 ? 75 : 35, k <= 5 ? 95 : 75)) v -= 100;
            if (l->who == CAREFUL && !k) {      /* how near the other gets with one plain run */
                float near = 99;
                for (int e = 0; e < 8; e++)
                    if (psc_can(&q, e) && psc_what(&q, e) != PS_LOSES) {
                        psc_pos z = q;
                        psc_make(&z, e);
                        near = fminf(near, psc_far(&z, l->me) - (z.side == q.side ? 1 : 0));
                    }
                v += 0.5f * near;
            }
        } else if (!sees(l->r, l->who, 85, n < 3 ? 90 : 60, n < 4 ? 98 : 85)) continue;
        if (v > l->best) l->best = v, strcpy(l->out, l->now);
    }
}
static int psc_person(int who, ai_rng *r, char *m)
{
    const psc_pos *p = psc_now(&Ps);
    psc_look l = {.who = who, .me = p->side, .max = who == NEW ? 1 : who == CASUAL ? 3 : 5, .r = r, .best = -1e9f};
    if (who == NEW) {                           /* a line at a time, more or less towards the goal */
        float v[8];
        for (int d = 0; d < 8; d++) {
            v[d] = -1e9f;
            if (!psc_can(p, d)) continue;
            psc_pos q = *p;
            uint8_t shot[PS_POINTS];
            int what = psc_what(p, d);
            psc_make(&q, d);
            v[d] = what == PS_LOSES ? -1e6f : what == PS_WINS ? 1e6f * (chance(r, 85) ? 1 : 0) :
                   2.4f * (float)ai_rand_f(r) - psc_far(&q, !p->side) + (what == PS_BOUNCE ? 0.4f : 0);
            if (what == PS_NEXT && psb_shot(&q, shot, 2) && chance(r, 25)) v[d] -= 50;
        }
        m[0] = psc_digit(best_of(v, 8));
        m[1] = 0;
        return 1;
    }
    psc_runs(&l, p, 0);
    if (l.best < -1e8f) {                       /* only longer runs, or none: any line */
        int d = 0;
        for (int k = 0; k < 40; k++) { d = ai_rand_n(r, 8); if (psc_can(p, d) && (k > 30 || psc_what(p, d) != PS_LOSES)) break; }
        while (!psc_can(p, d)) d = (d + 1) & 7;
        l.out[0] = psc_digit(d), l.out[1] = 0;
    }
    strcpy(m, l.out);
    return 1;
}

/* ---- smugglers: the mist on the screen, the nearest cove ----------------------------------------------------------- */
static smg_game Sm;
const smg_game *smugglers_live(void) { return &Sm; }
int smugglers_show(const char *move)
{
    return smg_script(&Sm, move) && (Sm.pos.phase != SM_DAWN || smg_play(&Sm, SM_GO));
}
static void smg_reset(int v, uint32_t seed) { (void)seed; smg_new(&Sm, v); }
static int smg_actor(void) { return smg_side(&Sm.pos); }
static int smg_result(void) { return Sm.pos.phase == SM_OVER ? Sm.pos.over - 1 : -1; }
static void smg_score(int *s) { s[0] = Sm.pos.crates[0], s[1] = Sm.pos.crates[1]; }
static int smg_person(int who, ai_rng *r, char *m)
{
    const smg_bay *b = &Sm.bay;
    smg_pos p;
    uint8_t mv[SM_MOVES];
    float v[SM_MOVES], mist[SM_CELLS];
    smg_view(&Sm.pos, smg_side(&Sm.pos), &p);
    int n = smg_moves(b, &p, mv), slip = !sees(r, who, 60, 75, 92);
    if (p.phase == SM_KEEP) {
        smg_chart(b, &p, mist);
        for (int i = 0; i < n; i++) {
            int sail = mv[i] < SM_BEAM, at = sail ? mv[i] : p.patrol, beam = sail ? p.beam : mv[i] - SM_BEAM;
            float now = 0, near = 0, lit = 0;
            for (int c = 0; c < b->n; c++) {
                if (mist[c] <= 0) continue;
                if (smg_near(b, at, c)) now += mist[c];
                else if (smg_lit(b, beam, c)) lit += mist[c] * (who == CAREFUL && b->dist[at][c] > 4 ? 0.5f : 1);
                near += mist[c] / (1 + b->dist[at][c]);
            }
            v[i] = who == NEW ? near + 0.3f * lit : now + near + (who == CASUAL ? 0.3f : 0.45f) * lit;
            v[i] += (slip ? 2 : 0.08f) * (float)ai_rand_f(r);
        }
    } else {
        for (int i = 0; i < n; i++) {
            int c = mv[i], k = b->cove[c], land = k >= 0 && !(p.landed >> k & 1), d = b->dist[p.patrol][c];
            float far = 30;
            for (int q = 0; q < b->coves; q++) {
                if (p.landed >> q & 1) continue;
                float f = b->dist[c][b->at[q]] + (who == CAREFUL && b->dist[p.patrol][b->at[q]] < 3 ? 1 : 0);
                far = fminf(far, f);
            }
            if (land) far = 0;
            v[i] = (land ? 2.5f : 0) - far + (slip ? 5 : 0.7f) * (float)ai_rand_f(r);
            if (smg_lit(b, p.beam, c) && sees(r, who, 60, 90, 100)) v[i] -= 3;
            if (d <= (who == NEW ? 1 : 2) && sees(r, who, 50, 80, 100)) v[i] -= 2.5f;
            if (who == CAREFUL && p.boat >= 0 && b->dist[p.boat][c] == 2 && b->dist[p.patrol][p.boat] < 4) v[i] -= 0.8f;
        }
    }
    smg_write(b, mv[best_of(v, n)], m);
    return 1;
}

/* ---- pencilgp: how far the road can be seen ------------------------------------------------------------------------- */
static pgp_game Pg;
const pgp_game *pencilgp_live(void) { return &Pg; }
int pencilgp_show(const char *move) { return pgp_script(&Pg, move); }
static void pgp_reset(int v, uint32_t seed) { pgp_new(&Pg, v, seed, 2); }
static int pgp_actor(void) { return pgp_now(&Pg)->side; }
static int pgp_result(void) { int o = pgp_now(&Pg)->over; return !o ? -1 : o == 3 ? 2 : o - 1; }
/* the farthest a car gets in so many more turns, on the road all the time; below 0: into the grass before that */
static float pgp_ahead(int x, int y, int vx, int vy, int turns)
{
    const pgp_track *t = &Pg.t;
    if (!turns) return t->prog[PG_PT(x, y)];
    float best = -1000 + (float)turns * -100;
    for (int i = 0; i < 9; i++) {
        int wx = vx + PG_DX(i), wy = vy + PG_DY(i), past;
        if (abs(wx) > PG_V || abs(wy) > PG_V) continue;
        int k = pgp_stroke(t, x, y, wx, wy, &past, NULL, NULL);
        if (k == PG_LINE) return 1100 + 300 * (float)turns + (float)past;
        if (k == PG_GRASS || (!wx && !wy)) continue;
        best = fmaxf(best, pgp_ahead(x + wx, y + wy, wx, wy, turns - 1));
    }
    return best;
}
static int pgp_person(int who, ai_rng *r, char *m)
{
    const pgp_pos *p = pgp_now(&Pg);
    const pgp_car *c = &p->car[p->side];
    float v[9];
    int look = who == NEW ? chance(r, 60) : who == CASUAL ? chance(r, 75) ? 2 : 1 : chance(r, 93) ? 3 : 2;
    for (int i = 0; i < 9; i++) {
        int k = pgp_dot(&Pg.t, p, i), vx = c->vx + PG_DX(i), vy = c->vy + PG_DY(i);
        v[i] = -1e9f;
        if (!pgp_can(&Pg.t, p, i)) continue;
        v[i] = k == PG_FINISH ? 1e6f : k != PG_FREE ? -1e6f : pgp_ahead(c->x + vx, c->y + vy, vx, vy, look);
        v[i] += (float)ai_rand_f(r) * (who == NEW ? 45 : who == CASUAL ? 12 : 3);
        if (who == NEW && vx * vx + vy * vy > 13) v[i] -= 60;   /* he does not dare */
    }
    m[0] = (char)('1' + best_of(v, 9));
    m[1] = 0;
    return 1;
}

/* ---- goofspiel ------------------------------------------------------------------------------------------------------ */
static gf_game Gf;
const gf_game *goofspiel_live(void) { return &Gf; }
int goofspiel_show(const char *move) { return gf_script(&Gf, move); }
static void gf_reset(int v, uint32_t seed) { gf_new(&Gf, v, 2, seed); }
static int gf_actor(void) { return gf_turn(&Gf.pos, 0); }
static int gf_result(void) { return !Gf.pos.over ? -1 : gf_winners(&Gf.pos) == 3 ? 2 : gf_winners(&Gf.pos) == 2; }
static void gf_score(int *s) { s[0] = Gf.pos.score[0], s[1] = Gf.pos.score[1]; }
static int gf_near(unsigned hand, float want)   /* the card held nearest to that */
{
    int best = 0;
    for (int c = 1; c <= GF_CARDS; c++)
        if (hand >> c & 1 && (!best || fabsf((float)c - want) < fabsf((float)best - want))) best = c;
    return best;
}
static int gf_person(int who, ai_rng *r, char *m)
{
    gf_pos p;
    int q = gf_turn(&Gf.pos, 0);
    gf_view(&Gf.pos, q, &p);
    unsigned mine = p.hand[q], its = gf_hand_at(&p, !q, p.round);
    int stake = p.lot + p.carry, card;
    if (!sees(r, who, 60, 75, 95)) {            /* any card */
        do card = 1 + ai_rand_n(r, GF_CARDS); while (!(mine >> card & 1));
    } else if (who < CAREFUL) card = gf_near(mine, (float)stake + (who == NEW ? 3.5f : 1.5f) * gauss(r));
    else {                                      /* just over what the other would bid; or his worst card */
        int e = gf_near(its, (float)stake + 1.5f * gauss(r)), top = 31 - __builtin_clz(mine);
        card = 32 - __builtin_clz(its) - 1 < top && stake >= 9 ? gf_near(mine, (float)top) : 0;
        for (int c = e + 1; !card && c <= GF_CARDS && c <= stake + 3; c++) if (mine >> c & 1) card = c;
        if (!card) card = __builtin_ctz(mine);
    }
    sprintf(m, "%c%d", 'a' + q, card);
    return 1;
}

/* ---- yut ------------------------------------------------------------------------------------------------------------ */
static ygame Yu;
static int yu_step_back;
const ygame *yut_live(void) { return &Yu; }
int yut_show(const char *m)
{
    if (strcmp(m, "roll")) return yu_script(&Yu, m);
    ai_rng r;
    int f = 0;
    ai_seed(&r, ai_mix(ai_session_seed(), Yu.pos.throws));
    for (int i = 0; i < 4; i++) f |= (ai_rand_n(&r, 5) < 3) << i;
    return yu_throw(&Yu, yu_value(f, yu_step_back));
}
static void yu_reset(int v, uint32_t seed) { (void)seed; yu_new(&Yu, 2, yu_step_back = v); }
static int yu_actor(void) { return Yu.pos.turn; }
static int yu_result(void) { return Yu.pos.winner; }
static void yu_score(int *s) { s[0] = yu_home(&Yu.pos, 0), s[1] = yu_home(&Yu.pos, 1); }
static int yu_person(int who, ai_rng *r, char *m)
{
    const ypos *p = &Yu.pos;
    float v[YU_MEN * YU_THROWS];
    int me = p->turn;
    if (p->phase == YU_THROW) { strcpy(m, "roll"); return 1; }
    int slip = !sees(r, who, 0, 75, 95);
    for (int k = 0; k < YU_MEN * YU_THROWS; k++) {
        int man = k / YU_THROWS, w = k % YU_THROWS, to = yu_dest(p, man, w), from = p->at[me][man];
        v[k] = -1e9f;
        if (to < 0) continue;
        v[k] = 40 * (float)ai_rand_f(r);
        if (yu_takes(p, man, w) && sees(r, who, 75, 90, 100)) v[k] += 100 + 15 * (float)yu_takes(p, man, w);
        if (to == YU_HOME) v[k] += who == NEW ? 20 : 45;
        if (who == NEW || slip) continue;
        if (to == 5 || to == 10 || to == YU_CENTRE) v[k] += 35;   /* a short cut */
        for (int j = 0; j < YU_MEN; j++) if (j != man && to < YU_HOME && p->at[me][j] == to) v[k] += 20;
        if (who < CAREFUL) continue;
        for (int side = -1; side < 2; side += 2)   /* who can catch him there, and where he stands now */
            for (int j = 0, at = side < 0 ? to : from; j < YU_MEN; j++)
                for (int t = 1; t < YU_THROWS && at > 0 && at < YU_HOME; t++)
                    if (yu_first(p, !me, j) == j &&
                        yu_walk(p->at[!me][j], p->slant[!me] >> j & 1, t, NULL, NULL, NULL) == at)
                        v[k] += (float)side * 60 * (float)yu_odds(t, p->back) / YU_ODDS;
    }
    int k = best_of(v, YU_MEN * YU_THROWS);
    sprintf(m, "%c%c", 'a' + k / YU_THROWS, k % YU_THROWS == YU_BACK ? '-' : '0' + k % YU_THROWS);
    return 1;
}

/* ---- alleycats ------------------------------------------------------------------------------------------------------ */
static ac_game Ac;
const ac_game *alleycats_live(void) { return &Ac; }
int alleycats_show(const char *move) { return ac_script(&Ac, move); }
static void ac_reset(int v, uint32_t seed) { (void)seed; ac_new(&Ac, v); }
static int ac_actor(void) { return ac_turn(&Ac, 0); }
static int ac_result(void) { return !Ac.over ? -1 : Ac.over - 1; }
static void ac_score(int *s) { s[0] = Ac.pos.score[0], s[1] = Ac.pos.score[1]; }
static int ac_way(int q, int from, int to)      /* the runs from a square to another */
{
    uint8_t d[AC_CELLS], line[AC_CELLS];
    int n = 0;
    memset(d, 20, sizeof d);
    d[line[n++] = (uint8_t)from] = 0;
    for (int i = 0; i < n; i++)
        for (int w = 0; w < 4; w++) {
            int c = Ac.map.next[q][line[i]][w];
            if (c >= 0 && d[c] == 20) d[c] = (uint8_t)(d[line[i]] + 1), line[n++] = (uint8_t)c;
        }
    return d[to];
}
static float ac_worth(const ac_pos *p, int q)   /* his fish home, the one in his mouth, the way */
{
    float v = 14 * (float)p->score[q];
    if (ac_mouth(p, q) >= 0) return v + 11 - (float)ac_way(q, p->cat[q], Ac.map.home[q]);
    int near = 20;
    for (int i = 0; i < Ac.map.nfish; i++)
        if (p->fish[i] < AC_CELLS && ac_way(q, p->cat[q], p->fish[i]) < near) near = ac_way(q, p->cat[q], p->fish[i]);
    return v - 0.7f * (float)near;
}
static int ac_random(const ac_pos *from, int q, ai_rng *r, uint8_t *plan)   /* a plan, runs rather than whims */
{
    ac_pos t = *from;
    for (int n = 0, k = 0; n < AC_STEPS && k < 500; k++) {
        int a = ai_rand_n(r, AC_ACTS);
        if (a >= AC_SHOVE && !chance(r, 15)) continue;
        if (ac_ghost(&Ac.map, &t, q, a)) plan[n++] = (uint8_t)a;
    }
    return 1;
}
/* the plan he would like best were he alone, of so many he thinks of */
static void ac_fancy(int q, int looks, ai_rng *r, uint8_t *best)
{
    float bv = -1e9f;
    for (int k = 0; k < looks; k++) {
        uint8_t plan[AC_STEPS];
        ac_pos t = Ac.pos;
        ac_random(&t, q, r, plan);
        for (int i = 0; i < AC_STEPS; i++) ac_ghost(&Ac.map, &t, q, plan[i]);
        float v = ac_worth(&t, q) + 0.5f * (float)ai_rand_f(r);
        if (v > bv) bv = v, memcpy(best, plan, AC_STEPS);
    }
}
static int ac_person(int who, ai_rng *r, char *m)
{
    int q = ac_turn(&Ac, 0), a = Ac.pos.cat[q], b = Ac.pos.cat[!q];
    int beside = abs(a % AC_W - b % AC_W) + abs(a / AC_W - b / AC_W) == 1;
    uint8_t plan[AC_STEPS] = {0};
    ac_fancy(q, who == NEW ? chance(r, 25) ? 3 : 25 : chance(r, 25) ? 12 : 150, r, plan);
    if (who < CAREFUL) {
        if (beside && !Ac.pos.dizzy[q] && ac_mouth(&Ac.pos, !q) >= 0 && sees(r, who, 40, 65, 0)) plan[0] = AC_SHOVE;
        else if (beside && !Ac.pos.dizzy[q] && ac_mouth(&Ac.pos, q) >= 0 && sees(r, who, 10, 25, 0)) plan[0] = AC_HIDE;
        if (!ac_plan_ok(&Ac, q, plan)) ac_random(&Ac.pos, q, r, plan);   /* (the rest no longer fits) */
    } else {                                    /* what the other might do, and the best against it */
        uint8_t guess[3][AC_STEPS], mine[AC_STEPS];
        float bv = -1e9f;
        for (int g = 0; g < 3; g++) ac_fancy(!q, 120, r, guess[g]);
        for (int k = 0; k < 400; k++) {
            float v = 0;
            if (k) ac_random(&Ac.pos, q, r, mine);
            else memcpy(mine, plan, sizeof mine);
            for (int g = 0; g < 3; g++) {
                ac_pos t = Ac.pos;
                for (int i = 0; i < AC_STEPS && !ac_won(&Ac.map, &t); i++)
                    ac_play_step(&Ac.map, &t, q ? guess[g][i] : mine[i], q ? mine[i] : guess[g][i], NULL);
                v += ac_worth(&t, q) - 0.4f * ac_worth(&t, !q) + (float)ai_rand_f(r);
            }
            if (v > bv) bv = v, memcpy(plan, mine, sizeof plan);
        }
    }
    ac_write(q, plan, m);
    return 1;
}

/* ---- tidepools ------------------------------------------------------------------------------------------------------ */
static tide_game Td;
const tide_game *tidepools_live(void) { return &Td; }
int tidepools_show(const char *move) { return tide_script(&Td, move); }
static void td_reset(int v, uint32_t seed) { tide_new(&Td, v, seed); }
static int td_actor(void) { return tide_now(&Td)->side; }
static int td_result(void) { return tide_over(&Td.b, tide_now(&Td)) ? tide_lead(tide_now(&Td)) : -1; }
static void td_score(int *s) { s[0] = tide_now(&Td)->pearls[0], s[1] = tide_now(&Td)->pearls[1]; }
static float td_worth(const tide_pos *p, int me)
{
    float v = 0;
    for (int q = 0; q < 2; q++) {
        float s = 3 * (float)p->pearls[q] - 2 * (float)p->sea[q];
        for (int c = 0; c < TIDE_CELLS; c++) {
            if (p->pool[c] == 1 + q) s += 1.4f * (float)Td.b.v[c];
            if (p->crab[c] == 1 + q && tide_change(&Td.b, p->ply, c) == 1 && tide_dry(&Td.b, p->ply, c)) s -= 1;
        }
        v += q == me ? s : -s;
    }
    return v;
}
static int td_person(int who, ai_rng *r, char *m)
{
    const tide_pos *p = tide_now(&Td);
    int mv[TIDE_MOVES], n = tide_moves(&Td.b, p, mv), me = p->side, slip = !sees(r, who, 60, 75, 93);
    float v[TIDE_MOVES];
    for (int i = 0; i < n; i++) {
        tide_pos q = *p, z;
        tide_walk(&Td.b, &q, mv[i]);
        v[i] = (slip ? 12 : 0.6f) * (float)ai_rand_f(r);
        if (who == NEW || (who == CASUAL && chance(r, 25)))   /* the colours it takes; the tide only seldom */
            for (int c = 0; c < TIDE_CELLS; c++)
                v[i] += (float)Td.b.v[c] * (float)((q.pool[c] == 1 + me) - (q.pool[c] == 2 - me));
        if (who == NEW) continue;
        tide_flow(&Td.b, &q);
        if (who == CASUAL) { v[i] += td_worth(&q, me); continue; }
        int an[TIDE_MOVES], k = tide_over(&Td.b, &q) ? 0 : tide_moves(&Td.b, &q, an);
        float worst = k ? 1e9f : td_worth(&q, me);
        for (int j = 0; j < k; j++) {
            z = q;
            tide_make(&Td.b, &z, an[j]);
            worst = fminf(worst, td_worth(&z, me));
        }
        v[i] += worst;
    }
    tide_write(mv[best_of(v, n)], m);
    return 1;
}

/* ---- dotsiege ------------------------------------------------------------------------------------------------------- */
static ds_game Ds;
const ds_game *dotsiege_live(void) { return &Ds; }
int dotsiege_show(const char *move)
{
    int ply = Ds.ply;
    if (!ds_script(&Ds, move)) { Ds.ply = ply; return 0; }
    return Ds.ply > ply;
}
static void ds_reset(int v, uint32_t seed)
{
    static const int SIZE[3][2] = {{9, 12}, {10, 14}, {12, 16}};
    (void)seed;
    ds_new(&Ds, SIZE[v][0], SIZE[v][1]);
}
static int ds_actor(void) { return ds_now(&Ds)->side; }
static int ds_result(void) { return ds_now(&Ds)->over ? ds_winner(ds_now(&Ds)) : -1; }
static void ds_score(int *s) { s[0] = ds_now(&Ds)->took[0], s[1] = ds_now(&Ds)->took[1]; }
static int ds_touch(const ds_pos *p, int pt, int who)   /* the live dots of who's round a point */
{
    int n = 0;
    for (int d = 0; d < 8; d++) n += ds_live(p, pt + DS_STEP[d], who);
    return n;
}
/* the points where who would take dots at once: the best one (0: none), their number in *n */
static int ds_shuts(const ds_pos *p, int who, int *n)
{
    int best = 0, most = 0;
    *n = 0;
    for (int i = 0; i < DS_PTS; i++) {
        if (!ds_free(p, i) || ds_touch(p, i, who) < 2) continue;
        ds_pos q = *p;
        q.side = (uint8_t)who;
        if (!ds_make(&q, i, NULL) || q.took[who] <= p->took[who]) continue;
        ++*n;
        if (q.took[who] - p->took[who] > most) most = q.took[who] - p->took[who], best = i;
    }
    return best;
}
static int ds_person(int who, ai_rng *r, char *m)
{
    const ds_pos *p = ds_now(&Ds);
    int me = p->side, n, k, pt = ds_shuts(p, me, &n), last = Ds.ply ? Ds.move[Ds.ply - 1] : 0, it;
    if (!pt && p->stops && (who == NEW || p->took[me] - p->took[!me] >= !me)) { strcpy(m, "stop"); return 1; }
    if (!pt || !sees(r, who, 75, 90, 99)) {
        pt = 0;
        if ((it = ds_shuts(p, !me, &n)) && sees(r, who, 25, 75, 95)) pt = it;
    }
    if (!pt && who == CAREFUL)                  /* a dot that would leave him two holes to stop: he takes the place */
        for (int i = 0, t = ai_rand_n(r, DS_PTS); i < DS_PTS && !pt; i++, t = (t + 1) % DS_PTS) {
            if (!ds_free(p, t) || !ds_touch(p, t, me) || ds_touch(p, t, !me) < 2 || !sees(r, who, 0, 0, 85)) continue;
            ds_pos z = *p;
            z.side ^= 1;
            ds_make(&z, t, NULL);
            ds_shuts(&z, !me, &n);
            if (n > 1) pt = t;
        }
    if (!pt) {                                  /* a dot in the fight: near the last one, touching both */
        float bv = -1e9f;
        for (int t = 0; t < (who == NEW ? 3 : who == CASUAL ? 10 : 26); t++) {
            int q = 0;
            for (k = 0; k < 300 && !q; k++) {
                q = last && k < 60 && chance(r, 75) ? last + (ai_rand_n(r, 5) - 2) * DS_ROW + ai_rand_n(r, 5) - 2 :
                    ai_rand_n(r, DS_PTS);
                if (q < 0 || q >= DS_PTS || !ds_free(p, q) || (k < 200 && !ds_touch(p, q, 0) && !ds_touch(p, q, 1))) q = 0;
            }
            if (!q) for (q = 1; q < DS_PTS - 1 && !ds_free(p, q); q++) {}
            float v = (float)ai_rand_f(r) + (ds_touch(p, q, 0) && ds_touch(p, q, 1) ? 1 : 0);
            if (who > NEW) {                    /* what it threatens, and what it leaves */
                ds_pos z = *p;
                ds_make(&z, q, NULL);
                if (z.took[!me] > p->took[!me]) v -= 9;
                ds_shuts(&z, me, &n);
                ds_shuts(&z, !me, &k);
                v += (n > 1 ? who == CASUAL ? 2 : 6 : who == CASUAL ? n : 0.2f * (float)n) - (k ? who == CASUAL ? 2 : 5 : 0);
            }
            if (v > bv) bv = v, pt = q;
        }
    }
    ds_name(pt, m);
    return 1;
}

/* ---- puckduel: a hand and an eye ------------------------------------------------------------------------------------ */
int puckduel_show(const char *move) { (void)move; return 1; }
int puckduel_unknown(void) { return -1; }
static const pd_skill HAND[PEOPLE] = {
    {.see = 0.165f, .move = 1050, .strike = 1450, .pull = 9000, .aim = 20, .miss = 115, .daze = 0.28f, .bank = 0.05f},
    {.see = 0.125f, .move = 1500, .strike = 1900, .pull = 15000, .aim = 14, .miss = 75, .daze = 0.15f, .bank = 0.1f},
    {.see = 0.095f, .move = 2000, .strike = 2600, .pull = 21000, .aim = 7, .miss = 60, .daze = 0.09f, .bank = 0.25f,
     .bounces = 1},
};
static const pd_skill *hand[2];
static void pd_both(pd_game *g, int seat) { pd_think(g, seat, hand[seat]); }

/* ---- the matches ---------------------------------------------------------------------------------------------------- */
typedef struct {
    const char *id;
    int variants, first;                        /* its variants, the one it opens with */
    void (*reset)(int variant, uint32_t seed);
    int  (*actor)(void), (*result)(void), (*play)(const char *move);
    int  (*person)(int who, ai_rng *r, char *move);
    void (*score)(int *s);
    int  band[6][2];                            /* a person's score in percent (ROWS below) */
} game;

static const int ROWS[6][2] = {{NEW, AI_EASY}, {CASUAL, AI_EASY}, {CASUAL, AI_MEDIUM}, {CASUAL, AI_HARD},
                               {CAREFUL, AI_HARD}, {CAREFUL, AI_MEDIUM}};
#define SKILL {{35, 65}, {62, 100}, {30, 62}, {0, 30}, {4, 50}, {45, 100}}
#define LUCK {{35, 65}, {50, 85}, {33, 62}, {15, 50}, {25, 53}, {35, 75}}   /* the throws, the bids: the weaker one often wins */

static const game GAMES[] = {
    {"crokinole", CRK_VARIANTS, 0, ck_reset, ck_actor, ck_result, crokinole_show, ck_person, ck_score, SKILL},
    {"papersoccer", 3, 1, psc_reset, psc_actor, psc_result, papersoccer_show, psc_person, NULL, SKILL},
    {"smugglers", SM_VARIANTS, 0, smg_reset, smg_actor, smg_result, smugglers_show, smg_person, smg_score,
     {{35, 65}, {62, 100}, {30, 62}, {0, 30}, {4, 50}, {28, 100}}},   /* (care helps little against a boat unseen) */
    {"pencilgp", PG_SIZES, PG_SHORT, pgp_reset, pgp_actor, pgp_result, pencilgp_show, pgp_person, NULL, SKILL},
    {"puckduel", PD_TABLES, 0, NULL, NULL, NULL, NULL, NULL, NULL, SKILL},
    {"goofspiel", GF_VARIANTS, 0, gf_reset, gf_actor, gf_result, goofspiel_show, gf_person, gf_score, LUCK},
    {"yut", 2, 0, yu_reset, yu_actor, yu_result, yut_show, yu_person, yu_score, LUCK},
    {"alleycats", AC_VARIANTS, 0, ac_reset, ac_actor, ac_result, alleycats_show, ac_person, ac_score, SKILL},
    {"tidepools", TIDE_BEACHES, 0, td_reset, td_actor, td_result, tidepools_show, td_person, td_score, SKILL},
    {"dotsiege", 3, 1, ds_reset, ds_actor, ds_result, dotsiege_show, ds_person, ds_score, SKILL},
};
#define NGAMES ((int)(sizeof GAMES / sizeof GAMES[0]))

typedef struct { int winner, plies, score[2]; float ms, most; } outcome;   /* winner: 0 a, 1 b, 2 a draw, -1 failed */

static double cpu_ms(void)                      /* the thread's own time: true on a busy machine too */
{
    struct timespec t;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
    return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6;
}

static outcome puck(int table, uint32_t seed, const int *who)
{
    static pd_game g;
    outcome o = {.winner = -1};
    for (int s = 0; s < 2; s++) hand[s] = who[s] < LEVEL ? &HAND[who[s]] : &pd_skills[who[s] - LEVEL];
    g.brain = pd_both;
    pd_new(&g, table, seed, 3);
    g.p.b[0].level = g.p.b[1].level = AI_MEDIUM;   /* (heard: the match does not wait for it) */
    for (; o.plies < 1200 * PD_HZ && g.p.phase != PD_OVER; o.plies++) g.nev = 0, pd_step(&g);
    o.winner = pd_winner(&g.p);
    o.score[0] = g.p.score[0], o.score[1] = g.p.score[1];
    o.plies /= PD_HZ;                           /* (seconds) */
    return o;
}

/* one game; the first `tell` moves printed */
static outcome match(const game *g, int variant, uint64_t seed, const int *who, int tell)
{
    outcome o = {.winner = -1};
    const bot *b = bot_find(g->id);
    ai_rng r;
    if (!g->reset) return puck(variant, (uint32_t)seed, who);
    ai_seed(&r, seed);
    g->reset(variant, 1 + ai_rand(&r) % 1000000);
    for (; (o.winner = g->result()) < 0 && o.plies < 3000; o.plies++) {
        char m[BOT_MOVE_CAP] = "";
        int seat = g->actor(), ok;
        ai_set_seed(ai_mix(seed, (uint64_t)o.plies));
        if (who[seat & 1] < LEVEL) ok = g->person(who[seat & 1], &r, m);
        else {
            double t0 = cpu_ms();
            ok = b->think(seat, who[seat & 1] - LEVEL, m, sizeof m);
            float ms = (float)(cpu_ms() - t0);
            o.ms += ms;
            if (ms > o.most) o.most = ms;
        }
        if (o.plies < tell) printf(" %s%s", who[seat & 1] < LEVEL ? "" : "*", m);
        else if (tell) return o;
        if (!ok || !g->play(m)) { printf("FAIL %s: \"%s\" refused (%s)\n", g->id, m, WHO[who[seat & 1]]); o.winner = -1; return o; }
    }
    if (g->score) g->score(o.score);
    o.ms /= (float)(o.plies / 2 + 1);
    return o;
}

static int fails;
static float slow[AI_LEVELS], slowest[AI_LEVELS];   /* a level's thinking, on average, at most (ms of this machine) */

/* n games of a against b, a starting every other one: a's score in percent */
static int pairing(const game *g, int variant, int a, int b, int n, int jobs)
{
    int fd[2], seen = 0, draws = 0;
    float won = 0, plies = 0, sa = 0, sb = 0, ms = 0;
    if (pipe(fd)) return -1;
    fflush(stdout);
    for (int w = 0; w < jobs; w++)
        if (!fork()) {
            for (int k = w; k < n; k += jobs) {
                int who[2] = {k & 1 ? b : a, k & 1 ? a : b};
                outcome o = match(g, variant, ai_mix(0x9e0 + (uint64_t)(a * 16 + b), (uint64_t)k), who, 0);
                if (k & 1) {
                    int t = o.score[0];
                    o.score[0] = o.score[1], o.score[1] = t;
                    if (o.winner == 0 || o.winner == 1) o.winner ^= 1;
                }
                if (write(fd[1], &o, sizeof o) != (ssize_t)sizeof o) _exit(1);
            }
            fflush(stdout);
            _exit(0);
        }
    close(fd[1]);
    for (outcome o; read(fd[0], &o, sizeof o) == (ssize_t)sizeof o;) {
        if (o.winner < 0) continue;
        seen++;
        won += o.winner == 0 ? 1 : o.winner == 2 ? 0.5f : 0;
        draws += o.winner == 2;
        plies += (float)o.plies, sa += (float)o.score[0], sb += (float)o.score[1], ms += o.ms;
        if (b >= LEVEL && a < LEVEL && o.most > slowest[b - LEVEL]) slowest[b - LEVEL] = o.most;
    }
    close(fd[0]);
    while (wait(NULL) > 0) {}
    if (seen < n) { printf("FAIL %s: %d of %d games played to their end\n", g->id, seen, n); fails++; }
    if (!seen) return -1;
    if (a < LEVEL) slow[b - LEVEL] = ms / (float)seen;
    int pct = (int)(100 * won / (float)seen + 0.5f);
    printf("  %-8s - %-6s %3d%%  (%d draws, %.0f %s, %.1f : %.1f)\n", WHO[a], WHO[b], pct, draws, plies / (float)seen,
           g->reset ? "moves" : "s", sa / (float)seen, sb / (float)seen);
    fflush(stdout);
    return pct;
}

static void first_moves(const game *g, int variant)
{
    for (int l = LEVEL; l < LEVEL + AI_LEVELS && g->reset; l++) {
        char seen[24][BOT_MOVE_CAP];
        int kinds = 0;
        for (int k = 0; k < 24; k++) {          /* the bot starts a new game */
            char m[BOT_MOVE_CAP] = "";
            g->reset(variant, 77);
            ai_set_seed(ai_mix(500, (uint64_t)k));
            if (!bot_find(g->id)->think(g->actor(), l - LEVEL, m, sizeof m)) break;
            int i = 0;
            while (i < kinds && strcmp(seen[i], m)) i++;
            if (i == kinds) strcpy(seen[kinds++], m);
        }
        printf("  %s: %d first moves in 24 games\n", WHO[l], kinds);
        for (int k = 0; k < 3; k++) {
            printf("    ");
            match(g, variant, 90 + (uint64_t)k, k & 1 ? (int[]){l, CASUAL} : (int[]){CASUAL, l}, 14);
            printf("\n");
        }
    }
}

int main(int argc, char **argv)
{
    int full = 0, n = 0, jobs = 3, variant = -1, levels = 0, first = 0, picked = 0, row = -1;
    unsigned want = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--full")) full = 1;
        else if (!strcmp(argv[i], "--levels")) levels = 1;
        else if (!strcmp(argv[i], "--first")) first = 1;
        else if (!strcmp(argv[i], "-n") && i + 1 < argc) n = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-j") && i + 1 < argc) jobs = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-r") && i + 1 < argc) row = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-v") && i + 1 < argc) variant = atoi(argv[++i]);
        else for (int k = 0; k < NGAMES; k++) if (!strcmp(argv[i], GAMES[k].id)) want |= 1u << k, picked = 1;
    }
    if (n < 1) n = full ? 200 : 4;
    if (jobs < 1) jobs = 1;
    for (int k = 0; k < NGAMES; k++) {
        const game *g = &GAMES[k];
        int v = variant < 0 || variant >= g->variants ? g->first : variant;
        if (picked && !(want >> k & 1)) continue;
        memset(slow, 0, sizeof slow), memset(slowest, 0, sizeof slowest);
        printf("%s (variant %d), %d games a pairing\n", g->id, v, n);
        if (first) { first_moves(g, v); continue; }
        for (int i = 0; i < 6; i++) {
            if (row >= 0 && i != row) continue;
            int pct = pairing(g, v, ROWS[i][0], LEVEL + ROWS[i][1], full && ROWS[i][1] == AI_HARD ? n / 2 : n, jobs);
            if (full && v == g->first && (pct < g->band[i][0] - 3 || pct > g->band[i][1] + 3)) {   /* (3: luck) */
                printf("FAIL %s: %s - %s %d%%, not %d to %d\n", g->id, WHO[ROWS[i][0]], WHO[LEVEL + ROWS[i][1]], pct,
                       g->band[i][0], g->band[i][1]);
                fails++;
            }
        }
        if (levels) for (int l = LEVEL + 1; l < LEVEL + AI_LEVELS; l++) pairing(g, v, l, l - 1, n, jobs);
        if (g->reset) printf("  thinking, ms: easy %.1f (%.0f at most), medium %.1f (%.0f), hard %.1f (%.0f)\n", slow[0],
                             slowest[0], slow[1], slowest[1], slow[2], slowest[2]);
    }
    printf("people: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
