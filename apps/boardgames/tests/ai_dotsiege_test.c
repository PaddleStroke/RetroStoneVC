/*
 * Dot Siege's bot (src/games/dotsiege_bot.c): its registry entry, its own fast board held against the rules, the dots
 * it must take, save and see coming, when it stops, then self-play at every level on the three sheets
 * (tests/ai_selfplay.h), and hard against itself: neither side of the opening may win much more than the other.
 * Headless: this file plays the screen's part (dotsiege_live(), dotsiege_show()). --full for all the games.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_selfplay.h"

#include "games/dotsiege.h"

static const int SIZE[3][2] = {{9, 12}, {10, 14}, {12, 16}};
static ds_game T;                               /* the "screen's" game: the bot reads it */
static int size = 1;
const ds_game *dotsiege_live(void) { return &T; }
int dotsiege_show(const char *move)
{
    int ply = T.ply;
    if (!ds_script(&T, move)) { T.ply = ply; return 0; }
    return T.ply > ply;
}

static void reset(void) { ds_new(&T, SIZE[size][0], SIZE[size][1]); }
static int actor(void) { return ds_now(&T)->side; }
static int result(void) { return ds_now(&T)->over ? ds_winner(ds_now(&T)) : -1; }

static int random_move(ai_rng *r, char *m, int cap)
{
    const ds_pos *p = ds_now(&T);
    int f[DS_PTS], n = 0;
    (void)cap;
    for (int i = 0; i < DS_PTS; i++)
        if (ds_free(p, i)) f[n++] = i;
    if (!n) return 0;
    ds_name(f[ai_rand_n(r, n)], m);
    return 1;
}

static int fails;
static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fails += !ok;
}

/* a sheet drawn as text, its top row first: o player 0, x player 1, . free */
static void sheet(const char *s, int w, int h, int side)
{
    ds_blank(&T.pos[0], w, h);
    T.ply = 0;
    for (int y = h - 1; y >= 0; y--)
        for (int x = 0; x < w; x++, s++) T.pos[0].dot[DS_PT(x, y)] = *s == 'o' ? 1 : *s == 'x' ? 2 : 0;
    T.pos[0].side = (uint8_t)side;
}

static int plays(const bot *b, int level, const char *a, const char *or)
{
    char m[BOT_MOVE_CAP] = "";
    ai_set_seed(9);
    int ok = b->think(actor(), level, m, sizeof m) && (!strcmp(m, a) || !strcmp(m, or));
    if (!ok) printf("     it played %s, not %s\n", m, a);
    return ok;
}

/* the first seat's share of hard against hard (each its own seeds): a fair opening */
static void balance(const bot *b, int games, int jobs)
{
    if (!games) return;
    int first = 0, plies = 0, seen = 0, dots = 0, stopped = 0, fd[2];
    if (pipe(fd)) return;
    fflush(stdout);
    for (int w = 0; w < jobs; w++)
        if (!fork()) {
            for (int k = w; k < games; k += jobs) {
                reset();
                char m[BOT_MOVE_CAP];
                while (result() < 0) {
                    ai_set_seed(ai_mix(77 + (uint64_t)k, (uint64_t)T.ply));
                    if (!b->think(actor(), AI_HARD, m, sizeof m) || !dotsiege_show(m)) break;
                }
                int out[4] = {result(), T.ply, ds_now(&T)->took[0] + ds_now(&T)->took[1], ds_now(&T)->stops == 2};
                if (write(fd[1], out, sizeof out) < 0) _exit(1);
            }
            _exit(0);
        }
    close(fd[1]);
    int in[4];
    while (read(fd[0], in, sizeof in) == (ssize_t)sizeof in) {
        seen++;
        first += in[0] == 0;
        plies += in[1];
        dots += in[2];
        stopped += in[3];
    }
    close(fd[0]);
    while (wait(NULL) > 0) {}
    if (!seen) { check("hard against hard: no game", 0); return; }
    char nm[200];
    snprintf(nm, sizeof nm, "%d x %d, hard against hard: the first player wins %d of %d (%d moves, %d dots "
             "taken a game; %d ended by two stops)", SIZE[size][0], SIZE[size][1], first, seen, plies / seen,
             dots / seen, stopped);
    check(nm, seen == games && (games < 40 || (first >= games * 30 / 100 && first <= games * 70 / 100)));
}

