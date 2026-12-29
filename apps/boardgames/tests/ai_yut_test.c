/*
 * Yut's bot (src/games/yut_bot.c): its table of the turns still needed, its registry entry, the throw it makes
 * ("roll"), captures and the last man home, the cancel, whole games of three and four, then self-play at every level
 * (tests/ai_selfplay.h) for two players and for teams of two, and what the first throw is worth. Headless: this file
 * plays the screen's part (yut_live(), yut_show(): "roll" throws sticks of its own, from the session's seed the
 * harness sets before each think, so every game repeats). --full for the long runs.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_selfplay.h"

#include "games/yut.h"

int yub_choose(const ypos *p, int level, uint64_t seed, ai_stats *stats);

static ygame T;                                 /* the "screen's" game: the bot reads it */
static int NP = 2, BACK;
const ygame *yut_live(void) { return &T; }

static int sticks(ai_rng *r)
{
    int m = 0;
    for (int i = 0; i < 4; i++) m |= (ai_rand_n(r, 5) < 3) << i;
    return yu_value(m, BACK);
}

static int one(const char *m)
{
    if (!strcmp(m, "roll")) {                   /* sticks from the session's seed and the throws so far */
        ai_rng r;
        ai_seed(&r, ai_mix(ai_session_seed(), T.pos.throws));
        return yu_throw(&T, sticks(&r));
    }
    return yu_script(&T, m);
}
int yut_show(const char *move) { return one(move); }

static void reset(void) { yu_new(&T, NP, BACK); }
static int actor(void) { return T.pos.turn; }
static int result(void) { return T.pos.winner < 0 ? -1 : T.pos.winner & 1; }

static int random_move(ai_rng *r, char *m, int cap)
{
    if (cap < 4) return 0;
    if (T.pos.phase == YU_THROW) {
        int v = sticks(r);
        snprintf(m, (size_t)cap, "%c", v == YU_BACK ? '-' : '0' + v);
        return 1;
    }
    for (int k = 0; k < 1000; k++) {
        int man = ai_rand_n(r, YU_MEN), v = ai_rand_n(r, YU_THROWS);
        if (yu_dest(&T.pos, man, v) < 0) continue;
        snprintf(m, (size_t)cap, "%c%c", 'a' + man, v == YU_BACK ? '-' : '0' + v);
        return 1;
    }
    return 0;
}

static int fails;
static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fails += !ok;
}

/* a game of these levels, a seat each; the winner */
static int game_of(const bot *b, const int *lv, uint64_t seed, int *plies)
{
    reset();
    for (int ply = 0; ply < 4000; ply++) {
        if (T.pos.phase == YU_OVER) { *plies += ply; return T.pos.winner; }
        char m[BOT_MOVE_CAP] = "";
        ai_set_seed(ai_mix(seed, (uint64_t)ply));
        if (!b->think(T.pos.turn, lv[T.pos.turn], m, sizeof m) || !one(m)) return -1;
    }
    return -1;
}

static int best_is(int players, int turn, const int at[3][4], const char *throws, const char *want)
{
    int all = 1;
    for (int lv = AI_MEDIUM; lv <= AI_HARD; lv++) {
        yu_new(&T, players, BACK);
        for (int s = 0; s < 3; s++)
            for (int i = 0; i < YU_MEN; i++) T.pos.at[s][i] = (uint8_t)at[s][i];
        T.pos.turn = (uint8_t)turn;
        yu_script(&T, throws);
        char m[BOT_MOVE_CAP] = "";
        int ok = bot_find("yut")->think(turn, lv, m, sizeof m) && !strcmp(m, want);
        if (!ok) printf("     %s plays %s, not %s\n", sp_name(lv), m, want);
        all &= ok;
    }
    return all;
}

