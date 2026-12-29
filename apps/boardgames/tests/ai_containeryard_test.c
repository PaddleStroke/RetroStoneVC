/*
 * Container Yard's bot (src/games/containeryard_bot.c): its registry entry, the opening, the cancel, that it never
 * looks at the other player's orders, that it fills an order it can fill; each level against itself in every shift (the
 * first player may not win much more than the second), then self-play at every level (tests/ai_selfplay.h). Headless:
 * this file plays the screen's part (containeryard_live(), containeryard_show()). --full for 200 games a pairing.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_selfplay.h"

#include "games/containeryard.h"

static cy_game T;                               /* the "screen's" game: the bot reads it */
static int variant;
static uint32_t deal;                           /* another yard at each reset */
const cy_game *containeryard_live(void) { return &T; }
int containeryard_show(const char *move)
{
    const char *s = move;
    int m = cy_read(&s);
    return m >= 0 && !*s && cy_play(&T, m);
}

static void reset(void) { cy_new(&T, variant, ++deal); }
static int actor(void) { return cy_now(&T)->side; }
static int result(void) { return cy_result(cy_now(&T)); }

static int random_move(ai_rng *r, char *m, int cap)
{
    int mv[64], n = cy_moves(cy_now(&T), mv);
    if (!n || cap < 4) return 0;
    cy_write(mv[ai_rand_n(r, n)], m);
    return 1;
}

static int fails;
static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fails += !ok;
}

/* a level against itself, on some cores; got: the first player's wins, the second's, drawn, the turns, the games that
 * saw the last ship, those won by the player who filled the second order */
static int alone(const bot *b, int level, int games, int jobs, int got[6])
{
    int fd[2];
    if (pipe(fd)) return 0;
    fflush(stdout);
    for (int w = 0; w < jobs; w++)
        if (!fork()) {
            for (int k = w; k < games; k += jobs) {
                char m[BOT_MOVE_CAP];
                int first = -1;
                cy_new(&T, variant, 5000u + (uint32_t)k);
                while (result() < 0) {
                    ai_set_seed(ai_mix(77 + (uint64_t)k, (uint64_t)T.ply));
                    if (!b->think(actor(), level, m, sizeof m) || !containeryard_show(m)) _exit(1);
                    if (first < 0 && cy_now(&T)->won[0] + cy_now(&T)->won[1]) first = cy_now(&T)->won[1] > 0;
                }
                int out[4] = {result(), cy_now(&T)->turn, cy_now(&T)->sailed == cy_shift_of(variant)->ships,
                              first >= 0 && result() == !first};
                if (write(fd[1], out, sizeof out) < 0) _exit(1);
            }
            _exit(0);
        }
    close(fd[1]);
    int in[4], n = 0;
    memset(got, 0, 6 * sizeof got[0]);
    while (read(fd[0], in, sizeof in) == (ssize_t)sizeof in) {
        n++;
        got[in[0]]++;
        for (int i = 1; i < 4; i++) got[2 + i] += in[i];
    }
    close(fd[0]);
    while (wait(NULL) > 0) {}
    return n == games;
}

