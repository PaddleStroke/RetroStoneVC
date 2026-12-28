/*
 * Meerkat Freeze: the game flow (the title with players 2-4 joining, play, game over, pause), input, sound, save RAM,
 * options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/meerkatfreeze/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pads 2-4 join with A
 * (B leaves); P1 starts the run at once with A (or an extra START INPUT); one press on the game-over panel (hu_over_back)
 * goes BACK TO THE TITLE, with the same players.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; player 1): a finger down anywhere runs, a finger up freezes; a tap on
 * the title starts, a tap on the game-over panel goes back. Only a finger that went down while the run was playing counts
 * (not one left from the title or the pause).
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..3; botruns=N runs; botstop=S stops at S points
 *   seed=N         a fixed run (default: from the frame of the first press)
 *   players=N      start with N players joined (1..4);  ready=1  skip the title;  touch=1  the hints for a finger
 *   field=N        a run starts in field N (0 ..; screenshots, tests);  sun=S  with S seconds of daylight
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

/* one button: A (and B, X, Y, Right) runs; they all start; Select (or Start in a run) pauses */
#define ACT_BUTTONS   (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y | RS_BTN_RIGHT)
#define START_INPUTS  (ACT_BUTTONS | RS_BTN_START)

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_field, opt_sun, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed;
static world W;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int touch;                             /* player 1 last used a finger (the hints), not a pad */
static int touch_on[RS_TOUCH_MAX];            /* the fingers that count: they went down in the run */
static int music, music_vol;                  /* the tune playing: 0 none, 1 the calm one, 2 the hurried one; its volume */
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
#define SAVE_VERSION 2                        /* 2: being seen ends the run (the best score of the old rules is let go) */
static const char MAGIC[5] = "MEER";      /* 4 letters of the game (tools/new_game.py) */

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
    ha_hiss(&s, 0, 28, 44, 1);                          /* a beetle: a crunch, a small note (pitched up along the dash) */
    ha_tone(&s, 0, 784, 800, 90, 44, 26);
    ha_tone(&s, 0, 1568, 1600, 60, 16, 16);
    ha_store(&s, SFX_CRUNCH, 100);
    ha_tone(&s, 0, 784, 784, 200, 40, 60);              /* the points are safe: two bells */
    ha_tone(&s, ha_ms(70), 1175, 1175, 158, 40, 60);
    ha_store(&s, SFX_BANK, 230);
    ha_hiss(&s, 0, 60, 26, 2);                          /* the bird stirs: feathers, a questioning "hm?" */
    ha_hiss(&s, ha_ms(70), 60, 22, 2);
    ha_tone(&s, ha_ms(30), 330, 415, 128, 34, 0);
    ha_store(&s, SFX_RUSTLE, 160);
    ha_tone(&s, 0, 900, 620, 40, 60, 10);               /* the hornbill's knock on wood */
    ha_hiss(&s, 0, 16, 40, 1);
    ha_store(&s, SFX_KNOCK, 55);
    ha_tone(&s, 0, 660, 660, 60, 46, 0);                /* the red "!": two sharp notes up */
    ha_tone(&s, ha_ms(75), 988, 988, 82, 50, 50);
    ha_store(&s, SFX_WARN, 160);
    ha_tone(&s, 0, 294, 349, 74, 40, 20);              /* the look, nobody moves: a small "hm?" ... */
    ha_store(&s, SFX_LOOK, 80);
    ha_tone(&s, 0, 294, 196, 180, 40, 0);               /* ... and asleep again: a long breath out */
    ha_hiss(&s, ha_ms(30), 140, 14, 4);
    ha_store(&s, SFX_DOZE, 180);
    ha_tone(&s, 0, 1300, 2100, 90, 44, 0);              /* seen: the screech */
    ha_tone(&s, ha_ms(80), 2200, 1100, 148, 48, 150);
    ha_tone(&s, ha_ms(80), 2330, 1200, 148, 30, 150);
    ha_hiss(&s, ha_ms(60), 165, 26, 0);
    ha_store(&s, SFX_SCREECH, 230);
    ha_hiss(&s, 0, 50, 40, 3);                          /* digging */
    ha_hiss(&s, ha_ms(58), 50, 34, 3);
    ha_store(&s, SFX_DIG, 110);
    ha_tone(&s, 0, 260, 620, 78, 56, 40);               /* out of the burrow: pop */
    ha_store(&s, SFX_POP, 80);
    ha_hiss(&s, 0, 22, 26, 3);                          /* a step in the sand */
    ha_store(&s, SFX_STEP, 26);
    ha_tone(&s, 0, 700, 1250, 60, 44, 0);               /* the ants: "ow" */
    ha_tone(&s, ha_ms(66), 1000, 1500, 52, 36, 0);
    ha_store(&s, SFX_HOP, 120);
    ha_tone(&s, 0, 440, 430, 48, 60, 16);               /* the last of the daylight */
    ha_store(&s, SFX_TICK, 50);
    for (int k = 0; k < 3; k++) ha_hiss(&s, ha_ms(k * 72), 52, 44 - k * 4, 1 + (k & 1));      /* the melon */
    ha_store(&s, SFX_MUNCH, 200);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {60, 60, 60, 70, 66, 60, 56, 80, 52, 66, 26, 70, 60, 70};
    ha_play_slot(id, vol[id], x < 0 ? 0 : x > 319 ? 319 : x, id == SFX_BANK || id == SFX_KNOCK);
}

