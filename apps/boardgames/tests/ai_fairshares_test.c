/*
 * Cutlass and Choose's bot (src/games/fairshares_bot.c): its registry entry, what it can't see changed under it (the
 * same move: it never looks), its piles mixed (the box can't be read from them), the cancel; then the scoring's bench,
 * the game's reason to be: the seats even, dividing worth as much as choosing, the piles rarely plainly unequal, the
 * lead still changing in the last round; then self-play at every level in the three games (tests/ai_selfplay.h).
 * Headless: this file plays the screen's part (fairshares_live(), fairshares_show()). --full for the 200 games, the
 * bench's finer measure and the targets.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_dice.h"

#include "games/fairshares.h"

static fs_game T;                               /* the "screen's" game: the bot reads it */
static int variant, pending;

static void deal_now(uint64_t seed)             /* the harness gives reset() no seed: the first move's */
{
    if (pending) fs_new(&T, variant, (uint32_t)(seed ^ seed >> 32));
    pending = 0;
}
const fs_game *fairshares_live(void)
{
    deal_now(ai_session_seed());
    return &T;
}
static int one(const char *m) { return fs_script(&T, m); }
int fairshares_show(const char *move) { return one(move); }

static void reset(void) { pending = 1; }
static int actor(void) { return pending ? 0 : fs_turn(&T); }
static int result(void) { return pending || !T.over ? -1 : T.over - 1; }

static int random_move(ai_rng *r, char *m, int cap)
{
    deal_now(ai_rand(r) | (uint64_t)ai_rand(r) << 32);
    int q = fs_turn(&T), p = 1 + ai_rand_n(r, FS_ALL - 1);
    if (cap < FS_SIX + 2) return 0;
    *m++ = (char)('a' + q);
    for (int i = 0; i < (T.cut ? 1 : FS_SIX); i++) *m++ = (char)('1' + (p >> i & 1));
    *m = 0;
    return 1;
}

/* games of a level against itself. same: one pirate divides every round (the hoards change seats after each share) */
typedef struct { int games, first, turned, close, rounds; } bench;
static bench some(const bot *b, int level, int games, int same, int from, int step)   /* every step-th of them */
{
    bench r = {0};
    char m[BOT_MOVE_CAP];
    for (int k = from; k < games; k += step) {
        fs_new(&T, variant, 40000u + (uint32_t)k);
        int before = 0;
        while (!T.over) {
            int round = T.round, was = fs_score(T.has, 0) - fs_score(T.has, 1);
            ai_set_seed(ai_mix((uint64_t)k, (uint64_t)fs_moves(&T)));
            if (!b->think(fs_turn(&T), level, m, sizeof m) || !one(m)) return r;
            if (T.cut) {                        /* the piles by the points now, the box left out */
                int v[2];
                for (int i = 0; i < 2; i++) {
                    uint8_t h[2][FS_TYPES];
                    memcpy(h, T.has, sizeof h);
                    fs_share(h, fs_six(&T, T.round), T.piles, !fs_divider(&T), i, 0);
                    v[i] = fs_score(h, 0) - fs_score(h, 1);
                }
                r.close += abs(v[0] - v[1]) <= 12, r.rounds++;
            }
            if (T.round > round) {
                if (T.over) before = was;
                else if (same) {
                    uint8_t t[FS_TYPES];
                    memcpy(t, T.has[0], sizeof t), memcpy(T.has[0], T.has[1], sizeof t), memcpy(T.has[1], t, sizeof t);
                }
            }
        }
        int now = fs_score(T.has, 0) - fs_score(T.has, 1);
        r.first += same ? T.over == 2 : T.over == 1;   /* same: the divider, in seat 1 in the last round */
        r.turned += (before > 0 && now < 0) || (before < 0 && now > 0);
        r.games++;
    }
    return r;
}

