/*
 * Attic Auction's bot (src/games/goofspiel_bot.c), two to four players: its registry entry, a bid at every level, the
 * bids face down and the lots to come changed (the same move: it never looks), its bids mixed (nothing to read), the
 * cancel, the sides even; then self-play at every level for two to four players and the three variants
 * (tests/ai_selfplay.h; more than two: the even players one level, the odd ones the other). Headless: this file plays
 * the screen's part (goofspiel_live(), goofspiel_show()). --full for the 200 games and the targets.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_dice.h"

#include "games/goofspiel.h"

static gf_game T;                               /* the "screen's" game: the bot reads it */
static int NP = 2, variant, pending;

static void deal_now(uint64_t seed)             /* the harness gives reset() no seed: the first move's */
{
    if (pending) gf_new(&T, variant, NP, (uint32_t)(seed ^ seed >> 32));
    pending = 0;
}
const gf_game *goofspiel_live(void)
{
    deal_now(ai_session_seed());
    return &T;
}
static int one(const char *m) { return gf_script(&T, m); }
int goofspiel_show(const char *move) { return one(move); }

static void reset(void) { pending = 1; }
static int actor(void) { return pending ? 0 : gf_turn(&T.pos, 0); }
static int result(void) { return pending || !T.pos.over ? -1 : dice_side(gf_winners(&T.pos)); }

static int random_move(ai_rng *r, char *m, int cap)
{
    deal_now(ai_rand(r) | (uint64_t)ai_rand(r) << 32);
    int q = gf_turn(&T.pos, 0), c;
    do c = 1 + ai_rand_n(r, T.pos.n); while (!gf_legal(&T.pos, q, c));
    snprintf(m, (size_t)cap, "%c%d", 'a' + q, c);
    return 1;
}

/* one seat at level a among np - 1 at level b, each seat in its turn: the wins (%; a shared one in part) */
static int alone(int np, int a, int b, int games)
{
    double won = 0;
    char m[BOT_MOVE_CAP];
    for (int g = 0; g < games; g++) {
        gf_new(&T, GF_FULL, np, 9000u + (uint32_t)g);
        while (!T.pos.over) {
            int q = gf_turn(&T.pos, 0);
            ai_set_seed(ai_mix((uint64_t)g, (uint64_t)T.n));
            if (!bot_find("goofspiel")->think(q, q == g % np ? a : b, m, sizeof m) || !one(m)) return -1;
        }
        unsigned w = gf_winners(&T.pos);
        if (w >> g % np & 1) won += 1.0 / __builtin_popcount(w);
    }
    return (int)(100 * won / games);
}

