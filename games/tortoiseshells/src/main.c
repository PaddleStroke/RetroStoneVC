/*
 * Tortoise Shells: the game flow (the title with players 2-4 joining, play, game over, pause), input, sound, save RAM,
 * options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tortoiseshells/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pads 2-4 join with A
 * (B leaves); P1 starts the run at once with A (or an extra START INPUT); one press on the game-over panel (hu_over_back)
 * goes BACK TO THE TITLE, with the same players.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; player 1, DESIGN.md "Controls"): a tap on the title starts, a tap on
 * the game-over panel goes back. In a run a finger put down on the screen's left half is a stick, wherever it lands; the
 * right half is the shell button: held, the tortoise hides; a quick tap spits a pea. Only a finger that went down while
 * the run was playing counts (not one left from the title or the pause).
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..2; botruns=N runs; botstop=S P1's stops at S points
 *   seed=N         a fixed run (default: from the frame of the first press)
 *   players=N      start with N players joined (1..4);  ready=1  skip the title;  touch=1  the finger's controls are drawn
 *   garden=N       a run starts in garden N, a match in round N (screenshots, tests)
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

/* A is the shell and its peas, the others only the shell; they all start, with the D-pad; Select (or Start) pauses */
#define ACT_BUTTONS   (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y)
#define START_INPUTS  (ACT_BUTTONS | HU_IN_LR | RS_BTN_START)

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_garden, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed;
static world W;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static touch_view TV;                         /* the fingers: the stick, the button (drawn by draw.c) */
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
#define SAVE_VERSION 2                    /* 2: one pea ends the run (the scores of three leaves do not compare) */
static const char MAGIC[5] = "TORT";      /* 4 letters of the game */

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
    ha_tone(&s, 0, 380, 900, 55, 50, 40);               /* a pea is spat: pfft, a small upward pop */
    ha_hiss(&s, 0, 40, 26, 1);
    ha_store(&s, SFX_SPIT, 60);
    ha_tone(&s, 0, 1175, 1175, 160, 46, 35);            /* sent back: a bright knock on the shell, a ring */
    ha_tone(&s, 0, 590, 560, 80, 40, 20);
    ha_tone(&s, ha_ms(30), 1760, 1760, 140, 34, 40);
    ha_store(&s, SFX_BACK, 180);
    ha_tone(&s, 0, 420, 330, 80, 50, 14);               /* it only bounces off: a dull knock */
    ha_hiss(&s, 0, 25, 24, 2);
    ha_store(&s, SFX_BLOCK, 75);
    ha_tone(&s, 0, 760, 640, 40, 40, 12);               /* off a wall */
    ha_store(&s, SFX_BOUNCE, 45);
    ha_hiss(&s, 0, 50, 34, 2);                          /* a pea pops */
    ha_tone(&s, 0, 500, 240, 50, 30, 10);
    ha_store(&s, SFX_POP, 60);
    ha_tone(&s, 0, 300, 1200, 115, 44, 30);             /* a rival on its back: up it goes, then it lands */
    ha_tone(&s, ha_ms(130), 260, 170, 75, 60, 14);
    ha_store(&s, SFX_KO, 210);
    ha_tone(&s, 0, 700, 180, 150, 56, 20);              /* our own: down */
    ha_tone(&s, ha_ms(140), 200, 130, 80, 60, 14);
    ha_store(&s, SFX_HURT, 225);
    ha_tone(&s, 0, 240, 160, 95, 64, 20);               /* two shells: a heavy clack */
    ha_tone(&s, 0, 980, 860, 50, 34, 10);
    ha_store(&s, SFX_RAM, 100);
    ha_hiss(&s, 0, 90, 48, 1);                          /* a pot breaks */
    ha_tone(&s, 0, 1500, 1300, 60, 26, 20);
    ha_tone(&s, ha_ms(45), 1900, 1750, 60, 20, 16);
    ha_store(&s, SFX_POT, 110);
    ha_tone(&s, 0, 620, 300, 45, 36, 10);               /* into the shell */
    ha_store(&s, SFX_HIDE, 50);
    ha_hiss(&s, 0, 70, 26, 0);                          /* out of breath */
    ha_hiss(&s, ha_ms(82), 40, 18, 0);
    ha_store(&s, SFX_TIRED, 115);
    ha_tone(&s, 0, 784, 784, 70, 44, 30);               /* something good to eat */
    ha_tone(&s, ha_ms(55), 1175, 1175, 85, 44, 28);
    ha_store(&s, SFX_BERRY, 142);
    ha_tone(&s, 0, 698, 698, 70, 44, 30);               /* a garden won: three steps up */
    ha_tone(&s, ha_ms(60), 880, 880, 70, 44, 30);
    ha_tone(&s, ha_ms(120), 1047, 1047, 115, 46, 32);
    ha_store(&s, SFX_CLEAR, 240);
    for (int k = 0; k < 3; k++) ha_tone(&s, ha_ms(k * 46), 500 + k * 130, 540 + k * 140, 40, 34, 10);  /* a pod swells */
    ha_store(&s, SFX_POD, 135);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {44, HA_VOL_ACTION, 50, 26, 34, HA_VOL_ACTION, HA_VOL_CRASH, 56, 48, 30, 44,
                                           HA_VOL_ACTION, HA_VOL_ACTION, 50};
    ha_play_slot(id, vol[id], x, id == SFX_BACK || id == SFX_HURT);
}

