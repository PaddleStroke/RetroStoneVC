/*
 * Crumb Parade: the game flow (title, play, game over, pause), input, sound, save RAM, options, save states and the test
 * hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu; one press on the game-over
 * panel goes back to it.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; DESIGN.md "Controls"): a finger draws the scent where it goes, a tap on
 * the robin sends it off. The title: a tap starts.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=1          the bot plays (bot.c); botlevel=0..2; botpad=1 with a D-pad; botruns=N runs; botstop=S it gives up at S points
 *   seed=N         the run's gardens (default: from the frame of the first press)
 *   garden=N       start in garden N (1..18);  mirror=1  turned round;  stage=N  after N gardens;  ready=1  skip the title
 *   touch=1        the touch hints;  title=1  stay on the title whatever bot and ready say
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

#define LINE_BUTTONS (RS_BTN_A | RS_BTN_X | RS_BTN_Y)
#define HOME_BUTTONS (RS_BTN_B | RS_BTN_L | RS_BTN_R)

static int opt_bot, opt_botlevel, opt_botpad, opt_botstop, opt_botruns, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed, run_seed;
static world W;
static bot_mem BM;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int touch;                             /* the player last used a finger, not a pad */
static int finger;                            /* the finger that draws + 1 */
static int music;                             /* the tune that plays: 1 the march, 2 the hurried one */
static int line_t;                            /* frames since the pen's last scratch */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE];              /* start-up scratch (state_audit.txt) */

/* ---- save RAM: the best score, the medals (checked, versioned, committed at each game over) ------------------------- */
typedef struct save_data {
    char magic[4];
    uint8_t version, pad[3];
    uint16_t best, best_gardens;
    uint32_t runs;
    uint16_t medals[4];
    uint16_t sum;
} save_data;
static save_data SV;
static const char MAGIC[5] = "ANTP";      /* 4 letters of the game (tools/new_game.py) */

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
    /* version 2: the first lost ant ends the run (there were ten to lose): the bests of version 1 do not compare */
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
    ha_begin(&s, snd_buf, HA_RATE, 0x5eed1234u);
    ha_tone(&s, 0, 784, 790, 60, 44, 26);               /* a crumb: a small bell with a crunch in front */
    ha_tone(&s, 0, 1568, 1568, 40, 14, 14);
    ha_hiss(&s, 0, 16, 30, 1);
    ha_store(&s, SFX_FED, 60);
    for (int k = 0; k < 3; k++) {                       /* a berry */
        static const int f[3] = {1047, 1319, 1568};
        ha_tone(&s, ha_ms(k * 45), f[k], f[k], 90, 36, 44);
        ha_tone(&s, ha_ms(k * 45), f[k] * 2, f[k] * 2, 60, 10, 26);
    }
    ha_store(&s, SFX_BERRY, 140);
    ha_tone(&s, 0, 620, 200, 60, 52, 40);               /* plop, down it goes, a lower one after it */
    ha_hiss(&s, ha_ms(10), 80, 34, 2);
    ha_tone(&s, ha_ms(70), 380, 150, 60, 40, 30);
    ha_store(&s, SFX_WET, 112);
    ha_hiss(&s, 0, 40, 60, 2);                          /* flat */
    ha_tone(&s, 0, 240, 90, 90, 60, 40);
    ha_store(&s, SFX_FLAT, 80);
    ha_tone(&s, 0, 660, 520, 66, 34, 44);               /* "where are they?" */
    ha_tone(&s, ha_ms(62), 520, 390, 76, 32, 60);
    ha_store(&s, SFX_GONE, 140);
    for (int k = 0; k < 3; k++) ha_tone(&s, ha_ms(k * 60), 2300 + k * 160, 2900 - k * 90, 46, 24, 40);     /* the robin */
    ha_store(&s, SFX_CHIRP, 124);
    ha_tone(&s, 0, 900, 380, 40, 50, 18);
    ha_hiss(&s, 0, 14, 40, 1);
    ha_store(&s, SFX_PECK, 40);
    for (int k = 0; k < 4; k++) ha_hiss(&s, ha_ms(k * 44), 38, 46 - k * 9, 2);     /* off it goes */
    ha_tone(&s, 0, 2600, 3300, 120, 22, 90);
    ha_store(&s, SFX_SHOO, 124);
    ha_tone(&s, 0, 1240, 1500, 20, 13, 9);              /* the scent: a tick of the baton */
    ha_store(&s, SFX_LINE, 20);
    ha_tone(&s, 0, 1500, 700, 246, 20, 200);            /* something falls, far up */
    ha_store(&s, SFX_FALL, 250);
    ha_hiss(&s, 0, 235, 26, 1);                         /* the can */
    ha_hiss(&s, ha_ms(50), 150, 14, 0);
    ha_store(&s, SFX_RAIN, 240);
    ha_tone(&s, 0, 420, 600, 26, 18, 14);               /* an ant out of the nest */
    ha_store(&s, SFX_OUT, 24);
    ha_tone(&s, 0, 880, 1320, 50, 34, 30);
    ha_store(&s, SFX_PICK, 50);
    ha_tone(&s, 0, 698, 698, 200, 34, 150);             /* a note of the small band's fanfare: play_update() blows five */
    ha_tone(&s, 0, 349, 349, 200, 26, 130);
    ha_tone(&s, 0, 1397, 1397, 120, 12, 70);
    ha_hiss(&s, 0, 26, 18, 1);
    ha_store(&s, SFX_WIN, 200);
    ha_tone(&s, 0, 1047, 1047, 60, 32, 40);
    ha_tone(&s, ha_ms(56), 1397, 1397, 60, 32, 40);
    ha_tone(&s, ha_ms(112), 2093, 2093, 130, 30, 90);
    ha_store(&s, SFX_STREAK, 150);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {54, 80, 76, 88, 60, 66, 70, 80, 26, 66, 66, 22, 64, 88, 80};
    ha_play_slot(id, vol[id], x, id == SFX_BERRY || id == SFX_WIN);
}

