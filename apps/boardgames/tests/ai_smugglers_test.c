/*
 * Smuggler's Night's bot (src/games/smugglers_bot.c): its registry entry; that it never looks at what its seat can't
 * see (the same move with the boat elsewhere, the wake and the crate not known yet changed too); that its chart never
 * loses the boat; then self-play in the three bays (tests/ai_selfplay.h) and how the nights go: the crates, the boats
 * caught, the first and the second smuggler's wins. Headless: this file plays the screen's part. --full for 200 games
 * a pairing.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "ai_selfplay.h"

#include "games/smugglers.h"

static smg_game T;                               /* the "screen's" game: the bot reads it */
static int variant;
const smg_game *smugglers_live(void) { return &T; }
int smugglers_show(const char *move) { return smg_script(&T, move); }

static void reset(void) { smg_new(&T, variant); }
static int one(const char *m)                   /* (the tap at the first dawn goes with the last move before it) */
{
    if (!smg_script(&T, m)) return 0;
    return T.pos.phase != SM_DAWN || smg_play(&T, SM_GO);
}
static int actor(void) { return smg_side(&T.pos); }
static int result(void) { return T.pos.phase == SM_OVER ? T.pos.over - 1 : -1; }

static int random_move(ai_rng *r, char *m, int cap)
{
    uint8_t mv[SM_MOVES];
    int n = smg_moves(&T.bay, &T.pos, mv);
    if (!n || cap < 4) return 0;
    smg_write(&T.bay, mv[ai_rand_n(r, n)], m);
    return 1;
}

static int fails;
static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fails += !ok;
}

