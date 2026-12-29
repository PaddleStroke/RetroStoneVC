/*
 * Pencil Football's bot (bots.h), every pitch. It thinks in whole turns, not in lines: a turn is a run of bounces and
 * the line that ends it, and there may be thousands from one position.
 *   - The turns: every run is followed (the shortest first, the same lines drawn in another order once only, up to a
 *     cap), its ends kept: the positions handed to the other player. Runs into one's own goal or a dead end are left
 *     out; no end at all: the position is lost.
 *   - A goal at once is seen exactly, however long the run: a path from the ball to the goal over free lines and
 *     points that all bounce (a breadth-first search, psb_shot()).
 *   - The evaluation: how many turns each goal is away (the new points on the way there, a 0-1 breadth-first search
 *     over the free lines), and a little for the ball's place.
 *   - The search: alpha-beta over the turns, deeper and deeper, the most promising ends only (more when they all
 *     lose), a table of the positions met.
 * Hard looks three turns ahead, its own runs of five lines at most, with some noise, and one time in three misses a
 * shot of the other's of more than five lines; its own shots it always sees: a careful person has a chance. Medium
 * looks at its turn and the reply, among runs of four lines, with more noise; its own shots of more than three lines
 * escape it, half of the other's of more than two (a match for a person who thinks three lines ahead). Easy looks at
 * its own turn only, runs of three lines at most, and misses shots of more than one or two lines the same way.
 * Runs on the worker thread: it copies the position at entry and touches nothing else (bots.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * Its moves are whole turns in the game's notation ("897"), played by papersoccer_show().
 */
#include <stdlib.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/papersoccer.h"

#define WIN 100000                              /* a goal, less the turns it takes */
#define LOST(v) ((v) < -WIN / 2)
#define PLIES 10                                /* the deepest search, turns */
#define ENDS 400                                /* the ends kept in a position, at most (the root: ROOT_ENDS) */
#define ROOT_ENDS 3000
#define SEEN_BITS 13                            /* the runs already followed in a position */
#define TT_BITS 16
#define RUN_MAX (BOT_MOVE_CAP - 2)              /* the lines of one move; a longer run goes on in the next think */

/* ---- the distances ----------------------------------------------------------------------------------------------- */
int psb_shot(const psc_pos *p, uint8_t *dir, int max)
{
    int16_t queue[PS_POINTS], from[PS_POINTS];
    uint8_t by[PS_POINTS];
    int n = 0, target = !p->side;
    if (p->over) return 0;
    memset(from, -1, sizeof from);
    from[p->ball] = p->ball;
    queue[n++] = p->ball;
    for (int i = 0; i < n; i++)
        for (int d = 0; d < 8; d++) {
            if (p->used[queue[i]] >> d & 1) continue;
            int q = psc_to(queue[i], d), g = psc_goal(p, q);
            if (from[q] >= 0 || g == p->side || !p->used[q]) continue;
            from[q] = queue[i];
            by[q] = (uint8_t)d;
            if (g != target) { queue[n++] = (int16_t)q; continue; }
            int k = 0;
            for (int a = q; a != p->ball; a = from[a]) k++;
            if (k > max) return 0;
            for (int a = q, j = k; a != p->ball; a = from[a]) dir[--j] = by[a];
            return k;
        }
    return 0;
}

/* the new points on the shortest way from the ball to each goal (its lines undrawn): the turns it is away; 30: shut */
static void ways(const psc_pos *p, int away[2])
{
    int16_t ring[2][PS_POINTS];
    uint8_t seen[PS_POINTS] = {0};
    int n = 1, cur = 0;
    away[0] = away[1] = 30;
    ring[0][0] = p->ball;
    seen[p->ball] = 1;
    for (int dist = 0; n && dist < 30; dist++, cur ^= 1) {
        int m = 0;
        for (int i = 0; i < n; i++) {           /* the ring grows by the points that bounce: the same distance */
            int a = ring[cur][i];
            for (unsigned f = (uint8_t)~p->used[a]; f; f &= f - 1) {
                int q = psc_to(a, __builtin_ctz(f));
                if (seen[q]) continue;
                int g = psc_goal(p, q);
                if (g >= 0) {
                    if (away[g] > dist) away[g] = dist;
                    if (away[!g] < 30) return;
                } else if (p->used[q]) {
                    seen[q] = 1;
                    ring[cur][n++] = (int16_t)q;
                } else if (m < PS_POINTS) {
                    seen[q] = 2;
                    ring[!cur][m++] = (int16_t)q;
                }
            }
        }
        n = m;
    }
}

