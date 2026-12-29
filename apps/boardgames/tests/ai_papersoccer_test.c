/*
 * Pencil Football's bot (src/games/papersoccer_bot.c): its registry entry, the shots it must see and the traps it must
 * leave, the cancel, then self-play at every level on the three pitches (tests/ai_selfplay.h), and hard against itself:
 * neither side of the opening may win much more than the other. Headless: this file plays the screen's part
 * (papersoccer_live(), papersoccer_show()). --full for the 200 games a pairing.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_selfplay.h"

#include "games/papersoccer.h"

static psc_game T;                               /* the "screen's" game: the bot reads it */
static int size = 1;
const psc_game *papersoccer_live(void) { return &T; }
int papersoccer_show(const char *move)
{
    int ply = T.ply;
    if (!psc_script(&T, move)) { T.ply = ply; return 0; }
    return T.ply > ply;
}

static void reset(void) { psc_new(&T, 6 + 2 * size, 8 + 2 * size); }
static int actor(void) { return psc_now(&T)->side; }
static int result(void) { return psc_now(&T)->over - 1; }

static int random_move(ai_rng *r, char *m, int cap)
{
    const psc_pos *p = psc_now(&T);
    int d[8], n = 0;
    (void)cap;
    for (int i = 0; i < 8; i++)
        if (psc_can(p, i)) d[n++] = i;
    if (!n) return 0;
    m[0] = psc_digit(d[ai_rand_n(r, n)]);
    m[1] = 0;
    return 1;
}

static int fails;
static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fails += !ok;
}

/* the first seat's share of hard against hard (each its own seeds): a fair opening */
static void balance(const bot *b, int games)
{
    int first = 0, turns = 0, lines = 0, seen = 0;
    int fd[2];
    if (pipe(fd)) return;
    int jobs = (int)sysconf(_SC_NPROCESSORS_ONLN);
    jobs = jobs < 1 ? 1 : jobs > 8 ? 8 : jobs;
    fflush(stdout);
    for (int w = 0; w < jobs; w++)
        if (!fork()) {
            for (int k = w; k < games; k += jobs) {
                reset();
                int n = 0;
                char m[BOT_MOVE_CAP];
                for (; result() < 0; n++) {
                    ai_set_seed(ai_mix(77 + (uint64_t)k, (uint64_t)n));
                    if (!b->think(actor(), AI_HARD, m, sizeof m) || !papersoccer_show(m)) break;
                }
                int out[3] = {result(), n, T.ply};
                if (write(fd[1], out, sizeof out) < 0) _exit(1);
            }
            _exit(0);
        }
    close(fd[1]);
    int in[3];
    while (read(fd[0], in, sizeof in) == (ssize_t)sizeof in) {
        seen++;
        first += in[0] == 0;
        turns += in[1];
        lines += in[2];
    }
    close(fd[0]);
    while (wait(NULL) > 0) {}
    if (!seen) { check("hard against hard: no game", 0); return; }
    char nm[160];
    snprintf(nm, sizeof nm, "%d x %d, hard against hard: the first player wins %d of %d (%d turns, %d lines a game)",
             6 + 2 * size, 8 + 2 * size, first, seen, turns / seen, lines / seen);
    /* the opening is not even: about 6 in 10 for the first player on the small pitch, 1 in 3 on 8 x 10, 4 in 10 on 10 x 12 */
    check(nm, seen == games && (games < 40 || (first >= games * 30 / 100 && first <= games * 70 / 100)));
}

int main(int argc, char **argv)
{
    const bot *b = bot_find("papersoccer");
    int full = 0;
    for (int i = 1; i < argc; i++) full |= !strcmp(argv[i], "--full");
    check("registered: bot_find(\"papersoccer\")", b && b->think && b->play == papersoccer_show);
    if (!b) return 1;
    char m[BOT_MOVE_CAP];
    uint8_t dir[PS_POINTS];
    psc_new(&T, 6, 8);
    check("not the seat to move: no move", !b->think(1, AI_HARD, m, sizeof m));
    check("no shot from the kick-off", !psb_shot(psc_now(&T), dir, PS_POINTS));
    psc_script(&T, "8888");                      /* at the mouth: every level scores */
    check("a shot of one line from the mouth", psb_shot(psc_now(&T), dir, PS_POINTS) == 1);
    for (int l = AI_EASY; l <= AI_HARD; l++)
        check("at the mouth, it scores", b->think(0, l, m, sizeof m) && papersoccer_show(m) && result() == 0 &&
              psc_undo(&T));
    {   /* any position of a random game with a run into the goal: the run is legal and scores; hard takes it */
        ai_rng r;
        ai_seed(&r, 5);
        int tried = 0, good = 0, longest = 0;
        for (int k = 0; k < 4000 && tried < 300; k++) {
            size = k % 3;
            reset();
            while (result() < 0) {
                int n = psb_shot(psc_now(&T), dir, BOT_MOVE_CAP - 2), side = actor();
                if (n >= 3) {
                    tried++;
                    good += b->think(side, AI_HARD, m, sizeof m) && papersoccer_show(m) && result() == side;
                    if (n > longest) longest = n;
                    break;
                }
                if (!random_move(&r, m, sizeof m)) break;
                papersoccer_show(m);
            }
        }
        char nm[120];
        snprintf(nm, sizeof nm, "a run into the goal is there: hard scores in %d of %d (up to %d lines)", good, tried,
                 longest);
        check(nm, tried >= 100 && good == tried);
    }
    for (size = 0; size < 3; size++) balance(b, full ? 200 : 2);
    if (fails) return 1;

    static const sp_game G = {
        .id = "papersoccer", .max_plies = PS_MAX_LINES, .opening = 2, .reset = reset, .actor = actor,
        .result = result, .random_move = random_move, .script = papersoccer_show,
    };
    static const sp_pair P[] = {
        {AI_EASY, SP_RANDOM, 100, 85},
        {AI_MEDIUM, AI_EASY, 200, 75},
        {AI_HARD, AI_EASY, 100, 90},
        {AI_HARD, AI_MEDIUM, 200, 70},
    };
    int bad = 0;
    for (size = 0; size < 3; size++) {
        printf("-- %d x %d squares\n", 6 + 2 * size, 8 + 2 * size);
        bad |= sp_run(&G, P, (int)(sizeof P / sizeof P[0]), argc, argv);
    }
    return bad;
}
