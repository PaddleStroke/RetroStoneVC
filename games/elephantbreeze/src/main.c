/*
 * Elephant Breeze: the game flow (the title with player 2 joining, play, game over, pause), input, sound, save RAM,
 * options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/elephantbreeze/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pad 2 joins with A
 * (B leaves); P1 starts the run at once with A (or an extra START INPUT); one press on the game-over panel (hu_over_back)
 * goes BACK TO THE TITLE, with the same players.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; player 1, DESIGN.md "Controls"): a tap on the title starts, a tap on
 * the game-over panel goes back. In a run the elephant walks to the column of the finger and blows as soon as it is
 * there, for as long as the finger stays (with two fingers down, the last one put down).
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..3; botruns=N runs; botstop=S stops at S points
 *   botpad=1       ... with a pad, not a finger
 *   seed=N         a fixed course (default: from the frame of the first press)
 *   players=N      start with N players joined (1, 2);  ready=1  skip the title;  touch=1  the hints for a finger
 *   gate=N         a run starts at gate N;  garden=I  ... with garden I behind it (screenshots, tests)
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

/* Left and Right walk, any button blows; they start too; Select (or Start in a run) pauses */
#define START_INPUTS  (RS_BTN_B | RS_BTN_X | RS_BTN_Y | HU_IN_LR | RS_BTN_START)

#define BLOW_BTN      (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y)

static int opt_bot, opt_botlevel, opt_botpad, opt_botstop, opt_botruns, opt_gate, opt_garden, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed;
static world W;
static bot B[MAX_PLAYERS];
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int touch;                             /* player 1 last used a finger (the hints), not a pad */
static int music;                             /* the tune playing: 0 none, 1 the stroll, 2 the lively one */
static int breath_t;                          /* frames of this breath (its sound) */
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
#define SAVE_VERSION 2          /* 2: one bubble a run (the scores of three bubbles are let go; nothing else was kept) */
static const char MAGIC[5] = "ELBR";      /* 4 letters of the game (tools/new_game.py) */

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
    ha_hiss(&s, 0, 192, 26, 1);                         /* the breath: air, softly in and out (every 12 frames) */
    ha_tone(&s, 0, 150, 190, 185, 14, 0);
    ha_store(&s, SFX_BREATH, 195);
    ha_tone(&s, 0, 1400, 300, 60, 60, 60);              /* the bubble: a wet click, drops */
    ha_hiss(&s, 0, 50, 40, 1);
    ha_tone(&s, ha_ms(56), 520, 200, 118, 46, 60);      /* ... and the elephant's sigh, downwards */
    ha_tone(&s, ha_ms(56), 1040, 400, 118, 13, 60);
    ha_store(&s, SFX_POP, 176);
    ha_tone(&s, 0, 659, 659, 90, 42, 50);               /* somebody gets in (a step higher for each one) */
    ha_tone(&s, ha_ms(70), 988, 988, 98, 40, 60);
    ha_store(&s, SFX_IN, 170);
    ha_tone(&s, 0, 1047, 1047, 270, 40, 80);            /* the gate's bell */
    ha_tone(&s, 0, 2637, 2637, 190, 12, 80);
    ha_tone(&s, ha_ms(110), 1319, 1319, 188, 36, 80);
    ha_store(&s, SFX_GATE, 300);
    ha_tone(&s, 0, 220, 330, 90, 44, 40);               /* off something soft */
    ha_store(&s, SFX_BOING, 95);
    ha_hiss(&s, 0, 180, 34, 2);                         /* into the fountain */
    ha_tone(&s, ha_ms(20), 500, 1000, 160, 16, 40);
    ha_store(&s, SFX_JET, 185);
    for (int k = 0; k < 5; k++)                         /* a bee was there */
        ha_tone(&s, ha_ms(k * 34), 210 + (k & 1) * 26, 236 - (k & 1) * 26, 36, 40, 0);
    ha_store(&s, SFX_BEE, 174);
    ha_tone(&s, 0, 330, 880, 140, 30, 30);              /* a new bubble leaves the trunk */
    ha_tone(&s, ha_ms(130), 1320, 1320, 58, 24, 50);
    ha_store(&s, SFX_BORN, 190);
    ha_tone(&s, 0, 1760, 1500, 26, 30, 40);             /* the skin is nearly dry */
    ha_store(&s, SFX_TICK, 30);
    ha_tone(&s, 0, 392, 587, 130, 46, 0);               /* the elephant, glad */
    ha_tone(&s, 0, 790, 1180, 130, 18, 0);
    ha_tone(&s, ha_ms(125), 587, 554, 142, 46, 40);
    ha_tone(&s, ha_ms(125), 1174, 1108, 142, 18, 40);
    ha_store(&s, SFX_TOOT, 270);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {34, HA_VOL_CRASH, HA_VOL_ACTION, HA_VOL_ACTION, 52, 60, 70, 60, 46, 54};
    ha_play_slot(id, vol[id], x, id == SFX_POP || id == SFX_GATE);
}

