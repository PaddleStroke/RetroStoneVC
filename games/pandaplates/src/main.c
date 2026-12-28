/*
 * Panda Plates: the game flow (the title with players 2-4 joining, play, game over, pause), input, sound, save RAM,
 * options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pandaplates/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pads 2-4 join with A
 * (B leaves); P1 starts the run at once with A (or an extra START INPUT); one press on the game-over panel (hu_over_back)
 * goes BACK TO THE TITLE, with the same players.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; player 1, DESIGN.md "Controls"): a tap on the title starts, a tap on
 * the game-over panel goes back. In a run a finger put down in a pole's column sends the panda there: it shakes that pole
 * by itself until the plate is full or another pole is touched; a finger that slides to another column sends it on.
 * Only a finger that went down while the run was playing counts (not one left from the title or the pause).
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..2; botruns=N runs; botstop=S stops at S (P2-P4: S+2..)
 *   seed=N         a fixed show (default: from the frame of the first press)
 *   players=N      start with N players joined (1..4);  ready=1  skip the title;  touch=1  the hints for a finger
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

/* A (and B, X, Y) shakes, Left and Right run; they all start; Select (or Start in a run) pauses */
#define ACT_BUTTONS   (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y)
#define START_INPUTS  (ACT_BUTTONS | HU_IN_LR | RS_BTN_START)

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_time, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed;
static world W;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int touch;                             /* player 1 last used a finger (the hints), not a pad */
static int touch_pole[RS_TOUCH_MAX];          /* the pole each finger last chose, -1: a finger that does not count */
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
static const char MAGIC[5] = "PAND";      /* 4 letters of the game (tools/new_game.py) */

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
    /* version 2: one broken plate ends the show (it was the third): the bests of version 1 do not compare */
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
    ha_hiss(&s, 0, 45, 34, 2);                          /* shaking: a dry rustle of bamboo, a woody knock */
    ha_tone(&s, 0, 520, 430, 30, 26, 10);
    ha_store(&s, SFX_SHAKE, 60);
    ha_tone(&s, 0, 1047, 1047, 260, 44, 60);            /* saved: a clear bell, its fifth (pitched up by the points) */
    ha_tone(&s, ha_ms(55), 1568, 1568, 240, 40, 70);
    ha_store(&s, SFX_SAVE, 300);
    ha_hiss(&s, 0, 150, 60, 0);                         /* a plate breaks: a crack, the pieces ringing */
    ha_tone(&s, 0, 2300, 2100, 120, 30, 30);
    ha_tone(&s, ha_ms(30), 3100, 2900, 140, 24, 35);
    ha_tone(&s, ha_ms(85), 2650, 2500, 130, 20, 35);
    ha_tone(&s, ha_ms(150), 3500, 3300, 120, 14, 30);
    ha_store(&s, SFX_CRASH, 290);
    ha_tone(&s, 0, 1760, 1720, 110, 40, 28);            /* a plate lands on its pole: a tap on porcelain */
    ha_tone(&s, 0, 3520, 3480, 60, 16, 14);
    ha_store(&s, SFX_LAND, 125);
    ha_tone(&s, 0, 1900, 1850, 24, 40, 8);              /* about to fall: a quick rattle */
    ha_tone(&s, ha_ms(38), 1700, 1660, 24, 34, 8);
    ha_tone(&s, ha_ms(72), 1980, 1920, 24, 28, 8);
    ha_store(&s, SFX_RATTLE, 105);
    for (int k = 0; k < 19; k++)                        /* the applause: many small claps */
        ha_hiss(&s, ha_ms(6 + k * 17 + (k * 7) % 11), 26, 20 + (k * 5) % 14, 1);
    ha_store(&s, SFX_CLAP, 360);
    ha_tone(&s, 0, 1500, 500, 330, 24, 0);              /* a plate falls: a whistle going down */
    ha_store(&s, SFX_WHISTLE, 345);
    ha_tone(&s, 0, 330, 660, 110, 50, 60);              /* caught: a cheerful hop */
    ha_tone(&s, ha_ms(70), 660, 990, 120, 40, 60);
    ha_store(&s, SFX_CATCH, 200);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {44, HA_VOL_ACTION, HA_VOL_CRASH, 60, 52, 80, 50, HA_VOL_ACTION};
    ha_play_slot(id, vol[id], x, id == SFX_SAVE);
}

/* the tune: the calm one, the hurried one from HURRY_T of a run on (the same melody, faster, with drums) */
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
    world_init(&W, hu_players(), seed);
    W.t = opt_time * SEC;
    new_best = 0;
    run_best = SV.best;
    go(state);
}

static int is_bot(int p) { return p < opt_bot; }

/* the fingers, every update: the pole player 1's panda is sent to (a finger put down, or slid to another column), -1 */
static int touch_update(void)
{
    int target = -1;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (t && t->pressed) touch = 1;
        if (!t || !t->down || (!t->pressed && touch_pole[i] < 0) || st != ST_PLAY || paused) {
            touch_pole[i] = -1;
            continue;
        }
        int x = t->x - rs_screen_origin_x(), pole = pole_near(x), d = x - (touch_pole[i] < 0 ? x : pole_x(touch_pole[i]));
        /* a slide counts once the finger is well inside the next column: a thumb that rolls does not */
        if (t->pressed || (pole != touch_pole[i] && (d > POLE_DX * 2 / 3 || d < -POLE_DX * 2 / 3))) {
            touch_pole[i] = pole;
            target = pole;
        }
    }
    if (rs_pad(0)) touch = 0;
    return target;
}

