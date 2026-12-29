/*
 * Pebble Football's bot (bots.h), every beach. It thinks in whole turns: a pebble laid, or a run of hops and where it
 * stops.
 *   - The runs: every one is followed, the same pebbles taken in another order once only, up to a cap. A run onto the
 *     other's line is seen whatever its length; runs that end in one's own goal are left out.
 *   - The pebbles: only where they matter, on the first free point behind each line of pebbles that leaves a place the
 *     ball can come to (longer lines, new ones, a landing point taken), and near the ball.
 *   - The evaluation: the row the ball lies on, how far a run could bring it now towards each line (both players use the
 *     same pebbles: the one to move is worth more), and the pebbles that lie ahead, each way.
 *   - The search: alpha-beta over the turns, deeper and deeper, the most promising ones only. A turn that lets the
 *     other shoot at once is lost, so an attack leaves few answers: those are followed further than the depth.
 * Hard looks at its turn and the reply, and further where there are few answers, with a little noise (as deep as its
 * budget goes, a careful person never won: tests/people_b.c). Medium looks at its turn and the reply, with some noise, among runs of
 * three hops; Easy at its own turn only, runs of two hops, with a lot of noise. Both miss some longer shots.
 * Runs on the worker thread: it copies the position at entry and touches nothing else (bots.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * Its moves are whole turns in the game's notation ("e8", "89."), played by pebblefootball_show().
 */
#include <stdlib.h>
#include <string.h>

#include "ai.h"
#include "bots.h"
#include "games/pebblefootball.h"

#define WIN 100000                              /* a goal, less the turns it takes */
#define LOST(v) ((v) < -WIN / 2)
#define PLIES 14                                /* the deepest line, turns */
#define RUNS 160                                /* the steps of runs followed in a position (the root: ROOT_RUNS) */
#define ROOT_RUNS 3000
#define TURNS (PB_CELLS + ROOT_RUNS)
#define LOOK 120                                /* the hops the evaluation follows */
#define TT_BITS 16
#define LEFT_KEY 16                             /* full time so near: the turns left are part of the position */

/* the evaluation's weights: a row of the ball's place; a row a run could win now, for the player to move and for the
 * other; the pebbles ahead; the other could shoot next turn */
typedef struct { int row, mine, theirs, ahead, shot; } weights;
static const weights WEIGHTS = {40, 38, 24, 3, 60};

typedef struct {
    uint8_t at[PB_CELLS], side, w, h;
    int16_t ball, left;                         /* left: the turns before full time */
    uint64_t key;                               /* the pebbles laid, hashed */
} spot;

typedef struct { spot p; int16_t from; uint8_t dir, hops; } step;
typedef struct { int32_t v; int16_t pt, run; } turn;   /* a pebble on pt, or (pt 0) the run to step `run` */
typedef struct { uint64_t key; int32_t v; int8_t depth; uint8_t kind; } entry;
enum { EXACT = 1, LOWER, UPPER };

typedef struct {
    uint64_t z[PB_CELLS];
    const weights *w;
    entry *tt;
    step *run[PLIES + 1];
    turn *list[PLIES + 1];
    long nodes, max_nodes, calls;
    double until;
    int stop, wide;
} think_t;

/* ---- the evaluation ---------------------------------------------------------------------------------------------- */
typedef struct {
    spot *p;
    const uint64_t *z;
    uint64_t seen[256];
    int steps, up, down;                        /* the highest and the lowest row reached */
} looker;

