/*
 * Stork Softly: the game flow (the title with players 2-4 joining, play, game over, pause), input, sound, save RAM,
 * options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/storkexpress/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pads 2-4 join with A
 * (B leaves); P1 starts the run at once with A (or an extra START INPUT); one press on the game-over panel (hu_over_back)
 * goes BACK TO THE TITLE, with the same players.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; player 1, DESIGN.md "Controls"): a finger down anywhere is the button
 * held; it starts the run from the title at once (the first wing beat), a tap on the game-over panel goes back.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..2; botruns=N runs; botstop=S stops at S (P2-P4: S+2..)
 *   seed=N         a fixed show (default: from the frame of the first press)
 *   players=N      start with N players joined (1..4);  ready=1  skip the title;  touch=1  the hints for a finger
 *   god=1          nothing is a crash (screenshots, tests)
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

/* A (and B, X, Y, Up) held: the stork rises; they all start; Select (or Start in a run) pauses */
#define ACT_BUTTONS   (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y | RS_BTN_UP)
#define START_INPUTS  (ACT_BUTTONS | RS_BTN_START)

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_god, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed;
static world W;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int touch;                             /* player 1 last used a finger (the hints), not a pad */
static int music;                             /* the tune playing: 0 none, 1 the calm one, 2 the hurried one */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE / 2];          /* start-up scratch (state_audit.txt) */

/* ---- save RAM: the best score (house convention: checked, versioned, committed at each game over) -------------- */
typedef struct save_data {
    char magic[4];
    uint8_t version, pad[3];
    uint16_t best, best_multi;
    uint32_t runs;
    uint16_t medals[4];
    uint16_t sum;
} save_data;
static save_data SV;
#define SAVE_VERSION 2          /* 2: one crash ends the round (the scores of three hearts are let go; nothing else was kept) */
static const char MAGIC[5] = "STRK";      /* 4 letters of the game (tools/new_game.py) */

static uint16_t save_sum(const save_data *s)
{
    const uint8_t *p = (const uint8_t *)s;
    uint16_t sum = 0x5153;
    for (size_t i = 0; i < offsetof(save_data, sum); i++) sum = (uint16_t)(sum * 31 + p[i]);
    return sum;
}

static void save_load(void)
{
    memcpy(&SV, rs_sram(), sizeof SV);
    if (memcmp(SV.magic, MAGIC, 4) || SV.version != SAVE_VERSION || SV.sum != save_sum(&SV)) {
        memset(&SV, 0, sizeof SV);
        memcpy(SV.magic, MAGIC, 4);
        SV.version = SAVE_VERSION;
    }
}

static void save_store(void)
{
    SV.sum = save_sum(&SV);
    memcpy(rs_sram(), &SV, sizeof SV);
    rs_sram_commit();
}

/* ---- sound: the game's own sounds (the house synthesiser), then the house set -------------------------------------- */
static void sound_init(void)
{
    ha_synth s;
    ha_begin(&s, snd_buf, HA_RATE / 2, 0x5eed1234u);
    ha_hiss(&s, 0, 75, 30, 3);                          /* a wing beat: a soft swish, a little body */
    ha_tone(&s, 0, 210, 150, 60, 24, 20);
    ha_store(&s, SFX_BEAT, 80);
    ha_hiss(&s, 0, 80, 26, 2);                          /* in the nest: straw, a warm bell */
    ha_tone(&s, 0, 659, 659, 170, 40, 45);
    ha_tone(&s, ha_ms(45), 988, 988, 145, 26, 45);
    ha_store(&s, SFX_LAND, 195);
    ha_tone(&s, 0, 784, 784, 200, 40, 60);              /* right in the middle, softly: three notes of a music box */
    ha_tone(&s, ha_ms(70), 1175, 1175, 200, 36, 60);
    ha_tone(&s, ha_ms(140), 1568, 1568, 205, 34, 80);
    ha_store(&s, SFX_SOFT, 350);
    ha_hiss(&s, 0, 110, 50, 1);                         /* a knock */
    ha_tone(&s, 0, 240, 90, 150, 60, 40);
    ha_store(&s, SFX_KNOCK, 170);
    ha_tone(&s, 0, 880, 620, 130, 34, 0);               /* the baby complains: wah, wah */
    ha_tone(&s, ha_ms(170), 830, 520, 170, 34, 0);
    ha_store(&s, SFX_CRY, 345);
    ha_tone(&s, 0, 520, 780, 70, 30, 30);               /* the next one out of the satchel: a small pop */
    ha_store(&s, SFX_NEXT, 85);
    for (int k = 0; k < 4; k++) {                       /* bravo: a music box running up */
        static const uint16_t up[4] = {1047, 1319, 1568, 2093};
        ha_tone(&s, ha_ms(k * 70), up[k], up[k], 130, 34, 60);
    }
    ha_store(&s, SFX_BRAVO, 340);
    ha_hiss(&s, 0, 200, 22, 4);                         /* a gust */
    ha_store(&s, SFX_WIND, 205);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {44, HA_VOL_ACTION, HA_VOL_ACTION, HA_VOL_CRASH, 64, 50, HA_VOL_ACTION, 46};
    ha_play_slot(id, vol[id], x, id == SFX_SOFT || id == SFX_BRAVO);
}

