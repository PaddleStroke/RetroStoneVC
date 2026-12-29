/*
 * Petri Duel's bot (src/games/petriduel_bot.c): its own dish held against the rules on random games, its registry entry,
 * the start at every level, a win it must take and one it must stop, a person who only looks at the next step against
 * each level, medium and hard against themselves on the ready-made starts (neither side of the opening may win much more
 * than the other), then self-play at every level on the three dishes (tests/ai_selfplay.h). Headless: this file plays the
 * screen's part (petriduel_live(), petriduel_show()). --full for all the games.
 *   --search DISH FROM TO   candidates for petriduel_starts.h: random starts number FROM to TO, those whose first player
 *                           wins 44 to 56 of a hundred games of a shallow hard, and 37 to 67 in 100 of a deeper one,
 *                           printed as lines of the table
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_strategy.h"

#include "games/petriduel.h"

int pdb_agrees(const petri_pos *p);
int pdb_choose(const petri_pos *p, int level, uint64_t seed, long nodes, int look, ai_stats *stats);

static petri_game T;                               /* the "screen's" game: the bot reads it */
static int dish = 1, deal;
const petri_game *petriduel_live(void) { return &T; }
int petriduel_show(const char *move) { return !strchr(move, ' ') && T.ply < PETRI_LAST && petri_script(&T, move); }

static void reset(void) { petri_new(&T, dish, deal++ % PETRI_STARTS); }
static int actor(void) { return petri_now(&T)->side; }
static int result(void) { return petri_now(&T)->won; }

static int random_move(ai_rng *r, char *m, int cap)
{
    int f[PETRI_CELLS], n = 0;
    for (int c = 0; c < PETRI_CELLS; c++)
        if (petri_can(petri_now(&T), c)) f[n++] = c;
    if (!n || cap < 5) return 0;
    petri_name(petri_now(&T), f[ai_rand_n(r, n)], m);
    return 1;
}

static int choose(int level, ai_stats *s) { return pdb_choose(petri_now(&T), level, 5, 0, 0, s); }

/* games played out by two choosers, in `jobs` processes: who won (kind 0: hard at `nodes` against itself, two loose
 * plies first; 1: a person who looks at `look` places in a hundred against `level`); returns the share, in 100, won by
 * the first player (kind 0) or the person (kind 1) */
static int share(int kind, const petri_pos *from, int level, int look, long nodes, int games, int jobs, int *plies)
{
    int fd[2], won = 0, seen = 0, in[2];
    *plies = 0;
    if (pipe(fd)) return -1;
    fflush(stdout);
    for (int w = 0; w < jobs; w++)
        if (!fork()) {
            for (int k = w; k < games; k += jobs) {
                petri_game g;
                petri_new(&g, dish, k / 2);
                petri_pos p = from ? *from : g.pos[0];
                while (p.won < 0) {
                    uint64_t seed = ai_mix(1000 + (uint64_t)k, p.ply);
                    int person = kind && p.side == (k & 1);
                    petri_make(&p, person || (!kind && p.ply < 2) ? pdb_choose(&p, 0, seed, 0, look, NULL)
                                                               : pdb_choose(&p, level, seed, nodes, 0, NULL), NULL);
                }
                int out[2] = {kind ? p.won == (k & 1) : p.won == 0, p.ply};
                if (write(fd[1], out, sizeof out) < 0) _exit(1);
            }
            _exit(0);
        }
    close(fd[1]);
    while (read(fd[0], in, sizeof in) == (ssize_t)sizeof in) {
        seen++;
        won += in[0];
        *plies += in[1];
    }
    close(fd[0]);
    while (wait(NULL) > 0) {}
    if (seen != games) return -1;
    *plies /= seen;
    return (100 * won + seen / 2) / seen;
}

