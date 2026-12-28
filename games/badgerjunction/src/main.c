/*
 * Badger Junction: the game flow (title, play, game over, pause), input, sound, save RAM, options, save states and the test
 * hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu; one press on the game-over
 * panel goes back to it.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; DESIGN.md "Controls"): a finger that comes down throws the nearest switch.
 * The title: a tap starts.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=1          the bot plays (bot.c); botlevel=0..4; botpad=1 with a D-pad; botruns=N runs; botstop=S it gives up at S points
 *   seed=N         the run's trains (default: from the frame of the first press)
 *   sent=N         as after N trains;  ready=1  skip the title
 *   touch=1        the touch hints;  title=1  stay on the title whatever bot and ready say
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

#define THROW_BUTTONS (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y)
#define TAP_REACH    58                         /* px from the middle of a switch that a finger may be */
#define RUSH_FROM    45                         /* trains sent when the music hurries */
#define HAND_RUNS    3                          /* so many runs begin with the hand, and all until so many trains came home in one */

static int opt_bot, opt_botlevel, opt_botpad, opt_botstop, opt_botruns, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed, run_seed;
static bj_world W;
static bj_bot BM;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int touch;                             /* the player last used a finger, not a pad */
static int music;                             /* the tune that plays: 1 the day's, 2 the hurried one */
static int row_n, row_t;                      /* trains home one soon after the other: their bells climb */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE];              /* start-up scratch (state_audit.txt) */

/* ---- save RAM: the best score, the medals (checked, versioned, committed at each game over) ------------------------- */
typedef struct save_data {
    char magic[4];
    uint8_t version, pad[3];
    uint16_t best, best_home;
    uint32_t runs;
    uint16_t medals[4];
    uint16_t sum;
} save_data;
static save_data SV;
static const char MAGIC[5] = "BJCT";      /* 4 letters of the game (tools/new_game.py) */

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
/* ... stored at half the rate: all of them have to fit in 64 KiB with the house's */
static void store_half(ha_synth *s, int slot, int ms)
{
    int n = ms * HA_RATE / 2000;
    for (int i = 0; i < n; i++) s->buf[i] = (int16_t)((s->buf[i * 2] + s->buf[i * 2 + 1]) / 2);
    rs_sample_pcm16(slot, s->buf, n, HA_RATE / 2, -1);
    memset(s->buf, 0, (size_t)s->len * sizeof *s->buf);
}

static void sound_init(void)
{
    ha_synth s;
    ha_begin(&s, snd_buf, HA_RATE, 0x5eed1234u);
    ha_hiss(&s, 0, 14, 60, 1);                          /* a switch: clack, clack, iron on iron */
    ha_tone(&s, 0, 420, 300, 46, 50, 16);
    ha_tone(&s, 0, 1870, 1830, 60, 16, 20);
    ha_hiss(&s, ha_ms(52), 12, 50, 1);
    ha_tone(&s, ha_ms(52), 560, 430, 60, 46, 20);
    ha_tone(&s, ha_ms(52), 2490, 2450, 80, 16, 26);
    store_half(&s, SFX_THROW, 140);
    ha_tone(&s, 0, 170, 140, 60, 60, 24);               /* locked: a dull knock */
    ha_hiss(&s, 0, 20, 34, 3);
    ha_tone(&s, ha_ms(74), 150, 124, 60, 46, 24);
    store_half(&s, SFX_LOCKED, 140);
    for (int k = 0; k < 2; k++) {                       /* a signal: ting-ting */
        ha_tone(&s, ha_ms(k * 90), 1760, 1756, 100, 34, 56);
        ha_tone(&s, ha_ms(k * 90), 4180, 4180, 60, 8, 26);
    }
    ha_store(&s, SFX_BELL, 192);
    for (int k = 0; k < 2; k++) {                       /* out of the tunnel: a small whistle, two notes together */
        int from = ha_ms(k * 100), ms = k ? 160 : 70;
        ha_tone(&s, from, 660, 704, ms, 20, 0), ha_tone(&s, from, 831, 886, ms, 18, 0), ha_hiss(&s, from, ms, 9, 1);
    }
    store_half(&s, SFX_WHISTLE, 262);
    ha_tone(&s, 0, 1047, 1047, 150, 40, 70);            /* home: a glad bell (play_update climbs with a row of them) */
    ha_tone(&s, 0, 2094, 2094, 90, 16, 40);
    ha_tone(&s, ha_ms(70), 1568, 1568, 160, 38, 80);
    ha_tone(&s, ha_ms(70), 3136, 3136, 90, 12, 40);
    store_half(&s, SFX_HOME, 232);
    for (int k = 0; k < 4; k++) {                       /* honey */
        static const int f[4] = {784, 988, 1175, 1568};
        ha_tone(&s, ha_ms(k * 46), f[k], f[k], 96, 34, 50);
        ha_tone(&s, ha_ms(k * 46), f[k] * 2, f[k] * 2, 70, 9, 30);
    }
    store_half(&s, SFX_HONEY, 236);
    ha_hiss(&s, 0, 380, 84, 1);                         /* two trains: iron, glass, a long rumble */
    ha_hiss(&s, ha_ms(80), 350, 60, 3);
    ha_tone(&s, 0, 210, 46, 400, 80, 150);
    for (int k = 0; k < 5; k++) ha_tone(&s, ha_ms(60 + k * 74), 1500 - k * 170, 1200 - k * 160, 60, 20, 24);
    store_half(&s, SFX_CRUNCH, 432);
    ha_tone(&s, 0, 233, 220, 180, 46, 0), ha_tone(&s, 0, 294, 277, 180, 40, 0);      /* the wrong shed: a horn that falls */
    ha_tone(&s, ha_ms(195), 175, 150, 320, 52, 0), ha_tone(&s, ha_ms(195), 220, 186, 320, 44, 0);
    store_half(&s, SFX_WRONG, 520);
    ha_hiss(&s, 0, 46, 22, 2);                          /* chuff */
    store_half(&s, SFX_PUFF, 60);
    ha_tone(&s, 0, 311, 311, 240, 26, 0), ha_tone(&s, 0, 392, 392, 240, 24, 0), ha_tone(&s, 0, 466, 466, 240, 20, 0);   /* a new kind of train */
    store_half(&s, SFX_HORN, 250);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {88, 70, 60, 46, 70, 84, 70, 70, 26, 60};
    ha_play_slot(id, vol[id], x, id == SFX_HOME || id == SFX_HONEY || id == SFX_WHISTLE);
}