/* every run from pt, in place (the pebbles put back); the rows it comes to */
static void look(looker *k, int pt, uint64_t key, int hops)
{
    spot *p = k->p;
    for (int d = 0; d < 8; d++) {
        int c = pt + PB_STEP[d], n = 0;
        if (p->at[c] != PB_PEBBLE) continue;
        uint64_t q = key;
        for (; p->at[c] == PB_PEBBLE; c += PB_STEP[d], n++) q ^= k->z[c];
        if (p->at[c] == PB_SIDE) continue;
        int y = PB_Y(c);
        if (y > k->up) k->up = y;
        if (y < k->down) k->down = y;
        if (p->at[c] == PB_PAST || k->steps >= LOOK || hops >= PB_RUN) continue;
        uint64_t id = ai_mix(q, (uint64_t)c) | 1;
        int i = (int)(id >> 40 & 255);
        while (k->seen[i] && k->seen[i] != id) i = (i + 1) & 255;
        if (k->seen[i]) continue;
        k->seen[i] = id;
        k->steps++;
        for (int b = pt + PB_STEP[d], j = 0; j < n; j++, b += PB_STEP[d]) p->at[b] = PB_FREE;
        look(k, c, q, hops + 1);
        for (int b = pt + PB_STEP[d], j = 0; j < n; j++, b += PB_STEP[d]) p->at[b] = PB_PEBBLE;
    }
}

/* the pebbles ahead of the ball each way: the nearer to it and the straighter ahead the better; one an even number of
 * points away both ways is seldom hopped over (single hops go two by two) */
static int ahead(const spot *p)
{
    int sum = 0, bx = PB_X(p->ball), by = PB_Y(p->ball);
    for (int y = 0; y < p->h; y++) {
        int dy = y - by, a = abs(dy);
        if (!dy || a > 9) continue;
        for (int dx = -a - 1; dx <= a + 1; dx++) {
            int x = bx + dx;
            if (x < 0 || x >= p->w || p->at[PB_PT(x, y)] != PB_PEBBLE) continue;
            int v = 120 / (4 + a + abs(dx)) * (dx & 1 || dy & 1 ? 2 : 1);
            sum += dy > 0 ? v : -v;
        }
    }
    return sum;
}

/* the side to move's view of a position */
static int value(think_t *T, spot *p)
{
    int row = 2 * PB_Y(p->ball) - (p->h - 1), s = p->side ? -1 : 1;
    T->nodes++;
    if (p->left <= 0) return row * s > 0 ? WIN : row ? -WIN : 0;
    int by = PB_Y(p->ball);
    looker k = {.p = p, .z = T->z, .up = by, .down = by};
    look(&k, p->ball, p->key, 0);
    int mine = p->side ? by - k.down : k.up - by, theirs = p->side ? k.up - by : by - k.down;
    if (p->side ? k.down <= 0 : k.up >= p->h - 1) return WIN;
    const weights *w = T->w;
    int v = w->row * row * s / 2 + w->mine * mine - w->theirs * theirs + w->ahead * ahead(p) * s / 10;
    if (p->side ? k.up >= p->h - 1 : k.down <= 0) v -= w->shot;
    if (p->left < LEFT_KEY) v += row * s * (LEFT_KEY - p->left) * 4;
    return v;
}

/* ---- the turns of a position ------------------------------------------------------------------------------------- */
static int polled(think_t *T)
{
    if (T->nodes >= T->max_nodes || (++T->calls % 8 == 0 && (ai_cancelled() || ai_now_ms() > T->until))) T->stop = 1;
    return T->stop;
}

static void pass_on(spot *p)
{
    p->side ^= 1;
    p->left--;
}

/* the runs from p: each step a place where the ball may stop (its position in s[], the turn passed on not yet); a
 * goal: its step in *goal (else -1) */