/* the side to move's view of a position, a turn 100 */
static int value(const psc_pos *p)
{
    int away[2], me = p->side;
    ways(p, away);
    if (!away[!me]) return WIN;                 /* a run into the goal, now */
    int y = 2 * PS_Y(p->ball) - p->h;           /* towards player 1's goal */
    return 100 * (away[me] - away[!me]) + 6 * (me ? -y : y);
}

/* ---- the turns of a position ------------------------------------------------------------------------------------- */
typedef struct {
    psc_pos p;
    uint64_t lines;                             /* the lines drawn, hashed */
    int32_t from;                               /* the step before it (-1: the position itself) */
    int32_t v;                                  /* an end's worth for who played it */
    uint8_t dir, end;
} step;

typedef struct {
    step *s;                                    /* the steps followed; the ends among them in end[] */
    int32_t *end;
    int n, ends, cap;
} turns;

typedef struct { uint64_t key; int32_t v; int8_t depth; uint8_t kind; } entry;
enum { EXACT = 1, LOWER, UPPER };

typedef struct {
    uint64_t z[PS_POINTS][4];                   /* a line's number: its point, its direction (the four upwards) */
    uint64_t *seen;
    entry *tt;
    turns t[PLIES + 1];
    long nodes, max_nodes, calls;
    double until;
    int stop, wide;
} think_t;

static uint64_t key_of(const psc_pos *p, uint64_t lines) { return ai_mix(lines, (uint64_t)p->ball * 2 + p->side + 1); }

static uint64_t line_key(const think_t *T, int pt, int d)
{
    if (d >= 4) { pt = psc_to(pt, d); d -= 4; }
    return T->z[pt][d];
}

static int polled(think_t *T)
{
    if (T->nodes >= T->max_nodes || (++T->calls % 8 == 0 && (ai_cancelled() || ai_now_ms() > T->until))) T->stop = 1;
    return T->stop;
}

/* every turn from p (runs of at most `run` lines, at most `steps` steps followed): its ends, each valued */
static void follow(think_t *T, turns *t, const psc_pos *p, uint64_t lines, int steps, int run)
{
    uint32_t mask = (1u << SEEN_BITS) - 1;
    int filled = 0, last = 0, len = 1;          /* the runs in the order of their length: `last` ends this length */
    memset(T->seen, 0, sizeof(uint64_t) << SEEN_BITS);
    if (steps > t->cap) steps = t->cap;
    t->s[0] = (step){.p = *p, .lines = lines, .from = -1};
    t->n = 1;
    t->ends = 0;
    for (int i = 0; i < t->n; i++) {
        if (i > last) { last = t->n - 1; len++; }
        if (len > run) break;
        if (t->s[i].end) continue;
        for (unsigned f = (uint8_t)~t->s[i].p.used[t->s[i].p.ball]; f; f &= f - 1) {
            int d = __builtin_ctz(f), what = psc_what(&t->s[i].p, d);
            if (what >= PS_WINS) continue;      /* a goal now is psb_shot()'s; an own goal, a dead end: never */
            if (t->n >= steps || filled > (int)mask / 2) return;
            step *s = &t->s[t->n];
            *s = t->s[i];
            s->lines ^= line_key(T, s->p.ball, d);
            psc_make(&s->p, d);
            uint64_t k = key_of(&s->p, s->lines) | 1;
            uint32_t h = (uint32_t)(k >> 20) & mask;
            while (T->seen[h] && T->seen[h] != k) h = (h + 1) & mask;
            if (T->seen[h]) continue;
            T->seen[h] = k;
            filled++;
            s->from = i;
            s->dir = (uint8_t)d;
            s->end = what == PS_NEXT;
            if (s->end) {
                s->v = -value(&s->p);
                T->nodes++;
                t->end[t->ends++] = t->n;
            }
            t->n++;
        }
    }
}

