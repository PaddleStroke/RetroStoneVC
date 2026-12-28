/*
 * Moonlit Squeak: the game flow (title, play, game over, pause), input, sound, save RAM, options, save states and the test
 * hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moonlitsqueak/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. A (or an extra START INPUT) starts
 * the run at once; one press on the game-over panel (hu_over_back) goes BACK TO THE TITLE.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; DESIGN.md "Controls"): a finger put down anywhere squeaks, at once; the
 * same finger slid up and down steers, as far as it moves (not to where it is); held still it is silence. A second finger
 * squeaks without letting go of the first. A tap on the title starts, a tap on the game-over panel goes back.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=1          the bot plays (bot.c); botlevel=0..7; botruns=N runs; botstop=S sleeps from a score on
 *   seed=N         a fixed cave (default: from the frame of the first press)
 *   ready=1        skip the title;  touch=1  the hints for a finger;  god=1  nothing hurts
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

/* A (B, X, Y, L, R) squeaks, Up and Down steer; Select (or Start in a run) pauses */
#define SQUEAK_BUTTONS (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y | RS_BTN_L | RS_BTN_R)
#define START_INPUTS   (RS_BTN_B | RS_BTN_X | RS_BTN_Y | RS_BTN_UP | RS_BTN_DOWN | RS_BTN_START)
#define GAIN_NUM 4              /* px the bat flies for each 3 of the finger */
#define GAIN_DEN 3

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_time, opt_seed_fixed, opt_music, opt_sound, opt_god;
static uint32_t opt_seed;
static world W;
static bot_mem B;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int touch;                             /* the player last used a finger (the hints), not a pad */
static int steered, taught;                   /* the player has steered; has squeaked in the dark in an earlier run */
static int lead;                              /* the finger that steers (its slot), -1: none */
static uint8_t finger[RS_TOUCH_MAX];          /* 1: a finger that went down while the run was playing */
static int lead_y;                            /* where that finger was, screen px, when the bat was at lead_goal */
static int32_t lead_goal;
static int music;                             /* the tune playing: 0 none, 1 the calm one, 2 the deep one */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE / 2];          /* start-up scratch (state_audit.txt) */

/* ---- save RAM: the best score (house convention: checked, versioned, committed at each game over) -------------- */
typedef struct save_data {
    char magic[4];
    uint8_t version, pad[3];
    uint16_t best, best_moth;
    uint32_t runs;
    uint16_t medals[4];
    uint16_t sum;
} save_data;
static save_data SV;
#define SAVE_VERSION 2                    /* 2: one knock ends the run (the scores of three hearts do not compare) */
static const char MAGIC[5] = "MOON";      /* 4 letters of the game (tools/new_game.py) */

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
/* the low and the soft ones at half the rate: half the sample memory (with the house set they come to 60 of the 64 KiB) */
static void store_half(ha_synth *s, int slot, int ms)
{
    int n = ha_ms(ms) / 2;
    if (n > s->len / 2) n = s->len / 2;
    for (int i = 0; i < n; i++) s->buf[i] = (int16_t)((s->buf[i * 2] + s->buf[i * 2 + 1]) / 2);
    rs_sample_pcm16(slot, s->buf, n, HA_RATE / 2, -1);
    memset(s->buf, 0, (size_t)s->len * sizeof *s->buf);
}