static int follow(think_t *T, step *s, const spot *p, int cap, int longest, int *goal)
{
    uint64_t seen[1024];
    int n = 1, filled = 0;
    memset(seen, 0, sizeof seen);
    s[0] = (step){.p = *p, .from = -1};
    *goal = -1;
    for (int i = 0; i < n; i++) {
        if (s[i].hops >= longest) break;
        for (int d = 0; d < 8 && n < cap; d++) {
            int from = s[i].p.ball, c = from + PB_STEP[d];
            if (s[i].p.at[c] != PB_PEBBLE) continue;
            while (s[i].p.at[c] == PB_PEBBLE) c += PB_STEP[d];
            if (s[i].p.at[c] == PB_SIDE) continue;
            int y = PB_Y(c), mine = p->side ? y >= p->h : y < 0;
            if (mine) continue;                 /* past one's own line: never */
            step *t = &s[n];
            *t = s[i];
            for (int b = from + PB_STEP[d]; b != c; b += PB_STEP[d]) {
                t->p.at[b] = PB_FREE;
                t->p.key ^= T->z[b];
            }
            t->p.ball = (int16_t)c;
            t->from = (int16_t)i;
            t->dir = (uint8_t)d;
            t->hops = (uint8_t)(s[i].hops + 1);
            if (p->side ? y <= 0 : y >= p->h - 1) { *goal = n; return n + 1; }
            uint64_t id = ai_mix(t->p.key, (uint64_t)c) | 1;
            int h = (int)(id >> 32 & 1023);
            while (seen[h] && seen[h] != id) h = (h + 1) & 1023;
            if (seen[h]) continue;
            if (filled < 900) { seen[h] = id; filled++; }
            n++;
        }
    }
    return n;
}

static void sort_turns(turn *t, int n)          /* the best first */
{
    static const int GAP[] = {301, 132, 57, 23, 10, 4, 1};
    for (int g = 0; g < 7; g++)
        for (int i = GAP[g]; i < n; i++) {
            turn e = t[i];
            int j = i;
            for (; j >= GAP[g] && t[j - GAP[g]].v < e.v; j -= GAP[g]) t[j] = t[j - GAP[g]];
            t[j] = e;
        }
}

/* the turns worth a thought, each valued for who plays it, the best first; a goal: it alone, worth WIN */
static int turns(think_t *T, int ply, const spot *p, int cap, int longest, int near)
{
    step *s = T->run[ply];
    turn *t = T->list[ply];
    int goal, n = 0, m = follow(T, s, p, cap, longest, &goal);
    if (goal >= 0) {
        t[0] = (turn){WIN, 0, (int16_t)goal};
        return 1;
    }
    for (int i = 1; i < m; i++) {
        if (p->side ? PB_Y(s[i].p.ball) >= p->h - 1 : PB_Y(s[i].p.ball) <= 0) continue;   /* on one's own line */
        spot q = s[i].p;
        pass_on(&q);
        t[n++] = (turn){-value(T, &q), 0, (int16_t)i};
    }
    uint8_t asked[PB_CELLS] = {0};
    spot q = *p;
    pass_on(&q);
    asked[p->ball] = 1;
    int places = m > 24 ? 24 : m;
    for (int i = 0; i < places; i++)
        for (int d = 0; d < 8; d++) {
            int c = s[i].p.ball + PB_STEP[d];
            while (p->at[c] == PB_PEBBLE) c += PB_STEP[d];
            if (p->at[c] == PB_FREE) asked[c] |= 2;
        }
    int bx = PB_X(p->ball), by = PB_Y(p->ball);
    for (int y = by - near; y <= by + near; y++)
        for (int x = bx - near; x <= bx + near; x++)
            if (x >= 0 && y >= 0 && x < p->w && y < p->h && p->at[PB_PT(x, y)] == PB_FREE) asked[PB_PT(x, y)] |= 2;
    for (int c = 0; c < PB_CELLS; c++) {
        if (asked[c] != 2) continue;
        q.at[c] = PB_PEBBLE;
        q.key ^= T->z[c];
        t[n++] = (turn){-value(T, &q), (int16_t)c, 0};
        q.at[c] = PB_FREE;
        q.key ^= T->z[c];
    }
    sort_turns(t, n);
    return n;
}

static void play_turn(const think_t *T, int ply, const spot *p, turn t, spot *q)
{
    *q = t.pt ? *p : T->run[ply][t.run].p;
    if (t.pt) {
        q->at[t.pt] = PB_PEBBLE;
        q->key ^= T->z[t.pt];
    }
    pass_on(q);
}