/* the tune: the calm one, from field HURRY_FIELD on the hurried one. It goes far away while a bird is awake (musical
 * statues), and stops only when it has seen somebody. */
#define HURRY_FIELD 5
static void music_update(void)
{
    int want = (st == ST_PLAY || st == ST_DEAD) && W.f.n >= HURRY_FIELD ? 2 : 1;
    if (!opt_music) want = 0;
    if (want != music) {
        if (music) ha_music(NULL, 0);
        if (want) ha_music(want == 2 ? "music/hurry.mod" : "music/sneak.mod", 1);
        music = want;
        music_vol = HA_MUSIC_VOL;
    }
    if (!music) return;
    int to = st == ST_DEAD ? HA_MUSIC_VOL / 3 : world_alarm(&W) ? 0 : st == ST_PLAY && world_waking(&W) + world_looking(&W) ? HA_MUSIC_VOL / 3 : HA_MUSIC_VOL;
    if (to < music_vol) music_vol = music_vol - 14 > to ? music_vol - 14 : to;
    else if (to > music_vol) music_vol = music_vol + 6 < to ? music_vol + 6 : to;
    rs_music_volume(music_vol);
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void new_run(int state)
{
    uint32_t seed = opt_seed_fixed ? opt_seed : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    world_init(&W, hu_players(), seed);
    if (opt_field > 0) world_skip(&W, opt_field);
    if (opt_sun > 0) W.sun = opt_sun * SEC;
    new_best = 0;
    run_best = SV.best;
    go(state);
}

static int is_bot(int p) { return p < opt_bot; }

/* the fingers, every update: 1 while one that counts is down */
static int touch_update(void)
{
    int run = 0;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (t && t->pressed) touch = 1;
        if (!t || !t->down || st != ST_PLAY || paused) touch_on[i] = 0;
        else if (t->pressed) touch_on[i] = 1;
        run |= touch_on[i];
    }
    if (rs_pad(0)) touch = 0;
    return run;
}