/* the tune: the calm one, the hurried one from the harbour on (the same melody, faster, with drums) */
static void music_update(void)
{
    int want = (st == ST_PLAY || st == ST_DEAD) && W.cam / Q8 + STORK_X >= LAND_LEN * LAND_HARBOUR ? 2 : 1;
    if (!opt_music) want = 0;
    if (want == music) return;
    if (music) ha_music(NULL, 0);
    if (want) ha_music(want == 2 ? "music/hurry.mod" : "music/tune.mod", 1);
    music = want;
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void new_run(int state)
{
    uint32_t seed = opt_seed_fixed ? opt_seed : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    world_init(&W, hu_players(), seed);
    new_best = 0;
    run_best = SV.best;
    W.god = opt_god;
    go(state);
}

static int is_bot(int p) { return p < opt_bot; }

/* a finger down anywhere: player 1's button */
static int touch_update(void)
{
    int down = 0;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (t && t->pressed) touch = 1;
        down |= t && t->down;
    }
    if (rs_pad(0)) touch = 0;
    return down;
}

/* a finger just put down: it starts the run (the first wing beat) */
static int touch_pressed(void)
{
    int n = 0;
    for (int i = 0; i < RS_TOUCH_MAX; i++) n |= rs_touch(i) && rs_touch(i)->pressed;
    return n;
}

