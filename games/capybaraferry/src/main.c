/*
 * Capybara Ferry: the game flow (the title with player 2 joining, play, game over, pause), input, sound, save RAM,
 * options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/capybaraferry/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pad 2 joins with A
 * (B leaves); P1 starts the run at once with A (or an extra START INPUT); one press on the game-over panel (hu_over_back)
 * goes BACK TO THE TITLE, with the same players.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; player 1, DESIGN.md "Controls"): a tap on the title starts, a tap on
 * the game-over panel goes back. In a run a finger held on the left or the right half of the screen walks that way (with
 * two fingers down, the last one put down); let go, the capybara stops.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..2; botruns=N runs; botstop=S stops at S (P2-P4: S+2..)
 *   seed=N         a fixed river (default: from the frame of the first press)
 *   players=N      start with N players joined (1, 2);  ready=1  skip the title;  touch=1  the hints for a finger
 *   time=S         a run starts S seconds in (screenshots, tests)
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

/* Left and Right walk; they start too (and any button); Select (or Start in a run) pauses */
#define START_INPUTS  (RS_BTN_B | RS_BTN_X | RS_BTN_Y | HU_IN_LR | RS_BTN_START)

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_time, opt_seed_fixed, opt_music, opt_sound;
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
static const char MAGIC[5] = "CAPY";      /* 4 letters of the game (tools/new_game.py) */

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
    /* version 2: one passenger in the water ends the trip: the bests of version 1 (three) do not compare */
    if (memcmp(SV.magic, MAGIC, 4) || SV.version != 2 || SV.sum != save_sum(&SV)) {
        memset(&SV, 0, sizeof SV);
        memcpy(SV.magic, MAGIC, 4);
        SV.version = 2;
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
    ha_tone(&s, 0, 190, 120, 80, 60, 24);               /* somebody lands on the planks: a hollow knock */
    ha_hiss(&s, 0, 30, 22, 2);
    ha_store(&s, SFX_PLOP, 85);
    ha_tone(&s, 0, 784, 784, 130, 40, 40);              /* a fare: two coins (pitched up by its worth) */
    ha_tone(&s, ha_ms(60), 1175, 1175, 155, 42, 60);
    ha_store(&s, SFX_FARE, 215);
    ha_tone(&s, 0, 520, 1040, 90, 46, 50);              /* a fruit out of the water: a drop, upwards */
    ha_tone(&s, ha_ms(60), 1560, 1560, 122, 26, 40);
    ha_store(&s, SFX_YUZU, 185);
    ha_hiss(&s, 0, 198, 56, 1);                         /* into the river */
    ha_tone(&s, ha_ms(35), 420, 160, 155, 36, 60);
    ha_store(&s, SFX_SPLASH, 200);
    ha_tone(&s, 0, 128, 150, 105, 44, 0);               /* the raft leans too far: its ropes creak */
    ha_tone(&s, ha_ms(20), 256, 306, 80, 22, 0);
    ha_tone(&s, ha_ms(110), 146, 118, 93, 38, 0);
    ha_store(&s, SFX_CREAK, 205);
    ha_tone(&s, 0, 300, 700, 110, 40, 60);              /* the frog */
    ha_store(&s, SFX_HOP, 115);
    ha_tone(&s, 0, 392, 392, 80, 46, 60);               /* out of the water again: three notes up */
    ha_tone(&s, ha_ms(60), 523, 523, 80, 46, 60);
    ha_tone(&s, ha_ms(120), 784, 784, 94, 46, 60);
    ha_store(&s, SFX_RESCUE, 215);
    ha_tone(&s, 0, 96, 48, 177, 84, 80);                /* a hippo has boarded */
    ha_hiss(&s, 0, 110, 40, 3);
    ha_store(&s, SFX_BUMP, 180);
    for (int k = 0; k < 3; k++)                         /* the dolphin: a chattering laugh */
        ha_tone(&s, ha_ms(k * 62), 1500 + k * 150, 2300 + k * 110, 48, 30, 0);
    ha_store(&s, SFX_SQUEAK, 180);
    for (int k = 0; k < 4; k++)                         /* the fruit roll off its head */
        ha_tone(&s, ha_ms(k * 44), 620 - k * 90, 420 - k * 70, 70, 40, 30);
    ha_store(&s, SFX_SPILL, 200);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {64, HA_VOL_ACTION, HA_VOL_ACTION, 84, 60, 44, HA_VOL_ACTION, HA_VOL_FEEDBACK, 60, 80};
    ha_play_slot(id, vol[id], x, id == SFX_YUZU || id == SFX_SPLASH);
}