static void search(int from, int to, int jobs)
{
    for (int n = from; n < to; n++) {
        ai_rng r;
        ai_seed(&r, 7000 + 1000 * (uint64_t)dish + (uint64_t)n);
        uint8_t s[PETRI_SOWN + 1];
        petri_pos p;
        int k = 0, tries = 0, plies;
        petri_blank(&p, dish);
        while (k <= PETRI_SOWN && tries++ < 5000) {    /* a clump in player 0's half, one more by player 1's */
            int c = !k ? ai_rand_n(&r, PETRI_CELLS) : s[ai_rand_n(&r, PETRI_SOWN < k ? PETRI_SOWN : k)];
            if (k == PETRI_SOWN) c = PETRI_CELLS - 1 - c;
            if (k) c += PETRI_STEP[ai_rand_n(&r, 6)];
            if (p.c[c] != PETRI_FREE || (k == PETRI_SOWN ? PETRI_R(c) <= PETRI_RADIUS : PETRI_R(c) >= PETRI_RADIUS)) continue;
            p.c[c] = PETRI_P0;
            if (k < PETRI_SOWN) p.c[PETRI_CELLS - 1 - c] = PETRI_P1;
            s[k++] = (uint8_t)c;
        }
        if (k <= PETRI_SOWN) continue;
        petri_lay(&p, dish, s);
        int f = share(0, &p, AI_HARD, 50, 3000, 24, jobs, &plies);
        if (f < 37 || f > 63) continue;
        f = share(0, &p, AI_HARD, 50, 4000, 100, jobs, &plies);
        if (f < 44 || f > 56) continue;
        int deep = share(0, &p, AI_HARD, 50, 30000, 24, jobs, &plies);   /* (a start leans otherwise when both see far) */
        if (deep < 37 || deep > 67) continue;
        printf("        {%d, %d, %d, %d, %d},   /* %d: %d and %d in 100, %d turns */\n", s[0], s[1], s[2], s[3], s[4], n, f,
               deep, plies);
        fflush(stdout);
    }
}

/* the places where the side to move of p wins at once, in w[] */
static int wins(const petri_pos *p, int *w)
{
    int n = 0;
    for (int c = 0; c < PETRI_CELLS; c++) {
        petri_pos q = *p;
        if (petri_make(&q, c, NULL) && q.won == p->side) w[n++] = c;
    }
    return n;
}

/* positions of random and of careful games: its own dish plays them as the rules do; hard takes a win when there is
 * one, and gives none away when it need not */
static void positions(void)
{
    int ok = 1, seen = 0, takes = 0, took = 0, risks = 0, kept = 0, w[PETRI_CELLS];
    for (int k = 0; k < 60; k++) {
        ai_rng r;
        ai_seed(&r, 300 + (uint64_t)k);
        dish = k % PETRI_DISHES;
        reset();
        petri_pos p = *petri_now(&T);
        while (p.won < 0) {
            ok &= pdb_agrees(&p);
            seen++;
            if (p.ply > 7 && wins(&p, w)) {
                if (takes < 25) {
                    petri_pos q = p;
                    petri_make(&q, pdb_choose(&p, AI_HARD, 1, 20000, 0, NULL), NULL);
                    takes++;
                    took += q.won == p.side;
                }
            } else if (p.ply > 7 && risks < 25) {   /* some answers lose at once, some do not */
                int bad = 0, good = 0;
                for (int c = 0; c < PETRI_CELLS; c++) {
                    petri_pos q = p;
                    if (!petri_make(&q, c, NULL)) continue;
                    if (q.won < 0 && !wins(&q, w)) good++;
                    else bad++;
                }
                if (good && bad > 3) {
                    petri_pos q = p;
                    petri_make(&q, pdb_choose(&p, AI_HARD, 1, 20000, 0, NULL), NULL);
                    risks++;
                    kept += q.won < 0 && !wins(&q, w);
                }
            }
            petri_make(&p, pdb_choose(&p, 0, (uint64_t)k * 100 + p.ply, 0, k % 4 ? 60 : 2, NULL), NULL);
        }
    }
    char nm[160];
    snprintf(nm, sizeof nm, "its own dish agrees with the rules (%d positions)", seen);
    st_check(nm, ok && seen > 1000);
    snprintf(nm, sizeof nm, "a win at once: hard takes it (%d of %d)", took, takes);
    st_check(nm, took == takes && takes > 10);
    snprintf(nm, sizeof nm, "a win for the other to stop: hard stops it (%d of %d)", kept, risks);
    st_check(nm, kept == risks && risks > 10);
    dish = 1;
}