static int read_input(int p, int finger)
{
    if (is_bot(p)) {
        if (opt_botstop && W.h[p].score >= opt_botstop + 2 * p) return 0;       /* P2-P4: +2 each */
        return bot_decide(&W, p, opt_botlevel);
    }
    return (rs_pad(hu_player_pad(p)) & ACT_BUTTONS) != 0 || (p == 0 && finger);
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int best_now = 0;
    for (int p = 0; p < W.players; p++)
        if (W.h[p].score > best_now) best_now = W.h[p].score;
    SV.runs++;
    int m = W.players == 1 ? hu_medal_of(W.h[0].score, medals) : 0;
    if (m) SV.medals[m - 1]++;
    if (best_now > run_best) { run_best = best_now; new_best = 1; }
    if (best_now > SV.best) SV.best = (uint16_t)best_now;
    if (W.players >= 2 && best_now > SV.best_multi) SV.best_multi = (uint16_t)best_now;
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), %d s", runs_done, rs_frame_count(), W.h[0].score, SV.best, W.t / SEC);
    ha_play(HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void play_update(int finger)
{
    int held[MAX_PLAYERS], kind, gust = 0;
    static const uint16_t pitch[3] = {0x1000, 0x11f6, 0x142a};                  /* do, re, mi: the stars so far */
    for (int p = 0; p < MAX_PLAYERS; p++) held[p] = p < W.players ? read_input(p, finger) : 0;
    world_step(&W, held);
    for (int p = 0; p < W.players; p++) {
        hero *h = &W.h[p];
        int ev = h->ev, x = (int)((h->x - W.cam) / Q8);
        if (ev & EV_BEAT) sfx_at(SFX_BEAT, x);
        if (ev & EV_NEXT) sfx_at(SFX_NEXT, x);
        if (ev & EV_BRAVO) sfx_at(SFX_BRAVO, x);
        else if ((ev & EV_CENTRE) && (ev & EV_SOFT)) ha_play_pitched(SFX_SOFT, HA_VOL_ACTION, x, pitch[h->stars % 3], 1);
        else if (ev & EV_LAND) sfx_at(SFX_LAND, x);
        if (ev & EV_BUMP) ha_play_pitched(SFX_BEAT, HA_VOL_ACTION, x, 0x0900, 0);     /* straw: a dull, soft thump */
        if (ev & EV_OUT) {
            sfx_at(SFX_KNOCK, x);
            hu_shake(3, 12);                    /* house rule: shake on a hit only, <= 4 px, <= 16 frames */
        }
        if (h->cry == 60) sfx_at(SFX_CRY, x);
        if (ev & EV_LAND) rs_log("player %d: delivery %d, +%d, at frame %u", p + 1, h->done, h->pop, rs_frame_count());
        if (ev & EV_MISS) rs_log("player %d: %s at frame %u", p + 1, ev & EV_BUMP ? "bumped a nest" : "missed a nest", rs_frame_count());
        if (ev & EV_OUT) rs_log("player %d: crashed into %s at frame %u", p + 1, h->why == WHY_GROUND ? "the ground" : h->why == WHY_CLOUD ?
                                "a cloud" : h->why == WHY_CROW ? "a crow" : "an obstacle", rs_frame_count());
        state_hash = (state_hash ^ (uint32_t)(h->y + h->ang)) * 16777619u;
        state_hash = (state_hash ^ (uint32_t)(h->score * 131 + h->stars * 7 + h->state)) * 16777619u;
    }
    state_hash = (state_hash ^ (uint32_t)W.cam) * 16777619u;
    if (W.h[0].state == HS_FLY) gust = wind_at(&W, W.h[0].x / Q8, &kind);
    if (gust > 8 && W.t % 48 == 0) sfx_at(SFX_WIND, STORK_X);
    if (W.land_ev) ha_play(HA_DING);
    if (st == ST_PLAY && W.over_t) go(ST_DEAD);
    if (st == ST_DEAD && W.rest_t >= REST_T) game_over();
}

/* the title: players join and leave (the kit's lobby), P1 starts */
static void title_update(int finger)
{
    int ev = hu_title_update();
    if (ev & HU_TITLE_JOINED) ha_play(HA_CONFIRM);
    if (ev & HU_TITLE_LEFT) ha_play(HA_SELECT);
    if (ev & (HU_TITLE_JOINED | HU_TITLE_LEFT)) {
        int t = st_t;
        new_run(ST_TITLE);                      /* the world follows the players (the title shows their heroes) */
        st_t = t;
    }
    if ((ev & HU_TITLE_START) || touch_pressed() || (opt_bot && st_t >= BOT_START)) {
        ha_play(HA_CONFIRM);
        new_run(ST_PLAY);
        play_update(finger);
    }
}

static void game_update(void)
{
    if (st == ST_PLAY && (rs_pad_pressed(0) & (RS_BTN_SELECT | RS_BTN_START))) {
        paused = !paused;
        ha_play(HA_PAUSE);
    }
    int finger = touch_update();
    music_update();
    if (paused) return;
    hu_shake_step();
    switch (st) {
    case ST_TITLE:
        title_update(finger);
        break;
    case ST_PLAY:
    case ST_DEAD:
        play_update(finger);
        break;
    case ST_OVER: {
        int back = 0;
        if (st_t >= RETRY_LOCK) {
            back = hu_over_back() || rs_touch_tap(NULL, NULL);     /* house rule: back to the title, the only menu */
            if (opt_bot && runs_done < opt_botruns && st_t == RETRY_LOCK + 10) back = 1;
        }
        if (back) {
            ha_play(HA_SELECT);
            new_run(ST_TITLE);
        }
        break;
    }
    }
    st_t++;
}

static void game_draw(void) { draw_frame(&W, st, st_t, run_best, new_best, paused, touch); }

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, more sky, more ground (draw.c, DESIGN.md) */
    save_load();
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    sound_init();
    draw_init();                                /* hu_init (draw.c) */
    /* the title: P1's start inputs (the game's natural play inputs: the prompt shows them), up to 4 players */
    hu_title_cfg tc = {START_INPUTS, MAX_PLAYERS, HTR(PLAY), NULL, 0};
    hu_title_setup(&tc);
    opt_bot = rs_option_int("bot", 0);
    if (opt_bot > MAX_PLAYERS) opt_bot = MAX_PLAYERS;
    opt_botlevel = rs_option_int("botlevel", 1);
    opt_god = rs_option_int("god", 0);
    touch = rs_option_int("touch", 0);
    opt_botruns = rs_option_int("botruns", 1);
    opt_botstop = rs_option_int("botstop", 0);
    opt_seed_fixed = rs_option("seed") != NULL;
    opt_seed = (uint32_t)rs_option_int("seed", 0x5eed);
    int n = rs_option_int("players", 1);
    hu_players_set(n > opt_bot ? n : opt_bot > 0 ? opt_bot : 1);
    if (rs_option_int("title", 0)) opt_bot = 0;
    new_run(rs_option_int("ready", 0) && !rs_option_int("title", 0) ? ST_PLAY : ST_TITLE);
}

static void game_shutdown(void)
{
    if (!rs_option_int("dump", 0)) return;
    char sc[48] = "", hs[48] = "";
    for (int p = 0; p < W.players; p++) {
        size_t a = strlen(sc), b = strlen(hs);
        snprintf(sc + a, sizeof sc - a, "%s%d", p ? "," : "", W.h[p].score);
        snprintf(hs + b, sizeof hs - b, "%s%d", p ? "," : "", W.h[p].state);
    }
    rs_log("state: st=%d players=%d score=%d score2=%d best=%d runs=%d hs=%s t=%d y=%d done=%d perfect=%d stars=%d dist=%d "
           "paused=%d hash=%08x scores=%s",
           st, W.players, W.h[0].score, W.h[1].score, SV.best, runs_done, hs, W.t, (int)(W.h[0].y / Q8), W.h[0].done,
           W.h[0].perfect, W.h[0].stars, (int)(W.cam / Q8), paused, state_hash, sc);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(touch);
    S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_god); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Stork Softly", "storkexpress", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 3,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: player 1's fingers, menus included */
    return &g;
}
