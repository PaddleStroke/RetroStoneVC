/*
 * Firefly Lasso: the game flow (the title with player 2 joining, play, game over, pause), input, sound, save RAM,
 * options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/fireflylasso/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pad 2 joins with A
 * (B leaves); P1 starts the run at once with A (or an extra START INPUT); one press on the game-over panel (hu_over_back)
 * goes BACK TO THE TITLE, with the same players.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; player 1, DESIGN.md "Controls"): a tap on the title starts, a tap on
 * the game-over panel goes back. In a run the finger draws and the hero flies its line; lifted near the line's start, the
 * hero closes the loop by itself (play.c). Only a finger that went down while the run was playing counts.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..2; botruns=N runs; botstop=S stops at S (P2: S+2)
 *   botfinger=1    the bot draws with a finger instead of the D-pad
 *   seed=N         a fixed run (default: from the frame of the first press)
 *   players=N      start with N players joined (1, 2);  ready=1  skip the title;  touch=1  the hint for a finger
 *   time=S         a run starts S seconds old (screenshots, tests)
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

/* the D-pad is all the hero needs; everything starts the run; Select (or Start in a run) pauses */
#define START_INPUTS  (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y | HU_IN_DPAD | RS_BTN_START)
#define HURRY_T       (75 * SEC)        /* the music hurries when the run is this old */

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_botfinger, opt_time, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed;
static world W;
static bot_mem bots[MAX_PLAYERS];
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int touch;                             /* player 1 last used a finger (the hints), not a pad */
static int finger;                            /* the finger that draws: its number + 1 */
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
static const char MAGIC[5] = "FLAS";      /* 4 letters of the game (tools/new_game.py) */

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
/* a voice without high notes: kept at half the rate (sample memory) */
static void store_low(ha_synth *s, int slot, int ms)
{
    int n = ha_ms(ms) / 2;
    if (n * 2 > s->len) n = s->len / 2;
    for (int i = 0; i < n; i++) s->buf[i] = (int16_t)((s->buf[2 * i] + s->buf[2 * i + 1]) / 2);
    rs_sample_pcm16(slot, s->buf, n, HA_RATE / 2, -1);
    memset(s->buf, 0, (size_t)s->len * sizeof *s->buf);
}

static void sound_init(void)
{
    ha_synth s;
    ha_begin(&s, snd_buf, HA_RATE / 2, 0x5eed1234u);
    /* the loop closes: a rope of light pulled tight, a glass bell at its end */
    ha_tone(&s, 0, 392, 1568, 110, 34, 0);
    ha_tone(&s, 0, 784, 3136, 90, 12, 0);
    ha_tone(&s, ha_ms(90), 1568, 1568, 260, 34, 70);
    ha_tone(&s, ha_ms(90), 3951, 3951, 130, 10, 40);
    store_low(&s, SFX_CLOSE, 350);
    ha_tone(&s, 0, 1047, 1047, 240, 46, 60);            /* a firefly comes home: a small bell, higher each time */
    ha_tone(&s, 0, 2874, 2874, 90, 13, 24);
    ha_store(&s, SFX_NOTE, 240);
    static const int chord[6] = {262, 392, 523, 659, 784, 1047};        /* a big one: the glade rings, C major from below */
    for (int k = 0; k < 6; k++) {
        ha_tone(&s, ha_ms(k * 38), chord[k], chord[k], 480 - k * 38, 24, 190);
        ha_tone(&s, ha_ms(k * 38), chord[k] * 2, chord[k] * 2, 300, 7, 90);
    }
    store_low(&s, SFX_BIG, 500);
    ha_tone(&s, 0, 1700, 500, 90, 30, 30);              /* the trail is cut: a string snaps */
    ha_hiss(&s, 0, 60, 30, 1);
    store_low(&s, SFX_CUT, 110);
    ha_tone(&s, 0, 480, 150, 200, 54, 90);              /* a sting, the tongue: ouch */
    ha_tone(&s, 0, 960, 240, 120, 22, 50);
    ha_hiss(&s, 0, 50, 34, 1);
    store_low(&s, SFX_STING, 215);
    for (int k = 0; k < 10; k++) {                      /* a wasp comes: a buzz that swells */
        int v = 12 + (k < 5 ? k : 9 - k) * 5, f = 176 + (k & 1) * 14;
        for (int n = 1; n < 6; n++) ha_tone(&s, ha_ms(k * 34), f * n, f * n, 40, v / n + 2, 0);
    }
    store_low(&s, SFX_BUZZ, 370);
    for (int k = 0; k < 5; k++) {                       /* the toad stares: a creak */
        ha_tone(&s, ha_ms(k * 30), 150 + k * 16, 130 + k * 16, 26, 40, 10);
        ha_tone(&s, ha_ms(k * 30), 450 + k * 48, 390 + k * 48, 24, 26, 8);
    }
    store_low(&s, SFX_CROAK, 180);
    ha_tone(&s, 0, 300, 1300, 60, 40, 0);               /* its tongue */
    ha_hiss(&s, ha_ms(50), 40, 44, 1);
    store_low(&s, SFX_SNAP, 100);
    for (int k = 0; k < 4; k++) ha_hiss(&s, ha_ms(k * 60), 44, 26, 3);  /* the moth's wings */
    store_low(&s, SFX_MOTH, 240);
    ha_tone(&s, 0, 900, 640, 28, 24, 12);               /* it nibbles */
    ha_store(&s, SFX_BITE, 40);
    ha_tone(&s, 0, 1300, 300, 330, 32, 0);              /* a pest in the loop: down it goes */
    ha_tone(&s, 0, 1950, 450, 300, 11, 0);
    store_low(&s, SFX_SPUN, 345);
    ha_tone(&s, 0, 659, 640, 150, 30, 60);              /* the light is out: two falling notes */
    ha_tone(&s, ha_ms(130), 494, 470, 260, 34, 100);
    store_low(&s, SFX_EMBER, 400);
    ha_tone(&s, 0, 880, 880, 50, 30, 20);               /* little light left */
    ha_store(&s, SFX_LOW, 60);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {HA_VOL_FEEDBACK, HA_VOL_FEEDBACK, HA_VOL_ACTION, 64, HA_VOL_ACTION, 44, 60, 60, 40, 30, 60, 66, 40};
    int ox = (RS_SCREEN_W - W.w) / 2 + x;
    ha_play_slot(id, vol[id], ox < 0 ? 0 : ox > 319 ? 319 : ox, id == SFX_CLOSE || id == SFX_BIG);
}

