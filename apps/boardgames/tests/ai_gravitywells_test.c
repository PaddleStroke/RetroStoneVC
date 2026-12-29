/*
 * Crooked Sky's bot (src/games/gravitywells_bot.c): its registry entry, its turns legal at every level and in every
 * kind of sky, the cancel, how often each level hits and how long a round lasts, starting must not decide a round, then
 * self-play (tests/ai_selfplay.h). Headless: this file plays the screen's part (gravitywells_live(),
 * gravitywells_show()). --full for the 200 games.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_selfplay.h"

#include "games/gravitywells.h"

static gw_game T;
static int variant = 1;
static uint32_t seed_of = 1;
const gw_game *gravitywells_live(void) { return &T; }

static int one(const char *s)
{
    gw_move m;
    int n;
    return gw_parse(s, &m, &n) && !s[n] && gw_game_play(&T, m, NULL);
}
int gravitywells_show(const char *move) { return one(move); }

static void reset(void) { gw_game_new(&T, variant, seed_of++); }
static int actor(void) { return T.p.turn; }
static int result(void) { return T.p.status == GW_PLAY ? -1 : T.p.status - GW_WIN0; }

static int random_move(ai_rng *r, char *m, int cap)
{
    gw_move v = {0, (int16_t)ai_rand_n(r, 3600), (int16_t)(1 + ai_rand_n(r, GW_POW))};
    if (gw_moon_turn(&T.p)) {
        v.moon = 1;
        do {
            v.a = (int16_t)ai_rand_n(r, GW_W * 10);
            v.b = (int16_t)ai_rand_n(r, GW_H * 10);
        } while (!gw_moon_ok(&T.p.sky, v.a, v.b));
    }
    gw_name(v, m, cap);
    return 1;
}

static int fails;
static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fails += !ok;
}

/* a level against itself, round by round: who wins them, how long they last, how often a probe hits */
static void rounds(const bot *b, int level, int games, int jobs)
{
    int fd[2], n = 0, first = 0, second = 0, void_ = 0, own = 0, plies = 0, longest = 0, shots = 0, at[4] = {0};
    if (pipe(fd)) return;
    fflush(stdout);
    for (int w = 0; w < jobs; w++)
        if (!fork()) {
            for (int k = w; k < games; k += jobs) {
                gw_game_new(&T, k % GW_VARIANTS, 900 + (uint32_t)k);
                while (T.p.status == GW_PLAY) {
                    char m[BOT_MOVE_CAP] = "";
                    gw_pos q = T.p;
                    ai_set_seed(ai_mix(9000 + (uint64_t)k, (uint64_t)T.ply));
                    if (!b->think(actor(), level, m, sizeof m) || !one(m)) _exit(1);
                    if (T.p.round == q.round) continue;
                    int who = T.p.won[0] > q.won[0] ? 0 : T.p.won[1] > q.won[1] ? 1 : -1;
                    int o[4] = {who < 0 ? 2 : who != q.first, q.ply + 1, who >= 0 && who != q.turn, 0};
                    if (write(fd[1], o, sizeof o) != sizeof o) _exit(1);
                }
            }
            _exit(0);
        }
    close(fd[1]);
    int o[4];
    while (read(fd[0], o, sizeof o) == sizeof o) {
        n++;
        first += o[0] == 0;
        second += o[0] == 1;
        void_ += o[0] == 2;
        plies += o[1];
        shots += o[1] - o[1] / GW_CYCLE;
        own += o[2];
        if (o[1] > longest) longest = o[1];
        at[o[1] <= 4 ? 0 : o[1] <= 10 ? 1 : o[1] <= 20 ? 2 : 3]++;
    }
    while (wait(NULL) > 0) {}
    close(fd[0]);
    if (!n) { check("rounds played", 0); return; }
    printf("     %s against itself: %d rounds, %.1f turns each (at most %d; to 4: %d%%, to 10: %d%%, to 20: %d%%), a hit in "
           "%.1f probes; the starter wins %d, the other %d, nobody %d; own station hit %d\n", sp_name(level), n,
           (double)plies / n, longest, 100 * at[0] / n, 100 * at[1] / n, 100 * at[2] / n, (double)shots / n, first, second, void_, own);
    char name[80];
    snprintf(name, sizeof name, "%s: starting does not decide a round", sp_name(level));
    check(name, 100 * first >= 38 * n && 100 * first <= 62 * n);
}

int main(int argc, char **argv)
{
    char name[160];
    int full = 0, jobs = (int)sysconf(_SC_NPROCESSORS_ONLN);
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--full")) full = 1;
        else if (!strcmp(argv[i], "-j") && i + 1 < argc) jobs = atoi(argv[i + 1]);
    }
    if (jobs < 1) jobs = 1;
    const bot *b = bot_find("gravitywells");
    check("registered: bot_find(\"gravitywells\")", b && b->think && b->play == gravitywells_show);
    if (fails) return 1;
    for (int l = AI_EASY; l <= AI_HARD; l++) {
        int ok = 1;
        double worst = 0;
        for (variant = 0; variant < GW_VARIANTS; variant++) {
            reset();
            for (int k = 0; k < 11 && T.p.status == GW_PLAY; k++) {
                char m[BOT_MOVE_CAP] = "";
                ai_set_seed(ai_mix(31, (uint64_t)k));
                double t0 = ai_now_ms();
                int got = b->think(T.p.turn, l, m, sizeof m);
                if (ai_now_ms() - t0 > worst) worst = ai_now_ms() - t0;
                ok &= got && one(m);
            }
        }
        snprintf(name, sizeof name, "%s: legal turns in every kind of sky (worst %.0f ms)", sp_name(l), worst);
        check(name, ok);
    }
    variant = 1;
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
    for (int l = AI_EASY; l <= AI_HARD; l++) rounds(b, l, full ? 200 : 14, jobs);
    if (fails) return 1;
    static const sp_game G = {
        .id = "gravitywells", .max_plies = GW_HIST + 1, .opening = 0, .reset = reset, .actor = actor, .result = result,
        .random_move = random_move, .script = one,
    };
    static const sp_pair Pp[] = {
        {AI_EASY, SP_RANDOM, 200, 85},
        {AI_MEDIUM, AI_EASY, 1000, 75},          /* about 79; the skies differ from run to run, 200 games swing by 4 or 5 */
        {AI_HARD, AI_MEDIUM, 200, 72},
        {AI_HARD, AI_EASY, 200, 88},
    };
    return sp_run(&G, Pp, (int)(sizeof Pp / sizeof Pp[0]), argc, argv);
}
