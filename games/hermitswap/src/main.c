/*
 * Hermit Swap: the game flow (title, play, game over, pause), input, sound, save RAM, options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hermitswap/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu; A (or an extra START INPUT) starts
 * the run at once, one press on the game-over panel (hu_over_back) goes back to the title.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; DESIGN.md "Controls"): a tap on the title starts, a tap on the game-over
 * panel goes back. In a run the right half of the screen jumps (held: higher, or a glide), the left half swaps the shells.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=1          the bot plays (bot.c); botlevel=0..3; botruns=N runs; botstop=S stops at S
 *   seed=N         a fixed beach (default: from the frame of the first press)
 *   ready=1        skip the title;  touch=1  the hints for a finger
 *   worn=N, claw=N a run starts with these shells (1 wheel, 2 cork, 3 bell);  time=S  with the tide of second S
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

#define JUMP_BTNS     (RS_BTN_A | RS_BTN_UP | RS_BTN_R)
#define SWAP_BTNS     (RS_BTN_B | RS_BTN_Y | RS_BTN_X | RS_BTN_L | RS_BTN_DOWN)
#define START_INPUTS  (RS_BTN_B | RS_BTN_X | RS_BTN_Y | RS_BTN_UP | RS_BTN_START)

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_time, opt_worn, opt_claw, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed;
static world W;
static botmind mind;
static int st, st_t, paused, new_best, runs_done;
static int run_best, run_flag;                /* the record and its place when the run started (a replay never sees a newer one) */
static int passed;                            /* the crab has gone by that flag */
static int touch;                             /* the player last used a finger (the hints), not a pad */
static int music;                             /* the tune playing: 0 none, 1 the stroll, 2 the hurried one */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE];              /* start-up scratch (state_audit.txt) */

