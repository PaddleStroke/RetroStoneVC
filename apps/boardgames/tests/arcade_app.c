/*
 * The Arcade tab's games in the RetroStone app (src/arcade_play.c, apps/launcher/src/rsb_runtime.c), with every game
 * of the edition linked in: make -f apps/boardgames/Makefile EDITION=retrostone test. No window, no sound card.
 *   arcade_app_test <work dir>
 *
 * 1. Each game starts with its own text pack: without one the house kit's words (PAUSED, GAME OVER) stay in English
 *    and Japanese, Korean and Chinese have no letters.
 * 2. The Settings page's Sound switch: off, a game played in the tab sends no sound to the device; on, it does.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <SDL.h>
#undef main
#include <stdio.h>

#include "rsb.h"
#include "rs_i18n.h"
#include "shell.h"
#include "text.h"

int arcade_play(const char *id, SDL_Renderer *r);   /* arcade_play.c */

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

/* the loudest sample the games sent (the link's --wrap=SDL_QueueAudio) */
static int peak;
int __real_SDL_QueueAudio(SDL_AudioDeviceID dev, const void *data, Uint32 len);
int __wrap_SDL_QueueAudio(SDL_AudioDeviceID dev, const void *data, Uint32 len);
int __wrap_SDL_QueueAudio(SDL_AudioDeviceID dev, const void *data, Uint32 len)
{
    const int16_t *a = data;
    for (Uint32 i = 0; i < len / 2; i++) peak = abs(a[i]) > peak ? abs(a[i]) : peak;
    return __real_SDL_QueueAudio(dev, data, len);
}

static Uint32 leave(Uint32 ms, void *u)
{
    (void)ms, (void)u;
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_QUIT;
    SDL_PushEvent(&e);
    return 0;
}

/* a game's title screen and its music for 2 s, played as from its card */
static int play_peak(const char *dir, SDL_Renderer *r, int muted)
{
    char p[600];
    snprintf(p, sizeof p, "%s/arcade-frogreach.state", dir);
    remove(p);                                  /* (a saved moment would be held, silent) */
    snd_muted = muted;
    peak = 0;
    SDL_AddTimer(2000, leave, NULL);
    CHECK(arcade_play("frogreach", r) == 1, "frogreach did not play until the app closed");
    CHECK(snd_ready(), "the app's own sound did not come back after the game");
    SDL_FlushEvent(SDL_QUIT);
    return peak;
}

static void test_sound(const char *dir)
{
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    CHECK(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_TIMER) == 0, "SDL: %s", SDL_GetError());
    save_open(dir);
    text_init("en");
    CHECK(!snd_muted, "the sound is not on by default");
    snd_init();
    SDL_Window *w = SDL_CreateWindow("test", 0, 0, 640, 480, 0);
    SDL_Renderer *r = w ? SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE) : NULL;
    CHECK(r != NULL, "no renderer: %s", SDL_GetError());
    if (!r) return;
    int on = play_peak(dir, r, 0), off = play_peak(dir, r, 1), again = play_peak(dir, r, 0);
    printf("the loudest sample: sound on %d, off %d, on again %d\n", on, off, again);
    CHECK(on > 0 && again > 0, "the sound on: the game is silent");
    CHECK(off == 0, "the sound off: the game is heard");
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    test_packs(dir);
    test_sound(dir);
    if (!fails) printf("ok\n");
    return fails != 0;
}
