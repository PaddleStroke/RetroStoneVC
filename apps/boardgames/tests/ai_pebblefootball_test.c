/*
 * Pebble Football's bot (src/games/pebblefootball_bot.c): its registry entry, the goals it must see and the ones it must
 * stop, a whole turn a move, then self-play at every level on the three beaches (tests/ai_selfplay.h), and hard against
 * itself: neither side of the opening may win much more than the other. Headless: this file plays the screen's part
 * (pebblefootball_live(), pebblefootball_show()). --full for all the games, -j n for n at once.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_selfplay.h"

#include "games/pebblefootball.h"

static const int SIZE[3][2] = {{9, 13}, {11, 17}, {15, 19}};
static pb_game T;                               /* the "screen's" game: the bot reads it */
static int size;
const pb_game *pebblefootball_live(void) { return &T; }
int pebblefootball_show(const char *move)       /* one whole turn, or nothing */
{
    int ply = T.ply, turns = pb_now(&T)->turns;
    if (pb_script(&T, move) && T.ply > ply && pb_now(&T)->turns == turns + 1) return 1;
    T.ply = ply;
    return 0;
}

static uint32_t throw_seed;                     /* each game its own kick-off, the same in every run */
static void reset(void) { pb_new(&T, SIZE[size][0], SIZE[size][1], throw_seed ? throw_seed : 1); }
static void empty(void) { pb_new(&T, SIZE[size][0], SIZE[size][1], 0); }
static int actor(void) { return pb_now(&T)->side; }
static int result(void) { return pb_now(&T)->over - 1; }

