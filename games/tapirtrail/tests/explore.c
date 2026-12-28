/*
 * Tapir Trail: the level checker. It plays a level with the game's own rules (world.c, boss.c), trying pushes of the buttons a
 * thumb can make, and keeps one way to every place it gets to (each 16 px, on the ground or in the air, with which seed, which
 * plants, which power). It proves, without the tapir ever being hurt:
 *   the end can be reached from the start, and from every checkpoint, and one can stand still there unharmed;
 *   every hidden calf can be reached, and the end after it (one run takes them all: the route the game's bot plays);
 *   every dewdrop, gourd and power can be reached (a warning if not);
 *   nothing is a trap: from every place where the tapir can stand, even one it is thrown to by a hit, the end can be reached.
 *
 *   explore <levels/x.txt> [--quick] [--budget N] [--seed N] [--route FILE] [--places FILE]
 *     --route    writes the route: one letter pair per push (tests/route.h), for the bot and the tests
 *     --places   writes every place reached, for tools/level_view.py
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
 */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct push { uint8_t in1, n1, in2, n2; } push;
typedef struct node {
    world w;
    int32_t parent;
    int32_t frames;
    push p;
    uint64_t key;
    int32_t visits;
} node;

static level L;
static node *N;
static int nn, maxn = 160000;
static uint32_t rng = 0x5eed1234u;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

/* ---- the places: a hash from a key to the best node there ------------------------------------------------------------------ */
#define HN (1 << 19)
typedef struct place { uint64_t key; int32_t node; uint8_t ok; } place;
static place *H;
static uint64_t key_of(const world *w)
{
    const hero *h = &w->h;
    uint64_t k = (uint64_t)((h->x >> 12) + 2) | (uint64_t)((h->y >> 12) + 40) << 12 | (uint64_t)(h->ground) << 20 | (uint64_t)h->seed << 21 |
                 (uint64_t)h->power << 23 | (uint64_t)(h->vx > 200 ? 2 : h->vx < -200 ? 1 : 0) << 25 | (uint64_t)(h->vy < 0) << 27;
    uint64_t m = 0, z = 0;
    for (int i = 0; i < L.nmounds; i++) m = m * 5 + w->plants[i].type + (w->plants[i].type == SEED_VINE && w->plants[i].dir > 0);
    z = m;
    if (L.boss) z = z * 31 + (uint64_t)(w->b.hp * 16 + w->b.st), z = z * 1024 + (uint64_t)((w->b.x >> 13) & 1023);
    z = z * 64 + w->filled, z = z * 2 + w->night;
    if (L.npools) z = z * 64 + (uint64_t)((w->water[0] >> 5) & 63) * (L.npools < 3);
    if (L.frost) {                                              /* the ground beside it: walked on or not */
        int cy = (h->y >> 8) / CELL + 1, cx = (h->x >> 12);
        for (int d = -5; d <= 5; d++) {
            int x = cx + d, n = cy < L.h && x >= 0 && x < L.w ? L.top[cy][x] : 0;
            z = z * 2 + (n && (w->thaw[(n - 1) >> 3] >> ((n - 1) & 7) & 1));
        }
    }
    z = (z ^ (z >> 29)) * 0xbf58476d1ce4e5b9ull;
    k ^= (z ^ (z >> 32)) << 28;
    return k | (uint64_t)1 << 63;
}
static place *find(uint64_t key)
{
    uint64_t i = (key * 0x9e3779b97f4a7c15ull) >> 45;
    while (H[i & (HN - 1)].key && H[i & (HN - 1)].key != key) i++;
    return &H[i & (HN - 1)];
}

/* the edges between places, for the way back from the end */
typedef struct edge { int32_t from, to; } edge;
static edge *E;
static int ne, maxe = 6000000;

