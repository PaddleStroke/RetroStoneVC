/*
 * Tipping Tide's bot (src/games/lastplank_bot.c): its registry entry, the opening, the cancel, hard taking a win
 * that is there; each level against itself on every plank (the first player may not win much more than the second),
 * then self-play at every level (tests/ai_selfplay.h). Headless: this file plays the screen's part (lastplank_live(),
 * lastplank_show()). --full for the 200 games a pairing.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_selfplay.h"

#include "games/lastplank.h"

static lp_game T;                               /* the "screen's" game: the bot reads it */
static int variant;
static uint32_t deal;                           /* another cargo at each reset */
const lp_game *lastplank_live(void) { return &T; }
int lastplank_show(const char *move)
{
    const char *s = move;
    int m = lp_read(&s);
    return m >= 0 && !*s && lp_play(&T, m);
}

static void reset(void) { lp_new(&T, variant, ++deal); }
static int actor(void) { return lp_now(&T)->side; }
static int result(void) { return lp_result(lp_now(&T)); }

static int random_move(ai_rng *r, char *m, int cap)
{
    int mv[AI_MAX_MOVES], n = lp_moves(lp_now(&T), 1, mv);   /* a dry one while there is one */
    if (!n) n = lp_moves(lp_now(&T), 0, mv);
    if (!n || cap < 4) return 0;
    lp_write(mv[ai_rand_n(r, n)], m);
    return 1;
}

static int fails;
static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fails += !ok;
}

/* a level against itself, on some cores; got: the first player's wins, the second's, drawn, the wet ends, the lead
 * changing hands */
static int alone(const bot *b, int level, int games, int jobs, int got[5])
{
    int fd[2];
    if (pipe(fd)) return 0;
    fflush(stdout);
    for (int w = 0; w < jobs; w++)
        if (!fork()) {
            for (int k = w; k < games; k += jobs) {
                char m[BOT_MOVE_CAP];
                int turns = 0, lead = 0;
                lp_new(&T, variant, 5000u + (uint32_t)k);
                while (result() < 0) {
                    ai_set_seed(ai_mix(77 + (uint64_t)k, (uint64_t)T.ply));
                    if (!b->think(actor(), level, m, sizeof m) || !lastplank_show(m)) _exit(1);
                    int d = lp_score(lp_now(&T), 0) - lp_score(lp_now(&T), 1), s = d > 0 ? 1 : d < 0 ? -1 : lead;
                    turns += lead && s != lead;
                    lead = s;
                }
                int out[3] = {result(), lp_now(&T)->wet >= 0, turns};
                if (write(fd[1], out, sizeof out) < 0) _exit(1);
            }
            _exit(0);
        }
    close(fd[1]);
    int in[3], n = 0;
    memset(got, 0, 5 * sizeof got[0]);
    while (read(fd[0], in, sizeof in) == (ssize_t)sizeof in) {
        n++;
        got[in[0]]++;
        got[3] += in[1];
        got[4] += in[2];
    }
    close(fd[0]);
    while (wait(NULL) > 0) {}
    return n == games;
}

int main(int argc, char **argv)
{
    static const sp_game G = {
        .id = "lastplank", .max_plies = LP_MAX, .opening = 0, .reset = reset, .actor = actor,
        .result = result, .random_move = random_move, .script = lastplank_show,
    };
    static const sp_pair P[] = {
        {AI_EASY, SP_RANDOM, 1000, 57},        /* (it means 60 to 62 on the odd crews: 200 games are luck) */
        {AI_MEDIUM, AI_EASY, 200, 65},
        {AI_HARD, AI_EASY, 200, 76},          /* (80 to 85 on the short plank, 90 and more on the others) */
        {AI_HARD, AI_MEDIUM, 200, 75},
    };
    int full = 0, jobs = 3;
    for (int i = 1; i < argc; i++) {
        full |= !strcmp(argv[i], "--full");
        if (!strcmp(argv[i], "-j") && i + 1 < argc) jobs = atoi(argv[i + 1]);
    }
    if (jobs < 1) jobs = 1;
    const bot *b = bot_find("lastplank");
    char m[BOT_MOVE_CAP], nm[200];
    check("registered: bot_find(\"lastplank\")", b && b->think && b->play == lastplank_show);
    if (!b) return 1;
    for (int l = AI_EASY; l <= AI_HARD; l++) {
        reset();
        check("the opening: a move the game takes", b->think(0, l, m, sizeof m) && lastplank_show(m));
    }
    reset();
    check("not the seat to move: no move", !b->think(1, AI_HARD, m, sizeof m));
    ai_cancel();
    double t0 = ai_now_ms();
    check("cancelled: no move, at once", !b->think(0, AI_HARD, m, sizeof m) && ai_now_ms() - t0 < 50);
    ai_cancel_clear();
    int won = 0, tried = 0;                     /* a move that leaves the other one no dry answer wins: hard finds one */
    ai_rng r;
    ai_seed(&r, 9);
    for (int k = 0; k < 3000; k++) {
        variant = k % LP_VARIANTS;
        reset();
        for (int i = 4 + ai_rand_n(&r, 5); i > 0 && result() < 0 && random_move(&r, m, sizeof m); i--) lastplank_show(m);
        int mv[AI_MAX_MOVES], rest[AI_MAX_MOVES], n = result() < 0 ? lp_moves(lp_now(&T), 1, mv) : 0, wins = 0;
        for (int i = 0; i < n; i++) {
            lp_pos p = *lp_now(&T);
            lp_make(&p, mv[i]);
            wins += lp_result(&p) < 0 && !lp_moves(&p, 1, rest);
        }
        if (!wins || wins * 3 > n) continue;
        tried++;
        ai_set_seed((uint64_t)k);
        if (!b->think(actor(), AI_HARD, m, sizeof m) || !lastplank_show(m)) continue;
        won += result() < 0 ? !lp_moves(lp_now(&T), 1, rest) : 0;
    }
    snprintf(nm, sizeof nm, "hard leaves no dry answer when it can: %d of %d", won, tried);
    check(nm, tried > 40 && won * 100 >= tried * 97);
    for (variant = 0; variant < LP_VARIANTS; variant++)
        for (int l = AI_EASY; l <= AI_HARD; l++) {
            int got[5], n = l == AI_HARD ? full ? 600 : 24 : 600, ok = alone(b, l, n, jobs, got);
            int pct = 100 * got[0] / (got[0] + got[1] ? got[0] + got[1] : 1);
            snprintf(nm, sizeof nm, "plank %d, %s against itself: the first player wins %d%% (%d, %d, drawn %d); wet %d%%; "
                     "the lead changes %.1f times", variant, sp_name(l), pct, got[0], got[1], got[2], 100 * got[3] / n,
                     (double)got[4] / n);
            check(nm, ok && (n < 100 || (pct >= (l == AI_EASY ? 28 : 38) && pct <= 62)));
        }
    if (fails) return 1;
    int bad = 0;
    for (variant = 0; variant < LP_VARIANTS; variant++) {
        printf("-- plank %d\n", variant);
        bad |= sp_run(&G, P, (int)(sizeof P / sizeof P[0]), argc, argv);
    }
    return bad;
}
