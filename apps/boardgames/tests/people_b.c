/*
 * Stand-ins for people against the computer's levels, in the new board games 11 to 20: is each level beatable, and not
 * trivial, for somebody? (ai_<id>_test.c plays the levels against each other: that does not say.) Not one of "make
 * test"'s: a measure, to run by hand after a change to a level. Three people a game:
 *   newcomer  legal and near random; takes a win or a capture that is plain to see, seldom sees a threat
 *   casual    looks one move ahead with what the screen shows; one time in four it does not
 *   careful   looks at the answer too; hardly ever slips
 * and in the games of hand and eye: how long they look before they move, how far off they aim.
 * They see what the screen shows a person (the points a move would bring, the places that would tip the plank, the step
 * a cell would bring), never the shut box, the other's orders or the bot's search.
 *   gcc -O2 -std=c11 -Wall -Wextra -Iapps/boardgames/src -o build/people_b apps/boardgames/tests/people_b.c \
 *     apps/boardgames/src/ai.c apps/boardgames/src/bots.c \
 *     $(for g in cutjoin fairshares gravitywells lastplank riverbend pebblefootball petriduel containeryard yote \
 *       sprouts; do ls apps/boardgames/src/games/${g}_rules.c apps/boardgames/src/games/${g}_bot.c; done) -lm
 *   build/people_b <id> [-v variant] [-n games] [-j jobs] [-p pairing] [-s seeds]   the table (variant: the app's
 *                                      first; pairing: its line, from 0; seeds 1, 2...: other games)
 *   build/people_b <id> --show k         game k of newcomer against easy, its moves
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#define _DEFAULT_SOURCE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ai.h"
#include "bots.h"

#include "games/containeryard.h"
#include "games/cutjoin.h"
#include "games/fairshares.h"
#include "games/gravitywells.h"
#include "games/lastplank.h"
#include "games/pebblefootball.h"
#include "games/petriduel.h"
#include "games/riverbend.h"
#include "games/sprouts.h"
#include "games/yote.h"

enum { NEW = AI_LEVELS, CASUAL, CAREFUL };      /* after the levels */
static const char *const WHO[] = {"easy", "medium", "hard", "newcomer", "casual", "careful"};
static const int SLIP[] = {0, 0, 0, 100, 25, 5};   /* times in a hundred a person does not really look */

static ai_rng R;
static int rnd(int n) { return ai_rand_n(&R, n); }
static int pct(int p) { return rnd(100) < p; }
static double frac(void) { return ai_rand_f(&R); }
static double gauss(void) { return sqrt(-2 * log(frac() + 1e-9)) * cos(6.2831853 * frac()); }
static int slips(int kind) { return pct(SLIP[kind]); }

typedef struct {
    const char *id;
    int variants, first;
    void (*reset)(int variant, uint32_t seed);
    int (*actor)(void);
    int (*result)(void);                        /* -1, 0, 1, 2 a draw */
    int (*play)(const char *m);
    void (*person)(int kind, char *m);
} table;

/* ---- cut and join: by the clock ---------------------------------------------------------------------------------- */
static cj_game CJ;
const cj_game *cutjoin_live(void) { return &CJ; }
int cutjoin_due(void) { return -1; }
int cutjoin_show(const char *m) { return m[0] != 0; }

static int cj_way(int half, int next)
{
    uint8_t on[CJ_ROPES];
    int pick = -1, n = 0;
    cj_need(&CJ.m, CJ.p.rope[half], on);
    for (int r = 0; r < CJ.m.ropes; r++)
        if (on[r] && (!next || cj_can(&CJ.p, &CJ.m, half, r)) && !rnd(++n)) pick = r;
    return pick;
}

static int cj_any(int seat, int cut)
{
    int pick = -1, n = 0;
    for (int r = 0; r < CJ.m.ropes; r++)
        if (cj_can(&CJ.p, &CJ.m, seat, cut ? r | CJ_CUT : r) && !rnd(++n)) pick = r;
    return pick < 0 ? -1 : cut ? pick | CJ_CUT : pick;
}

static int cj_look(int kind, int seat)
{
    if (kind < AI_LEVELS) return cj_bot_pause(kind, CJ.p.won[seat] - CJ.p.won[!seat], ai_rand(&R));
    /* (who knows the game looks while the goat gets its breath back, and may tap early) */
    return kind == NEW ? 1000 + rnd(1300) : kind == CASUAL ? 150 + rnd(750) : 80 + rnd(400);
}

