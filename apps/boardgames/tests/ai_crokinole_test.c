/*
 * Crokinole's bot (src/games/crokinole_bot.c): its registry entry, its shots legal at every level (two players and
 * four, the three games), the cancel, the open board's hole and a disc to hit, then self-play (tests/ai_selfplay.h):
 * every level against random and against each other, and hard against itself: starting must not decide the game.
 * Headless: this file plays the screen's part (crokinole_live(), crokinole_show()). --full for the 200 games.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_selfplay.h"

#include "games/crokinole.h"

static crk_game T;
static int players = 2, variant = 0;
const crk_game *crokinole_live(void) { return &T; }

static int one(const char *s)
{
    int pos, ang, pow, n;
    if (!crk_parse(s, &pos, &ang, &pow, &n) || s[n]) return 0;
    return crk_play(&T, pos, ang, pow, NULL);
}
int crokinole_show(const char *move) { return one(move); }

static void reset(void) { crk_game_new(&T, variant, players); }
static int actor(void) { return crk_now(&T)->turn; }
static int result(void)
{
    int s = crk_now(&T)->status;
    return s == CRK_PLAY ? -1 : s == CRK_WIN0 ? 0 : s == CRK_WIN1 ? 1 : 2;
}

static int random_move(ai_rng *r, char *m, int cap)
{
    const crk_pos *p = crk_now(&T);
    int pos = crk_free_pos(p, p->turn, ai_rand_n(r, 2001) - 1000), side = crk_side(p, p->turn);
    snprintf(m, (size_t)cap, "%d:%d:%d", pos, (27000 + 36000 - 9000 * side + ai_rand_n(r, 9001) - 4500) % 36000,
             200 + ai_rand_n(r, 700));
    return 1;
}

static int fails;
static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fails += !ok;
}

/* one level against itself: how the side that starts the game does, the points and the twenties of a round */
static void balance(const bot *b, int level, int games, int jobs)
{
    int fd[2], first = 0, second = 0, seen = 0;
    long pts = 0, holed = 0, foul = 0, shots = 0;
    if (pipe(fd)) return;
    fflush(stdout);
    for (int w = 0; w < jobs; w++)
        if (!fork()) {
            for (int k = w; k < games; k += jobs) {
                int o[5] = {0};
                reset();
                while (crk_now(&T)->status == CRK_PLAY) {
                    char m[BOT_MOVE_CAP] = "";
                    ai_set_seed(ai_mix(9000 + (uint64_t)k, (uint64_t)T.ply));
                    if (!b->think(actor(), level, m, sizeof m) || !one(m)) _exit(1);
                    o[3] += crk_now(&T)->foul != CRK_GOOD;
                }
                const crk_pos *p = crk_now(&T);
                o[0] = p->status;
                o[1] = p->total[0] + p->total[1];
                o[2] = p->twenties[0] + p->twenties[1];
                o[4] = T.ply;
                if (write(fd[1], o, sizeof o) != sizeof o) _exit(1);
            }
            _exit(0);
        }
    close(fd[1]);
    int o[5];
    while (read(fd[0], o, sizeof o) == sizeof o) {
        seen++;
        first += o[0] == CRK_WIN0;
        second += o[0] == CRK_WIN1;
        pts += o[1];
        holed += o[2];
        foul += o[3];
        shots += o[4];
    }
    while (wait(NULL) > 0) { }
    close(fd[0]);
    float sides = 2.0f * (float)crk_now(&T)->rounds * (float)seen;
    if (seen)
        printf("     %s against itself: %d games, the starter wins %d, the other %d; a side's round: %.0f points, %.1f "
               "twenties; %.0f%% of the shots lost\n", sp_name(level), seen, first, second, (float)pts / sides,
               (float)holed / sides, 100.0f * (float)foul / (float)shots);
    char name[80];
    snprintf(name, sizeof name, "%s: starting does not decide the game", sp_name(level));
    check(name, seen == games && first * 100 >= 30 * games && first * 100 <= 70 * games);
}

int main(int argc, char **argv)
{
    char name[160];
    int full = 0, jobs = (int)sysconf(_SC_NPROCESSORS_ONLN);
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--full")) full = 1;
        else if (!strcmp(argv[i], "-j") && i + 1 < argc) jobs = atoi(argv[i + 1]);
    }
    const bot *b = bot_find("crokinole");
    check("registered: bot_find(\"crokinole\")", b && b->think && b->play == crokinole_show);
    if (fails) return 1;
    for (players = 2; players <= 4; players += 2)
        for (int l = AI_EASY; l <= AI_HARD; l++) {
            variant = l;
            reset();
            int ok = 1;
            double worst = 0;
            for (int k = 0; k < 20 && crk_now(&T)->status == CRK_PLAY; k++) {
                char m[BOT_MOVE_CAP] = "";
                ai_set_seed(ai_mix(31, (uint64_t)k));
                double t0 = ai_now_ms();
                int got = b->think(crk_now(&T)->turn, l, m, sizeof m);
                if (ai_now_ms() - t0 > worst) worst = ai_now_ms() - t0;
                ok &= got && one(m);
            }
            snprintf(name, sizeof name, "%d players, %s: legal shots (worst %.0f ms)", players, sp_name(l), worst);
            check(name, ok);
        }
    players = 2;
    variant = 0;
    {
        char m[BOT_MOVE_CAP] = "";
        reset();
        check("not the seat to move: no move", !b->think(1, AI_HARD, m, sizeof m));
        ai_cancel();
        double t0 = ai_now_ms();
        int ok = b->think(0, AI_HARD, m, sizeof m);
        ai_cancel_clear();
        check("cancelled: no move, at once", !ok && ai_now_ms() - t0 < 50);
    }
    for (int l = AI_EASY; l <= AI_HARD; l++) {  /* the open board: the hole; one disc there: it must be touched */
        int in = 0, hit = 0;
        for (int k = 0; k < 60; k++) {
            char m[BOT_MOVE_CAP] = "";
            reset();
            ai_set_seed(ai_mix(5, (uint64_t)k));
            in += b->think(0, l, m, sizeof m) && one(m) && crk_holed(crk_now(&T), 0);
            reset();
            one("0:27000:390");
            ai_set_seed(ai_mix(6, (uint64_t)k));
            hit += b->think(1, l, m, sizeof m) && one(m) && crk_now(&T)->foul == CRK_GOOD;
        }
        static const int IN[AI_LEVELS][2] = {{1, 30}, {10, 40}, {22, 54}}, HIT[AI_LEVELS] = {25, 48, 57};
        snprintf(name, sizeof name, "%s: the open hole %d of 60, a disc hit %d of 60", sp_name(l), in, hit);
        check(name, in >= IN[l][0] && in <= IN[l][1] && hit >= HIT[l]);
    }
    balance(b, AI_MEDIUM, full ? 400 : 60, jobs);
    balance(b, AI_HARD, full ? 200 : 40, jobs);
    if (fails) return 1;
    static const sp_game G = {
        .id = "crokinole", .max_plies = CRK_HIST + 1, .opening = 0, .reset = reset, .actor = actor, .result = result,
        .random_move = random_move, .script = one,
    };
    static const sp_pair Pp[] = {
        {AI_EASY, SP_RANDOM, 200, 85},
        {AI_MEDIUM, AI_EASY, 200, 80},
        {AI_HARD, AI_MEDIUM, 200, 75},
        {AI_HARD, AI_EASY, 200, 90},
    };
    return sp_run(&G, Pp, (int)(sizeof Pp / sizeof Pp[0]), argc, argv);
}