/* ---- the search -------------------------------------------------------------------------------------------------- */
/* the side to move's value, `depth` turns deep (it has no goal at once: value() saw to it) */
static int search(think_t *T, const spot *p, int depth, int ply, int alpha, int beta)
{
    if (polled(T)) return 0;
    uint64_t key = ai_mix(p->key, (uint64_t)p->ball * 64 + 32 * p->side + (p->left < LEFT_KEY ? p->left + 1 : 0));
    entry *e = &T->tt[key & ((1u << TT_BITS) - 1)];
    if (e->key == key && e->depth >= depth &&
        (e->kind == EXACT || (e->kind == LOWER && e->v >= beta) || (e->kind == UPPER && e->v <= alpha))) return e->v;
    int n = turns(T, ply, p, RUNS, PB_RUN, 1), best = -WIN + ply + 1, a0 = alpha, alive = 0;
    const turn *t = T->list[ply];
    if (n && t[0].v >= WIN) return WIN - ply;
    while (alive < n && !LOST(t[alive].v)) alive++;
    int next = alive <= 2 && ply < PLIES - 1 ? depth : depth - 1;   /* few answers: followed further */
    if (ply >= PLIES) next = 0;
    for (int i = 0; i < alive && (i < T->wide || i < 3); i++) {
        int v = t[i].v;
        if (next > 0) {
            spot q;
            play_turn(T, ply, p, t[i], &q);
            if (q.left > 0) v = -search(T, &q, next, ply + 1, -beta, -alpha);
            if (T->stop) return 0;
        } else if (v > WIN / 2) v = WIN - ply;
        if (v > best) best = v;
        if (best > alpha) alpha = best;
        if (alpha >= beta) break;
    }
    if (!n) best = 0;
    *e = (entry){key, best, (int8_t)depth, (uint8_t)(best >= beta ? LOWER : best > a0 ? EXACT : UPPER)};
    return best;
}

/* a turn in the notation */
static void write_turn(const think_t *T, const pb_pos *p, turn t, char *move)
{
    if (t.pt) {
        pb_name(PB_LAID + t.pt, move);
        return;
    }
    const step *s = T->run[0];
    int n = s[t.run].hops;
    pb_pos q = *p;
    for (int i = t.run, j = n; s[i].from >= 0; i = s[i].from) move[--j] = (char)s[i].dir;
    for (int i = 0; i < n; i++) {
        int d = move[i];
        char c[4];
        pb_hop(&q, d);
        pb_name(d, c);
        move[i] = c[0];
    }
    if (!q.over && q.side == p->side) move[n++] = '.';
    move[n] = 0;
}