static void music_update(void)
{
    int want = st == ST_PLAY && W.stage >= BIRD_FROM ? 2 : 1;
    if (!opt_music || want == music) return;
    ha_music(want == 2 ? "music/hurry.mod" : "music/march.mod", 1);
    music = want;
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void new_run(int state)
{
    int id = rs_option_int("garden", 0), stage = rs_option_int("stage", 0);
    run_seed = opt_seed_fixed ? opt_seed + (uint32_t)runs_done : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    world_init(&W, run_seed, SV.runs < 2);
    if (stage > 0 || id > 0) {
        W.stage = stage;
        world_garden(&W, id > 0 ? (id - 1) % GARDENS : 1 + stage % (GARDENS - 1), rs_option_int("mirror", 0));
    }
    memset(&BM, 0, sizeof BM);
    rs_rng_seed(&BM.rng, run_seed ^ 0xb07u);
    BM.garden = -1;
    new_best = 0;
    run_best = SV.best;
    finger = 0;
    go(state);
}

/* the finger that draws; a second one does nothing */
static void touch_update(input *in)
{
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (t && t->pressed) touch = 1;
        if (!t || !t->down || st != ST_PLAY || paused) {
            if (finger == i + 1) finger = 0;
            continue;
        }
        if (!finger) finger = i + 1;
        if (finger != i + 1) continue;
        in->touch = 1;
        stage_to_garden(t->x - rs_screen_origin_x(), t->y - rs_screen_origin_y(), &in->tu, &in->tv);
    }
    if (rs_pad(0)) touch = 0;
}

static void pad_update(input *in)
{
    uint16_t b = rs_pad(0);
    int x = !!(b & RS_BTN_RIGHT) - !!(b & RS_BTN_LEFT), y = !!(b & RS_BTN_DOWN) - !!(b & RS_BTN_UP);
    if (tall()) in->du = -y, in->dv = x;                /* the garden is turned, so is the pad */
    else in->du = x, in->dv = y;
    in->a = !!(b & LINE_BUTTONS);
    in->home = !!(rs_pad_pressed(0) & HOME_BUTTONS);
}