static void read_input(int p, input *in, int finger)
{
    in->run = 0;
    if (is_bot(p)) {
        if (!opt_botstop || W.m[p].score < opt_botstop) bot_decide(&W, p, opt_botlevel, in);
        return;
    }
    in->run = (rs_pad(hu_player_pad(p)) & ACT_BUTTONS) != 0 || (p == 0 && finger);
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int best_now = 0;
    for (int p = 0; p < W.players; p++)
        if (W.m[p].score > best_now) best_now = W.m[p].score;
    SV.runs++;
    int m = W.players == 1 ? hu_medal_of(W.m[0].score, medals) : 0;
    if (m) SV.medals[m - 1]++;
    if (best_now > run_best) { run_best = best_now; new_best = 1; }
    if (best_now > SV.best) SV.best = (uint16_t)best_now;
    if (W.players >= 2 && best_now > SV.best_multi) SV.best_multi = (uint16_t)best_now;
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: %s, score %d (best %d), field %d, %d s", runs_done, rs_frame_count(),
           W.end == END_SEEN ? "seen" : "night", W.m[0].score, SV.best, W.f.n + 1, W.t / SEC);
    ha_play(HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void play_update(int finger)
{
    /* the dash's notes: D dorian up, a step a beetle */
    static const uint16_t pitch[CHAIN_MAX] = {0x0bfd, 0x0d74, 0x0e40, 0x1000, 0x11f6, 0x142a, 0x155b, 0x17f9, 0x1ae9};
    input in[MAX_PLAYERS];
    for (int p = 0; p < MAX_PLAYERS; p++) read_input(p < W.players ? p : 0, &in[p], p == 0 && finger);
    world_step(&W, in);
    int ev = W.events;
    if (ev & EV_HALF) sfx_at(SFX_RUSTLE, 200);
    if (ev & EV_KNOCK) sfx_at(SFX_KNOCK, 200);
    if (ev & EV_RED) {
        sfx_at(SFX_WARN, 200);
        rs_log("a bird wakes at frame %u", rs_frame_count());
    }
    if (ev & EV_LOOK) rs_log("a bird looks at frame %u", rs_frame_count());     /* (its "!" is gone) */
    if (world_looking(&W) && !world_alarm(&W) && W.w[W.act].t == EYES_T) sfx_at(SFX_LOOK, 200);
    if (ev & EV_AWAY) sfx_at(SFX_DOZE, 200);
    if (ev & EV_MELON) {
        ha_play(HA_MEDAL);
        rs_log("field %d done at frame %u, %d s of daylight", W.f.n + 1, rs_frame_count(), W.sun / SEC);
    }
    if (W.phase == PH_CAUGHT && W.pt == FRIGHT_T + SWOOP_T) sfx_at(SFX_RUSTLE, CAM_X);
    if (W.phase == PH_CLEAR && W.pt == 26) sfx_at(SFX_MUNCH, 160);
    if (ev & EV_TUNNEL) sfx_at(SFX_DIG, 160);
    if (W.phase == PH_PLAY && W.sun < SUN_LOW && W.sun % 60 == 0) sfx_at(SFX_TICK, 160);
    for (int p = 0; p < W.players; p++) {
        const meerkat *m = &W.m[p];
        int x = CAM_X + (int)((m->x - W.cam) / Q8_ONE);
        if (m->ev & EV_EAT) ha_play_pitched(SFX_CRUNCH, 60, x < 0 ? 0 : x > 319 ? 319 : x, pitch[m->chain > 0 ? m->chain - 1 : 0], 0);
        if (m->ev & EV_GOLD) ha_play_slot(SFX_HOUSE + HA_DING, 50, x, 1);
        if (m->ev & EV_BANK) sfx_at(SFX_BANK, x);
        if (m->ev & EV_DOUBLE) ha_play_slot(SFX_HOUSE + HA_DING, 60, x, 1);
        if (m->ev & EV_HOP) sfx_at(SFX_HOP, x);
        if (m->ev & EV_DIG) sfx_at(SFX_DIG, x);
        if ((m->ev & EV_POP) && (p == 0 || W.phase != PH_PLAY || W.pt > 0)) sfx_at(SFX_POP, x);
        if (m->state == MS_RUN && m->t % 10 == 0) sfx_at(SFX_STEP, x);
        if (m->ev & EV_SEEN) {
            sfx_at(SFX_SCREECH, 200);
            ha_play(HA_THUD);
            hu_shake(3, 12);                    /* house rule: shake on a hit only, <= 4 px, <= 16 frames */
            rs_log("player %d seen at frame %u", p + 1, rs_frame_count());
        }
        state_hash = (state_hash ^ (uint32_t)m->x) * 16777619u;
        state_hash = (state_hash ^ (uint32_t)(m->score * 131 + m->state)) * 16777619u;
    }
    state_hash = (state_hash ^ (uint32_t)(W.sun * 16 + W.w[W.act].state)) * 16777619u;
    if (st == ST_PLAY && W.phase == PH_OVER) go(ST_DEAD);
    if (st == ST_DEAD && world_over(&W)) game_over();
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
    switch (st) {
    case ST_TITLE:
        title_update();
        break;
    case ST_PLAY:
    case ST_DEAD:
        play_update(finger);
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
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed (draw.c, DESIGN.md) */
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
    opt_field = rs_option_int("field", 0);
    opt_sun = rs_option_int("sun", 0);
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
    char sc[48] = "";
    int seen = 0;
    for (int p = 0; p < W.players; p++) {
        size_t a = strlen(sc);
        snprintf(sc + a, sizeof sc - a, "%s%d", p ? "," : "", W.m[p].score);
        seen += W.m[p].seen;
    }
    rs_log("state: st=%d players=%d score=%d score2=%d best=%d runs=%d ms=%d x=%d t=%d field=%d sun=%d seen=%d paused=%d "
           "hash=%08x scores=%s",
           st, W.players, W.m[0].score, W.m[1].score, SV.best, runs_done, W.m[0].state, (int)(W.m[0].x / Q8_ONE), W.t, W.f.n,
           W.sun, seen, paused, state_hash, sc);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(touch); S(touch_on);
    S(music); S(music_vol); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_field); S(opt_sun); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Meerkat Freeze", "meerkatfreeze", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 2,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: player 1's fingers, menus included */
    return &g;
}