int main(int argc, char **argv)
{
    static const sp_game G = {
        .id = "containeryard", .max_plies = CY_MAX, .opening = 0, .reset = reset, .actor = actor,
        .result = result, .random_move = random_move, .script = containeryard_show,
    };
    static const sp_pair P[] = {
        {AI_EASY, SP_RANDOM, 200, 90},
        {AI_MEDIUM, AI_EASY, 200, 57},
        {AI_HARD, AI_EASY, 200, 64},
        {AI_HARD, AI_MEDIUM, 200, 57},
    };
    int full = 0, jobs = 3;
    for (int i = 1; i < argc; i++) {
        full |= !strcmp(argv[i], "--full");
        if (!strcmp(argv[i], "-j") && i + 1 < argc) jobs = atoi(argv[i + 1]);
    }
    if (jobs < 1) jobs = 1;
    const bot *b = bot_find("containeryard");
    char m[BOT_MOVE_CAP], m2[BOT_MOVE_CAP], nm[200];
    check("registered: bot_find(\"containeryard\")", b && b->think && b->play == containeryard_show);
    if (!b) return 1;
    variant = 1;
    for (int l = AI_EASY; l <= AI_HARD; l++) {
        reset();
        check("the opening: a move the game takes", b->think(0, l, m, sizeof m) && containeryard_show(m));
    }
    reset();
    check("not the seat to move: no move", !b->think(1, AI_HARD, m, sizeof m));
    ai_cancel();
    double t0 = ai_now_ms();
    check("cancelled: no move, at once", !b->think(0, AI_HARD, m, sizeof m) && ai_now_ms() - t0 < 50);
    ai_cancel_clear();
    ai_rng r;
    ai_seed(&r, 9);
    int same = 0, asked = 0, won = 0, could = 0;
    for (int k = 0; k < 60; k++) {
        variant = k % CY_VARIANTS;
        reset();
        for (int i = 1 + ai_rand_n(&r, 24); i > 0 && result() < 0 && random_move(&r, m, sizeof m); i--)
            containeryard_show(m);
        if (result() >= 0) continue;
        int me = actor(), mv[64], n = cy_moves(cy_now(&T), mv), fill = 0;
        for (int i = 0; i < n; i++) {
            cy_pos p = *cy_now(&T);
            cy_make(&p, mv[i], NULL);
            fill |= p.won[me] > cy_now(&T)->won[me];
        }
        ai_set_seed((uint64_t)k);
        if (!b->think(me, AI_HARD, m, sizeof m)) continue;
        for (int i = 0; i <= T.ply; i++) {      /* the other side's orders changed behind its back: the same move */
            T.pos[i].order[!me][0] = T.pos[i].deck[!me][10];
            T.pos[i].order[!me][1] = T.pos[i].deck[!me][11];
        }
        asked++;
        same += b->think(me, AI_HARD, m2, sizeof m2) && !strcmp(m, m2);
        if (!fill) continue;
        could++;
        int had = cy_now(&T)->won[me];
        containeryard_show(m);
        if (result() < 0 && actor() == me && cy_now(&T)->won[me] == had && b->think(me, AI_HARD, m, sizeof m))
            containeryard_show(m);
        won += cy_now(&T)->won[me] > had;
    }
    snprintf(nm, sizeof nm, "it never sees the other side's orders: %d of %d", same, asked);
    check(nm, asked > 35 && same == asked);
    snprintf(nm, sizeof nm, "hard fills an order when it can: %d of %d", won, could);
    check(nm, could > 2 && won * 10 >= could * 9);
    for (variant = 0; variant < CY_VARIANTS; variant++)
        for (int l = AI_EASY; l <= AI_HARD; l++) {
            int got[6], n = l == AI_HARD ? full ? 600 : 6 : full ? 600 : 150, ok = alone(b, l, n, jobs, got);
            int pct = 100 * got[0] / (got[0] + got[1] ? got[0] + got[1] : 1);
            snprintf(nm, sizeof nm, "shift %d, %s against itself: the first player wins %d%% (%d, %d, drawn %d); %.1f turns, "
                     "to the last ship %d%%, won from behind %d%%", variant, sp_name(l), pct, got[0], got[1], got[2],
                     (double)got[3] / n, 100 * got[4] / n, 100 * got[5] / n);
            check(nm, ok && (n < 100 || (pct >= 41 && pct <= 59)));
        }
    if (fails) return 1;
    int bad = 0;
    for (variant = 0; variant < CY_VARIANTS; variant++) {
        printf("-- shift %d\n", variant);
        bad |= sp_run(&G, P, (int)(sizeof P / sizeof P[0]), argc, argv);
    }
    return bad;
}