/* another boat for the same night as the keeper saw it: another way to row every round, found by trying */
static int other_boat(smg_game *g, ai_rng *r)
{
    smg_pos seen, v;
    smg_view(&g->pos, 1, &seen);
    int from = 0;                               /* the first move of this night */
    for (int i = 0; i < g->n; i++) if (g->move[i] == SM_GO) from = i + 1;
    for (int tries = 0; tries < 4000; tries++) {
        smg_game o = *g;
        smg_start(&o.bay, &o.pos);
        o.n = 0;
        int ok = from == 0;
        for (int i = 0; ok && i < g->n; i++) {
            if (o.pos.phase == SM_KEEP) { ok = smg_play(&o, g->move[i]) && o.pos.phase != SM_DAWN; continue; }
            uint8_t mv[SM_MOVES];
            int n = smg_moves(&o.bay, &o.pos, mv), k = o.pos.round;
            ok = 0;
            for (int t = 0; t < 12 && !ok; t++) {   /* a row that shows the keeper the same */
                smg_game q = o;
                if (!smg_play(&q, mv[ai_rand_n(r, n)])) continue;
                smg_round *a = &q.pos.log[k], *b = &g->pos.log[k];
                int last = k == g->pos.round - 1;
                ok = a->seen == b->seen && a->glimpse == b->glimpse &&
                     (last || (a->fast == b->fast && a->cove == b->cove && (!a->fast || a->from == b->from)));
                if (ok) o = q;
            }
        }
        if (!ok || o.pos.boat == g->pos.boat) continue;
        smg_view(&o.pos, 1, &v);
        if (memcmp(&v, &seen, sizeof v)) continue;
        *g = o;
        return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    char name[160];
    int full = 0;
    for (int i = 1; i < argc; i++) full |= !strcmp(argv[i], "--full");
    const bot *b = bot_find("smugglers");
    check("registered: bot_find(\"smugglers\")", b && b->think && b->play == smugglers_show);

    {   /* the keeper never cheats: the boat somewhere else, everything he saw the same: the same move */
        int same = 1, tried = 0;
        ai_rng r;
        ai_seed(&r, 5);
        for (int k = 0; k < 60; k++) {
            variant = k % SM_VARIANTS;
            reset();
            int rounds = 2 + k % 7;
            while (T.pos.phase < SM_DAWN && !(T.pos.phase == SM_KEEP && T.pos.round >= rounds)) {
                char m[BOT_MOVE_CAP] = "";
                ai_set_seed(ai_mix((uint64_t)k, (uint64_t)T.n));
                b->think(actor(), AI_MEDIUM, m, sizeof m);
                smg_script(&T, m);
            }
            if (T.pos.phase != SM_KEEP) continue;
            smg_game real = T, other = T;
            if (!other_boat(&other, &r)) continue;
            tried++;
            for (int lv = AI_EASY; lv <= AI_HARD; lv++) {
                char m1[BOT_MOVE_CAP] = "", m2[BOT_MOVE_CAP] = "";
                float c1[SM_CELLS], c2[SM_CELLS];
                T = real;
                ai_set_seed(11);
                b->think(1, lv, m1, sizeof m1);
                smg_chart(&T.bay, &T.pos, c1);
                T = other;
                ai_set_seed(11);
                b->think(1, lv, m2, sizeof m2);
                smg_chart(&T.bay, &T.pos, c2);
                same &= m1[0] && !strcmp(m1, m2) && !memcmp(c1, c2, sizeof c1);
            }
        }
        snprintf(name, sizeof name, "the keeper's moves and the chart never depend on the hidden boat (%d nights)", tried);
        check(name, same && tried >= 20);
    }
    {   /* the chart: the boat is always on one of its squares, whoever rows */
        int lost = 0, looked = 0;
        double wide = 0;
        for (int k = 0; k < 90; k++) {
            variant = k % SM_VARIANTS;
            reset();
            ai_rng r;
            ai_seed(&r, 100 + (uint64_t)k);
            while (T.pos.phase != SM_OVER) {
                char m[BOT_MOVE_CAP] = "";
                ai_set_seed(ai_mix((uint64_t)k, (uint64_t)T.n));
                if (k & 1) random_move(&r, m, sizeof m);
                else b->think(actor(), AI_MEDIUM, m, sizeof m);
                if (!one(m)) { lost++; break; }
                if (T.pos.phase == SM_OVER || T.pos.boat < 0) continue;
                float c[SM_CELLS];
                wide += smg_chart(&T.bay, &T.pos, c);
                looked++;
                lost += !(c[T.pos.boat] > 0);
            }
        }
        snprintf(name, sizeof name, "the chart never loses the boat (%d looks, %.1f squares wide)", looked, wide / looked);
        check(name, !lost && looked > 500);
    }
    {   /* cancelled: no move */
        char m[BOT_MOVE_CAP] = "";
        reset();
        ai_cancel();
        int ok = b->think(0, AI_HARD, m, sizeof m);
        ai_cancel_clear();
        check("cancelled: no move", !ok);
    }
    {   /* the two sides: whole games of one level against itself */
        int games = full ? 300 : 20;            /* (a short run: luck; it checks nothing but the moves) */
        for (variant = 0; variant < SM_VARIANTS; variant++) {
            int won[3] = {0}, caught = 0, ashore[SM_COVES + 1] = {0};
            for (int k = 0; k < games; k++) {
                reset();
                while (T.pos.phase != SM_OVER) {
                    char m[BOT_MOVE_CAP] = "";
                    ai_set_seed(ai_mix(77 + (uint64_t)k, (uint64_t)T.n));
                    b->think(actor(), AI_MEDIUM, m, sizeof m);
                    if (!one(m)) { fails++; break; }
                }
                won[T.pos.over - 1]++;
                caught += T.pos.caught[0];
                ashore[T.pos.crates[0]]++;
            }
            printf("     bay %d, medium against itself: first smuggler wins %d%%, second %d%%, draws %d%%; first night: "
                   "caught %d%%, crates", variant, 100 * won[0] / games, 100 * won[1] / games, 100 * won[2] / games,
                   100 * caught / games);
            for (int i = 0; i <= SM_COVES; i++) if (ashore[i]) printf(" %d: %d%%", i, 100 * ashore[i] / games);
            printf("\n");
            snprintf(name, sizeof name, "bay %d: neither side of the opening wins much more", variant);
            if (full) check(name, abs(won[0] - won[1]) * 100 <= 20 * games);
            else printf("     (too few games to judge the sides: --full)\n");
        }
    }
    if (fails) return 1;

    static const sp_game G = {
        .id = "smugglers", .max_plies = SM_MAX_MOVES, .opening = 0, .reset = reset, .actor = actor,
        .result = result, .random_move = random_move, .script = one,
    };
    static const sp_pair P[4] = {{AI_EASY, SP_RANDOM, 200, 75}, {AI_MEDIUM, AI_EASY, 200, 65},
                                 {AI_HARD, AI_MEDIUM, 200, 65}, {AI_HARD, AI_EASY, 200, 80}};
    int bad = 0;
    for (variant = 0; variant < SM_VARIANTS; variant++) {
        printf("-- bay %d\n", variant);
        bad |= sp_run(&G, P, 4, argc, argv);
    }
    return bad;
}