static int cj_person(int kind, int seat)
{
    int mine = cj_need(&CJ.m, CJ.p.rope[seat], NULL), his = cj_need(&CJ.m, CJ.p.rope[!seat], NULL);
    if (mine == 1 && pct(kind == NEW ? 80 : kind == CASUAL ? 95 : 100)) return cj_way(seat, 1);
    if (his == 1 && pct(kind == NEW ? 35 : kind == CASUAL ? 75 : 97)) return cj_way(!seat, 0) | CJ_CUT;
    if (kind == NEW && pct(40)) {               /* any rope */
        int m = cj_any(seat, pct(35));
        if (m >= 0) return m;
    }
    if (kind < CAREFUL || slips(kind)) return pct(35) ? cj_way(!seat, 0) | CJ_CUT : cj_way(seat, 1);
    int best = -1;                              /* the way that is short, and that few cuts end */
    double top = -1e9;
    for (int k = 0; k < 2 * CJ.m.ropes; k++) {
        int mv = k < CJ.m.ropes ? k : (k - CJ.m.ropes) | CJ_CUT;
        if (!cj_can(&CJ.p, &CJ.m, seat, mv)) continue;
        cj_pos t = CJ.p;
        cj_apply(&CJ.m, &t, seat, mv);
        int a = cj_need(&CJ.m, t.rope[seat], NULL), b = cj_need(&CJ.m, t.rope[!seat], NULL);
        int c = cj_cuts(&CJ.m, t.rope[seat]), d = cj_cuts(&CJ.m, t.rope[!seat]);
        double v = t.done ? 1000 : (b > 20 ? 20 : b) - a + 0.7 * ((c > 4 ? 4 : c) - (d > 4 ? 4 : d)) + 0.5 * frac();
        if (v > top) top = v, best = mv;
    }
    return best;
}

/* a whole match; the winner */
static int cj_match(int variant, uint32_t seed, const int kind[2], int *moves, char *note, int cap)
{
    enum { STEP = 20 };
    int wait[2];
    cj_new(&CJ, variant, seed);
    *moves = 0;
    while (cj_result(&CJ.p) < 0) {
        cj_next(&CJ);
        for (int s = 0; s < 2; s++) wait[s] = cj_look(kind[s], s) + (kind[s] >= AI_LEVELS ? 400 : 0);   /* a new map */
        for (int ms = 0; !CJ.p.done; ms += STEP) {
            cj_time(&CJ, STEP);
            for (int i = 0; i < 2 && !CJ.p.done; i++) {
                int s = (i + ms / STEP) & 1;
                if (CJ.p.rest[s] > 0 || (wait[s] -= STEP) > 0) continue;
                int m = kind[s] < AI_LEVELS ? cj_bot_move(&CJ.m, &CJ.p, s, kind[s], ai_rand(&R)) : cj_person(kind[s], s);
                if (m < 0 || !cj_play(&CJ, s, m)) return -1;
                wait[s] = cj_look(kind[s], s);
                ++*moves;
            }
            if (ms > 300000) return -1;
        }
    }
    cj_write(&CJ, note, cap);
    return cj_result(&CJ.p);
}

/* ---- cutlass and choose ------------------------------------------------------------------------------------------- */
static fs_game FS;
const fs_game *fairshares_live(void) { return &FS; }
int fairshares_show(const char *m) { return fs_script(&FS, m); }
static void fs_reset(int v, uint32_t s) { fs_new(&FS, v, s); }
static int fs_actor(void) { return fs_turn(&FS); }
static int fs_res(void) { return FS.over ? FS.over - 1 : -1; }

/* what the treasures `mine` bring q, by the points the scroll gives, less a part (`both`) of what the others bring the
 * other one */
static double fs_brings(const fs_game *v, int q, int mine, double both)
{
    uint8_t h[2][FS_TYPES];
    const uint8_t *six = fs_six(v, v->round);
    double shut = 0;
    memcpy(h, v->has, sizeof h);
    for (int i = 0; i < FS_SIX; i++) {
        int to = mine >> i & 1 ? q : !q;
        if (six[i] < FS_TYPES) h[to][six[i]]++;
        else shut = to == q ? 3 : -3 * both;    /* the shut one: a little something */
    }
    return fs_score(h, q) - fs_score(v->has, q) - both * (fs_score(h, !q) - fs_score(v->has, !q)) + shut;
}

static void fs_person(int kind, char *m)
{
    fs_game v;
    int q = fs_turn(&FS), slip = slips(kind);
    fs_view(&FS, q, &v);
    double loose = slip ? 5 : kind == CASUAL ? 1.5 : 1, both = slip ? 0 : kind == CASUAL ? 0.5 : 1;
    *m++ = (char)('a' + q);
    if (v.cut) {
        int one = FS_ALL & ~v.piles;
        double d = fs_brings(&v, q, one, both) - fs_brings(&v, q, v.piles, both) + 1.4 * loose * gauss();
        *m++ = d > 0 ? '1' : '2';
        *m = 0;
        return;
    }
    int best = 0;
    double top = -1e9;
    for (int s = 1; s < FS_ALL; s++) {          /* the piles it would mind least once the other has taken the one he likes */
        int n = 0;
        for (int i = 0; i < FS_SIX; i++) n += s >> i & 1;
        double a = fs_brings(&v, q, s, both), b = fs_brings(&v, q, FS_ALL & ~s, both);
        double his = fs_brings(&v, !q, s, 0) - fs_brings(&v, !q, FS_ALL & ~s, 0);
        double w = (slip || kind == CAREFUL ? (a < b ? a : b) : his > 0 ? b : a) - (kind == NEW ? 3 * abs(n - 3) : 0) + loose * gauss();
        if (w > top) top = w, best = s;
    }
    for (int i = 0; i < FS_SIX; i++) *m++ = (char)('1' + (best >> i & 1));
    *m = 0;
}

