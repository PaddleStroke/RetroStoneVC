/*
 * River Bend's bot (src/games/riverbend_bot.c): its registry entry, the opening, the cancel, a win in one move taken,
 * then self-play at every level in the three valleys (tests/ai_selfplay.h), and medium and hard against themselves, a
 * new valley each game: neither the first player nor the second may win much more than the other. Headless: this file
 * plays the screen's part (riverbend_live(), riverbend_show()). --full for the 200 games a pairing.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_selfplay.h"

#include "games/riverbend.h"

static riv_game T;                              /* the "screen's" game: the bot reads it */
static int valley;
static uint32_t deal;                           /* a new valley at each reset */
const riv_game *riverbend_live(void) { return &T; }
int riverbend_show(const char *move)
{
    const char *s = move;
    int m = riv_read(riv_now(&T), &s);
    return m >= 0 && !*s && riv_play(&T, m);
}

static void reset(void) { riv_new(&T, valley, ++deal); }
static int actor(void) { return riv_now(&T)->side; }
static int result(void)
{
    const riv_pos *p = riv_now(&T);
    if (!riv_over(p)) return -1;
    return riv_winner(p);
}

static int random_move(ai_rng *r, char *m, int cap)
{
    int mv[RIV_MOVES], n = riv_moves(riv_now(&T), mv);
    (void)cap;
    if (!n) return 0;
    riv_write(riv_now(&T), mv[ai_rand_n(r, n)], m);
    return 1;
}

static int fails;
static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fails += !ok;
}

/* a level against itself: the first player's share, the draws, how the games go */
static void balance(const bot *b, int level, int games, int jobs)
{
    int fd[2];
    if (pipe(fd)) return;
    fflush(stdout);
    for (int w = 0; w < jobs; w++)
        if (!fork()) {
            for (int k = w; k < games; k += jobs) {
                riv_new(&T, valley, 5000u + (uint32_t)k);
                int turns = 0, last = 0, lead[RIV_PLIES + 1];   /* the lead: how often it changed hands */
                char m[BOT_MOVE_CAP];
                while (result() < 0) {
                    ai_set_seed(ai_mix(77 + (uint64_t)k, (uint64_t)T.ply));
                    if (!b->think(actor(), level, m, sizeof m) || !riverbend_show(m)) _exit(1);
                    const riv_pos *p = riv_now(&T);
                    int d = p->points[0] - p->points[1], s = (d > 0) - (d < 0);
                    if (s && s != last) { turns += last != 0; last = s; }
                    lead[T.ply] = s;
                }
                int r = result(), won = r ? -1 : 1, late = lead[T.ply * 2 / 3 + 1];
                int out[7] = {r, turns, late, late && late == won, abs(riv_now(&T)->points[0] - riv_now(&T)->points[1]),
                              T.ply, riv_now(&T)->points[0] + riv_now(&T)->points[1]};
                if (write(fd[1], out, sizeof out) < 0) _exit(1);
            }
            _exit(0);
        }
    close(fd[1]);
    int in[7], n = 0, win[3] = {0}, turns = 0, ahead = 0, kept = 0, margin = 0, plies = 0, points = 0;
    while (read(fd[0], in, sizeof in) == (ssize_t)sizeof in) {
        n++;
        win[in[0]]++;
        turns += in[1];
        ahead += in[2] != 0;
        kept += in[3];
        margin += in[4];
        plies += in[5];
        points += in[6];
    }
    close(fd[0]);
    while (wait(NULL) > 0) {}
    char nm[240];
    double k = n ? n : 1;
    snprintf(nm, sizeof nm, "valley %d, %s against itself: first %d, second %d of %d; %.1f moves, %.1f points, "
             "the lead changes %.1f times, ahead at two thirds wins %d%%, by %.1f", valley, sp_name(level), win[0],
             win[1], n, plies / k, points / k, turns / k, ahead ? 100 * kept / ahead : 0, margin / k);
    check(nm, n == games && (games < 100 || abs(win[0] - win[1]) <= games * 25 / 100));
}

int main(int argc, char **argv)
{
    static const sp_game S = {
        .id = "riverbend", .max_plies = RIV_PLIES, .opening = 0, .reset = reset, .actor = actor,
        .result = result, .random_move = random_move, .script = riverbend_show,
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
    const bot *b = bot_find("riverbend");
    char mv0[BOT_MOVE_CAP];
    check("registered: bot_find(\"riverbend\")", b && b->think && b->play == riverbend_show);
    if (!b) return 1;
    for (int l = AI_EASY; l <= AI_HARD; l++) {
        reset();
        check("the opening: a move the game takes", b->think(0, l, mv0, sizeof mv0) && riverbend_show(mv0));
    }
    reset();
    check("not the seat to move: no move", !b->think(1, AI_HARD, mv0, sizeof mv0));
    ai_cancel();
    double t0 = ai_now_ms();
    check("cancelled: no move, at once", !b->think(0, AI_HARD, mv0, sizeof mv0) && ai_now_ms() - t0 < 50);
    ai_cancel_clear();
    int took = 0, tried = 0;                    /* a move that ends the game and wins it: hard takes it (or a better) */
    ai_rng r;
    ai_seed(&r, 9);
    for (int k = 0; k < 400; k++) {
        valley = k % RIV_VALLEYS;
        reset();
        char m[BOT_MOVE_CAP];
        for (int won = 0; !won && result() < 0;) {
            int side = actor(), mv[RIV_MOVES], n = riv_moves(riv_now(&T), mv);
            for (int i = 0; i < n; i++) {
                riv_pos p = *riv_now(&T);
                riv_make(&p, mv[i]);
                won |= riv_over(&p) && riv_winner(&p) == side;
            }
            if (won) {
                tried++;
                took += b->think(side, AI_HARD, m, sizeof m) && riverbend_show(m) && result() == side;
            } else if (!random_move(&r, m, sizeof m) || !riverbend_show(m)) break;
        }
    }
    char nm[100];
    snprintf(nm, sizeof nm, "a win in one move: hard takes %d of %d", took, tried);
    check(nm, tried > 100 && took == tried);
    for (valley = 0; valley < RIV_VALLEYS; valley++)
        for (int l = AI_MEDIUM; l <= AI_HARD; l++) balance(b, l, full ? 200 : l == AI_HARD ? 9 : 100, jobs);
    if (fails) return 1;
    int bad = 0;
    for (valley = 0; valley < RIV_VALLEYS; valley++) {
        printf("-- valley %d\n", valley);
        bad |= sp_run(&S, P, (int)(sizeof P / sizeof P[0]), argc, argv);
    }
    return bad;
}