/* the tune: the stroll, the lively one from garden HURRY_N on (the same waltz, faster, with a beat) */
static void music_update(void)
{
    int want = st == ST_PLAY && W.n >= HURRY_N ? 2 : 1;
    if (!opt_music) want = 0;
    if (want == music) return;
    if (music) ha_music(NULL, 0);
    if (want) ha_music(want == 2 ? "music/breeze.mod" : "music/tune.mod", 1);
    music = want;
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void new_run(int state)
{
    uint32_t seed = opt_seed_fixed ? opt_seed : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    world_init(&W, hu_players(), seed);
    if (state == ST_PLAY && (opt_gate || opt_garden >= 0)) world_start_at(&W, opt_gate, opt_garden);
    memset(B, 0, sizeof B);
    new_best = 0;
    run_best = W.players > 1 ? SV.best_multi : SV.best;     /* two elephants: another record */
    go(state);
}

static int is_bot(int p) { return p < opt_bot; }

/* the finger that counts, as a stage column (-1: none). The last one put down wins */
static int touch_update(void)
{
    int at = -1, age = 0;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (!t || !t->down) continue;
        touch = 1;
        if (at >= 0 && t->frames >= age) continue;
        age = t->frames;
        at = t->x - rs_screen_origin_x();
        at = at < ELE_LEFT ? ELE_LEFT : at > ELE_RIGHT ? ELE_RIGHT : at;
    }
    if (rs_pad(0)) touch = 0;
    return at;
}