static void sound_init(void)
{
    ha_synth s;
    ha_begin(&s, snd_buf, HA_RATE / 2, 0x5eed3333u);
    ha_tone(&s, 0, 1750, 2350, 44, 40, 40);             /* the squeak: two quick chirps, round, not shrill */
    ha_tone(&s, ha_ms(52), 2100, 2700, 52, 34, 34);
    ha_store(&s, SFX_SQUEAK, 125);
    ha_tone(&s, 0, 660, 880, 46, 46, 40);               /* a moth: a little gulp (pitched up by what it is worth) */
    ha_tone(&s, ha_ms(40), 990, 1320, 70, 40, 40);
    ha_store(&s, SFX_EAT, 130);
    ha_tone(&s, 0, 784, 784, 90, 40, 60);               /* the golden one: four notes up */
    ha_tone(&s, ha_ms(70), 988, 988, 90, 40, 60);
    ha_tone(&s, ha_ms(140), 1175, 1175, 90, 40, 60);
    ha_tone(&s, ha_ms(210), 1568, 1568, 200, 42, 90);
    store_half(&s, SFX_GOLD, 420);
    ha_tone(&s, 0, 1400, 2300, 60, 26, 30);             /* it flees: a flutter going away */
    ha_tone(&s, ha_ms(70), 1600, 2600, 60, 20, 30);
    ha_tone(&s, ha_ms(140), 1800, 2900, 60, 14, 30);
    ha_store(&s, SFX_FLEE, 210);
    ha_tone(&s, 0, 392, 370, 110, 56, 80);              /* an owl: hoo, hoo-hoo */
    ha_tone(&s, ha_ms(140), 392, 380, 70, 50, 60);
    ha_tone(&s, ha_ms(225), 392, 340, 160, 56, 100);
    store_half(&s, SFX_WAKE, 400);
    ha_hiss(&s, 0, 260, 50, 2);                         /* it comes: air through feathers */
    ha_tone(&s, 0, 300, 170, 240, 24, 0);
    store_half(&s, SFX_DASH, 270);
    for (int k = 0; k < 4; k++) ha_hiss(&s, ha_ms(k * 62), 40, 34, 1);          /* a loose stone: grit */
    store_half(&s, SFX_SHAKE, 240);
    ha_hiss(&s, 0, 170, 58, 1);                         /* on the floor */
    ha_tone(&s, 0, 170, 90, 120, 50, 40);
    store_half(&s, SFX_CRUMBLE, 190);
    ha_tone(&s, 0, 1319, 1319, 370, 34, 150);           /* a crystal: a clear chord */
    ha_tone(&s, ha_ms(60), 1760, 1760, 330, 28, 150);
    ha_tone(&s, ha_ms(120), 2637, 2637, 280, 20, 120);
    store_half(&s, SFX_SING, 420);
    ha_tone(&s, 0, 240, 110, 150, 70, 50);              /* a knock */
    ha_hiss(&s, 0, 90, 40, 2);
    store_half(&s, SFX_KNOCK, 170);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {58, 72, HA_VOL_ACTION, 50, 80, 70, 60, 70, 70, HA_VOL_CRASH};
    ha_play_slot(id, vol[id], x, id == SFX_SQUEAK || id == SFX_SING || id == SFX_CRUMBLE || id == SFX_WAKE);
}

/* the tune: the calm one, the deep one from the third cave of a run on (the same melody, faster, with a soft drum) */
static void music_update(void)
{
    int want = (st == ST_PLAY || st == ST_DEAD) && W.stage >= 2 ? 2 : 1;
    if (!opt_music) want = 0;
    if (want == music) return;
    if (music) ha_music(NULL, 0);
    if (want) ha_music(want == 2 ? "music/deep.mod" : "music/tune.mod", 1);
    music = want;
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void new_run(int state)
{
    uint32_t seed = opt_seed_fixed ? opt_seed : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    if (state == ST_TITLE) world_demo(&W, seed = 31);
    else world_init(&W, seed);
    bot_reset(&B, seed + 1);
    if (state == ST_PLAY) W.t = opt_time * SEC;
    new_best = steered = 0;
    lead = -1;
    memset(finger, 0, sizeof finger);
    run_best = SV.best;
    taught = SV.runs > 0;
    go(state);
}

/* the fingers, every update: put down: a squeak; slid: the height to fly to */
static void touch_update(input *in)
{
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (t && t->pressed) touch = 1;
        if (!t || !t->down || st != ST_PLAY || paused) {
            finger[i] = 0;
            if (lead == i) lead = -1;
            continue;
        }
        if (t->pressed) finger[i] = 1, in->squeak = 1;
    }
    for (int i = 0; i < RS_TOUCH_MAX && lead < 0; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (!t || !finger[i]) continue;
        lead = i, lead_y = t->y, lead_goal = W.y;       /* it holds the bat where the bat is */
    }
    if (lead >= 0) {
        int y = rs_touch(lead)->y, lo = (CAVE_TOP + 4) * Q8, hi = (CAVE_BOT - 4) * Q8;
        int32_t goal = lead_goal + (y - lead_y) * Q8 * GAIN_NUM / GAIN_DEN;
        if (W.scrape && (goal - W.y) * W.scrape_y > 6 * Q8) goal = lead_goal = W.y + W.scrape_y * 6 * Q8, lead_y = y;    /* on the rock: the way back starts at once */
        if (goal < lo) goal = lead_goal = lo, lead_y = y;       /* past the end: the way back starts at once */
        if (goal > hi) goal = lead_goal = hi, lead_y = y;
        if (y - lead_y > 6 || lead_y - y > 6) steered = 1;
        in->follow = 1, in->goal = goal;
    }
    if (rs_pad(0)) touch = 0;
}

