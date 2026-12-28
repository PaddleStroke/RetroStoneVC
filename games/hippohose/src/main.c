/*
 * Hippo Hose: the game flow (the title with players 2-4 joining, play, game over, pause), input, sound, save RAM,
 * options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hippohose/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pads 2-4 join with A
 * (B leaves); P1 starts the run at once with A (or an extra START INPUT); one press on the game-over panel (hu_over_back)
 * goes BACK TO THE TITLE, with the same players.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; player 1, DESIGN.md "Controls"): a tap on the title starts, a tap on
 * the game-over panel goes back. In a run one finger does it all: on the house it is where the water goes (the hippo walks
 * closer by itself), on the street it is where the hippo goes (to catch somebody, to drink). A short tap on a fire: the
 * hippo puts that one out. Only a finger that went down while the run was playing counts (not one left from the title).
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..2; botruns=N runs; botstop=S stops at S (P2-P4: S+2..)
 *   seed=N         a fixed run (default: from the frame of the first press)
 *   players=N      start with N players joined (1..4);  ready=1  skip the title;  touch=1  the hints for a finger
 *   house=N        a run starts at the N-th house (screenshots, tests)
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

/* Left and Right run, A (or B, X, Y) held sprays; they all start; Select (or Start in a run) pauses */
#define ACT_BUTTONS   (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y)
#define START_INPUTS  (ACT_BUTTONS | HU_IN_LR | RS_BTN_START)

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_house, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed;
static world W;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int touch;                             /* player 1 last used a finger (the hints), not a pad */
static int finger[RS_TOUCH_MAX];               /* the finger went down in the run: it counts */
static int pad_was[MAX_PLAYERS];              /* the D-pad's last frame (a press chooses another fire) */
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
static const char MAGIC[5] = "HIPP";      /* 4 letters of the game (tools/new_game.py) */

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
    /* version 2: one mistake ends the run: the bests of version 1 (three helmets) do not compare */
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
    ha_hiss(&s, 0, 90, 26, 1);                          /* the jet: a soft rush (played again and again) */
    ha_store(&s, SFX_SPRAY, 90);
    ha_hiss(&s, 0, 150, 34, 0);                         /* a fire goes out: a sizzle, a bell over it */
    ha_tone(&s, ha_ms(15), 1047, 1047, 180, 40, 50);
    ha_tone(&s, ha_ms(60), 1568, 1568, 135, 32, 50);
    ha_store(&s, SFX_OUT, 200);
    ha_hiss(&s, 0, 155, 40, 2);                         /* a window catches fire: a whoof */
    ha_tone(&s, 0, 120, 260, 140, 30, 20);
    ha_store(&s, SFX_FIRE, 160);
    ha_tone(&s, 0, 220, 330, 110, 40, 30);              /* it grows big: two low growls */
    ha_tone(&s, ha_ms(95), 262, 392, 80, 40, 25);
    ha_store(&s, SFX_BIG, 180);
    ha_tone(&s, 0, 1500, 760, 190, 24, 0);              /* somebody jumps: a whistle going down */
    ha_store(&s, SFX_WHEE, 200);
    ha_tone(&s, 0, 180, 520, 100, 58, 35);              /* the belly: boing */
    ha_tone(&s, ha_ms(75), 520, 330, 80, 40, 30);
    ha_tone(&s, ha_ms(135), 330, 660, 72, 34, 35);
    ha_store(&s, SFX_BOING, 210);
    ha_hiss(&s, 0, 80, 50, 2);                          /* nobody there: a plop and a sad slide */
    ha_tone(&s, ha_ms(45), 392, 262, 130, 44, 30);
    ha_tone(&s, ha_ms(155), 262, 175, 90, 40, 30);
    ha_store(&s, SFX_PLOP, 250);
    ha_tone(&s, 0, 240, 420, 60, 48, 20);               /* a gulp */
    ha_store(&s, SFX_GLUG, 68);
    ha_tone(&s, 0, 1047, 1047, 70, 34, 40);             /* a clean shirt; the notes of the fanfare */
    ha_tone(&s, ha_ms(35), 1568, 1568, 92, 30, 45);
    ha_store(&s, SFX_WASH, 130);
    ha_tone(&s, 0, 300, 220, 50, 34, 10);               /* no water left: a dry cough */
    ha_tone(&s, ha_ms(52), 260, 180, 46, 30, 10);
    ha_store(&s, SFX_DRY, 100);
    ha_tone(&s, 0, 880, 990, 60, 34, 20);               /* help! two calls */
    ha_tone(&s, ha_ms(80), 988, 1175, 80, 34, 20);
    ha_store(&s, SFX_HELP, 162);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {34, HA_VOL_ACTION, 60, 60, 52, HA_VOL_ACTION, HA_VOL_CRASH, 56, 70, 60, 56};
    ha_play_slot(id, vol[id], x, id == SFX_OUT);
}