static void read_input(int p, input *in, int finger)
{
    memset(in, 0, sizeof *in);
    if (is_bot(p)) {
        if (!opt_botstop || W.score < opt_botstop) bot_decide(&B[p], &W, p, opt_botlevel, opt_botpad, in);
        return;
    }
    uint16_t b = rs_pad(hu_player_pad(p));
    in->dx = ((b & RS_BTN_RIGHT) != 0) - ((b & RS_BTN_LEFT) != 0);
    in->blow = (b & BLOW_BTN) != 0;
    if (p == 0 && finger >= 0) in->go = 1, in->at = finger;
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int now = W.score > 65535 ? 65535 : W.score, m = hu_medal_of(W.score, medals);
    uint16_t *best = W.players > 1 ? &SV.best_multi : &SV.best;
    SV.runs++;
    if (m) SV.medals[m - 1]++;
    if (now > run_best) { run_best = now; new_best = 1; }
    if (now > *best) *best = (uint16_t)now;
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), %d gates, %d s", runs_done, rs_frame_count(), W.score, *best, W.gates, W.t / SEC);
    ha_play(HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void play_update(int finger)
{
    static const uint16_t pitch[PASS_MAX + 1] = {0x1000, 0x1000, 0x11f6, 0x142a};       /* each one more: a step up */
    static const char *const why[WHYS] = {"", "a thorn", "the path, its skin too dry", "a bee", "dried out"};
    input in[MAX_PLAYERS];
    for (int p = 0; p < MAX_PLAYERS; p++) memset(&in[p], 0, sizeof in[p]);
    for (int p = 0; p < W.players; p++) read_input(p, &in[p], p ? -1 : finger);
    world_step(&W, in);
    int ev = W.events, x = W.ev_x, blow = 0;
    for (int p = 0; p < W.players; p++) blow |= W.phase == PH_FLY && W.e[p].blow > 2;
    breath_t = blow ? breath_t + 1 : 0;
    if (breath_t % 12 == 1) sfx_at(SFX_BREATH, (int)((W.e[0].x - W.cam) / Q));
    if (ev & EV_BORN) sfx_at(SFX_BORN, x);
    if (ev & EV_IN) { ha_play_pitched(SFX_IN, HA_VOL_ACTION, x, pitch[W.aboard], 1); rs_log("passenger at frame %u (%d in)", rs_frame_count(), W.aboard); }
    if (ev & EV_GATE) { sfx_at(SFX_GATE, x); rs_log("gate %d at frame %u: score %d", W.gates, rs_frame_count(), W.score); }
    if (ev & EV_HOME) sfx_at(SFX_TOOT, x);
    if (ev & (EV_BOUNCE | EV_HEAD)) sfx_at(SFX_BOING, x);
    if (ev & EV_PATH) { ha_play_pitched(SFX_BOING, HA_VOL_UI, x, 0x0a00, 0); rs_log("the path at frame %u (%d s of skin left)", rs_frame_count(), W.fresh / SEC); }
    if (ev & EV_JET) sfx_at(SFX_JET, x);
    if (ev & EV_BEE) sfx_at(SFX_BEE, x);
    if (ev & EV_POP) { sfx_at(SFX_POP, x); hu_shake(3, 12); rs_log("pop at frame %u: %s", rs_frame_count(), why[W.why]); }
    if (W.phase == PH_FLY && W.fresh < DRY_WARN && W.fresh % (W.fresh < DRY_WARN / 2 ? 15 : 30) == 0) sfx_at(SFX_TICK, x);
    state_hash = (state_hash ^ (uint32_t)W.bx) * 16777619u;
    state_hash = (state_hash ^ (uint32_t)W.by) * 16777619u;
    state_hash = (state_hash ^ (uint32_t)(W.score * 131 + W.aboard * 7 + W.phase)) * 16777619u;
    for (int p = 0; p < W.players; p++) state_hash = (state_hash ^ (uint32_t)W.e[p].x) * 16777619u;
    if (W.over_t >= OVER_WAIT) game_over();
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
        play_update(-1);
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
        play_update(finger);
        break;
    case ST_OVER: {
        world_step(&W, idle);                   /* the garden goes on under the panel */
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
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, more sky and flowers (draw.c, DESIGN.md) */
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
    opt_botpad = rs_option_int("botpad", 0);
    opt_gate = rs_option_int("gate", 0);
    opt_garden = rs_option_int("garden", -1);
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
    rs_log("state: st=%d players=%d score=%d best=%d best2=%d runs=%d x=%d bx=%d by=%d t=%d gates=%d homes=%d aboard=%d "
           "fresh=%d blow=%d dir=%d phase=%d paused=%d hash=%08x",
           st, W.players, W.score, SV.best, SV.best_multi, runs_done, (int)(W.e[0].x / Q), (int)(W.bx / Q), (int)(W.by / Q), W.t,
           W.gates, W.homes, W.aboard, W.fresh, W.e[0].blow, W.e[0].dir, W.phase, paused, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(B); S(breath_t); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(touch);
    S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_botpad); S(opt_gate); S(opt_garden); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Elephant Breeze", "elephantbreeze", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 3,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: player 1's fingers, menus included */
    return &g;
}