static void music_update(void)
{
    int want = st == ST_PLAY && W.sent >= RUSH_FROM ? 2 : 1;
    if (!opt_music || want == music) return;
    ha_music(want == 2 ? "music/rush.mod" : "music/yard.mod", 1);
    music = want;
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void new_run(int state)
{
    int sent = rs_option_int("sent", 0);
    run_seed = opt_seed_fixed ? opt_seed + (uint32_t)runs_done : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    bj_init(&W, run_seed);
    if (sent > 0) W.sent = sent, W.home = sent;
    bj_bot_init(&BM, run_seed, opt_botpad);
    new_best = 0;
    run_best = SV.best;
    row_n = 0, row_t = 999;
    go(state);
}

/* each finger that comes down: the switch it is nearest to */
static void touch_update(bj_input *in)
{
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        int u, v, s;
        if (!t || !t->pressed) continue;
        touch = 1;
        if (st != ST_PLAY || paused) continue;
        bj_stage_to_yard(t->x - rs_screen_origin_x(), t->y - rs_screen_origin_y(), &u, &v);
        s = bj_nearest_switch(u, v, TAP_REACH);
        if (s >= 0) in->tap |= 1 << s;
    }
    if (rs_pad(0) & ~(st == ST_PLAY ? RS_BTN_START | RS_BTN_SELECT : 0)) touch = 0;     /* (the app's pause button is Start) */
}

static void pad_update(bj_input *in)
{
    uint16_t b = rs_pad(0);
    int x = !!(b & RS_BTN_RIGHT) - !!(b & RS_BTN_LEFT), y = !!(b & RS_BTN_DOWN) - !!(b & RS_BTN_UP);
    if (bj_tall()) in->du = y, in->dv = x;              /* the yard is turned, so is the pad */
    else in->du = x, in->dv = y;
    in->a = st == ST_PLAY && st_t > 0 && (rs_pad_pressed(0) & THROW_BUTTONS);
}