/* the tune: the calm one, the hurried one from HURRY_HOUSE on (the same melody, faster, with drums) */
static void music_update(void)
{
    int want = (st == ST_PLAY || st == ST_DEAD) && W.house >= HURRY_HOUSE ? 2 : 1;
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
    if (opt_house > 1) world_house(&W, opt_house - 1);
    memset(pad_was, 0, sizeof pad_was);
    new_best = 0;
    run_best = SV.best;
    go(state);
}

static int is_bot(int p) { return p < opt_bot; }

/* the fingers, every update: what player 1's hippo is told. The one that went down last wins on the house and on the
 * street: with two, one aims while the other walks */
static void touch_update(input *in)
{
    int aim_f = 1 << 30, walk_f = 1 << 30;
    memset(in, 0, sizeof *in);
    in->walk = -1;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (t && t->pressed) { touch = 1; finger[i] = st == ST_PLAY && !paused; }
        if (!t || st != ST_PLAY || paused) { finger[i] = 0; continue; }
        if (!finger[i]) continue;
        int x = t->x - rs_screen_origin_x(), y = draw_rules_y(t->y - rs_screen_origin_y());
        if (!t->down) {
            finger[i] = 0;
            if (!t->tap || y >= FACADE_Y) continue;
            in->tap = 1;
            in->ax = x;
            in->ay = y;
        } else if (y < FACADE_Y && t->frames < aim_f) {
            aim_f = t->frames;
            in->aim = 1;
            in->ax = x;
            in->ay = y < FACADE_Y - ROWS_MAX * CELL_H - CELL_H ? FACADE_Y - (ROWS_MAX + 1) * CELL_H : y;
        } else if (y >= FACADE_Y && t->frames < walk_f) {
            walk_f = t->frames;
            in->walk = x < 0 ? 0 : x;
        }
    }
    if (rs_pad(0)) touch = 0;
}