static void sort_ends(turns *t)                 /* the best first (a shell sort: no order between equals needed) */
{
    static const int GAP[] = {301, 132, 57, 23, 10, 4, 1};
    for (int g = 0; g < 7; g++)
        for (int i = GAP[g]; i < t->ends; i++) {
            int32_t e = t->end[i], v = t->s[e].v;
            int j = i;
            for (; j >= GAP[g] && t->s[t->end[j - GAP[g]]].v < v; j -= GAP[g]) t->end[j] = t->end[j - GAP[g]];
            t->end[j] = e;
        }
}

/* ---- the search -------------------------------------------------------------------------------------------------- */
/* the side to move's value `depth` turns deep (it has no goal at once: value() saw to it) */
static int search(think_t *T, const psc_pos *p, uint64_t lines, int depth, int ply, int alpha, int beta)
{
    if (polled(T)) return 0;
    uint64_t key = key_of(p, lines);
    entry *e = &T->tt[key & ((1u << TT_BITS) - 1)];
    if (e->key == key && e->depth >= depth &&
        (e->kind == EXACT || (e->kind == LOWER && e->v >= beta) || (e->kind == UPPER && e->v <= alpha))) return e->v;
    turns *t = &T->t[ply];
    follow(T, t, p, lines, ENDS, 40);
    int best = -WIN + ply, a0 = alpha;
    if (depth > 1) sort_ends(t);
    for (int i = 0; i < t->ends; i++) {
        const step *s = &t->s[t->end[i]];
        int v = s->v;
        if (v <= -WIN) v = -WIN + ply + 1;      /* the other shoots at once */
        else if (depth > 1) {
            if (i >= T->wide && !LOST(best)) break;
            v = -search(T, &s->p, s->lines, depth - 1, ply + 1, -beta, -alpha);
            if (T->stop) return 0;
        }
        if (v > best) best = v;
        if (best > alpha) alpha = best;
        if (alpha >= beta) break;
    }
    *e = (entry){key, best, (int8_t)depth, (uint8_t)(best >= beta ? LOWER : best > a0 ? EXACT : UPPER)};
    return best;
}

static int turns_new(turns *t, int cap)
{
    t->cap = cap;
    t->s = malloc((size_t)cap * sizeof *t->s);
    t->end = malloc((size_t)cap * sizeof *t->end);
    return t->s && t->end;
}