/* ---- pushing the buttons ------------------------------------------------------------------------------------------------------ */
static push random_push(const world *w)
{
    static const uint8_t len[6] = {3, 6, 10, 16, 26, 40};
    push p;
    int r = (int)(rnd() % 10), dir = r < 5 ? IN_RIGHT : r < 8 ? IN_LEFT : 0, n = len[rnd() % 6], j = (int)(rnd() % 8);
    if (rnd() % 64 == 0) dir = 0, n = 60;
    p.in1 = (uint8_t)dir, p.in2 = (uint8_t)dir, p.n1 = (uint8_t)n, p.n2 = 0;
    if (j >= 3) {                                               /* a press: let go first if it is held */
        static const uint8_t hold[5] = {3, 8, 14, 30, 30};
        int k = hold[j - 3];
        if (w->h.held & IN_JUMP) { p.in1 = (uint8_t)(dir | (j > 5 ? IN_JUMP : 0)); p.n1 = 2; p.in2 = (uint8_t)(dir | (j > 5 ? 0 : IN_JUMP)); p.n2 = (uint8_t)(k > n ? k : n); }
        else { p.in1 = (uint8_t)(dir | IN_JUMP); p.n1 = (uint8_t)k; p.n2 = (uint8_t)(n > k ? n - k : 0); }
    }
    if (w->h.power == POW_DANDELION && (w->h.held & IN_JUMP) && !w->h.ground && rnd() % 2) p = (push){(uint8_t)(dir | IN_JUMP), (uint8_t)n, 0, 0};   /* it glides on */
    if (w->h.power == POW_WATER && rnd() % 6 == 0) p = (push){(uint8_t)(dir | IN_ACT), 2, (uint8_t)dir, 6};
    return p;
}

/* plays a push; returns -1 when it ends badly (hurt or dead; with `rough` only dead), else the frames */
static int was_hurt;
static int play(world *w, push p, int rough)
{
    int f = 0;
    was_hurt = 0;
    for (int i = 0; i < p.n1 + p.n2; i++) {
        int pet = w->h.petals, pow = w->h.power;
        world_step(w, &L, i < p.n1 ? p.in1 : p.in2);
        f++;
        if (w->h.dead_t) return -1;
        if (w->h.petals < pet || w->h.power != pow) {
            for (int e = 0; e < w->nev; e++)
                if (w->ev[e].kind == EV_HURT || w->ev[e].kind == EV_LOSE_POWER) {
                    if (!rough) return -1;
                    w->h.petals = PETALS;
                    was_hurt = 1;
                }
        }
        if (w->goal_t) return f;
    }
    return f;
}

static uint8_t got_drop[MAX_DROPS / 8];
static uint32_t got_gourd, got_power;

enum { FOR_GOAL = 100 };
/* grows the places from the node `from` until `want` is reached (a calf 0..2, FOR_GOAL), or the budget is spent (want -1) */
static int search(int from, int want, long budget, int rough, int graph)
{
    if (nn >= maxn) return -1;
    int first = nn;
    N[nn] = N[from];
    N[nn].parent = from;
    N[nn].p = (push){0, 0, 0, 0};
    N[nn].visits = 0;
    N[nn].key = key_of(&N[nn].w);
    memset(H, 0, sizeof(place) * HN);
    *find(N[nn].key) = (place){N[nn].key, nn, 0};
    nn++;
    for (long b = 0; b < budget; b++) {
        /* a place seldom tried: the least visited of a few, half of them among the newest */
        int best = -1;
        for (int k = 0; k < 5; k++) {
            int span = nn - first, i = first + (int)(k & 1 ? rnd() % (uint32_t)span : (uint32_t)(span - 1) - rnd() % (uint32_t)(span < 400 ? span : 400));
            if (find(N[i].key)->node != i) continue;           /* a better way there was found since */
            if (best < 0 || N[i].visits < N[best].visits) best = i;
        }
        if (best < 0) continue;
        N[best].visits++;
        static world w;
        w = N[best].w;
        push p = random_push(&w);
        int f = play(&w, p, rough);
        if (f < 0) continue;
        for (int i = 0; i < MAX_DROPS / 8; i++) got_drop[i] |= w.drop_got[i];
        got_gourd |= w.gourd_got;
        for (int i = 0; i < L.npowers; i++) if (w.power_t[i]) got_power |= 1u << i;
        uint64_t key = key_of(&w);
        place *q = find(key);
        int won = want == FOR_GOAL ? w.goal_t > 0 : want >= 0 ? (w.calf_got >> want & 1) : 0;
        if (graph && ne < maxe && !was_hurt) E[ne++] = (edge){(int32_t)(find(N[best].key) - H), (int32_t)(q - H)};
        int frames = N[best].frames + f;
        if (!won && q->key && N[q->node].frames <= frames && !(N[q->node].visits > 24 && rnd() % 3 == 0)) continue;   /* (now and then a later way: what moves is elsewhere) */
        if (nn >= maxn) return -1;
        N[nn] = (node){w, best, frames, p, key, 0};
        *q = (place){key, nn, (uint8_t)(w.goal_t > 0)};
        nn++;
        if (won) return nn - 1;
    }
    return -1;
}