/* the tune: the calm one, the hurried one in an old run (the same melody, faster, with drums) */
static void music_update(void)
{
    int want = (st == ST_PLAY || st == ST_DEAD) && W.clock >= HURRY_T ? 2 : 1;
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
    world_init(&W, hu_players(), seed, draw_tall());
    if (state != ST_TITLE) world_age(&W, opt_time);
    memset(bots, 0, sizeof bots);
    finger = 0;
    new_best = 0;
    run_best = SV.best;
    go(state);
}

static int is_bot(int p) { return p < opt_bot; }

/* the fingers, every update: the first one that went down in the run draws player 1's line */
static void touch_update(input *in)
{
    int ox, oy;
    in->go = 0;
    draw_view(&W, &ox, &oy);
    if (st != ST_PLAY || paused) finger = 0;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (t && t->pressed) touch = 1;
        if (t && t->pressed && !finger && st == ST_PLAY && !paused) finger = i + 1;
        if (finger != i + 1) continue;
        if (!t || !t->down) { finger = 0; continue; }
        in->go = 1;
        in->tx = t->x - rs_screen_origin_x() - ox;
        in->ty = t->y - rs_screen_origin_y() - oy;
        in->tx = in->tx < 0 ? 0 : in->tx > W.w ? W.w : in->tx;
        in->ty = in->ty < 0 ? 0 : in->ty > W.h ? W.h : in->ty;
    }
    if (rs_pad(0)) touch = 0;
}