/* ---- crooked sky: hand and eye --------------------------------------------------------------------------------------- */
static gw_game GW;
static struct { int round, have, ang, pow, near, stale; } SHOT[2];   /* a person's best probe in this sky */
const gw_game *gravitywells_live(void) { return &GW; }
int gravitywells_show(const char *s)
{
    gw_move m;
    int n;
    return gw_parse(s, &m, &n) && !s[n] && gw_game_play(&GW, m, NULL);
}
static void gw_reset(int v, uint32_t s)
{
    gw_game_new(&GW, v, s);
    for (int q = 0; q < 2; q++) SHOT[q].round = -1;
}
static int gw_actor(void) { return GW.p.turn; }
static int gw_res(void) { return GW.p.status == GW_PLAY ? -1 : GW.p.status - GW_WIN0; }

static void gw_person(int kind, char *m)
{
    const gw_pos *p = &GW.p;
    int me = p->turn, halo = gw_halo(p);
    gw_move mv = {0, 0, 0};
    gw_flight f;
    if (gw_moon_turn(p)) {                      /* on the other one's last trail, or near it */
        static int16_t path[GW_STEPS + 1][2];
        mv = (gw_move){1, (int16_t)p->sky.moon[0], (int16_t)p->sky.moon[1]};
        f.steps = 0;
        if (p->aim[!me][1]) gw_fly(&p->sky, !me, p->aim[!me][0], p->aim[!me][1], halo, &f, path, GW_STEPS + 1);
        int off = kind == NEW ? 300 : kind == CASUAL ? 80 : 30;
        for (int t = 0; t < 60 && f.steps > 0; t++) {
            int i = rnd(f.steps + 1), x = path[i][0] * 10 / 64 + rnd(off) - off / 2, y = path[i][1] * 10 / 64 + rnd(off) - off / 2;
            if (gw_moon_ok(&p->sky, x, y)) { mv.a = (int16_t)x, mv.b = (int16_t)y; break; }
        }
        gw_name(mv, m, BOT_MOVE_CAP);
        return;
    }
    if (SHOT[me].round != p->round) memset(&SHOT[me], 0, sizeof SHOT[me]), SHOT[me].round = p->round;
    static const int IMAGINES[] = {0, 0, 0, 2, 3, 6};   /* ways weighed in the mind; how wrong the mind is; the hand */
    static const double EYE[] = {0, 0, 0, 0.8, 0.6, 0.35}, HAND[] = {0, 0, 0, 1.5, 1, 0.6};
    double a0, p0, wide;
    if (SHOT[me].have) {
        a0 = SHOT[me].ang / 10.0, p0 = SHOT[me].pow;
        wide = SHOT[me].near / 10.0 * 0.7 + 1;  /* the nearer it came, the smaller the change */
        if (wide > 25) wide = 25;
        wide *= 1 + 0.5 * SHOT[me].stale;       /* nothing gets nearer: something else */
    } else {                                    /* the first: straight at it, more or less */
        a0 = atan2(p->sky.st[!me][1] - p->sky.st[me][1], p->sky.st[!me][0] - p->sky.st[me][0]) * 57.29578;
        p0 = 110 + rnd(60);
        wide = 18;
    }
    double best = 1e9;
    for (int i = 0; i < IMAGINES[kind]; i++) {
        double a = a0 + wide * gauss(), w = p0 + 1.5 * wide * gauss();
        int ang = ((int)lround(10 * a) % 3600 + 3600) % 3600, pow = w < 20 ? 20 : w > GW_POW ? GW_POW : (int)w;
        gw_fly(&p->sky, me, ang, pow, halo, &f, NULL, 0);
        double v = (f.end == GW_HIT ? f.what == me ? 900 : 0 : f.near) + 20;
        v *= exp(EYE[kind] * gauss());
        if (v < best) best = v, mv.a = (int16_t)ang, mv.b = (int16_t)pow;
    }
    int ang = mv.a + (int)lround(10 * HAND[kind] * gauss()), pow = mv.b + (int)lround(1.5 * HAND[kind] * gauss());
    mv.a = (int16_t)((ang % 3600 + 3600) % 3600), mv.b = (int16_t)(pow < 1 ? 1 : pow > GW_POW ? GW_POW : pow);
    gw_fly(&p->sky, me, mv.a, mv.b, halo, &f, NULL, 0);     /* the trail it leaves */
    if (!SHOT[me].have || f.near < SHOT[me].near) {
        SHOT[me].have = 1, SHOT[me].ang = mv.a, SHOT[me].pow = mv.b, SHOT[me].near = f.near, SHOT[me].stale = 0;
    } else if (SHOT[me].stale < 6) SHOT[me].stale++;
    gw_name(mv, m, BOT_MOVE_CAP);
}

/* ---- tipping tide -------------------------------------------------------------------------------------------------- */
static lp_game LP;
const lp_game *lastplank_live(void) { return &LP; }
int lastplank_show(const char *s)
{
    int m = lp_read(&s);
    return m >= 0 && !*s && lp_play(&LP, m);
}
static void lp_reset(int v, uint32_t s) { lp_new(&LP, v, s); }
static int lp_actor(void) { return lp_now(&LP)->side; }
static int lp_res(void) { return lp_result(lp_now(&LP)); }

static int lp_gain(const lp_pos *p, int mv)     /* the points between them it would win, as the screen shows them */
{
    lp_pos q = *p;
    int me = p->side;
    lp_make(&q, mv);
    return lp_score(&q, me) - lp_score(p, me) - lp_score(&q, !me) + lp_score(p, !me);
}