static void game_over(void)
{
    int m = run_medal(&W);
    SV.runs++;
    if (m) SV.medals[m - 1]++;
    if (W.score > run_best) { run_best = W.score; new_best = 1; }
    if (W.score > SV.best) SV.best = (uint16_t)(W.score > 65535 ? 65535 : W.score);
    if (W.stage > SV.best_gardens) SV.best_gardens = (uint16_t)W.stage;
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), %d gardens, %d fed, %d lost, %d s", runs_done, rs_frame_count(), W.score, SV.best, W.stage, W.fed, W.lost, W.frames / SEC);
    ha_play(HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void play_update(input *in)
{
    static const struct { int ev, sfx; } snd[] = {
        {EV_BERRY, SFX_BERRY}, {EV_WET, SFX_WET}, {EV_FLAT, SFX_FLAT}, {EV_GONE, SFX_GONE}, {EV_SCARE, SFX_GONE}, {EV_EATEN, SFX_PECK}, {EV_BIRD, SFX_CHIRP}, {EV_SHOO, SFX_SHOO},
        {EV_SHADOW, SFX_FALL}, {EV_RAIN, SFX_RAIN}, {EV_OUT, SFX_OUT}, {EV_PICK, SFX_PICK}, {EV_STREAK, SFX_STREAK}};
    static const int16_t pitch[8] = {0x1000, 0x11f6, 0x1429, 0x17f9, 0x1ae9, 0x2000, 0x23ec, 0x2852};      /* a crumb after the other: up the scale */
    if (opt_bot) {
        bot_decide(&W, &BM, opt_botlevel, opt_botpad, in);
        if (opt_botstop && W.score >= opt_botstop) memset(in, 0, sizeof *in);       /* it gives up */
    }
    world_step(&W, in);
    int x = sx_of(W.ev_u, W.ev_v);
    for (size_t i = 0; i < sizeof snd / sizeof snd[0]; i++)
        if (W.events & snd[i].ev) sfx_at(snd[i].sfx, x);
    if (W.events & EV_FED) ha_play_pitched(SFX_FED, 54, x, pitch[W.streak % 8], 0);
    static const int16_t fanfare[5] = {0x1000, 0x1429, 0x17f9, 0x1429, 0x2000};
    if (W.phase == PH_WIN && W.t <= 25 && W.t % 6 == 1) ha_play_pitched(SFX_WIN, 84, x, fanfare[W.t / 6], 1);
    if (W.events & EV_OVER) {
        ha_play_slot(SFX_HOUSE + HA_THUD, HA_VOL_CRASH, x, 1);
        hu_shake(3, 12);                        /* house rule: shake on a hit only */
        rs_log("an ant lost at frame %u: %s", rs_frame_count(), W.events & EV_WET ? "water" : W.events & EV_FLAT ? "the shoe" : W.events & EV_EATEN ? "the robin" : "the grass");
    } else if (W.events & EV_STOMP) {
        ha_play_slot(SFX_HOUSE + HA_THUD, 62, x, 0);
    }
    for (int i = 0; i < ANTS && W.phase == PH_PLAY; i++)        /* a red "!": it calls */
        if (W.a[i].st == AS_WALK && W.a[i].wait == 1 && edge_left(&W, &W.a[i]) < EDGE_RED && edge_left(&W, &W.a[i]) % 18 == 0)
            ha_play_pitched(SFX_GONE, 62, sx_of((int)(W.a[i].u / Q8), (int)(W.a[i].v / Q8)), 0x1429, 0);
    if (W.events & EV_NEXT) ha_play(HA_SWISH);
    line_t++;
    if ((W.events & EV_LINE) && line_t >= 5) sfx_at(SFX_LINE, sx_of((int)(W.pen_u / Q8), (int)(W.pen_v / Q8))), line_t = 0;
    if (W.events & EV_WIN) rs_log("garden %d%s fed at frame %u: %d waited, score %d", W.id + 1, W.mirror ? " turned" : "", rs_frame_count(), W.scares_here, W.score);
    state_hash = (state_hash ^ (uint32_t)(W.pen_u * 211 + W.pen_v + W.head * 7)) * 16777619u;
    for (int i = 0; i < ANTS; i++) if (W.a[i].st) state_hash = (state_hash ^ (uint32_t)(W.a[i].u * 211 + W.a[i].v * 3 + W.a[i].ang)) * 16777619u;
    state_hash = (state_hash ^ (uint32_t)(W.score * 131 + W.scares * 7 + W.phase)) * 16777619u;
    if (W.phase == PH_LOST && W.t >= LOST_T) game_over();
}

static void game_update(void)
{
    input in;
    memset(&in, 0, sizeof in);
    if (st == ST_PLAY && (rs_pad_pressed(0) & (RS_BTN_SELECT | RS_BTN_START))) {
        paused = !paused;
        ha_play(HA_PAUSE);
    }
    touch_update(&in);
    pad_update(&in);
    music_update();
    if (paused) return;
    hu_shake_step();
    switch (st) {
    case ST_TITLE:
        if ((hu_title_update() & HU_TITLE_START) || rs_touch_tap(NULL, NULL) || (opt_bot && st_t >= BOT_START)) {
            ha_play(HA_CONFIRM);
            new_run(ST_PLAY);
        }
        break;
    case ST_PLAY:
        play_update(&in);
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
    view v = {st, st_t, run_best, new_best, paused, touch, finger, SV.best_gardens <= BIRD_FROM + 1};      /* (the hand on the robin: until he got past the first) */
    draw_frame(&W, &v);
}

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, the garden turned (ground.c, DESIGN.md) */
    save_load();
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    sound_init();
    draw_init();                                /* hu_init (draw.c) */
    hu_title_cfg tc = {RS_BTN_START, 1, HTR(PLAY), NULL, 0};
    hu_title_setup(&tc);
    opt_bot = rs_option_int("bot", 0);
    opt_botlevel = rs_option_int("botlevel", 1);
    if (opt_botlevel < 0 || opt_botlevel >= BOT_LEVELS) opt_botlevel = 1;
    opt_botpad = rs_option_int("botpad", 0);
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
    rs_log("state: st=%d stage=%d garden=%d phase=%d u=%d v=%d waited=%d score=%d best=%d fed=%d lost=%d need=%d streak=%d dots=%d drawn=%d "
           "runs=%d paused=%d hash=%08x",
           st, W.stage, W.id + 1, W.phase, (int)(W.pen_u / Q8), (int)(W.pen_v / Q8), W.scares, W.score, SV.best, W.fed, W.lost, W.need, W.streak,
           (int)(W.head - W.tail), W.drawn, runs_done, paused, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(BM); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(run_seed);
    S(touch); S(finger); S(music); S(line_t); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_botpad); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Crumb Parade", "antparade", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded,
                              3,                    /* state_version: 2 since the first lost ant is the end, 3: the sprites' tiles moved */
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: the finger draws, taps on the menus */
    return &g;
}