/* a player who knows the rules only: a pebble near the ball, or some hops */
static int random_move(ai_rng *r, char *m, int cap)
{
    pb_pos p = *pb_now(&T);
    int n = 0;
    (void)cap;
    if (pb_can_hop(&p) && ai_rand_n(r, 3) == 0) {
        int side = p.side;
        while (!p.over && p.side == side && n < 60) {
            int d = ai_rand_n(r, 8);
            if (p.hops && pb_can_stop(&p) && ai_rand_n(r, 3) == 0) d = PB_STOP;
            if (d == PB_STOP ? pb_stop(&p) : pb_hop(&p, d)) pb_name(d, m + n++);
        }
        return n;
    }
    for (int tries = 0; tries < 10000; tries++) {
        int x = PB_X(p.ball) + ai_rand_n(r, 7) - 3, y = PB_Y(p.ball) + ai_rand_n(r, 7) - 3;
        if (x < 0 || y < 0 || x >= p.w || y >= p.h || !pb_can_lay(&p, PB_PT(x, y))) continue;
        pb_name(PB_LAID + PB_PT(x, y), m);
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

static int shot(const pb_pos *p)                /* the hops to a goal in this turn, 0: none */
{
    static pb_place l[PB_CELLS];
    int n = pb_reach(p, l, PB_CELLS);
    for (int i = 0; i < n; i++)
        if (pb_line(p, l[i].pt) == !p->side) return l[i].hops;
    return 0;
}

/* the first seat's share of hard against hard (each its own seeds): a fair opening */
static void balance(const bot *b, int games, int jobs)
{
    int first = 0, turns = 0, goals = 0, seen = 0, fd[2], in[3];
    if (pipe(fd)) return;
    fflush(stdout);
    for (int w = 0; w < jobs; w++)
        if (!fork()) {
            for (int k = w; k < games; k += jobs) {
                char m[BOT_MOVE_CAP];
                throw_seed = 400 + (uint32_t)k;
                reset();
                for (int n = 0; result() < 0; n++) {
                    ai_set_seed(ai_mix(77 + (uint64_t)k, (uint64_t)n));
                    if (!b->think(actor(), AI_HARD, m, sizeof m)) break;
                    if (!pebblefootball_show(m)) break;
                }
                const pb_pos *p = pb_now(&T);
                int out[3] = {result(), p->turns, pb_line(p, p->ball) >= 0};
                if (write(fd[1], out, sizeof out) < 0) _exit(1);
            }
            _exit(0);
        }
    close(fd[1]);
    while (read(fd[0], in, sizeof in) == (ssize_t)sizeof in) {
        seen += in[0] >= 0;
        first += in[0] == 0 ? 2 : in[0] == 2;
        turns += in[1];
        goals += in[2];
    }
    close(fd[0]);
    while (wait(NULL) > 0) {}
    char nm[160];
    snprintf(nm, sizeof nm, "%d x %d, hard against hard: the first player scores %.1f of %d (%d turns a game, %d end with a goal)",
             SIZE[size][0], SIZE[size][1], first / 2.0, seen, seen ? turns / seen : 0, goals);
    check(nm, seen == games && (games < 40 || (first >= games * 60 / 100 && first <= games * 140 / 100)));
}

int main(int argc, char **argv)
{
    const bot *b = bot_find("pebblefootball");
    int full = 0, jobs = (int)sysconf(_SC_NPROCESSORS_ONLN);
    for (int i = 1; i < argc; i++) {
        full |= !strcmp(argv[i], "--full");
        if (!strcmp(argv[i], "-j") && i + 1 < argc) jobs = atoi(argv[i + 1]);
    }
    jobs = jobs < 1 ? 1 : jobs > 16 ? 16 : jobs;
    check("registered: bot_find(\"pebblefootball\")", b && b->think && b->play == pebblefootball_show);
    if (!b) return 1;
    char m[BOT_MOVE_CAP];
    reset();
    check("not the seat to move: no move", !b->think(1, AI_HARD, m, sizeof m));
    for (int l = AI_EASY; l <= AI_HARD; l++) {
        empty();
        pb_script(&T, "e8 a1 e9 a2 e10 a3 e11 a4 e12 a5");
        check("one hop from the goal: every level scores", b->think(0, l, m, sizeof m) && pebblefootball_show(m) &&
              result() == 0);
    }
    {   /* positions of random games: a run to the goal is taken; the other's is stopped whenever a turn can */
        ai_rng r;
        ai_seed(&r, 5);
        int shots = 0, good = 0, longest = 0, threats = 0, stopped = 0;
        for (int k = 0; k < 3000 && (shots < 150 || threats < 60); k++) {
            size = k % 3;
            throw_seed = 1 + (uint32_t)k;
            reset();
            while (result() < 0) {
                int side = actor(), n = shot(pb_now(&T));
                if (n >= 2 && shots < 150) {
                    shots++;
                    good += b->think(side, AI_HARD, m, sizeof m) && pebblefootball_show(m) && result() == side;
                    if (n > longest) longest = n;
                    break;
                }
                pb_pos p = *pb_now(&T);
                p.side ^= 1;
                if (!n && threats < 60 && shot(&p)) {
                    int can = 0;                /* any pebble that stops it */
                    for (int c = 0; c < PB_CELLS && !can; c++) {
                        pb_pos q = *pb_now(&T);
                        can = pb_lay(&q, c) && !q.over && !shot(&q);
                    }
                    if (can) {
                        threats++;
                        stopped += b->think(side, AI_HARD, m, sizeof m) && pebblefootball_show(m) &&
                                   (result() == side || (result() < 0 && !shot(pb_now(&T))));
                        break;
                    }
                }
                if (!random_move(&r, m, sizeof m) || !pebblefootball_show(m)) break;
            }
        }
        char nm[120];
        snprintf(nm, sizeof nm, "a run to the goal is there: hard scores in %d of %d (up to %d hops)", good, shots, longest);
        check(nm, shots >= 100 && good == shots);
        snprintf(nm, sizeof nm, "the other would score next: hard stops it in %d of %d", stopped, threats);
        check(nm, threats >= 30 && stopped == threats);
    }
    static const int FULL[3] = {100, 60, 40};   /* long games (about 40, 100 and 140 turns): the short run plays few */
    for (size = 0; size < (full ? 3 : 2); size++) balance(b, full ? FULL[size] : size ? 1 : 3, jobs);
    if (fails) return 1;

    static const sp_game G = {
        .id = "pebblefootball", .max_plies = PB_MAX_TURNS, .opening = 2, .reset = reset, .actor = actor,
        .result = result, .random_move = random_move, .script = pebblefootball_show,
    };
    static const sp_pair P[] = {
        {AI_EASY, SP_RANDOM, 100, 85},
        {AI_MEDIUM, AI_EASY, 200, 75},
        {AI_HARD, AI_EASY, 100, 90},
        {AI_HARD, AI_MEDIUM, 200, 75},
    };
    int bad = 0;
    for (size = 0; size < 3; size++) {
        printf("-- %d x %d points\n", SIZE[size][0], SIZE[size][1]);
        bad |= sp_run(&G, P, (int)(sizeof P / sizeof P[0]), argc, argv);
    }
    return bad;
}