static void lp_person(int kind, char *m)
{
    const lp_pos *p = lp_now(&LP);
    int mv[AI_MAX_MOVES], a[AI_MAX_MOVES], n = lp_moves(p, pct(kind == NEW ? 96 : 100), mv), best = -1;
    double top = -1e9;
    if (!n) n = lp_moves(p, 0, mv);             /* (the places that tip it are red) */
    int slip = slips(kind), looks = kind == NEW ? 3 : slip ? 4 : n;
    for (int i = 0; i < looks; i++) {
        int x = looks < n ? mv[rnd(n)] : mv[i % n];
        double v = lp_gain(p, x) + (kind == CAREFUL ? 0.5 : 2) * frac();
        if (kind == CAREFUL && !slip) {         /* the other one's best answer, and what is left to me */
            lp_pos q = *p;
            lp_make(&q, x);
            int k = lp_result(&q) < 0 ? lp_moves(&q, 1, a) : 1, most = 0;
            if (!k) v += 1000;
            for (int j = 0; j < k && lp_result(&q) < 0; j++) {
                int g = lp_gain(&q, a[j]);
                if (g > most) most = g;
            }
            v -= 0.8 * most;
            q.side = p->side;
            k = q.hand[q.side] ? lp_moves(&q, 1, a) : 9;
            if (k < 4) v -= 6 * (4 - k);
        }
        if (v > top) top = v, best = x;
    }
    lp_write(best, m);
}

/* ---- river bend ------------------------------------------------------------------------------------------------------ */
static riv_game RV;
const riv_game *riverbend_live(void) { return &RV; }
int riverbend_show(const char *s)
{
    int m = riv_read(riv_now(&RV), &s);
    return m >= 0 && !*s && riv_play(&RV, m);
}
static void rv_reset(int v, uint32_t s) { riv_new(&RV, v, s); }
static int rv_actor(void) { return riv_now(&RV)->side; }
static int rv_res(void) { return riv_over(riv_now(&RV)) ? riv_winner(riv_now(&RV)) : -1; }

static double rv_room(const riv_pos *p, int who)   /* the mills still have squares to be turned from */
{
    double sum = 0;
    int n = p->n;
    for (int y = 1; y < n; y++)
        for (int x = 1; x < n; x++) {
            int k = riv_corner(x, y);
            if (p->mill[k] != 1 + who) continue;
            const int c[4] = {(y - 1) * n + x, (y - 1) * n + x - 1, y * n + x - 1, y * n + x};
            for (int i = 0; i < 4; i++)
                if (!p->tile[c[i]]) {
                    int near = 9;               /* a river near it? */
                    for (int r = 0; r < 2; r++)
                        if (p->mouth[r] >= 0) {
                            int d = abs(p->mouth[r] % n - c[i] % n) + abs(p->mouth[r] / n - c[i] / n);
                            near = d < near ? d : near;
                        }
                    sum += (near < 2 ? 0.35 : near < 4 ? 0.2 : 0.05) * (1 + p->bends[k]);
                }
        }
    return sum;
}

static double rv_lead(const riv_pos *p, int me)
{
    if (riv_over(p)) return riv_winner(p) == me ? 100 : -100;
    return p->points[me] - p->points[!me];
}

static void rv_person(int kind, char *m)
{
    const riv_pos *p = riv_now(&RV);
    int mv[RIV_MOVES], b[RIV_MOVES], n = riv_moves(p, mv), best = -1, me = p->side, slip = slips(kind);
    double top = -1e9, was = p->points[me] - p->points[!me];
    for (int i = 0; i < n; i++) {
        riv_pos q = *p;
        riv_make(&q, mv[i]);
        double g = rv_lead(&q, me) - was, v;    /* shown before it is played */
        if (slip) v = 3 * frac() + (pct(60) ? g : 0) - (mv[i] >= RIV_BUILD ? 1 : 0);
        else {
            v = g + rv_room(&q, me) - rv_room(&q, !me) + 0.3 * (q.hand[me] - p->hand[me]) + (kind == CASUAL ? 1 : 0.3) * frac();
            if (kind == CAREFUL) {
                double most = -1e9;
                int k = riv_moves(&q, b);
                for (int j = 0; j < k; j++) {
                    riv_pos z = q;
                    riv_make(&z, b[j]);
                    double w = rv_lead(&z, !me) - rv_lead(&q, !me);
                    if (w > most) most = w;
                }
                if (k) v -= 0.9 * most;
            }
        }
        if (v > top) top = v, best = mv[i];
    }
    riv_write(p, best, m);
}

/* ---- pebble football ------------------------------------------------------------------------------------------------- */
static pb_game PB;
const pb_game *pebblefootball_live(void) { return &PB; }
int pebblefootball_show(const char *m)
{
    int ply = PB.ply, turns = pb_now(&PB)->turns;
    if (pb_script(&PB, m) && PB.ply > ply && pb_now(&PB)->turns == turns + 1) return 1;
    PB.ply = ply;
    return 0;
}
static void pb_reset(int v, uint32_t s)
{
    static const int SIZE[3][2] = {{9, 13}, {11, 17}, {15, 19}};
    pb_new(&PB, SIZE[v][0], SIZE[v][1], s ? s : 1);
}
static int pb_actor(void) { return pb_now(&PB)->side; }
static int pb_res(void) { return pb_now(&PB)->over - 1; }