static void read_input(int p, input *in, const input *finger_in)
{
    memset(in, 0, sizeof *in);
    if (is_bot(p)) {
        if (opt_botstop && W.p[p].score >= opt_botstop + 2 * p) return;     /* P2: +2 */
        bot_decide(&W, p, opt_botlevel, opt_botfinger, &bots[p], in);
        return;
    }
    uint16_t b = rs_pad(hu_player_pad(p));
    if (p == 0) *in = *finger_in;
    in->dx = ((b & RS_BTN_RIGHT) != 0) - ((b & RS_BTN_LEFT) != 0);
    in->dy = ((b & RS_BTN_DOWN) != 0) - ((b & RS_BTN_UP) != 0);
    if (in->dx || in->dy) in->go = 0;
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int best_now = 0;
    for (int p = 0; p < W.players; p++)
        if (W.p[p].score > best_now) best_now = W.p[p].score;
    SV.runs++;
    int m = W.players == 1 ? hu_medal_of(W.p[0].score, medals) : 0;
    if (m) SV.medals[m - 1]++;
    if (best_now > run_best) { run_best = best_now; new_best = 1; }
    if (best_now > SV.best) SV.best = (uint16_t)best_now;
    if (W.players >= 2 && best_now > SV.best_multi) SV.best_multi = (uint16_t)best_now;
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), %d s", runs_done, rs_frame_count(), W.p[0].score, SV.best, W.clock / SEC);
    ha_play(HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void play_update(const input *finger_in)
{
    /* the caught ones' scale: c d e g a, up and up */
    static const uint16_t pitch[15] = {0x0800, 0x08fb, 0x0a14, 0x0bfc, 0x0d74, 0x1000, 0x11f6, 0x1429, 0x17f9, 0x1ae9,
                                       0x2000, 0x23ec, 0x2851, 0x2ff2, 0x35d1};
    input in[MAX_PLAYERS];
    for (int p = 0; p < MAX_PLAYERS; p++) read_input(p < W.players ? p : 0, &in[p], finger_in);
    world_step(&W, in);
    int ev = W.events, x = W.ev_x;
    if (ev & EV_CLOSE) sfx_at(SFX_CLOSE, W.lp.cx);
    if (ev & EV_BIG) sfx_at(SFX_BIG, W.lp.cx);
    if (ev & EV_FLY) {
        int k = W.ev_k < 1 ? 1 : W.ev_k > 15 ? 13 + (W.ev_k & 1) * 2 : W.ev_k;
        ha_play_pitched(SFX_NOTE, HA_VOL_FEEDBACK - (k > 10 ? 14 : 0), (RS_SCREEN_W - W.w) / 2 + x, pitch[k - 1], 1);
    }
    if (ev & EV_DOUBLE) ha_play(HA_MEDAL);
    if (ev & EV_SAVED) ha_play(HA_CONFIRM);
    if (ev & EV_ROSE) ha_play_pitched(SFX_NOTE, 40, RS_SCREEN_W / 2, 0x2851, 1);
    if (ev & EV_CUT) sfx_at(SFX_CUT, x);
    if (ev & (EV_STING | EV_RIVAL)) {
        sfx_at(SFX_STING, x);
        hu_shake(3, 12);                                /* house rule: shake on a hit only, <= 4 px, <= 16 frames */
    }
    if (ev & EV_WARN) sfx_at(SFX_BUZZ, x);
    if (ev & EV_AIM) sfx_at(SFX_CROAK, x);
    if (ev & EV_SNAP) sfx_at(SFX_SNAP, x);
    if (ev & EV_HOP) sfx_at(SFX_CROAK, x);
    if (ev & EV_MOTH) sfx_at(SFX_MOTH, x);
    if (ev & EV_BITE) sfx_at(SFX_BITE, x);
    if (ev & EV_SPUN) sfx_at(SFX_SPUN, W.lp.cx);
    if (ev & EV_EMBER) sfx_at(SFX_EMBER, RS_SCREEN_W / 2);
    int low = LIGHT_MAX;
    for (int p = 0; p < W.players; p++) if (!W.p[p].out && W.p[p].light && W.p[p].light < low) low = W.p[p].light;
    if (W.phase == PH_PLAY && low < LIGHT_MAX / 4 && W.t % (low < LIGHT_MAX / 8 ? 24 : 44) == 0) sfx_at(SFX_LOW, RS_SCREEN_W / 2);
    if (ev & EV_CLOSE) rs_log("loop %d at frame %u: player %d, %d fireflies, +%d", W.loops, rs_frame_count(), W.lp.who + 1, W.lp.n, W.lp.total);
    for (int i = 0; i < MAX_FLIES; i++)
        if (W.f[i].state != FF_OFF) state_hash = (state_hash ^ (uint32_t)(W.f[i].x * 7 + W.f[i].y + W.f[i].state)) * 16777619u;
    for (int p = 0; p < W.players; p++) {
        state_hash = (state_hash ^ (uint32_t)(W.p[p].x * 5 + W.p[p].y)) * 16777619u;
        state_hash = (state_hash ^ (uint32_t)(W.p[p].score * 131 + W.p[p].light)) * 16777619u;
    }
    if (st == ST_PLAY && W.phase == PH_OVER) go(ST_DEAD);
    if (st == ST_DEAD && W.pt >= OVER_T) game_over();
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
        static const input none;
        ha_play(HA_CONFIRM);
        new_run(ST_PLAY);
        play_update(&none);
    }
}

static void game_update(void)
{
    if (st == ST_PLAY && (rs_pad_pressed(0) & (RS_BTN_SELECT | RS_BTN_START))) {
        paused = !paused;
        ha_play(HA_PAUSE);
    }
    input finger_in = {0};
    touch_update(&finger_in);
    music_update();
    if (paused) return;
    hu_shake_step();
    W.t += st == ST_TITLE || st == ST_OVER;     /* (the pictures that move by themselves) */
    draw_camera(&W, st);
    switch (st) {
    case ST_TITLE:
        title_update();
        break;
    case ST_PLAY:
    case ST_DEAD:
        play_update(&finger_in);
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
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, a tall glade (draw.c, DESIGN.md) */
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
    opt_botfinger = rs_option_int("botfinger", 0);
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
    rs_log("state: st=%d players=%d score=%d score2=%d best=%d runs=%d x=%d y=%d t=%d clock=%d light=%d light2=%d caught=%d "
           "loops=%d most=%d last=%d trail=%d path=%d cuts=%d stings=%d snaps=%d bites=%d hint=%d phase=%d paused=%d hash=%08x",
           st, W.players, W.p[0].score, W.p[1].score, SV.best, runs_done, (int)(W.p[0].x / Q8_ONE), (int)(W.p[0].y / Q8_ONE), W.t,
           W.clock, W.p[0].light * 100 / LIGHT_MAX, W.p[1].light * 100 / LIGHT_MAX, W.p[0].caught, W.loops, W.p[0].most, W.lp.n,
           (int)(W.p[0].head - W.p[0].tail), W.p[0].path_n, W.cuts, W.stings, W.snaps, W.bites, W.hint, W.phase, paused, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(bots); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(touch); S(finger);
    S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_time); S(opt_botfinger); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Firefly Lasso", "fireflylasso", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 1,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: player 1's fingers, menus included */
    return &g;
}
