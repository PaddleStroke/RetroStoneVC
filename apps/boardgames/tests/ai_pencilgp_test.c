/*
 * Pencil Grand Prix's bot (src/games/pencilgp_bot.c): its registry entry, how many turns over the perfect lap each
 * level needs alone, hard against hard and races of three and four cars (no seat may win much more), then self-play
 * at every level on the three sizes (tests/ai_selfplay.h), a new circuit for each game. Headless: this file plays the
 * screen's part (pencilgp_live(), pencilgp_show()). --full for the 200 games a pairing.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_selfplay.h"

#include "games/pencilgp.h"

static pgp_game T;                               /* the "screen's" game: the bot reads it */
static int size = 1;
const pgp_game *pencilgp_live(void) { return &T; }
int pencilgp_show(const char *move) { return pgp_script(&T, move); }

static void reset(void) { pgp_new(&T, size, 4242, 2); }
static int actor(void) { return pgp_now(&T)->side; }
static int result(void)
{
    int o = pgp_now(&T)->over;
    return !o ? -1 : o == 1 ? 0 : o == 2 ? 1 : 2;
}

static int random_move(ai_rng *r, char *m, int cap)
{
    int d[9], n = 0;
    (void)cap;
    if (!T.ply) pgp_new(&T, size, ai_rand(r), 2);   /* each game its own circuit (reset() has no seed) */
    for (int i = 0; i < 9; i++)
        if (pgp_can(&T.t, pgp_now(&T), i)) d[n++] = i;
    if (!n) return 0;
    m[0] = (char)('1' + d[ai_rand_n(r, n)]);
    m[1] = 0;
    return 1;
}

static int fails;
static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fails += !ok;
}

/* a race: car i driven at level[i]; 0: it stalled */
static int race(const bot *b, uint32_t seed, int cars, const int *level)
{
    char m[BOT_MOVE_CAP];
    pgp_new(&T, size, seed, cars);
    while (!pgp_now(&T)->over) {
        int s = actor();
        ai_set_seed(ai_mix(seed, (uint64_t)T.ply));
        if (!b->think(s, level[s], m, sizeof m) || !pencilgp_show(m)) return 0;
    }
    return 1;
}

static void alone(const bot *b, int games)
{
    double over[AI_LEVELS], crashes[AI_LEVELS];
    int ok = 1;
    for (int l = AI_EASY; l <= AI_HARD; l++) {
        int o = 0, c = 0;
        for (int k = 0; k < games; k++) {
            ok &= race(b, 900 + (uint32_t)k, 1, &l);
            o += pgp_now(&T)->round - T.t.par;
            c += pgp_now(&T)->car[0].crashes;
            ok &= pgp_now(&T)->round >= T.t.par - 1;
        }
        over[l] = (double)o / games;
        crashes[l] = (double)c / games;
    }
    char nm[200];
    snprintf(nm, sizeof nm, "size %d, alone: easy %.1f turns over a perfect lap (%.2f crashes), medium %.1f (%.2f), "
             "hard %.1f (%.2f)", size, over[0], crashes[0], over[1], crashes[1], over[2], crashes[2]);
    check(nm, ok && over[2] < over[1] && over[1] < over[0]);
}

/* three or four cars: who wins by seat (all hard), by level (easy, medium, medium, hard in turning seats) */
static void many(const bot *b, int cars, int games)
{
    int seat[PG_CARS] = {0}, lvl[AI_LEVELS] = {0}, shared = 0, ok = 1;
    static const int ALL[4] = {AI_HARD, AI_HARD, AI_HARD, AI_HARD}, MIX[4] = {AI_EASY, AI_MEDIUM, AI_MEDIUM, AI_HARD};
    for (int k = 0; k < games; k++) {
        ok &= race(b, 5000 + (uint32_t)k, cars, ALL);
        shared += __builtin_popcount(pgp_now(&T)->over) > 1;
        for (int i = 0; i < cars; i++) seat[i] += pgp_now(&T)->over >> i & 1;
        int lv[4];
        for (int i = 0; i < 4; i++) lv[i] = MIX[(i + k) & 3];
        ok &= race(b, 7000 + (uint32_t)k, cars, lv);
        for (int i = 0; i < cars; i++)
            if (pgp_now(&T)->over >> i & 1) lvl[lv[i]]++;
    }
    char nm[200];
    snprintf(nm, sizeof nm, "size %d, %d cars: hard's wins by seat %d %d %d %d of %d (%d shared); mixed levels: "
             "easy %d, medium %d, hard %d", size, cars, seat[0], seat[1], seat[2], seat[3], games, shared, lvl[0],
             lvl[1], lvl[2]);
    for (int i = 0; i < cars; i++)
        ok &= games < 100 || (cars * seat[i] >= games * 6 / 10 && cars * seat[i] <= games * 3 / 2);
    check(nm, ok && lvl[AI_HARD] > lvl[AI_EASY]);
}

/* hard against hard: neither seat may win much more */
static void balance(const bot *b, int games)
{
    static const int ALL[2] = {AI_HARD, AI_HARD};
    int first = 0, second = 0, shared = 0, turns = 0, ok = 1;
    for (int k = 0; k < games; k++) {
        ok &= race(b, 100 + (uint32_t)k, 2, ALL);
        int o = pgp_now(&T)->over;
        first += o == 1;
        second += o == 2;
        shared += o == 3;
        turns += pgp_now(&T)->round;
    }
    char nm[160];
    int pct = (200 * first + 100 * shared) / (2 * games);
    snprintf(nm, sizeof nm, "size %d, hard against hard: the first car wins %d, the second %d, %d shared of %d (%d "
             "turns a race)", size, first, second, shared, games, turns / games);
    check(nm, ok && (games < 100 || (pct >= 40 && pct <= 60)));
}

int main(int argc, char **argv)
{
    const bot *b = bot_find("pencilgp");
    int full = 0;
    for (int i = 1; i < argc; i++) full |= !strcmp(argv[i], "--full");
    check("registered: bot_find(\"pencilgp\")", b && b->think && b->play == pencilgp_show);
    if (!b) return 1;
    char m[BOT_MOVE_CAP];
    reset();
    check("not the seat to move: no move", !b->think(1, AI_HARD, m, sizeof m));
    for (size = 0; size < PG_SIZES; size++) {
        alone(b, full ? 200 : 30);
        balance(b, full ? 400 : 60);
        many(b, 3, full ? 300 : 30);
        many(b, 4, full ? 300 : 30);
    }
    if (fails) return 1;

    static const sp_game G = {
        .id = "pencilgp", .max_plies = PG_MAX_PLY, .opening = 2, .reset = reset, .actor = actor,
        .result = result, .random_move = random_move, .script = pencilgp_show,
    };
    static const sp_pair P[] = {
        {AI_EASY, SP_RANDOM, 100, 95},
        {AI_MEDIUM, AI_EASY, 200, 75},
        {AI_HARD, AI_EASY, 100, 90},
        {AI_HARD, AI_MEDIUM, 200, 75},
    };
    int bad = 0;
    for (size = 0; size < PG_SIZES; size++) {
        printf("-- size %d\n", size);
        bad |= sp_run(&G, P, (int)(sizeof P / sizeof P[0]), argc, argv);
    }
    return bad;
}