static void read_input(int p, input *in, const input *fingers)
{
    memset(in, 0, sizeof *in);
    in->walk = -1;
    if (is_bot(p)) {
        if (opt_botstop && W.h[p].score >= opt_botstop + 2 * p) {           /* P2-P4: +2 each */
            in->walk = WALK_X0;                                             /* off to the hydrant, and no more */
            return;
        }
        bot_decide(&W, p, opt_botlevel, in);
        return;
    }
    uint16_t b = rs_pad(hu_player_pad(p));
    if (p == 0) *in = *fingers;
    in->dx = ((b & RS_BTN_RIGHT) != 0) - ((b & RS_BTN_LEFT) != 0);
    in->dy = ((b & RS_BTN_DOWN) != 0) - ((b & RS_BTN_UP) != 0);
    in->a = (b & ACT_BUTTONS) != 0;
    int now = b & HU_IN_DPAD, press = now & ~pad_was[p];
    in->px = ((press & RS_BTN_RIGHT) != 0) - ((press & RS_BTN_LEFT) != 0);
    in->py = in->px ? 0 : ((press & RS_BTN_DOWN) != 0) - ((press & RS_BTN_UP) != 0);
    pad_was[p] = now;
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

static void play_update(const input *fingers)
{
    static const uint16_t pitch[4] = {0x1000, 0x11f6, 0x142a, 0x17f9};      /* do, re, mi, sol: the chain */
    input in[MAX_PLAYERS];
    for (int p = 0; p < MAX_PLAYERS; p++) {
        if (p < W.players) read_input(p, &in[p], fingers);
        else memset(&in[p], 0, sizeof in[p]);
    }
    world_step(&W, in);
    int x0 = (int)(W.h[0].x / Q8_ONE);
    for (int i = 0; i < CELLS; i++) {
        int ev = W.ev[i], x = cell_x(&W, i);
        if (ev & EV_FIRE) sfx_at(SFX_FIRE, x);
        if (ev & EV_BIG) sfx_at(SFX_BIG, x);
        if (ev & EV_WAVE) sfx_at(SFX_HELP, x);
        if (ev & EV_JUMP) sfx_at(SFX_WHEE, x);
        if ((ev & EV_SAVED) && !(ev & EV_OUT)) sfx_at(SFX_WASH, x);             /* the smoke is gone: a small bright chime */
        if (ev & EV_OUT) {
            ha_play_pitched(SFX_OUT, HA_VOL_ACTION, x, pitch[(W.out_pts > 4 ? 4 : W.out_pts) - 1], 1);
            rs_log("fire %d out at frame %u (+%d)", i, rs_frame_count(), W.out_pts);
        }
        state_hash = (state_hash ^ (uint32_t)(W.c[i].heat + W.c[i].smoke * 7 + W.c[i].wet)) * 16777619u;
    }
    if ((W.events & EV_SPRAY) && W.t % 7 == 0) {                            /* (it puffs itself up: from low to the jet's own rush) */
        int puff = 0;
        for (int p = 0; p < W.players; p++) if (W.h[p].spray && W.h[p].puff > puff) puff = W.h[p].puff;
        ha_play_pitched(SFX_SPRAY, 34, x0, puff < PUFF_T ? 0x0900 + puff * 0x90 : 0x1000, 0);
    }
    if ((W.events & EV_DRINK) && W.t % 9 == 0) sfx_at(SFX_GLUG, x0);
    if (W.events & EV_DRY) sfx_at(SFX_DRY, x0);
    if (W.events & EV_CATCH) {
        sfx_at(SFX_BOING, W.ev_x);
        rs_log("caught at frame %u", rs_frame_count());
    }
    if (W.events & EV_MISS) {
        sfx_at(SFX_PLOP, W.ev_x);
        rs_log("missed at frame %u", rs_frame_count());
    }
    if (W.phase == PH_FIRE && W.crack && !W.over_t && W.crack % (W.crack > CRACK_T * 2 / 3 ? 16 : 32) == 1)     /* the house trembles: a creak, lower than a fire */
        ha_play_pitched(SFX_DRY, 84, RS_SCREEN_W / 2, W.crack % 64 > 32 ? 0x0500 : 0x0600, 1);
    if (W.events & EV_FELL) {                                               /* it gives way: a long rumble, thuds, the sad slide */
        rs_log("house %d gave way at frame %u", W.house + 1, rs_frame_count());
    }
    if (W.events & EV_OVER) {                                               /* the one mistake: a thud, a shake (house rule: on a hit only) */
        ha_play_slot(SFX_HOUSE + HA_THUD, HA_VOL_CRASH, W.events & EV_FELL ? RS_SCREEN_W / 2 : W.ev_x, 0);
        hu_shake(3, 12);
    }
    if (W.phase == PH_DOWN && W.pt <= SINK_T && W.pt % 12 == 0) {
        ha_play_pitched(SFX_FIRE, 96, RS_SCREEN_W / 2, 0x0900 - W.pt * 12, 1);
        if (W.pt % 24 == 0) ha_play(HA_THUD);
    }
    if (W.phase == PH_DOWN && W.pt == SINK_T) sfx_at(SFX_PLOP, RS_SCREEN_W / 2);
    if (W.events & EV_CLEAR) {
        rs_log("house %d saved at frame %u", W.house + 1, rs_frame_count());
    }
    if (W.phase == PH_CLEAR && W.pt < 24 && W.pt % 6 == 0) {                /* the house is saved: do mi sol do */
        static const uint16_t up[4] = {0x0800, 0x0a14, 0x0bfc, 0x1000};
        ha_play_pitched(SFX_WASH, HA_VOL_ACTION, RS_SCREEN_W / 2, up[W.pt / 6], 1);
    }
    if (W.events & EV_WASH) ha_play_pitched(SFX_WASH, 70, RS_SCREEN_W / 2, pitch[(W.out_pts - 1) & 3], 1);
    for (int p = 0; p < W.players; p++) {
        state_hash = (state_hash ^ (uint32_t)(W.h[p].x + W.h[p].water)) * 16777619u;
        state_hash = (state_hash ^ (uint32_t)(W.h[p].score * 131 + W.h[p].state)) * 16777619u;
    }
    if (st == ST_PLAY && W.over_t) go(ST_DEAD);
    if (st == ST_DEAD && W.over_t >= (W.phase == PH_DOWN ? FELL_DELAY : PANEL_DELAY)) game_over();
}

/* the title: players join and leave (the kit's lobby), P1 starts */
static void title_update(void)
{
    static const input none = {.walk = -1};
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
        ha_play(HA_SWISH);                      /* off to the first house */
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
    input fingers;
    touch_update(&fingers);
    music_update();
    if (paused) return;
    hu_shake_step();
    switch (st) {
    case ST_TITLE:
        title_update();
        break;
    case ST_PLAY:
    case ST_DEAD:
        play_update(&fingers);
        break;
    case ST_OVER: {
        static const input idle[MAX_PLAYERS];
        int back = 0;
        world_step(&W, idle);                   /* the street goes on under the panel */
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
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, the floors taller (draw.c, DESIGN.md) */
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
    opt_house = rs_option_int("house", 1);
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
    rs_log("state: st=%d players=%d score=%d score2=%d best=%d runs=%d hs=%s x=%d t=%d house=%d outs=%d catches=%d over=%d "
           "water=%d paused=%d hash=%08x scores=%s",
           st, W.players, W.h[0].score, W.h[1].score, SV.best, runs_done, hs, (int)(W.h[0].x / Q8_ONE), W.t, W.house + 1, W.outs,
           W.catches, W.over_t ? 1 + W.missed : 0, W.h[0].water, paused, state_hash, sc);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(touch); S(finger); S(pad_was);
    S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_house); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Hippo Hose", "hippohose", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 3,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: player 1's fingers, menus included */
    return &g;
}