static void game_over(void)
{
    int m = bj_medal(W.score);
    SV.runs++;
    if (m) SV.medals[m - 1]++;
    if (W.score > run_best) { run_best = W.score; new_best = 1; }
    if (W.score > SV.best) SV.best = (uint16_t)(W.score > 65535 ? 65535 : W.score);
    if (W.home > SV.best_home) SV.best_home = (uint16_t)W.home;
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), %d trains home, %d s", runs_done, rs_frame_count(), W.score, SV.best, W.home, W.frames / SEC);
    ha_play(HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void play_update(bj_input *in)
{
    static const struct { int ev, sfx; } snd[] = {
        {EV_LOCKED, SFX_LOCKED}, {EV_SIGNAL, SFX_BELL}, {EV_NEW, SFX_HORN}, {EV_OUT, SFX_WHISTLE}, {EV_HONEY, SFX_HONEY}};
    static const int16_t climb[8] = {0x1000, 0x11f6, 0x1429, 0x155f, 0x17f9, 0x1ae9, 0x1e34, 0x2000};       /* up the scale */
    if (opt_bot) {
        bj_bot_step(&W, &BM, opt_botlevel, in);
        if (opt_botstop && W.score >= opt_botstop) memset(in, 0, sizeof *in);       /* it gives up */
    }
    bj_step(&W, in);
    int x = bj_sx(W.events & (EV_HOME | EV_CRASH) ? SHED : MOUTH, W.ev_v);
    for (size_t i = 0; i < sizeof snd / sizeof snd[0]; i++)
        if (W.events & snd[i].ev) sfx_at(snd[i].sfx, x);
    if (W.events & EV_THROW) ha_play_pitched(SFX_THROW, 88, x, W.sw[W.ev_sw] ? 0x1100 : 0x0f00, 0);
    if (W.events & EV_CURSOR) ha_play(HA_SELECT);
    row_t++;
    if (W.events & EV_HOME) {
        row_n = row_t < 3 * SEC ? row_n + 1 : 0, row_t = 0;
        ha_play_pitched(SFX_HOME, 70, x, climb[row_n > 7 ? 7 : row_n], 1);
    }
    if (W.events & EV_CRASH) {
        ha_play_slot(SFX_HOUSE + HA_THUD, HA_VOL_CRASH * 3 / 4, x, 1);
        sfx_at(W.crash == CR_SHED ? SFX_WRONG : SFX_CRUNCH, x);
        hu_shake(3, 12);                        /* house rule: shake on a hit only */
        rs_log("crash at frame %u: %s", rs_frame_count(), W.crash == CR_SHED ? "a wrong shed" : "two trains");
    }
    if (W.phase == PH_PLAY)                     /* the engines chuff, the quicker the faster */
        for (int i = 0; i < TRAINS; i++) {
            const bj_train *t = &W.tr[i];
            if (t->st == TR_ON && t->seen && t->kind != TK_RAILCAR && i == (int)(W.frames / 8 % TRAINS) && W.frames % 8 == 0) sfx_at(SFX_PUFF, bj_sx((int)(t->nose >> 8), LANE_V(t->lane[t->at])));
        }
    if (W.events & EV_SIGNAL) {
        const bj_train *t = NULL;
        for (int i = 0; i < TRAINS; i++) if (W.tr[i].st == TR_ON && !W.tr[i].age) t = &W.tr[i];
        if (t) state_hash = (state_hash ^ (uint32_t)(t->to * 64 + t->kind * 8 + t->lane[0])) * 16777619u;
    }
    for (int i = 0; i < TRAINS; i++) if (W.tr[i].st) state_hash = (state_hash ^ (uint32_t)(W.tr[i].nose * 7 + W.tr[i].lane[W.tr[i].at])) * 16777619u;
    for (int s = 0; s < SWITCHES; s++) state_hash = (state_hash ^ (uint32_t)(W.sw[s] * 2 + W.lock[s])) * 16777619u;
    state_hash = (state_hash ^ (uint32_t)(W.score * 131 + W.cur * 7 + W.phase)) * 16777619u;
    if (W.phase == PH_CRASH && W.t >= CRASH_T) game_over();
}

static void game_update(void)
{
    bj_input in;
    memset(&in, 0, sizeof in);
    if (st == ST_PLAY && st_t > 0 && (rs_pad_pressed(0) & (RS_BTN_SELECT | RS_BTN_START))) {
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
            return;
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
            return;
        }
        break;
    }
    }
    st_t++;
}

static void game_draw(void)
{
    bj_view v = {st, st_t, run_best, new_best, paused, touch, SV.runs < HAND_RUNS || SV.best_home < HAND_RUNS};
    bj_draw_frame(&W, &v);
}

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, the yard turned (yard.c, DESIGN.md) */
    save_load();
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    sound_init();
    bj_draw_init();                             /* hu_init (draw.c) */
    hu_title_cfg tc = {RS_BTN_START, 1, HTR(PLAY), NULL, 0};
    hu_title_setup(&tc);
    opt_bot = rs_option_int("bot", 0);
    opt_botlevel = rs_option_int("botlevel", BOT_GOOD);
    if (opt_botlevel < 0 || opt_botlevel >= BOT_LEVELS) opt_botlevel = BOT_GOOD;
    opt_botpad = rs_option_int("botpad", 0);
    touch = rs_option_int("touch", 0) || rs_touch_ask();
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
    rs_log("state: st=%d phase=%d sent=%d home=%d score=%d best=%d throws=%d sw=%d%d%d%d%d cur=%d crash=%d taught=%d touch=%d runs=%d paused=%d hash=%08x",
           st, W.phase, W.sent, W.home, W.score, SV.best, W.throws, W.sw[0], W.sw[1], W.sw[2], W.sw[3], W.sw[4], W.cur, W.crash, W.taught, touch,
           runs_done, paused, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(BM); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(run_seed);
    S(touch); S(music); S(row_n); S(row_t); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_botpad); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    bj_draw_state();
    hu_state();
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Badger Junction", "badgerjunction", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, bj_draw_state_loaded,
                              2,                    /* state_version */
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: a finger throws the nearest switch */
    return &g;
}