/* the rows the ball could win for `who`, were it their turn, among runs of `longest` hops; 100: a goal */
static int pb_best(const pb_pos *p, int who, int longest)
{
    static pb_place l[PB_CELLS];
    pb_pos q = *p;
    q.side = (uint8_t)who;
    q.hops = 0;
    int n = pb_reach(&q, l, PB_CELLS), top = 0, by = PB_Y(p->ball);
    for (int i = 0; i < n; i++) {
        if (l[i].hops > longest) continue;
        if (pb_line(p, l[i].pt) == !who) return 100;
        int d = (PB_Y(l[i].pt) - by) * (who ? -1 : 1);
        if (d > top) top = d;
    }
    return top;
}

static int pb_run_to(const pb_pos *p, const pb_place *l, char *m, pb_pos *q)   /* the turn that ends there; 0: it can't */
{
    char c[8];
    int n = 0, side = p->side;
    *q = *p;
    for (int i = 0; i < l->hops && i < 50; i++) {
        if (q->over || q->side != side || !pb_hop(q, l->dir[i])) return 0;
        pb_name(l->dir[i], c);
        m[n++] = c[0];
    }
    if (!q->over && q->side == side) {
        if (!pb_can_stop(q) || !pb_stop(q)) return 0;
        m[n++] = '.';
    }
    m[n] = 0;
    return !(q->over && q->over != 1 + side);
}

static void pb_person(int kind, char *m)
{
    static pb_place l[PB_CELLS];
    pb_pos p = *pb_now(&PB), q;
    char t[BOT_MOVE_CAP];
    int me = p.side, n = pb_reach(&p, l, PB_CELLS), slip = slips(kind), longest = kind == NEW ? 2 : kind == CASUAL ? 4 : 9;
    int fear = pct(kind == NEW ? 25 : kind == CASUAL ? 75 : 97), by = PB_Y(p.ball), up = me ? -1 : 1;
    double top = -1e9;
    for (int i = 0; i < n; i++) {               /* the runs: the dots */
        if (!l[i].hops || (l[i].hops > longest && pb_line(&p, l[i].pt) != !me)) continue;
        if (!pb_run_to(&p, &l[i], t, &q)) continue;
        double v;
        if (q.over) v = l[i].hops <= longest || pct(kind == NEW ? 40 : 80) ? 1000 : -500;
        else {
            v = 1.0 * (PB_Y(q.ball) - by) * up;
            if (slip) v = v * 0.7 + 3 * frac();
            else v += 0.5 * pb_best(&q, me, 3) + frac();
            if (fear && !(kind == NEW)) {
                int b = pb_best(&q, !me, longest);
                v -= b >= 100 ? 200 : kind == CAREFUL ? 0.9 * b : 0;
            } else if (fear && pb_best(&q, !me, 2) >= 100) v -= 200;
        }
        if (v > top) top = v, strcpy(m, t);
    }
    if (top >= 1000) return;
    for (int y = by - 3; y <= by + 3; y++)      /* a pebble near the ball */
        for (int x = PB_X(p.ball) - 3; x <= PB_X(p.ball) + 3; x++) {
            if (x < 0 || y < 0 || x >= p.w || y >= p.h || !pb_can_lay(&p, PB_PT(x, y))) continue;
            q = p;
            pb_lay(&q, PB_PT(x, y));
            double v, ahead = (y - by) * up;
            if (slip) v = (ahead > 0 && ahead < 3 ? 1 : 0) + (abs(x - PB_X(p.ball)) < 2) + 3 * frac();
            else v = 0.5 * pb_best(&q, me, 3) + frac();
            if (fear) {
                int b = pb_best(&q, !me, kind == NEW ? 2 : longest);
                v -= b >= 100 ? 200 : kind == CAREFUL ? 0.9 * b : 0;
            }
            if (v > top) top = v, pb_name(PB_LAID + PB_PT(x, y), m);
        }
    for (int c = 0; top < -1e8 && c < PB_CELLS; c++)
        if (pb_can_lay(&p, c)) pb_name(PB_LAID + c, m), top = 0;
}

/* ---- petri duel ------------------------------------------------------------------------------------------------------- */
static petri_game PD;
const petri_game *petriduel_live(void) { return &PD; }
int petriduel_show(const char *m) { return PD.ply < PETRI_LAST && petri_script(&PD, m); }
static void pd_reset(int v, uint32_t s) { petri_new(&PD, v, (int)(s % PETRI_STARTS)); }
static int pd_actor(void) { return petri_now(&PD)->side; }
static int pd_res(void) { return petri_now(&PD)->won; }

static int pd_after(const petri_pos *p, int c, petri_pos *q)
{
    *q = *p;
    petri_make(q, c, NULL);
    if (q->won >= 0) return q->won == p->side ? 1000 : -1000;
    return petri_count(q, p->side) - petri_count(q, !p->side);
}