/* the tune: the calm one, the lively one from HURRY_T of a run on (the same melody, faster, with a beat) */
static void music_update(void)
{
    int want = (st == ST_PLAY || st == ST_DEAD) && W.t >= HURRY_T ? 2 : 1;
    if (!opt_music) want = 0;
    if (want == music) return;
    if (music) ha_music(NULL, 0);
    if (want) ha_music(want == 2 ? "music/rapids.mod" : "music/tune.mod", 1);
    music = want;
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void new_run(int state)
{
    uint32_t seed = opt_seed_fixed ? opt_seed : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    world_init(&W, hu_players(), seed);
    W.t = opt_time * SEC;
    new_best = 0;
    run_best = SV.best;
    go(state);
}

static int is_bot(int p) { return p < opt_bot; }

/* the fingers: which way player 1 walks, -1, 0 (none) or 1. The last finger put down wins */
static int touch_update(void)
{
    int dx = 0, age = 0;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (!t || !t->down) continue;
        touch = 1;
        if (dx && t->frames >= age) continue;
        age = t->frames;
        dx = rs_touch_half(t->x) == RS_TOUCH_LEFT ? -1 : 1;
    }
    if (rs_pad(0)) touch = 0;
    return dx;
}

static void read_input(int p, input *in, int finger)
{
    in->dx = 0;
    if (is_bot(p)) {
        if (opt_botstop && W.c[p].score >= opt_botstop) return;
        bot_decide(&W, p, opt_botlevel, in);
        return;
    }
    uint16_t b = rs_pad(hu_player_pad(p));
    in->dx = ((b & RS_BTN_RIGHT) != 0) - ((b & RS_BTN_LEFT) != 0);
    if (p == 0 && finger) in->dx = finger;
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int best_now = 0;
    for (int p = 0; p < W.players; p++)
        if (W.c[p].score > best_now) best_now = W.c[p].score;
    if (best_now > 65535) best_now = 65535;
    SV.runs++;
    int m = W.players == 1 ? hu_medal_of(W.c[0].score, medals) : 0;
    if (m) SV.medals[m - 1]++;
    if (W.players == 1) {                       /* two on a raft carry more: their record is another one */
        if (best_now > run_best) { run_best = best_now; new_best = 1; }
        if (best_now > SV.best) SV.best = (uint16_t)best_now;
    } else if (best_now > SV.best_multi) SV.best_multi = (uint16_t)best_now;
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), %d s", runs_done, rs_frame_count(), W.c[0].score, SV.best, W.t / SEC);
    ha_play(HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void play_update(int finger)
{
    input in[MAX_PLAYERS] = {{0}, {0}};
    for (int p = 0; p < W.players; p++) read_input(p, &in[p], p ? 0 : finger);
    world_step(&W, in);
    int ev = W.events, x = W.ev_x;
    if (ev & EV_LAND) sfx_at(SFX_PLOP, x);
    if (ev & EV_HOP) sfx_at(SFX_HOP, x);
    if (ev & EV_YUZU) {                                 /* each one more on its head: a step up */
        static const uint16_t pitch[STACK_MAX + 1] = {0x1000, 0x1000, 0x11f6, 0x142a, 0x17f9, 0x1ae9, 0x2000};
        int n = 0;
        for (int p = 0; p < W.players; p++) if (!W.c[p].grab_t || W.c[p].grab_t == 1) n = W.c[p].stack;
        ha_play_pitched(SFX_YUZU, HA_VOL_ACTION, x, pitch[n], 1);
    }
    if (ev & (EV_FARE | EV_CASH)) ha_play_pitched(SFX_FARE, HA_VOL_ACTION, x, W.ev_n > 9 ? 0x17f9 : W.ev_n > 2 ? 0x142a : 0x1000, 1);
    if (ev & EV_FALL) { sfx_at(SFX_SPLASH, x); rs_log("overboard at frame %u", rs_frame_count()); }
    if (ev & EV_CLING) rs_log("clinging at frame %u", rs_frame_count());
    for (int i = 0; i < PASS_MAX && !W.over_t; i++) {   /* somebody clings to the raft and calls, quicker and quicker */
        const passenger *p = &W.p[i];
        if (p->state == PS_CLING && p->t % (p->t > world_cling_t(&W) / 2 ? 10 : 20) == 1)
            ha_play_pitched(SFX_HOP, 84, RAFT_X + p->side * LANE_X, p->t > world_cling_t(&W) / 2 ? 0x1c00 : 0x1800, 0);
    }
    if (ev & EV_CLIMB) sfx_at(SFX_HOP, x);
    if (ev & EV_SLIDE) sfx_at(SFX_CREAK, x);
    if (ev & EV_RESCUE) sfx_at(SFX_RESCUE, x);
    if (ev & EV_HIPPO) { sfx_at(SFX_SPLASH, x); rs_log("hippo at frame %u", rs_frame_count()); }
    if (ev & EV_BUMP) sfx_at(SFX_BUMP, x);
    if (ev & EV_SIGHT) { sfx_at(SFX_SQUEAK, x); rs_log("dolphin at frame %u", rs_frame_count()); }
    if (ev & EV_SPILL) sfx_at(SFX_SPILL, x);
    if (ev & EV_BUOY) { ha_play(HA_MEDAL); rs_log("lifebuoy at frame %u", rs_frame_count()); }
    if (ev & EV_OVER) {                                 /* the one mistake: a thud, a shake (house rule: on a hit only) */
        ha_play_slot(SFX_HOUSE + HA_THUD, HA_VOL_CRASH, x, 0);
        hu_shake(3, 12);
    }
    if (ev & EV_MOOD) rs_log("mood %d at frame %u", W.mood, rs_frame_count());
    if (W.steep > 0 && W.t % 32 == 0) sfx_at(SFX_CREAK, RS_SCREEN_W / 2);
    for (int i = 0; i < PASS_MAX; i++)
        state_hash = (state_hash ^ (uint32_t)(W.p[i].x + W.p[i].state * 7 + W.p[i].kind)) * 16777619u;
    for (int p = 0; p < W.players; p++) {
        state_hash = (state_hash ^ (uint32_t)W.c[p].x) * 16777619u;
        state_hash = (state_hash ^ (uint32_t)(W.c[p].score * 131 + W.c[p].stack)) * 16777619u;
    }
    state_hash = (state_hash ^ (uint32_t)W.tilt) * 16777619u;
    if (st == ST_PLAY && W.over_t) go(ST_DEAD);
    if (st == ST_DEAD && W.over_t >= SINK_WAIT) game_over();
}

/* the title: players join and leave (the kit's lobby), P1 starts */
static void title_update(void)
{
    int ev = hu_title_update();
    if (ev & HU_TITLE_JOINED) ha_play(HA_CONFIRM);
    if (ev & HU_TITLE_LEFT) ha_play(HA_SELECT);
    if (ev & (HU_TITLE_JOINED | HU_TITLE_LEFT)) {
        int t = st_t;
        new_run(ST_TITLE);                      /* the world follows the players (the title shows their heroes) */
        st_t = t;
    }
    if ((ev & HU_TITLE_START) || rs_touch_tap(NULL, NULL) || (opt_bot && st_t >= BOT_START)) {
        ha_play(HA_CONFIRM);
        new_run(ST_PLAY);
        play_update(0);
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
    static const input idle[MAX_PLAYERS];
    switch (st) {
    case ST_TITLE:
        title_update();
        break;
    case ST_PLAY:
    case ST_DEAD:
        play_update(finger);
        break;
    case ST_OVER: {
        world_step(&W, idle);                   /* the raft drifts on under the panel */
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
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, more river ahead (draw.c, DESIGN.md) */
    save_load();
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    sound_init();
    draw_init();                                /* hu_init (draw.c) */
    /* the title: P1's start inputs (the game's natural play inputs: the prompt shows them), up to 2 players */
    hu_title_cfg tc = {START_INPUTS, MAX_PLAYERS, HTR(PLAY), NULL, 0};
    hu_title_setup(&tc);
    opt_bot = rs_option_int("bot", 0);
    if (opt_bot > MAX_PLAYERS) opt_bot = MAX_PLAYERS;
    opt_botlevel = rs_option_int("botlevel", 1);
    opt_time = rs_option_int("time", 0);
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
    rs_log("state: st=%d players=%d score=%d score2=%d best=%d runs=%d x=%d t=%d piers=%d fares=%d fruit=%d rescues=%d "
           "buoy=%d over=%d paused=%d hash=%08x",
           st, W.players, W.c[0].score, W.c[1].score, SV.best, runs_done, (int)(W.c[0].x / Q8_ONE), W.t, W.piers, W.fares,
           W.c[0].fruit, W.c[0].rescues, W.c[0].buoy, W.over_t > 0, paused, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(touch);
    S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_time); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Capybara Ferry", "capybaraferry", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 2,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: player 1's fingers, menus included */
    return &g;
}