/* the turn to play: its lines in dir, their number (0: cancelled, or no memory) */
static int choose(const psc_pos *p, int level, uint64_t seed, uint8_t *dir)
{
    level = level <= AI_EASY ? AI_EASY : level >= AI_HARD ? AI_HARD : AI_MEDIUM;
    int n = psb_shot(p, dir, RUN_MAX), ok = 1;
    if (n && (level == AI_HARD || n <= (level == AI_EASY ? 2 : 3))) return n;
    think_t *T = calloc(1, sizeof *T);
    if (!T) return 0;
    ai_rng rng;
    ai_seed(&rng, ai_mix(seed, ai_mix((uint64_t)p->ball, (uint64_t)p->used[p->ball])));
    ai_rng zr;
    ai_seed(&zr, 20261223);
    for (int i = 0; i < PS_POINTS; i++)
        for (int d = 0; d < 4; d++) T->z[i][d] = (uint64_t)ai_rand(&zr) << 32 | ai_rand(&zr);
    int depth = level == AI_EASY ? 1 : level == AI_MEDIUM ? 2 : 3;
    ok &= (T->seen = malloc(sizeof(uint64_t) << SEEN_BITS)) != NULL;
    ok &= (T->tt = calloc((size_t)1 << TT_BITS, sizeof *T->tt)) != NULL;
    for (int i = 0; i < depth; i++) ok &= turns_new(&T->t[i], i ? ENDS : ROOT_ENDS);
    n = 0;
    if (ok) {
        T->max_nodes = 30000;
        T->until = ai_now_ms() + 0.8 * ai_level_budget(level).ms;   /* a slow or busy machine */
        T->wide = 12;
        turns *t = &T->t[0];
        follow(T, t, p, 0, level == AI_EASY ? 40 : level == AI_MEDIUM ? 150 : ROOT_ENDS,
               level == AI_EASY ? 3 : level == AI_MEDIUM ? 4 : 5);
        int noise = level == AI_HARD ? 400 : level == AI_MEDIUM ? 380 : 130, best = -1;
        for (int i = 0; i < t->ends; i++) {     /* the noise: the levels' mistakes; hard: no two games alike */
            step *s = &t->s[t->end[i]];
            uint8_t shot[PS_POINTS];            /* the other's shot, too long for the level: half of them escape it */
            if (LOST(s->v) && ai_rand_n(&rng, level == AI_HARD ? 3 : 2) == 1 &&
                psb_shot(&s->p, shot, PS_POINTS) > (level == AI_EASY ? 1 : level == AI_MEDIUM ? 2 : 5)) s->v = -200;
            if (!LOST(s->v)) s->v += ai_rand_n(&rng, noise + 1) - noise / 2;
        }
        sort_ends(t);
        if (t->ends) best = t->end[0];
        for (int dp = 2; dp <= depth && t->ends > 1 && !LOST(t->s[best].v) && !T->stop; dp++) {
            int alpha = -WIN, first = -1, wide = level == AI_HARD ? 60 : 30;
            for (int i = 0; i < t->ends; i++) {
                step *s = &t->s[t->end[i]];
                if (LOST(s->v) || (i >= wide && !LOST(alpha))) break;   /* sorted: the lost ones are last */
                int v = -search(T, &s->p, s->lines, dp - 1, 1, -WIN, level == AI_MEDIUM ? WIN : -alpha);
                if (T->stop) break;
                if (level == AI_MEDIUM && !LOST(v)) v += ai_rand_n(&rng, noise + 1) - noise / 2;
                s->v = v;
                if (v > alpha || first < 0) { alpha = v > alpha ? v : alpha; first = t->end[i]; }
            }
            if (first >= 0) best = first;       /* a depth cut short: its best so far (the last one's best was first) */
            if (alpha > WIN / 2) break;
            for (int i = wide; i < t->ends; i++)
                if (!LOST(t->s[t->end[i]].v)) t->s[t->end[i]].v = -WIN / 4;   /* never searched: after the others */
            if (first >= 0) t->s[first].v++;    /* equals: it stays first */
            sort_ends(t);
        }
        if (best >= 0) {
            uint8_t back[ROOT_ENDS];
            for (int i = best; t->s[i].from >= 0 && n < ROOT_ENDS; i = t->s[i].from) back[n++] = t->s[i].dir;
            for (int i = 0; i < n && i < RUN_MAX; i++) dir[i] = back[n - 1 - i];
            if (n > RUN_MAX) n = RUN_MAX;
        }
    }
    for (int i = 0; i < depth; i++) { free(T->t[i].s); free(T->t[i].end); }
    free(T->tt);
    free(T->seen);
    free(T);
    if (!n && !ai_cancelled())                  /* every run is lost: a line that bounces, else any */
        for (int pass = 0; pass < 2 && !n; pass++)
            for (int d = 0; d < 8 && !n; d++)
                if (psc_can(p, d) && (pass || psc_what(p, d) != PS_LOSES)) { dir[0] = (uint8_t)d; n = 1; }
    return n;
}

static int think(int seat, int level, char *move, int cap)
{
    psc_pos p = *psc_now(papersoccer_live());     /* the copy, at entry (the position only): nothing else is read */
    uint8_t dir[BOT_MOVE_CAP];
    if (p.side != seat || p.over || cap < BOT_MOVE_CAP) return 0;
    int n = choose(&p, level, ai_session_seed(), dir);
    if (!n || ai_cancelled()) return 0;
    for (int i = 0; i < n; i++) move[i] = psc_digit(dir[i]);
    move[n] = 0;
    return 1;
}

static const bot papersoccer_bot = {.think = think, .play = papersoccer_show};
REGISTER_BOT(papersoccer, &papersoccer_bot)