static void pd_person(int kind, char *m)
{
    const petri_pos *p = petri_now(&PD);
    int at[PETRI_CELLS], n = 0, best = -1, slip = slips(kind);
    double top = -1e9;
    for (int c = 0; c < PETRI_CELLS; c++)       /* the places beside a cell: nobody looks at the empty glass */
        if (petri_can(p, c) && petri_near(p, c, -1)) at[n++] = c;
    if (!n)
        for (int c = 0; c < PETRI_CELLS; c++)
            if (petri_can(p, c)) at[n++] = c;
    int looks = kind == NEW ? 3 : slip ? 4 : kind == CASUAL ? 9 : 26;   /* taps to see what a cell would bring */
    for (int i = 0; i < looks && i < n; i++) {
        int j = i + rnd(n - i), c = at[j];
        at[j] = at[i];
        petri_pos q, z;
        double v = pd_after(p, c, &q) + frac();
        if (kind == CAREFUL && !slip && q.won < 0) {    /* (the gold bead in red light) and a look at some answers */
            int most = -1000;
            for (int d = 0; d < PETRI_CELLS; d++) {
                if (!petri_can(&q, d) || !petri_near(&q, d, -1)) continue;
                int w = pd_after(&q, d, &z);
                if (w == 1000 || (pct(35) && w > most)) most = w;
            }
            v = 0.5 * v - 0.5 * most;
        } else if (kind == CASUAL && !slip && q.won < 0) {
            for (int d = 0; d < PETRI_CELLS; d++)
                if (petri_can(&q, d) && pd_after(&q, d, &z) == 1000) { v -= 500; break; }
        }
        if (v > top) top = v, best = c;
    }
    petri_name(p, best, m);
}

/* ---- container yard ------------------------------------------------------------------------------------------------- */
static cy_game CY;
const cy_game *containeryard_live(void) { return &CY; }
int containeryard_show(const char *s)
{
    int m = cy_read(&s);
    return m >= 0 && !*s && cy_play(&CY, m);
}
static void cy_reset(int v, uint32_t s) { cy_new(&CY, v, s); }
static int cy_actor(void) { return cy_now(&CY)->side; }
static int cy_res(void) { return cy_result(cy_now(&CY)); }

/* how far an order is: the containers it wants, and those that lie over them */
static int cy_far(const cy_pos *p, int o)
{
    int best = 12;
    if (o == CY_NONE) return 6;
    for (int s = 0; s < CY_SHIPS; s++) {
        int k = cy_run(p, s, o), sum = 0;
        if (k >= CY_ROW) k = 0;
        if (CY_HOLD - p->load[s] < CY_ROW - k) continue;
        for (; k < CY_ROW; k++) {
            int d = 6, want = cy_colour(o, k);
            for (int i = 0; i < CY_STACKS; i++)
                for (int j = p->n[i] - 1; j >= 0; j--)
                    if (p->box[i][j] == want) { d = p->n[i] - j < d ? p->n[i] - j : d; break; }
            sum += d;
        }
        if (sum < best) best = sum;
    }
    return best;
}

static double cy_like(const cy_pos *p, int me, int kind)
{
    int r = cy_result(p), a = cy_far(p, p->order[me][0]), b = cy_far(p, p->order[me][1]), t;
    if (r >= 0) return r == me ? 1000 : -1000;
    if (b < a) t = a, a = b, b = t;
    return 20 * p->won[me] - a - (kind == CAREFUL ? 0.4 : 0.1) * b;
}

static void cy_person(int kind, char *m)
{
    const cy_pos *p = cy_now(&CY);
    int mv[64], nx[64], n = cy_moves(p, mv), me = p->side, best = mv[rnd(n)], slip = slips(kind);
    double top = -1e9;
    if (slip) {                                 /* one move at a time: what fills an order, what goes in a gold frame */
        for (int i = 0; i < n; i++) {
            cy_pos q = *p;
            cy_make(&q, mv[i], NULL);
            double v = 2 * frac() + (cy_loads(mv[i]) ? 0.3 : 0);
            if (q.won[me] > p->won[me]) v += pct(85) ? 50 : 0;
            else if (cy_loads(mv[i]) && pct(60))
                for (int o = 0; o < CY_ORDERS; o++) {
                    int s = cy_to(mv[i]) - CY_SHIP;
                    v += q.load[s] && cy_run(&q, s, p->order[me][o]) > cy_run(p, s, p->order[me][o]);
                }
            if (v > top) top = v, best = mv[i];
        }
        cy_write(best, m);
        return;
    }
    for (int i = 0; i < n; i++) {
        cy_pos q = *p;
        cy_make(&q, mv[i], NULL);
        double v = cy_like(&q, me, kind);
        if (cy_result(&q) < 0 && q.side == me) {
            int k = cy_moves(&q, nx);
            double b = -1e9;
            for (int j = 0; j < k; j++) {
                cy_pos z = q;
                cy_make(&z, nx[j], NULL);
                double w = cy_like(&z, me, kind);
                if (w > b) b = w;
            }
            v = b;
        }
        v += (kind == CASUAL ? 1.5 : 0.4) * frac();
        if (v > top) top = v, best = mv[i];
    }
    cy_write(best, m);
}

/* ---- yote ------------------------------------------------------------------------------------------------------------- */
static yotgame YO;
const yotgame *yote_live(void) { return &YO; }
int yote_show(const char *m)
{
    int ply = YO.ply;
    if (yot_script(&YO, m) && YO.ply == ply + 1) return 1;
    YO.ply = ply;
    return 0;
}
static void yo_reset(int v, uint32_t s) { (void)v, (void)s, yot_new(&YO); }
static int yo_actor(void) { return yot_pos(&YO)->side; }
static int yo_res(void) { return yot_over(yot_pos(&YO)) - 1; }