static int choose(const pb_pos *p, int level, uint64_t seed, const weights *w, long max_nodes, char *move)
{
    level = level <= AI_EASY ? AI_EASY : level >= AI_HARD ? AI_HARD : AI_MEDIUM;
    think_t *T = calloc(1, sizeof *T);
    if (!T) return 0;
    ai_rng rng, zr;
    ai_seed(&rng, ai_mix(seed, (uint64_t)p->ball * 1000 + (uint64_t)p->turns));
    ai_seed(&zr, 20261223);
    for (int i = 0; i < PB_CELLS; i++) T->z[i] = (uint64_t)ai_rand(&zr) << 32 | ai_rand(&zr);
    int depth = level == AI_EASY ? 1 : 2, ok = 1;
    ok &= (T->tt = calloc((size_t)1 << TT_BITS, sizeof *T->tt)) != NULL;
    for (int i = 0; i <= PLIES; i++) {
        ok &= (T->run[i] = malloc((size_t)(i ? RUNS : ROOT_RUNS) * sizeof(step))) != NULL;
        ok &= (T->list[i] = malloc((size_t)(i ? PB_CELLS + RUNS : TURNS) * sizeof(turn))) != NULL;
    }
    int found = 0;
    if (ok) {
        T->w = w;
        T->max_nodes = max_nodes;
        T->until = ai_now_ms() + 0.8 * ai_level_budget(level).ms;   /* a slow or busy machine */
        T->wide = 10;
        spot s = {.side = p->side, .w = p->w, .h = p->h, .ball = p->ball, .left = (int16_t)(pb_time(p) - p->turns)};
        memcpy(s.at, p->at, sizeof s.at);
        for (int i = 0; i < PB_CELLS; i++)
            if (s.at[i] == PB_PEBBLE) s.key ^= T->z[i];
        int longest = level == AI_EASY ? 2 : level == AI_MEDIUM ? 3 : PB_RUN;
        int n = turns(T, 0, &s, level == AI_HARD ? ROOT_RUNS : 300, longest, level == AI_HARD ? 3 : 2);
        turn *t = T->list[0];
        int noise = level == AI_EASY ? 230 : level == AI_MEDIUM ? 125 : 60;
        if (n && t[0].v < WIN) {
            for (int i = 0; i < n; i++) {       /* the noise: the levels' mistakes; hard: no two games alike */
                if (level != AI_HARD && LOST(t[i].v) && ai_rand_n(&rng, 100) < (level == AI_EASY ? 45 : 10))
                    t[i].v = -100;              /* the other's shot overlooked */
                if (!LOST(t[i].v)) t[i].v += ai_rand_n(&rng, 2 * noise + 1) - noise;
            }
            sort_turns(t, n);
        }
        for (int dp = 2; dp <= depth && n > 1 && t[0].v < WIN / 2 && !LOST(t[1].v) && !T->stop; dp++) {
            int alpha = -WIN, wide = level == AI_HARD ? 40 : 14, first = -1;
            for (int i = 0; i < n; i++) {
                if (LOST(t[i].v) || (i >= wide && !LOST(alpha))) break;   /* sorted: the lost ones are last */
                spot q;
                play_turn(T, 0, &s, t[i], &q);
                int v = q.left > 0 ? -search(T, &q, dp - 1, 1, -WIN, level == AI_MEDIUM ? WIN : -alpha) : t[i].v;
                if (T->stop) break;
                if (level == AI_MEDIUM && !LOST(v)) v += ai_rand_n(&rng, 2 * noise + 1) - noise;
                t[i].v = v;
                if (v > alpha || first < 0) { alpha = v > alpha ? v : alpha; first = i; }
            }
            if (first < 0) break;
            turn b = t[first];                  /* a depth cut short: its best so far (the last one's best was first) */
            if (T->stop) {
                t[0] = b;
                break;
            }
            for (int i = wide; i < n; i++)
                if (!LOST(t[i].v)) t[i].v = -WIN / 4;   /* never searched: after the others */
            t[first].v++;                       /* equals: it stays first */
            sort_turns(t, n);
        }
        if (n) {
            write_turn(T, p, t[0], move);
            found = 1;
        }
    }
    for (int i = 0; i <= PLIES; i++) { free(T->run[i]); free(T->list[i]); }
    free(T->tt);
    free(T);
    return found;
}

static int think(int seat, int level, char *move, int cap)
{
    pb_pos p = *pb_now(pebblefootball_live());  /* the copy, at entry (the position only): nothing else is read */
    if (p.side != seat || p.over || p.hops || cap < BOT_MOVE_CAP) return 0;
    if (!choose(&p, level, ai_session_seed(), &WEIGHTS, 120000, move) || ai_cancelled()) {
        if (ai_cancelled()) return 0;
        for (int i = 0; i < PB_CELLS; i++)      /* no turn found (no memory, only own goals): any free point */
            if (pb_can_lay(&p, i)) { pb_name(PB_LAID + i, move); return 1; }
        return 0;
    }
    return 1;
}

static const bot pebblefootball_bot = {.think = think, .play = pebblefootball_show};
REGISTER_BOT(pebblefootball, &pebblefootball_bot)