int main(int argc, char **argv)
{
    int full = 0;
    for (int i = 1; i < argc; i++) full |= !strcmp(argv[i], "--full");
    const bot *b = bot_find("yut");
    check("registered: bot_find(\"yut\")", b && b->think && b->play == yut_show);
    if (!b) return 1;
    {   /* the bot's table: a man alone, thrown home; its odds worked out again by playing it */
        ai_rng r;
        ai_seed(&r, 3);
        double sum = 0;
        for (int g = 0; g < 40000; g++) {
            int at = 0, slant = 0;
            while (at != YU_HOME) {
                int v = sticks(&r);
                at = yu_walk(at, slant, v, &slant, NULL, NULL);
                sum += v < 4;                   /* a 4 or a 5: a turn for nothing */
            }
        }
        printf("     a man alone: %.2f turns from the start (the bot's table: 6.20)\n", sum / 40000);
        check("the table of the turns still needed", sum / 40000 > 6.1 && sum / 40000 < 6.3);
    }
    {
        char m[BOT_MOVE_CAP] = "";
        reset();
        check("a throw to make: \"roll\"", b->think(0, AI_HARD, m, sizeof m) && !strcmp(m, "roll"));
        check("not the seat to move: no move", !b->think(1, AI_HARD, m, sizeof m));
        static const int take[3][4] = {{6, 12, 0, 0}, {15, 15, 0, 0}, {0}}, last[3][4] = {{30, 30, 30, 19}, {29, 30, 30, 30}, {0}},
                         corner[3][4] = {{3, 6, 0, 0}, {0}, {0}};
        check("medium and hard send a stack back", best_is(2, 0, take, "3", "b3"));
        check("the last man home", best_is(2, 0, last, "2", "d2"));
        check("the short cut", best_is(2, 0, corner, "2", "a2"));
        reset();
        yu_script(&T, "1 a1 1 b1 2");
        ai_cancel();
        double t0 = ai_now_ms();
        int ok = b->think(T.pos.turn, AI_HARD, m, sizeof m);
        check("cancelled: no move, at once", !ok && ai_now_ms() - t0 < 50);
        ai_cancel_clear();
    }
    {   /* three players: each level beats two easier ones more often than one in three */
        int n = full ? 600 : 30, plies = 0, bad = 0;
        NP = 3;
        for (int top = AI_MEDIUM; top <= AI_HARD; top++) {
            int won = 0, k = top == AI_HARD ? n / 2 : n;
            for (int g = 0; g < k; g++) {
                int lv[3] = {top - 1, top - 1, top - 1};
                lv[g % 3] = top;
                BACK = g & 1;
                int w = game_of(b, lv, (uint64_t)(g + 1000 * top), &plies);
                bad += w < 0;
                won += w == g % 3;
            }
            printf("     three players: %s against two %s: %d%% of %d games\n", sp_name(top), sp_name(top - 1),
                   100 * won / k, k);
            if (full) check("  more than its third", 100 * won / k > 36);
        }
        check("three players: every game ends", !bad);
        BACK = 0;
    }
    {   /* the first throw's worth: medium against itself */
        int n = full ? 4000 : 400, first = 0, plies = 0, lv[4] = {AI_MEDIUM, AI_MEDIUM, AI_MEDIUM, AI_MEDIUM};
        NP = 2;
        for (int g = 0; g < n; g++) first += game_of(b, lv, (uint64_t)(g + 90000), &plies) == 0;
        printf("     the first player wins %.1f%% of %d games (%d throws and moves a game)\n", 100.0 * first / n, n,
               plies / n);
        check("neither side of the first throw wins much more", first > 0.44 * n && first < 0.60 * n);
    }
    if (fails) return 1;
    int bad = 0;
    for (int i = 0; i < 2; i++) {
        NP = i ? 4 : 2;
        BACK = i;
        printf("== %d players%s\n", NP, BACK ? ", with the step back" : "");
        const sp_game Y = {
            .id = "yut", .max_plies = YU_MAX_EVENTS - 2, .opening = 0, .reset = reset, .actor = actor,
            .result = result, .random_move = random_move, .script = one,
        };
        const sp_pair P[] = {
            {AI_EASY, SP_RANDOM, 400, 60},
            {AI_MEDIUM, AI_EASY, 400, 56},
            {AI_HARD, AI_EASY, 400, 60},
            {AI_HARD, AI_MEDIUM, 400, 52},
        };
        bad |= sp_run(&Y, P, (int)(sizeof P / sizeof P[0]), argc, argv);
    }
    return bad;
}
