/*
 * Yoté's bot (src/games/yote_bot.c): its registry entry, the start at every level, positions (two men taken for nothing,
 * the second man chosen well, a man in danger saved), the levels' work, people more or less careful against easy and
 * medium, hard against itself (neither side of the opening may win much more than the other), then self-play at every level (tests/ai_selfplay.h). Headless: this file plays the
 * screen's part (yote_live(), yote_show()). --full for all the games, -j n for n at once.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_strategy.h"

#include "games/yote.h"

static yotgame T;                               /* the "screen's" game: the bot reads it */
const yotgame *yote_live(void) { return &T; }
int yote_show(const char *move)                 /* one move, or nothing */
{
    int ply = T.ply;
    if (yot_script(&T, move) && T.ply == ply + 1) return 1;
    T.ply = ply;
    return 0;
}

static void reset(void) { yot_new(&T); }
static int actor(void) { return yot_pos(&T)->side; }
static int result(void) { return yot_over(yot_pos(&T)) - 1; }

/* a player who knows the rules only: a man down or a step at random, a jump half the times there is one */
static int random_move(ai_rng *r, char *m, int cap)
{
    yotmove l[YOT_MAX_MOVES];
    int n = yot_legal(yot_pos(&T), l);
    if (!n || cap < 5) return 0;
    yotmove pick = l[ai_rand_n(r, n)];
    for (int i = 0; i < n; i++)
        if (l[i].kind == YOT_JUMP && ai_rand_n(r, 2)) pick = l[i];
    yot_name(pick, m);
    return 1;
}

static int choose(int level, ai_stats *s)
{
    yotmove m;
    return yob_choose(yot_pos(&T), level, 5, &m, s);
}

/* a position from a picture: rows from the top (y 5) down, 'o' pebbles, 'x' sticks */
static void setup(const char *rows[YOT_H], int hand0, int hand1, int side)
{
    yot_new(&T);
    yotpos *p = &T.pos[0];
    for (int h = 0; h < YOT_N; h++) {
        char c = rows[YOT_H - 1 - h / YOT_W][h % YOT_W];
        if (c != '.') p->men[c == 'x'] |= 1u << h;
    }
    p->hand[0] = (uint8_t)hand0;
    p->hand[1] = (uint8_t)hand1;
    p->side = (uint8_t)side;
}

/* a person: jumps when they can; else, `looks` times in a hundred, a move after which nobody can jump over them, if
 * there is one; the second man any of them */
static yotmove person(const yotpos *p, int looks, ai_rng *r)
{
    yotmove l[YOT_MAX_MOVES], m = {0};
    int n = yot_legal(p, l), look = ai_rand_n(r, 100) < looks, best = -1;
    for (int i = 0; i < n; i++) {
        yotpos q = *p;
        yot_make(&q, l[i]);
        int v = ai_rand_n(r, 100) + (l[i].kind == YOT_JUMP ? 1000 : 0) + (look && !yot_victims(&q, !p->side) ? 500 : 0);
        if (v > best) { best = v; m = l[i]; }
    }
    return m;
}

/* in a hundred games, those that person wins against `level` (a draw: half of one), first in one of two */
static int share(int looks, int level, int games)
{
    int won = 0;
    for (int k = 0; k < games; k++) {
        ai_rng r;
        ai_seed(&r, 500 + (uint64_t)k);
        reset();
        yotpos p = *yot_pos(&T);
        while (yot_over(&p) == YOT_PLAY) {
            yotmove m = {0};
            if (p.side == (k & 1)) m = person(&p, looks, &r);
            else yob_choose(&p, level, ai_rand(&r), &m, NULL);
            yot_make(&p, m);
        }
        int o = yot_over(&p);
        won += o == YOT_DRAW ? 1 : o == ((k & 1) ? YOT_WIN1 : YOT_WIN0) ? 2 : 0;
    }
    return (50 * won + games / 2) / games;
}