static void yo_person(int kind, char *m)
{
    const yotpos *p = yot_pos(&YO);
    yotmove l[YOT_MAX_MOVES], best = {0};
    int n = yot_legal(p, l), me = p->side;
    int looks = pct(kind == NEW ? 45 : kind == CASUAL ? 75 : 97), jumps = pct(kind == NEW ? 85 : kind == CASUAL ? 95 : 100);
    double top = -1e9;
    for (int i = 0; i < n; i++) {
        yotpos q = *p;
        yot_make(&q, l[i]);
        double v = frac();
        if (l[i].kind == YOT_JUMP && jumps) v += 100;
        if (l[i].kind == YOT_TAKE) {            /* the second man: one about to jump, one that can be jumped no more */
            if (kind != NEW && looks) v -= 3 * yot_bits(yot_victims(&q, !me));
        } else if (looks) {
            v -= 10 * (kind == CAREFUL ? yot_bits(yot_victims(&q, !me)) : yot_victims(&q, !me) != 0);
            if (kind != NEW) v += (kind == CAREFUL ? 2 : 0.7) * yot_bits(yot_victims(&q, me));   /* a threat of one's own */
        }
        if (v > top) top = v, best = l[i];
    }
    yot_name(best, m);
}

/* ---- bud to bud -------------------------------------------------------------------------------------------------------- */
static bud_game BU;
const bud_game *sprouts_live(void) { return &BU; }
int sprouts_show(const char *m) { return bud_play(&BU, m); }
static void bu_reset(int v, uint32_t s)
{
    (void)s;
    memset(&BU, 0, sizeof BU);
    bud_new(&BU.pos[0], 3 + v);
}
static int bu_actor(void) { return bud_now(&BU)->side; }
static int bu_res(void) { return bud_now(&BU)->over - 1; }

static int bu_wins(const bud_pos *p)            /* whoever moves wins: every way tried (near the end only) */
{
    bud_move m[64];
    int n = bud_moves(p, m, 64);
    for (int i = 0; i < n; i++) {
        bud_pos q = *p;
        bud_make(&q, m[i]);
        if (q.over || !bu_wins(&q)) return 1;
    }
    return 0;
}

static void bu_person(int kind, char *s)
{
    static bud_move m[BUD_LIST], a[BUD_LIST];
    const bud_pos *p = bud_now(&BU);
    int n = bud_moves(p, m, BUD_LIST), safe = 0, sees = pct(kind == NEW ? 60 : 100);
    int looks = pct(kind == NEW ? 0 : kind == CASUAL ? 75 : 100);
    bud_move pick = m[rnd(n)];
    for (int i = 0; i < n && sees; i++) {
        bud_pos q = *p;
        bud_make(&q, m[i]);
        if (q.over) { bud_write(p, m[i], s); return; }
    }
    for (int i = 0; i < n && looks; i++) {      /* never leaves the last stem if it can be helped */
        bud_pos q = *p;
        bud_make(&q, m[i]);
        int na = bud_moves(&q, a, BUD_LIST), lost = 0;
        if (kind == CAREFUL && na <= 7) lost = bu_wins(&q);   /* few stems left: counts them out */
        else
            for (int j = 0; j < na && !lost; j++) {
                bud_pos z = q;
                bud_make(&z, a[j]);
                lost = z.over;
            }
        if (!lost && !rnd(++safe)) pick = m[i];
    }
    bud_write(p, pick, s);
}

/* ---- the matches ---------------------------------------------------------------------------------------------------------- */
static const table T[] = {
    {"cutjoin", CJ_SIZES, 0, NULL, NULL, NULL, NULL, NULL},
    {"fairshares", FS_VARIANTS, FS_USUAL, fs_reset, fs_actor, fs_res, fairshares_show, fs_person},
    {"gravitywells", GW_VARIANTS, 1, gw_reset, gw_actor, gw_res, gravitywells_show, gw_person},
    {"lastplank", LP_VARIANTS, 0, lp_reset, lp_actor, lp_res, lastplank_show, lp_person},
    {"riverbend", RIV_VALLEYS, 0, rv_reset, rv_actor, rv_res, riverbend_show, rv_person},
    {"pebblefootball", 3, 0, pb_reset, pb_actor, pb_res, pebblefootball_show, pb_person},
    {"petriduel", PETRI_DISHES, 1, pd_reset, pd_actor, pd_res, petriduel_show, pd_person},
    {"containeryard", CY_VARIANTS, 1, cy_reset, cy_actor, cy_res, containeryard_show, cy_person},
    {"yote", 1, 0, yo_reset, yo_actor, yo_res, yote_show, yo_person},
    {"sprouts", 4, 1, bu_reset, bu_actor, bu_res, sprouts_show, bu_person},
};
#define NT ((int)(sizeof T / sizeof T[0]))

typedef struct { int done, score, moves, thinks; double ms, worst; uint64_t start; } outcome;   /* score: 2 a won, 1 drawn */