int main(int argc, char **argv)
{
    const bot *b = bot_find("dotsiege");
    int full = 0, jobs = (int)sysconf(_SC_NPROCESSORS_ONLN);
    for (int i = 1; i < argc; i++) {
        full |= !strcmp(argv[i], "--full");
        if (!strcmp(argv[i], "-j") && i + 1 < argc) jobs = atoi(argv[i + 1]);
    }
    if (jobs < 1) jobs = 1;
    check("registered: bot_find(\"dotsiege\")", b && b->think && b->play == dotsiege_show);
    if (!b) return 1;
    char m[BOT_MOVE_CAP];
    reset();
    check("not the seat to move: no move", !b->think(1, AI_HARD, m, sizeof m));
    {   /* its fast board, over random games */
        ai_rng r;
        ai_seed(&r, 3);
        int ok = 1, dots = 0;
        for (int k = 0; k < 120; k++) {
            size = k % 3;
            reset();
            while (result() < 0 && random_move(&r, m, sizeof m)) {
                int len, pt = ds_point(ds_now(&T), m, &len);
                ds_play(&T, pt, NULL);
                if (!(++dots % 7) || result() >= 0) ok &= dsb_same(&T);
            }
        }
        char nm[100];
        snprintf(nm, sizeof nm, "its own board agrees with the rules (%d dots)", dots);
        check(nm, ok);
    }
    for (int l = AI_MEDIUM; l <= AI_HARD; l++) {
        sheet("........" "........" "...oo..." "..oxxo.." "..oxxo.." "...o...." "........" "........", 8, 8, 0);
        check("four dots to take: it takes them", plays(b, l, "e3", ""));
        if (l < AI_HARD) continue;              /* (medium misses some of these) */
        T.pos[0].side = 1;
        check("the same to save: it blocks", plays(b, l, "e3", ""));
        sheet("........" "........" "..o.o..." ".ox.xo.." "........" "........" "........" "........", 8, 8, 0);
        check("one dot makes two shuts: it sees it", plays(b, l, "d5", ""));
    }
    {
        sheet("....." ".oxx." "oxoox" ".oxx." ".....", 5, 5, 0);
        T.pos[0].stops = 1;
        T.pos[0].took[0] = 1;
        check("ahead, the other has stopped: it stops", plays(b, AI_HARD, "stop", ""));
    }
    for (size = 0; size < 3; size++) balance(b, full ? 60 : size ? 0 : 2, jobs);
    if (fails) return 1;

    static const sp_game G = {
        .id = "dotsiege", .max_plies = DS_MAX_PLY, .opening = 2, .reset = reset, .actor = actor,
        .result = result, .random_move = random_move, .script = dotsiege_show,
    };
    static const sp_pair P[3][4] = {            /* fewer games on the larger sheets: hard takes its time there */
        {{AI_EASY, SP_RANDOM, 60, 85}, {AI_MEDIUM, AI_EASY, 100, 75}, {AI_HARD, AI_EASY, 40, 90},
         {AI_HARD, AI_MEDIUM, 80, 70}},
        {{AI_EASY, SP_RANDOM, 40, 85}, {AI_MEDIUM, AI_EASY, 40, 75}, {AI_HARD, AI_EASY, 20, 90},
         {AI_HARD, AI_MEDIUM, 20, 70}},
        {{AI_HARD, AI_EASY, 20, 90}, {AI_EASY, SP_RANDOM, 20, 85}, {AI_MEDIUM, AI_EASY, 20, 75},
         {AI_HARD, AI_MEDIUM, 20, 70}},
    };
    int bad = 0;
    for (size = 0; size < 3; size++) {
        printf("-- %d x %d points\n", SIZE[size][0], SIZE[size][1]);
        bad |= sp_run(&G, P[size], full || size < 2 ? 4 : 1, argc, argv);
    }
    return bad;
}