/* ---- the route: pushes as text ----------------------------------------------------------------------------------------------------- */
static void write_route(FILE *f, int at)
{
    static int chain[200000];
    int n = 0;
    for (int i = at; i >= 0; i = N[i].parent) if (N[i].p.n1 + N[i].p.n2) chain[n++] = i;
    while (n--) {
        push p = N[chain[n]].p;
        for (int k = 0; k < 2; k++) {
            int c = k ? p.in2 : p.in1, m = k ? p.n2 : p.n1;
            if (m) fprintf(f, "%c%d", 'a' + c, m);
        }
    }
    fprintf(f, "\n");
}

/* forgets every node but the way to `at`; returns its new place */
static int only(int at)
{
    static int chain[200000];
    int n = 0;
    for (int i = at; i >= 0; i = N[i].parent) chain[n++] = i;
    for (int k = 0; k < n; k++) {                               /* parents come first: nothing is written over too early */
        N[k] = N[chain[n - 1 - k]];
        N[k].parent = k - 1;
    }
    nn = n;
    return n - 1;
}

static void reset(int check)
{
    nn = 1;
    N[0].parent = -1, N[0].frames = 0, N[0].visits = 0, N[0].p = (push){0, 0, 0, 0};
    world_start(&N[0].w, &L, 0);
    if (check) {                                                /* as after a death: from checkpoint `check` */
        N[0].w.check = (uint8_t)check;
        N[0].w.check_seen = (uint8_t)((1 << check) - 1);
        N[0].w.h.dead_t = DIE_T;
        world_step(&N[0].w, &L, 0);
        N[0].w.h.safe_t = 0;
    }
}

