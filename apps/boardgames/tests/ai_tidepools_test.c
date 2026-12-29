/*
 * Ebb and Claw's bot (src/games/tidepools_bot.c): its registry entry, the opening, the cancel, what each level must
 * see, then self-play at every level on the three beaches (tests/ai_selfplay.h), and medium and hard against themselves
 * on each tide table alone (a beach's tables together can hide one that is unfair): neither player may win much more
 * than the other. Headless: this file plays the
 * screen's part (tidepools_live(), tidepools_show()). --full for the 200 games a pairing.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_selfplay.h"

#include "games/tidepools.h"

static tide_game T;                             /* the "screen's" game: the bot reads it */
static int beach;
static uint32_t deal;                           /* a new beach at each reset */
const tide_game *tidepools_live(void) { return &T; }
int tidepools_show(const char *move)
{
    const char *s = move;
    int m = tide_read(&s);
    return m >= 0 && !*s && tide_play(&T, m);
}

static void reset(void) { tide_new(&T, beach, ++deal); }
static int actor(void) { return tide_now(&T)->side; }
static int result(void)
{
    const tide_pos *p = tide_now(&T);
    if (!tide_over(&T.b, p)) return -1;
    return tide_lead(p);
}

static int random_move(ai_rng *r, char *m, int cap)
{
    int mv[TIDE_MOVES], n = tide_moves(&T.b, tide_now(&T), mv);
    (void)cap;
    if (!n) return 0;
    tide_write(mv[ai_rand_n(r, n)], m);
    return 1;
}

static int fails;
static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fails += !ok;
}

/* the beach's tide tables, as the seeds deal them */
static uint8_t table[TIDE_TABLES][TIDE_MAX + 1];
static int tables;
static int table_of(uint32_t seed)
{
    tide_beach b;
    int t = 0;
    tide_deal(&b, beach, seed);
    while (t < tables && memcmp(table[t], b.tide, sizeof b.tide)) t++;
    if (t == tables && tables < TIDE_TABLES) memcpy(table[tables++], b.tide, sizeof b.tide);
    return t;
}

/* a level against itself on one tide table: the first player's share, the draws, how the games go */
static void balance(const bot *b, int level, int tab, int games, int jobs)
{
    static uint32_t seed[1000];                 /* the first ones that deal it */
    int have = 0;
    for (uint32_t s = 5000; have < games && s < 50000; s++)
        if (table_of(s) == tab) seed[have++] = s;
    games = have;
    int fd[2];
    if (pipe(fd)) return;
    fflush(stdout);
    for (int w = 0; w < jobs; w++)
        if (!fork()) {
            for (int k = w; k < games; k += jobs) {
                tide_new(&T, beach, seed[k]);
                int turns = 0, last = 0, late = 0;   /* the lead: how often it changed hands, who had it late */
                char m[BOT_MOVE_CAP];
                while (result() < 0) {
                    ai_set_seed(ai_mix(77 + (uint64_t)k, (uint64_t)T.ply));
                    if (!b->think(actor(), level, m, sizeof m) || !tidepools_show(m)) _exit(1);
                    const tide_pos *p = tide_now(&T);
                    int d = p->pearls[0] - p->pearls[1], s = (d > 0) - (d < 0);
                    if (s && s != last) { turns += last != 0; last = s; }
                    if (T.ply == T.b.turns * 2 / 3) late = s;
                }
                int r = result(), won = r == 0 ? 1 : r == 1 ? -1 : 0;
                int out[5] = {r, turns, late, late && late == won,
                              abs(tide_now(&T)->pearls[0] - tide_now(&T)->pearls[1])};
                if (write(fd[1], out, sizeof out) < 0) _exit(1);
            }
            _exit(0);
        }
    close(fd[1]);
    int in[5], n = 0, win[3] = {0}, turns = 0, ahead = 0, kept = 0, margin = 0;
    while (read(fd[0], in, sizeof in) == (ssize_t)sizeof in) {
        n++;
        win[in[0]]++;
        turns += in[1];
        ahead += in[2] != 0;
        kept += in[3];
        margin += in[4];
    }
    close(fd[0]);
    while (wait(NULL) > 0) {}
    char nm[240], tide[TIDE_MAX + 2] = "";
    tide_beach d;
    tide_deal(&d, beach, seed[0]);
    for (int i = 0; i <= d.turns; i++) tide[i] = (char)('0' + d.tide[i]);
    snprintf(nm, sizeof nm, "beach %d, tide %s, %s against itself: first %d, second %d, drawn %d of %d; the lead changes %.1f times,"
             " ahead at two thirds wins %d%%, by %.1f pearls", beach, tide, sp_name(level), win[0], win[1], win[2], n,
             n ? (double)turns / n : 0, ahead ? 100 * kept / ahead : 0, n ? (double)margin / n : 0);
    check(nm, n && n == games && (games < 100 || abs(win[0] - win[1]) <= games * 25 / 100));
}