static void read_input(int p, input *in, int target)
{
    in->dx = in->a = 0;
    in->target = -1;
    if (is_bot(p)) {
        if (opt_botstop && W.h[p].score >= opt_botstop + 2 * p) return;     /* P2-P4: +2 each */
        bot_decide(&W, p, opt_botlevel, in);
        return;
    }
    uint16_t b = rs_pad(hu_player_pad(p));
    in->dx = ((b & RS_BTN_RIGHT) != 0) - ((b & RS_BTN_LEFT) != 0);
    in->a = (b & ACT_BUTTONS) != 0;
    if (p == 0) in->target = target;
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

static void play_update(int target)
{
    input in[MAX_PLAYERS];
    for (int p = 0; p < MAX_PLAYERS; p++) read_input(p < W.players ? p : 0, &in[p], p ? -1 : target);
    world_step(&W, in);
    int rattle = -1;
    for (int i = 0; i < POLES; i++) {
        int ev = W.ev[i], x = pole_x(i);
        if ((ev & EV_SHAKE) && W.t % 8 == i % 8) sfx_at(SFX_SHAKE, x);
        if (ev & (EV_LAND | EV_DISH)) sfx_at(SFX_LAND, x);
        if (ev & EV_STAR) ha_play_slot(SFX_HOUSE + HA_DING, 50, x, 1);
        if (ev & EV_SAVE) {
            static const uint16_t pitch[4] = {0x1000, 0x11f6, 0x142a, 0x17f9};      /* do, re, mi, sol: 1, 2, 3, more */
            int n = W.pl[i].pop;
            ha_play_pitched(SFX_SAVE, HA_VOL_ACTION, x, pitch[n > 3 ? 3 : n - 1], 1);
        }
        if (ev & EV_CALM) {
            ha_play(HA_MEDAL);
            rs_log("star taken at frame %u", rs_frame_count());
        }
        if (ev & EV_FALL) sfx_at(SFX_WHISTLE, x);
        if (ev & EV_CATCH) {
            sfx_at(SFX_CATCH, x);
            rs_log("plate %d caught at frame %u", i + 1, rs_frame_count());
        }
        if (ev & EV_BREAK) {
            sfx_at(SFX_CRASH, x);
            hu_shake(3, 12);                    /* house rule: shake on a hit only */
            rs_log("plate %d broken at frame %u", i + 1, rs_frame_count());
        }
        if (!W.over_t && !W.calm && W.pl[i].state == PS_SPIN && plate_level(&W, i) == 3) rattle = i;
        state_hash = (state_hash ^ (uint32_t)(W.pl[i].spin + W.pl[i].state * 7 + W.pl[i].dish)) * 16777619u;
    }
    if (rattle >= 0 && W.t % 16 == 0) sfx_at(SFX_RATTLE, pole_x(rattle));
    if (W.events & EV_BRAVO) {
        sfx_at(SFX_CLAP, RS_SCREEN_W / 2);
        rs_log("bravo at frame %u", rs_frame_count());
    }
    if (W.bravo_t == 19 || W.bravo_t == 38 || W.bravo_t == 57) sfx_at(SFX_CLAP, RS_SCREEN_W / 2);
    for (int p = 0; p < W.players; p++) {
        state_hash = (state_hash ^ (uint32_t)W.h[p].x) * 16777619u;
        state_hash = (state_hash ^ (uint32_t)(W.h[p].score * 131 + W.h[p].state)) * 16777619u;
    }
    if (st == ST_PLAY && W.over_t) go(ST_DEAD);
    if (W.over_t == CURTAIN_WAIT) ha_play(HA_SWISH);
    if (st == ST_DEAD && W.over_t >= PANEL_DELAY) game_over();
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
        ha_play(HA_SWISH);                      /* the curtain opens */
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
    int target = touch_update();
    music_update();
    if (paused) return;
    hu_shake_step();
    switch (st) {
    case ST_TITLE:
        title_update();
        break;
    case ST_PLAY:
    case ST_DEAD:
        play_update(target);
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
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, the poles longer (draw.c, DESIGN.md) */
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
    opt_time = rs_option_int("time", 0);
    touch = rs_option_int("touch", 0);
    for (int i = 0; i < RS_TOUCH_MAX; i++) touch_pole[i] = -1;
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
    rs_log("state: st=%d players=%d score=%d score2=%d best=%d runs=%d hs=%s x=%d t=%d saves=%d broken=%d paused=%d "
           "hash=%08x scores=%s",
           st, W.players, W.h[0].score, W.h[1].score, SV.best, runs_done, hs, (int)(W.h[0].x / Q8_ONE), W.t, W.saves,
           W.broken + 1, paused, state_hash, sc);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(touch); S(touch_pole);
    S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_time); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Panda Plates", "pandaplates", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded,
                              2,                    /* state_version: 2 since one broken plate is the end */
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: player 1's fingers, menus included */
    return &g;
}
