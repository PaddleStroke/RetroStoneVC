/*
 * The level pages' pictures, with the whole app linked in: make -f apps/boardgames/Makefile test. No window, no sound.
 *   level_thumbs
 *
 * 1. Every game with levels draws a picture of each (game.level_thumb): without one its tiles show a number only.
 * 2. A picture is painted at the size asked, not blank, and the same each time.
 * 3. Painting one leaves the game in progress as it was: the same frame, score, par and stars after it; it draws no
 *    chance (a replay would go another way), keeps nothing and makes no sound.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#define main board_main
#include "../src/shell.c"                       /* (its own table of games, its screens) */
#undef main

static int fails, painting, drawn, kept, heard;
#define CHECK(ok, ...) do { if (!(ok)) { fails++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* what the games call (the link's --wrap) */
int __real_ui_random(int n);
int __wrap_ui_random(int n);
int __wrap_ui_random(int n) { drawn += painting; return __real_ui_random(n); }
void __real_ui_save_set(const char *key, const void *data, int size);
void __wrap_ui_save_set(const char *key, const void *data, int size);
void __wrap_ui_save_set(const char *key, const void *data, int size) { kept += painting; __real_ui_save_set(key, data, size); }
void __real_ui_sound(int kind);
void __wrap_ui_sound(int kind);
void __wrap_ui_sound(int kind) { heard += painting; __real_ui_sound(kind); }

static uint64_t hash(const uint8_t *p, size_t n)
{
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

static uint64_t frame(const SDL_Surface *s)
{
    draw();
    SDL_RenderPresent(ui.r);
    return hash(s->pixels, (size_t)s->pitch * s->h);
}

/* level l's picture: its hash (0: blank); a rim of guard bytes round it stays as it was */
static uint64_t picture(const game *G, int l, int size)
{
    size_t n = (size_t)size * size * 4, any = 0;
    uint8_t *b = calloc(n + 128, 1);
    if (!b) return 0;
    memset(b, 0xa5, 64);
    memset(b + 64 + n, 0xa5, 64);
    painting = 1;
    G->level_thumb(l, size, b + 64);
    painting = 0;
    for (int i = 0; i < 64; i++) CHECK(b[i] == 0xa5 && b[64 + n + i] == 0xa5, "%s %d: painted outside", G->id, l + 1);
    for (size_t i = 3; i < n; i += 4) any += b[64 + i] > 0;
    uint64_t h = any * 50 < n / 4 ? 0 : hash(b + 64, n);   /* (under 2 %: nothing anyone would see) */
    free(b);
    return h;
}

int main(void)
{
    qsort(games, (size_t)ngames, sizeof games[0], by_order);
    ui.w = 540, ui.h = 960;
    shot_clock = instant = 1;
    seed_random(1);
    text_init("en");
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, ui.w, ui.h, 32, SDL_PIXELFORMAT_RGBA32);
    ui.r = s ? SDL_CreateSoftwareRenderer(s) : NULL;
    CHECK(ui.r != NULL, "no renderer: %s", SDL_GetError());
    if (!ui.r) return 1;
    SDL_SetRenderDrawBlendMode(ui.r, SDL_BLENDMODE_BLEND);
    screen = SCR_MENU;
    variants_first();
    stats_set_today(stats_day(2026, 10, 16));
    pages_init();
    int with = 0;
    for (int g = 0; g < ngames; g++) {
        const game *G = games[g];
        if (!G->levels || strstr(G->id, "demo")) continue;   /* (DEMO=1: the level screen's own test games) */
        with++;
        CHECK(G->level_thumb != NULL, "%s has levels and no picture of them (game.level_thumb)", G->id);
        if (!G->level_thumb) continue;
        int n = G->levels, at[5] = {0, 1, n / 3, 2 * n / 3, n - 1};
        uint64_t was[5];
        frame_for(g);
        for (int i = 0; i < 5; i++) {
            was[i] = picture(G, at[i], 160);
            CHECK(was[i] != 0, "%s %d: a blank picture", G->id, at[i] + 1);
            picture(G, at[i], LV_PIC_LEAST + 50 * i);     /* (other screens' sizes) */
        }
        if (locked(g) || level_locked(1)) continue;
        cur = g;
        ui.players = players_of(g);
        open_game(g, 1);                        /* level 2 in play, at rest */
        frame(s);
        ms_ahead += 600000;
        frame(s);
        int score = G->score ? G->score() : 0, par = G->par ? G->par() : 0, stars = G->level_stars ? G->level_stars() : 0;
        uint64_t f0 = frame(s), f1 = frame(s);
        for (int i = 0; i < 5; i++) CHECK(picture(G, at[i], 160) == was[i], "%s %d: its picture changes with the game in "
                                                                            "progress", G->id, at[i] + 1);
        CHECK(f0 != f1 || frame(s) == f0, "%s: the game in progress changed", G->id);
        layout();
        CHECK(f0 != f1 || frame(s) == f0, "%s: the game in progress changed (laid out again)", G->id);
        if (f0 != f1) printf("(%s: its frames differ at rest: not compared)\n", G->id);
        CHECK(score == (G->score ? G->score() : 0) && par == (G->par ? G->par() : 0) &&
              stars == (G->level_stars ? G->level_stars() : 0), "%s: its score, par or stars changed", G->id);
        CHECK(!drawn && !kept && !heard, "%s: its pictures draw chance (%d), keep something (%d) or sound (%d)", G->id,
              drawn, kept, heard);
        drawn = kept = heard = 0;
        go_home();
    }
    printf("level pictures: %d games of levels\n", with);
    if (!fails) printf("ok\n");
    return fails != 0;
}