/* ---- save RAM: the best score (house convention: checked, versioned, committed at each game over) -------------- */
typedef struct save_data {
    char magic[4];
    uint8_t version, pad[3];
    uint16_t best, unused;
    uint32_t runs;
    int32_t far;                /* px: where the best run ended (a flag stands there) */
    uint16_t medals[4];
    uint16_t sum;
} save_data;
static save_data SV;
static const char MAGIC[5] = "HERM";      /* 4 letters of the game (tools/new_game.py) */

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
    if (memcmp(SV.magic, MAGIC, 4) || SV.version != 1 || SV.sum != save_sum(&SV)) {
        memset(&SV, 0, sizeof SV);
        memcpy(SV.magic, MAGIC, 4);
        SV.version = 1;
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
    ha_begin(&s, snd_buf, HA_RATE, 0x5eed1234u);
    ha_tone(&s, 0, 420, 860, 80, 44, 44);               /* a bare crab hops: a chirp */
    ha_store(&s, SFX_HOP, 85);
    ha_tone(&s, 0, 150, 300, 52, 60, 29);               /* the wheel: rubber */
    ha_tone(&s, ha_ms(45), 320, 170, 79, 44, 34);
    ha_store(&s, SFX_BOING, 130);
    ha_hiss(&s, 0, 11, 40, 0);                          /* the cork: out of a bottle */
    ha_tone(&s, 0, 300, 1250, 48, 70, 19);
    ha_tone(&s, ha_ms(38), 900, 640, 56, 24, 24);
    ha_store(&s, SFX_POP, 100);
    ha_tone(&s, 0, 392, 390, 266, 52, 75);              /* the bell: a strike and what hums after it */
    ha_tone(&s, 0, 784, 782, 255, 30, 68);
    ha_tone(&s, 0, 933, 930, 261, 26, 63);
    ha_tone(&s, 0, 1176, 1172, 207, 20, 48);
    ha_tone(&s, 0, 2110, 2100, 81, 18, 21);
    ha_store(&s, SFX_DONG, 270);
    ha_tone(&s, 0, 660, 990, 44, 44, 35);               /* a swap: two shells knock */
    ha_tone(&s, ha_ms(42), 990, 1320, 61, 44, 35);
    ha_hiss(&s, ha_ms(38), 14, 26, 0);
    ha_store(&s, SFX_SWAP, 110);
    ha_tone(&s, 0, 523, 523, 43, 40, 29);               /* a shell in the claw */
    ha_tone(&s, ha_ms(36), 659, 659, 43, 40, 29);
    ha_tone(&s, ha_ms(73), 880, 880, 63, 40, 40);
    ha_store(&s, SFX_PICK, 140);
    ha_tone(&s, 0, 1319, 1319, 96, 30, 29);             /* a pearl (pitched up along a row) */
    ha_tone(&s, 0, 2638, 2638, 55, 12, 18);
    ha_store(&s, SFX_PEARL, 100);
    ha_hiss(&s, 0, 126, 76, 2);                         /* a wall falls to sand */
    ha_hiss(&s, 0, 43, 50, 0);
    ha_tone(&s, 0, 140, 60, 104, 60, 38);
    ha_store(&s, SFX_SMASH, 130);
    ha_hiss(&s, 0, 35, 80, 0);                          /* a shell breaks */
    ha_tone(&s, 0, 720, 240, 116, 50, 39);
    ha_tone(&s, ha_ms(53), 430, 150, 117, 44, 44);
    ha_hiss(&s, ha_ms(53), 53, 40, 1);
    ha_store(&s, SFX_CRACK, 175);
    ha_hiss(&s, 0, 141, 56, 1);                         /* into a pool */
    ha_tone(&s, ha_ms(27), 420, 160, 112, 36, 41);
    ha_store(&s, SFX_SPLASH, 145);
    ha_tone(&s, 0, 1150, 1500, 55, 30, 0);              /* a gull */
    ha_tone(&s, ha_ms(57), 1500, 960, 123, 34, 68);
    ha_store(&s, SFX_GULL, 185);
    ha_hiss(&s, 0, 201, 60, 3);                         /* the tide breaks */
    ha_hiss(&s, ha_ms(46), 152, 34, 1);
    ha_tone(&s, 0, 90, 46, 195, 60, 93);
    ha_store(&s, SFX_SURF, 205);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx(int id)
{
    static const uint8_t vol[SFX_COUNT] = {62, 70, 74, HA_VOL_ACTION, 76, HA_VOL_ACTION, 60, 96, HA_VOL_CRASH, 72, 46, 84};
    ha_play_slot(id, vol[id], CRAB_X, id == SFX_DONG || id == SFX_SPLASH);
}

/* the tune: the stroll, the lively one from HURRY_T of a run on (the same melody, faster, with a beat) */
static void music_update(void)
{
    int want = (st == ST_PLAY || st == ST_DEAD) && W.t >= HURRY_T ? 2 : 1;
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
    world_init(&W, seed);
    W.t = opt_time * SEC;
    W.c.worn = opt_worn & 3, W.c.claw = opt_claw & 3;
    memset(&mind, 0, sizeof mind);
    new_best = 0, passed = 0;
    run_best = SV.best, run_flag = (int)SV.far;
    go(state);
}

/* the fingers: the right half of the screen jumps while it is held, the left half swaps when it is touched */
static input touch_update(void)
{
    input in = {0, 0};
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (!t || !t->down) continue;
        touch = 1;
        if (rs_touch_half(t->x0) == RS_TOUCH_RIGHT) in.jump = 1;
        else if (t->pressed) in.swap = 1;
    }
    if (rs_pad(0)) touch = 0;
    return in;
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int score = W.score > 65535 ? 65535 : W.score;
    SV.runs++;
    int m = hu_medal_of(score, medals);
    if (m) SV.medals[m - 1]++;
    if (score > run_best) { run_best = score; new_best = 1; }
    if (score > SV.best) SV.best = (uint16_t)score, SV.far = W.c.x >> 8;
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), %d s", runs_done, rs_frame_count(), score, SV.best, W.t / SEC);
    ha_play(HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void play_update(input finger)
{
    input in = finger;
    if (opt_bot) {
        in.jump = in.swap = 0;
        if (!opt_botstop || W.score < opt_botstop) in = bot_decide(&W, &mind, opt_botlevel);
    } else {
        in.jump |= (rs_pad(0) & JUMP_BTNS) != 0;
        in.swap |= (rs_pad_pressed(0) & SWAP_BTNS) != 0;
    }
    int gap = tide_gap(&W);
    world_step(&W, in);
    int ev = W.events;
    if (ev & EV_JUMP) sfx(W.c.worn == SH_WHEEL ? SFX_BOING : W.c.worn == SH_CORK ? SFX_POP : SFX_HOP);
    if (ev & EV_SWAP) sfx(SFX_SWAP);
    if (ev & EV_PICK) sfx(SFX_PICK);
    if (ev & EV_PEARL) {                                /* a row of pearls climbs the scale */
        static const uint16_t pitch[8] = {0x1000, 0x11f6, 0x142a, 0x17f9, 0x1ae9, 0x2000, 0x23ec, 0x2854};
        ha_play_pitched(SFX_PEARL, 60, CRAB_X, pitch[W.run_p > 8 ? 7 : W.run_p - 1], 1);
    }
    if (ev & EV_DONG) sfx(SFX_DONG);
    if (ev & EV_SMASH) sfx(SFX_SMASH);                  /* (no shake: house rule, only when the crab is hit) */
    if (ev & EV_BREAK) { sfx(SFX_CRACK); hu_shake(3, 12); rs_log("a shell lost at frame %u", rs_frame_count()); }
    if (ev & EV_SPLASH) sfx(SFX_SPLASH);
    if (ev & EV_GULL) sfx(SFX_GULL);
    if ((ev & EV_TIDE) || (gap >= 150 && tide_gap(&W) < 150) || (gap >= 70 && tide_gap(&W) < 70) || (W.over_t == 1 && W.washed)) sfx(SFX_SURF);
    if (W.over_t == 1) { ha_play(HA_THUD); if (!W.washed) sfx(SFX_CRACK); hu_shake(3, 12); }
    if (!passed && run_flag > 200 && (W.c.x >> 8) > run_flag) passed = 1, ha_play(HA_MEDAL);
    state_hash = (state_hash ^ (uint32_t)W.c.x) * 16777619u;
    state_hash = (state_hash ^ (uint32_t)(W.c.y + W.c.worn * 7 + W.c.claw)) * 16777619u;
    state_hash = (state_hash ^ (uint32_t)(W.score * 131) ^ (uint32_t)W.tide) * 16777619u;
    if (st == ST_PLAY && W.over_t) go(ST_DEAD);
    if (st == ST_DEAD && W.over_t >= END_WAIT) game_over();
}

static void title_update(void)
{
    if ((hu_title_update() & HU_TITLE_START) || rs_touch_tap(NULL, NULL) || (opt_bot && st_t >= BOT_START)) {
        input none = {0, 0};
        ha_play(HA_CONFIRM);
        new_run(ST_PLAY);
        W.c.held = 1;                                   /* the press that starts is not a jump */
        play_update(none);
    }
}

static void game_update(void)
{
    if (st == ST_PLAY && (rs_pad_pressed(0) & (RS_BTN_SELECT | RS_BTN_START))) {
        paused = !paused;
        ha_play(HA_PAUSE);
    }
    input finger = touch_update();
    music_update();
    if (paused) return;
    hu_shake_step();
    static const input idle;
    switch (st) {
    case ST_TITLE:
        title_update();
        break;
    case ST_PLAY:
    case ST_DEAD:
        play_update(finger);
        break;
    case ST_OVER: {
        world_step(&W, idle);                   /* the sea goes on under the panel */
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

static void game_draw(void) { draw_frame(&W, st, st_t, run_best, new_best, run_flag, paused, touch); }

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, more sky and sand (draw.c, DESIGN.md) */
    save_load();
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    sound_init();
    draw_init();                                /* hu_init (draw.c) */
    hu_title_cfg tc = {START_INPUTS, 1, HTR(PLAY), NULL, 0};
    hu_title_setup(&tc);
    opt_bot = rs_option_int("bot", 0);
    opt_botlevel = rs_option_int("botlevel", 1);
    opt_time = rs_option_int("time", 0);
    opt_worn = rs_option_int("worn", 0);
    opt_claw = rs_option_int("claw", 0);
    touch = rs_option_int("touch", 0);
    opt_botruns = rs_option_int("botruns", 1);
    opt_botstop = rs_option_int("botstop", 0);
    opt_seed_fixed = rs_option("seed") != NULL;
    opt_seed = (uint32_t)rs_option_int("seed", 0x5eed);
    if (rs_option_int("title", 0)) opt_bot = 0;
    new_run(rs_option_int("ready", 0) && !rs_option_int("title", 0) ? ST_PLAY : ST_TITLE);
}

static void game_shutdown(void)
{
    if (!rs_option_int("dump", 0)) return;
    rs_log("state: st=%d score=%d best=%d far=%d runs=%d x=%d y=%d t=%d worn=%d claw=%d swaps=%d pearls=%d broken=%d smashed=%d gap=%d "
           "paused=%d hash=%08x", st, W.score, SV.best, (int)SV.far, runs_done, (int)(W.c.x >> 8), (int)(W.c.y >> 8), W.t, W.c.worn, W.c.claw,
           W.swaps, W.pearls, W.broken, W.smashed, tide_gap(&W), paused, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(mind); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(run_flag); S(passed); S(touch);
    S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_time); S(opt_worn); S(opt_claw); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Hermit Swap", "hermitswap", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 1,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: the fingers, menus included */
    return &g;
}