int main(int argc, char **argv)
{
    int full = dice_full(argc, argv), ok = 1;
    char m[BOT_MOVE_CAP], m2[BOT_MOVE_CAP], line[160];
    const bot *b = bot_find("goofspiel");
    dice_check("registered: bot_find(\"goofspiel\")", b && b->think && b->play == goofspiel_show);
    if (!b) return 1;
    for (int k = 0; k < 36; k++) {              /* what it can't see changed: the same bid */
        gf_new(&T, k % 3, 2 + k / 3 % 3, 50 + (uint32_t)k);
        for (int i = 0; i < k % 5 * T.pos.players; i++) one("#");
        gf_game U = T;
        int seat = T.pos.players - 1, last = T.pos.n - 1;
        for (int i = T.pos.round + 1, j = last; i < j; i++, j--) {
            uint8_t t = U.pos.order[i];
            U.pos.order[i] = U.pos.order[j], U.pos.order[j] = t;
        }
        for (int q = 0; q < seat; q++) ok &= gf_play(&U, q, 31 - __builtin_clz(U.pos.hand[q]));
        gf_game V = T;
        for (int lv = AI_EASY; lv <= AI_HARD; lv++) {
            T = V;
            ai_set_seed(7 + (uint64_t)k);
            ok &= b->think(seat, lv, m, sizeof m);
            T = U;
            ai_set_seed(7 + (uint64_t)k);
            ok &= b->think(seat, lv, m2, sizeof m2) && !strcmp(m, m2) && one(m2);
        }
        T = V;
    }
    dice_check("the bids face down and the lots to come changed: the same bid (it never looks)", ok);
    for (int lv = AI_MEDIUM; lv <= AI_HARD; lv++) {   /* the same first lot, again and again */
        int n[GF_CARDS + 1] = {0}, kinds = 0, most = 0, runs = 60;
        gf_new(&T, GF_FULL, 2, 3);
        while (T.pos.lot != 10) gf_new(&T, GF_FULL, 2, ai_mix(3, T.pos.order[1] * 14u + T.pos.order[2]) & 0xffffff);
        for (int k = 0; k < runs; k++) {
            ai_set_seed(1000 + (uint64_t)k);
            b->think(0, lv, m, sizeof m);
            n[atoi(m + 1)]++;
        }
        for (int c = 1; c <= GF_CARDS; c++) kinds += n[c] > 0, most = n[c] > most ? n[c] : most;
        snprintf(line, sizeof line, "%s mixes: %d different bids for the same lot, the commonest %d%%", sp_name(lv), kinds,
                 100 * most / runs);
        dice_check(line, kinds >= 5 && most * 100 <= 45 * runs);
    }
    gf_new(&T, GF_FULL, 2, 4);
    ai_cancel();
    ok = !b->think(0, AI_HARD, m, sizeof m);
    ai_cancel_clear();
    dice_check("cancelled: no move", ok);
    int won[2] = {0};                           /* the seats: medium against itself */
    for (int k = 0; k < 4000; k++) {
        gf_new(&T, GF_FULL, 2, (uint32_t)k);
        while (!T.pos.over) {
            ai_set_seed(ai_mix((uint64_t)k, (uint64_t)T.n));
            if (!b->think(gf_turn(&T.pos, 0), AI_MEDIUM, m, sizeof m) || !one(m)) return 1;
        }
        unsigned w = gf_winners(&T.pos);
        won[0] += w == 1, won[1] += w == 2;
    }
    snprintf(line, sizeof line, "the sides are even: %d wins and %d in 4000", won[0], won[1]);
    dice_check(line, abs(won[0] - won[1]) < 260);
    for (int np = 3; np <= GF_MAXP; np++)       /* a bigger table: one good bidder among weaker ones */
        for (int lv = AI_MEDIUM; lv <= (full ? AI_HARD : AI_MEDIUM); lv++) {
            int pc = alone(np, lv, lv - 1, lv == AI_HARD ? 150 : 600), fair = 100 / np;
            snprintf(line, sizeof line, "%d players, %s alone among %s: wins %d%% (fair %d%%)", np, sp_name(lv),
                     sp_name(lv - 1), pc, fair);
            dice_check(line, pc >= fair + 4);
        }
    if (dice_fails) return 1;

    int bad = 0;
    for (int k = 0; k < 5; k++) {               /* two players: the variants; then three and four */
        variant = k < 3 ? k : k == 3 ? GF_CANCEL : GF_FULL;
        NP = k < 3 ? 2 : k;
        if (!full && k > 3) continue;
        printf("== %d players, variant %d\n", NP, variant);
        static const sp_game S = {
            .id = "goofspiel", .max_plies = GF_MAX_BIDS, .opening = 0, .reset = reset, .actor = actor, .result = result,
            .random_move = random_move, .script = one,
        };
        int two = NP == 2 && variant != GF_SHORT;    /* (the short game: closer) */
        int few = NP == 2 ? 50 : 44;            /* (more players: half the table each, see alone()) */
        const sp_pair P[] = {
            {AI_EASY, SP_RANDOM, dice_games(200), two ? 60 : few},
            {AI_MEDIUM, AI_EASY, dice_games(200), two ? 58 : few},
            {AI_HARD, AI_MEDIUM, dice_games(200), two ? 56 : few},
            {AI_HARD, AI_EASY, dice_games(200), two ? 68 : few + 5},
        };
        bad |= sp_run(&S, P, 4, argc, argv);
    }
    return bad;
}
