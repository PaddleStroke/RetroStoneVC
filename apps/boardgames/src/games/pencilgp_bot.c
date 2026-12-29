/*
 * Pencil Grand Prix's bot (bots.h), every circuit, two to four cars. The solver that rates the circuits (pencilgp_
 * rules.c) already knows the turns to the finish from every point at every speed, so driving alone needs no search:
 * the levels are ways of driving less well, as people do.
 *   - Hard follows the perfect line, looks a round ahead at the cars round it (a point the others will take, a point
 *     that is in their way), and is late by a turn now and then.
 *   - Medium lifts its foot too early or takes a bend wide rather often, and once in a while keeps its foot down with
 *     no eye for the next bend: into the grass, sometimes.
 *   - Easy does both much more.
 * Runs on the worker thread: it copies the position at entry; the circuit it reads never changes in a game. No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * Its moves are turns in the game's notation: one digit.
 */
#include "ai.h"
#include "bots.h"
#include "games/pencilgp.h"

#define TURN 16                                 /* a turn, in the solver's units */
#define LOST 20000

/* out of 1000 turns: foot down (whatever comes next), a careless point; and how careless, in the solver's units. Hard's
 * are a whole TURN: less costs it nothing, and between two cars that are never late the first one's lead decides (its
 * point is never taken: it won 59 to 62 races of 100 so, 52 to 56 with these) */
static const struct { int floor, loose, by; } LEVEL[AI_LEVELS] = {{60, 360, 28}, {8, 120, 18}, {0, 30, 16}};

/* how far the car to play is from the finish once it has taken point i, in the solver's units (0..15: finished) */
static int after(const pgp_track *t, const pgp_pos *p, int i)
{
    const pgp_car *c = &p->car[p->side];
    int vx = c->vx + PG_DX(i), vy = c->vy + PG_DY(i), past = 0, k = pgp_dot(t, p, i);
    if (k == PG_FINISH) {
        pgp_stroke(t, c->x, c->y, vx, vy, &past, 0, 0);
        return 15 - past;
    }
    if (k == PG_FREE) {
        int b = pgp_best(t, c->x + vx, c->y + vy, vx, vy);
        if (b != PG_NEVER) return b;
    }
    /* into the grass, now or soon: from rest, where the car would come back */
    pgp_pos q = *p;
    if (!pgp_can(t, p, i)) return LOST;
    int me = p->side;
    pgp_make(t, &q, i);
    c = &q.car[me];
    return 6 * TURN + pgp_best(t, c->x, c->y, 0, 0);
}

/* the best point for the car to play, as if alone from there on; *v its worth */
static int straight_on(const pgp_track *t, const pgp_pos *p, int *v)
{
    int best = -1, bv = LOST + 1;
    for (int i = 0; i < 9; i++) {
        if (!pgp_can(t, p, i)) continue;
        int w = after(t, p, i);
        if (w < bv) { bv = w; best = i; }
    }
    *v = bv;
    return best;
}

/* point i a round later: the others drive on as well as they can round it; what it costs them counts a little */
static int round_later(const pgp_track *t, const pgp_pos *p, int i)
{
    pgp_pos q = *p;
    int me = p->side, v = after(t, p, i), hurt = 0;
    pgp_make(t, &q, i);
    if (q.car[me].past) return v;
    for (int k = 0; k < PG_CARS && !q.over && q.side != me; k++) {
        const pgp_car *c = &q.car[q.side];
        int w, alone = pgp_best(t, c->x, c->y, c->vx, c->vy), j = straight_on(t, &q, &w);
        if (j < 0) break;
        if (alone != PG_NEVER && w + TURN > alone) hurt += w + TURN - alone;
        pgp_make(t, &q, j);
    }
    if (q.over) return q.over >> me & 1 ? v : v + LOST / 2;
    if (q.side == me) {
        int w;
        if (straight_on(t, &q, &w) >= 0 && w + TURN > v) v = w + TURN;
    }
    return 4 * v - (hurt > 2 * TURN ? 2 * TURN : hurt);
}

static int choose(const pgp_track *t, const pgp_pos *p, int level, uint64_t seed)
{
    ai_rng rng;
    int v[9], best = -1, n = 0, pick[9];
    level = level <= AI_EASY ? AI_EASY : level >= AI_HARD ? AI_HARD : AI_MEDIUM;
    ai_seed(&rng, ai_mix(seed, ai_mix((uint64_t)p->round * 8 + p->side, (uint64_t)PG_PT(p->car[p->side].x,
                                                                                          p->car[p->side].y))));
    int luck = ai_rand_n(&rng, 1000);
    for (int i = 0; i < 9; i++) {
        v[i] = pgp_can(t, p, i) ? after(t, p, i) : LOST;
        if (v[i] < LOST && (best < 0 || v[i] < v[best])) best = i;
    }
    if (best < 0 || v[best] < TURN || pgp_must_crash(t, p)) return best;   /* nothing to choose, or over the line */
    if (luck < LEVEL[level].floor) {            /* foot down: the farthest along the road next turn */
        const pgp_car *c = &p->car[p->side];
        int far = -1, fi = best;
        for (int i = 0; i < 9; i++) {
            if (pgp_dot(t, p, i) != PG_FREE) continue;
            int vx = c->vx + PG_DX(i), vy = c->vy + PG_DY(i), x = c->x + vx, y = c->y + vy;
            int s = t->prog[PG_PT(x, y)] * 2 + 9 * (vx * vx + vy * vy);
            if (s > far) { far = s; fi = i; }
        }
        return fi;
    }
    if (luck < LEVEL[level].floor + LEVEL[level].loose) {
        for (int i = 0; i < 9; i++)
            if (v[i] < LOST && v[i] > v[best] && v[i] <= v[best] + LEVEL[level].by) pick[n++] = i;
        if (n) return pick[ai_rand_n(&rng, n)];
    }
    if (level == AI_HARD && p->n > 1) {
        int bv = 8 * LOST, w;
        for (int i = 0; i < 9; i++)
            if (v[i] < v[best] + TURN && (w = round_later(t, p, i)) < bv) { bv = w; best = i; }
    }
    return best;
}

static int think(int seat, int level, char *move, int cap)
{
    const pgp_game *g = pencilgp_live();
    pgp_pos p = *pgp_now(g);                      /* the copy, at entry: of the rest only the circuit is read */
    if (p.side != seat || p.over || cap < 2) return 0;
    int i = choose(&g->t, &p, level, ai_session_seed());
    if (i < 0 || ai_cancelled()) return 0;
    move[0] = (char)('1' + i);
    move[1] = 0;
    return 1;
}

static const bot pencilgp_bot = {.think = think, .play = pencilgp_show};
REGISTER_BOT(pencilgp, &pencilgp_bot)
