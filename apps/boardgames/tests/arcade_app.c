/*
 * The Arcade tab's games in the RetroStone app (src/arcade_play.c, apps/launcher/src/rsb_runtime.c), with every game
 * of the edition linked in: make -f apps/boardgames/Makefile EDITION=retrostone test. No window, no sound card.
 *   arcade_app_test <work dir>
 *
 * 1. Each game starts with its own text pack: without one the house kit's words (PAUSED, GAME OVER) stay in English
 *    and Japanese, Korean and Chinese have no letters.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <SDL.h>
#undef main
#include <stdio.h>

#include "rsb.h"
#include "rs_i18n.h"

static int fails;
#define CHECK(ok, ...) do { if (!(ok)) { fails++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void quiet(const char *s) { (void)s; }

static void test_packs(const char *dir)
{
    char base[600];
    snprintf(base, sizeof base, "%s/packs-", dir);
    rsb_set_log(quiet);
    rs_host_set_log(quiet);
    CHECK(rsb_init(base, 320) == 0, "rsb_init");
    const rs_i18n_pack *launcher = rs_i18n();
    CHECK(launcher != NULL, "the launcher has no text pack");
    for (int g = 0; g < rsb_ngames; g++) {
        rsb_start(g, 1);
        CHECK(rs_i18n() != NULL && rs_i18n() != launcher, "%s starts without its text pack", rsb_games[g].id);
    }
    rsb_start(-1, 0);
    printf("text packs: %d games\n", rsb_ngames);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    test_packs(dir);
    if (!fails) printf("ok\n");
    return fails != 0;
}