static outcome one(const table *t, const bot *b, int variant, int a, int c, int k, int show)
{
    outcome o = {0};
    int kind[2] = {k & 1 ? c : a, k & 1 ? a : c}, w;
    char m[BOT_MOVE_CAP], note[4096] = "";
    ai_seed(&R, ai_mix(77001, (uint64_t)k));   /* k: -s moves it on, other games */
    if (!t->reset) {
        w = cj_match(variant, 9000u + (uint32_t)k / 2, kind, &o.moves, note, sizeof note);
        if (w < 0) return o;
        if (show) printf("%s\n", note);
        o.start = ai_mix(o.moves, (uint64_t)CJ.log[0].move * 64 + CJ.log[1].move);
    } else {
        t->reset(variant, 9000u + (uint32_t)k / 2);
        while ((w = t->result()) < 0) {
            int s = t->actor();
            m[0] = 0;
            if (kind[s] >= AI_LEVELS) t->person(kind[s], m);
            else {
                ai_set_seed(ai_mix(4242 + (uint64_t)k, (uint64_t)o.moves));
                double t0 = ai_now_ms();
                if (!b->think(s, kind[s], m, sizeof m)) return o;
                t0 = ai_now_ms() - t0;
                o.ms += t0, o.thinks++;
                if (t0 > o.worst) o.worst = t0;
            }
            if (show) printf("%s%s ", kind[s] < AI_LEVELS ? "*" : "", m);
            if (!t->play(m)) { printf("refused: %s \"%s\"\n", WHO[kind[s]], m); return o; }
            if (o.moves++ < 6)
                for (const char *q = m; *q; q++) o.start = ai_mix(o.start, (uint64_t)*q);
            if (o.moves > 2000) return o;
        }
        if (show) printf("\n");
    }
    o.score = w == 2 ? 1 : kind[w] == a ? 2 * (a != c || w == 0) : 0;
    o.done = 1;
    return o;
}

int main(int argc, char **argv)
{
    static const int P[][2] = {{NEW, AI_EASY}, {CASUAL, AI_EASY}, {CASUAL, AI_MEDIUM}, {CASUAL, AI_HARD}, {CAREFUL, AI_MEDIUM},
                               {CAREFUL, AI_HARD}, {AI_MEDIUM, AI_EASY}, {AI_HARD, AI_MEDIUM}};
    int games = 200, jobs = 2, variant = -1, only = -1, show = -1, from = 0;
    const table *t = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-n") && i + 1 < argc) games = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-j") && i + 1 < argc) jobs = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-v") && i + 1 < argc) variant = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-p") && i + 1 < argc) only = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-s") && i + 1 < argc) from = 5000 * atoi(argv[++i]);
        else if (!strcmp(argv[i], "--show") && i + 1 < argc) show = atoi(argv[++i]);
        else
            for (int j = 0; j < NT; j++)
                if (!strcmp(argv[i], T[j].id)) t = &T[j];
    }
    const bot *b = t ? bot_find(t->id) : NULL;
    if (!b || games < 1 || jobs < 1) { printf("people_b <id> [-v variant] [-n games] [-j jobs] [-p pairing] [-s seeds] [--show k]\n"); return 2; }
    if (variant < 0 || variant >= t->variants) variant = t->first;
    if (show >= 0) {
        const int *p = P[only < 0 ? 0 : only];
        outcome o = one(t, b, variant, p[0], p[1], show, 1);
        printf("%s %s %s\n", WHO[p[0]], o.score == 2 ? "beats" : o.score ? "draws with" : "loses to", WHO[p[1]]);
        return 0;
    }
    int bad = 0;
    printf("%s, variant %d\n", t->id, variant);
    for (int i = 0; i < (int)(sizeof P / sizeof P[0]); i++) {
        if (only >= 0 && i != only) continue;
        outcome *r = mmap(NULL, sizeof *r * (size_t)games, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
        if (r == MAP_FAILED) return 1;
        fflush(stdout);
        for (int w = 0; w < jobs; w++)
            if (!fork()) {
                for (int k = w; k < games; k += jobs) r[k] = one(t, b, variant, P[i][0], P[i][1], 2 * from + k, 0);
                fflush(stdout);
                _exit(0);
            }
        while (wait(NULL) > 0) {}
        int n = 0, score = 0, moves = 0, shortest = 1 << 30, thinks = 0, same = 0;
        double ms = 0, worst = 0;
        for (int k = 0; k < games; k++) {
            if (!r[k].done) { bad++; continue; }
            n++, score += r[k].score, moves += r[k].moves, thinks += r[k].thinks, ms += r[k].ms;
            if (r[k].moves < shortest) shortest = r[k].moves;
            if (r[k].worst > worst) worst = r[k].worst;
            for (int j = 0; j < k; j++) if (r[j].done && r[j].start == r[k].start) { same++; break; }
        }
        double p = n ? score / 2.0 / n : 0;
        printf("  %-8s v %-6s %4.0f%% (+-%.0f, %d games)  %5.1f moves (shortest %d)  bot %.1f ms, worst %.0f  begun as before %d%%\n",
               WHO[P[i][0]], WHO[P[i][1]], 100 * p, n ? 196 * sqrt(p * (1 - p) / n) : 0, n, n ? (double)moves / n : 0, shortest,
               thinks ? ms / thinks : 0, worst, n ? 100 * same / n : 0);
        fflush(stdout);
        munmap(r, sizeof *r * (size_t)games);
    }
    if (bad) printf("FAIL: %d games broken off\n", bad);
    return bad != 0;
}