static void read_input(input *in)
{
    *in = (input){0};
    if (opt_bot) {
        if (opt_botstop && W.score >= opt_botstop) return;
        bot_decide(&W, &B, opt_botlevel, in);
        if (W.t >= 200) steered = 1;                    /* (it knows how: no arrows) */
        return;
    }
    uint16_t b = rs_pad(0);
    in->dir = ((b & RS_BTN_DOWN) != 0) - ((b & RS_BTN_UP) != 0);
    in->squeak = (rs_pad_pressed(0) & SQUEAK_BUTTONS) != 0;
    if (in->dir) steered = 1;
    touch_update(in);
    in->pad = !touch;
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int m = hu_medal_of(W.score, medals), score = W.score > 65535 ? 65535 : W.score;
    SV.runs++;
    if (m) SV.medals[m - 1]++;
    if (score > run_best) { run_best = score; new_best = 1; }
    if (score > SV.best) SV.best = (uint16_t)score;
    if (W.best_moth > SV.best_moth) SV.best_moth = (uint16_t)W.best_moth;
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), %d s", runs_done, rs_frame_count(), W.score, SV.best, W.t / SEC);
    ha_play(HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void play_sounds(void)
{
    static const uint16_t pitch[5] = {0x1000, 0x1000, 0x11f6, 0x142a, 0x17f9};  /* do, re, mi, sol: 1, 2, 3, 4 */
    int e = W.events, x = BAT_X;
    static const uint16_t chirp[4] = {0x1000, 0xf20, 0x10c0, 0xf90};           /* heard once a second: never twice the same */
    if (e & EV_SQUEAK) ha_play_pitched(SFX_SQUEAK, 50, x, chirp[W.squeaks & 3], 1);
    if (e & EV_EAT) ha_play_pitched(SFX_EAT, 72, x, pitch[W.ate > 4 ? 4 : W.ate], 0);
    if (e & (EV_GOLD | EV_FIG)) sfx_at(SFX_GOLD, x);
    if (e & EV_FLEE) sfx_at(SFX_FLEE, x + 90);
    if (e & (EV_WAKE | EV_REAIM)) sfx_at(SFX_WAKE, x + 90);
    if (e & EV_DASH) sfx_at(SFX_DASH, x + 120);
    if (e & EV_SCRAPE) ha_play_slot(SFX_SHAKE, 34, x, 0);
    if (e & EV_SHAKE) sfx_at(SFX_SHAKE, x + 50);
    if (e & EV_CRUMBLE) sfx_at(SFX_CRUMBLE, x + 20);
    if (e & EV_SING) sfx_at(SFX_SING, x + 50);
    if (e & EV_HALL) ha_play(HA_CONFIRM);
    if (e & EV_KNOCK) {
        sfx_at(SFX_KNOCK, x);
        hu_shake(3, 12);                                /* house rule: shake on a hit only, <= 4 px, <= 16 frames */
        rs_log("knock at frame %u (%d %d %d)", rs_frame_count(), W.knocks[0], W.knocks[1], W.knocks[2]);
    }
}

static void play_update(void)
{
    input in;
    read_input(&in);
    if (opt_god) W.safe = 2;
    world_step(&W, &in);
    if (st == ST_TITLE) return;
    play_sounds();
    state_hash = (state_hash ^ (uint32_t)(W.y + W.score * 131 + W.over_t)) * 16777619u;
    state_hash = (state_hash ^ (uint32_t)W.cam) * 16777619u;
    if (st == ST_PLAY && W.over_t) go(ST_DEAD);
    if (st == ST_DEAD && W.over_t >= OVER_T) game_over();
}

/* the title: the good bot flies through a cave of its own, unhurt, for ever */
static void title_update(void)
{
    input in;
    bot_decide(&W, &B, 2, &in);
    int lo = (DEMO_Y - 9) * Q8, hi = (DEMO_Y + 9) * Q8; /* never over the logo nor the texts */
    in.follow = 1, in.goal = in.goal < lo ? lo : in.goal > hi ? hi : in.goal;
    W.safe = 2;
    world_step(&W, &in);
    if (W.t > 50 * SEC) { int t = st_t; new_run(ST_TITLE); st_t = t; }
    int ev = hu_title_update(), tap = rs_touch_tap(NULL, NULL);
    if (ev & HU_TITLE_START) touch = 0;
    if (tap) touch = 1;                                 /* the hints show a finger from the first moment on */
    if ((ev & HU_TITLE_START) || tap || (opt_bot && st_t >= BOT_START)) {
        ha_play(HA_CONFIRM);
        new_run(ST_PLAY);
    }
}

static void game_update(void)
{
    if (st == ST_PLAY && (rs_pad_pressed(0) & (RS_BTN_SELECT | RS_BTN_START))) {
        paused = !paused;
        ha_play(HA_PAUSE);
    }
    music_update();
    if (paused) {
        input in = {0};
        touch_update(&in);
        return;
    }
    hu_shake_step();
    switch (st) {
    case ST_TITLE:
        title_update();
        break;
    case ST_PLAY:
    case ST_DEAD:
        play_update();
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

static void game_draw(void)
{
    view v = {.state = st, .st_t = st_t, .best = run_best, .new_best = new_best, .paused = paused, .touch = touch, .steered = steered, .taught = taught};
    draw_frame(&W, &v);
}

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, more night, more ground (draw.c, DESIGN.md) */
    save_load();
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    sound_init();
    draw_init();                                /* hu_init (draw.c) */
    hu_title_cfg tc = {START_INPUTS, 1, HTR(PLAY), NULL, 0};
    hu_title_setup(&tc);
    opt_bot = rs_option_int("bot", 0) > 0;
    opt_botlevel = rs_option_int("botlevel", 1);
    opt_time = rs_option_int("time", 0);
    opt_god = rs_option_int("god", 0);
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
    rs_log("state: st=%d score=%d best=%d runs=%d over=%d y=%d t=%d squeaks=%d moths=%d golds=%d wakes=%d moon=%d stage=%d "
           "knocks=%d,%d,%d steered=%d finger=%d paused=%d hash=%08x",
           st, W.score, SV.best, runs_done, W.over_t, (int)(W.y / Q8), W.t, W.squeaks, W.moths, W.golds, W.wakes, world_moon(&W), W.stage,
           W.knocks[0], W.knocks[1], W.knocks[2], steered, touch, paused, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(B); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(touch); S(steered); S(taught); S(lead); S(finger);
    S(lead_y); S(lead_goal); S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_time); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound); S(opt_god);
    draw_state();
    hu_state();                                 /* the kit */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Moonlit Squeak", "moonlitsqueak", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 2,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: the fingers, menus included */
    return &g;
}