/* the same, `jobs` at once */
static int jobs;
static bench measure(const bot *b, int level, int games, int same)
{
    bench sum = {0}, *part = mmap(NULL, sizeof *part * (size_t)jobs, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (part == MAP_FAILED) return sum;
    fflush(stdout);
    for (int i = 0; i < jobs; i++) {
        pid_t pid = fork();
        if (pid > 0) continue;
        part[i] = some(b, level, games, same, i, jobs);
        if (!pid) _exit(0);                     /* (no fork: done here) */
    }
    while (wait(NULL) > 0) {}
    for (int i = 0; i < jobs; i++) {
        sum.games += part[i].games, sum.first += part[i].first, sum.turned += part[i].turned;
        sum.close += part[i].close, sum.rounds += part[i].rounds;
    }
    munmap(part, sizeof *part * (size_t)jobs);
    if (sum.games != games) dice_check("a move refused", 0);
    return sum;
}

int main(int argc, char **argv)
{
    int full = dice_full(argc, argv), ok = 1;
    char m[BOT_MOVE_CAP], m2[BOT_MOVE_CAP], line[200];
    const bot *b = bot_find("fairshares");
    dice_check("registered: bot_find(\"fairshares\")", b && b->think && b->play == fairshares_show);
    if (!b) return 1;
    jobs = (int)sysconf(_SC_NPROCESSORS_ONLN);
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "-j")) jobs = atoi(argv[i + 1]);
    if (jobs < 1) jobs = 1;
    ai_rng r;
    ai_seed(&r, 5);
    for (int k = 0; k < 30; k++) {              /* the box and the sack changed: the same move */
        fs_new(&T, k % FS_VARIANTS, (uint32_t)k);
        for (int i = 0; i < k % 7; i++) ok &= random_move(&r, m, sizeof m) && one(m);
        int seat = fs_turn(&T), at = T.round * FS_SIX + FS_SIX - T.cut;   /* the first one it can't see */
        fs_game A = T, B = T;
        for (int i = at, j = T.n - 1; i < j; i++, j--) {
            uint8_t t = B.sack[i];
            B.sack[i] = B.sack[j], B.sack[j] = t;
        }
        for (int lv = AI_EASY; lv <= AI_HARD; lv++) {
            T = A;
            ai_set_seed(7 + (uint64_t)k);
            ok &= b->think(seat, lv, m, sizeof m);
            T = B;
            ai_set_seed(7 + (uint64_t)k);
            ok &= b->think(seat, lv, m2, sizeof m2) && !strcmp(m, m2) && one(m2);
        }
    }
    dice_check("the box and the sack changed: the same move (it never looks)", ok);
    char seen[60][BOT_MOVE_CAP];
    int n[60] = {0}, kinds = 0, most = 0;
    fs_new(&T, FS_USUAL, 21);
    for (int k = 0; k < 60; k++) {
        int i = 0;
        ai_set_seed(1000 + (uint64_t)k);
        b->think(0, AI_HARD, m, sizeof m);
        while (i < kinds && strcmp(seen[i], m)) i++;
        if (i == kinds) strcpy(seen[kinds++], m);
        most = ++n[i] > most ? n[i] : most;
    }
    snprintf(line, sizeof line, "hard mixes: %d different piles of the same six, the commonest %d%%", kinds, 100 * most / 60);
    dice_check(line, kinds >= 4 && most <= 36);
    ai_cancel();
    ok = !b->think(0, AI_HARD, m, sizeof m);
    ai_cancel_clear();
    dice_check("cancelled: no move", ok);

    for (variant = 0; variant < FS_VARIANTS; variant++) {   /* the bench */
        int games = full ? 1500 : 150, slack = full ? 6 : 13;
        bench s = measure(b, AI_HARD, games, 0), d = measure(b, AI_HARD, games, 1), e = measure(b, AI_MEDIUM, 6 * games, 0);
        int first = 100 * s.first / games, always = 100 * d.first / games, mid = 100 * e.first / e.games;
        int turned = 100 * s.turned / games, close = s.rounds ? 100 * s.close / s.rounds : 0;
        snprintf(line, sizeof line, "game %d: first to divide wins %d%% (medium %d%%), always dividing %d%%", variant, first, mid, always);
        dice_check(line, abs(first - 50) <= slack && abs(mid - 50) <= slack && abs(always - 50) <= slack + 3);
        snprintf(line, sizeof line, "game %d: the last round turns %d%% of the games, %d%% of the piles within 6 points", variant, turned, close);
        dice_check(line, turned >= 18 && close >= 70);
    }
    if (dice_fails) return 1;

    int bad = 0;
    for (variant = 0; variant < FS_VARIANTS; variant++) {
        printf("== game %d\n", variant);
        static const sp_game S = {
            .id = "fairshares", .max_plies = 2 * FS_ROUNDS, .opening = 0, .reset = reset, .actor = actor, .result = result,
            .random_move = random_move, .script = one,
        };
        const sp_pair P[] = {
            {AI_EASY, SP_RANDOM, dice_games(200), 70},
            {AI_MEDIUM, AI_EASY, dice_games(1000), 70},   /* (it means 71 to 73: 200 games are luck) */
            {AI_HARD, AI_MEDIUM, dice_games(200), 62},
            {AI_HARD, AI_EASY, dice_games(200), 85},
        };
        bad |= sp_run(&S, P, 4, argc, argv);
    }
    return bad;
}