int main(int argc, char **argv)
{
    long budget = 3000000;
    int quick = 0, fail = 0;
    const char *route = NULL, *places = NULL;
    if (argc < 2) { fprintf(stderr, "explore <level.txt> [--quick] [--budget N] [--route FILE] [--places FILE]\n"); return 2; }
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--quick")) quick = 1;
        else if (!strcmp(argv[i], "--budget") && i + 1 < argc) budget = atol(argv[++i]);
        else if (!strcmp(argv[i], "--seed") && i + 1 < argc) rng = (uint32_t)atol(argv[++i]) * 2654435761u + 1;
        else if (!strcmp(argv[i], "--route") && i + 1 < argc) route = argv[++i];
        else if (!strcmp(argv[i], "--places") && i + 1 < argc) places = argv[++i];
    }
    static char text[1 << 17], err[200];
    FILE *f = fopen(argv[1], "rb");
    if (!f) { fprintf(stderr, "no %s\n", argv[1]); return 2; }
    text[fread(text, 1, sizeof text - 1, f)] = 0;
    fclose(f);
    if (level_parse(text, &L, err, sizeof err)) { printf("FAIL %s: %s\n", argv[1], err); return 1; }
    printf("%s: %d x %d cells, %d husks, %d dewdrops, %d calves, %d mounds, %d pods, %d checkpoints; a world is %d bytes\n", argv[1], L.w, L.h, L.nfoes,
           L.ndrops, L.ncalves, L.nmounds, L.npods, L.nchecks, (int)sizeof(world));
    N = malloc(sizeof(node) * (size_t)maxn);
    H = malloc(sizeof(place) * HN);
    E = malloc(sizeof(edge) * (size_t)maxe);
    if (!N || !H || !E) return 2;

    /* the end, unhurt */
    reset(0);
    int at = search(0, FOR_GOAL, budget, 0, 0);
    if (at < 0) {
        int far = 0;
        for (int i = 0; i < nn; i++) if (N[i].w.h.x > N[far].w.h.x) far = i;
        printf("  FAIL the end was not reached; the farthest: column %d, row %d\n", (int)(N[far].w.h.x >> 12) + 1, (int)(N[far].w.h.y >> 12) + 1);
        fail = 1;
    } else {
        printf("  ok   the end, unhurt: %.1f s\n", N[at].frames / 60.0);
    }
    /* every calf in one run, then the end; the calves from left to right */
    if (!fail) {
        int order[CALVES], n = 0;
        for (int c = 0; c < CALVES; c++) if (L.calf_set[c]) order[n++] = c;
        for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) if (L.calf[order[j]].x < L.calf[order[i]].x) { int t = order[i]; order[i] = order[j]; order[j] = t; }
        reset(0);
        at = 0;
        for (int i = 0; i < n && at >= 0; i++) {
            int a = search(at, order[i], budget, 0, 0);
            if (a < 0) { printf("  FAIL calf %d (column %d, row %d) was not reached\n", order[i] + 1, L.calf[order[i]].x / CELL + 1, L.calf[order[i]].y / CELL); fail = 1; }
            else printf("  ok   calf %d after %.1f s\n", order[i] + 1, N[a].frames / 60.0);
            at = a < 0 ? a : only(a);
        }
        if (at >= 0) {
            at = search(at, FOR_GOAL, budget, 0, 0);
            if (at < 0) { printf("  FAIL the end after the calves\n"); fail = 1; }
            else {
                printf("  ok   every calf and the end in one run, unhurt: %.1f s\n", N[at].frames / 60.0);
                if (route && (f = fopen(route, "wb"))) { write_route(f, at); fclose(f); }
            }
        }
    }
    for (int c = 1; c <= L.nchecks && !fail; c++) {
        reset(c);
        at = search(0, FOR_GOAL, budget, 0, 0);
        if (at < 0) { printf("  FAIL the end from checkpoint %d\n", c); fail = 1; }
        else printf("  ok   the end from checkpoint %d: %.1f s\n", c, N[at].frames / 60.0);
    }
    for (int c = 0; c <= L.nchecks; c++) {                      /* whoever comes to life and touches nothing is left in peace */
        static world still;
        int hurt = 0;
        reset(c);
        still = N[0].w;
        for (int i = 0; i < 1200 && !hurt; i++) {
            world_step(&still, &L, 0);
            for (int k = 0; k < still.nev; k++) hurt |= still.ev[k].kind == EV_HURT || still.ev[k].kind == EV_DEATH || still.ev[k].kind == EV_LOSE_POWER;
        }
        if (hurt) { printf("  FAIL standing still at %s %d: hurt after a moment\n", c ? "checkpoint" : "the start", c); fail = 1; }
    }
    if (quick || (fail && !places)) return fail;

    /* every place, thrown about by hits too; then the way back from the end */
    memset(got_drop, 0, sizeof got_drop);
    got_gourd = got_power = 0;
    reset(0);
    ne = 0;
    search(0, -1, L.boss ? budget / 2 : budget, 1, 1);
    int npl = 0, nstand = 0, change = 1;
    for (int i = 0; i < HN; i++) if (H[i].key) npl++;
    while (change) {
        change = 0;
        for (int i = ne - 1; i >= 0; i--) if (H[E[i].to].ok && !H[E[i].from].ok) H[E[i].from].ok = 1, change = 1;
    }
    /* no way on seen from some places: try again from each, first a little, then a whole search of its own */
    int bad = 0, tried = 0, nd = 0;
    static world doubt[400];
    for (int i = 0; i < HN; i++) {
        if (!H[i].key || H[i].ok || !N[H[i].node].w.h.ground) continue;
        int got = 0, ns = 1, lives = 0;
        tried++;
        static world pool[64], w;
        pool[0] = N[H[i].node].w;
        for (int b = 0; b < 8000 && !got; b++) {
            w = pool[rnd() % (uint32_t)ns];
            if (play(&w, random_push(&w), 1) < 0) continue;
            if (w.t - N[H[i].node].w.t > 900) lives = 1;
            if (was_hurt) continue;                             /* (a hit is no way out) */
            place *q = find(key_of(&w));
            if (w.goal_t || (q->key && q->ok)) got = 1;
            else if (ns < 64) pool[ns++] = w;
            else pool[rnd() % 64u] = w;
        }
        if (got || !lives) H[i].ok = 1;                         /* (no life left there: a fall, not a trap) */
        else if (nd < 400) doubt[nd++] = N[H[i].node].w;
        else bad++;
    }
    for (int i = 0; i < HN; i++) if (H[i].key && N[H[i].node].w.h.ground) nstand++;
    if (places && (f = fopen(places, "w"))) {
        for (int i = 0; i < HN; i++) if (H[i].key) { const hero *h = &N[H[i].node].w.h; fprintf(f, "%d %d %d %d\n", (int)(h->x >> 8), (int)(h->y >> 8), h->ground, H[i].ok); }
        fclose(f);
    }
    int was_full = nn >= maxn;
    static uint8_t gd[MAX_DROPS / 8];
    uint32_t gg = got_gourd, gp = got_power;
    memcpy(gd, got_drop, sizeof gd);
    for (int i = 0; i < nd && bad < 12; i++) {
        reset(0);
        N[0].w = doubt[i];
        N[0].w.h.safe_t = 0;
        if (search(0, FOR_GOAL, budget / 2, 0, 0) >= 0) continue;
        const hero *h = &doubt[i].h;
        printf("  FAIL a trap: no way on from column %d, row %d (seed %d, power %d)\n", (int)(h->x >> 12) + 1, (int)(h->y >> 12) + 1, h->seed, h->power);
        bad++;
    }
    memcpy(got_drop, gd, sizeof gd), got_gourd = gg, got_power = gp;
    printf("  %s   %d places reached (%d to stand on), %d looked at twice, %d searched again, %d traps%s\n", bad ? "FAIL" : "ok", npl, nstand, tried, nd, bad, was_full ? " (the memory was full)" : "");
    fail |= bad > 0;
    int miss = 0;
    for (int i = 0; i < L.ndrops; i++)
        if (!(got_drop[i >> 3] >> (i & 7) & 1)) { if (miss++ < 6) printf("  warn dewdrop at column %d, row %d not reached\n", L.drop[i].x / CELL + 1, L.drop[i].y / CELL); }
    for (int i = 0; i < L.ngourds; i++) if (!(got_gourd >> i & 1)) { miss++; printf("  warn gourd at column %d not reached\n", L.gourd[i].x / CELL + 1); }
    for (int i = 0; i < L.npowers; i++) if (!(got_power >> i & 1)) { miss++; printf("  warn power at column %d not reached\n", L.power[i].x / CELL + 1); }
    if (!miss) printf("  ok   every dewdrop, gourd and power reached\n");
    return fail;
}