/* the tune: the calm one; the same one in a hurry for the big tortoise, from garden 11 on, and in a match's last round */
static void music_update(void)
{
    int fast = W.match ? W.garden >= ROUNDS : W.garden > 10 || W.garden % KING_EVERY == 0;
    int want = (st == ST_PLAY || st == ST_DEAD) && fast ? 2 : 1;
    if (!opt_music) want = 0;
    if (want == music) return;
    if (music) ha_music(NULL, 0);
    if (want) ha_music(want == 2 ? "music/hurry.mod" : "music/tune.mod", 1);
    music = want;
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void touch_reset(void)
{
    hu_stick_drop(&TV.stick);
    hu_button_drop(&TV.shell);
}

static void new_run(int state)
{
    uint32_t seed = opt_seed_fixed ? opt_seed : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    world_init(&W, hu_players(), seed);
    if (opt_garden > 1) world_garden(&W, opt_garden);
    new_best = 0;
    run_best = SV.best;
    touch_reset();
    go(state);
}

static int is_bot(int p) { return p < opt_bot; }

/* the fingers, every update */
static void touch_update(void)
{
    unsigned taken = 0;
    hu_button_corner(&TV.shell, HU_BUTTON_DX, HU_BUTTON_DY);
    for (int i = 0; i < RS_TOUCH_MAX; i++) if (rs_touch(i) && rs_touch(i)->pressed) TV.on = 1;
    if (rs_pad(0)) TV.on = 0;
    if (st != ST_PLAY || paused) {
        touch_reset();
        return;
    }
    hu_button_update(&TV.shell, 1, &taken);             /* (the whole right half: the shell must not be missed) */
    hu_stick_update(&TV.stick, hu_touch_left(), hu_touch_mid(), &taken);
}

static void read_input(int p, input *in)
{
    static const int8_t dirs[3][3] = {{-96, -64, -32}, {-128, -1, 0}, {96, 64, 32}};
    in->dir = in->spit = -1;
    in->a = in->b = 0;
    if (is_bot(p)) {
        if (!opt_botstop || p || W.tr[p].score < opt_botstop) bot_decide(&W, p, opt_botlevel, in);
        return;
    }
    uint16_t b = rs_pad(hu_player_pad(p));
    int dx = ((b & RS_BTN_RIGHT) != 0) - ((b & RS_BTN_LEFT) != 0), dy = ((b & RS_BTN_DOWN) != 0) - ((b & RS_BTN_UP) != 0);
    if (dx || dy) in->dir = view_dir(dirs[dy + 1][dx + 1] & 255);
    in->a = (b & RS_BTN_A) != 0;
    in->b = (b & (RS_BTN_B | RS_BTN_X | RS_BTN_Y)) != 0;
    if (p) return;
    if (hu_button_down(&TV.shell)) in->a = 1;
    if (in->dir < 0 && hu_stick_pull(&TV.stick, &dx, &dy) >= HU_STICK_DEAD_DIR) in->dir = view_dir(dir_to(dx, dy));
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int m = 0, score = W.tr[0].score;
    SV.runs++;
    if (!W.match) {                                     /* a match has no record: its points are another game's */
        m = hu_medal_of(score, medals);
        if (m) SV.medals[m - 1]++;
        if (score > run_best) { run_best = score; new_best = 1; }
        if (score > SV.best) SV.best = (uint16_t)score;
    } else {
        for (int p = 0; p < W.players; p++)
            if (W.tr[p].score > SV.best_multi) SV.best_multi = (uint16_t)W.tr[p].score;
    }
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), garden %d, %d s", runs_done, rs_frame_count(), score, SV.best,
           W.garden, W.total / SEC);
    ha_play(W.match ? HA_MEDAL : HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void sounds(void)
{
    static const struct { int ev, sfx; } play[] = {
        {EV_SPIT, SFX_SPIT}, {EV_BLOCK, SFX_BLOCK}, {EV_BOUNCE, SFX_BOUNCE}, {EV_POP, SFX_POP}, {EV_KO, SFX_KO}, {EV_HURT, SFX_HURT},
        {EV_RAM, SFX_RAM}, {EV_POT, SFX_POT}, {EV_ITEM, SFX_BERRY}, {EV_HIDE, SFX_HIDE}, {EV_TIRED, SFX_TIRED}, {EV_CLEAR, SFX_CLEAR},
        {EV_POD, SFX_POD}};
    int ev = W.events, x = view_x(W.ev_x, FIELD_H / 2);
    if (!ev) return;
    if (view_turned()) x = RS_SCREEN_W / 2;
    for (size_t i = 0; i < sizeof play / sizeof play[0]; i++)
        if (ev & play[i].ev) sfx_at(play[i].sfx, x);
    if (ev & EV_BACK) {                                 /* higher each time the same pea goes back */
        static const uint16_t pitch[6] = {0x1000, 0x1000, 0x11f6, 0x142a, 0x17f9, 0x1ae9};
        ha_play_pitched(SFX_BACK, HA_VOL_ACTION, x, pitch[W.ev_heat < 0 ? 0 : W.ev_heat > 5 ? 5 : W.ev_heat], 1);
    }
    if (ev & EV_LEAF) ha_play(HA_MEDAL);
    if (ev & EV_LEAF_LOST) { sfx_at(SFX_POT, x); sfx_at(SFX_RAM, x); }     /* a crack and a clack: nothing like the end's */
    if (ev & EV_HURT) hu_shake(3, 12);                  /* the house's: on the mistake that ends the run, only then */
    if (ev & EV_BACK) rs_log("sent back at frame %u (heat %d)", rs_frame_count(), W.ev_heat);
    if (ev & EV_KO) rs_log("a rival down at frame %u", rs_frame_count());
    if (ev & EV_HURT) rs_log("player hurt at frame %u", rs_frame_count());
    if (ev & (EV_LEAF | EV_LEAF_LOST)) rs_log("the lettuce %s at frame %u", ev & EV_LEAF ? "is worn" : "is lost", rs_frame_count());
    if (ev & EV_CLEAR) rs_log("garden %d won at frame %u", W.garden, rs_frame_count());
}

static void play_update(void)
{
    input in[MAX_PLAYERS];
    for (int p = 0; p < MAX_PLAYERS; p++) {
        in[p].dir = in[p].spit = -1, in[p].a = in[p].b = 0;
        if (p < W.players) read_input(p, &in[p]);
    }
    world_step(&W, in);
    if (W.phase == PH_INTRO && W.t == 1) ha_play(HA_SWISH);           /* they roll in */
    sounds();
    for (int i = 0; i < TORTS; i++) {
        const tort *t = &W.tr[i];
        state_hash = (state_hash ^ (uint32_t)(t->x * 7 + t->y)) * 16777619u;
        state_hash = (state_hash ^ (uint32_t)(t->score * 131 + t->state + t->hp * 17)) * 16777619u;
    }
    if (st == ST_PLAY && W.phase == PH_OVER) go(ST_DEAD);
    if (st == ST_DEAD && W.t >= PANEL_DELAY) game_over();
}

/* the title: players join and leave (the kit's lobby), P1 starts */
static void title_update(void)
{
    int ev = hu_title_update();
    if (ev & HU_TITLE_JOINED) ha_play(HA_CONFIRM);
    if (ev & HU_TITLE_LEFT) ha_play(HA_SELECT);
    if ((ev & HU_TITLE_START) || rs_touch_tap(NULL, NULL) || (opt_bot && st_t >= BOT_START)) {
        ha_play(HA_CONFIRM);
        new_run(ST_PLAY);
        play_update();
    }
}

static void game_update(void)
{
    if (st == ST_PLAY && (rs_pad_pressed(0) & (RS_BTN_SELECT | RS_BTN_START))) {
        paused = !paused;
        ha_play(HA_PAUSE);
    }
    touch_update();
    music_update();
    if (paused) return;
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

static void game_draw(void) { draw_frame(&W, st, st_t, run_best, new_best, paused, &TV); }

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: the garden turned a quarter (draw.c, DESIGN.md) */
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
    opt_garden = rs_option_int("garden", 0);
    TV.on = rs_option_int("touch", 0);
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
    const tort *t = &W.tr[0];
    int peas = 0;
    for (int i = 0; i < PEAS; i++) peas += W.p[i].on;
    rs_log("state: st=%d players=%d score=%d scores=%d,%d,%d,%d best=%d runs=%d garden=%d hp=%d leaf=%d ts=%d x=%d y=%d dir=%d returns=%d "
           "peas=%d total=%d paused=%d touch=%d hash=%08x",
           st, W.players, t->score, t->score, W.tr[1].score, W.tr[2].score, W.tr[3].score, SV.best, runs_done, W.garden, t->hp, t->leaf,
           t->state, (int)(t->x / Q8_ONE), (int)(t->y / Q8_ONE), t->dir, W.returns, peas, W.total, paused, TV.on, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(TV);
    S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_garden); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed);
    S(opt_music); S(opt_sound);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Tortoise Shells", "tortoiseshells", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 2,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: player 1's fingers, menus included */
    return &g;
}