/* the first player's share of hard against hard, each game its own two first men */
static void balance(int games, int jobs)
{
    int first = 0, draws = 0, plies = 0, seen = 0, fd[2], in[2];
    if (pipe(fd)) return;
    fflush(stdout);
    for (int w = 0; w < jobs; w++)
        if (!fork()) {
            for (int k = w; k < games; k += jobs) {
                ai_rng r;
                ai_seed(&r, 900 + (uint64_t)k);
                reset();
                while (result() < 0) {
                    char m[BOT_MOVE_CAP] = "";
                    if (T.ply < 2) random_move(&r, m, sizeof m);
                    else snprintf(m, sizeof m, "%s", (ai_set_seed(ai_mix((uint64_t)k, (uint64_t)T.ply)),
                                                      st_move("yote", actor(), AI_HARD)));
                    if (!yote_show(m)) _exit(1);
                }
                int out[2] = {result(), T.ply};
                if (write(fd[1], out, sizeof out) < 0) _exit(1);
            }
            _exit(0);
        }
    close(fd[1]);
    while (read(fd[0], in, sizeof in) == (ssize_t)sizeof in) {
        seen++;
        first += in[0] == 0 ? 2 : in[0] == 2;
        draws += in[0] == 2;
        plies += in[1];
    }
    close(fd[0]);
    while (wait(NULL) > 0) {}
    char nm[160];
    snprintf(nm, sizeof nm, "hard against hard: the first player scores %.1f of %d (%d draws, %d moves a game)", first / 2.0,
             seen, draws, seen ? plies / seen : 0);
    st_check(nm, seen == games && (games < 40 || (first >= games * 70 / 100 && first <= games * 130 / 100)));
}

int main(int argc, char **argv)
{
    static const sp_game G = {
        .id = "yote", .max_plies = YOT_MAX_PLY, .opening = 2, .reset = reset, .actor = actor, .result = result,
        .random_move = random_move, .script = yote_show,
    };
    int jobs = (int)sysconf(_SC_NPROCESSORS_ONLN);
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "-j")) jobs = atoi(argv[i + 1]);
    jobs = jobs < 1 ? 1 : jobs > 16 ? 16 : jobs;
    st_basics("yote", &G, yote_show, 2);
    {
        static const char *pos[YOT_H] = {"x.....", "......", "..ox..", "......", "...o.x"};
        int all = 1;
        for (int l = AI_EASY; l <= AI_HARD; l++) {
            setup(pos, 6, 6, 0);
            all &= yote_show(st_move("yote", 0, l)) && yot_pos(&T)->taking && yote_show(st_move("yote", 0, l)) &&
                   yot_left(yot_pos(&T), 1) == 7;
        }
        st_check("a jump for nothing: every level takes the two men", all);
    }
    {   /* after the jump, d1 stands under e1's jump (c1 is empty): e1 is the second man */
        static const char *pos[YOT_H] = {"x...x.", "......", "..ox..", "......", "...ox."};
        int all = 1;
        for (int l = AI_MEDIUM; l <= AI_HARD; l++) {
            setup(pos, 6, 6, 0);
            all &= yote_show("c3e3") && !strcmp(st_move("yote", 0, l), "xe1");
        }
        st_check("the second man: the one about to jump", all);
    }
    {   /* no jump there, d3 threatens c3 (b3 empty): after hard's move no jump waits for the sticks */
        static const char *pos[YOT_H] = {"o....x", "......", "..oxx.", "......", "x....o"};
        setup(pos, 6, 6, 0);
        st_check("a man in danger: hard saves it", yote_show(st_move("yote", 0, AI_HARD)) &&
                 !yot_jumpers(yot_pos(&T), 1));
    }
    st_levels(argc, argv, &G, 10, choose);
    static const struct { const char *who; int looks, level, least, most; } W[] = {
        {"a first game (danger seen 60 times in 100) against easy", 60, AI_EASY, 40, 75},
        {"a casual player (85) against easy", 85, AI_EASY, 75, 100},
        {"a casual player (85) against medium", 85, AI_MEDIUM, 10, 40},
        {"a careful player (always) against medium", 100, AI_MEDIUM, 40, 75},
        {"a careful player (always) against hard", 100, AI_HARD, 0, 15},
    };
    for (int i = 0; i < 5; i++) {
        char nm[160];
        int full = st_full(argc, argv), games = W[i].level == AI_HARD ? (full ? 60 : 2) : full ? 1000 : 300;
        int w = share(W[i].looks, W[i].level, games);
        snprintf(nm, sizeof nm, "%s: wins %d in 100 (%d games)", W[i].who, w, games);
        st_check(nm, w >= W[i].least && w <= W[i].most);
    }
    balance(st_full(argc, argv) ? 100 : 6, jobs);
    if (st_fails) return 1;
    static const sp_pair P[] = {
        {AI_EASY, SP_RANDOM, 200, 85},
        {AI_MEDIUM, AI_EASY, 200, 80},
        {AI_HARD, AI_EASY, 60, 95},
        {AI_HARD, AI_MEDIUM, 60, 80},
    };
    return st_run(&G, P, (int)(sizeof P / sizeof P[0]), argc, argv);
}