int main(int argc, char **argv)
{
    int full = st_full(argc, argv), jobs = (int)sysconf(_SC_NPROCESSORS_ONLN), plies;
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "-j") && i + 1 < argc) jobs = atoi(argv[i + 1]);
    if (jobs < 1) jobs = 1;
    for (int i = 1; i + 3 < argc; i++)
        if (!strcmp(argv[i], "--search")) {
            dish = atoi(argv[i + 1]);
            search(atoi(argv[i + 2]), atoi(argv[i + 3]), jobs);
            return 0;
        }
    static const sp_game G = {
        .id = "petriduel", .max_plies = PETRI_LAST, .opening = 2, .reset = reset, .actor = actor,
        .result = result, .random_move = random_move, .script = petriduel_show,
    };
    char nm[160];
    st_basics("petriduel", &G, petriduel_show, 2);
    positions();
    /* a person: they look at one place in eight (in a hurry), or at every place, and never at the answer */
    static const struct { const char *who; int look, level, least, most; } P[4] = {
        {"a person in a hurry against easy", 12, AI_EASY, 50, 85},
        {"a person in a hurry against medium", 12, AI_MEDIUM, 5, 40},
        {"a person who tries every place against medium", 100, AI_MEDIUM, 25, 60},
        {"a person who tries every place against hard", 100, AI_HARD, 0, 12},
    };
    for (int i = 0; i < 4; i++) {
        int n = P[i].level == AI_HARD ? full ? 60 : 12 : 200;
        int s = share(1, NULL, P[i].level, P[i].look, full ? 0 : 20000, n, jobs, &plies);
        snprintf(nm, sizeof nm, "%s wins %d games in 100 (%d turns)", P[i].who, s, plies);
        st_check(nm, s >= P[i].least && s <= P[i].most);
    }
    for (dish = 0; dish < PETRI_DISHES; dish++) {  /* a fair opening: close at medium, about what people see; hard sees
                                                 * so far that a start leans to one side or the other with its depth */
        int s = share(0, NULL, AI_MEDIUM, 50, 0, 1000, jobs, &plies);
        snprintf(nm, sizeof nm, "dish %d: medium against medium, the first player wins %d in 100 (%d turns)", dish, s, plies);
        st_check(nm, s >= 43 && s <= 57 && plies >= 12 && plies <= 40);
        s = share(0, NULL, AI_HARD, 50, full ? 0 : 3000, 100, jobs, &plies);
        snprintf(nm, sizeof nm, "dish %d: hard against hard, the first player wins %d in 100 (%d turns)", dish, s, plies);
        st_check(nm, s >= 28 && s <= 72 && plies >= 12 && plies <= 40);
    }
    dish = 1;
    st_levels(argc, argv, &G, 6, choose);
    if (st_fails) return 1;
    static const sp_pair PAIRS[] = {
        {AI_EASY, SP_RANDOM, 200, 65}, {AI_MEDIUM, AI_EASY, 200, 70}, {AI_HARD, AI_MEDIUM, 60, 85},
        {AI_HARD, AI_EASY, 40, 95},
    };
    int bad = 0;
    for (dish = 0; dish < PETRI_DISHES; dish++) {
        printf("-- dish %d\n", dish);
        bad |= st_run(&G, PAIRS, 4, argc, argv);
    }
    return bad;
}