int main(int argc, char **argv)
{
    static const sp_game G = {
        .id = "tidepools", .max_plies = TIDE_MAX, .opening = 0, .reset = reset, .actor = actor,
        .result = result, .random_move = random_move, .script = tidepools_show,
    };
    static const sp_pair P[] = {
        {AI_EASY, SP_RANDOM, 100, 85},
        {AI_MEDIUM, AI_EASY, 200, 80},
        {AI_HARD, AI_EASY, 100, 90},
        {AI_HARD, AI_MEDIUM, 200, 75},
    };
    int full = 0, jobs = 8;
    for (int i = 1; i < argc; i++) {
        full |= !strcmp(argv[i], "--full");
        if (!strcmp(argv[i], "-j") && i + 1 < argc) jobs = atoi(argv[i + 1]);
    }
    if (jobs < 1) jobs = 1;
    const bot *b = bot_find("tidepools");
    char mv0[BOT_MOVE_CAP];
    check("registered: bot_find(\"tidepools\")", b && b->think && b->play == tidepools_show);
    if (!b) return 1;
    for (int l = AI_EASY; l <= AI_HARD; l++) {
        reset();
        check("the opening: a move the game takes", b->think(0, l, mv0, sizeof mv0) && tidepools_show(mv0));
    }
    reset();
    check("not the seat to move: no move", !b->think(1, AI_HARD, mv0, sizeof mv0));
    ai_cancel();
    double t0 = ai_now_ms();
    check("cancelled: no move, at once", !b->think(0, AI_HARD, mv0, sizeof mv0) && ai_now_ms() - t0 < 50);
    ai_cancel_clear();
    int took = 0, tried = 0;                    /* the last move of a table: hard takes the win when there is one */
    ai_rng r;
    ai_seed(&r, 9);
    for (int k = 0; k < 400; k++) {
        beach = k % TIDE_BEACHES;
        reset();
        char m[BOT_MOVE_CAP];
        while (T.ply < T.b.turns - 1 && random_move(&r, m, sizeof m)) tidepools_show(m);
        int side = actor(), mv[TIDE_MOVES], n = tide_moves(&T.b, tide_now(&T), mv), can = 0;
        for (int i = 0; i < n; i++) {
            tide_pos p = *tide_now(&T);
            tide_make(&T.b, &p, mv[i]);
            can |= tide_lead(&p) == side;
        }
        if (!can) continue;
        tried++;
        took += b->think(side, AI_HARD, m, sizeof m) && tidepools_show(m) && result() == side;
    }
    char nm[100];
    snprintf(nm, sizeof nm, "a win with the last move: hard takes %d of %d", took, tried);
    check(nm, tried > 100 && took == tried);
    for (beach = 0; beach < TIDE_BEACHES; beach++)
        for (int t = tables = 0; t < TIDE_TABLES; t++)
            for (int l = AI_MEDIUM; l <= AI_HARD; l++) balance(b, l, t, l == AI_MEDIUM ? 200 : full ? 110 : 3, jobs);
    if (fails) return 1;
    int bad = 0;
    for (beach = 0; beach < TIDE_BEACHES; beach++) {
        printf("-- beach %d\n", beach);
        bad |= sp_run(&G, P, (int)(sizeof P / sizeof P[0]), argc, argv);
    }
    return bad;
}
