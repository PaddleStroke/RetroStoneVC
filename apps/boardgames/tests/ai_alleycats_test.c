/*
 * Midnight Mackerel's bot (src/games/alleycats_bot.c): its registry entry, a plan at every level, the other's plan
 * changed under it (the same move: it never looks), its plans mixed (nothing to read), the cancel, the seats even;
 * then self-play at every level in the three markets (tests/ai_selfplay.h). Headless: this file plays the screen's
 * part (alleycats_live(), alleycats_show()). --full for the 200 games and the targets.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_dice.h"

#include "games/alleycats.h"

static ac_game T;                               /* the "screen's" game: the bot reads it */
static int variant;

const ac_game *alleycats_live(void) { return &T; }
static int one(const char *m) { return ac_script(&T, m); }
int alleycats_show(const char *move) { return one(move); }

static void reset(void) { ac_new(&T, variant); }
static int actor(void) { return ac_turn(&T, 0); }
static int result(void) { return !T.over ? -1 : T.over == 3 ? 2 : T.over - 1; }

static int random_move(ai_rng *r, char *m, int cap)
{
    int q = ac_turn(&T, 0), n = 0;
    uint8_t p[AC_STEPS];
    ac_pos t = T.pos;
    while (n < AC_STEPS) {
        int a = ai_rand_n(r, AC_ACTS);
        if (ac_ghost(&T.map, &t, q, a)) p[n++] = (uint8_t)a;
    }
    if (cap < 5) return 0;
    ac_write(q, p, m);
    return 1;
}

int main(int argc, char **argv)
{
    int full = dice_full(argc, argv), ok = 1;
    char m[BOT_MOVE_CAP], m2[BOT_MOVE_CAP], line[160];
    const bot *b = bot_find("alleycats");
    dice_check("registered: bot_find(\"alleycats\")", b && b->think && b->play == alleycats_show);
    if (!b) return 1;
    ai_rng r;
    ai_seed(&r, 5);
    for (int k = 0; k < 24; k++) {              /* the plan it can't see changed: the same move */
        ac_new(&T, k % AC_VARIANTS);
        for (int i = 0; i < 2 * (k % 5) + 1 && !T.over; i++) ok &= random_move(&r, m, sizeof m) && one(m);
        if (T.over || !T.ready[!ac_turn(&T, 0)]) continue;
        int seat = ac_turn(&T, 0);
        ac_game A = T, B = T;
        for (int i = 0; i < AC_STEPS; i++) B.plan[!seat][i] = B.act[B.n - 1].act[i] = B.plan[!seat][i] == AC_HIDE ? AC_SHOVE : AC_HIDE;
        for (int lv = AI_EASY; lv <= AI_HARD; lv++) {
            T = A;
            ai_set_seed(7 + (uint64_t)k);
            ok &= b->think(seat, lv, m, sizeof m);
            T = B;
            ai_set_seed(7 + (uint64_t)k);
            ok &= b->think(seat, lv, m2, sizeof m2) && !strcmp(m, m2) && one(m2);
        }
    }
    dice_check("the other's plan changed: the same move (it never looks)", ok);
    for (int lv = AI_MEDIUM; lv <= AI_HARD; lv++) {   /* the same market, again and again */
        char seen[40][BOT_MOVE_CAP];
        int n[40] = {0}, kinds = 0, most = 0;
        ac_new(&T, AC_MARKET);
        one("aUuu bDhh");
        for (int k = 0; k < 40; k++) {
            int i = 0;
            ai_set_seed(1000 + (uint64_t)k);
            b->think(0, lv, m, sizeof m);
            while (i < kinds && strcmp(seen[i], m)) i++;
            if (i == kinds) strcpy(seen[kinds++], m);
            most = ++n[i] > most ? n[i] : most;
        }
        snprintf(line, sizeof line, "%s mixes: %d different plans in the same market, the commonest %d%%", sp_name(lv), kinds,
                 100 * most / 40);
        dice_check(line, kinds >= 4 && most <= 24);
    }
    ac_new(&T, AC_MARKET);
    ai_cancel();
    ok = !b->think(0, AI_HARD, m, sizeof m);
    ai_cancel_clear();
    dice_check("cancelled: no move", ok);
    for (variant = 0; variant < AC_VARIANTS; variant++) {   /* the seats: medium against itself */
        int won[4] = {0}, games = full ? 2000 : 400;
        for (int k = 0; k < games; k++) {
            reset();
            while (!T.over) {
                ai_set_seed(ai_mix((uint64_t)k, (uint64_t)T.n));
                if (!b->think(actor(), AI_MEDIUM, m, sizeof m) || !one(m)) return 1;
            }
            won[T.over]++;
        }
        snprintf(line, sizeof line, "market %d, the seats are even: %d wins and %d, %d drawn", variant, won[1], won[2], won[3]);
        dice_check(line, abs(won[1] - won[2]) < (full ? 160 : 72));
    }
    if (dice_fails) return 1;

    int bad = 0;
    for (variant = 0; variant < AC_VARIANTS; variant++) {
        printf("== market %d\n", variant);
        static const sp_game S = {
            .id = "alleycats", .max_plies = 2 * AC_ROUNDS, .opening = 0, .reset = reset, .actor = actor, .result = result,
            .random_move = random_move, .script = one,
        };
        const sp_pair P[] = {
            {AI_EASY, SP_RANDOM, dice_games(200), 90},
            {AI_MEDIUM, AI_EASY, dice_games(200), 75},
            {AI_HARD, AI_MEDIUM, dice_games(200), 62},
            {AI_HARD, AI_EASY, dice_games(200), 85},
        };
        bad |= sp_run(&S, P, 4, argc, argv);
    }
    return bad;
}
