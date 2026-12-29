/*
 * Bud to Bud's bot (src/games/sprouts_bot.c): its count of a position's worth against the theory of the game (two to
 * four buds; five and six with --full) and against every move tried out, its registry entry, the start at every level,
 * people of three kinds against each level, neither side of the opening ahead, then self-play on three to six buds
 * (tests/ai_selfplay.h). Headless: this file plays the screen's part. --full for all the games.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_strategy.h"

#include "games/sprouts.h"

int sprouts_value(const bud_pos *p, long most, long *made);
int sprouts_choose(const bud_pos *p, int level, uint64_t seed, int ms, bud_move *out, long *made);

static bud_game T;                              /* the "screen's" game: the bot reads it */
static int buds = 4;
const bud_game *sprouts_live(void) { return &T; }
int sprouts_show(const char *move) { return bud_play(&T, move); }

static void reset(void)
{
    memset(&T, 0, sizeof T);
    bud_new(&T.pos[0], buds);
}
static int actor(void) { return bud_now(&T)->side; }
static int result(void) { return bud_now(&T)->over - 1; }

static bud_move any(const bud_pos *p, ai_rng *r)
{
    static bud_move m[BUD_LIST];
    return m[ai_rand_n(r, bud_moves(p, m, BUD_LIST))];
}
static int random_move(ai_rng *r, char *m, int cap)
{
    if (cap < 24) return 0;
    bud_write(bud_now(&T), any(bud_now(&T), r), m);
    return 1;
}

static int choose(int level, ai_stats *s)
{
    bud_move m;
    double t = ai_now_ms();
    memset(s, 0, sizeof *s);
    int ok = sprouts_choose(bud_now(&T), level, 5, 1 << 20, &m, &s->nodes);
    s->ms = ai_now_ms() - t;
    return ok;
}

/* a person: kind 0 draws at random; 1 sees the stem that wins at once; 2 sees that, and never leaves one if it can be
 * helped */
static bud_move person(const bud_pos *p, int kind, ai_rng *r)
{
    static bud_move m[BUD_LIST], a[BUD_LIST];
    bud_move pick = any(p, r);
    int n = kind ? bud_moves(p, m, BUD_LIST) : 0, safe = 0;
    for (int i = 0; i < n; i++) {
        bud_pos q = *p;
        bud_make(&q, m[i]);
        if (q.over) return m[i];
        if (kind < 2) continue;
        int na = bud_moves(&q, a, BUD_LIST), lost = 0;
        for (int j = 0; j < na && !lost; j++) {
            bud_pos z = q;
            bud_make(&z, a[j]);
            lost = z.over;
        }
        if (!lost && ai_rand_n(r, ++safe) == 0) pick = m[i];
    }
    return pick;
}

/* in a hundred games on `on` buds (0: on three to six in turn), those `kind` wins against `level`, first in one of two;
 * kind -1: the level against itself, those the first player wins */
static int share(int kind, int level, int on, int games)
{
    int won = 0;
    for (int k = 0; k < games; k++) {
        ai_rng r;
        ai_seed(&r, 900 + (uint64_t)k);
        bud_pos p;
        bud_new(&p, on ? on : 3 + k / 2 % 4);
        while (!p.over) {
            bud_move m;
            if (kind >= 0 && p.side == (k & 1)) m = person(&p, kind, &r);
            else sprouts_choose(&p, level, ai_mix((uint64_t)k, p.moves), 1 << 20, &m, NULL);
            bud_make(&p, m);
        }
        won += p.over - 1 == (kind >= 0 ? k & 1 : 0);
    }
    return (100 * won + games / 2) / games;
}

/* whoever moves wins: every move tried */
static int wins(const bud_pos *p)
{
    bud_move m[256];
    int n = bud_moves(p, m, 256);
    for (int i = 0; i < n; i++) {
        bud_pos q = *p;
        bud_make(&q, m[i]);
        if (q.over || !wins(&q)) return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    int full = st_full(argc, argv);
    static const sp_game G = {
        .id = "sprouts", .max_plies = BUD_MOVES, .opening = 1, .reset = reset, .actor = actor,
        .result = result, .random_move = random_move, .script = sprouts_show,
    };
    char nm[160];
    st_basics("sprouts", &G, sprouts_show, 2);
    for (int n = 2; n <= (full ? 6 : 4); n++) { /* Applegate, Jacobson, Sleator, 1991: n mod 6 is 3, 4 or 5 */
        bud_pos p;
        bud_new(&p, n);
        int v = sprouts_value(&p, 60000000, NULL);
        snprintf(nm, sizeof nm, "%d buds: the %s player wins (worth %d)", n, n % 6 > 2 ? "first" : "second", v);
        st_check(nm, v >= 0 && (v > 0) == (n % 6 > 2));
    }
    int ok = 1, seen = 0;
    for (int k = 0; k < 300; k++) {             /* ends of games, against every move tried */
        ai_rng r;
        ai_seed(&r, (uint64_t)k);
        bud_pos p;
        bud_new(&p, 3 + k % 4);
        for (int most = p.spots == 3 ? 1 : 3 * p.spots - 6; !p.over && p.moves < most;) bud_make(&p, any(&p, &r));
        if (p.over) continue;
        ok &= wins(&p) == (sprouts_value(&p, 10000000, NULL) > 0);
        seen++;
    }
    snprintf(nm, sizeof nm, "%d ends of games: its count is right", seen);
    st_check(nm, ok && seen > 100);
    static const struct { const char *who; int kind, level, least, most, on; } P[] = {
        {"a person drawing at random against easy", 0, AI_EASY, 40, 60, 0},
        {"a person who sees one stem ahead against easy", 1, AI_EASY, 53, 75, 0},
        {"a person who sees two stems ahead against medium", 2, AI_MEDIUM, 28, 50, 0},
        {"a person who sees two stems ahead against hard", 2, AI_HARD, 5, 38, 0},
        {"easy against itself, the first player", -1, AI_EASY, 35, 65, 0},
        {"medium against itself, the first player", -1, AI_MEDIUM, 35, 65, 0},
        {"hard against itself, the first player", -1, AI_HARD, 35, 65, 0},
        /* one stem at random, then both play it out: chance leaves the second a won game one time in three */
        {"hard against itself on three buds, the first player", -1, AI_HARD, 35, 75, 3},
    };
    for (int i = 0; i < 8; i++) {
        int games = full ? 1000 : P[i].level == AI_HARD ? 160 : 400, w = share(P[i].kind, P[i].level, P[i].on, games);
        snprintf(nm, sizeof nm, "%s: wins %d in 100 (%d games)", P[i].who, w, games);
        st_check(nm, w >= P[i].least && w <= P[i].most);
    }
    static const sp_pair pairs[] = {
        {AI_EASY, SP_RANDOM, 200, 35}, {AI_MEDIUM, SP_RANDOM, 200, 58}, {AI_HARD, SP_RANDOM, 200, 80},
        {AI_MEDIUM, AI_EASY, 200, 60}, {AI_HARD, AI_MEDIUM, 200, 60}, {AI_HARD, AI_EASY, 200, 75},
    };
    int bad = 0;
    for (buds = 3; buds <= 6; buds++) {
        printf("-- %d buds\n", buds);
        st_levels(argc, argv, &G, 1, choose);
        bad |= st_run(&G, pairs, 6, argc, argv);
    }
    printf("%s\n", st_fails || bad ? "FAILED" : "all passed");
    return st_fails || bad;
}
